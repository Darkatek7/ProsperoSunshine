// SPDX-License-Identifier: GPL-3.0-only
// Who plays as which console profile on the PS5: the paired device each session's pads belong to, the profiles a
// device's pads are seated in (signed in and out by the host, kept in front, seated back), the profile a game starts
// for, the welcome screen over it, profile switches and a device whose profiles changed.
#include "sunshine/input_ps5_internal.hpp"
#include "control/data_location_host.hpp"
#include "control/device_profiles.hpp"
#include "input/gamepad_map.hpp"
#include "input/profile_rules.hpp"
#include "platform/ps5/diag.h"
#include "platform/ps5/pad.h"
#include "platform/ps5/profile_seat.h"
#include "platform/ps5/title_launch.h"
#include "sunshine/platform_ps5.hpp"
#include "src/logging.h"
#include "src/nvhttp.h"
#include "src/platform/common.h"
#include "src/rtsp.h"
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <thread>
#include <utility>
#include <vector>

using namespace std::literals;

namespace platf {

// Signing in and out borrows SceShellCore's credentials for one call (profile_seat.c). If this process's own couldn't be
// put back afterwards, the log says so, once per new failure.
void note_credential_restore() {
    static std::atomic<int> told{0};
    const int failures = ps_profile_credential_restore_failures();
    if (failures > told.exchange(failures))
        BOOST_LOG(error) << "PS5 input: this process's own credentials couldn't be put back after signing a profile in or out"sv;
}

namespace {
// Which paired device each session's feedback queue belongs to, and the profile its stream was started for (the "PS5
// Screen" card picked in Moonlight, 0 without one): stream::session::start() tells (patches 0016 and 0053), and
// alloc_gamepad, which only gets the queue, asks. The weak pointer lets an ended session's entry go.
struct gamepad_owner_t {
    std::weak_ptr<void> queue;
    const void *key;
    std::string owner;
    uint32_t picked;
    std::weak_ptr<prospero::haptic_pcm::Waveforms> waveforms;  // the session's, if it asked for the waveform (set_gamepad_haptics)
};
std::mutex gamepad_owners_mutex;
std::vector<gamepad_owner_t> gamepad_owners;
}  // namespace

std::string gamepad_owner(const feedback_queue_t &queue) {
    std::lock_guard lock(gamepad_owners_mutex);
    for (const auto &entry : gamepad_owners)
        if (entry.key == queue.get() && !entry.queue.expired()) return entry.owner;
    return {};
}

uint32_t gamepad_picked(const feedback_queue_t &queue) {
    std::lock_guard lock(gamepad_owners_mutex);
    for (const auto &entry : gamepad_owners)
        if (entry.key == queue.get() && !entry.queue.expired()) return entry.picked;
    return 0;
}

std::shared_ptr<prospero::haptic_pcm::Waveforms> gamepad_waveforms(const feedback_queue_t &queue) {
    std::lock_guard lock(gamepad_owners_mutex);
    for (const auto &entry : gamepad_owners)
        if (entry.key == queue.get() && !entry.queue.expired()) return entry.waveforms.lock();
    return nullptr;
}

static void greet_spectator(const std::string &cert, uint32_t picked);

// A new stream of the device: what its last one heard about the profile picked then (add_pad, card_in_use) no longer
// counts, also for a slot that stream left waiting.
static void forget_card_in_use(const std::string &cert) {
    std::lock_guard live(live_input_mutex);
    if (!live_input) return;
    std::lock_guard lock(live_input->mutex);
    for (int nr = 0; nr < MAX_GAMEPADS; ++nr)
        if (live_input->owner[nr] == cert) live_input->card_in_use[nr] = false;
}

void set_gamepad_owner(const feedback_queue_t &queue, std::string_view owner, uint32_t picked) {
    if (!queue) return;
    {
        std::lock_guard lock(gamepad_owners_mutex);
        std::erase_if(gamepad_owners, [&](const gamepad_owner_t &entry) { return entry.queue.expired() || entry.key == queue.get(); });
        gamepad_owners.push_back({queue, queue.get(), std::string(owner), picked});
    }
    forget_card_in_use(std::string(owner));
    greet_spectator(std::string(owner), picked);
}

// Right after set_gamepad_owner (Sunshine patch 0054), before the session's gamepads arrive or a retained one is rebound.
void set_gamepad_haptics(const feedback_queue_t &queue, std::shared_ptr<prospero::haptic_pcm::Waveforms> waveforms) {
    if (!queue) return;
    std::lock_guard lock(gamepad_owners_mutex);
    for (auto &entry : gamepad_owners)
        if (entry.key == queue.get()) entry.waveforms = waveforms;
}

paired_device_t paired_device(const std::string &cert) {
    if (cert.empty()) return {};
    for (const auto &client : nvhttp::get_all_clients()) {
        const std::string uuid = client.value("uuid", "");
        if (!uuid.empty() && nvhttp::get_cert_by_uuid(uuid) == cert) return {uuid, client.value("name", "")};
    }
    return {};
}

std::string profile_name(uint32_t user) {
    char name[64];
    ps_profile_name(user, name, sizeof name);
    return name[0] ? std::string(name) : "A player"s;
}

std::optional<prospero::ProfileSet> profiles_of(const std::string &uuid) {
    if (uuid.empty()) return std::nullopt;
    return prospero::DeviceProfiles(prospero::data_location::folder() / "device_profiles.txt").get(uuid);
}

namespace {
prospero::DeviceSeats seats() { return prospero::DeviceSeats(prospero::data_location::folder() / "device_seats.txt"); }

// Whether another of the host's pads sits in this profile, of any device: binding a second pad to it would take it away
// from that one.
bool seat_taken(const input_raw_t &input, int nr, uint32_t user) {
    for (int m = 0; m < MAX_GAMEPADS; ++m)
        if (m != nr && input.pads[m] && input.seat[m] == user) return true;
    return false;
}

// Whether one of the host's pads without a seat of the host's (pad nr aside) plays as the profile, by the console's bus:
// the console gave it the profile, at its question or because it was the only one signed in without a controller.
// unknown when the bus doesn't say who one of them plays as. kbm_of: the device whose own keyboard and mouse ask, whose
// own such pads don't count (prospero::unseated_pad_holds); empty for a pad, and for signing out. Caller holds input.mutex.
prospero::Answer unseated_pad_plays_as(const input_raw_t &input, uint32_t user, int nr = -1, const std::string &kbm_of = {}) {
    auto answer = prospero::Answer::no;
    for (int m = 0; m < MAX_GAMEPADS; ++m) {
        if (m == nr || !input.pads[m] || input.seat[m]) continue;
        if (!kbm_of.empty() && !prospero::unseated_pad_holds(input.owner[m] == kbm_of, true)) continue;
        uint32_t owner = 0;
        if (ps_profile_owner(ps_pad_device_id(input.pads[m]), &owner) != 0)
            answer = prospero::Answer::unknown;
        else if (owner == user)
            return prospero::Answer::yes;
    }
    return answer;
}

// How long the host counts a pad, keyboard or mouse it removed as its own in the console's controller table: the table
// may list it for a moment after (not measured), and the cards' read of it may be a second old (cached_controller_table).
constexpr uint32_t removed_pads_ms = 2000;

// How long a device the host removed counts as its own for give_way's read: a handle the host once had is never a console
// player's controller, and a pad the bus still lists a while after its removal mustn't make a new one of the host's in
// that profile give way (the removal history keeps the latest 16 anyway). The same for a take-over (input/take_over.hpp):
// a controller to be turned off is never one the host had.
constexpr uint32_t give_way_removed_ms = 60000;

}  // namespace

// controller_table= in sunshine.log and host_diag.log: at the start (input()), and again whenever its state changed since
// (libSceMbus came up after a down start; a copy of the call's code that failed was tried again, ready or off for good).
void tell_controller_table(bool start) {
    const int state = ps_controller_table_ready();
    const int told = controller_table_told.exchange(state);
    if (!start && told == state) return;
    char why[64] = {};
    ps_controller_table_why(why, sizeof why);
    const std::string_view name = state > 0                               ? "ready"sv
                                  : state == 0                            ? "unsupported"sv
                                  : state == PS_CONTROLLER_TABLE_RETRYING ? "retrying"sv
                                                                          : "down"sv;
    const std::string reason = why[0] ? " ("s + why + ')' : std::string();
    BOOST_LOG(info)
        << "PS5 input: controller_table="sv << name << reason << (start ? ": "sv : ", since the start: "sv)
        << (state > 0    ? "a profile counts as in use while a controller at the console is on it"sv
            : state == 0 ? "it is off for this run; a profile signed in by someone else counts as in use"sv
            : state == PS_CONTROLLER_TABLE_RETRYING
                ? "its call couldn't be checked yet, it is tried again; until then a profile signed in by someone else counts as in use"sv
                : "libSceMbus isn't up yet; until it is, a profile signed in by someone else counts as in use"sv);
    ps_diag_log("ProsperoSunshine: host controller_table=%.*s%s\n", static_cast<int>(name.size()), name.data(), reason.c_str());
}

namespace {

// The console's controller table, read once (profile_seat.h, prospero::controller_table): the controllers, then every
// device; us: how long both took. tell: the log's line on how full the read of every device is may come (at most once a
// minute); not for give_way's read once a second, which would bring it every minute of every stream.
prospero::ControllerTable read_controller_table(long long &us, bool tell = true) {
    ps_bus_controller found[PS_CONTROLLER_TABLE_SIZE];
    ps_bus_device all[PS_CONTROLLER_TABLE_SIZE];
    int count = 0, all_count = 0;
    {
        std::lock_guard seating(seat_mutex);  // not between a device's add and its bind
        const auto start = std::chrono::steady_clock::now();
        count = ps_controller_table(found, PS_CONTROLLER_TABLE_SIZE, all, PS_CONTROLLER_TABLE_SIZE, &all_count);
        us = std::chrono::duration_cast<std::chrono::microseconds>(std::chrono::steady_clock::now() - start).count();
    }
    tell_controller_table(false);
    std::vector<prospero::TableEntry> entries, devices;
    for (int i = 0; i < std::clamp(count, 0, PS_CONTROLLER_TABLE_SIZE); ++i)
        entries.push_back({found[i].device, found[i].type, found[i].owner, found[i].owner_now, found[i].owner_rc});
    for (int i = 0; i < std::clamp(all_count, 0, PS_CONTROLLER_TABLE_SIZE); ++i)
        devices.push_back({all[i].device, all[i].type, all[i].owner, all[i].owner, 0});
    auto table = prospero::controller_table(count, entries, all_count, devices);
    // How close the read of every device comes to the 16 it holds (full makes every profile unknown): at most once a
    // minute.
    static std::atomic<std::chrono::steady_clock::rep> records_told{0};
    const auto now = std::chrono::steady_clock::now().time_since_epoch();
    auto last = records_told.load();
    if (tell && all_count >= 0 && (last == 0 || now - std::chrono::steady_clock::duration(last) >= 60s) &&
        records_told.compare_exchange_strong(last, now.count()))
        BOOST_LOG(info) << "PS5 input: the console's device table had "sv << all_count << " records of "sv
                        << PS_CONTROLLER_TABLE_SIZE << ", "sv << std::max(count, 0) << " of them controllers, "sv
                        << table.others.size() << " others on a profile"sv;
    return table;
}

// The host's pads, keyboards and mice on the bus, of every device (prospero::own_bus_ids), without those it removed
// lately (removed_devices). Caller holds input.mutex.
prospero::OwnDevices own_devices(const input_raw_t &input) {
    prospero::OwnDevices own;
    for (int m = 0; m < MAX_GAMEPADS; ++m)
        if (input.pads[m]) own.pads.push_back(ps_pad_device_id(input.pads[m]));
    const auto add = [&](const kbm_t &kbm) {
        if (kbm.keyboard) own.keyboards.push_back(ps_keyboard_device_id(kbm.keyboard));
        if (kbm.mouse) own.mice.push_back(ps_mouse_device_id(kbm.mouse));
        own.buses.push_back(kbm.keyboard_bus);
        own.buses.push_back(kbm.mouse_bus);
    };
    add(input.shared);
    for (const auto &kbm : input.own) add(*kbm);
    return own;
}

// The handles of the pads, keyboards and mice the host removed within removed_pads_ms, and of those whose removal
// failed (pad.h). No lock.
std::vector<uint32_t> removed_devices(uint32_t within_ms = removed_pads_ms) {
    uint32_t removed[32];
    const int count = ps_removed_devices(removed, 32, within_ms);
    return {removed, removed + std::clamp(count, 0, 32)};
}

// The console's controller table for one decision about a pad or a device's keyboard and mouse, with the host's own
// devices to leave out: read under input.mutex, so none of those comes or goes meanwhile, and before a pad is added,
// never between its add and its bind (prospero::seat_in_time). A controller at the console that comes after the read
// isn't seen: the pad joins beside it, as with a card drawn as free before.
struct at_console_t {
    prospero::ControllerTable table;
    std::vector<uint64_t> own;
    long long us = 0;  // how long the read took
    prospero::Answer on(uint32_t user) const { return prospero::controller_at_console(table, user, own); }
};

// Caller holds input.mutex. tell: as read_controller_table's. removed_ms: how long a device the host removed counts as its
// own (removed_devices).
at_console_t at_console(const input_raw_t &input, bool tell = true, uint32_t removed_ms = removed_pads_ms) {
    at_console_t console;
    console.table = read_controller_table(console.us, tell);
    auto devices = own_devices(input);
    devices.removed = removed_devices(removed_ms);
    console.own = prospero::own_bus_ids(devices);
    return console;
}

// The table's part of a pad's log line: how long its read took, and, when it can't be gone by for the profile the line is
// about (user; 0 for none in particular), why: "table unknown (other device type 3 0x3000000012345 on it), 1.2 ms".
std::string table_note(const at_console_t &console, uint32_t user) {
    const std::string took = std::to_string(console.us / 1000) + '.' + std::to_string(console.us % 1000 / 100) + " ms";
    const auto why = prospero::table_unknown_why(console.table, user, console.own);
    if (why.empty()) return "table " + took;
    return "table unknown (" + why + "), " + took;
}

// What the host knows of a profile for pad nr of the device with this certificate (prospero::join_block decides). Asks
// the console whether it is signed in. A pad of the host's holds it when the host seated it there, and also when the
// console gave it the profile: a pad added without libSceMbus (prospero::unbound_ok) plays as the one profile signed in,
// and a seat for another pad would take it away from that pad without a word. While the bus doesn't say who such a pad
// plays as, the profile counts as free, as before. A controller at the console on it, by the console's controller table
// (console), makes it in use. for_kbm: the device's own keyboard and mouse ask (padless_kbm_seat).
prospero::ProfileUse profile_use(const input_raw_t &input, int nr, uint32_t user, const std::string &cert,
                                 const at_console_t &console, bool for_kbm = false) {
    const int signed_in = ps_profile_signed_in(user);
    return {seat_taken(input, nr, user) ||
                unseated_pad_plays_as(input, user, nr, for_kbm ? cert : std::string()) == prospero::Answer::yes,
            signed_in < 0 ? prospero::Answer::unknown
            : signed_in   ? prospero::Answer::yes
                          : prospero::Answer::no,
            input.host_profiles.knows(user), input.host_profiles.for_other_device(user, cert), console.on(user)};
}

// What a new pad of this device tries (prospero::join_plan). No device gets the console's question: whoever answers it
// can pick any profile, and picking one in use moves it off the controller using it (the login manager disconnects that
// one, seen on 10.20). A Quick Play guest ("guest" in its profiles) would need the host to add one without the question,
// which isn't done yet. host: the pad holds the host's role (pad_roles.hpp).
prospero::JoinPlan seat_plan(const input_raw_t &input, int nr, const std::string &uuid, bool host) {
    bool plays = false;
    for (int m = 0; m < MAX_GAMEPADS && !plays; ++m)
        plays = m != nr && input.pads[m] && input.seat[m] && input.owner[m] == input.owner[nr];
    return prospero::join_plan(profiles_of(uuid), input.picked[nr], plays, seats().get(uuid, input.client_index[nr]),
                               input.switched[nr], host);
}

// Whether the profile this pad's stream was started for was in use when a pad of that stream asked for it: the stream
// only watches from then on, also once the profile is free again, until its device leaves and picks one anew.
bool card_in_use(const input_raw_t &input, int nr) {
    for (int m = 0; m < MAX_GAMEPADS; ++m)
        if (input.card_in_use[m] && input.owner[m] == input.owner[nr] && input.picked[m] == input.picked[nr]) return true;
    return false;
}

// A pad added and seated in its profile.
struct seated_t {
    enum what_t { ok, open_failed, bind_failed, late } what = ok;
    int rc = 0;             // the system's error: the add's (open_failed) or the bind's (bind_failed)
    long long add_us = 0;   // how long the add took
    long long bind_us = 0;  // from the add's return to the bind's answer
    int waits = 0;          // how many times the bind waited a millisecond for the bus to know the pad (MBUS_NO_DEVICE)
    prospero::SeatVerdict verdict = prospero::SeatVerdict::failed;  // the bind's, once the pad was added
};

// Adds a pad and binds it to the profile at once, before the login manager looks at it. With a bind that failed or
// didn't answer within seat_in_time of the add's return (prospero::seat_verdict), the pad goes off again right away: left
// on the console it would get the console's question, or may have it already. The add itself may take a few milliseconds
// while another stream runs (2 to 4 ms seen on 10.20); the bus only announces the pad once it is added, so that time
// doesn't count.
seated_t open_seated(uint32_t user, ps_pad *&pad) {
    using std::chrono::duration_cast, std::chrono::microseconds, std::chrono::steady_clock;
    settle_bus();
    std::lock_guard seating(seat_mutex);  // no read of the controller table between the add and the bind
    const auto start = steady_clock::now();
    if (const int rc = ps_pad_open(user, &pad); rc) {
        pad = nullptr;
        return {seated_t::open_failed, rc, 0, 0, 0, prospero::SeatVerdict::failed};
    }
    const auto added = steady_clock::now();
    int waits = 0;
    const int rc = ps_profile_bind_counted(ps_pad_device_id(pad), user, &waits);
    const auto bound = steady_clock::now();
    const auto add_us = duration_cast<microseconds>(added - start).count();
    const auto bind_us = duration_cast<microseconds>(bound - added).count();
    const auto verdict = prospero::seat_verdict(rc, bound - added);
    if (verdict == prospero::SeatVerdict::ok) return {seated_t::ok, 0, add_us, bind_us, waits, verdict};
    ps_pad_close(pad);
    removed_device();
    pad = nullptr;
    return {verdict == prospero::SeatVerdict::failed ? seated_t::bind_failed : seated_t::late, rc, add_us, bind_us, waits, verdict};
}

// open_seated, and once more for a bind that came late (prospero::seat_again): the bus has settled by then (settle_bus).
// A pad late twice stays off the console, and its slot tries again at its next press.
seated_t seat_pad(int nr, uint32_t user, ps_pad *&pad) {
    seated_t seated = open_seated(user, pad);
    if (seated.what == seated_t::open_failed || !prospero::seat_again(seated.verdict)) return seated;
    BOOST_LOG(warning) << "PS5 virtual pad "sv << nr << ": its bind answered "sv << seated.bind_us
                       << " us after it was added, by when the console may ask who uses it; it was taken off again and is added anew"sv;
    seated = open_seated(user, pad);
    if (seated.what == seated_t::late)
        BOOST_LOG(warning) << "PS5 virtual pad "sv << nr << ": its bind answered late again ("sv << seated.bind_us
                           << " us); it stays off the console"sv;
    return seated;
}
}  // namespace

prospero::Answer controller_at_console_on(const input_raw_t &input, uint32_t user, std::string &note) {
    const auto console = at_console(input);
    note = table_note(console, user);
    return console.on(user);
}

// The profile "the console's user" is for this device now (prospero::console_user): one of the profiles signed in, less
// those the host holds for another device, or the console's first profile while none is. user 0, with why in choice,
// when that can't be told without asking. Caller holds input.mutex.
prospero::ConsoleUserPick console_user_for(const input_raw_t &input, const std::string &cert) {
    uint32_t listed[32];
    const int count = ps_profiles_signed_in(listed, 32);
    const std::vector<uint32_t> signed_in(listed, listed + std::clamp(count, 0, 32));
    return prospero::console_user(signed_in, count, input.host_profiles, cert, input.user);
}

// A device that may only watch hears so as its stream starts, not at its first press: it has no profile to play as (a
// list with none, or only the Quick Play guest, which isn't there yet).
static void greet_spectator(const std::string &cert, uint32_t picked) {
    const auto device = paired_device(cert);
    const auto set = profiles_of(device.uuid);
    if (!prospero::picks_profile(set)) {
        BOOST_LOG(info) << "PS5 input: a device that may only watch started streaming"sv;
        // It may still ask for the controller of whoever plays (input/pass_control.hpp): its presses bring no notice, so
        // it hears how here.
        std::string hint;
        {
            std::lock_guard live(live_input_mutex);
            if (live_input) {
                std::lock_guard lock(live_input->mutex);
                hint = pass_hint_for(*live_input, cert, -1);
            }
        }
        ps_notify(((device.name.empty() ? "This device"s : device.name) + " joined as a spectator (no profile to play as)" +
                   (hint.empty() ? ""s : ". " + hint))
                      .c_str());
        return;
    }
    // A device that plays as a profile and streams alone while nobody is in front (prospero::welcome_greeting): until its
    // controller is added, the console may show its welcome screen ("Press the PS button"), and a client without a PS
    // button (Moonlight's on-screen controls) only adds the controller at its first press. Any button starts it, and
    // close_welcome takes it from there. The profile is the one its first controller tries: the one picked in Moonlight,
    // or the first of its list. Not for a card whose profile is in use, which the first press says only watches, nor for
    // a stream that plays as the console's user, which has no welcome screen to cover the game (someone is signed in).
    uint32_t front = 0;
    const int front_rc = ps_profile_foreground(&front);
    const auto someone_in_front = front_rc != 0 ? prospero::Answer::unknown : front ? prospero::Answer::yes : prospero::Answer::no;
    if (!prospero::welcome_greeting(rtsp_stream::session_count_except_cert(cert) == 0, someone_in_front)) return;
    std::lock_guard live(live_input_mutex);
    if (!live_input) return;
    std::lock_guard lock(live_input->mutex);
    const auto plan = prospero::join_plan(set, picked, false, seats().get(device.uuid, 0), 0, false);
    const auto &order = plan.order;
    if (order.empty()) return;
    if (plan.kind == prospero::JoinPlan::Kind::card &&
        prospero::join_block(profile_use(*live_input, -1, order.front(), cert, at_console(*live_input)), true) !=
            prospero::JoinBlock::none)
        return;
    BOOST_LOG(info) << "PS5 input: a device with profiles of its own started streaming alone; it was welcomed"sv;
    ps_notify(("Welcome, " + profile_name(order.front()) + "! Press any button to start").c_str());
}

// A profile this host signed in is signed out again once none of its pads sits in it, so players who left don't keep the
// console's four sessions: sign_out_grace after its last pad left, so that a Moonlight client that reconnects finds it as
// it was (sign_out_due). Caller holds input.mutex.
void release_profile(input_raw_t &input, uint32_t user) {
    bool seated = false;
    for (int m = 0; m < MAX_GAMEPADS; ++m)
        if (input.pads[m] && input.seat[m] == user) seated = true;
    if (!prospero::starts_grace(input.host_profiles, user, seated)) return;
    const auto at = std::chrono::steady_clock::now() + prospero::sign_out_grace;
    auto &pending = input.sign_out_at;
    const auto it = std::find_if(pending.begin(), pending.end(), [&](const auto &p) { return p.user == user; });
    if (it != pending.end())
        *it = {user, at, false};
    else
        pending.push_back({user, at, false});
    BOOST_LOG(info) << "PS5 input: a profile the host signed in lost its last pad; it is signed out in "sv
                    << prospero::sign_out_grace.count() << " s unless a pad joins it again"sv;
}

// Whether the title the host started for this profile is still open: the system's running game, or else a process of
// that title, behind the console's screens. Not by the running game alone: one opened before the console's
// ProsperoSunshine app stays open behind it, and once that app is closed it stays open without being the running game
// (process_ps5.cpp, seen on 10.20). Not by /mnt/sandbox either: a title's folder there can keep its contents after the
// title closed (seen on 10.20 after Quit, 2026-11-10), and the profile would then stay signed in for good. Forgets the
// title once it is closed. Caller holds input.mutex.
static prospero::Answer title_open(const std::string &title) {
    char running[16];
    if (ps_title_running(running) > 0 && title == running) return prospero::Answer::yes;
    const int open = ps_title_open(title.c_str());
    return open < 0 ? prospero::Answer::unknown : open ? prospero::Answer::yes : prospero::Answer::no;
}

prospero::Answer launched_open(input_raw_t &input, uint32_t user, bool forget) {
    const auto it = std::find_if(input.launched.begin(), input.launched.end(), [&](const auto &l) { return l.first == user; });
    if (it == input.launched.end()) return prospero::Answer::no;
    const auto open = title_open(it->second);
    if (open == prospero::Answer::no && forget) input.launched.erase(it);
    return open;
}

// The kept profiles (prospero::HostProfiles) that are no longer signed in, someone signed them out on the console, are
// forgotten: signed in again later, by someone else, they are theirs. Once a second. Caller holds input.mutex.
static void forget_signed_out(input_raw_t &input, std::chrono::steady_clock::time_point now) {
    if (input.host_profiles.kept.empty() || now - input.kept_checked < 1s) return;
    input.kept_checked = now;
    const auto kept = input.host_profiles.kept;
    for (const uint32_t user : kept)
        if (ps_profile_signed_in(user) == 0) {
            input.host_profiles.forget(user);
            BOOST_LOG(info) << "PS5 input: a profile the host kept signed in was signed out on the console"sv;
        }
}

// The profiles whose time came (release_profile) are signed out, if prospero::sign_out says so: not one in front, nor one
// a controller the console asked about plays as, and nothing while the console doesn't say. One in front is kept: it
// stays signed in, held for no device: its device, or any other that may play as it, may join it again (GitHub issue
// 52). One that a pad joined again stays the host's.
// Caller holds input.mutex.
constexpr int sign_out_tries = 3;

void sign_out_due(input_raw_t &input) {
    const auto now = std::chrono::steady_clock::now();
    forget_signed_out(input, now);
    for (auto it = input.sign_out_at.begin(); it != input.sign_out_at.end();) {
        if (now < it->at) {
            ++it;
            continue;
        }
        const uint32_t user = it->user;
        prospero::SignOutFacts facts;
        facts.host_signed_in = input.host_profiles.signed_in_by_host(user);
        for (int m = 0; m < MAX_GAMEPADS && !facts.seated; ++m) facts.seated = input.pads[m] && input.seat[m] == user;
        if (facts.seated) {
            it = input.sign_out_at.erase(it);
            continue;
        }
        // A device's own keyboard or mouse still sits in it (padless_kbm_seat): asked again in a while, and signed out
        // once they went.
        if (facts.host_signed_in && kbm_sits_in(input, user)) {
            it->at = now + 10s;
            ++it;
            continue;
        }
        uint32_t front = 0;
        facts.in_front = ps_profile_foreground(&front) != 0 ? prospero::Answer::unknown
                         : front == user                 ? prospero::Answer::yes
                                                          : prospero::Answer::no;
        facts.owns_unseated_pad = unseated_pad_plays_as(input, user);
        facts.owns_open_game = launched_open(input, user);
        const int signed_in = ps_profile_signed_in(user);
        facts.signed_in = signed_in < 0 ? prospero::Answer::unknown : signed_in ? prospero::Answer::yes : prospero::Answer::no;
        switch (prospero::sign_out(facts)) {
            case prospero::SignOut::gone:
                BOOST_LOG(info) << "PS5 input: a profile the host signed in was signed out by the console"sv;
                input.host_profiles.forget(user);
                it = input.sign_out_at.erase(it);
                break;
            case prospero::SignOut::now: {
                const int rc = ps_profile_sign_out(user);
                note_credential_restore();
                // One that didn't go stays the host's and is tried again, a few times: forgotten, it would stay signed in
                // for good and count as signed in by someone else. Not for ever, as each try borrows credentials. A call
                // that failed while the console no longer has the profile signed in is one that went: nothing is tried
                // again, and the log doesn't call it a failure.
                const bool still_in = rc != 0 && ps_profile_signed_in(user) != 0;
                if (still_in && ++it->tries < sign_out_tries) {
                    BOOST_LOG(error) << "PS5 input: a profile the host signed in couldn't be signed out ("sv << rc << "); it is tried again"sv;
                    it->at = now + 10s;
                    ++it;
                    break;
                }
                if (still_in)
                    BOOST_LOG(error) << "PS5 input: a profile the host signed in couldn't be signed out ("sv << rc
                                     << "); the host leaves it as it is"sv;
                else if (rc != 0)
                    BOOST_LOG(info) << "PS5 input: a profile the host signed in is signed out, its last pad left (the call for it failed: "sv
                                    << rc << ')';
                else
                    BOOST_LOG(info) << "PS5 input: a profile the host signed in was signed out, its last pad left ("sv << rc << ')';
                input.host_profiles.forget(user);
                it = input.sign_out_at.erase(it);
                break;
            }
            case prospero::SignOut::kept:
                BOOST_LOG(info) << "PS5 input: a profile the host signed in stays signed in, it is in front on the console; "
                                   "any device that may play as it may join it again"sv;
                input.host_profiles.keep(user);
                it = input.sign_out_at.erase(it);
                break;
            case prospero::SignOut::never:
                it = input.sign_out_at.erase(it);
                break;
            case prospero::SignOut::later:
                if (!it->told && facts.owns_open_game == prospero::Answer::yes)
                    BOOST_LOG(info) << "PS5 input: a profile the host signed in waits to be signed out: the game started for it is still open"sv;
                else if (!it->told)
                    BOOST_LOG(info) << "PS5 input: a profile the host signed in waits to be signed out: a controller may play as it, "
                                       "or the console didn't say"sv;
                it->told = true;
                it->at = now + 10s;
                ++it;
                break;
        }
    }
}

// A device's own keyboard and mouse that sit where none of its controllers does (padless_kbm_seat) go once the device no
// longer streams, also while another device does: nothing else takes them away then (its last controller leaving does,
// close_kbm_without_pad, and the last stream ending), a key held when it left would stay down, and the profile they sit
// in would never be signed out (sign_out_due). streaming: the certificates of the running streams, asked of Sunshine
// before input.mutex was taken. Caller holds input.mutex.
void close_kbm_of_ended_streams(input_raw_t &input, const std::vector<std::string> &streaming) {
    std::vector<std::string> gone;
    for (const auto &kbm : input.own)
        if (std::find(streaming.begin(), streaming.end(), kbm->owner) == streaming.end()) gone.push_back(kbm->owner);
    for (const auto &cert : gone) close_kbm_without_pad(input, cert);
}

bool kbm_sits_in(const input_raw_t &input, uint32_t user) {
    return std::any_of(input.own.begin(), input.own.end(),
                       [&](const auto &kbm) { return kbm->user == user && (kbm->keyboard || kbm->mouse); });
}

// A device's own keyboard and mouse while none of its controllers sits in a profile (keyboard_mouse_pad = 0 and a
// client without a gamepad, or before its controller's first press): the profile its first controller would get
// (prospero::padless_kbm), under the same rules as that controller (add_pad): a card's profile in use gives none, the
// console's user is joined beside whoever may play as it in the room. Its device's own pad that the console seated
// doesn't keep them out (prospero::unseated_pad_holds). sign_in: it isn't signed in, which kbm_sign_in does right before
// the first of them is added, not here: a key that changes nothing, or a keyboard that can't be added, signs nothing in.
// While libSceMbus isn't up, the console's user's go to the shared ones while the console has one profile signed in
// (prospero::unbound_ok), as before cards. Caller holds input.mutex.
uint32_t padless_kbm_seat(input_raw_t &input, const std::string &cert, uint32_t picked, bool &shared, bool &sign_in) {
    shared = sign_in = false;
    const auto kind = prospero::padless_kbm(profiles_of(paired_device(cert).uuid), picked);
    if (kind == prospero::PadlessKbm::none) return 0;
    if (ps_profile_bind_ready() != 0) {
        uint32_t signed_in[32];
        shared = kind == prospero::PadlessKbm::console_user && prospero::unbound_ok(ps_profiles_signed_in(signed_in, 32));
        return 0;
    }
    const bool card = kind == prospero::PadlessKbm::card;
    const uint32_t user = card ? picked : console_user_for(input, cert).user;
    if (!user) return 0;
    for (int m = 0; card && m < MAX_GAMEPADS; ++m)
        if (input.card_in_use[m] && input.owner[m] == cert && input.picked[m] == picked) return 0;
    // A controller at the console on it keeps them out as it keeps out a controller (at_console), looked at again at
    // their next use a second later (kbm_for_input). Once one of them sits in it, they stay while the stream goes on
    // (prospero::padless_kbm_joins), also once a controller at the console came, which a controller of theirs would leave
    // it to (give_way): the table isn't read for them then.
    const bool sits = std::any_of(input.own.begin(), input.own.end(), [&](const auto &kbm) {
        return kbm->owner == cert && kbm->user == user && (kbm->keyboard || kbm->mouse);
    });
    const auto use = profile_use(input, -1, user, cert, sits ? at_console_t{} : at_console(input), true);
    if (!prospero::padless_kbm_joins(kind, prospero::join_block(use, card), sits)) return 0;
    sign_in = use.signed_in == prospero::Answer::no;
    return user;
}

// Signs in the profile of a device's own keyboard and mouse (padless_kbm_seat's sign_in) right before the first of them
// is added, as for a controller, and starts its sign_out_grace at once: sign_out_due waits while they sit in it, so it
// goes once they went and no controller came. After a failed sign-in, none is tried for a while: each borrows
// SceShellCore's credentials. Signed in meanwhile by someone else, they wait for the next look (kbm_for_input), which may
// find it in use. Returns whether they may be added now. Caller holds input.mutex.
bool kbm_sign_in(input_raw_t &input, kbm_t &kbm) {
    static std::chrono::steady_clock::time_point sign_in_failed{};
    if (!kbm.sign_in) return true;
    const int signed_in = ps_profile_signed_in(kbm.user);
    if (signed_in != 0) {
        if (signed_in < 0 || !input.host_profiles.knows(kbm.user) || input.host_profiles.for_other_device(kbm.user, kbm.owner))
            return false;
        kbm.sign_in = false;  // the host signed it in meanwhile, for a controller of the device
        return true;
    }
    const auto now = std::chrono::steady_clock::now();
    if (now - sign_in_failed < 10s) return false;
    const int rc = ps_profile_sign_in(kbm.user);
    note_credential_restore();
    if (rc) {
        sign_in_failed = now;
        BOOST_LOG(error) << "PS5 input: signing in the profile for a device's own keyboard and mouse failed: "sv << rc;
        return false;
    }
    kbm.sign_in = false;
    input.host_profiles.add(kbm.user, kbm.owner);
    std::erase_if(input.sign_out_at, [&](const auto &p) { return p.user == kbm.user; });
    input.sign_out_at.push_back({kbm.user, now + prospero::sign_out_grace, false});
    BOOST_LOG(info)
        << "PS5 input: a profile was signed in for a device's own keyboard and mouse, none of its controllers plays yet"sv;
    return true;
}

// A seated device whose owner the console changed goes back to its profile at once. That is someone answering "Who's
// using this controller?" (or keyboard, or mouse) for it: a bind that comes a millisecond after the login manager decided
// to ask leaves the question up (seen once on 10.20, 2026-11-07), and whoever answers could pick any profile. A device
// seated back more than a few times is left alone, in case the bus reports its owner some other way. Returns whether it
// was seated back. Caller holds input.mutex.
// What the console's bus says of a seated device: nothing (it didn't answer), or that it gives it to nobody, to another
// profile, or to its own.
enum class bus_owner_t { unknown, none, other, own };

static bool keep_owner(input_raw_t &input, uint64_t device, uint32_t seat, bus_owner_t *seen = nullptr) {
    uint32_t owner = 0;
    if (seen) *seen = bus_owner_t::unknown;
    if (!device || !seat || ps_profile_owner(device, &owner) != 0) return false;
    if (seen) *seen = !owner ? bus_owner_t::none : owner == seat ? bus_owner_t::own : bus_owner_t::other;
    // The bus gives it to nobody: nothing is seated back, as that is also what a controller at the console taking the
    // profile over, or the profile being signed out there, may look like; the caller notes it.
    if (!owner || owner == seat) return false;
    auto it = std::find_if(input.owner_fixes.begin(), input.owner_fixes.end(), [&](const auto &f) { return f.first == device; });
    if (it == input.owner_fixes.end()) it = input.owner_fixes.insert(input.owner_fixes.end(), {device, 0});
    if (it->second >= 5) return false;
    if (++it->second == 5) BOOST_LOG(warning) << "PS5 input: a seated device keeps another owner on the bus; it is left alone"sv;
    const int rc = ps_profile_bind(device, seat);
    BOOST_LOG(warning) << "PS5 input: the console gave a seated device to another profile; it was seated back ("sv << rc << ')';
    return rc == 0;
}

// A seated pad that the bus gives to nobody for unseated_after is said so in the log, once, and again when it plays as its
// profile again. Nothing else is done about it: whether someone signed the profile out there or the bus only doesn't say
// isn't known from here, and the web page's Players view shows such a pad. A DualSense that took the profile at the
// console's question left the pad in it on the bus (13.00, STATUS.md): give_way sees that one in the controller table.
// Caller holds input.mutex.
constexpr auto unseated_after = 2s;

static void note_unseated(input_raw_t &input, int nr, bus_owner_t seen, bool seated_back) {
    // While the bus doesn't answer, nothing is known: what was said stays said.
    if (seen == bus_owner_t::unknown) return;
    if (seen != bus_owner_t::none) {
        // Back only when the bus gives it to its profile, or the host just seated it back. With another profile that it
        // couldn't be seated back from, keep_owner has said so; the count starts anew either way.
        if (input.unseated_told[nr] && (seen == bus_owner_t::own || seated_back))
            BOOST_LOG(info) << "PS5 virtual pad "sv << nr << " plays as its profile again"sv;
        input.unseated_since[nr] = {};
        input.unseated_told[nr] = false;
        return;
    }
    const auto now = std::chrono::steady_clock::now();
    if (input.unseated_since[nr].time_since_epoch().count() == 0) input.unseated_since[nr] = now;
    if (input.unseated_told[nr] || now - input.unseated_since[nr] < unseated_after) return;
    input.unseated_told[nr] = true;
    // Whether the profile is still signed in, and whether anyone is in front, tells a sign-out at the console from a bus that
    // only stopped saying (issue 75: once on 4.03, right after the console took the capture back). Yes or no only, no ids.
    const auto answer = [](int rc) { return rc < 0 ? "unknown"sv : rc ? "yes"sv : "no"sv; };
    uint32_t front = 0;
    const int front_rc = ps_profile_foreground(&front);
    BOOST_LOG(warning) << "PS5 virtual pad "sv << nr
                       << ": the console no longer gives it to the profile the host seated it in, or to any other; its input reaches "
                          "no one (another controller may have taken the profile, or it was signed out on the console). Profile "
                          "signed in: "sv
                       << answer(ps_profile_signed_in(input.seat[nr])) << ", someone in front: "sv
                       << answer(front_rc < 0 ? front_rc : front != 0);
}

void keep_owners(input_raw_t &input) {
    for (int nr = 0; nr < MAX_GAMEPADS; ++nr) {
        if (!input.pads[nr] || !input.seat[nr]) continue;
        auto seen = bus_owner_t::unknown;
        const bool seated_back = keep_owner(input, ps_pad_device_id(input.pads[nr]), input.seat[nr], &seen);
        note_unseated(input, nr, seen, seated_back);
        if (!seated_back) continue;
        const auto device = paired_device(input.owner[nr]);
        ps_notify(((device.name.empty() ? "This device"s : device.name) + "'s controller only plays as " +
                   profile_name(input.seat[nr]) + ": it went back to it")
                      .c_str());
    }
    for (const auto &kbm : input.own) {
        keep_owner(input, kbm->keyboard_bus, kbm->user);
        keep_owner(input, kbm->mouse_bus, kbm->user);
    }
    // Bus ids aren't reused soon: forget those of devices gone.
    if (input.owner_fixes.size() > 64) input.owner_fixes.erase(input.owner_fixes.begin(), input.owner_fixes.begin() + 32);
}

// Before a game starts for the paired device with this certificate (process_ps5.cpp): while nobody is in front, the game
// would have no clear owner, or the system refuses to start one (prospero::launch_sign_in). A device with its own profiles
// then gets the first of them its first controller may join (open_pad), signed in now if it isn't, not when that
// controller arrives. The profile is the
// host's like one open_pad signed in: signed out sign_out_grace from now unless a pad sits in it by then, so a start that
// leads to no stream doesn't keep it. Returns the profile it signed in for the game, 0 for none. No profile ids in the log.
uint32_t sign_in_for_launch(const std::string &cert, const std::string &title) {
    const auto device = paired_device(cert);
    const auto set = profiles_of(device.uuid);
    uint32_t front = 0;
    const int front_rc = ps_profile_foreground(&front);
    const auto someone_in_front = front_rc != 0 ? prospero::Answer::unknown : front ? prospero::Answer::yes : prospero::Answer::no;
    switch (prospero::launch_sign_in(set, someone_in_front)) {
        case prospero::LaunchSignIn::no: return 0;
        case prospero::LaunchSignIn::unknown:
            BOOST_LOG(warning) << "PS5 input: the console didn't say who is in front ("sv << front_rc << "); the game starts as before"sv;
            return 0;
        case prospero::LaunchSignIn::yes: break;
    }
    std::lock_guard live(live_input_mutex);
    if (!live_input) return 0;
    auto &input = *live_input;
    std::lock_guard lock(input.mutex);
    const auto console = at_console(input);
    for (const uint32_t candidate : prospero::join_order(*set, seats().get(device.uuid, 0))) {
        const auto use = profile_use(input, -1, candidate, cert, console);
        switch (prospero::launch_profile(use)) {
        case prospero::LaunchProfile::skip: continue;
        case prospero::LaunchProfile::sign_in: {
            const int rc = ps_profile_sign_in(candidate);
            note_credential_restore();
            if (rc) {
                BOOST_LOG(error) << "PS5 input: signing in a profile of the device starting a game failed: "sv << rc;
                continue;
            }
            input.host_profiles.add(candidate, cert);
            BOOST_LOG(info) << "PS5 input: nobody was in front, so a profile of the device starting a game was signed in first"sv;
            break;
        }
        case prospero::LaunchProfile::join_as_is:
            // Signed in at the console, with no controller on it there (the console's controller table): the game
            // starts for it, and it stays the console's. The host never signs it out (prospero::HostProfiles knows only
            // those it signed in), so it has no grace either. Its entry in launched goes once a pad's welcome look in
            // it is done, or once the game was open and closed again (close_welcome).
            std::erase_if(input.launched, [&](const auto &l) { return l.first == candidate; });
            input.launched.emplace_back(candidate, title);
            std::erase_if(input.console_launches, [&](const auto &c) { return c.user == candidate; });
            input.console_launches.push_back({candidate, std::chrono::steady_clock::now(), false});
            BOOST_LOG(info) << "PS5 input: nobody was in front; a profile of the device starting a game, signed in at the console "
                               "without a controller on it, gets it ("sv
                            << table_note(console, candidate) << ')';
            return candidate;
        case prospero::LaunchProfile::adopt:
            // Signed in by the host, or kept: the game makes it the host's again at once, as one signed in for it, so
            // its grace below applies even if no controller of the device ever sits in it.
            input.host_profiles.add(candidate, cert);
            BOOST_LOG(info)
                << "PS5 input: nobody was in front; a profile of the device starting a game, signed in by the host, gets it"sv;
            break;
        }
        // No pad sits in it yet: its grace starts now, and the device's first pad takes it (sign_out_due).
        const auto at = std::chrono::steady_clock::now() + prospero::sign_out_grace;
        std::erase_if(input.launched, [&](const auto &l) { return l.first == candidate; });
        input.launched.emplace_back(candidate, title);
        std::erase_if(input.console_launches, [&](const auto &c) { return c.user == candidate; });
        std::erase_if(input.sign_out_at, [&](const auto &p) { return p.user == candidate; });
        input.sign_out_at.push_back({candidate, at, false});
        BOOST_LOG(info) << "PS5 input: the game starts for that profile; it is signed out in "sv << prospero::sign_out_grace.count()
                        << " s unless a pad of the device joins it"sv;
        return candidate;
    }
    BOOST_LOG(warning) << "PS5 input: nobody is in front and no profile of the device starting a game could be signed in"sv;
    return 0;
}

// A game the host started for a profile it signed in (sign_in_for_launch) may run behind the console's welcome screen
// (prospero::welcome_step): one X on a pad of the device closes it, held for 200 ms. It is looked at each time a pad sits
// in such a profile, from its seating on: a client's controller may come long after the game started (Moonlight on iOS
// adds it at the first touch), or come back to a game left open. Looked at every 250 ms. Caller holds input.mutex.
void close_welcome(input_raw_t &input) {
    const auto now = std::chrono::steady_clock::now();
    if (input.welcome_pressed >= 0) {
        if (now < input.welcome_release) return;
        const int nr = input.welcome_pressed;
        if (input.pads[nr]) {
            input.motion[nr] = {};
            ps_pad_neutral(input.pads[nr]);
            prospero::pad_test::board().neutral(nr);
        }
        input.welcome_pressed = -1;
    }
    if (now < input.welcome_check) return;
    input.welcome_check = now + 250ms;
    // A game started for a profile someone signed in at the console (sign_in_for_launch) is looked at for the welcome
    // screen like any other, and then forgotten: sign_out_due, which forgets the others, never looks at such a profile.
    // Also when no pad of the device ever sits in it (the stream never comes, the pad only watches): once the game was
    // seen open and is closed again, or welcome_window after its start when it never was seen open (the start failed),
    // looked at once a second. Not closed before it was seen open: it isn't open yet right after the start, and a client's
    // controller may come long after.
    const bool look = now - input.launched_checked >= 1s;
    if (look) input.launched_checked = now;
    std::erase_if(input.launched, [&](const auto &l) {
        if (input.host_profiles.knows(l.first)) return false;
        if (std::any_of(input.welcome.begin(), input.welcome.end(), [&](const auto &w) { return w.seat == l.first && w.done; }))
            return true;
        if (!look) return false;
        const auto launch = std::find_if(input.console_launches.begin(), input.console_launches.end(),
                                         [&](const auto &c) { return c.user == l.first; });
        if (launch == input.console_launches.end()) return false;
        const auto open = title_open(l.second);
        if (open == prospero::Answer::yes) launch->seen_open = true;
        if (launch->seen_open) return open == prospero::Answer::no;
        return now - launch->at >= prospero::welcome_window;
    });
    std::erase_if(input.console_launches, [&](const auto &c) {
        return input.host_profiles.knows(c.user) ||
               std::none_of(input.launched.begin(), input.launched.end(), [&](const auto &l) { return l.first == c.user; });
    });
    for (int nr = 0; nr < MAX_GAMEPADS; ++nr) {
        auto &welcome = input.welcome[nr];
        if (!input.pads[nr] || !input.seat[nr]) {
            welcome = {};
            continue;
        }
        if (welcome.seat != input.seat[nr]) welcome = {input.seat[nr], now, false};
        if (welcome.done) continue;
        // Only a profile the host started a game for; it waits while that game isn't open yet.
        if (std::none_of(input.launched.begin(), input.launched.end(), [&](const auto &l) { return l.first == welcome.seat; })) {
            welcome.done = true;
            continue;
        }
        if (launched_open(input, welcome.seat, false) != prospero::Answer::yes && now - welcome.since < prospero::welcome_window)
            continue;
        if (now - welcome.since >= prospero::welcome_window) {
            BOOST_LOG(info) << "PS5 virtual pad "sv << nr << ": the game started for its profile didn't come to the front; nothing was pressed"sv;
            welcome.done = true;
            continue;
        }
        char running[16];
        const int run = ps_title_running(running);
        const int focused = run > 0 ? ps_title_focused() : -1;
        uint32_t front = 0;
        const bool front_known = ps_profile_foreground(&front) == 0;
        using prospero::Answer;
        const prospero::WelcomeFacts facts{now - welcome.since >= prospero::welcome_settle,
                                           run > 0 ? Answer::yes : run == 0 ? Answer::no : Answer::unknown,
                                           focused < 0 ? Answer::unknown : focused ? Answer::yes : Answer::no,
                                           !front_known ? Answer::unknown : front ? Answer::yes : Answer::no};
        switch (prospero::welcome_step(facts)) {
            case prospero::WelcomeStep::wait: continue;
            case prospero::WelcomeStep::done: welcome.done = true; continue;
            case prospero::WelcomeStep::press: {
                const ps_pad_state down{PS_PAD_CROSS, 128, 128, 128, 128, 0, 0};
                if (ps_pad_send(input.pads[nr], &down) == 0)
                    prospero::pad_test::board().record(nr, down.buttons, down.lx, down.ly, down.rx, down.ry, down.l2, down.r2);
                input.welcome_pressed = nr;
                input.welcome_release = now + 200ms;
                welcome.done = true;
                BOOST_LOG(info) << "PS5 virtual pad "sv << nr
                                << ": the console's welcome screen covers the game started for its profile; it pressed X to close it"sv;
                return;
            }
        }
    }
}

static void turn_off_at_console(input_raw_t &input, int nr, uint32_t user, const std::vector<uint64_t> &targets,
                                const std::string &who);
static bool can_turn_off();

// Caller holds input.mutex. No device names or profile ids in the log: it goes into the report people post.
pad_open add_pad(input_raw_t &input, int nr, bool host, bool take_over) {
    auto *&pad = input.pads[nr];
    input.motion[nr] = {};
    input.seat[nr] = 0;
    input.menu_checked[nr] = {};  // its menus go by the profile it gets
    input.held_back[nr] = false;
    const std::string &cert = input.owner[nr];
    const auto device = paired_device(cert);
    const auto plan = seat_plan(input, nr, device.uuid, host);
    const std::string who = device.name.empty() ? "This device"s : device.name;
    // A pad that doesn't join watches: a press tries again at most once a second, and the console says why at most once
    // every switch_cooldown, not at every try. A device without any profile was told so when its stream started
    // (greet_spectator).
    // A press that is part of asking for the controller (Up+Triangle, input/pass_control.hpp) brings no notice, nor uses up
    // the wait: its player may be asking. A notice that the device only watches says how to ask while it could (may_ask);
    // a device that may only watch (told so as its stream started) hears only how to ask, while it could.
    const auto tell = [&](std::string_view reason, std::string text, bool may_ask = false) {
        if (prospero::pass::part_of_ask(input.last_state[nr].buttonFlags)) return;
        if (const auto now = std::chrono::steady_clock::now(); now - input.watch_told[nr] >= prospero::switch_cooldown) {
            input.watch_told[nr] = now;
            BOOST_LOG(info) << "PS5 virtual pad "sv << nr << " not added: "sv << reason;
            if (const std::string hint = may_ask ? pass_hint_for(input, cert, nr) : std::string(); !hint.empty())
                text = text.empty() ? hint : text + ". " + hint;
            if (!text.empty()) ps_notify(text.c_str());
        }
    };
    using Kind = prospero::JoinPlan::Kind;
    if (plan.kind == Kind::none) {
        tell("its device has no profile, it may only watch"sv, {}, true);
        return pad_open::watching;
    }
    if (plan.kind == Kind::watch) {
        // Where the console asked before cards. A device that can choose freely plays with one controller: the card's,
        // or the host's as the console's user. More need profiles of its own (a list), given on the web page.
        bool own_hosts = false;
        for (int m = 0; m < MAX_GAMEPADS && !own_hosts; ++m)
            own_hosts = m != nr && input.roles.is_host(m) && input.owner[m] == cert;
        if (input.picked[nr])
            tell("its device can choose freely, and its card plays with one controller"sv,
                 "Only one controller of " + who + " plays from a profile's PS5 Screen. For more, give " + who +
                     " profiles on the web page");
        else if (own_hosts)
            tell("its device can choose freely, and its first controller plays as the console's user"sv,
                 "Only one controller of " + who + " plays as the console's user. For more, give " + who +
                     " profiles on the web page");
        else
            tell("another device holds the host's controller"sv,
                 who +
                     " only watches: another device holds the host's controller. To play, pick a profile's PS5 Screen "
                     "in Moonlight, or give " +
                     who + " profiles on the web page",
                 true);
        return pad_open::watching;
    }
    // The console's user: the one profile signed in, or the console's first while none is. With more signed in the
    // console asked before cards; now the player picks one of them in Moonlight.
    uint32_t console_user = 0;
    if (plan.kind == Kind::console_user) {
        const auto pick = console_user_for(input, cert);
        const auto choice = pick.choice;
        console_user = pick.user;
        if (choice == prospero::ConsoleUser::several) {
            tell("more than one profile is signed in on the console, so which one is the console's user isn't clear"sv,
                 who + " only watches: more than one profile is signed in on the console. To play, pick a profile's "
                       "PS5 Screen in Moonlight",
                 true);
            return pad_open::watching;
        }
        // The profile signed in is another device's to come back to for now (its sign_out_grace): its card says so too.
        if (choice == prospero::ConsoleUser::held) {
            tell("the profile signed in on the console is held for another device"sv,
                 who + " only watches: the profile signed in on the console is another device's for now. To play, pick "
                       "a profile's PS5 Screen in Moonlight",
                 true);
            return pad_open::watching;
        }
        if (!console_user) {
            tell(choice == prospero::ConsoleUser::unknown ? "the console didn't say which profiles are signed in"sv
                                                          : "the console has no user for virtual pads"sv,
                 who + " only watches. To play, pick a profile's PS5 Screen in Moonlight", true);
            return pad_open::watching;
        }
    }
    // The profile picked in Moonlight is someone else's: a controller in the room may play as it, or another device's does.
    // The stream only watches and stays so (card_in_use), until its player leaves it and picks another.
    const auto in_use = [&](uint32_t picked) {
        input.card_in_use[nr] = true;
        bool stream_plays = false;
        for (int m = 0; m < MAX_GAMEPADS && !stream_plays; ++m) stream_plays = input.pads[m] && input.seat[m] == picked;
        const auto set = profiles_of(device.uuid);
        tell("the profile its stream was started for is in use"sv,
             prospero::card_in_use_text(who, profile_name(picked), controller_table_told.load() == 0 && !stream_plays,
                                        !set || set->free),
             true);
        return pad_open::watching;
    };
    if (card_in_use(input, nr)) return in_use(input.picked[nr]);
    // No pad is added while it couldn't be bound to its profile at once: the console would ask who uses it. That is so
    // right after the host restarts in the middle of a stream, until libSceMbus is up (ps_profile_bind_ready), and on a
    // console where it doesn't come up at all. The host's controller of a device that can choose freely or isn't set yet
    // is added then as before cards, for the console's user and unbound, while the console has exactly one profile signed
    // in (prospero::unbound_ok): the console gives it that one without a question, unless a controller in the room has it.
    if (ps_profile_bind_ready() != 0) {
        if (plan.kind == Kind::console_user) {
            uint32_t signed_in[32];
            if (prospero::unbound_ok(ps_profiles_signed_in(signed_in, 32))) {
                if (const int rc = ps_pad_open(input.user, &pad); rc) {
                    BOOST_LOG(error) << "PS5 virtual pad "sv << nr << " failed: "sv << rc;
                    pad = nullptr;
                    return pad_open::failed;
                }
                BOOST_LOG(warning)
                    << "PS5 virtual pad "sv << nr
                    << " attached as the host's controller, unbound: libSceMbus isn't up, and the console has one profile "
                       "signed in, which it gives the pad to"sv;
                return pad_open::opened;
            }
        }
        tell("the console's bus for seating it isn't up yet"sv, who + "'s controller can't join yet. Press a button to try again");
        return pad_open::watching;
    }
    // The console's controller table, once for this pad and before it is added: a profile with a controller at the console
    // on it is in use, and one signed in there without one is free (prospero::join_block). Its read is timed, and the pad's
    // log line says how long it took.
    // A take-over's read counts what the host removed within a minute as its own, as give_way's does: the controllers it
    // turns off are those this read lists on the profile.
    const at_console_t console = at_console(input, true, take_over ? give_way_removed_ms : removed_pads_ms);
    // Whether a hold of Up+Triangle would take this profile over (input/take_over.hpp): take_over_at_console is on, only
    // the controller at the console keeps the pad out, and the device isn't waiting after a refusal. The notice then says
    // so, and not how to ask for another player's controller, which the same hold would otherwise be.
    const auto may_take = [&](const prospero::ProfileUse &use) {
        return input.take_over_on && prospero::takes_over(true, plan.kind, use) &&
               input.take_over_gate.may_try(cert, std::chrono::steady_clock::now()) && can_turn_off();
    };
    // A controller at the console is on the profile the pad would play as: it watches, and a press tries again (at most
    // once a second, prospero::tries_open), so it joins once that controller is off. Not for the rest of the stream as
    // in_use: nobody else plays from this host as that profile, and the one at the console may be turned off.
    const auto at_console_watch = [&](uint32_t taken, bool can) {
        tell("a controller at the console is on its profile ("s + table_note(console, taken) + ')',
             prospero::at_console_watch_text(who, profile_name(taken), can), !can);
        return pad_open::watching;
    };
    // The first of these profiles the pad may join (prospero::join_block), signed in if it isn't. Signing one in fails when
    // the console already has its four sessions (0x80960101 on 10.20). The console's user is joined beside whoever may
    // play as it in the room only where the console's controller table can't be read, as the console gave it the host's
    // controller before cards: then only a pad of the host's in it keeps it out.
    const auto order = plan.kind == Kind::console_user ? std::vector<uint32_t>{console_user} : plan.order;
    // A hold to take a profile over joins the first one only a controller at the console keeps it out of
    // (prospero::take_over_block), and turns that controller off once the pad sits in it (turn_off_at_console).
    uint32_t user = 0, full = 0, elsewhere = 0, held = 0, taken = 0;
    bool unknown = false, taken_can = false, taking = false;
    for (const uint32_t candidate : order) {
        const auto use = profile_use(input, nr, candidate, cert, console);
        const bool card = plan.kind == Kind::card;
        const bool take = take_over && prospero::takes_over(true, plan.kind, use);
        const auto block = take ? prospero::take_over_block(use, card) : prospero::join_block(use, card);
        switch (prospero::join_outcome(plan.kind, block)) {
        case prospero::JoinOutcome::watch: return at_console_watch(candidate, may_take(use));
        case prospero::JoinOutcome::in_use: return in_use(candidate);
        case prospero::JoinOutcome::join: break;
        case prospero::JoinOutcome::skip:
            if (block == prospero::JoinBlock::unknown) unknown = true;
            if (block == prospero::JoinBlock::signed_in_elsewhere && !elsewhere) elsewhere = candidate;
            if (block == prospero::JoinBlock::held && !held) held = candidate;
            if (block == prospero::JoinBlock::at_console && !taken) {
                taken = candidate;
                taken_can = may_take(use);
            }
            continue;
        }
        if (use.signed_in == prospero::Answer::no) {
            const int rc = ps_profile_sign_in(candidate);
            note_credential_restore();
            if (rc) {
                BOOST_LOG(error) << "PS5 virtual pad "sv << nr << ": signing a profile of its device in failed: "sv << rc;
                if (!full) full = candidate;
                continue;
            }
            BOOST_LOG(info) << "PS5 virtual pad "sv << nr << ": its profile was signed in"sv;
            input.host_profiles.add(candidate, cert);
        }
        user = candidate;
        taking = take;
        break;
    }
    if (!user) {
        const uint32_t named = full ? full : taken ? taken : elsewhere ? elsewhere : held ? held : 0;
        const std::string note = " ("s + table_note(console, named) + ')';
        if (full)
            tell("a profile of its device couldn't be signed in"s + note,
                 who + "'s controller can't join: " + profile_name(full) +
                     " couldn't be signed in (the console takes four at most). Press a button to try again");
        else if (taken)
            tell("its device's profiles have a controller at the console or are taken"s + note,
                 prospero::at_console_list_text(who, profile_name(taken), taken_can));
        else if (elsewhere)
            tell("its device's profile is signed in on the console by someone else"s + note,
                 who + " can't play as " + profile_name(elsewhere) +
                     " while it is signed in on the console. Sign it out there, then press a button");
        else if (unknown)
            tell("the console didn't say whether its device's profiles are signed in"s + note,
                 who + "'s controller can't join: the console didn't answer. Press a button to try again");
        else if (plan.kind == Kind::console_user && held)
            tell("another controller of the host's plays as the console's user"s + note,
                 who + " only watches: " + profile_name(held) +
                     " plays on another device's controller. To play, pick another profile's PS5 Screen in Moonlight",
                 true);
        else
            tell("every profile of its device is taken"s + note, who + " has no profile left for another controller");
        return pad_open::watching;
    }
    // Taking the profile over: the controllers at the console on it, by this read before the bind, which may change what
    // the table says. Nothing is bound when there is none to turn off, or the console's call for that isn't there: the pad
    // would sit beside a controller it can't turn off.
    std::vector<uint64_t> targets;
    if (taking) {
        targets = prospero::console_controllers_on(console.table, user, console.own);
        const int ready = ps_mbus_disconnect_ready();
        if (targets.empty() || ready != 0) {
            BOOST_LOG(warning) << "PS5 virtual pad "sv << nr << ": it can't take its profile over: "sv
                               << (targets.empty() ? "the console's table lists no controller at the console on it"s
                                                   : "the console's call to turn a controller off isn't there ("s +
                                                         std::to_string(ready) + ')');
            input.take_over_gate.refused(cert, std::chrono::steady_clock::now());
            release_profile(input, user);
            ps_notify(prospero::take_over_text(prospero::TakeOverNotice::refused, who, profile_name(user)).c_str());
            return pad_open::watching;
        }
    }
    // Added and bound at once: the console decides whether to ask about a new pad a few milliseconds after it is added.
    // The console's user too: the user id in the pad's add isn't what the console goes by (profile_seat.h), and before
    // cards it asked about the host's controller whenever more than one profile was signed in, or another new controller
    // was waiting for its answer.
    const seated_t seated = seat_pad(nr, user, pad);
    if (seated.what == seated_t::open_failed) {
        const int rc = seated.rc;
        BOOST_LOG(error) << "PS5 virtual pad "sv << nr << " failed: "sv << rc;
        release_profile(input, user);
        return pad_open::failed;
    }
    const int bind_rc = seated.rc;
    const auto add_us = seated.add_us, bind_us = seated.bind_us;
    const auto bind_ms = bind_us / 1000;
    const int waits = seated.waits;
    if (seated.what != seated_t::ok) {
        // The pad is off again (open_seated). A bind that only came late was said there.
        if (seated.what == seated_t::bind_failed)
            BOOST_LOG(warning) << "PS5 virtual pad "sv << nr << ": seating it in its profile failed ("sv << bind_rc << " after "sv
                               << bind_ms << " ms), so it was not added"sv;
        release_profile(input, user);
        // It watches until a press tries again (at most once a second), and hears why at most once every
        // switch_cooldown.
        if (const auto now = std::chrono::steady_clock::now(); now - input.watch_told[nr] >= prospero::switch_cooldown) {
            input.watch_told[nr] = now;
            ps_notify((who + "'s controller couldn't join as " + profile_name(user) + ". Press a button to try again").c_str());
        }
        return pad_open::watching;
    }
    input.seat[nr] = user;
    input.host_profiles.seat(user, cert);  // a kept profile is the host's again, and this device's
    // Its device's own keyboard and mouse, off after binding late twice, may try again (prospero::LateGuard).
    for (const auto &kbm : input.own)
        if (kbm->owner == cert) {
            kbm->keyboard_late.seated_again();
            kbm->mouse_late.seated_again();
        }
    BOOST_LOG(info) << "PS5 virtual pad "sv << nr << " attached in its device's profile"sv
                    << (host ? " as the host's controller"sv : ""sv)
                    << (plan.kind == Kind::console_user ? ", the console's user"sv : ""sv) << " (added in "sv << add_us
                    << " us, bound "sv << bind_us << " us later, "sv << waits << " bus waits, "sv << table_note(console, user)
                    << ')' << (taking ? ", beside the controller at the console it takes the profile over from"sv : ""sv);
    if (taking) {
        turn_off_at_console(input, nr, user, targets, who);
        return pad_open::opened;
    }
    // With more profiles to switch to, the notification tells how, so nobody has to have read the web page's help.
    const auto set = profiles_of(device.uuid);
    const bool can_switch = set && set->users.size() > 1;
    ps_notify((profile_name(user) + " joined the party" +
               (can_switch ? ". To switch profile: Ctrl+Backspace, or hold L1+L2+R1+R2" : ""))
                  .c_str());
    return pad_open::opened;
}

// Moves a seated pad to its device's next free profile, signing it in when needed: the pad is added anew in it, which a
// game sees as one player's controller leaving and the next one's coming. One notification says both. The choice is
// kept for this controller of the device (DeviceSeats). Returns whether it switched; round is how many profiles the device
// switches between. Caller holds input.mutex.
static bool switch_seat(input_raw_t &input, int nr, std::size_t &round) {
    const uint32_t current = input.seat[nr];
    const auto device = paired_device(input.owner[nr]);
    const std::string who = device.name.empty() ? "This device"s : device.name;
    const auto set = profiles_of(device.uuid);
    if (!input.pads[nr] || !current || !set || set->free) {
        // A device that can choose freely plays as the profile picked in Moonlight, and picks another one there.
        BOOST_LOG(info) << "PS5 virtual pad "sv << nr << ": a profile switch was held, but its device's profiles aren't set"sv;
        ps_notify((who + " has no profiles to switch between: to play as another, leave the stream and pick it in Moonlight").c_str());
        return false;
    }
    round = set->users.size();
    // Only to a profile it may join: not one another pad holds, nor one with a controller at the console on it, nor
    // (where the console's controller table can't be read) one someone else signed in (prospero::join_block).
    const auto console = at_console(input);
    const uint32_t next = prospero::next_seat(*set, current, [&](uint32_t user) {
        return prospero::join_block(profile_use(input, nr, user, input.owner[nr], console)) != prospero::JoinBlock::none;
    });
    if (!next) {
        BOOST_LOG(info) << "PS5 virtual pad "sv << nr << ": a profile switch was held, but no other profile is free"sv;
        ps_notify((set->users.size() > 1 ? "No other profile of " + who + " is free" : who + " has only one profile").c_str());
        return false;
    }
    const int signed_in = ps_profile_signed_in(next);
    if (signed_in < 0) {
        BOOST_LOG(warning) << "PS5 virtual pad "sv << nr << ": the console didn't say whether the profile to switch to is signed in"sv;
        ps_notify(("The console didn't answer: " + who + " stays as " + profile_name(current)).c_str());
        return false;
    }
    if (!signed_in) {
        const int rc = ps_profile_sign_in(next);
        note_credential_restore();
        if (rc) {
            BOOST_LOG(error) << "PS5 virtual pad "sv << nr << ": signing in the profile to switch to failed: "sv << rc;
            ps_notify((profile_name(next) + " couldn't be signed in for " + who).c_str());
            return false;
        }
        input.host_profiles.add(next, input.owner[nr]);
    }
    pass_pad_gone(input, nr);  // a request or turn for this controller ends: it leaves the profile in front
    input.take_over[nr] = {};  // a take-over's check is about the pad in the profile it took
    ps_pad_close(input.pads[nr]);
    removed_device();
    input.pads[nr] = nullptr;
    input.pass_gate[nr] = false;  // that pad went: what its client held at a handover doesn't meet the next
    input.seat[nr] = 0;
    input.colors[nr] = {};
    input.triggers[nr] = {};
    input.touch[nr].clear();
    input.motion[nr] = {};
    input.unseated_since[nr] = {};  // what the bus said of the pad in its old profile
    input.unseated_told[nr] = false;
    uint32_t seated = next;
    // Added and bound in time or not at all, as a new pad is (seat_pad): the pad is off the console when it fails. The way
    // back is tried once, not once more after a late bind: each try waits for the bus to settle under the input's lock,
    // which holds up every stream's input, and a slot left waiting comes back at its next press anyway.
    if (seat_pad(nr, next, input.pads[nr]).what != seated_t::ok) {
        BOOST_LOG(error) << "PS5 virtual pad "sv << nr << ": the switch failed, back to its profile"sv;
        seated = current;
        if (open_seated(current, input.pads[nr]).what != seated_t::ok) {
            input.roles.detach(nr);
            // The slot waits as a released one does (prospero::pad_lost): a press after letting go of the switch adds the
            // controller again, in the profile it gets then. Without it, nothing brought it back for the rest of the stream.
            const gamepad_state_t &held = input.last_state[nr];
            const bool holds = prospero::wakes_pad(held.buttonFlags, held.lt, held.rt, held.lsX, held.lsY, held.rsX, held.rsY);
            set_motors(input, nr, 0, 0);
            set_triggers(input, nr, prospero::triggers_off);
            forget_pad_state(input, nr);
            input.switch_since[nr] = {};
            input.switch_done[nr] = false;
            prospero::pad_lost(
                {input.waiting[nr], input.spectating[nr], input.released[nr], input.release_gate[nr], input.watch_tried[nr]},
                holds);
            input.watch_told[nr] = {};
            close_kbm_without_pad(input, input.owner[nr]);  // its own keyboard and mouse sat where it played, as in release_pads
            BOOST_LOG(error) << "PS5 virtual pad "sv << nr
                             << ": the way back to its profile failed too; a press after letting go adds it again"sv;
            release_profile(input, next);
            release_profile(input, current);
            ps_notify((who + "'s controller was lost switching profiles. Press a button to join again").c_str());
            return false;
        }
    }
    input.seat[nr] = seated;
    input.host_profiles.seat(seated, input.owner[nr]);
    input.menu_checked[nr] = {};  // the new profile may reach the console's menus, or not
    input.held_back[nr] = false;
    request_motion(input, nr);
    if (seated != next) {
        release_profile(input, next);  // signed in for the switch that didn't happen
        return false;
    }
    seats().remember(device.uuid, input.client_index[nr], next);
    input.switched[nr] = next;  // added again in this stream, it comes back here (prospero::join_plan)
    BOOST_LOG(info) << "PS5 virtual pad "sv << nr << " switched to its device's next profile"sv;
    ps_notify((profile_name(current) + " switched to " + profile_name(next)).c_str());
    release_profile(input, current);
    return true;
}

// A switch fires once a pad has held it for switch_hold; it fires again only after letting go. Caller holds input.mutex.
void check_seat_switches(input_raw_t &input) {
    const auto now = std::chrono::steady_clock::now();
    for (int nr = 0; nr < MAX_GAMEPADS; ++nr) {
        if (input.switch_done[nr] || input.switch_since[nr].time_since_epoch().count() == 0) continue;
        if (now - input.switch_since[nr] < prospero::switch_hold) continue;
        input.switch_done[nr] = true;
        // While it waits, the player is told how long once; later switches in the same wait are only ignored.
        if (auto &budget = input.switch_budget[nr]; !budget.allowed(now)) {
            BOOST_LOG(info) << "PS5 virtual pad "sv << nr << ": a profile switch came while it waits after a round of switches, ignored"sv;
            if (budget.tell_once())
                ps_notify(("Wait " + std::to_string(budget.seconds_left(now)) + " s to switch profile again").c_str());
            continue;
        }
        std::size_t round = 0;
        if (switch_seat(input, nr, round)) input.switch_budget[nr].switched(now, round);
        else input.switch_budget[nr].refused(now);
    }
}

// Takes a pad off the console and leaves its slot as one that only watches: a press adds the controller anew, in the
// profile it gets then. The profile it sat in is signed out in a while if the host signed it in and no pad sits in it
// (release_profile). Returns that profile. Caller holds input.mutex.
uint32_t bench_pad(input_raw_t &input, int nr) {
    pass_pad_gone(input, nr);
    const uint32_t seated = input.seat[nr];
    set_motors(input, nr, 0, 0);
    set_triggers(input, nr, prospero::triggers_off);
    ps_pad_close(input.pads[nr]);  // sends a neutral state before removal
    removed_device();
    input.pads[nr] = nullptr;
    input.seat[nr] = 0;
    input.roles.detach(nr);
    forget_pad_state(input, nr);
    input.switch_since[nr] = {};
    input.switch_done[nr] = false;
    input.waiting[nr] = input.spectating[nr] = true;
    input.watch_tried[nr] = input.watch_told[nr] = {};
    release_profile(input, seated);
    return seated;
}

// A paired device's profiles changed: each of its controllers sitting in a profile it no longer has leaves it, and waits
// as one that only watches until a press joins it as a profile the device still has. The stream goes on. More profiles,
// or a free choice, take nothing away. A pad of a device that could choose freely leaves too when the device gets a list
// without the profile it picked.
void profiles_changed(const std::string &cert, const std::vector<uint32_t> &added) {
    if (cert.empty()) return;
    std::lock_guard live(live_input_mutex);
    if (!live_input) return;
    auto &input = *live_input;
    std::lock_guard lock(input.mutex);
    const auto device = paired_device(cert);
    const auto set = profiles_of(device.uuid);
    if (!set || set->free) return;
    const std::string who = device.name.empty() ? "This device"s : device.name;
    bool benched = false;
    for (int nr = 0; nr < MAX_GAMEPADS; ++nr) {
        if (!input.pads[nr] || input.owner[nr] != cert) continue;
        const uint32_t seated = input.seat[nr];
        if (seated && std::find(set->users.begin(), set->users.end(), seated) != set->users.end()) continue;
        bench_pad(input, nr);
        const bool other = std::any_of(set->users.begin(), set->users.end(), [&](uint32_t user) { return !seat_taken(input, nr, user); });
        BOOST_LOG(info) << "PS5 virtual pad "sv << nr << " left the profile its device no longer has; it watches until a press"sv
                        << (other ? " joins it as another"sv : ""sv);
        ps_notify(((seated ? who + " can no longer play as " + profile_name(seated) : who + "'s profiles changed") +
                   (other ? ". Press a button to join as another of its profiles" : ": it watches now"))
                      .c_str());
        benched = true;
    }
    // A device streaming now hears at once about profiles it got, not only at its next press: a spectator that it may
    // join, a player that it may switch. A controller just taken out of a profile was told already. The caller passes
    // added profiles only while the device streams (a session's input outlives it for a while).
    if (added.empty() || benched) return;
    bool playing = false;
    for (int nr = 0; nr < MAX_GAMEPADS; ++nr) playing = playing || (input.pads[nr] && input.owner[nr] == cert);
    std::string names;
    for (const uint32_t user : added) names += (names.empty() ? "" : ", ") + profile_name(user);
    BOOST_LOG(info) << "PS5 input: a streaming device got "sv << added.size() << " profile(s)"sv << (playing ? ", it plays"sv : ", it watches"sv);
    ps_notify((playing ? who + " can now also play as " + names + ". To switch profile: Ctrl+Backspace, or hold L1+L2+R1+R2"
                       : who + " can now play as " + names + ". Press a button to join")
                  .c_str());
}

// The console's controller table for the cards and SEATS (seat_facts): a read at most a second old, as /applist and
// /appasset draw each card from it and the web page asks every few seconds. Not for a pad, which reads it anew (at_console).
static prospero::ControllerTable cached_controller_table() {
    static std::mutex mutex;
    static prospero::ControllerTable table;
    static std::chrono::steady_clock::time_point read_at{};
    std::lock_guard lock(mutex);
    const auto now = std::chrono::steady_clock::now();
    if (read_at.time_since_epoch().count() == 0 || now - read_at >= 1s) {
        long long us = 0;
        table = read_controller_table(us);
        read_at = now;
    }
    return table;
}

/// Who plays as what (platform_ps5.hpp). Under the input's lock only what the host itself knows of each slot is copied;
// the console is asked afterwards (the bus for each pad's profile, so a pad the console's question seated shows where it
// plays too; the user service once for all profiles), and Sunshine for the streams before. A pad that leaves between the
// copy and the question gets no answer from the bus, or a stale one that the next look corrects. The controller table is
// read before the lock: a pad of the host's added after it isn't in it, and one removed after it is still the host's for
// a while (removed_devices, taken after the pads, also without a stream's input), so neither counts as a controller at
// the console.
prospero::SeatFacts seat_facts(const std::vector<uint32_t> &profiles) {
    using State = prospero::PadFacts::State;
    using Host = prospero::ProfileFacts::Host;
    struct slot_t {
        prospero::PadFacts pad;
        std::string cert;
        uint64_t device = 0;  // its bus id while it is on the console
        bool unseated_told = false;
    };
    struct pending_t {
        uint32_t user;
        long long in;
    };
    std::vector<slot_t> slots;
    std::vector<pending_t> pending;
    std::vector<uint32_t> signed_by_host, kept, seated;
    std::vector<std::pair<uint32_t, std::string>> held_for;  // the host's profiles and the device (certificate) each is held for
    std::vector<std::string> streaming;
    for (const auto &session : rtsp_stream::session_infos()) streaming.push_back(session.client_cert);
    const auto table = cached_controller_table();
    prospero::PassFacts pass;
    std::string pass_guest, pass_holder;  // their certificates
    prospero::OwnDevices devices;  // the host's own devices (prospero::own_bus_ids)
    const auto seconds = [](std::chrono::steady_clock::duration time) {
        return std::max<long long>(0, std::chrono::duration_cast<std::chrono::seconds>(time).count());
    };
    {
        std::lock_guard live(live_input_mutex);
        if (live_input) {
            input_raw_t &input = *live_input;
            std::lock_guard lock(live_input->mutex);
            const auto now = std::chrono::steady_clock::now();
            for (int nr = 0; nr < MAX_GAMEPADS; ++nr) {
                if (!input.pads[nr] && !input.waiting[nr]) continue;
                slot_t slot;
                slot.cert = input.owner[nr];
                slot.device = input.pads[nr] ? ps_pad_device_id(input.pads[nr]) : 0;
                slot.unseated_told = input.unseated_told[nr];
                prospero::PadFacts &pad = slot.pad;
                pad.nr = nr;
                pad.state = input.pads[nr]         ? State::on
                            : input.released[nr]   ? State::released
                            : input.spectating[nr] ? State::watching
                                                   : State::announced;
                pad.host = input.roles.is_host(nr);
                pad.seat = input.seat[nr];
                if (input.last_used[nr].time_since_epoch().count() != 0) pad.idle_s = seconds(now - input.last_used[nr]);
                pad.input_waits = input.pads[nr] && input.held_back[nr];
                if (pad.state == State::on) {
                    const auto role = pad.host ? prospero::PadRole::host : prospero::PadRole::guest;
                    pad.menu_buttons = prospero::has_menu_buttons(role, input.ps_all_players, pad_menu_access(input, nr));
                }
                if (input.pads[nr] && input.seat[nr]) seated.push_back(input.seat[nr]);
                slots.push_back(std::move(slot));
            }
            signed_by_host = input.host_profiles.signed_in;
            kept = input.host_profiles.kept;
            devices = own_devices(input);
            // Only one in its grace is held for a device (prospero::HostProfiles::for_other_device), not a kept one.
            for (const uint32_t user : signed_by_host) held_for.emplace_back(user, input.host_profiles.device_of(user));
            for (const auto &entry : input.sign_out_at) pending.push_back({entry.user, seconds(entry.at - now)});
            pass.state = input.pass.current();
            pass.left_s = input.pass.seconds_left(now);
            pass.waits = pass.state == prospero::PassState::guest && !input.game_in_front;
            if (pass.state != prospero::PassState::idle) {
                pass_guest = input.pass.guest_device();
                pass_holder = input.pass.holder_device();
                pass.as = input.pass_as;
            }
        }
    }
    // Those removed lately, read after the pads: one removed while this waited for the lock is in one or the other. Also
    // while no stream's input is up.
    devices.removed = removed_devices();
    const auto own = prospero::own_bus_ids(devices);
    const auto has = [](const std::vector<uint32_t> &list, uint32_t user) { return std::find(list.begin(), list.end(), user) != list.end(); };
    prospero::SeatFacts facts;
    pass.guest = paired_device(pass_guest).uuid;
    pass.holder = paired_device(pass_holder).uuid;
    facts.pass = pass;
    for (slot_t &slot : slots) {
        prospero::PadFacts &pad = slot.pad;
        pad.uuid = paired_device(slot.cert).uuid;
        // A pad of a device the host doesn't know can't be told from one whose stream ended.
        pad.streaming = slot.cert.empty() || std::find(streaming.begin(), streaming.end(), slot.cert) != streaming.end();
        if (uint32_t owner = 0; slot.device && ps_profile_owner(slot.device, &owner) == 0) {
            pad.bus_known = true;
            pad.bus_owner = owner == PS_PAD_NO_USER ? 0 : owner;
            // One look that finds a seated pad with nobody says little (right after a seat, around rest mode): it counts
            // once keep_owners has seen it for a while and said so.
            if (pad.seat && pad.bus_owner == 0 && !slot.unseated_told) pad.bus_known = false;
        }
        facts.pads.push_back(std::move(pad));
    }
    uint32_t front = 0;
    const bool front_known = ps_profile_foreground(&front) == 0;
    uint32_t signed_in[32];
    const int signed_in_count = ps_profiles_signed_in(signed_in, 32);
    for (const uint32_t user : profiles) {
        prospero::ProfileFacts profile;
        profile.id = user;
        profile.signed_in = signed_in_count < 0 ? -1 : std::find(signed_in, signed_in + signed_in_count, user) != signed_in + signed_in_count ? 1 : 0;
        profile.front = front_known && front == user;
        profile.host = has(signed_by_host, user) ? Host::signed_in : has(kept, user) ? Host::kept : Host::none;
        for (const auto &[held, cert] : held_for)
            if (held == user && !cert.empty()) profile.host_for = paired_device(cert).uuid;
        profile.controllers = prospero::controllers_at_console(table, user, own);
        // While a pad of the host sits in it, it isn't about to be signed out, whatever grace still runs (sign_out_due drops
        // that when its time comes).
        if (!has(seated, user))
            for (const auto &entry : pending)
                if (entry.user == user) profile.sign_out_in = entry.in;
        facts.profiles.push_back(profile);
    }
    return facts;
}

namespace {

// What take_off did with one controller.
struct taken_off_t {
    bool removed = false;  // it went; false: the console refused to remove it, and it stays as it was
    int removal_rc = 0, neutral_rc = 0;
    bool holds = false;  // its client held something: a press after letting go adds it again
    uint32_t seated = 0;  // the profile it sat in
};

// Takes slot nr's controller off the console (release_pads, give_way). input/pad_release.hpp has the rules: only the
// removal decides whether it went, one the console refused to remove stays as it was (on the console, in its profile,
// with its handle, so the same call can try again), and a slot whose client held something waits for it to let go. A
// guest driving it gives it back first, also if the console then refuses to remove it. from_page: taken off from the web
// page (RELEASEPADS), shown as released, and its device may ask for another's controller only once it joined again; else
// it gave way to a controller at the console, shown as watching (pad_lost), and may ask as any watching stream. Caller
// holds input.mutex.
taken_off_t take_off(input_raw_t &input, int nr, bool from_page) {
    taken_off_t off;
    off.seated = input.seat[nr];
    const gamepad_state_t &held = input.last_state[nr];
    off.holds = prospero::wakes_pad(held.buttonFlags, held.lt, held.rt, held.lsX, held.lsY, held.rsX, held.rsY);
    pass_pad_gone(input, nr);
    input.motion[nr] = {};  // the neutral write also happens if removal is refused
    off.removal_rc = ps_pad_remove(input.pads[nr], &off.neutral_rc);
    if (prospero::pad_removal(off.neutral_rc, off.removal_rc) == prospero::PadRemoval::refused) return off;
    off.removed = true;
    removed_device();
    input.pads[nr] = nullptr;
    set_motors(input, nr, 0, 0);
    set_triggers(input, nr, prospero::triggers_off);
    input.seat[nr] = 0;
    input.roles.detach(nr);
    forget_pad_state(input, nr);  // with the X held for the console's welcome screen, if this pad held it
    input.switch_since[nr] = {};
    input.switch_done[nr] = false;
    const prospero::WaitingSlot slot{input.waiting[nr], input.spectating[nr], input.released[nr], input.release_gate[nr],
                                     input.watch_tried[nr]};
    if (from_page)
        prospero::pad_released(slot, off.holds);
    else
        prospero::pad_lost(slot, off.holds);
    input.watch_told[nr] = {};
    if (from_page) input.pass_barred[nr] = true;  // it may ask for the controller only after it joined again
    prospero::gave_way(input.give_way[nr]);
    return off;
}

}  // namespace

// A controller at the console took the profile a controller of the host's plays as (prospero::GiveWay): the host's goes,
// and the profile is the player's at the console now. The host no longer signs it out, if it signed it in
// (HostProfiles::forget). The slot waits as a lost one does (pad_lost): its next press joins where its device may play
// now (join_block: a card's or the console's user's stream only watches while that controller plays as it, and joins once
// it is off; a device with a list of profiles joins the next one free). A request or turn about it ends (take_off). Once a
// second while a controller of the host's plays as a profile: its seat, or for one the console seated (no seat of the
// host's, prospero::unbound_ok) the one the bus gives it. Not where the console has no controller table (unsupported); a
// read that can't tell yet answers unknown. Caller holds input.mutex.
void give_way(input_raw_t &input) {
    const auto now = std::chrono::steady_clock::now();
    if (now - input.give_way_checked < 1s) return;
    input.give_way_checked = now;
    std::array<uint32_t, MAX_GAMEPADS> plays{};
    bool any = false;
    for (int nr = 0; nr < MAX_GAMEPADS; ++nr) {
        // A pad that just took its profile over sits beside the controller it turned off until take_over_tick has seen
        // that one go: it doesn't give way to it meanwhile.
        if (input.pads[nr] && input.take_over[nr].pad != input.pads[nr]) {
            plays[nr] = input.seat[nr];
            uint32_t owner = 0;
            if (!plays[nr] && ps_profile_owner(ps_pad_device_id(input.pads[nr]), &owner) == 0 && !prospero::owner_none(owner))
                plays[nr] = owner;
        }
        if (plays[nr])
            any = true;
        else
            prospero::gave_way(input.give_way[nr]);
    }
    if (!any || controller_table_told.load() == 0) return;
    const auto console = at_console(input, false, give_way_removed_ms);
    for (int nr = 0; nr < MAX_GAMEPADS; ++nr) {
        if (!plays[nr]) continue;
        const uint32_t user = plays[nr];
        if (prospero::give_way_step(input.give_way[nr], user, console.on(user)) != prospero::GiveWayStep::remove) continue;
        const std::string cert = input.owner[nr];
        const auto off = take_off(input, nr, false);
        if (!off.removed) {
            if (prospero::give_way_refused(input.give_way[nr]))
                BOOST_LOG(error) << "PS5 virtual pad "sv << nr
                                 << ": a controller at the console plays as its profile, but the console refused to remove it "sv
                                 << prospero::give_way_tries << " times (last "sv << off.removal_rc << ", neutral state "sv
                                 << off.neutral_rc << "); it stays as it is while that controller plays as the profile"sv;
            else
                BOOST_LOG(warning) << "PS5 virtual pad "sv << nr
                                   << ": a controller at the console plays as its profile, but the console didn't remove it ("sv
                                   << off.removal_rc << ", neutral state "sv << off.neutral_rc << "); it is tried again"sv;
            continue;
        }
        BOOST_LOG(info) << "PS5 virtual pad "sv << nr << " left its profile: a controller at the console plays as it now ("sv
                        << table_note(console, user)
                        << "); the game reads that one, and the stream's next press joins where its device may play, or watches"sv
                        << (off.neutral_rc ? " (its neutral state didn't go, which no longer matters)"sv : ""sv);
        if (input.host_profiles.knows(user)) {
            input.host_profiles.forget(user);
            std::erase_if(input.sign_out_at, [&](const auto &p) { return p.user == user; });
            BOOST_LOG(info) << "PS5 input: a profile the host signed in is the console player's now; the host won't sign it out"sv;
        }
        close_kbm_without_pad(input, cert);
        const auto device = paired_device(cert);
        ps_notify(((device.name.empty() ? "A device"s : device.name) + "'s controller left " + profile_name(user) +
                   ": a controller at the console plays as it now")
                      .c_str());
    }
}

// --- Taking a profile over from a controller at the console (input/take_over.hpp) ---

// While this file exists the host turns no controller at the console off, whatever take_over_at_console says: the host
// stopped during that call once (it was measured on 13.00 only; elsewhere its form isn't known). Delete it to try again.
static std::filesystem::path take_over_blocked_file() { return platf::appdata() / "take_over_blocked"; }
// Exists while the call runs. Found at the start, the host stopped in it, and take_over_blocked is made, so that one bad
// call can't stop every host after it at the next hold.
static std::filesystem::path take_over_attempt_file() { return platf::appdata() / "take_over_attempt"; }

void take_over_at_start() {
    std::error_code ec;
    if (!std::filesystem::exists(take_over_attempt_file(), ec)) return;
    BOOST_LOG(warning) << "PS5 input: the host stopped while it turned a controller at the console off; no profile is taken "
                          "over until "sv
                       << take_over_blocked_file().string() << " is deleted"sv;
    std::ofstream(take_over_blocked_file()).flush();
    std::filesystem::remove(take_over_attempt_file(), ec);
}

// Whether the host can turn a controller at the console off: the call resolved on this firmware, and it didn't stop a host
// before (take_over_blocked).
static bool can_turn_off() {
    std::error_code ec;
    return ps_mbus_disconnect_ready() == 0 && !std::filesystem::exists(take_over_blocked_file(), ec);
}

// Pad nr sits in the profile now, beside the controllers at the console on it (targets, from the read before its bind):
// each of them still on the profile is turned off, and take_over_tick looks whether they went. Until then give_way leaves
// the pad alone. What its client holds now (the hold's Up+Triangle) stays out of the game until it lets go, as at a
// handover of passing the controller. A call the console refused, or a table that can't tell after the bind, undoes it at
// take_over_tick's next look. Bus ids in the log, no profile ids or names. Caller holds input.mutex.
static void turn_off_at_console(input_raw_t &input, int nr, uint32_t user, const std::vector<uint64_t> &targets,
                                const std::string &who) {
    const auto now = std::chrono::steady_clock::now();
    auto &check = input.take_over[nr];
    check = {input.pads[nr], user, {}, false, now, now};
    const gamepad_state_t &held = input.last_state[nr];
    input.pass_gate[nr] = prospero::handover_holds(held.buttonFlags, held.lt, held.rt, held.lsX, held.lsY, held.rsX, held.rsY);
    // Read again after the bind: only a controller still on the profile is turned off, not one that went or moved to
    // another profile meanwhile. Right after the bind the table may show the stream's own controller still moving (owner
    // changed), so up to three reads 50 ms apart; one that still can't tell goes by the read before the bind, which listed
    // them on the profile a moment ago.
    auto after = at_console(input, false, give_way_removed_ms);
    for (int read = 1; read < 3 && !after.table.known(); ++read) {
        std::this_thread::sleep_for(50ms);
        after = at_console(input, false, give_way_removed_ms);
    }
    if (!after.table.known())
        BOOST_LOG(info) << "PS5 virtual pad "sv << nr << ": the console's controller table can't be gone by after its bind ("sv
                        << prospero::table_gap_name(after.table.gap) << "); it goes by the read before"sv;
    for (const uint64_t device : targets) {
        char id[24];
        std::snprintf(id, sizeof id, "0x%llx", static_cast<unsigned long long>(device));
        check.turned_off.push_back(device);  // looked for all the same
        if (after.table.known() && prospero::still_on(after.table, user, {device}) != prospero::Answer::yes) {
            BOOST_LOG(info) << "PS5 virtual pad "sv << nr << ": the controller at the console "sv << id
                            << " left the profile before it was turned off"sv;
            continue;
        }
        // Said before the call: should it hang, this line is the record, and take_over_attempt the next host's.
        BOOST_LOG(info) << "PS5 virtual pad "sv << nr << ": turning the controller at the console "sv << id << " off"sv;
        std::error_code ec;
        std::ofstream(take_over_attempt_file()).flush();
        const int rc = ps_mbus_disconnect(device);
        std::filesystem::remove(take_over_attempt_file(), ec);
        if (rc == 0) continue;
        // The take-over is undone: another controller on the profile isn't turned off for nothing.
        check.refused = true;
        BOOST_LOG(warning) << "PS5 virtual pad "sv << nr << ": the console refused to turn the controller at the console "sv << id
                           << " off ("sv << rc << "); the take-over is undone"sv;
        break;
    }
    if (check.refused) return;
    BOOST_LOG(info) << "PS5 virtual pad "sv << nr << " took its profile over; "sv << targets.size()
                    << " controller(s) at the console turned off, looked at from "sv << prospero::take_over::first_look.count()
                    << " s on"sv;
    ps_notify(prospero::take_over_text(prospero::TakeOverNotice::took, who, profile_name(user)).c_str());
}

// The take-over didn't hold: pad nr goes off again, as give_way takes one off (take_off), and its slot watches. The profile
// stays the console player's: the host doesn't sign it out. The device waits take_over::refused_gap before its next try.
// Caller holds input.mutex.
static void undo_take_over(input_raw_t &input, int nr, bool refused, prospero::Answer still) {
    const uint32_t user = input.take_over[nr].user;
    const std::string cert = input.owner[nr];
    input.take_over[nr] = {};
    input.take_over_gate.refused(cert, std::chrono::steady_clock::now());
    const auto off = take_off(input, nr, false);
    if (!off.removed) {
        // It stays beside the controller at the console: give_way takes it from here, and tries again.
        BOOST_LOG(error) << "PS5 virtual pad "sv << nr << ": its take-over didn't hold, and the console didn't remove it ("sv
                         << off.removal_rc << ", neutral state "sv << off.neutral_rc << "); give_way tries again"sv;
    } else {
        BOOST_LOG(info) << "PS5 virtual pad "sv << nr << " left the profile it took over again: "sv
                        << (refused ? "the console refused to turn the controller at the console off"sv
                            : still == prospero::Answer::yes
                                ? "a controller it turned off is still on the profile (a virtual one, or it came back at once)"sv
                                : "the console's table couldn't tell whether the controller at the console went"sv)
                        << "; its slot watches"sv;
        if (input.host_profiles.knows(user)) {
            input.host_profiles.forget(user);
            std::erase_if(input.sign_out_at, [&](const auto &p) { return p.user == user; });
        }
        close_kbm_without_pad(input, cert);
    }
    const auto device = paired_device(cert);
    ps_notify(prospero::take_over_text(refused ? prospero::TakeOverNotice::refused : prospero::TakeOverNotice::stayed,
                                       device.name.empty() ? "This device"s : device.name, profile_name(user))
                  .c_str());
}

bool take_over_hold(input_raw_t &input, int nr) {
    if (!input.take_over_on || nr < 0 || nr >= MAX_GAMEPADS || input.pads[nr] || !input.waiting[nr] || !input.spectating[nr] ||
        input.released[nr] || input.owner[nr].empty() || ps_profile_bind_ready() != 0 || !can_turn_off())
        return false;
    const std::string cert = input.owner[nr];
    const auto device = paired_device(cert);
    // The plan as a press would make it, with the host's role if the slot would get it: attached and let go again, which
    // leaves the roles as they were (open_waiting attaches it for real).
    const bool host = input.roles.attach(nr, cert);
    const auto plan = seat_plan(input, nr, device.uuid, host);
    input.roles.detach(nr);
    using Kind = prospero::JoinPlan::Kind;
    std::vector<uint32_t> order = plan.order;
    if (plan.kind == Kind::console_user) order = {console_user_for(input, cert).user};
    if (order.empty() || !order.front() || (plan.kind == Kind::card && card_in_use(input, nr))) return false;
    const auto console = at_console(input, false, give_way_removed_ms);
    uint32_t target = 0;
    for (const uint32_t candidate : order) {
        const auto use = profile_use(input, nr, candidate, cert, console);
        if (prospero::takes_over(true, plan.kind, use)) {
            target = candidate;
            break;
        }
        // A list goes on past a profile it can't join, as add_pad does; one it can join, a press joins as it is.
        if (plan.kind != Kind::list || prospero::join_block(use) == prospero::JoinBlock::none) break;
    }
    if (!target) return false;
    const auto now = std::chrono::steady_clock::now();
    if (!input.take_over_gate.may_try(cert, now)) {
        BOOST_LOG(info) << "PS5 virtual pad "sv << nr
                        << ": Up+Triangle held to take its profile over, within the wait after a refusal"sv;
        if (const auto seconds = input.take_over_gate.wait_once(cert, now))
            ps_notify(prospero::take_over_text(prospero::TakeOverNotice::wait, {}, profile_name(target), *seconds).c_str());
        return true;
    }
    BOOST_LOG(info) << "PS5 virtual pad "sv << nr
                    << ": Up+Triangle held, it takes its profile over from the controller at the console ("sv
                    << table_note(console, target) << ')';
    open_waiting(input, nr, true);
    return true;
}

void take_over_tick(input_raw_t &input) {
    const auto now = std::chrono::steady_clock::now();
    for (int nr = 0; nr < MAX_GAMEPADS; ++nr) {
        auto &check = input.take_over[nr];
        if (!check.pad) continue;
        // The pad went otherwise (its stream ended, taken off from the web page): nothing is left to look at.
        if (input.pads[nr] != check.pad || input.seat[nr] != check.user) {
            check = {};
            continue;
        }
        if (check.refused) {
            undo_take_over(input, nr, true, prospero::Answer::yes);
            continue;
        }
        if (now - check.since < prospero::take_over::first_look || now - check.looked < 1s) continue;
        check.looked = now;
        const auto console = at_console(input, false, give_way_removed_ms);
        const auto still = prospero::still_on(console.table, check.user, check.turned_off);
        switch (prospero::take_over_check(still, now - check.since)) {
        case prospero::TakeOverCheck::wait: break;
        case prospero::TakeOverCheck::kept:
            BOOST_LOG(info) << "PS5 virtual pad "sv << nr
                            << ": the controllers at the console it turned off are off its profile ("sv
                            << table_note(console, check.user) << "); it plays as the profile, and give_way applies again"sv;
            prospero::gave_way(input.give_way[nr]);
            check = {};
            break;
        case prospero::TakeOverCheck::undo: undo_take_over(input, nr, false, still); break;
        }
    }
}

// Takes a device's controllers off the console (platform_ps5.hpp), as profiles_changed does with one whose profile was
// taken away: the slot stays and waits, and a new press adds the controller anew, in the role and the profile it gets
// then (take_off).
prospero::ReleaseCount release_pads(const std::string &cert) {
    prospero::ReleaseCount count;
    if (cert.empty()) return count;
    std::lock_guard live(live_input_mutex);
    if (!live_input) return count;
    auto &input = *live_input;
    std::lock_guard lock(input.mutex);
    for (int nr = 0; nr < MAX_GAMEPADS; ++nr) {
        if (!input.pads[nr] || input.owner[nr] != cert) continue;
        const auto off = take_off(input, nr, true);
        if (!off.removed) {
            // Still there, and the host's: its seat, its role and its handle stay, and SEATS goes on showing it.
            BOOST_LOG(error) << "PS5 virtual pad "sv << nr
                             << " was to be taken off the console from the web page, but the console didn't remove it ("sv
                             << off.removal_rc << ", neutral state "sv << off.neutral_rc << "); it stays as it was"sv;
            ++count.refused;
            continue;
        }
        BOOST_LOG(info) << "PS5 virtual pad "sv << nr << " taken off the console from the web page"sv
                        << (off.neutral_rc ? " (its neutral state didn't go, which no longer matters)"sv : ""sv)
                        << (off.holds ? "; its client holds something, a press after letting go adds it again"sv
                                      : "; a new press adds it again"sv);
        release_profile(input, off.seated);
        ++count.released;
    }
    if (!count.released) return count;
    // Its own keyboard and mouse sat where its first controller played: they go once none of its controllers is on the
    // console, also while slots of it wait, and come back with the next one. Not while one the console refused is still on.
    close_kbm_without_pad(input, cert);
    const auto device = paired_device(cert);
    ps_notify(((device.name.empty() ? "A device"s : device.name) + "'s controller was taken off the console. Press a button to join again").c_str());
    return count;
}
}
