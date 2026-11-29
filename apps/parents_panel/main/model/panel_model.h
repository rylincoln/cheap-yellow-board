/* What the panel shows, read from the reply of its Home Assistant template.
   The board knows no entity IDs: each role is a label, cyd_<role>, and the
   template looks the entity up by it. */
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* Every role, in the template's order. The template and the parser share
   this one list. */
#define PANEL_ROLES(X)                                                                     \
    X(shop_battery) X(shop_solar) X(shop_load) X(shop_battery_power) X(shop_runtime)       \
    X(shop_outlook) X(outside) X(forecast) X(car_battery) X(car_range) X(car_charging)     \
    X(garage_door) X(garage_obstruction) X(door_light) X(exhaust_fan) X(heat_pump)         \
    X(shop_inside)

enum {
#define PANEL_ROLE_ENUM(name) PANEL_ROLE_##name,
    PANEL_ROLES(PANEL_ROLE_ENUM)
#undef PANEL_ROLE_ENUM
    PANEL_ROLE_COUNT
};

/* A reading: known is false for unavailable, unknown, empty or a missing
   role. age_s is how long ago HA last heard from the entity. */
typedef struct {
    bool known;
    double value;
    int age_s;
} panel_number_t;

typedef enum { DOOR_UNKNOWN, DOOR_CLOSED, DOOR_OPEN, DOOR_OPENING, DOOR_CLOSING } door_state_t;
typedef enum { OUTLOOK_UNKNOWN, OUTLOOK_OK, OUTLOOK_CRITICAL, OUTLOOK_OTHER } outlook_t;
/* The heat pump's modes in the order the sheet shows them. */
typedef enum { HVAC_UNKNOWN = -1, HVAC_OFF, HVAC_AUTO, HVAC_HEAT, HVAC_COOL, HVAC_DRY, HVAC_FAN } hvac_mode_t;

typedef struct {
    bool present; /* the label is on an entity */
    bool known;   /* HA says on or off, not unavailable or unknown */
    bool on;
} panel_switch_t;

typedef struct {
    panel_number_t shop_battery, shop_solar, shop_load, shop_dawn;
    panel_number_t shop_battery_w; /* into the battery: + charging, - draining */
    panel_number_t shop_runtime_h; /* hours until the battery reaches its reserve */
    outlook_t shop_outlook;
    panel_number_t outside;
    char condition[24]; /* HA's weather condition, such as "partlycloudy" */
    panel_number_t car_battery, car_range, car_charging_w;
    bool garage_present;
    door_state_t garage;
    bool obstructed;
    panel_switch_t door_light, exhaust_fan;
    bool heat_pump_present;
    hvac_mode_t hvac;
    panel_number_t target, unit_temp;
    int min_temp, max_temp;
    panel_number_t inside, humidity;
    bool sun_up;
    bool have_clock;
    int64_t now_epoch; /* HA's now(), in seconds since 1970 UTC */
    int utc_offset_s;  /* HA's time zone at that moment */
    uint32_t missing;  /* bit i set: role i (PANEL_ROLES order) has no entity */
} panel_state_t;

/* Reads a whole reply. False, leaving *state as it was, when the reply is
   not one well-formed JSON object. */
bool panel_model_parse(const char *json, size_t length, panel_state_t *state);

/* "shop_battery" for 0, through "shop_inside"; NULL past the end. */
const char *panel_role_name(int index);

/* The hvac_mode climate.set_hvac_mode takes: "off", "heat_cool", "heat",
   "cool", "dry" or "fan_only". */
const char *panel_hvac_service_name(hvac_mode_t mode);
