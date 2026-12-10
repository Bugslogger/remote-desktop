# ADR 0004: M4 relay credentials without premature authorization routes

Status: first implementation slice; production integration and relay behavior unverified.

The owner requested M4 while M1/M2/M3 integration remains incomplete. Add independent
relay/reconnect components without creating unauthenticated issuance or fake sessions.
The HTTP service remains loopback health-only and readiness remains unavailable.

Use coturn's timestamped REST credential format: an expiry-prefixed username with
opaque session/device UUIDs and Base64 HMAC-SHA1 using a shared key. RustCrypto hmac
and sha1 plus the base64 crate provide the implementations. HMAC-SHA1 is used for
this legacy coturn interoperability only; do not use bare SHA1 for signatures, device
identity, token storage or other new designs. Test against RFC 2202's known answer.

An AuthorizedRelaySession has private fields and no production constructor or
deserializer. Tests construct synthetic grants inside the module. M2 must introduce
a trusted factory after signature/identity checks, current authoritative lease and
revocation checks; resolve that context for every issuance. A cached stale context
must not authorize renewal. Do not expose a caller-supplied authorization boolean.

Credentials expire at the earliest of configured TTL, grant or lease. The timestamp
and username attribution do not cause coturn to enforce the RemoteDesk peer pair.
Short-lived credentials remain bearer credentials. Session revoke must close media
and input immediately; credential/allocation revocation behavior requires actual
coturn tests. Per-device rate limits and quotas must be enforced by the control plane.

The native reconnect helper only schedules delays. It allows eight bounded,
exponentially backed-off attempts with caller-provided jitter and a 30-second recovery
window, bounded further by authorization/lease. Terminal errors/Stop latch it closed.
It neither reconnects a socket nor authorizes ICE restart. The future owner must
cancel outstanding timers and reverify the same peer/session/consent before retry.

No image is selected or pulled. The local relay template requires a reviewed digest,
private config and TLS files and binds loopback only. Runtime config, TLS trust,
resource/UID permissions, private-peer egress and networking require deployment tests.

References:
- [Coturn configuration / REST authentication](https://github.com/coturn/coturn/blob/master/examples/etc/turnserver.conf)
- [RFC 2202 HMAC test vectors](https://www.rfc-editor.org/rfc/rfc2202.html)
- [RustCrypto hmac 0.12.1](https://docs.rs/hmac/0.12.1/hmac/)
