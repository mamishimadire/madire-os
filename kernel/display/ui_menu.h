#ifndef MADIRE_DISPLAY_UI_MENU_H
#define MADIRE_DISPLAY_UI_MENU_H

/*
 * Menus, the pure part (1.3 stage 5; the Design Guide, sections 4, 5 and
 * 9; host unit tests in tests/unit/test_ui_menu.c). tests/desktop_ref.py
 * draws the same pictures from these rules.
 *
 * A menu is a panel at r, at scale s. Places in dp are made pixels as
 * ui_px(dp, s) from the panel's top-left corner: "at a dp" down is
 * r.y + ui_px(a, s); "from a to b dp" down is [r.y + ui_px(a, s),
 * r.y + ui_px(b, s)); likewise across from r.x. Two menus:
 *   - the M menu: 288 x 182 dp. Its header from 4 to 52 dp (hh = ui_px(52)
 *     - ui_px(4) pixels): the M (24 dp, ui_icon.h's, in `accent`) at 16 dp
 *     across, at r.y + ui_px(4) + (hh - ui_px(24)) / 2; the wordmark
 *     "MADIRE OS" in `text` (wallpaper_core.h's wp_line_draw, the splash's
 *     capsule letters) with a cap height of 10 dp: ts = fx(10 s, 56)
 *     pixels per unit (14 units), radius fx(500 s, 2576) for MADIRE and
 *     fx(250 s, 2576) for OS (the About window's weights at 10/16),
 *     tracking 6 units, pen = (r.x + ui_px(52)) x 256 (12 dp after the M),
 *     its cap top at (r.y + ui_px(4) + (hh - ui_px(10)) / 2) x 256. Its
 *     dividers at 56 and 137 dp; its rows About, Console and Power...
 *     (1.5 stage 6: Restart until then; it opens the power dialog) from
 *     61, 97 and 142 dp;
 *   - the desktop menu (the right-click menu): 224 x 80 dp, no header, no
 *     divider; its rows "Open Console" and "About Madire OS" from 4 and
 *     40 dp.
 * The panel: r filled in `surface` as a rounded rectangle of radius 6 dp
 * (all corners); last, its 1 dp edge (e = ui_px(1) pixels) in
 * `border.panel` as a frame of the same radius. A divider at d dp: in
 * `border`, from d to d + 1 dp down, from 16 to (width - 16) dp across. A
 * row from t dp: across [r.x + e, r.x + r.w - e), down from t to t + 36
 * dp; its icon (16 dp, in `text`) at 16 dp across, at row.y + (row.h -
 * ui_px(16)) / 2; its label in the console's (regular) font in `text` at
 * 44 dp across (12 dp after the icon), at row.y + (row.h - font height) /
 * 2. The selected row (hovered, or chosen by the keyboard), before its
 * icon and label: its rectangle filled in `surface.active`, only inside
 * the panel's inner rounded shape (r shrunk by e, radius 6 dp - e); the
 * `accent` bar across [row.x, row.x + ui_px(2)), down [row.y + ui_px(4),
 * row.y + row.h - ui_px(4)); with the focus ring, an `accent` frame
 * ui_px(2) wide of radius 4 dp (all corners) around the rectangle across
 * [row.x + ui_px(2), row.x + row.w - ui_px(2)), down the row's: 2 dp
 * inside the panel's edge, beside the bar.
 *
 * Placement: the M menu with its left edge 8 dp from the screen's and its
 * bottom 8 dp above the taskbar (y = bar - ui_px(8) - height, at least 0);
 * the desktop menu with its top-left corner at the pointer's hot spot,
 * moved left to end at the screen's right edge and up to end at the
 * taskbar's top where it would cross them, and never past 0.
 *
 * The keyboard: Down selects the next row (the first when none is
 * selected), Up the one before (the last when none is); both wrap around,
 * and turn the focus ring on.
 *
 * 1.5 stage 13 (docs/plans/1.5.md, note (13)): the Files menus, 264 dp
 * wide, no header, rows and dividers as above:
 *   - Files item (287 dp): Open, Cut, Copy, Paste, Rename, Move to Trash,
 *     Properties from 4, 49, 85, 121, 166, 202, 247 dp; dividers at 44,
 *     161, 242;
 *   - Files space (170 dp): New Folder, New File, Paste, Show hidden files
 *     from 4, 40, 85, 130; dividers at 80, 125;
 *   - Trash item (134 dp): Restore, Delete permanently, Properties from 4,
 *     49, 94; dividers at 44, 89;
 *   - Trash space (125 dp): Restore all, Empty Trash, Show hidden files
 *     from 4, 40, 85; divider at 80.
 * A menu's greyed rows (the greyed bits, row k bit k): icon and label in
 * `text.muted`; never selected (the pointer over one selects nothing, the
 * keyboard skips it; with every row greyed the keyboard selects none) and
 * never chosen. A row's key hint (ui_menu_hint; null for none) in the
 * regular font in `text.muted`, its right end 16 dp before the panel's
 * right, at the label's y. A ticked row (the ticked bits) shows the check
 * icon in its icon's place (in `text`, or `text.muted` if greyed). The M
 * and desktop menus have no greyed rows, ticks or hints (drawn as before).
 * Placement of the Files menus: as the desktop menu's, by their own size
 * (ui_menu_place_kind).
 * 1.5 stage 15b (docs/plans/1.5.md, C6b, C7, notes (16) and the S15b
 * decisions D6-D9; docs/backlog.md's S15 rows):
 *   - the M menu: 288 x 218 dp; its rows About, Console, Files (Files'
 *     open-folder stroke icon; it opens Files, as Super+E) and Power...
 *     from 61, 97, 133 and 178 dp; its dividers at 56 and 173 dp;
 *   - the desktop menu: 264 x 242 dp, no header; New Folder, New File,
 *     Paste, Refresh, Open Console, About Madire OS from 4, 40, 85, 121,
 *     166, 202 dp; dividers at 80 and 161; the hints "Ctrl+V" (Paste) and
 *     "F5" (Refresh); its greyed rows as files_ops_greyed's desktop menu
 *     says (the M and desktop menus' rows were never greyed before);
 *   - Files space: New Folder, New File, Paste, Refresh, Show hidden files
 *     (206 dp) from 4, 40, 85, 121, 166; dividers at 80, 161; Refresh's
 *     hint "F5" (Show hidden files is row 4, its tick bit 4);
 *   - Desktop item (a desktop icon's): the Files item menu's rows, size
 *     and hints;
 *   - Trash icon (the desktop's Trash): Open, Empty Trash (264 x 80 dp)
 *     from 4 and 40 dp, no divider; Open's hint "Enter".
 * Refresh has no icon (as Show hidden files). The desktop menu is placed
 * as before (ui_menu_place_at, now by its own size); the two icon menus as
 * the Files menus.
 * 1.5 stage 15c (docs/plans/1.5.md, note (17): every area shows a working
 * menu or nothing; rows that cannot work are left out, so each case is its
 * own kind), no header, 264 dp wide unless said, placed as the Files menus:
 *   - Window (a window that can minimise and maximise, not maximised):
 *     Minimise ("Super+Down"), Maximise ("Super+Up") from 4 and 40 dp, a
 *     divider at 80, Close ("Alt+F4") from 85 dp (125 dp);
 *   - Window maximised: Restore (unmaximise icon, "Super+Down"), Minimise,
 *     Close ("Alt+F4") as Window's places (125 dp);
 *   - Window min only (no maximise button): Minimise ("Super+Down") from
 *     4 dp, a divider at 44, Close ("Alt+F4") from 49 dp (89 dp);
 *   - Window close only (no button but close): Close ("Alt+F4") from 4 dp
 *     (44 dp);
 *   - Taskbar button minimised: Restore (restore icon), Maximise, Close
 *     as Window's places, no hints (125 dp); minimised, no maximise
 *     button: Restore, Close from 4 and 49 dp, a divider at 44 (89 dp);
 *   - Taskbar (304 dp): Show the desktop (place_desktop icon, "Super+D"),
 *     Minimise all ("Super+M"), Restore all (restore icon,
 *     "Super+Shift+M") from 4, 40 and 76 dp (116 dp);
 *   - This PC card: Open ("Enter") from 4 dp, a divider at 44, Properties
 *     ("Alt+Enter") from 49 dp (89 dp); This PC space: Refresh ("F5")
 *     from 4 dp (44 dp);
 *   - Location (a sidebar place, a path bar part): Open, a divider at 44,
 *     Properties (89 dp); Location open only: Open (44 dp); Location
 *     properties only: Properties (44 dp); Trash place: Open, Empty Trash
 *     from 4 and 40 dp (80 dp).
 * 1.5 stage 15d (docs/plans/1.5.md, note (17)(c)), 264 dp wide, no header:
 *   - Files item and Desktop item (323 dp): Open, Cut, Copy, Copy as path
 *     (no icon, "Ctrl+Shift+C"), Paste, Rename, Move to Trash, Properties
 *     from 4, 49, 85, 121, 157, 202, 238, 283 dp; dividers at 44, 197, 278;
 *   - This PC card: Open ("Enter"), Copy as path, Properties
 *     ("Alt+Enter") from 4, 40, 85 dp, a divider at 80 (125 dp); Location
 *     (a sidebar place): Open, Copy as path, Properties, the same places;
 *   - Path bar part (a part that jumps): Open, Copy address, Properties
 *     as the card's places (125 dp); Path bar folder shown: Copy address,
 *     a divider at 44, Properties from 49 dp (89 dp);
 *   - Field (a rename field): Cut ("Ctrl+X"), Copy ("Ctrl+C"), Paste
 *     ("Ctrl+V"), Delete ("Delete", no icon) from 4, 40, 76, 112 dp, a
 *     divider at 152, Select all ("Ctrl+A", no icon) from 157 dp (197 dp);
 *   - Console window: Copy ("Ctrl+Shift+C"), Paste ("Ctrl+Shift+V") from
 *     4 and 40 dp, a divider at 80, Select all (no icon) from 85 dp (125
 *     dp);
 *   - Text Viewer: Copy ("Ctrl+C") from 4 dp, a divider at 44, Select all
 *     ("Ctrl+A") from 49 dp (89 dp);
 *   - About window: Copy from 4 dp (44 dp).
 * Copy as path and Copy address leave UI_MENU_F_COPY_PATH, the text rows
 * UI_MENU_E_* in done (ui_menus.h) for the caller.
 * 1.5 stage 15e (docs/plans/1.5.md, note (17)(d)): the M menu becomes the
 * M panel (kind UI_MENU_M), a grid of tiles, `tiles` of them (the apps
 * Files, Console, About and (1.6a S4c-2) Settings first, UI_MENU_APPS, then the pins; at most
 * UI_MENU_TILES_MAX), then Power... (the owner's decision, 2026-12-07:
 * Windows 11's size) It is 640 dp wide and 720 dp tall, or, where 720 dp
 * does not fit, the height of the area above the taskbar less 8 dp above
 * and below (H, in pixels); placed 8 dp from the left and 8 dp above the
 * taskbar. Its header (the M and the wordmark) and its divider at 56 dp as
 * the M menu's; the heading "Pinned" (the bold font, `text`) at 24 dp
 * across, centred down [64, 104) dp; the tiles' grid from 104 dp down to
 * H - 96 dp (ui_menu_panel_area); the page dots' row [H - 96, H - 56) dp;
 * a divider at H - 52 dp; Power... across [W - 152, W - 8) dp (W the
 * width) from H - 44 dp to H - 8 dp (as a row: its icon at 16 dp across,
 * its label at 44 dp), always shown. The tiles, 6 a row, 96 x 88 dp, in
 * pages (the owner's decision, 2026-12-07: as Windows 11 does for pinned
 * apps) of as many whole rows as fit in the grid (ui_menu_panel_fit, at
 * least 1; 3 rows, 18 tiles, at 800 x 600): page p holds tiles p x per
 * page up to the next page's; tile k of the page shown, `page` (from 0),
 * at (24 + 96 (j mod 6), 104 + 88 (j div 6)) dp, j its place on the page;
 * a tile on another page is no row there (no rectangle); no tile is ever
 * shown cut. With more than one page, the page dots: a dot each, 8 dp
 * across, in cells of 16 dp centred across the panel, centred down the
 * dots' row; the page shown's in `accent`, the others' `text.muted`; a
 * press on a dot's cell (16 x 40 dp) shows its page (ui_menu_panel_dot_at).
 * A tile: its 48 dp icon at (24, 8) dp in it (an app's stroke
 * icon in `accent`: Files' open folder, the Console's, About's; a pin's
 * colour icon as Files shows it), its label (cut to fit 88 dp, "..."
 * ending a cut one) centred across, from 62 dp down. The selected tile:
 * its rectangle shrunk by 2 dp filled in `surface.active` (radius 6 dp),
 * its `accent` bar across [28, 68) dp, down [82, 84) dp; with the focus
 * ring, an `accent` frame 2 dp wide of radius 8 dp at the tile's edge.
 * The selected Power...: its rectangle filled in `surface.active` (radius
 * 4 dp), the `accent` bar and the ring as a row's. The keyboard
 * (ui_menu_grid_move): Right and Left the next and the one before (Power...
 * after the last tile, wrapping around), Down the tile 6 on (Power... from
 * the last row, the first tile from Power...), Up the tile 6 back (Power...
 * from the first row, the last tile from Power...); with nothing selected,
 * the first tile. Its row k is tile k, row `tiles` Power...
 * The tiles' menus, 264 dp wide, no header: M app tile: Open ("Enter")
 * from 4 dp (44 dp); M pinned tile: Open ("Enter"), Copy as path from 4
 * and 40 dp, a divider at 80, Unpin from M panel from 85 dp (125 dp).
 * Files item and Desktop item gain row 8, Pin to M panel (1.5 stage 15f: the pin icon), after
 * a divider at 323 dp, from 328 dp (368 dp): its alternative (the `alt`
 * bit 8 set: what is selected is pinned) Unpin from M panel; a row's label
 * and action are its alternative's while its `alt` bit is set.
 * 1.5 stage 15f (docs/plans/1.5.md, note (17)(e)): "Pin to taskbar" (the
 * pin icon, the owner's decision of 2026-12-07, as Pin to M panel now; its
 * alternative "Unpin from taskbar" while its `alt` bit is set: what it is
 * on is pinned; every Unpin row, alternative or not, the crossed pin,
 * unpin, so the flip changes the icon too): Files
 * item and Desktop item row 9 from 364 dp, after Pin to M panel (404 dp);
 * M app tile: Open, a divider at 44, Pin to taskbar from 49 dp (89 dp); M
 * pinned tile: row 3 from 121 dp (161 dp); a minimised window's taskbar
 * button: Taskbar button minimised: Restore, Maximise, Close as before, a
 * divider at 125, Pin to taskbar from 130 dp (170 dp); its no-maximise
 * kind: Restore, a divider at 44, Close from 49, a divider at 89, Pin to
 * taskbar from 94 dp (134 dp). A shown window's taskbar button has its
 * own kinds now (the title bar's window menus have no Pin row): Taskbar
 * button (UI_MENU_TASK_WIN: Minimise, Maximise, Close, then as the
 * minimised one's: 170 dp), Taskbar button maximised (Restore, Minimise,
 * Close, Pin: 170 dp), Taskbar button min only (Minimise, a divider at
 * 44, Close from 49, a divider at 89, Pin from 94 dp: 134 dp), Taskbar
 * button close only (Close, a divider at 44, Pin from 49 dp: 89 dp; a
 * window with no minimise or maximise button, About), with the window
 * menus' hints; a pin's button with no window: Taskbar pin (Open
 * "Enter", a divider at 44, Unpin from taskbar from 49 dp: 89 dp).
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "kernel/display/ui_draw.h"
#include "kernel/display/ui_font.h"

#define UI_MENU_ROWS_MAX 10         /* 1.5 stage 13: 3 -> 7 (the Files item menu); 1.5 stage 15d: 8; 15e: 9; 15f: 10 */
#define UI_MENU_APPS 4              /* 1.5 stage 15e: the M panel's app tiles (Files, Console, About; 1.6a S4c-2: Settings) */
#define UI_MENU_PINS_MAX 32         /* its pins (pins_core.h's PINS_MAX) */
#define UI_MENU_TILES_MAX (UI_MENU_APPS + UI_MENU_PINS_MAX)
#define UI_MENU_COLS 6              /* its tiles a row (the owner's decision, 2026-12-07: Windows 11's) */

enum ui_menu_kind { UI_MENU_M, UI_MENU_DESKTOP, UI_MENU_FILES_ITEM, UI_MENU_FILES_SPACE, UI_MENU_TRASH_ITEM,
                    UI_MENU_TRASH_SPACE,
                    UI_MENU_DESK_ITEM, UI_MENU_DESK_TRASH,      /* 1.5 stage 15b: a desktop icon's, the Trash icon's */
                    /* 1.5 stage 15c (note (17)): the window menus (a title bar, Alt+Space, a taskbar button),
                     * the taskbar's, This PC's, a location's (a sidebar place, a path bar part) */
                    UI_MENU_WIN, UI_MENU_WIN_MAX, UI_MENU_WIN_MIN, UI_MENU_WIN_CLOSE, UI_MENU_TASK_MIN,
                    UI_MENU_TASK_MIN_NOMAX, UI_MENU_TASKBAR, UI_MENU_PC_CARD, UI_MENU_PC_SPACE, UI_MENU_LOC,
                    UI_MENU_LOC_OPEN, UI_MENU_LOC_PROPS, UI_MENU_PLACE_TRASH,
                    /* 1.5 stage 15d (note (17)(c)): the path bar's (a part that jumps, the folder shown), a text
                     * field's, the Console window's, the Text Viewer's, the About window's */
                    UI_MENU_PATH_PART, UI_MENU_PATH_SHOWN, UI_MENU_FIELD, UI_MENU_CONSOLE_WIN, UI_MENU_VIEWER,
                    UI_MENU_ABOUT_WIN,
                    UI_MENU_M_APP, UI_MENU_M_PIN,       /* 1.5 stage 15e: the M panel's tiles' menus */
                    /* 1.5 stage 15f (note (17)(e)): a shown window's taskbar button menus (with the maximise
                     * button, maximised, the minimise button only, the close button only) and a pin's button
                     * with no window */
                    UI_MENU_TASK_WIN, UI_MENU_TASK_WIN_MAX, UI_MENU_TASK_WIN_MIN, UI_MENU_TASK_WIN_CLOSE,
                    UI_MENU_TASK_PIN,
                    /* 1.6 stage 3 (docs/plans/1.6.md C3): the desktop's and Files' empty-space menus with
                     * "Undo <action>", "Redo <action>" or both at the top (each row only while its list is
                     * not empty; with both lists empty the menus are UI_MENU_DESKTOP and
                     * UI_MENU_FILES_SPACE, unchanged) */
                    UI_MENU_DESKTOP_UNDO, UI_MENU_DESKTOP_REDO, UI_MENU_DESKTOP_UNDO_REDO,
                    UI_MENU_FILES_SPACE_UNDO, UI_MENU_FILES_SPACE_REDO, UI_MENU_FILES_SPACE_UNDO_REDO,
                    /* 1.6a R3: the Files header's "..." menu, its rows set by ui_menu_more_set */
                    UI_MENU_FILES_MORE,
                    /* 1.6a D2 (docs/plans/1.6.md R-18): the desktop menu's child menus, View, Sort by and New */
                    UI_MENU_SUB_VIEW, UI_MENU_SUB_SORT, UI_MENU_SUB_NEW,
                    UI_MENU_KINDS };
enum ui_menu_action { UI_MENU_NONE, UI_MENU_ABOUT, UI_MENU_CONSOLE, UI_MENU_POWER,
                      /* 1.5 stage 13: the Files menus' rows (files_app_menu) */
                      UI_MENU_F_OPEN, UI_MENU_F_CUT, UI_MENU_F_COPY, UI_MENU_F_PASTE, UI_MENU_F_RENAME,
                      UI_MENU_F_TRASH, UI_MENU_F_PROPERTIES, UI_MENU_F_NEW_FOLDER, UI_MENU_F_NEW_FILE,
                      UI_MENU_F_HIDDEN, UI_MENU_F_RESTORE, UI_MENU_F_DELETE, UI_MENU_F_RESTORE_ALL,
                      UI_MENU_F_EMPTY,
                      /* 1.5 stage 15b: Refresh (the desktop's and Files' empty-space menus) and the M menu's
                       * Files row (desktop.c opens Files, as Super+E) */
                      UI_MENU_F_REFRESH, UI_MENU_FILES,
                      /* 1.5 stage 15c: the window menus' rows (ui_menus.c acts on the menu's window) and the
                       * taskbar menu's (as Super+D, Super+M and Super+Shift+M) */
                      UI_MENU_W_RESTORE, UI_MENU_W_MINIMISE, UI_MENU_W_MAXIMISE, UI_MENU_W_CLOSE,
                      UI_MENU_W_UNMINIMISE, UI_MENU_T_SHOW_DESKTOP, UI_MENU_T_MIN_ALL, UI_MENU_T_RESTORE_ALL,
                      /* 1.5 stage 15d: Copy as path (and Copy address), for files_app; the text rows (a field's,
                       * the Console's, the Text Viewer's, the About window's), for their owner */
                      UI_MENU_F_COPY_PATH, UI_MENU_E_CUT, UI_MENU_E_COPY, UI_MENU_E_PASTE, UI_MENU_E_DELETE,
                      UI_MENU_E_SELECT_ALL,
                      /* 1.5 stage 15e: Pin to M panel and Unpin from M panel (the item menus' row 8, a pinned
                       * tile's menu), and a pinned tile chosen in the M panel (ui_menus_take_tile) */
                      UI_MENU_PIN, UI_MENU_UNPIN, UI_MENU_M_TILE,
                      /* 1.5 stage 15f: Pin to taskbar and Unpin from taskbar */
                      UI_MENU_TPIN, UI_MENU_TUNPIN,
                      /* 1.6 stage 3: Undo and Redo (files_app_menu) */
                      UI_MENU_F_UNDO, UI_MENU_F_REDO,
                      /* 1.6a R3: the "..." menu's Grid view or List view (the header's View folded) */
                      UI_MENU_F_VIEW,
                      /* 1.6a R4-3: the M panel's All apps (opens the App grid) */
                      UI_MENU_M_ALL,
                      /* 1.6a D2: the rows that open a child menu (ui_menu_child) */
                      UI_MENU_S_VIEW, UI_MENU_S_SORT, UI_MENU_S_NEW,
                      /* 1.6a D2: View's rows (the first three a radio group, then ticks) and Sort by's
                       * (files_app_menu) */
                      UI_MENU_D_LARGE, UI_MENU_D_MEDIUM, UI_MENU_D_SMALL, UI_MENU_D_AUTO, UI_MENU_D_ALIGN,
                      UI_MENU_D_SHOW, UI_MENU_D_SORT_NAME, UI_MENU_D_SORT_SIZE, UI_MENU_D_SORT_TYPE,
                      UI_MENU_D_SORT_DATE,
                      /* 1.6a S4c-2: the Settings tile (desktop.c opens Settings, as Super+I) */
                      UI_MENU_SETTINGS };

/* 1.6a D2 (the owner's GO on D2's pre-code report, 31 Dec 2026): child
 * menus, a part of the toolkit any menu can use: a row whose action has a
 * child (ui_menu_child) opens it (ui_menus.h's rules) and draws the chevron
 * (16 dp, `text.muted`) where a hint would end. One level: no child's row
 * has a child (tests/unit/test_ui_submenu.c checks every kind). A child is
 * a kind as any other, no header, 264 dp wide:
 *   - View (233 dp): Large icons, Medium icons, Small icons ("Ctrl+Shift+2",
 *     "+3", "+4") from 4, 40, 76 dp, a divider at 116, Auto arrange icons,
 *     Align icons to grid, Show desktop icons from 121, 157, 193 dp;
 *   - Sort by (152 dp): Name, Size, Item type, Date modified from 4, 40, 76,
 *     112 dp;
 *   - New (80 dp): Folder, File from 4 and 40 dp.
 * The desktop menu is then 264 x 278 dp: View, Sort by, Refresh, Paste,
 * New, Open Console, About Madire OS from 4, 40, 76, 121, 157, 202, 238 dp,
 * dividers at 116 and 197 (45 dp lower with Undo or Redo: 323 dp; 81 dp with
 * both: 359 dp).
 * A ticked row of a radio group (ui_menu_radio) shows a dot, 8 dp across,
 * in `accent`, centred in its icon's place, instead of the check. */
enum ui_menu_kind ui_menu_child(enum ui_menu_action a);     /* UI_MENU_KINDS: none */
bool ui_menu_radio(enum ui_menu_action a);
/* 1.6a D2: where child menu k opens beside its parent (at `parent`, the
 * parent row at `row`): to the right, its first row level with the row;
 * without room there to the left; without room on both sides at the
 * screen's right edge; moved up to end at the taskbar's top, never past 0. */
struct rect ui_menu_place_child(enum ui_menu_kind k, uint32_t s, int32_t width, int32_t bar_y, struct rect parent,
                                struct rect row);

/* 1.6a R3: a row of the Files header's "..." menu (UI_MENU_FILES_MORE):
 * its label, icon, action and hint (or 0), and a divider above it. */
struct ui_menu_more_row {
    const char *label;
    int icon;
    enum ui_menu_action act;
    const char *hint;
    bool divider;
};

/* 1.6a R3: the "..." menu's rows (n of them, at most UI_MENU_ROWS_MAX, more
 * are left out; at most 4 dividers, a row asking for a fifth is kept without
 * it). Rows are 36 dp apart
 * from 4 dp, a divider 4 dp below the row above it and its row 5 dp below
 * the divider (the fixed menus' rule); 264 dp wide, the last row's bottom
 * + 4 dp tall. The texts must outlive the menu. */
void ui_menu_more_set(const struct ui_menu_more_row *rows, int n);

/* 1.5 stage 15e: an M panel tile as drawn: its label and its icon (an app's
 * stroke icon, drawn in `accent`, or a colour icon). 1.6a R4-3: and its
 * tile's colour (an app's, ui_window.h's UI_TILE_*; 0: a pin, slate), drawn
 * as the taskbar's tiles (ui_wm_tile_paint). */
struct ui_menu_tile {
    const char *label;
    int icon;
    uint32_t tile;
};

/* 1.6a R4-3 (docs/plans/1.6.md R-7; the owner's decisions on R4-3's
 * pre-code report, 26 Dec 2026): the M panel, data-driven, so later styles
 * and options are added as table rows, not new drawing code.
 *   - Its sizes (the owner's Q5'): Small 480 x 560 dp (cells 72 x 76, tiles
 *     40 dp), Medium 560 x 672 (84 x 84, 44; the default) and Large 640 x
 *     680 (96 x 88, 48), each as tall as fits above the taskbar less 8 dp
 *     above and below (ui_mpanel_size_def; the user's choice on R5's
 *     Settings > Taskbar page, a test boot's `mpanel=small|large`).
 *   - Its styles (the owner's addition of 26 Dec 2026): a style is a list
 *     of parts stacked down the panel, each with its height in dp; the one
 *     part of height 0 (the grid) takes what the others leave
 *     (ui_mpanel_style_def, ui_menu_panel_part). R4-3 builds style 1, Grid:
 *     the search field (80: the field 40 dp tall from 24 dp), the heading row
 *     (40: "Pinned", or "Apps" while searching, and "All apps" with its
 *     chevron on the right, 32 dp tall), the grid, the page dots' row (40)
 *     and the footer (64: a divider at its top, the avatar and "user" on the
 *     left, Power... on the right). R5's styles (Grid + list, Profile) and
 *     options (quick folders, user and Power at the top) add parts.
 *   - The panel: radius 18 dp, `surface.window` mixed at the glass strength
 *     over the frosted copy (ui_menu_set_glass; 256, opaque, when it was
 *     not set), a 1 dp `border.panel` edge; centred across the screen
 *     (clamped 8 dp from its sides), 8 dp above the taskbar (the owner's
 *     Q1). No header row (Q8).
 *   - The search field (when search works: ui_menu_panel_search with a
 *     query, not null): `surface.side`, radius 8, a 1 dp `text.muted2`
 *     edge (2 dp `accent` while it has the keyboard focus: the owner's Q7),
 *     the search icon in `text.muted` at 12 dp, the query in `text` or
 *     the placeholder "Search apps" in `text.muted2` from 40 dp.
 *   - Search: app names only (Files, Console, About), a match at the start
 *     of any word, ignoring case, of the whole query; pins never match.
 *     While searching the grid shows the matches in order (the other tiles
 *     have no rectangle); with none, "No apps match" in `text.muted`.
 *   - The tiles: in each cell the tile centred across from 6 dp (radius 12,
 *     as the taskbar's: ui_wm_tile_paint), its label (small, 12/400, cut
 *     with "...") centred from 6 dp below the tile; the selected cell's
 *     plate in `surface.active` (radius 8, inset 2 dp), with the focus ring
 *     2 dp `accent` (radius 10) at its edge.
 *   - Rows: 0 .. tiles - 1 the tiles, `tiles` Power..., tiles + 1 All apps
 *     (UI_MENU_M_ALL); the field has the keyboard focus while `field`. */
enum ui_mpanel_size { UI_MPANEL_SMALL, UI_MPANEL_MEDIUM, UI_MPANEL_LARGE, UI_MPANEL_SIZES };
enum ui_mpanel_style { UI_MPANEL_GRID, UI_MPANEL_STYLES };
enum ui_mpanel_part { UI_MPP_NONE, UI_MPP_SEARCH, UI_MPP_HEADING, UI_MPP_GRID, UI_MPP_DOTS, UI_MPP_FOOTER };
#define UI_MPANEL_PARTS_MAX 6
#define UI_MENU_GRID_TO_FIELD (-2)  /* ui_menu_grid_move: Up from the first row, to the field */
struct ui_mpanel_size_def {
    int16_t w, h, cell_w, cell_h, tile;
};
struct ui_mpanel_style_def {
    uint8_t n;
    uint8_t part[UI_MPANEL_PARTS_MAX];
    int16_t h_dp[UI_MPANEL_PARTS_MAX];
};
const struct ui_mpanel_size_def *ui_mpanel_size_def(int size);
const struct ui_mpanel_style_def *ui_mpanel_style_def(int style);
/* Name `name` matches query q (word starts, ignoring case, the whole q; an
 * empty q matches nothing). */
bool ui_menu_name_matches(const char *name, const char *q);

/* The M button's states (the Design Guide, section 10; desktop_core.h draws them). */
enum ui_m_state { UI_M_NORMAL, UI_M_HOVER, UI_M_PRESSED, UI_M_OPEN };

struct ui_menu {
    enum ui_menu_kind kind;
    uint32_t scale;
    struct rect r;
    int sel;                    /* the selected row, -1 for none */
    bool ring;                  /* the focus ring on the selected row */
    uint16_t greyed, ticked;    /* 1.5 stage 13: row k is bit k (1.5 stage 15e: 16 bits, 9 rows) */
    uint16_t alt;               /* 1.5 stage 15e: row k shows its alternative (Unpin from M panel) */
    uint8_t tiles;              /* 1.5 stage 15e: the M panel's tiles (UI_MENU_APPS when initialised) */
    uint8_t page;               /* 1.5 stage 15e: the M panel's page shown (0 when initialised) */
    /* 1.6 stage 3: the actions the Undo and Redo rows name (undo_core.h's
     * enum undo_action: 1 Move ... 5 Move to Trash; 0 none), for the
     * kinds with those rows (0 when initialised). */
    uint8_t undo_act, redo_act;
    /* 1.6a R4-3: the M panel's size and style (UI_MPANEL_MEDIUM and
     * UI_MPANEL_GRID when initialised), its search query (null: search off,
     * no field; "" none typed), the apps matching it (bit k: app k) and the
     * field's keyboard focus. */
    uint8_t psize, pstyle;
    const char *query;
    uint16_t match;
    bool field;
};

/* 1.6 stage 3: row `row`'s label in a menu of kind k as shown, with the
 * alt bits `alt` and the actions the Undo and Redo rows name: "Undo
 * <action>" ("Undo Move", "Undo Rename", "Undo New Folder", "Undo New
 * File", "Undo Move to Trash"; "Redo ..." the same) for those rows, else
 * ui_menu_label_alt's. ui_menu_row_label: menu m's row as shown. */
const char *ui_menu_label_top(enum ui_menu_kind k, int row, uint16_t alt, uint8_t undo_act, uint8_t redo_act);
const char *ui_menu_row_label(const struct ui_menu *m, int row);
/* 1.6 stage 3: the empty-space menu of base kind k (UI_MENU_DESKTOP or
 * UI_MENU_FILES_SPACE) with an Undo row (undo), a Redo row (redo), both or
 * none (k itself), and the base kind's greyed (or ticked) rows moved down
 * past the rows added; the rows added: *extra. */
enum ui_menu_kind ui_menu_undo_kind(enum ui_menu_kind k, bool undo, bool redo, int *extra);
/* 1.6 stage 3: k is the desktop menu, with or without Undo and Redo rows. */
bool ui_menu_is_desktop(enum ui_menu_kind k);
uint16_t ui_menu_shift_rows(uint16_t bits, int extra);

/* The menu's rows, and each row's label, icon and action. */
int ui_menu_rows(enum ui_menu_kind k);
const char *ui_menu_label(enum ui_menu_kind k, int row);
int ui_menu_icon(enum ui_menu_kind k, int row);
/* 1.5 stage 15f: row `row`'s icon as shown with the alt bits `alt` (its
 * alternative's, the crossed pin, while its bit is set). */
int ui_menu_icon_alt(enum ui_menu_kind k, int row, uint16_t alt);
enum ui_menu_action ui_menu_action(enum ui_menu_kind k, int row);
/* 1.5 stage 13: a row's key hint (null for none). */
const char *ui_menu_hint(enum ui_menu_kind k, int row);
/* 1.5 stage 13: row `row` exists and is not greyed. */
bool ui_menu_row_live(const struct ui_menu *m, int row);
/* 1.5 stage 15e: menu m's rows (the M panel: its tiles and Power...), and
 * row `row`'s label and action as shown (its alternative's while its alt
 * bit is set; an M panel tile's label is the caller's: "" here past the
 * apps); ui_menu_label_alt: the same from a kind and alt bits. */
int ui_menu_count(const struct ui_menu *m);
const char *ui_menu_label_alt(enum ui_menu_kind k, int row, uint16_t alt);
enum ui_menu_action ui_menu_row_action(const struct ui_menu *m, int row);

/* The menu's size at scale s (the M panel: 560 x 672 dp, Medium, since
 * 1.6a R4-3; 640 x 720 before; before it is fitted above the taskbar). */
void ui_menu_size(enum ui_menu_kind k, uint32_t s, int32_t *w, int32_t *h);
/* 1.5 stage 15e: the M panel's size above a taskbar whose top is at bar_y
 * (1.6a R4-3: of size `size`, enum ui_mpanel_size). */
void ui_menu_panel_size(uint32_t s, int size, int32_t bar_y, int32_t *w, int32_t *h);

/* Where the M menu opens, the taskbar's top at bar_y (1.5 stage 15e: the
 * M panel; ui_menu_place_panel the same; 1.6a R4-3: of size `size`,
 * centred across a screen `width` wide, 8 dp above the taskbar). */
struct rect ui_menu_place_m(uint32_t s, int32_t width, int32_t bar_y, int size);
struct rect ui_menu_place_panel(uint32_t s, int32_t width, int32_t bar_y, int size);

/* 1.6a R4-3: part p of the M panel's style (the screen's rectangle; empty
 * if its style has none), the search field's rectangle (empty while search
 * is off) and the All apps button's. */
struct rect ui_menu_panel_part(const struct ui_menu *m, enum ui_mpanel_part p);
struct rect ui_menu_panel_field(const struct ui_menu *m);
/* 1.6a R4-3: the panel's search query from now on (null: search off; the
 * text must outlive the panel): the matches recomputed; while a query is
 * typed the page shown is 0. ui_menu_panel_searching: a query is typed.
 * ui_menu_panel_shown: the tiles the grid shows (the matches while
 * searching, else all); ui_menu_panel_first: the first tile shown (-1). */
void ui_menu_panel_search(struct ui_menu *m, const char *query);
bool ui_menu_panel_searching(const struct ui_menu *m);
int ui_menu_panel_shown(const struct ui_menu *m);
int ui_menu_panel_first(const struct ui_menu *m);
/* 1.6a R4-3: what the M panel is drawn over from now on: the frosted copy
 * (bd, null: the pixels below) at `glass` (256: opaque, the default). */
struct ui_backdrop;
void ui_menu_set_glass(const struct ui_backdrop *bd, int64_t glass);

/* 1.5 stage 15e: the M panel's grid of tiles (the screen's rectangle),
 * the rows a page holds (at least 1), its tiles a page, its pages (at
 * least 1) and the page tile `row` is on (-1 for Power... or no tile). */
struct rect ui_menu_panel_area(const struct ui_menu *m);
int ui_menu_panel_fit(const struct ui_menu *m);
int ui_menu_panel_per_page(const struct ui_menu *m);
int ui_menu_panel_pages(const struct ui_menu *m);
int ui_menu_panel_page_of(const struct ui_menu *m, int row);
/* 1.5 stage 15e: the M panel shows page `page` (clamped to its pages);
 * true if the page changed. */
bool ui_menu_panel_turn(struct ui_menu *m, int page);
/* 1.5 stage 15e: the page whose dot's cell holds (x, y), or -1 (none, or
 * a single page). */
int ui_menu_panel_dot_at(const struct ui_menu *m, int32_t x, int32_t y);

/* 1.5 stage 15e: the M panel's selection after an arrow key (the rules
 * above): dx -1 Left, 1 Right, dy -1 Up, 1 Down. */
int ui_menu_grid_move(const struct ui_menu *m, int dx, int dy);

/* 1.5 stage 15e: tile k of the M panel as drawn without the caller's
 * tiles (an app's; past the apps an empty label and no icon). */
struct ui_menu_tile ui_menu_app_tile(int k);

/* 1.6a R4-3, shared with the App grid (ui_appgrid.h): a search field at fr
 * at scale s as the M panel's (the rules above: its query, null or "" the
 * placeholder; focused: the 2 dp accent edge and the caret), and a tile's
 * label in `text`, centred across t at y, cut with "..." to max pixels. */
void ui_menu_field_draw(const struct ui_canvas *c, uint32_t s, struct rect fr, const char *query, bool focused,
                        const struct ui_fonts *f);
void ui_menu_tile_label(const struct ui_canvas *c, const struct font *font, struct rect t, int32_t y, int32_t max,
                        const char *label);

/* Where the desktop menu opens for the hot spot (x, y) on a screen
 * `width` wide, the taskbar's top at bar_y. */
struct rect ui_menu_place_at(uint32_t s, int32_t width, int32_t bar_y, int32_t x, int32_t y);

/* 1.5 stage 13: the same placement for a menu of kind k (its own size). */
struct rect ui_menu_place_kind(enum ui_menu_kind k, uint32_t s, int32_t width, int32_t bar_y, int32_t x, int32_t y);

/* A menu of kind k at r, no row selected, the ring off, nothing greyed or
 * ticked. */
void ui_menu_init(struct ui_menu *m, enum ui_menu_kind k, uint32_t s, struct rect r);

/* Row `row`'s rectangle (empty for no such row). */
struct rect ui_menu_row_rect(const struct ui_menu *m, int row);

/* The row at (x, y), or -1. */
int ui_menu_row_at(const struct ui_menu *m, int32_t x, int32_t y);

/* The row the keyboard selects from the selection now: dir > 0 Down,
 * else Up (the rules above; 1.5 stage 13: greyed rows skipped, -1 if every
 * row is greyed). */
int ui_menu_next(const struct ui_menu *m, int dir);

/* The 16-bit entries the M menu's wordmark needs at scale s on a screen of
 * width x height. */
size_t ui_menu_scratch(uint32_t s, uint32_t width, uint32_t height);

/* Draws the menu (the rules above) with fonts f; the wordmark's coverage
 * in scratch. False if the wordmark was not drawn whole (scratch too small). */
bool ui_menu_draw(const struct ui_canvas *c, const struct ui_menu *m, const struct ui_fonts *f, uint16_t *scratch,
                  size_t entries);
/* 1.5 stage 15e: the same, the M panel's tiles from `tiles` (m->tiles of
 * them; null: ui_menu_app_tile's); ui_menu_draw calls it with null. */
bool ui_menu_draw_tiles(const struct ui_canvas *c, const struct ui_menu *m, const struct ui_fonts *f,
                        uint16_t *scratch, size_t entries, const struct ui_menu_tile *tiles);

#endif
