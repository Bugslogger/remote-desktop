#include "send_input.h"
#include <windows.h>
#include <cwchar>

namespace remotedesk::input {
namespace {
bool desktopAvailable() {
    // Physical display geometry must never mix with DPI-virtualized coordinates.
    if (GetAwarenessFromDpiAwarenessContext(GetThreadDpiAwarenessContext()) != DPI_AWARENESS_PER_MONITOR_AWARE) return false;
    DWORD session = 0;
    if (!ProcessIdToSessionId(GetCurrentProcessId(), &session) || session != WTSGetActiveConsoleSessionId()) return false;
    const auto desktop = OpenInputDesktop(0, FALSE, DESKTOP_READOBJECTS);
    if (!desktop) return false;
    wchar_t name[256]{};
    DWORD bytes = 0;
    const bool readable = GetUserObjectInformationW(desktop, UOI_NAME, name, sizeof(name), &bytes) != FALSE;
    CloseDesktop(desktop);
    return readable && _wcsicmp(name, L"Default") == 0;
}
bool submit(INPUT event) {
    // One event per call, with no partial batch ambiguity. Respect UIPI; no retry
    // via elevation, services or alternate injection APIs. Failure is reported.
    return desktopAvailable() && SendInput(1, &event, sizeof(INPUT)) == 1;
}
bool sameVirtualDesktop(const Geometry& g) {
    return g.virtualDesktop.x == GetSystemMetrics(SM_XVIRTUALSCREEN) &&
           g.virtualDesktop.y == GetSystemMetrics(SM_YVIRTUALSCREEN) &&
           g.virtualDesktop.width == GetSystemMetrics(SM_CXVIRTUALSCREEN) &&
           g.virtualDesktop.height == GetSystemMetrics(SM_CYVIRTUALSCREEN);
}
struct MonitorSearch { RECT expected; bool found = false; };
BOOL CALLBACK findMonitor(HMONITOR, HDC, LPRECT rect, LPARAM data) {
    auto& search = *reinterpret_cast<MonitorSearch*>(data);
    if (EqualRect(rect, &search.expected)) search.found = true;
    return TRUE;
}
bool selectedDisplayAvailable(const Geometry& g) {
    if (!validGeometry(g) || !sameVirtualDesktop(g)) return false;
    const auto& s = g.selected;
    MonitorSearch search{{s.x, s.y, s.x + s.width, s.y + s.height}};
    return EnumDisplayMonitors(nullptr, nullptr, findMonitor, reinterpret_cast<LPARAM>(&search)) && search.found;
}
bool positionEvent(AbsolutePoint point, const Geometry& geometry, INPUT& event) {
    if (!selectedDisplayAvailable(geometry) || point.x < 0 || point.x > 65535 ||
        point.y < 0 || point.y > 65535) return false;
    // Defense in depth: reject absolute coordinates outside the selected monitor.
    const auto& v = geometry.virtualDesktop;
    const auto& s = geometry.selected;
    const auto x = v.x + static_cast<LONG>(static_cast<double>(point.x) * (v.width - 1) / 65535 + 0.5);
    const auto y = v.y + static_cast<LONG>(static_cast<double>(point.y) * (v.height - 1) / 65535 + 0.5);
    if (x < s.x || y < s.y || x >= s.x + s.width || y >= s.y + s.height) return false;
    event = {};
    event.type = INPUT_MOUSE;
    event.mi.dx = point.x; event.mi.dy = point.y;
    event.mi.dwFlags = MOUSEEVENTF_MOVE | MOUSEEVENTF_ABSOLUTE | MOUSEEVENTF_VIRTUALDESK;
    return true;
}
bool positionedSubmit(INPUT event, AbsolutePoint point, const Geometry& geometry) {
    INPUT events[2]{};
    if (!desktopAvailable() || !positionEvent(point, geometry, events[0])) return false;
    events[1] = event;
    // Move first; if a partial batch inserts just one event, no transition occurs.
    // SendInput batches are not interspersed with local user input.
    return SendInput(2, events, sizeof(INPUT)) == 2;
}
}
bool WindowsInputSink::key(Key key) noexcept {
    if (!key.scanCode || key.scanCode > 127) return false;
    INPUT event{};
    event.type = INPUT_KEYBOARD;
    event.ki.wScan = key.scanCode;
    event.ki.dwFlags = KEYEVENTF_SCANCODE | (key.extended ? KEYEVENTF_EXTENDEDKEY : 0) |
                       (key.down ? 0 : KEYEVENTF_KEYUP);
    return submit(event);
}
bool WindowsInputSink::move(AbsolutePoint point, const Geometry& geometry) noexcept {
    INPUT event{};
    return positionEvent(point, geometry, event) && submit(event);
}
bool WindowsInputSink::button(MouseButton button, bool down, const AbsolutePoint* point,
                               const Geometry* geometry) noexcept {
    if ((!point || !geometry) && (down || point || geometry)) return false;
    INPUT event{};
    event.type = INPUT_MOUSE;
    switch (button) {
    case MouseButton::Left: event.mi.dwFlags = down ? MOUSEEVENTF_LEFTDOWN : MOUSEEVENTF_LEFTUP; break;
    case MouseButton::Right: event.mi.dwFlags = down ? MOUSEEVENTF_RIGHTDOWN : MOUSEEVENTF_RIGHTUP; break;
    case MouseButton::Middle: event.mi.dwFlags = down ? MOUSEEVENTF_MIDDLEDOWN : MOUSEEVENTF_MIDDLEUP; break;
    default: return false;
    }
    return point ? positionedSubmit(event, *point, *geometry) : submit(event);
}
bool WindowsInputSink::wheel(std::int32_t delta, bool horizontal, AbsolutePoint point,
                              const Geometry& geometry) noexcept {
    if (!delta || delta < -1200 || delta > 1200) return false;
    INPUT event{};
    event.type = INPUT_MOUSE;
    event.mi.dwFlags = horizontal ? MOUSEEVENTF_HWHEEL : MOUSEEVENTF_WHEEL;
    event.mi.mouseData = static_cast<DWORD>(delta);
    return positionedSubmit(event, point, geometry);
}
} // namespace remotedesk::input
