#pragma once
#include <stdbool.h>
#include "esp_err.h"
/* Frame transactions serialize drawing and complete page transfers.
   Only the caller that acquired a frame may draw and end it. */
esp_err_t display_init(void);
bool display_begin_frame(void);
void display_text(int x,int y,const char *s,bool invert);
void display_rect(int x,int y,int width,int height,bool fill,bool on);
esp_err_t display_end_frame(void);
