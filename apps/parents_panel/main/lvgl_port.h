/* LVGL on the 4.3" panel: it draws straight into the panel's two frame
   buffers and swaps them as a frame starts, so nothing tears. One task runs
   LVGL; any other task takes the lock before calling LVGL or the UI. */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "esp_err.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

/* Starts LVGL and its touch input, calls build to make the screens, then
   starts LVGL's task. The task also lends the screen to an update when
   lend_bit is notified on it, and runs ui_tick. */
esp_err_t lvgl_port_start(uint32_t lend_bit, void (*build)(void));
TaskHandle_t lvgl_port_task(void);
/* Recursive, so a UI call from inside LVGL's own task may take it too. */
void lvgl_port_lock(void);
void lvgl_port_unlock(void);
/* True once a frame has reached the panel. */
bool lvgl_port_drawn(void);
/* The frame buffer on screen. Take the lock while reading it. */
const uint16_t *lvgl_port_shown_frame(void);
