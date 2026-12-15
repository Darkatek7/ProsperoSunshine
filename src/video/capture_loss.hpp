// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include "capture/capture_session.hpp"
#include <array>
#include <chrono>
#include <cstddef>
#include <optional>

namespace prospero {

// ReadVideo can keep returning "try again" while the capture grant stays valid.
// Count only consecutive empty reads. A network stall with frames still arriving
// at the host must never restart the capture.
class CaptureSilence {
public:
    using Clock = std::chrono::steady_clock;
    enum class Action { wait, reopen, give_up };

    Action observe(CaptureStatus status, Clock::time_point now) {
        if (status != CaptureStatus::timeout) {
            since_.reset();
            if (status == CaptureStatus::frame) retries_ = 0;
            return Action::wait;
        }
        if (!since_) since_ = now;
        if (now - *since_ < std::chrono::seconds(3)) return Action::wait;
        since_.reset();  // Time spent reopening does not count towards the next attempt.
        if (retries_ == 3) return Action::give_up;
        ++retries_;
        return Action::reopen;
    }

private:
    std::optional<Clock::time_point> since_;
    unsigned retries_ = 0;
};

// Tracks one physical capture channel. The caller serializes reads and writes.
class CaptureLossTracker {
public:
    using Clock = std::chrono::steady_clock;
    static constexpr auto window = std::chrono::seconds(10);
    static constexpr auto expiry = std::chrono::seconds(30);

    bool unstable(Clock::time_point now) const { return unstable_until_ && now < *unstable_until_; }

    // Returns true once when a new episode begins. A qualifying loss keeps the episode visible for another 30 s.
    bool record(CaptureStatus status, Clock::time_point now) {
        if (status != CaptureStatus::revoked && status != CaptureStatus::error) return false;
        losses_[next_] = now;
        next_ = (next_ + 1) % losses_.size();
        const auto &oldest = losses_[next_];
        if (!oldest || now - *oldest > window) return false;
        const bool warn = !unstable(now);
        unstable_until_ = now + expiry;
        return warn;
    }

private:
    std::array<std::optional<Clock::time_point>, 3> losses_{};
    std::size_t next_ = 0;
    std::optional<Clock::time_point> unstable_until_;
};

}  // namespace prospero
