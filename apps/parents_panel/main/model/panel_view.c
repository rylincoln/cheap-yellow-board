#include "panel_view.h"

#include <math.h>
#include <stdio.h>

#define MIDDLE_DOT "\xC2\xB7"

flow_t battery_flow(const panel_number_t *battery_w, const panel_number_t *battery)
{
    if (!battery_w->known) {
        return FLOW_UNKNOWN;
    }
    if (battery_w->value > FLOW_IDLE_W) {
        return FLOW_CHARGING;
    }
    if (battery_w->value < -FLOW_IDLE_W) {
        return FLOW_POWERING;
    }
    return battery->known && battery->value >= BATTERY_FULL_PCT ? FLOW_FULL : FLOW_RESTING;
}

const char *flow_word(flow_t f)
{
    switch (f) {
    case FLOW_CHARGING: return "Charging";
    case FLOW_POWERING: return "Powering the house";
    case FLOW_FULL: return "Full";
    case FLOW_RESTING: return "Resting";
    default: return "";
    }
}

level_t battery_level(double percent, const panel_number_t *floor)
{
    double cut_off = floor->known ? floor->value : DEFAULT_FLOOR_PCT;
    if (percent > GOOD_ABOVE_PCT) {
        return LEVEL_GOOD;
    }
    return percent >= cut_off + LOW_MARGIN_PCT ? LEVEL_LOW : LEVEL_CRITICAL;
}

void panel_band(const panel_state_t *s, panel_cause_t cause, const char *since, panel_band_t *out)
{
    if (cause != CAUSE_NONE) {
        out->kind = BAND_NOT_UPDATING;
        snprintf(out->headline, sizeof(out->headline), "Not updating");
        if (since[0] != '\0') {
            snprintf(out->line, sizeof(out->line), "Numbers from %s " MIDDLE_DOT " %s", since,
                     panel_cause_words(cause));
        } else {
            snprintf(out->line, sizeof(out->line), "No numbers yet " MIDDLE_DOT " %s",
                     panel_cause_words(cause));
        }
        return;
    }
    char base[40] = "";
    switch (s->outlook) {
    case OUTLOOK_OK:
        out->kind = BAND_OK;
        snprintf(out->headline, sizeof(out->headline), "Power will last the night");
        break;
    case OUTLOOK_MARGINAL:
        out->kind = BAND_MARGINAL;
        snprintf(out->headline, sizeof(out->headline), "Go easy on power tonight");
        break;
    case OUTLOOK_CRITICAL:
        out->kind = BAND_CRITICAL;
        snprintf(out->headline, sizeof(out->headline), "Power may run out tonight");
        snprintf(base, sizeof(base), "Turn off what you can");
        break;
    default:
        out->kind = BAND_NO_FORECAST;
        snprintf(out->headline, sizeof(out->headline), "Tonight's forecast isn't ready");
        out->line[0] = '\0';
        return;
    }
    if (s->outlook != OUTLOOK_CRITICAL && s->dawn.known) {
        snprintf(base, sizeof(base), "About %ld%% at sunrise", lround(s->dawn.value));
    }
    bool learning = s->nights >= 0 && s->nights < LEARNED_NIGHTS;
    if (!learning) {
        snprintf(out->line, sizeof(out->line), "%s", base);
    } else if (base[0] != '\0') {
        snprintf(out->line, sizeof(out->line), "%s " MIDDLE_DOT " still learning", base);
    } else {
        snprintf(out->line, sizeof(out->line), "Still learning");
    }
}
