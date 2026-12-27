#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "esp_err.h"
/** Initialize the optional nRF24L01 and shared SPI bus. Never transmits. */
esp_err_t monitor_nrf_init(void);
/** Sample received-power detector on one channel. Caller owns scheduling. */
esp_err_t monitor_nrf_sample(uint8_t channel, bool *detected);
/** Receive or send one fixed application test packet on the shared radio.
 * Only the monitor task may call these functions. */
esp_err_t monitor_nrf_receive(bool *received);
esp_err_t monitor_nrf_send_test(void);
