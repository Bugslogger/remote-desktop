#include "session_policy.h"
#include <limits>
#include <utility>

namespace remotedesk {
namespace {
bool validId(std::uint32_t id) { return id >= 100000000 && id <= 999999999; }
bool terminal(State state) {
    return state == State::Ended || state == State::Denied || state == State::Expired ||
           state == State::Busy || state == State::Failed || state == State::Cancelled;
}
bool validPermission(Permission p) { return p == Permission::View || p == Permission::Control; }
}
bool SessionPolicy::request(std::string id, std::uint32_t controller,
                            std::uint32_t host, Permission requested, Tick now) {
    if (state_ != State::Idle || id.empty() || !validId(controller) || !validId(host) ||
        controller == host || !validPermission(requested) ||
        now > std::numeric_limits<Tick>::max() - 60) return false;
    sessionId_ = std::move(id);
    controllerId_ = controller;
    hostId_ = host;
    requested_ = requested;
    consentDeadline_ = now + 60;
    state_ = State::PendingConsent;
    return true;
}
bool SessionPolicy::approve(Permission granted, Tick now) {
    tick(now);
    if (state_ != State::PendingConsent || !validPermission(granted) ||
        (granted == Permission::Control && requested_ != Permission::Control)) return false;
    granted_ = granted;
    state_ = State::Approved;
    return true;
}
bool SessionPolicy::negotiate(Tick now) {
    tick(now);
    if (state_ != State::Approved) return false;
    state_ = State::Negotiating;
    return true;
}
bool SessionPolicy::activate(const Binding& binding, Tick now) {
    tick(now);
    if (state_ != State::Negotiating) return false;
    if (!binding.identityAndFingerprintVerified || binding.sessionId != sessionId_ ||
        binding.controllerId != controllerId_ || binding.hostId != hostId_ ||
        binding.permission != granted_ || binding.expiresAt <= now ||
        binding.expiresAt - now > 8 * 60 * 60) {
        terminate(State::Failed);
        return false;
    }
    grantDeadline_ = binding.expiresAt;
    live_ = true;
    state_ = State::Active;
    return true;
}
bool SessionPolicy::terminate(State reason) {
    if (!terminal(reason) || state_ == State::Idle || terminal(state_)) return false;
    live_ = false;
    granted_ = Permission::View;
    state_ = State::Closing;
    // Future owner performs idempotent resource cleanup when observing this change.
    state_ = reason;
    return true;
}
void SessionPolicy::stop() { if (state_ != State::Idle) terminate(State::Ended); }
void SessionPolicy::revokeControl() { granted_ = Permission::View; }
void SessionPolicy::setLive(bool live) { live_ = state_ == State::Active && live; }
void SessionPolicy::tick(Tick now) {
    if ((state_ == State::PendingConsent || state_ == State::Approved ||
         state_ == State::Negotiating) && now >= consentDeadline_) terminate(State::Expired);
    if (state_ == State::Active && now >= grantDeadline_) terminate(State::Expired);
}
bool SessionPolicy::canCapture(Tick now) const {
    return state_ == State::Active && live_ && now < grantDeadline_;
}
bool SessionPolicy::canInput(Tick now) const {
    return canCapture(now) && granted_ == Permission::Control;
}
bool SessionPolicy::matchesActivePeer(std::string_view sessionId, std::uint32_t controllerId, Tick now) const {
    return canCapture(now) && sessionId == sessionId_ && controllerId == controllerId_;
}
} // namespace remotedesk
