#ifndef MADIRE_DISPLAY_UI_TEXTCLIP_H
#define MADIRE_DISPLAY_UI_TEXTCLIP_H

/*
 * The text clipboard and the text rules it shares, the pure part (1.5
 * stage 15d; docs/plans/1.5.md, note (17)(c); host unit tests in
 * tests/unit/test_textclip.c; the kernel side keeps one in Files' memory,
 * files_app.c, from the desktop's start to the power-off).
 *
 * The text clipboard holds at most UI_TEXTCLIP_MAX (4096) bytes of text,
 * separate from the file clipboard (files_core.h's files_clip). Setting it
 * is whole or nothing: a text longer than 4 KiB is refused and the
 * clipboard keeps what it held.
 *
 * Copy as path (note (17)(c)): one absolute path a line, a line feed
 * between lines and none after the last; a path with a space is wrapped in
 * double quotes; nothing else is escaped (a '"' in a name is kept as it
 * is). ui_textclip_path_add adds one path; false (the text unchanged) when
 * it would not fit, so the caller refuses the whole copy.
 *
 * Paste (note (17)(c)): ui_textclip_first_line gives the clipboard's
 * printable characters (0x20 to 0x7E) up to its first line break (a line
 * feed or a carriage return), every other byte left out: never a line
 * break, so never Enter.
 *
 * A word (a double click in a text field, ui_textfield.h): the run of
 * bytes of the same class around a byte: letters, digits and '_'; spaces;
 * any other byte is a word of its own.
 */

#include <stdbool.h>
#include <stdint.h>

#define UI_TEXTCLIP_MAX 4096u

struct ui_textclip {
    uint32_t len;
    char buf[UI_TEXTCLIP_MAX];          /* not NUL-terminated: len bytes */
};

/* The clipboard emptied. */
void ui_textclip_init(struct ui_textclip *c);

/* The clipboard holds the n bytes of text; false (unchanged) if n is more
 * than UI_TEXTCLIP_MAX. */
bool ui_textclip_set(struct ui_textclip *c, const char *text, uint32_t n);

/* Adds path (pl bytes) as a line of the path text out (*len bytes so far,
 * at most cap): a line feed first if *len > 0, the path in double quotes
 * if it holds a space. False, out and *len unchanged, if it does not fit. */
bool ui_textclip_path_add(char *out, uint32_t cap, uint32_t *len, const char *path, uint32_t pl);

/* The printable characters of text (n bytes) up to its first line break,
 * at most max of them, into out (not NUL-terminated); their number. */
uint32_t ui_textclip_first_line(const char *text, uint32_t n, char *out, uint32_t max);

/* The word around byte at of s (len bytes, at < len): [*a, *b). For at >=
 * len, the empty range at len. */
void ui_textclip_word(const char *s, uint32_t len, uint32_t at, uint32_t *a, uint32_t *b);

#endif
