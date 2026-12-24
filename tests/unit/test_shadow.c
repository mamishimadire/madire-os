/* Unit tests for the soft shadows of kernel/display/ui_fx.c (1.6a R1;
 * docs/plans/1.6.md, C7.1):
 *   1. The profile (build/gen/shadow_profile.h, scripts/make-shadow.py):
 *      65 entries from 0 to 65,536, rising, symmetric (P(i) + P(64 - i) =
 *      65,536), and every 8th entry the Gaussian's (erf) value rounded.
 *   2. ui_shadow for each of the four styles at 100 % and 150 % equals the
 *      rule computed here pixel by pixel: alpha = (A Px Py + 2^31) >> 32,
 *      Px and Py from this file's own reading of the profile, each pixel
 *      mixed towards black; the pixels of the window outside its corner
 *      squares untouched; nothing outside the shadow's extent touched.
 *   3. Clipping: drawn through a clip, the pixels inside it equal case 2's
 *      and every pixel outside it is untouched. */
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

#define TSH_W  260
#define TSH_H  220
#define TSH_BG 0x5A7D9Cu

static void test_profile(void)
{
    static const int64_t erf8[9] = { 0, 3025, 9331, 19622, 32768, 45914, 56205, 62511, 65536 };
    CHECK_EQ(SHADOW_PROFILE[0], 0);
    CHECK_EQ(SHADOW_PROFILE[64], 65536);
    int rising = 0, symmetric = 0, at8 = 0;
    for (int i = 0; i < 64; i++)
        rising += SHADOW_PROFILE[i + 1] > SHADOW_PROFILE[i];
    for (int i = 0; i <= 64; i++)
        symmetric += SHADOW_PROFILE[i] + SHADOW_PROFILE[64 - i] == 65536;
    for (int i = 0; i <= 8; i++)
        at8 += SHADOW_PROFILE[8 * i] == erf8[i];
    CHECK_EQ(rising, 64);
    CHECK_EQ(symmetric, 65);
    CHECK_EQ(at8, 9);
    /* No blur (R1's fresh-eyes review): a hard edge, never a division by 0. */
    CHECK_EQ(ui_shadow_cdf(5, 0), 65536);
    CHECK_EQ(ui_shadow_cdf(0, 0), 65536);
    CHECK_EQ(ui_shadow_cdf(-1, 0), 0);
    CHECK_EQ(ui_shadow_cdf(-5, -3), 0);
}

/* The rule's P(d), read here: d in 1/256 px, blur in px. */
static int64_t tsh_cdf(int64_t d, int64_t blur)
{
    int64_t n = d * 8192, q = n >= 0 ? n / blur : -((-n + blur - 1) / blur);
    q += 32 * 65536;
    if (q <= 0)
        return 0;
    if (q >= 64 * 65536)
        return 65536;
    int64_t i = q / 65536, f = q % 65536;
    return SHADOW_PROFILE[i] + (SHADOW_PROFILE[i + 1] - SHADOW_PROFILE[i]) * f / 65536;
}

/* Whether (x, y) of r is under the opaque window: inside r and in no
 * corner square of radius R. */
static int tsh_covered(struct rect r, int32_t R, int32_t x, int32_t y)
{
    if (x < r.x || y < r.y || x >= r.x + r.w || y >= r.y + r.h)
        return 0;
    int cx = x - r.x < R || r.x + r.w - 1 - x < R, cy = y - r.y < R || r.y + r.h - 1 - y < R;
    return !(cx && cy);
}

/* The expected picture of r's shadow (radius R, style st, scale s) over
 * TSH_BG. */
static void tsh_expect(uint32_t *out, struct rect r, int32_t R, const struct ui_shadow_style *st, uint32_t s)
{
    int64_t b = ui_px(st->blur, s), dy = ui_px(st->dy, s);
    for (int32_t y = 0; y < TSH_H; y++)
        for (int32_t x = 0; x < TSH_W; x++) {
            uint32_t v = TSH_BG;
            int inside = x >= r.x - b && x < r.x + r.w + b && y >= r.y + dy - b && y < r.y + dy + r.h + b;
            if (inside && !tsh_covered(r, R, x, y)) {
                int64_t xc = (int64_t)x * 256 + 128, yc = (int64_t)y * 256 + 128;
                int64_t px = tsh_cdf((int64_t)(r.x + r.w) * 256 - xc, b) - tsh_cdf((int64_t)r.x * 256 - xc, b);
                int64_t py = tsh_cdf((r.y + dy + r.h) * 256 - yc, b) - tsh_cdf((r.y + dy) * 256 - yc, b);
                int64_t a = px > 0 && py > 0 ? (st->alpha * px * py + (1ll << 31)) >> 32 : 0;
                if (a > 0)
                    v = ui_mix(TSH_BG, 0, a);
            }
            out[y * TSH_W + x] = v;
        }
}

static void tsh_screen(struct surface *s, uint8_t *pix)
{
    surface_init(s, pix, TSH_W, TSH_H, TSH_W * 4, 4);
    surface_fill(s, (struct rect){ 0, 0, TSH_W, TSH_H }, TSH_BG);
}

static void test_styles(void)
{
    static const struct ui_shadow_style *const styles[4] = { &ui_shadow_window, &ui_shadow_taskbar,
                                                             &ui_shadow_panel, &ui_shadow_card };
    static const uint32_t scales[2] = { 4, 6 };
    uint8_t *pix = malloc(TSH_W * TSH_H * 4);
    uint32_t *want = malloc(TSH_W * TSH_H * 4);
    struct rect r = { 70, 40, 110, 70 };
    for (int k = 0; k < 4; k++)
        for (int si = 0; si < 2; si++) {
            uint32_t s = scales[si];
            int32_t R = ui_px(14, s);
            struct surface sf;
            tsh_screen(&sf, pix);
            struct ui_canvas c;
            ui_canvas_init(&c, &sf);
            ui_shadow(&c, r, R, styles[k], s);
            tsh_expect(want, r, R, styles[k], s);
            int same = 0, shaded = 0;
            for (int32_t y = 0; y < TSH_H; y++)
                for (int32_t x = 0; x < TSH_W; x++) {
                    uint32_t v = surface_get(&sf, (uint32_t)x, (uint32_t)y);
                    same += v == want[y * TSH_W + x];
                    shaded += v != TSH_BG;
                }
            printf("    style %d at scale %u: %d of %d pixels as the rule, %d shaded\n", k, s, same, TSH_W * TSH_H,
                   shaded);
            CHECK_EQ(same, TSH_W * TSH_H);
            CHECK(shaded > 1000);
        }
    free(pix);
    free(want);
}

static void test_clip(void)
{
    uint8_t *pix = malloc(TSH_W * TSH_H * 4);
    uint32_t *want = malloc(TSH_W * TSH_H * 4);
    struct rect r = { 70, 40, 110, 70 }, clip = { 50, 95, 90, 60 };
    int32_t R = ui_px(14, 4);
    tsh_expect(want, r, R, &ui_shadow_window, 4);
    struct surface sf;
    tsh_screen(&sf, pix);
    struct ui_canvas c;
    ui_canvas_init(&c, &sf);
    c.clip = clip;
    ui_shadow(&c, r, R, &ui_shadow_window, 4);
    int in_ok = 0, out_ok = 0, n_in = 0;
    for (int32_t y = 0; y < TSH_H; y++)
        for (int32_t x = 0; x < TSH_W; x++) {
            uint32_t v = surface_get(&sf, (uint32_t)x, (uint32_t)y);
            int in = x >= clip.x && y >= clip.y && x < clip.x + clip.w && y < clip.y + clip.h;
            n_in += in;
            if (in)
                in_ok += v == want[y * TSH_W + x];
            else
                out_ok += v == TSH_BG;
        }
    CHECK_EQ(in_ok, n_in);
    CHECK_EQ(out_ok, TSH_W * TSH_H - n_in);
    free(pix);
    free(want);
}

int main(void)
{
    printf("test_shadow\n");
    RUN(test_profile);
    RUN(test_styles);
    RUN(test_clip);
    return unit_report("test_shadow");
}
