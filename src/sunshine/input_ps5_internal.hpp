// SPDX-License-Identifier: GPL-3.0-only
// What the PS5 input files (input_ps5.cpp, input_seats_ps5.cpp, input_pads_ps5.cpp, input_kbm_ps5.cpp) share: the
// input object, and the functions one of them defines and another calls. Nothing else includes it.
#pragma once

#include "control/device_profiles.hpp"
#include "control/menu_access.hpp"
#include "input/button_remap.hpp"
#include "input/gamepad_map.hpp"
#include "input/haptic_pcm.hpp"
#include "input/keyboard_map.hpp"
#include "input/orientation.hpp"
#include "input/pad_release.hpp"
#include "input/pad_roles.hpp"
#include "input/pad_settings.hpp"
#include "input/pad_test.hpp"
#include "input/pad_touch.hpp"
#include "input/pass_control.hpp"
#include "input/profile_rules.hpp"
#include "input/take_over.hpp"
#include "input/text_typist.hpp"
#include "platform/ps5/haptic_envelope.hpp"
#include "platform/ps5/kbm.h"
#include "platform/ps5/pad.h"
#include "src/config.h"
#include "src/platform/common.h"
#include <array>
#include <atomic>
#include <chrono>
#include <cstdint>
#include <filesystem>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <set>
#include <string>
#include <system_error>
#include <thread>
#include <utility>
#include <vector>

using namespace std::literals;

namespace platf {

// Input: one native virtual DualSense per Moonlight gamepad slot, and one keyboard and one mouse shared by all clients.
// A keyboard and a mouse on the console, with what they hold. The shared ones serve the devices that can choose any
// profile, as the console's own. A device with its own profiles gets its own, seated in the profile it plays as
// (kbm_for_input). Added on first use, removed when their device's last controller leaves or no session is left.
struct kbm_t {
    std::string owner;  // the device's certificate; empty for the shared ones
    uint32_t user = 0;  // the profile they are seated in; 0 for the shared ones
    bool sign_in = false;  // user isn't signed in yet: kbm_sign_in does it right before the first of them is added
    ps_keyboard *keyboard = nullptr;
    ps_mouse *mouse = nullptr;
    uint64_t keyboard_bus = 0, mouse_bus = 0;  // the bus ids they were seated by; 0 for the shared ones
    bool keyboard_failed = false, mouse_failed = false;
    // Late twice (prospero::LateGuard): off until its device's controller is seated again or a second has passed.
    prospero::LateGuard keyboard_late, mouse_late;
    prospero::KeyboardState keys;
    prospero::TextTypist text;  // a text from its client's on-screen keyboard, typed by type_texts
    bool text_cut = false;  // the text being typed lost its end, which the log said once
    uint8_t mouse_buttons = 0;
    prospero::WheelSteps wheel, tilt;
    std::chrono::steady_clock::time_point key_down_at, button_down_at;
    std::optional<std::pair<float, float>> pointer;  // the last absolute position, for abs_mouse
};

// Whether sunshine.conf changed since the last look, looked at no more often than every 2 s: the pads' settings
// (input/pad_settings.hpp) take effect within seconds of saving, in a running stream too.
// The size counts as well as the write time. Once in 17 saves over FTP (which truncates the file, then writes it) the host
// kept the settings of a half-written file until the next save: the look came while the upload was still writing, and the
// finished file showed the same write time, most likely because the console keeps it in whole seconds.
class settings_watch_t {
public:
    bool changed() {
        const auto now = std::chrono::steady_clock::now();
        if (now - checked_ < 2s) return false;
        checked_ = now;
        const auto seen = stamp();
        if (!seen || *seen == seen_) return false;
        seen_ = *seen;
        return true;
    }

private:
    using stamp_t = std::pair<std::filesystem::file_time_type, std::uintmax_t>;
    static std::optional<stamp_t> stamp() {
        std::error_code ec;
        const auto written = std::filesystem::last_write_time(config::sunshine.config_file, ec);
        if (ec) return std::nullopt;
        const auto size = std::filesystem::file_size(config::sunshine.config_file, ec);
        if (ec) return std::nullopt;
        return stamp_t{written, size};
    }
    stamp_t seen_ = stamp().value_or(stamp_t{});
    std::chrono::steady_clock::time_point checked_ = std::chrono::steady_clock::now();
};

static_assert(MAX_GAMEPADS <= prospero::pad_test::slots, "the controller tester keeps a slot per gamepad");

struct input_raw_t {
    std::mutex mutex;
    std::array<ps_pad *, MAX_GAMEPADS> pads{};
    // A guest's slot whose pad isn't open yet: it opens on the controller's first use (wakes_pad, GitHub issue 26).
    std::array<bool, MAX_GAMEPADS> waiting{};
    // A waiting pad of a device that may only watch: it has no profile to play as (none, or all taken, or the one it
    // played as was taken away). It holds no role; a press tries again, at most once a second, and the console says why
    // it doesn't join at most once every switch_cooldown.
    std::array<bool, MAX_GAMEPADS> spectating{};
    std::array<std::chrono::steady_clock::time_point, MAX_GAMEPADS> watch_tried{}, watch_told{};
    // A waiting pad that was taken off the console from the web page (release_pads): it is added again at its next use.
    std::array<bool, MAX_GAMEPADS> released{};
    // Which state of its client adds a released pad again (input/pad_release.hpp): a new press, not the next packet of
    // one that was held while it was taken off.
    std::array<prospero::ReleaseGate, MAX_GAMEPADS> release_gate{};
    // When each slot's client last pressed or moved something (wakes_pad), for the web page's Players view; unset while it
    // never did.
    std::array<std::chrono::steady_clock::time_point, MAX_GAMEPADS> last_used{};
    // Since when the console's bus gives a seated pad to nobody (keep_owners), and whether the log said so.
    std::array<std::chrono::steady_clock::time_point, MAX_GAMEPADS> unseated_since{};
    std::array<bool, MAX_GAMEPADS> unseated_told{};
    std::array<bool, MAX_GAMEPADS> active{};  // last state had something pressed or deflected
    std::array<bool, MAX_GAMEPADS> back{};    // Select is down
    std::array<bool, MAX_GAMEPADS> ps_held{}; // a guest's PS or Create press that was held back, logged once per press
    std::array<std::chrono::steady_clock::time_point, MAX_GAMEPADS> back_since{};
    // A controller without a touchpad clicks it with Select and Start together (gamepad_map.hpp, TouchpadCombo).
    std::array<bool, MAX_GAMEPADS> touch_combo{};
    std::array<prospero::TouchpadCombo, MAX_GAMEPADS> combo{};
    std::array<feedback_queue_t, MAX_GAMEPADS> feedback{};
    std::array<uint8_t, MAX_GAMEPADS> client_index{};
    // Whether each slot's client plays the DualSense waveform (input/haptic_pcm.hpp, plays): its controller said so in the
    // arrival of the stream the slot is bound to now (capability 0x8000), and that stream's session, which asked for it
    // (feature 0x04), has Waveforms. Both change with the feedback queue, under this lock.
    std::array<bool, MAX_GAMEPADS> waveform_controller{};
    std::array<std::shared_ptr<prospero::haptic_pcm::Waveforms>, MAX_GAMEPADS> waveform{};
    prospero::haptic_pcm::Router waveform_route;  // where the channel's waveform goes now (poll_haptics)
    std::array<std::array<uint8_t, 2>, MAX_GAMEPADS> motors{};
    std::array<std::array<uint8_t, 3>, MAX_GAMEPADS> colors{};
    std::array<prospero::TriggerBlock, MAX_GAMEPADS> triggers{};
    std::array<int, MAX_GAMEPADS> trigger_strength{};
    std::array<uint32_t, MAX_GAMEPADS> vibration_mode{};  // output field 6 as last logged (docs/re/pad-output.md)
    std::array<prospero::PadTouch, MAX_GAMEPADS> touch{};
    // Follows the virtual pad, including when a guest drives it. Reset with the pad's motion block.
    struct pad_motion_t {
        prospero::Orientation filter;
        std::chrono::steady_clock::time_point log_start{}, last_sample{};
        unsigned accel_samples = 0, gyro_samples = 0;
    };
    std::array<pad_motion_t, MAX_GAMEPADS> motion{};
    kbm_t shared;                             // removed when no session is left (client_session)
    std::vector<std::pair<uint64_t, int>> owner_fixes;  // keep_owners: times each bus id was seated back
    // Profiles the host signed in whose last controller left: signed out once their time comes (sign_out_due).
    struct pending_sign_out_t {
        uint32_t user;
        std::chrono::steady_clock::time_point at;
        bool told;  // the log said it waits
        int tries = 0;  // sign-outs that failed
    };
    std::vector<pending_sign_out_t> sign_out_at;
    // The console's welcome screen over a game the host started for a profile it signed in (close_welcome): for each pad,
    // the profile it sits in, since when, and whether that seating was looked at already; the pad pressing X until when.
    struct pad_welcome_t {
        uint32_t seat = 0;
        std::chrono::steady_clock::time_point since{};
        bool done = false;
    };
    std::array<pad_welcome_t, MAX_GAMEPADS> welcome{};
    int welcome_pressed = -1;
    std::chrono::steady_clock::time_point welcome_release{}, welcome_check{};
    // The title the host last started for each profile it signed in (sign_in_for_launch, note_launch): while it is open,
    // the profile isn't signed out (prospero::sign_out).
    std::vector<std::pair<uint32_t, std::string>> launched;
    // Of those, the ones for a profile someone signed in at the console (sign_in_for_launch, joined as it is): when the
    // game started, and whether close_welcome saw it open, so that it forgets them once the game is closed again, or
    // after prospero::welcome_window when it never was; and when it last looked (once a second).
    struct console_launch_t {
        uint32_t user = 0;
        std::chrono::steady_clock::time_point at{};
        bool seen_open = false;
    };
    std::vector<console_launch_t> console_launches;
    std::chrono::steady_clock::time_point launched_checked{};
    std::vector<std::unique_ptr<kbm_t>> own;  // one per device with its own profiles that used them
    int sessions = 0;
    uint32_t user = 0;
    // Profiles (device_profiles.hpp): the paired device each pad belongs to, by its certificate, and the profile the host
    // seated it in (0 while it has none). picked: the profile its stream was started for, the "PS5 Screen" card picked in
    // Moonlight (0 for a stream started from a game or the plain "PS5 Screen"), and whether that profile was in use when
    // the pad asked for it: its stream only watches from then on (prospero::join_plan, add_pad). switched: the profile its
    // player switched to in this stream (0 if none), where it goes back when it is added again. A pad added for the
    // console's user without libSceMbus (prospero::unbound_ok) has no seat: it sits in no profile of the host's.
    std::array<std::string, MAX_GAMEPADS> owner{};
    std::array<uint32_t, MAX_GAMEPADS> seat{};
    std::array<uint32_t, MAX_GAMEPADS> picked{};
    std::array<bool, MAX_GAMEPADS> card_in_use{};
    std::array<uint32_t, MAX_GAMEPADS> switched{};
    // Since when a pad holds the switch (L1+L2+R1+R2, or the keyboard pad's Ctrl+Backspace), and whether it switched already.
    std::array<std::chrono::steady_clock::time_point, MAX_GAMEPADS> switch_since{};
    std::array<bool, MAX_GAMEPADS> switch_done{};
    std::array<prospero::SwitchBudget, MAX_GAMEPADS> switch_budget{};  // a round of switches, then switch_cooldown
    // The profiles this host signed in: it signs each out again once none of its pads sits in it (release_profile), so
    // the console's four sessions don't fill up with players who left, except those in front then (prospero::HostProfiles).
    prospero::HostProfiles host_profiles;
    std::chrono::steady_clock::time_point kept_checked;  // forget_signed_out
    // The console's menus (control/menu_access.hpp): what decides each pad's PS and Create, looked up at most once a second
    // and anew when it opens or switches profile; whether its input waits, as no game is in front and its profile doesn't
    // reach the menus; and when its player was last told so.
    std::array<prospero::MenuAccess, MAX_GAMEPADS> menu_access{};
    std::array<std::chrono::steady_clock::time_point, MAX_GAMEPADS> menu_checked{}, held_told{};
    std::array<bool, MAX_GAMEPADS> held_back{};
    // Windows+Esc on the keys of a device that has a controller is that controller's PS (keyboard_map.hpp, PsChord): each
    // pad's last state from its client, so that PS goes down and up on top of what it holds, and whether a key holds PS on
    // it; per device (by its certificate) the chord and the pad its PS went down on, -1 for none.
    std::array<gamepad_state_t, MAX_GAMEPADS> last_state{};
    std::array<bool, MAX_GAMEPADS> keyboard_ps{};
    // Windows+Shift+Esc: its PS stays down until then at least, and whether Esc already came up (poll_pad_output lets go).
    std::array<std::chrono::steady_clock::time_point, MAX_GAMEPADS> keyboard_ps_until{};
    std::array<bool, MAX_GAMEPADS> keyboard_ps_up{};
    std::map<std::string, std::pair<prospero::PsChord, int>> ps_chords;
    // The devices told how to press PS from the keyboard (hint_ps_keys), once while streams go on.
    std::set<std::string> ps_hint_told;
    bool game_in_front = true;  // refreshed every half second by poll_pad_output
    // The swaps button_remap.txt names for the title on the screen (input/button_remap.hpp, docs/controller-remap.md), none on
    // the system's screens: poll_pad_output sets them every half second, apply_gamepad and the passed controller apply them.
    prospero::ButtonSwaps button_swaps;
    bool ps_all_players = false;  // ps_button_all_players: every pad may press PS and Create, not only the host's
    std::atomic_int knock_percent{100};  // trigger_knock_strength
    prospero::PadSettings pad_settings;  // as last read, by input() and then poll_pad_output only
    settings_watch_t settings_watch;     // poll_pad_output's, made before the first read so no change is missed
    prospero::PadRoles<MAX_GAMEPADS> roles;  // who is the host: a paired device, not a slot (GitHub issue 15)
    std::jthread output_thread;
    std::jthread haptic_thread;
    prospero::HapticEnvelope haptics;
    std::atomic_bool haptics_enabled{false};  // haptic_mode = rumble or native
    std::atomic_bool haptics_native{false};   // haptic_mode = native
    std::atomic_int haptic_percent{100};      // haptic_strength, for the waveform
    std::array<prospero::MotorChoice, MAX_GAMEPADS> motor_choice{};
    // Passing the controller (input/pass_control.hpp, input_pass_ps5.cpp): the request or turn; per slot, whether its
    // client has to let go before its input goes on (who got the controller at a handover), and whether it was taken off
    // the console from the web page since it last joined (it may not ask until then); whether the guest's input waits as
    // no game is in front, when it was told so, and when the holder was last looked at.
    prospero::PassControl<MAX_GAMEPADS> pass;
    std::array<bool, MAX_GAMEPADS> pass_gate{}, pass_barred{};
    bool pass_waits = false;
    // The profile the holder's controller plays as, the one in front when the request came (0 while idle): SEATS' pass
    // line, and where the guest's keyboard and mouse don't go.
    uint32_t pass_as = 0;
    std::chrono::steady_clock::time_point pass_waits_told{}, pass_checked{};
    // The running streams' certificates, as poll_pad_output reads them once a second (streaming_known once it did): whether
    // the holder's device still streams.
    std::vector<std::string> streaming;
    bool streaming_known = false;
    int pass_left_looks = 0;  // the holder's device seen not streaming at that many looks in a row (pass_tick)
    int pass_nobody_looks = 0;  // the holder's controller seen given to nobody at that many looks in a row (pass_tick)
    // A controller at the console on the profile a pad of the host's plays as (give_way): per slot, the reads in a row
    // that found one and the removals the console refused (prospero::GiveWay); when the table was last read for it.
    std::array<prospero::GiveWay, MAX_GAMEPADS> give_way{};
    std::chrono::steady_clock::time_point give_way_checked{};
    // Taking a profile over from a controller at the console (input/take_over.hpp): take_over_at_console as last read
    // (poll_pad_output writes it, the input threads read it); per slot, the check after its pad took a profile over and
    // the controllers at the console were turned off, while give_way leaves that pad alone; the devices' waits after a
    // refusal.
    std::atomic_bool take_over_on{false};
    struct take_over_check_t {
        ps_pad *pad = nullptr;  // the pad that took the profile over; null: no check runs
        uint32_t user = 0;      // the profile
        std::vector<uint64_t> turned_off;  // the bus ids of the controllers at the console turned off
        bool refused = false;   // the console refused to turn one off: undone at the next look
        std::chrono::steady_clock::time_point since{}, looked{};
    };
    std::array<take_over_check_t, MAX_GAMEPADS> take_over{};
    prospero::TakeOverGate take_over_gate;
};

// A paired device by its certificate: its uuid (what device_profiles.txt goes by) and its name, for notifications.
struct paired_device_t {
    std::string uuid, name;
};

// What open_pad did: the pad is open, its device may only watch for now (no profile for it), or it failed.
enum class pad_open { opened, watching, failed };

// input_ps5.cpp
void set_motors(input_raw_t &input, int nr, uint8_t large, uint8_t small);
void set_triggers(input_raw_t &input, int nr, const prospero::TriggerBlock &block);
// Stops what slot nr's client feels, whatever was sent before: motors still, trigger effects off. For the one who stops
// driving a controller when it is passed (input_pass_ps5.cpp).
void feedback_off(input_raw_t &input, int nr);
void removed_device();
void settle_bus();
// Held from a device's add to its bind (open_seated, add_kbm_device), and around each read of the console's controller
// table (read_controller_table), on any thread: a read for the cards or SEATS on a web thread never comes between an add
// and its bind, which has to answer within prospero::seat_in_time. Taken after input.mutex where both are held.
extern std::mutex seat_mutex;
// controller_table= as the log last said it (ps_controller_table_ready): 1 ready, 0 unsupported, -1 down,
// PS_CONTROLLER_TABLE_RETRYING (tell_controller_table: input() at the start, then read_controller_table when it changed).
extern std::atomic<int> controller_table_told;
void tell_controller_table(bool start);
extern std::mutex live_input_mutex;
extern input_raw_t *live_input;

// input_seats_ps5.cpp
void note_credential_restore();
std::string gamepad_owner(const feedback_queue_t &queue);
uint32_t gamepad_picked(const feedback_queue_t &queue);
std::shared_ptr<prospero::haptic_pcm::Waveforms> gamepad_waveforms(const feedback_queue_t &queue);
// Whether the haptic channel goes to slot nr's client as the waveform rather than as rumble. Caller holds input.mutex.
inline bool plays_waveform(const input_raw_t &input, int nr) {
    return input.feedback[nr] &&
           prospero::haptic_pcm::plays(input.haptics_native, input.waveform_controller[nr], input.waveform[nr].get());
}
paired_device_t paired_device(const std::string &cert);
std::string profile_name(uint32_t user);
std::optional<prospero::ProfileSet> profiles_of(const std::string &uuid);
// The profile "the console's user" is for a device that can choose freely or isn't set yet, streaming without a profile
// picked (prospero::console_user). Caller holds input.mutex.
prospero::ConsoleUserPick console_user_for(const input_raw_t &input, const std::string &cert);
void release_profile(input_raw_t &input, uint32_t user);
prospero::Answer launched_open(input_raw_t &input, uint32_t user, bool forget = true);
void sign_out_due(input_raw_t &input);
void keep_owners(input_raw_t &input);
void close_welcome(input_raw_t &input);
// take_over: a hold to take a profile over (take_over_hold): a profile that only a controller at the console keeps the pad
// out of is joined, and that controller is turned off (input/take_over.hpp).
pad_open add_pad(input_raw_t &input, int nr, bool host, bool take_over = false);
uint32_t bench_pad(input_raw_t &input, int nr);
// The profile a device's own keyboard and mouse sit in while none of its controllers does (prospero::padless_kbm); 0 for
// none. sign_in: it isn't signed in yet (kbm_sign_in does it). shared: they go to the console's shared ones instead
// (prospero::kbm_route's shared_fallback). Caller holds input.mutex.
uint32_t padless_kbm_seat(input_raw_t &input, const std::string &cert, uint32_t picked, bool &shared, bool &sign_in);
// Signs in a device's own keyboard and mouse's profile where padless_kbm_seat said so, right before the first of them is
// added; whether they may be added now. Caller holds input.mutex.
bool kbm_sign_in(input_raw_t &input, kbm_t &kbm);
// A profile a device's own keyboard or mouse still sits in keeps the host from signing it out (sign_out_due).
bool kbm_sits_in(const input_raw_t &input, uint32_t user);
void close_kbm_of_ended_streams(input_raw_t &input, const std::vector<std::string> &streaming);
void check_seat_switches(input_raw_t &input);
// Whether a controller at the console is on this profile, by a read of the console's controller table now; note: the read's
// time and, where it can't tell, why (as a pad's log line has it). Caller holds input.mutex.
prospero::Answer controller_at_console_on(const input_raw_t &input, uint32_t user, std::string &note);
// A controller at the console took the profile a pad of the host's plays as: that pad goes (prospero::GiveWay). From
// poll_pad_output, which calls it often; it reads the table once a second. Caller holds input.mutex.
void give_way(input_raw_t &input);
// Slot nr held Up+Triangle for 2 s: whether that takes a profile over (input/take_over.hpp), which it then does or says
// why not; false: the hold asks for another player's controller as before. From pass_tick. Caller holds input.mutex.
bool take_over_hold(input_raw_t &input, int nr);
// The check after a take-over: the controllers turned off went, or the stream's pad goes off again. From poll_pad_output,
// which calls it often; it reads the table once a second while a check runs. Caller holds input.mutex.
void take_over_tick(input_raw_t &input);
// At the host's start: a host before it stopped while it turned a controller at the console off (take_over_attempt), and
// taking a profile over is blocked until take_over_blocked is deleted.
void take_over_at_start();

// input_pads_ps5.cpp
void request_motion(const input_raw_t &input, int nr);
std::optional<prospero::MenuProfiles> menu_profiles();
prospero::MenuAccess pad_menu_access(input_raw_t &input, int nr);  // caller holds input.mutex
// pad_state: the state came from its client's controller (false: the keyboard's PS on top of the last one, keyboard_ps).
void apply_gamepad(input_raw_t *input, int nr, const gamepad_state_t &client_state, bool pad_state = true);
void forget_pad_state(input_raw_t &input, int nr);
// A waiting slot's controller joins now (its client's press, or a hold that takes a profile over: add_pad's take_over),
// with the role it gets. Caller holds input.mutex.
pad_open open_waiting(input_raw_t &input, int nr, bool take_over = false);
void close_kbm_without_pad(input_raw_t &input, const std::string &owner);

// input_pass_ps5.cpp: passing the controller between devices (input/pass_control.hpp). Caller holds input.mutex.
// Whether passing the controller took this state of slot nr's client (the guest's goes into the holder's controller, the
// holder's goes nowhere while the guest drives, no slot of the guest's device tries to join): apply_gamepad does nothing
// more with it then. real: its client's controller sent it (only those count for the chords and the handover's gate; not
// Sunshine's own states, nor the last state again with the keyboard's PS on top).
bool pass_input(input_raw_t &input, int nr, const gamepad_state_t &state, bool real);
// Touch and motion of slot nr: false to go on as usual; true when passing the controller takes them, with the controller
// they go to, or null to drop them.
bool pass_route(input_raw_t &input, int nr, ps_pad *&pad);
// From poll_pad_output: the holds, a request nobody answered, the holder still playing.
void pass_tick(input_raw_t &input);
// Slot nr's controller is about to go from the console (taken off, benched, switching profile): a request or turn it
// holds for ends.
void pass_pad_gone(input_raw_t &input, int nr);
// Slot nr goes (its stream left, or another stream of its device takes it over: reconnect): a request or turn of it ends.
void pass_slot_gone(input_raw_t &input, int nr, bool reconnect = false);
// "To ask <holder> for the controller, hold Up+Triangle 2 s" while the device with this certificate could ask, else "".
// nr: the slot that is about to watch, -1 for the device as a whole (its stream starting).
std::string pass_hint_for(input_raw_t &input, const std::string &cert, int nr);

// input_kbm_ps5.cpp
// Whether the input this thread passes on is what a client sent (a packet of its stream, patch 0022), not a state
// Sunshine made up itself: its timer for a held Select, a session's reset.
bool input_from_client();
void close_own_kbm(input_raw_t &input, const std::string &owner);
// Lets go of what a device's own keyboard and mouse hold where they sit in this profile (0: wherever they sit), keeping
// them on the console, and of the text they still had to type: for the holder's at a handover when its controller is
// passed, and the guest's in the holder's profile (input_pass_ps5.cpp).
void let_go_kbm(input_raw_t &input, const std::string &owner, uint32_t user);
// Forgets where the keyboard and mouse of the device with this certificate went while none of its controllers sat in a
// profile (looked at once a second at most): the next use looks again.
void forget_padless_route(const std::string &cert);
void close_keyboard_mouse(input_raw_t &input);
void release_keyboard_ps(input_raw_t &input);
void type_texts(input_raw_t &input);

}  // namespace platf
