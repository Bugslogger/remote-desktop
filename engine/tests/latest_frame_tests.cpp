#include "media/latest_frame.h"
#include <atomic>
#include <cstdlib>
#include <iostream>
#include <memory>
#include <thread>
using remotedesk::LatestFrame;
namespace {
void check(bool value, int line) {
    if (!value) { std::cerr << "check failed at " << line << '\n'; std::exit(1); }
}
#define CHECK(x) check((x), __LINE__)
struct Frame {
    explicit Frame(std::atomic<int>& count) : count_(count) { ++count_; }
    ~Frame() { --count_; }
    std::atomic<int>& count_;
};
}
int main() {
    std::atomic<int> alive{0};
    LatestFrame<std::unique_ptr<Frame>> mailbox;
    CHECK(!mailbox.take());
    CHECK(mailbox.publish(std::make_unique<Frame>(alive)));
    CHECK(mailbox.publish(std::make_unique<Frame>(alive)));
    CHECK(alive == 1); CHECK(mailbox.dropped() == 1);
    auto frame = mailbox.take(); CHECK(frame.has_value()); CHECK(!mailbox.take());
    frame.reset(); CHECK(alive == 0);
    CHECK(mailbox.publish(std::make_unique<Frame>(alive)));
    mailbox.close(); mailbox.close(); CHECK(alive == 0);
    CHECK(!mailbox.publish(std::make_unique<Frame>(alive))); CHECK(alive == 0);
    CHECK(!mailbox.take());

    LatestFrame<int> concurrent;
    std::atomic<bool> done{false};
    std::thread producer([&] {
        for (int i = 1; i <= 10000; ++i) concurrent.publish(i);
        done = true;
    });
    int last = 0;
    while (!done.load()) {
        if (auto next = concurrent.take()) { CHECK(*next > last); last = *next; }
        else std::this_thread::yield();
    }
    producer.join();
    if (auto next = concurrent.take()) { CHECK(*next > last); last = *next; }
    CHECK(last == 10000); concurrent.close();

    // A concurrent close must discard any queued frame and reject late producers.
    LatestFrame<std::unique_ptr<Frame>> closing;
    std::thread writer([&] {
        for (int i = 0; i < 10000; ++i) closing.publish(std::make_unique<Frame>(alive));
    });
    closing.close(); writer.join(); CHECK(alive == 0); CHECK(!closing.take());
    return 0;
}
