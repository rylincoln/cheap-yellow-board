#include "release_notes.h"

#include <string.h>

#define CHIP_KEY "chip:"
#define DEFAULT_CHIP "esp32"
#define IMAGE_MAGIC 0xE9
#define CHIP_ID_OFFSET 12 /* esp_image_header_t.chip_id */

/* The length of the line break at text, or 0: a real \n or \r\n, or the
   escaped two-character forms. */
static size_t line_break(const char *text, const char *end)
{
    if (*text == '\n') {
        return 1;
    }
    if (*text == '\r' && text + 1 < end && text[1] == '\n') {
        return 2;
    }
    if (*text == '\\' && text + 1 < end && text[1] == 'n') {
        return 2;
    }
    if (*text == '\\' && text + 3 < end && text[1] == 'r' && text[2] == '\\' && text[3] == 'n') {
        return 4;
    }
    return 0;
}

bool release_notes_chip_ok(const char *notes, size_t length, const char *chip)
{
    const char *end = notes != NULL ? notes + length : NULL;
    const char *line = notes;
    while (line != NULL && line < end) {
        const char *line_end = line;
        size_t gap = 0;
        while (line_end < end && (gap = line_break(line_end, end)) == 0) {
            ++line_end;
        }
        size_t key_length = strlen(CHIP_KEY);
        if ((size_t)(line_end - line) >= key_length && memcmp(line, CHIP_KEY, key_length) == 0) {
            const char *name = line + key_length;
            while (name < line_end && *name == ' ') {
                ++name;
            }
            const char *name_end = line_end;
            while (name_end > name && name_end[-1] == ' ') {
                --name_end;
            }
            size_t name_length = (size_t)(name_end - name);
            return name_length == strlen(chip) && memcmp(name, chip, name_length) == 0;
        }
        line = line_end + gap;
    }
    return strcmp(chip, DEFAULT_CHIP) == 0;
}

bool release_image_chip_ok(const uint8_t *head, size_t length, uint16_t chip_id)
{
    if (length < CHIP_ID_OFFSET + 2 || head[0] != IMAGE_MAGIC) {
        return false;
    }
    return (uint16_t)(head[CHIP_ID_OFFSET] | (head[CHIP_ID_OFFSET + 1] << 8)) == chip_id;
}
