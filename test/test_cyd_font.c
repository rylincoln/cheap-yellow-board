#include <stdint.h>

#include "check.h"
#include "cyd_font.h"

#define WIDTH 480
#define SCALE 3
#define COLUMNS 26
#define ROWS (8 * SCALE)
#define WHITE 0xFFFF
#define BUTTON 0x2945

static uint16_t pixels[WIDTH * ROWS];

static void test_glyph_A(void)
{
    const uint8_t expected[5] = {0x7E, 0x11, 0x11, 0x11, 0x7E};
    CHECK(memcmp(cyd_font_glyph('A'), expected, sizeof(expected)) == 0);
    CHECK(memcmp(cyd_font_glyph('\x7F'), cyd_font_glyph('?'), 5) == 0);
    CHECK(memcmp(cyd_font_glyph('\x05'), cyd_font_glyph('?'), 5) == 0);
}

static void test_render_cell(void)
{
    uint16_t fg[COLUMNS];
    uint16_t bg[COLUMNS];
    for (int i = 0; i < COLUMNS; ++i) {
        fg[i] = WHITE;
        bg[i] = BUTTON;
    }
    cyd_font_render_cells(pixels, WIDTH, SCALE, COLUMNS, "A", fg, bg);
    CHECK(pixels[0 * WIDTH + 0] == BUTTON);   /* y 0: the gap above the glyph */
    CHECK(pixels[1 * WIDTH + 0] == BUTTON);   /* glyph row 0: bit 0 of 0x7E is clear */
    CHECK(pixels[4 * WIDTH + 0] == WHITE);    /* glyph row 1 starts at y = 1 + 1 * 3 */
    CHECK(pixels[23 * WIDTH + 0] == 0x0000);  /* the bottom row is always black */
    CHECK(pixels[10 * WIDTH + 479] == BUTTON); /* past the last cell: cell 25's colours */
    CHECK(pixels[4 * WIDTH + 18] == BUTTON);  /* cell 1 is past the text */
}

static void test_render_cell_colours(void)
{
    uint16_t fg[COLUMNS];
    uint16_t bg[COLUMNS];
    for (int i = 0; i < COLUMNS; ++i) {
        fg[i] = WHITE;
        bg[i] = BUTTON;
    }
    bg[25] = 0xF800;
    cyd_font_render_cells(pixels, WIDTH, SCALE, COLUMNS, "", fg, bg);
    CHECK(pixels[10 * WIDTH + 479] == 0xF800);
    CHECK(pixels[10 * WIDTH + 0] == BUTTON);
}

int main(void)
{
    test_glyph_A();
    test_render_cell();
    test_render_cell_colours();
    CHECK_DONE();
}
