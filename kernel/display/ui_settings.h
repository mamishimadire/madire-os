#ifndef MADIRE_DISPLAY_UI_SETTINGS_H
#define MADIRE_DISPLAY_UI_SETTINGS_H

/*
 * Madire Settings' window content, the pure part (1.6a S4c-2; docs/plans/
 * 1.6.md, C4, R-24 and R-25; the Design Guide, section 19; host unit tests
 * in tests/unit/test_ui_settings.c). tests/desktop_ref.py draws the same
 * picture from the same numbers (settings_client). No file access, no
 * theme change and no printing here: the desktop (desktop.c) asks this file
 * what was chosen and does it.
 *
 * All sizes in dp through ui_px. The window's rectangle r, 720 x 552 at
 * first, 720 x 528 at least; no page scrolls.
 *   - The sidebar, 200 wide, `surface.side`, a 1 dp `border` line at its
 *     right; "Settings" bold at (20, 17); five rows (10, 56 + 38 i), 180 x
 *     34, radius 7: an 18 icon at (12, 8), the name at (42, 9). The page
 *     shown: `row.sel` with a 3 x 18 `accent` bar, its icon `accent`, its
 *     name bold in `text.selected`; under the pointer `surface.active`.
 *   - The page's name bold in the 48 dp header, centred over the page less
 *     the window's buttons (120).
 *   - The page: a 472 wide column centred in the rest of the window, from
 *     y 60. In Live mode, or with /home read-only, first a 32 high line
 *     that says how long changes last; the rest 42 lower.
 *   - Cards: radius 12, `surface`, a 1 dp `border` edge. A card to click
 *     has its edge in `accent` under the pointer.
 *   - The three-way control: 32 high, radius 8, `surface.active`; the
 *     choice's segment radius 6 in `accent`, its name bold in
 *     `text.on.accent`.
 *   - The switch: 40 x 22, radius 11: on `accent` with the knob
 *     `text.on.accent` at the right, off `switch.off` with a white knob at
 *     the left (R-24); greyed: 110 of 256, the knob 140.
 *   - The focus ring: 2 dp `accent`, 4 outside the control (7 outside an
 *     accent or a background, whose choice mark is at 4; on the edge of
 *     a sidebar row). Shown after a key, hidden by a press of the pointer.
 *
 * Keys: Tab and Shift+Tab go through the controls (the sidebar one stop,
 * and each group of choices one stop, entered at its choice); the arrows
 * move inside them; Space or Enter acts; Esc closes the window.
 */

#include <stdbool.h>
#include <stdint.h>
#include "kernel/display/ui_draw.h"
#include "kernel/display/ui_font.h"
#include "kernel/settings/settings_core.h"

#define UI_SETTINGS_TITLE "Settings"
#define UI_SETTINGS_W_DP 720
#define UI_SETTINGS_H_DP 552
#define UI_SETTINGS_MIN_H_DP 528
#define UI_SETTINGS_ABOUT_ROWS 5

enum ui_settings_page { US_HOME, US_COLOURS, US_BACKGROUND, US_DESKTOP, US_ABOUT, US_PAGES };

/* The controls. Each group is a run of numbers (ui_settings.c's table). */
enum ui_settings_part {
    US_NONE,
    US_NAV,                                             /* the sidebar: US_NAV + page */
    US_CARD = US_NAV + US_PAGES,                        /* Home: US_CARD + page - 1 */
    US_MODE = US_CARD + US_PAGES - 1,                   /* Dark, Light */
    US_ACCENT = US_MODE + 2,                            /* US_ACCENT + enum settings_accent */
    US_GLASS = US_ACCENT + SETTINGS_ACCENTS,            /* US_GLASS + enum settings_glass */
    US_TILE = US_GLASS + SETTINGS_GLASSES,              /* US_TILE + enum settings_background */
    US_SIZE = US_TILE + SETTINGS_BACKGROUNDS,           /* Small, Medium, Large */
    US_AUTO = US_SIZE + 3,
    US_ALIGN,
    US_SHOW,
    US_COPY,                                            /* About's Copy button */
    US_PARTS
};

enum ui_settings_note { US_NOTE_NONE, US_NOTE_LIVE, US_NOTE_READONLY };

enum ui_settings_key { US_KEY_TAB, US_KEY_BACKTAB, US_KEY_LEFT, US_KEY_RIGHT, US_KEY_UP, US_KEY_DOWN, US_KEY_ACT };

struct ui_settings {
    /* Given by the desktop. */
    uint32_t scale;
    struct ui_fonts fonts;
    struct settings set;            /* what is shown on the screen now */
    uint8_t note;                   /* enum ui_settings_note */
    bool desk_on;                   /* the desktop's icons can be changed (else their controls are greyed) */
    uint8_t icon_size;              /* 0 Small, 1 Medium, 2 Large */
    bool automatic, align, show;
    const char *about[UI_SETTINGS_ABOUT_ROWS];  /* ui_about.h's rows, whole */
    /* The window's own. */
    uint8_t page;                   /* enum ui_settings_page */
    uint8_t focus, hover, pressed;  /* enum ui_settings_part */
    bool ring;                      /* the focus ring is shown */
};

/* Home, the focus on its sidebar row, no ring. */
void ui_settings_open(struct ui_settings *u);
/* Another page shown (the focus on its sidebar row). */
void ui_settings_page(struct ui_settings *u, uint8_t page);

/* Whether `part` is on the page shown, and whether it can be used now. */
bool ui_settings_shown(const struct ui_settings *u, int part);
bool ui_settings_enabled(const struct ui_settings *u, int part);

/* A control's rectangle, the window at r ((0, 0, 0, 0) if it is not on the page). */
struct rect ui_settings_rect(const struct ui_settings *u, struct rect r, int part);
/* The control at (x, y) that can be used, or US_NONE. */
int ui_settings_hit(const struct ui_settings *u, struct rect r, int32_t x, int32_t y);

/* The pointer at (x, y) (`in`: over the window and not taken by anything
 * else), the left button down or up, `edge` at the change. The control
 * acted on (pressed and let go on it), or US_NONE; *changed: something is
 * drawn differently. A page's row or card shows the page itself. */
int ui_settings_pointer(struct ui_settings *u, struct rect r, int32_t x, int32_t y, bool in, bool down, bool edge,
                        bool *changed);
/* A key; the results as the pointer's. */
int ui_settings_key(struct ui_settings *u, enum ui_settings_key k, bool *changed);
/* The choices changed elsewhere (the desktop's View menu, a command): a
 * focus on a control that is greyed now moves to the page's sidebar row. */
void ui_settings_refresh(struct ui_settings *u);

/* What of *u decides how a control is drawn besides the values given by the
 * desktop, kept before a pointer or key call; and, after it, the part of
 * the window at r to paint again (empty: none; the whole window when
 * another page is shown). */
struct ui_settings_look {
    uint8_t page, focus, hover, pressed;
    bool ring;
};
void ui_settings_look(const struct ui_settings *u, struct ui_settings_look *l);
struct rect ui_settings_moved(const struct ui_settings *u, struct rect r, const struct ui_settings_look *was);

/* The client, the window at r (its corners and frame are ui_window.c's). */
void ui_settings_paint(const struct ui_canvas *c, struct rect r, void *ctx);

/* A page's name, and a control's name for the log. */
const char *ui_settings_page_name(uint8_t page);

#endif
