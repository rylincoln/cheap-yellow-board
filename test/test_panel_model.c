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

/* The reply of panel_template.h's template from the user's Home Assistant
   on 2026-10-31 at 17:43, entity IDs replaced by x.<role>: tojson sorts the
   keys and writes attributes as numbers where HA holds numbers. */
static const char TEMPLATE_REPLY[] =
    "{\"car_battery\":{\"age\":427,\"e\":\"x.car_battery\",\"s\":\"75\"},"
    "\"car_charging\":{\"age\":3,\"e\":\"x.car_charging\",\"s\":\"0.0\"},"
    "\"car_range\":{\"age\":427,\"e\":\"x.car_range\",\"s\":\"243\"},"
    "\"door_light\":{\"age\":55,\"e\":\"x.door_light\",\"s\":\"off\"},"
    "\"exhaust_fan\":{\"age\":55,\"e\":\"x.exhaust_fan\",\"s\":\"off\"},"
    "\"forecast\":{\"age\":828,\"e\":\"x.forecast\",\"s\":\"partlycloudy\"},"
    "\"garage_door\":{\"age\":3176,\"e\":\"x.garage_door\",\"s\":\"closed\"},"
    "\"garage_obstruction\":{\"age\":3195,\"e\":\"x.garage_obstruction\",\"s\":\"off\"},"
    "\"heat_pump\":{\"act\":\"off\",\"age\":1651,\"cur\":73,\"e\":\"x.heat_pump\",\"max\":90,"
    "\"min\":61,\"s\":\"off\",\"t\":77},"
    "\"now\":\"2026-10-31T17:43:55.282308-06:00\","
    "\"outside\":{\"age\":51,\"e\":\"x.outside\",\"s\":\"51.3\"},"
    "\"shed_battery\":{\"age\":151,\"e\":\"x.shed_battery\",\"s\":\"99.8\"},"
    "\"shed_charging\":{\"age\":0,\"e\":\"x.shed_charging\",\"s\":\"-165\"},"
    "\"shed_outlook\":{\"age\":22,\"dawn\":63,\"e\":\"x.shed_outlook\",\"s\":\"OK\"},"
    "\"shed_solar\":{\"age\":3,\"e\":\"x.shed_solar\",\"s\":\"25.0\"},"
    "\"shop_battery\":{\"age\":286,\"e\":\"x.shop_battery\",\"s\":\"98.9\"},"
    "\"shop_inside\":{\"age\":121,\"e\":\"x.shop_inside\",\"hum\":\"43 %\",\"s\":\"67.5\"},"
    "\"shop_load\":{\"age\":8,\"e\":\"x.shop_load\",\"s\":\"618\"},"
    "\"shop_outlook\":{\"age\":5,\"dawn\":77,\"e\":\"x.shop_outlook\",\"s\":\"OK\"},"
    "\"shop_solar\":{\"age\":8,\"e\":\"x.shop_solar\",\"s\":\"192\"},"
    "\"sun\":\"above_horizon\"}";

/* The template's own reply, keys sorted, reads every role. */
static void test_model_template_reply(void)
{
    panel_state_t s;
    CHECK(parse(TEMPLATE_REPLY, &s));
    CHECK(s.missing == 0);
    CHECK(near(s.shop_battery.value, 98.9) && s.shop_battery.age_s == 286);
    CHECK(near(s.shop_load.value, 618) && near(s.shop_solar.value, 192));
    CHECK(s.shop_outlook == OUTLOOK_OK && near(s.shop_dawn.value, 77));
    CHECK(near(s.shed_charging.value, -165) && near(s.shed_dawn.value, 63));
    CHECK(near(s.outside.value, 51.3));
    CHECK_STR(s.condition, "partlycloudy");
    CHECK(near(s.car_battery.value, 75) && near(s.car_range.value, 243));
    CHECK(s.car_charging_w.known && near(s.car_charging_w.value, 0));
    CHECK(s.garage_present && s.garage == DOOR_CLOSED && !s.obstructed);
    CHECK(s.door_light.present && !s.door_light.on);
    CHECK(s.exhaust_fan.present && !s.exhaust_fan.on);
    CHECK(s.heat_pump_present && s.hvac == HVAC_OFF);
    CHECK(near(s.target.value, 77) && near(s.unit_temp.value, 73));
    CHECK(s.min_temp == 61 && s.max_temp == 90);
    CHECK(near(s.inside.value, 67.5) && near(s.humidity.value, 43));
    CHECK(s.sun_up && s.have_clock && s.utc_offset_s == -6 * 3600);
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
}

int main(void)
{
    test_template_body();
    test_model_template_reply();
    test_model_full();
    test_model_odd_values();
    test_model_missing_roles();
    test_model_bad_json();
    test_hvac_names();
    CHECK_DONE();
}
