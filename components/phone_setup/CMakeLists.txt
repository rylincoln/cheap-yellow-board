# Phone setup: an open access point, a DNS server that answers every name
# with the board, and one web page for Wi-Fi, Home Assistant, the wildlife
# server and the update key. The launcher and standalone apps share it.
idf_component_register(SRCS "phone_setup.c" "form_check.c"
                       INCLUDE_DIRS "include"
                       REQUIRES esp_wifi
                       PRIV_REQUIRES esp_http_server esp_netif lwip log)
