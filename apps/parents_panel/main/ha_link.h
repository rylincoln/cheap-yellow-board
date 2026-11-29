/* Home Assistant for the panel: the template every 5 s into the model and
   the UI, and the controls' service calls. Until the first good reply the
   UI shows the connecting screen with the Wi-Fi and HA status. */
#pragma once

#include "esp_err.h"
#include "ui.h"

/* ha_url and ha_token as saved; ssid names the network on the screens. */
esp_err_t ha_link_start(const char *ha_url, const char *ha_token, const char *ssid);
/* Queues a control's action (garage, switches, heat pump) without waiting. */
void ha_link_send(const ui_action_t *action);
