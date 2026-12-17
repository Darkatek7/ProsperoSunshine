// SPDX-License-Identifier: GPL-3.0-only
// Where the host's data lives (issue 89), for the app and the host (src/control/data_location.hpp) alike: the pointer file,
// the drives a data folder may be on, and the control socket's DATALOCATION lines.
//
// /data/prosperosunshine/data_location holds one line, the absolute path of a folder on a drive the console mounts, e.g.
// /mnt/ext1/prosperosunshine. Without it (or empty) the data is in /data/prosperosunshine, as before. The drives are taken
// from what the host already uses: /mnt/ext1 is the M.2 SSD and /mnt/ext0 the USB extended storage (src/apps/titles.cpp,
// seen on 13.00), /mnt/usb0 and up USB drives (the app's own folder may be there, src/web/web_report.cpp). The folder is one
// name directly on the drive, of letters, digits, '.', '_' and '-', so the path needs no quoting on a line.
//
// DATALOCATION on the control socket answers, then "END":
//   OK folder=<path> state=<internal|drive|missing|invalid>   where the data is (missing, invalid: the host waits for it)
//   OK drive=<root> has=<data|empty|other>                    per drive mounted now: what <root>/prosperosunshine holds
//   OK next=<move|use> to=<folder|internal>                   a change asked for, done at the host's next start
//   OK last=<ok|failed> text=<what happened>                  the outcome of the last change
// DATALOCATION MOVE <folder|internal> copies the data there and switches; USE <folder|internal> switches to data already
// there (none on the console: a new identity); CANCEL drops the change asked for. Each answers "OK pending" or "ERR ...".
#pragma once

#include <array>
#include <cstddef>
#include <string>
#include <string_view>
#include <vector>

namespace psapp::data_location
{

inline constexpr const char *kInternal = "/data/prosperosunshine";
inline constexpr const char *kPointerPath = "/data/prosperosunshine/data_location";
// The folder the app offers on each drive.
inline constexpr const char *kFolderName = "prosperosunshine";
inline constexpr std::array<const char *, 10> kDrives{"/mnt/ext1", "/mnt/ext0", "/mnt/usb0", "/mnt/usb1", "/mnt/usb2",
                                                      "/mnt/usb3", "/mnt/usb4", "/mnt/usb5", "/mnt/usb6", "/mnt/usb7"};

// The drive a folder is on ("/mnt/ext1" for "/mnt/ext1/prosperosunshine"), empty for a path that isn't one of kDrives.
inline std::string drive_of(std::string_view folder)
{
    for (const char *drive : kDrives)
    {
        const std::string_view root(drive);
        if (folder.size() > root.size() + 1 && folder.substr(0, root.size()) == root && folder[root.size()] == '/')
            return std::string(root);
    }
    return {};
}

// What the player reads for a drive.
inline std::string drive_label(std::string_view root)
{
    if (root == "/mnt/ext1")
        return "M.2 SSD";
    if (root == "/mnt/ext0")
        return "USB extended storage";
    if (root.size() == 9 && root.substr(0, 8) == "/mnt/usb")
        return "USB drive " + std::to_string(root[8] - '0' + 1);
    return std::string(root);
}

// Empty when `folder` may hold the data, else why not.
inline std::string folder_problem(std::string_view folder)
{
    const std::string drive = drive_of(folder);
    if (drive.empty())
        return "not a folder on a drive the console mounts (/mnt/ext0, /mnt/ext1, /mnt/usb0 to /mnt/usb7)";
    const std::string_view name = folder.substr(drive.size() + 1);
    if (name.empty() || name.size() > 64)
        return "the folder's name must have 1 to 64 characters";
    if (name == "." || name == "..")
        return "not a folder's name";
    // The host copies into <folder>.partial first (src/control/data_location.hpp).
    if (name.size() >= 8 && name.substr(name.size() - 8) == ".partial")
        return "the folder's name may not end in .partial";
    for (const char c : name)
    {
        const bool fine = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '.' ||
                          c == '_' || c == '-';
        if (!fine)
            return "the folder's name may only hold letters, digits, '.', '_' and '-', and lie directly on the drive";
    }
    return {};
}

// The pointer file's text.
struct Pointer
{
    enum class Kind
    {
        none,    // no file, or empty: /data/prosperosunshine
        folder,  // a folder on a drive
        invalid, // something else: the host doesn't guess, it waits (problem says why)
    };
    Kind kind = Kind::none;
    std::string folder;
    std::string problem;
};

inline Pointer parse_pointer(std::string_view text)
{
    Pointer pointer;
    while (!text.empty() && (text.back() == '\n' || text.back() == '\r' || text.back() == ' ' || text.back() == '\t'))
        text.remove_suffix(1);
    while (!text.empty() && (text.front() == ' ' || text.front() == '\t'))
        text.remove_prefix(1);
    if (text.empty())
        return pointer;
    if (text.find('\n') != std::string_view::npos)
    {
        pointer.kind = Pointer::Kind::invalid;
        pointer.problem = "more than one line";
        return pointer;
    }
    pointer.folder = std::string(text);
    pointer.problem = folder_problem(text);
    pointer.kind = pointer.problem.empty() ? Pointer::Kind::folder : Pointer::Kind::invalid;
    return pointer;
}

inline std::string pointer_text(std::string_view folder)
{
    return std::string(folder) + "\n";
}

// ---- the control socket's lines ----

struct Drive
{
    std::string root;
    std::string has; // data, empty or other
};

struct Report
{
    bool known = false;  // the host answered DATALOCATION (an older one doesn't)
    std::string folder;  // where the data is, or is waited for
    std::string state;   // internal, drive, missing or invalid
    std::vector<Drive> drives;
    std::string next;    // move or use, empty when nothing is asked for
    std::string next_to; // a folder or "internal"
    std::string last;    // ok or failed, empty when nothing was done
    std::string last_text;

    // The data folder isn't there: the host waits and offers no streaming.
    bool held() const
    {
        return state == "missing" || state == "invalid";
    }
};

// The value of `key=` in a line of words, or empty; `rest` takes everything after it (a text with spaces).
inline std::string line_value(std::string_view line, std::string_view key, bool rest = false)
{
    const std::string wanted = std::string(key) + "=";
    std::size_t at = 0;
    for (;;)
    {
        at = line.find(wanted, at);
        if (at == std::string_view::npos)
            return {};
        if (at == 0 || line[at - 1] == ' ')
            break;
        at += wanted.size();
    }
    const std::size_t from = at + wanted.size();
    const std::size_t end = rest ? std::string_view::npos : line.find(' ', from);
    return std::string(line.substr(from, end == std::string_view::npos ? std::string_view::npos : end - from));
}

inline std::string format_report(const Report &report)
{
    std::string out = "OK folder=" + report.folder + " state=" + report.state + "\n";
    for (const Drive &drive : report.drives)
        out += "OK drive=" + drive.root + " has=" + drive.has + "\n";
    if (!report.next.empty())
        out += "OK next=" + report.next + " to=" + report.next_to + "\n";
    if (!report.last.empty())
        out += "OK last=" + report.last + " text=" + report.last_text + "\n";
    return out + "END";
}

// The lines of a DATALOCATION answer, END included. False when they aren't one (an older host: "ERR unknown command").
inline bool parse_report(const std::vector<std::string> &lines, Report *report)
{
    *report = Report{};
    if (lines.empty() || lines.back() != "END")
        return false;
    for (const std::string &line : lines)
    {
        if (line == "END")
            break;
        if (line.rfind("OK ", 0) != 0)
            return false;
        const std::string_view body = std::string_view(line).substr(3);
        if (body.rfind("folder=", 0) == 0)
        {
            report->folder = line_value(body, "folder");
            report->state = line_value(body, "state");
        }
        else if (body.rfind("drive=", 0) == 0)
        {
            report->drives.push_back({line_value(body, "drive"), line_value(body, "has")});
        }
        else if (body.rfind("next=", 0) == 0)
        {
            report->next = line_value(body, "next");
            report->next_to = line_value(body, "to");
        }
        else if (body.rfind("last=", 0) == 0)
        {
            report->last = line_value(body, "last");
            report->last_text = line_value(body, "text", true);
        }
    }
    report->known = !report->state.empty();
    return report->known;
}

// ---- the settings page's sheet ----

// The folder the app offers on a drive.
inline std::string folder_on(std::string_view root)
{
    return std::string(root) + "/" + kFolderName;
}

// Where the data is, for the sheet's first line.
inline std::string state_text(const Report &report)
{
    if (!report.known)
        return {};
    if (report.state == "internal")
        return std::string("On the console's SSD (") + kInternal + ")";
    if (report.state == "drive")
    {
        const std::string drive = drive_of(report.folder);
        return "On the " + (drive.empty() ? std::string("drive") : drive_label(drive)) + ": " + report.folder;
    }
    if (report.state == "missing")
        return "Waiting for " + report.folder + ": connect the drive";
    return "Waiting: " + (report.folder.empty() ? std::string("the pointer file") : report.folder) +
           " is not a usable data folder";
}

// The home page's warning while the host waits for its data folder (`report` may be unknown: only STATUS data=held said it).
inline std::string held_text(const Report &report)
{
    if (report.known && report.state == "invalid")
        return "The host's data folder is not usable (" +
               (report.folder.empty() ? std::string("see the pointer file") : report.folder) +
               "). Choose in Settings > Data location.";
    if (report.known && !report.folder.empty())
    {
        const std::string drive = drive_of(report.folder);
        return "The host waits for its data on " + (drive.empty() ? std::string("its drive") : drive_label(drive)) + " (" +
               report.folder + "). Connect the drive, or choose in Settings > Data location.";
    }
    return "The host waits for its data folder. Connect its drive, or choose in Settings > Data location.";
}

// The change asked for, done when the host starts next; empty when none.
inline std::string pending_text(const Report &report)
{
    if (report.next.empty())
        return {};
    std::string target;
    if (report.next_to == "internal")
        target = "the console's folder";
    else
    {
        const std::string drive = drive_of(report.next_to);
        target = drive.empty() ? report.next_to : drive_label(drive);
    }
    const bool move = report.next == "move";
    return std::string("At the host's next start it ") + (move ? "moves its data to " : "uses the data on ") + target;
}

struct Row
{
    enum class Kind
    {
        move_to,      // copy the data to an empty folder on a drive
        use_on,       // switch to the data already on a drive
        move_back,    // copy it back to the console
        use_internal, // the drive is missing: use the console's folder (a new identity if none is there)
        cancel,       // drop the change asked for
        close,
    };
    Kind kind = Kind::close;
    std::string label;
    std::string folder; // the argument of MOVE or USE: a drive folder or "internal"; empty for cancel and close
};

// The rows the sheet offers, at most `max` (the first drives only when there are more), Close last.
inline std::vector<Row> sheet_rows(const Report &report, std::size_t max = 6)
{
    std::vector<Row> fixed;
    if (report.known)
    {
        if (!report.next.empty())
            fixed.push_back({Row::Kind::cancel, "Cancel the change", {}});
        if (report.state == "drive")
            fixed.push_back({Row::Kind::move_back, "Move back to the console", "internal"});
        else if (report.held())
            fixed.push_back({Row::Kind::use_internal, "Use the console's folder", "internal"});
    }
    std::vector<Row> out;
    const std::size_t room = max > fixed.size() + 1 ? max - fixed.size() - 1 : 0;
    if (report.known)
    {
        for (const Drive &drive : report.drives)
        {
            if (out.size() >= room)
                break;
            const std::string folder = folder_on(drive.root);
            if (report.state == "drive" && folder == report.folder)
                continue;
            // Nothing to copy while the data's folder is missing.
            if (drive.has == "empty" && !report.held())
                out.push_back({Row::Kind::move_to, "Move to the " + drive_label(drive.root), folder});
            else if (drive.has == "data")
                out.push_back({Row::Kind::use_on, "Use the data on the " + drive_label(drive.root), folder});
        }
    }
    for (Row &row : fixed)
        out.push_back(std::move(row));
    out.push_back({Row::Kind::close, "Close", {}});
    return out;
}

inline const char *private_keys_warning()
{
    return "The folder holds the host's private keys: whoever has the drive can pose as this host to your Moonlight devices. "
           "Keep the drive with the console.";
}

// The confirmation's text for a row (empty for cancel and close).
inline std::string confirm_text(Row::Kind kind)
{
    switch (kind)
    {
    case Row::Kind::move_to:
        return std::string("The host copies its identity, pairings and settings there, checks the copy, then removes the old "
                           "copy and restarts. ") +
               private_keys_warning();
    case Row::Kind::use_on:
        return std::string("The host uses the identity and pairings in this folder and restarts. What is on the console now stays "
                           "there unused. ") +
               private_keys_warning();
    case Row::Kind::move_back:
        return "The host copies its data back to the console, checks it, removes it from the drive and restarts.";
    case Row::Kind::use_internal:
        return "The host stops waiting for the drive and uses the console's folder. Without data there it makes a new identity, "
               "and your Moonlight devices must pair again.";
    default:
        return {};
    }
}

// Where the app reads and writes the host's files: <folder>/<name> for a drive folder, else the internal path. Empty
// `folder` means the internal one.
inline std::string file_in(std::string_view folder, std::string_view name)
{
    return std::string(folder.empty() ? std::string_view(kInternal) : folder) + "/" + std::string(name);
}

} // namespace psapp::data_location
