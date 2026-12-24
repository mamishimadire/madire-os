#ifndef MADIRE_DISPLAY_FONT_H
#define MADIRE_DISPLAY_FONT_H

/*
 * Bitmap fonts (1.2 stage 6): the 256 glyphs of code page 437, in code
 * page order, converted at build time from the pinned BDF files in
 * third_party/terminus/ by scripts/make-font.py (into build/font/; never
 * edited, never committed). One size per scale step (decision 19; the
 * Design Guide, section 3). Only the regular weight is linked into the
 * kernel so far; the bold files are generated and checked, and linked by
 * the first stage that draws with them (1.3 stage 2: the toolkit's host
 * tools and kernel-flag objects use them; the kernel does not yet).
 */

#include <stdint.h>

/* 1.6a R2: a font with row_bytes 0 is no bitmap font but the first member
 * of a struct uifont_font (ui_font_aa.h, made by uifont_as_font): the
 * interface font's face, proportional and anti-aliased; its width is only
 * a representative one, and its text is measured with ui_draw.h's
 * helpers. Every bitmap font has row_bytes 1 or more. */
struct font {
    uint8_t width;              /* pixels */
    uint8_t height;             /* pixels (rows) */
    uint8_t row_bytes;          /* bytes per row: (width + 7) / 8 */
    const uint8_t *bits;        /* 256 x height rows; the leftmost pixel in the top bit */
};

extern const struct font font_8x16;     /* 100 % */
extern const struct font font_10x20;    /* 125 % */
extern const struct font font_12x24;    /* 150 % */
extern const struct font font_16x32;    /* 200 % */
extern const struct font font_8x16_bold;
extern const struct font font_10x20_bold;
extern const struct font font_12x24_bold;
extern const struct font font_16x32_bold;

#endif
