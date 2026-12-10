#pragma once
#include "core/session_policy.h"
#include "geometry.h"
#include <array>
#include <variant>

namespace remotedesk::input {
struct Key { std::uint16_t scanCode; bool extended; bool down; };
enum class MouseButton : std::uint8_t { Left, Right, Middle };
struct Button { MouseButton button; bool down; Point point; };
struct Move { Point point; };
struct Wheel { std::int32_t delta; bool horizontal; Point point; };
struct ReleaseAll {};
using Action = std::variant<Key, Button, Move, Wheel, ReleaseAll>;
struct Event { std::uint64_t sequence; std::uint64_t generation; Action action; };

// Trusted platform boundary. false means unavailable/failed; never bypass OS policy.
// Implementations must not throw. Caller owns sink/policy longer than controller.
class InputSink {
public:
    virtual ~InputSink() = default;
    virtual bool key(Key key) noexcept = 0;
    virtual bool move(AbsolutePoint point, const Geometry& geometry) noexcept = 0;
    // Position + transition must be one platform batch; null position is allowed
    // only for cleanup button-up, which never moves the local cursor.
    virtual bool button(MouseButton button, bool down, const AbsolutePoint* point,
                        const Geometry* geometry) noexcept = 0;
    virtual bool wheel(std::int32_t delta, bool horizontal, AbsolutePoint point,
                       const Geometry& geometry) noexcept = 0;
};
enum class InputResult { Accepted, Unauthorized, NotReady, Stale, Invalid, PlatformFailure };

// Single engine-thread affinity. Not a JSON parser or cryptographic verifier.
// Authenticated peer/session arguments come from transport bindings, not a packet.
class InputController final {
public:
    InputController(SessionPolicy& policy, InputSink& sink) : policy_(policy), sink_(sink) {}
    ~InputController() { releaseAll(); }
    InputController(const InputController&) = delete;
    InputController& operator=(const InputController&) = delete;
    bool setGeometry(const Geometry& geometry);
    bool acknowledgeGeometry(std::string_view session, std::uint32_t peer, std::uint64_t generation, Tick now);
    bool heartbeat(std::string_view session, std::uint32_t peer, Tick now);
    void setViewerReady(bool ready);
    void setDesktopAvailable(bool available);
    void setLocalInputActive(bool active);
    void synchronize(Tick now);
    void revokeControl();
    void stop();
    bool releaseAll();
    InputResult handle(const Event& event, std::string_view session, std::uint32_t peer, Tick now);
    [[nodiscard]] bool hasPressedInput() const;
private:
    SessionPolicy& policy_;
    InputSink& sink_;
    Geometry geometry_{};
    std::array<bool, 256> keys_{};
    std::array<bool, 3> buttons_{};
    std::uint64_t lastSequence_ = 0;
    Tick liveUntil_ = 0;
    bool geometryAcknowledged_ = false;
    bool viewerReady_ = false;
    bool desktopAvailable_ = false;
    bool localInputActive_ = true;
    bool platformFailed_ = false;
};
} // namespace remotedesk::input
