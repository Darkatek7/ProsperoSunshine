// SPDX-License-Identifier: GPL-3.0-only
#include "control/power_state.hpp"
#include <cassert>
#include <iostream>
using namespace prospero;
using Step = PowerWatch::Step;

int main() {
    // Working is state 1000 without one of the bits of a change under way; other status bits don't matter.
    assert(power_working({1000, 0}));
    assert(power_working({1000, 0x1}));
    assert(power_working({1000, 0x800}));
    assert(!power_working({1000, 0x100}));
    assert(!power_working({1000, 0x200}));
    assert(!power_working({1000, 0x400}));
    assert(!power_working({1000, 0x200000}));
    assert(!power_working({1000, 0x200001}));
    assert(!power_working({0, 0}));
    assert(!power_working({999, 0}));
    assert(!power_working({2000, 0}));

    {
        // The usual run: working, the same reading again and again, then the console goes to rest mode.
        PowerWatch watch;
        assert(watch.feed(PowerState{1000, 0}) == Step::changed);
        assert(watch.feed(PowerState{1000, 0}) == Step::same);
        assert(!watch.left());
        assert(watch.feed(PowerState{1000, 0x200000}) == Step::leaving);
        assert(watch.left());
        // Said once: what comes after, also a working console after waking, stops nothing a second time.
        assert(watch.feed(PowerState{1000, 0x200400}) == Step::same);
        assert(watch.feed(PowerState{1000, 0}) == Step::same);
        assert(watch.left());
    }
    {
        // A status bit that isn't one of the set is a change to log, not a reason to stop.
        PowerWatch watch;
        assert(watch.feed(PowerState{1000, 0}) == Step::changed);
        assert(watch.feed(PowerState{1000, 0x800}) == Step::changed);
        assert(watch.feed(PowerState{1000, 0x800}) == Step::same);
        assert(watch.feed(PowerState{1000, 0}) == Step::changed);
        assert(!watch.left());
    }
    {
        // The state alone leaving 1000 is enough.
        PowerWatch watch;
        assert(watch.feed(PowerState{1000, 0}) == Step::changed);
        assert(watch.feed(PowerState{1100, 0}) == Step::leaving);
    }
    {
        // A host started while the console still wakes up: not working at first, which stops nothing. Once it was
        // seen working, leaving counts.
        PowerWatch watch;
        assert(watch.feed(PowerState{900, 0x100}) == Step::changed);
        assert(watch.feed(PowerState{900, 0}) == Step::changed);
        assert(!watch.left());
        assert(watch.feed(PowerState{1000, 0}) == Step::changed);
        assert(watch.feed(PowerState{1000, 0x400}) == Step::leaving);
    }
    {
        // A reading that failed changes nothing, before and after a good one.
        PowerWatch watch;
        assert(watch.feed(std::nullopt) == Step::same);
        assert(watch.feed(PowerState{1000, 0}) == Step::changed);
        assert(watch.feed(std::nullopt) == Step::same);
        assert(watch.feed(PowerState{1000, 0}) == Step::same);
        assert(!watch.left());
    }

    std::cout << "PASS: power state (working by state and status, leaving once and only after working, failed "
                 "readings ignored)\n";
}
