#include "gt911.h"

#include <string.h>

#include "esp_check.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#define GT911_ADDRESS 0x5D
#define GT911_SPEED_HZ 400000
#define GT911_TIMEOUT_MS 20

#define REG_PRODUCT_ID 0x8140 /* four ASCII bytes, "911\0" */
#define REG_RESOLUTION 0x8048 /* x then y maximum, little-endian */
#define REG_STATUS 0x814E     /* bit 7: a report is ready; bits 0-3: touches */
#define REG_POINT_1 0x814F    /* track id, then x and y, little-endian */

static const char *TAG = "gt911";
static i2c_master_dev_handle_t device;
static bool last_pressed;
static int16_t last_x;
static int16_t last_y;

static esp_err_t read_register(uint16_t reg, uint8_t *data, size_t size)
{
    uint8_t address[2] = {(uint8_t)(reg >> 8), (uint8_t)reg};
    return i2c_master_transmit_receive(device, address, sizeof(address), data, size,
                                       GT911_TIMEOUT_MS);
}

static esp_err_t write_register(uint16_t reg, uint8_t value)
{
    uint8_t data[3] = {(uint8_t)(reg >> 8), (uint8_t)reg, value};
    return i2c_master_transmit(device, data, sizeof(data), GT911_TIMEOUT_MS);
}

esp_err_t gt911_init(i2c_master_bus_handle_t bus, gpio_num_t reset, gpio_num_t interrupt)
{
    /* Holding INT low while RST rises selects address 0x5D. */
    gpio_config_t outputs = {
        .pin_bit_mask = (1ULL << reset) | (1ULL << interrupt),
        .mode = GPIO_MODE_OUTPUT,
    };
    ESP_RETURN_ON_ERROR(gpio_config(&outputs), TAG, "configure reset and interrupt");
    gpio_set_level(reset, 0);
    gpio_set_level(interrupt, 0);
    vTaskDelay(pdMS_TO_TICKS(10));
    gpio_set_level(reset, 1);
    vTaskDelay(pdMS_TO_TICKS(5));
    gpio_set_direction(interrupt, GPIO_MODE_INPUT);
    vTaskDelay(pdMS_TO_TICKS(50));

    i2c_device_config_t config = {
        .dev_addr_length = I2C_ADDR_BIT_LEN_7,
        .device_address = GT911_ADDRESS,
        .scl_speed_hz = GT911_SPEED_HZ,
    };
    ESP_RETURN_ON_ERROR(i2c_master_bus_add_device(bus, &config, &device), TAG,
                        "add touch device");
    uint8_t product[5] = {0};
    ESP_RETURN_ON_ERROR(read_register(REG_PRODUCT_ID, product, 4), TAG, "read product ID");
    uint8_t resolution[4] = {0};
    ESP_RETURN_ON_ERROR(read_register(REG_RESOLUTION, resolution, sizeof(resolution)), TAG,
                        "read resolution");
    ESP_LOGI(TAG, "Touch controller GT%s, %dx%d", (const char *)product,
             resolution[0] | (resolution[1] << 8), resolution[2] | (resolution[3] << 8));
    return ESP_OK;
}

bool gt911_read(int16_t *x, int16_t *y)
{
    if (device == NULL) {
        return false;
    }
    /* A failed read keeps the last state: reporting a release would make one
       held press into two taps. */
    uint8_t status = 0;
    if (read_register(REG_STATUS, &status, 1) == ESP_OK && (status & 0x80)) {
        int touches = status & 0x0F;
        uint8_t point[5];
        if (touches == 0 || touches > 5) {
            last_pressed = false;
        } else if (read_register(REG_POINT_1, point, sizeof(point)) == ESP_OK) {
            last_x = (int16_t)(point[1] | (point[2] << 8));
            last_y = (int16_t)(point[3] | (point[4] << 8));
            last_pressed = true;
        }
        write_register(REG_STATUS, 0);
    }
    *x = last_x;
    *y = last_y;
    return last_pressed;
}
