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

static void whole(double value, const char *want)
{
    char out[8];
    panel_number_t n = number(value);
    format_whole(&n, out, sizeof(out));
    CHECK_STR(out, want);
}

static void test_format_whole(void)
{
    char out[8];
    whole(86.6, "87");
    whole(100, "100");
    whole(0, "0");
    format_whole(&UNKNOWN, out, sizeof(out));
    CHECK_STR(out, "--");
}

/* Battery data that was fresh at 9:41 local (-07:00), on the board's
   clock at 1,000,000 ms. */
static panel_memory_t data_at(int64_t epoch, bool clock)
{
    return (panel_memory_t){.battery = number(87),
                            .have_data = true,
                            .data_ms = 1000000,
                            .data_epoch = clock ? epoch : 0,
                            .utc_offset_s = -25200};
}

/* 2026-11-29 09:41:00 at -07:00. */
#define AT_9_41 1795970460

static void age(int64_t after_ms, bool clock, const char *want)
{
    char out[32];
    panel_memory_t m = data_at(AT_9_41, clock);
    format_age(&m, 1000000 + after_ms, out, sizeof(out));
    CHECK_STR(out, want);
}

static void test_format_age(void)
{
    age(0, true, "Updated just now");
    age(59000, true, "Updated just now");
    age(60000, true, "Updated 1 min ago");
    age(59 * 60000 + 59000, true, "Updated 59 min ago");
    age(60 * 60000, true, "Updated at 9:41");
    age(2 * 3600000, false, "Updated 2 h ago");
    age(60 * 60000, false, "Updated 1 h ago");
    age(-5000, true, "Updated just now"); /* HA's clock a little ahead */
    panel_memory_t none = {0};
    char out[32] = "x";
    format_age(&none, 1000000, out, sizeof(out));
    CHECK_STR(out, "");
}

static void data_time(int64_t epoch, bool clock, const char *want)
{
    char out[8] = "x";
    panel_memory_t m = data_at(epoch, clock);
    format_data_time(&m, out, sizeof(out));
    CHECK_STR(out, want);
}

static void test_format_data_time(void)
{
    data_time(AT_9_41, true, "9:41");
    data_time(AT_9_41 + 11 * 3600 + 24 * 60, true, "9:05");  /* 21:05 */
    data_time(AT_9_41 + 14 * 3600 + 49 * 60, true, "12:30"); /* 0:30 */
    data_time(AT_9_41 + 2 * 3600 + 19 * 60, true, "12:00");  /* noon */
    data_time(AT_9_41, false, "");
    panel_memory_t none = {0};
    char out[8] = "x";
    format_data_time(&none, out, sizeof(out));
    CHECK_STR(out, "");
}

int main(void)
{
    test_format_watts();
    test_format_whole();
    test_format_age();
    test_format_data_time();
    CHECK_DONE();
}
