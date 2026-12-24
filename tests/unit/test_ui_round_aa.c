/* Unit tests for the smooth corners of kernel/display/ui_fx.c (1.6a R1;
 * docs/plans/1.6.md, C7.1):
 *   1. The corner coverage, from the masks and counted, against this
 *      file's own count of the 16 x 16 sample points inside the quarter
 *      circle, for the radii 9, 12, 14, 16 and 20 dp at 100, 125, 150 and
 *      200 %; symmetric; the innermost pixel full.
 *   2. ui_fill_round_aa: each pixel of r mixed by its coverage times a,
 *      nothing outside r touched; the radius clamped to w / 2 and h / 2
 *      (a 10 x 30 rectangle, a 2 x 2 one).
 *   3. ui_frame_round_aa (widths 1 and 2): each pixel by the outer shape's
 *      coverage minus the inner's (r shrunk by the width, radius R - W).
 *   4. The effects memory's room: a mask that does not fit is counted, not
 *      built, and nothing past the masks' memory is written; ui_fx_round_save
 *      refuses a scratch smaller than its four corner squares and writes
 *      nothing past it; a save is used once, also by a compose whose clip
 *      misses the rectangle. */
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

#define TRA_CANARY 0xBEEFu

/* The coverage of corner pixel (i, j) of radius R: its sample points, in
 * 1/32 px from the corner, (32 i + 2 k + 1, 32 j + 2 l + 1), inside the
 * circle of radius 32 R around (32 R, 32 R). */
static int64_t tra_count(int64_t R, int64_t i, int64_t j)
{
    int64_t n = 0;
    for (int64_t sy = 32 * j + 1; sy < 32 * j + 32; sy += 2)
        for (int64_t sx = 32 * i + 1; sx < 32 * i + 32; sx += 2)
            n += (32 * R - sx) * (32 * R - sx) + (32 * R - sy) * (32 * R - sy) <= 32 * R * 32 * R;
    return n;
}

static int32_t tra_clamp(struct rect r, int32_t R)
{
    if (R > r.w / 2)
        R = r.w / 2;
    if (R > r.h / 2)
        R = r.h / 2;
    return R < 0 ? 0 : R;
}

/* The shape's coverage of (x, y) (0 outside r). */
static int64_t tra_shape(struct rect r, int32_t R, int32_t x, int32_t y)
{
    if (r.w <= 0 || r.h <= 0 || x < r.x || y < r.y || x >= r.x + r.w || y >= r.y + r.h)
        return 0;
    int32_t i = x - r.x < r.x + r.w - 1 - x ? x - r.x : r.x + r.w - 1 - x;
    int32_t j = y - r.y < r.y + r.h - 1 - y ? y - r.y : r.y + r.h - 1 - y;
    return i < R && j < R ? tra_count(R, i, j) : 256;
}

static int64_t tra_mul(int64_t a, int64_t b)
{
    int64_t p = a * b;
    return p >= 0 ? (p + 128) >> 8 : -((-p + 128) >> 8);
}

static void test_masks(void)
{
    static const int32_t dps[5] = { 9, 12, 14, 16, 20 };
    static const uint32_t scales[4] = { 4, 5, 6, 8 };
    static uint16_t mem[UI_FX_MASKS * UI_FX_MAX_R * UI_FX_MAX_R];
    int bad = 0, n = 0;
    for (int si = 0; si < 4; si++) {
        struct ui_fx fx;
        ui_fx_init(&fx, mem, sizeof(mem) / sizeof(mem[0]), 0, 0);
        for (int d = 0; d < 5; d++) {
            int32_t R = ui_px(dps[d], scales[si]);
            for (int32_t j = 0; j < R; j++)
                for (int32_t i = 0; i < R; i++, n++) {
                    int64_t want = tra_count(R, i, j);
                    ui_fx_use(0);
                    bad += ui_fx_corner(R, i, j) != want || ui_fx_corner_count(R, i, j) != want;
                    ui_fx_use(&fx);
                    bad += ui_fx_corner(R, i, j) != want;
                    bad += want != tra_count(R, j, i);
                }
            CHECK_EQ(ui_fx_corner(R, R - 1, R - 1), 256);
            CHECK(ui_fx_corner(R, 0, 0) < 256);
        }
        CHECK_EQ(fx.n_masks, 5u);
    }
    ui_fx_use(0);
    printf("    %d corner pixels checked\n", n);
    CHECK_EQ(bad, 0);
}

#define TRA_W 60
#define TRA_H 44
#define TRA_BG 0x23466Bu

static void tra_screen(struct surface *s, uint32_t *pix, struct ui_canvas *c)
{
    surface_init(s, pix, TRA_W, TRA_H, TRA_W * 4, 4);
    surface_fill(s, (struct rect){ 0, 0, TRA_W, TRA_H }, TRA_BG);
    ui_canvas_init(c, s);
}

/* Each pixel of the screen against cov(x, y) times a towards rgb. */
static int tra_compare(const uint32_t *pix, uint32_t rgb, int64_t a, struct rect r, int32_t R, struct rect in, int32_t Rin,
                       int frame)
{
    int ok = 0;
    for (int32_t y = 0; y < TRA_H; y++)
        for (int32_t x = 0; x < TRA_W; x++) {
            int64_t cov = tra_shape(r, R, x, y) - (frame ? tra_shape(in, Rin, x, y) : 0);
            cov = a == 256 ? cov : tra_mul(cov, a);
            ok += pix[y * TRA_W + x] == (cov > 0 ? ui_mix(TRA_BG, rgb, cov) : TRA_BG);
        }
    return ok;
}

static void test_fill(void)
{
    static const struct { struct rect r; int32_t radius, want_R; int64_t a; } cases[] = {
        { { 5, 4, 40, 30 }, 12, 12, 200 },
        { { 5, 4, 40, 30 }, 14, 14, 256 },
        { { 30, 6, 10, 30 }, 12, 5, 256 },          /* clamped to w / 2 */
        { { 8, 20, 36, 11 }, 9, 5, 180 },           /* clamped to h / 2 */
        { { 50, 40, 2, 2 }, 14, 1, 256 },           /* a 2 x 2 rectangle */
    };
    uint32_t pix[TRA_W * TRA_H];
    for (size_t k = 0; k < sizeof(cases) / sizeof(cases[0]); k++) {
        struct surface s;
        struct ui_canvas c;
        tra_screen(&s, pix, &c);
        ui_fill_round_aa(&c, cases[k].r, cases[k].radius, 0xF0E0D0, cases[k].a);
        CHECK_EQ(tra_clamp(cases[k].r, cases[k].radius), cases[k].want_R);
        CHECK_EQ(tra_compare(pix, 0xF0E0D0, cases[k].a, cases[k].r, cases[k].want_R, cases[k].r, 0, 0), TRA_W * TRA_H);
    }
}

static void test_frame(void)
{
    uint32_t pix[TRA_W * TRA_H];
    for (int32_t w = 1; w <= 2; w++) {
        struct rect r = { 6, 5, 44, 30 };
        struct surface s;
        struct ui_canvas c;
        tra_screen(&s, pix, &c);
        ui_frame_round_aa(&c, r, 12, w, 0xFFFFFF, 102);
        struct rect in = { r.x + w, r.y + w, r.w - 2 * w, r.h - 2 * w };
        CHECK_EQ(tra_compare(pix, 0xFFFFFF, 102, r, 12, in, tra_clamp(in, 12 - w), 1), TRA_W * TRA_H);
        CHECK_EQ(pix[(r.y + r.h / 2) * TRA_W + r.x], ui_mix(TRA_BG, 0xFFFFFF, 102));     /* the left side */
        CHECK_EQ(pix[(r.y + r.h / 2) * TRA_W + r.x + w], TRA_BG);                        /* just inside it */
    }
}

static void test_room(void)
{
    /* Masks: room for 100 entries, then a canary. */
    uint16_t mem[100 + 16];
    for (int i = 0; i < 116; i++)
        mem[i] = TRA_CANARY;
    struct ui_fx fx;
    ui_fx_init(&fx, mem, 100, 0, 0);
    ui_fx_use(&fx);
    CHECK_EQ(ui_fx_corner(12, 3, 2), tra_count(12, 3, 2));     /* 144 entries: counted */
    CHECK_EQ(fx.n_masks, 0u);
    CHECK_EQ(ui_fx_corner(9, 0, 0), tra_count(9, 0, 0));       /* 81: built */
    CHECK_EQ(fx.n_masks, 1u);
    CHECK_EQ(ui_fx_corner(5, 1, 1), tra_count(5, 1, 1));       /* 25 more: counted */
    CHECK_EQ(fx.n_masks, 1u);
    int kept = 0;
    for (int i = 100; i < 116; i++)
        kept += mem[i] == TRA_CANARY;
    CHECK_EQ(kept, 16);

    /* Scratch: four 12 x 12 squares need 576 entries. */
    uint32_t scratch[576 + 16], pix[TRA_W * TRA_H];
    struct surface s;
    struct ui_canvas c;
    tra_screen(&s, pix, &c);
    for (int i = 0; i < 592; i++)
        scratch[i] = 0xC0FFEEu;
    ui_fx_init(&fx, 0, 0, scratch, 575);
    ui_fx_use(&fx);
    CHECK(!ui_fx_round_save(&c, (struct rect){ 4, 4, 50, 36 }, 12));
    kept = 0;
    for (int i = 575; i < 592; i++)
        kept += scratch[i] == 0xC0FFEEu;
    CHECK_EQ(kept, 17);                     /* nothing past the 575 entries */
    ui_fx_init(&fx, 0, 0, scratch, 576);
    CHECK(ui_fx_round_save(&c, (struct rect){ 4, 4, 50, 36 }, 12));
    kept = 0;
    for (int i = 576; i < 592; i++)
        kept += scratch[i] == 0xC0FFEEu;
    CHECK_EQ(kept, 16);
    CHECK_EQ(scratch[0], TRA_BG);

    /* A save is used once (R1's fresh-eyes review): a compose whose clip
     * misses the rectangle still drops it, so a later compose of the same
     * rectangle, with nothing saved, leaves the screen as it is. */
    struct rect wr = { 4, 4, 50, 36 };
    surface_fill(&s, (struct rect){ 0, 0, TRA_W, TRA_H }, 0x102030u);
    c.clip = (struct rect){ 0, 0, 0, 0 };
    ui_fx_round_compose(&c, wr, 12, 0, 0, 0);
    CHECK_EQ(fx.saved_r, 0);
    c.clip = (struct rect){ 0, 0, TRA_W, TRA_H };
    ui_fx_round_compose(&c, wr, 12, 0, 0, 0);
    CHECK_EQ(pix[wr.y * TRA_W + wr.x], 0x102030u);   /* not mixed with the stale save's TRA_BG */
    ui_fx_use(0);
}

int main(void)
{
    printf("test_ui_round_aa\n");
    RUN(test_masks);
    RUN(test_fill);
    RUN(test_frame);
    RUN(test_room);
    return unit_report("test_ui_round_aa");
}
