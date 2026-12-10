#pragma once
#include <d3d11.h>
#include <dxgi1_2.h>
#include <wrl/client.h>
#include <functional>
#include <string>
#include <vector>

namespace remotedesk::m1 {
using Microsoft::WRL::ComPtr;
struct Display {
    LUID adapterLuid{};
    UINT outputIndex = 0;
    DXGI_OUTPUT_DESC description{};
    // PnP monitor interface path when available; fallback GDI name is topology-only.
    std::wstring monitorPath;
};
enum class CaptureStatus { Ready, Frame, Timeout, Unavailable, AccessLost, ProtectedContent,
                           NotStarted, InvalidArgument, DeviceFailure };
struct CaptureResult {
    CaptureStatus status;
    HRESULT nativeCode = S_OK;
};
struct BorrowedFrame {
    // Borrowed exclusively for the synchronous consumer call. No retaining,
    // queuing, cross-thread access or GPU work surviving callback return.
    ID3D11Texture2D* texture;
    DXGI_OUTDUPL_FRAME_INFO info;
    DXGI_MODE_ROTATION rotation;
    UINT width;
    UINT height;
};

CaptureResult enumerateDisplays(std::vector<Display>& displays);
bool interactiveDesktopAvailable();

// M1 local-only experiment. The eventual production adapter must enforce verified
// session authorization on its own engine thread; this is NOT that adapter.
// All methods, destruction and consumer calls belong to one capture thread.
class DxgiCapture final {
public:
    DxgiCapture() = default;
    ~DxgiCapture() { stop(); }
    DxgiCapture(const DxgiCapture&) = delete;
    DxgiCapture& operator=(const DxgiCapture&) = delete;
    CaptureResult start(const Display& selected);
    CaptureResult acquire(UINT timeoutMs, const std::function<void(const BorrowedFrame&)>& consumer);
    void stop();
private:
    ComPtr<ID3D11Device> device_;
    ComPtr<ID3D11DeviceContext> context_;
    ComPtr<IDXGIOutputDuplication> duplication_;
    DXGI_MODE_ROTATION rotation_ = DXGI_MODE_ROTATION_UNSPECIFIED;
    bool acquiring_ = false;
};
const char* statusName(CaptureStatus status);
} // namespace remotedesk::m1
