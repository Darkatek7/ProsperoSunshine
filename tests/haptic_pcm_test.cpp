// SPDX-License-Identifier: GPL-3.0-only
// The haptic channel as 0x5601 blocks: 16 bit with haptic_strength, 3 kHz to 48 kHz, one 5 ms block per 5 ms, silence left out.
#include "input/haptic_pcm.hpp"
#include <cassert>
#include <cstdio>
#include <vector>

using namespace prospero::haptic_pcm;
using namespace std::chrono_literals;
using clock_t_ = Pacer::clock;

static std::vector<std::int16_t> packet(std::int16_t left, std::int16_t right) {
    std::vector<std::int16_t> out;
    for (std::size_t i = 0; i < kInputFrames; ++i) {
        out.push_back(left);
        out.push_back(right);
    }
    return out;
}

int main() {
    // Float to 16 bit: full scale, the strength, clipping and NaN.
    {
        const float in[8] = {1.0f, -1.0f, 0.5f, 0.0f, 2.0f, NAN, -0.25f, INFINITY};
        std::int16_t out[8];
        to_pcm16(in, 4, 100, out);
        assert(out[0] == 32767 && out[1] == -32767 && out[2] == 16384 && out[3] == 0);
        assert(out[4] == 32767 && out[5] == 0 && out[6] == -8192 && out[7] == 0);
        to_pcm16(in, 1, 50, out);
        assert(out[0] == 16384 && out[1] == -16384);
        to_pcm16(in, 1, 0, out);
        assert(out[0] == 0 && out[1] == 0);
        to_pcm16(in, 1, 500, out);  // past 200 counts as 200, and clips
        assert(out[0] == 32767);
    }

    // The message as Nonary's moonlight-common-c checks it (MlHapticsValidate).
    {
        Block block;
        block.sequence = 0x01020304;
        block.samples[0] = -2;
        block.samples[1] = 0x1234;
        const auto bytes = encode(3, block);
        static_assert(kPayloadSize == 972);
        assert(bytes[0] == 1 && bytes[1] == 1);
        assert(bytes[2] == 3 && bytes[3] == 0);
        assert(bytes[4] == 0x04 && bytes[5] == 0x03 && bytes[6] == 0x02 && bytes[7] == 0x01);
        assert(bytes[8] == 240 && bytes[9] == 0 && bytes[10] == 0 && bytes[11] == 0);
        assert(bytes[12] == 0xfe && bytes[13] == 0xff && bytes[14] == 0x34 && bytes[15] == 0x12);
    }

    // A packet is 1024 frames at 48 kHz: four blocks, one per 5 ms, and the rest waits for the next packet.
    {
        Pacer pacer;
        const auto t0 = clock_t_::now();
        const auto in = packet(16000, -16000);
        pacer.push(in.data(), kInputFrames, t0);
        auto first = pacer.next(t0);
        assert(first && first->sequence == 0);
        // The first 16 samples rise from silence to the value, then it holds.
        assert(first->samples[0] == 1000 && first->samples[1] == -1000);
        assert(first->samples[2 * 15] == 16000 && first->samples[2 * 15 + 1] == -16000);
        assert(first->samples[2 * 100] == 16000);
        assert(!pacer.next(t0) && !pacer.next(t0 + 4ms));  // not before its time
        for (std::uint32_t n = 1; n < 4; ++n) {
            auto block = pacer.next(t0 + n * 5ms);
            assert(block && block->sequence == n);
        }
        assert(!pacer.next(t0 + 100ms));  // 64 frames left, less than a block
        pacer.push(in.data(), kInputFrames, t0 + 21ms);
        auto fifth = pacer.next(t0 + 21ms);
        assert(fifth && fifth->sequence == 4);
    }

    // After a stall no more than two blocks go out at once.
    {
        Pacer pacer;
        const auto t0 = clock_t_::now();
        const auto in = packet(1000, 1000);
        for (int i = 0; i < 3; ++i) pacer.push(in.data(), kInputFrames, t0);
        assert(pacer.next(t0));
        int burst = 0;
        while (pacer.next(t0 + 50ms)) ++burst;
        assert(burst == 2);
    }

    // Silence: a few blocks after a sound so the actuator settles, then nothing, and the sequence has no gap afterwards.
    {
        Pacer pacer;
        auto t = clock_t_::now();
        const auto quiet = packet(0, 0), loud = packet(8000, 8000);
        pacer.push(quiet.data(), kInputFrames, t);
        for (int i = 0; i < 4; ++i, t += 5ms) assert(!pacer.next(t));  // silence from the start isn't sent
        pacer.push(loud.data(), kInputFrames, t);
        std::uint32_t expected = 0;
        for (int i = 0; i < 4; ++i, t += 5ms) {
            auto block = pacer.next(t);
            assert(block && block->sequence == expected++);
        }
        int sent = 0;
        for (int round = 0; round < 3; ++round) {
            pacer.push(quiet.data(), kInputFrames, t);
            for (int i = 0; i < 5; ++i, t += 5ms)
                if (auto block = pacer.next(t)) {
                    assert(block->sequence == expected++);
                    ++sent;
                }
        }
        assert(sent >= 4 && sent <= 6);  // the tail of 20 ms (the fade into the first quiet block counts as sound)
        pacer.push(loud.data(), kInputFrames, t);
        auto again = pacer.next(t);
        assert(again && again->sequence == expected);
    }

    // A lag past three packets is cut, not kept.
    {
        Pacer pacer;
        const auto t0 = clock_t_::now();
        const auto in = packet(500, 500);
        for (int i = 0; i < 10; ++i) pacer.push(in.data(), kInputFrames, t0);
        int blocks = 0;
        for (int i = 0; i < 40; ++i)
            if (pacer.next(t0 + i * 5ms)) ++blocks;
        assert(blocks == 12);  // 3072 frames are 12.8 blocks
    }

    // reset: what was waiting for the last client is gone.
    {
        Pacer pacer;
        const auto t0 = clock_t_::now();
        const auto in = packet(500, 500);
        pacer.push(in.data(), kInputFrames, t0);
        pacer.reset();
        assert(!pacer.next(t0 + 10ms));
    }

    puts("PASS: haptic PCM (16 bit, 3 to 48 kHz, 0x5601 layout, one block per 5 ms, silence left out, lag cut)");
    return 0;
}
