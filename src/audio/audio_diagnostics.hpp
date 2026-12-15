// SPDX-License-Identifier: GPL-3.0-only
#pragma once

#include "audio/channel_map.hpp"
#include <array>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <mutex>

namespace prospero {

struct AudioCaptureStatus {
    int source_channels = 0;
    int requested_channels = 0;
    std::array<double, kAvcapSurroundChannels> rms{};
};

// Read and reset under the audio hub lock. Only channel sums and recent levels are kept.
class AudioCaptureLevels {
public:
    using Clock = std::chrono::steady_clock;
    using Squares = std::array<double, kAvcapSurroundChannels>;

    void reset() { *this = {}; }

    Squares read(const float *samples, std::size_t frames, int channels, Clock::time_point now) {
        Squares packet{};
        if (!frames) return packet;
        if (stale(now)) reset();
        if (!frames_) since_ = now;
        for (std::size_t i = 0; i < frames; ++i) {
            for (int c = 0; c < channels; ++c) {
                const double sample = samples[i * channels + c];
                if (std::isfinite(sample)) packet[c] += sample * sample;
            }
        }
        for (int c = 0; c < channels; ++c) squares_[c] += packet[c];
        frames_ += frames;
        last_ = now;
        if (now - since_ >= std::chrono::milliseconds(250)) {
            recent_ = rms(squares_, frames_, channels);
            complete_ = true;
            squares_ = {};
            frames_ = 0;
        }
        return packet;
    }

    AudioCaptureStatus status(int source, int requested, Clock::time_point now) const {
        AudioCaptureStatus result{source, requested};
        if (!stale(now)) result.rms = complete_ ? recent_ : rms(squares_, frames_, source);
        return result;
    }

    static Squares rms(const Squares &squares, std::size_t frames, int channels) {
        Squares result{};
        if (frames)
            for (int c = 0; c < channels; ++c) result[c] = std::sqrt(squares[c] / static_cast<double>(frames));
        return result;
    }

private:
    bool stale(Clock::time_point now) const { return now - last_ >= std::chrono::seconds(1); }

    Squares squares_{}, recent_{};
    std::size_t frames_ = 0;
    Clock::time_point since_{}, last_{};
    bool complete_ = false;
};

AudioCaptureStatus audio_capture_status();

enum class HapticMode { off, rumble, native };
enum class HapticState { off, idle, waiting, blocked, unavailable, rumble, waveform };

struct HapticStatus {
    HapticMode mode = HapticMode::off;
    HapticState state = HapticState::off;
    std::uint64_t packets = 0, active_packets = 0, blocks_sent = 0, send_failures = 0;
};

class HapticDiagnostics {
public:
    using Clock = std::chrono::steady_clock;

    void mode(HapticMode mode) {
        std::lock_guard lock(mutex_);
        if (mode != mode_ && (state_ == HapticState::rumble || state_ == HapticState::waveform)) state_ = HapticState::waiting;
        mode_ = mode;
    }

    void state(HapticState state) {
        std::lock_guard lock(mutex_);
        state_ = state;
    }

    // Peak over the real captured frames, before strength scaling, using the existing log's activity threshold.
    bool captured(bool waveform, float peak, Clock::time_point now) {
        std::lock_guard lock(mutex_);
        const bool active = peak >= 0.001f;
        ++packets_;
        if (active) ++active_packets_;
        state_ = waveform && mode_ == HapticMode::native ? HapticState::waveform : HapticState::rumble;
        last_packet_ = now;
        return active;
    }

    // Successful blocks were queued by ENet on this host. Neither counter describes client playback.
    void block_result(bool accepted) {
        auto &counter = accepted ? blocks_sent_ : send_failures_;
        counter.fetch_add(1, std::memory_order_relaxed);
    }

    HapticStatus status(Clock::time_point now) const {
        std::lock_guard lock(mutex_);
        auto state = state_;
        if (mode_ == HapticMode::off) state = HapticState::off;
        if ((state == HapticState::rumble || state == HapticState::waveform) && now - last_packet_ >= std::chrono::seconds(1))
            state = HapticState::waiting;
        return {mode_,
                state,
                packets_,
                active_packets_,
                blocks_sent_.load(std::memory_order_relaxed),
                send_failures_.load(std::memory_order_relaxed)};
    }

private:
    mutable std::mutex mutex_;
    HapticMode mode_ = HapticMode::off;
    HapticState state_ = HapticState::idle;
    Clock::time_point last_packet_{};
    std::uint64_t packets_ = 0, active_packets_ = 0;
    std::atomic<std::uint64_t> blocks_sent_{0}, send_failures_{0};
};

inline HapticDiagnostics haptic_diagnostics;

}  // namespace prospero
