// SPDX-License-Identifier: GPL-3.0-only
// Reading sunshine_state.json, which holds the host's uniqueid, the paired devices and the web login (Sunshine patch 0056,
// issue 88). Boost's read_json(path) throws the same way for a file it couldn't open as for one that isn't JSON, and the
// host used to move the file aside on either: one failed open at start lost every pairing. Here the bytes are read first,
// with the error of the call that failed, and only a file read whole that doesn't parse counts as broken.
#pragma once

#include <cerrno>
#include <string>
#include <system_error>
#include <vector>

#include <fcntl.h>
#include <unistd.h>

namespace prospero::state_file {

enum class status {
    ok,          // read whole, and it parses
    missing,     // ENOENT in a folder that is there: a first start
    unreadable,  // open or read failed, or the bytes kept changing: keep the file as it is
    invalid,     // read whole, the same bytes every time, and they don't parse: set it aside
};

struct read_result {
    status state = status::missing;
    std::string text;        // the bytes, for ok and invalid
    int error = 0;           // errno of the call that failed, for unreadable
    const char *call = "";   // "open" or "read", for unreadable
    int tries = 0;
};

// The folder of `path` ("." for a bare name).
inline std::string parent_of(const std::string &path) {
    const auto slash = path.find_last_of('/');
    if (slash == std::string::npos) return ".";
    return slash == 0 ? "/" : path.substr(0, slash);
}

// One look at the file. ENOENT is `missing` only while the folder is there: a /data that isn't mounted yet is no first start.
inline read_result read_once(const std::string &path) {
    read_result result;
    int fd;
    do {
        fd = ::open(path.c_str(), O_RDONLY | O_CLOEXEC);
    } while (fd < 0 && errno == EINTR);
    if (fd < 0) {
        result.error = errno;
        result.call = "open";
        const bool folder_there = result.error == ENOENT && ::access(parent_of(path).c_str(), F_OK) == 0;
        result.state = folder_there ? status::missing : status::unreadable;
        return result;
    }
    char buffer[16384];
    for (;;) {
        const auto n = ::read(fd, buffer, sizeof buffer);
        if (n < 0 && errno == EINTR) continue;
        if (n < 0) {
            result.error = errno;
            result.call = "read";
            result.state = status::unreadable;
            result.text.clear();
            ::close(fd);
            return result;
        }
        if (n == 0) break;
        result.text.append(buffer, static_cast<std::size_t>(n));
    }
    ::close(fd);
    result.state = status::ok;
    return result;
}

// Reads the file with `read` (read_once, or a stand-in in the tests) and checks it with `parses` up to `tries` times, calling
// `pause(n)` before the n-th retry. `missing` if the first look finds no file. `invalid` only if every try read the file whole
// and got the same bytes that don't parse; a failed open or read in between, or bytes that change (another writer), give
// `unreadable`, as does a file that is gone after a failed look.
template <class Read, class Parses, class Pause>
read_result read_settled(Read read, Parses parses, Pause pause, int tries) {
    read_result last, failed;
    bool any_unreadable = false, seen_invalid = false, changed = false;
    std::string invalid_text;
    if (tries < 1) tries = 1;
    for (int i = 0; i < tries; ++i) {
        if (i > 0) pause(i);
        read_result now = read();
        now.tries = i + 1;
        switch (now.state) {
        case status::missing:
            if (i == 0) return now;
            now.state = status::unreadable;
            any_unreadable = true;
            failed = now;
            break;
        case status::ok:
            if (parses(now.text)) return now;
            now.state = status::invalid;
            if (!seen_invalid) invalid_text = now.text;
            else if (now.text != invalid_text) changed = true;
            seen_invalid = true;
            break;
        case status::unreadable:
            any_unreadable = true;
            failed = now;
            break;
        case status::invalid: break;
        }
        last = std::move(now);
    }
    if (last.state == status::invalid && !any_unreadable && !changed) return last;
    if (any_unreadable) {
        failed.tries = last.tries;
        return failed;
    }
    // Every try read the file, but the bytes changed between them.
    last.state = status::unreadable;
    last.text.clear();
    return last;
}

// For the log: "open: Input/output error", "read: ...", or why bytes that were read weren't taken.
inline std::string describe(const read_result &result) {
    if (result.state == status::unreadable && result.error != 0)
        return std::string(result.call) + ": " + std::generic_category().message(result.error);
    if (result.state == status::unreadable) return "its contents changed between reads";
    if (result.state == status::invalid) return "it isn't valid JSON (" + std::to_string(result.text.size()) + " bytes)";
    if (result.state == status::missing) return "it doesn't exist";
    return "read";
}

// Where a file that doesn't parse goes: <path>.corrupt, or else the first free <path>.corrupt.<n> up to `limit`. Empty once all
// are taken: then the broken file stays and is written over, and every backup is kept as it was.
template <class Exists>
std::string set_aside_name(const std::string &path, Exists exists, int limit = 20) {
    if (!exists(path + ".corrupt")) return path + ".corrupt";
    for (int n = 1; n <= limit; ++n)
        if (const auto name = path + ".corrupt." + std::to_string(n); !exists(name)) return name;
    return {};
}

// Files that may hold an earlier state when <path> is missing: a write that didn't get to its rename (<path>.tmp), and the
// files set aside by set_aside_name, in the order it hands them out.
inline std::vector<std::string> backup_names(const std::string &path, int limit = 20) {
    std::vector<std::string> names{path + ".tmp", path + ".corrupt"};
    for (int n = 1; n <= limit; ++n) names.push_back(path + ".corrupt." + std::to_string(n));
    return names;
}

}  // namespace prospero::state_file
