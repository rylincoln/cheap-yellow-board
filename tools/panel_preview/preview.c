/* Draws one of the parents' panel's screens with the UI's own code and LVGL,
   from fixed data, and writes it as a 480x272 BMP: `preview <scene> <out>`.
   Taps go through a pretend touch screen, so a scene is reached the way a
   finger reaches it. build.sh runs every scene and converts to PNG. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "lvgl.h"
#include "panel_model.h"
#include "panel_reply.h"
#include "ui.h"

#define W 480
#define H 272

static uint16_t frame[W * H];
static uint32_t now_ms = 1000;
static lv_point_t touch_at;
static bool touching;

static uint32_t tick(void)
{
    return now_ms;
}

static void flush(lv_display_t *display, const lv_area_t *area, uint8_t *pixels)
{
    (void)area;
    (void)pixels;
    lv_display_flush_ready(display);
}

static void read_touch(lv_indev_t *indev, lv_indev_data_t *data)
{
    (void)indev;
    data->point = touch_at;
    data->state = touching ? LV_INDEV_STATE_PRESSED : LV_INDEV_STATE_RELEASED;
}

static void on_action(const ui_action_t *action)
{
    static const char *const names[] = {"open setup", "brightness", "backlight", "close setup"};
    fprintf(stderr, "  action: %s %d\n", names[action->kind], action->value);
}

/* Time passes in 10 ms steps, with the UI's tick as on the board. */
static void run(int ms)
{
    for (int t = 0; t < ms; t += 10) {
        now_ms += 10;
        ui_tick(now_ms);
        lv_timer_handler();
    }
}

static void hold(int x, int y, int ms)
{
    touch_at.x = x;
    touch_at.y = y;
    touching = true;
    run(ms);
    touching = false;
    run(60);
}

/* ---- Fixed data ---- */

static panel_state_t state;
static panel_memory_t memory;
static ui_link_t link_ok = {
    .wifi_ok = true, .ha_ok = true, .host = "cyd-3404", .ip = "192.168.1.81",
    .version = "parents_panel 897e623", .wifi_note = "", .rssi = -58,
};

/* 2026-11-29 09:41:00 at -07:00, on HA's clock. */
#define AT_9_41 1795970460

static panel_number_t known(double value)
{
    return (panel_number_t){.known = true, .value = value};
}

/* The reply arrives now, its battery data age_s old, with HA's clock at
   epoch; the board remembers it. */
static void reply(int64_t epoch, int age_s)
{
    state.now_epoch = epoch;
    state.battery.age_s = age_s;
    panel_memory_update(&memory, &state, now_ms);
}

static void show_home(const ui_link_t *link)
{
    ui_show_panel(&state, &memory, link, now_ms);
    run(1200);
}

static void write_bmp(const char *path)
{
    FILE *f = fopen(path, "wb");
    if (f == NULL) {
        perror(path);
        exit(1);
    }
    uint32_t row = W * 3, size = 54 + row * H;
    uint8_t header[54] = {'B', 'M'};
    header[2] = (uint8_t)size;
    header[3] = (uint8_t)(size >> 8);
    header[4] = (uint8_t)(size >> 16);
    header[10] = 54;
    header[14] = 40;
    header[18] = (uint8_t)W;
    header[19] = (uint8_t)(W >> 8);
    header[22] = (uint8_t)H;
    header[23] = (uint8_t)(H >> 8);
    header[26] = 1;
    header[28] = 24;
    fwrite(header, 1, sizeof(header), f);
    for (int y = H - 1; y >= 0; y--) {
        for (int x = 0; x < W; x++) {
            uint16_t p = frame[y * W + x];
            uint8_t r = (uint8_t)((p >> 11) * 255 / 31);
            uint8_t g = (uint8_t)(((p >> 5) & 0x3F) * 255 / 63);
            uint8_t b = (uint8_t)((p & 0x1F) * 255 / 31);
            uint8_t bgr[3] = {b, g, r};
            fwrite(bgr, 1, 3, f);
        }
    }
    fclose(f);
}

int main(int argc, char **argv)
{
    if (argc != 3) {
        fprintf(stderr, "usage: %s <scene> <out.bmp>\n", argv[0]);
        return 2;
    }
    const char *scene = argv[1];

    lv_init();
    lv_tick_set_cb(tick);
    lv_display_t *display = lv_display_create(W, H);
    lv_display_set_color_format(display, LV_COLOR_FORMAT_RGB565);
    lv_display_set_buffers(display, frame, NULL, sizeof(frame), LV_DISPLAY_RENDER_MODE_DIRECT);
    lv_display_set_flush_cb(display, flush);
    lv_indev_t *pointer = lv_indev_create();
    lv_indev_set_type(pointer, LV_INDEV_TYPE_POINTER);
    lv_indev_set_read_cb(pointer, read_touch);

    if (!panel_model_parse(PANEL_REPLY, strlen(PANEL_REPLY), &state)) {
        fprintf(stderr, "the fixture didn't parse\n");
        return 1;
    }
    link_ok.last_reply_ms = now_ms;
    state.nights = 11; /* a forecast that has learned, unless a scene says */

    ui_init(on_action, 80);
    run(100);

    if (strcmp(scene, "home") == 0) {
        reply(AT_9_41, 20);
        show_home(&link_ok);
    } else if (strcmp(scene, "night") == 0) {
        state.battery = known(87);
        state.solar = known(0);
        state.load = known(31);
        state.battery_w = known(-31);
        state.sun_up = false;
        state.dawn = known(81);
        reply(AT_9_41 + 12 * 3600, 30);
        show_home(&link_ok);
    } else if (strcmp(scene, "marginal") == 0) {
        state.battery = known(41);
        state.solar = known(0);
        state.load = known(412);
        state.battery_w = known(-418);
        state.outlook = OUTLOOK_MARGINAL;
        state.dawn = known(25);
        reply(AT_9_41 + 10 * 3600, 30);
        show_home(&link_ok);
    } else if (strcmp(scene, "critical") == 0) {
        state.battery = known(22);
        state.solar = known(0);
        state.load = known(1430);
        state.battery_w = known(-1436);
        state.outlook = OUTLOOK_CRITICAL;
        state.dawn = known(4);
        reply(AT_9_41 + 10 * 3600, 30);
        show_home(&link_ok);
    } else if (strcmp(scene, "learning") == 0) {
        state.nights = 0;
        reply(AT_9_41, 20);
        show_home(&link_ok);
    } else if (strcmp(scene, "no_forecast") == 0) {
        state.outlook = OUTLOOK_UNKNOWN;
        state.dawn = (panel_number_t){0};
        reply(AT_9_41, 20);
        show_home(&link_ok);
    } else if (strcmp(scene, "stale") == 0) {
        /* HA answers, but has heard nothing new for 15 minutes. */
        reply(AT_9_41 + 15 * 60, 15 * 60);
        show_home(&link_ok);
    } else if (strcmp(scene, "no_wifi") == 0) {
        reply(AT_9_41, 0);
        run(4 * 60 * 1000);
        ui_link_t link = link_ok;
        link.wifi_ok = false;
        link.ha_ok = false;
        show_home(&link);
    } else if (strcmp(scene, "ha_offline") == 0) {
        reply(AT_9_41, 0);
        run(2 * 60 * 1000);
        ui_link_t link = link_ok;
        link.ha_ok = false;
        show_home(&link);
    } else if (strcmp(scene, "inverter_offline") == 0) {
        reply(AT_9_41, 0);
        run(5 * 60 * 1000);
        /* HA keeps re-writing the cloud's last values, so they look young. */
        state.cloud_ok = false;
        reply(AT_9_41 + 5 * 60, 0);
        show_home(&link_ok);
    } else if (strcmp(scene, "solar_unavailable") == 0) {
        /* Only solar drops out: it greys, the rest stays live. */
        reply(AT_9_41, 20);
        state.solar = (panel_number_t){0};
        reply(AT_9_41 + 15, 5);
        show_home(&link_ok);
    } else if (strcmp(scene, "never_known") == 0) {
        /* The inverter has been unavailable since the board started. */
        state.battery = (panel_number_t){0};
        state.solar = (panel_number_t){0};
        state.load = (panel_number_t){0};
        state.battery_w = (panel_number_t){0};
        state.outlook = OUTLOOK_UNKNOWN;
        state.dawn = (panel_number_t){0};
        reply(AT_9_41, 0);
        show_home(&link_ok);
    } else if (strcmp(scene, "full") == 0) {
        /* The widest values together. */
        state.battery = known(100);
        state.solar = known(12345);
        state.load = known(1234);
        state.battery_w = known(-1500);
        reply(AT_9_41, 20);
        show_home(&link_ok);
    } else if (strcmp(scene, "settings") == 0) {
        reply(AT_9_41, 20);
        show_home(&link_ok);
        hold(240, 236, 2100);
        run(400);
    } else if (strcmp(scene, "short_hold") == 0) {
        /* A hold of a second and a half leaves the home screen up. */
        reply(AT_9_41, 20);
        show_home(&link_ok);
        hold(240, 236, 1500);
        run(400);
    } else if (strcmp(scene, "connecting") == 0) {
        ui_show_connecting("Wi-Fi connected", "HA 401 bad token", true);
        run(400);
    } else if (strcmp(scene, "setup_closed") == 0) {
        /* Setup opened from the panel, then given up on: home again. */
        reply(AT_9_41, 20);
        show_home(&link_ok);
        ui_show_setup("CYD-Setup-3405", "192.168.1.81", true);
        run(400);
        ui_leave_setup();
        run(400);
    } else if (strcmp(scene, "setup") == 0) {
        ui_show_setup("CYD-Setup-3405", "192.168.1.81", true);
        run(400);
    } else {
        fprintf(stderr, "unknown scene %s\n", scene);
        return 2;
    }

    lv_refr_now(display);
    write_bmp(argv[2]);
    return 0;
}
