#include "panel_status.h"

static void keep(panel_number_t *memory, const panel_number_t *reading)
{
    if (reading->known) {
        *memory = *reading;
    }
}

void panel_memory_update(panel_memory_t *m, const panel_state_t *s, int64_t reply_ms)
{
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
    if ((s->cloud_known && !s->cloud_ok) || !s->battery.known) {
        return CAUSE_INVERTER;
    }
    if (m->have_data && now_ms - m->data_ms > PANEL_STALE_MS) {
        return CAUSE_NO_NEW_DATA;
    }
    return CAUSE_NONE;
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
