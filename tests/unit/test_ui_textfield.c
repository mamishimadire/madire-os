/* Unit tests for kernel/display/ui_textfield.c (1.5 stage 10): the text
 * field's own 255-byte buffer and its keys (insert, refuse when full,
 * Backspace, Delete, the moves, Enter, Esc, Tab passed on), every key with
 * Ctrl or Alt consumed (never passed to the caller: Ctrl+A while renaming
 * cannot select all items), bytes kept and shown as '?', the scrolling
 * (fit), a click placing the cursor, the picture's edge, text and cursor
 * (made-up fonts); the name rules in their order (empty and only spaces,
 * '/', "." and "..", more than 255 bytes, outside printable ASCII, already
 * used), their messages and the default names ("New File 2.txt"). The
 * pixel-exact comparison with tests/desktop_ref.py is part static's. The
 * modules are included directly, except surface_core.c, wallpaper_core.c
 * and coverage_core.c, linked as separate files (the Makefile). */
#include <stdint.h>
#include <string.h>
#include "tests/unit/unit.h"
#include "kernel/display/tokens.h"
#include "kernel/display/ui_theme.c"         /* 1.6a stage 4a: the colour table */
#include "kernel/display/ui_rect.c"
#include "kernel/display/ui_draw.c"
#include "kernel/display/ui_font_aa.c"
#include "kernel/display/ui_textfield.c"
#include "kernel/display/ui_textclip.c"      /* 1.5 stage 15d: the text field's clipboard rules */

#define SW 240
#define SH 80
#define BG UI_SURFACE_WINDOW

static uint8_t buf[SH * SW * 4];
static struct surface surf;
static struct ui_canvas cv;

/* A made-up font: each glyph has only its top-left pixel set. */
static uint8_t corner_bits[256 * 16];
static const struct font corner = { 8, 16, 1, corner_bits };
static const struct ui_fonts fonts = { &corner, &corner, 0, 0, 0 };

static void setup(void)
{
    surface_init(&surf, buf, SW, SH, SW * 4, 4);
    ui_canvas_init(&cv, &surf);
    ui_fill(&cv, (struct rect){ 0, 0, SW, SH }, BG);
}

static uint32_t at(int x, int y)
{
    return surface_get(&surf, (uint32_t)x, (uint32_t)y);
}

static struct key_event key(uint8_t code, char ascii, uint8_t mods)
{
    return (struct key_event){ code, ascii, (uint8_t)(KEY_PRESSED | mods), 0 };
}

static enum ui_tf_result type(struct ui_textfield *t, const char *s)
{
    enum ui_tf_result r = UI_TF_NONE;
    for (; *s; s++) {
        struct key_event e = key(*s == ' ' ? KEY_SPACE : KEY_CHAR, *s, 0);
        r = ui_textfield_key(t, &e);
    }
    return r;
}

static enum ui_tf_result press(struct ui_textfield *t, uint8_t code, uint8_t mods)
{
    struct key_event e = key(code, 0, mods);
    return ui_textfield_key(t, &e);
}

static void tf_set_and_limit(void)
{
    static char long_text[301];
    struct ui_textfield t;
    for (int i = 0; i < 300; i++)
        long_text[i] = 'a';
    long_text[300] = '\0';
    ui_textfield_set(&t, long_text);
    CHECK_EQ(t.len, 255);
    CHECK_EQ(t.pos, 255);
    CHECK_EQ(t.first, 0);
    CHECK_EQ(t.buf[255], 0);
    CHECK_EQ(type(&t, "b"), UI_TF_REFUSED);
    CHECK_EQ(t.len, 255);
    press(&t, KEY_BACKSPACE, 0);
    CHECK_EQ(type(&t, "b"), UI_TF_CHANGED);
    CHECK_EQ(t.buf[254], 'b');
    ui_textfield_set(&t, "");
    CHECK_EQ(t.len, 0);
    CHECK_EQ(t.buf[0], 0);
}

static void tf_keys(void)
{
    struct ui_textfield t;
    ui_textfield_set(&t, "");
    CHECK_EQ(type(&t, "abc d"), UI_TF_CHANGED);
    CHECK(strcmp(t.buf, "abc d") == 0);
    CHECK_EQ(press(&t, KEY_HOME, 0), UI_TF_CHANGED);
    CHECK_EQ(t.pos, 0);
    CHECK_EQ(press(&t, KEY_HOME, 0), UI_TF_NONE);
    CHECK_EQ(press(&t, KEY_LEFT, 0), UI_TF_NONE);
    CHECK_EQ(press(&t, KEY_BACKSPACE, 0), UI_TF_NONE);
    CHECK_EQ(press(&t, KEY_RIGHT, 0), UI_TF_CHANGED);
    CHECK_EQ(type(&t, "X"), UI_TF_CHANGED);
    CHECK(strcmp(t.buf, "aXbc d") == 0);
    CHECK_EQ(t.pos, 2);
    CHECK_EQ(press(&t, KEY_DELETE, 0), UI_TF_CHANGED);
    CHECK(strcmp(t.buf, "aXc d") == 0);
    CHECK_EQ(press(&t, KEY_BACKSPACE, 0), UI_TF_CHANGED);
    CHECK(strcmp(t.buf, "ac d") == 0);
    CHECK_EQ(t.pos, 1);
    CHECK_EQ(press(&t, KEY_END, 0), UI_TF_CHANGED);
    CHECK_EQ(t.pos, 4);
    CHECK_EQ(press(&t, KEY_RIGHT, 0), UI_TF_NONE);
    CHECK_EQ(press(&t, KEY_DELETE, 0), UI_TF_NONE);
    CHECK_EQ(press(&t, KEY_ENTER, 0), UI_TF_SUBMIT);
    CHECK_EQ(press(&t, KEY_KP_ENTER, 0), UI_TF_SUBMIT);
    CHECK_EQ(press(&t, KEY_ESC, 0), UI_TF_CANCEL);
    CHECK_EQ(press(&t, KEY_TAB, 0), UI_TF_PASS);
    CHECK_EQ(press(&t, KEY_TAB, KEY_SHIFT), UI_TF_PASS);
    CHECK(strcmp(t.buf, "ac d") == 0);          /* Tab inserts nothing */
    /* Shift is part of the character (the driver's): "A" typed. */
    struct key_event e = key(KEY_CHAR, 'A', KEY_SHIFT);
    CHECK_EQ(ui_textfield_key(&t, &e), UI_TF_CHANGED);
    CHECK(strcmp(t.buf, "ac dA") == 0);
}

/* The owner's D2 rule: keys with Ctrl or Alt are consumed while the field
 * has focus, never passed to the caller; so is any other key. */
static void tf_ctrl_alt_consumed(void)
{
    struct ui_textfield t;
    ui_textfield_set(&t, "name");
    struct key_event e = key(KEY_CHAR, 'a', KEY_CTRL);      /* Ctrl+A */
    CHECK_EQ(ui_textfield_key(&t, &e), UI_TF_NONE);
    e = key(KEY_CHAR, 1, KEY_CTRL);                         /* Ctrl+A as its control code */
    CHECK_EQ(ui_textfield_key(&t, &e), UI_TF_NONE);
    e = key(KEY_CHAR, 'c', KEY_CTRL);
    CHECK_EQ(ui_textfield_key(&t, &e), UI_TF_NONE);
    e = key(KEY_CHAR, 'x', KEY_ALT);
    CHECK_EQ(ui_textfield_key(&t, &e), UI_TF_NONE);
    CHECK_EQ(press(&t, KEY_TAB, KEY_CTRL), UI_TF_NONE);     /* Ctrl+Tab: not passed */
    CHECK_EQ(press(&t, KEY_ENTER, KEY_CTRL), UI_TF_NONE);
    CHECK_EQ(press(&t, KEY_ESC, KEY_ALT), UI_TF_NONE);
    CHECK_EQ(press(&t, KEY_HOME, KEY_CTRL), UI_TF_NONE);
    CHECK_EQ(press(&t, KEY_F2, 0), UI_TF_NONE);
    CHECK_EQ(press(&t, KEY_UP, 0), UI_TF_NONE);
    CHECK_EQ(press(&t, KEY_DOWN, 0), UI_TF_NONE);
    CHECK_EQ(press(&t, KEY_PGDN, 0), UI_TF_NONE);
    e = (struct key_event){ KEY_CHAR, 'z', 0, 0 };          /* a release */
    CHECK_EQ(ui_textfield_key(&t, &e), UI_TF_NONE);
    e = key(KEY_CHAR, '\x7f', 0);
    CHECK_EQ(ui_textfield_key(&t, &e), UI_TF_NONE);
    CHECK(strcmp(t.buf, "name") == 0);
    CHECK_EQ(t.pos, 4);
}

static void tf_bytes_kept_and_shown(void)
{
    struct ui_textfield t;
    char out[16];
    ui_textfield_set(&t, "caf\xe9 \x01x");
    CHECK_EQ(t.len, 7);
    CHECK_EQ((uint8_t)t.buf[3], 0xE9);
    ui_name_shown(t.buf, out, sizeof(out));
    CHECK(strcmp(out, "caf? ?x") == 0);
    ui_name_shown("abcdef", out, 4);
    CHECK(strcmp(out, "abc") == 0);
}

static void tf_fit(void)
{
    struct ui_textfield t;
    ui_textfield_set(&t, "0123456789abcdefghij");      /* 20 bytes, the cursor at 20 */
    ui_textfield_fit(&t, 8);
    CHECK_EQ(t.first, 13);                              /* the cursor in the last column (7) */
    press(&t, KEY_HOME, 0);
    ui_textfield_fit(&t, 8);
    CHECK_EQ(t.first, 0);
    for (int i = 0; i < 10; i++)
        press(&t, KEY_RIGHT, 0);
    ui_textfield_fit(&t, 8);
    CHECK_EQ(t.first, 3);
    press(&t, KEY_END, 0);
    ui_textfield_fit(&t, 8);
    CHECK_EQ(t.first, 13);
    /* Deleting from the end pulls the start back: 7 bytes follow first. */
    for (int i = 0; i < 5; i++)
        press(&t, KEY_BACKSPACE, 0);
    ui_textfield_fit(&t, 8);
    CHECK_EQ(t.len, 15);
    CHECK_EQ(t.first, 8);
    /* All fits: shown from the start. */
    ui_textfield_set(&t, "abc");
    t.first = 2;
    ui_textfield_fit(&t, 8);
    CHECK_EQ(t.first, 0);
    /* No room counts as one column. */
    ui_textfield_set(&t, "abcd");
    ui_textfield_fit(&t, 0);
    CHECK_EQ(t.first, 4);
    /* The columns of a field: (w - 2 x d(8)) / font width. */
    CHECK_EQ(ui_textfield_cols((struct rect){ 0, 0, 240, 32 }, 4, &corner), 28);
    CHECK_EQ(ui_textfield_cols((struct rect){ 0, 0, 40, 32 }, 4, &corner), 3);
    CHECK_EQ(ui_textfield_cols((struct rect){ 0, 0, 16, 32 }, 4, &corner), 0);
    CHECK_EQ(ui_textfield_cols((struct rect){ 0, 0, 300, 40 }, 5, &corner), 35);   /* (300 - 20) / 8 */
}

static void tf_click(void)
{
    struct ui_textfield t;
    struct rect r = { 10, 10, 240, 32 };
    ui_textfield_set(&t, "abcdef");
    ui_textfield_click(&t, r, 4, &corner, 18);          /* the text's left end */
    CHECK_EQ(t.pos, 0);
    ui_textfield_click(&t, r, 4, &corner, 21);          /* 3 px in: still before 'a' */
    CHECK_EQ(t.pos, 0);
    ui_textfield_click(&t, r, 4, &corner, 22);          /* 4 px in: after 'a' (nearest) */
    CHECK_EQ(t.pos, 1);
    ui_textfield_click(&t, r, 4, &corner, 18 + 8 * 3 + 2);
    CHECK_EQ(t.pos, 3);
    ui_textfield_click(&t, r, 4, &corner, 200);         /* past the end */
    CHECK_EQ(t.pos, 6);
    ui_textfield_click(&t, r, 4, &corner, 0);
    CHECK_EQ(t.pos, 0);
    t.first = 2;
    ui_textfield_click(&t, r, 4, &corner, 18);
    CHECK_EQ(t.pos, 2);
}

static void tf_draw(void)
{
    struct ui_textfield t;
    struct rect r = { 20, 20, 200, 32 };
    for (int g = 0; g < 256; g++)
        corner_bits[g * 16] = 0x80;
    ui_textfield_set(&t, "ab");
    setup();
    ui_textfield_draw(&cv, &t, r, 4, &fonts, false);
    CHECK_EQ(at(120, 20), UI_TEXT_MUTED);               /* the edge, 1 px */
    CHECK_EQ(at(120, 21), UI_SURFACE);
    CHECK_EQ(at(120, 51), UI_TEXT_MUTED);
    CHECK_EQ(at(120, 19), BG);
    CHECK_EQ(at(20, 20), BG);                           /* the rounded corner */
    CHECK_EQ(at(28, 28), UI_TEXT);                      /* 'a' at (r.x + 8, r.y + 8) */
    CHECK_EQ(at(36, 28), UI_TEXT);                      /* 'b' */
    CHECK_EQ(at(44, 28), UI_SURFACE);                   /* no cursor unfocused */
    CHECK_EQ(at(44, 35), UI_SURFACE);
    setup();
    ui_textfield_draw(&cv, &t, r, 4, &fonts, true);
    CHECK_EQ(at(120, 20), UI_ACCENT);                   /* the edge, 2 px */
    CHECK_EQ(at(120, 21), UI_ACCENT);
    CHECK_EQ(at(120, 22), UI_SURFACE);
    CHECK_EQ(at(44, 28), UI_TEXT);                      /* the cursor: 2 px, the font's height */
    CHECK_EQ(at(45, 43), UI_TEXT);
    CHECK_EQ(at(46, 35), UI_SURFACE);
    CHECK_EQ(at(44, 44), UI_SURFACE);
    /* Bytes outside printable ASCII drawn as '?': glyph 0x3F's corner. */
    for (int g = 0; g < 256; g++)
        corner_bits[g * 16] = g == '?' ? 0x80 : 0;
    ui_textfield_set(&t, "\x01" "a");
    setup();
    ui_textfield_draw(&cv, &t, r, 4, &fonts, false);
    CHECK_EQ(at(28, 28), UI_TEXT);
    CHECK_EQ(at(36, 28), UI_SURFACE);
    /* Only the columns that fit are drawn: a 40 px field shows 3 bytes. */
    for (int g = 0; g < 256; g++)
        corner_bits[g * 16] = 0x80;
    ui_textfield_set(&t, "abcdef");
    t.pos = 0;
    setup();
    ui_textfield_draw(&cv, &t, (struct rect){ 20, 20, 40, 32 }, 4, &fonts, false);
    CHECK_EQ(at(28 + 16, 28), UI_TEXT);
    CHECK_EQ(at(28 + 24, 28), UI_SURFACE);
}

/* ---- 1.5 stage 13 (D1): the whole name selected ---- */

static void tf_select_all_set(void)
{
    struct ui_textfield t;
    ui_textfield_set(&t, "New Folder");
    CHECK(!t.sel);                                      /* set selects nothing (S10 unchanged) */
    ui_textfield_select_all(&t);
    CHECK(t.sel);
    CHECK_EQ(t.pos, 10);
    ui_textfield_set(&t, "x");
    CHECK(!t.sel);                                      /* set clears it */
    ui_textfield_set(&t, "");
    ui_textfield_select_all(&t);
    CHECK(!t.sel);                                      /* an empty field: nothing to select */
}

static void tf_select_typed_replaces(void)
{
    struct ui_textfield t;
    ui_textfield_set(&t, "New Folder");
    ui_textfield_select_all(&t);
    CHECK_EQ(type(&t, "W"), UI_TF_CHANGED);
    CHECK(strcmp(t.buf, "W") == 0);
    CHECK_EQ(t.len, 1);
    CHECK_EQ(t.pos, 1);
    CHECK(!t.sel);
    CHECK_EQ(type(&t, "ork"), UI_TF_CHANGED);
    CHECK(strcmp(t.buf, "Work") == 0);
    /* A space replaces it too; so does a character into a full field. */
    static char full[UI_TEXTFIELD_MAX + 2];
    memset(full, 'a', UI_TEXTFIELD_MAX);
    full[UI_TEXTFIELD_MAX] = 0;
    ui_textfield_set(&t, full);
    CHECK_EQ(type(&t, "b"), UI_TF_REFUSED);             /* full, nothing selected */
    ui_textfield_select_all(&t);
    CHECK_EQ(type(&t, " "), UI_TF_CHANGED);
    CHECK(strcmp(t.buf, " ") == 0);
}

static void tf_select_delete(void)
{
    struct ui_textfield t;
    ui_textfield_set(&t, "plan.md");
    ui_textfield_select_all(&t);
    CHECK_EQ(press(&t, KEY_BACKSPACE, 0), UI_TF_CHANGED);
    CHECK_EQ(t.len, 0);
    CHECK_EQ(t.pos, 0);
    CHECK(t.buf[0] == 0 && !t.sel);
    CHECK_EQ(press(&t, KEY_BACKSPACE, 0), UI_TF_NONE);  /* then as before: nothing left */
    ui_textfield_set(&t, "plan.md");
    ui_textfield_select_all(&t);
    CHECK_EQ(press(&t, KEY_DELETE, 0), UI_TF_CHANGED);
    CHECK(t.len == 0 && t.buf[0] == 0 && !t.sel);
}

static void tf_select_moves(void)
{
    struct ui_textfield t;
    ui_textfield_set(&t, "abc");
    ui_textfield_select_all(&t);
    CHECK_EQ(press(&t, KEY_LEFT, 0), UI_TF_CHANGED);   /* to the start */
    CHECK(t.pos == 0 && !t.sel && strcmp(t.buf, "abc") == 0);
    ui_textfield_select_all(&t);
    CHECK_EQ(press(&t, KEY_RIGHT, 0), UI_TF_CHANGED);  /* to the end: the cursor stays, the selection goes */
    CHECK(t.pos == 3 && !t.sel);
    ui_textfield_select_all(&t);
    CHECK_EQ(press(&t, KEY_HOME, 0), UI_TF_CHANGED);
    CHECK(t.pos == 0 && !t.sel);
    ui_textfield_select_all(&t);
    CHECK_EQ(press(&t, KEY_END, 0), UI_TF_CHANGED);
    CHECK(t.pos == 3 && !t.sel);
    CHECK_EQ(type(&t, "d"), UI_TF_CHANGED);             /* then typed at the cursor */
    CHECK(strcmp(t.buf, "abcd") == 0);
}

static void tf_select_click(void)
{
    struct ui_textfield t;
    ui_textfield_set(&t, "abcdef");
    ui_textfield_select_all(&t);
    ui_textfield_click(&t, (struct rect){ 20, 20, 200, 32 }, 4, &corner, 20 + 8 + 2 * 8);
    CHECK(t.pos == 2 && !t.sel);
}

static void tf_select_kept(void)
{
    struct ui_textfield t;
    ui_textfield_set(&t, "name");
    ui_textfield_select_all(&t);
    struct key_event e = key(KEY_CHAR, 'a', KEY_CTRL);
    CHECK_EQ(ui_textfield_key(&t, &e), UI_TF_NONE);     /* Ctrl or Alt: consumed, kept (S10 D2) */
    e = key(KEY_LEFT, 0, KEY_ALT);
    CHECK_EQ(ui_textfield_key(&t, &e), UI_TF_NONE);
    CHECK(t.sel && strcmp(t.buf, "name") == 0);
    CHECK_EQ(press(&t, KEY_TAB, 0), UI_TF_PASS);
    CHECK_EQ(press(&t, KEY_ENTER, 0), UI_TF_SUBMIT);
    CHECK_EQ(press(&t, KEY_ESC, 0), UI_TF_CANCEL);
    CHECK(t.sel && strcmp(t.buf, "name") == 0);
    e = (struct key_event){ KEY_CHAR, 'x', 0, 0 };      /* a release does nothing */
    CHECK_EQ(ui_textfield_key(&t, &e), UI_TF_NONE);
    CHECK(t.sel);
}

static void tf_select_draw(void)
{
    struct ui_textfield t;
    struct rect r = { 20, 20, 200, 32 };
    for (int g = 0; g < 256; g++)
        corner_bits[g * 16] = 0x80;
    ui_textfield_set(&t, "ab");
    ui_textfield_select_all(&t);
    setup();
    ui_textfield_draw(&cv, &t, r, 4, &fonts, true);
    CHECK_EQ(at(120, 20), UI_ACCENT);                   /* the focused edge as before */
    CHECK_EQ(at(28, 28), UI_TEXT_ON_ACCENT);            /* 'a' on the box */
    CHECK_EQ(at(29, 28), UI_ACCENT);                    /* the box: from (28, 28), 2 x 8 wide, 16 high */
    CHECK_EQ(at(36, 28), UI_TEXT_ON_ACCENT);            /* 'b' */
    CHECK_EQ(at(43, 43), UI_ACCENT);
    CHECK_EQ(at(44, 28), UI_SURFACE);                   /* no cursor while selected */
    CHECK_EQ(at(45, 35), UI_SURFACE);
    CHECK_EQ(at(28, 44), UI_SURFACE);
    CHECK_EQ(at(27, 28), UI_SURFACE);
    /* An empty field selects nothing: the cursor as before. */
    ui_textfield_set(&t, "");
    ui_textfield_select_all(&t);
    setup();
    ui_textfield_draw(&cv, &t, r, 4, &fonts, true);
    CHECK_EQ(at(28, 28), UI_TEXT);
}

/* 1.5 stage 15d (note (17)(c)): a part selected by Shift with the arrows,
 * Home and End; typed text, Backspace, Delete, Left and Right on it. */
static enum ui_tf_result shift(struct ui_textfield *t, uint8_t code)
{
    struct key_event e = key(code, 0, KEY_SHIFT);
    return ui_textfield_key(t, &e);
}

static void tf_part_keys(void)
{
    struct ui_textfield t;
    uint16_t a, b;
    ui_textfield_set(&t, "abcdef");
    CHECK(!ui_textfield_selection(&t, &a, &b) && a == 6 && b == 6);
    CHECK_EQ(shift(&t, KEY_LEFT), UI_TF_CHANGED);
    CHECK_EQ(shift(&t, KEY_LEFT), UI_TF_CHANGED);
    CHECK(ui_textfield_selection(&t, &a, &b) && a == 4 && b == 6 && t.pos == 4 && t.anchor == 6);
    CHECK_EQ(type(&t, "X"), UI_TF_CHANGED);                 /* replaces the selected bytes */
    CHECK(strcmp(t.buf, "abcdX") == 0 && t.pos == 5 && !t.sel);
    CHECK_EQ(shift(&t, KEY_HOME), UI_TF_CHANGED);           /* [0, 5) */
    CHECK(ui_textfield_selection(&t, &a, &b) && a == 0 && b == 5);
    CHECK_EQ(press(&t, KEY_LEFT, 0), UI_TF_CHANGED);        /* to the selection's start */
    CHECK(t.pos == 0 && !t.sel);
    CHECK_EQ(shift(&t, KEY_LEFT), UI_TF_NONE);              /* at the start: nothing */
    CHECK(!t.sel);
    CHECK_EQ(shift(&t, KEY_END), UI_TF_CHANGED);            /* the whole text, as Ctrl+A */
    CHECK(ui_textfield_selection(&t, &a, &b) && a == 0 && b == 5 && t.anchor == 0 && t.pos == 5);
    CHECK_EQ(shift(&t, KEY_RIGHT), UI_TF_NONE);             /* at the end: nothing, kept */
    CHECK(t.sel);
    CHECK_EQ(shift(&t, KEY_LEFT), UI_TF_CHANGED);           /* the end moves back: [0, 4) */
    CHECK(ui_textfield_selection(&t, &a, &b) && a == 0 && b == 4);
    CHECK_EQ(press(&t, KEY_RIGHT, 0), UI_TF_CHANGED);       /* to the selection's end */
    CHECK(t.pos == 4 && !t.sel);
    /* Backspace and Delete remove the selected bytes. */
    ui_textfield_set(&t, "hello world");
    for (int i = 0; i < 5; i++)
        shift(&t, KEY_LEFT);
    CHECK_EQ(press(&t, KEY_BACKSPACE, 0), UI_TF_CHANGED);
    CHECK(strcmp(t.buf, "hello ") == 0 && t.len == 6 && t.pos == 6 && !t.sel);
    ui_textfield_set(&t, "abc");
    press(&t, KEY_HOME, 0);
    CHECK_EQ(shift(&t, KEY_RIGHT), UI_TF_CHANGED);
    CHECK_EQ(press(&t, KEY_DELETE, 0), UI_TF_CHANGED);
    CHECK(strcmp(t.buf, "bc") == 0 && t.pos == 0 && !t.sel);
    /* A Shift press of a typing key types (Shift+a is 'A'), it does not select. */
    CHECK_EQ(press(&t, KEY_END, 0), UI_TF_CHANGED);
    struct key_event e = key(KEY_CHAR, 'A', KEY_SHIFT);
    CHECK_EQ(ui_textfield_key(&t, &e), UI_TF_CHANGED);
    CHECK(strcmp(t.buf, "bcA") == 0 && !t.sel);
}

/* Cut, Copy, Paste and Delete on the text clipboard. */
static void tf_clip_ops(void)
{
    static struct ui_textclip c;
    struct ui_textfield t;
    ui_textclip_init(&c);
    ui_textfield_set(&t, "report-2026.txt");
    CHECK(!ui_textfield_copy(&t, &c) && c.len == 0);         /* nothing selected: unchanged */
    CHECK_EQ(ui_textfield_cut(&t, &c), UI_TF_NONE);
    CHECK_EQ(ui_textfield_delete(&t), UI_TF_NONE);
    t.anchor = 7;
    t.pos = 11;
    t.sel = true;
    CHECK(ui_textfield_copy(&t, &c) && c.len == 4 && memcmp(c.buf, "2026", 4) == 0);
    CHECK(t.sel && strcmp(t.buf, "report-2026.txt") == 0);  /* Copy changes nothing */
    CHECK_EQ(ui_textfield_cut(&t, &c), UI_TF_CHANGED);
    CHECK(strcmp(t.buf, "report-.txt") == 0 && t.pos == 7 && !t.sel && c.len == 4);
    CHECK_EQ(ui_textfield_paste(&t, &c), UI_TF_CHANGED);    /* at the cursor */
    CHECK(strcmp(t.buf, "report-2026.txt") == 0 && t.pos == 11);
    /* Paste replaces a selection and takes the first line only. */
    CHECK(ui_textclip_set(&c, "x y\nsecond", 10));
    ui_textfield_select_all(&t);
    CHECK_EQ(ui_textfield_paste(&t, &c), UI_TF_CHANGED);
    CHECK(strcmp(t.buf, "x y") == 0 && t.pos == 3 && !t.sel);
    CHECK(ui_textclip_set(&c, "\nnothing first", 14));     /* an empty first line: nothing */
    CHECK_EQ(ui_textfield_paste(&t, &c), UI_TF_NONE);
    CHECK(strcmp(t.buf, "x y") == 0);
    CHECK(ui_textclip_set(&c, "a\tb\x01" "c", 5));          /* printable only */
    CHECK_EQ(ui_textfield_paste(&t, &c), UI_TF_CHANGED);
    CHECK(strcmp(t.buf, "x yabc") == 0);
    /* Delete removes the selection, the clipboard unchanged. */
    t.anchor = 1;
    t.pos = 3;
    t.sel = true;
    CHECK_EQ(ui_textfield_delete(&t), UI_TF_CHANGED);
    CHECK(strcmp(t.buf, "xabc") == 0 && t.pos == 1 && c.len == 5);
    /* A full field takes what fits: REFUSED, the rest left out. */
    char long_name[UI_TEXTFIELD_MAX + 1];
    memset(long_name, 'n', UI_TEXTFIELD_MAX - 1);
    long_name[UI_TEXTFIELD_MAX - 1] = '\0';
    ui_textfield_set(&t, long_name);                         /* 254 bytes */
    CHECK(ui_textclip_set(&c, "abc", 3));
    CHECK_EQ(ui_textfield_paste(&t, &c), UI_TF_REFUSED);
    CHECK(t.len == UI_TEXTFIELD_MAX && t.buf[254] == 'a' && t.buf[255] == '\0');
}

/* A press, a drag, a double click (a word) in the field r. */
static void tf_drag_word(void)
{
    struct ui_textfield t;
    struct rect r = { 20, 20, 200, 32 };
    uint16_t a, b;
    ui_textfield_set(&t, "my_file 2026.txt");
    ui_textfield_click(&t, r, 4, &corner, 28 + 3 * 8);
    CHECK(t.pos == 3 && t.anchor == 3 && !t.sel);
    ui_textfield_drag(&t, r, 4, &corner, 28 + 10 * 8);
    CHECK(ui_textfield_selection(&t, &a, &b) && a == 3 && b == 10 && t.pos == 10);
    ui_textfield_drag(&t, r, 4, &corner, 28 + 1 * 8);       /* back past the press: [1, 3) */
    CHECK(ui_textfield_selection(&t, &a, &b) && a == 1 && b == 3);
    ui_textfield_drag(&t, r, 4, &corner, 28 + 3 * 8);       /* back to the press: nothing */
    CHECK(!ui_textfield_selection(&t, &a, &b) && !t.sel);
    ui_textfield_word(&t, r, 4, &corner, 28 + 9 * 8 + 2);   /* "2026" */
    CHECK(ui_textfield_selection(&t, &a, &b) && a == 8 && b == 12 && t.pos == 12 && t.anchor == 8);
    ui_textfield_word(&t, r, 4, &corner, 28 + 2 * 8);       /* "my_file" ('_' is part of a word) */
    CHECK(ui_textfield_selection(&t, &a, &b) && a == 0 && b == 7);
    ui_textfield_word(&t, r, 4, &corner, 190);              /* past the text: the last word, "txt" */
    CHECK(ui_textfield_selection(&t, &a, &b) && a == 13 && b == 16);
    ui_textfield_set(&t, "");
    ui_textfield_word(&t, r, 4, &corner, 40);               /* an empty field: a click */
    CHECK(t.pos == 0 && !t.sel);
}

/* The picture of a part selected: its bytes on the accent box. */
static void tf_part_draw(void)
{
    struct ui_textfield t;
    struct rect r = { 20, 20, 200, 32 };
    for (int g = 0; g < 256; g++)
        corner_bits[g * 16] = 0x80;
    ui_textfield_set(&t, "abcd");
    t.anchor = 1;
    t.pos = 3;
    t.sel = true;
    setup();
    ui_textfield_draw(&cv, &t, r, 4, &fonts, true);
    CHECK_EQ(at(28, 28), UI_TEXT);                          /* 'a' in text */
    CHECK_EQ(at(35, 28), UI_SURFACE);
    CHECK_EQ(at(36, 28), UI_TEXT_ON_ACCENT);                /* 'b' on the box from (36, 28), 2 x 8 wide */
    CHECK_EQ(at(37, 28), UI_ACCENT);
    CHECK_EQ(at(44, 28), UI_TEXT_ON_ACCENT);                /* 'c' */
    CHECK_EQ(at(51, 43), UI_ACCENT);
    CHECK_EQ(at(51, 44), UI_SURFACE);
    CHECK_EQ(at(52, 28), UI_TEXT);                          /* 'd' in text */
    CHECK_EQ(at(53, 35), UI_SURFACE);                       /* no cursor while a part is selected */
    /* Backwards (the anchor after the cursor): the same picture. */
    t.anchor = 3;
    t.pos = 1;
    setup();
    ui_textfield_draw(&cv, &t, r, 4, &fonts, true);
    CHECK_EQ(at(36, 28), UI_TEXT_ON_ACCENT);
    CHECK_EQ(at(37, 35), UI_ACCENT);                        /* no cursor at 1 (x 36-37) over the box */
    CHECK_EQ(at(37, 28), UI_ACCENT);
}

static int taken_n;
static const char *taken[4];

static bool exists(void *ctx, const char *name)
{
    (void)ctx;
    for (int i = 0; i < taken_n; i++)
        if (strcmp(taken[i], name) == 0)
            return true;
    return false;
}

static void name_rules(void)
{
    static char n255[257], n256[258];
    for (int i = 0; i < 256; i++)
        n256[i] = 'a';
    n256[256] = '\0';
    for (int i = 0; i < 255; i++)
        n255[i] = 'a';
    n255[255] = '\0';
    CHECK_EQ(ui_name_check("", exists, 0), UI_NAME_EMPTY);
    CHECK_EQ(ui_name_check(" ", exists, 0), UI_NAME_EMPTY);       /* the owner's D3 addition */
    CHECK_EQ(ui_name_check("   ", exists, 0), UI_NAME_EMPTY);
    CHECK_EQ(ui_name_check(" a", exists, 0), UI_NAME_OK);
    CHECK_EQ(ui_name_check("a ", exists, 0), UI_NAME_OK);
    CHECK_EQ(ui_name_check("a/b", exists, 0), UI_NAME_SLASH);
    CHECK_EQ(ui_name_check("/", exists, 0), UI_NAME_SLASH);
    CHECK_EQ(ui_name_check(".", exists, 0), UI_NAME_RESERVED);
    CHECK_EQ(ui_name_check("..", exists, 0), UI_NAME_RESERVED);
    CHECK_EQ(ui_name_check("...", exists, 0), UI_NAME_OK);
    CHECK_EQ(ui_name_check(".hidden", exists, 0), UI_NAME_OK);
    CHECK_EQ(ui_name_check(n255, exists, 0), UI_NAME_OK);
    CHECK_EQ(ui_name_check(n256, exists, 0), UI_NAME_TOO_LONG);
    CHECK_EQ(ui_name_check("caf\xe9", exists, 0), UI_NAME_NOT_ASCII);
    CHECK_EQ(ui_name_check("tab\there", exists, 0), UI_NAME_NOT_ASCII);
    CHECK_EQ(ui_name_check("a/\x01", exists, 0), UI_NAME_SLASH);  /* the order: '/' first */
    taken_n = 1;
    taken[0] = "Notes";
    CHECK_EQ(ui_name_check("Notes", exists, 0), UI_NAME_TAKEN);
    CHECK_EQ(ui_name_check("notes", exists, 0), UI_NAME_OK);
    CHECK_EQ(ui_name_check("Notes", 0, 0), UI_NAME_OK);
    taken_n = 0;
    CHECK(ui_name_message(UI_NAME_OK) == 0);
    CHECK(ui_name_message(UI_NAME_EMPTY) == 0);
    CHECK(strcmp(ui_name_message(UI_NAME_SLASH), "A name can't contain '/'.") == 0);
    CHECK(strcmp(ui_name_message(UI_NAME_RESERVED), "This name is reserved.") == 0);
    CHECK(strcmp(ui_name_message(UI_NAME_TOO_LONG), "Names can be at most 255 characters.") == 0);
    CHECK(strcmp(ui_name_message(UI_NAME_NOT_ASCII), "Use printable ASCII characters only.") == 0);
    CHECK(strcmp(ui_name_message(UI_NAME_TAKEN), "That name is already used here.") == 0);
}

static int always_n;

static bool always(void *ctx, const char *name)
{
    (void)ctx;
    (void)name;
    always_n++;
    return true;
}

static void name_defaults(void)
{
    char out[32];
    CHECK(ui_name_default(true, exists, 0, out, sizeof(out)));
    CHECK(strcmp(out, "New Folder") == 0);
    CHECK(ui_name_default(false, 0, 0, out, sizeof(out)));
    CHECK(strcmp(out, "New File.txt") == 0);
    taken_n = 2;
    taken[0] = "New Folder";
    taken[1] = "New Folder 2";
    CHECK(ui_name_default(true, exists, 0, out, sizeof(out)));
    CHECK(strcmp(out, "New Folder 3") == 0);
    taken[0] = "New File.txt";
    taken_n = 1;
    CHECK(ui_name_default(false, exists, 0, out, sizeof(out)));
    CHECK(strcmp(out, "New File 2.txt") == 0);              /* the owner's D3 numbering */
    taken_n = 0;
    always_n = 0;
    CHECK(!ui_name_default(true, always, 0, out, sizeof(out)));
    CHECK_EQ(always_n, 1000);                               /* "New Folder" .. "New Folder 1000" */
    CHECK_EQ(out[0], 0);
    CHECK(!ui_name_default(true, 0, 0, out, 31));
    CHECK_EQ(out[0], 0);
}

/* 1.6a R2: the field with an interface font (ui_draw.h's boundaries). A
 * made-up face as test_ui_draw's: 'A' 640/64 px, 'V' 448, 'i' 200, every
 * other byte the box (640), no ink; A then V kerned -83/64 px, V then A
 * +41/64. "AVi": B = 0, 9, 16, 19; "Vi": B = 0, 7, 10; "AV.i": B = 0, 9,
 * 16, 26, 29. At scale 4 the text starts 8 px in; the cursor is 2 px. */
static uint8_t tfaa_map[256];
static const uint8_t tfaa_glyphs[48] = {
    0x80, 0x02, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0x80, 0x02, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0xC0, 0x01, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0xC8, 0x00, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
};
static const uint8_t tfaa_kern[8] = { 1, 2, 0x33, 0xFF, 2, 1, 100, 0 };
static const uint8_t tfaa_ink[1];
static struct uifont_face tfaa_face;
static struct uifont_font tfaa_font;
/* The same face with 'A' inked: one pixel (coverage 15) at its pen, on
 * the row above the baseline (the review's LOW 4: the selected glyphs
 * keep the whole text's pens). */
static const uint8_t tfaa_inkglyphs[48] = {
    0x80, 0x02, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0x80, 0x02, 1, 1, 0, (uint8_t)-1, 0, 0, 0, 0, 0, 0,
    0xC0, 0x01, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0xC8, 0x00, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
};
static const uint8_t tfaa_inkbits[1] = { 0xF0 };
static struct uifont_face tfaa_inkface;
static struct uifont_font tfaa_inkfont;

static void tf_aa_measure(void)
{
    tfaa_map['A'] = 1;
    tfaa_map['V'] = 2;
    tfaa_map['i'] = 3;
    tfaa_face = (struct uifont_face){ tfaa_glyphs, tfaa_map, tfaa_ink, tfaa_kern, 2, 4, 832, 12, 16, 0, 13, 400, 100 };
    uifont_as_font(&tfaa_face, &corner, &tfaa_font);
    const struct font *f = &tfaa_font.f;
    const struct ui_fonts aa = { f, f, 0, 0, 0 };
    struct ui_textfield t;
    uint16_t a, b;
    /* fit: the room is r.w - 16 - 2 = 16 px. */
    struct rect n = { 10, 10, 34, 32 };
    ui_textfield_set(&t, "AVi");                        /* the cursor at 3: "AVi" 19 > 16 */
    ui_textfield_fit_font(&t, n, 4, f);
    CHECK_EQ(t.first, 1);                               /* "Vi" 10 */
    press(&t, KEY_HOME, 0);
    ui_textfield_fit_font(&t, n, 4, f);
    CHECK_EQ(t.first, 0);
    press(&t, KEY_RIGHT, 0);
    press(&t, KEY_RIGHT, 0);
    ui_textfield_fit_font(&t, n, 4, f);
    CHECK_EQ(t.first, 0);                               /* "AV" 16: exactly the room */
    press(&t, KEY_END, 0);
    t.first = 2;
    ui_textfield_fit_font(&t, n, 4, f);
    CHECK_EQ(t.first, 1);                               /* pulled back while the rest fits */
    /* click and drag: the nearest boundary. */
    struct rect r = { 10, 10, 240, 32 };
    ui_textfield_set(&t, "AVi");
    t.first = 0;
    static const struct { int32_t x; uint16_t pos; } hit[6] = {
        { 18 + 4, 0 }, { 18 + 5, 1 }, { 18 + 12, 1 }, { 18 + 13, 2 }, { 18 + 18, 3 }, { 200, 3 } };
    for (int i = 0; i < 6; i++) {
        ui_textfield_click(&t, r, 4, f, hit[i].x);
        CHECK_EQ(t.pos, hit[i].pos);
    }
    t.first = 1;
    ui_textfield_click(&t, r, 4, f, 18 + 3);            /* "Vi": 2 x 3 < 7 */
    CHECK_EQ(t.pos, 1);
    ui_textfield_click(&t, r, 4, f, 18 + 4);
    CHECK_EQ(t.pos, 2);
    t.first = 0;
    ui_textfield_click(&t, r, 4, f, 18 + 9);
    CHECK(t.pos == 1 && t.anchor == 1);
    ui_textfield_drag(&t, r, 4, f, 18 + 18);
    CHECK(ui_textfield_selection(&t, &a, &b) && a == 1 && b == 3);
    /* word: the byte under the pointer (B(i + 1) <= x counts byte i done). */
    ui_textfield_set(&t, "AV.i");
    t.first = 0;
    ui_textfield_click(&t, r, 4, f, 18 + 21);           /* on '.''s middle exactly (2 x 21 = 16 + 26): after it */
    CHECK_EQ(t.pos, 3);
    ui_textfield_click(&t, r, 4, f, 18 + 20);
    CHECK_EQ(t.pos, 2);
    ui_textfield_word(&t, r, 4, f, 18 + 27);
    CHECK(ui_textfield_selection(&t, &a, &b) && a == 3 && b == 4);
    ui_textfield_word(&t, r, 4, f, 18 + 8);
    CHECK(ui_textfield_selection(&t, &a, &b) && a == 0 && b == 2);
    ui_textfield_word(&t, r, 4, f, 18 + 9);             /* 'V': B(1) = 9 is passed */
    CHECK(ui_textfield_selection(&t, &a, &b) && a == 0 && b == 2);
    /* draw: a part selected on accent from B(1) to B(3); the text at 28, 28. */
    struct rect d = { 20, 20, 200, 32 };
    ui_textfield_set(&t, "AVi");
    t.first = 0;
    ui_textfield_click(&t, d, 4, f, 28 + 9);
    ui_textfield_drag(&t, d, 4, f, 28 + 19);
    setup();
    ui_textfield_draw(&cv, &t, d, 4, &aa, true);
    CHECK_EQ(at(36, 30), ui_col(UI_C_SURFACE));
    CHECK_EQ(at(37, 30), ui_col(UI_C_ACCENT));
    CHECK_EQ(at(46, 43), ui_col(UI_C_ACCENT));
    CHECK_EQ(at(47, 30), ui_col(UI_C_SURFACE));
    CHECK_EQ(at(37, 44), ui_col(UI_C_SURFACE));
    /* the cursor at B(2) = 16, 2 px wide */
    ui_textfield_click(&t, d, 4, f, 28 + 16);
    CHECK_EQ(t.pos, 2);
    setup();
    ui_textfield_draw(&cv, &t, d, 4, &aa, true);
    CHECK_EQ(at(43, 30), ui_col(UI_C_SURFACE));
    CHECK_EQ(at(44, 30), ui_col(UI_C_TEXT));
    CHECK_EQ(at(45, 43), ui_col(UI_C_TEXT));
    CHECK_EQ(at(46, 30), ui_col(UI_C_SURFACE));
    /* cut: 34 px leaves 18 for text, "AV" (16) fits, "AVi" (19) not; all
     * selected shows the 2 bytes shown on accent, to B(2). */
    struct rect c = { 20, 20, 34, 32 };
    ui_textfield_set(&t, "AVi");
    t.first = 0;
    ui_textfield_select_all(&t);
    setup();
    ui_textfield_draw(&cv, &t, c, 4, &aa, true);
    CHECK_EQ(at(28, 30), ui_col(UI_C_ACCENT));
    CHECK_EQ(at(43, 30), ui_col(UI_C_ACCENT));
    CHECK_EQ(at(44, 30), ui_col(UI_C_SURFACE));
    /* a part selected keeps the whole text's pens: "AVAi" (B = 0, 9, 16,
     * 26, 29) with bytes 1-4 selected, the box from 37 to 57; the second
     * 'A' at round(1046 / 64) = 16, so its pixel at (44, 39) in
     * text.on.accent and (45, 39) accent (a pen restarted at B(1) would
     * put it at 9 + round(489 / 64) = 17); the first 'A' at 28 in text. */
    tfaa_inkface = tfaa_face;
    tfaa_inkface.glyphs = tfaa_inkglyphs;
    tfaa_inkface.data = tfaa_inkbits;
    uifont_as_font(&tfaa_inkface, &corner, &tfaa_inkfont);
    const struct ui_fonts ink = { &tfaa_inkfont.f, &tfaa_inkfont.f, 0, 0, 0 };
    ui_textfield_set(&t, "AVAi");
    t.first = 0;
    ui_textfield_click(&t, d, 4, &tfaa_inkfont.f, 28 + 9);
    ui_textfield_drag(&t, d, 4, &tfaa_inkfont.f, 28 + 29);
    CHECK(ui_textfield_selection(&t, &a, &b) && a == 1 && b == 4);
    setup();
    ui_textfield_draw(&cv, &t, d, 4, &ink, true);
    CHECK_EQ(at(28, 39), ui_col(UI_C_TEXT));
    CHECK_EQ(at(37, 39), ui_col(UI_C_ACCENT));
    CHECK_EQ(at(44, 39), ui_col(UI_C_TEXT_ON_ACCENT));
    CHECK_EQ(at(45, 39), ui_col(UI_C_ACCENT));
    CHECK_EQ(at(56, 30), ui_col(UI_C_ACCENT));
    CHECK_EQ(at(57, 30), ui_col(UI_C_SURFACE));
    /* the bitmap font's fit is ui_textfield_fit's, unchanged */
    ui_textfield_set(&t, "0123456789abcdefghij");
    ui_textfield_fit_font(&t, (struct rect){ 0, 0, 80, 32 }, 4, &corner);
    CHECK_EQ(t.first, 13);                              /* (80 - 16) / 8 = 8 columns */
}

int main(void)
{
    printf("test_ui_textfield\n");
    RUN(tf_set_and_limit);
    RUN(tf_keys);
    RUN(tf_ctrl_alt_consumed);
    RUN(tf_bytes_kept_and_shown);
    RUN(tf_fit);
    RUN(tf_click);
    RUN(tf_draw);
    RUN(tf_select_all_set);         /* 1.5 stage 13 (D1) */
    RUN(tf_select_typed_replaces);
    RUN(tf_select_delete);
    RUN(tf_select_moves);
    RUN(tf_select_click);
    RUN(tf_select_kept);
    RUN(tf_select_draw);
    RUN(tf_part_keys);              /* 1.5 stage 15d */
    RUN(tf_clip_ops);
    RUN(tf_drag_word);
    RUN(tf_part_draw);
    RUN(tf_aa_measure);             /* 1.6a R2 */
    RUN(name_rules);
    RUN(name_defaults);
    return unit_report("test_ui_textfield");
}
