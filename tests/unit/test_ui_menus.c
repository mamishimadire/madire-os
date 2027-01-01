/* Unit tests for kernel/display/ui_menus.c (the desktop's menus and the
 * Restart dialog, what the pointer and the keys do to them; 1.3 stage 5,
 * decisions 9 and 20): the M button's states (hover, pressed, open; none
 * while a menu or the dialog has the pointer); a click on it opens the M
 * menu with no row selected, another closes it; the pointer selects rows
 * (and clears its own selection, not the keyboard's); a click on a row
 * chooses it (About and Console open and focus their windows; Power...,
 * 1.3's Restart, opens the dialog); a click or a right click outside closes a menu and
 * does nothing else; the desktop menu on a right click on the desktop only
 * (not on a window or the taskbar), placed at the hot spot; Up, Down,
 * Enter and Esc in a menu, and every key kept while one is open; the
 * Super key: it opens the M menu with About selected and the ring (1.5
 * stage 15e: the M panel with its first tile, Files, selected), closes
 * it, replaces the desktop menu, is never passed on (also with a window
 * focused), does nothing while the dialog is open, and lets go of a drag;
 * the dialog: Cancel focused, Tab (Cancel, Restart, Shut down; 1.5 stage
 * 6), Enter on each button, Esc, its buttons' and close button's states and
 * clicks, and every click kept; the release
 * of an Esc or Enter that closed a menu goes on to the window manager and
 * does nothing (no window opened or closed; the console's line, a
 * kernel/console/lineedit.c line given that release as the kernel hands it
 * on, unchanged). Every test checks that no event was lost (clear()). Fonts
 * are made here (a fixed bit pattern). The toolkit's modules are included
 * directly; surface_core.c, wallpaper_core.c and coverage_core.c are
 * linked (the Makefile). */
#include <stdint.h>
#include <string.h>
#include "tests/unit/unit.h"
#include "kernel/display/ui_theme.c"         /* 1.6a stage 4a: the colour table */
#include "kernel/display/ui_rect.c"
#include "kernel/display/ui_draw.c"
#include "kernel/display/ui_font_aa.c"
#include "kernel/display/ui_fx.c"            /* 1.6a R1: the window's v0.3 frame */
#include "kernel/display/icons.c"
#include "kernel/display/ui_icon.c"
#include "kernel/display/cicons.c"            /* 1.5 stage 12: ui_icon.c draws the colour icons */
#include "kernel/display/ui_cicon.c"
#include "kernel/display/ui_widget.c"
#include "kernel/display/ui_window.c"
#include "kernel/display/ui_menu.c"
#include "kernel/display/ui_dialog.c"
#include "kernel/display/ui_appgrid.c"      /* 1.6a R4-3: the App grid */
#include "kernel/display/ui_menus.c"
#include "kernel/console/lineedit.c"

static uint8_t font_bits[2][256 * 16];
static struct font font_store[2];

static struct ui_fonts fonts_4(void)
{
    for (int b = 0; b < 2; b++) {
        struct font *f = &font_store[b];
        if (!f->bits) {
            for (uint32_t k = 0; k < 256u * 16; k++)
                font_bits[b][k] = (uint8_t)((k * (37u + 6u * b) + (k >> 3)) & (b ? 0xB5u : 0xA5u));
            *f = (struct font){ 8, 16, 1, font_bits[b] };
        }
    }
    return (struct ui_fonts){ &font_store[0], &font_store[1], 0, 0, 0 };
}

static bool same_rect(struct rect a, int32_t x, int32_t y, int32_t w, int32_t h)
{
    return a.x == x && a.y == y && a.w == w && a.h == h;
}

/* A 1024 x 768 screen at 100 %: the taskbar from 728, the M button's cell
 * (0, 728) 40 x 40; the M menu at (8, 502) 288 x 218 (1.5 stage 15b: its
 * Files row; CHANGED from (8, 538) 288 x 182), its rows' centres About
 * (152, 581), Console (152, 617), Files (152, 653), Power... (152, 698);
 * 1.5 stage 15e (CHANGED, note (17)(d); the owner's decision, 2026-12-07:
 * Windows 11's size): the M panel at (8, 8) 640 x 712; 1.6a R4-3
 * (CHANGED; the owner's Q1-Q9): the Medium panel centred at (232, 48)
 * 560 x 672, its tiles (under the heading "Pinned") Files (260, 168),
 * Console (344, 168), About (428, 168), each 84 x 84, Power... (632, 668)
 * 144 x 40, All apps (656, 128) 112 x 32, the search field (256, 72)
 * 512 x 40 (search on only): points in them Files (300, 200), Console
 * (380, 200), About (470, 200), Power... (700, 688), All apps (700, 140),
 * the field (400, 90);
 * the desktop menu 264 x 278 (1.6a D2: CHANGED from 264 x 242); the About
 * window opens at (336, 175) 352 x 377, the Console window at (191, 147)
 * 642 x 433; the dialog at (332, 278) 360 x 172 (1.5 stage 6: the power
 * dialog): Cancel's centre (412, 410), Restart's (516, 410), Shut down's
 * (620, 410), its close button's (676, 294). */
static struct ui_damage dmg;
static struct ui_wm wm;
static struct ui_window about, console;
static struct ui_menus mn;

static void setup(void)
{
    struct ui_fonts f = fonts_4();
    ui_damage_init(&dmg, 1024, 768);
    ui_wm_init(&wm, 1024, 768, 728, 4, &dmg);
    about = (struct ui_window){ .name = "About", .title = "About", .icon = UI_ICON_ABOUT, .w = 352, .h = 377,
                                .esc_closes = true };
    console = (struct ui_window){ .name = "Console", .title = "Console", .icon = UI_ICON_CONSOLE, .w = 642,
                                  .h = 433 };
    ui_menus_init(&mn, &wm, &about, &console, (struct rect){ 0, 728, 40, 40 }, &f);
}

/* Empties the event lists; first, no event may have been lost (an
 * overflow of either list fails here, visibly). */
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

/* One key pressed, then released; the press's route (the release's is
 * checked on its own, test_release_after_closing_key). */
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

/* The last event of kind k (its why), or -1. */
static int last_why(enum ui_menus_ev_kind k)
{
    int why = -1;
    for (uint32_t i = 0; i < mn.n_ev; i++)
        if (mn.ev[i].kind == k)
            why = mn.ev[i].why;
    return why;
}

static int wevents(enum ui_wm_event_kind k)
{
    int n = 0;
    for (uint32_t i = 0; i < wm.n_ev; i++)
        n += wm.ev[i].kind == k;
    return n;
}

static void test_m_button(void)
{
    setup();
    CHECK_EQ(mn.m_state, UI_M_NORMAL);
    move(20, 748);
    CHECK_EQ(mn.m_state, UI_M_HOVER);
    CHECK_EQ(mevents(UI_MEV_M_STATE), 1);
    CHECK(dmg.n > 0);
    tpress(20, 748);
    CHECK_EQ(mn.m_state, UI_M_PRESSED);
    CHECK(!wm.left);                                /* the menus keep the press */
    move(60, 748);
    CHECK_EQ(mn.m_state, UI_M_NORMAL);              /* off the button while held */
    move(20, 748);
    CHECK_EQ(mn.m_state, UI_M_PRESSED);
    clear();
    trelease(20, 748);
    CHECK(mn.menu_open && mn.menu.kind == UI_MENU_M && mn.menu.sel == -1 && !mn.menu.ring);
    CHECK(same_rect(mn.menu.r, 232, 48, 560, 672)); /* 1.5 stage 15e (CHANGED): the M panel; 1.6a R4-3 (CHANGED) */
    CHECK_EQ(mn.menu.tiles, 4);                     /* no panel_tiles: the apps alone; 1.6a S4c-2 (CHANGED): + Settings */
    CHECK(mn.menu.psize == UI_MPANEL_MEDIUM && !mn.menu.query && !mn.menu.field);   /* 1.6a R4-3: no search here */
    CHECK_EQ(mn.m_state, UI_M_OPEN);
    CHECK_EQ(last_why(UI_MEV_MENU_OPEN), UI_WHY_MOUSE);
    CHECK(wm.focus == 0 && wm.n_ev == 0);
    clear();
    /* Released off the button: nothing opens. */
    setup();
    tpress(20, 748);
    trelease(300, 300);
    CHECK(!mn.menu_open && mn.m_state == UI_M_NORMAL);
    clear();
    /* A click on the button with the M menu open closes it. */
    setup();
    click(20, 748);
    clear();
    click(20, 748);
    CHECK(!mn.menu_open);
    CHECK_EQ(last_why(UI_MEV_MENU_CLOSE), UI_WHY_M_BUTTON);
    CHECK_EQ(mn.m_state, UI_M_HOVER);
    clear();
}

static void test_rows_by_pointer(void)
{
    setup();
    click(20, 748);
    clear();
    /* 1.5 stage 15e (CHANGED): the M panel's tiles (About is tile 2).
     * 1.6a R4-3 (CHANGED): the new places (see the top). */
    move(470, 200);
    CHECK(mn.menu.sel == 2 && !mn.menu.ring);
    CHECK_EQ(mevents(UI_MEV_MENU_SELECT), 1);
    move(470, 60);                                  /* the search part: the pointer's selection cleared */
    CHECK_EQ(mn.menu.sel, -1);
    move(470, 200);
    clear();
    click(470, 200);
    CHECK(!mn.menu_open && about.open && wm.focus == &about);
    CHECK_EQ(mevents(UI_MEV_MENU_CHOSEN), 1);
    CHECK_EQ(last_why(UI_MEV_MENU_CLOSE), UI_WHY_CHOSEN);
    CHECK_EQ(wevents(UI_EV_OPEN), 1);
    CHECK_EQ(ui_menus_take_done(&mn), UI_MENU_ABOUT);
    CHECK_EQ(ui_menus_take_done(&mn), UI_MENU_NONE);
    clear();
    click(20, 748);
    click(380, 200);
    CHECK(console.open && wm.focus == &console && about.open);
    CHECK_EQ(ui_menus_take_done(&mn), UI_MENU_CONSOLE);
    /* About again: raised and focused, not opened twice. */
    click(20, 748);
    clear();
    click(470, 200);
    CHECK(wm.focus == &about && wm.z[wm.n - 1] == &about && wm.n == 2);
    CHECK_EQ(wevents(UI_EV_OPEN), 0);
    CHECK_EQ(wevents(UI_EV_RAISE), 1);
    clear();
    /* A press in the menu released off its rows chooses nothing. */
    click(20, 748);
    tpress(470, 200);
    trelease(470, 60);
    CHECK(mn.menu_open);
    clear();
    /* 1.5 stage 15b: the Files row leaves its action for the caller (1.5 stage 15e: the Files tile). */
    click(300, 200);
    CHECK(!mn.menu_open);
    CHECK_EQ(ui_menus_take_done(&mn), UI_MENU_FILES);
    clear();
    /* 1.6a S4c-2: the Settings tile leaves its action for the caller, as Files'. */
    click(20, 748);
    click(550, 200);
    CHECK(!mn.menu_open && wm.focus == &about);
    CHECK_EQ(ui_menus_take_done(&mn), UI_MENU_SETTINGS);
    clear();
    /* 1.6a R4-3 (CHANGED, was: All apps left UI_MENU_M_ALL in done for
     * the caller): All apps closes the panel and opens the App grid itself
     * (by the mouse: nothing selected); nothing is left for the caller. */
    click(20, 748);
    move(700, 140);
    CHECK_EQ(mn.menu.sel, 5);                       /* 1.6a S4c-2 (CHANGED): 4 -> 5 */
    click(700, 140);
    CHECK(!mn.menu_open && mn.grid_open);
    CHECK_EQ(last_why(UI_MEV_MENU_CLOSE), UI_WHY_CHOSEN);
    CHECK_EQ(last_why(UI_MEV_GRID_OPEN), UI_WHY_MOUSE);
    CHECK_EQ(mn.grid.sel, -1);
    CHECK_EQ(ui_menus_take_done(&mn), UI_MENU_NONE);
    CHECK(wm.n_ev == 0 || wevents(UI_EV_OPEN) == 0);
    clear();
}

static void test_outside(void)
{
    setup();
    ui_wm_open(&wm, &about);
    click(20, 748);
    clear();
    tpress(800, 100);                                /* the desktop (1.5 stage 15e: right of the panel) */
    CHECK(!mn.menu_open);
    CHECK_EQ(last_why(UI_MEV_MENU_CLOSE), UI_WHY_OUTSIDE);
    trelease(800, 100);
    CHECK(wm.focus == &about && !wm.left);          /* the click did nothing else */
    CHECK_EQ(wevents(UI_EV_UNFOCUS), 0);
    clear();
    click(436, 191);                                /* after it, the window manager has the pointer again */
    CHECK(wm.focus == &about);
    click(500, 100);
    CHECK(wm.focus == 0);
    clear();
    /* A right click outside the M menu closes it. */
    click(20, 748);
    right(900, 300);
    CHECK(!mn.menu_open);
    CHECK_EQ(last_why(UI_MEV_MENU_CLOSE), UI_WHY_OUTSIDE);
    clear();
}

static void test_desktop_menu(void)
{
    setup();
    right(900, 700);
    CHECK(mn.menu_open && mn.menu.kind == UI_MENU_DESKTOP && mn.menu.sel == -1);
    CHECK(same_rect(mn.menu.r, 760, 450, 264, 278));   /* 1.6a D2 (CHANGED): 278 dp high */
    CHECK_EQ(mn.m_state, UI_M_NORMAL);
    CHECK_EQ(key(UI_MKEY_OTHER), UI_MENUS_TAKEN);   /* every key kept while it is open */
    CHECK_EQ(key(UI_MKEY_ESC), UI_MENUS_TAKEN);
    CHECK(!mn.menu_open);
    CHECK_EQ(last_why(UI_MEV_MENU_CLOSE), UI_WHY_ESC);
    CHECK_EQ(key(UI_MKEY_OTHER), UI_MENUS_TO_WM);
    clear();
    ui_wm_open(&wm, &about);
    right(436, 300);                                /* on a window: nothing */
    CHECK(!mn.menu_open);
    /* 1.5 stage 15c (CHANGED: was "on the taskbar: nothing"): the taskbar's
     * empty part opens the taskbar menu (About shown: Show the desktop and
     * Minimise all live, Restore all greyed: Super+M kept nothing). */
    right(500, 740);
    CHECK(mn.menu_open && mn.menu.kind == UI_MENU_TASKBAR && mn.menu.greyed == 0x04);
    CHECK_EQ(key(UI_MKEY_ESC), UI_MENUS_TAKEN);
    CHECK(!mn.menu_open);
    right(100, 100);
    CHECK(same_rect(mn.menu.r, 100, 100, 264, 278));
    CHECK_EQ(mn.menu.greyed, 0);
    move(150, 120);
    CHECK_EQ(mn.menu.sel, 0);
    /* 1.6a D2 (CHANGED): Open Console and About Madire OS are rows 5 and 6
     * (from 202 and 238 dp; were rows 4 and 5). */
    click(150, 320);
    CHECK(!mn.menu_open && console.open && wm.focus == &console);
    CHECK_EQ(ui_menus_take_done(&mn), UI_MENU_CONSOLE);
    clear();
    right(100, 100);
    click(150, 356);
    CHECK(wm.focus == &about);
    CHECK_EQ(ui_menus_take_done(&mn), UI_MENU_ABOUT);
    clear();
    /* 1.5 stage 15b: the caller's greyed rows (desk_greyed); a greyed row is never chosen. */
    mn.desk_greyed = 0x08;                          /* 1.6a D2 (CHANGED): Paste is row 3, Refresh row 2 */
    right(100, 100);
    CHECK(mn.menu_open && mn.menu.greyed == 0x08);
    click(150, 239);                                /* Paste, greyed: nothing */
    CHECK(mn.menu_open);
    CHECK_EQ(ui_menus_take_done(&mn), UI_MENU_NONE);
    click(150, 194);                                /* Refresh, live */
    CHECK(!mn.menu_open);
    CHECK_EQ(ui_menus_take_done(&mn), UI_MENU_F_REFRESH);
    mn.desk_greyed = 0;
    clear();
    /* A press on the M button with the desktop menu open is outside it. */
    right(100, 100);
    click(20, 748);
    CHECK(!mn.menu_open);
    clear();
}

/* 1.5 stage 13 (note (13)): a Files menu opened at a point with greyed and
 * ticked rows: by the keyboard the first live row is selected (none if all
 * are greyed), the ring on; the pointer over a greyed row selects nothing
 * and a click there chooses nothing; a live row chosen leaves its action
 * in done; Esc and a press outside close it; never while another menu or
 * the dialog is open; the event carries the greyed and ticked rows. */
static void test_files_menus(void)
{
    setup();
    /* 1.5 stage 15d (CHANGED): the menu with Copy as path (323 dp; Paste
     * row 4 from 157 dp; nothing selected greys 0xEF, S13's 0x77). 1.5
     * stage 15e (CHANGED): with Pin to M panel, 368 dp (0x1EF: Pin greyed too).
     * 1.5 stage 15f (CHANGED): with Pin to taskbar, 404 dp (0x3EF). */
    ui_menus_open_at(&mn, UI_MENU_FILES_ITEM, 1000, 700, false, 0x3EF, 0);
    CHECK(mn.menu_open && mn.menu.kind == UI_MENU_FILES_ITEM && mn.menu.sel == -1);
    CHECK(same_rect(mn.menu.r, 1024 - 264, 728 - 404, 264, 404));
    CHECK_EQ(mn.menu.greyed, 0x3EF);
    CHECK_EQ(mn.ev[0].kind, UI_MEV_MENU_OPEN);
    CHECK_EQ(mn.ev[0].why, UI_WHY_MOUSE);
    CHECK_EQ(mn.ev[0].greyed, 0x3EF);
    struct rect r = mn.menu.r;
    move(r.x + 100, r.y + 20);              /* over Open, greyed: nothing selected */
    CHECK_EQ(mn.menu.sel, -1);
    click(r.x + 100, r.y + 20);             /* chooses nothing; the menu stays */
    CHECK(mn.menu_open);
    CHECK_EQ(ui_menus_take_done(&mn), UI_MENU_NONE);
    move(r.x + 100, r.y + 157 + 18);        /* over Paste, live */
    CHECK_EQ(mn.menu.sel, 4);
    click(r.x + 100, r.y + 157 + 18);
    CHECK(!mn.menu_open);
    CHECK_EQ(ui_menus_take_done(&mn), UI_MENU_F_PASTE);
    CHECK_EQ(last_why(UI_MEV_MENU_CLOSE), UI_WHY_CHOSEN);
    clear();
    /* By the keyboard: the first live row, the ring; Down skips greyed rows. */
    ui_menus_open_at(&mn, UI_MENU_FILES_ITEM, 200, 200, true, 0x02, 0);
    CHECK(mn.menu.sel == 0 && mn.menu.ring);
    CHECK_EQ(mn.ev[0].why, UI_WHY_KEYBOARD);
    CHECK_EQ(mn.ev[0].row, 0);
    CHECK_EQ(key(UI_MKEY_DOWN), UI_MENUS_TAKEN);
    CHECK_EQ(mn.menu.sel, 2);               /* Cut greyed */
    CHECK_EQ(key(UI_MKEY_ENTER), UI_MENUS_TAKEN);
    CHECK_EQ(ui_menus_take_done(&mn), UI_MENU_F_COPY);
    clear();
    ui_menus_open_at(&mn, UI_MENU_TRASH_SPACE, 200, 200, true, 0x03, 0x04);
    CHECK(mn.menu.sel == 2 && mn.menu.ticked == 0x04);
    CHECK_EQ(mn.ev[0].ticked, 0x04);
    CHECK_EQ(key(UI_MKEY_ESC), UI_MENUS_TAKEN);
    CHECK(!mn.menu_open);
    CHECK_EQ(last_why(UI_MEV_MENU_CLOSE), UI_WHY_ESC);
    clear();
    ui_menus_open_at(&mn, UI_MENU_TRASH_ITEM, 200, 200, true, 0x07, 0);
    CHECK(mn.menu_open && mn.menu.sel == -1);           /* every row greyed */
    CHECK_EQ(key(UI_MKEY_ENTER), UI_MENUS_TAKEN);
    CHECK(mn.menu_open);
    CHECK_EQ(ui_menus_take_done(&mn), UI_MENU_NONE);
    click(10, 10);                                      /* a press outside closes it */
    CHECK(!mn.menu_open);
    CHECK_EQ(last_why(UI_MEV_MENU_CLOSE), UI_WHY_OUTSIDE);
    clear();
    /* Never over another menu, never the M menu. 1.5 stage 15b (CHANGED):
     * the desktop menu opens here too (the Menu key on the desktop), with
     * its greyed rows, by the keyboard on its first live row. */
    right(100, 100);
    ui_menus_open_at(&mn, UI_MENU_FILES_SPACE, 300, 300, false, 0, 0);
    CHECK(mn.menu.kind == UI_MENU_DESKTOP);
    key(UI_MKEY_ESC);
    ui_menus_open_at(&mn, UI_MENU_M, 300, 300, false, 0, 0);
    CHECK(!mn.menu_open);
    ui_menus_open_at(&mn, UI_MENU_DESKTOP, 8, 8, true, 0x07, 0);
    CHECK(mn.menu_open && mn.menu.kind == UI_MENU_DESKTOP && mn.menu.greyed == 0x07 && mn.menu.sel == 3);
    key(UI_MKEY_ESC);
    ui_menus_open_at(&mn, UI_MENU_DESK_TRASH, 300, 300, false, 0x02, 0);
    CHECK(mn.menu_open && mn.menu.kind == UI_MENU_DESK_TRASH && mn.menu.greyed == 0x02);
    key(UI_MKEY_ESC);
    clear();
}

/* 1.5 stage 15c (note (17)(b)): the window menus, the taskbar's menu and
 * the M button's right press. A right press on a title bar focuses the
 * window and opens its menu at the press, its kind by the window's buttons
 * (About has only its close button: Close alone); a row acts on that
 * window (Close: UI_EV_CLOSE_MENU; nothing left in done); by the keyboard
 * (Alt+Space's call) the first row with the ring; Maximise, then the
 * maximised window's menu (Restore first) restores it; a taskbar button's
 * menu: Minimise for a shown window, then Restore, Maximise, Close once
 * minimised; the empty taskbar's menu greys Restore all until Minimise all
 * kept something, then Restore all restores it; a right press on the M
 * button opens the M menu as its left click; the clock opens nothing. */
static void test_s15c_window_menus(void)
{
    setup();
    ui_wm_set_taskbar(&wm, 44, 952);                /* one button: (44, 729) 40 wide (1.5 stage 15f) */
    ui_wm_open(&wm, &about);                        /* (336, 175) 352 x 377, no minimise or maximise */
    clear();
    right(400, 190);                                /* its title bar */
    CHECK(mn.menu_open && mn.menu.kind == UI_MENU_WIN_CLOSE && mn.menu_win == &about && mn.menu.sel == -1);
    CHECK(same_rect(mn.menu.r, 400, 190, 264, 44));
    CHECK_EQ(last_why(UI_MEV_MENU_OPEN), UI_WHY_MOUSE);
    CHECK(wm.focus == &about);
    click(450, 212);                                /* Close: 194..230 */
    CHECK(!mn.menu_open && !about.open);
    CHECK_EQ(wevents(UI_EV_CLOSE_MENU), 1);
    CHECK_EQ(last_why(UI_MEV_MENU_CLOSE), UI_WHY_CHOSEN);
    CHECK_EQ(ui_menus_take_done(&mn), UI_MENU_NONE);
    CHECK(mn.menu_win == 0);
    clear();
    /* By the keyboard (Alt+Space: below the title bar's left end). */
    console.buttons = UI_WIN_MINIMISE | UI_WIN_MAXIMISE;
    ui_wm_open(&wm, &console);                      /* (191, 147) 642 x 433 */
    clear();
    ui_menus_window_menu(&mn, &console, 199, 179, true, false);
    CHECK(mn.menu_open && mn.menu.kind == UI_MENU_WIN && mn.menu.sel == 0 && mn.menu.ring);
    CHECK(same_rect(mn.menu.r, 199, 179, 264, 125));
    CHECK_EQ(mn.ev[0].why, UI_WHY_KEYBOARD);
    ui_menus_window_menu(&mn, &about, 10, 10, false, false);     /* never over an open menu */
    CHECK(mn.menu.kind == UI_MENU_WIN && mn.menu_win == &console);
    CHECK_EQ(key(UI_MKEY_DOWN), UI_MENUS_TAKEN);
    CHECK_EQ(mn.menu.sel, 1);
    CHECK_EQ(key(UI_MKEY_ENTER), UI_MENUS_TAKEN);   /* Maximise */
    CHECK(!mn.menu_open && console.maximised);
    CHECK_EQ(wevents(UI_EV_MAXIMISE), 1);
    clear();
    right(400, 16);                                 /* the maximised window's title bar */
    CHECK(mn.menu_open && mn.menu.kind == UI_MENU_WIN_MAX);
    click(450, 38);                                 /* Restore: 20..56 */
    CHECK(!console.maximised && same_rect(console.r, 191, 147, 642, 433));
    CHECK_EQ(wevents(UI_EV_UNMAXIMISE), 1);
    clear();
    /* The taskbar button's menus. */
    struct rect tb = ui_wm_task_rect(&wm, 0);
    right(tb.x + tb.w / 2, tb.y + tb.h / 2);
    /* 1.5 stage 15f (CHANGED): the button's own kind, UI_MENU_WIN -> UI_MENU_TASK_WIN (Pin to taskbar
     * last, greyed: the Console window here has no pin_key). */
    CHECK(mn.menu_open && mn.menu.kind == UI_MENU_TASK_WIN && mn.menu_win == &console);
    CHECK_EQ(mn.menu.greyed, 0x008);
    click(mn.menu.r.x + 100, mn.menu.r.y + 22);     /* Minimise */
    CHECK(console.minimised);
    CHECK_EQ(wevents(UI_EV_MINIMISE), 1);
    clear();
    right(tb.x + tb.w / 2, tb.y + tb.h / 2);
    CHECK(mn.menu_open && mn.menu.kind == UI_MENU_TASK_MIN);
    CHECK(strcmp(ui_menu_label(mn.menu.kind, 0), "Restore") == 0);
    click(mn.menu.r.x + 100, mn.menu.r.y + 22);     /* Restore */
    CHECK(!console.minimised && wm.focus == &console);
    clear();
    /* The empty taskbar's menu; the clock opens nothing. */
    mn.clock = (struct rect){ 970, 728, 54, 40 };
    right(990, 748);
    CHECK(!mn.menu_open);
    right(500, 740);
    CHECK(mn.menu_open && mn.menu.kind == UI_MENU_TASKBAR && mn.menu.greyed == 0x04);
    click(mn.menu.r.x + 100, mn.menu.r.y + 40 + 18);    /* Minimise all */
    CHECK(console.minimised);
    clear();
    right(500, 740);
    CHECK(mn.menu_open && (mn.menu.greyed & 0x06) == 0x02);  /* nothing shown; Restore all live */
    click(mn.menu.r.x + 100, mn.menu.r.y + 76 + 18);    /* Restore all */
    CHECK(!console.minimised);
    clear();
    /* The M button's right press: the M menu, as its left click. */
    right(20, 748);
    CHECK(mn.menu_open && mn.menu.kind == UI_MENU_M && mn.menu.sel == -1);
    CHECK(same_rect(mn.menu.r, 232, 48, 560, 672)); /* 1.5 stage 15e (CHANGED): the M panel; 1.6a R4-3 (CHANGED) */
    CHECK_EQ(last_why(UI_MEV_MENU_OPEN), UI_WHY_MOUSE);
    CHECK_EQ(key(UI_MKEY_ESC), UI_MENUS_TAKEN);
    CHECK(!mn.menu_open);
    clear();
}

/* 1.5 stage 15e (note (17)(d); the owner's decisions, 2026-12-07): the M
 * panel with the caller's tiles (panel_tiles: 10 here, two rows), placed by
 * them; a pinned tile chosen leaves UI_MENU_M_TILE and the tile
 * (ui_menus_take_tile); a right press on a tile opens its menu over the
 * panel at the press (M pinned tile at a pin, M app tile at an app), the
 * panel kept under it with that tile selected; Esc, or a press on the panel
 * outside the menu, closes the menu alone (the panel again, the same tile
 * selected); Open and Copy as path close both, as do the Super key and a
 * press outside both; Unpin from M panel leaves the panel open and, after
 * the caller removed the pin, ui_menus_panel_refresh selects the next tile
 * (the one before when it was the last; the panel shrinks with its rows);
 * an app tile's Open as the app's tile; the Menu key on the selected tile
 * by the keyboard (its first row, the ring), nothing on Power...; the item
 * menus' Pin row, and its alternative while the caller's alt bit is set.
 * The panel is 640 x 712 at (8, 8) whatever its tiles (the owner's
 * decision, 2026-12-07); tile k at (32 + 96 (k mod 6), 112 + 88 (k div 6)).
 * 1.6a R4-3 (CHANGED; the owner's Q1, Q5'): the Medium panel, 560 x 672
 * at (232, 48) whatever its tiles; tile k at (260 + 84 (k mod 6), 168 +
 * 84 (k div 6)), 84 x 84; every point below moved into the same tile. */
static uint32_t panel_n = 10;

static uint32_t panel_count(void)
{
    return panel_n;
}

static void test_s15e_panel(void)
{
    setup();
    panel_n = 10;
    mn.panel_tiles = panel_count;
    click(20, 748);
    CHECK(mn.menu_open && mn.menu.kind == UI_MENU_M && mn.menu.tiles == 10);
    CHECK(same_rect(mn.menu.r, 232, 48, 560, 672));
    int opens = 0;
    for (uint32_t i = 0; i < mn.n_ev; i++)
        if (mn.ev[i].kind == UI_MEV_MENU_OPEN) {
            opens++;
            CHECK_EQ(mn.ev[i].tiles, 10);
        }
    CHECK_EQ(opens, 1);
    clear();
    click(470, 280);                                /* tile 8: (428, 252), the second row's third */
    CHECK(!mn.menu_open);
    CHECK_EQ(last_why(UI_MEV_MENU_CLOSE), UI_WHY_CHOSEN);
    CHECK_EQ(ui_menus_take_done(&mn), UI_MENU_M_TILE);
    CHECK_EQ(ui_menus_take_tile(&mn), 8);
    CHECK_EQ(ui_menus_take_tile(&mn), -1);
    clear();
    /* A pinned tile's menu at the press, over the panel: tile 5 at (680, 168). */
    click(20, 748);
    clear();
    right(700, 200);
    CHECK(mn.menu_open && mn.menu.kind == UI_MENU_M_PIN && mn.menu.sel == -1);
    CHECK(same_rect(mn.menu.r, 700, 200, 264, 161));     /* 1.5 stage 15f (CHANGED): 125 -> 161 */
    CHECK(mn.panel_under && mn.panel.kind == UI_MENU_M && mn.panel.sel == 5 && mn.panel.tiles == 10);
    CHECK_EQ(mevents(UI_MEV_MENU_CLOSE), 0);       /* the panel stays open under it */
    CHECK_EQ(last_why(UI_MEV_MENU_OPEN), UI_WHY_MOUSE);
    CHECK_EQ(mn.m_state, UI_M_OPEN);
    /* Esc closes the menu alone: the panel again, tile 5 still selected. */
    clear();
    CHECK_EQ(key(UI_MKEY_ESC), UI_MENUS_TAKEN);
    CHECK(mn.menu_open && mn.menu.kind == UI_MENU_M && !mn.panel_under && mn.menu.sel == 5);
    CHECK(same_rect(mn.menu.r, 232, 48, 560, 672));
    CHECK_EQ(mevents(UI_MEV_MENU_CLOSE), 1);
    CHECK_EQ(last_why(UI_MEV_MENU_CLOSE), UI_WHY_ESC);
    CHECK_EQ(last_why(UI_MEV_MENU_OPEN), UI_WHY_TILE_MENU);
    CHECK_EQ(mn.m_state, UI_M_OPEN);
    CHECK_EQ(ui_menus_take_done(&mn), UI_MENU_NONE);
    clear();
    /* A press on the panel outside the menu: the menu alone too. */
    right(700, 200);
    CHECK(mn.panel_under);
    clear();
    tpress(300, 200);                               /* on tile 0, outside the menu */
    CHECK(mn.menu_open && mn.menu.kind == UI_MENU_M && !mn.panel_under && mn.menu.sel == 5);
    trelease(300, 200);
    CHECK(mn.menu_open && mn.menu.kind == UI_MENU_M);
    CHECK_EQ(ui_menus_take_done(&mn), UI_MENU_NONE);
    CHECK_EQ(last_why(UI_MEV_MENU_CLOSE), UI_WHY_OUTSIDE);
    clear();
    /* A press outside both: both close. */
    right(700, 200);
    clear();
    tpress(900, 600);                               /* 1.6a R4-3 (CHANGED): (900, 300) is in the menu now */
    trelease(900, 600);
    CHECK(!mn.menu_open && !mn.panel_under);
    CHECK_EQ(mevents(UI_MEV_MENU_CLOSE), 2);
    CHECK_EQ(last_why(UI_MEV_MENU_CLOSE), UI_WHY_OUTSIDE);
    clear();
    /* Copy as path closes both (the menu's and the panel's "closed"). */
    click(20, 748);
    right(700, 200);
    clear();
    click(750, 200 + 40 + 18);
    CHECK(!mn.menu_open && !mn.panel_under);
    CHECK_EQ(mevents(UI_MEV_MENU_CLOSE), 2);
    CHECK_EQ(last_why(UI_MEV_MENU_CLOSE), UI_WHY_CHOSEN);
    CHECK_EQ(ui_menus_take_done(&mn), UI_MENU_F_COPY_PATH);
    CHECK_EQ(ui_menus_take_tile(&mn), 5);
    clear();
    /* Open closes both: the tile's choice. */
    click(20, 748);
    right(700, 200);
    click(750, 200 + 4 + 18);
    CHECK(!mn.menu_open && !mn.panel_under);
    CHECK_EQ(ui_menus_take_done(&mn), UI_MENU_M_TILE);
    CHECK_EQ(ui_menus_take_tile(&mn), 5);
    clear();
    /* Unpin from M panel: the menu closes, the panel stays; once the
     * caller removed the pin, the next tile (now at 5) is selected. */
    click(20, 748);
    right(700, 200);
    clear();
    click(750, 200 + 85 + 18);
    CHECK(mn.menu_open && mn.menu.kind == UI_MENU_M && !mn.panel_under && mn.menu.sel == 5);
    CHECK_EQ(mevents(UI_MEV_MENU_CLOSE), 1);
    CHECK_EQ(last_why(UI_MEV_MENU_OPEN), UI_WHY_TILE_MENU);
    CHECK_EQ(ui_menus_take_done(&mn), UI_MENU_UNPIN);
    CHECK_EQ(ui_menus_take_tile(&mn), 5);
    panel_n = 9;                                    /* the caller removed pin 5 */
    ui_menus_panel_refresh(&mn, 5);
    CHECK(mn.menu_open && mn.menu.tiles == 9 && mn.menu.sel == 5);
    CHECK(same_rect(mn.menu.r, 232, 48, 560, 672));     /* the panel keeps its size */
    clear();
    /* The last tile unpinned: the one before selected. Tile 8 of 9 at (428, 252). */
    right(470, 280);
    CHECK(mn.menu_open && mn.menu.kind == UI_MENU_M_PIN && mn.panel_under && mn.panel.sel == 8);
    CHECK(same_rect(mn.menu.r, 470, 280, 264, 161));     /* 1.5 stage 15f (CHANGED): 125 -> 161 */
    click(520, 280 + 85 + 18);
    CHECK_EQ(ui_menus_take_done(&mn), UI_MENU_UNPIN);
    CHECK_EQ(ui_menus_take_tile(&mn), 8);
    panel_n = 8;
    ui_menus_panel_refresh(&mn, 8);
    CHECK(mn.menu_open && mn.menu.tiles == 8 && mn.menu.sel == 7);
    clear();
    /* Tile 7 of 8 at (344, 252). */
    right(380, 280);
    click(430, 280 + 85 + 18);
    CHECK_EQ(ui_menus_take_done(&mn), UI_MENU_UNPIN);
    CHECK_EQ(ui_menus_take_tile(&mn), 7);
    panel_n = 7;
    ui_menus_panel_refresh(&mn, 7);
    CHECK(mn.menu_open && mn.menu.tiles == 7 && mn.menu.sel == 6);
    CHECK(same_rect(mn.menu.r, 232, 48, 560, 672));
    CHECK_EQ(last_why(UI_MEV_MENU_OPEN), UI_WHY_TILE_MENU);
    /* 1.6a R4-3 (the fresh-eyes review's LOW): a refresh with no tile
     * removed keeps All apps (tiles + 1) and Power... (tiles) selected as
     * the tile count changes, never a tile in their place. */
    mn.menu.sel = 8;                                /* All apps of 7 tiles */
    panel_n = 9;
    ui_menus_panel_refresh(&mn, -1);
    CHECK(mn.menu.tiles == 9 && mn.menu.sel == 10);
    CHECK_EQ(ui_menu_row_action(&mn.menu, mn.menu.sel), UI_MENU_M_ALL);
    mn.menu.sel = 9;                                /* Power... of 9 tiles */
    panel_n = 11;
    ui_menus_panel_refresh(&mn, -1);
    CHECK(mn.menu.tiles == 11 && mn.menu.sel == 11);
    panel_n = 7;
    ui_menus_panel_refresh(&mn, -1);
    CHECK(mn.menu.tiles == 7 && mn.menu.sel == 7);
    key(UI_MKEY_ESC);
    CHECK(!mn.menu_open);
    clear();
    panel_n = 10;
    /* An app tile's menu: Open alone, as the app's tile, closing both (Console: tile 1 at (344, 168)). */
    click(20, 748);
    right(380, 200);
    CHECK(mn.menu_open && mn.menu.kind == UI_MENU_M_APP && mn.panel_under);
    CHECK(same_rect(mn.menu.r, 380, 200, 264, 89));      /* 1.5 stage 15f (CHANGED): 44 -> 89 */
    click(430, 200 + 4 + 18);
    CHECK(!mn.menu_open && !mn.panel_under && console.open && wm.focus == &console);
    CHECK_EQ(ui_menus_take_done(&mn), UI_MENU_CONSOLE);
    CHECK_EQ(ui_menus_take_tile(&mn), -1);
    clear();
    /* No menu on Power... or the header: the panel stays. 1.6a R4-3
     * (CHANGED): the search part (no header row); none on All apps either. */
    click(20, 748);
    right(700, 688);                                /* Power... */
    CHECK(mn.menu_open && mn.menu.kind == UI_MENU_M && !mn.panel_under);
    right(300, 60);                                 /* the search part */
    CHECK(mn.menu_open && mn.menu.kind == UI_MENU_M && !mn.panel_under);
    right(700, 140);                                /* All apps */
    CHECK(mn.menu_open && mn.menu.kind == UI_MENU_M && !mn.panel_under);
    key(UI_MKEY_ESC);
    clear();
    /* By the keyboard: the Menu key on tile 4 (596, 168) opens its menu at
     * its centre. 1.6a S4c-2 (CHANGED): the first pin is tile 4 (was 3,
     * (512, 168)): Settings is tile 3. */
    key(UI_MKEY_WINDOWS);
    key(UI_MKEY_RIGHT);
    key(UI_MKEY_RIGHT);
    key(UI_MKEY_RIGHT);
    key(UI_MKEY_RIGHT);
    CHECK_EQ(mn.menu.sel, 4);
    clear();
    CHECK_EQ(key(UI_MKEY_MENU), UI_MENUS_TAKEN);
    CHECK(mn.menu_open && mn.menu.kind == UI_MENU_M_PIN && mn.menu.sel == 0 && mn.menu.ring && mn.panel_under);
    CHECK(same_rect(mn.menu.r, 596 + 42, 168 + 42, 264, 161));     /* 1.5 stage 15f (CHANGED); 1.6a R4-3 (CHANGED) */
    CHECK_EQ(last_why(UI_MEV_MENU_OPEN), UI_WHY_KEYBOARD);
    /* Esc: back to the panel, tile 4 still selected with the ring. */
    CHECK_EQ(key(UI_MKEY_ESC), UI_MENUS_TAKEN);
    CHECK(mn.menu_open && mn.menu.kind == UI_MENU_M && mn.menu.sel == 4 && mn.menu.ring && !mn.panel_under);
    CHECK_EQ(key(UI_MKEY_MENU), UI_MENUS_TAKEN);
    CHECK(mn.menu_open && mn.menu.kind == UI_MENU_M_PIN);
    CHECK_EQ(key(UI_MKEY_ENTER), UI_MENUS_TAKEN);
    CHECK(!mn.menu_open && !mn.panel_under);
    CHECK_EQ(ui_menus_take_done(&mn), UI_MENU_M_TILE);
    CHECK_EQ(ui_menus_take_tile(&mn), 4);
    clear();
    /* The Super key closes a tile's menu and the panel under it. */
    key(UI_MKEY_WINDOWS);
    key(UI_MKEY_MENU);                              /* Files, an app tile */
    CHECK(mn.menu_open && mn.menu.kind == UI_MENU_M_APP && mn.panel_under);
    clear();
    CHECK_EQ(key(UI_MKEY_WINDOWS), UI_MENUS_TAKEN);
    CHECK(!mn.menu_open && !mn.panel_under);
    CHECK_EQ(mevents(UI_MEV_MENU_CLOSE), 2);
    CHECK_EQ(last_why(UI_MEV_MENU_CLOSE), UI_WHY_WINDOWS);
    clear();
    key(UI_MKEY_WINDOWS);
    key(UI_MKEY_LEFT);                              /* Power... */
    CHECK_EQ(mn.menu.sel, 10);
    key(UI_MKEY_MENU);
    CHECK(mn.menu_open && mn.menu.kind == UI_MENU_M && !mn.panel_under);
    key(UI_MKEY_ESC);
    clear();
    /* The item menus' Pin row and its alternative. */
    ui_menus_open_alt(&mn, UI_MENU_DESK_ITEM, 100, 100, false, 0, 0, 0x100);
    CHECK(mn.menu_open && mn.menu.alt == 0x100 && mn.ev[0].alt == 0x100);
    CHECK(same_rect(mn.menu.r, 100, 100, 264, 404));     /* 1.5 stage 15f (CHANGED): 368 -> 404 */
    click(200, 100 + 328 + 18);
    CHECK_EQ(ui_menus_take_done(&mn), UI_MENU_UNPIN);
    clear();
    ui_menus_open_at(&mn, UI_MENU_FILES_ITEM, 100, 100, false, 0, 0);
    CHECK_EQ(mn.menu.alt, 0);
    click(200, 100 + 328 + 18);
    CHECK_EQ(ui_menus_take_done(&mn), UI_MENU_PIN);
    clear();
    ui_menus_open_at(&mn, UI_MENU_FILES_ITEM, 100, 100, true, 0xFF, 0);    /* only the Pin row live */
    CHECK_EQ(mn.menu.sel, 8);
    key(UI_MKEY_ESC);
    clear();
    mn.panel_tiles = 0;
}

/* 1.5 stage 15e (the owner's decision, 2026-12-07: pages, as Windows 11
 * does for pinned apps): at 800 x 600 the panel is 640 x 544 at (8, 8),
 * its grid (8, 112) 640 x 344: 3 rows, 18 tiles a page, so 35 tiles take 2
 * pages, their dots' cells (312, 456) and (328, 456), 16 x 40. Up from the
 * first row selects Power... (no page change); Up from Power... the last
 * tile, its page shown ("page" event: 2 of 2); Down from it Power... (none
 * below); Down from Power... the first tile (page 1 again); the wheel over
 * the panel a page a notch, clamped (no event when nothing changes), not
 * taken outside it; PgDn and PgUp change the page, the keyboard's
 * selection moving to the new page's first tile; a press on a dot shows
 * its page; with a tile's menu over the panel the wheel is not the
 * panel's; the Super key opens on page 1 with Files selected. 1.6a R4-3
 * (CHANGED): the Medium panel at (120, 8) 560 x 544, its grid (120, 128)
 * 560 x 320 (3 rows of 84), the dots' cells (384, 448) and (400, 448);
 * tile 0 at (148, 128); every point moved into the same place. */
static uint32_t panel_35(void)
{
    return 35;
}

static int page_ev(int k)
{
    int n = 0;
    for (uint32_t i = 0; i < mn.n_ev; i++)
        if (mn.ev[i].kind == UI_MEV_MENU_PAGE && n++ == k)
            return mn.ev[i].state * 10 + mn.ev[i].pages;
    return -1;
}

static void test_s15e_pages(void)
{
    struct ui_fonts f = fonts_4();
    ui_damage_init(&dmg, 800, 600);
    ui_wm_init(&wm, 800, 600, 560, 4, &dmg);
    ui_menus_init(&mn, &wm, &about, &console, (struct rect){ 0, 560, 40, 40 }, &f);
    mn.panel_tiles = panel_35;
    CHECK_EQ(ui_menus_key(&mn, UI_MKEY_WINDOWS, true), UI_MENUS_TAKEN);
    ui_menus_key(&mn, UI_MKEY_WINDOWS, false);
    CHECK(mn.menu_open && mn.menu.tiles == 35 && mn.menu.sel == 0 && mn.menu.page == 0);
    CHECK(same_rect(mn.menu.r, 120, 8, 560, 544));
    clear();
    key(UI_MKEY_UP);
    CHECK(mn.menu.sel == 35 && mn.menu.page == 0 && mevents(UI_MEV_MENU_PAGE) == 0);
    key(UI_MKEY_UP);                                /* the last tile: its page shown */
    CHECK(mn.menu.sel == 34 && mn.menu.page == 1 && mevents(UI_MEV_MENU_PAGE) == 1 && page_ev(0) == 12);
    key(UI_MKEY_DOWN);
    CHECK(mn.menu.sel == 35 && mn.menu.page == 1);
    key(UI_MKEY_DOWN);
    CHECK(mn.menu.sel == 0 && mn.menu.page == 0 && mevents(UI_MEV_MENU_PAGE) == 2 && page_ev(1) == 2);
    key(UI_MKEY_RIGHT);                             /* across a row on the same page: no page change */
    CHECK(mn.menu.sel == 1 && mn.menu.page == 0 && mevents(UI_MEV_MENU_PAGE) == 2);
    clear();
    CHECK(ui_menus_wheel(&mn, 300, 300, 1) && mn.menu.page == 1);
    CHECK(mn.menu.sel == 18 && mn.menu.ring);       /* the keyboard's selection: the page's first tile */
    CHECK(ui_menus_wheel(&mn, 300, 300, 5) && mn.menu.page == 1);       /* no page 3: nothing changes */
    CHECK_EQ(mevents(UI_MEV_MENU_PAGE), 1);
    CHECK(!ui_menus_wheel(&mn, 700, 300, -1) && mn.menu.page == 1);     /* not over the panel */
    CHECK(!ui_menus_wheel(&mn, 100, 300, -1) && mn.menu.page == 1);     /* 1.6a R4-3: left of it */
    CHECK(ui_menus_wheel(&mn, 300, 300, -3) && mn.menu.page == 0 && mn.menu.sel == 0);
    clear();
    key(UI_MKEY_PGDN);
    CHECK(mn.menu.page == 1 && mn.menu.sel == 18 && page_ev(0) == 12);
    key(UI_MKEY_PGDN);                              /* the last page: nothing */
    CHECK(mn.menu.page == 1 && mevents(UI_MEV_MENU_PAGE) == 1);
    key(UI_MKEY_PGUP);
    CHECK(mn.menu.page == 0 && mn.menu.sel == 0);
    key(UI_MKEY_PGDN);
    right(180, 160);                                /* tile 18's menu over page 2 */
    CHECK(mn.menu.kind == UI_MENU_M_PIN && mn.panel.page == 1);
    key(UI_MKEY_ESC);                               /* back on page 2 */
    CHECK(mn.menu.kind == UI_MENU_M && mn.menu.page == 1 && mn.menu.sel == 18);
    key(UI_MKEY_PGUP);                              /* the pointer's selection: none on page 1 */
    CHECK(mn.menu.page == 0 && mn.menu.sel == -1);
    clear();
    tpress(405, 470);                               /* page 2's dot */
    CHECK(mn.menu.page == 1 && mn.menu_open && page_ev(0) == 12);
    trelease(405, 470);
    CHECK(mn.menu_open && mn.menu.page == 1);
    click(392, 470);                                /* page 1's dot */
    CHECK(mn.menu.page == 0 && mn.menu_open);
    clear();
    right(180, 160);                                /* tile 0's menu over the panel */
    CHECK(mn.menu_open && mn.menu.kind == UI_MENU_M_APP && mn.panel_under);
    CHECK(!ui_menus_wheel(&mn, 300, 140, 1) && mn.panel.page == 0);
    key(UI_MKEY_ESC);
    key(UI_MKEY_ESC);
    CHECK(!mn.menu_open);
    clear();
    key(UI_MKEY_WINDOWS);                           /* opens on page 1, Files selected */
    key(UI_MKEY_PGDN);
    key(UI_MKEY_WINDOWS);
    CHECK(!mn.menu_open);
    key(UI_MKEY_WINDOWS);
    CHECK(mn.menu_open && mn.menu.page == 0 && mn.menu.sel == 0);
    key(UI_MKEY_ESC);
    clear();
    mn.panel_tiles = 0;
}

/* 1.5 stage 15f (note (17)(e); the owner's decisions, 2026-12-07): a
 * right press on a taskbar button opens its menu at the press: a pin's
 * button with no window UI_MENU_TASK_PIN (Open, Unpin from taskbar; the
 * pin left in done_pin), a window's button the window menu's rows then
 * Pin to taskbar (the window left in done_win): shown as Unpin from
 * taskbar when the window's pin_key is pinned, greyed when it has none or
 * the taskbar holds 9 pins; the close-only window's own kind; by the
 * keyboard its first row and the ring; the tiles' menus' Pin row by the
 * tile's key (an app's label, a pin's tile_key). */
static const char *tile_key_of(int tile)
{
    return tile == 5 ? "/home/user/notes.txt" : 0;
}

/* 1.6a R4-2c: the fixed tiles (Files, Console; ui_wm_set_fixed) are never
 * unpinned: a fixed tile with no window, its Unpin row greyed; a window on
 * a fixed tile, its Unpin from taskbar row greyed; the taskbar full at 9
 * of the owner's pins, the fixed ones not counted (8 leave Pin to
 * taskbar working, where 10 pins in all greyed it before). */
static void test_r4_fixed_menus(void)
{
    setup();
    ui_wm_set_taskbar(&wm, 44, 952);
    console.buttons = UI_WIN_MINIMISE | UI_WIN_MAXIMISE;
    console.pin_key = "Console";
    about.pin_key = "About";
    static const struct ui_task_pin fixed[2] = { { "Files", "Files", UI_ICON_FOLDER, UI_BUTTON_NORMAL, 0 },
                                                 { "Console", "Console", UI_ICON_CONSOLE, UI_BUTTON_NORMAL, 0 } };
    ui_wm_set_fixed(&wm, 2, fixed);
    struct ui_task_pin pins[UI_TASK_PINS_MAX];
    static const char *const keys[UI_TASK_PINS_MAX] = { "/a", "/b", "/c", "/d", "/e", "/f", "/g", "/h", "/i" };
    for (int i = 0; i < (int)UI_TASK_PINS_MAX; i++)
        pins[i] = (struct ui_task_pin){ keys[i], keys[i] + 1, UI_ICON_OPEN, UI_BUTTON_NORMAL, 0 };
    ui_wm_set_pins(&wm, 8, pins);
    CHECK(wm.npins == 10 && wm.nfixed == 2);
    clear();
    /* Files' fixed tile with no window: Open, Unpin greyed. */
    struct rect b0 = ui_wm_task_rect(&wm, 0);
    right(b0.x + 20, b0.y + 20);
    CHECK(mn.menu_open && mn.menu.kind == UI_MENU_TASK_PIN && mn.menu_pin == 0 && mn.menu.greyed == 0x002);
    click(mn.menu.r.x + 100, mn.menu.r.y + 49 + 18);     /* the greyed row: nothing chosen */
    CHECK(mn.menu_open);
    CHECK_EQ(ui_menus_take_done(&mn), UI_MENU_NONE);
    key(UI_MKEY_ESC);
    clear();
    /* Console's window on its fixed tile: Unpin from taskbar shown, greyed. */
    ui_wm_open(&wm, &console);
    clear();
    CHECK_EQ(ui_wm_task_slot_of(&wm, &console), 1);
    struct rect b1 = ui_wm_task_rect(&wm, 1);
    right(b1.x + 20, b1.y + 20);
    CHECK(mn.menu_open && mn.menu.kind == UI_MENU_TASK_WIN && mn.menu.alt == 0x008 && mn.menu.greyed == 0x008);
    key(UI_MKEY_ESC);
    clear();
    /* About, not pinned, with 8 of the owner's pins: Pin to taskbar works. */
    ui_wm_open(&wm, &about);
    clear();
    int ka = ui_wm_task_slot_of(&wm, &about);
    CHECK_EQ(ka, 10);
    struct rect ba = ui_wm_task_rect(&wm, ka);
    CHECK(same_rect(ba, 44 + 10 * 44, 729, 40, 39));
    right(ba.x + 20, ba.y + 20);
    CHECK(mn.menu_open && mn.menu.kind == UI_MENU_TASK_WIN_CLOSE && mn.menu.greyed == 0);
    key(UI_MKEY_ESC);
    clear();
    /* 9 of the owner's pins: full, greyed. */
    ui_wm_set_pins(&wm, 9, pins);
    CHECK_EQ(wm.npins, 11);
    clear();
    ui_menus_task_menu(&mn, ui_wm_task_slot_of(&wm, &about), 500, 700, false);
    CHECK(mn.menu_open && mn.menu.kind == UI_MENU_TASK_WIN_CLOSE && mn.menu.greyed == 0x002);
    key(UI_MKEY_ESC);
    clear();
}

static void test_s15f_task_menus(void)
{
    setup();
    ui_wm_set_taskbar(&wm, 44, 952);
    console.buttons = UI_WIN_MINIMISE | UI_WIN_MAXIMISE;
    console.pin_key = "Console";
    about.pin_key = "About";
    struct ui_task_pin pins[UI_TASK_PINS_MAX] = { { "Console", "Console", UI_ICON_CONSOLE, UI_BUTTON_NORMAL, 0 },
                                                  { "/home/user/notes.txt", "notes.txt", UI_ICON_OPEN,
                                                    UI_BUTTON_NORMAL, 0 } };
    ui_wm_set_pins(&wm, 2, pins);
    clear();
    /* The pin with no window: Open. */
    struct rect b1 = ui_wm_task_rect(&wm, 1);
    CHECK(same_rect(b1, 88, 729, 40, 39));
    right(b1.x + 20, b1.y + 20);
    CHECK(mn.menu_open && mn.menu.kind == UI_MENU_TASK_PIN && mn.menu_pin == 1 && mn.menu.sel == -1);
    CHECK(same_rect(mn.menu.r, 108, 728 - 89, 264, 89));     /* above the taskbar */
    CHECK(mn.menu.greyed == 0 && mn.menu.alt == 0);
    click(mn.menu.r.x + 100, mn.menu.r.y + 4 + 18);
    CHECK(!mn.menu_open);
    CHECK_EQ(ui_menus_take_done(&mn), UI_MENU_F_OPEN);
    CHECK_EQ(ui_menus_take_pin(&mn), 1);
    CHECK_EQ(ui_menus_take_pin(&mn), -1);
    clear();
    /* Unpin from taskbar. */
    right(b1.x + 20, b1.y + 20);
    click(mn.menu.r.x + 100, mn.menu.r.y + 49 + 18);
    CHECK_EQ(ui_menus_take_done(&mn), UI_MENU_TUNPIN);
    CHECK_EQ(ui_menus_take_pin(&mn), 1);
    CHECK(ui_menus_take_win(&mn) == 0);
    clear();
    /* The pinned Console with its window: Unpin from taskbar, the window left. */
    ui_wm_open(&wm, &console);
    clear();
    CHECK_EQ(ui_wm_task_slot_of(&wm, &console), 0);
    struct rect b0 = ui_wm_task_rect(&wm, 0);
    right(b0.x + 20, b0.y + 20);
    CHECK(mn.menu_open && mn.menu.kind == UI_MENU_TASK_WIN && mn.menu_win == &console);
    CHECK(mn.menu.greyed == 0 && mn.menu.alt == 0x008);
    CHECK(strcmp(ui_menu_label_alt(mn.menu.kind, 3, mn.menu.alt), "Unpin from taskbar") == 0);
    CHECK_EQ(mn.ev[0].alt, 0x008);
    click(mn.menu.r.x + 100, mn.menu.r.y + 130 + 18);
    CHECK(!mn.menu_open && console.open);
    CHECK_EQ(ui_menus_take_done(&mn), UI_MENU_TUNPIN);
    CHECK(ui_menus_take_win(&mn) == &console);
    CHECK(ui_menus_take_win(&mn) == 0);
    CHECK_EQ(ui_menus_take_pin(&mn), -1);
    clear();
    /* About, not pinned: its button after the pins, the close-only kind, Pin to taskbar. */
    ui_wm_open(&wm, &about);
    clear();
    CHECK_EQ(ui_wm_task_slot_of(&wm, &about), 2);
    struct rect b2 = ui_wm_task_rect(&wm, 2);
    right(b2.x + 20, b2.y + 20);
    CHECK(mn.menu_open && mn.menu.kind == UI_MENU_TASK_WIN_CLOSE && mn.menu_win == &about);
    CHECK(mn.menu.greyed == 0 && mn.menu.alt == 0);
    click(mn.menu.r.x + 100, mn.menu.r.y + 49 + 18);
    CHECK_EQ(ui_menus_take_done(&mn), UI_MENU_TPIN);
    CHECK(ui_menus_take_win(&mn) == &about);
    clear();
    /* By the keyboard: the first row, the ring. */
    ui_menus_task_menu(&mn, 2, b2.x + 20, b2.y, true);
    CHECK(mn.menu_open && mn.menu.kind == UI_MENU_TASK_WIN_CLOSE && mn.menu.sel == 0 && mn.menu.ring);
    CHECK_EQ(last_why(UI_MEV_MENU_OPEN), UI_WHY_KEYBOARD);
    ui_menus_task_menu(&mn, 0, 10, 10, false);      /* never over an open menu */
    CHECK(mn.menu.kind == UI_MENU_TASK_WIN_CLOSE);
    CHECK_EQ(key(UI_MKEY_ESC), UI_MENUS_TAKEN);
    CHECK(!mn.menu_open && about.open);
    ui_menus_task_menu(&mn, 7, 10, 10, false);      /* no such button */
    CHECK(!mn.menu_open);
    clear();
    /* 9 pins: an unpinned window's Pin to taskbar greyed, a click on it chooses nothing. */
    static const char *const keys[UI_TASK_PINS_MAX] = { "/a", "/b", "/c", "/d", "/e", "/f", "/g", "/h", "/i" };
    for (int i = 0; i < (int)UI_TASK_PINS_MAX; i++)
        pins[i] = (struct ui_task_pin){ keys[i], keys[i] + 1, UI_ICON_OPEN, UI_BUTTON_NORMAL, 0 };
    ui_wm_set_pins(&wm, UI_TASK_PINS_MAX, pins);
    clear();
    int ka = ui_wm_task_slot_of(&wm, &about);
    CHECK(ka >= 9 && ka <= 10);
    struct rect ba = ui_wm_task_rect(&wm, ka);
    right(ba.x + 20, ba.y + 20);
    CHECK(mn.menu_open && mn.menu.kind == UI_MENU_TASK_WIN_CLOSE && mn.menu.greyed == 0x002 && mn.menu.alt == 0);
    click(mn.menu.r.x + 100, mn.menu.r.y + 49 + 18);
    CHECK(mn.menu_open);
    CHECK_EQ(ui_menus_take_done(&mn), UI_MENU_NONE);
    key(UI_MKEY_ESC);
    clear();
    /* The tiles' menus: an app's key is its label (Console pinned: Unpin), a pin's the caller's. */
    pins[0] = (struct ui_task_pin){ "Console", "Console", UI_ICON_CONSOLE, UI_BUTTON_NORMAL, 0 };
    ui_wm_set_pins(&wm, 1, pins);
    mn.tile_key = tile_key_of;
    mn.panel_tiles = panel_count;
    panel_n = 10;
    clear();
    click(20, 748);
    right(380, 200);                                /* Console's tile (1.6a R4-3 (CHANGED): its new place) */
    CHECK(mn.menu_open && mn.menu.kind == UI_MENU_M_APP && mn.menu.alt == 0x002 && mn.menu.greyed == 0);
    click(430, 200 + 49 + 18);
    CHECK(!mn.menu_open && !mn.panel_under);
    CHECK_EQ(ui_menus_take_done(&mn), UI_MENU_TUNPIN);
    CHECK_EQ(ui_menus_take_tile(&mn), 1);
    clear();
    click(20, 748);
    right(470, 200);                                /* About's tile, not pinned */
    CHECK(mn.menu_open && mn.menu.kind == UI_MENU_M_APP && mn.menu.alt == 0 && mn.menu.greyed == 0);
    key(UI_MKEY_ESC);
    key(UI_MKEY_ESC);
    clear();
    click(20, 748);
    right(700, 200);                                /* tile 5, a pin with a key */
    CHECK(mn.menu_open && mn.menu.kind == UI_MENU_M_PIN && mn.menu.alt == 0 && mn.menu.greyed == 0);
    click(730, 200 + 121 + 18);
    CHECK_EQ(ui_menus_take_done(&mn), UI_MENU_TPIN);
    CHECK_EQ(ui_menus_take_tile(&mn), 5);
    clear();
    mn.tile_key = 0;                                /* no key: greyed */
    click(20, 748);
    right(700, 200);
    CHECK(mn.menu_open && mn.menu.kind == UI_MENU_M_PIN && mn.menu.greyed == 0x008);
    key(UI_MKEY_ESC);
    key(UI_MKEY_ESC);
    mn.panel_tiles = 0;
    clear();
}

static void test_keyboard(void)
{
    setup();
    clear();
    CHECK_EQ(ui_menus_key(&mn, UI_MKEY_WINDOWS, true), UI_MENUS_TAKEN);
    CHECK(mn.menu_open && mn.menu.kind == UI_MENU_M && mn.menu.sel == 0 && mn.menu.ring);
    CHECK_EQ(last_why(UI_MEV_MENU_OPEN), UI_WHY_KEY);
    CHECK_EQ(mn.m_state, UI_M_OPEN);
    CHECK_EQ(ui_menus_key(&mn, UI_MKEY_WINDOWS, false), UI_MENUS_TAKEN);
    CHECK(mn.menu_open);
    /* 1.5 stage 15b (CHANGED): four rows (About, Console, Files, Power...).
     * 1.5 stage 15e (CHANGED): the M panel's grid (Files, Console, About,
     * then Power...): Right and Left through them, wrapping around; Down
     * from the row of tiles to Power... and back to the first; Up from
     * Power... to the last tile. 1.6a S4c-2 (CHANGED): Settings is tile 3,
     * the last one; Power... is row 4 (was 3). */
    key(UI_MKEY_RIGHT);
    CHECK(mn.menu.sel == 1 && mn.menu.ring);
    key(UI_MKEY_RIGHT);
    CHECK_EQ(mn.menu.sel, 2);
    key(UI_MKEY_RIGHT);
    CHECK_EQ(mn.menu.sel, 3);
    key(UI_MKEY_RIGHT);
    CHECK_EQ(mn.menu.sel, 4);
    key(UI_MKEY_RIGHT);
    CHECK_EQ(mn.menu.sel, 0);
    key(UI_MKEY_LEFT);
    CHECK_EQ(mn.menu.sel, 4);
    key(UI_MKEY_DOWN);
    CHECK_EQ(mn.menu.sel, 0);
    key(UI_MKEY_DOWN);
    CHECK_EQ(mn.menu.sel, 4);
    key(UI_MKEY_UP);
    CHECK_EQ(mn.menu.sel, 3);
    key(UI_MKEY_UP);
    CHECK_EQ(mn.menu.sel, 4);
    clear();
    /* The pointer off the rows keeps the keyboard's selection. */
    move(700, 100);
    CHECK(mn.menu.sel == 4 && mn.menu.ring);
    move(380, 200);                                 /* 1.6a R4-3 (CHANGED): Console's new place */
    CHECK(mn.menu.sel == 1 && !mn.menu.ring);
    move(700, 100);
    CHECK_EQ(mn.menu.sel, -1);
    key(UI_MKEY_ENTER);                             /* none selected: nothing */
    CHECK(mn.menu_open);
    key(UI_MKEY_UP);                                /* 1.5 stage 15e (CHANGED): none selected: the first tile */
    CHECK(mn.menu.sel == 0 && mn.menu.ring);
    key(UI_MKEY_LEFT);
    CHECK(mn.menu.sel == 4 && mn.menu.ring);
    key(UI_MKEY_ENTER);
    CHECK(!mn.menu_open && mn.dlg_open && mn.dlg.ring && mn.dlg.focus == UI_DLG_CANCEL);
    CHECK(same_rect(mn.dlg.w.r, 332, 278, 360, 172));
    clear();
}

/* The last event of kind k (its state), or -2. */
static int last_state(enum ui_menus_ev_kind k)
{
    int st = -2;
    for (uint32_t i = 0; i < mn.n_ev; i++)
        if (mn.ev[i].kind == k)
            st = mn.ev[i].state;
    return st;
}

/* 1.6a R4-3 (the owner's GO on R4-3: type-to-search, arrows, Tab, Enter,
 * Esc clears then closes; app names only, word-start matching; the field
 * hidden if search cannot work): the caller's query buffer
 * (ui_menus_set_search); typing with the panel open moves the keyboard
 * focus to the field and edits the query (Backspace '\b'; a control
 * character not taken; at most cap - 1 characters); each change one
 * UI_MEV_MENU_SEARCH (state: the tiles shown, -1 cleared), the field's
 * focus one UI_MEV_MENU_FIELD; Enter on nothing selected chooses the first
 * match; Esc clears the query first, then closes; the panel opens with
 * the query cleared; Tab: the field, the grid's first tile, All apps,
 * Power... and round (Shift+Tab back), the field skipped while search is
 * off, the grid while nothing matches; in the field only Down moves (to
 * the first tile shown), Up from the first row goes back to it; a press
 * on the field focuses it; nothing typed into a tile's menu, the desktop
 * menu or a closed panel. */
static void test_r4_3_search(void)
{
    static char q[8];
    setup();
    ui_menus_set_search(&mn, q, sizeof(q));
    CHECK(!ui_menus_type(&mn, 'c'));                /* the panel closed */
    click(20, 748);
    CHECK(mn.menu.query == q && q[0] == '\0' && !mn.menu.field);
    clear();
    CHECK(ui_menus_type(&mn, 'c'));
    /* CHANGED-CHECK (1.6a R4-3, the owner's rule "typing wins"): was sel == -1;
     * now the first match, Console, selected as by the keyboard */
    CHECK(mn.menu.field && strcmp(q, "c") == 0 && mn.menu.sel == 1 && mn.menu.ring);
    CHECK_EQ(mevents(UI_MEV_MENU_FIELD), 1);
    CHECK(mevents(UI_MEV_MENU_SEARCH) == 1 && last_state(UI_MEV_MENU_SEARCH) == 1);     /* Console */
    CHECK(ui_menus_type(&mn, 'o') && strcmp(q, "co") == 0 && mevents(UI_MEV_MENU_FIELD) == 1);
    clear();
    CHECK(ui_menus_type(&mn, 'x') && last_state(UI_MEV_MENU_SEARCH) == 0);
    CHECK(ui_menus_type(&mn, '\b') && strcmp(q, "co") == 0 && last_state(UI_MEV_MENU_SEARCH) == 1);
    CHECK(!ui_menus_type(&mn, '\n') && !ui_menus_type(&mn, 0x7f) && strcmp(q, "co") == 0);
    clear();
    for (int i = 0; i < 10; i++) {
        ui_menus_type(&mn, 'n');
        clear();
    }
    CHECK_EQ(strlen(q), 7);                         /* cap - 1 */
    for (int i = 0; i < 5; i++) {
        ui_menus_type(&mn, '\b');
        clear();
    }
    CHECK(strcmp(q, "co") == 0);
    clear();
    CHECK_EQ(key(UI_MKEY_ENTER), UI_MENUS_TAKEN);   /* nothing selected: the first match */
    CHECK(!mn.menu_open && console.open && wm.focus == &console);
    CHECK_EQ(ui_menus_take_done(&mn), UI_MENU_CONSOLE);
    clear();
    /* Opened again: the query cleared; Esc clears, then closes. */
    click(20, 748);
    CHECK(q[0] == '\0' && !mn.menu.field && !ui_menu_panel_searching(&mn.menu));
    ui_menus_type(&mn, 'A');
    CHECK(last_state(UI_MEV_MENU_SEARCH) == 1 && mn.menu.match == 0x4);     /* About, any case */
    clear();
    CHECK_EQ(key(UI_MKEY_ESC), UI_MENUS_TAKEN);
    CHECK(mn.menu_open && q[0] == '\0' && last_state(UI_MEV_MENU_SEARCH) == -1);
    CHECK_EQ(mevents(UI_MEV_MENU_CLOSE), 0);
    CHECK_EQ(key(UI_MKEY_ESC), UI_MENUS_TAKEN);
    CHECK(!mn.menu_open);
    CHECK_EQ(last_why(UI_MEV_MENU_CLOSE), UI_WHY_ESC);
    clear();
    /* Tab's order (by the Super key: Files selected, the ring). */
    key(UI_MKEY_WINDOWS);
    CHECK(mn.menu.sel == 0 && mn.menu.ring);
    key(UI_MKEY_TAB);
    /* 1.6a S4c-2 (CHANGED here and below): All apps 4 -> 5, Power... 3 -> 4. */
    CHECK(mn.menu.sel == 5 && mn.menu.ring && !mn.menu.field);      /* All apps */
    clear();
    key(UI_MKEY_TAB);
    CHECK_EQ(mn.menu.sel, 4);                                       /* Power... */
    key(UI_MKEY_TAB);
    CHECK(mn.menu.field && mn.menu.sel == -1);                      /* the field */
    clear();
    key(UI_MKEY_TAB);
    CHECK(mn.menu.sel == 0 && !mn.menu.field);                      /* the grid's first tile */
    key(UI_MKEY_TAB_BACK);
    CHECK(mn.menu.field);
    clear();
    key(UI_MKEY_TAB_BACK);
    CHECK(mn.menu.sel == 4 && !mn.menu.field);
    /* The arrows: in the field only Down moves; Up from the first row: the field. */
    key(UI_MKEY_TAB);
    CHECK(mn.menu.field);
    clear();
    key(UI_MKEY_LEFT);
    key(UI_MKEY_RIGHT);
    key(UI_MKEY_UP);
    CHECK(mn.menu.field && mn.menu.sel == -1);
    CHECK_EQ(mn.n_ev, 0);                           /* nothing happened */
    key(UI_MKEY_DOWN);
    CHECK(mn.menu.sel == 0 && !mn.menu.field && mn.menu.ring);
    clear();
    key(UI_MKEY_RIGHT);
    key(UI_MKEY_UP);
    CHECK(mn.menu.field && mn.menu.sel == -1);
    clear();
    /* Nothing matches: Tab skips the grid; Down goes to Power... */
    ui_menus_type(&mn, 'z');
    CHECK(last_state(UI_MEV_MENU_SEARCH) == 0);
    clear();
    key(UI_MKEY_TAB);
    CHECK_EQ(mn.menu.sel, 5);
    key(UI_MKEY_TAB_BACK);
    clear();
    key(UI_MKEY_DOWN);
    CHECK_EQ(mn.menu.sel, 4);
    key(UI_MKEY_ENTER);                             /* Power... chosen: the dialog */
    CHECK(!mn.menu_open && mn.dlg_open);
    CHECK(!ui_menus_type(&mn, 'a'));                /* the dialog open */
    key(UI_MKEY_ESC);
    clear();
    /* A press on the field focuses it; pins never match. */
    mn.panel_tiles = panel_count;
    panel_n = 10;
    click(20, 748);
    CHECK(!mn.menu.field);
    click(400, 90);
    CHECK(mn.menu_open && mn.menu.field && mevents(UI_MEV_MENU_FIELD) == 1);
    click(300, 600);                                /* the grid's empty space: the field let go */
    CHECK(mn.menu_open && !mn.menu.field);
    ui_menus_type(&mn, 'f');
    CHECK(mn.menu.match == 0x1 && ui_menu_panel_shown(&mn.menu) == 1);
    ui_menus_type(&mn, '\b');
    right(700, 200);                                /* tile 5's menu: nothing typed into it */
    CHECK(mn.menu.kind == UI_MENU_M_PIN && !ui_menus_type(&mn, 'a'));
    key(UI_MKEY_ESC);
    key(UI_MKEY_ESC);
    CHECK(!mn.menu_open);
    mn.panel_tiles = 0;
    clear();
    /* The desktop menu: nothing typed. */
    right(900, 700);
    CHECK(mn.menu_open && mn.menu.kind == UI_MENU_DESKTOP && !ui_menus_type(&mn, 'a'));
    key(UI_MKEY_ESC);
    clear();
    /* Search off (no memory): no field, nothing typed, Tab skips it. */
    ui_menus_set_search(&mn, 0, 0);
    key(UI_MKEY_WINDOWS);
    CHECK(!mn.menu.query && ui_rect_empty(ui_menu_panel_field(&mn.menu)));
    CHECK(!ui_menus_type(&mn, 'c'));
    key(UI_MKEY_TAB);
    key(UI_MKEY_TAB);
    key(UI_MKEY_TAB);
    CHECK(mn.menu.sel == 0 && !mn.menu.field);      /* All apps, Power..., the grid */
    key(UI_MKEY_UP);
    CHECK_EQ(mn.menu.sel, 4);                       /* Up from the first row: Power..., as before */
    click(400, 90);
    CHECK(mn.menu_open && !mn.menu.field);
    key(UI_MKEY_ESC);
    clear();
    ui_menus_set_search(&mn, q, 1);                 /* a buffer with no room: search off */
    CHECK(!mn.query);
}

static void test_windows_key_routing(void)
{
    setup();
    ui_wm_open(&wm, &console);
    CHECK_EQ(key(UI_MKEY_OTHER), UI_MENUS_TO_WM);   /* to the window manager: the console */
    CHECK_EQ(key(UI_MKEY_WINDOWS), UI_MENUS_TAKEN); /* never passed on, with a window focused */
    CHECK(mn.menu_open && wm.focus == &console);
    CHECK_EQ(key(UI_MKEY_OTHER), UI_MENUS_TAKEN);
    key(UI_MKEY_RIGHT);                             /* 1.5 stage 15e (CHANGED): About is the third tile */
    key(UI_MKEY_RIGHT);
    CHECK_EQ(key(UI_MKEY_ENTER), UI_MENUS_TAKEN);   /* About chosen */
    CHECK(about.open && wm.focus == &about);
    clear();
    key(UI_MKEY_WINDOWS);
    CHECK(mn.menu_open);
    key(UI_MKEY_WINDOWS);
    CHECK(!mn.menu_open);
    CHECK_EQ(last_why(UI_MEV_MENU_CLOSE), UI_WHY_WINDOWS);
    clear();
    key(UI_MKEY_WINDOWS);
    key(UI_MKEY_RIGHT);                             /* 1.5 stage 15e (CHANGED): Console, the second tile */
    CHECK_EQ(key(UI_MKEY_ENTER), UI_MENUS_TAKEN);
    CHECK(wm.focus == &console);
    CHECK_EQ(ui_menus_take_done(&mn), UI_MENU_CONSOLE);
    CHECK_EQ(key(UI_MKEY_ESC), UI_MENUS_TO_WM);     /* no menu: Esc goes on */
    clear();
    /* The Super key replaces the desktop menu with the M menu. */
    right(100, 100);
    CHECK(mn.menu_open && mn.menu.kind == UI_MENU_DESKTOP);
    clear();
    key(UI_MKEY_WINDOWS);
    CHECK(mn.menu_open && mn.menu.kind == UI_MENU_M && mn.menu.sel == 0);
    CHECK_EQ(mevents(UI_MEV_MENU_CLOSE), 1);
    CHECK_EQ(mevents(UI_MEV_MENU_OPEN), 1);
    /* With the dialog open the Super key does nothing. */
    key(UI_MKEY_UP);
    key(UI_MKEY_ENTER);
    CHECK(mn.dlg_open);
    clear();
    CHECK_EQ(key(UI_MKEY_WINDOWS), UI_MENUS_TAKEN);
    CHECK(mn.dlg_open && !mn.menu_open && mn.n_ev == 0);
    CHECK_EQ(key(UI_MKEY_OTHER), UI_MENUS_TAKEN);
    CHECK_EQ(key(UI_MKEY_UP), UI_MENUS_TAKEN);
    clear();
}

static void test_dialog_keys(void)
{
    setup();
    key(UI_MKEY_WINDOWS);
    key(UI_MKEY_UP);
    key(UI_MKEY_ENTER);
    CHECK(mn.dlg_open && mn.dlg.focus == UI_DLG_CANCEL);
    clear();
    key(UI_MKEY_TAB);
    CHECK(mn.dlg.focus == UI_DLG_RESTART && mn.dlg.ring);
    CHECK_EQ(mevents(UI_MEV_DLG_FOCUS), 1);
    key(UI_MKEY_TAB);
    CHECK_EQ(mn.dlg.focus, UI_DLG_SHUTDOWN);
    key(UI_MKEY_TAB);
    CHECK_EQ(mn.dlg.focus, UI_DLG_CANCEL);
    CHECK_EQ(mevents(UI_MEV_DLG_FOCUS), 3);
    key(UI_MKEY_ENTER);                             /* Enter on Cancel */
    CHECK(!mn.dlg_open && !mn.restart && !mn.shutdown);
    CHECK_EQ(last_why(UI_MEV_DLG_CLOSE), UI_WHY_CANCEL);
    clear();
    key(UI_MKEY_WINDOWS);
    key(UI_MKEY_UP);
    key(UI_MKEY_ENTER);
    key(UI_MKEY_ESC);
    CHECK(!mn.dlg_open && !mn.restart);
    CHECK_EQ(last_why(UI_MEV_DLG_CLOSE), UI_WHY_ESC);
    key(UI_MKEY_WINDOWS);
    key(UI_MKEY_UP);
    key(UI_MKEY_ENTER);
    key(UI_MKEY_TAB);
    clear();
    key(UI_MKEY_ENTER);                             /* Enter on Restart */
    CHECK(mn.restart && mn.dlg_open && !mn.shutdown);
    CHECK_EQ(mevents(UI_MEV_RESTART), 1);
    clear();
    /* 1.5 stage 6: Enter on Shut down (Tab twice from Cancel). */
    setup();
    key(UI_MKEY_WINDOWS);
    key(UI_MKEY_UP);
    key(UI_MKEY_ENTER);
    key(UI_MKEY_TAB);
    key(UI_MKEY_TAB);
    clear();
    key(UI_MKEY_ENTER);
    CHECK(mn.shutdown && !mn.restart && mn.dlg_open);
    CHECK_EQ(mevents(UI_MEV_SHUTDOWN), 1);
    CHECK_EQ(mevents(UI_MEV_RESTART), 0);
    clear();
}

static void test_dialog_pointer(void)
{
    setup();
    click(20, 748);
    click(700, 688);                                /* 1.5 stage 15e (CHANGED): the M panel's Power...; 1.6a R4-3 */
    CHECK(mn.dlg_open && !mn.dlg.ring && mn.dlg.focus == UI_DLG_CANCEL);
    CHECK_EQ(mn.m_state, UI_M_NORMAL);
    move(20, 748);
    CHECK_EQ(mn.m_state, UI_M_NORMAL);              /* no hover while the dialog is open */
    move(412, 410);
    CHECK_EQ(mn.dlg.btn[UI_DLG_CANCEL], UI_BUTTON_HOVER);
    tpress(412, 410);
    CHECK_EQ(mn.dlg.btn[UI_DLG_CANCEL], UI_BUTTON_PRESSED);
    move(400, 300);
    CHECK_EQ(mn.dlg.btn[UI_DLG_CANCEL], UI_BUTTON_NORMAL);
    clear();
    trelease(400, 300);
    CHECK(mn.dlg_open && !mn.restart);
    move(516, 410);
    CHECK(mn.dlg.btn[UI_DLG_RESTART] == UI_BUTTON_HOVER && mn.dlg.btn[UI_DLG_CANCEL] == UI_BUTTON_NORMAL);
    tpress(516, 410);
    CHECK_EQ(mn.dlg.btn[UI_DLG_RESTART], UI_BUTTON_PRESSED);
    trelease(516, 410);
    CHECK(mn.restart && mn.dlg_open && !mn.shutdown);
    mn.restart = false;
    clear();
    /* 1.5 stage 6: Shut down's states and click; a press on it released on
     * Restart chooses neither. */
    move(620, 410);
    CHECK(mn.dlg.btn[UI_DLG_SHUTDOWN] == UI_BUTTON_HOVER && mn.dlg.btn[UI_DLG_RESTART] == UI_BUTTON_NORMAL);
    tpress(620, 410);
    CHECK_EQ(mn.dlg.btn[UI_DLG_SHUTDOWN], UI_BUTTON_PRESSED);
    trelease(516, 410);
    CHECK(!mn.shutdown && !mn.restart && mn.dlg_open);
    click(620, 410);
    CHECK(mn.shutdown && !mn.restart && mn.dlg_open);
    CHECK_EQ(mevents(UI_MEV_SHUTDOWN), 1);
    mn.shutdown = false;
    clear();
    move(676, 294);
    CHECK_EQ(mn.dlg.w.close, UI_BUTTON_HOVER);
    tpress(100, 100);                                /* outside: kept, nothing happens */
    trelease(100, 100);
    CHECK(mn.dlg_open && !wm.left && wm.n_ev == 0);
    CHECK_EQ(mn.dlg.w.close, UI_BUTTON_NORMAL);
    clear();
    click(676, 294);
    CHECK(!mn.dlg_open);
    CHECK_EQ(last_why(UI_MEV_DLG_CLOSE), UI_WHY_CLOSE_BUTTON);
    clear();
    /* Cancel by a click. */
    click(20, 748);
    click(700, 688);                                /* 1.6a R4-3 (CHANGED): Power...'s new place */
    clear();
    click(412, 410);
    CHECK(!mn.dlg_open && !mn.restart);
    CHECK_EQ(last_why(UI_MEV_DLG_CLOSE), UI_WHY_CANCEL);
    clear();
}

static void test_windows_key_ends_drag(void)
{
    setup();
    ui_wm_open(&wm, &about);
    tpress(436, 191);                                /* the About window's title bar */
    CHECK(wm.drag == &about && wm.left);
    move(456, 201);
    CHECK_EQ(about.r.x, 356);
    clear();
    key(UI_MKEY_WINDOWS);
    CHECK(!wm.left && wm.drag == 0 && mn.menu_open);
    CHECK_EQ(wevents(UI_EV_DRAG), 1);
    trelease(456, 201);                              /* the release that follows does nothing */
    CHECK(mn.menu_open && about.r.x == 356 && about.open);
    clear();
    /* The close button pressed, then the Super key: nothing closes. */
    setup();
    ui_wm_open(&wm, &about);
    tpress(672, 191);
    CHECK(wm.pressed == &about);
    key(UI_MKEY_WINDOWS);
    CHECK(wm.pressed == 0 && about.open);
    key(UI_MKEY_ESC);
    trelease(672, 191);
    CHECK(about.open);
    clear();
}

/* A line typed into the console: each byte pressed (lineedit_key). */
static void type_line(struct lineedit *le, const char *text)
{
    lineedit_reset(le);
    for (const char *p = text; *p; p++) {
        struct key_event e = { KEY_CHAR, *p, KEY_PRESSED, 0 };
        lineedit_key(le, &e);
    }
}

/* The release of an Esc or Enter whose press closed a menu goes on to the
 * window manager (UI_MENUS_TO_WM) and does nothing there: with the Console
 * window focused it reaches the console as a release, which leaves the
 * console's line as it was (lineedit_key, as console_handle_key hands it
 * on); with another window focused, or none, it is taken; no window opens
 * or closes. */
static void test_release_after_closing_key(void)
{
    struct lineedit le;
    setup();
    ui_wm_open(&wm, &console);
    type_line(&le, "ech");
    for (int k = 0; k < 2; k++) {
        enum ui_menus_key which = k ? UI_MKEY_ENTER : UI_MKEY_ESC;
        CHECK_EQ(ui_menus_key(&mn, UI_MKEY_WINDOWS, true), UI_MENUS_TAKEN);
        CHECK_EQ(ui_menus_key(&mn, UI_MKEY_WINDOWS, false), UI_MENUS_TAKEN);
        if (k)
            key(UI_MKEY_RIGHT);                     /* Enter on Console: the focused window again (15e: tile 1) */
        clear();
        CHECK_EQ(ui_menus_key(&mn, which, true), UI_MENUS_TAKEN);
        CHECK(!mn.menu_open && wm.focus == &console);
        clear();
        CHECK_EQ(ui_menus_key(&mn, which, false), UI_MENUS_TO_WM);
        CHECK_EQ(ui_wm_key(&wm, &console, false, which == UI_MKEY_ESC), UI_KEY_TO_CONSOLE);
        struct key_event rel = { k ? KEY_ENTER : KEY_ESC, k ? '\n' : 0, 0, 0 };    /* KEY_PRESSED clear */
        CHECK_EQ(lineedit_key(&le, &rel), LE_NONE);
        CHECK(le.len == 3 && strcmp(le.buf, "ech") == 0);
        CHECK(wm.n == 1 && console.open && !about.open && wm.focus == &console);
        CHECK(wm.n_ev == 0 && mn.n_ev == 0);
        clear();
    }
    /* Enter on About: the release goes on to the About window, which takes it. */
    key(UI_MKEY_WINDOWS);
    key(UI_MKEY_RIGHT);                             /* 1.5 stage 15e (CHANGED): About, the third tile */
    key(UI_MKEY_RIGHT);
    clear();
    CHECK_EQ(ui_menus_key(&mn, UI_MKEY_ENTER, true), UI_MENUS_TAKEN);
    CHECK(about.open && wm.focus == &about && wm.n == 2);
    clear();
    CHECK_EQ(ui_menus_key(&mn, UI_MKEY_ENTER, false), UI_MENUS_TO_WM);
    CHECK_EQ(ui_wm_key(&wm, &console, false, false), UI_KEY_TAKEN);
    CHECK(wm.n == 2 && about.open && console.open && wm.focus == &about && wm.n_ev == 0);
    clear();
    /* No window focused: the release of Esc opens nothing. */
    setup();
    key(UI_MKEY_WINDOWS);
    CHECK_EQ(ui_menus_key(&mn, UI_MKEY_ESC, true), UI_MENUS_TAKEN);
    clear();
    CHECK_EQ(ui_menus_key(&mn, UI_MKEY_ESC, false), UI_MENUS_TO_WM);
    CHECK_EQ(ui_wm_key(&wm, &console, false, true), UI_KEY_TAKEN);
    CHECK(wm.n == 0 && !console.open && wm.n_ev == 0);
    clear();
}

/* 1.6a R4-3: the App grid through the router (ui_menus.h's rules), on this
 * suite's 1024 x 768 screen (the work area to 728): 6 x 4 cells of
 * 128 x 124 from (128, 120), Files (128, 120), Console (256, 120), About
 * (384, 120), their centres (192, 182), (320, 182), (448, 182); the field
 * (332, 48) 360 x 40; the App grid button's cell put at (60, 728) 40 x 40.
 * The button: hover, pressed (the press kept from the window manager),
 * open; released on it the grid opens by the mouse (nothing selected, its
 * query empty), again closes it (UI_WHY_APPS_BUTTON). Open: the pointer
 * selects an item (off every item the pointer's selection is dropped); a
 * click on an item chooses it (the grid closes, its app opens); a press on
 * an item released off it chooses nothing; an empty click closes the grid
 * and does nothing else (over a window: no focus, no raise, no press in
 * the window manager); a right press off every item closes it; the M
 * button's click closes the grid and opens the M panel; the packets never
 * reach the window manager while it is open; the M panel's All apps opens
 * it (by the mouse in test_mouse; by the keyboard here: its first item
 * selected); from the open M panel a press on the button closes the panel
 * and its release opens the grid. */
static void test_r4_3_grid(void)
{
    static char q[16], gq[16];
    setup();
    mn.apps_cell = (struct rect){ 60, 728, 40, 40 };
    ui_menus_set_search(&mn, q, sizeof(q));
    ui_menus_set_grid_search(&mn, gq, sizeof(gq));
    move(80, 748);
    CHECK_EQ(mn.apps_state, UI_M_HOVER);
    CHECK_EQ(mevents(UI_MEV_APPS_STATE), 1);
    tpress(80, 748);
    CHECK(mn.apps_state == UI_M_PRESSED && !wm.left);
    move(200, 748);
    CHECK_EQ(mn.apps_state, UI_M_NORMAL);           /* off the button while held */
    move(80, 748);
    clear();
    trelease(80, 748);
    CHECK(mn.grid_open && !mn.menu_open && mn.apps_state == UI_M_OPEN);
    CHECK_EQ(last_why(UI_MEV_GRID_OPEN), UI_WHY_MOUSE);
    CHECK(mn.grid.sel == -1 && !mn.grid.field && mn.grid.query == gq && gq[0] == '\0');
    CHECK(same_rect(ui_appgrid_field(&mn.grid), 332, 48, 360, 40));
    CHECK(same_rect(ui_appgrid_cell(&mn.grid, 1), 256, 120, 128, 124));
    CHECK(dmg.n > 0);
    clear();
    click(80, 748);                                 /* the button toggles it */
    CHECK(!mn.grid_open && mn.apps_state == UI_M_HOVER);
    CHECK_EQ(last_why(UI_MEV_GRID_CLOSE), UI_WHY_APPS_BUTTON);
    /* the pointer's selection; a click on an item chooses it */
    click(80, 748);
    clear();
    move(192, 182);
    CHECK(mn.grid.sel == 0 && !mn.grid.by_key && mevents(UI_MEV_GRID_SELECT) == 1);
    move(900, 400);
    CHECK_EQ(mn.grid.sel, -1);
    tpress(320, 182);
    trelease(320, 300);                             /* released off it: nothing */
    CHECK(mn.grid_open && !console.open);
    clear();
    click(320, 182);
    CHECK(!mn.grid_open && console.open && wm.focus == &console);
    CHECK_EQ(mevents(UI_MEV_GRID_CHOSEN), 1);
    CHECK_EQ(last_why(UI_MEV_GRID_CLOSE), UI_WHY_CHOSEN);
    CHECK_EQ(ui_menus_take_done(&mn), UI_MENU_CONSOLE);
    /* the empty click over a window: the grid closes, nothing else */
    ui_wm_open(&wm, &about);
    click(80, 748);
    clear();
    tpress(600, 400);                               /* inside About's window, on no item */
    CHECK(!mn.grid_open && !wm.left);
    CHECK_EQ(last_why(UI_MEV_GRID_CLOSE), UI_WHY_OUTSIDE);
    trelease(600, 400);
    CHECK(wm.focus == &about && wevents(UI_EV_RAISE) == 0 && wevents(UI_EV_FOCUS) == 0 && !wm.left);
    /* a right press off every item; on an item nothing */
    click(80, 748);
    clear();
    right(448, 182);
    CHECK(mn.grid_open);
    right(900, 650);
    CHECK(!mn.grid_open && last_why(UI_MEV_GRID_CLOSE) == UI_WHY_OUTSIDE);
    CHECK(!mn.menu_open);                           /* no desktop menu from that press */
    /* the M button: the grid closes, the M panel opens */
    click(80, 748);
    clear();
    click(20, 748);
    CHECK(!mn.grid_open && mn.menu_open && mn.menu.kind == UI_MENU_M);
    CHECK_EQ(last_why(UI_MEV_GRID_CLOSE), UI_WHY_M_BUTTON);
    /* from the open M panel: the button's press closes it, its release opens the grid */
    clear();
    tpress(80, 748);
    CHECK(!mn.menu_open && !mn.grid_open && mn.apps_state == UI_M_PRESSED);
    trelease(80, 748);
    CHECK(mn.grid_open);
    /* while open the window manager sees no packet (About's title bar, on
     * no item: the empty click closes the grid; no drag starts). 1.6a
     * S4c-2 (CHANGED): at x 644 (was 600): Settings' cell is 512..639 now */
    clear();
    tpress(644, 190);
    CHECK(!mn.grid_open && !wm.left && !wm.drag);
    trelease(644, 190);
    CHECK(!about.minimised && wevents(UI_EV_DRAG) == 0);
    /* All apps by the keyboard: the grid with its first item selected */
    click(80, 748);
    clear();
    key(UI_MKEY_WINDOWS);
    CHECK(!mn.grid_open && !mn.menu_open);          /* Super closes the grid, nothing more */
    CHECK_EQ(last_why(UI_MEV_GRID_CLOSE), UI_WHY_WINDOWS);
    clear();
    key(UI_MKEY_WINDOWS);                           /* the M panel, Files selected */
    key(UI_MKEY_TAB);                               /* All apps */
    CHECK_EQ(mn.menu.sel, (int)mn.menu.tiles + 1);
    clear();
    key(UI_MKEY_ENTER);
    CHECK(mn.grid_open && !mn.menu_open && mn.grid.sel == 0 && mn.grid.by_key);
    CHECK_EQ(last_why(UI_MEV_GRID_OPEN), UI_WHY_KEY);
    CHECK_EQ(ui_menus_take_done(&mn), UI_MENU_NONE);
    clear();
    ui_menus_close(&mn);                            /* a Super shortcut closes the grid too */
    CHECK(!mn.grid_open);
    clear();
}

/* 1.6a R4-3: the App grid's keys and search through the router: arrows
 * (Right and Left wrapping, Down on the last row stays, Up from the first
 * row to the field, in the field only Down), Tab between the field and the
 * grid, Enter on the selection or the first match, type-to-search from
 * anywhere (the first match selected after, since the owner's rule on
 * R4-3's review), Backspace, Esc clearing the query
 * first and then closing (m47), every key kept (UI_MENUS_TAKEN); search
 * off: no field, typing not taken, Up stays on the first row (m45); the
 * wheel taken while it is open. */
static void test_r4_3_grid_keys(void)
{
    static char gq[16];
    setup();
    ui_menus_set_grid_search(&mn, gq, sizeof(gq));
    ui_menus_open_grid(&mn, true);
    CHECK(mn.grid_open && mn.grid.sel == 0);
    clear();
    CHECK_EQ(key(UI_MKEY_RIGHT), UI_MENUS_TAKEN);
    CHECK_EQ(mn.grid.sel, 1);
    key(UI_MKEY_RIGHT);
    key(UI_MKEY_RIGHT);
    key(UI_MKEY_RIGHT);                             /* 1.6a S4c-2 (CHANGED): four apps, the last is 3 (was 2) */
    CHECK_EQ(mn.grid.sel, 0);                       /* wrapped round */
    key(UI_MKEY_LEFT);
    CHECK_EQ(mn.grid.sel, 3);
    key(UI_MKEY_DOWN);
    CHECK_EQ(mn.grid.sel, 3);                       /* the last row: stays */
    clear();
    key(UI_MKEY_UP);
    CHECK(mn.grid.field && mn.grid.sel == -1 && mevents(UI_MEV_GRID_FIELD) == 1);
    key(UI_MKEY_LEFT);
    CHECK(mn.grid.field && mn.grid.sel == -1);      /* in the field only Down moves */
    key(UI_MKEY_DOWN);
    CHECK(!mn.grid.field && mn.grid.sel == 0 && mn.grid.by_key);
    key(UI_MKEY_TAB);
    CHECK(mn.grid.field);
    key(UI_MKEY_TAB_BACK);
    CHECK(!mn.grid.field && mn.grid.sel == 0);
    CHECK_EQ(key(UI_MKEY_OTHER), UI_MENUS_TAKEN);
    clear();
    /* type-to-search from the grid: the field takes the focus */
    CHECK(ui_menus_type(&mn, 'c'));
    /* CHANGED-CHECK (1.6a R4-3, the owner's rule "typing wins"): was sel == -1;
     * now the first match, Console, selected as by the keyboard */
    CHECK(mn.grid.field && strcmp(gq, "c") == 0 && mn.grid.sel == 1 && mn.grid.by_key);
    /* CHANGED-CHECK (1.6a R4-3, typing wins): was mn.ev[mn.n_ev - 1].state == 1;
     * the last event is now the first match's selection, so the search event's state is read */
    CHECK(mevents(UI_MEV_GRID_SEARCH) == 1 && last_state(UI_MEV_GRID_SEARCH) == 1);     /* Console */
    CHECK(ui_menus_type(&mn, 'x') && ui_appgrid_shown(&mn.grid) == 0);
    CHECK(ui_menus_type(&mn, '\b') && strcmp(gq, "c") == 0);
    clear();
    key(UI_MKEY_ENTER);                             /* the first match */
    CHECK(!mn.grid_open && console.open);
    CHECK_EQ(ui_menus_take_done(&mn), UI_MENU_CONSOLE);
    /* Esc: the query cleared first, then the grid closed */
    ui_menus_open_grid(&mn, false);
    CHECK(gq[0] == '\0' && mn.grid.sel == -1);      /* empty at each opening */
    ui_menus_type(&mn, 'z');
    clear();
    key(UI_MKEY_ESC);
    CHECK(mn.grid_open && gq[0] == '\0' && mn.ev[mn.n_ev - 1].state == -1);
    key(UI_MKEY_ESC);
    CHECK(!mn.grid_open && last_why(UI_MEV_GRID_CLOSE) == UI_WHY_ESC);
    /* Enter with nothing selected and no query: nothing */
    ui_menus_open_grid(&mn, false);
    clear();
    key(UI_MKEY_ENTER);
    CHECK(mn.grid_open && mevents(UI_MEV_GRID_CHOSEN) == 0);
    CHECK(ui_menus_wheel(&mn, 10, 10, 1));          /* taken (a single page: no page event) */
    CHECK_EQ(mevents(UI_MEV_GRID_PAGE), 0);
    ui_menus_close(&mn);
    /* search off: no field, typing not taken, Up stays */
    ui_menus_set_grid_search(&mn, 0, 0);
    ui_menus_open_grid(&mn, true);
    CHECK(ui_rect_empty(ui_appgrid_field(&mn.grid)));
    CHECK(!ui_menus_type(&mn, 'c'));
    key(UI_MKEY_UP);
    CHECK(!mn.grid.field && mn.grid.sel == 0);
    key(UI_MKEY_TAB);
    CHECK(!mn.grid.field && mn.grid.sel == 0);
    ui_menus_close(&mn);
    clear();
}

/* The centre of rectangle r. */
static void centre(struct rect r, int32_t *x, int32_t *y)
{
    *x = r.x + r.w / 2;
    *y = r.y + r.h / 2;
}

/* 1.6a R4-3: the owner's rule on R4-3's review, "what is highlighted is
 * what Enter opens; typing wins". Typing selects the first match as by
 * the keyboard, after a hover too, as the last line after the search
 * line (m51 the panel, m52 the grid); a pointer move onto an item after typing
 * selects it and Enter opens it; a resting packet (the pointer where it
 * was) changes no selection, so Enter opens the keyboard's (m53 the panel,
 * m54 the grid, m55 every packet a move); no match: nothing selected. */
static void test_r4_3_typing_wins(void)
{
    static char q[8], gq[8];
    int32_t x0, y0, x2, y2, px, py;
    setup();
    ui_menus_set_search(&mn, q, sizeof(q));
    ui_menus_set_grid_search(&mn, gq, sizeof(gq));
    /* The M panel: type after a hover. */
    click(20, 748);
    centre(ui_menu_row_rect(&mn.menu, 0), &x0, &y0);
    centre(ui_menu_row_rect(&mn.menu, 2), &x2, &y2);
    centre(ui_menu_row_rect(&mn.menu, 4), &px, &py);    /* 1.6a S4c-2 (CHANGED here and below): Power... 3 -> 4 */
    move(x2, y2);
    CHECK(mn.menu.sel == 2 && !mn.menu.ring);       /* About, by the pointer */
    clear();
    CHECK(ui_menus_type(&mn, 'c'));
    CHECK(mn.menu.sel == 1 && mn.menu.ring && mn.menu.field);  /* Console, the first match */
    CHECK_EQ(mevents(UI_MEV_MENU_SELECT), 2);       /* the field's focus (none), then the first match */
    CHECK(mn.n_ev > 0 && mn.ev[mn.n_ev - 1].kind == UI_MEV_MENU_SELECT);  /* after the search line */
    clear();
    move(x0, y0);                                   /* a move: Console's tile, now first */
    CHECK(mn.menu.sel == 1 && !mn.menu.ring);
    move(x0, y0);                                   /* resting: nothing */
    CHECK_EQ(mevents(UI_MEV_MENU_SELECT), 1);
    ui_menus_type(&mn, 'z');                        /* no match: nothing selected */
    CHECK_EQ(mn.menu.sel, -1);
    ui_menus_type(&mn, '\b');
    CHECK(mn.menu.sel == 1 && mn.menu.ring);
    clear();
    move(px, py);                                   /* hover-move after typing: Power... */
    CHECK(mn.menu.sel == 4 && !mn.menu.ring);
    key(UI_MKEY_ENTER);                             /* the highlighted, not the first match */
    CHECK(!mn.menu_open && mn.dlg_open && !console.open);
    key(UI_MKEY_ESC);
    clear();
    /* The M panel: a resting pointer after a key. */
    click(20, 748);
    move(x2, y2);
    CHECK(mn.menu.sel == 2 && !mn.menu.ring);       /* About, by the pointer */
    key(UI_MKEY_RIGHT);
    key(UI_MKEY_RIGHT);                             /* 1.6a S4c-2 (CHANGED): past Settings */
    CHECK(mn.menu.sel == 4 && mn.menu.ring);        /* Power..., by the keyboard */
    clear();
    move(x2, y2);                                   /* resting over About */
    CHECK(mn.menu.sel == 4 && mn.menu.ring && mevents(UI_MEV_MENU_SELECT) == 0);
    key(UI_MKEY_ENTER);
    CHECK(!mn.menu_open && mn.dlg_open && !about.open);
    key(UI_MKEY_ESC);
    clear();
    /* The App grid: type after a hover. */
    ui_menus_open_grid(&mn, false);
    centre(ui_appgrid_cell(&mn.grid, 0), &x0, &y0);
    centre(ui_appgrid_cell(&mn.grid, 2), &x2, &y2);
    move(x2, y2);
    CHECK(mn.grid.sel == 2 && !mn.grid.by_key);
    clear();
    CHECK(ui_menus_type(&mn, 'c'));
    CHECK(mn.grid.sel == 1 && mn.grid.by_key && mn.grid.field);
    CHECK_EQ(mevents(UI_MEV_GRID_SELECT), 2);       /* the field's focus (none), then the first match */
    CHECK(mn.n_ev > 0 && mn.ev[mn.n_ev - 1].kind == UI_MEV_GRID_SELECT);
    move(x2, y2);                                   /* resting where About was: nothing */
    CHECK(mn.grid.sel == 1 && mn.grid.by_key);
    ui_menus_type(&mn, 'z');
    CHECK_EQ(mn.grid.sel, -1);
    ui_menus_type(&mn, '\b');
    clear();
    move(x0, y0);                                   /* hover-move after typing: Console's cell */
    CHECK(mn.grid.sel == 1 && !mn.grid.by_key && mevents(UI_MEV_GRID_SELECT) == 1);
    key(UI_MKEY_ENTER);
    CHECK(!mn.grid_open && console.open);
    CHECK_EQ(ui_menus_take_done(&mn), UI_MENU_CONSOLE);
    clear();
    /* The App grid: a resting pointer after a key. */
    ui_menus_open_grid(&mn, true);
    move(x2, y2);
    CHECK(mn.grid.sel == 2 && !mn.grid.by_key);     /* About, by the pointer */
    key(UI_MKEY_LEFT);
    CHECK(mn.grid.sel == 1 && mn.grid.by_key);      /* Console, by the keyboard */
    clear();
    move(x2, y2);                                   /* resting over About */
    CHECK(mn.grid.sel == 1 && mevents(UI_MEV_GRID_SELECT) == 0);
    key(UI_MKEY_ENTER);
    CHECK(!mn.grid_open && !about.open);
    CHECK_EQ(ui_menus_take_done(&mn), UI_MENU_CONSOLE);
    clear();
}

int main(void)
{
    printf("test_ui_menus\n");
    RUN(test_m_button);
    RUN(test_rows_by_pointer);
    RUN(test_outside);
    RUN(test_desktop_menu);
    RUN(test_files_menus);          /* 1.5 stage 13 */
    RUN(test_s15c_window_menus);    /* 1.5 stage 15c */
    RUN(test_keyboard);
    RUN(test_s15e_panel);           /* 1.5 stage 15e */
    RUN(test_s15e_pages);
    RUN(test_s15f_task_menus);      /* 1.5 stage 15f */
    RUN(test_r4_fixed_menus);       /* 1.6a R4-2c */
    RUN(test_r4_3_search);          /* 1.6a R4-3 */
    RUN(test_r4_3_grid);
    RUN(test_r4_3_grid_keys);
    RUN(test_r4_3_typing_wins);     /* 1.6a R4-3: the owner's rule on R4-3's review */
    RUN(test_windows_key_routing);
    RUN(test_dialog_keys);
    RUN(test_dialog_pointer);
    RUN(test_windows_key_ends_drag);
    RUN(test_release_after_closing_key);
    return unit_report("test_ui_menus");
}
