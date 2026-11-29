#include "wildlife.h"

#include <stdio.h>
#include <string.h>

#include "json_scan.h"

/* The longest member any element keeps, a URL, plus its terminator. */
#define MEMBER_MAX 128

/* Copies the string member name of the element into out. Returns false,
   with out empty, when the member is missing, isn't a string, or is longer
   than size - 1 characters once decoded. */
static bool copy_member(const char *json, json_value_t element, const char *name, char *out,
                        size_t size)
{
    char text[MEMBER_MAX + 1]; /* a character past the longest */
    json_value_t value;
    out[0] = '\0';
    if (size > MEMBER_MAX || !json_object_field(json, element.start, element.end, name, &value) ||
        !json_value_string(json, value, text, size + 1) || strlen(text) >= size) {
        return false;
    }
    memcpy(out, text, strlen(text) + 1);
    return true;
}

/* Copies a path on the gallery; anything else leaves out empty. */
static void copy_path(const char *json, json_value_t element, const char *name, char *out,
                      size_t size)
{
    if (!copy_member(json, element, name, out, size) || out[0] != '/') {
        out[0] = '\0';
    }
}

/* Reads one element of the birds array into item; false when it has no
   label that fits, so it is left out. */
static bool read_bird(const char *json, json_value_t element, void *item)
{
    wildlife_bird_t *bird = item;
    if (!copy_member(json, element, "label", bird->label, sizeof(bird->label)) ||
        bird->label[0] == '\0') {
        return false;
    }
    copy_member(json, element, "time", bird->time, sizeof(bird->time));
    copy_member(json, element, "confidence", bird->confidence, sizeof(bird->confidence));
    copy_path(json, element, "photo_url", bird->photo_url, sizeof(bird->photo_url));
    return true;
}

static bool read_sighting(const char *json, json_value_t element, void *item)
{
    wildlife_sighting_t *sighting = item;
    if (!copy_member(json, element, "label", sighting->label, sizeof(sighting->label)) ||
        sighting->label[0] == '\0') {
        return false;
    }
    copy_member(json, element, "camera", sighting->camera, sizeof(sighting->camera));
    copy_member(json, element, "time", sighting->time, sizeof(sighting->time));
    copy_member(json, element, "confidence", sighting->confidence, sizeof(sighting->confidence));
    copy_path(json, element, "thumb_url", sighting->thumb_url, sizeof(sighting->thumb_url));
    copy_path(json, element, "image_url", sighting->image_url, sizeof(sighting->image_url));
    return true;
}

typedef bool (*read_item_fn)(const char *json, json_value_t element, void *item);

/* Reads the array at the cursor into items of item_size bytes, up to max.
   Returns how many it stored, or -1 when the array is cut off or malformed. */
static int read_array(json_cursor_t *cursor, read_item_fn read_item, void *items,
                      size_t item_size, int max)
{
    int count = 0;
    ++cursor->position; /* the '[' */
    json_skip_whitespace(cursor);
    if (cursor->position < cursor->length && cursor->data[cursor->position] == ']') {
        return 0;
    }
    while (count < max) {
        json_skip_whitespace(cursor);
        json_value_t element = {.start = cursor->position};
        if (!json_skip_value(cursor, 0)) {
            return -1;
        }
        element.end = cursor->position;
        char *item = (char *)items + (size_t)count * item_size;
        memset(item, 0, item_size);
        if (read_item(cursor->data, element, item)) {
            ++count;
        }
        json_skip_whitespace(cursor);
        if (cursor->position >= cursor->length) {
            return -1;
        }
        char delimiter = cursor->data[cursor->position++];
        if (delimiter == ']') {
            return count;
        }
        if (delimiter != ',') {
            return -1;
        }
    }
    return count;
}

/* Reads up to max items from the reply's array member name. Other members
   before it are skipped whole; reading ends with the array, so nothing
   after it is needed. */
static int parse_array(const char *json, size_t length, const char *name, read_item_fn read_item,
                       void *items, size_t item_size, int max)
{
    json_cursor_t cursor = {.data = json, .length = length, .position = 0};
    json_skip_whitespace(&cursor);
    if (cursor.position >= length || json[cursor.position++] != '{') {
        return -1;
    }
    json_skip_whitespace(&cursor);
    if (cursor.position < length && json[cursor.position] == '}') {
        return -1;
    }
    while (cursor.position < length) {
        char key[16];
        if (!json_parse_string(&cursor, key, sizeof(key))) {
            return -1;
        }
        json_skip_whitespace(&cursor);
        if (cursor.position >= length || json[cursor.position++] != ':') {
            return -1;
        }
        json_skip_whitespace(&cursor);
        if (strcmp(key, name) == 0) {
            if (cursor.position >= length || json[cursor.position] != '[') {
                return -1;
            }
            return read_array(&cursor, read_item, items, item_size, max);
        }
        if (!json_skip_value(&cursor, 0)) {
            return -1;
        }
        json_skip_whitespace(&cursor);
        if (cursor.position >= length || json[cursor.position++] != ',') {
            return -1; /* the object ended, or broke off, without the array */
        }
        json_skip_whitespace(&cursor);
    }
    return -1;
}

int wildlife_parse_birds(const char *json, size_t length, wildlife_bird_t *birds, int max)
{
    return parse_array(json, length, "birds", read_bird, birds, sizeof(*birds), max);
}

int wildlife_parse_sightings(const char *json, size_t length, wildlife_sighting_t *sightings,
                             int max)
{
    return parse_array(json, length, "sightings", read_sighting, sightings, sizeof(*sightings),
                       max);
}

/* Writes base_url followed by path into out, when path is a path and the
   whole fits. */
bool wildlife_join_url(const char *base_url, const char *path, char *out, size_t size)
{
    if (size == 0) {
        return false;
    }
    out[0] = '\0';
    if (path[0] != '/') {
        return false;
    }
    int length = snprintf(out, size, "%s%s", base_url, path);
    if (length < 0 || (size_t)length >= size) {
        out[0] = '\0';
        return false;
    }
    return true;
}

/* The bird's label and time when both fit in columns, else its label cut
   to columns. */
void wildlife_heard_row(const wildlife_bird_t *bird, int columns, char *out, size_t size)
{
    size_t room = columns > 0 ? (size_t)columns : 0;
    size_t label_length = strlen(bird->label);
    size_t time_length = strlen(bird->time);
    if (time_length > 0 && label_length + 1 + time_length <= room) {
        snprintf(out, size, "%s %s", bird->label, bird->time);
    } else {
        snprintf(out, size, "%.*s", (int)room, bird->label);
    }
}
