#pragma once
#include "esp_err.h"
typedef void (*monitor_status_fn)(char *buffer, unsigned size);
esp_err_t monitor_web_start(const char *token, monitor_status_fn status);
