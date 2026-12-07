// SPDX-License-Identifier: GPL-3.0-only
// The console's power state from the system's own event flags (what they mean: src/control/power_state.hpp).
#pragma once

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// Reads both flags without waiting. 0 with *state and *status set, -1 when the system has no such flags or a poll
// failed. Opens the flags at the first call and keeps them: they belong to the system and outlive the host.
int ps_power_read(uint16_t *state, uint64_t *status);

#ifdef __cplusplus
}
#endif
