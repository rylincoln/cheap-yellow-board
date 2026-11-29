/* The parents' panel on the 4.3" board: their house's battery, solar, use and
   overnight forecast from Home Assistant, in LVGL, large enough to read
   across a room, with phone setup and updates. */
#include <stdio.h>
#include <string.h>

#include "board_status.h"
#include "board_wifi.h"
#include "cyd_display.h"
#include "cyd_update.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "ha_link.h"
#include "lvgl_port.h"
#include "nvs.h"
#include "nvs_flash.h"
#include "panel_logic.h"
#include "panel_setup.h"
#include "screenshot.h"
#include "ui.h"

#define LEND_BIT BIT0        /* on the LVGL task: an update wants the screen */
#define WIFI_JOINED_BIT BIT0 /* on the main task */
#define LOOP_MS 100
#define FIRST_FRAME_WAIT_MS 2000
/* Long enough for the "Saved" page to reach the browser. */
#define SAVED_RESTART_MS 2000
#define ACTION_QUEUE_LENGTH 4

static const char *TAG = "parents_panel";

static char wifi_ssid[33];
static char wifi_password[65];
static char ha_url[128];
static char ha_token[256];
static char address[16]; /* on the board's network, once joined */
static bool want_setup;   /* first run: open setup once the push server runs */
static bool setup_open;
static bool setup_cancelable; /* opened from the panel, not a first run */
static int64_t setup_opened_ms;
static bool screenshot_added;
static QueueHandle_t main_actions;

static void load_string(nvs_handle_t nvs, const char *key, char *out, size_t size)
{
    if (nvs_get_str(nvs, key, out, &size) != ESP_OK) {
        out[0] = '\0';
    }
}

static void load_config(void)
{
    nvs_handle_t nvs;
    if (nvs_open(CYD_CONFIG_NAMESPACE, NVS_READONLY, &nvs) != ESP_OK) {
        return;
    }
    load_string(nvs, "wifi_ssid", wifi_ssid, sizeof(wifi_ssid));
    load_string(nvs, "wifi_pass", wifi_password, sizeof(wifi_password));
    load_string(nvs, "ha_url", ha_url, sizeof(ha_url));
    load_string(nvs, "ha_token", ha_token, sizeof(ha_token));
    nvs_close(nvs);
}

static void save_brightness(int percent)
{
    cyd_set_brightness(percent);
    nvs_handle_t nvs;
    if (nvs_open(CYD_CONFIG_NAMESPACE, NVS_READWRITE, &nvs) == ESP_OK) {
        if (nvs_set_u8(nvs, CYD_CONFIG_BRIGHTNESS, (uint8_t)cyd_get_brightness()) == ESP_OK) {
            nvs_commit(nvs);
        }
        nvs_close(nvs);
    }
}

static void read_address(void)
{
    esp_netif_ip_info_t info;
    esp_netif_t *netif = esp_netif_get_handle_from_ifkey("WIFI_STA_DEF");
    if (netif != NULL && esp_netif_get_ip_info(netif, &info) == ESP_OK) {
        snprintf(address, sizeof(address), IPSTR, IP2STR(&info.ip));
    }
}

/* On the LVGL task, with its lock held: hand each action to whoever acts. */
static void on_action(const ui_action_t *action)
{
    switch (action->kind) {
    case UI_BACKLIGHT:
        cyd_set_backlight_level(action->value);
        break;
    case UI_BRIGHTNESS:
    case UI_OPEN_SETUP:
    case UI_CLOSE_SETUP:
        /* NVS writes and Wi-Fi scans take a while: not on the UI's task. */
        xQueueSend(main_actions, action, 0);
        break;
    }
}

static void build_ui(void)
{
    ui_init(on_action, cyd_get_brightness());
}

/* cancel: offer Cancel, for setup opened from the panel rather than on a
   first run. */
static void open_setup(httpd_handle_t server, bool cancel)
{
    if (!setup_open) {
        esp_err_t result = panel_setup_start(server);
        if (result != ESP_OK) {
            ESP_LOGE(TAG, "Setup failed to start: %s", esp_err_to_name(result));
            return;
        }
        setup_open = true;
        setup_cancelable = cancel;
        setup_opened_ms = esp_timer_get_time() / 1000;
    }
    const char *on_network = server != NULL ? address : "";
    ESP_LOGI(TAG, "Setup open on %s at %s%s%s", panel_setup_network_name(),
             panel_setup_address(), on_network[0] != '\0' ? " and at " : "", on_network);
    lvgl_port_lock();
    ui_show_setup(panel_setup_network_name(), on_network, cancel);
    lvgl_port_unlock();
}

static void close_setup(void)
{
    if (setup_open) {
        panel_setup_stop();
        setup_open = false;
    }
}

static void start_network(void)
{
    if (wifi_ssid[0] == '\0') {
        esp_err_t result = panel_setup_wifi_init();
        if (result != ESP_OK) {
            ESP_LOGE(TAG, "Wi-Fi failed to start: %s", esp_err_to_name(result));
            return;
        }
        open_setup(NULL, false);
        return;
    }
    /* With no Home Assistant saved, setup finishes on the board's own
       network: it opens once the board has joined and the push server runs. */
    want_setup = ha_url[0] == '\0' || ha_token[0] == '\0';
    board_wifi_start(wifi_ssid, wifi_password, !want_setup, xTaskGetCurrentTaskHandle(),
                     WIFI_JOINED_BIT);
    if (!want_setup) {
        ESP_ERROR_CHECK(ha_link_start(ha_url, ha_token, wifi_ssid));
    }
}

static void handle(const ui_action_t *action)
{
    switch (action->kind) {
    case UI_BRIGHTNESS:
        save_brightness(action->value);
        break;
    case UI_OPEN_SETUP:
        open_setup(cyd_update_http_server(), true);
        break;
    case UI_CLOSE_SETUP:
        close_setup();
        break;
    default:
        break;
    }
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
    main_actions = xQueueCreate(ACTION_QUEUE_LENGTH, sizeof(ui_action_t));
    ESP_ERROR_CHECK(main_actions != NULL ? ESP_OK : ESP_ERR_NO_MEM);

    ESP_ERROR_CHECK(lvgl_port_start(LEND_BIT, build_ui));
    const cyd_update_config_t update_config = {
        .label = "panel",
        .screen_task = lvgl_port_task(),
        .screen_bit = LEND_BIT,
    };
    ESP_ERROR_CHECK(cyd_update_init(&update_config));
    for (int waited = 0; !lvgl_port_drawn() && waited < FIRST_FRAME_WAIT_MS; waited += 10) {
        vTaskDelay(pdMS_TO_TICKS(10));
    }
    cyd_update_screen_drawn();
    start_network();

    while (true) {
        ui_action_t action;
        if (xQueueReceive(main_actions, &action, pdMS_TO_TICKS(LOOP_MS)) == pdTRUE) {
            handle(&action);
        }
        uint32_t events = 0;
        if (xTaskNotifyWait(0, UINT32_MAX, &events, 0) == pdTRUE &&
            (events & WIFI_JOINED_BIT)) {
            read_address();
            ESP_LOGI(TAG, "Joined %s at %s", wifi_ssid, address);
        }
        httpd_handle_t server = cyd_update_http_server();
        if (server != NULL && !screenshot_added) {
            screenshot_added = screenshot_register(server) == ESP_OK;
        }
        if (want_setup && server != NULL) {
            want_setup = false;
            open_setup(server, false);
        }
        if (setup_open && panel_setup_saved()) {
            ESP_LOGI(TAG, "Setup saved; restarting");
            vTaskDelay(pdMS_TO_TICKS(SAVED_RESTART_MS));
            esp_restart();
        }
        /* A stray tap on Set up mustn't leave the parents without their
           numbers: setup from the panel gives up if nobody saves. */
        if (setup_open && setup_should_close(setup_cancelable, panel_setup_saved(),
                                             setup_opened_ms, esp_timer_get_time() / 1000)) {
            ESP_LOGI(TAG, "Setup unsaved for %d min; closing it", SETUP_IDLE_MS / 60000);
            close_setup();
            lvgl_port_lock();
            ui_leave_setup();
            lvgl_port_unlock();
        }
    }
}
