/* Unit tests for kernel/display/ui_appgrid.c (1.6a R4-3, the App grid; the
 * R4-3 pre-code report's sections 3 and 7, the owner's decisions on it,
 * 26 Dec 2026): its layout at 800x600 (5 x 3) and in the larger modes
 * (6 x 4), centred; pages with a long list (24 a page; 15 at 800x600);
 * the search (word starts, case, the whole query, app names only, page 0
 * while searching); hit-testing (an item, the field, empty space, a page
 * dot); the keyboard's moves (wrapping, rows, the field); search off (no
 * field, Up stays); the picture (the backdrop dimmed toward bg.deep at
 * 141/256 over the frosted copy or the pixels below, the field's edges,
 * the tiles, the selection's plate and ring, the label, "No apps match",
 * the page dots). The routing (the button, Esc, the empty click, the
 * keys) is test_ui_menus.c's (test_r4_3_grid, test_r4_3_grid_keys). */
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include "tests/unit/unit.h"
#include "kernel/display/ui_theme.c"
#include "kernel/display/ui_rect.c"
#include "kernel/display/ui_draw.c"
#include "kernel/display/ui_font_aa.c"
#include "kernel/display/ui_fx.c"
#include "kernel/display/icons.c"
#include "kernel/display/ui_icon.c"
#include "kernel/display/cicons.c"
#include "kernel/display/ui_cicon.c"
#include "kernel/display/ui_widget.c"
#include "kernel/display/ui_window.c"
#include "kernel/display/ui_menu.c"
#include "kernel/display/ui_appgrid.c"

static uint8_t font_bits[2][256 * 16];
static struct font font_store[2];

static struct ui_fonts fonts_4(void)
{
    for (int b = 0; b < 2; b++) {
        struct font *f = &font_store[b];
        if (!f->bits) {
            for (uint32_t k = 0; k < 256u * 16; k++)
                font_bits[b][k] = (uint8_t)((k * (37u + 6u * b) + (k >> 3)) & (b ? 0xB5u : 0xA5u));
            *f = (struct font){ 8, 16, 1, font_bits[b] };
        }
    }
    return (struct ui_fonts){ &font_store[0], &font_store[1], 0, 0, 0 };
}

static bool same_rect(struct rect a, int32_t x, int32_t y, int32_t w, int32_t h)
{
    return a.x == x && a.y == y && a.w == w && a.h == h;
}

static struct surface screen(uint32_t w, uint32_t h, uint32_t rgb)
{
    struct surface s;
    uint8_t *px = calloc((size_t)w * h, 4);
    surface_init(&s, px, w, h, w * 4, 4);
    struct ui_canvas c;
    ui_canvas_init(&c, &s);
    ui_fill(&c, (struct rect){ 0, 0, (int32_t)w, (int32_t)h }, rgb);
    return s;
}

static int count_in(const struct surface *u, struct rect r, uint32_t rgb)
{
    int n = 0;
    for (int32_t y = r.y; y < r.y + r.h; y++)
        for (int32_t x = r.x; x < r.x + r.w; x++)
            n += surface_get(u, (uint32_t)x, (uint32_t)y) == rgb;
    return n;
}

/* The layout (by hand: cols = (width dp - 128) / 128, at most 6; rows =
 * (work dp - 144) / 124, at most 4): 800x600 (work 528) 672 / 128 = 5,
 * 384 / 124 = 3, the grid 640 wide at x 80; 1024x768 (work 696) 896 / 128
 * = 7 -> 6, 552 / 124 = 4, 768 wide at 128; 1280x800 (work 728) 6 x 4 at
 * 256; 1920x1080 at 150 % (work 972 = 648 dp) 6 x 4, cells 192 x 186 at
 * (384, 180); 2560x1440 at 200 % (work 1296 = 648 dp) 6 x 4, cells 256 x
 * 248 at (512, 240). The field 360 x 40 dp centred, 48 dp down. */
static void test_layout(void)
{
    static const struct { int32_t w, h, bar; uint32_t s; int cols, rows; int32_t ax, ay, cw, ch; } m[5] = {
        { 800, 600, 528, 4, 5, 3, 80, 120, 128, 124 },
        { 1024, 768, 696, 4, 6, 4, 128, 120, 128, 124 },
        { 1280, 800, 728, 4, 6, 4, 256, 120, 128, 124 },
        { 1920, 1080, 972, 6, 6, 4, 384, 180, 192, 186 },
        { 2560, 1440, 1296, 8, 6, 4, 512, 240, 256, 248 },
    };
    for (int i = 0; i < 5; i++) {
        struct ui_appgrid g;
        ui_appgrid_init(&g, m[i].s, m[i].w, m[i].h, m[i].bar, UI_MENU_APPS, "");
        CHECK_EQ(ui_appgrid_cols(&g), m[i].cols);
        CHECK_EQ(ui_appgrid_rows(&g), m[i].rows);
        CHECK_EQ(ui_appgrid_per_page(&g), m[i].cols * m[i].rows);
        CHECK(same_rect(ui_appgrid_area(&g), m[i].ax, m[i].ay, m[i].cols * m[i].cw, m[i].rows * m[i].ch));
        CHECK_EQ(ui_appgrid_area(&g).x * 2 + ui_appgrid_area(&g).w, m[i].w);     /* centred */
        CHECK(same_rect(ui_appgrid_cell(&g, 0), m[i].ax, m[i].ay, m[i].cw, m[i].ch));
        CHECK(same_rect(ui_appgrid_cell(&g, 2), m[i].ax + 2 * m[i].cw, m[i].ay, m[i].cw, m[i].ch));
        int32_t fw = ui_px(360, m[i].s);
        CHECK(same_rect(ui_appgrid_field(&g), (m[i].w - fw) / 2, ui_px(48, m[i].s), fw, ui_px(40, m[i].s)));
        CHECK_EQ(ui_appgrid_pages(&g), 1);
        CHECK(ui_rect_empty(ui_appgrid_dot_cell(&g, 0)));     /* one page: no dots */
        CHECK_EQ(ui_appgrid_dot_at(&g, m[i].w / 2, m[i].ay + m[i].rows * m[i].ch + 4), -1);
    }
    /* the row and column limits: a narrow, short screen keeps 1 x 1 */
    struct ui_appgrid g;
    ui_appgrid_init(&g, 4, 200, 200, 150, UI_MENU_APPS, 0);
    CHECK(ui_appgrid_cols(&g) == 1 && ui_appgrid_rows(&g) == 1);
    CHECK(ui_rect_empty(ui_appgrid_field(&g)));          /* search off: no field */
    ui_appgrid_init(&g, 4, 1024, 768, 696, -5, 0);
    CHECK_EQ(g.n, 0);
    ui_appgrid_init(&g, 4, 1024, 768, 696, 999, 0);
    CHECK_EQ(g.n, UI_AGRID_ITEMS_MAX);
}

/* Pages with a long list: 30 items at 1024x768 (24 a page) are 2 pages,
 * item 23 on page 0, 24 on page 1 (its cell the grid's first when page 1
 * is shown, none on page 0); at 800x600 (15 a page) 30 are 2 pages, 31
 * are 3; turning clamps; the dots: 16 dp cells centred under the grid. */
static void test_pages(void)
{
    struct ui_appgrid g;
    ui_appgrid_init(&g, 4, 1024, 768, 696, 30, "");
    CHECK_EQ(ui_appgrid_pages(&g), 2);
    CHECK(ui_appgrid_page_of(&g, 23) == 0 && ui_appgrid_page_of(&g, 24) == 1 && ui_appgrid_page_of(&g, 30) == -1);
    CHECK(ui_rect_empty(ui_appgrid_cell(&g, 24)));
    CHECK(same_rect(ui_appgrid_cell(&g, 23), 128 + 5 * 128, 120 + 3 * 124, 128, 124));
    CHECK(same_rect(ui_appgrid_dot_cell(&g, 0), 496, 616, 16, 24));
    CHECK(same_rect(ui_appgrid_dot_cell(&g, 1), 512, 616, 16, 24));
    CHECK(ui_rect_empty(ui_appgrid_dot_cell(&g, 2)));
    CHECK(ui_appgrid_dot_at(&g, 515, 620) == 1 && ui_appgrid_dot_at(&g, 495, 620) == -1);
    CHECK(ui_appgrid_turn(&g, 1) && g.page == 1);
    CHECK(same_rect(ui_appgrid_cell(&g, 24), 128, 120, 128, 124) && ui_rect_empty(ui_appgrid_cell(&g, 0)));
    CHECK_EQ(ui_appgrid_at(&g, 130, 125), 24);
    CHECK(!ui_appgrid_turn(&g, 5) && g.page == 1);       /* clamped to the last */
    CHECK(ui_appgrid_turn(&g, -3) && g.page == 0);
    ui_appgrid_init(&g, 4, 800, 600, 528, 30, "");
    CHECK_EQ(ui_appgrid_pages(&g), 2);
    ui_appgrid_init(&g, 4, 800, 600, 528, 31, "");
    CHECK_EQ(ui_appgrid_pages(&g), 3);
    CHECK(ui_appgrid_page_of(&g, 14) == 0 && ui_appgrid_page_of(&g, 15) == 1 && ui_appgrid_page_of(&g, 30) == 2);
}

/* The search (as the M panel's): word starts, ignoring case, the whole
 * query; app names only (items past the apps never match); while searching
 * the matches in order on page 0; with none, nothing shown. */
static void test_search(void)
{
    struct ui_appgrid g;
    ui_appgrid_init(&g, 4, 1024, 768, 696, 30, "");
    CHECK(!ui_appgrid_searching(&g) && ui_appgrid_shown(&g) == 30 && ui_appgrid_first(&g) == 0);
    ui_appgrid_turn(&g, 1);
    ui_appgrid_search(&g, "co");
    CHECK(ui_appgrid_searching(&g) && g.match == 0x2 && g.page == 0);   /* page 0 while searching */
    CHECK(ui_appgrid_shown(&g) == 1 && ui_appgrid_first(&g) == 1 && ui_appgrid_pages(&g) == 1);
    CHECK(same_rect(ui_appgrid_cell(&g, 1), 128, 120, 128, 124));       /* Console in the first cell */
    CHECK(ui_rect_empty(ui_appgrid_cell(&g, 0)) && ui_rect_empty(ui_appgrid_cell(&g, 24)));
    ui_appgrid_search(&g, "CON");
    CHECK_EQ(g.match, 0x2);
    ui_appgrid_search(&g, "f");
    CHECK_EQ(g.match, 0x1);
    ui_appgrid_search(&g, "a");
    CHECK_EQ(g.match, 0x4);
    ui_appgrid_search(&g, "cx");
    CHECK(g.match == 0 && ui_appgrid_shown(&g) == 0 && ui_appgrid_first(&g) == -1);
    ui_appgrid_search(&g, "le");                        /* not a word's start (m24's case) */
    CHECK_EQ(g.match, 0);
    ui_appgrid_search(&g, "console");
    CHECK_EQ(g.match, 0x2);
    ui_appgrid_search(&g, "consoles");
    CHECK_EQ(g.match, 0);
    ui_appgrid_search(&g, "");
    CHECK(!ui_appgrid_searching(&g) && ui_appgrid_shown(&g) == 30);
    ui_appgrid_search(&g, 0);
    CHECK(!ui_appgrid_searching(&g) && ui_rect_empty(ui_appgrid_field(&g)));
}

/* Hit-testing: an item's cell, the field and empty space. */
static void test_hit(void)
{
    struct ui_appgrid g;
    ui_appgrid_init(&g, 4, 1024, 768, 696, UI_MENU_APPS, "");
    CHECK(ui_appgrid_at(&g, 192, 182) == 0 && ui_appgrid_at(&g, 320, 182) == 1 && ui_appgrid_at(&g, 448, 182) == 2);
    CHECK(ui_appgrid_at(&g, 128, 120) == 0 && ui_appgrid_at(&g, 127, 120) == -1 && ui_appgrid_at(&g, 128, 244) == -1);
    /* 1.6a S4c-2 (CHANGED): Settings is the fourth item; the fifth cell has none. */
    CHECK_EQ(ui_appgrid_at(&g, 576, 182), 3);
    CHECK_EQ(ui_appgrid_at(&g, 704, 182), -1);          /* the fifth cell: no item */
    CHECK_EQ(ui_appgrid_at(&g, 500, 68), -1);           /* the field */
    CHECK(ui_rect_contains(ui_appgrid_field(&g), 500, 68));
    CHECK_EQ(ui_appgrid_at(&g, 900, 600), -1);
}

/* The keyboard's moves (ui_appgrid.h): over the 4 apps (one row of 6
 * columns) Right and Left wrap, Down stays on the last row, Up goes to the
 * field (search on) or stays (off); from nothing or the field the first
 * item shown; over 30 items rows of 6 (Down 20 -> 26, 26 stays: the
 * next row is shorter but past it, 23 -> 29, 18 -> 24 across the page);
 * while searching over the matches alone. */
static void test_moves(void)
{
    struct ui_appgrid g;
    ui_appgrid_init(&g, 4, 1024, 768, 696, UI_MENU_APPS, "");
    CHECK_EQ(ui_appgrid_move(&g, 1, 0), 0);             /* nothing selected: the first */
    g.sel = 0;
    /* 1.6a S4c-2 (CHANGED): the last of four apps is 3 (was 2). */
    CHECK(ui_appgrid_move(&g, 1, 0) == 1 && ui_appgrid_move(&g, -1, 0) == 3);
    g.sel = 3;
    CHECK(ui_appgrid_move(&g, 1, 0) == 0 && ui_appgrid_move(&g, 0, 1) == 3);
    CHECK_EQ(ui_appgrid_move(&g, 0, -1), UI_AGRID_TO_FIELD);
    g.field = true;
    CHECK_EQ(ui_appgrid_move(&g, 0, 1), 0);             /* the field: the first */
    g.field = false;
    ui_appgrid_search(&g, 0);                           /* search off: Up stays */
    CHECK_EQ(ui_appgrid_move(&g, 0, -1), 3);
    ui_appgrid_init(&g, 4, 1024, 768, 696, 30, "");
    g.sel = 0;
    CHECK_EQ(ui_appgrid_move(&g, 0, 1), 6);
    g.sel = 20;
    CHECK_EQ(ui_appgrid_move(&g, 0, 1), 26);
    g.sel = 26;
    CHECK_EQ(ui_appgrid_move(&g, 0, 1), 26);
    g.sel = 23;
    CHECK_EQ(ui_appgrid_move(&g, 0, 1), 29);
    g.sel = 18;
    CHECK(ui_appgrid_move(&g, 0, 1) == 24 && ui_appgrid_move(&g, 0, -1) == 12);
    g.sel = 29;
    CHECK_EQ(ui_appgrid_move(&g, 1, 0), 0);
    ui_appgrid_init(&g, 4, 1024, 768, 696, 30, "");
    ui_appgrid_search(&g, "a");
    g.sel = 2;
    CHECK(ui_appgrid_move(&g, 1, 0) == 2 && ui_appgrid_move(&g, 0, -1) == UI_AGRID_TO_FIELD);
    ui_appgrid_search(&g, "zz");
    CHECK_EQ(ui_appgrid_move(&g, 1, 0), -1);            /* nothing shown */
}

/* The picture at 1024x768 over a grey screen (0x808080) and no backdrop:
 * every pixel left by the grid the grey mixed toward bg.deep at 141/256
 * (m42: 0.40 fails here and in test_ui_contrast); the field (332, 48) 360
 * x 40: its 1 dp text.muted2 edge, surface.side inside (focused: 2 dp
 * accent; search off: no field); Files' tile (76 dp at (154, 128)) in its
 * colour; Console selected: its plate (inset 4 dp) in surface.active and
 * the ring (2 dp accent, inset 2 dp); the label in text under the tile
 * (from 212); with a backdrop the backdrop's pixels dimmed, not the
 * screen's; "No apps match" in text.muted; two page dots under 30 items. */
static void test_picture(void)
{
    struct ui_fonts f = fonts_4();
    struct surface s = screen(1024, 768, 0x808080u);
    struct ui_canvas c;
    ui_canvas_init(&c, &s);
    struct ui_appgrid g;
    ui_appgrid_init(&g, 4, 1024, 768, 696, UI_MENU_APPS, "");
    g.sel = 1;
    ui_appgrid_draw(&c, &g, &f, 0);
    uint32_t dim = ui_mix(0x808080u, UI_BG_DEEP, 141);
    CHECK_EQ(surface_get(&s, 10, 10), dim);
    CHECK_EQ(surface_get(&s, 1000, 700), dim);
    CHECK(dim != ui_mix(0x808080u, UI_BG_DEEP, 102));     /* m42 changes it */
    CHECK_EQ(surface_get(&s, 500, 48), UI_TEXT_MUTED2);  /* the field's edge, 1 dp */
    CHECK_EQ(surface_get(&s, 500, 49), UI_SURFACE_SIDE);
    CHECK_EQ(surface_get(&s, 600, 68), UI_SURFACE_SIDE);
    CHECK_EQ(surface_get(&s, 175, 132), UI_TILE_FILES);  /* Files' tile, past its corner and edge, above its icon */
    CHECK_EQ(surface_get(&s, 160, 124), dim);            /* above the tile */
    CHECK_EQ(surface_get(&s, 320, 122), UI_ACCENT);      /* Console's ring: its top */
    CHECK_EQ(surface_get(&s, 258, 182), UI_ACCENT);      /* ... its left */
    CHECK_EQ(surface_get(&s, 320, 125), UI_SURFACE_ACTIVE);     /* the plate */
    CHECK_EQ(surface_get(&s, 256, 182), dim);            /* outside the ring */
    CHECK_EQ(surface_get(&s, 160, 122), dim);            /* Files not selected: no ring */
    CHECK(count_in(&s, (struct rect){ 128, 212, 128, 16 }, UI_TEXT) > 0);   /* Files' label */
    CHECK_EQ(count_in(&s, (struct rect){ 128, 230, 128, 14 }, UI_TEXT), 0);
    CHECK_EQ(count_in(&s, (struct rect){ 400, 144, 224, 16 }, UI_TEXT_MUTED), 0);   /* no "No apps match" */
    /* focused: the 2 dp accent edge */
    g.field = true;
    g.sel = -1;
    ui_appgrid_draw(&c, &g, &f, 0);
    CHECK(surface_get(&s, 500, 48) == UI_ACCENT && surface_get(&s, 500, 49) == UI_ACCENT);
    CHECK_EQ(surface_get(&s, 500, 50), UI_SURFACE_SIDE);
    free(s.pixels);
    /* search off: no field (m45); a backdrop: its pixels dimmed */
    s = screen(1024, 768, 0x808080u);
    ui_canvas_init(&c, &s);
    struct surface wall = screen(1024, 768, 0x204060u);
    struct ui_backdrop bd;
    ui_backdrop_plain(&bd, &wall);
    ui_appgrid_init(&g, 4, 1024, 768, 696, UI_MENU_APPS, 0);
    ui_appgrid_draw(&c, &g, &f, &bd);
    uint32_t bdim = ui_mix(0x204060u, UI_BG_DEEP, 141);
    CHECK(surface_get(&s, 10, 10) == bdim && surface_get(&s, 500, 48) == bdim && surface_get(&s, 600, 68) == bdim);
    free(s.pixels);
    /* "No apps match" (text.muted, 24 dp under the grid's top) */
    s = screen(1024, 768, 0x808080u);
    ui_canvas_init(&c, &s);
    ui_appgrid_init(&g, 4, 1024, 768, 696, UI_MENU_APPS, "zz");
    ui_appgrid_draw(&c, &g, &f, 0);
    CHECK(count_in(&s, (struct rect){ 400, 144, 224, 16 }, UI_TEXT_MUTED) > 0);
    CHECK_EQ(count_in(&s, (struct rect){ 128, 128, 384, 76 }, UI_TILE_FILES), 0);   /* no tile drawn */
    free(s.pixels);
    /* two page dots: the page shown in accent, the other text.muted */
    s = screen(1024, 768, 0x808080u);
    ui_canvas_init(&c, &s);
    ui_appgrid_init(&g, 4, 1024, 768, 696, 30, "");
    ui_appgrid_draw(&c, &g, &f, 0);
    CHECK(surface_get(&s, 504, 628) == UI_ACCENT && surface_get(&s, 520, 628) == UI_TEXT_MUTED);
    CHECK_EQ(surface_get(&s, 512, 628), dim);
    /* a clip: nothing drawn outside it */
    free(s.pixels);
    s = screen(1024, 768, 0x808080u);
    ui_canvas_init(&c, &s);
    ui_canvas_clip(&c, (struct rect){ 0, 0, 100, 100 });
    ui_appgrid_draw(&c, &g, &f, 0);
    CHECK(surface_get(&s, 99, 99) == dim && surface_get(&s, 100, 100) == 0x808080u);
    free(s.pixels);
    free(wall.pixels);
}

int main(void)
{
    printf("test_ui_appgrid\n");
    RUN(test_layout);
    RUN(test_pages);
    RUN(test_search);
    RUN(test_hit);
    RUN(test_moves);
    RUN(test_picture);
    return unit_report("test_ui_appgrid");
}
