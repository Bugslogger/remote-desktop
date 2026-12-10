# RemoteDesk | Software requirements & implementation specification

**Version 2.0 · 10 December 2026 · Windows-first MVP · Native-first baseline**

**Revision note:** C++20 is the confirmed primary desktop language. Qt 6/QML and Rust/Axum are the recommended baseline; Python is optional for automation and test tools, not a production runtime. This revision supersedes v1.0. No implementation or benchmark is claimed.

## 01 / Product charter and scope

Build an independently branded, consent-based remote desktop application comparable in core functionality to AnyDesk, without copying its proprietary code, branding, assets or protocol. The same Windows desktop application acts as a controller and a host. The product must work over a local network and the internet using self-hostable infrastructure.

**P0 = required for MVP release. P1 = post-MVP improvement. P2 = later commercial expansion.** Unless specified otherwise, all numbered requirements below are P0. Targets are proposed engineering acceptance criteria, not measured results.

### MVP scope
- **FR-01** Generate a persistent, unique nine-digit device ID, displayed with copy control and online/offline status. The ID is a routing identifier, never a credential.
- **FR-02** Connect to another enrolled device by ID. Host must explicitly accept each request with selected view/control permissions. Reject, expire, cancel and busy states must be supported.
- **FR-03** Stream one selected Windows display in real time with adjustable quality and remote cursor visibility. Provide fit-to-window and full-screen modes.
- **FR-04** Allow authorized keyboard and mouse control of ordinary interactive desktop applications; view-only is the default. Host can revoke control or end the session at any time.
- **FR-05** Establish a direct encrypted connection on LAN or internet where possible, with TURN relay fallback. Show connecting, direct, relayed and disconnected states.
- **FR-06** Provide a visible, persistent session indicator on the host; expose an immediate local disconnect control and retain local input priority.
- **FR-07** Deliver a Windows x64 installer, a development setup, a self-hosted server deployment, documentation, tests and reproducible build commands.

### Explicitly deferred
- **P1:** authorized file transfer, clipboard sync, multi-monitor switching, audio, address book, session recording (explicit consent), reconnect improvements, automatic updates with signed releases.
- **P2:** unattended access with separate explicit enrollment and strong authentication, enterprise RBAC/SSO, admin dashboard, policy controls, licensing/billing, macOS/Linux hosts, mobile controllers; iOS host control is subject to OS restrictions.
- **Excluded:** hidden capture, covert control, credential capture, bypassing Windows security, arbitrary command execution, stealth persistence, unapproved recording, cloning AnyDesk branding or proprietary assets.

### Baseline decisions requiring product-owner review
Windows 11 x64 is the primary test platform; Windows 10 22H2 x64 is compatibility-only where OS servicing is appropriate. One active inbound session per host; internet-assisted LAN connection (local self-hosted signaling works without public internet); no anonymous public access. RemoteDesk is a working name; no trademark clearance performed. Public-service scale, pricing, region and legal retention requirements remain undecided.

---

## 02 / Architecture and technology

### Component responsibilities
- **Desktop UI:** Qt 6 + Qt Quick/QML; home/device ID, connect form, approval dialog, viewer, settings and session history. One native application package contains both roles. C++ owns authorization enforcement, networking and platform operations; QML never directly injects input.
- **Native core:** C++20, MSVC, CMake + Ninja, vcpkg manifest; Win32, DXGI Desktop Duplication, D3D11 and Media Foundation where supported. Use RAII, COM smart pointers, explicit typed and bounded interfaces, and GPU-backed Qt Quick scene graph rendering when validated. Keep QML view models separate from native engine. Build libwebrtc using its supported toolchain and pin the revision; validate MSVC/Clang ABI and CRT compatibility before integration.
- **Media:** WebRTC video tracks + DTLS-protected data channels. H.264 preferred where hardware support, interoperability and licensing are confirmed; VP8 baseline/fallback; VP9 and AV1 deferred until measured need. Pinned native C++ libwebrtc with reviewed adapter selected by proof of concept; do not implement cryptography or codecs from scratch.
- **Signaling:** Rust/Axum + Tokio HTTP and WebSocket service, TLS 1.3 preferred (TLS 1.2 only if documented compatibility requires it), device enrollment, presence, consent, session authorization and ICE exchange. Never ingest screen media or input content.
- **Persistence:** PostgreSQL with migrations and SQLx or equivalent; Redis for TTL presence, rate limits, distributed session leases and ephemeral routing. Start with one signaling replica; scale out only with validated cross-instance routing and atomic leases.
- **Relay:** coturn STUN/TURN; authenticated short-lived credentials. Direct ICE candidate pairs preferred, relay fallback. TURN forwards encrypted peer traffic; it is not a screen recording or remote execution server.
- **Deployment:** Docker Compose for server, database, Redis or Valkey (choose one after license review), coturn and Nginx TLS reverse proxy; Windows client built natively with MSVC toolchain. Cloud provider agnostic. Python + pytest/uv may support fixture generation, benchmark analysis and operations; no Python service or runtime in the MVP client. React/TypeScript administration portal is P2, not part of the native desktop.

### Backend design choices
- Start with a Rust modular monolith (Axum, Tokio, Tower, Serde, SQLx, tracing); use separate authentication, devices, presence, sessions, signaling, relay and audit modules. Keep media off this control plane. Use Rustls for outbound TLS as applicable; terminate public HTTPS at Nginx with a protected upstream.
- Use JSON for versioned signaling and input in MVP; Protobuf/Prost is a later option only if measured benefits justify migration. Do not maintain parallel protocol formats without an ADR. SQLite is optional for local non-secret history only; defer if Qt settings suffice.
- Python, Node.js and Go are not core production dependencies. Avoid microservices and Kubernetes until scale evidence requires them.

### Data flow and trust boundaries
1. Both clients authenticate to signaling over HTTPS/WSS using enrolled device keys and short-lived tokens. Server routes requests to the intended online host.
2. Host authorizes the controller and exact permission set. The server atomically allocates the session lease and delivers a signed, expiring authorization bound to both device keys and a session ID.
3. Peers exchange authenticated SDP/ICE; verify peer identity and DTLS certificate fingerprint binding before enabling media or input. ICE selects a direct route or TURN relay.
4. Host sends video; controller sends approved input over authenticated data channels. Host independently enforces permissions and state for every action.
5. End, revoke, expiry or loss of liveness closes channels, releases pressed keys/buttons, stops capture and writes a minimal audit event.

**Architecture principle:** signaling is a trusted authorization service in MVP, but peers verify signed identity/session bindings. Do not claim that media encryption alone prevents a malicious signaling service from substituting peers. Document trust assumptions and threat model.

---

## 03 / Device identity and connection lifecycle

### Identity and discovery
- **ID-01** On first launch generate a cryptographic device key pair using an established library. Enroll via a single-use, short-lived operator enrollment code (admin CLI initially). Server assigns a random nine-digit ID in 100000000-999999999 with unique DB constraint and bounded retry; persist across normal restarts.
- **ID-02** Store private keys/tokens with Windows DPAPI or Windows Credential Manager under the current user; never store secrets in plaintext config or logs. Re-enrollment/key rotation or revocation must require operator authorization and invalidate old credentials.
- **ID-03** Display device name, ID, authenticated presence and server endpoint. Do not expose a public device directory, owner metadata or enumeration API. Rate-limit lookups; unauthenticated callers cannot request sessions.
- **ID-04** Client refreshes expiring credentials via proof of device key possession. Use cryptographic challenge-response, nonce expiry and replay prevention; server-side account/operator access must use strong authentication.

### Session workflow
- **SE-01** Controller enters a valid ID and clicks Connect. Validate locally and on server. Do not accept self-connection. Request contains controller identity, requested mode, target and unique request ID. Host receives verified device name/ID, permission choices and accept/deny controls.
- **SE-02** Pending request expires after 60 seconds by default; cancellation or denial never starts capture or injection. Host approval cannot exceed requested permissions. Show view-only selected by default; explicit control opt-in required.
- **SE-03** Enforce one active host session via atomic server lease plus local state. Simultaneous requests cannot create multiple approved sessions. Bind authorization to session, devices, permissions, expiry and protocol version; reject wrong role, stale or replayed messages.
- **SE-04** Use states: Idle -> Requesting/PendingConsent -> Approved -> Negotiating -> Active -> Closing -> Ended. Denied, Expired, Busy, Failed and Cancelled are terminal alternatives. Invalid transitions fail closed. New permissions require host approval; local revocation takes effect immediately.
- **SE-05** Heartbeat every 10 seconds; expire presence after 30 seconds. If peer/control-channel liveness is lost or signaling authorization cannot be refreshed, suspend input and capture; allow brief connection recovery only within the same valid consent and lease. End after 30 seconds without recovery; any new session needs new consent.
- **SE-06** Local Stop, viewer Disconnect, app exit, session expiry, key revocation, screen lock, user switch and secure desktop transition stop capture and input. Closing is idempotent. Cleanup happens even if the server is unreachable. Set maximum active authorization lease (proposed 8 hours), requiring fresh consent after expiry.

**Acceptance:** two enrolled clients connect by ID; reject, timeout, cancel, busy, revoke, lock and stale-token tests show zero unauthorized frames/input and no orphaned active leases.

---

## 04 / Screen capture, encoding and rendering

### Host capture
- **VID-01** Capture a selected physical display using DXGI Desktop Duplication in the current interactive user session. Enumerate outputs with stable identifiers; handle resolution, rotation, DPI, monitor removal and access-lost events. Start only after local consent and authenticated session activation.
- **VID-02** Release acquired DXGI frames and GPU/COM resources deterministically. Prefer GPU paths and avoid expensive full-frame CPU copies. Treat protected content, unsupported capture and secure desktop as unavailable; never bypass OS protections. Stop when host session ends.
- **VID-03** Negotiate resolution, codec, pixel format, frame rate and display geometry. Support a 720p/30 fps baseline target and 1080p/30 fps quality mode, with 1080p/60 fps as a stretch target on reference hardware. Scale down dynamically when bandwidth or CPU budget is exceeded; preserve aspect ratio and text legibility.
- **VID-04** Encode negotiated H.264 or VP8 via an established implementation; evaluate hardware acceleration and software fallback. Ensure both sides share a supported profile and decoder. Handle keyframe requests, loss recovery, timestamps and color conversion (BGRA/NV12/I420 as applicable). Do not ship unreviewed codec dependencies.

### Transport and viewer
- **VID-05** Transmit encoded video over WebRTC RTP; use RTCP feedback/congestion control from the library. Bounded latest-frame queues drop stale frames rather than increasing latency. No base64 video over signaling, no disk screenshots, and no frame content in logs.
- **VID-06** Decode on controller and render via validated GPU-backed Qt Quick renderer with a bounded frame handoff. Maintain fit-to-window/full-screen, aspect ratio, correct rotated display and cursor representation; show placeholder until first valid frame.
- **VID-07** Show connection path, FPS, resolution, estimated RTT and quality setting (Auto/Low/Balanced/High). When stream stalls, show a frozen/connection-lost overlay and disable input until active again. Never present stale image as live.
- **VID-08** Coordinate display generation changes with input mapping; reject stale generation input until current geometry is acknowledged. Expose only the selected display; multiple display switching during a session is deferred unless separately validated.

### Proof-of-concept exit gate
Demonstrate native capture -> encoder -> real WebRTC peer -> decoder -> Qt Quick renderer between two Windows devices. Run for 15 minutes at 720p/30 fps target; record CPU, bandwidth, latency, frame drops and library/build versions. Prove data channel and native thread/resource shutdown separately. If the candidate stack fails, write an architecture decision record (ADR) and propose a maintained substitute; do not silently change the stack or label mock streaming complete.

---

## 05 / Input control and desktop experience

### Host input requirements
- **IN-01** Accept keyboard down/up, mouse move, left/right/middle button down/up, vertical/horizontal wheel events from the active authorized controller only. Host checks session state, peer identity, permission, selected display generation, event bounds and sequence validity before executing.
- **IN-02** Use documented Win32 `SendInput` through a small audited C++ platform adapter. Respect UIPI, integrity levels and OS access restrictions. No service running as SYSTEM, secure desktop injection, password automation, elevation bypass or Ctrl+Alt+Del emulation in MVP. Report unavailable controls clearly.
- **IN-03** Map controller viewport coordinates to normalized selected-display coordinates, including letterbox rejection, DPI, rotation and virtual-desktop origin. Host clamps/rejects invalid coordinates; no clicks outside the authorized display.
- **IN-04** Use reliable ordered data channel for key/button transitions and wheel; optional unordered lossy channel for pointer movement with sequence/timestamp and bounded rate. Reject malformed/oversized messages. Release all remotely pressed keys/buttons on focus loss, revoke, disconnect or timeout; avoid stuck input.
- **IN-05** Default view-only; enable control only via explicit local approval. Host can locally toggle to view-only without server round-trip and stop immediately. Do not suppress local input; do not send input when controller viewer lacks focus or when a modal/settings dialog is active.

### UI screens and accessibility
- **UI-01 Home:** RemoteDesk branding, device ID with copy, connection status, remote ID input, Connect, settings and help. Validation/error text accessible; mask sensitive data in diagnostic exports.
- **UI-02 Approval:** verified caller name and ID, requested capabilities, view-only/control selection, countdown, Accept/Deny. Never use a countdown to auto-accept; closing the dialog denies.
- **UI-03 Host session:** persistent visible active-session banner/indicator showing peer, duration and permissions; Stop and Revoke Control remain reachable. Closing or hiding the application must not silently maintain remote access.
- **UI-04 Viewer:** remote display, toolbar with disconnect, fullscreen, quality, control state, connection type and stats; show negotiation/error/reconnecting states. Keyboard shortcuts must not trap local keyboard focus; provide clear escape from full screen.
- **UI-05 Settings/history:** endpoint configuration, device name, enrollment/revocation instructions, diagnostics, privacy information, recent session metadata. No credentials or media in history. Light/dark themes, accessible labels, keyboard navigation, high-DPI support and clear status text (not color alone).

**Acceptance:** typing into Notepad, drag/drop within a test application, scrolling and clicks at different DPI scales work; view-only or revoked sessions cannot inject; forced disconnect leaves no stuck keys; host can always stop locally.

---

## 06 / Network and protocol contract

### Signaling transport
- **NET-01** Use versioned JSON over WSS for control-plane messages and HTTPS for enrollment, authentication and health. Authenticate socket before any lookup or routing. Define message limits (proposed 64 KiB signaling envelope, 1 KiB input event) and strict typed deserialization; reject unknown critical fields/versions, malformed payloads and excessive candidates.
- **NET-02** Common envelope: `v`, `type`, `request_id`, `session_id` (where assigned), `seq`, `sent_at`, `payload`. Server derives sender from authenticated connection, not a claimed identity. Use UUIDs for request/session IDs; protocol messages have correlation and stable error codes.
- **NET-03** Message families: `presence.update`, `session.request`, `session.pending`, `session.accept`, `session.deny`, `session.cancel`, `session.authorized`, `webrtc.offer`, `webrtc.answer`, `webrtc.ice`, `session.revoke`, `session.end`, `session.heartbeat`, `error`. SDP/ICE forwarded only after approved session and only to bound participants.
- **NET-04** Data channel types: `input.key`, `input.button`, `input.move`, `input.wheel`, `input.release_all`, `display.geometry`, `display.ack`, `control.state`, `ping/pong`. No remote shell, executable upload, arbitrary RPC or clipboard/file payload in MVP. Use separate control and media paths.
- **NET-05** ICE/STUN/TURN configuration supplied by authenticated server; per-session TURN credentials expire, obey quotas and cannot be used as an open relay. Support UDP direct/relay plus TCP/TLS TURN fallback where validated. Use ICE restart only under a still-authorized session and recheck peer binding.
- **NET-06** Retry signaling with bounded exponential backoff and jitter; distinguish offline, busy, denied, expired, version mismatch, auth failure, relay failure and capture failure. Errors must not leak secrets or private endpoint details to unrelated clients.

### Proposed HTTP surface (version 1)
- `POST /v1/enrollment/challenge` and `POST /v1/enrollment/complete` - single-use code, key registration, proof of possession.
- `POST /v1/auth/challenge` and `POST /v1/auth/token` - issue nonce and exchange signed proof for short-lived access token.
- `GET /v1/ws` - authenticated WebSocket upgrade; use authorization header, not query-string secrets.
- `GET /health/live` and `GET /health/ready` - liveness and dependency readiness, no secret disclosure.
- `GET /metrics` - restricted operational metrics, never public. Device management/revocation via authenticated operator CLI for MVP.

**Contract deliverables:** OpenAPI for HTTP, JSON Schema or equivalent typed contracts for WSS/data channels, state transition table, error catalog, examples and compatibility tests. Pin major protocol version; reject incompatible versions before consent.

---

## 07 / Data model and backend services

### PostgreSQL schema (proposed logical design)
- `devices`: id UUID PK, public_device_id CHAR(9) UNIQUE, display_name, public_key, key_version, status (active/revoked), created_at, updated_at, revoked_at. Never persist private keys. Validate ID format; index status and ID.
- `enrollment_codes`: id UUID PK, code_hash, expires_at, consumed_at, created_by. One-time consumption in transaction; store hash, not raw code. Operator creates codes via authenticated CLI.
- `sessions`: id UUID PK, controller_device_id FK, host_device_id FK, requested_permissions, granted_permissions, state, requested_at, approved_at, started_at, ended_at, end_reason, auth_expires_at. Unique active host lease (transactional partial index or equivalent); enforce different host/controller.
- `audit_events`: id UUID PK, event_type, actor_device_id nullable FK, session_id nullable FK, created_at, outcome, sanitized metadata. Append-only to normal service role; retention job runs under constrained role. No SDP, ICE, video, key events or raw tokens.
- `device_credentials` (only if refresh tokens are used): id UUID PK, device_id FK, token_hash, expires_at, revoked_at, created_at. Rotation and revocation must be atomic. Prefer key proof rather than long-lived bearer tokens.

### Redis ephemeral state
- Presence keys with 30-second TTL, socket routing and node ownership; rate-limit counters; pending request expiries and idempotency keys. Store only minimal opaque references.
- Session lease acquisition/renewal is atomic; reconcile PostgreSQL and Redis on startup or disconnect. PostgreSQL holds authoritative lifecycle/audit record; a cache miss cannot authorize access. If coordination fails, refuse new sessions and suspend invalid existing authorization.
- Multi-instance deployment is P1 until routing, fan-out and lock failure tests are implemented. Do not assume Redis alone guarantees exactly-once delivery.

### Data governance and operations
- **DB-01** Use versioned SQL migrations, foreign keys, constraints and parameterized queries. Use UTC timestamps; document backup/restore. Development seed creates only synthetic test identities, never default production secrets.
- **DB-02** Proposed audit retention: 30 days configurable; session metadata 90 days configurable, subject to legal/customer review. Implement scheduled cleanup and operator export of authorized metadata. No media, keystroke, file or clipboard persistence.
- **DB-03** Publish metrics for active/pending sessions, direct/relay ratio, error types, handshake latency and resource use. Avoid high-cardinality device ID/IP labels. Log correlation IDs and sanitized errors; restrict logs, encrypt backups and test restoration.

**Acceptance:** collision, concurrent approval, token replay, revocation, cache outage and migration/restore tests pass. Database and logs contain no captured content or raw credentials.

---

## 08 / Security, privacy and abuse prevention

### Mandatory security controls
- **SEC-01** Threat model STRIDE-style trust boundaries: malicious controller, impersonated host, compromised signaling, replay, session hijacking, input injection, denial of service, open relay, local secret theft, dependency compromise. Document residual risks; security review required before public deployment.
- **SEC-02** Use TLS certificate validation for signaling; never disable validation in release builds. Use WebRTC DTLS-SRTP for media and DTLS/SCTP for data. Authenticate device identities, sign/bind session authorization and authenticate exchanged DTLS fingerprints; validate binding before enabling capture/input. Use vetted libraries and OS CSPRNG, no custom cryptography.
- **SEC-03** Enforce least privilege in client/server. Host authorization is local and fail-closed. Bind grants to device pair, permission, protocol, session and expiry; validate every request and every input message. Local stop and revocation must work offline. No production debug bypass, master password, backdoor or static universal credential.
- **SEC-04** Device enrollment is operator-controlled; default closed deployment. Short-lived access tokens (proposed 15 min), replay-resistant nonce challenges (60 s), expiring approvals, bounded retries and revocable device keys. Require authenticated admin CLI; protect administrative actions with operator MFA at production identity boundary.
- **SEC-05** Rate-limit requests per device and IP (initial proposed 5 connection requests/minute/device, 20/minute/IP; tune for shared NAT); cap pending requests, concurrent sessions and relay bandwidth. Cooldown repeated denied callers; allow host to block a caller. No public ID enumeration, unsolicited auto-accept or unauthenticated TURN allocation.
- **SEC-06** Reject unknown sessions, out-of-order critical transitions, invalid permissions, invalid JSON, oversized payloads, stale data and wrong peer/role. Test fuzzing and malformed message handling. Bounded queues/timeouts and memory use; server does not execute client-provided commands.
- **SEC-07** Redact credentials, content and sensitive network addresses in normal logs. Store keys using Windows protection and server secrets in a secret store; rotate signing/TURN credentials with documented overlap. Never commit `.env`, certificates, tokens or private keys.
- **SEC-08** Dependency lockfiles, vulnerability and license scanning, SBOM, review of C++ lifetime/thread safety and unsafe Rust/FFI, signed release artifacts, reproducible build instructions. Update mechanism deferred; manual upgrades verify signatures and preserve/revoke identity explicitly. No silent install or auto-start in MVP.

### Consent and release rules
Consent must be explicit, time-bounded and revocable; active host indicator cannot be disabled. View-only prohibits input. Recording, unattended access, clipboard and file transfer are disabled in MVP. Future features require separate permission model, security review and user-visible indicators. Do not test on systems without authorization. No release if any known critical/high exploitable security issue remains unresolved.

---

## 09 / Performance, reliability and compatibility

All numbers below are provisional acceptance targets on two Windows 11 x64 PCs with 4+ logical cores, 8 GB RAM, supported D3D11 GPU, 1080p display; record actual hardware, OS build, driver, codec, resolution and network conditions. Targets must be confirmed on real hardware, not inferred from mocks.

### Measurable targets
- **NFR-01** LAN baseline (1 Gbps network, RTT <=10 ms): 720p/30 fps target; sustained >=25 fps for moving desktop; p95 glass-to-glass latency <=200 ms; p95 local action-to-visible-result <=250 ms.
- **NFR-02** WAN baseline (10 Mbps down/up, 50 ms RTT, 1% random loss): auto quality maintains usable 720p stream, p95 glass-to-glass <=350 ms and p95 action-to-visible-result <=450 ms where network permits; aim <=4 Mbps average video bandwidth at 720p/30 fps for a defined desktop workload.
- **NFR-03** 1080p/30 fps best-effort mode on reference hardware; auto fallback when CPU/encoder or network cannot sustain it. Host/controller CPU each <=35% average total machine utilization and working set <=600 MB during 720p reference test (adjust only via ADR with evidence).
- **NFR-04** Connection setup p95 <=10 s from approval to first valid frame on controlled direct or relay test network; exclude human approval time. Local revoke disables new input immediately; stop capture/channel cleanup <=1 s. Forced network loss suspends input/capture within configured liveness timeout, ends within 30 s if unrecovered.
- **NFR-05** Eight-hour active session soak (within grant lifetime) with no crash, stuck input, unbounded queue or >10% sustained memory growth after warm-up. Server load test target: 100 registered online devices and 20 concurrent active sessions; report signaling throughput, CPU/RAM and relay egress separately.
- **NFR-06** Windows 11 x64 primary; validate Windows 10 22H2 x64 compatibility separately. Support standard-user install/run on an unlocked interactive desktop where feasible; document any installer privileges. No promise of Windows Server, ARM64, secure desktop, login screen, headless capture or unsupported GPU compatibility.

### Native-first optimization targets (stretch, not release guarantees)
- **NFR-07** Idle desktop working set 30–60 MiB; active 1080p session 80–150 MiB per client; compressed installer <40 MiB; cold startup <2 seconds. Track private bytes, working set and GPU allocations separately. Include all processes and required bundled runtime dependencies.
- **NFR-08** On reference hardware with supported hardware encode/decode, aim for 1080p/60 fps, <50 ms LAN glass-to-glass latency and 1–5 Mbps typical desktop content. Measure separately from baseline gates; 4K is deferred. These aggressive figures may not be achievable with Qt/libwebrtc; record evidence and agree revised targets rather than weakening core security or quality.
- **NFR-09** Report backend idle and peak RSS, CPU, memory per authenticated connection, p95 signaling latency, reconnect rate and relay egress. Proposed scale experiment: progress from 100 to 1,000 simulated online devices before defining a production SLO; do not count simulated devices as validated real media sessions.

### Measurement and failure behavior
Use a timestamped visual test pattern/high-speed recording for end-to-end latency; record monotonic timing for internal stages, report p50/p95 and sample size. Use network shaping for LAN/WAN/loss/relay profiles; define motion/text workloads and run each profile at least three times. Record quality changes, dropped frames and resource usage. Benchmark direct and forced relay separately. Limit queue depths, avoid main-thread blocking, degrade quality before failure and preserve responsive local Stop. A failed dependency must not silently permit remote access.

---

## 10 / Repository and engineering workflow

### Proposed monorepo layout
```
RemoteDesk/
  AGENTS.md
  README.md / SECURITY.md / CHANGELOG.md
  CMakeLists.txt / CMakePresets.json / vcpkg.json
  Cargo.toml / Cargo.lock / rust-toolchain.toml
  apps/desktop/
    CMakeLists.txt
    src/                  # app startup, view models, navigation
    include/              # public application interfaces
    qml/
      components/         # shared controls, status, dialogs
      views/              # home, approval, viewer, settings, history
      themes/             # tokens, light/dark
    resources/ / translations/ / tests/
  engine/
    CMakeLists.txt
    core/                 # state, session, permission policy
    capture/              # capture abstraction
    media/                # codec, frames, renderer
    input/                # scoped input handling
    transport/            # libwebrtc, WSS, ICE
    identity/ / security/ # credentials, verification
    platform/windows/     # Win32, DXGI, D3D11, DPAPI
    tests/
  servers/backend/
    Cargo.toml / Dockerfile
    src/
      main.rs / lib.rs / config.rs
      api/ / middleware/ / errors/
      auth/ / devices/ / presence/ / sessions/
      signaling/ / relay/ / audit/
      db/ / cache/ / telemetry/
    migrations/ / tests/ / benches/
  protocol/               # JSON schemas, fixtures, versioning
  infrastructure/         # compose, nginx, coturn, DB, metrics
  installer/windows/      # WiX, packaging/signing
  tools/python/           # optional pyproject, scripts, pytest
  tests/                  # integration, e2e, performance, security
  docs/                   # ADRs, API, threat model, ops, traceability
  cmake/ / scripts/ / .github/workflows/
  .env.example / .gitignore / THIRD_PARTY_NOTICES.md
```

### Engineering standards
- C++ file names snake_case; types PascalCase; functions lowerCamelCase; member fields use a documented consistent convention. QML component names PascalCase; Rust modules snake_case. Keep headers small, use RAII/unique ownership by default, document thread affinity and avoid raw owning pointers. Do not access QML objects from capture/network worker threads.
- Qt licensing review is mandatory (LGPL obligations or commercial license; module-specific terms); review libwebrtc, codecs, vcpkg and Redis/Valkey licenses, notices and redistribution. No proprietary or AGPL code reuse without approval. Record SBOM and versions.
- Pin C++20, Qt 6 version, MSVC/Windows SDK, CMake/Ninja, vcpkg baseline and libwebrtc commit/toolchain in build documentation. Pin Rust stable via `rust-toolchain.toml`; commit Cargo.lock. Keep platform-specific C++ behind interfaces; use CMake targets, no global include paths. Pin Python tools with uv only if used.
- Rust: `cargo fmt --all -- --check`, `cargo clippy --workspace --all-targets -- -D warnings`, `cargo test --workspace`; document platform feature flags. C++: configure/build/test using documented CMake presets (`cmake --preset windows-dev`, `cmake --build --preset windows-dev`, `ctest --preset windows-dev` after defining presets). Use GoogleTest, Qt Test, clang-format, clang-tidy and sanitizers where supported. Python: `uv run pytest` and lint only for supporting tools if present.
- Use typed errors, structured logs, cancellation tokens, RAII/resource cleanup, bounded async queues, explicit concurrency ownership. Keep unsafe code isolated and documented; no production panics for network input. Unit tests for deterministic state/permissions/protocol; integration tests with disposable dependencies.
- CI: Linux server/protocol tests and Windows native C++/Qt build, formatting/lint checks, dependency/license scanning, installer artifact and SBOM; use protected main branch and required checks. Secrets only via CI secret store; never print signing material. Provide sample config, migrations and smoke commands.

**Codex constraints:** inspect existing repository before writing; do not overwrite unrelated work. Do not invent successful builds or tests. Mock components must be named and isolated behind test/development features, never used by release path. Record blockers and exact commands/results in milestone reports.

---

## 11 / Deployment, packaging and operations

### Self-hosted infrastructure
- **OPS-01** Docker Compose includes signaling, PostgreSQL, Redis, coturn, TLS reverse proxy; pin supported image versions/digests after testing. Health checks, persistent DB volume, restart policy, least privilege, resource limits and isolated networks. Dev configuration must be distinct from production.
- **OPS-02** Expose HTTPS/WSS 443/TCP. TURN commonly 3478 UDP/TCP and 5349 TLS/TCP, plus explicitly configured relay UDP range (example 49160-49200 for small test deployment; capacity tune for production). Configure public IP/DNS, NAT mappings, certificate and firewall. PostgreSQL/Redis stay private. No inbound port forwarding needed on user desktops in normal ICE/TURN flow.
- **OPS-03** Environment config documented: `DATABASE_URL`, `REDIS_URL`, `PUBLIC_BASE_URL`, `SIGNING_KEY_PATH`, `TURN_URLS`, `TURN_SECRET_FILE`, rate limits, session limits and retention. `.env.example` placeholders only; production secrets mounted via secure files/store. Validate config at startup, fail on default/insecure settings.
- **OPS-04** Operator runbook: configure DNS/TLS, provision secrets, apply migrations, start stack, health check, create enrollment code, enroll two clients, connect and force relay, inspect sanitized logs, revoke device, rotate credentials, backup/restore and rollback. Include private LAN deployment using trusted TLS certificate.
- **OPS-05** Publish health, readiness and restricted metrics; alerts for relay failures, elevated auth failures, saturation, certificate expiry and DB backup failure. Establish resource/egress budgets; relay bandwidth is major operating cost. Actual hosting region/provider/capacity to be chosen by owner.

### Windows deliverables
- **PKG-01** Build signed x64 installer using reviewed WiX/MSI or equivalent packaging; package app EXE and required runtime DLLs/assets, not necessarily a single standalone EXE. Same app handles host/controller. Include version metadata, publisher, Start menu entry, uninstall and license notices. No background service, silent persistence or startup task in MVP.
- **PKG-02** Test clean install, upgrade preserving protected identity where intended, uninstall and fresh re-enrollment on Windows 11; test Windows 10 compatibility. Uninstall removes program files and offers explicit removal of local identity/settings; operator revocation removes server authorization.
- **PKG-03** Produce release binaries, SHA-256 checksums, SBOM and signing verification steps. Code-signing certificate and publisher identity supplied by owner; unsigned builds only for controlled development. Document manual update and rollback; automated updates are P1.

**Release gates:** successful controlled deployment and clean install on real Windows machines, no open critical/high exploitable defects, documented operational recovery, license review, trusted TLS and signed production package.

---

## 12 / Delivery milestones and Codex execution

**Technology decision gate:** C++20 is confirmed. Qt/QML, native libwebrtc, Rust/Axum, Redis or Valkey and optional Python tooling are the proposed implementation baseline, not approved measured outcomes. M1 must validate GPU texture lifetime, Qt render-thread ownership, libwebrtc ABI, encoder interoperability and license compatibility. Any fallback requires an ADR and owner approval.

Implement sequentially in small, reviewable commits/PRs. Each milestone includes tests, documentation, acceptance evidence and a list of known limitations. Earlier milestones may use synthetic input/video only in isolated tests; no unsafe shortcuts to demonstrate functionality.

- **M0 - Repository and ADRs:** inspect repo, scaffold CMake/Cargo workspaces and Qt app, write AGENTS.md, toolchain pins, threat model, protocol/state specs, dependency/license shortlist and CI. Exit: server/protocol compile and tests run; Windows build verification separately recorded.
- **M1 - Technical spike:** validate DXGI capture, codec, native WebRTC, Qt Quick rendering and data channels; benchmark two Windows devices. Exit: real 15-minute video path proof, measured results and accepted library/codec ADR. No production remote control yet.
- **M2 - Identity, consent and signaling:** migrations, enrollment, protected device credentials, presence, WSS routing, approval UI, authorization and peer binding, state machine, operator revocation. Exit: real requests accepted/denied/expired; negative tests; no media/input before consent.
- **M3 - Authorized LAN desktop:** integrate video, viewer and scoped Win32 input; local stop, permission changes and liveness fail-closed. Exit: two real Windows clients complete view-only and control tests at target LAN quality; no stuck keys or hidden sessions.
- **M4 - Internet and relay:** ICE candidate handling, direct connections across networks, coturn credentials, forced relay, TLS and network recovery. Exit: authorized session over separate networks and forced TURN, encrypted traffic validation, no open relay, correct reconnect behavior.
- **M5 - Hardening:** fuzz parsers, adversarial permission/identity tests, rate limits, resource/soak benchmarks, license/security scans, audit retention, backup/restore. Exit: agreed performance targets met or explicitly waived with evidence; no unresolved release-blocking findings.
- **M6 - MVP packaging:** signed installer pipeline, deployment runbook, user guide, accessibility checks, clean-machine installs, regression suite and release checklist. Exit: owner accepts release; publish artifacts only after signing and legal/security review.

### Start prompt to give Codex
> Read this specification and any existing AGENTS.md. Inspect the repository without overwriting unrelated files. Treat P0 requirements and security invariants as mandatory; P1/P2 are deferred. Start with M0 only: identify existing code and constraints, propose the plan and ADRs, scaffold missing components, implement the first testable slice, add tests and documentation, and run applicable commands. Report files changed, exact test outcomes, unresolved blockers, assumptions and the next milestone. Do not claim Windows or real-network tests ran if unavailable. Never deploy public infrastructure, create paid resources, introduce secrets, weaken consent, or change the baseline stack without owner approval.

### Definition of done for every milestone
Code reviewed; requirements mapped to implementation/test IDs; tests and lint pass in available environment; manual test evidence supplied where necessary; documentation/config updated; no secrets or test-only bypasses in production; known risks recorded. Do not mark an unverified requirement complete. Keep a `docs/requirements-traceability.md` matrix with requirement, owner, implementation, test, result and evidence.

---

## 13 / Verification matrix and owner decisions

### Minimum end-to-end release tests
- **T01 Identity (ID-01..04):** enroll two devices; restart preserves ID; concurrent collision retry; revoked device cannot authenticate; nonce/token replay rejected.
- **T02 Consent (FR-02, SE-01..06):** accept view-only, explicit control, deny, cancel, timeout, self/busy request and race; no frame/input before authorization.
- **T03 Video (VID-01..08):** 720p and 1080p, resize, rotation, DPI, monitor change, capture error, protected/locked desktop; no stale view represented as live.
- **T04 Input (IN-01..05):** keyboard, mouse, drag, wheel, letterbox/DPI coordinates; malformed/replayed events, wrong peer, view-only, focus loss, local revoke and disconnect; no stuck keys or OS security bypass.
- **T05 Network (NET-01..06):** same LAN, separate internet networks, forced TURN, blocked UDP fallback where supported, packet loss, disconnect, expired credentials and version mismatch. Verify peer identity/fingerprint binding and encrypted traffic without decrypting user content.
- **T06 Backend/security (DB-01..03, SEC-01..08):** atomic lease, DB/Redis failure, schema validation, token tamper, cross-session routing, brute-force/rate limits, TURN abuse, log redaction, retention, backup/restore, dependency scans.
- **T07 Performance (NFR-01..06):** repeat documented latency/quality profiles, 8-hour soak, 100 online/20 active test sessions, CPU/RAM/bandwidth, report p50/p95 and raw evidence; no mock-based performance claims.
- **T08 Release (UI-01..05, OPS-01..05, PKG-01..03):** accessibility, clean Windows install/upgrade/uninstall, private/public test deployment, signed artifacts, operator/user documentation, local Stop always visible and functional.

### Decisions before production (not blockers for M0)
- Confirm product name/trademark, ownership/license model, Windows 10 support policy, Qt license choice, codec patent/licensing and dependency redistribution obligations. Do not reuse AGPL source in a proprietary product without legal approval.
- Confirm target customers, enrollment/operator model, account/SSO roadmap, retention/privacy notice, jurisdiction, support policy, availability/scale goals, budget and relay regions.
- Provide Windows test machines, test networks, domain/TLS, deployment credentials via secret store, publisher/code-signing certificate and security review resources. The specification does not supply any of these.

### Technical references (candidate stack, not a compatibility guarantee)
- Microsoft DXGI Desktop Duplication: https://learn.microsoft.com/en-us/windows/win32/direct3ddxgi/desktop-dup-api
- Microsoft SendInput and UIPI constraints: https://learn.microsoft.com/en-us/windows/win32/api/winuser/nf-winuser-sendinput
- WebRTC peer connections: https://webrtc.org/getting-started/peer-connections
- WebRTC TURN: https://webrtc.org/getting-started/turn-server
- Native WebRTC: https://webrtc.googlesource.com/src/
- Qt licensing: https://www.qt.io/licensing/
- Qt Quick: https://doc.qt.io/qt-6/qtquick-index.html
- Axum: https://github.com/tokio-rs/axum
- coturn: https://github.com/coturn/coturn

**Document status:** proposed requirements, not implemented software. Library compatibility, licenses, test hardware and performance are unresolved until validated. Codex must report evidence rather than assume readiness.
