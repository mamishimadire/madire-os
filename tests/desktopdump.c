/*
 * The desktop toolkit as a host tool (1.3 stage 2): the pure toolkit code
 * (kernel/display/ui_*.c, icons.c, coverage_core.c, with the console
 * fonts, regular and bold) draws one of the stage's test scenes on a
 * screen, as the kernel will on its back buffer, and the screen is written
 * as a PPM (P6). Part static compares it with tests/desktop_ref.py, the
 * independent reference, pixel for pixel.
 *
 *     desktopdump WIDTH HEIGHT BYTES_PER_PIXEL SCENE OUT.ppm
 *
 * SCENE is prims (rectangles, clipping, rounded rectangles and frames,
 * text in both weights at every scale, two damage lists), icons (every
 * icon at every scale at 16 and 24 dp and at the screen's scale at 32 and
 * 48 dp, on the backgrounds of the Design Guide's contrast table, and
 * clipped) or widgets (labels in every alignment and both weights, and
 * every button in each state the Design Guide defines, at the screen's
 * scale and at 125 %). 1.3 stage 3b: also background (the wallpaper with
 * the M) and taskbar, the desktop's own pictures (kernel/display/desktop_core.h; the functions
 * below say how each is drawn). The first three scenes are test
 * arrangements, not the desktop's layout; desktop_ref.py lays them out
 * from the same description:
 *   - the scale s is the console's (fbcon_layout); d(n) = ui_px(n, s);
 *   - the screen starts filled with bg.deep;
 *   - a flow places boxes left to right from (margin, margin) with `gap`
 *     between them; a box that would cross the right margin (unless it is
 *     the first of its row) starts a new row, `gap` below the row's
 *     tallest box; a break starts a new row likewise.
 * Prints one line (SCENE ...: the scale, the flow's last row's bottom and
 * the damage lists). Exit status 1 on any error.
 *
 * 1.3 stage 4a: the window scenes (kernel/display/ui_window.h, ui_about.h):
 * on bg.deep, two About windows placed by the window manager (the first
 * centred above the taskbar, the second 24 dp further: the place taken),
 * the first inactive, the second active with its close button normal
 * (windows), on hover (windows_hover) or pressed (windows_pressed), each
 * window painted on its own surface and composed through ui_blit_round,
 * the first then the second, as the compositor does; windows_exposed is
 * the windows scene painted directly in tiles of 97 x 61 pixels from
 * (-7, -13) (the exposure path without surfaces, docs/plans/1.3.md, C4,
 * A1). The values: Version 1.3, a boot loader's name longer than the
 * column (cut, ui_about.h), 2560x1440x32, 127 MB. Built with -DUI_TRACE: with
 * the environment variable DESKTOP_PAIRS set to a file, every scene
 * appends to it the colour pairs it drew (kernel/display/ui_trace.h), one
 * line each: PAIR <text|icon|state|carried-bar|carried-pointer>
 * <foreground RRGGBB> <background RRGGBB> <pixels> <scene> (the carried
 * kinds since 1.3 stage 5).
 *
 * 1.3 stage 4b: the Console window's scenes (kernel/display/ui_console.h):
 * on bg.deep, the Console window placed by the window manager with a fixed
 * grid in it (desktop_ref.py's DUMP_GRID: cell i, row r, column c, holds
 * character (7i + r) mod 256 in colour slot (r + c) mod 16 on slot (r div
 * 5) mod 8, the VGA's default palette; both bottom corner cells a full
 * block, white on blue; the cursor in the bottom-left one), active
 * (console) or inactive (console_inactive); console_about: the Console
 * window, then an About window opened over it (the Console window
 * inactive, the About window active), each painted on its own surface and
 * composed through ui_blit_round; console_exposed: console_about painted
 * directly in tiles of 97 x 61 pixels from (-7, -13) (the exposure path).
 *
 * 1.5 stage 8: chrome, chrome_hover, chrome_max (the title-bar buttons,
 * a maximised window) and taskbuttons (the taskbar's window buttons in
 * each state, the Alt+Tab ring); see scene_chrome and scene_taskbuttons.
 *
 * 1.5 stage 10: textfield, list, grid and scrollbar (kernel/display/
 * ui_textfield.h, ui_list.h): eight text fields on a surface.window panel;
 * two lists (20 items scrolled, a range selected, the ring on an item not
 * selected, the thumb; 3 items, the first selected with the ring); two
 * grids (14 items; the second scrolled a line, the thumb on hover); eight
 * scroll bars in their states; see scene_textfield and the three after it
 * (tests/desktop_ref.py builds the same items).
 *
 * 1.3 stage 5: the menus, the M button and the Restart dialog
 * (kernel/display/ui_menu.h, ui_dialog.h, desktop_core.h), each on bg.deep
 * with the taskbar (the clock 09:41) and its M button: mbutton_hover,
 * mbutton_pressed (the button alone); menu_mouse (the M menu as the mouse
 * opens it, no row selected, the M button open), menu_key (About selected
 * with the focus ring, as the Super key opens it), menu_hover (Restart
 * selected by the pointer; 1.5 stage 6: the row Power...); menu_desktop
 * (the desktop menu for a hot spot 10 dp left of the screen's right edge
 * and above the taskbar, so moved left and up, its second row selected);
 * the dialog (1.5 stage 6: the power dialog, Cancel, Restart, Shut down):
 * dialog (Cancel focused, no ring, its close button on hover), dialog_key
 * (the ring on Cancel, Shut down on hover; Restart until 1.5),
 * dialog_tab (Restart focused with the ring, Cancel on hover),
 * dialog_pressed_cancel (Cancel pressed, the ring on Restart),
 * dialog_pressed_restart (Restart pressed, the ring on Cancel),
 * dialog_pressed_shutdown (1.5 stage 6: Shut down pressed, the ring on
 * Cancel).
 * menu_tiles and dialog_tiles are menu_key and dialog_tab painted in tiles
 * of 97 x 61 pixels from (-7, -13) (as the compositor paints them, clipped
 * to each damaged rectangle); they record no colour pair (a mark's colour
 * under it is read before the tile that holds it is drawn).
 * 1.5 stage 15e (note (17)(d)): the M menu is the M panel (menu_mouse,
 * menu_key and menu_hover show it with its apps alone: no tile, Files with
 * the ring, About on hover); and the panel with six pins (panel_pins
 * below: two home folders' emblems, a folder, a text file, a long name
 * cut with "...", a link), nine tiles in two rows: panel_pins (as the
 * mouse opens it), panel_hover (a pin on hover), panel_power (Power...
 * with the ring), panel_tilemenu (a pinned tile's menu over the panel at
 * its tile's centre, Copy as path on hover); and panel_ring, the panel
 * full (32 pins: the six and "Pin 06" to "Pin 31", folders), the ring on
 * the last tile, on its page (2 of 2 where the rows do not all fit) with
 * the page dots; see scene_panel.
 * 1.6a R4-3: the App grid (ui_appgrid.h) over the Glow's frosted copy,
 * the taskbar over the same copy at Medium with the App grid button open:
 * appgrid (as the mouse opens it, nothing selected), appgrid_key (by the
 * keyboard, Files with the ring), appgrid_search ("co" typed, the field
 * focused), appgrid_none ("zz": "No apps match"), appgrid_nosearch
 * (search off: no field, Files selected) and appgrid_plain (no backdrop:
 * the Glow dimmed in place, as with glass=off); apps_hover and
 * apps_pressed are the taskbar with the App grid button in that state;
 * see scene_appgrid.
 * 1.6a S4b: a scene's name with "_light" after it is that scene with the
 * Light palette (ui_palette_light) and the Light wallpaper; refused for the
 * scenes drawn on this file's own fixed Dark grounds (prims, icons,
 * widgets, textsampler, fileicons, storageicons, list, grid, scrollbar,
 * taskbar). A pairs file names the scene without "_light".
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "kernel/display/desktop_core.h"
#include "kernel/display/fbcon_core.h"
#include "kernel/display/tokens.h"
#include "kernel/display/ui_about.h"
#include "kernel/display/ui_appgrid.h"        /* 1.6a R4-3 */
#include "kernel/display/ui_console.h"
#include "kernel/display/ui_deskdraw.h"
#include "kernel/display/ui_deskicons.h"
#include "kernel/display/ui_dialog.h"
#include "kernel/display/ui_draw.h"
#include "kernel/display/ui_fx.h"             /* 1.6a R1 */
#include "kernel/display/ui_files.h"
#include "kernel/display/ui_font.h"
#include "kernel/display/ui_frost.h"          /* 1.6a R4-2c: taskglass */
#include "kernel/display/ui_icon.h"
#include "kernel/display/ui_list.h"
#include "kernel/display/ui_menu.h"
#include "kernel/display/ui_rect.h"
#include "kernel/display/ui_settings.h"       /* 1.6a S4c */
#include "kernel/display/ui_textfield.h"
#include "kernel/display/ui_theme.h"        /* 1.6a S4b: the Light scenes */
#include "kernel/display/ui_viewer.h"        /* 1.5 stage 15d: viewer_sel */
#include "kernel/display/ui_trace.h"
#include "kernel/display/ui_widget.h"
#include "kernel/display/ui_window.h"

static bool dump_light;                 /* 1.6a S4b: a <base>_light scene (main) */

/* 1.6a S4b: the Glow as desktop.c sets it up for the theme. */
static void dump_glow(struct wallpaper *wp, uint32_t w, uint32_t h, uint32_t scale)
{
    wallpaper_setup_glow(wp, w, h, scale);
    wp->light_theme = dump_light;
}

/* ---- 1.6a R2: the interface font (Inter, the module madire-ui.font) ----
 *
 * With the environment variable DESKTOP_FONT set to the module's file, the
 * scenes are drawn as the kernel draws them with the module loaded: the
 * module checked (uifont_check), the faces 13/400 and 13/600 of the
 * screen's scale step registered (ui_fonts_use_aa) for that step only, as
 * desktop.c's desk_uifont_open does; the other steps keep the bitmap font.
 * Without it, the bitmap font everywhere (the pictures of before R2). A
 * module refused is an error (exit status 1). */
static struct uifont_face dump_uf_face[2];
static struct uifont_font dump_uf_font[2];
static struct uifont_face dump_uf_more_face[3];     /* 1.6a R3: small 12/400, label 12/500, heading 11/600 */
static struct uifont_font dump_uf_more[3];
static const uint8_t *dump_uf_data;     /* the module read, for the text sampler's other faces */
static uint32_t dump_uf_size;

static int dump_font_load(uint32_t step)
{
    const char *path = getenv("DESKTOP_FONT");
    if (!path || !*path)
        return 0;
    FILE *fp = fopen(path, "rb");
    if (!fp) {
        fprintf(stderr, "desktopdump: DESKTOP_FONT %s: cannot open\n", path);
        return 1;
    }
    static uint8_t *data;
    long size = fseek(fp, 0, SEEK_END) == 0 ? ftell(fp) : -1;
    if (size > 0 && fseek(fp, 0, SEEK_SET) == 0 && (data = malloc((size_t)size)) != NULL &&
        fread(data, 1, (size_t)size, fp) != (size_t)size)
        size = -1;
    fclose(fp);
    if (size <= 0 || !data) {
        fprintf(stderr, "desktopdump: DESKTOP_FONT %s: cannot read\n", path);
        return 1;
    }
    struct uifont_check ck;
    char why[96];
    struct ui_fonts bitmap;
    if (size > 0xFFFFFFFFL || uifont_check(data, (uint32_t)size, &ck) != UIFONT_OK ||
        !ui_fonts_for_scale(step, &bitmap)) {
        uifont_reason(&ck, why, sizeof(why));
        fprintf(stderr, "desktopdump: DESKTOP_FONT %s refused (%s)\n", path, why);
        return 1;
    }
    if (!uifont_find(data, (uint32_t)size, 13, 400, step * 25, &dump_uf_face[0]) ||
        !uifont_find(data, (uint32_t)size, 13, 600, step * 25, &dump_uf_face[1])) {
        fprintf(stderr, "desktopdump: DESKTOP_FONT %s: no 13/400 and 13/600 at %u %%\n", path, step * 25);
        return 1;
    }
    uifont_as_font(&dump_uf_face[0], bitmap.regular, &dump_uf_font[0]);
    uifont_as_font(&dump_uf_face[1], bitmap.regular, &dump_uf_font[1]);
    ui_fonts_use_aa(step, &dump_uf_font[0].f, &dump_uf_font[1].f);
    /* 1.6a R3: the small, label and heading faces, as desktop.c's
     * desk_font does (each missing one: regular in its place). */
    static const uint16_t more[3][2] = { { 12, 400 }, { 12, 500 }, { 11, 600 } };
    const struct font *got[3] = { 0, 0, 0 };
    for (int i = 0; i < 3; i++)
        if (uifont_find(data, (uint32_t)size, more[i][0], more[i][1], step * 25, &dump_uf_more_face[i])) {
            uifont_as_font(&dump_uf_more_face[i], bitmap.regular, &dump_uf_more[i]);
            got[i] = &dump_uf_more[i].f;
        }
    ui_fonts_use_aa_more(got[0], got[1], got[2]);
    dump_uf_data = data;
    dump_uf_size = (uint32_t)size;
    return 0;
}

/* The desktop's layout as desktop.c's desk_begin makes it: the console's
 * font first, then the clock's box measured in the interface's fonts. 1.6a
 * R4-2c: the time bold, the date small (desktop_layout_clock2), the date
 * fixed (desktop_ref.py's TEST_DATE, a test boot's), the magnify instant
 * (a test boot's). */
static bool dump_layout(struct desktop_layout *l, const struct surface *s, const struct fbcon_layout *cl)
{
    struct ui_fonts f;
    if (!desktop_layout(l, s->width, s->height, cl->scale, cl->font) || !ui_fonts_for_scale(cl->scale, &f))
        return false;
    desktop_layout_clock2(l, f.bold, ui_fonts_small(&f));
    memcpy(l->date, "1 Dec", sizeof("1 Dec"));
    l->dock.instant = true;
    return true;
}

/* 1.6a R4-2c: the dock with wm's slots, the tile at slot `hot`'s rest
 * centre under the pointer (-1: none), as desktop.c's desk_dock_step;
 * the window manager told of the dock. */
static void dump_dock(struct desktop_layout *l, struct ui_wm *wm, int hot)
{
    struct ui_task_slot sl[UI_TASK_SLOTS];
    desktop_layout_slots(l, (int32_t)ui_wm_task_slots(wm, sl));
    ui_wm_set_dock(wm, &l->dock, DESKTOP_DOCK_LEAD);
    struct rect r = desktop_dock_slot(l, hot);
    if (!ui_rect_empty(r))
        desktop_dock_hot(l, r.x + r.w / 2, r.y + r.h / 2, true, 0, 0);
}

/* ---- The colour pairs drawn (ui_trace.h) ---- */

struct pair {
    int kind;
    uint32_t fg, bg;
    unsigned long n;
};
static struct pair pairs[1024];         /* 1.6a S4c-2: was 512; the App grid's fourth label filled it */
static int n_pairs, pairs_lost;
static bool trace_off;                  /* 1.3 stage 5: the tiled scenes record nothing */

/* 1.6a R1: the colours a translucent fill wrote, each with its token
 * (UI_TRACE_UNDER), an open-addressed table (one scene per run). */
#define UNDER_SLOTS 262144              /* 1.6a R4-2c: the bar over the frosted copy writes many colours */
static struct { uint32_t written, token; bool used; } under[UNDER_SLOTS];

static int under_n;                     /* 1.6a R4-2c: the table's entries */
static bool trace_tile;                 /* 1.6a R4-2c: between a tile's marks (ui_trace.h) */

void ui_trace(int kind, uint32_t fg, uint32_t bg)
{
    if (trace_off)
        return;
    if (kind == UI_TRACE_TILE_MARK) {
        trace_tile = fg != 0;
        return;
    }
    if (kind == UI_TRACE_EDGE && trace_tile)
        kind = UI_TRACE_TILE_EDGE;
    uint32_t h = (fg * 2654435761u) % UNDER_SLOTS;
    if (kind == UI_TRACE_UNDER) {
        while (under[h].used && under[h].written != fg)
            h = (h + 1) % UNDER_SLOTS;
        if (!under[h].used) {
            if (under_n >= UNDER_SLOTS * 3 / 4) {   /* 1.6a R4-2c: never full (the probe would not end) */
                pairs_lost++;
                return;
            }
            under_n++;
        }
        under[h].used = true;
        under[h].written = fg;
        under[h].token = bg;
        return;
    }
    for (uint32_t k = (bg * 2654435761u) % UNDER_SLOTS; under[k].used; k = (k + 1) % UNDER_SLOTS)
        if (under[k].written == bg) {
            bg = under[k].token;
            break;
        }
    for (int i = 0; i < n_pairs; i++)
        if (pairs[i].kind == kind && pairs[i].fg == fg && pairs[i].bg == bg) {
            pairs[i].n++;
            return;
        }
    if (n_pairs == (int)(sizeof(pairs) / sizeof(pairs[0]))) {
        pairs_lost++;
        return;
    }
    pairs[n_pairs++] = (struct pair){ kind, fg, bg, 1 };
}

static int write_pairs(const char *scene)
{
    const char *path = getenv("DESKTOP_PAIRS");
    static const char *const kinds[11] = { "text", "icon", "state", "carried-bar", "carried-pointer", "logo",
                                           "edge", "under", "cut", "tile-mark", "tile-edge" };
    /* 1.6a R3: cut (under is never a pair); 1.6a R4-2c: tile-edge (tile-mark is never one) */
    if (!path)
        return 0;
    FILE *f = fopen(path, "a");
    if (!f)
        return 1;
    for (int i = 0; i < n_pairs; i++)
        fprintf(f, "PAIR %s %06X %06X %lu %s\n", kinds[pairs[i].kind], pairs[i].fg, pairs[i].bg, pairs[i].n, scene);
    if (pairs_lost)
        fprintf(f, "PAIRS LOST %d %s\n", pairs_lost, scene);
    return fclose(f) != 0 || pairs_lost;
}

/* 1.6a R1: the effects' memory, as the kernel maps it (desktop.c's
 * DESK_FX_*: 4 pages of masks, 4 of corner scratch). */
static uint16_t dump_fx_masks[4 * 4096 / 2];
static uint32_t dump_fx_scratch[4 * 4096 / 4];
static struct ui_fx dump_fx;

/* A window as desktop.c's windows layer draws it: with fx through
 * ui_window_draw_fx (from its surface `src`, or painted here), else from
 * its surface through its rounded shape, or painted here. */
static void dump_window(const struct ui_canvas *c, const struct ui_window *w, const struct surface *src, bool active,
                        enum ui_button_state st, uint32_t sc, const struct ui_fonts *f)
{
    if (w->fx)
        ui_window_draw_fx(c, w, w->r, src, active, st, sc, f);
    else if (src)
        ui_blit_round(c, w->r, src, ui_window_radius(sc), UI_CORNERS_ALL);
    else
        ui_window_draw(c, w, w->r, active, st, sc, f);
}

struct flow {
    int32_t w, margin, gap;
    int32_t x, y, row_h;
};

static void flow_init(struct flow *f, int32_t w, int32_t margin, int32_t gap)
{
    *f = (struct flow){ w, margin, gap, margin, margin, 0 };
}

static void flow_break(struct flow *f)
{
    if (f->x != f->margin) {
        f->x = f->margin;
        f->y += f->row_h + f->gap;
        f->row_h = 0;
    }
}

static struct rect flow_place(struct flow *f, int32_t w, int32_t h)
{
    if (f->x != f->margin && f->x + w > f->w - f->margin)
        flow_break(f);
    struct rect r = { f->x, f->y, w, h };
    f->x += w + f->gap;
    if (h > f->row_h)
        f->row_h = h;
    return r;
}

static int32_t flow_bottom(const struct flow *f)
{
    return f->y + f->row_h;
}

static uint32_t S;              /* the screen's scale */

static int32_t d(int32_t dp)
{
    return ui_px(dp, S);
}

/* ---- prims ---- */

static void frame_list(const struct ui_canvas *c, const struct ui_damage *dl, uint32_t rgb)
{
    for (uint32_t i = 0; i < dl->n; i++)
        ui_frame_round(c, dl->r[i], 0, 1, 0, rgb);
}

static void scene_prims(struct ui_canvas *c, int32_t W, int32_t H)
{
    struct ui_fonts fonts[4];
    static const uint32_t scales[4] = { 4, 5, 6, 8 };
    for (int i = 0; i < 4; i++)
        ui_fonts_for_scale(scales[i], &fonts[i]);

    /* Fills reaching past the left, right and top edges. */
    ui_fill(c, (struct rect){ -d(8), d(8), d(40), d(24) }, UI_SURFACE);
    ui_fill(c, (struct rect){ W - d(24), d(8), d(48), d(24) }, UI_SURFACE_WINDOW);
    ui_fill(c, (struct rect){ d(48), -d(10), d(32), d(24) }, UI_SURFACE_ACTIVE);

    struct flow f;
    flow_init(&f, W, d(16), d(8));
    f.y = d(40);
    /* Rounded rectangles: radii, then corners, then odd sizes. */
    static const int32_t radii[6] = { 0, 2, 4, 6, 12, 40 };
    for (int i = 0; i < 6; i++)
        ui_fill_round(c, flow_place(&f, d(64), d(40)), d(radii[i]), UI_CORNERS_ALL, UI_SURFACE_WINDOW);
    static const uint32_t corners[6] = { UI_CORNER_TL, UI_CORNER_TR, UI_CORNER_BL, UI_CORNER_BR,
                                         UI_CORNER_TL | UI_CORNER_BR, 0 };
    for (int i = 0; i < 6; i++)
        ui_fill_round(c, flow_place(&f, d(64), d(40)), d(12), corners[i], UI_SURFACE);
    ui_fill_round(c, flow_place(&f, d(33) + 1, d(21) + 1), d(8), UI_CORNERS_ALL, UI_SURFACE_ACTIVE);
    ui_fill_round(c, flow_place(&f, d(7), d(40)), d(6), UI_CORNERS_ALL, UI_SURFACE_ACTIVE);
    flow_break(&f);
    /* Frames: radius and width in dp. */
    static const int32_t frames[7][2] = { { 0, 1 }, { 6, 1 }, { 6, 2 }, { 12, 3 }, { 40, 2 }, { 2, 4 }, { 6, 30 } };
    static const uint32_t edge[3] = { UI_BORDER_WINDOW, UI_BORDER_PANEL, UI_BORDER };
    for (int i = 0; i < 7; i++)
        ui_frame_round(c, flow_place(&f, d(64), d(40)), d(frames[i][0]), d(frames[i][1]), UI_CORNERS_ALL,
                       edge[i % 3]);
    ui_frame_round(c, flow_place(&f, d(64), d(40)), d(12), d(2), UI_CORNER_TR | UI_CORNER_BL, UI_BORDER_INACTIVE);
    flow_break(&f);

    /* Text: every font, both weights, on surface.window. */
    static const char line[] = "Madire 1.3 \xFA Ag{}|_@ 0189 \x10";
    int32_t ph = d(8);
    for (int i = 0; i < 4; i++)
        ph += 2 * ((int32_t)fonts[i].regular->height + d(4));
    struct rect panel = flow_place(&f, W - 2 * d(16), ph);
    ui_fill(c, panel, UI_SURFACE_WINDOW);
    int32_t ty = panel.y + d(4);
    for (int i = 0; i < 4; i++)
        for (int b = 0; b < 2; b++) {
            const struct font *ft = b ? fonts[i].bold : fonts[i].regular;
            ui_text(c, ft, panel.x + d(8), ty, line, b ? UI_TEXT : UI_TEXT_MUTED);
            ty += (int32_t)ft->height + d(4);
        }
    flow_break(&f);

    /* Clipping: a rounded rectangle and text drawn through a clip. */
    struct rect k = flow_place(&f, d(120), d(30));
    ui_fill(c, k, UI_SURFACE);
    struct ui_canvas in = *c;
    ui_canvas_clip(&in, k);
    ui_fill_round(&in, (struct rect){ k.x - d(20), k.y - d(10), d(100), d(50) }, d(12), UI_CORNERS_ALL,
                  UI_SURFACE_ACTIVE);
    ui_text(&in, fonts[0].regular, k.x + d(60), k.y + d(4), "clipped text here", UI_TEXT);
    flow_break(&f);

    /* Damage lists: one with a contained, two clipped and an empty
     * rectangle; one past full (33 rectangles: the bounding rectangle). */
    struct ui_damage a, b;
    int32_t ya = flow_place(&f, d(100), d(52)).y;
    ui_damage_init(&a, (uint32_t)W, (uint32_t)H);
    ui_damage_add(&a, (struct rect){ d(16), ya, d(40), d(20) });
    ui_damage_add(&a, (struct rect){ d(26), ya + d(5), d(10), d(5) });
    ui_damage_add(&a, (struct rect){ d(76), ya, d(30), d(30) });
    ui_damage_add(&a, (struct rect){ -d(10), ya + d(40), d(30), d(10) });
    ui_damage_add(&a, (struct rect){ W - d(20), ya, d(60), d(10) });
    ui_damage_add(&a, (struct rect){ 0, 0, 0, 5 });
    frame_list(c, &a, UI_BORDER_PANEL);
    flow_break(&f);
    int32_t yb = flow_place(&f, d(210), d(20)).y;
    ui_damage_init(&b, (uint32_t)W, (uint32_t)H);
    for (int i = 0; i < 33; i++)
        ui_damage_add(&b, (struct rect){ d(16) + i * d(6), yb + (i % 3) * d(6), d(4), d(4) });
    frame_list(c, &b, UI_BORDER_WINDOW);
    printf("SCENE prims %dx%d: scale %u %%, bottom %d, damage lists %u and %u rectangles", W, H, S * 25,
           flow_bottom(&f), a.n, b.n);
    printf(", the full list's (%d, %d) %dx%d\n", b.r[0].x, b.r[0].y, b.r[0].w, b.r[0].h);
}

/* ---- icons ---- */

static const uint32_t icon_pairs[9][2] = {     /* foreground, background (Design Guide, section 12) */
    { UI_TEXT, UI_SURFACE_WINDOW }, { UI_TEXT, UI_SURFACE }, { UI_TEXT, UI_SURFACE_ACTIVE },
    { UI_TEXT, UI_DANGER }, { UI_TEXT, UI_DANGER_PRESSED }, { UI_TEXT_ON_ACCENT, UI_ACCENT },
    { UI_ACCENT, UI_SURFACE_BAR }, { UI_ACCENT, UI_SURFACE_ACTIVE }, { UI_ACCENT, UI_SURFACE },
};

static void scene_icons(struct ui_canvas *c, int32_t W)
{
    /* Rows of (scale, size in dp); 0 is the screen's scale. */
    static const uint32_t rows[10][2] = { { 4, 16 }, { 4, 24 }, { 5, 16 }, { 5, 24 }, { 6, 16 },
                                          { 6, 24 }, { 8, 16 }, { 8, 24 }, { 0, 32 }, { 0, 48 } };
    struct flow f;
    flow_init(&f, W, 8, 4);
    uint32_t k = 0;
    for (int row = 0; row < 10; row++) {
        int32_t p = ui_px((int32_t)rows[row][1], rows[row][0] ? rows[row][0] : S);
        for (int i = 0; i < UI_ICON_COUNT; i++, k++) {
            struct rect cell = flow_place(&f, p + 4, p + 4);
            ui_fill(c, cell, icon_pairs[k % 9][1]);
            ui_icon_draw(c, i, cell.x + 2, cell.y + 2, p, icon_pairs[k % 9][0]);
        }
        flow_break(&f);
    }
    /* Clipped: past the left and the right edge, and through a clip. */
    int32_t p = d(24), y = flow_place(&f, p + 4, p + 4).y;
    ui_fill(c, (struct rect){ -p / 2 - 2, y, p + 4, p + 4 }, UI_SURFACE_WINDOW);
    ui_icon_draw(c, UI_ICON_ABOUT, -p / 2, y + 2, p, UI_TEXT);
    ui_fill(c, (struct rect){ W - p / 2 - 2, y, p + 4, p + 4 }, UI_SURFACE_WINDOW);
    ui_icon_draw(c, UI_ICON_RESTART, W - p / 2, y + 2, p, UI_TEXT);
    struct rect cell = { W / 2, y, p + 4, p + 4 };
    ui_fill(c, cell, UI_SURFACE);
    struct ui_canvas in = *c;
    ui_canvas_clip(&in, (struct rect){ cell.x, cell.y, cell.w / 2, cell.h });
    ui_icon_draw(&in, UI_ICON_M, cell.x + 2, cell.y + 2, p, UI_ACCENT);
    printf("SCENE icons: scale %u %%, %u icons, bottom %d\n", S * 25, k, flow_bottom(&f));
}

/* ---- widgets ---- */

static const uint32_t label_pairs[6][2] = {
    { UI_TEXT, UI_SURFACE_WINDOW }, { UI_TEXT_MUTED, UI_SURFACE_WINDOW }, { UI_TEXT, UI_SURFACE },
    { UI_TEXT, UI_SURFACE_BAR }, { UI_TEXT, UI_SURFACE_ACTIVE }, { UI_TEXT_ON_ACCENT, UI_ACCENT },
};

struct button_case {
    const struct ui_button_style *style;
    int32_t w_dp, h_dp;
    const char *label;
    int icon;
    int32_t icon_dp;
    enum ui_button_state st;
    bool focused;
};

static const struct button_case buttons[16] = {
    { &ui_style_close, 32, 32, NULL, UI_ICON_CLOSE, 16, UI_BUTTON_NORMAL, false },
    { &ui_style_close, 32, 32, NULL, UI_ICON_CLOSE, 16, UI_BUTTON_HOVER, false },
    { &ui_style_close, 32, 32, NULL, UI_ICON_CLOSE, 16, UI_BUTTON_PRESSED, false },
    { &ui_style_secondary, 96, 32, "Cancel", UI_ICON_NONE, 0, UI_BUTTON_NORMAL, false },
    { &ui_style_secondary, 96, 32, "Cancel", UI_ICON_NONE, 0, UI_BUTTON_NORMAL, true },
    { &ui_style_primary, 96, 32, "Restart", UI_ICON_NONE, 0, UI_BUTTON_NORMAL, false },
    { &ui_style_primary, 96, 32, "Restart", UI_ICON_NONE, 0, UI_BUTTON_NORMAL, true },
    { &ui_style_key, 52, 40, "7", UI_ICON_NONE, 0, UI_BUTTON_NORMAL, false },
    { &ui_style_key, 52, 40, "7", UI_ICON_NONE, 0, UI_BUTTON_PRESSED, false },
    { &ui_style_key, 52, 40, "7", UI_ICON_NONE, 0, UI_BUTTON_NORMAL, true },
    { &ui_style_key, 52, 40, NULL, UI_ICON_TIMES, 16, UI_BUTTON_NORMAL, false },
    { &ui_style_key, 52, 40, NULL, UI_ICON_TIMES, 16, UI_BUTTON_PRESSED, false },
    { &ui_style_key, 52, 40, NULL, UI_ICON_BACKSPACE, 16, UI_BUTTON_NORMAL, false },
    { &ui_style_key, 52, 40, NULL, UI_ICON_BACKSPACE, 16, UI_BUTTON_PRESSED, true },
    { &ui_style_key_equals, 52, 40, "=", UI_ICON_NONE, 0, UI_BUTTON_NORMAL, false },
    { &ui_style_key_equals, 52, 40, "=", UI_ICON_NONE, 0, UI_BUTTON_PRESSED, false },
};

/* 1.6a R2: the text sampler (part static's S8, S9 and S11). Each of the
 * module's seven faces at the screen's scale, on surface.window: the text
 * in `text`, again in `text.muted`, then cut to 200 dp (ui_text_fit). With
 * no module, or a face missing, the bitmap font of the scale (bold for 600
 * and more) stands in, as the kernel's fallback does. The text holds kerned
 * pairs (AV, To, Wa, Ty). The 44/300 face holds the clock's glyphs only, so
 * it draws a clock's text twice and the digits (not cut). */
static const struct { uint16_t px, weight; } dump_sampler_faces[7] = {
    { 11, 600 }, { 12, 400 }, { 12, 500 }, { 13, 400 }, { 13, 500 }, { 13, 600 }, { 44, 300 } };
static const char dump_sampler_text[] = "Madire OS: Files, Trash, This PC - AV To Wa Ty 0123456789 (5 items)";

static int scene_textsampler(struct ui_canvas *c, int32_t W, int32_t H)
{
    struct ui_fonts bitmap;
    static struct uifont_face face[7];
    static struct uifont_font aa[7];
    if (!ui_fonts_for_scale(S, &bitmap))
        return 1;
    ui_fill(c, (struct rect){ 0, 0, W, H }, UI_SURFACE_WINDOW);
    int32_t y = d(8);
    int faces = 0;
    for (int i = 0; i < 7; i++) {
        const struct font *f = dump_sampler_faces[i].weight >= 600 ? bitmap.bold : bitmap.regular;
        if (dump_uf_data && uifont_find(dump_uf_data, dump_uf_size, dump_sampler_faces[i].px,
                                        dump_sampler_faces[i].weight, S * 25, &face[i])) {
            uifont_as_font(&face[i], bitmap.regular, &aa[i]);
            f = &aa[i].f;
            faces++;
        }
        char cut[96];
        const char *t = i == 6 ? "12:34 05:06" : dump_sampler_text;
        ui_text(c, f, d(16), y, t, UI_TEXT);
        y += (int32_t)f->height + d(2);
        ui_text(c, f, d(16), y, t, UI_TEXT_MUTED);
        y += (int32_t)f->height + d(2);
        if (i == 6)
            strcpy(cut, "0123456789");
        else
            ui_text_fit(f, t, d(200), cut, sizeof(cut));
        ui_text(c, f, d(16), y, cut, UI_TEXT);
        y += (int32_t)f->height + d(6);
    }
    printf("sampler: %d interface faces, bottom %d\n", faces, (int)y);
    return 0;
}

static int scene_widgets(struct ui_canvas *c, int32_t W)
{
    struct ui_fonts mode;
    ui_fonts_for_scale(S, &mode);
    struct flow f;
    flow_init(&f, W, d(16), d(8));
    /* Labels: three alignments in both weights, then one too wide for its
     * box and one in a box lower than the font. */
    for (int i = 0; i < 8; i++) {
        struct rect r = flow_place(&f, d(160), i < 7 ? d(32) : d(8));
        ui_fill(c, r, label_pairs[i % 6][1]);
        const struct font *ft = i % 2 ? mode.bold : mode.regular;
        const char *text = i == 6 ? "A label longer than its box" : i == 7 ? "Low" : "Label";
        ui_label_draw(c, r, ft, text, label_pairs[i % 6][0], (enum ui_align)(i < 6 ? i / 2 : 1));
    }
    flow_break(&f);
    /* Buttons, each in a surface.window cell, at the screen's scale and at
     * 125 %. */
    int drawn = 0;
    for (int pass = 0; pass < 2; pass++) {
        uint32_t s = pass ? 5 : S;
        struct ui_fonts ft;
        ui_fonts_for_scale(s, &ft);
        int32_t pad = ui_px(6, s);
        for (int i = 0; i < 16; i++) {
            const struct button_case *b = &buttons[i];
            int32_t bw = ui_px(b->w_dp, s), bh = ui_px(b->h_dp, s);
            struct rect cell = flow_place(&f, bw + 2 * pad, bh + 2 * pad);
            ui_fill(c, cell, UI_SURFACE_WINDOW);
            struct ui_button btn = { { cell.x + pad, cell.y + pad, bw, bh }, b->label, b->icon, b->icon_dp };
            drawn += ui_button_draw(c, &btn, b->style, b->st, b->focused, s, &ft);
        }
        flow_break(&f);
    }
    printf("SCENE widgets: scale %u %%, %d buttons drawn, bottom %d\n", S * 25, drawn, flow_bottom(&f));
    return drawn == 32 ? 0 : 1;
}

/* 1.3 stage 3b: the desktop's background (the wallpaper with the M at the
 * splash's place), drawn as the compositor does when there is no cache:
 * tile by tile, each tile drawn again from scratch, 97 x 61 pixels from
 * (-7, -13); the result must be the whole background. */
static int scene_background(struct surface *s, const struct fbcon_layout *cl)
{
    struct desktop_layout l;
    struct wallpaper wp;
    if (!dump_layout(&l, s, cl))
        return 1;
    dump_glow(&wp, s->width, s->height, cl->scale);     /* 1.6a R1: the Glow */
    uint32_t tiles = 0;
    for (int32_t y = -13; y < (int32_t)s->height; y += 61)
        for (int32_t x = -7; x < (int32_t)s->width; x += 97, tiles++)
            desktop_draw_background(s, &l, &wp, (struct rect){ x, y, 97, 61 });
    printf("SCENE background: scale %u %%, drawn in %u tiles of 97x61; the M's origin (%lld, %lld)/256\n",
           cl->scale * 25, tiles, (long long)l.lox, (long long)l.loy);
    return 0;
}

/* 1.3 stage 3b: the taskbar on bg.deep with the clock "88:88", then its
 * clock's box alone again with the fixed time "09:41" (a minute changed):
 * the result must be the taskbar with "09:41". 1.6a R1: the bar is
 * translucent, so bg.deep is painted again in the clock's box first, as the
 * compositor repaints every layer below a damaged rect. */
static int scene_taskbar(struct surface *s, const struct fbcon_layout *cl)
{
    struct desktop_layout l;
    if (!dump_layout(&l, s, cl))
        return 1;
    desktop_draw_taskbar(s, &l, (struct rect){ 0, 0, (int32_t)s->width, (int32_t)s->height }, "88:88");
    struct ui_canvas bc;
    ui_canvas_init(&bc, s);
    ui_fill(&bc, l.clock_box, UI_BG_DEEP);
    desktop_draw_taskbar(s, &l, l.clock_box, "09:41");
    printf("SCENE taskbar: scale %u %%, the bar at y %d (%d high), the clock's box at (%d, %d) %dx%d\n",
           cl->scale * 25, l.bar.y, l.bar.h, l.clock_box.x, l.clock_box.y, l.clock_box.w, l.clock_box.h);
    return 0;
}

/* ---- 1.3 stage 4a: the windows ---- */

static const char dump_loader[] = "Limine 12.9.3 (a boot loader name much longer than the column)";
/* 1.4 stage 12: a scene named <base>_disk or <base>_diskro draws <base>
 * with Disk mode's About Mode row (and Restart line, ui_dialog_set_line2). */
static const char *dump_mode;
static uint16_t about_scratch[2][UI_ABOUT_SCRATCH];

static int scene_windows(struct surface *s, const struct fbcon_layout *cl, enum ui_button_state close,
                         bool exposed)
{
    struct desktop_layout l;
    struct ui_fonts f;
    if (!dump_layout(&l, s, cl) || !ui_fonts_for_scale(cl->scale, &f))
        return 1;
    uint32_t sc = cl->scale;
    static const char display[] = "2560x1440x32";      /* a fixed value (desktop_ref.py's DUMP_DISPLAY) */
    struct ui_about about[2];
    struct ui_window win[2];
    struct ui_wm wm;
    ui_wm_init(&wm, (int32_t)s->width, (int32_t)s->height, l.bar.y, sc, 0);
    for (int i = 0; i < 2; i++) {
        int32_t w, h;
        ui_about_setup(&about[i], sc, &f, "1.3", dump_loader, display, "127 MB", about_scratch[i], UI_ABOUT_SCRATCH);
        if (dump_mode)
            ui_about_set_mode(&about[i], dump_mode);
        ui_about_size(sc, &w, &h);
        win[i] = (struct ui_window){ .name = "About", .title = UI_ABOUT_TITLE, .icon = UI_ICON_ABOUT, .w = w, .h = h,
                                     .esc_closes = true, .fx = true, .paint = ui_about_paint, .ctx = &about[i] };
        if (!ui_wm_open(&wm, &win[i]))
            return 1;
    }
    enum ui_button_state st[2] = { UI_BUTTON_NORMAL, close };
    int rc = 0;
    if (exposed) {
        for (int32_t y = -13; y < (int32_t)s->height; y += 61)
            for (int32_t x = -7; x < (int32_t)s->width; x += 97)
                for (int i = 0; i < 2; i++) {
                    struct ui_canvas c;
                    ui_canvas_init(&c, s);
                    ui_canvas_clip(&c, ui_rect_intersect((struct rect){ x, y, 97, 61 },
                                                         ui_window_extent(&win[i], win[i].r, sc)));
                    if (!ui_rect_empty(c.clip))
                        dump_window(&c, &win[i], 0, i == 1, st[i], sc, &f);
                }
    } else {
        for (int i = 0; i < 2; i++) {
            uint8_t *px = calloc((size_t)win[i].w * win[i].h, s->bytes_per_pixel);
            struct surface ws;
            struct ui_canvas c;
            if (!px || !surface_init(&ws, px, (uint32_t)win[i].w, (uint32_t)win[i].h,
                                     (uint32_t)win[i].w * s->bytes_per_pixel, s->bytes_per_pixel))
                return 1;
            ui_canvas_init(&c, &ws);
            ui_window_draw(&c, &win[i], (struct rect){ 0, 0, win[i].w, win[i].h }, i == 1, st[i], sc, &f);
            ui_canvas_init(&c, s);
            dump_window(&c, &win[i], &ws, i == 1, st[i], sc, &f);
            free(px);
        }
    }
    for (int i = 0; i < 2; i++)
        rc |= about[i].short_scratch;
    printf("SCENE windows: scale %u %%, %s, close %s; the windows at (%d, %d) and (%d, %d), %dx%d; the boot "
           "loader's value '%s'\n", sc * 25, exposed ? "painted in tiles" : "composed from surfaces",
           close == UI_BUTTON_HOVER ? "hover" : close == UI_BUTTON_PRESSED ? "pressed" : "normal", win[0].r.x,
           win[0].r.y, win[1].r.x, win[1].r.y, win[0].w, win[0].h, about[0].values[1]);
    return rc;
}

/* ---- 1.3 stage 4b: the Console window ---- */

static uint16_t dump_cells[UI_CONSOLE_COLS * UI_CONSOLE_ROWS];
static const uint8_t dump_palette[16][3] = {      /* the VGA's 16 default colours, 6-bit */
    { 0, 0, 0 }, { 0, 0, 42 }, { 0, 42, 0 }, { 0, 42, 42 }, { 42, 0, 0 }, { 42, 0, 42 }, { 42, 21, 0 },
    { 42, 42, 42 }, { 21, 21, 21 }, { 21, 21, 63 }, { 21, 63, 21 }, { 21, 63, 63 }, { 63, 21, 21 },
    { 63, 21, 63 }, { 63, 63, 21 }, { 63, 63, 63 },
};

static uint32_t dump_sel_a, dump_sel_b;    /* 1.5 stage 15d: console_sel's selection (cells [a, b)) */

static void dump_console_paint(const struct ui_canvas *c, struct rect r, void *ctx)
{
    const struct ui_fonts *f = ctx;
    struct ui_console_grid g = { dump_cells, dump_palette, true, 24, 0 };
    ui_console_paint(c, r, S, ui_fonts_mono(f), &g);      /* 1.6a R2: monospace, as desktop.c */
    if (dump_sel_b > dump_sel_a)        /* 1.5 stage 15d: as desktop.c draws it above the cells */
        ui_console_paint_sel(c, r, S, ui_fonts_mono(f), &g, dump_sel_a, dump_sel_b);
}

/* kind 0: console (active), 1: console_inactive, 2: console_about. */
static int scene_console(struct surface *s, const struct fbcon_layout *cl, int kind, bool exposed)
{
    struct desktop_layout l;
    struct ui_fonts f;
    if (!dump_layout(&l, s, cl) || !ui_fonts_for_scale(cl->scale, &f))
        return 1;
    uint32_t sc = cl->scale;
    for (uint32_t i = 0; i < UI_CONSOLE_COLS * UI_CONSOLE_ROWS; i++) {
        uint32_t row = i / UI_CONSOLE_COLS, col = i % UI_CONSOLE_COLS;
        dump_cells[i] = (uint16_t)(((i * 7 + row) & 0xFF) | ((row + col) % 16) << 8 | ((row / 5) % 8) << 12);
    }
    dump_cells[24 * 80] = 0x1FDB;
    dump_cells[24 * 80 + 79] = 0x1FDB;
    static const char display[] = "2560x1440x32";
    struct ui_about about = { 0 };
    struct ui_window win[2];
    struct ui_wm wm;
    int32_t w, h;
    ui_wm_init(&wm, (int32_t)s->width, (int32_t)s->height, l.bar.y, sc, 0);
    ui_console_size(sc, ui_fonts_mono(&f), &w, &h);
    win[0] = (struct ui_window){ .name = "Console", .title = "Console", .icon = UI_ICON_CONSOLE, .w = w, .h = h,
                                 .paint = dump_console_paint, .ctx = &f };
    if (!ui_wm_open(&wm, &win[0]))
        return 1;
    int n = kind == 2 ? 2 : 1;
    if (n == 2) {
        ui_about_setup(&about, sc, &f, "1.3", dump_loader, display, "127 MB", about_scratch[0], UI_ABOUT_SCRATCH);
        ui_about_size(sc, &w, &h);
        win[1] = (struct ui_window){ .name = "About", .title = UI_ABOUT_TITLE, .icon = UI_ICON_ABOUT, .w = w,
                                     .h = h, .esc_closes = true, .fx = true, .paint = ui_about_paint, .ctx = &about };
        if (!ui_wm_open(&wm, &win[1]))
            return 1;
    }
    bool active[2] = { kind == 0, true };
    if (exposed) {
        for (int32_t y = -13; y < (int32_t)s->height; y += 61)
            for (int32_t x = -7; x < (int32_t)s->width; x += 97)
                for (int i = 0; i < n; i++) {
                    struct ui_canvas c;
                    ui_canvas_init(&c, s);
                    ui_canvas_clip(&c, ui_rect_intersect((struct rect){ x, y, 97, 61 },
                                                         ui_window_extent(&win[i], win[i].r, sc)));
                    if (!ui_rect_empty(c.clip))
                        dump_window(&c, &win[i], 0, active[i], UI_BUTTON_NORMAL, sc, &f);
                }
    } else {
        for (int i = 0; i < n; i++) {
            uint8_t *px = calloc((size_t)win[i].w * win[i].h, s->bytes_per_pixel);
            struct surface ws;
            struct ui_canvas c;
            if (!px || !surface_init(&ws, px, (uint32_t)win[i].w, (uint32_t)win[i].h,
                                     (uint32_t)win[i].w * s->bytes_per_pixel, s->bytes_per_pixel))
                return 1;
            ui_canvas_init(&c, &ws);
            ui_window_draw(&c, &win[i], (struct rect){ 0, 0, win[i].w, win[i].h }, active[i], UI_BUTTON_NORMAL, sc,
                           &f);
            ui_canvas_init(&c, s);
            dump_window(&c, &win[i], &ws, active[i], UI_BUTTON_NORMAL, sc, &f);
            free(px);
        }
    }
    printf("SCENE console: scale %u %%, %s, %s; the Console window at (%d, %d), %dx%d", sc * 25,
           exposed ? "painted in tiles" : "composed from surfaces",
           kind == 0 ? "active" : kind == 1 ? "inactive" : "under an About window", win[0].r.x, win[0].r.y,
           win[0].w, win[0].h);
    if (n == 2)
        printf(", the About window at (%d, %d)", win[1].r.x, win[1].r.y);
    printf("\n");
    return n == 2 && about.short_scratch ? 1 : 0;
}

/* ---- 1.5 stage 8: the title-bar buttons and the taskbar's window buttons ---- */

/* variant 0 chrome: on bg.deep the Console window (minimise only) and an
 * About window opened over it (minimise and maximise), every button
 * normal; 1 chrome_hover: the About window's minimise button on hover, its
 * maximise button pressed, the Console window's minimise on hover; 2
 * chrome_max: an About window alone, maximised (the restore icon; its
 * content in its own size, centred across). Each window painted whole, in
 * one pass, as the traced 1.3 window scenes (the colour pairs are recorded
 * from a button's centre whatever the clip, so tiles would record pixels
 * not yet painted or already painted; the exposure path is proven by
 * windows_exposed and console_exposed). */
static int scene_chrome(struct surface *s, const struct fbcon_layout *cl, int variant)
{
    struct desktop_layout l;
    struct ui_fonts f;
    if (!dump_layout(&l, s, cl) || !ui_fonts_for_scale(cl->scale, &f))
        return 1;
    uint32_t sc = cl->scale;
    for (uint32_t i = 0; i < UI_CONSOLE_COLS * UI_CONSOLE_ROWS; i++) {
        uint32_t row = i / UI_CONSOLE_COLS, col = i % UI_CONSOLE_COLS;
        dump_cells[i] = (uint16_t)(((i * 7 + row) & 0xFF) | ((row + col) % 16) << 8 | ((row / 5) % 8) << 12);
    }
    dump_cells[24 * 80] = 0x1FDB;
    dump_cells[24 * 80 + 79] = 0x1FDB;
    static const char display[] = "2560x1440x32";
    static struct ui_about about;
    struct ui_window win[2];
    struct ui_wm wm;
    int32_t w, h;
    int n = 0;
    ui_wm_init(&wm, (int32_t)s->width, (int32_t)s->height, l.bar.y, sc, 0);
    if (variant != 2) {
        ui_console_size(sc, ui_fonts_mono(&f), &w, &h);
        /* 1.6a R3-2: the v0.3 frame, as desktop.c's Console (every window). */
        win[n] = (struct ui_window){ .name = "Console", .title = "Console", .icon = UI_ICON_CONSOLE, .w = w, .h = h,
                                     .buttons = UI_WIN_MINIMISE, .fx = true, .paint = dump_console_paint, .ctx = &f };
        if (!ui_wm_open(&wm, &win[n++]))
            return 1;
    }
    ui_about_setup(&about, sc, &f, "1.3", dump_loader, display, "127 MB", about_scratch[0], UI_ABOUT_SCRATCH);
    ui_about_size(sc, &w, &h);
    win[n] = (struct ui_window){ .name = "About", .title = UI_ABOUT_TITLE, .icon = UI_ICON_ABOUT, .w = w, .h = h,
                                 .esc_closes = true, .buttons = UI_WIN_MINIMISE | UI_WIN_MAXIMISE, .fx = true,
                                 .paint = ui_about_paint, .ctx = &about };
    if (!ui_wm_open(&wm, &win[n++]))
        return 1;
    struct ui_window *a = &win[n - 1];
    if (variant == 1) {
        a->min_st = UI_BUTTON_HOVER;
        a->max_st = UI_BUTTON_PRESSED;
        win[0].min_st = UI_BUTTON_HOVER;
    } else if (variant == 2) {
        ui_wm_toggle_maximise(&wm, a);
    }
    for (int i = 0; i < n; i++) {
        struct ui_canvas c;
        ui_canvas_init(&c, s);
        ui_canvas_clip(&c, ui_window_extent(&win[i], win[i].r, sc));
        dump_window(&c, &win[i], 0, &win[i] == a, UI_BUTTON_NORMAL, sc, &f);
    }
    printf("SCENE chrome: scale %u %%, %s; the About window at (%d, %d) %dx%d%s\n", sc * 25,
           variant == 0 ? "every button normal" : variant == 1 ? "minimise on hover, maximise pressed" : "maximised",
           a->r.x, a->r.y, a->r.w, a->r.h, variant != 2 ? ", over the Console window" : "");
    return about.short_scratch ? 1 : 0;
}

/* The taskbar (its clock "09:41") with six window buttons, in the order
 * they opened: About (focused), Console (hover), a long title (pressed),
 * Power (minimised), Restart (the Alt+Tab ring), Close (normal). 1.6a
 * R4-2c (CHANGED): the dock's tiles (radius 9, slate with no app
 * colour, the pressed one lighter, the 0.40 edge, the open dots, the
 * minimised one's at half strength, the ring 2 dp outside). */
static int scene_taskbuttons(struct surface *s, const struct fbcon_layout *cl)
{
    struct desktop_layout l;
    struct ui_fonts f;
    if (!dump_layout(&l, s, cl) || !ui_fonts_for_scale(cl->scale, &f))
        return 1;
    uint32_t sc = cl->scale;
    static const char *const titles[6] = { UI_ABOUT_TITLE, "Console", "A title much longer than its button",
                                           "Power", "Restart", "Close" };
    static const int icons[6] = { UI_ICON_ABOUT, UI_ICON_CONSOLE, UI_ICON_CALCULATOR, UI_ICON_POWER,
                                  UI_ICON_RESTART, UI_ICON_CLOSE };
    struct ui_window win[6];
    struct ui_wm wm;
    ui_wm_init(&wm, (int32_t)s->width, (int32_t)s->height, l.bar.y, sc, 0);
    for (int i = 0; i < 6; i++) {
        win[i] = (struct ui_window){ .name = titles[i], .title = titles[i], .icon = icons[i], .w = 100, .h = 100 };
        if (!ui_wm_open(&wm, &win[i]))
            return 1;
    }
    ui_wm_activate(&wm, &win[0]);
    win[1].task_st = UI_BUTTON_HOVER;
    win[2].task_st = UI_BUTTON_PRESSED;
    ui_wm_minimise(&wm, &win[3]);
    wm.switching = true;
    wm.target = &win[4];
    /* 1.6a R4-2c (CHANGED from the 40 dp buttons): the dock's six tiles;
     * none magnified (Alt+Tab switching: desk_dock_step's rule). */
    dump_dock(&l, &wm, -1);
    desktop_draw_taskbar(s, &l, (struct rect){ 0, 0, (int32_t)s->width, (int32_t)s->height }, "09:41");
    struct ui_canvas c;
    ui_canvas_init(&c, s);
    ui_wm_draw_taskbar(&c, &wm, &f);
    struct rect b0 = ui_wm_task_rect(&wm, 0);
    printf("SCENE taskbuttons: scale %u %%, six tiles %dx%d from (%d, %d)\n", sc * 25, b0.w, b0.h, b0.x, b0.y);
    return 0;
}

/* 1.5 stage 15f (note (17)(e)): the taskbar with four pins (Files, the
 * Documents folder, notes.txt, Console) and four windows: Files on its pin
 * (focused), Console on its pin (minimised), About and a long title after
 * the pins. variant 0 (taskpins): the Documents pin on hover, notes.txt's
 * pressed; 1 (tasktip): the pointer resting on the long title's button,
 * its tooltip (cut with "..." to 320 dp); 2 (taskfocus): Super+T and Right
 * twice, the keyboard's ring on notes.txt's pin and its tooltip.
 * desktop_ref.py's scene_taskpins. 1.6a R4-2c (CHANGED): the dock's tiles
 * in the apps' colours (Files, Console, About; the others slate),
 * open dots (Console's at half strength); the tile hovered (0, 1) or with
 * the keyboard's focus (2) magnified; the name plate (radius 6) over the
 * tile's rest centre at once. */
static const char *const task_scene_names[3] = { "taskpins", "tasktip", "taskfocus" };

static int scene_taskpins(struct surface *s, const struct fbcon_layout *cl, int variant)
{
    struct desktop_layout l;
    struct ui_fonts f;
    if (!dump_layout(&l, s, cl) || !ui_fonts_for_scale(cl->scale, &f))
        return 1;
    uint32_t sc = cl->scale;
    static const struct ui_task_pin pins[4] = {        /* 1.6a R4-2c: the apps' colours as files_app gives them */
        { "Files", "Files", UI_ICON_FOLDER, UI_BUTTON_NORMAL, UI_TILE_FILES },
        { "/home/user/Documents", "Documents", UI_ICON_DOCUMENTS, UI_BUTTON_NORMAL, 0 },
        { "/home/user/Desktop/notes.txt", "notes.txt", UI_ICON_TEXTFILE, UI_BUTTON_NORMAL, 0 },
        { "Console", "Console", UI_ICON_CONSOLE, UI_BUTTON_NORMAL, UI_TILE_CONSOLE },
    };
    static const uint32_t tiles[4] = { UI_TILE_FILES, UI_TILE_CONSOLE, UI_TILE_ABOUT, 0 };
    static const char *const names[4] = { "Files", "Console", "About", "Long" };
    static const char *const titles[4] = { "Files", "Console", UI_ABOUT_TITLE,
                                           "A title much longer than its button, cut in the tooltip" };
    static const char *const keys[4] = { "Files", "Console", "About", 0 };
    static const int icons[4] = { UI_ICON_FOLDER, UI_ICON_CONSOLE, UI_ICON_ABOUT, UI_ICON_CALCULATOR };
    struct ui_window win[4];
    struct ui_wm wm;
    ui_wm_init(&wm, (int32_t)s->width, (int32_t)s->height, l.bar.y, sc, 0);
    ui_wm_set_font(&wm, f.regular);
    ui_wm_set_pins(&wm, 4, pins);
    for (int i = 0; i < 4; i++) {
        win[i] = (struct ui_window){ .name = names[i], .title = titles[i], .icon = icons[i], .w = 100, .h = 100,
                                     .pin_key = keys[i], .tile = tiles[i] };
        if (!ui_wm_open(&wm, &win[i]))
            return 1;
    }
    ui_wm_minimise(&wm, &win[1]);
    ui_wm_activate(&wm, &win[0]);
    /* 1.6a R4-2c: the dock's tiles; the tile under the pointer, or the
     * keyboard's, magnified (as desk_dock_step); the name plate at once. */
    if (variant == 0) {
        wm.pins[1].st = UI_BUTTON_HOVER;
        wm.pins[2].st = UI_BUTTON_PRESSED;
        dump_dock(&l, &wm, 1);
    } else if (variant == 1) {
        dump_dock(&l, &wm, 5);
        struct rect b = ui_wm_task_rect(&wm, 5);
        ui_wm_set_now(&wm, 0);
        ui_wm_pointer(&wm, b.x + b.w / 2, b.y + b.h / 2, false, false);
        ui_wm_tip_poll(&wm, 0, true);
    } else {
        dump_dock(&l, &wm, -1);
        ui_wm_task_focus(&wm);
        ui_wm_task_move(&wm, 1);
        ui_wm_task_move(&wm, 1);
        desktop_dock_hot_slot(&l, wm.kfocus, 0, 0);
    }
    desktop_draw_taskbar(s, &l, (struct rect){ 0, 0, (int32_t)s->width, (int32_t)s->height }, "09:41");
    struct ui_canvas c;
    ui_canvas_init(&c, s);
    ui_wm_draw_taskbar(&c, &wm, &f);
    ui_wm_draw_tip(&c, &wm, &f);
    struct rect b0 = ui_wm_task_rect(&wm, 0);
    printf("SCENE %s: scale %u %%, six tiles, the first %dx%d at (%d, %d)", task_scene_names[variant], sc * 25,
           b0.w, b0.h, b0.x, b0.y);
    if (wm.tip_on)
        printf(", the tooltip '%s' at (%d, %d) %dx%d", wm.tip_text, wm.tip_r.x, wm.tip_r.y, wm.tip_r.w, wm.tip_r.h);
    printf("\n");
    return 0;
}

/* 1.6a R4-2c (R-11, R-13): the taskbar as the desktop shows it: the Glow
 * wallpaper, its frosted copy (cells 4 dp, ui_frost.c), the floating bar
 * over the copy at the glass strength, Files' and Console's fixed tiles,
 * About open (its tile after them, its open dot), the pointer resting on
 * Console's tile (magnified, its name plate at once). desktop_ref.py's
 * scene_taskglass. */
static const char *const glass_scene_names[3] = { "taskglass_subtle", "taskglass_medium", "taskglass_strong" };

static int scene_taskglass(struct surface *s, const struct fbcon_layout *cl, int variant)
{
    static const int64_t glass[3] = { UI_GLASS_SUBTLE, UI_GLASS_MEDIUM, UI_GLASS_STRONG };
    static const struct ui_task_pin fixed[UI_TASK_FIXED_MAX] = {     /* desktop.c's */
        { "Files", "Files", UI_ICON_FOLDER, UI_BUTTON_NORMAL, UI_TILE_FILES },
        { "Console", "Console", UI_ICON_CONSOLE, UI_BUTTON_NORMAL, UI_TILE_CONSOLE },
    };
    struct desktop_layout l;
    struct ui_fonts f;
    struct wallpaper wp;
    if (!dump_layout(&l, s, cl) || !ui_fonts_for_scale(cl->scale, &f))
        return 1;
    uint32_t sc = cl->scale;
    struct rect all = { 0, 0, (int32_t)s->width, (int32_t)s->height };
    dump_glow(&wp, s->width, s->height, sc);
    trace_off = true;                   /* the wallpaper and its faint logo: no pair (the bar's are) */
    desktop_draw_background(s, &l, &wp, all);
    trace_off = false;
    uint32_t cell = (uint32_t)ui_px(4, sc);
    uint64_t bytes = ui_frost_bytes(s->width, s->height, cell);
    void *mem = bytes ? malloc((size_t)bytes) : 0;
    struct ui_frost fr;
    if (!mem || !ui_frost_build(&fr, mem, bytes, s, cell)) {
        free(mem);
        return 1;
    }
    struct ui_backdrop bd;
    ui_frost_backdrop(&bd, &fr);
    struct ui_wm wm;
    ui_wm_init(&wm, (int32_t)s->width, (int32_t)s->height, l.bar.y, sc, 0);
    ui_wm_set_font(&wm, f.regular);
    ui_wm_set_fixed(&wm, UI_TASK_FIXED_MAX, fixed);
    struct ui_window about = { .name = "About", .title = UI_ABOUT_TITLE, .icon = UI_ICON_ABOUT, .w = 100, .h = 100,
                               .pin_key = "About", .tile = UI_TILE_ABOUT };
    if (!ui_wm_open(&wm, &about)) {
        free(mem);
        return 1;
    }
    dump_dock(&l, &wm, 1);
    struct rect b = ui_wm_task_rect(&wm, 1);
    ui_wm_set_now(&wm, 0);
    ui_wm_pointer(&wm, b.x + b.w / 2, b.y + b.h / 2, false, false);
    ui_wm_tip_poll(&wm, 0, true);
    l.bd = &bd;
    l.glass = glass[variant];
    desktop_draw_taskbar(s, &l, all, "09:41");
    l.bd = 0;
    struct ui_canvas c;
    ui_canvas_init(&c, s);
    ui_wm_draw_taskbar(&c, &wm, &f);
    ui_wm_draw_tip(&c, &wm, &f);
    free(mem);
    printf("SCENE %s: scale %u %%, the bar (%d, %d) %dx%d over the frosted copy at %lld/256, the hot tile %dx%d at "
           "(%d, %d), the plate at (%d, %d) %dx%d\n", glass_scene_names[variant], sc * 25, l.dock.bar.x, l.dock.bar.y,
           l.dock.bar.w, l.dock.bar.h, (long long)glass[variant], b.w, b.h, b.x, b.y, wm.tip_r.x, wm.tip_r.y,
           wm.tip_r.w, wm.tip_r.h);
    return wm.tip_on ? 0 : 1;
}

/* ---- 1.3 stage 5: the menus, the M button and the Restart dialog ---- */

static uint16_t menu_scratch[UI_ABOUT_SCRATCH];

/* 1.6a D2: the desktop menu with a child menu open beside its row, on
 * bg.deep: submenu_view (the menu at the bottom right corner, so View opens
 * at its left and is moved up; Small, Auto arrange, Align (greyed, ticked)
 * and Show ticked; Small's row selected by the pointer), submenu_sort (at
 * (40, 30) dp, by the keyboard: Name selected, the ring), submenu_new (the
 * same place, New greyed for its Folder; nothing selected);
 * desktop_ref.py's scene_submenu draws the same. */
static int scene_submenu(struct surface *s, const struct fbcon_layout *cl, const char *name)
{
    struct desktop_layout l;
    struct ui_fonts f;
    if (!dump_layout(&l, s, cl) || !ui_fonts_for_scale(cl->scale, &f))
        return 1;
    uint32_t sc = cl->scale;
    int32_t W = (int32_t)s->width, x = ui_px(40, sc), y = ui_px(30, sc);
    enum ui_menu_kind k = UI_MENU_SUB_SORT;
    int row = 1;
    if (strcmp(name, "submenu_view") == 0) {
        k = UI_MENU_SUB_VIEW;
        row = 0;
        x = W - ui_px(10, sc);
        y = l.bar.y - ui_px(10, sc);
    } else if (strcmp(name, "submenu_new") == 0) {
        k = UI_MENU_SUB_NEW;
        row = 4;
    } else if (strcmp(name, "submenu_sort") != 0) {
        return 2;
    }
    static struct ui_menu menu, child;
    ui_menu_init(&menu, UI_MENU_DESKTOP, sc, ui_menu_place_at(sc, W, l.bar.y, x, y));
    menu.sel = row;
    ui_menu_init(&child, k, sc, ui_menu_place_child(k, sc, W, l.bar.y, menu.r, ui_menu_row_rect(&menu, row)));
    if (k == UI_MENU_SUB_VIEW) {
        child.ticked = 0x3C;
        child.greyed = 0x10;
        child.sel = 2;
    } else if (k == UI_MENU_SUB_SORT) {
        child.sel = 0;
        child.ring = true;
    } else {
        child.greyed = 0x1;
    }
    struct ui_canvas c;
    ui_canvas_init(&c, s);
    desktop_draw_taskbar_m(s, &l, (struct rect){ 0, 0, W, (int32_t)s->height }, "09:41", UI_M_NORMAL);
    bool whole = ui_menu_draw(&c, &menu, &f, menu_scratch, UI_ABOUT_SCRATCH);
    whole &= ui_menu_draw(&c, &child, &f, menu_scratch, UI_ABOUT_SCRATCH);
    printf("SCENE %s: scale %u %%, the child menu at (%d, %d) %dx%d beside (%d, %d)\n", name, sc * 25, child.r.x,
           child.r.y, child.r.w, child.r.h, menu.r.x, menu.r.y);
    return whole ? 0 : 1;
}

static struct ui_dialog dump_dialog;            /* its window paints it: not copied */

static int scene_menus(struct surface *s, const struct fbcon_layout *cl, const char *name)
{
    struct desktop_layout l;
    struct ui_fonts f;
    if (!dump_layout(&l, s, cl) || !ui_fonts_for_scale(cl->scale, &f))
        return 1;
    uint32_t sc = cl->scale;
    int32_t W = (int32_t)s->width;
    bool tiled = strcmp(name, "menu_tiles") == 0 || strcmp(name, "dialog_tiles") == 0;
    enum ui_m_state m = UI_M_NORMAL;
    struct ui_menu menu;
    bool has_menu = false, has_dialog = false;
    ui_menu_init(&menu, UI_MENU_M, sc, (struct rect){ 0, 0, 0, 0 });
    if (strcmp(name, "mbutton_hover") == 0) {
        m = UI_M_HOVER;
    } else if (strcmp(name, "mbutton_pressed") == 0) {
        m = UI_M_PRESSED;
    } else if (strcmp(name, "menu_desktop") == 0) {
        ui_menu_init(&menu, UI_MENU_DESKTOP, sc,
                     ui_menu_place_at(sc, W, l.bar.y, W - ui_px(10, sc), l.bar.y - ui_px(10, sc)));
        menu.sel = 1;
        has_menu = true;
    } else if (strncmp(name, "menu_", 5) == 0) {
        m = UI_M_OPEN;
        ui_menu_init(&menu, UI_MENU_M, sc, ui_menu_place_m(sc, W, l.bar.y, UI_MPANEL_MEDIUM));     /* 1.6a R4-3 */
        ui_menu_panel_search(&menu, "");                /* search on, nothing typed (as the desktop opens it) */
        if (strcmp(name, "menu_key") == 0 || strcmp(name, "menu_tiles") == 0) {
            menu.sel = 0;
            menu.ring = true;
        } else if (strcmp(name, "menu_hover") == 0) {
            menu.sel = 2;
        }
        has_menu = true;
    } else {
        struct ui_dialog *d = &dump_dialog;
        ui_dialog_init(d, sc, &f, W, l.bar.y, false);
        if (strcmp(name, "dialog") == 0) {
            d->w.close = UI_BUTTON_HOVER;
        } else if (strcmp(name, "dialog_key") == 0) {
            d->ring = true;
            d->btn[UI_DLG_SHUTDOWN] = UI_BUTTON_HOVER;  /* 1.5 stage 6: the accent button (was Restart) */
        } else if (strcmp(name, "dialog_tab") == 0 || strcmp(name, "dialog_tiles") == 0) {
            d->focus = UI_DLG_RESTART;
            d->ring = true;
            d->btn[UI_DLG_CANCEL] = UI_BUTTON_HOVER;
        } else if (strcmp(name, "dialog_pressed_cancel") == 0) {
            d->focus = UI_DLG_RESTART;
            d->ring = true;
            d->btn[UI_DLG_CANCEL] = UI_BUTTON_PRESSED;
        } else if (strcmp(name, "dialog_pressed_restart") == 0) {
            d->ring = true;
            d->btn[UI_DLG_RESTART] = UI_BUTTON_PRESSED;
        } else if (strcmp(name, "dialog_pressed_shutdown") == 0) {     /* 1.5 stage 6 */
            d->ring = true;
            d->btn[UI_DLG_SHUTDOWN] = UI_BUTTON_PRESSED;
        } else {
            return 2;
        }
        has_dialog = true;
    }
    bool whole = true;
    trace_off = tiled;
    for (int32_t y = tiled ? -13 : 0; y < (int32_t)s->height; y += tiled ? 61 : (int32_t)s->height)
        for (int32_t x = tiled ? -7 : 0; x < W; x += tiled ? 97 : W) {
            struct rect clip = tiled ? (struct rect){ x, y, 97, 61 } : (struct rect){ 0, 0, W, (int32_t)s->height };
            struct ui_canvas c;
            ui_canvas_init(&c, s);
            ui_canvas_clip(&c, clip);
            desktop_draw_taskbar_m(s, &l, clip, "09:41", m);
            if (has_menu)
                whole &= ui_menu_draw(&c, &menu, &f, menu_scratch, UI_ABOUT_SCRATCH);
            if (has_dialog)
                ui_dialog_draw(&c, &dump_dialog);
        }
    trace_off = false;
    printf("SCENE %s: scale %u %%, %s, the M button %d", name, sc * 25, tiled ? "painted in tiles" : "drawn whole",
           (int)m);
    if (has_menu)
        printf("; the menu at (%d, %d) %dx%d, row %d selected%s", menu.r.x, menu.r.y, menu.r.w, menu.r.h, menu.sel,
               menu.ring ? ", the ring on" : "");
    if (has_dialog)
        printf("; the dialog at (%d, %d) %dx%d", dump_dialog.w.r.x, dump_dialog.w.r.y, dump_dialog.w.r.w,
               dump_dialog.w.r.h);
    printf("\n");
    return whole ? 0 : 1;
}

/* ---- 1.5 stage 10: the text field, the list and grid views, the scroll bar ---- */

static const char *const dump_titles[4] = { "Name", "Size", "Type", "Modified" };
static const char dump_long[] = "A very long file name that cannot fit in the name column at all.txt";
static const char dump_odd[] = "caf\xe9 \x01menu.txt";
static char dump_names[20][32], dump_sizes[20][32], dump_mods[20][48];   /* room for any uint32_t */

/* desktop_ref.py's scene_items: n items, those in sel selected. */
static void dump_items(struct ui_list_item *it, uint32_t n, const uint32_t *sel, int nsel)
{
    static const int icons[4] = { UI_ICON_CONSOLE, UI_ICON_ABOUT, UI_ICON_CALCULATOR, UI_ICON_RESTART };
    for (uint32_t i = 0; i < n; i++) {
        if (i == 4) {
            it[i].name = dump_long;
        } else if (i == 5) {
            it[i].name = dump_odd;
        } else {
            if (i < 4)
                snprintf(dump_names[i], sizeof(dump_names[i]), "Folder %u", i + 1);
            else
                snprintf(dump_names[i], sizeof(dump_names[i]), "file-%02u.txt", i);
            it[i].name = dump_names[i];
        }
        if (i < 4) {
            it[i].size = 0;
        } else if (i == 7) {
            it[i].size = "123456789 KiB";
        } else {
            snprintf(dump_sizes[i], sizeof(dump_sizes[i]), "%u KiB", 3 * i + 1);
            it[i].size = dump_sizes[i];
        }
        it[i].type = i < 4 ? "Folder" : "Text file";
        snprintf(dump_mods[i], sizeof(dump_mods[i]), "2026-11-%02u 14:%02u", i + 1, 3 * i);
        it[i].modified = dump_mods[i];
        it[i].icon = i == 2 ? UI_ICON_NONE : icons[i % 4];
        it[i].selected = false;
        for (int k = 0; k < nsel; k++)
            if (sel[k] == i)
                it[i].selected = true;
    }
}

static int scene_textfield(struct ui_canvas *c, int32_t W, int32_t H)
{
    static const struct {
        const char *text;
        int pos;                /* -1: the end */
        int32_t w_dp;
        bool focused;
    } cases[8] = {
        { "New Folder", -1, 240, false },
        { "New Folder", -1, 240, true },
        { "", -1, 240, true },
        { "report-2026.txt", 6, 240, true },
        { "A long name that does not fit its field at all, so it scrolls.txt", -1, 240, true },
        { "A long name that does not fit its field at all, so it scrolls.txt", 0, 240, true },
        { "caf\xe9 \x01name.txt", -1, 240, false },
        { "abcdef", 1, 40, true },
    };
    static struct ui_textfield t;
    struct ui_fonts f;
    struct flow fl;
    if (!ui_fonts_for_scale(S, &f))
        return 1;
    ui_fill(c, (struct rect){ d(16), d(16), W - 2 * d(16), H - 2 * d(16) }, ui_col(UI_C_SURFACE_WINDOW));
    flow_init(&fl, W, d(32), d(16));
    fl.y = d(32);
    for (int i = 0; i < 8; i++) {
        struct rect r = flow_place(&fl, d(cases[i].w_dp), d(32));
        ui_textfield_set(&t, cases[i].text);
        if (cases[i].pos >= 0)
            t.pos = (uint16_t)cases[i].pos;
        ui_textfield_fit_font(&t, r, S, f.regular);     /* 1.6a R2 */
        ui_textfield_draw(c, &t, r, S, &f, cases[i].focused);
    }
    printf("SCENE textfield: scale %u %%, 8 fields, bottom %d\n", S * 25, flow_bottom(&fl));
    return 0;
}

/* 1.5 stage 15d (note (17)(c)): eight fields with a part selected
 * (desktop_ref.py's scene_textfield_sel): the start, the end, the middle,
 * the middle chosen backwards (unfocused), a long name scrolled to its end
 * with the selection starting before what is shown, the same shown from
 * its start with the selection running past it, the whole text (stage
 * 13's picture), a narrow field. */
static int scene_textfield_sel(struct ui_canvas *c, int32_t W, int32_t H)
{
    static const struct {
        const char *text;
        int anchor, pos;        /* -1: the end */
        int32_t w_dp;
        bool focused;
    } cases[8] = {
        { "New Folder", 0, 3, 240, true },
        { "New Folder", 4, -1, 240, true },
        { "report-2026.txt", 7, 11, 240, true },
        { "report-2026.txt", 11, 7, 240, false },
        { "A long name that does not fit its field at all, so it scrolls.txt", 10, -1, 240, true },
        { "A long name that does not fit its field at all, so it scrolls.txt", 40, 0, 240, true },
        { "abcdef", 0, -1, 240, true },
        { "abcdef", 2, 4, 40, true },
    };
    static struct ui_textfield t;
    struct ui_fonts f;
    struct flow fl;
    if (!ui_fonts_for_scale(S, &f))
        return 1;
    ui_fill(c, (struct rect){ d(16), d(16), W - 2 * d(16), H - 2 * d(16) }, ui_col(UI_C_SURFACE_WINDOW));
    flow_init(&fl, W, d(32), d(16));
    fl.y = d(32);
    for (int i = 0; i < 8; i++) {
        struct rect r = flow_place(&fl, d(cases[i].w_dp), d(32));
        ui_textfield_set(&t, cases[i].text);
        t.anchor = (uint16_t)(cases[i].anchor < 0 ? t.len : cases[i].anchor);
        t.pos = (uint16_t)(cases[i].pos < 0 ? t.len : cases[i].pos);
        t.sel = t.anchor != t.pos;
        ui_textfield_fit_font(&t, r, S, f.regular);     /* 1.6a R2 */
        ui_textfield_draw(c, &t, r, S, &f, cases[i].focused);
    }
    printf("SCENE textfield_sel: scale %u %%, 8 fields, bottom %d\n", S * 25, flow_bottom(&fl));
    return 0;
}

/* 1.5 stage 15d: the Text Viewer at (40, 24) dp, 640 x 480 dp, active, a
 * text of short and long lines and a tab, bytes 30 to 170 selected
 * (desktop_ref.py's scene_viewer_sel). */
static const char dump_viewer_text[] =
    "Madire OS notes\n\nThe text clipboard holds 4 KiB.\tA tab before this.\n"
    "A long line that runs on past the right edge of the Text Viewer's text area so that it wraps onto the next "
    "line as the viewer's rules say.\nshort\n";
static struct ui_viewer dump_viewer;

static void dump_viewer_paint(const struct ui_canvas *c, struct rect r, void *ctx)
{
    ui_viewer_draw(c, &dump_viewer, r, S, ctx);
}

static int scene_viewer_sel(struct ui_canvas *c)
{
    struct ui_fonts f;
    if (!ui_fonts_for_scale(S, &f))
        return 1;
    dump_viewer = (struct ui_viewer){ (const uint8_t *)dump_viewer_text, (uint32_t)sizeof(dump_viewer_text) - 1u,
                                      false, 0, UI_SB_NORMAL, true, 30, 170 };
    struct rect r = { d(40), d(24), d(640), d(480) };
    struct ui_window w = { .name = "Text Viewer", .title = "notes.txt", .icon = UI_ICON_TEXTFILE, .w = r.w, .h = r.h,
                           .buttons = UI_WIN_MINIMISE | UI_WIN_MAXIMISE, .resizable = true, .grows = true,
                           .paint = dump_viewer_paint, .ctx = &f };
    ui_window_draw(c, &w, r, true, UI_BUTTON_NORMAL, S, &f);
    printf("SCENE viewer_sel: scale %u %%, the window at (%d, %d) %dx%d, bytes 30-170 selected\n", S * 25, r.x, r.y,
           r.w, r.h);
    return 0;
}

static int scene_list(struct ui_canvas *c)
{
    static struct ui_list_item a_items[20], b_items[3];
    static const uint32_t a_sel[2] = { 4, 5 }, b_sel[1] = { 0 };
    struct ui_fonts f;
    struct ui_list a, b;
    if (!ui_fonts_for_scale(S, &f))
        return 1;
    dump_items(a_items, 20, a_sel, 2);
    ui_list_init(&a, UI_LIST_DETAILS, a_items, 20, dump_titles, (struct rect){ d(16), d(16), d(600), d(266) }, S);
    a.top = 3;
    a.cursor = 6;
    a.anchor = 4;
    a.ring = true;
    ui_list_draw(c, &a, &f);
    dump_items(b_items, 3, b_sel, 1);
    ui_list_init(&b, UI_LIST_DETAILS, b_items, 3, dump_titles,
                 (struct rect){ d(16), d(16) + d(266) + d(16), d(600), d(140) }, S);
    b.ring = true;
    ui_list_draw(c, &b, &f);
    printf("SCENE list: scale %u %%, page %u of %u lines; page %u of %u\n", S * 25, ui_list_page(&a),
           ui_list_lines(&a), ui_list_page(&b), ui_list_lines(&b));
    return 0;
}

static int scene_grid(struct ui_canvas *c)
{
    static struct ui_list_item a_items[14], b_items[14];
    static const uint32_t a_sel[2] = { 1, 2 }, b_sel[1] = { 8 };
    struct ui_fonts f;
    struct ui_list a, b;
    if (!ui_fonts_for_scale(S, &f))
        return 1;
    dump_items(a_items, 14, a_sel, 2);
    ui_list_init(&a, UI_LIST_GRID, a_items, 14, 0, (struct rect){ d(16), d(16), d(504), d(216) }, S);
    a.cursor = 7;
    a.ring = true;
    ui_list_draw(c, &a, &f);
    dump_items(b_items, 14, b_sel, 1);
    ui_list_init(&b, UI_LIST_GRID, b_items, 14, 0, (struct rect){ d(16), d(16) + d(216) + d(16), d(504), d(216) },
                 S);
    b.top = 1;
    b.cursor = 8;
    b.anchor = 8;
    b.ring = true;
    b.sb = UI_SB_HOVER;
    ui_list_draw(c, &b, &f);
    printf("SCENE grid: scale %u %%, %u columns, page %u of %u lines\n", S * 25, ui_list_columns(&a),
           ui_list_page(&a), ui_list_lines(&a));
    return 0;
}

static int scene_scrollbar(struct ui_canvas *c, int32_t W)
{
    static const struct {
        uint32_t lines, page, top;
        enum ui_sb_state st;
    } cases[8] = {
        { 100, 10, 0, UI_SB_NORMAL }, { 100, 10, 45, UI_SB_HOVER }, { 100, 10, 90, UI_SB_DRAG },
        { 1000, 10, 500, UI_SB_NORMAL }, { 20, 10, 10, UI_SB_NORMAL }, { 11, 10, 1, UI_SB_HOVER },
        { 10, 10, 0, UI_SB_NORMAL }, { 3, 10, 0, UI_SB_NORMAL },
    };
    struct flow fl;
    flow_init(&fl, W, d(16), d(16));
    for (int i = 0; i < 8; i++) {
        struct rect r = flow_place(&fl, d(24), d(160));
        ui_fill(c, r, UI_SURFACE_WINDOW);
        ui_scrollbar_draw(c, r, cases[i].lines, cases[i].page, cases[i].top, cases[i].st, S);
    }
    printf("SCENE scrollbar: scale %u %%, 8 scroll bars, bottom %d\n", S * 25, flow_bottom(&fl));
    return 0;
}

/* ---- 1.5 stage 12: the Files window's icons and the window ---- */

static const uint32_t fileicon_pairs[8][2] = {     /* foreground, background (tests/desktop_ref.py's) */
    { UI_TEXT, UI_SURFACE }, { UI_TEXT_MUTED, UI_SURFACE }, { UI_ACCENT, UI_SURFACE }, { UI_ACCENT, UI_SURFACE_ACTIVE },
    { UI_TEXT_ON_ACCENT, UI_ACCENT }, { UI_TEXT, UI_SURFACE_HOVER }, { UI_TEXT, UI_ACCENT_PRESSED },
    { UI_TEXT, UI_SURFACE_ACTIVE },
};

/* Every colour icon at 16 and 48 dp on surface.window, surface and
 * surface.active; the Files window's stroke icons at 16 and 48 dp in the
 * pairs above. */
static int scene_fileicons(struct ui_canvas *c, int32_t W)
{
    static const uint32_t bgs[3] = { UI_SURFACE_WINDOW, UI_SURFACE, UI_SURFACE_ACTIVE };
    struct flow f;
    flow_init(&f, W, 8, 4);
    uint32_t k = 0, j = 0;
    for (int b = 0; b < 3; b++)
        for (int z = 0; z < 2; z++) {
            int32_t p = d(z ? 48 : 16);
            for (int i = UI_CICON_FIRST; i <= UI_ICON_TRASH_FULL; i++, k++) {   /* 1.5 stage 14b: stage 12's */
                struct rect cell = flow_place(&f, p + 4, p + 4);
                ui_fill(c, cell, bgs[b]);
                ui_icon_draw(c, i, cell.x + 2, cell.y + 2, p, UI_TEXT);
            }
            flow_break(&f);
        }
    for (int z = 0; z < 2; z++) {
        int32_t p = d(z ? 48 : 16);
        for (int i = UI_SICON_FIRST; i < UI_SICON_END; i++, j++) {
            struct rect cell = flow_place(&f, p + 4, p + 4);
            ui_fill(c, cell, fileicon_pairs[j % 8][1]);
            ui_icon_draw(c, i, cell.x + 2, cell.y + 2, p, fileicon_pairs[j % 8][0]);
        }
        flow_break(&f);
    }
    printf("SCENE fileicons: scale %u %%, %u colour icons, %u stroke icons, bottom %d\n", S * 25, k, j,
           flow_bottom(&f));
    return 0;
}

static struct ui_files_view files_scene_view;
static struct ui_fonts files_scene_fonts;

static void files_scene_paint(const struct ui_canvas *c, struct rect r, void *ctx)
{
    (void)ctx;
    ui_files_draw(c, r, S, &files_scene_fonts, &files_scene_view);
}

/* 1.5 stage 13: the scenes after files and files_grid (desktop_ref.py's
 * scene_files_s13: the same views). */
/* 1.6a R3 (part 10): files_more (the header's "..." menu open), files_narrow
 * (the window 480 dp wide, its buttons folded into "...", the menu open),
 * files_cut and files_cut_grid (Work and Plan.md cut, drawn dimmed). */
enum { DUMP_FILES, DUMP_GRID, DUMP_TRASH, DUMP_ASK, DUMP_RENAME_SEL, DUMP_MENU_ITEM, DUMP_MENU_SPACE,
       DUMP_MORE, DUMP_NARROW, DUMP_CUT, DUMP_CUT_GRID };
#define DUMP_FILES_SCENES 11
static const char *const files_scene_names[DUMP_FILES_SCENES] = {
    "files", "files_grid", "files_trash", "files_ask", "files_rename_sel", "files_menu_item", "files_menu_space",
    "files_more", "files_narrow", "files_cut", "files_cut_grid" };

/* 1.6a R3: the "..." menu's rows as files_app.c's fa_more_open sets them
 * for a folder (the folded buttons, then New File, Open, Rename and Show
 * hidden files after a divider); each button's row greyed while it is,
 * Show hidden files ticked while chosen. */
static int dump_more_rows(const struct ui_files_view *v, const struct ui_files_layout *lay,
                          struct ui_menu_more_row *rows, uint16_t *greyed, uint16_t *ticked)
{
    static const enum ui_files_part own[4] = { UF_NEWFILE, UF_OPEN, UF_RENAME, UF_HIDDEN };
    int n = 0;
    *greyed = *ticked = 0;
    for (int i = 0; i < lay->nfold + 4 && n < UI_MENU_ROWS_MAX; i++) {
        enum ui_files_part p = i < lay->nfold ? (enum ui_files_part)lay->fold[i] : own[i - lay->nfold];
        bool grid = v->list && v->list->view == UI_LIST_GRID;
        rows[n].label = p == UF_VIEW ? (grid ? "List view" : "Grid view") : ui_files_button_labels[p];
        rows[n].icon = p == UF_VIEW ? (grid ? UI_ICON_LIST : UI_ICON_GRID) : ui_files_button_icons[p];
        rows[n].act = UI_MENU_NONE;     /* not chosen in a scene */
        rows[n].hint = p == UF_OPEN ? "Enter" : p == UF_RENAME ? "F2" : 0;
        rows[n].divider = p == UF_HIDDEN;
        if (!v->enabled[p])
            *greyed |= (uint16_t)(1u << n);
        if (p == UF_HIDDEN && v->chosen[UF_HIDDEN])
            *ticked |= (uint16_t)(1u << n);
        n++;
    }
    return n;
}
static const char *const dump_trash_titles[4] = { "Name", "", "Original location", "Deleted" };
static uint16_t files_menu_scratch[UI_ABOUT_SCRATCH];

/* The Files window at (16, 4) dp (1.5 stage 15c: (16, 16) before; 4 + 552
 * fits above 800x600's taskbar), UI_FILES_W_DP x UI_FILES_H_DP, active (desktop_ref.py's
 * scene_files: the same view). 1.5 stage 13: `variant` (FS_*); files and
 * files_grid as in 1.5 stage 12. */
static int scene_files(struct ui_canvas *c, int variant)
{
    bool grid = variant == DUMP_GRID || variant == DUMP_CUT_GRID;
    bool cut = variant == DUMP_CUT || variant == DUMP_CUT_GRID;     /* 1.6a R3 */
    static const struct {
        const char *name, *size, *type, *mod;
        int icon;
    } rows[7] = {
        { "Projects", 0, "Folder", "2026-11-20 09:15", UI_ICON_FOLDER },
        { "Work", 0, "Folder", "2026-11-19 17:02", UI_ICON_FOLDER },
        { ".hidden-notes", "0 B", "File", "2026-11-18 08:00", UI_ICON_FILE },
        { "Notes.txt", "1.2 KiB", "Text file", "2026-11-20 10:41", UI_ICON_TEXTFILE },
        { "Plan.md", "3.4 KiB", "Text file", "2026-11-20 11:05", UI_ICON_TEXTFILE },
        { "Project Link", "24 B", "Link", "2026-11-17 12:30", UI_ICON_LINK },
        { "data.bin", "12.0 MiB", "File", "2026-11-16 22:59", UI_ICON_FILE },
    };
    static struct ui_list_item items[7];
    static struct ui_list list;
    static struct ui_textfield field;
    static struct files_pathbar pb;
    static struct ui_window w;
    if (!ui_fonts_for_scale(S, &files_scene_fonts))
        return 1;
    struct rect r = { d(16), d(4), d(variant == DUMP_NARROW ? 480 : UI_FILES_W_DP), d(UI_FILES_H_DP) };  /* 15c; R3 */
    struct ui_files_view *v = &files_scene_view;
    /* 1.6a R3: the layout is the view's (its bar, the Trash's header) */
    v->bar = UI_FILES_BAR_LIVE;
    v->trash = variant == DUMP_TRASH || variant == DUMP_ASK;
    v->thispc = false;
    struct ui_files_layout lay;
    ui_files_layout(r, S, files_scene_fonts.regular, v, &lay);
    for (int i = 0; i < 7; i++) {
        items[i].name = rows[i].name;
        items[i].size = rows[i].size;
        items[i].type = rows[i].type;
        items[i].modified = rows[i].mod;
        items[i].icon = rows[i].icon;
        items[i].selected = grid ? i == 3 : (i == 3 || i == 4);
        items[i].cut = cut && (i == 1 || i == 4);       /* 1.6a R3 */
    }
    ui_list_init(&list, grid ? UI_LIST_GRID : UI_LIST_DETAILS, items, 7, dump_titles, lay.content, S);
    list.cursor = grid ? 3 : 4;
    list.ring = grid;
    ui_textfield_set(&field, "Plan-2026.md");
    ui_textfield_fit_font(&field, ui_files_field_rect(&list, 4), S, files_scene_fonts.regular);     /* 1.6a R2 */
    ui_files_pathbar(&lay, S, files_scene_fonts.regular, FILES_VIEW_FOLDER, "/home/user/Documents", 20, &pb);
    v->mode = UI_FILES_LIST;
    v->bar = UI_FILES_BAR_LIVE;
    for (int i = 0; i < UF_BUTTONS; i++) {
        v->enabled[i] = i != UF_FORWARD;
        v->chosen[i] = i == UF_LIST || i == UF_HIDDEN;      /* files_grid: List stale on purpose */
    }
    v->hover = grid ? UF_NONE : UF_NEWFOLDER;      /* 1.6a R3: header buttons (New File, Open left it) */
    v->pressed = grid ? UF_NONE : UF_COPY;
    v->tip = grid ? UF_NONE : UF_BACK;
    v->place = 2;
    v->pb = &pb;
    v->list = &list;
    v->renaming = !grid;
    v->field = &field;
    v->panel_icon = UI_ICON_NONE;
    v->status = "7 items \xFA 300.0 MiB free on /";     /* 1.6a R3: the words of ui_files_count_text */
    v->status_error = false;
    /* 1.5 stage 13: the Trash view (and the question over it), the
     * selected rename field, the menus. */
    static const struct {
        const char *name, *loc, *date;
        int icon;
    } trows[4] = {
        { "Old Projects", "Home > Documents", "2026-11-20 09:15", UI_ICON_FOLDER },
        { "notes.txt", "Home", "2026-11-20 10:41", UI_ICON_TEXTFILE },
        { "Project Link", "... > Projects > 2026", "2026-11-19 17:02", UI_ICON_LINK },
        { "lost.bin", "(unknown original location)", "(unknown date)", UI_ICON_FILE },
    };
    if (variant == DUMP_TRASH || variant == DUMP_ASK) {
        for (int i = 0; i < 4; i++) {
            items[i].name = trows[i].name;
            items[i].size = 0;
            items[i].type = trows[i].loc;
            items[i].modified = trows[i].date;
            items[i].icon = trows[i].icon;
            items[i].selected = i == 1;
        }
        ui_list_init(&list, UI_LIST_DETAILS, items, 4, dump_trash_titles, lay.content, S);
        list.wide = true;
        list.cursor = 1;
        ui_files_pathbar(&lay, S, files_scene_fonts.regular, FILES_VIEW_TRASH, "", 0, &pb);
        v->trash = true;
        v->place = 7;
        v->renaming = false;
        v->hover = variant == DUMP_TRASH ? UF_RESTORE_ALL : UF_NONE;
        v->pressed = UF_NONE;
        v->tip = UF_NONE;
        v->status = "4 items \xFA 300.0 MiB free on /";
        if (variant == DUMP_ASK) {
            v->mode = UI_FILES_ASK;
            v->ask_line1 = "Empty the Trash?";
            v->ask_line2 = "4 items will be deleted permanently.";
            v->ask_label = "Empty Trash";
            v->ask_focus = 0;
            v->ask_ring = true;
            v->ask_state[0] = UI_BUTTON_NORMAL;
            v->ask_state[1] = UI_BUTTON_HOVER;
        }
    } else if (variant >= DUMP_MORE) {      /* 1.6a R3: no rename field, hover, press or tooltip */
        v->renaming = false;
        v->hover = v->pressed = v->tip = UF_NONE;
    } else if (variant >= DUMP_RENAME_SEL) {
        ui_textfield_set(&field, "Plan.md");
        ui_textfield_select_all(&field);
        ui_textfield_fit_font(&field, ui_files_field_rect(&list, 4), S, files_scene_fonts.regular);
        v->renaming = variant == DUMP_RENAME_SEL;
        v->hover = variant == DUMP_RENAME_SEL ? UF_PASTE : UF_NONE;
        v->pressed = UF_NONE;
        v->tip = variant == DUMP_RENAME_SEL ? UF_PASTE : UF_NONE;
        v->chosen[UF_HIDDEN] = variant == DUMP_MENU_SPACE;
    }
    w.name = "Files";
    w.title = "Files";
    w.icon = UI_ICON_FOLDER;
    w.w = r.w;
    w.h = r.h;
    w.buttons = UI_WIN_MINIMISE | UI_WIN_MAXIMISE;
    w.resizable = true;
    w.grows = true;
    w.header = true;                    /* 1.6a R3: as files_app.c's window (its header, no title) */
    w.paint = files_scene_paint;
    ui_window_draw(c, &w, r, true, UI_BUTTON_NORMAL, S, &files_scene_fonts);
    if (variant == DUMP_MENU_ITEM || variant == DUMP_MENU_SPACE) {
        /* The menu above the window (the desktop draws it last), at a
         * point inside it: the item's with Paste greyed and Cut selected
         * by the pointer; the empty space's with Show hidden files ticked,
         * opened by the keyboard (New Folder selected, the ring). */
        struct ui_menu m;
        enum ui_menu_kind k = variant == DUMP_MENU_ITEM ? UI_MENU_FILES_ITEM : UI_MENU_FILES_SPACE;
        int32_t W = (int32_t)c->s->width, bar = dock_work_h((int32_t)c->s->height, S);     /* 1.6a R4-2c */
        ui_menu_init(&m, k, S, ui_menu_place_kind(k, S, W, bar, d(300), d(200)));
        if (k == UI_MENU_FILES_ITEM) {
            m.greyed = 1u << 4;         /* Paste (1.5 stage 15d: row 4, after Copy as path) */
            m.sel = 1;
        } else {
            m.ticked = 1u << 3;
            m.sel = 0;
            m.ring = true;
        }
        if (!ui_menu_draw(c, &m, &files_scene_fonts, files_menu_scratch, UI_ABOUT_SCRATCH))
            return 1;
    }
    if (variant == DUMP_MORE || variant == DUMP_NARROW) {
        /* 1.6a R3: the "..." menu where fa_more_open opens it (its right
         * edge at the button's, 4 dp below, never left of the window),
         * opened by the mouse. */
        struct ui_menu_more_row mr[UI_MENU_ROWS_MAX];
        uint16_t g, t;
        int n = dump_more_rows(v, &lay, mr, &g, &t);
        ui_menu_more_set(mr, n);
        struct rect b = lay.button[UF_MORE];
        int32_t x = b.x + b.w - d(264), y = b.y + b.h + d(4);
        if (x < r.x)
            x = r.x;
        struct ui_menu m;
        int32_t W = (int32_t)c->s->width, bar = dock_work_h((int32_t)c->s->height, S);     /* 1.6a R4-2c */
        ui_menu_init(&m, UI_MENU_FILES_MORE, S, ui_menu_place_kind(UI_MENU_FILES_MORE, S, W, bar, x, y));
        m.greyed = g;
        m.ticked = t;
        if (!ui_menu_draw(c, &m, &files_scene_fonts, files_menu_scratch, UI_ABOUT_SCRATCH))
            return 1;
        printf("SCENE %s: the \"...\" menu: %d rows (%d folded buttons) at (%d, %d)\n", files_scene_names[variant], n,
               (int)lay.nfold, m.r.x, m.r.y);
    }
    printf("SCENE %s: scale %u %%, the window %dx%d, %u path cells\n", files_scene_names[variant], S * 25, r.w,
           r.h, ui_files_path_cells(&lay, S, files_scene_fonts.regular));
    return 0;
}

/* 1.5 stage 14b (notes (12), (14), (15)): This PC (Live; Disk with the CD
 * drive, a card selected; read-only, a card hovered and Open's tooltip), box
 * selection in the list and the grid, a drag (the drop target row and the
 * badge); desktop_ref.py's scene_files_s14 draws the same views. */
static const char *const files14_names[8] = { "files_thispc", "files_thispc_cd", "files_thispc_ro", "files_band",
                                              "files_band_grid", "files_drag",
                                              "files_tree", "files_cardpanel" };     /* 1.5 stage 15c */

static int scene_files_s14(struct ui_canvas *c, int variant)
{
    static const struct {
        const char *name, *size, *type, *mod;
        int icon;
    } rows[7] = {
        { "Projects", 0, "Folder", "2026-11-20 09:15", UI_ICON_FOLDER },
        { "Work", 0, "Folder", "2026-11-19 17:02", UI_ICON_FOLDER },
        { ".hidden-notes", "0 B", "File", "2026-11-18 08:00", UI_ICON_FILE },
        { "Notes.txt", "1.2 KiB", "Text file", "2026-11-20 10:41", UI_ICON_TEXTFILE },
        { "Plan.md", "3.4 KiB", "Text file", "2026-11-20 11:05", UI_ICON_TEXTFILE },
        { "Project Link", "24 B", "Link", "2026-11-17 12:30", UI_ICON_LINK },
        { "data.bin", "12.0 MiB", "File", "2026-11-16 22:59", UI_ICON_FILE },
    };
    static struct ui_list_item items[7];
    static struct ui_list list;
    static struct files_pathbar pb;
    static struct ui_window w;
    static struct ui_files_card cards[3];
    static char figs[3][FILES_USAGE_TEXT];
    if (!ui_fonts_for_scale(S, &files_scene_fonts))
        return 1;
    const struct font *fr = files_scene_fonts.regular;
    struct ui_files_view *v = &files_scene_view;
    memset(v, 0, sizeof(*v));
    /* 1.5 stage 15c: files_tree and files_cardpanel on files_thispc_cd's This PC (Disk mode). */
    bool thispc = variant <= 2 || variant >= 6;
    int dv = variant >= 6 ? 1 : variant;
    enum ui_files_bar bar = dv == 1 ? UI_FILES_BAR_NONE : dv == 2 ? UI_FILES_BAR_RO : UI_FILES_BAR_LIVE;
    if (!thispc)
        bar = UI_FILES_BAR_LIVE;
    struct rect r = { d(16), d(4), d(UI_FILES_W_DP), d(UI_FILES_H_DP) };    /* 1.5 stage 15c */
    struct ui_files_layout lay;
    v->bar = bar;                           /* 1.6a R3: the layout is the view's */
    v->thispc = thispc;
    ui_files_layout(r, S, fr, v, &lay);
    for (int i = 0; i < 7; i++) {
        items[i].name = rows[i].name;
        items[i].size = rows[i].size;
        items[i].type = rows[i].type;
        items[i].modified = rows[i].mod;
        items[i].icon = rows[i].icon;
        items[i].selected = false;
    }
    ui_list_init(&list, UI_LIST_DETAILS, items, thispc ? 0 : 7, dump_titles, lay.content, S);
    v->mode = UI_FILES_LIST;
    v->bar = bar;
    for (int i = 0; i < UF_BUTTONS; i++) {
        v->enabled[i] = i != UF_FORWARD;
        v->chosen[i] = i == UF_LIST || i == UF_HIDDEN;
    }
    v->hover = v->pressed = v->tip = UF_NONE;
    v->place = 2;
    v->pb = &pb;
    v->list = &list;
    v->panel_icon = UI_ICON_NONE;
    v->status = "7 items \xFA 300.0 MiB free on /";     /* 1.6a R3 */
    ui_files_pathbar(&lay, S, fr, FILES_VIEW_FOLDER, "/home/user/Documents", 20, &pb);     /* 1.6a R2 */
    int32_t badge_x = 0, badge_y = 0;
    if (thispc) {
        static const struct {
            const char *name;
            int icon;
            bool bar, ro;
            uint64_t used, total;
        } defs[3][3] = {
            { { "Memory (Live): /, /tmp", UI_ICON_MEMORY, true, false, 4194304, 67108864 },
              { "No disk in use", UI_ICON_DISK, false, false, 0, 0 } },
            { { "Memory: /, /tmp", UI_ICON_MEMORY, true, false, 1048576, 67108864 },
              { "Disk 0 'madire-test': /home", UI_ICON_DISK, true, false, 2621440, 66060288 },
              { "CD drive: not used", UI_ICON_CD, false, false, 0, 0 } },
            { { "Memory: /, /tmp", UI_ICON_MEMORY, true, false, 0, 67108864 },
              { "Disk 1 'madire-test': /home (read-only)", UI_ICON_DISK, true, true, 66060288, 66060288 } },
        };
        static const uint32_t counts[3] = { 2, 3, 2 };
        static const int32_t sels[3] = { -1, 1, 1 }, hovers[3] = { 0, -1, 0 };
        for (uint32_t k = 0; k < counts[dv]; k++) {
            files_usage_text(defs[dv][k].used, defs[dv][k].total, figs[k]);
            cards[k].name = defs[dv][k].name;
            cards[k].figures = figs[k];
            cards[k].icon = defs[dv][k].icon;
            cards[k].bar = defs[dv][k].bar;
            cards[k].ro = defs[dv][k].ro;
            cards[k].used = defs[dv][k].used;
            cards[k].total = defs[dv][k].total;
        }
        for (int i = 0; i < UF_BUTTONS; i++)
            v->enabled[i] = true;
        v->enabled[UF_FORWARD] = v->enabled[UF_UP] = v->enabled[UF_LIST] = v->enabled[UF_GRID] = false;
        v->card_sel = sels[dv];
        v->card_hover = hovers[dv];
        v->enabled[UF_OPEN] = v->card_sel >= 0 && cards[v->card_sel].bar;   /* a card that opens: the ones with a bar */
        v->thispc = true;
        v->cards = cards;
        v->ncards = counts[dv];
        v->place = 8;
        v->status = "";
        v->tip = variant == 2 ? UF_OPEN : UF_NONE;
        ui_files_pathbar(&lay, S, fr, FILES_VIEW_THISPC, "/", 1, &pb);
        if (variant == 6) {             /* 1.5 stage 15c: the tree unfolded (every card, note (17)(b)) */
            static const char *const tnames[3] = { "Memory", "madire-test", "CD drive" };
            v->tree_open = true;
            v->tree_n = 3;
            v->tree_icon[0] = UI_ICON_MEMORY;
            v->tree_icon[1] = UI_ICON_DISK;
            v->tree_icon[2] = UI_ICON_CD;
            v->tree_name[0] = tnames[0];
            v->tree_name[1] = tnames[1];
            v->tree_name[2] = tnames[2];
        } else if (variant == 7) {      /* 1.5 stage 15c: the disk card's Properties */
            static char cvals[3][FILES_SIZE_TEXT];
            files_size_text(cards[1].used, cvals[0]);
            files_size_text(cards[1].total - cards[1].used, cvals[1]);
            files_size_text(cards[1].total, cvals[2]);
            v->mode = UI_FILES_PANEL;
            v->panel_card = true;
            v->panel_cardp = &cards[1];
            v->panel_icon = UI_ICON_DISK;
            v->panel_card_values[0] = cards[1].name;
            v->panel_card_values[1] = "ext2";
            v->panel_card_values[2] = "/home";
            v->panel_card_values[3] = cvals[0];
            v->panel_card_values[4] = cvals[1];
            v->panel_card_values[5] = cvals[2];
        }
    } else if (variant == 3 || variant == 4) {
        struct rect cr = lay.content;
        int32_t ax, bx;
        int64_t ay, by;
        if (variant == 3) {
            ax = cr.x + d(200);
            ay = d(10);
            bx = cr.x + d(400);
            by = d(80);
        } else {
            list.view = UI_LIST_GRID;
            ax = cr.x + d(110);
            ay = d(20);
            bx = cr.x + d(290);
            by = d(120);
        }
        ui_list_band(&list, ax, ay, bx, by, 0, false);
        v->band_on = true;
        v->band = ui_list_band_rect(&list, ax, ay, bx, by);
    } else {                            /* files_drag: Notes.txt and Plan.md dragged onto Work */
        items[3].selected = items[4].selected = true;
        list.drop = 1;
        struct rect b = ui_list_body(&list);
        badge_x = lay.content.x + d(300);
        badge_y = b.y + d(28) + d(14);
    }
    w.name = "Files";
    w.title = "Files";
    w.icon = UI_ICON_FOLDER;
    w.w = r.w;
    w.h = r.h;
    w.buttons = UI_WIN_MINIMISE | UI_WIN_MAXIMISE;
    w.resizable = true;
    w.grows = true;
    w.header = true;                    /* 1.6a R3: as files_app.c's window (its header, no title) */
    w.paint = files_scene_paint;
    ui_window_draw(c, &w, r, true, UI_BUTTON_NORMAL, S, &files_scene_fonts);
    int sel = 0;
    for (uint32_t i = 0; i < list.n; i++)
        sel += list.items[i].selected;
    if (variant == 5) {
        struct rect br = ui_files_badge_rect(badge_x, badge_y, S, fr, "2 items");
        ui_files_badge_draw(c, br, S, fr, UI_ICON_TEXTFILE, "2 items");
        printf("SCENE %s: scale %u %%, the window %dx%d, the badge at (%d, %d) %dx%d\n", files14_names[variant],
               S * 25, r.w, r.h, br.x, br.y, br.w, br.h);
    } else if (thispc) {
        printf("SCENE %s: scale %u %%, the window %dx%d, %u cards\n", files14_names[variant], S * 25, r.w, r.h,
               v->ncards);
    } else {
        printf("SCENE %s: scale %u %%, the window %dx%d, %d selected\n", files14_names[variant], S * 25, r.w, r.h,
               sel);
    }
    return 0;
}

/* 1.5 stage 14b: This PC, the disk, the memory and the CD drive at 16 and
 * 48 dp on surface.window, surface and surface.active. */
static int scene_storageicons(struct ui_canvas *c, int32_t W)
{
    static const uint32_t bgs[3] = { UI_SURFACE_WINDOW, UI_SURFACE, UI_SURFACE_ACTIVE };
    struct flow f;
    flow_init(&f, W, 8, 4);
    uint32_t k = 0;
    for (int b = 0; b < 3; b++)
        for (int z = 0; z < 2; z++) {
            int32_t p = d(z ? 48 : 16);
            for (int i = UI_ICON_THISPC; i <= UI_ICON_CD; i++, k++) {
                struct rect cell = flow_place(&f, p + 4, p + 4);
                ui_fill(c, cell, bgs[b]);
                ui_icon_draw(c, i, cell.x + 2, cell.y + 2, p, UI_TEXT);
            }
            flow_break(&f);
        }
    printf("SCENE storageicons: scale %u %%, %u colour icons, bottom %d\n", S * 25, k, flow_bottom(&f));
    return 0;
}

/* 1.5 stage 15b: the desktop's icons (a Desktop folder of six items) in
 * their states on bg.deep, and the desktop's dialog (a question, a
 * message); desktop_ref.py's scene_desk draws the same views. */
static const char *const desk_names[8] = { "desk_icons", "desk_selected", "desk_band", "desk_drop", "desk_rename",
                                           "desk_full", "desk_ask", "desk_message" };
/* 1.6a D2: the same six items at another size or with Align icons to grid
 * off, icons 1 and 2 selected, the ring on 2: desk_large, desk_small,
 * desk_free (Medium, at dsize_at's places in dp, off the grid). */
static const char *const dsize_names[3] = { "desk_large", "desk_small", "desk_free" };
static const struct desk_place dsize_at[7] = { { 0, 0 },     { 131, 7 },   { 233, 101 }, { 37, 190 },
                                               { 340, 55 },  { 338, 243 }, { 501, 333 } };

static int scene_desk(struct ui_canvas *c, int32_t W, int32_t H, int variant)
{
    static const struct ui_desk_item items[6] = {   /* 1.6a R3: photo.png (icon 3) cut, drawn dimmed */
        { "Projects", UI_ICON_FOLDER, false },
        { "notes.txt", UI_ICON_TEXTFILE, false },
        { "photo.png", UI_ICON_FILE, true },
        { "A name much longer than its cell.txt", UI_ICON_TEXTFILE, false },
        { "shortcut", UI_ICON_LINK, false },
        { "caf\xe9 \x01menu.txt", UI_ICON_TEXTFILE, false },
    };
    static struct desk_icons di;
    static struct ui_textfield field;
    static struct ui_fonts fonts;
    static struct ui_desk_dialog dlg;
    if (!ui_fonts_for_scale(S, &fonts))
        return 1;
    int32_t bar = dock_work_h(H, S);    /* 1.6a R4-2c: the work area's bottom */
    if (variant >= 6) {
        if (variant == 6) {
            ui_desk_dialog_init(&dlg, S, &fonts, W, bar, "Delete 'notes.txt' permanently?", "", "Delete", true);
            dlg.st[1] = UI_BUTTON_HOVER;
        } else {
            ui_desk_dialog_init(&dlg, S, &fonts, W, bar, "Can't paste 'notes.txt': the disk is", "full.", 0, false);
            dlg.st[0] = UI_BUTTON_HOVER;
        }
        ui_desk_dialog_draw(c, &dlg);
        printf("SCENE %s: scale %u %%, the dialog at (%d, %d) %dx%d, %d buttons\n", desk_names[variant], S * 25,
               dlg.w.r.x, dlg.w.r.y, dlg.w.r.w, dlg.w.r.h, dlg.buttons);
        return 0;
    }
    desk_icons_init(&di, (struct rect){ 0, 0, W, bar }, S, 6);
    struct ui_desk_view v = { &di, items, false, -1, 0, false, { 0, 0, 0, 0 } };
    if (variant == 1) {                 /* icons 2 and 4 selected, the ring on 4 */
        di.sel[2] = di.sel[4] = 1;
        di.cursor = 4;
        di.ring = true;
    } else if (variant == 2) {          /* the band across icons 1 to 3 */
        struct rect c1 = desk_icons_cell(&di, 1), c3 = desk_icons_cell(&di, 3);
        di.sel[1] = di.sel[2] = di.sel[3] = 1;
        v.band_on = true;
        v.band = (struct rect){ c1.x + d(20), c1.y + d(30), d(60), c3.y + d(10) - c1.y - d(30) };
    } else if (variant == 3) {          /* icon 2 selected, the folder icon 1 a drop target */
        di.sel[2] = 1;
        di.drop = 1;
    } else if (variant == 4) {          /* icon 2 renamed, its whole name selected */
        di.sel[2] = 1;
        di.cursor = 2;
        ui_textfield_set(&field, items[1].name);
        ui_textfield_select_all(&field);
        ui_textfield_fit_font(&field, ui_desk_field_rect(&di, 2), S, fonts.regular);     /* 1.6a R2 */
        v.renaming = 2;
        v.field = &field;
    } else if (variant == 5) {          /* the Trash full, selected, the ring on */
        v.trash_full = true;
        di.sel[0] = 1;
        di.cursor = 0;
        di.ring = true;
    } else if (variant < 0) {           /* 1.6a D2: dsize_names[-1 - variant] */
        if (variant == -3)
            di.at = dsize_at;
        else
            di.size = variant == -1 ? DESK_SIZE_LARGE : DESK_SIZE_SMALL;
        desk_icons_resize(&di, 6);
        di.sel[1] = di.sel[2] = 1;
        di.cursor = 2;
        di.ring = true;
    }
    ui_desk_draw(c, &v, &fonts);
    printf("SCENE %s: scale %u %%, %u rows x %u columns, %u icons, %u selected\n",
           variant < 0 ? dsize_names[-1 - variant] : desk_names[variant], S * 25,
           di.rows, di.cols, di.n, desk_icons_nsel(&di));
    return 0;
}

/* 1.5 stage 15c (note (17)): the right-click menus on the taskbar (09:41):
 * a menu of each new kind at its point (dx, dy dp from the screen's right
 * edge and the taskbar's top; placed as the Files menus), its row
 * selected, the ring, the greyed rows; desktop_ref.py's RMENU_SCENES. */
static const struct {
    const char *name;
    enum ui_menu_kind kind;
    int32_t dx, dy;
    int sel;
    bool ring;
    uint8_t greyed;
} rmenus[12] = {
    { "rmenu_win", UI_MENU_WIN, 400, 300, 0, true, 0 },
    { "rmenu_winmax", UI_MENU_WIN_MAX, 400, 300, 1, false, 0 },
    { "rmenu_taskmin", UI_MENU_TASK_MIN, 300, 10, 2, false, 0 },
    { "rmenu_taskbar", UI_MENU_TASKBAR, 200, 10, 0, false, 4 },
    { "rmenu_pccard", UI_MENU_PC_CARD, 500, 400, 2, false, 0 },        /* 1.5 stage 15d: Properties is row 2 */
    { "rmenu_loc", UI_MENU_LOC, 600, 200, 0, false, 0 },
    /* 1.5 stage 15d (note (17)(c)): the path bar's (Copy address selected), a text field's (by the keyboard:
     * Copy selected with the ring, Paste greyed), the Console window's (Paste selected), the Text Viewer's
     * (Copy greyed, Select all selected) */
    { "rmenu_pathbar", UI_MENU_PATH_PART, 600, 300, 1, false, 0 },
    { "rmenu_field", UI_MENU_FIELD, 500, 300, 1, true, 4 },
    { "rmenu_console", UI_MENU_CONSOLE_WIN, 400, 200, 1, false, 0 },
    { "rmenu_viewer", UI_MENU_VIEWER, 300, 200, 1, false, 1 },
    /* 1.5 stage 15f (note (17)(e)): a window's taskbar button menu (Pin to taskbar selected, the pin), a pin's
     * button with no window (Open, Unpin from taskbar selected, the crossed pin) */
    { "rmenu_taskbtn", UI_MENU_TASK_WIN, 300, 10, 3, false, 0 },
    { "rmenu_taskpin", UI_MENU_TASK_PIN, 300, 10, 1, false, 0 },
};

static int scene_rmenus(struct surface *s, const struct fbcon_layout *cl, const char *name)
{
    struct desktop_layout l;
    struct ui_fonts f;
    if (!dump_layout(&l, s, cl) || !ui_fonts_for_scale(cl->scale, &f))
        return 1;
    uint32_t sc = cl->scale;
    int32_t W = (int32_t)s->width;
    int k = -1;
    for (int i = 0; i < 12; i++)
        if (strcmp(name, rmenus[i].name) == 0)
            k = i;
    if (k < 0)
        return 2;
    struct ui_menu menu;
    ui_menu_init(&menu, rmenus[k].kind, sc,
                 ui_menu_place_kind(rmenus[k].kind, sc, W, l.bar.y, W - ui_px(rmenus[k].dx, sc),
                                    l.bar.y - ui_px(rmenus[k].dy, sc)));
    menu.sel = rmenus[k].sel;
    menu.ring = rmenus[k].ring;
    menu.greyed = rmenus[k].greyed;
    struct ui_canvas c;
    ui_canvas_init(&c, s);
    desktop_draw_taskbar_m(s, &l, (struct rect){ 0, 0, W, (int32_t)s->height }, "09:41", UI_M_NORMAL);
    bool whole = ui_menu_draw(&c, &menu, &f, menu_scratch, UI_ABOUT_SCRATCH);
    printf("SCENE %s: scale %u %%, the menu at (%d, %d) %dx%d, row %d selected%s\n", name, sc * 25, menu.r.x,
           menu.r.y, menu.r.w, menu.r.h, menu.sel, menu.ring ? ", the ring on" : "");
    return whole ? 0 : 1;
}

/* 1.5 stage 15e: the M panel with six pins (tests/desktop_ref.py's PANEL_PINS); 1.6a R4-3: no app colour (slate). */
static const struct ui_menu_tile panel_pins[6] = {
    { "Documents", UI_ICON_DOCUMENTS, 0 }, { "Music", UI_ICON_MUSIC, 0 }, { "Projects", UI_ICON_FOLDER, 0 },
    { "notes.txt", UI_ICON_TEXTFILE, 0 }, { "Quarterly report 2026.pdf", UI_ICON_FILE, 0 },
    { "shortcut", UI_ICON_LINK, 0 },
};

static int scene_panel(struct surface *s, const struct fbcon_layout *cl, const char *name)
{
    struct desktop_layout l;
    struct ui_fonts f;
    if (!dump_layout(&l, s, cl) || !ui_fonts_for_scale(cl->scale, &f))
        return 1;
    uint32_t sc = cl->scale;
    int32_t W = (int32_t)s->width;
    static char more[26][16];
    struct ui_menu_tile tiles[UI_MENU_TILES_MAX];
    for (int k = 0; k < UI_MENU_APPS; k++)
        tiles[k] = ui_menu_app_tile(k);
    for (int k = 0; k < 6; k++)
        tiles[UI_MENU_APPS + k] = panel_pins[k];
    for (int k = 6; k < UI_MENU_PINS_MAX; k++) {
        snprintf(more[k - 6], sizeof(more[k - 6]), "Pin %02d", k);
        tiles[UI_MENU_APPS + k] = (struct ui_menu_tile){ more[k - 6], UI_ICON_FOLDER, 0 };
    }
    struct ui_menu m, tm;
    bool has_tm = false;
    /* 1.6a R4-3: each size's placement (panel_small, panel_large; the
     * others Medium), search on as the desktop opens it (the field);
     * panel_search ("co" typed, the field focused, Console the first match
     * with the ring: the owner's rule on R4-3's review), panel_allapps (All
     * apps selected by the keyboard, the ring). */
    int size = strcmp(name, "panel_small") == 0   ? UI_MPANEL_SMALL
               : strcmp(name, "panel_large") == 0 ? UI_MPANEL_LARGE
                                                  : UI_MPANEL_MEDIUM;
    ui_menu_init(&m, UI_MENU_M, sc, ui_menu_place_panel(sc, W, l.bar.y, size));
    m.psize = (uint8_t)size;
    m.tiles = UI_MENU_APPS + 6;
    ui_menu_panel_search(&m, "");
    if (strcmp(name, "panel_small") == 0 || strcmp(name, "panel_large") == 0) {
        m.sel = 0;
        m.ring = true;
    } else if (strcmp(name, "panel_search") == 0) {
        ui_menu_panel_search(&m, "co");
        m.field = true;
        m.sel = ui_menu_panel_first(&m);        /* typing wins: the first match with the ring */
        m.ring = true;
    } else if (strcmp(name, "panel_allapps") == 0) {
        m.sel = m.tiles + 1;
        m.ring = true;
    } else if (strcmp(name, "panel_hover") == 0) {
        m.sel = 4;
    } else if (strcmp(name, "panel_ring") == 0) {
        m.tiles = UI_MENU_TILES_MAX;
        m.sel = m.tiles - 1;
        m.ring = true;
        ui_menu_panel_turn(&m, ui_menu_panel_page_of(&m, m.sel));
    } else if (strcmp(name, "panel_power") == 0) {
        m.sel = m.tiles;
        m.ring = true;
    } else if (strcmp(name, "panel_tilemenu") == 0) {
        m.sel = 5;
        struct rect tr = ui_menu_row_rect(&m, 5);
        ui_menu_init(&tm, UI_MENU_M_PIN, sc,
                     ui_menu_place_kind(UI_MENU_M_PIN, sc, W, l.bar.y, tr.x + tr.w / 2, tr.y + tr.h / 2));
        tm.sel = 1;
        has_tm = true;
    } else if (strcmp(name, "panel_pins") != 0 && strcmp(name, "panel_search") != 0) {
        return 2;
    }
    struct ui_canvas c;
    ui_canvas_init(&c, s);
    desktop_draw_taskbar_m(s, &l, (struct rect){ 0, 0, W, (int32_t)s->height }, "09:41", UI_M_OPEN);
    bool whole = ui_menu_draw_tiles(&c, &m, &f, menu_scratch, UI_ABOUT_SCRATCH, tiles);
    printf("SCENE %s: scale %u %%, the M panel at (%d, %d) %dx%d, %u tiles, tile %d selected%s, page %u of %d", name,
           sc * 25, m.r.x, m.r.y, m.r.w, m.r.h, (uint32_t)m.tiles, m.sel, m.ring ? ", the ring on" : "",
           (uint32_t)m.page + 1u, ui_menu_panel_pages(&m));
    if (ui_menu_panel_searching(&m))            /* 1.6a R4-3 */
        printf(", search '%s': %d shown%s", m.query, ui_menu_panel_shown(&m), m.field ? ", the field focused" : "");
    if (has_tm) {
        whole &= ui_menu_draw(&c, &tm, &f, menu_scratch, UI_ABOUT_SCRATCH);
        printf("; the M pinned tile menu at (%d, %d) %dx%d, row %d selected", tm.r.x, tm.r.y, tm.r.w, tm.r.h, tm.sel);
    }
    printf("\n");
    return whole ? 0 : 1;
}

/* 1.6a R4-3: the App grid's scenes (see the top of this file). */
static int scene_appgrid(struct surface *s, const struct fbcon_layout *cl, const char *name)
{
    struct desktop_layout l;
    struct ui_fonts f;
    if (!dump_layout(&l, s, cl) || !ui_fonts_for_scale(cl->scale, &f))
        return 1;
    uint32_t sc = cl->scale;
    struct rect all = { 0, 0, (int32_t)s->width, (int32_t)s->height };
    if (strcmp(name, "apps_hover") == 0 || strcmp(name, "apps_pressed") == 0) {
        l.apps = strcmp(name, "apps_hover") == 0 ? UI_M_HOVER : UI_M_PRESSED;
        desktop_draw_taskbar(s, &l, all, "09:41");
        printf("SCENE %s: scale %u %%, the App grid button at (%d, %d) %dx%d\n", name, sc * 25, l.apps_cell.x,
               l.apps_cell.y, l.apps_cell.w, l.apps_cell.h);
        return ui_rect_empty(l.apps_cell) ? 1 : 0;
    }
    const char *query = strcmp(name, "appgrid_search") == 0  ? "co"
                        : strcmp(name, "appgrid_none") == 0  ? "zz"
                        : strcmp(name, "appgrid_nosearch") == 0 ? 0
                                                              : "";
    bool plain = strcmp(name, "appgrid_plain") == 0;
    if (strcmp(name, "appgrid") != 0 && strcmp(name, "appgrid_key") != 0 && strcmp(name, "appgrid_search") != 0 &&
        strcmp(name, "appgrid_none") != 0 && strcmp(name, "appgrid_nosearch") != 0 && !plain)
        return 2;
    struct wallpaper wp;
    dump_glow(&wp, s->width, s->height, sc);
    trace_off = true;                   /* the wallpaper and its faint logo: no pair */
    desktop_draw_background(s, &l, &wp, all);
    trace_off = false;
    uint32_t cell = (uint32_t)ui_px(4, sc);
    uint64_t bytes = ui_frost_bytes(s->width, s->height, cell);
    void *mem = bytes ? malloc((size_t)bytes) : 0;
    struct ui_frost fr;
    if (!mem || !ui_frost_build(&fr, mem, bytes, s, cell)) {
        free(mem);
        return 1;
    }
    struct ui_backdrop bd;
    ui_frost_backdrop(&bd, &fr);
    struct ui_appgrid g;
    ui_appgrid_init(&g, sc, (int32_t)s->width, (int32_t)s->height, l.bar.y, UI_MENU_APPS, query);
    if (strcmp(name, "appgrid") != 0) {         /* as the keyboard opens it: the first item shown */
        g.sel = ui_appgrid_first(&g);
        g.by_key = true;
    }
    if (strcmp(name, "appgrid_search") == 0)
        g.field = true;
    struct ui_canvas c;
    ui_canvas_init(&c, s);
    ui_appgrid_draw(&c, &g, &f, plain ? 0 : &bd);
    l.bd = plain ? 0 : &bd;
    l.glass = UI_GLASS_MEDIUM;
    l.apps = UI_M_OPEN;
    desktop_draw_taskbar(s, &l, all, "09:41");
    l.bd = 0;
    free(mem);
    struct rect a = ui_appgrid_area(&g), fd = ui_appgrid_field(&g);
    printf("SCENE %s: scale %u %%, the App grid %d x %d a page (area (%d, %d) %dx%d), the field (%d, %d) %dx%d, "
           "%d shown, item %d selected%s%s\n", name, sc * 25, ui_appgrid_cols(&g), ui_appgrid_rows(&g), a.x, a.y,
           a.w, a.h, fd.x, fd.y, fd.w, fd.h, ui_appgrid_shown(&g), g.sel, g.field ? ", the field focused" : "",
           plain ? ", no backdrop" : "");
    return 0;
}

/* 1.6a S4c: Madire Settings (ui_settings.h), centred above the taskbar on
 * bg.deep, focused, 528 dp high where 552 do not fit (800x600); each scene
 * a page and a state (tests/desktop_ref.py's SETTINGS_SCENES, the same
 * table): the defaults on every page; the ring, the pointer, the notes, a
 * greyed control, no desktop; and the Colours page in each accent with the
 * background of the same number. */
#define DUMP_SET_ABOUT "1.6", "Limine 12.9.3", "2560x1440x32", "127 MB", UI_ABOUT_MODE_DISK
static const struct {
    const char *name;
    uint8_t page, accent, background, glass, note;
    bool desk_off;
    uint8_t size;
    bool automatic, hidden;
    uint8_t focus, hover;               /* focus: with the ring (0: none) */
} dump_settings[17] = {
    { "settings_home", US_HOME, 0, 0, 1, 0, false, 1, false, false, 0, 0 },
    { "settings_home_key", US_HOME, 3, 2, 2, US_NOTE_LIVE, false, 1, false, true, US_CARD + 1, US_CARD + 3 },
    { "settings_colours", US_COLOURS, 0, 0, 1, 0, false, 1, false, false, 0, 0 },
    { "settings_background", US_BACKGROUND, 0, 0, 1, 0, false, 1, false, false, 0, 0 },
    { "settings_background_key", US_BACKGROUND, 5, 7, 1, US_NOTE_READONLY, false, 1, false, false, US_TILE + 3, US_NAV },
    { "settings_desktop", US_DESKTOP, 0, 0, 1, 0, false, 1, false, false, 0, 0 },
    { "settings_desktop_key", US_DESKTOP, 2, 0, 1, 0, false, 2, true, true, US_AUTO, 0 },
    { "settings_desktop_off", US_DESKTOP, 6, 0, 1, US_NOTE_LIVE, true, 1, false, false, US_NAV + 3, 0 },
    { "settings_about", US_ABOUT, 0, 0, 1, 0, false, 1, false, false, 0, 0 },
    { "settings_about_key", US_ABOUT, 7, 0, 1, 0, false, 1, false, false, US_COPY, US_COPY },
    { "settings_teal", US_COLOURS, 1, 1, 1, 0, false, 1, false, false, US_ACCENT, US_MODE + 1 },
    { "settings_green", US_COLOURS, 2, 2, 2, 0, false, 1, false, false, US_ACCENT + 1, US_MODE },
    { "settings_amber", US_COLOURS, 3, 3, 0, 0, false, 1, false, false, US_GLASS, US_MODE + 1 },
    { "settings_orange", US_COLOURS, 4, 4, 1, 0, false, 1, false, false, US_GLASS + 2, US_MODE },
    { "settings_rose", US_COLOURS, 5, 5, 2, 0, false, 1, false, false, US_MODE, US_MODE + 1 },
    { "settings_purple", US_COLOURS, 6, 6, 0, 0, false, 1, false, false, US_MODE + 1, US_MODE },
    { "settings_slate", US_COLOURS, 7, 7, 1, 0, false, 1, false, false, US_ACCENT + 7, US_MODE + 1 },
};

static int scene_settings(struct surface *s, const struct fbcon_layout *cl, const char *name)
{
    struct desktop_layout l;
    struct ui_fonts f;
    if (!dump_layout(&l, s, cl) || !ui_fonts_for_scale(cl->scale, &f))
        return 1;
    int k = -1;
    for (int i = 0; i < 17; i++)
        if (strcmp(name, dump_settings[i].name) == 0)
            k = i;
    if (k < 0)
        return 2;
    uint32_t sc = cl->scale;
    struct ui_settings u = { .scale = sc, .fonts = f, .note = dump_settings[k].note, .desk_on = !dump_settings[k].desk_off,
                             .icon_size = dump_settings[k].size, .automatic = dump_settings[k].automatic, .align = true,
                             .show = !dump_settings[k].hidden, .about = { DUMP_SET_ABOUT } };
    u.set = (struct settings){ dump_light, dump_settings[k].accent, dump_settings[k].background, dump_settings[k].glass };
    ui_settings_open(&u);
    ui_settings_page(&u, dump_settings[k].page);
    if (dump_settings[k].focus) {
        u.focus = dump_settings[k].focus;
        u.ring = true;
    }
    u.hover = dump_settings[k].hover;
    ui_theme_accent(dump_settings[k].accent);
    struct ui_window w = { .name = UI_SETTINGS_TITLE, .title = UI_SETTINGS_TITLE, .icon = UI_ICON_SETTINGS,
                           .w = ui_px(UI_SETTINGS_W_DP, sc), .h = ui_px(UI_SETTINGS_H_DP, sc), .esc_closes = true,
                           .buttons = UI_WIN_MINIMISE | UI_WIN_MAXIMISE, .resizable = true, .grows = true, .header = true,
                           .fx = true, .paint = ui_settings_paint, .ctx = &u };
    if (w.h > l.bar.y)
        w.h = ui_px(UI_SETTINGS_MIN_H_DP, sc);
    struct ui_wm wm;
    ui_wm_init(&wm, (int32_t)s->width, (int32_t)s->height, l.bar.y, sc, 0);
    if (!ui_wm_open(&wm, &w))
        return 1;
    struct ui_canvas c;
    ui_canvas_init(&c, s);
    dump_window(&c, &w, 0, true, UI_BUTTON_NORMAL, sc, &f);
    printf("SCENE %s: scale %u %%, the page %s, the window at (%d, %d) %dx%d\n", name, sc * 25,
           ui_settings_page_name(u.page), w.r.x, w.r.y, w.r.w, w.r.h);
    return 0;
}

int main(int argc, char **argv)
{
    if (argc != 6) {
        fprintf(stderr, "usage: desktopdump WIDTH HEIGHT BYTES_PER_PIXEL SCENE OUT.ppm\n");
        return 1;
    }
    uint32_t w = (uint32_t)atoi(argv[1]), h = (uint32_t)atoi(argv[2]), bpp = (uint32_t)atoi(argv[3]);
    static const struct font *const fonts[4] = { &font_8x16, &font_10x20, &font_12x24, &font_16x32 };
    struct fbcon_layout cl;
    struct surface s;
    struct ui_canvas c;
    ui_fx_init(&dump_fx, dump_fx_masks, sizeof(dump_fx_masks) / sizeof(dump_fx_masks[0]), dump_fx_scratch,
               sizeof(dump_fx_scratch) / sizeof(dump_fx_scratch[0]));
    ui_fx_use(&dump_fx);                /* 1.6a R1 */
    uint8_t *pix = calloc((size_t)w * h, bpp);
    if (!pix || !surface_init(&s, pix, w, h, w * bpp, bpp) || !fbcon_layout(w, h, fonts, &cl)) {
        fprintf(stderr, "desktopdump: no screen %ux%ux%u\n", w, h, bpp * 8);
        return 1;
    }
    S = cl.scale;
    if (dump_font_load(S))              /* 1.6a R2 */
        return 1;
    ui_canvas_init(&c, &s);
    /* 1.6a S4b: <base>_light draws <base> with the Light palette; not the
     * scenes that draw on this file's own fixed Dark grounds. */
    static char lbase[64];
    static const char *const no_light[] = { "prims", "icons", "widgets", "textsampler", "fileicons", "storageicons",
                                            "list", "grid", "scrollbar", "taskbar" };
    size_t llen = strlen(argv[4]);
    if (llen > 6 && llen < sizeof(lbase) && strcmp(argv[4] + llen - 6, "_light") == 0) {
        memcpy(lbase, argv[4], llen - 6);
        for (size_t k = 0; k < sizeof(no_light) / sizeof(no_light[0]); k++)
            if (strcmp(lbase, no_light[k]) == 0) {
                fprintf(stderr, "desktopdump: no Light scene %s\n", argv[4]);
                return 1;
            }
        argv[4] = lbase;
        dump_light = true;
        ui_theme_set(&ui_palette_light);
    }
    ui_fill(&c, (struct rect){ 0, 0, (int32_t)w, (int32_t)h }, ui_col(UI_C_BG_DEEP));
    int rc = 0;
    /* 1.4 stage 12: <base>_disk and <base>_diskro draw <base> with Disk
     * mode's texts (a pairs file, if asked for, names <base>). */
    static char base[64];
    const char *scene = argv[4];
    size_t len = strlen(scene);
    if (len < sizeof(base)) {
        bool ro = len > 7 && strcmp(scene + len - 7, "_diskro") == 0;
        bool rw = !ro && len > 5 && strcmp(scene + len - 5, "_disk") == 0;
        if (ro || rw) {
            memcpy(base, scene, len - (ro ? 7 : 5));
            base[len - (ro ? 7 : 5)] = 0;
            dump_mode = ro ? UI_ABOUT_MODE_DISKRO : UI_ABOUT_MODE_DISK;
            ui_dialog_set_line2(ro ? UI_DIALOG_LINE2_DISKRO : UI_DIALOG_LINE2_DISK);
            argv[4] = base;
        }
    }
    if (strcmp(argv[4], "prims") == 0) {
        scene_prims(&c, (int32_t)w, (int32_t)h);
    } else if (strcmp(argv[4], "icons") == 0) {
        scene_icons(&c, (int32_t)w);
    } else if (strcmp(argv[4], "widgets") == 0) {
        rc = scene_widgets(&c, (int32_t)w);
    } else if (strcmp(argv[4], "textsampler") == 0) {              /* 1.6a R2 */
        rc = scene_textsampler(&c, (int32_t)w, (int32_t)h);
    } else if (strcmp(argv[4], "background") == 0) {
        rc = scene_background(&s, &cl);
    } else if (strcmp(argv[4], "taskbar") == 0) {
        rc = scene_taskbar(&s, &cl);
    } else if (strcmp(argv[4], "windows") == 0) {
        rc = scene_windows(&s, &cl, UI_BUTTON_NORMAL, false);
    } else if (strcmp(argv[4], "windows_hover") == 0) {
        rc = scene_windows(&s, &cl, UI_BUTTON_HOVER, false);
    } else if (strcmp(argv[4], "windows_pressed") == 0) {
        rc = scene_windows(&s, &cl, UI_BUTTON_PRESSED, false);
    } else if (strcmp(argv[4], "windows_exposed") == 0) {
        rc = scene_windows(&s, &cl, UI_BUTTON_NORMAL, true);
    } else if (strcmp(argv[4], "console") == 0) {                 /* 1.3 stage 4b */
        rc = scene_console(&s, &cl, 0, false);
    } else if (strcmp(argv[4], "console_inactive") == 0) {
        rc = scene_console(&s, &cl, 1, false);
    } else if (strcmp(argv[4], "console_about") == 0) {
        rc = scene_console(&s, &cl, 2, false);
    } else if (strcmp(argv[4], "console_exposed") == 0) {
        rc = scene_console(&s, &cl, 2, true);
    } else if (strcmp(argv[4], "chrome") == 0) {                  /* 1.5 stage 8 */
        rc = scene_chrome(&s, &cl, 0);
    } else if (strcmp(argv[4], "chrome_hover") == 0) {
        rc = scene_chrome(&s, &cl, 1);
    } else if (strcmp(argv[4], "chrome_max") == 0) {
        rc = scene_chrome(&s, &cl, 2);
    } else if (strcmp(argv[4], "taskbuttons") == 0) {
        rc = scene_taskbuttons(&s, &cl);
    } else if (strcmp(argv[4], "taskpins") == 0) {                /* 1.5 stage 15f */
        rc = scene_taskpins(&s, &cl, 0);
    } else if (strcmp(argv[4], "tasktip") == 0) {
        rc = scene_taskpins(&s, &cl, 1);
    } else if (strcmp(argv[4], "taskfocus") == 0) {
        rc = scene_taskpins(&s, &cl, 2);
    } else if (strcmp(argv[4], "taskglass_subtle") == 0) {        /* 1.6a R4-2c */
        rc = scene_taskglass(&s, &cl, 0);
    } else if (strcmp(argv[4], "taskglass_medium") == 0) {
        rc = scene_taskglass(&s, &cl, 1);
    } else if (strcmp(argv[4], "taskglass_strong") == 0) {
        rc = scene_taskglass(&s, &cl, 2);
    } else if (strcmp(argv[4], "textfield") == 0) {               /* 1.5 stage 10 */
        rc = scene_textfield(&c, (int32_t)w, (int32_t)h);
    } else if (strcmp(argv[4], "textfield_sel") == 0) {           /* 1.5 stage 15d */
        rc = scene_textfield_sel(&c, (int32_t)w, (int32_t)h);
    } else if (strcmp(argv[4], "viewer_sel") == 0) {
        rc = scene_viewer_sel(&c);
    } else if (strcmp(argv[4], "console_sel") == 0) {
        dump_sel_a = 85;                /* cells 85 .. 1289: from row 1 into row 16 */
        dump_sel_b = 1290;
        rc = scene_console(&s, &cl, 0, false);
    } else if (strcmp(argv[4], "list") == 0) {
        rc = scene_list(&c);
    } else if (strcmp(argv[4], "grid") == 0) {
        rc = scene_grid(&c);
    } else if (strcmp(argv[4], "scrollbar") == 0) {
        rc = scene_scrollbar(&c, (int32_t)w);
    } else if (strcmp(argv[4], "fileicons") == 0) {               /* 1.5 stage 12 */
        rc = scene_fileicons(&c, (int32_t)w);
    } else if (strcmp(argv[4], "storageicons") == 0) {            /* 1.5 stage 14b */
        rc = scene_storageicons(&c, (int32_t)w);
    } else if (strncmp(argv[4], "panel_", 6) == 0) {              /* 1.5 stage 15e */
        rc = scene_panel(&s, &cl, argv[4]);
    } else if (strncmp(argv[4], "appgrid", 7) == 0 || strncmp(argv[4], "apps_", 5) == 0) {   /* 1.6a R4-3 */
        rc = scene_appgrid(&s, &cl, argv[4]);
        if (rc == 2) {
            fprintf(stderr, "desktopdump: unknown scene %s\n", argv[4]);
            return 1;
        }
    } else if (strncmp(argv[4], "settings_", 9) == 0) {           /* 1.6a S4c */
        rc = scene_settings(&s, &cl, argv[4]);
        if (rc == 2) {
            fprintf(stderr, "desktopdump: unknown scene %s\n", argv[4]);
            return 1;
        }
    } else if (strncmp(argv[4], "rmenu_", 6) == 0) {              /* 1.5 stage 15c */
        rc = scene_rmenus(&s, &cl, argv[4]);
        if (rc == 2) {
            fprintf(stderr, "desktopdump: unknown scene %s\n", argv[4]);
            return 1;
        }
    } else if (strncmp(argv[4], "submenu_", 8) == 0) {            /* 1.6a D2 */
        rc = scene_submenu(&s, &cl, argv[4]);
        if (rc == 2) {
            fprintf(stderr, "desktopdump: unknown scene %s\n", argv[4]);
            return 1;
        }
    } else if (strncmp(argv[4], "desk_", 5) == 0) {               /* 1.5 stage 15b */
        rc = 2;
        for (int k = 0; k < 8; k++)
            if (strcmp(argv[4], desk_names[k]) == 0)
                rc = scene_desk(&c, (int32_t)w, (int32_t)h, k);
        for (int k = 0; k < 3; k++)                               /* 1.6a D2 */
            if (strcmp(argv[4], dsize_names[k]) == 0)
                rc = scene_desk(&c, (int32_t)w, (int32_t)h, -1 - k);
        if (rc == 2) {
            fprintf(stderr, "desktopdump: unknown scene %s\n", argv[4]);
            return 1;
        }
    } else if (strncmp(argv[4], "files", 5) == 0) {                /* 1.5 stage 12; 13: the variants; 14b */
        rc = 2;
        for (int k = 0; k < DUMP_FILES_SCENES; k++)
            if (strcmp(argv[4], files_scene_names[k]) == 0)
                rc = scene_files(&c, k);
        for (int k = 0; k < 8; k++)
            if (strcmp(argv[4], files14_names[k]) == 0)
                rc = scene_files_s14(&c, k);
        if (rc == 2) {
            fprintf(stderr, "desktopdump: unknown scene %s\n", argv[4]);
            return 1;
        }
    } else if (strncmp(argv[4], "mbutton_", 8) == 0 || strncmp(argv[4], "menu_", 5) == 0 ||
               strncmp(argv[4], "dialog", 6) == 0) {          /* 1.3 stage 5 */
        rc = scene_menus(&s, &cl, argv[4]);
        if (rc == 2) {
            fprintf(stderr, "desktopdump: unknown scene %s\n", argv[4]);
            return 1;
        }
    } else {
        fprintf(stderr, "desktopdump: unknown scene %s\n", argv[4]);
        return 1;
    }
    FILE *f = fopen(argv[5], "wb");
    if (!f)
        return 1;
    fprintf(f, "P6\n%u %u\n255\n", w, h);
    for (uint32_t y = 0; y < h; y++)
        for (uint32_t x = 0; x < w; x++) {
            uint32_t v = surface_get(&s, x, y);
            fputc((int)(v >> 16 & 0xFF), f);
            fputc((int)(v >> 8 & 0xFF), f);
            fputc((int)(v & 0xFF), f);
        }
    if (fclose(f) != 0)
        return 1;
    return write_pairs(argv[4]) ? 1 : rc;
}
