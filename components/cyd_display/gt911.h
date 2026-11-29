/* The GT911 capacitive touch controller of the 4.3" ESP32-S3 board, on
   I2C. Its coordinates are the panel's pixels: no calibration. */
#ifndef GT911_H
#define GT911_H

#include <stdbool.h>
#include <stdint.h>

#include "driver/gpio.h"
#include "driver/i2c_master.h"
#include "esp_err.h"

/* Resets the controller so it answers at 0x5D and logs its product ID. */
esp_err_t gt911_init(i2c_master_bus_handle_t bus, gpio_num_t reset, gpio_num_t interrupt);

/* True while a finger is down, with the first touch's position. Between
   the controller's reports it repeats the last answer. */
bool gt911_read(int16_t *x, int16_t *y);

#endif
