#pragma once
#include <algorithm>
#include <cstdint>
#include <optional>

namespace remotedesk {
enum class NetworkFailure { Offline, SignalingLost, Denied, Expired, Busy,
                            VersionMismatch, Authentication, Relay, Capture };
// Scheduling decisions only; no socket/ICE restart or authorization refresh here.
// The owner supplies trusted monotonic deadlines and independent random jitter.
class ReconnectPolicy {
public:
    std::optional<std::uint32_t> nextDelay(NetworkFailure failure, std::uint64_t nowMs,
                                          std::uint64_t grantUntilMs, std::uint64_t leaseUntilMs,
                                          std::uint32_t random) {
        if (cancelled_) return {};
        if (attempts_ >= 8 ||
            (failure != NetworkFailure::Offline && failure != NetworkFailure::SignalingLost)) {
            cancelled_ = true; return {};
        }
        const auto deadline = std::min(grantUntilMs, leaseUntilMs);
        if (!firstFailureMs_) firstFailureMs_ = nowMs;
        if (nowMs >= deadline || nowMs < *firstFailureMs_ || nowMs - *firstFailureMs_ >= 30000) {
            cancelled_ = true; return {};
        }
        const std::uint32_t cap = std::min<std::uint32_t>(30000, 250U << attempts_);
        const std::uint32_t delay = cap / 2 + random % (cap - cap / 2 + 1);
        const auto remaining = std::min<std::uint64_t>(deadline - nowMs, 30000 - (nowMs - *firstFailureMs_));
        if (delay >= remaining) { cancelled_ = true; return {}; }
        ++attempts_;
        return delay;
    }
    void cancel() { cancelled_ = true; }
private:
    std::uint32_t attempts_ = 0;
    bool cancelled_ = false;
    std::optional<std::uint64_t> firstFailureMs_;
};
} // namespace remotedesk
