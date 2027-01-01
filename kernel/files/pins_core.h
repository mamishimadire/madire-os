#ifndef MADIRE_FILES_PINS_CORE_H
#define MADIRE_FILES_PINS_CORE_H

/*
 * The M panel's pins, the pure part (1.5 stage 15e; docs/plans/1.5.md,
 * note (17)(d); host unit tests in tests/unit/test_pins_core.c).
 *
 * The pins file, PINS_FILE: one absolute path a line, each line ending in
 * a line feed (the last one's may be missing when read), at most PINS_MAX
 * lines and PINS_FILE_MAX bytes. Read with strict checks (pins_parse),
 * refused whole on the first fault (nothing kept):
 *   - the file longer than PINS_FILE_MAX bytes: PINS_E_BIG;
 *   - more than PINS_MAX lines: PINS_E_MANY;
 *   - a line longer than PINS_LINE_MAX bytes: PINS_E_LONG;
 *   - a path (pins_check) with a control byte (below 0x20, or 0x7F; a
 *     carriage return included): PINS_E_CTRL; not under /home/user (it
 *     must start "/home/user/" and name something there): PINS_E_PLACE; a
 *     "." or ".." part: PINS_E_DOT; an empty part ("//", a '/' at the end)
 *     or an empty line: PINS_E_EMPTY; a path listed twice: PINS_E_DUP.
 * The paths are kept in the order read (the panel's order: the order
 * pinned), each followed by a NUL in buf; `used` counts the file's bytes
 * (each path and its line feed), so the list always fits PINS_FILE_MAX.
 * pins_add appends a path (the same checks; PINS_E_DUP, PINS_E_MANY or
 * PINS_E_BIG when it cannot), pins_remove takes one out, pins_format
 * writes the file's bytes. No state outside the struct.
 * 1.5 stage 15f (docs/plans/1.5.md, note (17)(e)): the taskbar's pins use
 * the same rules through pins_setup: at most `max` pins (TPINS_MAX: 9; 0
 * keeps PINS_MAX) and, with `apps`, a line may also be one of the app
 * names "Files", "Console", "About" or "Settings" (pins_app), whole; the file
 * TPINS_FILE, at most PINS_FILE_MAX bytes as the M panel's. pins_init
 * keeps the limits pins_setup set.
 */

#include <stdbool.h>
#include <stdint.h>

#define PINS_MAX       32u
#define PINS_FILE_MAX  4096u
#define PINS_LINE_MAX  1024u
#define PINS_HOME      "/home/user/"
#define PINS_DIR1      "/home/user/.config"
#define PINS_DIR2      "/home/user/.config/madire"
#define PINS_FILE      "/home/user/.config/madire/pins"
#define PINS_FILE_NEW  "/home/user/.config/madire/pins.new"
/* 1.5 stage 15f: the taskbar's pins. */
#define TPINS_MAX      9u
#define TPINS_FILE     "/home/user/.config/madire/taskbar-pins"
#define TPINS_FILE_NEW "/home/user/.config/madire/taskbar-pins.new"

enum pins_result { PINS_OK, PINS_E_BIG, PINS_E_MANY, PINS_E_LONG, PINS_E_CTRL, PINS_E_PLACE, PINS_E_DOT,
                   PINS_E_EMPTY, PINS_E_DUP };

struct pins {
    uint32_t n;                         /* the pins */
    uint32_t used;                      /* the file's bytes: each path and its line feed */
    uint16_t off[PINS_MAX];             /* each path's start in buf */
    uint16_t len[PINS_MAX];             /* and its length (no NUL) */
    char buf[PINS_FILE_MAX];
    uint32_t max;                       /* 1.5 stage 15f: the most pins (0: PINS_MAX) */
    bool apps;                          /* 1.5 stage 15f: the app names allowed */
};

/* No pins (the limits pins_setup set are kept). */
void pins_init(struct pins *p);

/* 1.5 stage 15f: no pins, at most max of them (0: PINS_MAX), the app
 * names allowed if apps. */
void pins_setup(struct pins *p, uint32_t max, bool apps);

/* 1.5 stage 15f: path (len bytes) is one of the app names "Files",
 * "Console", "About", "Settings" (1.6a S4c-2): its index (0 to 3), else -1. */
#define PINS_APPS 4
int pins_app(const char *path, uint32_t len);

/* 1.5 stage 15f: the checks on one line of p's file (pins_check, or with
 * p's apps an app name). */
enum pins_result pins_check_in(const struct pins *p, const char *path, uint32_t len);

/* The checks on one path of len bytes (the rules above). */
enum pins_result pins_check(const char *path, uint32_t len);

/* The file's len bytes read into p (the rules above); on a fault p has no
 * pins and the fault is returned. */
enum pins_result pins_parse(struct pins *p, const char *data, uint32_t len);

/* The pin naming path (len bytes), or -1. */
int32_t pins_find(const struct pins *p, const char *path, uint32_t len);

/* Appends path (len bytes) as the last pin (the rules above). */
enum pins_result pins_add(struct pins *p, const char *path, uint32_t len);

/* Takes pin i out (the others keep their order); false if there is none. */
bool pins_remove(struct pins *p, uint32_t i);

/* Pin i's path (NUL-terminated) and its length; null if there is none. */
const char *pins_path(const struct pins *p, uint32_t i, uint32_t *len);

/* The last part of path (len bytes): its name, and the name's length. */
const char *pins_name(const char *path, uint32_t len, uint32_t *name_len);

/* Writes the file's bytes (p->used of them) to out (size bytes); 0 if
 * they do not fit (or there are none). */
uint32_t pins_format(const struct pins *p, char *out, uint32_t size);

/* A short reason for the log ("too big", "too many pins", ...). */
const char *pins_reason(enum pins_result r);

#endif
