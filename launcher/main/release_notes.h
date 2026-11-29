/* What the launcher checks before offering or installing a release: the
   chip its notes name, and the chip its image starts with. Plain C, tested on
   the host. */
#pragma once

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

/* True when a release's notes are for chip. notes is the body's JSON string
   content as GitHub sends it (escapes left in, so a line may end with a real
   newline or the two characters \n) and need not be terminated; NULL is no
   notes. A "chip: <name>" line names the chip; without one the release is for
   "esp32", as every release was before chips were named. */
bool release_notes_chip_ok(const char *notes, size_t length, const char *chip);

/* True when an image's first length bytes begin an app image for chip_id
   (esp_image_header_t: magic 0xE9 at 0, chip ID at 12, little-endian). */
bool release_image_chip_ok(const uint8_t *head, size_t length, uint16_t chip_id);
