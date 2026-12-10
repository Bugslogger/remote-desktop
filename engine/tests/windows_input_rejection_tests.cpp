#include "platform/windows/send_input.h"
#include <cstdlib>
using namespace remotedesk::input;
int main() {
    // Every call fails validation before reaching SendInput. Never inject in CI.
    WindowsInputSink sink;
    if (sink.key({0, false, true}) || sink.key({128, false, true})) return EXIT_FAILURE;
    if (sink.button(MouseButton::Left, true, nullptr, nullptr)) return EXIT_FAILURE;
    if (sink.button(static_cast<MouseButton>(99), false, nullptr, nullptr)) return EXIT_FAILURE;
    const Geometry invalid{};
    const AbsolutePoint origin{0, 0};
    if (sink.move(origin, invalid)) return EXIT_FAILURE;
    if (sink.wheel(0, false, origin, invalid) || sink.wheel(1201, false, origin, invalid)) return EXIT_FAILURE;
    if (sink.button(MouseButton::Left, true, &origin, nullptr)) return EXIT_FAILURE;
    return EXIT_SUCCESS;
}
