#include "panel_model.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "json_scan.h"

/* HA's default set-point range, for a heat pump whose reply has none. */
#define DEFAULT_MIN_TEMP 45
#define DEFAULT_MAX_TEMP 95

static const char *const ROLE_NAMES[PANEL_ROLE_COUNT] = {
#define PANEL_ROLE_NAME(name) #name,
    PANEL_ROLES(PANEL_ROLE_NAME)
#undef PANEL_ROLE_NAME
};

const char *panel_role_name(int index)
{
    return index >= 0 && index < PANEL_ROLE_COUNT ? ROLE_NAMES[index] : NULL;
}

const char *panel_hvac_service_name(hvac_mode_t mode)
{
    static const char *const NAMES[] = {"off", "heat_cool", "heat", "cool", "dry", "fan_only"};
    return mode >= HVAC_OFF && mode <= HVAC_FAN ? NAMES[mode] : "off";
}

/* A number from a JSON number, or from the leading part of a string, as
   HA states are: "41 %" is 41. Unavailable, unknown and empty aren't. */
static bool value_number(const char *json, json_value_t value, double *number)
{
    char text[40];
    if (json_value_number(json, value, number)) {
        return isfinite(*number);
    }
    if (!json_value_string(json, value, text, sizeof(text))) {
        return false;
    }
    char *end;
    *number = strtod(text, &end);
    return end != text && isfinite(*number);
}

/* The member key of the object role as a reading. */
static panel_number_t member_number(const char *json, json_value_t role, const char *key, int age_s)
{
    panel_number_t number = {.known = false, .value = 0, .age_s = age_s};
    json_value_t value;
    if (json_object_field(json, role.start, role.end, key, &value)) {
        number.known = value_number(json, value, &number.value);
    }
    if (!number.known) {
        number.value = 0;
    }
    return number;
}

static int member_int(const char *json, json_value_t role, const char *key, int fallback)
{
    panel_number_t number = member_number(json, role, key, 0);
    return number.known ? (int)lround(number.value) : fallback;
}

static outlook_t read_outlook(const char *state)
{
    if (state[0] == '\0' || strcmp(state, "unavailable") == 0 || strcmp(state, "unknown") == 0) {
        return OUTLOOK_UNKNOWN;
    }
    if (strcmp(state, "OK") == 0) {
        return OUTLOOK_OK;
    }
    if (strcmp(state, "Critical") == 0) {
        return OUTLOOK_CRITICAL;
    }
    return OUTLOOK_OTHER;
}

static door_state_t read_door(const char *state)
{
    static const struct {
        const char *name;
        door_state_t door;
    } DOORS[] = {{"closed", DOOR_CLOSED},
                 {"open", DOOR_OPEN},
                 {"opening", DOOR_OPENING},
                 {"closing", DOOR_CLOSING}};
    for (size_t i = 0; i < sizeof(DOORS) / sizeof(DOORS[0]); ++i) {
        if (strcmp(state, DOORS[i].name) == 0) {
            return DOORS[i].door;
        }
    }
    return DOOR_UNKNOWN;
}

static hvac_mode_t read_hvac(const char *state)
{
    if (strcmp(state, "auto") == 0) {
        return HVAC_AUTO;
    }
    for (int mode = HVAC_OFF; mode <= HVAC_FAN; ++mode) {
        if (strcmp(state, panel_hvac_service_name((hvac_mode_t)mode)) == 0) {
            return (hvac_mode_t)mode;
        }
    }
    return HVAC_UNKNOWN;
}

/* Days since 1970-01-01 of a date in the proleptic Gregorian calendar. */
static int64_t days_from_civil(int64_t year, int month, int day)
{
    year -= month <= 2;
    int64_t era = (year >= 0 ? year : year - 399) / 400;
    int64_t year_of_era = year - era * 400;
    int64_t day_of_year = (153 * (month + (month > 2 ? -3 : 9)) + 2) / 5 + day - 1;
    int64_t day_of_era = year_of_era * 365 + year_of_era / 4 - year_of_era / 100 + day_of_year;
    return era * 146097 + day_of_era - 719468;
}

/* Reads "2026-10-31T17:04:43.556265-06:00" (fraction optional, or "Z"). */
static bool read_iso_time(const char *text, int64_t *epoch, int *offset_s)
{
    int year, month, day, hour, minute, second, consumed = 0;
    if (sscanf(text, "%4d-%2d-%2dT%2d:%2d:%2d%n", &year, &month, &day, &hour, &minute, &second,
               &consumed) != 6 ||
        month < 1 || month > 12 || day < 1 || day > 31 || hour > 23 || minute > 59 || second > 60) {
        return false;
    }
    const char *rest = text + consumed;
    if (*rest == '.') {
        ++rest;
        while (*rest >= '0' && *rest <= '9') {
            ++rest;
        }
    }
    int offset = 0;
    if (*rest == '+' || *rest == '-') {
        int offset_hours, offset_minutes;
        if (sscanf(rest + 1, "%2d:%2d", &offset_hours, &offset_minutes) != 2) {
            return false;
        }
        offset = (offset_hours * 3600 + offset_minutes * 60) * (*rest == '-' ? -1 : 1);
    } else if (*rest != 'Z') {
        return false;
    }
    int64_t local = days_from_civil(year, month, day) * 86400 + hour * 3600 + minute * 60 + second;
    *epoch = local - offset;
    *offset_s = offset;
    return true;
}

/* Reads one role's object into state. */
static void read_role(const char *json, int role, json_value_t object, panel_state_t *state)
{
    char text[32];
    json_object_string(json, object.start, object.end, "s", text, sizeof(text));
    int age = member_int(json, object, "age", 0);
    panel_number_t number = member_number(json, object, "s", age);
    switch (role) {
    case PANEL_ROLE_shop_battery: state->shop_battery = number; break;
    case PANEL_ROLE_shop_solar: state->shop_solar = number; break;
    case PANEL_ROLE_shop_load: state->shop_load = number; break;
    case PANEL_ROLE_shop_outlook:
        state->shop_outlook = read_outlook(text);
        state->shop_dawn = member_number(json, object, "dawn", age);
        break;
    case PANEL_ROLE_shed_battery: state->shed_battery = number; break;
    case PANEL_ROLE_shed_solar: state->shed_solar = number; break;
    case PANEL_ROLE_shed_charging: state->shed_charging = number; break;
    case PANEL_ROLE_shed_outlook:
        state->shed_outlook = read_outlook(text);
        state->shed_dawn = member_number(json, object, "dawn", age);
        break;
    case PANEL_ROLE_outside: state->outside = number; break;
    case PANEL_ROLE_forecast:
        strncpy(state->condition, text, sizeof(state->condition) - 1);
        state->condition[sizeof(state->condition) - 1] = '\0';
        break;
    case PANEL_ROLE_car_battery: state->car_battery = number; break;
    case PANEL_ROLE_car_range: state->car_range = number; break;
    case PANEL_ROLE_car_charging: state->car_charging_w = number; break;
    case PANEL_ROLE_garage_door:
        state->garage_present = true;
        state->garage = read_door(text);
        break;
    case PANEL_ROLE_garage_obstruction: state->obstructed = strcmp(text, "on") == 0; break;
    case PANEL_ROLE_door_light:
        state->door_light = (panel_switch_t){.present = true, .on = strcmp(text, "on") == 0};
        break;
    case PANEL_ROLE_exhaust_fan:
        state->exhaust_fan = (panel_switch_t){.present = true, .on = strcmp(text, "on") == 0};
        break;
    case PANEL_ROLE_heat_pump:
        state->heat_pump_present = true;
        state->hvac = read_hvac(text);
        state->target = member_number(json, object, "t", age);
        state->unit_temp = member_number(json, object, "cur", age);
        state->min_temp = member_int(json, object, "min", DEFAULT_MIN_TEMP);
        state->max_temp = member_int(json, object, "max", DEFAULT_MAX_TEMP);
        break;
    case PANEL_ROLE_shop_inside:
        state->inside = number;
        state->humidity = member_number(json, object, "hum", age);
        break;
    default: break;
    }
}

bool panel_model_parse(const char *json, size_t length, panel_state_t *state)
{
    json_cursor_t cursor = {.data = json, .length = length, .position = 0};
    json_skip_whitespace(&cursor);
    size_t start = cursor.position;
    if (start >= length || json[start] != '{' || !json_skip_value(&cursor, 0)) {
        return false;
    }
    size_t end = cursor.position;

    panel_state_t parsed;
    memset(&parsed, 0, sizeof(parsed));
    parsed.hvac = HVAC_UNKNOWN;
    parsed.min_temp = DEFAULT_MIN_TEMP;
    parsed.max_temp = DEFAULT_MAX_TEMP;
    for (int role = 0; role < PANEL_ROLE_COUNT; ++role) {
        json_value_t object;
        if (json_object_field(json, start, end, ROLE_NAMES[role], &object) &&
            json[object.start] == '{') {
            read_role(json, role, object, &parsed);
        } else {
            parsed.missing |= 1u << role;
        }
    }
    char text[48];
    json_object_string(json, start, end, "sun", text, sizeof(text));
    parsed.sun_up = strcmp(text, "below_horizon") != 0;
    json_object_string(json, start, end, "now", text, sizeof(text));
    parsed.have_clock = read_iso_time(text, &parsed.now_epoch, &parsed.utc_offset_s);
    *state = parsed;
    return true;
}
