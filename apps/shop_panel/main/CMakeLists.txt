idf_component_register(SRCS "main.c" "panel_setup.c"
                       PRIV_REQUIRES cyd_display cyd_update esp_event esp_netif esp_wifi ha_glance
                                     nvs_flash phone_setup)
