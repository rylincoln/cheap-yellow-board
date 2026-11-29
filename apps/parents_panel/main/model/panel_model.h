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
    X(parents_battery) X(parents_solar) X(parents_load) X(parents_battery_power)           \
    X(parents_outlook) X(parents_cloud)

enum {
#define PANEL_ROLE_ENUM(name) PANEL_ROLE_##name,
    PANEL_ROLES(PANEL_ROLE_ENUM)
#undef PANEL_ROLE_ENUM
    PANEL_ROLE_COUNT
};

/* A reading: known is false for unavailable, unknown, empty or a missing
   role, and then value is 0. age_s is how long ago HA last heard from the
   entity. */
typedef struct {
    bool known;
    double value;
    int age_s;
} panel_number_t;

/* HA's overnight verdict. Any state it doesn't name is unknown. */
typedef enum { OUTLOOK_UNKNOWN, OUTLOOK_OK, OUTLOOK_MARGINAL, OUTLOOK_CRITICAL } outlook_t;

typedef struct {
    panel_number_t battery, solar, load;
    panel_number_t battery_w;   /* into the battery: + charging, - powering the house */
    outlook_t outlook;
    panel_number_t dawn;        /* % expected an hour after sunrise */
    panel_number_t floor;       /* the inverter's cut-off, % */
    int nights;                 /* nights the forecast has learned from; -1 unknown */
    bool cloud_known, cloud_ok; /* the cloud status was read; and it is "normal" */
    bool sun_up;
    bool have_clock;
    int64_t now_epoch; /* HA's now(), in seconds since 1970 UTC */
    int utc_offset_s;  /* HA's time zone at that moment */
    uint32_t missing;  /* bit i set: role i (PANEL_ROLES order) has no entity */
} panel_state_t;

/* Reads a whole reply. False, leaving *state as it was, when the reply is
   not one well-formed JSON object. */
bool panel_model_parse(const char *json, size_t length, panel_state_t *state);

/* "parents_battery" for 0, through "parents_cloud"; NULL past the end. */
const char *panel_role_name(int index);
