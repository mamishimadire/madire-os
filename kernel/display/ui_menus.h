#ifndef MADIRE_DISPLAY_UI_MENUS_H
#define MADIRE_DISPLAY_UI_MENUS_H

/*
 * The desktop's menus and the power dialog (1.3's Restart dialog; 1.5
 * stage 6: Cancel, Restart and Shut down): what the pointer and the keys
 * do to them, the pure part (1.3 stage 5; docs/plans/1.3.md, C5, decisions
 * 9 and 20; docs/plans/1.5.md, C3; the Design Guide, sections 9 and 10;
 * host unit tests in tests/unit/test_ui_menus.c; the kernel side is
 * desktop.c). The window manager (ui_window.h) gets what they leave.
 * tests/desktop_ref.py's Menus follows the same rules.
 *
 * The pointer, each packet (the hot spot, the left button pressed and
 * released, the right button pressed), from the top down:
 *   - the dialog open: it keeps every packet. A left press on Cancel,
 *     Restart, Shut down or its close button presses it; released on the
 *     same one, it is chosen (Cancel and the close button cancel); a press
 *     elsewhere does nothing. Each of the four is pressed while the press
 *     on it is held and the pointer is over it, on hover while the pointer
 *     is over it and no left press is held, else normal;
 *   - a menu open: it keeps every packet. The pointer on a row selects it
 *     (the ring off); on no row, a selection made by the pointer is cleared
 *     (one made by the keyboard stays). A left press inside the menu,
 *     released on a row, chooses it; a left press on the M button with the
 *     M menu open, released on it, closes the M menu; any other left or
 *     right press closes the menu and does nothing else (its release
 *     neither);
 *   - a left press the menus keep (on the M button, or one that closed a
 *     menu) is held: the packets are kept until it is released; released on
 *     the M button after a press there, the M menu opens, no row selected;
 *   - otherwise: a left press on the M button (no button held in the window
 *     manager) is kept, as above; every other packet goes to the window
 *     manager (ui_wm_pointer), and then a right press on the desktop (no
 *     window there, above the taskbar, no left button held) opens the
 *     desktop menu at the hot spot, no row selected.
 * The M button: open while the M menu is open; pressed while a left press
 * on it is held and the pointer is over it; on hover while the pointer is
 * over it, no left button held, no menu and no dialog open; else normal.
 *
 * The keys, each event pressed or released:
 *   - the dialog open: it keeps every key: Enter pressed presses the
 *     focused button, Tab moves the focus to the next one (Cancel, Restart,
 *     Shut down, Cancel ...; the ring on), Esc cancels; nothing else does
 *     anything (the Super key included);
 *   - the Super key (decision 20), pressed: closes the M menu if it is
 *     open; else closes the desktop menu if it is open, lets go of a left
 *     press (the menus' and the window manager's: ui_wm_cancel) and opens
 *     the M menu with its first row (About) selected and the focus ring.
 *     Never passed on, released or pressed;
 *   - a menu open: Up and Down move the selection (ui_menu.h), Enter
 *     chooses the selected row (with none, nothing), Esc closes it; every
 *     key is kept;
 *   - otherwise: UI_MENUS_TO_WM (the caller hands it to ui_wm_key).
 * Choosing a row closes its menu first. About opens (or raises and
 * focuses) the About window and Console the Console window (ui_wm_open;
 * the caller logs the About values, or starts the console if it is not
 * running: ui_menus_take_done); Power... opens the dialog (its ring on if
 * chosen by the keyboard). Restart pressed in the dialog: restart is set
 * (the caller restarts the machine); Shut down pressed: shutdown is set
 * (the caller shuts down, power.h); the dialog stays.
 * When a menu or the dialog closes, the window manager gets the pointer's
 * place with no button (ui_wm_pointer), so its close buttons follow it.
 * Each change is an event (for the log, in order) and damage.
 *
 * 1.5 stage 15b (docs/plans/1.5.md, C7, note (16)): the desktop menu opens
 * (a right press on the desktop, as above) with the greyed rows the
 * caller left in desk_greyed (its New Folder, New File and Paste follow
 * the Desktop folder and the clipboard: files_app.c); ui_menus_open_at
 * also opens the desktop menu (the Menu key or Shift+F10 on the desktop)
 * and the desktop icons' menus (UI_MENU_DESK_ITEM, UI_MENU_DESK_TRASH).
 * The M menu's Files row leaves UI_MENU_FILES in done (the caller opens
 * Files).
 * 1.5 stage 13 (note (13)): the Files menus open only through
 * ui_menus_open_at (files_app.c asks for one through the desktop: a right
 * press in the Files window, the Menu key or Shift+F10), at a point, with
 * their greyed and ticked rows; by the keyboard the first row that is not
 * greyed is selected (none if every row is greyed) and the ring is on.
 * While one is open it follows the rules of an open menu above, except
 * that the pointer over a greyed row selects nothing (as over no row) and
 * a greyed row is never chosen. Choosing a row closes the menu and leaves
 * its action (UI_MENU_F_*) in done for the caller (ui_menus_take_done).
 * 1.5 stage 15c (docs/plans/1.5.md, note (17)): with no menu or dialog
 * open and no left button held:
 *   - a right press on the M button opens the M menu (by the mouse, as
 *     its left click), no row selected;
 *   - after the window manager had the packet, a right press on a
 *     window's title bar raises and focuses the window (ui_wm_activate)
 *     and opens its window menu at the hot spot; on a taskbar button, the
 *     taskbar button's menu of its window (raised or focused, nothing);
 *     on the taskbar's empty part (not the M button, not a window button,
 *     not the clock: `clock`, the caller's), the taskbar menu with its
 *     greyed rows (Show the desktop when no window is shown and Super+D
 *     has nothing to restore; Minimise all when no window is shown;
 *     Restore all when Super+M kept nothing). The window menu's kind:
 *     maximised: Window maximised; else with the maximise button: Window;
 *     with the minimise button only: Window min only; with none: Window
 *     close only; a taskbar button of a minimised window: Taskbar button
 *     minimised (or its no-maximise kind); of a shown one: the window
 *     menu. ui_menus_window_menu opens it by the keyboard (Alt+Space:
 *     the caller's). Its rows act on that window: Minimise
 *     (ui_wm_minimise), Maximise and Restore (unmaximise:
 *     ui_wm_toggle_maximise), Restore of a minimised window
 *     (ui_wm_activate), Close (ui_wm_close_menu); the taskbar menu's rows
 *     as their shortcuts (ui_wm_shortcut: UI_SC_SHOW_DESKTOP,
 *     UI_SC_MINIMISE_ALL, UI_SC_RESTORE_ALL); nothing if the window was
 *     closed meanwhile. Their open lines are a Files menu's (greyed and
 *     ticked rows). This PC's and the locations' menus open through
 *     ui_menus_open_at (files_app.c) and leave their row in done.
 * 1.5 stage 15e (docs/plans/1.5.md, note (17)(d)): the M menu is the M
 * panel (ui_menu.h). It opens as the M menu did, with the tiles
 * panel_tiles gives (the caller drops the pins whose item is gone first),
 * by the Super key with the first tile (Files) selected and the ring on.
 * While it is open the arrows move the selection through the grid
 * (ui_menu_grid_move), Enter chooses, Esc closes; a right press on a tile,
 * or the Menu key (UI_MKEY_MENU: also Shift+F10, the caller's) on the
 * selected tile, opens the tile's menu (M app tile at an app, M pinned
 * tile at a pin) over the panel (the owner's decision, 2026-12-07: the
 * panel stays open under it, in `panel`, panel_under set, that tile
 * selected), at the pointer, or by the keyboard at the tile's centre with
 * its first row selected. Esc, or a press outside the menu but on the
 * panel, closes the menu alone: the panel is shown again with the same
 * tile selected (an "opened" event, UI_WHY_TILE_MENU). Open and Copy as
 * path close both (two "closed" events), as do the Super key and a press
 * outside both; Unpin from M panel closes the menu alone and leaves the
 * panel open: the caller removes the pin, then ui_menus_panel_refresh
 * takes the tiles again and moves the selection to the next tile (the one
 * before when it was the last). Choosing: an app tile (or its menu's
 * Open) as the M menu's row did (Files leaves UI_MENU_FILES, Console and
 * About open their windows); a pinned tile (or its menu's Open) leaves
 * UI_MENU_M_TILE, the menu's Copy as path and Unpin from M panel their
 * actions, with the tile in done_tile; Power... opens the dialog. The
 * item menus' Pin row leaves UI_MENU_PIN or, shown as its alternative,
 * UI_MENU_UNPIN. When the panel's tiles take more than a page
 * (ui_menu.h), the arrows cross to the next or the page before at a
 * page's edge (the selection moves as on one page; its page is shown),
 * PgDn and PgUp (UI_MKEY_PGDN, UI_MKEY_PGUP), a wheel's notches over it
 * (ui_menus_wheel) and a press on a page dot show another page (a tile
 * selected by the keyboard moves to the new page's first tile; one
 * selected by the pointer is no longer selected); every change of page is
 * a UI_MEV_MENU_PAGE event (state: the page, from 0; pages: the pages).
 * The panel opens on its first page; after Unpin from M panel
 * (ui_menus_panel_refresh) it shows the selected tile's page.
 * 1.5 stage 15f (docs/plans/1.5.md, note (17)(e)): Pin to taskbar (or its
 * alternative Unpin from taskbar). A right press on a taskbar button
 * (ui_menus_task_menu, also by the keyboard from the taskbar's focus) opens
 * its own kinds (ui_menu.h): a window's (Taskbar button, maximised, min
 * only, close only; minimised, minimised no maximise), with the Pin row greyed
 * when the window cannot be pinned (no pin_key) or, not pinned, the
 * taskbar holds UI_TASK_PINS_MAX pins, and shown as Unpin from taskbar
 * when its pin_key is pinned; the window rows act as before; Pin and
 * Unpin leave their action in done and the window in done_win. A pin's
 * button with no window: Taskbar pin (Open, Unpin from taskbar), leaving
 * its action in done and the pin in done_pin. A tile's menu's Pin row (an
 * app tile's key is its label, a pinned tile's tile_key's, the caller's)
 * greyed and flipped the same way; it leaves its action and the tile in
 * done_tile, and closes the menu and the panel.
 * 1.6a R4-3 (the owner's decisions on R4-3's pre-code report, 26 Dec
 * 2026): the App grid (ui_appgrid.h), between the dialog and the menus:
 *   - it opens by the App grid button (`apps_cell`, the caller's: a left
 *     press on it released on it, no menu or dialog open; from the open M
 *     panel the press closes the panel first, the release opens the grid)
 *     and by the M panel's All apps (its row chosen: the panel closes, the
 *     grid opens; by the keyboard with its first item selected), with its
 *     query empty (the caller's room: ui_menus_set_grid_search; null:
 *     search off, no field), on its first page;
 *   - open, it keeps every packet: the pointer moved onto an item selects
 *     it (by the pointer; moved off every item a pointer's selection is
 *     dropped; a packet that does not move the pointer selects nothing, as
 *     in the M panel: "what is highlighted is what Enter opens; typing
 *     wins", the owner's rule on R4-3's review, so each character typed
 *     selects the first match as the keyboard does); a left
 *     press on an item released on the same item chooses it; a left press
 *     on the field gives it the keyboard focus, on a page dot shows its
 *     page; a left press on the App grid button released on it closes the
 *     grid (UI_WHY_APPS_BUTTON); a left press on the M button closes the
 *     grid and is kept as the M button's (released on it, the M panel
 *     opens); any other left press, and a right press off every item,
 *     closes it (UI_WHY_OUTSIDE: the empty-click close; the press is
 *     kept until it is released and does nothing else); the wheel over it
 *     turns a page a notch;
 *   - the keys while it is open: Super closes it; the arrows move the
 *     selection (ui_appgrid_move; Up from the first row to the field, in
 *     the field only Down moves); Tab and Shift+Tab move the focus between
 *     the field and the grid (its page's first item); PgUp and PgDn turn a
 *     page; Enter chooses the selection, or with a query typed and nothing
 *     selected its first match; Esc clears a query typed, else closes it;
 *     every key is kept; a character typed goes into its query
 *     (ui_menus_type) as in the M panel;
 *   - choosing an item closes the grid (UI_WHY_CHOSEN) and opens its app
 *     as the M panel's app tiles do;
 *   - the App grid button's state (`apps_state`, drawn by desktop_core.h):
 *     open while the grid is open; pressed while a left press on it is
 *     held and the pointer is over it; on hover while the pointer is over
 *     it, no left button held, nothing open; else normal.
 * Each change is an event (UI_MEV_GRID_*, UI_MEV_APPS_STATE) and damage
 * (the whole screen for the grid, the button's cell for its state).
 * 1.6a D2 (docs/plans/1.6.md R-18; the owner's GO on D2's pre-code report,
 * 31 Dec 2026): child menus, for any menu but the M panel: a row whose
 * action has a child (ui_menu_child) opens it beside the menu
 * (ui_menu_place_child). One child at a time, one level. While it is open
 * it is `menu`, and the menu it belongs to is `parent` (sub_open set; its
 * open row stays selected, without the ring):
 *   - the pointer moved onto a parent row and resting on it for
 *     UI_MENU_REST_TICKS (ui_menus_poll; moves on the same row count as
 *     resting; a press or a key ends the wait) opens its child, nothing
 *     selected in it; the row must be left before it opens again so. A
 *     press on the row released on it opens it at once;
 *   - Right or Enter on the selected parent row opens it with its first
 *     live row selected and the ring; Right in a child with nothing
 *     selected selects its first live row;
 *   - Left or Esc closes the child alone: the parent takes the keys again,
 *     its row selected with the ring (Left does nothing in a menu that is no
 *     child);
 *   - the pointer on the parent beside the child: resting on another live
 *     row closes the child and selects that row (opening its child, if it
 *     has one); a left press there does so at once; on the open row, a
 *     greyed one or between rows nothing changes;
 *   - a press outside both, the Super key and a row chosen in the child
 *     close both (two "closed" events);
 *   - a parent row whose child has no live row (child_bits, the caller's)
 *     is greyed when its menu opens.
 * The parent shown again is an "opened" event (UI_WHY_CHILD).
 */

#include <stdbool.h>
#include <stdint.h>
#include "kernel/display/ui_appgrid.h"
#include "kernel/display/ui_dialog.h"
#include "kernel/display/ui_font.h"
#include "kernel/display/ui_menu.h"
#include "kernel/display/ui_rect.h"
#include "kernel/display/ui_window.h"

#define UI_MENUS_EVENTS 16
#define UI_MENU_REST_TICKS 20u      /* 1.6a D2: 200 ms on a parent row opens its child (100 ticks a second) */

enum ui_menus_key { UI_MKEY_OTHER, UI_MKEY_UP, UI_MKEY_DOWN, UI_MKEY_ENTER, UI_MKEY_TAB, UI_MKEY_ESC,
                    UI_MKEY_WINDOWS,
                    UI_MKEY_LEFT, UI_MKEY_RIGHT, UI_MKEY_MENU,       /* 1.5 stage 15e: the M panel's */
                    UI_MKEY_PGUP, UI_MKEY_PGDN,
                    UI_MKEY_TAB_BACK };                             /* 1.6a R4-3: Shift+Tab (the M panel's) */
enum ui_menus_route { UI_MENUS_TAKEN, UI_MENUS_TO_WM };

/* What a kept left press was on. */
enum ui_menus_press { UI_MPRESS_NONE, UI_MPRESS_M, UI_MPRESS_MENU, UI_MPRESS_OUTSIDE, UI_MPRESS_CANCEL,
                      UI_MPRESS_RESTART, UI_MPRESS_CLOSE, UI_MPRESS_SHUTDOWN,
                      UI_MPRESS_APPS, UI_MPRESS_GRID };     /* 1.6a R4-3: the App grid button, the grid */

/* How a menu opened or closed, or the dialog closed. */
enum ui_menus_why { UI_WHY_MOUSE, UI_WHY_KEY, UI_WHY_ESC, UI_WHY_OUTSIDE, UI_WHY_WINDOWS, UI_WHY_M_BUTTON,
                    UI_WHY_CHOSEN, UI_WHY_CANCEL, UI_WHY_CLOSE_BUTTON,
                    UI_WHY_KEYBOARD,            /* 1.5 stage 13: a Files menu opened by the Menu key or Shift+F10 */
                    UI_WHY_TILE_MENU,           /* 1.5 stage 15e: the M panel shown again after a tile's menu */
                    UI_WHY_APPS_BUTTON,         /* 1.6a R4-3: the App grid closed by its button */
                    /* 1.6a D2: a child menu opened by the pointer resting on its row; closed by Left; closed
                     * for another row of its parent; the parent shown again after its child */
                    UI_WHY_REST, UI_WHY_LEFT, UI_WHY_ANOTHER_ROW, UI_WHY_CHILD };

enum ui_menus_ev_kind {
    UI_MEV_MENU_OPEN,           /* menu, why (mouse or key), r; with key: row 0 selected */
    UI_MEV_MENU_SELECT,         /* menu, row (-1 none), ring */
    UI_MEV_MENU_CHOSEN,         /* menu, row */
    UI_MEV_MENU_CLOSE,          /* menu, why */
    UI_MEV_M_STATE,             /* state */
    UI_MEV_DLG_OPEN,            /* r, ring */
    UI_MEV_DLG_FOCUS,           /* row: the button focused (enum ui_dialog_button) */
    UI_MEV_DLG_STATE,           /* row: the part (a button, or 3 the close button), state */
    UI_MEV_DLG_CLOSE,           /* why */
    UI_MEV_RESTART,
    UI_MEV_SHUTDOWN,            /* 1.5 stage 6 */
    UI_MEV_MENU_PAGE,           /* 1.5 stage 15e: the M panel's page shown (state: the page, from 0; pages) */
    UI_MEV_MENU_SEARCH,         /* 1.6a R4-3: the M panel's query changed (state: the apps matching) */
    UI_MEV_MENU_FIELD,          /* 1.6a R4-3: the M panel's search field took the keyboard focus */
    /* 1.6a R4-3: the App grid (row: its selection, ring: by the keyboard,
     * r: the screen, tiles: its items). */
    UI_MEV_GRID_OPEN,           /* why */
    UI_MEV_GRID_CLOSE,          /* why */
    UI_MEV_GRID_SELECT,         /* row (-1 none), ring */
    UI_MEV_GRID_CHOSEN,         /* row */
    UI_MEV_GRID_SEARCH,         /* state: the items shown, -1 the query cleared */
    UI_MEV_GRID_PAGE,           /* state: the page, pages */
    UI_MEV_GRID_FIELD,          /* its search field took the keyboard focus */
    UI_MEV_APPS_STATE           /* state: the App grid button's (enum ui_m_state) */
};

struct ui_menus_event {
    enum ui_menus_ev_kind kind;
    enum ui_menu_kind menu;
    int row;
    bool ring;
    enum ui_menus_why why;
    int state;
    struct rect r;
    uint16_t greyed, ticked;    /* 1.5 stage 13: the menu's, for its "opened" line (1.5 stage 15e: 16 bits) */
    uint16_t alt;               /* 1.5 stage 15e: the rows showing their alternative */
    uint8_t tiles;              /* 1.5 stage 15e: the M panel's tiles */
    uint8_t pages;              /* 1.5 stage 15e: the M panel's pages (UI_MEV_MENU_PAGE) */
    uint8_t undo_act, redo_act; /* 1.6 stage 3: the menu's (its Undo and Redo rows' labels) */
};

struct ui_menus {
    struct ui_wm *wm;
    struct ui_window *about, *console;
    struct rect m_cell;
    struct ui_fonts fonts;
    bool menu_open;
    struct ui_menu menu;
    bool dlg_open;
    struct ui_dialog dlg;
    int32_t x, y;               /* the pointer */
    bool moved;                 /* 1.6a R4-3: this packet moved it (a resting pointer selects nothing in the M panel or the App grid) */
    bool left;                  /* a left press the menus keep is held */
    enum ui_menus_press press;
    enum ui_m_state m_state;
    enum ui_menu_action done;   /* About or Console opened (1.5 stage 13: or a Files row chosen), not yet taken */
    bool restart;               /* Restart pressed in the dialog */
    bool shutdown;              /* 1.5 stage 6: Shut down pressed in the dialog */
    uint8_t desk_greyed;        /* 1.5 stage 15b: the desktop menu's greyed rows when it opens (the caller's) */
    struct ui_window *menu_win; /* 1.5 stage 15c: the window menu's window (or none) */
    struct rect clock;          /* 1.5 stage 15c: the taskbar's clock (no menu there; the caller's) */
    /* 1.5 stage 15e: the M panel's tiles when it opens (the caller's: it
     * drops the pins whose item is gone first; null: the apps alone), the
     * tile a pinned tile's choice or a tile's menu is about (for the
     * caller: ui_menus_take_tile), the tile whose menu is open. */
    uint32_t (*panel_tiles)(void);
    int16_t done_tile, menu_tile;
    bool panel_under;           /* 1.5 stage 15e: a tile's menu is open over the panel (kept in `panel`) */
    struct ui_menu panel;
    /* 1.5 stage 15f: a pinned tile's key (its path; the caller's), the
     * pin whose Taskbar pin menu is open (-1), and the window or the pin a
     * Pin, Unpin or Open row left in done is about (ui_menus_take_*). */
    const char *(*tile_key)(int tile);
    /* 1.6 stage 3: the newest undo and redo actions (enum undo_action, 0
     * for an empty list; the caller's: files_app_undo_acts, null for none):
     * the desktop menu and the Files space menu open with an Undo row, a
     * Redo row or both on top while they are not 0 (ui_menu_undo_kind). */
    void (*undo_acts)(uint8_t *undo, uint8_t *redo);
    int16_t menu_pin, done_pin;
    struct ui_window *done_win;
    /* 1.6a R4-3: the M panel's size (enum ui_mpanel_size; the caller's)
     * and its search query's room (the caller's, in the desktop's state
     * pages; null: search off, the field hidden), query_cap bytes with its
     * terminating 0. */
    uint8_t mpanel_size;
    char *query;
    uint32_t query_cap;
    /* 1.6a R4-3: the App grid (open, its state, the item a left press on
     * it was on: -1), its query's room (the caller's; null: search off),
     * the App grid button's cell (the caller's) and state. */
    bool grid_open;
    struct ui_appgrid grid;
    int16_t grid_press;
    char *grid_query;
    uint32_t grid_query_cap;
    struct rect apps_cell;
    enum ui_m_state apps_state;
    /* 1.6a D2: a child menu is open over its parent (the rules above); the
     * parent row the pointer rests on (-1), the wait for it (0 none, 1 from
     * the next ui_menus_poll, 2 since rest_at); a child's greyed rows
     * (returned) and ticked rows (the caller's; null: none). */
    bool sub_open;
    uint8_t rest;
    int16_t rest_row;
    struct ui_menu parent;
    uint64_t rest_at;
    uint16_t (*child_bits)(enum ui_menu_kind k, uint16_t *ticked);
    struct ui_menus_event ev[UI_MENUS_EVENTS];
    uint32_t n_ev;
    uint32_t lost_ev;
};

/* Menus for the window manager wm (initialised: its screen, scale and
 * damage list), its About and Console windows, the M button's cell and the
 * fonts of wm's scale. The pointer starts where wm's is. */
void ui_menus_init(struct ui_menus *m, struct ui_wm *wm, struct ui_window *about, struct ui_window *console,
                   struct rect m_cell, const struct ui_fonts *f);

/* One packet (the rules above): the hot spot (clamped by the caller), the
 * left button pressed (down) and/or released (up), the right button pressed. */
void ui_menus_pointer(struct ui_menus *m, int32_t x, int32_t y, bool down, bool up, bool right);

/* One key event (the rules above). 1.6a R4-3, the M panel: Tab moves the
 * keyboard focus from the field to the grid (its first tile shown), All
 * apps, Power... and round (Shift+Tab the other way: the caller's
 * UI_MKEY_TAB_BACK); Up from the grid's first row moves it to the field;
 * Enter opens the selection, or with a query typed and nothing selected
 * the first match; Esc clears a query typed, else closes the panel. Each
 * character typed selects the first match (by the keyboard, the ring), or
 * nothing when none matches; in the M panel only a packet that moves the
 * pointer changes the selection (the owner's rule on R4-3's review). */
enum ui_menus_route ui_menus_key(struct ui_menus *m, enum ui_menus_key k, bool pressed);

/* 1.6a D2: the time now (timer ticks), from the caller's loop: a child menu
 * whose row the pointer has rested on long enough opens (or, with a child
 * open, gives way to the row rested on). */
void ui_menus_poll(struct ui_menus *m, uint64_t now);
/* The wait on a parent row ended with nothing opened (a dialog of another
 * part, Files' or the desktop's, now has the pointer and the keys). */
void ui_menus_rest_end(struct ui_menus *m);

/* 1.6a R4-3: a character typed (printable ASCII; '\b' Backspace) while the
 * M panel is open (no tile's menu over it): into its query wherever the
 * keyboard focus is (type-to-search), the matches recomputed and nothing
 * selected (UI_MEV_MENU_SEARCH). False (not taken) when the panel is not
 * open or search is off. */
bool ui_menus_type(struct ui_menus *m, char ch);
/* 1.6a R4-3: the query's room (null: search off) and the panel's size. */
void ui_menus_set_search(struct ui_menus *m, char *query, uint32_t cap);
/* 1.6a R4-3: the App grid's query room (null: search off), cap bytes with
 * its terminating 0. */
void ui_menus_set_grid_search(struct ui_menus *m, char *query, uint32_t cap);
/* 1.6a R4-3: opens the App grid (the rules above), by the keyboard or the
 * mouse; nothing if it, a menu or the dialog is open. */
void ui_menus_open_grid(struct ui_menus *m, bool by_key);

/* 1.5 stage 13: opens Files menu k (UI_MENU_FILES_ITEM ... UI_MENU_TRASH_SPACE)
 * at (x, y) (ui_menu_place_kind), with its greyed and ticked rows, by the
 * keyboard or the mouse (the rules above); nothing if a menu or the
 * dialog is open or k is not a Files menu. */
void ui_menus_open_at(struct ui_menus *m, enum ui_menu_kind k, int32_t x, int32_t y, bool by_key, uint16_t greyed,
                      uint16_t ticked);
/* 1.5 stage 15e: the same with the rows showing their alternative (alt). */
void ui_menus_open_alt(struct ui_menus *m, enum ui_menu_kind k, int32_t x, int32_t y, bool by_key, uint16_t greyed,
                       uint16_t ticked, uint16_t alt);

/* 1.5 stage 15e: the tile the last UI_MENU_M_TILE, UI_MENU_F_OPEN,
 * UI_MENU_F_COPY_PATH or UI_MENU_UNPIN left in done is about (an M panel
 * tile, from 0), or -1; cleared. */
int ui_menus_take_tile(struct ui_menus *m);

/* 1.5 stage 15e: the wheel's notches at (x, y) (more than 0: down): over
 * the open M panel (no tile's menu over it) a page a notch (the rules
 * above; UI_MEV_MENU_PAGE when the page changes); true if the panel took
 * them. */
bool ui_menus_wheel(struct ui_menus *m, int32_t x, int32_t y, int32_t notches);

/* 1.5 stage 15e: after the caller removed tile `removed` (Unpin from M
 * panel, the panel left open): the panel's tiles taken again
 * (panel_tiles), the panel placed again, tile `removed` selected (the
 * next one), or the last when it was the last; nothing unless the panel
 * is open. */
void ui_menus_panel_refresh(struct ui_menus *m, int removed);

/* The window a row opened since the last call (UI_MENU_ABOUT or
 * UI_MENU_CONSOLE; 1.5 stage 13: or the Files row chosen, UI_MENU_F_*), or
 * UI_MENU_NONE; cleared. */
enum ui_menu_action ui_menus_take_done(struct ui_menus *m);

/* Empties the event list. */
void ui_menus_clear_events(struct ui_menus *m);

/* 1.5 stage 9b: a Super key shortcut closes an open menu first (the
 * reason UI_WHY_WINDOWS); nothing if no menu is open. */
void ui_menus_close(struct ui_menus *m);

/* 1.5 stage 15c: window w's menu at (x, y) (the rules above; `task`: from
 * its taskbar button), by the keyboard or the mouse; nothing if a menu or
 * the dialog is open or w is not open. */
void ui_menus_window_menu(struct ui_menus *m, struct ui_window *w, int32_t x, int32_t y, bool by_key, bool task);

/* 1.5 stage 15f: taskbar button k's menu at (x, y) (the rules above), by
 * the keyboard or the mouse; nothing if a menu or the dialog is open or
 * there is no such button. */
void ui_menus_task_menu(struct ui_menus *m, int k, int32_t x, int32_t y, bool by_key);

/* 1.5 stage 15f: the pin (or -1) and the window (or none) the last Pin,
 * Unpin or Open row of a taskbar button's menu left in done is about;
 * cleared. */
int ui_menus_take_pin(struct ui_menus *m);
struct ui_window *ui_menus_take_win(struct ui_menus *m);

#endif
