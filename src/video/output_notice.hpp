// SPDX-License-Identifier: GPL-3.0-only
// What the console tells the player when its output is too small for the size a client asked for (issue 98). Portable, tested in
// tests/output_notice_test.cpp.
#pragma once
#include "capture/output_mode.h"
#include "video/capture_mode.hpp"
#include <string>

namespace prospero {

// Empty when there is nothing to say: the stream got its size, a size below 1080p was refused, the mode doesn't say that the
// output is the reason (a title that lets no 4K capture through), or a game holds the output at 120 Hz. That one ends with the
// game, and the log names it.
// The way out is a start without the HDMI cable: the console then outputs 4K, whatever its resolution setting says (measured on
// 13.00, a user on 14.42, docs/re/video-output.md).
inline std::string output_too_small_text(const CaptureMode &wanted, const CaptureMode &delivered, uint32_t output) {
    if (delivered.height >= wanted.height || wanted.height <= mode_1080p.height) return {};
    if (ps_output_holds(output, wanted.resolution) || ps_output_at_120hz(output)) return {};
    return "Streaming at " + std::to_string(delivered.height) + "p: the PS5's video output is too small for " +
           (wanted.height >= mode_2160p.height ? "4K" : "1440p") +
           ". Without a 4K screen, start the PS5 with the HDMI cable unplugged";
}

}  // namespace prospero
