#include "check.h"
#include "panel_logic.h"

static void test_garage_two_taps(void)
{
    garage_arm_t g = {0};
    CHECK(garage_arm_tap(&g, 0, true) == GARAGE_TAP_ARMED);
    CHECK(garage_arm_armed(&g, 1500));
    CHECK(garage_arm_left(&g, 0) > 0.999f);
    CHECK(garage_arm_left(&g, 1500) > 0.49f && garage_arm_left(&g, 1500) < 0.51f);
    CHECK(garage_arm_tap(&g, 2999, true) == GARAGE_TAP_SEND);
    CHECK(!garage_arm_armed(&g, 2999));
    CHECK(garage_arm_left(&g, 2999) == 0.0f);
    CHECK(garage_arm_tap(&g, 3000, true) == GARAGE_TAP_ARMED);
    garage_arm_cancel(&g);
    CHECK(!garage_arm_armed(&g, 3001));
}

static void test_garage_expires(void)
{
    garage_arm_t g = {0};
    CHECK(garage_arm_tap(&g, 0, true) == GARAGE_TAP_ARMED);
    CHECK(!garage_arm_armed(&g, 3000));
    CHECK(garage_arm_tap(&g, 3001, true) == GARAGE_TAP_ARMED);
    CHECK(garage_arm_armed(&g, 3002));
}

static void test_garage_disabled(void)
{
    garage_arm_t g = {0};
    CHECK(garage_arm_tap(&g, 0, false) == GARAGE_TAP_IGNORED);
    CHECK(!garage_arm_armed(&g, 1));
    /* Armed, then HA goes away: the second tap sends nothing. */
    CHECK(garage_arm_tap(&g, 10, true) == GARAGE_TAP_ARMED);
    CHECK(garage_arm_tap(&g, 20, false) == GARAGE_TAP_IGNORED);
    CHECK(!garage_arm_armed(&g, 30));
}

static void test_toggle_confirm(void)
{
    toggle_t t = {0};
    bool reverted = true;
    CHECK(!toggle_shown(&t, false, 0, &reverted) && !reverted);
    toggle_tap(&t, false, 0);
    CHECK(t.pending && t.wanted);
    CHECK(toggle_shown(&t, false, 100, &reverted) && !reverted);
    CHECK(toggle_shown(&t, true, 900, &reverted) && !reverted);
    CHECK(!t.pending);
    /* Confirmed: HA's state shows from now on. */
    CHECK(!toggle_shown(&t, false, 1000, &reverted) && !reverted);
}

static void test_toggle_revert(void)
{
    toggle_t t = {0};
    bool reverted = false;
    toggle_tap(&t, false, 0);
    CHECK(toggle_shown(&t, false, 5000, &reverted) && !reverted);
    CHECK(!toggle_shown(&t, false, 5001, &reverted) && reverted);
    CHECK(!toggle_shown(&t, false, 5002, &reverted) && !reverted);
}

static void test_toggle_second_tap(void)
{
    toggle_t t = {0};
    bool reverted = false;
    toggle_tap(&t, false, 0);
    toggle_tap(&t, false, 200); /* changed their mind before HA answered */
    CHECK(t.pending && !t.wanted);
    CHECK(!toggle_shown(&t, false, 300, &reverted) && !reverted);
}

static void test_setpoint_burst(void)
{
    setpoint_t s = {0};
    int send = 0;
    setpoint_follow(&s, 77, 0);
    CHECK(s.value == 77 && !s.pending);
    for (int i = 0; i < 5; ++i) {
        setpoint_step(&s, 1, 61, 90, i * 200);
    }
    CHECK(s.value == 82);
    setpoint_follow(&s, 77, 900); /* ignored while pending */
    CHECK(s.value == 82);
    CHECK(!setpoint_due(&s, 1799, &send));
    CHECK(setpoint_due(&s, 1800, &send) && send == 82);
    CHECK(!setpoint_due(&s, 1801, &send));
}

static void test_setpoint_hold_after_send(void)
{
    setpoint_t s = {0};
    int send = 0;
    setpoint_follow(&s, 77, 0);
    setpoint_step(&s, 1, 61, 90, 0);
    CHECK(setpoint_due(&s, 1000, &send) && send == 78);
    setpoint_follow(&s, 77, 1500); /* HA hasn't caught up yet */
    CHECK(s.value == 78);
    setpoint_follow(&s, 78, 2000); /* confirmed */
    setpoint_follow(&s, 80, 2500); /* someone else changed it */
    CHECK(s.value == 80);

    setpoint_step(&s, -1, 61, 90, 3000);
    CHECK(setpoint_due(&s, 4000, &send) && send == 79);
    setpoint_follow(&s, 80, 8999);
    CHECK(s.value == 79);
    setpoint_follow(&s, 80, 9001); /* HA never took it: show what HA has */
    CHECK(s.value == 80);
}

static void test_setpoint_clamp(void)
{
    setpoint_t s = {0};
    setpoint_follow(&s, 89, 0);
    for (int i = 0; i < 3; ++i) {
        setpoint_step(&s, 1, 61, 90, i);
    }
    CHECK(s.value == 90);
    int send = 0;
    CHECK(setpoint_due(&s, 1002, &send) && send == 90);
    setpoint_follow(&s, 62, 7000); /* past the hold */
    CHECK(s.value == 62);
    for (int i = 0; i < 3; ++i) {
        setpoint_step(&s, -1, 61, 90, 10000 + i);
    }
    CHECK(s.value == 61);
}

static void test_dimmer(void)
{
    dimmer_t d = {0};
    CHECK(dimmer_level(&d, false, 100, 0) == 10);
    CHECK(dimmer_touch(&d, false, 0));
    CHECK(dimmer_level(&d, false, 100, 59999) == 100);
    CHECK(dimmer_level(&d, false, 100, 60000) == 10);
    CHECK(dimmer_touch(&d, false, 60000));
    CHECK(!dimmer_touch(&d, false, 100000)); /* awake: acts, and extends */
    CHECK(dimmer_level(&d, false, 80, 159999) == 80);
    CHECK(dimmer_level(&d, false, 80, 160000) == 10);
    dimmer_t day = {0};
    CHECK(!dimmer_touch(&day, true, 0));
    CHECK(dimmer_level(&day, true, 60, 0) == 60);
}

static void test_link_offline_disarms(void)
{
    link_health_t l = {0};
    garage_arm_t g = {0};
    link_health_result(&l, false, 0);
    link_health_result(&l, false, 5000);
    CHECK(!link_health_offline(&l));
    link_health_result(&l, false, 10000);
    CHECK(link_health_offline(&l));
    CHECK(garage_arm_tap(&g, 10001, !link_health_offline(&l)) == GARAGE_TAP_IGNORED);
    link_health_result(&l, true, 15000);
    CHECK(!link_health_offline(&l) && l.last_ok == 15000);
}

static void test_stale(void)
{
    panel_number_t fresh = {.known = true, .value = 99.3, .age_s = 9091};
    panel_number_t unknown = {.known = false};
    /* A full battery that HA last heard of hours ago is current while HA answers. */
    CHECK(!panel_stale(&fresh, 0));
    CHECK(!panel_stale(&fresh, 300000));
    CHECK(panel_stale(&fresh, 300001));
    CHECK(!panel_stale(&unknown, 999999));
}

int main(void)
{
    test_garage_two_taps();
    test_garage_expires();
    test_garage_disabled();
    test_toggle_confirm();
    test_toggle_revert();
    test_toggle_second_tap();
    test_setpoint_burst();
    test_setpoint_hold_after_send();
    test_setpoint_clamp();
    test_dimmer();
    test_link_offline_disarms();
    test_stale();
    CHECK_DONE();
}
