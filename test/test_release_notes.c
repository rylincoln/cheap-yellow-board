/* Host tests for the launcher's release checks: the chip line in a release's
   notes, and the chip in an image's first bytes. */
#include <stdint.h>
#include <string.h>

#include "check.h"
#include "release_notes.h"

static bool notes_ok(const char *notes, const char *chip)
{
    return release_notes_chip_ok(notes, strlen(notes), chip);
}

static void test_escaped_newlines(void)
{
    const char *notes =
        "Boot image for apps/x.\\n\\ncommit: abc\\ncommit-time: 1\\nchip: esp32s3";
    CHECK(notes_ok(notes, "esp32s3"));
    CHECK(!notes_ok(notes, "esp32"));
}

static void test_real_newlines(void)
{
    const char *notes = "Boot image for apps/x.\n\ncommit: abc\ncommit-time: 1\nchip: esp32s3";
    CHECK(notes_ok(notes, "esp32s3"));
    CHECK(!notes_ok(notes, "esp32"));
}

static void test_no_chip_line_is_esp32(void)
{
    const char *notes = "Boot image for apps/x.\\n\\ncommit: abc\\ncommit-time: 1";
    CHECK(notes_ok(notes, "esp32"));
    CHECK(!notes_ok(notes, "esp32s3"));
    CHECK(notes_ok("", "esp32"));
    CHECK(release_notes_chip_ok(NULL, 0, "esp32"));
    CHECK(!release_notes_chip_ok(NULL, 0, "esp32s3"));
}

static void test_chip_must_match_exactly(void)
{
    CHECK(!notes_ok("commit-time: 1\\nchip: esp32s3x", "esp32s3"));
    CHECK(!notes_ok("commit-time: 1\\nchip: esp32", "esp32s3"));
    CHECK(!notes_ok("commit-time: 1\\nchip: esp32s3", "esp32"));
}

static void test_line_endings_and_middle_lines(void)
{
    /* A body edited on GitHub's web page ends its lines with \r\n. */
    CHECK(notes_ok("commit-time: 1\\r\\nchip: esp32s3\\r\\n", "esp32s3"));
    CHECK(notes_ok("commit-time: 1\r\nchip: esp32s3\r\n", "esp32s3"));
    CHECK(notes_ok("chip: esp32s3\\ncommit-time: 1", "esp32s3"));
    /* Only the length given counts. */
    CHECK(release_notes_chip_ok("chip: esp32s3 and more", 13, "esp32s3"));
    /* "chip:" in the middle of a line isn't the chip line. */
    CHECK(notes_ok("Built with chip: esp32s3 in mind", "esp32"));
}

static void test_image_chip(void)
{
    uint8_t head[24] = {0xE9};
    head[12] = 9; /* ESP32-S3 */
    CHECK(release_image_chip_ok(head, sizeof(head), 9));
    CHECK(!release_image_chip_ok(head, sizeof(head), 0));
    head[12] = 0;
    CHECK(release_image_chip_ok(head, sizeof(head), 0));
    head[13] = 1; /* 0x0100: not ESP32 */
    CHECK(!release_image_chip_ok(head, sizeof(head), 0));
    head[13] = 0;
    head[0] = 0x3C; /* an HTML error page, say */
    CHECK(!release_image_chip_ok(head, sizeof(head), 0));
    head[0] = 0xE9;
    CHECK(!release_image_chip_ok(head, 13, 0)); /* too short to hold the chip */
}

int main(void)
{
    test_escaped_newlines();
    test_real_newlines();
    test_no_chip_line_is_esp32();
    test_chip_must_match_exactly();
    test_line_endings_and_middle_lines();
    test_image_chip();
    CHECK_DONE();
}
