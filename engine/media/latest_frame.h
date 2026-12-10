#pragma once
#include <cstdint>
#include <mutex>
#include <optional>
#include <utility>

namespace remotedesk {
// Single-slot ownership handoff. T must own its resources; never enqueue a borrowed
// DXGI texture here. Producer overwrites stale work instead of increasing latency.
// Consumers must also check session authorization/generation before rendering.
template <typename T> class LatestFrame {
public:
    bool publish(T frame) {
        std::optional<T> displaced;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            if (closed_) return false;
            if (frame_) ++dropped_;
            displaced.swap(frame_);
            frame_.emplace(std::move(frame));
        }
        // Destroy displaced GPU/COM resources outside the mailbox lock.
        return true;
    }
    std::optional<T> take() {
        std::optional<T> result;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            result.swap(frame_);
        }
        return result;
    }
    void close() {
        std::optional<T> discarded;
        {
            std::lock_guard<std::mutex> lock(mutex_);
            closed_ = true;
            discarded.swap(frame_);
        }
    }
    [[nodiscard]] std::uint64_t dropped() const {
        std::lock_guard<std::mutex> lock(mutex_);
        return dropped_;
    }
private:
    mutable std::mutex mutex_;
    std::optional<T> frame_;
    bool closed_ = false;
    std::uint64_t dropped_ = 0;
};
} // namespace remotedesk
