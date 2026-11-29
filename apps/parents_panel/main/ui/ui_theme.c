#include "ui_theme.h"

#include <stdio.h>
#include <string.h>

#include "panel_fonts.h"

lv_font_t ui_font_12, ui_font_14, ui_font_16, ui_font_semibold_14, ui_font_semibold_16,
    ui_font_semibold_20, ui_font_semibold_22, ui_font_semibold_30;

lv_style_t ui_style_screen, ui_style_card, ui_style_title, ui_style_secondary, ui_style_value,
    ui_style_chip, ui_style_pressed;

static void with_icons(lv_font_t *font, const lv_font_t *text, const lv_font_t *icons)
{
    *font = *text;
    font->fallback = icons;
}

void ui_theme_init(void)
{
    with_icons(&ui_font_12, &inter_12, &icons_12);
    with_icons(&ui_font_14, &inter_14, &icons_14);
    with_icons(&ui_font_semibold_14, &inter_semibold_14, &icons_14);
    with_icons(&ui_font_semibold_16, &inter_semibold_16, &icons_14);
    with_icons(&ui_font_semibold_20, &inter_semibold_20, &icons_20);
    with_icons(&ui_font_16, &inter_16, &icons_14);
    with_icons(&ui_font_semibold_22, &inter_semibold_22, &icons_22);
    with_icons(&ui_font_semibold_30, &inter_semibold_30, &icons_30);

    lv_style_init(&ui_style_screen);
    lv_style_set_bg_color(&ui_style_screen, lv_color_hex(UI_BG));
    lv_style_set_bg_opa(&ui_style_screen, LV_OPA_COVER);
    lv_style_set_text_color(&ui_style_screen, lv_color_hex(UI_TEXT));
    lv_style_set_text_font(&ui_style_screen, &ui_font_14);
    lv_style_set_pad_all(&ui_style_screen, 0);
    lv_style_set_border_width(&ui_style_screen, 0);

    lv_style_init(&ui_style_card);
    lv_style_set_bg_color(&ui_style_card, lv_color_hex(UI_CARD));
    lv_style_set_bg_opa(&ui_style_card, LV_OPA_COVER);
    lv_style_set_radius(&ui_style_card, UI_RADIUS);
    lv_style_set_border_width(&ui_style_card, 0);
    lv_style_set_pad_hor(&ui_style_card, 10);
    lv_style_set_pad_ver(&ui_style_card, 8);
    lv_style_set_shadow_width(&ui_style_card, 0);

    lv_style_init(&ui_style_title);
    lv_style_set_text_font(&ui_style_title, &ui_font_12);
    lv_style_set_text_color(&ui_style_title, lv_color_hex(UI_SECONDARY));

    lv_style_init(&ui_style_secondary);
    lv_style_set_text_font(&ui_style_secondary, &ui_font_12);
    lv_style_set_text_color(&ui_style_secondary, lv_color_hex(UI_SECONDARY));

    lv_style_init(&ui_style_value);
    lv_style_set_text_font(&ui_style_value, &ui_font_semibold_16);
    lv_style_set_text_color(&ui_style_value, lv_color_hex(UI_TEXT));

    lv_style_init(&ui_style_chip);
    lv_style_set_bg_color(&ui_style_chip, lv_color_hex(UI_TRACK));
    lv_style_set_bg_opa(&ui_style_chip, LV_OPA_COVER);
    lv_style_set_radius(&ui_style_chip, 8);
    lv_style_set_pad_hor(&ui_style_chip, 7);
    lv_style_set_pad_ver(&ui_style_chip, 2);
    lv_style_set_text_font(&ui_style_chip, &ui_font_12);
    lv_style_set_text_color(&ui_style_chip, lv_color_hex(UI_TEXT));

    /* A press lifts the card slightly instead of the default theme's grow. */
    lv_style_init(&ui_style_pressed);
    lv_style_set_bg_color(&ui_style_pressed, lv_color_hex(0x252932));
}

lv_obj_t *ui_screen(void)
{
    lv_obj_t *screen = lv_obj_create(NULL);
    lv_obj_remove_style_all(screen);
    lv_obj_add_style(screen, &ui_style_screen, 0);
    lv_obj_remove_flag(screen, LV_OBJ_FLAG_SCROLLABLE);
    return screen;
}

lv_obj_t *ui_card(lv_obj_t *parent, int32_t x, int32_t y, int32_t w, int32_t h)
{
    lv_obj_t *card = lv_obj_create(parent);
    lv_obj_remove_style_all(card);
    lv_obj_add_style(card, &ui_style_card, 0);
    lv_obj_add_style(card, &ui_style_pressed, LV_STATE_PRESSED);
    lv_obj_set_pos(card, x, y);
    lv_obj_set_size(card, w, h);
    lv_obj_remove_flag(card, LV_OBJ_FLAG_SCROLLABLE);
    lv_obj_remove_flag(card, LV_OBJ_FLAG_CLICKABLE);
    return card;
}

lv_obj_t *ui_label(lv_obj_t *parent, const lv_font_t *font, uint32_t color, const char *text)
{
    lv_obj_t *label = lv_label_create(parent);
    lv_obj_set_style_text_font(label, font, 0);
    lv_obj_set_style_text_color(label, lv_color_hex(color), 0);
    lv_label_set_text(label, text);
    return label;
}

void ui_set_text(lv_obj_t *label, const char *text)
{
    const char *current = lv_label_get_text(label);
    if (current == NULL || strcmp(current, text) != 0) {
        lv_label_set_text(label, text);
    }
}

void ui_set_color(lv_obj_t *obj, uint32_t color)
{
    lv_color_t wanted = lv_color_hex(color);
    if (!lv_color_eq(lv_obj_get_style_text_color(obj, 0), wanted)) {
        lv_obj_set_style_text_color(obj, wanted, 0);
    }
}

lv_obj_t *ui_box(lv_obj_t *parent)
{
    lv_obj_t *box = lv_obj_create(parent);
    lv_obj_remove_style_all(box);
    lv_obj_remove_flag(box, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_remove_flag(box, LV_OBJ_FLAG_SCROLLABLE);
    return box;
}

lv_obj_t *ui_spangroup(lv_obj_t *parent)
{
    lv_obj_t *group = lv_spangroup_create(parent);
    lv_obj_remove_flag(group, LV_OBJ_FLAG_CLICKABLE);
    lv_spangroup_set_mode(group, LV_SPAN_MODE_EXPAND);
    return group;
}

void ui_span_add(ui_span_t *s, lv_obj_t *group, const lv_font_t *font, uint32_t color,
                 const char *text)
{
    s->group = group;
    s->span = lv_spangroup_new_span(group);
    s->text[0] = '\0';
    s->color = color;
    lv_style_set_text_font(lv_span_get_style(s->span), font);
    lv_style_set_text_color(lv_span_get_style(s->span), lv_color_hex(color));
    ui_span_set(s, text);
    lv_spangroup_refr_mode(group);
}

void ui_span_set(ui_span_t *s, const char *text)
{
    if (strcmp(s->text, text) == 0 && s->text[0] != '\0') {
        return;
    }
    snprintf(s->text, sizeof(s->text), "%s", text);
    lv_span_set_text(s->span, s->text);
}

void ui_span_color(ui_span_t *s, uint32_t color)
{
    if (s->color != color) {
        s->color = color;
        lv_style_set_text_color(lv_span_get_style(s->span), lv_color_hex(color));
        lv_obj_invalidate(s->group);
    }
}

void ui_label_dot(lv_obj_t *label, int32_t width)
{
    lv_label_set_long_mode(label, LV_LABEL_LONG_DOT);
    lv_obj_set_size(label, width, lv_font_get_line_height(lv_obj_get_style_text_font(label, 0)));
}
