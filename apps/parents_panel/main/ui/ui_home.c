/* The home screen: the battery's charge large on the left, solar and the
   house's use on the right, and the forecast band along the bottom. Its
   layout never changes; trouble changes the band's words and greys the
   numbers. */
#include <stdio.h>
#include <string.h>

#include "ui_internal.h"

/* The battery column and the right column, and the band below both. */
#define LEFT_X 16
#define RIGHT_X 270
#define RIGHT_W (UI_W - 14 - RIGHT_X)
#define BAND_Y 200
#define BAND_H (UI_H - BAND_Y)
#define BAND_RADIUS 12
#define BAND_TEXT_X 56
#define BAND_LINE_W (UI_W - BAND_TEXT_X - 14)
#define BATTERY_Y 34
#define BAR_W 212
#define BAR_H 30
#define NUB_W 7
#define NUB_H 14
/* Refresh the age and the cause this often between replies. */
#define TICK_REFRESH_MS 1000

typedef struct {
    ui_span_t number, unit;
} value_t;

static struct {
    lv_obj_t *screen;
    value_t battery;
    lv_obj_t *battery_group, *battery_dash;
    lv_obj_t *bar, *nub;
    ui_span_t flow_arrow, flow_word;
    lv_obj_t *age;
    value_t solar, house;
    ui_span_t solar_icon;
    lv_obj_t *band, *band_icon, *band_headline, *band_line;
    int64_t refreshed_ms;
} h;

lv_obj_t *ui_home_screen(void)
{
    return h.screen;
}

static lv_obj_t *spans_at(int32_t x, int32_t y)
{
    lv_obj_t *group = ui_spangroup(h.screen);
    lv_obj_set_pos(group, x, y);
    return group;
}

/* An icon and a label in grey, at 22 px: "☀ Solar". */
static void caption(ui_span_t *icon, int32_t x, int32_t y, const char *glyph, uint32_t icon_color,
                    const char *text)
{
    lv_obj_t *group = spans_at(x, y);
    ui_span_t words;
    if (icon != NULL) {
        ui_span_add(icon, group, &ui_font_semibold_22, icon_color, glyph);
    }
    ui_span_add(&words, group, &ui_font_semibold_22, UI_GREY_TEXT, text);
}

static void create_battery(void)
{
    caption(NULL, LEFT_X, 8, "", 0, "Battery");
    h.battery_group = spans_at(LEFT_X - 4, BATTERY_Y);
    ui_span_add(&h.battery.number, h.battery_group, &inter_bold_110, UI_TEXT, "--");
    ui_span_add(&h.battery.unit, h.battery_group, &inter_semibold_48, UI_TEXT, "%");
    /* Never known: "--" at the watts' size on the digits' baseline, not two
       bars at the digits' size. */
    int32_t baseline = BATTERY_Y + lv_font_get_line_height(&inter_bold_110) - inter_bold_110.base_line;
    h.battery_dash = ui_label(h.screen, &inter_semibold_48, UI_TEXT, "--");
    lv_obj_set_pos(h.battery_dash, LEFT_X,
                   baseline - (lv_font_get_line_height(&inter_semibold_48) - inter_semibold_48.base_line));

    /* A battery: an outline, filled to the charge, with a nub. */
    h.bar = lv_bar_create(h.screen);
    lv_obj_remove_style_all(h.bar);
    lv_obj_set_pos(h.bar, LEFT_X, 134);
    lv_obj_set_size(h.bar, BAR_W, BAR_H);
    lv_bar_set_range(h.bar, 0, 100);
    lv_obj_set_style_border_width(h.bar, 3, LV_PART_MAIN);
    lv_obj_set_style_border_color(h.bar, lv_color_hex(UI_GREY_TEXT), LV_PART_MAIN);
    lv_obj_set_style_radius(h.bar, 7, LV_PART_MAIN);
    lv_obj_set_style_pad_all(h.bar, 5, LV_PART_MAIN);
    lv_obj_set_style_bg_opa(h.bar, LV_OPA_COVER, LV_PART_INDICATOR);
    lv_obj_set_style_radius(h.bar, 3, LV_PART_INDICATOR);
    lv_obj_set_style_anim_duration(h.bar, 0, LV_PART_MAIN);
    h.nub = ui_box(h.screen);
    lv_obj_set_pos(h.nub, LEFT_X + BAR_W, 134 + (BAR_H - NUB_H) / 2);
    lv_obj_set_size(h.nub, NUB_W, NUB_H);
    lv_obj_set_style_radius(h.nub, 3, 0);
    lv_obj_set_style_bg_color(h.nub, lv_color_hex(UI_GREY_TEXT), 0);
    lv_obj_set_style_bg_opa(h.nub, LV_OPA_COVER, 0);

    lv_obj_t *flow = spans_at(LEFT_X, 170);
    ui_span_add(&h.flow_arrow, flow, &ui_font_semibold_22, UI_GREEN_TEXT, "");
    ui_span_add(&h.flow_word, flow, &ui_font_semibold_22, UI_TEXT, "");
}

static void create_value(value_t *v, int32_t y, uint32_t color)
{
    lv_obj_t *group = spans_at(RIGHT_X, y);
    ui_span_add(&v->number, group, &inter_semibold_48, color, "--");
    ui_span_add(&v->unit, group, &ui_font_semibold_30, color, "");
}

static void create_right(void)
{
    h.age = ui_label(h.screen, &ui_font_16, UI_GREY_TEXT, "");
    lv_obj_set_width(h.age, RIGHT_W);
    lv_obj_set_style_text_align(h.age, LV_TEXT_ALIGN_RIGHT, 0);
    lv_obj_set_pos(h.age, RIGHT_X, 6);
    caption(&h.solar_icon, RIGHT_X, 32, ICON_SUN "  ", UI_AMBER_TEXT, "Solar");
    create_value(&h.solar, 58, UI_AMBER_TEXT);
    caption(NULL, RIGHT_X, 112, "", 0, ICON_HOUSE "  House using");
    create_value(&h.house, 138, UI_TEXT);
}

static void create_band(void)
{
    /* Taller than the space, so its lower corners fall off the screen. */
    h.band = ui_box(h.screen);
    lv_obj_set_pos(h.band, 0, BAND_Y);
    lv_obj_set_size(h.band, UI_W, BAND_H + BAND_RADIUS);
    lv_obj_set_style_radius(h.band, BAND_RADIUS, 0);
    lv_obj_set_style_bg_opa(h.band, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_color(h.band, lv_color_hex(UI_BAND_GREY), 0);
    h.band_icon = ui_label(h.band, &ui_font_semibold_30, UI_GREY_TEXT, "");
    lv_obj_set_pos(h.band_icon, 16, 6);
    h.band_headline = ui_label(h.band, &ui_font_semibold_30, UI_WHITE, "");
    lv_obj_set_pos(h.band_headline, BAND_TEXT_X, 4);
    h.band_line = ui_label(h.band, &ui_font_semibold_22, UI_WHITE, "");
    ui_label_dot(h.band_line, BAND_LINE_W);
    lv_obj_set_pos(h.band_line, BAND_TEXT_X, 40);
    ui_add_settings_press(h.band);
}

void ui_home_create(void)
{
    h.screen = ui_screen();
    create_battery();
    create_right();
    create_band();
    ui_home_refresh();
}

/* "2,152 W" as "2,152" big and " W" smaller; "--" alone. In live_color, or
   grey when it isn't updating. */
static void show_watts(value_t *v, const panel_reading_t *r, uint32_t live_color)
{
    char text[16];
    format_watts(&r->value, text, sizeof(text));
    char *unit = strstr(text, " W");
    if (unit != NULL) {
        *unit = '\0';
    }
    uint32_t color = r->live ? live_color : UI_GREY_TEXT;
    ui_span_set(&v->number, text);
    ui_span_set(&v->unit, unit != NULL ? " W" : "");
    ui_span_color(&v->number, color);
    ui_span_color(&v->unit, color);
}

/* Shows or hides obj, touching it only when that changes. */
static void show(lv_obj_t *obj, bool visible)
{
    if (lv_obj_has_flag(obj, LV_OBJ_FLAG_HIDDEN) == visible) {
        if (visible) {
            lv_obj_remove_flag(obj, LV_OBJ_FLAG_HIDDEN);
        } else {
            lv_obj_add_flag(obj, LV_OBJ_FLAG_HIDDEN);
        }
    }
}

static uint32_t level_color(level_t level)
{
    switch (level) {
    case LEVEL_GOOD: return UI_GREEN;
    case LEVEL_LOW: return UI_AMBER;
    default: return UI_RED;
    }
}

static void show_battery(const panel_reading_t *battery, const panel_reading_t *battery_w,
                         const panel_number_t *floor)
{
    char text[8];
    format_whole(&battery->value, text, sizeof(text));
    uint32_t color = battery->live ? UI_TEXT : UI_GREY_TEXT;
    ui_span_set(&h.battery.number, text);
    ui_span_color(&h.battery.number, color);
    ui_span_color(&h.battery.unit, color);
    ui_set_color(h.battery_dash, color);
    show(h.battery_group, battery->value.known);
    show(h.battery_dash, !battery->value.known);

    int32_t percent = battery->value.known ? (int32_t)(battery->value.value + 0.5) : 0;
    percent = percent < 0 ? 0 : percent > 100 ? 100 : percent;
    if (lv_bar_get_value(h.bar) != percent) {
        lv_bar_set_value(h.bar, percent, LV_ANIM_OFF);
    }
    uint32_t fill =
        battery->live ? level_color(battery_level(battery->value.value, floor)) : UI_GREY_TEXT;
    lv_color_t wanted = lv_color_hex(fill);
    if (!lv_color_eq(lv_obj_get_style_bg_color(h.bar, LV_PART_INDICATOR), wanted)) {
        lv_obj_set_style_bg_color(h.bar, wanted, LV_PART_INDICATOR);
    }

    /* The flow is the battery power's: grey when that reading isn't live. */
    flow_t flow = battery_flow(&battery_w->value, &battery->value);
    const char *arrow = flow == FLOW_CHARGING   ? ICON_ARROW_UP "  "
                        : flow == FLOW_POWERING ? ICON_ARROW_DOWN "  "
                                                : "";
    ui_span_set(&h.flow_arrow, arrow);
    ui_span_color(&h.flow_arrow, !battery_w->live          ? UI_GREY_TEXT
                                 : flow == FLOW_CHARGING ? UI_GREEN_TEXT
                                                         : UI_TEXT);
    ui_span_set(&h.flow_word, flow_word(flow));
    ui_span_color(&h.flow_word, battery_w->live ? UI_TEXT : UI_GREY_TEXT);
}

static void show_band(const panel_state_t *s, panel_cause_t cause, const panel_memory_t *m)
{
    char since[8];
    format_data_time(m, since, sizeof(since));
    panel_band_t band;
    panel_band(s, cause, since, &band);
    static const struct {
        uint32_t tint, icon_color;
        const char *icon;
    } LOOKS[] = {
        [BAND_OK] = {UI_BAND_OK, UI_GREEN_TEXT, ICON_CIRCLE_CHECK},
        [BAND_MARGINAL] = {UI_BAND_MARGINAL, UI_AMBER_TEXT, ICON_TRIANGLE_ALERT},
        [BAND_CRITICAL] = {UI_BAND_CRITICAL, UI_RED_TEXT, ICON_CIRCLE_X},
        [BAND_NO_FORECAST] = {UI_BAND_GREY, UI_GREY_TEXT, ""},
        [BAND_NOT_UPDATING] = {UI_BAND_GREY, UI_GREY_TEXT, ICON_CIRCLE_ALERT},
    };
    lv_color_t tint = lv_color_hex(LOOKS[band.kind].tint);
    if (!lv_color_eq(lv_obj_get_style_bg_color(h.band, 0), tint)) {
        lv_obj_set_style_bg_color(h.band, tint, 0);
    }
    ui_set_text(h.band_icon, LOOKS[band.kind].icon);
    ui_set_color(h.band_icon, LOOKS[band.kind].icon_color);
    ui_set_text(h.band_headline, band.headline);
    ui_set_text(h.band_line, band.line);
}

void ui_home_refresh(void)
{
    const panel_memory_t *m = &ui.memory;
    const panel_state_t *s = &ui.state;
    panel_cause_t cause = panel_cause(m, s, ui.link.wifi_ok, ui.link.ha_ok, ui.now_ms);
    h.refreshed_ms = ui.now_ms;

#define READING(field, role)                                                              \
    panel_reading(&m->field, &s->field, (s->missing & (1u << PANEL_ROLE_##role)) != 0, cause)
    panel_reading_t battery = READING(battery, parents_battery);
    panel_reading_t battery_w = READING(battery_w, parents_battery_power);
    panel_reading_t solar = READING(solar, parents_solar);
    panel_reading_t load = READING(load, parents_load);
#undef READING
    show_battery(&battery, &battery_w, &s->floor);
    show_watts(&h.solar, &solar, UI_AMBER_TEXT);
    show_watts(&h.house, &load, UI_TEXT);
    ui_span_color(&h.solar_icon, solar.live ? UI_AMBER_TEXT : UI_GREY_TEXT);
    char age[32];
    format_age(m, ui.now_ms, age, sizeof(age));
    ui_set_text(h.age, age);
    show_band(s, cause, m);
}

void ui_home_tick(int64_t now_ms)
{
    if (ui.have_state && now_ms - h.refreshed_ms >= TICK_REFRESH_MS) {
        ui_home_refresh();
    }
}
