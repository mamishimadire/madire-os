/* Unit tests for the child menus (1.6a D2, docs/plans/1.6.md R-18; the
 * rules in kernel/display/ui_menu.h and ui_menus.h): the tables (one level
 * only over every kind of menu, the three children's rows, sizes, actions
 * and hints, no overlap); where a child opens (right, left, at the screen's
 * edge, above the taskbar, never past 0; 800 x 600 and 200 %); the pointer
 * (resting 200 ms, moves on the row, leaving it, a press, a key, the parent
 * beside an open child, a press outside); the keys (Right, Enter, Left,
 * Esc, Down, Super); greyed parents and greyed children; a chosen row
 * closes both; other menus have none; and the picture: the radio dot, the
 * check and the chevron. Every literal by hand (T4). The modules are
 * included directly; surface_core.c, wallpaper_core.c and coverage_core.c
 * are linked (the Makefile). */
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include "tests/unit/unit.h"
#include "kernel/display/ui_theme.c"
#include "kernel/display/ui_rect.c"
#include "kernel/display/ui_draw.c"
#include "kernel/display/ui_font_aa.c"
#include "kernel/display/ui_fx.c"
#include "kernel/display/icons.c"
#include "kernel/display/ui_icon.c"
#include "kernel/display/cicons.c"
#include "kernel/display/ui_cicon.c"
#include "kernel/display/ui_widget.c"
#include "kernel/display/ui_window.c"
#include "kernel/display/ui_menu.c"
#include "kernel/display/ui_dialog.c"
#include "kernel/display/ui_appgrid.c"
#include "kernel/display/ui_menus.c"
#include "kernel/display/ui_about.h"

static uint8_t font_bits[2][256 * 16];
static struct font font_store[2];
static uint16_t scratch[UI_ABOUT_SCRATCH];

static struct ui_fonts fonts_4(void)
{
    for (int b = 0; b < 2; b++) {
        for (uint32_t k = 0; k < 256u * 16; k++)
            font_bits[b][k] = (uint8_t)((k * (37u + 6u * b) + (k >> 3)) & (b ? 0xB5u : 0xA5u));
        font_store[b] = (struct font){ 8, 16, 1, font_bits[b] };
    }
    return (struct ui_fonts){ &font_store[0], &font_store[1], 0, 0, 0 };
}

static bool same_rect(struct rect a, int32_t x, int32_t y, int32_t w, int32_t h)
{
    return a.x == x && a.y == y && a.w == w && a.h == h;
}

/* 1024 x 768 at 100 %, the taskbar from 728. A right click at (100, 100)
 * opens the desktop menu there, 264 x 278: its rows' centres View 122,
 * Sort by 158, Refresh 194, Paste 239, New 275, Open Console 320, About
 * 356. Its children open at x = 364: View (364, 100) 264 x 233, Sort by
 * (364, 136) 264 x 152, New (364, 253) 264 x 80; View's rows' centres
 * Large 122, Medium 158, Small 194, Auto arrange 239, Align 275, Show 311. */
static struct ui_damage dmg;
static struct ui_wm wm;
static struct ui_window about, console;
static struct ui_menus mn;
static uint16_t kid_greyed[UI_MENU_KINDS], kid_ticked[UI_MENU_KINDS];

static uint16_t kid_bits(enum ui_menu_kind k, uint16_t *ticked)
{
    *ticked = kid_ticked[k];
    return kid_greyed[k];
}

static void setup(void)
{
    struct ui_fonts f = fonts_4();
    memset(kid_greyed, 0, sizeof(kid_greyed));
    memset(kid_ticked, 0, sizeof(kid_ticked));
    ui_damage_init(&dmg, 1024, 768);
    ui_wm_init(&wm, 1024, 768, 728, 4, &dmg);
    about = (struct ui_window){ .name = "About", .title = "About", .icon = UI_ICON_ABOUT, .w = 352, .h = 377,
                                .esc_closes = true };
    console = (struct ui_window){ .name = "Console", .title = "Console", .icon = UI_ICON_CONSOLE, .w = 642,
                                  .h = 433 };
    ui_menus_init(&mn, &wm, &about, &console, (struct rect){ 0, 728, 40, 40 }, &f);
    CHECK(!mn.sub_open && !mn.child_bits && mn.rest == 0 && mn.rest_row == -1);
    mn.child_bits = kid_bits;
}

static void clear(void)
{
    CHECK_EQ(mn.lost_ev, 0);
    CHECK_EQ(wm.lost_ev, 0);
    ui_menus_clear_events(&mn);
    ui_wm_clear_events(&wm);
    ui_damage_clear(&dmg);
}

static void move(int32_t x, int32_t y)
{
    ui_menus_pointer(&mn, x, y, false, false, false);
}

static void tpress(int32_t x, int32_t y)
{
    ui_menus_pointer(&mn, x, y, true, false, false);
}

static void trelease(int32_t x, int32_t y)
{
    ui_menus_pointer(&mn, x, y, false, true, false);
}

static void click(int32_t x, int32_t y)
{
    tpress(x, y);
    trelease(x, y);
}

static void right(int32_t x, int32_t y)
{
    ui_menus_pointer(&mn, x, y, false, false, true);
}

static enum ui_menus_route key(enum ui_menus_key k)
{
    enum ui_menus_route r = ui_menus_key(&mn, k, true);
    ui_menus_key(&mn, k, false);
    return r;
}

static int mevents(enum ui_menus_ev_kind k)
{
    int n = 0;
    for (uint32_t i = 0; i < mn.n_ev; i++)
        n += mn.ev[i].kind == k;
    return n;
}

/* The why of the i-th event of kind k, or -1. */
static int why_at(enum ui_menus_ev_kind k, int i)
{
    for (uint32_t j = 0; j < mn.n_ev; j++)
        if (mn.ev[j].kind == k && i-- == 0)
            return mn.ev[j].why;
    return -1;
}

/* The menu open and shown now: kind k; a child (sub) or not. */
static bool open_is(enum ui_menu_kind k, bool sub)
{
    return mn.menu_open && mn.menu.kind == k && mn.sub_open == sub;
}

static void test_tables(void)
{
    int parents = 0;
    CHECK_EQ(ui_menu_child(UI_MENU_S_VIEW), UI_MENU_SUB_VIEW);
    CHECK_EQ(ui_menu_child(UI_MENU_S_SORT), UI_MENU_SUB_SORT);
    CHECK_EQ(ui_menu_child(UI_MENU_S_NEW), UI_MENU_SUB_NEW);
    CHECK_EQ(ui_menu_child(UI_MENU_NONE), UI_MENU_KINDS);
    CHECK_EQ(ui_menu_child(UI_MENU_F_NEW_FOLDER), UI_MENU_KINDS);
    CHECK_EQ(ui_menu_child(UI_MENU_D_LARGE), UI_MENU_KINDS);
    /* One level: no row of a child has a child itself. */
    for (int k = 0; k < UI_MENU_KINDS; k++)
        for (int i = 0; i < ui_menu_rows((enum ui_menu_kind)k); i++) {
            enum ui_menu_kind c = ui_menu_child(ui_menu_action((enum ui_menu_kind)k, i));
            if (c == UI_MENU_KINDS)
                continue;
            parents++;
            CHECK(ui_menu_hint((enum ui_menu_kind)k, i) == 0);      /* the chevron is there */
            for (int j = 0; j < ui_menu_rows(c); j++)
                CHECK_EQ(ui_menu_child(ui_menu_action(c, j)), UI_MENU_KINDS);
        }
    CHECK_EQ(parents, 12);      /* View, Sort by, New in the desktop menu's four kinds */
    /* The rows: 36 dp each, none over another, 4 dp after the last. */
    static const struct { enum ui_menu_kind k; int32_t h; int rows; } size[7] = {
        { UI_MENU_DESKTOP, 278, 7 }, { UI_MENU_DESKTOP_UNDO, 323, 8 }, { UI_MENU_DESKTOP_REDO, 323, 8 },
        { UI_MENU_DESKTOP_UNDO_REDO, 359, 9 }, { UI_MENU_SUB_VIEW, 233, 6 }, { UI_MENU_SUB_SORT, 152, 4 },
        { UI_MENU_SUB_NEW, 80, 2 },
    };
    for (int n = 0; n < 7; n++) {
        int32_t w = 0, h = 0;
        ui_menu_size(size[n].k, 4, &w, &h);
        CHECK(w == 264 && h == size[n].h);
        CHECK_EQ(ui_menu_rows(size[n].k), size[n].rows);
        struct ui_menu m;
        ui_menu_init(&m, size[n].k, 4, (struct rect){ 0, 0, w, h });
        int32_t end = 4;
        for (int i = 0; i < size[n].rows; i++) {
            struct rect r = ui_menu_row_rect(&m, i);
            CHECK((r.y == end || r.y == end + 9) && r.h == 36);
            end = r.y + r.h;
        }
        CHECK_EQ(end, h - 4);
    }
    static const char *const view[6] = { "Large icons", "Medium icons", "Small icons", "Auto arrange icons",
                                         "Align icons to grid", "Show desktop icons" };
    static const enum ui_menu_action va[6] = { UI_MENU_D_LARGE, UI_MENU_D_MEDIUM, UI_MENU_D_SMALL, UI_MENU_D_AUTO,
                                               UI_MENU_D_ALIGN, UI_MENU_D_SHOW };
    for (int i = 0; i < 6; i++) {
        CHECK(strcmp(ui_menu_label(UI_MENU_SUB_VIEW, i), view[i]) == 0);
        CHECK_EQ(ui_menu_action(UI_MENU_SUB_VIEW, i), va[i]);
        CHECK(ui_menu_radio(va[i]) == (i < 3));
    }
    CHECK(strcmp(ui_menu_hint(UI_MENU_SUB_VIEW, 0), "Ctrl+Shift+2") == 0 &&
          strcmp(ui_menu_hint(UI_MENU_SUB_VIEW, 1), "Ctrl+Shift+3") == 0 &&
          strcmp(ui_menu_hint(UI_MENU_SUB_VIEW, 2), "Ctrl+Shift+4") == 0 && ui_menu_hint(UI_MENU_SUB_VIEW, 3) == 0);
    static const char *const sort[4] = { "Name", "Size", "Item type", "Date modified" };
    static const enum ui_menu_action sa[4] = { UI_MENU_D_SORT_NAME, UI_MENU_D_SORT_SIZE, UI_MENU_D_SORT_TYPE,
                                               UI_MENU_D_SORT_DATE };
    for (int i = 0; i < 4; i++) {
        CHECK(strcmp(ui_menu_label(UI_MENU_SUB_SORT, i), sort[i]) == 0);
        CHECK_EQ(ui_menu_action(UI_MENU_SUB_SORT, i), sa[i]);
        CHECK(!ui_menu_radio(sa[i]));
    }
    CHECK(strcmp(ui_menu_label(UI_MENU_SUB_NEW, 0), "Folder") == 0 &&
          strcmp(ui_menu_label(UI_MENU_SUB_NEW, 1), "File") == 0);
    CHECK(ui_menu_action(UI_MENU_SUB_NEW, 0) == UI_MENU_F_NEW_FOLDER &&
          ui_menu_action(UI_MENU_SUB_NEW, 1) == UI_MENU_F_NEW_FILE);
}

static struct rect placed(enum ui_menu_kind k, uint32_t s, int32_t width, int32_t bar, struct rect parent, int32_t row_y)
{
    return ui_menu_place_child(k, s, width, bar, parent, (struct rect){ parent.x + 1, row_y, parent.w - 2, 36 });
}

static void test_place(void)
{
    /* To the right, its first row level with the parent's row. */
    CHECK(same_rect(placed(UI_MENU_SUB_VIEW, 4, 1024, 728, (struct rect){ 100, 100, 264, 278 }, 104),
                    364, 100, 264, 233));
    CHECK(same_rect(placed(UI_MENU_SUB_SORT, 4, 1024, 728, (struct rect){ 100, 100, 264, 278 }, 140),
                    364, 136, 264, 152));
    /* The last place at the right (496 + 264 + 264 = 1024), then the left. */
    CHECK_EQ(placed(UI_MENU_SUB_NEW, 4, 1024, 728, (struct rect){ 496, 100, 264, 278 }, 261).x, 760);
    CHECK_EQ(placed(UI_MENU_SUB_NEW, 4, 1024, 728, (struct rect){ 497, 100, 264, 278 }, 261).x, 233);
    CHECK_EQ(placed(UI_MENU_SUB_NEW, 4, 1024, 728, (struct rect){ 760, 100, 264, 278 }, 261).x, 496);
    /* 800 x 600 (the taskbar from 560): the bottom right corner. */
    CHECK(same_rect(placed(UI_MENU_SUB_VIEW, 4, 800, 560, (struct rect){ 536, 282, 264, 278 }, 286),
                    272, 282, 264, 233));
    CHECK(same_rect(placed(UI_MENU_SUB_NEW, 4, 800, 560, (struct rect){ 536, 282, 264, 278 }, 439),
                    272, 435, 264, 80));
    /* Moved up to end at the taskbar's top; never past 0. */
    CHECK(same_rect(placed(UI_MENU_SUB_VIEW, 4, 1024, 728, (struct rect){ 100, 450, 264, 278 }, 607),
                    364, 495, 264, 233));
    CHECK(same_rect(placed(UI_MENU_SUB_VIEW, 4, 1024, 100, (struct rect){ 100, 0, 264, 278 }, 4),
                    364, 0, 264, 233));
    /* 200 % on 1024 x 768 (the taskbar from 688): no room on either side,
     * at the right edge over the parent; and a screen narrower than it. */
    CHECK(same_rect(placed(UI_MENU_SUB_VIEW, 8, 1024, 688, (struct rect){ 100, 100, 528, 556 }, 108),
                    496, 100, 528, 466));
    CHECK_EQ(placed(UI_MENU_SUB_VIEW, 8, 400, 688, (struct rect){ 0, 0, 528, 556 }, 8).x, 0);
}

static void test_rest(void)
{
    setup();
    right(100, 100);
    CHECK(open_is(UI_MENU_DESKTOP, false));
    clear();
    ui_menus_poll(&mn, 500);                        /* the pointer on no row: nothing waits */
    ui_menus_poll(&mn, 900);
    CHECK(open_is(UI_MENU_DESKTOP, false));
    move(150, 122);
    ui_menus_poll(&mn, 1000);
    ui_menus_poll(&mn, 1019);
    CHECK(open_is(UI_MENU_DESKTOP, false));
    move(180, 124);                                 /* moves on the same row: still resting */
    ui_menus_poll(&mn, 1020);
    CHECK(open_is(UI_MENU_SUB_VIEW, true));
    CHECK(same_rect(mn.menu.r, 364, 100, 264, 233));
    CHECK(mn.menu.sel == -1 && !mn.menu.ring);      /* by the pointer: nothing selected */
    CHECK(mn.parent.kind == UI_MENU_DESKTOP && mn.parent.sel == 0 && !mn.parent.ring);
    CHECK(mevents(UI_MEV_MENU_OPEN) == 1 && why_at(UI_MEV_MENU_OPEN, 0) == UI_WHY_REST);
    CHECK(mevents(UI_MEV_MENU_CLOSE) == 0 && dmg.n > 0);
    clear();
    /* Left before the time: nothing; the wait starts again on coming back. */
    setup();
    right(100, 100);
    move(150, 122);
    ui_menus_poll(&mn, 1000);
    move(150, 194);                                 /* Refresh */
    ui_menus_poll(&mn, 1030);
    CHECK(open_is(UI_MENU_DESKTOP, false) && mn.menu.sel == 2);
    move(150, 122);
    ui_menus_poll(&mn, 1040);
    ui_menus_poll(&mn, 1059);
    CHECK(open_is(UI_MENU_DESKTOP, false));
    ui_menus_poll(&mn, 1060);
    CHECK(open_is(UI_MENU_SUB_VIEW, true));
    clear();
    /* The wait ended by the desktop (a dialog of Files' opened meanwhile,
     * D2's review): nothing opens, however long the pointer stays. */
    setup();
    right(100, 100);
    move(150, 122);
    ui_menus_poll(&mn, 1000);
    ui_menus_rest_end(&mn);
    ui_menus_poll(&mn, 1100);
    ui_menus_poll(&mn, 1200);
    CHECK(open_is(UI_MENU_DESKTOP, false));
    /* A key or a press ends the wait. */
    setup();
    right(100, 100);
    move(150, 122);
    ui_menus_poll(&mn, 1000);
    key(UI_MKEY_DOWN);
    ui_menus_poll(&mn, 1100);
    CHECK(open_is(UI_MENU_DESKTOP, false) && mn.menu.sel == 1 && mn.menu.ring);
    setup();
    right(100, 100);
    move(150, 122);
    ui_menus_poll(&mn, 1000);
    tpress(150, 122);
    ui_menus_poll(&mn, 1100);
    ui_menus_poll(&mn, 1200);
    CHECK(open_is(UI_MENU_DESKTOP, false));         /* held: not by resting */
    trelease(150, 122);
    CHECK(open_is(UI_MENU_SUB_VIEW, true));         /* the click opens it at once */
    CHECK_EQ(why_at(UI_MEV_MENU_OPEN, 1), UI_WHY_MOUSE);
    clear();
    /* Closed by Esc under the resting pointer: it does not open again until
     * the row is left. */
    key(UI_MKEY_ESC);
    CHECK(open_is(UI_MENU_DESKTOP, false));
    move(152, 122);
    ui_menus_poll(&mn, 2000);
    ui_menus_poll(&mn, 2100);
    CHECK(open_is(UI_MENU_DESKTOP, false));
    move(152, 194);
    move(152, 122);
    ui_menus_poll(&mn, 2200);
    ui_menus_poll(&mn, 2220);
    CHECK(open_is(UI_MENU_SUB_VIEW, true));
    clear();
    /* The menu closed during the wait: nothing opens later. */
    setup();
    right(100, 100);
    move(150, 122);
    ui_menus_poll(&mn, 1000);
    key(UI_MKEY_ESC);
    CHECK(!mn.menu_open);
    ui_menus_poll(&mn, 1100);
    CHECK(!mn.menu_open && !mn.sub_open);
    clear();
}

/* The pointer on the parent beside an open child. */
static void test_parent_pointer(void)
{
    setup();
    right(100, 100);
    click(150, 122);
    CHECK(open_is(UI_MENU_SUB_VIEW, true));
    clear();
    move(150, 118);                                 /* the open row: nothing */
    ui_menus_poll(&mn, 1000);
    ui_menus_poll(&mn, 1100);
    CHECK(open_is(UI_MENU_SUB_VIEW, true) && mn.n_ev == 0);
    click(150, 118);
    CHECK(open_is(UI_MENU_SUB_VIEW, true) && mn.n_ev == 0);
    move(150, 158);                                 /* Sort by: after the wait, its child instead */
    ui_menus_poll(&mn, 1200);
    ui_menus_poll(&mn, 1219);
    CHECK(open_is(UI_MENU_SUB_VIEW, true));
    ui_menus_poll(&mn, 1220);
    CHECK(open_is(UI_MENU_SUB_SORT, true) && mn.parent.sel == 1);
    CHECK(same_rect(mn.menu.r, 364, 136, 264, 152));
    CHECK(why_at(UI_MEV_MENU_CLOSE, 0) == UI_WHY_ANOTHER_ROW && mevents(UI_MEV_MENU_CLOSE) == 1);
    CHECK(why_at(UI_MEV_MENU_OPEN, 0) == UI_WHY_CHILD && why_at(UI_MEV_MENU_OPEN, 1) == UI_WHY_REST);
    clear();
    /* Crossing other rows on the way into the child, faster than the wait. */
    move(200, 194);
    ui_menus_poll(&mn, 1300);
    move(300, 200);
    ui_menus_poll(&mn, 1310);
    move(400, 194);
    ui_menus_poll(&mn, 1400);
    ui_menus_poll(&mn, 1500);
    CHECK(open_is(UI_MENU_SUB_SORT, true) && mn.menu.sel == 1);
    CHECK_EQ(mevents(UI_MEV_MENU_CLOSE), 0);
    /* Back on the parent: the child's pointer selection goes; Refresh, no
     * parent row, closes the child after the wait and is selected. */
    move(200, 194);
    CHECK(open_is(UI_MENU_SUB_SORT, true) && mn.menu.sel == -1);
    ui_menus_poll(&mn, 1600);
    ui_menus_poll(&mn, 1620);
    CHECK(open_is(UI_MENU_DESKTOP, false) && mn.menu.sel == 2 && !mn.menu.ring);
    clear();
    /* A click on an ordinary row with a child open chooses it. */
    click(150, 122);
    CHECK(open_is(UI_MENU_SUB_VIEW, true));
    clear();
    click(150, 194);
    CHECK(!mn.menu_open && !mn.sub_open);
    CHECK_EQ(ui_menus_take_done(&mn), UI_MENU_F_REFRESH);
    CHECK_EQ(mevents(UI_MEV_MENU_CHOSEN), 1);
    clear();
    /* A click on another parent row: its child at once. */
    right(100, 100);
    click(150, 122);
    click(150, 275);
    CHECK(open_is(UI_MENU_SUB_NEW, true) && mn.parent.sel == 4);
    CHECK(same_rect(mn.menu.r, 364, 253, 264, 80));
    clear();
    /* A greyed row and the gap between rows: nothing. */
    setup();
    mn.desk_greyed = 0x08;                          /* Paste */
    right(100, 100);
    click(150, 122);
    clear();
    move(150, 239);
    ui_menus_poll(&mn, 3000);
    ui_menus_poll(&mn, 3100);
    click(150, 239);
    move(150, 217);                                 /* the divider under Refresh */
    ui_menus_poll(&mn, 3200);
    ui_menus_poll(&mn, 3300);
    click(150, 217);
    CHECK(open_is(UI_MENU_SUB_VIEW, true) && mn.n_ev == 0);
    CHECK_EQ(ui_menus_take_done(&mn), UI_MENU_NONE);
    clear();
}

static void test_outside(void)
{
    /* A press outside both closes both, and does nothing else. */
    setup();
    right(100, 100);
    click(150, 122);
    clear();
    tpress(800, 600);
    CHECK(!mn.menu_open && !mn.sub_open);
    CHECK_EQ(mevents(UI_MEV_MENU_CLOSE), 2);
    CHECK(why_at(UI_MEV_MENU_CLOSE, 0) == UI_WHY_OUTSIDE && why_at(UI_MEV_MENU_CLOSE, 1) == UI_WHY_OUTSIDE);
    trelease(800, 600);
    CHECK(wm.n_ev == 0 && !mn.menu_open);
    CHECK_EQ(ui_menus_take_done(&mn), UI_MENU_NONE);
    clear();
    /* The Super key closes both and does not open the M menu. */
    right(100, 100);
    click(150, 122);
    clear();
    key(UI_MKEY_WINDOWS);
    CHECK_EQ(mevents(UI_MEV_MENU_CLOSE), 2);
    CHECK(!mn.sub_open && !(mn.menu_open && mn.menu.kind != UI_MENU_M));
    clear();
    /* The next menu opened starts with no child. */
    setup();
    right(100, 100);
    click(150, 122);
    tpress(800, 600);
    trelease(800, 600);
    clear();
    right(100, 100);
    CHECK(open_is(UI_MENU_DESKTOP, false) && mn.menu.sel == -1);
    clear();
}

static void test_keys(void)
{
    setup();
    right(100, 100);
    CHECK_EQ(key(UI_MKEY_RIGHT), UI_MENUS_TAKEN);   /* nothing selected: nothing */
    CHECK_EQ(key(UI_MKEY_LEFT), UI_MENUS_TAKEN);    /* Left in a menu that is no child: nothing */
    CHECK(open_is(UI_MENU_DESKTOP, false) && mn.menu.sel == -1);
    key(UI_MKEY_DOWN);
    CHECK_EQ(mn.menu.sel, 0);
    clear();
    CHECK_EQ(key(UI_MKEY_RIGHT), UI_MENUS_TAKEN);
    CHECK(open_is(UI_MENU_SUB_VIEW, true) && mn.menu.sel == 0 && mn.menu.ring);
    CHECK_EQ(why_at(UI_MEV_MENU_OPEN, 0), UI_WHY_KEYBOARD);
    clear();
    CHECK_EQ(key(UI_MKEY_RIGHT), UI_MENUS_TAKEN);   /* no second level */
    CHECK(open_is(UI_MENU_SUB_VIEW, true) && mn.menu.sel == 0);
    key(UI_MKEY_DOWN);
    CHECK(mn.menu.sel == 1 && mn.parent.sel == 0);  /* the keys go to the child alone */
    /* Left: the child alone; the parent's row with the ring. */
    clear();
    key(UI_MKEY_LEFT);
    CHECK(open_is(UI_MENU_DESKTOP, false) && mn.menu.sel == 0 && mn.menu.ring);
    CHECK(same_rect(mn.menu.r, 100, 100, 264, 278));
    CHECK(mevents(UI_MEV_MENU_CLOSE) == 1 && why_at(UI_MEV_MENU_CLOSE, 0) == UI_WHY_LEFT);
    CHECK_EQ(why_at(UI_MEV_MENU_OPEN, 0), UI_WHY_CHILD);
    /* Enter opens it too; Esc closes it alone, a second Esc the menu. */
    key(UI_MKEY_DOWN);
    key(UI_MKEY_ENTER);
    CHECK(open_is(UI_MENU_SUB_SORT, true) && mn.menu.sel == 0 && mn.menu.ring);
    CHECK_EQ(ui_menus_take_done(&mn), UI_MENU_NONE);
    clear();
    key(UI_MKEY_ESC);
    CHECK(open_is(UI_MENU_DESKTOP, false) && mn.menu.sel == 1 && mn.menu.ring);
    CHECK(mevents(UI_MEV_MENU_CLOSE) == 1 && why_at(UI_MEV_MENU_CLOSE, 0) == UI_WHY_ESC);
    key(UI_MKEY_ESC);
    CHECK(!mn.menu_open && !mn.sub_open);
    clear();
    /* Opened by the pointer: Right goes into it. */
    right(100, 100);
    click(150, 275);
    CHECK(open_is(UI_MENU_SUB_NEW, true) && mn.menu.sel == -1);
    key(UI_MKEY_RIGHT);
    CHECK(mn.menu.sel == 0 && mn.menu.ring);
    clear();
    /* Enter in the child: both close, its action left for the caller. */
    key(UI_MKEY_DOWN);
    key(UI_MKEY_ENTER);
    CHECK(!mn.menu_open && !mn.sub_open);
    CHECK_EQ(ui_menus_take_done(&mn), UI_MENU_F_NEW_FILE);
    CHECK(mevents(UI_MEV_MENU_CHOSEN) == 1 && mevents(UI_MEV_MENU_CLOSE) == 2);
    CHECK(why_at(UI_MEV_MENU_CLOSE, 0) == UI_WHY_CHOSEN && why_at(UI_MEV_MENU_CLOSE, 1) == UI_WHY_CHOSEN);
    clear();
    /* A row of a child by the pointer. */
    right(100, 100);
    click(150, 122);
    click(400, 194);
    CHECK(!mn.menu_open && !mn.sub_open);
    CHECK_EQ(ui_menus_take_done(&mn), UI_MENU_D_SMALL);
    clear();
    /* The menus with Undo and Redo: the same children. */
    ui_menus_open_at(&mn, UI_MENU_DESKTOP_UNDO_REDO, 100, 100, true, 0, 0);
    CHECK(open_is(UI_MENU_DESKTOP_UNDO_REDO, false) && mn.menu.sel == 0);
    key(UI_MKEY_RIGHT);                             /* Undo has no child: nothing */
    CHECK(open_is(UI_MENU_DESKTOP_UNDO_REDO, false));
    key(UI_MKEY_DOWN);
    key(UI_MKEY_DOWN);
    key(UI_MKEY_RIGHT);
    CHECK(open_is(UI_MENU_SUB_VIEW, true) && mn.parent.kind == UI_MENU_DESKTOP_UNDO_REDO && mn.parent.sel == 2);
    CHECK(same_rect(mn.menu.r, 364, 181, 264, 233));
    key(UI_MKEY_LEFT);
    CHECK(open_is(UI_MENU_DESKTOP_UNDO_REDO, false));
    clear();
}

static void test_greyed(void)
{
    /* New with no live row: greyed in its parent, never opened. */
    setup();
    kid_greyed[UI_MENU_SUB_NEW] = 0x03;
    mn.desk_greyed = 0x08;
    right(100, 100);
    CHECK_EQ(mn.menu.greyed, 0x18);                 /* the caller's Paste kept */
    click(150, 275);
    move(152, 275);
    ui_menus_poll(&mn, 1000);
    ui_menus_poll(&mn, 1100);
    CHECK(open_is(UI_MENU_DESKTOP, false));
    CHECK_EQ(ui_menus_take_done(&mn), UI_MENU_NONE);
    key(UI_MKEY_DOWN);
    key(UI_MKEY_DOWN);
    key(UI_MKEY_DOWN);
    key(UI_MKEY_DOWN);                              /* View, Sort by, Refresh, Open Console */
    CHECK_EQ(mn.menu.sel, 5);
    clear();
    /* One live row is enough; the first live row is selected; ticks and
     * greyed rows as the caller gives them. */
    setup();
    kid_greyed[UI_MENU_SUB_NEW] = 0x01;
    kid_greyed[UI_MENU_SUB_VIEW] = 0x10;
    kid_ticked[UI_MENU_SUB_VIEW] = 0x2A;
    right(100, 100);
    CHECK_EQ(mn.menu.greyed, 0);
    key(UI_MKEY_DOWN);
    key(UI_MKEY_RIGHT);
    CHECK(mn.menu.greyed == 0x10 && mn.menu.ticked == 0x2A);
    click(400, 275);                                /* Align, greyed: nothing */
    CHECK(open_is(UI_MENU_SUB_VIEW, true));
    CHECK_EQ(ui_menus_take_done(&mn), UI_MENU_NONE);
    key(UI_MKEY_LEFT);
    CHECK(mn.menu.greyed == 0 && mn.menu.ticked == 0);      /* the parent's own again */
    click(150, 275);
    key(UI_MKEY_RIGHT);
    CHECK(open_is(UI_MENU_SUB_NEW, true) && mn.menu.sel == 1);
    clear();
    /* No child_bits (no Files): every child row live, no tick. */
    setup();
    mn.child_bits = 0;
    right(100, 100);
    CHECK_EQ(mn.menu.greyed, 0);
    click(150, 122);
    CHECK(open_is(UI_MENU_SUB_VIEW, true) && mn.menu.greyed == 0 && mn.menu.ticked == 0);
    clear();
}

/* Other menus keep their keys: Right and Left do nothing in the taskbar's
 * menu; the M panel's move over its tiles. */
static void test_other_menus(void)
{
    setup();
    right(500, 740);
    CHECK(open_is(UI_MENU_TASKBAR, false));
    clear();
    key(UI_MKEY_RIGHT);
    key(UI_MKEY_LEFT);
    CHECK(open_is(UI_MENU_TASKBAR, false) && mevents(UI_MEV_MENU_OPEN) == 0);
    key(UI_MKEY_ESC);
    CHECK(!mn.menu_open);
    clear();
    key(UI_MKEY_WINDOWS);
    CHECK(open_is(UI_MENU_M, false) && mn.menu.sel == 0);
    key(UI_MKEY_RIGHT);
    CHECK(open_is(UI_MENU_M, false) && mn.menu.sel == 1);
    move(300, 200);
    ui_menus_poll(&mn, 1000);
    ui_menus_poll(&mn, 1100);
    CHECK(open_is(UI_MENU_M, false));
    clear();
}

static int count_in(struct surface *u, struct rect r, uint32_t rgb)
{
    int n = 0;
    for (int32_t y = r.y; y < r.y + r.h; y++)
        for (int32_t x = r.x; x < r.x + r.w; x++)
            n += surface_get(u, (uint32_t)x, (uint32_t)y) == rgb;
    return n;
}

static void test_picture(void)
{
    struct ui_fonts f = fonts_4();
    struct surface s;
    uint8_t *px = calloc(300u * 300u, 4);
    CHECK(px != 0);
    if (!px)
        return;
    surface_init(&s, px, 300, 300, 1200, 4);
    struct ui_canvas c;
    ui_canvas_init(&c, &s);
    /* View at (10, 10): Medium (row 1 from 50) ticked: a dot 8 dp across in
     * accent at (30, 64), no icon beside it; Large not; Auto arrange (row 3
     * from 131) ticked: the check, no dot. */
    struct ui_menu m;
    ui_menu_init(&m, UI_MENU_SUB_VIEW, 4, (struct rect){ 10, 10, 264, 233 });
    m.ticked = 0x0A;
    CHECK(ui_menu_draw(&c, &m, &f, scratch, UI_ABOUT_SCRATCH));
    int dot = count_in(&s, (struct rect){ 30, 64, 8, 8 }, UI_ACCENT);
    CHECK(dot >= 32 && dot <= 60);                  /* a disc in its 8 x 8 */
    CHECK_EQ(surface_get(&s, 34, 68), UI_ACCENT);
    CHECK_EQ(surface_get(&s, 30, 64), UI_SURFACE);  /* its corner */
    CHECK_EQ(count_in(&s, (struct rect){ 26, 50, 16, 36 }, UI_ACCENT), dot);
    CHECK_EQ(count_in(&s, (struct rect){ 26, 14, 16, 36 }, UI_SURFACE), 16 * 36);
    CHECK(count_in(&s, (struct rect){ 26, 131, 16, 36 }, UI_SURFACE) < 16 * 36);
    CHECK_EQ(count_in(&s, (struct rect){ 26, 131, 16, 36 }, UI_ACCENT), 0);
    CHECK_EQ(count_in(&s, (struct rect){ 26, 167, 16, 36 }, UI_SURFACE), 16 * 36);  /* Align: not ticked */
    /* The desktop menu: a chevron on View, Sort by and New alone, 16 dp
     * from the right (242..257; thin strokes, no pixel wholly its colour:
     * tests/desktop_ref.py has the exact picture); Open Console has nothing
     * there. */
    ui_menu_init(&m, UI_MENU_DESKTOP, 4, (struct rect){ 10, 10, 264, 278 });
    CHECK(ui_menu_draw(&c, &m, &f, scratch, UI_ABOUT_SCRATCH));
    CHECK(count_in(&s, (struct rect){ 242, 14, 16, 36 }, UI_SURFACE) < 16 * 36 - 8);
    CHECK(count_in(&s, (struct rect){ 242, 50, 16, 36 }, UI_SURFACE) < 16 * 36 - 8);
    CHECK(count_in(&s, (struct rect){ 242, 167, 16, 36 }, UI_SURFACE) < 16 * 36 - 8);
    CHECK_EQ(count_in(&s, (struct rect){ 242, 212, 16, 36 }, UI_SURFACE), 16 * 36);
    free(px);
}

int main(void)
{
    printf("test_ui_submenu\n");
    RUN(test_tables);
    RUN(test_place);
    RUN(test_rest);
    RUN(test_parent_pointer);
    RUN(test_outside);
    RUN(test_keys);
    RUN(test_greyed);
    RUN(test_other_menus);
    RUN(test_picture);
    return unit_report("test_ui_submenu");
}
