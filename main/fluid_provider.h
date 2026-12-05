#pragma once
#include "esp_err.h"
esp_err_t shu1_fluid_start(void);
void shu1_fluid_suspend_until_restart(void);
// Cold maintenance reservation required. Empty token disables pairing.
esp_err_t shu1_fluid_pair(const char *token);
