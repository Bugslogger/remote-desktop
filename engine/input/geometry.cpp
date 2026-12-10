#include "geometry.h"
#include <algorithm>
#include <cmath>
#include <limits>

namespace remotedesk::input {
namespace {
bool validRect(Rect rect) {
    const auto right = static_cast<std::int64_t>(rect.x) + rect.width;
    const auto bottom = static_cast<std::int64_t>(rect.y) + rect.height;
    return rect.width > 1 && rect.height > 1 && rect.width <= 65536 && rect.height <= 65536 &&
           right <= std::numeric_limits<std::int32_t>::max() &&
           bottom <= std::numeric_limits<std::int32_t>::max();
}
bool positive(double value) { return std::isfinite(value) && value > 0 && value <= 1000000; }
}
bool validGeometry(const Geometry& g) {
    const auto& s = g.selected;
    const auto& v = g.virtualDesktop;
    return g.generation != 0 && validRect(s) && validRect(v) &&
        s.x >= v.x && s.y >= v.y &&
        static_cast<std::int64_t>(s.x) + s.width <= static_cast<std::int64_t>(v.x) + v.width &&
        static_cast<std::int64_t>(s.y) + s.height <= static_cast<std::int64_t>(v.y) + v.height &&
        (g.rotation == Rotation::Identity || g.rotation == Rotation::Clockwise90 ||
         g.rotation == Rotation::Clockwise180 || g.rotation == Rotation::Clockwise270);
}
std::optional<Point> mapViewport(Point p, double vw, double vh, double fw, double fh) {
    if (!positive(vw) || !positive(vh) || !positive(fw) || !positive(fh) ||
        !std::isfinite(p.x) || !std::isfinite(p.y)) return {};
    const double scale = std::min(vw / fw, vh / fh);
    const double width = fw * scale, height = fh * scale;
    const double left = (vw - width) / 2, top = (vh - height) / 2;
    if (p.x < left || p.y < top || p.x >= left + width || p.y >= top + height) return {};
    return Point{(p.x - left) / width, (p.y - top) / height};
}
std::optional<AbsolutePoint> mapToAbsolute(Point p, const Geometry& g) {
    if (!validGeometry(g) || !std::isfinite(p.x) || !std::isfinite(p.y) ||
        p.x < 0 || p.x > 1 || p.y < 0 || p.y > 1) return {};
    switch (g.rotation) {
    case Rotation::Identity: break;
    case Rotation::Clockwise90: p = {1 - p.y, p.x}; break;
    case Rotation::Clockwise180: p = {1 - p.x, 1 - p.y}; break;
    case Rotation::Clockwise270: p = {p.y, 1 - p.x}; break;
    }
    const auto& s = g.selected;
    const auto& v = g.virtualDesktop;
    const auto x = s.x + std::min(static_cast<std::int32_t>(p.x * s.width), s.width - 1);
    const auto y = s.y + std::min(static_cast<std::int32_t>(p.y * s.height), s.height - 1);
    return AbsolutePoint{
        static_cast<std::int32_t>(std::lround((static_cast<double>(x) - v.x) * 65535 / (v.width - 1))),
        static_cast<std::int32_t>(std::lround((static_cast<double>(y) - v.y) * 65535 / (v.height - 1)))};
}
} // namespace remotedesk::input
