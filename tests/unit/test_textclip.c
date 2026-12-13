/*
 * Host unit tests for the text clipboard and its text rules (1.5 stage
 * 15d; kernel/display/ui_textclip.h; docs/plans/1.5.md, note (17)(c)):
 * set whole or not at all (4 KiB), Copy as path's lines and double
 * quotes, Paste's first line (printable only, never a line break), words.
 */
#include <stdint.h>
#include <string.h>
#include "tests/unit/unit.h"
#include "kernel/display/ui_textclip.c"

static struct ui_textclip clip;
static char big[UI_TEXTCLIP_MAX + 8];
static char out[UI_TEXTCLIP_MAX + 8];

static void tc_set(void)
{
    ui_textclip_init(&clip);
    CHECK_EQ(clip.len, 0);
    CHECK(ui_textclip_set(&clip, "abc", 3));
    CHECK(clip.len == 3 && memcmp(clip.buf, "abc", 3) == 0);
    CHECK(ui_textclip_set(&clip, "", 0));                   /* an empty text empties it */
    CHECK_EQ(clip.len, 0);
    memset(big, 'x', sizeof(big));
    CHECK(ui_textclip_set(&clip, big, UI_TEXTCLIP_MAX));    /* exactly 4 KiB fits */
    CHECK_EQ(clip.len, 4096);
    CHECK(ui_textclip_set(&clip, "kept", 4));
    CHECK(!ui_textclip_set(&clip, big, UI_TEXTCLIP_MAX + 1));   /* one byte more: refused whole */
    CHECK(clip.len == 4 && memcmp(clip.buf, "kept", 4) == 0);   /* what it held stays */
    CHECK(ui_textclip_set(&clip, "a\nb\0c", 5));            /* the bytes as they are, a NUL included */
    CHECK(clip.len == 5 && clip.buf[1] == '\n' && clip.buf[3] == 0);
}

static void tc_paths(void)
{
    uint32_t len = 0;
    CHECK(ui_textclip_path_add(out, 64, &len, "/home/user/a.txt", 16));
    CHECK(len == 16 && memcmp(out, "/home/user/a.txt", 16) == 0);
    CHECK(ui_textclip_path_add(out, 64, &len, "/home/user/My notes.txt", 23));    /* a space: in quotes */
    CHECK_EQ(len, 16 + 1 + 25);
    CHECK(memcmp(out, "/home/user/a.txt\n\"/home/user/My notes.txt\"", 42) == 0);
    CHECK(ui_textclip_path_add(out, 64, &len, "/tmp/say\"hi\"", 12));     /* a '"': kept, no quotes */
    CHECK_EQ(len, 42 + 1 + 12);
    CHECK(memcmp(out + 43, "/tmp/say\"hi\"", 12) == 0);
    CHECK(out[len - 1] == '"' && out[42] == '\n');          /* a line feed between lines, none after the last */
    /* Too long: false, the text and its length unchanged. */
    uint32_t before = len;
    CHECK(!ui_textclip_path_add(out, 64, &len, "/0123456789", 11));     /* 55 + 1 + 11 = 67 > 64 */
    CHECK_EQ(len, before);
    CHECK(ui_textclip_path_add(out, 67, &len, "/0123456789", 11));      /* exactly the room: fits */
    CHECK_EQ(len, 67);
    len = 0;
    CHECK(!ui_textclip_path_add(out, 10, &len, "/a b c", 6) || len == 8);   /* "/a b c" with quotes: 8 bytes */
    CHECK_EQ(len, 8);
    CHECK(memcmp(out, "\"/a b c\"", 8) == 0);
    len = 0;
    CHECK(!ui_textclip_path_add(out, 7, &len, "/a b c", 6));    /* 8 bytes in 7: refused */
    CHECK_EQ(len, 0);
    CHECK(ui_textclip_path_add(out, 1, &len, "/", 1));          /* "/" alone */
    CHECK(len == 1 && out[0] == '/');
    /* 4 KiB of paths: the 4096th byte fits, the next path is refused. */
    memset(big, 'p', sizeof(big));
    big[0] = '/';
    len = 0;
    CHECK(ui_textclip_path_add(out, UI_TEXTCLIP_MAX, &len, big, 2047));
    CHECK(ui_textclip_path_add(out, UI_TEXTCLIP_MAX, &len, big, 2048));    /* 2047 + 1 + 2048 = 4096 */
    CHECK_EQ(len, 4096);
    CHECK(!ui_textclip_path_add(out, UI_TEXTCLIP_MAX, &len, "/", 1));
    CHECK_EQ(len, 4096);
}

static void tc_first_line(void)
{
    char line[16];
    CHECK_EQ(ui_textclip_first_line("ls -l\nrm x\n", 11, line, sizeof(line)), 5);   /* up to the line feed */
    CHECK(memcmp(line, "ls -l", 5) == 0);
    CHECK_EQ(ui_textclip_first_line("echo hi\rreboot", 14, line, sizeof(line)), 7);   /* a carriage return too */
    CHECK(memcmp(line, "echo hi", 7) == 0);
    CHECK_EQ(ui_textclip_first_line("a\tb\x01" "c\x7f" "d\x80" "e", 9, line, sizeof(line)), 5);  /* printable only */
    CHECK(memcmp(line, "abcde", 5) == 0);
    CHECK_EQ(ui_textclip_first_line("\nabc", 4, line, sizeof(line)), 0);        /* an empty first line */
    CHECK_EQ(ui_textclip_first_line("", 0, line, sizeof(line)), 0);
    CHECK_EQ(ui_textclip_first_line("0123456789abcdefXYZ", 19, line, 16), 16);    /* at most max */
    CHECK(memcmp(line, "0123456789abcdef", 16) == 0);
    CHECK_EQ(ui_textclip_first_line("a\0b", 3, line, sizeof(line)), 2);          /* a NUL is left out */
    CHECK(line[0] == 'a' && line[1] == 'b');
    CHECK_EQ(ui_textclip_first_line("\"/home/user/My notes.txt\"\n/x", 28, line, 16), 16);  /* quotes kept */
    CHECK(line[0] == '"');
}

static void tc_words(void)
{
    const char *s = "my_file 2026.txt  x";
    uint32_t a, b, n = (uint32_t)strlen(s);
    ui_textclip_word(s, n, 3, &a, &b);              /* in "my_file" */
    CHECK(a == 0 && b == 7);
    ui_textclip_word(s, n, 0, &a, &b);
    CHECK(a == 0 && b == 7);
    ui_textclip_word(s, n, 9, &a, &b);              /* "2026" (the '.' ends it) */
    CHECK(a == 8 && b == 12);
    ui_textclip_word(s, n, 12, &a, &b);             /* '.' is a word of its own */
    CHECK(a == 12 && b == 13);
    ui_textclip_word(s, n, 14, &a, &b);             /* "txt" */
    CHECK(a == 13 && b == 16);
    ui_textclip_word(s, n, 16, &a, &b);             /* the two spaces */
    CHECK(a == 16 && b == 18);
    ui_textclip_word(s, n, 18, &a, &b);             /* "x" at the end */
    CHECK(a == 18 && b == 19);
    ui_textclip_word(s, n, 19, &a, &b);             /* past the end: empty at the end */
    CHECK(a == 19 && b == 19);
    ui_textclip_word("a--b", 4, 1, &a, &b);         /* each '-' alone */
    CHECK(a == 1 && b == 2);
    ui_textclip_word("caf\xe9", 4, 3, &a, &b);      /* a byte outside ASCII: alone */
    CHECK(a == 3 && b == 4);
}

int main(void)
{
    printf("test_textclip\n");
    RUN(tc_set);
    RUN(tc_paths);
    RUN(tc_first_line);
    RUN(tc_words);
    return unit_report("test_textclip");
}
