#pragma once
#include <stdbool.h>
#include "esp_err.h"
esp_err_t wifi_init(void);
bool wifi_is_connected(void);
esp_err_t wifi_connect(const char *ssid,const char *password);
