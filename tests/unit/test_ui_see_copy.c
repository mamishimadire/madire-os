/* Unit tests for 1.6a R4's blend while copying (docs/plans/1.6.md, R-13):
 * kernel/display/ui_fx.c's ui_fx_round_compose_see through
 * kernel/display/ui_window.c's win_compose_see and ui_window_draw_fx_see,
 * against R3-2's two passes (tests/unit/see_compose_r32.h: the compose as
 * R3-2 left it, then see_r3, R3-2's see-through oracle), byte for byte over
 * the whole screen arena (the pixels outside the window, each row's
 * padding, the fourth bytes and the bytes after the last row included),
 * with a fixed seed: screens, sources and wallpapers of 3- and 4-byte
 * pixels in all eight pairings, bases off by 0 to 3 bytes, pitches with
 * padding, sources of runs of surface.window, surface.side and other
 * colours, sources narrower or shorter than the window (the strips the
 * compose leaves), wallpapers smaller than the screen, windows partly or
 * wholly off the screen, clipped on every side, smaller than two radii
 * (the radius clamped), every scale step, active and inactive borders, and
 * every strength from -2 to 258. The modules are included directly, as the
 * toolkit's suites do. */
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
#include "tests/unit/see_compose_r32.h"

/* ui_font.c's bitmap fonts, stand-ins (never drawn here). */
static const uint8_t tsc_font_bits[1];
const struct font font_8x16 = { 8, 16, 1, tsc_font_bits }, font_8x16_bold = { 8, 16, 1, tsc_font_bits };
const struct font font_10x20 = { 10, 20, 2, tsc_font_bits }, font_10x20_bold = { 10, 20, 2, tsc_font_bits };
const struct font font_12x24 = { 12, 24, 2, tsc_font_bits }, font_12x24_bold = { 12, 24, 2, tsc_font_bits };
const struct font font_16x32 = { 16, 32, 2, tsc_font_bits }, font_16x32_bold = { 16, 32, 2, tsc_font_bits };

#define TSC_W 320
#define TSC_H 240
#define TSC_ARENA (TSC_W * TSC_H * 4 + TSC_H * 8 + 16)
#define TSC_CASES 5000

static uint8_t tsc_new[TSC_ARENA], tsc_old[TSC_ARENA], tsc_src[TSC_ARENA], tsc_wall[TSC_ARENA];
static uint32_t tsc_seed = 0xC0B1u;
static int tsc_n444, tsc_nmixed, tsc_ncorner, tsc_nclamped, tsc_nstrip, tsc_nedgemid, tsc_nedgecorner, tsc_nnegx;

static uint32_t tsc_rnd(void)
{
    tsc_seed ^= tsc_seed << 13;
    tsc_seed ^= tsc_seed >> 17;
    tsc_seed ^= tsc_seed << 5;
    return tsc_seed;
}

static int32_t tsc_in(int32_t lo, int32_t hi)      /* lo..hi inclusive */
{
    return lo + (int32_t)(tsc_rnd() % (uint32_t)(hi - lo + 1));
}

static void tsc_noise(uint8_t *p, uint32_t n)
{
    for (uint32_t i = 0; i < n; i++)
        p[i] = (uint8_t)tsc_rnd();
}

static void tsc_px(const struct surface *s, uint32_t x, uint32_t y, uint32_t rgb)
{
    uint8_t *p = s->pixels + y * s->pitch + x * s->bytes_per_pixel;
    p[0] = (uint8_t)rgb;                    /* a 4-byte pixel's fourth byte stays noise */
    p[1] = (uint8_t)(rgb >> 8);
    p[2] = (uint8_t)(rgb >> 16);
}

/* A window's surface: runs of surface.window, surface.side and other
 * colours (text, icons, lines), as a painted window has them. */
static void tsc_fill_src(const struct surface *s)
{
    uint32_t win = ui_col(UI_C_SURFACE_WINDOW), side = ui_col(UI_C_SURFACE_SIDE), rgb = win;
    for (uint32_t y = 0; y < s->height; y++)
        for (uint32_t x = 0; x < s->width; x++) {
            if (tsc_rnd() % 6 == 0) {
                uint32_t k = tsc_rnd() % 10;
                rgb = k < 5 ? win : k < 8 ? side : (tsc_rnd() & 0xFFFFFFu);
            }
            tsc_px(s, x, y, rgb);
        }
}

/* A wallpaper of noise, of runs of a colour or of one colour. */
static void tsc_fill_wall(const struct surface *s)
{
    uint32_t mode = tsc_rnd() % 3, rgb = tsc_rnd() & 0xFFFFFFu;
    if (mode == 0)
        return;                             /* noise, as tsc_noise left it */
    for (uint32_t y = 0; y < s->height; y++)
        for (uint32_t x = 0; x < s->width; x++) {
            if (mode == 1 && tsc_rnd() % 5 == 0)
                rgb = tsc_rnd() & 0xFFFFFFu;
            tsc_px(s, x, y, rgb);
        }
}

/* Both ways on the same inputs: the new one-pass compose (win_compose_see)
 * on tsc_new, R3-2's compose then see-through on tsc_old; the arenas
 * compared. */
static void tsc_run(const struct ui_canvas *cn, const struct ui_canvas *co, struct rect r, uint32_t s,
                    const struct surface *src, uint32_t border, const struct surface *wall, int64_t alpha)
{
    r32_compose(co, r, ui_window_fx_radius(s), ui_window_edge(s), border, src);
    see_r3(co, r, s, wall, alpha);
    struct ui_backdrop bd;              /* 1.6a R4-2 (CHANGED): the wallpaper as the plain backdrop */
    ui_backdrop_plain(&bd, wall);
    win_compose_see(cn, r, s, src, border, &bd, alpha);
    CHECK(memcmp(tsc_new, tsc_old, sizeof(tsc_new)) == 0);
}

static const int64_t tsc_alphas[] = { -2, 0, 1, 2, 64, 127, 128, 129, 143, 160, 166, 184, 205, 220, 254, 255, 256,
                                      258 };

/* One random case: the screen (sbpp bytes a pixel), the source (srcbpp)
 * and the wallpaper (wbpp), a window, a clip, a strength. */
static void tsc_case(uint32_t sbpp, uint32_t srcbpp, uint32_t wbpp, int64_t alpha, uint32_t s)
{
    struct surface sn = { 0 }, so = { 0 }, src = { 0 }, wl = { 0 };     /* zeroed: gcc 13 */
    uint32_t w = (uint32_t)tsc_in(1, 120), h = (uint32_t)tsc_in(1, 90);
    uint32_t pitch = w * sbpp + (uint32_t)tsc_in(0, 7), off = (uint32_t)tsc_in(0, 3);
    tsc_noise(tsc_new, sizeof(tsc_new));
    tsc_noise(tsc_src, sizeof(tsc_src));
    tsc_noise(tsc_wall, sizeof(tsc_wall));
    CHECK(surface_init(&sn, tsc_new + off, w, h, pitch, sbpp));
    struct rect r = { tsc_in(-30, (int32_t)w + 5), tsc_in(-30, (int32_t)h + 5), tsc_in(0, (int32_t)w + 40),
                      tsc_in(0, (int32_t)h + 40) };
    bool big = tsc_rnd() & 1;
    if (big) {                              /* half: room for two whole corners at 200 %, */
        r.w = tsc_in(57, 116);              /* the top-left one on the screen */
        r.h = tsc_in(57, 86);
        r.x = tsc_in(0, 3);
        r.y = tsc_in(0, 3);
    }
    /* the source: mostly the window's size, sometimes narrower or shorter
     * (the strips) or larger */
    uint32_t sw = r.w > 0 ? (uint32_t)r.w : 1, sh = r.h > 0 ? (uint32_t)r.h : 1;
    uint32_t pick = tsc_rnd() % 6;
    if (pick == 1)
        sw = (uint32_t)tsc_in(1, (int32_t)sw);
    else if (pick == 2)
        sh = (uint32_t)tsc_in(1, (int32_t)sh);
    else if (pick == 3) {
        sw = (uint32_t)tsc_in(1, (int32_t)sw);
        sh = (uint32_t)tsc_in(1, (int32_t)sh);
    } else if (pick == 4) {
        sw += (uint32_t)tsc_in(0, 8);
        sh += (uint32_t)tsc_in(0, 8);
    }
    if (sw > 130)
        sw = 130;
    if (sh > 100)
        sh = 100;
    uint32_t spitch = sw * srcbpp + (uint32_t)tsc_in(0, 7), soff = (uint32_t)tsc_in(0, 3);
    CHECK(surface_init(&src, tsc_src + soff, sw, sh, spitch, srcbpp));
    tsc_fill_src(&src);
    /* the wallpaper: mostly the screen's size (the desktop's cache) */
    uint32_t ww = w, wh = h;
    uint32_t wpick = tsc_rnd() % 6;
    if (wpick == 0) {
        ww = (uint32_t)tsc_in(1, 120);
        wh = (uint32_t)tsc_in(1, 90);
    } else if (wpick == 1 && r.w > 2) {
        /* its right edge inside the window (a middle span or a corner) */
        int32_t e = tsc_in(r.x + 1, r.x + r.w - 1);
        ww = (uint32_t)(e < 1 ? 1 : e > 120 ? 120 : e);
    }
    uint32_t wpitch = ww * wbpp + (uint32_t)tsc_in(0, 7), woff = (uint32_t)tsc_in(0, 3);
    CHECK(surface_init(&wl, tsc_wall + woff, ww, wh, wpitch, wbpp));
    tsc_fill_wall(&wl);
    /* the screen under the window: mostly the two seen colours, so a
     * corner pixel's mix and the strips' pixels match them often */
    uint32_t win = ui_col(UI_C_SURFACE_WINDOW), side = ui_col(UI_C_SURFACE_SIDE);
    for (uint32_t y = 0; y < h; y++)
        for (uint32_t x = 0; x < w; x++) {
            uint32_t k = tsc_rnd() % 20;
            if (k < 15)
                tsc_px(&sn, x, y, k < 9 ? win : side);
        }
    memcpy(tsc_old, tsc_new, sizeof(tsc_new));
    CHECK(surface_init(&so, tsc_old + off, w, h, pitch, sbpp));
    struct rect clip = { tsc_in(-10, (int32_t)w), tsc_in(-10, (int32_t)h), tsc_in(0, (int32_t)w + 20),
                         tsc_in(0, (int32_t)h + 20) };
    if (tsc_rnd() % 3 == 0 || (big && (tsc_rnd() & 1)))
        clip = (struct rect){ 0, 0, (int32_t)w, (int32_t)h };
    clip = ui_rect_intersect(clip, (struct rect){ 0, 0, (int32_t)w, (int32_t)h });    /* inside the screen */
    struct ui_canvas cn = { &sn, clip }, co = { &so, clip };
    uint32_t border = (tsc_rnd() & 1) ? ui_col(UI_C_BORDER_WINDOW) : ui_col(UI_C_BORDER_INACTIVE);
    tsc_run(&cn, &co, r, s, &src, border, &wl, alpha);
    /* the counters (the review): a case counts only if what it covers was
     * drawn and seen through, inside the source and the wallpaper */
    int32_t R = ui_px(UI_RADIUS_WINDOW, s);
    struct rect wall = { 0, 0, (int32_t)ww, (int32_t)wh };
    struct rect seen = ui_rect_intersect(clip, r);
    struct rect drawn = ui_rect_intersect(seen, (struct rect){ r.x, r.y, (int32_t)sw, (int32_t)sh });
    struct rect blend = ui_rect_intersect(drawn, wall);     /* composed and seen through */
    if (!ui_rect_empty(blend)) {
        int32_t Rc = R < r.w / 2 ? R : r.w / 2;
        Rc = Rc < r.h / 2 ? Rc : r.h / 2;
        if ((R > r.w / 2 || R > r.h / 2) && r.w > 1 && r.h > 1)
            tsc_nclamped++;
        else if (blend.y <= r.y && blend.x <= r.x && blend.x + blend.w >= r.x + R && blend.y + blend.h >= r.y + R)
            tsc_ncorner++;                  /* the whole top-left corner square composed and seen through */
        /* the wallpaper's right edge inside a drawn row's middle span, or
         * inside its left corner square (the split of the backdrop's
         * columns) */
        if ((int32_t)ww > drawn.x && (int32_t)ww < drawn.x + drawn.w && drawn.y < (int32_t)wh) {
            if ((int32_t)ww > r.x + Rc && (int32_t)ww < r.x + r.w - Rc)
                tsc_nedgemid++;
            else if ((int32_t)ww > r.x && (int32_t)ww < r.x + Rc && drawn.y < r.y + Rc)
                tsc_nedgecorner++;
        }
        if (r.x < 0)
            tsc_nnegx++;                    /* the backdrop's columns from 0 */
    }
    /* a strip of r outside the source, in the clip and the wallpaper */
    struct rect sr = ui_rect_intersect(ui_rect_intersect(seen, wall),
                                       (struct rect){ r.x + (int32_t)sw, r.y, r.w - (int32_t)sw, r.h });
    struct rect sb = ui_rect_intersect(ui_rect_intersect(seen, wall),
                                       (struct rect){ r.x, r.y + (int32_t)sh, r.w, r.h - (int32_t)sh });
    if (!ui_rect_empty(sr) || !ui_rect_empty(sb))
        tsc_nstrip++;
    if (sbpp == 4 && srcbpp == 4 && wbpp == 4)
        tsc_n444++;
    else
        tsc_nmixed++;
}

/* Random cases: every pairing of pixel sizes, a strength from the list or
 * any of 0..256, every scale step. */
static void test_copy_random(void)
{
    static const uint32_t steps[] = { 4, 5, 6, 7, 8 };
    int before = unit_failures;
    for (int i = 0; i < TSC_CASES && unit_failures - before < 5; i++) {
        uint32_t m = tsc_rnd() % 8;
        if (i % 3 == 0)
            m = 0;                          /* the word path (4, 4, 4), most often */
        int64_t a = (tsc_rnd() & 1) ? tsc_alphas[tsc_rnd() % (sizeof(tsc_alphas) / sizeof(tsc_alphas[0]))]
                                    : (int64_t)(tsc_rnd() % 257);
        tsc_case(m & 1 ? 3u : 4u, m & 2 ? 3u : 4u, m & 4 ? 3u : 4u, a, steps[tsc_rnd() % 5]);
    }
    CHECK(tsc_n444 > 1000);
    CHECK(tsc_nmixed > 1000);
    CHECK(tsc_ncorner > 600);
    CHECK(tsc_nclamped > 100);
    CHECK(tsc_nstrip > 500);
    CHECK(tsc_nedgemid > 100);
    CHECK(tsc_nedgecorner > 20);
    CHECK(tsc_nnegx > 200);
}

/* A whole window (its four corners on the screen) of a fixed source, every
 * strength from -2 to 258, at each of the eight pairings of pixel sizes
 * and at 100 % and 200 %, active and inactive. */
static void test_copy_every_strength(void)
{
    int before = unit_failures;
    for (int64_t a = -2; a <= 258 && unit_failures - before < 5; a++)
        for (uint32_t m = 0; m < 8; m++)
            for (uint32_t s = 4; s <= 8; s += 4) {
                struct surface sn = { 0 }, so = { 0 }, src = { 0 }, wl = { 0 };
                uint32_t sb = m & 1 ? 3u : 4u, cb = m & 2 ? 3u : 4u, wb = m & 4 ? 3u : 4u;
                tsc_noise(tsc_new, 90 * 70 * 4 + 512);
                tsc_noise(tsc_wall, 90 * 70 * 4 + 512);
                tsc_noise(tsc_src, 80 * 64 * 4 + 512);
                CHECK(surface_init(&sn, tsc_new + 1, 90, 70, 90 * sb + 3, sb));
                CHECK(surface_init(&wl, tsc_wall + 2, 90, 70, 90 * wb + 5, wb));
                CHECK(surface_init(&src, tsc_src + 3, 80, 64, 80 * cb + 1, cb));
                for (uint32_t y = 0; y < 64; y++)
                    for (uint32_t x = 0; x < 80; x++)
                        tsc_px(&src, x, y, (x + 3 * y) % 7 == 0 ? 0xE6EDF3u
                                           : (x ^ y) & 4 ? ui_col(UI_C_SURFACE_SIDE) : ui_col(UI_C_SURFACE_WINDOW));
                memcpy(tsc_old, tsc_new, sizeof(tsc_new));
                CHECK(surface_init(&so, tsc_old + 1, 90, 70, 90 * sb + 3, sb));
                struct ui_canvas cn = { &sn, { 0, 0, 90, 70 } }, co = { &so, { 0, 0, 90, 70 } };
                uint32_t border = a & 1 ? ui_col(UI_C_BORDER_WINDOW) : ui_col(UI_C_BORDER_INACTIVE);
                tsc_run(&cn, &co, (struct rect){ 3, 2, 80, 64 }, s, &src, border, &wl, a);
            }
}

/* Large windows (up to 300 x 220) at the strengths the stages use (Strong
 * 160, Medium 184, Subtle 220, and 143), whole rows of each seen colour,
 * every pairing. */
static void test_copy_large(void)
{
    static const int64_t big_alphas[] = { 143, 160, 184, 220 };
    int before = unit_failures;
    for (int i = 0; i < 64 && unit_failures - before < 5; i++) {
        struct surface sn = { 0 }, so = { 0 }, src = { 0 }, wl = { 0 };
        uint32_t m = (uint32_t)i % 8, sb = m & 1 ? 3u : 4u, cb = m & 2 ? 3u : 4u, wb = m & 4 ? 3u : 4u;
        uint32_t w = (uint32_t)tsc_in(200, TSC_W), h = (uint32_t)tsc_in(150, TSC_H);
        tsc_noise(tsc_new, sizeof(tsc_new));
        tsc_noise(tsc_wall, sizeof(tsc_wall));
        tsc_noise(tsc_src, sizeof(tsc_src));
        CHECK(surface_init(&sn, tsc_new, w, h, w * sb, sb));
        CHECK(surface_init(&wl, tsc_wall, w, h, w * wb, wb));
        tsc_fill_wall(&wl);
        struct rect r = { tsc_in(-20, 30), tsc_in(-20, 30), tsc_in(150, 300), tsc_in(100, 220) };
        CHECK(surface_init(&src, tsc_src, (uint32_t)r.w, (uint32_t)r.h, (uint32_t)r.w * cb, cb));
        tsc_fill_src(&src);
        memcpy(tsc_old, tsc_new, sizeof(tsc_new));
        CHECK(surface_init(&so, tsc_old, w, h, w * sb, sb));
        struct rect clip = (i & 8) ? (struct rect){ 0, 0, (int32_t)w, (int32_t)h }
                                   : (struct rect){ tsc_in(0, 40), tsc_in(0, 40), tsc_in(40, (int32_t)w),
                                                    tsc_in(40, (int32_t)h) };
        clip = ui_rect_intersect(clip, (struct rect){ 0, 0, (int32_t)w, (int32_t)h });
        struct ui_canvas cn = { &sn, clip }, co = { &so, clip };
        tsc_run(&cn, &co, r, (uint32_t)tsc_in(4, 8), &src, ui_col(UI_C_BORDER_WINDOW), &wl, big_alphas[i % 4]);
    }
}

/* The public call: ui_window_draw_fx_see equals ui_window_draw_fx and then
 * ui_window_see_through (the shadow included); with no wallpaper it is
 * ui_window_draw_fx alone; an empty clip changes nothing. */
static void test_copy_public(void)
{
    struct surface sn = { 0 }, so = { 0 }, src = { 0 }, wl = { 0 };
    struct ui_window w;
    memset(&w, 0, sizeof(w));
    w.fx = true;
    w.title = "Files";
    struct ui_fonts f;
    memset(&f, 0, sizeof(f));
    for (int pass = 0; pass < 3; pass++) {
        tsc_noise(tsc_new, sizeof(tsc_new));
        tsc_noise(tsc_wall, sizeof(tsc_wall));
        tsc_noise(tsc_src, sizeof(tsc_src));
        CHECK(surface_init(&sn, tsc_new, 200, 160, 200 * 4, 4));
        CHECK(surface_init(&wl, tsc_wall, 200, 160, 200 * 4, 4));
        CHECK(surface_init(&src, tsc_src, 140, 100, 140 * 4, 4));
        tsc_fill_src(&src);
        memcpy(tsc_old, tsc_new, sizeof(tsc_new));
        CHECK(surface_init(&so, tsc_old, 200, 160, 200 * 4, 4));
        struct rect r = { 30, 20, 140, 100 };
        struct rect clip = pass == 2 ? (struct rect){ 0, 0, 0, 0 } : (struct rect){ 0, 0, 200, 160 };
        struct ui_canvas cn = { &sn, clip }, co = { &so, clip };
        const struct surface *wall = pass == 1 ? 0 : &wl;
        ui_window_draw_fx(&co, &w, r, &src, pass == 0, UI_BUTTON_NORMAL, 4, &f);
        if (wall)
            ui_window_see_through(&co, r, 4, wall);
        ui_window_draw_fx_see(&cn, &w, r, &src, pass == 0, UI_BUTTON_NORMAL, 4, &f, wall);
        CHECK(memcmp(tsc_new, tsc_old, sizeof(tsc_new)) == 0);
        if (pass == 0) {
            /* (60, 60): the source's (30, 40), seen through if it was one
             * of the two colours */
            uint32_t p = surface_get(&src, 30, 40), q = surface_get(&sn, 60, 60);
            if (p == ui_col(UI_C_SURFACE_WINDOW) || p == ui_col(UI_C_SURFACE_SIDE))
                CHECK_EQ(q, ui_mix(surface_get(&wl, 60, 60), p, UI_WINDOW_SEE_A));
            else
                CHECK_EQ(q, p);
        }
    }
    /* the backdrop of no wallpaper: nothing to see through */
    struct ui_backdrop bd;
    ui_backdrop_plain(&bd, 0);
    CHECK_EQ(bd.w, 0);
    CHECK_EQ(bd.h, 0);
    ui_backdrop_plain(&bd, &wl);
    CHECK_EQ(bd.w, 200);
    CHECK_EQ(bd.h, 160);
    CHECK(bd.row(&bd, 3, 5, 9) == wl.pixels + 3 * wl.pitch + 5 * 4);
}

int main(void)
{
    printf("test_ui_see_copy\n");
    RUN(test_copy_public);
    RUN(test_copy_every_strength);
    RUN(test_copy_large);
    RUN(test_copy_random);
    printf("  cases: %d with 4-byte pixels on all three, %d with a 3-byte one, %d whole corners, "
           "%d with the radius clamped, %d with a strip outside the source; the wallpaper's edge in a middle span %d, "
           "in a corner %d; %d at negative x\n", tsc_n444, tsc_nmixed, tsc_ncorner, tsc_nclamped, tsc_nstrip,
           tsc_nedgemid, tsc_nedgecorner, tsc_nnegx);
    return unit_report("test_ui_see_copy");
}
