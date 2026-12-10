# ADR 0003: Start M1 with isolated DXGI and capability probes

Status: implemented first slice; complete media stack decision remains open.

The owner explicitly requested starting M1 while some M0 gates remain open. Retain
the baseline C++20/Qt/native libwebrtc stack and record that overlap. The available
VS 2019 compiler can build the Win32/D3D11 portion but is not proof of Qt/WebRTC ABI
compatibility. Qt 6.8's Windows documentation lists MSVC 2022; Qt is still absent.

Use standalone opt-in Debug-only tools to inventory displays/codecs and allow
explicit, visible, local-only capture. Keep the tools out of the desktop and all
release builds. No network, recording, input or fake verified identities are added.
The local tool has its own typed confirmation and Stop; this does not implement
production session approval. No capture is run by CTest or CI.

DXGI frame ownership is deliberately synchronous at first. A borrowed surface is
valid only within an acquired-frame scope. Cross-thread Qt/WebRTC ownership must
not be approximated by retaining its COM pointer after ReleaseFrame. First prove
an owned-frame copy/fence or another documented lifetime mechanism on real GPUs.
The reusable one-slot mailbox accepts owned resources and rejects publications
after close; it does not establish GPU synchronization or safe Qt render affinity.

Native WebRTC remains unselected. Its upstream workflow uses depot_tools/GN/Ninja
and a revision-specific Chromium toolchain, which must be reconciled with the Qt
compiler/CRT. Current upstream build prerequisites can differ from historical
revisions. Do not declare an arbitrary older commit compatible or swap to browser
WebRTC, MJPEG, sockets or another stack to bypass the gate. Choose a maintained
revision/adapter and document exact toolchain/license evidence before integration.

Media Foundation inventory is a hardware/software candidate check only. It does
not select a replacement transport or establish H.264/VP8 interoperability. Keep
H.264 preference conditional on measured support/licensing and VP8 fallback from
the source specification.

References consulted:
- [DuplicateOutput](https://learn.microsoft.com/en-us/windows/win32/api/dxgi1_2/nf-dxgi1_2-idxgioutput1-duplicateoutput)
- [AcquireNextFrame](https://learn.microsoft.com/en-us/windows/win32/api/dxgi1_2/nf-dxgi1_2-idxgioutputduplication-acquirenextframe)
- [ReleaseFrame lifetime](https://learn.microsoft.com/en-us/windows/win32/api/dxgi1_2/nf-dxgi1_2-idxgioutputduplication-releaseframe)
- [MFTEnumEx](https://learn.microsoft.com/en-us/windows/win32/api/mfapi/nf-mfapi-mftenumex)
- [Qt 6.8 Windows configurations](https://doc.qt.io/qt-6.8/windows.html)
- [Native WebRTC development](https://webrtc.googlesource.com/src/+/main/docs/native-code/development/)
- [Chromium Windows prerequisites](https://chromium.googlesource.com/chromium/src/+/main/docs/windows_build_instructions.md)
