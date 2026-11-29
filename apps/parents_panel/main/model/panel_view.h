/* The words and levels the parents' screen shows, decided apart from LVGL so
   they can be tested on the Mac. The copy is the spec's. */
#pragma once

#include <stdbool.h>

#include "panel_model.h"
#include "panel_status.h"

/* Battery power within this many watts of zero is resting: the reading
   wanders a little either side. */
#define FLOW_IDLE_W 20
#define BATTERY_FULL_PCT 99
/* The cut-off when the outlook doesn't say: the 15K's own setting. */
#define DEFAULT_FLOOR_PCT 15
/* The bar is good above this, and low down to the floor plus LOW_MARGIN_PCT. */
#define GOOD_ABOVE_PCT 50
#define LOW_MARGIN_PCT 10
/* Fewer real nights than this, and the forecast says it's still learning. */
#define LEARNED_NIGHTS 3

typedef enum { FLOW_UNKNOWN, FLOW_CHARGING, FLOW_POWERING, FLOW_FULL, FLOW_RESTING } flow_t;
/* From the power into the battery, and its charge for Full. */
flow_t battery_flow(const panel_number_t *battery_w, const panel_number_t *battery);
/* "Charging", "Powering the house", "Full", "Resting"; "" for unknown. */
const char *flow_word(flow_t f);

typedef enum { LEVEL_GOOD, LEVEL_LOW, LEVEL_CRITICAL } level_t;
/* The bar's colour: good above 50%, low down to 10 points above the
   cut-off, critical below that. */
level_t battery_level(double percent, const panel_number_t *floor);

typedef enum { BAND_OK, BAND_MARGINAL, BAND_CRITICAL, BAND_NO_FORECAST, BAND_NOT_UPDATING } band_kind_t;
typedef struct {
    band_kind_t kind;
    char headline[40];
    char line[64];
} panel_band_t;
/* The forecast band. Any cause hides the forecast; since is the data's
   time ("9:41"), or "" when there has been none. */
void panel_band(const panel_state_t *s, panel_cause_t cause, const char *since, panel_band_t *out);
