#include <math.h>
#include <stdint.h>

#include "check.h"
#include "panel_model.h"
#include "json_scan.h"
#include "panel_reply.h"
#include "panel_template.h"

static bool near(double a, double b)
{
    return fabs(a - b) < 1e-9;
}

static bool parse(const char *json, panel_state_t *state)
{
    return panel_model_parse(json, strlen(json), state);
}

/* Copies json without the member "key": {...}, and the comma and space
   after it, as tojson writes them. */
static void remove_member(const char *json, const char *key, char *out, size_t size)
{
    char needle[40];
    snprintf(needle, sizeof(needle), "\"%s\": {", key);
    const char *start = strstr(json, needle);
    const char *end = start != NULL ? strstr(start, "}, ") : NULL;
    if (start == NULL || end == NULL) {
        snprintf(out, size, "%s", json);
        return;
    }
    snprintf(out, size, "%.*s%s", (int)(start - json), json, end + 3);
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
    CHECK(s.shop_battery.known && near(s.shop_battery.value, 97.0));
    CHECK(s.shop_battery.age_s == 74);
    CHECK(s.shop_solar.known && near(s.shop_solar.value, 29));
    CHECK(s.shop_load.known && near(s.shop_load.value, 687));
    CHECK(s.shop_battery_w.known && near(s.shop_battery_w.value, -614));
    CHECK(s.shop_runtime_h.known && near(s.shop_runtime_h.value, 51.7));
    CHECK(s.shop_outlook == OUTLOOK_OK);
    CHECK(s.shop_dawn.known && near(s.shop_dawn.value, 76));
    CHECK(s.outside.known && near(s.outside.value, 48.7));
    CHECK_STR(s.condition, "partlycloudy");
    CHECK(s.car_battery.known && near(s.car_battery.value, 75));
    CHECK(s.car_range.known && near(s.car_range.value, 243));
    CHECK(s.car_charging_w.known && near(s.car_charging_w.value, 0));
    CHECK(s.garage_present && s.garage == DOOR_CLOSED && !s.obstructed);
    CHECK(s.door_light.present && s.door_light.known && !s.door_light.on);
    CHECK(s.exhaust_fan.present && s.exhaust_fan.known && !s.exhaust_fan.on);
    CHECK(s.heat_pump_present && s.hvac == HVAC_OFF);
    CHECK(s.target.known && near(s.target.value, 77));
    CHECK(s.unit_temp.known && near(s.unit_temp.value, 71));
    CHECK(s.min_temp == 61 && s.max_temp == 90);
    CHECK(s.inside.known && near(s.inside.value, 67.5));
    CHECK(s.humidity.known && near(s.humidity.value, 45));
    CHECK(s.sun_up);
    CHECK(s.have_clock && s.utc_offset_s == -21600);
    CHECK(s.now_epoch == 1793491496); /* 2026-11-01 00:04:56 UTC */
    CHECK(s.missing == 0);
}

static void test_model_odd_values(void)
{
    static const char ODD[] =
        "{\"shop_battery\":{\"e\":\"x\",\"s\":\"unavailable\",\"age\":1},"
        "\"shop_battery_power\":{\"e\":\"x\",\"s\":\"unknown\",\"age\":1},"
        "\"shop_runtime\":{\"e\":\"x\",\"s\":\"unavailable\",\"age\":1},"
        "\"outside\":{\"e\":\"x\",\"s\":\"\",\"age\":1},"
        "\"shop_inside\":{\"e\":\"x\",\"s\":\"68.5\",\"age\":1,\"hum\":\"41 %\"},"
        "\"shop_outlook\":{\"e\":\"x\",\"s\":\"Critical\",\"age\":1,\"dawn\":\"18\"},"
        "\"garage_door\":{\"e\":\"x\",\"s\":\"opening\",\"age\":1},"
        "\"garage_obstruction\":{\"e\":\"x\",\"s\":\"on\",\"age\":1},"
        "\"heat_pump\":{\"e\":\"x\",\"s\":\"heat_cool\",\"age\":1,\"t\":null},"
        "\"door_light\":{\"e\":\"x\",\"s\":\"unavailable\",\"age\":1},"
        "\"exhaust_fan\":{\"e\":\"x\",\"s\":\"unknown\",\"age\":1},"
        "\"sun\":\"below_horizon\"}";
    panel_state_t s;
    CHECK(parse(ODD, &s));
    CHECK(!s.shop_battery.known);
    CHECK(!s.shop_battery_w.known);
    CHECK(!s.shop_runtime_h.known);
    CHECK(!s.outside.known);
    CHECK(s.humidity.known && near(s.humidity.value, 41));
    CHECK(s.shop_outlook == OUTLOOK_CRITICAL);
    CHECK(s.shop_dawn.known && near(s.shop_dawn.value, 18));
    CHECK(s.garage == DOOR_OPENING && s.obstructed);
    CHECK(s.hvac == HVAC_AUTO && !s.target.known);
    CHECK(s.min_temp < s.max_temp); /* defaults when the reply has none */
    /* A switch HA can't reach is neither on nor off. */
    CHECK(s.door_light.present && !s.door_light.known);
    CHECK(s.exhaust_fan.present && !s.exhaust_fan.known);
    CHECK(!s.sun_up);
    CHECK(!s.have_clock);
    CHECK(parse("{\"shop_outlook\":{\"e\":\"x\",\"s\":\"Low\",\"age\":1,\"dawn\":null}}", &s));
    CHECK(s.shop_outlook == OUTLOOK_OTHER);
    CHECK(!s.shop_dawn.known);
    CHECK(parse("{\"door_light\":{\"e\":\"x\",\"s\":\"on\",\"age\":1}}", &s));
    CHECK(s.door_light.known && s.door_light.on);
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

/* The body is one JSON object whose template names every role's label, and
   the Jinja has no double quote or backslash to break the JSON around it. */
static void test_template_body(void)
{
    const char *body = PANEL_TEMPLATE_BODY;
    json_cursor_t cursor = {.data = body, .length = strlen(body), .position = 0};
    CHECK(json_skip_value(&cursor, 0));
    json_skip_whitespace(&cursor);
    CHECK(cursor.position == strlen(body));
    static char jinja[4096];
    CHECK(json_object_string(body, 0, strlen(body), "template", jinja, sizeof(jinja)));
    CHECK(strlen(jinja) == strlen(body) - strlen("{\"template\":\"\"}"));
    for (int i = 0; i < PANEL_ROLE_COUNT; ++i) {
        char quoted[40];
        snprintf(quoted, sizeof(quoted), "'%s'", panel_role_name(i));
        CHECK(strstr(jinja, quoted) != NULL);
    }
    CHECK(strstr(jinja, "label_entities('cyd_' ~ role)") != NULL);
    CHECK(strstr(jinja, "'projected_dawn_soc'") != NULL);
    CHECK(strstr(jinja, "'current_temperature'") != NULL);
    CHECK(strstr(jinja, "'humidity'") != NULL);
    CHECK(strstr(jinja, "sun.sun") != NULL);
    CHECK(strstr(jinja, "shed") == NULL); /* the panel is the shop's alone */
}

int main(void)
{
    test_template_body();
    test_model_full();
    test_model_odd_values();
    test_model_missing_roles();
    test_model_bad_json();
    test_hvac_names();
    CHECK_DONE();
}
