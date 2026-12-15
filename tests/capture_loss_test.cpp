// SPDX-License-Identifier: GPL-3.0-only
#include "video/capture_loss.hpp"
#include <cassert>
#include <iostream>

using prospero::CaptureLossTracker;
using prospero::CaptureStatus;
using namespace std::chrono_literals;

int main() {
    const CaptureLossTracker::Clock::time_point start{};

    {
        using Action = prospero::CaptureSilence::Action;
        prospero::CaptureSilence silence;
        assert(silence.observe(CaptureStatus::timeout, start) == Action::wait);
        assert(silence.observe(CaptureStatus::timeout, start + 2999ms) == Action::wait);
        assert(silence.observe(CaptureStatus::frame, start + 3s) == Action::wait);
        for (int attempt = 0; attempt < 4; ++attempt) {
            const auto t = start + 4s + attempt * 30s;
            assert(silence.observe(CaptureStatus::timeout, t) == Action::wait);
            assert(silence.observe(CaptureStatus::timeout, t + 3s) == (attempt < 3 ? Action::reopen : Action::give_up));
        }
        assert(silence.observe(CaptureStatus::frame, start + 100s) == Action::wait);
        assert(silence.observe(CaptureStatus::timeout, start + 101s) == Action::wait);
        assert(silence.observe(CaptureStatus::revoked, start + 102s) == Action::wait);
        assert(silence.observe(CaptureStatus::timeout, start + 105s) == Action::wait);
        assert(silence.observe(CaptureStatus::timeout, start + 108s) == Action::reopen);
    }

    // Ordinary capture transitions, idle reads and a stopped session do not raise a warning.
    {
        CaptureLossTracker tracker;
        assert(!tracker.unstable(start));
        assert(!tracker.record(CaptureStatus::revoked, start));
        assert(!tracker.record(CaptureStatus::timeout, start + 1s));
        assert(!tracker.record(CaptureStatus::stopped, start + 2s));
        assert(!tracker.record(CaptureStatus::frame, start + 3s));
        assert(!tracker.record(CaptureStatus::error, start + 4s));
        assert(!tracker.unstable(start + 4s));
    }

    // Issue 73 lost capture roughly every two seconds, even after getting frames again.
    {
        CaptureLossTracker tracker;
        assert(!tracker.record(CaptureStatus::error, start));
        assert(!tracker.record(CaptureStatus::frame, start + 1906ms));
        assert(!tracker.record(CaptureStatus::error, start + 2034ms));
        assert(tracker.record(CaptureStatus::error, start + 4067ms));
        assert(tracker.unstable(start + 4067ms));
        assert(!tracker.record(CaptureStatus::revoked, start + 6130ms));
        assert(tracker.unstable(start + 36s));
        assert(!tracker.unstable(start + 36130ms));

        assert(!tracker.record(CaptureStatus::revoked, start + 40s));
        assert(!tracker.record(CaptureStatus::revoked, start + 42s));
        assert(tracker.record(CaptureStatus::revoked, start + 44s));
    }

    // The rolling window includes its oldest boundary, and a lone later loss cannot prolong an episode.
    {
        CaptureLossTracker tracker;
        assert(!tracker.record(CaptureStatus::revoked, start));
        assert(!tracker.record(CaptureStatus::revoked, start + 4s));
        assert(!tracker.record(CaptureStatus::revoked, start + 11s));
        assert(tracker.record(CaptureStatus::revoked, start + 14s));
        assert(!tracker.record(CaptureStatus::revoked, start + 43s));
        assert(tracker.unstable(start + 43999ms));
        assert(!tracker.unstable(start + 44s));
    }

    // Two physical channels each losing capture once during a display change do not pool their losses.
    {
        CaptureLossTracker first, second;
        assert(!first.record(CaptureStatus::revoked, start));
        assert(!second.record(CaptureStatus::revoked, start + 1ms));
        assert(!first.record(CaptureStatus::revoked, start + 5s));
        assert(!first.unstable(start + 5s));
        assert(!second.unstable(start + 5s));
    }

    std::cout << "PASS capture_loss_test\n";
}
