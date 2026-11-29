/* What the UI's screens share. */
#pragma once

#include "panel_fonts.h"
#include "panel_format.h"
#include "panel_status.h"
#include "panel_view.h"
#include "ui.h"
#include "ui_theme.h"

#define UI_SETTINGS_IDLE_MS 60000
/* A hold this long on the forecast band opens settings: long enough that
   a parent's resting hand doesn't. */
#define UI_SETTINGS_PRESS_MS 2000
/* Screen changes only; values change in place, without animation. */
#define UI_ANIM_MS 150

typedef enum {
    UI_SCREEN_CONNECTING,
    UI_SCREEN_SETUP,
    UI_SCREEN_HOME,
    UI_SCREEN_SETTINGS,
} ui_screen_id_t;

typedef struct {
    ui_action_fn on_action;
    int brightness; /* the backlight, percent */
    int backlight;  /* the level last asked for; -1 to ask again */
    panel_state_t state;
    panel_memory_t memory;
    bool have_state;
    ui_link_t link;
    int64_t now_ms;
    ui_screen_id_t screen;
} ui_t;

extern ui_t ui;

void ui_emit(ui_action_kind_t kind, int value);
/* Shows screen as id, fading from the one before. */
void ui_load(ui_screen_id_t id, lv_obj_t *screen);
void ui_go_home(void);
/* A UI_SETTINGS_PRESS_MS hold on obj opens settings. */
void ui_add_settings_press(lv_obj_t *obj);
/* "Done" with an x, top right of a sheet's bar; tapping it goes home. */
lv_obj_t *ui_done_button(lv_obj_t *screen);
/* A sheet's bar: its title on the left. */
lv_obj_t *ui_sheet_bar(lv_obj_t *screen, const char *title);

void ui_home_create(void);
lv_obj_t *ui_home_screen(void);
void ui_home_refresh(void);
void ui_home_tick(int64_t now_ms);

void ui_settings_create(void);
void ui_settings_open(void);
void ui_settings_refresh(void);

void ui_connect_create(void);
void ui_connect_show(const char *wifi_line, const char *ha_line, bool offer_setup);
void ui_setup_show(const char *network_name, const char *address, bool cancel);
