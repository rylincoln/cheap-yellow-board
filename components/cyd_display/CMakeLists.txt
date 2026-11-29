# An ESP32 build drives the SPI panels of the 2.8" and 3.5" boards; an
# ESP32-S3 build drives the 4.3" board's RGB panel. Both offer cyd_display.h.
if(IDF_TARGET STREQUAL "esp32s3")
    idf_component_register(SRCS "cyd_display_rgb.c" "gt911.c" "cyd_font.c"
                           INCLUDE_DIRS "include"
                           REQUIRES esp_lcd
                           PRIV_REQUIRES esp_driver_gpio esp_driver_i2c esp_driver_ledc esp_psram
                                         nvs_flash)
else()
    idf_component_register(SRCS "cyd_display.c" "cyd_font.c"
                           INCLUDE_DIRS "include"
                           PRIV_REQUIRES esp_driver_gpio esp_driver_ledc esp_driver_spi esp_rom
                                         nvs_flash)
endif()
