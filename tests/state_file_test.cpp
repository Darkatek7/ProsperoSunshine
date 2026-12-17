// SPDX-License-Identifier: GPL-3.0-only
#include "control/state_file.hpp"
#include <cassert>
#include <filesystem>
#include <fstream>
#include <set>
using namespace prospero::state_file;

namespace {
read_result ok(std::string text) {
    read_result r;
    r.state = status::ok;
    r.text = std::move(text);
    return r;
}
read_result failed(const char *call, int error) {
    read_result r;
    r.state = status::unreadable;
    r.call = call;
    r.error = error;
    return r;
}
read_result missing() {
    read_result r;
    r.state = status::missing;
    r.call = "open";
    r.error = ENOENT;
    return r;
}

// Stands in for "parses as JSON".
bool parses(const std::string &text) { return text.starts_with("{") && text.ends_with("}"); }

struct script {
    explicit script(std::vector<read_result> r) : reads(std::move(r)) {}
    std::vector<read_result> reads;
    std::size_t next = 0;
    std::vector<int> pauses;
    read_result settle(int tries = 4) {
        return read_settled([&] { return reads.at(next++); }, parses, [&](int n) { pauses.push_back(n); }, tries);
    }
};
}  // namespace

int main() {
    {  // a good file is taken at once
        script s{std::vector<read_result>{ok("{\"root\":1}")}};
        const auto r = s.settle();
        assert(r.state == status::ok && r.text == "{\"root\":1}" && r.tries == 1 && s.pauses.empty());
    }
    {  // a first start: no file, nothing to wait for
        script s{std::vector<read_result>{missing()}};
        const auto r = s.settle();
        assert(r.state == status::missing && r.tries == 1 && s.pauses.empty());
    }
    {  // issue 88: an open that fails for a moment doesn't lose the file
        script s{std::vector<read_result>{failed("open", EIO), failed("open", EMFILE), ok("{}")}};
        const auto r = s.settle();
        assert(r.state == status::ok && r.tries == 3 && (s.pauses == std::vector<int>{1, 2}));
    }
    {  // still failing after every try: unreadable, with the error, never invalid
        script s{std::vector<read_result>{failed("open", EACCES), failed("open", EACCES), failed("read", EIO),
                                          failed("read", EIO)}};
        const auto r = s.settle();
        assert(r.state == status::unreadable && r.error == EIO && std::string(r.call) == "read" && r.tries == 4);
        assert((s.pauses == std::vector<int>{1, 2, 3}));
        assert(describe(r) == "read: " + std::generic_category().message(EIO));
    }
    {  // the same broken bytes every time: invalid, and only then
        const std::string zeros(3, '\0');
        script s{std::vector<read_result>{ok(zeros), ok(zeros), ok(zeros), ok(zeros)}};
        const auto r = s.settle();
        assert(r.state == status::invalid && r.tries == 4 && s.pauses.size() == 3);
        assert(describe(r).find("isn't valid JSON") != std::string::npos);
    }
    {  // half written by someone else, then complete
        script s{std::vector<read_result>{ok("{\"ro"), ok("{\"root\":1}")}};
        assert(s.settle().state == status::ok);
    }
    {  // bytes that change between reads are no proof the file is broken
        script s{std::vector<read_result>{ok("{\"a"), ok("{\"ab"), ok("{\"ab"), ok("{\"ab")}};
        const auto r = s.settle();
        assert(r.state == status::unreadable && r.text.empty() && describe(r) == "its contents changed between reads");
    }
    {  // a failed read before broken bytes: unreadable, the error kept for the log
        script s{std::vector<read_result>{failed("open", EIO), ok("x"), ok("x"), ok("x")}};
        const auto r = s.settle();
        assert(r.state == status::unreadable && r.error == EIO && std::string(r.call) == "open" && r.tries == 4);
    }
    {  // gone after a failed look: not a first start
        script s{std::vector<read_result>{failed("open", EIO), missing(), missing(), missing()}};
        const auto r = s.settle();
        assert(r.state == status::unreadable && r.error == ENOENT);
    }
    {  // at least one try
        script s{std::vector<read_result>{failed("open", EIO)}};
        assert(s.settle(0).state == status::unreadable && s.next == 1);
    }

    // Backups are never written over.
    std::set<std::string> taken;
    const auto exists = [&](const std::string &name) { return taken.count(name) != 0; };
    assert(set_aside_name("/d/s.json", exists) == "/d/s.json.corrupt");
    taken.insert("/d/s.json.corrupt");
    assert(set_aside_name("/d/s.json", exists) == "/d/s.json.corrupt.1");
    taken.insert("/d/s.json.corrupt.1");
    taken.insert("/d/s.json.corrupt.3");
    assert(set_aside_name("/d/s.json", exists) == "/d/s.json.corrupt.2");
    taken.insert("/d/s.json.corrupt.2");
    assert(set_aside_name("/d/s.json", exists, 3).empty());
    const auto names = backup_names("/d/s.json", 2);
    assert((names == std::vector<std::string>{"/d/s.json.tmp", "/d/s.json.corrupt", "/d/s.json.corrupt.1", "/d/s.json.corrupt.2"}));

    assert(parent_of("/data/x/s.json") == "/data/x" && parent_of("/s.json") == "/" && parent_of("s.json") == ".");

    // On real files.
    namespace fs = std::filesystem;
    const auto dir = fs::temp_directory_path() / ("state_file_test_" + std::to_string(getpid()));
    fs::create_directories(dir);
    const std::string file = (dir / "sunshine_state.json").string();
    assert(read_once(file).state == status::missing);
    const auto no_folder = read_once((dir / "not mounted" / "sunshine_state.json").string());
    assert(no_folder.state == status::unreadable && no_folder.error == ENOENT);
    std::string big = "{";
    big.append(40000, ' ');
    big += "}";
    std::ofstream(file, std::ios::binary) << big;
    const auto read = read_settled([&] { return read_once(file); }, parses, [](int) {}, 4);
    assert(read.state == status::ok && read.text == big);
    fs::remove(file);
    fs::create_directory(file);  // a folder in its place: open works, read fails (EISDIR), as root too
    const auto folder = read_settled([&] { return read_once(file); }, parses, [](int) {}, 2);
    assert(folder.state == status::unreadable && folder.error == EISDIR && std::string(folder.call) == "read");
    fs::remove_all(dir);
    return 0;
}
