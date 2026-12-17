// SPDX-License-Identifier: GPL-3.0-only
#include "control/data_location_host.hpp"
#include "control/data_location.hpp"
#include "control/file_bridge.hpp"
#include "control/http_guard.hpp"
#include "src/platform/common.h"
#include <arpa/inet.h>
#include <atomic>
#include <chrono>
#include <cstdio>
#include <mutex>
#include <netinet/in.h>
#include <poll.h>
#include <sstream>
#include <sys/socket.h>
#include <thread>
#include <unistd.h>

#include "platform/ps5/diag.h"

namespace prospero::data_location {
namespace {
using namespace std::literals;

std::mutex mutex;
fs::path data_folder = kInternal;
std::string state = "internal";  // internal, drive, missing or invalid (app/src/psapp/data_location.hpp)
std::string notes;

fs::path local(const char *name) { return platf::appdata() / name; }

std::string read_line(const fs::path &path) {
    std::string text;
    if (!read_all(path, text)) return {};
    while (!text.empty() && (text.back() == '\n' || text.back() == '\r')) text.pop_back();
    return text;
}

void note(const std::string &line) {
    ps_diag_log("ProsperoSunshine: data %s\n", line.c_str());
    std::lock_guard lock(mutex);
    notes += line + '\n';
}

// The change asked for at the last run, before anything reads the data. The request is removed first: one that fails or
// faults the host is not tried at every start.
void apply_next(const Env &env) {
    const fs::path next = local(kNextName);
    if (!exists_here(next)) return;
    const Step step = parse_step(read_line(next));
    std::error_code ec;
    fs::remove(next, ec);
    Outcome outcome;
    if (step.kind == Step::Kind::move)
        outcome = move(env, step.to);
    else if (step.kind == Step::Kind::use)
        outcome = use(env, step.to);
    else if (step.kind == Step::Kind::invalid)
        outcome = {false, "the change asked for can't be read"};
    else
        return;
    note(std::string(outcome.ok ? "change done: " : "change failed: ") + outcome.text);
    replace_synced(local(kResultName), std::string(outcome.ok ? "ok " : "failed ") + outcome.text + "\n");
}

std::string report(const Env &env) {
    psapp::data_location::Report out;
    {
        std::lock_guard lock(mutex);
        out.folder = data_folder.string();
        out.state = state;
    }
    for (const char *drive : psapp::data_location::kDrives) {
        if (!is_mounted(env, drive)) continue;
        const std::string folder = psapp::data_location::folder_on(drive);
        out.drives.push_back({drive, holds(env, folder)});
    }
    const Step step = parse_step(read_line(local(kNextName)));
    if (step.kind == Step::Kind::move || step.kind == Step::Kind::use) {
        out.next = step.kind == Step::Kind::move ? "move" : "use";
        out.next_to = step.to;
    }
    const std::string last = read_line(local(kResultName));
    if (const auto space = last.find(' '); space != std::string::npos) {
        out.last = last.substr(0, space);
        out.last_text = last.substr(space + 1);
    }
    return psapp::data_location::format_report(out);
}

fs::path held_folder() {
    std::lock_guard lock(mutex);
    return data_folder;
}

// The control socket while the host holds: one client at a time, as ControlServer::run, with what works without data.
void serve_held(std::stop_token stop, std::atomic<bool> &quit) {
    const int listener = socket(AF_INET, SOCK_STREAM, 0);
    if (listener < 0) return;
    int one = 1;
    setsockopt(listener, SOL_SOCKET, SO_REUSEADDR, &one, sizeof one);
    std::error_code ec;
    const bool lan = fs::exists(local("control_lan"), ec);
    sockaddr_in addr{};
    addr.sin_family = AF_INET;
    addr.sin_port = htons(47995);
    addr.sin_addr.s_addr = htonl(lan ? INADDR_ANY : INADDR_LOOPBACK);
    if (bind(listener, reinterpret_cast<sockaddr *>(&addr), sizeof addr) || listen(listener, 2)) {
        ps_diag_log("ProsperoSunshine: data held, the control port is taken (another host?)\n");
        close(listener);
        return;
    }
    const Env env;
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
        const bool from_here = peer.sin_addr.s_addr == htonl(INADDR_LOOPBACK);
        setsockopt(client, SOL_SOCKET, SO_NOSIGPIPE, &one, sizeof one);
        std::string buffer;
        char chunk[4096];
        auto last_seen = std::chrono::steady_clock::now();
        bool done = false;
        while (!done && !stop.stop_requested()) {
            pollfd cfd{client, POLLIN, 0};
            if (poll(&cfd, 1, 250) <= 0) {
                if (std::chrono::steady_clock::now() - last_seen > 10s) break;
                continue;
            }
            const ssize_t n = recv(client, chunk, sizeof chunk, 0);
            if (n <= 0) break;
            last_seen = std::chrono::steady_clock::now();
            buffer.append(chunk, static_cast<size_t>(n));
            for (size_t nl; !done && (nl = buffer.find('\n')) != std::string::npos;) {
                std::string line = buffer.substr(0, nl);
                buffer.erase(0, nl + 1);
                if (!line.empty() && line.back() == '\r') line.pop_back();
                if (control::http_request_line(line)) {
                    done = true;
                    break;
                }
                std::istringstream in(line);
                std::string verb, rest;
                in >> verb;
                std::getline(in >> std::ws, rest);
                std::string answer;
                if (verb == "STATUS")
                    answer = "OK running=0 app= pending=0 lan="s + (lan ? "1" : "0") + " data=held address= client=";
                else if (verb == "DATALOCATION")
                    answer = command(rest, from_here);
                else if (verb == "FILE" || verb == "INSTALL")
                    // Reading only: a write would go to a data folder the host doesn't use yet.
                    answer = !file_bridge::allowed(false, from_here) ? "ERR local clients only"
                             : verb == "INSTALL"                     ? file_bridge::install(rest == "CHECK")
                             : rest.starts_with("PUT")               ? "ERR the host waits for its data folder"
                                                                     : file_bridge::file(rest, {}, held_folder());
                else if (verb == "QUIT") {
                    quit = true;
                    answer = "OK bye";
                } else {
                    answer = "ERR the host waits for its data folder; only STATUS, DATALOCATION, FILE, INSTALL and QUIT work";
                }
                answer += '\n';
                for (size_t sent = 0; sent < answer.size();) {
                    const ssize_t count = send(client, answer.data() + sent, answer.size() - sent, 0);
                    if (count <= 0) break;
                    sent += static_cast<size_t>(count);
                }
            }
            if (buffer.size() > 65536) break;
        }
        close(client);
    }
    close(listener);
}
}  // namespace

const fs::path &folder() { return data_folder; }

std::string start_notes() {
    std::lock_guard lock(mutex);
    return notes;
}

bool start() {
    const Env env;
    std::atomic<bool> quit = false;
    std::jthread held;
    const auto stop_held = [&held] {
        if (!held.joinable()) return;
        held.request_stop();
        held.join();
    };
    for (;;) {
        apply_next(env);
        const Pointer pointer = read_pointer(env);
        const std::string wanted = current_folder(pointer);
        const auto present = [&] { return pointer.kind == Pointer::Kind::folder && data_present(env, pointer.folder); };
        Start start = decide(pointer.kind, present(), 0);
        if (start == Start::use) {
            stop_held();
            // A QUIT the held socket answered just before it closed.
            if (quit) {
                note("the host stopped while it waited for its data");
                return false;
            }
            std::lock_guard lock(mutex);
            data_folder = wanted;
            state = pointer.kind == Pointer::Kind::folder ? "drive" : "internal";
            if (pointer.kind == Pointer::Kind::folder) ps_diag_log("ProsperoSunshine: data in %s\n", wanted.c_str());
            return true;
        }
        {
            std::lock_guard lock(mutex);
            data_folder = pointer.kind == Pointer::Kind::folder ? fs::path(pointer.folder) : fs::path(kInternal);
            state = pointer.kind == Pointer::Kind::folder ? "missing" : "invalid";
        }
        if (pointer.kind == Pointer::Kind::invalid)
            note("pointer " + local(kPointerName).string() + " can't be used (" + pointer.problem +
                 "): the host holds until the app chooses where the data is");
        else
            note("folder " + pointer.folder + " isn't there yet: waiting for the drive");
        // The control socket from the start, so that the app can show it and choose another place.
        if (!held.joinable()) held = std::jthread([&quit](std::stop_token stop) { serve_held(stop, quit); });
        const std::string pointer_before = read_line(local(kPointerName));
        bool warned = start == Start::hold;
        for (int waited = 0;; waited += 2) {
            std::this_thread::sleep_for(2s);
            if (quit) {
                stop_held();
                note("the host stopped while it waited for its data");
                return false;
            }
            if (exists_here(local(kNextName)) || read_line(local(kPointerName)) != pointer_before) break;
            start = decide(pointer.kind, present(), waited + 2);
            if (start == Start::use) break;
            if (start == Start::hold && !warned) {
                warned = true;
                note("WARNING: " + pointer.folder + " is still not there after " + std::to_string(kWaitSeconds) +
                     " s. The host doesn't start without it, so that it makes no new identity. Connect the drive, or "
                     "choose another place in the app (Settings, Data location).");
            }
        }
        // The folder came, the pointer changed or a change was asked for: from the top. The held socket stays until the
        // host starts, so the app never sees it gone in between.
    }
}

std::string command(const std::string &rest, bool may_change) {
    const Env env;
    std::istringstream in(rest);
    std::string verb, to;
    in >> verb >> to;
    if (verb.empty()) return report(env);
    if (verb != "MOVE" && verb != "USE" && verb != "CANCEL") return "ERR usage: DATALOCATION [MOVE|USE <folder|internal> | CANCEL]";
    if (!may_change) return "ERR local clients only";
    std::error_code ec;
    if (verb == "CANCEL") {
        fs::remove(local(kNextName), ec);
        return exists_here(local(kNextName)) ? "ERR cannot remove " + local(kNextName).string() : "OK cancelled";
    }
    if (const std::string problem = target_problem(to); to.empty() || !problem.empty())
        return "ERR " + (to.empty() ? "usage: DATALOCATION " + verb + " <folder|internal>" : problem);
    const bool moving = verb == "MOVE";
    const std::string problem = moving ? move_problem(env, to) : use_problem(env, to);
    if (!problem.empty()) return "ERR " + problem;
    if (!replace_synced(local(kNextName), step_text(moving ? Step::Kind::move : Step::Kind::use, to)))
        return "ERR cannot write " + local(kNextName).string();
    ps_diag_log("ProsperoSunshine: data change asked for: %s %s\n", moving ? "move to" : "use", to.c_str());
    return "OK pending";
}

}  // namespace prospero::data_location
