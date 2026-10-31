/* What the UI's screens share. */
#pragma once

#include "panel_fonts.h"
#include "panel_format.h"
#include "panel_logic.h"
#include "ui.h"
#include "ui_theme.h"

#define UI_HEATPUMP_IDLE_MS 15000
#define UI_VIEWER_IDLE_MS 60000
#define UI_SETTINGS_IDLE_MS 60000
#define UI_NEW_SIGHTING_MS (10 * 60 * 1000)
#define UI_SETTINGS_PRESS_MS 1000
#define UI_ANIM_MS 300

typedef enum {
    UI_SCREEN_CONNECTING,
    UI_SCREEN_SETUP,
    UI_SCREEN_HOME,
    UI_SCREEN_HEATPUMP,
    UI_SCREEN_VIEWER,
    UI_SCREEN_BIRDS,
    UI_SCREEN_SETTINGS,
} ui_screen_id_t;

typedef struct {
    bool pending;
    hvac_mode_t wanted;
    int64_t deadline;
} ui_mode_pending_t;

typedef struct {
    ui_action_fn on_action;
    int brightness; /* the daytime backlight, percent */
    int backlight;  /* the level last asked for; -1 to ask again */
    panel_state_t state;
    bool have_state;
    ui_link_t link;
    int64_t now_ms;
    int64_t seen_activity_ms;

    garage_arm_t garage;
    int garage_command; /* 1 open, 0 close: chosen when it armed */
    toggle_t door_light, exhaust_fan;
    setpoint_t setpoint;
    ui_mode_pending_t mode;
    dimmer_t dimmer;

    wildlife_sighting_t sightings[WILDLIFE_MAX_SIGHTINGS];
    int sighting_count;
    wildlife_bird_t birds[WILDLIFE_MAX_BIRDS];
    int bird_count;
    bool camera_ok;
    bool have_sightings;
    int64_t new_sighting_until;
    const lv_image_dsc_t *home_thumb;
    const lv_image_dsc_t *bird_photo;

    ui_screen_id_t screen;
} ui_t;

extern ui_t ui;

void ui_emit(ui_action_kind_t kind, int value);
/* HA answers, so controls act. */
bool ui_controls_enabled(void);
/* Shows screen as id, fading from the one before. */
void ui_load(ui_screen_id_t id, lv_obj_t *screen);
void ui_go_home(void);
/* A long press of a status bar opens settings: add this to its bar. */
void ui_add_settings_press(lv_obj_t *bar);
/* Scales image to cover w by h, centred, cropping what spills over. */
void ui_image_cover(lv_obj_t *image_obj, const lv_image_dsc_t *image, int32_t w, int32_t h);
/* Shakes obj sideways once, as a switch does when HA didn't take a tap. */
void ui_shake(lv_obj_t *obj);
/* "Capitalised" in out, from a camera name such as "back yard". */
void ui_capitalised(const char *text, char *out, size_t size);
/* "Done" with an x, top right of a sheet's bar; tapping it goes home. */
lv_obj_t *ui_done_button(lv_obj_t *screen);
/* A sheet's bar: its title on the left. */
lv_obj_t *ui_sheet_bar(lv_obj_t *screen, const char *title);

void ui_home_create(void);
lv_obj_t *ui_home_screen(void);
void ui_home_refresh(void);
void ui_home_tick(int64_t now_ms);
void ui_home_sightings(bool new_one);
void ui_home_set_thumb(const lv_image_dsc_t *image, bool fade);

/* "Off", "Auto", "Heat", "Cool", "Dry", "Fan"; "--" unknown. */
const char *ui_hvac_word(hvac_mode_t mode);
void ui_heatpump_create(void);
void ui_heatpump_open(void);
void ui_heatpump_refresh(void);

void ui_viewer_create(void);
void ui_viewer_open(int index);
void ui_viewer_photo(int index, bool full, const lv_image_dsc_t *image);
/* image is going away: stop showing it. */
void ui_viewer_forget(const lv_image_dsc_t *image);
void ui_viewer_sightings_changed(void);
void ui_birds_open(void);
void ui_birds_refresh(void);

void ui_settings_create(void);
void ui_settings_open(void);
void ui_settings_refresh(void);

void ui_connect_create(void);
void ui_connect_show(const char *wifi_line, const char *ha_line, bool offer_setup);
void ui_setup_show(const char *network_name, const char *address, bool cancel);
