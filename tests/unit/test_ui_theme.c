/* Unit tests for kernel/display/ui_theme.c (1.6a stage 4a; docs/plans/
 * 1.6.md, C4 item 1): the run-time colour table.
 *   - The Dark palette equals tokens.h, token by token, every alpha 255;
 *     the palette in use starts equal to it.
 *   - ui_theme_set copies a palette in (colours and alphas); a null one is
 *     refused and changes nothing.
 *   - 1.6a S4b: the Light palette equals tokens_light.h, with section 19's
 *     amounts; setting it changes what the drawing code reads, and back;
 *     on a slate tile Light gives Dark's colours.
 *   - ui_rgb: a colour and the two sentinels come back unchanged; a
 *     reference UI_TOK(t) gives the palette's colour now; a reference to no
 *     token gives UI_COLOUR_UNSET.
 *   - The probe: with a palette of 41 colours (27 before 1.6a R3) that are none of Dark's
 *     (some translucent), a picture drawn by each of the 12 drawing files
 *     that read the table holds probe colours and no Dark colour at all
 *     (so every colour it drew came from the table at the moment it was
 *     drawn); a thirteenth case resolves the fixed lists (the button
 *     styles of ui_widget.c and ui_window.c, the colour icons' colours).
 * Made-up fonts. The modules are included directly, except
 * surface_core.c, wallpaper_core.c and coverage_core.c, linked as separate
 * files (the Makefile). */
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include "tests/unit/unit.h"
#include "kernel/display/tokens.h"
#include "kernel/display/ui_theme.c"
#include "kernel/display/ui_rect.c"
#include "kernel/display/ui_draw.c"
#include "kernel/display/ui_font_aa.c"
#include "kernel/display/ui_fx.c"            /* 1.6a R1: the window's v0.3 frame, the taskbar */
#include "kernel/display/icons.c"
#include "kernel/display/ui_icon.c"
#include "kernel/display/cicons.c"
#include "kernel/display/ui_cicon.c"
#include "kernel/display/ui_about.c"
#include "kernel/display/ui_widget.c"
#include "kernel/display/ui_window.c"
#include "kernel/display/ui_menu.c"
#include "kernel/display/ui_dialog.c"
#include "kernel/display/ui_textfield.c"
#include "kernel/display/ui_textclip.c"
#include "kernel/display/ui_list.c"
#include "kernel/display/ui_files.c"
#include "kernel/display/ui_viewer.c"
#include "kernel/display/ui_deskicons.c"
#include "kernel/display/ui_deskdraw.c"
#include "kernel/display/dock_core.c"       /* 1.6a R4-2c: the floating taskbar */
#include "kernel/display/desktop_core.c"
#include "kernel/files/files_core.c"

#define SW 1024
#define SH 768
#define BG 0x123456u                /* neither a Dark token nor a probe colour */

static uint8_t buf[SH * SW * 4];
static struct surface surf;
static struct ui_canvas cv;
static uint16_t scratch[UI_ABOUT_SCRATCH];

/* tokens.h's 41 defines, in its order, by name (1.6a R3: 27 -> 41, the
 * Dark palette v2's tokens moved to its v0.3 block). */
#define THEME_TOKENS(X) \
    X(BG_DEEP) X(BG_BASE) X(BG_LOW) X(SURFACE) X(SURFACE_BAR) X(SURFACE_ACTIVE) X(ACCENT_GLOW) \
    X(ACCENT_LIGHT) X(ACCENT_DEEP) X(GLOW_HOT) X(DANGER) X(SUCCESS) X(WARNING) \
    X(BORDER_WINDOW) X(BORDER_INACTIVE) X(BORDER_PANEL) X(SURFACE_BAR_EDGE) X(DANGER_PRESSED) \
    X(SURFACE_WINDOW) X(BORDER) X(ACCENT) X(TEXT) X(TEXT_MUTED) X(TEXT_ON_ACCENT) X(ACCENT_HOVER) \
    X(ACCENT_PRESSED) X(SURFACE_HOVER) X(TEXT_MUTED2) X(ACCENT_2) X(TEXT_SELECTED) X(SURFACE_SIDE) \
    X(SWITCH_OFF) X(DISABLED) X(TEXT_ON_DANGER) X(DANGER_TEXT) X(ICON_TINT_FOLDER) \
    X(ICON_TINT_HOME) X(ICON_TINT_TRASH) X(ICON_TINT_PAGE) X(ROW_SEL) X(CELL_SEL)

#define THEME_DEFINE(n) UI_##n,
static const uint32_t theme_defines[] = { THEME_TOKENS(THEME_DEFINE) };
#define THEME_NAME(n) #n,
static const char *const theme_names[] = { THEME_TOKENS(THEME_NAME) };
#define THEME_ID(n) UI_C_##n,
static const int theme_ids[] = { THEME_TOKENS(THEME_ID) };

static struct ui_palette probe;

static void probe_make(void)
{
    for (int i = 0; i < UI_C_COUNT; i++) {
        probe.rgb[i] = 0xC00000u | ((uint32_t)i << 8) | (uint32_t)(0x40 + i);
        probe.alpha[i] = (uint8_t)(i % 3 ? 255 : 128 + i);
    }
}

static uint8_t font_bits[2][256 * 16];
static struct font font_store[2];

static struct ui_fonts fonts4(void)
{
    for (int b = 0; b < 2; b++)
        if (!font_store[b].bits) {
            for (uint32_t k = 0; k < 256u * 16u; k++)
                font_bits[b][k] = (uint8_t)((k * (37u + 6u * b) + (k >> 3)) & (b ? 0xB5u : 0xA5u));
            font_store[b] = (struct font){ 8, 16, 1, font_bits[b] };
        }
    return (struct ui_fonts){ &font_store[0], &font_store[1], 0, 0, 0 };
}

static void setup(void)
{
    surface_init(&surf, buf, SW, SH, SW * 4, 4);
    ui_canvas_init(&cv, &surf);
    ui_fill(&cv, (struct rect){ 0, 0, SW, SH }, BG);
}

/* Over the whole screen: pixels of a Dark token's colour, of a probe colour. */
static void theme_scan(int *dark, int *probed)
{
    *dark = *probed = 0;
    for (uint32_t y = 0; y < SH; y++)
        for (uint32_t x = 0; x < SW; x++) {
            uint32_t p = surface_get(&surf, x, y);
            for (int i = 0; i < UI_C_COUNT; i++) {
                *dark += p == ui_palette_dark.rgb[i];
                *probed += p == probe.rgb[i];
            }
        }
}

/* The picture drawn with the probe palette in use: probe colours, no Dark colour. */
#define PROBE_CHECK(what)                                                    \
    do {                                                                     \
        int dark_, probed_;                                                  \
        theme_scan(&dark_, &probed_);                                        \
        printf("    probe %s: %d probe pixels, %d Dark pixels\n", what, probed_, dark_); \
        CHECK(probed_ > 0);                                                  \
        CHECK_EQ(dark_, 0);                                                  \
    } while (0)

static void probe_begin(void)
{
    setup();
    CHECK(ui_theme_set(&probe));
}

static void probe_end(void)
{
    CHECK(ui_theme_set(&ui_palette_dark));
}

static void test_dark_equals_tokens(void)
{
    CHECK_EQ(sizeof(theme_defines) / sizeof(theme_defines[0]), UI_C_COUNT);
    for (int i = 0; i < UI_C_COUNT; i++) {
        CHECK_EQ(theme_ids[i], i);                  /* the ids follow tokens.h's order */
        if (ui_palette_dark.rgb[theme_ids[i]] != theme_defines[i])
            printf("    Dark %s is %06X, tokens.h %06X\n", theme_names[i], ui_palette_dark.rgb[theme_ids[i]],
                   theme_defines[i]);
        CHECK_EQ(ui_palette_dark.rgb[theme_ids[i]], theme_defines[i]);
        CHECK_EQ(ui_palette_dark.alpha[i], 255);
    }
    CHECK(memcmp(&ui_theme_cur, &ui_palette_dark, sizeof(ui_theme_cur)) == 0);
    CHECK_EQ(ui_col(UI_C_TEXT), UI_TEXT);
    CHECK_EQ(ui_col(UI_C_SURFACE_HOVER), UI_SURFACE_HOVER);
    CHECK_EQ(ui_col_alpha(UI_C_ACCENT), 255);
}

static void test_set(void)
{
    probe_make();
    for (int i = 0; i < UI_C_COUNT; i++)
        for (int j = 0; j < UI_C_COUNT; j++)
            CHECK(probe.rgb[i] != ui_palette_dark.rgb[j]);
    CHECK(ui_theme_set(&probe));
    for (int i = 0; i < UI_C_COUNT; i++) {
        CHECK_EQ(ui_col((enum ui_colour_token)i), probe.rgb[i]);
        CHECK_EQ(ui_col_alpha((enum ui_colour_token)i), probe.alpha[i]);
    }
    CHECK_EQ(ui_col_alpha(UI_C_BG_DEEP), 128);
    /* Null: refused, the probe still in use. */
    CHECK(!ui_theme_set(0));
    CHECK(memcmp(&ui_theme_cur, &probe, sizeof(probe)) == 0);
    CHECK(ui_theme_set(&ui_palette_dark));
    CHECK(memcmp(&ui_theme_cur, &ui_palette_dark, sizeof(ui_theme_cur)) == 0);
}

/* 1.6a S4b: the Light palette equals tokens_light.h, token by token; its
 * amounts and its two other colours are the Design Guide's (section 19);
 * Dark's amounts are the constants the code had before. */
#define THEME_LIGHT(n) UI_LIGHT_##n,
static const uint32_t theme_light_defines[] = { THEME_TOKENS(THEME_LIGHT) };

static void test_light_equals_tokens(void)
{
    CHECK_EQ(sizeof(theme_light_defines) / sizeof(theme_light_defines[0]), UI_C_COUNT);
    for (int i = 0; i < UI_C_COUNT; i++) {
        if (ui_palette_light.rgb[theme_ids[i]] != theme_light_defines[i])
            printf("    Light %s is %06X, tokens_light.h %06X\n", theme_names[i], ui_palette_light.rgb[theme_ids[i]],
                   theme_light_defines[i]);
        CHECK_EQ(ui_palette_light.rgb[theme_ids[i]], theme_light_defines[i]);
        CHECK_EQ(ui_palette_light.alpha[i], 255);
    }
    static const uint16_t dark[UI_X_COUNT] = { 102, 102, 102, 128, 72, 77, 102 };
    static const uint16_t light[UI_X_COUNT] = { 128, 64, 102, 184, 46, 51, 46 };
    for (int i = 0; i < UI_X_COUNT; i++) {
        CHECK_EQ(ui_palette_dark.mix[i], dark[i]);
        CHECK_EQ(ui_palette_light.mix[i], light[i]);
    }
    CHECK_EQ(ui_palette_dark.edge, 0xFFFFFFu);
    CHECK_EQ(ui_palette_dark.label_shadow, 0);
    CHECK(!ui_palette_dark.light);
    CHECK_EQ(ui_palette_light.edge, UI_LIGHT_TEXT);
    CHECK_EQ(ui_palette_light.label_shadow, 0xFFFFFFu);
    CHECK(ui_palette_light.light);
}

/* ui_theme_set copies the whole palette: what the drawing code reads
 * (the macros and functions over the table) follows it both ways. */
static void test_set_light(void)
{
    CHECK(ui_theme_set(&ui_palette_light));
    CHECK(memcmp(&ui_theme_cur, &ui_palette_light, sizeof(ui_theme_cur)) == 0);
    CHECK_EQ(UI_TASK_EDGE_ALPHA, 64);
    CHECK_EQ(DESKTOP_M_EDGE_ALPHA, 128);
    CHECK_EQ(DESKTOP_M_EDGE_RGB, UI_LIGHT_TEXT);
    struct ui_shadow_style sh = ui_shadow_now(&ui_shadow_window);
    CHECK_EQ(sh.alpha, 46);
    CHECK_EQ(sh.blur, ui_shadow_window.blur);
    CHECK_EQ(sh.dy, ui_shadow_window.dy);
    CHECK(ui_theme_set(&ui_palette_dark));
    CHECK(memcmp(&ui_theme_cur, &ui_palette_dark, sizeof(ui_theme_cur)) == 0);
    CHECK_EQ(UI_TASK_EDGE_ALPHA, 102);
    CHECK_EQ(DESKTOP_M_EDGE_ALPHA, 102);
    CHECK_EQ(ui_shadow_now(&ui_shadow_window).alpha, ui_shadow_window.alpha);
    CHECK_EQ(ui_shadow_now(&ui_shadow_taskbar).alpha, ui_shadow_taskbar.alpha);
}

/* On a slate tile a reference gives Dark's colour in Light; with the
 * switch off, or a palette that is not light, nothing changes; a colour
 * and the sentinels are never mapped. */
static void test_on_slate(void)
{
    CHECK(ui_theme_set(&ui_palette_light));
    ui_theme_on_slate(true);
    for (int i = 0; i < UI_C_COUNT; i++)
        CHECK_EQ(ui_rgb(UI_TOK(i)), ui_palette_dark.rgb[i]);
    CHECK_EQ(ui_rgb(UI_LIGHT_TEXT), UI_LIGHT_TEXT);
    CHECK_EQ(ui_rgb(UI_COLOUR_NONE), UI_COLOUR_NONE);
    ui_theme_on_slate(false);
    for (int i = 0; i < UI_C_COUNT; i++)
        CHECK_EQ(ui_rgb(UI_TOK(i)), ui_palette_light.rgb[i]);
    CHECK(ui_theme_set(&probe));
    ui_theme_on_slate(true);
    CHECK_EQ(ui_rgb(UI_TOK(UI_C_ACCENT)), probe.rgb[UI_C_ACCENT]);
    ui_theme_on_slate(false);
    CHECK(ui_theme_set(&ui_palette_dark));
}

/* 1.6a S4c-2: the accents. Blue leaves both palettes as they are; any
 * other changes exactly its seven tokens, each to a colour of its own, for
 * the theme in use; no such accent changes nothing; setting a palette
 * gives Blue again. */
static void test_accents(void)
{
    static const int seven[] = { UI_C_ACCENT, UI_C_ACCENT_HOVER, UI_C_ACCENT_PRESSED, UI_C_SURFACE_HOVER,
                                 UI_C_TEXT_SELECTED, UI_C_ROW_SEL, UI_C_CELL_SEL };
    static const uint32_t own[2][UI_ACCENTS] = {
        { 0x1E90FF, 0x14B8A6, 0x3FB950, 0xF0A020, 0xFF8A4C, 0xFF7A90, 0xB08CFF, 0x94A9C4 },
        { 0x0F62C4, 0x0B6B62, 0x1B6E2E, 0x8A5200, 0xA8430B, 0xB4234A, 0x6B3FC4, 0x44597A },
    };
    for (int light = 0; light < 2; light++) {
        const struct ui_palette *p = light ? &ui_palette_light : &ui_palette_dark;
        CHECK(ui_theme_set(p));
        CHECK(ui_theme_accent(0));
        CHECK(memcmp(&ui_theme_cur, p, sizeof(ui_theme_cur)) == 0);
        for (uint32_t a = 1; a < UI_ACCENTS; a++) {
            CHECK(ui_theme_set(p));
            CHECK(ui_theme_accent(a));
            CHECK_EQ(ui_col(UI_C_ACCENT), own[light][a]);
            CHECK_EQ(ui_theme_accent_rgb(light == 1, a), own[light][a]);
            int changed = 0;
            for (int t = 0; t < UI_C_COUNT; t++)
                changed += ui_theme_cur.rgb[t] != p->rgb[t];
            CHECK_EQ(changed, 7);
            for (int i = 0; i < 7; i++)
                CHECK(ui_theme_cur.rgb[seven[i]] != p->rgb[seven[i]]);
        }
        struct ui_palette was = ui_theme_cur;
        CHECK(!ui_theme_accent(UI_ACCENTS));
        CHECK(memcmp(&ui_theme_cur, &was, sizeof(was)) == 0);
        CHECK_EQ(ui_theme_accent_rgb(light == 1, UI_ACCENTS), own[light][0]);
    }
    CHECK(ui_theme_set(&ui_palette_dark));
    CHECK(memcmp(&ui_theme_cur, &ui_palette_dark, sizeof(ui_theme_cur)) == 0);
}

static void test_rgb(void)
{
    CHECK_EQ(ui_rgb(0x000000u), 0x000000u);
    CHECK_EQ(ui_rgb(UI_TEXT), UI_TEXT);
    CHECK_EQ(ui_rgb(0xFFFFFFu), 0xFFFFFFu);
    CHECK_EQ(ui_rgb(UI_COLOUR_NONE), UI_COLOUR_NONE);
    CHECK_EQ(ui_rgb(UI_COLOUR_UNSET), UI_COLOUR_UNSET);
    CHECK_EQ(ui_rgb(0xFC000000u | UI_C_TEXT), 0xFC000000u | UI_C_TEXT);     /* another tag: unchanged */
    for (int i = 0; i < UI_C_COUNT; i++)
        CHECK_EQ(ui_rgb(UI_TOK(i)), ui_palette_dark.rgb[i]);
    CHECK(ui_theme_set(&probe));
    for (int i = 0; i < UI_C_COUNT; i++)
        CHECK_EQ(ui_rgb(UI_TOK(i)), probe.rgb[i]);
    CHECK_EQ(ui_rgb(UI_TEXT), UI_TEXT);             /* a colour is never mapped */
    CHECK(ui_theme_set(&ui_palette_dark));
    /* A reference to no token (the ids read at run time, so that the range
     * guard itself is what refuses them, not the compiler). */
    volatile uint32_t no_id[3] = { UI_C_COUNT, 0xFF, 0xFFFFFF };
    for (int i = 0; i < 3; i++)
        CHECK_EQ(ui_rgb(UI_TOK(no_id[i])), UI_COLOUR_UNSET);
}

/* ---- The probe, one case per drawing file ---- */

static void test_probe_widget(void)
{
    struct ui_fonts f = fonts4();
    probe_begin();
    struct ui_button b = { (struct rect){ 20, 20, 96, 32 }, "OK", UI_ICON_NONE, 0 };
    CHECK(ui_button_draw(&cv, &b, &ui_style_primary, UI_BUTTON_NORMAL, true, 4, &f));
    b.r.x = 140;
    CHECK(ui_button_draw(&cv, &b, &ui_style_restart, UI_BUTTON_HOVER, false, 4, &f));
    b.r.x = 260;
    CHECK(ui_button_draw(&cv, &b, &ui_style_cancel, UI_BUTTON_PRESSED, true, 4, &f));
    b.r.x = 380;
    CHECK(ui_button_draw(&cv, &b, &ui_style_close, UI_BUTTON_HOVER, false, 4, &f));
    b.r.x = 500;
    CHECK(ui_button_draw(&cv, &b, &ui_style_secondary, UI_BUTTON_NORMAL, false, 4, &f));
    PROBE_CHECK("ui_widget.c");
    probe_end();
}

static void test_probe_window(void)
{
    struct ui_fonts f = fonts4();
    probe_begin();
    struct ui_window w = { .name = "A", .title = "A window", .icon = UI_ICON_ABOUT, .w = 300, .h = 200,
                           .buttons = UI_WIN_MINIMISE | UI_WIN_MAXIMISE };
    w.min_st = UI_BUTTON_HOVER;
    w.max_st = UI_BUTTON_PRESSED;
    ui_window_draw(&cv, &w, (struct rect){ 10, 10, 300, 200 }, true, UI_BUTTON_HOVER, 4, &f);
    ui_window_draw(&cv, &w, (struct rect){ 330, 10, 300, 200 }, false, UI_BUTTON_PRESSED, 4, &f);
    static struct ui_damage dmg;
    static struct ui_wm m;
    ui_damage_init(&dmg, SW, SH);
    ui_wm_init(&m, SW, SH, 728, 4, &dmg);
    ui_wm_set_taskbar(&m, 44, 952);
    struct ui_task_pin pins[1] = { { "Files", "Files", UI_ICON_FOLDER, UI_BUTTON_HOVER, 0 } };
    ui_wm_set_pins(&m, 1, pins);
    struct ui_window b = { .name = "B", .title = "B", .icon = UI_ICON_ABOUT, .w = 300, .h = 200 };
    struct ui_window c = { .name = "C", .title = "C", .icon = UI_ICON_FOLDER, .w = 300, .h = 200 };
    CHECK(ui_wm_open(&m, &c) && ui_wm_open(&m, &b));
    m.kfocus = 1;
    ui_wm_draw_taskbar(&cv, &m, &f);
    m.tip_on = true;
    m.tip_r = (struct rect){ 600, 600, 120, 28 };
    strcpy(m.tip_text, "Tip");
    ui_wm_draw_tip(&cv, &m, &f);
    PROBE_CHECK("ui_window.c");
    probe_end();
}

static void test_probe_menu(void)
{
    struct ui_fonts f = fonts4();
    probe_begin();
    struct ui_menu m;
    /* 1.6a R4-3 (CHANGED): the new placement's arguments; the field (not
     * focused, focused, typed, no match) and All apps selected added. */
    ui_menu_init(&m, UI_MENU_M, 4, ui_menu_place_panel(4, 1024, 728, UI_MPANEL_MEDIUM));
    m.sel = 1;
    m.ring = true;
    CHECK(ui_menu_draw(&cv, &m, &f, scratch, UI_ABOUT_SCRATCH));
    m.sel = (int)m.tiles;                           /* Power... selected: its own carried bar */
    CHECK(ui_menu_draw(&cv, &m, &f, scratch, UI_ABOUT_SCRATCH));
    m.sel = (int)m.tiles + 1;                       /* All apps selected */
    ui_menu_panel_search(&m, "");
    CHECK(ui_menu_draw(&cv, &m, &f, scratch, UI_ABOUT_SCRATCH));
    m.field = true;
    m.sel = -1;
    ui_menu_panel_search(&m, "co");
    CHECK(ui_menu_draw(&cv, &m, &f, scratch, UI_ABOUT_SCRATCH));
    ui_menu_panel_search(&m, "zz");
    CHECK(ui_menu_draw(&cv, &m, &f, scratch, UI_ABOUT_SCRATCH));
    ui_menu_panel_search(&m, 0);
    m.field = false;
    struct ui_menu d;
    ui_menu_init(&d, UI_MENU_DESKTOP, 4, (struct rect){ 700, 100, 264, 278 });     /* 1.6a D2 (CHANGED): was 242 */
    d.sel = 0;
    d.ring = true;
    CHECK(ui_menu_draw(&cv, &d, &f, scratch, UI_ABOUT_SCRATCH));
    ui_menu_init(&d, UI_MENU_SUB_VIEW, 4, (struct rect){ 700, 400, 264, 233 });    /* 1.6a D2: the dot, the check */
    d.ticked = 0x32;
    d.greyed = 0x01;
    CHECK(ui_menu_draw(&cv, &d, &f, scratch, UI_ABOUT_SCRATCH));
    d.ticked = 0x01;                                /* the dot of a greyed row */
    CHECK(ui_menu_draw(&cv, &d, &f, scratch, UI_ABOUT_SCRATCH));
    PROBE_CHECK("ui_menu.c");
    probe_end();
}

static void test_probe_dialog(void)
{
    struct ui_fonts f = fonts4();
    probe_begin();
    static struct ui_dialog dlg;
    ui_dialog_init(&dlg, 4, &f, SW, 728, true);
    ui_dialog_draw(&cv, &dlg);
    PROBE_CHECK("ui_dialog.c");
    probe_end();
}

static void test_probe_about(void)
{
    struct ui_fonts f = fonts4();
    probe_begin();
    static struct ui_about a;
    ui_about_setup(&a, 4, &f, "1.6", "Limine", "1024 x 768", "128 MiB", scratch, UI_ABOUT_SCRATCH);
    int32_t w = 0, h = 0;
    ui_about_size(4, &w, &h);
    ui_about_paint(&cv, (struct rect){ 100, 100, w, h }, &a);
    PROBE_CHECK("ui_about.c");
    probe_end();
}

static void test_probe_deskdraw(void)
{
    struct ui_fonts f = fonts4();
    probe_begin();
    static struct desk_icons di;
    desk_icons_init(&di, (struct rect){ 0, 0, SW, 728 }, 4, 3);
    di.sel[1] = 1;
    di.cursor = 1;
    di.ring = true;
    di.drop = 2;
    static const struct ui_desk_item items[3] = { { "Alpha", UI_ICON_FOLDER, false }, { "Beta", UI_ICON_FOLDER, true },
                                                  { "Gamma", UI_ICON_FOLDER, false } };
    struct ui_desk_view v = { &di, items, false, -1, 0, true, (struct rect){ 400, 300, 120, 80 } };
    ui_desk_draw(&cv, &v, &f);
    static struct ui_desk_dialog dd;
    ui_desk_dialog_init(&dd, 4, &f, SW, 728, "Line one", "Line two", "Delete", true);
    ui_desk_dialog_draw(&cv, &dd);
    PROBE_CHECK("ui_deskdraw.c");
    probe_end();
}

static void test_probe_list(void)
{
    struct ui_fonts f = fonts4();
    probe_begin();
    static struct ui_list_item items[3] = { { "a", "1 KiB", "File", "today", UI_ICON_NONE, true, false },
                                            { "b", 0, 0, 0, UI_ICON_NONE, false, false },
                                            { "c", 0, 0, 0, UI_ICON_NONE, false, false } };
    static struct ui_list l;
    ui_list_init(&l, UI_LIST_DETAILS, items, 3, ui_files_panel_labels, (struct rect){ 10, 10, 500, 300 }, 4);
    l.ring = true;
    l.drop = 2;
    ui_list_draw(&cv, &l, &f);
    static struct ui_list g;
    ui_list_init(&g, UI_LIST_GRID, items, 3, ui_files_panel_labels, (struct rect){ 520, 10, 480, 300 }, 4);
    g.ring = true;
    ui_list_draw(&cv, &g, &f);
    /* The scrollbar's thumb, at rest and hovered (lines past one page). */
    ui_scrollbar_draw(&cv, (struct rect){ 10, 320, 16, 300 }, 100, 10, 0, UI_SB_NORMAL, 4);
    ui_scrollbar_draw(&cv, (struct rect){ 40, 320, 16, 300 }, 100, 10, 50, UI_SB_HOVER, 4);
    PROBE_CHECK("ui_list.c");
    probe_end();
}

static void test_probe_textfield(void)
{
    struct ui_fonts f = fonts4();
    probe_begin();
    static struct ui_textfield t;
    ui_textfield_set(&t, "hello");
    ui_textfield_select_all(&t);
    ui_textfield_draw(&cv, &t, (struct rect){ 10, 10, 200, 26 }, 4, &f, true);
    ui_textfield_set(&t, "caret");
    ui_textfield_draw(&cv, &t, (struct rect){ 10, 50, 200, 26 }, 4, &f, true);
    ui_textfield_draw(&cv, &t, (struct rect){ 10, 90, 200, 26 }, 4, &f, false);
    PROBE_CHECK("ui_textfield.c");
    probe_end();
}

static void test_probe_viewer(void)
{
    struct ui_fonts f = fonts4();
    probe_begin();
    static const uint8_t text[] = "abc def\nsecond line\n";
    struct ui_viewer v = { text, sizeof(text) - 1, true, 0, UI_SB_NORMAL, true, 1, 9 };
    ui_viewer_draw(&cv, &v, (struct rect){ 10, 10, 600, 400 }, 4, &f);
    PROBE_CHECK("ui_viewer.c");
    probe_end();
}

static void test_probe_files(void)
{
    struct ui_fonts f = fonts4();
    probe_begin();
    static struct ui_files_view v;
    static struct files_pathbar pb;
    static struct ui_list list;
    static struct ui_list_item items[3] = { { "x", 0, 0, 0, UI_ICON_NONE, true, false },
                                            { "y", 0, 0, 0, UI_ICON_NONE, false, false },
                                            { "z", 0, 0, 0, UI_ICON_NONE, false, false } };
    memset(&v, 0, sizeof(v));
    struct ui_files_layout l;
    v.mode = UI_FILES_LIST;
    v.bar = UI_FILES_BAR_LIVE;
    ui_files_layout((struct rect){ 0, 0, 720, 480 }, 4, f.regular, &v, &l);
    files_pathbar(FILES_VIEW_FOLDER, "/home/user", 10, 16, &pb);
    ui_list_init(&list, UI_LIST_DETAILS, items, 3, ui_files_panel_labels, l.content, 4);
    for (int k = 0; k < UF_BUTTONS; k++)
        v.enabled[k] = true;
    v.enabled[UF_BACK] = false;
    v.chosen[UF_LIST] = true;
    v.chosen[UF_HIDDEN] = true;
    v.hover = UF_NEWFILE;
    v.pressed = UF_OPEN;
    v.place = 0;
    v.pb = &pb;
    v.list = &list;
    v.status = "3 items";
    v.status_error = true;
    v.tip = UF_UP;
    v.band_on = true;
    v.band = (struct rect){ 300, 200, 100, 60 };
    v.card_sel = v.card_hover = -1;
    ui_files_draw(&cv, (struct rect){ 0, 0, 720, 480 }, 4, &f, &v);
    ui_files_badge_draw(&cv, ui_files_badge_rect(800, 600, 4, f.regular, "x"), 4, f.regular, UI_ICON_FOLDER, "x");
    PROBE_CHECK("ui_files.c");
    probe_end();
}

static void test_probe_desktop_core(void)
{
    struct ui_fonts f = fonts4();
    probe_begin();
    struct desktop_layout l;
    CHECK(desktop_layout(&l, SW, SH, 4, f.regular));
    desktop_draw_taskbar(&surf, &l, (struct rect){ 0, 0, SW, SH }, "12:34");
    desktop_draw_taskbar_m(&surf, &l, (struct rect){ 0, 0, SW, SH }, "12:34", UI_M_OPEN);
    PROBE_CHECK("desktop_core.c");
    probe_end();
}

static void test_probe_cicon(void)
{
    probe_begin();
    for (int i = UI_CICON_FIRST; i < UI_CICON_END; i++)
        CHECK(ui_cicon_draw(&cv, i, 10 + ((i - UI_CICON_FIRST) % 16) * 60, 10 + ((i - UI_CICON_FIRST) / 16) * 60, 48));
    PROBE_CHECK("ui_cicon.c");
    probe_end();
}

/* The fixed lists hold references: with the probe in use they give its colours. */
static void test_probe_lists(void)
{
    probe_begin();
    static const struct ui_button_style *const styles[] = {
        &ui_style_close, &ui_style_secondary, &ui_style_primary, &ui_style_key, &ui_style_key_equals,
        &ui_style_cancel, &ui_style_restart, &window_close, &win_titlebtn,
    };
    int refs = 0;
    for (size_t k = 0; k < sizeof(styles) / sizeof(styles[0]); k++)
        for (int st = 0; st < UI_BUTTON_STATES; st++)
            for (int fg = 0; fg < 2; fg++) {
                uint32_t v = fg ? styles[k]->fg[st] : styles[k]->fill[st];
                if (v == UI_COLOUR_NONE || v == UI_COLOUR_UNSET)
                    continue;
                CHECK_EQ(v & 0xFF000000u, UI_TOK_TAG);  /* a reference, never a colour */
                refs++;
            }
    CHECK_EQ(refs, 39);
    CHECK_EQ(ui_rgb(ui_style_close.fill[UI_BUTTON_HOVER]), probe.rgb[UI_C_DANGER]);
    CHECK_EQ(ui_rgb(ui_style_restart.fill[UI_BUTTON_PRESSED]), probe.rgb[UI_C_ACCENT_PRESSED]);
    CHECK_EQ(ui_rgb(ui_style_primary.fg[UI_BUTTON_NORMAL]), probe.rgb[UI_C_TEXT_ON_ACCENT]);
    CHECK_EQ(ui_rgb(window_close.fill[UI_BUTTON_PRESSED]), probe.rgb[UI_C_DANGER_PRESSED]);
    CHECK_EQ(ui_rgb(win_titlebtn.fill[UI_BUTTON_HOVER]), probe.rgb[UI_C_SURFACE_HOVER]);
    for (int c = 0; c < CI_COLOURS; c++)
        CHECK_EQ(cicon_colours[c] & 0xFF000000u, UI_TOK_TAG);
    CHECK_EQ(ui_rgb(cicon_colours[CI_WARNING]), probe.rgb[UI_C_WARNING]);
    CHECK_EQ(ui_rgb(cicon_colours[CI_BG_DEEP]), probe.rgb[UI_C_BG_DEEP]);
    probe_end();
    /* In Dark, every list gives today's colours. */
    CHECK_EQ(ui_rgb(window_close.fill[UI_BUTTON_HOVER]), UI_DANGER);
    CHECK_EQ(ui_rgb(win_titlebtn.fill[UI_BUTTON_PRESSED]), UI_ACCENT_PRESSED);
    CHECK_EQ(ui_rgb(ui_style_cancel.fill[UI_BUTTON_HOVER]), UI_SURFACE_HOVER);
    CHECK_EQ(ui_rgb(ui_style_restart.fg[UI_BUTTON_PRESSED]), UI_TEXT);
    CHECK_EQ(ui_rgb(cicon_colours[CI_ACCENT]), UI_ACCENT);
    CHECK_EQ(ui_rgb(cicon_colours[CI_TEXT_ON_ACCENT]), UI_TEXT_ON_ACCENT);
}

int main(void)
{
    printf("test_ui_theme\n");
    RUN(test_dark_equals_tokens);
    RUN(test_set);
    RUN(test_light_equals_tokens);
    RUN(test_set_light);
    RUN(test_on_slate);
    RUN(test_accents);
    RUN(test_rgb);
    RUN(test_probe_widget);
    RUN(test_probe_window);
    RUN(test_probe_menu);
    RUN(test_probe_dialog);
    RUN(test_probe_about);
    RUN(test_probe_deskdraw);
    RUN(test_probe_list);
    RUN(test_probe_textfield);
    RUN(test_probe_viewer);
    RUN(test_probe_files);
    RUN(test_probe_desktop_core);
    RUN(test_probe_cicon);
    RUN(test_probe_lists);
    return unit_report("test_ui_theme");
}
