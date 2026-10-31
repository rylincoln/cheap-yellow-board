/* Bring-up for the 4.3" board: the panel, touch, Wi-Fi, setup and updates,
   before the panel UI is built on them. */
#include <stdio.h>
#include <string.h>

#include "board_status.h"
#include "board_wifi.h"
#include "cyd_display.h"
#include "cyd_update.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_system.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "nvs.h"
#include "nvs_flash.h"
#include "panel_setup.h"

#define UPDATE_BIT BIT0 /* an update wants the screen */
#define WIFI_JOINED_BIT BIT1
#define POLL_MS 50
/* Long enough for the "Saved" page to reach the browser. */
#define SAVED_RESTART_MS 2000
#define SETUP_ROW 9 /* the button that opens setup, on the bottom row */

static const char *TAG = "shop_panel";

static char wifi_ssid[33];
static char wifi_password[65];
static bool home_assistant_set;
static char address[16]; /* on the board's network, once joined */
static bool want_setup;   /* open it as soon as the push server runs */
static bool setup_open;
static char status_line[CYD_TEXT_MAX_COLUMNS + 1];

static bool has_string(nvs_handle_t nvs, const char *key)
{
    size_t length = 0;
    return nvs_get_str(nvs, key, NULL, &length) == ESP_OK && length > 1;
}

static void load_config(void)
{
    nvs_handle_t nvs;
    if (nvs_open(CYD_CONFIG_NAMESPACE, NVS_READONLY, &nvs) != ESP_OK) {
        return;
    }
    size_t size = sizeof(wifi_ssid);
    if (nvs_get_str(nvs, "wifi_ssid", wifi_ssid, &size) != ESP_OK) {
        wifi_ssid[0] = '\0';
    }
    size = sizeof(wifi_password);
    if (nvs_get_str(nvs, "wifi_pass", wifi_password, &size) != ESP_OK) {
        wifi_password[0] = '\0';
    }
    home_assistant_set = has_string(nvs, "ha_url") && has_string(nvs, "ha_token");
    nvs_close(nvs);
}

static void read_address(void)
{
    esp_netif_ip_info_t info;
    esp_netif_t *netif = esp_netif_get_handle_from_ifkey("WIFI_STA_DEF");
    if (netif != NULL && esp_netif_get_ip_info(netif, &info) == ESP_OK) {
        snprintf(address, sizeof(address), IPSTR, IP2STR(&info.ip));
    }
}

static void draw_status(void)
{
    cyd_text_row(7, cyd_rgb(0, 200, 120), CYD_COLOR_BLACK, status_line);
}

static void draw_screen(void)
{
    char line[CYD_TEXT_MAX_COLUMNS + 1];
    cyd_fill_rect(0, 0, CYD_LCD_WIDTH, CYD_LCD_HEIGHT, CYD_COLOR_BLACK);
    cyd_text_row(0, CYD_COLOR_YELLOW, CYD_COLOR_BLACK, "SHOP PANEL BRING-UP");
    cyd_text_row(1, CYD_COLOR_WHITE, CYD_COLOR_BLACK, cyd_board_name());
    if (setup_open && address[0] != '\0') {
        cyd_text_row(3, CYD_COLOR_CYAN, CYD_COLOR_BLACK, "SETUP: ON A LAPTOP OPEN");
        snprintf(line, sizeof(line), "http://%s/", address);
        cyd_text_row(4, CYD_COLOR_WHITE, CYD_COLOR_BLACK, line);
        snprintf(line, sizeof(line), "or join %s", panel_setup_network_name());
        cyd_text_row(5, CYD_COLOR_WHITE, CYD_COLOR_BLACK, line);
    } else if (setup_open) {
        cyd_text_row(3, CYD_COLOR_CYAN, CYD_COLOR_BLACK, "SETUP: ON A PHONE JOIN");
        cyd_text_row(4, CYD_COLOR_WHITE, CYD_COLOR_BLACK, panel_setup_network_name());
        snprintf(line, sizeof(line), "then open %s", panel_setup_address());
        cyd_text_row(5, CYD_COLOR_WHITE, CYD_COLOR_BLACK, line);
    } else if (address[0] != '\0') {
        snprintf(line, sizeof(line), "at %s", address);
        cyd_text_row(4, CYD_COLOR_WHITE, CYD_COLOR_BLACK, line);
    }
    draw_status();
    if (!setup_open && wifi_ssid[0] != '\0') {
        cyd_text_row(SETUP_ROW, CYD_COLOR_CYAN, CYD_COLOR_BUTTON, "tap here for setup");
    }
}

static void open_setup(httpd_handle_t server)
{
    esp_err_t result = panel_setup_start(server);
    if (result != ESP_OK) {
        ESP_LOGE(TAG, "Setup failed to start: %s", esp_err_to_name(result));
        snprintf(status_line, sizeof(status_line), "setup failed to start");
        draw_status();
        return;
    }
    setup_open = true;
    ESP_LOGI(TAG, "Setup open on %s at %s%s%s", panel_setup_network_name(), panel_setup_address(),
             address[0] != '\0' ? " and at " : "", address);
    snprintf(status_line, sizeof(status_line), "waiting for setup");
    draw_screen();
}

static void start_network(void)
{
    if (wifi_ssid[0] == '\0') {
        esp_err_t result = panel_setup_wifi_init();
        if (result != ESP_OK) {
            ESP_LOGE(TAG, "Wi-Fi failed to start: %s", esp_err_to_name(result));
            snprintf(status_line, sizeof(status_line), "Wi-Fi failed to start");
            return;
        }
        open_setup(NULL);
        return;
    }
    /* Setup finishes on the board's own network: it opens once the board
       has joined and the push server runs. */
    want_setup = !home_assistant_set;
    snprintf(status_line, sizeof(status_line), "joining %.18s", wifi_ssid);
    board_wifi_start(wifi_ssid, wifi_password, true, xTaskGetCurrentTaskHandle(), WIFI_JOINED_BIT);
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
    board_status_note_start();
    load_config();

    const cyd_update_config_t update_config = {
        .label = "panel",
        .screen_task = xTaskGetCurrentTaskHandle(),
        .screen_bit = UPDATE_BIT,
    };
    ESP_ERROR_CHECK(cyd_update_init(&update_config));
    start_network();
    draw_screen();
    cyd_update_screen_drawn();
    cyd_update_set_interruptible(true);

    QueueHandle_t taps;
    ESP_ERROR_CHECK(cyd_touch_start(&taps));
    while (true) {
        uint32_t events = 0;
        xTaskNotifyWait(0, UINT32_MAX, &events, pdMS_TO_TICKS(POLL_MS));
        if ((events & UPDATE_BIT) && cyd_update_lend_screen()) {
            xQueueReset(taps);
            draw_screen();
        }
        if (events & WIFI_JOINED_BIT) {
            read_address();
            ESP_LOGI(TAG, "Joined %s at %s", wifi_ssid, address);
            snprintf(status_line, sizeof(status_line), "on %.23s", wifi_ssid);
            draw_screen();
        }
        if (want_setup && !setup_open && cyd_update_http_server() != NULL) {
            want_setup = false;
            open_setup(cyd_update_http_server());
        }
        if (setup_open && panel_setup_saved()) {
            snprintf(status_line, sizeof(status_line), "saved; restarting");
            draw_status();
            vTaskDelay(pdMS_TO_TICKS(SAVED_RESTART_MS));
            esp_restart();
        }
        cyd_touch_point_t point;
        if (xQueueReceive(taps, &point, 0) == pdTRUE) {
            if (!setup_open && wifi_ssid[0] != '\0' &&
                point.y >= CYD_LCD_HEIGHT - 2 * CYD_FONT_HEIGHT) {
                want_setup = true;
                snprintf(status_line, sizeof(status_line), "opening setup");
                draw_status();
            }
            char line[CYD_TEXT_MAX_COLUMNS + 1];
            snprintf(line, sizeof(line), "tap %d,%d", point.x, point.y);
            cyd_text_row(8, CYD_COLOR_WHITE, CYD_COLOR_BLACK, line);
        }
    }
}
