/* Draws one of the shop panel's screens with the UI's own code and LVGL,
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
    static const char *const names[] = {
        "garage", "door light", "exhaust fan", "hvac mode", "set point", "open setup",
        "brightness", "view sighting", "view birds", "backlight", "close setup",
    };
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

static void tap(int x, int y)
{
    hold(x, y, 60);
}

/* ---- Pretend photos: the mockup's olive gradient with a dark shape ---- */

typedef struct {
    lv_image_dsc_t dsc;
    uint16_t *pixels;
} photo_t;

static uint16_t rgb565(int r, int g, int b)
{
    return (uint16_t)(((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3));
}

static void make_photo(photo_t *photo, int w, int h, int shade)
{
    photo->pixels = malloc((size_t)w * h * 2);
    for (int y = 0; y < h; y++) {
        for (int x = 0; x < w; x++) {
            /* 0..1 along the diagonal */
            float t = ((float)x / w * 0.35f + (float)y / h * 0.65f);
            int r, g, b;
            if (t < 0.45f) {
                float u = t / 0.45f;
                r = (int)(0x5b + (0x3e - 0x5b) * u);
                g = (int)(0x6b + (0x4a - 0x6b) * u);
                b = (int)(0x4a + (0x33 - 0x4a) * u);
            } else {
                float u = (t - 0.45f) / 0.55f;
                r = (int)(0x3e + (0x7a - 0x3e) * u);
                g = (int)(0x4a + (0x6a - 0x4a) * u);
                b = (int)(0x33 + (0x4f - 0x33) * u);
            }
            float dx = ((float)x / w - 0.53f) / 0.15f;
            float dy = ((float)y / h - 0.51f) / 0.21f;
            if (dx * dx + dy * dy < 1.0f) {
                r = 0x2b;
                g = 0x24;
                b = 0x19;
            }
            r = r * shade / 100;
            g = g * shade / 100;
            b = b * shade / 100;
            photo->pixels[y * w + x] = rgb565(r, g, b);
        }
    }
    memset(&photo->dsc, 0, sizeof(photo->dsc));
    photo->dsc.header.magic = LV_IMAGE_HEADER_MAGIC;
    photo->dsc.header.cf = LV_COLOR_FORMAT_RGB565;
    photo->dsc.header.w = (uint32_t)w;
    photo->dsc.header.h = (uint32_t)h;
    photo->dsc.header.stride = (uint32_t)w * 2;
    photo->dsc.data_size = (uint32_t)(w * h * 2);
    photo->dsc.data = (const uint8_t *)photo->pixels;
}

/* ---- Fixed data ---- */

static panel_state_t state;
static ui_link_t link_ok = {
    .wifi_ok = true, .ha_ok = true, .camera_ok = true, .host = "cyd-3404",
    .ip = "192.168.1.81", .version = "shop_panel 897e623", .wifi_note = "", .rssi = -58,
};
static wildlife_sighting_t sightings[3] = {
    {"Mule Deer", "back yard", "6:41 AM", "88%", "/thumb/13437", "/image/13437"},
    {"Wild Turkey", "driveway", "6:02 AM", "91%", "/thumb/13436", "/image/13436"},
    {"Red Fox", "north fence", "Oct 30, 11:48 PM", "74%", "/thumb/13435", "/image/13435"},
};
static wildlife_bird_t birds[4] = {
    {"Steller's Jay", "11:20 AM", "75%", "/species_photo/stejay"},
    {"Dark-eyed Junco", "10:52 AM", "81%", "/species_photo/daejun"},
    {"Common Raven", "9:14 AM", "68%", "/species_photo/comrav"},
    {"Mountain Chickadee", "8:03 AM", "77%", "/species_photo/mouchi"},
};
static photo_t thumb, full, bird;

static void show_home(const ui_link_t *link)
{
    ui_show_panel(&state, link, now_ms);
    ui_set_sightings(sightings, 3, birds, 4, link->camera_ok);
    ui_set_photo(0, UI_PHOTO_TILE, &thumb.dsc);
    run(800);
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
    make_photo(&thumb, 160, 120, 100);
    make_photo(&full, 640, 480, 100);
    make_photo(&bird, 200, 200, 80);
    link_ok.last_reply_ms = now_ms;

    ui_init(on_action, 80);
    run(100);

    if (strcmp(scene, "home") == 0) {
        show_home(&link_ok);
    } else if (strcmp(scene, "garage_armed") == 0) {
        show_home(&link_ok);
        tap(392, 52);
        run(1200 - 120);
    } else if (strcmp(scene, "door_light_pending") == 0) {
        show_home(&link_ok);
        tap(392, 106);
        run(300);
    } else if (strcmp(scene, "heat_pump_sheet") == 0) {
        show_home(&link_ok);
        tap(392, 222);
        run(400);
    } else if (strcmp(scene, "viewer") == 0) {
        show_home(&link_ok);
        tap(220, 175);
        run(100);
        ui_set_photo(0, UI_PHOTO_FULL, &full.dsc);
        run(400);
    } else if (strcmp(scene, "birds") == 0) {
        show_home(&link_ok);
        tap(220, 235);
        ui_set_photo(-1, UI_PHOTO_FULL, &bird.dsc);
        run(400);
    } else if (strcmp(scene, "settings") == 0) {
        show_home(&link_ok);
        hold(200, 11, 1100);
        run(400);
    } else if (strcmp(scene, "connecting") == 0) {
        ui_show_connecting("Wi-Fi connected", "HA 401 bad token", true);
        run(400);
    } else if (strcmp(scene, "setup") == 0) {
        ui_show_setup("CYD-Setup-3405", "192.168.1.81", true);
        run(400);
    } else if (strcmp(scene, "offline") == 0) {
        ui_link_t link = link_ok;
        link.ha_ok = false;
        link.camera_ok = false;
        link.last_reply_ms = (int64_t)now_ms - 6 * 60 * 1000;
        show_home(&link);
    } else if (strcmp(scene, "long_names") == 0) {
        snprintf(sightings[0].label, sizeof(sightings[0].label), "Black-capped Chickadee");
        snprintf(sightings[0].camera, sizeof(sightings[0].camera),
                 "north fence by the cottonwood");
        snprintf(birds[0].label, sizeof(birds[0].label), "Black-capped Chickadee");
        /* An older list first, so this one is new: the amber dot shows. */
        ui_show_panel(&state, &link_ok, now_ms);
        ui_set_sightings(sightings + 1, 2, birds, 4, true);
        show_home(&link_ok);
    } else if (strcmp(scene, "critical") == 0) {
        state.shop_outlook = OUTLOOK_CRITICAL;
        state.shop_battery.value = 18;
        state.shop_dawn.value = 4;
        state.shop_runtime_h.value = 0.6;
        state.shop_battery_w.value = -1430;
        show_home(&link_ok);
    } else if (strcmp(scene, "charging") == 0) {
        state.shop_battery.value = 64;
        state.shop_solar.value = 7412;
        state.shop_load.value = 2031;
        state.shop_battery_w.value = 5281;
        state.shop_runtime_h.value = 130;
        show_home(&link_ok);
    } else if (strcmp(scene, "unavailable") == 0) {
        /* HA can't reach the door light; the fan has no label. */
        state.door_light.known = false;
        state.exhaust_fan = (panel_switch_t){0};
        show_home(&link_ok);
    } else {
        fprintf(stderr, "unknown scene %s\n", scene);
        return 2;
    }

    lv_refr_now(display);
    write_bmp(argv[2]);
    return 0;
}
