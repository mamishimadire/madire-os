#ifndef MADIRE_DISPLAY_UI_TEXTFIELD_H
#define MADIRE_DISPLAY_UI_TEXTFIELD_H

/*
 * The toolkit's text field and the name rules, the pure part (1.5 stage
 * 10; host unit tests in tests/unit/test_ui_textfield.c; docs/plans/1.5.md,
 * C5 and C6b, the change in S10; the Design Guide, section 13).
 *
 * The field keeps its own edit buffer of UI_TEXTFIELD_MAX (255) bytes
 * (struct lineedit holds 71; the protected lineedit.c is unchanged). Its
 * keys (presses only; releases do nothing):
 *   - a printable ASCII character (0x20 to 0x7E) is inserted at the
 *     cursor; refused when the field is full;
 *   - Backspace and Delete delete left of and at the cursor; Left, Right,
 *     Home and End move it;
 *   - Enter (and keypad Enter) submits, Esc cancels;
 *   - Tab (with or without Shift) is the caller's (UI_TF_PASS);
 *   - every key with Ctrl or Alt held, and every other key, is consumed
 *     by the field (UI_TF_NONE): it never reaches the caller (so Ctrl+A
 *     while renaming never selects all items). The desktop's own keys
 *     (Alt+Tab, Alt+F4, the Super key) are taken before the field.
 * No clipboard, no blinking. The bytes are kept as they are; a byte
 * outside printable ASCII is shown as '?'.
 *
 * 1.5 stage 13 (the owner's decision D1): the whole text may be selected
 * (sel; ui_textfield_select_all; ui_textfield_set clears it). While it is:
 *   - a printable character replaces the whole text (the field then holds
 *     that character, the cursor after it);
 *   - Backspace and Delete empty the field;
 *   - Left moves the cursor to the start, Right to the end, Home and End as
 *     always; each clears the selection (also when the cursor stays);
 *   - a click clears it (ui_textfield_click);
 *   - Enter, Esc, Tab and every key with Ctrl or Alt keep it.
 * Only the whole text: no drag selection, no partial selection.
 *
 * 1.5 stage 15d (docs/plans/1.5.md, note (17)(c)): a part of the text may
 * be selected: the bytes between the anchor and the cursor ([min, max) of
 * anchor and pos; sel is set exactly when they differ). The rules above
 * for the whole text hold for any selection: a printable character
 * replaces the selected bytes; Backspace and Delete remove them; Left
 * moves the cursor to the selection's start, Right to its end, Home and
 * End as always, each clearing it. New:
 *   - Shift with Left, Right, Home or End moves the cursor and keeps the
 *     anchor (set at the cursor first when nothing was selected): the
 *     selection is what lies between them;
 *   - a click sets the anchor and the cursor (ui_textfield_click), a drag
 *     moves the cursor only (ui_textfield_drag), a double click selects
 *     the word under the pointer (ui_textfield_word; ui_textclip.h's
 *     words);
 *   - the caller's keys Ctrl+X, Ctrl+C, Ctrl+V and Ctrl+A and the field's
 *     menu (Cut, Copy, Paste, Delete, Select all) call ui_textfield_cut,
 *     _copy, _paste, _delete and _select_all with the text clipboard
 *     (ui_textclip.h); ui_textfield_key itself still consumes every key
 *     with Ctrl or Alt (so they never reach Files' items). Paste puts the
 *     clipboard's first line (its printable characters, never a line
 *     break) in place of the selection, as many bytes as the field takes.
 * The picture: the selected bytes shown sit on the `accent` box (from the
 * first selected byte shown, as wide as the selected bytes shown), drawn
 * in `text.on.accent`, the others in `text` as always; no cursor while a
 * selection exists. With the whole text shown selected it is the picture
 * of stage 13.
 *
 * The rules of the picture (tests/desktop_ref.py draws the same):
 *   - the field in r at scale s: a rounded rectangle of radius ui_px(4, s)
 *     filled with `surface`; its edge ui_px(1, s) wide in `text.muted`,
 *     or, focused, ui_px(2, s) wide in `accent`;
 *   - the text in the regular font, in `text`, from x = r.x + ui_px(8, s)
 *     at y = r.y + floor((r.h - font height) / 2): the bytes from `first`
 *     on, as many as fit r.w - 2 x ui_px(8, s) (ui_draw.h's ui_text_fits;
 *     for a bitmap font ui_textfield_cols() of them);
 *   - focused, the cursor: ui_px(2, s) wide, the font's height, in `text`,
 *     at x = r.x + ui_px(8, s) + B(pos - first) (ui_draw.h's boundaries of
 *     the bytes from `first`; (pos - first) x font width for a bitmap
 *     font), drawn after the text, clipped to r shrunk by ui_px(2, s);
 *   - 1.5 stage 13: with the whole text selected (and at least one byte
 *     shown), the bytes shown sit on a box in `accent`, from the text's x,
 *     as wide as the bytes shown, the font's height high, at the text's y,
 *     clipped to r shrunk by ui_px(2, s); they are drawn in
 *     `text.on.accent`; no cursor is drawn.
 * Clicks, drags and double clicks find their byte by the same boundaries
 * (1.6a R2; for a bitmap font the fixed-width rules of before).
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "drivers/keyboard/scancode.h"
#include "kernel/display/ui_draw.h"
#include "kernel/display/ui_font.h"
#include "kernel/display/ui_textclip.h"

#define UI_TEXTFIELD_MAX 255

struct ui_textfield {
    char buf[UI_TEXTFIELD_MAX + 1];     /* always NUL-terminated */
    uint16_t len;
    uint16_t pos;                       /* the cursor, 0..len */
    uint16_t first;                     /* the first byte shown */
    bool sel;                           /* 1.5 stage 13: the whole text selected (15d: a selection) */
    uint16_t anchor;                    /* 1.5 stage 15d: the selection's other end, 0..len */
};

enum ui_tf_result {
    UI_TF_NONE,         /* consumed, nothing changed */
    UI_TF_CHANGED,      /* the text or the cursor changed: redraw */
    UI_TF_SUBMIT,       /* Enter */
    UI_TF_CANCEL,       /* Esc */
    UI_TF_REFUSED,      /* a character refused: the field is full */
    UI_TF_PASS,         /* Tab: the caller's key */
};

/* The field holds text (its first UI_TEXTFIELD_MAX bytes), the cursor at
 * its end, shown from its start, nothing selected. */
void ui_textfield_set(struct ui_textfield *t, const char *text);

/* 1.5 stage 13: the whole text selected (the cursor at its end); nothing
 * for an empty field. */
void ui_textfield_select_all(struct ui_textfield *t);

/* One key (the rules above). */
enum ui_tf_result ui_textfield_key(struct ui_textfield *t, const struct key_event *e);

/* The bytes that fit the field r at scale s in font f (0 or more). */
int32_t ui_textfield_cols(struct rect r, uint32_t s, const struct font *f);

/* Scrolls so the cursor is shown with cols bytes visible: first moves to
 * the cursor if it is before it, or so the cursor is the last column if
 * it is beyond; then, if first > 0 and fewer than cols - 1 bytes follow
 * it, back so that cols - 1 bytes follow (cols below 1 counts as 1). */
void ui_textfield_fit(struct ui_textfield *t, int32_t cols);

/* 1.6a R2: scrolls the field r at scale s in font f so the cursor is
 * shown: for a bitmap font ui_textfield_fit(t, ui_textfield_cols(r, s, f))
 * exactly; for the interface font, first moves to the cursor if it is
 * before it, then on while the bytes [first, pos) are wider than the text
 * area less the cursor's ui_px(2, s); then back while one byte more before
 * first still lets every byte from there to the end fit that width. */
void ui_textfield_fit_font(struct ui_textfield *t, struct rect r, uint32_t s, const struct font *f);

/* A click at x in the field r: the cursor to the nearest byte boundary
 * shown (never past the end); the selection cleared. */
void ui_textfield_click(struct ui_textfield *t, struct rect r, uint32_t s, const struct font *f, int32_t x);

/* ---- 1.5 stage 15d: the selection and the text clipboard ---- */

/* The selection [*a, *b); false (both at the cursor) if there is none. */
bool ui_textfield_selection(const struct ui_textfield *t, uint16_t *a, uint16_t *b);

/* A drag to x in the field r (the button held since a click): the cursor
 * to the nearest byte boundary shown, the anchor kept. */
void ui_textfield_drag(struct ui_textfield *t, struct rect r, uint32_t s, const struct font *f, int32_t x);

/* A double click at x in the field r: the word under it selected (the
 * cursor at its end); with the pointer past the text, the last word. */
void ui_textfield_word(struct ui_textfield *t, struct rect r, uint32_t s, const struct font *f, int32_t x);

/* Copy: the selected bytes into the clipboard; false (the clipboard
 * unchanged) with nothing selected. */
bool ui_textfield_copy(const struct ui_textfield *t, struct ui_textclip *c);

/* Cut: Copy, then the selected bytes removed (UI_TF_CHANGED); UI_TF_NONE
 * with nothing selected. */
enum ui_tf_result ui_textfield_cut(struct ui_textfield *t, struct ui_textclip *c);

/* Delete: the selected bytes removed (UI_TF_CHANGED); UI_TF_NONE with
 * nothing selected. */
enum ui_tf_result ui_textfield_delete(struct ui_textfield *t);

/* Paste: the clipboard's first line (ui_textclip_first_line) in place of
 * the selection, at the cursor: UI_TF_CHANGED; UI_TF_REFUSED if the field
 * could not take all of it (what fits is kept); UI_TF_NONE (nothing
 * changed) if the line is empty. */
enum ui_tf_result ui_textfield_paste(struct ui_textfield *t, const struct ui_textclip *c);

/* Draws the field (the rules above). */
void ui_textfield_draw(const struct ui_canvas *c, const struct ui_textfield *t, struct rect r, uint32_t s,
                       const struct ui_fonts *f, bool focused);

/* ---- The name rules (docs/plans/1.5.md, C5 "Names"; C6b) ----
 * ui_name_check takes a NUL-terminated name and decides, in this order:
 * empty or only spaces (EMPTY: no message, the field stays open); a '/'
 * (SLASH); "." or ".." (RESERVED); more than 255 bytes (TOO_LONG); a byte
 * outside printable ASCII (NOT_ASCII); already used, if exists (may be
 * null) says so (TAKEN); else OK. */
enum ui_name_check {
    UI_NAME_OK,
    UI_NAME_EMPTY,
    UI_NAME_SLASH,
    UI_NAME_RESERVED,
    UI_NAME_TOO_LONG,
    UI_NAME_NOT_ASCII,
    UI_NAME_TAKEN,
};

typedef bool (*ui_name_exists_fn)(void *ctx, const char *name);

enum ui_name_check ui_name_check(const char *name, ui_name_exists_fn exists, void *ctx);

/* The message shown for a refused name; null for OK and EMPTY. */
const char *ui_name_message(enum ui_name_check c);

/* The first default name not used (exists may be null): "New Folder",
 * "New Folder 2" ... "New Folder 1000", or "New File.txt", "New File
 * 2.txt" ... "New File 1000.txt", written to out (size at least 32).
 * False (out empty) if every one is used or out is too small. */
bool ui_name_default(bool folder, ui_name_exists_fn exists, void *ctx, char *out, size_t size);

/* name as shown: each byte outside printable ASCII as '?', at most
 * size - 1 bytes, NUL-terminated (size at least 1). */
void ui_name_shown(const char *name, char *out, size_t size);

#endif
