/* The UI's shared state and plumbing: actions, screens, the tick and the
   settings hold. */
#include <stdio.h>
#include <string.h>

#include "ui_internal.h"

ui_t ui;

void ui_emit(ui_action_kind_t kind, int value)
{
    if (ui.on_action != NULL) {
        const ui_action_t action = {.kind = kind, .value = value, .at_ms = ui.now_ms};
        ui.on_action(&action);
    }
}

void ui_load(ui_screen_id_t id, lv_obj_t *screen)
{
    ui.screen = id;
    if (lv_screen_active() != screen) {
        lv_screen_load_anim(screen, LV_SCR_LOAD_ANIM_FADE_IN, UI_ANIM_MS, 0, false);
    }
}

void ui_go_home(void)
{
    ui_home_refresh();
    ui_load(UI_SCREEN_HOME, ui_home_screen());
}

/* ---- A long hold: settings ---- */

static void settings_press_event(lv_event_t *event)
{
    static uint32_t pressed_at;
    static bool fired;
    lv_event_code_t code = lv_event_get_code(event);
    if (code == LV_EVENT_PRESSED) {
        pressed_at = lv_tick_get();
        fired = false;
    } else if (code == LV_EVENT_PRESSING && !fired &&
               lv_tick_elaps(pressed_at) >= UI_SETTINGS_PRESS_MS) {
        fired = true;
        ui_settings_open();
    }
}

void ui_add_settings_press(lv_obj_t *obj)
{
    lv_obj_add_flag(obj, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(obj, settings_press_event, LV_EVENT_PRESSED, NULL);
    lv_obj_add_event_cb(obj, settings_press_event, LV_EVENT_PRESSING, NULL);
}

/* ---- Shared pieces ---- */

static void done_event(lv_event_t *event)
{
    (void)event;
    ui_go_home();
}

lv_obj_t *ui_done_button(lv_obj_t *screen)
{
    lv_obj_t *button = lv_obj_create(screen);
    lv_obj_remove_style_all(button);
    lv_obj_set_size(button, 96, 24);
    lv_obj_align(button, LV_ALIGN_TOP_RIGHT, 0, 0);
    lv_obj_add_flag(button, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(button, done_event, LV_EVENT_CLICKED, NULL);
    lv_obj_t *label = ui_label(button, &ui_font_14, UI_TEXT, "Done  " ICON_X);
    lv_obj_align(label, LV_ALIGN_RIGHT_MID, -10, 0);
    return button;
}

lv_obj_t *ui_sheet_bar(lv_obj_t *screen, const char *title)
{
    lv_obj_t *label = ui_label(screen, &ui_font_semibold_14, UI_TEXT, title);
    lv_obj_set_pos(label, 10, 3);
    ui_done_button(screen);
    return label;
}

/* ---- The backlight ---- */

/* Always on, at the brightness setting; the slider moves it as it slides. */
static void update_backlight(void)
{
    if (ui.backlight != ui.brightness) {
        ui.backlight = ui.brightness;
        ui_emit(UI_BACKLIGHT, ui.brightness);
    }
}

/* ---- The public calls ---- */

void ui_init(ui_action_fn on_action, int brightness)
{
    memset(&ui, 0, sizeof(ui));
    ui.on_action = on_action;
    ui.brightness = brightness;
    ui.backlight = -1;
    ui_theme_init();
    ui_home_create();
    ui_settings_create();
    ui_connect_create();
    ui_connect_show("Starting", "", false);
}

void ui_show_panel(const panel_state_t *s, const panel_memory_t *m, const ui_link_t *link,
                   int64_t now_ms)
{
    ui.state = *s;
    ui.memory = *m;
    ui.link = *link;
    ui.have_state = true;
    ui.now_ms = now_ms;
    ui_home_refresh();
    /* Setup stays up until its Cancel, or the restart after a save. */
    if (ui.screen == UI_SCREEN_CONNECTING) {
        ui_load(UI_SCREEN_HOME, ui_home_screen());
    } else if (ui.screen == UI_SCREEN_SETTINGS) {
        ui_settings_refresh();
    }
}

bool ui_interruptible(void)
{
    return ui.screen == UI_SCREEN_HOME || ui.screen == UI_SCREEN_CONNECTING;
}

void ui_show_connecting(const char *wifi_line, const char *ha_line, bool offer_setup)
{
    ui_connect_show(wifi_line, ha_line, offer_setup);
}

void ui_show_setup(const char *network_name, const char *address, bool cancel)
{
    ui_setup_show(network_name, address, cancel);
}

void ui_tick(int64_t now_ms)
{
    ui.now_ms = now_ms;
    update_backlight();
    ui_home_tick(now_ms);
    if (ui.screen == UI_SCREEN_SETTINGS &&
        lv_display_get_inactive_time(NULL) >= UI_SETTINGS_IDLE_MS) {
        ui_go_home();
    }
}
