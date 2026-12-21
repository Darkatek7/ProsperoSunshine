// SPDX-License-Identifier: GPL-3.0-only
// Sunshine's input object on the PS5 (platf::input) and its life: made with its settings, the threads that pass on
// what the system wants from each pad (motors, light bar, trigger effects, the haptic channel as rumble), freed with
// the profiles the host signed in, and the client sessions that keep the keyboard and mouse. Seats in
// input_seats_ps5.cpp, pads in input_pads_ps5.cpp, keyboard and mouse in input_kbm_ps5.cpp.
#include "audio/audio_diagnostics.hpp"
#include "control/data_location_host.hpp"
#include "sunshine/input_ps5_internal.hpp"
#include "apps/titles.hpp"
#include "control/menu_access.hpp"
#include "input/gamepad_map.hpp"
#include "input/haptic_block.hpp"
#include "input/haptic_pcm.hpp"
#include "input/haptic_retry.hpp"
#include "input/pad_settings.hpp"
#include "input/profile_rules.hpp"
#include "platform/ps5/capture.h"
#include "platform/ps5/diag.h"
#include "platform/ps5/haptic_envelope.hpp"
#include "platform/ps5/haptic_guard.h"
#include "platform/ps5/pad.h"
#include "platform/ps5/profile_seat.h"
#include "platform/ps5/shared_capture.hpp"
#include "platform/ps5/title_launch.h"
#include "src/config.h"
#include "src/file_handler.h"
#include "src/globals.h"
#include "src/logging.h"
#include "src/platform/common.h"
#include "src/rtsp.h"
#include "src/utility.h"
#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <memory>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <system_error>
#include <thread>
#include <utility>
#include <vector>

using namespace std::literals;

namespace platf {

// What the console wants from pad nr goes to the client that drives it: its own, or a guest's it was passed to
// (input_pass_ps5.cpp). Each pad's last values stay its own (motors, colors, triggers), so a handover only has to reset them.
void set_motors(input_raw_t &input, int nr, uint8_t large, uint8_t small) {
    if (input.motors[nr] == std::array<uint8_t, 2>{large, small}) return;
    input.motors[nr] = {large, small};
    BOOST_LOG(debug) << "PS5 virtual pad "sv << nr << " motors "sv << int(large) << ',' << int(small);
    const auto to = input.pass.feedback_slot(nr);
    if (input.feedback[to])
        input.feedback[to]->raise(gamepad_feedback_msg_t::make_rumble(input.client_index[to], large * 257, small * 257));
}

static void set_color(input_raw_t &input, int nr, uint8_t r, uint8_t g, uint8_t b) {
    if (input.colors[nr] == std::array<uint8_t, 3>{r, g, b}) return;
    input.colors[nr] = {r, g, b};
    BOOST_LOG(debug) << "PS5 virtual pad "sv << nr << " light bar "sv << int(r) << ',' << int(g) << ',' << int(b);
    const auto to = input.pass.feedback_slot(nr);
    if (input.feedback[to]) input.feedback[to]->raise(gamepad_feedback_msg_t::make_rgb_led(input.client_index[to], r, g, b));
}

void feedback_off(input_raw_t &input, int nr) {
    input.waveform_route.cut(nr);  // what waits of the channel's waveform for it doesn't go out either
    if (!input.feedback[nr]) return;
    input.feedback[nr]->raise(gamepad_feedback_msg_t::make_rumble(input.client_index[nr], 0, 0));
    // Against an empty block both triggers count as changed, so both go off whatever the client holds.
    const auto off = prospero::map_trigger_effects(prospero::triggers_off, prospero::TriggerBlock{});
    input.feedback[nr]->raise(gamepad_feedback_msg_t::make_adaptive_triggers(input.client_index[nr], off.flags, off.type_left,
                                                                             off.type_right, off.left, off.right));
}

void set_triggers(input_raw_t &input, int nr, const prospero::TriggerBlock &block) {
    const int strength = input.knock_percent.load();
    if (input.triggers[nr] == block && input.trigger_strength[nr] == strength) return;
    auto effects = prospero::map_trigger_effects(block, input.triggers[nr], strength);
    if (std::exchange(input.trigger_strength[nr], strength) != strength) {
        if (effects.type_left == prospero::trigger_effect_knock) effects.flags |= prospero::trigger_flag_left;
        if (effects.type_right == prospero::trigger_effect_knock) effects.flags |= prospero::trigger_flag_right;
    }
    input.triggers[nr] = block;
    static constexpr char digits[] = "0123456789abcdef";
    std::string hex;
    for (const uint8_t byte : block) {
        hex += digits[byte >> 4];
        hex += digits[byte & 15];
    }
    BOOST_LOG(debug) << "PS5 virtual pad "sv << nr << " triggers "sv << hex;
    const auto to = input.pass.feedback_slot(nr);
    if (effects.flags && input.feedback[to]) {
        input.feedback[to]->raise(gamepad_feedback_msg_t::make_adaptive_triggers(
            input.client_index[to], effects.flags, effects.type_left, effects.type_right, effects.left, effects.right));
    }
}

// Whether a game is in front, for pads whose profile doesn't reach the console's menus (control/menu_access.hpp): the
// console's running big app is a title the app list shows as a game (titles.cpp), and it has the screen. The home screen,
// an app of the console's, a media app or homebrew such as the settings app or a store count as menus, and so does the
// home screen over a game left running (PS held on another controller). The control center that a short PS opens over a
// game leaves the game the screen (measured on 10.20), so it counts as in front. The running big app is
// sceLncUtilGetAppIdOfRunningBigApp's, the one the keyboard pad's profile goes by (patch 0018); who has the screen,
// ps_title_focused's. A title's kind is read once, when it comes to the front. Should the system not tell who has the
// screen, the running game counts, as before, and the log says so once.
static bool game_in_front() {
    static std::mutex mutex;
    static std::string title;
    static bool game = false;
    char running[16];
    if (ps_title_running(running) <= 0) return false;
    std::lock_guard lock(mutex);
    if (title != running) {
        title = running;
        const auto meta = prospero::read_title_meta("/user", title);
        game = meta && meta->game;
    }
    if (!game) return false;
    const int focused = ps_title_focused();
    static std::once_flag unknown;
    if (focused < 0) std::call_once(unknown, [] { BOOST_LOG(warning) << "PS5 menus: the system doesn't say which app has the screen; a game left open behind the home screen counts as in front"sv; });
    return focused != 0;
}

// Sunshine doesn't know these keys (input/pad_settings.hpp). Read at the start and again whenever the file changes, so a
// change takes effect within seconds, in a running stream too: the knock and vibration
// at once, taking a profile over at the next hold. Logs what changed.
static void load_pad_settings(input_raw_t &input, bool first) {
    auto read = prospero::read_pad_settings(config::parse_config(file_handler::read_file(config::sunshine.config_file.c_str())));
    for (const auto &note : read.notes) BOOST_LOG(warning) << "PS5 input: "sv << note;
    const auto before = std::exchange(input.pad_settings, std::move(read));
    const auto &now = input.pad_settings;
    input.knock_percent = now.knock;
    input.haptics.set_strength(now.haptic_strength);
    input.haptic_percent = now.haptic_strength;
    input.haptics_native = now.native;
    input.haptics_enabled = now.rumble;
    using prospero::HapticMode;
    prospero::haptic_diagnostics.mode(now.native ? HapticMode::native : now.rumble ? HapticMode::rumble : HapticMode::off);
    input.take_over_on = now.take_over;
    if (now.knock != before.knock) BOOST_LOG(info) << "PS5 input: trigger knock "sv << now.knock << '%';
    if (first || now.take_over != before.take_over)
        BOOST_LOG(info) << (now.take_over ? "PS5 input: take_over_at_console on: a stream that only watches as a controller at the "
                                            "console has its profile takes it over with Up+Triangle held 2 s"sv
                                          : "PS5 input: take_over_at_console off: a stream only watches while a controller at the "
                                            "console has its profile"sv);
    // What waits of the waveform was made in the mode and at the strength before: it doesn't go out after the change.
    if (!first && (now.rumble != before.rumble || now.native != before.native || now.haptic_strength != before.haptic_strength)) {
        std::lock_guard lock(input.mutex);
        input.waveform_route.cut();
    }
    if (first || now.rumble != before.rumble || now.native != before.native || now.haptic_strength != before.haptic_strength)
        BOOST_LOG(info) << "PS5 input: vibration "sv << (now.native ? "native"sv : now.rumble ? "rumble"sv : "off"sv) << " at "sv
                        << now.haptic_strength << '%';
}

// button_remap.txt (input/button_remap.hpp, docs/controller-remap.md), poll_pad_output's: looked at every 2 s at most, by
// its write time and size as settings_watch_t does, and read again only when either changed; never per input. Gone, it
// swaps nothing.
class button_remap_file_t {
public:
    // Whether the table changed since the last call.
    bool refresh() {
        const auto now = std::chrono::steady_clock::now();
        if (looked_ && now - checked_ < 2s) return false;
        checked_ = now;
        const bool first = !std::exchange(looked_, true);
        const auto seen = stamp();
        if (!first && seen == seen_) return false;
        seen_ = seen;
        if (!seen) {
            if (!table_.titles.empty()) BOOST_LOG(info) << "PS5 input: button_remap.txt gone, no title swaps buttons"sv;
            table_ = {};
            return !first;
        }
        table_ = read();
        // A broken file must not flood the log on the pad output thread.
        for (size_t i = 0; i < std::min<size_t>(8, table_.notes.size()); ++i)
            BOOST_LOG(warning) << "PS5 input: button_remap.txt "sv << table_.notes[i].substr(0, 192);
        BOOST_LOG(info) << "PS5 input: button_remap.txt read, button swaps for "sv << table_.titles.size() << " title(s)"sv;
        return true;
    }
    const prospero::RemapTable &table() const { return table_; }

private:
    using stamp_t = std::pair<std::filesystem::file_time_type, std::uintmax_t>;
    static std::filesystem::path path() { return prospero::data_location::folder() / "button_remap.txt"; }
    static std::optional<stamp_t> stamp() {
        std::error_code ec;
        const auto written = std::filesystem::last_write_time(path(), ec);
        if (ec) return std::nullopt;
        const auto size = std::filesystem::file_size(path(), ec);
        if (ec) return std::nullopt;
        return stamp_t{written, size};
    }
    static prospero::RemapTable read() {
        std::ifstream file(path(), std::ios::binary);
        std::string text(prospero::remap_file_max + 1, '\0');
        file.read(text.data(), static_cast<std::streamsize>(text.size()));
        text.resize(static_cast<std::size_t>(std::max<std::streamsize>(file.gcount(), 0)));
        const bool cut = text.size() > prospero::remap_file_max;
        if (cut) {
            prospero::RemapTable table;
            table.notes.emplace_back("is longer than 64 KiB, no swaps applied");
            return table;
        }
        return prospero::parse_remap(text);
    }
    std::optional<stamp_t> seen_;
    bool looked_ = false;
    std::chrono::steady_clock::time_point checked_{};
    prospero::RemapTable table_;
};

// Reads what the system wants from each pad at the cadence of Remote Play's own reader and passes on
// changes of the motors, the light bar and the trigger effects. Only titles using the classic two-motor rumble set the motors;
// see docs/re/pad-output.md. Every half second, while pads are open or a slot only watches, it also looks whether a game
// is in front, and which title has the screen for its button swaps (button_remap.txt).
// How often the host checks that the console left its seated devices in their profiles (keep_owners).
constexpr auto owner_check = 100ms;

static void poll_pad_output(std::stop_token stop, input_raw_t *input) {
    std::array<bool, MAX_GAMEPADS> failed{};
    auto next_owner_check = std::chrono::steady_clock::now();
    auto next_stream_check = next_owner_check;
    bool any_pad = false;
    button_remap_file_t remap_file;
    std::string remap_title;   // the title the swaps were last chosen for, empty for the system's screens
    bool remap_due = true;     // the file changed (or nothing was chosen yet): choose again at the next look
    for (unsigned tick = 0; !stop.stop_requested(); ++tick) {
        std::optional<bool> front;
        // The swaps for the title on the screen, chosen here and not per input. While the console can't say who has the
        // screen (-1), the last ones stay.
        std::optional<prospero::ButtonSwaps> swaps;
        if (any_pad && tick % 50 == 0) {
            front = game_in_front();
            if (remap_file.refresh()) remap_due = true;
            char title[16];
            if (const int shown = ps_title_on_screen(title); shown >= 0) {
                std::string now_title = shown > 0 ? std::string(title) : std::string();
                if (remap_due || now_title != remap_title) {
                    remap_due = false;
                    remap_title = std::move(now_title);
                    swaps = remap_file.table().of(remap_title);
                }
            }
        }
        const auto rumble = input->haptics.tick();
        const auto now_ms = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
        if (input->settings_watch.changed()) load_pad_settings(*input, false);
        // The running streams' devices, once a second, asked of Sunshine before input.mutex as seat_facts does: a device's
        // own keyboard and mouse without a controller go once its stream ended (close_kbm_of_ended_streams).
        std::optional<std::vector<std::string>> streaming;
        if (const auto now = std::chrono::steady_clock::now(); now >= next_stream_check) {
            next_stream_check = now + 1s;
            streaming.emplace();
            for (const auto &session : rtsp_stream::session_infos()) streaming->push_back(session.client_cert);
        }
        {
            std::lock_guard lock(input->mutex);
            if (streaming) {
                close_kbm_of_ended_streams(*input, *streaming);
                input->streaming = *streaming;  // passing the controller: the holder's device still streams (pass_tick)
                input->streaming_known = true;
            }
            if (front) input->game_in_front = *front;
            if (swaps && !(*swaps == input->button_swaps)) {
                input->button_swaps = *swaps;
                BOOST_LOG(info) << "PS5 input: button swaps "sv << swaps->describe() << " ("sv
                                << (remap_title.empty() ? "the system's screen"sv : std::string_view(remap_title)) << ')';
            }
            // A slot that only watches counts too: its device may ask for the controller of one at the console, which needs
            // to know whether a game is in front (pass_ask) while the host has no pad on the console at all.
            any_pad = std::any_of(input->pads.begin(), input->pads.end(), [](const ps_pad *pad) { return pad != nullptr; }) ||
                      std::any_of(input->spectating.begin(), input->spectating.end(), [](bool watches) { return watches; });
            if (!any_pad && !input->button_swaps.empty()) {
                input->button_swaps = {};
                remap_due = true;
            }
            check_seat_switches(*input);
            pass_tick(*input);
            release_keyboard_ps(*input);
            type_texts(*input);
            if (const auto now = std::chrono::steady_clock::now(); now >= next_owner_check) {
                next_owner_check = now + owner_check;
                keep_owners(*input);
                sign_out_due(*input);
            }
            take_over_tick(*input);
            give_way(*input);
            close_welcome(*input);
            for (int nr = 0; nr < MAX_GAMEPADS; ++nr) {
                if (!input->pads[nr]) {
                    failed[nr] = false;
                    continue;
                }
                ps_pad_output output{};
                if (const int rc = ps_pad_read_output(input->pads[nr], &output); rc) {
                    if (!failed[nr]) BOOST_LOG(warning) << "PS5 virtual pad "sv << nr << " output read failed: "sv << rc;
                    failed[nr] = true;
                    continue;
                }
                // The channel is the console's, one for all players: only the host's pad feels it, so a guest doesn't feel the host's
                // shots. A game's classic rumble is each pad's own, as before. Both go to whoever drives the pad (set_motors). A
                // client that plays the waveform gets the channel that way (poll_haptics), not also as rumble.
                const bool channel_as_rumble = input->roles.is_host(nr) && !plays_waveform(*input, input->pass.feedback_slot(nr));
                const auto from_channel = channel_as_rumble ? rumble : std::array<uint8_t, 2>{0, 0};
                const auto motors = input->motor_choice[nr].choose({output.motors[0], output.motors[1]}, from_channel, now_ms);
                set_motors(*input, nr, motors[0], motors[1]);
                set_color(*input, nr, output.color[0], output.color[1], output.color[2]);
                prospero::TriggerBlock triggers;
                std::memcpy(triggers.data(), output.triggers, sizeof output.triggers);
                set_triggers(*input, nr, prospero::physical_effects(input->button_swaps, triggers));
                // Field 6, the mode the game set with scePadSetVibrationMode: whether it drives the haptics or the classic motors.
                if (input->vibration_mode[nr] != output.values[0]) {
                    input->vibration_mode[nr] = output.values[0];
                    BOOST_LOG(debug) << "PS5 virtual pad "sv << nr << " vibration mode "sv << output.values[0] << ", fields 7 to 12 "sv
                                     << output.values[1] << ',' << output.values[2] << ',' << output.values[3] << ','
                                     << output.values[4] << ',' << output.values[5] << ',' << output.flag_b;
                }
            }
        }
        std::this_thread::sleep_for(10ms);
    }
}

// While this file exists the channel stays closed, whatever sunshine.conf says: the host died with it open, or a call into it
// faulted. The app and the web page clear it (HAPTICS CLEAR, input/haptic_block.hpp), or delete it to try again.
static std::filesystem::path haptic_blocked() { return appdata() / "haptic_blocked"; }
// Exists from before the channel opens until it has run for a while. Found at the start, it means the host died with the channel
// open: then the channel gets blocked, so that one bad try can't break every stream that follows.
static std::filesystem::path haptic_attempt() { return appdata() / "haptic_attempt"; }

namespace {
struct haptic_open_call {
    ps_capture *session;
    const uint32_t *words;
};
int haptic_open_step(void *argument) {
    auto *call = static_cast<haptic_open_call *>(argument);
    return ps_capture_haptic_open(call->session, call->words, 0);
}
struct haptic_read_call {
    ps_capture *session;
    void *destination;
    std::size_t capacity;
    uint8_t *header;
};
int haptic_read_step(void *argument) {
    auto *call = static_cast<haptic_read_call *>(argument);
    return ps_capture_haptic_read(call->session, call->destination, call->capacity, call->header);
}
}

// Reads the haptic channel during a stream and hands its level to poll_pad_output as rumble. Games made for the PS5 send their
// vibration only this way; Moonlight has no channel for it, but it has the two motors. See docs/re/haptics.md. With
// haptic_mode = native, a client that plays the DualSense waveform gets the samples themselves (input/haptic_pcm.hpp).
static void poll_haptics(std::stop_token stop, input_raw_t *input) {
    using prospero::HapticState;
    auto &diagnostics = prospero::haptic_diagnostics;
    const auto shutdown_event = mail::man->event<bool>(mail::shutdown);
    std::shared_ptr<prospero::SharedCapture> shared;
    unsigned generation = 0;
    bool open = false, faulted = false, attempt_open = false, told_blocked = false;
    std::vector<uint8_t> packet(0x10000);
    alignas(16) uint8_t header[0x400];  // only 0x18 are known; room in case the call writes more
    prospero::HapticSplitter splitter;
    std::array<int16_t, prospero::kHapticFrames * 2> pcm{};
    int waveform_to = -1;  // the slot the waveform went to last, for the log
    struct {
        unsigned packets = 0, sound = 0;
        float peak = 0;
        std::chrono::steady_clock::time_point since{};
    } heard;
    auto opened_at = std::chrono::steady_clock::now();
    std::error_code attempt_ec;
    if (std::filesystem::exists(haptic_attempt(), attempt_ec)) {
        BOOST_LOG(warning) << "PS5 haptics: the host stopped during the last try, the channel stays closed until "sv
                           << haptic_blocked().string()
                           << " is cleared (the app's Settings > Vibration, or the web page) or deleted"sv;
        prospero::haptic_block::write(haptic_blocked(), prospero::haptic_block::Reason::stopped);
        std::filesystem::remove(haptic_attempt(), attempt_ec);
        told_blocked = true;
    }
    const auto attempt_over = [&] {
        if (!attempt_open) return;
        std::error_code ec;
        std::filesystem::remove(haptic_attempt(), ec);
        attempt_open = false;
    };
    prospero::HapticRetry retry;
    ps_haptic_fault fault{};
    const auto try_open = [&](ps_capture *s) -> int {
        if (generation != shared->generation()) return PS_CAPTURE_ERROR;
        // Audio's first block (size, kind, purpose, encoder, resource id) with encoder 2, the one that opens on 9.60.
        constexpr uint32_t words[4] = {0, 2, 2, PS_CAPTURE_HAPTIC_RESOURCE};
        haptic_open_call call{s, words};
        const int rc = ps_haptic_guarded(haptic_open_step, &call, &fault);
        // After a fault the channel is forgotten without calling into it, a lock in there may still be held.
        if (rc == PS_HAPTIC_FAULT)
            ps_capture_haptic_abandon(s);
        else if (rc)
            BOOST_LOG(warning) << "PS5 haptics: open failed: "sv << util::hex(rc).to_string_view();
        return rc;
    };
    // A call into the channel faulted: closed for good, here and, through haptic_blocked, for the hosts that follow.
    const auto block = [&](std::string_view call) {
        BOOST_LOG(warning) << "PS5 haptics: "sv << call << " faulted, signal "sv << fault.signal << " at "sv
                           << util::hex(fault.instruction).to_string_view() << ", address "sv
                           << util::hex(fault.address).to_string_view() << "; the channel stays closed until "sv
                           << haptic_blocked().string()
                           << " is cleared (the app's Settings > Vibration, or the web page) and the host restarts"sv;
        prospero::haptic_block::write(haptic_blocked(), prospero::haptic_block::Reason::fault);
        told_blocked = true;
        open = false;
        shared.reset();
        faulted = true;
        prospero::haptic_block::faulted = true;
        diagnostics.state(HapticState::blocked);
        attempt_over();
    };
    const auto release = [&] {
        if (open && shared) shared->exclusive([&](ps_capture *s) { return generation == shared->generation() ? ps_capture_haptic_close(s) : 0; });
        open = false;
        shared.reset();
    };

    while (!stop.stop_requested()) {
        bool pad = false;  // the host's: only its pad gets the rumble (poll_pad_output)
        {
            std::lock_guard lock(input->mutex);
            for (int nr = 0; nr < MAX_GAMEPADS; ++nr) pad = pad || (input->pads[nr] && input->roles.is_host(nr));
        }
        std::error_code ec;
        // A stopping host lets go of the channel first, while its session is whole, and doesn't keep that session open for later.
        const bool stopping = shutdown_event->peek();
        if (stopping && open) BOOST_LOG(info) << "PS5 haptics: closing the channel, the host is stopping"sv;
        const bool blocked = !open && std::filesystem::exists(haptic_blocked(), ec);
        if (!blocked) told_blocked = false;
        if (blocked && pad && input->haptics_enabled && !told_blocked) {
            BOOST_LOG(warning) << "PS5 haptics: "sv << haptic_blocked().string()
                               << " is there, the channel stays closed; clear it in the app (Settings > Vibration) or on the "
                                  "web page to try again"sv;
            told_blocked = true;
        }
        if (stopping || !pad || !input->haptics_enabled || blocked) {
            diagnostics.state(blocked || faulted ? HapticState::blocked : HapticState::idle);
            release();
            attempt_over();
            retry.reset();
            std::this_thread::sleep_for(500ms);
            continue;
        }
        if (!open) {
            if (faulted) {
                diagnostics.state(HapticState::blocked);
                std::this_thread::sleep_for(500ms);
                continue;
            }
            shared = prospero::SharedCapture::attach();
            if (!shared) {
                diagnostics.state(HapticState::waiting);
                std::this_thread::sleep_for(200ms);
                continue;
            }
            generation = shared->generation();
            if (!retry.may_open(shared.get(), generation, std::chrono::steady_clock::now())) {
                diagnostics.state(retry.exhausted() ? HapticState::unavailable : HapticState::waiting);
                shared.reset();  // not held while waiting: the last to let go closes the session
                std::this_thread::sleep_for(200ms);
                continue;
            }
            diagnostics.state(HapticState::waiting);
            std::ofstream(haptic_attempt()).flush();
            attempt_open = true;
            const int opened = shared->exclusive(try_open);
            if (opened == PS_HAPTIC_FAULT) {
                block("open");
                continue;
            }
            open = opened == 0;
            if (!open) {
                retry.failed(std::chrono::steady_clock::now());
                if (retry.exhausted())
                    BOOST_LOG(warning) << "PS5 haptics: the channel didn't open, no more tries until the capture reopens or the next stream"sv;
                shared.reset();
                attempt_over();
                continue;
            }
            retry.opened();
            BOOST_LOG(info) << "PS5 haptics: channel open"sv;
            opened_at = std::chrono::steady_clock::now();
        }
        if (generation != shared->generation()) {
            diagnostics.state(HapticState::waiting);
            open = false;
            shared.reset();
            attempt_over();  // the reopen closed the channel: a host that stops now didn't die with it open
            continue;
        }
        const int rc = shared->with_session([&](ps_capture *s) {
            haptic_read_call call{s, packet.data(), packet.size(), header};
            return ps_haptic_guarded(haptic_read_step, &call, &fault);
        });
        if (rc == PS_HAPTIC_FAULT) {
            shared->exclusive([](ps_capture *s) {
                ps_capture_haptic_abandon(s);
                return 0;
            });
            block("read");
            continue;
        }
        if (attempt_open && std::chrono::steady_clock::now() - opened_at >= 5s) attempt_over();
        if (rc < 0) {
            BOOST_LOG(warning) << "PS5 haptics: read failed: "sv << rc;
            diagnostics.state(HapticState::unavailable);
            release();
            attempt_over();
            std::this_thread::sleep_for(1s);
            continue;
        }
        if (rc > 0) {
            const auto frames = std::min(prospero::kHapticFrames, static_cast<std::size_t>(rc) / (2 * sizeof(float)));
            const auto *samples = reinterpret_cast<const float *>(packet.data());
            const auto captured = std::chrono::steady_clock::now();
            input->haptics.feed(splitter.process(samples, frames));
            int to = -1;
            {
                // Under the lock, as a change of the strength or the mode, a pass or a pad that goes cuts the route under it:
                // a packet made before such a change can't go out after it.
                std::lock_guard lock(input->mutex);
                prospero::haptic_pcm::Route route;
                for (int nr = 0; nr < MAX_GAMEPADS && !route.to; ++nr) {
                    const int slot = input->pass.feedback_slot(nr);
                    if (input->pads[nr] && input->roles.is_host(nr) && plays_waveform(*input, slot))
                        route = {input->waveform[slot], input->client_index[slot], slot, nr};
                }
                to = route.slot;
                input->waveform_route.route(std::move(route));
                if (to >= 0) {
                    prospero::haptic_pcm::to_pcm16(samples, frames, input->haptic_percent, pcm.data());
                    input->waveform_route.push(pcm.data(), frames, captured);
                }
            }
            if (to != waveform_to) {
                if (to >= 0) BOOST_LOG(info) << "PS5 haptics: the waveform goes to pad "sv << to << "'s client"sv;
                else BOOST_LOG(info) << "PS5 haptics: no client plays the waveform, the channel goes as rumble"sv;
                waveform_to = to;
            }
            // What the channel carries, every 5 s at debug: whether a game drives it at all, or only the classic motors. A
            // window starts with its first packet, so the first one and one after a pause count only what they say.
            if (!heard.packets) heard.since = captured;
            ++heard.packets;
            float peak = 0;
            for (std::size_t i = 0; i < frames * 2; ++i) peak = std::max(peak, std::isfinite(samples[i]) ? std::fabs(samples[i]) : 0.0f);
            if (diagnostics.captured(to >= 0, peak, captured)) ++heard.sound;
            heard.peak = std::max(heard.peak, peak);
            if (captured - heard.since >= 5s) {
                const auto secs = std::chrono::duration_cast<std::chrono::milliseconds>(captured - heard.since).count() / 1000.0;
                BOOST_LOG(debug) << "PS5 haptics: "sv << heard.packets << " packets in "sv << secs << " s, "sv << heard.sound
                                 << " with sound, peak "sv << heard.peak << (to >= 0 ? ", as the waveform"sv : ", as rumble"sv);
                heard = {};
            }
        } else {
            std::this_thread::sleep_for(2ms);
        }
    }
    release();
    attempt_over();
    diagnostics.state(HapticState::idle);
}

// The system bus stays busy for a while after the host removes devices. The login manager still decides about a new
// device a few ms after it arrives, but this process learns of it later, and a bind that comes after that decision leaves
// the console's question up. Seen once on 10.20 (2026-11-07): a keyboard pad added 50 ms after its client's pad, keyboard
// and mouse went lost by a millisecond. That was 1 of 48 adds so soon after a removal, and none of about 210 others lost.
// So a device to be seated in a profile is added only bus_settle after the host's last removal; keep_owners covers the
// rest.
constexpr auto bus_settle = 250ms;
static std::atomic<std::chrono::steady_clock::rep> last_removal{0};  // steady_clock ticks; 0 while nothing was removed

std::mutex seat_mutex;
std::atomic<int> controller_table_told{-1};

void removed_device() {
    last_removal = std::chrono::steady_clock::now().time_since_epoch().count();
}

void settle_bus() {
    const auto last = last_removal.load();
    if (!last) return;
    const auto since = std::chrono::steady_clock::now() -
                       std::chrono::steady_clock::time_point(std::chrono::steady_clock::duration(last));
    if (since < bus_settle) std::this_thread::sleep_for(bus_settle - since);
}

// The platform's input, for the control socket's thread (profiles_changed). input() sets it and freeInput clears it
// before anything goes; taken before input.mutex, never after.
std::mutex live_input_mutex;
input_raw_t *live_input = nullptr;


void freeInput(input_raw_t *input) {
    if (!input) return;
    {
        std::lock_guard live(live_input_mutex);
        if (live_input == input) live_input = nullptr;
    }
    input->haptic_thread.request_stop();
    if (input->haptic_thread.joinable()) input->haptic_thread.join();
    input->output_thread.request_stop();
    if (input->output_thread.joinable()) input->output_thread.join();
    for (auto *&pad : input->pads) {
        ps_pad_close(pad);
        pad = nullptr;
    }
    prospero::pad_test::board().clear_all();
    // The profiles it signed in go with it, also those still in their grace (prospero::sign_out decides; no pad is left).
    // If the console doesn't say which one is in front, they all stay: signing out the one someone plays as is worse than
    // leaving one signed in.
    // Those kept as they were in front stay signed in, as they would without the host.
    if (!input->host_profiles.signed_in.empty()) {
        uint32_t front = 0;
        const bool known = ps_profile_foreground(&front) == 0;
        if (!known) BOOST_LOG(warning) << "PS5 input: the console didn't say which profile is in front; the host's profiles stay signed in"sv;
        for (const uint32_t user : input->host_profiles.signed_in) {
            const prospero::SignOutFacts facts{true, false,
                                               !known ? prospero::Answer::unknown : front == user ? prospero::Answer::yes : prospero::Answer::no,
                                               prospero::Answer::no, launched_open(*input, user)};
            if (prospero::sign_out(facts) == prospero::SignOut::now) ps_profile_sign_out(user);
        }
        note_credential_restore();
    }
    close_keyboard_mouse(*input);
    delete input;
}

input_t input() {
    auto *raw = new input_raw_t;
    raw->user = ps_pad_default_user();
    // Not the user's id: this log goes into the report people post (app/src/psapp/diag.cpp).
    BOOST_LOG(info) << (raw->user ? "PS5 input: virtual pads ready"sv : "PS5 input: no user for virtual pads"sv);
    // What seats a pad in its profile is set up now, so that the first pad's bind is as quick as every later one
    // (ps_profile_bind_ready). Should it not come up yet, add_pad tries again before it adds a pad, and until then only the
    // host's controller of a device that can choose freely or isn't set yet joins, unbound (prospero::unbound_ok). Said in
    // sunshine.log and host_diag.log, which the app's diagnostic report reads: a firmware where it never comes up shows there.
    const bool bind_ready = ps_profile_bind_ready() == 0;
    BOOST_LOG(info)
        << (bind_ready
                ? "PS5 input: libSceMbus is up, pads are seated in their profiles"sv
                : "PS5 input: libSceMbus isn't up; no pad is seated in a profile until it is (tried again before each pad)"sv);
    ps_diag_log("ProsperoSunshine: host profile_bind=%s\n", bind_ready ? "ready" : "down");
    // The console's controller table (profile_seat.h): where it can be read, a profile with a controller at the console on
    // it is in use and one signed in there without one is free; where it can't, a profile someone else signed in counts as
    // in use, as before. unsupported: its call didn't match on this firmware, or its code couldn't be copied for the check
    // five times, for the rest of the process. retrying: that copy failed, it is tried again once a second at the next
    // reads. down: libSceMbus isn't up yet; it is checked when it comes up.
    tell_controller_table(true);
    // The app's "PS for all players" (off by default). Sunshine doesn't know the key and leaves it alone.
    const auto settings = config::parse_config(file_handler::read_file(config::sunshine.config_file.c_str()));
    const auto all = settings.find("ps_button_all_players");
    raw->ps_all_players = all != settings.end() && all->second == "1";
    BOOST_LOG(info) << (raw->ps_all_players ? "PS5 input: every player can press PS and Create"sv
                                            : "PS5 input: only the host can press PS and Create"sv);
    // No profile names or ids: this log goes into the report people post.
    if (const auto menus = prospero::read_menu_profiles(prospero::data_location::folder() / "menu_profiles.txt"))
        BOOST_LOG(info) << "PS5 input: the console's menus are for "sv << menus->users.size()
                        << " profile(s); on a device with profiles of its own, that decides PS and Create"sv;
    raw->game_in_front = game_in_front();
    load_pad_settings(*raw, true);
    take_over_at_start();
    raw->output_thread = std::jthread(poll_pad_output, raw);
    raw->haptic_thread = std::jthread(poll_haptics, raw);
    {
        std::lock_guard live(live_input_mutex);
        live_input = raw;
    }
    return input_t{raw};
}

// Sunshine keeps one of these per stream session, and keeps it for a reconnect like its pads. The keyboard and mouse
// go when the last one does, so the console doesn't list them (nor games show their prompts) once nobody streams.
class client_session: public client_input_t {
public:
    explicit client_session(input_raw_t *input): input_(input) {
        std::lock_guard lock(input_->mutex);
        ++input_->sessions;
    }

    ~client_session() override {
        std::lock_guard lock(input_->mutex);
        if (--input_->sessions == 0) {
            close_keyboard_mouse(*input_);
            input_->ps_chords.clear();
            input_->ps_hint_told.clear();
        }
    }

private:
    input_raw_t *input_;
};

std::unique_ptr<client_input_t> allocate_client_input_context(input_t &input) {
    return std::make_unique<client_session>(input.get());
}

}
