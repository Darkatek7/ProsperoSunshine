// SPDX-License-Identifier: GPL-3.0-only
#include "input/pad_test.hpp"
#include <cassert>
#include <iostream>
#include <thread>
using namespace prospero::pad_test;
using namespace std::chrono_literals;

int main() {
    const auto t0 = Board::clock::time_point{} + 1000s;
    Board b;
    assert(b.snapshot(t0).empty());

    // Out of range: ignored.
    b.record(-1, 1, 0, 0, 0, 0, 0, 0, t0);
    b.record(slots, 1, 0, 0, 0, 0, 0, 0, t0);
    b.clear(-1);
    b.clear(slots);
    assert(b.snapshot(t0).empty());

    // Recorded as sent, listed by slot.
    b.record(3, 0x200 | 0x4000, 0, 255, 10, 20, 0, 255, t0);
    b.record(1, 0x1, 128, 128, 128, 128, 7, 8, t0 + 5ms);
    auto pads = b.snapshot(t0 + 50ms);
    assert(pads.size() == 2);
    assert(pads[0].nr == 1 && pads[0].buttons == 0x1 && pads[0].lt == 7 && pads[0].rt == 8 && pads[0].age_ms == 45);
    assert(pads[1].nr == 3 && pads[1].buttons == (0x200 | 0x4000) && pads[1].lx == 0 && pads[1].ly == 255 &&
           pads[1].rx == 10 && pads[1].ry == 20 && pads[1].lt == 0 && pads[1].rt == 255 && pads[1].age_ms == 50);

    // A newer state replaces the older one.
    b.record(3, 0, 1, 2, 3, 4, 5, 6, t0 + 60ms);
    pads = b.snapshot(t0 + 60ms);
    assert(pads.size() == 2 && pads[1].buttons == 0 && pads[1].lx == 1 && pads[1].rt == 6 && pads[1].age_ms == 0);

    // Neutral: released and centred, still listed.
    b.neutral(3, t0 + 70ms);
    pads = b.snapshot(t0 + 70ms);
    assert(pads[1].buttons == 0 && pads[1].lx == 128 && pads[1].ly == 128 && pads[1].rx == 128 && pads[1].ry == 128 &&
           pads[1].lt == 0 && pads[1].rt == 0);

    // A pad that left is gone.
    b.clear(1);
    pads = b.snapshot(t0 + 70ms);
    assert(pads.size() == 1 && pads[0].nr == 3);

    // A pad left alone stays, however old its state: only its leaving clears it.
    pads = b.snapshot(t0 + 70ms + 1h);
    assert(pads.size() == 1 && pads[0].age_ms == 3600000);
    // A clock read before the record (another thread) gives age 0, not a negative one.
    b.record(2, 0, 128, 128, 128, 128, 0, 0, t0 + 1s);
    pads = b.snapshot(t0);
    assert(pads.size() == 2 && pads[0].nr == 2 && pads[0].age_ms == 0);

    b.clear_all();
    assert(b.snapshot(t0).empty());

    // Input threads record while the web server reads (run under the sanitizers; a data race would show with TSan).
    {
        Board shared;
        std::jthread writer([&shared] {
            for (int i = 0; i < 20000; ++i) {
                const auto v = static_cast<uint8_t>(i);
                shared.record(i % slots, i, v, v, v, v, v, v);
                if (i % 97 == 0) shared.clear(i % slots);
            }
        });
        for (int i = 0; i < 2000; ++i) {
            for (const auto &pad : shared.snapshot()) {
                // Every field of one entry comes from the same record.
                assert(pad.lx == pad.ly && pad.ly == pad.rx && pad.rx == pad.ry && pad.ry == pad.lt && pad.lt == pad.rt);
                assert(pad.lx == static_cast<uint8_t>(pad.buttons));
            }
        }
    }

    // The host's board is one.
    assert(&board() == &board());
    std::cout << "pad_test_test: OK\n";
}
