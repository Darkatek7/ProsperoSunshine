// SPDX-License-Identifier: GPL-3.0-only
// haptic_blocked: its reason, files of older hosts, and HAPTICS on the control socket.
#include "input/haptic_block.hpp"
#include <cassert>
#include <cstdio>
#include <unistd.h>

using namespace prospero::haptic_block;

int main() {
    const auto file = std::filesystem::temp_directory_path() / ("haptic_blocked_" + std::to_string(getpid()));
    assert(read(file) == Reason::none);
    assert(command(file, "", false) == "OK blocked=0 reason=- restart=0");
    assert(command(file, "CLEAR", false) == "OK cleared restart=0");  // nothing there: fine

    write(file, Reason::stopped);
    assert(command(file, "", false) == "OK blocked=1 reason=stopped restart=0");
    write(file, Reason::fault);
    assert(command(file, "", true) == "OK blocked=1 reason=fault restart=1");
    assert(command(file, "clear", true) == "ERR usage: HAPTICS [CLEAR]");
    assert(read(file) == Reason::fault);

    // After a fault in this run the file goes, the channel stays closed until the restart.
    assert(command(file, "CLEAR", true) == "OK cleared restart=1");
    assert(read(file) == Reason::none);
    assert(command(file, "", true) == "OK blocked=1 reason=- restart=1");

    // An older host left it empty; anything else in it blocks too.
    std::ofstream(file).flush();
    assert(read(file) == Reason::unknown);
    std::ofstream(file) << "something else\n";
    assert(command(file, "", false) == "OK blocked=1 reason=unknown restart=0");
    assert(command(file, "CLEAR", false) == "OK cleared restart=0");
    std::puts("haptic_block_test ok");
}
