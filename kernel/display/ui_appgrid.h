#ifndef MADIRE_DISPLAY_UI_APPGRID_H
#define MADIRE_DISPLAY_UI_APPGRID_H

/*
 * The App grid (1.6a R4-3; docs/plans/1.6.md R-7; the R4-3 pre-code
 * report's section 3 and the owner's decisions on it, 26 Dec 2026): a
 * full-screen layer of the apps, the pure part (layout, hit-testing,
 * search, the keyboard's moves, the drawing); host unit tests in
 * tests/unit/test_ui_appgrid.c; ui_menus.h routes the pointer and the keys
 * to it; desktop.c draws it as its own layer under the taskbar (the
 * owner's Q3: the floating taskbar stays on top). tests/desktop_ref.py's
 * App grid follows the same rules.
 *
 * Sizes in dp become pixels as ui_px(dp, s), as everywhere in the toolkit.
 * The screen is width x height; bar_y is the work area's bottom (the
 * taskbar's band).
 *   - The backdrop: every pixel of the screen the frosted copy's (the
 *     caller's ui_backdrop; without one, the pixel below: the caller has
 *     drawn the wallpaper there) mixed toward `bg.deep` at UI_AGRID_DIM/256
 *     (0.55, decided in R4's pre-code report: the contrast table of R4-3's
 *     section 4). Windows are hidden behind it.
 *   - The search field (only while search is on, the query not null):
 *     UI_AGRID_FIELD_W x UI_AGRID_FIELD_H dp centred across the screen,
 *     UI_AGRID_FIELD_Y dp from the top, drawn as the M panel's
 *     (ui_menu_field_draw).
 *   - The grid: cols = (width in dp - 2 UI_AGRID_SIDE) / UI_AGRID_CELL_W
 *     (1 to UI_AGRID_COLS_MAX: 5 at 800 wide, 6 from 1024), rows = (bar_y
 *     in dp - UI_AGRID_TOP - UI_AGRID_DOTS_H) / UI_AGRID_CELL_H (1 to
 *     UI_AGRID_ROWS_MAX: 3 at 600 high, 4 from 768); cells of
 *     ui_px(UI_AGRID_CELL_W) x ui_px(UI_AGRID_CELL_H) pixels, the grid
 *     centred across the screen (its left edge (width - cols x cell) / 2,
 *     rounded down) from ui_px(UI_AGRID_TOP); the items shown fill it row by
 *     row, cols x rows a page.
 *   - A cell: its tile (UI_AGRID_TILE dp, radius UI_AGRID_TILE_R, the
 *     app's colour, its white silhouette and 1 dp edge: ui_wm_tile_paint)
 *     centred across from UI_AGRID_TILE_Y dp; its label (the regular face,
 *     `text`, centred, cut with "..." to the cell less 16 dp:
 *     ui_menu_tile_label) from UI_AGRID_TILE_Y dp below the tile. The
 *     selected cell: its plate in `surface.active` (inset 4 dp, radius 12)
 *     and always the focus ring (2 dp `accent`, inset 2 dp, radius 14).
 *   - Page dots (only with more than one page): a row UI_AGRID_DOTS_H dp
 *     high under the grid; 16 dp cells centred across the screen, in each
 *     an 8 dp dot 4 dp in and 8 dp down, radius 4: the page shown in
 *     `accent`, the others `text.muted`.
 *   - Searching (a query typed): app names only, as the M panel
 *     (ui_menu_name_matches; items past the apps never match); the grid
 *     shows the matches in order on page 0; with none, "No apps match" in
 *     `text.muted` centred across the screen, 24 dp below the grid's top.
 * The items: n of them; item k < UI_MENU_APPS is the app (ui_menu_app_tile:
 * Files, Console, About); more (a test's long list) have no label or icon.
 *
 * The keyboard's moves (ui_appgrid_move) over the items shown, by place:
 * Right and Left the next and the one before, wrapping round the ends;
 * Down a row on (the last item when the next row is shorter; nothing on
 * the last row), Up a row back (from the first row: the field,
 * UI_AGRID_TO_FIELD, while search is on, else nothing); with nothing
 * selected (or the field focused) any move selects the first item shown.
 */

#include <stdbool.h>
#include <stdint.h>
#include "kernel/display/ui_draw.h"
#include "kernel/display/ui_font.h"
#include "kernel/display/ui_fx.h"
#include "kernel/display/ui_menu.h"
#include "kernel/display/ui_rect.h"

#define UI_AGRID_FIELD_W  360
#define UI_AGRID_FIELD_H  40
#define UI_AGRID_FIELD_Y  48
#define UI_AGRID_TOP      120
#define UI_AGRID_SIDE     64
#define UI_AGRID_CELL_W   128
#define UI_AGRID_CELL_H   124
#define UI_AGRID_DOTS_H   24
#define UI_AGRID_COLS_MAX 6
#define UI_AGRID_ROWS_MAX 4
#define UI_AGRID_TILE     76
#define UI_AGRID_TILE_R   20
#define UI_AGRID_TILE_Y   8
#define UI_AGRID_DIM      141     /* 0.55 of 256 */
#define UI_AGRID_ITEMS_MAX 64
#define UI_AGRID_TO_FIELD (-2)

struct ui_appgrid {
    uint32_t scale;
    int32_t width, height, bar_y;
    int n;                      /* the items (UI_MENU_APPS; a test's more) */
    int sel;                    /* the item selected, -1 none */
    bool by_key;                /* the selection made by the keyboard (the pointer's is dropped off a tile) */
    bool field;                 /* the search field has the keyboard focus */
    uint8_t page;               /* the page shown */
    const char *query;          /* null: search off (no field); "" none typed */
    uint16_t match;             /* bit k: app k matches the query */
};

/* A grid of n items (clamped to 0 .. UI_AGRID_ITEMS_MAX) on a width x
 * height screen at scale s, the work area's bottom at bar_y, with search
 * query `query` (null: off): page 0, nothing selected, the field not
 * focused. */
void ui_appgrid_init(struct ui_appgrid *g, uint32_t s, int32_t width, int32_t height, int32_t bar_y, int n,
                     const char *query);

int ui_appgrid_cols(const struct ui_appgrid *g);
int ui_appgrid_rows(const struct ui_appgrid *g);
int ui_appgrid_per_page(const struct ui_appgrid *g);
/* The pages of the items shown (at least 1), and the page item k is on
 * (-1: not shown). */
int ui_appgrid_pages(const struct ui_appgrid *g);
int ui_appgrid_page_of(const struct ui_appgrid *g, int k);
/* Shows page `page` (clamped); true if it changed. */
bool ui_appgrid_turn(struct ui_appgrid *g, int page);

/* The search field (empty while search is off), the grid's area, item k's
 * cell on the page shown (empty if it is not there), the dots' row (empty
 * with a single page) and dot i's cell. */
struct rect ui_appgrid_field(const struct ui_appgrid *g);
struct rect ui_appgrid_area(const struct ui_appgrid *g);
struct rect ui_appgrid_cell(const struct ui_appgrid *g, int k);
struct rect ui_appgrid_dot_cell(const struct ui_appgrid *g, int i);

/* The item whose cell holds (x, y) on the page shown, or -1; the page
 * whose dot's cell holds it, or -1. */
int ui_appgrid_at(const struct ui_appgrid *g, int32_t x, int32_t y);
int ui_appgrid_dot_at(const struct ui_appgrid *g, int32_t x, int32_t y);

/* The query from now on (null: search off; the text must outlive the
 * grid): the matches recomputed; while a query is typed the page shown is
 * 0. ui_appgrid_searching: a query typed; ui_appgrid_shown: the items
 * shown; ui_appgrid_first: the first item shown (-1). */
void ui_appgrid_search(struct ui_appgrid *g, const char *query);
bool ui_appgrid_searching(const struct ui_appgrid *g);
int ui_appgrid_shown(const struct ui_appgrid *g);
int ui_appgrid_first(const struct ui_appgrid *g);

/* The selection after an arrow (the rules above): dx -1 Left, 1 Right, dy
 * -1 Up, 1 Down; an item, UI_AGRID_TO_FIELD, or -1 (nothing shown). */
int ui_appgrid_move(const struct ui_appgrid *g, int dx, int dy);

/* Item k as drawn (an app's tile; past the apps no label, no icon). */
struct ui_menu_tile ui_appgrid_item(int k);

/* Draws the grid inside c's clip (the rules above), over backdrop bd (null:
 * the pixels below). */
void ui_appgrid_draw(const struct ui_canvas *c, const struct ui_appgrid *g, const struct ui_fonts *f,
                     const struct ui_backdrop *bd);

#endif
