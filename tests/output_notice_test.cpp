// SPDX-License-Identifier: GPL-3.0-only
#include "video/output_notice.hpp"
#undef NDEBUG
#include <cassert>
#include <cstdio>

using namespace prospero;

int main() {
    // 0x14: the console at 1080p (13.00, 2026-12-29), where it refused 3840x2160.
    assert(output_too_small_text(mode_2160p, mode_1080p, 0x14) ==
           "Streaming at 1080p: the PS5's video output is too small for 4K. Without a 4K screen, start the PS5 with the HDMI cable "
           "unplugged");
    assert(output_too_small_text(mode_1440p, mode_1080p, 0x14).find("too small for 1440p.") != std::string::npos);
    // The stream got what it asked for, or asked for no more than 1080p.
    assert(output_too_small_text(mode_2160p, mode_2160p, 0x13c).empty());
    assert(output_too_small_text(mode_1080p, mode_1080p, 0x14).empty());
    assert(output_too_small_text(mode_720p, mode_1080p, 0x14).empty());
    // Refused although the output holds the size: the title in front is the reason.
    assert(output_too_small_text(mode_2160p, mode_1080p, 0x13c).empty());
    // 120 Hz, and no mode read.
    assert(output_too_small_text(mode_2160p, mode_1080p, 0x140).empty());
    assert(output_too_small_text(mode_1440p, mode_1080p, 0x44).empty());
    assert(output_too_small_text(mode_2160p, mode_1080p, 0).empty());
    std::puts("PASS: output notice (a 1080p output named for 1440p and 4K, silent at 120 Hz and for a title's refusal)");
    return 0;
}
