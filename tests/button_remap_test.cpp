// SPDX-License-Identifier: GPL-3.0-only
// Per-title button swaps (input/button_remap.hpp, GitHub issue 74): the file's lines, what is refused, and that applying
// them only trades the named buttons, never touches PS, Create, Options or the touchpad, and moves a trigger's analog
// value with its bit.
#include "input/button_remap.hpp"
#include <cassert>
#include <cstdio>
#include <string>

using namespace prospero;
namespace ds = prospero::dualsense;

static PadState state(uint32_t buttons, uint8_t l2 = 0, uint8_t r2 = 0) { return PadState{buttons, 1, 2, 3, 4, l2, r2}; }

static void swaps_basic() {
    ButtonSwaps swaps;
    assert(swaps.empty() && swaps.describe() == "none");
    assert(swaps.add(ds::cross, ds::circle));
    assert(swaps.add(ds::l1, ds::r1));
    assert(swaps.size() == 2 && swaps.describe() == "cross=circle l1=r1");
    // A button in a swap already, a button with itself, a privileged one, a trigger with a face button.
    assert(!swaps.add(ds::cross, ds::square) && !swaps.add(ds::square, ds::circle));
    assert(!swaps.add(ds::square, ds::square));
    assert(!swaps.add(ds::ps, ds::square) && !swaps.add(ds::square, ds::create) && !swaps.add(ds::options, ds::triangle));
    assert(!swaps.add(ds::touchpad, ds::up));
    assert(!swaps.add(ds::l2, ds::square) && !swaps.add(ds::triangle, ds::r2));
    assert(!swaps.add(ds::cross | ds::square, ds::up));  // one button per side
    assert(swaps.size() == 2);
    assert(!(swaps.mask() & remap_never));

    auto s = state(ds::cross | ds::square);
    apply_swaps(swaps, s);
    assert(s.buttons == (ds::circle | ds::square));
    // Both held: both still held.
    s = state(ds::cross | ds::circle | ds::l1);
    apply_swaps(swaps, s);
    assert(s.buttons == (ds::cross | ds::circle | ds::r1));
    // Sticks and triggers untouched without a trigger swap.
    s = state(ds::r1, 10, 200);
    apply_swaps(swaps, s);
    assert(s.buttons == ds::l1 && s.lx == 1 && s.ly == 2 && s.rx == 3 && s.ry == 4 && s.l2 == 10 && s.r2 == 200);
}

static void privileged_pass() {
    ButtonSwaps swaps;
    // Every allowed pair at once: seven swaps, each button once.
    assert(swaps.add(ds::cross, ds::circle) && swaps.add(ds::square, ds::triangle) && swaps.add(ds::l1, ds::r1) &&
           swaps.add(ds::l3, ds::r3) && swaps.add(ds::up, ds::down) && swaps.add(ds::left, ds::right) &&
           swaps.add(ds::l2, ds::r2));
    assert(swaps.size() == ButtonSwaps::max);
    for (const uint32_t bit : {ds::ps, ds::create, ds::options, ds::touchpad}) {
        auto s = state(bit);
        apply_swaps(swaps, s);
        assert(s.buttons == bit);
    }
    auto s = state(ds::ps | ds::create | ds::options | ds::touchpad | ds::cross);
    apply_swaps(swaps, s);
    assert(s.buttons == (ds::ps | ds::create | ds::options | ds::touchpad | ds::circle));
    // No state can produce a privileged bit that wasn't in it.
    for (uint32_t bits = 0; bits < (1u << 21); bits += 1) {
        if (bits & remap_never) continue;
        auto t = state(bits);
        apply_swaps(swaps, t);
        assert(!(t.buttons & remap_never));
        // A permutation: as many buttons out as in.
        assert(__builtin_popcount(t.buttons) == __builtin_popcount(bits));
    }
}

static void triggers_move_with_bits() {
    ButtonSwaps swaps;
    assert(swaps.add(ds::l2, ds::r2));
    auto s = state(ds::l2, 180, 0);
    apply_swaps(swaps, s);
    assert(s.buttons == ds::r2 && s.l2 == 0 && s.r2 == 180);
    s = state(ds::r2 | ds::cross, 0, 255);
    apply_swaps(swaps, s);
    assert(s.buttons == (ds::l2 | ds::cross) && s.l2 == 255 && s.r2 == 0);
    // Pulled a little, no bit yet: the value still moves.
    s = state(0, 30, 0);
    apply_swaps(swaps, s);
    assert(s.buttons == 0 && s.l2 == 0 && s.r2 == 30);
}

static void empty_changes_nothing() {
    const ButtonSwaps none;
    auto s = state(0x1fffff, 7, 9);
    apply_swaps(none, s);
    assert(s.buttons == 0x1fffff && s.l2 == 7 && s.r2 == 9);
}

static void title_ids() {
    assert(remap_title("PPSA01234") == "PPSA01234");
    assert(remap_title("cusa12345") == "CUSA12345");
    assert(!remap_title("PPSA0123") && !remap_title("PPSA012345") && !remap_title("PPS101234") && !remap_title("PPSA0123X"));
    assert(!remap_title("") && !remap_title("*"));
}

static void parse_lines() {
    const auto table = parse_remap("# my games\n"
                                   "PPSA01234 cross=circle l1=r1   # shooter\r\n"
                                   "\n"
                                   "   \t\n"
                                   "cusa12345 Square=Triangle L2=R2\n"
                                   "PPSA00001 UP=down left=RIGHT l3=r3");
    assert(table.notes.empty());
    assert(table.titles.size() == 3);
    assert(table.of("PPSA01234").describe() == "cross=circle l1=r1");
    assert(table.of("CUSA12345").describe() == "square=triangle l2=r2");
    assert(table.of("PPSA00001").describe() == "up=down left=right l3=r3");
    assert(table.of("PPSA99999").empty());
    assert(table.of("").empty());
}

static void parse_refuses() {
    const auto table = parse_remap("PPSA0001 cross=circle\n"            // 1: title too short
                                   "PPSA00002\n"                        // 2: no swaps
                                   "PPSA00003 cross=ps\n"               // 3: privileged
                                   "PPSA00004 create=cross\n"           // 4: privileged
                                   "PPSA00005 options=square\n"         // 5: refused
                                   "PPSA00006 touchpad=cross\n"         // 6: refused
                                   "PPSA00007 l2=cross\n"               // 7: trigger with a face button
                                   "PPSA00008 cross=circle circle=square\n"  // 8: circle twice
                                   "PPSA00009 cross=cross\n"            // 9: itself
                                   "PPSA00010 cross->circle\n"          // 10: not a swap
                                   "PPSA00011 cross=circle=square\n"    // 11: two =
                                   "PPSA00012 cross=circle x=square\n"  // 12: unknown name, whole line out
                                   "PPSA00013 l1=r1\n"                  // 13: fine
                                   "ppsa00013 cross=circle\n");         // 14: replaces 13
    assert(table.titles.size() == 1);
    assert(table.of("PPSA00013").describe() == "cross=circle");
    assert(table.of("PPSA00012").empty());  // nothing half applied
    assert(table.notes.size() == 13);
    for (int line = 1; line <= 12; ++line) assert(table.notes[line - 1].starts_with("line " + std::to_string(line) + ": "));
    assert(table.notes[0].find("isn't a title ID") != std::string::npos);
    assert(table.notes[1].find("no swaps") != std::string::npos);
    assert(table.notes[2].find("\"ps\" isn't a button that can swap") != std::string::npos);
    assert(table.notes[3].find("\"create\" isn't a button") != std::string::npos);
    assert(table.notes[6].find("only with each other") != std::string::npos);
    assert(table.notes[7].find("already swaps") != std::string::npos);
    assert(table.notes[8].find("with itself") != std::string::npos);
    assert(table.notes[9].find("isn't a swap") != std::string::npos);
    assert(table.notes[10].find("isn't a swap") != std::string::npos);
    assert(table.notes[11].find("\"x\" isn't a button") != std::string::npos);
    assert(table.notes[12].starts_with("line 14: ") && table.notes[12].find("named again") != std::string::npos);
}

static void parse_odd_input() {
    assert(parse_remap("").titles.empty() && parse_remap("").notes.empty());
    assert(parse_remap("\n\n\n").notes.empty());
    // A NUL or other bytes just make a line wrong.
    static constexpr char bytes[] = "PPSA00001 cross=ci\0rcle\nPPSA00002 \xff=cross\n";
    const std::string junk(bytes, sizeof bytes - 1);
    const auto table = parse_remap(junk);
    assert(table.titles.empty() && table.notes.size() == 2);
}

static void trigger_layout() {
    const auto layout = parse_remap("PPSA01234 l2=r2 r2_max=180 l2_max=220").of("PPSA01234");
    assert(layout.describe() == "l2=r2 l2_max=220 r2_max=180");
    auto pad = state(ds::r2, 5, 180);
    apply_swaps(layout, pad);
    assert(pad.buttons == ds::l2 && pad.l2 == 255 && pad.r2 == 5);
    for (int limit = 32; limit <= 255; ++limit) {
        for (int i = 0; i <= 255; ++i) {
            const int pull = calibrated_pull(i, limit);
            assert((pull >= trigger_threshold) == (i >= trigger_threshold));
            assert((pull == 255) == (i >= limit));
            assert(!i || pull >= calibrated_pull(i - 1, limit));
            assert(calibrated_pull(i, 0) == i && calibrated_pull(i, 255) == i);
        }
    }
    TriggerBlock effect{1, 0x26, 7};
    effect[11] = 8;
    effect[23] = 9;
    const auto moved = physical_effects(layout, effect);
    assert(moved[0] == 2 && moved[12] == 0x26 && moved[13] == 7 && moved[22] == 8 && moved[23] == 9);
    assert(physical_effects(layout, moved) == effect);
    const auto off = parse_remap("PPSA01234 effects=off").of("PPSA01234");
    assert(!off.empty() && physical_effects(off, effect) == triggers_off);
    assert(physical_effects({}, effect) == effect);
    for (auto bad : {"r2_max=256", "l2_max=31", "l2_max=", "l2_max=32 l2_max=70", "r2_max=8x", "effects=off effects=off"})
        assert(parse_remap(std::string("PPSA01234 cross=circle ") + bad).titles.empty());
}

int main() {
    trigger_layout();
    swaps_basic();
    privileged_pass();
    triggers_move_with_bits();
    empty_changes_nothing();
    title_ids();
    parse_lines();
    parse_refuses();
    parse_odd_input();
    std::puts("button_remap_test: OK");
}
