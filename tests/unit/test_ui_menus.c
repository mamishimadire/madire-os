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
 * Windows 11's size): the M panel at (8, 8) 640 x 712, its tiles (under
 * the heading "Pinned") Files (32, 112), Console (128, 112), About (224,
 * 112), each 96 x 88, Power... (496, 676) 144 x 36: points in them Files
 * (50, 140), Console (150, 140), About (250, 140), Power... (550, 694);
 * the desktop menu 264 x 242 (1.5 stage 15b: CHANGED from 224 x 80); the About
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
    CHECK(same_rect(mn.menu.r, 8, 8, 640, 712));    /* 1.5 stage 15e (CHANGED): the M panel */
    CHECK_EQ(mn.menu.tiles, 3);                     /* no panel_tiles: the apps alone */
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
    /* 1.5 stage 15e (CHANGED): the M panel's tiles (About is tile 2). */
    move(250, 140);
    CHECK(mn.menu.sel == 2 && !mn.menu.ring);
    CHECK_EQ(mevents(UI_MEV_MENU_SELECT), 1);
    move(250, 40);                                  /* the header: the pointer's selection cleared */
    CHECK_EQ(mn.menu.sel, -1);
    move(250, 140);
    clear();
    click(250, 140);
    CHECK(!mn.menu_open && about.open && wm.focus == &about);
    CHECK_EQ(mevents(UI_MEV_MENU_CHOSEN), 1);
    CHECK_EQ(last_why(UI_MEV_MENU_CLOSE), UI_WHY_CHOSEN);
    CHECK_EQ(wevents(UI_EV_OPEN), 1);
    CHECK_EQ(ui_menus_take_done(&mn), UI_MENU_ABOUT);
    CHECK_EQ(ui_menus_take_done(&mn), UI_MENU_NONE);
    clear();
    click(20, 748);
    click(150, 140);
    CHECK(console.open && wm.focus == &console && about.open);
    CHECK_EQ(ui_menus_take_done(&mn), UI_MENU_CONSOLE);
    /* About again: raised and focused, not opened twice. */
    click(20, 748);
    clear();
    click(250, 140);
    CHECK(wm.focus == &about && wm.z[wm.n - 1] == &about && wm.n == 2);
    CHECK_EQ(wevents(UI_EV_OPEN), 0);
    CHECK_EQ(wevents(UI_EV_RAISE), 1);
    clear();
    /* A press in the menu released off its rows chooses nothing. */
    click(20, 748);
    tpress(250, 140);
    trelease(250, 40);
    CHECK(mn.menu_open);
    clear();
    /* 1.5 stage 15b: the Files row leaves its action for the caller (1.5 stage 15e: the Files tile). */
    click(50, 140);
    CHECK(!mn.menu_open);
    CHECK_EQ(ui_menus_take_done(&mn), UI_MENU_FILES);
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
    CHECK(same_rect(mn.menu.r, 760, 486, 264, 242));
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
    CHECK(same_rect(mn.menu.r, 100, 100, 264, 242));
    CHECK_EQ(mn.menu.greyed, 0);
    move(150, 120);
    CHECK_EQ(mn.menu.sel, 0);
    /* 1.5 stage 15b (CHANGED): Open Console and About Madire OS are rows 4
     * and 5 (from 166 and 202 dp). */
    click(150, 284);
    CHECK(!mn.menu_open && console.open && wm.focus == &console);
    CHECK_EQ(ui_menus_take_done(&mn), UI_MENU_CONSOLE);
    clear();
    right(100, 100);
    click(150, 320);
    CHECK(wm.focus == &about);
    CHECK_EQ(ui_menus_take_done(&mn), UI_MENU_ABOUT);
    clear();
    /* 1.5 stage 15b: the caller's greyed rows (desk_greyed); a greyed row is never chosen. */
    mn.desk_greyed = 0x07;
    right(100, 100);
    CHECK(mn.menu_open && mn.menu.greyed == 0x07);
    click(150, 120);                                /* New Folder, greyed: nothing */
    CHECK(mn.menu_open);
    CHECK_EQ(ui_menus_take_done(&mn), UI_MENU_NONE);
    click(150, 139 + 100);                          /* Refresh, live */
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
    CHECK(same_rect(mn.menu.r, 8, 8, 640, 712));    /* 1.5 stage 15e (CHANGED): the M panel */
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
 * decision, 2026-12-07); tile k at (32 + 96 (k mod 6), 112 + 88 (k div 6)). */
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
    CHECK(same_rect(mn.menu.r, 8, 8, 640, 712));
    int opens = 0;
    for (uint32_t i = 0; i < mn.n_ev; i++)
        if (mn.ev[i].kind == UI_MEV_MENU_OPEN) {
            opens++;
            CHECK_EQ(mn.ev[i].tiles, 10);
        }
    CHECK_EQ(opens, 1);
    clear();
    click(250, 230);                                /* tile 8: (224, 200), the second row's third */
    CHECK(!mn.menu_open);
    CHECK_EQ(last_why(UI_MEV_MENU_CLOSE), UI_WHY_CHOSEN);
    CHECK_EQ(ui_menus_take_done(&mn), UI_MENU_M_TILE);
    CHECK_EQ(ui_menus_take_tile(&mn), 8);
    CHECK_EQ(ui_menus_take_tile(&mn), -1);
    clear();
    /* A pinned tile's menu at the press, over the panel: tile 5 at (512, 112). */
    click(20, 748);
    clear();
    right(530, 140);
    CHECK(mn.menu_open && mn.menu.kind == UI_MENU_M_PIN && mn.menu.sel == -1);
    CHECK(same_rect(mn.menu.r, 530, 140, 264, 161));     /* 1.5 stage 15f (CHANGED): 125 -> 161 */
    CHECK(mn.panel_under && mn.panel.kind == UI_MENU_M && mn.panel.sel == 5 && mn.panel.tiles == 10);
    CHECK_EQ(mevents(UI_MEV_MENU_CLOSE), 0);       /* the panel stays open under it */
    CHECK_EQ(last_why(UI_MEV_MENU_OPEN), UI_WHY_MOUSE);
    CHECK_EQ(mn.m_state, UI_M_OPEN);
    /* Esc closes the menu alone: the panel again, tile 5 still selected. */
    clear();
    CHECK_EQ(key(UI_MKEY_ESC), UI_MENUS_TAKEN);
    CHECK(mn.menu_open && mn.menu.kind == UI_MENU_M && !mn.panel_under && mn.menu.sel == 5);
    CHECK(same_rect(mn.menu.r, 8, 8, 640, 712));
    CHECK_EQ(mevents(UI_MEV_MENU_CLOSE), 1);
    CHECK_EQ(last_why(UI_MEV_MENU_CLOSE), UI_WHY_ESC);
    CHECK_EQ(last_why(UI_MEV_MENU_OPEN), UI_WHY_TILE_MENU);
    CHECK_EQ(mn.m_state, UI_M_OPEN);
    CHECK_EQ(ui_menus_take_done(&mn), UI_MENU_NONE);
    clear();
    /* A press on the panel outside the menu: the menu alone too. */
    right(530, 140);
    CHECK(mn.panel_under);
    clear();
    tpress(50, 140);                                /* on tile 0, outside the menu */
    CHECK(mn.menu_open && mn.menu.kind == UI_MENU_M && !mn.panel_under && mn.menu.sel == 5);
    trelease(50, 140);
    CHECK(mn.menu_open && mn.menu.kind == UI_MENU_M);
    CHECK_EQ(ui_menus_take_done(&mn), UI_MENU_NONE);
    CHECK_EQ(last_why(UI_MEV_MENU_CLOSE), UI_WHY_OUTSIDE);
    clear();
    /* A press outside both: both close. */
    right(530, 140);
    clear();
    tpress(900, 300);
    trelease(900, 300);
    CHECK(!mn.menu_open && !mn.panel_under);
    CHECK_EQ(mevents(UI_MEV_MENU_CLOSE), 2);
    CHECK_EQ(last_why(UI_MEV_MENU_CLOSE), UI_WHY_OUTSIDE);
    clear();
    /* Copy as path closes both (the menu's and the panel's "closed"). */
    click(20, 748);
    right(530, 140);
    clear();
    click(580, 140 + 40 + 18);
    CHECK(!mn.menu_open && !mn.panel_under);
    CHECK_EQ(mevents(UI_MEV_MENU_CLOSE), 2);
    CHECK_EQ(last_why(UI_MEV_MENU_CLOSE), UI_WHY_CHOSEN);
    CHECK_EQ(ui_menus_take_done(&mn), UI_MENU_F_COPY_PATH);
    CHECK_EQ(ui_menus_take_tile(&mn), 5);
    clear();
    /* Open closes both: the tile's choice. */
    click(20, 748);
    right(530, 140);
    click(580, 140 + 4 + 18);
    CHECK(!mn.menu_open && !mn.panel_under);
    CHECK_EQ(ui_menus_take_done(&mn), UI_MENU_M_TILE);
    CHECK_EQ(ui_menus_take_tile(&mn), 5);
    clear();
    /* Unpin from M panel: the menu closes, the panel stays; once the
     * caller removed the pin, the next tile (now at 5) is selected. */
    click(20, 748);
    right(530, 140);
    clear();
    click(580, 140 + 85 + 18);
    CHECK(mn.menu_open && mn.menu.kind == UI_MENU_M && !mn.panel_under && mn.menu.sel == 5);
    CHECK_EQ(mevents(UI_MEV_MENU_CLOSE), 1);
    CHECK_EQ(last_why(UI_MEV_MENU_OPEN), UI_WHY_TILE_MENU);
    CHECK_EQ(ui_menus_take_done(&mn), UI_MENU_UNPIN);
    CHECK_EQ(ui_menus_take_tile(&mn), 5);
    panel_n = 9;                                    /* the caller removed pin 5 */
    ui_menus_panel_refresh(&mn, 5);
    CHECK(mn.menu_open && mn.menu.tiles == 9 && mn.menu.sel == 5);
    CHECK(same_rect(mn.menu.r, 8, 8, 640, 712));        /* the panel keeps its size */
    clear();
    /* The last tile unpinned: the one before selected. Tile 8 of 9 at (224, 200). */
    right(250, 230);
    CHECK(mn.menu_open && mn.menu.kind == UI_MENU_M_PIN && mn.panel_under && mn.panel.sel == 8);
    CHECK(same_rect(mn.menu.r, 250, 230, 264, 161));     /* 1.5 stage 15f (CHANGED): 125 -> 161 */
    click(300, 230 + 85 + 18);
    CHECK_EQ(ui_menus_take_done(&mn), UI_MENU_UNPIN);
    CHECK_EQ(ui_menus_take_tile(&mn), 8);
    panel_n = 8;
    ui_menus_panel_refresh(&mn, 8);
    CHECK(mn.menu_open && mn.menu.tiles == 8 && mn.menu.sel == 7);
    clear();
    /* Tile 7 of 8 at (128, 200). */
    right(150, 230);
    click(200, 230 + 85 + 18);
    CHECK_EQ(ui_menus_take_done(&mn), UI_MENU_UNPIN);
    CHECK_EQ(ui_menus_take_tile(&mn), 7);
    panel_n = 7;
    ui_menus_panel_refresh(&mn, 7);
    CHECK(mn.menu_open && mn.menu.tiles == 7 && mn.menu.sel == 6);
    CHECK(same_rect(mn.menu.r, 8, 8, 640, 712));
    CHECK_EQ(last_why(UI_MEV_MENU_OPEN), UI_WHY_TILE_MENU);
    key(UI_MKEY_ESC);
    CHECK(!mn.menu_open);
    clear();
    panel_n = 10;
    /* An app tile's menu: Open alone, as the app's tile, closing both (Console: tile 1 at (128, 112)). */
    click(20, 748);
    right(150, 140);
    CHECK(mn.menu_open && mn.menu.kind == UI_MENU_M_APP && mn.panel_under);
    CHECK(same_rect(mn.menu.r, 150, 140, 264, 89));      /* 1.5 stage 15f (CHANGED): 44 -> 89 */
    click(200, 140 + 4 + 18);
    CHECK(!mn.menu_open && !mn.panel_under && console.open && wm.focus == &console);
    CHECK_EQ(ui_menus_take_done(&mn), UI_MENU_CONSOLE);
    CHECK_EQ(ui_menus_take_tile(&mn), -1);
    clear();
    /* No menu on Power... or the header: the panel stays. */
    click(20, 748);
    right(550, 694);                                /* Power... */
    CHECK(mn.menu_open && mn.menu.kind == UI_MENU_M && !mn.panel_under);
    right(300, 40);                                 /* the header */
    CHECK(mn.menu_open && mn.menu.kind == UI_MENU_M && !mn.panel_under);
    key(UI_MKEY_ESC);
    clear();
    /* By the keyboard: the Menu key on tile 3 (320, 112) opens its menu at its centre. */
    key(UI_MKEY_WINDOWS);
    key(UI_MKEY_RIGHT);
    key(UI_MKEY_RIGHT);
    key(UI_MKEY_RIGHT);
    CHECK_EQ(mn.menu.sel, 3);
    clear();
    CHECK_EQ(key(UI_MKEY_MENU), UI_MENUS_TAKEN);
    CHECK(mn.menu_open && mn.menu.kind == UI_MENU_M_PIN && mn.menu.sel == 0 && mn.menu.ring && mn.panel_under);
    CHECK(same_rect(mn.menu.r, 320 + 48, 112 + 44, 264, 161));     /* 1.5 stage 15f (CHANGED) */
    CHECK_EQ(last_why(UI_MEV_MENU_OPEN), UI_WHY_KEYBOARD);
    /* Esc: back to the panel, tile 3 still selected with the ring. */
    CHECK_EQ(key(UI_MKEY_ESC), UI_MENUS_TAKEN);
    CHECK(mn.menu_open && mn.menu.kind == UI_MENU_M && mn.menu.sel == 3 && mn.menu.ring && !mn.panel_under);
    CHECK_EQ(key(UI_MKEY_MENU), UI_MENUS_TAKEN);
    CHECK(mn.menu_open && mn.menu.kind == UI_MENU_M_PIN);
    CHECK_EQ(key(UI_MKEY_ENTER), UI_MENUS_TAKEN);
    CHECK(!mn.menu_open && !mn.panel_under);
    CHECK_EQ(ui_menus_take_done(&mn), UI_MENU_M_TILE);
    CHECK_EQ(ui_menus_take_tile(&mn), 3);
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
 * panel's; the Super key opens on page 1 with Files selected. */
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
    CHECK(same_rect(mn.menu.r, 8, 8, 640, 544));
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
    CHECK(ui_menus_wheel(&mn, 100, 100, 1) && mn.menu.page == 1);
    CHECK(mn.menu.sel == 18 && mn.menu.ring);       /* the keyboard's selection: the page's first tile */
    CHECK(ui_menus_wheel(&mn, 100, 100, 5) && mn.menu.page == 1);       /* no page 3: nothing changes */
    CHECK_EQ(mevents(UI_MEV_MENU_PAGE), 1);
    CHECK(!ui_menus_wheel(&mn, 700, 300, -1) && mn.menu.page == 1);     /* not over the panel */
    CHECK(ui_menus_wheel(&mn, 100, 100, -3) && mn.menu.page == 0 && mn.menu.sel == 0);
    clear();
    key(UI_MKEY_PGDN);
    CHECK(mn.menu.page == 1 && mn.menu.sel == 18 && page_ev(0) == 12);
    key(UI_MKEY_PGDN);                              /* the last page: nothing */
    CHECK(mn.menu.page == 1 && mevents(UI_MEV_MENU_PAGE) == 1);
    key(UI_MKEY_PGUP);
    CHECK(mn.menu.page == 0 && mn.menu.sel == 0);
    key(UI_MKEY_PGDN);
    right(50, 140);                                 /* tile 18's menu over page 2 */
    CHECK(mn.menu.kind == UI_MENU_M_PIN && mn.panel.page == 1);
    key(UI_MKEY_ESC);                               /* back on page 2 */
    CHECK(mn.menu.kind == UI_MENU_M && mn.menu.page == 1 && mn.menu.sel == 18);
    key(UI_MKEY_PGUP);                              /* the pointer's selection: none on page 1 */
    CHECK(mn.menu.page == 0 && mn.menu.sel == -1);
    clear();
    tpress(335, 470);                               /* page 2's dot */
    CHECK(mn.menu.page == 1 && mn.menu_open && page_ev(0) == 12);
    trelease(335, 470);
    CHECK(mn.menu_open && mn.menu.page == 1);
    click(320, 470);                                /* page 1's dot */
    CHECK(mn.menu.page == 0 && mn.menu_open);
    clear();
    right(50, 140);                                 /* tile 0's menu over the panel */
    CHECK(mn.menu_open && mn.menu.kind == UI_MENU_M_APP && mn.panel_under);
    CHECK(!ui_menus_wheel(&mn, 100, 140, 1) && mn.panel.page == 0);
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
    right(150, 140);                                /* Console's tile */
    CHECK(mn.menu_open && mn.menu.kind == UI_MENU_M_APP && mn.menu.alt == 0x002 && mn.menu.greyed == 0);
    click(200, 140 + 49 + 18);
    CHECK(!mn.menu_open && !mn.panel_under);
    CHECK_EQ(ui_menus_take_done(&mn), UI_MENU_TUNPIN);
    CHECK_EQ(ui_menus_take_tile(&mn), 1);
    clear();
    click(20, 748);
    right(250, 140);                                /* About's tile, not pinned */
    CHECK(mn.menu_open && mn.menu.kind == UI_MENU_M_APP && mn.menu.alt == 0 && mn.menu.greyed == 0);
    key(UI_MKEY_ESC);
    key(UI_MKEY_ESC);
    clear();
    click(20, 748);
    right(530, 140);                                /* tile 5, a pin with a key */
    CHECK(mn.menu_open && mn.menu.kind == UI_MENU_M_PIN && mn.menu.alt == 0 && mn.menu.greyed == 0);
    click(560, 140 + 121 + 18);
    CHECK_EQ(ui_menus_take_done(&mn), UI_MENU_TPIN);
    CHECK_EQ(ui_menus_take_tile(&mn), 5);
    clear();
    mn.tile_key = 0;                                /* no key: greyed */
    click(20, 748);
    right(530, 140);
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
     * Power... to the last tile. */
    key(UI_MKEY_RIGHT);
    CHECK(mn.menu.sel == 1 && mn.menu.ring);
    key(UI_MKEY_RIGHT);
    CHECK_EQ(mn.menu.sel, 2);
    key(UI_MKEY_RIGHT);
    CHECK_EQ(mn.menu.sel, 3);
    key(UI_MKEY_RIGHT);
    CHECK_EQ(mn.menu.sel, 0);
    key(UI_MKEY_LEFT);
    CHECK_EQ(mn.menu.sel, 3);
    key(UI_MKEY_DOWN);
    CHECK_EQ(mn.menu.sel, 0);
    key(UI_MKEY_DOWN);
    CHECK_EQ(mn.menu.sel, 3);
    key(UI_MKEY_UP);
    CHECK_EQ(mn.menu.sel, 2);
    key(UI_MKEY_UP);
    CHECK_EQ(mn.menu.sel, 3);
    clear();
    /* The pointer off the rows keeps the keyboard's selection. */
    move(700, 100);
    CHECK(mn.menu.sel == 3 && mn.menu.ring);
    move(150, 140);
    CHECK(mn.menu.sel == 1 && !mn.menu.ring);
    move(700, 100);
    CHECK_EQ(mn.menu.sel, -1);
    key(UI_MKEY_ENTER);                             /* none selected: nothing */
    CHECK(mn.menu_open);
    key(UI_MKEY_UP);                                /* 1.5 stage 15e (CHANGED): none selected: the first tile */
    CHECK(mn.menu.sel == 0 && mn.menu.ring);
    key(UI_MKEY_LEFT);
    CHECK(mn.menu.sel == 3 && mn.menu.ring);
    key(UI_MKEY_ENTER);
    CHECK(!mn.menu_open && mn.dlg_open && mn.dlg.ring && mn.dlg.focus == UI_DLG_CANCEL);
    CHECK(same_rect(mn.dlg.w.r, 332, 278, 360, 172));
    clear();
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
    click(550, 694);                                /* 1.5 stage 15e (CHANGED): the M panel's Power... */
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
    click(550, 694);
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
    RUN(test_windows_key_routing);
    RUN(test_dialog_keys);
    RUN(test_dialog_pointer);
    RUN(test_windows_key_ends_drag);
    RUN(test_release_after_closing_key);
    return unit_report("test_ui_menus");
}
