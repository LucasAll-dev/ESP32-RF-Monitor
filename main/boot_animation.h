#pragma once
#include <stdbool.h>
typedef struct {
 bool oled, input, adc, nvs, wifi, ble, rf, web;
 bool web_enabled;
} boot_components_t;
/** Start a visual sequence after service initialization. */
void boot_animation_start(const boot_components_t *components, bool enabled);
/** Advance the state. SELECT skips the final screen once it is reached. */
bool boot_animation_active(bool select_pressed);
/** Draw into an acquired display frame. */
void boot_animation_draw(void);
