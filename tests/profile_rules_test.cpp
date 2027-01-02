// SPDX-License-Identifier: GPL-3.0-only
#include "input/profile_rules.hpp"
#include <cassert>
#include <chrono>
#include <optional>
#include <string>
#include <vector>
using namespace prospero;

int main() {
    // Joining: a profile one of the host's controllers holds, of any device, is taken.
    assert(join_block({true, Answer::no, false}) == JoinBlock::held);
    assert(join_block({true, Answer::yes, true}) == JoinBlock::held);
    // Not signed in: the host signs it in.
    assert(join_block({false, Answer::no, false}) == JoinBlock::none);
    // Signed in by the host for a controller that left: free again.
    assert(join_block({false, Answer::yes, true}) == JoinBlock::none);
    // Signed in by someone else: a controller in the room may play as it.
    assert(join_block({false, Answer::yes, false}) == JoinBlock::signed_in_elsewhere);
    // The console didn't say.
    assert(join_block({false, Answer::unknown, false}) == JoinBlock::unknown);
    assert(join_block({false, Answer::unknown, true}) == JoinBlock::unknown);
    // Signed in by the host for another device (in its grace): that device's to come back to. Its card counts it as in
    // use; a device with the profile in its list joins it as before.
    assert(join_block({false, Answer::yes, true, true}, true) == JoinBlock::signed_in_elsewhere);
    assert(join_block({false, Answer::yes, true, true}) == JoinBlock::none);
    assert(join_block({false, Answer::yes, true, false}, true) == JoinBlock::none);
    // Not signed in any more, or held: as without a card.
    assert(join_block({false, Answer::no, false, true}, true) == JoinBlock::none);
    assert(join_block({true, Answer::yes, true, false}, true) == JoinBlock::held);
    assert(join_block({false, Answer::yes, false, false}, true) == JoinBlock::signed_in_elsewhere);
    assert(join_block({false, Answer::unknown, true, true}, true) == JoinBlock::unknown);

    const auto set = *parse_profiles("1b1d9381,1b1d9382,1b1d9383");
    assert((join_order(set, 0) == std::vector<uint32_t>{0x1b1d9381, 0x1b1d9382, 0x1b1d9383}));
    assert((join_order(set, 0x1b1d9382) == std::vector<uint32_t>{0x1b1d9382, 0x1b1d9381, 0x1b1d9383}));
    // A last profile the device no longer has doesn't come first.
    assert((join_order(set, 0x1b1d9389) == std::vector<uint32_t>{0x1b1d9381, 0x1b1d9382, 0x1b1d9383}));
    assert(join_order(*parse_profiles("none"), 0x1b1d9381).empty());

    // A profile picked in Moonlight: the stream's first controller plays as it or not at all, for a device with a list
    // and for one that can choose freely or isn't set yet, whether it holds the host's role or not.
    using Kind = JoinPlan::Kind;
    const auto free = parse_profiles("free");
    for (const auto &any : {free, std::optional<ProfileSet>()}) {
        for (const bool host : {true, false}) {
            const auto first = join_plan(any, 0x1b1d9389, false, 0, 0, host);
            assert(first.kind == Kind::card && (first.order == std::vector<uint32_t>{0x1b1d9389}));
            // A further controller of such a device has no profile: the card named one, and nobody is asked. It watches.
            const auto second = join_plan(any, 0x1b1d9389, true, 0x1b1d9381, 0, host);
            assert(second.kind == Kind::watch && second.order.empty());
        }
        // Without a card (a game, or the plain "PS5 Screen"): the host's controller plays as the console's user, as
        // before cards, whatever profile it last switched to; every other one only watches, where the console asked
        // before.
        assert(join_plan(any, 0, false, 0, 0, true).kind == Kind::console_user);
        assert(join_plan(any, 0, false, 0x1b1d9381, 0, true).kind == Kind::console_user);
        assert(join_plan(any, 0, false, 0, 0, false).kind == Kind::watch);
        assert(join_plan(any, 0, true, 0, 0, false).kind == Kind::watch);
        // Such a device can't switch: a switched profile from somewhere changes nothing.
        assert(join_plan(any, 0x1b1d9389, false, 0, 0x1b1d9381, true).kind == Kind::card);
        assert(join_plan(any, 0, false, 0, 0x1b1d9381, true).kind == Kind::console_user);
    }
    const auto listed = std::optional<ProfileSet>(set);
    for (const bool host : {true, false}) {
        const auto first = join_plan(listed, 0x1b1d9382, false, 0x1b1d9383, 0, host);
        assert(first.kind == Kind::card && (first.order == std::vector<uint32_t>{0x1b1d9382}));
        // A further controller of a device with a list takes the next of its profiles, where it last switched to first.
        const auto second = join_plan(listed, 0x1b1d9382, true, 0x1b1d9383, 0, host);
        assert(second.kind == Kind::list && (second.order == std::vector<uint32_t>{0x1b1d9383, 0x1b1d9381, 0x1b1d9382}));
        // A game started from the list, or a picked profile the device no longer has: its list, as before. The host's
        // role makes no difference: it never played as the console's user.
        for (const uint32_t picked : {0u, 0x1b1d9389u}) {
            const auto plan = join_plan(listed, picked, false, 0, 0, host);
            assert(plan.kind == Kind::list && (plan.order == std::vector<uint32_t>{0x1b1d9381, 0x1b1d9382, 0x1b1d9383}));
        }
        // Its player switched profile in this stream, and the controller is added again (RELEASEPADS, lost): back where
        // it switched to, then the rest of the list, not the card's profile first.
        const auto back = join_plan(listed, 0x1b1d9381, false, 0, 0x1b1d9383, host);
        assert(back.kind == Kind::list && (back.order == std::vector<uint32_t>{0x1b1d9383, 0x1b1d9381, 0x1b1d9382}));
        // A new stream from the card with nothing switched in it: the card, whatever was switched to in older streams.
        assert(join_plan(listed, 0x1b1d9381, false, 0x1b1d9383, 0, host).kind == Kind::card);
        // Switched to a profile the device no longer has: the card again.
        const auto gone = join_plan(listed, 0x1b1d9381, false, 0, 0x1b1d9389, host);
        assert(gone.kind == Kind::card && (gone.order == std::vector<uint32_t>{0x1b1d9381}));
    }
    // A device that only watches has nothing to pick, whatever its stream names or its role.
    for (const bool host : {true, false}) {
        assert(join_plan(parse_profiles("none"), 0x1b1d9381, false, 0, 0, host).kind == Kind::none);
        assert(join_plan(parse_profiles("guest"), 0x1b1d9381, false, 0, 0, host).kind == Kind::none);
        assert(join_plan(parse_profiles("none"), 0, false, 0, 0x1b1d9381, host).kind == Kind::none);
    }

    // A device's new stream and a controller its last one left on the console (the handover).
    {
        const uint32_t user = 0x1b1d9381, other = 0x1b1d9382, third = 0x1b1d9383;
        ConsoleUserPick one;  // user is the one profile signed in
        one.choice = ConsoleUser::one;
        one.user = user;
        one.eligible = {user};
        ConsoleUserPick several;  // user and third are signed in, other isn't (or is held for another device)
        several.choice = ConsoleUser::several;
        several.eligible = {user, third};
        const ConsoleUserPick unknown;  // the console didn't say
        ConsoleUserPick held;  // the one profile signed in is held for another device
        held.choice = ConsoleUser::held;
        for (const auto &any : {free, std::optional<ProfileSet>()}) {
            // The same card again, or a card of the profile it sits in: it stays.
            assert(handover_keeps(any, other, other, user, one));
            assert(handover_keeps(any, user, other, user, one));
            // Another card than the last one and than where it sits: it goes, and a press adds it anew.
            assert(!handover_keeps(any, third, other, other, one));
            assert(!handover_keeps(any, third, other, other, unknown));
            // From a card to a game or the plain "PS5 Screen": it stays where it may still play as the console's user.
            assert(!handover_keeps(any, 0, other, other, one));
            assert(handover_keeps(any, 0, other, user, one));
            assert(handover_keeps(any, 0, 0, user, one));
            // Someone signed in a second profile during the stream, or the console didn't answer at the reconnect: which is
            // the console's user isn't clear, but the stream names no other profile. It stays in the one it sits in while
            // that is still signed in and not held for another device.
            assert(handover_keeps(any, 0, 0, user, several));
            assert(handover_keeps(any, 0, 0, third, several));
            assert(!handover_keeps(any, 0, 0, other, several));  // signed out meanwhile, or another device's now
            assert(handover_keeps(any, 0, 0, user, unknown));
            assert(handover_keeps(any, 0, other, other, unknown));
            assert(!handover_keeps(any, 0, 0, user, held));
            // One added without libSceMbus sits in no profile of the host's: it stays.
            assert(handover_keeps(any, 0, 0, 0, one));
            assert(handover_keeps(any, 0, 0, 0, held));
            assert(!handover_keeps(any, other, 0, 0, one));
        }
        // A device with a list keeps it in its profile for a game, as before cards.
        assert(handover_keeps(listed, 0, user, third, one));
        assert(handover_keeps(listed, 0, user, third, held));
        assert(!handover_keeps(listed, third, user, other, one));
        assert(handover_keeps(listed, third, user, third, one));
    }

    // Seating right after the add: in time, late, or failed; only a late one is tried once more at once.
    {
        using namespace std::chrono_literals;
        assert(seat_verdict(0, 0us) == SeatVerdict::ok);
        assert(seat_verdict(0, 1999us) == SeatVerdict::ok);
        assert(seat_verdict(0, 2ms) == SeatVerdict::late);
        assert(seat_verdict(0, 30ms) == SeatVerdict::late);
        assert(seat_verdict(-1, 0us) == SeatVerdict::failed);
        assert(seat_verdict(static_cast<int>(0x809b0005), 30ms) == SeatVerdict::failed);
        assert(seat_again(SeatVerdict::late) && !seat_again(SeatVerdict::ok) && !seat_again(SeatVerdict::failed));
        static_assert(seat_in_time >= 1ms && seat_in_time <= 5ms);
        // A keyboard or mouse late twice stays off for late_retry_gap, or until its device's controller is seated again.
        LateGuard guard;
        const auto t0 = std::chrono::steady_clock::now();
        assert(guard.may_try(t0));
        guard.late_twice(t0);
        assert(!guard.may_try(t0) && !guard.may_try(t0 + 999ms) && guard.may_try(t0 + late_retry_gap));
        guard.seated_again();
        assert(guard.may_try(t0));
        guard.late_twice(t0);
        guard.late_twice(t0 + 500ms);  // late twice again on its next try: the gap starts anew
        assert(!guard.may_try(t0 + 1200ms) && guard.may_try(t0 + 1500ms));
    }

    // Starting a game while nobody is in front: only a device with profiles of its own starts it for one of them.
    assert(launch_sign_in(set, Answer::no) == LaunchSignIn::yes);
    assert(launch_sign_in(*parse_profiles("1b1d9381,guest"), Answer::no) == LaunchSignIn::yes);
    // Someone is in front: the game starts for them, as before.
    assert(launch_sign_in(set, Answer::yes) == LaunchSignIn::no);
    // Not on a guess.
    assert(launch_sign_in(set, Answer::unknown) == LaunchSignIn::unknown);
    // Free, not set, only watching, or only the Quick Play guest: nothing changes.
    assert(launch_sign_in(*parse_profiles("free"), Answer::no) == LaunchSignIn::no);
    assert(launch_sign_in(std::nullopt, Answer::no) == LaunchSignIn::no);
    assert(launch_sign_in(*parse_profiles("none"), Answer::no) == LaunchSignIn::no);
    assert(launch_sign_in(*parse_profiles("guest"), Answer::no) == LaunchSignIn::no);

    // The welcome screen over that game: X only once the pad has settled, the game runs without the screen and nobody is
    // in front.
    using A = Answer;
    assert(welcome_step({true, A::yes, A::no, A::no}) == WelcomeStep::press);
    assert(welcome_step({false, A::yes, A::no, A::no}) == WelcomeStep::wait);
    assert(welcome_step({true, A::no, A::no, A::no}) == WelcomeStep::wait);
    assert(welcome_step({true, A::unknown, A::no, A::no}) == WelcomeStep::wait);
    assert(welcome_step({true, A::yes, A::unknown, A::no}) == WelcomeStep::wait);
    assert(welcome_step({true, A::yes, A::no, A::unknown}) == WelcomeStep::wait);
    // The game has the screen, or someone is in front: nothing to press.
    assert(welcome_step({true, A::yes, A::yes, A::no}) == WelcomeStep::done);
    assert(welcome_step({false, A::unknown, A::unknown, A::yes}) == WelcomeStep::done);
    static_assert(welcome_window >= std::chrono::seconds(20) && welcome_settle >= std::chrono::milliseconds(500));
    // The greeting: only for a device streaming alone while nobody is in front.
    assert(welcome_greeting(true, A::no));
    assert(!welcome_greeting(true, A::yes));
    assert(!welcome_greeting(true, A::unknown));
    assert(!welcome_greeting(false, A::no));

    // Signing out: never someone else's, nor one a controller of the host sits in.
    assert(sign_out({false, false, Answer::no, Answer::no}) == SignOut::never);
    assert(sign_out({true, true, Answer::no, Answer::no}) == SignOut::never);
    // The profile in front stays signed in, kept for its device (issue 52) and for whoever sits at the TV.
    assert(sign_out({true, false, Answer::yes, Answer::no}) == SignOut::kept);
    assert(sign_out({true, false, Answer::yes, Answer::yes}) == SignOut::kept);
    // Not on a guess: the console didn't say what is in front, or who a controller the console asked about plays as.
    assert(sign_out({true, false, Answer::unknown, Answer::no}) == SignOut::later);
    assert(sign_out({true, false, Answer::no, Answer::unknown}) == SignOut::later);
    // Such a controller plays as it.
    assert(sign_out({true, false, Answer::no, Answer::yes}) == SignOut::later);
    assert(sign_out({true, false, Answer::no, Answer::no}) == SignOut::now);
    // The game the host started for it is still open: it waits, and goes once the game is closed.
    assert(sign_out({true, false, Answer::no, Answer::no, Answer::yes}) == SignOut::later);
    assert(sign_out({true, false, Answer::no, Answer::no, Answer::unknown}) == SignOut::later);
    assert(sign_out({true, false, Answer::no, Answer::no, Answer::no}) == SignOut::now);
    // In front or seated still decides first.
    assert(sign_out({true, false, Answer::yes, Answer::no, Answer::yes}) == SignOut::kept);
    assert(sign_out({true, true, Answer::no, Answer::no, Answer::yes}) == SignOut::never);
    // One the console signed out already (rest mode) is only forgotten, whatever else the console says; no answer isn't that.
    assert(sign_out({true, false, Answer::no, Answer::no, Answer::no, Answer::no}) == SignOut::gone);
    assert(sign_out({true, false, Answer::unknown, Answer::unknown, Answer::yes, Answer::no}) == SignOut::gone);
    assert(sign_out({true, false, Answer::no, Answer::no, Answer::no, Answer::unknown}) == SignOut::now);
    assert(sign_out({false, false, Answer::no, Answer::no, Answer::no, Answer::no}) == SignOut::never);
    assert(sign_out({true, true, Answer::no, Answer::no, Answer::no, Answer::no}) == SignOut::never);
    static_assert(sign_out_grace >= std::chrono::seconds(30) && sign_out_grace <= std::chrono::seconds(60));

    // The host's profiles (issue 52): one kept as it was in front can be joined again, but isn't signed out by the host.
    {
        const std::string a = "device-a", b = "device-b";
        HostProfiles host;
        host.add(0x1b1d9381, a);
        host.add(0x1b1d9382, b);
        host.add(0x1b1d9381, a);
        assert((host.signed_in == std::vector<uint32_t>{0x1b1d9381, 0x1b1d9382}));
        assert(host.knows(0x1b1d9381) && host.signed_in_by_host(0x1b1d9381) && !host.knows(0x1b1d9383));
        // Each is held for the device it was signed in for.
        assert(host.device_of(0x1b1d9381) == a && host.device_of(0x1b1d9382) == b && host.device_of(0x1b1d9383).empty());
        assert(!host.for_other_device(0x1b1d9381, a) && host.for_other_device(0x1b1d9381, b));
        assert(!host.for_other_device(0x1b1d9383, a));  // not the host's at all: join_block goes by signed_in
        assert(host.for_other_device(0x1b1d9381, ""));  // a device the host doesn't know isn't the one
        host.keep(0x1b1d9381);
        assert((host.signed_in == std::vector<uint32_t>{0x1b1d9382}));
        assert((host.kept == std::vector<uint32_t>{0x1b1d9381}));
        assert(host.knows(0x1b1d9381) && !host.signed_in_by_host(0x1b1d9381));
        // Kept, it is held for no device: its device comes back to it, and any other that may play as it joins it too, from
        // its card or its list, as 0.7.0's list did. Only someone signing it out on the console ends that.
        assert(host.device_of(0x1b1d9381).empty());
        assert(!host.for_other_device(0x1b1d9381, a) && !host.for_other_device(0x1b1d9381, b));
        assert(!host.for_other_device(0x1b1d9381, ""));
        assert(join_block({false, Answer::yes, host.knows(0x1b1d9381), host.for_other_device(0x1b1d9381, a)}, true) ==
               JoinBlock::none);
        assert(join_block({false, Answer::yes, host.knows(0x1b1d9381), host.for_other_device(0x1b1d9381, b)}, true) ==
               JoinBlock::none);
        assert(join_block({false, Answer::yes, host.knows(0x1b1d9381), host.for_other_device(0x1b1d9381, b)}) == JoinBlock::none);
        // In its grace it is the device's it was signed in for: another device's card finds it in use, that device's list
        // may join it, as before cards.
        assert(join_block({false, Answer::yes, host.knows(0x1b1d9382), host.for_other_device(0x1b1d9382, a)}, true) ==
               JoinBlock::signed_in_elsewhere);
        assert(join_block({false, Answer::yes, host.knows(0x1b1d9382), host.for_other_device(0x1b1d9382, a)}) == JoinBlock::none);
        // Keeping one the host didn't sign in, or one already kept, changes nothing.
        host.keep(0x1b1d9383);
        host.keep(0x1b1d9381);
        assert((host.kept == std::vector<uint32_t>{0x1b1d9381}) && !host.knows(0x1b1d9383));
        // A controller sits in it: the host's again, signed out after it leaves, and held for that controller's device.
        host.seat(0x1b1d9381, b);
        assert(host.kept.empty() && host.signed_in_by_host(0x1b1d9381) && host.device_of(0x1b1d9381) == b);
        assert(host.for_other_device(0x1b1d9381, a));
        // One signed in by the host that another device's controller joins (from its list) is that device's now.
        host.seat(0x1b1d9382, a);
        assert(host.device_of(0x1b1d9382) == a);
        // Seating one that isn't the host's changes nothing.
        host.seat(0x1b1d9383, a);
        assert(!host.knows(0x1b1d9383) && host.device_of(0x1b1d9383).empty());
        // Signed out on the console: forgotten, so someone else signing it in later blocks the device again.
        host.keep(0x1b1d9382);
        host.forget(0x1b1d9382);
        assert(!host.knows(0x1b1d9382) && host.device_of(0x1b1d9382).empty());
        assert(join_block({false, Answer::yes, host.knows(0x1b1d9382)}) == JoinBlock::signed_in_elsewhere);
        // Signed in anew by the host while kept: the host's again, for the device it was signed in for now.
        host.keep(0x1b1d9381);
        host.add(0x1b1d9381, a);
        assert(host.kept.empty() && host.signed_in_by_host(0x1b1d9381) && host.device_of(0x1b1d9381) == a);
    }

    // Keyboard and mouse: without a stream behind it, only a release, and only on the shared devices.
    for (const bool fallback : {false, true}) {
        assert(kbm_route(false, false, false, fallback) == KbmRoute::none);
        assert(kbm_route(false, false, true, fallback) == KbmRoute::none);
        assert(kbm_route(false, true, true, fallback) == KbmRoute::shared);
        // A stream's device, whatever its profiles: its own devices while it has a profile for them.
        assert(kbm_route(true, false, true, fallback) == KbmRoute::own);
        assert(kbm_route(true, true, true, fallback) == KbmRoute::own);
    }
    // Without one, nothing, never the shared ones, which the console would ask about; but while libSceMbus isn't up and the
    // device would play as the console's user, the shared ones, as before cards.
    assert(kbm_route(true, false, false) == KbmRoute::none);
    assert(kbm_route(true, true, false) == KbmRoute::none);
    assert(kbm_route(true, false, false, true) == KbmRoute::shared);
    assert(kbm_route(true, true, false, true) == KbmRoute::shared);
    // Where a device's own keyboard and mouse sit while none of its controllers does (keyboard_mouse_pad = 0).
    for (const auto &any : {free, std::optional<ProfileSet>()}) {
        assert(padless_kbm(any, 0x1b1d9381) == PadlessKbm::card);
        assert(padless_kbm(any, 0) == PadlessKbm::console_user);
    }
    assert(padless_kbm(listed, 0x1b1d9381) == PadlessKbm::card);
    assert(padless_kbm(listed, 0x1b1d9389) == PadlessKbm::none);  // a card of a profile the device no longer has
    assert(padless_kbm(listed, 0) == PadlessKbm::none);  // a game of the list: no controller says which one yet
    assert(padless_kbm(parse_profiles("none"), 0x1b1d9381) == PadlessKbm::none);
    assert(padless_kbm(parse_profiles("none"), 0) == PadlessKbm::none);
    // Without libSceMbus, an unbound controller only while the console has exactly one profile signed in.
    assert(unbound_ok(1) && !unbound_ok(0) && !unbound_ok(2) && !unbound_ok(-1));

    // The console's user for a device that can choose freely or isn't set yet, streaming a game or the plain "PS5 Screen":
    // the one profile signed in, the console's first while none is, nobody while more are (the console asked then) or
    // while the system doesn't say. The profiles the host holds for another device (in their grace) are left out first.
    {
        const std::string a = "device-a", b = "device-b";
        const uint32_t x = 0x1b1d9381, y = 0x1b1d9382, first = 0x1b1d9381;
        HostProfiles host;
        const auto pick = [&](const std::vector<uint32_t> &listed, int count, const std::string &device) {
            return console_user(listed, count, host, device, first);
        };
        auto got = pick({y}, 1, b);
        assert(got.choice == ConsoleUser::one && got.user == y && (got.eligible == std::vector<uint32_t>{y}));
        got = pick({}, 0, b);
        assert(got.choice == ConsoleUser::first && got.user == first && got.eligible.empty());
        got = pick({x, y}, 2, b);
        assert(got.choice == ConsoleUser::several && got.user == 0 && (got.eligible == std::vector<uint32_t>{x, y}));
        got = pick({}, -1, b);
        assert(got.choice == ConsoleUser::unknown && got.user == 0 && got.eligible.empty());
        // A list longer than the count says goes by the count.
        got = pick({x, y}, 1, b);
        assert(got.choice == ConsoleUser::one && got.user == x);
        // A console without a profile for virtual pads: none, as before.
        assert(console_user({}, 0, host, b, 0).user == 0);

        // x is signed in by the host for device a and in its grace.
        host.add(x, a);
        // Device a comes back: x is its console's user.
        got = pick({x}, 1, a);
        assert(got.choice == ConsoleUser::one && got.user == x);
        // Device b: the one profile signed in is a's for now, so nobody (its card says "in use" too), never the console's
        // first in its place, which is x itself here.
        got = pick({x}, 1, b);
        assert(got.choice == ConsoleUser::held && got.user == 0 && got.eligible.empty());
        // x and y (signed in at the TV): for b, y is the one left. That is 0.7.0's "two signed in" becoming one profile
        // (review F4), left as it is until the console shows whether binding a pad to y takes it from a DualSense.
        got = pick({x, y}, 2, b);
        assert(got.choice == ConsoleUser::one && got.user == y && (got.eligible == std::vector<uint32_t>{y}));
        got = pick({x, y}, 2, a);
        assert(got.choice == ConsoleUser::several && got.user == 0);
        // x was signed out at the TV during its grace, before the host looked: nobody signed in, and the console's first is
        // x, still held for a: nobody for b either.
        got = pick({}, 0, b);
        assert(got.choice == ConsoleUser::held && got.user == 0);
        got = pick({}, 0, a);
        assert(got.choice == ConsoleUser::first && got.user == first);
        // A device the host doesn't know isn't the one it holds x for.
        assert(pick({x}, 1, "").choice == ConsoleUser::held);
        // x is kept, as it was in front when its time came: nobody's now, so it is the console's user for any device, as
        // the console gave it the one controller before cards.
        host.keep(x);
        got = pick({x}, 1, b);
        assert(got.choice == ConsoleUser::one && got.user == x);
        got = pick({}, 0, b);
        assert(got.choice == ConsoleUser::first && got.user == first);
    }

    // A controller the console seated (added without libSceMbus) holds its profile against everyone but its own device's
    // keyboard and mouse.
    assert(unseated_pad_holds(false, false) && unseated_pad_holds(true, false) && unseated_pad_holds(false, true));
    assert(!unseated_pad_holds(true, true));

    // The console's controller table: a read is gone by only when every entry is a controller with one id, and the device
    // said the same owner as the table.
    {
        const uint32_t user1 = 0x1ea2f4d9, user2 = 0x1ea2f4da;
        // The read of every device: none but the controllers (complete, nothing else on a profile).
        const auto read = [](int count, const std::vector<TableEntry> &entries) { return controller_table(count, entries, 0, {}); };
        const TableEntry dualsense{0x1d030d, 1, user1, user1, 0}, stream{0x1e030c, 1, user1, user1, 0};
        assert(read(-1, {}).gap == TableGap::unread && !read(-1, {}).known());
        assert(read(static_cast<int>(0x809b0005u), {}).gap == TableGap::unread);
        const auto empty = read(0, {});
        assert(empty.known() && empty.controllers.empty());
        const auto both = read(2, {dualsense, stream});
        assert(both.known() && both.controllers.size() == 2 && both.controllers[0] == std::make_pair(uint64_t{0x1d030d}, user1));
        // A controller given to nobody (all ones) is on no profile.
        const auto nobody = read(1, {{0x1d030d, 1, 0xffffffffu, 0xffffffffu, 0}});
        assert(nobody.known() && nobody.controllers[0].second == 0);
        // The table's none (all ones) and the device's (0) are the same answer, not an owner that changed; 0xff too.
        assert(read(1, {{0x1d030d, 1, 0xffffffffu, 0, 0}}).known());
        assert(read(1, {{0x1d030d, 1, 0, 0xffffffffu, 0}}).known());
        assert(read(1, {{0x1d030d, 1, 0xffu, 0, 0}}).known());
        assert(owner_none(0) && owner_none(0xff) && owner_none(UINT32_MAX) && !owner_none(user1));
        // 16 may not be all of them; more than were filled the same.
        assert(read(16, std::vector<TableEntry>(16, dualsense)).gap == TableGap::full);
        assert(read(3, {dualsense, stream}).gap == TableGap::full);
        assert(read(1, {{0, 1, user1, user1, 0}}).gap == TableGap::bad_id);
        assert(read(1, {{UINT64_MAX, 1, user1, user1, 0}}).gap == TableGap::bad_id);
        assert(read(2, {dualsense, dualsense}).gap == TableGap::twice);
        assert(read(2, {dualsense, {0x2000000660100, 3, user1, user1, 0}}).gap == TableGap::other_type);
        assert(read(1, {{0x1d030d, 1, user1, 0xffffffffu, static_cast<int>(0x809b0005)}}).gap == TableGap::owner_unknown);
        assert(read(1, {{0x1d030d, 1, user1, user2, 0}}).gap == TableGap::owner_changed);
        assert(read(1, {{0x1d030d, 1, user1, 0, 0}}).gap == TableGap::owner_changed);
        assert(std::string(table_gap_name(TableGap::owner_changed)) == "owner changed");

        // Per profile: those that aren't the host's own. The tools' RemoteEye pad is one like a DualSense.
        const std::vector<uint64_t> own{0x1e030c};
        assert(controllers_at_console(both, user1, own) == 1 && controller_at_console(both, user1, own) == Answer::yes);
        assert(controllers_at_console(both, user1, {}) == 2);
        assert(controllers_at_console(both, user2, own) == 0 && controller_at_console(both, user2, own) == Answer::no);
        // The host's own pad alone on it: free for the table (whose pad it is, ProfileUse::held_by_host says).
        const auto own_only = read(1, {stream});
        assert(controller_at_console(own_only, user1, own) == Answer::no);
        assert(controllers_at_console(read(-1, {}), user1, own) == -1);
        assert(controller_at_console(read(16, std::vector<TableEntry>(16, dualsense)), user1, own) == Answer::unknown);
        assert(controllers_at_console(both, 0, own) == 0);
        assert(table_unknown_why(both, user1, own).empty() && table_unknown_why(read(-1, {}), user1, own) == "unread");

        // Giving way: the host's controller goes on the second read in a row with a controller at the console on its
        // profile, not on one; a read that can't tell, one without it, or another profile starts anew.
        {
            GiveWay state;
            assert(give_way_step(state, user1, controller_at_console(own_only, user1, own)) == GiveWayStep::stay);
            assert(give_way_step(state, user1, controller_at_console(both, user1, own)) == GiveWayStep::stay);
            assert(give_way_step(state, user1, controller_at_console(both, user1, own)) == GiveWayStep::remove);
            gave_way(state);
            assert(state.user == 0 && state.looks == 0 && state.tries == 0);
            assert(give_way_step(state, user1, Answer::yes) == GiveWayStep::stay);
            assert(give_way_step(state, user1, Answer::unknown) == GiveWayStep::stay && state.looks == 0);
            assert(give_way_step(state, user1, Answer::yes) == GiveWayStep::stay);
            assert(give_way_step(state, user1, Answer::no) == GiveWayStep::stay && state.looks == 0);
            // A count for one profile doesn't carry over to another.
            assert(give_way_step(state, user1, Answer::yes) == GiveWayStep::stay);
            assert(give_way_step(state, user2, Answer::yes) == GiveWayStep::stay && state.looks == 1);
            assert(give_way_step(state, user2, Answer::yes) == GiveWayStep::remove);
            // Another profile's controller at the console doesn't count.
            GiveWay other;
            assert(give_way_step(other, user2, controller_at_console(both, user2, own)) == GiveWayStep::stay);
            assert(give_way_step(other, user2, controller_at_console(both, user2, own)) == GiveWayStep::stay);
            // Refused removals: tried again after two more reads, three times in all, then left alone while that
            // controller stays; once it goes, a new one counts from the start.
            GiveWay refused;
            for (int round = 1; round <= give_way_tries; ++round) {
                assert(give_way_step(refused, user1, Answer::yes) == GiveWayStep::stay);
                assert(give_way_step(refused, user1, Answer::yes) == GiveWayStep::remove);
                assert(give_way_refused(refused) == (round == give_way_tries));
            }
            assert(give_way_step(refused, user1, Answer::yes) == GiveWayStep::gave_up);
            assert(give_way_step(refused, user1, Answer::yes) == GiveWayStep::gave_up);
            assert(give_way_step(refused, user1, Answer::no) == GiveWayStep::stay && refused.tries == 0);
            assert(give_way_step(refused, user1, Answer::yes) == GiveWayStep::stay);
            assert(give_way_step(refused, user1, Answer::yes) == GiveWayStep::remove);
        }

        // The read of every device (S2): the system's own devices (no owner) don't count; another kind of device on a
        // profile that isn't the host's makes that profile unknown, and only a "no" becomes unknown: a controller at the
        // console stays one. Run B on 13.00 listed types 4, 5 and 2 with owner 0xff.
        const std::vector<TableEntry> system{{0x0011000000000001, 4, 0xff, 0, 0},
                                             {0x0012000000000001, 5, 0xff, 0, 0},
                                             {0x0013000000000001, 2, 0xff, 0, 0},
                                             {0x0002000000000000, 2, 0xffffffffu, 0, 0}};
        auto with_system = system;
        with_system.push_back(stream);
        const auto quiet = controller_table(1, {stream}, static_cast<int>(with_system.size()), with_system);
        assert(quiet.known() && quiet.others.empty() && quiet.records == 5);
        assert(controller_at_console(quiet, user1, own) == Answer::no && controller_at_console(quiet, user2, own) == Answer::no);
        auto with_other = with_system;
        with_other.push_back({0x0003000000001234, 3, user1, 0, 0});
        const auto other = controller_table(1, {stream}, static_cast<int>(with_other.size()), with_other);
        assert(other.known() && other.others.size() == 1);
        assert(controller_at_console(other, user1, own) == Answer::unknown &&
               controller_at_console(other, user2, own) == Answer::no);
        assert(table_unknown_why(other, user1, own) == "other device type 3 0x3000000001234 on it" &&
               table_unknown_why(other, user2, own).empty());
        // ... unless it is the host's own (a device's keyboard, seated by its typed bus id).
        const std::vector<uint64_t> own_kbd{0x1e030c, 0x0003000000001234};
        assert(controller_at_console(other, user1, own_kbd) == Answer::no);
        // A controller at the console beside it: still yes.
        const auto other_and_pad = controller_table(2, {dualsense, stream}, static_cast<int>(with_other.size()), with_other);
        assert(controllers_at_console(other_and_pad, user1, own) == 1);
        // The read of every device failed or came back full: every profile without a controller at the console on it is
        // unknown, one with a controller stays in use.
        for (const int all : {-1, 16}) {
            const auto gap = controller_table(2, {dualsense, stream}, all, std::vector<TableEntry>(16, dualsense));
            assert(gap.known() && gap.others_gap == (all < 0 ? TableGap::unread : TableGap::full));
            assert(controller_at_console(gap, user2, own) == Answer::unknown &&
                   controller_at_console(gap, user1, own) == Answer::yes);
            assert(table_unknown_why(gap, user2, own) == (all < 0 ? "other devices unread" : "other devices full"));
        }
        assert(controller_table(0, {}, 5, system).others_gap == TableGap::full);

        // The host's own devices (own_bus_ids): its pads, those removed lately or whose removal failed, its keyboards and
        // mice by their handle and by their typed bus id, and the ids its devices' own were seated by; 0 is no device.
        OwnDevices devices;
        devices.pads = {0x1e030c, 0};
        devices.removed = {0x1d030d};
        devices.keyboards = {0x1234};
        devices.mice = {0x1235};
        devices.buses = {0x0003000000001234, 0};
        const auto ids = own_bus_ids(devices);
        const auto has = [&](uint64_t id) { return std::find(ids.begin(), ids.end(), id) != ids.end(); };
        assert(has(0x1e030c) && has(0x1d030d) && has(0x00030000001d030d) && has(0x00040000001d030d));
        assert(has(0x1234) && has(0x0003000000001234) && has(0x1235) && has(0x0004000000001235) && !has(0x0004000000001234));
        assert(!has(0) && ids.size() == 8);
        // A pad removed a moment ago and still in the table doesn't count as a controller at the console.
        const auto lingering = read(1, {dualsense});
        assert(controller_at_console(lingering, user1, ids) == Answer::no &&
               controller_at_console(lingering, user1, {}) == Answer::yes);

        ProfileUse use;
        // A card of a profile someone signed in at the console without a controller on it plays; with one it watches;
        // where the table can't be read, as before: signed in by someone else is in use.
        use = {false, Answer::yes, false, false, Answer::no};
        assert(join_block(use, true) == JoinBlock::none && join_block(use) == JoinBlock::none);
        use.at_console = Answer::yes;
        assert(join_block(use, true) == JoinBlock::at_console && join_block(use) == JoinBlock::at_console);
        use.at_console = Answer::unknown;
        assert(join_block(use, true) == JoinBlock::signed_in_elsewhere && join_block(use) == JoinBlock::signed_in_elsewhere);
        // Held for another device (its grace) stays in use for a card without a controller at the console; a device with a
        // list joins it as before, unless a controller at the console is on it now.
        use = {false, Answer::yes, true, true, Answer::no};
        assert(join_block(use, true) == JoinBlock::signed_in_elsewhere && join_block(use) == JoinBlock::none);
        use.at_console = Answer::yes;
        assert(join_block(use, true) == JoinBlock::at_console && join_block(use) == JoinBlock::at_console);
        // Signed in by the host (or kept) for this device, with a DualSense picked up at the console on it meanwhile.
        use = {false, Answer::yes, true, false, Answer::yes};
        assert(join_block(use, true) == JoinBlock::at_console && join_block(use) == JoinBlock::at_console);
        // Another device's pad of the host on it: held, whatever the table says.
        use = {true, Answer::yes, false, false, Answer::no};
        assert(join_block(use, true) == JoinBlock::held);
        // The console didn't say whether it is signed in: unknown first.
        use = {false, Answer::unknown, false, false, Answer::yes};
        assert(join_block(use, true) == JoinBlock::unknown);
        // Not signed in: the host signs it in, table or not; a controller on it all the same keeps it out.
        assert(join_block({false, Answer::no, false, false, Answer::no}) == JoinBlock::none);
        assert(join_block({false, Answer::no, false, false, Answer::yes}) == JoinBlock::at_console);

        // What each kind of controller does with it (join_outcome, add_pad): a card or the console's user with a controller
        // at the console on its profile watches and tries again at a press; a list goes on to its next profile, it never
        // stops at a busy one; a card someone else has is in use for the stream; the console's user joins one signed in
        // elsewhere.
        using Kind = JoinPlan::Kind;
        assert(join_outcome(Kind::card, JoinBlock::at_console) == JoinOutcome::watch);
        assert(join_outcome(Kind::console_user, JoinBlock::at_console) == JoinOutcome::watch);
        for (const auto block : {JoinBlock::at_console, JoinBlock::held, JoinBlock::signed_in_elsewhere, JoinBlock::unknown})
            assert(join_outcome(Kind::list, block) == JoinOutcome::skip);
        assert(join_outcome(Kind::list, JoinBlock::none) == JoinOutcome::join);
        assert(join_outcome(Kind::card, JoinBlock::held) == JoinOutcome::in_use);
        assert(join_outcome(Kind::card, JoinBlock::signed_in_elsewhere) == JoinOutcome::in_use);
        assert(join_outcome(Kind::card, JoinBlock::unknown) == JoinOutcome::skip);
        assert(join_outcome(Kind::console_user, JoinBlock::signed_in_elsewhere) == JoinOutcome::join);
        assert(join_outcome(Kind::console_user, JoinBlock::held) == JoinOutcome::skip);
        assert(join_outcome(Kind::console_user, JoinBlock::unknown) == JoinOutcome::skip);
        // The console's user signed in by someone else: beside them only where the table can't be read or shows no
        // controller on it; with one, the pad watches.
        const auto console_user_outcome = [&](Answer at) {
            return join_outcome(Kind::console_user, join_block({false, Answer::yes, false, false, at}));
        };
        assert(console_user_outcome(Answer::unknown) == JoinOutcome::join);
        assert(console_user_outcome(Answer::no) == JoinOutcome::join);
        assert(console_user_outcome(Answer::yes) == JoinOutcome::watch);

        // A device's own keyboard and mouse (padless_kbm_joins): as the first controller would, until one of them sits in
        // the profile; from then on a controller at the console that came, or a table that can't be read any more, doesn't
        // take them away (S3). Another controller of the host's in it, or the console not answering, does.
        assert(!padless_kbm_joins(PadlessKbm::card, JoinBlock::at_console, false));
        assert(padless_kbm_joins(PadlessKbm::card, JoinBlock::at_console, true));
        assert(!padless_kbm_joins(PadlessKbm::console_user, JoinBlock::at_console, false));
        assert(padless_kbm_joins(PadlessKbm::console_user, JoinBlock::at_console, true));
        assert(!padless_kbm_joins(PadlessKbm::card, JoinBlock::signed_in_elsewhere, false));
        assert(padless_kbm_joins(PadlessKbm::card, JoinBlock::signed_in_elsewhere, true));
        assert(padless_kbm_joins(PadlessKbm::console_user, JoinBlock::signed_in_elsewhere, false));
        for (const bool sits : {false, true}) {
            assert(!padless_kbm_joins(PadlessKbm::card, JoinBlock::held, sits));
            assert(!padless_kbm_joins(PadlessKbm::console_user, JoinBlock::held, sits));
            assert(!padless_kbm_joins(PadlessKbm::card, JoinBlock::unknown, sits));
            assert(!padless_kbm_joins(PadlessKbm::none, JoinBlock::none, sits));
            assert(padless_kbm_joins(PadlessKbm::card, JoinBlock::none, sits));
        }

        // A game started while nobody is in front (launch_profile): signed in by the host first when it isn't; one the host
        // signed in or kept is adopted with its grace; one someone signed in at the console without a controller on it is
        // joined as it is and never becomes the host's; with a controller on it, or where the table can't be read, it is
        // skipped.
        assert(launch_profile({false, Answer::no, false, false, Answer::no}) == LaunchProfile::sign_in);
        assert(launch_profile({false, Answer::no, false, false, Answer::unknown}) == LaunchProfile::sign_in);
        assert(launch_profile({false, Answer::yes, true, false, Answer::no}) == LaunchProfile::adopt);
        assert(launch_profile({false, Answer::yes, true, false, Answer::unknown}) == LaunchProfile::adopt);
        assert(launch_profile({false, Answer::yes, false, false, Answer::no}) == LaunchProfile::join_as_is);
        assert(launch_profile({false, Answer::yes, false, false, Answer::unknown}) == LaunchProfile::skip);
        assert(launch_profile({false, Answer::yes, false, false, Answer::yes}) == LaunchProfile::skip);
        assert(launch_profile({false, Answer::yes, true, false, Answer::yes}) == LaunchProfile::skip);
        assert(launch_profile({true, Answer::yes, true, false, Answer::no}) == LaunchProfile::skip);
        assert(launch_profile({false, Answer::unknown, false, false, Answer::no}) == LaunchProfile::skip);

        // A device's own pad of the host doesn't keep the device out of the profile in the table (a quick reconnect keeps
        // its pad): with its id in own, User1 has no controller at the console; the tools' pad beside it does.
        const auto table = read(2, {dualsense, stream});
        assert(controller_at_console(read(1, {stream}), user1, own) == Answer::no);
        const ProfileUse with_tools{false, Answer::yes, false, false, controller_at_console(table, user1, own)};
        assert(join_block(with_tools, true) == JoinBlock::at_console);

        // Where the table can't be read, every decision is the one before it, for every case: join_block, and what a
        // card, a list and the console's user do with it (add_pad at c66b4ed), and the game's start.
        for (int held_by_host = 0; held_by_host < 2; ++held_by_host)
            for (int signed_in = 0; signed_in < 3; ++signed_in)
                for (int host_signed_in = 0; host_signed_in < 2; ++host_signed_in)
                    for (int other = 0; other < 2; ++other)
                        for (int card = 0; card < 2; ++card) {
                            const ProfileUse u{held_by_host != 0, static_cast<Answer>(signed_in), host_signed_in != 0, other != 0,
                                               Answer::unknown};
                            JoinBlock before = JoinBlock::none;
                            if (u.held_by_host)
                                before = JoinBlock::held;
                            else if (u.signed_in == Answer::unknown)
                                before = JoinBlock::unknown;
                            else if (u.signed_in == Answer::yes && (!u.host_signed_in || (card && u.for_other_device)))
                                before = JoinBlock::signed_in_elsewhere;
                            assert(join_block(u, card != 0) == before);
                            const auto block = join_block(u, card != 0);
                            if (card) {
                                const auto was = block == JoinBlock::none ? JoinOutcome::join
                                                 : block == JoinBlock::held || block == JoinBlock::signed_in_elsewhere
                                                     ? JoinOutcome::in_use
                                                     : JoinOutcome::skip;
                                assert(join_outcome(Kind::card, block) == was);
                            } else {
                                assert(join_outcome(Kind::list, block) ==
                                       (block == JoinBlock::none ? JoinOutcome::join : JoinOutcome::skip));
                                assert(join_outcome(Kind::console_user, block) ==
                                       (block == JoinBlock::none || block == JoinBlock::signed_in_elsewhere ? JoinOutcome::join
                                                                                                            : JoinOutcome::skip));
                                const auto launch = launch_profile(u);
                                const auto launch_was = block != JoinBlock::none    ? LaunchProfile::skip
                                                        : u.signed_in == Answer::no ? LaunchProfile::sign_in
                                                                                    : LaunchProfile::adopt;
                                assert(launch == launch_was);
                            }
                        }

        // Rule 5: a profile someone signed in at the console stays theirs. A card's controller joins it as it is (no
        // sign-in), a list's and a game's start the same; it leaves; the host starts no grace for it, never signs it out,
        // never holds it for a device, and another device's card of it is free again with no controller on it.
        HostProfiles host;
        const ProfileUse at_tv{false, Answer::yes, host.knows(user1), host.for_other_device(user1, "device-a"), Answer::no};
        assert(join_outcome(Kind::card, join_block(at_tv, true)) == JoinOutcome::join);
        assert(join_outcome(Kind::list, join_block(at_tv)) == JoinOutcome::join);
        assert(join_outcome(Kind::console_user, join_block(at_tv)) == JoinOutcome::join);
        assert(launch_profile(at_tv) == LaunchProfile::join_as_is);
        // The pad sits in it (add_pad: no sign-in, as it is signed in; HostProfiles::seat), then leaves.
        host.seat(user1, "device-a");
        assert(!host.knows(user1) && host.device_of(user1).empty() && !host.for_other_device(user1, "device-b"));
        assert(!starts_grace(host, user1, false));
        assert(sign_out({host.signed_in_by_host(user1), false, Answer::no, Answer::no, Answer::no}) == SignOut::never);
        assert(join_block({false, Answer::yes, host.knows(user1), host.for_other_device(user1, "device-b"), Answer::no}, true) ==
               JoinBlock::none);
        // One the host signed in does start its grace once its last controller left, and not while one sits in it.
        host.add(user2, "device-a");
        assert(starts_grace(host, user2, false) && !starts_grace(host, user2, true) && !starts_grace(host, 0, false));
    }
    // Issue 106: a profile that only counts as in use as the controller table can't be read says what helps.
    {
        const std::string other = "Phone only watches: User1 is in use on the console. To play, leave the stream and pick another "
                                  "profile in Moonlight";
        assert(card_in_use_text("Phone", "User1", false, true) == other);
        assert(card_in_use_text("Phone", "User1", true, false) == other);  // a device with a list has no plain PS5 Screen
        assert(card_in_use_text("Phone", "User1", true, true) ==
               "Phone only watches: User1 is signed in on the console. To play, leave the stream, turn off the controller at the "
               "console and start the PS5 Screen without a name");
    }
    return 0;
}
