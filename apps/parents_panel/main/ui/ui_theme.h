/* The panel's look: the palette of the user's HA dashboard, Inter, and the
   styles every screen shares. */
#pragma once

#include "lvgl.h"

#define UI_BG 0x0E1014
#define UI_CARD 0x1B1E25
#define UI_TEXT 0xE8EAED
#define UI_SECONDARY 0x9AA0A6
#define UI_TRACK 0x2A2E37
#define UI_IDLE 0x3A3F4A
#define UI_GREEN 0x22C55E
#define UI_GREEN_TEXT 0x4ADE80
#define UI_AMBER 0xF59E0B
#define UI_AMBER_TEXT 0xFBBF24
#define UI_AMBER_DEEP 0x4A3410
#define UI_AMBER_TRACK 0x3A2A10
#define UI_BLUE 0x3B82F6
#define UI_RED 0xEF4444
#define UI_KNOB 0xCFD3DA
#define UI_SEGMENT_BG 0x12141A
#define UI_STALE 0x6B7078

#define UI_W 480
#define UI_H 272
#define UI_RADIUS 9
#define UI_DISABLED_OPA LV_OPA_40

/* Text fonts that also draw the Lucide icons, so one label can hold
   "☀ 599 W": the icon glyphs come from the icon font as a fallback. */
extern lv_font_t ui_font_12, ui_font_14, ui_font_semibold_14, ui_font_semibold_16,
    ui_font_semibold_20, ui_font_semibold_28, ui_font_semibold_36;

extern lv_style_t ui_style_screen, ui_style_card, ui_style_title, ui_style_secondary,
    ui_style_value, ui_style_chip, ui_style_pressed;

void ui_theme_init(void);

/* A card at x, y of w by h, not scrollable, on parent. */
lv_obj_t *ui_card(lv_obj_t *parent, int32_t x, int32_t y, int32_t w, int32_t h);
/* A label in font and colour, no wrapping. */
lv_obj_t *ui_label(lv_obj_t *parent, const lv_font_t *font, uint32_t color, const char *text);
/* One line, width wide, ending in an ellipsis when the text is longer. */
void ui_label_dot(lv_obj_t *label, int32_t width);
/* Sets a label's text only when it changed, so nothing redraws needlessly. */
void ui_set_text(lv_obj_t *label, const char *text);
void ui_set_color(lv_obj_t *obj, uint32_t color);
/* A screen in the panel's background colour, not scrollable. */
lv_obj_t *ui_screen(void);
/* A bare object: no style, not clickable, not scrollable, so a tap on it
   reaches the tile it sits on. */
lv_obj_t *ui_box(lv_obj_t *parent);

/* Runs of text in different fonts or colours on one baseline: "68.5°" big,
   " inside" small. The group sizes itself to its text. */
typedef struct {
    lv_obj_t *group;
    lv_span_t *span;
    char text[32];
    uint32_t color;
} ui_span_t;
lv_obj_t *ui_spangroup(lv_obj_t *parent);
void ui_span_add(ui_span_t *s, lv_obj_t *group, const lv_font_t *font, uint32_t color,
                 const char *text);
/* Each changes the span only when it differs. */
void ui_span_set(ui_span_t *s, const char *text);
void ui_span_color(ui_span_t *s, uint32_t color);
