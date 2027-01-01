#ifndef MADIRE_DISPLAY_FILES_APP_H
#define MADIRE_DISPLAY_FILES_APP_H

/*
 * The Files app and the Text Viewer, the kernel side (1.5 stage 12;
 * docs/plans/1.5.md, C5, C6b, C6c and the S12 row with the owner's
 * approvals). On thread 0 with the desktop (desktop.c routes its input
 * here); the picture is ui_files.h's and ui_viewer.h's, drawn on exposure
 * (no surface). One Files window and one Text Viewer at once.
 *
 * (1.5 stage 15b changes the memory rule below: see files_app_start at the
 * end; the memory is mapped once when the desktop starts.)
 * Memory (the owner's rule): the Files window's state, its folder (1,000
 * entries and their names), its list items and texts and its history (64
 * paths) live in pages of free RAM mapped at VM_FILES_BASE when the window
 * opens, each page ZEROED through its new mapping before use; the Text
 * Viewer's (its 64 KiB) at VM_VIEWER_BASE when it opens. A window opens
 * only if at least FILES_APP_SPARE_PAGES pages stay free after it; a
 * window that cannot get its memory shows only "Not enough memory to open
 * Files." (Files) and its close button. At the close the pointers into the
 * pages are cleared first, then every page is unmapped (paging_unmap
 * invalidates its TLB entry) before its frame is given back. The page
 * tables the first open added stay (paging_unmap frees none).
 *
 * The folder is read in holds of at most 16 entries, one hold of the VFS
 * lock per pass of the desktop's loop (files_app_poll); Files keeps names
 * and figures only, never a node (risk 43). The file calls follow the lock
 * rules (C1): fd_vfs_acquire around each one; a change answering -FS_EAGAIN
 * is tried again after a save (ext2_disk_retry). Links are never followed
 * (rule SL): a link opens the info panel with the type Link.
 *
 * 1.5 stage 13 (docs/plans/1.5.md, C5, C6, C6b, C6c, note (13); the S13
 * decisions D1-D5 and Q1-Q9): the Trash, Cut, Copy and Paste, Delete
 * permanently, the question panel and the right-click menus. Every action
 * runs in steps, one bounded file call (one hold) per step, one step per
 * pass of the desktop's loop (files_app_poll), so the desktop keeps
 * running; while one runs the window's actions are greyed and the status
 * line says "Working... <n> items done". Every rename or create that must
 * not replace an existing item looks the name up and acts in the same
 * hold (VFS holders keep preemption off: nothing runs between). Moving to
 * the Trash: the Trash's folders (/home/user/.local/share/Trash, files/,
 * info/) are made when first needed; the item's slot is free only if
 * neither info/<slot>.trashinfo nor files/<slot> exists; the info file is
 * made first, exclusively, and written (trash_info_build), then the item
 * renamed into files/; any failure removes the info file again. Restore
 * reads the info file only through trash_info_parse and checks the path
 * with trash_restore_check (rule SL). A copy that fails, is stopped by
 * closing the window or by Shut down or Restart (files_app_stop) leaves
 * no partial file.
 */

#include <stdbool.h>
#include <stdint.h>
#include "drivers/keyboard/scancode.h"
#include "kernel/display/ui_draw.h"
#include "kernel/display/ui_font.h"
#include "kernel/display/ui_menu.h"
#include "kernel/display/ui_window.h"

#define FILES_APP_SPARE_PAGES 512u

/* What the desktop gives: the windows (desktop.c's), the scale, the fonts,
 * the screen's area above the taskbar, damage and the window manager's
 * open (false if the window could not open), and whether desktoplog is on
 * (the "files:" state lines for tests/qmp_desktop.py). */
struct files_app_env {
    struct ui_window *files, *viewer;
    uint32_t scale;
    const struct ui_fonts *fonts;
    int32_t area_w, area_h;
    void (*damage)(struct rect r);
    bool (*open)(struct ui_window *w);
    bool logging;
    /* 1.5 stage 13: opens a Files menu (ui_menus_open_at) at (x, y);
     * 1.5 stage 15e: 16 rows' bits, and the rows shown as their
     * alternative (alt: the Pin row as Unpin from M panel). */
    void (*menu)(enum ui_menu_kind k, int32_t x, int32_t y, bool by_key, uint16_t greyed, uint16_t ticked,
                 uint16_t alt);
    /* 1.5 stage 15f: the taskbar's pins changed (ui_wm_set_pins); the
     * strings stay in Files' memory. */
    void (*taskbar)(uint32_t n, const struct ui_task_pin *pins);
};

/* The test options: filesnomem (the last page's allocation fails on
 * purpose), filesfill (the Live home gains /home/user/Many with 1,005 empty
 * files), test=move-hold (1.6a S3c: the desktop's first move across
 * filesystems holds after its start until the source's filesystem
 * changes; logged). */
void files_app_options(bool nomem, bool fill, bool movehold);
/* 1.6a D1 (review F1, the owner's choice of 27 Dec 2026): the test option
 * deskfail (a test=desktop boot only): each reading of the Desktop folder
 * fails with an I/O error while FA_DESKFAIL_FILE exists (logged), so that
 * part 10 can show a failed reading leave the icons' places alone. */
#define FA_DESKFAIL_FILE "/tmp/deskfail"
void files_app_deskfail_option(bool on);
/* 1.6a S4c-2 (R2, the owner's condition): the test option stophold (a
 * test=desktop boot only): a move across filesystems holds once its copy
 * has begun (logged), and the removal of that copy before a power-off or a
 * restart never ends, so that part 11 can show the machine still goes off. */
void files_app_stophold_option(bool on);
/* 1.6a S4c-2 (V3, the owner's condition): the test option savehold (a
 * test=desktop boot only): a save made before a power-off or a restart
 * never ends by itself, only by its limit (logged), so that part 11 can
 * test the worst case: the stop, the saves and the final save each run out
 * of their time, and the machine still goes off. */
void files_app_savehold_option(bool on);
void files_app_setup(const struct files_app_env *env);

/* Live mode's home folders (vfs_live_home), logged; with filesfill, the
 * 1,005 files. Called once when the desktop starts. */
void files_app_live_home(void);

/* Super+E (and later the menus): prepares the Files window (its memory, or
 * the message) and opens it through env->open; if it is open already, the
 * caller activates it instead. */
void files_app_open(void);

/* The window w (Files or the Text Viewer) was closed by the window
 * manager: its memory goes back. */
void files_app_closed(struct ui_window *w);

/* One pass of the desktop's loop: one hold of a folder or file read, the
 * tooltip's time. */
void files_app_poll(uint64_t now);

/* The pointer at (x, y) (screen), the left button pressed or released
 * there; `top` the window at (x, y) (or none); mods KEY_SHIFT, KEY_CTRL. */
void files_app_pointer(struct ui_window *top, int32_t x, int32_t y, bool down, bool up, uint8_t mods,
                       uint64_t now);

/* 1.6a S4c-2 (backlog 192): before the window manager sees a pointer
 * packet: the part of Files' header that moves the window (ui_window.h,
 * grip) set again if the window's width changed since it was last set. */
void files_app_grip(void);

/* 1.5 stage 13: the right button pressed at (x, y), `top` the window there
 * (no menu or dialog open): in the Files window's content, the item there
 * is selected (alone, unless it is selected already) and its menu opens,
 * or the selection is cleared and the empty space's menu opens. */
void files_app_right(struct ui_window *top, int32_t x, int32_t y);

/* 1.5 stage 13: a Files menu's row chosen (UI_MENU_F_*). */
void files_app_menu(enum ui_menu_action a);

/* 1.5 stage 13: Shut down or Restart is coming: an action stops after its
 * current step, a partial copy is removed (logged with why). */
void files_app_stop(const char *why);

/* 1.6a S4c-2 (the reviews' F3 and R2, the owner's conditions): before the
 * save of the power-off or the restart (desktop.c's Shut down and Restart,
 * the Console's poweroff and reboot): the action stopped (files_app_stop),
 * for at most FILES_APP_STOP_TICKS (3 s): what is left of its half-made
 * copy then stays, and is logged; then the settings' and the icon places'
 * saves that wait (for an action, a dialog, or another program to close
 * the file: that one is skipped) made at once, for at most
 * FILES_APP_FLUSH_TICKS (2 s) from the end of the stop: no text is
 * written, no disk save begun and nothing renamed after that (an empty .new
 * may still be made and removed in memory); a save that
 * fails or is out of time is only logged, its old file as it was. It always
 * returns; the final save's own 10 s begin after it (V3: about 15 s in all
 * at most). */
#define FILES_APP_STOP_TICKS  (3u * TIMER_HZ)
#define FILES_APP_FLUSH_TICKS (2u * TIMER_HZ)
void files_app_end(const char *why);

/* 1.6a S4c-2 (R-26, F4, F5): the desktop's messages that say what to do
 * while the icon places are not being saved: a line each (the second of
 * the first two is the file's path), set as they are, never wrapped: each
 * within the dialog's 312 dp at every interface size (test_ui_desktop). */
#define FILES_APP_LAY_DAMAGED "Icon places are not being saved. Damaged file:"
#define FILES_APP_LAY_UNREAD  "Icon places are not being saved. Can't read:"
#define FILES_APP_LAY_MOVE    "Move it to the Trash or a folder to save again."
#define FILES_APP_LAY_FULL    "Icon places are not being saved: the disk is full."
#define FILES_APP_LAY_FREE    "Delete some files, then move an icon."

/* A key for the focused window w (Files or the Text Viewer): true if it
 * was used (false: Esc that nothing in the window took). */
bool files_app_key(struct ui_window *w, const struct key_event *e);

/* The wheel over window w. */
void files_app_wheel(struct ui_window *w, int32_t x, int32_t y, int32_t notches);

/* 1.5 stage 14b (notes (11), (12)(b), (14), (15)): the pointer Files asks
 * for at (x, y), `top` the window whose body is there (or none): while it
 * drags items, drag move, drag copy or not allowed wherever the pointer is
 * (*dragging true); over the Files window busy while an action runs (not
 * while it asks) or a folder has been read for 200 ms or more (over the
 * Text Viewer while its file has), the I-beam over the rename field, the
 * hand over a path-bar part; else -1 (pointer_core.h's enum pointer_kind,
 * which desktop.c's pointer_choose weighs). files_app_mods: Shift and Ctrl
 * now (each key; Ctrl changes a drag's move into a copy). The drag's
 * badge (its icon and the item's name or "<n> items", d(16) right of and
 * d(20) below the pointer, a rounded rectangle of radius d(4) filled
 * `surface` with a d(1) `border.panel` frame, the 16 dp icon at d(8), the
 * text cut with "..." to d(160) at d(32), d(28) high) is drawn by
 * files_app_badge_paint on the desktop's top layer. */
int files_app_pointer_kind(struct ui_window *top, int32_t x, int32_t y, uint64_t now, bool *dragging);
void files_app_mods(uint8_t mods);
void files_app_badge_paint(const struct ui_canvas *c);

/* The windows' clients (struct ui_window's paint). */
void files_app_paint(const struct ui_canvas *c, struct rect r, void *ctx);
void files_app_viewer_paint(const struct ui_canvas *c, struct rect r, void *ctx);

/*
 * 1.5 stage 15b (docs/plans/1.5.md, C6b, C7, notes (14), (16); the S15b
 * decisions D1-D8): Files' memory and the desktop's icons.
 *   - files_app_start, once when the desktop starts (after
 *     files_app_setup, before files_app_live_home): Files' memory
 *     (VM_FILES_BASE) and the desktop icons' (VM_DESKF_BASE) mapped and
 *     zeroed once, kept until the power-off (D1): the Files window only
 *     shows it (each open zeroes the window's part again), so the
 *     clipboard and an action outlive the window. If they cannot be
 *     mapped (filesnomem), the desktop shows only the Trash icon and the
 *     Files window only its message. No page is unmapped at a close.
 *   - the icons (ui_deskicons.h, ui_deskdraw.h) in the area above the
 *     taskbar: the Trash first, then /home/user/Desktop's items (read in
 *     holds of 16 entries, one per pass, when the desktop starts, when it
 *     gains the focus (files_app_desk_focus), on F5 or Refresh and after
 *     every action); files_app_desk_paint draws them (the desktop's layer
 *     between the wallpaper and the windows).
 *   - files_app_desk_over: before each packet, whether the pointer is
 *     over the desktop itself (no window there, above the taskbar);
 *     files_app_desk_pointer after files_app_pointer: the clicks, the
 *     double click, box selection and the desktop's drags (a drag from
 *     Files or the desktop drops onto a folder icon, the Trash icon or the
 *     Desktop folder; the same rules as Files', files_ops_drop).
 *   - the right press: on an icon (files_app_desk_icon_at) the icon's menu
 *     (files_app_desk_right: through env->menu, UI_MENU_DESK_ITEM or
 *     UI_MENU_DESK_TRASH); on the empty desktop the desktop menu, opened by
 *     ui_menus with files_app_desk_greyed's rows, after which
 *     files_app_desk_space clears the selection. Their rows come back
 *     through files_app_menu.
 *   - files_app_desk_key: a key with no window focused (no menu or dialog
 *     open): true if the desktop took it (D6: arrows, Home, End, Enter on
 *     a selected icon, F2, Delete, Shift+Delete, Ctrl+A, C, X, V,
 *     Alt+Enter, the Menu key, Shift+F10, F5, and Shift, Ctrl and Alt
 *     alone, which never open the Console window any more). 1.6 stage 2
 *     (docs/plans/1.6.md, C2 items 1 and 2): a letter or a digit with no
 *     Ctrl and no Alt selects by name (type-to-select, ui_deskicons.h),
 *     after the gesture and the rename field; Enter with nothing selected
 *     and every other pressed key are taken too and do nothing (desktop.c
 *     no longer passes a key with no window focused to the window
 *     manager: deskkeys_route); a release is not taken, except a
 *     modifier's and one during a gesture or a rename (above).
 *   - files_app_gesture (1.6 stage 2, proposal (b)): true while a drag, a
 *     box selection or a press that may become one is in progress, in
 *     Files or on the desktop (Ctrl+Alt+T then does nothing).
 *   - the desktop's dialog (D3; ui_deskdraw.h): modal while open: the
 *     pointer (files_app_dialog_pointer) and the keys
 *     (files_app_dialog_key: Tab, Enter, Esc) go to it alone;
 *     files_app_dialog_paint on the desktop's top layer.
 */
void files_app_start(void);
void files_app_desk_paint(const struct ui_canvas *c);
void files_app_desk_over(bool over);
void files_app_desk_pointer(int32_t x, int32_t y, bool down, bool up, uint8_t mods, uint64_t now);
bool files_app_desk_icon_at(int32_t x, int32_t y);
bool files_app_desk_right(int32_t x, int32_t y);
void files_app_desk_space(void);
uint8_t files_app_desk_greyed(void);
/* 1.6a D2: the desktop menu's child menus (UI_MENU_SUB_VIEW, _SORT, _NEW):
 * the rows greyed, and *ticked those ticked or chosen (ui_menus' child_bits;
 * desktop.c connects it). */
uint16_t files_app_desk_child(enum ui_menu_kind k, uint16_t *ticked);
/* 1.6 stage 3: the newest undo and redo actions (undo_core.h's enum
 * undo_action; 0 for an empty list): ui_menus' undo_acts (desktop.c
 * connects it), for the Undo and Redo rows of the desktop menu and the
 * Files space menu (one history for Files and the desktop). */
void files_app_undo_acts(uint8_t *undo, uint8_t *redo);
bool files_app_desk_key(const struct key_event *e);
bool files_app_gesture(void);
void files_app_desk_focus(void);
bool files_app_dialog_open(void);
void files_app_dialog_pointer(int32_t x, int32_t y, bool down, bool up);
bool files_app_dialog_key(uint8_t keycode, bool pressed);
void files_app_dialog_paint(const struct ui_canvas *c);

/*
 * 1.5 stage 15d (docs/plans/1.5.md, note (17)(c)): the text clipboard
 * (ui_textclip.h) and the Console window's selection live in Files'
 * memory (struct fa_mem's shared part: mapped once when the desktop
 * starts, kept to the power-off; .bss unchanged); without Files' memory
 * (filesnomem) there is no text clipboard: Copy does nothing (logged) and
 * Paste has nothing.
 *   - files_app_textclip: the clipboard, or null;
 *   - files_app_text_copied: the clipboard set to n bytes of text, logged
 *     "Desktop: text copied: <n> bytes (<from>)" (never the text); false
 *     (logged, the clipboard unchanged) if it is longer than 4 KiB or
 *     there is no clipboard;
 *   - files_app_text_line: the clipboard's first line (printable
 *     characters only, ui_textclip_first_line), at most max bytes;
 *   - files_app_console_sel: the Console window's selection (cells 0 ..
 *     1999 of the 80 x 25 grid, from anchor to end in reading order; drag:
 *     the left button held since the press), or null.
 * The protected folders (files_core.h's rule; the owner's bug report):
 * a missing standard folder is made again at the start by what already
 * does it (Live mode: files_app_live_home at every start; Disk mode, read
 * write: ext2_disk_home at the mount, 1.4's D18, never on a test= boot).
 */
struct ui_textclip;
struct files_app_csel {
    bool on, drag;
    uint16_t anchor, end;
};
struct ui_textclip *files_app_textclip(void);
bool files_app_text_copied(const char *text, uint32_t n, const char *from);
uint32_t files_app_text_line(char *out, uint32_t max);
struct files_app_csel *files_app_console_sel(void);

/*
 * 1.5 stage 15e (docs/plans/1.5.md, note (17)(d)): the M panel's pins, in
 * Files' memory (struct fa_mem's shared part; pins_core.h). Read once when
 * the desktop starts (files_app_start) from PINS_FILE with the strict
 * checks (a file over 4 KiB, not a regular file or with any fault is
 * refused whole, logged: the apps alone); Live mode has no pins file at
 * the start, so the apps alone. Saved after every change: the folders
 * .config and .config/madire made if missing, pins.new written whole,
 * then renamed over pins (logged; a failure logged with its reason, the
 * pins kept until the power-off).
 *   - files_app_panel_count: the panel's tiles when it opens: each pin's
 *     item looked at (lstat, links never followed); a pin whose item is
 *     gone is dropped and the file saved again at once (logged); the
 *     tiles (the apps, then each pin's name and icon) built again; the
 *     number of tiles (3 without Files' memory);
 *   - files_app_panel_tiles: those tiles (null without Files' memory);
 *   - files_app_panel_action: tile `tile`'s choice (UI_MENU_M_TILE: open
 *     it: a folder in Files, a text file in the Text Viewer, anything else
 *     as Files' info panel in its folder; never run; gone: dropped, saved,
 *     said), its menu's Copy as path (UI_MENU_F_COPY_PATH) or Unpin from
 *     M panel (UI_MENU_UNPIN).
 * The desktop icon and Files item menus' Pin to M panel row (row 8):
 * greyed unless every selected item can be pinned (pins_check); shown as
 * Unpin from M panel when every one is pinned already.
 */
const struct ui_menu_tile *files_app_panel_tiles(void);
uint32_t files_app_panel_count(void);
void files_app_panel_action(enum ui_menu_action a, int tile);

/* 1.5 stage 15f (docs/plans/1.5.md, note (17)(e)): the taskbar's pins in
 * Files' memory (pins_core.h: TPINS_FILE, at most TPINS_MAX, the app names
 * Files, Console and About allowed), read when the desktop starts (none
 * in Live mode, none without Files' memory), saved after every change as
 * the M panel's (logged "Taskbar: ..."), handed to the desktop (the env's
 * taskbar) each time the taskbar is laid out:
 *   - files_app_taskbar_layout: when the desktop starts, after every
 *     change, when a window opens or closes: each path pin's item looked
 *     at, a pin whose item is gone dropped and the file saved again
 *     (logged); the buttons' keys, titles (an app's name, a path's last
 *     part) and icons (an app's: Files' colour folder, the Console's and
 *     About's stroke icons; a path's as its M panel tile's);
 *   - files_app_tpin_key: Pin to taskbar (or Unpin) of key (an app name
 *     or a path: a taskbar button's or a tile's menu); with the taskbar
 *     full, the desktop's dialog says "The taskbar is full (9 pins at
 *     most)." and nothing changes;
 *   - files_app_tile_key: a pinned M panel tile's path (null for none);
 *   - files_app_tpin_open: pin i's button clicked (or its menu's Open):
 *     an app's index (0 Files, 1 Console, 2 About, 3 Settings (1.6a
 *     S4c-2); the desktop opens it),
 *     else -1: a folder opened in Files, a text file in the Text Viewer,
 *     any other file as Files' info panel in its folder (never run); a
 *     pin whose item is gone dropped with the dialog "This item is no
 *     longer there: its pin was removed.";
 *   - files_app_tpin_remove: pin i unpinned (its button's menu).
 * The desktop icon and Files item menus' Pin to taskbar row (row 9):
 * greyed unless every selected item can be pinned, or, not all pinned,
 * when the taskbar holds 9 pins; shown as Unpin from taskbar when every
 * one is pinned already. Pinning more than fit pins what fits and says
 * "The taskbar is full (9 pins at most)." (Files' status line or the
 * desktop's dialog).
 */
void files_app_taskbar_layout(void);
void files_app_tpin_key(const char *key, bool unpin);
const char *files_app_tile_key(int tile);
int files_app_tpin_open(int i);
void files_app_tpin_remove(int i);

/*
 * 1.6a S4c-2 (docs/plans/1.6.md, C4 and R-26): the saved settings' file
 * calls (settings_core.h: the file, its strict reader; desktop.c: what is
 * shown). None needs Files' memory.
 *   - files_app_settings_load: before the desktop's first frame; *s the
 *     file's settings, or the defaults when there is no file or it is
 *     ignored (logged "settings: ...");
 *   - files_app_settings_save: after a change (why: for the log): settings
 *     .new written, read back and renamed over the file. Nothing to do when
 *     the file holds s already. In Live mode nothing is written (logged).
 *     While an action runs, the desktop's dialog is open or a program has
 *     the file open it waits (files_app_poll; files_app_end). A later version's file, one that
 *     could not be read at the start and is still there, or one that is not
 *     a regular file is never written over. A failed save is logged and said
 *     once a boot in the desktop's dialog;
 *   - files_app_settings_next: the settings the next start will show (the
 *     file's, or those of a save that waits);
 *   - files_app_view_do: a View choice of the desktop menu (UI_MENU_D_LARGE
 *     to UI_MENU_D_SHOW) made in Settings: the same function, the same save.
 */
struct settings;
void files_app_settings_load(struct settings *s);
void files_app_settings_save(const struct settings *s, const char *why);
void files_app_settings_next(struct settings *s);
void files_app_view_do(enum ui_menu_action a);

#endif
