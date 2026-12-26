/* Unit tests for kernel/display/dock_core.c (1.6a R4-2c; docs/plans/1.6.md
 * C7 and R-13; the R4 pre-code report's section 6): the floating
 * taskbar's layout and magnify. Every expected number below was worked out
 * by hand from dock_core.h's rules (not by running the code):
 *   1. dp to px and the work area at 100 % and 125 %.
 *   2. The rest layout at 1024x768: the M, a separator and four tiles, a
 *      60 px clock: every rectangle, the bar centred.
 *   3. The targets at Small, Medium and Large, at 100 % and 125 %: the hot
 *      tile, +-1 and +-2 (tiles counted across the separator), the M and
 *      the separator never magnified.
 *   4. Magnified (instant): the hot tile's centre kept, the items moved
 *      outward, the bar's ends grown, tiles grown upward; dock_bounds.
 *   5. Hit-testing on the drawn rectangles (a point only a magnified tile
 *      covers; a point in a rest tile's place now in another tile).
 *   6. dock_hot_at: each tile's centre, a gap (the nearest drawn centre),
 *      the M, the clock, above the bar.
 *   7. The easing: e(0), e(1), e(7), e(13), e(14), monotonic.
 *   8. Animation: the sizes per tick, rounding half up both ways (growing
 *      and shrinking), retargeting mid-way from the current sizes, the
 *      anchor kept while the sizes go back, the rest layout after.
 *   9. Test boots (instant): no frames; dock_tick does nothing.
 *  10. Edge cases: a separator or the M as hot (none), too many items. */
#include <stdint.h>
#include <string.h>
#include "tests/unit/unit.h"
#include "kernel/display/dock_core.c"

#define TDC_M    DOCK_KIND_M
#define TDC_T    DOCK_KIND_TILE
#define TDC_S    DOCK_KIND_SEP

static const uint8_t tdc_kinds[6] = { TDC_M, TDC_S, TDC_T, TDC_T, TDC_T, TDC_T };

static void tdc_rect(struct rect r, int32_t x, int32_t y, int32_t w, int32_t h)
{
    CHECK_EQ(r.x, x);
    CHECK_EQ(r.y, y);
    CHECK_EQ(r.w, w);
    CHECK_EQ(r.h, h);
}

static void tdc_make(struct dock *d, int32_t step, bool instant)
{
    dock_init(d, 1024, 768, 4, step, instant);
    dock_set_items(d, tdc_kinds, 6, 60);
}

static void test_px_and_work_area(void)
{
    CHECK_EQ(dock_px(58, 4), 58);
    CHECK_EQ(dock_px(58, 5), 73);          /* (290 + 2) / 4 */
    CHECK_EQ(dock_px(14, 5), 18);          /* (70 + 2) / 4 */
    CHECK_EQ(dock_px(34, 6), 51);          /* (204 + 2) / 4 */
    CHECK_EQ(dock_work_h(768, 4), 696);
    CHECK_EQ(dock_work_h(600, 4), 528);
    CHECK_EQ(dock_work_h(800, 5), 709);    /* 800 - 18 - 73 */
}

static void test_rest_layout(void)
{
    struct dock d;
    tdc_make(&d, DOCK_STEP_MEDIUM, true);
    /* total = 8 + 44 + 8 + 1 + 4 x (8 + 34) + 12 + 60 + 12 = 313; x0 = (1024 - 313) / 2 = 355 */
    CHECK_EQ(d.rest_x0, 355);
    tdc_rect(d.bar, 355, 696, 313, 58);
    tdc_rect(d.item[0], 363, 703, 44, 44);         /* the M: 7 above and below */
    tdc_rect(d.item[1], 415, 712, 1, 26);          /* the separator: 16 above and below */
    tdc_rect(d.item[2], 424, 708, 34, 34);         /* tiles: 12 above and below */
    tdc_rect(d.item[3], 466, 708, 34, 34);
    tdc_rect(d.item[4], 508, 708, 34, 34);
    tdc_rect(d.item[5], 550, 708, 34, 34);
    tdc_rect(d.clock, 596, 696, 60, 58);
    tdc_rect(dock_bounds(&d), 355, 696, 313, 58);
}

static void test_targets(void)
{
    struct dock d;
    tdc_make(&d, DOCK_STEP_MEDIUM, true);
    /* Medium at 100 %: extra = 128 x 34 = 4352/256 px = 17 px; +-1: 8.5 -> 9; +-2: 3.4 -> 3 */
    CHECK_EQ(dock_target(&d, 3, 3), 51);
    CHECK_EQ(dock_target(&d, 2, 3), 43);
    CHECK_EQ(dock_target(&d, 4, 3), 43);
    CHECK_EQ(dock_target(&d, 5, 3), 37);
    CHECK_EQ(dock_target(&d, 0, 3), 44);           /* the M: never magnified */
    CHECK_EQ(dock_target(&d, 1, 3), 1);            /* the separator */
    CHECK_EQ(dock_target(&d, 5, 2), 34);           /* three tiles away */
    CHECK_EQ(dock_target(&d, 3, -1), 34);
    CHECK_EQ(dock_target(&d, 3, 1), 34);           /* a separator is no hot tile */
    /* Large: 205 x 34 = 6970 -> 27.2 -> 27 (61); +-1 13.6 -> 14 (48); +-2 5.4 -> 5 (39) */
    tdc_make(&d, DOCK_STEP_LARGE, true);
    CHECK_EQ(dock_target(&d, 2, 2), 61);
    CHECK_EQ(dock_target(&d, 3, 2), 48);
    CHECK_EQ(dock_target(&d, 4, 2), 39);
    /* Small: 64 x 34 = 2176 -> 8.5 -> 9 (43); +-1 4.25 -> 4 (38); +-2 1.7 -> 2 (36) */
    tdc_make(&d, DOCK_STEP_SMALL, true);
    CHECK_EQ(dock_target(&d, 4, 4), 43);
    CHECK_EQ(dock_target(&d, 5, 4), 38);
    CHECK_EQ(dock_target(&d, 2, 4), 36);
    /* Medium at 125 %: tile 43; extra 128 x 43 = 5504 -> 21.5 -> 22 (65); 10.75 -> 11 (54); 4.28 -> 4 (47) */
    dock_init(&d, 1280, 800, 5, DOCK_STEP_MEDIUM, true);
    dock_set_items(&d, tdc_kinds, 6, 70);
    CHECK_EQ(dock_target(&d, 3, 3), 65);
    CHECK_EQ(dock_target(&d, 2, 3), 54);
    CHECK_EQ(dock_target(&d, 5, 3), 47);
}

static void test_magnified_layout(void)
{
    struct dock d;
    tdc_make(&d, DOCK_STEP_MEDIUM, true);
    CHECK(dock_set_hot(&d, 3, 0));
    /* The hot tile's centre (doubled) at rest: 2 x 466 + 34 = 966; drawn 51 wide at (966 - 51) / 2 = 457. */
    tdc_rect(d.item[3], 457, 691, 51, 51);          /* grown upward from its rest bottom 742 */
    tdc_rect(d.item[2], 406, 699, 43, 43);          /* 457 - 8 - 43 */
    tdc_rect(d.item[1], 397, 712, 1, 26);           /* 406 - 8 - 1 */
    tdc_rect(d.item[0], 345, 703, 44, 44);          /* 397 - 8 - 44 */
    tdc_rect(d.item[4], 516, 699, 43, 43);          /* 457 + 51 + 8 */
    tdc_rect(d.item[5], 567, 705, 37, 37);          /* 516 + 43 + 8 */
    tdc_rect(d.clock, 616, 696, 60, 58);            /* 567 + 37 + 12 */
    tdc_rect(d.bar, 337, 696, 351, 58);             /* 345 - 8 to 616 + 60 + 12 */
    tdc_rect(dock_bounds(&d), 337, 691, 351, 63);
    /* The pointer at the hot tile's rest centre is still on it. */
    CHECK_EQ(dock_hit(&d, 483, 720), 3);
    CHECK(!dock_set_hot(&d, 3, 0));                 /* the same hot tile: nothing changes */
    CHECK(dock_set_hot(&d, -1, 0));
    tdc_rect(d.item[3], 466, 708, 34, 34);
    tdc_rect(d.bar, 355, 696, 313, 58);
    CHECK_EQ(d.anchor, -1);
}

static void test_hit(void)
{
    struct dock d;
    tdc_make(&d, DOCK_STEP_MEDIUM, true);
    CHECK_EQ(dock_hit(&d, 460, 695), -1);           /* above the bar at rest */
    CHECK_EQ(dock_hit(&d, 420, 720), -1);           /* the rest gap between the separator and a tile */
    CHECK_EQ(dock_hit(&d, 363, 703), 0);
    CHECK_EQ(dock_hit(&d, 415, 712), 1);
    dock_set_hot(&d, 3, 0);
    CHECK_EQ(dock_hit(&d, 460, 695), 3);            /* only the magnified tile covers it */
    CHECK_EQ(dock_hit(&d, 420, 720), 2);            /* now inside the grown tile 2 (406..448) */
    CHECK_EQ(dock_hit(&d, 512, 720), -1);           /* the gap 508..515 */
    CHECK_EQ(dock_hit(&d, 616, 720), -1);           /* the clock is no item */
}

static void test_hot_at(void)
{
    struct dock d;
    tdc_make(&d, DOCK_STEP_MEDIUM, true);
    CHECK_EQ(dock_hot_at(&d, 441, 725), 2);         /* each tile's rest centre */
    CHECK_EQ(dock_hot_at(&d, 483, 725), 3);
    CHECK_EQ(dock_hot_at(&d, 525, 725), 4);
    CHECK_EQ(dock_hot_at(&d, 567, 725), 5);
    CHECK_EQ(dock_hot_at(&d, 380, 725), -1);        /* the M */
    CHECK_EQ(dock_hot_at(&d, 620, 725), -1);        /* the clock */
    CHECK_EQ(dock_hot_at(&d, 483, 690), -1);        /* above the bar, no tile there */
    CHECK_EQ(dock_hot_at(&d, 461, 725), 2);         /* the rest gap 458..465: 2x + 1 = 923, 41 from tile 2's 882, 43 from tile 3's 966 */
    CHECK_EQ(dock_hot_at(&d, 463, 725), 3);         /* 927: 45 from 882, 39 from 966 */
    CHECK_EQ(dock_hot_at(&d, 461, 690), -1);        /* above the bar */
    dock_set_hot(&d, 3, 0);
    CHECK_EQ(dock_hot_at(&d, 470, 692), 3);         /* above the bar, on the risen tile */
    /* The gap 508..515 after magnify: x = 511: tile 3's drawn centre (doubled) 965, tile 4's 1075; 2x + 1 = 1023: tile 4 */
    CHECK_EQ(dock_hot_at(&d, 511, 725), 4);
    CHECK_EQ(dock_hot_at(&d, 509, 725), 3);         /* 2x + 1 = 1019: 54 from 965, 56 from 1075 */
}

static void test_ease(void)
{
    CHECK_EQ(dock_ease(0), 0);
    CHECK_EQ(dock_ease(1), 13065);                 /* 65536 - floor(65536 x 2197 / 2744) */
    CHECK_EQ(dock_ease(7), 57344);                 /* 65536 - 65536 x 343 / 2744 */
    CHECK_EQ(dock_ease(13), 65513);                /* 65536 - floor(65536 / 2744) */
    CHECK_EQ(dock_ease(14), 65536);
    CHECK_EQ(dock_ease(-3), 0);
    CHECK_EQ(dock_ease(99), 65536);
    for (int32_t k = 0; k < DOCK_EASE_TICKS; k++)
        CHECK(dock_ease(k) < dock_ease(k + 1));
}

static void test_animation(void)
{
    struct dock d;
    tdc_make(&d, DOCK_STEP_MEDIUM, false);
    CHECK(dock_set_hot(&d, 3, 100));
    CHECK_EQ(d.cur[3], 34);                         /* nothing moves at k = 0 */
    CHECK(d.moving);
    CHECK(dock_tick(&d, 101));
    CHECK_EQ(d.cur[3], 37);                         /* 34 + floor((17 x 13065 + 32768) / 65536) = 34 + 3 */
    CHECK(dock_tick(&d, 107));
    CHECK_EQ(d.cur[3], 49);                         /* 34 + floor(1007616 / 65536) = 34 + 15 */
    CHECK_EQ(d.cur[2], 42);                         /* 34 + floor(548864 / 65536) = 34 + 8 */
    CHECK_EQ(d.cur[5], 37);                         /* 34 + floor(204800 / 65536) = 34 + 3 */
    CHECK(!dock_tick(&d, 107));                     /* the same tick: no change */
    /* Retarget at 107 to tile 4, from the current sizes. */
    CHECK(dock_set_hot(&d, 4, 107));
    CHECK_EQ(d.from[3], 49);
    CHECK_EQ(d.from[4], 42);
    CHECK_EQ(d.to[4], 51);
    CHECK_EQ(d.to[3], 43);
    CHECK_EQ(d.to[2], 37);
    CHECK_EQ(d.anchor, 4);
    CHECK(dock_tick(&d, 108));
    CHECK_EQ(d.cur[4], 44);                         /* 42 + round(9 x 13065 / 65536 = 1.79) */
    CHECK_EQ(d.cur[3], 48);                         /* 49 + round(-1.20) */
    CHECK_EQ(d.cur[2], 41);                         /* 42 + round(-0.997) */
    /* The anchor (tile 4) keeps its rest centre: (2 x 508 + 34 - 44) / 2 = 503. */
    CHECK_EQ(d.item[4].x, 503);
    CHECK(dock_tick(&d, 121));
    CHECK_EQ(d.cur[4], 51);
    CHECK(!d.moving);
    CHECK(!dock_tick(&d, 130));
    /* Back to rest: shrinking rounds half up too (floor of a negative). */
    CHECK(dock_set_hot(&d, -1, 200));
    CHECK_EQ(d.anchor, 4);                          /* kept while the sizes go back */
    CHECK(dock_tick(&d, 201));
    CHECK_EQ(d.cur[4], 48);                         /* 51 + floor((-17 x 13065 + 32768) / 65536) = 51 - 3 */
    CHECK_EQ(d.item[4].x + d.item[4].x + d.cur[4] >= 1050 - 1 && d.item[4].x + d.item[4].x + d.cur[4] <= 1050, 1);
    CHECK(dock_tick(&d, 214));
    CHECK(!d.moving);
    CHECK_EQ(d.anchor, -1);
    tdc_rect(d.item[4], 508, 708, 34, 34);
    tdc_rect(d.bar, 355, 696, 313, 58);
}

static void test_instant(void)
{
    struct dock d;
    tdc_make(&d, DOCK_STEP_MEDIUM, true);
    CHECK(dock_set_hot(&d, 5, 50));
    CHECK_EQ(d.cur[5], 51);
    CHECK_EQ(d.cur[4], 43);
    CHECK_EQ(d.cur[3], 37);
    CHECK(!d.moving);
    CHECK(!dock_tick(&d, 51));
    CHECK(!dock_tick(&d, 99));
}

static void test_edges(void)
{
    struct dock d;
    uint8_t many[DOCK_ITEMS_MAX + 4];
    memset(many, TDC_T, sizeof many);
    many[0] = TDC_M;
    dock_init(&d, 1024, 768, 4, DOCK_STEP_MEDIUM, true);
    dock_set_items(&d, many, DOCK_ITEMS_MAX + 4, 60);
    CHECK_EQ(d.n, DOCK_ITEMS_MAX);
    tdc_make(&d, DOCK_STEP_MEDIUM, true);
    CHECK(!dock_set_hot(&d, 1, 0));                 /* the separator */
    CHECK_EQ(d.hot, -1);
    CHECK(!dock_set_hot(&d, 0, 0));                 /* the M */
    CHECK(!dock_set_hot(&d, 9, 0));                 /* out of range */
    CHECK_EQ(dock_hit(&d, 0, 0), -1);
    dock_set_items(&d, tdc_kinds, 0, 60);           /* no items: the bar holds the clock alone */
    tdc_rect(d.bar, 466, 696, 92, 58);              /* (1024 - (8 + 12 + 60 + 12)) / 2 */
}

int main(void)
{
    RUN(test_px_and_work_area);
    RUN(test_rest_layout);
    RUN(test_targets);
    RUN(test_magnified_layout);
    RUN(test_hit);
    RUN(test_hot_at);
    RUN(test_ease);
    RUN(test_animation);
    RUN(test_instant);
    RUN(test_edges);
    return unit_report("dock_core");
}
