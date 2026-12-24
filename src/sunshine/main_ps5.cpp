// SPDX-License-Identifier: GPL-3.0-only
// Host entry point; replaces Sunshine's main.cpp/entry_handler.cpp. Starts the GameStream HTTP(S)
// and RTSP services with the PS5 platform layer and offers a small line-based control socket for
// development (ROADMAP P2.3): pairing PIN, status and shutdown.
#include "apps/titles.hpp"
#include "control/control_server.hpp"
#include "control/data_location_host.hpp"
#include "control/listener_watch.hpp"
#include "control/power_state.hpp"
#include "control/service_restart.hpp"
#include "control/state_file.hpp"
#include "control/stream_list.hpp"
#include "diag/thread_load.hpp"
#include "input/title_profile.hpp"
#include "log/log_filter.hpp"
#include "log/remote_log.hpp"
#include "net/upnp_client.hpp"
#include "sunshine/self_check.hpp"
#include "sunshine/video_ps5.hpp"
#include "platform/ps5/mdns_responder.hpp"
#include "platform/ps5/shared_capture.hpp"
#include "platform/ps5/thread_counters.hpp"
#include "web/web_server.hpp"
#include "platform/ps5/capture.h"
#include "platform/ps5/experimental.h"
#include "src/config.h"
#include "src/file_handler.h"
#include "src/globals.h"
#include "src/httpcommon.h"
#include "src/input.h"
#include "src/logging.h"
#include "src/network.h"
#include "src/nvhttp.h"
#include "src/platform/common.h"
#include "src/process.h"
#include "src/rtsp.h"
#include "src/stream.h"
#include "src/utility.h"
#include "src/video.h"
#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <map>
#include <sstream>
#include <boost/core/null_deleter.hpp>
#include <boost/log/core.hpp>
#include <boost/log/expressions.hpp>
#include <boost/log/sinks.hpp>
#include <rs.h>
#include <thread>
extern "C" {
#include <ps5/kernel.h>
#include <ps5/klog.h>
#include "platform/ps5/diag.h"
#include "platform/ps5/power_state.h"
#include "platform/ps5/ra_nids.h"
int sceKernelSetProcessName(const char *name);
}

using namespace std::literals;

namespace {
#ifdef PROSPERO_DEBUG
constexpr bool kDebugBuild = true;
#else
constexpr bool kDebugBuild = false;
#endif

// What reaches sunshine.log, the kernel log and host_diag.log (log/log_filter.hpp): secrets are hidden and public addresses
// masked in every build; the debug build also masks the addresses and names of the home and holds back floods of similar lines.
// One masker for all of them, so that one address has one tag in every file of the run. One filter per sink, as each counts
// what it wrote.
const std::shared_ptr<psapp::mask::Masker> &log_masker() {
    static const auto masker = std::make_shared<psapp::mask::Masker>(kDebugBuild ? psapp::mask::Scope::all : psapp::mask::Scope::internet);
    return masker;
}
prospero::logs::Options log_options() {
    prospero::logs::Options options;
    options.mask_addresses = kDebugBuild;
    options.limit = kDebugBuild;
    return options;
}
prospero::logs::Filter file_filter(log_options(), log_masker()), klog_filter(log_options(), log_masker());
// The debug build's remote log, only when sunshine.conf names an address (log/remote_log.hpp).
prospero::logs::RemoteLog remote_log;

// host_diag.log: masked like sunshine.log (in the normal build only what is public), and in the debug build each line to the
// remote log.
size_t mask_diag_line(char *line, size_t length, size_t capacity) {
    const std::string masked = log_masker()->apply(std::string_view(line, length));
    const size_t kept = std::min(masked.size(), capacity - 1);
    std::memcpy(line, masked.data(), kept);
    return kept;
}
void send_diag_line(const char *line, size_t length) { remote_log.send(2, "prospero_diag", std::string_view(line, length)); }

// Sunshine logs to stdout and a file; on the console the kernel log is what developers watch.
struct klog_backend : boost::log::sinks::basic_formatted_sink_backend<char, boost::log::sinks::synchronized_feeding> {
    void consume(const boost::log::record_view &record, const std::string &) {
        const auto severity = record.attribute_values()["Severity"].extract<int>();
        const auto message = record.attribute_values()["Message"].extract<std::string>();
        for (const auto &line : klog_filter.take(severity ? severity.get() : 2, message ? message.get() : std::string(),
                                                 std::chrono::steady_clock::now()))
            klog_printf("ProsperoSunshine: host [%d] %s\n", line.severity, line.message.c_str());
    }
};

using klog_sink = boost::log::sinks::synchronous_sink<klog_backend>;

boost::shared_ptr<klog_sink> add_klog_sink() {
    namespace expr = boost::log::expressions;
    auto sink = boost::make_shared<klog_sink>();
    sink->set_formatter(expr::stream << '[' << expr::attr<int>("Severity") << "] " << expr::smessage);
    sink->set_filter(expr::attr<int>("Severity") >= 2);  // info and above until the config is read
    boost::log::core::get()->add_sink(sink);
    return sink;
}

using Ports = std::array<uint16_t, 3>;
// What the app waits for and Moonlight needs, by name for host_diag.log (prospero::ports_where).
using ServicePorts = std::array<prospero::ServicePort, 4>;

// False from the moment the console leaves its working state until it works again (PowerWatch, the power thread in main).
std::atomic<bool> console_works{true};

// The services read these files as they start. A certificate they can't read ends the host with an exception. A state file
// that couldn't be read before is left alone (patch 0056) and doesn't hold them up.
bool service_files_readable() {
    namespace state_file = prospero::state_file;
    for (const auto &file : {config::nvhttp.cert, config::nvhttp.pkey}) {
        const auto read = state_file::read_once(file);
        if (read.state != state_file::status::ok || read.text.empty()) return false;
    }
    return file_handler::held_unreadable(config::nvhttp.file_state) ||
           state_file::read_once(config::nvhttp.file_state).state != state_file::status::unreadable;
}

// Returns false when the host was told to stop, true when rest mode has taken its ports: the process runs on, but
// nothing answers until the services start anew (STATUS.md), once the console works again (control/service_restart.hpp).
// RELISTEN on the control socket tests that path. No log line from here while the ports are gone and the console isn't back:
// what is written to a file then can be lost, with what was in it.
bool wait_or_ports_lost(const std::shared_ptr<safe::event_t<bool>> &shutdown_event, const Ports &ports,
                        const ServicePorts &services, prospero::ControlServer &control) {
    prospero::RestartWatch restart;
    bool checked = false;
    while (!shutdown_event->view(checked && (!console_works || restart.waiting()) ? 1s : 5s)) {
        if (control.take_relisten()) return true;
        // Once per start: a bind that failed is otherwise only in sunshine.log, and the app only sees that the host
        // never came up (GitHub issue 51).
        if (!checked) {
            checked = true;
            if (const auto down = prospero::ports_where(services, prospero::port_refused); !down.empty())
                ps_diag_log("ProsperoSunshine: host not listening 5 s after the start: %s (sunshine.log has the bind error)\n",
                            down.c_str());
        }
        const bool refused = std::any_of(ports.begin(), ports.end(), prospero::port_refused);
        if (restart.feed(refused, console_works, service_files_readable)) return true;
    }
    // A stop before that first check: Sunshine stops the host when it can't bind HTTP(S) or RTSP. After the check a stop is
    // the owner's, and the services may have closed their ports already.
    if (!checked)
        if (const auto down = prospero::ports_where(services, prospero::port_refused); !down.empty())
            ps_diag_log("ProsperoSunshine: host stopping within 5 s of the start, not listening: %s\n", down.c_str());
    return false;
}

// Rest mode with a stream running left the host unreachable after waking in one test on 13.00, and froze a console on
// 11.40 in one of three rounds by a contributor's count (README, "Known limits"). So when the console leaves its working
// state, the host ends every stream while the console still runs it: their controllers leave the console with them (the
// RTSP server's end_sessions), and the capture session closes once its last user lets go of it (the streams' video and
// audio, and the haptic channel's reader once the pads are gone). The process stays; after waking, wait_or_ports_lost
// starts the services anew as before. Each step goes into host_diag.log with the time since the console left its working
// state, so a process the console freezes on the way shows where it stopped.
void end_streams_for_rest(uint16_t state, uint64_t status) {
    const auto left = std::chrono::steady_clock::now();
    const auto ms = [left] {
        return static_cast<long long>(
            std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - left).count());
    };
    const auto capture_held = [] {
        for (int slot = 0; slot < PS_CAPTURE_SLOTS; ++slot)
            if (prospero::SharedCapture::held(slot)) return true;
        return false;
    };
    const int streams = rtsp_stream::session_count();
    ps_diag_log("ProsperoSunshine: rest mode: the console leaves the working state (state=%u status=%#llx), %d stream(s) "
                "end\n",
                static_cast<unsigned>(state), static_cast<unsigned long long>(status), streams);
    BOOST_LOG(warning) << "The console leaves the working state (rest mode or power off): "sv << streams
                       << " stream(s) end, the host stays"sv;
    // Also with none counted: a launch on its way holds a slot that isn't a session yet.
    rtsp_stream::terminate_sessions();
    ps_diag_log("ProsperoSunshine: rest mode: streams ended after %lld ms\n", ms());
    while (capture_held() && ms() < 3000) std::this_thread::sleep_for(50ms);
    if (capture_held()) {
        ps_diag_log("ProsperoSunshine: rest mode: the capture session is still held after %lld ms\n", ms());
        BOOST_LOG(warning) << "Rest mode: the capture session is still held 3 s after the streams ended"sv;
    } else {
        ps_diag_log("ProsperoSunshine: rest mode: the capture session let go after %lld ms\n", ms());
    }
}

// Every second: the running streams, for the history of those that ended (ControlServer::note_streams).
// While the log level is debug, every 5 s: one line per running stream with what reaches the network (stats_line in
// control/stream_list.hpp, without who it is), the rate since the last line. At most one line per stream every 5 s.
void log_stream_stats(std::stop_token stop, prospero::ControlServer &control) {
    struct Last {
        uint64_t bytes = 0;
        std::chrono::steady_clock::time_point at;
        int recoveries = 0, missing = 0;
    };
    std::map<std::string, Last> last;
    prospero::load::ThreadLoad load;
    bool load_unavailable = false;
    auto next = std::chrono::steady_clock::now() + 5s;
    auto next_note = std::chrono::steady_clock::now() + 1s;
    // The services stop, and every stream with them: they go into the history as they last showed.
    const auto on_exit = util::fail_guard([&control]() { control.note_streams(true); });
    while (!stop.stop_requested()) {
        std::this_thread::sleep_for(250ms);
        const auto now = std::chrono::steady_clock::now();
        if (now >= next_note) {
            next_note = now + 1s;
            control.note_streams();
        }
        if (now < next) continue;
        next = now + 5s;
        // What the host costs the console: its threads' CPU, wakeups and page faults since the last line, and its memory
        // (docs: the performance report). Only at debug level, in both flavors, one sysctl every 5 s.
        if (config::sunshine.min_log_level <= 1) {
            prospero::load::Snapshot snapshot;
            if (prospero::load::read_snapshot(snapshot)) {
                if (const auto interval = load.update(snapshot, now)) BOOST_LOG(debug) << prospero::load::load_line(*interval);
            } else if (!std::exchange(load_unavailable, true)) {
                BOOST_LOG(debug) << "Host load: the console gives no thread counters"sv;
            }
        }
        const auto sessions = config::sunshine.min_log_level <= 1 ? rtsp_stream::session_infos()
                                                                  : std::vector<rtsp_stream::session_info_t>{};
        std::vector<prospero::CaptureFacts> captures;
        if (!sessions.empty())
            for (const auto &running : video::running_captures())
                captures.push_back({running.channel, running.cert, running.joined, running.width, running.height, running.fps,
                                    static_cast<int>(running.average / 1000), running.video_format, running.hdr});
        std::map<std::string, Last> seen;
        int number = 0;
        for (const auto &session : sessions) {
            prospero::StreamFacts facts{session.client_cert, {}, session.width, session.height, session.fps, session.bitrate,
                                        session.video_format, session.dynamic_range > 0,
                                        std::chrono::duration_cast<std::chrono::seconds>(now - session.started).count(),
                                        session.gamepads};
            const auto before = last.find(session.client_cert);
            const bool known = before != last.end() && before->second.bytes <= session.video_bytes;
            facts.sent_kbps = known ? prospero::sent_rate_kbps(session.video_bytes - before->second.bytes,
                                                               std::chrono::duration<double>(now - before->second.at).count())
                                    : prospero::sent_rate_kbps(session.video_bytes,
                                                               std::chrono::duration<double>(now - session.started).count());
            facts.rtt_ms = session.rtt_ms > 0 ? static_cast<int>(session.rtt_ms) : -1;
            facts.recoveries = static_cast<int>(session.recoveries);
            facts.missing_frames = static_cast<int>(session.missing_frames);
            BOOST_LOG(debug) << prospero::stats_line(++number, facts, captures, known ? before->second.recoveries : 0,
                                                     known ? before->second.missing : 0);
            seen[session.client_cert] = {session.video_bytes, now, facts.recoveries, facts.missing_frames};
        }
        last = std::move(seen);
    }
}

// The keyboard pad's own list (input/title_profile.hpp): the installed titles it doesn't mention yet go in as commented
// lines with the profile the title map gives them, so the player picks one by removing a #. The player's lines stay.
void note_installed_titles(const std::filesystem::path &file) {
    std::vector<prospero::ListedTitle> listed;
    for (const auto &title : prospero::console_titles()) {
        const auto meta = prospero::read_title_meta("/user", title.id);
        const auto choice = prospero::choose_profile(title.id, meta ? meta->concept_id : 0, meta ? meta->english : title.name,
                                                     {}, prospero::Profile::standard);
        const bool mapped = choice.source != prospero::ProfileSource::chosen;
        listed.push_back({title.id, title.name, mapped ? std::optional{choice.profile} : std::nullopt});
    }
    const auto added = prospero::profile_list_additions(file_handler::read_file(file.c_str()), listed);
    if (added.empty()) return;
    std::ofstream(file, std::ios::app) << added;
    BOOST_LOG(info) << "keyboard_profiles.txt: noted the installed titles it didn't mention"sv;
}
}

int main(int argc, char *argv[]) {
    // The ELF loader names every payload "payload.elf"; this is what the Payload Manager's process list shows (issue
    // 32). The kernel keeps at most 19 characters, so not "prospero_sunshine.elf".
    const int name_rc = sceKernelSetProcessName("ProsperoSunshine");
    const auto klog = add_klog_sink();
    std::error_code ec;
    std::filesystem::create_directories(platf::appdata(), ec);
    // Before anything that can fail: the app's diagnostic report reads this file, also after a crash.
    const uint32_t firmware = kernel_get_fw_version();
    char header[160];
    std::snprintf(header, sizeof header, "ProsperoSunshine: host version=%s commit=%s firmware=%#x known=%d", PROJECT_VERSION,
                  PROJECT_VERSION_COMMIT, firmware,
                  ps_ra_find_known(firmware) != nullptr);
    ps_diag_open((platf::appdata() / "host_diag.log").c_str(), header);
    if (name_rc != 0) ps_diag_log("ProsperoSunshine: host process name not set rc=%#x\n", name_rc);
    // Where the identity, pairings and settings are (issue 89): /data/prosperosunshine or a drive's folder. A drive that isn't
    // there keeps the host here, with only the control socket, rather than let Sunshine make a new identity.
    if (!prospero::data_location::start()) {
        ps_diag_log("ProsperoSunshine: host stopped\n");
        return 0;
    }
    {
        // Sunshine's defaults are paths under appdata(), set before main(); its relative paths in sunshine.conf stay there.
        const auto &data = prospero::data_location::folder();
        config::sunshine.config_file = (data / "sunshine.conf").string();
        config::nvhttp.file_state = (data / "sunshine_state.json").string();
        config::nvhttp.pkey = (data / "credentials" / "cakey.pem").string();
        config::nvhttp.cert = (data / "credentials" / "cacert.pem").string();
        config::stream.file_apps = (data / "apps.json").string();
    }
    ps_diag_log("ProsperoSunshine: host appdata=%s mkdir_ec=%d config=%s\n", platf::appdata().c_str(), ec.value(),
                config::sunshine.config_file.c_str());
    if (kDebugBuild) {
        // Debug unless sunshine.conf sets min_log_level (verbose is too much for a long session).
        config::sunshine.min_log_level = 1;
    }
    // config::parse copies a template apps.json from Sunshine's assets when none exists; there are
    // no assets on the console, and the app list is fixed in process_ps5.cpp anyway.
    if (const auto apps = prospero::data_location::folder() / "apps.json"; !std::filesystem::exists(apps, ec))
        std::ofstream(apps) << R"({"env":{},"apps":[{"name":"PS5 Screen"}]})" << '\n';
    // Held controller input stays active until a dead client is detected. Moonlight pings the
    // control stream every 100 ms, so 2 s (upstream default 10 s) still tolerates 20 lost pings while
    // cutting the stuck-input window after a network drop (P4.3). sunshine.conf can override it.
    config::stream.ping_timeout = 2s;
    // Moonlight's on-screen layouts have no PS button: holding Select this long sends it (gamepad_update
    // in input_pads_ps5.cpp). sunshine.conf can override it; a negative value turns it off.
    config::input.back_button_timeout = 500ms;
    mail::man = std::make_shared<safe::mail_raw_t>();
    if (const int rc = config::parse(argc, argv)) {
        ps_diag_log("ProsperoSunshine: host config::parse returned %d\n", rc);
        return rc < 0 ? 1 : 0;
    }
    // The app's Experimental switches and the host's own keys. Sunshine doesn't know these keys and leaves them alone.
    const auto settings = config::parse_config(file_handler::read_file(config::sunshine.config_file.c_str()));
    const auto setting = [&](const char *key) {
        const auto it = settings.find(key);
        return it == settings.end() ? std::string() : it->second;
    };
    // Time stamps in host_diag.log unless diag_timestamps = 0.
    ps_diag_set_timestamps(setting("diag_timestamps") != "0");
    const std::string remote = setting("remote_log");
    const auto remote_address = prospero::logs::parse_remote(remote);
    ps_diag_set_filter(mask_diag_line);
    if (kDebugBuild && remote_address && remote_log.open(*remote_address)) ps_diag_set_tap(send_diag_line);
    logging::set_record_hook([](int severity, std::string message) {
        std::vector<std::pair<int, std::string>> lines;
        for (auto &line : file_filter.take(severity, std::move(message), std::chrono::steady_clock::now())) {
            remote_log.send(line.severity, "prospero_sunshine", line.message);
            lines.emplace_back(line.severity, std::move(line.message));
        }
        return lines;
    });
    // From here on the kernel log follows min_log_level from sunshine.conf like the file log, but never below info, in
    // both builds: each line goes to the kernel log synchronously, about 5 ms each (5.2 ms on 10.20), and debug lines there
    // slowed the audio to 0.4x (docs/firmware-porting.md). The app offers Debug and Verbose in the normal build too. The
    // debug lines are in sunshine.log (and in the debug build's remote log).
    const int klog_level = std::max(config::sunshine.min_log_level, 2);
    klog->set_filter(boost::log::expressions::attr<int>("Severity") >= klog_level);
    auto log_guard = logging::init(config::sunshine.min_log_level, config::sunshine.log_file);
    if (!log_guard) ps_diag_log("ProsperoSunshine: host logging failed to initialize\n");
    BOOST_LOG(info) << "ProsperoSunshine host "sv << PROJECT_VERSION << " (commit "sv << PROJECT_VERSION_COMMIT
                    << ") starting, data in "sv << prospero::data_location::folder().string();
    std::istringstream notes(prospero::data_location::start_notes());
    for (std::string line; std::getline(notes, line);) {
        if (line.starts_with("change failed") || line.starts_with("WARNING"))
            BOOST_LOG(warning) << "Data location: "sv << line;
        else
            BOOST_LOG(info) << "Data location: "sv << line;
    }
    if (kDebugBuild) {
        BOOST_LOG(info) << "Debug build: debug log level unless sunshine.conf sets min_log_level, a \"->\" line in host_diag.log "
                           "before each call that may hang, a self-check at start, addresses masked in the logs. Not meant "
                           "for daily use: install the normal build again once the problem is reported."sv;
    }
    if (!remote.empty()) {
        if (!kDebugBuild)
            BOOST_LOG(warning) << "remote_log in sunshine.conf works in the debug build only; nothing is sent"sv;
        else if (!remote_address)
            BOOST_LOG(warning) << "remote_log in sunshine.conf is not an IPv4 address with an optional port; nothing is sent"sv;
        else if (!remote_log.active())
            BOOST_LOG(warning) << "remote_log: no socket for "sv << remote << "; nothing is sent"sv;
        else
            BOOST_LOG(info) << "remote_log: each log line also goes to "sv << remote << " (UDP syslog)"sv;
    }
    if (config::ps5.close_game_on_quit) {
        BOOST_LOG(info) << "Terminate App in Moonlight closes the session's game (close_game_on_quit)"sv;
        ps_diag_log("ProsperoSunshine: host close_game_on_quit=1\n");
    }
    if (config::ps5.pair_over_internet) {
        // Off by default: pairing from the internet goes over plain HTTP, with only the PIN to guard it (patch 0030).
        BOOST_LOG(warning) << "Pairing is answered from the internet too (pair_over_internet)"sv;
        ps_diag_log("ProsperoSunshine: host pair_over_internet=1\n");
    }
    const auto switched_on = [&](const char *key) { return setting(key) == "1"; };
    int switches[PS_EXP_SWITCH_COUNT];
    for (int i = 0; i < PS_EXP_SWITCH_COUNT; ++i) switches[i] = switched_on(ps_exp_switch_at(i)->key);
    ps_capture_set_experimental(switches, (platf::appdata() / "experimental_attempt").c_str());
    // At 60 Hz output an open waits, if it has to, so that Start returns well before a vsync (capture/start_phase.h);
    // start_phase = 0 turns that off.
    ps_capture_set_start_phase(setting("start_phase") != "0");

    task_pool.start(1);
    auto shutdown_event = mail::man->event<bool>(mail::shutdown);

    auto platform_guard = platf::init();
    auto proc_guard = proc::init();
    reed_solomon_init();
    auto input_guard = input::init();
    if (const auto it = settings.find("keyboard_mouse_pad"); prospero::keyboard_pad_enabled(it == settings.end() ? "" : it->second))
        note_installed_titles(std::filesystem::path(config::sunshine.config_file).parent_path() / "keyboard_profiles.txt");
    if (video::probe_encoders()) {
        ps_diag_log("ProsperoSunshine: host video capture unavailable\n");
        BOOST_LOG(fatal) << "Video capture unavailable"sv;
        return 1;
    }
    if (http::init()) {
        ps_diag_log("ProsperoSunshine: host HTTP interface failed to initialize\n");
        BOOST_LOG(fatal) << "HTTP interface failed to initialize"sv;
        return 1;
    }

    // Before the services start, so never during a stream.
    if (kDebugBuild) prospero::self_check();

    const Ports ports{net::map_port(nvhttp::PORT_HTTP), net::map_port(nvhttp::PORT_HTTPS),
                      net::map_port(rtsp_stream::RTSP_SETUP_PORT)};
    const ServicePorts services{{{ports[0], "HTTP"}, {ports[1], "HTTPS"}, {ports[2], "RTSP"},
                                 {prospero::ControlServer::port, "control"}}};
    // Another host or payload on these ports makes the binds below fail. Before any of ours listens, a port that doesn't
    // refuse a connection is someone else's.
    if (const auto taken = prospero::ports_where(services, [](uint16_t port) { return !prospero::port_refused(port); });
        !taken.empty())
        ps_diag_log("ProsperoSunshine: host ports taken before the services start: %s (another host or payload?)\n",
                    taken.c_str());
    prospero::ControlServer control(shutdown_event);
    prospero::web::WebServer web(control, shutdown_event);
    // When the console goes to rest mode, the host ends its streams first and stays (end_streams_for_rest); its services
    // start again only once the console works again (wait_or_ports_lost). end_streams_on_rest = 0 in sunshine.conf leaves
    // the streams running into rest mode, as before.
    const bool end_streams = setting("end_streams_on_rest") != "0";
    if (!end_streams) {
        BOOST_LOG(info) << "Streams run on into rest mode (end_streams_on_rest = 0)"sv;
        ps_diag_log("ProsperoSunshine: host end_streams_on_rest=0\n");
    }
    std::jthread power_thread([end_streams](std::stop_token stop) {
        prospero::PowerWatch watch;
        for (bool readable = false; !stop.stop_requested(); std::this_thread::sleep_for(100ms)) {
            uint16_t state = 0;
            uint64_t status = 0;
            if (ps_power_read(&state, &status) != 0) {
                if (!readable) {
                    BOOST_LOG(warning) << "Rest mode can't be noticed: the system's power state flags can't be read"sv;
                    ps_diag_log("ProsperoSunshine: rest mode watch off, the power state flags can't be read\n");
                    return;
                }
                continue;
            }
            readable = true;
            const auto step = watch.feed(prospero::PowerState{state, status});
            if (step == prospero::PowerWatch::Step::same) continue;
            const bool works = !watch.left();
            if (console_works.exchange(works) != works && works)
                ps_diag_log("ProsperoSunshine: rest mode: the console works again\n");
            BOOST_LOG(debug) << "Power state "sv << state << ", status 0x"sv << std::hex << status << std::dec;
            if (step == prospero::PowerWatch::Step::leaving && end_streams) end_streams_for_rest(state, status);
        }
    });
    for (bool again = true; again;) {
        ps_diag_trace("start the services: HTTP(S), RTSP, control socket, report, mDNS\n");
        std::jthread http_thread{nvhttp::start};
        std::jthread rtsp_thread{rtsp_stream::start};
        std::jthread control_thread([&](std::stop_token stop) { control.run(stop); });
        std::jthread report_thread([&](std::stop_token stop) { control.run_report(stop); });
        std::jthread web_thread([&](std::stop_token stop) { web.run(stop); });
        // Moonlight discovery (P9.2); on any socket problem the responder logs and ends, the host runs on.
        std::jthread mdns_thread([name = config::nvhttp.sunshine_name](std::stop_token stop) {
            prospero::mdns::run_responder(stop, name, net::map_port(nvhttp::PORT_HTTP));
        });
        std::jthread stats_thread([&control](std::stop_token stop) { log_stream_stats(stop, control); });
        // Optional UPnP port mapping (upnp in sunshine.conf, off by default; src/net/upnp.hpp).
        std::jthread upnp_thread;
        if (config::sunshine.flags[config::flag::UPNP]) {
            upnp_thread = std::jthread([](std::stop_token stop) {
                prospero::upnp::run(stop, prospero::upnp::stream_mappings(
                                              net::map_port(nvhttp::PORT_HTTPS), net::map_port(nvhttp::PORT_HTTP),
                                              net::map_port(rtsp_stream::RTSP_SETUP_PORT), net::map_port(stream::VIDEO_STREAM_PORT),
                                              net::map_port(stream::CONTROL_PORT), net::map_port(stream::AUDIO_STREAM_PORT)));
            });
        } else {
            // A mapping that an earlier run left behind (a crash, a power cut) would forward the ports until its lease ends,
            // or for good without one: removed now that UPnP is off. Nothing to do without upnp_permanent.txt.
            upnp_thread = std::jthread([](std::stop_token stop) { prospero::upnp::remove_leftovers(stop); });
        }
        ps_diag_log("ProsperoSunshine: host ready control_port=%u\n", prospero::ControlServer::port);

        again = wait_or_ports_lost(shutdown_event, ports, services, control);
        if (again) {
            // The log files stop taking lines after rest mode; the old sunshine.log stays as its rotated copy.
            ps_diag_reopen();
            log_guard.reset();
            log_guard = logging::init(config::sunshine.min_log_level, config::sunshine.log_file);
            ps_diag_log("ProsperoSunshine: host starting the services anew\n");
            BOOST_LOG(warning) << "Starting the services anew"sv;
            shutdown_event->raise(true);
        } else {
            // What the filters held back is written before the host stops.
            file_filter.flush_next();
            klog_filter.flush_next();
            BOOST_LOG(info) << "ProsperoSunshine host shutting down"sv;
        }
        ps_diag_trace("stop the services and end the app (%s)\n", again ? "they start anew" : "the host stops");
        report_thread.request_stop();
        web_thread.request_stop();
        mdns_thread.request_stop();
        stats_thread.request_stop();
        upnp_thread.request_stop();
        proc::proc.terminate();
        ps_diag_trace("wait for the service threads to end\n");
        mdns_thread.join();
        http_thread.join();
        rtsp_thread.join();
        // The control socket closes last: whoever restarts the host waits for it, and a new host's encoder probe must not meet
        // this one's capture session.
        control_thread.request_stop();
        control_thread.join();
        report_thread.join();
        web_thread.join();
        // Last, so a router slow to answer never holds up the other services (src/net/upnp_client.cpp bounds its wait).
        if (upnp_thread.joinable()) upnp_thread.join();
        if (again) {
            shutdown_event->reset();
            while (!std::all_of(ports.begin(), ports.end(), prospero::port_free)) std::this_thread::sleep_for(2s);
        }
    }
    task_pool.stop();
    task_pool.join();
    ps_diag_log("ProsperoSunshine: host stopped\n");
    return 0;
}
