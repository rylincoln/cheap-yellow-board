#include "panel_format.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

static void unknown(char *out, size_t size)
{
    snprintf(out, size, "--");
}

void format_watts(const panel_number_t *n, char *out, size_t size)
{
    if (!n->known) {
        unknown(out, size);
        return;
    }
    long watts = lround(n->value);
    unsigned long magnitude = watts < 0 ? (unsigned long)-watts : (unsigned long)watts;
    if (magnitude >= 1000000) {
        snprintf(out, size, "%s%lu,%03lu,%03lu W", watts < 0 ? "-" : "", magnitude / 1000000,
                 magnitude / 1000 % 1000, magnitude % 1000);
    } else if (magnitude >= 1000) {
        snprintf(out, size, "%s%lu,%03lu W", watts < 0 ? "-" : "", magnitude / 1000,
                 magnitude % 1000);
    } else {
        snprintf(out, size, "%s%lu W", watts < 0 ? "-" : "", magnitude);
    }
}

void format_whole(const panel_number_t *n, char *out, size_t size)
{
    if (!n->known) {
        unknown(out, size);
        return;
    }
    snprintf(out, size, "%ld", lround(n->value));
}

static void empty(char *out, size_t size)
{
    if (size > 0) {
        out[0] = '\0';
    }
}

void format_data_time(const panel_memory_t *m, char *out, size_t size)
{
    if (!m->have_data || m->data_epoch == 0) {
        empty(out, size);
        return;
    }
    int64_t local = m->data_epoch + m->utc_offset_s;
    int64_t of_day = ((local % 86400) + 86400) % 86400;
    int hour = (int)(of_day / 3600);
    int minute = (int)(of_day / 60 % 60);
    snprintf(out, size, "%d:%02d", hour % 12 == 0 ? 12 : hour % 12, minute);
}

void format_age(const panel_memory_t *m, int64_t now_ms, char *out, size_t size)
{
    if (!m->have_data) {
        empty(out, size);
        return;
    }
    int64_t age_s = (now_ms - m->data_ms) / 1000;
    if (age_s < 60) {
        snprintf(out, size, "Updated just now");
    } else if (age_s < 3600) {
        snprintf(out, size, "Updated %d min ago", (int)(age_s / 60));
    } else if (m->data_epoch != 0) {
        char clock[8];
        format_data_time(m, clock, sizeof(clock));
        snprintf(out, size, "Updated at %s", clock);
    } else {
        snprintf(out, size, "Updated %d h ago", (int)(age_s / 3600));
    }
}
