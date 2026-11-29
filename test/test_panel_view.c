#include "check.h"
#include "panel_view.h"

static panel_number_t number(double value)
{
    return (panel_number_t){.known = true, .value = value};
}

static const panel_number_t UNKNOWN = {.known = false};

static flow_t flow(double watts, double percent)
{
    panel_number_t w = number(watts), b = number(percent);
    return battery_flow(&w, &b);
}

static void test_battery_flow(void)
{
    CHECK(flow(21, 50) == FLOW_CHARGING);
    CHECK(flow(20, 50) == FLOW_RESTING);
    CHECK(flow(-20, 50) == FLOW_RESTING);
    CHECK(flow(-21, 50) == FLOW_POWERING);
    CHECK(flow(0, 99) == FLOW_FULL);
    CHECK(flow(0, 100) == FLOW_FULL);
    CHECK(flow(0, 98.9) == FLOW_RESTING);
    CHECK(flow(1103, 99) == FLOW_CHARGING); /* topping up shows as charging */
    panel_number_t b = number(50);
    CHECK(battery_flow(&UNKNOWN, &b) == FLOW_UNKNOWN);
    panel_number_t w = number(0);
    CHECK(battery_flow(&w, &UNKNOWN) == FLOW_RESTING);
}

static void test_flow_words(void)
{
    CHECK_STR(flow_word(FLOW_CHARGING), "Charging");
    CHECK_STR(flow_word(FLOW_POWERING), "Powering the house");
    CHECK_STR(flow_word(FLOW_FULL), "Full");
    CHECK_STR(flow_word(FLOW_RESTING), "Resting");
    CHECK_STR(flow_word(FLOW_UNKNOWN), "");
}

static void test_battery_level(void)
{
    panel_number_t floor = number(15);
    CHECK(battery_level(51, &floor) == LEVEL_GOOD);
    CHECK(battery_level(50, &floor) == LEVEL_LOW);
    CHECK(battery_level(25.1, &floor) == LEVEL_LOW);
    CHECK(battery_level(25, &floor) == LEVEL_LOW); /* the spec: amber down to floor + 10 */
    CHECK(battery_level(24.9, &floor) == LEVEL_CRITICAL);
    CHECK(battery_level(5, &floor) == LEVEL_CRITICAL);
    CHECK(battery_level(51, &UNKNOWN) == LEVEL_GOOD); /* DEFAULT_FLOOR_PCT */
    CHECK(battery_level(25, &UNKNOWN) == LEVEL_LOW);
    CHECK(battery_level(24.9, &UNKNOWN) == LEVEL_CRITICAL);
    panel_number_t high = number(30);
    CHECK(battery_level(40, &high) == LEVEL_LOW);
    CHECK(battery_level(39, &high) == LEVEL_CRITICAL); /* a raised cut-off moves red up */
}

static panel_state_t forecast(outlook_t outlook, double dawn, int nights)
{
    return (panel_state_t){.outlook = outlook,
                           .dawn = dawn < 0 ? UNKNOWN : number(dawn),
                           .floor = number(15),
                           .nights = nights};
}

static void band(const panel_state_t *s, panel_cause_t cause, const char *since, band_kind_t kind,
                 const char *headline, const char *line)
{
    panel_band_t b;
    panel_band(s, cause, since, &b);
    CHECK(b.kind == kind);
    CHECK_STR(b.headline, headline);
    CHECK_STR(b.line, line);
}

static void test_band_verdicts(void)
{
    panel_state_t s = forecast(OUTLOOK_OK, 78, 11);
    band(&s, CAUSE_NONE, "9:41", BAND_OK, "Power will last the night", "About 78% at sunrise");
    s = forecast(OUTLOOK_OK, 77.6, 11);
    band(&s, CAUSE_NONE, "9:41", BAND_OK, "Power will last the night", "About 78% at sunrise");
    s = forecast(OUTLOOK_MARGINAL, 25, 11);
    band(&s, CAUSE_NONE, "", BAND_MARGINAL, "Go easy on power tonight", "About 25% at sunrise");
    s = forecast(OUTLOOK_CRITICAL, 9, 11);
    band(&s, CAUSE_NONE, "", BAND_CRITICAL, "Power may run out tonight", "Turn off what you can");
}

static void test_band_learning(void)
{
    panel_state_t s = forecast(OUTLOOK_OK, 93, 0);
    band(&s, CAUSE_NONE, "", BAND_OK, "Power will last the night",
         "About 93% at sunrise \xC2\xB7 still learning");
    s = forecast(OUTLOOK_CRITICAL, 9, 2);
    band(&s, CAUSE_NONE, "", BAND_CRITICAL, "Power may run out tonight",
         "Turn off what you can \xC2\xB7 still learning");
    s = forecast(OUTLOOK_OK, 93, 3);
    band(&s, CAUSE_NONE, "", BAND_OK, "Power will last the night", "About 93% at sunrise");
    s = forecast(OUTLOOK_OK, 93, -1);
    band(&s, CAUSE_NONE, "", BAND_OK, "Power will last the night", "About 93% at sunrise");
    s = forecast(OUTLOOK_OK, -1, 0);
    band(&s, CAUSE_NONE, "", BAND_OK, "Power will last the night", "Still learning");
    s = forecast(OUTLOOK_OK, -1, 11);
    band(&s, CAUSE_NONE, "", BAND_OK, "Power will last the night", "");
}

static void test_band_no_forecast(void)
{
    panel_state_t s = forecast(OUTLOOK_UNKNOWN, 93, 0);
    band(&s, CAUSE_NONE, "9:41", BAND_NO_FORECAST, "Tonight's forecast isn't ready", "");
}

static void test_band_not_updating(void)
{
    panel_state_t s = forecast(OUTLOOK_OK, 78, 11);
    band(&s, CAUSE_NO_WIFI, "9:41", BAND_NOT_UPDATING, "Not updating",
         "Numbers from 9:41 \xC2\xB7 no Wi-Fi");
    s = forecast(OUTLOOK_UNKNOWN, -1, -1);
    band(&s, CAUSE_INVERTER, "", BAND_NOT_UPDATING, "Not updating",
         "No numbers yet \xC2\xB7 inverter offline");
    s = forecast(OUTLOOK_CRITICAL, 9, 2);
    band(&s, CAUSE_NO_NEW_DATA, "12:05", BAND_NOT_UPDATING, "Not updating",
         "Numbers from 12:05 \xC2\xB7 no new data");
    band(&s, CAUSE_HA_OFFLINE, "12:05", BAND_NOT_UPDATING, "Not updating",
         "Numbers from 12:05 \xC2\xB7 HA offline");
}

int main(void)
{
    test_battery_flow();
    test_flow_words();
    test_battery_level();
    test_band_verdicts();
    test_band_learning();
    test_band_no_forecast();
    test_band_not_updating();
    CHECK_DONE();
}
