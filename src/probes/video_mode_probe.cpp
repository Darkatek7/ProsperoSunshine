// SPDX-License-Identifier: GPL-3.0-only
// Issue 98: the console's "Resolution" setting without its menu (docs/re/video-output.md). Reads v_mode from the registry and
// writes nothing, unless /data/prosperosunshine/video_mode.set holds a value: then it sets that one. The file is deleted
// first, so one file is one write. The value before the first write stays in video_mode.before, for putting it back.
// Everything is in video_mode.log. Research only, not shipped; the numbers were read on 13.00, so it refuses other versions.
#include <cstdio>
#include <cstdlib>
#include <unistd.h>
extern "C" {
#include <ps5/kernel.h>
int sceRegMgrGetInt(unsigned int key, int *value);
int sceRegMgrSetInt(unsigned int key, int value);
}

namespace {
constexpr unsigned resolution_key = 0x0a030000;
#define DIR "/data/prosperosunshine/"

// The others are read to see what else the console holds, never written.
constexpr struct {
    const char *name;
    unsigned key;
} read_only[] = {{"v_4k_transfer_rate", 0x0a210000}, {"v_hdr", 0x0a150000}, {"v_display_1440p_confirmed", 0x0a2a0000},
                 {"display_1440_confirmed_version", 0x0a2e0000}, {"hdcp_off_mode", 0x0a110000}, {"fake_monitor_mode", 0x0a710000}};

// 0 = 1080p, 4 = what a console on a 4K monitor had (it gives 4K), 19 = the default, automatic. Nothing else is written.
bool allowed(int value) { return value == 0 || value == 4 || value == 19; }
}  // namespace

int main() {
    FILE *log = std::fopen(DIR "video_mode.log", "w");
    if (!log) return 1;
    const unsigned firmware = kernel_get_fw_version();
    std::fprintf(log, "firmware=%#x\n", firmware);
    if ((firmware & 0xffff0000u) != 0x13000000u) {
        std::fprintf(log, "refused: read on 13.00 only\n");
        std::fclose(log);
        return 1;
    }
    int before = -1;
    const int rc = sceRegMgrGetInt(resolution_key, &before);
    std::fprintf(log, "v_mode rc=%#x value=%d\n", static_cast<unsigned>(rc), before);
    for (const auto &entry : read_only) {
        int value = -1;
        const int read = sceRegMgrGetInt(entry.key, &value);
        std::fprintf(log, "%s rc=%#x value=%d\n", entry.name, static_cast<unsigned>(read), value);
    }
    if (FILE *set = std::fopen(DIR "video_mode.set", "r")) {
        int wanted = -1;
        const bool parsed = std::fscanf(set, "%d", &wanted) == 1;
        std::fclose(set);
        const bool removed = unlink(DIR "video_mode.set") == 0;
        bool kept = access(DIR "video_mode.before", F_OK) == 0;
        if (rc == 0 && !kept)
            if (FILE *old = std::fopen(DIR "video_mode.before", "w")) {
                kept = std::fprintf(old, "%d\n", before) > 0;
                kept = std::fclose(old) == 0 && kept;
            }
        if (rc != 0 || !parsed || !removed || !kept || !allowed(wanted)) {
            std::fprintf(log, "not written: wanted=%d parsed=%d removed=%d kept=%d\n", wanted, parsed, removed, kept);
        } else {
            const int written = sceRegMgrSetInt(resolution_key, wanted);
            int after = -1;
            const int again = sceRegMgrGetInt(resolution_key, &after);
            std::fprintf(log, "set v_mode=%d rc=%#x, read back rc=%#x value=%d\n", wanted, static_cast<unsigned>(written),
                         static_cast<unsigned>(again), after);
        }
    }
    std::fprintf(log, "done\n");
    std::fclose(log);
    return 0;
}
