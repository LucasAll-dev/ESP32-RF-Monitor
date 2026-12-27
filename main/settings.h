#pragma once
#include <stdint.h>
#include "esp_err.h"
typedef struct { uint8_t mode, boot_bios; } monitor_settings_t;
void settings_load(void);
monitor_settings_t settings_snapshot(void);
esp_err_t settings_save(monitor_settings_t value);
