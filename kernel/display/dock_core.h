#ifndef MADIRE_DISPLAY_DOCK_CORE_H
#define MADIRE_DISPLAY_DOCK_CORE_H

/*
 * The floating taskbar's layout and magnify, the pure part (1.6a R4-2c;
 * docs/plans/1.6.md C7 and R-13, the R4 pre-code report's section 6; host
 * unit tests in tests/unit/test_dock_core.c; drawn by ui_window.c's
 * taskbar and desktop_core.c's bar). tests/desktop_ref.py's Dock follows
 * the same rules.
 *
 * Sizes in dp become pixels as (dp x s + 2) / 4 (s: 4, 5, 6, 8 for 100,
 * 125, 150, 200 %), as everywhere in the toolkit.
 *
 * The bar: DOCK_BAR_H dp high, its bottom DOCK_BAR_BOTTOM dp above the
 * screen's bottom (so the work area is the screen's height less
 * DOCK_BAR_H + DOCK_BAR_BOTTOM dp: 696 at 768), radius 16 dp, sized to
 * its contents and centred. Inside, left to right: DOCK_PAD_L dp, the
 * items with DOCK_GAP dp between them, DOCK_CLOCK_GAP dp, the clock's box
 * (clock_w pixels, given by the caller), DOCK_PAD_R dp. An item is the M
 * button (44 dp square), a tile (34 dp square), a separator (1 x 26 dp)
 * or (1.6a R4-3) the App grid button (34 dp square, never magnified);
 * each is centred in the bar's height at rest.
 *
 * Magnify (only tiles magnify; the M button and separators keep their
 * size): with the peak step p (in 1/256: Small 320, Medium 384, Large
 * 461), extra = (p - 256) x the tile's pixels, in 1/256 pixel. The hot
 * tile gets the whole extra, the tiles next to it (counting tiles only,
 * across separators) 128/256 of it, the next ones 51/256; each rounded
 * half up to whole pixels (Medium at 100 %: 51, 43, 37). A magnified tile
 * grows upward from its rest bottom and widens about its centre. The
 * anchor tile (the hot one, or the last hot one while the sizes go back)
 * keeps its rest centre, so the pointer never slips off it; the items on
 * its left move left by the growth of the items between, those on its
 * right move right, and the bar's ends grow outward to wrap them. With
 * every size at rest the layout is the rest layout (centred).
 *
 * Easing (time-based, integer): DOCK_EASE_TICKS ticks; e(k) = 65536 -
 * floor(65536 (N - k)^3 / N^3) for k = 0..N (ease-out cubic); a size is
 * from + floor(((to - from) e + 32768) / 65536). A new hot tile mid-way
 * starts from the current sizes. With `instant` (test boots) the sizes
 * jump to their targets at once, so every screen is deterministic.
 *
 * Hit-testing uses the drawn (magnified) rectangles; dock_hot_at picks the
 * tile whose drawn columns hold x while y is over the bar's rows or a
 * drawn tile.
 */

#include <stdbool.h>
#include <stdint.h>
#include "kernel/display/surface_core.h"

#define DOCK_ITEMS_MAX   24
#define DOCK_BAR_H       58
#define DOCK_BAR_BOTTOM  14
#define DOCK_RADIUS      16
#define DOCK_PAD_L       8
#define DOCK_PAD_R       12
#define DOCK_GAP         8
#define DOCK_CLOCK_GAP   12
#define DOCK_M_DP        44
#define DOCK_TILE_DP     34
#define DOCK_SEP_W_DP    1
#define DOCK_SEP_H_DP    26
#define DOCK_EASE_TICKS  14
#define DOCK_STEP_SMALL  320
#define DOCK_STEP_MEDIUM 384
#define DOCK_STEP_LARGE  461

/* 1.6a R4-3: DOCK_KIND_APPS, the App grid button after the tiles (the
 * owner's Q2): DOCK_TILE_DP square like a tile, but it never magnifies
 * (as the M button). */
enum dock_kind { DOCK_KIND_M, DOCK_KIND_TILE, DOCK_KIND_SEP, DOCK_KIND_APPS };

struct dock {
    /* Set by dock_init and dock_set_items. */
    int32_t screen_w, screen_h;
    uint32_t s;
    int32_t step;                   /* the peak, in 1/256 */
    bool instant;
    int32_t n;
    uint8_t kind[DOCK_ITEMS_MAX];
    int32_t clock_w;
    /* The rest layout (pixels). */
    int32_t rest_w[DOCK_ITEMS_MAX];     /* width = height for the M and tiles */
    int32_t rest_cx2[DOCK_ITEMS_MAX];   /* the item's centre x, doubled */
    int32_t bar_y, bar_h, bar_bottom;   /* bar_bottom: one past its last row */
    int32_t rest_x0;                /* the bar's left edge at rest */
    /* Magnify state: sizes of every item (pixels). */
    int32_t cur[DOCK_ITEMS_MAX], from[DOCK_ITEMS_MAX], to[DOCK_ITEMS_MAX];
    int32_t hot;                    /* -1: none */
    int32_t anchor;                 /* the tile whose centre stays; -1: rest layout */
    uint64_t t0;
    bool moving;
    /* The layout as drawn (dock_layout). */
    struct rect item[DOCK_ITEMS_MAX];
    struct rect bar, clock;
    /* 1.6a R4-2c: dock_bounds as last laid out, and each item's size when
     * it is the hot tile (dock_target(d, i, i); set by dock_set_items), so
     * a reader needs no call. */
    struct rect bounds;
    int32_t peak[DOCK_ITEMS_MAX];
};

int32_t dock_px(int32_t dp, uint32_t s);

/* The work area's height: the screen's less the bar and its gap. */
int32_t dock_work_h(int32_t screen_h, uint32_t s);

void dock_init(struct dock *d, int32_t screen_w, int32_t screen_h, uint32_t s, int32_t step, bool instant);

/* The items (n at most DOCK_ITEMS_MAX; more are ignored) and the clock's
 * width in pixels; every size goes back to rest at once, no hot tile. */
void dock_set_items(struct dock *d, const uint8_t *kinds, int32_t n, int32_t clock_w);

/* The target size of item i with tile `hot` hot (-1: none). */
int32_t dock_target(const struct dock *d, int32_t i, int32_t hot);

/* e(k) in 1/65536 (k clamped to 0..DOCK_EASE_TICKS). */
uint32_t dock_ease(int32_t k);

/* Make `hot` the hot tile (-1: none; anything not a tile counts as none)
 * at tick `now`; returns true if a size target changed. */
bool dock_set_hot(struct dock *d, int32_t hot, uint64_t now);

/* Advance the easing to tick `now`; returns true if a size changed. */
bool dock_tick(struct dock *d, uint64_t now);

/* Lay the items out from the current sizes (fills item[], bar, clock). */
void dock_layout(struct dock *d);

/* The item under (x, y) by the drawn rectangles, or -1. */
int32_t dock_hit(const struct dock *d, int32_t x, int32_t y);

/* The tile to make hot for a pointer at (x, y), or -1. */
int32_t dock_hot_at(const struct dock *d, int32_t x, int32_t y);

/* Everything dock_layout drew: the bar and every item (tiles may rise
 * above the bar). */
struct rect dock_bounds(const struct dock *d);

#endif
