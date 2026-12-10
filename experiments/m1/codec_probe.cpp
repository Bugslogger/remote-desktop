#include <windows.h>
#include <mfapi.h>
#include <mfidl.h>
#include <iostream>

namespace {
class ComRuntime final {
public:
    ComRuntime() : status_(CoInitializeEx(nullptr, COINIT_MULTITHREADED)) {}
    ~ComRuntime() { if (SUCCEEDED(status_)) CoUninitialize(); }
    HRESULT status() const { return status_; }
    ComRuntime(const ComRuntime&) = delete;
    ComRuntime& operator=(const ComRuntime&) = delete;
private:
    HRESULT status_;
};
class MediaRuntime final {
public:
    MediaRuntime() : status_(MFStartup(MF_VERSION, MFSTARTUP_LITE)) {}
    ~MediaRuntime() { if (SUCCEEDED(status_)) MFShutdown(); }
    HRESULT status() const { return status_; }
    MediaRuntime(const MediaRuntime&) = delete;
    MediaRuntime& operator=(const MediaRuntime&) = delete;
private:
    HRESULT status_;
};
struct Activations {
    IMFActivate** items = nullptr;
    UINT32 count = 0;
    ~Activations() {
        for (UINT32 i = 0; i < count; ++i) if (items[i]) items[i]->Release();
        CoTaskMemFree(items);
    }
};
bool enumerate(const char* codecName, const GUID& codec, bool encoder, bool hardware) {
    MFT_REGISTER_TYPE_INFO type{MFMediaType_Video, codec};
    Activations candidates;
    const auto flags = (hardware ? MFT_ENUM_FLAG_HARDWARE :
                                   MFT_ENUM_FLAG_SYNCMFT | MFT_ENUM_FLAG_ASYNCMFT) |
                       MFT_ENUM_FLAG_SORTANDFILTER;
    const auto result = MFTEnumEx(encoder ? MFT_CATEGORY_VIDEO_ENCODER : MFT_CATEGORY_VIDEO_DECODER,
                                  flags, encoder ? nullptr : &type, encoder ? &type : nullptr,
                                  &candidates.items, &candidates.count);
    std::cout << "codec=" << codecName << " role=" << (encoder ? "encoder" : "decoder")
              << " class=" << (hardware ? "hardware" : "software")
              << " candidates=" << candidates.count << " hresult=0x" << std::hex
              << static_cast<unsigned long>(result) << std::dec << '\n';
    return SUCCEEDED(result);
}
}
int main() {
    std::cout << "Media Foundation inventory only. No encoder activation, media or interoperability test.\n"
                 "Software-class decoders may still use GPU assistance. Counts do not prove usable codecs.\n";
    ComRuntime com;
    if (FAILED(com.status())) { std::cerr << "COM initialization failed.\n"; return 1; }
    MediaRuntime media;
    if (FAILED(media.status())) { std::cerr << "Media Foundation initialization failed.\n"; return 1; }
    bool success = true;
    for (bool encoder : {true, false}) {
        for (bool hardware : {true, false}) {
            success = enumerate("H264", MFVideoFormat_H264, encoder, hardware) && success;
            success = enumerate("VP8", MFVideoFormat_VP80, encoder, hardware) && success;
        }
    }
    return success ? 0 : 1;
}
