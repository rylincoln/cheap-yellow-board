#include "panel_setup.h"

#include <stdio.h>
#include <string.h>

#include "cyd_display.h"
#include "esp_event.h"
#include "esp_log.h"
#include "esp_netif.h"
#include "esp_wifi.h"
#include "form_check.h"
#include "nvs.h"
#include "phone_setup.h"

#define MAX_NETWORKS 24

static const char *TAG = "panel_setup";

static void load_string(nvs_handle_t nvs, const char *key, char *value, size_t size)
{
    if (nvs_get_str(nvs, key, value, &size) != ESP_OK) {
        value[0] = '\0';
    }
}

/* Sets a setting, or erases it when blank. A key that was never set counts
   as erased. */
static bool store_or_erase(nvs_handle_t nvs, const char *key, const char *value)
{
    esp_err_t result = value[0] != '\0' ? nvs_set_str(nvs, key, value) : nvs_erase_key(nvs, key);
    return result == ESP_OK || result == ESP_ERR_NVS_NOT_FOUND;
}

/* On the web server's task. A blank password keeps the saved one for the
   same network, a blank token the saved token for the same address, and a
   blank update key the saved key. */
static bool save(const phone_settings_t *settings)
{
    nvs_handle_t nvs;
    if (nvs_open(CYD_CONFIG_NAMESPACE, NVS_READWRITE, &nvs) != ESP_OK) {
        return false;
    }
    char saved_ssid[33];
    char saved_ha_url[128];
    load_string(nvs, "wifi_ssid", saved_ssid, sizeof(saved_ssid));
    load_string(nvs, "ha_url", saved_ha_url, sizeof(saved_ha_url));
    bool keep_password = settings->password[0] == '\0' && strcmp(settings->ssid, saved_ssid) == 0;

    bool stored = nvs_set_str(nvs, "wifi_ssid", settings->ssid) == ESP_OK &&
                  (keep_password || nvs_set_str(nvs, "wifi_pass", settings->password) == ESP_OK) &&
                  store_or_erase(nvs, "wildlife_url", settings->wildlife_url) &&
                  store_or_erase(nvs, "ha_url", settings->ha_url);
    if (stored && !form_token_kept(settings->ha_token, settings->ha_url, saved_ha_url)) {
        stored = store_or_erase(nvs, "ha_token", settings->ha_token);
    }
    if (stored && settings->update_key[0] != '\0') {
        stored = nvs_set_str(nvs, CYD_CONFIG_UPDATE_KEY, settings->update_key) == ESP_OK;
    }
    stored = stored && nvs_commit(nvs) == ESP_OK;
    nvs_close(nvs);
    return stored;
}

esp_err_t panel_setup_wifi_init(void)
{
    wifi_init_config_t init_config = WIFI_INIT_CONFIG_DEFAULT();
    esp_err_t result = esp_netif_init();
    if (result == ESP_OK) {
        result = esp_event_loop_create_default();
    }
    if (result == ESP_OK && esp_netif_create_default_wifi_sta() == NULL) {
        result = ESP_FAIL;
    }
    if (result == ESP_OK) {
        result = esp_wifi_init(&init_config);
    }
    if (result == ESP_OK) {
        result = esp_wifi_set_mode(WIFI_MODE_STA);
    }
    if (result == ESP_OK) {
        result = esp_wifi_start();
    }
    return result;
}

esp_err_t panel_setup_start(httpd_handle_t server)
{
    static wifi_ap_record_t networks[MAX_NETWORKS];
    uint16_t count = MAX_NETWORKS;
    /* A board still trying its old network may refuse to scan; the page
       then takes a typed network name. */
    if (esp_wifi_scan_start(NULL, true) != ESP_OK ||
        esp_wifi_scan_get_ap_records(&count, networks) != ESP_OK) {
        ESP_LOGW(TAG, "The Wi-Fi scan failed; the page offers no networks");
        count = 0;
    }

    static phone_settings_t saved;
    memset(&saved, 0, sizeof(saved));
    bool token_saved = false;
    bool key_saved = false;
    nvs_handle_t nvs;
    if (nvs_open(CYD_CONFIG_NAMESPACE, NVS_READONLY, &nvs) == ESP_OK) {
        load_string(nvs, "wifi_ssid", saved.ssid, sizeof(saved.ssid));
        load_string(nvs, "wildlife_url", saved.wildlife_url, sizeof(saved.wildlife_url));
        load_string(nvs, "ha_url", saved.ha_url, sizeof(saved.ha_url));
        /* Only whether they're set: a NULL buffer asks for the length. */
        size_t length = 0;
        token_saved = nvs_get_str(nvs, "ha_token", NULL, &length) == ESP_OK && length > 1;
        length = 0;
        key_saved = nvs_get_str(nvs, CYD_CONFIG_UPDATE_KEY, NULL, &length) == ESP_OK && length > 1;
        nvs_close(nvs);
    }
    const phone_setup_config_t config = {
        .networks = networks,
        .network_count = count,
        .saved = &saved,
        .ha_token_saved = token_saved,
        .update_key_saved = key_saved,
        .ha_sensor_fields = false,
        .server = server,
        .save = save,
    };
    return phone_setup_start(&config);
}

void panel_setup_stop(void)
{
    phone_setup_stop();
}

bool panel_setup_saved(void)
{
    return phone_setup_saved();
}

const char *panel_setup_network_name(void)
{
    return phone_setup_network_name();
}

const char *panel_setup_address(void)
{
    return phone_setup_address();
}
