#ifndef MADIRE_SETTINGS_SETTINGS_CORE_H
#define MADIRE_SETTINGS_SETTINGS_CORE_H

/*
 * The saved settings, the pure part (1.6a S4c-2; docs/plans/1.6.md, C4 and
 * R-26; host unit tests in tests/unit/test_settings_core.c). The kernel
 * side is desktop.c (what is shown) and files_app.c (the file calls). No
 * file access, drawing, printing or panics here.
 *
 * The file (SETTINGS_FILE, at most SETTINGS_FILE_MAX bytes): text, exactly
 * these five lines in this order, each ending in a line feed, the names in
 * lower case:
 *
 *   madire-settings 1
 *   mode=dark                 dark or light
 *   accent=blue               blue, teal, green, amber, orange, rose, purple or slate
 *   background=wallpaper      wallpaper, night, ocean, pine, sand, clay, rose, plum or graphite
 *   glass=medium              subtle, medium or strong
 *
 * settings_parse is strict: the first fault refuses the whole file and
 * leaves *out as it was. A first line "madire-settings <v>", v a version
 * that starts with a digit and is not "1", is a later version's file
 * (SETTINGS_E_LATER) however the rest of it looks, too big or damaged
 * included: such a file is never written over (settings_may_save).
 */

#include <stdbool.h>
#include <stdint.h>

#define SETTINGS_FILE     "/home/user/.config/madire/settings"
#define SETTINGS_FILE_NEW "/home/user/.config/madire/settings.new"
#define SETTINGS_FILE_MAX 512u
#define SETTINGS_LINE_MAX 64u           /* a line's bytes, its line feed not counted */
#define SETTINGS_HEAD     "madire-settings 1"

enum settings_accent { SETTINGS_BLUE, SETTINGS_TEAL, SETTINGS_GREEN, SETTINGS_AMBER, SETTINGS_ORANGE, SETTINGS_ROSE,
                       SETTINGS_PURPLE, SETTINGS_SLATE, SETTINGS_ACCENTS };
/* SETTINGS_WALLPAPER: the Madire wallpaper; the others a colour. */
enum settings_background { SETTINGS_WALLPAPER, SETTINGS_NIGHT, SETTINGS_OCEAN, SETTINGS_PINE, SETTINGS_SAND,
                           SETTINGS_CLAY, SETTINGS_BG_ROSE, SETTINGS_PLUM, SETTINGS_GRAPHITE, SETTINGS_BACKGROUNDS };
enum settings_glass { SETTINGS_SUBTLE, SETTINGS_MEDIUM, SETTINGS_STRONG, SETTINGS_GLASSES };

struct settings {
    bool light;
    uint8_t accent, background, glass;
};

/* The names as shown ("Blue"); the file's are the same in lower case. */
extern const char *const settings_accent_names[SETTINGS_ACCENTS];
extern const char *const settings_background_names[SETTINGS_BACKGROUNDS];
extern const char *const settings_glass_names[SETTINGS_GLASSES];

enum settings_result { SETTINGS_OK, SETTINGS_E_LATER, SETTINGS_E_BIG, SETTINGS_E_NUL, SETTINGS_E_END, SETTINGS_E_LONG,
                       SETTINGS_E_HEAD, SETTINGS_E_KEY, SETTINGS_E_TWICE, SETTINGS_E_VALUE, SETTINGS_E_MISSING,
                       SETTINGS_E_ORDER, SETTINGS_RESULTS };

/* Dark, Blue, the Madire wallpaper, Medium. */
void settings_default(struct settings *s);
bool settings_same(const struct settings *a, const struct settings *b);

/* A file of `size` bytes whose first `have` (at most SETTINGS_FILE_MAX) are
 * in buf: *out set only if SETTINGS_OK. A `have` below both size and
 * SETTINGS_FILE_MAX is the caller's short read, never given here. */
enum settings_result settings_parse(const char *buf, uint32_t have, uint64_t size, struct settings *out);

/* The file for s into out (size bytes): its length, or 0 if it does not fit
 * or a value is out of its list. */
uint32_t settings_format(const struct settings *s, char *out, uint32_t size);

/* Whether a file refused with r may be written over by the next change. */
bool settings_may_save(enum settings_result r);

/* A few words for the log. */
const char *settings_reason(enum settings_result r);

#endif
