/* Unit tests for kernel/display/compositor.c (1.3 stage 3; docs/plans/1.3.md,
 * C1): nothing composed or presented without damage; each damaged
 * rectangle drawn by every layer from the bottom up, clipped to it, then
 * presented, in the list's order; a rectangle off the screen ignored, one
 * inside another not composed twice; 33 rectangles become their bounding
 * rectangle; the list emptied by a pass; the layers' pixels inside the
 * rectangle only; the layer limit. 1.6a R3 (the speed-up): occlusion
 * (comp_occlude) leaves the back buffer equal, byte for byte, to a pass
 * without it, over 400 random passes with layers that mix with what is
 * under them, while the layers under it draw fewer pixels; it lasts one
 * pass, is refused past the last layer or when empty, and the occluding
 * layer and those above get the whole rectangle. The modules are included
 * directly. */
#include <stdint.h>
#include <string.h>
#include "tests/unit/unit.h"
#include "kernel/display/surface_core.c"
#include "kernel/display/ui_rect.c"
#include "kernel/display/compositor.c"

#define SW 64
#define SH 48

static uint8_t px[SH * SW * 4];
static struct surface back;
static struct compositor comp;

/* What happened, in order: 'a' or 'b' (a layer) or 'p' (present), with the rectangle. */
static char seq[256];
static struct rect seen[256];
static int events;

static void record(char what, struct rect r)
{
    if (events < 256) {
        seq[events] = what;
        seen[events] = r;
        events++;
    }
}

static int same(struct rect a, struct rect b)
{
    return a.x == b.x && a.y == b.y && a.w == b.w && a.h == b.h;
}

#define R(x, y, w, h) ((struct rect){ (x), (y), (w), (h) })

static void layer_a(void *ctx, struct surface *s, struct rect clip)
{
    (void)ctx;
    record('a', clip);
    surface_fill(s, clip, 0x112233u);                       /* the whole clip */
}

static void layer_b(void *ctx, struct surface *s, struct rect clip)
{
    (void)ctx;
    record('b', clip);
    struct rect box = ui_rect_intersect(R(10, 10, 20, 20), clip);   /* a box, clipped */
    surface_fill(s, box, 0xAABBCCu);
}

static void present(void *ctx, struct rect r)
{
    (void)ctx;
    record('p', r);
}

static void setup(void)
{
    memset(px, 0, sizeof(px));
    surface_init(&back, px, SW, SH, SW * 4, 4);
    comp_init(&comp, &back, present, 0);
    CHECK(comp_add_layer(&comp, layer_a, 0));
    CHECK(comp_add_layer(&comp, layer_b, 0));
    events = 0;
}

static void test_nothing(void)
{
    setup();
    CHECK(!comp_pending(&comp));
    CHECK_EQ(comp_compose(&comp), 0);
    CHECK_EQ(events, 0);
    CHECK_EQ(comp.passes, 0);
    comp_damage(&comp, R(-20, -20, 10, 10));                /* off the screen */
    comp_damage(&comp, R(5, 5, 0, 7));                      /* empty */
    CHECK(!comp_pending(&comp));
    CHECK_EQ(comp_compose(&comp), 0);
    CHECK_EQ(events, 0);
}

static void test_order(void)
{
    setup();
    comp_damage(&comp, R(0, 0, 8, 8));
    comp_damage(&comp, R(40, 30, 100, 100));                /* clipped to the screen */
    comp_damage(&comp, R(2, 2, 3, 3));                      /* inside the first: nothing */
    CHECK(comp_pending(&comp));
    CHECK_EQ(comp_compose(&comp), 2);
    CHECK_EQ(events, 6);
    CHECK(memcmp(seq, "abpabp", 6) == 0);
    CHECK(same(seen[0], R(0, 0, 8, 8)) && same(seen[1], R(0, 0, 8, 8)) && same(seen[2], R(0, 0, 8, 8)));
    CHECK(same(seen[3], R(40, 30, 24, 18)) && same(seen[5], R(40, 30, 24, 18)));
    CHECK(!comp_pending(&comp));                            /* the list is emptied */
    CHECK_EQ(comp_compose(&comp), 0);
    CHECK_EQ(events, 6);
    CHECK_EQ(comp.passes, 1);
    CHECK_EQ(comp.rects, 2);
}

static void test_full_list(void)
{
    setup();
    for (int i = 0; i < 33; i++)
        comp_damage(&comp, R(1 + i, 2 + (i % 3), 1, 1));
    CHECK_EQ(comp.damage.n, 1);
    CHECK_EQ(comp_compose(&comp), 1);
    CHECK_EQ(events, 3);
    CHECK(same(seen[2], R(1, 2, 33, 3)));
}

static void test_pixels(void)
{
    setup();
    comp_damage(&comp, R(5, 5, 10, 10));
    comp_compose(&comp);
    for (int y = 0; y < SH; y++)
        for (int x = 0; x < SW; x++) {
            uint32_t want = 0;
            if (x >= 5 && x < 15 && y >= 5 && y < 15)
                want = (x >= 10 && y >= 10) ? 0xAABBCCu : 0x112233u;
            if (surface_get(&back, (uint32_t)x, (uint32_t)y) != want) {
                CHECK(0);
                return;
            }
        }
    CHECK(1);
}

static void test_layer_limit(void)
{
    setup();
    for (int i = 2; i < COMP_LAYERS; i++)
        CHECK(comp_add_layer(&comp, layer_a, 0));
    CHECK(!comp_add_layer(&comp, layer_a, 0));
    CHECK_EQ(comp.n_layers, COMP_LAYERS);
}

/* ---- 1.6a R3: occlusion (comp_occlude) ---- */

/* Four layers as the desktop's: a picture by place (the wallpaper), a
 * layer that mixes with what is under it (the icons' edges), the
 * occluding layer (solid in OCC, mixing elsewhere, like a window and its
 * shadow) and a layer above that mixes too (the taskbar's translucency). */
static struct rect occ_box;
static uint32_t occ_draws[4];
static uint64_t occ_px[4];                  /* the pixels each layer drew */

static uint32_t occ_mix(uint32_t under, uint32_t top)
{
    return ((under & 0xFEFEFEu) >> 1) + ((top & 0xFEFEFEu) >> 1);
}

static void occ_each(struct surface *s, struct rect clip, int layer)
{
    occ_draws[layer]++;
    occ_px[layer] += (uint64_t)clip.w * (uint64_t)clip.h;
    for (int32_t y = clip.y; y < clip.y + clip.h; y++)
        for (int32_t x = clip.x; x < clip.x + clip.w; x++) {
            uint32_t v = surface_get(s, (uint32_t)x, (uint32_t)y), o;
            if (layer == 0)
                o = (uint32_t)(x * 2654435761u ^ y * 40503u) & 0xFFFFFFu;
            else if (layer == 1)
                o = (x + y) % 5 ? v : occ_mix(v, 0x00FF00u);
            else if (layer == 2)
                o = ui_rect_contains(occ_box, x, y) ? (uint32_t)(0x400000u + x * 3 + y * 257) : occ_mix(v, 0x000040u);
            else
                o = y % 3 ? v : occ_mix(v, 0xFFFFFFu);
            surface_fill(s, R(x, y, 1, 1), o);
        }
}

static void occ_l0(void *ctx, struct surface *s, struct rect c) { (void)ctx; occ_each(s, c, 0); }
static void occ_l1(void *ctx, struct surface *s, struct rect c) { (void)ctx; occ_each(s, c, 1); }
static void occ_l2(void *ctx, struct surface *s, struct rect c) { (void)ctx; occ_each(s, c, 2); }
static void occ_l3(void *ctx, struct surface *s, struct rect c) { (void)ctx; occ_each(s, c, 3); }
static void occ_present(void *ctx, struct rect r) { (void)ctx; (void)r; }

static uint8_t px2[SH * SW * 4];
static uint32_t occ_seed = 77u;

static int32_t occ_rnd(int32_t lo, int32_t hi)
{
    occ_seed = occ_seed * 1103515245u + 12345u;
    return lo + (int32_t)((occ_seed >> 8) % (uint32_t)(hi - lo + 1));
}

static void occ_setup(struct compositor *c, struct surface *s, uint8_t *mem)
{
    surface_init(s, mem, SW, SH, SW * 4, 4);
    comp_init(c, s, occ_present, 0);
    comp_add_layer(c, occ_l0, 0);
    comp_add_layer(c, occ_l1, 0);
    comp_add_layer(c, occ_l2, 0);
    comp_add_layer(c, occ_l3, 0);
}

/* Random damage and occluders, 400 passes: the back buffer with
 * occlusion equal, byte for byte, to the one without, after every pass;
 * the layers under it drew less. */
static void test_occlude_pixels(void)
{
    struct compositor ca, cb;
    struct surface sa, sb;
    for (size_t i = 0; i < sizeof(px); i++)
        px[i] = px2[i] = (uint8_t)(i * 31 + 7);
    occ_setup(&ca, &sa, px);
    occ_setup(&cb, &sb, px2);
    uint64_t with = 0, without = 0;
    for (int pass = 0; pass < 400; pass++) {
        occ_box = R(occ_rnd(-10, SW - 4), occ_rnd(-10, SH - 4), occ_rnd(1, 50), occ_rnd(1, 40));
        int n = occ_rnd(1, 4);
        for (int k = 0; k < n; k++) {
            struct rect d = R(occ_rnd(-8, SW - 2), occ_rnd(-8, SH - 2), occ_rnd(1, 40), occ_rnd(1, 30));
            comp_damage(&ca, d);
            comp_damage(&cb, d);
        }
        memset(occ_px, 0, sizeof(occ_px));
        comp_occlude(&ca, 2, occ_box);
        comp_compose(&ca);
        with += occ_px[0] + occ_px[1];
        memset(occ_px, 0, sizeof(occ_px));
        comp_compose(&cb);
        without += occ_px[0] + occ_px[1];
        CHECK(memcmp(px, px2, sizeof(px)) == 0);
        if (memcmp(px, px2, sizeof(px)) != 0)
            break;
    }
    CHECK(ca.occ_skips > 100);              /* the occluder met the damage often */
    CHECK_EQ(cb.occ_skips, 0);
    CHECK(with < without * 9 / 10);         /* the layers under it drew less */
}

/* Set for one pass only; refused past the last layer or when empty; the
 * occluding layer and those above get the whole rectangle, those under it
 * the pieces around it (in ui_rect_subtract's order). */
static void test_occlude_rules(void)
{
    struct compositor c;
    struct surface s;
    occ_setup(&c, &s, px);
    occ_box = R(10, 10, 20, 20);
    comp_damage(&c, R(0, 0, 40, 40));
    comp_occlude(&c, 2, occ_box);
    memset(occ_draws, 0, sizeof(occ_draws));
    comp_compose(&c);
    CHECK_EQ(occ_draws[0], 4);              /* above, below, left, right of the box */
    CHECK_EQ(occ_draws[1], 4);
    CHECK_EQ(occ_draws[2], 1);              /* the occluding layer: the whole rectangle */
    CHECK_EQ(occ_draws[3], 1);
    CHECK_EQ(c.occ_skips, 1);
    comp_damage(&c, R(0, 0, 40, 40));       /* the next pass: no occluder */
    memset(occ_draws, 0, sizeof(occ_draws));
    comp_compose(&c);
    CHECK_EQ(occ_draws[0], 1);
    CHECK_EQ(c.occ_skips, 1);
    comp_occlude(&c, 4, occ_box);           /* past the last layer: none */
    comp_damage(&c, R(0, 0, 40, 40));
    memset(occ_draws, 0, sizeof(occ_draws));
    comp_compose(&c);
    CHECK_EQ(occ_draws[0], 1);
    comp_occlude(&c, 2, R(10, 10, 0, 5));   /* empty: none */
    comp_damage(&c, R(0, 0, 40, 40));
    memset(occ_draws, 0, sizeof(occ_draws));
    comp_compose(&c);
    CHECK_EQ(occ_draws[0], 1);
    comp_occlude(&c, 2, R(0, 0, 64, 48));   /* the whole screen: nothing under it drawn */
    comp_damage(&c, R(5, 5, 9, 9));
    memset(occ_draws, 0, sizeof(occ_draws));
    comp_compose(&c);
    CHECK_EQ(occ_draws[0], 0);
    CHECK_EQ(occ_draws[2], 1);
    comp_occlude(&c, 2, R(50, 40, 5, 5));   /* not meeting the damage: drawn as before */
    comp_damage(&c, R(5, 5, 9, 9));
    memset(occ_draws, 0, sizeof(occ_draws));
    comp_compose(&c);
    CHECK_EQ(occ_draws[0], 1);
    CHECK_EQ(c.occ_skips, 2);
}

int main(void)
{
    printf("test_compositor\n");
    RUN(test_nothing);
    RUN(test_order);
    RUN(test_full_list);
    RUN(test_pixels);
    RUN(test_layer_limit);
    RUN(test_occlude_pixels);       /* 1.6a R3 */
    RUN(test_occlude_rules);
    return unit_report("test_compositor");
}
