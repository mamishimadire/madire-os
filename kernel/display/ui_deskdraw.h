#ifndef MADIRE_DISPLAY_UI_DESKDRAW_H
#define MADIRE_DISPLAY_UI_DESKDRAW_H

/*
 * The desktop's icons and its dialog, drawn (1.5 stage 15b; docs/plans/
 * 1.5.md, C6b, C7, notes (12)(a), (16) and the S15b decisions D3, D7, D8;
 * the Design Guide, sections 5, 9 and 12; tests/desktop_ref.py draws the
 * same pictures from these rules; the layout is ui_deskicons.h's).
 *
 * The icons, a layer between the wallpaper and the windows. Places in dp
 * are ui_px(dp, s) pixels from the icon's cell (ui_deskicons.h). Each
 * icon shown, in icon order:
 *   - its marks (1.6a R3, the concept; the report's G20-G23): a selected
 *     icon's cell filled `accent` at 0.28 (72/256, ui_fill_round_aa,
 *     radius 10 dp) with a 1 dp `accent.2` edge at 0.75 (192/256,
 *     ui_frame_round_aa); the focused icon with the ring (desk_icons' ring
 *     on): a `text` frame 2 dp wide on the cell shrunk by 2 dp (radius
 *     8 dp; `accent` until R3-2, the owner's decision: over the wallpaper
 *     `accent` fell to 1.80:1 on the plate); a drag's target icon: the
 *     cell filled `surface.hover` (radius
 *     10 dp) with a 1 dp `accent` frame;
 *   - its icon (44 dp, ui_icon.h's colour icons) centred across, 6 dp
 *     down, with its 1 dp `bg.deep` edge (note (12)(a)): first the icon in
 *     `bg.deep` alone (ui_cicon_draw_mono) shifted by 1 dp (ui_px(1)) to
 *     each of its eight neighbours (left, right, up, down and the four
 *     diagonals, in the order (-1,-1), (0,-1), (1,-1), (-1,0), (1,0),
 *     (-1,1), (0,1), (1,1)), then the icon in its colours. An item cut to
 *     the clipboard (ui_desk_item's cut; backlog 8.10): the icon in
 *     `bg.deep` unshifted too, then its colours at 0.70 opacity
 *     (ui_cicon_draw_on_dim, mixed towards that `bg.deep` by 77/256);
 *   - its name (ui_name_shown; cut with "..." to the cell's width less
 *     8 dp) in `text` in the label face (ui_fonts_label, Inter 12/500),
 *     centred across, 56 dp down, over its shadow: the same text in black
 *     at 0.50 (ui_text_alpha, 128/256) 1 dp lower. No plate;
 *   - while it is renamed, the text field (ui_textfield.h) at 2 dp in,
 *     50 dp down, the cell's width less 4 dp, 26 dp high, in place of the
 *     name.
 * The Trash is icon 0: UI_ICON_TRASH, or UI_ICON_TRASH_FULL when the
 * Trash holds something; its name "Trash". Then the band (box selection),
 * a 1 dp `accent.2` frame (1.6a S4c: at least 3:1 on the wallpaper in both
 * themes; `accent` before, as Files' own band in ui_list.h still is).
 * The contrast trace (ui_trace.h): the marks, the band and the icons'
 * outlines are recorded against `bg.deep`, the edge and plate colour that
 * lies between them and the wallpaper (the Design Guide, section 12's
 * desktop rows); the text against what it is drawn on.
 *
 * The dialog (D3): a window of ui_window.h's style, always active,
 * 360 x 172 dp, titled "Desktop" with the Desktop folder's icon, centred
 * in the area above the taskbar (as the power dialog, ui_dialog.h); its
 * two lines in `text` (the regular font) at 24 dp across, 56 and 76 dp
 * down, each cut with "..." to 312 dp; its buttons 96 dp wide from 116 to
 * 148 dp down: a question's Cancel from 136 to 232 dp (ui_style_cancel)
 * and its action (the question's label, ui_style_restart, the main
 * action, last) from 240 to 336 dp; a message's one button "OK" from 240
 * to 336 dp (ui_style_restart). The focused button (Cancel when a
 * question opens) has the focus ring while the ring is on.
 * 1.5 stage 15e (the owner's decision, 2026-12-07): a message too long for
 * two lines gets a third, 96 dp down; only then the dialog is 360 x 192 dp
 * and its buttons 20 dp lower (136 to 168 dp down). A message that fits two
 * lines, and every question, keeps the 172 dp dialog as before.
 */

#include <stdbool.h>
#include <stdint.h>
#include "kernel/display/ui_deskicons.h"
#include "kernel/display/ui_draw.h"
#include "kernel/display/ui_font.h"
#include "kernel/display/ui_textfield.h"
#include "kernel/display/ui_widget.h"
#include "kernel/display/ui_window.h"

#define UI_DESK_TRASH_NAME   "Trash"
#define UI_DESK_DLG_TITLE    "Desktop"
#define UI_DESK_DLG_OK       "OK"

struct ui_desk_item {
    const char *name;
    int icon;
    bool cut;                           /* 1.6a R3: cut to the clipboard (drawn dimmed) */
};

struct ui_desk_view {
    const struct desk_icons *icons;
    const struct ui_desk_item *items;   /* items[k] is icon k + 1 */
    bool trash_full;
    int32_t renaming;                   /* the icon renamed, or -1 */
    const struct ui_textfield *field;
    bool band_on;
    struct rect band;
};

/* The icons' layer within the canvas's clip (the rules above). */
void ui_desk_draw(const struct ui_canvas *c, const struct ui_desk_view *v, const struct ui_fonts *f);

/* Icon i's rename field. */
struct rect ui_desk_field_rect(const struct desk_icons *d, uint32_t i);

/* The cells of icons 0 to n - 1 together (their bounding rectangle). */
struct rect ui_desk_bounds(const struct desk_icons *d, uint32_t n);

struct ui_desk_dialog {
    struct ui_window w;                 /* its frame: w.r where it lies, w.close its close button's state */
    uint32_t scale;
    struct ui_fonts fonts;
    const char *line1, *line2;
    const char *label[2];               /* the buttons left to right */
    const char *line3;                  /* 1.5 stage 15e: a third line (null or empty: none, 172 dp) */
    int buttons;                        /* 1 (a message) or 2 (a question) */
    enum ui_button_state st[2];
    int focus;
    bool ring;
};

/* d set up at scale s with fonts f on a screen `width` wide, the taskbar's
 * top at bar_y: a question (two buttons: Cancel, `action`) or, with action
 * null, a message (one button: OK); the first button focused; every
 * button normal. d's window paints d itself: d is not to be copied. */
void ui_desk_dialog_init(struct ui_desk_dialog *d, uint32_t s, const struct ui_fonts *f, int32_t width, int32_t bar_y,
                         const char *line1, const char *line2, const char *action, bool ring);
/* 1.5 stage 15e: the same with a third line (a message's; null or empty:
 * as ui_desk_dialog_init); with one, the dialog is 192 dp tall. */
void ui_desk_dialog_init3(struct ui_desk_dialog *d, uint32_t s, const struct ui_fonts *f, int32_t width,
                          int32_t bar_y, const char *line1, const char *line2, const char *line3, const char *action,
                          bool ring);

/* Button b's rectangle on the screen. */
struct rect ui_desk_dialog_button(const struct ui_desk_dialog *d, int b);

/* The window's client paint and the whole dialog. */
void ui_desk_dialog_paint(const struct ui_canvas *c, struct rect r, void *ctx);
void ui_desk_dialog_draw(const struct ui_canvas *c, const struct ui_desk_dialog *d);

/* A message as the dialog's two lines: the first line as much of text as
 * fits in max_px from its start, broken after a space where one is (else
 * cut), the second the rest (cut with "..." when it does not fit);
 * each out buffer `size` bytes. */
void ui_desk_wrap(const struct font *f, const char *text, int32_t max_px, char *line1, char *line2, uint32_t size);
/* 1.5 stage 15e: the same in three lines: the first two each broken after a
 * space as above, the third the rest (cut with "..." when it does not
 * fit); line3 empty when two lines hold the text (then line1 and line2 are
 * ui_desk_wrap's). */
void ui_desk_wrap3(const struct font *f, const char *text, int32_t max_px, char *line1, char *line2, char *line3,
                   uint32_t size);
/* 1.6a S3: ui_desk_wrap3 with the same max_px and size (at most 256)
 * shows the whole of text (its third line not cut). */
bool ui_desk_fits3(const struct font *f, const char *text, int32_t max_px, uint32_t size);

#endif
