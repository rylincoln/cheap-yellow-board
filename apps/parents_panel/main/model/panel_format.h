/* The panel's text for readings. Each writes at most size bytes, always
   terminated, and "--" for a reading it doesn't know. */
#pragma once

#include <stddef.h>
#include <stdint.h>

#include "panel_model.h"
#include "panel_status.h"

/* "2,104 W", "28 W". */
void format_watts(const panel_number_t *n, char *out, size_t size);
/* "87" for 86.6. */
void format_whole(const panel_number_t *n, char *out, size_t size);
/* How old the battery's data is at now_ms: "Updated just now", "Updated 4
   min ago", then "Updated at 9:41" from an hour, or "Updated 2 h ago"
   without HA's clock. Empty before any data. */
void format_age(const panel_memory_t *m, int64_t now_ms, char *out, size_t size);
/* The battery data's time on HA's clock, 12-hour: "9:41". Empty without a
   clock or data. */
void format_data_time(const panel_memory_t *m, char *out, size_t size);
