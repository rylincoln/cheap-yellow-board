idf_component_register(SRCS "main.c" "panel_setup.c"
                            "model/panel_model.c" "model/panel_format.c" "model/panel_logic.c"
                       INCLUDE_DIRS "model"
                       PRIV_REQUIRES cyd_display cyd_update esp_event esp_netif esp_wifi ha_glance
                                     json_scan nvs_flash phone_setup wildlife)
