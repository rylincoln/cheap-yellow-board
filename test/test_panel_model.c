#include <math.h>
#include <stdint.h>

#include "check.h"
#include "panel_model.h"
#include "panel_reply.h"

static bool near(double a, double b)
{
    return fabs(a - b) < 1e-9;
}

static bool parse(const char *json, panel_state_t *state)
{
    return panel_model_parse(json, strlen(json), state);
}

/* Copies json without the member "key":{...}, and the comma after it. */
static void remove_member(const char *json, const char *key, char *out, size_t size)
{
    char needle[40];
    snprintf(needle, sizeof(needle), "\"%s\":{", key);
    const char *start = strstr(json, needle);
    const char *end = start != NULL ? strstr(start, "},") : NULL;
    if (start == NULL || end == NULL) {
        snprintf(out, size, "%s", json);
        return;
    }
    snprintf(out, size, "%.*s%s", (int)(start - json), json, end + 2);
}

static int role_index(const char *name)
{
    for (int i = 0; i < PANEL_ROLE_COUNT; ++i) {
        if (strcmp(panel_role_name(i), name) == 0) {
            return i;
        }
    }
    return -1;
}

static void test_model_full(void)
{
    panel_state_t s;
    CHECK(parse(PANEL_REPLY, &s));
    CHECK(s.shop_battery.known && near(s.shop_battery.value, 99.3));
    CHECK(s.shop_battery.age_s == 9091);
    CHECK(s.shop_solar.known && near(s.shop_solar.value, 599));
    CHECK(s.shop_load.known && near(s.shop_load.value, 599));
    CHECK(s.shop_outlook == OUTLOOK_OK);
    CHECK(s.shop_dawn.known && near(s.shop_dawn.value, 77));
    CHECK(s.shed_battery.known && near(s.shed_battery.value, 100));
    CHECK(s.shed_charging.known && near(s.shed_charging.value, -26));
    CHECK(s.shed_dawn.known && near(s.shed_dawn.value, 62));
    CHECK(s.outside.known && near(s.outside.value, 55.2));
    CHECK_STR(s.condition, "partlycloudy");
    CHECK(s.car_battery.known && near(s.car_battery.value, 76));
    CHECK(s.car_range.known && near(s.car_range.value, 247));
    CHECK(s.car_charging_w.known && near(s.car_charging_w.value, 0));
    CHECK(s.garage_present && s.garage == DOOR_CLOSED && !s.obstructed);
    CHECK(s.door_light.present && !s.door_light.on);
    CHECK(s.exhaust_fan.present && !s.exhaust_fan.on);
    CHECK(s.heat_pump_present && s.hvac == HVAC_OFF);
    CHECK(s.target.known && near(s.target.value, 77));
    CHECK(s.unit_temp.known && near(s.unit_temp.value, 77));
    CHECK(s.min_temp == 61 && s.max_temp == 90);
    CHECK(s.inside.known && near(s.inside.value, 68.5));
    CHECK(s.humidity.known && near(s.humidity.value, 41));
    CHECK(s.sun_up);
    CHECK(s.have_clock && s.utc_offset_s == -21600);
    CHECK(s.now_epoch == 1793487883); /* 2026-10-31 23:04:43 UTC */
    CHECK(s.missing == 0);
}

static void test_model_odd_values(void)
{
    static const char ODD[] =
        "{\"shop_battery\":{\"e\":\"x\",\"s\":\"unavailable\",\"age\":1},"
        "\"shed_battery\":{\"e\":\"x\",\"s\":\"unknown\",\"age\":1},"
        "\"outside\":{\"e\":\"x\",\"s\":\"\",\"age\":1},"
        "\"shop_inside\":{\"e\":\"x\",\"s\":\"68.5\",\"age\":1,\"hum\":\"41 %\"},"
        "\"shop_outlook\":{\"e\":\"x\",\"s\":\"Critical\",\"age\":1,\"dawn\":\"18\"},"
        "\"shed_outlook\":{\"e\":\"x\",\"s\":\"Low\",\"age\":1,\"dawn\":null},"
        "\"garage_door\":{\"e\":\"x\",\"s\":\"opening\",\"age\":1},"
        "\"garage_obstruction\":{\"e\":\"x\",\"s\":\"on\",\"age\":1},"
        "\"heat_pump\":{\"e\":\"x\",\"s\":\"heat_cool\",\"age\":1,\"t\":null},"
        "\"sun\":\"below_horizon\"}";
    panel_state_t s;
    CHECK(parse(ODD, &s));
    CHECK(!s.shop_battery.known);
    CHECK(!s.shed_battery.known);
    CHECK(!s.outside.known);
    CHECK(s.humidity.known && near(s.humidity.value, 41));
    CHECK(s.shop_outlook == OUTLOOK_CRITICAL);
    CHECK(s.shop_dawn.known && near(s.shop_dawn.value, 18));
    CHECK(s.shed_outlook == OUTLOOK_OTHER);
    CHECK(!s.shed_dawn.known);
    CHECK(s.garage == DOOR_OPENING && s.obstructed);
    CHECK(s.hvac == HVAC_AUTO && !s.target.known);
    CHECK(s.min_temp < s.max_temp); /* defaults when the reply has none */
    CHECK(!s.sun_up);
    CHECK(!s.have_clock);
}

static void test_model_missing_roles(void)
{
    char without_light[sizeof(PANEL_REPLY)];
    char without_both[sizeof(PANEL_REPLY)];
    remove_member(PANEL_REPLY, "door_light", without_light, sizeof(without_light));
    remove_member(without_light, "outside", without_both, sizeof(without_both));
    panel_state_t s;
    CHECK(parse(without_both, &s));
    CHECK(s.missing == ((1u << role_index("door_light")) | (1u << role_index("outside"))));
    CHECK(!s.door_light.present);
    CHECK(!s.outside.known);
    CHECK(s.exhaust_fan.present);
    CHECK(role_index("shop_battery") == 0 && role_index("shop_inside") == PANEL_ROLE_COUNT - 1);
}

static void test_model_bad_json(void)
{
    panel_state_t s;
    memset(&s, 0x5A, sizeof(s));
    panel_state_t before = s;
    CHECK(!panel_model_parse(PANEL_REPLY, 500, &s));
    CHECK(memcmp(&s, &before, sizeof(s)) == 0);
    CHECK(!parse("[1,2]", &s));
    CHECK(!parse("", &s));
    CHECK(memcmp(&s, &before, sizeof(s)) == 0);
}

static void test_hvac_names(void)
{
    CHECK_STR(panel_hvac_service_name(HVAC_OFF), "off");
    CHECK_STR(panel_hvac_service_name(HVAC_AUTO), "heat_cool");
    CHECK_STR(panel_hvac_service_name(HVAC_HEAT), "heat");
    CHECK_STR(panel_hvac_service_name(HVAC_COOL), "cool");
    CHECK_STR(panel_hvac_service_name(HVAC_DRY), "dry");
    CHECK_STR(panel_hvac_service_name(HVAC_FAN), "fan_only");
}

int main(void)
{
    test_model_full();
    test_model_odd_values();
    test_model_missing_roles();
    test_model_bad_json();
    test_hvac_names();
    CHECK_DONE();
}
