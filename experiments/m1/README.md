# M1 local native probes

These are isolated **Debug-only development tools**, disabled by default. They are
not linked into RemoteDesk, installed, or made available through a server route.
No peer connection, recording, input injection or production authorization exists here.

## Build and safe inventory

From F:/anydesk (or your checkout root):

```powershell
. ./scripts/enter-dev.ps1
cmake --preset m1-dev
cmake --build --preset m1-dev
ctest --preset m1-dev
./build/m1-dev/experiments/m1/m1_capture_probe.exe --list
./build/m1-dev/experiments/m1/m1_codec_probe.exe
```

`--list` only enumerates DXGI display descriptors and monitor interface availability;
it does not create a duplication or acquire an image. Output indices are snapshot
selections, not stable IDs; the adapter rechecks its adapter LUID, monitor path,
GDI source, geometry and rotation before creating duplication. Monitor interface
paths are internal and not printed; where unavailable, stable identity is unproven.

The codec probe enumerates registered Media Foundation transforms for H.264 and
VP8 and releases all activation interfaces. It does not activate codecs or process
media. A software-class decoder may use GPU assistance; a zero hardware-class
count does not establish that hardware decoding is impossible. Candidate counts
do not prove device-manager, profile, format, WebRTC or licensing compatibility.

## Explicit local-only capture test

Run manually in a visible, classic Windows console with the local owner present:

```powershell
./build/m1-dev/experiments/m1/m1_capture_probe.exe --local-capture 0 10
```

Read the display list and type `CAPTURE LOCAL` to approve the selected local display.
The capture stops on Esc/Ctrl+C, expiry (maximum 900 seconds), hidden/minimized
console, desktop unavailability, access loss or capture failure. Redirected input
is refused. Pseudoconsole hosts whose GetConsoleWindow is invisible are refused;
use a classic visible console for this experiment. No confirmation is auto-accepted.

Only metadata (frame count, timeouts, texture dimensions and stop duration) is
printed. No frame is mapped to CPU memory, saved, encoded, rendered or sent. A
static desktop naturally produces fewer updates; acquisition rate is not video FPS.
Zero acquired frames is a failure, not a successful capture result. The Stop timing
is local teardown time only; it is not peer/channel shutdown or end-to-end latency.

This experiment uses direct **local consent only**, in a standalone development
binary with no remote endpoints. It deliberately does not fabricate SessionPolicy
bindings, enrollment, grants or leases. Production capture must remain disconnected
until M2 identity/session authorization is integrated and tested.

## Resource and thread contract

- All capture operations and synchronous callbacks run on one capture thread.
- The D3D11 device is created on the adapter that owns the selected output.
- Every successful AcquireNextFrame enters a scope owning ReleaseFrame, including
  format/desktop failures and consumer exceptions. COM references use ComPtr.
- BorrowedFrame.texture expires at callback return. Do not retain it, enqueue it,
  or issue GPU work that outlives that scope. A COM reference alone does not extend
  the DXGI surface's frame lifetime after ReleaseFrame.
- The current callback reads metadata only. A future media bridge must own a copy
  or a validated GPU lease/synchronization protocol before crossing threads.
- LatestFrame<T> is an independent one-slot mailbox for **owned** frame objects;
  its tests use synthetic counters/integers only. It is not wired to DXGI textures.
- Finite acquire waits are capped at 50ms; access loss ends this experiment without
  silently resuming on another display. Re-enumeration requires a fresh local run.
- Lock/secure desktop checks are conservative. Interactive remote Windows sessions,
  rotation rendering, protected-content behavior and lock races still need testing.

See [M1 evidence and open gates](../../docs/milestones/m1.md).
