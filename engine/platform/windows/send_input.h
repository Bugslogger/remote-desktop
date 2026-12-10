#pragma once
#include "input/input_controller.h"

namespace remotedesk::input {
// Internal platform adapter only. No network/QML route exposes these operations.
// Must be owned by the same engine thread as InputController.
class WindowsInputSink final : public InputSink {
public:
    bool key(Key key) noexcept override;
    bool move(AbsolutePoint point, const Geometry& geometry) noexcept override;
    bool button(MouseButton button, bool down, const AbsolutePoint* point,
                const Geometry* geometry) noexcept override;
    bool wheel(std::int32_t delta, bool horizontal, AbsolutePoint point,
               const Geometry& geometry) noexcept override;
};
} // namespace remotedesk::input
