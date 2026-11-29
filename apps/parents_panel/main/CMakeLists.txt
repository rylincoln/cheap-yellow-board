idf_component_register(SRCS "main.c" "panel_setup.c" "lvgl_port.c" "ha_link.c" "wildlife_link.c"
                            "jpeg_decode.c" "screenshot.c"
                            "model/panel_model.c" "model/panel_format.c" "model/panel_logic.c"
                            "model/jpeg_scale.c"
                            "ui/ui.c" "ui/ui_theme.c" "ui/ui_home.c" "ui/ui_heatpump.c"
                            "ui/ui_viewer.c" "ui/ui_settings.c" "ui/ui_connect.c"
                            "fonts/inter_12.c" "fonts/inter_14.c" "fonts/inter_semibold_14.c"
                            "fonts/inter_semibold_16.c" "fonts/inter_semibold_20.c"
                            "fonts/inter_16.c" "fonts/inter_semibold_22.c" "fonts/inter_semibold_30.c"
                            "fonts/inter_semibold_48.c" "fonts/inter_bold_110.c"
                            "fonts/icons_12.c" "fonts/icons_14.c" "fonts/icons_20.c"
                            "fonts/icons_22.c" "fonts/icons_30.c"
                       INCLUDE_DIRS "model" "ui" "fonts"
                       PRIV_REQUIRES cyd_display cyd_update esp_app_format esp_event esp_http_client
                                     esp_http_server esp_lcd esp_netif esp_rom esp_timer esp_wifi
                                     ha_glance json_scan mbedtls nvs_flash phone_setup wildlife)
