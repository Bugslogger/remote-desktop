#include "core/session_policy.h"
#include <cstdlib>
#include <iostream>
#include <limits>
#include <string>
using namespace remotedesk;
namespace {
void check(bool result, const char* expression, int line) {
    if (!result) { std::cerr << line << ": " << expression << '\n'; std::exit(1); }
}
#define CHECK(x) check((x), #x, __LINE__)
Binding binding(Permission p = Permission::View) {
    return {"session-a", 123456789, 987654321, p, 1000, true};
}
void pending(SessionPolicy& policy, Permission p = Permission::View) {
    CHECK(policy.request("session-a", 123456789, 987654321, p, 0));
}
void negotiating(SessionPolicy& policy, Permission p = Permission::View) {
    pending(policy, p); CHECK(policy.approve(p, 1)); CHECK(policy.negotiate(2));
}
}
int main(int argc, char** argv) {
    if (argc != 2) return 2;
    const std::string test = argv[1];
    SessionPolicy p;
    if (test == "default") {
        CHECK(!p.canCapture(0)); CHECK(!p.canInput(0));
        CHECK(!p.request("x", 123456789, 123456789, Permission::View, 0));
        CHECK(!p.request("", 123456789, 987654321, Permission::View, 0));
        CHECK(!p.request("x", 1, 987654321, Permission::View, 0));
        CHECK(!p.request("x", 123456789, 987654321, Permission::View,
                         std::numeric_limits<Tick>::max()));
    } else if (test == "consent") {
        pending(p); CHECK(!p.approve(Permission::Control, 1));
        CHECK(!p.canCapture(1)); CHECK(!p.canInput(1));
        CHECK(p.approve(Permission::View, 1)); CHECK(!p.canCapture(1));
        CHECK(p.negotiate(2)); CHECK(!p.canCapture(2));
        CHECK(p.activate(binding(), 3)); CHECK(p.canCapture(3)); CHECK(!p.canInput(3));
        SessionPolicy q; pending(q, Permission::Control);
        CHECK(q.approve(Permission::View, 1)); CHECK(q.negotiate(2));
        CHECK(q.activate(binding(), 3)); CHECK(!q.canInput(3));
    } else if (test == "expiry") {
        pending(p); CHECK(!p.approve(Permission::View, 60)); CHECK(p.state() == State::Expired);
        SessionPolicy q; negotiating(q); CHECK(!q.activate(binding(), 60));
        SessionPolicy r; negotiating(r); CHECK(r.activate(binding(), 3));
        CHECK(!r.canCapture(1000)); r.tick(1000); CHECK(r.state() == State::Expired);
    } else if (test == "transitions") {
        CHECK(!p.activate(binding(), 0)); CHECK(!p.negotiate(0));
        CHECK(!p.approve(Permission::View, 0)); pending(p);
        CHECK(!p.request("other", 123456789, 987654321, Permission::View, 1));
        CHECK(!p.terminate(State::Active)); CHECK(!p.canCapture(1));
    } else if (test == "revoke") {
        negotiating(p, Permission::Control); CHECK(p.activate(binding(Permission::Control), 3));
        CHECK(p.canInput(3)); p.revokeControl(); CHECK(!p.canInput(3)); CHECK(p.canCapture(3));
        p.stop(); p.stop(); CHECK(p.state() == State::Ended); CHECK(!p.canCapture(3));
        CHECK(!p.activate(binding(Permission::Control), 4));
    } else if (test == "liveness") {
        negotiating(p, Permission::Control); CHECK(p.activate(binding(Permission::Control), 3));
        p.setLive(false); CHECK(!p.canInput(4)); CHECK(!p.canCapture(4));
        p.setLive(true); CHECK(p.canInput(5)); p.tick(1000); p.setLive(true);
        CHECK(!p.canInput(1001));
    } else if (test == "binding") {
        for (int i = 0; i < 7; ++i) {
            SessionPolicy q; negotiating(q); auto b = binding();
            if (i == 0) b.identityAndFingerprintVerified = false;
            if (i == 1) b.sessionId = "other";
            if (i == 2) b.controllerId = 222222222;
            if (i == 3) b.hostId = 222222222;
            if (i == 4) b.permission = Permission::Control;
            if (i == 5) b.expiresAt = 3;
            if (i == 6) b.expiresAt = 30000;
            CHECK(!q.activate(b, 3)); CHECK(q.state() == State::Failed);
            CHECK(!q.canCapture(3)); CHECK(!q.canInput(3));
        }
    } else if (test == "terminals") {
        for (auto end : {State::Denied, State::Cancelled, State::Busy, State::Failed, State::Expired}) {
            SessionPolicy q; pending(q); CHECK(q.terminate(end)); q.stop();
            CHECK(q.state() == end); CHECK(!q.canCapture(1));
            CHECK(!q.approve(Permission::Control, 1));
        }
    } else return 2;
    return 0;
}
