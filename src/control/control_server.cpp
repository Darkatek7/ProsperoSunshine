// SPDX-License-Identifier: GPL-3.0-only
#include "control/control_server.hpp"
#include "control/autoload_host.hpp"
#include "apps/app_access.hpp"
#include "apps/titles.hpp"
#include "control/data_location_host.hpp"
#include "control/file_bridge.hpp"
#include "control/menu_access.hpp"
#include "control/stream_history.hpp"
#include "control/stream_list.hpp"
#include "control/http_guard.hpp"
#include "control/link_trace.hpp"
#include "control/seat_list.hpp"
#include "control/uuid_lines.hpp"
#include "input/haptic_block.hpp"
#include "input/profile_list_edit.hpp"
#include "host_control.hpp"
#include "net/exposure.hpp"
#include "sunshine/platform_ps5.hpp"
#include "sunshine/video_ps5.hpp"
#include "video/frame_pacing.hpp"
#include "web/web_login.hpp"
#include "platform/ps5/console_users.h"
#include "src/config.h"
#include "src/logging.h"
#include "src/network.h"
#include "src/platform/common.h"
#include "src/nvhttp.h"
#include "src/process.h"
#include "src/rtsp.h"
#include <algorithm>
#include <arpa/inet.h>
#include <cerrno>
#include <chrono>
#include <filesystem>
#include <fstream>
#include <map>
#include <netinet/in.h>
#include <optional>
#include <poll.h>
#include <sstream>
#include <sys/socket.h>
#include <thread>
#include <unistd.h>
#include <vector>
extern "C" {
#include "platform/ps5/diag.h"
}

using namespace std::literals;

namespace prospero {

namespace {
// A name in an answer line: Moonlight sends a device's name unchecked when it asks to pair, and a line break in it would
// add lines to the answer.
std::string one_line(std::string text) {
    for (char &c : text)
        if (static_cast<unsigned char>(c) < 0x20 || c == 0x7f) c = ' ';
    return text;
}

// A whole file, empty if it isn't there.
std::string read_whole(const std::filesystem::path &file) {
    std::ifstream in(file, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

// The keyboard pad's own list (input/title_profile.hpp), next to sunshine.conf as the input code reads it.
std::filesystem::path keyboard_list_file() {
    return std::filesystem::path(config::sunshine.config_file).parent_path() / "keyboard_profiles.txt";
}

// Where a title's keyboard profile comes from, as KEYBOARD names it.
std::string_view source_token(ProfileSource source) {
    switch (source) {
    case ProfileSource::list: return "list";
    case ProfileSource::title_id: return "title_id";
    case ProfileSource::store_concept: return "store_concept";
    case ProfileSource::name: return "name";
    case ProfileSource::chosen: return "default";
    }
    return "default";
}

// The paired devices by client certificate: uuid and name.
std::map<std::string, std::pair<std::string, std::string>> devices_by_cert() {
    std::map<std::string, std::pair<std::string, std::string>> devices;
    for (const auto &client : nvhttp::get_all_clients()) {
        const std::string uuid = client.value("uuid", "");
        const std::string cert = nvhttp::get_cert_by_uuid(uuid);
        if (!cert.empty()) devices[cert] = {uuid, one_line(client.value("name", ""))};
    }
    return devices;
}

long long seconds_since(std::chrono::steady_clock::time_point start, std::chrono::steady_clock::time_point now) {
    if (start.time_since_epoch().count() == 0) return 0;  // not recorded yet
    return std::chrono::duration_cast<std::chrono::seconds>(now - start).count();
}

// The capture channels that run, as stream_list.hpp reads them.
std::vector<CaptureFacts> capture_facts(std::map<std::string, int> *interruptions = nullptr) {
    std::vector<CaptureFacts> captures;
    for (auto &running : video::running_captures()) {
        if (interruptions) interruptions->merge(running.interruptions);
        captures.push_back(CaptureFacts{running.channel, running.cert, running.joined, running.width, running.height, running.fps,
                                        static_cast<int>(running.average / 1000), running.video_format, running.hdr});
    }
    return captures;
}

std::filesystem::path history_file() { return prospero::data_location::folder() / "stream_history.txt"; }
}

ControlServer::ControlServer(std::shared_ptr<safe::event_t<bool>> shutdown)
    : shutdown_(std::move(shutdown)), modes_(prospero::data_location::folder() / "device_modes.txt"),
      profiles_(prospero::data_location::folder() / "device_profiles.txt"),
      follow_size_(prospero::data_location::folder() / "device_follow_size.txt") {
    nvhttp::set_launch_listener([this](const nvhttp::launch_client_t &client) {
        modes_.remember(client.uuid, format_mode(client.width, client.height, client.fps));
    });
    std::ifstream file(history_file());
    history_.load(std::string(std::istreambuf_iterator<char>(file), {}));
}

ControlServer::~ControlServer() {
    nvhttp::set_launch_listener(nullptr);
}

std::string ControlServer::handle(const std::string &line, Caller caller) {
    std::lock_guard lock(mutex_);
    return handle_locked(line, caller);
}

void ControlServer::note_streams(bool stopping) {
    std::vector<StreamHistory::Live> live;
    const auto sessions = stopping ? std::vector<rtsp_stream::session_info_t>{} : rtsp_stream::session_infos();
    // Each stream's path over the last minutes (link_trace.hpp), by the same key as the history: a device's next stream
    // starts its graph anew.
    std::map<std::string, LinkTrace::Reading> links;
    std::map<std::string, LinkKey> link_keys;
    for (const auto &session : sessions) {
        if (session.client_cert.empty() || session.started.time_since_epoch().count() == 0) continue;
        const std::string key = session.client_cert + '@' + std::to_string(session.started.time_since_epoch().count());
        links[key] = {session.rtt_ms > 0 ? static_cast<int>(session.rtt_ms) : -1, static_cast<int>(session.recoveries)};
        link_keys[session.client_cert] = {key, remote_packet_size(session.packet_size)};
    }
    {
        const long long steady =
            std::chrono::duration_cast<std::chrono::seconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
        std::lock_guard lock(mutex_);
        links_.observe(links, steady);
        link_keys_ = std::move(link_keys);
    }
    if (!sessions.empty()) {
        const auto devices = devices_by_cert();
        std::map<std::string, int> interruptions;
        const auto captures = capture_facts(&interruptions);
        const auto now = std::chrono::steady_clock::now();
        for (const auto &session : sessions) {
            // Without a start it isn't told from the device's next stream yet; it has one within the second.
            if (session.client_cert.empty() || session.started.time_since_epoch().count() == 0) continue;
            const StreamFacts facts{session.client_cert, {}, session.width, session.height, session.fps, session.bitrate,
                                    session.video_format, session.dynamic_range > 0, seconds_since(session.started, now)};
            const Shown show = shown(facts, captures);
            StreamHistory::Live stream;
            // The same device's next stream has another start, so it is another record.
            stream.key = session.client_cert + '@' + std::to_string(session.started.time_since_epoch().count());
            StreamRecord &record = stream.now;
            record.seconds = facts.seconds;
            if (const auto device = devices.find(session.client_cert); device != devices.end()) {
                record.uuid = device->second.first;
                record.name = device->second.second;
            }
            if (const auto it = interruptions.find(session.client_cert); it != interruptions.end())
                record.capture_losses = it->second;
            record.mode = show.mode;
            record.video_format = show.video_format;
            record.hdr = show.hdr;
            record.kbps = show.kbps;
            record.sent_kbps = sent_rate_kbps(session.video_bytes, std::chrono::duration<double>(now - session.started).count());
            record.rtt_ms = session.rtt_ms > 0 ? static_cast<int>(session.rtt_ms) : -1;
            record.recoveries = static_cast<int>(session.recoveries);
            record.missing_frames = static_cast<int>(session.missing_frames);
            record.internet = remote_packet_size(session.packet_size);
            live.push_back(std::move(stream));
        }
    }
    const long long wall =
        std::chrono::duration_cast<std::chrono::seconds>(std::chrono::system_clock::now().time_since_epoch()).count();
    std::lock_guard lock(mutex_);
    const auto ended = history_.observe(live, wall);
    if (ended.empty()) return;
    // What sunshine.log keeps of a stream: how long it ran and how the path did, without who it was.
    for (const StreamRecord &record : ended) BOOST_LOG(info) << ended_line(record);
    // Through a temporary file: a host stopped in the middle leaves the old list, not half of one.
    auto temporary = history_file();
    temporary += ".new";
    {
        std::ofstream out(temporary, std::ios::trunc);
        out << history_.text();
        if (!out.flush()) return;
    }
    std::error_code ec;
    std::filesystem::rename(temporary, history_file(), ec);
}

// Once, on the first version with profiles: every device already paired keeps playing as it did, with the console asking
// who uses each controller and any profile allowed, now written down as "free" (the web page marks it risky). The marker
// file keeps it from running again, so a device paired later starts unset. Run on the first command that shows devices,
// when Sunshine has read its pairings.
void ControlServer::migrate_profiles() {
    if (profiles_migrated_) return;
    profiles_migrated_ = true;
    const auto marker = prospero::data_location::folder() / "device_profiles.migrated";
    std::error_code ec;
    if (std::filesystem::exists(marker, ec)) return;
    if (!profiles_.readable()) {
        // Not now: it would take the devices whose line it can't see for unset and give them a free choice.
        BOOST_LOG(warning) << "Control: device_profiles.txt can't be read, every device only watches"sv;
        return;
    }
    ProfileSet any;
    any.free = true;
    int kept = 0;
    for (const auto &client : nvhttp::get_all_clients()) {
        const std::string uuid = client.value("uuid", "");
        if (uuid.empty() || profiles_.get(uuid)) continue;
        profiles_.set(uuid, any);
        ++kept;
    }
    std::ofstream(marker) << "device profiles introduced; devices paired before kept a free choice\n";
    BOOST_LOG(info) << "Control: profiles introduced, "sv << kept << " device(s) paired before keep their free choice of profile"sv;
}

std::string ControlServer::handle_locked(const std::string &line, Caller caller) {
    auto &baseline = sent_[caller == Caller::web ? 1 : 0];
    std::istringstream in(line);
    std::string command;
    in >> command;
    if (command == "DEVICES" || command == "PROFILES" || command == "SETPROFILES") migrate_profiles();
    if (command == "STATUS") {
        const auto pending = nvhttp::get_pending_pairings().size();
        std::string answer = "OK running="s + (proc::proc.running() > 0 ? "1" : "0") +
                             " app=" + one_line(proc::proc.get_last_run_app_name()) + " pending=" + std::to_string(pending) +
                             " lan=" + (open_to_lan_ ? "1" : "0");
        // The client of the live stream; the name comes last because it may contain spaces.
        const auto client = rtsp_stream::session_count() > 0 ? nvhttp::get_last_launch_client() : nvhttp::launch_client_t{};
        return answer + " address=" + client.address + " client=" + one_line(client.name);
    }
    if (command == "PAIRINGS") {
        std::string out;
        for (const auto &p : nvhttp::get_pending_pairings()) out += "OK " + p.id + ' ' + one_line(p.name) + " " + p.address + '\n';
        return out + "END";
    }
    if (command == "PIN") {
        std::vector<std::string> args;
        for (std::string a; in >> a;) args.push_back(a);
        const auto pending = nvhttp::get_pending_pairings();
        // The name is the rest of the line, as it may hold spaces.
        const auto name_from = [&args](std::size_t first) {
            std::string joined;
            for (std::size_t i = first; i < args.size(); ++i) joined += (i > first ? " " : "") + args[i];
            return joined;
        };
        std::string id, pin, name;
        if (!args.empty() && args[0].size() <= 8) {  // PIN <pin> [name]: the only pending request
            if (pending.size() != 1) return "ERR pending=" + std::to_string(pending.size()) + ", use PIN <id> <pin>";
            id = pending.front().id;
            pin = args[0];
            name = args.size() > 1 ? name_from(1) : pending.front().name;
        } else if (args.size() >= 2) {
            id = args[0];
            pin = args[1];
            name = args.size() > 2 ? name_from(2) : "moonlight";
            if (caller == Caller::web && args.size() == 2) {
                for (const auto &request : pending)
                    if (request.id == id && !request.name.empty()) name = request.name;
            }
        } else {
            return "ERR usage: PIN <pin> [name] | PIN <id> <pin> [name]";
        }
        BOOST_LOG(info) << "Control: PIN submitted for a pending pairing"sv;
        return nvhttp::pin(id, pin, name) ? "OK paired" : "ERR pairing failed";
    }
    if (command == "CANCELPIN") {
        std::string id;
        in >> id;
        if (id.empty()) return "ERR usage: CANCELPIN <id>";
        // Moonlight gets a refusal at once instead of waiting for a PIN that never comes.
        if (!nvhttp::cancel_pairing(id)) return "ERR no such request";
        BOOST_LOG(info) << "Control: a pending pairing was denied"sv;
        return "OK cancelled";
    }
    if (command == "DEVICES") {
        // Every device with a running session streams, also one that joined another's stream.
        std::vector<std::string> live;
        for (const auto &session : rtsp_stream::session_infos()) live.push_back(session.client_cert);
        std::string out;
        for (const auto &client : nvhttp::get_all_clients()) {
            const std::string uuid = client.value("uuid", "");
            const std::string mode = modes_.mode(uuid);
            const std::string cert = live.empty() ? std::string() : nvhttp::get_cert_by_uuid(uuid);
            const bool streaming = !cert.empty() && std::find(live.begin(), live.end(), cert) != live.end();
            out += "OK " + uuid + (streaming ? " 1 " : " 0 ") + (mode.empty() ? "-" : mode) + ' ' + one_line(client.value("name", "")) +
                   '\n';
        }
        return out + "END";
    }
    if (command == "STREAMS") {
        const auto devices = devices_by_cert();
        const auto captures = capture_facts();
        const auto now = std::chrono::steady_clock::now();
        std::string out;
        std::map<std::string, SentSample> sent;
        for (const auto &session : rtsp_stream::session_infos()) {
            StreamFacts facts{session.client_cert,  session.address,       session.width,
                              session.height,       session.fps,           session.bitrate,
                              session.video_format, session.dynamic_range > 0, seconds_since(session.started, now),
                              session.gamepads};
            // The rate since the last STREAMS, or on the first since the session started.
            SentSample sample;
            if (const auto last = baseline.find(session.client_cert); last != baseline.end()) sample = last->second;
            facts.sent_kbps = sample.observe(session.started, now, session.video_bytes);
            facts.rtt_ms = session.rtt_ms > 0 ? static_cast<int>(session.rtt_ms) : -1;
            facts.recoveries = static_cast<int>(session.recoveries);
            if (!session.client_cert.empty()) sent[session.client_cert] = sample;
            const auto device = devices.find(session.client_cert);
            const bool known = device != devices.end();
            out += stream_line(facts, captures, known ? device->second.first : std::string(),
                               known ? device->second.second : std::string()) +
                   '\n';
        }
        baseline = std::move(sent);  // sessions that ended drop out
        return out + "END";
    }
    if (command == "HISTORY") {
        std::string out;
        for (auto record = history_.records().rbegin(); record != history_.records().rend(); ++record)
            out += "OK " + history_line(*record) + '\n';
        return out + "END";
    }
    if (command == "LINKS") {
        const auto devices = devices_by_cert();
        std::string out;
        for (const auto &[cert, link] : link_keys_) {
            const auto device = devices.find(cert);
            out += "OK " + link_line(device == devices.end() ? std::string() : device->second.first, link.internet, links_.samples(link.key)) +
                   '\n';
        }
        return out + "END";
    }
    if (command == "SEATS") {
        ps_console_user users[max_profiles];
        const int count = ps_console_users(users, static_cast<int>(max_profiles));
        // Without the console's profiles the controllers are still worth showing.
        std::vector<uint32_t> ids;
        for (int i = 0; i < count; ++i) ids.push_back(users[i].id);
        return seats_answer(platf::seat_facts(ids));
    }
    if (command == "RELEASEPADS") {
        std::string uuid;
        in >> uuid;
        if (uuid.empty()) return "ERR usage: RELEASEPADS <uuid>";
        const std::string cert = nvhttp::get_cert_by_uuid(uuid);
        if (cert.empty()) return "ERR no such device";
        // Its stream goes on; each controller is added again at its next use (platform_ps5.hpp).
        // The answer is what happened (input/pad_release.hpp): one the console refused to remove is still on it, and the
        // same command tries it again.
        const ReleaseCount count = platf::release_pads(cert);
        if (count.released || count.refused)
            BOOST_LOG(info) << "Control: "sv << count.released << " controller(s) of one device taken off the console, "sv
                            << count.refused << " the console didn't remove"sv;
        return release_answer(count);
    }
    if (command == "PASS") {
        std::string word, uuid;
        in >> word >> uuid;
        const auto action = parse_pass_action(word);
        if (!action || uuid.empty()) return "ERR usage: PASS <ACCEPT|DECLINE|TAKEBACK> <guest uuid>";
        const std::string cert = nvhttp::get_cert_by_uuid(uuid);
        if (cert.empty()) return "ERR no such device";
        // Passing the controller (input/pass_control.hpp): the web page's Accept, Decline and Take back, for the request or
        // turn of that guest only, so a button drawn for one request doesn't answer the next.
        return pass_answer_line(*action, platf::pass_command(*action, cert));
    }
    if (command == "ENDSTREAM") {
        std::string uuid;
        in >> uuid;
        if (uuid.empty()) return "ERR usage: ENDSTREAM <uuid>";
        const std::string cert = nvhttp::get_cert_by_uuid(uuid);
        if (cert.empty()) return "ERR no such device";
        const auto sessions = rtsp_stream::session_infos();
        if (std::none_of(sessions.begin(), sessions.end(), [&](const auto &s) { return s.client_cert == cert; }))
            return "ERR not streaming";
        // As a quit from that device while another streams (patch 0012): its sessions and gamepads end, the game and the
        // other devices' streams go on. It stays paired and may connect again.
        rtsp_stream::terminate_sessions_by_cert(cert);
        BOOST_LOG(info) << "Control: one device's stream was ended"sv;
        return "OK ended";
    }
    if (command == "RENAME") {
        std::string uuid, name;
        in >> uuid;
        std::getline(in >> std::ws, name);  // the rest of the line, as it may hold spaces
        if (uuid.empty() || name.empty()) return "ERR usage: RENAME <uuid> <name>";
        if (!nvhttp::rename_client(uuid, name)) return "ERR no such device";
        BOOST_LOG(info) << "Control: a paired device was renamed"sv;
        return "OK renamed";
    }
    if (command == "UNPAIR") {
        std::string uuid;
        in >> uuid;
        const std::string cert = nvhttp::get_cert_by_uuid(uuid);
        if (cert.empty() || !nvhttp::unpair_client(uuid)) return "ERR no such device";
        // Removing the pairing only stops new requests. A running stream of this device ends here, and a launch it was
        // granted before, waiting for its client or in the middle of its RTSP handshake, starts none (Sunshine patch 0046).
        rtsp_stream::revoke_client(cert);
        modes_.forget(uuid);
        profiles_.forget(uuid);
        follow_size_.forget(uuid);
        // The web page names devices by uuid in its lists too.
        prospero::change_uuid_lines(prospero::data_location::folder() / "web_trusted.txt", {uuid}, false);
        prospero::change_uuid_lines(prospero::data_location::folder() / "web_risk_ack.txt", {uuid}, false);
        DeviceSeats(prospero::data_location::folder() / "device_seats.txt").forget(uuid);
        BOOST_LOG(info) << "Control: a paired device was removed"sv;
        return "OK removed";
    }
    if (command == "USERS") {
        ps_console_user users[max_profiles];
        const int count = ps_console_users(users, static_cast<int>(max_profiles));
        if (count < 0) return "ERR the console's profiles can't be read (" + std::to_string(-count) + ")";
        std::string out;
        for (int i = 0; i < count; ++i) out += "OK " + format_user_id(users[i].id) + ' ' + one_line(users[i].name) + '\n';
        return out + "END";
    }
    if (command == "PROFILES") {
        if (!profiles_.readable()) return "ERR device_profiles.txt can't be read, every device only watches";
        std::string out;
        for (const auto &[uuid, set] : profiles_.all()) out += "OK " + uuid + ' ' + format_profiles(set) + '\n';
        return out + "END";
    }
    if (command == "SETPROFILES") {
        std::string uuid, text, extra;
        in >> uuid >> text;
        if (uuid.empty() || text.empty() || (in >> extra)) return "ERR usage: SETPROFILES <uuid> <profiles|unset>";
        if (nvhttp::get_cert_by_uuid(uuid).empty()) return "ERR no such device";
        if (text == "unset") {
            if (!profiles_.set(uuid, std::nullopt)) return "ERR the profiles could not be saved";
            BOOST_LOG(info) << "Control: a paired device's profiles were unset"sv;
            return "OK saved";
        }
        const auto set = parse_profiles(text);
        if (!set) return "ERR the profiles are not valid";
        if (!set->users.empty()) {
            ps_console_user users[max_profiles];
            const int count = ps_console_users(users, static_cast<int>(max_profiles));
            if (count < 0) return "ERR the console's profiles can't be read";
            for (const uint32_t id : set->users) {
                if (std::none_of(users, users + count, [id](const ps_console_user &u) { return u.id == id; }))
                    return "ERR no profile " + format_user_id(id) + " on this console";
            }
        }
        const auto before = profiles_.get(uuid);
        if (!profiles_.set(uuid, set)) return "ERR the profiles could not be saved";
        // A controller of the device sitting in a profile taken away leaves it and watches until a press joins it as one
        // the device still has; the stream goes on. Profiles added apply at the next press or switch.
        if (!before || !(*before == *set)) {
            // What it got beside what it had; coming from a free choice (or none set), a list takes away, adds nothing.
            // Only a device with a running session hears of them: one whose stream ended is told nothing.
            const std::string cert = nvhttp::get_cert_by_uuid(uuid);
            const auto sessions = rtsp_stream::session_infos();
            const bool streams = std::any_of(sessions.begin(), sessions.end(), [&](const auto &s) { return s.client_cert == cert; });
            std::vector<uint32_t> added;
            if (streams && before && !before->free)
                for (const uint32_t id : set->users)
                    if (std::find(before->users.begin(), before->users.end(), id) == before->users.end()) added.push_back(id);
            platf::profiles_changed(cert, added);
        }
        // No ids or names in the log: it goes into the report people post.
        BOOST_LOG(info) << "Control: a paired device's profiles were set ("sv
                        << (set->free ? "free choice"s
                            : set->none() ? "none"s
                            : set->users.empty() ? "guest only"s
                                                 : std::to_string(set->users.size()) + " profile(s)" + (set->guest ? " and guest" : ""))
                        << ')';
        return "OK saved";
    }
    // Whether devices follow the console's output size when a game takes 1440p or 4K away (device_follow_size.hpp): the
    // default first, as "default" is no uuid.
    if (command == "FOLLOWSIZE") {
        std::string out = "OK default "s + format_follow_size(config::ps5.follow_output_size) + '\n';
        for (const auto &[uuid, on] : follow_size_.all()) out += "OK " + uuid + ' ' + format_follow_size(on) + '\n';
        return out + "END";
    }
    if (command == "SETFOLLOWSIZE") {
        std::string uuid, text, extra;
        in >> uuid >> text;
        if (uuid.empty() || text.empty() || (in >> extra)) return "ERR usage: SETFOLLOWSIZE <uuid> <on|off|unset>";
        if (nvhttp::get_cert_by_uuid(uuid).empty()) return "ERR no such device";
        std::optional<bool> on;
        if (text != "unset") {
            on = parse_follow_size(text);
            if (!on) return "ERR usage: SETFOLLOWSIZE <uuid> <on|off|unset>";
        }
        if (!follow_size_.set(uuid, on)) return "ERR the setting could not be saved";
        BOOST_LOG(info) << "Control: a paired device "sv
                        << (!on ? "follows the default for the output's size"sv
                            : *on ? "follows the output's size"sv
                                  : "keeps its size when the output changes"sv);
        return "OK saved";
    }
    // Apps the operator hides from devices they don't trust (app_access.hpp, issue 36): every installed title, then the
    // hidden IDs of titles no longer installed, so that they can be shown again.
    if (command == "APPS") {
        std::vector<std::string> hidden;
        {
            std::scoped_lock lock(uuid_lines_mutex());
            hidden = read_uuid_lines(prospero::data_location::folder() / "hidden_apps.txt");
        }
        const auto is_hidden = [&hidden](const std::string &id) { return std::find(hidden.begin(), hidden.end(), id) != hidden.end(); };
        std::string out;
        std::vector<std::string> listed;
        for (const auto &title : console_titles()) {
            if (!title_id_valid(title.id)) continue;
            out += "OK " + title.id + (is_hidden(title.id) ? " hidden " : " shown ") + one_line(title.name) + '\n';
            listed.push_back(title.id);
        }
        for (const auto &id : hidden)
            if (std::find(listed.begin(), listed.end(), id) == listed.end()) out += "OK " + id + " hidden\n";
        return out + "END";
    }
    if (command == "SETAPPS") {
        std::string id, state, extra;
        in >> id >> state;
        if (!title_id_valid(id) || (state != "hidden" && state != "shown") || (in >> extra))
            return "ERR usage: SETAPPS <title id> <hidden|shown>";
        if (!change_uuid_lines(prospero::data_location::folder() / "hidden_apps.txt", {id}, state == "hidden"))
            return "ERR the list could not be saved";
        // No title in the log: it goes into the report people post.
        BOOST_LOG(info) << "Control: an app was "sv << (state == "hidden" ? "hidden from"sv : "shown again to"sv) << " devices that aren't trusted"sv;
        return "OK saved";
    }
    // The keyboard pad's profile by game (docs/keyboard-profiles.md), for the web page's Apps tab: the settings as
    // sunshine.conf has them now, the player's own profiles, then what each installed title gets and why.
    if (command == "KEYBOARD") {
        const auto settings = config::parse_config(read_whole(config::sunshine.config_file));
        const auto setting = [&settings](const std::string &key) {
            const auto it = settings.find(key);
            return it == settings.end() ? std::string() : it->second;
        };
        const Profile chosen = parse_profile(setting("keyboard_mouse_profile")).value_or(Profile::standard);
        const bool by_game = setting("keyboard_mouse_profile_by_game") == "1";
        const bool pad_on = keyboard_pad_enabled(setting("keyboard_mouse_pad"));
        const ProfileList list = parse_profile_list(read_whole(keyboard_list_file()));
        std::string out = "OK default="s + std::string(profile_name(chosen)) + " bygame=" + (by_game ? "1" : "0") +
                          " pad=" + (pad_on ? "1" : "0") + " problems=" + std::to_string(list.problems.size()) + '\n';
        std::vector<std::string> own;
        for (const auto &[name, profile] : list.own) own.push_back(name);
        std::sort(own.begin(), own.end());
        for (const auto &name : own) out += "OK own=" + name + '\n';
        for (const auto &title : console_titles()) {
            if (!console_title_id(title.id)) continue;
            // As the input code picks it (Sunshine patch 0018): the list, then with by_game the title map.
            const auto meta = read_title_meta("/user", title.id);
            const uint32_t concept_id = meta ? meta->concept_id : 0;
            const std::string english = meta ? meta->english : "";
            const auto choice = choose_profile(title.id, concept_id, english, list, chosen, by_game);
            // What it would get without a line of its own: the page's "Automatic".
            const auto automatic = choose_profile(title.id, concept_id, english, {}, chosen, by_game);
            const auto line = list.titles.find(title.id);
            const std::string named = line != list.titles.end() && profile_for_title(list, line->second) ? line->second : "-";
            out += "OK title=" + title.id + " named=" + named +
                   " gets=" + (choice.own ? choice.own->name : std::string(profile_name(choice.profile))) +
                   " from=" + std::string(source_token(choice.source)) + " auto=" + std::string(profile_name(automatic.profile)) +
                   " autofrom=" + std::string(source_token(automatic.source)) + " name=" + one_line(title.name) + '\n';
        }
        return out + "END";
    }
    if (command == "SETKEYBOARD") {
        std::string id, profile, extra;
        in >> id >> profile;
        if (!console_title_id(id) || profile.empty() || (in >> extra)) return "ERR usage: SETKEYBOARD <title id> <profile|unset>";
        std::transform(profile.begin(), profile.end(), profile.begin(),
                       [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
        if (profile == "unset") profile.clear();
        std::string name;
        if (!profile.empty())
            for (const auto &title : console_titles())
                if (title.id == id) name = title.name;
        // Requests take turns (handle), so nothing else changes the file in between; the host itself only adds to it at its start.
        const auto file = keyboard_list_file();
        const std::string text = read_whole(file);
        if (!profile.empty() && !profile_for_title(parse_profile_list(text), profile)) return "ERR no profile " + one_line(profile);
        const std::string changed = with_title_profile(text, id, profile, name);
        if (changed != text) {
            // Through a temporary file: the input code reads this one whenever the game in front changes.
            auto temporary = file;
            temporary += ".new";
            {
                std::ofstream out(temporary, std::ios::binary | std::ios::trunc);
                out << changed;
                if (!out.flush()) return "ERR keyboard_profiles.txt could not be written";
            }
            std::error_code ec;
            std::filesystem::rename(temporary, file, ec);
            if (ec) return "ERR keyboard_profiles.txt could not be written";
        }
        profile_list_edited = true;
        // No title in the log: it goes into the report people post.
        BOOST_LOG(info) << "Control: a title's keyboard profile was "sv << (profile.empty() ? "taken away"sv : "set"sv);
        return "OK saved";
    }
    if (command == "MENUS") {
        const auto menus = read_menu_profiles(prospero::data_location::folder() / "menu_profiles.txt");
        return "OK " + (menus ? format_menu_profiles(*menus) : "unset"s);
    }
    if (command == "SETMENUS") {
        std::string text, extra;
        in >> text;
        if (text.empty() || (in >> extra)) return "ERR usage: SETMENUS <profiles|unset>";
        std::optional<MenuProfiles> menus;
        if (text != "unset") {
            menus = parse_menu_profiles(text);
            if (!menus) return "ERR the profiles are not valid";
        }
        if (menus && !menus->users.empty()) {
            ps_console_user users[max_profiles];
            const int count = ps_console_users(users, static_cast<int>(max_profiles));
            if (count < 0) return "ERR the console's profiles can't be read";
            for (const uint32_t id : menus->users) {
                if (std::none_of(users, users + count, [id](const ps_console_user &u) { return u.id == id; }))
                    return "ERR no profile " + format_user_id(id) + " on this console";
            }
        }
        if (!write_menu_profiles(prospero::data_location::folder() / "menu_profiles.txt", menus))
            return "ERR menu_profiles.txt could not be written";
        // No ids or names in the log: it goes into the report people post.
        BOOST_LOG(info) << "Control: the console's menus "sv
                        << (!menus ? "are no longer chosen, the host's role decides PS and Create"s
                                   : "are for " + std::to_string(menus->users.size()) + " profile(s)");
        return "OK saved";
    }
    if (command == "REPORT") {
        if (!report_listening_) return "ERR report port not open";
        report_until_ = std::chrono::steady_clock::now().time_since_epoch().count() +
                        std::chrono::duration_cast<std::chrono::steady_clock::duration>(report_window).count();
        return "OK port=" + std::to_string(report_port);
    }
    if (command == "AUTOLOAD") {
        std::string action;
        in >> action;
        if (action.empty()) return autoload_host::status();
        if (action != "ON" && action != "OFF") return "ERR usage: AUTOLOAD [ON|OFF]";
        BOOST_LOG(info) << "Control: autoload "sv << action;
        return autoload_host::set(action == "ON");
    }
    if (command == "FILE" || command == "INSTALL") {
        // For the app on the console only: not for the web page, and not over the LAN switch.
        if (!file_bridge::allowed(caller == Caller::web, client_local_)) return "ERR local clients only";
        std::string rest;
        std::getline(in >> std::ws, rest);
        return command == "FILE" ? file_bridge::file(rest, {}, data_location::folder()) : file_bridge::install(rest == "CHECK");
    }
    if (command == "DATALOCATION") {
        // Where the data is may be asked by anyone; a change only by the app on this console, as FILE.
        std::string rest;
        std::getline(in >> std::ws, rest);
        return data_location::command(rest, file_bridge::allowed(caller == Caller::web, client_local_));
    }
    if (command == "HAPTICS") {
        std::string action, extra;
        in >> action;
        if (in >> extra) return "ERR usage: HAPTICS [CLEAR]";
        const std::string answer = haptic_block::command(platf::appdata() / "haptic_blocked", action, haptic_block::faulted);
        if (answer.starts_with("OK cleared")) BOOST_LOG(info) << "Control: the block of the haptic channel was cleared"sv;
        return answer;
    }
    if (command == "RELISTEN") {
        ps_diag_trace("RELISTEN from the control socket: the services start anew\n");
        relisten_ = true;
        return "OK";
    }
    if (command == "WEBLOGIN") {
        std::string action, user;
        in >> action;
        if (action.empty())
            return "OK user=" + web_login::stored_user() + " enabled=" + (web_login::enabled() ? "1" : "0");
        if (action == "ON" || action == "OFF") {
            const bool on = action == "ON";
            if (!on && web_login::stored_user().empty()) return "OK off";  // off already
            const std::string problem = web_login::set_enabled(on);
            if (!problem.empty()) return "ERR " + problem;
            BOOST_LOG(info) << "Control: the web page was turned "sv << (on ? "on"sv : "off"sv);
            return on ? "OK on" : "OK off";
        }
        if (action == "FORGET") {
            web_login::forget();
            BOOST_LOG(info) << "Control: the web page's login was removed"sv;
            return "OK forgotten";
        }
        if (action != "SET") return "ERR usage: WEBLOGIN [SET <user> <password> | ON | OFF | FORGET]";
        in >> user;
        std::string password;
        std::getline(in, password);
        if (!password.empty() && password.front() == ' ') password.erase(0, 1);  // the one space after the name
        const std::string problem = web_login::set(user, password);
        if (!problem.empty()) return "ERR " + problem;
        BOOST_LOG(info) << "Control: the web page's login was set"sv;
        return "OK set";
    }
    if (command == "PROBE") {
        // The firmware probe stops the host, and with it any stream, so not while one runs. It runs as its own payload:
        // it asks STATUS again, quits this host and starts the installed one at the end (docs/firmware-probe.md).
        if (rtsp_stream::session_count() > 0) return "ERR a stream is running";
        std::string detail;
        if (!host_control::send_elf(host_control::kProbe, detail)) return "ERR " + detail;
        BOOST_LOG(info) << "Control: the firmware probe was sent to the ELF loader"sv;
        return "OK started";
    }
    if (command == "QUIT") {
        ps_diag_trace("QUIT from the control socket: the host stops\n");
        shutdown_->raise(true);
        return "OK bye";
    }
    return "ERR unknown command";
}

// The app's diagnostic report for a phone or PC. A title may not listen on the network (bind fails with
// EACCES), so the host does, and only answers while the app's page keeps asking for it.
void ControlServer::run_report(std::stop_token stop) {
    const int listener = socket(AF_INET, SOCK_STREAM, 0);
    if (listener < 0) return;
    int one = 1;
    setsockopt(listener, SOL_SOCKET, SO_REUSEADDR, &one, sizeof one);
    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(report_port);
    addr.sin_addr.s_addr = htonl(INADDR_ANY);
    ps_diag_trace("bind the report port TCP %u\n", static_cast<unsigned>(report_port));
    if (bind(listener, reinterpret_cast<sockaddr *>(&addr), sizeof addr) || listen(listener, 4)) {
        BOOST_LOG(warning) << "Report port "sv << report_port << " failed to bind"sv;
        close(listener);
        return;
    }
    report_listening_ = true;
    while (!stop.stop_requested()) {
        pollfd pfd{listener, POLLIN, 0};
        if (poll(&pfd, 1, 250) <= 0) continue;
        sockaddr_in peer{};
        socklen_t peer_size = sizeof peer;
        const int client = accept(listener, reinterpret_cast<sockaddr *>(&peer), &peer_size);
        if (client < 0) {
            std::this_thread::sleep_for(100ms);  // no busy loop on a socket lost to rest mode
            continue;
        }
        // Only to the LAN and Tailscale, as the web page: the port isn't forwarded, but a DMZ or an open firewall reaches it,
        // and a stranger's idle connection would hold up the owner's phone for its read wait.
        char text[INET_ADDRSTRLEN] = {};
        const bool home = inet_ntop(AF_INET, &peer.sin_addr, text, sizeof text) && net::from_address(text) != net::WAN;
        if (exposure::report_allowed(home, std::chrono::steady_clock::now().time_since_epoch().count() < report_until_)) {
            setsockopt(client, SOL_SOCKET, SO_NOSIGPIPE, &one, sizeof one);
            // The request does not matter; reading it keeps the close from resetting the answer.
            pollfd cfd{client, POLLIN, 0};
            char request[2048];
            if (poll(&cfd, 1, 500) > 0) (void)!recv(client, request, sizeof request, 0);
            std::ostringstream body;
            body << std::ifstream(platf::appdata() / "diagnostics.txt", std::ios::binary).rdbuf();
            const std::string text = body.str();
            const std::string answer = "HTTP/1.1 200 OK\r\nContent-Type: text/plain; charset=utf-8\r\nContent-Length: " +
                                       std::to_string(text.size()) + "\r\nConnection: close\r\n\r\n" + text;
            for (size_t sent = 0; sent < answer.size();) {
                const ssize_t n = send(client, answer.data() + sent, answer.size() - sent, 0);
                if (n <= 0) break;
                sent += static_cast<size_t>(n);
            }
        }
        close(client);
    }
    close(listener);
}

void ControlServer::run(std::stop_token stop) {
    const int listener = socket(AF_INET, SOCK_STREAM, 0);
    if (listener < 0) return;
    int one = 1;
    setsockopt(listener, SOL_SOCKET, SO_REUSEADDR, &one, sizeof one);
    // The socket has no authentication: only the PS5 app on the console reaches it, unless the
    // development switch file exists.
    std::error_code ec;
    const bool lan = std::filesystem::exists(platf::appdata() / "control_lan", ec);
    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(port);
    addr.sin_addr.s_addr = htonl(lan ? INADDR_ANY : INADDR_LOOPBACK);
    ps_diag_trace("bind the control port TCP %u\n", static_cast<unsigned>(port));
    if (bind(listener, reinterpret_cast<sockaddr *>(&addr), sizeof addr) || listen(listener, 2)) {
        BOOST_LOG(error) << "Control socket failed to bind port "sv << port;
        close(listener);
        return;
    }
    open_to_lan_ = lan;
    if (lan) {
        BOOST_LOG(warning) << "Control socket on port "sv << port << " is open to the LAN (development switch "sv
                           << (platf::appdata() / "control_lan").string()
                           << "): anyone in the network can pair devices, change the web page's login and stop the host. "
                              "Delete the file unless you develop on a network you trust."sv;
    } else {
        BOOST_LOG(info) << "Control socket on port "sv << port << " (local only)"sv;
    }
    while (!stop.stop_requested()) {
        pollfd pfd{listener, POLLIN, 0};
        if (poll(&pfd, 1, 250) <= 0) continue;
        sockaddr_in peer{};
        socklen_t peer_size = sizeof peer;
        const int client = accept(listener, reinterpret_cast<sockaddr *>(&peer), &peer_size);
        if (client < 0) {
            std::this_thread::sleep_for(100ms);
            continue;
        }
        client_local_ = peer.sin_addr.s_addr == htonl(INADDR_LOOPBACK);
        setsockopt(client, SOL_SOCKET, SO_NOSIGPIPE, &one, sizeof one);
        std::string buffer;
        char chunk[16384];
        bool refused = false;
        // One client at a time; requests are short and rare. A client that sends nothing for a while is let go, so one idle
        // connection (with control_lan, anyone's in the network) can't keep the app and the web page out for good.
        auto last_seen = std::chrono::steady_clock::now();
        while (!stop.stop_requested()) {
            pollfd cfd{client, POLLIN, 0};
            if (poll(&cfd, 1, 250) <= 0) {
                if (std::chrono::steady_clock::now() - last_seen > idle_limit) break;
                continue;
            }
            const ssize_t n = recv(client, chunk, sizeof chunk, 0);
            if (n <= 0) break;
            last_seen = std::chrono::steady_clock::now();
            buffer.append(chunk, static_cast<size_t>(n));
            for (size_t nl; (nl = buffer.find('\n')) != std::string::npos;) {
                std::string line = buffer.substr(0, nl);
                buffer.erase(0, nl + 1);
                if (!line.empty() && line.back() == '\r') line.pop_back();
                if (control::http_request_line(line)) {
                    // A browser: its POST body would run as commands (http_guard.hpp). Nothing is answered.
                    BOOST_LOG(warning) << "Control socket: an HTTP request was refused, the connection closed"sv;
                    refused = true;
                    break;
                }
                const std::string answer = handle(line) + '\n';
                for (size_t sent = 0; sent < answer.size();) {
                    const ssize_t count = send(client, answer.data() + sent, answer.size() - sent, 0);
                    if (count <= 0) break;
                    sent += static_cast<size_t>(count);
                }
            }
            // A command may take long (PIN waits for Moonlight): the idle time counts from its answer.
            last_seen = std::chrono::steady_clock::now();
            if (refused || buffer.size() > largest_request) break;
        }
        close(client);
    }
    close(listener);
}

}
