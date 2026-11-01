#include "jpeg_scale.h"

#include <stddef.h>

int jpeg_scaled(int size, int shift)
{
    return size >> shift;
}

int jpeg_scale_shift(int width, int height, int min_w, int min_h)
{
    /* Up to a sixteenth short is fine: the resample stretches it that far. */
    int need_w = min_w - min_w / 16, need_h = min_h - min_h / 16;
    int shift = 0;
    while (shift < 3 && jpeg_scaled(width, shift + 1) >= need_w &&
           jpeg_scaled(height, shift + 1) >= need_h) {
        ++shift;
    }
    return shift;
}

void jpeg_cover_size(int width, int height, int min_w, int min_h, int *out_w, int *out_h)
{
    if (width <= 0 || height <= 0) {
        *out_w = min_w;
        *out_h = min_h;
    } else if ((int64_t)width * min_h >= (int64_t)height * min_w) {
        /* Wider than the place: the height fits, the sides spill over. */
        *out_h = min_h;
        *out_w = (int)(((int64_t)width * min_h + height / 2) / height);
        if (*out_w < min_w) {
            *out_w = min_w;
        }
    } else {
        *out_w = min_w;
        *out_h = (int)(((int64_t)height * min_w + width / 2) / width);
        if (*out_h < min_h) {
            *out_h = min_h;
        }
    }
}

/* Where output pixel i's centre falls in the source, in 1/256 pixels,
   clamped to the source's first and last pixel centres. */
static int32_t source_position(int i, int size, int out_size)
{
    int32_t position = (int32_t)(((int64_t)(2 * i + 1) * size * 256) / (2 * out_size)) - 128;
    int32_t last = (size - 1) * 256;
    return position < 0 ? 0 : position > last ? last : position;
}

void rgb565_resample(const uint16_t *source, int width, int height, uint16_t *out, int out_w,
                     int out_h)
{
    for (int y = 0; y < out_h; y++) {
        int32_t sy = source_position(y, height, out_h);
        int y0 = sy >> 8, y1 = y0 + 1 < height ? y0 + 1 : y0;
        uint32_t fy = (uint32_t)sy & 255;
        const uint16_t *row0 = source + (size_t)y0 * width;
        const uint16_t *row1 = source + (size_t)y1 * width;
        for (int x = 0; x < out_w; x++) {
            int32_t sx = source_position(x, width, out_w);
            int x0 = sx >> 8, x1 = x0 + 1 < width ? x0 + 1 : x0;
            uint32_t fx = (uint32_t)sx & 255;
            uint32_t w00 = (256 - fx) * (256 - fy), w01 = fx * (256 - fy);
            uint32_t w10 = (256 - fx) * fy, w11 = fx * fy;
            uint16_t p00 = row0[x0], p01 = row0[x1], p10 = row1[x0], p11 = row1[x1];
            uint32_t r = ((p00 >> 11) * w00 + (p01 >> 11) * w01 + (p10 >> 11) * w10 +
                          (p11 >> 11) * w11 + 32768) >> 16;
            uint32_t g = (((p00 >> 5) & 63) * w00 + ((p01 >> 5) & 63) * w01 +
                          ((p10 >> 5) & 63) * w10 + ((p11 >> 5) & 63) * w11 + 32768) >> 16;
            uint32_t b = ((p00 & 31) * w00 + (p01 & 31) * w01 + (p10 & 31) * w10 +
                          (p11 & 31) * w11 + 32768) >> 16;
            out[(size_t)y * out_w + x] = (uint16_t)((r << 11) | (g << 5) | b);
        }
    }
}
