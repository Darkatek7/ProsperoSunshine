// SPDX-License-Identifier: GPL-3.0-only
// The web page's live controller tester (GET /api/padtest; issue 72): the last DualSense state the host sent to each virtual
// pad that the console accepted (after mapping, PS/Create gates and passing the controller). Kept in memory only, one
// entry per slot, never logged or written; a slot is cleared when its pad leaves the console. The input code records under
// input.mutex; the web server reads a copy under this board's own lock, which is a leaf: nothing is called while it is held.
// Portable, tested in tests/pad_test_test.cpp.
#pragma once
#include <array>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <mutex>
#include <vector>

namespace prospero::pad_test {

// Matches MAX_GAMEPADS (Sunshine's platform/common.h); a slot past it is ignored.
inline constexpr int slots = 16;

struct Pad {
    int nr = 0;
    // ScePadButton bits (gamepad_map.hpp, dualsense::).
    uint32_t buttons = 0;
    // 0..255; sticks centred at 128 (up and left are 0).
    uint8_t lx = 128, ly = 128, rx = 128, ry = 128, lt = 0, rt = 0;
    // Milliseconds since it was sent.
    int64_t age_ms = 0;
};

class Board {
public:
    using clock = std::chrono::steady_clock;

    void record(int nr, uint32_t buttons, uint8_t lx, uint8_t ly, uint8_t rx, uint8_t ry, uint8_t lt, uint8_t rt,
                clock::time_point now = clock::now()) {
        if (nr < 0 || nr >= slots) return;
        std::lock_guard lock(mutex_);
        slots_[nr] = Slot{true, now, buttons, lx, ly, rx, ry, lt, rt};
    }
    // Released, sticks centred: what ps_pad_neutral sends.
    void neutral(int nr, clock::time_point now = clock::now()) { record(nr, 0, 128, 128, 128, 128, 0, 0, now); }
    // The pad left the console.
    void clear(int nr) {
        if (nr < 0 || nr >= slots) return;
        std::lock_guard lock(mutex_);
        slots_[nr] = {};
    }
    void clear_all() {
        std::lock_guard lock(mutex_);
        slots_ = {};
    }
    // The pads on the console, by slot. A pad left alone keeps its last state (a client sends only changes); age_ms says
    // how old it is.
    std::vector<Pad> snapshot(clock::time_point now = clock::now()) const {
        std::vector<Pad> pads;
        std::lock_guard lock(mutex_);
        for (int nr = 0; nr < slots; ++nr) {
            const Slot &s = slots_[nr];
            if (!s.set) continue;
            const auto age = now >= s.at ? now - s.at : clock::duration::zero();
            pads.push_back(Pad{nr, s.buttons, s.lx, s.ly, s.rx, s.ry, s.lt, s.rt,
                               std::chrono::duration_cast<std::chrono::milliseconds>(age).count()});
        }
        return pads;
    }

private:
    struct Slot {
        bool set = false;
        clock::time_point at{};
        uint32_t buttons = 0;
        uint8_t lx = 128, ly = 128, rx = 128, ry = 128, lt = 0, rt = 0;
    };
    mutable std::mutex mutex_;
    std::array<Slot, slots> slots_{};
};

// The host's one board.
inline Board &board() {
    static Board instance;
    return instance;
}

}  // namespace prospero::pad_test
