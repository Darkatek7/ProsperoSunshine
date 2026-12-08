// SPDX-License-Identifier: GPL-3.0-only
// Taking a profile over from a controller at the console (input/take_over.hpp): who may, with which hold, the controllers
// it turns off, the check after it, the wait after a refusal and what the console says. input_seats_ps5.cpp calls these
// same functions; time is a number the test moves.
#include "input/take_over.hpp"
#include <cassert>
#include <cstdio>
#include <string>
#include <vector>
using namespace prospero;
using namespace std::chrono_literals;
using Kind = JoinPlan::Kind;

namespace {
constexpr uint32_t mine = 0x1ea2f4d9, other = 0x2b33aa01;
constexpr uint64_t pad_at_console = 0x60300, second_pad_at_console = 0x70300, host_pad = 0x8030d;

// A profile with a controller at the console on it, signed in there (not by the host): what a stream of a device that may
// play as it finds.
ProfileUse at_console_use() {
    ProfileUse use;
    use.signed_in = Answer::yes;
    use.at_console = Answer::yes;
    return use;
}

ControllerTable table_of(std::vector<std::pair<uint64_t, uint32_t>> controllers) {
    ControllerTable table;
    table.gap = TableGap::none;
    table.others_gap = TableGap::none;
    table.controllers = std::move(controllers);
    table.records = static_cast<int>(table.controllers.size());
    return table;
}
}  // namespace

int main() {
    // The hold is passing the controller's ask: Up+Triangle, 2 s.
    static_assert(take_over::chord == (moonlight::dpad_up | moonlight::y));
    static_assert(take_over::hold == 2s);
    static_assert(take_over::first_look < take_over::give_up && take_over::give_up <= 10s);
    static_assert(take_over::refused_gap == 20s);

    // Who may take over: the switch on, a card, a list or the console's user, a controller at the console on the profile,
    // and nothing else keeping the device out.
    {
        const ProfileUse use = at_console_use();
        assert(join_block(use, true) == JoinBlock::at_console);
        assert(take_over_block(use, true) == JoinBlock::none);
        for (const Kind kind : {Kind::card, Kind::list, Kind::console_user}) {
            assert(takes_over(true, kind, use));
            assert(!takes_over(false, kind, use));  // the switch off: it watches, as before
        }
        // Not a stream that only watches by its plan, nor one of a device without profiles.
        assert(!takes_over(true, Kind::watch, use));
        assert(!takes_over(true, Kind::none, use));
    }
    // No controller at the console on it (free, or the table can't tell): nothing to take over.
    {
        ProfileUse use = at_console_use();
        use.at_console = Answer::no;
        assert(!takes_over(true, Kind::card, use));
        use.at_console = Answer::unknown;
        assert(!takes_over(true, Kind::card, use));
        assert(!takes_over(true, Kind::console_user, use));
    }
    // Another stream's controller plays as it: never, beside the controller at the console or not.
    {
        ProfileUse use = at_console_use();
        use.held_by_host = true;
        assert(take_over_block(use, true) == JoinBlock::held);
        assert(!takes_over(true, Kind::card, use) && !takes_over(true, Kind::list, use) &&
               !takes_over(true, Kind::console_user, use));
    }
    // A card of a profile the host holds for another device (its grace): that device's to come back to.
    {
        ProfileUse use = at_console_use();
        use.host_signed_in = true;
        use.for_other_device = true;
        assert(take_over_block(use, true) == JoinBlock::signed_in_elsewhere);
        assert(!takes_over(true, Kind::card, use));
        // A list or the console's user go by their own rules there (join_block without a card): joined as the host's.
        assert(takes_over(true, Kind::list, use));
    }
    // The console didn't say whether it is signed in: nothing on a guess.
    {
        ProfileUse use = at_console_use();
        use.signed_in = Answer::unknown;
        assert(take_over_block(use, false) == JoinBlock::unknown);
        assert(!takes_over(true, Kind::console_user, use));
    }
    // A profile signed in by the host and kept: taken over as any other (the host's again once the pad sits in it).
    {
        ProfileUse use = at_console_use();
        use.host_signed_in = true;
        assert(takes_over(true, Kind::card, use));
    }

    // The controllers to turn off: those on the profile that aren't the host's own; none while the table can't be gone by.
    {
        const auto table = table_of({{pad_at_console, mine}, {host_pad, mine}, {second_pad_at_console, other}});
        const std::vector<uint64_t> own{host_pad};
        assert(console_controllers_on(table, mine, own) == std::vector<uint64_t>{pad_at_console});
        assert(console_controllers_on(table, other, own) == std::vector<uint64_t>{second_pad_at_console});
        assert(console_controllers_on(table, 0, own).empty());
        assert(console_controllers_on(table, mine, {host_pad, pad_at_console}).empty());
        // Two at the console on the same profile: both.
        const auto two = table_of({{pad_at_console, mine}, {second_pad_at_console, mine}});
        assert(console_controllers_on(two, mine, own) == (std::vector<uint64_t>{pad_at_console, second_pad_at_console}));
        ControllerTable unread;
        assert(console_controllers_on(unread, mine, own).empty());
        ControllerTable full = table;
        full.gap = TableGap::full;
        assert(console_controllers_on(full, mine, own).empty());
    }

    // After the turn off: by the ids turned off, on that profile.
    {
        const std::vector<uint64_t> off{pad_at_console};
        assert(still_on(table_of({{host_pad, mine}}), mine, off) == Answer::no);
        // A virtual controller the call doesn't turn off stays with its id.
        assert(still_on(table_of({{host_pad, mine}, {pad_at_console, mine}}), mine, off) == Answer::yes);
        // The DualSense turned on again has a new id: a take back for give_way, not a refusal.
        assert(still_on(table_of({{host_pad, mine}, {second_pad_at_console, mine}}), mine, off) == Answer::no);
        // Listed on another profile: it went from this one.
        assert(still_on(table_of({{pad_at_console, other}}), mine, off) == Answer::no);
        ControllerTable moving = table_of({{pad_at_console, mine}});
        moving.gap = TableGap::owner_changed;
        assert(still_on(moving, mine, off) == Answer::unknown);
    }

    // The check: nothing before first_look; gone at a look keeps it; still there, or unknown, by give_up undoes it.
    {
        assert(take_over_check(Answer::no, 0s) == TakeOverCheck::wait);
        assert(take_over_check(Answer::yes, 1999ms) == TakeOverCheck::wait);
        assert(take_over_check(Answer::no, take_over::first_look) == TakeOverCheck::kept);
        assert(take_over_check(Answer::yes, take_over::first_look) == TakeOverCheck::wait);
        assert(take_over_check(Answer::unknown, 3s) == TakeOverCheck::wait);
        assert(take_over_check(Answer::no, 4900ms) == TakeOverCheck::kept);
        assert(take_over_check(Answer::yes, take_over::give_up) == TakeOverCheck::undo);
        assert(take_over_check(Answer::unknown, take_over::give_up) == TakeOverCheck::undo);
        assert(take_over_check(Answer::no, 60s) == TakeOverCheck::kept);
    }

    // The wait after a refusal: by device, refused_gap long, told once how long.
    {
        TakeOverGate gate;
        const auto t0 = take_over::clock::time_point() + 1h;
        assert(gate.may_try("a", t0) && !gate.wait_once("a", t0));
        gate.refused("a", t0);
        assert(!gate.may_try("a", t0) && !gate.may_try("a", t0 + 19s) && gate.may_try("a", t0 + 20s));
        assert(gate.may_try("b", t0));
        const auto told = gate.wait_once("a", t0 + 4500ms);
        assert(told && *told == 16);
        assert(!gate.wait_once("a", t0 + 5s));  // once
        assert(!gate.wait_once("a", t0 + 25s));
        // Refused again: a new wait, told anew.
        gate.refused("a", t0 + 30s);
        assert(!gate.may_try("a", t0 + 31s));
        const auto again = gate.wait_once("a", t0 + 31s);
        assert(again && *again == 19);
    }

    // What the console says.
    {
        assert(at_console_watch_text("Phone", "Alice", false) ==
               "Phone only watches: Alice has a controller at the console. Turn that controller off and press a button, or "
               "pick another profile's PS5 Screen in Moonlight");
        assert(at_console_watch_text("Phone", "Alice", true) ==
               "Phone only watches: Alice has a controller at the console. To take it over, hold Up+Triangle 2 s (that "
               "controller turns off), or pick another profile's PS5 Screen in Moonlight");
        assert(at_console_list_text("Phone", "Alice", false) ==
               "Phone can't play as Alice: it has a controller at the console. Turn that controller off and press a button");
        assert(at_console_list_text("Phone", "Alice", true) ==
               "Phone can't play as Alice: it has a controller at the console. To take it over, hold Up+Triangle 2 s (that "
               "controller turns off)");
        assert(take_over_text(TakeOverNotice::took, "Phone", "Alice") ==
               "Phone took Alice over. The controller at the console was turned off");
        assert(take_over_text(TakeOverNotice::stayed, "Phone", "Alice") ==
               "Alice stays with the controller at the console: it didn't turn off. Phone only watches");
        assert(take_over_text(TakeOverNotice::refused, "Phone", "Alice") ==
               "Alice stays with the controller at the console: the console didn't let it be turned off. Phone only watches");
        assert(take_over_text(TakeOverNotice::wait, "", "Alice", 16) == "Wait 16 s to take Alice over again");
    }

    std::puts("PASS: take over (who may, the hold, the controllers turned off, the check after, the wait, the notices)");
    return 0;
}
