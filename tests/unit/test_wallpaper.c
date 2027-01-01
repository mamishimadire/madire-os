/* Unit tests for kernel/display/wallpaper_core.c (the procedural wallpaper
 * and the splash, 1.2 stage 8): the fixed-point roundings and the square
 * root; the wallpaper drawn whole, in pieces and clipped (the same pixels,
 * nothing outside the surface), at 4 and 3 bytes per pixel, and against a
 * plain per-pixel recomputation without the curves' bands; the splash's
 * layout at the five test modes; the scratch the wordmark needs; the dots'
 * colours; the generated data (kernel/logo.c's strokes). The pixel-exact
 * comparison with scripts/make-wallpaper.py is part static's (the host tool
 * tests/splashdump.c). The modules are included directly. 1.6a R1: the
 * Glow (its centre and radius, its stops, its dither, and its pixels equal
 * to scripts/make-wallpaper.py's at 800x600 and 1024x768: build/gen/
 * logo_ref.h, generated, never committed). */
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include "tests/unit/unit.h"
#include "kernel/display/surface_core.c"
#include "kernel/display/coverage_core.c"
#include "kernel/display/wallpaper_core.c"
#include "logo_ref.h"                       /* generated: build/gen/ (make-wallpaper.py --logo-ref) */

#define GUARD 0xA5
#define PAD   64

static void test_rounding(void)
{
    CHECK_EQ(wp_fx(1, 3), 85);                  /* 85.33 */
    CHECK_EQ(wp_fx(1, 2), 128);
    CHECK_EQ(wp_fx(-1, 2), (uint64_t)-128);
    CHECK_EQ(wp_fx(3, 512), 2);                 /* 1.5: away from zero */
    CHECK_EQ(wp_fx(-3, 512), (uint64_t)-2);
    CHECK_EQ(wp_mul(3, 128), 2);                /* 1.5 */
    CHECK_EQ(wp_mul(-3, 128), (uint64_t)-2);
    CHECK_EQ(wp_mul(1, 128), 1);                /* 0.5 */
    CHECK_EQ(wp_mul(-1, 128), (uint64_t)-1);
    CHECK_EQ(wp_mul(256, 256), 256);
    CHECK_EQ(wp_div(1, 2), 128);
    CHECK_EQ(wp_div(-1, 2), (uint64_t)-128);
    CHECK_EQ(wp_div(1, 3), 85);
    CHECK_EQ(wp_div(2, 3), 171);                /* 170.67 */
    CHECK_EQ(wp_div(1, -512), (uint64_t)-1);    /* -0.5: away from zero */
    CHECK_EQ(wp_byte(0x180), 2);                /* 1.5: to even */
    CHECK_EQ(wp_byte(0x280), 2);                /* 2.5: to even */
    CHECK_EQ(wp_byte(0x281), 3);
    CHECK_EQ(wp_byte(0x17F), 1);
    CHECK_EQ(wp_byte(-5), 0);
    CHECK_EQ(wp_byte(300 << 8), 255);
}

static void test_isqrt(void)
{
    int ok = 1;
    for (uint64_t n = 0; n < 200000; n++) {
        uint64_t r = wp_isqrt(n);
        if (r * r > n || (r + 1) * (r + 1) <= n)
            ok = 0;
    }
    CHECK(ok);
    CHECK_EQ(wp_isqrt(0xFFFFFFFE00000001ull), 0xFFFFFFFFull);   /* (2^32 - 1)^2 */
    CHECK_EQ(wp_isqrt(0xFFFFFFFFFFFFFFFFull), 0xFFFFFFFFull);
    CHECK_EQ(wp_isqrt(1ull << 62), 1ull << 31);
    CHECK_EQ(wp_isqrt((1ull << 62) - 1), (1ull << 31) - 1);
}

#define WW 200
#define WH 150

struct buf {
    uint8_t mem[PAD + WW * WH * 4 + PAD];
    struct surface s;
};

static void buf_init(struct buf *b, uint32_t w, uint32_t h, uint32_t bpp)
{
    memset(b->mem, GUARD, sizeof(b->mem));
    surface_init(&b->s, b->mem + PAD, w, h, w * bpp, bpp);
}

static bool guards_ok(const struct buf *b)
{
    for (uint32_t i = 0; i < PAD; i++)
        if (b->mem[i] != GUARD || b->mem[sizeof(b->mem) - 1 - i] != GUARD)
            return false;
    return true;
}

static bool same_rgb(const struct surface *a, const struct surface *b)
{
    for (uint32_t y = 0; y < a->height; y++)
        for (uint32_t x = 0; x < a->width; x++)
            if (surface_get(a, x, y) != surface_get(b, x, y))
                return false;
    return true;
}

/* The wallpaper's pixel recomputed plainly: every curve tested at every
 * pixel (no bands), as scripts/make-wallpaper.py does. */
static uint32_t plain_pixel(const struct wallpaper *wp, int64_t x, int64_t y)
{
    struct wp_rgb c = mix(wp->deep, wp->low, wp_fx(y, (int64_t)wp->height - 1));
    int64_t dx = x - wp->ccx, dy = y - wp->ccy;
    int64_t w = ONE - wp_div(dx * dx, wp->rx * wp->rx) - wp_div(dy * dy, wp->ry * wp->ry);
    if (w > 0)
        c = mix(c, wp->base, wp_mul(w, w));
    int64_t px = (x << FB) + HALF, py = (y << FB) + HALF;
    for (int i = 0; i < WP_CURVES; i++) {
        int64_t ex = px - wp->cx[i], ey = py - wp->cy[i];
        int64_t d = abs64((int64_t)wp_isqrt((uint64_t)(ex * ex + ey * ey)) - wp->r[i]);
        if (d >= wp->halo_w)
            continue;
        int64_t t = wp->halo_w - d;
        c = mix(c, wp->glow, wp_mul(wp_fx(30, 100), t * t / wp->halo_w * ONE / wp->halo_w));
        int64_t cov = wp->core_r + HALF - d;
        if (cov > 0)
            c = mix(c, wp->light, wp_mul(wp_fx(70, 100), cov < ONE ? cov : ONE));
    }
    return (uint32_t)wp_byte(c.c[0]) << 16 | (uint32_t)wp_byte(c.c[1]) << 8 | wp_byte(c.c[2]);
}

static void test_wallpaper(void)
{
    static struct buf whole, pieces, three;
    struct wallpaper wp;
    wallpaper_setup(&wp, WW, WH, 4);
    buf_init(&whole, WW, WH, 4);
    wallpaper_render(&whole.s, &wp, (struct rect){ 0, 0, WW, WH });
    CHECK(guards_ok(&whole));

    /* Every pixel as the plain loop gives it: the bands drop nothing. */
    int ok = 1, glow = 0;
    for (int64_t y = 0; y < WH; y++)
        for (int64_t x = 0; x < WW; x++) {
            uint32_t want = plain_pixel(&wp, x, y);
            if (surface_get(&whole.s, (uint32_t)x, (uint32_t)y) != want)
                ok = 0;
            if ((want & 0xFF) > 0x80)           /* a curve's light core */
                glow++;
        }
    CHECK(ok);
    CHECK(glow > 0);

    /* In four pieces, two of them partly outside: the same pixels. */
    buf_init(&pieces, WW, WH, 4);
    wallpaper_render(&pieces.s, &wp, (struct rect){ -20, -10, 120, 90 });
    wallpaper_render(&pieces.s, &wp, (struct rect){ 100, 0, 150, 80 });
    wallpaper_render(&pieces.s, &wp, (struct rect){ 0, 80, 100, 70 });
    wallpaper_render(&pieces.s, &wp, (struct rect){ 100, 80, 500, 500 });
    CHECK(same_rgb(&whole.s, &pieces.s));
    CHECK(guards_ok(&pieces));

    /* At 3 bytes per pixel: the same colours. */
    buf_init(&three, WW, WH, 3);
    wallpaper_render(&three.s, &wp, (struct rect){ 0, 0, WW, WH });
    CHECK(same_rgb(&whole.s, &three.s));
    CHECK(guards_ok(&three));
}

static void test_curves(void)
{
    /* Each circle passes within a pixel of its two edge points. */
    static const uint32_t sizes[3][2] = { { 800, 600 }, { 1024, 768 }, { 2560, 1440 } };
    for (int k = 0; k < 3; k++) {
        struct wallpaper wp;
        wallpaper_setup(&wp, sizes[k][0], sizes[k][1], 4);
        for (int i = 0; i < WP_CURVES; i++) {
            int64_t cx = wp.cx[i] >> FB, cy = wp.cy[i] >> FB, r = wp.r[i] >> FB;
            int64_t yl = (int64_t)sizes[k][1] * curves[i][1] / 1000, yr = (int64_t)sizes[k][1] * curves[i][2] / 1000;
            int64_t dl = (int64_t)wp_isqrt((uint64_t)(cx * cx + (cy - yl) * (cy - yl))) - r;
            int64_t w = sizes[k][0];
            int64_t dr = (int64_t)wp_isqrt((uint64_t)((cx - w) * (cx - w) + (cy - yr) * (cy - yr))) - r;
            CHECK(dl >= -1 && dl <= 1);
            CHECK(dr >= -1 && dr <= 1);
            CHECK(cx > w && cy > (int64_t)sizes[k][1]);   /* the centre below and right of the screen */
        }
    }
}

static void test_layout(void)
{
    static const uint32_t modes[5][5] = {          /* w, h, scale, cell w, cell h */
        { 800, 600, 4, 8, 16 }, { 1024, 768, 4, 8, 16 }, { 1280, 1024, 5, 10, 20 },
        { 1920, 1080, 6, 12, 24 }, { 2560, 1440, 8, 16, 32 },
    };
    for (int i = 0; i < 5; i++) {
        struct splash_layout l;
        uint32_t w = modes[i][0], h = modes[i][1];
        CHECK(splash_layout(&l, w, h, modes[i][2], modes[i][3], modes[i][4]));
        CHECK(l.text_x > 0 && l.text_x + (int32_t)(17 * modes[i][3]) < (int32_t)w);
        CHECK(l.text_y > 0 && l.text_y + (int32_t)modes[i][4] < (int32_t)h);
        struct rect b = l.dots_box;
        CHECK(b.x > l.text_x + (int32_t)(17 * modes[i][3]) - 1);  /* right of the text */
        CHECK(b.x >= 0 && b.y >= 0 && b.x + b.w <= (int32_t)w && b.y + b.h <= (int32_t)h);
        for (int d = 0; d < SPLASH_DOTS; d++) {
            CHECK(((l.dot_x[d] - l.rd) >> FB) >= b.x && ((l.dot_x[d] + l.rd) >> FB) < b.x + b.w);
            CHECK(((l.dot_y - l.rd) >> FB) >= b.y && ((l.dot_y + l.rd) >> FB) < b.y + b.h);
        }
        CHECK(l.loy >= 0 && l.title_y > l.loy && (l.title_y >> FB) < l.text_y);
        CHECK(splash_scratch_entries(&l, w, h) > 0);
        /* 1.2 stage 10: the ready line centred; its box covers the text
         * line, the dots' box and the ready line, below the wordmark. */
        /* 1.6 stage 2 (plan C2 row s6, T4 by hand): the ready line
         * "Press Ctrl+Alt+T to open the Console" is 36 characters (was 33). */
        int32_t rw = (int32_t)(36 * modes[i][3]), cw17 = (int32_t)(17 * modes[i][3]);
        struct rect r = l.ready_box;
        CHECK_EQ(l.ready_x, ((int32_t)w - rw) / 2);
        CHECK(r.x <= l.text_x && r.x <= l.ready_x && r.x + r.w >= b.x + b.w && r.x + r.w >= l.ready_x + rw);
        CHECK(r.x + r.w >= l.text_x + cw17);
        CHECK(r.y <= l.text_y && r.y <= b.y && r.y + r.h >= b.y + b.h &&
              r.y + r.h >= l.text_y + (int32_t)modes[i][4]);
        CHECK(r.y > ((l.title_y + wp_mul(wp_fx(14, 1), l.ts)) >> FB) && r.x >= 0 && r.x + r.w <= (int32_t)w &&
              r.y + r.h <= (int32_t)h);
    }
    struct splash_layout l;
    CHECK(!splash_layout(&l, 300, 200, 4, 8, 16));             /* too small */
}

/* A font whose every glyph has only its top-left pixel set. */
static uint8_t corner_bits[256 * 16];
static const struct font corner = { 8, 16, 1, corner_bits };

static void test_draw(void)
{
    enum { SW = 800, SH = 600 };
    uint8_t *mem = malloc((size_t)SW * SH * 4 + 2 * PAD);
    struct surface s;
    struct splash_layout l;
    struct wallpaper wp;
    for (int c = 0; c < 256; c++)
        corner_bits[c * 16] = 0x80;
    memset(mem, GUARD, (size_t)SW * SH * 4 + 2 * PAD);
    surface_init(&s, mem + PAD, SW, SH, SW * 4, 4);
    wallpaper_setup(&wp, SW, SH, 4);
    wallpaper_render(&s, &wp, (struct rect){ 0, 0, SW, SH });
    CHECK(splash_layout(&l, SW, SH, 4, 8, 16));
    size_t n = splash_scratch_entries(&l, SW, SH);
    uint16_t *scratch = malloc(n * sizeof(uint16_t));
    CHECK(!splash_draw(&s, &l, &corner, scratch, n - 1));        /* too small: some glyph skipped */
    wallpaper_render(&s, &wp, (struct rect){ 0, 0, SW, SH });
    CHECK(splash_draw(&s, &l, &corner, scratch, n));

    /* The text line: each character's top-left pixel in text.muted. */
    int ok = 1;
    for (uint32_t i = 0; i < 17; i++)
        if (surface_get(&s, (uint32_t)l.text_x + i * 8, (uint32_t)l.text_y) != WP_TEXT_MUTED)
            ok = 0;
    CHECK(ok);

    /* The logo's left foot: deep blue, fully covered. */
    uint32_t foot = surface_get(&s, (uint32_t)((l.lox + 59 * l.ls) >> FB),
                                (uint32_t)((l.loy + wp_mul(wp_fx(123 * 20, 23), l.ls)) >> FB));
    CHECK((foot & 0xFF) > (foot >> 16 & 0xFF));             /* blue over red */

    /* The dots: lit ones in text, the others in surface.active (their
     * centres are fully covered). */
    for (uint32_t phase = 0; phase <= SPLASH_DOTS; phase++) {
        splash_draw_dots(&s, &l, phase);
        for (uint32_t d = 0; d < SPLASH_DOTS; d++)
            CHECK_EQ(surface_get(&s, (uint32_t)(l.dot_x[d] >> FB), (uint32_t)(l.dot_y >> FB)),
                     d < phase ? WP_TEXT : WP_SURFACE_ACTIVE);
    }

    /* 1.2 stage 10, the ready state: inside its box only the wallpaper and
     * the ready line's pixels (each character's top-left one in
     * text.muted); the text line and the dots are gone. */
    uint8_t *wmem = malloc((size_t)SW * SH * 4);
    struct surface wall;
    surface_init(&wall, wmem, SW, SH, SW * 4, 4);
    wallpaper_render(&wall, &wp, (struct rect){ 0, 0, SW, SH });
    splash_draw_ready(&s, &l, &corner, &wp);
    struct rect rb = l.ready_box;
    int same = 1;
    for (int32_t y = rb.y; y < rb.y + rb.h; y++)
        for (int32_t x = rb.x; x < rb.x + rb.w; x++) {
            int glyph = y == l.text_y && x >= l.ready_x && x < l.ready_x + 36 * 8 && (x - l.ready_x) % 8 == 0;    /* 36 characters (1.6 S2) */
            if (surface_get(&s, (uint32_t)x, (uint32_t)y) !=
                (glyph ? WP_TEXT_MUTED : surface_get(&wall, (uint32_t)x, (uint32_t)y)))
                same = 0;
        }
    CHECK(same);
    free(wmem);
    int guards = 1;
    for (uint32_t i = 0; i < PAD; i++)
        if (mem[i] != GUARD || mem[(size_t)SW * SH * 4 + 2 * PAD - 1 - i] != GUARD)
            guards = 0;
    CHECK(guards);
    free(scratch);
    free(mem);
}

static void test_generated(void)
{
    /* kernel/logo.c's strokes (the copy splash_data.h holds). */
    static const int32_t logo[4][4] = {
        { 95, 57, 139, 169 }, { 182, 23, 229, 122 }, { 59, 123, 95, 57 }, { 139, 169, 182, 23 },
    };
    CHECK(memcmp(splash_logo_strokes, logo, sizeof(logo)) == 0);
    CHECK_EQ(SPLASH_LOGO_RX, 20);
    CHECK_EQ(SPLASH_LOGO_RY, 23);
    /* "MADIRE OS": nine glyphs, their advances in 1/256 units. */
    static const int16_t adv[9] = { 12, 10, 11, 0, 9, 9, 6, 14, 10 };
    CHECK_EQ(sizeof(splash_wm_glyphs) / sizeof(splash_wm_glyphs[0]), 9);
    int ok = 1;
    for (int i = 0; i < 9; i++)
        if (splash_wm_glyphs[i].advance != adv[i] * 256)
            ok = 0;
    CHECK(ok);
    CHECK_EQ(splash_wm_glyphs[6].polys, 0);                 /* the space */
}

/* 1.6a R1: the Glow. Its centre (0.7 W, 0.3 H) and radius (to the corner
 * (0, H)): at 800x600 (560, 180) and 700 px exactly. At the far corner the
 * outer stop: there t > 205/256 and the dither (at most 120/256 of a
 * level) leaves #0B1220 whole. Next to the centre the inner stop's colour
 * moved by at most one level. In a 4 x 4 block of the gradient each pixel
 * equals the rule with its Bayer entry, and the pattern differs from the
 * same block with no dither. Whole, at two sizes, equal to make-wallpaper.py. */
static void test_glow(void)
{
    struct wallpaper wp;
    wallpaper_setup_glow(&wp, 800, 600, 4);
    CHECK_EQ(wp.style, WP_STYLE_GLOW);
    CHECK_EQ(wp.gx, 560 * 256);
    CHECK_EQ(wp.gy, 180 * 256);
    CHECK_EQ(wp.gr, 700 * 256);
    uint8_t *pix = malloc(1024 * 768 * 4);
    struct surface s;
    CHECK(surface_init(&s, pix, 800, 600, 800 * 4, 4));
    wallpaper_render(&s, &wp, (struct rect){ 0, 0, 800, 600 });
    CHECK_EQ(surface_get(&s, 0, 599), 0x0B1220u);
    uint32_t c = surface_get(&s, 560, 180);
    int near = 1;
    for (int sh = 0; sh <= 16; sh += 8) {
        int d = (int)(c >> sh & 0xFF) - (int)(0x16406Eu >> sh & 0xFF);
        near &= d >= -1 && d <= 1;
    }
    CHECK(near);
    /* A 4 x 4 block at (200, 300): the rule here, with and without the
     * dither. */
    int rule = 0, dithered = 0;
    struct wp_rgb c0 = rgb(0x16406E), c1 = rgb(0x0F2A4A), c2 = rgb(0x0B1220);
    static const int bayer[4][4] = { { 0, 8, 2, 10 }, { 12, 4, 14, 6 }, { 3, 11, 1, 9 }, { 15, 7, 13, 5 } };
    for (int64_t y = 300; y < 304; y++)
        for (int64_t x = 200; x < 204; x++) {
            int64_t ex = (x << 8) + 128 - wp.gx, ey = (y << 8) + 128 - wp.gy;
            int64_t t = wp_div((int64_t)wp_isqrt((uint64_t)(ex * ex + ey * ey)), wp.gr);
            struct wp_rgb g = t <= 97 ? mix(c0, c1, wp_div(t, 97)) : t <= 205 ? mix(c1, c2, wp_div(t - 97, 108)) : c2;
            int64_t d = (2 * bayer[y & 3][x & 3] - 15) * 8;
            uint32_t want = (uint32_t)wp_byte(g.c[0] + d) << 16 | (uint32_t)wp_byte(g.c[1] + d) << 8 | wp_byte(g.c[2] + d);
            uint32_t flat = (uint32_t)wp_byte(g.c[0]) << 16 | (uint32_t)wp_byte(g.c[1]) << 8 | wp_byte(g.c[2]);
            uint32_t v = surface_get(&s, (uint32_t)x, (uint32_t)y);
            rule += v == want;
            dithered += v != flat;
        }
    CHECK_EQ(rule, 16);
    CHECK(dithered > 0);
    for (size_t k = 0; k < sizeof(glow_ref) / sizeof(glow_ref[0]); k++) {
        uint32_t w = glow_ref[k].w, h = glow_ref[k].h;
        CHECK(surface_init(&s, pix, w, h, w * 4, 4));
        wallpaper_setup_glow(&wp, w, h, 4);
        wallpaper_render(&s, &wp, (struct rect){ 0, 0, (int32_t)w, (int32_t)h });
        uint64_t fnv = 0xCBF29CE484222325ull;
        for (uint32_t y = 0; y < h; y++)
            for (uint32_t x = 0; x < w; x++) {
                uint32_t v = surface_get(&s, x, y);
                fnv = (fnv ^ (v >> 16 & 0xFF)) * 0x100000001B3ull;
                fnv = (fnv ^ (v >> 8 & 0xFF)) * 0x100000001B3ull;
                fnv = (fnv ^ (v & 0xFF)) * 0x100000001B3ull;
            }
        CHECK_EQ(fnv, glow_ref[k].fnv);
    }
    free(pix);
}

/* 1.6a S4b: the Glow in Light: a setup is Dark until the desktop sets
 * light_theme; then the far corner is the Light outer stop whole, the
 * centre the inner one within a level. */
static void test_glow_light(void)
{
    struct wallpaper wp;
    wallpaper_setup_glow(&wp, 800, 600, 4);
    CHECK(!wp.light_theme);
    wp.light_theme = true;
    uint8_t *pix = malloc(800 * 600 * 4);
    struct surface s;
    CHECK(surface_init(&s, pix, 800, 600, 800 * 4, 4));
    wallpaper_render(&s, &wp, (struct rect){ 0, 0, 800, 600 });
    CHECK_EQ(surface_get(&s, 0, 599), 0xBDD0E8u);
    uint32_t c = surface_get(&s, 560, 180);
    for (int sh = 0; sh <= 16; sh += 8) {
        int d = (int)(c >> sh & 0xFF) - (int)(0xF6FAFFu >> sh & 0xFF);
        CHECK(d >= -1 && d <= 1);
    }
    wallpaper_setup_glow(&wp, 800, 600, 4);
    CHECK(!wp.light_theme);                 /* a setup gives Dark again */
    free(pix);
}

/* 1.6a S4c-2: the eight background colours: each fills only the area asked
 * for with its theme's one colour; a setup gives the picture again; a
 * number out of the list gives the first colour. */
static void test_solids(void)
{
    static const uint32_t want[2][WP_SOLIDS] = {
        { 0x0B1220, 0x16406E, 0x0F4440, 0x3D3222, 0x4A2A20, 0x4A1F32, 0x3B1F4A, 0x2B3442 },
        { 0xC6D3E8, 0xCFE0F4, 0xCFE6DF, 0xEFE6D6, 0xF3DDD3, 0xF3DAE2, 0xE6DAF0, 0xE2E6EC },
    };
    struct wallpaper wp;
    uint8_t *pix = malloc(64 * 48 * 4);
    struct surface s;
    CHECK(surface_init(&s, pix, 64, 48, 64 * 4, 4));
    wallpaper_setup_glow(&wp, 64, 48, 4);
    CHECK_EQ(wp.solid, 0);
    for (int light = 0; light < 2; light++)
        for (uint8_t k = 1; k <= WP_SOLIDS; k++) {
            CHECK_EQ(wallpaper_solid_rgb(light == 1, k), want[light][k - 1]);
            memset(pix, 0, 64 * 48 * 4);
            wp.light_theme = light == 1;
            wp.solid = k;
            wallpaper_render(&s, &wp, (struct rect){ 5, 6, 20, 10 });
            int in = 0, out = 0;
            for (uint32_t y = 0; y < 48; y++)
                for (uint32_t x = 0; x < 64; x++) {
                    bool inside = x >= 5 && x < 25 && y >= 6 && y < 16;
                    uint32_t v = surface_get(&s, x, y);
                    in += inside && v == want[light][k - 1];
                    out += !inside && v != 0;
                }
            CHECK_EQ(in, 200);
            CHECK_EQ(out, 0);
        }
    CHECK_EQ(wallpaper_solid_rgb(false, 0), want[0][0]);
    CHECK_EQ(wallpaper_solid_rgb(true, WP_SOLIDS + 1), want[1][0]);
    wallpaper_setup_glow(&wp, 64, 48, 4);
    CHECK_EQ(wp.solid, 0);
    free(pix);
}

/* 1.6a S4b: the smooth faint logo. Against the stepped one on the same
 * ground: exactly the same pixels are touched (the shape and outline);
 * every smooth colour lies between the first and the last of the six; at
 * the middle of each step it is that step's own colour within one level;
 * and along a row no two neighbours differ by more than a few levels,
 * where the stepped one jumps. */
static void test_logo_smooth(void)
{
    enum { LW = 640, LH = 480 };
    uint8_t *a = calloc(LW * LH, 4), *b = calloc(LW * LH, 4);
    struct surface st, sm;
    struct rect all = { 0, 0, LW, LH };
    CHECK(surface_init(&st, a, LW, LH, LW * 4, 4) && surface_init(&sm, b, LW, LH, LW * 4, 4));
    int64_t ls = 2 * ONE, lox = 20 * ONE, loy = 10 * ONE;
    int all_mids = 0;
    for (uint32_t y = 0; y < LH; y++)
        for (uint32_t x = 0; x < LW; x++) {
            surface_put(&st, x, y, 0x00FF00u);
            surface_put(&sm, x, y, 0x00FF00u);
        }
    wp_logo_paint(&st, all, lox, loy, ls, ONE);
    wp_logo_paint_smooth(&sm, all, lox, loy, ls, ONE);
    int shape = 0, touched = 0, changed = 0;
    for (uint32_t y = 0; y < LH; y++)
        for (uint32_t x = 0; x < LW; x++) {
            bool p = surface_get(&st, x, y) != 0x00FF00u, q = surface_get(&sm, x, y) != 0x00FF00u;
            shape += p != q;
            touched += p;
            changed += surface_get(&st, x, y) != surface_get(&sm, x, y);
        }
    CHECK_EQ(shape, 0);
    CHECK(touched > 10000);
    CHECK(changed > 1000);
    for (int k = 0; k < 4; k++) {
        int32_t lo, hi;
        wp_logo_span(k, &lo, &hi);
        int64_t x0 = wp_mul((int64_t)lo << FB, ls) + lox, x1 = wp_mul((int64_t)(hi + 1) << FB, ls) + lox;
        int jump = 0, sjump = 0, far = 0, mids = 0;
        for (int64_t x = x0 >> FB; x < x1 >> FB; x++) {
            struct wp_rgb p = wp_logo_smooth(k, x, lox, ls), q = wp_logo_smooth(k, x + 1, lox, ls);
            struct wp_rgb sp = rgb(wp_logo_rgb(wp_logo_step(k, x, lox, ls)));
            struct wp_rgb sq = rgb(wp_logo_rgb(wp_logo_step(k, x + 1, lox, ls)));
            for (int c = 0; c < 3; c++) {
                int64_t d = q.c[c] - p.c[c], e = sq.c[c] - sp.c[c];
                jump = (d < 0 ? -d : d) > jump ? (int)(d < 0 ? -d : d) : jump;
                sjump = (e < 0 ? -e : e) > sjump ? (int)(e < 0 ? -e : e) : sjump;
            }
            /* u's place inside its step, 24.8: near the middle the step's own colour. */
            int64_t u = wp_div((x << FB) + HALF - lox, ls);
            int64_t pos = (u - ((int64_t)lo << FB)) * 6 / ((int64_t)hi - lo + 1);
            if (pos >= 0 && pos < 6 * ONE && (pos & 255) >= 126 && (pos & 255) <= 130) {
                mids++;
                for (int c = 0; c < 3; c++)
                    far += p.c[c] - sp.c[c] > ONE || sp.c[c] - p.c[c] > ONE;
            }
        }
        CHECK(sjump > 8 * ONE);             /* the stepped logo jumps by more than 8 levels */
        CHECK(jump < sjump / 4);            /* the smooth one never by a quarter of that */
        CHECK_EQ(far, 0);
        all_mids += mids;
        printf("    stroke %d: the largest step between columns %d/256 stepped, %d/256 smooth; %d middles\n", k, sjump,
               jump, mids);
        struct wp_rgb first = wp_logo_smooth(k, (x0 >> FB) - 50, lox, ls), last = wp_logo_smooth(k, (x1 >> FB) + 50, lox, ls);
        for (int c = 0; c < 3; c++) {
            CHECK_EQ((uint64_t)first.c[c], (uint64_t)rgb(wp_logo_rgb(0)).c[c]);
            CHECK_EQ((uint64_t)last.c[c], (uint64_t)rgb(wp_logo_rgb(5)).c[c]);
        }
    }
    CHECK(all_mids > 0);
    free(a);
    free(b);
}

int main(void)
{
    RUN(test_rounding);
    RUN(test_isqrt);
    RUN(test_wallpaper);
    RUN(test_curves);
    RUN(test_layout);
    RUN(test_draw);
    RUN(test_generated);
    RUN(test_glow);
    RUN(test_glow_light);
    RUN(test_solids);
    RUN(test_logo_smooth);
    return unit_report("wallpaper");
}
