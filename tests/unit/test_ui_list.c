/* Unit tests for kernel/display/ui_list.c (1.5 stage 10): the list's and
 * the grid's geometry (the body, the scroll bar's 24 dp column, the page,
 * the items' rectangles, hit testing), the scroll bar's thumb (its least
 * length, its place, a click above or below it, a drag rounded to the
 * nearest line, none when every line fits), the selection (a click, Ctrl+
 * click, Shift+click, a click on no item), the keys in the list and the
 * grid (with Shift ranges; none with Ctrl or Alt), scrolling the focus into
 * view, the wheel (3 rows or one line of cells), the double click (500 ms,
 * 4 dp, the same item) and the picture's marks (the selection's fill and
 * bar, the ring, the divider, the thumb; made-up fonts with no pixels).
 * The pixel-exact comparison with tests/desktop_ref.py is part static's.
 * The modules are included directly, except surface_core.c,
 * wallpaper_core.c and coverage_core.c, linked as separate files (the
 * Makefile). */
#include <stdint.h>
#include <string.h>
#include "tests/unit/unit.h"
#include "kernel/display/tokens.h"
#include "kernel/display/ui_theme.c"         /* 1.6a stage 4a: the colour table */
#include "kernel/display/ui_rect.c"
#include "kernel/display/ui_draw.c"
#include "kernel/display/ui_font_aa.c"
#include "kernel/display/ui_fx.c"            /* 1.6a R3: a cut icon's dimming (ui_fill_alpha) */
#include "kernel/display/icons.c"
#include "kernel/display/ui_icon.c"
#include "kernel/display/cicons.c"            /* 1.5 stage 12: ui_icon.c draws the colour icons */
#include "kernel/display/ui_cicon.c"
#include "kernel/display/ui_about.c"
#include "kernel/display/ui_textfield.c"
#include "kernel/display/ui_textclip.c"      /* 1.5 stage 15d: the text field's clipboard rules */
#include "kernel/display/ui_list.c"

#define SW 640
#define SH 300

static uint8_t buf[SH * SW * 4];
static struct surface surf;
static struct ui_canvas cv;

static uint8_t blank_bits[256 * 16];
static const struct font blank = { 8, 16, 1, blank_bits };
static const struct ui_fonts fonts = { &blank, &blank, 0, 0, 0 };
static const char *const titles[4] = { "Name", "Size", "Type", "Modified" };

static struct ui_list_item items[20];

static void make_items(uint32_t n)
{
    for (uint32_t i = 0; i < 20; i++) {
        items[i].name = "item";
        items[i].size = "1 KiB";
        items[i].type = "File";
        items[i].modified = "2026-11-20 14:05";
        items[i].icon = UI_ICON_NONE;
        items[i].selected = false;
        items[i].cut = false;
    }
    (void)n;
}

static int selected(uint32_t n)
{
    int k = 0;
    for (uint32_t i = 0; i < n; i++)
        k += items[i].selected;
    return k;
}

static uint32_t at(int x, int y)
{
    return surface_get(&surf, (uint32_t)x, (uint32_t)y);
}

static struct key_event key(uint8_t code, uint8_t mods)
{
    return (struct key_event){ code, 0, (uint8_t)(KEY_PRESSED | mods), 0 };
}

static enum ui_list_result press(struct ui_list *l, uint8_t code, uint8_t mods)
{
    struct key_event e = key(code, mods);
    return ui_list_key(l, &e);
}

static void list_geometry(void)
{
    struct ui_list l;
    make_items(20);
    ui_list_init(&l, UI_LIST_DETAILS, items, 20, titles, (struct rect){ 10, 20, 600, 266 }, 4);
    struct rect b = ui_list_body(&l), sb = ui_list_sb_rect(&l), r3 = ui_list_item_rect(&l, 3);
    CHECK_EQ(b.x, 10);
    CHECK_EQ(b.y, 48);                      /* below the 28 dp header */
    CHECK_EQ(b.w, 576);                     /* less the 24 dp scroll column */
    CHECK_EQ(b.h, 238);
    CHECK_EQ(sb.x, 586);
    CHECK_EQ(sb.y, 48);
    CHECK_EQ(sb.w, 24);
    CHECK_EQ(sb.h, 238);
    CHECK_EQ(ui_list_columns(&l), 1);
    CHECK_EQ(ui_list_lines(&l), 20);
    CHECK_EQ(ui_list_page(&l), 8);          /* 238 / 28 full rows */
    CHECK_EQ(ui_list_max_top(&l), 12);
    CHECK_EQ(r3.x, 10);
    CHECK_EQ(r3.y, 132);
    CHECK_EQ(r3.w, 576);
    CHECK_EQ(r3.h, 28);
    CHECK_EQ(ui_list_item_at(&l, 20, 49), 0);
    CHECK_EQ(ui_list_item_at(&l, 20, 277), 8);      /* the partly shown row */
    CHECK_EQ(ui_list_item_at(&l, 590, 60), -1);     /* the scroll column */
    CHECK_EQ(ui_list_item_at(&l, 20, 30), -1);      /* the header */
    l.top = 12;
    CHECK_EQ(ui_list_item_at(&l, 20, 49), 12);
    /* At 125 %: the header 35, rows 35, the column 30. */
    ui_list_init(&l, UI_LIST_DETAILS, items, 20, titles, (struct rect){ 0, 0, 600, 300 }, 5);
    b = ui_list_body(&l);
    CHECK_EQ(b.y, 35);
    CHECK_EQ(b.w, 570);
    CHECK_EQ(ui_list_page(&l), 7);          /* 265 / 35 */
}

static void grid_geometry(void)
{
    struct ui_list l;
    make_items(14);
    ui_list_init(&l, UI_LIST_GRID, items, 14, 0, (struct rect){ 0, 0, 504, 216 }, 4);
    struct rect r7 = ui_list_item_rect(&l, 7);
    CHECK_EQ(ui_list_body(&l).y, 0);        /* no header */
    CHECK_EQ(ui_list_columns(&l), 5);       /* 480 / 96 */
    CHECK_EQ(ui_list_lines(&l), 3);
    CHECK_EQ(ui_list_page(&l), 2);          /* 216 / 96 (1.6a R3: 96 x 96 cells; 88 high before) */
    CHECK_EQ(ui_list_max_top(&l), 1);
    CHECK_EQ(r7.x, 192);
    CHECK_EQ(r7.y, 96);
    CHECK_EQ(r7.w, 96);
    CHECK_EQ(r7.h, 96);
    CHECK_EQ(ui_list_item_at(&l, 200, 100), 7);
    CHECK_EQ(ui_list_item_at(&l, 479, 0), 4);
    CHECK_EQ(ui_list_item_at(&l, 490, 0), -1);
    CHECK_EQ(ui_list_item_at(&l, 0, 180), 5);       /* 1.6a R3: still the second line */
    CHECK_EQ(ui_list_item_at(&l, 0, 200), 10);
    CHECK_EQ(ui_list_item_at(&l, 400, 200), -1);    /* past the last item */
    ui_list_init(&l, UI_LIST_GRID, items, 14, 0, (struct rect){ 0, 0, 500, 216 }, 4);
    CHECK_EQ(ui_list_columns(&l), 4);       /* 476 / 96 */
    ui_list_init(&l, UI_LIST_GRID, items, 14, 0, (struct rect){ 0, 0, 60, 216 }, 4);
    CHECK_EQ(ui_list_columns(&l), 1);       /* at least one */
}

static void scrollbar(void)
{
    struct rect sb = { 0, 0, 24, 160 }, th;
    /* The track is 152 px; 10 of 100 lines: 15 px, so the least 24 dp. */
    CHECK(ui_scrollbar_thumb(sb, 100, 10, 0, 4, &th));
    CHECK_EQ(th.x, 8);
    CHECK_EQ(th.y, 4);
    CHECK_EQ(th.w, 8);
    CHECK_EQ(th.h, 24);
    CHECK(ui_scrollbar_thumb(sb, 100, 10, 45, 4, &th));
    CHECK_EQ(th.y, 68);                     /* 4 + 128 x 45 / 90 */
    CHECK(ui_scrollbar_thumb(sb, 100, 10, 90, 4, &th));
    CHECK_EQ(th.y, 132);
    CHECK(ui_scrollbar_thumb(sb, 100, 10, 500, 4, &th));
    CHECK_EQ(th.y, 132);                    /* top clamped */
    CHECK(ui_scrollbar_thumb(sb, 20, 10, 10, 4, &th));
    CHECK_EQ(th.h, 76);                     /* 152 x 10 / 20 */
    CHECK_EQ(th.y, 80);
    CHECK(ui_scrollbar_thumb(sb, 11, 10, 1, 4, &th));
    CHECK_EQ(th.h, 138);                    /* 1520 / 11 */
    CHECK_EQ(th.y, 18);
    CHECK(!ui_scrollbar_thumb(sb, 10, 10, 0, 4, &th));
    CHECK(!ui_scrollbar_thumb(sb, 5, 10, 0, 4, &th));
    CHECK(!ui_scrollbar_thumb(sb, 5, 0, 0, 4, &th));
    CHECK(!ui_scrollbar_thumb((struct rect){ 0, 0, 24, 8 }, 100, 10, 0, 4, &th));
    /* At 200 %: the column 48, the thumb 16 wide, at least 48 long. */
    CHECK(ui_scrollbar_thumb((struct rect){ 0, 0, 48, 400 }, 100, 10, 0, 8, &th));
    CHECK_EQ(th.x, 16);
    CHECK_EQ(th.y, 8);
    CHECK_EQ(th.w, 16);
    CHECK_EQ(th.h, 48);
    CHECK_EQ(ui_scrollbar_hit(sb, 100, 10, 0, 4, 12, 5), UI_SB_HIT_THUMB);
    CHECK_EQ(ui_scrollbar_hit(sb, 100, 10, 0, 4, 1, 27), UI_SB_HIT_THUMB);   /* the whole column's width */
    CHECK_EQ(ui_scrollbar_hit(sb, 100, 10, 0, 4, 23, 28), UI_SB_HIT_BELOW);
    CHECK_EQ(ui_scrollbar_hit(sb, 100, 10, 0, 4, 12, 100), UI_SB_HIT_BELOW);
    CHECK_EQ(ui_scrollbar_hit(sb, 100, 10, 90, 4, 12, 10), UI_SB_HIT_ABOVE);
    CHECK_EQ(ui_scrollbar_hit(sb, 100, 10, 90, 4, 24, 10), UI_SB_HIT_NONE);
    CHECK_EQ(ui_scrollbar_hit(sb, 10, 10, 0, 4, 12, 10), UI_SB_HIT_NONE);
    CHECK_EQ(ui_scrollbar_drag(sb, 100, 10, 4, 68), 45);    /* (64 x 90 + 64) / 128 */
    CHECK_EQ(ui_scrollbar_drag(sb, 100, 10, 4, 0), 0);
    CHECK_EQ(ui_scrollbar_drag(sb, 100, 10, 4, 132), 90);
    CHECK_EQ(ui_scrollbar_drag(sb, 100, 10, 4, 500), 90);
    CHECK_EQ(ui_scrollbar_drag(sb, 100, 10, 4, 5), 1);      /* (1 x 90 + 64) / 128 */
    CHECK_EQ(ui_scrollbar_drag(sb, 10, 10, 4, 50), 0);
}

static void selection(void)
{
    struct ui_list l;
    make_items(10);
    ui_list_init(&l, UI_LIST_DETAILS, items, 10, titles, (struct rect){ 10, 20, 600, 266 }, 4);
    l.ring = true;
    CHECK(ui_list_click(&l, 3, 0));
    CHECK_EQ(selected(10), 1);
    CHECK(items[3].selected);
    CHECK_EQ(l.cursor, 3);
    CHECK_EQ(l.anchor, 3);
    CHECK(!l.ring);
    CHECK(ui_list_click(&l, 6, KEY_SHIFT));
    CHECK_EQ(selected(10), 4);              /* 3 to 6 */
    CHECK(items[3].selected && items[6].selected && !items[7].selected);
    CHECK_EQ(l.anchor, 3);
    CHECK_EQ(l.cursor, 6);
    CHECK(ui_list_click(&l, 8, KEY_CTRL));
    CHECK_EQ(selected(10), 5);
    CHECK_EQ(l.anchor, 8);
    CHECK(ui_list_click(&l, 8, KEY_CTRL));
    CHECK_EQ(selected(10), 4);
    CHECK(!items[8].selected);
    CHECK(ui_list_click(&l, 5, KEY_SHIFT));
    CHECK_EQ(selected(10), 4);              /* 5 to 8 */
    CHECK(items[5].selected && items[8].selected && !items[4].selected);
    CHECK(!ui_list_click(&l, -1, KEY_CTRL));
    CHECK_EQ(selected(10), 4);
    CHECK(ui_list_click(&l, -1, 0));
    CHECK_EQ(selected(10), 0);
    CHECK(!ui_list_click(&l, -1, 0));
    CHECK(!ui_list_click(&l, 10, KEY_SHIFT));
    ui_list_select_all(&l);
    CHECK_EQ(selected(10), 10);
}

static void list_keys(void)
{
    struct ui_list l;
    make_items(20);
    ui_list_init(&l, UI_LIST_DETAILS, items, 20, titles, (struct rect){ 10, 20, 600, 266 }, 4);
    CHECK_EQ(press(&l, KEY_DOWN, 0), UI_LIST_MOVED);
    CHECK_EQ(l.cursor, 1);
    CHECK(l.ring);
    CHECK(items[1].selected && selected(20) == 1);
    press(&l, KEY_DOWN, KEY_SHIFT);
    press(&l, KEY_DOWN, KEY_SHIFT);
    CHECK_EQ(l.cursor, 3);
    CHECK_EQ(l.anchor, 1);
    CHECK_EQ(selected(20), 3);
    press(&l, KEY_END, 0);
    CHECK_EQ(l.cursor, 19);
    CHECK_EQ(selected(20), 1);
    CHECK_EQ(l.top, 12);                    /* scrolled into view */
    press(&l, KEY_HOME, 0);
    CHECK_EQ(l.cursor, 0);
    CHECK_EQ(l.top, 0);
    press(&l, KEY_PGDN, 0);
    CHECK_EQ(l.cursor, 8);
    CHECK_EQ(l.top, 1);
    press(&l, KEY_PGUP, 0);
    CHECK_EQ(l.cursor, 0);
    CHECK_EQ(l.top, 0);
    CHECK_EQ(press(&l, KEY_UP, 0), UI_LIST_MOVED);
    CHECK_EQ(l.cursor, 0);
    CHECK_EQ(press(&l, KEY_LEFT, 0), UI_LIST_NONE);
    CHECK_EQ(press(&l, KEY_RIGHT, 0), UI_LIST_NONE);
    CHECK_EQ(press(&l, KEY_ENTER, 0), UI_LIST_OPEN);
    CHECK_EQ(press(&l, KEY_KP_ENTER, 0), UI_LIST_OPEN);
    CHECK_EQ(press(&l, KEY_DOWN, KEY_CTRL), UI_LIST_NONE);  /* the caller's (Files, S13) */
    CHECK_EQ(press(&l, KEY_DOWN, KEY_ALT), UI_LIST_NONE);
    CHECK_EQ(press(&l, KEY_F2, 0), UI_LIST_NONE);
    struct key_event rel = { KEY_DOWN, 0, 0, 0 };
    CHECK_EQ(ui_list_key(&l, &rel), UI_LIST_NONE);
    CHECK_EQ(l.cursor, 0);
    ui_list_init(&l, UI_LIST_DETAILS, items, 0, titles, (struct rect){ 10, 20, 600, 266 }, 4);
    CHECK_EQ(press(&l, KEY_DOWN, 0), UI_LIST_NONE);         /* an empty folder */
    CHECK_EQ(press(&l, KEY_ENTER, 0), UI_LIST_NONE);
}

static void grid_keys(void)
{
    struct ui_list l;
    make_items(14);
    ui_list_init(&l, UI_LIST_GRID, items, 14, 0, (struct rect){ 0, 0, 504, 216 }, 4);
    press(&l, KEY_RIGHT, 0);
    CHECK_EQ(l.cursor, 1);
    press(&l, KEY_DOWN, 0);
    CHECK_EQ(l.cursor, 6);
    press(&l, KEY_DOWN, 0);
    CHECK_EQ(l.cursor, 11);
    CHECK_EQ(l.top, 1);
    press(&l, KEY_DOWN, 0);
    CHECK_EQ(l.cursor, 11);                 /* no item below */
    press(&l, KEY_LEFT, 0);
    CHECK_EQ(l.cursor, 10);
    press(&l, KEY_UP, 0);
    CHECK_EQ(l.cursor, 5);
    CHECK_EQ(l.top, 1);
    press(&l, KEY_PGUP, 0);
    CHECK_EQ(l.cursor, 0);                  /* 5 < 10: the first line, the same column */
    CHECK_EQ(l.top, 0);
    press(&l, KEY_PGDN, 0);
    CHECK_EQ(l.cursor, 10);
    press(&l, KEY_END, 0);
    CHECK_EQ(l.cursor, 13);
    press(&l, KEY_RIGHT, 0);
    CHECK_EQ(l.cursor, 13);
    press(&l, KEY_LEFT, KEY_SHIFT);
    press(&l, KEY_LEFT, KEY_SHIFT);
    CHECK_EQ(selected(14), 3);              /* 11 to 13 */
    press(&l, KEY_HOME, 0);
    CHECK_EQ(l.cursor, 0);
    CHECK_EQ(selected(14), 1);
}

static void wheel_and_double(void)
{
    struct ui_list l;
    make_items(20);
    ui_list_init(&l, UI_LIST_DETAILS, items, 20, titles, (struct rect){ 10, 20, 600, 266 }, 4);
    ui_list_wheel(&l, 1);
    CHECK_EQ(l.top, 3);
    ui_list_wheel(&l, 5);
    CHECK_EQ(l.top, 12);
    ui_list_wheel(&l, -10);
    CHECK_EQ(l.top, 0);
    ui_list_init(&l, UI_LIST_GRID, items, 14, 0, (struct rect){ 0, 0, 504, 216 }, 4);
    ui_list_wheel(&l, 1);
    CHECK_EQ(l.top, 1);
    ui_list_wheel(&l, 1);
    CHECK_EQ(l.top, 1);
    struct ui_list_clicks k = { 0, 0, 0, -1, false };
    CHECK(!ui_list_double(&k, 0, 10, 10, 2, 4));
    CHECK(ui_list_double(&k, 400, 13, 14, 2, 4));           /* 400 ms, 3 and 4 px */
    CHECK(!ui_list_double(&k, 500, 13, 14, 2, 4));          /* the memory was cleared */
    CHECK(!ui_list_double(&k, 1001, 13, 14, 2, 4));         /* 501 ms */
    CHECK(!ui_list_double(&k, 1100, 18, 14, 2, 4));         /* 5 px */
    CHECK(!ui_list_double(&k, 1200, 18, 14, 3, 4));         /* another item */
    CHECK(ui_list_double(&k, 1700, 18, 14, 3, 4));          /* exactly 500 ms */
    CHECK(!ui_list_double(&k, 1800, 18, 14, -1, 4));
    CHECK(!ui_list_double(&k, 1900, 18, 14, -1, 4));        /* no item: never a double click */
}

static void draw_marks(void)
{
    struct ui_list l;
    surface_init(&surf, buf, SW, SH, SW * 4, 4);
    ui_canvas_init(&cv, &surf);
    ui_fill(&cv, (struct rect){ 0, 0, SW, SH }, UI_BG_DEEP);
    make_items(3);
    items[1].selected = true;
    ui_list_init(&l, UI_LIST_DETAILS, items, 3, titles, (struct rect){ 10, 20, 600, 266 }, 4);
    l.cursor = 2;
    l.ring = true;
    ui_list_draw(&cv, &l, &fonts);
    CHECK_EQ(at(300, 25), UI_SURFACE_WINDOW);
    CHECK_EQ(at(9, 25), UI_BG_DEEP);
    CHECK_EQ(at(300, 47), UI_BORDER);       /* the header's divider */
    CHECK_EQ(at(585, 47), UI_BORDER);
    CHECK_EQ(at(586, 47), UI_SURFACE_WINDOW);
    CHECK_EQ(at(300, 90), UI_CELL_SEL);     /* row 1: 76 to 103 (1.6a R3: cell.sel, surface.active before) */
    CHECK_EQ(at(10, 90), UI_ACCENT);        /* its bar, 2 px, 80 to 99 */
    CHECK_EQ(at(11, 80), UI_ACCENT);
    CHECK_EQ(at(12, 90), UI_CELL_SEL);
    CHECK_EQ(at(10, 78), UI_CELL_SEL);
    CHECK_EQ(at(10, 100), UI_CELL_SEL);
    CHECK_EQ(at(300, 104), UI_ACCENT);      /* row 2's ring */
    CHECK_EQ(at(300, 105), UI_ACCENT);
    CHECK_EQ(at(300, 106), UI_SURFACE_WINDOW);
    CHECK_EQ(at(12, 117), UI_ACCENT);
    CHECK_EQ(at(10, 117), UI_SURFACE_WINDOW);
    CHECK_EQ(at(598, 60), UI_SURFACE_WINDOW);       /* every row fits: no thumb */
    /* 20 rows: the thumb, 230 x 8 / 20 = 92 px from y 52, x 594 to 601. */
    make_items(20);
    ui_list_init(&l, UI_LIST_DETAILS, items, 20, titles, (struct rect){ 10, 20, 600, 266 }, 4);
    ui_list_draw(&cv, &l, &fonts);
    CHECK_EQ(at(597, 100), UI_TEXT_MUTED);
    CHECK_EQ(at(594, 100), UI_TEXT_MUTED);
    CHECK_EQ(at(593, 100), UI_SURFACE_WINDOW);
    CHECK_EQ(at(602, 100), UI_SURFACE_WINDOW);
    CHECK_EQ(at(597, 143), UI_TEXT_MUTED);
    CHECK_EQ(at(597, 145), UI_SURFACE_WINDOW);
    CHECK_EQ(at(594, 52), UI_SURFACE_WINDOW);       /* the rounded end */
    l.sb = UI_SB_DRAG;
    ui_list_draw(&cv, &l, &fonts);
    CHECK_EQ(at(597, 100), UI_TEXT);
    /* The grid: cell 1 selected, the ring on cell 7. */
    ui_fill(&cv, (struct rect){ 0, 0, SW, SH }, UI_BG_DEEP);
    make_items(14);
    items[1].selected = true;
    ui_list_init(&l, UI_LIST_GRID, items, 14, 0, (struct rect){ 10, 20, 504, 216 }, 4);
    l.cursor = 7;
    l.ring = true;
    ui_list_draw(&cv, &l, &fonts);
    /* 1.6a R3 (CHANGED-CHECK): 96 x 96 cells, the selection in cell.sel. */
    CHECK_EQ(at(150, 60), UI_CELL_SEL);     /* the shape (108, 22) 92 x 92 */
    CHECK_EQ(at(107, 60), UI_SURFACE_WINDOW);
    CHECK_EQ(at(150, 110), UI_ACCENT);      /* its bar: y 110 and 111 */
    CHECK_EQ(at(150, 111), UI_ACCENT);
    CHECK_EQ(at(150, 109), UI_CELL_SEL);
    CHECK_EQ(at(150, 112), UI_CELL_SEL);
    CHECK_EQ(at(111, 110), UI_CELL_SEL);
    CHECK_EQ(at(112, 110), UI_ACCENT);
    CHECK_EQ(at(250, 118), UI_ACCENT);      /* cell 7's ring: the shape (204, 118) */
    CHECK_EQ(at(250, 119), UI_ACCENT);
    CHECK_EQ(at(250, 120), UI_SURFACE_WINDOW);
    CHECK_EQ(at(501, 90), UI_TEXT_MUTED);   /* the thumb: 208 x 2 / 3 = 138 px from y 24 */
    CHECK_EQ(at(501, 161), UI_TEXT_MUTED);
    CHECK_EQ(at(501, 163), UI_SURFACE_WINDOW);
}

/* 1.6a R3 (backlog 8.10): a cut item's 52 dp icon box, 8 dp down its cell
 * and centred across, mixed 77/256 towards the colour under it (the
 * window, cell.sel when selected, surface.hover as the drop target); the
 * same item not cut is the reference, pixel for pixel; its label as before. */
static int cut_box_ok(int32_t xc, int32_t xr, int32_t y, uint32_t under, int *differ)
{
    int bad = 0;
    for (int32_t dy = 0; dy < 52; dy++)
        for (int32_t dx = 0; dx < 52; dx++) {
            uint32_t ref = at(xr + dx, y + dy), got = at(xc + dx, y + dy);
            bad += got != ui_mix(ref, under, LIST_CUT_A);
            *differ += got != ref;
        }
    for (int32_t dy = 56; dy < 92; dy++)        /* the label's band (from 66 dp down the cell): unchanged */
        for (int32_t dx = -22; dx < 74; dx++)
            bad += at(xc + dx, y + dy) != at(xr + dx, y + dy);
    return bad;
}

static void draw_cut(void)
{
    struct ui_list l;
    surface_init(&surf, buf, SW, SH, SW * 4, 4);
    ui_canvas_init(&cv, &surf);
    ui_fill(&cv, (struct rect){ 0, 0, SW, SH }, UI_BG_DEEP);
    make_items(6);
    for (int i = 0; i < 6; i++)
        items[i].icon = UI_ICON_FOLDER;
    items[0].cut = true;                /* cells 0 and 1: on the window */
    items[2].cut = items[2].selected = items[3].selected = true;    /* 2 and 3: on cell.sel */
    items[4].cut = true;                /* 4 and 5: the drop target */
    ui_list_init(&l, UI_LIST_GRID, items, 6, 0, (struct rect){ 10, 20, 604, 216 }, 4);
    l.drop = 4;
    ui_list_draw(&cv, &l, &fonts);
    int differ = 0;
    /* Cell i at (10 + 96 i, 20); its icon box from (cell.x + 22, 28). */
    CHECK_EQ(cut_box_ok(32, 128, 28, UI_SURFACE_WINDOW, &differ), 0);
    CHECK_EQ(cut_box_ok(224, 320, 28, UI_CELL_SEL, &differ), 0);
    CHECK(differ > 200);                /* the icon itself dimmed */
    /* The drop target (cell 4) cut, against itself drawn not cut. */
    static uint32_t keep[52 * 52];
    int bad = 0;
    differ = 0;
    items[4].cut = false;
    ui_list_draw(&cv, &l, &fonts);
    for (int32_t k = 0; k < 52 * 52; k++)
        keep[k] = at(416 + k % 52, 28 + k / 52);
    items[4].cut = true;
    ui_list_draw(&cv, &l, &fonts);
    for (int32_t k = 0; k < 52 * 52; k++) {
        uint32_t got = at(416 + k % 52, 28 + k / 52);
        bad += got != ui_mix(keep[k], UI_SURFACE_HOVER, LIST_CUT_A);
        differ += got != keep[k];
    }
    CHECK_EQ(bad, 0);
    CHECK(differ > 200);
    /* The list view: row 0 cut against row 1, across the row's start (its icon). */
    make_items(2);
    items[0].icon = items[1].icon = UI_ICON_FOLDER;
    items[0].cut = true;
    ui_list_init(&l, UI_LIST_DETAILS, items, 2, titles, (struct rect){ 10, 20, 600, 266 }, 4);
    ui_list_draw(&cv, &l, &fonts);
    int32_t rh = ui_px(LIST_ROW_DP, 4), y0 = ui_list_body(&l).y;
    differ = bad = 0;
    for (int32_t dy = 0; dy < rh; dy++)
        for (int32_t dx = 0; dx < 40; dx++) {
            uint32_t ref = at(10 + dx, y0 + rh + dy), got = at(10 + dx, y0 + dy);
            bad += got != ui_mix(ref, UI_SURFACE_WINDOW, LIST_CUT_A);
            differ += got != ref;
        }
    CHECK_EQ(bad, 0);
    CHECK(differ > 10);
}

/* 1.5 stage 13 (Q4): three columns (`wide`): no Size column, the third
 * from the Size column's left (d(8) into it); off after ui_list_init, so
 * every list above is drawn as before. A font of corner pixels shows each
 * text's first cell. */
static uint8_t corner_bits[256 * 16];
static const struct font corner = { 8, 16, 1, corner_bits };
static const struct ui_fonts cfonts = { &corner, &corner, 0, 0, 0 };

static void list_wide(void)
{
    struct ui_list l;
    for (int g = 0; g < 256; g++)
        corner_bits[g * 16] = 0x80;
    make_items(1);
    ui_list_init(&l, UI_LIST_DETAILS, items, 1, titles, (struct rect){ 0, 0, 640, 300 }, 4);
    CHECK(!l.wide);
    /* The body 616 wide: Modified from 472, Type from 360, Size from 280. */
    surface_init(&surf, buf, SW, SH, SW * 4, 4);
    ui_canvas_init(&cv, &surf);
    ui_list_draw(&cv, &l, &cfonts);
    CHECK_EQ(at(344, 34), UI_TEXT_MUTED);       /* "1 KiB" right-aligned to 352: its last cell */
    CHECK_EQ(at(368, 34), UI_TEXT_MUTED);       /* "File" at 360 + 8 */
    CHECK_EQ(at(344, 6), UI_TEXT_MUTED);        /* the title "Size": its last cell */
    l.wide = true;
    ui_list_draw(&cv, &l, &cfonts);
    CHECK_EQ(at(344, 34), UI_SURFACE_WINDOW);   /* no Size ("File" now ends at 319) */
    CHECK_EQ(at(344, 6), UI_SURFACE_WINDOW);
    CHECK_EQ(at(368, 34), UI_SURFACE_WINDOW);   /* nothing left at the old Type column */
    CHECK_EQ(at(288, 34), UI_TEXT_MUTED);       /* the third column at 280 + 8 */
    CHECK_EQ(at(312, 34), UI_TEXT_MUTED);       /* its fourth cell */
    CHECK_EQ(at(288, 6), UI_TEXT_MUTED);        /* its title */
    CHECK_EQ(at(480, 34), UI_TEXT_MUTED);       /* Modified as before (472 + 8) */
}

/* 1.6a R3 (the owner's decision, 25 Dec 2026): a narrow list hides
 * columns, Modified first, then Type, then Size, while the name's room
 * (xs - r.x - 44) would be under 120. By hand, at 100 %, the body the
 * width less 24: 527 (Files' 720 dp window): body 503, all columns room
 * 503 - 336 - 44 = 123, all shown (xm 359, x3 247, xs 167, as before);
 * 407: body 383, all 3, without Modified 147: Size and Type (x3 271, xs
 * 191); 287 (the 480 dp window): body 263, without Modified 27, without
 * Type 139: Size alone (xs 183); wide (the Trash, no Size) at 287: 27
 * with its 192 dp column: none (xs 263). */
static void list_narrow(void)
{
    struct ui_list l;
    struct ui_list_cols k;
    make_items(1);
    ui_list_init(&l, UI_LIST_DETAILS, items, 1, titles, (struct rect){ 0, 0, 527, 300 }, 4);
    k = ui_list_details_cols(&l);
    CHECK(k.size && k.third && k.mod && k.xm == 359 && k.x3 == 247 && k.xs == 167);
    ui_list_init(&l, UI_LIST_DETAILS, items, 1, titles, (struct rect){ 0, 0, 407, 300 }, 4);
    k = ui_list_details_cols(&l);
    CHECK(k.size && k.third && !k.mod && k.xm == 383 && k.x3 == 271 && k.xs == 191);
    ui_list_init(&l, UI_LIST_DETAILS, items, 1, titles, (struct rect){ 0, 0, 287, 300 }, 4);
    k = ui_list_details_cols(&l);
    CHECK(k.size && !k.third && !k.mod && k.xm == 263 && k.x3 == 263 && k.xs == 183);
    /* Drawn: "1 KiB" right-aligned to 183 + 72 = 255 (its last cell from
     * 247) and its title; after it, to the body's end (263), nothing (no
     * Type or Modified text); before 1.6a R3 the columns began at
     * 263 - 336 < 0, over the icon and the name. */
    for (int g = 0; g < 256; g++)
        corner_bits[g * 16] = 0x80;
    surface_init(&surf, buf, SW, SH, SW * 4, 4);
    ui_canvas_init(&cv, &surf);
    ui_list_draw(&cv, &l, &cfonts);
    CHECK_EQ(at(247, 34), UI_TEXT_MUTED);
    CHECK_EQ(at(247, 6), UI_TEXT_MUTED);
    for (int x = 255; x < 263; x++)
        CHECK_EQ(at(x, 34), UI_SURFACE_WINDOW);
    for (int x = 12; x < 183 - 8; x++)          /* the icon and the name: never a muted pixel */
        CHECK(at(x, 34) != UI_TEXT_MUTED);
    int titles_after = 0;                       /* no Type or Modified title (not clipped to the body) */
    for (int x = 255; x < 287; x++)
        titles_after += at(x, 6) == UI_TEXT_MUTED;
    CHECK_EQ(titles_after, 0);
    l.wide = true;
    k = ui_list_details_cols(&l);
    CHECK(!k.size && !k.third && !k.mod && k.xs == 263);
    /* The name's room never under 120 while any column is shown, at every
     * width from 200 to 900 (one check: the widths that break it). */
    int bad = 0;
    for (int32_t w = 200; w <= 900; w++) {
        ui_list_init(&l, UI_LIST_DETAILS, items, 1, titles, (struct rect){ 0, 0, w, 300 }, 4);
        k = ui_list_details_cols(&l);
        if ((k.size || k.third || k.mod) && k.xs - 44 < 120)
            bad++;
    }
    CHECK_EQ(bad, 0);
}

/* 1.5 stage 14b: box selection's hit testing (the content's pixels, the
 * view's edges, scrolled, Ctrl's add) and the drop target's marks. Each
 * literal worked out by hand (T4): the list (10, 20, 600, 266) at 100 %
 * has its body (10, 48, 576, 238), rows 28 high; the grid (0, 0, 504,
 * 216) 5 cells of 96 x 88 a line. */
static void list_band(void)
{
    static uint8_t base[20];
    struct ui_list l;
    make_items(20);
    ui_list_init(&l, UI_LIST_DETAILS, items, 20, titles, (struct rect){ 10, 20, 600, 266 }, 4);
    CHECK_EQ(l.drop, -1);
    memset(base, 0, sizeof(base));
    CHECK_EQ(ui_list_content_y(&l, 48), 0);
    ui_list_band(&l, 100, 10, 200, 70, base, false);        /* content rows 0-27, 28-55, 56-83 */
    CHECK_EQ(selected(20), 3);
    CHECK(items[0].selected && items[1].selected && items[2].selected);
    struct rect br = ui_list_band_rect(&l, 100, 10, 200, 70);
    CHECK(br.x == 100 && br.y == 58 && br.w == 101 && br.h == 61);
    ui_list_band(&l, 300, 28, 300, 28, base, false);        /* one pixel at a row's first line */
    CHECK_EQ(selected(20), 1);
    CHECK(items[1].selected);
    ui_list_band(&l, 700, 10, 800, 400, base, false);       /* right of the body: x clamped, none */
    CHECK_EQ(selected(20), 0);
    ui_list_band(&l, -50, 500, 20, 900, base, false);       /* below the last row: rows 17-19 */
    CHECK_EQ(selected(20), 3);
    CHECK(items[17].selected && items[18].selected && items[19].selected);
    l.top = 5;                                              /* scrolled: the body's top is content 140 */
    CHECK_EQ(ui_list_content_y(&l, 48), 140);
    br = ui_list_band_rect(&l, 100, 140, 100, 140);
    CHECK(br.y == 48 && br.h == 1);
    base[0] = 1;                                            /* Ctrl: item 0 kept, rows 5 and 6 added */
    ui_list_band(&l, 100, 150, 120, 190, base, true);
    CHECK_EQ(selected(20), 3);
    CHECK(items[0].selected && items[5].selected && items[6].selected);
    ui_list_band(&l, 100, 150, 120, 190, base, false);      /* without Ctrl: the band alone */
    CHECK_EQ(selected(20), 2);
    ui_list_init(&l, UI_LIST_GRID, items, 14, 0, (struct rect){ 0, 0, 504, 216 }, 4);
    memset(base, 0, sizeof(base));
    ui_list_band(&l, 250, 100, 100, 10, base, false);       /* either corner first: cells 1, 2, 6, 7 */
    CHECK_EQ(selected(14), 4);
    CHECK(items[1].selected && items[2].selected && items[6].selected && items[7].selected);
    ui_list_band(&l, 470, 0, 600, 300, base, false);        /* the last column (384-479) only */
    CHECK_EQ(selected(14), 2);
    CHECK(items[4].selected && items[9].selected);
}

static void list_drop_mark(void)
{
    struct ui_list l;
    make_items(20);
    ui_list_init(&l, UI_LIST_DETAILS, items, 6, titles, (struct rect){ 10, 20, 600, 266 }, 4);
    l.drop = 2;                                             /* row 2: (10, 104, 576, 28) */
    surface_init(&surf, buf, SW, SH, SW * 4, 4);
    ui_canvas_init(&cv, &surf);
    ui_list_draw(&cv, &l, &fonts);
    CHECK_EQ(at(300, 104), UI_ACCENT);                      /* the frame's top */
    CHECK_EQ(at(300, 117), UI_SURFACE_HOVER);               /* the fill */
    CHECK_EQ(at(300, 90), UI_SURFACE_WINDOW);               /* row 1 untouched */
    l.drop = -1;
    ui_list_draw(&cv, &l, &fonts);
    CHECK_EQ(at(300, 117), UI_SURFACE_WINDOW);
}

int main(void)
{
    printf("test_ui_list\n");
    RUN(list_geometry);
    RUN(grid_geometry);
    RUN(scrollbar);
    RUN(selection);
    RUN(list_keys);
    RUN(grid_keys);
    RUN(wheel_and_double);
    RUN(draw_marks);
    RUN(draw_cut);
    RUN(list_wide);                 /* 1.5 stage 13 */
    RUN(list_narrow);               /* 1.6a R3 */
    RUN(list_band);                 /* 1.5 stage 14b */
    RUN(list_drop_mark);
    return unit_report("test_ui_list");
}
