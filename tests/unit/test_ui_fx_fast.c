/* Unit tests for 1.6a R1b's fast paths in kernel/display/ui_fx.c (the
 * owner's go on R1b, 18 Dec 2026: every pixel identical to R1's):
 *   1. ui_mix against R1's rule (tests/unit/ui_fx_r1.h's fxr_ui_mix:
 *      wallpaper_core.c's wp_mul and wp_byte) for every pair of channel
 *      values in every channel and every a from -1 to 257, and on random
 *      32-bit colours (their fourth byte ignored).
 *   2. Each operation against R1's own per-pixel loops (ui_fx_r1.h, a
 *      verbatim copy of 770dc50's): the same random case drawn twice, once
 *      by the fast path on one buffer, once by R1's loop on a copy; every
 *      byte of the two buffers (pixels, the pitch's padding, a canary after
 *      them) must be identical, and so must the effects' state (masks
 *      built, the save). Cases: 4 and 3 bytes per pixel, a source of the
 *      other format (R1's general path), clips cutting every side,
 *      rectangles partly or wholly outside, radii clamped (odd and tiny
 *      sizes), radius 0, a = -2..300, frames of width 0-7, shadows wider
 *      than the fast path's 256-column chunk, every shadow style at every
 *      scale, no effects memory and too little mask memory (the counted
 *      fallback), scaled blits up and down with source rects past the
 *      source, half blits. A fixed seed: the same cases on every run. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "tests/unit/unit.h"
#include "kernel/display/tokens.h"
#include "kernel/display/ui_theme.c"
#include "kernel/display/ui_rect.c"
#include "kernel/display/ui_draw.c"
#include "kernel/display/ui_font_aa.c"
#include "kernel/display/ui_fx.c"
#include "tests/unit/ui_fx_r1.h"

#define TFF_CANARY  48
#define TFF_MASKS   (8 * 64 * 64)
#define TFF_SCRATCH (4 * 64 * 64)

static uint64_t tff_seed = 0x5EED1B0FA57ull;

static uint32_t tff_rand(void)
{
    tff_seed ^= tff_seed << 13;
    tff_seed ^= tff_seed >> 7;
    tff_seed ^= tff_seed << 17;
    return (uint32_t)(tff_seed >> 16);
}

static int32_t tff_range(int32_t lo, int32_t hi)        /* lo..hi inclusive */
{
    return lo + (int32_t)(tff_rand() % (uint32_t)(hi - lo + 1));
}

/* ---- 1. The mix ---- */

static void test_mix_exhaustive(void)
{
    uint64_t n = 0, same = 0;
    for (uint32_t b = 0; b < 256; b++)
        for (uint32_t t = 0; t < 256; t++) {
            /* Every (b, t) pair lands in each of the three channels. */
            uint32_t below = b << 16 | (255 - t) << 8 | t, top = t << 16 | b << 8 | (255 - b);
            for (int64_t a = -1; a <= 257; a++, n++)
                same += ui_mix(below, top, a) == fxr_ui_mix(below, top, a);
        }
    CHECK_EQ(same, n);
    n = same = 0;
    for (int i = 0; i < 1 << 20; i++, n++) {
        uint32_t below = tff_rand() ^ tff_rand() << 16, top = tff_rand() ^ tff_rand() << 16;
        int64_t a = tff_range(-2, 258);
        same += ui_mix(below, top, a) == fxr_ui_mix(below, top, a);
    }
    CHECK_EQ(same, n);
    CHECK_EQ(ui_mix(0xFF000000u, 0xFFFFFFFFu, 128) >> 24, 0u);  /* the fourth byte never set */
}

/* ---- 2. The operations against R1's loops ---- */

/* Two identical buffers (a: the fast path's, b: R1's), each a surface of
 * w x h at bpp with `pad` bytes of padding per row and a canary after. */
struct tff_pair {
    uint8_t *a, *b;
    size_t bytes;
    struct surface sa, sb;
    struct ui_canvas ca, cb;
};

static void tff_make(struct tff_pair *p, uint32_t w, uint32_t h, uint32_t bpp, uint32_t pad)
{
    uint32_t pitch = w * bpp + pad;
    p->bytes = (size_t)pitch * h + TFF_CANARY;
    p->a = malloc(p->bytes);
    p->b = malloc(p->bytes);
    for (size_t i = 0; i < p->bytes; i++)
        p->a[i] = (uint8_t)tff_rand();
    memcpy(p->b, p->a, p->bytes);
    surface_init(&p->sa, p->a, w, h, pitch, bpp);
    surface_init(&p->sb, p->b, w, h, pitch, bpp);
    ui_canvas_init(&p->ca, &p->sa);
    ui_canvas_init(&p->cb, &p->sb);
}

static void tff_free(struct tff_pair *p)
{
    free(p->a);
    free(p->b);
}

/* A source surface (read only: one copy serves both). */
struct tff_src {
    uint8_t *mem;
    struct surface s;
};

static void tff_src_make(struct tff_src *s, uint32_t w, uint32_t h, uint32_t bpp)
{
    uint32_t pitch = w * bpp + (uint32_t)tff_range(0, 6);
    s->mem = malloc((size_t)pitch * h + TFF_CANARY);
    for (size_t i = 0; i < (size_t)pitch * h + TFF_CANARY; i++)
        s->mem[i] = (uint8_t)tff_rand();
    surface_init(&s->s, s->mem, w, h, pitch, bpp);
}

static struct rect tff_rect(int32_t w, int32_t h)
{
    int32_t x = tff_range(-w / 2 - 4, w), y = tff_range(-h / 2 - 4, h);
    return (struct rect){ x, y, tff_range(0, w + 8), tff_range(0, h + 8) };
}

/* The same clip on both canvases: random, inside the surface. */
static void tff_clip(struct tff_pair *p)
{
    struct rect full = { 0, 0, (int32_t)p->sa.width, (int32_t)p->sa.height };
    struct rect c = tff_range(0, 3) ? ui_rect_intersect(full, tff_rect(full.w, full.h)) : full;
    p->ca.clip = c;
    p->cb.clip = c;
}

static int64_t tff_alpha(void)
{
    static const int64_t edge[] = { -2, 0, 1, 2, 127, 128, 129, 225, 255, 256, 257, 300 };
    return tff_range(0, 2) ? edge[tff_range(0, 11)] : tff_range(1, 255);
}

/* The effects' memory of each side: masks (or none, or too little) and
 * scratch; re-made every few cases. */
static uint16_t tff_mask_a[TFF_MASKS], tff_mask_b[TFF_MASKS];
static uint32_t tff_scr_a[TFF_SCRATCH], tff_scr_b[TFF_SCRATCH];
static struct ui_fx tff_fa, tff_fb;

static void tff_fx_reset(int kind)                      /* 0: none, 1: little, 2: plenty */
{
    size_t m = kind == 1 ? 200 : TFF_MASKS;
    ui_fx_init(&tff_fa, tff_mask_a, m, tff_scr_a, TFF_SCRATCH);
    ui_fx_init(&tff_fb, tff_mask_b, m, tff_scr_b, TFF_SCRATCH);
    ui_fx_use(kind ? &tff_fa : 0);
    fxr_now = kind ? &tff_fb : 0;
}

static int tff_fx_same(void)
{
    if (tff_fa.mask_used != tff_fb.mask_used || tff_fa.n_masks != tff_fb.n_masks ||
        tff_fa.saved_r != tff_fb.saved_r || tff_fa.saved.x != tff_fb.saved.x || tff_fa.saved.y != tff_fb.saved.y ||
        tff_fa.saved.w != tff_fb.saved.w || tff_fa.saved.h != tff_fb.saved.h)
        return 0;
    for (uint32_t i = 0; i < tff_fa.n_masks; i++)
        if (tff_fa.mask_r[i] != tff_fb.mask_r[i] ||
            memcmp(tff_fa.mask[i], tff_fb.mask[i], (size_t)tff_fa.mask_r[i] * tff_fa.mask_r[i] * 2))
            return 0;
    return memcmp(tff_scr_a, tff_scr_b, sizeof(tff_scr_a)) == 0;
}

static struct {
    const char *name;
    int cases, same;
} tff_tally[10];

static void tff_count(int op, const char *name, const struct tff_pair *p)
{
    int ok = memcmp(p->a, p->b, p->bytes) == 0 && tff_fx_same();
    tff_tally[op].name = name;
    tff_tally[op].cases++;
    tff_tally[op].same += ok;
    if (!ok && tff_tally[op].cases - tff_tally[op].same <= 3)
        printf("    differs: %s case %d (%ux%u at %u bytes, clip %d,%d %dx%d)\n", name, tff_tally[op].cases,
               p->sa.width, p->sa.height, p->sa.bytes_per_pixel, p->ca.clip.x, p->ca.clip.y, p->ca.clip.w,
               p->ca.clip.h);
}

static uint32_t tff_bpp(void)
{
    return tff_range(0, 1) ? 4 : 3;
}

static void tff_case(int op, int wide)
{
    uint32_t bpp = tff_bpp(), w = (uint32_t)tff_range(1, wide ? 640 : 72), h = (uint32_t)tff_range(1, wide ? 90 : 60);
    struct tff_pair p;
    tff_make(&p, w, h, bpp, (uint32_t)tff_range(0, 8));
    tff_clip(&p);
    struct rect r = tff_rect((int32_t)w, (int32_t)h);
    uint32_t rgb = tff_rand() ^ tff_rand() << 16;
    int64_t a = tff_alpha();
    /* A source of the canvas's format, or (one in four) of the other. */
    uint32_t sbpp = tff_range(0, 3) ? bpp : 7 - bpp;
    struct tff_src src = { 0 };
    static const char *const names[] = { "fill_alpha", "blit_alpha", "fill_round_aa", "frame_round_aa",
                                         "round_save+compose", "round_compose(src)", "shadow", "blit_scaled",
                                         "blit_half" };
    switch (op) {
    case 0:
        ui_fill_alpha(&p.ca, r, rgb, a);
        fxr_ui_fill_alpha(&p.cb, r, rgb, a);
        break;
    case 1:
        tff_src_make(&src, (uint32_t)tff_range(1, (int32_t)w + 6), (uint32_t)tff_range(1, (int32_t)h + 6), sbpp);
        ui_blit_alpha(&p.ca, r, &src.s, a);
        fxr_ui_blit_alpha(&p.cb, r, &src.s, a);
        break;
    case 2: {
        int32_t radius = tff_range(-2, 40);
        ui_fill_round_aa(&p.ca, r, radius, rgb, a);
        fxr_ui_fill_round_aa(&p.cb, r, radius, rgb, a);
        break;
    }
    case 3: {
        int32_t radius = tff_range(-2, 40), width = tff_range(0, 7);
        ui_frame_round_aa(&p.ca, r, radius, width, rgb, a);
        fxr_ui_frame_round_aa(&p.cb, r, radius, width, rgb, a);
        break;
    }
    case 4: {
        int32_t radius = tff_range(0, 30), edge = tff_range(0, 4);
        uint32_t border = tff_rand() ^ tff_rand() << 16, paint = tff_rand() ^ tff_rand() << 16;
        bool sa = ui_fx_round_save(&p.ca, r, radius), sb = fxr_ui_fx_round_save(&p.cb, r, radius);
        CHECK(sa == sb);
        /* The window painted square in place (the same on both, through
         * R1's fill: the fill is not under test here). */
        if (tff_range(0, 3)) {
            fxr_ui_fill_alpha(&p.ca, r, paint, 256);
            fxr_ui_fill_alpha(&p.cb, r, paint, 256);
        }
        if (tff_range(0, 4) == 0) {             /* a different rectangle: the save not used */
            r.x++;
        }
        if (tff_range(0, 4) == 0)
            tff_clip(&p);
        ui_fx_round_compose(&p.ca, r, radius, edge, border, 0);
        fxr_ui_fx_round_compose(&p.cb, r, radius, edge, border, 0);
        break;
    }
    case 5: {
        int32_t radius = tff_range(0, 30), edge = tff_range(0, 4);
        uint32_t border = tff_rand() ^ tff_rand() << 16;
        tff_src_make(&src, (uint32_t)tff_range(1, (int32_t)w + 6), (uint32_t)tff_range(1, (int32_t)h + 6), sbpp);
        ui_fx_round_compose(&p.ca, r, radius, edge, border, &src.s);
        fxr_ui_fx_round_compose(&p.cb, r, radius, edge, border, &src.s);
        break;
    }
    case 6: {
        static const struct ui_shadow_style *const st[] = { &ui_shadow_window, &ui_shadow_taskbar,
                                                            &ui_shadow_panel, &ui_shadow_card };
        static const uint32_t sc[] = { 4, 5, 6, 8 };
        struct ui_shadow_style own = { tff_range(-3, 12), tff_range(-1, 20), tff_range(0, 256) };
        const struct ui_shadow_style *s = tff_range(0, 2) ? st[tff_range(0, 3)] : &own;
        uint32_t scale = sc[tff_range(0, 3)];
        int32_t radius = tff_range(-1, 30);
        ui_shadow(&p.ca, r, radius, s, scale);
        fxr_ui_shadow(&p.cb, r, radius, s, scale);
        break;
    }
    case 7: {
        tff_src_make(&src, (uint32_t)tff_range(1, 50), (uint32_t)tff_range(1, 40), sbpp);
        struct rect sr = tff_rect((int32_t)src.s.width, (int32_t)src.s.height);
        ui_blit_scaled(&p.ca, r, &src.s, sr);
        fxr_ui_blit_scaled(&p.cb, r, &src.s, sr);
        break;
    }
    case 8: {
        tff_src_make(&src, (uint32_t)tff_range(1, 80), (uint32_t)tff_range(1, 60), sbpp);
        struct rect sr = tff_rect((int32_t)src.s.width, (int32_t)src.s.height);
        int32_t x = tff_range(-20, (int32_t)w), y = tff_range(-20, (int32_t)h);
        ui_blit_half(&p.ca, x, y, &src.s, sr);
        fxr_ui_blit_half(&p.cb, x, y, &src.s, sr);
        break;
    }
    }
    tff_count(op, names[op], &p);
    free(src.mem);
    tff_free(&p);
}

static void test_ops(void)
{
    for (int op = 0; op <= 8; op++) {
        int wide_cases = op == 6 ? 400 : 60;    /* the shadow: extents past one 256-column chunk */
        for (int i = 0; i < 2000 + wide_cases; i++) {
            if (i % 50 == 0)
                tff_fx_reset(i % 150 == 0 ? 0 : i % 150 == 50 ? 1 : 2);
            tff_case(op, i >= 2000);
        }
        printf("    %s: %d of %d cases identical to R1's loop\n", tff_tally[op].name, tff_tally[op].same,
               tff_tally[op].cases);
        CHECK_EQ(tff_tally[op].same, tff_tally[op].cases);
    }
    tff_fx_reset(0);
}

/* Fixed cases a random walk could miss: the window-sized fill, frame,
 * shadow and compose of the desktop at 100 % and 200 %, with the effects
 * memory in place, at both formats. */
static void test_desktop_sizes(void)
{
    for (uint32_t bpp = 3; bpp <= 4; bpp++)
        for (uint32_t s = 4; s <= 8; s += 4) {
            tff_fx_reset(2);
            struct tff_pair p;
            tff_make(&p, 1100, 700, bpp, 4);
            struct rect win = { 120, 60, 720, 520 }, bar = { 0, 650, 1100, 40 }, cell = { 4, 654, 32, 32 };
            int32_t R = ui_px(14, s);
            ui_shadow(&p.ca, win, R, &ui_shadow_window, s);
            fxr_ui_shadow(&p.cb, win, R, &ui_shadow_window, s);
            ui_fill_alpha(&p.ca, bar, UI_SURFACE_BAR, 225);
            fxr_ui_fill_alpha(&p.cb, bar, UI_SURFACE_BAR, 225);
            ui_frame_round_aa(&p.ca, cell, ui_px(12, s), ui_px(1, s), 0xFFFFFF, 102);
            fxr_ui_frame_round_aa(&p.cb, cell, ui_px(12, s), ui_px(1, s), 0xFFFFFF, 102);
            ui_fill_round_aa(&p.ca, win, R, UI_SURFACE, 256);
            fxr_ui_fill_round_aa(&p.cb, win, R, UI_SURFACE, 256);
            CHECK(ui_fx_round_save(&p.ca, win, R) == fxr_ui_fx_round_save(&p.cb, win, R));
            ui_fx_round_compose(&p.ca, win, R, ui_px(1, s), UI_SURFACE_BAR_EDGE, 0);
            fxr_ui_fx_round_compose(&p.cb, win, R, ui_px(1, s), UI_SURFACE_BAR_EDGE, 0);
            CHECK(memcmp(p.a, p.b, p.bytes) == 0);
            CHECK(tff_fx_same());
            tff_free(&p);
        }
    tff_fx_reset(0);
}

int main(void)
{
    printf("test_ui_fx_fast\n");
    RUN(test_mix_exhaustive);
    RUN(test_ops);
    RUN(test_desktop_sizes);
    return unit_report("test_ui_fx_fast");
}
