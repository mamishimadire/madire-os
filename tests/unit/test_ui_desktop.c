/* Unit tests for kernel/display/desktop_core.c (the desktop's pictures and
 * its memory plan, 1.3 stage 3): the background cache's plan (its pages,
 * pitch and tables at both pixel formats; fitting exactly at the quarter
 * share and over it by one page; the pages already taken counted); the
 * layout in the five static modes (the taskbar along the bottom, the M
 * cell, the clock 16 dp from the right edge, the logo exactly at the
 * splash's place and size); the background drawn in tiles equal, byte
 * for byte, to the background drawn at once (the per-damaged-rectangle
 * path against the cached one), at 4 and 3 bytes per pixel; the clock's
 * box redrawn alone equal to the taskbar drawn at once with the new time.
 * Fonts of the right sizes are made here (a fixed bit
 * pattern); 1.6a R3-1c: the clock case reads the real interface font
 * module (build/madire-ui.font), whose glyphs reach past their box. The
 * pixel-exact
 * comparison with tests/desktop_ref.py is part static's. The toolkit's
 * modules are included directly; surface_core.c, wallpaper_core.c and
 * coverage_core.c are linked as separate files (the Makefile). */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "tests/unit/unit.h"
#include "kernel/display/ui_theme.c"         /* 1.6a stage 4a: the colour table */
#include "kernel/display/ui_rect.c"
#include "kernel/display/ui_draw.c"
#include "kernel/display/ui_font_aa.c"
#include "kernel/display/ui_fx.c"            /* 1.6a R1: the translucent taskbar, the M's edge */
#include "kernel/display/icons.c"
#include "kernel/display/ui_icon.c"
#include "kernel/display/cicons.c"            /* 1.5 stage 12: ui_icon.c draws the colour icons */
#include "kernel/display/ui_cicon.c"
#include "kernel/display/dock_core.c"       /* 1.6a R4-2c: the floating taskbar */
#include "kernel/display/desktop_core.c"
#include "kernel/display/files_app.h"       /* 1.6a S4c-2: the icon places' messages */
#include "kernel/display/ui_desklayout.h"

static uint8_t font_bits[4][256 * 32 * 2];
static struct font fonts[4];

static bool tdk_rect_eq(struct rect a, struct rect b)    /* 1.6a R4-2c */
{
    return a.x == b.x && a.y == b.y && a.w == b.w && a.h == b.h;
}

static const struct font *font_for(uint32_t s)
{
    static const uint8_t w[4] = { 8, 10, 12, 16 }, h[4] = { 16, 20, 24, 32 };
    int i = s == 4 ? 0 : s == 5 ? 1 : s == 6 ? 2 : 3;
    if (!fonts[i].bits) {
        uint8_t rb = (uint8_t)((w[i] + 7) / 8);
        for (uint32_t k = 0; k < 256u * h[i] * rb; k++)
            font_bits[i][k] = (uint8_t)((k * 37u + (k >> 3)) & 0xA5u);
        fonts[i] = (struct font){ w[i], h[i], rb, font_bits[i] };
    }
    return &fonts[i];
}

static void test_plan(void)
{
    struct desktop_cache_plan p;
    /* 1024 x 768 x 32: 768 pages, 1 directory + 2 page tables. */
    CHECK(desktop_plan_cache(1024, 768, 4, 771, 4 * (771 + 768 + 3), &p));
    CHECK_EQ(p.pages, 768);
    CHECK_EQ(p.pitch, 4096);
    CHECK_EQ(p.tables, 3);
    CHECK_EQ(p.display, 771 + 768 + 3);
    CHECK_EQ(p.share, 771 + 768 + 3);
    CHECK_EQ(p.over, 0);
    /* One free page less: the share (rounded down) is one page short; four less, still one; five, two. */
    CHECK(desktop_plan_cache(1024, 768, 4, 771, 4 * (771 + 768 + 3) - 1, &p) == false);
    CHECK_EQ(p.over, 1);
    CHECK(!desktop_plan_cache(1024, 768, 4, 771, 4 * (771 + 768 + 3) - 4, &p));
    CHECK_EQ(p.over, 1);
    CHECK(!desktop_plan_cache(1024, 768, 4, 771, 4 * (771 + 768 + 3) - 5, &p));
    CHECK_EQ(p.over, 2);
    /* At 24 bpp: 1024 x 3 x 768 bytes = 576 pages. */
    CHECK(desktop_plan_cache(1024, 768, 3, 0, 100000, &p));
    CHECK_EQ(p.pages, 576);
    CHECK_EQ(p.pitch, 3072);
    CHECK_EQ(p.tables, 3);
    /* 800 x 600 x 24: 1,440,000 bytes, rounded up to 352 pages. */
    desktop_plan_cache(800, 600, 3, 0, 100000, &p);
    CHECK_EQ(p.pages, 352);
    CHECK_EQ(p.tables, 2);
    /* 2560 x 1440 x 32 at 200 %: 3600 pages, 1 + 8 tables; a small machine refuses it. */
    CHECK(!desktop_plan_cache(2560, 1440, 4, 3600 + 10, 28000, &p));
    CHECK_EQ(p.pages, 3600);
    CHECK_EQ(p.tables, 9);
    CHECK_EQ(p.share, 7000);
    CHECK_EQ(p.over, 3610 + 3609 - 7000);
    CHECK(desktop_plan_cache(2560, 1440, 4, 3610, 4 * 7219, &p));
}

static const uint32_t modes[5][3] = {
    { 800, 600, 4 }, { 1024, 768, 4 }, { 1280, 800, 4 }, { 1920, 1080, 6 }, { 2560, 1440, 8 },
};

static void test_layout(void)
{
    for (int i = 0; i < 5; i++) {
        uint32_t w = modes[i][0], h = modes[i][1], s = modes[i][2];
        struct desktop_layout l;
        CHECK(desktop_layout(&l, w, h, s, font_for(s)));
        /* 1.6a R4-2c (CHANGED from the 40 dp bar along the bottom): the
         * band the floating bar lies in (the work area ends at its top),
         * the bar 58 dp high 14 dp above the bottom and centred, its items
         * the M (44 dp), the separator and Files' and Console's tiles; the
         * clock's box after them, two lines high (the time over the date),
         * as wide as the date's widest text (6 cells of this fixed-width
         * font: two digits, a space, a month). */
        int32_t gap = ui_px(14, s), bh = ui_px(58, s);
        CHECK(l.bar.x == 0 && l.bar.y == (int32_t)h - gap - bh && l.bar.w == (int32_t)w && l.bar.h == gap + bh);
        CHECK(l.dock.bar.y == l.bar.y && l.dock.bar.h == bh);
        CHECK(l.dock.bar.x == ((int32_t)w - l.dock.bar.w) / 2);
        /* 1.6a R4-3 (CHANGED, was 4 items): the App grid button after the
         * tiles (the owner's Q2), 34 dp, its cell in apps_cell, at rest. */
        CHECK(l.dock.n == 5 && l.dock.kind[0] == DOCK_KIND_M && l.dock.kind[1] == DOCK_KIND_SEP &&
              l.dock.kind[2] == DOCK_KIND_TILE && l.dock.kind[3] == DOCK_KIND_TILE &&
              l.dock.kind[4] == DOCK_KIND_APPS);
        CHECK(tdk_rect_eq(l.apps_cell, l.dock.item[4]) && l.apps_cell.w == ui_px(34, s) &&
              l.apps_cell.h == ui_px(34, s) && l.apps == UI_M_NORMAL);
        CHECK_EQ(l.apps_cell.x, l.dock.item[3].x + l.dock.item[3].w + ui_px(8, s));
        CHECK(tdk_rect_eq(l.m_cell, l.dock.item[0]) && l.m_cell.w == ui_px(44, s) && l.m_cell.h == ui_px(44, s));
        CHECK(l.m_px == ui_px(24, s) && l.m_x == l.m_cell.x + (l.m_cell.w - l.m_px) / 2);
        CHECK_EQ(l.clock_w, 6 * font_for(s)->width);
        CHECK(l.clock_box.x == l.dock.clock.x && l.clock_box.w == l.clock_w);
        CHECK_EQ(l.clock_box.h, 2 * font_for(s)->height);
        CHECK_EQ(l.clock_box.y, l.dock.bar.y + (bh - l.clock_box.h) / 2);
        CHECK_EQ(l.clock_box.x + l.clock_box.w + ui_px(12, s), l.dock.bar.x + l.dock.bar.w);
        CHECK(tdk_rect_eq(desktop_dock_slot(&l, 0), l.dock.item[2]) && ui_rect_empty(desktop_dock_slot(&l, 2)) &&
              ui_rect_empty(desktop_dock_slot(&l, -1)));
        struct splash_layout sl;
        CHECK(splash_layout(&sl, w, h, s, font_for(s)->width, font_for(s)->height));
        /* 1.6a R1: the faint logo at the Glow's place (no longer the
         * splash's M), 60 % of the height; the M edge inside the cell. */
        int64_t gx, gy, gs;
        wp_glow_logo_place(w, h, &gx, &gy, &gs);
        CHECK(l.ls == gs && l.lox == gx && l.loy == gy && gs != sl.ls);
        int64_t lh = (wp_mul(wp_fx(167, 1), l.ls) >> 8) - (int64_t)(6 * h / 10);
        CHECK(lh >= -1 && lh <= 1);         /* 60 % of the height, to the pixel */
        CHECK(tdk_rect_eq(l.m_edge, l.m_cell));      /* 1.6a R4-2c: the edge on the button's border */
    }
    struct desktop_layout l;
    CHECK(!desktop_layout(&l, 800, 140, 4, font_for(4)));       /* no room above the taskbar */
}

/* The background and the taskbar drawn at once, against tiles of odd
 * sizes (the no-cache path: each damaged rectangle drawn again). */
static void test_tiles(uint32_t bpp)
{
    uint32_t w = 800, h = 600;
    struct desktop_layout l;
    struct wallpaper wp;
    desktop_layout(&l, w, h, 4, font_for(4));
    wallpaper_setup(&wp, w, h, 4);
    uint8_t *a = calloc((size_t)w * h, bpp), *b = calloc((size_t)w * h, bpp);
    struct surface sa, sb;
    surface_init(&sa, a, w, h, w * bpp, bpp);
    surface_init(&sb, b, w, h, w * bpp, bpp);
    struct rect all = { 0, 0, (int32_t)w, (int32_t)h };
    desktop_draw_background(&sa, &l, &wp, all);
    desktop_draw_taskbar(&sa, &l, all, "12:34");
    for (int32_t y = -13; y < (int32_t)h; y += 61)
        for (int32_t x = -7; x < (int32_t)w; x += 97) {
            struct rect r = { x, y, 97, 61 };
            desktop_draw_background(&sb, &l, &wp, r);
            desktop_draw_taskbar(&sb, &l, r, "12:34");
        }
    CHECK(memcmp(a, b, (size_t)w * h * bpp) == 0);

    /* The clock: drawn with another time, then its box alone again (1.6a
     * R1: the taskbar is translucent, so each time over the background
     * drawn again first, as the compositor's layers do). */
    desktop_draw_background(&sb, &l, &wp, all);
    desktop_draw_taskbar(&sb, &l, all, "88:88");
    CHECK(memcmp(a, b, (size_t)w * h * bpp) != 0);
    desktop_draw_background(&sb, &l, &wp, desktop_clock_damage(&l));     /* 1.6a R3-1c: the kernel's area */
    desktop_draw_taskbar(&sb, &l, desktop_clock_damage(&l), "12:34");
    CHECK(memcmp(a, b, (size_t)w * h * bpp) == 0);
    free(a);
    free(b);
}

/* ---- 1.6a R3-1c: the clock's area in the interface font ---- */

static uint8_t *tdk_mod;
static uint32_t tdk_size;

/* The real font module (build/madire-ui.font, made by `make all`). */
static int tdk_load(void)
{
    FILE *f = fopen("build/madire-ui.font", "rb");
    if (!f)
        return 0;
    long n = fseek(f, 0, SEEK_END) == 0 ? ftell(f) : -1;
    if (n > 64 && fseek(f, 0, SEEK_SET) == 0 && (tdk_mod = malloc((size_t)n)) != 0 &&
        fread(tdk_mod, 1, (size_t)n, f) == (size_t)n)
        tdk_size = (uint32_t)n;
    fclose(f);
    return tdk_size != 0;
}

/* The pixels of r that differ between a and b, and how many of them lie
 * outside the rectangle in (in: an empty rectangle counts them all). */
static uint32_t tdk_differ(const struct surface *a, const struct surface *b, struct rect r, struct rect in,
                           uint32_t *outside)
{
    uint32_t n = 0;
    *outside = 0;
    for (int32_t y = r.y; y < r.y + r.h; y++)
        for (int32_t x = r.x; x < r.x + r.w; x++)
            if (surface_get(a, (uint32_t)x, (uint32_t)y) != surface_get(b, (uint32_t)x, (uint32_t)y)) {
                n++;
                if (!ui_rect_contains(in, x, y))
                    (*outside)++;
            }
    return n;
}

/* r of src copied into dst (the background drawn once, put back where the
 * compositor would draw it again: the same pixels, faster). */
static void tdk_copy(struct surface *dst, const struct surface *src, struct rect r)
{
    for (int32_t y = r.y; y < r.y + r.h; y++)
        memcpy(dst->pixels + (size_t)y * dst->pitch + (size_t)r.x * 4,
               src->pixels + (size_t)y * src->pitch + (size_t)r.x * 4, (size_t)r.w * 4);
}

/* The desktop's clock (13 px, weight 400, the real module) at each scale,
 * on a screen of 256 x 192 dp:
 *   1. 23:59 turning to 00:00 (the run of 2026-12-25, part 2: the widest
 *      time fills the box and its first 0 reaches 1 px left of it), drawn
 *      again only inside desktop_clock_damage over the background drawn
 *      again there (the compositor's way), equals the taskbar drawn whole
 *      with 00:00; so does every minute turning to the next;
 *   2. every one of the 1,440 times, drawn whole, differs from the taskbar
 *      with no time only inside desktop_clock_damage;
 *   3. the area keeps to the taskbar, from 8 dp left of the box (the task
 *      buttons end 16 dp left of it) to the screen's right edge.
 * The comparisons cover the taskbar from one box width left of the box. */
static void test_clock_aa(void)
{
    CHECK(tdk_load());
    if (!tdk_size)
        return;
    struct uifont_check ck;
    CHECK_EQ(uifont_check(tdk_mod, tdk_size, &ck), UIFONT_OK);
    static const uint32_t scales[4] = { 4, 5, 6, 8 };
    for (int k = 0; k < 4; k++) {
        uint32_t s = scales[k], w = 256 * s, h = 192 * s;
        struct uifont_face face;
        static struct uifont_font aa;
        CHECK(uifont_find(tdk_mod, tdk_size, 13, 400, s * 25, &face));
        uifont_as_font(&face, font_for(s), &aa);
        struct desktop_layout l;
        struct wallpaper wp;
        CHECK(desktop_layout(&l, w, h, s, font_for(s)));
        desktop_layout_clock(&l, &aa.f);
        memcpy(l.date, "31 Dec", 7);    /* 1.6a R4-2c: with the date's line under the time */
        wallpaper_setup_glow(&wp, w, h, s);
        struct rect dmg = desktop_clock_damage(&l);
        /* 1.6a R4-2c (CHANGED from "to the screen's right edge"): 8 dp each
         * side of the box, the floating bar's height. */
        CHECK_EQ(dmg.x, l.clock_box.x - ui_px(8, s));
        CHECK_EQ(dmg.x + dmg.w, l.clock_box.x + l.clock_box.w + ui_px(8, s));
        CHECK_EQ(dmg.y, l.dock.bar.y);
        CHECK_EQ(dmg.h, l.dock.bar.h);
        int32_t c0 = l.clock_box.x - l.clock_box.w;
        struct rect cmp = { c0, l.dock.bar.y, l.dock.bar.x + l.dock.bar.w - c0, l.dock.bar.h };
        uint8_t *pa = calloc((size_t)w * h, 4), *pb = calloc((size_t)w * h, 4), *pn = calloc((size_t)w * h, 4);
        uint8_t *pg = calloc((size_t)w * h, 4), *pp = calloc((size_t)w * h, 4);
        struct surface s1, s2, sb, sn, sg;
        surface_init(&s1, pa, w, h, w * 4, 4);
        surface_init(&s2, pp, w, h, w * 4, 4);
        surface_init(&sb, pb, w, h, w * 4, 4);
        surface_init(&sn, pn, w, h, w * 4, 4);
        surface_init(&sg, pg, w, h, w * 4, 4);
        desktop_draw_background(&sg, &l, &wp, cmp);     /* the background, once */
        tdk_copy(&sn, &sg, cmp);
        desktop_draw_taskbar(&sn, &l, cmp, "");         /* the taskbar with no time */
        /* 1.6a R4-2c-3 (the owner's fix A, 26 Dec 2026; CHANGED: the same
         * comparisons, fewer draws): each minute's taskbar drawn whole is
         * kept as the next minute's start (it is the same picture drawn
         * again), so each minute draws one whole taskbar, not two; the
         * first start, 00:00, drawn whole before the loop. */
        struct surface *sa = &s1, *sp = &s2;
        tdk_copy(sp, &sg, cmp);
        desktop_draw_taskbar(sp, &l, cmp, "00:00");
        uint32_t bad_turn = 0, bad_ink = 0, out;
        char was[6], now[6];
        for (int t = 0; t < 1440; t++) {
            int u = (t + 1) % 1440;
            snprintf(was, sizeof(was), "%02d:%02d", t / 60, t % 60);
            snprintf(now, sizeof(now), "%02d:%02d", u / 60, u % 60);
            tdk_copy(sa, &sg, cmp);
            desktop_draw_taskbar(sa, &l, cmp, now);
            tdk_copy(&sb, sp, cmp);                     /* was, drawn whole (the last minute's sa) */
            tdk_copy(&sb, &sg, dmg);
            desktop_draw_taskbar(&sb, &l, dmg, now);
            if (tdk_differ(sa, &sb, cmp, (struct rect){ 0, 0, 0, 0 }, &out) != 0) {
                if (bad_turn++ == 0 || u == 0)
                    printf("  scale %u: %s -> %s drawn in the clock's area differs from %s drawn whole\n", s * 25,
                           was, now, now);
            }
            tdk_differ(sa, &sn, cmp, dmg, &out);
            if (out != 0 && bad_ink++ == 0)
                printf("  scale %u: %s draws %u pixels outside the clock's area\n", s * 25, now, out);
            struct surface *k = sp;             /* now drawn whole: the next minute's start */
            sp = sa;
            sa = k;
        }
        CHECK_EQ(bad_turn, 0);
        CHECK_EQ(bad_ink, 0);
        free(pa);
        free(pb);
        free(pn);
        free(pg);
        free(pp);
    }
}

static void test_tiles_32(void)
{
    test_tiles(4);
}

static void test_tiles_24(void)
{
    test_tiles(3);
}

/* 1.6a R1 (decision Q6, "logo exempt; button edge >= 3:1"): the taskbar
 * translucent at DESKTOP_BAR_ALPHA over the background, and the M
 * button's 1 dp edge, white at DESKTOP_M_EDGE_ALPHA, on top of it: the
 * middle of the edge's top and left sides, and a pixel 3 px below the
 * top side's middle (the bar alone; not near a corner, whose 12 dp arc
 * passes through (3, 3)), in the normal and pressed states. */
static void test_m_edge(void)
{
    uint32_t w = 800, h = 600;
    struct desktop_layout l;
    struct wallpaper wp;
    CHECK(desktop_layout(&l, w, h, 4, font_for(4)));
    wallpaper_setup_glow(&wp, w, h, 4);
    uint8_t *bg = calloc((size_t)w * h, 4), *a = calloc((size_t)w * h, 4);
    struct surface sb, sa;
    surface_init(&sb, bg, w, h, w * 4, 4);
    surface_init(&sa, a, w, h, w * 4, 4);
    struct rect all = { 0, 0, (int32_t)w, (int32_t)h };
    desktop_draw_background(&sb, &l, &wp, all);
    desktop_draw_background(&sa, &l, &wp, all);
    desktop_draw_taskbar(&sa, &l, all, "12:34");
    struct rect e = l.m_edge;
    int32_t pts[3][2] = { { e.x + e.w / 2, e.y }, { e.x, e.y + e.h / 2 }, { e.x + e.w / 2, e.y + 3 } };
    for (int k = 0; k < 3; k++) {
        uint32_t x = (uint32_t)pts[k][0], y = (uint32_t)pts[k][1];
        uint32_t bar = ui_mix(surface_get(&sb, x, y), UI_SURFACE_BAR, DESKTOP_BAR_ALPHA);
        uint32_t want = k < 2 ? ui_mix(bar, DESKTOP_M_EDGE_RGB, DESKTOP_M_EDGE_ALPHA) : bar;
        CHECK_EQ(surface_get(&sa, x, y), want);
    }
    /* The bar translucent where the Glow is brighter than its outer stop
     * (at the M cell it is #0B1220, which 225/256 of the bar rounds to the
     * bar's colour). 1.6a R4-2c (CHANGED from x = 0.6 W): in the gap
     * between the last tile and the clock, on the bar's middle row, no
     * item or text there (no backdrop in this test: over the layers below). */
    uint32_t bx = (uint32_t)(l.dock.item[3].x + l.dock.item[3].w + ui_px(6, 4));
    uint32_t by = (uint32_t)(l.dock.bar.y + l.dock.bar.h / 2);
    CHECK_EQ(surface_get(&sa, bx, by), ui_mix(surface_get(&sb, bx, by), UI_SURFACE_BAR, DESKTOP_BAR_ALPHA));
    CHECK(surface_get(&sa, bx, by) != UI_SURFACE_BAR);
    desktop_draw_background(&sa, &l, &wp, all);
    desktop_draw_taskbar_m(&sa, &l, all, "12:34", UI_M_PRESSED);
    uint32_t x = (uint32_t)(e.x + e.w / 2), y = (uint32_t)e.y;
    CHECK_EQ(surface_get(&sa, x, y), ui_mix(UI_SURFACE_ACTIVE, DESKTOP_M_EDGE_RGB, DESKTOP_M_EDGE_ALPHA));
    free(bg);
    free(a);
}

/* 1.6a R3-1c: the clocks are held only on a desktop test boot without
 * clockrun; never on any other boot (the default path: no test= option). */
static void test_clock_held(void)
{
    CHECK(!desktop_clock_held(false, false));       /* the default path, every other boot */
    CHECK(!desktop_clock_held(false, true));
    CHECK(desktop_clock_held(true, false));         /* test=desktop or test=perf */
    CHECK(!desktop_clock_held(true, true));         /* with clockrun */
}

/* 1.6a R4-2c: how many tiles fit (by hand at 100 %: the bar without tiles
 * 8 + 44 + 8 + 1 + 12 + 48 + 12 = 133, the most Large magnify adds
 * 27 + 2 * 14 + 2 * 5 = 65 and a rounding pixel each side 2, a tile with
 * its gap 42: at 800 wide (800 - 28 - 133 - 67) / 42 = 13, at 1024
 * 796 / 42 = 18 (19 put the bar one pixel into the left margin: found by
 * this case), at 1280 the 22 the dock holds); with every fitting tile and
 * the Large step, the bar stays inside the screen less its 14 dp margins
 * whichever tile is hot, also in the larger static modes.
 * 1.6a R4-3 (CHANGED): the App grid button and its gap (42) in the bar
 * without tiles (175): at 800 (800 - 28 - 175 - 67) / 42 = 12, at 1024
 * 754 / 42 = 17, at 1280 1010 / 42 = 24, more than the 21 the dock holds
 * now (DESKTOP_DOCK_SLOTS: its 24 items less the M, the separator and the
 * button); the button is always the last item. */
static void test_dock_fit(void)
{
    static const int32_t want[3] = { 12, 17, DESKTOP_DOCK_SLOTS };
    for (int k = 0; k < 7; k++) {
        static const uint32_t wide[7] = { 800, 1024, 1280, 1920, 2560, 1366, 1600 };
        static const uint32_t sc[7] = { 4, 4, 4, 6, 8, 4, 5 };
        uint32_t w = wide[k], s = sc[k];
        int32_t m = ui_px(14, s);
        struct desktop_layout l;
        CHECK(desktop_layout(&l, w, 600 * s / 4, s, font_for(s)));
        int32_t n = desktop_layout_slots(&l, 99);
        if (k < 3)
            CHECK_EQ(n, want[k]);
        CHECK_EQ(l.dock.n, DESKTOP_DOCK_LEAD + n + 1);
        CHECK_EQ(l.dock.kind[l.dock.n - 1], DOCK_KIND_APPS);
        CHECK_EQ(desktop_layout_slots(&l, -3), 0);
        CHECK_EQ(l.dock.n, DESKTOP_DOCK_LEAD + 1);
        l.dock.step = DOCK_STEP_LARGE;
        l.dock.instant = true;
        CHECK_EQ(desktop_layout_slots(&l, n), n);
        bool inside = true, fixed = true;
        for (int32_t t = 0; t < n; t++) {
            struct rect dmg;
            desktop_dock_hot_slot(&l, t, 1, &dmg);
            inside = inside && l.dock.bounds.x >= m && l.dock.bounds.x + l.dock.bounds.w <= (int32_t)w - m;
            /* 1.6a R4-3: the App grid button keeps its size and follows the tiles */
            struct rect ab = l.dock.item[l.dock.n - 1], lt = l.dock.item[l.dock.n - 2];
            fixed = fixed && ab.w == ui_px(34, s) && tdk_rect_eq(l.apps_cell, ab) &&
                    ab.x == lt.x + lt.w + ui_px(8, s);
        }
        CHECK(inside);
        CHECK(fixed);
    }
}

/* 1.6a R4-2c: the pointer over a tile magnifies it (instant on a test
 * boot): the bar widens, the M button and the clock box follow the dock's
 * items (what the M's menu and the clock's damage use), the damage covers
 * the extent before and after; the same tile again changes nothing; leaving
 * the bar puts everything back at rest. The slot under a point: a tile's
 * index, -1 on the M. */
static void test_dock_moves(void)
{
    struct desktop_layout l;
    CHECK(desktop_layout(&l, 1024, 768, 4, font_for(4)));
    l.dock.instant = true;
    struct rect rest_bar = l.dock.bar, rest_m = l.m_cell, rest_ext = desktop_dock_extent(&l);
    struct rect t1 = desktop_dock_slot(&l, 1), dmg = { 0, 0, 0, 0 };
    CHECK_EQ(desktop_dock_slot_at(&l, t1.x + t1.w / 2, t1.y + t1.h / 2), 1);
    CHECK_EQ(desktop_dock_slot_at(&l, l.m_cell.x + 4, l.m_cell.y + 4), -1);
    CHECK(desktop_dock_hot(&l, t1.x + t1.w / 2, t1.y + t1.h / 2, true, 5, &dmg));
    CHECK(l.dock.hot == DESKTOP_DOCK_LEAD + 1);
    CHECK(l.dock.bar.w > rest_bar.w && desktop_dock_slot(&l, 1).w == l.dock.peak[DESKTOP_DOCK_LEAD + 1]);
    CHECK(tdk_rect_eq(l.m_cell, l.dock.item[0]) && !tdk_rect_eq(l.m_cell, rest_m));
    CHECK(l.m_x == l.m_cell.x + (l.m_cell.w - l.m_px) / 2);
    CHECK_EQ(l.clock_box.x, l.dock.clock.x);
    CHECK(tdk_rect_eq(ui_rect_union(dmg, rest_ext), dmg) &&
          tdk_rect_eq(ui_rect_union(dmg, desktop_dock_extent(&l)), dmg));
    struct rect t1p = desktop_dock_slot(&l, 1);
    {   /* at the Large step the hot tile's focus ring (ui_window.c: 2 g
         * outside it, g = 2 dp) inside the extent the damage uses (the
         * review: it was 1-2 rows above it) */
        struct desktop_layout lg;
        struct rect dl;
        CHECK(desktop_layout(&lg, 1024, 768, 4, font_for(4)));
        lg.dock.step = DOCK_STEP_LARGE;
        lg.dock.instant = true;
        CHECK_EQ(desktop_layout_slots(&lg, 3), 3);
        CHECK(desktop_dock_hot_slot(&lg, 1, 1, &dl));
        struct rect ring = ui_rect_inflate(desktop_dock_slot(&lg, 1), 2 * ui_px(2, 4));
        CHECK(ring.y < lg.dock.bar_y);      /* above the bar */
        CHECK(tdk_rect_eq(ui_rect_union(desktop_dock_extent(&lg), ring), desktop_dock_extent(&lg)));
    }
    CHECK(!desktop_dock_hot(&l, t1p.x + t1p.w / 2, t1p.y + t1p.h / 2, true, 6, &dmg));
    CHECK(desktop_dock_hot(&l, 0, 0, false, 7, &dmg));
    CHECK(l.dock.hot == -1 && tdk_rect_eq(l.dock.bar, rest_bar) && tdk_rect_eq(l.m_cell, rest_m));
    CHECK(!desktop_dock_hot_slot(&l, -1, 8, &dmg));
    CHECK(!desktop_dock_hot_slot(&l, 2, 8, &dmg));      /* past the last slot: none */
    /* No small face (a boot without the font module: ui_fonts' small is
     * null): the date in the time's font, never a null font. */
    desktop_layout_clock2(&l, font_for(4), 0);
    CHECK(l.date_font == font_for(4) && l.clock_w == 6 * font_for(4)->width);
    CHECK_EQ(l.clock_box.h, 2 * font_for(4)->height);
}

/* 1.6a S4c-2 (R-26, F4, F5): the messages that say what to do while the
 * icon places are not being saved are set line by line, never wrapped: each
 * line fits in the desktop dialog's 312 dp in the interface font. */
static void test_lay_messages(void)
{
    static const char *const line[] = { FILES_APP_LAY_DAMAGED, FILES_APP_LAY_UNREAD, DESK_LAYOUT_FILE,
                                        FILES_APP_LAY_MOVE, FILES_APP_LAY_FULL, FILES_APP_LAY_FREE };
    static const uint32_t scales[4] = { 4, 5, 6, 8 };
    CHECK(tdk_size != 0);
    for (int k = 0; k < 4 && tdk_size; k++) {
        struct uifont_face face;
        static struct uifont_font aa;
        CHECK(uifont_find(tdk_mod, tdk_size, 13, 400, scales[k] * 25, &face));
        uifont_as_font(&face, font_for(scales[k]), &aa);
        for (uint32_t i = 0; i < sizeof(line) / sizeof(line[0]); i++) {
            int32_t w = ui_text_width(&aa.f, line[i]);
            CHECK(w > 0 && w <= ui_px(312, scales[k]));
            if (w > ui_px(312, scales[k]))
                printf("  at %u %%: %d px of %d: %s\n", (unsigned)(scales[k] * 25u), (int)w, (int)ui_px(312, scales[k]), line[i]);
        }
        CHECK(ui_text_width(&aa.f, FILES_APP_LAY_DAMAGED FILES_APP_LAY_MOVE) > ui_px(312, scales[k]));     /* T2 */
    }
}

/* 1.6a S4c (R-25): the faint logo has no colour steps in either theme: the
 * background is the Glow with wp_logo_paint_smooth, byte for byte, and not
 * the stepped logo of before. */
static void test_logo_even(void)
{
    uint32_t w = 800, h = 600;
    struct desktop_layout l;
    struct wallpaper wp;
    struct rect all = { 0, 0, (int32_t)w, (int32_t)h };
    uint8_t *a = calloc((size_t)w * h, 4), *b = calloc((size_t)w * h, 4), *c = calloc((size_t)w * h, 4);
    struct surface got, even, steps;
    CHECK(desktop_layout(&l, w, h, 4, font_for(4)));
    surface_init(&got, a, w, h, w * 4, 4);
    surface_init(&even, b, w, h, w * 4, 4);
    surface_init(&steps, c, w, h, w * 4, 4);
    for (int light = 0; light < 2; light++) {
        wallpaper_setup_glow(&wp, w, h, 4);
        wp.light_theme = light == 1;
        desktop_draw_background(&got, &l, &wp, all);
        wallpaper_render(&even, &wp, all);
        wp_logo_paint_smooth(&even, all, l.lox, l.loy, l.ls, WP_GLOW_LOGO_OPACITY);
        wallpaper_render(&steps, &wp, all);
        wp_logo_paint(&steps, all, l.lox, l.loy, l.ls, WP_GLOW_LOGO_OPACITY);
        CHECK(memcmp(a, b, (size_t)w * h * 4) == 0);
        CHECK(memcmp(a, c, (size_t)w * h * 4) != 0);
    }
    free(a);
    free(b);
    free(c);
}

int main(void)
{
    printf("test_ui_desktop\n");
    RUN(test_plan);
    RUN(test_layout);
    RUN(test_tiles_32);
    RUN(test_tiles_24);
    RUN(test_m_edge);
    RUN(test_clock_aa);                 /* 1.6a R3-1c */
    RUN(test_clock_held);               /* 1.6a R3-1c */
    RUN(test_dock_fit);                 /* 1.6a R4-2c */
    RUN(test_dock_moves);               /* 1.6a R4-2c */
    RUN(test_logo_even);                /* 1.6a S4c */
    RUN(test_lay_messages);             /* 1.6a S4c-2 */
    return unit_report("test_ui_desktop");
}
