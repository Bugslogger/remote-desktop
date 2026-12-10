#include "dxgi_capture.h"
#include <atomic>
#include <charconv>
#include <chrono>
#include <conio.h>
#include <iostream>
#include <string>
#include <string_view>
using namespace remotedesk::m1;
namespace {
std::atomic<bool> stopping{false};
BOOL WINAPI consoleControl(DWORD event) {
    if (event == CTRL_C_EVENT || event == CTRL_BREAK_EVENT || event == CTRL_CLOSE_EVENT ||
        event == CTRL_LOGOFF_EVENT || event == CTRL_SHUTDOWN_EVENT) { stopping = true; return TRUE; }
    return FALSE;
}
bool number(std::string_view text, unsigned& value) {
    const auto parsed = std::from_chars(text.data(), text.data() + text.size(), value);
    return parsed.ec == std::errc{} && parsed.ptr == text.data() + text.size();
}
int fail(CaptureResult result) {
    std::cerr << "status=" << statusName(result.status) << " hresult=0x" << std::hex
              << static_cast<unsigned long>(result.nativeCode) << '\n';
    return 1;
}
void help() {
    std::cout << "M1 LOCAL-ONLY DXGI probe. Not a remote desktop or video benchmark.\n"
                 "--list : enumerate display metadata only (no capture)\n"
                 "--local-capture <display-index> <seconds:1..900> : requires visible console\n"
                 "and typed local confirmation. Esc/Ctrl+C stops. No media saved or transmitted.\n";
}
}
int main(int argc, char** argv) {
    if (argc == 2 && std::string_view(argv[1]) == "--help") { help(); return 0; }
    unsigned index = 0, seconds = 0;
    const bool list = argc == 2 && std::string_view(argv[1]) == "--list";
    const bool capture = argc == 4 && std::string_view(argv[1]) == "--local-capture" &&
        number(argv[2], index) && number(argv[3], seconds) && seconds >= 1 && seconds <= 900;
    if (!list && !capture) { help(); return 2; }
    std::vector<Display> displays;
    const auto enumeration = enumerateDisplays(displays);
    if (enumeration.status != CaptureStatus::Ready) return fail(enumeration);
    std::cout << "display_count=" << displays.size() << '\n';
    for (std::size_t i = 0; i < displays.size(); ++i) {
        const auto& d = displays[i];
        const auto& rect = d.description.DesktopCoordinates;
        std::cout << "index=" << i << " width=" << rect.right - rect.left
                  << " height=" << rect.bottom - rect.top
                  << " rotation=" << static_cast<int>(d.description.Rotation)
                  << " monitor_interface=" << (!d.monitorPath.empty() ? "available" : "unavailable") << '\n';
    }
    if (list) return 0;
    if (index >= displays.size()) { std::cerr << "Invalid display index.\n"; return 2; }
    const auto console = GetConsoleWindow();
    DWORD consoleMode = 0;
    if (!console || !IsWindowVisible(console) ||
        !GetConsoleMode(GetStdHandle(STD_INPUT_HANDLE), &consoleMode)) {
        std::cerr << "Capture requires a visible interactive console; redirected input is refused.\n";
        return 2;
    }
    if (!SetConsoleCtrlHandler(consoleControl, TRUE)) { std::cerr << "Cannot install local stop handler.\n"; return 1; }
    std::cout << "LOCAL SCREEN CAPTURE TEST on display " << index << " for up to " << seconds
              << " seconds. No remote peer, recording or input injection.\n"
                 "Keep this console visible. Esc or Ctrl+C stops immediately.\n"
                 "Type CAPTURE LOCAL to consent: " << std::flush;
    std::string approval;
    if (!std::getline(std::cin, approval) || approval != "CAPTURE LOCAL" || stopping) return 2;
    DxgiCapture source;
    const auto started = source.start(displays[index]);
    if (started.status != CaptureStatus::Ready) return fail(started);
    using Clock = std::chrono::steady_clock;
    const auto start = Clock::now();
    auto report = start;
    std::uint64_t frames = 0, timeouts = 0, accumulated = 0;
    UINT width = 0, height = 0;
    CaptureResult last{CaptureStatus::Frame};
    while (!stopping && Clock::now() - start < std::chrono::seconds(seconds)) {
        if (!IsWindowVisible(console) || IsIconic(console)) break;
        if (_kbhit() && _getch() == 27) break;
        last = source.acquire(50, [&](const BorrowedFrame& frame) {
            // Metadata only. Deliberately no CopyResource/Map/encoder or image output.
            ++frames; accumulated += frame.info.AccumulatedFrames;
            width = frame.width; height = frame.height;
        });
        if (last.status == CaptureStatus::Timeout) ++timeouts;
        else if (last.status != CaptureStatus::Frame) break;
        if (Clock::now() - report >= std::chrono::seconds(1)) {
            std::cout << "LOCAL CAPTURE ACTIVE | Esc/Ctrl+C: Stop | acquired=" << frames << '\n';
            report = Clock::now();
        }
    }
    const auto stopStart = Clock::now();
    source.stop();
    const auto stopUs = std::chrono::duration_cast<std::chrono::microseconds>(Clock::now() - stopStart).count();
    const auto elapsedMs = std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - start).count();
    std::cout << "LOCAL CAPTURE STOPPED elapsed_ms=" << elapsedMs << " acquired_frames=" << frames
              << " timeouts=" << timeouts << " accumulated_updates=" << accumulated
              << " texture_width=" << width << " texture_height=" << height << " stop_us=" << stopUs << '\n';
    if (last.status != CaptureStatus::Frame && last.status != CaptureStatus::Timeout) return fail(last);
    if (frames == 0) { std::cerr << "No frame acquired; capture is unverified.\n"; return 1; }
    return 0;
}
