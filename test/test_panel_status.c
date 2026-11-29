#include "check.h"
#include "panel_status.h"

static panel_number_t number(double value, int age_s)
{
    return (panel_number_t){.known = true, .value = value, .age_s = age_s};
}

/* A reply with every reading known and the inverter online. */
static panel_state_t live(double battery, int age_s)
{
    return (panel_state_t){.battery = number(battery, age_s),
                           .solar = number(1214, age_s),
                           .load = number(31, age_s),
                           .battery_w = number(1103, age_s),
                           .cloud_known = true,
                           .cloud_ok = true,
                           .have_clock = true,
                           .now_epoch = 1795970112,
                           .utc_offset_s = -25200};
}

static void test_memory_keeps_last(void)
{
    panel_memory_t m = {0};
    panel_state_t s = live(87, 10);
    panel_memory_update(&m, &s, 1000);
    s.battery = (panel_number_t){.known = false};
    s.solar = (panel_number_t){.known = false};
    panel_memory_update(&m, &s, 16000);
    CHECK(m.battery.known && m.battery.value == 87);
    CHECK(m.solar.known && m.solar.value == 1214);
    CHECK(m.load.known && m.battery_w.known);
    CHECK(m.have_data);
    CHECK(m.data_ms == 1000 - 10000); /* the battery's data time didn't move */
}

static void test_memory_data_time(void)
{
    panel_memory_t m = {0};
    CHECK(!m.have_data);
    panel_state_t s = live(87, 30);
    panel_memory_update(&m, &s, 100000);
    CHECK(m.have_data);
    CHECK(m.data_ms == 70000);
    CHECK(m.data_epoch == s.now_epoch - 30);
    CHECK(m.utc_offset_s == -25200);
    s.have_clock = false;
    panel_memory_update(&m, &s, 200000);
    CHECK(m.data_ms == 170000);
    CHECK(m.data_epoch == 0);
}

static void test_cause_order(void)
{
    panel_memory_t m = {0};
    panel_state_t s = live(87, 0);
    panel_memory_update(&m, &s, 0);
    CHECK(panel_cause(&m, &s, true, true, 1000) == CAUSE_NONE);
    CHECK(panel_cause(&m, &s, false, true, 1000) == CAUSE_NO_WIFI);
    CHECK(panel_cause(&m, &s, true, false, 1000) == CAUSE_HA_OFFLINE);
    panel_state_t offline = s;
    offline.cloud_ok = false;
    CHECK(panel_cause(&m, &offline, true, true, 1000) == CAUSE_INVERTER);
    CHECK(panel_cause(&m, &s, true, true, PANEL_STALE_MS + 1) == CAUSE_NO_NEW_DATA);
    CHECK(panel_cause(&m, &offline, true, true, PANEL_STALE_MS + 1) == CAUSE_INVERTER);
    CHECK(panel_cause(&m, &offline, true, false, PANEL_STALE_MS + 1) == CAUSE_HA_OFFLINE);
    CHECK(panel_cause(&m, &offline, false, false, PANEL_STALE_MS + 1) == CAUSE_NO_WIFI);
}

static void test_cause_inverter(void)
{
    panel_memory_t m = {0};
    panel_state_t s = live(87, 0);
    panel_memory_update(&m, &s, 0);
    s.cloud_ok = false; /* "offline" */
    CHECK(panel_cause(&m, &s, true, true, 1000) == CAUSE_INVERTER);
    s = live(87, 0);
    s.battery = (panel_number_t){.known = false}; /* unavailable in this reply */
    CHECK(panel_cause(&m, &s, true, true, 1000) == CAUSE_INVERTER);
    s = live(87, 0);
    s.cloud_known = false; /* no cloud label: the battery speaks for itself */
    s.cloud_ok = false;
    CHECK(panel_cause(&m, &s, true, true, 1000) == CAUSE_NONE);
}

static void test_cause_stale(void)
{
    panel_memory_t m = {0};
    panel_state_t s = live(87, 0);
    panel_memory_update(&m, &s, 5000);
    CHECK(panel_cause(&m, &s, true, true, 5000 + 600000) == CAUSE_NONE);
    CHECK(panel_cause(&m, &s, true, true, 5000 + 600001) == CAUSE_NO_NEW_DATA);
}

static void test_cause_never_known(void)
{
    panel_memory_t m = {0};
    panel_state_t s = live(0, 0);
    s.battery = (panel_number_t){.known = false};
    panel_memory_update(&m, &s, 1000);
    CHECK(!m.have_data && !m.battery.known);
    CHECK(panel_cause(&m, &s, true, true, 1000) == CAUSE_INVERTER);
    CHECK(panel_cause(&m, &s, true, true, 99999999) == CAUSE_INVERTER);
}

/* With the inverter offline, HA keeps re-writing the cloud's last values, so
   their age stays young: the data time must not move. */
static void test_memory_holds_while_inverter_offline(void)
{
    panel_memory_t m = {0};
    panel_state_t s = live(87, 0);
    panel_memory_update(&m, &s, 100000);
    int64_t data_ms = m.data_ms, data_epoch = m.data_epoch;
    panel_state_t offline = live(80, 0);
    offline.cloud_ok = false;
    offline.now_epoch += 300;
    panel_memory_update(&m, &offline, 400000);
    CHECK(m.data_ms == data_ms);
    CHECK(m.data_epoch == data_epoch);
    CHECK(m.battery.value == 87);
    /* Booting while it is offline: nothing is known, so nothing is shown. */
    panel_memory_t boot = {0};
    panel_memory_update(&boot, &offline, 1000);
    CHECK(!boot.have_data && !boot.battery.known && !boot.solar.known);
}

/* Each reading: the remembered value, grey unless this reply carried it and
   nothing has stopped; "--" when its label is on no entity. */
static void test_reading_shown(void)
{
    panel_number_t remembered = number(1214, 5);
    panel_number_t now = number(1214, 5);
    panel_number_t gone = {.known = false};
    panel_reading_t r = panel_reading(&remembered, &now, false, CAUSE_NONE);
    CHECK(r.value.known && r.value.value == 1214 && r.live);
    r = panel_reading(&remembered, &gone, false, CAUSE_NONE); /* unavailable alone */
    CHECK(r.value.known && r.value.value == 1214 && !r.live);
    r = panel_reading(&remembered, &now, false, CAUSE_NO_WIFI);
    CHECK(r.value.known && !r.live);
    r = panel_reading(&remembered, &gone, true, CAUSE_NONE); /* its label was removed */
    CHECK(!r.value.known);
    panel_number_t never = {.known = false};
    r = panel_reading(&never, &gone, false, CAUSE_NONE);
    CHECK(!r.value.known && !r.live);
}

static void test_cause_words(void)
{
    CHECK_STR(panel_cause_words(CAUSE_NO_WIFI), "no Wi-Fi");
    CHECK_STR(panel_cause_words(CAUSE_HA_OFFLINE), "HA offline");
    CHECK_STR(panel_cause_words(CAUSE_INVERTER), "inverter offline");
    CHECK_STR(panel_cause_words(CAUSE_NO_NEW_DATA), "no new data");
    CHECK_STR(panel_cause_words(CAUSE_NONE), "");
}

int main(void)
{
    test_memory_keeps_last();
    test_memory_data_time();
    test_cause_order();
    test_cause_inverter();
    test_cause_stale();
    test_cause_never_known();
    test_cause_words();
    test_memory_holds_while_inverter_offline();
    test_reading_shown();
    CHECK_DONE();
}
