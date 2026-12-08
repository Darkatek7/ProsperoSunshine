// SPDX-License-Identifier: GPL-3.0-only
// The console's haptic channel as Vibepollo's DualSense waveform extension (docs/re/haptics.md, "Wellenform zum Client"):
// control message 0x5601 with 5 ms of 48 kHz 16-bit stereo, for a session that asked for it (feature 0x04) and a controller
// that plays it (capability 0x8000). The channel has 3 kHz, so each sample becomes 16. Clients keep at most 20 ms and throw
// away a burst, so the blocks go out one per 5 ms. Portable, tested in tests/haptic_pcm_test.cpp.
#pragma once
#include <algorithm>
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <deque>
#include <memory>
#include <mutex>
#include <optional>
#include <utility>

namespace prospero::haptic_pcm {

// From Nonary/moonlight-common-c src/ControllerHaptics.h, which clients build against.
inline constexpr std::uint16_t kPacketType = 0x5601;
inline constexpr std::uint8_t kChannel = 0x08;                  // ENet channel, unreliable
inline constexpr std::uint16_t kControllerCapability = 0x8000;  // LI_CCAP_HAPTICS_PCM
inline constexpr std::uint32_t kSessionFeature = 0x04;          // ML_FF_HAPTICS_PCM in x-ml-general.featureFlags
inline constexpr std::size_t kHeaderSize = 12;
inline constexpr std::size_t kBlockFrames = 240;
inline constexpr std::size_t kPayloadSize = kHeaderSize + kBlockFrames * 4;
inline constexpr std::size_t kControllers = 16;  // Moonlight's controller numbers

inline constexpr std::size_t kInputFrames = 64;  // samples in one packet of the channel (kHapticFrames)
inline constexpr std::size_t kUpsample = 16;     // 3 kHz to 48 kHz
inline constexpr std::size_t kOutputRate = 48000;
inline constexpr auto kBlockTime = std::chrono::microseconds(5000);

// The oldest a sample may be when it goes out, from its capture. On a healthy stream it is one packet (21 ms) plus what the
// Pacer holds back while the console's clock runs ahead of ours (at most 64 ms, kMaxPending); 100 ms leaves room for a late
// read on top. What a stall of the control thread held back longer would no longer belong to what the picture shows.
inline constexpr auto kMaxAge = std::chrono::milliseconds(100);
// The channel sends a packet every 21 ms, sound or not. A longer pause between two is a break: what was left of the packet
// before, and the line from its last sample to the next one, belong to another moment.
inline constexpr auto kGap = std::chrono::milliseconds(50);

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

// Whether a session's control stream can carry the waveform. It needs control v2 (protocol 13 with SS_ENC_CONTROL_V2):
// without encryption a message goes in GameStream's older framing, which a client parses differently, and the older
// encryption counts its IV in 8 bits, which 200 messages a second wrap within about a second. And the client's ENet peer
// must have channel 8: a send on a channel it lacks fails. unknown until the control stream connects; ended with its session.
enum class Transport { unknown, ready, no_control_v2, few_channels, ended };

inline Transport transport_for(bool control_v2, std::size_t channels) {
    if (!control_v2) return Transport::no_control_v2;
    if (channels <= kChannel) return Transport::few_channels;
    return Transport::ready;
}

// One controller's waveform on its way to the client: push() each packet of the channel as it comes, with the time it was
// read, next() as often as the sender looks (every few ms) and send what it gives. A packet holds 21 ms; sent at once, a
// client keeping 20 ms would drop it. After a stall at most two blocks go out together, nothing older than kMaxAge goes out,
// and silence after the last few blocks isn't sent at all. A cut (reset, a gap, samples dropped for their age) skips one
// sequence number: the sequence keeps rising, as clients drop a block that isn't newer than the last, and the skipped one
// tells them a break came, after which Nonary's renderer starts its history anew.
class Pacer {
public:
    using clock = std::chrono::steady_clock;

    void push(const std::int16_t *in, std::size_t frames, clock::time_point captured) {
        if (fed_ && captured - captured_ > kGap) reset();
        fed_ = true;
        captured_ = captured;
        if (pending_.size() < kBlockFrames * 2 && due_ < captured)
            due_ = captured;  // nothing was waiting: start now, not in the past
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
        drop_stale(now);
        while (pending_.size() >= kBlockFrames * 2 && now >= due_) {
            due_ = std::max(due_, now - kBlockTime) + kBlockTime;
            Block block;
            std::copy_n(pending_.begin(), block.samples.size(), block.samples.begin());
            pending_.erase(pending_.begin(), pending_.begin() + block.samples.size());
            const bool silent = std::all_of(block.samples.begin(), block.samples.end(), [](std::int16_t s) { return s == 0; });
            quiet_ = silent ? quiet_ + 1 : 0;
            if (quiet_ > kTail) continue;
            if (std::exchange(cut_, false) && sent_) ++sequence_;
            sent_ = true;
            block.sequence = sequence_++;
            return block;
        }
        return std::nullopt;
    }

    // Another client or controller takes the waveform over, or it sounds different from now: nothing of before goes out,
    // neither what waits nor the line from the last sample. The sequence goes on.
    void reset() {
        pending_.clear();
        last_ = {};
        quiet_ = kTail;
        fed_ = false;
        cut_ = true;
    }

    std::size_t pending_frames() const { return pending_.size() / 2; }

private:
    static constexpr std::size_t kMaxPending = 3 * kInputFrames * kUpsample;  // frames, 64 ms
    static constexpr int kTail = 4;                                           // silent blocks sent after a sound, 20 ms

    // The oldest sample waiting was read the time all waiting samples play before the last read.
    void drop_stale(clock::time_point now) {
        if (pending_.empty()) return;
        const auto held = std::chrono::microseconds(pending_frames() * 1000000 / kOutputRate);
        const auto over = std::chrono::duration_cast<std::chrono::microseconds>(now - captured_ + held - kMaxAge);
        if (over.count() <= 0) return;
        const auto frames = static_cast<std::size_t>((over.count() * static_cast<long long>(kOutputRate) + 999999) / 1000000);
        if (frames >= pending_frames()) {
            reset();
            return;
        }
        pending_.erase(pending_.begin(), pending_.begin() + static_cast<std::ptrdiff_t>(frames * 2));
        cut_ = true;
    }

    std::deque<std::int16_t> pending_;  // interleaved
    std::array<int, 2> last_{};
    clock::time_point due_{};
    clock::time_point captured_{};  // when the last packet was read
    std::uint32_t sequence_ = 0;
    int quiet_ = kTail;
    bool fed_ = false;  // a packet came since the last cut
    bool cut_ = false;  // a break since the last block sent
    bool sent_ = false;
};

// One session's waveforms, a Pacer per controller number. The haptic thread pushes (under the platform's input lock, see
// Router), the session's control thread takes the blocks that are due; this lock is the only one they share. A Pacer is
// never replaced while its session lives, so its sequence keeps rising.
class Waveforms {
public:
    using clock = Pacer::clock;

    Transport transport() const { return transport_.load(std::memory_order_acquire); }
    void set_transport(Transport transport) { transport_.store(transport, std::memory_order_release); }
    bool ready() const { return transport() == Transport::ready; }

    void push(std::size_t controller, const std::int16_t *in, std::size_t frames, clock::time_point captured) {
        if (controller >= kControllers) return;
        std::lock_guard lock(mutex_);
        pacers_[controller].push(in, frames, captured);
    }

    std::optional<Block> next(std::size_t controller, clock::time_point now) {
        if (controller >= kControllers) return std::nullopt;
        std::lock_guard lock(mutex_);
        return pacers_[controller].next(now);
    }

    void cut(std::size_t controller) {
        if (controller >= kControllers) return;
        std::lock_guard lock(mutex_);
        pacers_[controller].reset();
    }

    // The session ends: nothing more goes to it, and the platform no longer counts its client as one that plays.
    void stop() {
        set_transport(Transport::ended);
        std::lock_guard lock(mutex_);
        for (auto &pacer : pacers_) pacer.reset();
    }

private:
    std::mutex mutex_;
    std::array<Pacer, kControllers> pacers_;
    std::atomic<Transport> transport_{Transport::unknown};
};

// Whether a slot's client gets the channel as the waveform rather than as rumble: haptic_mode = native, its controller
// said it plays it (capability 0x8000, from the arrival of the stream it is bound to now), its session asked for it (only
// then it has Waveforms) and that session's control stream can carry it. One rule for both sides: where it is false, the
// channel goes as rumble.
inline bool plays(bool native, bool controller, const Waveforms *waveforms) {
    return native && controller && waveforms && waveforms->ready();
}

// Where the channel's waveform goes: a session's Waveforms and the controller number of it, fed by host pad `pad` and
// played by the client of slot `slot` (that pad's own, or a guest's it was passed to).
struct Route {
    std::shared_ptr<Waveforms> to;
    std::size_t controller = 0;
    int slot = -1;
    int pad = -1;

    bool same(const Route &other) const { return to == other.to && controller == other.controller && slot == other.slot; }
};

// The haptic thread's choice of route, kept with the platform's input and used under its lock. A new route cuts the old
// one and the new one: what waits for the old listener doesn't reach the new one, and what was left on the new one from
// an earlier time doesn't either. An event that changes where the waveform goes or how it sounds (a pass, a pad that goes,
// a rebind, the mode or the strength) calls cut() at once, rather than wait for the next packet to notice.
class Router {
public:
    // The route for the next packet; returns whether it differs from the one before.
    bool route(Route next) {
        if (next.same(current_)) {
            current_.pad = next.pad;
            return false;
        }
        cut();
        if (next.to) next.to->cut(next.controller);
        current_ = std::move(next);
        return true;
    }

    // Cuts the route if it goes through pad or slot nr; nr < 0, whatever it is.
    void cut(int nr = -1) {
        if (!current_.to || (nr >= 0 && nr != current_.slot && nr != current_.pad)) return;
        current_.to->cut(current_.controller);
        current_ = {};
    }

    void push(const std::int16_t *in, std::size_t frames, Pacer::clock::time_point captured) {
        if (current_.to) current_.to->push(current_.controller, in, frames, captured);
    }

    const Route &current() const { return current_; }

private:
    Route current_;
};

}  // namespace prospero::haptic_pcm
