// SPDX-License-Identifier: GPL-3.0-only
// What a paired device sends while it streams: touch points, motion, the buttons and sticks of a controller, keys, the mouse
// and its wheel (src/input/*.hpp), as sequences of events the way the control channel delivers them. These are the state
// machines behind the DualSense and the virtual keyboard and mouse; no order of events may leave them outside their ranges.
#include "fuzz_common.hpp"
#include "input/gamepad_map.hpp"
#include "input/keyboard_map.hpp"
#include "input/keyboard_pad.hpp"
#include "input/pad_settings.hpp"
#include "input/pad_touch.hpp"
#include "input/pass_control.hpp"
#include "input/profile_rules.hpp"
#include "input/title_profile.hpp"

#include <array>
#include <chrono>
#include <optional>
#include <set>
#include <string>
#include <utility>

using namespace prospero;
using clock_type = std::chrono::steady_clock;

namespace {

// Finite and not, small and large: what a client could put in a float field.
float some_float(FuzzedDataProvider &in) {
    switch (in.ConsumeIntegralInRange<int>(0, 3)) {
    case 0: return in.ConsumeFloatingPointInRange<float>(-0.5f, 1.5f);
    case 1: return in.ConsumeFloatingPointInRange<float>(-4000.f, 4000.f);
    default: return in.ConsumeFloatingPoint<float>();
    }
}

void check_pad(const PadInput &pad) {
    for (const int16_t axis : {pad.lx, pad.ly, pad.rx, pad.ry}) FUZZ_CHECK(axis >= -32768 && axis <= 32767);
}

}  // namespace

extern "C" int LLVMFuzzerTestOneInput(const uint8_t *data, size_t size) {
    FuzzedDataProvider in(data, size);

    // The profile file comes first, so that the pad can play with a profile of the player's own.
    const ProfileList list = parse_profile_list(in.ConsumeRandomLengthString(200));

    // Controller state: any buttons, triggers and sticks map into the DualSense's ranges.
    {
        const uint32_t flags = in.ConsumeIntegral<uint32_t>();
        const auto lt = in.ConsumeIntegral<uint8_t>(), rt = in.ConsumeIntegral<uint8_t>();
        const auto lx = in.ConsumeIntegral<int16_t>(), ly = in.ConsumeIntegral<int16_t>(), rx = in.ConsumeIntegral<int16_t>(), ry = in.ConsumeIntegral<int16_t>();
        const PadState state = map_gamepad(flags, lt, rt, lx, ly, rx, ry);
        FUZZ_CHECK(state.l2 == lt && state.r2 == rt);
        FUZZ_CHECK((state.buttons & dualsense::l2) == ((lt >= trigger_threshold) ? dualsense::l2 : 0u));
        FUZZ_CHECK(stick_axis(lx, false) + stick_axis(lx, true) == 255);
        // A guest's PS and Create never pass unless allowed, whatever else is set.
        for (const MenuAccess access : {MenuAccess::by_role, MenuAccess::allowed, MenuAccess::denied}) {
            const uint32_t passed = allowed_buttons(flags, in.ConsumeBool() ? PadRole::host : PadRole::guest, in.ConsumeBool(), access);
            if (access == MenuAccess::denied) FUZZ_CHECK((passed & (moonlight::home | moonlight::back)) == 0);
            FUZZ_CHECK((passed & ~flags) == 0);
        }
        // A guest driving another player's controller never sends PS or Create (pass_control.hpp).
        FUZZ_CHECK((guest_buttons(flags) & (moonlight::home | moonlight::back)) == 0 && (guest_buttons(flags) & ~flags) == 0);
        (void)wakes_pad(flags, lt, rt, lx, ly, rx, ry);
        // What wakes a pad is held at a handover as well (the gate is the stricter one).
        if (wakes_pad(flags, lt, rt, lx, ly, rx, ry)) FUZZ_CHECK(handover_holds(flags, lt, rt, lx, ly, rx, ry));
        (void)holds_switch(flags, lt, rt);
        (void)has_touchpad(in.ConsumeIntegral<uint16_t>(), flags);

        TouchpadCombo combo;
        int64_t now = 0;
        for (int i = 0; i < 20 && in.remaining_bytes() > 0; ++i) {
            now += in.ConsumeIntegralInRange<int64_t>(0, 400);
            const uint32_t out = combo.apply(in.ConsumeIntegral<uint32_t>(), now, in.ConsumeIntegralInRange<int64_t>(-1, 5000));
            FUZZ_CHECK(!combo.active || (out & (moonlight::back | moonlight::start)) == 0);
            (void)combo.busy(now);
        }
        SwitchBudget budget;
        auto at = clock_type::now();
        for (int i = 0; i < 20 && in.remaining_bytes() > 0; ++i) {
            at += std::chrono::seconds(in.ConsumeIntegralInRange<int>(0, 30));
            if (in.ConsumeBool()) budget.switched(at, in.ConsumeIntegralInRange<size_t>(0, 4));
            else budget.refused(at);
            (void)budget.allowed(at);
            (void)budget.tell_once();
            FUZZ_CHECK(budget.seconds_left(at) >= 0 && budget.seconds_left(at) <= switch_cooldown.count());
        }
        TriggerBlock a{}, b{};
        for (auto &byte : a) byte = in.ConsumeIntegral<uint8_t>();
        for (auto &byte : b) byte = in.ConsumeIntegral<uint8_t>();
        (void)map_trigger_effects(a, b);
        // trigger_knock_strength on whatever block a game sends: only the zones of effect 0x26 change, a zone never gets
        // stronger, and the mask only loses zones.
        if (in.ConsumeBool()) a[1] = trigger_effect_knock;
        const int knock = in.ConsumeIntegralInRange<int>(-10, 120);
        const auto soft = map_trigger_effects(a, b, knock);
        const auto full = map_trigger_effects(a, b);
        FUZZ_CHECK(soft.type_left == full.type_left && soft.type_right == full.type_right && soft.flags == full.flags);
        if (soft.type_left != trigger_effect_knock || knock >= 100) {
            FUZZ_CHECK(soft.left == full.left);
        } else {
            const auto zones = [](const std::array<uint8_t, 10> &d) {
                return d[2] | uint32_t(d[3]) << 8 | uint32_t(d[4]) << 16 | uint32_t(d[5]) << 24;
            };
            const uint32_t mask_soft = soft.left[0] | uint32_t(soft.left[1]) << 8, mask_full = full.left[0] | uint32_t(full.left[1]) << 8;
            FUZZ_CHECK((mask_soft & ~mask_full) == 0 && (mask_soft >> 10) == (mask_full >> 10));
            FUZZ_CHECK((zones(soft.left) & 0xc0000000u) == (zones(full.left) & 0xc0000000u));
            for (int zone = 0; zone < 10; ++zone) FUZZ_CHECK((zones(soft.left) >> (3 * zone) & 7u) <= (zones(full.left) >> (3 * zone) & 7u));
            for (int i = 6; i < 10; ++i) FUZZ_CHECK(soft.left[i] == full.left[i]);
            if (knock <= 0) FUZZ_CHECK((mask_soft & 0x3ffu) == 0);
        }
        // The pads' percentages in sunshine.conf: a value in range, or 100 for anything else.
        const std::string text = in.ConsumeRandomLengthString(16);
        const int max = in.ConsumeBool() ? knock_strength_max : haptic_strength_max;
        const Percent parsed = parse_percent(text, max);
        FUZZ_CHECK(parsed.value >= 0 && parsed.value <= max && (!parsed.fell_back || parsed.value == 100));
    }

    // Fingers: at most two, ids of seven bits, positions on the pad.
    {
        PadTouch touch;
        for (int i = 0; i < 300 && in.remaining_bytes() > 0; ++i) {
            // 9: a handover keeps the fingers down out (hold_out); 10 and 11: a finger's move or lift that reaches no pad
            // (drop). A finger kept out changes nothing until it lifts or goes down anew.
            const auto event = static_cast<uint8_t>(in.ConsumeIntegralInRange<int>(0, 11));
            if (event == 9) {
                touch.hold_out();
                FUZZ_CHECK(touch.count() == 0);
            } else if (event >= 10) {
                const auto pointer = in.ConsumeIntegralInRange<uint32_t>(0, 4);
                touch.drop(event == 10 ? moonlight::touch_move : moonlight::touch_up, pointer);
                if (event == 10) {
                    const uint8_t before = touch.count();
                    FUZZ_CHECK(!touch.update(moonlight::touch_move, pointer, 0.5f, 0.5f) && touch.count() == before);
                }
            } else {
                (void)touch.update(event, in.ConsumeIntegralInRange<uint32_t>(0, 4), some_float(in), some_float(in));
            }
            FUZZ_CHECK(touch.count() <= 2);
            for (uint8_t k = 0; k < touch.count(); ++k) {
                const TouchPoint &p = touch.points()[k];
                FUZZ_CHECK(p.id < 128 && p.x <= touch_max_x && p.y <= touch_max_y);
            }
            if (touch.count() == 2) FUZZ_CHECK(touch.points()[0].id != touch.points()[1].id);
        }
        (void)accel_to_g(some_float(in));
        (void)gyro_to_rad(some_float(in));
    }

    // The virtual keyboard: no more than 16 keys and each once; modifiers only the bits that exist.
    {
        KeyboardState keyboard;
        for (int i = 0; i < 300 && in.remaining_bytes() > 0; ++i) {
            const auto vk = static_cast<uint16_t>(in.ConsumeBool() ? in.ConsumeIntegral<uint16_t>() : in.ConsumeIntegralInRange<int>(0x08, 0xDE));
            (void)keyboard.update(vk, in.ConsumeBool());
            FUZZ_CHECK(keyboard.count() <= KeyboardState::max_keys);
            std::set<uint8_t> unique(keyboard.usages(), keyboard.usages() + keyboard.count());
            FUZZ_CHECK(unique.size() == keyboard.count());
            for (uint8_t k = 0; k < keyboard.count(); ++k) FUZZ_CHECK(keyboard.usages()[k] != 0);
        }
        keyboard.clear();
        FUZZ_CHECK(keyboard.empty());
        WheelSteps wheel;
        for (int i = 0; i < 200 && in.remaining_bytes() > 0; ++i) {
            const int distance = in.ConsumeIntegral<int16_t>();  // a wheel report is 16 bits
            const int8_t steps = wheel.add(distance);
            FUZZ_CHECK(steps >= -127 && steps <= 127);
        }
        for (char c = 0; c < 127; ++c) (void)ascii_key(c);
        for (int button = -1; button < 8; ++button) (void)mouse_button_bit(button);
    }

    // Keys, mouse and wheel as a controller, under any profile, the player's own included.
    {
        KeyboardPad pad;
        auto now = clock_type::now();
        auto choose = [&](uint8_t pick) {
            if (!list.own.empty() && pick % 3 == 0) {
                auto it = list.own.begin();
                std::advance(it, pick % list.own.size());
                pad.set_profile(it->second->base, it->second);
            } else {
                pad.set_profile(static_cast<Profile>(pick % profile_names.size()));
            }
        };
        choose(0);
        for (int i = 0; i < 400 && in.remaining_bytes() > 0; ++i) {
            now += std::chrono::microseconds(in.ConsumeIntegralInRange<int>(0, 60000));
            switch (in.ConsumeIntegralInRange<int>(0, 13)) {
            case 0: case 1: case 2:
                (void)pad.key(static_cast<uint16_t>(in.ConsumeBool() ? in.ConsumeIntegral<uint16_t>() : in.ConsumeIntegralInRange<int>(0x08, 0xDE)),
                              in.ConsumeBool(), now, in.ConsumeBool());
                break;
            case 3: (void)pad.mouse_button(in.ConsumeIntegralInRange<int>(-1, 7), in.ConsumeBool()); break;
            case 4: pad.mouse_move(in.ConsumeIntegral<int16_t>(), in.ConsumeIntegral<int16_t>(), now); break;
            case 5: pad.mouse_position(some_float(in), some_float(in), now); break;
            case 6: (void)pad.scroll(in.ConsumeIntegral<int16_t>(), now); break;
            case 7: pad.hscroll(in.ConsumeIntegral<int16_t>(), now); break;
            case 8: pad.set_sensitivity(in.ConsumeIntegral<int>()); FUZZ_CHECK(pad.sensitivity() > 0); break;
            case 9: choose(in.ConsumeIntegral<uint8_t>()); break;
            case 10: pad.set_outside_game(in.ConsumeBool()); break;
            case 11: pad.clear(); break;
            case 12: pad.drop_movement(); break;
            default: break;
            }
            check_pad(pad.state(now));
            check_pad(pad.state(now, false));
            (void)pad.pressed(now);
            if (const auto next = pad.next_change(now)) FUZZ_CHECK(*next >= now);
        }
        // Long after the last event the mouse and the wheel are still.
        now += std::chrono::seconds(10);
        check_pad(pad.state(now));
        (void)pad.next_change(now);
    }

    // The sign-out decisions and the routes.
    {
        SignOutFacts facts;
        facts.host_signed_in = in.ConsumeBool();
        facts.seated = in.ConsumeBool();
        facts.in_front = static_cast<Answer>(in.ConsumeIntegralInRange<int>(0, 2));
        facts.owns_unseated_pad = static_cast<Answer>(in.ConsumeIntegralInRange<int>(0, 2));
        facts.signed_in = static_cast<Answer>(in.ConsumeIntegralInRange<int>(0, 2));
        const SignOut out = sign_out(facts);
        if (!facts.host_signed_in || facts.seated) FUZZ_CHECK(out == SignOut::never);
        // Only a profile the console signed out is forgotten without a call, and none is made for one.
        if (out == SignOut::gone) FUZZ_CHECK(facts.signed_in == Answer::no);
        if (out == SignOut::now) FUZZ_CHECK(facts.signed_in != Answer::no);
        if (out == SignOut::now) FUZZ_CHECK(facts.in_front == Answer::no && facts.owns_unseated_pad == Answer::no);
        {
            const ProfileUse use{in.ConsumeBool(), static_cast<Answer>(in.ConsumeIntegralInRange<int>(0, 2)), in.ConsumeBool(),
                                 in.ConsumeBool()};
            const JoinBlock plain = join_block(use), card = join_block(use, true);
            // A card is never freer than a list.
            if (plain != JoinBlock::none) FUZZ_CHECK(card == plain);
        }
        ProfileSet set;
        for (int i = 0; i < 6; ++i) set.users.push_back(in.ConsumeIntegral<uint32_t>());
        const uint32_t last = in.ConsumeBool() ? set.users[2] : in.ConsumeIntegral<uint32_t>();
        const auto order = join_order(set, last);
        FUZZ_CHECK(order.size() <= set.users.size());
        HostProfiles host;
        const std::string devices[] = {"", "a", "b"};
        for (int i = 0; i < 30 && in.remaining_bytes() > 0; ++i) {
            const uint32_t user = set.users[in.ConsumeIntegralInRange<size_t>(0, 5)];
            const std::string &device = devices[in.ConsumeIntegralInRange<size_t>(0, 2)];
            switch (in.ConsumeIntegralInRange<int>(0, 3)) {
            case 0:
                host.add(user, device);
                FUZZ_CHECK(host.signed_in_by_host(user) && host.device_of(user) == device);
                break;
            case 1:
                host.keep(user);
                // A kept one is held for no device.
                FUZZ_CHECK(host.device_of(user).empty() && !host.for_other_device(user, device));
                break;
            case 2:
                host.seat(user, device);
                if (host.knows(user)) FUZZ_CHECK(host.device_of(user) == device);
                break;
            default:
                host.forget(user);
                FUZZ_CHECK(!host.knows(user) && host.device_of(user).empty() && !host.for_other_device(user, device));
                break;
            }
            for (const uint32_t u : host.kept) FUZZ_CHECK(!host.signed_in_by_host(u));
        }
        // The console's user is never a profile the host holds for another device, and only one it names in eligible (or
        // the console's first while none is signed in).
        ConsoleUserPick console;
        {
            const std::string &device = devices[in.ConsumeIntegralInRange<size_t>(0, 2)];
            std::vector<uint32_t> listed;
            const size_t listed_count = in.ConsumeIntegralInRange<size_t>(0, 4);
            for (size_t i = 0; i < listed_count; ++i) listed.push_back(set.users[in.ConsumeIntegralInRange<size_t>(0, 5)]);
            const int count = in.ConsumeIntegralInRange<int>(-1, 4);
            const uint32_t first = in.ConsumeBool() ? set.users[0] : 0;
            console = console_user(listed, count, host, device, first);
            if (console.user) FUZZ_CHECK(!host.for_other_device(console.user, device));
            for (const uint32_t u : console.eligible) FUZZ_CHECK(!host.for_other_device(u, device));
            if (console.choice == ConsoleUser::one) FUZZ_CHECK(console.eligible.size() == 1 && console.user == console.eligible[0]);
            if (console.choice == ConsoleUser::first) FUZZ_CHECK(count == 0 && console.user == first);
            if (console.choice != ConsoleUser::one && console.choice != ConsoleUser::first) FUZZ_CHECK(console.user == 0);
            if (count < 0) FUZZ_CHECK(console.choice == ConsoleUser::unknown);
        }
        (void)kbm_route(in.ConsumeBool(), in.ConsumeBool(), in.ConsumeBool(), in.ConsumeBool());
        {
            std::optional<ProfileSet> devset;
            if (in.ConsumeBool()) devset = set;
            const uint32_t picked = in.ConsumeBool() ? set.users[1] : in.ConsumeIntegral<uint32_t>();
            const uint32_t switched = in.ConsumeBool() ? set.users[3] : in.ConsumeIntegral<uint32_t>();
            const bool plays = in.ConsumeBool(), is_host = in.ConsumeBool();
            const auto plan = join_plan(devset, picked, plays, last, switched, is_host);
            // A card names one profile the device may play as; nobody plays as the console's user from a card.
            if (plan.kind == JoinPlan::Kind::card) FUZZ_CHECK(plan.order.size() == 1 && may_play_as(devset, plan.order[0]));
            if (plan.kind == JoinPlan::Kind::console_user) FUZZ_CHECK(!picked && is_host && !devset);
            (void)padless_kbm(devset, picked);
            const uint32_t seat = in.ConsumeBool() ? console.user : in.ConsumeIntegral<uint32_t>();
            const bool keeps = handover_keeps(devset, picked, switched, seat, console);
            // Without a profile picked, a device that can choose freely keeps it where it plays as the console's user.
            if (!picked && !devset && (seat == 0 || seat == console.user)) FUZZ_CHECK(keeps);
        }
    }

    // The console's controller table: a read gone by has fewer than 16 controllers, each once, with a real id; per profile
    // it counts none of the host's own. Where it can't be gone by, every join is decided as before it; a controller at the
    // console on a profile keeps everyone out of it. From the input's start, by its own reader: the events above use up
    // what a seed has long before they end.
    {
        FuzzedDataProvider table_in(data, size);
        const uint32_t users[] = {0x1ea2f4d9, 0x1ea2f4da, 0, 0xffffffffu};
        std::vector<TableEntry> entries;
        const size_t filled = table_in.ConsumeIntegralInRange<size_t>(0, 17);
        for (size_t i = 0; i < filled; ++i) {
            TableEntry entry;
            entry.device =
                table_in.ConsumeBool() ? table_in.ConsumeIntegralInRange<uint64_t>(0, 4) : table_in.ConsumeIntegral<uint64_t>();
            entry.type = table_in.ConsumeIntegralInRange<uint32_t>(0, 2);
            entry.owner = users[table_in.ConsumeIntegralInRange<size_t>(0, 3)];
            entry.owner_now = table_in.ConsumeBool() ? entry.owner : users[table_in.ConsumeIntegralInRange<size_t>(0, 3)];
            entry.owner_rc = table_in.ConsumeBool() ? 0 : table_in.ConsumeIntegral<int>();
            entries.push_back(entry);
        }
        const int count = table_in.ConsumeIntegralInRange<int>(-2, 18);
        // The read of every device: the system's own (no owner), another kind of device on a profile, controllers.
        std::vector<TableEntry> all;
        const uint32_t owners[] = {0x1ea2f4d9, 0x1ea2f4da, 0, 0xff, 0xffffffffu};
        for (size_t i = 0, n = table_in.ConsumeIntegralInRange<size_t>(0, 17); i < n; ++i) {
            TableEntry device;
            device.device = table_in.ConsumeIntegralInRange<uint64_t>(0, 6);
            device.type = table_in.ConsumeIntegralInRange<uint32_t>(0, 5);
            device.owner = owners[table_in.ConsumeIntegralInRange<size_t>(0, 4)];
            all.push_back(device);
        }
        const int all_count = table_in.ConsumeIntegralInRange<int>(-2, 18);
        const ControllerTable table = controller_table(count, entries, all_count, all);
        OwnDevices devices;
        for (size_t i = 0, n = table_in.ConsumeIntegralInRange<size_t>(0, 3); i < n; ++i)
            devices.pads.push_back(table_in.ConsumeIntegralInRange<uint32_t>(0, 4));
        for (size_t i = 0, n = table_in.ConsumeIntegralInRange<size_t>(0, 2); i < n; ++i)
            devices.removed.push_back(table_in.ConsumeIntegralInRange<uint32_t>(0, 6));
        for (size_t i = 0, n = table_in.ConsumeIntegralInRange<size_t>(0, 2); i < n; ++i)
            devices.buses.push_back(table_in.ConsumeIntegralInRange<uint64_t>(0, 6));
        const std::vector<uint64_t> own = own_bus_ids(devices);
        // Every device the host named is its own, none twice, and no id 0.
        for (const uint32_t pad : devices.pads) FUZZ_CHECK(!pad || std::find(own.begin(), own.end(), uint64_t{pad}) != own.end());
        for (const uint32_t removed : devices.removed)
            FUZZ_CHECK(!removed || std::find(own.begin(), own.end(), uint64_t{removed}) != own.end());
        FUZZ_CHECK(std::find(own.begin(), own.end(), uint64_t{0}) == own.end());
        FUZZ_CHECK(std::set<uint64_t>(own.begin(), own.end()).size() == own.size());
        if (table.known()) {
            FUZZ_CHECK(count >= 0 && count < controller_table_size && table.controllers.size() == static_cast<size_t>(count));
            std::set<uint64_t> ids;
            for (const auto &[device, owner] : table.controllers) {
                FUZZ_CHECK(device != 0 && device != UINT64_MAX && ids.insert(device).second && owner != UINT32_MAX);
                (void)owner;
            }
        } else {
            FUZZ_CHECK(table.controllers.empty());
        }
        // The read of every device: complete only below 16, and it keeps only another kind of device with an owner.
        FUZZ_CHECK((table.others_gap == TableGap::none) ==
                   (all_count >= 0 && all_count < controller_table_size && static_cast<size_t>(all_count) <= all.size()));
        for (const auto &other : table.others) FUZZ_CHECK(other.type != 1 && !owner_none(other.owner));
        int total = 0;
        for (const uint32_t user : users) {
            const int on = controllers_at_console(table, user, own);
            if (!table.known()) FUZZ_CHECK(on == -1);
            if (on > 0) total += on;
            const Answer at = controller_at_console(table, user, own);
            FUZZ_CHECK(at == (on < 0 ? Answer::unknown : on ? Answer::yes : Answer::no));
            // The same read without the other devices: a controller at the console stays one whatever they are (only a
            // "no" becomes unknown), and a "no" stays one only with a complete read and no other device of a stranger's on
            // the profile.
            ControllerTable controllers_only = table;
            controllers_only.others_gap = TableGap::none;
            controllers_only.others.clear();
            const int alone = controllers_at_console(controllers_only, user, own);
            if (alone > 0) FUZZ_CHECK(on == alone);
            if (on == 0) {
                FUZZ_CHECK(alone == 0 && (!user || table.others_gap == TableGap::none));
                for (const auto &other : table.others)
                    FUZZ_CHECK(!user || other.owner != user || std::find(own.begin(), own.end(), other.device) != own.end());
            }
            FUZZ_CHECK(table_unknown_why(table, user, own).empty() == (on >= 0));
        }
        FUZZ_CHECK(total <= static_cast<int>(table.controllers.size()));

        // The decisions by their own reader from the input's start: the reads above can use up what a seed has.
        FuzzedDataProvider use_in(data, size);
        const ProfileUse use{use_in.ConsumeBool(), static_cast<Answer>(use_in.ConsumeIntegralInRange<int>(0, 2)),
                             use_in.ConsumeBool(), use_in.ConsumeBool(),
                             static_cast<Answer>(use_in.ConsumeIntegralInRange<int>(0, 2))};
        for (const bool card : {false, true}) {
            const JoinBlock block = join_block(use, card);
            if (use.at_console == Answer::unknown) {
                JoinBlock before = JoinBlock::none;
                if (use.held_by_host)
                    before = JoinBlock::held;
                else if (use.signed_in == Answer::unknown)
                    before = JoinBlock::unknown;
                else if (use.signed_in == Answer::yes && (!use.host_signed_in || (card && use.for_other_device)))
                    before = JoinBlock::signed_in_elsewhere;
                FUZZ_CHECK(block == before);
            }
            if (use.at_console == Answer::yes) FUZZ_CHECK(block != JoinBlock::none);
            if (block == JoinBlock::at_console) FUZZ_CHECK(use.at_console == Answer::yes);
            // Where the table shows no controller on it, only another device's claim keeps a card out.
            if (use.at_console == Answer::no && block == JoinBlock::signed_in_elsewhere)
                FUZZ_CHECK(card && use.for_other_device && use.signed_in == Answer::yes);
        }
        // A card is never freer than a list.
        if (join_block(use) != JoinBlock::none) FUZZ_CHECK(join_block(use, true) == join_block(use));

        // What each caller does with it (join_outcome, launch_profile, padless_kbm_joins).
        using Kind = JoinPlan::Kind;
        for (const Kind kind : {Kind::card, Kind::list, Kind::console_user}) {
            const JoinBlock block = join_block(use, kind == Kind::card);
            const JoinOutcome outcome = join_outcome(kind, block);
            // A list never stops at a busy profile, nor is a card's or the console's user's join anything but free.
            if (kind == Kind::list) FUZZ_CHECK(outcome == (block == JoinBlock::none ? JoinOutcome::join : JoinOutcome::skip));
            if (outcome == JoinOutcome::watch) FUZZ_CHECK(block == JoinBlock::at_console && kind != Kind::list);
            if (outcome == JoinOutcome::in_use) FUZZ_CHECK(kind == Kind::card);
            if (outcome == JoinOutcome::join)
                FUZZ_CHECK(block == JoinBlock::none || (kind == Kind::console_user && block == JoinBlock::signed_in_elsewhere));
            // A controller at the console on it: nobody joins.
            if (use.at_console == Answer::yes) FUZZ_CHECK(outcome != JoinOutcome::join);
            // Unknown: what add_pad did before the table.
            if (use.at_console == Answer::unknown && kind == Kind::card)
                FUZZ_CHECK(outcome == (block == JoinBlock::none                                              ? JoinOutcome::join
                                       : block == JoinBlock::held || block == JoinBlock::signed_in_elsewhere ? JoinOutcome::in_use
                                                                                                             : JoinOutcome::skip));
        }
        // The game's start makes a profile the host's only when the host signed it in (now or before): one signed in at the
        // console is joined as it is, and only where the table shows no controller on it.
        const LaunchProfile launch = launch_profile(use);
        if (launch == LaunchProfile::join_as_is)
            FUZZ_CHECK(use.signed_in == Answer::yes && !use.host_signed_in && use.at_console == Answer::no);
        if (launch == LaunchProfile::adopt) FUZZ_CHECK(use.host_signed_in && use.signed_in == Answer::yes);
        if (launch == LaunchProfile::sign_in) FUZZ_CHECK(use.signed_in == Answer::no);
        FUZZ_CHECK((launch == LaunchProfile::skip) == (join_block(use) != JoinBlock::none));
        // A device's own keyboard and mouse: as its first controller would, until they sit in it; then only another
        // controller of the host's, or the console not answering, takes them away.
        for (const bool card : {false, true}) {
            const auto kind = card ? PadlessKbm::card : PadlessKbm::console_user;
            const JoinBlock block = join_block(use, card);
            FUZZ_CHECK(padless_kbm_joins(kind, block, false) ==
                       (join_outcome(card ? Kind::card : Kind::console_user, block) == JoinOutcome::join));
            FUZZ_CHECK(padless_kbm_joins(kind, block, true) == (block != JoinBlock::held && block != JoinBlock::unknown));
            FUZZ_CHECK(!padless_kbm_joins(PadlessKbm::none, block, use_in.ConsumeBool()));
        }
    }

    // Passing the controller (pass_control.hpp): any order of states, the clock, requests, the web page's answers and
    // controllers going. Never two drivers, a guest drives only after an accept (by a hold that began after the request
    // and lasted 3 s, complete at or before the request's deadline, or the web page's at or before it), a tap counts only
    // when its press began after what it answers and came by the deadline, a take back always works, a request never
    // outlives its 90 s, and it expires only after them.
    {
        // Its own reader of the whole input, as the blocks above use up the shared one: a turn needs a long run of steps.
        FuzzedDataProvider pass_in(data, size);
        PassControl<4> pass;
        auto now = clock_type::time_point() + std::chrono::hours(1);
        static const char *const devices[] = {"a", "b", "c", ""};
        static const uint32_t chords[] = {
            0, pass::ask_chord, pass::give_chord, pass::decline_chord, moonlight::dpad_up, moonlight::x, moonlight::a};
        bool turn = false;  // a to_guest step came, and nothing ended it since
        std::optional<clock_type::time_point> asked_at;  // when the waiting request was taken
        clock_type::time_point turn_at{};  // when the turn began
        // Each slot's Up+Square and Down+Square as their client sent them, kept here apart from Chord: when a press of one
        // of their buttons began (from none down), and since when the chord alone has been down.
        // ended: the last stretch of the chord alone that ended (a hold let go between two looks still counts).
        struct Seen {
            uint32_t bits;
            std::array<std::optional<clock_type::time_point>, 4> first{}, full{};
            std::array<std::optional<std::pair<clock_type::time_point, clock_type::time_point>>, 4> ended{};
            void update(std::size_t nr, uint32_t buttons, clock_type::time_point at) {
                if (nr >= 4) return;
                const uint32_t mine = buttons & bits;
                const bool alone = mine == bits && !(buttons & pass::chord_buttons & ~bits);
                if (full[nr] && !alone) ended[nr] = std::pair{*full[nr], at};
                if (!mine) {
                    first[nr].reset();
                    full[nr].reset();
                    return;
                }
                if (!first[nr]) first[nr] = at;
                if (alone) {
                    if (!full[nr]) full[nr] = at;
                } else {
                    full[nr].reset();
                }
            }
            void clear(std::size_t nr) {
                if (nr < 4) first[nr].reset(), full[nr].reset(), ended[nr].reset();
            }
        } give{pass::give_chord}, decline{pass::decline_chord};
        // An accept by the holder's hold: Up+Square alone since after the request, for 3 s, complete by the deadline (now,
        // or a stretch that ended since).
        const auto hold_accepts = [&](int holder, std::optional<clock_type::time_point> request) {
            if (!request || holder < 0 || holder >= 4) return false;
            const auto deadline = *request + pass::answer_time;
            const auto counts = [&](clock_type::time_point from, clock_type::time_point until) {
                return from >= *request && until - from >= pass::accept_hold && from + pass::accept_hold <= deadline;
            };
            const auto h = static_cast<std::size_t>(holder);
            return (give.full[h] && counts(*give.full[h], now)) ||
                   (give.ended[h] && counts(give.ended[h]->first, give.ended[h]->second));
        };
        // The clock's end of a request: only past its deadline.
        const auto expired_in_time = [&](const PassStep &step, std::optional<clock_type::time_point> request) {
            if (step.notice && *step.notice == PassNotice::expired)
                FUZZ_CHECK(request && now > *request + pass::answer_time && step.hand == PassStep::Hand::none);
        };
        const auto check = [&](const PassStep &step, PassState before) {
            if (step.hand == PassStep::Hand::to_guest) {
                FUZZ_CHECK(before == PassState::pending && !turn);
                turn = true;
                turn_at = now;
            }
            if (step.hand == PassStep::Hand::to_holder || step.hand == PassStep::Hand::ended) {
                FUZZ_CHECK(before == PassState::guest && turn && step.turn);
                turn = false;
            }
            if (step.notice && *step.notice == PassNotice::asked) {
                FUZZ_CHECK(before == PassState::idle && step.hand == PassStep::Hand::none && pass.current() == PassState::pending);
                asked_at = now;
            }
            if (pass.current() != PassState::pending) asked_at.reset();
            FUZZ_CHECK((pass.current() == PassState::guest) == turn);
            int drivers = 0;
            for (std::size_t nr = 0; nr < 4; ++nr) {
                drivers += pass.drives(nr);
                FUZZ_CHECK(!(pass.drives(nr) && pass.withheld(nr)));
                FUZZ_CHECK(pass.withheld(nr) == (turn && static_cast<int>(nr) == pass.holder()));
                FUZZ_CHECK(!(pass.drives(nr) && pass.stays_out(nr, pass.guest_device())));
                if (pass.current() != PassState::idle && static_cast<int>(nr) != pass.guest())
                    FUZZ_CHECK(pass.stays_out(nr, pass.guest_device()));
                FUZZ_CHECK(pass.feedback_slot(nr) < 4);
            }
            FUZZ_CHECK(drivers == (turn ? 1 : 0));
            if (pass.current() != PassState::idle)
                FUZZ_CHECK(pass.guest() != pass.holder() && pass.guest() >= 0 && pass.holder() >= 0);
            const long long left = pass.seconds_left(now);
            FUZZ_CHECK(pass.current() == PassState::pending ? left >= 0 && left <= 90 : left == -1);
        };
        while (pass_in.remaining_bytes() > 0) {
            now += pass_in.ConsumeBool() ? std::chrono::milliseconds(pass_in.ConsumeIntegralInRange<int>(0, 3000))
                                         : std::chrono::milliseconds(pass_in.ConsumeIntegralInRange<int>(0, 100000));
            const PassState before = pass.current();
            const auto nr = pass_in.ConsumeIntegralInRange<std::size_t>(0, 4);  // 4 is out of range
            // A client's state, with what it answers checked against when its press began.
            const auto state = [&](std::size_t slot, uint32_t buttons, PassState was) {
                const auto give_first = slot < 4 ? give.first[slot] : std::nullopt;
                const auto decline_first = slot < 4 ? decline.first[slot] : std::nullopt;
                const auto request = asked_at;
                const int holder = pass.holder();
                give.update(slot, buttons, now);
                decline.update(slot, buttons, now);
                const PassStep step = pass.state(slot, buttons, now);
                if (step.notice && *step.notice == PassNotice::taken_back) FUZZ_CHECK(give_first && *give_first >= turn_at);
                if (step.notice && *step.notice == PassNotice::declined)
                    FUZZ_CHECK(request && decline_first && *decline_first >= *request && now <= *request + pass::answer_time);
                // Any client's state is a look at the clock too: an accept there is the holder's hold.
                if (step.hand == PassStep::Hand::to_guest) FUZZ_CHECK(hold_accepts(holder, request));
                expired_in_time(step, request);
                check(step, was);
            };
            switch (pass_in.ConsumeIntegralInRange<int>(0, 7)) {
            case 0: {
                const uint32_t buttons = pass_in.ConsumeBool() ? chords[pass_in.ConsumeIntegralInRange<std::size_t>(0, 6)]
                                                               : pass_in.ConsumeIntegral<uint32_t>();
                state(nr, buttons, before);
                break;
            }
            case 1: {
                const auto request = asked_at;
                const int holder = pass.holder();
                const PassStep step = pass.tick(now);
                // The holder's hold accepted: Up+Square alone down since after the request, for 3 s, complete by the
                // deadline. A late accept (one the poll saw only after the deadline, complete after it) fails here.
                if (step.hand == PassStep::Hand::to_guest) FUZZ_CHECK(hold_accepts(holder, request));
                expired_in_time(step, request);
                check(step, before);
                // A request never waits beyond its 90 s.
                if (before == PassState::pending && request && now - *request > pass::answer_time)
                    FUZZ_CHECK(pass.current() != PassState::pending);
                break;
            }
            case 2:
            case 3: {
                PassAsk asked;
                asked.slot = pass_in.ConsumeIntegralInRange<int>(-1, 4);
                asked.device = devices[pass_in.ConsumeIntegralInRange<std::size_t>(0, 3)];
                asked.watches = pass_in.ConsumeBool();
                asked.holder_kind = static_cast<PassAsk::Holder>(pass_in.ConsumeIntegralInRange<int>(0, 4));
                asked.holder = pass_in.ConsumeIntegralInRange<int>(-1, 4);
                asked.holder_device = devices[pass_in.ConsumeIntegralInRange<std::size_t>(0, 3)];
                for (const int slot : pass.asking(now)) FUZZ_CHECK(slot >= 0 && slot < 4);
                const PassStep step = pass.ask(asked, now);
                check(step, before);
                if (step.notice && *step.notice == PassNotice::asked)
                    FUZZ_CHECK(asked.watches && !asked.device.empty() && asked.device != asked.holder_device &&
                               asked.slot != asked.holder && asked.holder_kind == PassAsk::Holder::stream);
                // A refusal (a controller at the console, both, unknown, nobody) starts nothing and no wait.
                if (asked.holder_kind != PassAsk::Holder::stream)
                    FUZZ_CHECK(step.hand == PassStep::Hand::none && pass.current() == before);
                break;
            }
            case 4: {
                PassAnswer result{};
                const auto action = static_cast<PassAction>(pass_in.ConsumeIntegralInRange<int>(0, 2));
                const auto request = asked_at;
                const int holder = pass.holder();
                const PassStep step = pass.answer(action, devices[pass_in.ConsumeIntegralInRange<std::size_t>(0, 3)], result, now);
                // The web page's accept or decline counts at or before the deadline; after it the request expired (or the
                // holder's hold, complete by then, had accepted).
                if (step.hand == PassStep::Hand::to_guest)
                    FUZZ_CHECK(hold_accepts(holder, request) ||
                               (result == PassAnswer::done && request && now <= *request + pass::answer_time));
                if (step.notice && *step.notice == PassNotice::declined) FUZZ_CHECK(request && now <= *request + pass::answer_time);
                if (result == PassAnswer::expired) FUZZ_CHECK(step.notice && *step.notice == PassNotice::expired);
                expired_in_time(step, request);
                check(step, before);
                (void)pass_answer_line(action, result);
                break;
            }
            case 5: check(pass.pad_gone(nr), before); break;
            case 6:
                give.clear(nr);
                decline.clear(nr);
                check(pass.slot_gone(nr, pass_in.ConsumeBool()), before);
                break;
            case 7:
                // The holder's tap of Up+Square always takes the controller back.
                if (before == PassState::guest) {
                    const auto holder = static_cast<std::size_t>(pass.holder());
                    state(holder, 0, before);
                    if (pass.current() == PassState::guest) {
                        now += std::chrono::milliseconds(1);
                        state(holder, pass::give_chord, pass.current());
                        now += std::chrono::milliseconds(pass_in.ConsumeIntegralInRange<int>(0, 500));
                        state(holder, 0, PassState::guest);
                    }
                    FUZZ_CHECK(pass.current() == PassState::idle);
                }
                break;
            }
        }
    }
    return 0;
}
