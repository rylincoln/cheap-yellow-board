/* Sizing a photo for its place on the panel. The decoder divides each side
   by 2^shift, shift 0 to 3; the result is then resampled to just cover the
   place, so LVGL draws it without scaling. */
#pragma once

#include <stdint.h>

/* The largest shift whose output covers min_w x min_h, or falls short by no
   more than a sixteenth each way; 0 for a photo smaller than that. */
int jpeg_scale_shift(int width, int height, int min_w, int min_h);
/* A side of size after the decoder's shift: rounded down, as tjpgd does. */
int jpeg_scaled(int size, int shift);
/* The size that covers min_w x min_h with width x height's shape: one side
   equals its minimum, the other is at least its own. */
void jpeg_cover_size(int width, int height, int min_w, int min_h, int *out_w, int *out_h);
/* Bilinear resample of an RGB565 image, rows packed, to out_w x out_h. */
void rgb565_resample(const uint16_t *source, int width, int height, uint16_t *out, int out_w,
                     int out_h);
