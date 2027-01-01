/* Unit tests for kernel/display/ui_deskicons.c (1.5 stage 15b; docs/plans/
 * 1.5.md, C7, notes (14), (16) and the S15b decisions D6-D8): the desktop
 * icons' layout (1.6a R3: 92 x 82 dp cells 10 dp apart, in columns from
 * the top left 20 dp in across and 22 dp down, as many as fit, at most
 * DESK_ICONS_MAX; the Trash first), hit testing (the margins, the gaps and
 * the cells past the last icon hit nothing),
 * the selection as Files' grid (a click alone, Ctrl toggles, Shift selects
 * the range from the anchor, a click on no icon clears unless Shift or
 * Ctrl; Ctrl+A never the Trash), box selection (with Ctrl added to the
 * selection it started from), the keys (the arrows within and across
 * columns, the shorter last column, Home, End, Shift, Enter only on a
 * selected icon, nothing with Alt or Ctrl) and a reading again (the
 * selection and the cursor follow the icons that still exist). The module
 * is included directly. */
#include <stdint.h>
#include "tests/unit/unit.h"
#include "kernel/display/ui_deskicons.c"
#include "kernel/display/ui_icon.h"

static bool same_rect(struct rect a, int32_t x, int32_t y, int32_t w, int32_t h)
{
    return a.x == x && a.y == y && a.w == w && a.h == h;
}

/* A 1024 x 768 screen at 100 %: the area above the taskbar 1024 x 728. */
static const struct rect area = { 0, 0, 1024, 728 };

static void test_layout(void)
{
    struct desk_icons d;
    desk_icons_init(&d, area, 4, 5);
    /* 1.6a R3 (CHANGED-CHECK: the concept's column, 92 x 82 dp cells 10 dp
     * apart, 20 dp in across and 22 dp down; before: 96 x 88 dp cells
     * touching, 8 dp in). */
    CHECK_EQ(d.cols, 9);                 /* (1024 - 40 + 10) / (92 + 10) */
    CHECK_EQ(d.rows, 7);                 /* (728 - 44 + 10) / (82 + 10) */
    CHECK_EQ(d.n, 6);                    /* the Trash and five items */
    CHECK(d.cursor == -1 && d.anchor == -1 && !d.ring && d.drop == -1);
    CHECK_EQ(desk_icons_nsel(&d), 0);
    CHECK(same_rect(desk_icons_cell(&d, 0), 20, 22, 92, 82));
    CHECK(same_rect(desk_icons_cell(&d, 1), 20, 114, 92, 82));
    CHECK(same_rect(desk_icons_cell(&d, 5), 20, 482, 92, 82));
    CHECK(same_rect(desk_icons_cell(&d, 6), 0, 0, 0, 0));      /* not shown */
    /* 83 items: the second column holds icons 7 to 13; 63 fit, 62 items shown. */
    desk_icons_init(&d, area, 4, 83);
    CHECK_EQ(d.n, 63);
    CHECK(same_rect(desk_icons_cell(&d, 7), 122, 22, 92, 82));
    CHECK(same_rect(desk_icons_cell(&d, 62), 20 + 8 * 102, 22 + 6 * 92, 92, 82));
    /* 200 %: the cells, the gaps and the margins in pixels; at most DESK_ICONS_MAX. */
    desk_icons_init(&d, (struct rect){ 0, 0, 2560, 1344 }, 8, 3);
    CHECK_EQ(d.cols, 12);                /* (2560 - 80 + 20) / 204 */
    CHECK_EQ(d.rows, 6);                 /* (1344 - 88 + 20) / 184 */
    CHECK(same_rect(desk_icons_cell(&d, 1), 40, 228, 184, 164));
    /* 125 %: each measure rounded on its own (ui_px). */
    desk_icons_init(&d, (struct rect){ 0, 0, 1280, 960 }, 5, 3);
    CHECK(same_rect(desk_icons_cell(&d, 1), 25, 28 + 103 + 13, 115, 103));
    desk_icons_init(&d, (struct rect){ 0, 0, 3840, 2112 }, 4, 500);
    CHECK_EQ(d.n, DESK_ICONS_MAX);
    /* A screen too small for one cell: still one column and one row. */
    desk_icons_init(&d, (struct rect){ 0, 0, 50, 40 }, 4, 2);
    CHECK(d.cols == 1 && d.rows == 1 && d.n == 1);
}

static void test_hit(void)
{
    struct desk_icons d;
    desk_icons_init(&d, area, 4, 5);
    /* 1.6a R3 (CHANGED-CHECK: the column's places) and the gaps (new). */
    CHECK_EQ(desk_icons_at(&d, 20, 22), 0);
    CHECK_EQ(desk_icons_at(&d, 111, 103), 0);       /* the cell's last pixel */
    CHECK_EQ(desk_icons_at(&d, 50, 120), 1);
    CHECK_EQ(desk_icons_at(&d, 19, 22), -1);        /* the left margin */
    CHECK_EQ(desk_icons_at(&d, 20, 21), -1);        /* the top margin */
    CHECK_EQ(desk_icons_at(&d, 50, 104), -1);       /* the gap below icon 0 */
    CHECK_EQ(desk_icons_at(&d, 50, 113), -1);       /* its last row */
    CHECK_EQ(desk_icons_at(&d, 112, 30), -1);       /* the gap right of icon 0 */
    CHECK_EQ(desk_icons_at(&d, 121, 30), -1);
    CHECK_EQ(desk_icons_at(&d, 50, 580), -1);       /* past the last icon */
    CHECK_EQ(desk_icons_at(&d, 130, 30), -1);       /* the second column: no icon there */
    CHECK_EQ(desk_icons_at(&d, 1020, 20), -1);      /* past the last whole column */
    CHECK_EQ(desk_icons_at(&d, 50, 727), -1);       /* past the last whole row */
}

static void test_click(void)
{
    struct desk_icons d;
    desk_icons_init(&d, area, 4, 5);
    CHECK(desk_icons_click(&d, 2, 0));
    CHECK(d.sel[2] && desk_icons_nsel(&d) == 1 && d.cursor == 2 && d.anchor == 2 && !d.ring);
    CHECK(desk_icons_click(&d, 4, KEY_CTRL));
    CHECK(d.sel[2] && d.sel[4] && desk_icons_nsel(&d) == 2 && d.cursor == 4 && d.anchor == 4);
    CHECK(desk_icons_click(&d, 2, KEY_CTRL));       /* toggled off; the anchor is 2 (clicked without Shift) */
    CHECK(!d.sel[2] && d.sel[4] && desk_icons_nsel(&d) == 1 && d.anchor == 2);
    CHECK(desk_icons_click(&d, 5, KEY_SHIFT));      /* the range from the anchor (2) to 5, and no other */
    CHECK(d.sel[2] && d.sel[3] && d.sel[4] && d.sel[5] && !d.sel[0] && !d.sel[1]);
    CHECK(d.anchor == 2 && d.cursor == 5);
    CHECK_EQ(desk_icons_nitems(&d), 4);
    CHECK(!desk_icons_click(&d, -1, KEY_CTRL));     /* no icon, Ctrl: nothing */
    CHECK(!desk_icons_click(&d, -1, KEY_SHIFT));
    CHECK_EQ(desk_icons_nsel(&d), 4);
    CHECK(desk_icons_click(&d, -1, 0));             /* no icon: cleared */
    CHECK_EQ(desk_icons_nsel(&d), 0);
    CHECK(!desk_icons_click(&d, -1, 0));            /* nothing more to clear */
    CHECK(desk_icons_click(&d, 0, 0));              /* the Trash, alone */
    CHECK(d.sel[0] && desk_icons_nitems(&d) == 0);
    desk_icons_select_all(&d);                      /* Ctrl+A: the items, never the Trash */
    CHECK(!d.sel[0] && desk_icons_nitems(&d) == 5 && desk_icons_nsel(&d) == 5);
    /* Shift with no anchor yet: the clicked icon is the anchor. */
    desk_icons_init(&d, area, 4, 5);
    CHECK(desk_icons_click(&d, 3, KEY_SHIFT));
    CHECK(d.sel[3] && desk_icons_nsel(&d) == 1 && d.anchor == 3);
}

static void test_band(void)
{
    struct desk_icons d;
    uint8_t base[DESK_ICONS_MAX] = { 0 };
    /* 1.6a R3 (CHANGED-CHECK: the column's places): columns 0..6 and 7..12. */
    desk_icons_init(&d, area, 4, 12);
    CHECK(same_rect(desk_icons_band_rect(50, 200, 10, 100), 10, 100, 41, 101));
    desk_icons_band(&d, 50, 150, 60, 250, 0, false);     /* across icons 1 and 2 */
    CHECK(d.sel[1] && d.sel[2] && !d.sel[0] && !d.sel[3] && desk_icons_nsel(&d) == 2);
    desk_icons_band(&d, 60, 250, 50, 150, 0, false);     /* either corner first */
    CHECK_EQ(desk_icons_nsel(&d), 2);
    desk_icons_band(&d, 90, 30, 130, 30, 0, false);      /* icon 0 and icon 7 (row 0 of both columns) */
    CHECK(d.sel[0] && d.sel[7] && desk_icons_nsel(&d) == 2);
    desk_icons_band(&d, 113, 30, 120, 30, 0, false);     /* in the gap between them: nothing */
    CHECK_EQ(desk_icons_nsel(&d), 0);
    base[5] = 1;
    desk_icons_band(&d, 50, 150, 60, 250, base, true);   /* Ctrl: added to the selection it started from */
    CHECK(d.sel[1] && d.sel[2] && d.sel[5] && desk_icons_nsel(&d) == 3);
    desk_icons_band(&d, 50, 150, 60, 250, base, false);  /* without Ctrl the start is not kept */
    CHECK(!d.sel[5] && desk_icons_nsel(&d) == 2);
    desk_icons_band(&d, 2, 2, 5, 5, 0, false);           /* in the margin: nothing */
    CHECK_EQ(desk_icons_nsel(&d), 0);
}

static void test_keys(void)
{
    struct desk_icons d;
    /* 12 icons (1.6a R3, CHANGED-CHECK: 7 rows, 8 before): column 0 holds 0..6, column 1 holds 7..11. */
    desk_icons_init(&d, area, 4, 11);
    CHECK_EQ(desk_icons_key(&d, KEY_ENTER, 0), DESK_KEY_NONE);     /* nothing focused */
    CHECK_EQ(desk_icons_key(&d, KEY_DOWN, 0), DESK_KEY_MOVED);     /* none focused: icon 0 */
    CHECK(d.cursor == 0 && d.sel[0] && d.ring && desk_icons_nsel(&d) == 1);
    CHECK_EQ(desk_icons_key(&d, KEY_DOWN, 0), DESK_KEY_MOVED);
    CHECK(d.cursor == 1 && d.sel[1] && !d.sel[0]);
    CHECK_EQ(desk_icons_key(&d, KEY_UP, 0), DESK_KEY_MOVED);
    CHECK_EQ(d.cursor, 0);
    CHECK_EQ(desk_icons_key(&d, KEY_UP, 0), DESK_KEY_MOVED);       /* the top of the column: stays */
    CHECK_EQ(d.cursor, 0);
    d.cursor = 3;
    CHECK_EQ(desk_icons_key(&d, KEY_RIGHT, 0), DESK_KEY_MOVED);
    CHECK_EQ(d.cursor, 10);                                        /* 3 + 7 */
    CHECK_EQ(desk_icons_key(&d, KEY_LEFT, 0), DESK_KEY_MOVED);
    CHECK_EQ(d.cursor, 3);
    d.cursor = 5;
    desk_icons_key(&d, KEY_RIGHT, 0);                              /* 12 is past the end: the last icon */
    CHECK_EQ(d.cursor, 11);
    d.cursor = 10;
    desk_icons_key(&d, KEY_RIGHT, 0);                              /* the last column: stays */
    CHECK_EQ(d.cursor, 10);
    d.cursor = 6;
    desk_icons_key(&d, KEY_DOWN, 0);                               /* the bottom of column 0: stays */
    CHECK_EQ(d.cursor, 6);
    d.cursor = 11;
    desk_icons_key(&d, KEY_DOWN, 0);                               /* the last icon: stays */
    CHECK_EQ(d.cursor, 11);
    desk_icons_key(&d, KEY_HOME, 0);
    CHECK(d.cursor == 0 && d.anchor == 0);
    desk_icons_key(&d, KEY_DOWN, KEY_SHIFT);                       /* Shift: the range from the anchor */
    desk_icons_key(&d, KEY_DOWN, KEY_SHIFT);
    CHECK(d.cursor == 2 && d.sel[0] && d.sel[1] && d.sel[2] && desk_icons_nsel(&d) == 3 && d.anchor == 0);
    desk_icons_key(&d, KEY_END, 0);
    CHECK(d.cursor == 11 && d.sel[11] && desk_icons_nsel(&d) == 1);
    CHECK_EQ(desk_icons_key(&d, KEY_ENTER, 0), DESK_KEY_OPEN);
    CHECK_EQ(desk_icons_key(&d, KEY_KP_ENTER, 0), DESK_KEY_OPEN);
    CHECK_EQ(desk_icons_key(&d, KEY_ENTER, KEY_ALT), DESK_KEY_NONE);
    CHECK_EQ(desk_icons_key(&d, KEY_ENTER, KEY_CTRL), DESK_KEY_NONE);
    CHECK_EQ(desk_icons_key(&d, KEY_UP, KEY_CTRL), DESK_KEY_NONE);
    CHECK_EQ(desk_icons_key(&d, KEY_UP, KEY_ALT), DESK_KEY_NONE);
    CHECK_EQ(desk_icons_key(&d, KEY_F2, 0), DESK_KEY_NONE);        /* not the icons' key */
    desk_icons_click(&d, -1, 0);
    CHECK_EQ(desk_icons_key(&d, KEY_ENTER, 0), DESK_KEY_NONE);     /* focused but not selected */
}

/* 1.6a D1: moved icons (cells): drawing places, hit testing, the keys by
 * place, Shift's range in cell order, the band. 9 x 7 cells. */
static void test_cells(void)
{
    struct desk_icons d;
    /* The Trash at the bottom right (8, 6); icons 1, 2, 4, 5 in column 0
     * rows 0-3; icon 3 at (3, 3); icons 6 and 7 at (1, 2) and (1, 4). */
    static const uint16_t cells[8] = { 62, 0, 1, 24, 2, 3, 9, 11 };
    desk_icons_init(&d, area, 4, 7);
    CHECK(d.cells == 0);
    d.cells = cells;
    CHECK(same_rect(desk_icons_cell(&d, 0), 836, 574, 92, 82));
    CHECK(same_rect(desk_icons_cell(&d, 3), 326, 298, 92, 82));
    CHECK(same_rect(desk_icons_cell(&d, 4), 20, 206, 92, 82));
    CHECK_EQ(desk_icons_at(&d, 840, 580), 0);
    CHECK_EQ(desk_icons_at(&d, 25, 27), 1);
    CHECK_EQ(desk_icons_at(&d, 330, 300), 3);
    CHECK_EQ(desk_icons_at(&d, 25, 22 + 4 * 92 + 5), -1);  /* cell 4: empty now */
    CHECK_EQ(desk_icons_at(&d, 25, 22 + 6 * 92 + 5), -1);  /* cell 6: empty */
    /* The keys by place. */
    CHECK_EQ(desk_icons_key(&d, KEY_RIGHT, 0), DESK_KEY_MOVED);    /* none focused: the first cell's icon */
    CHECK_EQ(d.cursor, 1);
    desk_icons_key(&d, KEY_DOWN, 0);
    CHECK_EQ(d.cursor, 2);
    d.cursor = 5;
    desk_icons_key(&d, KEY_DOWN, 0);                               /* nothing below in column 0: stays */
    CHECK_EQ(d.cursor, 5);
    desk_icons_key(&d, KEY_RIGHT, 0);                              /* column 1: rows 2 and 4 tie: the upper */
    CHECK_EQ(d.cursor, 6);
    desk_icons_key(&d, KEY_DOWN, 0);                               /* (1, 2) -> (1, 4), over the gap */
    CHECK_EQ(d.cursor, 7);
    desk_icons_key(&d, KEY_RIGHT, 0);                              /* column 3 */
    CHECK_EQ(d.cursor, 3);
    desk_icons_key(&d, KEY_RIGHT, 0);                              /* columns 4-7 empty: column 8, the Trash */
    CHECK_EQ(d.cursor, 0);
    desk_icons_key(&d, KEY_RIGHT, 0);                              /* the last column: stays */
    CHECK_EQ(d.cursor, 0);
    desk_icons_key(&d, KEY_UP, 0);                                 /* nothing above the Trash: stays */
    CHECK_EQ(d.cursor, 0);
    desk_icons_key(&d, KEY_LEFT, 0);
    CHECK_EQ(d.cursor, 3);
    d.cursor = 1;
    desk_icons_key(&d, KEY_LEFT, 0);                               /* column 0: stays */
    CHECK_EQ(d.cursor, 1);
    desk_icons_key(&d, KEY_END, 0);                                /* the last cell: the Trash */
    CHECK_EQ(d.cursor, 0);
    desk_icons_key(&d, KEY_HOME, 0);                               /* the first cell: icon 1 */
    CHECK(d.cursor == 1 && d.anchor == 1);
    /* Shift's range in cell order: cells 0 to 24, every icon but the Trash. */
    desk_icons_click(&d, 3, KEY_SHIFT);
    CHECK(d.sel[1] && d.sel[2] && d.sel[3] && d.sel[4] && d.sel[5] && d.sel[6] && d.sel[7] && !d.sel[0]);
    CHECK_EQ(desk_icons_nsel(&d), 7);
    desk_icons_click(&d, 6, 0);
    desk_icons_click(&d, 3, KEY_SHIFT);                            /* cells 9 to 24: icons 6, 7, 3 */
    CHECK(d.sel[6] && d.sel[7] && d.sel[3] && desk_icons_nsel(&d) == 3);
    /* The band meets the Trash's new cell only. */
    desk_icons_band(&d, 800, 560, 1000, 700, 0, false);
    CHECK(d.sel[0] && desk_icons_nsel(&d) == 1);
}

static void test_resize(void)
{
    struct desk_icons d;
    desk_icons_init(&d, area, 4, 5);
    desk_icons_click(&d, 5, 0);
    desk_icons_click(&d, 2, KEY_CTRL);
    d.drop = 5;
    desk_icons_resize(&d, 3);                   /* icons 4 and 5 gone */
    CHECK_EQ(d.n, 4);
    CHECK(d.sel[2] && !d.sel[5] && desk_icons_nsel(&d) == 1);
    CHECK(d.cursor == 2 && d.anchor == 2 && d.drop == -1);
    desk_icons_key(&d, KEY_DOWN, 0);
    CHECK(d.ring);
    desk_icons_resize(&d, 1);                   /* the cursor gone: no ring */
    CHECK(d.cursor == -1 && !d.ring && d.n == 2);
    desk_icons_resize(&d, 7);
    CHECK(d.n == 8 && desk_icons_nsel(&d) == 0);
}

/* 1.6 stage 2 (docs/plans/1.6.md, C2 item 1, H1; decision 12, proposal
 * (a)): type-to-select. K1's Desktop folder in Files' order (folders
 * first, by name): Alpha, apple, Beta, beta 2, Docs, then 9 notes.txt; the
 * Trash is icon 0. ts_name gives NULL for an index at or past the count in
 * ctx (a lookup that fails: with 3, icons 3 to 6). */
static const char *const ts_names[] = { "Trash", "Alpha", "apple", "Beta", "beta 2", "Docs", "9 notes.txt" };

static const char *ts_name(void *ctx, uint32_t i)
{
    uint32_t n = *(const uint32_t *)ctx;
    if (i >= n)
        return 0;
    return i < sizeof(ts_names) / sizeof(ts_names[0]) ? ts_names[i] : 0;
}

static bool ts_only(const struct desk_icons *d, int32_t i)
{
    return d->cursor == i && d->anchor == i && d->sel[i] && desk_icons_nsel(d) == 1 && d->ring;
}

static void test_type_key(void)
{
    /* Letters (either case) and digits, with no Ctrl and no Alt; Shift and Caps allowed. */
    CHECK_EQ(desk_icons_type_key(KEY_CHAR, 'a', 0), 'a');
    CHECK_EQ(desk_icons_type_key(KEY_CHAR, 'A', KEY_SHIFT), 'a');
    CHECK_EQ(desk_icons_type_key(KEY_CHAR, 'Z', KEY_CAPS), 'z');
    CHECK_EQ(desk_icons_type_key(KEY_CHAR, '9', 0), '9');
    CHECK_EQ(desk_icons_type_key(KEY_CHAR, '0', KEY_SHIFT), '0');
    /* m1: Ctrl+A and Alt+A select nothing by name. */
    CHECK_EQ(desk_icons_type_key(KEY_CHAR, 'a', KEY_CTRL), 0);
    CHECK_EQ(desk_icons_type_key(KEY_CHAR, 'a', KEY_ALT), 0);
    CHECK_EQ(desk_icons_type_key(KEY_CHAR, 'a', KEY_CTRL | KEY_ALT), 0);
    /* m12: punctuation and other printable keys: nothing (letters and digits only). */
    CHECK_EQ(desk_icons_type_key(KEY_CHAR, '.', 0), 0);
    CHECK_EQ(desk_icons_type_key(KEY_CHAR, ';', 0), 0);
    CHECK_EQ(desk_icons_type_key(KEY_CHAR, '!', KEY_SHIFT), 0);
    CHECK_EQ(desk_icons_type_key(KEY_CHAR, '~', KEY_SHIFT), 0);
    CHECK_EQ(desk_icons_type_key(KEY_CHAR, '@', KEY_SHIFT), 0);
    CHECK_EQ(desk_icons_type_key(KEY_CHAR, '[', 0), 0);
    CHECK_EQ(desk_icons_type_key(KEY_SPACE, ' ', 0), 0);
    CHECK_EQ(desk_icons_type_key(KEY_ENTER, '\n', 0), 0);
    CHECK_EQ(desk_icons_type_key(KEY_F2, 0, 0), 0);
}

static void test_type_select(void)
{
    struct desk_icons d;
    uint32_t n = 7;
    desk_icons_init(&d, area, 4, 6);
    CHECK_EQ(d.n, 7);
    /* a, a, a: Alpha, apple, Alpha (from icon 0 when none is focused; wrapping). */
    CHECK(desk_icons_type(&d, 'a', ts_name, &n));
    CHECK(ts_only(&d, 1));
    CHECK(desk_icons_type(&d, 'a', ts_name, &n));
    CHECK(ts_only(&d, 2));
    CHECK(desk_icons_type(&d, 'a', ts_name, &n));
    CHECK(ts_only(&d, 1));
    /* Either case: 'A' from Alpha: apple. */
    CHECK(desk_icons_type(&d, 'A', ts_name, &n));
    CHECK(ts_only(&d, 2));
    /* A digit; t: the Trash, wrapping past the end. */
    CHECK(desk_icons_type(&d, '9', ts_name, &n));
    CHECK(ts_only(&d, 6));
    CHECK(desk_icons_type(&d, 't', ts_name, &n));
    CHECK(ts_only(&d, 0));
    /* b, b: Beta, beta 2; d: Docs. */
    CHECK(desk_icons_type(&d, 'b', ts_name, &n));
    CHECK(ts_only(&d, 3));
    CHECK(desk_icons_type(&d, 'b', ts_name, &n));
    CHECK(ts_only(&d, 4));
    CHECK(desk_icons_type(&d, 'd', ts_name, &n));
    CHECK(ts_only(&d, 5));
    /* m4: no match: nothing changes (selection, cursor, anchor, ring). */
    desk_icons_click(&d, 3, 0);
    desk_icons_click(&d, 4, KEY_CTRL);          /* two selected, the ring off */
    CHECK(!desk_icons_type(&d, 'z', ts_name, &n));
    CHECK(d.sel[3] && d.sel[4] && desk_icons_nsel(&d) == 2 && d.cursor == 4 && d.anchor == 4 && !d.ring);
    CHECK(!desk_icons_type(&d, 0, ts_name, &n));
    CHECK(desk_icons_nsel(&d) == 2 && d.cursor == 4);
    /* The only match is the focused icon itself: it stays, selected alone. */
    CHECK(desk_icons_type(&d, 'd', ts_name, &n));
    CHECK(ts_only(&d, 5));
    CHECK(desk_icons_type(&d, 'd', ts_name, &n));
    CHECK(ts_only(&d, 5));
    /* m13: a name the lookup cannot give (NULL) is skipped, never read. */
    n = 3;                                      /* icons 3 to 6 give NULL */
    d.cursor = -1;
    CHECK(desk_icons_type(&d, 'a', ts_name, &n));
    CHECK(ts_only(&d, 1));
    CHECK(!desk_icons_type(&d, 'b', ts_name, &n));
    CHECK(ts_only(&d, 1));
    CHECK(!desk_icons_type(&d, 'd', ts_name, &n));
    /* No icons, no lookup: nothing. */
    struct desk_icons e;
    desk_icons_init(&e, area, 4, 0);
    CHECK(!desk_icons_type(&e, 'a', ts_name, &n));
    CHECK(!desk_icons_type(&d, 'a', 0, &n));
}

/* 1.6a D2: the three sizes' cells and grids; a place's pixel and back at
 * every scale, a grid place on the grid's own pixel; the largest place. */
static void test_sizes(void)
{
    struct desk_icons d;
    desk_icons_init(&d, area, 4, 70);
    CHECK(d.size == DESK_SIZE_MEDIUM && !d.hidden && d.at == 0);
    CHECK_EQ(d.n, 63);
    d.size = DESK_SIZE_LARGE;
    desk_icons_resize(&d, 70);
    CHECK(d.cols == 7 && d.rows == 6 && d.n == 42);     /* (984 + 10) / 125, (684 + 10) / 112 */
    CHECK(same_rect(desk_icons_cell(&d, 7), 145, 134, 115, 102));
    d.size = DESK_SIZE_SMALL;
    desk_icons_resize(&d, 70);
    CHECK(d.cols == 11 && d.rows == 9 && d.n == 71);    /* 994 / 84, 694 / 76 */
    CHECK(same_rect(desk_icons_cell(&d, 10), 104, 98, 74, 66));
    CHECK_EQ(desk_size_def(9), desk_size_def(DESK_SIZE_MEDIUM));
    CHECK(desk_size_def(DESK_SIZE_LARGE)->icon == 55 && desk_size_def(DESK_SIZE_SMALL)->icon == 35);
    /* The last cell of a grid lies inside the area, one more does not. */
    static const uint32_t scales[4] = { 4, 5, 6, 8 };
    for (uint32_t z = 0; z < DESK_SIZES; z++)
        for (int k = 0; k < 4; k++) {
            uint32_t s = scales[k];
            /* the icon can be drawn (ui_icon_draw refuses more: Large at 200 % was not drawn at 104) */
            CHECK(((uint32_t)desk_size_def(z)->icon * s + 2) / 4 <= UI_ICON_MAX_PX);
            struct desk_icons g;
            desk_icons_init(&g, area, s, 0);
            g.size = (uint8_t)z;
            desk_icons_resize(&g, 126);
            for (uint32_t i = 0; i < g.n; i++) {
                struct rect c = desk_icons_cell(&g, i);
                int32_t col = (int32_t)(i / g.rows), row = (int32_t)(i % g.rows);
                int32_t x = 20 + col * (desk_size_def(z)->cell_w + 10), y = 22 + row * (desk_size_def(z)->cell_h + 10);
                CHECK(desk_icons_px(z, s, false, x) == c.x && desk_icons_px(z, s, true, y) == c.y);
                CHECK(desk_icons_dp(z, s, false, c.x) == x && desk_icons_dp(z, s, true, c.y) == y);
            }
            for (int32_t v = 0; v < 400; v += 7)        /* every place comes back */
                CHECK(desk_icons_dp(z, s, false, desk_icons_px(z, s, false, v)) == v);
            int32_t mx = desk_icons_max(z, s, false, 1024), my = desk_icons_max(z, s, true, 728);
            int32_t cw = desk_icons_cell(&g, 0).w, ch = desk_icons_cell(&g, 0).h;
            CHECK(desk_icons_px(z, s, false, mx) + cw <= 1024 && desk_icons_px(z, s, false, mx + 1) + cw > 1024);
            CHECK(desk_icons_px(z, s, true, my) + ch <= 728 && desk_icons_px(z, s, true, my + 1) + ch > 728);
        }
    CHECK_EQ(desk_icons_max(DESK_SIZE_LARGE, 8, false, 100), 0);        /* narrower than a cell */
}

/* 1.6a D2: free places: hit testing by the rectangles, the band, the
 * arrows to the nearest icon that way, one not shown skipped. */
static void test_free(void)
{
    static const struct desk_place at[6] = { { 20, 22 }, { 300, 30 }, { 310, 200 }, { 600, 205 }, { 500, 500 }, { -1, -1 } };
    struct desk_icons d;
    desk_icons_init(&d, area, 4, 5);
    d.at = at;
    CHECK(same_rect(desk_icons_cell(&d, 2), 310, 200, 92, 82));
    CHECK(same_rect(desk_icons_cell(&d, 5), 0, 0, 0, 0));
    CHECK_EQ(desk_icons_at(&d, 310, 200), 2);
    CHECK_EQ(desk_icons_at(&d, 401, 281), 2);
    CHECK_EQ(desk_icons_at(&d, 402, 281), -1);
    CHECK_EQ(desk_icons_at(&d, 50, 120), -1);           /* the grid's second cell: nothing there */
    CHECK_EQ(desk_icons_at(&d, 0, 0), -1);
    desk_icons_band(&d, 290, 20, 420, 290, 0, false);   /* over icons 1 and 2 */
    CHECK(d.sel[1] && d.sel[2] && desk_icons_nsel(&d) == 2);
    desk_icons_click(&d, 0, 0);
    CHECK(desk_icons_key(&d, KEY_RIGHT, 0));
    CHECK_EQ(d.cursor, 1);                              /* 280 + 2 x 8, not 290 + 2 x 178 */
    CHECK(desk_icons_key(&d, KEY_DOWN, 0));
    CHECK_EQ(d.cursor, 2);
    CHECK(desk_icons_key(&d, KEY_RIGHT, 0));
    CHECK_EQ(d.cursor, 3);
    CHECK(desk_icons_key(&d, KEY_DOWN, 0));
    CHECK_EQ(d.cursor, 3);                              /* 500 is 100 across, a cell is 92: none below */
    CHECK(desk_icons_key(&d, KEY_LEFT, 0));
    CHECK_EQ(d.cursor, 2);                              /* 290 + 2 x 5, before 100 + 2 x 295 */
    CHECK(desk_icons_key(&d, KEY_UP, 0));
    CHECK_EQ(d.cursor, 1);
    CHECK(desk_icons_key(&d, KEY_LEFT, 0));
    CHECK_EQ(d.cursor, 0);
}

/* 1.6a D2: Show desktop icons off: none, not the Trash; on again: all,
 * nothing selected. */
static void test_hidden(void)
{
    struct desk_icons d;
    desk_icons_init(&d, area, 4, 5);
    desk_icons_click(&d, 3, 0);
    d.hidden = true;
    desk_icons_resize(&d, 5);
    CHECK(d.n == 0 && desk_icons_nsel(&d) == 0 && d.items == 5);
    CHECK_EQ(desk_icons_at(&d, 30, 30), -1);
    desk_icons_select_all(&d);
    CHECK_EQ(desk_icons_nsel(&d), 0);
    d.hidden = false;
    desk_icons_resize(&d, 5);
    CHECK(d.n == 6 && desk_icons_nsel(&d) == 0);
    CHECK_EQ(desk_icons_at(&d, 30, 30), 0);
}

int main(void)
{
    printf("test_desktop_icons\n");
    RUN(test_layout);
    RUN(test_hit);
    RUN(test_click);
    RUN(test_band);
    RUN(test_keys);
    RUN(test_resize);
    RUN(test_type_key);             /* 1.6 stage 2 */
    RUN(test_type_select);          /* 1.6 stage 2 */
    RUN(test_cells);                /* 1.6a D1 */
    RUN(test_sizes);                /* 1.6a D2 */
    RUN(test_free);
    RUN(test_hidden);
    return unit_report("test_desktop_icons");
}
