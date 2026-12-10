#include "input_controller.h"
#include <algorithm>
#include <limits>

namespace remotedesk::input {
bool InputController::setGeometry(const Geometry& geometry) {
    // A generation is immutable; stale callbacks cannot restore old geometry.
    if (!validGeometry(geometry)) { geometryAcknowledged_ = false; releaseAll(); return false; }
    if (geometry.generation <= geometry_.generation) return false;
    releaseAll();
    geometry_ = geometry;
    geometryAcknowledged_ = false;
    return true;
}
bool InputController::acknowledgeGeometry(std::string_view session, std::uint32_t peer,
                                         std::uint64_t generation, Tick now) {
    if (!policy_.matchesActivePeer(session, peer, now) || !validGeometry(geometry_) ||
        generation != geometry_.generation) return false;
    geometryAcknowledged_ = true;
    return true;
}
bool InputController::heartbeat(std::string_view session, std::uint32_t peer, Tick now) {
    synchronize(now);
    if (!policy_.matchesActivePeer(session, peer, now) || now > std::numeric_limits<Tick>::max() - 30) return false;
    liveUntil_ = now + 30;
    return true;
}
void InputController::setViewerReady(bool ready) {
    viewerReady_ = ready;
    if (!ready) releaseAll();
}
void InputController::setDesktopAvailable(bool available) {
    desktopAvailable_ = available;
    if (!available) releaseAll();
}
void InputController::setLocalInputActive(bool active) {
    localInputActive_ = active;
    if (active) releaseAll();
}
void InputController::synchronize(Tick now) {
    policy_.tick(now);
    if (liveUntil_ != 0 && now >= liveUntil_) policy_.stop();
    if (!policy_.canInput(now) || now >= liveUntil_ || !viewerReady_ || !desktopAvailable_ ||
        !geometryAcknowledged_ || localInputActive_ || platformFailed_) releaseAll();
}
void InputController::revokeControl() { policy_.revokeControl(); releaseAll(); }
void InputController::stop() { policy_.stop(); viewerReady_ = false; liveUntil_ = 0; releaseAll(); }
bool InputController::hasPressedInput() const {
    return std::any_of(keys_.begin(), keys_.end(), [](bool v) { return v; }) ||
           std::any_of(buttons_.begin(), buttons_.end(), [](bool v) { return v; });
}
bool InputController::releaseAll() {
    bool success = true;
    for (std::size_t i = 0; i < keys_.size(); ++i) {
        if (keys_[i]) {
            if (sink_.key({static_cast<std::uint16_t>(i % 128), i >= 128, false})) keys_[i] = false;
            else success = false;
        }
    }
    for (std::size_t i = 0; i < buttons_.size(); ++i) {
        if (buttons_[i]) {
            if (sink_.button(static_cast<MouseButton>(i), false, nullptr, nullptr)) buttons_[i] = false;
            else success = false;
        }
    }
    // A platform failure latches closed. Successful release does not re-enable input.
    if (!success) platformFailed_ = true;
    return success;
}
InputResult InputController::handle(const Event& event, std::string_view session, std::uint32_t peer, Tick now) {
    synchronize(now);
    if (!policy_.matchesActivePeer(session, peer, now) || !policy_.canInput(now)) return InputResult::Unauthorized;
    if (!viewerReady_ || !desktopAvailable_ || !geometryAcknowledged_ || localInputActive_ ||
        now >= liveUntil_ || platformFailed_) return InputResult::NotReady;
    if (!event.sequence || event.sequence <= lastSequence_ || event.generation != geometry_.generation) return InputResult::Stale;
    // Consume the sequence even when the action is invalid. No replay/retry of transitions.
    lastSequence_ = event.sequence;
    bool success = false;
    if (const auto* key = std::get_if<Key>(&event.action)) {
        if (key->scanCode == 0 || key->scanCode > 127) return InputResult::Invalid;
        const auto index = static_cast<std::size_t>(key->scanCode) + (key->extended ? 128 : 0);
        if (keys_[index] == key->down) return InputResult::Invalid;
        success = sink_.key(*key);
        if (success) keys_[index] = key->down;
    } else if (const auto* button = std::get_if<Button>(&event.action)) {
        const auto index = static_cast<std::size_t>(button->button);
        const auto point = mapToAbsolute(button->point, geometry_);
        if (index >= buttons_.size() || !point || buttons_[index] == button->down) return InputResult::Invalid;
        success = sink_.button(button->button, button->down, &*point, &geometry_);
        if (success) buttons_[index] = button->down;
    } else if (const auto* move = std::get_if<Move>(&event.action)) {
        const auto point = mapToAbsolute(move->point, geometry_);
        if (!point) return InputResult::Invalid;
        success = sink_.move(*point, geometry_);
    } else if (const auto* wheel = std::get_if<Wheel>(&event.action)) {
        const auto point = mapToAbsolute(wheel->point, geometry_);
        if (!point || wheel->delta == 0 || wheel->delta < -1200 || wheel->delta > 1200) return InputResult::Invalid;
        success = sink_.wheel(wheel->delta, wheel->horizontal, *point, geometry_);
    } else {
        success = releaseAll();
    }
    if (!success) { platformFailed_ = true; releaseAll(); return InputResult::PlatformFailure; }
    return InputResult::Accepted;
}
} // namespace remotedesk::input
