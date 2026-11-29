/* What the board remembers between replies, and why its numbers stopped
   moving. Apart from LVGL and HA so it can be tested on the Mac. Times in
   _ms are on the board's own clock; _epoch on HA's. */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "panel_model.h"

/* Battery data older than this isn't updating any more. The 15K reports
   through EG4's cloud every minute or so. */
#define PANEL_STALE_MS 600000

/* Why the numbers aren't updating, most basic first: no Wi-Fi hides HA
   being offline, and HA offline hides the inverter. */
typedef enum { CAUSE_NONE, CAUSE_NO_WIFI, CAUSE_HA_OFFLINE, CAUSE_INVERTER, CAUSE_NO_NEW_DATA } panel_cause_t;

typedef struct {
    panel_number_t battery, solar, load, battery_w; /* last known; .known stays once seen */
    bool have_data;     /* the battery has been known at least once */
    int64_t data_ms;    /* when the battery's data was fresh, on the now_ms clock */
    int64_t data_epoch; /* that moment on HA's clock; 0 without a clock */
    int utc_offset_s;   /* HA's time zone then */
} panel_memory_t;

/* Takes a reply parsed at reply_ms. A known reading replaces the remembered
   one; an unknown one leaves it. A reply whose cloud status says the
   inverter is offline changes nothing: HA keeps re-writing the cloud's last
   values, so they would look young. */
void panel_memory_update(panel_memory_t *m, const panel_state_t *s, int64_t reply_ms);

/* Why the numbers aren't updating at now_ms, or CAUSE_NONE. s is the last
   reply, so a battery HA can't read in it is the inverter's doing. */
panel_cause_t panel_cause(const panel_memory_t *m, const panel_state_t *s, bool wifi_ok, bool ha_ok,
                          int64_t now_ms);

/* What to show for one reading. */
typedef struct {
    panel_number_t value; /* the remembered value; unknown shows "--" */
    bool live;            /* false: grey, as it isn't updating */
} panel_reading_t;
/* remembered from the memory, now from the last reply; missing when the
   reading's label is on no entity, which shows "--". A reading is live only
   when this reply carried it and nothing has stopped. */
panel_reading_t panel_reading(const panel_number_t *remembered, const panel_number_t *now,
                              bool missing, panel_cause_t cause);

/* "no Wi-Fi", "HA offline", "inverter offline", "no new data"; "" for none. */
const char *panel_cause_words(panel_cause_t c);
