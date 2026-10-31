/* The 5x7 text font every board draws its text rows with. Pure C, no
   hardware access, so the host tests can check it. */
#ifndef CYD_FONT_H
#define CYD_FONT_H

#include <stdint.h>

/* The glyphs past ASCII; cyd_display.h names them CYD_GLYPH_UP and so on. */
#define CYD_FONT_GLYPH_UP '\x01'
#define CYD_FONT_GLYPH_DOWN '\x02'
#define CYD_FONT_GLYPH_BACKSPACE '\x03'

/* Five bytes, one per column, LSB at the top. A character outside the
   table gets the '?' glyph. */
const uint8_t *cyd_font_glyph(char character);

/* Renders one text row into pixels, row-major, width x (8 * scale) RGB565,
   with the cell rules of cyd_draw_cells: cells are 6 * scale wide, a glyph
   starts one pixel down, the bottom pixel row is black, and pixels right of
   the last of the columns cells take that cell's colours. fg and bg hold a
   colour per cell. text is cut to columns characters. */
void cyd_font_render_cells(uint16_t *pixels, int width, int scale, int columns, const char *text,
                           const uint16_t *fg, const uint16_t *bg);

#endif
