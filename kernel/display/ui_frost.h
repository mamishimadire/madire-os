#ifndef MADIRE_DISPLAY_UI_FROST_H
#define MADIRE_DISPLAY_UI_FROST_H

/*
 * The frosted copy of the wallpaper (1.6a R4-2; docs/plans/1.6.md, R-11
 * and R-15; host unit tests in tests/unit/test_frost.c). Pure: no
 * hardware, no allocation (the memory comes from the caller: VM_FX in the
 * kernel, the host's in the tests). Integers only. tests/desktop_ref.py
 * (class Frost) gives the same pixels from the same rules.
 *
 * The copy is built from the wallpaper (the desktop's background cache),
 * once at the start and again at each theme change (1.6a S4b), and
 * kept at cell resolution, one cell per 4 dp (s pixels at
 * scale step s: 4 at 100 %, 5 at 125 %, 6 at 150 %, 8 at 200 %):
 *   1. cells: each cell the rounded mean of its s x s pixels, channel by
 *      channel, (sum + n / 2) / n; the screen's last cells (when s does
 *      not divide its size) of their real pixels only;
 *   2. blur: three passes of an 11-wide box (radius 5 cells), each the
 *      rows and then the columns, each cell the rounded mean
 *      (sum + 5) / 11 of the 11 around it, the line's ends repeated;
 *   3. saturation 140 % (CSS saturate()'s luma 0.213 / 0.715 / 0.072):
 *      each channel c becomes (1000 c 1400 - 400 L + 500000) / 10^6,
 *      rounded down, clamped to 0..255, with L = 213 R + 715 G + 72 B;
 *   4. back to pixels, bilinear: pixel x's centre in cells is
 *      u = (2x + 1 - s) / 2s; u <= 0 gives cell 0, else cell i = floor(u)
 *      and the weight f = floor(frac(u) 256); i at the last cell or past
 *      it gives the last cell (f 0). Each row is first mixed vertically,
 *      c_i (256 - fy) + c_i+1 fy, then each pixel horizontally,
 *      (v_j (256 - fx) + v_j+1 fx + 32768) >> 16.
 *
 * A window's surface is then mixed over the copy (struct ui_backdrop,
 * ui_fx.h) instead of over the wallpaper. ui_frost_backdrop's row
 * callback expands only the asked span of a row, into the copy's one line
 * buffer: the pointer it returns is good until the next call (each caller
 * reads one row at a time).
 *
 * Memory (ui_frost_bytes): the cells (4 bytes each), the columns' (cell,
 * weight) table (4 bytes a pixel column), one row of vertical mixes (6
 * bytes a cell) and the line buffer (4 bytes a pixel, or a cell of the
 * longer side while building). 1024x768 at 100 %: 206,336 bytes, 51
 * pages.
 */

#include <stdbool.h>
#include <stdint.h>
#include "kernel/display/surface_core.h"
#include "kernel/display/ui_fx.h"

#define UI_FROST_CELL_DP 4
#define UI_FROST_RADIUS 5               /* cells; the box is 11 wide */
#define UI_FROST_PASSES 3
#define UI_FROST_SAT 1400               /* 140 %, in thousandths */
#define UI_FROST_MAX_SIDE 16384         /* pixels: larger screens get no copy */

struct ui_frost {
    uint32_t *cells;                    /* cw x ch, 0x00RRGGBB */
    uint32_t *col;                      /* w entries: cell << 8 | weight */
    uint16_t *vrow;                     /* cw x 3: blue, green, red, x 256 */
    uint8_t *line;                      /* the line buffer */
    int32_t w, h;                       /* the screen's size (0: no copy) */
    int32_t cw, ch;                     /* cells */
    int32_t s;                          /* pixels a cell */
};

/* The bytes a copy of a w x h screen at cell size s pixels needs; 0 for
 * an empty or too large screen or a cell size outside 1..64. */
uint64_t ui_frost_bytes(uint32_t w, uint32_t h, uint32_t s);

/* Builds the copy of wall (4 or 3 bytes a pixel) at cell size s in mem
 * (bytes long). False, with f left empty (w = h = 0), if wall is null or
 * empty, s is out of range, or bytes is less than ui_frost_bytes: the
 * size guard (nothing is written to mem then). */
bool ui_frost_build(struct ui_frost *f, void *mem, uint64_t bytes, const struct surface *wall, uint32_t s);

/* bd reads f's pixels (4 bytes each, as a 4-byte surface stores them);
 * an empty f gives an empty backdrop (w = h = 0: nothing seen through). */
void ui_frost_backdrop(struct ui_backdrop *bd, const struct ui_frost *f);

#endif
