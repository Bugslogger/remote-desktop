#include "transport/reconnect_policy.h"
#include <cstdlib>
#include <limits>
using namespace remotedesk;
int main() {
    ReconnectPolicy policy;
    for (std::uint32_t i = 0; i < 8; ++i) {
        const auto delay = policy.nextDelay(NetworkFailure::SignalingLost, 0, 100000, 100000, 123456);
        const auto cap = std::min<std::uint32_t>(30000, 250U << i);
        if (!delay || *delay < cap / 2 || *delay > cap) return EXIT_FAILURE;
    }
    if (policy.nextDelay(NetworkFailure::Offline, 0, 100000, 100000, 0)) return EXIT_FAILURE;
    ReconnectPolicy stopped; stopped.cancel();
    if (stopped.nextDelay(NetworkFailure::Offline, 0, 1000, 1000, 0)) return EXIT_FAILURE;
    for (auto error : {NetworkFailure::Denied, NetworkFailure::Expired, NetworkFailure::Busy,
                      NetworkFailure::VersionMismatch, NetworkFailure::Authentication,
                      NetworkFailure::Relay, NetworkFailure::Capture}) {
        ReconnectPolicy terminal;
        if (terminal.nextDelay(error, 0, 1000, 1000, 0)) return EXIT_FAILURE;
        if (terminal.nextDelay(NetworkFailure::Offline, 0, 1000, 1000, 0)) return EXIT_FAILURE;
    }
    ReconnectPolicy expiry;
    if (expiry.nextDelay(NetworkFailure::Offline, 1000, 1000, 2000, 0)) return EXIT_FAILURE;
    ReconnectPolicy shortLease;
    if (shortLease.nextDelay(NetworkFailure::Offline, 0, 2000, 125, 0)) return EXIT_FAILURE;
    ReconnectPolicy overflow;
    if (overflow.nextDelay(NetworkFailure::Offline, std::numeric_limits<std::uint64_t>::max() - 1,
                         std::numeric_limits<std::uint64_t>::max(),
                         std::numeric_limits<std::uint64_t>::max(), 0)) return EXIT_FAILURE;
    ReconnectPolicy recovery;
    if (!recovery.nextDelay(NetworkFailure::Offline, 0, 100000, 100000, 0)) return EXIT_FAILURE;
    if (recovery.nextDelay(NetworkFailure::Offline, 30000, 100000, 100000, 0)) return EXIT_FAILURE;
    return EXIT_SUCCESS;
}
