/* Unit tests for kernel/display/ui_desklayout.c (1.6a D1; docs/plans/1.6.md
 * R-18; D1's pre-code report and the owner's answers Q1-Q9 of 27 Dec
 * 2026): the cells' places and snapping, the arrangement (packed as 1.6a
 * R3 with no place; places first, in icon order, the nearest free cell;
 * a smaller screen), a move (a group keeps its shape, taken cells and the
 * grid's edges give the nearest free cell, icons never share a cell), and
 * the layout file: every refusal, the version line, the limits exactly,
 * a reading in pieces, and the writer's lines read back. The module is
 * included directly. */
#include <stdint.h>
#include "tests/unit/unit.h"
#include "kernel/display/ui_desklayout.c"

/* 1024 x 768 at 100 %: 9 x 7 cells (ui_deskicons.c); 800 x 600: 7 x 5. */
#define COLS 9u
#define ROWS 7u

static void none(struct desk_place *w, uint32_t n)
{
    for (uint32_t i = 0; i < n; i++)
        w[i] = (struct desk_place){ -1, -1 };
}

static void test_places(void)
{
    struct desk_place p = desk_layout_cell_place(0, 0);
    CHECK(p.x == 20 && p.y == 22);
    p = desk_layout_cell_place(1, 0);
    CHECK(p.x == 122 && p.y == 22);
    p = desk_layout_cell_place(0, 1);
    CHECK(p.x == 20 && p.y == 114);
    p = desk_layout_cell_place(8, 6);
    CHECK(p.x == 836 && p.y == 574);
    uint32_t c, r;
    desk_layout_snap((struct desk_place){ 122, 22 }, COLS, ROWS, &c, &r);
    CHECK(c == 1 && r == 0);
    desk_layout_snap((struct desk_place){ 172, 22 }, COLS, ROWS, &c, &r);   /* 152 + 51 = 203: still 1 */
    CHECK(c == 1 && r == 0);
    desk_layout_snap((struct desk_place){ 173, 68 }, COLS, ROWS, &c, &r);   /* 204 / 102 = 2; (46 + 46) / 92 = 1 */
    CHECK(c == 2 && r == 1);
    desk_layout_snap((struct desk_place){ 0, 0 }, COLS, ROWS, &c, &r);
    CHECK(c == 0 && r == 0);
    desk_layout_snap((struct desk_place){ 16384, 16384 }, COLS, ROWS, &c, &r);  /* clamped */
    CHECK(c == 8 && r == 6);
    CHECK_EQ(desk_layout_cells(COLS, ROWS), 63);
    CHECK_EQ(desk_layout_cells(40, 40), DESK_LAYOUT_CELLS);
}

static void test_arrange(void)
{
    struct desk_place w[DESK_ICONS_MAX];
    uint16_t cell[DESK_ICONS_MAX];
    /* No place: the packed grid, icon i in cell i (1.6a R3's order). */
    none(w, 6);
    desk_layout_arrange(w, 6, COLS, ROWS, cell);
    for (uint32_t i = 0; i < 6; i++)
        CHECK_EQ(cell[i], i);
    /* The Trash placed at the bottom right: the items packed from cell 0. */
    w[0] = desk_layout_cell_place(8, 6);
    desk_layout_arrange(w, 6, COLS, ROWS, cell);
    CHECK_EQ(cell[0], 62);
    for (uint32_t i = 1; i < 6; i++)
        CHECK_EQ(cell[i], i - 1u);
    /* Two places in one cell: the second the nearest free cell. */
    w[1] = desk_layout_cell_place(8, 6);
    desk_layout_arrange(w, 6, COLS, ROWS, cell);
    CHECK_EQ(cell[0], 62);
    CHECK_EQ(cell[1], 61);              /* (8, 5): 92 dp, nearer than (7, 6) at 102 */
    for (uint32_t i = 2; i < 6; i++)
        CHECK_EQ(cell[i], i - 2u);
    /* A smaller screen (800 x 600: 7 x 5): the place clamped to (6, 4),
     * the place itself unchanged (the caller keeps it). */
    none(w, 6);
    w[3] = desk_layout_cell_place(8, 6);
    desk_layout_arrange(w, 6, 7, 5, cell);
    CHECK_EQ(cell[3], 34);              /* 6 x 5 + 4 */
    CHECK_EQ(cell[0], 0);
    CHECK_EQ(cell[4], 3);
    CHECK(w[3].x == 836 && w[3].y == 574);
    /* Off-grid places (a later Align-off file) snap to the nearest cell. */
    none(w, 2);
    w[1] = (struct desk_place){ 130, 30 };
    desk_layout_arrange(w, 2, COLS, ROWS, cell);
    CHECK_EQ(cell[1], 7);               /* (1, 0) */
    CHECK_EQ(cell[0], 0);
    /* Every icon its own cell when the screen is full. */
    none(w, 63);
    for (uint32_t i = 0; i < 63; i += 2)
        w[i] = desk_layout_cell_place(4, 3);
    desk_layout_arrange(w, 63, COLS, ROWS, cell);
    uint8_t seen[63] = { 0 };
    for (uint32_t i = 0; i < 63; i++) {
        CHECK(cell[i] < 63);
        if (cell[i] < 63) {
            CHECK_EQ(seen[cell[i]], 0);
            seen[cell[i]] = 1;
        }
    }
}

static void test_move(void)
{
    struct desk_place w[DESK_ICONS_MAX];
    uint16_t cell[DESK_ICONS_MAX], out[DESK_ICONS_MAX];
    uint8_t sel[DESK_ICONS_MAX] = { 0 };
    none(w, 6);
    desk_layout_arrange(w, 6, COLS, ROWS, cell);
    /* A group of two keeps its shape. */
    sel[1] = sel[2] = 1;
    desk_layout_move(cell, 6, sel, 1, 3, 3, COLS, ROWS, out);
    CHECK_EQ(out[1], 24);               /* (3, 3) */
    CHECK_EQ(out[2], 25);               /* (3, 4) */
    CHECK(out[0] == 0 && out[3] == 3 && out[4] == 4 && out[5] == 5);
    /* Onto the Trash's cell: the nearest free one, the cell just left. */
    sel[2] = 0;
    desk_layout_move(cell, 6, sel, 1, 0, 0, COLS, ROWS, out);
    CHECK_EQ(out[1], 1);
    CHECK_EQ(out[0], 0);
    /* At the grid's edge: the one that would fall off goes to the nearest
     * free cell: (8, 7) is off; (7, 6) at 102 x 92 beats (8, 5) at 184. */
    sel[2] = 1;
    desk_layout_move(cell, 6, sel, 1, 8, 6, COLS, ROWS, out);
    CHECK_EQ(out[1], 62);
    CHECK_EQ(out[2], 55);
    /* The other way round: held 2 at the corner, 1 just above it. */
    desk_layout_move(cell, 6, sel, 2, 8, 6, COLS, ROWS, out);
    CHECK_EQ(out[2], 62);
    CHECK_EQ(out[1], 61);
    /* The Trash moves like any icon (the owner's Q4 of 26 Dec). */
    for (uint32_t i = 0; i < 6; i++)
        sel[i] = i == 0;
    desk_layout_move(cell, 6, sel, 0, 5, 2, COLS, ROWS, out);
    CHECK_EQ(out[0], 37);
    /* The held icon not selected: nothing moves. */
    desk_layout_move(cell, 6, sel, 3, 5, 2, COLS, ROWS, out);
    for (uint32_t i = 0; i < 6; i++)
        CHECK_EQ(out[i], cell[i]);
    /* Many random moves: every icon on the grid, never two in a cell. */
    uint32_t seed = 12345u;
    uint32_t n = 40;
    none(w, n);
    desk_layout_arrange(w, n, COLS, ROWS, cell);
    for (uint32_t t = 0; t < 2000; t++) {
        for (uint32_t i = 0; i < n; i++) {
            seed = seed * 1103515245u + 12345u;
            sel[i] = (seed >> 16) % 4u == 0;
        }
        seed = seed * 1103515245u + 12345u;
        uint32_t held = (seed >> 16) % n;
        sel[held] = 1;
        seed = seed * 1103515245u + 12345u;
        int32_t tc = (int32_t)((seed >> 16) % (COLS + 4u)) - 2, tr = (int32_t)((seed >> 8) % (ROWS + 4u)) - 2;
        desk_layout_move(cell, n, sel, held, tc, tr, COLS, ROWS, out);
        uint8_t seen[63] = { 0 };
        bool ok = true;
        for (uint32_t i = 0; i < n; i++) {
            if (out[i] >= 63 || seen[out[i]] || (!sel[i] && out[i] != cell[i]))
                ok = false;
            else
                seen[out[i]] = 1;
        }
        CHECK(ok);
        if (!ok)
            break;
        for (uint32_t i = 0; i < n; i++)
            cell[i] = out[i];
    }
}

/* ---- the layout file ---- */

struct got {
    uint32_t n;
    char names[8][32];
    struct desk_place at[8];
};

static void each(void *ctx, const char *name, uint32_t len, struct desk_place p)
{
    struct got *g = ctx;
    if (g->n < 8) {
        uint32_t k = len < 31u ? len : 31u;
        for (uint32_t i = 0; i < k; i++)
            g->names[g->n][i] = name[i];
        g->names[g->n][k] = 0;
        g->at[g->n] = p;
    }
    g->n++;
}

static uint32_t slen(const char *s)
{
    uint32_t n = 0;
    while (s[n])
        n++;
    return n;
}

static bool seq(const char *a, const char *b)
{
    while (*a && *a == *b) {
        a++;
        b++;
    }
    return *a == *b;
}

static enum desk_layout_result parse(const char *s, struct got *g)
{
    static struct desk_layout_parse p;
    desk_layout_parse_init(&p);
    g->n = 0;
    desk_layout_parse_feed(&p, s, slen(s), each, g);
    return desk_layout_parse_end(&p, each, g);
}

static void test_parse_ok(void)
{
    struct got g;
    CHECK_EQ(parse("madire-desktop-layout 1\n836 574 /trash\n20 22 Projects\n122 22 a b.txt\n", &g), DESK_LAYOUT_OK);
    CHECK_EQ(g.n, 3);
    CHECK(seq(g.names[0], "/trash") && g.at[0].x == 836 && g.at[0].y == 574);
    CHECK(seq(g.names[1], "Projects") && g.at[1].x == 20 && g.at[1].y == 22);
    CHECK(seq(g.names[2], "a b.txt") && g.at[2].x == 122);
    /* The last line feed may be missing; 0 is a number; the head alone is a layout. */
    CHECK_EQ(parse("madire-desktop-layout 1\n0 0 x", &g), DESK_LAYOUT_OK);
    CHECK(g.n == 1 && g.at[0].x == 0 && seq(g.names[0], "x"));
    CHECK_EQ(parse("madire-desktop-layout 1\n", &g), DESK_LAYOUT_OK);
    CHECK_EQ(g.n, 0);
    CHECK_EQ(parse("madire-desktop-layout 1", &g), DESK_LAYOUT_OK);
    /* Names with bytes above 0x7E are allowed (shown as Files shows them). */
    CHECK_EQ(parse("madire-desktop-layout 1\n20 22 caf\xc3\xa9\n", &g), DESK_LAYOUT_OK);
    /* Places 92 dp apart across or 82 down touch, they do not overlap. */
    CHECK_EQ(parse("madire-desktop-layout 1\n20 22 a\n112 22 b\n20 104 c\n", &g), DESK_LAYOUT_OK);
    CHECK_EQ(g.n, 3);
    /* The largest number. */
    CHECK_EQ(parse("madire-desktop-layout 1\n16384 16384 z\n", &g), DESK_LAYOUT_OK);
}

static void test_parse_refused(void)
{
    struct got g;
    CHECK_EQ(parse("", &g), DESK_LAYOUT_E_HEAD);
    CHECK_EQ(parse("madire-desktop-layout\n", &g), DESK_LAYOUT_E_HEAD);
    CHECK_EQ(parse("madire-desktop-layout 1 \n", &g), DESK_LAYOUT_E_HEAD);
    CHECK_EQ(parse("madire-desktop-layout 1\r\n20 22 a\n", &g), DESK_LAYOUT_E_HEAD);
    CHECK_EQ(parse("20 22 a\n", &g), DESK_LAYOUT_E_HEAD);
    CHECK_EQ(parse("madire-desktop-layout 2\n20 22 a\n", &g), DESK_LAYOUT_E_VERSION);
    CHECK_EQ(parse("madire-desktop-layout 10\n", &g), DESK_LAYOUT_E_VERSION);
    CHECK_EQ(parse("madire-desktop-layout 0\n", &g), DESK_LAYOUT_E_VERSION);
    /* The owner's version rule (27 Dec 2026): only a different version is a
     * later one; "1" with a carriage return or a space is ours, damaged. */
    CHECK_EQ(parse("madire-desktop-layout 2\r\n20 22 a\n", &g), DESK_LAYOUT_E_VERSION);
    CHECK_EQ(parse("madire-desktop-layout 1.5\n", &g), DESK_LAYOUT_E_VERSION);
    CHECK_EQ(parse("madire-desktop-layout 2 beta\n", &g), DESK_LAYOUT_E_VERSION);
    CHECK_EQ(parse("madire-desktop-layout 1\tx\n", &g), DESK_LAYOUT_E_HEAD);
    CHECK_EQ(parse("madire-desktop-layout x\n", &g), DESK_LAYOUT_E_HEAD);
    CHECK_EQ(parse("madire-desktop-layout \n", &g), DESK_LAYOUT_E_HEAD);
    CHECK_EQ(parse("madire-desktop-layout 1\n\n", &g), DESK_LAYOUT_E_FORM);
    CHECK_EQ(parse("madire-desktop-layout 1\n01 22 a\n", &g), DESK_LAYOUT_E_FORM);
    CHECK_EQ(parse("madire-desktop-layout 1\n-1 22 a\n", &g), DESK_LAYOUT_E_FORM);
    CHECK_EQ(parse("madire-desktop-layout 1\n+1 22 a\n", &g), DESK_LAYOUT_E_FORM);
    CHECK_EQ(parse("madire-desktop-layout 1\n20  22 a\n", &g), DESK_LAYOUT_E_FORM);
    CHECK_EQ(parse("madire-desktop-layout 1\n20 22\n", &g), DESK_LAYOUT_E_FORM);
    CHECK_EQ(parse("madire-desktop-layout 1\n20 22 \n", &g), DESK_LAYOUT_E_FORM);
    CHECK_EQ(parse("madire-desktop-layout 1\n16385 22 a\n", &g), DESK_LAYOUT_E_FORM);
    CHECK_EQ(parse("madire-desktop-layout 1\n20 16385 a\n", &g), DESK_LAYOUT_E_FORM);
    CHECK_EQ(parse("madire-desktop-layout 1\n2x 22 a\n", &g), DESK_LAYOUT_E_FORM);
    CHECK_EQ(parse("madire-desktop-layout 1\n20 22 a\tb\n", &g), DESK_LAYOUT_E_CTRL);
    CHECK_EQ(parse("madire-desktop-layout 1\n20 22 a\rb\n", &g), DESK_LAYOUT_E_CTRL);
    CHECK_EQ(parse("madire-desktop-layout 1\n20 22 a\x7f\n", &g), DESK_LAYOUT_E_CTRL);
    CHECK_EQ(parse("madire-desktop-layout 1\n20 22 a/b\n", &g), DESK_LAYOUT_E_NAME);
    CHECK_EQ(parse("madire-desktop-layout 1\n20 22 /trash2\n", &g), DESK_LAYOUT_E_NAME);
    CHECK_EQ(parse("madire-desktop-layout 1\n20 22 .\n", &g), DESK_LAYOUT_E_NAME);
    CHECK_EQ(parse("madire-desktop-layout 1\n20 22 ..\n", &g), DESK_LAYOUT_E_NAME);
    CHECK_EQ(parse("madire-desktop-layout 1\n20 22 a\n300 300 a\n", &g), DESK_LAYOUT_E_DUP);
    CHECK_EQ(parse("madire-desktop-layout 1\n20 22 /trash\n300 300 /trash\n", &g), DESK_LAYOUT_E_DUP);
    CHECK_EQ(parse("madire-desktop-layout 1\n20 22 a\n111 22 b\n", &g), DESK_LAYOUT_E_OVERLAP);
    CHECK_EQ(parse("madire-desktop-layout 1\n20 22 a\n20 103 b\n", &g), DESK_LAYOUT_E_OVERLAP);
    CHECK_EQ(parse("madire-desktop-layout 1\n20 22 a\n20 22 b\n", &g), DESK_LAYOUT_E_OVERLAP);
    /* A fault after good lines: refused whole (the caller keeps nothing). */
    CHECK_EQ(parse("madire-desktop-layout 1\n20 22 a\n122 22 b\n224 22 c\x01\n", &g), DESK_LAYOUT_E_CTRL);
    CHECK_EQ(g.n, 2);                   /* given, never kept: the end said no */
    /* The size, checked before reading. */
    CHECK_EQ(desk_layout_size(DESK_LAYOUT_FILE_MAX), DESK_LAYOUT_OK);
    CHECK_EQ(desk_layout_size(DESK_LAYOUT_FILE_MAX + 1u), DESK_LAYOUT_E_BIG);
    CHECK_EQ(desk_layout_size(0), DESK_LAYOUT_OK);
    CHECK(seq(desk_layout_reason(DESK_LAYOUT_E_VERSION), "a later version"));
    CHECK(seq(desk_layout_reason(DESK_LAYOUT_E_BIG), "too big"));
    CHECK(seq(desk_layout_reason(DESK_LAYOUT_E_OVERLAP), "two icons in one place"));
}

static char big[48000];

/* n icon lines, x = 92 k, y = 0, names of `len` bytes ('a' + k % 26, then
 * the line's number), after the head; the file's length. */
static uint32_t lines(uint32_t n, uint32_t len)
{
    uint32_t k = 0;
    const char *h = "madire-desktop-layout 1\n";
    while (*h)
        big[k++] = *h++;
    for (uint32_t i = 0; i < n; i++) {
        char name[300];
        for (uint32_t j = 0; j < len; j++)
            name[j] = (char)('a' + (i + j) % 26u);
        name[0] = (char)('A' + i % 26u);
        name[1] = (char)('A' + i / 26u);
        k += desk_layout_line(big + k, sizeof(big) - k, (struct desk_place){ (int16_t)(92 * i), 0 }, name, len);
    }
    big[k] = 0;
    return k;
}

static void test_limits(void)
{
    struct got g;
    /* 129 icon lines of names of 255 bytes: accepted; 130: too many. */
    uint32_t len = lines(DESK_LAYOUT_LINES, DESK_LAYOUT_NAME_MAX);
    CHECK(len < DESK_LAYOUT_FILE_MAX);  /* the reader cannot reach the size limit (see the header) */
    CHECK_EQ(parse(big, &g), DESK_LAYOUT_OK);
    CHECK_EQ(g.n, DESK_LAYOUT_LINES);
    lines(DESK_LAYOUT_LINES + 1u, 4);
    CHECK_EQ(parse(big, &g), DESK_LAYOUT_E_MANY);
    /* A line of DESK_LAYOUT_LINE_MAX bytes is read; one more is too long. */
    char s[400];
    uint32_t k = 0;
    const char *h = "madire-desktop-layout 1\n16384 16384 ";
    while (*h)
        s[k++] = *h++;
    for (uint32_t i = 0; i < DESK_LAYOUT_NAME_MAX; i++)
        s[k++] = 'n';
    s[k] = '\n';
    s[k + 1] = 0;
    CHECK_EQ(parse(s, &g), DESK_LAYOUT_OK);
    s[k] = 'n';
    s[k + 1] = '\n';
    s[k + 2] = 0;
    CHECK_EQ(parse(s, &g), DESK_LAYOUT_E_LONG);
    /* A long first line: not a layout file. */
    for (uint32_t i = 0; i < 300; i++)
        s[i] = 'm';
    s[300] = 0;
    CHECK_EQ(parse(s, &g), DESK_LAYOUT_E_HEAD);
}

static void test_pieces(void)
{
    /* The same file fed a byte at a time and in 7-byte pieces: the same lines. */
    const char *f = "madire-desktop-layout 1\n836 574 /trash\n20 22 Projects\n122 22 a b.txt\n";
    for (uint32_t step = 1; step <= 7; step += 6) {
        static struct desk_layout_parse p;
        struct got g = { 0 };
        desk_layout_parse_init(&p);
        uint32_t n = slen(f);
        for (uint32_t i = 0; i < n; i += step)
            desk_layout_parse_feed(&p, f + i, i + step <= n ? step : n - i, each, &g);
        CHECK_EQ(desk_layout_parse_end(&p, each, &g), DESK_LAYOUT_OK);
        CHECK_EQ(g.n, 3);
        CHECK(seq(g.names[2], "a b.txt") && g.at[2].x == 122 && g.at[2].y == 22);
    }
}

static void test_writer(void)
{
    char out[300];
    CHECK_EQ(desk_layout_line(out, sizeof(out), (struct desk_place){ 836, 574 }, "/trash", 6), 15);
    out[15] = 0;
    CHECK(seq(out, "836 574 /trash\n"));
    CHECK_EQ(desk_layout_line(out, sizeof(out), (struct desk_place){ 0, 22 }, "a b", 3), 9);
    out[9] = 0;
    CHECK(seq(out, "0 22 a b\n"));
    /* Refused: no room, a control byte (the owner's Q4: never written), a
     * '/', ".", "..", no name, a place out of range. */
    CHECK_EQ(desk_layout_line(out, 8, (struct desk_place){ 0, 22 }, "a b", 3), 0);
    CHECK_EQ(desk_layout_line(out, 9, (struct desk_place){ 0, 22 }, "a b", 3), 9);
    CHECK_EQ(desk_layout_line(out, sizeof(out), (struct desk_place){ 0, 22 }, "a\nb", 3), 0);
    CHECK_EQ(desk_layout_line(out, sizeof(out), (struct desk_place){ 0, 22 }, "a/b", 3), 0);
    CHECK_EQ(desk_layout_line(out, sizeof(out), (struct desk_place){ 0, 22 }, ".", 1), 0);
    CHECK_EQ(desk_layout_line(out, sizeof(out), (struct desk_place){ 0, 22 }, "..", 2), 0);
    CHECK_EQ(desk_layout_line(out, sizeof(out), (struct desk_place){ 0, 22 }, "", 0), 0);
    CHECK_EQ(desk_layout_line(out, sizeof(out), (struct desk_place){ -1, 22 }, "a", 1), 0);
    CHECK_EQ(desk_layout_line(out, sizeof(out), (struct desk_place){ 0, 16385 }, "a", 1), 0);
    CHECK(desk_layout_name_ok("a b", 3));
    CHECK(!desk_layout_name_ok("a\x01", 2));
    CHECK(!desk_layout_name_ok("/trash", 6));   /* the Trash's name is not an item's */
    /* What the writer writes, the reader reads back. */
    struct got g;
    uint32_t len = lines(20, 9);
    CHECK(len > 0);
    CHECK_EQ(parse(big, &g), DESK_LAYOUT_OK);
    CHECK_EQ(g.n, 20);
    CHECK(g.at[3].x == 276 && g.at[3].y == 0);
}

/* D1's review fixes (the owner's decisions of 27 Dec 2026): F5, a place
 * off this screen (kept for a larger one) never takes the cell of a place
 * on it; F6, every place written snapped to its cell's top left; F3 and
 * the second review's E, a later version's file is never written over,
 * however it is refused (a damaged one of this version is); A, the
 * reader's overlap test, which the writer uses too. */
static void test_review(void)
{
    struct desk_place w[DESK_ICONS_MAX];
    uint16_t cell[DESK_ICONS_MAX];
    /* F5 at 800 x 600 (7 x 5): icon 1's place (8, 6) is off the screen
     * (clamped to (6, 4)); icon 2's is (6, 4) itself: icon 2 keeps it,
     * icon 1 the free cell nearest, (6, 3). */
    none(w, 4);
    w[1] = desk_layout_cell_place(8, 6);
    w[2] = desk_layout_cell_place(6, 4);
    desk_layout_arrange(w, 4, 7, 5, cell);
    CHECK_EQ(cell[2], 34);
    CHECK_EQ(cell[1], 33);
    CHECK_EQ(cell[0], 0);
    CHECK_EQ(cell[3], 1);
    /* Two places off the screen: in icon order among themselves. */
    w[3] = desk_layout_cell_place(7, 4);
    desk_layout_arrange(w, 4, 7, 5, cell);
    CHECK_EQ(cell[2], 34);
    CHECK_EQ(cell[1], 33);
    CHECK_EQ(cell[3], 29);              /* (6, 4) taken, (6, 3) taken: (5, 4) at 102 dp, (6, 2) at 184 */
    /* F6: the top left of the nearest cell; no place stays none. */
    struct desk_place p = desk_layout_snap_place((struct desk_place){ 130, 30 });
    CHECK(p.x == 122 && p.y == 22);
    p = desk_layout_snap_place((struct desk_place){ 836, 574 });
    CHECK(p.x == 836 && p.y == 574);
    p = desk_layout_snap_place((struct desk_place){ 0, 0 });
    CHECK(p.x == 20 && p.y == 22);
    p = desk_layout_snap_place((struct desk_place){ -1, 5 });
    CHECK(p.x == -1 && p.y == 5);
    p = desk_layout_snap_place((struct desk_place){ 16384, 16384 });  /* the last column; the row clamped */
    CHECK(p.x == 16340 && p.y == 16384);
    struct desk_place q = desk_layout_snap_place(p);
    CHECK(q.x == p.x && q.y == p.y);
    char out[32];
    CHECK_EQ(desk_layout_line(out, sizeof(out), p, "a", 1), 14);
    /* F3 and E: a later version's file is kept however it is refused; a
     * damaged file of this version, or no layout file, is replaced. */
    CHECK(!desk_layout_may_save(DESK_LAYOUT_E_VERSION, false));
    CHECK(!desk_layout_may_save(DESK_LAYOUT_E_VERSION, true));
    CHECK(desk_layout_may_save(DESK_LAYOUT_OK, false));
    CHECK(desk_layout_may_save(DESK_LAYOUT_E_HEAD, false));
    CHECK(desk_layout_may_save(DESK_LAYOUT_E_FORM, false));
    CHECK(desk_layout_may_save(DESK_LAYOUT_E_BIG, false));
    CHECK(desk_layout_may_save(DESK_LAYOUT_E_OVERLAP, false));
    CHECK(!desk_layout_may_save(DESK_LAYOUT_E_BIG, true));
    CHECK(!desk_layout_may_save(DESK_LAYOUT_E_HEAD, true));
    CHECK(!desk_layout_may_save(DESK_LAYOUT_E_FORM, true));
    /* E: a later version by its first bytes. */
    const char *v1 = "madire-desktop-layout 1\n20 22 a\n";
    CHECK(!desk_layout_is_later(v1, 32));
    CHECK(!desk_layout_is_later("madire-desktop-layout 1", 23));            /* the line alone */
    CHECK(desk_layout_is_later("madire-desktop-layout 2\nx", 25));
    CHECK(desk_layout_is_later("madire-desktop-layout 10\n", 25));          /* not "1" followed by more */
    CHECK(desk_layout_is_later("madire-desktop-layout 1.5\n", 26));
    CHECK(desk_layout_is_later("madire-desktop-layout 2xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx", 54));    /* a long first line */
    CHECK(!desk_layout_is_later("madire-desktop-layout xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx", 54));   /* no version */
    CHECK(!desk_layout_is_later("madire-desktop-layout ", 22));
    /* The owner's version rule: "1" with a carriage return or a space is
     * this version's line (damaged, replaced); "2" with one is later. */
    CHECK(!desk_layout_is_later("madire-desktop-layout 1\r\n", 25));
    CHECK(!desk_layout_is_later("madire-desktop-layout 1 \n", 25));
    CHECK(!desk_layout_is_later("madire-desktop-layout 1", 23));
    CHECK(desk_layout_is_later("madire-desktop-layout 2\r\n", 25));
    CHECK(desk_layout_is_later("madire-desktop-layout 01\n", 25));          /* kept: the safe side */
    CHECK(desk_layout_is_later("madire-desktop-layout 2", 23));             /* the chunk ends there */
    CHECK(!desk_layout_is_later("madire-desktop-layou", 20));
    CHECK(!desk_layout_is_later("something else\n", 15));
    CHECK(!desk_layout_is_later("", 0));
    /* A: the reader's overlap test, the writer's too. */
    CHECK(desk_layout_overlap((struct desk_place){ 20, 22 }, (struct desk_place){ 20, 22 }));
    CHECK(desk_layout_overlap((struct desk_place){ 20, 22 }, (struct desk_place){ 111, 103 }));    /* 91 and 81 apart */
    CHECK(!desk_layout_overlap((struct desk_place){ 20, 22 }, (struct desk_place){ 112, 22 }));    /* 92 apart */
    CHECK(!desk_layout_overlap((struct desk_place){ 20, 22 }, (struct desk_place){ 20, 104 }));    /* 82 apart */
    CHECK(desk_layout_overlap((struct desk_place){ 112, 104 }, (struct desk_place){ 21, 23 }));
}

int main(void)
{
    printf("test_desk_layout\n");
    RUN(test_places);
    RUN(test_arrange);
    RUN(test_move);
    RUN(test_parse_ok);
    RUN(test_parse_refused);
    RUN(test_limits);
    RUN(test_pieces);
    RUN(test_writer);
    RUN(test_review);
    return unit_report("test_desk_layout");
}
