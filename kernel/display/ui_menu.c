/*
 * Menus (1.3 stage 5); see ui_menu.h.
 */
#include "kernel/display/ui_menu.h"
#include "kernel/display/ui_icon.h"
#include "kernel/display/ui_rect.h"
#include "kernel/display/ui_theme.h"
#include "kernel/display/ui_trace.h"
#include "kernel/display/wallpaper_core.h"

#define FB 8
#define MENU_ROW_DP  36
#define MENU_TRACK   6                  /* the wordmark's tracking in units */
#define MENU_HEAVY   6                  /* "MADIRE" heavier than " OS" */

struct menu_def {
    int32_t w_dp, h_dp;
    bool header;
    int rows, dividers;
    int32_t row_dp[UI_MENU_ROWS_MAX];
    int32_t div_dp[4];                      /* 1.5 stage 15e: 4 (the Pin row's divider) */
    const char *label[UI_MENU_ROWS_MAX];
    int icon[UI_MENU_ROWS_MAX];
    enum ui_menu_action act[UI_MENU_ROWS_MAX];
    const char *hint[UI_MENU_ROWS_MAX];     /* 1.5 stage 13 */
};

static const struct menu_def menu_defs[UI_MENU_KINDS] = {
    /* 1.5 stage 15e (note (17)(d)): the M panel (its geometry below: panel_*); its apps and Power... */
    { 640, 720, true, 4, 0, { 0 }, { 0 }, { "Files", "Console", "About", "Power..." },
      { UI_ICON_OPEN, UI_ICON_CONSOLE, UI_ICON_ABOUT, UI_ICON_POWER },
      { UI_MENU_FILES, UI_MENU_CONSOLE, UI_MENU_ABOUT, UI_MENU_POWER }, { 0 } },
    /* 1.5 stage 15b (C6b, C7; the owner's S15 rows): the desktop menu with the Files features. */
    { 264, 242, false, 6, 2, { 4, 40, 85, 121, 166, 202 }, { 80, 161 },
      { "New Folder", "New File", "Paste", "Refresh", "Open Console", "About Madire OS" },
      { UI_ICON_NEW_FOLDER, UI_ICON_NEW_FILE, UI_ICON_PASTE, UI_ICON_NONE, UI_ICON_CONSOLE, UI_ICON_ABOUT },
      { UI_MENU_F_NEW_FOLDER, UI_MENU_F_NEW_FILE, UI_MENU_F_PASTE, UI_MENU_F_REFRESH, UI_MENU_CONSOLE, UI_MENU_ABOUT },
      { 0, 0, "Ctrl+V", "F5", 0, 0 } },
    /* 1.5 stage 13 (note (13)): the Files menus; 1.5 stage 15d (note (17)(c)): Copy as path; 1.5 stage 15e
     * (note (17)(d)): Pin to M panel; 1.5 stage 15f (note (17)(e)): Pin to taskbar. */
    { 264, 404, false, 10, 4, { 4, 49, 85, 121, 157, 202, 238, 283, 328, 364 }, { 44, 197, 278, 323 },
      { "Open", "Cut", "Copy", "Copy as path", "Paste", "Rename", "Move to Trash", "Properties", "Pin to M panel",
        "Pin to taskbar" },
      { UI_ICON_OPEN, UI_ICON_CUT, UI_ICON_COPY, UI_ICON_NONE, UI_ICON_PASTE, UI_ICON_RENAME, UI_ICON_PLACE_TRASH,
        UI_ICON_ABOUT, UI_ICON_PIN, UI_ICON_PIN },
      { UI_MENU_F_OPEN, UI_MENU_F_CUT, UI_MENU_F_COPY, UI_MENU_F_COPY_PATH, UI_MENU_F_PASTE, UI_MENU_F_RENAME,
        UI_MENU_F_TRASH, UI_MENU_F_PROPERTIES, UI_MENU_PIN, UI_MENU_TPIN },
      { "Enter", "Ctrl+X", "Ctrl+C", "Ctrl+Shift+C", "Ctrl+V", "F2", "Delete", "Alt+Enter" } },
    /* 1.5 stage 15b: Refresh (F5) before Show hidden files. */
    { 264, 206, false, 5, 2, { 4, 40, 85, 121, 166 }, { 80, 161 },
      { "New Folder", "New File", "Paste", "Refresh", "Show hidden files" },
      { UI_ICON_NEW_FOLDER, UI_ICON_NEW_FILE, UI_ICON_PASTE, UI_ICON_NONE, UI_ICON_NONE },
      { UI_MENU_F_NEW_FOLDER, UI_MENU_F_NEW_FILE, UI_MENU_F_PASTE, UI_MENU_F_REFRESH, UI_MENU_F_HIDDEN },
      { 0, 0, "Ctrl+V", "F5", 0 } },
    { 264, 134, false, 3, 2, { 4, 49, 94 }, { 44, 89 }, { "Restore", "Delete permanently", "Properties" },
      { UI_ICON_RESTORE, UI_ICON_PLACE_TRASH, UI_ICON_ABOUT },
      { UI_MENU_F_RESTORE, UI_MENU_F_DELETE, UI_MENU_F_PROPERTIES }, { 0, "Delete", "Alt+Enter" } },
    { 264, 125, false, 3, 1, { 4, 40, 85 }, { 80 }, { "Restore all", "Empty Trash", "Show hidden files" },
      { UI_ICON_RESTORE, UI_ICON_PLACE_TRASH, UI_ICON_NONE },
      { UI_MENU_F_RESTORE_ALL, UI_MENU_F_EMPTY, UI_MENU_F_HIDDEN }, { 0 } },
    /* 1.5 stage 15b: a desktop icon's menu (the Files item menu's rows; 1.5 stage 15d: with Copy as path; 1.5
     * stage 15e: Pin to M panel) and the Trash icon's. */
    { 264, 404, false, 10, 4, { 4, 49, 85, 121, 157, 202, 238, 283, 328, 364 }, { 44, 197, 278, 323 },
      { "Open", "Cut", "Copy", "Copy as path", "Paste", "Rename", "Move to Trash", "Properties", "Pin to M panel",
        "Pin to taskbar" },
      { UI_ICON_OPEN, UI_ICON_CUT, UI_ICON_COPY, UI_ICON_NONE, UI_ICON_PASTE, UI_ICON_RENAME, UI_ICON_PLACE_TRASH,
        UI_ICON_ABOUT, UI_ICON_PIN, UI_ICON_PIN },
      { UI_MENU_F_OPEN, UI_MENU_F_CUT, UI_MENU_F_COPY, UI_MENU_F_COPY_PATH, UI_MENU_F_PASTE, UI_MENU_F_RENAME,
        UI_MENU_F_TRASH, UI_MENU_F_PROPERTIES, UI_MENU_PIN, UI_MENU_TPIN },
      { "Enter", "Ctrl+X", "Ctrl+C", "Ctrl+Shift+C", "Ctrl+V", "F2", "Delete", "Alt+Enter" } },
    { 264, 80, false, 2, 0, { 4, 40 }, { 0 }, { "Open", "Empty Trash" }, { UI_ICON_OPEN, UI_ICON_PLACE_TRASH },
      { UI_MENU_F_OPEN, UI_MENU_F_EMPTY }, { "Enter", 0 } },
    /* 1.5 stage 15c (note (17)): the window menus. */
    { 264, 125, false, 3, 1, { 4, 40, 85 }, { 80 }, { "Minimise", "Maximise", "Close" },
      { UI_ICON_MINIMISE, UI_ICON_MAXIMISE, UI_ICON_CLOSE },
      { UI_MENU_W_MINIMISE, UI_MENU_W_MAXIMISE, UI_MENU_W_CLOSE },
      { "Super+Down", "Super+Up", "Alt+F4" } },
    { 264, 125, false, 3, 1, { 4, 40, 85 }, { 80 }, { "Restore", "Minimise", "Close" },
      { UI_ICON_UNMAXIMISE, UI_ICON_MINIMISE, UI_ICON_CLOSE },
      { UI_MENU_W_RESTORE, UI_MENU_W_MINIMISE, UI_MENU_W_CLOSE },
      { "Super+Down", 0, "Alt+F4" } },
    { 264, 89, false, 2, 1, { 4, 49 }, { 44 }, { "Minimise", "Close" }, { UI_ICON_MINIMISE, UI_ICON_CLOSE },
      { UI_MENU_W_MINIMISE, UI_MENU_W_CLOSE }, { "Super+Down", "Alt+F4" } },
    { 264, 44, false, 1, 0, { 4 }, { 0 }, { "Close" }, { UI_ICON_CLOSE }, { UI_MENU_W_CLOSE }, { "Alt+F4" } },
    /* 1.5 stage 15f: a minimised window's taskbar button menus gain Pin to taskbar after a divider. */
    { 264, 170, false, 4, 2, { 4, 40, 85, 130 }, { 80, 125 }, { "Restore", "Maximise", "Close", "Pin to taskbar" },
      { UI_ICON_RESTORE, UI_ICON_MAXIMISE, UI_ICON_CLOSE, UI_ICON_PIN },
      { UI_MENU_W_UNMINIMISE, UI_MENU_W_MAXIMISE, UI_MENU_W_CLOSE, UI_MENU_TPIN },
      { 0 } },
    { 264, 134, false, 3, 2, { 4, 49, 94 }, { 44, 89 }, { "Restore", "Close", "Pin to taskbar" },
      { UI_ICON_RESTORE, UI_ICON_CLOSE, UI_ICON_PIN },
      { UI_MENU_W_UNMINIMISE, UI_MENU_W_CLOSE, UI_MENU_TPIN }, { 0 } },
    /* The taskbar's own menu. */
    { 304, 116, false, 3, 0, { 4, 40, 76 }, { 0 }, { "Show the desktop", "Minimise all", "Restore all" },
      { UI_ICON_PLACE_DESKTOP, UI_ICON_MINIMISE, UI_ICON_RESTORE },
      { UI_MENU_T_SHOW_DESKTOP, UI_MENU_T_MIN_ALL, UI_MENU_T_RESTORE_ALL }, { "Super+D", "Super+M", "Super+Shift+M" } },
    /* This PC: a card (1.5 stage 15d: Copy as path, its mount point), the empty space. */
    { 264, 125, false, 3, 1, { 4, 40, 85 }, { 80 }, { "Open", "Copy as path", "Properties" },
      { UI_ICON_OPEN, UI_ICON_NONE, UI_ICON_ABOUT },
      { UI_MENU_F_OPEN, UI_MENU_F_COPY_PATH, UI_MENU_F_PROPERTIES }, { "Enter", 0, "Alt+Enter" } },
    { 264, 44, false, 1, 0, { 4 }, { 0 }, { "Refresh" }, { UI_ICON_NONE }, { UI_MENU_F_REFRESH }, { "F5" } },
    /* A location: a sidebar place (1.5 stage 15d: with Copy as path; the path bar's have their own kinds). */
    { 264, 125, false, 3, 1, { 4, 40, 85 }, { 80 }, { "Open", "Copy as path", "Properties" },
      { UI_ICON_OPEN, UI_ICON_NONE, UI_ICON_ABOUT },
      { UI_MENU_F_OPEN, UI_MENU_F_COPY_PATH, UI_MENU_F_PROPERTIES }, { 0 } },
    { 264, 44, false, 1, 0, { 4 }, { 0 }, { "Open" }, { UI_ICON_OPEN }, { UI_MENU_F_OPEN }, { 0 } },
    { 264, 44, false, 1, 0, { 4 }, { 0 }, { "Properties" }, { UI_ICON_ABOUT }, { UI_MENU_F_PROPERTIES }, { 0 } },
    { 264, 80, false, 2, 0, { 4, 40 }, { 0 }, { "Open", "Empty Trash" }, { UI_ICON_OPEN, UI_ICON_PLACE_TRASH },
      { UI_MENU_F_OPEN, UI_MENU_F_EMPTY }, { 0 } },
    /* 1.5 stage 15d (note (17)(c)): the path bar's menus (Copy address: the part pressed). */
    { 264, 125, false, 3, 1, { 4, 40, 85 }, { 80 }, { "Open", "Copy address", "Properties" },
      { UI_ICON_OPEN, UI_ICON_NONE, UI_ICON_ABOUT },
      { UI_MENU_F_OPEN, UI_MENU_F_COPY_PATH, UI_MENU_F_PROPERTIES }, { 0 } },
    { 264, 89, false, 2, 1, { 4, 49 }, { 44 }, { "Copy address", "Properties" }, { UI_ICON_NONE, UI_ICON_ABOUT },
      { UI_MENU_F_COPY_PATH, UI_MENU_F_PROPERTIES }, { 0 } },
    /* The text field's, the Console window's, the Text Viewer's, the About window's. */
    { 264, 197, false, 5, 1, { 4, 40, 76, 112, 157 }, { 152 }, { "Cut", "Copy", "Paste", "Delete", "Select all" },
      { UI_ICON_CUT, UI_ICON_COPY, UI_ICON_PASTE, UI_ICON_NONE, UI_ICON_NONE },
      { UI_MENU_E_CUT, UI_MENU_E_COPY, UI_MENU_E_PASTE, UI_MENU_E_DELETE, UI_MENU_E_SELECT_ALL },
      { "Ctrl+X", "Ctrl+C", "Ctrl+V", "Delete", "Ctrl+A" } },
    { 264, 125, false, 3, 1, { 4, 40, 85 }, { 80 }, { "Copy", "Paste", "Select all" },
      { UI_ICON_COPY, UI_ICON_PASTE, UI_ICON_NONE },
      { UI_MENU_E_COPY, UI_MENU_E_PASTE, UI_MENU_E_SELECT_ALL }, { "Ctrl+Shift+C", "Ctrl+Shift+V", 0 } },
    { 264, 89, false, 2, 1, { 4, 49 }, { 44 }, { "Copy", "Select all" }, { UI_ICON_COPY, UI_ICON_NONE },
      { UI_MENU_E_COPY, UI_MENU_E_SELECT_ALL }, { "Ctrl+C", "Ctrl+A" } },
    { 264, 44, false, 1, 0, { 4 }, { 0 }, { "Copy" }, { UI_ICON_COPY }, { UI_MENU_E_COPY }, { 0 } },
    /* 1.5 stage 15e (note (17)(d)): an M panel app tile's, a pinned tile's. */
    /* 1.5 stage 15f (note (17)(e)): both gain Pin to taskbar. */
    { 264, 89, false, 2, 1, { 4, 49 }, { 44 }, { "Open", "Pin to taskbar" }, { UI_ICON_OPEN, UI_ICON_PIN },
      { UI_MENU_F_OPEN, UI_MENU_TPIN }, { "Enter", 0 } },
    { 264, 161, false, 4, 1, { 4, 40, 85, 121 }, { 80 },
      { "Open", "Copy as path", "Unpin from M panel", "Pin to taskbar" },
      { UI_ICON_OPEN, UI_ICON_NONE, UI_ICON_UNPIN, UI_ICON_PIN },
      { UI_MENU_F_OPEN, UI_MENU_F_COPY_PATH, UI_MENU_UNPIN, UI_MENU_TPIN }, { "Enter", 0, 0, 0 } },
    /* 1.5 stage 15f (note (17)(e)): a shown window's taskbar button menus (the window menus' rows, then Pin
     * to taskbar after a divider), and a pin's button with no window. */
    { 264, 170, false, 4, 2, { 4, 40, 85, 130 }, { 80, 125 }, { "Minimise", "Maximise", "Close", "Pin to taskbar" },
      { UI_ICON_MINIMISE, UI_ICON_MAXIMISE, UI_ICON_CLOSE, UI_ICON_PIN },
      { UI_MENU_W_MINIMISE, UI_MENU_W_MAXIMISE, UI_MENU_W_CLOSE, UI_MENU_TPIN },
      { "Super+Down", "Super+Up", "Alt+F4", 0 } },
    { 264, 170, false, 4, 2, { 4, 40, 85, 130 }, { 80, 125 }, { "Restore", "Minimise", "Close", "Pin to taskbar" },
      { UI_ICON_UNMAXIMISE, UI_ICON_MINIMISE, UI_ICON_CLOSE, UI_ICON_PIN },
      { UI_MENU_W_RESTORE, UI_MENU_W_MINIMISE, UI_MENU_W_CLOSE, UI_MENU_TPIN },
      { "Super+Down", 0, "Alt+F4", 0 } },
    { 264, 134, false, 3, 2, { 4, 49, 94 }, { 44, 89 }, { "Minimise", "Close", "Pin to taskbar" },
      { UI_ICON_MINIMISE, UI_ICON_CLOSE, UI_ICON_PIN }, { UI_MENU_W_MINIMISE, UI_MENU_W_CLOSE, UI_MENU_TPIN },
      { "Super+Down", "Alt+F4", 0 } },
    { 264, 89, false, 2, 1, { 4, 49 }, { 44 }, { "Close", "Pin to taskbar" }, { UI_ICON_CLOSE, UI_ICON_PIN },
      { UI_MENU_W_CLOSE, UI_MENU_TPIN }, { "Alt+F4", 0 } },
    { 264, 89, false, 2, 1, { 4, 49 }, { 44 }, { "Open", "Unpin from taskbar" }, { UI_ICON_OPEN, UI_ICON_UNPIN },
      { UI_MENU_F_OPEN, UI_MENU_TUNPIN }, { "Enter", 0 } },
    /* 1.6 stage 3 (docs/plans/1.6.md C3): the desktop menu and Files' empty-space menu with Undo, Redo or both
     * at the top (each row 36 dp, then a divider 4 dp below it and the menu's own rows 5 dp below that: the
     * rows and dividers of UI_MENU_DESKTOP and UI_MENU_FILES_SPACE 45 dp lower for one row, 81 dp for two;
     * the labels are the menu's undo_act and redo_act: ui_menu_label_top). */
    { 264, 287, false, 7, 3, { 4, 49, 85, 130, 166, 211, 247 }, { 44, 125, 206 },
      { "Undo", "New Folder", "New File", "Paste", "Refresh", "Open Console", "About Madire OS" },
      { UI_ICON_NONE, UI_ICON_NEW_FOLDER, UI_ICON_NEW_FILE, UI_ICON_PASTE, UI_ICON_NONE, UI_ICON_CONSOLE,
        UI_ICON_ABOUT },
      { UI_MENU_F_UNDO, UI_MENU_F_NEW_FOLDER, UI_MENU_F_NEW_FILE, UI_MENU_F_PASTE, UI_MENU_F_REFRESH, UI_MENU_CONSOLE,
        UI_MENU_ABOUT },
      { "Ctrl+Z", 0, 0, "Ctrl+V", "F5", 0, 0 } },
    { 264, 287, false, 7, 3, { 4, 49, 85, 130, 166, 211, 247 }, { 44, 125, 206 },
      { "Redo", "New Folder", "New File", "Paste", "Refresh", "Open Console", "About Madire OS" },
      { UI_ICON_NONE, UI_ICON_NEW_FOLDER, UI_ICON_NEW_FILE, UI_ICON_PASTE, UI_ICON_NONE, UI_ICON_CONSOLE,
        UI_ICON_ABOUT },
      { UI_MENU_F_REDO, UI_MENU_F_NEW_FOLDER, UI_MENU_F_NEW_FILE, UI_MENU_F_PASTE, UI_MENU_F_REFRESH, UI_MENU_CONSOLE,
        UI_MENU_ABOUT },
      { "Ctrl+Y", 0, 0, "Ctrl+V", "F5", 0, 0 } },
    { 264, 323, false, 8, 3, { 4, 40, 85, 121, 166, 202, 247, 283 }, { 80, 161, 242 },
      { "Undo", "Redo", "New Folder", "New File", "Paste", "Refresh", "Open Console", "About Madire OS" },
      { UI_ICON_NONE, UI_ICON_NONE, UI_ICON_NEW_FOLDER, UI_ICON_NEW_FILE, UI_ICON_PASTE, UI_ICON_NONE,
        UI_ICON_CONSOLE, UI_ICON_ABOUT },
      { UI_MENU_F_UNDO, UI_MENU_F_REDO, UI_MENU_F_NEW_FOLDER, UI_MENU_F_NEW_FILE, UI_MENU_F_PASTE, UI_MENU_F_REFRESH,
        UI_MENU_CONSOLE, UI_MENU_ABOUT },
      { "Ctrl+Z", "Ctrl+Y", 0, 0, "Ctrl+V", "F5", 0, 0 } },
    { 264, 251, false, 6, 3, { 4, 49, 85, 130, 166, 211 }, { 44, 125, 206 },
      { "Undo", "New Folder", "New File", "Paste", "Refresh", "Show hidden files" },
      { UI_ICON_NONE, UI_ICON_NEW_FOLDER, UI_ICON_NEW_FILE, UI_ICON_PASTE, UI_ICON_NONE, UI_ICON_NONE },
      { UI_MENU_F_UNDO, UI_MENU_F_NEW_FOLDER, UI_MENU_F_NEW_FILE, UI_MENU_F_PASTE, UI_MENU_F_REFRESH,
        UI_MENU_F_HIDDEN },
      { "Ctrl+Z", 0, 0, "Ctrl+V", "F5", 0 } },
    { 264, 251, false, 6, 3, { 4, 49, 85, 130, 166, 211 }, { 44, 125, 206 },
      { "Redo", "New Folder", "New File", "Paste", "Refresh", "Show hidden files" },
      { UI_ICON_NONE, UI_ICON_NEW_FOLDER, UI_ICON_NEW_FILE, UI_ICON_PASTE, UI_ICON_NONE, UI_ICON_NONE },
      { UI_MENU_F_REDO, UI_MENU_F_NEW_FOLDER, UI_MENU_F_NEW_FILE, UI_MENU_F_PASTE, UI_MENU_F_REFRESH,
        UI_MENU_F_HIDDEN },
      { "Ctrl+Y", 0, 0, "Ctrl+V", "F5", 0 } },
    { 264, 287, false, 7, 3, { 4, 40, 85, 121, 166, 202, 247 }, { 80, 161, 242 },
      { "Undo", "Redo", "New Folder", "New File", "Paste", "Refresh", "Show hidden files" },
      { UI_ICON_NONE, UI_ICON_NONE, UI_ICON_NEW_FOLDER, UI_ICON_NEW_FILE, UI_ICON_PASTE, UI_ICON_NONE,
        UI_ICON_NONE },
      { UI_MENU_F_UNDO, UI_MENU_F_REDO, UI_MENU_F_NEW_FOLDER, UI_MENU_F_NEW_FILE, UI_MENU_F_PASTE, UI_MENU_F_REFRESH,
        UI_MENU_F_HIDDEN },
      { "Ctrl+Z", "Ctrl+Y", 0, 0, "Ctrl+V", "F5", 0 } },
    /* 1.6a R3: the Files header's "..." menu: its rows are menu_more's (ui_menu_more_set) */
    { 264, 8, false, 0, 0, { 0 }, { 0 }, { 0 }, { 0 }, { 0 }, { 0 } },
};

/* 1.6a R3: the "..." menu as last set (menu_def returns it for its kind). */
static struct menu_def menu_more = { 264, 8, false, 0, 0, { 0 }, { 0 }, { 0 }, { 0 }, { 0 }, { 0 } };

void ui_menu_more_set(const struct ui_menu_more_row *rows, int n)
{
    struct menu_def d = { 264, 8, false, 0, 0, { 0 }, { 0 }, { 0 }, { 0 }, { 0 }, { 0 } };
    int32_t y = 4;
    for (int i = 0; i < n && d.rows < UI_MENU_ROWS_MAX; i++) {
        if (rows[i].divider && d.rows > 0 && d.dividers < 4) {     /* past four: the row, no divider */
            d.div_dp[d.dividers++] = y + 4;
            y += 9;
        }
        d.row_dp[d.rows] = y;
        d.label[d.rows] = rows[i].label;
        d.icon[d.rows] = rows[i].icon;
        d.act[d.rows] = rows[i].act;
        d.hint[d.rows] = rows[i].hint;
        d.rows++;
        y += MENU_ROW_DP;
    }
    d.h_dp = y + 4;
    menu_more = d;
}

/* 1.6 stage 3: the Undo and Redo rows' labels, by action (undo_core.h's
 * enum undo_action, 1 to 5). */
static const char *const menu_undo_labels[2][6] = {
    { "Undo", "Undo Move", "Undo Rename", "Undo New Folder", "Undo New File", "Undo Move to Trash" },
    { "Redo", "Redo Move", "Redo Rename", "Redo New Folder", "Redo New File", "Redo Move to Trash" },
};

/* 1.5 stage 15e: the rows with an alternative (shown while the menu's alt bit is set). */
static const struct {
    enum ui_menu_kind kind;
    int row;
    const char *label;
    enum ui_menu_action act;
    int icon;                           /* 1.5 stage 15f: the crossed pin (the owner's decision, 2026-12-07) */
} menu_alts[] = {
    { UI_MENU_FILES_ITEM, 8, "Unpin from M panel", UI_MENU_UNPIN, UI_ICON_UNPIN },
    { UI_MENU_DESK_ITEM, 8, "Unpin from M panel", UI_MENU_UNPIN, UI_ICON_UNPIN },
    /* 1.5 stage 15f: Pin to taskbar's alternative (what it is on is pinned) */
    { UI_MENU_FILES_ITEM, 9, "Unpin from taskbar", UI_MENU_TUNPIN, UI_ICON_UNPIN },
    { UI_MENU_DESK_ITEM, 9, "Unpin from taskbar", UI_MENU_TUNPIN, UI_ICON_UNPIN },
    { UI_MENU_M_APP, 1, "Unpin from taskbar", UI_MENU_TUNPIN, UI_ICON_UNPIN },
    { UI_MENU_M_PIN, 3, "Unpin from taskbar", UI_MENU_TUNPIN, UI_ICON_UNPIN },
    { UI_MENU_TASK_MIN, 3, "Unpin from taskbar", UI_MENU_TUNPIN, UI_ICON_UNPIN },
    { UI_MENU_TASK_MIN_NOMAX, 2, "Unpin from taskbar", UI_MENU_TUNPIN, UI_ICON_UNPIN },
    { UI_MENU_TASK_WIN, 3, "Unpin from taskbar", UI_MENU_TUNPIN, UI_ICON_UNPIN },
    { UI_MENU_TASK_WIN_MAX, 3, "Unpin from taskbar", UI_MENU_TUNPIN, UI_ICON_UNPIN },
    { UI_MENU_TASK_WIN_MIN, 2, "Unpin from taskbar", UI_MENU_TUNPIN, UI_ICON_UNPIN },
    { UI_MENU_TASK_WIN_CLOSE, 1, "Unpin from taskbar", UI_MENU_TUNPIN, UI_ICON_UNPIN },
};

/* The M panel's geometry (dp; ui_menu.h; the owner's decision, 2026-12-07: Windows 11's size). */
#define PANEL_W       640
#define PANEL_H       720
#define PANEL_GRID_X  24
#define PANEL_HEAD_Y  64            /* the heading "Pinned", 40 dp tall */
#define PANEL_GRID_Y  104           /* the tiles' grid */
#define PANEL_TILE_W  96
#define PANEL_TILE_H  88
#define PANEL_FOOT    96            /* the grid ends this far above the bottom: the page dots' row below it */
#define PANEL_DOTS    40            /* the page dots' row */
#define PANEL_ICON    48
#define PANEL_POWER_W 144
#define PANEL_HEADING "Pinned"

static const char *const panel_app_labels[UI_MENU_APPS] = { "Files", "Console", "About" };
static const int panel_app_icons[UI_MENU_APPS] = { UI_ICON_OPEN, UI_ICON_CONSOLE, UI_ICON_ABOUT };

static const struct menu_def *menu_def(enum ui_menu_kind k)
{
    if (k == UI_MENU_FILES_MORE)
        return &menu_more;              /* 1.6a R3 */
    return &menu_defs[(uint32_t)k < UI_MENU_KINDS ? (uint32_t)k : 0u];
}

const char *ui_menu_hint(enum ui_menu_kind k, int row)
{
    const struct menu_def *d = menu_def(k);
    return row >= 0 && row < d->rows ? d->hint[row] : 0;
}

int ui_menu_count(const struct ui_menu *m)
{
    return m->kind == UI_MENU_M ? (int)m->tiles + 1 : menu_def(m->kind)->rows;
}

bool ui_menu_row_live(const struct ui_menu *m, int row)
{
    if (row < 0 || row >= ui_menu_count(m))
        return false;
    /* 1.5 stage 15e: the M panel's rows (up to 36) are never greyed; the
     * other menus' (at most UI_MENU_ROWS_MAX) are bits of greyed. */
    return m->kind == UI_MENU_M || (row < 16 && !(m->greyed & (1u << row)));
}

/* 1.5 stage 15e: row `row`'s alternative in kind k (its index in menu_alts), or -1. */
static int menu_alt(enum ui_menu_kind k, int row, uint16_t alt)
{
    if (row < 0 || row >= 16 || !(alt & (1u << row)))
        return -1;
    for (uint32_t i = 0; i < sizeof(menu_alts) / sizeof(menu_alts[0]); i++)
        if (menu_alts[i].kind == k && menu_alts[i].row == row)
            return (int)i;
    return -1;
}

const char *ui_menu_label_alt(enum ui_menu_kind k, int row, uint16_t alt)
{
    int a = menu_alt(k, row, alt);
    return a >= 0 ? menu_alts[a].label : ui_menu_label(k, row);
}

/* 1.6 stage 3: the Undo and Redo rows' labels (ui_menu.h). */
const char *ui_menu_label_top(enum ui_menu_kind k, int row, uint16_t alt, uint8_t undo_act, uint8_t redo_act)
{
    enum ui_menu_action act = ui_menu_action(k, row);
    if (act == UI_MENU_F_UNDO || act == UI_MENU_F_REDO) {
        uint8_t a = act == UI_MENU_F_UNDO ? undo_act : redo_act;
        return menu_undo_labels[act == UI_MENU_F_REDO][a <= 5u ? a : 0u];
    }
    return ui_menu_label_alt(k, row, alt);
}

const char *ui_menu_row_label(const struct ui_menu *m, int row)
{
    return ui_menu_label_top(m->kind, row, m->alt, m->undo_act, m->redo_act);
}

enum ui_menu_kind ui_menu_undo_kind(enum ui_menu_kind k, bool undo, bool redo, int *extra)
{
    *extra = (undo ? 1 : 0) + (redo ? 1 : 0);
    if (*extra == 0 || (k != UI_MENU_DESKTOP && k != UI_MENU_FILES_SPACE)) {
        *extra = 0;
        return k;
    }
    bool desk = k == UI_MENU_DESKTOP;
    if (undo && redo)
        return desk ? UI_MENU_DESKTOP_UNDO_REDO : UI_MENU_FILES_SPACE_UNDO_REDO;
    if (undo)
        return desk ? UI_MENU_DESKTOP_UNDO : UI_MENU_FILES_SPACE_UNDO;
    return desk ? UI_MENU_DESKTOP_REDO : UI_MENU_FILES_SPACE_REDO;
}

bool ui_menu_is_desktop(enum ui_menu_kind k)
{
    return k == UI_MENU_DESKTOP || k == UI_MENU_DESKTOP_UNDO || k == UI_MENU_DESKTOP_REDO ||
           k == UI_MENU_DESKTOP_UNDO_REDO;
}

uint16_t ui_menu_shift_rows(uint16_t bits, int extra)
{
    return extra > 0 ? (uint16_t)(bits << extra) : bits;
}

/* The M panel's row `row` as the kind's table has it: the apps, then
 * Power... at row `tiles` (the pins' rows have no label or action here). */
static int panel_def_row(const struct ui_menu *m, int row)
{
    if (row >= 0 && row < UI_MENU_APPS)
        return row;
    return row == (int)m->tiles ? UI_MENU_APPS : -1;
}

enum ui_menu_action ui_menu_row_action(const struct ui_menu *m, int row)
{
    if (m->kind == UI_MENU_M) {
        int d = panel_def_row(m, row);
        if (d >= 0)
            return ui_menu_action(UI_MENU_M, d);
        return row >= UI_MENU_APPS && row < (int)m->tiles ? UI_MENU_M_TILE : UI_MENU_NONE;
    }
    int a = menu_alt(m->kind, row, m->alt);
    return a >= 0 ? menu_alts[a].act : ui_menu_action(m->kind, row);
}

struct ui_menu_tile ui_menu_app_tile(int k)
{
    if (k >= 0 && k < UI_MENU_APPS)
        return (struct ui_menu_tile){ panel_app_labels[k], panel_app_icons[k] };
    return (struct ui_menu_tile){ "", UI_ICON_NONE };
}

void ui_menu_panel_size(uint32_t s, int32_t bar_y, int32_t *w, int32_t *h)
{
    int32_t most = bar_y - 2 * ui_px(8, s);
    *w = ui_px(PANEL_W, s);
    *h = ui_px(PANEL_H, s) < most ? ui_px(PANEL_H, s) : most;
}

struct rect ui_menu_place_panel(uint32_t s, int32_t bar_y)
{
    int32_t w, h;
    ui_menu_panel_size(s, bar_y, &w, &h);
    int32_t y = bar_y - ui_px(8, s) - h;
    return (struct rect){ ui_px(8, s), y < 0 ? 0 : y, w, h };
}

struct rect ui_menu_panel_area(const struct ui_menu *m)
{
    uint32_t s = m->scale;
    int32_t y0 = m->r.y + ui_px(PANEL_GRID_Y, s), y1 = m->r.y + m->r.h - ui_px(PANEL_FOOT, s);
    return (struct rect){ m->r.x, y0, m->r.w, y1 > y0 ? y1 - y0 : 0 };
}

int ui_menu_panel_fit(const struct ui_menu *m)
{
    int32_t h = ui_menu_panel_area(m).h;
    int n = 0;
    while (ui_px(PANEL_TILE_H * (n + 1), m->scale) <= h)
        n++;
    return n > 0 ? n : 1;
}

int ui_menu_panel_per_page(const struct ui_menu *m)
{
    return ui_menu_panel_fit(m) * UI_MENU_COLS;
}

int ui_menu_panel_pages(const struct ui_menu *m)
{
    int per = ui_menu_panel_per_page(m), n = ((int)m->tiles + per - 1) / per;
    return n > 0 ? n : 1;
}

int ui_menu_panel_page_of(const struct ui_menu *m, int row)
{
    return row >= 0 && row < (int)m->tiles ? row / ui_menu_panel_per_page(m) : -1;
}

bool ui_menu_panel_turn(struct ui_menu *m, int page)
{
    int last = ui_menu_panel_pages(m) - 1;
    if (page > last)
        page = last;
    if (page < 0)
        page = 0;
    if (page == (int)m->page)
        return false;
    m->page = (uint8_t)page;
    return true;
}

/* The M panel's page dot cells' row (the screen's rectangle) and dot i's cell. */
static struct rect panel_dot_cell(const struct ui_menu *m, int i)
{
    uint32_t s = m->scale;
    int32_t dx = (PANEL_W - 16 * ui_menu_panel_pages(m)) / 2 + 16 * i;
    int32_t x0 = m->r.x + ui_px(dx, s), x1 = m->r.x + ui_px(dx + 16, s);
    int32_t y0 = m->r.y + m->r.h - ui_px(PANEL_FOOT, s);
    return (struct rect){ x0, y0, x1 - x0, ui_px(PANEL_DOTS, s) };
}

int ui_menu_panel_dot_at(const struct ui_menu *m, int32_t x, int32_t y)
{
    int pages = ui_menu_panel_pages(m);
    for (int i = 0; pages > 1 && i < pages; i++)
        if (ui_rect_contains(panel_dot_cell(m, i), x, y))
            return i;
    return -1;
}

/* The M panel's tile k on the page shown (an empty rectangle if it is on
 * another), at m's place. */
static struct rect panel_tile_rect(const struct ui_menu *m, int k)
{
    uint32_t s = m->scale;
    if (ui_menu_panel_page_of(m, k) != (int)m->page)
        return (struct rect){ 0, 0, 0, 0 };
    int j = k - (int)m->page * ui_menu_panel_per_page(m);
    int32_t cx = PANEL_GRID_X + PANEL_TILE_W * (j % UI_MENU_COLS), cy = PANEL_TILE_H * (j / UI_MENU_COLS);
    int32_t x0 = m->r.x + ui_px(cx, s), x1 = m->r.x + ui_px(cx + PANEL_TILE_W, s);
    int32_t top = ui_menu_panel_area(m).y;
    int32_t y0 = top + ui_px(cy, s), y1 = top + ui_px(cy + PANEL_TILE_H, s);
    return (struct rect){ x0, y0, x1 - x0, y1 - y0 };
}

/* The M panel's tile k (k < tiles: on the page shown, else empty) or
 * Power... (k == tiles), at m's place. */
static struct rect panel_rect(const struct ui_menu *m, int k)
{
    uint32_t s = m->scale;
    if (k < 0 || k > (int)m->tiles)
        return (struct rect){ 0, 0, 0, 0 };
    if (k == (int)m->tiles) {
        int32_t x0 = m->r.x + ui_px(PANEL_W - 8 - PANEL_POWER_W, s), x1 = m->r.x + ui_px(PANEL_W - 8, s);
        int32_t y0 = m->r.y + m->r.h - ui_px(44, s), y1 = m->r.y + m->r.h - ui_px(8, s);
        return (struct rect){ x0, y0, x1 - x0, y1 - y0 };
    }
    return panel_tile_rect(m, k);
}

int ui_menu_grid_move(const struct ui_menu *m, int dx, int dy)
{
    int n = (int)m->tiles, i = m->sel;          /* rows 0 .. n-1 the tiles, n Power... */
    if (i < 0 || i > n)
        return 0;
    if (dx)
        return dx > 0 ? (i + 1) % (n + 1) : (i + n) % (n + 1);
    if (dy > 0)
        return i == n ? 0 : i + UI_MENU_COLS < n ? i + UI_MENU_COLS : n;
    if (dy < 0)
        return i == n ? n - 1 : i - UI_MENU_COLS >= 0 ? i - UI_MENU_COLS : n;
    return i;
}

int ui_menu_rows(enum ui_menu_kind k)
{
    return menu_def(k)->rows;
}

const char *ui_menu_label(enum ui_menu_kind k, int row)
{
    const struct menu_def *d = menu_def(k);
    return row >= 0 && row < d->rows ? d->label[row] : "";
}

int ui_menu_icon(enum ui_menu_kind k, int row)
{
    const struct menu_def *d = menu_def(k);
    return row >= 0 && row < d->rows ? d->icon[row] : UI_ICON_NONE;
}

int ui_menu_icon_alt(enum ui_menu_kind k, int row, uint16_t alt)
{
    int a = menu_alt(k, row, alt);
    return a >= 0 ? menu_alts[a].icon : ui_menu_icon(k, row);
}

enum ui_menu_action ui_menu_action(enum ui_menu_kind k, int row)
{
    const struct menu_def *d = menu_def(k);
    return row >= 0 && row < d->rows ? d->act[row] : UI_MENU_NONE;
}

void ui_menu_size(enum ui_menu_kind k, uint32_t s, int32_t *w, int32_t *h)
{
    *w = ui_px(menu_def(k)->w_dp, s);
    *h = ui_px(menu_def(k)->h_dp, s);
}

struct rect ui_menu_place_m(uint32_t s, int32_t bar_y)
{
    return ui_menu_place_panel(s, bar_y);
}

struct rect ui_menu_place_at(uint32_t s, int32_t width, int32_t bar_y, int32_t x, int32_t y)
{
    return ui_menu_place_kind(UI_MENU_DESKTOP, s, width, bar_y, x, y);
}

struct rect ui_menu_place_kind(enum ui_menu_kind k, uint32_t s, int32_t width, int32_t bar_y, int32_t x, int32_t y)
{
    int32_t w, h;
    ui_menu_size(k, s, &w, &h);
    if (x > width - w)
        x = width - w;
    if (y > bar_y - h)
        y = bar_y - h;
    return (struct rect){ x < 0 ? 0 : x, y < 0 ? 0 : y, w, h };
}

void ui_menu_init(struct ui_menu *m, enum ui_menu_kind k, uint32_t s, struct rect r)
{
    m->kind = k;
    m->scale = s;
    m->r = r;
    m->sel = -1;
    m->ring = false;
    m->greyed = 0;
    m->ticked = 0;
    m->alt = 0;                         /* 1.5 stage 15e */
    m->tiles = UI_MENU_APPS;
    m->page = 0;
    m->undo_act = m->redo_act = 0;      /* 1.6 stage 3 */
}

struct rect ui_menu_row_rect(const struct ui_menu *m, int row)
{
    if (m->kind == UI_MENU_M)
        return panel_rect(m, row);      /* 1.5 stage 15e: a tile, or Power... */
    const struct menu_def *d = menu_def(m->kind);
    if (row < 0 || row >= d->rows)
        return (struct rect){ 0, 0, 0, 0 };
    uint32_t s = m->scale;
    int32_t e = ui_px(1, s), y0 = m->r.y + ui_px(d->row_dp[row], s);
    int32_t y1 = m->r.y + ui_px(d->row_dp[row] + MENU_ROW_DP, s);
    return (struct rect){ m->r.x + e, y0, m->r.w - 2 * e, y1 - y0 };
}

int ui_menu_row_at(const struct ui_menu *m, int32_t x, int32_t y)
{
    for (int i = 0; i < ui_menu_count(m); i++)
        if (ui_rect_contains(ui_menu_row_rect(m, i), x, y))
            return i;
    return -1;
}

int ui_menu_next(const struct ui_menu *m, int dir)
{
    int n = ui_menu_count(m);
    int at = m->sel < 0 || m->sel >= n ? (dir > 0 ? n - 1 : 0) : m->sel;
    /* 1.5 stage 13: the next row that is not greyed (none: -1). With no
     * row greyed this is the row after (or before) the selection, wrapping
     * around, and the first (or last) when none is selected, as before. */
    for (int k = 0; k < n; k++) {
        at = (at + (dir > 0 ? 1 : n - 1)) % n;
        if (ui_menu_row_live(m, at))
            return at;
    }
    return -1;
}

/* The M menu's wordmark as a line, the menu at r. */
static struct wp_line menu_wordmark(uint32_t s, struct rect r)
{
    int32_t hy = r.y + ui_px(4, s), hh = ui_px(52, s) - ui_px(4, s);
    return (struct wp_line){ &wp_wordmark, ((int64_t)r.x + ui_px(52, s)) << FB,
                             ((int64_t)hy + (hh - ui_px(10, s)) / 2) << FB, wp_fx(10 * (int64_t)s, 56),
                             wp_fx(MENU_TRACK, 1), wp_fx(500 * (int64_t)s, 2576), wp_fx(250 * (int64_t)s, 2576),
                             MENU_HEAVY };
}

size_t ui_menu_scratch(uint32_t s, uint32_t width, uint32_t height)
{
    int32_t w, h;
    ui_menu_size(UI_MENU_M, s, &w, &h);
    struct wp_line line = menu_wordmark(s, (struct rect){ 0, 0, w, h });
    return wp_line_scratch(&line, width, height);
}

/* The colour under (x, y) before a mark is drawn there, for the trace
 * (ui_trace.h); nothing outside the surface. */
static void menu_trace(const struct ui_canvas *c, int kind, uint32_t rgb, int64_t x, int64_t y)
{
#ifdef UI_TRACE
    if (x >= 0 && y >= 0 && x < c->s->width && y < c->s->height)
        UI_TRACE_PAIR(kind, rgb, surface_get(c->s, (uint32_t)x, (uint32_t)y));
#else
    (void)c;
    (void)kind;
    (void)rgb;
    (void)x;
    (void)y;
#endif
}

/* 1.5 stage 15e: the selected tile's or Power...'s marks (ui_menu.h). */
static void panel_selected(const struct ui_canvas *c, const struct ui_menu *m, struct rect t, bool power)
{
    uint32_t s = m->scale;
    int32_t g = ui_px(2, s);
    menu_trace(c, UI_TRACE_CARRIED_BAR, ui_col(UI_C_SURFACE_ACTIVE), (int64_t)t.x + t.w / 2, (int64_t)t.y + t.h / 2);
    if (power) {
        ui_fill_round(c, t, ui_px(4, s), UI_CORNERS_ALL, ui_col(UI_C_SURFACE_ACTIVE));
        int32_t inset = ui_px(4, s);
        struct rect bar = { t.x, t.y + inset, g, t.h - 2 * inset };
        menu_trace(c, UI_TRACE_STATE, ui_col(UI_C_ACCENT), (int64_t)bar.x + bar.w / 2, (int64_t)bar.y + bar.h / 2);
        ui_fill(c, bar, ui_col(UI_C_ACCENT));
        if (m->ring) {
            struct rect ring = { t.x + g, t.y, t.w - 2 * g, t.h };
            menu_trace(c, UI_TRACE_STATE, ui_col(UI_C_ACCENT), (int64_t)ring.x + ring.w / 2, ring.y);
            ui_frame_round(c, ring, ui_px(4, s), g, UI_CORNERS_ALL, ui_col(UI_C_ACCENT));
        }
        return;
    }
    ui_fill_round(c, ui_rect_inflate(t, -g), ui_px(6, s), UI_CORNERS_ALL, ui_col(UI_C_SURFACE_ACTIVE));
    int32_t bx0 = t.x + ui_px(28, s), bx1 = t.x + ui_px(68, s), by0 = t.y + ui_px(82, s), by1 = t.y + ui_px(84, s);
    struct rect bar = { bx0, by0, bx1 - bx0, by1 - by0 };
    menu_trace(c, UI_TRACE_STATE, ui_col(UI_C_ACCENT), (int64_t)bar.x + bar.w / 2, (int64_t)bar.y + bar.h / 2);
    ui_fill(c, bar, ui_col(UI_C_ACCENT));
    if (m->ring) {
        menu_trace(c, UI_TRACE_STATE, ui_col(UI_C_ACCENT), (int64_t)t.x + t.w / 2, t.y);
        ui_frame_round(c, t, ui_px(8, s), g, UI_CORNERS_ALL, ui_col(UI_C_ACCENT));
    }
}

/* 1.5 stage 15e: a tile's label, cut to fit max pixels ("..." ending a cut one). */
static void panel_label(const struct ui_canvas *c, const struct font *font, struct rect t, int32_t y,
                        int32_t max, const char *label)
{
    char cut[40];
    const char *show = label;
    uint32_t n = 0;
    while (label[n])
        n++;
    if (ui_text_width(font, label) > max) {
        uint32_t k = n < sizeof(cut) - 4 ? n : (uint32_t)sizeof(cut) - 4;
        for (;;) {
            for (uint32_t i = 0; i < k; i++)
                cut[i] = label[i];
            cut[k] = '.';
            cut[k + 1] = '.';
            cut[k + 2] = '.';
            cut[k + 3] = '\0';
            if (k == 0 || ui_text_width(font, cut) <= max)
                break;
            k--;
        }
        show = cut;
    }
    int32_t w = ui_text_width(font, show);
    ui_text(c, font, t.x + (t.w - w) / 2, y, show, ui_col(UI_C_TEXT));
}

bool ui_menu_draw_tiles(const struct ui_canvas *c, const struct ui_menu *m, const struct ui_fonts *f,
                        uint16_t *scratch, size_t entries, const struct ui_menu_tile *tiles)
{
    if (m->kind != UI_MENU_M)
        return ui_menu_draw(c, m, f, scratch, entries);
    uint32_t s = m->scale;
    struct rect r = m->r;
    int32_t R = ui_px(6, s), e = ui_px(1, s);
    bool whole = true;
    if (ui_rect_empty(ui_rect_intersect(c->clip, r)))
        return true;
    ui_fill_round(c, r, R, UI_CORNERS_ALL, ui_col(UI_C_SURFACE));
    int32_t P = ui_px(24, s), hy = r.y + ui_px(4, s), hh = ui_px(52, s) - ui_px(4, s);
    ui_icon_draw(c, UI_ICON_M, r.x + ui_px(16, s), hy + (hh - P) / 2, P, ui_col(UI_C_ACCENT));
    struct wp_line line = menu_wordmark(s, r);
    if (!wp_line_draw(c->s, c->clip, &line, ui_col(UI_C_TEXT), scratch, entries))
        whole = false;
    int32_t x0 = r.x + ui_px(16, s), x1 = r.x + ui_px(PANEL_W - 16, s);
    int32_t d0 = r.y + ui_px(56, s), d1 = r.y + r.h - ui_px(52, s);
    ui_fill(c, (struct rect){ x0, d0, x1 - x0, ui_px(57, s) - ui_px(56, s) }, ui_col(UI_C_BORDER));
    ui_fill(c, (struct rect){ x0, d1, x1 - x0, ui_px(1, s) }, ui_col(UI_C_BORDER));
    int32_t ip = ui_px(PANEL_ICON, s);
    int32_t gy = r.y + ui_px(PANEL_HEAD_Y, s), gh = ui_px(PANEL_HEAD_Y + 40, s) - ui_px(PANEL_HEAD_Y, s);
    ui_text(c, f->bold, r.x + ui_px(PANEL_GRID_X, s), gy + (gh - (int32_t)f->bold->height) / 2, PANEL_HEADING,
            ui_col(UI_C_TEXT));
    for (int k = 0; k < (int)m->tiles; k++) {
        struct rect t = panel_tile_rect(m, k);
        if (ui_rect_empty(ui_rect_intersect(c->clip, t)))
            continue;
        if (k == m->sel)
            panel_selected(c, m, t, false);
        struct ui_menu_tile tile = tiles ? tiles[k] : ui_menu_app_tile(k);
        if (tile.icon != UI_ICON_NONE)
            ui_icon_draw(c, tile.icon, t.x + ui_px(24, s), t.y + ui_px(8, s), ip, ui_col(UI_C_ACCENT));
        if (tile.label)
            panel_label(c, f->regular, t, t.y + ui_px(62, s), ui_px(88, s), tile.label);
    }
    int pages = ui_menu_panel_pages(m);
    for (int i = 0; pages > 1 && i < pages; i++) {     /* the page dots */
        struct rect cell = panel_dot_cell(m, i);
        int32_t d0 = ui_px(4, s), d1 = ui_px(12, s), e0 = ui_px(16, s), e1 = ui_px(24, s);
        struct rect dot = { cell.x + d0, cell.y + e0, d1 - d0, e1 - e0 };
        uint32_t rgb = i == (int)m->page ? ui_col(UI_C_ACCENT) : ui_col(UI_C_TEXT_MUTED);
        menu_trace(c, UI_TRACE_STATE, rgb, (int64_t)dot.x + dot.w / 2, (int64_t)dot.y + dot.h / 2);
        ui_fill_round(c, dot, ui_px(4, s), UI_CORNERS_ALL, rgb);
    }
    struct rect pw = panel_rect(m, (int)m->tiles);
    if (m->sel == (int)m->tiles)
        panel_selected(c, m, pw, true);
    int32_t sp = ui_px(16, s), ty = pw.y + (pw.h - (int32_t)f->regular->height) / 2;
    ui_icon_draw(c, UI_ICON_POWER, pw.x + ui_px(16, s), pw.y + (pw.h - sp) / 2, sp, ui_col(UI_C_TEXT));
    ui_text(c, f->regular, pw.x + ui_px(44, s), ty, ui_menu_label(UI_MENU_M, UI_MENU_APPS), ui_col(UI_C_TEXT));
    ui_frame_round(c, r, R, e, UI_CORNERS_ALL, ui_col(UI_C_BORDER_PANEL));
    return whole;
}

bool ui_menu_draw(const struct ui_canvas *c, const struct ui_menu *m, const struct ui_fonts *f, uint16_t *scratch,
                  size_t entries)
{
    if (m->kind == UI_MENU_M)
        return ui_menu_draw_tiles(c, m, f, scratch, entries, 0);    /* 1.5 stage 15e: the M panel */
    const struct menu_def *d = menu_def(m->kind);
    uint32_t s = m->scale;
    struct rect r = m->r;
    int32_t R = ui_px(6, s), e = ui_px(1, s);
    bool whole = true;
    if (ui_rect_empty(ui_rect_intersect(c->clip, r)))
        return true;
    ui_fill_round(c, r, R, UI_CORNERS_ALL, ui_col(UI_C_SURFACE));
    if (d->header) {
        int32_t P = ui_px(24, s), hy = r.y + ui_px(4, s), hh = ui_px(52, s) - ui_px(4, s);
        ui_icon_draw(c, UI_ICON_M, r.x + ui_px(16, s), hy + (hh - P) / 2, P, ui_col(UI_C_ACCENT));
        struct wp_line line = menu_wordmark(s, r);
        if (!wp_line_draw(c->s, c->clip, &line, ui_col(UI_C_TEXT), scratch, entries))
            whole = false;
    }
    for (int i = 0; i < d->dividers; i++) {
        int32_t y0 = r.y + ui_px(d->div_dp[i], s), y1 = r.y + ui_px(d->div_dp[i] + 1, s);
        int32_t x0 = r.x + ui_px(16, s), x1 = r.x + ui_px(d->w_dp - 16, s);
        ui_fill(c, (struct rect){ x0, y0, x1 - x0, y1 - y0 }, ui_col(UI_C_BORDER));
    }
    for (int i = 0; i < d->rows; i++) {
        struct rect row = ui_menu_row_rect(m, i);
        if (i == m->sel) {
            struct ui_canvas in = { c->s, ui_rect_intersect(c->clip, row) };
            menu_trace(c, UI_TRACE_CARRIED_BAR, ui_col(UI_C_SURFACE_ACTIVE), (int64_t)row.x + row.w / 2,
                       (int64_t)row.y + row.h / 2);
            if (!ui_rect_empty(in.clip))
                ui_fill_round(&in, ui_rect_inflate(r, -e), R - e > 0 ? R - e : 0, UI_CORNERS_ALL, ui_col(UI_C_SURFACE_ACTIVE));
            int32_t g = ui_px(2, s), inset = ui_px(4, s);
            struct rect bar = { row.x, row.y + inset, g, row.h - 2 * inset };
            menu_trace(c, UI_TRACE_STATE, ui_col(UI_C_ACCENT), (int64_t)bar.x + bar.w / 2, (int64_t)bar.y + bar.h / 2);
            ui_fill(c, bar, ui_col(UI_C_ACCENT));
            if (m->ring) {
                struct rect ring = { row.x + g, row.y, row.w - 2 * g, row.h };
                menu_trace(c, UI_TRACE_STATE, ui_col(UI_C_ACCENT), (int64_t)ring.x + ring.w / 2, ring.y);
                ui_frame_round(c, ring, ui_px(4, s), g, UI_CORNERS_ALL, ui_col(UI_C_ACCENT));
            }
        }
        int32_t ip = ui_px(16, s), ty = row.y + (row.h - (int32_t)f->regular->height) / 2;
        bool grey = (m->greyed >> i) & 1u, tick = (m->ticked >> i) & 1u;      /* 1.5 stage 13 */
        uint32_t fg = grey ? ui_col(UI_C_TEXT_MUTED) : ui_col(UI_C_TEXT);
        ui_icon_draw(c, tick ? UI_ICON_CHECK : ui_menu_icon_alt(m->kind, i, m->alt), r.x + ui_px(16, s),  /* 15f */
                     row.y + (row.h - ip) / 2, ip, fg);
        ui_text(c, f->regular, r.x + ui_px(44, s), ty, ui_menu_row_label(m, i), fg);  /* 15e; 1.6 stage 3: Undo, Redo */
        if (d->hint[i])
            ui_text(c, f->regular, r.x + ui_px(d->w_dp - 16, s) - ui_text_width(f->regular, d->hint[i]), ty,
                    d->hint[i], ui_col(UI_C_TEXT_MUTED));
    }
    ui_frame_round(c, r, R, e, UI_CORNERS_ALL, ui_col(UI_C_BORDER_PANEL));
    return whole;
}
