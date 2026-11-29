/* GET /screen.bmp: the panel as it shows now, as a 480x272 16-bit BMP, for
   checking the screen from a computer. */
#pragma once

#include "esp_err.h"
#include "esp_http_server.h"

esp_err_t screenshot_register(httpd_handle_t server);
