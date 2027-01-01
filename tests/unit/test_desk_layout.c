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
#include "kernel/display/ui_deskicons.c"
#include "kernel/display/ui_desklayout.c"

/* 1024 x 768 at 100 %: 9 x 7 cells (ui_deskicons.c); 800 x 600: 7 x 5. */
#define COLS 9u
#define ROWS 7u

/* ---- 1.6a D2: the sizes, Align off, Auto arrange, Sort by, version 2 ---- */

#define PL(x, y) ((struct desk_place){ (int16_t)(x), (int16_t)(y) })
#define AT(p, X, Y) CHECK((p).x == (X) && (p).y == (Y))

static void test_d2_sizes(void)
{
    /* The cells of each size (the owner's Q3): steps 125 x 112, 102 x 92, 84 x 76. */
    AT(desk_layout_cell_place(DESK_SIZE_LARGE, 2, 1), 270, 134);
    AT(desk_layout_cell_place(DESK_SIZE_MEDIUM, 2, 1), 224, 114);
    AT(desk_layout_cell_place(DESK_SIZE_SMALL, 2, 1), 188, 98);
    /* A place on a grid keeps its cell in every size; between two cells the
     * rest of the way is scaled; none stays none. */
    for (uint32_t from = 0; from < DESK_SIZES; from++)
        for (uint32_t to = 0; to < DESK_SIZES; to++)
            for (uint32_t c = 0; c < 12; c++) {
                struct desk_place want = desk_layout_cell_place(to, c, c / 2u);
                struct desk_place got = desk_layout_convert(desk_layout_cell_place(from, c, c / 2u), from, to);
                CHECK(got.x == want.x && got.y == want.y);
            }
    AT(desk_layout_convert(PL(20 + 102 + 51, 22 + 46), DESK_SIZE_MEDIUM, DESK_SIZE_LARGE), 20 + 125 + 63, 22 + 56);
    AT(desk_layout_convert(PL(5, 7), DESK_SIZE_MEDIUM, DESK_SIZE_SMALL), 5, 7);     /* in the margin */
    AT(desk_layout_convert(PL(-1, -1), DESK_SIZE_MEDIUM, DESK_SIZE_SMALL), -1, -1);
    /* Larger and back: exactly the place it was. */
    for (int x = 0; x < 1000; x++) {
        struct desk_place p = desk_layout_convert(PL(x, x / 2), DESK_SIZE_MEDIUM, DESK_SIZE_LARGE);
        p = desk_layout_convert(p, DESK_SIZE_LARGE, DESK_SIZE_MEDIUM);
        CHECK(p.x == x && p.y == x / 2);
    }
    CHECK(!desk_layout_overlap(DESK_SIZE_SMALL, PL(20, 22), PL(94, 22)));
    CHECK(desk_layout_overlap(DESK_SIZE_SMALL, PL(20, 22), PL(93, 87)));
    CHECK(desk_layout_overlap(DESK_SIZE_LARGE, PL(20, 22), PL(134, 123)));
    CHECK(!desk_layout_overlap(DESK_SIZE_LARGE, PL(20, 22), PL(20, 124)));
}

/* No two of the n icons overlap, all lie on the area. */
static bool apart(uint32_t z, const struct desk_place *at, uint32_t n, int32_t mx, int32_t my)
{
    for (uint32_t i = 0; i < n; i++) {
        if (at[i].x < 0 || at[i].y < 0 || at[i].x > mx || at[i].y > my)
            return false;
        for (uint32_t j = 0; j < i; j++)
            if (desk_layout_overlap(z, at[i], at[j]))
                return false;
    }
    return true;
}

static uint32_t d2_seed = 99u;
static uint32_t rnd(uint32_t n)
{
    d2_seed = d2_seed * 1103515245u + 12345u;
    return (d2_seed >> 16) % n;
}

static void test_d2_free(void)
{
    struct desk_place w[DESK_ICONS_MAX], at[DESK_ICONS_MAX], out[DESK_ICONS_MAX];
    uint8_t sel[DESK_ICONS_MAX] = { 0 };
    int32_t mx = 1024 - 92, my = 720 - 82;
    /* A place that overlaps none stays exactly. */
    w[0] = PL(37, 41);
    w[1] = PL(37 + 92, 41);             /* touching: allowed */
    w[2] = PL(500, 333);
    desk_layout_free(DESK_SIZE_MEDIUM, w, 3, mx, my, COLS, ROWS, at);
    for (uint32_t i = 0; i < 3; i++)
        AT(at[i], w[i].x, w[i].y);
    /* One that overlaps goes beside the icon in its way (30 dp right of
     * it: 62 more is the nearest edge); the icon there stays. */
    w[1] = PL(67, 41);
    desk_layout_free(DESK_SIZE_MEDIUM, w, 3, mx, my, COLS, ROWS, at);
    AT(at[0], 37, 41);
    AT(at[1], 37 + 92, 41);
    /* Off the area: to its edge; its place on the area goes first. */
    w[0] = PL(3000, 300);
    w[1] = PL(mx, 300);
    desk_layout_free(DESK_SIZE_MEDIUM, w, 3, mx, my, COLS, ROWS, at);
    AT(at[1], mx, 300);
    AT(at[0], mx, 300 - 82);            /* above: 82 dp (left: 92) */
    /* No place: the first grid cell that touches no icon ((20, 22) is
     * touched by the icon at (37, 41), so is (122, 22)'s left part). */
    w[0] = PL(37, 41);
    w[1] = PL(-1, -1);
    desk_layout_free(DESK_SIZE_MEDIUM, w, 3, mx, my, COLS, ROWS, at);
    AT(at[1], 20, 22 + 2 * 92);
    /* A move: exactly there; the group keeps its shape; onto another icon:
     * beside it; past the edge: at the edge. */
    w[0] = PL(20, 22);
    w[1] = PL(20, 114);
    w[2] = PL(400, 300);
    sel[0] = 1;
    CHECK(desk_layout_free_move(DESK_SIZE_MEDIUM, w, 3, sel, 0, 611, 77, mx, my, COLS, ROWS, out));
    AT(out[0], 611, 77);
    AT(out[1], 20, 114);
    sel[1] = 1;
    CHECK(desk_layout_free_move(DESK_SIZE_MEDIUM, w, 3, sel, 1, 611, 277, mx, my, COLS, ROWS, out));
    AT(out[1], 611, 277);
    AT(out[0], 611, 185);
    AT(out[2], 400, 300);
    sel[1] = 0;
    CHECK(desk_layout_free_move(DESK_SIZE_MEDIUM, w, 3, sel, 0, 410, 310, mx, my, COLS, ROWS, out));
    AT(out[0], 410, 300 + 82);          /* below: 72 dp away; the sides 82, above 92 */
    CHECK(desk_layout_free_move(DESK_SIZE_MEDIUM, w, 3, sel, 0, 5000, -50, mx, my, COLS, ROWS, out));
    AT(out[0], mx, 0);
    CHECK(!desk_layout_free_move(DESK_SIZE_MEDIUM, w, 3, sel, 2, 0, 0, mx, my, COLS, ROWS, out));   /* not selected */
    /* No spot beside any icon (the top row full, the column below the drop
     * taken): the nearest free grid cell, (224, 114). */
    static const struct desk_place full[5] = { { 100, 22 }, { 0, 22 }, { 200, 22 }, { 300, 22 }, { 100, 104 } };
    struct desk_place g = desk_layout_spot(DESK_SIZE_MEDIUM, full, 5, (struct desk_place){ 100, 22 },
                                           (struct desk_place){ 390, 150 }, 4, 2);
    CHECK_EQ(g.x, 224);
    CHECK_EQ(g.y, 114);
    AT(out[0], 20, 22);
    /* D2's review (MEDIUM 2): 12 icons spread so that each of the 7 x 5
     * grid cells of 800 x 600 touches one: a new icon (no place) goes
     * between them, and none of the others moves. */
    for (uint32_t i = 0; i < 12; i++)
        w[i] = PL(71 + 204 * (int32_t)(i / 3u), 68 + 184 * (int32_t)(i % 3u));
    w[12] = PL(-1, -1);
    CHECK(desk_layout_free(DESK_SIZE_MEDIUM, w, 13, 800 - 92, 528 - 82, 7, 5, at));
    for (uint32_t i = 0; i < 12; i++)
        AT(at[i], w[i].x, w[i].y);
    CHECK(at[12].x >= 0 && at[12].x <= 800 - 92 && at[12].y >= 0 && at[12].y <= 528 - 82);
    for (uint32_t i = 0; i < 12; i++)
        CHECK(!desk_layout_overlap(DESK_SIZE_MEDIUM, at[i], at[12]));
    /* The only free spot not beside the first cell nor a grid cell (an area
     * of exactly 3 x 3 cells, the last one free): found. */
    for (uint32_t i = 0; i < 8; i++)
        w[i] = PL(92 * (int32_t)(i % 3u), 82 * (int32_t)(i / 3u));
    w[8] = PL(-1, -1);
    CHECK(desk_layout_free(DESK_SIZE_MEDIUM, w, 9, 184, 164, 2, 2, at));
    AT(at[8], 184, 164);
    /* No gap wide enough at all: false, both shown on the grid. */
    w[0] = PL(70, 11);
    w[1] = PL(-1, -1);
    CHECK(!desk_layout_free(DESK_SIZE_MEDIUM, w, 2, 130, 22, 2, 1, at));
    AT(at[0], 20, 22);
    AT(at[1], 122, 22);
    /* Random places and moves, every size: on the area, never two overlapping. */
    static const uint32_t gc[DESK_SIZES] = { 9, 7, 11 }, gr[DESK_SIZES] = { 7, 6, 9 };
    for (uint32_t t = 0; t < 600; t++) {
        uint32_t z = t % DESK_SIZES, n = 2u + rnd(gc[z] * gr[z] - 1u);
        const struct desk_size_def *d = desk_size_def(z);
        int32_t ax = 1024 - d->cell_w, ay = 720 - d->cell_h;
        for (uint32_t i = 0; i < n; i++) {
            w[i] = rnd(4) ? PL(rnd(1100), rnd(800)) : PL(-1, -1);
            sel[i] = rnd(3) == 0;
        }
        desk_layout_free(z, w, n, ax, ay, gc[z], gr[z], at);
        bool ok = apart(z, at, n, ax, ay);
        uint32_t held = rnd(n);
        sel[held] = 1;
        bool moved = desk_layout_free_move(z, at, n, sel, held, (int32_t)rnd(1100) - 50, (int32_t)rnd(800) - 50, ax, ay,
                                           gc[z], gr[z], out);
        ok = ok && apart(z, out, n, ax, ay);
        for (uint32_t i = 0; i < n; i++)
            if ((!sel[i] || !moved) && (out[i].x != at[i].x || out[i].y != at[i].y))
                ok = false;
        CHECK(ok);
        if (!ok)
            break;
    }
}

static void test_d2_auto(void)
{
    struct desk_place w[6] = { PL(836, 574), PL(20, 114), PL(-1, -1), PL(25, 20), PL(224, 22), PL(-1, -1) };
    uint16_t cell[DESK_ICONS_MAX], out[DESK_ICONS_MAX];
    uint8_t sel[DESK_ICONS_MAX] = { 0 };
    /* The places' order (3, 1, 4, 0), then those with none. */
    desk_layout_auto(DESK_SIZE_MEDIUM, w, 6, COLS, ROWS, cell);
    static const uint16_t e[6] = { 3, 1, 4, 0, 2, 5 };
    for (uint32_t i = 0; i < 6; i++)
        CHECK_EQ(cell[i], e[i]);
    /* Icon 3 (cell 0) dropped on cell 2: there, 1 and 4 close up. */
    sel[3] = 1;
    desk_layout_auto_move(cell, 6, sel, 3, 0, 2, COLS, ROWS, out);
    static const uint16_t f[6] = { 3, 0, 4, 2, 1, 5 };
    for (uint32_t i = 0; i < 6; i++)
        CHECK_EQ(out[i], f[i]);
    /* Past the last icon: last. */
    desk_layout_auto_move(cell, 6, sel, 3, 8, 6, COLS, ROWS, out);
    CHECK_EQ(out[3], 5);
    CHECK_EQ(out[1], 0);
    /* Two of them, in their order, the held one on the target. */
    sel[2] = 1;
    desk_layout_auto_move(cell, 6, sel, 2, 0, 2, COLS, ROWS, out);
    CHECK_EQ(out[3], 1);
    CHECK_EQ(out[2], 2);
    /* Never two in a cell, no hole. */
    for (uint32_t t = 0; t < 300; t++) {
        uint32_t n = 1u + rnd(63), seen = 0;
        struct desk_place r[64];
        for (uint32_t i = 0; i < n; i++) {
            r[i] = rnd(5) ? PL(rnd(1100), rnd(800)) : PL(-1, -1);
            sel[i] = rnd(3) == 0;
        }
        desk_layout_auto(DESK_SIZE_MEDIUM, r, n, COLS, ROWS, cell);
        uint32_t held = rnd(n);
        sel[held] = 1;
        desk_layout_auto_move(cell, n, sel, held, (int32_t)rnd(12) - 1, (int32_t)rnd(9) - 1, COLS, ROWS, out);
        uint64_t a = 0, b = 0;
        for (uint32_t i = 0; i < n; i++) {
            a |= 1ull << (cell[i] % 64u);
            b |= 1ull << (out[i] % 64u);
            seen += cell[i] < n && out[i] < n;
        }
        uint64_t all = (1ull << n) - 1u;
        CHECK(a == all && b == all && seen == n);
    }
}

static const struct {
    const char *name;
    bool folder;
    uint64_t size;
    int64_t mtime;
} d2_items[] = {
    { "alpha", true, 0, 50 }, { "Beta", true, 0, 90 },          /* Files' order: folders, then files, by name */
    { "a.txt", false, 10, 20 }, { "b.PNG", false, 300, 80 }, { "c.png", false, 300, 10 }, { "d", false, 5, 70 },
    { "e.TXT", false, 7, 60 },
};

static void d2_item(void *ctx, uint32_t i, struct desk_sort_item *it)
{
    (void)ctx;
    it->name = d2_items[i - 1u].name;
    it->len = 0;
    while (it->name[it->len])
        it->len++;
    it->folder = d2_items[i - 1u].folder;
    it->size = d2_items[i - 1u].size;
    it->mtime = d2_items[i - 1u].mtime;
}

static void d2_sorted(enum desk_sort by, const char *want)
{
    uint8_t order[DESK_ICONS_MAX];
    char got[9];
    desk_layout_sort(by, 8, d2_item, 0, order);
    for (uint32_t k = 0; k < 8; k++)
        got[k] = (char)('0' + order[k]);
    got[8] = 0;
    uint32_t k = 0;
    while (k < 8 && got[k] == want[k])
        k++;
    if (k < 8)
        printf("  sort %d: got %s, want %s\n", (int)by, got, want);
    CHECK_EQ(k, 8);
}

static void test_d2_sort(void)
{
    d2_sorted(DESK_SORT_NAME, "01234567");
    d2_sorted(DESK_SORT_SIZE, "01245376");      /* folders by name; the largest first, equal ones by name */
    d2_sorted(DESK_SORT_TYPE, "01264537");      /* no ending, png, txt */
    d2_sorted(DESK_SORT_DATE, "02146735");      /* the newest first, folders before files */
}

static enum desk_layout_result d2_parse(const char *s, struct desk_layout_parse *p)
{
    uint32_t n = 0;
    while (s[n])
        n++;
    desk_layout_parse_init(p);
    desk_layout_parse_feed(p, s, n, 0, 0);
    return desk_layout_parse_end(p, 0, 0);
}

#define H2 "madire-desktop-layout 2\n"
static void test_d2_file(void)
{
    static struct desk_layout_parse p;
    char out[64];
    /* Every setting written and read back. */
    for (uint32_t k = 0; k < 24; k++) {
        struct desk_settings s = { (uint8_t)(k / 8u), (k & 1u) != 0, (k & 2u) != 0, (k & 4u) != 0 };
        char f[128] = H2;
        uint32_t n = desk_layout_settings_line(f + 24, 64, &s);
        CHECK(n > 0);
        f[24 + n] = 0;
        CHECK_EQ(d2_parse(f, &p), DESK_LAYOUT_OK);
        CHECK(p.version == 2 && p.set.size == s.size && p.set.automatic == s.automatic && p.set.align == s.align &&
              p.set.show == s.show && p.lines == 0);
    }
    struct desk_settings d;
    desk_settings_default(&d);
    CHECK_EQ(desk_layout_settings_line(out, sizeof(out), &d), 34);
    out[34] = 0;
    const char *want = "size=medium auto=0 align=1 show=1\n";
    uint32_t same = 0;
    while (want[same] && out[same] == want[same])
        same++;
    CHECK_EQ(same, 34);
    CHECK_EQ(desk_layout_settings_line(out, 33, &d), 0);        /* no room */
    d.size = 3;
    CHECK_EQ(desk_layout_settings_line(out, sizeof(out), &d), 0);
    /* Version 1: the defaults. */
    CHECK_EQ(d2_parse("madire-desktop-layout 1\n20 22 a\n", &p), DESK_LAYOUT_OK);
    CHECK(p.version == 1 && p.set.size == DESK_SIZE_MEDIUM && !p.set.automatic && p.set.align && p.set.show);
    /* The settings line exactly as written, or the whole file refused. */
    static const char *const bad[] = {
        H2, "madire-desktop-layout 2", H2 "20 22 a\n", H2 "\n", H2 "size=huge auto=0 align=1 show=1\n",
        H2 "size=large auto=2 align=1 show=1\n", H2 "size=large auto=0 align=1\n",
        H2 "size=large auto=0 align=1 show=1 \n", H2 "size=large  auto=0 align=1 show=1\n",
        H2 "auto=0 size=large align=1 show=1\n", H2 "size=large auto=0 align=1 show=\n",
        H2 "size=large auto=0 align=1 show=1\r\n",
    };
    for (uint32_t i = 0; i < sizeof(bad) / sizeof(bad[0]); i++)
        CHECK_EQ(d2_parse(bad[i], &p), DESK_LAYOUT_E_FORM);
    /* The overlap test is the file's size's. */
    CHECK_EQ(d2_parse(H2 "size=small auto=0 align=0 show=1\n20 22 a\n94 22 b\n", &p), DESK_LAYOUT_OK);
    CHECK_EQ(d2_parse(H2 "size=medium auto=0 align=0 show=1\n20 22 a\n94 22 b\n", &p), DESK_LAYOUT_E_OVERLAP);
    CHECK_EQ(d2_parse(H2 "size=large auto=0 align=0 show=1\n20 22 a\n134 22 b\n", &p), DESK_LAYOUT_E_OVERLAP);
}

/* The D1 cases below are Medium's (unchanged). */
#define desk_layout_cell_place(...) desk_layout_cell_place(DESK_SIZE_MEDIUM, __VA_ARGS__)
#define desk_layout_snap(...)       desk_layout_snap(DESK_SIZE_MEDIUM, __VA_ARGS__)
#define desk_layout_snap_place(...) desk_layout_snap_place(DESK_SIZE_MEDIUM, __VA_ARGS__)
#define desk_layout_arrange(...)    desk_layout_arrange(DESK_SIZE_MEDIUM, __VA_ARGS__)
#define desk_layout_move(...)       desk_layout_move(DESK_SIZE_MEDIUM, __VA_ARGS__)
#define desk_layout_overlap(...)    desk_layout_overlap(DESK_SIZE_MEDIUM, __VA_ARGS__)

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
    CHECK_EQ(parse("madire-desktop-layout 3\n20 22 a\n", &g), DESK_LAYOUT_E_VERSION);  /* 1.6a D2: 3 (was 2) */
    CHECK_EQ(parse("madire-desktop-layout 10\n", &g), DESK_LAYOUT_E_VERSION);
    CHECK_EQ(parse("madire-desktop-layout 0\n", &g), DESK_LAYOUT_E_VERSION);
    /* The owner's version rule (27 Dec 2026): only a different version is a
     * later one; "1" with a carriage return or a space is ours, damaged. */
    CHECK_EQ(parse("madire-desktop-layout 3\r\n20 22 a\n", &g), DESK_LAYOUT_E_VERSION);
    CHECK_EQ(parse("madire-desktop-layout 1.5\n", &g), DESK_LAYOUT_E_VERSION);
    CHECK_EQ(parse("madire-desktop-layout 3 beta\n", &g), DESK_LAYOUT_E_VERSION);
    CHECK_EQ(parse("madire-desktop-layout 2\r\n20 22 a\n", &g), DESK_LAYOUT_E_HEAD);    /* 1.6a D2: ours, damaged */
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
    CHECK(!desk_layout_may_save(DESK_LAYOUT_E_BIG, false));         /* 1.6a S4c-2 (R-26): too big to copy, so kept */
    CHECK(desk_layout_may_save(DESK_LAYOUT_E_OVERLAP, false));
    CHECK(!desk_layout_may_save(DESK_LAYOUT_E_BIG, true));
    CHECK(!desk_layout_may_save(DESK_LAYOUT_E_HEAD, true));
    CHECK(!desk_layout_may_save(DESK_LAYOUT_E_FORM, true));
    /* E: a later version by its first bytes. */
    const char *v1 = "madire-desktop-layout 1\n20 22 a\n";
    CHECK(!desk_layout_is_later(v1, 32));
    CHECK(!desk_layout_is_later("madire-desktop-layout 1", 23));            /* the line alone */
    CHECK(desk_layout_is_later("madire-desktop-layout 3\nx", 25));          /* 1.6a D2: 3 (was 2) */
    CHECK(!desk_layout_is_later("madire-desktop-layout 2\nx", 25));
    CHECK(desk_layout_is_later("madire-desktop-layout 10\n", 25));          /* not "1" followed by more */
    CHECK(desk_layout_is_later("madire-desktop-layout 1.5\n", 26));
    CHECK(desk_layout_is_later("madire-desktop-layout 2xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx", 54));    /* a long first line */
    CHECK(!desk_layout_is_later("madire-desktop-layout xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx", 54));   /* no version */
    CHECK(!desk_layout_is_later("madire-desktop-layout ", 22));
    /* The owner's version rule: "1" with a carriage return or a space is
     * this version's line (damaged, replaced); "3" with one is later (1.6a
     * D2: "2" too is ours). */
    CHECK(!desk_layout_is_later("madire-desktop-layout 1\r\n", 25));
    CHECK(!desk_layout_is_later("madire-desktop-layout 1 \n", 25));
    CHECK(!desk_layout_is_later("madire-desktop-layout 1", 23));
    CHECK(desk_layout_is_later("madire-desktop-layout 3\r\n", 25));
    CHECK(!desk_layout_is_later("madire-desktop-layout 2\r\n", 25));
    CHECK(desk_layout_is_later("madire-desktop-layout 01\n", 25));          /* kept: the safe side */
    CHECK(desk_layout_is_later("madire-desktop-layout 3", 23));             /* the chunk ends there */
    CHECK(!desk_layout_is_later("madire-desktop-layout 2", 23));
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
    RUN(test_d2_sizes);                 /* 1.6a D2 */
    RUN(test_d2_free);
    RUN(test_d2_auto);
    RUN(test_d2_sort);
    RUN(test_d2_file);
    return unit_report("test_desk_layout");
}
