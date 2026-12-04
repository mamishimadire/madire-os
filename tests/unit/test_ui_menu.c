/* 1.5 stage 15b: the M menu's Files row, the desktop menu's Files rows,
 * Files space's Refresh and the desktop icons' two menus (CHANGED cases
 * marked; docs/plans/1.5.md note (16)).
 * Unit tests for kernel/display/ui_menu.c (menus, 1.3 stage 5): the two
 * menus' sizes at every scale; placement (the M menu 8 dp from the left
 * and 8 dp above the taskbar; the desktop menu at the hot spot, moved left
 * and up to stay on the screen and above the taskbar, never past 0); the
 * rows' rectangles and hit testing (the edge, the header, the dividers and
 * the padding hit no row); the keyboard's selection (Down and Up from none,
 * wrapping); each row's label, icon and action; and the picture: the
 * panel, its edge and corners, a divider, the selected row's fill, bar and
 * focus ring, the M menu's wordmark drawn whole, and a menu painted in
 * tiles equal, byte for byte, to the menu painted whole. Fonts are made
 * here (a fixed bit pattern). The toolkit's modules are included directly;
 * surface_core.c, wallpaper_core.c and coverage_core.c are linked (the
 * Makefile). */
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include "tests/unit/unit.h"
#include "kernel/display/ui_rect.c"
#include "kernel/display/ui_draw.c"
#include "kernel/display/icons.c"
#include "kernel/display/ui_icon.c"
#include "kernel/display/cicons.c"            /* 1.5 stage 12: ui_icon.c draws the colour icons */
#include "kernel/display/ui_cicon.c"
#include "kernel/display/ui_widget.c"
#include "kernel/display/ui_menu.c"
#include "kernel/display/ui_about.h"

static uint8_t font_bits[8][256 * 32 * 2];
static struct font font_store[8];

static struct ui_fonts fonts_for(uint32_t s)
{
    static const uint8_t w[4] = { 8, 10, 12, 16 }, h[4] = { 16, 20, 24, 32 };
    int i = s == 4 ? 0 : s == 5 ? 1 : s == 6 ? 2 : 3;
    for (int b = 0; b < 2; b++) {
        struct font *f = &font_store[2 * i + b];
        if (!f->bits) {
            uint8_t rb = (uint8_t)((w[i] + 7) / 8);
            for (uint32_t k = 0; k < 256u * h[i] * rb; k++)
                font_bits[2 * i + b][k] = (uint8_t)((k * (37u + 6u * b) + (k >> 3)) & (b ? 0xB5u : 0xA5u));
            *f = (struct font){ w[i], h[i], rb, font_bits[2 * i + b] };
        }
    }
    return (struct ui_fonts){ &font_store[2 * i], &font_store[2 * i + 1] };
}

static bool same_rect(struct rect a, int32_t x, int32_t y, int32_t w, int32_t h)
{
    return a.x == x && a.y == y && a.w == w && a.h == h;
}

static uint16_t scratch[UI_ABOUT_SCRATCH];

static void test_sizes_and_rows(void)
{
    int32_t w = 0, h = 0;
    /* 1.5 stage 15b (CHANGED: the M menu's Files row, 182 -> 218 dp; the
     * desktop menu with the Files features, 224 x 80 -> 264 x 242 dp). */
    ui_menu_size(UI_MENU_M, 4, &w, &h);
    CHECK(w == 288 && h == 218);
    ui_menu_size(UI_MENU_M, 5, &w, &h);
    CHECK(w == 360 && h == 273);
    ui_menu_size(UI_MENU_DESKTOP, 8, &w, &h);
    CHECK(w == 528 && h == 484);
    CHECK_EQ(ui_menu_rows(UI_MENU_M), 4);
    CHECK_EQ(ui_menu_rows(UI_MENU_DESKTOP), 6);
    CHECK(strcmp(ui_menu_label(UI_MENU_M, 0), "About") == 0 && strcmp(ui_menu_label(UI_MENU_M, 3), "Power...") == 0);
    CHECK(strcmp(ui_menu_label(UI_MENU_M, 2), "Files") == 0);
    CHECK(strcmp(ui_menu_label(UI_MENU_DESKTOP, 0), "New Folder") == 0);
    CHECK(strcmp(ui_menu_label(UI_MENU_DESKTOP, 3), "Refresh") == 0);
    CHECK(strcmp(ui_menu_label(UI_MENU_DESKTOP, 4), "Open Console") == 0);
    CHECK(strcmp(ui_menu_label(UI_MENU_DESKTOP, 5), "About Madire OS") == 0);
    CHECK_EQ(ui_menu_action(UI_MENU_M, 1), UI_MENU_CONSOLE);
    CHECK_EQ(ui_menu_action(UI_MENU_M, 2), UI_MENU_FILES);
    CHECK_EQ(ui_menu_action(UI_MENU_M, 3), UI_MENU_POWER);
    CHECK_EQ(ui_menu_action(UI_MENU_DESKTOP, 0), UI_MENU_F_NEW_FOLDER);
    CHECK_EQ(ui_menu_action(UI_MENU_DESKTOP, 2), UI_MENU_F_PASTE);
    CHECK_EQ(ui_menu_action(UI_MENU_DESKTOP, 3), UI_MENU_F_REFRESH);
    CHECK_EQ(ui_menu_action(UI_MENU_DESKTOP, 4), UI_MENU_CONSOLE);
    CHECK_EQ(ui_menu_action(UI_MENU_DESKTOP, 5), UI_MENU_ABOUT);
    CHECK_EQ(ui_menu_action(UI_MENU_DESKTOP, 6), UI_MENU_NONE);
    CHECK_EQ(ui_menu_icon(UI_MENU_M, 2), UI_ICON_OPEN);
    CHECK_EQ(ui_menu_icon(UI_MENU_M, 3), UI_ICON_POWER);
    CHECK_EQ(ui_menu_icon(UI_MENU_DESKTOP, 4), UI_ICON_CONSOLE);
    CHECK_EQ(ui_menu_icon(UI_MENU_DESKTOP, 3), UI_ICON_NONE);
    CHECK_EQ(ui_menu_icon(UI_MENU_M, 5), UI_ICON_NONE);
    CHECK(strcmp(ui_menu_hint(UI_MENU_DESKTOP, 2), "Ctrl+V") == 0 && strcmp(ui_menu_hint(UI_MENU_DESKTOP, 3), "F5") == 0);
    CHECK(ui_menu_hint(UI_MENU_DESKTOP, 4) == 0 && ui_menu_hint(UI_MENU_M, 2) == 0);
}

static void test_placement(void)
{
    /* 1.5 stage 15b (CHANGED): the menus' new sizes, the same rules. */
    CHECK(same_rect(ui_menu_place_m(4, 728), 8, 502, 288, 218));
    CHECK(same_rect(ui_menu_place_m(8, 1360), 16, 1360 - 16 - 436, 576, 436));
    CHECK(same_rect(ui_menu_place_m(4, 100), 8, 0, 288, 218));             /* never above the screen */
    CHECK(same_rect(ui_menu_place_at(4, 1024, 728, 10, 20), 10, 20, 264, 242));
    CHECK(same_rect(ui_menu_place_at(4, 1024, 728, 900, 20), 760, 20, 264, 242));  /* moved left */
    CHECK(same_rect(ui_menu_place_at(4, 1024, 728, 10, 700), 10, 486, 264, 242));  /* moved up, above the taskbar */
    CHECK(same_rect(ui_menu_place_at(4, 1024, 728, 1023, 727), 760, 486, 264, 242));
    CHECK(same_rect(ui_menu_place_at(4, 200, 60, 150, 50), 0, 0, 264, 242));      /* never past 0 */
    CHECK(same_rect(ui_menu_place_at(5, 800, 550, 700, 500), 470, 247, 330, 303));
}

static void test_rows_hit(void)
{
    struct ui_menu m;
    ui_menu_init(&m, UI_MENU_M, 4, ui_menu_place_m(4, 728));
    CHECK(m.sel == -1 && !m.ring);
    /* 1.5 stage 15b (CHANGED): the M menu at (8, 502), its four rows. */
    CHECK(same_rect(ui_menu_row_rect(&m, 0), 9, 563, 286, 36));
    CHECK(same_rect(ui_menu_row_rect(&m, 1), 9, 599, 286, 36));
    CHECK(same_rect(ui_menu_row_rect(&m, 2), 9, 635, 286, 36));
    CHECK(same_rect(ui_menu_row_rect(&m, 3), 9, 680, 286, 36));
    CHECK(ui_rect_empty(ui_menu_row_rect(&m, 4)));
    CHECK(ui_rect_empty(ui_menu_row_rect(&m, -1)));
    CHECK_EQ(ui_menu_row_at(&m, 152, 581), 0);
    CHECK_EQ(ui_menu_row_at(&m, 152, 598), 0);
    CHECK_EQ(ui_menu_row_at(&m, 152, 599), 1);
    CHECK_EQ(ui_menu_row_at(&m, 152, 653), 2);
    CHECK_EQ(ui_menu_row_at(&m, 152, 698), 3);
    CHECK_EQ(ui_menu_row_at(&m, 152, 530), -1);     /* the header */
    CHECK_EQ(ui_menu_row_at(&m, 152, 675), -1);     /* the divider's gap */
    CHECK_EQ(ui_menu_row_at(&m, 8, 581), -1);       /* the edge */
    CHECK_EQ(ui_menu_row_at(&m, 294, 581), 0);
    CHECK_EQ(ui_menu_row_at(&m, 295, 581), -1);
    CHECK_EQ(ui_menu_row_at(&m, 152, 717), -1);     /* the bottom padding */
    CHECK_EQ(ui_menu_row_at(&m, 152, 760), -1);     /* outside */
    struct ui_menu d;
    ui_menu_init(&d, UI_MENU_DESKTOP, 5, (struct rect){ 100, 100, 280, 100 });
    CHECK(same_rect(ui_menu_row_rect(&d, 0), 101, 105, 278, 45));
    CHECK(same_rect(ui_menu_row_rect(&d, 1), 101, 150, 278, 45));
    CHECK_EQ(ui_menu_row_at(&d, 200, 104), -1);
    CHECK_EQ(ui_menu_row_at(&d, 200, 160), 1);
}

static void test_keyboard(void)
{
    struct ui_menu m;
    ui_menu_init(&m, UI_MENU_M, 4, ui_menu_place_m(4, 728));
    /* 1.5 stage 15b (CHANGED): four rows in the M menu, six in the desktop menu. */
    CHECK_EQ(ui_menu_next(&m, 1), 0);
    CHECK_EQ(ui_menu_next(&m, -1), 3);
    m.sel = 0;
    CHECK_EQ(ui_menu_next(&m, 1), 1);
    CHECK_EQ(ui_menu_next(&m, -1), 3);              /* wraps */
    m.sel = 3;
    CHECK_EQ(ui_menu_next(&m, 1), 0);
    CHECK_EQ(ui_menu_next(&m, -1), 2);
    struct ui_menu d;
    ui_menu_init(&d, UI_MENU_DESKTOP, 4, ui_menu_place_at(4, 1024, 728, 0, 0));
    d.sel = 5;
    CHECK_EQ(ui_menu_next(&d, 1), 0);               /* wraps */
    CHECK_EQ(ui_menu_next(&d, -1), 4);
    d.greyed = 0x07;                                /* New Folder, New File and Paste greyed */
    d.sel = -1;
    CHECK_EQ(ui_menu_next(&d, 1), 3);
    CHECK_EQ(ui_menu_next(&d, -1), 5);
}

static struct surface screen(uint32_t w, uint32_t h, uint32_t bpp)
{
    struct surface s;
    uint8_t *px = calloc((size_t)w * h, bpp);
    surface_init(&s, px, w, h, w * bpp, bpp);
    struct ui_canvas c;
    ui_canvas_init(&c, &s);
    ui_fill(&c, (struct rect){ 0, 0, (int32_t)w, (int32_t)h }, UI_BG_DEEP);
    return s;
}

static void test_picture(void)
{
    struct ui_fonts f = fonts_for(4);
    struct surface s = screen(1024, 768, 4);
    struct ui_canvas c;
    ui_canvas_init(&c, &s);
    struct ui_menu m;
    ui_menu_init(&m, UI_MENU_M, 4, ui_menu_place_m(4, 728));
    m.sel = 1;
    m.ring = true;
    CHECK(ui_menu_scratch(4, 1024, 768) <= UI_ABOUT_SCRATCH);
    CHECK(ui_menu_draw(&c, &m, &f, scratch, UI_ABOUT_SCRATCH));
    /* 1.5 stage 15b (CHANGED): the M menu at (8, 502), Console (row 1) from 599. */
    CHECK_EQ(surface_get(&s, 8, 502), UI_BG_DEEP);             /* outside the rounded corner */
    CHECK_EQ(surface_get(&s, 108, 502), UI_BORDER_PANEL);      /* the edge */
    CHECK_EQ(surface_get(&s, 208, 506), UI_SURFACE);           /* the header, clear of its M and wordmark */
    CHECK_EQ(surface_get(&s, 108, 558), UI_BORDER);            /* the divider at 56 dp */
    CHECK_EQ(surface_get(&s, 18, 558), UI_SURFACE);            /* ... from 16 dp across */
    CHECK_EQ(surface_get(&s, 9, 604), UI_ACCENT);              /* the selected row's bar */
    CHECK_EQ(surface_get(&s, 9, 601), UI_SURFACE_ACTIVE);      /* ... inset 4 dp: the row's fill */
    CHECK_EQ(surface_get(&s, 11, 614), UI_ACCENT);             /* the focus ring's left side */
    CHECK_EQ(surface_get(&s, 150, 599), UI_ACCENT);            /* ... its top */
    CHECK_EQ(surface_get(&s, 150, 601), UI_SURFACE_ACTIVE);
    CHECK_EQ(surface_get(&s, 150, 574), UI_SURFACE);           /* a row not selected */
    CHECK_EQ(surface_get(&s, 150, 719), UI_BORDER_PANEL);      /* the bottom edge */
    /* The same menu painted in tiles of 41 x 23 from (-5, -9). */
    struct surface t = screen(1024, 768, 4);
    for (int32_t y = -9; y < 768; y += 23)
        for (int32_t x = -5; x < 1024; x += 41) {
            struct ui_canvas k;
            ui_canvas_init(&k, &t);
            ui_canvas_clip(&k, (struct rect){ x, y, 41, 23 });
            ui_menu_draw(&k, &m, &f, scratch, UI_ABOUT_SCRATCH);
        }
    CHECK(memcmp(s.pixels, t.pixels, (size_t)1024 * 768 * 4) == 0);
    /* The ring off; the desktop menu at 150 % on a 3-byte screen. */
    m.ring = false;
    ui_menu_draw(&c, &m, &f, scratch, UI_ABOUT_SCRATCH);
    CHECK_EQ(surface_get(&s, 150, 599), UI_SURFACE_ACTIVE);
    struct ui_fonts f6 = fonts_for(6);
    struct surface u = screen(1280, 800, 3);
    struct ui_canvas cu;
    ui_canvas_init(&cu, &u);
    struct ui_menu d;
    ui_menu_init(&d, UI_MENU_DESKTOP, 6, ui_menu_place_at(6, 1280, 740, 1270, 730));
    CHECK(same_rect(d.r, 1280 - 396, 740 - 363, 396, 363));      /* 1.5 stage 15b (CHANGED): 264 x 242 dp */
    CHECK(ui_menu_draw(&cu, &d, &f6, scratch, UI_ABOUT_SCRATCH));
    CHECK_EQ(surface_get(&u, (uint32_t)d.r.x + 300, (uint32_t)d.r.y + 20), UI_SURFACE);
    CHECK_EQ(surface_get(&u, (uint32_t)d.r.x + 300, (uint32_t)d.r.y), UI_BORDER_PANEL);
    free(s.pixels);
    free(t.pixels);
    free(u.pixels);
}

/* 1.5 stage 13 (note (13)): the Files menus: sizes, rows, labels, hints,
 * actions and icons, placement by their own size, greyed rows skipped by
 * the keyboard (none when all are greyed), and the picture's greyed
 * labels, hints and the tick. */
static int count_in(struct surface *u, struct rect r, uint32_t rgb)
{
    int n = 0;
    for (int32_t y = r.y; y < r.y + r.h; y++)
        for (int32_t x = r.x; x < r.x + r.w; x++)
            n += surface_get(u, (uint32_t)x, (uint32_t)y) == rgb;
    return n;
}

static void test_files_menus(void)
{
    int32_t w = 0, h = 0;
    /* 1.5 stage 15d (CHANGED): Copy as path, row 3: 287 -> 323 dp, the rows after it one down. */
    ui_menu_size(UI_MENU_FILES_ITEM, 4, &w, &h);
    CHECK(w == 264 && h == 323);
    ui_menu_size(UI_MENU_FILES_ITEM, 8, &w, &h);
    CHECK(w == 528 && h == 646);
    ui_menu_size(UI_MENU_FILES_SPACE, 4, &w, &h);
    CHECK(w == 264 && h == 206);        /* 1.5 stage 15b (CHANGED): Refresh, 170 -> 206 dp */
    ui_menu_size(UI_MENU_TRASH_ITEM, 4, &w, &h);
    CHECK(w == 264 && h == 134);
    ui_menu_size(UI_MENU_TRASH_SPACE, 4, &w, &h);
    CHECK(w == 264 && h == 125);
    CHECK_EQ(ui_menu_rows(UI_MENU_FILES_ITEM), 8);
    CHECK_EQ(ui_menu_rows(UI_MENU_FILES_SPACE), 5);
    CHECK_EQ(ui_menu_rows(UI_MENU_TRASH_ITEM), 3);
    CHECK_EQ(ui_menu_rows(UI_MENU_TRASH_SPACE), 3);
    CHECK(strcmp(ui_menu_label(UI_MENU_FILES_ITEM, 6), "Move to Trash") == 0);
    CHECK(strcmp(ui_menu_label(UI_MENU_FILES_ITEM, 7), "Properties") == 0);
    CHECK(strcmp(ui_menu_hint(UI_MENU_FILES_ITEM, 7), "Alt+Enter") == 0);
    CHECK(strcmp(ui_menu_hint(UI_MENU_FILES_ITEM, 0), "Enter") == 0);
    CHECK(strcmp(ui_menu_hint(UI_MENU_FILES_ITEM, 4), "Ctrl+V") == 0);
    CHECK(strcmp(ui_menu_label(UI_MENU_FILES_ITEM, 3), "Copy as path") == 0 &&
          strcmp(ui_menu_hint(UI_MENU_FILES_ITEM, 3), "Ctrl+Shift+C") == 0);
    CHECK_EQ(ui_menu_icon(UI_MENU_FILES_ITEM, 3), UI_ICON_NONE);
    CHECK(ui_menu_hint(UI_MENU_FILES_SPACE, 0) == 0);
    CHECK(strcmp(ui_menu_hint(UI_MENU_FILES_SPACE, 2), "Ctrl+V") == 0);
    CHECK(strcmp(ui_menu_label(UI_MENU_FILES_SPACE, 3), "Refresh") == 0);
    CHECK(strcmp(ui_menu_hint(UI_MENU_FILES_SPACE, 3), "F5") == 0);
    CHECK(strcmp(ui_menu_label(UI_MENU_FILES_SPACE, 4), "Show hidden files") == 0);
    CHECK(strcmp(ui_menu_label(UI_MENU_TRASH_ITEM, 1), "Delete permanently") == 0);
    CHECK(strcmp(ui_menu_hint(UI_MENU_TRASH_ITEM, 1), "Delete") == 0);
    CHECK(strcmp(ui_menu_label(UI_MENU_TRASH_SPACE, 0), "Restore all") == 0);
    CHECK(ui_menu_hint(UI_MENU_M, 0) == 0 && ui_menu_hint(UI_MENU_DESKTOP, 1) == 0);     /* none before */
    CHECK_EQ(ui_menu_action(UI_MENU_FILES_ITEM, 0), UI_MENU_F_OPEN);
    CHECK_EQ(ui_menu_action(UI_MENU_FILES_ITEM, 6), UI_MENU_F_TRASH);
    CHECK_EQ(ui_menu_action(UI_MENU_FILES_ITEM, 3), UI_MENU_F_COPY_PATH);
    CHECK_EQ(ui_menu_action(UI_MENU_FILES_SPACE, 3), UI_MENU_F_REFRESH);
    CHECK_EQ(ui_menu_action(UI_MENU_FILES_SPACE, 4), UI_MENU_F_HIDDEN);
    CHECK_EQ(ui_menu_action(UI_MENU_TRASH_ITEM, 0), UI_MENU_F_RESTORE);
    CHECK_EQ(ui_menu_action(UI_MENU_TRASH_SPACE, 1), UI_MENU_F_EMPTY);
    CHECK_EQ(ui_menu_icon(UI_MENU_FILES_ITEM, 1), UI_ICON_CUT);
    CHECK_EQ(ui_menu_icon(UI_MENU_FILES_SPACE, 3), UI_ICON_NONE);
    CHECK_EQ(ui_menu_icon(UI_MENU_FILES_SPACE, 4), UI_ICON_NONE);
    /* 1.5 stage 15b: a desktop icon's menu (the Files item menu's rows) and the Trash icon's. */
    ui_menu_size(UI_MENU_DESK_ITEM, 4, &w, &h);
    CHECK(w == 264 && h == 323);        /* 1.5 stage 15d (CHANGED): with Copy as path */
    ui_menu_size(UI_MENU_DESK_TRASH, 4, &w, &h);
    CHECK(w == 264 && h == 80);
    CHECK_EQ(ui_menu_rows(UI_MENU_DESK_ITEM), 8);
    CHECK_EQ(ui_menu_rows(UI_MENU_DESK_TRASH), 2);
    for (int r = 0; r < 8; r++) {
        CHECK(strcmp(ui_menu_label(UI_MENU_DESK_ITEM, r), ui_menu_label(UI_MENU_FILES_ITEM, r)) == 0);
        CHECK_EQ(ui_menu_action(UI_MENU_DESK_ITEM, r), ui_menu_action(UI_MENU_FILES_ITEM, r));
    }
    CHECK(strcmp(ui_menu_label(UI_MENU_DESK_TRASH, 0), "Open") == 0);
    CHECK(strcmp(ui_menu_label(UI_MENU_DESK_TRASH, 1), "Empty Trash") == 0);
    CHECK_EQ(ui_menu_action(UI_MENU_DESK_TRASH, 0), UI_MENU_F_OPEN);
    CHECK_EQ(ui_menu_action(UI_MENU_DESK_TRASH, 1), UI_MENU_F_EMPTY);
    CHECK(strcmp(ui_menu_hint(UI_MENU_DESK_TRASH, 0), "Enter") == 0 && ui_menu_hint(UI_MENU_DESK_TRASH, 1) == 0);
    CHECK_EQ(ui_menu_icon(UI_MENU_TRASH_ITEM, 0), UI_ICON_RESTORE);
    /* Placement by the menu's own size; the rows. */
    struct ui_menu m;
    ui_menu_init(&m, UI_MENU_FILES_ITEM, 4, ui_menu_place_kind(UI_MENU_FILES_ITEM, 4, 1024, 728, 1000, 700));
    CHECK(same_rect(m.r, 1024 - 264, 728 - 323, 264, 323));
    CHECK(m.greyed == 0 && m.ticked == 0);
    CHECK(same_rect(ui_menu_row_rect(&m, 5), m.r.x + 1, m.r.y + 202, 262, 36));
    CHECK_EQ(ui_menu_row_at(&m, m.r.x + 100, m.r.y + 46), -1);        /* the divider at 44 dp */
    /* The keyboard skips greyed rows. */
    m.greyed = 0xEF;                    /* nothing selected: only Paste (1.5 stage 15d: row 4) */
    CHECK_EQ(ui_menu_next(&m, 1), 4);
    CHECK_EQ(ui_menu_next(&m, -1), 4);
    m.sel = 4;
    CHECK_EQ(ui_menu_next(&m, 1), 4);
    CHECK(ui_menu_row_live(&m, 4) && !ui_menu_row_live(&m, 0) && !ui_menu_row_live(&m, 7) &&
          !ui_menu_row_live(&m, 8));
    m.greyed = 0xFF;
    m.sel = -1;
    CHECK_EQ(ui_menu_next(&m, 1), -1);
    CHECK_EQ(ui_menu_next(&m, -1), -1);
    m.greyed = 0x02;                    /* Cut greyed: Open -> Copy */
    m.sel = 0;
    CHECK_EQ(ui_menu_next(&m, 1), 2);
    CHECK_EQ(ui_menu_next(&m, -1), 7);
    /* The picture: a greyed row's label muted, a live row's in text; the
     * hint right-aligned 16 dp before the right; the tick. */
    struct ui_fonts f4 = fonts_for(4);
    struct surface u = screen(800, 600, 4);
    struct ui_canvas cu;
    ui_canvas_init(&cu, &u);
    ui_menu_init(&m, UI_MENU_FILES_ITEM, 4, (struct rect){ 100, 100, 264, 323 });
    m.greyed = 1u << 4;                 /* Paste (1.5 stage 15d: row 4, from 157 dp) */
    CHECK(ui_menu_draw(&cu, &m, &f4, scratch, UI_ABOUT_SCRATCH));
    struct rect lab0 = { 144, 104 + 10, 40, 16 }, lab3 = { 144, 257 + 10, 40, 16 };
    CHECK(count_in(&u, lab0, UI_TEXT) > 0 && count_in(&u, lab0, UI_TEXT_MUTED) == 0);
    CHECK(count_in(&u, lab3, UI_TEXT_MUTED) > 0 && count_in(&u, lab3, UI_TEXT) == 0);
    struct rect hint0 = { 100 + 264 - 16 - 40, 104 + 10, 40, 16 };          /* "Enter": 5 cells */
    CHECK(count_in(&u, hint0, UI_TEXT_MUTED) > 0);
    CHECK_EQ(count_in(&u, (struct rect){ 100 + 264 - 16, 104, 15, 36 }, UI_TEXT_MUTED), 0);
    free(u.pixels);
    u = screen(800, 600, 4);
    ui_canvas_init(&cu, &u);
    /* 1.5 stage 15b (CHANGED): Show hidden files is row 4 (from 166 dp). */
    ui_menu_init(&m, UI_MENU_FILES_SPACE, 4, (struct rect){ 100, 100, 264, 206 });
    CHECK(ui_menu_draw(&cu, &m, &f4, scratch, UI_ABOUT_SCRATCH));
    struct rect icon4 = { 116, 266 + 10, 16, 16 };
    CHECK_EQ(count_in(&u, icon4, UI_TEXT), 0);                              /* no icon: no tick */
    free(u.pixels);
    u = screen(800, 600, 4);
    ui_canvas_init(&cu, &u);
    m.ticked = 1u << 4;
    CHECK(ui_menu_draw(&cu, &m, &f4, scratch, UI_ABOUT_SCRATCH));
    CHECK(count_in(&u, icon4, UI_TEXT) > 0);                                /* the check icon */
    free(u.pixels);
}

/* 1.5 stage 15c (note (17)(b)): the window menus, the taskbar's, This PC's
 * and the locations' menus: their sizes, rows, labels, hints, actions and
 * icons; placement by their own size; a row's rectangle and the divider;
 * the keyboard over the taskbar menu's greyed Restore all. */
static void test_s15c_menus(void)
{
    int32_t w = 0, h = 0;
    ui_menu_size(UI_MENU_WIN, 4, &w, &h);
    CHECK(w == 264 && h == 125);
    ui_menu_size(UI_MENU_WIN, 8, &w, &h);
    CHECK(w == 528 && h == 250);
    ui_menu_size(UI_MENU_WIN_MIN, 4, &w, &h);
    CHECK(w == 264 && h == 89);
    ui_menu_size(UI_MENU_WIN_CLOSE, 4, &w, &h);
    CHECK(w == 264 && h == 44);
    ui_menu_size(UI_MENU_TASK_MIN_NOMAX, 4, &w, &h);
    CHECK(w == 264 && h == 89);
    ui_menu_size(UI_MENU_TASKBAR, 4, &w, &h);
    CHECK(w == 304 && h == 116);
    ui_menu_size(UI_MENU_TASKBAR, 8, &w, &h);
    CHECK(w == 608 && h == 232);
    ui_menu_size(UI_MENU_PC_SPACE, 4, &w, &h);
    CHECK(w == 264 && h == 44);
    ui_menu_size(UI_MENU_PLACE_TRASH, 4, &w, &h);
    CHECK(w == 264 && h == 80);
    CHECK_EQ(ui_menu_rows(UI_MENU_WIN), 3);
    CHECK_EQ(ui_menu_rows(UI_MENU_WIN_MAX), 3);
    CHECK_EQ(ui_menu_rows(UI_MENU_WIN_MIN), 2);
    CHECK_EQ(ui_menu_rows(UI_MENU_WIN_CLOSE), 1);
    CHECK_EQ(ui_menu_rows(UI_MENU_TASK_MIN), 3);
    CHECK_EQ(ui_menu_rows(UI_MENU_TASK_MIN_NOMAX), 2);
    CHECK_EQ(ui_menu_rows(UI_MENU_TASKBAR), 3);
    CHECK_EQ(ui_menu_rows(UI_MENU_PC_CARD), 3);          /* 1.5 stage 15d (CHANGED): Copy as path */
    CHECK_EQ(ui_menu_rows(UI_MENU_PC_SPACE), 1);
    CHECK_EQ(ui_menu_rows(UI_MENU_LOC), 3);              /* 1.5 stage 15d (CHANGED): Copy as path */
    CHECK_EQ(ui_menu_rows(UI_MENU_LOC_OPEN), 1);
    CHECK_EQ(ui_menu_rows(UI_MENU_LOC_PROPS), 1);
    CHECK_EQ(ui_menu_rows(UI_MENU_PLACE_TRASH), 2);
    /* The window menus: each row only where the window has that button. */
    CHECK(strcmp(ui_menu_label(UI_MENU_WIN, 0), "Minimise") == 0 &&
          strcmp(ui_menu_label(UI_MENU_WIN, 1), "Maximise") == 0 &&
          strcmp(ui_menu_label(UI_MENU_WIN, 2), "Close") == 0);
    CHECK(strcmp(ui_menu_hint(UI_MENU_WIN, 0), "Super+Down") == 0 &&
          strcmp(ui_menu_hint(UI_MENU_WIN, 1), "Super+Up") == 0 &&
          strcmp(ui_menu_hint(UI_MENU_WIN, 2), "Alt+F4") == 0);
    CHECK_EQ(ui_menu_action(UI_MENU_WIN, 0), UI_MENU_W_MINIMISE);
    CHECK_EQ(ui_menu_action(UI_MENU_WIN, 1), UI_MENU_W_MAXIMISE);
    CHECK_EQ(ui_menu_action(UI_MENU_WIN, 2), UI_MENU_W_CLOSE);
    CHECK_EQ(ui_menu_icon(UI_MENU_WIN, 2), UI_ICON_CLOSE);
    CHECK(strcmp(ui_menu_label(UI_MENU_WIN_MAX, 0), "Restore") == 0);
    CHECK_EQ(ui_menu_action(UI_MENU_WIN_MAX, 0), UI_MENU_W_RESTORE);
    CHECK_EQ(ui_menu_icon(UI_MENU_WIN_MAX, 0), UI_ICON_UNMAXIMISE);
    CHECK(ui_menu_hint(UI_MENU_WIN_MAX, 1) == 0);
    CHECK(strcmp(ui_menu_label(UI_MENU_WIN_MIN, 1), "Close") == 0);
    CHECK_EQ(ui_menu_action(UI_MENU_WIN_CLOSE, 0), UI_MENU_W_CLOSE);
    CHECK(strcmp(ui_menu_label(UI_MENU_TASK_MIN, 0), "Restore") == 0 &&
          strcmp(ui_menu_label(UI_MENU_TASK_MIN, 1), "Maximise") == 0);
    CHECK_EQ(ui_menu_action(UI_MENU_TASK_MIN, 0), UI_MENU_W_UNMINIMISE);
    CHECK(ui_menu_hint(UI_MENU_TASK_MIN, 0) == 0);
    CHECK(strcmp(ui_menu_label(UI_MENU_TASK_MIN_NOMAX, 1), "Close") == 0);
    /* The taskbar's menu. */
    CHECK(strcmp(ui_menu_label(UI_MENU_TASKBAR, 0), "Show the desktop") == 0 &&
          strcmp(ui_menu_label(UI_MENU_TASKBAR, 2), "Restore all") == 0);
    CHECK(strcmp(ui_menu_hint(UI_MENU_TASKBAR, 1), "Super+M") == 0 &&
          strcmp(ui_menu_hint(UI_MENU_TASKBAR, 2), "Super+Shift+M") == 0);
    CHECK_EQ(ui_menu_action(UI_MENU_TASKBAR, 0), UI_MENU_T_SHOW_DESKTOP);
    CHECK_EQ(ui_menu_action(UI_MENU_TASKBAR, 1), UI_MENU_T_MIN_ALL);
    CHECK_EQ(ui_menu_action(UI_MENU_TASKBAR, 2), UI_MENU_T_RESTORE_ALL);
    CHECK_EQ(ui_menu_icon(UI_MENU_TASKBAR, 0), UI_ICON_PLACE_DESKTOP);
    /* This PC and the locations. */
    CHECK(strcmp(ui_menu_label(UI_MENU_PC_CARD, 2), "Properties") == 0 &&
          strcmp(ui_menu_hint(UI_MENU_PC_CARD, 2), "Alt+Enter") == 0);
    CHECK_EQ(ui_menu_action(UI_MENU_PC_CARD, 0), UI_MENU_F_OPEN);
    CHECK_EQ(ui_menu_action(UI_MENU_PC_CARD, 1), UI_MENU_F_COPY_PATH);
    CHECK_EQ(ui_menu_action(UI_MENU_PC_CARD, 2), UI_MENU_F_PROPERTIES);
    CHECK(strcmp(ui_menu_label(UI_MENU_PC_SPACE, 0), "Refresh") == 0 &&
          strcmp(ui_menu_hint(UI_MENU_PC_SPACE, 0), "F5") == 0);
    CHECK_EQ(ui_menu_action(UI_MENU_PC_SPACE, 0), UI_MENU_F_REFRESH);
    CHECK(ui_menu_hint(UI_MENU_LOC, 0) == 0 && ui_menu_hint(UI_MENU_LOC, 1) == 0 && ui_menu_hint(UI_MENU_LOC, 2) == 0);
    CHECK_EQ(ui_menu_action(UI_MENU_LOC, 1), UI_MENU_F_COPY_PATH);
    CHECK_EQ(ui_menu_action(UI_MENU_LOC, 2), UI_MENU_F_PROPERTIES);
    /* 1.5 stage 15d: the path bar's menus, the text menus. */
    ui_menu_size(UI_MENU_PATH_PART, 4, &w, &h);
    CHECK(w == 264 && h == 125);
    ui_menu_size(UI_MENU_PATH_SHOWN, 4, &w, &h);
    CHECK(w == 264 && h == 89);
    CHECK(strcmp(ui_menu_label(UI_MENU_PATH_PART, 1), "Copy address") == 0 &&
          strcmp(ui_menu_label(UI_MENU_PATH_SHOWN, 0), "Copy address") == 0);
    CHECK_EQ(ui_menu_action(UI_MENU_PATH_SHOWN, 0), UI_MENU_F_COPY_PATH);
    CHECK_EQ(ui_menu_action(UI_MENU_PATH_SHOWN, 1), UI_MENU_F_PROPERTIES);
    ui_menu_size(UI_MENU_FIELD, 4, &w, &h);
    CHECK(w == 264 && h == 197 && ui_menu_rows(UI_MENU_FIELD) == 5);
    CHECK(strcmp(ui_menu_label(UI_MENU_FIELD, 4), "Select all") == 0 &&
          strcmp(ui_menu_hint(UI_MENU_FIELD, 4), "Ctrl+A") == 0 && strcmp(ui_menu_hint(UI_MENU_FIELD, 3), "Delete") == 0);
    CHECK_EQ(ui_menu_action(UI_MENU_FIELD, 0), UI_MENU_E_CUT);
    CHECK_EQ(ui_menu_action(UI_MENU_FIELD, 3), UI_MENU_E_DELETE);
    ui_menu_size(UI_MENU_CONSOLE_WIN, 4, &w, &h);
    CHECK(w == 264 && h == 125 && ui_menu_rows(UI_MENU_CONSOLE_WIN) == 3);
    CHECK(strcmp(ui_menu_hint(UI_MENU_CONSOLE_WIN, 0), "Ctrl+Shift+C") == 0 &&
          strcmp(ui_menu_hint(UI_MENU_CONSOLE_WIN, 1), "Ctrl+Shift+V") == 0 && ui_menu_hint(UI_MENU_CONSOLE_WIN, 2) == 0);
    ui_menu_size(UI_MENU_VIEWER, 4, &w, &h);
    CHECK(w == 264 && h == 89 && ui_menu_rows(UI_MENU_VIEWER) == 2);
    CHECK_EQ(ui_menu_action(UI_MENU_VIEWER, 1), UI_MENU_E_SELECT_ALL);
    ui_menu_size(UI_MENU_ABOUT_WIN, 4, &w, &h);
    CHECK(w == 264 && h == 44 && ui_menu_rows(UI_MENU_ABOUT_WIN) == 1);
    CHECK_EQ(ui_menu_action(UI_MENU_ABOUT_WIN, 0), UI_MENU_E_COPY);
    CHECK(strcmp(ui_menu_label(UI_MENU_LOC_OPEN, 0), "Open") == 0);
    CHECK(strcmp(ui_menu_label(UI_MENU_LOC_PROPS, 0), "Properties") == 0);
    CHECK_EQ(ui_menu_action(UI_MENU_LOC_PROPS, 0), UI_MENU_F_PROPERTIES);
    CHECK(strcmp(ui_menu_label(UI_MENU_PLACE_TRASH, 1), "Empty Trash") == 0 &&
          ui_menu_hint(UI_MENU_PLACE_TRASH, 0) == 0);
    CHECK_EQ(ui_menu_action(UI_MENU_PLACE_TRASH, 1), UI_MENU_F_EMPTY);
    /* Placement by the kind's own size: (1000, 700) moved to 1024 - 304, 728 - 116. */
    CHECK(same_rect(ui_menu_place_kind(UI_MENU_TASKBAR, 4, 1024, 728, 1000, 700), 720, 612, 304, 116));
    CHECK(same_rect(ui_menu_place_kind(UI_MENU_WIN, 4, 1024, 728, 160, 120), 160, 120, 264, 125));
    /* The window menu's rows: Close at 85 dp; the divider at 80 dp hits no row. */
    struct ui_menu m;
    ui_menu_init(&m, UI_MENU_WIN, 4, (struct rect){ 100, 100, 264, 125 });
    CHECK(same_rect(ui_menu_row_rect(&m, 2), 101, 185, 262, 36));
    CHECK_EQ(ui_menu_row_at(&m, 200, 182), -1);
    CHECK_EQ(ui_menu_row_at(&m, 200, 186), 2);
    /* The taskbar menu with Restore all greyed (0x04): Down from none gives
     * Show the desktop, Up gives Minimise all, Down from Minimise all wraps
     * past Restore all to Show the desktop. */
    ui_menu_init(&m, UI_MENU_TASKBAR, 4, (struct rect){ 100, 100, 304, 116 });
    m.greyed = 0x04;
    CHECK_EQ(ui_menu_next(&m, 1), 0);
    CHECK_EQ(ui_menu_next(&m, -1), 1);
    m.sel = 1;
    CHECK_EQ(ui_menu_next(&m, 1), 0);
    CHECK(!ui_menu_row_live(&m, 2) && ui_menu_row_live(&m, 1));
}

int main(void)
{
    printf("test_ui_menu\n");
    RUN(test_s15c_menus);           /* 1.5 stage 15c */
    RUN(test_files_menus);          /* 1.5 stage 13 */
    RUN(test_sizes_and_rows);
    RUN(test_placement);
    RUN(test_rows_hit);
    RUN(test_keyboard);
    RUN(test_picture);
    return unit_report("test_ui_menu");
}
