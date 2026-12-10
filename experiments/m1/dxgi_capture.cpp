#include "dxgi_capture.h"
#include <cwchar>

namespace remotedesk::m1 {
namespace {
std::wstring monitorPath(const DXGI_OUTPUT_DESC& output) {
    DISPLAY_DEVICEW monitor{};
    monitor.cb = sizeof(monitor);
    if (!EnumDisplayDevicesW(output.DeviceName, 0, &monitor, EDD_GET_DEVICE_INTERFACE_NAME)) return {};
    return monitor.DeviceID;
}
bool sameLuid(LUID a, LUID b) { return a.HighPart == b.HighPart && a.LowPart == b.LowPart; }
class AcquiredFrame final {
public:
    explicit AcquiredFrame(ComPtr<IDXGIOutputDuplication> duplication) : duplication_(duplication) {}
    ~AcquiredFrame() { duplication_->ReleaseFrame(); }
    AcquiredFrame(const AcquiredFrame&) = delete;
    AcquiredFrame& operator=(const AcquiredFrame&) = delete;
private:
    ComPtr<IDXGIOutputDuplication> duplication_;
};
}
CaptureResult enumerateDisplays(std::vector<Display>& displays) {
    displays.clear();
    ComPtr<IDXGIFactory1> factory;
    auto result = CreateDXGIFactory1(IID_PPV_ARGS(&factory));
    if (FAILED(result)) return {CaptureStatus::DeviceFailure, result};
    for (UINT adapterIndex = 0;; ++adapterIndex) {
        ComPtr<IDXGIAdapter1> adapter;
        result = factory->EnumAdapters1(adapterIndex, &adapter);
        if (result == DXGI_ERROR_NOT_FOUND) break;
        if (FAILED(result)) { displays.clear(); return {CaptureStatus::DeviceFailure, result}; }
        DXGI_ADAPTER_DESC1 adapterDescription{};
        result = adapter->GetDesc1(&adapterDescription);
        if (FAILED(result)) { displays.clear(); return {CaptureStatus::DeviceFailure, result}; }
        for (UINT outputIndex = 0;; ++outputIndex) {
            ComPtr<IDXGIOutput> output;
            result = adapter->EnumOutputs(outputIndex, &output);
            if (result == DXGI_ERROR_NOT_FOUND) break;
            if (FAILED(result)) { displays.clear(); return {CaptureStatus::DeviceFailure, result}; }
            DXGI_OUTPUT_DESC description{};
            result = output->GetDesc(&description);
            if (FAILED(result)) { displays.clear(); return {CaptureStatus::DeviceFailure, result}; }
            if (description.AttachedToDesktop) {
                displays.push_back({adapterDescription.AdapterLuid, outputIndex, description,
                                    monitorPath(description)});
            }
        }
    }
    return {CaptureStatus::Ready}; // Enumeration does not acquire an image.
}
bool interactiveDesktopAvailable() {
    DWORD session = 0;
    if (!ProcessIdToSessionId(GetCurrentProcessId(), &session) ||
        session != WTSGetActiveConsoleSessionId()) return false;
    const auto desktop = OpenInputDesktop(0, FALSE, DESKTOP_READOBJECTS);
    if (!desktop) return false;
    wchar_t name[256]{};
    DWORD bytes = 0;
    const bool readable = GetUserObjectInformationW(desktop, UOI_NAME, name, sizeof(name), &bytes) != FALSE;
    CloseDesktop(desktop);
    return readable && _wcsicmp(name, L"Default") == 0;
}
CaptureResult DxgiCapture::start(const Display& selected) {
    if (acquiring_) return {CaptureStatus::InvalidArgument, DXGI_ERROR_INVALID_CALL};
    stop();
    if (!interactiveDesktopAvailable()) return {CaptureStatus::Unavailable, E_ACCESSDENIED};
    ComPtr<IDXGIFactory1> factory;
    auto result = CreateDXGIFactory1(IID_PPV_ARGS(&factory));
    if (FAILED(result)) return {CaptureStatus::DeviceFailure, result};
    ComPtr<IDXGIAdapter1> selectedAdapter;
    for (UINT index = 0;; ++index) {
        ComPtr<IDXGIAdapter1> adapter;
        result = factory->EnumAdapters1(index, &adapter);
        if (result == DXGI_ERROR_NOT_FOUND) return {CaptureStatus::Unavailable, result};
        if (FAILED(result)) return {CaptureStatus::DeviceFailure, result};
        DXGI_ADAPTER_DESC1 description{};
        result = adapter->GetDesc1(&description);
        if (FAILED(result)) return {CaptureStatus::DeviceFailure, result};
        if (sameLuid(description.AdapterLuid, selected.adapterLuid)) { selectedAdapter = adapter; break; }
    }
    ComPtr<IDXGIOutput> output;
    result = selectedAdapter->EnumOutputs(selected.outputIndex, &output);
    if (FAILED(result)) return {CaptureStatus::Unavailable, result};
    DXGI_OUTPUT_DESC current{};
    result = output->GetDesc(&current);
    if (FAILED(result)) return {CaptureStatus::Unavailable, result};
    if (!current.AttachedToDesktop || std::wcscmp(current.DeviceName, selected.description.DeviceName) != 0 ||
        monitorPath(current) != selected.monitorPath || current.Rotation != selected.description.Rotation ||
        !EqualRect(&current.DesktopCoordinates, &selected.description.DesktopCoordinates)) {
        return {CaptureStatus::AccessLost, DXGI_ERROR_ACCESS_LOST};
    }
    // Use the exact adapter owning this display. No WARP/other-adapter fallback.
    result = D3D11CreateDevice(selectedAdapter.Get(), D3D_DRIVER_TYPE_UNKNOWN, nullptr,
                              D3D11_CREATE_DEVICE_BGRA_SUPPORT, nullptr, 0, D3D11_SDK_VERSION,
                              &device_, nullptr, &context_);
    if (FAILED(result)) { stop(); return {CaptureStatus::DeviceFailure, result}; }
    ComPtr<IDXGIOutput1> output1;
    result = output.As(&output1);
    if (SUCCEEDED(result)) result = output1->DuplicateOutput(device_.Get(), &duplication_);
    if (FAILED(result)) { stop(); return {CaptureStatus::Unavailable, result}; }
    rotation_ = current.Rotation;
    return {CaptureStatus::Ready};
}
CaptureResult DxgiCapture::acquire(UINT timeoutMs, const std::function<void(const BorrowedFrame&)>& consumer) {
    if (!consumer || timeoutMs > 50 || acquiring_) return {CaptureStatus::InvalidArgument, E_INVALIDARG};
    if (!duplication_) return {CaptureStatus::NotStarted};
    if (!interactiveDesktopAvailable()) { stop(); return {CaptureStatus::Unavailable, E_ACCESSDENIED}; }
    DXGI_OUTDUPL_FRAME_INFO info{};
    ComPtr<IDXGIResource> resource;
    const auto result = duplication_->AcquireNextFrame(timeoutMs, &info, &resource);
    if (result == DXGI_ERROR_WAIT_TIMEOUT) return {CaptureStatus::Timeout, result};
    if (FAILED(result)) {
        stop();
        return {result == DXGI_ERROR_ACCESS_LOST ? CaptureStatus::AccessLost : CaptureStatus::DeviceFailure, result};
    }
    // Scope releases exactly once on every successful acquire, including consumer exceptions.
    // The extra COM reference keeps the duplication alive if stop() clears our members.
    const AcquiredFrame release(duplication_);
    if (!interactiveDesktopAvailable()) { stop(); return {CaptureStatus::Unavailable, E_ACCESSDENIED}; }
    if (info.ProtectedContentMaskedOut) { stop(); return {CaptureStatus::ProtectedContent, E_ACCESSDENIED}; }
    ComPtr<ID3D11Texture2D> texture;
    const auto textureResult = resource.As(&texture);
    if (FAILED(textureResult)) { stop(); return {CaptureStatus::DeviceFailure, textureResult}; }
    D3D11_TEXTURE2D_DESC description{};
    texture->GetDesc(&description);
    acquiring_ = true;
    try {
        consumer({texture.Get(), info, rotation_, description.Width, description.Height});
    } catch (...) {
        acquiring_ = false;
        stop();
        throw;
    }
    acquiring_ = false;
    return {CaptureStatus::Frame};
}
void DxgiCapture::stop() {
    duplication_.Reset();
    context_.Reset();
    device_.Reset();
    rotation_ = DXGI_MODE_ROTATION_UNSPECIFIED;
}
const char* statusName(CaptureStatus status) {
    switch (status) {
    case CaptureStatus::Ready: return "ready";
    case CaptureStatus::Frame: return "frame";
    case CaptureStatus::Timeout: return "timeout";
    case CaptureStatus::Unavailable: return "unavailable";
    case CaptureStatus::AccessLost: return "access_lost";
    case CaptureStatus::ProtectedContent: return "protected_content";
    case CaptureStatus::NotStarted: return "not_started";
    case CaptureStatus::InvalidArgument: return "invalid_argument";
    case CaptureStatus::DeviceFailure: return "device_failure";
    }
    return "unknown";
}
} // namespace remotedesk::m1
