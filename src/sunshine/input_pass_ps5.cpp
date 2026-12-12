// SPDX-License-Identifier: GPL-3.0-only
// Passing the controller between Moonlight devices on the PS5 (input/pass_control.hpp has the rules): who may ask and who
// holds the game's controller, the guest's states into the holder's virtual pad, what the console wants from that pad
// (motors, light bar, trigger effects, the haptic channel's rumble) to whoever drives it, the notices, and the web page's
// answers. Nothing on the console's bus changes: no device comes or goes, nothing is bound, nobody is signed in. A
// controller at the console holding the game (the console's controller table shows one on the profile in front and no pad
// of the host's sits in it) can't pass yet: the host can't read its buttons, and passing never binds, unbinds or
// disconnects a device it didn't add. Taking a profile over (input/take_over.hpp, take_over_hold) is the one place the
// host turns off a controller at the console, for a device that may play as that profile, with the same hold.
#include "input/gamepad_map.hpp"
#include "input/pass_control.hpp"
#include "platform/ps5/pad.h"
#include "platform/ps5/profile_seat.h"
#include "sunshine/input_ps5_internal.hpp"
#include "sunshine/platform_ps5.hpp"
#include "src/config.h"
#include "src/logging.h"
#include "src/platform/common.h"
#include <chrono>
#include <cstdint>
#include <mutex>
#include <string>
#include <string_view>
#include <utility>

using namespace std::literals;

namespace platf {

namespace {

// A device by its name for the notices.
std::string device_name(const std::string &cert) {
    const auto device = paired_device(cert);
    return device.name.empty() ? "A device"s : device.name;
}

// The holder by the profile its controller plays as, else by its device's name.
std::string holder_name(const input_raw_t &input, int h, const std::string &cert) {
    if (h >= 0 && h < MAX_GAMEPADS && input.pads[h] && input.seat[h]) return profile_name(input.seat[h]);
    return device_name(cert);
}

// Whether slot nr's device still streams, by the list poll_pad_output reads once a second.
bool streams(const input_raw_t &input, int nr) {
    return prospero::still_streams(input.streaming, input.streaming_known, input.owner[nr]);
}

// The profile the holder's controller plays as: the console's word, 0 when the console says it gives the controller to
// nobody (nobody: set then); only where the console doesn't answer, where the host seated it (0 when it didn't).
uint32_t plays_as(const input_raw_t &input, int h, bool *nobody = nullptr) {
    if (nobody) *nobody = false;
    if (uint32_t owner = 0; ps_profile_owner(ps_pad_device_id(input.pads[h]), &owner) == 0) {
        if (owner && owner != PS_PAD_NO_USER) return owner;
        if (nobody) *nobody = true;
        return 0;
    }
    return input.seat[h];
}

// The slot of the host's pad the game reads, among the pads that play as the profile in front (plays_as, as pass_tick's
// once-a-second check reads it, so no request is posted for a pad the console moved away and ended a second later; a pad
// the console gives to nobody plays as none): the one the host seated there, else the first other (added unbound,
// prospero::unbound_ok, or moved there by the console); -1 for none. Whether a controller at the console plays as that
// profile too is pass_ask's to find out. A pad whose device no longer streams (kept on the console after its stream
// ended) holds nothing: nobody could answer for it. front: that profile, 0 when the console didn't say.
int holder_slot(const input_raw_t &input, uint32_t &front) {
    front = 0;
    if (ps_profile_foreground(&front) != 0 || !front) {
        front = 0;
        return -1;
    }
    int other = -1;
    for (int m = 0; m < MAX_GAMEPADS; ++m) {
        if (!input.pads[m] || !streams(input, m) || plays_as(input, m) != front) continue;
        if (input.seat[m] == front) return m;
        if (other < 0) other = m;
    }
    return other;
}

// Whether the device with this certificate may ask from slot nr (prospero::may_ask), but for the slot watching: called
// also while the slot is about to watch (add_pad's notice). nr -1: the device as a whole (its stream starting).
bool may_ask_from(const input_raw_t &input, const std::string &cert, int nr) {
    bool own_pad = false;
    for (int m = 0; m < MAX_GAMEPADS && !own_pad; ++m) own_pad = input.pads[m] && input.owner[m] == cert;
    return prospero::may_ask(true, true, nr >= 0 && input.pass_barred[nr], own_pad, !cert.empty());
}

// A request as the host finds it once slot nr held the ask chord: may it ask (it only watches, its device has no controller
// on the console, it wasn't released from the web page since it last joined), and who holds the game's controller. The
// console is asked only for a slot that may ask. front: the profile in front, for a host's pad found holding it.
prospero::PassAsk pass_ask(input_raw_t &input, int nr, std::chrono::steady_clock::time_point now, uint32_t &front) {
    front = 0;
    prospero::PassAsk asked;
    asked.slot = nr;
    asked.device = input.owner[nr];
    asked.watches = input.waiting[nr] && input.spectating[nr] && may_ask_from(input, asked.device, nr);
    if (!asked.watches) {
        BOOST_LOG(debug) << "PS5 virtual pad "sv << nr << ": Up+Triangle held, but it doesn't only watch; nothing asked"sv;
        return asked;
    }
    // A request waits or a turn runs: it is about that holder, and the console needn't be asked (PassControl::ask says
    // "already waiting" or "passed already").
    if (input.pass.current() != prospero::PassState::idle) {
        asked.holder_kind = prospero::PassAsk::Holder::stream;
        asked.holder = input.pass.holder();
        asked.holder_device = input.pass.holder_device();
        return asked;
    }
    // No game in front (the home screen, the console's own screens): nothing to pass.
    if (!input.game_in_front) return asked;
    if (const int h = holder_slot(input, front); h >= 0) {
        asked.holder = h;
        asked.holder_device = input.owner[h];
        // A controller at the console on the same profile (one that came after the table's read at the pad's join, and
        // the pad was bound beside it): the game may read that one, and which it reads can't be told. Read each time, also
        // within the 20 s of a notice (table_quiet): the answer decides whether a request starts, not only a notice. A
        // table that can't be read for the profile doesn't stop it: the host's pad is the one it knows of (logged).
        std::string note;
        const auto at_console = controller_at_console_on(input, front, note);
        BOOST_LOG(info) << "PS5 virtual pad "sv << nr << ": asks for the controller of pad "sv << h << ", "sv
                        << (at_console == prospero::Answer::yes ? "a controller at the console plays as its profile too"sv
                            : at_console == prospero::Answer::unknown
                                ? "whether a controller at the console plays as its profile isn't known"sv
                                : "no controller at the console plays as its profile"sv)
                        << " ("sv << note << ')';
        asked.holder_kind =
            at_console == prospero::Answer::yes ? prospero::PassAsk::Holder::shared : prospero::PassAsk::Holder::stream;
    } else if (front && input.pass.table_quiet(now)) {
        // Its notice came lately: no read for none. A controller at the console that went meanwhile stays unknown until
        // the gap ends, so this ask posts nothing.
        BOOST_LOG(debug) << "PS5 virtual pad "sv << nr
                         << ": asks for the controller, the console's table not read (its notice came lately)"sv;
        asked.holder_kind = prospero::PassAsk::Holder::unknown;
    } else if (front) {
        std::string note;
        const auto at_console = controller_at_console_on(input, front, note);
        BOOST_LOG(info) << "PS5 virtual pad "sv << nr
                        << ": asks for the controller, no stream's controller plays as the profile in front ("sv << note << ')';
        if (at_console == prospero::Answer::yes) asked.holder_kind = prospero::PassAsk::Holder::console;
        if (at_console == prospero::Answer::unknown) asked.holder_kind = prospero::PassAsk::Holder::unknown;
    }
    return asked;
}

// What happened, for the log (no names: it goes into the report people post).
std::string_view pass_word(prospero::PassNotice notice) {
    using prospero::PassNotice;
    switch (notice) {
    case PassNotice::asked: return "asks for the holder's controller"sv;
    case PassNotice::accepted: return "the holder passed the controller"sv;
    case PassNotice::declined: return "the holder declined"sv;
    case PassNotice::expired: return "the request expired"sv;
    case PassNotice::taken_back: return "the holder took the controller back"sv;
    case PassNotice::guest_left: return "the guest left"sv;
    case PassNotice::holder_gone: return "the holder's controller no longer plays"sv;
    case PassNotice::holder_back: return "the holder's device reconnected"sv;
    case PassNotice::wait: return "asked again too soon"sv;
    case PassNotice::busy: return "asked while another request waits"sv;
    case PassNotice::passed: return "asked while the controller is passed"sv;
    case PassNotice::at_console: return "asked, but a controller at the console holds the game"sv;
    case PassNotice::unknown: return "asked, but the console's controller table can't tell who holds the game"sv;
    case PassNotice::nobody: return "asked, but no stream's controller plays as the profile in front"sv;
    case PassNotice::shared: return "asked, but a controller at the console plays as the holder's profile too"sv;
    }
    return "?"sv;
}

// The holder's controller goes to neutral. The write can fail while the pad stays (its ioctl's error, pad.c): said in the
// log, as nothing sends it again.
void neutral(input_raw_t &input, int nr, std::string_view when) {
    input.motion[nr] = {};
    ps_pad *pad = input.pads[nr];
    const int rc = pad ? ps_pad_neutral(pad) : 0;
    if (pad && rc == 0) prospero::pad_test::board().neutral(nr);
    if (rc != 0)
        BOOST_LOG(warning) << "PS5 virtual pad "sv << nr << ": its neutral state didn't go "sv << when << " ("sv << rc
                           << "); what was held stays down until its driver's next state"sv;
}

// A slot's keyboard PS (Windows+Esc) and what goes with it: nothing of it outlasts a handover.
void forget_keyboard_ps(input_raw_t &input, int nr) {
    input.keyboard_ps[nr] = input.keyboard_ps_up[nr] = false;
    input.keyboard_ps_until[nr] = {};
}

// Does what a step says: at a handover, the holder's controller lets go of everything (nothing either side held stays
// down in the game), the one who stops driving stops feeling it (motors still, trigger effects off), the one who drives
// next gets the light bar anew and the rest as the game sends it, and its input waits until its client lets go of what
// it holds then (a finger down then stays out until it lifts). When a request starts and when the guest gets the
// controller, the guest device's own keyboard and mouse let go of what they hold in the holder's profile. Then the
// notice. Caller holds input.mutex.
void apply_pass(input_raw_t &input, const prospero::PassStep &step) {
    using Hand = prospero::PassStep::Hand;
    if (!step.notice && step.hand == Hand::none) return;
    const int g = step.guest, h = step.holder;
    const bool slots = g >= 0 && g < MAX_GAMEPADS && h >= 0 && h < MAX_GAMEPADS;
    // The guest's keyboard and mouse in the holder's profile (guest_kbm_withheld keeps them out from here): what they
    // hold and their queued text go, and where they went without a controller is looked at anew. Never for profile 0,
    // which would be wherever they sit.
    const auto guest_kbm_out = [&] {
        if (!input.pass_as || step.guest_device.empty()) return;
        let_go_kbm(input, step.guest_device, input.pass_as);
        forget_padless_route(step.guest_device);
    };
    // The holder's controller from neutral; its feedback as if nothing had been sent, so that the next read of what the
    // console wants goes out to whoever drives it now.
    const auto restart_holder = [&] {
        neutral(input, h, "at the handover"sv);
        input.touch[h].hold_out();
        input.back[h] = input.ps_held[h] = false;
        input.combo[h] = {};
        input.switch_since[h] = {};
        input.switch_done[h] = false;
        input.motors[h] = {0, 0};
        input.triggers[h] = prospero::triggers_off;
        input.colors[h] = {};
    };
    // Whether a slot's client held something in its last state that the console would get: then it has to let go first
    // once it gets the controller.
    const auto holds = [&](int nr) {
        const gamepad_state_t &last = input.last_state[nr];
        return prospero::handover_holds(last.buttonFlags, last.lt, last.rt, last.lsX, last.lsY, last.rsX, last.rsY);
    };
    if (step.notice == prospero::PassNotice::asked && slots) guest_kbm_out();
    if (slots && step.hand != Hand::none) {
        input.touch[g].hold_out();
        input.combo[g] = {};
        input.ps_held[g] = false;
        forget_keyboard_ps(input, g);
        forget_keyboard_ps(input, h);
        input.pass_waits = false;
        switch (step.hand) {
        case Hand::to_guest:
            feedback_off(input, h);
            restart_holder();
            // What the holder's keyboard and mouse hold lets go too: they stay out of the game from now (kbm_for_input).
            let_go_kbm(input, step.holder_device, input.seat[h]);
            guest_kbm_out();
            input.pass_gate[h] = false;
            input.pass_gate[g] = holds(g);
            break;
        // ended: the holder's controller is about to go (or went); while it is still there it lets go as well, as the
        // console may refuse to remove it (release_pads).
        case Hand::to_holder:
        case Hand::ended:
            feedback_off(input, g);
            restart_holder();
            input.pass_gate[g] = false;
            input.pass_gate[h] = holds(h);
            break;
        case Hand::none: break;
        }
    }
    if (input.pass.current() == prospero::PassState::idle) input.pass_as = 0;
    if (!step.notice) return;
    BOOST_LOG(info) << "PS5 pass: "sv << pass_word(*step.notice) << (g >= 0 ? " (guest pad "s + std::to_string(g) : ""s)
                    << (h >= 0   ? ", holder pad "s + std::to_string(h) + ')'
                        : g >= 0 ? ")"s
                                 : ""s);
    const std::string text =
        prospero::pass_notice_text(step, device_name(step.guest_device), holder_name(input, h, step.holder_device));
    if (!text.empty()) ps_notify(text.c_str());
}

// No game in front while the guest drives: the holder's controller lets go of what the guest held, at once (not only at
// its next state), and the guest's input waits. Caller holds input.mutex.
void wait_for_game(input_raw_t &input, int g) {
    if (input.pass_waits) return;
    input.pass_waits = true;
    input.touch[g].hold_out();
    neutral(input, input.pass.holder(), "as no game is in front"sv);
    BOOST_LOG(info) << "PS5 virtual pad "sv << g << ": no game in front, its input for another player's controller waits"sv;
}

// The guest's state into the holder's controller: never PS or Create (also not as a held Select, Windows+Esc or the
// keyboard pad's F1 and F2), never a profile switch (the holder's switch_since isn't touched), nothing while no game is in
// front, and nothing its client held at the handover until it lets go. Caller holds input.mutex.
void drive(input_raw_t &input, int g, const gamepad_state_t &state, bool real) {
    const int h = input.pass.holder();
    ps_pad *pad = h >= 0 ? input.pads[h] : nullptr;
    if (!pad) return;
    const auto now = std::chrono::steady_clock::now();
    const bool used = prospero::wakes_pad(state.buttonFlags, state.lt, state.rt, state.lsX, state.lsY, state.rsX, state.rsY);
    // The holder's controller is in use, by the guest: SEATS' idle (the Players tab's "no input" alert) goes by it.
    if (used) input.last_used[h] = now;
    if (!input.game_in_front) {
        wait_for_game(input, g);
        if (used && now - input.pass_waits_told >= prospero::switch_cooldown) {
            input.pass_waits_told = now;
            ps_notify(prospero::pass_waits_text(device_name(input.pass.guest_device())).c_str());
        }
        return;
    }
    if (std::exchange(input.pass_waits, false))
        BOOST_LOG(info) << "PS5 virtual pad "sv << g
                        << ": a game is in front, its input for another player's controller goes through again"sv;
    const bool holds = prospero::handover_holds(state.buttonFlags, state.lt, state.rt, state.lsX, state.lsY, state.rsX, state.rsY);
    if (!prospero::neutral_gate(input.pass_gate[g], holds, real)) return;
    uint32_t pressed = state.buttonFlags;
    if (input.touch_combo[g]) {
        const int64_t now_ms = std::chrono::duration_cast<std::chrono::milliseconds>(now.time_since_epoch()).count();
        pressed = input.combo[g].apply(pressed, now_ms, config::input.back_button_timeout.count());
    }
    const uint32_t passed = prospero::guest_buttons(pressed);
    if ((pressed & ~passed) && !input.ps_held[g])
        BOOST_LOG(info) << "PS5 virtual pad "sv << g << ": PS or Create ignored, it plays another player's controller"sv;
    input.ps_held[g] = pressed & ~passed;
    const auto mapped = prospero::map_gamepad(passed, state.lt, state.rt, state.lsX, state.lsY, state.rsX, state.rsY);
    ps_pad_state out{mapped.buttons, mapped.lx, mapped.ly, mapped.rx, mapped.ry, mapped.l2, mapped.r2};
    prospero::apply_swaps(input.button_swaps, out);  // the title's button swaps, as on the holder's own input
    if (ps_pad_send(pad, &out) == 0)
        prospero::pad_test::board().record(h, out.buttons, out.lx, out.ly, out.rx, out.ry, out.l2, out.r2);
}

}  // namespace

bool pass_input(input_raw_t &input, int nr, const gamepad_state_t &state, bool real) {
    if (real) apply_pass(input, input.pass.state(nr, state.buttonFlags, std::chrono::steady_clock::now()));
    if (input.pass.drives(nr)) {
        drive(input, nr, state, real);
        return true;
    }
    // The holder's input while the guest drives goes to its chords only (the take back); no slot of a guest's device whose
    // request waits or whose turn runs tries to join with a controller of its own meanwhile.
    if (input.pass.stays_out(nr, input.owner[nr])) return true;
    // The holder took its controller back: what it held then stays out of the game until it lets go.
    if (input.pass_gate[nr]) {
        const bool holds =
            prospero::handover_holds(state.buttonFlags, state.lt, state.rt, state.lsX, state.lsY, state.rsX, state.rsY);
        if (!prospero::neutral_gate(input.pass_gate[nr], holds, real)) return true;
    }
    return false;
}

bool pass_route(input_raw_t &input, int nr, ps_pad *&pad) {
    pad = nullptr;
    if (input.pass.stays_out(nr, input.owner[nr])) return true;
    // The one who got the controller at a handover: its touch and motion wait with its buttons until it lets go.
    if (input.pass_gate[nr]) return true;
    if (!input.pass.drives(nr)) return false;
    if (input.game_in_front && !input.pass_waits) pad = input.pads[input.pass.holder()];
    return true;
}

void pass_tick(input_raw_t &input) {
    const auto now = std::chrono::steady_clock::now();
    apply_pass(input, input.pass.tick(now));
    // A guest device's own Up+Triangle (the driving guest's in a game, or any slot of it while its request waits) asks
    // nothing: PassControl::ask would drop it, so the console isn't asked about it either.
    for (const int nr : input.pass.asking(now)) {
        if (input.pass.guest_device_is(input.owner[nr])) continue;
        // A slot that only watches as a controller at the console has a profile its device may play as takes that profile
        // over with the same hold, where take_over_at_console is on (input/take_over.hpp); its notice said so.
        if (take_over_hold(input, nr)) continue;
        uint32_t front = 0;
        const auto step = input.pass.ask(pass_ask(input, nr, now, front), now);
        if (step.notice == prospero::PassNotice::asked) input.pass_as = front;
        apply_pass(input, step);
    }
    if (input.pass.current() == prospero::PassState::idle) {
        input.pass_left_looks = input.pass_nobody_looks = 0;
        return;
    }
    const int h = input.pass.holder();
    // The game left the front during a turn: the holder's controller lets go at once of what the guest held. Once a game
    // is back, the guest's touch and motion go through again, as its buttons do with its next state.
    if (input.pass.current() == prospero::PassState::guest && input.pads[h]) {
        if (!input.game_in_front) {
            wait_for_game(input, input.pass.guest());
        } else if (std::exchange(input.pass_waits, false)) {
            BOOST_LOG(info) << "PS5 virtual pad "sv << input.pass.guest()
                            << ": a game is in front, its input for another player's controller goes through again"sv;
        }
    }
    // Once a second while a request waits or a turn runs: the holder's controller is still there, its device still
    // streams, and it still plays as the profile in front (prospero::holder_check). Its going is told where it goes
    // (pass_pad_gone); this is the net under that, and under a controller kept on the console after its stream ended. That
    // one counts at the second look in a row: the list is up to a second old, and a reconnect (rebind_gamepad, which says
    // so) can fall between its stream's end and its next one.
    if (now - input.pass_checked < 1s) return;
    input.pass_checked = now;
    uint32_t front = 0;
    const bool pad = input.pads[h] != nullptr;
    if (pad && ps_profile_foreground(&front) != 0) front = 0;
    bool nobody = false;
    const uint32_t as = pad ? plays_as(input, h, &nobody) : 0;
    const auto check = prospero::holder_check(pad, streams(input, h), front, as, nobody);
    input.pass_left_looks = check == prospero::HolderCheck::left ? input.pass_left_looks + 1 : 0;
    input.pass_nobody_looks = check == prospero::HolderCheck::nobody ? input.pass_nobody_looks + 1 : 0;
    switch (check) {
    case prospero::HolderCheck::holds: break;
    case prospero::HolderCheck::pad_gone:
        pass_pad_gone(input, h);
        input.pass_gate[h] = false;  // it went
        break;
    case prospero::HolderCheck::nobody:
        if (input.pass_nobody_looks < 2) break;
        input.pass_nobody_looks = 0;
        BOOST_LOG(info) << "PS5 pass: the console gives the holder's controller to nobody"sv;
        apply_pass(input, input.pass.pad_gone(h));  // its controller stays: the holder drives it again from neutral
        break;
    case prospero::HolderCheck::left:
        if (input.pass_left_looks < 2) break;
        input.pass_left_looks = 0;
        BOOST_LOG(info) << "PS5 pass: the holder's stream ended, its controller is still on the console"sv;
        apply_pass(input, input.pass.pad_gone(h));  // the guest lets go of it, and it rests from neutral
        break;
    case prospero::HolderCheck::other_front:
        BOOST_LOG(info) << "PS5 pass: another profile is in front than the holder's"sv;
        apply_pass(input, input.pass.pad_gone(h));  // its controller stays: the holder drives it again from neutral
        break;
    }
}

void pass_pad_gone(input_raw_t &input, int nr) {
    // Its gate stays: the console may refuse to remove the pad (release_pads), and what its client holds must not reach
    // the game then. Where the pad goes, its slot forgets the gate (forget_pad_state, switch_seat).
    apply_pass(input, input.pass.pad_gone(nr));
}

void pass_slot_gone(input_raw_t &input, int nr, bool reconnect) {
    apply_pass(input, input.pass.slot_gone(nr, reconnect));
    // Not pass_barred: a slot released from the web page asks again only once it joined (a reconnect isn't a join), and a
    // freed slot's next client starts without it (alloc_gamepad). Nor the gate apply_pass armed: a reconnect that keeps
    // the pad (rebind_gamepad) must still see the holder let go first; where the pad goes, forget_pad_state clears it,
    // and a slot's next client starts without it (alloc_gamepad).
}

std::string pass_hint_for(input_raw_t &input, const std::string &cert, int nr) {
    if (cert.empty() || !input.game_in_front || input.pass.current() != prospero::PassState::idle) return {};
    if (!may_ask_from(input, cert, nr) || !input.pass.may_ask_again(cert, std::chrono::steady_clock::now())) return {};
    uint32_t front = 0;
    const int h = holder_slot(input, front);
    if (h < 0 || input.owner[h] == cert) return {};
    return prospero::pass_hint(holder_name(input, h, input.owner[h]));
}

prospero::PassAnswer pass_command(prospero::PassAction action, const std::string &guest_cert) {
    auto result =
        action == prospero::PassAction::take_back ? prospero::PassAnswer::not_passed : prospero::PassAnswer::nothing_waits;
    std::lock_guard live(live_input_mutex);
    if (!live_input) return result;
    std::lock_guard lock(live_input->mutex);
    const auto step = live_input->pass.answer(action, guest_cert, result, std::chrono::steady_clock::now());
    if (result == prospero::PassAnswer::done) BOOST_LOG(info) << "PS5 pass: answered from the web page"sv;
    apply_pass(*live_input, step);
    return result;
}

}  // namespace platf
