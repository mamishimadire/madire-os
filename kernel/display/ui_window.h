#ifndef MADIRE_DISPLAY_UI_WINDOW_H
#define MADIRE_DISPLAY_UI_WINDOW_H

/*
 * Windows and the window manager, the pure part (1.3 stage 4a; host unit
 * tests in tests/unit/test_ui_window.c; the kernel side is desktop.c).
 *
 * A window (the Design Guide, section 8), at scale s, dp to pixels as
 * ui_px(dp, s), its rectangle r:
 *   - the frame: r filled in `surface.window` as a rounded rectangle of
 *     radius 6 dp (all corners), then a 1 dp frame of the same radius in
 *     `border.window` (the active window) or `border.inactive`;
 *   - the client (its paint function, e.g. the About window's content);
 *   - the title bar, the top 32 dp (tb): the window's icon (16 dp) at
 *     r.x + 8 dp, r.y + (tb - icon) / 2, in `text`; the title in the bold
 *     font at r.x + 32 dp, r.y + (tb - font height) / 2, in `text` (active)
 *     or `text.muted`, clipped to end 8 dp before the close button;
 *   - the close button: the tb x tb target at the right end of the title
 *     bar, drawn as ui_widget.h's button with the close icon (16 dp) in
 *     `text`, no fill when normal, `danger` on hover, `danger.pressed`
 *     while pressed, filled as a rounded rectangle of radius 6 dp at its
 *     top-right corner only (it follows the window's corner, over the
 *     edge: the fill covers the whole target).
 * 1.6a R1 (decision Q2, option A): a window with `fx` set (About only in
 * R1; every window in R3) has the v0.3 frame: ui_window_draw paints it
 * square (radius 0), and ui_window_draw_fx composes it: the window shadow
 * (ui_fx.h's window style, its corners left to it), then the window from
 * its surface or painted in place, its corners smooth at 14 dp
 * (ui_window_fx_radius) with the frame's colour along the arc (ui_fx.h's
 * smooth window corner, width 1 dp). Painted in place without the
 * effects' scratch, it is drawn as before (6 dp, ui_draw.h's corners). Its
 * damage covers its shadow (ui_window_extent).
 * The pixels outside the rounded rectangle are never drawn. Each pixel gets
 * the same value whatever the clip, and wherever the window lies (its
 * shapes are placed in whole pixels), so a window painted on its own
 * surface at (0, 0) and composed through ui_blit_round gives the pixels of
 * the window painted on the screen directly (docs/plans/1.3.md, C4, A1).
 *
 * The window manager keeps the open windows in z-order (bottom to top),
 * the focused one (or none) and the pointer's state, and reports what it
 * changed as damage (into the compositor's list) and as events (for the
 * log):
 *   - opening a window places it (below), puts it on top and focuses it;
 *   - placement: centred in the area above the taskbar (x = (W - w) / 2,
 *     y = (bar - h) / 2, 0 if negative); while an open window has that
 *     same top-left corner, 24 dp further right and down; then clamped;
 *   - the clamp: y in [0, bar - h] (0 if bar < h): never under the
 *     taskbar, the title bar always on the screen; x in [48 dp - w,
 *     W - 48 dp]: at least 48 dp of the window on the screen;
 *   - the left button pressed: hit-tested from the top down (the windows by
 *     z-order, then the taskbar, then the desktop). On a window: it is
 *     raised (if not on top) and focused (if not focused); on its close
 *     button the button is pressed; on its title bar a drag starts, which
 *     keeps the pointer (capture) until the button is released: the window
 *     goes to clamp(its start + the pointer's movement since), 1:1. On
 *     the taskbar: nothing. On the desktop: no window is focused;
 *   - the left button released on the close button that was pressed:
 *     the window closes; the focus passes to the top window left, if any;
 *   - the close button's state: pressed while the button pressed on it
 *     is held with the pointer over it (normal when the pointer leaves);
 *     hover while the pointer is over it (no drag, no button pressed
 *     elsewhere); else normal;
 *   - Esc (ui_wm_esc): closes the focused window if it closes on Esc.
 *
 * 1.5 stage 8 (docs/plans/1.5.md, C4; the Design Guide, sections 8 and 10):
 *   - a window's title-bar buttons, from the right: close, then maximise
 *     (restore when maximised) if its `buttons` has UI_WIN_MAXIMISE, then
 *     minimise if it has UI_WIN_MINIMISE; each a tb x tb target with its
 *     16 dp icon in `text`, no fill when normal, `surface.hover` on hover,
 *     `accent.pressed` while pressed (square corners); the title clipped to
 *     end 8 dp before the leftmost button. A window with no `buttons` (the
 *     dialog, the 1.3 scenes) looks as before;
 *   - minimise hides the window (no hit, not drawn) until it is restored;
 *     the focus passes to the top window that is not minimised (or none);
 *   - maximise: the window fills the area above the taskbar, (0, 0, W,
 *     bar); restore (unmaximise) puts back the rectangle it had. A
 *     maximised window is not dragged (1.5 stage 9b: unless dragged away,
 *     below). Its client is painted in its own
 *     size (w x h), centred across the window, from its top;
 *   - a double click on the title bar of a window that can maximise
 *     toggles maximise: a press there within UI_WM_DCLICK_TICKS of the
 *     release that ended a click on the same title bar (a press and a
 *     release with no drag), within 4 dp of that click's press; no drag
 *     starts from it;
 *   - the taskbar's window buttons (ui_wm_task_rect): one per open window,
 *     minimised ones included, in the order they opened, from task_x0
 *     (ui_wm_set_taskbar) to at most task_x1, 4 dp apart, each 160 dp wide
 *     or less (the space shared evenly, never under 40 dp), from below the
 *     taskbar's 1 dp top line to its bottom. Drawn: the window's icon (16
 *     dp) 8 dp from the button's left, centred down; its title in the
 *     regular font at 32 dp, centred down, clipped to end 8 dp before the
 *     button's right; `text` for both. States as the M button's: hover
 *     fills `surface.active`; the focused window's button and a pressed one
 *     also get a 2 dp `accent` bar along the bottom; normal (and minimised)
 *     draws no fill. A left press on a button presses it; the release over
 *     it: a minimised window is restored (raised and focused), the focused
 *     one minimised, any other raised and focused. A middle press on a
 *     button closes its window (ui_wm_middle);
 *   - 1.5 stage 15f (docs/plans/1.5.md, note (17)(e), the owner's
 *     decisions of 2026-12-07): the buttons above are icon-only. The
 *     taskbar's pins (ui_wm_set_pins, at most UI_TASK_PINS_MAX) come
 *     first, in their order, then the open windows no pin names (in the
 *     order they opened): an open window whose pin_key is a pin's key uses
 *     that pin's button (the first such window in m->order). Each button
 *     (ui_wm_task_rect, button k of ui_wm_task_slots) is 40 dp wide, 4 dp
 *     apart, from task_x0 (one past task_x1 is neither drawn nor hit),
 *     from below the taskbar's 1 dp top line to its bottom. Drawn: its
 *     icon (the pin's, or the window's), 24 dp, centred (a stroke icon in
 *     `accent`, a colour icon in its own colours); a button with a window
 *     (minimised included): a 2 dp `accent` line along its bottom, 16 dp
 *     wide, centred; the focused window's button and a pressed one: a
 *     `surface.active` plate and the line 24 dp wide (a pressed pin with
 *     no window: the plate alone); hover: the plate alone. A left click
 *     on a pin's button with no window leaves the pin in pin_open
 *     (UI_EV_PIN_OPEN; the owner opens it); on a button with a window, as
 *     the window buttons above. The Alt+Tab ring and the keyboard focus's
 *     ring: 2 dp `accent`, radius 4 dp, 2 dp inside the button;
 *   - 1.5 stage 15f: the tooltip: the pointer resting on a button (no
 *     button held, nothing pressed) for UI_WM_TIP_TICKS (ui_wm_tip_poll)
 *     shows its title (the window's, or the pin's) in the regular font
 *     cut with "..." to 320 dp, `text` on a `surface` plate of radius 4
 *     dp with a 1 dp `border.panel` edge, 8 dp beside the text and 28 dp
 *     tall, centred across over the button, its bottom 8 dp above the
 *     taskbar's top, kept 8 dp inside the screen's sides; it hides when
 *     the pointer leaves the button, and a press (ui_wm_tip_press) hides
 *     it until the pointer leaves the button. With the taskbar's keyboard
 *     focus (ui_wm_task_focus) the focused button's tooltip shows at once;
 *   - Alt+Tab (ui_wm_switch_*): the windows in most-recently-focused order
 *     (minimised ones included); the first step marks the one after the
 *     focused window (back: the last), each further step the next
 *     (back: the previous), with a 2 dp `accent` ring of radius 4 dp, 2 dp
 *     inside its taskbar button; the commit restores, raises and focuses
 *     the marked window; cancel just removes the ring.
 *   - 1.6a R4-2c (docs/plans/1.6.md C7, R-12 and R-13): the floating
 *     taskbar. With a dock (ui_wm_set_dock; dock_core.h) button k is the
 *     dock's item lead + k as drawn (magnified tiles included; none past
 *     the dock's items), hit by its drawn rectangle, even above bar_y
 *     (over a window there: the tile is drawn on top, so it is hit first).
 *     The fixed pins (ui_wm_set_fixed: Files and Console) come before the
 *     owner's pins, which skip a fixed key; ui_wm_pin_src maps a button's
 *     pin back. A tile is drawn as its rounded square (radius
 *     UI_TASK_TILE_RADIUS dp) in the app's colour (the pin's or window's
 *     `tile`; 0: UI_TILE_PIN, slate), mixed UI_TASK_PRESS_MIX/256 toward
 *     black while pressed; a 1 dp edge (the theme's: white in Dark, navy in
 *     Light) at UI_TASK_EDGE_ALPHA on its border (R-12); its icon, 60 % of the tile, centred, white (on an
 *     app's tile a colour icon as its white silhouette; on a pin with no
 *     app colour a colour icon in its own colours); an open window's dot (5 dp, `#22D3EE`,
 *     half strength while minimised) 4 dp under the tile's centre bottom;
 *     the Alt+Tab ring and the keyboard focus's ring 2 dp outside the
 *     tile, radius UI_TASK_TILE_RADIUS + 2 dp. The tooltip becomes the name
 *     plate: shown at once (no rest), radius 6 dp, its bottom 8 dp above
 *     the tile's largest size at the peak (dock_target), centred over the
 *     tile's rest centre.
 *
 * 1.5 stage 9 (docs/plans/1.5.md, C4): resizing by the edges and corners.
 *   - a window whose owner sets `resizable` (with its minimum size min_w x
 *     min_h, in pixels) has a grab band of ui_window_band(s) = 8 dp
 *     (ui_px(8, s): 8 px at 100 %, 10 at 125 %, 12 at 150 %, 16 at 200 %)
 *     inside each edge of its rectangle (ui_window_edges): left, right,
 *     top, bottom, and where two meet, a corner. The title-bar buttons come
 *     first (the top-right corner is the close button); no band while the
 *     window is maximised or minimised;
 *   - a left press in the band raises and focuses the window (as on its
 *     body) and starts a resize, which keeps the pointer (capture) until the
 *     button is released: the band's edges follow the pointer 1:1 from the
 *     press, the opposite edges stay (ui_wm_resize_rect, below); the
 *     release logs UI_EV_RESIZE if the rectangle changed;
 *   - ui_wm_resize_rect: the size stays between the minimum and the
 *     largest, the screen's width by the area above the taskbar (or the
 *     size it started with, if larger); a moving edge never goes further off
 *     the screen than it started (left >= min(0, its start), right <=
 *     max(W, its start), top >= 0, bottom <= the taskbar's top), and 48 dp
 *     stay on the screen (right >= min(48 dp, its start), left <= max(W -
 *     48 dp, its start)). A rectangle the rules allowed at the start is
 *     always allowed, so the window never jumps;
 *   - a resized window keeps its size when maximised and restored, and
 *     opens again at its own size (w x h; sizes are not saved). Its client
 *     is painted in its own size, centred across the window, from its top
 *     (as a maximised window's).
 *   - 1.5 stage 12: a window whose owner sets `grows` (Files, the Text
 *     Viewer) has its client painted at the window's present rectangle,
 *     maximised, resized or not (its owner lays the client out to fit).
 *
 * 1.5 stage 9b (docs/plans/1.5.md, C4 and item (6)): snapping and the
 * window shortcuts.
 *   - snapping: when a title-bar drag ends with the pointer above the
 *     taskbar and within ui_window_snap_zone(s) = 4 dp of the screen's top
 *     edge, a window that can maximise is maximised; within 4 dp of the
 *     left or right edge, a resizable window whose minimum fits fills that
 *     half, (0, 0, W / 2, bar) or (W / 2, 0, W - W / 2, bar) (UI_EV_SNAP).
 *     The rectangle it had when the drag began is kept (normal_r) for the
 *     restore, and the drag logs no UI_EV_DRAG then. A snapped window has
 *     no grab band;
 *   - dragging away: a title-bar press on a maximised or snapped window,
 *     then a move of more than 4 dp from the press, restores it
 *     (UI_EV_UNMAXIMISE or UI_EV_UNSNAP) at its kept size under the
 *     pointer (the pointer's place across the title bar in proportion, its
 *     offset down from the top kept; clamped), and the drag goes on from
 *     there (UI_EV_DRAG on the release);
 *   - ui_wm_shortcut (deskkeys_core.h maps the keys): each logs one
 *     UI_EV_SHORTCUT first, then acts on the focused window: Super+Up
 *     maximises (if it can; a snapped window keeps its kept rectangle);
 *     Super+Down restores a maximised or snapped window, else minimises
 *     (if it has the button); Super+Left and Super+Right snap a resizable
 *     window to that half (on the other half: restored); Alt+F4 closes it
 *     (UI_EV_CLOSE_KEY); Super+D minimises every shown window and keeps
 *     them, and the next Super+D restores them in their order with the
 *     focus as it was, unless a window was opened, closed, restored,
 *     minimised, maximised, restored from maximised, snapped or unsnapped
 *     in between by anything else (the set is dropped and the press starts
 *     again); Super+M minimises every shown window and keeps them;
 *     Super+Shift+M restores the kept ones still open and minimised, in
 *     their order, and forgets them; Super+Pause only logs (the desktop
 *     opens About). The count of windows changed goes in the event.
 */

#include <stdbool.h>
#include <stdint.h>
#include "kernel/display/dock_core.h"
#include "kernel/display/ui_draw.h"
#include "kernel/display/ui_font.h"
#include "kernel/display/ui_rect.h"
#include "kernel/display/ui_theme.h"
#include "kernel/display/ui_widget.h"

#define UI_WINDOWS_MAX   6      /* 1.5 stage 8: 4 -> 6 (C4) */
#define UI_WM_EVENTS     32     /* 1.5 stage 8: 16 -> 32 (a restore logs more) */
#define UI_WM_DCLICK_TICKS 50u  /* 1.5 stage 8: 500 ms at 100 Hz */
#define UI_TASK_PINS_MAX 9      /* 1.5 stage 15f: the owner's taskbar pins (pins_core.h's TPINS_MAX) */
#define UI_TASK_FIXED_MAX 2     /* 1.6a R4-2c: the fixed pins (Files, Console) */
#define UI_TASK_ALL_PINS (UI_TASK_FIXED_MAX + UI_TASK_PINS_MAX)
#define UI_TASK_SLOTS    (UI_TASK_ALL_PINS + UI_WINDOWS_MAX)
#define UI_TASK_TILE_RADIUS 9   /* 1.6a R4-2c: dp */
#define UI_TASK_EDGE_ALPHA  ui_mixv(UI_X_TILE_EDGE) /* 1.6a R4-2c (R-12): the tile edge; S4b: the theme's */
#define UI_TASK_PRESS_MIX   31  /* 1.6a R4-2c: pressed, 0.12 toward UI_TASK_PRESS_RGB */
#define UI_TASK_PRESS_RGB   0x000000u   /* black (the owner, 26 Dec: white put slate pins' tints under 3:1) */
#define UI_TILE_FILES       0x1E6FD9u   /* 1.6a R4-2c: the apps' tile colours (C7.3) */
#define UI_TILE_CONSOLE     0x334155u
#define UI_TILE_ABOUT       0x0F2A4Au
#define UI_TILE_SETTINGS    0x475569u   /* 1.6a S4c-2 (R-24) */
#define UI_TILE_PIN         0x334155u   /* a tile with no app colour (a pinned item, a window): slate */
#define UI_TILE_ICON        0xFFFFFFu   /* an icon on an app's tile (1.6a S4b: the edge is the theme's) */
#define UI_WM_TIP_TICKS  50u    /* 1.5 stage 15f: the tooltip after 500 ms at 100 Hz */
#define UI_WM_TIP_TEXT   128    /* the tooltip's text as shown (cut with "...") */

/* 1.5 stage 8: a window's title-bar buttons beside close. */
#define UI_WIN_MINIMISE 0x1u
#define UI_WIN_MAXIMISE 0x2u

/* 1.5 stage 9: the edges a point of the grab band lies on (ui_window_edges). */
#define UI_EDGE_LEFT   0x1u
#define UI_EDGE_RIGHT  0x2u
#define UI_EDGE_TOP    0x4u
#define UI_EDGE_BOTTOM 0x8u

/* 1.5 stage 9b: a window's snapped half (ui_window.snapped). */
#define UI_SNAP_NONE  0u
#define UI_SNAP_LEFT  1u
#define UI_SNAP_RIGHT 2u

/* 1.5 stage 9b: the shortcuts ui_wm_shortcut carries out (deskkeys_core.h). */
enum ui_wm_shortcut {
    UI_SC_UP, UI_SC_DOWN, UI_SC_LEFT, UI_SC_RIGHT, UI_SC_SHOW_DESKTOP, UI_SC_MINIMISE_ALL, UI_SC_RESTORE_ALL,
    UI_SC_ABOUT, UI_SC_CLOSE
};

struct ui_window {
    /* Set by the window's owner. */
    const char *name;           /* in the log: "About" */
    const char *title;
    int icon;                   /* ui_icon.h */
    int32_t w, h;               /* pixels */
    bool esc_closes;
    uint32_t buttons;           /* 1.5 stage 8: UI_WIN_MINIMISE | UI_WIN_MAXIMISE (0: close only) */
    void (*paint)(const struct ui_canvas *c, struct rect r, void *ctx);     /* the client, inside r */
    void *ctx;
    bool resizable;             /* 1.5 stage 9: the grab band (min_w x min_h the smallest size) */
    int32_t min_w, min_h;
    bool grows;                 /* 1.5 stage 12: its client painted at the window's present size (Files) */
    bool fx;                    /* 1.6a R1: the v0.3 frame (smooth corners, shadow) */
    /* 1.6a R3: the 48 dp integrated header (Files): no icon or title drawn
     * (the client paints its header there), the title-bar buttons d(8)
     * down; only `grip` (relative to r; set by the client as it lays out;
     * empty: the whole header left of the buttons; 1.6a S4c-2: a width
     * below 0: no part of it) drags, double-clicks
     * and takes the window menu, the rest of the header is the body's. */
    bool header;
    struct rect grip;
    /* Kept by the window manager. */
    bool open;
    struct rect r;
    enum ui_button_state close;     /* the close button's state as last drawn */
    bool dirty;                 /* its look (focus or a title-bar button) changed since ui_wm_clean */
    /* 1.5 stage 8. */
    bool minimised, maximised;
    struct rect normal_r;       /* the rectangle before maximise */
    enum ui_button_state min_st, max_st;    /* the minimise and maximise buttons' states */
    enum ui_button_state task_st;           /* its taskbar button's state */
    uint32_t snapped;           /* 1.5 stage 9b: UI_SNAP_* (normal_r kept as for maximise) */
    /* 1.5 stage 15f: what a taskbar pin of this window names ("Files", "Console", "About", or the Text
     * Viewer's file), set by the window's owner; null: it cannot be pinned. */
    const char *pin_key;
    uint32_t tile;              /* 1.6a R4-2c: its taskbar tile's colour (0: UI_TILE_PIN) */
};

/* 1.5 stage 15f: a taskbar pin as the window manager shows it (the owner's
 * pins, ui_wm_set_pins): what it names (a window whose pin_key is the
 * same uses its button), its title (the tooltip, the log) and its icon. */
struct ui_task_pin {
    const char *key;
    const char *title;
    int icon;
    enum ui_button_state st;    /* its button's state while no window uses it */
    uint32_t tile;              /* 1.6a R4-2c: its tile's colour (0: UI_TILE_PIN) */
};

/* 1.5 stage 15f: a taskbar button: a pin (from 0; -1 none) and the window
 * using it (or none), or a window not pinned (pin -1). */
struct ui_task_slot {
    int pin;
    struct ui_window *w;
};

enum ui_hit {
    UI_HIT_DESKTOP, UI_HIT_TASKBAR, UI_HIT_BODY, UI_HIT_TITLE, UI_HIT_CLOSE,
    UI_HIT_MINIMISE, UI_HIT_MAXIMISE, UI_HIT_TASKBUTTON,    /* 1.5 stage 8 */
    UI_HIT_RESIZE,                                          /* 1.5 stage 9: the grab band */
    UI_HIT_TASKPIN                                          /* 1.5 stage 15f: a pin's button, no window */
};

enum ui_wm_event_kind {
    UI_EV_OPEN, UI_EV_RAISE, UI_EV_FOCUS, UI_EV_UNFOCUS, UI_EV_DRAG, UI_EV_CLOSE_BUTTON, UI_EV_CLOSE_ESC,
    UI_EV_CLOSE_STATE,
    /* 1.5 stage 8 */
    UI_EV_MINIMISE, UI_EV_RESTORE, UI_EV_MAXIMISE, UI_EV_UNMAXIMISE, UI_EV_CLOSE_MIDDLE, UI_EV_MIN_STATE,
    UI_EV_MAX_STATE, UI_EV_TASK_STATE, UI_EV_SWITCH_SELECT, UI_EV_SWITCH_CHOSEN, UI_EV_SWITCH_CANCEL,
    UI_EV_RESIZE,               /* 1.5 stage 9 */
    UI_EV_SNAP, UI_EV_UNSNAP, UI_EV_SHORTCUT, UI_EV_CLOSE_KEY,    /* 1.5 stage 9b */
    UI_EV_CLOSE_MENU,           /* 1.5 stage 15c: a window menu's Close (ui_wm_close_menu) */
    /* 1.5 stage 15f: a pin's button state (count: the pin; state), a pin's button clicked (count: the pin;
     * the owner opens it: ui_wm_take_pin_open), the tooltip shown (count: the button; r; text: the title)
     * and hidden, the taskbar's keyboard focus on a button (count; text) and left */
    UI_EV_PIN_STATE, UI_EV_PIN_OPEN, UI_EV_TIP_SHOW, UI_EV_TIP_HIDE, UI_EV_TASK_FOCUS, UI_EV_TASK_UNFOCUS
};

struct ui_wm_event {
    enum ui_wm_event_kind kind;
    struct ui_window *w;        /* none for UI_EV_UNFOCUS */
    struct rect r;              /* OPEN, DRAG: the window's rectangle */
    enum ui_button_state state; /* CLOSE_STATE */
    enum ui_wm_shortcut sc;     /* 1.5 stage 9b: SHORTCUT: which one */
    uint32_t count;             /* SHORTCUT: the windows it changed; SNAP: the half */
    bool restored;              /* SHORTCUT Super+D: it restored (else minimised) */
    const char *text;           /* 1.5 stage 15f: TIP_SHOW, TASK_FOCUS, PIN_*: the button's title */
};

struct ui_wm {
    int32_t width, height, bar_y;
    uint32_t scale;
    struct ui_damage *damage;
    struct ui_window *z[UI_WINDOWS_MAX];    /* the open windows, bottom to top */
    uint32_t n;
    struct ui_window *focus;
    int32_t x, y;               /* the pointer */
    bool left;                  /* the left button held */
    struct ui_window *drag;     /* the window being dragged (it has the pointer) */
    int32_t grab_x, grab_y;     /* the pointer when the drag started */
    struct rect grab_r;         /* the window then */
    struct ui_window *pressed;  /* the window whose title-bar button (pressed_part) was pressed */
    struct ui_wm_event ev[UI_WM_EVENTS];    /* what the last call changed, in order */
    uint32_t n_ev;
    uint32_t lost_ev;           /* events not kept (the list full) */
    /* 1.5 stage 8. */
    enum ui_hit pressed_part;   /* UI_HIT_CLOSE, UI_HIT_MINIMISE or UI_HIT_MAXIMISE */
    struct ui_window *order[UI_WINDOWS_MAX];    /* the taskbar's order: as they opened (n of them) */
    struct ui_window *mru[UI_WINDOWS_MAX];      /* most recently focused first (n of them) */
    struct ui_window *task_pressed;             /* the window whose taskbar button is pressed */
    int32_t task_x0, task_x1;   /* the taskbar buttons' span (ui_wm_set_taskbar) */
    bool switching;             /* Alt+Tab: a window marked */
    uint32_t switch_i;          /* its place in mru */
    struct ui_window *target;   /* the marked window */
    uint64_t now;               /* the time in ticks (ui_wm_set_now) */
    struct ui_window *click_w;  /* the window whose title bar the last click was on (or none) */
    uint64_t click_at;          /* that click's release */
    int32_t click_x, click_y;   /* that click's press */
    int32_t press_x, press_y;   /* the last left press */
    /* 1.5 stage 9: the window being resized (it has the pointer) and the
     * edges that move; the grab in grab_x, grab_y, grab_r. */
    struct ui_window *resize;
    uint32_t resize_edges;
    /* 1.5 stage 9b: the drag of a maximised or snapped window was dragged
     * away (restored); Super+D's and Super+M's kept windows; the changes
     * since Super+D kept its set. */
    bool dragged_away;
    struct ui_window *shown_set[UI_WINDOWS_MAX];
    uint32_t shown_n;
    struct ui_window *shown_focus;
    bool shown_valid;
    uint32_t changes, shown_changes;
    struct ui_window *minall_set[UI_WINDOWS_MAX];
    uint32_t minall_n;
    /* 1.5 stage 15f (docs/plans/1.5.md, note (17)(e)): the taskbar's pins,
     * the pin whose button is pressed (-1), the pin clicked for the owner
     * to open (-1), the tooltip (the button the pointer rests on and since
     * when, the button a press blocked until the pointer leaves it, shown
     * or not, on which button, its rectangle and text), the button with
     * the keyboard focus (-1) and the font the tooltip is measured with. */
    struct ui_task_pin pins[UI_TASK_ALL_PINS];  /* 1.6a R4-2c: the fixed ones first */
    uint32_t npins;
    /* 1.6a R4-2c: the fixed pins (nfixed of them, first in pins), each
     * pin's place in the owner's list (-1: fixed), the dock. */
    struct ui_task_pin fixed[UI_TASK_FIXED_MAX];
    uint32_t nfixed;
    int8_t pin_src[UI_TASK_ALL_PINS];
    const struct dock *dock;
    int32_t dock_lead;
    int pin_pressed, pin_open;
    int tip_slot, tip_block, tip_shown;
    uint64_t tip_since;
    bool tip_on;
    struct rect tip_r;
    char tip_text[UI_WM_TIP_TEXT];
    int kfocus;
    const struct font *font;
};

/* Pixels of the frame: the title bar (32 dp), the edge (1 dp), the corner
 * radius (6 dp). */
int32_t ui_window_title_h(uint32_t s);
int32_t ui_window_edge(uint32_t s);
int32_t ui_window_radius(uint32_t s);

/* The window's size for a client of cw x ch pixels below the title bar,
 * inside the edge (the Console window: the 80 x 25 grid). */
void ui_window_size_for_client(uint32_t s, int32_t cw, int32_t ch, int32_t *w, int32_t *h);

/* The close button's target of a window at r. 1.6a R3: each title-bar
 * button is ui_window_button_w(s) = 40 dp wide (it was tb) and tb tall,
 * its icon 12 dp (it was 16); the close glyph is `text.on.danger` on its
 * hover and pressed fills (ui_metrics.h; the Design Guide, section 4). */
int32_t ui_window_button_w(uint32_t s);
struct rect ui_window_close_rect(struct rect r, uint32_t s);

/* 1.6a R3: the top part a window's frame owns: ui_window_title_h(s), or
 * d(48) for a window with the integrated header. ui_window_part_rect's
 * buttons lie d(8) down in a header (the close button's included: use it,
 * not ui_window_close_rect, for a window that may have one). */
int32_t ui_window_head_h(const struct ui_window *w, uint32_t s);

/* Draws window w at r (the rules above) with the fonts of scale s. */
void ui_window_draw(const struct ui_canvas *c, const struct ui_window *w, struct rect r, bool active,
                    enum ui_button_state close, uint32_t s, const struct ui_fonts *f);

/* 1.6a R1: the smooth corner's radius (14 dp), the pixels a window at r
 * can touch (with fx, its shadow's too), and the fx composition (the rules
 * above): from src (the window's surface, painted by ui_window_draw at
 * (0, 0)), or with src null painted here. */
int32_t ui_window_fx_radius(uint32_t s);
struct rect ui_window_extent(const struct ui_window *w, struct rect r, uint32_t s);
void ui_window_draw_fx(const struct ui_canvas *c, const struct ui_window *w, struct rect r, const struct surface *src,
                       bool active, enum ui_button_state close, uint32_t s, const struct ui_fonts *f);

/* 1.6a R3 (decision Q1: translucent windows, "wallpaper only", the way C
 * of the pre-code report): after a window at r is drawn on c, each pixel
 * inside its shape (a corner pixel only where the v0.3 frame's coverage,
 * radius ui_window_fx_radius(s) clamped to half the size, is 256) whose
 * colour is exactly `surface.window` or `surface.side` (its background) is
 * mixed over the wallpaper's pixel at the same place (`wall`, the cached
 * wallpaper, the screen's size) by UI_WINDOW_SEE_A = 184 (0.72): the
 * window shows the wallpaper softly through its background, never what
 * lies between (icons, other windows), and every text, icon and edge
 * stays as drawn. Null wall: nothing changes. The desktop calls it for
 * every window (1.6a R4, the owner's decision Q7: dragged ones too); the
 * window stays an occluder (ui_window_solid). */
#define UI_WINDOW_SEE_A 184
void ui_window_see_through(const struct ui_canvas *c, struct rect r, uint32_t s, const struct surface *wall);

/* 1.6a R4 (blend while copying): ui_window_draw_fx and then
 * ui_window_see_through, pixel for pixel; with a source and a wallpaper
 * in one pass (ui_fx_round_compose_see: each pixel of the surface read and
 * written once). Null wall: ui_window_draw_fx alone. */
void ui_window_draw_fx_see(const struct ui_canvas *c, const struct ui_window *w, struct rect r,
                           const struct surface *src, bool active, enum ui_button_state close, uint32_t s,
                           const struct ui_fonts *f, const struct surface *wall);

/* 1.6a R4-2 (frosted glass, R-11): the same two calls over any backdrop
 * (ui_fx.h: the wallpaper in place, ui_backdrop_plain, or its frosted
 * copy, ui_frost_backdrop) at strength alpha (the owner's Subtle 220,
 * Medium 184 = UI_WINDOW_SEE_A, Strong 160). The two calls above are
 * these with ui_backdrop_plain(wall) at UI_WINDOW_SEE_A. Null or empty
 * bd: nothing seen through (ui_window_draw_fx alone). */
#define UI_GLASS_SUBTLE 220             /* 0.86 */
#define UI_GLASS_MEDIUM UI_WINDOW_SEE_A /* 0.72, the default */
#define UI_GLASS_STRONG 160             /* 0.625 (the owner: not the concept's 0.56) */
struct ui_backdrop;
void ui_window_see_through_bd(const struct ui_canvas *c, struct rect r, uint32_t s, const struct ui_backdrop *bd,
                              int64_t alpha);
void ui_window_draw_fx_see_bd(const struct ui_canvas *c, const struct ui_window *w, struct rect r,
                              const struct surface *src, bool active, enum ui_button_state close, uint32_t s,
                              const struct ui_fonts *f, const struct ui_backdrop *bd, int64_t alpha);

/* 1.6a R3 (the speed-up; compositor.h, comp_occlude): the part of a
 * window at r whose every pixel its drawing sets whatever lay under it
 * (ui_window_draw, ui_window_draw_fx with or without its surface, or its
 * surface through ui_blit_round at ui_window_radius): r without its corner
 * rows, those of the v0.3 frame's radius for a window with fx; empty if
 * nothing is left. Only the corners mix with what is under them. */
struct rect ui_window_solid(const struct ui_window *w, struct rect r, uint32_t s);

/* A manager for a width x height screen whose taskbar starts at row
 * bar_y, at scale s; damage goes to d. */
void ui_wm_init(struct ui_wm *m, int32_t width, int32_t height, int32_t bar_y, uint32_t s, struct ui_damage *d);

/* Where a w x h window opens (placement, above), the open windows as they are. */
struct rect ui_wm_place(const struct ui_wm *m, int32_t w, int32_t h);

/* r moved to the nearest place the clamp allows. */
struct rect ui_wm_clamp(const struct ui_wm *m, struct rect r);

/* What is at (x, y), from the top down; *w the window hit (or none). */
enum ui_hit ui_wm_hit(const struct ui_wm *m, int32_t x, int32_t y, struct ui_window **w);

/* Opens w (or raises and focuses it if it is open). False if
 * UI_WINDOWS_MAX windows are open already. */
bool ui_wm_open(struct ui_wm *m, struct ui_window *w);

/* The pointer at (x, y) (clamped to the screen by the caller), then the
 * left button pressed (down) and/or released (up) there. */
void ui_wm_pointer(struct ui_wm *m, int32_t x, int32_t y, bool down, bool up);

/* Esc: closes the focused window if it closes on Esc; true if it did. */
bool ui_wm_esc(struct ui_wm *m);

/* 1.3 stage 5: the menus take the pointer (the Super key opened the M
 * menu): a held left button is let go here as if released, except that a
 * pressed close button closes nothing: a drag ends where the window is
 * (its event if it moved), the close button is no longer pressed, and
 * the release that follows is ignored (the button is no longer held). */
void ui_wm_cancel(struct ui_wm *m);

/* 1.3 stage 4b: where a key goes (decision 7, as amended in stage 3b; the
 * Design Guide, section 8), for one key event, pressed or released:
 *   - no window focused: a press opens the Console window `console` (or
 *     raises it) and focuses it, and is not typed: UI_KEY_OPENED; a
 *     release does nothing (UI_KEY_TAKEN);
 *   - `console` focused: the console takes the key, Esc included (Esc
 *     does not close the Console window): UI_KEY_TO_CONSOLE;
 *   - another window focused: Esc pressed closes it if it closes on Esc
 *     (ui_wm_esc); every key: UI_KEY_TAKEN (nothing else happens). */
enum ui_key_route { UI_KEY_TAKEN, UI_KEY_OPENED, UI_KEY_TO_CONSOLE };
enum ui_key_route ui_wm_key(struct ui_wm *m, struct ui_window *console, bool pressed, bool esc);

/* The close button's state for w now (the rules above). */
enum ui_button_state ui_wm_close_state(const struct ui_wm *m, const struct ui_window *w);

/* Empties the event list (each call above adds to it). */
void ui_wm_clear_events(struct ui_wm *m);

/* ---- 1.5 stage 8 ---- */

/* The target of title-bar button `part` (UI_HIT_CLOSE, UI_HIT_MAXIMISE or
 * UI_HIT_MINIMISE) of w at r; an empty rectangle if w has no such button. */
struct rect ui_window_part_rect(const struct ui_window *w, struct rect r, uint32_t s, enum ui_hit part);

/* The state of title-bar button `part` of w now (as the close button's). */
enum ui_button_state ui_wm_part_state(const struct ui_wm *m, const struct ui_window *w, enum ui_hit part);

/* The taskbar buttons' span: from x0 to at most x1. */
void ui_wm_set_taskbar(struct ui_wm *m, int32_t x0, int32_t x1);

/* Taskbar button k (0 to n - 1, in m->order). */
struct rect ui_wm_task_rect(const struct ui_wm *m, uint32_t k);

/* The taskbar buttons' strip (every button's place, damaged as a whole). */
struct rect ui_wm_task_strip(const struct ui_wm *m);

/* Draws the taskbar buttons (the rules above) with the fonts of m's scale. */
void ui_wm_draw_taskbar(const struct ui_canvas *c, const struct ui_wm *m, const struct ui_fonts *f);
/* 1.6a R4-3: a tile as the taskbar draws one (above): b filled in `tile`
 * (0: UI_TILE_PIN), mixed toward black while pressed, radius R, the theme's
 * edge `edge` px wide at UI_TASK_EDGE_ALPHA, its icon at 60 % (an app's
 * colour icon as its white silhouette); the M panel and the App grid draw
 * their tiles with it. */
void ui_wm_tile_paint(const struct ui_canvas *in, struct rect b, int32_t R, uint32_t tile, int icon, bool pressed,
                      int32_t edge);

/* The time in ticks, before a pointer call (for the double click). */
void ui_wm_set_now(struct ui_wm *m, uint64_t now);

/* The middle button pressed at (x, y): on a taskbar button, its window
 * closes (UI_EV_CLOSE_MIDDLE). */
void ui_wm_middle(struct ui_wm *m, int32_t x, int32_t y);

/* Restores (if minimised), raises and focuses w (an open window). */
void ui_wm_activate(struct ui_wm *m, struct ui_window *w);

/* Minimise w; maximise or restore w (toggle). */
void ui_wm_minimise(struct ui_wm *m, struct ui_window *w);
void ui_wm_toggle_maximise(struct ui_wm *m, struct ui_window *w);

/* Alt+Tab: one step (back for Shift+Alt+Tab; false with no open window),
 * the commit (Alt released) and cancel (Esc). */
bool ui_wm_switch_step(struct ui_wm *m, bool back);
void ui_wm_switch_commit(struct ui_wm *m);
void ui_wm_switch_cancel(struct ui_wm *m);

/* ---- 1.5 stage 9 ---- */

/* The grab band's width in pixels: 8 dp. */
int32_t ui_window_band(uint32_t s);

/* The edges (UI_EDGE_*) of w at r whose band holds (x, y); 0 outside the
 * band, outside r, or if w is not resizable, maximised or minimised. */
uint32_t ui_window_edges(const struct ui_window *w, struct rect r, uint32_t s, int32_t x, int32_t y);

/* Where a resize of w that started at g puts it after the pointer moved
 * (dx, dy) since the press, moving `edges` (the rules above). */
struct rect ui_wm_resize_rect(const struct ui_wm *m, const struct ui_window *w, struct rect g, uint32_t edges,
                              int64_t dx, int64_t dy);

/* ---- 1.5 stage 9b ---- */

/* The snap zone and the drag-away distance in pixels: 4 dp. */
int32_t ui_window_snap_zone(uint32_t s);

/* The rectangle of half `side` (UI_SNAP_LEFT or UI_SNAP_RIGHT). */
struct rect ui_wm_half_rect(const struct ui_wm *m, uint32_t side);

/* Snaps w to half `side` (a resizable window whose minimum fits; on the
 * other half, or with side UI_SNAP_NONE: restored). False if nothing changed. */
bool ui_wm_snap(struct ui_wm *m, struct ui_window *w, uint32_t side);

/* Carries out shortcut sc (the rules above); returns the windows it changed. */
uint32_t ui_wm_shortcut(struct ui_wm *m, enum ui_wm_shortcut sc);

/* 1.5 stage 15c: closes w (a window menu's Close; UI_EV_CLOSE_MENU), as the
 * close button does; nothing if w is not open. */
void ui_wm_close_menu(struct ui_wm *m, struct ui_window *w);

/* ---- 1.5 stage 15f: the taskbar's pins, the tooltip, the keyboard focus ---- */

/* The taskbar's pins: n of them (at most UI_TASK_PINS_MAX), their key,
 * title and icon copied (the strings stay the owner's). */
void ui_wm_set_pins(struct ui_wm *m, uint32_t n, const struct ui_task_pin *pins);

/* The pin naming key (or a window's pin_key), or -1. */
int ui_wm_pin_of(const struct ui_wm *m, const char *key);

/* 1.6a R4-2c: the fixed pins (at most UI_TASK_FIXED_MAX; Files and
 * Console), before the owner's; the owner's are dropped until the next
 * ui_wm_set_pins (the desktop sets the fixed ones once, at its start). */
void ui_wm_set_fixed(struct ui_wm *m, uint32_t n, const struct ui_task_pin *pins);

/* 1.6a R4-2c: pin p's place in the owner's list (ui_wm_set_pins), -1 for
 * a fixed pin, -2 for no such pin. */
int ui_wm_pin_src(const struct ui_wm *m, int p);

/* 1.6a R4-2c: the buttons at the dock's items lead + k (0: as before
 * R4-2c, from task_x0). */
void ui_wm_set_dock(struct ui_wm *m, const struct dock *d, int32_t lead);

/* 1.6a R4-2c: where the name plate of button k goes (its size from the
 * text), as the rules above say. */
struct rect ui_wm_plate_rect(const struct ui_wm *m, uint32_t k, int32_t w, int32_t h);

/* The taskbar's buttons in order (the rules above) into out (at least
 * UI_TASK_SLOTS of them); their number. */
uint32_t ui_wm_task_slots(const struct ui_wm *m, struct ui_task_slot *out);

/* The button at (x, y) (from 0), or -1; the button window w uses, or -1. */
int ui_wm_task_at(const struct ui_wm *m, int32_t x, int32_t y);
int ui_wm_task_slot_of(const struct ui_wm *m, const struct ui_window *w);

/* The pin a click left to open (UI_EV_PIN_OPEN), or -1; cleared. */
int ui_wm_take_pin_open(struct ui_wm *m);

/* The font the tooltip is measured and drawn with (the regular font). */
void ui_wm_set_font(struct ui_wm *m, const struct font *f);

/* A press anywhere (the left, right or middle button; the owner's for the
 * right and middle): the tooltip hidden until the pointer leaves the
 * button it is on; the keyboard focus left. */
void ui_wm_tip_press(struct ui_wm *m);

/* The tooltip's clock (now in ticks): shown once the pointer rested on a
 * button UI_WM_TIP_TICKS; with `allowed` false (a menu or a dialog open)
 * hidden. */
void ui_wm_tip_poll(struct ui_wm *m, uint64_t now, bool allowed);

/* Draws the tooltip (if shown; the rules above). */
void ui_wm_draw_tip(const struct ui_canvas *c, const struct ui_wm *m, const struct ui_fonts *f);

/* The taskbar's keyboard focus (Super+T): its first button focused, its
 * tooltip shown; false with no button. */
bool ui_wm_task_focus(struct ui_wm *m);

/* With the keyboard focus: dir 1 the next button, -1 the one before
 * (wrapping around); ui_wm_task_enter: its button clicked (as a left
 * click), the focus left; ui_wm_task_unfocus: the focus left (Esc, Tab, a
 * press). */
void ui_wm_task_move(struct ui_wm *m, int dir);
void ui_wm_task_enter(struct ui_wm *m);
void ui_wm_task_unfocus(struct ui_wm *m);

/* 1.5 stage 17 (note (19)(a)): no window focused (UI_EV_UNFOCUS once), as
 * a left press on the desktop does; a right press on the desktop or an
 * icon calls it before the menu opens. */
void ui_wm_unfocus(struct ui_wm *m);

/* 1.5 stage 17 (note (20) (f)): desktop.c's rule for a right press on the
 * desktop or an icon (over_desk: the press is on the desktop; menus_left:
 * a menu holds the left button): unless the left button is held or Alt+Tab
 * marks a window, no window keeps the focus (ui_wm_unfocus); true if so. */
bool ui_wm_desk_right(struct ui_wm *m, bool over_desk, bool menus_left);

#endif
