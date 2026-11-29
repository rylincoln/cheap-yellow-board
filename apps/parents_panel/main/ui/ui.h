/* The parents' panel's screens, in LVGL. Call these on the LVGL task or with
   lvgl_port_lock held. The UI never waits on the network: it shows what it
   is given and reports taps as actions. */
#pragma once

#include <stdbool.h>
#include <stdint.h>

#include "lvgl.h"
#include "panel_model.h"
#include "panel_status.h"

typedef enum {
    UI_OPEN_SETUP,  /* start phone setup */
    UI_BRIGHTNESS,  /* value percent, from the settings slider: save it */
    UI_BACKLIGHT,   /* value percent: set the backlight now (the slider as it moves) */
    UI_CLOSE_SETUP, /* the setup screen's Cancel: stop phone setup */
} ui_action_kind_t;

typedef struct {
    ui_action_kind_t kind;
    int value;
    int64_t at_ms; /* when the UI emitted it, on ui_tick's clock */
} ui_action_t;

typedef void (*ui_action_fn)(const ui_action_t *action);

typedef struct {
    bool wifi_ok, ha_ok;
    char host[24], ip[16], version[32], wifi_note[32];
    int rssi;
    int64_t last_reply_ms; /* the last good HA reply, on now_ms's clock */
} ui_link_t;

/* Builds every screen and shows the connecting screen. brightness is the
   saved backlight, in percent. */
void ui_init(ui_action_fn on_action, int brightness);

/* The home screen, refreshed in place; loads it if the connecting screen
   shows. s is the last reply, m what the board remembers. */
void ui_show_panel(const panel_state_t *s, const panel_memory_t *m, const ui_link_t *link,
                   int64_t now_ms);
/* True on the home and connecting screens, where an update may take the
   screen without interrupting anything. */
bool ui_interruptible(void);
void ui_show_connecting(const char *wifi_line, const char *ha_line, bool offer_setup);
/* The access point to join, as a QR code, and the page's address on the
   board's own network ("" before it has joined one). cancel offers a
   Cancel button, which sends UI_CLOSE_SETUP. */
void ui_show_setup(const char *network_name, const char *address, bool cancel);
/* Leaves the setup screen for the home screen, or the connecting screen
   before any data; anywhere else, does nothing. */
void ui_leave_setup(void);

/* Every 50 ms or so: the update age, the cause as data ages, the settings
   sheet's idle timer, the backlight. */
void ui_tick(int64_t now_ms);
