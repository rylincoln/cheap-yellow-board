idf_component_register(SRCS "main.c" "panel_setup.c"
                            "model/panel_model.c" "model/panel_format.c" "model/panel_logic.c"
                            "ui/ui.c" "ui/ui_theme.c" "ui/ui_home.c" "ui/ui_heatpump.c"
                            "ui/ui_viewer.c" "ui/ui_settings.c" "ui/ui_connect.c"
                            "fonts/inter_12.c" "fonts/inter_14.c" "fonts/inter_semibold_14.c"
                            "fonts/inter_semibold_16.c" "fonts/inter_semibold_20.c"
                            "fonts/inter_semibold_28.c" "fonts/inter_semibold_36.c"
                            "fonts/icons_12.c" "fonts/icons_14.c" "fonts/icons_20.c"
                       INCLUDE_DIRS "model" "ui" "fonts"
                       PRIV_REQUIRES cyd_display cyd_update esp_event esp_netif esp_wifi ha_glance
                                     json_scan nvs_flash phone_setup wildlife)
