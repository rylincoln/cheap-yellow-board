#include "panel_status.h"

static void keep(panel_number_t *memory, const panel_number_t *reading)
{
    if (reading->known) {
        *memory = *reading;
    }
}

/* The cloud says the inverter is silent: HA's numbers are its last report,
   however recently HA re-wrote them. */
static bool inverter_silent(const panel_state_t *s)
{
    return s->cloud_known && !s->cloud_ok;
}

void panel_memory_update(panel_memory_t *m, const panel_state_t *s, int64_t reply_ms)
{
    if (inverter_silent(s)) {
        return;
    }
    keep(&m->battery, &s->battery);
    keep(&m->solar, &s->solar);
    keep(&m->load, &s->load);
    keep(&m->battery_w, &s->battery_w);
    if (s->battery.known) {
        m->have_data = true;
        m->data_ms = reply_ms - (int64_t)s->battery.age_s * 1000;
        m->data_epoch = s->have_clock ? s->now_epoch - s->battery.age_s : 0;
        m->utc_offset_s = s->utc_offset_s;
    }
}

panel_cause_t panel_cause(const panel_memory_t *m, const panel_state_t *s, bool wifi_ok, bool ha_ok,
                          int64_t now_ms)
{
    if (!wifi_ok) {
        return CAUSE_NO_WIFI;
    }
    if (!ha_ok) {
        return CAUSE_HA_OFFLINE;
    }
    if (inverter_silent(s) || !s->battery.known) {
        return CAUSE_INVERTER;
    }
    if (m->have_data && now_ms - m->data_ms > PANEL_STALE_MS) {
        return CAUSE_NO_NEW_DATA;
    }
    return CAUSE_NONE;
}

panel_reading_t panel_reading(const panel_number_t *remembered, const panel_number_t *now,
                              bool missing, panel_cause_t cause)
{
    panel_reading_t r = {.value = *remembered, .live = cause == CAUSE_NONE && now->known};
    if (missing) {
        r.value = (panel_number_t){.known = false};
    }
    return r;
}

const char *panel_cause_words(panel_cause_t c)
{
    switch (c) {
    case CAUSE_NO_WIFI: return "no Wi-Fi";
    case CAUSE_HA_OFFLINE: return "HA offline";
    case CAUSE_INVERTER: return "inverter offline";
    case CAUSE_NO_NEW_DATA: return "no new data";
    default: return "";
    }
}
