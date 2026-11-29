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
    CHECK_DONE();
}
