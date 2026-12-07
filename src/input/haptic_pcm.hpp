// SPDX-License-Identifier: GPL-3.0-only
// The console's haptic channel as Vibepollo's DualSense waveform extension (docs/re/haptics.md, "Wellenform zum Client"):
// control message 0x5601 with 5 ms of 48 kHz 16-bit stereo, for a session that asked for it (feature 0x04) and a controller
// that plays it (capability 0x8000). The channel has 3 kHz, so each sample becomes 16. Clients keep at most 20 ms and throw
// away a burst, so the blocks go out one per 5 ms. Portable, tested in tests/haptic_pcm_test.cpp.
#pragma once
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <optional>

namespace prospero::haptic_pcm {

// From Nonary/moonlight-common-c src/ControllerHaptics.h, which clients build against.
inline constexpr std::uint16_t kPacketType = 0x5601;
inline constexpr std::uint8_t kChannel = 0x08;                  // ENet channel, unreliable
inline constexpr std::uint16_t kControllerCapability = 0x8000;  // LI_CCAP_HAPTICS_PCM
inline constexpr std::uint32_t kSessionFeature = 0x04;          // ML_FF_HAPTICS_PCM in x-ml-general.featureFlags
inline constexpr std::size_t kHeaderSize = 12;
inline constexpr std::size_t kBlockFrames = 240;
inline constexpr std::size_t kPayloadSize = kHeaderSize + kBlockFrames * 4;

inline constexpr std::size_t kInputFrames = 64;  // samples in one packet of the channel (kHapticFrames)
inline constexpr std::size_t kUpsample = 16;     // 3 kHz to 48 kHz
inline constexpr auto kBlockTime = std::chrono::microseconds(5000);

// The channel's float stereo as 16 bit, scaled by haptic_strength in percent. What isn't a number is silence.
inline void to_pcm16(const float *in, std::size_t frames, int percent, std::int16_t *out) {
    const float gain = static_cast<float>(std::clamp(percent, 0, 200)) / 100.0f * 32767.0f;
    for (std::size_t i = 0; i < frames * 2; ++i) {
        const float sample = std::isfinite(in[i]) ? in[i] * gain : 0.0f;
        out[i] = static_cast<std::int16_t>(std::lround(std::clamp(sample, -32767.0f, 32767.0f)));
    }
}

struct Block {
    std::uint32_t sequence = 0;
    std::array<std::int16_t, kBlockFrames * 2> samples{};  // left, right
};

// The message after the control header: version 1, format 1 (48 kHz S16LE stereo), controller, sequence, frame count,
// reserved 0, then the samples. All little endian.
inline std::array<std::uint8_t, kPayloadSize> encode(std::uint16_t controller, const Block &block) {
    std::array<std::uint8_t, kPayloadSize> out{};
    const auto put16 = [&](std::size_t at, std::uint16_t value) {
        out[at] = static_cast<std::uint8_t>(value);
        out[at + 1] = static_cast<std::uint8_t>(value >> 8);
    };
    out[0] = 1;
    out[1] = 1;
    put16(2, controller);
    put16(4, static_cast<std::uint16_t>(block.sequence));
    put16(6, static_cast<std::uint16_t>(block.sequence >> 16));
    put16(8, kBlockFrames);
    for (std::size_t i = 0; i < block.samples.size(); ++i) put16(kHeaderSize + 2 * i, static_cast<std::uint16_t>(block.samples[i]));
    return out;
}

// One controller's waveform on its way to the client: push() each packet of the channel as it comes, next() as often as
// the sender looks (every few ms) and send what it gives. A packet holds 21 ms; sent at once, a client keeping 20 ms would
// drop it. After a stall at most two blocks go out together, and silence after the last few blocks isn't sent at all: the
// client goes back to plain rumble 100 ms after it last heard something.
class Pacer {
public:
    using clock = std::chrono::steady_clock;

    void push(const std::int16_t *in, std::size_t frames, clock::time_point now) {
        if (pending_.size() < kBlockFrames * 2 && due_ < now) due_ = now;  // nothing was waiting: start now, not in the past
        for (std::size_t i = 0; i < frames; ++i) {
            for (std::size_t k = 1; k <= kUpsample; ++k) {
                for (std::size_t c = 0; c < 2; ++c) {
                    const int from = last_[c], to = in[2 * i + c];
                    pending_.push_back(static_cast<std::int16_t>(from + (to - from) * static_cast<int>(k) / static_cast<int>(kUpsample)));
                }
            }
            last_ = {in[2 * i], in[2 * i + 1]};
        }
        // The console's clock runs a little apart from ours; a lag past three packets goes rather than growing.
        if (pending_.size() > kMaxPending * 2) pending_.erase(pending_.begin(), pending_.end() - kMaxPending * 2);
    }

    std::optional<Block> next(clock::time_point now) {
        while (pending_.size() >= kBlockFrames * 2 && now >= due_) {
            due_ = std::max(due_, now - kBlockTime) + kBlockTime;
            Block block;
            std::copy_n(pending_.begin(), block.samples.size(), block.samples.begin());
            pending_.erase(pending_.begin(), pending_.begin() + block.samples.size());
            const bool silent = std::all_of(block.samples.begin(), block.samples.end(), [](std::int16_t s) { return s == 0; });
            quiet_ = silent ? quiet_ + 1 : 0;
            if (quiet_ > kTail) continue;
            block.sequence = sequence_++;
            return block;
        }
        return std::nullopt;
    }

    // Another client or controller takes the waveform over: nothing of the last one's reaches it.
    void reset() {
        pending_.clear();
        last_ = {};
        quiet_ = kTail;
    }

private:
    static constexpr std::size_t kMaxPending = 3 * kInputFrames * kUpsample;  // frames, 64 ms
    static constexpr int kTail = 4;                                           // silent blocks sent after a sound, 20 ms

    std::deque<std::int16_t> pending_;  // interleaved
    std::array<int, 2> last_{};
    clock::time_point due_{};
    std::uint32_t sequence_ = 0;
    int quiet_ = kTail;
};

}  // namespace prospero::haptic_pcm
