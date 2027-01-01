/* Unit tests: the contrast of every pair R4 draws over the frosted copy
 * (1.6a R4-2c; docs/plans/1.6.md, C7.3 and R-11 to R-13).
 *
 * The real Glow wallpaper (wallpaper_core.c, with the faint logo as
 * desktop_draw_background paints it) is frosted by the real builder
 * (ui_frost.c); its brightest and darkest pixels (WCAG luminance) are
 * taken over the whole screen (the windows) and over the taskbar's band
 * (14 to 72 dp above the bottom). For each glass strength (Subtle,
 * Medium, Strong) and each of the two pixels, the surfaces are mixed as
 * the kernel mixes them (ui_mix, the real tokens):
 *   - the taskbar: ui_mix(pixel, surface.bar, glass);
 *   - a window and its sidebar: ui_mix(pixel, surface.window or
 *     surface.side, glass);
 * and every pair is checked against its rule: text 4.5:1 (text, muted,
 * muted 2, danger.text, the clock's time and its muted date), controls
 * and icons 3:1 (the tile edges white at UI_TASK_EDGE_ALPHA over each
 * tile at rest and pressed, the M's edge at rest and open, the open dot
 * at full and half strength, the accent, the white icon on the tiles).
 *
 * The range of the taskbar's tile edges is pinned too: at 1024x768 over
 * all three strengths 4.15-7.51, over Medium alone 4.23-7.36 (rounded to
 * two places). The plan's C7.3 row (4.21-8.21 and 4.26-8.06) came from
 * the pre-code script, which mixed the taskbar from surface.side
 * (#0D1626) over the whole screen's brightest pixel, with a pressed tile
 * mixed toward white; the kernel mixes the taskbar from surface.bar
 * (#081123) over the band's, and a pressed tile toward black (the owner,
 * 26 Dec 2026). Every rule is still met (the row's correction is for the
 * owner, R4's report).
 *
 * WCAG 2's formula: each channel c/255, linear c/12.92 up to 0.04045,
 * else ((c + 0.055) / 1.055)^2.4; L = 0.2126 R + 0.7152 G + 0.0722 B;
 * the ratio (L1 + 0.05) / (L2 + 0.05), L1 the lighter. The unit build has
 * no libm: x^2.4 = x^2 (x^2)^(1/5), the fifth root by Newton's method.
 *
 * 1.6a S4c (R-25): the desktop's box-selection band on the bare wallpaper:
 * the real band (ui_desk_draw) over the real background
 * (desktop_draw_background); its colour, read from the picture, against
 * every pixel above the taskbar: 3:1 in both themes.
 *
 * The toolkit's modules are included directly; surface_core.c,
 * wallpaper_core.c and coverage_core.c are linked (the Makefile's
 * test_ui_% rule).
 */
#include <stdint.h>
#include <stdio.h>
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
#include "kernel/display/ui_font.c"
#include "kernel/display/ui_frost.c"
#include "kernel/display/ui_about.c"        /* 1.6a S4c: ui_deskdraw.c's (the band on the bare wallpaper) */
#include "kernel/display/ui_textclip.c"
#include "kernel/display/ui_textfield.c"
#include "kernel/display/ui_list.c"
#include "kernel/display/ui_deskicons.c"
#include "kernel/display/ui_deskdraw.c"
#include "kernel/display/dock_core.c"
#include "kernel/display/desktop_core.c"    /* the M's edge (DESKTOP_M_EDGE_*); 1.6a S4c: the background */
#include "kernel/display/ui_appgrid.h"      /* the App grid's dim (UI_AGRID_DIM) */

/* ui_font.c's bitmap fonts, stand-ins (never drawn here). */
static const uint8_t tcn_font_bits[1];
const struct font font_8x16 = { 8, 16, 1, tcn_font_bits }, font_8x16_bold = { 8, 16, 1, tcn_font_bits };
const struct font font_10x20 = { 10, 20, 2, tcn_font_bits }, font_10x20_bold = { 10, 20, 2, tcn_font_bits };
const struct font font_12x24 = { 12, 24, 2, tcn_font_bits }, font_12x24_bold = { 12, 24, 2, tcn_font_bits };
const struct font font_16x32 = { 16, 32, 2, tcn_font_bits }, font_16x32_bold = { 16, 32, 2, tcn_font_bits };

#define TCN_WHITE 0xFFFFFFu
#define TCN_TEXT 4.5                    /* WCAG AA, normal text */
#define TCN_CONTROL 3.0                 /* WCAG 1.4.11: controls and icons */

static double tcn_lin[256];             /* each channel byte, linear */

/* a^(1/5) for a in (0, 1], Newton's method from 1 (the root is in (0, 1]
 * and the iteration falls monotonically to it from above). */
static double tcn_root5(double a)
{
    double y = 1.0;
    for (int i = 0; i < 200; i++) {
        double y4 = y * y * y * y;
        double n = y - (y4 * y - a) / (5.0 * y4);
        if (n >= y)
            break;
        y = n;
    }
    return y;
}

static void tcn_init(void)
{
    for (int c = 0; c < 256; c++) {
        double v = c / 255.0;
        if (v <= 0.04045) {
            tcn_lin[c] = v / 12.92;
        } else {
            double x = (v + 0.055) / 1.055;
            tcn_lin[c] = x * x * tcn_root5(x * x);  /* x^2.4 */
        }
    }
}

static double tcn_lum(uint32_t rgb)
{
    return 0.2126 * tcn_lin[rgb >> 16 & 0xFF] + 0.7152 * tcn_lin[rgb >> 8 & 0xFF] + 0.0722 * tcn_lin[rgb & 0xFF];
}

static double tcn_ratio(uint32_t a, uint32_t b)
{
    double la = tcn_lum(a), lb = tcn_lum(b);
    return la > lb ? (la + 0.05) / (lb + 0.05) : (lb + 0.05) / (la + 0.05);
}

/* r rounded to two places, x 100 (the tables' figures). */
static int tcn_r2(double r)
{
    return (int)(r * 100.0 + 0.5);
}

/* The formula against known values: white on black 21; #767676 on white
 * 4.54 (the lightest grey passing 4.5), #777777 4.48; the fifth root and
 * the 2.4 power at a few points. */
static void test_formula(void)
{
    CHECK(tcn_r2(tcn_ratio(TCN_WHITE, 0)) == 2100);
    CHECK(tcn_ratio(TCN_WHITE, 0) > 20.999 && tcn_ratio(TCN_WHITE, 0) < 21.001);
    CHECK_EQ(tcn_r2(tcn_ratio(0x767676u, TCN_WHITE)), 454);
    CHECK_EQ(tcn_r2(tcn_ratio(0x777777u, TCN_WHITE)), 448);
    CHECK(tcn_ratio(0x767676u, TCN_WHITE) >= TCN_TEXT && tcn_ratio(0x777777u, TCN_WHITE) < TCN_TEXT);
    double r = tcn_root5(0.03125);      /* 2^-5 */
    CHECK(r > 0.4999999 && r < 0.5000001);
    CHECK(tcn_root5(1.0) == 1.0);
    CHECK(tcn_lin[255] > 0.9999999 && tcn_lin[255] < 1.0000001 && tcn_lin[0] == 0.0);
    CHECK(tcn_lin[128] > 0.21586 && tcn_lin[128] < 0.21587);    /* 0.2158605 */
    CHECK(tcn_ratio(0x123456u, 0x654321u) == tcn_ratio(0x654321u, 0x123456u));
}

/* The frosted Glow at w x h, scale step s: its brightest and darkest
 * pixels over the whole screen and over the taskbar's band. */
struct tcn_ext {
    uint32_t hi, lo;                    /* the whole screen */
    uint32_t bar_hi, bar_lo;            /* the taskbar's band */
};

static bool tcn_frost_ext(uint32_t w, uint32_t h, uint32_t s, struct tcn_ext *e)
{
    uint8_t *pix = malloc((size_t)w * h * 4);
    struct surface wall;
    if (!pix || !surface_init(&wall, pix, w, h, w * 4, 4)) {
        free(pix);
        return false;
    }
    struct wallpaper wp;
    struct rect all = { 0, 0, (int32_t)w, (int32_t)h };
    int64_t lox, loy, ls;
    wallpaper_setup_glow(&wp, w, h, s);
    wp.light_theme = ui_theme_cur.light;    /* 1.6a S4b: as desk_theme_colours sets it */
    wallpaper_render(&wall, &wp, all);
    wp_glow_logo_place(w, h, &lox, &loy, &ls);
    wp_logo_paint_smooth(&wall, all, lox, loy, ls, WP_GLOW_LOGO_OPACITY);      /* 1.6a S4c: in both themes */
    uint32_t cell = (uint32_t)ui_px(UI_FROST_CELL_DP, s);
    uint64_t bytes = ui_frost_bytes(w, h, cell);
    void *mem = bytes ? malloc((size_t)bytes) : 0;
    struct ui_frost f;
    bool ok = mem && ui_frost_build(&f, mem, bytes, &wall, cell);
    if (ok) {
        struct ui_backdrop bd;
        ui_frost_backdrop(&bd, &f);
        int32_t b0 = (int32_t)h - ui_px(72, s), b1 = (int32_t)h - ui_px(14, s);
        double hi = -1, lo = 2, bhi = -1, blo = 2;
        for (int32_t y = 0; y < (int32_t)h; y++) {
            const uint8_t *row = bd.row(&bd, y, 0, (int32_t)w);
            for (uint32_t x = 0; x < w; x++) {
                const uint8_t *p = row + x * bd.bpp;
                uint32_t rgb = (uint32_t)p[2] << 16 | (uint32_t)p[1] << 8 | p[0];
                double L = tcn_lum(rgb);
                if (L > hi) {
                    hi = L;
                    e->hi = rgb;
                }
                if (L < lo) {
                    lo = L;
                    e->lo = rgb;
                }
                if (y >= b0 && y < b1) {
                    if (L > bhi) {
                        bhi = L;
                        e->bar_hi = rgb;
                    }
                    if (L < blo) {
                        blo = L;
                        e->bar_lo = rgb;
                    }
                }
            }
        }
    }
    free(mem);
    free(pix);
    return ok;
}

static const int64_t tcn_glass[3] = { UI_GLASS_SUBTLE, UI_GLASS_MEDIUM, UI_GLASS_STRONG };
static const char *const tcn_glass_name[3] = { "Subtle", "Medium", "Strong" };
static const uint32_t tcn_tiles[4] = { UI_TILE_FILES, UI_TILE_CONSOLE, UI_TILE_ABOUT, UI_TILE_PIN };
static const char *const tcn_tile_name[4] = { "Files", "Console", "About", "pin" };

static int tcn_fails;                   /* pairs under their rule, for the table */

/* One pair: its worse ratio over the two pixels' surfaces, checked
 * against its rule. */
static double tcn_pair(const char *what, double r0, double r1, double rule)
{
    double r = r0 < r1 ? r0 : r1;
    if (r < rule) {
        printf("  FAIL %s: %.2f < %.1f\n", what, r, rule);
        tcn_fails++;
    }
    CHECK(r >= rule);
    return r;
}

/* The taskbar at strength g over the band's two pixels (lo, hi): every
 * pair; the tile edges' worst and best (x 100) go to emin and emax. */
static void tcn_taskbar(int gi, uint32_t lo, uint32_t hi, int *emin, int *emax)
{
    int64_t g = tcn_glass[gi];
    uint32_t bar[2] = { ui_mix(lo, ui_col(UI_C_SURFACE_BAR), g), ui_mix(hi, ui_col(UI_C_SURFACE_BAR), g) };
    char what[96];
    double rt = tcn_pair("time on the taskbar", tcn_ratio(ui_col(UI_C_TEXT), bar[0]),
                         tcn_ratio(ui_col(UI_C_TEXT), bar[1]), TCN_TEXT);
    double rd = tcn_pair("date on the taskbar", tcn_ratio(ui_col(UI_C_TEXT_MUTED), bar[0]),
                         tcn_ratio(ui_col(UI_C_TEXT_MUTED), bar[1]), TCN_TEXT);
    printf("  %s taskbar: time %.2f, date %.2f, edges", tcn_glass_name[gi], rt, rd);
    for (int t = 0; t < 4; t++) {
        uint32_t rest = ui_mix(tcn_tiles[t], ui_theme_cur.edge, UI_TASK_EDGE_ALPHA);
        uint32_t pressed = ui_mix(ui_mix(tcn_tiles[t], UI_TASK_PRESS_RGB, UI_TASK_PRESS_MIX), ui_theme_cur.edge,
                                  UI_TASK_EDGE_ALPHA);
        snprintf(what, sizeof(what), "%s %s edge at rest", tcn_glass_name[gi], tcn_tile_name[t]);
        double a = tcn_pair(what, tcn_ratio(rest, bar[0]), tcn_ratio(rest, bar[1]), TCN_CONTROL);
        snprintf(what, sizeof(what), "%s %s edge pressed", tcn_glass_name[gi], tcn_tile_name[t]);
        double b = tcn_pair(what, tcn_ratio(pressed, bar[0]), tcn_ratio(pressed, bar[1]), TCN_CONTROL);
        printf(" %s %.2f/%.2f", tcn_tile_name[t], a, b);
        /* The plan's range is of the tables' cells (each the worse of the
         * two pixels): its bottom the lowest cell, its top the highest. */
        int worst = tcn_r2(a < b ? a : b);
        if (worst < *emin)
            *emin = worst;
        int hiw = tcn_r2(a > b ? a : b);
        if (hiw > *emax)
            *emax = hiw;
    }
    uint32_t dc = ui_col(UI_C_ACCENT_2);    /* the open dot (ui_window.c reads it from the table) */
    double dot = tcn_pair("open dot", tcn_ratio(dc, bar[0]), tcn_ratio(dc, bar[1]), TCN_CONTROL);
    int64_t da = ui_mixv(UI_X_DOT_MIN);     /* 1.6a S4b: 128 in Dark, 184 in Light */
    double half = tcn_pair("a minimised window's dot", tcn_ratio(ui_mix(bar[0], dc, da), bar[0]),
                           tcn_ratio(ui_mix(bar[1], dc, da), bar[1]), TCN_CONTROL);
    double mr = tcn_pair("M edge at rest", tcn_ratio(ui_mix(bar[0], DESKTOP_M_EDGE_RGB, DESKTOP_M_EDGE_ALPHA), bar[0]),
                         tcn_ratio(ui_mix(bar[1], DESKTOP_M_EDGE_RGB, DESKTOP_M_EDGE_ALPHA), bar[1]), TCN_CONTROL);
    uint32_t mo = ui_mix(ui_col(UI_C_SURFACE_ACTIVE), DESKTOP_M_EDGE_RGB, DESKTOP_M_EDGE_ALPHA);
    double mopen = tcn_pair("M edge open", tcn_ratio(mo, bar[0]), tcn_ratio(mo, bar[1]), TCN_CONTROL);
    printf(", dot %.2f / %.2f, M edge %.2f / %.2f\n", dot, half, mr, mopen);
}

/* A window and its sidebar at strength g over the screen's two pixels. */
static void tcn_window(int gi, uint32_t lo, uint32_t hi)
{
    int64_t g = tcn_glass[gi];
    static const int surf[2] = { UI_C_SURFACE_WINDOW, UI_C_SURFACE_SIDE };
    static const char *const sname[2] = { "window", "sidebar" };
    static const int text[4] = { UI_C_TEXT, UI_C_TEXT_MUTED, UI_C_TEXT_MUTED2, UI_C_DANGER_TEXT };
    static const char *const tname[4] = { "text", "muted", "muted2", "danger.text" };
    char what[96];
    for (int si = 0; si < 2; si++) {
        uint32_t b0 = ui_mix(lo, ui_col(surf[si]), g), b1 = ui_mix(hi, ui_col(surf[si]), g);
        printf("  %s %s:", tcn_glass_name[gi], sname[si]);
        for (int t = 0; t < 4; t++) {
            snprintf(what, sizeof(what), "%s %s on the %s", tcn_glass_name[gi], tname[t], sname[si]);
            double r = tcn_pair(what, tcn_ratio(ui_col(text[t]), b0), tcn_ratio(ui_col(text[t]), b1), TCN_TEXT);
            printf(" %s %.2f", tname[t], r);
        }
        snprintf(what, sizeof(what), "%s accent on the %s", tcn_glass_name[gi], sname[si]);
        double a = tcn_pair(what, tcn_ratio(ui_col(UI_C_ACCENT), b0), tcn_ratio(ui_col(UI_C_ACCENT), b1), TCN_CONTROL);
        printf(" accent %.2f\n", a);
    }
}

/* The white icon on each tile (UI_TILE_ICON; on an app's tile a colour
 * icon is its white silhouette), at rest and pressed; and the four item
 * tints a slate pin keeps (the owner's rule: every icon >= 3:1), at rest
 * and pressed. Pressed mixes toward black (the owner, 26 Dec 2026): toward
 * white the folder's tint fell to 2.80 and the Trash's to 2.56. */
static void test_tile_icons(void)
{
    for (int t = 0; t < 4; t++) {
        uint32_t pressed = ui_mix(tcn_tiles[t], UI_TASK_PRESS_RGB, UI_TASK_PRESS_MIX);
        double a = tcn_ratio(UI_TILE_ICON, tcn_tiles[t]), b = tcn_ratio(UI_TILE_ICON, pressed);
        printf("  white icon on %s: %.2f / pressed %.2f\n", tcn_tile_name[t], a, b);
        CHECK(a >= TCN_CONTROL && b >= TCN_CONTROL);
    }
    static const int tint[4] = { UI_C_ICON_TINT_FOLDER, UI_C_ICON_TINT_HOME, UI_C_ICON_TINT_TRASH,
                                 UI_C_ICON_TINT_PAGE };
    static const char *const tint_name[4] = { "folder", "home", "trash", "page" };
    uint32_t slate_p = ui_mix(UI_TILE_PIN, UI_TASK_PRESS_RGB, UI_TASK_PRESS_MIX);
    for (int t = 0; t < 4; t++) {
        double a = tcn_ratio(ui_col(tint[t]), UI_TILE_PIN), b = tcn_ratio(ui_col(tint[t]), slate_p);
        printf("  %s tint on a slate pin: %.2f / pressed %.2f\n", tint_name[t], a, b);
        CHECK(a >= TCN_CONTROL && b >= TCN_CONTROL);
    }
    /* The figures of the Design Guide's section 12 rows: white on Files
     * 4.85 / 5.93, Console 10.35 / 11.68, About 14.48 / 15.46; the Trash's
     * tint, the lowest, 3.67 / 4.14. */
    CHECK_EQ(tcn_r2(tcn_ratio(UI_TILE_ICON, UI_TILE_FILES)), 485);
    CHECK_EQ(tcn_r2(tcn_ratio(UI_TILE_ICON, UI_TILE_CONSOLE)), 1035);
    CHECK_EQ(tcn_r2(tcn_ratio(UI_TILE_ICON, UI_TILE_ABOUT)), 1448);
    CHECK_EQ(tcn_r2(tcn_ratio(UI_TILE_ICON, ui_mix(UI_TILE_FILES, UI_TASK_PRESS_RGB, UI_TASK_PRESS_MIX))), 593);
    CHECK_EQ(tcn_r2(tcn_ratio(ui_col(UI_C_ICON_TINT_TRASH), slate_p)), 414);
    CHECK_EQ(UI_TILE_ICON, 0xFFFFFFu);
}

/* Every pair at every strength over the frosted Glow at w x h. */
static void tcn_mode(uint32_t w, uint32_t h, uint32_t s, bool table)
{
    struct tcn_ext e;
    CHECK(tcn_frost_ext(w, h, s, &e));
    printf("  %ux%u: the frosted copy #%06X..#%06X, the taskbar's band #%06X..#%06X\n", w, h, e.lo, e.hi, e.bar_lo,
           e.bar_hi);
    CHECK(tcn_lum(e.hi) > tcn_lum(e.lo) && tcn_lum(e.bar_hi) > tcn_lum(e.bar_lo));
    CHECK(tcn_lum(e.bar_hi) <= tcn_lum(e.hi) && tcn_lum(e.bar_lo) >= tcn_lum(e.lo));
    int amin = 100000, amax = 0, mmin = 100000, mmax = 0;
    for (int gi = 0; gi < 3; gi++) {
        int emin = 100000, emax = 0;
        tcn_taskbar(gi, e.bar_lo, e.bar_hi, &emin, &emax);
        tcn_window(gi, e.lo, e.hi);
        if (emin < amin)
            amin = emin;
        if (emax > amax)
            amax = emax;
        if (tcn_glass[gi] == UI_GLASS_MEDIUM) {
            mmin = emin;
            mmax = emax;
        }
    }
    printf("  %ux%u: the taskbar's tile edges %d.%02d-%d.%02d, Medium alone %d.%02d-%d.%02d\n", w, h, amin / 100,
           amin % 100, amax / 100, amax % 100, mmin / 100, mmin % 100, mmax / 100, mmax % 100);
    if (table) {                        /* the range at 1024x768 (above) */
        CHECK_EQ(amin, 415);
        CHECK_EQ(amax, 751);
        CHECK_EQ(mmin, 423);
        CHECK_EQ(mmax, 736);
    }
}

static void test_frost_1024(void)
{
    tcn_mode(1024, 768, 4, true);
}

static void test_frost_800(void)
{
    tcn_mode(800, 600, 4, false);
}

/* 1.6a R4-3: the App grid's backdrop (ui_appgrid.c) is every frosted
 * pixel mixed toward bg.deep at UI_AGRID_DIM (0.55), the same at every
 * glass strength; over the darker and lighter extremes: its labels (text),
 * text.muted and text.muted2 4.5:1; the accent (the ring, the focused
 * field's edge), the field's text.muted2 edge and every tile's white edge
 * at rest and pressed 3:1. The search field's fill is surface.side, opaque:
 * its placeholder (text.muted2) 4.5:1 on it, its edges 3:1 against it, and
 * on the M panel (surface.window at each glass) its edges 3:1 outside too.
 * The figures at 1024x768: text 10.97, muted 5.44, muted2 4.60, accent
 * 4.01, About's edge 3.16 / 3.04 (pinned below). */
static void tcn_appgrid(uint32_t w, uint32_t h, bool table)
{
    struct tcn_ext e;
    CHECK(tcn_frost_ext(w, h, 4, &e));
    uint32_t deep = ui_col(UI_C_BG_DEEP);
    uint32_t d[2] = { ui_mix(e.lo, deep, UI_AGRID_DIM), ui_mix(e.hi, deep, UI_AGRID_DIM) };
    static const int text[3] = { UI_C_TEXT, UI_C_TEXT_MUTED, UI_C_TEXT_MUTED2 };
    static const char *const tname[3] = { "text", "muted", "muted2" };
    double rt[3];
    char what[96];
    printf("  %ux%u App grid: dim #%06X..#%06X:", w, h, d[0], d[1]);
    for (int t = 0; t < 3; t++) {
        snprintf(what, sizeof(what), "App grid %s on the dim", tname[t]);
        rt[t] = tcn_pair(what, tcn_ratio(ui_col(text[t]), d[0]), tcn_ratio(ui_col(text[t]), d[1]), TCN_TEXT);
        printf(" %s %.2f", tname[t], rt[t]);
    }
    double ra = tcn_pair("App grid accent on the dim", tcn_ratio(ui_col(UI_C_ACCENT), d[0]),
                         tcn_ratio(ui_col(UI_C_ACCENT), d[1]), TCN_CONTROL);
    double rf = tcn_pair("App grid field edge (muted2) on the dim", tcn_ratio(ui_col(UI_C_TEXT_MUTED2), d[0]),
                         tcn_ratio(ui_col(UI_C_TEXT_MUTED2), d[1]), TCN_CONTROL);
    printf(" accent %.2f, field edge %.2f, edges", ra, rf);
    double about_r = 0, about_p = 0;
    for (int t = 0; t < 4; t++) {
        uint32_t rest = ui_mix(tcn_tiles[t], ui_theme_cur.edge, UI_TASK_EDGE_ALPHA);
        uint32_t pressed = ui_mix(ui_mix(tcn_tiles[t], UI_TASK_PRESS_RGB, UI_TASK_PRESS_MIX), ui_theme_cur.edge,
                                  UI_TASK_EDGE_ALPHA);
        snprintf(what, sizeof(what), "App grid %s edge at rest", tcn_tile_name[t]);
        double a = tcn_pair(what, tcn_ratio(rest, d[0]), tcn_ratio(rest, d[1]), TCN_CONTROL);
        snprintf(what, sizeof(what), "App grid %s edge pressed", tcn_tile_name[t]);
        double b = tcn_pair(what, tcn_ratio(pressed, d[0]), tcn_ratio(pressed, d[1]), TCN_CONTROL);
        printf(" %s %.2f/%.2f", tcn_tile_name[t], a, b);
        if (tcn_tiles[t] == UI_TILE_ABOUT) {
            about_r = a;
            about_p = b;
        }
    }
    printf("\n");
    uint32_t side = ui_col(UI_C_SURFACE_SIDE);
    double ph = tcn_pair("field placeholder (muted2) on surface.side", tcn_ratio(ui_col(UI_C_TEXT_MUTED2), side),
                         tcn_ratio(ui_col(UI_C_TEXT_MUTED2), side), TCN_TEXT);
    double ei = tcn_pair("field edge (muted2) against surface.side", tcn_ratio(ui_col(UI_C_TEXT_MUTED2), side),
                         tcn_ratio(ui_col(UI_C_TEXT_MUTED2), side), TCN_CONTROL);
    double ai = tcn_pair("focused field edge (accent) against surface.side", tcn_ratio(ui_col(UI_C_ACCENT), side),
                         tcn_ratio(ui_col(UI_C_ACCENT), side), TCN_CONTROL);
    printf("  the field: placeholder %.2f, edges inside %.2f / focused %.2f; on the M panel", ph, ei, ai);
    for (int gi = 0; gi < 3; gi++) {
        int64_t g = tcn_glass[gi];
        uint32_t p0 = ui_mix(e.lo, ui_col(UI_C_SURFACE_WINDOW), g), p1 = ui_mix(e.hi, ui_col(UI_C_SURFACE_WINDOW), g);
        snprintf(what, sizeof(what), "%s M panel field edge (muted2)", tcn_glass_name[gi]);
        double m = tcn_pair(what, tcn_ratio(ui_col(UI_C_TEXT_MUTED2), p0), tcn_ratio(ui_col(UI_C_TEXT_MUTED2), p1),
                            TCN_CONTROL);
        snprintf(what, sizeof(what), "%s M panel focused field edge (accent)", tcn_glass_name[gi]);
        double fa = tcn_pair(what, tcn_ratio(ui_col(UI_C_ACCENT), p0), tcn_ratio(ui_col(UI_C_ACCENT), p1),
                             TCN_CONTROL);
        printf(" %s %.2f / %.2f", tcn_glass_name[gi], m, fa);
    }
    printf("\n");
    if (table) {
        /* 1.6a S4c: over the even logo (1088, 539, 456, 397, 314 and 301
         * with its six colour steps). */
        CHECK_EQ(tcn_r2(rt[0]), 1097);
        CHECK_EQ(tcn_r2(rt[1]), 544);
        CHECK_EQ(tcn_r2(rt[2]), 460);
        CHECK_EQ(tcn_r2(ra), 401);
        CHECK_EQ(tcn_r2(about_r), 316);
        CHECK_EQ(tcn_r2(about_p), 304);
    }
}

static void test_appgrid(void)
{
    CHECK_EQ(UI_AGRID_DIM, 141);
    tcn_appgrid(1024, 768, true);
    tcn_appgrid(800, 600, false);
}

/* 1.6a S4b: the same pairs at the same strengths in Light, over the frosted
 * Light wallpaper (the rules only; section 19's "every pair of section 12
 * passes" is tests/desktop_ref.py's, part static): the taskbar's tiles and
 * their Light edges, the M's edge, both dots, the clock, the windows'
 * text, the App grid; and the icons on a slate pin, which keep Dark's
 * tints. */
static void test_light(void)
{
    CHECK(ui_theme_set(&ui_palette_light));
    tcn_mode(1024, 768, 4, false);
    tcn_mode(800, 600, 4, false);
    tcn_appgrid(1024, 768, false);
    tcn_appgrid(800, 600, false);
    uint32_t slate_p = ui_mix(UI_TILE_PIN, UI_TASK_PRESS_RGB, UI_TASK_PRESS_MIX);
    ui_theme_on_slate(true);
    for (int t = UI_C_ICON_TINT_FOLDER; t <= UI_C_ICON_TINT_PAGE; t++) {
        CHECK(tcn_ratio(ui_rgb(UI_TOK(t)), UI_TILE_PIN) >= TCN_CONTROL);
        CHECK(tcn_ratio(ui_rgb(UI_TOK(t)), slate_p) >= TCN_CONTROL);
    }
    ui_theme_on_slate(false);
    CHECK(ui_theme_set(&ui_palette_dark));
}

/* 1.6a S4c (R-25): the band on the bare wallpaper in the theme in use at
 * w x h: its colour read from the picture ui_desk_draw made, one pixel of
 * each side (all the same), then against every pixel of the background
 * above the taskbar; the worst ratio x 100, at least 3:1. */
static int tcn_band(uint32_t w, uint32_t h)
{
    uint8_t *a = malloc((size_t)w * h * 4), *b = malloc((size_t)w * h * 4);
    struct surface bare, drawn;
    struct desktop_layout l;
    struct wallpaper wp;
    struct rect all = { 0, 0, (int32_t)w, (int32_t)h };
    if (!a || !b || !surface_init(&bare, a, w, h, w * 4, 4) || !surface_init(&drawn, b, w, h, w * 4, 4) ||
        !desktop_layout(&l, w, h, 4, &font_8x16)) {
        CHECK(!"the band's pictures");
        free(a);
        free(b);
        return 0;
    }
    wallpaper_setup_glow(&wp, w, h, 4);
    wp.light_theme = ui_theme_cur.light;
    desktop_draw_background(&bare, &l, &wp, all);
    desktop_draw_background(&drawn, &l, &wp, all);
    static struct desk_icons di;
    desk_icons_init(&di, (struct rect){ 0, 0, (int32_t)w, l.bar.y }, 4, 0);
    struct ui_desk_view v = { &di, 0, false, -1, 0, true, (struct rect){ 300, 200, 200, 120 } };
    struct ui_fonts f = { .regular = &font_8x16, .bold = &font_8x16_bold };
    struct ui_canvas c;
    ui_canvas_init(&c, &drawn);
    ui_canvas_clip(&c, (struct rect){ 290, 190, 220, 140 });    /* past the Trash: no name drawn */
    ui_desk_draw(&c, &v, &f);
    uint32_t band = surface_get(&drawn, 300, 200);
    CHECK(surface_get(&drawn, 400, 200) == band && surface_get(&drawn, 400, 319) == band &&
          surface_get(&drawn, 300, 260) == band && surface_get(&drawn, 499, 260) == band);
    CHECK(surface_get(&drawn, 301, 201) == surface_get(&bare, 301, 201));       /* 1 dp wide, no fill */
    double worst = 100;
    uint32_t at = 0xFFFFFFFFu;          /* no colour yet */
    for (uint32_t y = 0; y < (uint32_t)l.bar.y; y++)
        for (uint32_t x = 0; x < w; x++) {
            uint32_t p = surface_get(&bare, x, y);
            if (p == at)
                continue;
            double r = tcn_ratio(band, p);
            if (r < worst) {
                worst = r;
                at = p;
            }
        }
    printf("  %ux%u %s: the band #%06X on the bare wallpaper at worst %.2f (#%06X)\n", w, h,
           ui_theme_cur.light ? "Light" : "Dark", band, worst, at);
    CHECK(worst >= TCN_CONTROL);
    free(a);
    free(b);
    return tcn_r2(worst);
}

static void test_band_bare(void)
{
    CHECK_EQ(tcn_band(1024, 768), 416);     /* the accent: 232 (229 over the stepped logo) */
    CHECK_EQ(tcn_band(800, 600), 416);
    CHECK(ui_theme_set(&ui_palette_light));
    CHECK_EQ(tcn_band(1024, 768), 478);     /* the accent: 362 */
    CHECK_EQ(tcn_band(800, 600), 478);
    CHECK(ui_theme_set(&ui_palette_dark));
}

/* The strengths in use: Strong is 0.625 (the owner's decision), and the
 * rules hold at it (above); the three are in order. */
static void test_strengths(void)
{
    CHECK_EQ(UI_GLASS_SUBTLE, 220);
    CHECK_EQ(UI_GLASS_MEDIUM, 184);
    CHECK_EQ(UI_GLASS_STRONG, 160);
    CHECK_EQ(UI_TASK_EDGE_ALPHA, 102);
    CHECK_EQ(DESKTOP_M_EDGE_ALPHA, 102);
    CHECK_EQ(tcn_fails, 0);
}

int main(void)
{
    printf("test_ui_contrast\n");
    tcn_init();
    RUN(test_formula);
    RUN(test_tile_icons);
    RUN(test_frost_1024);
    RUN(test_frost_800);
    RUN(test_appgrid);
    RUN(test_light);
    RUN(test_band_bare);                /* 1.6a S4c */
    RUN(test_strengths);
    return unit_report("test_ui_contrast");
}
