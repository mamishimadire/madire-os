/* Unit tests for kernel/display/ui_files.c and ui_viewer.c (the Files
 * window's picture and the Text Viewer, 1.5 stage 12; docs/plans/1.5.md,
 * C5): the window's layout at 100 % (the bar, the toolbar, the path bar's
 * cells, the command row, the body, the sidebar, the content, the status
 * line) with and without the bar; hit testing (buttons, a path-bar part,
 * a place, the content, the info panel's Close; nothing without memory);
 * the picture's marks (the bar, the dividers, the sidebar's current place,
 * a chosen button's fill and bar, hover and pressed fills, the tooltip, the
 * no-memory view alone; made-up fonts with no pixels). The Text Viewer:
 * the owner's security rule (S12): every byte outside printable ASCII but
 * newline and tab (NUL, BEL, BS, CR, ESC, DEL, 0x80-0xFF) is one '?' cell
 * with no other effect (a CR does not end a line; the lines and their
 * offsets are those of the same text with plain letters there); the lines
 * (wrapping, a consumed newline after a full line, a wide tab, an empty
 * buffer, a final newline); scrolling within its bounds. The pixel-exact
 * comparison with tests/desktop_ref.py is part static's. The modules are
 * included directly, except surface_core.c, wallpaper_core.c and
 * coverage_core.c, linked as separate files (the Makefile). */
#include <stdint.h>
#include <string.h>
#include "tests/unit/unit.h"
#include "kernel/display/tokens.h"
#include "kernel/display/ui_theme.c"         /* 1.6a stage 4a: the colour table */
#include "kernel/display/ui_rect.c"
#include "kernel/display/ui_draw.c"
#include "kernel/display/ui_font_aa.c"
#include "kernel/display/ui_fx.c"            /* 1.6a R3: a cut icon's dimming (ui_fill_alpha) */
#include "kernel/display/icons.c"
#include "kernel/display/ui_icon.c"
#include "kernel/display/cicons.c"
#include "kernel/display/ui_cicon.c"
#include "kernel/display/ui_about.c"
#include "kernel/display/ui_widget.c"         /* 1.5 stage 13: the question panel's buttons */
#include "kernel/display/ui_textfield.c"
#include "kernel/display/ui_textclip.c"      /* 1.5 stage 15d: the text field's clipboard rules */
#include "kernel/display/ui_list.c"
#include "kernel/display/ui_files.c"
#include "kernel/display/ui_viewer.c"
#include "kernel/files/files_core.c"

#define SW 720
#define SH 480

static uint8_t buf[SH * SW * 4];
static struct surface surf;
static struct ui_canvas cv;

static uint8_t blank_bits[256 * 16];
static const struct font blank = { 8, 16, 1, blank_bits };
static const struct ui_fonts fonts = { &blank, &blank, 0, 0, 0 };
static uint8_t q_bits[256 * 16];          /* only '?' has pixels (every row) */
static const struct font qfont = { 8, 16, 1, q_bits };
static const struct ui_fonts qfonts = { &qfont, &qfont, 0, 0, 0 };

static void setup(void)
{
    surface_init(&surf, buf, SW, SH, SW * 4, 4);
    ui_canvas_init(&cv, &surf);
    ui_fill(&cv, (struct rect){ 0, 0, SW, SH }, UI_SURFACE_WINDOW);
}

static uint32_t at(int x, int y)
{
    return surface_get(&surf, (uint32_t)x, (uint32_t)y);
}

static bool same_rect(struct rect a, int32_t x, int32_t y, int32_t w, int32_t h)
{
    return a.x == x && a.y == y && a.w == w && a.h == h;
}

/* A view for the layout: the folder's (trash, thispc false), the bar as given. */
static struct ui_files_view lay_view(bool bar)
{
    struct ui_files_view v;
    memset(&v, 0, sizeof(v));
    v.mode = UI_FILES_LIST;
    v.bar = bar ? UI_FILES_BAR_LIVE : UI_FILES_BAR_NONE;
    v.place = -1;
    return v;
}

/* 1.6a R3 (ui_files.h's R3 rules; every literal by hand, T4): the window
 * (0, 0, 720, 480) at 100 %: x0 1, iw 718; the header (1, 0, 718, 48);
 * Back, Forward, Up at x 9, 45, 81, y 8; the path from 81 + 32 + 8 = 121;
 * the buttons end at 720 - 3 * 40 - 8 = 592: "..." 560, View 524, Move to
 * Trash 488, Paste 452, Copy 416, Cut 380, New Folder 344 (each 36 to the
 * left); the fold limit 121 + 160 + 48 = 329, so none folds; the path
 * 344 - 48 - 121 = 175 wide, the grip (296, 0, 48, 48). */
static void test_layout(void)
{
    struct ui_files_layout l;
    struct ui_files_view v = lay_view(true);
    ui_files_layout((struct rect){ 0, 0, 720, 480 }, 4, &blank, &v, &l);
    CHECK(same_rect(l.head, 1, 0, 718, 48));
    CHECK(same_rect(l.button[UF_BACK], 9, 8, 32, 32));
    CHECK(same_rect(l.button[UF_FORWARD], 45, 8, 32, 32));
    CHECK(same_rect(l.button[UF_UP], 81, 8, 32, 32));
    CHECK(same_rect(l.button[UF_MORE], 560, 8, 32, 32));
    CHECK(same_rect(l.button[UF_VIEW], 524, 8, 32, 32));
    CHECK(same_rect(l.button[UF_TRASH], 488, 8, 32, 32));
    CHECK(same_rect(l.button[UF_PASTE], 452, 8, 32, 32));
    CHECK(same_rect(l.button[UF_COPY], 416, 8, 32, 32));
    CHECK(same_rect(l.button[UF_CUT], 380, 8, 32, 32));
    CHECK(same_rect(l.button[UF_NEWFOLDER], 344, 8, 32, 32));
    CHECK_EQ(l.nfold, 0);
    CHECK(same_rect(l.path, 121, 8, 175, 32));
    CHECK_EQ(ui_files_path_cells(&l, 4, &blank), 16);           /* (175 - 32 - 8) / 8 */
    CHECK(same_rect(l.grip, 296, 0, 48, 48));
    /* no command row, no List and Grid, no Show hidden files, no New File,
     * Open or Rename in a folder's header */
    CHECK(ui_rect_empty(l.button[UF_LIST]) && ui_rect_empty(l.button[UF_GRID]));
    CHECK(ui_rect_empty(l.button[UF_HIDDEN]) && ui_rect_empty(l.button[UF_NEWFILE]));
    CHECK(ui_rect_empty(l.button[UF_OPEN]) && ui_rect_empty(l.button[UF_RENAME]));
    /* the bar d(1) below the header, the body below it, the sidebar d(190) */
    CHECK(same_rect(l.bar, 1, 49, 718, 28));
    CHECK(same_rect(l.status, 1, 451, 718, 28));
    CHECK(same_rect(l.body, 1, 77, 718, 373));
    CHECK(same_rect(l.side, 1, 77, 190, 373));
    CHECK(same_rect(l.content, 192, 77, 527, 373));
    CHECK(same_rect(l.panel_close, 288, 77 + 24 + 4 * 28 + 8 + 28 + 8, 64, 32));
    /* the places: FAVOURITES' d(28) row from 77 + 8, Home at 113, d(32)
     * rows; PLACES d(8) after Videos (113 + 7 * 32 = 337): This PC at
     * 337 + 8 + 28 = 373, Trash below it (the tree folded) */
    CHECK(same_rect(ui_files_place_rect(&l, 4, 0), 9, 113, 174, 32));
    CHECK(same_rect(ui_files_place_rect(&l, 4, 6), 9, 305, 174, 32));
    CHECK(same_rect(ui_files_place_rect(&l, 4, UI_FILES_PLACES - 1), 9, 373, 174, 32));
    CHECK(same_rect(ui_files_place_rect(&l, 4, 7), 9, 405, 174, 32));
    v = lay_view(false);
    ui_files_layout((struct rect){ 0, 0, 720, 480 }, 4, &blank, &v, &l);
    CHECK(same_rect(l.bar, 1, 49, 0, 0));
    CHECK(same_rect(l.body, 1, 49, 718, 401));
    /* 600 wide: the buttons end at 472; New Folder (224), Cut (260) and
     * Copy (296) start left of 329 and fold, from the left; Paste stays at
     * 332; the path 332 - 48 - 121 = 163. */
    v = lay_view(true);
    ui_files_layout((struct rect){ 0, 0, 600, 480 }, 4, &blank, &v, &l);
    CHECK_EQ(l.nfold, 3);
    CHECK(l.fold[0] == UF_NEWFOLDER && l.fold[1] == UF_CUT && l.fold[2] == UF_COPY);
    CHECK(ui_rect_empty(l.button[UF_NEWFOLDER]) && ui_rect_empty(l.button[UF_COPY]));
    CHECK(same_rect(l.button[UF_PASTE], 332, 8, 32, 32));
    CHECK(same_rect(l.button[UF_MORE], 440, 8, 32, 32));
    CHECK(same_rect(l.path, 121, 8, 163, 32));
    CHECK(same_rect(l.grip, 284, 0, 48, 48));
    /* 480 wide (the minimum): the buttons end at 352; "..." (320) and View
     * (284) never fold (the R3 pre-code report: View and "..." at 480);
     * Move to Trash (248) and every button left of it fold, from the left;
     * the path the room left, 284 - 48 - 121 = 115 (below d(160) only
     * here), the grip (236, 0, 48, 48). */
    ui_files_layout((struct rect){ 0, 0, 480, 480 }, 4, &blank, &v, &l);
    CHECK_EQ(l.nfold, 5);
    CHECK(l.fold[0] == UF_NEWFOLDER && l.fold[3] == UF_PASTE && l.fold[4] == UF_TRASH);
    CHECK(same_rect(l.button[UF_MORE], 320, 8, 32, 32));
    CHECK(same_rect(l.button[UF_VIEW], 284, 8, 32, 32));
    CHECK(ui_rect_empty(l.button[UF_TRASH]));
    CHECK(same_rect(l.path, 121, 8, 115, 32));
    CHECK(same_rect(l.grip, 236, 0, 48, 48));
    /* 900 wide: the path stops at d(360); the grip takes the rest
     * (New Folder at 772 - 224 - 24 = 524). */
    ui_files_layout((struct rect){ 0, 0, 900, 480 }, 4, &blank, &v, &l);
    CHECK_EQ(l.nfold, 0);
    CHECK(same_rect(l.path, 121, 8, 355, 32));                  /* 524 - 48 - 121 = 355, under 360 */
    ui_files_layout((struct rect){ 0, 0, 1000, 480 }, 4, &blank, &v, &l);
    CHECK(same_rect(l.path, 121, 8, 360, 32));
    CHECK(same_rect(l.grip, 481, 0, 143, 48));                  /* New Folder at 624 */
}

static void test_hit(void)
{
    struct ui_files_layout l;
    struct ui_files_view v = lay_view(true);
    struct files_pathbar pb;
    int32_t i = 0;
    /* The path's parts in the 900 x 480 window (the path 355 wide: 39
     * cells), its text from 121 + 32 = 153 as before R3. */
    ui_files_layout((struct rect){ 0, 0, 900, 480 }, 4, &blank, &v, &l);
    files_pathbar(FILES_VIEW_FOLDER, "/home/user/Documents", 20, ui_files_path_cells(&l, 4, &blank), &pb);
    CHECK_EQ(pb.n, 2);
    v.pb = &pb;
    CHECK_EQ(ui_files_hit(&l, &v, 4, &blank, 153 + 8 * 8 + 1, 20, &i), UF_PATH);       /* "Documents" at cell 7 */
    CHECK_EQ(i, 1);
    CHECK_EQ(ui_files_hit(&l, &v, 4, &blank, 153 + 2 * 8, 20, &i), UF_PATH);           /* "Home" */
    CHECK_EQ(i, 0);
    CHECK_EQ(ui_files_hit(&l, &v, 4, &blank, 153 + 5 * 8, 20, &i), UF_NONE);           /* " > " */
    CHECK_EQ(ui_files_hit(&l, &v, 4, &blank, 130, 20, &i), UF_NONE);                   /* the home icon */
    /* The 720 x 480 window (test_layout's rectangles). */
    ui_files_layout((struct rect){ 0, 0, 720, 480 }, 4, &blank, &v, &l);
    CHECK_EQ(ui_files_hit(&l, &v, 4, &blank, 20, 20, &i), UF_BACK);
    CHECK_EQ(ui_files_hit(&l, &v, 4, &blank, 60, 20, &i), UF_FORWARD);
    CHECK_EQ(ui_files_hit(&l, &v, 4, &blank, 95, 20, &i), UF_UP);
    CHECK_EQ(ui_files_hit(&l, &v, 4, &blank, 350, 20, &i), UF_NEWFOLDER);
    CHECK_EQ(ui_files_hit(&l, &v, 4, &blank, 390, 20, &i), UF_CUT);
    CHECK_EQ(ui_files_hit(&l, &v, 4, &blank, 430, 20, &i), UF_COPY);
    CHECK_EQ(ui_files_hit(&l, &v, 4, &blank, 460, 20, &i), UF_PASTE);
    CHECK_EQ(ui_files_hit(&l, &v, 4, &blank, 500, 20, &i), UF_TRASH);
    CHECK_EQ(ui_files_hit(&l, &v, 4, &blank, 540, 20, &i), UF_VIEW);
    CHECK_EQ(ui_files_hit(&l, &v, 4, &blank, 570, 20, &i), UF_MORE);
    CHECK_EQ(ui_files_hit(&l, &v, 4, &blank, 520, 20, &i), UF_NONE);                   /* between two (d(4)) */
    CHECK_EQ(ui_files_hit(&l, &v, 4, &blank, 320, 20, &i), UF_NONE);                   /* the grip */
    CHECK_EQ(ui_files_hit(&l, &v, 4, &blank, 610, 20, &i), UF_NONE);                   /* the window's buttons */
    CHECK_EQ(ui_files_hit(&l, &v, 4, &blank, 20, 113 + 2 * 32 + 5, &i), UF_PLACE);
    CHECK_EQ(i, 2);
    CHECK_EQ(ui_files_hit(&l, &v, 4, &blank, 20, 350, &i), UF_NONE);                   /* PLACES' heading */
    CHECK_EQ(ui_files_hit(&l, &v, 4, &blank, 100, 380, &i), UF_PLACE);                 /* This PC */
    CHECK_EQ(i, UI_FILES_PLACES - 1);
    CHECK_EQ(ui_files_hit(&l, &v, 4, &blank, 20, 410, &i), UF_PLACE);                  /* Trash */
    CHECK_EQ(i, 7);
    CHECK_EQ(ui_files_hit(&l, &v, 4, &blank, 20, 440, &i), UF_NONE);                   /* below Trash */
    CHECK_EQ(ui_files_hit(&l, &v, 4, &blank, 300, 300, &i), UF_CONTENT);
    CHECK_EQ(ui_files_hit(&l, &v, 4, &blank, 300, 60, &i), UF_BAR);
    CHECK_EQ(ui_files_hit(&l, &v, 4, &blank, 300, 460, &i), UF_STATUS);
    v.mode = UI_FILES_PANEL;
    CHECK_EQ(ui_files_hit(&l, &v, 4, &blank, 300, l.panel_close.y + 4, &i), UF_CLOSE);
    CHECK_EQ(ui_files_hit(&l, &v, 4, &blank, 600, 300, &i), UF_PANEL);
    v.mode = UI_FILES_NOMEM;
    CHECK_EQ(ui_files_hit(&l, &v, 4, &blank, 20, 20, &i), UF_NONE);
    /* A folded button hits nothing; "..." still does (600 wide). */
    v.mode = UI_FILES_LIST;
    ui_files_layout((struct rect){ 0, 0, 600, 480 }, 4, &blank, &v, &l);
    CHECK_EQ(ui_files_hit(&l, &v, 4, &blank, 300, 20, &i), UF_NONE);                   /* Copy's place: the grip */
    CHECK_EQ(ui_files_hit(&l, &v, 4, &blank, 340, 20, &i), UF_PASTE);
    CHECK_EQ(ui_files_hit(&l, &v, 4, &blank, 450, 20, &i), UF_MORE);
}

static bool square_icon_is(int32_t bx, int32_t by, int icon, uint32_t rgb);     /* below */

static void test_draw_marks(void)
{
    struct ui_files_view v;
    struct files_pathbar pb;
    struct ui_list list;
    static struct ui_list_item items[3];
    memset(&v, 0, sizeof(v));
    for (int k = 0; k < 3; k++) {
        items[k].name = "x";
        items[k].icon = UI_ICON_NONE;
    }
    struct ui_files_layout l;
    v = lay_view(true);
    ui_files_layout((struct rect){ 0, 0, 720, 480 }, 4, &blank, &v, &l);
    files_pathbar(FILES_VIEW_FOLDER, "/home/user", 10, 16, &pb);
    ui_list_init(&list, UI_LIST_DETAILS, items, 3, ui_files_panel_labels, l.content, 4);
    for (int k = 0; k < UF_BUTTONS; k++)
        v.enabled[k] = true;
    v.enabled[UF_BACK] = false;
    v.hover = UF_CUT;
    v.pressed = UF_COPY;
    v.place = 0;
    v.pb = &pb;
    v.list = &list;
    v.status = "3 items, 1.0 MiB free";
    v.tip = UF_UP;
    setup();
    ui_files_draw(&cv, (struct rect){ 0, 0, 720, 480 }, 4, &fonts, &v);
    CHECK_EQ(at(300, 60), UI_SURFACE);              /* the bar (1, 49, 718, 28) */
    CHECK_EQ(at(300, 76), UI_BORDER);               /* its line */
    CHECK_EQ(at(300, 48), UI_BORDER);               /* the header's line */
    CHECK_EQ(at(13, 24), UI_SURFACE_WINDOW);        /* Back greyed: no fill (1.6a R3) */
    CHECK_EQ(at(250, 24), UI_SURFACE_SIDE);         /* the path field (121, 8, 175, 32) */
    CHECK_EQ(at(250, 8), ui_mix(UI_SURFACE_SIDE, 0xFFFFFFu, 102));     /* its edge */
    CHECK_EQ(at(384, 24), UI_SURFACE_HOVER);        /* Cut on hover (380, 8) */
    CHECK_EQ(at(420, 24), UI_ACCENT_PRESSED);       /* Copy pressed (416, 8) */
    CHECK_EQ(at(492, 24), UI_SURFACE_WINDOW);       /* Move to Trash at rest: no fill */
    CHECK_EQ(at(320, 24), UI_SURFACE_WINDOW);       /* the grip */
    /* the icons: Back's in `disabled` (greyed), Forward's in `text` */
    CHECK(square_icon_is(9, 8, UI_ICON_BACK, UI_DISABLED));
    CHECK(!square_icon_is(9, 8, UI_ICON_BACK, UI_TEXT));
    CHECK(square_icon_is(45, 8, UI_ICON_FORWARD, UI_TEXT));
    CHECK_EQ(at(191, 300), UI_BORDER);              /* the sidebar's right */
    CHECK_EQ(at(300, 450), UI_BORDER);              /* above the status line */
    CHECK_EQ(at(100, 129), UI_ROW_SEL);             /* Home, the current place (9, 113, 174, 32) */
    CHECK_EQ(at(9, 129), UI_ACCENT);                /* its d(2) bar (y 121-136) */
    CHECK_EQ(at(10, 129), UI_ACCENT);
    CHECK_EQ(at(11, 129), UI_ROW_SEL);
    CHECK(at(9, 119) != UI_ACCENT);                 /* above the bar (d(8) in from the row's top): none */
    CHECK_EQ(at(100, 161), UI_SURFACE_SIDE);        /* Desktop */
    /* 1.6a R3 (the owner's tints): Home's icon (17, 121, 16, 16), selected,
     * in icon.tint.home and never text.selected; Desktop's (17, 153) in
     * icon.tint.folder and never accent */
    {
        int home = 0, homesel = 0, desk = 0, deskacc = 0;
        for (int y = 0; y < 16; y++)
            for (int x = 0; x < 16; x++) {
                home += at(17 + x, 121 + y) == UI_ICON_TINT_HOME;
                homesel += at(17 + x, 121 + y) == UI_TEXT_SELECTED;
                desk += at(17 + x, 153 + y) == UI_ICON_TINT_FOLDER;
                deskacc += at(17 + x, 153 + y) == UI_ACCENT;
            }
        CHECK(home > 0);
        CHECK_EQ(homesel, 0);
        CHECK(desk > 0);
        CHECK_EQ(deskacc, 0);
    }
    CHECK_EQ(at(100, 350), UI_SURFACE_SIDE);        /* PLACES' row (its text has no pixels here) */
    CHECK_EQ(at(90, 56), UI_SURFACE);               /* the tooltip under Up (81, 44, 104, 24) */
    CHECK_EQ(at(95, 44), UI_BORDER_PANEL);          /* its frame's top */
    CHECK_EQ(at(90, 48), UI_SURFACE);               /* over the header's line */
    /* a greyed button under the pointer: still no fill */
    v.hover = UF_BACK;
    v.pressed = UF_NONE;
    setup();
    ui_files_draw(&cv, (struct rect){ 0, 0, 720, 480 }, 4, &fonts, &v);
    CHECK_EQ(at(13, 24), UI_SURFACE_WINDOW);
    CHECK_EQ(at(384, 24), UI_SURFACE_WINDOW);       /* Cut at rest again */
    /* No memory: only the message (no pixels with this font). */
    v.mode = UI_FILES_NOMEM;
    setup();
    ui_files_draw(&cv, (struct rect){ 0, 0, 720, 480 }, 4, &fonts, &v);
    int changed = 0;
    for (int y = 0; y < SH; y++)
        for (int x = 0; x < SW; x++)
            changed += at(x, y) != UI_SURFACE_WINDOW;
    CHECK_EQ(changed, 0);
}

/* 1.6a R3: the status line keeps code page 437's 0xFA (ui_files_count_text's
 * separator, "3 items \xFA ...") and draws any other byte outside printable
 * ASCII as '?': with the font whose only glyph with pixels is '?', a status
 * with 0xFA and one control byte draws exactly one '?' cell (8 x 16) in
 * text.muted, and the 0xFA alone none; danger.text for an error. */
static void test_status_dot(void)
{
    struct ui_files_view v;
    struct files_pathbar pb;
    struct ui_list list;
    static struct ui_list_item items[1];
    items[0].name = "x";
    items[0].icon = UI_ICON_NONE;
    for (uint32_t r = 0; r < 16; r++)
        q_bits[0x3F * 16 + r] = 0xFF;
    struct ui_files_layout l;
    v = lay_view(true);
    ui_files_layout((struct rect){ 0, 0, 720, 480 }, 4, &qfont, &v, &l);
    files_pathbar(FILES_VIEW_FOLDER, "/home/user", 10, 16, &pb);
    ui_list_init(&list, UI_LIST_DETAILS, items, 1, ui_files_panel_labels, l.content, 4);
    v.place = 0;
    v.pb = &pb;
    v.list = &list;
    static const char *const texts[3] = { "3 items \xFA 1.0 MiB free on \x01", "1 item \xFA 1.0 MiB free on /",
                                          "Can't paste 'a\xFA\x02': the disk is full." };
    static const int want[3] = { 128, 0, 128 };
    for (int t = 0; t < 3; t++) {
        v.status = texts[t];
        v.status_error = t == 2;
        uint32_t ink = t == 2 ? UI_DANGER_TEXT : UI_TEXT_MUTED2;
        setup();
        ui_files_draw(&cv, (struct rect){ 0, 0, 720, 480 }, 4, &qfonts, &v);
        int n = 0;
        for (int y = l.status.y; y < l.status.y + l.status.h; y++)
            for (int x = l.status.x; x < l.status.x + l.status.w; x++)
                n += at(x, y) == ink;
        CHECK_EQ(n, want[t]);
    }
}

/* 1.6a R3: the d(32) square at (bx, by) as drawn equals `icon` alone (16 px
 * in rgb, centred) on the window colour. */
static bool square_icon_is(int32_t bx, int32_t by, int icon, uint32_t rgb)
{
    static uint8_t vbuf[32 * 32 * 4];
    struct surface vs;
    struct ui_canvas vc;
    surface_init(&vs, vbuf, 32, 32, 32 * 4, 4);
    ui_canvas_init(&vc, &vs);
    ui_fill(&vc, (struct rect){ 0, 0, 32, 32 }, UI_SURFACE_WINDOW);
    ui_icon_draw(&vc, icon, 8, 8, 16, rgb);
    for (int y = 0; y < 32; y++)
        for (int x = 0; x < 32; x++)
            if (surface_get(&vs, (uint32_t)x, (uint32_t)y) != at(bx + x, by + y))
                return false;
    return true;
}

/* View's square (524, 8) shows `icon` in `text`. */
static bool view_icon_is(int icon)
{
    return square_icon_is(524, 8, icon, UI_TEXT);
}

/* The owner's review (S12): the List and Grid marks follow the view drawn,
 * whatever the chosen flags say: List chosen -> list rows with List
 * marked; Grid chosen -> grid cells with Grid marked. */
static void test_view_marking(void)
{
    struct ui_files_view v;
    struct ui_list list;
    static struct ui_list_item items[3];
    memset(&v, 0, sizeof(v));
    for (int k = 0; k < 3; k++) {
        items[k].name = "x";
        items[k].icon = UI_ICON_NONE;
        items[k].selected = k == 0;
    }
    struct ui_files_layout l;
    v = lay_view(true);
    ui_files_layout((struct rect){ 0, 0, 720, 480 }, 4, &blank, &v, &l);
    for (int k = 0; k < UF_BUTTONS; k++)
        v.enabled[k] = true;
    v.list = &list;
    /* The list, with the flags stale on purpose (Grid "chosen"): View
     * shows the grid's icon (the view it switches to). */
    ui_list_init(&list, UI_LIST_DETAILS, items, 3, ui_files_panel_labels, l.content, 4);
    v.chosen[UF_GRID] = true;
    setup();
    ui_files_draw(&cv, (struct rect){ 0, 0, 720, 480 }, 4, &fonts, &v);
    CHECK(view_icon_is(UI_ICON_GRID));
    CHECK(!view_icon_is(UI_ICON_LIST));
    CHECK_EQ(at(600, 118), UI_CELL_SEL);    /* row 0 selected: the whole row (y 105-132; 1.6a R3: cell.sel) */
    /* The grid, with List "chosen": View shows the list's icon. */
    list.view = UI_LIST_GRID;
    v.chosen[UF_GRID] = false;
    v.chosen[UF_LIST] = true;
    setup();
    ui_files_draw(&cv, (struct rect){ 0, 0, 720, 480 }, 4, &fonts, &v);
    CHECK(view_icon_is(UI_ICON_LIST));
    CHECK(!view_icon_is(UI_ICON_GRID));
    CHECK_EQ(at(220, 120), UI_CELL_SEL);    /* cell 0 selected: (194, 79) 92 x 92 (1.6a R3: cell.sel) */
    CHECK_EQ(at(600, 118), UI_SURFACE_WINDOW);      /* no row across the content */
}

/* The owner's review (S12): Show hidden files unticked -> no dot entries
 * shown or counted; ticked -> shown and counted; unticked again (the folder
 * read again) -> hidden again. The folder as files_app.c reads it
 * (files_folder_add with the checkbox's state) and the status line's count
 * (ui_files_count_text). */
static void test_hidden_count(void)
{
    static struct files_entry e[8];
    static char names[8 * (FILES_NAME_MAX + 1)];
    static const char *const list[5] = { "Work", ".hidden", "notes.txt", ".config", "plan.md" };
    struct files_folder f;
    char out[64];
    for (int pass = 0; pass < 3; pass++) {
        bool ticked = pass == 1;
        files_folder_init(&f, e, 8, names, sizeof(names), ticked);
        for (int k = 0; k < 5; k++)
            files_folder_add(&f, list[k], (uint32_t)strlen(list[k]), k == 0 ? FILES_K_DIR : FILES_K_FILE, 0, 0);
        uint32_t dots = 0;
        for (uint32_t i = 0; i < f.n; i++)
            dots += files_entry_name(&f, i)[0] == '.';
        ui_files_count_text(f.n, "1.0 KiB", "/home", out, sizeof(out));
        CHECK_EQ(f.n, ticked ? 5 : 3);
        CHECK_EQ(dots, ticked ? 2 : 0);
        /* 1.6a R3 (CHANGED): the concept's words, "\xFA" the middle dot (", " and no mount before) */
        CHECK(strcmp(out, ticked ? "5 items \xFA 1.0 KiB free on /home" : "3 items \xFA 1.0 KiB free on /home") == 0);
    }
    ui_files_count_text(1, "0 B", "/", out, sizeof(out));
    CHECK(strcmp(out, "1 item \xFA 0 B free on /") == 0);
    ui_files_count_text(0, "12.3 MiB", "/", out, sizeof(out));
    CHECK(strcmp(out, "0 items \xFA 12.3 MiB free on /") == 0);
    ui_files_count_text(1000, "2.0 GiB", "/home", out, sizeof(out));
    CHECK(strcmp(out, "1000 items \xFA 2.0 GiB free on /home") == 0);
    ui_files_count_text(25, "x", "/", out, 6);              /* cut to its buffer */
    CHECK(strcmp(out, "25 it") == 0);
    ui_files_count_text(25, "x", "/", out, 11);             /* 1.6a R3: cut inside the separator */
    CHECK(strcmp(out, "25 items \xFA") == 0);
    ui_files_count_text(2, "1 B", 0, out, sizeof(out));     /* 1.6a R3: no mount given: none written */
    CHECK(strcmp(out, "2 items \xFA 1 B free on ") == 0);
}

static uint32_t lines_of(const char *s, uint32_t n, uint32_t cols)
{
    return ui_viewer_lines((const uint8_t *)s, n, cols);
}

static void test_viewer_lines(void)
{
    CHECK_EQ(lines_of("", 0, 80), 0);
    CHECK_EQ(lines_of("a\n", 2, 80), 1);
    CHECK_EQ(lines_of("\n\n", 2, 80), 2);
    CHECK_EQ(lines_of("abcdefgh", 8, 4), 2);
    CHECK_EQ(lines_of("abcd\nef", 7, 4), 2);       /* the newline after a full line is consumed */
    CHECK_EQ(lines_of("abc\nef", 6, 4), 2);
    CHECK_EQ(lines_of("\tA", 2, 4), 2);            /* a tab wider than the line takes it */
    CHECK_EQ(lines_of("a\tb", 3, 80), 1);
    uint32_t next = 0;
    CHECK_EQ(ui_viewer_next((const uint8_t *)"a\tbc", 4, 0, 9, &next), 3);   /* a, tab to 8, b; c wraps */
    CHECK_EQ(next, 3);
    CHECK_EQ(ui_viewer_line_start((const uint8_t *)"abcdefgh", 8, 4, 1), 4);
    CHECK_EQ(ui_viewer_line_start((const uint8_t *)"abcdefgh", 8, 4, 9), 8);
}

/* The owner's security rule (S12): control and other non-printable bytes
 * are one '?' cell each, with no other effect. */
static void test_viewer_control_bytes(void)
{
    static const uint8_t odd[] = { 'a', 0x00, 'b', 0x07, 'c', 0x08, 0x1B, '[', '2', 'J', 0x0D, 'd', 0x7F, 0x80, 0xFF,
                                   0x0C, 0x0B, 'e', '\n', 0x0D, 0x0D, 'f' };
    uint8_t plain[sizeof(odd)];
    for (uint32_t i = 0; i < sizeof(odd); i++) {
        uint8_t b = odd[i];
        bool keep = b == '\n' || b == '\t' || (b >= 0x20 && b <= 0x7E);
        plain[i] = keep ? b : 'X';
        CHECK_EQ(ui_viewer_shown(b), (b >= 0x20 && b <= 0x7E) ? (char)b : '?');
    }
    for (uint32_t cols = 1; cols <= 30; cols++) {
        CHECK_EQ(ui_viewer_lines(odd, sizeof(odd), cols), ui_viewer_lines(plain, sizeof(plain), cols));
        uint32_t a = 0, b = 0;
        while (a < sizeof(odd)) {
            uint32_t na = 0, nb = 0;
            CHECK_EQ(ui_viewer_next(odd, sizeof(odd), a, cols, &na), ui_viewer_next(plain, sizeof(plain), b, cols, &nb));
            CHECK_EQ(na, nb);
            if (na <= a)
                break;
            a = na;
            b = nb;
        }
    }
    CHECK_EQ(ui_viewer_lines(odd, sizeof(odd), 80), 2);     /* only the newline ends a line; CRs do not */
    /* Drawn: four control bytes are four '?' cells on one row, a CR among
     * them; printable letters draw none ('?' is the only glyph with pixels). */
    for (uint32_t r = 0; r < 16; r++)
        q_bits[0x3F * 16 + r] = 0xFF;
    static const uint8_t ctl[] = { 0x01, 0x0D, 0x1B, 0x00, 'a', 'b' };
    struct ui_viewer v = { ctl, sizeof(ctl), false, 0, UI_SB_NORMAL, false, 0, 0 };
    setup();
    ui_viewer_draw(&cv, &v, (struct rect){ 0, 0, 400, 300 }, 4, &qfonts);
    for (int k = 0; k < 4; k++)
        CHECK_EQ(at(9 + 8 * k + 3, 41), UI_TEXT);
    CHECK_EQ(at(9 + 8 * 4 + 3, 41), UI_SURFACE_WINDOW);
    CHECK_EQ(at(9 + 3, 41 + 16), UI_SURFACE_WINDOW);        /* no second row: the CR broke nothing */
}

static void test_viewer_scroll(void)
{
    static uint8_t text[200];
    for (int i = 0; i < 200; i++)
        text[i] = (i % 10 == 9) ? '\n' : 'x';               /* 20 lines */
    struct ui_viewer v = { text, sizeof(text), false, 0, UI_SB_NORMAL, false, 0, 0 };
    struct rect r = { 0, 0, 400, 300 };
    uint32_t page = ui_viewer_page(&v, r, 4, &blank);       /* (267 - 16) / 16 = 15 */
    CHECK_EQ(page, 15);
    ui_viewer_scroll(&v, r, 4, &blank, 100);
    CHECK_EQ(v.top, 5);
    ui_viewer_scroll(&v, r, 4, &blank, -2);
    CHECK_EQ(v.top, 3);
    ui_viewer_scroll(&v, r, 4, &blank, -100);
    CHECK_EQ(v.top, 0);
    v.cut = true;                                           /* the bar takes 28 px */
    CHECK_EQ(ui_viewer_page(&v, r, 4, &blank), 13);
}

/* Esc (the owner's condition on the Esc rule, S12): in a rename field it
 * cancels the rename and never closes the window; with the info panel open
 * it closes only the panel; with nothing else, it closes Files (files_app.c
 * acts on ui_files_esc's answer; desktop.c closes the window only for
 * UF_ESC_CLOSE_WINDOW). */
static void test_esc(void)
{
    struct ui_files_view v;
    memset(&v, 0, sizeof(v));
    v.mode = UI_FILES_LIST;
    v.renaming = true;
    CHECK_EQ(ui_files_esc(&v), UF_ESC_CANCEL_RENAME);
    v.renaming = false;
    CHECK_EQ(ui_files_esc(&v), UF_ESC_CLOSE_WINDOW);
    v.mode = UI_FILES_PANEL;
    CHECK_EQ(ui_files_esc(&v), UF_ESC_CLOSE_PANEL);
    v.renaming = true;                      /* (the panel is never shown while renaming) */
    CHECK_EQ(ui_files_esc(&v), UF_ESC_CLOSE_PANEL);
    v.mode = UI_FILES_NOMEM;
    v.renaming = false;
    CHECK_EQ(ui_files_esc(&v), UF_ESC_CLOSE_WINDOW);
}

/* ---- 1.5 stage 13 (Q1, Q2, Q4, D2-D5) ---- */

static void test_layout_s13(void)
{
    struct ui_files_layout l;
    struct ui_files_view v = lay_view(true);
    /* 1.6a R3: the Trash's header: "..." 560, View 524, Delete
     * permanently 488, Empty Trash 452, Restore all 416, Restore 380; no
     * folder buttons; the path 380 - 48 - 121 = 211. */
    v.trash = true;
    ui_files_layout((struct rect){ 0, 0, 720, 480 }, 4, &blank, &v, &l);
    CHECK(same_rect(l.button[UF_RESTORE], 380, 8, 32, 32));
    CHECK(same_rect(l.button[UF_RESTORE_ALL], 416, 8, 32, 32));
    CHECK(same_rect(l.button[UF_EMPTY], 452, 8, 32, 32));
    CHECK(same_rect(l.button[UF_TDELETE], 488, 8, 32, 32));
    CHECK(same_rect(l.button[UF_VIEW], 524, 8, 32, 32));
    CHECK(same_rect(l.button[UF_MORE], 560, 8, 32, 32));
    CHECK(ui_rect_empty(l.button[UF_NEWFOLDER]) && ui_rect_empty(l.button[UF_TRASH]));
    CHECK(ui_rect_empty(l.button[UF_CUT]) && ui_rect_empty(l.button[UF_PASTE]));
    CHECK(same_rect(l.path, 121, 8, 211, 32));
    /* This PC's: Open and "..." only; the path 524 - 48 - 121 = 355. */
    v.trash = false;
    v.thispc = true;
    ui_files_layout((struct rect){ 0, 0, 720, 480 }, 4, &blank, &v, &l);
    CHECK(same_rect(l.button[UF_OPEN], 524, 8, 32, 32));
    CHECK(same_rect(l.button[UF_MORE], 560, 8, 32, 32));
    CHECK(ui_rect_empty(l.button[UF_VIEW]) && ui_rect_empty(l.button[UF_NEWFOLDER]));
    CHECK(same_rect(l.path, 121, 8, 355, 32));
    /* The question panel's buttons in the content (192, 77). */
    CHECK(same_rect(l.button[UF_ASK_CANCEL], 216, 165, 96, 32));
    CHECK(same_rect(l.button[UF_ASK_OK], 320, 165, 128, 32));
    /* every header button is a square (1.6a R3); the panels' are not */
    CHECK(ui_files_square(UF_BACK) && ui_files_square(UF_OPEN) && ui_files_square(UF_TRASH));
    CHECK(ui_files_square(UF_TDELETE) && ui_files_square(UF_NEWFOLDER) && ui_files_square(UF_RESTORE));
    CHECK(ui_files_square(UF_VIEW) && ui_files_square(UF_MORE) && ui_files_square(UF_EMPTY));
    CHECK(!ui_files_square(UF_HIDDEN) && !ui_files_square(UF_ASK_OK) && !ui_files_square(UF_NEWFILE));
    CHECK(!ui_files_square(UF_RENAME) && !ui_files_square(UF_CLOSE));
    CHECK(strcmp(ui_files_tip_texts[UF_NEWFOLDER], "New Folder") == 0);
    CHECK(strcmp(ui_files_tip_texts[UF_RESTORE_ALL], "Restore all") == 0);
    CHECK(strcmp(ui_files_tip_texts[UF_EMPTY], "Empty Trash") == 0);
    CHECK(strcmp(ui_files_tip_texts[UF_MORE], "More") == 0);
    CHECK(strcmp(ui_files_tip_texts[UF_TRASH], "Move to Trash (Delete)") == 0);
    CHECK(strcmp(ui_files_tip_texts[UF_TDELETE], "Delete permanently (Delete)") == 0);
    CHECK(strcmp(ui_files_tip_texts[UF_PASTE], "Paste (Ctrl+V)") == 0);
}

static void test_hit_s13(void)
{
    struct ui_files_layout l;
    struct ui_files_view v = lay_view(true);
    ui_files_layout((struct rect){ 0, 0, 720, 480 }, 4, &blank, &v, &l);
    int32_t i = 0;
    CHECK_EQ(ui_files_hit(&l, &v, 4, &blank, 390, 20, &i), UF_CUT);
    CHECK_EQ(ui_files_hit(&l, &v, 4, &blank, 500, 20, &i), UF_TRASH);
    CHECK_EQ(ui_files_hit(&l, &v, 4, &blank, 350, 20, &i), UF_NEWFOLDER);
    CHECK_EQ(ui_files_hit(&l, &v, 4, &blank, 300, 180, &i), UF_CONTENT);    /* no question: the content */
    v.trash = true;                                     /* the Trash view's own header */
    ui_files_layout((struct rect){ 0, 0, 720, 480 }, 4, &blank, &v, &l);
    CHECK_EQ(ui_files_hit(&l, &v, 4, &blank, 390, 20, &i), UF_RESTORE);
    CHECK_EQ(ui_files_hit(&l, &v, 4, &blank, 430, 20, &i), UF_RESTORE_ALL);
    CHECK_EQ(ui_files_hit(&l, &v, 4, &blank, 460, 20, &i), UF_EMPTY);
    CHECK_EQ(ui_files_hit(&l, &v, 4, &blank, 500, 20, &i), UF_TDELETE);     /* no Move to Trash there */
    CHECK_EQ(ui_files_hit(&l, &v, 4, &blank, 540, 20, &i), UF_VIEW);
    CHECK_EQ(ui_files_hit(&l, &v, 4, &blank, 350, 20, &i), UF_NONE);        /* no New Folder: the grip */
    /* a Trash layout used with the folder's view hits only the folder's
     * buttons (files_shown: the view's own slots) */
    v.trash = false;
    CHECK_EQ(ui_files_hit(&l, &v, 4, &blank, 390, 20, &i), UF_NONE);        /* Restore's rect, not shown */
    v.mode = UI_FILES_ASK;
    CHECK_EQ(ui_files_hit(&l, &v, 4, &blank, 220, 180, &i), UF_ASK_CANCEL);
    CHECK_EQ(ui_files_hit(&l, &v, 4, &blank, 330, 180, &i), UF_ASK_OK);
    CHECK_EQ(ui_files_hit(&l, &v, 4, &blank, 600, 300, &i), UF_PANEL);
    v.mode = UI_FILES_LIST;                             /* the question's buttons only while asking */
    CHECK_EQ(ui_files_hit(&l, &v, 4, &blank, 220, 180, &i), UF_CONTENT);
}

static void test_esc_ask(void)
{
    struct ui_files_view v;
    memset(&v, 0, sizeof(v));
    v.mode = UI_FILES_ASK;
    CHECK_EQ(ui_files_esc(&v), UF_ESC_CANCEL_ASK);
}

static void test_draw_s13(void)
{
    struct ui_files_view v;
    struct files_pathbar pb;
    memset(&v, 0, sizeof(v));
    files_pathbar(FILES_VIEW_TRASH, "", 0, 56, &pb);
    v.mode = UI_FILES_ASK;
    v.bar = UI_FILES_BAR_LIVE;
    v.trash = true;
    v.pb = &pb;
    v.place = 7;
    v.status = "3 items, 1.0 MiB free";
    v.ask_line1 = "Empty the Trash?";
    v.ask_line2 = "3 items will be deleted permanently.";
    v.ask_label = "Empty Trash";
    v.ask_focus = 0;
    v.ask_ring = true;
    for (int k = 0; k < UF_BUTTONS; k++)
        v.enabled[k] = true;
    v.hover = UF_EMPTY;
    setup();
    ui_files_draw(&cv, (struct rect){ 0, 0, 720, 480 }, 4, &fonts, &v);
    CHECK_EQ(at(384, 24), UI_SURFACE_WINDOW);           /* Restore at rest: no fill (380, 8) */
    CHECK_EQ(at(456, 24), UI_SURFACE_HOVER);            /* Empty Trash on hover (452, 8) */
    CHECK_EQ(at(348, 24), UI_SURFACE_WINDOW);           /* no New Folder in the Trash: the grip */
    CHECK_EQ(at(100, 421), UI_ROW_SEL);                 /* Trash the current place (9, 405, 174, 32) */
    CHECK_EQ(at(9, 421), UI_ACCENT);
    CHECK_EQ(at(240, 181), UI_SURFACE_ACTIVE);          /* Cancel (216, 165): ui_style_cancel */
    CHECK_EQ(at(430, 181), UI_ACCENT);                  /* the action (320, 165): ui_style_restart */
    v.ask_state[1] = UI_BUTTON_HOVER;
    setup();
    ui_files_draw(&cv, (struct rect){ 0, 0, 720, 480 }, 4, &fonts, &v);
    CHECK_EQ(at(430, 181), UI_ACCENT_HOVER);
    /* The folder view draws its own header: the hover follows the button
     * (Paste where Empty Trash was). */
    v.trash = false;
    v.mode = UI_FILES_LIST;
    v.hover = UF_PASTE;
    setup();
    ui_files_draw(&cv, (struct rect){ 0, 0, 720, 480 }, 4, &fonts, &v);
    CHECK_EQ(at(456, 24), UI_SURFACE_HOVER);            /* Paste (452, 8) */
    v.hover = UF_EMPTY;                                 /* not the folder's: nothing drawn */
    setup();
    ui_files_draw(&cv, (struct rect){ 0, 0, 720, 480 }, 4, &fonts, &v);
    CHECK_EQ(at(456, 24), UI_SURFACE_WINDOW);
    /* The tooltip kept inside the window: Delete permanently's (27 cells,
     * 232 px) under its square at 488 would end at 720; it ends at 719
     * (the window's inner right), from 487. */
    v.trash = true;
    v.hover = UF_NONE;
    v.tip = UF_TDELETE;
    v.bar = UI_FILES_BAR_NONE;                          /* the content (window colour) behind it */
    setup();
    ui_files_draw(&cv, (struct rect){ 0, 0, 720, 480 }, 4, &fonts, &v);
    CHECK_EQ(at(487, 56), UI_BORDER_PANEL);             /* its left edge */
    CHECK_EQ(at(718, 56), UI_BORDER_PANEL);             /* its right edge */
    CHECK_EQ(at(600, 56), UI_SURFACE);
    CHECK_EQ(at(486, 56), UI_SURFACE_WINDOW);
}

/* 1.5 stage 14b: This PC (its Open square, cards, hit test and picture),
 * a place as a drop target, the band. The window (0, 0, 720, 480) at 100 %
 * with the bar (1.6a R3): Open's square in the header at (524, 8), the
 * content (192, 77, 527, 373); card k at (208, 93 + 72 k, 480, 64), its bar
 * at (276, 123 + 72 k, 200, 8). Each literal worked out by hand (T4). */
static void test_thispc(void)
{
    static struct ui_files_card cards[3] = {
        { "Memory (Live): /, /tmp", "512.0 KiB used, 512.0 KiB free of 1.0 MiB", UI_ICON_MEMORY, true, false, 512, 1024 },
        { "Disk 0 'madire-test': /home (read-only)", "", UI_ICON_DISK, true, true, 3, 4 },
        { "CD drive: not used", "", UI_ICON_CD, false, false, 0, 0 },
    };
    struct ui_files_layout l;
    struct ui_files_view v = lay_view(true);
    struct files_pathbar pb;
    int32_t i;
    v.thispc = true;
    ui_files_layout((struct rect){ 0, 0, 720, 480 }, 4, &blank, &v, &l);
    CHECK(same_rect(l.button[UF_OPEN], 524, 8, 32, 32));
    CHECK(same_rect(l.content, 192, 77, 527, 373));
    CHECK(same_rect(ui_files_card_rect(&l, 4, 0), 208, 93, 480, 64));
    CHECK(same_rect(ui_files_card_rect(&l, 4, 2), 208, 237, 480, 64));
    v.cards = cards;
    v.ncards = 3;
    v.card_sel = 1;
    v.card_hover = 2;
    v.place = 8;
    for (int k = 0; k < UF_BUTTONS; k++)
        v.enabled[k] = true;
    /* the hit test: Open and "..." in the header, the folder's buttons
     * gone, the cards in the content */
    CHECK_EQ(ui_files_hit(&l, &v, 4, &blank, 540, 20, &i), UF_OPEN);
    CHECK_EQ(ui_files_hit(&l, &v, 4, &blank, 570, 20, &i), UF_MORE);
    CHECK_EQ(ui_files_hit(&l, &v, 4, &blank, 500, 20, &i), UF_NONE);      /* Move to Trash's place: the grip */
    CHECK_EQ(ui_files_hit(&l, &v, 4, &blank, 300, 110, &i), UF_CONTENT);
    CHECK_EQ(i, 0);
    CHECK_EQ(ui_files_hit(&l, &v, 4, &blank, 687, 93, &i), UF_CONTENT);   /* card 0's top right pixel */
    CHECK_EQ(i, 0);
    CHECK_EQ(ui_files_hit(&l, &v, 4, &blank, 688, 93, &i), UF_CONTENT);   /* right of it */
    CHECK_EQ(i, -1);
    CHECK_EQ(ui_files_hit(&l, &v, 4, &blank, 300, 160, &i), UF_CONTENT);  /* between cards 0 and 1 */
    CHECK_EQ(i, -1);
    CHECK_EQ(ui_files_hit(&l, &v, 4, &blank, 300, 270, &i), UF_CONTENT);
    CHECK_EQ(i, 2);
    v.ncards = 2;                                               /* no CD drive: no third card */
    CHECK_EQ(ui_files_hit(&l, &v, 4, &blank, 300, 270, &i), UF_CONTENT);
    CHECK_EQ(i, -1);
    v.ncards = 3;
    /* the picture */
    files_pathbar(FILES_VIEW_THISPC, "/", 1, ui_files_path_cells(&l, 4, &blank), &pb);
    v.pb = &pb;
    v.hover = UF_OPEN;
    setup();
    ui_files_draw(&cv, (struct rect){ 0, 0, 720, 480 }, 4, &fonts, &v);
    CHECK_EQ(at(448, 93), UI_BORDER);                   /* card 0's edge (at rest) */
    CHECK_EQ(at(620, 136), UI_SURFACE);                 /* card 0's fill, right of its bar */
    CHECK_EQ(at(326, 127), UI_ACCENT);                  /* its bar: 512 of 1024 = 100 of 200 px used */
    CHECK_EQ(at(426, 127), UI_BORDER);                  /* the rest of the track */
    CHECK_EQ(at(448, 165), UI_ACCENT);                  /* card 1 selected: its accent edge */
    CHECK_EQ(at(620, 208), UI_SURFACE_ACTIVE);
    CHECK_EQ(at(326, 199), UI_TEXT_MUTED);              /* read-only: 150 of 200 px in text.muted */
    CHECK_EQ(at(620, 270), UI_SURFACE_HOVER);           /* card 2 under the pointer, no bar */
    CHECK_EQ(at(352, 270), UI_SURFACE_HOVER);
    CHECK_EQ(at(700, 400), UI_SURFACE_WINDOW);          /* the content's fill below the cards */
    CHECK_EQ(at(137, 23), UI_ACCENT_PRESSED);           /* the path's This PC icon (129, 16): its screen
                                                         * (1.6a R3, the owner: accent was 2.74:1) */
    CHECK_EQ(at(492, 24), UI_SURFACE_WINDOW);           /* no square where Move to Trash is in a folder */
    CHECK_EQ(at(528, 24), UI_SURFACE_HOVER);            /* Open on hover (524, 8) */
    /* a place as a drop target: Documents (2) at (9, 177, 174, 32) */
    v.drop_on = true;
    v.drop_place = 2;
    setup();
    ui_files_draw(&cv, (struct rect){ 0, 0, 720, 480 }, 4, &fonts, &v);
    CHECK_EQ(at(100, 193), UI_SURFACE_HOVER);
    CHECK_EQ(at(100, 177), UI_ACCENT);
    v.drop_on = false;
    setup();
    ui_files_draw(&cv, (struct rect){ 0, 0, 720, 480 }, 4, &fonts, &v);
    CHECK_EQ(at(100, 193), UI_SURFACE_SIDE);
}

/* 1.5 stage 15c (note (17)(b); the owner's decisions: 24 dp rows, the
 * window 720 x 552 dp, the tree clipped to the sidebar): This PC's chevron
 * (its last 36 dp: UF_TREE); the tree's rows from This PC's bottom, 24 dp
 * each, hit only while unfolded, only as many as tree_n and only inside the
 * sidebar; in the 720 x 480 window the rows lie below the sidebar's bottom
 * (450), nothing hits and nothing is drawn over the status line; a card's
 * info panel has its own Close (panel_close_card). */
static void test_tree(void)
{
    static const char *const names[3] = { "Memory", "madire-test", "CD drive" };
    struct ui_files_layout l, t;
    struct ui_files_view v = lay_view(true);
    int32_t i = -1;
    /* 720 x 552: the sidebar (1, 77, 190, 445); This PC (9, 373, 174, 32),
     * its rows from 405, 24 each; Trash below This PC (folded: 405). */
    ui_files_layout((struct rect){ 0, 0, 720, 552 }, 4, &blank, &v, &t);
    CHECK(same_rect(t.side, 1, 77, 190, 445));                      /* 373 + 72 */
    CHECK_EQ(t.tree_rows, 0);
    CHECK(same_rect(ui_files_place_rect(&t, 4, UI_FILES_PLACES - 1), 9, 373, 174, 32));
    CHECK(same_rect(ui_files_place_rect(&t, 4, 7), 9, 405, 174, 32));
    CHECK(same_rect(ui_files_tree_rect(&t, 4, 0), 9, 405, 174, 24));
    CHECK(same_rect(ui_files_tree_rect(&t, 4, 2), 9, 453, 174, 24));
    CHECK_EQ(ui_files_hit(&t, &v, 4, &blank, 160, 385, &i), UF_TREE);   /* the chevron's 36 dp (147-182) */
    CHECK_EQ(i, UI_FILES_PLACES - 1);
    CHECK_EQ(ui_files_hit(&t, &v, 4, &blank, 100, 385, &i), UF_PLACE);  /* This PC itself */
    CHECK_EQ(i, UI_FILES_PLACES - 1);
    CHECK_EQ(ui_files_hit(&t, &v, 4, &blank, 100, 410, &i), UF_PLACE);  /* folded: Trash there */
    CHECK_EQ(i, 7);
    v.tree_open = true;
    v.tree_n = 3;
    for (int k = 0; k < 3; k++) {
        v.tree_icon[k] = k == 0 ? UI_ICON_MEMORY : k == 1 ? UI_ICON_DISK : UI_ICON_CD;
        v.tree_name[k] = names[k];
    }
    ui_files_layout((struct rect){ 0, 0, 720, 552 }, 4, &blank, &v, &t);
    CHECK_EQ(t.tree_rows, 3);
    CHECK(same_rect(ui_files_place_rect(&t, 4, 7), 9, 477, 174, 32));  /* Trash after the three rows */
    CHECK_EQ(ui_files_hit(&t, &v, 4, &blank, 100, 410, &i), UF_PLACE);
    CHECK_EQ(i, UI_FILES_PLACES);
    CHECK_EQ(ui_files_hit(&t, &v, 4, &blank, 100, 440, &i), UF_PLACE);
    CHECK_EQ(i, UI_FILES_PLACES + 1);
    CHECK_EQ(ui_files_hit(&t, &v, 4, &blank, 100, 476, &i), UF_PLACE);
    CHECK_EQ(i, UI_FILES_PLACES + 2);
    CHECK_EQ(ui_files_hit(&t, &v, 4, &blank, 100, 478, &i), UF_PLACE);  /* Trash */
    CHECK_EQ(i, 7);
    CHECK_EQ(ui_files_hit(&t, &v, 4, &blank, 100, 515, &i), UF_NONE);   /* below Trash, in the sidebar */
    CHECK_EQ(ui_files_hit(&t, &v, 4, &blank, 160, 410, &i), UF_PLACE);  /* a row's right end: the row */
    v.tree_n = 2;                                                       /* no CD drive: two rows, Trash at 453 */
    ui_files_layout((struct rect){ 0, 0, 720, 552 }, 4, &blank, &v, &t);
    CHECK_EQ(ui_files_hit(&t, &v, 4, &blank, 100, 460, &i), UF_PLACE);
    CHECK_EQ(i, 7);
    v.tree_n = 3;
    /* The 720 x 480 window: the sidebar ends at 450; the rows are cut
     * there, Trash (477) is out of it. */
    ui_files_layout((struct rect){ 0, 0, 720, 480 }, 4, &blank, &v, &l);
    CHECK(same_rect(l.side, 1, 77, 190, 373));
    CHECK_EQ(ui_files_hit(&l, &v, 4, &blank, 100, 448, &i), UF_PLACE); /* row 1's foot, still in the sidebar */
    CHECK_EQ(i, UI_FILES_PLACES + 1);
    CHECK(ui_files_hit(&l, &v, 4, &blank, 100, 460, &i) != UF_PLACE); /* row 2 under the status line */
    CHECK(ui_files_hit(&l, &v, 4, &blank, 100, 478, &i) != UF_PLACE); /* Trash under it */
    /* Drawn: the status line's part under the sidebar is the same folded or
     * unfolded (the rows and Trash clipped to the sidebar). */
    static struct ui_files_card cards[3] = {
        { "Memory: /, /tmp", "", UI_ICON_MEMORY, true, false, 1, 2 },
        { "Disk 0 'madire-test': /home", "", UI_ICON_DISK, true, false, 1, 2 },
        { "CD drive: not used", "", UI_ICON_CD, false, false, 0, 0 },
    };
    static uint32_t before[30][190];
    struct files_pathbar pb;
    files_pathbar(FILES_VIEW_THISPC, "/", 1, ui_files_path_cells(&l, 4, &blank), &pb);
    v.pb = &pb;
    v.thispc = true;
    v.cards = cards;
    v.ncards = 3;
    v.card_sel = v.card_hover = -1;
    v.place = 8;
    v.tree_open = false;
    setup();
    ui_files_draw(&cv, (struct rect){ 0, 0, 720, 480 }, 4, &fonts, &v);
    for (int y = 0; y < 30; y++)
        for (int x = 0; x < 190; x++)
            before[y][x] = at(1 + x, 450 + y);
    v.tree_open = true;
    setup();
    ui_files_draw(&cv, (struct rect){ 0, 0, 720, 480 }, 4, &fonts, &v);
    int differ = 0;
    for (int y = 0; y < 30; y++)
        for (int x = 0; x < 190; x++)
            differ += at(1 + x, 450 + y) != before[y][x];
    CHECK_EQ(differ, 0);
    CHECK_EQ(at(140, 446), UI_SURFACE_SIDE);            /* row 1's foot: the sidebar's fill */
    /* A card's info panel: its Close below the six rows and the bar's row;
     * the item panel's Close place is the panel there. */
    CHECK(same_rect(l.panel_close_card, 288, 313, 64, 32));
    CHECK(same_rect(l.panel_close, 288, 257, 64, 32));
    v.mode = UI_FILES_PANEL;
    v.panel_card = true;
    CHECK_EQ(ui_files_hit(&l, &v, 4, &blank, 300, 320, &i), UF_CLOSE);
    CHECK_EQ(ui_files_hit(&l, &v, 4, &blank, 300, 265, &i), UF_PANEL);
    v.panel_card = false;
    CHECK_EQ(ui_files_hit(&l, &v, 4, &blank, 300, 265, &i), UF_CLOSE);
    CHECK_EQ(ui_files_hit(&l, &v, 4, &blank, 300, 320, &i), UF_PANEL);
}

static void test_band_frame(void)
{
    struct ui_files_view v;
    struct files_pathbar pb;
    struct ui_list list;
    static struct ui_list_item items[3];
    struct ui_files_layout l;
    memset(&v, 0, sizeof(v));
    for (int k = 0; k < 3; k++) {
        items[k].name = "x";
        items[k].icon = UI_ICON_NONE;
    }
    v = lay_view(true);
    ui_files_layout((struct rect){ 0, 0, 720, 480 }, 4, &blank, &v, &l);
    files_pathbar(FILES_VIEW_FOLDER, "/home/user", 10, 16, &pb);
    ui_list_init(&list, UI_LIST_DETAILS, items, 3, ui_files_panel_labels, l.content, 4);
    v.pb = &pb;
    v.list = &list;
    v.band_on = true;
    v.band = (struct rect){ 300, 300, 100, 50 };
    setup();
    ui_files_draw(&cv, (struct rect){ 0, 0, 720, 480 }, 4, &fonts, &v);
    CHECK_EQ(at(350, 300), UI_ACCENT);                  /* the band's top */
    CHECK_EQ(at(300, 320), UI_ACCENT);                  /* its left */
    CHECK_EQ(at(399, 349), UI_ACCENT);                  /* its bottom right */
    CHECK_EQ(at(350, 325), UI_SURFACE_WINDOW);          /* no fill */
    v.band = (struct rect){ 300, 100, 100, 200 };       /* above the list's body: clipped there */
    setup();
    ui_files_draw(&cv, (struct rect){ 0, 0, 720, 480 }, 4, &fonts, &v);
    CHECK(at(350, 100) != UI_ACCENT);
    CHECK_EQ(at(300, 250), UI_ACCENT);
}

int main(void)
{
    printf("test_ui_files\n");
    RUN(test_tree);                 /* 1.5 stage 15c */
    RUN(test_thispc);               /* 1.5 stage 14b */
    RUN(test_band_frame);
    RUN(test_layout_s13);           /* 1.5 stage 13 */
    RUN(test_hit_s13);
    RUN(test_esc_ask);
    RUN(test_draw_s13);
    RUN(test_esc);
    RUN(test_layout);
    RUN(test_hit);
    RUN(test_draw_marks);
    RUN(test_status_dot);           /* 1.6a R3 */
    RUN(test_view_marking);
    RUN(test_hidden_count);
    RUN(test_viewer_lines);
    RUN(test_viewer_control_bytes);
    RUN(test_viewer_scroll);
    return unit_report("test_ui_files");
}
