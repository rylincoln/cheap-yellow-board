/* The heat pump sheet: the inside reading, − and + around the set point,
   and the six modes. Done, or 15 s untouched, closes it. */
#include <stdio.h>

#include "ui_internal.h"

#define ROUND 44
#define MODE_COUNT 6

static const char *const mode_map[] = {"Off", "Auto", "Heat", "Cool", "Dry", "Fan", ""};

static struct {
    lv_obj_t *screen, *card;
    lv_obj_t *inside, *humidity, *unit;
    lv_obj_t *minus, *plus, *setpoint;
    lv_obj_t *modes;
} p;

const char *ui_hvac_word(hvac_mode_t mode)
{
    return mode >= HVAC_OFF && mode < MODE_COUNT ? mode_map[mode] : "--";
}

static void step_clicked(lv_event_t *event)
{
    int delta = (int)(intptr_t)lv_event_get_user_data(event);
    const panel_state_t *s = &ui.state;
    if (!ui_controls_enabled() || !s->target.known) {
        return;
    }
    setpoint_step(&ui.setpoint, delta, s->min_temp, s->max_temp, ui.now_ms);
    ui_heatpump_refresh();
    ui_home_refresh();
}

static void mode_changed(lv_event_t *event)
{
    (void)event;
    uint32_t id = lv_buttonmatrix_get_selected_button(p.modes);
    if (!ui_controls_enabled() || id >= MODE_COUNT) {
        ui_heatpump_refresh();
        return;
    }
    ui.mode.pending = true;
    ui.mode.wanted = (hvac_mode_t)id;
    ui.mode.deadline = ui.now_ms + TOGGLE_CONFIRM_MS;
    ui_emit(UI_HVAC_MODE, (int)id);
    ui_heatpump_refresh();
    ui_home_refresh();
}

static lv_obj_t *round_button(lv_obj_t *parent, const char *icon, int delta)
{
    lv_obj_t *button = ui_box(parent);
    lv_obj_add_flag(button, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_size(button, ROUND, ROUND);
    lv_obj_set_style_radius(button, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(button, lv_color_hex(UI_TRACK), 0);
    lv_obj_set_style_bg_color(button, lv_color_hex(UI_IDLE), LV_STATE_PRESSED);
    lv_obj_set_style_bg_opa(button, LV_OPA_COVER, 0);
    /* A finger is wider than 44 px: take taps a little outside the circle. */
    lv_obj_set_ext_click_area(button, 8);
    lv_obj_add_event_cb(button, step_clicked, LV_EVENT_CLICKED, (void *)(intptr_t)delta);
    lv_obj_center(ui_label(button, &ui_font_semibold_20, UI_TEXT, icon));
    return button;
}

void ui_heatpump_create(void)
{
    p.screen = ui_screen();
    ui_sheet_bar(p.screen, "Heat pump");

    p.card = ui_card(p.screen, 8, 24, 464, 240);
    lv_obj_set_style_pad_hor(p.card, 18, 0);
    lv_obj_set_style_pad_ver(p.card, 20, 0);

    lv_obj_set_pos(ui_label(p.card, &ui_font_12, UI_SECONDARY, "Inside"), 0, 0);
    p.inside = ui_label(p.card, &ui_font_semibold_36, UI_TEXT, "--");
    lv_obj_set_pos(p.inside, -2, 14);
    p.humidity = ui_label(p.card, &ui_font_12, UI_SECONDARY, "");
    lv_obj_set_pos(p.humidity, 0, 60);
    p.unit = ui_label(p.card, &ui_font_12, UI_SECONDARY, "");
    lv_obj_set_pos(p.unit, 0, 76);

    p.plus = round_button(p.card, ICON_PLUS, +1);
    lv_obj_align(p.plus, LV_ALIGN_TOP_RIGHT, 0, 18);
    lv_obj_t *set_to = ui_label(p.card, &ui_font_12, UI_SECONDARY, "Set to");
    lv_obj_align(set_to, LV_ALIGN_TOP_RIGHT, -(ROUND + 38), 0);
    p.setpoint = ui_label(p.card, &ui_font_semibold_36, UI_TEXT, "--");
    lv_obj_set_width(p.setpoint, 84);
    lv_obj_set_style_text_align(p.setpoint, LV_TEXT_ALIGN_CENTER, 0);
    lv_obj_align(p.setpoint, LV_ALIGN_TOP_RIGHT, -(ROUND + 12), 14);
    lv_obj_align_to(set_to, p.setpoint, LV_ALIGN_OUT_TOP_MID, 0, 0);
    p.minus = round_button(p.card, ICON_MINUS, -1);
    lv_obj_align(p.minus, LV_ALIGN_TOP_RIGHT, -(ROUND + 12 + 84 + 12), 18);

    p.modes = lv_buttonmatrix_create(p.card);
    lv_obj_remove_style_all(p.modes);
    lv_buttonmatrix_set_map(p.modes, mode_map);
    lv_buttonmatrix_set_button_ctrl_all(p.modes, LV_BUTTONMATRIX_CTRL_CHECKABLE);
    lv_buttonmatrix_set_one_checked(p.modes, true);
    lv_obj_set_size(p.modes, lv_pct(100), 60);
    lv_obj_align(p.modes, LV_ALIGN_BOTTOM_MID, 0, 0);
    lv_obj_set_style_bg_color(p.modes, lv_color_hex(UI_SEGMENT_BG), 0);
    lv_obj_set_style_bg_opa(p.modes, LV_OPA_COVER, 0);
    lv_obj_set_style_radius(p.modes, 8, 0);
    lv_obj_set_style_pad_all(p.modes, 4, 0);
    lv_obj_set_style_pad_column(p.modes, 3, 0);
    lv_obj_set_style_text_font(p.modes, &ui_font_14, LV_PART_ITEMS);
    lv_obj_set_style_text_color(p.modes, lv_color_hex(UI_SECONDARY), LV_PART_ITEMS);
    lv_obj_set_style_radius(p.modes, 6, LV_PART_ITEMS);
    lv_obj_set_style_bg_opa(p.modes, LV_OPA_TRANSP, LV_PART_ITEMS);
    lv_obj_set_style_bg_color(p.modes, lv_color_hex(0x1E2128), LV_PART_ITEMS | LV_STATE_PRESSED);
    lv_obj_set_style_bg_opa(p.modes, LV_OPA_COVER, LV_PART_ITEMS | LV_STATE_PRESSED);
    lv_obj_set_style_bg_color(p.modes, lv_color_hex(UI_TRACK), LV_PART_ITEMS | LV_STATE_CHECKED);
    lv_obj_set_style_bg_opa(p.modes, LV_OPA_COVER, LV_PART_ITEMS | LV_STATE_CHECKED);
    lv_obj_set_style_text_color(p.modes, lv_color_white(), LV_PART_ITEMS | LV_STATE_CHECKED);
    lv_obj_add_event_cb(p.modes, mode_changed, LV_EVENT_VALUE_CHANGED, NULL);
}

void ui_heatpump_open(void)
{
    if (!ui.state.heat_pump_present) {
        return;
    }
    ui_heatpump_refresh();
    ui_load(UI_SCREEN_HEATPUMP, p.screen);
}

void ui_heatpump_refresh(void)
{
    const panel_state_t *s = &ui.state;
    char text[32], degrees[16];

    format_degrees(&s->inside, 1, degrees, sizeof(degrees));
    ui_set_text(p.inside, degrees);
    if (s->humidity.known) {
        snprintf(text, sizeof(text), "%d%% humidity", (int)(s->humidity.value + 0.5));
        ui_set_text(p.humidity, text);
    } else {
        ui_set_text(p.humidity, "");
    }
    format_degrees(&s->unit_temp, 0, degrees, sizeof(degrees));
    snprintf(text, sizeof(text), "unit reads %s", degrees);
    ui_set_text(p.unit, s->unit_temp.known ? text : "");

    if (s->target.known) {
        snprintf(text, sizeof(text), "%d\xC2\xB0", ui.setpoint.value);
        ui_set_text(p.setpoint, text);
    } else {
        ui_set_text(p.setpoint, "--");
    }

    hvac_mode_t shown = ui.mode.pending ? ui.mode.wanted : s->hvac;
    if (shown >= HVAC_OFF && shown < MODE_COUNT) {
        if (!lv_buttonmatrix_has_button_ctrl(p.modes, (uint32_t)shown,
                                             LV_BUTTONMATRIX_CTRL_CHECKED)) {
            lv_buttonmatrix_set_button_ctrl(p.modes, (uint32_t)shown, LV_BUTTONMATRIX_CTRL_CHECKED);
        }
    } else {
        lv_buttonmatrix_clear_button_ctrl_all(p.modes, LV_BUTTONMATRIX_CTRL_CHECKED);
    }

    bool enabled = ui_controls_enabled();
    lv_opa_t opa = enabled ? LV_OPA_COVER : UI_DISABLED_OPA;
    bool lowest = s->target.known && ui.setpoint.value <= s->min_temp;
    bool highest = s->target.known && ui.setpoint.value >= s->max_temp;
    lv_obj_set_style_opa(p.minus, lowest ? UI_DISABLED_OPA : opa, 0);
    lv_obj_set_style_opa(p.plus, highest ? UI_DISABLED_OPA : opa, 0);
    lv_obj_set_style_opa(p.modes, opa, 0);
}
