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
    CHECK(s.battery.known && near(s.battery.value, 99));
    CHECK(s.battery.age_s == 39);
    CHECK(s.solar.known && near(s.solar.value, 1214));
    CHECK(s.load.known && near(s.load.value, 31));
    CHECK(s.battery_w.known && near(s.battery_w.value, 1103));
    CHECK(s.outlook == OUTLOOK_OK);
    CHECK(s.dawn.known && near(s.dawn.value, 93));
    CHECK(s.floor.known && near(s.floor.value, 15));
    CHECK(s.nights == 0);
    CHECK(s.cloud_known && s.cloud_ok);
    CHECK(s.sun_up);
    CHECK(s.have_clock && s.utc_offset_s == -25200);
    CHECK(s.now_epoch == 1795970112); /* 2026-11-29 16:35:12 UTC */
    CHECK(s.missing == 0);
}

/* A battery HA can't read is not known, and reads 0 nowhere it could be
   shown as a number. */
static void test_model_unavailable_battery(void)
{
    static const char REPLY[] =
        "{\"parents_battery\": {\"age\": 5, \"e\": \"x\", \"s\": \"unavailable\"}, "
        "\"parents_load\": {\"age\": 5, \"e\": \"x\", \"s\": \"\"}, "
        "\"parents_solar\": {\"age\": 5, \"e\": \"x\", \"s\": \"unknown\"}, "
        "\"sun\": \"below_horizon\"}";
    panel_state_t s;
    CHECK(parse(REPLY, &s));
    CHECK(!s.battery.known);
    CHECK(s.battery.value == 0);
    CHECK(!s.load.known && !s.solar.known);
    CHECK(!s.sun_up);
    CHECK(!s.have_clock);
}

static void test_model_missing_role(void)
{
    char without[sizeof(PANEL_REPLY)];
    remove_member(PANEL_REPLY, "parents_cloud", without, sizeof(without));
    panel_state_t s;
    CHECK(parse(without, &s));
    CHECK(s.missing == 1u << role_index("parents_cloud"));
    CHECK(!s.cloud_known && !s.cloud_ok);
    CHECK(s.battery.known);
    char neither[sizeof(PANEL_REPLY)];
    remove_member(without, "parents_outlook", neither, sizeof(neither));
    CHECK(parse(neither, &s));
    CHECK(s.missing == ((1u << role_index("parents_cloud")) | (1u << role_index("parents_outlook"))));
    CHECK(s.outlook == OUTLOOK_UNKNOWN && !s.dawn.known && s.nights == -1);
    CHECK(role_index("parents_battery") == 0 && role_index("parents_cloud") == PANEL_ROLE_COUNT - 1);
}

static outlook_t outlook_of(const char *state)
{
    char reply[160];
    snprintf(reply, sizeof(reply),
             "{\"parents_outlook\": {\"age\": 1, \"e\": \"x\", \"s\": \"%s\"}}", state);
    panel_state_t s;
    CHECK(parse(reply, &s));
    return s.outlook;
}

static void test_model_outlook_words(void)
{
    CHECK(outlook_of("OK") == OUTLOOK_OK);
    CHECK(outlook_of("Marginal") == OUTLOOK_MARGINAL);
    CHECK(outlook_of("Critical") == OUTLOOK_CRITICAL);
    CHECK(outlook_of("unknown") == OUTLOOK_UNKNOWN);
    CHECK(outlook_of("unavailable") == OUTLOOK_UNKNOWN);
    CHECK(outlook_of("Banana") == OUTLOOK_UNKNOWN);
}

static int nights_of(const char *member)
{
    char reply[160];
    snprintf(reply, sizeof(reply),
             "{\"parents_outlook\": {\"age\": 1, \"e\": \"x\", %s\"s\": \"OK\"}}", member);
    panel_state_t s;
    CHECK(parse(reply, &s));
    return s.nights;
}

static void test_model_nights_odd(void)
{
    CHECK(nights_of("\"nights\": null, ") == -1);
    CHECK(nights_of("\"nights\": \"None\", ") == -1);
    CHECK(nights_of("") == -1);
    CHECK(nights_of("\"nights\": 11, ") == 11);
    CHECK(nights_of("\"nights\": \"2\", ") == 2);
}

static void cloud_of(const char *state, bool *known, bool *ok)
{
    char reply[160];
    snprintf(reply, sizeof(reply),
             "{\"parents_cloud\": {\"age\": 1, \"e\": \"x\", \"s\": \"%s\"}}", state);
    panel_state_t s;
    CHECK(parse(reply, &s));
    *known = s.cloud_known;
    *ok = s.cloud_ok;
}

static void test_model_cloud(void)
{
    bool known, ok;
    cloud_of("normal", &known, &ok);
    CHECK(known && ok);
    cloud_of("offline", &known, &ok);
    CHECK(known && !ok);
    cloud_of("unavailable", &known, &ok);
    CHECK(!known && !ok);
    cloud_of("", &known, &ok);
    CHECK(!known && !ok);
}

static void test_model_bad_json(void)
{
    panel_state_t s;
    memset(&s, 0x5A, sizeof(s));
    panel_state_t before = s;
    CHECK(!panel_model_parse(PANEL_REPLY, 200, &s));
    CHECK(memcmp(&s, &before, sizeof(s)) == 0);
    CHECK(!parse("[1,2]", &s));
    CHECK(!parse("", &s));
    CHECK(memcmp(&s, &before, sizeof(s)) == 0);
}

/* The body is one JSON object whose template names every role's label, and
   the Jinja has no double quote or backslash to break the JSON around it. */
static void test_template_roles(void)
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
    CHECK(strstr(jinja, "'parents_outlook': {'dawn': 'projected_dawn_soc'") != NULL);
    CHECK(strstr(jinja, "'nights': 'nights_recorded'") != NULL);
    CHECK(strstr(jinja, "'floor': 'reserve_floor'") != NULL);
    CHECK(strstr(jinja, "sun.sun") != NULL);
    CHECK(strstr(jinja, "shop") == NULL); /* the panel is the parents' alone */
}

int main(void)
{
    test_template_roles();
    test_model_full();
    test_model_unavailable_battery();
    test_model_missing_role();
    test_model_outlook_words();
    test_model_nights_odd();
    test_model_cloud();
    test_model_bad_json();
    CHECK_DONE();
}
