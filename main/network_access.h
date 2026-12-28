#pragma once
#include <stdbool.h>
#include <stddef.h>
#include "esp_err.h"
typedef struct {
 char ssid[33];
 char ip[16];
 bool active;
 bool dhcp;
} access_point_info_t;
/** Start the local AP after Wi-Fi initialization. Token is never logged. */
esp_err_t access_point_start(char *token, size_t capacity);
void access_point_snapshot(access_point_info_t *out);
