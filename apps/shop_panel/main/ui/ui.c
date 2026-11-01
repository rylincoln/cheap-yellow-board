/* The UI's shared state and plumbing: actions, screens, the tick, night
   dimming and where photos go. */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "ui_internal.h"

ui_t ui;

void ui_emit(ui_action_kind_t kind, int value)
{
    if (ui.on_action != NULL) {
        const ui_action_t action = {.kind = kind, .value = value};
        ui.on_action(&action);
    }
}

bool ui_controls_enabled(void)
{
    return ui.have_state && ui.link.ha_ok;
}

void ui_load(ui_screen_id_t id, lv_obj_t *screen)
{
    ui.screen = id;
    if (lv_screen_active() != screen) {
        lv_screen_load_anim(screen, LV_SCR_LOAD_ANIM_FADE_IN, 150, 0, false);
    }
}

void ui_go_home(void)
{
    ui_home_refresh();
    ui_load(UI_SCREEN_HOME, ui_home_screen());
}

/* ---- Long press on a status bar: settings ---- */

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

void ui_add_settings_press(lv_obj_t *bar)
{
    lv_obj_add_flag(bar, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(bar, settings_press_event, LV_EVENT_PRESSED, NULL);
    lv_obj_add_event_cb(bar, settings_press_event, LV_EVENT_PRESSING, NULL);
}

/* ---- Shared pieces ---- */

void ui_image_cover(lv_obj_t *image_obj, const lv_image_dsc_t *image, int32_t w, int32_t h)
{
    lv_obj_set_size(image_obj, w, h);
    if (image == NULL || image->header.w == 0 || image->header.h == 0) {
        lv_image_set_src(image_obj, NULL);
        return;
    }
    uint32_t scale_x = ((uint32_t)w * 256 + image->header.w - 1) / image->header.w;
    uint32_t scale_y = ((uint32_t)h * 256 + image->header.h - 1) / image->header.h;
    lv_image_set_src(image_obj, image);
    lv_image_set_inner_align(image_obj, LV_IMAGE_ALIGN_CENTER);
    lv_image_set_scale(image_obj, scale_x > scale_y ? scale_x : scale_y);
}

static void shake_exec(void *obj, int32_t t)
{
    /* Three swings of up to 4 px, dying away over the animation. */
    int32_t swing = lv_trigo_sin((int16_t)(t * 1080 / 1000 % 360));
    int32_t offset = 4 * swing / LV_TRIGO_SIN_MAX * (1000 - t) / 1000;
    lv_obj_set_style_translate_x(obj, offset, 0);
}

void ui_shake(lv_obj_t *obj)
{
    lv_anim_t anim;
    lv_anim_init(&anim);
    lv_anim_set_var(&anim, obj);
    lv_anim_set_values(&anim, 0, 1000);
    lv_anim_set_duration(&anim, UI_ANIM_MS);
    lv_anim_set_exec_cb(&anim, shake_exec);
    lv_anim_start(&anim);
}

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

void ui_capitalised(const char *text, char *out, size_t size)
{
    snprintf(out, size, "%s", text);
    if (out[0] >= 'a' && out[0] <= 'z') {
        out[0] = (char)(out[0] - 'a' + 'A');
    }
}

/* ---- Night ---- */

/* While dimmed the top layer takes the touch, so it only wakes the screen. */
static void wake_event(lv_event_t *event)
{
    (void)event;
    bool sun_up = !ui.have_state || ui.state.sun_up;
    dimmer_touch(&ui.dimmer, sun_up, ui.now_ms);
}

static void update_dimming(int64_t now_ms)
{
    bool sun_up = !ui.have_state || ui.state.sun_up;
    /* A touch any time keeps the screen awake for another minute. */
    int64_t activity = now_ms - (int64_t)lv_display_get_inactive_time(NULL);
    if (activity > ui.seen_activity_ms) {
        ui.seen_activity_ms = activity;
        if (!lv_obj_has_flag(lv_layer_top(), LV_OBJ_FLAG_CLICKABLE)) {
            dimmer_touch(&ui.dimmer, sun_up, activity);
        }
    }
    int level = dimmer_level(&ui.dimmer, sun_up, ui.brightness, now_ms);
    if (level != ui.backlight) {
        ui.backlight = level;
        ui_emit(UI_BACKLIGHT, level);
    }
    bool dimmed = level < ui.brightness;
    lv_indev_t *pointer = lv_indev_get_next(NULL);
    bool touching = pointer != NULL && lv_indev_get_state(pointer) == LV_INDEV_STATE_PRESSED;
    if (dimmed && !lv_obj_has_flag(lv_layer_top(), LV_OBJ_FLAG_CLICKABLE)) {
        lv_obj_add_flag(lv_layer_top(), LV_OBJ_FLAG_CLICKABLE);
    } else if (!dimmed && !touching && lv_obj_has_flag(lv_layer_top(), LV_OBJ_FLAG_CLICKABLE)) {
        /* Once the waking finger lifts, touches reach the screen again. */
        lv_obj_remove_flag(lv_layer_top(), LV_OBJ_FLAG_CLICKABLE);
    }
}

/* ---- The public calls ---- */

void ui_init(ui_action_fn on_action, int brightness)
{
    memset(&ui, 0, sizeof(ui));
    ui.on_action = on_action;
    ui.brightness = brightness;
    ui.backlight = -1;
    ui.camera_ok = true;
    ui.mode.wanted = HVAC_UNKNOWN;
    ui_theme_init();
    lv_obj_add_event_cb(lv_layer_top(), wake_event, LV_EVENT_PRESSED, NULL);
    ui_home_create();
    ui_heatpump_create();
    ui_viewer_create();
    ui_settings_create();
    ui_connect_create();
    ui_connect_show("Starting", "", false);
}

void ui_show_panel(const panel_state_t *s, const ui_link_t *link, int64_t now_ms)
{
    ui.state = *s;
    ui.link = *link;
    ui.have_state = true;
    ui.now_ms = now_ms;
    if (s->target.known) {
        setpoint_follow(&ui.setpoint, (int)lround(s->target.value), now_ms);
    }
    if (ui.mode.pending && s->hvac == ui.mode.wanted) {
        ui.mode.pending = false;
    }
    if (!ui_controls_enabled()) {
        garage_arm_cancel(&ui.garage);
    }
    ui_home_refresh();
    /* Setup stays up until its Cancel, or the restart after a save. */
    if (ui.screen == UI_SCREEN_CONNECTING) {
        ui_load(UI_SCREEN_HOME, ui_home_screen());
    } else if (ui.screen == UI_SCREEN_HEATPUMP) {
        ui_heatpump_refresh();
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

void ui_set_sightings(const wildlife_sighting_t *s, int count, const wildlife_bird_t *birds,
                      int bird_count, bool camera_ok)
{
    count = count < 0 ? 0 : count > WILDLIFE_MAX_SIGHTINGS ? WILDLIFE_MAX_SIGHTINGS : count;
    bird_count = bird_count < 0                    ? 0
                 : bird_count > WILDLIFE_MAX_BIRDS ? WILDLIFE_MAX_BIRDS
                                                   : bird_count;
    bool new_one = ui.have_sightings && count > 0 &&
                   (ui.sighting_count == 0 ||
                    strcmp(s[0].thumb_url, ui.sightings[0].thumb_url) != 0);
    if (count > 0) {
        memcpy(ui.sightings, s, (size_t)count * sizeof(*s));
    }
    ui.sighting_count = count;
    if (bird_count > 0) {
        memcpy(ui.birds, birds, (size_t)bird_count * sizeof(*birds));
    }
    ui.bird_count = bird_count;
    ui.camera_ok = camera_ok;
    ui.have_sightings = true;
    if (new_one) {
        ui.new_sighting_until = ui.now_ms + UI_NEW_SIGHTING_MS;
    }
    ui_home_sightings(new_one);
    ui_viewer_sightings_changed();
    if (ui.screen == UI_SCREEN_BIRDS) {
        ui_birds_refresh();
    }
}

void ui_set_photo(int sighting_index, bool full, const lv_image_dsc_t *image)
{
    if (sighting_index < 0) {
        ui.bird_photo = image;
        if (ui.screen == UI_SCREEN_BIRDS) {
            ui_birds_refresh();
        }
        return;
    }
    if (sighting_index == 0 && !full) {
        const lv_image_dsc_t *old = ui.home_thumb;
        ui.home_thumb = image;
        ui_home_set_thumb(image, old != NULL && old != image);
        if (old != image) {
            ui_viewer_forget(old);
        }
    }
    ui_viewer_photo(sighting_index, full, image);
}

void ui_tick(int64_t now_ms)
{
    ui.now_ms = now_ms;
    update_dimming(now_ms);

    int send;
    if (setpoint_due(&ui.setpoint, now_ms, &send)) {
        ui_emit(UI_SETPOINT, send);
    }
    if (ui.mode.pending && now_ms > ui.mode.deadline) {
        ui.mode.pending = false;
        if (ui.screen == UI_SCREEN_HEATPUMP) {
            ui_heatpump_refresh();
        }
    }
    ui_home_tick(now_ms);

    uint32_t idle = lv_display_get_inactive_time(NULL);
    if ((ui.screen == UI_SCREEN_HEATPUMP && idle >= UI_HEATPUMP_IDLE_MS) ||
        ((ui.screen == UI_SCREEN_VIEWER || ui.screen == UI_SCREEN_BIRDS) &&
         idle >= UI_VIEWER_IDLE_MS) ||
        (ui.screen == UI_SCREEN_SETTINGS && idle >= UI_SETTINGS_IDLE_MS)) {
        ui_go_home();
    }
}
