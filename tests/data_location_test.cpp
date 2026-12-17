// SPDX-License-Identifier: GPL-3.0-only
// The host's data on a drive (src/control/data_location.hpp, issue 89): the pointer, which files go, when the host may
// start, and moving the data there and back in a folder tree under a temporary root.
#include "control/data_location.hpp"
#include <cassert>
#include <filesystem>
#include <fstream>
#include <set>
#include <sstream>
#include <string>
#include <cstdio>
#include <unistd.h>

namespace fs = std::filesystem;
using namespace prospero::data_location;
using psapp::data_location::parse_pointer;

static void put(const fs::path &path, const std::string &text) {
    fs::create_directories(path.parent_path());
    std::ofstream(path, std::ios::binary) << text;
}

static std::string get(const fs::path &path) {
    std::ostringstream text;
    text << std::ifstream(path, std::ios::binary).rdbuf();
    return text.str();
}

static std::set<std::string> names(const fs::path &folder) {
    std::set<std::string> out;
    std::error_code ec;
    for (fs::directory_iterator it(folder, ec); !ec && it != fs::directory_iterator(); it.increment(ec))
        out.insert(it->path().filename().string());
    return out;
}

static void pointer_and_steps() {
    assert(parse_pointer("").kind == Pointer::Kind::none);
    assert(parse_pointer(" \n").kind == Pointer::Kind::none);
    const Pointer fine = parse_pointer("/mnt/ext1/prosperosunshine\r\n");
    assert(fine.kind == Pointer::Kind::folder && fine.folder == "/mnt/ext1/prosperosunshine");
    for (const char *bad : {"/mnt/ext1", "/mnt/ext1/", "/mnt/ext1/a/b", "/mnt/ext1/..", "/data/prosperosunshine", "/mnt/usb8/x",
                            "mnt/ext1/x", "/mnt/ext1/a b", "/mnt/ext1/x\n/mnt/ext0/y", "/mnt/ext10/x"})
        assert(parse_pointer(bad).kind == Pointer::Kind::invalid && !parse_pointer(bad).problem.empty());
    assert(parse_pointer("/mnt/usb7/My_Data-1.0").kind == Pointer::Kind::folder);
    // The name the host copies into first is never a data folder.
    assert(parse_pointer("/mnt/ext1/prosperosunshine.partial").kind == Pointer::Kind::invalid);
    assert(parse_step("move /mnt/ext1/x.partial").kind == Step::Kind::invalid);

    assert(parse_step("").kind == Step::Kind::none);
    const Step move_step = parse_step("move /mnt/usb0/prosperosunshine\n");
    assert(move_step.kind == Step::Kind::move && move_step.to == "/mnt/usb0/prosperosunshine");
    assert(parse_step("use internal").kind == Step::Kind::use && parse_step("use internal").to == "internal");
    assert(parse_step(step_text(Step::Kind::move, "internal")).kind == Step::Kind::move);
    for (const char *bad : {"move", "move /tmp/x", "copy internal", "use /mnt/ext1"})
        assert(parse_step(bad).kind == Step::Kind::invalid);
}

static void what_moves() {
    for (const char *name : {"sunshine.conf", "sunshine_state.json", "credentials", "apps.json", "web_login", "web_key.pem",
                             "device_profiles.txt", "device_seats.txt", "keyboard_profiles.txt", "stream_history.txt",
                             "sunshine_state.json.tmp", "sunshine_state.json.corrupt.1", "button_remap.txt"})
        assert(moves(name));
    // What has to work without the drive, or is this console's.
    for (const char *name : {"data_location", "data_location.next", "data_location.result", "prospero_sunshine.elf",
                             "host_diag.log", "sunshine.log", "sunshine.log.1", "diagnostics.txt", "haptic_blocked",
                             "take_over_attempt", "control_lan", "app.quit", "app_through_host", "upnp_permanent.txt",
                             "relaunch.pid", "assets", "firmware_probe", "host_restart.next", "earlier_data.1", kMarkerName})
        assert(!moves(name));
}

static void start_decision() {
    assert(decide(Pointer::Kind::none, false, 0) == Start::use);
    assert(decide(Pointer::Kind::folder, true, 0) == Start::use);
    assert(decide(Pointer::Kind::folder, true, 500) == Start::use);
    assert(decide(Pointer::Kind::folder, false, 0) == Start::wait);
    assert(decide(Pointer::Kind::folder, false, kWaitSeconds - 2) == Start::wait);
    assert(decide(Pointer::Kind::folder, false, kWaitSeconds) == Start::hold);
    // A pointer it can't read is never guessed at, and waiting doesn't make it readable.
    assert(decide(Pointer::Kind::invalid, false, 0) == Start::hold);
    assert(decide(Pointer::Kind::invalid, true, 0) == Start::hold);
}

static void moving(const fs::path &root) {
    fs::remove_all(root);
    std::set<std::string> mounted{"/mnt/ext1", "/mnt/usb0"};
    Env env{root, [&mounted](const std::string &drive) { return mounted.count(drive) > 0; }};
    const fs::path internal = root / "data/prosperosunshine";
    const fs::path drive = root / "mnt/ext1";
    const fs::path folder = drive / "prosperosunshine";
    fs::create_directories(drive);
    fs::create_directories(root / "mnt/usb0");
    put(internal / "sunshine_state.json", "{\"root\":{\"uniqueid\":\"A\"}}");
    put(internal / "credentials/cakey.pem", "KEY");
    put(internal / "credentials/cacert.pem", "CERT");
    const auto key_mode = fs::perms::owner_read | fs::perms::owner_write;
    fs::permissions(internal / "credentials/cakey.pem", key_mode);
    put(internal / "sunshine.conf", "upnp = 1\n");
    put(internal / "device_profiles.txt", "x free\n");
    put(internal / "host_diag.log", "log");
    put(internal / "prospero_sunshine.elf", "ELF");
    put(internal / "control_lan", "");

    assert(read_pointer(env).kind == Pointer::Kind::none);
    // Only a missing pointer means the console's folder; one that can't be read holds the host (here: a folder by its name).
    fs::create_directory(internal / kPointerName);
    assert(read_pointer(env).kind == Pointer::Kind::invalid && !read_pointer(env).problem.empty());
    assert(decide(read_pointer(env).kind, false, 0) == Start::hold);
    assert(!move(env, "/mnt/ext1/prosperosunshine").ok && !fs::exists(folder));
    fs::remove(internal / kPointerName);
    assert(holds(env, "internal") == "data" && holds(env, "/mnt/ext1/prosperosunshine") == "empty");
    assert(!data_present(env, "/mnt/ext1/prosperosunshine"));
    assert(move_problem(env, "internal") == "the data is there already");
    assert(!move_problem(env, "/mnt/ext0/prosperosunshine").empty());  // not mounted
    assert(!use_problem(env, "/mnt/ext1/prosperosunshine").empty());   // no data there

    // A copy cut off midway is in <folder>.partial: not taken for the data, and cleared by the next move.
    put(drive / "prosperosunshine.partial/sunshine_state.json", "{\"root\":{\"uniqueid\":\"HALF\"}}");
    assert(!data_present(env, "/mnt/ext1/prosperosunshine") && holds(env, "/mnt/ext1/prosperosunshine") == "empty");
    assert(!use_problem(env, "/mnt/ext1/prosperosunshine").empty());

    // To the drive: everything that goes is copied, the rest stays, the pointer names the folder.
    Outcome outcome = move(env, "/mnt/ext1/prosperosunshine");
    assert(outcome.ok);
    assert(get(internal / kPointerName) == "/mnt/ext1/prosperosunshine\n");
    assert(read_pointer(env).kind == Pointer::Kind::folder);
    assert(get(folder / "credentials/cakey.pem") == "KEY" && get(folder / "sunshine.conf") == "upnp = 1\n");
    assert(get(folder / kMarkerName) == kMarkerText);
    assert(!fs::exists(drive / "prosperosunshine.partial"));
    assert((fs::status(folder / "credentials/cakey.pem").permissions() & fs::perms::all) == key_mode);
    assert(names(internal) == (std::set<std::string>{"control_lan", "data_location", "host_diag.log", "prospero_sunshine.elf"}));
    assert(!fs::exists(folder / "host_diag.log") && !fs::exists(folder / "prospero_sunshine.elf"));
    assert(data_present(env, "/mnt/ext1/prosperosunshine") && holds(env, "/mnt/ext1/prosperosunshine") == "data");
    assert(holds(env, "internal") == "empty");

    // A folder with someone else's files is not written into, and one with data only taken as it is.
    put(root / "mnt/usb0/prosperosunshine/photo.jpg", "x");
    assert(holds(env, "/mnt/usb0/prosperosunshine") == "other");
    outcome = move(env, "/mnt/usb0/prosperosunshine");
    assert(!outcome.ok && get(root / "mnt/usb0/prosperosunshine/photo.jpg") == "x");
    assert(!fs::exists(root / "mnt/usb0/prosperosunshine/sunshine.conf"));
    assert(!use(env, "/mnt/usb0/prosperosunshine").ok);
    assert(!use(env, "/mnt/ext1/prosperosunshine").ok);  // in use already

    // A drive that isn't there: the folder isn't made on the mount point.
    mounted.erase("/mnt/usb0");
    fs::remove_all(root / "mnt/usb0/prosperosunshine");
    assert(!move(env, "/mnt/usb0/prosperosunshine").ok && !fs::exists(root / "mnt/usb0/prosperosunshine"));
    mounted.insert("/mnt/usb0");

    // A copy that fails takes back what it made and leaves the data and the pointer.
    fs::create_symlink("/nowhere", folder / "web_login");
    outcome = move(env, "/mnt/usb0/prosperosunshine");
    assert(!outcome.ok && outcome.text.find("the data stays in /mnt/ext1/prosperosunshine") != std::string::npos);
    assert(!fs::exists(root / "mnt/usb0/prosperosunshine") && !fs::exists(root / "mnt/usb0/prosperosunshine.partial"));
    assert(get(internal / kPointerName) == "/mnt/ext1/prosperosunshine\n" && get(folder / "credentials/cakey.pem") == "KEY");
    fs::remove(folder / "web_login");

    // Back to the console. Data left there by an earlier switch is set aside, not written over.
    put(internal / "sunshine_state.json", "{\"root\":{\"uniqueid\":\"OLD\"}}");
    outcome = move(env, "internal");
    assert(outcome.ok && outcome.text.find("earlier_data.1") != std::string::npos);
    assert(!fs::exists(internal / kPointerName) && read_pointer(env).kind == Pointer::Kind::none);
    assert(get(internal / "sunshine_state.json") == "{\"root\":{\"uniqueid\":\"A\"}}");
    assert(get(internal / "earlier_data.1/sunshine_state.json") == "{\"root\":{\"uniqueid\":\"OLD\"}}");
    assert(get(internal / "credentials/cakey.pem") == "KEY" && !fs::exists(internal / kMarkerName));
    assert((fs::status(internal / "credentials/cakey.pem").permissions() & fs::perms::all) == key_mode);
    // The drive's copy is gone, its folder with it.
    assert(!fs::exists(folder));

    // After a reset: the console's folder is empty, the drive still holds the data; it is used as it is.
    put(folder / "sunshine_state.json", "{\"root\":{\"uniqueid\":\"B\"}}");
    put(folder / kMarkerName, kMarkerText);
    assert(use_problem(env, "/mnt/ext1/prosperosunshine").empty());
    outcome = use(env, "/mnt/ext1/prosperosunshine");
    assert(outcome.ok && read_pointer(env).folder == "/mnt/ext1/prosperosunshine");
    assert(get(folder / "sunshine_state.json") == "{\"root\":{\"uniqueid\":\"B\"}}");
    assert(get(internal / "sunshine_state.json") == "{\"root\":{\"uniqueid\":\"A\"}}");  // left as it was

    // The drive gone, the player chooses the console's folder: only the pointer changes.
    mounted.clear();
    fs::remove_all(folder);
    assert(!move_problem(env, "internal").empty());  // nothing there to move
    outcome = use(env, "internal");
    assert(outcome.ok && !fs::exists(internal / kPointerName));
    assert(outcome.text.find("new identity") == std::string::npos);  // the old data is there

    // A pointer that can't be read: no move, but the console's folder may be chosen.
    put(internal / kPointerName, "/somewhere/else\n");
    assert(read_pointer(env).kind == Pointer::Kind::invalid);
    assert(!move(env, "/mnt/ext1/prosperosunshine").ok);
    assert(use(env, "internal").ok && !fs::exists(internal / kPointerName));
    fs::remove_all(root);
}

int main() {
    pointer_and_steps();
    what_moves();
    start_decision();
    moving(fs::temp_directory_path() / ("data_location_test." + std::to_string(getpid())));
    puts("PASS: the data location (pointer, what moves, waiting at start, moving there and back)");
    return 0;
}
