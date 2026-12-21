// SPDX-License-Identifier: GPL-3.0-only
// Haptic opens after a failure: waits that grow, an end on the same session, and a new start on a reopened one.
#include "input/haptic_retry.hpp"
#include <cassert>
#include <cstdio>

using namespace prospero;
using namespace std::chrono_literals;

int main() {
    const int a = 0, b = 0;
    const HapticRetry::Clock::time_point start{};
    HapticRetry retry;
    assert(retry.may_open(&a, 0, start));

    // 1, 2, 4 and 8 s, then no more on this session.
    auto now = start;
    for (const auto wait : {1s, 2s, 4s, 8s}) {
        retry.failed(now);
        assert(!retry.exhausted());
        assert(!retry.may_open(&a, 0, now + wait - 1ms));
        now += wait;
        assert(retry.may_open(&a, 0, now));
    }
    retry.failed(now);
    assert(retry.exhausted());
    assert(!retry.may_open(&a, 0, now + 1h));

    // Issue 92: the capture came back with a new generation, or as another session.
    assert(retry.may_open(&a, 1, now));
    assert(!retry.exhausted());
    retry.failed(now);
    assert(!retry.may_open(&a, 1, now));
    assert(retry.may_open(&b, 1, now));

    // An open that worked, and the end of a stream, forget the failures.
    retry.failed(now);
    retry.opened();
    assert(retry.may_open(&b, 1, now));
    for (int i = 0; i < HapticRetry::kTries; ++i) retry.failed(now);
    retry.reset();
    assert(!retry.exhausted() && retry.may_open(&b, 1, now));
    std::puts("haptic_retry_test ok");
}
