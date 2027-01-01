#ifndef MADIRE_DISPLAY_WALLPAPER_CORE_H
#define MADIRE_DISPLAY_WALLPAPER_CORE_H

/*
 * The procedural wallpaper and the splash, the pure part (1.2 stage 8;
 * host unit tests in tests/unit/test_wallpaper.c). The kernel side is
 * splash.c. scripts/make-wallpaper.py is the reference: it draws the same
 * pictures from the same rules, step for step, and the [1.2] splash checks
 * compare the screen with its rendering pixel for pixel.
 *
 * Integer maths only (the kernel has no floating point): every quantity is
 * fixed point with 8 fraction bits (24.8, the Design Guide, section 6).
 * Rounding: wp_fx, wp_mul and wp_div to nearest, halves away from zero; a
 * colour channel to a byte, halves to even, clamped to 0-255. Square
 * roots: wp_isqrt, the floor. Sizes in dp become pixels as
 * (dp x s + 2) / 4, s the scale step (4, 5, 6 or 8; the console's,
 * fbcon_core.h).
 *
 * The wallpaper, pixel (x, y) of a W x H screen:
 *   - row colour: bg.deep mixed towards bg.low by y / (H - 1);
 *   - brightened towards bg.base around (W / 2, 3 H / 10): w = 1 -
 *     dx^2 / rx^2 - dy^2 / ry^2 (rx = 3 W / 5, ry = H / 2), mixed by w^2
 *     where w > 0;
 *   - three glowing curves, circles through (0, H yl / 1000) and (W, H yr /
 *     1000) with centres at x = W cx / 1000 (wallpaper_core.c), in
 *     whole pixels: at distance d from a circle (from the pixel's centre),
 *     closer than the halo's reach h (40 dp): accent.glow mixed by
 *     0.30 (h - d)^2 / h^2, then accent.light by 0.70 x the core's coverage
 *     (radius s / 8 px, plus half a pixel).
 * The splash, on the wallpaper: kernel/logo.c's M (the copy in the
 * generated splash_data.h) with its strokes' capsules from accent.deep to
 * accent.light (left to right; the two back strokes 35 % towards bg.deep),
 * the wordmark "MADIRE OS" in `text` (the 1.1 capsule letterforms), the
 * line "Booting Madire OS" in the console's font in `text.muted`, and
 * three dots (radius 1.5 dp): the first `phase` in `text`, the others in
 * `surface.active`. The block (logo, 28 dp, the wordmark's cap height,
 * 40 dp, the text line) is centred on the screen. The ready state (1.2
 * stage 10): the text line and the dots' box drawn over with the wallpaper,
 * then "Press Ctrl+Alt+T to open the Console" (1.6 stage 2; before it
 * "Press any key to open the console") in the console's font in
 * `text.muted`, centred on the same row, no dots. Every shape is painted
 * by coverage: the pixel's bytes mixed towards the shape's colour, then
 * rounded back (a wordmark glyph's coverage is the largest over its
 * strokes).
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "kernel/display/font.h"
#include "kernel/display/surface_core.h"
#include "kernel/display/tokens.h"

/* The Design Guide's tokens (section 2), from tokens.h (1.3 stage 3).
 * 1.6a R3: the 1.2 colours of text and text.muted, kept (the Dark palette
 * v2 changes the interface's, not the splash's or the wallpaper's; the
 * owner's go on R3's pre-code report); part static checks every constant
 * here against the guide's 1.2 tables. */
#define WP_BG_DEEP        UI_BG_DEEP
#define WP_BG_BASE        UI_BG_BASE
#define WP_BG_LOW         UI_BG_LOW
#define WP_SURFACE_ACTIVE UI_SURFACE_ACTIVE
#define WP_ACCENT_GLOW    UI_ACCENT_GLOW
#define WP_ACCENT_LIGHT   UI_ACCENT_LIGHT
#define WP_ACCENT_DEEP    UI_ACCENT_DEEP
#define WP_TEXT           0xFAF9FEu         /* text, 1.2 */
#define WP_TEXT_MUTED     0x8B9BB4u         /* text.muted, 1.2 */

#define WP_CURVES   3
#define SPLASH_DOTS 3
#define SPLASH_TEXT "Booting Madire OS"
#define SPLASH_READY_TEXT "Press Ctrl+Alt+T to open the Console"     /* 1.6 stage 2 (decision 14) */

/* The generated data's types (splash_data.h, scripts/make-wallpaper.py
 * --emit-c). */
struct wp_poly {
    uint16_t first;             /* its first point in splash_wm_points */
    uint16_t count;
};

struct wp_glyph {
    int16_t advance;            /* 24.8 units of the 14-unit cap height */
    uint16_t first_poly;
    uint16_t polys;
};

struct wp_rgb {
    int64_t c[3];               /* red, green, blue, 24.8 */
};

int64_t wp_fx(int64_t num, int64_t den);
int64_t wp_mul(int64_t a, int64_t b);
int64_t wp_div(int64_t a, int64_t b);
uint64_t wp_isqrt(uint64_t n);
uint8_t wp_byte(int64_t v);

enum { WP_STYLE_CURVES, WP_STYLE_GLOW };

struct wallpaper {
    uint32_t width, height;
    int style;                  /* 1.6a R1: WP_STYLE_CURVES or WP_STYLE_GLOW */
    bool light_theme;           /* 1.6a S4b: the Glow's Light stops
                                 * (false after a setup; the desktop sets it) */
    uint8_t solid;              /* 1.6a S4c-2: 0 the picture, 1 to WP_SOLIDS one
                                 * flat colour (0 after a setup; likewise) */
    struct wp_rgb deep, low, base, glow, light;
    int64_t halo_w, core_r;     /* 24.8 */
    int64_t ccx, ccy, rx, ry;   /* whole pixels */
    int64_t cx[WP_CURVES], cy[WP_CURVES], r[WP_CURVES];   /* 24.8 */
    int64_t gx, gy, gr;         /* the Glow's centre and R, 24.8 */
};

/* The wallpaper of a width x height screen at scale step `scale` (the 1.2
 * curves). */
void wallpaper_setup(struct wallpaper *wp, uint32_t width, uint32_t height, uint32_t scale);

/*
 * 1.6a R1: the Glow (the desktop's and the splash's wallpaper since R1;
 * make-wallpaper.py's glow()). Pixel (x, y): its centre's distance d from
 * (0.70 W, 0.30 H) (24.8), t = d / R with R the distance from that point
 * to the farthest corner (0, H) (wp_isqrt, the floor); the colour from
 * three stops (wallpaper_core.c's table: #16406E at t 0, #0F2A4A at
 * 97/256, #0B1220 at 205/256), mixed linearly between them and the last
 * beyond it; then (2 b - 15) x 8 (24.8) added to each channel before the
 * byte, b the 4 x 4 Bayer value of (x & 3, y & 3). 1.6a S4b: with
 * wp->light_theme the stops are #F6FAFF, #DCE8F7 and #BDD0E8 at the same t.
 */
void wallpaper_setup_glow(struct wallpaper *wp, uint32_t width, uint32_t height, uint32_t scale);

/* 1.6a S4c-2 (R-25): the eight background colours, each with a Dark and a
 * Light version that follows light_theme, in settings_core.h's order
 * (Night, Ocean, Pine, Sand, Clay, Rose, Plum, Graphite): the Design Guide,
 * section 19. solid k (1 to WP_SOLIDS): 0xRRGGBB; any other k: Night's. */
#define WP_SOLIDS 8
uint32_t wallpaper_solid_rgb(bool light, uint32_t k);

/* Draws the part of the wallpaper inside `r` on `s` (a screen of the
 * wallpaper's size; r clipped to it). 1.6a S4c-2: with wp->solid that one
 * colour, no gradient and no dither. */
void wallpaper_render(struct surface *s, const struct wallpaper *wp, struct rect r);

struct splash_layout {
    uint32_t scale, cell_w, cell_h;
    int64_t ls, ts;             /* px per unit: the logo's (1/8 px), the wordmark's */
    int64_t lox, loy;           /* the logo's origin */
    int64_t title_x, title_y;   /* the wordmark's pen and cap top */
    int64_t r_title, r_os, track;
    int32_t text_x, text_y;     /* "Booting Madire OS", whole pixels */
    int64_t dot_x[SPLASH_DOTS], dot_y, rd;
    struct rect dots_box;       /* what a dots update redraws */
    int32_t ready_x;            /* the ready state's line (on text_y) */
    struct rect ready_box;      /* what the ready state redraws: the text line, the dots and its line */
};

/* The splash's places on a width x height screen with the console's
 * scale step and cell size. False if the screen is too small for it. */
bool splash_layout(struct splash_layout *l, uint32_t width, uint32_t height, uint32_t scale,
                   uint32_t cell_w, uint32_t cell_h);

/* The 16-bit entries the wordmark's coverage needs (its largest glyph's
 * box), for splash_draw's scratch. */
size_t splash_scratch_entries(const struct splash_layout *l, uint32_t width, uint32_t height);

/* Draws the logo, the wordmark and the text line on `s` (the wallpaper
 * already there), with the console's font `f`. False (some glyph not
 * drawn) if `entries` is below splash_scratch_entries(). */
bool splash_draw(struct surface *s, const struct splash_layout *l, const struct font *f,
                 uint16_t *scratch, size_t entries);

/* Draws the three dots, the first `phase` lit, on what is under them. */
void splash_draw_dots(struct surface *s, const struct splash_layout *l, uint32_t phase);

/* The ready state on a drawn splash: the wallpaper `wp` again inside
 * ready_box, then the ready line with the console's font `f`. */
void splash_draw_ready(struct surface *s, const struct splash_layout *l, const struct font *f,
                       const struct wallpaper *wp);

/*
 * 1.3 stage 3: the splash's pictures, clipped (the desktop draws the logo
 * again for each damaged rectangle, desktop_core.h). Only pixels inside
 * `clip` are painted, and each gets the value it gets unclipped: a
 * capsule's coverage at a pixel does not depend on the clip, and the paints
 * keep their order. splash_draw draws its logo and wordmark through them,
 * with the whole screen as the clip.
 */

/* A set of the generated capsule letters (splash_data.h): the wordmark
 * "MADIRE OS". */
struct wp_text {
    const struct wp_glyph *glyphs;
    size_t count;
    const struct wp_poly *polys;
    const int16_t (*points)[2];
};
extern const struct wp_text wp_wordmark;

/* A line of capsule letters, placed: the pen's start and the cap top, the
 * px per unit, the tracking (units), the radius of the first n_first
 * glyphs and of the others (24.8). */
struct wp_line {
    const struct wp_text *text;
    int64_t pen, top, scale, track;
    int64_t r_first, r_rest;
    size_t n_first;
};

/* The 16-bit entries the line's coverage needs (its largest glyph's box on
 * a width x height screen). */
size_t wp_line_scratch(const struct wp_line *l, uint32_t width, uint32_t height);

/* Paints the line in colour rgb (0xRRGGBB) inside clip. False (some glyph
 * not drawn) if `entries` is too few for a glyph's clipped box. */
bool wp_line_draw(struct surface *s, struct rect clip, const struct wp_line *l, uint32_t rgb,
                  uint16_t *scratch, size_t entries);

/*
 * 1.6a R1 (R-4): the logo at every size, from kernel/logo.c's own geometry
 * and colours (splash_data.h's copies, part static checks them). Its
 * origin lox, loy and px per 1/8-pixel unit ls as in struct splash_layout.
 * Each stroke in turn, back to front (logo.c's order): every pixel of its
 * capsule (coverage_core.h) mixed by its coverage (times `opacity`,
 * 0-256) towards the colour of its step: the pixel's centre in logo
 * units, u = ((x 256 + 128) - lox) / ls, then logo.c's step
 * (u - lo) 6 / (hi - lo + 1) with the stroke's own lo and hi (its x
 * extent with the radius), clamped to 0-5. A fully covered pixel is one
 * of the six colours exactly. No other colour, gradient or darkening.
 */
void wp_logo_paint(struct surface *s, struct rect clip, int64_t lox, int64_t loy, int64_t ls,
                   int64_t opacity);

/*
 * 1.6a S4b: wp_logo_paint with no visible colour steps (the desktop's faint
 * logo in Light, in both themes since S4c): the same strokes, order, coverage
 * and opacity, only the colour differs: with p = (u - lo) 6 / (hi - lo + 1)
 * (24.8, the step before its floor), step k's own colour at p = k + 1/2 and
 * a linear mix of the two nearest between those points; the first and the
 * last colour beyond them.
 */
void wp_logo_paint_smooth(struct surface *s, struct rect clip, int64_t lox, int64_t loy, int64_t ls,
                          int64_t opacity);

/* wp_logo_paint at full opacity. */
void wp_logo_draw(struct surface *s, struct rect clip, int64_t lox, int64_t loy, int64_t ls);

/* Stroke k's step (0-5) at pixel column x (the rule above). */
int wp_logo_step(int k, int64_t x, int64_t lox, int64_t ls);

/* Step k's colour, 0xRRGGBB: logo.c's DAC value v as (v << 2) | (v >> 4). */
uint32_t wp_logo_rgb(int step);

/* logo.c's own 36 x 24 picture, integer for integer (its scale_y, binary
 * inside test and steps): each entry its step 0-5 or WP_LOGO_EMPTY. */
#define WP_LOGO_COLS  36
#define WP_LOGO_ROWS  24
#define WP_LOGO_EMPTY 0xFF
void wp_logo_native(uint8_t out[WP_LOGO_ROWS][WP_LOGO_COLS]);

/* The desktop's faint logo on the Glow: 60 % of the screen's height
 * (167 units), its centre at x = 0.58 W, vertically centred; drawn at
 * WP_GLOW_LOGO_OPACITY. */
#define WP_GLOW_LOGO_OPACITY 26
void wp_glow_logo_place(uint32_t width, uint32_t height, int64_t *lox, int64_t *loy, int64_t *ls);

#endif
