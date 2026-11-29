/* How the panel decides HA is offline, and when setup gives up, apart from
   LVGL and HA so it can be tested on the Mac. Times are milliseconds on one
   clock. */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#define LINK_OFFLINE_FAILURES 3

typedef struct {
    int failures;
    int64_t last_ok;
} link_health_t;
void link_health_result(link_health_t *l, bool ok, int64_t now);
bool link_health_offline(const link_health_t *l); /* LINK_OFFLINE_FAILURES in a row */

/* Setup opened from the panel (cancelable) closes itself this long after it
   opened if nothing was saved. */
#define SETUP_IDLE_MS (10 * 60 * 1000)
bool setup_should_close(bool cancelable, bool saved, int64_t opened_ms, int64_t now_ms);
