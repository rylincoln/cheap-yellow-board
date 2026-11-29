/* What shows before the panel has data: the connecting screen, and the
   setup screen with a QR code that joins the setup network. */
#include <stdio.h>
#include <string.h>

#include "ui_internal.h"

#define QR_SIZE 148
#define QR_QUIET 8

static struct {
    lv_obj_t *connecting, *wifi_line, *ha_line, *setup_button, *spinner;
    lv_obj_t *setup, *qr, *network, *address_title, *address, *cancel;
} c;

static void setup_clicked(lv_event_t *event)
{
    (void)event;
    ui_emit(UI_OPEN_SETUP, 0);
}

void ui_leave_setup(void)
{
    if (ui.screen != UI_SCREEN_SETUP) {
        return;
    }
    if (ui.have_state) {
        ui_go_home();
    } else {
        ui_load(UI_SCREEN_CONNECTING, c.connecting);
    }
}

static void cancel_clicked(lv_event_t *event)
{
    (void)event;
    ui_emit(UI_CLOSE_SETUP, 0);
    ui_leave_setup();
}

static lv_obj_t *button(lv_obj_t *parent, const char *text, lv_event_cb_t on_click)
{
    lv_obj_t *b = ui_box(parent);
    lv_obj_add_flag(b, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_set_size(b, LV_SIZE_CONTENT, 48);
    lv_obj_set_style_pad_hor(b, 26, 0);
    lv_obj_set_style_radius(b, 8, 0);
    lv_obj_set_style_bg_color(b, lv_color_hex(UI_TRACK), 0);
    lv_obj_set_style_bg_color(b, lv_color_hex(UI_IDLE), LV_STATE_PRESSED);
    lv_obj_set_style_bg_opa(b, LV_OPA_COVER, 0);
    lv_obj_add_event_cb(b, on_click, LV_EVENT_CLICKED, NULL);
    lv_obj_center(ui_label(b, &ui_font_semibold_22, UI_TEXT, text));
    return b;
}

static void create_connecting(void)
{
    c.connecting = ui_screen();
    lv_obj_t *column = ui_box(c.connecting);
    lv_obj_set_size(column, 440, LV_SIZE_CONTENT);
    lv_obj_center(column);
    lv_obj_set_flex_flow(column, LV_FLEX_FLOW_COLUMN);
    lv_obj_set_flex_align(column, LV_FLEX_ALIGN_START, LV_FLEX_ALIGN_CENTER, LV_FLEX_ALIGN_CENTER);

    c.spinner = lv_spinner_create(column);
    lv_obj_remove_style_all(c.spinner);
    lv_obj_set_size(c.spinner, 34, 34);
    lv_obj_set_style_arc_width(c.spinner, 4, LV_PART_MAIN);
    lv_obj_set_style_arc_color(c.spinner, lv_color_hex(UI_TRACK), LV_PART_MAIN);
    lv_obj_set_style_arc_width(c.spinner, 4, LV_PART_INDICATOR);
    lv_obj_set_style_arc_color(c.spinner, lv_color_hex(UI_GREEN), LV_PART_INDICATOR);
    lv_obj_set_style_arc_rounded(c.spinner, true, LV_PART_INDICATOR);
    lv_obj_set_style_margin_bottom(c.spinner, 18, 0);

    /* The parents may see this one, so it reads at their sizes. */
    lv_obj_t *title = ui_label(column, &ui_font_semibold_30, UI_TEXT, "House power");
    lv_obj_set_style_margin_bottom(title, 10, 0);
    c.wifi_line = ui_label(column, &ui_font_semibold_22, UI_TEXT, "");
    c.ha_line = ui_label(column, &ui_font_semibold_22, UI_GREY_TEXT, "");
    c.setup_button = button(column, "Set up", setup_clicked);
    lv_obj_set_style_margin_top(c.setup_button, 18, 0);
}

static void create_setup(void)
{
    c.setup = ui_screen();

    c.qr = lv_qrcode_create(c.setup);
    lv_qrcode_set_size(c.qr, QR_SIZE);
    lv_qrcode_set_dark_color(c.qr, lv_color_black());
    lv_qrcode_set_light_color(c.qr, lv_color_white());
    lv_obj_set_style_border_color(c.qr, lv_color_white(), 0);
    lv_obj_set_style_border_width(c.qr, QR_QUIET, 0);
    lv_obj_set_style_radius(c.qr, 6, 0);
    lv_obj_align(c.qr, LV_ALIGN_LEFT_MID, 28, 0);

    int32_t x = 28 + QR_SIZE + 2 * QR_QUIET + 28;
    int32_t w = UI_W - x - 20;
    lv_obj_t *title = ui_label(c.setup, &ui_font_semibold_20, UI_TEXT, "Set up this panel");
    lv_obj_set_pos(title, x, 40);
    lv_obj_t *join = ui_label(c.setup, &ui_font_12, UI_SECONDARY,
                              "Scan the code with a phone to join");
    lv_obj_set_pos(join, x, 78);
    c.network = ui_label(c.setup, &ui_font_semibold_16, UI_TEXT, "");
    lv_obj_set_pos(c.network, x, 94);
    lv_obj_t *opens = ui_label(c.setup, &ui_font_12, UI_SECONDARY,
                               "and the setup page opens by itself.");
    lv_obj_set_pos(opens, x, 116);
    c.address_title = ui_label(c.setup, &ui_font_12, UI_SECONDARY,
                               "Or from a computer on this network:");
    lv_obj_set_pos(c.address_title, x, 146);
    c.address = ui_label(c.setup, &ui_font_semibold_16, UI_TEXT, "");
    ui_label_dot(c.address, w);
    lv_obj_set_pos(c.address, x, 162);
    c.cancel = button(c.setup, "Cancel", cancel_clicked);
    lv_obj_set_pos(c.cancel, x, 200);
}

void ui_connect_create(void)
{
    create_connecting();
    create_setup();
}

void ui_connect_show(const char *wifi_line, const char *ha_line, bool offer_setup)
{
    ui_set_text(c.wifi_line, wifi_line);
    ui_set_text(c.ha_line, ha_line);
    if (ha_line[0] == '\0') {
        lv_obj_add_flag(c.ha_line, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_remove_flag(c.ha_line, LV_OBJ_FLAG_HIDDEN);
    }
    if (offer_setup) {
        lv_obj_remove_flag(c.setup_button, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(c.setup_button, LV_OBJ_FLAG_HIDDEN);
    }
    if (ui.screen != UI_SCREEN_SETUP) {
        ui_load(UI_SCREEN_CONNECTING, c.connecting);
    }
}

void ui_setup_show(const char *network_name, const char *address, bool cancel)
{
    char join[64];
    snprintf(join, sizeof(join), "WIFI:T:nopass;S:%s;;", network_name);
    lv_qrcode_update(c.qr, join, (uint32_t)strlen(join));
    ui_set_text(c.network, network_name);
    char url[48];
    snprintf(url, sizeof(url), "http://%s/", address);
    ui_set_text(c.address, url);
    if (address[0] == '\0') {
        lv_obj_add_flag(c.address_title, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(c.address, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_remove_flag(c.address_title, LV_OBJ_FLAG_HIDDEN);
        lv_obj_remove_flag(c.address, LV_OBJ_FLAG_HIDDEN);
    }
    if (cancel) {
        lv_obj_remove_flag(c.cancel, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(c.cancel, LV_OBJ_FLAG_HIDDEN);
    }
    ui_load(UI_SCREEN_SETUP, c.setup);
}
