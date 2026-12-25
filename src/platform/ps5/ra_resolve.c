// SPDX-License-Identifier: GPL-3.0-only
#include "ra_resolve.h"
#include "diag.h"
#include <string.h>
#include <unistd.h>
#include <ps5/kernel.h>

#define LOG(...) ps_diag_log("ProsperoSunshine: ra " __VA_ARGS__)
// An NID hit outside this window behind the map base cannot be one of the module's own functions.
#define MODULE_WINDOW 0x100000
// A lookup copies the module's symbol table out of the kernel anew, and one of four came back empty once on 12.20 while the
// next host found it at once (issue 97). So a call without an offset is looked up again before the firmware is refused.
#define LOOKUP_TRIES 4
#define LOOKUP_PAUSE_US 100000

int ps_ra_resolve(uint32_t ra_handle, ps_ra_functions *out)
{
    if (!out) return -1;
    memset(out, 0, sizeof *out);
    out->firmware = kernel_get_fw_version();
    const struct ps_ra_known *known = ps_ra_find_known(out->firmware);
    out->known_firmware = known != NULL;
    out->base = kernel_dynlib_mapbase_addr(-1, ra_handle);
    if (!out->base) { LOG("no map base for handle %#x\n", ra_handle); return -1; }
    LOG("firmware=%#x known=%d\n", out->firmware, out->known_firmware);

    static const char *const verdicts[] = {"nid", "table (nid not found)", "missing", "nid and table disagree"};
    int ok = 1;
    for (int f = 0; f < PS_RA_COUNT; f++) {
        enum ps_ra_verdict verdict;
        int tries = 0;
        for (;;) {
            intptr_t address = kernel_dynlib_resolve(-1, ra_handle, ps_ra_nids[f]);
            intptr_t relative = address - out->base;
            out->nid[f] = address && relative > 0 && relative < MODULE_WINDOW ? (uint32_t)relative : 0;
            verdict = ps_ra_choose(known, f, out->nid[f], &out->offset[f]);
            if (++tries == LOOKUP_TRIES || verdict != PS_RA_MISSING) break;
            usleep(LOOKUP_PAUSE_US);
        }
        if (tries > 1) LOG("%s looked up %d times\n", ps_ra_names[f], tries);
        if (verdict == PS_RA_MISSING || verdict == PS_RA_CONFLICT) ok = 0;
        LOG("%-10s nid=%s -> %#x table=%#x use=%#x (%s)\n", ps_ra_names[f], ps_ra_nids[f], out->nid[f],
            known ? known->offset[f] : 0, out->offset[f], verdicts[verdict]);
    }
    if (!ok) {
        LOG("refusing firmware %#x: ResourceArbitrator calls not resolved\n", out->firmware);
        return -1;
    }
    if (!known)
        LOG("firmware %#x is unverified: calls found by NID, but the Avcap2 configuration and the pad layouts "
            "were measured on 13.00 only (docs/firmware-porting.md)\n", out->firmware);
    return 0;
}
