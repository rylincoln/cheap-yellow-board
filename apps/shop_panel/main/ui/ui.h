/* The shop panel's screens, in LVGL. Call these on the LVGL task or with
   lvgl_port_lock held. The UI never waits on the network: it shows what it
   is given and reports taps as actions. */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "lvgl.h"
#include "panel_model.h"
#include "wildlife.h"

typedef enum {
    UI_GARAGE,        /* value 1 opens, 0 closes */
    UI_DOOR_LIGHT,    /* value 1 on, 0 off */
    UI_EXHAUST_FAN,   /* value 1 on, 0 off */
    UI_HVAC_MODE,     /* value an hvac_mode_t */
    UI_SETPOINT,      /* value whole degrees */
    UI_OPEN_SETUP,    /* start phone setup */
    UI_BRIGHTNESS,    /* value percent, from the settings slider: save it */
    UI_VIEW_SIGHTING, /* value the sighting's index: fetch its photos */
    UI_VIEW_BIRDS,    /* fetch the newest bird's species photo */
    UI_BACKLIGHT,     /* value percent: set the backlight now (night dimming) */
    UI_CLOSE_SETUP,   /* the setup screen's Cancel: stop phone setup */
} ui_action_kind_t;

typedef struct {
    ui_action_kind_t kind;
    int value;
} ui_action_t;

typedef void (*ui_action_fn)(const ui_action_t *action);

typedef struct {
    bool wifi_ok, ha_ok, camera_ok;
    char host[24], ip[16], version[32], wifi_note[32];
    int rssi;
    int64_t last_reply_ms; /* the last good HA reply, on now_ms's clock */
} ui_link_t;

/* Builds every screen and shows the connecting screen. brightness is the
   saved daytime backlight, in percent. */
void ui_init(ui_action_fn on_action, int brightness);

/* The home screen, refreshed in place; loads it if another screen shows. */
void ui_show_panel(const panel_state_t *s, const ui_link_t *link, int64_t now_ms);
/* True on the home and connecting screens, where an update may take the
   screen without interrupting anything. */
bool ui_interruptible(void);
void ui_show_connecting(const char *wifi_line, const char *ha_line, bool offer_setup);
/* The access point to join, as a QR code, and the page's address on the
   board's own network ("" before it has joined one). cancel offers a
   Cancel button, which sends UI_CLOSE_SETUP. */
void ui_show_setup(const char *network_name, const char *address, bool cancel);

void ui_set_sightings(const wildlife_sighting_t *s, int count, const wildlife_bird_t *birds,
                      int bird_count, bool camera_ok);
/* A decoded photo. Sighting 0's thumbnail (full false) is the home tile's,
   and the viewer shows it too; it stays in use until the next one arrives
   and for UI_ANIM_MS after, while it fades out, so decode thumbnails into
   two buffers in turn. A full image, or another sighting's thumbnail, is
   the viewer's: it stays in use until the next one for the viewer arrives.
   With sighting_index -1 it is the newest bird's species photo, in use
   until the next. */
void ui_set_photo(int sighting_index, bool full, const lv_image_dsc_t *image);

/* Every 50 ms or so: arming bars, switch time-outs, the set point's send,
   sheet and viewer idle timers, night dimming, the clock. */
void ui_tick(int64_t now_ms);
