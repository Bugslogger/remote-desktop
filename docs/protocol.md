# Protocol v1: initial contract and state specification

Only session.request parsing exists. It is a pure library with no live routing.
All other signaling/data-channel families from the source specification remain M2+.

Initial envelope (UTF-8 JSON, <=65536 bytes, no unknown fields):

```json
{"v":1,"type":"session.request","request_id":"e0d02426-6729-4fd8-bff6-23360089174a","seq":1,"sent_at":0,"payload":{"target":"987654321","permission":"view"}}
```

request_id must be a non-nil UUID; seq is a positive u64. sent_at is Unix milliseconds.
Device IDs are exactly nine ASCII digits, first digit nonzero. Target differs from
the authenticated sender (not a sender field in JSON). permission is view or control.
Freshness, duplicate request IDs, strictly increasing per-connection sequence,
authentication and rate limiting must be enforced by M2 routing; parser success
does not authorize anything. Test sent_at=0 is a fixture, not a live-valid timestamp.

| Error | Initial meaning |
|---|---|
| TooLarge | Byte limit exceeded before deserialization |
| Malformed | JSON, fields, UUID or permission invalid |
| VersionMismatch | v is not 1 |
| UnsupportedType | Only session.request implemented |
| InvalidId | Sender/target ID format invalid |
| SelfConnection | Sender equals target |
| InvalidSequence | Zero seq or nil request UUID |

These typed errors are library errors; stable wire codes and full OpenAPI/schema
exports are outstanding. Current health-only HTTP surface has no credentials.

| Current local state | Operation / condition | Next state |
|---|---|---|
| Idle | valid request, distinct devices | PendingConsent |
| PendingConsent | host approves within requested permission, before deadline | Approved |
| Approved | negotiation before deadline | Negotiating |
| Negotiating | matching verified binding, unexpired <=8h grant | Active |
| Negotiating | invalid binding | Failed |
| PendingConsent/Approved/Negotiating | 60s request deadline | Expired |
| Active | grant expires | Expired |
| Active | liveness lost | Active, media and input suspended |
| Active | local revoke | Active, view-only |
| Non-idle/nonterminal | Stop | Closing -> Ended |
| Non-idle/nonterminal | terminal reason | Closing -> reason |
| Terminal | any operation | Remain terminal, reject transition |

Invalid operations return false without enabling capture or input. Terminal reasons
are Ended, Denied, Expired, Busy, Failed and Cancelled. Closing is synchronous here;
real cleanup acknowledgement is adapter work. A local policy instance models the
host side; controller Requesting state and role-specific message validation are pending.
