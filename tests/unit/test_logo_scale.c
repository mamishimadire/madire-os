/* Unit tests for the logo at every size (1.6a R1, R-4; docs/plans/1.6.md,
 * the R1 row): kernel/display/wallpaper_core.c's wp_logo_native,
 * wp_logo_rgb, wp_logo_step and wp_logo_paint against the unmodified
 * kernel/logo.c, included here with its hardware calls stubbed (the VGA
 * palette and cells, the serial port).
 *   1. logo_render()'s own 36 x 24 picture equals wp_logo_native's entry
 *      for entry, and its lit count is part 1's (293).
 *   2. The six colours logo.c gives the VGA palette (6-bit DAC values),
 *      converted as (v << 2) | (v >> 4), equal wp_logo_rgb's.
 *   3. At six sizes (16, 20, 24 and 64 px tall, the splash's at 1024x768
 *      and the faint wallpaper logo's at 800x600) every pixel is the
 *      background, one of the six colours exactly, or an edge pixel (a
 *      4-neighbour of another colour); from 64 px up all six colours
 *      appear.
 *   4. At the same sizes the pixels equal scripts/make-wallpaper.py's
 *      (build/gen/logo_ref.h: their FNV-1a 64, generated, never
 *      committed). */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "tests/unit/unit.h"
#include "kernel/display/surface_core.h"
#include "kernel/display/wallpaper_core.h"
#include "logo_ref.h"                       /* generated: build/gen/ (make-wallpaper.py --logo-ref) */

/* ---- logo.c's hardware calls, stubbed ---- */

static uint8_t tls_dac[16][3];
static int tls_dac_set[16];

void vga_set_palette(uint8_t slot, uint8_t r, uint8_t g, uint8_t b)
{
    if (slot < 16) {
        tls_dac[slot][0] = r;
        tls_dac[slot][1] = g;
        tls_dac[slot][2] = b;
        tls_dac_set[slot]++;
    }
}

void vga_put_cell(size_t row, size_t col, uint8_t ch, uint8_t fg, uint8_t bg)
{
    (void)row;
    (void)col;
    (void)ch;
    (void)fg;
    (void)bg;
}

void serial_putc(char c)
{
    (void)c;
}

void serial_write(const char *s)
{
    (void)s;
}

#include "kernel/logo.c"                    /* unmodified (protected since 0.9) */

/* ---- The cases ---- */

static void test_native(void)
{
    unsigned lit = logo_render();
    uint8_t want[WP_LOGO_ROWS][WP_LOGO_COLS];
    wp_logo_native(want);
    int same = 0;
    for (int y = 0; y < WP_LOGO_ROWS; y++)
        for (int x = 0; x < WP_LOGO_COLS; x++)
            same += pixels[y][x] == want[y][x];
    CHECK_EQ(same, WP_LOGO_ROWS * WP_LOGO_COLS);
    CHECK_EQ(lit, 293u);
}

static void test_colours(void)
{
    memset(tls_dac_set, 0, sizeof(tls_dac_set));
    (void)logo_render();
    for (int i = 0; i < STEPS; i++) {
        uint8_t slot = gradient_slot[i];
        CHECK_EQ(tls_dac_set[slot], 1);
        uint32_t rgb = 0;
        for (int ch = 0; ch < 3; ch++)
            rgb = rgb << 8 | (uint32_t)((tls_dac[slot][ch] << 2) | (tls_dac[slot][ch] >> 4));
        CHECK_EQ(wp_logo_rgb(i), rgb);
    }
}

static uint32_t tls_get(const struct surface *s, int32_t x, int32_t y)
{
    return surface_get(s, (uint32_t)x, (uint32_t)y);
}

static void test_sizes(void)
{
    for (size_t c = 0; c < sizeof(logo_ref) / sizeof(logo_ref[0]); c++) {
        uint32_t w = logo_ref[c].w, h = logo_ref[c].h;
        uint8_t *pix = calloc((size_t)w * h, 4);
        struct surface s;
        CHECK(surface_init(&s, pix, w, h, w * 4, 4));
        struct rect all = { 0, 0, (int32_t)w, (int32_t)h };
        surface_fill(&s, all, LOGO_REF_BG);
        wp_logo_draw(&s, all, logo_ref[c].lox, logo_ref[c].loy, logo_ref[c].ls);
        uint64_t fnv = 0xCBF29CE484222325ull;
        int odd = 0, seen[6] = { 0 };
        for (int32_t y = 0; y < (int32_t)h; y++)
            for (int32_t x = 0; x < (int32_t)w; x++) {
                uint32_t v = tls_get(&s, x, y);
                uint8_t b[3] = { (uint8_t)(v >> 16), (uint8_t)(v >> 8), (uint8_t)v };
                for (int k = 0; k < 3; k++)
                    fnv = (fnv ^ b[k]) * 0x100000001B3ull;
                int step = -1;
                for (int k = 0; k < 6; k++)
                    if (v == wp_logo_rgb(k))
                        step = k;
                if (step >= 0) {
                    seen[step]++;
                    continue;
                }
                if (v == LOGO_REF_BG)
                    continue;
                bool edge = (x > 0 && tls_get(&s, x - 1, y) != v) || (x + 1 < (int32_t)w && tls_get(&s, x + 1, y) != v) ||
                            (y > 0 && tls_get(&s, x, y - 1) != v) || (y + 1 < (int32_t)h && tls_get(&s, x, y + 1) != v);
                odd += !edge;
            }
        int colours = 0;
        for (int k = 0; k < 6; k++)
            colours += seen[k] > 0;
        printf("    %s: ls %lld, %ux%u, fnv %016llx (make-wallpaper.py %016llx), colours %d, odd pixels %d\n",
               logo_ref[c].name, (long long)logo_ref[c].ls, w, h, (unsigned long long)fnv,
               (unsigned long long)logo_ref[c].fnv, colours, odd);
        CHECK_EQ(odd, 0);
        if (h >= 64)
            CHECK_EQ(colours, 6);
        CHECK_EQ(fnv, logo_ref[c].fnv);
        free(pix);
    }
}

int main(void)
{
    printf("test_logo_scale\n");
    RUN(test_native);
    RUN(test_colours);
    RUN(test_sizes);
    return unit_report("test_logo_scale");
}
