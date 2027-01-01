#ifndef MADIRE_DISPLAY_UI_DESKLAYOUT_H
#define MADIRE_DISPLAY_UI_DESKLAYOUT_H

/*
 * The desktop icons' places, the pure part (1.6a D1; docs/plans/1.6.md
 * R-18; D1's pre-code report, the owner's answers Q1-Q9 of 27 Dec 2026;
 * host unit tests in tests/unit/test_desk_layout.c; the kernel side is
 * files_app.c; the QEMU harness, tests/desktop_ref.py, does not compute
 * cells: it draws the cells the kernel logs, "files: desk cells", and part
 * 10's literal cell strings are the proof of these rules). Pure: no
 * file access, drawing, printing or panics; part of the toolkit.
 *
 * Cells: ui_deskicons.h's grid (rows x cols cells, column by column from
 * the top left); a cell's number is col x rows + row, so cell order is the
 * icons' order when they are packed. At most DESK_LAYOUT_CELLS cells are
 * used (the first ones in that order).
 *
 * A place is where an icon wants to be, in dp from the area's top left
 * (the top left of its cell: DESK_MARGIN_X_DP + col x (DESK_CELL_W_DP +
 * DESK_GAP_DP), DESK_MARGIN_Y_DP + row x (DESK_CELL_H_DP + DESK_GAP_DP)),
 * so it is the same at every scale; x < 0: no place (packed). D1 always
 * snaps a place to its nearest cell (Align to grid on, the owner's Q2).
 * 1.6a D2: the cells are those of the icons' size z (desk_size_def; the
 * measures above are Medium's).
 *
 * desk_layout_arrange gives every icon a cell of its own: first the icons
 * with a place on this screen, in icon order (the Trash, icon 0, first),
 * each the free cell nearest its place's cell (its own if free); then
 * those whose place lies off this screen, in icon order, each the free
 * cell nearest its place clamped to the grid (review F5); then
 * the icons with no place, each the first free cell in cell order. With
 * no place at all every icon i gets cell i: the packed grid of 1.6a R3.
 * "Nearest": the smallest distance between the cells' top lefts in dp
 * (squared), ties to the lower cell number.
 *
 * desk_layout_move: the selected icons dragged so that icon `held` lands
 * in cell (tc, tr): each keeps its offset from `held` in cells (a group
 * keeps its shape, the owner's decision of 26 Dec 2026); the icons not
 * selected stay; `held` first, then the others in icon order, each takes
 * its cell if it is on the grid and free, else the free cell nearest it
 * (clamped to the grid). Icons never share a cell (Q3 of 26 Dec).
 *
 * 1.6a D2 (the owner's GO of 31 Dec 2026):
 * desk_layout_convert: a place of one size as the same place of another:
 * the same column and row, the rest of the way to the next one scaled.
 *
 * Align icons to grid off (desk_layout_free): every icon stays exactly at
 * its place, no two cells overlapping. First the places on the area that
 * overlap none before them, in icon order; then the others with a place
 * (those off the area moved to its edge), each to the free spot nearest
 * it: its place, or beside an icon already placed (straight left, right,
 * above or below: at its edge), or else a free cell of the grid, or else
 * between the icons (a spot is found whenever there is one); then the
 * icons with no place, each the first grid cell in cell order that touches
 * no icon, or else a free spot found as above from the first cell. True.
 * Only if an icon finds no spot at all (scattered icons can leave no gap
 * wide enough) all of them go by desk_layout_arrange instead, so none is
 * ever lost from view: false (the caller shows that but keeps the places:
 * they come back when there is room; D2's fresh-eyes review).
 * desk_layout_free_move: the selected icons dragged so that `held` lands
 * at t: each keeps its offset from `held` in dp, moved inside the area;
 * `held` first, then the others in icon order; only one that would overlap
 * goes to the free spot nearest it. False (nothing moves) if one has none.
 *
 * Auto arrange (desk_layout_auto): the icons in the order of their places
 * (the cell nearest each, column by column; the same cell: the lower
 * number; those with none last) fill the cells from the first with no
 * holes. desk_layout_auto_move: the selected icons, in their order, taken
 * out and put back so that `held` lands in cell (tc, tr) (clamped so that
 * they stay in the row of icons), the others closing up.
 *
 * The layout file (DESK_LAYOUT_FILE; the owner's Q3 of 27 Dec 2026): text,
 * the first line exactly DESK_LAYOUT_HEAD2 (1.6a D2, version 2), then the
 * settings line "size=<large|medium|small> auto=<0|1> align=<0|1>
 * show=<0|1>" (exactly so, one space between), then one line per icon (a
 * file of version 1, first line DESK_LAYOUT_HEAD, has no settings line:
 * read as size=medium auto=0 align=1 show=1; written as version 2 by the
 * next save). An icon's line:
 * "<x> <y> <name>" ending in a line feed (the last one's may be missing),
 * x and y plain decimals (no sign, no leading zero but "0") from 0 to
 * DESK_LAYOUT_DP_MAX, one space each, the name to the end of the line;
 * the Trash's line names DESK_LAYOUT_TRASH (a real name never holds '/').
 * At most DESK_LAYOUT_LINES icon lines and DESK_LAYOUT_FILE_MAX bytes.
 * Read with strict checks, refused whole on the first fault (the caller
 * keeps nothing it was given unless the end says DESK_LAYOUT_OK):
 *   - more than DESK_LAYOUT_FILE_MAX bytes: DESK_LAYOUT_E_BIG, from
 *     desk_layout_size on the file's size before any byte is read (the
 *     reader itself cannot meet it: DESK_LAYOUT_LINES lines of
 *     DESK_LAYOUT_LINE_MAX bytes stay below it, so a longer file fails
 *     on its lines first);
 * then desk_layout_parse_feed / _end:
 *   - a first line "madire-desktop-layout <v>", v a version that starts
 *     with a digit (to the first space, tab, carriage return, line feed or
 *     the end) and is neither "1" nor "2": DESK_LAYOUT_E_VERSION (a later
 *     version, refused safely); any other first line
 *     ("madire-desktop-layout 1" or "... 2" followed by
 *     a carriage return or a space among them: this version's, damaged),
 *     or none: DESK_LAYOUT_E_HEAD;
 *   - version 2's settings line bad or missing: DESK_LAYOUT_E_FORM;
 *   - more than DESK_LAYOUT_LINES icon lines: DESK_LAYOUT_E_MANY;
 *   - a line longer than DESK_LAYOUT_LINE_MAX bytes: DESK_LAYOUT_E_LONG;
 *   - a bad number or separator, or an empty line or name:
 *     DESK_LAYOUT_E_FORM;
 *   - a name with a control byte (below 0x20, or 0x7F): DESK_LAYOUT_E_CTRL;
 *   - a name with '/' (but DESK_LAYOUT_TRASH), or "." or "..":
 *     DESK_LAYOUT_E_NAME;
 *   - a name listed twice: DESK_LAYOUT_E_DUP;
 *   - two places whose cells (of the file's size) overlap:
 *     DESK_LAYOUT_E_OVERLAP.
 * desk_layout_line writes one line (the writer's side, the same rules).
 */

#include <stdbool.h>
#include <stdint.h>
#include "kernel/display/ui_deskicons.h"

#define DESK_LAYOUT_CELLS     1024u     /* the cells used at most (a 4K screen has about 850) */
#define DESK_LAYOUT_LINES     129u
#define DESK_LAYOUT_FILE_MAX  36864u
#define DESK_LAYOUT_DP_MAX    16384
#define DESK_LAYOUT_LINE_MAX  267u      /* "16384 16384 " and a name of 255 bytes */
#define DESK_LAYOUT_NAME_MAX  255u
#define DESK_LAYOUT_HEAD      "madire-desktop-layout 1"
#define DESK_LAYOUT_HEAD2     "madire-desktop-layout 2"      /* 1.6a D2 */
#define DESK_LAYOUT_HEAD_STEM "madire-desktop-layout "
#define DESK_LAYOUT_TRASH     "/trash"
#define DESK_LAYOUT_DIR1      "/home/user/.config"
#define DESK_LAYOUT_DIR2      "/home/user/.config/madire"
#define DESK_LAYOUT_FILE      "/home/user/.config/madire/desktop-layout"
#define DESK_LAYOUT_FILE_NEW  "/home/user/.config/madire/desktop-layout.new"
/* 1.6a S4c-2 (R-26): a damaged file's copy, made before it is replaced.
 * 1.6a S5-1 (R-28): an earlier copy is never replaced: the next ones are
 * called the same with "-2" to "-9" after it. */
#define DESK_LAYOUT_DAMAGED_MAX 9u
#define DESK_LAYOUT_DAMAGED     "/home/user/.config/madire/desktop-layout.damaged"
#define DESK_LAYOUT_DAMAGED_NEW "/home/user/.config/madire/desktop-layout.damaged.new"

/* 1.6a D2: the desktop's settings (View), as the layout file holds them. */
struct desk_settings {
    uint8_t size;                       /* enum desk_size */
    bool automatic, align, show;        /* Auto arrange, Align icons to grid, Show desktop icons */
};
/* Medium, not automatic, aligned, shown. */
void desk_settings_default(struct desk_settings *set);

/* The top left of size z's cell (col, row) in dp from the area's top left. */
struct desk_place desk_layout_cell_place(uint32_t z, uint32_t col, uint32_t row);

/* The cell whose top left is nearest place p, clamped to cols x rows. */
void desk_layout_snap(uint32_t z, struct desk_place p, uint32_t cols, uint32_t rows, uint32_t *col, uint32_t *row);

/* 1.6a D2: place p of size `from` as size `to`'s (x < 0 stays). */
struct desk_place desk_layout_convert(struct desk_place p, uint32_t from, uint32_t to);

/* The cells used of a cols x rows grid (at most DESK_LAYOUT_CELLS). */
uint32_t desk_layout_cells(uint32_t cols, uint32_t rows);

/* cell[i] for the n icons (want[i] their places); n at most the cells
 * used and DESK_ICONS_MAX (else the extra icons get cell 0xFFFF). */
void desk_layout_arrange(uint32_t z, const struct desk_place *want, uint32_t n, uint32_t cols, uint32_t rows,
                         uint16_t *cell);

/* The move above: out[i] the new cell of icon i (cell[] the cells now,
 * sel[i] nonzero for the icons dragged, held one of them). */
void desk_layout_move(uint32_t z, const uint16_t *cell, uint32_t n, const uint8_t *sel, uint32_t held, int32_t tc,
                      int32_t tr, uint32_t cols, uint32_t rows, uint16_t *out);

/* 1.6a D2: Align off (above): at[i] for the n icons on an area whose
 * places go from (0, 0) to (mx, my) (desk_icons_max). want and at may not
 * be the same array. */
bool desk_layout_free(uint32_t z, const struct desk_place *want, uint32_t n, int32_t mx, int32_t my, uint32_t cols,
                      uint32_t rows, struct desk_place *at);
bool desk_layout_free_move(uint32_t z, const struct desk_place *at, uint32_t n, const uint8_t *sel, uint32_t held,
                           int32_t tx, int32_t ty, int32_t mx, int32_t my, uint32_t cols, uint32_t rows,
                           struct desk_place *out);

/* The free spot nearest p (moved inside the area, 0 to m) for one more
 * icon beside the n in at (above); x < 0 if there is none. */
struct desk_place desk_layout_spot(uint32_t z, const struct desk_place *at, uint32_t n, struct desk_place p,
                                   struct desk_place m, uint32_t cols, uint32_t rows);

/* 1.6a D2: Auto arrange (above). */
void desk_layout_auto(uint32_t z, const struct desk_place *want, uint32_t n, uint32_t cols, uint32_t rows,
                      uint16_t *cell);
void desk_layout_auto_move(const uint16_t *cell, uint32_t n, const uint8_t *sel, uint32_t held, int32_t tc,
                           int32_t tr, uint32_t cols, uint32_t rows, uint16_t *out);

/* 1.6a D2: Sort by. An icon as the order sees it (icon 0, the Trash, is
 * always first; folders come before files whatever the order). */
enum desk_sort { DESK_SORT_NAME, DESK_SORT_SIZE, DESK_SORT_TYPE, DESK_SORT_DATE };
struct desk_sort_item {
    const char *name;
    uint32_t len;
    bool folder;
    uint64_t size;                      /* a file's bytes */
    int64_t mtime;
};
/* order[k]: the icon in place k, for icon 0 and the n - 1 items (item(ctx,
 * i) fills icon i's, 1 <= i < n; n at most DESK_ICONS_MAX), the items given
 * in Files' order (by name). Name: that order; Size: the largest first,
 * folders by name; Type: by the name's ending, either case (none first);
 * Date: the newest first. Equal ones: by name (the order given). */
void desk_layout_sort(enum desk_sort by, uint32_t n, void (*item)(void *ctx, uint32_t i, struct desk_sort_item *it),
                      void *ctx, uint8_t *order);

enum desk_layout_result { DESK_LAYOUT_OK, DESK_LAYOUT_E_BIG, DESK_LAYOUT_E_HEAD, DESK_LAYOUT_E_VERSION,
                          DESK_LAYOUT_E_MANY, DESK_LAYOUT_E_LONG, DESK_LAYOUT_E_FORM, DESK_LAYOUT_E_CTRL,
                          DESK_LAYOUT_E_NAME, DESK_LAYOUT_E_DUP, DESK_LAYOUT_E_OVERLAP };

/* The reader's state: fed the file's bytes in any pieces. */
struct desk_layout_parse {
    enum desk_layout_result r;
    uint32_t bytes, lines;              /* read so far; icon lines */
    bool head;                          /* the first line read */
    bool set_due;                       /* 1.6a D2: version 2: the settings line comes next */
    uint8_t version;                    /* 1 or 2 once `head` */
    struct desk_settings set;           /* the file's settings (version 1: the defaults) */
    uint32_t len;                       /* the line being read */
    char line[DESK_LAYOUT_LINE_MAX + 1];
    uint64_t hash[DESK_LAYOUT_LINES];   /* each icon line's name (FNV-1a 64, for duplicates) */
    struct desk_place at[DESK_LAYOUT_LINES];
};

/* each(ctx, name, len, place): one icon line read and checked (not NUL-
 * terminated); the caller keeps it aside until the end says OK. */
typedef void (*desk_layout_each)(void *ctx, const char *name, uint32_t len, struct desk_place p);

void desk_layout_parse_init(struct desk_layout_parse *p);
/* The next n bytes; the result so far (DESK_LAYOUT_OK while no fault). */
enum desk_layout_result desk_layout_parse_feed(struct desk_layout_parse *p, const char *buf, uint32_t n,
                                               desk_layout_each each, void *ctx);
/* The end of the file: the final result. */
enum desk_layout_result desk_layout_parse_end(struct desk_layout_parse *p, desk_layout_each each, void *ctx);

/* DESK_LAYOUT_E_BIG if a file of `size` bytes is too big, else OK. */
enum desk_layout_result desk_layout_size(uint64_t size);

/* Place p (x >= 0) moved to the top left of its nearest cell (unclamped
 * up to DESK_LAYOUT_CELLS columns and rows, then to DESK_LAYOUT_DP_MAX):
 * every place is written snapped (review F6; 1.6a D2: but while Align
 * icons to grid is off and in effect); x < 0 stays as it is. */
struct desk_place desk_layout_snap_place(uint32_t z, struct desk_place p);

/* True if two places' cells (size z's, from each)
 * overlap: the reader's test (DESK_LAYOUT_E_OVERLAP), the writer's too
 * (a place overlapping one already written is never written; review A). */
bool desk_layout_overlap(uint32_t z, struct desk_place a, struct desk_place b);

/* 1.6a D2: the settings line with its line feed into out (size bytes); its
 * length, or 0 if it does not fit or the size is unknown. */
uint32_t desk_layout_settings_line(char *out, uint32_t size, const struct desk_settings *set);

/* True if a file's first n bytes (all it has, or at least its first line)
 * start with a later version's first line (DESK_LAYOUT_E_VERSION's rule
 * above, the owner's of 27 Dec 2026): a later version's file, however it
 * is refused (too big, a first line too long, a bad line; review E). */
bool desk_layout_is_later(const char *s, uint32_t n);

/* Whether a file refused with `refused` (DESK_LAYOUT_OK: not refused)
 * may be written over: never a later version's (E_VERSION, or `later`
 * from desk_layout_is_later; review F3, the owner's option (a) of 27 Dec
 * 2026: moves then work for that boot but are not saved; review E); a
 * damaged file of this version, or a file that is no layout file at all,
 * is replaced by the next save. 1.6a S4c-2 (R-26): only once it is copied
 * to DESK_LAYOUT_DAMAGED (the caller's rule), and so never one over
 * DESK_LAYOUT_FILE_MAX bytes (E_BIG), which is not copied. (A file that
 * could not be read whole is never written over either: the caller's
 * rule, review D.) */
bool desk_layout_may_save(enum desk_layout_result refused, bool later);

/* A word for the log: "too big", "not a layout file", "a later version",
 * "too many lines", "a line too long", "a bad line", "a control byte in a
 * name", "a bad name", "a name twice", "two icons in one place". */
const char *desk_layout_reason(enum desk_layout_result r);

/* True if a name can be written (1 to 255 bytes, no control byte, no
 * '/', not "." or ".."): names with a control byte are never written
 * (their places kept until the power-off, the owner's Q4). */
bool desk_layout_name_ok(const char *name, uint32_t len);

/* The line "<x> <y> <name>\n" into out (size bytes); its length, or 0 if
 * it does not fit or the place or name is bad (the Trash: name
 * DESK_LAYOUT_TRASH). */
uint32_t desk_layout_line(char *out, uint32_t size, struct desk_place p, const char *name, uint32_t len);

#endif
