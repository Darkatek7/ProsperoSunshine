// SPDX-License-Identifier: GPL-3.0-only
// The haptic channel as 0x5601 blocks: 16 bit with haptic_strength, 3 kHz to 48 kHz, one 5 ms block per 5 ms, silence left out.
#include "input/haptic_pcm.hpp"
#include <cassert>
#include <cstdio>
#include <memory>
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
        assert(!pacer.next(t0 + 20ms));  // 64 frames left, less than a block
        pacer.push(in.data(), kInputFrames, t0 + 21ms);
        auto fifth = pacer.next(t0 + 21ms);
        assert(fifth && fifth->sequence == 4);
        assert(fifth->samples[0] == 16000);  // the rest of the packet before, no break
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

    // reset: what was waiting for the last client is gone, and the sequence goes on past a skipped number.
    {
        Pacer pacer;
        const auto t0 = clock_t_::now();
        const auto in = packet(500, 500);
        pacer.push(in.data(), kInputFrames, t0);
        auto first = pacer.next(t0);
        assert(first && first->sequence == 0);
        pacer.reset();
        assert(!pacer.next(t0 + 10ms) && pacer.pending_frames() == 0);
        pacer.push(in.data(), kInputFrames, t0 + 10ms);
        auto after = pacer.next(t0 + 10ms);
        assert(after && after->sequence == 2);
        assert(after->samples[0] == 31);  // rises from silence again, not from the last sample before the cut
        auto then = pacer.next(t0 + 15ms);
        assert(then && then->sequence == 3);
    }

    // A gap in the channel: the rest of a loud packet and the line from its last sample don't come back with a packet
    // after it (here, silence 30 s later, which then isn't sent at all).
    {
        Pacer pacer;
        auto t = clock_t_::now();
        const auto loud = packet(20000, 20000), quiet = packet(0, 0);
        pacer.push(loud.data(), kInputFrames, t);
        for (int i = 0; i < 4; ++i, t += 5ms) assert(pacer.next(t));
        assert(pacer.pending_frames() == 64);
        t += 30s;
        pacer.push(quiet.data(), kInputFrames, t);
        assert(pacer.pending_frames() == kInputFrames * kUpsample);  // only the new packet waits
        for (int i = 0; i < 8; ++i, t += 5ms) assert(!pacer.next(t));
        // A loud packet after a shorter break: the same, it starts from silence.
        pacer.push(loud.data(), kInputFrames, t);
        for (int i = 0; i < 4; ++i, t += 5ms) assert(pacer.next(t));
        t += kGap + 1ms;
        pacer.push(packet(-4000, -4000).data(), kInputFrames, t);
        auto block = pacer.next(t);
        assert(block && block->samples[0] == -250 && block->samples[2 * 15] == -4000);
        // Within the gap the packets join: no break.
        Pacer joined;
        auto u = clock_t_::now();
        joined.push(loud.data(), kInputFrames, u);
        for (int i = 0; i < 4; ++i, u += 5ms) assert(joined.next(u));
        u += 3ms;  // 23 ms after the first, a packet's usual distance
        joined.push(quiet.data(), kInputFrames, u);
        auto rest = joined.next(u);
        assert(rest && rest->samples[0] == 20000 && rest->sequence == 4);
    }

    // The age limit: after a stall of the sender nothing it held back goes out as if it were new.
    {
        Pacer pacer;
        const auto t0 = clock_t_::now();
        const auto in = packet(3000, 3000);
        for (int i = 0; i < 3; ++i) pacer.push(in.data(), kInputFrames, t0);  // 64 ms waiting
        auto first = pacer.next(t0);
        assert(first && first->sequence == 0);
        // 60 ms later the oldest waiting sample is 119 ms old: 19 ms of it go, the rest is still due.
        auto late = pacer.next(t0 + 60ms);
        assert(late && late->sequence == 2);  // one number skipped for the break
        assert(pacer.pending_frames() == 3 * kInputFrames * kUpsample - 240 - 19 * 48 - 240);
        // A stall of half a second: all of it is too old.
        assert(!pacer.next(t0 + 500ms) && pacer.pending_frames() == 0);
        pacer.push(in.data(), kInputFrames, t0 + 500ms);
        auto fresh = pacer.next(t0 + 500ms);
        assert(fresh && fresh->sequence == 4 && fresh->samples[0] == 187);
        // A healthy stream stays below the limit: one packet each 21 ms, a look each 5 ms.
        Pacer steady;
        auto t = clock_t_::now();
        int sent = 0;
        for (int ms = 0; ms < 2000; ++ms, t += 1ms) {
            if (ms % 21 == 0) steady.push(in.data(), kInputFrames, t);
            if (ms % 5 == 0)
                while (auto block = steady.next(t)) {
                    assert(block->sequence == static_cast<std::uint32_t>(sent));
                    ++sent;
                }
        }
        // 21 ms is a little faster than the channel (21.3 ms): the Pacer trims the lag at 64 ms, which stays below the age limit,
        // so no number is skipped and a block goes out at nearly every look.
        assert(sent >= 395 && sent <= 400);
    }

    // The transport: control v2 and channel 8, or rumble.
    {
        assert(transport_for(true, 48) == Transport::ready);
        assert(transport_for(true, 9) == Transport::ready);
        assert(transport_for(true, 8) == Transport::few_channels);
        assert(transport_for(true, 1) == Transport::few_channels);
        assert(transport_for(false, 48) == Transport::no_control_v2);
        Waveforms waveforms;
        assert(waveforms.transport() == Transport::unknown);
        assert(!plays(true, true, &waveforms));  // the control stream isn't there yet: rumble
        waveforms.set_transport(Transport::ready);
        assert(plays(true, true, &waveforms));
        assert(!plays(false, true, &waveforms));  // haptic_mode isn't native
        assert(!plays(true, false, &waveforms));  // the controller didn't say it plays it
        assert(!plays(true, true, nullptr));  // the session didn't ask for it
        waveforms.set_transport(Transport::few_channels);
        assert(!plays(true, true, &waveforms));
        waveforms.set_transport(Transport::no_control_v2);
        assert(!plays(true, true, &waveforms));
        waveforms.set_transport(Transport::ready);
        const auto t0 = clock_t_::now();
        const auto in = packet(800, 800);
        waveforms.push(2, in.data(), kInputFrames, t0);
        waveforms.push(kControllers, in.data(), kInputFrames, t0);  // no such controller: ignored
        assert(!waveforms.next(0, t0) && waveforms.next(2, t0) && !waveforms.next(kControllers, t0));
        waveforms.stop();
        assert(waveforms.transport() == Transport::ended && !plays(true, true, &waveforms));
        assert(!waveforms.next(2, t0 + 5ms));
    }

    // The route: a change cuts the old listener and the new one, cut() at once on an event, and the sequence keeps rising
    // on a controller number that comes back.
    {
        auto a = std::make_shared<Waveforms>(), b = std::make_shared<Waveforms>();
        a->set_transport(Transport::ready);
        b->set_transport(Transport::ready);
        Router router;
        auto t = clock_t_::now();
        const auto in = packet(6000, 6000);
        assert(router.route({a, 0, 1, 1}));
        assert(!router.route({a, 0, 1, 1}));
        router.push(in.data(), kInputFrames, t);
        auto first = a->next(0, t);
        assert(first && first->sequence == 0);
        // b's controller 0 had something left from an earlier time: it doesn't reach the new listener.
        b->push(0, in.data(), kInputFrames, t);
        assert(router.route({b, 0, 2, 1}));  // passed to slot 2's client
        assert(!a->next(0, t + 5ms));  // the old one gets nothing more
        assert(!b->next(0, t + 5ms));  // nor does the new one get what was left
        router.push(in.data(), kInputFrames, t + 5ms);
        assert(b->next(0, t + 5ms));
        // An event on another pad leaves the route; one on its slot or its pad cuts it.
        router.cut(3);
        assert(router.current().to == b);
        router.cut(1);
        assert(!router.current().to && !b->next(0, t + 10ms));
        router.cut(2);  // nothing left to cut
        // Back to a: controller 0 there goes on above its last number, past one skipped.
        t += 10ms;
        assert(router.route({a, 0, 1, 1}));
        router.push(in.data(), kInputFrames, t);
        auto back = a->next(0, t);
        assert(back && back->sequence == 2);
        // The same listener through another host pad isn't a new route.
        assert(!router.route({a, 0, 1, 4}) && router.current().pad == 4);
        router.cut(-1);
        assert(!router.current().to);
        assert(!router.route({}));
    }

    puts("PASS: haptic PCM (16 bit, 3 to 48 kHz, 0x5601 layout, one block per 5 ms, silence left out, lag cut, cuts, gaps, age, "
         "transport, routes)");
    return 0;
}
