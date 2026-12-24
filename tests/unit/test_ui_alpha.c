/* Unit tests for the translucency and the scaled blits of
 * kernel/display/ui_fx.c (1.6a R1; docs/plans/1.6.md, C7.1):
 *   1. ui_mix against the rule computed here, for every a from 0 to 256 on
 *      sample channel pairs (each channel byte(b 256 + (t - b) a), the
 *      byte rounded half to even; mul((t - b) 256, a) is exact); a below 0
 *      gives the pixel below, above 256 the colour.
 *   2. ui_fill_alpha and ui_blit_alpha at 4 and 3 bytes per pixel: the
 *      pixels of r inside the clip mixed, every other pixel, the pitch's
 *      padding and a canary after the buffer untouched; a blit larger than
 *      its source stops at the source's edge.
 *   3. A whole 800x600x24 screen filled at 225/256 (the taskbar's): every
 *      pixel mixed, nothing written past the last row.
 *   4. The scaled blit against hand values (up and down), its source rect
 *      clipped to the source (a canary in the source's pitch padding never
 *      read), and the half blit's 2 x 2 means. */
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

#define TAL_PAD    0xA5u
#define TAL_CANARY 64

/* The rule, one channel. */
static uint32_t tal_channel(uint32_t b, uint32_t t, int64_t a)
{
    int64_t v = (int64_t)b * 256 + ((int64_t)t - b) * a, q = v >> 8, r = v & 255;
    if (r > 128 || (r == 128 && (q & 1)))
        q++;
    return (uint32_t)(q < 0 ? 0 : q > 255 ? 255 : q);
}

static uint32_t tal_mix(uint32_t below, uint32_t top, int64_t a)
{
    if (a <= 0)
        return below;
    if (a >= 256)
        return top;
    uint32_t out = 0;
    for (int sh = 16; sh >= 0; sh -= 8)
        out = out << 8 | tal_channel(below >> sh & 0xFF, top >> sh & 0xFF, a);
    return out;
}

static void test_mix(void)
{
    static const uint32_t pairs[][2] = {
        { 0x000000, 0xFFFFFF }, { 0xFFFFFF, 0x000000 }, { 0x0A80C8, 0xC8800A }, { 0x808081, 0x818180 },
        { 0x010203, 0x000000 }, { 0x4D4D4D, 0x4D4D4D }, { 0x081123, 0xFFFFFF }, { 0x16406E, 0x081123 },
    };
    int same = 0, n = 0;
    for (size_t p = 0; p < sizeof(pairs) / sizeof(pairs[0]); p++)
        for (int64_t a = 0; a <= 256; a++, n++)
            same += ui_mix(pairs[p][0], pairs[p][1], a) == tal_mix(pairs[p][0], pairs[p][1], a);
    CHECK_EQ(same, n);
    CHECK_EQ(ui_mix(0x123456, 0xABCDEF, -5), 0x123456u);
    CHECK_EQ(ui_mix(0x123456, 0xABCDEF, 300), 0xABCDEFu);
    /* Hand values: 0 towards 255 by 1/2 is 127.5, to even 128; by 3/256
     * 2.988 -> 3; 1 towards 0 by 128 is 0.5, to even 0. */
    CHECK_EQ(ui_mix(0x000000, 0xFFFFFF, 128), 0x808080u);
    CHECK_EQ(ui_mix(0x000000, 0xFFFFFF, 3), 0x030303u);
    CHECK_EQ(ui_mix(0x010101, 0x000000, 128), 0x000000u);
}

/* A w x h surface at bpp with 8 bytes of padding per row and a canary
 * after it, every byte a pattern; the copy to compare with. */
struct tal_buf {
    uint8_t *mem, *copy;
    size_t bytes;
    struct surface s;
};

static void tal_make(struct tal_buf *b, uint32_t w, uint32_t h, uint32_t bpp)
{
    uint32_t pitch = w * bpp + 8;
    b->bytes = (size_t)pitch * h + TAL_CANARY;
    b->mem = malloc(b->bytes);
    b->copy = malloc(b->bytes);
    for (size_t i = 0; i < b->bytes; i++)
        b->mem[i] = (uint8_t)(i * 13 + 7);
    for (uint32_t y = 0; y < h; y++)
        memset(b->mem + (size_t)y * pitch + w * bpp, TAL_PAD, 8);
    memset(b->mem + (size_t)pitch * h, TAL_PAD, TAL_CANARY);
    surface_init(&b->s, b->mem, w, h, pitch, bpp);
    memcpy(b->copy, b->mem, b->bytes);
}

static uint32_t tal_old(const struct tal_buf *b, uint32_t x, uint32_t y)
{
    struct surface o = b->s;
    o.pixels = b->copy;
    return surface_get(&o, x, y);
}

/* The bytes outside the pixels (the padding and the canary) untouched. */
static int tal_bytes_kept(const struct tal_buf *b)
{
    uint32_t w = b->s.width, h = b->s.height, bpp = b->s.bytes_per_pixel, pitch = b->s.pitch;
    for (uint32_t y = 0; y < h; y++)
        for (uint32_t i = w * bpp; i < pitch; i++)
            if (b->mem[(size_t)y * pitch + i] != TAL_PAD)
                return 0;
    for (size_t i = (size_t)pitch * h; i < b->bytes; i++)
        if (b->mem[i] != TAL_PAD)
            return 0;
    return 1;
}

static void tal_free(struct tal_buf *b)
{
    free(b->mem);
    free(b->copy);
}

static int tal_in(struct rect r, int32_t x, int32_t y)
{
    return x >= r.x && y >= r.y && x < r.x + r.w && y < r.y + r.h;
}

static void test_fill_blit(void)
{
    for (uint32_t bpp = 3; bpp <= 4; bpp++) {
        struct tal_buf b;
        tal_make(&b, 40, 30, bpp);
        struct ui_canvas c;
        ui_canvas_init(&c, &b.s);
        struct rect clip = { 5, 4, 30, 20 }, r = { -6, 10, 30, 30 };
        c.clip = clip;
        ui_fill_alpha(&c, r, 0x2050F0, 177);
        int ok = 0;
        for (int32_t y = 0; y < 30; y++)
            for (int32_t x = 0; x < 40; x++) {
                uint32_t old = tal_old(&b, (uint32_t)x, (uint32_t)y), v = surface_get(&b.s, (uint32_t)x, (uint32_t)y);
                uint32_t want = tal_in(clip, x, y) && tal_in(r, x, y) ? tal_mix(old, 0x2050F0, 177) : old;
                ok += v == want;
            }
        CHECK_EQ(ok, 40 * 30);
        CHECK(tal_bytes_kept(&b));
        tal_free(&b);

        /* The blit: a 12 x 9 source, r 20 x 20 at (20, 15), half outside
         * the clip; only the source's 12 x 9 inside the clip. */
        tal_make(&b, 40, 30, bpp);
        ui_canvas_init(&c, &b.s);
        c.clip = clip;
        uint32_t src_px[12 * 9];
        for (int i = 0; i < 12 * 9; i++)
            src_px[i] = (uint32_t)(i * 0x030507u) & 0xFFFFFFu;
        struct surface src;
        CHECK(surface_init(&src, src_px, 12, 9, 48, 4));
        struct rect at = { 20, 15, 20, 20 };
        ui_blit_alpha(&c, at, &src, 90);
        ok = 0;
        for (int32_t y = 0; y < 30; y++)
            for (int32_t x = 0; x < 40; x++) {
                uint32_t old = tal_old(&b, (uint32_t)x, (uint32_t)y), v = surface_get(&b.s, (uint32_t)x, (uint32_t)y);
                int on = tal_in(clip, x, y) && tal_in((struct rect){ at.x, at.y, 12, 9 }, x, y);
                ok += v == (on ? tal_mix(old, src_px[(y - at.y) * 12 + (x - at.x)], 90) : old);
            }
        CHECK_EQ(ok, 40 * 30);
        CHECK(tal_bytes_kept(&b));
        tal_free(&b);
    }
}

static void test_screen_24(void)
{
    struct tal_buf b;
    tal_make(&b, 800, 600, 3);
    struct ui_canvas c;
    ui_canvas_init(&c, &b.s);
    ui_fill_alpha(&c, (struct rect){ 0, 0, 800, 600 }, UI_SURFACE_BAR, 225);
    int ok = 0;
    for (uint32_t y = 0; y < 600; y += 7)
        for (uint32_t x = 0; x < 800; x++)
            ok += surface_get(&b.s, x, y) == tal_mix(tal_old(&b, x, y), UI_SURFACE_BAR, 225);
    CHECK_EQ(ok, 800 * 86);
    CHECK(surface_get(&b.s, 799, 599) == tal_mix(tal_old(&b, 799, 599), UI_SURFACE_BAR, 225));
    CHECK(tal_bytes_kept(&b));
    tal_free(&b);
}

static void test_scaled(void)
{
    /* A 4 x 3 source with 2 pixels of pitch padding holding a canary. */
    uint32_t sp[6 * 3];
    for (int y = 0; y < 3; y++)
        for (int x = 0; x < 6; x++)
            sp[y * 6 + x] = x < 4 ? (uint32_t)(0x100000 * (x + 1) + 0x10 * (y + 1)) : 0xABCDEFu;
    struct surface src;
    CHECK(surface_init(&src, sp, 4, 3, 24, 4));
    uint32_t dp[8 * 6];
    memset(dp, 0, sizeof(dp));
    struct surface dst;
    CHECK(surface_init(&dst, dp, 8, 6, 32, 4));
    struct ui_canvas c;
    ui_canvas_init(&c, &dst);
    /* 2x up: column dx takes ((2 dx + 1) 32768) >> 17 = (2 dx + 1) / 4. */
    ui_blit_scaled(&c, (struct rect){ 0, 0, 8, 6 }, &src, (struct rect){ 0, 0, 4, 3 });
    int ok = 0;
    for (int y = 0; y < 6; y++)
        for (int x = 0; x < 8; x++)
            ok += dp[y * 8 + x] == sp[((2 * y + 1) / 4) * 6 + (2 * x + 1) / 4];
    CHECK_EQ(ok, 48);
    CHECK_EQ(dp[0], 0x100010u);
    CHECK_EQ(dp[7 * 1 + 5 * 8], 0x400030u);
    /* Down, 4 -> 3 wide, 3 -> 2 high: step 87381 (x), 98304 (y); columns
     * 0, 1, 3, rows 0, 2 (hand: (2 d + 1) step >> 17). */
    memset(dp, 0, sizeof(dp));
    ui_blit_scaled(&c, (struct rect){ 1, 1, 3, 2 }, &src, (struct rect){ 0, 0, 4, 3 });
    CHECK_EQ(dp[1 * 8 + 1], sp[0 * 6 + 0]);
    CHECK_EQ(dp[1 * 8 + 2], sp[0 * 6 + 1]);
    CHECK_EQ(dp[1 * 8 + 3], sp[0 * 6 + 3]);
    CHECK_EQ(dp[2 * 8 + 3], sp[2 * 6 + 3]);
    /* A source rect past the source's right edge: clipped to columns 2-3,
     * never the padding's canary. */
    memset(dp, 0, sizeof(dp));
    ui_blit_scaled(&c, (struct rect){ 0, 0, 8, 6 }, &src, (struct rect){ 2, 0, 6, 3 });
    int canary = 0;
    for (int i = 0; i < 48; i++)
        canary += dp[i] == 0xABCDEFu;
    CHECK_EQ(canary, 0);
    CHECK_EQ(dp[0], sp[2]);
    CHECK_EQ(dp[7], sp[3]);
    /* The half blit: each pixel (a + b + c + d + 2) / 4 per channel. */
    uint32_t hp[4 * 2] = { 0x000000, 0x030303, 0xFF0000, 0xFF0001, 0x010101, 0x020202, 0x00FF00, 0x00FF02 };
    struct surface hs;
    CHECK(surface_init(&hs, hp, 4, 2, 16, 4));
    memset(dp, 0, sizeof(dp));
    ui_blit_half(&c, 3, 2, &hs, (struct rect){ 0, 0, 4, 2 });
    CHECK_EQ(dp[2 * 8 + 3], 0x020202u);         /* (0 + 3 + 1 + 2 + 2) / 4 = 2 */
    CHECK_EQ(dp[2 * 8 + 4], 0x808001u);         /* (510 + 2) / 4 = 128; (0 + 1 + 0 + 2 + 2) / 4 = 1 */
}

int main(void)
{
    printf("test_ui_alpha\n");
    RUN(test_mix);
    RUN(test_fill_blit);
    RUN(test_screen_24);
    RUN(test_scaled);
    return unit_report("test_ui_alpha");
}
