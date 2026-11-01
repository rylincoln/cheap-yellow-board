/* JPEG photos for the UI, decoded with the ESP32-S3 ROM's tjpgd. */
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include "esp_err.h"
#include "lvgl.h"

/* Decodes jpeg into an RGB565 image that just covers max_w x max_h: one side
   equals its maximum and the other spills over, for the UI to crop, so LVGL
   draws it without scaling. The pixels are in PSRAM. Frees out's previous
   pixels first, so out must not be on screen; on failure out is left empty.
   stop, if not NULL, is asked as the decode goes: true ends it with
   ESP_ERR_INVALID_STATE. */
esp_err_t jpeg_decode_rgb565(const uint8_t *jpeg, size_t length, int max_w, int max_h,
                             bool (*stop)(void), lv_image_dsc_t *out);
void jpeg_image_free(lv_image_dsc_t *image);
