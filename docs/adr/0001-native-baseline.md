# ADR 0001: M0 native-first baseline

Status: proposed for M1 validation. C++20 is confirmed by the source requirements.

Use C++20 for local authorization/platform operations, Qt 6/QML for UI and Rust/Axum
for the trusted authorization control plane. No Python/Node runtime in the product.
Keep the deterministic policy free from platform/UI/network dependencies so it can
be tested before integrating untrusted asynchronous callbacks.

Qt 6.8.3 is a candidate development pin, not an assertion of current security support
or approved redistribution. Native libwebrtc revision/adapter remains unselected:
M1 must measure GPU lifetime, Qt rendering affinity, supported WebRTC toolchain,
ABI/CRT compatibility and codecs before adding production dependencies.
Do not invent a libwebrtc commit or install a substitute transport to show progress.

Prefer VP8 fallback; H.264 requires interoperability/hardware/licensing evidence.
Redis versus Valkey and their exact images are unresolved pending review. Neither
is added to production configuration yet. No production dependency decision is
implied by an empty integration directory.

Consequences: M0 can validate local decisions, not media or end-to-end authorization.
Fallback technology needs a separate ADR and owner review per the specification.
