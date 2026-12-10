# M4 relay harness — configuration draft

This is a local-only Compose template, not the full production infrastructure.
No relay has been started or tested. Database/cache/signaling/TLS proxy integration
and reviewed image/version pins remain open. The template deliberately supplies
no image default, secret, certificate or working realm.

Before any manual launch, choose and review a supported coturn image by digest,
populate a private config outside version control, mount trusted TLS material and
validate every option against that version. The issuer and coturn must use the
same **exact bytes** as the shared key; newline/trimming policies must agree. Store
keys in protected files/secret storage; do not put them in shell arguments or logs.
The backend does not load a TURN key file or expose credentials yet.

Compose requires these non-secret configuration variables:

- TURN_IMAGE: reviewed `coturn/coturn@sha256:<validated digest>`.
- TURN_CONFIG_PATH: absolute path to populated private turnserver.conf.
- TURN_TLS_DIR: private directory containing cert.pem and privkey.pem.

With those supplied, **configuration-only** validation is:

```powershell
docker compose -f infrastructure/relay/compose.dev.yaml config --quiet
```

All published ports are bound to 127.0.0.1; this is not usable for two remote
networks. A real deployment needs separately reviewed listening/relay/public IP,
NAT/firewall/DNS/trusted TLS and Linux/container networking, with authorized hosts.
Private/multicast/metadata peers are blocked in the draft; review IPv4-mapped IPv6,
additional internal ranges and egress firewall rules on the target deployment.
Do not silently open peer ranges to make a test pass. Browser/native STUN discovery
can be unauthenticated; **TURN allocations must require authentication**.

`no-tcp-relay` disables TCP peer allocations, not TCP/TLS client-to-TURN transport;
WebRTC normally uses UDP relay endpoints. Actual UDP, TCP and TLS fallback must
be tested. User quotas are per expiring username, not a global per-device quota;
authoritative issuance/rate limits and server-wide caps are still required.

TURN REST credentials are bearer credentials until expiry. Session/device IDs in
the username aid accounting; coturn does not enforce RemoteDesk identity, consent,
permissions or the allowed peer pair. Ending/revoking a RemoteDesk session must
close peer channels immediately. Issued credentials cannot be individually revoked
by this library; existing allocation/refresh behavior must be measured on the
selected coturn version. max-allocate-lifetime is a refresh interval, not proof
that all allocations are killed at credential expiry.

TLS-to-TURN protects that transport hop. Peer media/data encryption and authenticated
fingerprint binding still require native WebRTC and M2 authorization; a TLS listener
does not establish end-to-end identity or consent.

Normal coturn logs can contain network addresses and usernames. The sample's log
settings are not a redaction solution. Restrict access/retention and validate a
sanitized diagnostic path before deployment. The full ops/logging review is pending.

See [M4 work and gates](../../docs/milestones/m4.md).
