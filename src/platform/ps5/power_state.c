// SPDX-License-Identifier: GPL-3.0-only
#include "power_state.h"

#include <pthread.h>

// libkernel. The handle is a pointer of the kernel library's, kept as one here.
int sceKernelOpenEventFlag(intptr_t *, const char *);
int sceKernelPollEventFlag(intptr_t, uint64_t, uint32_t, uint64_t *);

// A poll whose pattern matches no bit: the flag is there and holds none of them.
#define PS_EVF_NO_MATCH 0x80020010u

int ps_power_read(uint16_t *state, uint64_t *status)
{
    static pthread_mutex_t mutex = PTHREAD_MUTEX_INITIALIZER;
    static intptr_t info_flag, status_flag;
    static int tried = 0, opened = 0;
    pthread_mutex_lock(&mutex);
    if (!tried) {
        tried = 1;
        opened = sceKernelOpenEventFlag(&info_flag, "SceSystemStateMgrInfo") == 0 &&
                 sceKernelOpenEventFlag(&status_flag, "SceSystemStateMgrStatus") == 0;
    }
    const int ready = opened;
    const intptr_t info = info_flag, stat = status_flag;
    pthread_mutex_unlock(&mutex);
    if (!ready) return -1;

    // Any bit, as a poll (SCE_KERNEL_EVF_WAITMODE_OR without clearing).
    uint64_t info_bits = 0, status_bits = 0;
    if (sceKernelPollEventFlag(info, ~(uint64_t)0, 0x02, &info_bits) != 0) return -1;
    const int rc = sceKernelPollEventFlag(stat, ~(uint64_t)0, 0x02, &status_bits);
    if ((uint32_t)rc == PS_EVF_NO_MATCH) status_bits = 0;
    else if (rc != 0) return -1;
    *state = (uint16_t)info_bits;
    *status = status_bits;
    return 0;
}
