// SPDX-License-Identifier: GPL-3.0-only
// The record of firmware 4.x (platform/ps5/legacy4_record.h) against the offsets of PBS-Payload's 4.03 profile, and its use in
// capture.c: size, blocks, resolution numbers, the video out mode, and no change for other firmwares. Test by the contributor
// of PR 85; the rule for which firmware it is and the host's other sides of 4.x (switches, probe) are in capture_firmware_test.c.
#include "fake_avcap.h"
#include "platform/ps5/legacy4_record.h"
#include <assert.h>

static uint32_t get32(const uint8_t *p, size_t at) { uint32_t v; memcpy(&v, p + at, 4); return v; }
static uint64_t get64(const uint8_t *p, size_t at) { uint64_t v; memcpy(&v, p + at, 8); return v; }

int main(void)
{
    assert(ps_legacy4_firmware(0x04030000u) && ps_legacy4_firmware(0x04000042u) && ps_legacy4_firmware(0x04510001u));
    assert(!ps_legacy4_firmware(0x03200004u) && !ps_legacy4_firmware(0x05000040u) && !ps_legacy4_firmware(0x13000040u));
    // The same rule as the app's, with the major version read apart from the lists above: 4.x and nothing else.
    static const uint32_t rests[] = {0x000000u, 0x000001u, 0x030000u, 0x510001u, 0xffffffu};
    for (uint32_t major = 0; major < 0x20; major++)
        for (size_t r = 0; r < sizeof rests / sizeof rests[0]; r++) {
            const uint32_t firmware = major << 24 | rests[r];
            assert(ps_legacy4_firmware(firmware) == (major == 4) && ps_exp_legacy4(firmware) == (major == 4));
        }
    assert(ps_legacy4_resolution(1) == 1 && ps_legacy4_resolution(4) == 4 && ps_legacy4_resolution(5) == 4 &&
           ps_legacy4_resolution(6) == 5);

    uint8_t p[PS_CAPTURE_RECORD_CAPACITY];
    memset(p, 0xaa, sizeof p);
    const ps_legacy4_config c = {.resolution = 4, .timing = 1, .resource = 180, .video_out_mode = 0x10,
                                 .average = 6000000, .peak = 6720000, .qp_min = 0};
    assert(ps_legacy4_build(p, &c) == 0x230);
    assert(get64(p, 0) == 0x230 && get64(p, 8) == 0x28);
    assert(get32(p, 0x14) == 2 && get32(p, 0x18) == 4 && get32(p, 0x1c) == 1 && get32(p, 0x28) == 180);
    assert(get64(p, 0x90) == 0x68 && get64(p, 0x98) == 0x20);
    assert(get32(p, 0xa0) == 6000000 && get32(p, 0xa4) == 6720000 && get32(p, 0xac) == 35 && get32(p, 0xb0) == 51);
    assert(get32(p, 0xa8) == 6720000ull * 1001 / 60000);
    assert(get64(p, 0x148) == 0xe8 && get64(p, 0x150) == 0x40);
    assert(get32(p, 0x168) == 1920 && get32(p, 0x16c) == 1080);
    assert(get64(p, 0x190) == 0x88 && p[0x198] == 0xff && p[0x217] == 0xff);
    assert(get32(p, 0x218) == 0x10);
    assert(get32(p, 0x21c) == 2 && get64(p, 0x220) == 0x10 && get32(p, 0x228) == 1 && p[0x22c] == 1);
    // The kind word the service validates (PBS: 0x100) stays 0, and the mode group around it too.
    for (size_t i = 0xf8; i < 0x148; i++) assert(p[i] == 0);
    // The words the firmware probe found guarded on 4.03 are all written or zero in this layout.
    assert(get32(p, 0x100) == 0 && get32(p, 0x21c) == 2 && get32(p, 0x228) == 1);
    // 2160p.
    const ps_legacy4_config u = {.resolution = 6, .timing = 0, .resource = 182, .video_out_mode = 0x100, .average = 2, .peak = 3,
                                 .qp_min = 21};
    ps_legacy4_build(p, &u);
    assert(get32(p, 0x18) == 5 && get32(p, 0x168) == 3840 && get32(p, 0x16c) == 2160 && get32(p, 0xac) == 21);
    // 30 fps: bits per frame follow the frame rate.
    const ps_legacy4_config h = {.resolution = 3, .timing = 0, .resource = 180, .video_out_mode = 0x10, .average = 3000000, .peak = 3360000};
    ps_legacy4_build(p, &h);
    assert(get32(p, 0xa8) == 3360000ull * 1001 / 30000 && get32(p, 0x168) == 1280 && get32(p, 0x16c) == 720);

    // Through capture.c.
    static const uint32_t legacy[] = {0x04030000u, 0x04500005u};
    for (size_t i = 0; i < sizeof legacy / sizeof legacy[0]; i++) {
        fake_firmware = legacy[i];
        ps_capture_set_video_mode(4, 1);
        ps_capture_set_codec(0);
        ps_capture_video_config v = {.resolution = 4, .timing = 1, .codec = 0, .average = 6000000, .peak = 6720000, .resource = 180};
        uint8_t q[PS_CAPTURE_RECORD_CAPACITY];
        memset(q, 0x55, sizeof q);
        ps_capture_build_config(q, &v, 0x10, PS_EXP_STANDARD);
        assert(get64(q, 0) == 0x230 && get32(q, 0x218) == 0x10 && get32(q, 0x18) == 4 && get32(q, 0x28) == 180);
        assert(get32(q, 0xa0) == 6000000 && get32(q, 0x21c) == 2);
        for (size_t k = 0x230; k < sizeof q; k++) assert(q[k] == 0x55);  // nothing written beyond the record
        assert(ps_capture_legacy_record() && ps_capture_record_size() == 0x230 && ps_capture_mode_offset() == 0x218);
    }
    // Other firmware gets its record as before: 13.00's size and mode offset, 10.20's shift.
    fake_firmware = 0x13000040u;
    assert(!ps_capture_legacy_record() && ps_capture_record_size() == 0x2e0 && ps_capture_mode_offset() == 0x2a0);
    fake_firmware = 0x10200006u;
    assert(!ps_capture_legacy_record() && ps_capture_record_size() == 0x2c8 && ps_capture_mode_offset() == 0x288);
    fake_firmware = 0x09600004u;
    assert(!ps_capture_legacy_record() && ps_capture_record_size() == 0x2c0 && ps_capture_mode_offset() == 0x280);
    printf("PASS: the record of 4.x (0x230 bytes, PBS-Payload's offsets), through capture.c, and the firmware rule\n");
    return 0;
}
