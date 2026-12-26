/* Unit tests for kernel/display/ui_frost.c (1.6a R4-2; docs/plans/1.6.md,
 * R-11 and R-15): the wallpaper's frosted copy and windows seen through it.
 *   1. The copy against a direct reference written here from ui_frost.h's
 *      rules (tfr_ref: each cell's mean, each box pass's 11 cells summed
 *      one by one, the saturation, each pixel's bilinear mix worked out on
 *      its own): every pixel of every row, at cell sizes 4, 5, 6 and 8, at
 *      800x600, 1024x768, 1366x768 and odd sizes (edge cells of fewer
 *      pixels, a screen one cell wide or high), from 4- and 3-byte
 *      wallpapers.
 *   2. Any span: a row's span [x0, x1) gives the full row's pixels there.
 *   3. The size guard: one byte short (and an empty wall, a bad cell size,
 *      a 2-byte wall) refuses, writes nothing to the memory, and leaves
 *      the copy and its backdrop empty; the bytes a copy needs, and no
 *      byte after them written.
 *   4. Windows over the copy (ui_window_see_through_bd and
 *      ui_window_draw_fx_see_bd, at Subtle, Medium and Strong): each pixel
 *      of the window's background is ui_mix of the reference copy's pixel
 *      at the strength; the one-pass compose equals ui_window_draw_fx and
 *      then the see-through; the wallpaper calls equal the backdrop calls
 *      with ui_backdrop_plain at UI_WINDOW_SEE_A. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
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
#include "kernel/display/ui_frost.c"

/* ui_font.c's bitmap fonts, stand-ins (never drawn here). */
static const uint8_t tfr_font_bits[1];
const struct font font_8x16 = { 8, 16, 1, tfr_font_bits }, font_8x16_bold = { 8, 16, 1, tfr_font_bits };
const struct font font_10x20 = { 10, 20, 2, tfr_font_bits }, font_10x20_bold = { 10, 20, 2, tfr_font_bits };
const struct font font_12x24 = { 12, 24, 2, tfr_font_bits }, font_12x24_bold = { 12, 24, 2, tfr_font_bits };
const struct font font_16x32 = { 16, 32, 2, tfr_font_bits }, font_16x32_bold = { 16, 32, 2, tfr_font_bits };

static uint32_t tfr_seed = 0xF205u;
static int tfr_nsizes, tfr_nrows, tfr_nspans, tfr_nedge, tfr_nsat_hi, tfr_nsat_lo, tfr_nwin;

static uint32_t tfr_rnd(void)
{
    tfr_seed ^= tfr_seed << 13;
    tfr_seed ^= tfr_seed >> 17;
    tfr_seed ^= tfr_seed << 5;
    return tfr_seed;
}

static int32_t tfr_in(int32_t lo, int32_t hi)      /* lo..hi inclusive */
{
    return lo + (int32_t)(tfr_rnd() % (uint32_t)(hi - lo + 1));
}

/* A wallpaper: smooth colour bands, a bright saturated blob (the
 * saturation clamps at 255 and 0 there) and noise, at bpp bytes a pixel
 * (a 4-byte pixel's fourth byte noise). */
static uint8_t *tfr_wall(struct surface *s, uint32_t w, uint32_t h, uint32_t bpp)
{
    uint32_t pitch = w * bpp + 4;
    uint8_t *p = malloc((size_t)pitch * h);
    for (uint32_t y = 0; y < h; y++)
        for (uint32_t x = 0; x < w; x++) {
            uint8_t *q = p + (size_t)y * pitch + (size_t)x * bpp;
            int32_t dx = (int32_t)x - (int32_t)w / 3, dy = (int32_t)y - (int32_t)h / 2;
            bool blob = dx * dx + dy * dy < (int32_t)(w * w / 25);
            uint32_t n = tfr_rnd();
            q[0] = blob ? (uint8_t)(230 + n % 26) : (uint8_t)(x * 255 / w ^ (n & 7));
            q[1] = blob ? (uint8_t)(n >> 8 & 15) : (uint8_t)(y * 255 / h ^ (n >> 3 & 7));
            q[2] = blob ? (uint8_t)(40 + (n >> 16 & 31)) : (uint8_t)((x + y) * 3 ^ (n >> 6 & 15));
            if (bpp == 4)
                q[3] = (uint8_t)(n >> 24);
        }
    s->pixels = p;
    s->width = w;
    s->height = h;
    s->pitch = pitch;
    s->bytes_per_pixel = bpp;
    return p;
}

/* ---- The reference: ui_frost.h's rules, written out directly ---- */

struct tfr_ref {
    int32_t w, h, s, cw, ch;
    int32_t *c;                         /* cw x ch x 3: red, green, blue */
};

static int32_t tfr_clamp(int32_t v, int32_t lo, int32_t hi)
{
    return v < lo ? lo : v > hi ? hi : v;
}

static void tfr_build(struct tfr_ref *r, const struct surface *wall, int32_t s)
{
    int32_t w = (int32_t)wall->width, h = (int32_t)wall->height;
    r->w = w;
    r->h = h;
    r->s = s;
    r->cw = (w + s - 1) / s;
    r->ch = (h + s - 1) / s;
    r->c = malloc(sizeof(int32_t) * 3 * (size_t)r->cw * (size_t)r->ch);
    int32_t *t = malloc(sizeof(int32_t) * 3 * (size_t)(r->cw > r->ch ? r->cw : r->ch));
    for (int32_t cy = 0; cy < r->ch; cy++)
        for (int32_t cx = 0; cx < r->cw; cx++) {
            int32_t sum[3] = { 0, 0, 0 }, n = 0;
            for (int32_t y = cy * s; y < cy * s + s && y < h; y++)
                for (int32_t x = cx * s; x < cx * s + s && x < w; x++) {
                    const uint8_t *p = wall->pixels + (size_t)y * wall->pitch + (size_t)x * wall->bytes_per_pixel;
                    sum[0] += p[2];
                    sum[1] += p[1];
                    sum[2] += p[0];
                    n++;
                }
            for (int k = 0; k < 3; k++)
                r->c[((size_t)cy * r->cw + cx) * 3 + k] = (sum[k] + n / 2) / n;
        }
    for (int pass = 0; pass < 3; pass++)
        for (int dir = 0; dir < 2; dir++) {
            int32_t lines = dir ? r->cw : r->ch, n = dir ? r->ch : r->cw;
            for (int32_t l = 0; l < lines; l++) {
#define TFR_AT(i) (dir ? ((size_t)(i) * r->cw + l) : ((size_t)l * r->cw + (i)))
                for (int32_t i = 0; i < n; i++)
                    for (int k = 0; k < 3; k++)
                        t[i * 3 + k] = r->c[TFR_AT(i) * 3 + k];
                for (int32_t i = 0; i < n; i++)
                    for (int k = 0; k < 3; k++) {
                        int32_t sum = 0;
                        for (int32_t j = i - 5; j <= i + 5; j++)
                            sum += t[tfr_clamp(j, 0, n - 1) * 3 + k];
                        r->c[TFR_AT(i) * 3 + k] = (sum + 5) / 11;
                    }
#undef TFR_AT
            }
        }
    for (size_t i = 0; i < (size_t)r->cw * r->ch; i++) {
        int32_t *v = r->c + i * 3;
        int64_t lum = 213 * (int64_t)v[0] + 715 * (int64_t)v[1] + 72 * (int64_t)v[2];
        for (int k = 0; k < 3; k++) {
            int64_t num = 1000 * (int64_t)v[k] * 1400 - 400 * lum + 500000;
            int64_t q = num < 0 ? -1 : num / 1000000;
            tfr_nsat_lo += q < 0;
            tfr_nsat_hi += q > 255;
            v[k] = q < 0 ? 0 : q > 255 ? 255 : (int32_t)q;
        }
    }
    free(t);
}

/* Pixel x's cell and weight along an axis of n cells (ui_frost.h, 4). */
static void tfr_axis(int32_t x, int32_t s, int32_t n, int32_t *i, int32_t *f)
{
    int32_t num = 2 * x + 1 - s;
    *i = 0;
    *f = 0;
    if (num <= 0)
        return;
    *i = num / (2 * s);
    *f = (num - 2 * s * *i) * 256 / (2 * s);
    if (*i >= n - 1) {
        *i = n - 1;
        *f = 0;
    }
}

static uint32_t tfr_pixel(const struct tfr_ref *r, int32_t x, int32_t y)
{
    int32_t i, fy, j, fx;
    tfr_axis(y, r->s, r->ch, &i, &fy);
    tfr_axis(x, r->s, r->cw, &j, &fx);
    int32_t i2 = i + 1 < r->ch ? i + 1 : i, j2 = j + 1 < r->cw ? j + 1 : j;
    uint32_t out = 0;
    for (int k = 0; k < 3; k++) {
        int32_t a = r->c[((size_t)i * r->cw + j) * 3 + k] * (256 - fy) + r->c[((size_t)i2 * r->cw + j) * 3 + k] * fy;
        int32_t b = r->c[((size_t)i * r->cw + j2) * 3 + k] * (256 - fy) + r->c[((size_t)i2 * r->cw + j2) * 3 + k] * fy;
        out |= (uint32_t)((a * (256 - fx) + b * fx + 32768) >> 16) << (16 - 8 * k);
    }
    return out;
}

static uint32_t tfr_get(const uint8_t *p)
{
    return (uint32_t)p[2] << 16 | (uint32_t)p[1] << 8 | p[0];
}

/* ---- 1 and 2: the copy, row by row and span by span ---- */

static void tfr_case(uint32_t w, uint32_t h, uint32_t s, uint32_t bpp)
{
    struct surface wall;
    uint8_t *wp = tfr_wall(&wall, w, h, bpp);
    uint64_t need = ui_frost_bytes(w, h, s);
    CHECK(need > 0);
    uint8_t *mem = malloc((size_t)need + 64);
    memset(mem + need, 0xA5, 64);
    struct ui_frost f;
    CHECK(ui_frost_build(&f, mem, need, &wall, s));
    CHECK_EQ(f.w, w);
    CHECK_EQ(f.h, h);
    CHECK_EQ(f.cw, (w + s - 1) / s);
    CHECK_EQ(f.ch, (h + s - 1) / s);
    int after = 0;
    for (int i = 0; i < 64; i++)
        after += mem[need + i] != 0xA5;
    CHECK_EQ(after, 0);                 /* nothing past the bytes it needs */
    struct tfr_ref r;
    tfr_build(&r, &wall, (int32_t)s);
    struct ui_backdrop bd;
    ui_frost_backdrop(&bd, &f);
    CHECK_EQ(bd.w, w);
    CHECK_EQ(bd.h, h);
    CHECK_EQ(bd.bpp, 4);
    uint32_t *full = malloc(sizeof(uint32_t) * w);
    int bad = 0, badspan = 0, fourth = 0;
    for (int32_t y = 0; y < (int32_t)h; y++) {
        const uint8_t *row = bd.row(&bd, y, 0, (int32_t)w);
        for (int32_t x = 0; x < (int32_t)w; x++) {
            full[x] = tfr_get(row + 4 * x);
            fourth += row[4 * x + 3] != 0;
            if (full[x] != tfr_pixel(&r, x, y) && bad++ < 3)
                printf("    %ux%u s %u bpp %u: (%d, %d) 0x%06x, the reference 0x%06x\n", w, h, s, bpp, x, y,
                       full[x], tfr_pixel(&r, x, y));
        }
        tfr_nrows++;
        /* two spans of this row: any x0 < x1 */
        for (int k = 0; k < 2; k++) {
            int32_t x0 = tfr_in(0, (int32_t)w - 1), x1 = tfr_in(x0 + 1, (int32_t)w);
            const uint8_t *sp = bd.row(&bd, y, x0, x1);
            for (int32_t x = x0; x < x1; x++)
                badspan += tfr_get(sp + 4 * (x - x0)) != full[x];
            tfr_nspans++;
        }
    }
    CHECK_EQ(bad, 0);
    CHECK_EQ(badspan, 0);
    CHECK_EQ(fourth, 0);
    tfr_nedge += (w % s) != 0 || (h % s) != 0;
    tfr_nsizes++;
    free(full);
    free(r.c);
    free(mem);
    free(wp);
}

static void test_frost_copy(void)
{
    static const uint32_t size[][2] = { { 800, 600 }, { 1024, 768 }, { 1366, 768 } };
    static const uint32_t scale[] = { 4, 5, 6, 8 };
    for (int i = 0; i < 3; i++)
        for (int k = 0; k < 4; k++)
            tfr_case(size[i][0], size[i][1], scale[k], (i + k) % 2 ? 3 : 4);
    /* odd sizes: edge cells of fewer pixels, one cell wide or high, a
     * screen smaller than the box */
    tfr_case(803, 601, 5, 4);
    tfr_case(97, 61, 8, 3);
    tfr_case(3, 200, 8, 4);
    tfr_case(200, 5, 6, 4);
    tfr_case(1, 1, 4, 4);
    tfr_case(13, 11, 4, 3);
}

/* ---- 3: the size guard ---- */

static void test_frost_guard(void)
{
    struct surface wall;
    uint8_t *wp = tfr_wall(&wall, 1024, 768, 4);
    CHECK_EQ(ui_frost_bytes(1024, 768, 4), 206336);     /* 51 pages (ui_frost.h) */
    CHECK_EQ(ui_frost_bytes(800, 600, 4), 127600);
    CHECK_EQ(ui_frost_bytes(0, 768, 4), 0);
    CHECK_EQ(ui_frost_bytes(1024, 768, 0), 0);
    CHECK_EQ(ui_frost_bytes(1024, 768, 65), 0);
    CHECK_EQ(ui_frost_bytes(UI_FROST_MAX_SIDE + 1, 768, 4), 0);
    uint64_t need = ui_frost_bytes(1024, 768, 4);
    uint8_t *mem = malloc((size_t)need), *copy = malloc((size_t)need);
    for (uint64_t i = 0; i < need; i++)
        mem[i] = (uint8_t)(i * 13 + 5);
    memcpy(copy, mem, (size_t)need);
    struct ui_frost f;
    struct ui_backdrop bd;
    struct surface w2 = wall;
    w2.bytes_per_pixel = 2;
    struct surface w0 = wall;
    w0.width = 0;
    for (int c = 0; c < 6; c++) {
        memset(&f, 0x5A, sizeof(f));
        bool ok = c == 0 ? ui_frost_build(&f, mem, need - 1, &wall, 4)     /* one byte short */
                : c == 1 ? ui_frost_build(&f, mem, need, 0, 4)
                : c == 2 ? ui_frost_build(&f, mem, need, &wall, 0)
                : c == 3 ? ui_frost_build(&f, mem, need, &w2, 4)
                : c == 4 ? ui_frost_build(&f, mem, need, &w0, 4)
                         : ui_frost_build(&f, 0, need, &wall, 4);
        CHECK(!ok);
        CHECK_EQ(f.w, 0);
        CHECK_EQ(f.h, 0);
        ui_frost_backdrop(&bd, &f);
        CHECK_EQ(bd.w, 0);
        CHECK_EQ(bd.h, 0);
        CHECK(memcmp(mem, copy, (size_t)need) == 0);
    }
    ui_frost_backdrop(&bd, 0);
    CHECK_EQ(bd.w, 0);
    CHECK(ui_frost_build(&f, mem, need, &wall, 4));     /* exactly enough */
    free(mem);
    free(copy);
    free(wp);
}

/* ---- 4: windows over the copy ---- */

/* A window's surface: runs of surface.window, surface.side and other
 * colours. */
static void tfr_fill_src(struct surface *s)
{
    uint32_t win = ui_col(UI_C_SURFACE_WINDOW), side = ui_col(UI_C_SURFACE_SIDE);
    for (uint32_t y = 0; y < s->height; y++)
        for (uint32_t x = 0; x < s->width; x++) {
            uint32_t k = (x / 7 + y / 5 + (tfr_rnd() & 1)) % 4;
            surface_put(s, (int32_t)x, (int32_t)y, k == 0 || k == 1 ? win : k == 2 ? side : tfr_rnd() & 0xFFFFFFu);
        }
}

static void test_frost_windows(void)
{
    struct surface wall, scr, old, src;
    uint32_t W = 320, H = 240;
    uint8_t *wp = tfr_wall(&wall, W, H, 4);
    uint64_t need = ui_frost_bytes(W, H, 4);
    uint8_t *mem = malloc((size_t)need);
    struct ui_frost f;
    CHECK(ui_frost_build(&f, mem, need, &wall, 4));
    struct tfr_ref r;
    tfr_build(&r, &wall, 4);
    struct ui_backdrop bd, plain;
    ui_frost_backdrop(&bd, &f);
    ui_backdrop_plain(&plain, &wall);
    uint8_t *pn = malloc((size_t)W * H * 4), *po = malloc((size_t)W * H * 4), *ps = malloc(200 * 150 * 4);
    CHECK(surface_init(&scr, pn, W, H, W * 4, 4));
    CHECK(surface_init(&old, po, W, H, W * 4, 4));
    CHECK(surface_init(&src, ps, 200, 150, 200 * 4, 4));
    struct ui_window w;
    memset(&w, 0, sizeof(w));
    w.fx = true;
    w.title = "Files";
    struct ui_fonts fo;
    memset(&fo, 0, sizeof(fo));
    static const int64_t strength[3] = { UI_GLASS_SUBTLE, UI_GLASS_MEDIUM, UI_GLASS_STRONG };
    CHECK_EQ(UI_GLASS_SUBTLE, 220);
    CHECK_EQ(UI_GLASS_MEDIUM, 184);
    CHECK_EQ(UI_GLASS_STRONG, 160);
    uint32_t win = ui_col(UI_C_SURFACE_WINDOW), side = ui_col(UI_C_SURFACE_SIDE);
    for (int k = 0; k < 3; k++) {
        int64_t a = strength[k];
        struct rect rr = { 40 + 10 * k, 30, 200, 150 };
        struct ui_canvas cn = { &scr, { 0, 0, (int32_t)W, (int32_t)H } }, co = { &old, cn.clip };
        /* the see-through alone: each background pixel over the copy */
        tfr_fill_src(&src);
        for (uint32_t i = 0; i < W * H * 4; i++)
            pn[i] = (uint8_t)tfr_rnd();
        surface_blit(&scr, rr.x, rr.y, &src, 0, 0, 200, 150);
        memcpy(po, pn, (size_t)W * H * 4);
        ui_window_see_through_bd(&cn, rr, 4, &bd, a);
        int bad = 0, seen = 0;
        for (int32_t y = rr.y + 16; y < rr.y + rr.h - 16; y++)
            for (int32_t x = rr.x + 16; x < rr.x + rr.w - 16; x++) {
                uint32_t p = surface_get(&old, x, y), q = surface_get(&scr, x, y);
                uint32_t want = p == win || p == side ? ui_mix(tfr_pixel(&r, x, y), p, a) : p;
                seen += p == win || p == side;
                bad += q != want;
            }
        CHECK_EQ(bad, 0);
        CHECK(seen > 10000);
        tfr_nwin++;
        /* the one-pass compose equals ui_window_draw_fx, then the
         * see-through, over the copy */
        for (uint32_t i = 0; i < W * H * 4; i++)
            pn[i] = (uint8_t)tfr_rnd();
        memcpy(po, pn, (size_t)W * H * 4);
        ui_window_draw_fx(&co, &w, rr, &src, k == 0, UI_BUTTON_NORMAL, 4, &fo);
        ui_window_see_through_bd(&co, rr, 4, &bd, a);
        ui_window_draw_fx_see_bd(&cn, &w, rr, &src, k == 0, UI_BUTTON_NORMAL, 4, &fo, &bd, a);
        CHECK(memcmp(pn, po, (size_t)W * H * 4) == 0);
        /* the wallpaper calls: the plain backdrop at UI_WINDOW_SEE_A */
        for (uint32_t i = 0; i < W * H * 4; i++)
            pn[i] = (uint8_t)tfr_rnd();
        memcpy(po, pn, (size_t)W * H * 4);
        ui_window_draw_fx_see(&co, &w, rr, &src, k == 1, UI_BUTTON_NORMAL, 4, &fo, &wall);
        ui_window_draw_fx_see_bd(&cn, &w, rr, &src, k == 1, UI_BUTTON_NORMAL, 4, &fo, &plain, UI_WINDOW_SEE_A);
        CHECK(memcmp(pn, po, (size_t)W * H * 4) == 0);
        surface_blit(&scr, rr.x, rr.y, &src, 0, 0, 200, 150);
        memcpy(po, pn, (size_t)W * H * 4);
        ui_window_see_through(&co, rr, 4, &wall);
        ui_window_see_through_bd(&cn, rr, 4, &plain, UI_WINDOW_SEE_A);
        CHECK(memcmp(pn, po, (size_t)W * H * 4) == 0);
    }
    /* an empty copy or none: nothing seen through (the window as drawn) */
    struct ui_frost none;
    memset(&none, 0, sizeof(none));
    ui_frost_backdrop(&bd, &none);
    for (uint32_t i = 0; i < W * H * 4; i++)
        pn[i] = (uint8_t)tfr_rnd();
    memcpy(po, pn, (size_t)W * H * 4);
    struct ui_canvas cn = { &scr, { 0, 0, (int32_t)W, (int32_t)H } }, co = { &old, cn.clip };
    struct rect rr = { 50, 40, 200, 150 };
    ui_window_draw_fx(&co, &w, rr, &src, true, UI_BUTTON_NORMAL, 4, &fo);
    ui_window_draw_fx_see_bd(&cn, &w, rr, &src, true, UI_BUTTON_NORMAL, 4, &fo, &bd, UI_GLASS_MEDIUM);
    CHECK(memcmp(pn, po, (size_t)W * H * 4) == 0);
    for (uint32_t i = 0; i < W * H * 4; i++)
        pn[i] = (uint8_t)tfr_rnd();
    memcpy(po, pn, (size_t)W * H * 4);
    ui_window_draw_fx(&co, &w, rr, &src, true, UI_BUTTON_NORMAL, 4, &fo);
    ui_window_draw_fx_see_bd(&cn, &w, rr, &src, true, UI_BUTTON_NORMAL, 4, &fo, 0, UI_GLASS_MEDIUM);
    ui_window_see_through_bd(&cn, rr, 4, 0, UI_GLASS_MEDIUM);
    CHECK(memcmp(pn, po, (size_t)W * H * 4) == 0);
    free(pn);
    free(po);
    free(ps);
    free(r.c);
    free(mem);
    free(wp);
}

int main(void)
{
    printf("test_frost\n");
    RUN(test_frost_copy);
    RUN(test_frost_guard);
    RUN(test_frost_windows);
    printf("  cases: %d sizes (%d with edge cells), %d rows and %d spans compared; the saturation clamped at 255 "
           "%d times, at 0 %d times; %d windows over the copy\n", tfr_nsizes, tfr_nedge, tfr_nrows, tfr_nspans,
           tfr_nsat_hi, tfr_nsat_lo, tfr_nwin);
    CHECK(tfr_nsizes == 18 && tfr_nedge >= 6);
    CHECK(tfr_nsat_hi > 0 && tfr_nsat_lo > 0);
    return unit_report("test_frost");
}
