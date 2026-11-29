/* Phone setup on the panel: the board opens CYD-Setup-XXXX, and a phone
   enters the Wi-Fi network, Home Assistant's address and token, the
   wildlife gallery and the update key. The panel has no sensor fields: its
   readings come from Home Assistant labels. */
#pragma once

#include <stdbool.h>

#include "esp_err.h"
#include "esp_http_server.h"

/* Starts Wi-Fi in station mode without joining anything, for a board that
   has no network saved. A board that joined with board_wifi_start skips it. */
esp_err_t panel_setup_wifi_init(void);

/* Scans for networks and starts the access point and its page, showing the
   settings already saved. Wi-Fi must be started in station mode. With the
   push server as server, the page also answers on the board's network. */
esp_err_t panel_setup_start(httpd_handle_t server);

/* Takes the page off the push server and stops the access point. */
void panel_setup_stop(void);

/* True once a phone has saved; the board then restarts to join. */
bool panel_setup_saved(void);

/* "CYD-Setup-" and four hex digits, and the page's address. */
const char *panel_setup_network_name(void);
const char *panel_setup_address(void);
