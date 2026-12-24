// SPDX-License-Identifier: GPL-3.0-only
// When the host starts its services again because its ports are gone (wait_or_ports_lost in main_ps5.cpp). Rest mode takes
// the ports while the console is still on its way there, about 16 s after it left its working state on a wired 11.40, and
// a start right then goes wrong: the disk no longer gives the host its files. With 0.9.4 the state file counted as broken, so
// every pairing was gone, and the host ended, most likely at the certificate it couldn't read. So the services wait until
// the console works again and the files they read are there. Portable and tested (tests/service_restart_test.cpp).
#pragma once
#include <utility>

namespace prospero {

class RestartWatch {
public:
    // One look at the ports: `refused` when one of them refuses connections, `console_works` unless the console left its
    // working state and isn't back yet (PowerWatch::left). `files_readable()` says whether the services can read what they
    // need, asked only when nothing else holds them. True when they should start again.
    template <typename FilesReadable>
    constexpr bool feed(bool refused, bool console_works, FilesReadable &&files_readable) {
        if (!refused) {
            up_ = true;
            refused_ = resting_ = unreadable_ = 0;
            return false;
        }
        if (!due(console_works)) return false;
        return std::forward<FilesReadable>(files_readable)() || ++unreadable_ >= kMostUnreadableLooks;
    }

    // The ports are gone and only the console or a file holds the start, so the next look should come soon: right after
    // waking somebody waits for the host.
    constexpr bool waiting() const { return resting_ > 0 || unreadable_ > 0; }

private:
    constexpr bool due(bool console_works) {
        if (!console_works) return ++resting_ >= kMostRestingLooks && up_;
        // Back from rest mode it is clear why the ports are gone. Otherwise a single refusal says little.
        return up_ && (resting_ > 0 || ++refused_ >= 2);
    }

    // Two minutes of looks a second apart while the host runs; on the way to rest mode it is stopped after about ten. Only
    // for a console whose power state never says that it works again: without its ports the host would be of no use.
    static constexpr int kMostRestingLooks = 120;
    // A minute after rest mode, for a drive that comes back late (data_location). Without its files the host then ends as
    // it starts its services, and can be started again; waiting on, it would have no port at all to say what is missing.
    static constexpr int kMostUnreadableLooks = 60;

    bool up_ = false;
    int refused_ = 0;
    int resting_ = 0;
    int unreadable_ = 0;
};

}  // namespace prospero
