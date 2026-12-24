/* Unit tests for 1.6a R3's grouped copies in kernel/display/surface_core.c
 * (the compositor speed-up, docs/plans/1.6.md R-10; the owner's go on
 * R3's pre-code report, Q6): surface_blit and surface_fill against R2's
 * own code (tests/unit/surface_blit_r2.h, copied verbatim), byte for byte
 * over the whole buffer (the pixels outside the rectangle, the padding of
 * each row and the canaries after the last row included), with a fixed
 * seed: every pair of pixel sizes; odd and even widths; bases off by 0 to
 * 3 bytes; pitches with padding; rectangles clipped on every side and
 * negative places; a source whose fourth bytes are not 0 (the copy stores
 * them 0); copies within one buffer, overlapping either way (they keep
 * R2's pixel-by-pixel order). The modules are included directly. */
#include <stdint.h>
#include <string.h>
#include "tests/unit/unit.h"
#include "kernel/display/surface_core.c"
#include "tests/unit/surface_blit_r2.h"

#define ARENA 16384
#define CASES 20000

static uint8_t src_mem[ARENA + 8], dst_new[ARENA + 8], dst_old[ARENA + 8];
static uint32_t seed = 0x1D3A5u;

static uint32_t rnd(void)
{
    seed ^= seed << 13;
    seed ^= seed >> 17;
    seed ^= seed << 5;
    return seed;
}

static int32_t rnd_in(int32_t lo, int32_t hi)     /* lo..hi inclusive */
{
    return lo + (int32_t)(rnd() % (uint32_t)(hi - lo + 1));
}

static void noise(uint8_t *p, uint32_t n)
{
    for (uint32_t i = 0; i < n; i++)
        p[i] = (uint8_t)rnd();
}

/* A random surface in mem: base 0-3 bytes in, w x h, pitch with 0-7 bytes
 * of padding, bpp 3 or 4 (forced when want != 0). */
static void random_surface(struct surface *s, uint8_t *mem, uint32_t want)
{
    uint32_t bpp = want ? want : (rnd() & 1) ? 4u : 3u;
    uint32_t w = (uint32_t)rnd_in(1, 48), h = (uint32_t)rnd_in(1, 16);
    uint32_t pitch = w * bpp + (uint32_t)rnd_in(0, 7);
    uint32_t off = (uint32_t)rnd_in(0, 3);
    CHECK(surface_init(s, mem + off, w, h, pitch, bpp));
}

static int blits_4to4_odd, blits_4to3, blits_same;

static void one_blit(void)
{
    struct surface src = { 0 }, dn = { 0 }, dold = { 0 };   /* zeroed for gcc 13 */
    random_surface(&src, src_mem, 0);
    noise(src_mem, sizeof(src_mem));
    noise(dst_new, sizeof(dst_new));
    memcpy(dst_old, dst_new, sizeof(dst_new));
    uint32_t want = (rnd() % 3 == 0) ? 0u : src.bytes_per_pixel == 4 ? ((rnd() & 1) ? 4u : 3u) : 0u;
    uint32_t keep = seed;
    random_surface(&dn, dst_new, want);
    seed = keep;
    random_surface(&dold, dst_old, want);      /* the same shape, in the other buffer */
    int32_t sx = rnd_in(-8, (int32_t)src.width + 4), sy = rnd_in(-6, (int32_t)src.height + 3);
    int32_t dx = rnd_in(-8, (int32_t)dn.width + 4), dy = rnd_in(-6, (int32_t)dn.height + 3);
    int32_t w = rnd_in(-2, 52), h = rnd_in(-2, 18);
    if (src.bytes_per_pixel == 4 && dn.bytes_per_pixel == 4 && (w & 1))
        blits_4to4_odd++;
    if (src.bytes_per_pixel == 4 && dn.bytes_per_pixel == 3)
        blits_4to3++;
    surface_blit(&dn, dx, dy, &src, sx, sy, w, h);
    sbr_surface_blit(&dold, dx, dy, &src, sx, sy, w, h);
    CHECK(memcmp(dst_new, dst_old, sizeof(dst_new)) == 0);
}

/* Within one buffer: the source and the destination the same surface,
 * the rectangles overlapping or not. */
static void one_blit_same(void)
{
    struct surface sn = { 0 }, so = { 0 };   /* zeroed for gcc 13 */
    noise(dst_new, sizeof(dst_new));
    memcpy(dst_old, dst_new, sizeof(dst_new));
    uint32_t keep = seed;
    random_surface(&sn, dst_new, 4);
    seed = keep;
    random_surface(&so, dst_old, 4);
    int32_t sx = rnd_in(0, (int32_t)sn.width - 1), sy = rnd_in(0, (int32_t)sn.height - 1);
    int32_t dx = sx + rnd_in(-3, 3), dy = sy + rnd_in(-1, 1);
    int32_t w = rnd_in(1, 48), h = rnd_in(1, 16);
    blits_same++;
    surface_blit(&sn, dx, dy, &sn, sx, sy, w, h);
    sbr_surface_blit(&so, dx, dy, &so, sx, sy, w, h);
    CHECK(memcmp(dst_new, dst_old, sizeof(dst_new)) == 0);
}

static void one_fill(void)
{
    struct surface sn = { 0 }, so = { 0 };   /* zeroed for gcc 13 */
    noise(dst_new, sizeof(dst_new));
    memcpy(dst_old, dst_new, sizeof(dst_new));
    uint32_t keep = seed;
    random_surface(&sn, dst_new, 0);
    seed = keep;
    random_surface(&so, dst_old, 0);
    struct rect r = { rnd_in(-6, (int32_t)sn.width + 2), rnd_in(-4, (int32_t)sn.height + 2), rnd_in(-2, 56),
                      rnd_in(-2, 20) };
    uint32_t rgb = rnd();                      /* the top byte set too: the fill drops it */
    surface_fill(&sn, r, rgb);
    sbr_surface_fill(&so, r, rgb);
    CHECK(memcmp(dst_new, dst_old, sizeof(dst_new)) == 0);
}

static void test_blit_random(void)
{
    int before = unit_failures;
    for (int i = 0; i < CASES && unit_failures - before < 5; i++)
        one_blit();
    CHECK(blits_4to4_odd > 1000);              /* the odd last pixel, many times */
    CHECK(blits_4to3 > 1000);                  /* the 3-byte present's groups and tail */
}

static void test_blit_same_buffer(void)
{
    int before = unit_failures;
    for (int i = 0; i < CASES / 4 && unit_failures - before < 5; i++)
        one_blit_same();
    CHECK(blits_same == CASES / 4);
}

static void test_fill_random(void)
{
    int before = unit_failures;
    for (int i = 0; i < CASES / 2 && unit_failures - before < 5; i++)
        one_fill();
}

/* Every width from 1 to 13 from 4-byte pixels into 4- and 3-byte rows,
 * each base offset: the pair loop's and the group loop's ends. */
static void test_blit_widths(void)
{
    for (uint32_t bpp = 3; bpp <= 4; bpp++)
        for (uint32_t off = 0; off < 4; off++)
            for (int32_t w = 1; w <= 13; w++) {
                /* Zeroed: gcc 13 (Actions) cannot see surface_init set them. */
                struct surface src = { 0 }, dn = { 0 }, dold = { 0 };
                noise(src_mem, sizeof(src_mem));
                noise(dst_new, sizeof(dst_new));
                memcpy(dst_old, dst_new, sizeof(dst_new));
                CHECK(surface_init(&src, src_mem + (3 - off), 16, 2, 16 * 4 + 1, 4));
                CHECK(surface_init(&dn, dst_new + off, 16, 2, 16 * bpp + 3, bpp));
                CHECK(surface_init(&dold, dst_old + off, 16, 2, 16 * bpp + 3, bpp));
                surface_blit(&dn, 1, 0, &src, 0, 0, w, 2);
                sbr_surface_blit(&dold, 1, 0, &src, 0, 0, w, 2);
                CHECK(memcmp(dst_new, dst_old, sizeof(dst_new)) == 0);
                CHECK_EQ(surface_get(&dn, (uint32_t)w, 1), surface_get(&src, (uint32_t)w - 1, 1));
            }
}

int main(void)
{
    printf("test_blit_fast\n");
    RUN(test_blit_widths);
    RUN(test_blit_random);
    RUN(test_blit_same_buffer);
    RUN(test_fill_random);
    return unit_report("test_blit_fast");
}
