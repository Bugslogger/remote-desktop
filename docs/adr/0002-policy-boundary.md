# ADR 0002: Separate consent policy from adapters

Status: implemented for the first M0 test slice; integration remains pending.

SessionPolicy is owned by one engine thread, consumes monotonic timestamps and has
no capture/network/input side effects. Each instance describes one session; terminal
instances cannot be reused. New sessions need a new instance and fresh consent.
Grant checks fail closed, cap permission and deny media/input until Active. Revoke
removes control locally; liveness loss suspends both capture and input.

The Binding struct carries results of a future trusted cryptographic adapter.
Its boolean is never to be deserialized from a network packet. It does not implement
signature verification, token authentication, lease refresh or fingerprint validation.
The policy currently bounds pending/approval/negotiation to 60 seconds from request,
a conservative M0 deadline; M2 must define approved-handshake timing explicitly.

The future owner must release keys and buffers on every disallow/terminal edge,
implement 10-second heartbeats/30-second recovery, invalidate stale callbacks and
serialize local Stop against worker activity. Those effects are not implemented by
boolean access decisions and require integration tests before M3.
