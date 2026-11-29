/* The home screen: the status bar, the shop's battery card, the camera and
   the controls, at the rects of the spec's layout table. */
#include <stdio.h>
#include <string.h>

#include "ui_internal.h"

#define RING 76
#define STAT_X 98 /* the readings beside the ring */
#define STAT_W 92
#define THUMB_W 132
#define THUMB_H 82
#define TEXT_X (THUMB_W + 8)
#define TEXT_W 142
#define GARAGE_BAR_W 140
#define CAR_CHARGING_W 50
#define LOW_BATTERY 20

/* One reading beside the ring: an icon and a word above its value. */
typedef struct {
    lv_obj_t *title, *value;
    ui_span_t icon, word;
    uint32_t icon_color;
} stat_t;

typedef struct {
    lv_obj_t *card, *arc, *percent, *dawn;
    ui_span_t number, sign;
    stat_t solar, load, flow, runtime;
    int target; /* the percent the ring is heading for; -1 unknown */
} power_card_t;

typedef struct {
    lv_obj_t *tile, *sw, *no_state;
    toggle_t *toggle;
    ui_action_kind_t action;
} switch_tile_t;

static struct {
    lv_obj_t *screen;
    lv_obj_t *bar_left, *car_chip, *car_label, *offline_pill, *dot;
    power_card_t shop;
    lv_obj_t *camera, *camera_title, *thumb_box, *thumb, *thumb_top, *placeholder, *new_dot;
    lv_obj_t *name, *where_camera, *where_time, *heard_title, *heard_bird;
    lv_obj_t *garage, *garage_title, *garage_state, *garage_chip, *garage_chip_label,
        *garage_track, *garage_fill;
    lv_point_t garage_press; /* where the press on the garage card began */
    switch_tile_t door_light, exhaust_fan;
    lv_obj_t *heat, *heat_title, *heat_temps, *heat_set;
    ui_span_t heat_temp, heat_inside;
    bool armed_shown;
    int64_t refreshed_at;
} h;

/* ---- Small helpers ---- */

static bool stale(const panel_number_t *n)
{
    return panel_stale(n, ui.now_ms - ui.link.last_reply_ms);
}

static uint32_t tint(const panel_number_t *n, uint32_t color)
{
    return stale(n) ? UI_STALE : color;
}

static void set_font(lv_obj_t *obj, const lv_font_t *font)
{
    if (lv_obj_get_style_text_font(obj, 0) != font) {
        lv_obj_set_style_text_font(obj, font, 0);
    }
}

static void set_opa(lv_obj_t *obj, lv_opa_t opa)
{
    if (lv_obj_get_style_opa(obj, 0) != opa) {
        lv_obj_set_style_opa(obj, opa, 0);
    }
}

static void set_hidden(lv_obj_t *obj, bool hidden)
{
    if (lv_obj_has_flag(obj, LV_OBJ_FLAG_HIDDEN) != hidden) {
        if (hidden) {
            lv_obj_add_flag(obj, LV_OBJ_FLAG_HIDDEN);
        } else {
            lv_obj_remove_flag(obj, LV_OBJ_FLAG_HIDDEN);
        }
    }
}

/* first, then second right after it, within width: first gives way, with an
   ellipsis, so second (a time) always shows whole. */
static void fit_pair(lv_obj_t *first, lv_obj_t *second, const char *a, const char *b, int32_t x,
                     int32_t width)
{
    const lv_font_t *font_a = lv_obj_get_style_text_font(first, 0);
    const lv_font_t *font_b = lv_obj_get_style_text_font(second, 0);
    int32_t wb = lv_text_get_width(b, (uint32_t)strlen(b), font_b, 0);
    int32_t wa = lv_text_get_width(a, (uint32_t)strlen(a), font_a, 0) + 1;
    if (wa > width - wb) {
        wa = width - wb > 0 ? width - wb : 0;
    }
    ui_set_text(first, a);
    if (lv_obj_get_style_width(first, 0) != wa) {
        lv_obj_set_width(first, wa);
    }
    ui_set_text(second, b);
    lv_obj_set_x(second, x + wa);
}

/* A tap anywhere else while the garage is armed only disarms it. */
static bool disarmed_garage(void)
{
    if (garage_arm_armed(&ui.garage, ui.now_ms)) {
        garage_arm_cancel(&ui.garage);
        ui_home_refresh();
        return true;
    }
    return false;
}

static lv_obj_t *tap_area(lv_obj_t *parent, int32_t x, int32_t y, int32_t w, int32_t hgt,
                          lv_event_cb_t on_click)
{
    lv_obj_t *area = ui_box(parent);
    lv_obj_set_pos(area, x, y);
    lv_obj_set_size(area, w, hgt);
    lv_obj_add_flag(area, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_radius(area, 6, 0);
    lv_obj_set_style_bg_color(area, lv_color_hex(0x252932), LV_STATE_PRESSED);
    lv_obj_set_style_bg_opa(area, LV_OPA_COVER, LV_STATE_PRESSED);
    lv_obj_add_event_cb(area, on_click, LV_EVENT_CLICKED, NULL);
    return area;
}

static lv_obj_t *dot(lv_obj_t *parent, int32_t size, uint32_t color)
{
    lv_obj_t *d = ui_box(parent);
    lv_obj_set_size(d, size, size);
    lv_obj_set_style_radius(d, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(d, lv_color_hex(color), 0);
    lv_obj_set_style_bg_opa(d, LV_OPA_COVER, 0);
    return d;
}

/* ---- Status bar ---- */

static void create_bar(void)
{
    lv_obj_t *bar = ui_box(h.screen);
    lv_obj_set_size(bar, UI_W, 22);
    ui_add_settings_press(bar);

    h.bar_left = ui_label(bar, &ui_font_12, UI_SECONDARY, "");
    lv_obj_align(h.bar_left, LV_ALIGN_LEFT_MID, 10, 0);

    /* Packed to the right of a fixed box: a box sized to its content came
       out narrower than the chip once the chip's text changed. */
    lv_obj_t *right = ui_box(bar);
    lv_obj_set_size(right, 280, 22);
    lv_obj_set_flex_flow(right, LV_FLEX_FLOW_ROW);
    lv_obj_set_flex_align(right, LV_FLEX_ALIGN_END, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);
    lv_obj_set_style_pad_column(right, 8, 0);
    lv_obj_align(right, LV_ALIGN_RIGHT_MID, -10, 0);

    h.car_chip = ui_box(right);
    lv_obj_add_style(h.car_chip, &ui_style_chip, 0);
    lv_obj_set_size(h.car_chip, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    h.car_label = ui_label(h.car_chip, &ui_font_12, UI_TEXT, "");

    h.offline_pill = ui_box(right);
    lv_obj_add_style(h.offline_pill, &ui_style_chip, 0);
    lv_obj_set_style_bg_color(h.offline_pill, lv_color_hex(UI_AMBER_DEEP), 0);
    lv_obj_set_size(h.offline_pill, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    ui_label(h.offline_pill, &ui_font_12, UI_AMBER_TEXT, "HA offline");

    h.dot = dot(right, 8, UI_GREEN);
}

static void refresh_bar(void)
{
    const panel_state_t *s = &ui.state;
    char clock[16], degrees[16], words[24], line[64];
    format_clock(s, ui.now_ms - ui.link.last_reply_ms, clock, sizeof(clock));
    format_degrees(&s->outside, 0, degrees, sizeof(degrees));
    format_condition(s->condition, words, sizeof(words));
    snprintf(line, sizeof(line), "%s%s%s%s%s", clock, clock[0] ? "  \xC2\xB7  " : "", degrees,
             words[0] ? " " : "", words);
    ui_set_text(h.bar_left, line);

    bool have_car = s->car_battery.known || s->car_range.known;
    set_hidden(h.car_chip, !have_car);
    if (have_car) {
        char car[32], chip[48];
        format_car(s, car, sizeof(car));
        bool charging = s->car_charging_w.known && s->car_charging_w.value > CAR_CHARGING_W;
        snprintf(chip, sizeof(chip), ICON_CAR " %s%s", car, charging ? "  " ICON_ZAP : "");
        ui_set_text(h.car_label, chip);
        ui_set_color(h.car_label, tint(&s->car_battery, UI_TEXT));
    }

    set_hidden(h.offline_pill, ui.link.ha_ok);
    bool fine = ui.link.wifi_ok && ui.link.ha_ok;
    lv_color_t dot_color = lv_color_hex(fine ? UI_GREEN : UI_AMBER);
    if (!lv_color_eq(lv_obj_get_style_bg_color(h.dot, 0), dot_color)) {
        lv_obj_set_style_bg_color(h.dot, dot_color, 0);
    }
}

/* ---- The shop's battery ---- */

static void ring_exec(void *var, int32_t value)
{
    power_card_t *p = var;
    char number[8];
    lv_arc_set_value(p->arc, value);
    snprintf(number, sizeof(number), "%d", (int)value);
    ui_span_set(&p->number, number);
}

static void create_stat(stat_t *stat, lv_obj_t *card, int32_t x, int32_t y, const char *icon,
                        uint32_t icon_color, const char *word)
{
    stat->title = ui_spangroup(card);
    ui_span_add(&stat->icon, stat->title, &ui_font_12, icon_color, icon);
    ui_span_add(&stat->word, stat->title, &ui_font_12, UI_SECONDARY, word);
    stat->icon_color = icon_color;
    lv_obj_set_pos(stat->title, x, y);
    stat->value = ui_label(card, &ui_font_semibold_20, UI_TEXT, "--");
    ui_label_dot(stat->value, STAT_W);
    lv_obj_set_pos(stat->value, x, y + 15);
}

static void create_power_card(power_card_t *p)
{
    p->card = ui_card(h.screen, 8, 24, 298, 118);
    lv_obj_set_style_pad_top(p->card, 7, 0);
    lv_obj_set_style_pad_hor(p->card, 10, 0);
    lv_obj_t *t = ui_label(p->card, &ui_font_12, UI_SECONDARY, ICON_HOUSE "  Shop");
    lv_obj_set_pos(t, 0, 0);
    p->dawn = ui_label(p->card, &ui_font_12, UI_SECONDARY, "");
    lv_obj_align(p->dawn, LV_ALIGN_TOP_RIGHT, 0, 0);

    p->arc = lv_arc_create(p->card);
    lv_obj_remove_style_all(p->arc);
    lv_obj_remove_flag(p->arc, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_size(p->arc, RING, RING);
    lv_obj_set_pos(p->arc, 0, 23);
    lv_obj_set_style_arc_width(p->arc, 7, LV_PART_MAIN);
    lv_obj_set_style_arc_color(p->arc, lv_color_hex(UI_TRACK), LV_PART_MAIN);
    lv_obj_set_style_arc_width(p->arc, 7, LV_PART_INDICATOR);
    lv_obj_set_style_arc_color(p->arc, lv_color_hex(UI_GREEN), LV_PART_INDICATOR);
    lv_obj_set_style_arc_rounded(p->arc, true, LV_PART_INDICATOR);
    lv_arc_set_rotation(p->arc, 270);
    lv_arc_set_bg_angles(p->arc, 0, 360);
    lv_arc_set_range(p->arc, 0, 100);
    lv_arc_set_value(p->arc, 0);
    p->target = -1;

    p->percent = ui_spangroup(p->arc);
    ui_span_add(&p->number, p->percent, &ui_font_semibold_20, UI_TEXT, "--");
    ui_span_add(&p->sign, p->percent, &ui_font_12, UI_SECONDARY, "");
    lv_obj_center(p->percent);

    create_stat(&p->solar, p->card, STAT_X, 21, ICON_SUN, UI_AMBER, "  Solar");
    create_stat(&p->load, p->card, STAT_X + STAT_W, 21, ICON_ZAP, UI_BLUE, "  Load");
    create_stat(&p->flow, p->card, STAT_X, 62, ICON_BATTERY_MEDIUM, UI_SECONDARY, "  Battery");
    create_stat(&p->runtime, p->card, STAT_X + STAT_W, 62, ICON_HOURGLASS, UI_SECONDARY,
                "  To reserve");
}

static void refresh_ring(power_card_t *p, const panel_number_t *battery)
{
    int target = battery->known ? (int)(battery->value + 0.5) : -1;
    target = target > 100 ? 100 : target;
    uint32_t color = !battery->known        ? UI_TRACK
                     : stale(battery)       ? UI_STALE
                     : target <= LOW_BATTERY ? UI_AMBER
                                            : UI_GREEN;
    lv_color_t c = lv_color_hex(color);
    if (!lv_color_eq(lv_obj_get_style_arc_color(p->arc, LV_PART_INDICATOR), c)) {
        lv_obj_set_style_arc_color(p->arc, c, LV_PART_INDICATOR);
    }
    ui_span_color(&p->number, tint(battery, UI_TEXT));
    if (target == p->target) {
        return;
    }
    lv_anim_delete(p, ring_exec);
    if (target < 0) {
        lv_arc_set_value(p->arc, 0);
        ui_span_set(&p->number, "--");
        ui_span_set(&p->sign, "");
    } else {
        int from = p->target < 0 ? 0 : lv_arc_get_value(p->arc);
        ui_span_set(&p->sign, "%");
        lv_anim_t anim;
        lv_anim_init(&anim);
        lv_anim_set_var(&anim, p);
        lv_anim_set_values(&anim, from, target);
        lv_anim_set_duration(&anim, UI_ANIM_MS);
        lv_anim_set_path_cb(&anim, lv_anim_path_ease_out);
        lv_anim_set_exec_cb(&anim, ring_exec);
        lv_anim_start(&anim);
        ring_exec(p, from);
    }
    p->target = target;
}

static void refresh_stat(stat_t *stat, const panel_number_t *n, const char *text,
                         uint32_t value_color)
{
    bool grey = stale(n);
    ui_set_text(stat->value, text);
    ui_set_color(stat->value, grey ? UI_STALE : value_color);
    ui_span_color(&stat->icon, grey ? UI_STALE : stat->icon_color);
    ui_span_color(&stat->word, grey ? UI_STALE : UI_SECONDARY);
}

static void refresh_power_card(power_card_t *p, const panel_state_t *s)
{
    refresh_ring(p, &s->shop_battery);

    char text[24];
    format_watts(&s->shop_solar, text, sizeof(text));
    refresh_stat(&p->solar, &s->shop_solar, text, UI_TEXT);
    format_watts(&s->shop_load, text, sizeof(text));
    refresh_stat(&p->load, &s->shop_load, text, UI_TEXT);

    /* Which way, in the word; how much, in the number. */
    panel_number_t flow = s->shop_battery_w;
    flow.value = flow.value < 0 ? -flow.value : flow.value;
    format_watts(&flow, text, sizeof(text));
    bool charging = s->shop_battery_w.known && s->shop_battery_w.value > BATTERY_IDLE_W;
    char word[16];
    snprintf(word, sizeof(word), "  %s", battery_flow_word(&s->shop_battery_w));
    ui_span_set(&p->flow.word, word);
    ui_span_set(&p->flow.icon, charging ? ICON_BATTERY_CHARGING : ICON_BATTERY_MEDIUM);
    p->flow.icon_color = charging ? UI_GREEN : UI_SECONDARY;
    refresh_stat(&p->flow, &s->shop_battery_w, text, charging ? UI_GREEN_TEXT : UI_TEXT);

    format_hours(&s->shop_runtime_h, text, sizeof(text));
    refresh_stat(&p->runtime, &s->shop_runtime_h, text, UI_TEXT);

    char percent[8], line[32];
    format_percent(&s->shop_dawn, percent, sizeof(percent));
    snprintf(line, sizeof(line), ICON_SUNRISE "  %s at dawn", percent);
    ui_set_text(p->dawn, line);
    uint32_t color = s->shop_outlook == OUTLOOK_OK         ? UI_GREEN_TEXT
                     : s->shop_outlook == OUTLOOK_CRITICAL ? UI_RED
                     : s->shop_outlook == OUTLOOK_OTHER    ? UI_AMBER_TEXT
                                                           : UI_SECONDARY;
    ui_set_color(p->dawn, tint(&s->shop_dawn, color));
}

/* ---- Camera ---- */

static void sighting_clicked(lv_event_t *event)
{
    (void)event;
    if (!disarmed_garage() && ui.sighting_count > 0) {
        ui_viewer_open(0);
    }
}

static void heard_clicked(lv_event_t *event)
{
    (void)event;
    if (!disarmed_garage() && ui.bird_count > 0) {
        ui_birds_open();
    }
}

static void create_camera(void)
{
    h.camera = ui_card(h.screen, 8, 148, 298, 116);
    lv_obj_set_style_pad_all(h.camera, 8, 0);
    h.camera_title = ui_label(h.camera, &ui_font_12, UI_SECONDARY, "");
    lv_obj_set_pos(h.camera_title, 0, -1);

    tap_area(h.camera, TEXT_X - 6, 14, TEXT_W + 12, 47, sighting_clicked);
    tap_area(h.camera, TEXT_X - 6, 61, TEXT_W + 12, 42, heard_clicked);

    h.thumb_box = ui_box(h.camera);
    lv_obj_set_pos(h.thumb_box, 0, 18);
    lv_obj_set_size(h.thumb_box, THUMB_W, THUMB_H);
    lv_obj_set_style_radius(h.thumb_box, 6, 0);
    lv_obj_set_style_clip_corner(h.thumb_box, true, 0);
    lv_obj_set_style_bg_color(h.thumb_box, lv_color_hex(UI_TRACK), 0);
    lv_obj_set_style_bg_opa(h.thumb_box, LV_OPA_COVER, 0);
    lv_obj_add_flag(h.thumb_box, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(h.thumb_box, sighting_clicked, LV_EVENT_CLICKED, NULL);
    h.placeholder = ui_label(h.thumb_box, &ui_font_semibold_20, UI_IDLE, ICON_CAMERA);
    lv_obj_center(h.placeholder);
    h.thumb = lv_image_create(h.thumb_box);
    h.thumb_top = lv_image_create(h.thumb_box);
    lv_obj_add_flag(h.thumb, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(h.thumb_top, LV_OBJ_FLAG_HIDDEN);
    h.new_dot = dot(h.thumb_box, 10, UI_AMBER);
    lv_obj_set_style_border_width(h.new_dot, 2, 0);
    lv_obj_set_style_border_color(h.new_dot, lv_color_hex(UI_CARD), 0);
    lv_obj_set_pos(h.new_dot, THUMB_W - 16, 6);
    lv_obj_add_flag(h.new_dot, LV_OBJ_FLAG_HIDDEN);

    h.name = ui_label(h.camera, &ui_font_semibold_16, UI_TEXT, "");
    ui_label_dot(h.name, TEXT_W);
    lv_obj_set_pos(h.name, TEXT_X, 17);

    h.where_camera = ui_label(h.camera, &ui_font_12, UI_SECONDARY, "");
    ui_label_dot(h.where_camera, TEXT_W);
    lv_obj_set_pos(h.where_camera, TEXT_X, 39);
    h.where_time = ui_label(h.camera, &ui_font_12, UI_SECONDARY, "");
    lv_obj_set_pos(h.where_time, TEXT_X, 39);

    h.heard_title = ui_label(h.camera, &ui_font_12, UI_SECONDARY, "");
    ui_label_dot(h.heard_title, TEXT_W);
    lv_obj_set_pos(h.heard_title, TEXT_X, 64);
    h.heard_bird = ui_label(h.camera, &ui_font_14, UI_TEXT, "");
    ui_label_dot(h.heard_bird, TEXT_W);
    lv_obj_set_pos(h.heard_bird, TEXT_X, 81);
}

static void refresh_camera(void)
{
    ui_set_text(h.camera_title, ui.camera_ok ? ICON_CAMERA "  Last seen on camera"
                                             : ICON_CAMERA "  Camera offline");
    if (ui.sighting_count > 0) {
        const wildlife_sighting_t *s = &ui.sightings[0];
        char camera[40], time[32];
        ui_capitalised(s->camera, camera, sizeof(camera));
        snprintf(time, sizeof(time), "%s%s", camera[0] && s->time[0] ? "  \xC2\xB7  " : "",
                 s->time);
        set_font(h.name, &ui_font_semibold_16);
        ui_set_color(h.name, UI_TEXT);
        ui_set_text(h.name, s->label);
        fit_pair(h.where_camera, h.where_time, camera, time, TEXT_X, TEXT_W);
    } else {
        set_font(h.name, &ui_font_14);
        ui_set_color(h.name, UI_SECONDARY);
        ui_set_text(h.name, ui.have_sightings ? "Nothing seen yet" : "");
        fit_pair(h.where_camera, h.where_time, "", "", TEXT_X, TEXT_W);
    }

    /* The bird's time goes up with "Heard", so its name has the whole line. */
    set_hidden(h.heard_title, ui.bird_count == 0);
    if (ui.bird_count > 0) {
        char title[48];
        snprintf(title, sizeof(title), ICON_MUSIC "  Heard%s%s",
                 ui.birds[0].time[0] ? "  \xC2\xB7  " : "", ui.birds[0].time);
        ui_set_text(h.heard_title, title);
        ui_set_text(h.heard_bird, ui.birds[0].label);
    } else {
        ui_set_text(h.heard_bird, "");
    }
    set_hidden(h.new_dot, ui.sighting_count == 0 || ui.now_ms >= ui.new_sighting_until);
}

static void fade_exec(void *var, int32_t value)
{
    lv_obj_set_style_opa(var, (lv_opa_t)value, 0);
}

static void fade_done(lv_anim_t *anim)
{
    (void)anim;
    ui_image_cover(h.thumb, lv_image_get_src(h.thumb_top), THUMB_W, THUMB_H);
    lv_obj_remove_flag(h.thumb, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(h.thumb_top, LV_OBJ_FLAG_HIDDEN);
}

void ui_home_set_thumb(const lv_image_dsc_t *image, bool fade)
{
    lv_anim_delete(h.thumb_top, fade_exec);
    set_hidden(h.placeholder, image != NULL);
    if (!fade || image == NULL) {
        ui_image_cover(h.thumb, image, THUMB_W, THUMB_H);
        set_hidden(h.thumb, image == NULL);
        lv_obj_add_flag(h.thumb_top, LV_OBJ_FLAG_HIDDEN);
        return;
    }
    /* The new photo fades in over the old, which the caller keeps for the
       length of the fade. */
    ui_image_cover(h.thumb_top, image, THUMB_W, THUMB_H);
    lv_obj_set_style_opa(h.thumb_top, LV_OPA_TRANSP, 0);
    lv_obj_remove_flag(h.thumb_top, LV_OBJ_FLAG_HIDDEN);
    lv_anim_t anim;
    lv_anim_init(&anim);
    lv_anim_set_var(&anim, h.thumb_top);
    lv_anim_set_values(&anim, LV_OPA_TRANSP, LV_OPA_COVER);
    lv_anim_set_duration(&anim, UI_ANIM_MS);
    lv_anim_set_exec_cb(&anim, fade_exec);
    lv_anim_set_completed_cb(&anim, fade_done);
    lv_anim_start(&anim);
}

void ui_home_sightings(bool new_one)
{
    (void)new_one;
    if (ui.have_state) {
        refresh_camera();
    }
}

/* ---- Garage ---- */

/* Only a short press that stays put is a tap: a wipe across the card, or a
   long press, isn't. */
static void garage_pressed(lv_event_t *event)
{
    (void)event;
    lv_indev_get_point(lv_indev_active(), &h.garage_press);
}

static void garage_clicked(lv_event_t *event)
{
    (void)event;
    lv_point_t release;
    lv_indev_get_point(lv_indev_active(), &release);
    if (!tap_still(release.x - h.garage_press.x, release.y - h.garage_press.y)) {
        return;
    }
    const panel_state_t *s = &ui.state;
    bool usable = ui_controls_enabled() && s->garage_present && s->garage != DOOR_UNKNOWN;
    garage_tap_t tap = garage_arm_tap(&ui.garage, ui.now_ms, usable);
    if (tap == GARAGE_TAP_ARMED) {
        ui.garage_command = s->garage == DOOR_CLOSED || s->garage == DOOR_CLOSING ? 1 : 0;
    } else if (tap == GARAGE_TAP_SEND) {
        ui_emit(UI_GARAGE, ui.garage_command);
    }
    ui_home_refresh();
}

static void create_garage(void)
{
    h.garage = ui_card(h.screen, 312, 24, 160, 56);
    lv_obj_add_flag(h.garage, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_style_border_color(h.garage, lv_color_hex(UI_AMBER), 0);
    lv_obj_add_event_cb(h.garage, garage_pressed, LV_EVENT_PRESSED, NULL);
    lv_obj_add_event_cb(h.garage, garage_clicked, LV_EVENT_SHORT_CLICKED, NULL);
    h.garage_title = ui_label(h.garage, &ui_font_12, UI_SECONDARY, "Garage door");
    lv_obj_set_pos(h.garage_title, 0, -1);
    h.garage_state = ui_label(h.garage, &ui_font_semibold_16, UI_TEXT, "");
    lv_obj_set_pos(h.garage_state, 0, 17);

    h.garage_chip = ui_box(h.garage);
    lv_obj_add_style(h.garage_chip, &ui_style_chip, 0);
    lv_obj_set_style_pad_hor(h.garage_chip, 10, 0);
    lv_obj_set_style_pad_ver(h.garage_chip, 4, 0);
    lv_obj_set_size(h.garage_chip, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_align(h.garage_chip, LV_ALIGN_RIGHT_MID, 0, 0);
    h.garage_chip_label = ui_label(h.garage_chip, &ui_font_12, UI_TEXT, "Open");

    h.garage_track = ui_box(h.garage);
    lv_obj_set_size(h.garage_track, GARAGE_BAR_W, 3);
    lv_obj_align(h.garage_track, LV_ALIGN_BOTTOM_MID, 0, 4);
    lv_obj_set_style_radius(h.garage_track, 2, 0);
    lv_obj_set_style_bg_color(h.garage_track, lv_color_hex(UI_AMBER_TRACK), 0);
    lv_obj_set_style_bg_opa(h.garage_track, LV_OPA_COVER, 0);
    h.garage_fill = ui_box(h.garage_track);
    lv_obj_set_size(h.garage_fill, GARAGE_BAR_W, 3);
    lv_obj_set_style_radius(h.garage_fill, 2, 0);
    lv_obj_set_style_bg_color(h.garage_fill, lv_color_hex(UI_AMBER), 0);
    lv_obj_set_style_bg_opa(h.garage_fill, LV_OPA_COVER, 0);
    lv_obj_add_flag(h.garage_track, LV_OBJ_FLAG_HIDDEN);
}

static const char *door_words(door_state_t door)
{
    switch (door) {
    case DOOR_CLOSED: return "Closed";
    case DOOR_OPEN: return "Open";
    case DOOR_OPENING: return "Opening\xE2\x80\xA6";
    case DOOR_CLOSING: return "Closing\xE2\x80\xA6";
    default: return "--";
    }
}

static void refresh_garage(bool armed)
{
    const panel_state_t *s = &ui.state;
    lv_color_t bg = lv_color_hex(armed ? UI_AMBER_DEEP : UI_CARD);
    if (!lv_color_eq(lv_obj_get_style_bg_color(h.garage, 0), bg)) {
        lv_obj_set_style_bg_color(h.garage, bg, 0);
        lv_obj_set_style_border_width(h.garage, armed ? 2 : 0, 0);
    }
    ui_set_color(h.garage_title, armed ? UI_AMBER_TEXT : UI_SECONDARY);
    set_hidden(h.garage_track, !armed);

    lv_obj_set_y(h.garage_state, armed ? 15 : 17);
    if (armed) {
        set_font(h.garage_state, &ui_font_semibold_14);
        ui_set_color(h.garage_state, UI_TEXT);
        ui_set_text(h.garage_state, ui.garage_command ? "Tap again to open" : "Tap again to close");
        set_hidden(h.garage_chip, true);
        return;
    }
    if (!s->garage_present) {
        set_font(h.garage_state, &ui_font_14);
        ui_set_color(h.garage_state, UI_SECONDARY);
        ui_set_text(h.garage_state, "Not linked");
    } else if (s->obstructed) {
        set_font(h.garage_state, &ui_font_semibold_16);
        ui_set_color(h.garage_state, UI_RED);
        ui_set_text(h.garage_state, ICON_TRIANGLE_ALERT " Blocked");
    } else {
        set_font(h.garage_state, &ui_font_semibold_16);
        ui_set_color(h.garage_state, UI_TEXT);
        ui_set_text(h.garage_state, door_words(s->garage));
    }
    bool chip = s->garage_present && s->garage != DOOR_UNKNOWN;
    set_hidden(h.garage_chip, !chip);
    ui_set_text(h.garage_chip_label,
                s->garage == DOOR_CLOSED || s->garage == DOOR_CLOSING ? "Open" : "Close");
}

/* ---- Door light and exhaust fan ---- */

static const panel_switch_t *switch_state(const switch_tile_t *t)
{
    return t->action == UI_DOOR_LIGHT ? &ui.state.door_light : &ui.state.exhaust_fan;
}

static void switch_clicked(lv_event_t *event)
{
    switch_tile_t *t = lv_event_get_user_data(event);
    /* A switch HA can't reach shows no state, so a tap has nothing to flip. */
    if (disarmed_garage() || !ui_controls_enabled() || !switch_state(t)->known) {
        return;
    }
    toggle_tap(t->toggle, switch_state(t)->on, ui.now_ms);
    ui_emit(t->action, t->toggle->wanted ? 1 : 0);
    ui_home_refresh();
}

static void create_switch(switch_tile_t *t, int32_t y, const char *name, toggle_t *toggle,
                          ui_action_kind_t action)
{
    t->toggle = toggle;
    t->action = action;
    t->tile = ui_card(h.screen, 312, y, 160, 44);
    lv_obj_add_flag(t->tile, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(t->tile, switch_clicked, LV_EVENT_CLICKED, t);
    lv_obj_t *label = ui_label(t->tile, &ui_font_14, UI_TEXT, name);
    lv_obj_align(label, LV_ALIGN_LEFT_MID, 0, 0);

    t->sw = lv_switch_create(t->tile);
    lv_obj_remove_style_all(t->sw);
    lv_obj_remove_flag(t->sw, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_size(t->sw, 34, 20);
    lv_obj_align(t->sw, LV_ALIGN_RIGHT_MID, 0, 0);
    lv_obj_set_style_radius(t->sw, LV_RADIUS_CIRCLE, LV_PART_MAIN);
    lv_obj_set_style_bg_color(t->sw, lv_color_hex(UI_IDLE), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(t->sw, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_anim_duration(t->sw, 200, LV_PART_MAIN);
    lv_obj_set_style_radius(t->sw, LV_RADIUS_CIRCLE, LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(t->sw, lv_color_hex(UI_GREEN), LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_bg_opa(t->sw, LV_OPA_COVER, LV_PART_INDICATOR | LV_STATE_CHECKED);
    lv_obj_set_style_radius(t->sw, LV_RADIUS_CIRCLE, LV_PART_KNOB);
    lv_obj_set_style_bg_color(t->sw, lv_color_hex(UI_KNOB), LV_PART_KNOB);
    lv_obj_set_style_bg_color(t->sw, lv_color_white(), LV_PART_KNOB | LV_STATE_CHECKED);
    lv_obj_set_style_bg_opa(t->sw, LV_OPA_COVER, LV_PART_KNOB);
    lv_obj_set_style_pad_all(t->sw, -3, LV_PART_KNOB);

    /* No room beside the name for words: "--", as for a missing reading. */
    t->no_state = ui_label(t->tile, &ui_font_14, UI_SECONDARY, "--");
    lv_obj_align(t->no_state, LV_ALIGN_RIGHT_MID, 0, 0);
}

static void refresh_switch(switch_tile_t *t)
{
    const panel_switch_t *state = switch_state(t);
    /* Without a label, or unavailable in HA: no state to show. */
    set_hidden(t->sw, !state->known);
    set_hidden(t->no_state, state->known);
    if (!state->known) {
        return;
    }
    bool reverted = false;
    bool shown = toggle_shown(t->toggle, state->on, ui.now_ms, &reverted);
    if (shown != lv_obj_has_state(t->sw, LV_STATE_CHECKED)) {
        if (shown) {
            lv_obj_add_state(t->sw, LV_STATE_CHECKED);
        } else {
            lv_obj_remove_state(t->sw, LV_STATE_CHECKED);
        }
        lv_obj_send_event(t->sw, LV_EVENT_VALUE_CHANGED, NULL);
    }
    set_opa(t->sw, t->toggle->pending ? LV_OPA_60 : LV_OPA_COVER);
    if (reverted) {
        ui_shake(t->tile);
    }
}

/* ---- Heat pump ---- */

static void heat_clicked(lv_event_t *event)
{
    (void)event;
    if (!disarmed_garage() && ui_controls_enabled() && ui.state.heat_pump_present) {
        ui_heatpump_open();
    }
}

static void create_heat(void)
{
    h.heat = ui_card(h.screen, 312, 180, 160, 84);
    lv_obj_add_flag(h.heat, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(h.heat, heat_clicked, LV_EVENT_CLICKED, NULL);
    h.heat_title = ui_label(h.heat, &ui_font_12, UI_SECONDARY, "Heat pump");
    lv_obj_set_pos(h.heat_title, 0, -1);
    h.heat_temps = ui_spangroup(h.heat);
    ui_span_add(&h.heat_temp, h.heat_temps, &ui_font_semibold_20, UI_TEXT, "--");
    ui_span_add(&h.heat_inside, h.heat_temps, &ui_font_12, UI_SECONDARY, " inside");
    lv_obj_set_pos(h.heat_temps, 0, 19);
    h.heat_set = ui_label(h.heat, &ui_font_12, UI_SECONDARY, "");
    lv_obj_set_pos(h.heat_set, 0, 51);
}

static void refresh_heat(void)
{
    const panel_state_t *s = &ui.state;
    char line[48], degrees[16];
    if (!s->heat_pump_present) {
        ui_set_text(h.heat_title, "Heat pump");
        ui_set_text(h.heat_set, "Not linked");
    } else {
        snprintf(line, sizeof(line), "Heat pump  \xC2\xB7  %s", ui_hvac_word(s->hvac));
        ui_set_text(h.heat_title, line);
        if (s->target.known) {
            snprintf(line, sizeof(line), "Set %d\xC2\xB0  \xC2\xB7  tap to change", ui.setpoint.value);
        } else {
            snprintf(line, sizeof(line), "Set --  \xC2\xB7  tap to change");
        }
        ui_set_text(h.heat_set, line);
    }
    format_degrees(&s->inside, 1, degrees, sizeof(degrees));
    ui_span_set(&h.heat_temp, degrees);
    ui_span_color(&h.heat_temp, tint(&s->inside, UI_TEXT));
}

/* ---- The screen ---- */

void ui_home_create(void)
{
    h.screen = ui_screen();
    create_bar();
    create_power_card(&h.shop);
    create_camera();
    create_garage();
    create_switch(&h.door_light, 84, ICON_LIGHTBULB "  Door light", &ui.door_light, UI_DOOR_LIGHT);
    create_switch(&h.exhaust_fan, 132, ICON_FAN "  Exhaust fan", &ui.exhaust_fan, UI_EXHAUST_FAN);
    create_heat();
}

lv_obj_t *ui_home_screen(void)
{
    return h.screen;
}

void ui_home_refresh(void)
{
    if (!ui.have_state) {
        return;
    }
    const panel_state_t *s = &ui.state;
    h.refreshed_at = ui.now_ms;
    refresh_bar();
    refresh_power_card(&h.shop, s);
    refresh_camera();

    bool armed = garage_arm_armed(&ui.garage, ui.now_ms);
    h.armed_shown = armed;
    refresh_garage(armed);
    refresh_switch(&h.door_light);
    refresh_switch(&h.exhaust_fan);
    refresh_heat();

    /* Armed, the garage is all that counts; offline, no control acts. */
    bool enabled = ui_controls_enabled();
    lv_opa_t cards = armed ? UI_DISABLED_OPA : LV_OPA_COVER;
    lv_opa_t controls = armed || !enabled ? UI_DISABLED_OPA : LV_OPA_COVER;
    set_opa(h.shop.card, cards);
    set_opa(h.camera, cards);
    set_opa(h.garage, enabled ? LV_OPA_COVER : UI_DISABLED_OPA);
    set_opa(h.door_light.tile, controls);
    set_opa(h.exhaust_fan.tile, controls);
    set_opa(h.heat, controls);
}

void ui_home_tick(int64_t now_ms)
{
    if (!ui.have_state) {
        return;
    }
    bool armed = garage_arm_armed(&ui.garage, now_ms);
    if (armed != h.armed_shown || now_ms - h.refreshed_at >= 1000) {
        ui_home_refresh();
    } else {
        refresh_switch(&h.door_light);
        refresh_switch(&h.exhaust_fan);
    }
    if (armed) {
        int32_t w = (int32_t)(GARAGE_BAR_W * garage_arm_left(&ui.garage, now_ms) + 0.5f);
        if (lv_obj_get_style_width(h.garage_fill, 0) != w) {
            lv_obj_set_width(h.garage_fill, w);
        }
    }
}
