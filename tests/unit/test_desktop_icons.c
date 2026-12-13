/* Unit tests for kernel/display/ui_deskicons.c (1.5 stage 15b; docs/plans/
 * 1.5.md, C7, notes (14), (16) and the S15b decisions D6-D8): the desktop
 * icons' layout (Files' grid cells, 96 x 88 dp, in columns from the top
 * left 8 dp in, as many as fit, at most DESK_ICONS_MAX; the Trash first),
 * hit testing (the margins and the cells past the last icon hit nothing),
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
    CHECK_EQ(d.cols, 10);                /* (1024 - 16) / 96 */
    CHECK_EQ(d.rows, 8);                 /* (728 - 16) / 88 */
    CHECK_EQ(d.n, 6);                    /* the Trash and five items */
    CHECK(d.cursor == -1 && d.anchor == -1 && !d.ring && d.drop == -1);
    CHECK_EQ(desk_icons_nsel(&d), 0);
    CHECK(same_rect(desk_icons_cell(&d, 0), 8, 8, 96, 88));
    CHECK(same_rect(desk_icons_cell(&d, 1), 8, 96, 96, 88));
    CHECK(same_rect(desk_icons_cell(&d, 5), 8, 448, 96, 88));
    CHECK(same_rect(desk_icons_cell(&d, 6), 0, 0, 0, 0));      /* not shown */
    /* 83 items: the second column holds icons 8 to 15; 80 fit, 79 items shown. */
    desk_icons_init(&d, area, 4, 83);
    CHECK_EQ(d.n, 80);
    CHECK(same_rect(desk_icons_cell(&d, 8), 104, 8, 96, 88));
    CHECK(same_rect(desk_icons_cell(&d, 79), 8 + 9 * 96, 8 + 7 * 88, 96, 88));
    /* 200 %: the cells and the margin in pixels; at most DESK_ICONS_MAX. */
    desk_icons_init(&d, (struct rect){ 0, 0, 2560, 1344 }, 8, 3);
    CHECK_EQ(d.cols, 13);                /* (2560 - 32) / 192 */
    CHECK_EQ(d.rows, 7);                 /* (1344 - 32) / 176 */
    CHECK(same_rect(desk_icons_cell(&d, 1), 16, 192, 192, 176));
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
    CHECK_EQ(desk_icons_at(&d, 8, 8), 0);
    CHECK_EQ(desk_icons_at(&d, 103, 95), 0);
    CHECK_EQ(desk_icons_at(&d, 50, 100), 1);
    CHECK_EQ(desk_icons_at(&d, 7, 8), -1);          /* the left margin */
    CHECK_EQ(desk_icons_at(&d, 8, 7), -1);          /* the top margin */
    CHECK_EQ(desk_icons_at(&d, 50, 540), -1);       /* past the last icon */
    CHECK_EQ(desk_icons_at(&d, 110, 20), -1);       /* the second column: no icon there */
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
    desk_icons_init(&d, area, 4, 12);           /* columns 0..7 and 8..12 */
    CHECK(same_rect(desk_icons_band_rect(50, 200, 10, 100), 10, 100, 41, 101));
    desk_icons_band(&d, 50, 100, 60, 200, 0, false);     /* across icons 1 and 2 */
    CHECK(d.sel[1] && d.sel[2] && !d.sel[0] && !d.sel[3] && desk_icons_nsel(&d) == 2);
    desk_icons_band(&d, 60, 200, 50, 100, 0, false);     /* either corner first */
    CHECK_EQ(desk_icons_nsel(&d), 2);
    desk_icons_band(&d, 90, 20, 120, 20, 0, false);      /* icon 0 and icon 8 (row 0 of both columns) */
    CHECK(d.sel[0] && d.sel[8] && desk_icons_nsel(&d) == 2);
    base[5] = 1;
    desk_icons_band(&d, 50, 100, 60, 200, base, true);   /* Ctrl: added to the selection it started from */
    CHECK(d.sel[1] && d.sel[2] && d.sel[5] && desk_icons_nsel(&d) == 3);
    desk_icons_band(&d, 50, 100, 60, 200, base, false);  /* without Ctrl the start is not kept */
    CHECK(!d.sel[5] && desk_icons_nsel(&d) == 2);
    desk_icons_band(&d, 2, 2, 5, 5, 0, false);           /* in the margin: nothing */
    CHECK_EQ(desk_icons_nsel(&d), 0);
}

static void test_keys(void)
{
    struct desk_icons d;
    desk_icons_init(&d, area, 4, 11);           /* 12 icons: column 0 holds 0..7, column 1 holds 8..11 */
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
    CHECK_EQ(d.cursor, 11);                                        /* 3 + 8 */
    CHECK_EQ(desk_icons_key(&d, KEY_LEFT, 0), DESK_KEY_MOVED);
    CHECK_EQ(d.cursor, 3);
    d.cursor = 5;
    desk_icons_key(&d, KEY_RIGHT, 0);                              /* 13 is past the end: the last icon */
    CHECK_EQ(d.cursor, 11);
    d.cursor = 10;
    desk_icons_key(&d, KEY_RIGHT, 0);                              /* the last column: stays */
    CHECK_EQ(d.cursor, 10);
    d.cursor = 7;
    desk_icons_key(&d, KEY_DOWN, 0);                               /* the bottom of column 0: stays */
    CHECK_EQ(d.cursor, 7);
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
    return unit_report("test_desktop_icons");
}
