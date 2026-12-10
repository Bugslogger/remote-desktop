# RemoteDesk

Windows-first, consent-based remote desktop project. **M1/M3/M4 component work started; no working remote desktop yet.**
The same future application will host and control, with explicit local approval, view-only by default and immediate local stop.

Implemented: C++20 deterministic consent policy, negative tests, Qt/QML offline shell,
Rust/Axum loopback health service and strict initial session-request contract.
No enrollment, production capture, codec integration, WebRTC or deployment is implemented.
M3 adds a tested input controller and an internal Windows input adapter; neither is
connected to the app or a network session. Remote control is not enabled.
Initial M0 verification: 8 native tests and 6 Rust tests pass; Rust formatting/Clippy pass.
M1 adds an isolated DXGI capture experiment, codec inventory and owned-frame mailbox;
its 12 native tests pass. No screen capture or real media benchmark has been run.
With the M3 input slice, the m1-dev suite now passes 21 native tests, including nine
input cases. These tests do not inject real keyboard or mouse input.
M4 adds dormant TURN credential generation, native reconnect scheduling and a local
relay configuration draft. Current checks pass 22 native and 12 Rust tests; Rust
formatting/Clippy and Compose configuration validation pass. No relay was started.
Qt configure is blocked by the missing Qt development package, so the shell is unverified.

## Build and check

See the [Windows build and test guide](docs/build-and-test.md) for prerequisites,
step-by-step commands, output locations and troubleshooting.

Install MSVC C++ Build Tools + Windows SDK, CMake >=3.20 and Ninja. Rust is pinned in
rust-toolchain.toml. Qt 6.8.3 MSVC x64 is required only for the shell; see docs/toolchains.md.
In PowerShell from the repository root:

```powershell
. ./scripts/enter-dev.ps1
cmake --preset core-dev
cmake --build --preset core-dev
ctest --preset core-dev
cargo fmt --all -- --check
cargo clippy --workspace --all-targets --locked -- -D warnings
cargo test --workspace --locked
```

With Qt installed and its prefix in `CMAKE_PREFIX_PATH`:

```powershell
cmake --preset windows-dev
cmake --build --preset windows-dev
ctest --preset windows-dev
./build/windows-dev/apps/desktop/remotedesk.exe
```

`cargo run -p remotedesk-backend --locked` binds only `127.0.0.1:8080`.
`GET /health/live` returns 200, `/health/ready` returns 503 because real dependencies
are not initialized. All other routes return 404. This is a development skeleton.

Read [M0 analysis and evidence](docs/milestones/m0.md),
[M1 work and evidence](docs/milestones/m1.md),
[M3 input implementation and remaining gates](docs/milestones/m3.md),
[M4 relay work and remaining gates](docs/milestones/m4.md),
[protocol/state contract](docs/protocol.md), [threat model](docs/threat-model.md),
[traceability](docs/requirements-traceability.md) and [source requirements](docs/requirements-v2.md).

For the development-only native probes, see [M1 instructions](experiments/m1/README.md).
