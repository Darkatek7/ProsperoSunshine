// SPDX-License-Identifier: GPL-3.0-only
// Whether the console is leaving its working state (rest mode, power off), from the two event flags the system keeps
// for it: SceSystemStateMgrInfo holds the state as a number, SceSystemStateMgrStatus the bits of a change under way.
// main_ps5.cpp ends the host's streams when this says so (end_streams_for_rest), while the console still runs its
// processes, and keeps watching: after waking, the next rest mode is noticed too. Portable and tested
// (tests/power_state_test.cpp); the flags themselves are read in src/platform/ps5/power_state.c.
#pragma once

#include <cstdint>
#include <optional>

namespace prospero {

struct PowerState {
    uint16_t state = 0;   // SceSystemStateMgrInfo, its low 16 bits
    uint64_t status = 0;  // SceSystemStateMgrStatus
    bool operator==(const PowerState &) const = default;
};

// The state of a console that is up and stays up.
inline constexpr uint16_t kPowerStateWorking = 1000;
// Status bits set while the console goes to rest mode or powers off. Their single meanings are not known; the set is
// the one LPZ Framegen's rest mode handling uses on 11.x to 13.x (Lilpez/LPZ-Framegen, pull request 95).
inline constexpr uint64_t kPowerStatusLeaving = 0x200000 | 0x400 | 0x200 | 0x100;

constexpr bool power_working(PowerState power) {
    return power.state == kPowerStateWorking && (power.status & kPowerStatusLeaving) == 0;
}

// Takes one reading after the other and says what it means for the host.
class PowerWatch {
public:
    enum class Step {
        same,     // nothing new
        changed,  // another state or status than before, worth a debug line
        leaving,  // the console was working and no longer is: said once until it works again
    };

    // A reading that failed (no value) changes nothing: a flag that can't be read must not stop a stream.
    constexpr Step feed(std::optional<PowerState> reading) {
        if (!reading) return Step::same;
        const bool first = !last_;
        if (!first && *reading == *last_) return Step::same;
        last_ = reading;
        if (power_working(*reading)) {
            seen_working_ = true;
            left_ = false;
            return Step::changed;
        }
        // A host started while the console still wakes up reads a state other than working at first. Only a console
        // that was seen working can leave it.
        if (!seen_working_ || left_) return Step::changed;
        left_ = true;
        return Step::leaving;
    }

    constexpr bool left() const { return left_; }

private:
    std::optional<PowerState> last_;
    bool seen_working_ = false;
    bool left_ = false;
};

}  // namespace prospero
