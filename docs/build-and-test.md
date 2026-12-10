# Windows build and test guide

Run these commands from PowerShell. This guide builds the current development
components; remote video, identity/signaling and remote control are not integrated.
There is no release installer yet.

## Prerequisites

| Component | Requirement |
|---|---|
| Windows | Windows x64 with an installed Windows SDK |
| Native compiler | MSVC C++ Build Tools; VS 2019 was verified for the native components |
| Build tools | CMake 3.20 or newer and Ninja; the development script finds the VS-bundled tools |
| Rust | Rust 1.93.0 with rustfmt and Clippy, pinned in rust-toolchain.toml |
| Desktop GUI only | Qt 6.8.3 MSVC x64, Quick/QuickControls2, and matching MSVC 2022 tools |

Qt is not required for the core or M1 probe builds. The GUI build has not been
verified in this workspace because Qt is missing. Native WebRTC is not integrated.
See [toolchain status](toolchains.md) for outstanding compatibility decisions.

## 1. Load the development environment

```powershell
Set-Location F:\anydesk
. .\scripts\enter-dev.ps1
```

The dot followed by a space runs the script in your current PowerShell session.
Repeat this step in each new terminal. Adjust the checkout path if necessary.

The script imports the installed x64 MSVC environment and locates CMake/Ninja.
If `.tools\cargo\bin\cargo.exe` exists, it also selects the workspace-local Cargo
and rustup directories. Otherwise, Rust must already be available on your PATH.
It does not install missing tools or change your permanent user PATH.

Check tool discovery:

```powershell
cmake --version
ninja --version
cargo --version
rustc --version
```

Run the remaining commands one at a time. Resolve a failed command before continuing;
PowerShell does not automatically stop a pasted sequence after a native command fails.

## 2. Build and test native components

Use the M1 development preset to include the core, input components and isolated
Windows capture/codec probes:

```powershell
cmake --preset m1-dev
cmake --build --preset m1-dev
ctest --preset m1-dev
```

The first command configures a Ninja Debug build, the second compiles it, and the
third runs tests with failure output enabled. Artifacts are written to
`build\m1-dev\`. The M1 tools are deliberately rejected in Release configurations.

For a smaller build without the M1 capture/codec probes:

```powershell
cmake --preset core-dev
cmake --build --preset core-dev
ctest --preset core-dev
```

Artifacts for this preset are written to `build\core-dev\`.

Run only the input or reconnect tests after configuring/building the relevant preset:

```powershell
ctest --preset m1-dev -R '^input\.'
ctest --preset m1-dev -R '^network\.'
```

The tests use recording sinks or invalid requests that fail before Windows input
injection. They do not type, click or acquire screen images.

## 3. Build and check the Rust backend

```powershell
cargo build --workspace --locked
cargo fmt --all -- --check
cargo clippy --workspace --all-targets --locked -- -D warnings
cargo test --workspace --locked
```

These commands build the backend/protocol workspace, check formatting, reject Clippy
warnings and run Rust tests. `--locked` preserves the committed dependency resolution
in Cargo.lock. Rust artifacts are written to `target\debug\`.

If formatting fails, apply formatting and repeat the check:

```powershell
cargo fmt --all
cargo fmt --all -- --check
```

To run the current health-only backend:

```powershell
cargo run -p remotedesk-backend --locked
```

It listens only on `127.0.0.1:8080`. Press Ctrl+C to stop. In another terminal:

```powershell
curl.exe -i http://127.0.0.1:8080/health/live
curl.exe -i http://127.0.0.1:8080/health/ready
```

Expected responses are **200** for liveness and **503** for readiness. Readiness is
deliberately unavailable until real dependencies and authorization are initialized.
Session, enrollment, WebSocket and TURN credential routes are not implemented.

## 4. Inspect local display and codec capabilities

After building `m1-dev`:

```powershell
.\build\m1-dev\experiments\m1\m1_capture_probe.exe --list
.\build\m1-dev\experiments\m1\m1_codec_probe.exe
```

These commands enumerate display metadata and codec candidates. They do not capture,
encode, render, save or transmit screen images. Candidate counts do not prove codec
performance or compatibility. For an explicitly approved manual local capture test,
follow the [M1 probe instructions](../experiments/m1/README.md).

## 5. Build the desktop GUI when Qt is installed

Install the prerequisites listed above, load the matching MSVC environment, then
set your actual Qt installation prefix. This example path may differ on your machine:

```powershell
$env:CMAKE_PREFIX_PATH = 'C:\Qt\6.8.3\msvc2022_64'
$env:PATH = "$env:CMAKE_PREFIX_PATH\bin;$env:PATH"

cmake --preset windows-dev
cmake --build --preset windows-dev
ctest --preset windows-dev

.\build\windows-dev\apps\desktop\remotedesk.exe
```

Adding Qt's bin directory makes its development DLLs available when launching from
this terminal. This is a development launch, not a packaged/distributable build.
The application is currently an offline shell with connection controls disabled.

## Troubleshooting and verification status

| Symptom | Action |
|---|---|
| Compiler, CMake, Ninja or Cargo not found | Load enter-dev.ps1 again; check the prerequisite installation and selected toolchain |
| Qt6Config.cmake not found | Install exactly Qt 6.8.3 and set CMAKE_PREFIX_PATH, or use core-dev/m1-dev without Qt |
| Compiler changed since a previous configure | Use a fresh build directory with `cmake --preset windows-dev -B build/windows-dev-fresh`, then build/test that directory directly |
| Rust formatting check fails | Run cargo fmt --all, review the changes, then repeat the check |
| A test fails | Read CTest/Cargo failure output; passing compilation alone does not mean tests passed |
| Backend cannot bind port 8080 | Stop the conflicting process you own before restarting the backend |
| Readiness returns 503 | Expected for the current development skeleton |

For the fresh-directory example:

```powershell
cmake --build build/windows-dev-fresh
ctest --test-dir build/windows-dev-fresh --output-on-failure
```

The most recently recorded M4 validation passed **22 native tests** with `m1-dev`
and **12 Rust tests**, plus Rust formatting/Clippy checks. These are prior results,
not a new test run performed while writing this guide. Test counts can change.
The GUI, real peer video, remote control and internet/relay acceptance tests remain
unverified. See the [M4 report](milestones/m4.md) for exact previous evidence.
