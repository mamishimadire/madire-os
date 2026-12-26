/* Unit tests for 1.6a R3-2's fast translucency pass in
 * kernel/display/ui_window.c (win_see_through, ui_window_see_through; the
 * owner's decision, 25 Dec 2026: the per-pixel pass made a full
 * composition with Files open 97 ms slower): against R3-2's first,
 * per-pixel loop (tests/unit/see_through_r3.h, copied verbatim but for its
 * name and the strength as a parameter), byte for byte over both whole
 * arenas (the pixels outside the window, each row's padding, the fourth
 * bytes and the canaries after the last row included), with a fixed seed:
 * screens and wallpapers of 3- and 4-byte pixels in every pairing, bases
 * off by 0 to 3 bytes, pitches with padding, a wallpaper smaller or larger
 * than the screen and of noise, of colour runs or of one colour, windows partly or wholly off the screen, clipped on
 * every side, smaller than two radii (the radius clamped), every scale
 * step, and every strength from -2 to 258 (ui_mix's ends). The modules are
 * included directly, as the toolkit's suites do. */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "tests/unit/unit.h"
#include "kernel/display/ui_theme.c"
#include "kernel/display/ui_rect.c"
#include "kernel/display/ui_draw.c"
#include "kernel/display/ui_font_aa.c"
#include "kernel/display/ui_fx.c"
#include "kernel/display/icons.c"
#include "kernel/display/ui_icon.c"
#include "kernel/display/cicons.c"
#include "kernel/display/ui_cicon.c"
#include "kernel/display/ui_widget.c"
#include "kernel/display/ui_window.c"
#include "kernel/display/ui_font.c"
#include "tests/unit/see_through_r3.h"

/* ui_font.c's bitmap fonts, stand-ins (never drawn here). */
static const uint8_t tsf_font_bits[1];
const struct font font_8x16 = { 8, 16, 1, tsf_font_bits }, font_8x16_bold = { 8, 16, 1, tsf_font_bits };
const struct font font_10x20 = { 10, 20, 2, tsf_font_bits }, font_10x20_bold = { 10, 20, 2, tsf_font_bits };
const struct font font_12x24 = { 12, 24, 2, tsf_font_bits }, font_12x24_bold = { 12, 24, 2, tsf_font_bits };
const struct font font_16x32 = { 16, 32, 2, tsf_font_bits }, font_16x32_bold = { 16, 32, 2, tsf_font_bits };

#define TSF_ARENA (96 * 72 * 4 + 72 * 8 + 16)
#define TSF_CASES 6000

static uint8_t tsf_new[TSF_ARENA], tsf_old[TSF_ARENA], tsf_wall[TSF_ARENA];
static uint32_t tsf_seed = 0x5EE7u;
static int tsf_n4, tsf_n3, tsf_ncorner, tsf_nclamped, tsf_nruns;

static uint32_t tsf_rnd(void)
{
    tsf_seed ^= tsf_seed << 13;
    tsf_seed ^= tsf_seed >> 17;
    tsf_seed ^= tsf_seed << 5;
    return tsf_seed;
}

static int32_t tsf_in(int32_t lo, int32_t hi)      /* lo..hi inclusive */
{
    return lo + (int32_t)(tsf_rnd() % (uint32_t)(hi - lo + 1));
}

static void tsf_noise(uint8_t *p, uint32_t n)
{
    for (uint32_t i = 0; i < n; i++)
        p[i] = (uint8_t)tsf_rnd();
}

static const int64_t tsf_alphas[] = { -2, 0, 1, 2, 64, 127, 128, 129, 166, 184, 205, 254, 255, 256, 258 };

/* One case: a screen (in tsf_new and, the same, in tsf_old) whose pixels
 * are mostly `surface.window` or `surface.side`, a wallpaper of noise, a
 * window, a clip and a strength; both passes run; the arenas compared. */
static void tsf_case(uint32_t sbpp, uint32_t wbpp, int64_t alpha, uint32_t s)
{
    struct surface sn = { 0 }, so = { 0 }, wl = { 0 };    /* zeroed: gcc 13 */
    uint32_t w = (uint32_t)tsf_in(1, 96), h = (uint32_t)tsf_in(1, 72);
    uint32_t pitch = w * sbpp + (uint32_t)tsf_in(0, 7), off = (uint32_t)tsf_in(0, 3);
    uint32_t ww = (uint32_t)tsf_in(1, 96), wh = (uint32_t)tsf_in(1, 72);
    if (tsf_rnd() & 1) {                    /* mostly the screen's size, as the desktop's cache */
        ww = w;
        wh = h;
    }
    uint32_t wpitch = ww * wbpp + (uint32_t)tsf_in(0, 7), woff = (uint32_t)tsf_in(0, 3);
    tsf_noise(tsf_new, sizeof(tsf_new));
    tsf_noise(tsf_wall, sizeof(tsf_wall));
    CHECK(surface_init(&sn, tsf_new + off, w, h, pitch, sbpp));
    CHECK(surface_init(&wl, tsf_wall + woff, ww, wh, wpitch, wbpp));
    uint32_t mode = tsf_rnd() % 3;          /* 0 noise; 1 runs of a colour (a smooth wallpaper); 2 flat */
    if (mode) {
        uint32_t rgb = tsf_rnd() & 0xFFFFFFu;
        for (uint32_t y = 0; y < wh; y++)
            for (uint32_t x = 0; x < ww; x++) {
                if (mode == 1 && tsf_rnd() % 5 == 0)
                    rgb = tsf_rnd() & 0xFFFFFFu;
                uint8_t *p = wl.pixels + y * wpitch + x * wbpp;
                p[0] = (uint8_t)rgb;        /* a 4-byte pixel's fourth byte stays noise */
                p[1] = (uint8_t)(rgb >> 8);
                p[2] = (uint8_t)(rgb >> 16);
            }
        tsf_nruns++;
    }
    uint32_t win = ui_col(UI_C_SURFACE_WINDOW), side = ui_col(UI_C_SURFACE_SIDE);
    for (uint32_t y = 0; y < h; y++)
        for (uint32_t x = 0; x < w; x++) {
            uint32_t k = tsf_rnd() % 20;
            uint8_t *p = sn.pixels + y * pitch + x * sbpp;
            uint32_t rgb = k < 9 ? win : k < 15 ? side : (tsf_rnd() & 0xFFFFFFu);
            p[0] = (uint8_t)rgb;            /* the fourth byte stays noise */
            p[1] = (uint8_t)(rgb >> 8);
            p[2] = (uint8_t)(rgb >> 16);
        }
    memcpy(tsf_old, tsf_new, sizeof(tsf_new));
    CHECK(surface_init(&so, tsf_old + off, w, h, pitch, sbpp));
    struct rect r = { tsf_in(-30, (int32_t)w + 5), tsf_in(-30, (int32_t)h + 5),
                      tsf_in(0, (int32_t)w + 40), tsf_in(0, (int32_t)h + 40) };
    bool big = tsf_rnd() & 1;
    if (big) {                              /* half: room for two whole corners at 200 %, */
        r.w = tsf_in(57, 136);              /* the top-left one on the screen */
        r.h = tsf_in(57, 112);
        r.x = tsf_in(0, 8);
        r.y = tsf_in(0, 8);
    }
    struct rect clip = { tsf_in(-10, (int32_t)w), tsf_in(-10, (int32_t)h), tsf_in(0, (int32_t)w + 20),
                         tsf_in(0, (int32_t)h + 20) };
    if (tsf_rnd() % 3 == 0 || (big && (tsf_rnd() & 1)))
        clip = (struct rect){ 0, 0, (int32_t)w, (int32_t)h };
    clip = ui_rect_intersect(clip, (struct rect){ 0, 0, (int32_t)w, (int32_t)h });    /* inside the screen */
    struct ui_canvas cn = { &sn, clip }, co = { &so, clip };
    see_r3(&co, r, s, &wl, alpha);
    struct ui_backdrop bd;              /* 1.6a R4-2 (CHANGED): the wallpaper as the plain backdrop */
    ui_backdrop_plain(&bd, &wl);
    win_see_through(&cn, r, s, &bd, alpha);
    CHECK(memcmp(tsf_new, tsf_old, sizeof(tsf_new)) == 0);
    /* the counters (the review): a case counts only if what it covers was
     * drawn, a clamped radius above 0, or a whole corner row in the clip */
    int32_t R = ui_px(UI_RADIUS_WINDOW, s);
    struct rect seen = ui_rect_intersect(clip, r);
    if (!ui_rect_empty(seen)) {
        if ((R > r.w / 2 || R > r.h / 2) && r.w > 1 && r.h > 1)
            tsf_nclamped++;
        else if (R <= r.w / 2 && R <= r.h / 2 &&
                 !ui_rect_empty(ui_rect_intersect(seen, (struct rect){ r.x, r.y, r.w, R })) &&
                 seen.x <= r.x && seen.x + seen.w >= r.x + R)
            tsf_ncorner++;
    }
    if (sbpp == 4 && wbpp == 4)
        tsf_n4++;
    else
        tsf_n3++;
}

/* Random cases: every pairing of pixel sizes, a strength from the list or
 * any of 0..256, every scale step. */
static void test_see_random(void)
{
    static const uint32_t steps[] = { 4, 5, 6, 7, 8 };
    int before = unit_failures;
    for (int i = 0; i < TSF_CASES && unit_failures - before < 5; i++) {
        uint32_t sb = (tsf_rnd() & 1) ? 4u : 3u, wb = (tsf_rnd() & 1) ? 4u : 3u;
        if (i % 4 == 0)
            sb = wb = 4;                    /* the word path, most often */
        int64_t a = (tsf_rnd() & 1) ? tsf_alphas[tsf_rnd() % (sizeof(tsf_alphas) / sizeof(tsf_alphas[0]))]
                                    : (int64_t)(tsf_rnd() % 257);
        tsf_case(sb, wb, a, steps[tsf_rnd() % 5]);
    }
    CHECK(tsf_n4 > 1000);
    CHECK(tsf_n3 > 1000);
    CHECK(tsf_ncorner > 1000);
    CHECK(tsf_nclamped > 100);
    CHECK(tsf_nruns > 3000);
}

/* Every strength from -2 to 258 on a whole window with its four corners on
 * the screen, at each pairing of pixel sizes and at 100 % and 200 %. */
static void test_see_every_strength(void)
{
    int before = unit_failures;
    for (int64_t a = -2; a <= 258 && unit_failures - before < 5; a++)
        for (uint32_t pair = 0; pair < 4; pair++)
            for (uint32_t s = 4; s <= 8; s += 4) {
                struct surface sn = { 0 }, so = { 0 }, wl = { 0 };
                uint32_t sb = pair & 1 ? 3u : 4u, wb = pair & 2 ? 3u : 4u;
                tsf_noise(tsf_new, sizeof(tsf_new));
                tsf_noise(tsf_wall, sizeof(tsf_wall));
                CHECK(surface_init(&sn, tsf_new + 1, 90, 70, 90 * sb + 3, sb));
                CHECK(surface_init(&wl, tsf_wall + 2, 90, 70, 90 * wb + 5, wb));
                for (uint32_t y = 0; y < 70; y++)
                    for (uint32_t x = 0; x < 90; x++)
                        if ((x + 3 * y) % 7 != 0)
                            surface_put(&sn, x, y, (x ^ y) & 4 ? ui_col(UI_C_SURFACE_SIDE) : ui_col(UI_C_SURFACE_WINDOW));
                memcpy(tsf_old, tsf_new, sizeof(tsf_new));
                CHECK(surface_init(&so, tsf_old + 1, 90, 70, 90 * sb + 3, sb));
                struct ui_canvas cn = { &sn, { 0, 0, 90, 70 } }, co = { &so, { 0, 0, 90, 70 } };
                struct rect r = { 3, 2, 80, 64 };
                see_r3(&co, r, s, &wl, a);
                struct ui_backdrop bd;  /* 1.6a R4-2 (CHANGED): the plain backdrop */
                ui_backdrop_plain(&bd, &wl);
                win_see_through(&cn, r, s, &bd, a);
                CHECK(memcmp(tsf_new, tsf_old, sizeof(tsf_new)) == 0);
            }
}

/* The public pass is the fast one at UI_WINDOW_SEE_A; no wallpaper or an
 * empty clip changes nothing. */
static void test_see_public(void)
{
    struct surface sn = { 0 }, so = { 0 }, wl = { 0 };
    tsf_noise(tsf_wall, sizeof(tsf_wall));
    for (uint32_t i = 0; i < 64 * 48 * 4; i += 4) {
        uint32_t rgb = (i / 4) % 3 ? ui_col(UI_C_SURFACE_WINDOW) : ui_col(UI_C_SURFACE_SIDE);
        tsf_new[i] = (uint8_t)rgb;
        tsf_new[i + 1] = (uint8_t)(rgb >> 8);
        tsf_new[i + 2] = (uint8_t)(rgb >> 16);
        tsf_new[i + 3] = 0x5A;
    }
    memcpy(tsf_old, tsf_new, sizeof(tsf_new));
    CHECK(surface_init(&sn, tsf_new, 64, 48, 256, 4));
    CHECK(surface_init(&so, tsf_old, 64, 48, 256, 4));
    CHECK(surface_init(&wl, tsf_wall, 64, 48, 256, 4));
    struct ui_canvas cn = { &sn, { 0, 0, 64, 48 } }, co = { &so, { 0, 0, 64, 48 } };
    ui_window_see_through(&cn, (struct rect){ 2, 2, 60, 44 }, 4, &wl);
    see_r3(&co, (struct rect){ 2, 2, 60, 44 }, 4, &wl, UI_WINDOW_SEE_A);
    CHECK(memcmp(tsf_new, tsf_old, sizeof(tsf_new)) == 0);
    /* pixel 1310 (30, 20) was surface.window; (0, 0) surface.side, but
     * outside the window */
    CHECK_EQ(surface_get(&sn, 30, 20), ui_mix(surface_get(&wl, 30, 20), ui_col(UI_C_SURFACE_WINDOW), UI_WINDOW_SEE_A));
    CHECK_EQ(surface_get(&sn, 0, 0), ui_col(UI_C_SURFACE_SIDE));
    memcpy(tsf_old, tsf_new, sizeof(tsf_new));
    ui_window_see_through(&cn, (struct rect){ 2, 2, 60, 44 }, 4, 0);              /* no wallpaper */
    struct ui_canvas ce = { &sn, { 0, 0, 0, 0 } };
    ui_window_see_through(&ce, (struct rect){ 2, 2, 60, 44 }, 4, &wl);            /* an empty clip */
    CHECK(memcmp(tsf_new, tsf_old, sizeof(tsf_new)) == 0);
}

int main(void)
{
    printf("test_ui_see_fast\n");
    RUN(test_see_public);
    RUN(test_see_every_strength);
    RUN(test_see_random);
    printf("  cases: %d with 4-byte pixels on both sides, %d with a 3-byte side, %d whole corners, "
           "%d with the radius clamped, %d on a wallpaper of runs or one colour\n", tsf_n4, tsf_n3, tsf_ncorner,
           tsf_nclamped, tsf_nruns);
    return unit_report("test_ui_see_fast");
}
