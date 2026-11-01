#include "jpeg_decode.h"

#include <string.h>

#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "jpeg_scale.h"
#include "rom/tjpgd.h"

/* The ROM decoder's work area for its tables and one MCU. */
#define WORK_SIZE 3100
/* A long decode lets the idle task run this often, so the watchdog (5 s)
   stays fed: a camera frame takes seconds. Each pause costs a tick (10 ms),
   so not much more often. */
#define YIELD_US 250000

static const char *TAG = "jpeg_decode";

typedef struct {
    const uint8_t *jpeg;
    size_t length, offset;
    uint16_t *pixels; /* the decoder's output, width x height */
    bool (*stop)(void);
    bool stopped;
    int64_t last_yield;
    int width, height;
} decode_t;

static UINT input(JDEC *decoder, BYTE *buffer, UINT wanted)
{
    decode_t *d = decoder->device;
    if (d->stop != NULL && d->stop()) {
        d->stopped = true;
        return 0; /* the decoder gives up for want of input */
    }
    int64_t now = esp_timer_get_time();
    if (now - d->last_yield > YIELD_US) {
        vTaskDelay(1);
        d->last_yield = esp_timer_get_time();
    }
    size_t left = d->length - d->offset;
    size_t count = wanted < left ? wanted : left;
    if (buffer != NULL) {
        memcpy(buffer, d->jpeg + d->offset, count);
    }
    d->offset += count;
    return (UINT)count;
}

/* One block of RGB888 from the decoder, into the RGB565 image. */
static UINT output(JDEC *decoder, void *block, JRECT *rect)
{
    decode_t *d = decoder->device;
    const uint8_t *rgb = block;
    for (int y = rect->top; y <= rect->bottom; y++) {
        for (int x = rect->left; x <= rect->right; x++, rgb += 3) {
            if (x < d->width && y < d->height) {
                d->pixels[(size_t)y * d->width + x] =
                    (uint16_t)(((rgb[0] & 0xF8) << 8) | ((rgb[1] & 0xFC) << 3) | (rgb[2] >> 3));
            }
        }
    }
    return 1;
}

void jpeg_image_free(lv_image_dsc_t *image)
{
    heap_caps_free((void *)image->data);
    memset(image, 0, sizeof(*image));
}

esp_err_t jpeg_decode_rgb565(const uint8_t *jpeg, size_t length, int max_w, int max_h,
                             bool (*stop)(void), lv_image_dsc_t *out)
{
    jpeg_image_free(out);
    void *work = heap_caps_malloc(WORK_SIZE, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    if (work == NULL) {
        return ESP_ERR_NO_MEM;
    }
    decode_t d = {
        .jpeg = jpeg, .length = length, .stop = stop, .last_yield = esp_timer_get_time()};
    JDEC decoder;
    JRESULT result = jd_prepare(&decoder, input, work, WORK_SIZE, &d);
    if (result != JDR_OK || decoder.width == 0 || decoder.height == 0) {
        heap_caps_free(work);
        ESP_LOGW(TAG, "Not a JPEG the decoder takes: %d", result);
        return ESP_ERR_INVALID_RESPONSE;
    }
    int shift = jpeg_scale_shift((int)decoder.width, (int)decoder.height, max_w, max_h);
    d.width = jpeg_scaled((int)decoder.width, shift);
    d.height = jpeg_scaled((int)decoder.height, shift);
    int out_w, out_h;
    jpeg_cover_size(d.width, d.height, max_w, max_h, &out_w, &out_h);
    size_t decoded_size = (size_t)d.width * d.height * 2;
    size_t out_size = (size_t)out_w * out_h * 2;
    d.pixels = heap_caps_malloc(decoded_size, MALLOC_CAP_SPIRAM);
    uint16_t *pixels = d.width == out_w && d.height == out_h
                           ? d.pixels
                           : heap_caps_malloc(out_size, MALLOC_CAP_SPIRAM);
    if (d.pixels == NULL || pixels == NULL) {
        heap_caps_free(work);
        heap_caps_free(d.pixels);
        if (pixels != d.pixels) {
            heap_caps_free(pixels);
        }
        return ESP_ERR_NO_MEM;
    }
    result = jd_decomp(&decoder, output, (BYTE)shift);
    heap_caps_free(work);
    if (result != JDR_OK) {
        heap_caps_free(d.pixels);
        if (pixels != d.pixels) {
            heap_caps_free(pixels);
        }
        if (d.stopped) {
            return ESP_ERR_INVALID_STATE;
        }
        ESP_LOGW(TAG, "Decode failed: %d", result);
        return ESP_ERR_INVALID_RESPONSE;
    }
    if (pixels != d.pixels) {
        rgb565_resample(d.pixels, d.width, d.height, pixels, out_w, out_h);
        heap_caps_free(d.pixels);
    }
    ESP_LOGI(TAG, "%ux%u at 1/%d, resampled to %dx%d", (unsigned)decoder.width,
             (unsigned)decoder.height, 1 << shift, out_w, out_h);

    out->header.magic = LV_IMAGE_HEADER_MAGIC;
    out->header.cf = LV_COLOR_FORMAT_RGB565;
    out->header.w = (uint32_t)out_w;
    out->header.h = (uint32_t)out_h;
    out->header.stride = (uint32_t)out_w * 2;
    out->data_size = (uint32_t)out_size;
    out->data = (const uint8_t *)pixels;
    return ESP_OK;
}
