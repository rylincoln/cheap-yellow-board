/* A sighting's photo, full screen, with a swipe through the recent ones;
   and the birds page. ✕, or 60 s untouched, returns home. */
#include <stdio.h>
#include <string.h>

#include "ui_internal.h"

#define BIRD_ROWS 7
#define BIRD_PHOTO 156

static struct {
    lv_obj_t *screen, *image, *placeholder, *name, *detail, *count, *hint;
    int index;
    char thumb_url[128]; /* which sighting shows, through list changes */
    const lv_image_dsc_t *shown; /* what the image shows */
    const lv_image_dsc_t *own;   /* the viewer's last image of its own */
    ui_photo_t kind; /* what the image shows */

    lv_obj_t *birds, *bird_photo, *bird_placeholder, *bird_name, *bird_detail;
    lv_obj_t *rows[BIRD_ROWS], *row_names[BIRD_ROWS], *row_times[BIRD_ROWS];
} v;

static void close_clicked(lv_event_t *event)
{
    (void)event;
    ui_go_home();
}

/* A round ✕, top right, with room around it for a thumb. */
static void close_button(lv_obj_t *screen)
{
    lv_obj_t *area = ui_box(screen);
    lv_obj_set_size(area, 64, 56);
    lv_obj_align(area, LV_ALIGN_TOP_RIGHT, 0, 0);
    lv_obj_add_flag(area, LV_OBJ_FLAG_CLICKABLE);
    lv_obj_add_event_cb(area, close_clicked, LV_EVENT_CLICKED, NULL);
    lv_obj_t *circle = ui_box(area);
    lv_obj_set_size(circle, 32, 32);
    lv_obj_align(circle, LV_ALIGN_TOP_RIGHT, -10, 10);
    lv_obj_set_style_radius(circle, LV_RADIUS_CIRCLE, 0);
    lv_obj_set_style_bg_color(circle, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(circle, LV_OPA_60, 0);
    lv_obj_center(ui_label(circle, &ui_font_14, UI_TEXT, ICON_X));
}

static void show(const lv_image_dsc_t *image, ui_photo_t kind)
{
    v.shown = image;
    v.kind = kind;
    ui_image_cover(v.image, image, UI_W, UI_H);
    if (image == NULL) {
        lv_obj_add_flag(v.image, LV_OBJ_FLAG_HIDDEN);
        lv_obj_remove_flag(v.placeholder, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_remove_flag(v.image, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(v.placeholder, LV_OBJ_FLAG_HIDDEN);
    }
}

static void refresh_caption(void)
{
    if (v.index < 0 || v.index >= ui.sighting_count) {
        return;
    }
    const wildlife_sighting_t *s = &ui.sightings[v.index];
    char camera[40], detail[96], count[24];
    ui_capitalised(s->camera, camera, sizeof(camera));
    snprintf(detail, sizeof(detail), "%s", camera);
    const char *more[] = {s->time, s->confidence};
    for (int i = 0; i < 2; i++) {
        if (more[i][0] != '\0') {
            size_t used = strlen(detail);
            snprintf(detail + used, sizeof(detail) - used, "%s%s",
                     used > 0 ? "  \xC2\xB7  " : "", more[i]);
        }
    }
    ui_set_text(v.name, s->label);
    ui_set_text(v.detail, detail);
    snprintf(count, sizeof(count), "%d of %d", v.index + 1, ui.sighting_count);
    ui_set_text(v.count, count);
    if (ui.sighting_count > 1) {
        lv_obj_remove_flag(v.hint, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(v.hint, LV_OBJ_FLAG_HIDDEN);
    }
}

static void go(int index)
{
    v.index = index;
    snprintf(v.thumb_url, sizeof(v.thumb_url), "%s", ui.sightings[index].thumb_url);
    show(index == 0 ? ui.home_thumb : NULL, UI_PHOTO_TILE);
    refresh_caption();
    ui_emit(UI_VIEW_SIGHTING, index);
}

static void gesture(lv_event_t *event)
{
    (void)event;
    lv_dir_t dir = lv_indev_get_gesture_dir(lv_indev_active());
    /* Left brings the next older sighting, as a page turns. */
    if (dir == LV_DIR_LEFT && v.index + 1 < ui.sighting_count) {
        go(v.index + 1);
    } else if (dir == LV_DIR_RIGHT && v.index > 0) {
        go(v.index - 1);
    }
}

static lv_obj_t *shade(lv_obj_t *screen, int32_t height, bool at_top)
{
    lv_obj_t *band = ui_box(screen);
    lv_obj_set_size(band, UI_W, height);
    lv_obj_align(band, at_top ? LV_ALIGN_TOP_MID : LV_ALIGN_BOTTOM_MID, 0, 0);
    lv_obj_set_style_bg_color(band, lv_color_black(), 0);
    lv_obj_set_style_bg_grad_color(band, lv_color_black(), 0);
    lv_obj_set_style_bg_grad_dir(band, LV_GRAD_DIR_VER, 0);
    lv_obj_set_style_bg_opa(band, LV_OPA_COVER, 0);
    lv_obj_set_style_bg_main_opa(band, at_top ? LV_OPA_50 : LV_OPA_TRANSP, 0);
    lv_obj_set_style_bg_grad_opa(band, at_top ? LV_OPA_TRANSP : LV_OPA_80, 0);
    return band;
}

static void create_viewer(void)
{
    v.screen = ui_screen();
    lv_obj_set_style_bg_color(v.screen, lv_color_black(), 0);
    lv_obj_add_event_cb(v.screen, gesture, LV_EVENT_GESTURE, NULL);

    v.placeholder = ui_label(v.screen, &ui_font_semibold_28, UI_IDLE, ICON_CAMERA);
    lv_obj_center(v.placeholder);
    v.image = lv_image_create(v.screen);
    lv_obj_add_flag(v.image, LV_OBJ_FLAG_HIDDEN);

    shade(v.screen, 48, true);
    shade(v.screen, 84, false);

    lv_obj_t *chip = ui_box(v.screen);
    lv_obj_add_style(chip, &ui_style_chip, 0);
    lv_obj_set_style_bg_color(chip, lv_color_black(), 0);
    lv_obj_set_style_bg_opa(chip, LV_OPA_60, 0);
    lv_obj_set_size(chip, LV_SIZE_CONTENT, LV_SIZE_CONTENT);
    lv_obj_set_pos(chip, 12, 14);
    v.count = ui_label(chip, &ui_font_12, UI_KNOB, "");

    close_button(v.screen);

    v.name = ui_label(v.screen, &ui_font_semibold_20, UI_TEXT, "");
    ui_label_dot(v.name, 300);
    lv_obj_align(v.name, LV_ALIGN_BOTTOM_LEFT, 14, -30);
    v.detail = ui_label(v.screen, &ui_font_12, UI_KNOB, "");
    ui_label_dot(v.detail, 300);
    lv_obj_align(v.detail, LV_ALIGN_BOTTOM_LEFT, 14, -12);
    v.hint = ui_label(v.screen, &ui_font_12, UI_KNOB,
                      ICON_CHEVRON_LEFT "  swipe for earlier  " ICON_CHEVRON_RIGHT);
    lv_obj_align(v.hint, LV_ALIGN_BOTTOM_RIGHT, -14, -12);
}

void ui_viewer_open(int index)
{
    if (index < 0 || index >= ui.sighting_count) {
        return;
    }
    go(index);
    ui_load(UI_SCREEN_VIEWER, v.screen);
}

void ui_viewer_photo(int index, ui_photo_t kind, const lv_image_dsc_t *image)
{
    if (index < 0) {
        return;
    }
    bool own = kind != UI_PHOTO_TILE;
    if (own) {
        /* This call ends the last one's life. */
        if (v.own != NULL && v.shown == v.own) {
            show(NULL, UI_PHOTO_TILE);
        }
        v.own = image;
    }
    if (ui.screen != UI_SCREEN_VIEWER || index != v.index) {
        return;
    }
    /* Never back from the photo to a thumbnail. */
    if (kind >= v.kind || v.shown == NULL) {
        show(image, kind);
    }
}

void ui_viewer_forget(const lv_image_dsc_t *image)
{
    if (image != NULL && v.shown == image) {
        show(NULL, UI_PHOTO_TILE);
    }
}

void ui_viewer_sightings_changed(void)
{
    if (ui.screen != UI_SCREEN_VIEWER) {
        return;
    }
    if (ui.sighting_count == 0) {
        ui_go_home();
        return;
    }
    for (int i = 0; i < ui.sighting_count; i++) {
        if (strcmp(ui.sightings[i].thumb_url, v.thumb_url) == 0) {
            v.index = i;
            refresh_caption();
            return;
        }
    }
    /* The one showing has gone from the list: show the newest. */
    go(0);
}

/* ---- Birds ---- */

static void create_birds(void)
{
    v.birds = ui_screen();
    ui_sheet_bar(v.birds, ICON_MUSIC "  Heard");

    lv_obj_t *left = ui_card(v.birds, 8, 24, 176, 240);
    lv_obj_t *frame = ui_box(left);
    lv_obj_set_size(frame, BIRD_PHOTO, BIRD_PHOTO);
    lv_obj_set_style_radius(frame, 6, 0);
    lv_obj_set_style_clip_corner(frame, true, 0);
    lv_obj_set_style_bg_color(frame, lv_color_hex(UI_TRACK), 0);
    lv_obj_set_style_bg_opa(frame, LV_OPA_COVER, 0);
    v.bird_placeholder = ui_label(frame, &ui_font_semibold_28, UI_IDLE, ICON_MUSIC);
    lv_obj_center(v.bird_placeholder);
    v.bird_photo = lv_image_create(frame);
    lv_obj_add_flag(v.bird_photo, LV_OBJ_FLAG_HIDDEN);
    v.bird_name = ui_label(left, &ui_font_semibold_16, UI_TEXT, "");
    ui_label_dot(v.bird_name, BIRD_PHOTO);
    lv_obj_set_pos(v.bird_name, 0, BIRD_PHOTO + 8);
    v.bird_detail = ui_label(left, &ui_font_12, UI_SECONDARY, "");
    lv_obj_set_pos(v.bird_detail, 0, BIRD_PHOTO + 30);

    lv_obj_t *right = ui_card(v.birds, 192, 24, 280, 240);
    lv_obj_set_style_pad_ver(right, 6, 0);
    for (int i = 0; i < BIRD_ROWS; i++) {
        v.rows[i] = ui_box(right);
        lv_obj_set_size(v.rows[i], lv_pct(100), 32);
        lv_obj_set_pos(v.rows[i], 0, i * 32);
        if (i > 0) {
            lv_obj_set_style_border_side(v.rows[i], LV_BORDER_SIDE_TOP, 0);
            lv_obj_set_style_border_width(v.rows[i], 1, 0);
            lv_obj_set_style_border_color(v.rows[i], lv_color_hex(UI_TRACK), 0);
        }
        v.row_names[i] = ui_label(v.rows[i], &ui_font_14, UI_TEXT, "");
        ui_label_dot(v.row_names[i], 170);
        lv_obj_align(v.row_names[i], LV_ALIGN_LEFT_MID, 0, 0);
        v.row_times[i] = ui_label(v.rows[i], &ui_font_12, UI_SECONDARY, "");
        lv_obj_align(v.row_times[i], LV_ALIGN_RIGHT_MID, 0, 0);
    }
}

void ui_birds_open(void)
{
    if (ui.bird_count == 0) {
        return;
    }
    ui_emit(UI_VIEW_BIRDS, 0);
    ui_birds_refresh();
    ui_load(UI_SCREEN_BIRDS, v.birds);
}

void ui_birds_refresh(void)
{
    if (ui.bird_photo != NULL) {
        ui_image_cover(v.bird_photo, ui.bird_photo, BIRD_PHOTO, BIRD_PHOTO);
        lv_obj_remove_flag(v.bird_photo, LV_OBJ_FLAG_HIDDEN);
        lv_obj_add_flag(v.bird_placeholder, LV_OBJ_FLAG_HIDDEN);
    } else {
        lv_obj_add_flag(v.bird_photo, LV_OBJ_FLAG_HIDDEN);
        lv_obj_remove_flag(v.bird_placeholder, LV_OBJ_FLAG_HIDDEN);
    }
    if (ui.bird_count > 0) {
        const wildlife_bird_t *b = &ui.birds[0];
        char detail[48];
        snprintf(detail, sizeof(detail), "%s%s%s", b->time,
                 b->time[0] && b->confidence[0] ? "  \xC2\xB7  " : "", b->confidence);
        ui_set_text(v.bird_name, b->label);
        ui_set_text(v.bird_detail, detail);
    }
    for (int i = 0; i < BIRD_ROWS; i++) {
        bool used = i < ui.bird_count;
        ui_set_text(v.row_names[i], used ? ui.birds[i].label : "");
        ui_set_text(v.row_times[i], used ? ui.birds[i].time : "");
        if (used) {
            lv_obj_remove_flag(v.rows[i], LV_OBJ_FLAG_HIDDEN);
        } else {
            lv_obj_add_flag(v.rows[i], LV_OBJ_FLAG_HIDDEN);
        }
    }
}

void ui_viewer_create(void)
{
    create_viewer();
    create_birds();
}
