# Dependency and license review shortlist

This is an inventory for review, not legal approval or complete redistribution notices.
The owner has not selected the project's license or publisher identity.

| Candidate | Review required before redistribution |
|---|---|
| Qt Quick/Controls | Module/version-specific LGPL/GPL/commercial obligations, dynamic linking, replacement/relinking and notices |
| Native libwebrtc | Revision/license inventory, third-party notices, codec dependencies and toolchain |
| H.264 / VP8 | Codec/patent, hardware/software and distribution terms |
| Rust dependencies | Exact Cargo.lock license/vulnerability scan and generated notices/SBOM |
| PostgreSQL | Version-specific notices and image inventory |
| Redis / Valkey | Choose after version/license review; not selected |
| coturn / Nginx | Version/image-specific licenses, TLS dependencies, notices |
| MSVC runtime / Windows SDK | Redistribution eligibility and required runtime packaging |
| WiX | Version and extension terms before installer integration |

No proprietary AnyDesk code, protocol or assets are used. No AGPL dependency is
approved. Release cannot proceed on the basis of this shortlist.

M4 adds pinned hmac 0.12.1, sha1 0.10.6 and base64 0.22.1 to Cargo.lock. These are
implementation dependencies, not a completed license/security review. SHA1 is used
only within coturn REST HMAC interoperability, not as a signature or password hash.
