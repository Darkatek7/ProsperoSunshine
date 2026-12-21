// SPDX-License-Identifier: GPL-3.0-only
// When the haptic channel is opened again after an open failed (issue 92). The console takes the capture away when a title
// starts or ends, and an open during that fails although the next one, seconds later, works. Each open holds the session
// alone and so stops the picture for a moment: the waits grow, and after a few failures in a row on the same session there
// are no more. A session the capture opened anew counts from the start.
#pragma once
#include <algorithm>
#include <chrono>

namespace prospero {

class HapticRetry {
public:
    using Clock = std::chrono::steady_clock;
    static constexpr int kTries = 5;

    // Whether to try now, on the session with this address and generation.
    bool may_open(const void *session, unsigned generation, Clock::time_point now) {
        if (session != session_ || generation != generation_) {
            session_ = session;
            generation_ = generation;
            failures_ = 0;
        }
        return failures_ < kTries && (!failures_ || now >= next_);
    }
    void failed(Clock::time_point now) {
        ++failures_;
        next_ = now + std::min(std::chrono::seconds(1 << std::min(failures_ - 1, 3)), std::chrono::seconds(8));
    }
    void opened() { failures_ = 0; }
    bool exhausted() const { return failures_ >= kTries; }
    // The stream or its pad is gone: the next one starts anew.
    void reset() { *this = {}; }

private:
    const void *session_ = nullptr;  // only compared
    unsigned generation_ = 0;
    int failures_ = 0;
    Clock::time_point next_{};
};

}
