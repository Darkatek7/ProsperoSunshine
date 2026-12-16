// SPDX-License-Identifier: GPL-3.0-only
// The virtual pad's insert request (platform/ps5/pad.c) with a fake /dev/hid: 13.00 and 10.20 take the 0x18-byte request and
// never see the other form, also when a first insert fails; 4.03 refuses it and takes the 0x10-byte one (issue 75), and the form that worked is kept.
// pad.c itself is compiled in, with ioctl, open and close replaced.
#include <assert.h>
#include <errno.h>
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static uint32_t fake_firmware = 0x13000040u;
uint32_t kernel_get_fw_version(void) { return fake_firmware; }

#define ioctl fake_ioctl
#define open fake_open
#define close fake_close
#include "platform/ps5/pad.c"
#undef ioctl
#undef open
#undef close

enum { FIRMWARE_LONG, FIRMWARE_SHORT, FIRMWARE_NEITHER };
static int mode, long_calls, short_calls, add_calls, delete_calls, closes;
static uint32_t last_handle;
static uint64_t last_state;

int fake_open(const char *path, int flags, ...)
{
    (void)flags;
    return strcmp(path, "/dev/hid") ? -1 : 7;
}

int fake_close(int fd)
{
    assert(fd == 7);
    closes++;
    return 0;
}

int fake_ioctl(int fd, unsigned long request, ...)
{
    va_list args;
    va_start(args, request);
    void *argument = va_arg(args, void *);
    va_end(args);
    assert(fd == 7);
    if (request == IOCTL_ADD) {
        add_calls++;
        const struct { uint32_t op, pad; uint64_t desc, handle; } *a = argument;
        assert(a->op == 3);
        *(int *)(uintptr_t)a->handle = 0x34030d;
        return 0;
    }
    if (request == IOCTL_DELETE) {
        delete_calls++;
        return 0;
    }
    const struct { uint32_t handle, pad; uint64_t state; } *r = argument;
    if (request == IOCTL_INSERT) {
        long_calls++;
        if (mode != FIRMWARE_LONG) {
            errno = EAGAIN;
            return -1;
        }
    } else if (request == IOCTL_INSERT_SHORT) {
        short_calls++;
        if (mode != FIRMWARE_SHORT) {
            errno = ENOTTY;
            return -1;
        }
    } else {
        errno = EINVAL;
        return -1;
    }
    last_handle = r->handle;
    last_state = r->state;
    return 0;
}

static void reset(int firmware)
{
    mode = firmware;
    long_calls = short_calls = 0;
    insert_form = 0;
}

int main(void)
{
    // The two forms are the sizes the ioctl numbers say: 0x18 and 0x10 bytes.
    assert(((IOCTL_INSERT >> 16) & 0x1fff) == 0x18 && ((IOCTL_INSERT_SHORT >> 16) & 0x1fff) == 0x10);
    assert((IOCTL_INSERT & ~0x1fff0000UL) == (IOCTL_INSERT_SHORT & ~0x1fff0000UL));

    // 13.00 and 10.20: the long form answers, the short one is never sent.
    reset(FIRMWARE_LONG);
    ps_pad *pad = NULL;
    assert(ps_pad_open(PS_PAD_NO_USER, &pad) == 0 && pad && ps_pad_device_id(pad) == 0x34030d);
    const ps_pad_state press = {.buttons = PS_PAD_CROSS, .lx = 128, .ly = 128, .rx = 128, .ry = 128};
    for (int i = 0; i < 5; i++) assert(ps_pad_send(pad, &press) == 0);
    assert(long_calls == 5 && short_calls == 0 && insert_form == 1);
    assert(last_handle == 0x34030d && last_state == (uint64_t)(uintptr_t)pad->block);
    uint32_t buttons;
    memcpy(&buttons, pad->block + 0xC, 4);
    assert(buttons == PS_PAD_CROSS);
    ps_pad_close(pad);

    // 4.03: the long form is refused once, the short one answers and is the only one sent afterwards.
    reset(FIRMWARE_SHORT);
    fake_firmware = 0x04030000u;
    assert(ps_pad_open(PS_PAD_NO_USER, &pad) == 0);
    for (int i = 0; i < 5; i++) assert(ps_pad_send(pad, &press) == 0);
    assert(long_calls == 1 && short_calls == 5 && insert_form == 2);
    assert(last_handle == 0x34030d && last_state == (uint64_t)(uintptr_t)pad->block);
    assert(ps_pad_set_touch(pad, 0, NULL) == 0 && ps_pad_rest(pad) == 0 && long_calls == 1 && short_calls == 7);
    ps_pad_close(pad);
    // A second pad on the same firmware starts with the form that worked.
    assert(ps_pad_open(PS_PAD_NO_USER, &pad) == 0);
    long_calls = short_calls = 0;
    assert(ps_pad_send(pad, &press) == 0 && long_calls == 0 && short_calls == 1);
    ps_pad_close(pad);

    // Neither answers: the long form's error comes back (what the host logged before), nothing is remembered, and the next
    // try asks both again, so a pad that wasn't ready yet isn't stuck with one form.
    reset(FIRMWARE_NEITHER);
    assert(ps_pad_open(PS_PAD_NO_USER, &pad) == 0);
    // On 13.00 a failed first insert sends only the long form and gives its error back.
    fake_firmware = 0x13000040u;
    assert(ps_pad_send(pad, &press) == -EAGAIN && long_calls == 1 && short_calls == 0 && insert_form == 0);
    fake_firmware = 0x04030000u;
    long_calls = short_calls = 0;
    assert(ps_pad_send(pad, &press) == -EAGAIN && long_calls == 1 && short_calls == 1 && insert_form == 0);
    mode = FIRMWARE_SHORT;
    assert(ps_pad_send(pad, &press) == 0 && insert_form == 2);
    ps_pad_close(pad);
    printf("PASS: virtual pad insert: the 0x18-byte request where it works, the 0x10-byte one on 4.03 only, and the form is kept\n");
    return 0;
}
