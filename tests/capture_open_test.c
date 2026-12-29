// SPDX-License-Identifier: GPL-3.0-only
// The Experimental switches through capture.c's real open path, against fake_avcap.h: which records go out in which order,
// what the host offers afterwards, and what host_diag.log gets.
#define PS_FIRST_FRAME_MS 20
#include <stdint.h>
// The clock capture.c reads for a reopen's grace: it stands still unless a test moves it.
static uint64_t fake_now_ms = 1000000;
#define PS_CAPTURE_NOW_MS() fake_now_ms
#include "fake_avcap.h"
#include <assert.h>

#define START_FAILED ((int)0x80c78000)
#define INVALID ((int)0x81950001)

static const char *const marker = "/tmp/prospero_experimental_attempt";

static void set_switches(int hevc, int hdr, int large, int bitrate)
{
    int switches[PS_EXP_SWITCH_COUNT] = {0};
    switches[PS_EXP_HEVC] = hevc;
    switches[PS_EXP_HDR] = hdr;
    switches[PS_EXP_LARGE] = large;
    switches[PS_EXP_BITRATE] = bitrate;
    ps_capture_set_experimental(switches, marker);
}

static void setup(uint32_t firmware, int hevc, int hdr, int large, uint32_t codec, uint32_t ten_bit, uint32_t resolution)
{
    fake_firmware = firmware;
    fake_decide = NULL;
    fake_opens = 0;
    fake_output = 0x13c;
    ps_capture_set_reopening(0);
    ps_capture_slot_set_follow_size(0, 0);
    fake_log[0] = 0;
    unlink(marker);
    set_switches(hevc, hdr, large, 0);
    ps_capture_set_codec(codec);
    ps_capture_set_ten_bit(ten_bit);
    ps_capture_set_video_mode(resolution, 1);
    ps_capture_set_opening_bitrate(20000000, 22000000);
    fake_log[0] = 0;
}

static int full_fields(const uint8_t *record) { return record[0x5c] == 9; }

static int open_and_close(void)
{
    ps_capture *session = NULL;
    const int rc = ps_capture_open_or_fall_back(&session);
    assert(!rc == (session != NULL));
    ps_capture_close(session);
    return rc;
}

static int logged(const char *text) { return strstr(fake_log, text) != NULL; }
static int times_logged(const char *text)
{
    int count = 0;
    for (const char *at = strstr(fake_log, text); at; at = strstr(at + 1, text)) count++;
    return count;
}

static int start_needs_full(const char *step, const uint8_t *record)
{
    return !strcmp(step, "Start") && !full_fields(record) ? START_FAILED : 0;
}
static int open_always_fails(const char *step, const uint8_t *record)
{
    (void)record;
    return !strcmp(step, "OpenVideo") ? INVALID : 0;
}
static int no_frame_unless_full(const char *step, const uint8_t *record)
{
    return !strcmp(step, "read") && !full_fields(record) ? AGAIN : 0;
}
static int read_fails(const char *step, const uint8_t *record)
{
    (void)record;
    return !strcmp(step, "read") ? START_FAILED : 0;
}
static int qp_too_fine(const char *step, const uint8_t *record)
{
    (void)record;
    return !strcmp(step, "read") ? (int)0x8195000d : 0;
}
// Opens a session, reads `frames` frames, then once with `fail` deciding the read, and closes it.
static void open_read_close(int frames, int (*fail)(const char *, const uint8_t *))
{
    ps_capture *session = NULL;
    assert(ps_capture_open_or_fall_back(&session) == 0);
    static uint8_t buffer[64], descriptor[0x88];
    for (int i = 0; i < frames; i++) assert(ps_capture_read2(session, buffer, sizeof buffer, descriptor) == 16);
    fake_decide = fail;
    (void)ps_capture_read2(session, buffer, sizeof buffer, descriptor);
    fake_decide = NULL;
    ps_capture_close(session);
}
static int large_fails(const char *step, const uint8_t *record)
{
    uint32_t resolution;
    memcpy(&resolution, record + 0x18, sizeof resolution);
    return !strcmp(step, "OpenVideo") && resolution >= 5 ? INVALID : 0;
}
// The output in front can't hold a larger mode (issue 39): OpenVideo answers RESOURCE_NOT_ACTIVE.
static int large_refused(const char *step, const uint8_t *record)
{
    uint32_t resolution;
    memcpy(&resolution, record + 0x18, sizeof resolution);
    return !strcmp(step, "OpenVideo") && resolution >= 5 ? RESOURCE_NOT_ACTIVE : 0;
}
// A rate above 50 Mbit/s fails to start, whatever else the record holds.
static int high_rate_fails(const char *step, const uint8_t *record)
{
    uint32_t average;
    memcpy(&average, record + 0xc8, sizeof average);
    return !strcmp(step, "Start") && average > PS_EXP_SAFE_AVERAGE ? START_FAILED : 0;
}
static int full_and_high_rate_fail(const char *step, const uint8_t *record)
{
    return full_fields(record) ? INVALID : high_rate_fails(step, record);
}
static void setup_high(uint32_t firmware, int hevc, uint32_t codec, uint32_t average)
{
    setup(firmware, hevc, 0, 0, codec, 0, 4);
    set_switches(hevc, 0, 0, 1);
    ps_capture_set_opening_bitrate(average, average / 100 * 112);
    fake_log[0] = 0;
}
// The switch for modes below 1080p alone.
static void setup_small(uint32_t firmware, int small, uint32_t codec, uint32_t resolution)
{
    setup(firmware, 0, 0, 0, codec, 0, resolution);
    int switches[PS_EXP_SWITCH_COUNT] = {0};
    switches[PS_EXP_SMALL] = small;
    ps_capture_set_experimental(switches, marker);
    fake_log[0] = 0;
}
static int small_fails(const char *step, const uint8_t *record)
{
    uint32_t resolution;
    memcpy(&resolution, record + 0x18, sizeof resolution);
    return !strcmp(step, "OpenVideo") && resolution < 4 ? INVALID : 0;
}
// While the output has no mode OpenVideo refuses every mode, as the service does while a title starts or closes.
static int refused_without_output(const char *step, const uint8_t *record)
{
    (void)record;
    return !strcmp(step, "OpenVideo") && !fake_output ? RESOURCE_NOT_ACTIVE : 0;
}
static uint32_t record_u32(size_t at)
{
    uint32_t value;
    memcpy(&value, fake_record + at, sizeof value);
    return value;
}
// A title coming up behind the console's welcome screen (13.00): the first read gives the welcome screen's mode, then the
// output has none for gone_reads reads, then the title's.
static int gone_reads;
static void mode_gone_for_a_while(int reads) { fake_output = !reads ? 0x13c : reads <= gone_reads ? 0 : 0x144; }
// OpenVideo takes only the mode the output has now, which may have changed since it was last read.
static int needs_current_mode(const char *step, const uint8_t *record)
{
    if (fake_mode_changes) fake_mode_changes(fake_mode_reads);
    uint32_t mode;
    memcpy(&mode, record + 0x2a0 + ps_capture_record_shift(), sizeof mode);
    return !strcmp(step, "OpenVideo") && (!fake_output || mode != (uint32_t)fake_output) ? RESOURCE_NOT_ACTIVE : 0;
}

// The same, and RUNNING is granted only 7.5 s into the open.
static int needs_current_mode_after_a_late_grant(const char *step, const uint8_t *record)
{
    if (!strcmp(step, "grant")) fake_now_ms += 7500;
    return needs_current_mode(step, record);
}

// A title coming up has the resource for a moment (13.00, a stream whose /launch started a game): Start answers
// RESOURCE_NOT_ACTIVE to its first start_refusals calls, then starts.
static int start_calls, start_refusals;
static int start_refused_for_a_while(const char *step, const uint8_t *record)
{
    (void)record;
    return !strcmp(step, "Start") && ++start_calls <= start_refusals ? RESOURCE_NOT_ACTIVE : 0;
}
// The same, and RUNNING is granted only 7.5 s into the open.
static int start_refused_after_a_late_grant(const char *step, const uint8_t *record)
{
    if (!strcmp(step, "grant")) fake_now_ms += 7500;
    return start_refused_for_a_while(step, record);
}

static int refuse_resource(const char *step, const uint8_t *record)
{
    (void)record;
    return !strcmp(step, "grant") ? 3 : 0;
}
static int revoke_resource(const char *step, const uint8_t *record)
{
    (void)record;
    return !strcmp(step, "grant") ? FAKE_REVOKE : 0;
}
static int no_answer(const char *step, const uint8_t *record)
{
    (void)record;
    return !strcmp(step, "grant") ? FAKE_SILENT : 0;
}

static int reads;
static int count_reads(const char *step, const uint8_t *record)
{
    (void)record;
    if (!strcmp(step, "read")) reads++;
    return 0;
}
// 10.x firmware that doesn't know the slice fields: Start fails while cfg+0x44 is set.
static int start_refuses_slices(const char *step, const uint8_t *record)
{
    return !strcmp(step, "Start") && record[0x44] ? START_FAILED : 0;
}
// A settled output that refuses the mode for a moment right after a title switch (issue 62): OpenVideo answers
// RESOURCE_NOT_ACTIVE to its first refused_calls calls, then takes it.
static int refused_calls;
static int refused_for_a_while(const char *step, const uint8_t *record)
{
    (void)record;
    return !strcmp(step, "OpenVideo") && fake_opens <= refused_calls ? RESOURCE_NOT_ACTIVE : 0;
}
// A title started together with a new stream: the output has no mode for the open's wait and all its repeats, and gets the
// title's right after the last refused call.
static int mode_after_refused_calls(const char *step, const uint8_t *record)
{
    (void)record;
    if (strcmp(step, "OpenVideo") || fake_opens > refused_calls) return 0;
    if (fake_opens == refused_calls) fake_output = 0x13c;
    return RESOURCE_NOT_ACTIVE;
}
// Issue 62's stream: 12.40 with the HDR, 1440p/4K and bitrate switches, HEVC 10 bit at 4K and 62988 kbit/s.
static void setup_issue62(void)
{
    setup(0x12400009u, 0, 1, 1, 1, 1, 6);
    set_switches(0, 1, 1, 1);
    ps_capture_set_opening_bitrate(62988000u, 70546560u);
    fake_log[0] = 0;
}
// The console's capture path stuck (issue 56): OpenVideo returns -1 for every mode until the console restarts.
static int capture_stuck_now;
static int stuck_capture(const char *step, const uint8_t *record)
{
    (void)record;
    return !strcmp(step, "OpenVideo") && capture_stuck_now ? (int)0xffffffff : 0;
}
// At 120 Hz the arbitrator mostly refuses resource 182 (1440p and 4K) at RUNNING already, before the mode is read (13.00).
static int large_resource_refused(const char *step, const uint8_t *record)
{
    (void)record;
    return !strcmp(step, "grant") && atomic_load(&resource_id[0]) == 182 ? 3 : 0;
}
static int marker_seen;
static int look_for_marker(const char *step, const uint8_t *record)
{
    (void)record;
    if (!strcmp(step, "OpenVideo")) marker_seen = access(marker, F_OK) == 0;
    return 0;
}

// 14.1x: OpenVideo takes only a record of taken_size bytes (14.00 answered RESOURCE_NOT_ACTIVE to the other, issue 98).
static uint64_t taken_size;
static int takes_one_size(const char *step, const uint8_t *record)
{
    uint64_t size;
    memcpy(&size, record, sizeof size);
    return !strcmp(step, "OpenVideo") && size != taken_size ? RESOURCE_NOT_ACTIVE : 0;
}
static void setup_unsure(uint32_t firmware, uint64_t takes)
{
    setup(firmware, 0, 0, 0, 0, 0, 4);
    atomic_store(&other_record, 0);
    atomic_store(&record_proven, 0);
    taken_size = takes;
    fake_decide = takes_one_size;
}
static void test_unsure_record(void)
{
    static const struct { uint32_t firmware; size_t first, other; } rows[] = {
        {0x14100000u, 0x2e8, 0x2e0}, {0x141fffffu, 0x2e8, 0x2e0},
    };
    for (size_t i = 0; i < sizeof rows / sizeof rows[0]; i++) {
        // The first record fits: one open, and nothing else is tried.
        setup_unsure(rows[i].firmware, rows[i].first);
        assert(open_and_close() == 0 && fake_opens == 1 && !logged("trying the other one"));
        // Taken once, it stays: a later refusal doesn't bring the other one in.
        taken_size = 0;
        assert(open_and_close() == PS_CAPTURE_ERROR && !logged("trying the other one"));
        assert(ps_capture_record_size() == rows[i].first);
        // Only the other one fits: the same stream opens with it, the output's mode where that record has it.
        setup_unsure(rows[i].firmware, rows[i].other);
        assert(open_and_close() == 0 && fake_opens == 27 && logged("trying the other one"));
        assert(ps_capture_record_size() == rows[i].other && record_u32(ps_capture_mode_offset()) == 0x13c);
        // The next stream takes it at once.
        fake_opens = 0;
        assert(open_and_close() == 0 && fake_opens == 1);
        // Neither fits: the first one is back, and the next stream tries both again.
        setup_unsure(rows[i].firmware, 0);
        assert(open_and_close() == PS_CAPTURE_ERROR && logged("neither was taken"));
        assert(ps_capture_record_size() == rows[i].first);
        // The output has no mode, as while a title starts: that says nothing about the record.
        setup_unsure(rows[i].firmware, rows[i].first);
        fake_output = 0;
        fake_decide = refused_without_output;
        assert(open_and_close() == PS_CAPTURE_ERROR && !logged("trying the other one"));
        // A refused Start isn't the record's either.
        setup_unsure(rows[i].firmware, rows[i].first);
        fake_decide = start_needs_full;
        assert(open_and_close() == PS_CAPTURE_ERROR && !logged("trying the other one"));
    }
    // Any other firmware keeps its record, whatever OpenVideo says.
    setup_unsure(0x14230000u, 0x2e0);
    assert(open_and_close() == PS_CAPTURE_ERROR && !logged("trying the other one") && ps_capture_record_size() == 0x2e8);
    setup_unsure(0x14000039u, 0x2e0);
    assert(open_and_close() == PS_CAPTURE_ERROR && !logged("trying the other one") && ps_capture_record_size() == 0x2e8);
    setup_unsure(0x13000040u, 0x2e8);
    assert(open_and_close() == PS_CAPTURE_ERROR && !logged("trying the other one") && ps_capture_record_size() == 0x2e0);
    fake_decide = NULL;
    atomic_store(&record_proven, 0);
}

int main(void)
{
    test_unsure_record();
    // The second channel: not on 14.x (issue 101).
    fake_firmware = 0x13600007u;
    assert(ps_capture_second_channel_allowed());
    fake_firmware = 0x14000000u;
    assert(!ps_capture_second_channel_allowed());
    fake_firmware = 0x14420000u;
    assert(!ps_capture_second_channel_allowed());
    // 13.60: the minimal variant fails at Start, the full one runs and stays.
    setup(0x13600000u, 1, 0, 0, 1, 0, 4);
    assert(ps_capture_hevc_allowed() && !ps_capture_hdr_allowed() && !ps_capture_large_modes_allowed());
    fake_decide = start_needs_full;
    assert(open_and_close() == 0);
    assert(fake_opens == 2);
    assert(logged("experimental attempt switches=hevc firmware=0x13600000 trial=hevc codec=hevc bits=8 mode=1920x1080 fps=60 kbit=20000 variant=minimal\n"));
    assert(logged("experimental result=failed switches=hevc firmware=0x13600000 trial=hevc codec=hevc bits=8 mode=1920x1080 fps=60 kbit=20000 "
                  "variant=minimal error=-1 rc=0x80c78000 step=Start\n"));
    assert(logged("experimental result=ok switches=hevc firmware=0x13600000 trial=hevc codec=hevc bits=8 mode=1920x1080 fps=60 kbit=20000 "
                  "variant=full error=0 rc=0 step=none\n"));
    assert(!logged("disabled"));
    // The full variant on 13.60: what 13.00 keeps from 0x198 on sits 8 higher, also the encoder's memory.
    uint64_t at_shifted;
    memcpy(&at_shifted, fake_record + 0x198 + 8, sizeof at_shifted);
    assert(at_shifted == 0x50 && fake_record[0x1a8 + 8] == 0x11 && fake_record[0x1c8 + 8] == 0x22 && fake_record[0x228] == 0xff);
    uint32_t last_field;
    memcpy(&last_field, fake_record + 0x2c4 + 8, sizeof last_field);
    assert(last_field == 0x6e);
    fake_log[0] = 0;
    fake_opens = 0;
    assert(open_and_close() == 0);
    assert(fake_opens == 1 && logged("trial=none") && logged("variant=full"));
    assert(ps_capture_hevc_allowed());

    // A session that passed its trial counts as current, or every user would reopen it.
    setup(0x13600000u, 1, 0, 0, 1, 0, 4);
    ps_capture *current = NULL;
    assert(ps_capture_open_or_fall_back(&current) == 0 && ps_capture_mode_current(current));
    ps_capture_close(current);

    // The minimal variant alone: nothing but cfg+0x24.
    setup(0x13600000u, 1, 0, 0, 1, 0, 4);
    assert(open_and_close() == 0);
    assert(fake_opens == 1 && !full_fields(fake_record) && fake_record[0x24] == 1);
    uint64_t memory_header;
    memcpy(&memory_header, fake_record + 0x198 + 8, sizeof memory_header);
    assert(memory_header != 0x50);
    assert(logged("result=ok") && logged("variant=minimal"));

    // Both variants fail: HEVC is off until the host restarts, and the next stream gets H.264 without any trial.
    setup(0x13600000u, 1, 0, 0, 1, 0, 4);
    fake_decide = open_always_fails;
    assert(open_and_close() == PS_CAPTURE_ERROR);
    assert(fake_opens == 2);
    assert(logged("variant=minimal error=-1 rc=0x81950001 step=OpenVideo") && logged("variant=full error=-1 rc=0x81950001 step=OpenVideo"));
    assert(logged("experimental disabled feature=hevc\n"));
    assert(!ps_capture_hevc_allowed() && atomic_load(&video_codec[0]) == 0);
    fake_decide = NULL;
    fake_opens = 0;
    fake_log[0] = 0;
    assert(open_and_close() == 0);
    assert(fake_opens == 1 && logged("codec=h264") && logged("trial=none") && logged("variant=standard"));

    // No first frame in time, then a read that fails: the steps the records can't show.
    setup(0x13600000u, 1, 0, 0, 1, 0, 4);
    fake_decide = no_frame_unless_full;
    assert(open_and_close() == 0);
    assert(fake_opens == 2 && logged("variant=minimal error=-1 rc=0 step=first frame") && logged("variant=full error=0"));
    setup(0x13600000u, 1, 0, 0, 1, 0, 4);
    fake_decide = read_fails;
    assert(open_and_close() == PS_CAPTURE_ERROR);
    assert(logged("rc=0x80c78000 step=first frame") && !ps_capture_hevc_allowed());

    // HDR fails and HEVC stays with its own switch; with the HDR switch alone both go, because HDR was all that offered HEVC.
    setup(0x13600000u, 1, 1, 0, 1, 1, 4);
    assert(ps_capture_hdr_allowed());
    fake_decide = open_always_fails;
    assert(open_and_close() == PS_CAPTURE_ERROR);
    assert(logged("trial=hdr codec=hevc bits=10") && logged("experimental disabled feature=hdr\n") && !logged("feature=hevc"));
    assert(!ps_capture_hdr_allowed() && ps_capture_hevc_allowed() && atomic_load(&video_ten_bit[0]) == 0 && atomic_load(&video_codec[0]) == 1);
    setup(0x13600000u, 0, 1, 0, 1, 1, 4);
    assert(ps_capture_hevc_allowed());
    fake_decide = open_always_fails;
    assert(open_and_close() == PS_CAPTURE_ERROR);
    assert(!ps_capture_hdr_allowed() && !ps_capture_hevc_allowed() && atomic_load(&video_codec[0]) == 0);

    // A larger mode that fails gives 1080p in the same stream, and stays off.
    setup(0x13600000u, 0, 0, 1, 0, 0, 6);
    assert(ps_capture_large_modes_allowed());
    fake_decide = large_fails;
    assert(open_and_close() == 0);
    assert(fake_opens == 2 && ps_capture_video_resolution() == 4);
    assert(logged("trial=large codec=h264 bits=8 mode=3840x2160") && logged("experimental disabled feature=large\n"));
    assert(!ps_capture_large_modes_allowed());

    // HEVC at 4K: both variants at 4K, then at 1080p, where the first one runs. The mode was at fault, not the codec.
    setup(0x13600000u, 1, 0, 1, 1, 0, 6);
    fake_decide = large_fails;
    assert(open_and_close() == 0);
    assert(fake_opens == 3 && ps_capture_video_resolution() == 4);
    assert(logged("mode=1920x1080 fps=60 kbit=5000 variant=minimal error=0") && logged("feature=large") && !logged("feature=hevc"));
    assert(logged("fallback to 1080p at 5000 kbit/s, 20000 asked for the larger mode"));
    assert(ps_capture_hevc_allowed() && !ps_capture_large_modes_allowed());

    // The output in front refuses 1440p (issue 39): 1080p for this stream at 1080p's share of the rate, the switch stays on
    // trial, and the next stream asks for 1440p again.
    setup(0x13600000u, 0, 0, 1, 0, 0, 5);
    fake_decide = large_refused;
    assert(open_and_close() == 0);
    assert(ps_capture_video_resolution() == 4 && ps_capture_opening_average() == 11250000u);
    assert(logged("trial=large codec=h264 bits=8 mode=2560x1440") && !logged("disabled"));
    assert(ps_capture_large_modes_allowed());
    ps_capture_set_video_mode(5, 1);
    ps_capture_set_opening_bitrate(20000000u, 22400000u);
    fake_log[0] = 0;
    fake_decide = NULL;
    assert(open_and_close() == 0);
    assert(ps_capture_video_resolution() == 5 && logged("trial=large") && logged("result=ok"));

    // A smaller mode that fails gives 1080p in the same stream, and stays off. 10.40 has them unverified.
    setup_small(0x10400000u, 1, 0, 2);
    assert(ps_capture_small_modes_allowed() && !ps_capture_large_modes_allowed());
    fake_decide = small_fails;
    assert(open_and_close() == 0);
    assert(fake_opens == 3 && ps_capture_video_resolution() == 4 && record_u32(0x18) == 4);
    assert(logged("trial=small codec=h264 bits=8 mode=960x540") && logged("experimental disabled feature=small\n"));
    assert(!ps_capture_small_modes_allowed());
    // It runs: the record asks for the mode, with the resource 1080p uses.
    setup_small(0x10400000u, 1, 0, 1);
    assert(open_and_close() == 0);
    assert(fake_opens == 1 && record_u32(0x18) == 1 && record_u32(0x28) == 180);
    assert(logged("trial=small codec=h264 bits=8 mode=640x360") && logged("result=ok") && ps_capture_small_modes_allowed());
    // Once it ran, a refusal (a title starting, say) gives 1080p for that stream, and the switch stays for the next one.
    fake_opens = 0;
    fake_log[0] = 0;
    fake_decide = small_fails;
    assert(open_and_close() == 0);
    assert(fake_opens == 3 && ps_capture_video_resolution() == 4 && record_u32(0x18) == 4);
    assert(logged("trial=none") && !logged("disabled"));
    assert(ps_capture_small_modes_allowed());
    // 10.20 has them verified: no switch, no trial and no frame read; a refusal gives 1080p, as on every firmware.
    setup_small(0x10200006u, 0, 0, 3);
    assert(ps_capture_small_modes_allowed());
    reads = 0;
    fake_decide = count_reads;
    assert(open_and_close() == 0);
    assert(reads == 1 && fake_opens == 1 && record_u32(0x18) == 3 && !logged("experimental"));
    setup_small(0x10200006u, 0, 0, 3);
    fake_decide = small_fails;
    assert(open_and_close() == 0);
    assert(fake_opens == 3 && ps_capture_video_resolution() == 4 && record_u32(0x18) == 4);
    assert(!logged("experimental") && ps_capture_small_modes_allowed());
    // A reopen while the output has no mode, as while a title starts or closes: below 1080p it keeps the mode, and the
    // next reopen, once the title's mode is there, gets it.
    setup_small(0x10200006u, 0, 0, 2);
    fake_output = 0;
    fake_decide = refused_without_output;
    ps_capture_set_reopening(1);
    assert(open_and_close() != 0);
    assert(fake_opens == 6 && ps_capture_video_resolution() == 2 && logged("output not settled"));
    fake_output = 0x44;
    fake_opens = 0;
    assert(open_and_close() == 0);
    assert(fake_opens == 1 && record_u32(0x18) == 2);
    // The first open of a stream falls back as before.
    setup_small(0x10200006u, 0, 0, 2);
    fake_output = 0;
    fake_decide = refused_without_output;
    assert(open_and_close() != 0);
    assert(ps_capture_video_resolution() == 4 && !logged("output not settled") && !ps_capture_size_refused());
    // A reopen keeps the stream's size (issue 39): refused by a settled output, it fails and says the stream can't go on.
    setup_small(0x10200006u, 0, 0, 2);
    fake_decide = small_fails;
    ps_capture_set_reopening(1);
    assert(open_and_close() != 0);
    assert(ps_capture_video_resolution() == 2 && logged("output refuses resolution 2 now") && ps_capture_size_refused());
    // Above 1080p alike: while the output has no mode the next reopen may get it, ...
    setup(0x13000040u, 1, 0, 0, 1, 0, 6);
    fake_output = 0;
    fake_decide = refused_without_output;
    ps_capture_set_reopening(1);
    assert(open_and_close() != 0);
    assert(ps_capture_video_resolution() == 6 && logged("output not settled") && !ps_capture_size_refused());
    fake_output = 0x44;
    fake_log[0] = 0;
    assert(open_and_close() == 0);
    assert(ps_capture_video_resolution() == 6 && !ps_capture_size_refused());
    // ... and an output that refuses it at a mode that looks able to hold it ends the stream instead of a picture the
    // client can't decode, once the first 3 s after the loss are over (issue 62, below); one whose mode can't hold it, at
    // once (120 Hz, below).
    setup(0x13000040u, 0, 0, 0, 0, 0, 6);
    fake_decide = large_refused;
    ps_capture_set_reopening(1);
    fake_now_ms += REOPEN_GRACE_MS;
    assert(open_and_close() != 0);
    assert(ps_capture_video_resolution() == 6 && logged("output refuses resolution 6 now") && ps_capture_size_refused());
    // At 1080p there is nothing to fall back to: the reopen fails and is tried again, as before.
    setup(0x13000040u, 0, 0, 0, 0, 0, 4);
    fake_output = 0;
    fake_decide = refused_without_output;
    ps_capture_set_reopening(1);
    assert(open_and_close() != 0);
    assert(ps_capture_video_resolution() == 4 && !ps_capture_size_refused());

    // Issue 62 (12.40): three capture losses in 8.6 s, and the third reopen refused 4K at an unchanged 0x13c for its 5
    // repeats, which ended the stream. Within 3 s of the loss such a refusal keeps the mode for the next reopen, which gets
    // it at the stream's size and rate, and it counts against nothing.
    setup_issue62();
    assert(open_and_close() == 0);  // the stream's first open: it proves HDR, 4K and the rate
    assert(experiment.trial[1].confirmed && experiment.confirmed[PS_EXP_LARGE] && experiment.confirmed[PS_EXP_BITRATE]);
    fake_log[0] = 0;
    fake_opens = 0;
    refused_calls = 12;  // two reopens of 1 + 5 repeats
    fake_decide = refused_for_a_while;
    ps_capture_set_reopening(1);
    assert(open_and_close() != 0 && !ps_capture_size_refused());
    fake_now_ms += 450;  // the reopen loop's 250 ms and the open's 200
    assert(open_and_close() != 0 && !ps_capture_size_refused());
    fake_now_ms += 450;
    assert(open_and_close() == 0);
    assert(fake_opens == 13 && record_u32(0x18) == 6 && record_u32(0xc8) == 62988000u);
    assert(ps_capture_video_resolution() == 6 && ps_capture_opening_average() == 62988000u && !ps_capture_size_refused());
    assert(times_logged("capture resolution 6 refused at a settled output 0 ms after the loss: kept for the reopens within 3000 ms\n") == 1);
    assert(!logged("output refuses resolution") && !logged("kbit=50000") && !logged("disabled"));
    assert(experiment.trial[1].variant == PS_EXP_MINIMAL && !experiment.pending[PS_EXP_BITRATE] && !experiment.pending[PS_EXP_LARGE]);
    ps_capture_set_reopening(0);
    // One that persists ends the stream after the 3 s, not before; each loss starts them anew.
    setup(0x13000040u, 0, 0, 0, 0, 0, 6);
    fake_decide = large_refused;
    ps_capture_set_reopening(1);
    {
        static const uint64_t elapsed[] = {0, 1000, 2000, REOPEN_GRACE_MS - 1};
        const uint64_t lost = fake_now_ms;
        for (size_t i = 0; i < sizeof elapsed / sizeof elapsed[0]; i++) {
            fake_now_ms = lost + elapsed[i];
            assert(open_and_close() != 0 && !ps_capture_size_refused());
        }
        fake_now_ms = lost + REOPEN_GRACE_MS;
    }
    assert(times_logged("refused at a settled output") == 1 && !logged("output refuses resolution"));
    assert(open_and_close() != 0 && ps_capture_size_refused() && ps_capture_video_resolution() == 6);
    assert(times_logged("capture output refuses resolution 6 now; a running stream keeps its size\n") == 1);
    fake_log[0] = 0;
    ps_capture_set_reopening(1);
    assert(open_and_close() != 0 && !ps_capture_size_refused() && logged("refused at a settled output 0 ms after the loss"));
    // A mode that can't hold the size (13.00: a game set the output to 120 Hz, 0x140, and 4K was refused for as long as it
    // stayed in front) ends the stream at once, without the 3 s, and counts against nothing, above 50 Mbit/s as well.
    assert(ps_output_holds(0x13c, 6) && ps_output_holds(0x138, 5) && ps_output_holds(0x144, 4) && ps_output_holds(0, 6));
    assert(!ps_output_holds(0x140, 6) && !ps_output_holds(0x144, 5) && !ps_output_holds(0x44, 5) && !ps_output_holds(0x44, 6));
    assert(ps_output_at_120hz(0x140) && ps_output_at_120hz(0x44) && !ps_output_at_120hz(0x13c));
    setup_issue62();
    assert(open_and_close() == 0);
    fake_log[0] = 0;
    fake_opens = 0;
    fake_output = 0x140;
    fake_decide = large_refused;
    ps_capture_set_reopening(1);
    assert(open_and_close() != 0 && ps_capture_size_refused() && ps_capture_video_resolution() == 6);
    assert(fake_opens == 6 && ps_capture_opening_average() == 62988000u && ps_capture_slot_open_output(0) == 0x140);
    assert(times_logged("capture video out mode 0x140 can't hold resolution 6 (120 Hz)\n") == 1);
    assert(logged("capture output refuses resolution 6 now; a running stream keeps its size\n"));
    assert(!logged("refused at a settled output") && !logged("kbit=50000") && !logged("disabled"));
    assert(!experiment.pending[PS_EXP_BITRATE] && !experiment.pending[PS_EXP_LARGE]);
    ps_capture_set_reopening(0);
    // A new stream at such a mode gets 1080p at its first refusal, without a lower rate or another variant first.
    setup_issue62();
    fake_opens = 0;
    fake_output = 0x140;
    fake_decide = large_refused;
    assert(open_and_close() == 0);
    assert(fake_opens == 7 && record_u32(0x18) == 4 && ps_capture_video_resolution() == 4);
    assert(ps_capture_opening_average() == 62988000u / 4 && logged("can't hold resolution 6 (120 Hz)"));
    assert(!logged("kbit=50000") && !logged("variant=full") && !logged("disabled"));
    assert(ps_capture_hdr_allowed() && ps_capture_large_modes_allowed() && ps_capture_high_bitrate_allowed());
    // That fallback was the output's, for now (a title at 120 Hz): video_ps5.cpp may take the stream back up to 4K once the
    // output takes it, for devices that follow the output's size. The next open without a fallback clears it.
    assert(ps_capture_slot_fell_back_for_output(0) && !ps_capture_slot_fell_back_for_output(1));
    fake_decide = NULL;
    assert(open_and_close() == 0 && ps_capture_video_resolution() == 4 && !ps_capture_slot_fell_back_for_output(0));
    // So is one after the arbitrator refused 4K's resource at RUNNING, as it mostly does at 120 Hz (the owner's stream that
    // started with the demo in front), once the 1080p open read an output at 120 Hz or one that holds 4K.
    for (int i = 0; i < 3; i++) {
        static const uint32_t outputs[] = {0x140, 0x13c, 0x10};
        setup_issue62();
        fake_output = outputs[i];
        fake_decide = large_resource_refused;
        assert(open_and_close() == 0 && ps_capture_video_resolution() == 4 && logged("RUNNING outcome=refused value=3"));
        assert(ps_capture_slot_fell_back_for_output(0) == (outputs[i] != 0x10) && !experiment.pending[PS_EXP_LARGE]);
        // An open that fails says nothing of the one before.
        fake_decide = no_answer;
        assert(open_and_close() != 0 && !ps_capture_slot_fell_back_for_output(0));
    }
    // Not an output that never takes 4K (a 1080p TV, 0x10, not at 120 Hz), not a refusal from the encoder at a mode that holds
    // the size (the 4K switch on trial goes off), not a RUNNING that got no answer, and not a mode without a fallback.
    setup_issue62();
    fake_output = 0x10;
    fake_decide = large_refused;
    assert(open_and_close() == 0 && ps_capture_video_resolution() == 4 && logged("can't hold resolution 6\n"));
    assert(!ps_capture_slot_fell_back_for_output(0));
    setup(0x13600000u, 0, 0, 1, 0, 0, 6);
    fake_decide = large_fails;
    assert(open_and_close() == 0 && ps_capture_video_resolution() == 4 && !ps_capture_slot_fell_back_for_output(0));
    assert(!ps_capture_large_modes_allowed());
    setup_issue62();
    fake_decide = no_answer;
    assert(open_and_close() != 0 && !ps_capture_slot_fell_back_for_output(0));
    setup(0x13000040u, 0, 0, 0, 0, 0, 4);
    fake_decide = large_resource_refused;
    assert(open_and_close() == 0 && !ps_capture_slot_fell_back_for_output(0));
    fake_decide = NULL;
    // Devices that follow the output's size (device_follow_size.hpp, off by default) go on at 1080p instead: at such a mode
    // at once, with the rate scaled as a new stream's fallback, codec and bit depth kept, and nothing counted against a
    // switch or the rate.
    assert(ps_reopen_may_follow(1, 6) && ps_reopen_may_follow(1, 5) && !ps_reopen_may_follow(1, 4));
    assert(!ps_reopen_may_follow(1, 3) && !ps_reopen_may_follow(0, 6));
    setup_issue62();
    assert(open_and_close() == 0);
    fake_log[0] = 0;
    fake_opens = 0;
    fake_output = 0x140;
    fake_decide = large_refused;
    ps_capture_slot_set_follow_size(0, 1);
    ps_capture_set_reopening(1);
    assert(open_and_close() == 0);
    assert(fake_opens == 7 && record_u32(0x18) == 4 && ps_capture_video_resolution() == 4 && !ps_capture_size_refused());
    assert(ps_capture_opening_average() == 62988000u / 4 && record_u32(0xc8) == 62988000u / 4);
    assert(times_logged("capture output refuses resolution 6 now; the streams follow the output's size: 1080p\n") == 1);
    assert(logged("fallback to 1080p at 15747 kbit/s") && !logged("keeps its size") && !logged("kbit=50000"));
    assert(!logged("variant=full") && !logged("disabled") && !experiment.pending[PS_EXP_LARGE] && !experiment.pending[PS_EXP_BITRATE]);
    assert(experiment.confirmed[PS_EXP_LARGE] && !experiment.failed[PS_EXP_LARGE] && ps_capture_large_modes_allowed());
    assert(ps_capture_hdr_allowed() && ps_capture_high_bitrate_allowed());
    // A later reopen whose output takes 4K again goes back to it, at the stream's rate (video_ps5.cpp sets them).
    fake_log[0] = 0;
    fake_opens = 0;
    fake_output = 0x13c;
    fake_decide = NULL;
    ps_capture_set_video_mode(6, 1);
    ps_capture_set_opening_bitrate(62988000u, 70546560u);
    ps_capture_set_reopening(1);
    assert(open_and_close() == 0);
    assert(fake_opens == 1 && record_u32(0x18) == 6 && record_u32(0xc8) == 62988000u && ps_capture_video_resolution() == 6);
    assert(!logged("refuses") && experiment.confirmed[PS_EXP_LARGE]);
    // At a mode that looks able to hold the size they keep the 3 s grace, as the others: a refusal there may clear.
    fake_log[0] = 0;
    fake_opens = 0;
    fake_decide = large_refused;
    ps_capture_set_reopening(1);
    assert(open_and_close() != 0 && ps_capture_video_resolution() == 6 && !ps_capture_size_refused());
    assert(logged("kept for the reopens within 3000 ms") && !logged("follow"));
    fake_now_ms += REOPEN_GRACE_MS;
    assert(open_and_close() == 0 && ps_capture_video_resolution() == 4 && !ps_capture_size_refused());
    assert(times_logged("the streams follow the output's size: 1080p") == 1 && !experiment.pending[PS_EXP_BITRATE]);
    assert(!logged("kbit=50000") && ps_capture_opening_average() == 62988000u / 4);
    // While the output has no mode they keep the size for the next reopen, as the others.
    ps_capture_set_video_mode(6, 1);
    ps_capture_set_opening_bitrate(62988000u, 70546560u);
    fake_log[0] = 0;
    fake_output = 0;
    fake_decide = refused_without_output;
    ps_capture_set_reopening(1);
    fake_now_ms += 10 * REOPEN_GRACE_MS;
    assert(open_and_close() != 0 && ps_capture_video_resolution() == 6 && logged("output not settled") && !logged("follow"));
    ps_capture_set_reopening(0);
    // So when the arbitrator refuses 4K's resource at RUNNING, as it mostly does at 120 Hz: a stream that doesn't follow ends
    // there as before, one that follows goes on at 1080p on resource 180.
    for (int follow = 0; follow <= 1; follow++) {
        setup_issue62();
        assert(open_and_close() == 0);
        fake_log[0] = 0;
        fake_output = 0x140;
        fake_decide = large_resource_refused;
        ps_capture_slot_set_follow_size(0, follow);
        ps_capture_set_reopening(1);
        assert((open_and_close() == 0) == follow && ps_capture_size_refused() == !follow);
        assert(ps_capture_video_resolution() == (follow ? 4u : 6u) && logged("RUNNING outcome=refused value=3"));
        assert(logged(follow ? "refuses resolution 6 now; the streams follow" : "refuses resolution 6 now; a running stream keeps"));
        if (follow) assert(atomic_load(&resource_id[0]) == 180 && ps_capture_opening_average() == 62988000u / 4);
        assert(!experiment.pending[PS_EXP_LARGE] && !logged("disabled") && !logged("kbit=50000"));
        ps_capture_set_reopening(0);
    }
    // 1440p alike; a smaller size ends the stream as before, as 1080p would outgrow the client's decoder.
    setup(0x13000040u, 0, 0, 0, 0, 0, 5);
    fake_output = 0x144;
    fake_decide = large_refused;
    ps_capture_slot_set_follow_size(0, 1);
    ps_capture_set_reopening(1);
    assert(open_and_close() == 0 && ps_capture_video_resolution() == 4 && record_u32(0x18) == 4 && !ps_capture_size_refused());
    assert(ps_capture_opening_average() == 20000000u / 16 * 9 && logged("refuses resolution 5 now; the streams follow"));
    setup_small(0x10200006u, 0, 0, 2);
    fake_decide = small_fails;
    ps_capture_slot_set_follow_size(0, 1);
    ps_capture_set_reopening(1);
    assert(open_and_close() != 0);
    assert(ps_capture_video_resolution() == 2 && logged("output refuses resolution 2 now; a running stream keeps its size") &&
           ps_capture_size_refused() && !logged("follow"));
    ps_capture_set_reopening(0);
    ps_capture_slot_set_follow_size(0, 0);
    // An output without a mode (or a changed one) during a reopen counts against nothing either, also after the 3 s and
    // above 50 Mbit/s: the stream keeps its rate whether that was proven or not (issue 62's first reopen left the rest of
    // that stream at 50 Mbit/s), and no variant or switch moves.
    setup_issue62();
    assert(open_and_close() == 0);
    fake_log[0] = 0;
    fake_opens = 0;
    fake_output = 0;
    fake_decide = refused_without_output;
    ps_capture_set_reopening(1);
    fake_now_ms += 10 * REOPEN_GRACE_MS;
    assert(open_and_close() != 0);
    assert(fake_opens == 6 && ps_capture_opening_average() == 62988000u && logged("output not settled") && !logged("kbit=50000"));
    assert(!ps_capture_size_refused() && !logged("disabled") && !experiment.pending[PS_EXP_BITRATE]);
    fake_output = 0x13c;
    assert(open_and_close() == 0 && record_u32(0x18) == 6 && record_u32(0xc8) == 62988000u);
    setup_issue62();
    fake_output = 0;
    fake_decide = refused_without_output;
    ps_capture_set_reopening(1);
    fake_now_ms += 10 * REOPEN_GRACE_MS;
    assert(open_and_close() != 0);
    assert(fake_opens == 6 && ps_capture_opening_average() == 62988000u && logged("trial=hdr,large,bitrate") && !logged("kbit=50000"));
    assert(!experiment.confirmed[PS_EXP_BITRATE] && !experiment.pending[PS_EXP_BITRATE] && !experiment.pending[PS_EXP_LARGE]);
    assert(experiment.trial[1].variant == PS_EXP_MINIMAL && !logged("variant=full") && !logged("disabled"));
    assert(ps_capture_hdr_allowed() && ps_capture_large_modes_allowed() && ps_capture_high_bitrate_allowed());
    // A new stream still counts it, as 0.6.7-beta.1 did. Started together with a title whose mode comes only after the
    // open's wait and repeats, a stream above 50 Mbit/s gets its second open at 50 Mbit/s and its size: at 4K instead of
    // 1080p at a quarter of the rate, and at 1080p instead of a failed start.
    for (int large = 1; large >= 0; large--) {
        setup_issue62();
        if (!large) {
            ps_capture_set_video_mode(4, 1);
            ps_capture_set_opening_bitrate(80000000u, 88000000u);
        }
        assert(open_and_close() == 0);  // the first stream proves HDR and the rate
        assert(experiment.confirmed[PS_EXP_BITRATE]);
        fake_log[0] = 0;
        fake_opens = 0;
        fake_output = 0;
        refused_calls = large ? 6 : 26;  // the first call and its repeats
        fake_decide = mode_after_refused_calls;
        assert(open_and_close() == 0);
        const uint32_t resolution = large ? 6 : 4;
        assert(fake_opens == refused_calls + 1 && record_u32(0x18) == resolution && record_u32(0xc8) == 50000000u);
        assert(ps_capture_video_resolution() == resolution && ps_capture_opening_average() == 50000000u);
        assert(logged("kbit=50000") && !logged("not settled") && !logged("fallback to 1080p") && !logged("disabled"));
        assert(ps_capture_hdr_allowed() && ps_capture_large_modes_allowed() && ps_capture_high_bitrate_allowed());
    }
    // A new stream falls back to 1080p as before, after its 5 repeats at 4K, also right after another stream's reopens.
    setup(0x13000040u, 0, 0, 0, 0, 0, 6);
    ps_capture_set_reopening(1);
    ps_capture_set_reopening(0);
    fake_decide = large_refused;
    assert(open_and_close() == 0);
    assert(fake_opens == 7 && logged("OpenVideo repeated 5 times") && logged("fallback to 1080p at 5000 kbit/s"));
    assert(ps_capture_video_resolution() == 4 && record_u32(0x18) == 4 && ps_capture_opening_average() == 5000000u);
    assert(!logged("refused at a settled output") && !logged("output refuses resolution") && !ps_capture_size_refused());
    // A stuck capture (issue 56) during a reopen still stops at once: one OpenVideo, nothing kept or refused.
    setup(0x13000040u, 0, 0, 0, 1, 1, 6);
    capture_stuck_now = 1;
    fake_decide = stuck_capture;
    ps_capture_set_reopening(1);
    assert(open_and_close() == PS_CAPTURE_ERROR);
    assert(fake_opens == 1 && ps_capture_stuck() && !ps_capture_size_refused() && ps_capture_video_resolution() == 6);
    assert(logged("stuck: OpenVideo returned -1") && !logged("refused at a settled output") && !logged("not settled"));
    assert(!logged("output refuses resolution"));
    capture_stuck_now = 0;
    ps_capture_set_reopening(0);
    // The output loses its mode only after it was read, for longer than the repeats of OpenVideo last (1.2 s here, a
    // game started behind the welcome screen on 13.00): a new stream's open waits for the mode, and one more open takes
    // the title's. Before, the 25 repeats ran out and the stream ended at its start.
    setup(0x13000040u, 0, 0, 0, 0, 0, 4);
    fake_mode_reads = 0;
    gone_reads = 58;
    fake_mode_changes = mode_gone_for_a_while;
    fake_decide = needs_current_mode;
    assert(open_and_close() == 0);
    assert(logged("video out mode now 0") && logged("video out mode back after"));
    assert(fake_opens == 2 && record_u32(0x2a0 + (size_t)ps_capture_record_shift()) == 0x144);
    // A stream whose /launch starts a game opens while the game takes the output (13.00, the demo: 0x138, none for
    // about 3 s, then 0x140): longer than a second of waiting and all repeats together. The new stream's open waits
    // that out too. Before, the stream ended at its start, 4 times of 4.
    setup(0x13000040u, 0, 0, 0, 0, 0, 4);
    fake_mode_reads = 0;
    gone_reads = 150;
    fake_decide = needs_current_mode;
    assert(open_and_close() == 0);
    assert(logged("video out mode back after 3000 ms") && fake_opens == 2);
    assert(record_u32(0x2a0 + (size_t)ps_capture_record_shift()) == 0x144);
    // Gone for less than what is left of the wait: the mode is back within it, and one more open takes it.
    setup(0x13000040u, 0, 0, 0, 0, 0, 4);
    fake_mode_reads = 0;
    gone_reads = 20;
    fake_decide = needs_current_mode;
    assert(open_and_close() == 0);
    assert(logged("video out mode back after") && fake_opens == 2 && record_u32(0x2a0 + (size_t)ps_capture_record_shift()) == 0x144);
    // A reopen keeps its second of waiting: its loop tries again. The mode that is back during the repeats is taken there.
    setup(0x13000040u, 0, 0, 0, 0, 0, 4);
    ps_capture_set_reopening(1);
    fake_mode_reads = 0;
    gone_reads = 58;
    fake_decide = needs_current_mode;
    assert(open_and_close() == 0);
    assert(logged("video out mode now 0") && !logged("video out mode back after") && logged("OpenVideo repeated"));
    assert(fake_opens <= 12 && record_u32(0x2a0 + (size_t)ps_capture_record_shift()) == 0x144);
    // A reopen at an output that never gets a mode ends after its second and the repeats.
    setup(0x13000040u, 0, 0, 0, 0, 0, 4);
    ps_capture_set_reopening(1);
    fake_mode_reads = 0;
    gone_reads = 1000000;
    fake_decide = needs_current_mode;
    assert(open_and_close() != 0);
    assert(fake_opens == 26 && !logged("video out mode back after"));
    ps_capture_set_reopening(0);
    // A new stream whose wait for RUNNING used the budget up waits no longer than a reopen: the client gives the first
    // video packet 10 s. Here the grant comes 7.5 s into the open.
    setup(0x13000040u, 0, 0, 0, 0, 0, 4);
    fake_mode_reads = 0;
    gone_reads = 1000000;
    fake_decide = needs_current_mode_after_a_late_grant;
    const uint64_t before_late_grant = fake_now_ms;
    assert(open_and_close() != 0);
    assert(fake_opens == 26 && !logged("video out mode back after"));
    fake_now_ms = before_late_grant;
    fake_mode_changes = NULL;
    fake_output = 0x13c;
    // A new stream whose Start is refused because a title coming up has the resource: the same open is tried again and
    // the stream starts, with nothing counted against a switch or a variant.
    setup(0x13000040u, 0, 0, 0, 0, 0, 4);
    start_calls = 0;
    start_refusals = 2;
    fake_decide = start_refused_for_a_while;
    assert(open_and_close() == 0);
    assert(fake_opens == 3 && times_logged("Start refused, resource not active: a new stream's open is tried again") == 2);
    assert(!logged("experimental") && !logged("H.264 slice fields"));
    // A reopen doesn't: its loop in video_ps5.cpp tries again.
    setup(0x13000040u, 0, 0, 0, 0, 0, 4);
    ps_capture_set_reopening(1);
    start_calls = 0;
    start_refusals = 1;
    fake_decide = start_refused_for_a_while;
    assert(open_and_close() != 0);
    assert(fake_opens == 1 && !logged("is tried again"));
    ps_capture_set_reopening(0);
    // A Start that stays refused ends the tries after their number.
    setup(0x13000040u, 0, 0, 0, 0, 0, 4);
    start_calls = 0;
    start_refusals = 1000000;
    fake_decide = start_refused_for_a_while;
    assert(open_and_close() != 0);
    assert(times_logged("is tried again") == 8 && logged("(8 of 8)"));
    // And none when the wait for RUNNING left too little of the budget: the client gives the first video packet 10 s.
    setup(0x13000040u, 0, 0, 0, 0, 0, 4);
    start_calls = 0;
    start_refusals = 1;
    fake_decide = start_refused_after_a_late_grant;
    const uint64_t before_late_start = fake_now_ms;
    assert(open_and_close() != 0);
    assert(!logged("is tried again"));
    fake_now_ms = before_late_start;
    // 13.00 has them verified too, with the same fallback.
    setup_small(0x13000040u, 0, 0, 3);
    assert(ps_capture_small_modes_allowed());
    fake_decide = small_fails;
    assert(open_and_close() == 0);
    assert(fake_opens == 2 && ps_capture_video_resolution() == 4 && !logged("experimental") && ps_capture_small_modes_allowed());
    // HEVC there needs a smaller frame budget per mode, the largest measured to start; 1080p keeps its own.
    {
        static const struct { uint32_t resolution, budget; } budgets[] = {{3, 0x40000}, {2, 0x20000}, {1, 0x20000}, {4, 0x60000}};
        for (size_t i = 0; i < sizeof budgets / sizeof budgets[0]; i++) {
            setup_small(0x13000040u, 0, 1, budgets[i].resolution);
            assert(open_and_close() == 0);
            assert(fake_opens == 1 && record_u32(0x18) == budgets[i].resolution && record_u32(0x10c) == budgets[i].budget);
        }
    }

    // From 1080p up the switch changes nothing: the same record, one open, no first-frame check (but for H.264 on 10.x, for
    // the slice fields), also where it counts (10.40).
    {
        static const uint32_t firmwares[] = {0x13000040u, 0x10200006u, 0x10400000u};
        for (size_t f = 0; f < sizeof firmwares / sizeof firmwares[0]; f++)
            for (uint32_t codec = 0; codec < 2; codec++)
                for (uint32_t resolution = 4; resolution <= 6; resolution++) {
                    setup_small(firmwares[f], 0, codec, resolution);
                    assert(open_and_close() == 0);
                    uint8_t without[sizeof fake_record];
                    memcpy(without, fake_record, sizeof without);
                    setup_small(firmwares[f], 1, codec, resolution);
                    reads = 0;
                    fake_decide = count_reads;
                    assert(open_and_close() == 0);
                    assert(fake_opens == 1 && reads == (firmwares[f] < 0x13000000u && codec == 0) && !memcmp(without, fake_record, sizeof without));
                    assert(!logged("trial=small") && ps_capture_video_resolution() == resolution);
                }
    }

    // H.264 on 10.x asks for 4 slices per frame. Where the firmware refuses that, the same open goes on without the fields,
    // and they stay off; a failure that has another cause keeps them. 13.00 and HEVC never get them.
    setup(0x10200006u, 0, 0, 0, 0, 0, 4);
    assert(open_and_close() == 0);
    assert(fake_opens == 1 && record_u32(0x40) == 1 && record_u32(0x44) == 4 && record_u32(0x48) == 1);
    assert(logged("first frame has"));
    setup(0x10200006u, 0, 0, 0, 0, 0, 4);
    fake_decide = open_always_fails;
    assert(open_and_close() == PS_CAPTURE_ERROR);
    assert(fake_opens == 2 && logged("failed without them too, kept") && !atomic_load(&slices_refused));
    setup(0x10200006u, 0, 0, 0, 0, 0, 4);
    fake_decide = start_refuses_slices;
    assert(open_and_close() == 0);
    assert(fake_opens == 2 && record_u32(0x44) == 0 && logged("refused, left out from now on"));
    fake_opens = 0;
    assert(open_and_close() == 0);
    assert(fake_opens == 1 && record_u32(0x40) == 0 && record_u32(0x44) == 0);
    atomic_store(&slices_refused, 0);
    setup(0x13000040u, 0, 0, 0, 0, 0, 4);
    assert(open_and_close() == 0 && record_u32(0x44) == 0);
    setup(0x10200006u, 0, 0, 0, 1, 0, 4);
    assert(open_and_close() == 0 && record_u32(0x40) == 0 && record_u32(0x44) == 0);

    // HEVC at 4K fails everywhere: HEVC is off, and 1440p and 4K are still unproven with H.264.
    setup(0x13600000u, 1, 0, 1, 1, 0, 6);
    fake_decide = open_always_fails;
    assert(open_and_close() == PS_CAPTURE_ERROR);
    assert(fake_opens == 4 && !ps_capture_hevc_allowed() && ps_capture_large_modes_allowed() && !logged("feature=large"));

    // Other 10.x: 13.00's fields are left out there anyway, so there is one variant to try.
    setup(0x10400000u, 1, 0, 0, 1, 0, 4);
    fake_decide = open_always_fails;
    assert(open_and_close() == PS_CAPTURE_ERROR);
    assert(fake_opens == 1 && !ps_capture_hevc_allowed());

    // A capture in use says nothing about the function.
    setup(0x13600000u, 1, 0, 0, 1, 0, 4);
    ps_capture *held = NULL;
    assert(ps_capture_open(&held) == 0);
    assert(open_and_close() == PS_CAPTURE_BUSY);
    assert(ps_capture_hevc_allowed() && !logged("disabled") && logged("step=in use"));
    ps_capture_close(held);

    // The attempt under way is on file, and gone once it ended.
    setup(0x13600000u, 1, 0, 0, 1, 0, 4);
    marker_seen = 0;
    fake_decide = look_for_marker;
    assert(open_and_close() == 0);
    assert(marker_seen && access(marker, F_OK) != 0);

    // A host that went down inside an attempt: the next one says so and keeps the function off for its run.
    setup(0x13600000u, 1, 0, 1, 1, 0, 4);
    FILE *left = fopen(marker, "w");
    fputs("switches=hevc,large firmware=0x13600000 trial=hevc,large codec=hevc bits=8 mode=3840x2160 fps=60 kbit=20000 variant=minimal", left);
    fclose(left);
    fake_log[0] = 0;
    set_switches(1, 0, 1, 0);
    assert(logged("experimental result=failed switches=hevc,large firmware=0x13600000 trial=hevc,large codec=hevc bits=8 "
                  "mode=3840x2160 fps=60 kbit=20000 variant=minimal error=0 rc=0 step=host went down\n"));
    assert(logged("feature=hevc") && logged("feature=large"));
    assert(!ps_capture_hevc_allowed() && !ps_capture_large_modes_allowed() && access(marker, F_OK) != 0);

    // Verified firmware: the switches change nothing, not even the first frame's check.
    setup(0x13000040u, 1, 1, 1, 1, 1, 6);
    assert(ps_capture_hevc_allowed() && ps_capture_hdr_allowed() && ps_capture_large_modes_allowed());
    reads = 0;
    fake_decide = count_reads;
    assert(open_and_close() == 0);
    assert(reads == 0 && fake_log[0] && !logged("experimental"));
    uint8_t with_switches[sizeof fake_record];
    memcpy(with_switches, fake_record, sizeof with_switches);
    setup(0x13000040u, 0, 0, 0, 1, 1, 6);
    assert(open_and_close() == 0);
    assert(!memcmp(with_switches, fake_record, sizeof with_switches));
    fake_log[0] = 0;
    set_switches(1, 1, 1, 1);
    assert(logged("experimental switches=none set=hevc,hdr,large,bitrate firmware=0x13000040\n"));

    // 10.20: HEVC and HDR are verified, 1440p and 4K are not.
    setup(0x10200006u, 1, 1, 1, 1, 0, 4);
    assert(ps_capture_hevc_allowed() && ps_capture_hdr_allowed() && ps_capture_large_modes_allowed());
    reads = 0;
    fake_decide = count_reads;
    assert(open_and_close() == 0);
    assert(reads == 0 && logged("switches=large") && logged("trial=none") && logged("variant=standard"));
    setup(0x10200006u, 0, 0, 0, 1, 0, 6);
    assert(!ps_capture_large_modes_allowed());

    // All off on untested firmware: what the host did before, without a line more, and a failure stays a plain failure.
    setup(0x13600000u, 0, 0, 0, 1, 0, 4);
    assert(!ps_capture_hevc_allowed() && !ps_capture_large_modes_allowed());
    fake_decide = open_always_fails;
    assert(open_and_close() == PS_CAPTURE_ERROR);
    assert(fake_opens == 1 && !logged("experimental"));
    setup(0x13600000u, 0, 0, 0, 0, 0, 6);
    fake_decide = large_fails;
    assert(open_and_close() == 0);
    assert(fake_opens == 2 && ps_capture_video_resolution() == 4 && !logged("experimental"));

    // High bitrate: it fails at 100 Mbit/s, the stream runs at 50, and 50 stays until the host restarts.
    setup_high(0x13600000u, 0, 0, 100000000u);
    assert(ps_capture_high_bitrate_allowed());
    fake_decide = high_rate_fails;
    assert(open_and_close() == 0);
    assert(fake_opens == 2 && record_u32(0xc8) == 50000000u && record_u32(0xcc) == 56000000u);
    assert(ps_capture_opening_average() == 50000000u);
    assert(logged("experimental result=failed switches=bitrate firmware=0x13600000 trial=bitrate codec=h264 bits=8 mode=1920x1080 fps=60 "
                  "kbit=100000 variant=standard error=-1 rc=0x80c78000 step=Start\n"));
    assert(logged("experimental result=ok switches=bitrate firmware=0x13600000 trial=none codec=h264 bits=8 mode=1920x1080 fps=60 "
                  "kbit=50000 variant=standard error=0 rc=0 step=none\n"));
    assert(logged("experimental disabled feature=bitrate\n") && !ps_capture_high_bitrate_allowed());

    // It runs: the record is the one the same rate gets without the switch, and the rate stays allowed.
    setup_high(0x13600000u, 0, 0, 100000000u);
    assert(open_and_close() == 0);
    assert(fake_opens == 1 && logged("trial=bitrate") && logged("result=ok") && ps_capture_high_bitrate_allowed());
    uint8_t high_record[sizeof fake_record];
    memcpy(high_record, fake_record, sizeof high_record);
    setup(0x13600000u, 0, 0, 0, 0, 0, 4);
    ps_capture_set_opening_bitrate(100000000u, 112000000u);
    assert(open_and_close() == 0);
    assert(!memcmp(high_record, fake_record, sizeof high_record));

    // At 50 or below the switch has nothing to show: no trial, no frame read.
    setup_high(0x13600000u, 0, 0, 50000000u);
    reads = 0;
    fake_decide = count_reads;
    assert(open_and_close() == 0);
    assert(reads == 0 && logged("trial=none") && logged("kbit=50000"));

    // It fails at 50 too: the rate wasn't at fault, and nothing goes off.
    setup_high(0x13600000u, 0, 0, 100000000u);
    fake_decide = open_always_fails;
    assert(open_and_close() == PS_CAPTURE_ERROR);
    assert(fake_opens == 2 && !logged("disabled") && ps_capture_high_bitrate_allowed());

    // HEVC at a high rate: both variants, then 50 from the first variant on, where the rate turns out to be the cause.
    setup_high(0x13600000u, 1, 1, 100000000u);
    fake_decide = full_and_high_rate_fail;
    assert(open_and_close() == 0);
    assert(fake_opens == 3 && record_u32(0xc8) == 50000000u && !full_fields(fake_record));
    assert(logged("feature=bitrate") && !logged("feature=hevc") && ps_capture_hevc_allowed() && !ps_capture_high_bitrate_allowed());

    // A host that went down at a high rate: 50 for its successor's run.
    setup_high(0x13600000u, 0, 0, 100000000u);
    left = fopen(marker, "w");
    fputs("switches=bitrate firmware=0x13600000 trial=bitrate codec=h264 bits=8 mode=1920x1080 fps=60 kbit=100000 variant=standard", left);
    fclose(left);
    fake_log[0] = 0;
    set_switches(0, 0, 0, 1);
    assert(logged("kbit=100000 variant=standard error=0 rc=0 step=host went down\n") && logged("feature=bitrate"));
    assert(!ps_capture_high_bitrate_allowed());

    // 13.00 has it verified: the switch changes nothing, and a failure lowers nothing.
    setup_high(0x13000040u, 0, 0, 100000000u);
    assert(ps_capture_high_bitrate_allowed());
    fake_decide = high_rate_fails;
    assert(open_and_close() == PS_CAPTURE_ERROR);
    assert(fake_opens == 1 && ps_capture_opening_average() == 100000000u && !logged("experimental"));
    // On 10.x the record has no rate fields: the switch is ignored, and the rate reaches the record only as the QP.
    setup_high(0x10400000u, 0, 0, 100000000u);
    assert(!ps_capture_high_bitrate_allowed());
    assert(open_and_close() == 0);
    assert(!logged("experimental"));
    assert(record_u32(0xc4) == 21 && record_u32(0xc8) == 25);
    memcpy(high_record, fake_record, sizeof high_record);
    setup(0x10400000u, 0, 0, 0, 0, 0, 4);
    ps_capture_set_opening_bitrate(10000000, 11000000);
    assert(open_and_close() == 0);
    assert(record_u32(0xc4) == 27 && record_u32(0xc8) == 31);
    memcpy(high_record + 0xc4, fake_record + 0xc4, 8);
    assert(!memcmp(high_record, fake_record, sizeof high_record));
    fake_log[0] = 0;
    set_switches(0, 0, 0, 1);
    assert(logged("experimental switches=none set=bitrate firmware=0x10400000\n"));
    // HEVC 8 bit stops at 24/28 (issue 50); HEVC 10 bit goes on to 21/25.
    setup(0x10200000u, 1, 1, 0, 1, 0, 4);
    ps_capture_set_opening_bitrate(22988000, 25746000);
    assert(open_and_close() == 0);
    assert(record_u32(0xc4) == 24 && record_u32(0xc8) == 28);
    setup(0x10200000u, 1, 1, 0, 1, 1, 4);
    ps_capture_set_opening_bitrate(22988000, 25746000);
    assert(open_and_close() == 0);
    assert(record_u32(0xc4) == 21 && record_u32(0xc8) == 25);
    // Two opens in a row whose read fails with 0x8195000d before 120 frames: the next opens go one step coarser, up to 30/34.
    setup(0x10200000u, 1, 1, 0, 1, 0, 4);
    ps_capture_set_opening_bitrate(22988000, 25746000);
    open_read_close(5, qp_too_fine);
    assert(ps_capture_slot_qp_coarser(0) == 0 && record_u32(0xc4) == 24);
    open_read_close(0, qp_too_fine);
    assert(ps_capture_slot_qp_coarser(0) == 1 && logged("QP 1 step coarser from the next open"));
    assert(open_and_close() == 0);
    assert(record_u32(0xc4) == 27 && record_u32(0xc8) == 31 && logged("(coarser after failed reads)"));
    // Another error between them, or a loss after 120 frames, starts the count again.
    open_read_close(3, qp_too_fine);
    open_read_close(3, read_fails);
    open_read_close(3, qp_too_fine);
    open_read_close(130, qp_too_fine);
    assert(ps_capture_slot_qp_coarser(0) == 1);
    for (int i = 0; i < 6; i++) open_read_close(0, qp_too_fine);
    assert(ps_capture_slot_qp_coarser(0) == 3);
    assert(open_and_close() == 0);
    assert(record_u32(0xc4) == 30 && record_u32(0xc8) == 34);
    // A new stream starts at its bitrate's step again.
    ps_capture_set_opening_bitrate(22988000, 25746000);
    assert(ps_capture_slot_qp_coarser(0) == 0);
    assert(open_and_close() == 0);
    assert(record_u32(0xc4) == 24);
    // 13.00 takes rate fields: the same failures change nothing.
    setup(0x13000040u, 1, 1, 0, 1, 0, 4);
    ps_capture_set_opening_bitrate(22988000, 25746000);
    open_read_close(0, qp_too_fine);
    open_read_close(0, qp_too_fine);
    assert(ps_capture_slot_qp_coarser(0) == 0);

    // The wait for the resource: which of three endings it was, how long it took, and who else is active.
    fake_active[0] = 175;
    fake_active[1] = 177;
    setup(0x13600000u, 0, 0, 0, 0, 0, 4);
    fake_decide = refuse_resource;
    assert(open_and_close() == PS_CAPTURE_ERROR);
    assert(logged("capture RUNNING outcome=refused value=3 waited_ms=") && logged("list_rc=0 active=175,177\n"));
    assert(logged("capture open failed step=RUNNING"));
    setup(0x13600000u, 0, 0, 0, 0, 0, 4);
    fake_decide = revoke_resource;
    assert(open_and_close() == PS_CAPTURE_ERROR);
    assert(logged("capture RUNNING outcome=revoked value=-1 waited_ms="));
    setup(0x13600000u, 0, 0, 0, 0, 0, 4);
    fake_decide = no_answer;
    assert(open_and_close() == PS_CAPTURE_ERROR);
    assert(logged("capture RUNNING outcome=timeout value=-1 waited_ms=6000 list_rc=0 active=175,177\n"));
    fake_active[0] = fake_active[1] = 0;
    setup(0x13600000u, 0, 0, 0, 0, 0, 4);
    fake_decide = no_answer;
    assert(open_and_close() == PS_CAPTURE_ERROR);
    assert(logged("active=none\n"));
    setup(0x13000040u, 0, 0, 0, 0, 0, 4);
    assert(open_and_close() == 0 && !logged("outcome="));

    // Where 13.00's layout holds, the full variant is the record 13.00 has always sent; on 10.x the minimal one is.
    uint8_t standard[0x2e8], variant[0x2e8];
    setup(0x12400000u, 0, 0, 0, 1, 0, 4);
    memset(standard, 0, sizeof standard);
    memset(variant, 0, sizeof variant);
    configure(0, standard, 0x13c, PS_EXP_STANDARD);
    configure(0, variant, 0x13c, PS_EXP_FULL);
    assert(!memcmp(standard, variant, sizeof standard));
    setup(0x10400000u, 0, 0, 0, 1, 0, 4);
    memset(standard, 0, sizeof standard);
    memset(variant, 0, sizeof variant);
    configure(0, standard, 0x13c, PS_EXP_STANDARD);
    configure(0, variant, 0x13c, PS_EXP_MINIMAL);
    assert(!memcmp(standard, variant, sizeof standard));
    unlink(marker);

    // OpenVideo -1 (issue 56): one open, no 1080p fallback, no variant, nothing disabled; the next open tries again.
    setup_small(0x10200006u, 0, 0, 3);
    capture_stuck_now = 1;
    fake_decide = stuck_capture;
    assert(open_and_close() == PS_CAPTURE_ERROR);
    assert(fake_opens == 1 && ps_capture_stuck() && ps_capture_video_resolution() == 3);
    assert(logged("stuck: OpenVideo returned -1") && !logged("disabled") && ps_capture_small_modes_allowed());
    capture_stuck_now = 0;
    fake_opens = 0;
    assert(open_and_close() == 0 && fake_opens == 1 && !ps_capture_stuck());
    fake_decide = NULL;
    unlink(marker);

    puts("PASS: experimental switches through the open path (variants, first frame, fallback, off until restart, verified firmware, reopen grace, following the output's size, stuck capture)");
    return 0;
}
