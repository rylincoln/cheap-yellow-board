#include "panel_format.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#define DEGREE "\xC2\xB0"
#define MIDDLE_DOT "\xC2\xB7"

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

void format_percent(const panel_number_t *n, char *out, size_t size)
{
    if (!n->known) {
        unknown(out, size);
        return;
    }
    snprintf(out, size, "%ld%%", lround(n->value));
}

void format_hours(const panel_number_t *n, char *out, size_t size)
{
    if (!n->known) {
        unknown(out, size);
    } else if (n->value < 1) {
        long minutes = n->value > 0 ? lround(n->value * 60) : 0;
        snprintf(out, size, "%ld min", minutes);
    } else if (n->value < 99.5) {
        snprintf(out, size, "%ld h", lround(n->value));
    } else {
        snprintf(out, size, "%ld days", lround(n->value / 24));
    }
}

const char *battery_flow_word(const panel_number_t *n)
{
    if (!n->known) {
        return "Battery";
    }
    return n->value > BATTERY_IDLE_W ? "Charging" : n->value < -BATTERY_IDLE_W ? "Draining" : "Resting";
}

void format_degrees(const panel_number_t *n, int decimals, char *out, size_t size)
{
    if (!n->known) {
        unknown(out, size);
        return;
    }
    if (decimals <= 0) {
        snprintf(out, size, "%ld" DEGREE, lround(n->value));
        return;
    }
    /* Rounded in tenths, so 66.65 is 66.7 whatever its binary form. */
    long tenths = lround(n->value * 10);
    unsigned long magnitude = tenths < 0 ? (unsigned long)-tenths : (unsigned long)tenths;
    snprintf(out, size, "%s%lu.%lu" DEGREE, tenths < 0 ? "-" : "", magnitude / 10,
             magnitude % 10);
}

void format_condition(const char *ha, char *out, size_t size)
{
    static const struct {
        const char *ha;
        const char *words;
    } NAMES[] = {{"partlycloudy", "partly cloudy"}, {"clear-night", "clear"},
                 {"lightning-rainy", "storms"},     {"snowy-rainy", "sleet"},
                 {"windy-variant", "windy"},        {"exceptional", "alert"}};
    for (size_t i = 0; i < sizeof(NAMES) / sizeof(NAMES[0]); ++i) {
        if (strcmp(ha, NAMES[i].ha) == 0) {
            snprintf(out, size, "%s", NAMES[i].words);
            return;
        }
    }
    snprintf(out, size, "%s", ha);
    for (char *c = out; *c != '\0'; ++c) {
        if (*c == '-') {
            *c = ' ';
        }
    }
}

void format_clock(const panel_state_t *s, int64_t since_ms, char *out, size_t size)
{
    if (!s->have_clock) {
        if (size > 0) {
            out[0] = '\0';
        }
        return;
    }
    int64_t local = s->now_epoch + s->utc_offset_s + since_ms / 1000;
    int64_t of_day = ((local % 86400) + 86400) % 86400;
    int hour = (int)(of_day / 3600);
    int minute = (int)(of_day / 60 % 60);
    snprintf(out, size, "%d:%02d", hour % 12 == 0 ? 12 : hour % 12, minute);
}

void format_car(const panel_state_t *s, char *out, size_t size)
{
    if (!s->car_battery.known) {
        unknown(out, size);
    } else if (!s->car_range.known) {
        snprintf(out, size, "%ld%%", lround(s->car_battery.value));
    } else {
        snprintf(out, size, "%ld%% " MIDDLE_DOT " %ld mi", lround(s->car_battery.value),
                 lround(s->car_range.value));
    }
}
