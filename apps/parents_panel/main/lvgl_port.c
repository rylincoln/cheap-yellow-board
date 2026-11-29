#include "lvgl_port.h"

#include "cyd_display.h"
#include "cyd_display_rgb.h"
#include "cyd_update.h"
#include "esp_attr.h"
#include "esp_lcd_panel_rgb.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/semphr.h"
#include "lvgl.h"
#include "ui.h"

#define WIDTH 480
#define HEIGHT 272
#define TASK_STACK (12 * 1024)
#define TASK_PRIORITY 4
#define MAX_SLEEP_MS 20
/* A frame takes about 21 ms; give up waiting for a swap after a few. */
#define SWAP_TIMEOUT_MS 100

static const char *TAG = "lvgl_port";
static SemaphoreHandle_t lock;
static SemaphoreHandle_t swapped;
static volatile bool want_swap;
static TaskHandle_t task;
static uint32_t lend_bit;
static volatile bool drawn;
static const uint16_t *shown;

/* At the start of each frame the panel driver has just picked up the
   frame buffer it was last given. The first frame start after a swap means
   the old buffer is free to draw in. */
static IRAM_ATTR bool frame_started(esp_lcd_panel_handle_t panel,
                                    const esp_lcd_rgb_panel_event_data_t *event, void *context)
{
    (void)panel;
    (void)event;
    (void)context;
    BaseType_t woken = pdFALSE;
    if (want_swap) {
        want_swap = false;
        xSemaphoreGiveFromISR(swapped, &woken);
    }
    return woken == pdTRUE;
}

/* Direct mode: LVGL has drawn the changed areas into the buffer off screen.
   Only the last area of a refresh swaps. */
static void flush(lv_display_t *display, const lv_area_t *area, uint8_t *pixels)
{
    (void)area;
    if (lv_display_flush_is_last(display)) {
        esp_lcd_panel_draw_bitmap(cyd_rgb_panel(), 0, 0, WIDTH, HEIGHT, pixels);
        want_swap = true;
        if (xSemaphoreTake(swapped, pdMS_TO_TICKS(SWAP_TIMEOUT_MS)) != pdTRUE) {
            want_swap = false;
            ESP_LOGW(TAG, "No frame start within %d ms of a swap", SWAP_TIMEOUT_MS);
        }
        shown = (const uint16_t *)pixels;
        drawn = true;
    }
    lv_display_flush_ready(display);
}

static void read_touch(lv_indev_t *indev, lv_indev_data_t *data)
{
    (void)indev;
    cyd_touch_point_t point;
    if (cyd_touch_read(&point)) {
        data->point.x = point.x;
        data->point.y = point.y;
        data->state = LV_INDEV_STATE_PRESSED;
    } else {
        data->state = LV_INDEV_STATE_RELEASED;
    }
}

static uint32_t tick_ms(void)
{
    return (uint32_t)(esp_timer_get_time() / 1000);
}

static void run(void *argument)
{
    (void)argument;
    uint32_t sleep_ms = MAX_SLEEP_MS;
    bool interruptible = false;
    while (true) {
        uint32_t events = 0;
        xTaskNotifyWait(0, UINT32_MAX, &events, pdMS_TO_TICKS(sleep_ms));
        if ((events & lend_bit) && cyd_update_lend_screen()) {
            /* The UPDATING screen drew over the frame on show: draw it all. */
            lvgl_port_lock();
            lv_obj_invalidate(lv_screen_active());
            lvgl_port_unlock();
        }
        lvgl_port_lock();
        ui_tick(esp_timer_get_time() / 1000);
        sleep_ms = lv_timer_handler();
        bool now_interruptible = ui_interruptible();
        lvgl_port_unlock();
        if (now_interruptible != interruptible) {
            interruptible = now_interruptible;
            cyd_update_set_interruptible(interruptible);
        }
        if (sleep_ms > MAX_SLEEP_MS) {
            sleep_ms = MAX_SLEEP_MS;
        } else if (sleep_ms == 0) {
            sleep_ms = 1;
        }
    }
}

esp_err_t lvgl_port_start(uint32_t bit, void (*build)(void))
{
    lend_bit = bit;
    lock = xSemaphoreCreateRecursiveMutex();
    swapped = xSemaphoreCreateBinary();
    if (lock == NULL || swapped == NULL) {
        return ESP_ERR_NO_MEM;
    }
    esp_err_t result = cyd_touch_init();
    if (result != ESP_OK) {
        return result;
    }

    lv_init();
    lv_tick_set_cb(tick_ms);
    void *fb0, *fb1;
    cyd_rgb_frame_buffers(&fb0, &fb1);
    lv_display_t *display = lv_display_create(WIDTH, HEIGHT);
    lv_display_set_color_format(display, LV_COLOR_FORMAT_RGB565);
    /* The panel shows fb0 now, so LVGL's first frame goes into fb1. */
    lv_display_set_buffers(display, fb1, fb0, WIDTH * HEIGHT * 2, LV_DISPLAY_RENDER_MODE_DIRECT);
    lv_display_set_flush_cb(display, flush);
    shown = fb0;
    lv_indev_t *pointer = lv_indev_create();
    lv_indev_set_type(pointer, LV_INDEV_TYPE_POINTER);
    lv_indev_set_read_cb(pointer, read_touch);

    const esp_lcd_rgb_panel_event_callbacks_t callbacks = {
        .on_frame_buf_complete = frame_started,
    };
    result = esp_lcd_rgb_panel_register_event_callbacks(cyd_rgb_panel(), &callbacks, NULL);
    if (result != ESP_OK) {
        return result;
    }
    build();
    if (xTaskCreatePinnedToCore(run, "lvgl", TASK_STACK, NULL, TASK_PRIORITY, &task, 1) !=
        pdPASS) {
        return ESP_ERR_NO_MEM;
    }
    return ESP_OK;
}

TaskHandle_t lvgl_port_task(void)
{
    return task;
}

void lvgl_port_lock(void)
{
    xSemaphoreTakeRecursive(lock, portMAX_DELAY);
}

void lvgl_port_unlock(void)
{
    xSemaphoreGiveRecursive(lock);
}

bool lvgl_port_drawn(void)
{
    return drawn;
}

const uint16_t *lvgl_port_shown_frame(void)
{
    return shown;
}
