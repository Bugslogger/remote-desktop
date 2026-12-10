# RemoteDesk development

Read docs/requirements-v2.md and docs/milestones/m0.md before changing scope.
Keep P1/P2 deferred. Work in small reviewable slices; preserve unrelated files.
C++20 is the native core; Qt/QML is UI only; Rust/Axum is the control plane.
Never capture or inject before verified identity, valid consent and an active lease.
View-only is the default. Local stop/revoke must work without the server.
No hidden sessions, security bypass, arbitrary remote execution or production mocks.
Do not deploy, publish, add secrets or change stack without owner authorization.
Record exact validation outcomes and unresolved gates; never infer real media results.
Use lowerCamelCase C++ functions, PascalCase types and trailing underscore members.
Use target-scoped CMake settings, RAII and isolated platform adapters.
Run CTest for core changes and cargo fmt/clippy/test for Rust changes.
Maintain docs/requirements-traceability.md. Never mark partial work complete.
