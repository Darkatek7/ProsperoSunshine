// SPDX-License-Identifier: GPL-3.0-only
// Issue 68: whether the console fills the audio system's ring for the controller's speaker. Avcap2 offers that channel only on
// Sony's Cronos hardware (docs/re/haptics.md), but it only copies a ring in shared memory. This maps the rings the capture
// server reads (ids 0 to 8, 8 is the speaker's) through the same call and watches their counters for some seconds. It only
// reads: no Avcap2, no ResourceArbitrator, no pad, nothing in another process. The result goes to
// /data/prosperosunshine/padspk_probe.txt, and what the speaker's ring got to padspk_probe.bin there (at most 4 MiB).
// An optional file padspk_probe.conf holds the seconds to watch, 1 to 300, 20 without it.
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <thread>
#include <csignal>
#include <ucontext.h>
#include <unistd.h>
extern "C" {
#include <ps5/kernel.h>
#include <ps5/klog.h>
}

namespace {
using load_fn = int (*)(const char *, size_t, const void *, uint32_t, void *, int *);
using map_fn = int (*)(uint32_t, void **, size_t *);
using unmap_fn = int (*)(void *, size_t);
using plain_fn = int (*)();

FILE *report;
#define OUT(...)                                                         \
    do {                                                                 \
        klog_printf("ProsperoSunshine: padspk " __VA_ARGS__);            \
        if (report) std::fprintf(report, __VA_ARGS__), std::fflush(report); \
    } while (0)

// A ring: its size and the start of the packet being written, then a clock in microseconds (low) and the write position
// (high) in one word, 16 bytes in all before the data.
struct Ring {
    const volatile uint8_t *base = nullptr;
    size_t size = 0;
    uint32_t at = 0;
    uint64_t moved = 0, sound = 0;
    float peak = 0;
};

uint64_t library_base;

// A fault ends the probe with a line that says where, instead of leaving a stopped process behind.
void on_fault(int number, siginfo_t *info, void *context) {
    const auto rip = static_cast<uint64_t>(static_cast<ucontext_t *>(context)->uc_mcontext.mc_rip);
    OUT("fault signal=%d address=%#llx rip=libSceAudioOut+%#llx\n", number,
        static_cast<unsigned long long>(reinterpret_cast<uintptr_t>(info->si_addr)), static_cast<unsigned long long>(rip - library_base));
    _exit(1);
}

uint64_t counters(const Ring &r) { return *reinterpret_cast<const volatile uint64_t *>(r.base + 8); }
}  // namespace

int main() {
    constexpr int speaker = 8;
    report = std::fopen("/data/prosperosunshine/padspk_probe.txt", "w");
    int seconds = 20;
    if (FILE *conf = std::fopen("/data/prosperosunshine/padspk_probe.conf", "r")) {
        if (std::fscanf(conf, "%d", &seconds) != 1) seconds = 20;
        std::fclose(conf);
    }
    seconds = std::clamp(seconds, 1, 300);
    load_fn load = nullptr;
    plain_fn cronos = nullptr;
    for (const char *k : {"libkernel_web.sprx", "libkernel_sys.sprx", "libkernel.sprx"}) {
        uint32_t h = 0;
        if (kernel_dynlib_handle(-1, k, &h) || !h) continue;
        if (!load) load = reinterpret_cast<load_fn>(kernel_dynlib_dlsym(-1, h, "sceKernelLoadStartModule"));
        if (!cronos) cronos = reinterpret_cast<plain_fn>(kernel_dynlib_dlsym(-1, h, "sceKernelIsCronos"));
    }
    OUT("sceKernelIsCronos=%d\n", cronos ? cronos() : -1);
    // libSceAudioOut's own imports, which the loader leaves open in a payload: its first call over IPC would end the process.
    for (const char *name : {"libSceIpmi.sprx", "libSceMbus.sprx", "libSceRegMgr.sprx", "libSceUserService.sprx", "libSceAvSetting.sprx"}) {
        uint32_t h = 0;
        if (kernel_dynlib_handle(-1, name, &h) == 0 && h) continue;
        char path[96];
        int result = -1;
        std::snprintf(path, sizeof path, "/system/common/lib/%s", name);
        const int rc = load ? load(path, 0, nullptr, 0, nullptr, &result) : -1;
        OUT("load %s rc=%#x\n", name, static_cast<unsigned>(rc));
    }
    uint32_t audio = 0;
    if (kernel_dynlib_handle(-1, "libSceAudioOut.sprx", &audio) || !audio) {
        int result = -1;
        const int rc = load ? load("/system/common/lib/libSceAudioOut.sprx", 0, nullptr, 0, nullptr, &result) : -1;
        OUT("load libSceAudioOut rc=%#x\n", rc);
        if (kernel_dynlib_handle(-1, "libSceAudioOut.sprx", &audio)) audio = 0;
    }
    const auto map = audio ? reinterpret_cast<map_fn>(kernel_dynlib_resolve(-1, audio, "cYDvFPDrl6g")) : nullptr;
    const auto unmap = audio ? reinterpret_cast<unmap_fn>(kernel_dynlib_resolve(-1, audio, "g-JTbmmuf7M")) : nullptr;
    OUT("map=%d unmap=%d\n", map != nullptr, unmap != nullptr);
    if (!map || !unmap) return 1;

    library_base = static_cast<uint64_t>(kernel_dynlib_mapbase_addr(-1, audio));
    OUT("map at +%#llx unmap at +%#llx\n", static_cast<unsigned long long>(reinterpret_cast<uint64_t>(map) - library_base),
        static_cast<unsigned long long>(reinterpret_cast<uint64_t>(unmap) - library_base));
    struct sigaction action {};
    action.sa_sigaction = on_fault;
    action.sa_flags = SA_SIGINFO;
    for (const int number : {SIGSEGV, SIGBUS, SIGILL, SIGFPE, SIGABRT, SIGSYS}) sigaction(number, &action, nullptr);

    Ring rings[speaker + 1];
    for (int id = 0; id <= speaker; ++id) {
        void *address = nullptr;
        size_t size = 0;
        const int rc = map(static_cast<uint32_t>(id), &address, &size);
        if (rc < 0 || !address || address == reinterpret_cast<void *>(-1)) {
            OUT("ring %d map rc=%#x\n", id, static_cast<unsigned>(rc));
            continue;
        }
        Ring &r = rings[id];
        r.base = static_cast<const volatile uint8_t *>(address);
        r.size = size;
        const auto *w = reinterpret_cast<const volatile uint32_t *>(r.base);
        const uint64_t c = counters(r);
        r.at = static_cast<uint32_t>(c >> 32);
        OUT("ring %d map rc=%#x size=%#zx words=%#x %#x time=%#x at=%#x\n", id, static_cast<unsigned>(rc), size, w[0], w[1],
            static_cast<uint32_t>(c), r.at);
    }

    FILE *dump = rings[speaker].base ? std::fopen("/data/prosperosunshine/padspk_probe.bin", "wb") : nullptr;
    size_t dumped = 0;
    const auto start = std::chrono::steady_clock::now();
    for (int second = 1; second <= seconds; ++second) {
        while (std::chrono::steady_clock::now() - start < std::chrono::seconds(second)) {
            for (int id = 0; id <= speaker; ++id) {
                Ring &r = rings[id];
                if (!r.base) continue;
                const uint64_t c = counters(r);
                const auto at = static_cast<uint32_t>(c >> 32);
                if (at == r.at || at >= r.size) continue;
                const size_t end = std::min<size_t>(r.size, *reinterpret_cast<const volatile uint32_t *>(r.base));
                for (size_t p = r.at; p != at;) {
                    if (p + 4 > end) {
                        p = 16;
                        if (at < 16) break;
                        continue;
                    }
                    const uint32_t word = *reinterpret_cast<const volatile uint32_t *>(r.base + p);
                    float value;
                    std::memcpy(&value, &word, 4);
                    if (std::isfinite(value) && std::fabs(value) > 1e-4f && std::fabs(value) <= 4.0f) {
                        ++r.sound;
                        r.peak = std::max(r.peak, std::fabs(value));
                    }
                    if (id == speaker && dump && dumped < 4u << 20) dumped += std::fwrite(&word, 1, 4, dump);
                    p += 4;
                    r.moved += 4;
                }
                r.at = at;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(2));
        }
        for (int id = 0; id <= speaker; ++id) {
            Ring &r = rings[id];
            if (r.base && r.moved)
                OUT("%3d s ring %d bytes=%llu sound=%llu peak=%.4f\n", second, id, static_cast<unsigned long long>(r.moved),
                    static_cast<unsigned long long>(r.sound), static_cast<double>(r.peak));
            r.moved = r.sound = 0;
            r.peak = 0;
        }
    }
    if (dump) std::fclose(dump);
    for (Ring &r : rings)
        if (r.base) unmap(const_cast<uint8_t *>(r.base), r.size);
    OUT("done\n");
    if (report) std::fclose(report);
    return 0;
}
