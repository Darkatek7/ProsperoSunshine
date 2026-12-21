// SPDX-License-Identifier: GPL-3.0-only
// Development control socket (ROADMAP P2.3). One line per request, one line per answer:
//   STATUS                      -> "OK running=<0|1> app=<name> pending=<n> lan=<0|1> address=<ip> client=<name>"
//                                  (lan=1: this socket is open to the LAN by control_lan; address and client empty while
//                                  no stream runs; client is the rest of the line and may contain spaces)
//   PAIRINGS                    -> "OK <id> <client name>" per pending request, then "END"
//   PIN <pin> [name]            -> approves the only pending request ("OK paired" / "ERR ...")
//   PIN <id> <pin> [name]       -> approves the given request
//   CANCELPIN <id>              -> denies the given request; Moonlight is told at once ("OK cancelled" /
//                                  "ERR no such request" when it is gone or the id is wrong)
//   DEVICES                     -> "OK <uuid> <streaming 0|1> <last mode or -> <name>" per paired device, then "END"
//   STREAMS                     -> per running stream "OK uuid=<uuid> address=<ip> codec=<H.264|HEVC|AV1> hdr=<0|1>
//                                  mode=<WxH@fps> kbps=<n> secs=<n> pads=<n> role=<capture|joined|starting> channel=<0|1|->
//                                  sent_kbps=<n|-> rtt_ms=<n|-> recoveries=<n> name=<name>", then "END" (stream_list.hpp;
//                                  "-" for an unknown value; sent_kbps since the last STREAMS, or since the start)
//   HISTORY                     -> per stream that ended lately, newest first, "OK ended=<unix s> secs=<n> codec=... hdr=<0|1>
//                                  mode=<WxH@fps|-> kbps=<n> sent_kbps=<n|-> rtt_ms=<n|-> recoveries=<n> missing_frames=<n>
//                                  internet=<0|1> [peak_rtt_ms=<n>] [capture_losses=<n>] uuid=<uuid|-> name=<name>", then "END" (stream_history.hpp; the last 20,
//                                  kept in <appdata>/stream_history.txt)
//   LINKS                       -> per running stream "OK uuid=<uuid|-> internet=<0|1> step=<seconds> rtt=<n|->,...
//                                  lost=<n>,...", then "END": the round-trip time and the requests for a new picture over
//                                  the last five minutes, a value per step, oldest first, "none" while there is no step
//                                  yet; internet is a guess from the packet size the client asked for (link_trace.hpp)
//   SEATS                       -> who plays as what: "OK pad nr=<n> uuid=<uuid|-> state=<on|announced|watching|released>
//                                  role=<host|guest> seat=<id|-> bus=<id|none|-> as=<id|-> idle=<seconds|-> streaming=<0|1>
//                                  waits=<0|1> menu_buttons=<0|1> problem=<kept|unseated|moved|->" per controller the host
//                                  has on the console or keeps a slot for, then "OK profile id=<id> signed_in=<1|0|-> front=<0|1>
//                                  host=<signed|kept|-> sign_out_in=<seconds|-> controllers=<n|->" per console profile,
//                                  then "OK pass state=<idle|pending|guest> guest=<uuid|-> holder=<uuid|-> as=<id|->
//                                  left=<seconds|-> waits=<0|1>" (passing the controller, input/pass_control.hpp), then
//                                  "END" (seat_list.hpp)
//   RELEASEPADS <uuid>          -> takes that device's controllers off the console while its stream goes on; each is added
//                                  again at a new press. "OK released=<n> refused=<m>" when at least one went (refused:
//                                  the console didn't remove them, they are still on it as they were and the command can
//                                  be sent again), "ERR ..." when none was on the console or none went
//                                  (input/pad_release.hpp)
//   PASS <ACCEPT|DECLINE|TAKEBACK> <guest uuid> -> answers that device's request for the controller, or takes the
//                                  controller back from it (input/pass_control.hpp): "OK accepted|declined|taken back", or
//                                  "ERR ..." when no request waits, another device's does, the request expired, or the
//                                  controller isn't passed
//   ENDSTREAM <uuid>            -> ends that device's stream; the game and the others' streams go on ("OK ended" / "ERR ...")
//   RENAME <uuid> <name>      -> gives a paired device another name ("OK renamed" / "ERR ...")
//   UNPAIR <uuid>               -> removes a paired device and ends its stream ("OK removed" / "ERR ..."); its profiles go
//   USERS                       -> "OK <user id in hex> <name>" per profile on the console, signed in or not, then "END"
//                                  (console_users.h; the name is the rest of the line)
//   PROFILES                    -> "OK <uuid> <profiles>" per device whose profiles are set, then "END"
//                                  (device_profiles.hpp: free, none, or ids and "guest" separated by commas)
//   SETPROFILES <uuid> <profiles|unset> -> sets which profiles a paired device may play as; "unset" takes the setting
//                                  away ("OK saved" / "ERR ..."). Every id must be a profile on the console.
//   FOLLOWSIZE                  -> "OK default <on|off>" (follow_output_size in sunshine.conf), then "OK <uuid> <on|off>"
//                                  per device with its own setting, then "END" (device_follow_size.hpp)
//   SETFOLLOWSIZE <uuid> <on|off|unset> -> whether a paired device follows the console's output size when a game takes
//                                  1440p or 4K away (120 Hz); "unset" gives it the default ("OK saved" / "ERR ..."). Counts
//                                  from the stream's next capture loss.
//   APPS                        -> "OK <title id> <hidden|shown> <name>" per installed title, then the hidden ids of titles
//                                  no longer installed ("OK <id> hidden"), then "END" (app_access.hpp)
//   SETAPPS <title id> <hidden|shown> -> hides an app from devices that aren't trusted, or shows it again ("OK saved")
//   KEYBOARD                    -> the keyboard pad's profiles (docs/keyboard-profiles.md): "OK default=<profile>
//                                  bygame=<0|1> pad=<0|1> problems=<n>" (sunshine.conf now; the lines of keyboard_profiles.txt
//                                  it can't read), "OK own=<name>" per profile of the player's own, then per installed title
//                                  "OK title=<id> named=<profile|-> gets=<profile> from=<source> auto=<profile>
//                                  autofrom=<source> name=<name>": the profile its line in keyboard_profiles.txt names, the
//                                  one it gets and from where (list, title_id, store_concept, name or default), and the
//                                  same without its line; then "END"
//   SETKEYBOARD <title id> <profile|unset> -> gives a title a profile in keyboard_profiles.txt, or comments its lines out
//                                  ("OK saved" / "ERR ..."; input/profile_list_edit.hpp). Counts at the keyboard pad's next
//                                  look at the game in front, for that game too (Sunshine patch 0043).
//   MENUS                       -> "OK <profiles|unset>": the profiles that reach the console's menus (menu_access.hpp:
//                                  none, or ids separated by commas), "unset" while they aren't chosen
//   SETMENUS <profiles|unset>   -> chooses them ("OK saved" / "ERR ..."); "unset" goes back to the host's role deciding.
//                                  Every id must be a profile on the console. The host reads them within a second.
//   REPORT                      -> "OK port=<n>": for some seconds, <appdata>/diagnostics.txt is on that port
//   AUTOLOAD [ON|OFF]           -> the Payload Manager's autoload list, for the app (autoload_host.hpp)
//   WEBLOGIN                    -> "OK user=<name> enabled=<0|1>": the stored login, also while the page is off; the
//                                  name is empty without one (enabled=0 then). The page serves while enabled=1.
//   WEBLOGIN SET <user> <pass>  -> sets the web page's login and turns it on ("OK set"); the password is the rest of the line
//   WEBLOGIN ON                 -> turns the page on with the stored login ("OK on" / "ERR no login")
//   WEBLOGIN OFF                -> turns the page off and keeps the login ("OK off", also without one)
//   WEBLOGIN FORGET             -> removes the login, which turns the page off ("OK forgotten")
//   PROBE                       -> sends <appdata>/firmware_probe.elf to the ELF loader ("OK started" / "ERR ..."), refused
//                                  while a stream runs; the probe then stops the host and starts it again
//                                  (docs/firmware-probe.md). For the app's Diagnostics page and a web page later.
//   FILE <request>, INSTALL     -> the host's files for an app that has no /data, from this console only (file_bridge.hpp)
//   DATALOCATION [MOVE|USE <folder|internal> | CANCEL] -> where the host's data is, the drives it may go to, and a change
//                                  for the next start, from this console only (app/src/psapp/data_location.hpp, issue 89)
//   HAPTICS [CLEAR]             -> whether the haptic channel is blocked (haptic_blocked) and why, "OK blocked=<0|1>
//                                  reason=<-|stopped|fault|unknown> restart=<0|1>"; CLEAR removes the block ("OK cleared
//                                  restart=<0|1>", input/haptic_block.hpp). For the app and the web page (issue 91).
//   QUIT                        -> raises the host's shutdown event
// It has no authentication, so it listens on 127.0.0.1 only (the PS5 app); the empty file
// <appdata>/control_lan opens it to the LAN for development on trusted networks (ROADMAP P9.1). Then anyone in the network
// can pair devices, change the web page's login and stop the host, so the host says so: a warning in its log, lan=1 in
// STATUS, which the app's home page and the web page's Status show.
#pragma once
#include "control/device_follow_size.hpp"
#include "control/device_modes.hpp"
#include "control/device_profiles.hpp"
#include "control/link_trace.hpp"
#include "control/stream_history.hpp"
#include "src/thread_safe.h"
#include <atomic>
#include <chrono>
#include <cstdint>
#include <map>
#include <memory>
#include <mutex>
#include <stop_token>
#include <string>

namespace prospero {

class ControlServer {
public:
    static constexpr uint16_t port = 47995;
    static constexpr uint16_t report_port = 47996;
    explicit ControlServer(std::shared_ptr<safe::event_t<bool>> shutdown);
    ~ControlServer();
    void run(std::stop_token stop);
    void run_report(std::stop_token stop);
    // Who asks: the app over the socket or the web page. Each has its own STREAMS rate baseline.
    enum class Caller { app, web };
    // Handles one request line; the web page's thread and the socket's call it.
    std::string handle(const std::string &line, Caller caller = Caller::app);
    // Looks at the running streams, for the history of those that ended (stream_history.hpp). The host calls it every
    // second, and with `stopping` when its services stop, which ends every stream.
    void note_streams(bool stopping = false);
    // Whether RELISTEN was asked for since the last call.
    bool take_relisten() { return relisten_.exchange(false); }

private:
    // The app asks every two seconds while its page is open; this outlasts a missed turn or two.
    static constexpr std::chrono::seconds report_window{8};
    // A FILE PUT is the longest request: the app's diagnostic report, in hex.
    static constexpr size_t largest_request = 2u << 20;
    // How long a control client may send nothing before the socket lets it go; counted from its last line or answer.
    static constexpr std::chrono::seconds idle_limit{30};
    std::shared_ptr<safe::event_t<bool>> shutdown_;
    DeviceModes modes_;
    DeviceProfiles profiles_;
    DeviceFollowSize follow_size_;
    std::atomic_bool report_listening_{false};
    std::atomic_bool relisten_{false};
    std::atomic_bool client_local_{true};
    std::atomic_bool open_to_lan_{false};  // the socket was bound to every address (control_lan)
    std::atomic<std::chrono::steady_clock::rep> report_until_{0};
    std::string handle_locked(const std::string &line, Caller caller);
    void migrate_profiles();
    bool profiles_migrated_ = false;
    std::mutex mutex_;
    // Each session's video bytes at the caller's last STREAMS, by client certificate: the rate is the difference.
    std::map<std::string, SentSample> sent_[2];
    StreamHistory history_;
    // Each running stream's path over the last minutes, fed by note_streams, and by client certificate where its samples
    // are and whether it streams over the internet.
    struct LinkKey {
        std::string key;
        bool internet = false;
    };
    LinkTrace links_;
    std::map<std::string, LinkKey> link_keys_;
};

}
