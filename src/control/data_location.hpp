// SPDX-License-Identifier: GPL-3.0-only
// The host's data on a drive (issue 89): which files go with it, whether the host may start, and moving the data between
// /data/prosperosunshine and a folder on a drive. The pointer and the control socket's lines are in
// app/src/psapp/data_location.hpp, which the app shares.
//
// What goes to the drive is what makes the host the same host to the Moonlight devices, and what the player set: the
// identity and pairings (sunshine_state.json, credentials/), sunshine.conf, the app list, the web page's login and
// certificate, and the per-device and per-title settings (moves() below). What stays in /data/prosperosunshine is what has to
// work without the drive, or belongs to this console: the pointer itself and the change waiting for the next start, the host
// ELF and its helpers (the app, the ELF loader and the Payload Manager's autoload start it from there), the logs and the
// diagnostic report, the markers of a crash in the haptic channel or a take-over (the console's, and needed before the drive
// is there), the app's switches (app.quit, app_through_host, control_lan, which opens a socket of this console), the UPnP
// record of this network's router, the firmware probe's files and the cover picture.
//
// A folder on a drive counts as there only when it holds the data (data_present): the place where a drive mounts can be an
// empty folder on the console's own disk while the drive isn't there, and a host that started on it would make a new
// identity. So the host never makes the drive's folder at start, and a pointer it can't use keeps it waiting.
//
// `root` goes in front of every absolute path, for tests.
#pragma once

#include "../../app/src/psapp/data_location.hpp"

#include <cerrno>
#include <cstdio>
#include <filesystem>
#include <functional>
#include <string>
#include <string_view>
#include <system_error>
#include <vector>

#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

namespace prospero::data_location {

using psapp::data_location::kInternal;
using psapp::data_location::Pointer;
namespace fs = std::filesystem;

inline constexpr const char *kPointerName = "data_location";
// The change asked for on the control socket ("move <folder|internal>" or "use <folder|internal>"), done at the next start.
inline constexpr const char *kNextName = "data_location.next";
// The outcome of the last change: "ok <text>" or "failed <text>".
inline constexpr const char *kResultName = "data_location.result";
// Written into a drive's folder by a move: says what the folder holds.
inline constexpr const char *kMarkerName = "prosperosunshine_data.txt";
inline constexpr const char *kMarkerText =
    "This folder holds the ProsperoSunshine host's identity, its private keys, the paired Moonlight devices and its "
    "settings.\nWhoever has a copy can pose as this host to those devices: keep it private.\n";
// A move back finds earlier data in /data/prosperosunshine (it was left there by a switch to a drive's data): it goes to
// earlier_data.<n> there, nothing is written over.
inline constexpr const char *kEarlierPrefix = "earlier_data.";
// A move to a drive copies into <folder> with this added, and renames it when the copy is whole.
inline constexpr const char *kPartialSuffix = ".partial";
// How long the host waits at start for the drive's folder before it holds (keeps waiting with only the control socket).
inline constexpr int kWaitSeconds = 120;

// Whether a file or folder directly in the data folder goes with the data.
inline bool moves(std::string_view name) {
    static constexpr std::string_view names[] = {
        "sunshine.conf",       "sunshine_state.json", "credentials",       "apps.json",           "keyboard_profiles.txt",
        "web_login",           "web_remembered",      "web_cert.pem",      "web_key.pem",         "web_trusted.txt",
        "web_risk_ack.txt",    "device_modes.txt",    "device_profiles.txt", "device_profiles.migrated",
        "device_follow_size.txt", "device_seats.txt", "hidden_apps.txt",   "menu_profiles.txt",   "button_remap.txt",
        "stream_history.txt",
    };
    for (const std::string_view known : names)
        if (name == known) return true;
    // Sunshine's write in progress and the copies issue 88 sets aside (state_file.hpp) go with the file.
    return name.starts_with("sunshine_state.json.");
}

// What the host does at start, after `waited` seconds of looking.
enum class Start {
    use,   // the folder is there (or it is /data/prosperosunshine)
    wait,  // look again in a moment
    hold,  // only the control socket, until the folder comes or the player chooses another (a pointer it can't read
           // holds at once: waiting doesn't make it readable, and guessing could make a new identity)
};

inline Start decide(Pointer::Kind kind, bool present, int waited, int limit = kWaitSeconds) {
    if (kind == Pointer::Kind::none) return Start::use;
    if (kind == Pointer::Kind::invalid) return Start::hold;
    if (present) return Start::use;
    return waited < limit ? Start::wait : Start::hold;
}

// The change waiting for the next start.
struct Step {
    enum class Kind { none, move, use, invalid };
    Kind kind = Kind::none;
    std::string to;  // a drive's folder or "internal"
};

inline std::string target_problem(std::string_view to) {
    if (to == "internal") return {};
    return psapp::data_location::folder_problem(to);
}

inline Step parse_step(std::string_view text) {
    while (!text.empty() && (text.back() == '\n' || text.back() == '\r' || text.back() == ' ')) text.remove_suffix(1);
    Step step;
    if (text.empty()) return step;
    const auto space = text.find(' ');
    const std::string_view verb = text.substr(0, space);
    step.to = space == std::string_view::npos ? std::string() : std::string(text.substr(space + 1));
    step.kind = verb == "move" ? Step::Kind::move : verb == "use" ? Step::Kind::use : Step::Kind::invalid;
    if (step.kind != Step::Kind::invalid && (step.to.empty() || !target_problem(step.to).empty())) step.kind = Step::Kind::invalid;
    return step;
}

inline std::string step_text(Step::Kind kind, std::string_view to) {
    return std::string(kind == Step::Kind::move ? "move " : "use ") + std::string(to) + "\n";
}

// ---- the file system, under a root for tests ----

struct Env {
    fs::path root;  // empty on the console
    // Whether a drive (one of psapp::data_location::kDrives) is mounted now; the default compares its device with /mnt's.
    std::function<bool(const std::string &drive)> mounted;
};

inline fs::path real(const Env &env, std::string_view path) {
    if (path == "internal") path = kInternal;
    return env.root.empty() ? fs::path(path) : env.root / path.substr(1);
}

// A drive's root is mounted when it is a folder on another device than /mnt's: where nothing is mounted, the folder is
// only a mount point on the console's own disk. An assumption from how mounts work, not seen on a console.
inline bool mounted_by_device(const Env &env, const std::string &drive) {
    struct stat mount_point {}, parent {};
    const fs::path path = real(env, drive);
    if (::stat(path.c_str(), &mount_point) != 0 || !S_ISDIR(mount_point.st_mode)) return false;
    if (::stat(path.parent_path().c_str(), &parent) != 0) return false;
    return mount_point.st_dev != parent.st_dev;
}

inline bool is_mounted(const Env &env, const std::string &drive) {
    return env.mounted ? env.mounted(drive) : mounted_by_device(env, drive);
}

inline bool exists_here(const fs::path &path) {
    std::error_code ec;
    return fs::exists(fs::symlink_status(path, ec));
}

// Removes a file or a folder with all in it. std::filesystem::remove_all removed nothing on the PS5 (13.00) while
// remove, rename and the directory iterators work, so this takes the folder apart with those and plain unlink/rmdir.
inline void remove_tree(const fs::path &path) {
    struct stat st;
    if (::lstat(path.c_str(), &st) != 0) return;
    if (S_ISDIR(st.st_mode)) {
        std::error_code ec;
        std::vector<fs::path> inside;
        for (fs::directory_iterator it(path, ec); !ec && it != fs::directory_iterator(); it.increment(ec))
            inside.push_back(it->path());
        for (const fs::path &entry : inside) remove_tree(entry);
        ::rmdir(path.c_str());
    } else {
        ::unlink(path.c_str());
    }
}

// A drive's folder holds the data: the marker a move wrote, or the host's state (a folder copied by hand).
inline bool data_present(const Env &env, std::string_view folder) {
    const fs::path path = real(env, folder);
    return exists_here(path / kMarkerName) || exists_here(path / "sunshine_state.json");
}

// What a folder holds, for DATALOCATION: "data", "empty" (no folder, or nothing in it) or "other". /data/prosperosunshine
// always holds the host's own files: there only those that move count.
inline std::string holds(const Env &env, std::string_view folder) {
    const bool internal = folder == "internal" || folder == kInternal;
    if (!internal && data_present(env, folder)) return "data";
    std::error_code ec;
    fs::directory_iterator it(real(env, folder), ec);
    if (ec) return "empty";
    bool any = false;
    for (; it != fs::directory_iterator(); it.increment(ec)) {
        const std::string name = it->path().filename().string();
        if (internal && !moves(name)) continue;
        if (internal) return "data";
        any = true;
    }
    return any ? "other" : "empty";
}

// ---- copying ----

// Writes and syncs a file: a drive may be pulled right after the move.
inline bool write_synced(const fs::path &path, std::string_view bytes) {
    const int fd = ::open(path.c_str(), O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0666);
    if (fd < 0) return false;
    bool fine = true;
    for (std::size_t done = 0; fine && done < bytes.size();) {
        const auto n = ::write(fd, bytes.data() + done, bytes.size() - done);
        if (n < 0 && errno == EINTR) continue;
        fine = n > 0;
        if (fine) done += static_cast<std::size_t>(n);
    }
    fine = ::fsync(fd) == 0 && fine;
    return ::close(fd) == 0 && fine;
}

inline bool read_all(const fs::path &path, std::string &out) {
    out.clear();
    const int fd = ::open(path.c_str(), O_RDONLY | O_CLOEXEC);
    if (fd < 0) return false;
    char buffer[65536];
    for (;;) {
        const auto n = ::read(fd, buffer, sizeof buffer);
        if (n < 0 && errno == EINTR) continue;
        if (n < 0) {
            const int error = errno;
            ::close(fd);
            errno = error;
            return false;
        }
        if (n == 0) break;
        out.append(buffer, static_cast<std::size_t>(n));
    }
    ::close(fd);
    return true;
}

// Through a temporary file and a rename, synced.
inline bool replace_synced(const fs::path &path, std::string_view bytes) {
    fs::path temporary = path;
    temporary += ".tmp";
    if (!write_synced(temporary, bytes)) {
        std::remove(temporary.c_str());
        return false;
    }
    std::error_code ec;
    fs::rename(temporary, path, ec);
    if (ec) std::remove(temporary.c_str());
    return !ec;
}

// Syncs a folder, so that the names made, renamed or removed in it are on the disk: the file's own fsync doesn't cover its
// entry. Some file systems refuse fsync on a folder (EINVAL); those count as done.
inline bool sync_folder(const fs::path &folder) {
    const int fd = ::open(folder.c_str(), O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    if (fd < 0) return false;
    const bool fine = ::fsync(fd) == 0 || errno == EINVAL || errno == ENOTSUP;
    ::close(fd);
    return fine;
}

// Syncs a copied tree: every folder in it, and the tree itself.
inline bool sync_tree(const fs::path &top) {
    std::error_code ec;
    bool fine = true;
    for (fs::recursive_directory_iterator it(top, ec); !ec && it != fs::recursive_directory_iterator(); it.increment(ec))
        if (it->is_directory(ec) && !it->is_symlink(ec)) fine = sync_folder(it->path()) && fine;
    return !ec && sync_folder(top) && fine;
}

// Copies a file or a folder with what is in it. Each file is read back from the target and compared with the source byte
// for byte. Error text, empty on success.
inline std::string copy_checked(const fs::path &from, const fs::path &to) {
    std::error_code ec;
    const auto status = fs::symlink_status(from, ec);
    if (ec) return "cannot look at " + from.string();
    if (fs::is_directory(status)) {
        if (!fs::create_directory(to, ec) || ec) return "cannot make " + to.string();
        for (fs::directory_iterator it(from, ec); !ec && it != fs::directory_iterator(); it.increment(ec)) {
            const std::string problem = copy_checked(it->path(), to / it->path().filename());
            if (!problem.empty()) return problem;
        }
        return ec ? "cannot list " + from.string() : std::string();
    }
    if (!fs::is_regular_file(status)) return from.string() + " is not a file";
    std::string bytes, back;
    if (!read_all(from, bytes)) return "cannot read " + from.string();
    if (!write_synced(to, bytes)) return "cannot write " + to.string();
    if (!read_all(to, back)) return "cannot read back " + to.string();
    if (back != bytes) return to.string() + " differs from what was written";
    // The mode too: the private keys are 0600. A drive's file system may not keep modes, so a failure doesn't count.
    fs::permissions(to, status.permissions(), ec);
    // The source once more: a file that changed meanwhile would leave an old copy (the host doesn't run, but the app could).
    std::string again;
    if (!read_all(from, again) || again != bytes) return from.string() + " changed while it was copied";
    return {};
}

struct Outcome {
    bool ok = false;
    std::string text;
};

// The folder the data is in now, by the pointer: a drive's folder, or kInternal.
inline std::string current_folder(const Pointer &pointer) {
    return pointer.kind == Pointer::Kind::folder ? pointer.folder : std::string(kInternal);
}

// Only a pointer that isn't there means /data/prosperosunshine. One that can't be read (EIO, EACCES, a folder by that name)
// says nothing about where the data is: invalid, so the host holds rather than make a new identity there.
inline Pointer read_pointer(const Env &env) {
    const fs::path path = real(env, kInternal) / kPointerName;
    std::string text;
    errno = 0;
    if (!read_all(path, text)) {
        const int error = errno;
        if (error == ENOENT) return {};
        Pointer pointer;
        pointer.kind = Pointer::Kind::invalid;
        pointer.problem = "can't be read (errno " + std::to_string(error) + ")";
        return pointer;
    }
    return psapp::data_location::parse_pointer(text);
}

// Points the host at `to` (kInternal: removes the pointer), and reads it back.
inline std::string write_pointer(const Env &env, const std::string &to) {
    const fs::path path = real(env, kInternal) / kPointerName;
    std::error_code ec;
    if (to == kInternal) {
        fs::remove(path, ec);
        if (exists_here(path)) return "cannot remove " + path.string();
        return sync_folder(path.parent_path()) ? std::string() : "cannot sync " + path.parent_path().string();
    }
    if (!replace_synced(path, psapp::data_location::pointer_text(to))) return "cannot write " + path.string();
    if (!sync_folder(path.parent_path())) return "cannot sync " + path.parent_path().string();
    const Pointer back = read_pointer(env);
    if (back.kind != Pointer::Kind::folder || back.folder != to) return path.string() + " reads back otherwise";
    return {};
}

// The entries of a data folder that move with the data.
inline std::vector<std::string> data_entries(const fs::path &folder) {
    std::vector<std::string> names;
    std::error_code ec;
    for (fs::directory_iterator it(folder, ec); !ec && it != fs::directory_iterator(); it.increment(ec)) {
        const std::string name = it->path().filename().string();
        if (moves(name)) names.push_back(name);
    }
    return names;
}

// Moves the data from where the pointer says to `to` (a drive's folder or "internal"): copies and compares every file, writes
// the marker, switches the pointer, then removes the old copy. Until the pointer is switched, a failure takes back what was
// made at `to` and leaves the data where it was.
// Why the data can't move to `to` now, empty when it can: what the control socket checks before it takes the change, and
// move() again at the start.
inline std::string move_problem(const Env &env, std::string to) {
    if (to == "internal") to = kInternal;
    const Pointer pointer = read_pointer(env);
    if (pointer.kind == Pointer::Kind::invalid) return "the pointer can't be read: " + pointer.problem;
    const std::string from = current_folder(pointer);
    if (from == to) return "the data is there already";
    if (to != kInternal) {
        if (const std::string problem = psapp::data_location::folder_problem(to); !problem.empty()) return problem;
        const std::string drive = psapp::data_location::drive_of(to);
        if (!is_mounted(env, drive)) return drive + " is not mounted";
        if (holds(env, to) != "empty") return to + " holds files already: choose another folder, or use its data";
    }
    if (from != kInternal && !data_present(env, from)) return "the data isn't there to move: " + from;
    return {};
}

inline Outcome move(const Env &env, std::string to) {
    if (to == "internal") to = kInternal;
    if (const std::string problem = move_problem(env, to); !problem.empty()) return {false, problem};
    const std::string from = current_folder(read_pointer(env));
    const bool to_internal = to == kInternal;

    const fs::path source = real(env, from), final_target = real(env, to);
    // On a drive the copy goes to <folder>.partial and gets its name only once it is whole and synced, so a copy cut off
    // midway is never taken for the data (data_present looks at <folder> only). A .partial left by such a cut is ours.
    fs::path target = final_target;
    std::error_code ec;
    if (!to_internal) {
        target += kPartialSuffix;
        remove_tree(target);
        if (exists_here(target)) return {false, "cannot remove the unfinished copy " + target.string()};
    }
    std::vector<std::string> made;  // in `target`, taken back on a failure
    bool made_folder = false;
    std::string set_aside;
    if (to_internal) {
        // Data left on the console by an earlier switch: kept apart, not written over.
        const auto earlier = data_entries(target);
        if (!earlier.empty()) {
            for (int n = 1; n < 100 && set_aside.empty(); ++n)
                if (!exists_here(target / (kEarlierPrefix + std::to_string(n)))) set_aside = kEarlierPrefix + std::to_string(n);
            if (set_aside.empty() || !fs::create_directory(target / set_aside, ec))
                return {false, "earlier data in " + target.string() + " couldn't be set aside"};
            for (const std::string &name : earlier) {
                fs::rename(target / name, target / set_aside / name, ec);
                if (ec) return {false, "earlier data in " + target.string() + " couldn't be set aside: " + name};
            }
        }
    } else {
        // Directly on the drive: its root was seen mounted above, and is never made here.
        if (!fs::create_directory(target, ec) || ec) return {false, "cannot make " + target.string()};
        made_folder = true;
    }
    const auto take_back = [&](const std::string &why) {
        for (const std::string &name : made) remove_tree(target / name);
        if (made_folder) remove_tree(target);
        if (!set_aside.empty()) {
            for (const std::string &name : data_entries(target / set_aside))
                fs::rename(target / set_aside / name, target / name, ec);
            fs::remove(target / set_aside, ec);
        }
        return Outcome{false, why + "; the data stays in " + from};
    };
    for (const std::string &name : data_entries(source)) {
        made.push_back(name);
        if (const std::string problem = copy_checked(source / name, target / name); !problem.empty()) return take_back(problem);
    }
    if (!to_internal) {
        made.push_back(kMarkerName);
        if (!write_synced(target / kMarkerName, kMarkerText)) return take_back("cannot write " + (target / kMarkerName).string());
    }
    if (!sync_tree(target)) return take_back("cannot sync " + target.string());
    if (!to_internal) {
        // An empty folder of that name (holds() said empty) is replaced by the rename.
        fs::rename(target, final_target, ec);
        if (ec) return take_back("cannot rename " + target.string() + " to " + final_target.string());
        target = final_target;
        if (!sync_folder(target.parent_path())) return take_back("cannot sync " + target.parent_path().string());
    }
    if (const std::string problem = write_pointer(env, to); !problem.empty()) {
        write_pointer(env, from);
        return take_back(problem);
    }
    // Switched: the old copy goes, so that the private keys are in one place only.
    std::string left;
    if (from != kInternal) {
        // The marker and the state first: a removal cut off midway leaves a folder no one takes for the data.
        fs::remove(source / kMarkerName, ec);
        fs::remove(source / "sunshine_state.json", ec);
        sync_folder(source);
    }
    for (const std::string &name : data_entries(source)) {
        remove_tree(source / name);
        if (exists_here(source / name)) left += (left.empty() ? "" : ", ") + name;
    }
    if (from != kInternal) fs::remove(source, ec);  // only when nothing else is in it
    std::string text = "moved the data from " + from + " to " + to;
    if (!set_aside.empty()) text += "; the data that was there is in " + (fs::path(kInternal) / set_aside).string();
    if (!left.empty()) text += "; could not remove from " + from + ": " + left;
    return {true, text};
}

// Switches to data already in `to` (a drive's folder with data, or "internal"). Nothing is copied or removed.
inline std::string use_problem(const Env &env, std::string to) {
    if (to == "internal") to = kInternal;
    const Pointer pointer = read_pointer(env);
    if (pointer.kind != Pointer::Kind::invalid && current_folder(pointer) == to) return "the host uses that data already";
    if (to != kInternal) {
        if (const std::string problem = psapp::data_location::folder_problem(to); !problem.empty()) return problem;
        if (!data_present(env, to)) return to + " holds no host data";
    }
    return {};
}

inline Outcome use(const Env &env, std::string to) {
    if (to == "internal") to = kInternal;
    if (const std::string problem = use_problem(env, to); !problem.empty()) return {false, problem};
    if (const std::string problem = write_pointer(env, to); !problem.empty()) return {false, problem};
    const bool fresh = to == kInternal && holds(env, to) != "data";
    return {true, "uses the data in " + to + (fresh ? " (none there yet: a new identity, devices pair again)" : "")};
}

}  // namespace prospero::data_location
