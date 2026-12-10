# Requirements traceability

All numbered requirements remain incomplete. Unit evidence below covers only the stated subset.
Owner entries name component responsibility, not an assigned person. See milestones/m0.md for commands.

| Requirement | Owner | Implementation | Test | Result | Evidence |
|---|---|---|---|---|---|
| FR-01 | Core/backend | Pending | Pending integration/e2e | Not implemented | milestones/m0.md |
| FR-02 | Core/backend | engine/core/session_policy.* (local subset) | policy.default/consent/expiry/transitions/revoke/binding/terminals | Partial; 8 native tests pass; no adapters | milestones/m0.md |
| FR-03 | Core/backend | Pending | Pending integration/e2e | Not implemented | milestones/m0.md |
| FR-04 | Core/backend | engine/core/session_policy.* (local subset) | policy.default/consent/expiry/transitions/revoke/binding/terminals | Partial; 8 native tests pass; no adapters | milestones/m0.md |
| FR-05 | Core/backend | Pending | Pending integration/e2e | Not implemented | milestones/m0.md |
| FR-06 | Core/backend | Pending | Pending integration/e2e | Not implemented | milestones/m0.md |
| FR-07 | Core/backend | Pending | Pending integration/e2e | Not implemented | milestones/m0.md |
| ID-01 | Core/backend | Pending | Pending integration/e2e | Not implemented | milestones/m0.md |
| ID-02 | Core/backend | Pending | Pending integration/e2e | Not implemented | milestones/m0.md |
| ID-03 | Core/backend | Pending | Pending integration/e2e | Not implemented | milestones/m0.md |
| ID-04 | Core/backend | Pending | Pending integration/e2e | Not implemented | milestones/m0.md |
| SE-01 | Core/backend | engine/core/session_policy.* (local subset) | policy.default/consent/expiry/transitions/revoke/binding/terminals | Partial; 8 native tests pass; no adapters | milestones/m0.md |
| SE-02 | Core/backend | engine/core/session_policy.* (local subset) | policy.default/consent/expiry/transitions/revoke/binding/terminals | Partial; 8 native tests pass; no adapters | milestones/m0.md |
| SE-03 | Core/backend | engine/core/session_policy.* (local subset) | policy.default/consent/expiry/transitions/revoke/binding/terminals | Partial; 8 native tests pass; no adapters | milestones/m0.md |
| SE-04 | Core/backend | engine/core/session_policy.* (local subset) | policy.default/consent/expiry/transitions/revoke/binding/terminals | Partial; 8 native tests pass; no adapters | milestones/m0.md |
| SE-05 | Core/backend | SessionPolicy liveness gate only | policy.liveness | Partial; gate passes; heartbeat/recovery absent | milestones/m0.md |
| SE-06 | Core/backend | engine/core/session_policy.* (local subset) | policy.default/consent/expiry/transitions/revoke/binding/terminals | Partial; 8 native tests pass; no adapters | milestones/m0.md |
| VID-01 | Media | experiments/m1/dxgi_capture.* | Real output enumeration; capture contract test | Experimental subset only; actual acquisition/rotation/DPI/lock unverified | milestones/m1.md |
| VID-02 | Media | experiments/m1/dxgi_capture.cpp scoped COM/frame ownership | m1.capture_contract; actual GPU lifecycle tests pending | Compiled only for resource paths; not production capture | milestones/m1.md |
| VID-03 | Media | Pending | Pending integration/e2e | Not implemented | milestones/m0.md |
| VID-04 | Media | experiments/m1/codec_probe.cpp inventory only | Real MF candidate enumeration | Inventory complete; codec/encoder integration not implemented | milestones/m1.md |
| VID-05 | Media | engine/media/latest_frame.h owned-frame mailbox only | media.latest_frame ownership/concurrency/close | Mailbox tests pass; no RTP/WebRTC or DXGI-to-mailbox bridge | milestones/m1.md |
| VID-06 | Media | Pending | Pending integration/e2e | Not implemented | milestones/m0.md |
| VID-07 | Media | Pending | Pending integration/e2e | Not implemented | milestones/m0.md |
| VID-08 | Media | Pending | Pending integration/e2e | Not implemented | milestones/m0.md |
| IN-01 | Native input | engine/input/input_controller.* | input.permissions/identity/ordering/bounds | Typed boundary tested; cryptographic transport and OS execution unverified | milestones/m3.md |
| IN-02 | Native input | engine/platform/windows/send_input.* | input.windows_rejection | Adapter compiled; rejection tested; no real SendInput calls | milestones/m3.md |
| IN-03 | Native input | engine/input/geometry.* | input.geometry | Mapping tests pass; real DPI/rotation/monitor transitions pending | milestones/m3.md |
| IN-04 | Native input | InputController held-state tracking and cleanup | input.lifecycle/failure/ordering | Deterministic cleanup tests only; channel/parser/real stuck-key tests pending | milestones/m3.md |
| IN-05 | Native input | InputController local readiness/revoke gates | input.permissions/focus/lifecycle | Gating tests pass; activity monitor, OS events and UI integration pending | milestones/m3.md |
| UI-01 | Desktop | apps/desktop/Main.qml | Qt build/run pending | Offline shell only; unverified | milestones/m0.md |
| UI-02 | Desktop | Pending | Pending integration/e2e | Not implemented | milestones/m0.md |
| UI-03 | Desktop | Pending | Pending integration/e2e | Not implemented | milestones/m0.md |
| UI-04 | Desktop | Pending | Pending integration/e2e | Not implemented | milestones/m0.md |
| UI-05 | Desktop | Pending | Pending integration/e2e | Not implemented | milestones/m0.md |
| NET-01 | Core/backend | protocol/src/lib.rs (session.request only) | Rust parser negative tests | Partial; 5 parser tests pass; auth/routing absent | milestones/m0.md |
| NET-02 | Core/backend | protocol/src/lib.rs (session.request only) | Rust parser negative tests | Partial; 5 parser tests pass; auth/routing absent | milestones/m0.md |
| NET-03 | Core/backend | protocol/src/lib.rs (session.request only) | Rust parser negative tests | Partial; 5 parser tests pass; auth/routing absent | milestones/m0.md |
| NET-04 | Core/backend | Pending | Pending integration/e2e | Not implemented | milestones/m0.md |
| NET-05 | Core/backend | backend relay.rs credential primitive; relay config draft | Six relay unit tests; Compose config validation | Partial; no live issuance, ICE or relay session | milestones/m4.md |
| NET-06 | Core/backend | engine/transport/reconnect_policy.h | network.reconnect bounds/terminal/expiry/recovery tests | Scheduling tested; actual WSS/ICE recovery pending | milestones/m4.md |
| DB-01 | Backend | Pending | Pending integration/e2e | Not implemented | milestones/m0.md |
| DB-02 | Backend | Pending | Pending integration/e2e | Not implemented | milestones/m0.md |
| DB-03 | Backend | Pending | Pending integration/e2e | Not implemented | milestones/m0.md |
| SEC-01 | Core/backend | docs/threat-model.md | Security review pending | Draft only | milestones/m0.md |
| SEC-02 | Core/backend | Pending | Pending integration/e2e | Not implemented | milestones/m0.md |
| SEC-03 | Core/backend | engine/core/session_policy.* (local subset) | policy.default/consent/expiry/transitions/revoke/binding/terminals | Partial; 8 native tests pass; no adapters | milestones/m0.md |
| SEC-04 | Core/backend | Pending | Pending integration/e2e | Not implemented | milestones/m0.md |
| SEC-05 | Core/backend | Pending | Pending integration/e2e | Not implemented | milestones/m0.md |
| SEC-06 | Core/backend | protocol/src/lib.rs (session.request only) | Rust parser negative tests | Partial; 5 parser tests pass; auth/routing absent | milestones/m0.md |
| SEC-07 | Core/backend | Pending | Pending integration/e2e | Not implemented | milestones/m0.md |
| SEC-08 | Core/backend | Pending | Pending integration/e2e | Not implemented | milestones/m0.md |
| NFR-01 | Core/backend | Pending | Pending integration/e2e | Not implemented | milestones/m0.md |
| NFR-02 | Core/backend | Pending | Pending integration/e2e | Not implemented | milestones/m0.md |
| NFR-03 | Core/backend | Pending | Pending integration/e2e | Not implemented | milestones/m0.md |
| NFR-04 | Core/backend | Pending | Pending integration/e2e | Not implemented | milestones/m0.md |
| NFR-05 | Core/backend | Pending | Pending integration/e2e | Not implemented | milestones/m0.md |
| NFR-06 | Core/backend | Pending | Pending integration/e2e | Not implemented | milestones/m0.md |
| NFR-07 | Core/backend | Pending | Pending integration/e2e | Not implemented | milestones/m0.md |
| NFR-08 | Core/backend | Pending | Pending integration/e2e | Not implemented | milestones/m0.md |
| NFR-09 | Core/backend | Pending | Pending integration/e2e | Not implemented | milestones/m0.md |
| OPS-01 | Operations | infrastructure/relay local-only draft | Compose syntax/interpolation only | Partial draft; full stack and runtime unverified | milestones/m4.md |
| OPS-02 | Operations | Pending | Pending integration/e2e | Not implemented | milestones/m0.md |
| OPS-03 | Operations | Pending | Pending integration/e2e | Not implemented | milestones/m0.md |
| OPS-04 | Operations | Pending | Pending integration/e2e | Not implemented | milestones/m0.md |
| OPS-05 | Operations | Pending | Pending integration/e2e | Not implemented | milestones/m0.md |
| PKG-01 | Release | Pending | Pending integration/e2e | Not implemented | milestones/m0.md |
| PKG-02 | Release | Pending | Pending integration/e2e | Not implemented | milestones/m0.md |
| PKG-03 | Release | Pending | Pending integration/e2e | Not implemented | milestones/m0.md |
