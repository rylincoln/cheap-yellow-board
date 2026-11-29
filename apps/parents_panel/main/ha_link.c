#include "ha_link.h"

#include <stdio.h>
#include <string.h>

#include "board_status.h"
#include "board_wifi.h"
#include "esp_app_desc.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_mac.h"
#include "esp_netif.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "ha_client.h"
#include "lvgl_port.h"
#include "panel_logic.h"
#include "panel_model.h"
#include "panel_status.h"
#include "panel_template.h"

/* The 15K reaches HA through EG4's cloud about once a minute, so faster
   polling would show nothing new. */
#define POLL_MS 15000
#define CONNECTING_REFRESH_MS 1000
#define REPLY_SIZE 4096
#define TASK_STACK (8 * 1024)
#define TASK_PRIORITY 3

static const char *TAG = "ha_link";

static char url[128];
static char token[256];
static char network[33];
static char *reply;
static panel_state_t state;
static panel_memory_t memory;
static bool have_state;
static link_health_t health;
static char host[24];

static int64_t now_ms(void)
{
    return esp_timer_get_time() / 1000;
}

static void note_failure(esp_err_t result, int status)
{
    if (status == 401) {
        board_status_set_ha("HA 401 bad token");
    } else if (status != 0) {
        board_status_set_ha("HA HTTP %d", status);
    } else {
        const char *name = esp_err_to_name(result);
        board_status_set_ha("HA %s", strncmp(name, "ESP_ERR_", 8) == 0 ? name + 8 : name);
    }
}

static bool poll_ha(void)
{
    if (!board_wifi_connected()) {
        return false;
    }
    int status = 0;
    esp_err_t result =
        ha_fetch(url, token, PANEL_TEMPLATE_BODY, reply, REPLY_SIZE, &status);
    if (result != ESP_OK) {
        note_failure(result, status);
        return false;
    }
    if (!panel_model_parse(reply, strlen(reply), &state)) {
        ESP_LOGW(TAG, "HA's reply didn't parse: %.80s", reply);
        board_status_set_ha("HA reply unreadable");
        return false;
    }
    board_status_set_ha("HA OK");
    panel_memory_update(&memory, &state, now_ms());
    if (!have_state && state.missing != 0) {
        for (int i = 0; panel_role_name(i) != NULL; i++) {
            if (state.missing & (1u << i)) {
                ESP_LOGW(TAG, "No entity has the label cyd_%s", panel_role_name(i));
            }
        }
    }
    have_state = true;
    return true;
}

static void fill_link(ui_link_t *link)
{
    memset(link, 0, sizeof(*link));
    link->wifi_ok = board_wifi_connected();
    link->ha_ok = !link_health_offline(&health);
    snprintf(link->host, sizeof(link->host), "%s", host);
    esp_netif_ip_info_t info;
    esp_netif_t *netif = esp_netif_get_handle_from_ifkey("WIFI_STA_DEF");
    if (link->wifi_ok && netif != NULL && esp_netif_get_ip_info(netif, &info) == ESP_OK) {
        snprintf(link->ip, sizeof(link->ip), IPSTR, IP2STR(&info.ip));
    }
    const esp_app_desc_t *app = esp_app_get_description();
    strlcpy(link->version, app->version, sizeof(link->version));
    strlcpy(link->wifi_note, network, sizeof(link->wifi_note));
    wifi_ap_record_t ap;
    if (link->wifi_ok && esp_wifi_sta_get_ap_info(&ap) == ESP_OK) {
        link->rssi = ap.rssi;
    }
    link->last_reply_ms = health.last_ok;
}

static void show(void)
{
    ui_link_t link;
    fill_link(&link);
    if (have_state) {
        lvgl_port_lock();
        ui_show_panel(&state, &memory, &link, now_ms());
        lvgl_port_unlock();
        return;
    }
    char wifi[BOARD_STATUS_SIZE], ha[BOARD_STATUS_SIZE], wifi_line[80];
    board_status_lines(wifi, sizeof(wifi), ha, sizeof(ha));
    snprintf(wifi_line, sizeof(wifi_line), "%s %s  \xC2\xB7  %s",
             link.wifi_ok ? "On" : "Joining", network, wifi);
    lvgl_port_lock();
    ui_show_connecting(wifi_line, ha, true);
    lvgl_port_unlock();
}

static void run(void *argument)
{
    (void)argument;
    int64_t next_poll = 0;
    bool joined = false;
    while (true) {
        int64_t now = now_ms();
        /* Before the first reply, ask as soon as Wi-Fi comes up rather than
           at the next turn. */
        bool connected = board_wifi_connected();
        if (connected && !joined && !have_state) {
            next_poll = now;
        }
        joined = connected;
        if (now >= next_poll) {
            next_poll = now + POLL_MS;
            link_health_result(&health, poll_ha(), now_ms());
            show();
        } else if (!have_state) {
            show();
        }
        /* The connecting screen's lines follow Wi-Fi and HA every second;
           the home screen ages itself on the UI's tick. */
        int64_t wait = next_poll - now_ms();
        if (!have_state && wait > CONNECTING_REFRESH_MS) {
            wait = CONNECTING_REFRESH_MS;
        }
        vTaskDelay(pdMS_TO_TICKS(wait > 0 ? wait : 1));
    }
}

esp_err_t ha_link_start(const char *ha_url, const char *ha_token, const char *ssid)
{
    snprintf(url, sizeof(url), "%s", ha_url);
    snprintf(token, sizeof(token), "%s", ha_token);
    snprintf(network, sizeof(network), "%s", ssid);
    uint8_t mac[6] = {0};
    esp_read_mac(mac, ESP_MAC_WIFI_STA);
    snprintf(host, sizeof(host), "cyd-%02x%02x", mac[4], mac[5]);
    reply = heap_caps_malloc(REPLY_SIZE, MALLOC_CAP_SPIRAM);
    if (reply == NULL) {
        return ESP_ERR_NO_MEM;
    }
    if (xTaskCreatePinnedToCore(run, "ha_link", TASK_STACK, NULL, TASK_PRIORITY, NULL, 0) !=
        pdPASS) {
        return ESP_ERR_NO_MEM;
    }
    return ESP_OK;
}
