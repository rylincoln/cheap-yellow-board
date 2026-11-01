#include "check.h"
#include "panel_format.h"

static panel_number_t number(double value)
{
    return (panel_number_t){.known = true, .value = value};
}

static const panel_number_t UNKNOWN = {.known = false};

static void watts(double value, const char *want)
{
    char out[16];
    panel_number_t n = number(value);
    format_watts(&n, out, sizeof(out));
    CHECK_STR(out, want);
}

static void test_format_watts(void)
{
    char out[16];
    watts(0, "0 W");
    watts(999, "999 W");
    watts(1000, "1,000 W");
    watts(12345, "12,345 W");
    watts(-1430, "-1,430 W");
    watts(-0.4, "0 W");
    watts(2103.6, "2,104 W");
    format_watts(&UNKNOWN, out, sizeof(out));
    CHECK_STR(out, "--");
    format_watts(&(panel_number_t){.known = true, .value = 12345}, out, 6);
    CHECK(strlen(out) == 5); /* cut to fit, still terminated */
}

static void test_format_percent(void)
{
    char out[8];
    format_percent(&(panel_number_t){.known = true, .value = 99.4}, out, sizeof(out));
    CHECK_STR(out, "99%");
    format_percent(&(panel_number_t){.known = true, .value = 99.6}, out, sizeof(out));
    CHECK_STR(out, "100%");
    format_percent(&UNKNOWN, out, sizeof(out));
    CHECK_STR(out, "--");
}

static void test_format_degrees(void)
{
    char out[12];
    format_degrees(&(panel_number_t){.known = true, .value = 53.6}, 0, out, sizeof(out));
    CHECK_STR(out, "54\xC2\xB0");
    format_degrees(&(panel_number_t){.known = true, .value = 66.65}, 1, out, sizeof(out));
    CHECK_STR(out, "66.7\xC2\xB0");
    format_degrees(&(panel_number_t){.known = true, .value = -3.25}, 1, out, sizeof(out));
    CHECK_STR(out, "-3.3\xC2\xB0");
    format_degrees(&(panel_number_t){.known = true, .value = -0.2}, 0, out, sizeof(out));
    CHECK_STR(out, "0\xC2\xB0");
    format_degrees(&UNKNOWN, 0, out, sizeof(out));
    CHECK_STR(out, "--");
}

static void condition(const char *ha, const char *want)
{
    char out[24];
    format_condition(ha, out, sizeof(out));
    CHECK_STR(out, want);
}

static void test_format_condition(void)
{
    condition("partlycloudy", "partly cloudy");
    condition("clear-night", "clear");
    condition("lightning-rainy", "storms");
    condition("snowy-rainy", "sleet");
    condition("windy-variant", "windy");
    condition("exceptional", "alert");
    condition("sunny", "sunny");
    condition("some-new-one", "some new one");
    condition("", "");
}

static void clock_at(int64_t epoch, int64_t since_ms, const char *want)
{
    panel_state_t s = {.have_clock = true, .now_epoch = epoch, .utc_offset_s = -21600};
    char out[8];
    format_clock(&s, since_ms, out, sizeof(out));
    CHECK_STR(out, want);
}

static void test_format_clock(void)
{
    panel_state_t none = {.have_clock = false};
    char out[8] = "x";
    format_clock(&none, 0, out, sizeof(out));
    CHECK_STR(out, "");
    clock_at(1793475065, 0, "1:31");       /* 13:31:05 at -06:00 */
    clock_at(1793475065, 60000, "1:32");
    clock_at(1793513100, 0, "12:05");      /* 00:05 */
    clock_at(1793513100 - 3600, 0, "11:05");
}

static void test_format_car(void)
{
    panel_state_t s = {.car_battery = {.known = true, .value = 80},
                       .car_range = {.known = true, .value = 257}};
    char out[24];
    format_car(&s, out, sizeof(out));
    CHECK_STR(out, "80% \xC2\xB7 257 mi");
    s.car_range.known = false;
    format_car(&s, out, sizeof(out));
    CHECK_STR(out, "80%");
    s.car_battery.known = false;
    format_car(&s, out, sizeof(out));
    CHECK_STR(out, "--");
}

static void hours(double value, const char *want)
{
    char out[16];
    panel_number_t n = number(value);
    format_hours(&n, out, sizeof(out));
    CHECK_STR(out, want);
}

static void test_format_hours(void)
{
    char out[16];
    hours(51.7, "52 h");
    hours(1, "1 h");
    hours(0.75, "45 min");
    hours(0, "0 min");
    hours(-2, "0 min");
    hours(99.4, "99 h");
    hours(130, "5 days");
    format_hours(&UNKNOWN, out, sizeof(out));
    CHECK_STR(out, "--");
}

/* Which way the battery's power goes, with a dead band for the shunt's
   noise around zero. */
static void test_battery_flow(void)
{
    CHECK_STR(battery_flow_word(&(panel_number_t){.known = true, .value = -614}), "Draining");
    CHECK_STR(battery_flow_word(&(panel_number_t){.known = true, .value = 1200}), "Charging");
    CHECK_STR(battery_flow_word(&(panel_number_t){.known = true, .value = 12}), "Resting");
    CHECK_STR(battery_flow_word(&(panel_number_t){.known = true, .value = -24}), "Resting");
    CHECK_STR(battery_flow_word(&UNKNOWN), "Battery");
}

int main(void)
{
    test_format_hours();
    test_battery_flow();
    test_format_watts();
    test_format_percent();
    test_format_degrees();
    test_format_condition();
    test_format_clock();
    test_format_car();
    CHECK_DONE();
}
