# Initial threat model (SEC-01)

Assets: enrolled device identity, local consent, selected display, input capability,
operator authority and minimal audit metadata. This draft needs security review.

| Boundary / threat | Required control | Current status |
|---|---|---|
| Controller -> signaling: spoofing/ID enumeration | Enrolled key proof, authenticated WSS, rate limits | M2 pending; no routes exposed |
| Signaling -> peers: substitution/tampering | Signed expiring pair/session/permission grants, authenticated DTLS fingerprint | M2/M1 pending |
| Peer -> host policy: escalation/replay | Local consent, role/session/sequence/generation checks, bounded parser | Local policy subset only |
| Host -> Windows desktop: elevation | Standard user, selected display, documented capture/SendInput, stop on secure desktop | M1/M3 pending |
| Local attacker -> secrets | DPAPI/Credential Manager; no plaintext keys/logs | M2 pending; no keys generated |
| Network -> parser: denial of service | Byte/candidate/rate/queue bounds and strict contracts | Initial request byte/type limits only |
| Operator -> DB/cache: tamper/repudiation | Atomic leases, transactions, constrained append-only audit | M2/M5 pending |
| Client -> TURN: open relay abuse | Authenticated short-lived per-session credentials, quotas | M4 pending |
| Build -> package: supply chain | Reviewed pins/lockfiles, scans/SBOM/signatures | Partial M0 only |

Signaling is trusted for authorization; media encryption alone does not prevent a
compromised service substituting peers. Local consent/independent peer checks are
mandatory but do not remove this trust assumption. A compromised host/user account
can steal content at its source; DPAPI is not protection against a compromised session.

On revoke, liveness loss, lock/user switch, expiry or Stop, future adapters must stop
capture/input and release remotely held keys even while signaling is unreachable.
No unattended access, recording, shell, clipboard or file-transfer capability exists.
Recovery, resource shutdown and adversarial real-peer tests remain unverified.
