/* Home Assistant for the panel: the template every 15 s into the model, the
   board's memory and the UI. Until the first good reply the UI shows the
   connecting screen with the Wi-Fi and HA status. */
#pragma once

#include "esp_err.h"
#include "ui.h"

/* ha_url and ha_token as saved; ssid names the network on the screens. */
esp_err_t ha_link_start(const char *ha_url, const char *ha_token, const char *ssid);
