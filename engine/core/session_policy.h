#pragma once
#include <cstdint>
#include <string>
#include <string_view>

namespace remotedesk {
enum class State { Idle, PendingConsent, Approved, Negotiating, Active, Closing,
                   Ended, Denied, Expired, Busy, Failed, Cancelled };
enum class Permission { View, Control };
// Monotonic seconds, supplied by the owning engine thread. Not wall-clock JWT time.
using Tick = std::uint64_t;

// Evidence from a FUTURE cryptographic adapter, not a signature verifier itself.
// This policy must never be exposed directly to untrusted deserialized messages.
struct Binding {
    std::string sessionId;
    std::uint32_t controllerId;
    std::uint32_t hostId;
    Permission permission;
    Tick expiresAt;
    bool identityAndFingerprintVerified = false;
};

// Single engine-thread affinity. No capture, injection or networking side effects.
class SessionPolicy {
public:
    bool request(std::string sessionId, std::uint32_t controllerId,
                 std::uint32_t hostId, Permission requested, Tick now);
    bool approve(Permission granted, Tick now);
    bool negotiate(Tick now);
    bool activate(const Binding& binding, Tick now);
    bool terminate(State reason);
    void stop();
    void revokeControl();
    void setLive(bool live);
    void tick(Tick now);
    [[nodiscard]] bool canCapture(Tick now) const;
    [[nodiscard]] bool canInput(Tick now) const;
    [[nodiscard]] bool matchesActivePeer(std::string_view sessionId, std::uint32_t controllerId, Tick now) const;
    [[nodiscard]] State state() const { return state_; }
private:
    State state_ = State::Idle;
    Permission requested_ = Permission::View;
    Permission granted_ = Permission::View;
    std::string sessionId_;
    std::uint32_t controllerId_ = 0;
    std::uint32_t hostId_ = 0;
    Tick consentDeadline_ = 0;
    Tick grantDeadline_ = 0;
    bool live_ = false;
};
} // namespace remotedesk
