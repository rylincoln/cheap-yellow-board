/* Bring-up for the 4.3" board: proves the panel's colours and timing, the
   text rows and the touch controller before the panel UI is built on them. */
#include <stdio.h>

#include "cyd_display.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "nvs_flash.h"

static const char *TAG = "shop_panel";

static void show_fill(const char *name, uint16_t color)
{
    ESP_LOGI(TAG, "Showing %s", name);
    ESP_ERROR_CHECK(cyd_fill_rect(0, 0, CYD_LCD_WIDTH, CYD_LCD_HEIGHT, color));
    vTaskDelay(pdMS_TO_TICKS(1500));
}

void app_main(void)
{
    esp_err_t result = nvs_flash_init();
    if (result == ESP_ERR_NVS_NO_FREE_PAGES || result == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        result = nvs_flash_init();
    }
    ESP_ERROR_CHECK(result);
    ESP_ERROR_CHECK(cyd_display_init());

    show_fill("red", CYD_COLOR_RED);
    show_fill("green", cyd_rgb(0, 255, 0));
    show_fill("blue", cyd_rgb(0, 0, 255));
    show_fill("white", CYD_COLOR_WHITE);
    ESP_ERROR_CHECK(cyd_fill_rect(0, 0, CYD_LCD_WIDTH, CYD_LCD_HEIGHT, CYD_COLOR_BLACK));

    ESP_ERROR_CHECK(cyd_text_row(0, CYD_COLOR_YELLOW, CYD_COLOR_BLACK, "SHOP PANEL BRING-UP"));
    ESP_ERROR_CHECK(cyd_text_row(1, CYD_COLOR_WHITE, CYD_COLOR_BLACK, cyd_board_name()));
    ESP_ERROR_CHECK(cyd_text_row(3, CYD_COLOR_CYAN, CYD_COLOR_BUTTON, "tap anywhere"));
    /* Corner marks, to check the touch axes against. */
    cyd_fill_rect(0, 0, 8, 8, CYD_COLOR_RED);
    cyd_fill_rect(CYD_LCD_WIDTH - 8, 0, 8, 8, cyd_rgb(0, 255, 0));
    cyd_fill_rect(0, CYD_LCD_HEIGHT - 8, 8, 8, cyd_rgb(0, 0, 255));
    cyd_fill_rect(CYD_LCD_WIDTH - 8, CYD_LCD_HEIGHT - 8, 8, 8, CYD_COLOR_WHITE);

    QueueHandle_t taps;
    ESP_ERROR_CHECK(cyd_touch_start(&taps));
    cyd_touch_point_t point;
    char line[CYD_TEXT_MAX_COLUMNS + 1];
    while (true) {
        if (xQueueReceive(taps, &point, portMAX_DELAY) == pdTRUE) {
            snprintf(line, sizeof(line), "tap %d,%d", point.x, point.y);
            cyd_text_row(9, CYD_COLOR_WHITE, CYD_COLOR_BLACK, line);
            cyd_fill_rect(point.x > 2 ? point.x - 2 : 0, point.y > 2 ? point.y - 2 : 0, 5, 5,
                          CYD_COLOR_YELLOW);
        }
    }
}
