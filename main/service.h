#pragma once
#include <stdbool.h>
#include "esp_err.h"
typedef enum { CMD_SCAN, CMD_BLE_START, CMD_BLE_STOP, CMD_CONNECT, CMD_MDNS, CMD_SSDP, CMD_RF_TEST, CMD_MODE, CMD_BOOT, CMD_GATEWAY, CMD_STORAGE_RETRY, CMD_RF_HISTORY, CMD_LAB_PORT, CMD_LAB_SIM, CMD_LAB_DISCOVER } service_action_t;
typedef struct { service_action_t action; unsigned value; char ssid[33]; char password[65]; } service_command_t;
/** Nonblocking submission. The service copies and later clears credentials. */
esp_err_t service_submit(const service_command_t *command);
/** Heap-allocated JSON, caller frees with cJSON_free. */
char *service_details(void);
