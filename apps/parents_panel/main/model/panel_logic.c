#include "panel_logic.h"

garage_tap_t garage_arm_tap(garage_arm_t *g, int64_t now, bool enabled)
{
    if (!enabled) {
        g->armed_until = 0;
        return GARAGE_TAP_IGNORED;
    }
    if (garage_arm_armed(g, now)) {
        int64_t armed_at = g->armed_until - GARAGE_ARM_MS;
        if (now - armed_at < GARAGE_CONFIRM_MIN_MS) {
            return GARAGE_TAP_IGNORED;
        }
        g->armed_until = 0;
        return GARAGE_TAP_SEND;
    }
    g->armed_until = now + GARAGE_ARM_MS;
    return GARAGE_TAP_ARMED;
}

bool garage_arm_armed(const garage_arm_t *g, int64_t now)
{
    return now < g->armed_until;
}

float garage_arm_left(const garage_arm_t *g, int64_t now)
{
    return garage_arm_armed(g, now) ? (float)(g->armed_until - now) / GARAGE_ARM_MS : 0.0f;
}

void garage_arm_cancel(garage_arm_t *g)
{
    g->armed_until = 0;
}

bool garage_call_stale(int64_t tapped_at, int64_t now)
{
    return now - tapped_at > GARAGE_CALL_STALE_MS;
}

bool tap_still(int32_t dx, int32_t dy)
{
    return dx >= -TAP_STILL_PX && dx <= TAP_STILL_PX && dy >= -TAP_STILL_PX && dy <= TAP_STILL_PX;
}

void toggle_tap(toggle_t *t, bool ha_on, int64_t now)
{
    bool showing = t->pending ? t->wanted : ha_on;
    t->wanted = !showing;
    t->pending = true;
    t->deadline = now + TOGGLE_CONFIRM_MS;
}

bool toggle_shown(toggle_t *t, bool ha_on, int64_t now, bool *reverted)
{
    *reverted = false;
    if (!t->pending) {
        return ha_on;
    }
    if (ha_on == t->wanted) {
        t->pending = false;
        return ha_on;
    }
    if (now > t->deadline) {
        t->pending = false;
        *reverted = true;
        return ha_on;
    }
    return t->wanted;
}

void setpoint_follow(setpoint_t *s, int ha_value, int64_t now)
{
    if (s->pending) {
        return;
    }
    if (now < s->hold_until && ha_value != s->value) {
        return; /* HA hasn't caught up with what was sent */
    }
    s->hold_until = 0;
    s->value = ha_value;
}

void setpoint_step(setpoint_t *s, int delta, int min, int max, int64_t now)
{
    int value = s->value + delta;
    s->value = value < min ? min : value > max ? max : value;
    s->pending = true;
    s->send_at = now + SETPOINT_SEND_MS;
}

bool setpoint_due(setpoint_t *s, int64_t now, int *send)
{
    if (!s->pending || now < s->send_at) {
        return false;
    }
    s->pending = false;
    s->hold_until = now + SETPOINT_HOLD_MS;
    *send = s->value;
    return true;
}

void link_health_result(link_health_t *l, bool ok, int64_t now)
{
    if (ok) {
        l->failures = 0;
        l->last_ok = now;
    } else {
        ++l->failures;
    }
}

bool link_health_offline(const link_health_t *l)
{
    return l->failures >= LINK_OFFLINE_FAILURES;
}

bool panel_stale(const panel_number_t *n, int64_t since_reply_ms)
{
    return n->known && since_reply_ms > PANEL_STALE_MS;
}
