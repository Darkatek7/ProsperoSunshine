// SPDX-License-Identifier: GPL-3.0-only
// Taking a profile over from a controller at the console (GitHub issue 77, the basis of issue 71's case B): a stream's
// controller only watches while a controller at the console (a DualSense in the room) plays as the profile it would play
// as (profile_rules.hpp, JoinBlock::at_console). With take_over_at_console = 1 in sunshine.conf (off by default, read within
// seconds: pad_settings.hpp), its player holds Up+Triangle for 2 s, and the host binds the stream's controller to the
// profile beside that one, then takes that one off the bus (sceMbusDisconnectDevice, profile_seat.h). Measured on 13.00 on
// 2026-12-07: a DualSense turned off, and the game read the stream's controller from its next press; the tools' virtual
// pad stayed on the bus after the same call. So the console's controller table is read again after it, and while a
// controller turned off is still on the profile a few seconds later, the stream's controller is taken off again and only
// watches. Taking the profile back at the console stays as before: the DualSense turned on gets the console's "Who's
// using this controller?", and picking the profile there makes give_way take the stream's controller off.
//
// The rules, without system calls and with the time passed in, tested in tests/take_over_test.cpp; input_seats_ps5.cpp
// does the rest:
// - The hold is the ask chord of passing the controller (pass_control.hpp: Up+Triangle, 2 s). It takes over only for a
//   slot that only watches because a controller at the console holds a profile its device may play as (takes_over);
//   for any other watching slot it asks as before. Such a slot's notice names only the take-over, not the ask, so one hold
//   has one meaning for each player.
// - Who may take over: the device may play as the profile by the rules a press goes by (its card, its list, or as the
//   console's user: join_plan), and nothing but the controller at the console keeps it out (take_over_block): never a
//   profile another stream's controller plays as, a card of one the host holds for another device (a list joins such a
//   one, as it does without a controller at the console), or one the device may not play as.
// - The controllers to turn off are those the table listed on the profile before the bind, the host's own left out
//   (console_controllers_on).
// - The check after the turn off goes by those bus ids (still_on): a DualSense turned on again gets a new id (0x30300
//   and 0x60300 in two sessions of the same morning), and that one is a take back for give_way, not a refusal.
// - After a refusal the device waits refused_gap before the next try (TakeOverGate), told once how long.
#pragma once
#include "input/gamepad_map.hpp"
#include "input/pass_control.hpp"
#include "input/profile_rules.hpp"
#include <algorithm>
#include <chrono>
#include <cstdint>
#include <map>
#include <optional>
#include <string>
#include <vector>

namespace prospero {

namespace take_over {
using clock = std::chrono::steady_clock;
inline constexpr uint32_t chord = pass::ask_chord;  // Up+Triangle
inline constexpr auto hold = pass::ask_hold;        // 2 s
// The check after the turn off: its first look (the console logged the DualSense's removal right after the call, but the
// table may list it a moment longer), and when a controller still there counts as one that didn't go.
inline constexpr std::chrono::seconds first_look{2}, give_up{5};
inline constexpr auto refused_gap = switch_cooldown;  // 20 s, as the console's other "why not" notices
}  // namespace take_over

// join_block for a hold that takes the profile over: a controller at the console on it doesn't keep the device out,
// everything else does as before. With at_console counted as none, a profile someone signed in at the console is joined
// as it is (it isn't the host's, and the host never signs it out).
inline JoinBlock take_over_block(ProfileUse use, bool card) {
    use.at_console = Answer::no;
    return join_block(use, card);
}

// Whether a hold takes this profile over: the switch is on, the controller plays as a profile (a card, a list, or the
// console's user; not one that only watches by its plan or has none), a controller at the console is on it, and nothing
// else keeps the device out of it.
inline bool takes_over(bool on, JoinPlan::Kind kind, const ProfileUse &use) {
    using Kind = JoinPlan::Kind;
    if (!on || (kind != Kind::card && kind != Kind::list && kind != Kind::console_user)) return false;
    return use.at_console == Answer::yes && take_over_block(use, kind == Kind::card) == JoinBlock::none;
}

// The controllers at the console on the profile, by their bus ids: those the table lists on it that aren't the host's own
// (own_bus_ids). None while the table can't be gone by.
inline std::vector<uint64_t> console_controllers_on(const ControllerTable &table, uint32_t user, const std::vector<uint64_t> &own) {
    std::vector<uint64_t> found;
    if (!table.known() || !user) return found;
    for (const auto &[device, owner] : table.controllers)
        if (owner == user && std::find(own.begin(), own.end(), device) == own.end()) found.push_back(device);
    return found;
}

// Whether one of the controllers turned off is still on the profile: yes, no, or unknown while the table can't be gone by.
// One listed on another profile went from this one.
inline Answer still_on(const ControllerTable &table, uint32_t user, const std::vector<uint64_t> &turned_off) {
    if (!table.known()) return Answer::unknown;
    for (const auto &[device, owner] : table.controllers)
        if (owner == user && std::find(turned_off.begin(), turned_off.end(), device) != turned_off.end()) return Answer::yes;
    return Answer::no;
}

// One look after the turn off. wait: look again a second later. kept: none of them is on the profile any more, the stream's
// controller plays as it. undo: one is still there by give_up (a controller the call doesn't turn off, like a virtual
// one), or the table couldn't tell by then: the stream's controller goes off again, as two controllers on one profile is
// what the rule keeps from happening.
enum class TakeOverCheck { wait, kept, undo };

inline TakeOverCheck take_over_check(Answer still, take_over::clock::duration since) {
    if (since < take_over::first_look) return TakeOverCheck::wait;
    if (still == Answer::no) return TakeOverCheck::kept;
    return since >= take_over::give_up ? TakeOverCheck::undo : TakeOverCheck::wait;
}

// A device's tries after a refusal (an undo, or a turn off the console refused): the next one after refused_gap, by its
// certificate, so a reconnect doesn't reset it. A hold meanwhile is told how long once.
class TakeOverGate {
public:
    using clock = take_over::clock;
    bool may_try(const std::string &device, clock::time_point now) const {
        const auto found = refused_.find(device);
        return found == refused_.end() || now - found->second.at >= take_over::refused_gap;
    }
    void refused(const std::string &device, clock::time_point now) { refused_[device] = {now, false}; }
    // Whole seconds to wait, the first time a hold comes while the device waits; nullopt after that, or when it may try.
    std::optional<long long> wait_once(const std::string &device, clock::time_point now) {
        const auto found = refused_.find(device);
        if (found == refused_.end() || now - found->second.at >= take_over::refused_gap || found->second.told) return std::nullopt;
        found->second.told = true;
        return std::chrono::ceil<std::chrono::seconds>(found->second.at + take_over::refused_gap - now).count();
    }

private:
    struct Refusal {
        clock::time_point at;
        bool told = false;
    };
    std::map<std::string, Refusal> refused_;  // for the host process's life, one per device that was refused
};

// --- What the console says ---

// A stream's controller that only watches as a controller at the console has its profile (a card, or the console's user).
// can: a hold would take it over (takes_over, and the device may try now); then the notice names that, and not the ask
// for another player's controller, which the same hold would otherwise be.
inline std::string at_console_watch_text(const std::string &who, const std::string &profile, bool can) {
    return who + " only watches: " + profile + " has a controller at the console. " +
           (can ? "To take it over, hold Up+Triangle 2 s (that controller turns off)"
                : "Turn that controller off and press a button") +
           ", or pick another profile's PS5 Screen in Moonlight";
}

// The same for a device with a list, none of whose profiles is free, the first of them taken by a controller at the console.
inline std::string at_console_list_text(const std::string &who, const std::string &profile, bool can) {
    return who + " can't play as " + profile + ": it has a controller at the console. " +
           (can ? "To take it over, hold Up+Triangle 2 s (that controller turns off)"
                : "Turn that controller off and press a button");
}

enum class TakeOverNotice {
    took,         // the stream's controller is on the profile, the controller at the console was turned off
    stayed,       // a controller turned off was still on the profile at give_up, or the table couldn't tell
    refused,      // the console refused to turn it off, or the host can't call that
    wait,         // a hold within refused_gap of a refusal
};

inline std::string take_over_text(TakeOverNotice notice, const std::string &who, const std::string &profile,
                                  long long seconds = 0) {
    switch (notice) {
    case TakeOverNotice::took: return who + " took " + profile + " over. The controller at the console was turned off";
    case TakeOverNotice::stayed:
        return profile + " stays with the controller at the console: it didn't turn off. " + who + " only watches";
    case TakeOverNotice::refused:
        return profile + " stays with the controller at the console: the console didn't let it be turned off. " + who +
               " only watches";
    case TakeOverNotice::wait: return "Wait " + std::to_string(seconds) + " s to take " + profile + " over again";
    }
    return {};
}

}  // namespace prospero
