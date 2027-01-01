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
#include "kernel/display/ui_theme.c"         /* 1.6a stage 4a: the colour table */
#include "kernel/display/ui_rect.c"
#include "kernel/display/ui_draw.c"
#include "kernel/display/ui_font_aa.c"
#include "kernel/display/ui_fx.c"            /* 1.6a R4-3: the M panel's glass (ui_glass_round) */
#include "kernel/display/icons.c"
#include "kernel/display/ui_icon.c"
#include "kernel/display/cicons.c"            /* 1.5 stage 12: ui_icon.c draws the colour icons */
#include "kernel/display/ui_cicon.c"
#include "kernel/display/ui_widget.c"
#include "kernel/display/ui_window.c"        /* 1.6a R4-3: the tiles (ui_wm_tile_paint) */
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
    return (struct ui_fonts){ &font_store[2 * i], &font_store[2 * i + 1], 0, 0, 0 };
}

static bool same_rect(struct rect a, int32_t x, int32_t y, int32_t w, int32_t h)
{
    return a.x == x && a.y == y && a.w == w && a.h == h;
}

static uint16_t scratch[UI_ABOUT_SCRATCH];

static void test_sizes_and_rows(void)
{
    int32_t w = 0, h = 0;
    /* 1.5 stage 15b (CHANGED: the desktop menu with the Files features,
     * 224 x 80 -> 264 x 242 dp). 1.5 stage 15e (CHANGED, note (17)(d); the
     * owner's decision, 2026-12-07: Windows 11's size): the M menu (288 x
     * 218 dp) is the M panel, 640 x 720 dp, or as tall as fits above the
     * taskbar with 8 dp above and below. 1.6a R4-3 (CHANGED; the owner's
     * Q5', 26 Dec 2026): three sizes, Small 480 x 560, Medium 560 x 672
     * (the default; the kind's size) and Large 640 x 680, each as tall as
     * fits with 8 dp above and below. */
    ui_menu_size(UI_MENU_M, 4, &w, &h);
    CHECK(w == 560 && h == 672);
    ui_menu_size(UI_MENU_M, 5, &w, &h);
    CHECK(w == 700 && h == 840);
    ui_menu_panel_size(4, UI_MPANEL_MEDIUM, 1000, &w, &h);     /* room: 672 dp */
    CHECK(w == 560 && h == 672);
    ui_menu_panel_size(4, UI_MPANEL_MEDIUM, 728, &w, &h);      /* 1024 x 768: 728 - 16 = 712, room */
    CHECK(w == 560 && h == 672);
    ui_menu_panel_size(4, UI_MPANEL_MEDIUM, 560, &w, &h);      /* 800 x 600: 560 - 16 */
    CHECK(w == 560 && h == 544);
    ui_menu_panel_size(8, UI_MPANEL_MEDIUM, 1360, &w, &h);     /* 2560 x 1440 at 200 %: 1360 - 32 */
    CHECK(w == 1120 && h == 1328);
    ui_menu_panel_size(4, UI_MPANEL_SMALL, 1000, &w, &h);
    CHECK(w == 480 && h == 560);
    ui_menu_panel_size(4, UI_MPANEL_LARGE, 1000, &w, &h);
    CHECK(w == 640 && h == 680);
    ui_menu_panel_size(4, UI_MPANEL_LARGE, 560, &w, &h);
    CHECK(w == 640 && h == 544);
    ui_menu_panel_size(4, 7, 1000, &w, &h);                    /* no such size: Medium */
    CHECK(w == 560 && h == 672);
    ui_menu_panel_size(4, -1, 1000, &w, &h);
    CHECK(w == 560 && h == 672);
    CHECK(ui_mpanel_size_def(UI_MPANEL_SMALL)->cell_w == 72 && ui_mpanel_size_def(UI_MPANEL_SMALL)->cell_h == 76 &&
          ui_mpanel_size_def(UI_MPANEL_SMALL)->tile == 40);
    CHECK(ui_mpanel_size_def(UI_MPANEL_MEDIUM)->cell_w == 84 && ui_mpanel_size_def(UI_MPANEL_MEDIUM)->cell_h == 84 &&
          ui_mpanel_size_def(UI_MPANEL_MEDIUM)->tile == 44);
    CHECK(ui_mpanel_size_def(UI_MPANEL_LARGE)->cell_w == 96 && ui_mpanel_size_def(UI_MPANEL_LARGE)->cell_h == 88 &&
          ui_mpanel_size_def(UI_MPANEL_LARGE)->tile == 48);
    /* 1.6a R4-3: style 1 (Grid; the owner's addition of 26 Dec 2026), its
     * parts top-down: search 80, heading 40, the grid (the rest), the page
     * dots 40, the footer 64; any other style number: Grid. */
    const struct ui_mpanel_style_def *st = ui_mpanel_style_def(UI_MPANEL_GRID);
    CHECK(st->n == 5 && st->part[0] == UI_MPP_SEARCH && st->part[1] == UI_MPP_HEADING && st->part[2] == UI_MPP_GRID &&
          st->part[3] == UI_MPP_DOTS && st->part[4] == UI_MPP_FOOTER);
    CHECK(st->h_dp[0] == 80 && st->h_dp[1] == 40 && st->h_dp[2] == 0 && st->h_dp[3] == 40 && st->h_dp[4] == 64);
    CHECK(ui_mpanel_style_def(9) == st && ui_mpanel_style_def(-1) == st);
    ui_menu_size(UI_MENU_DESKTOP, 8, &w, &h);
    CHECK(w == 528 && h == 556);                    /* 1.6a D2 (CHANGED): 264 x 278 dp (was 242) */
    /* 1.6a S4c-2 (CHANGED): Settings, the fourth app, before Power...: 4 -> 5 rows. */
    CHECK_EQ(ui_menu_rows(UI_MENU_M), 5);
    CHECK_EQ(ui_menu_rows(UI_MENU_DESKTOP), 7);     /* 1.6a D2 (CHANGED): View, Sort by, Refresh, Paste, New, ... */
    /* 1.5 stage 15e (CHANGED): the apps Files, Console, About (was About, Console, Files), then Power... */
    CHECK(strcmp(ui_menu_label(UI_MENU_M, 0), "Files") == 0 && strcmp(ui_menu_label(UI_MENU_M, 4), "Power...") == 0);
    CHECK(strcmp(ui_menu_label(UI_MENU_M, 3), "Settings") == 0);    /* 1.6a S4c-2 */
    CHECK(strcmp(ui_menu_label(UI_MENU_M, 2), "About") == 0);
    /* 1.6a D2 (CHANGED): New Folder and New File are in New now; Refresh is row 2. */
    CHECK(strcmp(ui_menu_label(UI_MENU_DESKTOP, 0), "View") == 0);
    CHECK(strcmp(ui_menu_label(UI_MENU_DESKTOP, 1), "Sort by") == 0);
    CHECK(strcmp(ui_menu_label(UI_MENU_DESKTOP, 2), "Refresh") == 0);
    CHECK(strcmp(ui_menu_label(UI_MENU_DESKTOP, 3), "Paste") == 0);
    CHECK(strcmp(ui_menu_label(UI_MENU_DESKTOP, 4), "New") == 0);
    CHECK(strcmp(ui_menu_label(UI_MENU_DESKTOP, 5), "Open Console") == 0);
    CHECK(strcmp(ui_menu_label(UI_MENU_DESKTOP, 6), "About Madire OS") == 0);
    CHECK_EQ(ui_menu_action(UI_MENU_M, 0), UI_MENU_FILES);     /* 1.5 stage 15e (CHANGED): Files first */
    CHECK_EQ(ui_menu_action(UI_MENU_M, 1), UI_MENU_CONSOLE);
    CHECK_EQ(ui_menu_action(UI_MENU_M, 2), UI_MENU_ABOUT);
    CHECK_EQ(ui_menu_action(UI_MENU_M, 3), UI_MENU_SETTINGS);      /* 1.6a S4c-2 */
    CHECK_EQ(ui_menu_action(UI_MENU_M, 4), UI_MENU_POWER);         /* 1.6a S4c-2 (CHANGED): row 3 -> 4 */
    /* 1.6a D2 (CHANGED): the submenus' rows, the others moved. */
    CHECK_EQ(ui_menu_action(UI_MENU_DESKTOP, 0), UI_MENU_S_VIEW);
    CHECK_EQ(ui_menu_action(UI_MENU_DESKTOP, 1), UI_MENU_S_SORT);
    CHECK_EQ(ui_menu_action(UI_MENU_DESKTOP, 2), UI_MENU_F_REFRESH);
    CHECK_EQ(ui_menu_action(UI_MENU_DESKTOP, 3), UI_MENU_F_PASTE);
    CHECK_EQ(ui_menu_action(UI_MENU_DESKTOP, 4), UI_MENU_S_NEW);
    CHECK_EQ(ui_menu_action(UI_MENU_DESKTOP, 5), UI_MENU_CONSOLE);
    CHECK_EQ(ui_menu_action(UI_MENU_DESKTOP, 6), UI_MENU_ABOUT);
    CHECK_EQ(ui_menu_action(UI_MENU_DESKTOP, 7), UI_MENU_NONE);
    CHECK_EQ(ui_menu_icon(UI_MENU_M, 0), UI_ICON_OPEN);       /* 1.5 stage 15e (CHANGED): Files first */
    CHECK_EQ(ui_menu_icon(UI_MENU_M, 3), UI_ICON_SETTINGS);        /* 1.6a S4c-2 */
    CHECK_EQ(ui_menu_icon(UI_MENU_M, 4), UI_ICON_POWER);           /* 1.6a S4c-2 (CHANGED): row 3 -> 4 */
    CHECK_EQ(ui_menu_icon(UI_MENU_DESKTOP, 5), UI_ICON_CONSOLE);   /* 1.6a D2 (CHANGED): row 5, Refresh row 2 */
    CHECK_EQ(ui_menu_icon(UI_MENU_DESKTOP, 2), UI_ICON_NONE);
    CHECK_EQ(ui_menu_icon(UI_MENU_M, 5), UI_ICON_NONE);
    CHECK(strcmp(ui_menu_hint(UI_MENU_DESKTOP, 3), "Ctrl+V") == 0 && strcmp(ui_menu_hint(UI_MENU_DESKTOP, 2), "F5") == 0);
    CHECK(ui_menu_hint(UI_MENU_DESKTOP, 5) == 0 && ui_menu_hint(UI_MENU_M, 2) == 0);
    /* 1.5 stage 15e: the M panel's rows (its tiles, then Power...), each
     * row's action; the tiles as drawn without the caller's. */
    /* 1.6a R4-3 (CHANGED): All apps is the row after Power... (tiles + 1):
     * 4 -> 5 rows with the three apps, 11 -> 12 with 10 tiles, 36 -> 37
     * live with 35. */
    struct ui_menu p;
    ui_menu_init(&p, UI_MENU_M, 4, ui_menu_place_m(4, 1024, 728, UI_MPANEL_MEDIUM));
    CHECK_EQ(p.tiles, 4);                               /* 1.6a S4c-2 (CHANGED): four apps, 6 rows; Settings row 3 */
    CHECK(p.psize == UI_MPANEL_MEDIUM && p.pstyle == UI_MPANEL_GRID && !p.query && p.match == 0 && !p.field);
    CHECK_EQ(ui_menu_count(&p), 6);
    p.tiles = 10;
    CHECK_EQ(ui_menu_count(&p), 12);
    CHECK_EQ(ui_menu_row_action(&p, 0), UI_MENU_FILES);
    CHECK_EQ(ui_menu_row_action(&p, 2), UI_MENU_ABOUT);
    CHECK_EQ(ui_menu_row_action(&p, 3), UI_MENU_SETTINGS);
    CHECK_EQ(ui_menu_row_action(&p, 4), UI_MENU_M_TILE);
    CHECK_EQ(ui_menu_row_action(&p, 9), UI_MENU_M_TILE);
    CHECK_EQ(ui_menu_row_action(&p, 10), UI_MENU_POWER);
    CHECK_EQ(ui_menu_row_action(&p, 11), UI_MENU_M_ALL);
    CHECK_EQ(ui_menu_row_action(&p, 12), UI_MENU_NONE);
    CHECK_EQ(ui_menu_row_action(&p, -1), UI_MENU_NONE);
    p.tiles = 35;                                       /* every row live, past 16 too */
    CHECK(ui_menu_row_live(&p, 20) && ui_menu_row_live(&p, 34) && ui_menu_row_live(&p, 35) && ui_menu_row_live(&p, 36));
    CHECK(!ui_menu_row_live(&p, 37) && !ui_menu_row_live(&p, -1));
    CHECK_EQ(ui_menu_row_action(&p, 34), UI_MENU_M_TILE);
    CHECK_EQ(ui_menu_row_action(&p, 35), UI_MENU_POWER);
    CHECK_EQ(ui_menu_row_action(&p, 36), UI_MENU_M_ALL);
    p.greyed = 0xFFFF;                                  /* greyed bits mean nothing to the panel */
    CHECK(ui_menu_row_live(&p, 0));
    p.greyed = 0;
    p.tiles = 10;
    /* 1.6a R4-3 (CHANGED): the apps' tiles take the taskbar's icons and
     * colours (Files: the folder, was the open icon; R4-2c's C7.3). */
    struct ui_menu_tile a0 = ui_menu_app_tile(0), a1 = ui_menu_app_tile(1), a2 = ui_menu_app_tile(2);
    struct ui_menu_tile a3 = ui_menu_app_tile(3);
    CHECK(strcmp(a0.label, "Files") == 0 && a0.icon == UI_ICON_FOLDER && a0.tile == UI_TILE_FILES);
    CHECK(strcmp(a1.label, "Console") == 0 && a1.icon == UI_ICON_CONSOLE && a1.tile == UI_TILE_CONSOLE);
    CHECK(strcmp(a2.label, "About") == 0 && a2.icon == UI_ICON_ABOUT && a2.tile == UI_TILE_ABOUT);
    /* 1.6a S4c-2 (CHANGED): tile 3 is Settings; past the apps (4) nothing, as tile 3 was. */
    struct ui_menu_tile a4 = ui_menu_app_tile(4);
    CHECK(strcmp(a3.label, "Settings") == 0 && a3.icon == UI_ICON_SETTINGS && a3.tile == UI_TILE_SETTINGS);
    CHECK(strcmp(a4.label, "") == 0 && a4.icon == UI_ICON_NONE && a4.tile == 0);
    /* The tiles' menus. */
    /* 1.5 stage 15f (CHANGED, note (17)(e)): Pin to taskbar after a divider: 44 -> 89 dp, 1 -> 2 rows. */
    ui_menu_size(UI_MENU_M_APP, 4, &w, &h);
    CHECK(w == 264 && h == 89 && ui_menu_rows(UI_MENU_M_APP) == 2);
    CHECK(strcmp(ui_menu_label(UI_MENU_M_APP, 1), "Pin to taskbar") == 0 && ui_menu_hint(UI_MENU_M_APP, 1) == 0);
    CHECK_EQ(ui_menu_action(UI_MENU_M_APP, 1), UI_MENU_TPIN);
    CHECK_EQ(ui_menu_icon(UI_MENU_M_APP, 1), UI_ICON_PIN);         /* 1.5 stage 15f: the pin */
    CHECK_EQ(ui_menu_icon_alt(UI_MENU_M_APP, 1, 0x002), UI_ICON_UNPIN);
    CHECK_EQ(ui_menu_icon_alt(UI_MENU_M_APP, 0, 0x002), UI_ICON_OPEN);     /* no alternative: its own */
    CHECK(strcmp(ui_menu_label_alt(UI_MENU_M_APP, 1, 0x002), "Unpin from taskbar") == 0);
    CHECK(strcmp(ui_menu_label(UI_MENU_M_APP, 0), "Open") == 0 && strcmp(ui_menu_hint(UI_MENU_M_APP, 0), "Enter") == 0);
    CHECK_EQ(ui_menu_action(UI_MENU_M_APP, 0), UI_MENU_F_OPEN);
    ui_menu_size(UI_MENU_M_PIN, 4, &w, &h);
    CHECK(w == 264 && h == 161 && ui_menu_rows(UI_MENU_M_PIN) == 4);     /* 1.5 stage 15f (CHANGED): 125 -> 161, 3 -> 4 */
    CHECK(strcmp(ui_menu_label(UI_MENU_M_PIN, 3), "Pin to taskbar") == 0);
    CHECK_EQ(ui_menu_action(UI_MENU_M_PIN, 3), UI_MENU_TPIN);
    CHECK(strcmp(ui_menu_label_alt(UI_MENU_M_PIN, 3, 0x008), "Unpin from taskbar") == 0);
    CHECK(strcmp(ui_menu_label(UI_MENU_M_PIN, 1), "Copy as path") == 0);
    CHECK(strcmp(ui_menu_label(UI_MENU_M_PIN, 2), "Unpin from M panel") == 0);
    CHECK_EQ(ui_menu_action(UI_MENU_M_PIN, 0), UI_MENU_F_OPEN);
    CHECK_EQ(ui_menu_action(UI_MENU_M_PIN, 1), UI_MENU_F_COPY_PATH);
    CHECK_EQ(ui_menu_action(UI_MENU_M_PIN, 2), UI_MENU_UNPIN);
    struct ui_menu q;
    ui_menu_init(&q, UI_MENU_M_PIN, 4, (struct rect){ 100, 100, 264, 161 });
    CHECK(same_rect(ui_menu_row_rect(&q, 2), 101, 185, 262, 36));
    CHECK(same_rect(ui_menu_row_rect(&q, 3), 101, 221, 262, 36));
    CHECK_EQ(ui_menu_row_action(&q, 3), UI_MENU_TPIN);
    q.alt = 0x008;
    CHECK_EQ(ui_menu_row_action(&q, 3), UI_MENU_TUNPIN);
    q.alt = 0;
    CHECK_EQ(ui_menu_row_at(&q, 200, 182), -1);     /* the divider at 80 dp */
}

static void test_placement(void)
{
    /* 1.5 stage 15b (CHANGED): the menus' new sizes, the same rules. 1.5
     * stage 15e (CHANGED): the M panel (640 x 720 dp, or as tall as fits),
     * the M menu's rules (8 dp from the left, 8 dp above the taskbar; and
     * 8 dp below the screen's top when it is cut to fit). 1.6a R4-3
     * (CHANGED; the owner's Q1): centred across the screen (8 dp from the
     * left -> (width - w) / 2, kept 8 dp inside both sides, the left side
     * first), each size; 8 dp above the taskbar as before. */
    CHECK(same_rect(ui_menu_place_m(4, 1024, 728, UI_MPANEL_MEDIUM), 232, 48, 560, 672));
    CHECK(same_rect(ui_menu_place_m(8, 2560, 1360, UI_MPANEL_MEDIUM), 720, 16, 1120, 1328));
    CHECK(same_rect(ui_menu_place_m(4, 1024, 100, UI_MPANEL_MEDIUM), 232, 8, 560, 84));   /* never above the screen */
    CHECK(same_rect(ui_menu_place_panel(4, 1024, 1000, UI_MPANEL_MEDIUM), 232, 320, 560, 672));
    CHECK(same_rect(ui_menu_place_panel(4, 800, 560, UI_MPANEL_MEDIUM), 120, 8, 560, 544));
    CHECK(same_rect(ui_menu_place_panel(4, 1024, 728, UI_MPANEL_SMALL), 272, 160, 480, 560));
    CHECK(same_rect(ui_menu_place_panel(4, 800, 560, UI_MPANEL_LARGE), 80, 8, 640, 544));
    CHECK(same_rect(ui_menu_place_panel(4, 570, 560, UI_MPANEL_MEDIUM), 8, 8, 560, 544));     /* 8 dp from the left */
    CHECK(same_rect(ui_menu_place_panel(4, 400, 560, UI_MPANEL_MEDIUM), 8, 8, 560, 544));     /* wider than the screen */
    CHECK(same_rect(ui_menu_place_panel(4, 600, 560, UI_MPANEL_MEDIUM), 20, 8, 560, 544));
    /* 1.6a D2 (CHANGED): 278 dp high (was 242). */
    CHECK(same_rect(ui_menu_place_at(4, 1024, 728, 10, 20), 10, 20, 264, 278));
    CHECK(same_rect(ui_menu_place_at(4, 1024, 728, 900, 20), 760, 20, 264, 278));  /* moved left */
    CHECK(same_rect(ui_menu_place_at(4, 1024, 728, 10, 700), 10, 450, 264, 278));  /* moved up, above the taskbar */
    CHECK(same_rect(ui_menu_place_at(4, 1024, 728, 1023, 727), 760, 450, 264, 278));
    CHECK(same_rect(ui_menu_place_at(4, 200, 60, 150, 50), 0, 0, 264, 278));      /* never past 0 */
    CHECK(same_rect(ui_menu_place_at(5, 800, 550, 700, 500), 470, 202, 330, 348));
}

static void test_rows_hit(void)
{
    struct ui_menu m;
    ui_menu_init(&m, UI_MENU_M, 4, ui_menu_place_m(4, 1024, 728, UI_MPANEL_MEDIUM));
    CHECK(m.sel == -1 && !m.ring);
    /* 1.5 stage 15b (CHANGED): the M menu at (8, 502), its four rows. 1.5
     * stage 15e (CHANGED; the owner's decisions, 2026-12-07: Windows 11's
     * size, pages): the M panel at (8, 8) 640 x 712. 1.6a R4-3 (CHANGED;
     * the owner's Q1-Q9): the Medium panel at (232, 48) 560 x 672, its
     * parts top-down (style 1, Grid): the search part 80 dp (its field
     * 512 x 40 from (24, 24) dp, shown only with search on), the heading
     * row 40 dp (All apps 112 x 32 dp at its right, 24 dp in), the grid
     * (the rest: 448 dp here), the page dots 40 dp, the footer 64 dp
     * (Power... 144 x 40 dp, 16 dp in from the right, 12 dp down); the
     * tiles 84 x 84 dp, 6 a row centred (28 dp in), 5 rows a page here. */
    CHECK(same_rect(ui_menu_panel_part(&m, UI_MPP_SEARCH), 232, 48, 560, 80));
    CHECK(same_rect(ui_menu_panel_part(&m, UI_MPP_HEADING), 232, 128, 560, 40));
    CHECK(same_rect(ui_menu_panel_part(&m, UI_MPP_GRID), 232, 168, 560, 448));
    CHECK(same_rect(ui_menu_panel_part(&m, UI_MPP_DOTS), 232, 616, 560, 40));
    CHECK(same_rect(ui_menu_panel_part(&m, UI_MPP_FOOTER), 232, 656, 560, 64));
    CHECK(ui_rect_empty(ui_menu_panel_part(&m, UI_MPP_NONE)));
    CHECK(ui_rect_empty(ui_menu_panel_field(&m)));              /* search off: no field */
    CHECK(same_rect(ui_menu_panel_area(&m), 232, 168, 560, 448));
    CHECK(ui_menu_panel_fit(&m) == 5 && ui_menu_panel_per_page(&m) == 30 && ui_menu_panel_pages(&m) == 1);
    CHECK(same_rect(ui_menu_row_rect(&m, 0), 260, 168, 84, 84));
    CHECK(same_rect(ui_menu_row_rect(&m, 1), 344, 168, 84, 84));
    CHECK(same_rect(ui_menu_row_rect(&m, 2), 428, 168, 84, 84));
    /* 1.6a S4c-2 (CHANGED, this block): Settings is tile 3, at (512, 168);
     * Power... row 3 -> 4, All apps 4 -> 5, the first empty place the fifth. */
    CHECK(same_rect(ui_menu_row_rect(&m, 3), 512, 168, 84, 84));           /* Settings */
    CHECK(same_rect(ui_menu_row_rect(&m, 4), 632, 668, 144, 40));          /* Power... */
    CHECK(same_rect(ui_menu_row_rect(&m, 5), 656, 128, 112, 32));          /* All apps */
    CHECK(ui_rect_empty(ui_menu_row_rect(&m, 6)));
    CHECK(ui_rect_empty(ui_menu_row_rect(&m, -1)));
    CHECK_EQ(ui_menu_row_at(&m, 261, 200), 0);
    CHECK_EQ(ui_menu_row_at(&m, 343, 200), 0);
    CHECK_EQ(ui_menu_row_at(&m, 344, 200), 1);
    CHECK_EQ(ui_menu_row_at(&m, 500, 200), 2);
    CHECK_EQ(ui_menu_row_at(&m, 520, 200), 3);
    CHECK_EQ(ui_menu_row_at(&m, 604, 200), -1);     /* no fifth tile */
    CHECK_EQ(ui_menu_row_at(&m, 700, 690), 4);
    CHECK_EQ(ui_menu_row_at(&m, 700, 140), 5);
    CHECK_EQ(ui_menu_row_at(&m, 655, 140), -1);     /* the heading "Pinned" */
    CHECK_EQ(ui_menu_row_at(&m, 700, 160), -1);     /* below All apps */
    CHECK_EQ(ui_menu_row_at(&m, 300, 90), -1);      /* the search part */
    CHECK_EQ(ui_menu_row_at(&m, 300, 140), -1);
    CHECK_EQ(ui_menu_row_at(&m, 300, 660), -1);     /* the footer's divider */
    CHECK_EQ(ui_menu_row_at(&m, 259, 200), -1);     /* the grid's left margin */
    CHECK_EQ(ui_menu_row_at(&m, 631, 690), -1);
    CHECK_EQ(ui_menu_row_at(&m, 775, 690), 4);
    CHECK_EQ(ui_menu_row_at(&m, 776, 690), -1);
    CHECK_EQ(ui_menu_row_at(&m, 700, 708), -1);     /* below Power... */
    CHECK_EQ(ui_menu_row_at(&m, 100, 700), -1);     /* outside */
    CHECK_EQ(ui_menu_panel_dot_at(&m, 504, 630), -1);  /* one page: no dots */
    /* 1.5 stage 15e: 10 tiles, two rows: tile 6 starts the second; the panel keeps its size. */
    struct ui_menu g;
    ui_menu_init(&g, UI_MENU_M, 4, ui_menu_place_panel(4, 1024, 728, UI_MPANEL_MEDIUM));
    g.tiles = 10;
    CHECK(same_rect(ui_menu_row_rect(&g, 6), 260, 252, 84, 84));
    CHECK(same_rect(ui_menu_row_rect(&g, 5), 680, 168, 84, 84));
    CHECK(same_rect(ui_menu_row_rect(&g, 10), 632, 668, 144, 40));
    CHECK(same_rect(ui_menu_row_rect(&g, 11), 656, 128, 112, 32));
    CHECK_EQ(ui_menu_row_at(&g, 350, 260), 7);
    /* 1.6a R4-3: Small and Large: their cells, the grid centred, the parts
     * the same heights; Large cut to 544 at 800 x 600. */
    struct ui_menu sz;
    ui_menu_init(&sz, UI_MENU_M, 4, ui_menu_place_panel(4, 1024, 728, UI_MPANEL_SMALL));
    sz.psize = UI_MPANEL_SMALL;
    CHECK(same_rect(ui_menu_panel_area(&sz), 272, 280, 480, 336));         /* 160 + 120 .. 720 - 104 */
    CHECK(ui_menu_panel_fit(&sz) == 4);                                   /* 4 x 76 = 304; 5 x 76 = 380 */
    CHECK(same_rect(ui_menu_row_rect(&sz, 1), 272 + 24 + 72, 280, 72, 76));     /* (480 - 432) / 2 = 24 */
    /* 1.6a S4c-2 (CHANGED): Power... 3 -> 4, All apps 4 -> 5. */
    CHECK(same_rect(ui_menu_row_rect(&sz, 4), 272 + 480 - 16 - 144, 656 + 12, 144, 40));
    CHECK(same_rect(ui_menu_row_rect(&sz, 5), 272 + 480 - 24 - 112, 240, 112, 32));
    ui_menu_init(&sz, UI_MENU_M, 4, ui_menu_place_panel(4, 800, 560, UI_MPANEL_LARGE));
    sz.psize = UI_MPANEL_LARGE;
    CHECK(same_rect(sz.r, 80, 8, 640, 544));
    CHECK(same_rect(ui_menu_panel_area(&sz), 80, 128, 640, 320));
    CHECK(ui_menu_panel_fit(&sz) == 3);                                   /* 3 x 88 = 264 */
    CHECK(same_rect(ui_menu_row_rect(&sz, 0), 80 + 32, 128, 96, 88));      /* (640 - 576) / 2 = 32 */
    /* 1.5 stage 15e (the owner's decision, 2026-12-07: pages, as Windows 11
     * does for pinned apps): at 800 x 600 the panel is 544 tall, its grid
     * 344: 3 whole rows, 18 tiles a page; 35 tiles take 2 pages. A tile on
     * another page is no row; no tile is shown cut; the page dots' cells
     * (16 x 40 dp) centred across under the grid; at 1024 x 768 the full
     * panel takes 2 pages of 30. 1.6a R4-3 (CHANGED): the Medium panel at
     * (120, 8) 560 x 544, its grid 320 from 128: 3 rows of 84; the dots'
     * cells 16 x 40 dp from 264 dp across (560 - 32) / 2, from 448. */
    struct ui_menu sm;
    ui_menu_init(&sm, UI_MENU_M, 4, ui_menu_place_panel(4, 800, 560, UI_MPANEL_MEDIUM));
    sm.tiles = 35;
    CHECK(same_rect(ui_menu_panel_area(&sm), 120, 128, 560, 320));
    CHECK(ui_menu_panel_fit(&sm) == 3 && ui_menu_panel_per_page(&sm) == 18 && ui_menu_panel_pages(&sm) == 2);
    CHECK(ui_menu_panel_page_of(&sm, 17) == 0 && ui_menu_panel_page_of(&sm, 18) == 1);
    CHECK(ui_menu_panel_page_of(&sm, 34) == 1 && ui_menu_panel_page_of(&sm, 35) == -1);
    CHECK(same_rect(ui_menu_row_rect(&sm, 17), 568, 296, 84, 84));         /* page 1's last: wholly shown */
    CHECK(ui_rect_empty(ui_menu_row_rect(&sm, 18)));                        /* on page 2 */
    CHECK(same_rect(ui_menu_row_rect(&sm, 35), 520, 500, 144, 40));        /* Power... always shown */
    CHECK(same_rect(ui_menu_row_rect(&sm, 36), 544, 88, 112, 32));         /* All apps always shown */
    CHECK(ui_menu_panel_dot_at(&sm, 392, 460) == 0 && ui_menu_panel_dot_at(&sm, 405, 460) == 1);
    CHECK(ui_menu_panel_dot_at(&sm, 383, 460) == -1 && ui_menu_panel_dot_at(&sm, 416, 460) == -1);
    CHECK(ui_menu_panel_dot_at(&sm, 392, 447) == -1 && ui_menu_panel_dot_at(&sm, 392, 488) == -1);
    CHECK(ui_menu_panel_turn(&sm, 1) && sm.page == 1);
    CHECK(ui_rect_empty(ui_menu_row_rect(&sm, 0)));                         /* on page 1 */
    CHECK(same_rect(ui_menu_row_rect(&sm, 18), 148, 128, 84, 84));
    CHECK(same_rect(ui_menu_row_rect(&sm, 34), 484, 296, 84, 84));
    CHECK_EQ(ui_menu_row_at(&sm, 150, 140), 18);
    CHECK(!ui_menu_panel_turn(&sm, 1) && !ui_menu_panel_turn(&sm, 5) && sm.page == 1);    /* no page 3 */
    CHECK(ui_menu_panel_turn(&sm, -2) && sm.page == 0);
    struct ui_menu fm;
    ui_menu_init(&fm, UI_MENU_M, 4, ui_menu_place_panel(4, 1024, 728, UI_MPANEL_MEDIUM));
    fm.tiles = 35;
    CHECK(ui_menu_panel_pages(&fm) == 2 && ui_menu_panel_page_of(&fm, 29) == 0 && ui_menu_panel_page_of(&fm, 30) == 1);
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
    ui_menu_init(&m, UI_MENU_M, 4, ui_menu_place_m(4, 1024, 728, UI_MPANEL_MEDIUM));
    /* 1.5 stage 15b (CHANGED): four rows in the M menu, six in the desktop
     * menu. 1.5 stage 15e: the M panel's three tiles and Power..., the same.
     * 1.6a R4-3 (CHANGED): and All apps, row 4 (ui_menu_next is not the
     * panel's keys, ui_menu_grid_move is: this proves the row count only).
     * 1.6a S4c-2 (CHANGED): six rows with Settings, the last 4 -> 5. */
    CHECK_EQ(ui_menu_next(&m, 1), 0);
    CHECK_EQ(ui_menu_next(&m, -1), 5);
    m.sel = 0;
    CHECK_EQ(ui_menu_next(&m, 1), 1);
    CHECK_EQ(ui_menu_next(&m, -1), 5);              /* wraps */
    m.sel = 5;
    CHECK_EQ(ui_menu_next(&m, 1), 0);
    CHECK_EQ(ui_menu_next(&m, -1), 4);
    /* 1.5 stage 15e: the M panel's grid (10 tiles in two rows of 6, Power... row 10). */
    m.tiles = 10;
    m.sel = -1;
    CHECK_EQ(ui_menu_grid_move(&m, 1, 0), 0);       /* nothing selected: the first tile */
    m.sel = 0;
    CHECK_EQ(ui_menu_grid_move(&m, 1, 0), 1);
    CHECK_EQ(ui_menu_grid_move(&m, -1, 0), 10);     /* Left from the first: Power... */
    m.sel = 10;
    CHECK_EQ(ui_menu_grid_move(&m, 1, 0), 0);       /* Right from Power...: the first */
    CHECK_EQ(ui_menu_grid_move(&m, 0, 1), 0);       /* Down from Power...: the first */
    CHECK_EQ(ui_menu_grid_move(&m, 0, -1), 9);      /* Up from Power...: the last */
    m.sel = 2;
    CHECK_EQ(ui_menu_grid_move(&m, 0, 1), 8);
    m.sel = 5;
    CHECK_EQ(ui_menu_grid_move(&m, 0, 1), 10);      /* no tile below: Power... */
    m.sel = 9;
    CHECK_EQ(ui_menu_grid_move(&m, 0, -1), 3);
    m.sel = 1;
    CHECK_EQ(ui_menu_grid_move(&m, 0, -1), 10);     /* Up from the first row: Power... */
    /* 1.6a R4-3: with search on (a query, even empty) Up from the first
     * row is the field; All apps selected moves as nothing selected. */
    m.query = "";
    CHECK_EQ(ui_menu_grid_move(&m, 0, -1), UI_MENU_GRID_TO_FIELD);
    m.sel = 7;
    CHECK_EQ(ui_menu_grid_move(&m, 0, -1), 1);
    m.sel = 11;                                     /* All apps */
    CHECK_EQ(ui_menu_grid_move(&m, 0, 1), 0);
    m.sel = 10;
    CHECK_EQ(ui_menu_grid_move(&m, 0, -1), 9);      /* Up from Power...: the last, as before */
    struct ui_menu d;
    ui_menu_init(&d, UI_MENU_DESKTOP, 4, ui_menu_place_at(4, 1024, 728, 0, 0));
    d.sel = 6;                                      /* 1.6a D2 (CHANGED): 7 rows (was 6) */
    CHECK_EQ(ui_menu_next(&d, 1), 0);               /* wraps */
    CHECK_EQ(ui_menu_next(&d, -1), 5);
    d.greyed = 0x07;                                /* the first three rows greyed */
    d.sel = -1;
    CHECK_EQ(ui_menu_next(&d, 1), 3);
    CHECK_EQ(ui_menu_next(&d, -1), 6);
}

/* 1.6a R4-3: the M panel's search (the owner's GO: app names only,
 * word-start matching, any case; pins never match): the matches, the
 * tiles shown in their places, the page back to 0, the field's rectangle,
 * and the keys over the tiles shown. Every literal by hand (T4). */
static void test_search(void)
{
    CHECK(ui_menu_name_matches("Console", "co"));
    CHECK(ui_menu_name_matches("Console", "CO"));
    CHECK(ui_menu_name_matches("Console", "Console"));
    CHECK(!ui_menu_name_matches("Console", "on"));             /* not at a word's start */
    CHECK(!ui_menu_name_matches("Console", "Consoles"));
    CHECK(ui_menu_name_matches("About Madire", "ma"));         /* the second word */
    CHECK(ui_menu_name_matches("About Madire", "about m"));    /* across the space */
    CHECK(!ui_menu_name_matches("About Madire", "bout"));
    CHECK(!ui_menu_name_matches("Files", ""));
    CHECK(!ui_menu_name_matches("Files", 0) && !ui_menu_name_matches(0, "f"));
    struct ui_menu m;
    ui_menu_init(&m, UI_MENU_M, 4, ui_menu_place_m(4, 1024, 728, UI_MPANEL_MEDIUM));
    CHECK(!ui_menu_panel_searching(&m));
    CHECK(ui_rect_empty(ui_menu_panel_field(&m)));
    ui_menu_panel_search(&m, "");                       /* search on, nothing typed */
    CHECK(!ui_menu_panel_searching(&m) && m.match == 0 && ui_menu_panel_shown(&m) == 4);
    /* 1.6a S4c-2 (CHANGED here and below): 3 -> 4 apps; Power... 3 -> 4, All apps 4 -> 5. */
    CHECK(same_rect(ui_menu_panel_field(&m), 256, 72, 512, 40));
    ui_menu_panel_search(&m, "co");
    CHECK(ui_menu_panel_searching(&m) && m.match == 0x2 && ui_menu_panel_shown(&m) == 1);
    CHECK_EQ(ui_menu_panel_first(&m), 1);
    CHECK(ui_rect_empty(ui_menu_row_rect(&m, 0)) && ui_rect_empty(ui_menu_row_rect(&m, 2)));
    CHECK(same_rect(ui_menu_row_rect(&m, 1), 260, 168, 84, 84));          /* Console in the first place */
    CHECK_EQ(ui_menu_row_at(&m, 300, 200), 1);
    CHECK(same_rect(ui_menu_row_rect(&m, 4), 632, 668, 144, 40));         /* Power... and All apps stay */
    CHECK(same_rect(ui_menu_row_rect(&m, 5), 656, 128, 112, 32));
    m.sel = 1;                                          /* the keys over the one tile shown */
    CHECK_EQ(ui_menu_grid_move(&m, 1, 0), 4);
    CHECK_EQ(ui_menu_grid_move(&m, -1, 0), 4);
    CHECK_EQ(ui_menu_grid_move(&m, 0, 1), 4);
    CHECK_EQ(ui_menu_grid_move(&m, 0, -1), UI_MENU_GRID_TO_FIELD);
    m.sel = 4;
    CHECK_EQ(ui_menu_grid_move(&m, 1, 0), 1);
    m.sel = 0;                                          /* a tile not shown: as nothing selected */
    CHECK_EQ(ui_menu_grid_move(&m, 1, 0), 1);
    ui_menu_panel_search(&m, "ABOUT");
    CHECK(m.match == 0x4 && ui_menu_panel_first(&m) == 2);
    ui_menu_panel_search(&m, "o");                      /* no app's word starts with o */
    CHECK(m.match == 0 && ui_menu_panel_shown(&m) == 0 && ui_menu_panel_first(&m) == -1);
    CHECK(ui_menu_panel_pages(&m) == 1);
    m.sel = -1;
    CHECK_EQ(ui_menu_grid_move(&m, 0, 1), 4);           /* nothing shown: Power... */
    ui_menu_panel_search(&m, "s");                      /* 1.6a S4c-2: Settings */
    CHECK(m.match == 0x8 && ui_menu_panel_first(&m) == 3);
    /* Pins never match; the page goes back to 0 while searching, and the
     * tiles' pages come back when the search is cleared. */
    m.tiles = 35;
    m.page = 1;
    ui_menu_panel_search(&m, "f");
    CHECK(m.match == 0x1 && m.page == 0 && ui_menu_panel_pages(&m) == 1);
    CHECK_EQ(ui_menu_panel_page_of(&m, 0), 0);
    CHECK_EQ(ui_menu_panel_page_of(&m, 30), -1);
    ui_menu_panel_search(&m, "");
    CHECK(ui_menu_panel_pages(&m) == 2 && ui_menu_panel_page_of(&m, 30) == 1);
    ui_menu_panel_search(&m, 0);                        /* search off (no memory): no field */
    CHECK(ui_rect_empty(ui_menu_panel_field(&m)) && !ui_menu_panel_searching(&m));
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

static int count_in(struct surface *u, struct rect r, uint32_t rgb);     /* 1.5 stage 15e: below */

static void test_picture(void)
{
    struct ui_fonts f = fonts_for(4);
    struct surface s = screen(1024, 768, 4);
    struct ui_canvas c;
    ui_canvas_init(&c, &s);
    struct ui_menu m;
    ui_menu_init(&m, UI_MENU_M, 4, ui_menu_place_m(4, 1024, 728, UI_MPANEL_MEDIUM));
    m.sel = 1;
    m.ring = true;
    CHECK(ui_menu_scratch(4, 1024, 768) <= UI_ABOUT_SCRATCH);
    CHECK(ui_menu_draw(&c, &m, &f, scratch, UI_ABOUT_SCRATCH));
    /* 1.5 stage 15b (CHANGED): the M menu at (8, 502), Console (row 1) from
     * 599. 1.5 stage 15e (CHANGED): the M panel at (8, 8) 640 x 712.
     * 1.6a R4-3 (CHANGED; the owner's Q1-Q9): the Medium panel at (232,
     * 48) 560 x 672 in surface.window (no glass given: the plain fill at
     * full strength), radius 18; no header row (Q8); search off: no field;
     * the heading "Pinned" (bold) at (24, 88) dp, All apps (its text and
     * chevron, right-aligned) in (424, 80) 112 x 32 dp; Console (tile 1)
     * at (112, 120) dp 84 x 84: its plate inset 2 dp (radius 8), the ring
     * at its edge (radius 10, 2 dp), its tile 44 dp in the console colour
     * 6 dp down; Files' tile in its own colour, its label (small) below;
     * the footer's divider at H - 64, the avatar (accent) and "user",
     * Power...; no page dots (one page). */
    CHECK_EQ(surface_get(&s, 232, 48), UI_BG_DEEP);            /* outside the rounded corner */
    CHECK_EQ(surface_get(&s, 500, 48), UI_BORDER_PANEL);       /* the edge */
    CHECK_EQ(surface_get(&s, 500, 60), UI_SURFACE_WINDOW);     /* the search part, no field */
    CHECK_EQ(surface_get(&s, 500, 90), UI_SURFACE_WINDOW);
    CHECK(count_in(&s, (struct rect){ 256, 136, 48, 16 }, UI_TEXT) > 0);   /* the heading "Pinned" */
    CHECK_EQ(count_in(&s, (struct rect){ 256, 120, 48, 16 }, UI_TEXT), 0);
    CHECK(count_in(&s, (struct rect){ 740, 136, 16, 16 }, UI_SURFACE_WINDOW) < 256);  /* All apps' chevron (aa) */
    CHECK_EQ(count_in(&s, (struct rect){ 760, 136, 8, 16 }, UI_SURFACE_WINDOW), 128);  /* ... 12 dp from the right */
    CHECK(count_in(&s, (struct rect){ 672, 136, 64, 16 }, UI_TEXT) > 0);   /* ... its text */
    CHECK_EQ(count_in(&s, (struct rect){ 600, 136, 64, 16 }, UI_TEXT), 0);
    CHECK_EQ(surface_get(&s, 348, 210), UI_SURFACE_ACTIVE);    /* the selected tile's plate */
    CHECK_EQ(surface_get(&s, 344, 210), UI_ACCENT);            /* the focus ring's left side */
    CHECK_EQ(surface_get(&s, 386, 168), UI_ACCENT);            /* ... its top */
    CHECK_EQ(surface_get(&s, 386, 171), UI_SURFACE_ACTIVE);
    CHECK_EQ(surface_get(&s, 367, 196), UI_TILE_CONSOLE);      /* Console's tile */
    CHECK_EQ(surface_get(&s, 262, 210), UI_SURFACE_WINDOW);    /* a tile not selected: no plate */
    CHECK_EQ(surface_get(&s, 283, 196), UI_TILE_FILES);        /* Files' tile */
    CHECK_EQ(surface_get(&s, 451, 196), UI_TILE_ABOUT);        /* About's tile */
    CHECK(count_in(&s, (struct rect){ 260, 224, 84, 16 }, UI_TEXT) > 0);   /* "Files" below its tile */
    CHECK(count_in(&s, (struct rect){ 260, 180, 84, 40 }, UI_TILE_ICON) > 0);  /* its white silhouette */
    CHECK_EQ(surface_get(&s, 500, 656), UI_BORDER);            /* the footer's divider */
    CHECK_EQ(surface_get(&s, 247, 656), UI_SURFACE_WINDOW);    /* ... 16 dp in */
    CHECK_EQ(surface_get(&s, 259, 688), UI_ACCENT);            /* the avatar */
    CHECK(count_in(&s, (struct rect){ 300, 680, 32, 16 }, UI_TEXT) > 0);   /* "user" */
    CHECK(count_in(&s, (struct rect){ 676, 680, 64, 16 }, UI_TEXT) > 0);   /* "Power..." */
    CHECK(count_in(&s, (struct rect){ 648, 680, 16, 16 }, UI_TEXT) > 0);   /* its icon */
    CHECK_EQ(surface_get(&s, 500, 400), UI_SURFACE_WINDOW);    /* the empty grid */
    CHECK_EQ(surface_get(&s, 512, 636), UI_SURFACE_WINDOW);    /* no page dots: one page */
    CHECK_EQ(surface_get(&s, 500, 719), UI_BORDER_PANEL);      /* the bottom edge */
    CHECK_EQ(surface_get(&s, 800, 400), UI_BG_DEEP);           /* beside it */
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
    CHECK_EQ(surface_get(&s, 386, 168), UI_SURFACE_WINDOW);    /* 1.6a R4-3 (CHANGED): the cell's edge */
    CHECK_EQ(surface_get(&s, 386, 171), UI_SURFACE_ACTIVE);
    /* 1.6a R4-3: the search field. Search on, nothing typed, not focused:
     * surface.side, a 1 dp text.muted2 edge, the placeholder in
     * text.muted2 40 dp in; "co" typed and focused: a 2 dp accent edge,
     * the text, the heading "Apps", Console in the first place, the
     * second place empty; no match: "No apps match" (muted) 24 dp into
     * the grid. */
    ui_menu_panel_search(&m, "");
    m.sel = -1;
    ui_menu_draw(&c, &m, &f, scratch, UI_ABOUT_SCRATCH);
    CHECK_EQ(surface_get(&s, 500, 72), UI_TEXT_MUTED2);
    CHECK_EQ(surface_get(&s, 500, 73), UI_SURFACE_SIDE);
    CHECK_EQ(surface_get(&s, 500, 90), UI_SURFACE_SIDE);
    CHECK(count_in(&s, (struct rect){ 296, 84, 88, 16 }, UI_TEXT_MUTED2) > 0);   /* "Search apps" */
    CHECK(count_in(&s, (struct rect){ 268, 84, 16, 16 }, UI_TEXT_MUTED) > 0);    /* the search icon */
    ui_menu_panel_search(&m, "co");
    m.field = true;
    ui_menu_draw(&c, &m, &f, scratch, UI_ABOUT_SCRATCH);
    CHECK_EQ(surface_get(&s, 500, 72), UI_ACCENT);
    CHECK_EQ(surface_get(&s, 500, 73), UI_ACCENT);
    CHECK_EQ(surface_get(&s, 500, 74), UI_SURFACE_SIDE);
    CHECK(count_in(&s, (struct rect){ 296, 84, 16, 16 }, UI_TEXT) > 0);          /* "co" */
    CHECK_EQ(count_in(&s, (struct rect){ 296, 84, 88, 16 }, UI_TEXT_MUTED2), 0);
    CHECK_EQ(surface_get(&s, 283, 196), UI_TILE_CONSOLE);      /* Console in the first place */
    CHECK_EQ(surface_get(&s, 367, 196), UI_SURFACE_WINDOW);    /* the second place empty */
    ui_menu_panel_search(&m, "zz");
    ui_menu_draw(&c, &m, &f, scratch, UI_ABOUT_SCRATCH);
    CHECK(count_in(&s, (struct rect){ 232, 192, 560, 16 }, UI_TEXT_MUTED) > 0);  /* "No apps match" */
    CHECK_EQ(surface_get(&s, 283, 196), UI_SURFACE_WINDOW);
    ui_menu_panel_search(&m, 0);
    m.field = false;
    struct ui_fonts f6 = fonts_for(6);
    struct surface u = screen(1280, 800, 3);
    struct ui_canvas cu;
    ui_canvas_init(&cu, &u);
    struct ui_menu d;
    ui_menu_init(&d, UI_MENU_DESKTOP, 6, ui_menu_place_at(6, 1280, 740, 1270, 730));
    CHECK(same_rect(d.r, 1280 - 396, 740 - 417, 396, 417));      /* 1.6a D2 (CHANGED): 264 x 278 dp (was 242) */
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

/* 1.6a R3: the Files header's "..." menu (UI_MENU_FILES_MORE), its rows as
 * ui_menu_more_set gives them: 36 dp from 4 dp; a divider 4 dp below the
 * row above and its row 5 dp below it (+ 9 dp); none above the first row;
 * at most four dividers (a fifth's row kept without it); at most
 * UI_MENU_ROWS_MAX rows; the height the last row's bottom + 4 dp; each
 * row's label, icon, action and hint; a ticked row drawn ticked. Every
 * literal by hand (T4). */
static void test_more_menu(void)
{
    static const struct ui_menu_more_row four[4] = {
        { "Cut", UI_ICON_CUT, UI_MENU_F_CUT, "Ctrl+X", true },      /* the first: no divider */
        { "Copy", UI_ICON_COPY, UI_MENU_F_COPY, "Ctrl+C", false },
        { "New File", UI_ICON_NEW_FILE, UI_MENU_F_NEW_FILE, 0, true },
        { "Show hidden files", UI_ICON_NONE, UI_MENU_F_HIDDEN, 0, true },
    };
    int32_t w = 0, h = 0;
    ui_menu_more_set(four, 4);
    /* rows at 4, 40; a divider at 80, row 2 at 85; a divider at 125, row 3
     * at 130; 130 + 36 + 4 = 170 */
    ui_menu_size(UI_MENU_FILES_MORE, 4, &w, &h);
    CHECK(w == 264 && h == 170);
    ui_menu_size(UI_MENU_FILES_MORE, 8, &w, &h);
    CHECK(w == 528 && h == 340);
    CHECK_EQ(ui_menu_rows(UI_MENU_FILES_MORE), 4);
    CHECK(strcmp(ui_menu_label(UI_MENU_FILES_MORE, 0), "Cut") == 0);
    CHECK(strcmp(ui_menu_label(UI_MENU_FILES_MORE, 3), "Show hidden files") == 0);
    CHECK(strcmp(ui_menu_hint(UI_MENU_FILES_MORE, 1), "Ctrl+C") == 0 && ui_menu_hint(UI_MENU_FILES_MORE, 2) == 0);
    CHECK_EQ(ui_menu_icon(UI_MENU_FILES_MORE, 2), UI_ICON_NEW_FILE);
    CHECK_EQ(ui_menu_action(UI_MENU_FILES_MORE, 0), UI_MENU_F_CUT);
    CHECK_EQ(ui_menu_action(UI_MENU_FILES_MORE, 3), UI_MENU_F_HIDDEN);
    CHECK_EQ(ui_menu_action(UI_MENU_FILES_MORE, 4), UI_MENU_NONE);
    struct ui_menu m;
    ui_menu_init(&m, UI_MENU_FILES_MORE, 4, (struct rect){ 100, 100, 264, 170 });
    CHECK(same_rect(ui_menu_row_rect(&m, 0), 101, 104, 262, 36));
    CHECK(same_rect(ui_menu_row_rect(&m, 1), 101, 140, 262, 36));
    CHECK(same_rect(ui_menu_row_rect(&m, 2), 101, 185, 262, 36));
    CHECK(same_rect(ui_menu_row_rect(&m, 3), 101, 230, 262, 36));
    CHECK_EQ(ui_menu_row_at(&m, 200, 182), -1);         /* the divider at 80 dp */
    CHECK_EQ(ui_menu_row_at(&m, 200, 227), -1);         /* the divider at 125 dp */
    CHECK_EQ(ui_menu_row_at(&m, 200, 190), 2);
    CHECK_EQ(ui_menu_row_at(&m, 200, 250), 3);
    CHECK_EQ(ui_menu_row_action(&m, 3), UI_MENU_F_HIDDEN);
    /* the ticked row: Show hidden files drawn ticked differs from unticked
     * in its row only */
    struct ui_fonts f = fonts_for(4);
    struct surface s = screen(1024, 768, 4), u = screen(1024, 768, 4);
    struct ui_canvas c, cu;
    ui_canvas_init(&c, &s);
    ui_canvas_init(&cu, &u);
    m.ticked = 1u << 3;
    CHECK(ui_menu_draw(&c, &m, &f, scratch, UI_ABOUT_SCRATCH));
    m.ticked = 0;
    CHECK(ui_menu_draw(&cu, &m, &f, scratch, UI_ABOUT_SCRATCH));
    int in_row = 0, out_row = 0;
    for (int32_t y = 100; y < 270; y++)
        for (int32_t x = 100; x < 364; x++)
            if (surface_get(&s, (uint32_t)x, (uint32_t)y) != surface_get(&u, (uint32_t)x, (uint32_t)y)) {
                if (y >= 230 && y < 266)
                    in_row++;
                else
                    out_row++;
            }
    CHECK(in_row > 0);
    CHECK_EQ(out_row, 0);
    /* six rows each asking for a divider: four dividers (rows 1-4), rows 5
     * and its neighbours kept: 4 + 4 * 45 = 184 for row 4, row 5 at 220,
     * 220 + 36 + 4 = 260 tall */
    static const struct ui_menu_more_row six[6] = {
        { "a", UI_ICON_NONE, UI_MENU_F_CUT, 0, true }, { "b", UI_ICON_NONE, UI_MENU_F_COPY, 0, true },
        { "c", UI_ICON_NONE, UI_MENU_F_PASTE, 0, true }, { "d", UI_ICON_NONE, UI_MENU_F_TRASH, 0, true },
        { "e", UI_ICON_NONE, UI_MENU_F_OPEN, 0, true }, { "f", UI_ICON_NONE, UI_MENU_F_RENAME, 0, true },
    };
    ui_menu_more_set(six, 6);
    CHECK_EQ(ui_menu_rows(UI_MENU_FILES_MORE), 6);
    ui_menu_size(UI_MENU_FILES_MORE, 4, &w, &h);
    CHECK(w == 264 && h == 260);
    CHECK_EQ(ui_menu_action(UI_MENU_FILES_MORE, 5), UI_MENU_F_RENAME);
    ui_menu_init(&m, UI_MENU_FILES_MORE, 4, (struct rect){ 100, 100, 264, 260 });
    CHECK(same_rect(ui_menu_row_rect(&m, 4), 101, 284, 262, 36));
    CHECK(same_rect(ui_menu_row_rect(&m, 5), 101, 320, 262, 36));
    /* more rows than UI_MENU_ROWS_MAX: the first UI_MENU_ROWS_MAX */
    static struct ui_menu_more_row many[UI_MENU_ROWS_MAX + 2];
    for (int i = 0; i < UI_MENU_ROWS_MAX + 2; i++)
        many[i] = (struct ui_menu_more_row){ "x", UI_ICON_NONE, i == UI_MENU_ROWS_MAX - 1 ? UI_MENU_F_VIEW : UI_MENU_F_CUT,
                                             0, false };
    ui_menu_more_set(many, UI_MENU_ROWS_MAX + 2);
    CHECK_EQ(ui_menu_rows(UI_MENU_FILES_MORE), UI_MENU_ROWS_MAX);
    CHECK_EQ(ui_menu_action(UI_MENU_FILES_MORE, UI_MENU_ROWS_MAX - 1), UI_MENU_F_VIEW);
    ui_menu_size(UI_MENU_FILES_MORE, 4, &w, &h);
    CHECK_EQ(h, 4 + UI_MENU_ROWS_MAX * 36 + 4);
    /* none: an empty menu, 8 dp tall */
    ui_menu_more_set(many, 0);
    CHECK_EQ(ui_menu_rows(UI_MENU_FILES_MORE), 0);
    ui_menu_size(UI_MENU_FILES_MORE, 4, &w, &h);
    CHECK_EQ(h, 8);
}

static void test_files_menus(void)
{
    int32_t w = 0, h = 0;
    /* 1.5 stage 15d (CHANGED): Copy as path, row 3: 287 -> 323 dp, the rows
     * after it one down. 1.5 stage 15e (CHANGED, note (17)(d)): Pin to M
     * panel, row 8 after a divider at 323 dp: 323 -> 368 dp. 1.5 stage 15f
     * (CHANGED, note (17)(e)): Pin to taskbar, row 9: 368 -> 404 dp. */
    ui_menu_size(UI_MENU_FILES_ITEM, 4, &w, &h);
    CHECK(w == 264 && h == 404);
    ui_menu_size(UI_MENU_FILES_ITEM, 8, &w, &h);
    CHECK(w == 528 && h == 808);
    ui_menu_size(UI_MENU_FILES_SPACE, 4, &w, &h);
    CHECK(w == 264 && h == 206);        /* 1.5 stage 15b (CHANGED): Refresh, 170 -> 206 dp */
    ui_menu_size(UI_MENU_TRASH_ITEM, 4, &w, &h);
    CHECK(w == 264 && h == 134);
    ui_menu_size(UI_MENU_TRASH_SPACE, 4, &w, &h);
    CHECK(w == 264 && h == 125);
    CHECK_EQ(ui_menu_rows(UI_MENU_FILES_ITEM), 10);   /* 1.5 stage 15e (CHANGED): 8 -> 9; 15f (CHANGED): 10 */
    CHECK(strcmp(ui_menu_label(UI_MENU_FILES_ITEM, 9), "Pin to taskbar") == 0);
    CHECK(ui_menu_hint(UI_MENU_FILES_ITEM, 9) == 0 && ui_menu_icon(UI_MENU_FILES_ITEM, 9) == UI_ICON_PIN);
    CHECK_EQ(ui_menu_icon_alt(UI_MENU_FILES_ITEM, 9, 0x200), UI_ICON_UNPIN);
    CHECK_EQ(ui_menu_icon_alt(UI_MENU_FILES_ITEM, 9, 0x100), UI_ICON_PIN);
    CHECK_EQ(ui_menu_action(UI_MENU_FILES_ITEM, 9), UI_MENU_TPIN);
    CHECK(strcmp(ui_menu_label_alt(UI_MENU_FILES_ITEM, 9, 0x200), "Unpin from taskbar") == 0);
    CHECK(strcmp(ui_menu_label_alt(UI_MENU_FILES_ITEM, 9, 0x100), "Pin to taskbar") == 0);  /* the M panel's bit alone */
    CHECK(strcmp(ui_menu_label_alt(UI_MENU_DESK_ITEM, 9, 0x200), "Unpin from taskbar") == 0);
    CHECK(strcmp(ui_menu_label(UI_MENU_FILES_ITEM, 8), "Pin to M panel") == 0);
    /* 1.5 stage 15f (CHANGED, the owner's decision of 2026-12-07): the pin icon, UI_ICON_NONE -> UI_ICON_PIN. */
    CHECK(ui_menu_hint(UI_MENU_FILES_ITEM, 8) == 0 && ui_menu_icon(UI_MENU_FILES_ITEM, 8) == UI_ICON_PIN);
    CHECK_EQ(ui_menu_icon_alt(UI_MENU_FILES_ITEM, 8, 0x100), UI_ICON_UNPIN);
    CHECK_EQ(ui_menu_icon(UI_MENU_M_PIN, 2), UI_ICON_UNPIN);         /* Unpin from M panel: the crossed pin */
    CHECK_EQ(ui_menu_icon(UI_MENU_M_PIN, 3), UI_ICON_PIN);
    CHECK_EQ(ui_menu_icon(UI_MENU_TASK_PIN, 1), UI_ICON_UNPIN);
    CHECK_EQ(ui_menu_icon(UI_MENU_TASK_WIN_CLOSE, 1), UI_ICON_PIN);
    CHECK_EQ(ui_menu_action(UI_MENU_FILES_ITEM, 8), UI_MENU_PIN);
    CHECK(strcmp(ui_menu_label_alt(UI_MENU_FILES_ITEM, 8, 0x100), "Unpin from M panel") == 0);
    CHECK(strcmp(ui_menu_label_alt(UI_MENU_FILES_ITEM, 7, 0x080), "Properties") == 0);    /* no alternative */
    CHECK(strcmp(ui_menu_label_alt(UI_MENU_DESK_ITEM, 8, 0x100), "Unpin from M panel") == 0);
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
    CHECK(w == 264 && h == 404);        /* 1.5 stage 15d (CHANGED): with Copy as path; 15e (CHANGED): Pin; 15f (CHANGED): 404 */
    ui_menu_size(UI_MENU_DESK_TRASH, 4, &w, &h);
    CHECK(w == 264 && h == 80);
    CHECK_EQ(ui_menu_rows(UI_MENU_DESK_ITEM), 10);   /* 1.5 stage 15e (CHANGED): 8 -> 9; 15f (CHANGED): 10 */
    CHECK_EQ(ui_menu_rows(UI_MENU_DESK_TRASH), 2);
    for (int r = 0; r < 10; r++) {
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
    CHECK(same_rect(m.r, 1024 - 264, 728 - 404, 264, 404));     /* 1.5 stage 15e (CHANGED): 368 dp; 15f: 404 */
    CHECK(same_rect(ui_menu_row_rect(&m, 9), m.r.x + 1, m.r.y + 364, 262, 36));
    CHECK_EQ(ui_menu_row_action(&m, 9), UI_MENU_TPIN);
    m.alt = 0x200;                      /* what is selected is on the taskbar: Unpin from taskbar */
    CHECK_EQ(ui_menu_row_action(&m, 9), UI_MENU_TUNPIN);
    CHECK_EQ(ui_menu_row_action(&m, 8), UI_MENU_PIN);
    m.alt = 0;
    CHECK(same_rect(ui_menu_row_rect(&m, 8), m.r.x + 1, m.r.y + 328, 262, 36));
    CHECK_EQ(ui_menu_row_at(&m, m.r.x + 100, m.r.y + 325), -1);       /* the divider at 323 dp */
    CHECK_EQ(ui_menu_row_action(&m, 8), UI_MENU_PIN);
    m.alt = 0x100;                      /* what is selected is pinned: Unpin from M panel */
    CHECK_EQ(ui_menu_row_action(&m, 8), UI_MENU_UNPIN);
    CHECK_EQ(ui_menu_row_action(&m, 7), UI_MENU_F_PROPERTIES);
    m.alt = 0;
    CHECK(m.greyed == 0 && m.ticked == 0);
    CHECK(same_rect(ui_menu_row_rect(&m, 5), m.r.x + 1, m.r.y + 202, 262, 36));
    CHECK_EQ(ui_menu_row_at(&m, m.r.x + 100, m.r.y + 46), -1);        /* the divider at 44 dp */
    /* The keyboard skips greyed rows. */
    m.greyed = 0x3EF;                   /* nothing selected: only Paste (1.5 stage 15d: row 4; 15e: Pin, 0x100; 15f: 0x200) */
    CHECK_EQ(ui_menu_next(&m, 1), 4);
    CHECK_EQ(ui_menu_next(&m, -1), 4);
    m.sel = 4;
    CHECK_EQ(ui_menu_next(&m, 1), 4);
    CHECK(ui_menu_row_live(&m, 4) && !ui_menu_row_live(&m, 0) && !ui_menu_row_live(&m, 7) &&
          !ui_menu_row_live(&m, 8) && !ui_menu_row_live(&m, 9));
    m.greyed = 0x3FF;                   /* 1.5 stage 15e (CHANGED): 9 rows; 15f (CHANGED): 10 */
    m.sel = -1;
    CHECK_EQ(ui_menu_next(&m, 1), -1);
    CHECK_EQ(ui_menu_next(&m, -1), -1);
    m.greyed = 0x02;                    /* Cut greyed: Open -> Copy */
    m.sel = 0;
    CHECK_EQ(ui_menu_next(&m, 1), 2);
    CHECK_EQ(ui_menu_next(&m, -1), 9);              /* 1.5 stage 15f (CHANGED): Up from Open: Pin to taskbar, the last */
    /* The picture: a greyed row's label muted, a live row's in text; the
     * hint right-aligned 16 dp before the right; the tick. */
    struct ui_fonts f4 = fonts_for(4);
    struct surface u = screen(800, 600, 4);
    struct ui_canvas cu;
    ui_canvas_init(&cu, &u);
    ui_menu_init(&m, UI_MENU_FILES_ITEM, 4, (struct rect){ 100, 100, 264, 404 });     /* 1.5 stage 15f: 404 */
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
    CHECK(w == 264 && h == 134);        /* 1.5 stage 15f (CHANGED): Pin to taskbar: 89 -> 134 */
    ui_menu_size(UI_MENU_TASK_MIN, 4, &w, &h);
    CHECK(w == 264 && h == 170);        /* 1.5 stage 15f: 125 -> 170 */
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
    CHECK_EQ(ui_menu_rows(UI_MENU_TASK_MIN), 4);          /* 1.5 stage 15f (CHANGED): 3 -> 4 */
    CHECK_EQ(ui_menu_rows(UI_MENU_TASK_MIN_NOMAX), 3);    /* 1.5 stage 15f (CHANGED): 2 -> 3 */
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
    /* 1.5 stage 15f (note (17)(e)): Pin to taskbar last in every taskbar button menu, its alternative
     * Unpin from taskbar; a shown window's button menus; a pin's button with no window. */
    CHECK(strcmp(ui_menu_label(UI_MENU_TASK_MIN, 3), "Pin to taskbar") == 0);
    CHECK_EQ(ui_menu_action(UI_MENU_TASK_MIN, 3), UI_MENU_TPIN);
    CHECK(strcmp(ui_menu_label(UI_MENU_TASK_MIN_NOMAX, 2), "Pin to taskbar") == 0);
    CHECK(strcmp(ui_menu_label_alt(UI_MENU_TASK_MIN, 3, 0x008), "Unpin from taskbar") == 0);
    CHECK(strcmp(ui_menu_label_alt(UI_MENU_TASK_MIN_NOMAX, 2, 0x004), "Unpin from taskbar") == 0);
    ui_menu_size(UI_MENU_TASK_WIN, 4, &w, &h);
    CHECK(w == 264 && h == 170 && ui_menu_rows(UI_MENU_TASK_WIN) == 4);
    ui_menu_size(UI_MENU_TASK_WIN_MAX, 4, &w, &h);
    CHECK(w == 264 && h == 170 && ui_menu_rows(UI_MENU_TASK_WIN_MAX) == 4);
    ui_menu_size(UI_MENU_TASK_WIN_MIN, 4, &w, &h);
    CHECK(w == 264 && h == 134 && ui_menu_rows(UI_MENU_TASK_WIN_MIN) == 3);
    ui_menu_size(UI_MENU_TASK_WIN_CLOSE, 4, &w, &h);
    CHECK(w == 264 && h == 89 && ui_menu_rows(UI_MENU_TASK_WIN_CLOSE) == 2);
    CHECK(strcmp(ui_menu_label(UI_MENU_TASK_WIN_CLOSE, 0), "Close") == 0);
    CHECK_EQ(ui_menu_action(UI_MENU_TASK_WIN_CLOSE, 0), UI_MENU_W_CLOSE);
    CHECK_EQ(ui_menu_action(UI_MENU_TASK_WIN_CLOSE, 1), UI_MENU_TPIN);
    CHECK(strcmp(ui_menu_label_alt(UI_MENU_TASK_WIN_CLOSE, 1, 0x002), "Unpin from taskbar") == 0);
    ui_menu_size(UI_MENU_TASK_PIN, 4, &w, &h);
    CHECK(w == 264 && h == 89 && ui_menu_rows(UI_MENU_TASK_PIN) == 2);
    for (int r = 0; r < 3; r++) {
        CHECK(strcmp(ui_menu_label(UI_MENU_TASK_WIN, r), ui_menu_label(UI_MENU_WIN, r)) == 0);
        CHECK_EQ(ui_menu_action(UI_MENU_TASK_WIN, r), ui_menu_action(UI_MENU_WIN, r));
        CHECK(strcmp(ui_menu_label(UI_MENU_TASK_WIN_MAX, r), ui_menu_label(UI_MENU_WIN_MAX, r)) == 0);
        CHECK_EQ(ui_menu_action(UI_MENU_TASK_WIN_MAX, r), ui_menu_action(UI_MENU_WIN_MAX, r));
    }
    for (int r = 0; r < 2; r++)
        CHECK_EQ(ui_menu_action(UI_MENU_TASK_WIN_MIN, r), ui_menu_action(UI_MENU_WIN_MIN, r));
    CHECK(strcmp(ui_menu_label(UI_MENU_TASK_WIN, 3), "Pin to taskbar") == 0);
    CHECK_EQ(ui_menu_action(UI_MENU_TASK_WIN_MAX, 3), UI_MENU_TPIN);
    CHECK_EQ(ui_menu_action(UI_MENU_TASK_WIN_MIN, 2), UI_MENU_TPIN);
    CHECK(strcmp(ui_menu_label_alt(UI_MENU_TASK_WIN, 3, 0x008), "Unpin from taskbar") == 0);
    CHECK(strcmp(ui_menu_label_alt(UI_MENU_TASK_WIN_MAX, 3, 0x008), "Unpin from taskbar") == 0);
    CHECK(strcmp(ui_menu_label_alt(UI_MENU_TASK_WIN_MIN, 2, 0x004), "Unpin from taskbar") == 0);
    CHECK(strcmp(ui_menu_label(UI_MENU_TASK_PIN, 0), "Open") == 0 &&
          strcmp(ui_menu_label(UI_MENU_TASK_PIN, 1), "Unpin from taskbar") == 0);
    CHECK_EQ(ui_menu_action(UI_MENU_TASK_PIN, 0), UI_MENU_F_OPEN);
    CHECK_EQ(ui_menu_action(UI_MENU_TASK_PIN, 1), UI_MENU_TUNPIN);
    {
        struct ui_menu tm;
        ui_menu_init(&tm, UI_MENU_TASK_WIN, 4, (struct rect){ 100, 100, 264, 170 });
        CHECK(same_rect(ui_menu_row_rect(&tm, 3), 101, 230, 262, 36));
        CHECK_EQ(ui_menu_row_at(&tm, 200, 227), -1);     /* the divider at 125 dp */
    }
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

/* 1.6a D1: the Undo and Redo rows' labels by action (undo_core.h's enum
 * undo_action): 6, UNDO_A_PLACE (desktop icons moved to other places),
 * reads "Undo Move" and "Redo Move" (the owner's Q5; it read "Undo" before
 * the table had its seventh entry); an action past the table: "Undo". */
static void test_undo_rows(void)
{
    CHECK(strcmp(ui_menu_label_top(UI_MENU_DESKTOP_UNDO, 0, 0, 6, 0), "Undo Move") == 0);
    CHECK(strcmp(ui_menu_label_top(UI_MENU_DESKTOP_UNDO_REDO, 0, 0, 6, 6), "Undo Move") == 0);
    CHECK(strcmp(ui_menu_label_top(UI_MENU_DESKTOP_UNDO_REDO, 1, 0, 6, 6), "Redo Move") == 0);
    CHECK(strcmp(ui_menu_label_top(UI_MENU_FILES_SPACE_REDO, 0, 0, 0, 6), "Redo Move") == 0);
    CHECK(strcmp(ui_menu_label_top(UI_MENU_DESKTOP_UNDO, 0, 0, 5, 0), "Undo Move to Trash") == 0);
    CHECK(strcmp(ui_menu_label_top(UI_MENU_DESKTOP_UNDO, 0, 0, 1, 0), "Undo Move") == 0);
    CHECK(strcmp(ui_menu_label_top(UI_MENU_DESKTOP_UNDO, 0, 0, 7, 0), "Undo") == 0);
    CHECK(strcmp(ui_menu_label_top(UI_MENU_DESKTOP_UNDO, 1, 0, 6, 0), "View") == 0);   /* 1.6a D2 (CHANGED): was New Folder */
}

int main(void)
{
    printf("test_ui_menu\n");
    RUN(test_undo_rows);            /* 1.6a D1 */
    RUN(test_more_menu);            /* 1.6a R3 */
    RUN(test_s15c_menus);           /* 1.5 stage 15c */
    RUN(test_files_menus);          /* 1.5 stage 13 */
    RUN(test_sizes_and_rows);
    RUN(test_placement);
    RUN(test_rows_hit);
    RUN(test_keyboard);
    RUN(test_search);               /* 1.6a R4-3 */
    RUN(test_picture);
    return unit_report("test_ui_menu");
}
