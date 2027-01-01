#ifndef MADIRE_DISPLAY_UI_DESKICONS_H
#define MADIRE_DISPLAY_UI_DESKICONS_H

/*
 * The desktop's icons, the pure part (1.5 stage 15b; docs/plans/1.5.md,
 * C7, notes (12)(a), (14), (16) and the S15b decisions D6-D8; host unit
 * tests in tests/unit/test_desktop_icons.c; the kernel side is
 * files_app.c, which reads /home/user/Desktop; ui_deskdraw.h draws them;
 * tests/desktop_ref.py follows the same rules). Pure: no file access,
 * drawing, printing or panics; part of the toolkit (TOOLKIT_SRCS), so the
 * host tools draw the same icons.
 *
 * Icon 0 is the Trash (fixed, always first); icon k (k >= 1) is the
 * Desktop folder's item k - 1 in Files' order (folders first, by name;
 * hidden files never shown). The icons lie in cells of 92 x 82 dp, 10 dp
 * apart (1.6a R3, the Design Guide v0.3's column: Files' 96 x 88 dp grid
 * cells, touching, 8 dp in, before), in columns from the top left of the
 * area above the taskbar, 20 dp in from its left and right edges and 22
 * dp from its top and bottom: icon i in column i / rows, row i % rows,
 * where rows and columns are the whole cells that fit between those
 * margins with their gaps (n cells take n x 92 + (n - 1) x 10 dp across;
 * at least one each); a point in a gap is on no icon. Only the
 * icons that fit are shown (C7: the rest only in Files), and at most
 * DESK_ICONS_MAX. A place in dp is ui_draw.h's ui_px: (dp x s + 2) / 4.
 *
 * Selection (D6, as Files' grid, ui_list.h's rules): a click on an icon
 * selects it alone; with Ctrl it toggles that icon; with Shift it selects
 * the icons from the anchor (the last icon clicked without Shift) to it,
 * in icon order; a click on no icon clears the selection (with Shift or
 * Ctrl it changes nothing). The cursor (the focused icon) is the last icon
 * clicked or moved to; the ring shows only after the keyboard moved it.
 * Box selection: the icons whose cells meet the band are selected (with
 * Ctrl added to the selection the band started from).
 * The keys (desk_icons_key, pressed, no Alt): Up and Down move the cursor
 * within its column, Left and Right to the neighbouring column (the same
 * row; to the last icon of a shorter last column), Home to icon 0, End to
 * the last icon; the icon moved to is selected alone (with Shift the
 * icons from the anchor to it), the ring on. With no icon focused yet, an
 * arrow, Home or End focuses icon 0. Enter opens the focused icon if it
 * is selected (DESK_KEY_OPEN; with nothing selected the key is not the
 * icons': DESK_KEY_NONE; since 1.6 stage 2 files_app.c takes it and opens
 * nothing, where before desktop.c opened the Console window).
 *
 * 1.6a D1 (docs/plans/1.6.md R-18): the icons can be moved, so an icon's
 * cell comes from `cells` (null: icon i in cell i, everything above
 * unchanged). Everything goes by the icons' cells: hit testing, the band,
 * Shift's range (the icons whose cells lie from the anchor's cell to the
 * clicked one's, in cell order: column by column), and the keys by place:
 * Up and Down to the nearest icon above or below in the same column (none:
 * the cursor stays); Left and Right to the nearest column that has an
 * icon on that side, there to the icon whose row is nearest (ties: the
 * upper one); Home to the icon in the first cell, End to the icon in the
 * last; with no icon focused, an arrow focuses the icon in the first
 * cell. With the icons packed (cell i) every rule gives what it gave
 * before D1.
 *
 * 1.6a D2 (docs/plans/1.6.md R-18; the owner's GO on D2's pre-code report,
 * 31 Dec 2026): the icons have a size (desk_size_def; Medium, every rule
 * and picture above, the default):
 *   Large:  cells 115 x 102 dp, the icon 55 dp, 8 dp down, its name 70 dp;
 *   Medium: cells  92 x  82 dp, the icon 44 dp, 6 dp down, its name 56 dp;
 *   Small:  cells  74 x  66 dp, the icon 35 dp, 5 dp down, its name 45 dp;
 * the gap (10 dp) and the margins are every size's. While `hidden` is set
 * (Show desktop icons off) no icon is shown, the Trash neither (n is 0),
 * so none is hit, selected or moved to.
 * With `at` (Align icons to grid off) icon i's cell lies where at[i] says,
 * in dp from the area's top left (x < 0: not shown), and everything goes
 * by the cells' places instead of the grid: hit testing and the band by
 * their rectangles; "in cell order" is by the grid column nearest the
 * place, then from the top, then from the left; Up and Down go to the
 * nearest icon above or below whose cell overlaps the cursor's across
 * (ties: the nearer across, then the lower number); Left and Right to the
 * icon at least half a cell on that side with the smallest distance across
 * plus twice that down (ties: the upper one, then the lower number).
 * A place's pixel (desk_icons_px, down with `down`): whole grid steps as
 * the grid's own pixels, the rest through di_px, so a place on the grid is
 * on the grid's pixel at every scale; desk_icons_dp is its inverse (the
 * nearest dp).
 */

#include <stdbool.h>
#include <stdint.h>
#include "kernel/display/surface_core.h"

#define DESK_ICONS_MAX     128u         /* the Trash and at most 127 items of the Desktop folder */
/* 1.6a D2: Medium's cell (the other sizes': desk_size_def) */
#define DESK_CELL_W_DP     92           /* 1.6a R3: 96 x 88, touching, 8 dp in, before */
#define DESK_CELL_H_DP     82
#define DESK_GAP_DP        10
#define DESK_MARGIN_X_DP   20
#define DESK_MARGIN_Y_DP   22

/* 1.6a D2: the icons' sizes (Medium 0: what a zeroed state means). */
enum desk_size { DESK_SIZE_MEDIUM, DESK_SIZE_LARGE, DESK_SIZE_SMALL, DESK_SIZES };
struct desk_size_def {
    int16_t cell_w, cell_h, icon, icon_y, label_y;     /* dp */
};
/* Size z's measures (Medium's for an unknown one). */
const struct desk_size_def *desk_size_def(uint32_t z);

/* A place in dp from the area's top left; x < 0: no place (1.6a D1). */
struct desk_place {
    int16_t x, y;
};

struct desk_icons {
    uint32_t scale;
    struct rect area;                   /* the screen above the taskbar */
    uint32_t rows, cols;                /* the cells that fit */
    uint32_t n;                         /* the icons shown (icon 0 the Trash) */
    uint32_t items;                     /* the Desktop folder's items (some may not fit) */
    uint8_t sel[DESK_ICONS_MAX];
    int32_t cursor, anchor;             /* -1: none */
    bool ring;
    int32_t drop;                       /* a drag's target icon (drawn as Files' drop target), or -1 */
    /* 1.6a D1: icon i's cell (col x rows + row, ui_desklayout.h's
     * desk_layout_arrange; 0xFFFF: not shown), n of them, each icon its
     * own cell; null: icon i in cell i (the packed grid). */
    const uint16_t *cells;
    /* 1.6a D2: the size (enum desk_size), Show desktop icons off, and with
     * Align icons to grid off each icon's place (null: the cells above). */
    uint8_t size;
    bool hidden;
    const struct desk_place *at;
};

/* 1.6a D2: the pixel, from the area's left (down: top) edge, of a place's
 * x (y) in dp at size z and scale s, and the place nearest a pixel. */
int32_t desk_icons_px(uint32_t z, uint32_t s, bool down, int32_t dp);
int32_t desk_icons_dp(uint32_t z, uint32_t s, bool down, int32_t px);
/* The largest place whose cell still lies inside an area `px` pixels wide
 * (tall with `down`); 0 if none does. */
int32_t desk_icons_max(uint32_t z, uint32_t s, bool down, int32_t px);

/* d for the area at scale s with `items` items of the Desktop folder:
 * its cells, the icons shown, nothing selected, no cursor, no drop (1.6a
 * D2: Medium, shown, on the grid). */
void desk_icons_init(struct desk_icons *d, struct rect area, uint32_t s, uint32_t items);

/* The same icons again after the folder was read again with `items`
 * items (1.6a D2: or another size, or hidden or shown): the cells and the
 * count follow; the selection of icons that no
 * longer exist is dropped; the cursor and the anchor stay if they still
 * exist (else -1). */
void desk_icons_resize(struct desk_icons *d, uint32_t items);

/* Icon i's cell (empty if it is not shown). */
struct rect desk_icons_cell(const struct desk_icons *d, uint32_t i);

/* The icon whose cell holds (x, y), or -1. */
int32_t desk_icons_at(const struct desk_icons *d, int32_t x, int32_t y);

/* A click on icon i (-1: on no icon) with mods (drivers/keyboard/
 * scancode.h's KEY_SHIFT, KEY_CTRL); true if the selection, the cursor or
 * the ring changed. */
bool desk_icons_click(struct desk_icons *d, int32_t i, uint8_t mods);

/* Every icon selected but the Trash (Ctrl+A: the items, as Files' Ctrl+A
 * selects every item; the Trash is not an item). */
void desk_icons_select_all(struct desk_icons *d);

/* The band from (ax, ay) to (bx, by) (screen pixels, either order, each
 * corner inclusive): sel[i] = the cell meets it, or base[i] with `add`. */
void desk_icons_band(struct desk_icons *d, int32_t ax, int32_t ay, int32_t bx, int32_t by, const uint8_t *base,
                     bool add);

/* The band's rectangle (as desk_icons_band reads it). */
struct rect desk_icons_band_rect(int32_t ax, int32_t ay, int32_t bx, int32_t by);

/* The icons selected; and of them the items (the Trash not counted). */
uint32_t desk_icons_nsel(const struct desk_icons *d);
uint32_t desk_icons_nitems(const struct desk_icons *d);

enum desk_key_result { DESK_KEY_NONE, DESK_KEY_MOVED, DESK_KEY_OPEN };

/* A key pressed (keycode, flags: KEY_SHIFT, KEY_CTRL, KEY_ALT) for the
 * icons (the rules above). */
enum desk_key_result desk_icons_key(struct desk_icons *d, uint8_t keycode, uint8_t flags);

/* 1.6 stage 2: type-to-select (docs/plans/1.6.md, C2 item 1, decision 12,
 * proposal (a)). desk_icons_type_key: the character a pressed key selects
 * by, lower case: a letter or a digit (KEY_CHAR) with no Ctrl and no Alt
 * (Shift and Caps Lock allowed); 0 for any other key (space, punctuation,
 * Ctrl+letter, Alt+letter). desk_icons_type: the first icon after the
 * focused one (from icon 0 when none is focused), in icon order, wrapping
 * round once, whose shown name (name(ctx, i): the Trash's is "Trash"; NULL
 * is skipped) starts with c, either case, is selected alone, focused, with
 * the ring, and becomes the anchor (as an arrow key does); true then. No
 * match (or c 0): nothing changes, false. One key at a time: the same key
 * again finds the next one. Names are ASCII (1.5 plan, section N). */
char desk_icons_type_key(uint8_t keycode, char ascii, uint8_t flags);
bool desk_icons_type(struct desk_icons *d, char c, const char *(*name)(void *ctx, uint32_t i), void *ctx);

#endif
