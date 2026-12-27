/*
 * SnapHeater U1
 * Copyright (c) 2026 Damian Borkowski
 * SPDX-License-Identifier: MIT
 */

#pragma once

#include "esp_err.h"
#include <stdint.h>
#include <stdbool.h>

#ifdef __cplusplus
extern "C" {
#endif

esp_err_t shu1_safety_start(void);
// Wake the sole output-writing control task after a cross-task stop/latch request.
void shu1_safety_wake(void);
// Wait until the safety task has armed the task watchdog and completed one
// fail-closed control iteration. OTA images must not be accepted before this.
esp_err_t shu1_safety_wait_healthy(uint32_t timeout_ms);
bool shu1_safety_wait_diagnostics(uint32_t timeout_ms);
bool shu1_safety_healthy(void);
bool shu1_safety_boot_verified(void);
void shu1_safety_set_boot_verified(bool ok);

#ifdef __cplusplus
}
#endif
