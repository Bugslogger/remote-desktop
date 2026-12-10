#include "dxgi_capture.h"
#include <cstdlib>
#include <iostream>
using namespace remotedesk::m1;
namespace {
void check(bool condition) { if (!condition) { std::cerr << "contract failed\n"; std::exit(1); } }
}
int main() {
    // No desktop acquisition: lifecycle and argument rejection are hardware-independent.
    DxgiCapture capture;
    bool called = false;
    const auto consume = [&](const BorrowedFrame&) { called = true; };
    check(capture.acquire(0, consume).status == CaptureStatus::NotStarted);
    check(capture.acquire(51, consume).status == CaptureStatus::InvalidArgument);
    check(capture.acquire(INFINITE, consume).status == CaptureStatus::InvalidArgument);
    check(capture.acquire(0, {}).status == CaptureStatus::InvalidArgument);
    capture.stop(); capture.stop();
    check(capture.acquire(0, consume).status == CaptureStatus::NotStarted);
    check(!called);
    return 0;
}
