/*
 * Host unit tests for the M panel's pins (1.5 stage 15e;
 * kernel/files/pins_core.h; docs/plans/1.5.md, note (17)(d)): the path
 * checks (under /home/user only, no "." or ".." part, no control byte, no
 * empty part), the file's strict parsing (refused whole: too big, too many
 * pins, a line too long, a bad path, a path twice), adding and removing in
 * order, the file written back. 1.5 stage 15f (note (17)(e)): the
 * taskbar's pins (pins_setup: at most 9, the apps by their bare names),
 * the faults' order (a line's own fault, then a path twice, then too many).
 */
#include <stdint.h>
#include <string.h>
#include "tests/unit/unit.h"
#include "kernel/files/pins_core.c"

static struct pins p;
static char data[PINS_FILE_MAX + 64];
static char out[PINS_FILE_MAX + 64];

static enum pins_result chk(const char *s)
{
    return pins_check(s, (uint32_t)strlen(s));
}

static enum pins_result parse(const char *s)
{
    return pins_parse(&p, s, (uint32_t)strlen(s));
}

static void pc_check(void)
{
    CHECK_EQ(chk("/home/user/Documents"), PINS_OK);
    CHECK_EQ(chk("/home/user/Documents/notes.txt"), PINS_OK);
    CHECK_EQ(chk("/home/user/My notes.txt"), PINS_OK);           /* a space is a name's */
    CHECK_EQ(chk("/home/user/.hidden"), PINS_OK);                /* a dot name is not a "." part */
    CHECK_EQ(chk("/home/user/a..b"), PINS_OK);
    CHECK_EQ(chk("/home/user/caf\xc3\xa9"), PINS_OK);            /* bytes 0x80 and up are a name's */
    CHECK_EQ(chk("/home/user"), PINS_E_PLACE);                   /* home itself: nothing under it */
    CHECK_EQ(chk("/home/user/"), PINS_E_PLACE);
    CHECK_EQ(chk("/home/userx/a"), PINS_E_PLACE);
    CHECK_EQ(chk("/tmp/a.txt"), PINS_E_PLACE);
    CHECK_EQ(chk("/"), PINS_E_PLACE);
    CHECK_EQ(chk("home/user/a"), PINS_E_PLACE);                  /* not absolute */
    CHECK_EQ(chk(""), PINS_E_EMPTY);
    CHECK_EQ(chk("/home/user/./a"), PINS_E_DOT);
    CHECK_EQ(chk("/home/user/a/.."), PINS_E_DOT);
    CHECK_EQ(chk("/home/user/.."), PINS_E_DOT);
    CHECK_EQ(chk("/home/user/a/../../../etc"), PINS_E_DOT);
    CHECK_EQ(chk("/home/user//a"), PINS_E_EMPTY);
    CHECK_EQ(chk("/home/user/a/"), PINS_E_EMPTY);
    CHECK_EQ(chk("/home/user/a\tb"), PINS_E_CTRL);
    CHECK_EQ(chk("/home/user/a\rb"), PINS_E_CTRL);
    CHECK_EQ(chk("/home/user/a\x7f"), PINS_E_CTRL);
    CHECK_EQ(pins_check("/home/user/a\0b", 13), PINS_E_CTRL);   /* a NUL inside */
    /* The longest line: PINS_LINE_MAX bytes fit, one more is too long. */
    memcpy(data, PINS_HOME, 11);
    memset(data + 11, 'x', PINS_LINE_MAX - 11);
    CHECK_EQ(pins_check(data, PINS_LINE_MAX), PINS_OK);
    data[PINS_LINE_MAX] = 'x';
    CHECK_EQ(pins_check(data, PINS_LINE_MAX + 1), PINS_E_LONG);
}

static void pc_parse(void)
{
    CHECK_EQ(parse(""), PINS_OK);                                /* an empty file: no pins */
    CHECK_EQ(p.n, 0);
    CHECK_EQ(parse("/home/user/Documents\n/home/user/a.txt\n"), PINS_OK);
    CHECK(p.n == 2 && p.used == 38);
    uint32_t len = 0;
    CHECK(strcmp(pins_path(&p, 0, &len), "/home/user/Documents") == 0 && len == 20);
    CHECK(strcmp(pins_path(&p, 1, &len), "/home/user/a.txt") == 0 && len == 16);
    CHECK(pins_path(&p, 2, &len) == 0);
    CHECK_EQ(parse("/home/user/a.txt"), PINS_OK);                /* the last line's line feed may be missing */
    CHECK_EQ(p.n, 1);
    /* Each fault refuses the file whole: nothing kept. */
    CHECK_EQ(parse("/home/user/a\n/tmp/b\n"), PINS_E_PLACE);
    CHECK_EQ(p.n, 0);
    CHECK_EQ(parse("/home/user/a\n\n/home/user/b\n"), PINS_E_EMPTY);
    CHECK_EQ(p.n, 0);
    CHECK_EQ(parse("/home/user/a\r\n"), PINS_E_CTRL);
    CHECK_EQ(parse("/home/user/a\n/home/user/../x\n"), PINS_E_DOT);
    CHECK_EQ(parse("/home/user/a\n/home/user/a\n"), PINS_E_DUP);
    CHECK_EQ(p.n, 0);
    /* 32 pins fit; 33 are too many. */
    uint32_t at = 0;
    for (int i = 0; i < 33; i++)
        at += (uint32_t)sprintf(data + at, "/home/user/f%02d\n", i);
    CHECK_EQ(pins_parse(&p, data, at - 15), PINS_OK);           /* the first 32 lines */
    CHECK_EQ(p.n, 32);
    CHECK_EQ(pins_parse(&p, data, at), PINS_E_MANY);
    CHECK_EQ(p.n, 0);
    /* More than 4 KiB: too big, whatever it holds. */
    memset(data, '\n', PINS_FILE_MAX + 1);
    CHECK_EQ(pins_parse(&p, data, PINS_FILE_MAX + 1), PINS_E_BIG);
    /* A long line in the file. */
    memcpy(data, PINS_HOME, 11);
    memset(data + 11, 'y', PINS_LINE_MAX);
    data[PINS_LINE_MAX + 11] = '\n';
    CHECK_EQ(pins_parse(&p, data, PINS_LINE_MAX + 12), PINS_E_LONG);
    CHECK_EQ(p.n, 0);
}

static void pc_add_remove(void)
{
    pins_init(&p);
    CHECK_EQ(pins_add(&p, "/home/user/A", 12), PINS_OK);
    CHECK_EQ(pins_add(&p, "/home/user/Bb", 13), PINS_OK);
    CHECK_EQ(pins_add(&p, "/home/user/Ccc", 14), PINS_OK);
    CHECK_EQ(pins_add(&p, "/home/user/Bb", 13), PINS_E_DUP);
    CHECK_EQ(pins_add(&p, "/tmp/x", 6), PINS_E_PLACE);
    CHECK(p.n == 3 && p.used == 42);
    CHECK_EQ(pins_find(&p, "/home/user/Ccc", 14), 2);
    CHECK_EQ(pins_find(&p, "/home/user/Cc", 13), -1);
    CHECK(pins_remove(&p, 1));                                    /* the middle one: the others keep their order */
    CHECK(p.n == 2 && p.used == 28);
    CHECK(strcmp(pins_path(&p, 0, 0), "/home/user/A") == 0 && strcmp(pins_path(&p, 1, 0), "/home/user/Ccc") == 0);
    CHECK_EQ(pins_find(&p, "/home/user/Ccc", 14), 1);
    CHECK(!pins_remove(&p, 2));
    CHECK_EQ(pins_add(&p, "/home/user/D", 12), PINS_OK);          /* appended after the others */
    uint32_t n = pins_format(&p, out, sizeof(out));
    CHECK(n == 41 && memcmp(out, "/home/user/A\n/home/user/Ccc\n/home/user/D\n", 41) == 0);
    CHECK_EQ(pins_format(&p, out, 40), 0);                         /* too small: nothing */
    /* What pins_format wrote reads back the same. */
    struct pins q;
    pins_setup(&q, 0, false);                                     /* 1.5 stage 15f: the M panel's limits */
    CHECK_EQ(pins_parse(&q, out, n), PINS_OK);
    CHECK(q.n == 3 && q.used == p.used && strcmp(pins_path(&q, 2, 0), "/home/user/D") == 0);
    while (p.n)
        CHECK(pins_remove(&p, 0));
    CHECK(p.used == 0 && pins_format(&p, out, sizeof(out)) == 0);
    /* Full: 32 pins, or 4 KiB of lines. */
    for (int i = 0; i < 32; i++) {
        char s[32];
        int l = sprintf(s, "/home/user/g%02d", i);
        CHECK_EQ(pins_add(&p, s, (uint32_t)l), PINS_OK);
    }
    CHECK_EQ(pins_add(&p, "/home/user/more", 15), PINS_E_MANY);
    pins_init(&p);
    memcpy(data, PINS_HOME, 11);
    for (int i = 0; i < 3; i++) {                                 /* 3 lines of 1,024 bytes and their line feeds */
        memset(data + 11, (char)('a' + i), PINS_LINE_MAX - 11);
        CHECK_EQ(pins_add(&p, data, PINS_LINE_MAX), PINS_OK);
    }
    CHECK_EQ(p.used, 3075);
    memset(data + 11, 'd', PINS_LINE_MAX - 11);
    CHECK_EQ(pins_add(&p, data, PINS_LINE_MAX), PINS_E_BIG);      /* 4,100 bytes: too big */
    CHECK_EQ(pins_add(&p, data, 1020), PINS_OK);                  /* 4,096 bytes: exactly fits */
    CHECK_EQ(p.used, PINS_FILE_MAX);
    CHECK_EQ(pins_add(&p, "/home/user/z", 12), PINS_E_BIG);
}

static void pc_name_reason(void)
{
    uint32_t n = 0;
    const char *s = pins_name("/home/user/Documents/notes.txt", 30, &n);
    CHECK(n == 9 && memcmp(s, "notes.txt", 9) == 0);
    s = pins_name("/home/user/Music", 16, &n);
    CHECK(n == 5 && memcmp(s, "Music", 5) == 0);
    CHECK(strcmp(pins_reason(PINS_E_BIG), "the file is too big") == 0);
    CHECK(strcmp(pins_reason(PINS_E_PLACE), "a path outside /home/user") == 0);
    CHECK(strcmp(pins_reason(PINS_E_DUP), "a path listed twice") == 0);
}

/* 1.5 stage 15f: the taskbar's pins. */
static void pc_taskbar(void)
{
    CHECK_EQ(pins_app("Files", 5), 0);
    CHECK_EQ(pins_app("Console", 7), 1);
    CHECK_EQ(pins_app("About", 5), 2);
    CHECK_EQ(pins_app("Settings", 8), 3);                       /* 1.6a S4c-2 */
    CHECK_EQ(pins_app("Setting", 7), -1);
    CHECK_EQ(pins_app("Abou", 4), -1);
    CHECK_EQ(pins_app("files", 5), -1);
    /* The M panel's pins take no app name. */
    pins_setup(&p, 0, false);
    CHECK_EQ(pins_add(&p, "Files", 5), PINS_E_PLACE);
    CHECK_EQ(pins_check_in(&p, "Console", 7), PINS_E_PLACE);
    /* The taskbar's: the apps and paths, 9 at most. */
    pins_setup(&p, TPINS_MAX, true);
    CHECK(p.n == 0 && p.max == 9 && p.apps);
    CHECK_EQ(pins_check_in(&p, "Console", 7), PINS_OK);
    CHECK_EQ(pins_add(&p, "Files", 5), PINS_OK);
    CHECK_EQ(pins_add(&p, "Console", 7), PINS_OK);
    CHECK_EQ(pins_add(&p, "About", 5), PINS_OK);
    CHECK_EQ(pins_add(&p, "Files", 5), PINS_E_DUP);
    CHECK_EQ(pins_add(&p, "files", 5), PINS_E_PLACE);
    CHECK_EQ(pins_add(&p, "Terminal", 8), PINS_E_PLACE);
    for (int i = 0; i < 6; i++) {
        char s[32];
        int l = sprintf(s, "/home/user/t%d", i);
        CHECK_EQ(pins_add(&p, s, (uint32_t)l), PINS_OK);
    }
    CHECK_EQ(p.n, 9);
    CHECK_EQ(pins_add(&p, "/home/user/more", 15), PINS_E_MANY);
    CHECK_EQ(pins_add(&p, "/home/user/t0", 13), PINS_E_DUP);     /* a path twice before too many */
    CHECK_EQ(pins_add(&p, "/tmp/x", 6), PINS_E_PLACE);           /* a bad path before both */
    CHECK_EQ(p.n, 9);
    /* Written and read back (the apps as their bare names). */
    uint32_t n = pins_format(&p, out, sizeof(out));
    CHECK(n == 20 + 6 * 14 && memcmp(out, "Files\nConsole\nAbout\n/home/user/t0\n", 34) == 0);
    struct pins q;
    pins_setup(&q, TPINS_MAX, true);
    CHECK_EQ(pins_parse(&q, out, n), PINS_OK);
    CHECK(q.n == 9 && strcmp(pins_path(&q, 1, 0), "Console") == 0 && q.max == 9 && q.apps);
    /* A file of 10 lines: too many, nothing kept; the faults' order. */
    memcpy(data, out, n);
    memcpy(data + n, "/home/user/t9\n", 14);
    CHECK_EQ(pins_parse(&q, data, n + 14), PINS_E_MANY);
    CHECK_EQ(q.n, 0);
    memcpy(data + n, "/home/user/t0\n", 14);
    CHECK_EQ(pins_parse(&q, data, n + 14), PINS_E_DUP);
    memcpy(data + n, "/home/user/.\n", 13);
    CHECK_EQ(pins_parse(&q, data, n + 13), PINS_E_DOT);
    CHECK_EQ(q.n, 0);
    /* pins_init keeps the limits. */
    pins_init(&p);
    CHECK(p.n == 0 && p.used == 0 && p.max == 9 && p.apps);
    pins_setup(&p, 0, false);
}

int main(void)
{
    printf("pins_core unit tests\n");
    RUN(pc_check);
    RUN(pc_parse);
    RUN(pc_add_remove);
    RUN(pc_name_reason);
    RUN(pc_taskbar);                /* 1.5 stage 15f */
    return unit_report("pins_core");
}
