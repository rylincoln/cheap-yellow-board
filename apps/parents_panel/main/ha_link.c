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
#include "freertos/queue.h"
#include "freertos/task.h"
#include "ha_client.h"
#include "lvgl_port.h"
#include "panel_logic.h"
#include "panel_model.h"
#include "panel_template.h"
#include "wildlife_link.h"

#define POLL_MS 5000
#define CONNECTING_REFRESH_MS 1000
#define REPLY_SIZE 4096
#define QUEUE_LENGTH 8
#define TASK_STACK (8 * 1024)
#define TASK_PRIORITY 3

static const char *TAG = "ha_link";

/* After a control's call, look again soon: HA's state follows in a moment. */
static const int FOLLOW_UP_MS[] = {500, 1500, 3000};
#define FOLLOW_UPS (int)(sizeof(FOLLOW_UP_MS) / sizeof(FOLLOW_UP_MS[0]))

static char url[128];
static char token[256];
static char network[33];
static QueueHandle_t actions;
static char *reply;
static panel_state_t state;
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
    link->camera_ok = wildlife_link_ok();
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
        ui_show_panel(&state, &link, now_ms());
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

static void call(const ui_action_t *action)
{
    const char *domain = NULL, *service = NULL;
    char body[96];
    switch (action->kind) {
    case UI_GARAGE:
        /* Behind slow calls the tap may be long past; nobody may be
           watching the door now. */
        if (garage_call_stale(action->at_ms, now_ms())) {
            ESP_LOGW(TAG, "Dropped a garage call tapped %lld ms ago",
                     (long long)(now_ms() - action->at_ms));
            return;
        }
        domain = "cover";
        service = action->value ? "open_cover" : "close_cover";
        snprintf(body, sizeof(body), "{\"label_id\":\"cyd_garage_door\"}");
        break;
    case UI_DOOR_LIGHT:
    case UI_EXHAUST_FAN:
        /* On or off as the tap meant, so a repeated call can't flip it back. */
        domain = "homeassistant";
        service = action->value ? "turn_on" : "turn_off";
        snprintf(body, sizeof(body), "{\"label_id\":\"cyd_%s\"}",
                 action->kind == UI_DOOR_LIGHT ? "door_light" : "exhaust_fan");
        break;
    case UI_HVAC_MODE:
        domain = "climate";
        service = "set_hvac_mode";
        snprintf(body, sizeof(body), "{\"label_id\":\"cyd_heat_pump\",\"hvac_mode\":\"%s\"}",
                 panel_hvac_service_name((hvac_mode_t)action->value));
        break;
    case UI_SETPOINT:
        domain = "climate";
        service = "set_temperature";
        snprintf(body, sizeof(body), "{\"label_id\":\"cyd_heat_pump\",\"temperature\":%d}",
                 action->value);
        break;
    default:
        return;
    }
    int status = 0;
    int64_t start = now_ms();
    esp_err_t result = ha_call_service(url, token, domain, service, body, &status);
    ESP_LOGI(TAG, "%s.%s %s: %s, HTTP %d in %lld ms", domain, service, body,
             esp_err_to_name(result), status, (long long)(now_ms() - start));
}

static void run(void *argument)
{
    (void)argument;
    int64_t next_poll = 0;
    int64_t follow_ups[FOLLOW_UPS] = {0};
    int64_t next_show = 0;
    bool joined = false;
    while (true) {
        int64_t now = now_ms();
        /* Before the first reply, ask as soon as Wi-Fi comes up rather than
           at the next 5 s turn. */
        bool connected = board_wifi_connected();
        if (connected && !joined && !have_state) {
            next_poll = now;
        }
        joined = connected;
        int64_t due = next_poll;
        for (int i = 0; i < FOLLOW_UPS; i++) {
            if (follow_ups[i] != 0 && follow_ups[i] < due) {
                due = follow_ups[i];
            }
        }
        if (!have_state && next_show < due) {
            due = next_show;
        }
        ui_action_t action;
        if (due > now &&
            xQueueReceive(actions, &action, pdMS_TO_TICKS(due - now)) == pdTRUE) {
            call(&action);
            now = now_ms();
            for (int i = 0; i < FOLLOW_UPS; i++) {
                follow_ups[i] = now + FOLLOW_UP_MS[i];
            }
            continue;
        }
        now = now_ms();
        bool polled = false;
        if (now >= next_poll) {
            polled = true;
            next_poll = now + POLL_MS;
        }
        for (int i = 0; i < FOLLOW_UPS; i++) {
            if (follow_ups[i] != 0 && now >= follow_ups[i]) {
                follow_ups[i] = 0;
                polled = true;
            }
        }
        if (polled) {
            link_health_result(&health, poll_ha(), now_ms());
            show();
        } else if (!have_state && now >= next_show) {
            show();
        }
        next_show = now_ms() + CONNECTING_REFRESH_MS;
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
    actions = xQueueCreate(QUEUE_LENGTH, sizeof(ui_action_t));
    if (reply == NULL || actions == NULL) {
        return ESP_ERR_NO_MEM;
    }
    if (xTaskCreatePinnedToCore(run, "ha_link", TASK_STACK, NULL, TASK_PRIORITY, NULL, 0) !=
        pdPASS) {
        return ESP_ERR_NO_MEM;
    }
    return ESP_OK;
}

void ha_link_send(const ui_action_t *action)
{
    if (actions != NULL && xQueueSend(actions, action, 0) != pdTRUE) {
        ESP_LOGW(TAG, "The action queue is full; dropped action %d", action->kind);
    }
}
