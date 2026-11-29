#include "screenshot.h"

#include <string.h>

#include "esp_heap_caps.h"
#include "lvgl_port.h"

#define WIDTH 480
#define HEIGHT 272
#define ROW_BYTES (WIDTH * 2)
#define HEADER_BYTES 66 /* file header, BITMAPINFOHEADER and three masks */

static void put32(uint8_t *at, uint32_t value)
{
    at[0] = (uint8_t)value;
    at[1] = (uint8_t)(value >> 8);
    at[2] = (uint8_t)(value >> 16);
    at[3] = (uint8_t)(value >> 24);
}

static esp_err_t screen_bmp(httpd_req_t *request)
{
    uint16_t *copy = heap_caps_malloc(WIDTH * HEIGHT * 2, MALLOC_CAP_SPIRAM);
    if (copy == NULL) {
        return httpd_resp_send_err(request, HTTPD_500_INTERNAL_SERVER_ERROR, "no memory");
    }
    lvgl_port_lock();
    memcpy(copy, lvgl_port_shown_frame(), WIDTH * HEIGHT * 2);
    lvgl_port_unlock();

    uint8_t header[HEADER_BYTES] = {'B', 'M'};
    put32(header + 2, HEADER_BYTES + WIDTH * HEIGHT * 2);
    put32(header + 10, HEADER_BYTES);
    put32(header + 14, 40);
    put32(header + 18, WIDTH);
    put32(header + 22, HEIGHT); /* rows run bottom up */
    header[26] = 1;             /* planes */
    header[28] = 16;            /* bits per pixel */
    put32(header + 30, 3);      /* BI_BITFIELDS */
    put32(header + 34, WIDTH * HEIGHT * 2);
    put32(header + 38, 2835); /* 72 dpi */
    put32(header + 42, 2835);
    put32(header + 54, 0xF800);
    put32(header + 58, 0x07E0);
    put32(header + 62, 0x001F);

    httpd_resp_set_type(request, "image/bmp");
    esp_err_t result = httpd_resp_send_chunk(request, (const char *)header, sizeof(header));
    for (int y = HEIGHT - 1; y >= 0 && result == ESP_OK; y--) {
        result = httpd_resp_send_chunk(request, (const char *)(copy + y * WIDTH), ROW_BYTES);
    }
    heap_caps_free(copy);
    if (result == ESP_OK) {
        result = httpd_resp_send_chunk(request, NULL, 0);
    }
    return result;
}

esp_err_t screenshot_register(httpd_handle_t server)
{
    static const httpd_uri_t uri = {
        .uri = "/screen.bmp",
        .method = HTTP_GET,
        .handler = screen_bmp,
    };
    return httpd_register_uri_handler(server, &uri);
}
