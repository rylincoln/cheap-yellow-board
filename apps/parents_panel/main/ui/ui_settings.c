/* The settings sheet, from a 2-second hold on the forecast band: brightness,
   setup, and the board's facts. */
#include <stdio.h>
#include <string.h>

#include "ui_internal.h"

#define BRIGHTNESS_STEP 20
#define FACT_ROWS 6
#define FACT_KEY_W 112

static struct {
    lv_obj_t *screen, *slider, *percent;
    lv_obj_t *facts[FACT_ROWS];
} st;

static const char *const fact_keys[FACT_ROWS] = {
    "Host name", "Address", "Wi-Fi", "Version", "Home Assistant", "Missing labels",
};

static void slider_changed(lv_event_t *event)
{
    int percent = (int)lv_slider_get_value(st.slider) * BRIGHTNESS_STEP;
    if (lv_event_get_code(event) == LV_EVENT_RELEASED) {
        ui_emit(UI_BRIGHTNESS, percent);
        return;
    }
    char text[8];
    snprintf(text, sizeof(text), "%d%%", percent);
    ui_set_text(st.percent, text);
    ui.brightness = percent;
    ui.backlight = -1; /* the next tick sets it */
}

static void setup_clicked(lv_event_t *event)
{
    (void)event;
    ui_emit(UI_OPEN_SETUP, 0);
}

void ui_settings_create(void)
{
    st.screen = ui_screen();
    ui_sheet_bar(st.screen, "Settings");
    lv_obj_t *card = ui_card(st.screen, 8, 24, 464, 240);
    lv_obj_set_style_pad_hor(card, 18, 0);
    lv_obj_set_style_pad_ver(card, 14, 0);

    lv_obj_t *label = ui_label(card, &ui_font_14, UI_TEXT, ICON_SUN "  Brightness");
    lv_obj_set_pos(label, 0, 2);
    st.slider = lv_slider_create(card);
    lv_obj_remove_style_all(st.slider);
    lv_slider_set_range(st.slider, 1, 100 / BRIGHTNESS_STEP);
    lv_obj_set_size(st.slider, 220, 6);
    lv_obj_set_pos(st.slider, 128, 9);
    lv_obj_set_ext_click_area(st.slider, 16);
    lv_obj_set_style_radius(st.slider, 3, LV_PART_MAIN);
    lv_obj_set_style_bg_color(st.slider, lv_color_hex(UI_TRACK), LV_PART_MAIN);
    lv_obj_set_style_bg_opa(st.slider, LV_OPA_COVER, LV_PART_MAIN);
    lv_obj_set_style_radius(st.slider, 3, LV_PART_INDICATOR);
    lv_obj_set_style_bg_color(st.slider, lv_color_hex(UI_AMBER), LV_PART_INDICATOR);
    lv_obj_set_style_bg_opa(st.slider, LV_OPA_COVER, LV_PART_INDICATOR);
    lv_obj_set_style_radius(st.slider, LV_RADIUS_CIRCLE, LV_PART_KNOB);
    lv_obj_set_style_bg_color(st.slider, lv_color_white(), LV_PART_KNOB);
    lv_obj_set_style_bg_opa(st.slider, LV_OPA_COVER, LV_PART_KNOB);
    lv_obj_set_style_pad_all(st.slider, 7, LV_PART_KNOB);
    lv_obj_add_event_cb(st.slider, slider_changed, LV_EVENT_VALUE_CHANGED, NULL);
    lv_obj_add_event_cb(st.slider, slider_changed, LV_EVENT_RELEASED, NULL);
    st.percent = ui_label(card, &ui_font_14, UI_SECONDARY, "");
    lv_obj_align(st.percent, LV_ALIGN_TOP_RIGHT, 0, 2);

    lv_obj_t *button = ui_box(card);
    lv_obj_add_flag(button, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_size(button, lv_pct(100), 40);
    lv_obj_set_pos(button, 0, 34);
    lv_obj_set_style_radius(button, 8, 0);
    lv_obj_set_style_bg_color(button, lv_color_hex(UI_TRACK), 0);
    lv_obj_set_style_bg_color(button, lv_color_hex(UI_IDLE), LV_STATE_PRESSED);
    lv_obj_set_style_bg_opa(button, LV_OPA_COVER, 0);
    lv_obj_add_event_cb(button, setup_clicked, LV_EVENT_CLICKED, NULL);
    lv_obj_center(ui_label(button, &ui_font_14, UI_TEXT,
                           ICON_WIFI "  Set up Wi-Fi and Home Assistant"));

    for (int i = 0; i < FACT_ROWS; i++) {
        int32_t y = 90 + i * 19;
        lv_obj_set_pos(ui_label(card, &ui_font_12, UI_SECONDARY, fact_keys[i]), 0, y);
        st.facts[i] = ui_label(card, &ui_font_12, UI_TEXT, "");
        ui_label_dot(st.facts[i], 428 - FACT_KEY_W);
        lv_obj_set_pos(st.facts[i], FACT_KEY_W, y);
    }
}

void ui_settings_open(void)
{
    lv_slider_set_value(st.slider, ui.brightness / BRIGHTNESS_STEP, LV_ANIM_OFF);
    char text[8];
    snprintf(text, sizeof(text), "%d%%", (int)lv_slider_get_value(st.slider) * BRIGHTNESS_STEP);
    ui_set_text(st.percent, text);
    ui_settings_refresh();
    ui_load(UI_SCREEN_SETTINGS, st.screen);
}

void ui_settings_refresh(void)
{
    const ui_link_t *l = &ui.link;
    char text[160];

    ui_set_text(st.facts[0], l->host[0] ? l->host : "--");
    ui_set_text(st.facts[1], l->ip[0] ? l->ip : "--");
    if (l->wifi_ok) {
        snprintf(text, sizeof(text), "%d dBm%s%s", l->rssi, l->wifi_note[0] ? "  \xC2\xB7  " : "",
                 l->wifi_note);
    } else {
        snprintf(text, sizeof(text), "not connected");
    }
    ui_set_text(st.facts[2], text);
    ui_set_text(st.facts[3], l->version[0] ? l->version : "--");
    ui_set_text(st.facts[4], l->ha_ok ? "answering" : "not answering");
    ui_set_color(st.facts[4], l->ha_ok ? UI_TEXT : UI_AMBER_TEXT);

    text[0] = '\0';
    for (int i = 0; ui.have_state && panel_role_name(i) != NULL; i++) {
        if (ui.state.missing & (1u << i)) {
            size_t used = strlen(text);
            snprintf(text + used, sizeof(text) - used, "%scyd_%s", used ? ", " : "",
                     panel_role_name(i));
        }
    }
    ui_set_text(st.facts[5], text[0] ? text : "none");
    ui_set_color(st.facts[5], text[0] ? UI_AMBER_TEXT : UI_TEXT);
}
