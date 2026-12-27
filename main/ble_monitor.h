#pragma once
#include "esp_err.h"
#include <stdint.h>
typedef struct { unsigned count; int rssi; unsigned type; char name[24]; } ble_snapshot_t;
esp_err_t monitor_ble_init(void);
void monitor_ble_snapshot(ble_snapshot_t *out);
