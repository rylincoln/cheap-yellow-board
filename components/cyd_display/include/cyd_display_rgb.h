#pragma once

/* ESP32-S3 builds only: the 4.3" board's RGB panel, for a UI library such as
   LVGL that draws straight into the panel's frame buffers. Everything else
   goes through cyd_display.h. */

#include "esp_lcd_panel_ops.h"

/* The panel cyd_display_init created; NULL before. */
esp_lcd_panel_handle_t cyd_rgb_panel(void);

/* The panel's two 480x272 RGB565 frame buffers, in PSRAM. Handing either to
   esp_lcd_panel_draw_bitmap shows it from the next frame. */
void cyd_rgb_frame_buffers(void **fb0, void **fb1);
