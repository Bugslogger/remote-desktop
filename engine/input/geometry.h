#pragma once
#include <cstdint>
#include <optional>

namespace remotedesk::input {
struct Point { double x; double y; };
struct Rect { std::int32_t x; std::int32_t y; std::int32_t width; std::int32_t height; };
enum class Rotation { Identity, Clockwise90, Clockwise180, Clockwise270 };
struct Geometry {
    Rect selected;
    Rect virtualDesktop;
    Rotation rotation = Rotation::Identity;
    std::uint64_t generation = 0;
};
struct AbsolutePoint { std::int32_t x; std::int32_t y; };
bool validGeometry(const Geometry& geometry);
// Viewer coordinates and frame dimensions must be in consistent units (e.g. QML
// logical pixels for the viewport). Reject letterbox space; do not clamp clicks.
std::optional<Point> mapViewport(Point pointer, double viewportWidth, double viewportHeight,
                                 double frameWidth, double frameHeight);
// Normalized source image -> rotated physical display -> virtual desktop absolute.
std::optional<AbsolutePoint> mapToAbsolute(Point point, const Geometry& geometry);
} // namespace remotedesk::input
