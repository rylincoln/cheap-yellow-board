/* The panel's text for readings. Each writes at most size bytes, always
   terminated, and "--" for a reading it doesn't know. */
#pragma once

#include <stddef.h>
#include <stdint.h>

#include "panel_model.h"

/* "2,104 W", "-1,430 W". */
void format_watts(const panel_number_t *n, char *out, size_t size);
/* Battery power within this many watts of zero is resting: the shunt's
   reading wanders a little either side. */
#define BATTERY_IDLE_W 25

/* "79%". */
void format_percent(const panel_number_t *n, char *out, size_t size);
/* "53°" with 0 decimals, "66.6°" with 1 (UTF-8 degree sign). */
void format_degrees(const panel_number_t *n, int decimals, char *out, size_t size);
/* Hours as they read best: "45 min", "52 h", "5 days". */
void format_hours(const panel_number_t *n, char *out, size_t size);
/* "Charging", "Draining" or "Resting" for power into the battery;
   "Battery" when it isn't known. */
const char *battery_flow_word(const panel_number_t *n);
/* HA's weather condition in words: "partlycloudy" is "partly cloudy". */
void format_condition(const char *ha, char *out, size_t size);
/* HA's clock, kept running since_ms after the reply: "1:31", 12-hour.
   Empty without a clock. */
void format_clock(const panel_state_t *s, int64_t since_ms, char *out, size_t size);
/* "80% · 257 mi" (U+00B7), "80%" without the range. */
void format_car(const panel_state_t *s, char *out, size_t size);
