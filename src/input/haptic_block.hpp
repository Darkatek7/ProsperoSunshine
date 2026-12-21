// SPDX-License-Identifier: GPL-3.0-only
// The file haptic_blocked, which keeps the console's haptic channel closed after it went wrong: why it was written, and
// HAPTICS on the control socket, with which the app and the web page show and clear it (issue 91).
#pragma once
#include <atomic>
#include <filesystem>
#include <fstream>
#include <string>
#include <string_view>

namespace prospero::haptic_block {

enum class Reason {
    none,     // no block
    stopped,  // the host stopped while the channel was opening or had just opened
    fault,    // a call into the channel crashed
    unknown,  // a file from an older host, which wrote no reason
};

inline std::string_view token(Reason reason) {
    switch (reason) {
    case Reason::none: return "-";
    case Reason::stopped: return "stopped";
    case Reason::fault: return "fault";
    case Reason::unknown: break;
    }
    return "unknown";
}

inline void write(const std::filesystem::path &file, Reason reason) { std::ofstream(file, std::ios::trunc) << token(reason) << '\n'; }

// The file alone blocks, whatever it holds: one that can't be read still counts.
inline Reason read(const std::filesystem::path &file) {
    std::error_code ec;
    if (!std::filesystem::exists(file, ec)) return Reason::none;
    std::string word;
    std::ifstream(file) >> word;
    return word == token(Reason::stopped) ? Reason::stopped : word == token(Reason::fault) ? Reason::fault : Reason::unknown;
}

// A call into the channel crashed in this run: the channel's state inside the library is unknown, so it stays closed until
// the host starts again, also once the file is gone.
inline std::atomic_bool faulted{false};

// HAPTICS -> "OK blocked=<0|1> reason=<-|stopped|fault|unknown> restart=<0|1>"; restart=1: only a host restart opens the
// channel again. HAPTICS CLEAR removes the file -> "OK cleared restart=<0|1>".
inline std::string command(const std::filesystem::path &file, std::string_view action, bool faulted_now) {
    const std::string restart = faulted_now ? " restart=1" : " restart=0";
    if (action.empty()) {
        const Reason reason = read(file);
        const bool blocked = reason != Reason::none || faulted_now;
        return std::string("OK blocked=") + (blocked ? "1" : "0") + " reason=" + std::string(token(reason)) + restart;
    }
    if (action != "CLEAR") return "ERR usage: HAPTICS [CLEAR]";
    std::error_code ec;
    std::filesystem::remove(file, ec);
    if (ec || std::filesystem::exists(file, ec)) return "ERR haptic_blocked could not be deleted";
    return "OK cleared" + restart;
}

}  // namespace prospero::haptic_block
