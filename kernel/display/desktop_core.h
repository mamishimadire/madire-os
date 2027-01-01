#ifndef MADIRE_DISPLAY_DESKTOP_CORE_H
#define MADIRE_DISPLAY_DESKTOP_CORE_H

/*
 * The desktop's pictures and its memory plan, the pure part (1.3 stage 3;
 * host unit tests in tests/unit/test_ui_desktop.c; the kernel side is
 * desktop.c). tests/desktop_ref.py draws the same pictures from the rules
 * below, independently.
 *
 * 1.6a R1 (decisions Q1, Q2, Q6): the background is the Glow wallpaper
 * with the logo faint (WP_GLOW_LOGO_OPACITY) at wp_glow_logo_place's place;
 * the taskbar is translucent: below its 1 dp edge row the bar mixed
 * towards `surface.bar` by DESKTOP_BAR_ALPHA over what is under it, the
 * edge row towards `surface.bar.edge` likewise (ui_fx.h's translucent
 * fill); the M button gets a smooth 1 dp frame (ui_fx.h), radius 12 dp,
 * in white at DESKTOP_M_EDGE_ALPHA, around the cell below the edge row
 * shrunk by 4 dp on every side (m_edge), drawn after the state fills and
 * before the M; the M in the logo's six colours (ui_icon.h). The rules
 * below (stage 3b to 1.5) otherwise hold.
 * The background (the owner's decision in stage 3b, in place of the Design
 * Guide v0.2's section 6 composition): the wallpaper (wallpaper_core.h)
 * with the M logo alone, at the splash's place and size (splash_layout
 * with the console's scale and cell size; the logo's gradient as on the
 * splash). No wordmark, tagline or hint: no text lies on the wallpaper.
 *
 * The taskbar (Design Guide, section 10): bar = 40 dp along the bottom,
 * full width, in `surface.bar`; its top 1 dp row in `surface.bar.edge`;
 * the M button's cell the bar's first 40 x 40 dp, in its normal state
 * (nothing drawn under the M, so the bar shows); the M (24 dp) centred in
 * the cell (at (bar - P) / 2, rounded down, from its corner) in `accent`,
 * as ui_icon.h draws it; the clock "HH:MM" in the console's font in
 * `text`, its right edge 16 dp from the screen's, at y = the bar's top +
 * (bar - font height) / 2. The clock's box is the five cells. Sizes in
 * dp become pixels as (dp x s + 2) / 4. 1.3 stage 5: the M button's
 * states (the Design Guide, section 10; ui_menu.h's enum ui_m_state): on
 * hover, the cell below the bar's top edge line (from the edge's bottom to
 * the bar's bottom, the cell's width) filled in `surface.active`; pressed
 * and open, the same fill, then a 2 dp `accent` bar along the cell's
 * bottom (its last ui_px(2) rows); the M drawn on top. Normal draws
 * nothing under the M.
 *
 * Every drawing call paints only inside its clip, and each pixel gets the
 * same value whatever the clip (so a damaged rectangle drawn again gives
 * the pixels of the whole screen drawn at once).
 *
 * The background cache (docs/plans/1.3.md, C4; slot 506's third area,
 * VM_DESKTOP_BASE): a W x H surface in the framebuffer's format, pitch
 * W x bytes per pixel, in whole pages, with its page tables (one page
 * directory, the area being 1 GiB aligned, and one page table per 512
 * pages). It is planned when the desktop starts: it fits if the display's
 * pages in all (the back buffer's and slot 506's tables, already taken,
 * plus the cache's pages and tables) stay at or below a quarter of the
 * free pages counted then (FBPLAN_SHARE). Otherwise the background is
 * drawn again for every damaged rectangle.
 *
 * 1.6a R4-2c (docs/plans/1.6.md C7 and R-11 to R-13; the R4 pre-code
 * report's sections 5 and 6): the floating taskbar replaces the 40 dp bar
 * of the rules above. Its places come from dock_core.h (the layout's
 * `dock`): the bar 58 dp high, 14 dp above the bottom, sized to its items
 * and centred; the items the M button (44 dp, item 0), a separator (item
 * 1), then one tile per taskbar slot (ui_window.h's ui_wm_task_slots,
 * Files and Console first); the clock's box after them. `bar` is the band
 * the bar floats in: the screen's width, from the work area's bottom
 * (dock_work_h: 696 at 768) to the screen's bottom; nothing else lies in
 * it, so the work area, the windows and the dialogs keep using bar.y.
 * The drawing, in order: the bar's shadow (ui_fx.h's taskbar style,
 * radius 16 dp); the bar's shape (radius 16 dp, its corners smooth) in
 * `surface.bar` mixed at the glass strength over the backdrop (`bd`, the
 * frosted copy; ui_fx.h's struct ui_backdrop) where the layout has one,
 * else at DESKTOP_BAR_ALPHA over what the layers below drew; then the
 * bar's 1 dp smooth edge in `surface.bar.edge` at DESKTOP_BAR_ALPHA. The
 * M button: hover, pressed and open fill its shape (radius
 * DESKTOP_M_RADIUS dp) in `surface.active`, pressed and open add a 2 dp
 * `accent` line 16 dp wide centred on its bottom (the open dot's place);
 * then its 1 dp white edge at DESKTOP_M_EDGE_ALPHA (R-12) on the shape's
 * border and the M (24 dp) centred. The separator in `border`. The clock:
 * "HH:MM" (font, `text`) over the date (date_font, `text.muted`), each
 * right-aligned in the box; the box as wide as the wider of four of the
 * time font's widest digit and a colon and of the date's widest text (two
 * widest digits, a space, the widest month), as high as both lines, centred
 * in the bar. Magnify moves the M and the clock with the tiles
 * (desktop_dock_hot, desktop_dock_tick).
 *
 * 1.6a R4-3 (the owner's Q2): the App grid button, the dock's item after
 * the tiles (DOCK_KIND_APPS, 34 dp, never magnified; `apps_cell`): hover,
 * pressed and open as the M button's (its shape, radius 10 dp, filled in
 * `surface.active`; pressed and open add the 2 dp `accent` line, 12 dp
 * wide, centred 3 dp above its bottom), then the App grid icon (UI_ICON_APPS, 20 dp) in
 * `text`, centred.
 */

#include <stdbool.h>
#include <stdint.h>
#include "kernel/display/dock_core.h"
#include "kernel/display/font.h"
#include "kernel/display/surface_core.h"
#include "kernel/display/ui_fx.h"
#include "kernel/display/ui_menu.h"
#include "kernel/display/ui_theme.h"
#include "kernel/display/wallpaper_core.h"

#define DESKTOP_CLOCK_SIZE 6        /* "HH:MM" + NUL */
#define DESKTOP_DATE_SIZE  7        /* "31 Dec" + NUL (rtc_time.h's RTC_DATE_SIZE) */

/* 1.6a R4-2c: the dock's items before the taskbar's slots (the M button
 * and the separator), the M button's radius (dp), and the dock's items
 * for the slots at most (1.6a R4-3: less the App grid button after them). */
#define DESKTOP_DOCK_LEAD  2
#define DESKTOP_M_RADIUS   12
#define DESKTOP_DOCK_SLOTS (DOCK_ITEMS_MAX - DESKTOP_DOCK_LEAD - 1)

/* 1.6a R1: the taskbar's transparency (Medium, 0.88 of 256) and the M
 * button's edge (decision Q6; 1.6a S4b: the theme's: Dark white at 0.40,
 * Light navy at 0.50). */
#define DESKTOP_BAR_ALPHA    225
#define DESKTOP_M_EDGE_RGB   ui_theme_cur.edge
#define DESKTOP_M_EDGE_ALPHA ui_mixv(UI_X_M_EDGE)

struct desktop_layout {
    uint32_t width, height, scale;
    const struct font *font;        /* the clock's (desktop_layout_clock; 1.6a R2) */
    int64_t ls, lox, loy;           /* the faint logo (wallpaper_core.h's wp_glow_logo_place) */
    struct rect bar, m_cell, clock_box; /* 1.6a R4-2c: bar the band; m_cell and clock_box from the dock */
    struct rect m_edge;             /* 1.6a R1: the M button's edge (R4-2c: m_cell itself) */
    int32_t m_px;                   /* the M's box */
    int32_t m_x, m_y;
    /* 1.6a R4-2c: the floating taskbar. */
    struct dock dock;
    uint8_t kinds[DOCK_ITEMS_MAX];  /* the dock's items (enum dock_kind) */
    int32_t n_items;
    int32_t clock_w;
    const struct font *date_font;   /* the clock's second line */
    char date[DESKTOP_DATE_SIZE];   /* "" : no second line */
    const struct ui_backdrop *bd;   /* the bar's backdrop (0: over the layers below) */
    int64_t glass;                  /* the strength over bd */
    /* 1.6a R4-3: the App grid button (the dock's last item, from the
     * dock) and its state (drawn as the M button's: enum ui_m_state). */
    struct rect apps_cell;
    uint8_t apps;
};

/* The desktop's places on a width x height screen at scale step `scale`
 * with the console's font `f`. False if the splash has no layout there or
 * the logo or the clock does not fit above or in the taskbar. */
bool desktop_layout(struct desktop_layout *l, uint32_t width, uint32_t height, uint32_t scale,
                    const struct font *f);

/* 1.6a R2: the clock's box for font f (desktop_layout calls it with its
 * own font; the desktop again with the interface font): four of the widest
 * digit and a colon wide (5 x width for a bitmap font, as before), 16 dp
 * left of the screen's right edge, centred in the taskbar; f becomes the
 * layout's font, which draws the clock right-aligned in the box. */
void desktop_layout_clock(struct desktop_layout *l, const struct font *f);

/* 1.6a R4-2c: the clock's two fonts (time, date): the box as the rules
 * above say, and the dock laid out again (desktop_layout_clock(l, f) is
 * this with f for both). */
void desktop_layout_clock2(struct desktop_layout *l, const struct font *time_f, const struct font *date_f);

/* 1.6a R4-2c: the taskbar's slots (n tiles; more than fit are left out):
 * the dock's items [M, separator, n tiles, the App grid button (1.6a R4-3)]
 * laid out again at rest. Returns
 * how many tiles it holds. The tiles that fit: the bar at rest with every
 * tile's largest growth at the peak (the hot tile's and two on each side)
 * stays inside the screen less 14 dp at each end. */
int32_t desktop_layout_slots(struct desktop_layout *l, int32_t n);

/* After the dock moved (dock_set_hot, dock_tick, desktop_layout_slots):
 * m_cell, m_edge, the M's place and clock_box from it. */
void desktop_layout_sync(struct desktop_layout *l);

/* 1.6a R4-2c: everything the taskbar can draw with the dock as it is: the
 * bar's shadow and every item (a magnified tile rises above the bar). */
struct rect desktop_dock_extent(const struct desktop_layout *l);

/* 1.6a R4-2c: the hot tile from the pointer at (x, y) (dock_hot_at;
 * `inside` false: none) at tick now; true if the dock moved, and *dmg
 * then covers its extent before and after. */
bool desktop_dock_hot(struct desktop_layout *l, int32_t x, int32_t y, bool inside, uint64_t now, struct rect *dmg);

/* 1.6a R4-2c: the tile `slot` (-1: none) hot from the keyboard (Super+T's
 * focus), as desktop_dock_hot. */
bool desktop_dock_hot_slot(struct desktop_layout *l, int32_t slot, uint64_t now, struct rect *dmg);

/* 1.6a R4-2c: the magnify's easing at tick now (dock_tick); true if a
 * size changed, *dmg as desktop_dock_hot's. */
bool desktop_dock_tick(struct desktop_layout *l, uint64_t now, struct rect *dmg);

/* 1.6a R4-2c: the slot's tile as drawn ((0, 0, 0, 0) for none). */
struct rect desktop_dock_slot(const struct desktop_layout *l, int32_t slot);

/* 1.6a R4-2c: the slot of the tile under (x, y) by the drawn rectangles,
 * or -1. */
int32_t desktop_dock_slot_at(const struct desktop_layout *l, int32_t x, int32_t y);

/* 1.6a R3-1c: the area drawn again when the clock's text changes: the
 * taskbar's full height from d(8) left of the clock's box to the screen's
 * right edge. The box alone is too narrow: the interface font's glyphs
 * may reach past their advance (a time of the widest digits, "00:00",
 * fills the box, and the first 0's edge falls 1 px left of it). */
struct rect desktop_clock_damage(const struct desktop_layout *l);

/* 1.6a R3-1c: whether the taskbar clock and the file clock are held at
 * their first read for the whole boot: on a test boot of the desktop
 * (test=desktop or test=perf) unless clockrun is given, so no screen check
 * can change with the runner's speed; never on any other boot (the default
 * path a user boots keeps both clocks running). */
bool desktop_clock_held(bool desktop_test, bool clockrun);

/* Draws the background inside clip on s (a screen of the layout's size). */
void desktop_draw_background(struct surface *s, const struct desktop_layout *l, const struct wallpaper *wp,
                             struct rect clip);

/* Draws the taskbar inside clip, the clock showing `clock` (5 characters). */
void desktop_draw_taskbar(struct surface *s, const struct desktop_layout *l, struct rect clip,
                          const char *clock);

/* 1.3 stage 5: the same, the M button in state m (desktop_draw_taskbar is
 * this with UI_M_NORMAL). */
void desktop_draw_taskbar_m(struct surface *s, const struct desktop_layout *l, struct rect clip,
                            const char *clock, enum ui_m_state m);

struct desktop_cache_plan {
    uint32_t pitch;                 /* width x bytes per pixel */
    uint32_t pages;                 /* the cache's frames */
    uint32_t tables;                /* its page directory and page tables */
    uint32_t free_pages;            /* counted when the desktop starts */
    uint32_t share;                 /* free_pages / FBPLAN_SHARE */
    uint32_t display;               /* the display's pages in all, with the cache */
    uint32_t over;                  /* display - share when it does not fit, else 0 */
    bool fits;
};

/* The plan for a width x height cache at `bytes_per_pixel`, with
 * `display_pages` (the back buffer's pages and slot 506's tables) already
 * taken and `free_pages` free. Returns plan->fits. */
bool desktop_plan_cache(uint32_t width, uint32_t height, uint32_t bytes_per_pixel, uint32_t display_pages,
                        uint32_t free_pages, struct desktop_cache_plan *plan);

/*
 * 1.3 stage 4a: slot 506's third area holds, in a fixed order, the
 * background cache, the Console window's surface and the About window's
 * (docs/plans/1.3.md, C4), each planned when the desktop starts and mapped
 * only if it still fits: the items mapped so far lie one after the other
 * from VM_DESKTOP_BASE (page 0 of the area), a refused item takes no place,
 * and the area's tables are one page directory and one page table per 512
 * pages mapped (from page 0). An item fits if the display's pages in all
 * (the back buffer's and slot 506's first tables, already taken, plus every
 * page and table of the area with it) stay at or below a quarter of the
 * free pages counted when the desktop starts (FBPLAN_SHARE). For the cache
 * alone this is desktop_plan_cache's rule.
 */
struct desktop_area {
    uint32_t taken;             /* the back buffer's pages and slot 506's tables */
    uint32_t free_pages;        /* counted when the desktop starts */
    uint32_t share;             /* free_pages / FBPLAN_SHARE */
    uint32_t pages;             /* the area's pages mapped so far */
};

struct desktop_area_item {
    uint32_t pages;             /* asked */
    uint32_t first;             /* its first page in the area (if it fits) */
    uint32_t tables;            /* the area's tables it adds (if it fits) */
    uint32_t display;           /* the display's pages in all with it */
    uint32_t over;              /* display - share if it does not fit, else 0 */
    bool fits;
};

/* An empty area with `taken` pages taken and `free_pages` free. */
void desktop_area_init(struct desktop_area *a, uint32_t taken, uint32_t free_pages);

/* The pages of a surface: width x bytes per pixel x height bytes, in whole pages. */
uint32_t desktop_surface_pages(uint32_t width, uint32_t height, uint32_t bytes_per_pixel);

/* 1.5 stage 9 (docs/plans/1.5.md, C4): the surface of a w x h window: its
 * own size; for a resizable window the largest it can become, the screen's
 * width by the area above the taskbar (bar_y rows), each side at least its
 * own. */
void desktop_surface_size(bool resizable, uint32_t w, uint32_t h, uint32_t screen_w, uint32_t bar_y,
                          uint32_t *sw, uint32_t *sh);

/* Plans an item of `pages` pages after the ones mapped; returns it->fits. */
bool desktop_area_plan(const struct desktop_area *a, uint32_t pages, struct desktop_area_item *it);

/* The item (planned and fitting) is mapped: the area grows by its pages. */
void desktop_area_take(struct desktop_area *a, const struct desktop_area_item *it);

#endif
