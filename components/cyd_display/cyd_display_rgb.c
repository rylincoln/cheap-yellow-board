/* cyd_display for the ESP32-4827S043C: an ESP32-S3 driving a 4.3" 480x272
   panel over a 16-bit parallel RGB bus, with a GT911 capacitive touch
   controller on I2C. Wiring from the community board definition
   (rzeldent/platformio-espressif32-sunton, esp32-4827S043C.json), confirmed
   on the board.

   The panel scans one of two PSRAM frame buffers continuously. The drawing
   calls here copy into the one on screen, through esp_lcd_panel_draw_bitmap,
   a strip of rows at a time. */
#include "cyd_display.h"
#include "cyd_display_rgb.h"

#include <string.h>

#include "cyd_font.h"
#include "driver/gpio.h"
#include "driver/i2c_master.h"
#include "driver/ledc.h"
#include "esp_check.h"
#include "esp_heap_caps.h"
#include "esp_lcd_panel_rgb.h"
#include "esp_log.h"
#include "freertos/task.h"
#include "gt911.h"
#include "nvs.h"
#include "nvs_flash.h"

#define LCD_WIDTH 480
#define LCD_HEIGHT 272
#define LCD_PCLK_HZ (8 * 1000 * 1000)
/* The driver needs the frame to be a whole number of bounce buffers, and an
   even number: when it restarts the pixel DMA in vertical blanking it resumes
   from the first of its two buffers, which holds the frame's first lines only
   when the count is even. With an odd count every other frame starts a buffer
   late and the picture jumps up and down. 272 / 8 = 34. */
#define LCD_BOUNCE_LINES 8
_Static_assert(LCD_HEIGHT % (2 * LCD_BOUNCE_LINES) == 0,
               "a frame must be an even number of bounce buffers");

#define FONT_SCALE 3
/* Ten 24-pixel text rows fill 240 of the 272 lines; centre them. */
#define TEXT_TOP ((LCD_HEIGHT - CYD_TEXT_ROWS * 8 * FONT_SCALE) / 2)
#define STRIP_ROWS (8 * FONT_SCALE)

#define PIN_HSYNC GPIO_NUM_39
#define PIN_VSYNC GPIO_NUM_41
#define PIN_DE GPIO_NUM_40
#define PIN_PCLK GPIO_NUM_42
#define PIN_BACKLIGHT GPIO_NUM_2

#define TOUCH_PORT I2C_NUM_0
#define PIN_TOUCH_SDA GPIO_NUM_19
#define PIN_TOUCH_SCL GPIO_NUM_20
#define PIN_TOUCH_RESET GPIO_NUM_38
#define PIN_TOUCH_INT GPIO_NUM_18
#define TOUCH_DEBOUNCE_MS 250
#define TOUCH_POLL_MS 20

#define BACKLIGHT_SPEED_MODE LEDC_LOW_SPEED_MODE
#define BACKLIGHT_TIMER LEDC_TIMER_0
#define BACKLIGHT_CHANNEL LEDC_CHANNEL_0
#define BACKLIGHT_RESOLUTION LEDC_TIMER_10_BIT
#define BACKLIGHT_MAX_DUTY ((1 << 10) - 1)
#define BACKLIGHT_FREQUENCY_HZ 5000

_Static_assert(CYD_GLYPH_UP == CYD_FONT_GLYPH_UP && CYD_GLYPH_DOWN == CYD_FONT_GLYPH_DOWN &&
                   CYD_GLYPH_BACKSPACE == CYD_FONT_GLYPH_BACKSPACE,
               "cyd_display.h and cyd_font.h name the same glyphs");
_Static_assert(LCD_WIDTH / (6 * FONT_SCALE) <= CYD_TEXT_MAX_COLUMNS, "text columns fit");

static const char *TAG = "cyd_display";
static esp_lcd_panel_handle_t panel;
static void *frame_buffers[2];
static uint16_t *strip; /* LCD_WIDTH x STRIP_ROWS, for the drawing calls */
static int brightness = CYD_BRIGHTNESS_MAX;
static bool touch_ready;
static QueueHandle_t touch_queue;

int cyd_lcd_width(void)
{
    return LCD_WIDTH;
}

int cyd_lcd_height(void)
{
    return LCD_HEIGHT;
}

int cyd_font_scale(void)
{
    return FONT_SCALE;
}

const char *cyd_board_name(void)
{
    return "ESP32-4827S043C 4.3\" RGB 480x272";
}

esp_lcd_panel_handle_t cyd_rgb_panel(void)
{
    return panel;
}

void cyd_rgb_frame_buffers(void **fb0, void **fb1)
{
    *fb0 = frame_buffers[0];
    *fb1 = frame_buffers[1];
}

static bool inside_display(int x, int y, int width, int height)
{
    return x >= 0 && y >= 0 && width > 0 && height > 0 && x + width <= LCD_WIDTH &&
           y + height <= LCD_HEIGHT;
}

esp_err_t cyd_fill_rect(int x, int y, int width, int height, uint16_t color)
{
    ESP_RETURN_ON_FALSE(inside_display(x, y, width, height), ESP_ERR_INVALID_ARG, TAG,
                        "rectangle outside display");
    for (int i = 0; i < width * STRIP_ROWS; ++i) {
        strip[i] = color;
    }
    for (int top = 0; top < height; top += STRIP_ROWS) {
        int rows = height - top < STRIP_ROWS ? height - top : STRIP_ROWS;
        ESP_RETURN_ON_ERROR(
            esp_lcd_panel_draw_bitmap(panel, x, y + top, x + width, y + top + rows, strip), TAG,
            "fill");
    }
    return ESP_OK;
}

esp_err_t cyd_draw_pattern(int x, int y, int width, int height, cyd_pixel_fn pixel,
                           void *context)
{
    ESP_RETURN_ON_FALSE(inside_display(x, y, width, height), ESP_ERR_INVALID_ARG, TAG,
                        "pattern outside display");
    for (int top = 0; top < height; top += STRIP_ROWS) {
        int rows = height - top < STRIP_ROWS ? height - top : STRIP_ROWS;
        for (int row = 0; row < rows; ++row) {
            for (int column = 0; column < width; ++column) {
                strip[row * width + column] = pixel(x + column, y + top + row, context);
            }
        }
        ESP_RETURN_ON_ERROR(
            esp_lcd_panel_draw_bitmap(panel, x, y + top, x + width, y + top + rows, strip), TAG,
            "pattern");
    }
    return ESP_OK;
}

esp_err_t cyd_draw_bitmap(int x, int y, int width, int height, const uint16_t *pixels)
{
    ESP_RETURN_ON_FALSE(inside_display(x, y, width, height), ESP_ERR_INVALID_ARG, TAG,
                        "bitmap outside display");
    return esp_lcd_panel_draw_bitmap(panel, x, y, x + width, y + height, pixels);
}

esp_err_t cyd_draw_cells(int row, const char *text, const uint16_t *foreground,
                         const uint16_t *background)
{
    ESP_RETURN_ON_FALSE(row >= 0 && row < CYD_TEXT_ROWS, ESP_ERR_INVALID_ARG, TAG,
                        "text row outside display");
    cyd_font_render_cells(strip, LCD_WIDTH, FONT_SCALE, CYD_TEXT_COLUMNS, text, foreground,
                          background);
    int top = TEXT_TOP + row * STRIP_ROWS;
    return esp_lcd_panel_draw_bitmap(panel, 0, top, LCD_WIDTH, top + STRIP_ROWS, strip);
}

esp_err_t cyd_text_row(int row, uint16_t foreground, uint16_t background, const char *text)
{
    uint16_t foregrounds[CYD_TEXT_MAX_COLUMNS];
    uint16_t backgrounds[CYD_TEXT_MAX_COLUMNS];
    for (int i = 0; i < CYD_TEXT_MAX_COLUMNS; ++i) {
        foregrounds[i] = foreground;
        backgrounds[i] = background;
    }
    return cyd_draw_cells(row, text, foregrounds, backgrounds);
}

esp_err_t cyd_set_brightness(int percent)
{
    if (percent < CYD_BRIGHTNESS_MIN) {
        percent = CYD_BRIGHTNESS_MIN;
    }
    if (percent > CYD_BRIGHTNESS_MAX) {
        percent = CYD_BRIGHTNESS_MAX;
    }
    brightness = percent;
    return cyd_set_backlight_level(percent);
}

esp_err_t cyd_set_backlight_level(int percent)
{
    if (percent < 0) {
        percent = 0;
    }
    if (percent > 100) {
        percent = 100;
    }
    ESP_RETURN_ON_ERROR(ledc_set_duty(BACKLIGHT_SPEED_MODE, BACKLIGHT_CHANNEL,
                                      (uint32_t)percent * BACKLIGHT_MAX_DUTY / 100),
                        TAG, "set backlight duty");
    return ledc_update_duty(BACKLIGHT_SPEED_MODE, BACKLIGHT_CHANNEL);
}

int cyd_get_brightness(void)
{
    return brightness;
}

/* The level the launcher's or the app's settings saved, or full. */
static int saved_brightness(void)
{
    nvs_handle_t nvs;
    uint8_t percent = CYD_BRIGHTNESS_MAX;
    if (nvs_flash_init() == ESP_OK &&
        nvs_open(CYD_CONFIG_NAMESPACE, NVS_READONLY, &nvs) == ESP_OK) {
        nvs_get_u8(nvs, CYD_CONFIG_BRIGHTNESS, &percent);
        nvs_close(nvs);
    }
    return percent;
}

static esp_err_t backlight_init(void)
{
    ledc_timer_config_t timer = {
        .speed_mode = BACKLIGHT_SPEED_MODE,
        .duty_resolution = BACKLIGHT_RESOLUTION,
        .timer_num = BACKLIGHT_TIMER,
        .freq_hz = BACKLIGHT_FREQUENCY_HZ,
        .clk_cfg = LEDC_AUTO_CLK,
    };
    ESP_RETURN_ON_ERROR(ledc_timer_config(&timer), TAG, "configure backlight timer");
    ledc_channel_config_t channel = {
        .gpio_num = PIN_BACKLIGHT,
        .speed_mode = BACKLIGHT_SPEED_MODE,
        .channel = BACKLIGHT_CHANNEL,
        .timer_sel = BACKLIGHT_TIMER,
        .duty = 0,
    };
    return ledc_channel_config(&channel);
}

esp_err_t cyd_display_init(void)
{
    esp_lcd_rgb_panel_config_t config = {
        .clk_src = LCD_CLK_SRC_DEFAULT,
        .timings =
            {
                .pclk_hz = LCD_PCLK_HZ,
                .h_res = LCD_WIDTH,
                .v_res = LCD_HEIGHT,
                .hsync_pulse_width = 4,
                .hsync_back_porch = 43,
                .hsync_front_porch = 8,
                .vsync_pulse_width = 4,
                .vsync_back_porch = 12,
                .vsync_front_porch = 8,
                .flags =
                    {
                        .hsync_idle_low = 1,
                        .vsync_idle_low = 1,
                        .pclk_active_neg = 1,
                    },
            },
        .data_width = 16,
        .in_color_format = LCD_COLOR_FMT_RGB565,
        .num_fbs = 2,
        .bounce_buffer_size_px = LCD_WIDTH * LCD_BOUNCE_LINES,
        .hsync_gpio_num = PIN_HSYNC,
        .vsync_gpio_num = PIN_VSYNC,
        .de_gpio_num = PIN_DE,
        .pclk_gpio_num = PIN_PCLK,
        .disp_gpio_num = GPIO_NUM_NC,
        /* data 0-4 blue, 5-10 green, 11-15 red */
        .data_gpio_nums = {8, 3, 46, 9, 1, 5, 6, 7, 15, 16, 4, 45, 48, 47, 21, 14},
        .flags = {.fb_in_psram = 1},
    };
    ESP_RETURN_ON_ERROR(esp_lcd_new_rgb_panel(&config, &panel), TAG, "create RGB panel");
    ESP_RETURN_ON_ERROR(esp_lcd_panel_reset(panel), TAG, "reset panel");
    ESP_RETURN_ON_ERROR(esp_lcd_panel_init(panel), TAG, "start panel");
    ESP_RETURN_ON_ERROR(esp_lcd_rgb_panel_get_frame_buffer(panel, 2, &frame_buffers[0],
                                                           &frame_buffers[1]),
                        TAG, "get frame buffers");
    memset(frame_buffers[0], 0, LCD_WIDTH * LCD_HEIGHT * 2);
    memset(frame_buffers[1], 0, LCD_WIDTH * LCD_HEIGHT * 2);

    strip = heap_caps_malloc(LCD_WIDTH * STRIP_ROWS * sizeof(uint16_t), MALLOC_CAP_SPIRAM);
    ESP_RETURN_ON_FALSE(strip != NULL, ESP_ERR_NO_MEM, TAG, "allocate drawing strip");

    ESP_RETURN_ON_ERROR(backlight_init(), TAG, "initialize backlight");
    ESP_LOGI(TAG, "Board: %s", cyd_board_name());
    return cyd_set_brightness(saved_brightness());
}

/* Capacitive: the controller reports panel pixels, so the calibration calls
   only keep the shared API whole. */
void cyd_touch_default_calibration(cyd_touch_calibration_t *calibration)
{
    *calibration = (cyd_touch_calibration_t){.xa = 1, .yb = 1};
}

void cyd_touch_set_calibration(const cyd_touch_calibration_t *calibration)
{
    (void)calibration;
}

esp_err_t cyd_touch_save_calibration(const cyd_touch_calibration_t *calibration)
{
    (void)calibration;
    return ESP_OK;
}

static int16_t clamp(int value, int limit)
{
    return (int16_t)(value < 0 ? 0 : value > limit - 1 ? limit - 1 : value);
}

void cyd_touch_map(const cyd_touch_calibration_t *calibration, uint16_t raw_x, uint16_t raw_y,
                   int16_t *x, int16_t *y)
{
    (void)calibration;
    *x = clamp(raw_x, LCD_WIDTH);
    *y = clamp(raw_y, LCD_HEIGHT);
}

esp_err_t cyd_touch_init(void)
{
    if (touch_ready) {
        return ESP_OK;
    }
    i2c_master_bus_config_t bus_config = {
        .i2c_port = TOUCH_PORT,
        .sda_io_num = PIN_TOUCH_SDA,
        .scl_io_num = PIN_TOUCH_SCL,
        .clk_source = I2C_CLK_SRC_DEFAULT,
        .glitch_ignore_cnt = 7,
        .flags.enable_internal_pullup = true,
    };
    i2c_master_bus_handle_t bus;
    ESP_RETURN_ON_ERROR(i2c_new_master_bus(&bus_config, &bus), TAG, "create touch I2C bus");
    ESP_RETURN_ON_ERROR(gt911_init(bus, PIN_TOUCH_RESET, PIN_TOUCH_INT), TAG,
                        "start touch controller");
    touch_ready = true;
    return ESP_OK;
}

bool cyd_touch_read(cyd_touch_point_t *point)
{
    int16_t x;
    int16_t y;
    if (!touch_ready || !gt911_read(&x, &y)) {
        return false;
    }
    point->raw_x = (uint16_t)(x < 0 ? 0 : x);
    point->raw_y = (uint16_t)(y < 0 ? 0 : y);
    cyd_touch_map(NULL, point->raw_x, point->raw_y, &point->x, &point->y);
    return true;
}

static void touchscreen_task(void *argument)
{
    (void)argument;
    bool was_pressed = false;
    TickType_t last_tap = 0;
    while (true) {
        cyd_touch_point_t point;
        bool pressed = cyd_touch_read(&point);
        if (pressed && !was_pressed &&
            xTaskGetTickCount() - last_tap >= pdMS_TO_TICKS(TOUCH_DEBOUNCE_MS)) {
            ESP_LOGI(TAG, "Tap at %d,%d", point.x, point.y);
            xQueueSend(touch_queue, &point, 0);
            last_tap = xTaskGetTickCount();
        }
        was_pressed = pressed;
        vTaskDelay(pdMS_TO_TICKS(TOUCH_POLL_MS));
    }
}

esp_err_t cyd_touch_start(QueueHandle_t *queue)
{
    touch_queue = xQueueCreate(4, sizeof(cyd_touch_point_t));
    ESP_RETURN_ON_FALSE(touch_queue != NULL, ESP_ERR_NO_MEM, TAG, "create touch queue");
    ESP_RETURN_ON_ERROR(cyd_touch_init(), TAG, "initialize touchscreen");
    ESP_RETURN_ON_FALSE(xTaskCreate(touchscreen_task, "touchscreen", 3072, NULL, 5, NULL) ==
                            pdPASS,
                        ESP_ERR_NO_MEM, TAG, "create touchscreen task");
    *queue = touch_queue;
    return ESP_OK;
}
