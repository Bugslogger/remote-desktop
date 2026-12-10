#include "input/input_controller.h"
#include <cstdlib>
#include <iostream>
#include <limits>
#include <string>
using namespace remotedesk;
using namespace remotedesk::input;
namespace {
void check(bool ok, int line) { if (!ok) { std::cerr << "check failed at " << line << '\n'; std::exit(1); } }
#define CHECK(x) check((x), __LINE__)
// Test-only recording sink: no Windows input APIs are called by this executable.
struct RecordingSink : InputSink {
    int calls = 0, ups = 0;
    bool available = true;
    bool key(Key key) noexcept override { ++calls; if (!key.down) ++ups; return available; }
    bool move(AbsolutePoint, const Geometry&) noexcept override { ++calls; return available; }
    bool button(MouseButton, bool down, const AbsolutePoint*, const Geometry*) noexcept override {
        ++calls; if (!down) ++ups; return available;
    }
    bool wheel(std::int32_t, bool, AbsolutePoint, const Geometry&) noexcept override { ++calls; return available; }
};
Geometry geometry(std::uint64_t generation = 1) {
    return {{-1280, 0, 1280, 720}, {-1280, 0, 3200, 1080}, Rotation::Identity, generation};
}
struct Fixture {
    SessionPolicy policy;
    RecordingSink sink;
    InputController input{policy, sink};
    explicit Fixture(Permission permission = Permission::Control) {
        CHECK(policy.request("session-a", 123456789, 987654321, permission, 0));
        CHECK(policy.approve(permission, 1)); CHECK(policy.negotiate(2));
        CHECK(policy.activate({"session-a", 123456789, 987654321, permission, 1000, true}, 3));
        CHECK(input.setGeometry(geometry()));
        CHECK(input.acknowledgeGeometry("session-a", 123456789, 1, 3));
        CHECK(input.heartbeat("session-a", 123456789, 3));
        input.setViewerReady(true); input.setDesktopAvailable(true); input.setLocalInputActive(false);
    }
    InputResult send(Action action, std::uint64_t sequence = 1, Tick now = 4, std::uint64_t generation = 1) {
        return input.handle({sequence, generation, action}, "session-a", 123456789, now);
    }
};
}
int main(int argc, char** argv) {
    if (argc != 2) return 2;
    const std::string test = argv[1];
    if (test == "geometry") {
        auto g = geometry(); CHECK(validGeometry(g));
        auto a = mapToAbsolute({0, 0}, g); CHECK(a && a->x == 0 && a->y == 0);
        auto b = mapToAbsolute({1, 1}, g); CHECK(b && b->x < 26215 && b->y < 43691);
        CHECK(!mapToAbsolute({-0.1, 0}, g)); CHECK(!mapToAbsolute({0, 1.1}, g));
        CHECK(!mapToAbsolute({std::numeric_limits<double>::quiet_NaN(), 0}, g));
        CHECK(!mapViewport({20, 10}, 1000, 1000, 1920, 1080));
        auto center = mapViewport({500, 500}, 1000, 1000, 1920, 1080);
        CHECK(center && center->x == 0.5 && center->y == 0.5);
        CHECK(!mapViewport({1000, 500}, 1000, 1000, 1920, 1080));
        for (auto rotation : {Rotation::Identity, Rotation::Clockwise90, Rotation::Clockwise180, Rotation::Clockwise270}) {
            g.rotation = rotation; CHECK(mapToAbsolute({0, 0}, g).has_value()); CHECK(mapToAbsolute({1, 1}, g).has_value());
        }
        g.rotation = Rotation::Clockwise90;
        auto rotated = mapToAbsolute({0, 0}, g);
        CHECK(rotated && rotated->x == b->x && rotated->y == 0);
        g.selected.width = 4000; CHECK(!validGeometry(g));
    } else if (test == "permissions") {
        Fixture f(Permission::View);
        CHECK(f.send(Key{30, false, true}) == InputResult::Unauthorized); CHECK(f.sink.calls == 0);
        SessionPolicy idle; RecordingSink sink; InputController controller(idle, sink);
        CHECK(controller.handle({1, 1, Key{30, false, true}}, "session-a", 123456789, 0) == InputResult::Unauthorized);
        CHECK(sink.calls == 0);
    } else if (test == "identity") {
        Fixture f;
        CHECK(f.input.handle({1, 1, Key{30, false, true}}, "other", 123456789, 4) == InputResult::Unauthorized);
        CHECK(f.input.handle({1, 1, Key{30, false, true}}, "session-a", 222222222, 4) == InputResult::Unauthorized);
        CHECK(!f.input.heartbeat("other", 123456789, 4));
        CHECK(!f.input.acknowledgeGeometry("session-a", 222222222, 1, 4));
        CHECK(f.sink.calls == 0);
        CHECK(f.send(Key{30, false, true}) == InputResult::Accepted);
    } else if (test == "ordering") {
        Fixture f; CHECK(f.send(Key{30, false, true}) == InputResult::Accepted);
        CHECK(f.send(Key{30, false, false}) == InputResult::Stale);
        CHECK(f.send(Key{30, false, true}, 2) == InputResult::Invalid);
        CHECK(f.send(Key{30, false, false}, 3) == InputResult::Accepted);
        CHECK(f.send(Move{{0.5, 0.5}}, 4, 4, 2) == InputResult::Stale);
        CHECK(f.input.setGeometry(geometry(2)));
        CHECK(f.send(Move{{0.5, 0.5}}, 5, 4, 2) == InputResult::NotReady);
        CHECK(!f.input.acknowledgeGeometry("session-a", 123456789, 1, 4));
        CHECK(f.input.acknowledgeGeometry("session-a", 123456789, 2, 4));
        CHECK(f.send(Move{{0.5, 0.5}}, 5, 4, 2) == InputResult::Accepted);
        CHECK(!f.input.setGeometry(geometry(1)));
    } else if (test == "lifecycle") {
        Fixture f; CHECK(f.send(Key{30, false, true}) == InputResult::Accepted);
        CHECK(f.send(Button{MouseButton::Left, true, {0.5, 0.5}}, 2) == InputResult::Accepted);
        CHECK(f.input.hasPressedInput()); f.input.revokeControl();
        CHECK(!f.input.hasPressedInput()); CHECK(f.sink.ups == 2);
        CHECK(f.send(Key{31, false, true}, 3) == InputResult::Unauthorized);
        f.input.stop(); f.input.stop(); CHECK(f.sink.ups == 2);
        Fixture q; CHECK(q.send(Key{30, false, true}) == InputResult::Accepted);
        q.input.synchronize(33); CHECK(!q.input.hasPressedInput());
        CHECK(q.send(Key{31, false, true}, 2, 33) == InputResult::Unauthorized);
        CHECK(!q.input.heartbeat("session-a", 123456789, 33));
        Fixture r; CHECK(r.send(Key{30, false, true}) == InputResult::Accepted);
        r.policy.setLive(false); r.input.synchronize(5); CHECK(!r.input.hasPressedInput());
        Fixture s; CHECK(s.send(Key{30, false, true}) == InputResult::Accepted);
        s.input.synchronize(1000); CHECK(!s.input.hasPressedInput());
    } else if (test == "focus") {
        Fixture f; CHECK(f.send(Key{30, false, true}) == InputResult::Accepted);
        f.input.setViewerReady(false); CHECK(!f.input.hasPressedInput());
        CHECK(f.send(Key{31, false, true}, 2) == InputResult::NotReady);
        f.input.setViewerReady(true); CHECK(f.send(Key{31, false, true}, 3) == InputResult::Accepted);
        f.input.setDesktopAvailable(false); CHECK(!f.input.hasPressedInput());
        CHECK(f.send(Key{32, false, true}, 4) == InputResult::NotReady);
        Fixture q; CHECK(q.send(Key{30, false, true}) == InputResult::Accepted);
        auto bad = geometry(2); bad.selected.width = 4000;
        CHECK(!q.input.setGeometry(bad)); CHECK(!q.input.hasPressedInput());
        CHECK(q.send(Key{31, false, true}, 2) == InputResult::NotReady);
        Fixture r; CHECK(r.send(Key{30, false, true}) == InputResult::Accepted);
        r.input.setLocalInputActive(true); CHECK(!r.input.hasPressedInput());
        CHECK(r.send(Key{31, false, true}, 2) == InputResult::NotReady);
        r.input.setLocalInputActive(false); CHECK(r.send(Key{31, false, true}, 3) == InputResult::Accepted);
    } else if (test == "failure") {
        Fixture f; CHECK(f.send(Key{30, false, true}) == InputResult::Accepted);
        f.sink.available = false;
        CHECK(f.send(Move{{0.5, 0.5}}, 2) == InputResult::PlatformFailure);
        CHECK(f.input.hasPressedInput());
        f.sink.available = true; CHECK(f.input.releaseAll()); CHECK(!f.input.hasPressedInput());
        CHECK(f.send(Key{31, false, true}, 3) == InputResult::NotReady);
    } else if (test == "adversarial") {
        Fixture f;
        for (std::uint64_t i = 1; i <= 4096; ++i) {
            const auto result = f.send(Move{{std::numeric_limits<double>::quiet_NaN(), 0.5}}, i);
            CHECK(result == InputResult::Invalid);
            CHECK(f.sink.calls == 0); CHECK(!f.input.hasPressedInput());
        }
        CHECK(f.send(Key{30, true, true}, 4097) == InputResult::Accepted);
        for (Tick now = 5; now < 33; ++now) {
            CHECK(f.send(Move{{0.5, 0.5}}, 4097 + now, now) == InputResult::Accepted);
        }
        // A busy input channel must not act as an authenticated liveness refresh.
        CHECK(f.send(Move{{0.5, 0.5}}, 5000, 33) == InputResult::Unauthorized);
        CHECK(!f.input.hasPressedInput()); CHECK(f.sink.ups == 1);
    } else if (test == "bounds") {
        Fixture f;
        CHECK(f.send(Key{0, false, true}, 1) == InputResult::Invalid);
        CHECK(f.send(Key{128, false, true}, 2) == InputResult::Invalid);
        CHECK(f.send(Button{static_cast<MouseButton>(5), true, {0.5, 0.5}}, 3) == InputResult::Invalid);
        CHECK(f.send(Wheel{1201, false, {0.5, 0.5}}, 4) == InputResult::Invalid);
        CHECK(f.send(Move{{2, 0}}, 5) == InputResult::Invalid); CHECK(f.sink.calls == 0);
        CHECK(f.send(Wheel{-120, true, {0.5, 0.5}}, 6) == InputResult::Accepted);
        CHECK(f.send(ReleaseAll{}, 7) == InputResult::Accepted);
    } else return 2;
    return 0;
}
