# Toolchains and dependency review

Development candidates, not approved release pins:

| Component | Selection | Verification |
|---|---|---|
| Native language | C++20 | Confirmed requirement |
| Rust | 1.93.0, minimal + rustfmt/clippy | rust-toolchain.toml; local-only install in .tools |
| Axum/Tokio | 0.8.8 / 1.49.0 | Exact manifest versions; Cargo.lock records transitives |
| Qt | 6.8.3, Quick + QuickControls2 | Exact CMake request; local install absent |
| Primary compiler | VS 2022 MSVC x64 | Candidate for Qt; not installed/verified here |
| Available fallback compiler | VS 2019 14.29.30133 | Core-only validation; not proof of Qt/libwebrtc ABI |
| Available CMake | VS-bundled 3.20.21032501-MSVC_2 | Core presets; modern release tooling still needs review |
| Windows SDK | Usable installed SDK resolved by vcvars | Core build/link passed; exact release pin pending |
| vcpkg | Not integrated | Baseline pending dependency review; no manifest that floats dependencies |
| libwebrtc | Pending M1 adapter/revision selection | No fake transport or codec dependency |

Workspace-local Rust setup does not modify user PATH. Dot-source scripts/enter-dev.ps1
to import the installed VS environment and optional .tools Rust installation.
For a clean machine, install Rust 1.93.0 with rustup and the two components or allow
rustup to read rust-toolchain.toml. Commit Cargo.lock; validate with --locked.
Do not use the development shell's old MSVC as evidence of libwebrtc compatibility.

Release needs exact validated MSVC/SDK/CMake/Ninja/vcpkg/WebRTC revisions, dependency
audits, SBOM, legal review and reproducibility evidence. CI is an initial check pipeline,
not a signed installer or full security/license scan pipeline.

API references consulted for scaffolding:
- https://docs.rs/axum/0.8.8/axum/
- https://doc.qt.io/qt-6/qt-add-qml-module.html
