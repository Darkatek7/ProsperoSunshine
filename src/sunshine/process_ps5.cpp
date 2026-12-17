// SPDX-License-Identifier: GPL-3.0-only
// Replaces Sunshine's process.cpp. The host offers the live PS5 screen and the console's installed games. "Launching" the
// screen starts nothing, it only marks a session as running so nvhttp/stream can proceed. A game starts unless another title
// is in front. Nothing here closes a game by default, because that would lose unsaved progress: ending a session leaves it
// running. Only with close_game_on_quit in sunshine.conf does Moonlight's Terminate App close the game the session started.
#include "apps/app_access.hpp"
#include "control/data_location_host.hpp"
#include "apps/launch_refusal.hpp"
#include "apps/profile_card.hpp"
#include "apps/quit_policy.hpp"
#include "apps/titles.hpp"
#include "control/device_profiles.hpp"
#include "control/menu_access.hpp"
#include "control/uuid_lines.hpp"
#include "platform/ps5/console_users.h"
#include "platform/ps5/profile_seat.h"
#include "platform/ps5/title_launch.h"
#include "sunshine/platform_ps5.hpp"
#include "src/config.h"
#include "src/logging.h"
#include "src/nvhttp.h"
#include "src/process.h"
#include <algorithm>
#include <array>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <mutex>
#include <optional>
#include <string>
#include <string_view>
#include <thread>
#include <utility>

using namespace std::literals;

// assets/ps5_screen.png, embedded by CMakeLists.txt.
extern const unsigned char prospero_cover_png[];
extern const std::size_t prospero_cover_png_size;

namespace proc {
proc_t proc;

namespace {
constexpr int screen_app_id = 1;

bool trusted_with_apps(const std::string &cert);

std::filesystem::path cover_path() { return platf::appdata() / "assets" / "ps5_screen.png"; }

// Clients fetch box art for every app; an empty answer makes some (Moonlight Web) drop the list.
void install_cover() {
    std::error_code ec;
    const auto path = cover_path();
    if (std::filesystem::file_size(path, ec) == prospero_cover_png_size) return;
    std::filesystem::create_directories(path.parent_path(), ec);
    std::ofstream(path, std::ios::binary)
        .write(reinterpret_cast<const char *>(prospero_cover_png), static_cast<std::streamsize>(prospero_cover_png_size));
}

ctx_t make_app(std::string name, int id) {
    ctx_t app{};
    app.name = std::move(name);
    app.id = std::to_string(id);
    app.elevated = false;
    app.auto_detach = true;
    app.wait_all = false;
    app.exit_timeout = 5s;
    return app;
}

// The app IDs of the titles all_apps() read last, and when. The cards check their IDs against them, and Moonlight asks for
// every card's picture right after the app list: a fresh look at every title's param.json for each picture held up the
// HTTPS server, which answers one request at a time. Under their own lock: ANNOUNCE asks from the RTSP thread.
std::mutex titles_mutex;
std::vector<int> title_ids;
std::optional<std::chrono::steady_clock::time_point> titles_read;
constexpr auto titles_kept = 30s;

void remember_titles(const std::vector<prospero::Title> &titles) {
    std::vector<int> ids;
    for (const auto &title : titles) ids.push_back(title.app_id);
    std::lock_guard lock(titles_mutex);
    title_ids = std::move(ids);
    titles_read = std::chrono::steady_clock::now();
}

// A game installed in the last few seconds may be missing: its ID is checked again once these are older.
std::vector<int> recent_title_ids() {
    {
        std::lock_guard lock(titles_mutex);
        if (titles_read && std::chrono::steady_clock::now() - *titles_read < titles_kept) return title_ids;
    }
    remember_titles(prospero::console_titles());
    std::lock_guard lock(titles_mutex);
    return title_ids;
}

// A game keeps its title ID in cmd.
std::vector<ctx_t> all_apps() {
    std::vector<ctx_t> apps;
    // Moonlight sorts by name and shows no order of the host's. The space, which it doesn't trim or show, puts this one first.
    apps.push_back(make_app(" PS5 Screen", screen_app_id));
    const auto titles = prospero::console_titles();
    remember_titles(titles);
    for (const auto &title : titles) {
        auto app = make_app(title.name, title.app_id);
        app.cmd = title.id;
        app.image_path = title.cover.string();
        apps.push_back(std::move(app));
    }
    return apps;
}

using ProfileUsers = std::array<ps_console_user, prospero::max_profiles>;
constexpr uint32_t profile_app_namespace = 0x40000000;
constexpr uint32_t profile_app_occupied = 0x20000000;
constexpr uint32_t profile_app_key_mask = 0x1fffffff;

int list_profile_users(ProfileUsers &users) {
    return std::max(0, ps_console_users(users.data(), static_cast<int>(users.size())));
}

// The profile's ID and its name: Moonlight keeps a card's picture by its app ID, so a renamed profile gets a new one. A
// new picture of the profile keeps the ID, and Moonlight may show the old one until its box art is fetched anew.
uint32_t profile_app_key(const ps_console_user &user) {
    uint32_t hash = 2166136261u;
    for (unsigned int shift = 0; shift < 32; shift += 8) {
        hash = (hash ^ ((user.id >> shift) & 0xffu)) * 16777619u;
    }
    for (const char c : std::string_view(user.name, strnlen(user.name, sizeof user.name))) {
        hash = (hash ^ static_cast<unsigned char>(c)) * 16777619u;
    }
    return hash & profile_app_key_mask;
}

int profile_app_id(const ps_console_user &user, bool busy) {
    // Moonlight caches artwork by app ID. A change in availability needs a different cover ID.
    const auto occupied = busy ? profile_app_occupied : 0u;
    return static_cast<int>(profile_app_namespace | occupied | profile_app_key(user));
}

// Whether a profile gets a card: no other profile shares its key, and neither of its IDs is a game's, which keeps its own.
bool has_card(const ps_console_user &user, const ProfileUsers &users, int count, const std::vector<int> &titles) {
    const uint32_t key = profile_app_key(user);
    const auto same_key = [key](const auto &other) { return profile_app_key(other) == key; };
    if (std::count_if(users.begin(), users.begin() + count, same_key) != 1) return false;
    return std::none_of(titles.begin(), titles.end(),
                        [&user](int id) { return id == profile_app_id(user, false) || id == profile_app_id(user, true); });
}

std::optional<ps_console_user> find_profile_user(int app_id) {
    const auto flags = static_cast<uint32_t>(app_id) & ~(profile_app_occupied | profile_app_key_mask);
    if (flags != profile_app_namespace) return std::nullopt;
    ProfileUsers users{};
    const int count = list_profile_users(users);
    const uint32_t key = static_cast<uint32_t>(app_id) & profile_app_key_mask;
    const auto found =
        std::find_if(users.begin(), users.begin() + count, [key](const auto &user) { return profile_app_key(user) == key; });
    if (found == users.begin() + count || !has_card(*found, users, count, recent_title_ids())) return std::nullopt;
    return *found;
}

// The settings app ends itself when this file appears. It has to go first: a title started while it is alive once blocked
// every later start until a restart (STATUS.md).
constexpr auto settings_app = "PPSA47989"sv;
constexpr auto settings_app_quit = "/data/prosperosunshine/app.quit";
// Where a title has no /data (9.60), the app sees this one as /app0/app.quit. It may not delete it, so the host does.
constexpr auto settings_app_quit_install = "/data/homebrew/PPSA47989/app.quit";
constexpr int launch_mount_busy = static_cast<int>(0x80940033);
// "!isBigApp() || usercount > 0" in SceLncService's log: nobody is signed in (10.20).
constexpr int launch_no_user = static_cast<int>(0x8094000A);

// For close_game_on_quit: the game the last session started or found in front, with its app for /resume, the certificate of
// the device whose launch did so, and the game Terminate App closed last. The HTTPS thread, the stream's end (patch 0006) and
// its timer (patch 0007) reach these.
std::mutex quit_mutex;
std::string session_game, session_game_cert, closed_game;
int session_app_id = 0;
ctx_t session_app;
std::chrono::steady_clock::time_point closed_at;

// Why execute() didn't start its title, for /launch to show in Moonlight (take_launch_refusal, patch 0036). execute() runs
// on the request's thread, so the reason stays with that request.
thread_local std::string launch_refusal;

// The name a device sees for a title: its name in the app list, or none when the list hides it from the device or lacks it.
std::string title_name(const std::string &title_id, const std::string &cert) {
    for (const auto &app : all_apps())
        if (app.cmd == title_id) return app_allowed(cert, app) ? app.name : std::string();
    return {};
}

// Any /mnt/sandbox/<id>_* entry, empty or not: what ShadowMountPlus waits for before it finalizes the title's exit.
bool sandbox_entry_left(const std::string &id) {
    std::error_code ec;
    for (const auto &entry : std::filesystem::directory_iterator("/mnt/sandbox", ec)) {
        const auto name = entry.path().filename().string();
        if (name.size() > id.size() && name.starts_with(id) && name[id.size()] == '_') return true;
    }
    return false;
}

// A start of the game Terminate App just closed waits until ShadowMountPlus has finalized that exit (quit_policy.hpp).
void wait_for_release(const std::string &id) {
    std::chrono::steady_clock::time_point closed;
    {
        std::lock_guard lock(quit_mutex);
        if (id != closed_game) return;
        closed = closed_at;
    }
    using std::chrono::duration_cast, std::chrono::milliseconds;
    std::optional<std::chrono::steady_clock::time_point> gone;
    bool waited = false;
    for (;;) {
        const auto now = std::chrono::steady_clock::now();
        const bool left = sandbox_entry_left(id);
        if (left) gone.reset();
        else if (!gone) gone = now;
        if (prospero::released(duration_cast<milliseconds>(now - closed), left,
                               gone ? duration_cast<milliseconds>(now - *gone) : 0ms))
            break;
        waited = true;
        std::this_thread::sleep_for(100ms);
    }
    {
        std::lock_guard lock(quit_mutex);
        if (closed_game == id && closed_at == closed) closed_game.clear();
    }
    if (waited)
        BOOST_LOG(info) << "Starting "sv << id << ' '
                        << duration_cast<milliseconds>(std::chrono::steady_clock::now() - closed).count()
                        << " ms after Terminate App closed it, once ShadowMountPlus had released it"sv;
}

bool settings_app_closed() {
    std::ofstream(settings_app_quit).flush();
    std::ofstream(settings_app_quit_install).flush();
    char running[16];
    bool closed = false;
    for (int i = 0; i < 50 && !closed; i++) {
        std::this_thread::sleep_for(100ms);
        closed = ps_title_running(running) <= 0 || settings_app != running;
    }
    // Left behind, they would close the app at its next start.
    std::remove(settings_app_quit);
    std::remove(settings_app_quit_install);
    return closed;
}

// A title other than id that is still open, from the folder the system keeps for each running title. A game opened before the
// settings app stays open behind it, but isn't the running big app once the app is gone: starting another title could close
// it. A title that is just ending gets a moment to go. Empty when /mnt/sandbox can't be read.
std::string other_open_title(const std::string &id) {
    for (int i = 0;; i++) {
        std::string open;
        std::error_code ec;
        for (const auto &entry : std::filesystem::directory_iterator("/mnt/sandbox", ec)) {
            // <title id>_000: 9 characters, an underscore and an instance number.
            const auto name = entry.path().filename().string();
            if (name.size() != 13 || name[9] != '_') continue;
            // A folder left empty after ShadowMountPlus missed an exit belongs to no running title; the next start gets _001.
            std::error_code empty_ec;
            if (std::filesystem::is_empty(entry.path(), empty_ec)) continue;
            const auto title = name.substr(0, 9);
            if (!title.starts_with("NPXS") && title != settings_app && title != id) open = title;
        }
        if (open.empty() || i == 8) return open;
        std::this_thread::sleep_for(250ms);
    }
}

// False when another title is open and stays so: the stream would show that one, not the title the client asked for, or
// starting the new one could close it. in_front: the title is in front afterwards, as far as the system said. cert: the
// client's, whose own profile is signed in first while nobody is (platf::sign_in_for_launch).
bool start_title(const std::string &id, const std::string &cert, bool &in_front) {
    in_front = false;
    wait_for_release(id);
    char running[16];
    if (ps_title_running(running) > 0) {
        if (id == running) {
            BOOST_LOG(info) << "Title "sv << id << " is already in front"sv;
            in_front = true;
            return true;
        }
        if (settings_app != running || !settings_app_closed()) {
            BOOST_LOG(warning) << "Not starting "sv << id << ": "sv << running << " is in front and closing it could lose progress"sv;
            launch_refusal = prospero::launch_refusal(title_name(running, cert), title_name(id, cert), prospero::OpenTitle::in_front);
            return false;
        }
    }
    if (const auto open = other_open_title(id); !open.empty()) {
        BOOST_LOG(warning) << "Not starting "sv << id << ": "sv << open << " is still open and starting another title could close it"sv;
        launch_refusal = prospero::launch_refusal(title_name(open, cert), title_name(id, cert), prospero::OpenTitle::behind);
        return false;
    }
    // While nobody is in front, a device with its own profiles gets the game for one of them, signed in first if needed:
    // with nobody signed in the system would refuse it. Otherwise it starts for the profile in front, as before.
    const uint32_t user = platf::sign_in_for_launch(cert, id);
    // Without a title the stream still shows the console.
    int rc = ps_title_launch(id.c_str(), user);
    // ShadowMountPlus releases a title about a second after it ends, and refuses starts until then ("launch mount
    // unavailable ... Device busy" in its log). Seen right after the settings app closed itself, on firmware 10.20. Retried
    // only while nothing else is open: once ShadowMountPlus lets a start through, the system could close that title. A
    // profile just signed in may not count yet as signed in to the system: that start is retried too.
    for (auto until = std::chrono::steady_clock::now() + 3s;
         (rc == launch_mount_busy || (user && rc == launch_no_user)) && std::chrono::steady_clock::now() < until &&
         other_open_title(id).empty();) {
        std::this_thread::sleep_for(500ms);
        rc = ps_title_launch(id.c_str(), user);
    }
    if (rc < 0) BOOST_LOG(warning) << "Starting "sv << id << " failed: "sv << util::hex(rc).to_string_view();
    else BOOST_LOG(info) << "Started "sv << id;
    in_front = rc >= 0;
    return true;
}

class proc_deinit_t final : public platf::deinit_t {
public:
    ~proc_deinit_t() override { proc.terminate(); }
};
}

std::unique_ptr<platf::deinit_t> init() {
    install_cover();
    proc = proc_t({}, all_apps());
    return std::make_unique<proc_deinit_t>();
}

void refresh(const std::string &) {}

int proc_t::execute(int app_id, std::shared_ptr<rtsp_stream::launch_session_t> launch_session) {
    launch_refusal.clear();
    terminate();
    const auto app = std::find_if(_apps.begin(), _apps.end(), [&](const ctx_t &a) { return a.id == std::to_string(app_id); });
    if (app == _apps.end()) {
        BOOST_LOG(error) << "Couldn't find app with ID ["sv << app_id << ']';
        return 404;
    }
    _app_id = app_id;
    _app = *app;
    _app_launch_time = std::chrono::steady_clock::now();
    placebo = true;
    BOOST_LOG(info) << "Session app ["sv << _app.name << "] marked running"sv;
    bool in_front = false;
    if (!_app.cmd.empty() && !start_title(_app.cmd, launch_session ? launch_session->client_cert : std::string(), in_front)) {
        // Refuse the launch, so the client doesn't name this title over a stream of the one in front. "PS5 Screen" still
        // streams whatever is in front. The game a session left in front stays listed: it's still the one to resume or quit.
        terminate();
        return 409;
    }
    std::lock_guard lock(quit_mutex);
    session_game = in_front ? _app.cmd : "";
    session_game_cert = in_front && launch_session ? launch_session->client_cert : "";
    session_app_id = in_front ? app_id : 0;
    if (in_front) session_app = _app;
    return 0;
}

std::string take_launch_refusal() { return std::exchange(launch_refusal, {}); }

int proc_t::running() { return placebo ? _app_id : 0; }

void proc_t::terminate() {
    if (placebo) BOOST_LOG(info) << "Session app ["sv << _app.name << "] stopped"sv;
    placebo = false;
    _app_id = -1;
}

// With close_game_on_quit, the game a session started stays listed as running after the stream (serverinfo, /resume) while
// it is in front, as upstream keeps its app: Moonlight then offers Resume and Quit for it, and Quit sends /cancel. Over
// HTTPS, serverinfo names it only to the device that started it (game_left_by); another device joins it by picking it.
// running() still turns 0 when the stream ends, which is what removes the virtual pads (patch 0006).
int game_left_running() {
    if (!config::ps5.close_game_on_quit) return 0;
    std::lock_guard lock(quit_mutex);
    if (session_game.empty()) return 0;
    char running[16] = {};
    if (ps_title_running(running) <= 0 || session_game != running) {
        session_game.clear();
        session_game_cert.clear();
        session_app_id = 0;
        return 0;
    }
    return session_app_id;
}

// The game left running, only for the device whose launch started it (or found it in front): serverinfo names it to that
// device alone (running_view.hpp). One look under the lock, so that the game and its starter belong together.
int game_left_by(const std::string &client_cert) {
    if (!config::ps5.close_game_on_quit || client_cert.empty()) return 0;
    std::lock_guard lock(quit_mutex);
    if (session_game.empty() || session_game_cert != client_cert) return 0;
    char running[16] = {};
    if (ps_title_running(running) <= 0 || session_game != running) return 0;
    return session_app_id;
}

bool proc_t::resume_left_game() {
    if (placebo || !game_left_running()) return false;
    std::lock_guard lock(quit_mutex);
    if (!session_app_id) return false;
    _app_id = session_app_id;
    _app = session_app;
    _app_launch_time = std::chrono::steady_clock::now();
    placebo = true;
    BOOST_LOG(info) << "Session app ["sv << _app.name << "] resumed"sv;
    return true;
}

// Why a /launch doesn't start its app while another runs for a stream: picking what runs joins it (launch_refusal.hpp).
std::string running_refusal(const std::string &client_cert) {
    const int running = proc.running();
    if (running == screen_app_id) return prospero::running_refusal({}, true);
    const std::string id = std::to_string(running);
    for (const auto &app : all_apps())
        if (app.id == id) return prospero::running_refusal(app_allowed(client_cert, app) ? app.name : std::string(), false);
    return prospero::running_refusal({}, false);
}

// Moonlight's Terminate App or Quit (/cancel, patch 0010), never a session's end or the host's shutdown. With
// close_game_on_quit, closes the game the session started or found in front, if it is still in front, as "Close Game" on the
// home screen does: its unsaved progress is lost. Moonlight asks first when quitting from its app list, but not for
// Ctrl+Alt+Shift+E, so turning the setting on is the consent. Only the device whose launch started the game, or one trusted
// with every app, closes it (quit_policy.hpp): client_cert is the certificate of the device that sent the /cancel (patch 0028).
void close_game_on_quit(const std::string &client_cert) {
    if (!config::ps5.close_game_on_quit) return;
    using std::chrono::duration_cast, std::chrono::milliseconds;
    std::string game, starter;
    {
        std::lock_guard lock(quit_mutex);
        game = session_game;
        starter = session_game_cert;
    }
    const bool allowed = prospero::may_close_game(!client_cert.empty() && client_cert == starter,
                                                  !game.empty() && trusted_with_apps(client_cert));
    char running[16] = {};
    const std::string in_front = ps_title_running(running) > 0 ? running : "";
    const auto decision = prospero::quit_decision(true, game, in_front, allowed);
    if (decision != prospero::QuitDecision::not_theirs) {
        // The game is dealt with now, so a later quit doesn't close it. Another device's quit leaves it to the one that
        // started it.
        std::lock_guard lock(quit_mutex);
        if (session_game == game) {
            session_game.clear();
            session_game_cert.clear();
            session_app_id = 0;
        }
    }
    switch (decision) {
    case prospero::QuitDecision::off: return;
    case prospero::QuitDecision::no_game:
        BOOST_LOG(info) << "Terminate App: the session started no game, nothing to close"sv;
        return;
    case prospero::QuitDecision::not_theirs:
        BOOST_LOG(info) << "Not closing "sv << game << ": another device started it, and this one isn't trusted with every app"sv;
        return;
    case prospero::QuitDecision::not_in_front:
        BOOST_LOG(info) << "Not closing "sv << game << ": "sv << (in_front.empty() ? "nothing"s : in_front) << " is in front"sv;
        return;
    case prospero::QuitDecision::close: break;
    }
    BOOST_LOG(info) << "Closing "sv << game << " for Terminate App"sv;
    const auto start = std::chrono::steady_clock::now();
    const int rc = ps_title_close(game.c_str());
    if (rc <= 0) {
        BOOST_LOG(warning) << "Closing "sv << game << " failed: "sv
                           << (rc ? std::string(util::hex(rc).to_string_view()) : "no longer in front"s);
        return;
    }
    {
        std::lock_guard lock(quit_mutex);
        closed_game = game;
        // From the close's return, by when ShadowMountPlus has seen the exit and starts its own wait (quit_policy.hpp).
        closed_at = std::chrono::steady_clock::now();
    }
    BOOST_LOG(info) << "Closed "sv << game << " in "sv
                    << duration_cast<milliseconds>(std::chrono::steady_clock::now() - start).count() << " ms"sv;
}

namespace {
// The title IDs the operator hid from devices they don't trust (app_access.hpp), as the web page and the control socket's
// SETAPPS wrote them.
std::vector<std::string> hidden_apps() {
    std::scoped_lock lock(prospero::uuid_lines_mutex());
    return prospero::read_uuid_lines(prospero::data_location::folder() / "hidden_apps.txt");
}

// Whether the paired device with this certificate is trusted with every app (prospero::trusted_with_apps): marked trusted
// in the web page's Devices, and still free to play as any profile.
bool trusted_with_apps(const std::string &cert) {
    if (cert.empty()) return false;
    for (const auto &client : nvhttp::get_all_clients()) {
        const std::string uuid = client.value("uuid", "");
        if (uuid.empty() || nvhttp::get_cert_by_uuid(uuid) != cert) continue;
        bool marked;
        {
            std::scoped_lock lock(prospero::uuid_lines_mutex());
            const auto trusted = prospero::read_uuid_lines(prospero::data_location::folder() / "web_trusted.txt");
            marked = std::find(trusted.begin(), trusted.end(), uuid) != trusted.end();
        }
        const auto profiles = prospero::DeviceProfiles(prospero::data_location::folder() / "device_profiles.txt").get(uuid);
        return prospero::trusted_with_apps(marked, profiles.has_value(), profiles && profiles->free);
    }
    return false;
}
}  // namespace

namespace {
struct ScreenProfiles {
    std::string uuid;
    prospero::ProfileSet set;
};

std::optional<ScreenProfiles> screen_profiles(const std::string &cert) {
    if (cert.empty()) return std::nullopt;
    for (const auto &client : nvhttp::get_all_clients()) {
        const auto uuid = client.value("uuid", "");
        if (uuid.empty() || nvhttp::get_cert_by_uuid(uuid) != cert) continue;
        prospero::ProfileSet free;
        free.free = true;
        const prospero::DeviceProfiles profiles(prospero::data_location::folder() / "device_profiles.txt");
        return ScreenProfiles{uuid, profiles.get(uuid).value_or(free)};
    }
    return std::nullopt;
}

// A profile's card is shown to a device that may play as it: all of the console's for one that can choose freely or
// isn't set yet, its list otherwise.
bool shows_profile(const prospero::ProfileSet &profiles, uint32_t user) {
    return prospero::may_play_as(profiles, user);
}

// Whether the profile is one of a device's own list.
bool lists_profile(const prospero::ProfileSet &profiles, uint32_t user) {
    return !profiles.free && prospero::may_play_as(profiles, user);
}

std::optional<prospero::MenuProfiles> screen_menu_profiles() {
    return prospero::read_menu_profiles(prospero::data_location::folder() / "menu_profiles.txt");
}

int fixed_screen_target(const std::string &cert, const prospero::ProfileSet &profiles) {
    if (profiles.free || profiles.users.empty()) return 0;
    char title[16]{};
    const int shown = ps_title_on_screen(title);
    if (shown < 0) return 0;
    if (shown == 0) return screen_app_id;
    // A game of the app list, unless it is hidden from the device.
    const int app_id = prospero::title_app_id(title);
    const auto titles = recent_title_ids();
    if (std::find(titles.begin(), titles.end(), app_id) == titles.end()) return 0;
    auto app = make_app(title, app_id);
    app.cmd = title;
    return app_allowed(cert, app) ? app_id : 0;
}

// Whether a profile's card says "Spectator only" for this device: what its first controller would find (prospero::join_block
// in add_pad, through prospero::card_busy). Someone else has the profile: a controller of another device plays as it, a
// controller at the console is on it (the console's controller table, read at most once a second for the cards), or,
// where that table can't be read, it is signed in on the console and the host didn't sign it in. While the console doesn't
// say, it counts as in use. The same for a device with a list and for one that can choose freely.
bool profile_busy(const ScreenProfiles &profiles, uint32_t user, const prospero::SeatFacts &seats) {
    bool other_device_plays = false;
    for (const auto &pad : seats.pads)
        if (prospero::plays_as(pad) == user && pad.uuid != profiles.uuid) other_device_plays = true;
    for (const auto &profile : seats.profiles)
        if (profile.id == user) return prospero::card_busy(profile, profiles.uuid, other_device_plays);
    return true;
}

// The profiles a device has a card of: those it may play as (prospero::picks_profile) that get one (has_card).
std::vector<ps_console_user> card_users(const prospero::ProfileSet &set) {
    if (!prospero::picks_profile(set)) return {};
    ProfileUsers users{};
    const int count = list_profile_users(users);
    const auto titles = recent_title_ids();
    std::vector<ps_console_user> cards;
    for (int i = 0; i < count; ++i)
        if (shows_profile(set, users[i].id) && has_card(users[i], users, count, titles)) cards.push_back(users[i]);
    return cards;
}

int profile_card_id(const ScreenProfiles &profiles, uint32_t user) {
    if (!user || !shows_profile(profiles.set, user)) return 0;
    ProfileUsers users{};
    const int count = list_profile_users(users);
    const auto end = users.begin() + count;
    const auto found = std::find_if(users.begin(), end, [user](const auto &entry) { return entry.id == user; });
    if (found == end || !has_card(*found, users, count, recent_title_ids())) return 0;
    return profile_app_id(*found, profile_busy(profiles, user, platf::seat_facts({user})));
}
}  // namespace

// A device that can choose freely, or isn't set yet. Its app list has the games and the plain "PS5 Screen" as before, a
// stream from those playing as the console's user, and a card per profile of the console on top.
bool profile_screen_client(const std::string &cert) {
    const auto profiles = screen_profiles(cert);
    return profiles && profiles->set.free;
}

// A device with a list has a card per profile of it in place of the plain "PS5 Screen", as long as one of them has a card
// (a ticked profile may have been deleted on the console since): it never ends up with neither. One that can choose freely
// keeps the plain one beside its cards, and one that only watches has no profile to pick.
bool profile_screen_replaces_generic(const std::string &cert) {
    const auto profiles = screen_profiles(cert);
    return profiles && !profiles->set.free && !profiles->set.users.empty() && !card_users(profiles->set).empty();
}

bool is_profile_screen_id(int app_id) {
    return find_profile_user(app_id).has_value();
}

int profile_screen_target(const std::string &cert, uint32_t user) {
    const auto profiles = screen_profiles(cert);
    if (!profiles || !lists_profile(profiles->set, user)) return 0;
    const int target = fixed_screen_target(cert, profiles->set);
    if (target == screen_app_id &&
        prospero::menu_access(screen_menu_profiles(), profiles->set, user) == prospero::MenuAccess::denied) return 0;
    return target;
}

// The cards of a device's app list: one "PS5 Screen" per profile it may play as (card_users), each under an ID that also
// says whether the profile is in use, so that Moonlight asks for its picture anew when that changes.
std::vector<ctx_t> profile_screens(const std::string &cert) {
    const auto profiles = screen_profiles(cert);
    if (!profiles) return {};
    const auto users = card_users(profiles->set);
    if (users.empty()) return {};
    std::vector<uint32_t> shown;
    for (const auto &user : users) shown.push_back(user.id);
    const auto seats = platf::seat_facts(shown);
    std::vector<ctx_t> apps;
    for (const auto &user : users) {
        const int app_id = profile_app_id(user, profile_busy(*profiles, user.id, seats));
        const auto name = user.name[0] ? std::string(user.name) : "PS5 profile"s;
        apps.push_back(make_app(" PS5 Screen - " + name, app_id));
    }
    return apps;
}

uint32_t profile_screen_user(const std::string &cert, int app_id) {
    const auto user = find_profile_user(app_id);
    const auto profiles = screen_profiles(cert);
    return user && profiles && shows_profile(profiles->set, user->id) ? user->id : 0;
}

// What serverinfo names while a card's stream runs: the card's ID as the device's list has it now.
int profile_screen_card(const std::string &cert, uint32_t user) {
    const auto profiles = screen_profiles(cert);
    return profiles ? profile_card_id(*profiles, user) : 0;
}

int approved_profile_screen(const std::string &cert, uint32_t user, int target) {
    const auto profiles = screen_profiles(cert);
    if (!target || !profiles || !lists_profile(profiles->set, user)) return 0;
    const int current_target = fixed_screen_target(cert, profiles->set);
    if (!current_target) return 0;
    if (target == screen_app_id) {
        // A Home card can keep showing the console when an allowed title comes to the front.
        if (prospero::menu_access(screen_menu_profiles(), profiles->set, user) == prospero::MenuAccess::denied) return 0;
    } else if (target != current_target) {
        return 0;
    }
    return profile_card_id(*profiles, user);
}

std::vector<unsigned char> profile_screen_image(const std::string &cert, int app_id) {
    const auto user = find_profile_user(app_id);
    const auto profiles = screen_profiles(cert);
    if (!user || !profiles || !shows_profile(profiles->set, user->id)) return {};
    // The avatar is local to this console and returned only to a paired client that may see this card.
    char path[72];
    std::snprintf(path, sizeof path, "/system_data/priv/cache/profile/0x%08X/avatar.png", user->id);
    std::ifstream source(path, std::ios::binary | std::ios::ate);
    std::string avatar;
    constexpr std::streamoff max_avatar = 1024 * 1024;
    if (const auto size = source.tellg(); size > 0 && size <= max_avatar) {
        avatar.resize(static_cast<size_t>(size));
        if (!source.seekg(0).read(avatar.data(), static_cast<std::streamsize>(avatar.size()))) avatar.clear();
    }
    const auto name = user->name[0] ? std::string_view(user->name) : "PS5 profile"sv;
    return prospero::profile_card(name, avatar, (static_cast<uint32_t>(app_id) & profile_app_occupied) != 0);
}

// "PS5 Screen" streams the home screen, where the D-pad reaches Settings without a PS button: a device none of whose profiles
// reaches the console's menus neither sees it nor may start or join it (control/menu_access.hpp). No list hides it. A
// device with a card per profile (profile_screen_replaces_generic) picks one of those instead: the one without a profile
// is then only what a card's stream runs as.
bool app_allowed(const std::string &client_cert, const ctx_t &app) {
    const bool screen = app.id == std::to_string(screen_app_id);
    if (screen)
        return !profile_screen_replaces_generic(client_cert) &&
               prospero::app_allowed(true, false, false, platf::screen_offered_to(client_cert));
    const auto hidden = hidden_apps();
    // Nothing hidden, the usual case: no need to look the device up.
    if (std::find(hidden.begin(), hidden.end(), app.cmd) == hidden.end()) return true;
    return prospero::app_allowed(false, true, trusted_with_apps(client_cert));
}

bool app_id_allowed(const std::string &client_cert, int app_id) {
    if (app_id == screen_app_id) {
        if (profile_screen_replaces_generic(client_cert)) return false;
        const bool offered = platf::screen_offered_to(client_cert);
        if (!offered) BOOST_LOG(info) << "PS5 Screen refused: none of the device's profiles reaches the console's menus"sv;
        return offered;
    }
    const std::string id = std::to_string(app_id);
    for (const auto &app : all_apps())
        if (app.id == id) return app_allowed(client_cert, app);
    // No installed title has it: there is nothing to start, and /launch turns it away anyway.
    return true;
}

const std::vector<ctx_t> &proc_t::get_apps() const { return _apps; }
// nvhttp asks through this one for the client's list, so a game installed meanwhile shows up.
std::vector<ctx_t> &proc_t::get_apps() {
    _apps = all_apps();
    return _apps;
}

std::string proc_t::get_app_image(int app_id) {
    const auto app = std::find_if(_apps.begin(), _apps.end(), [&](const ctx_t &a) { return a.id == std::to_string(app_id); });
    if (app != _apps.end() && !app->image_path.empty() && std::ifstream(app->image_path).good()) return app->image_path;
    return cover_path().string();
}

std::string proc_t::get_last_run_app_name() { return _app.name.starts_with(' ') ? _app.name.substr(1) : _app.name; }

void proc_t::update_apps_and_env(proc_t &&other) { _apps = std::move(other._apps); }

proc_t::~proc_t() = default;
}
