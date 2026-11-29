/* The panel's timing rules, apart from LVGL and HA so they can be tested
   on the Mac. All times are milliseconds on one clock. */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "panel_model.h"

#define GARAGE_ARM_MS 3000
/* The confirming tap must come at least this long after the arming one, so
   a bounce or a touch glitch can't be both. */
#define GARAGE_CONFIRM_MIN_MS 400
/* A garage call not made within this long of its tap is dropped. */
#define GARAGE_CALL_STALE_MS 3000
/* A press that moves further than this, either way, isn't a tap. */
#define TAP_STILL_PX 12
#define TOGGLE_CONFIRM_MS 5000
#define SETPOINT_SEND_MS 1000
#define SETPOINT_HOLD_MS 5000
#define LINK_OFFLINE_FAILURES 3
#define PANEL_STALE_MS 300000

/* The garage button: the first tap arms it, a second from
   GARAGE_CONFIRM_MIN_MS to GARAGE_ARM_MS later sends. A second tap sooner
   is ignored and leaves it armed. */
typedef enum { GARAGE_TAP_ARMED, GARAGE_TAP_SEND, GARAGE_TAP_IGNORED } garage_tap_t;
typedef struct {
    int64_t armed_until;
} garage_arm_t;
/* enabled false (HA offline) ignores the tap and disarms. */
garage_tap_t garage_arm_tap(garage_arm_t *g, int64_t now, bool enabled);
bool garage_arm_armed(const garage_arm_t *g, int64_t now);
float garage_arm_left(const garage_arm_t *g, int64_t now); /* 1.0 just armed .. 0.0 */
void garage_arm_cancel(garage_arm_t *g);
/* True when a garage call tapped at tapped_at is too old to make at now. */
bool garage_call_stale(int64_t tapped_at, int64_t now);
/* True when a press that moved dx, dy from where it started is a tap. */
bool tap_still(int32_t dx, int32_t dy);

/* A switch shows the tapped state at once and holds it until HA agrees, or
   TOGGLE_CONFIRM_MS passes and it goes back to HA's state. */
typedef struct {
    bool pending;
    bool wanted;
    int64_t deadline;
} toggle_t;
void toggle_tap(toggle_t *t, bool ha_on, int64_t now); /* wanted: the opposite of what shows */
/* What the switch shows. reverted is true once, when it gave up waiting. */
bool toggle_shown(toggle_t *t, bool ha_on, int64_t now, bool *reverted);

/* The heat pump's set point: taps change it at once and are sent together
   SETPOINT_SEND_MS after the last. After a send it holds the sent value
   until HA shows it, or SETPOINT_HOLD_MS passes. */
typedef struct {
    int value;
    bool pending;
    int64_t send_at;
    int64_t hold_until;
} setpoint_t;
void setpoint_follow(setpoint_t *s, int ha_value, int64_t now);
void setpoint_step(setpoint_t *s, int delta, int min, int max, int64_t now);
bool setpoint_due(setpoint_t *s, int64_t now, int *send); /* true once per burst */

typedef struct {
    int failures;
    int64_t last_ok;
} link_health_t;
void link_health_result(link_health_t *l, bool ok, int64_t now);
bool link_health_offline(const link_health_t *l); /* LINK_OFFLINE_FAILURES in a row */

/* A known reading is stale when no reply has carried it for
   PANEL_STALE_MS. HA's own age for it doesn't count: an unchanged sensor is
   current while HA answers. */
bool panel_stale(const panel_number_t *n, int64_t since_reply_ms);
