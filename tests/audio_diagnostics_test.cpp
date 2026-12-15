// SPDX-License-Identifier: GPL-3.0-only
#include "audio/audio_diagnostics.hpp"

#include <cassert>
#include <chrono>
#include <limits>

using namespace std::chrono_literals;
using namespace prospero;

static void channel_levels() {
    AudioCaptureLevels levels;
    const auto now = AudioCaptureLevels::Clock::time_point{} + 2s;
    assert(levels.status(0, 0, now).rms == AudioCaptureLevels::Squares{});
    assert(levels.status(0, 8, now).requested_channels == 8);

    constexpr int channels = kAvcapSurroundChannels;
    float samples[2 * channels]{};
    samples[0] = 0.125f;
    samples[channels] = -0.125f;
    samples[5] = 0.5f;
    samples[channels + 5] = 0.5f;
    samples[11] = std::numeric_limits<float>::quiet_NaN();
    samples[channels + 11] = 0.25f;
    const auto squares = levels.read(samples, 2, channels, now);
    assert(squares[5] == 0.5);

    auto status = levels.status(channels, 6, now);
    assert(status.source_channels == channels && status.requested_channels == 6);
    assert(status.rms[0] == 0.125 && status.rms[1] == 0.0 && status.rms[5] == 0.5);
    assert(status.rms[11] == std::sqrt(0.0625 / 2.0));

    const float quiet[channels]{};
    levels.read(quiet, 1, channels, now + 250ms);
    status = levels.status(channels, 6, now + 250ms);
    assert(status.rms[5] == std::sqrt(0.5 / 3.0));
    levels.read(quiet, 1, channels, now + 300ms);
    assert(levels.status(channels, 6, now + 300ms).rms == status.rms);
    assert(levels.status(channels, 6, now + 1300ms).rms == AudioCaptureLevels::Squares{});

    levels.read(quiet, 1, channels, now + 1300ms);
    assert(levels.status(channels, 6, now + 1300ms).rms == AudioCaptureLevels::Squares{});
    levels.reset();
    const float stereo[] = {0.25f, -0.5f};
    levels.read(stereo, 1, 2, now + 1400ms);
    status = levels.status(2, 8, now + 1400ms);
    assert(status.source_channels == 2 && status.requested_channels == 8);
    assert(status.rms[0] == 0.25 && status.rms[1] == 0.5 && status.rms[5] == 0.0);
    levels.reset();
    assert(levels.status(0, 0, now + 1400ms).rms == AudioCaptureLevels::Squares{});
}

static void haptic_capture_and_transport() {
    HapticDiagnostics haptics;
    const auto now = HapticDiagnostics::Clock::time_point{} + 2s;
    assert(haptics.status(now).mode == HapticMode::off && haptics.status(now).state == HapticState::off);
    haptics.mode(HapticMode::native);
    assert(haptics.status(now).state == HapticState::idle);
    haptics.state(HapticState::waiting);
    assert(haptics.status(now).state == HapticState::waiting);

    assert(!haptics.captured(false, 0.0009f, now));
    assert(haptics.status(now).state == HapticState::rumble);
    assert(haptics.captured(true, 0.001f, now));
    auto status = haptics.status(now);
    assert(status.mode == HapticMode::native && status.state == HapticState::waveform);
    assert(status.packets == 2 && status.active_packets == 1);
    assert(status.blocks_sent == 0 && status.send_failures == 0);
    assert(haptics.status(now + 1s).state == HapticState::waiting);
    haptics.mode(HapticMode::rumble);
    assert(haptics.status(now).state == HapticState::waiting);

    haptics.block_result(true);
    haptics.block_result(true);
    haptics.block_result(false);
    haptics.state(HapticState::unavailable);
    assert(haptics.status(now).state == HapticState::unavailable);
    haptics.state(HapticState::blocked);
    assert(haptics.status(now).state == HapticState::blocked);
    haptics.mode(HapticMode::off);
    status = haptics.status(now);
    assert(status.state == HapticState::off && status.packets == 2 && status.active_packets == 1);
    assert(status.blocks_sent == 2 && status.send_failures == 1);
    haptics.mode(HapticMode::rumble);
    haptics.captured(false, 0.5f, now);
    status = haptics.status(now);
    assert(status.state == HapticState::rumble && status.packets == 3 && status.active_packets == 2);
    assert(status.blocks_sent == 2 && status.send_failures == 1);
}

int main() {
    channel_levels();
    haptic_capture_and_transport();
}
