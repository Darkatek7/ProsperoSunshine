// SPDX-License-Identifier: GPL-3.0-only
// ps_ra_resolve against a fake symbol table: a lookup that comes back empty once is repeated (issue 97), a call that isn't
// there is refused after a few tries, and a known firmware's table stands in without waiting.
#include "platform/ps5/ra_resolve.c"
#include <assert.h>
#include <stdarg.h>
#include <stdio.h>

static uint32_t firmware;
static int empty[PS_RA_COUNT];  // how many lookups of this call still find nothing
static int lookups;
static char fake_log[1 << 14];

#define BASE ((intptr_t)0x800000000)
static const uint32_t offsets[PS_RA_COUNT] = {0xdb0, 0xee0, 0x10b0, 0x11f0};

uint32_t kernel_get_fw_version(void) { return firmware; }
intptr_t kernel_dynlib_mapbase_addr(pid_t pid, uint32_t handle) { (void)pid; (void)handle; return BASE; }
intptr_t kernel_dynlib_resolve(pid_t pid, uint32_t handle, const char *nid)
{
    (void)pid; (void)handle;
    ++lookups;
    for (int f = 0; f < PS_RA_COUNT; f++)
        if (!strcmp(nid, ps_ra_nids[f])) {
            if (!empty[f]) return BASE + offsets[f];
            --empty[f];
        }
    return 0;
}
void ps_diag_log(const char *format, ...)
{
    const size_t used = strlen(fake_log);
    va_list args;
    va_start(args, format);
    vsnprintf(fake_log + used, sizeof fake_log - used, format, args);
    va_end(args);
}

static int resolve(uint32_t version, int missing_list, ps_ra_functions *out)
{
    firmware = version;
    memset(empty, 0, sizeof empty);
    empty[PS_RA_LIST] = missing_list;
    lookups = 0;
    fake_log[0] = 0;
    return ps_ra_resolve(1, out);
}

int main(void)
{
    ps_ra_functions f;

    assert(resolve(0x12200005u, 0, &f) == 0 && lookups == 4 && !strstr(fake_log, "looked up"));
    assert(!memcmp(f.offset, offsets, sizeof offsets));

    // Issue 97: "list" missing once on 12.20.
    assert(resolve(0x12200005u, 1, &f) == 0 && lookups == 5 && f.offset[PS_RA_LIST] == 0x11f0);
    assert(strstr(fake_log, "list looked up 2 times") && !strstr(fake_log, "refusing"));

    assert(resolve(0x12200005u, 1000, &f) == -1 && lookups == 3 + LOOKUP_TRIES);
    assert(strstr(fake_log, "refusing firmware 0x12200005"));

    // 13.00 has a table: no second lookup, no pause.
    assert(resolve(0x13000040u, 1000, &f) == 0 && lookups == 4 && f.offset[PS_RA_LIST] == 0x11f0);

    puts("PASS: ResourceArbitrator lookup (an empty lookup is repeated, a missing call refused, the table stands in at once)");
    return 0;
}
