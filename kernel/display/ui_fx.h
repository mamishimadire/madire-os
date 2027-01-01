#ifndef MADIRE_DISPLAY_UI_FX_H
#define MADIRE_DISPLAY_UI_FX_H

/*
 * The graphics foundations (1.6a R1; docs/plans/1.6.md, C7.1; host unit
 * tests in tests/unit/test_ui_alpha.c, test_ui_round_aa.c and
 * test_shadow.c). Pure: no hardware, no allocation (the memory comes from
 * the caller: VM_FX in the kernel, the host's in the tools). Integers
 * only. tests/desktop_ref.py draws the same pictures from the rules below.
 * Every operation draws on a canvas (ui_draw.h): only pixels inside the
 * clip are written, nothing outside a surface is read; 4- and 3-byte
 * surfaces alike.
 *
 * 1.6a R1b: the same rules drawn by row and span loops (one row pointer
 * per row, separate loops for 4- and 3-byte pixels, per-call and
 * per-column work done once, only the corner squares and edges visited
 * where the rest is known); a source of the other pixel format than the
 * canvas keeps R1's general per-pixel path. Every pixel is identical to
 * R1's: tests/unit/test_ui_fx_fast.c compares each operation with R1's
 * own loops (tests/unit/ui_fx_r1.h), byte for byte.
 *
 * The rules:
 *   - mixing by a (0 to 256): each channel v becomes
 *     byte(v * 256 + mul((c - v) * 256, a)), ui_draw.h's blending rule;
 *     a <= 0 writes nothing, a >= 256 writes c;
 *   - a translucent fill: every pixel of r mixed towards rgb by a;
 *   - a translucent blit: the pixel at (x, y) of r mixed towards src's
 *     pixel at (x - r.x, y - r.y) by a (pixels outside src untouched);
 *   - the smooth corner: the coverage of corner pixel (i, j) (i columns
 *     and j rows in from the corner, 0 to R - 1) of radius R is the number
 *     of its 16 x 16 sample points (k, l) with
 *     (32R - 2(16i + k) - 1)^2 + (32R - 2(16j + l) - 1)^2 <= (32R)^2,
 *     0 to 256; every other pixel of the rectangle 256 (R clamped to w / 2,
 *     h / 2 and 0, as ui_draw.h's); a smooth fill mixes each pixel by its
 *     coverage times a (mul); a smooth frame of width W by the outer
 *     shape's coverage minus that of r shrunk by W with radius R - W
 *     (clamped), times a;
 *   - a smooth window corner (ui_fx_round_compose): in each corner square,
 *     the pixel under the window mixed towards the window's square pixel
 *     by the outer coverage, then towards the border colour by the frame's
 *     coverage (width E);
 *   - the soft shadow of r (CSS "0 dy blur", spread 0, colour black at
 *     alpha A): the rectangle moved down by dy, blurred by a Gaussian of
 *     sigma = blur / 2 cut at 2 sigma: alpha(x, y) = A Px(x) Py(y) / 2^32,
 *     rounded, with Px(x) = P(x1 - xc) - P(x0 - xc), xc the pixel's centre,
 *     x0 and x1 the rectangle's edges, P the Gaussian's cumulative
 *     function normalised to 0 at -2 sigma and 65,536 at +2 sigma
 *     (build/gen/shadow_profile.h, scripts/make-shadow.py: 65 entries at
 *     sigma / 16, linear between them, in 1/256 px: index position
 *     32 x 65,536 + floor(d x 8,192 / blur)); each pixel mixed towards black
 *     by its alpha, except the pixels of r outside its corner squares
 *     (radius R), which the opaque window covers (the 9-slice's centre and
 *     its sides' inner parts);
 *   - the scaled blit (nearest): destination column dx takes source column
 *     sr.x + (((2 dx + 1) step) >> 17), step = (sr.w << 16) / dst.w
 *     (always inside sr; sr is first clipped to src), rows alike; the half
 *     blit (sr clipped to src likewise): each pixel the mean of
 *     its 2 x 2 source pixels, (a + b + c + d + 2) / 4 per channel.
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "kernel/display/surface_core.h"
#include "kernel/display/ui_draw.h"
#include "kernel/display/ui_theme.h"

#define UI_FX_MASKS     8           /* radii kept at once */
#define UI_FX_MAX_R     64          /* the largest smooth radius, pixels */

/* The memory the effects use: the corner masks (R x R coverages each,
 * built on first use) and the scratch of a window's corners (4 R x R
 * pixels). Either may be absent: masks are then counted for each pixel
 * (the same values, slower); without scratch a window drawn in place keeps
 * ui_draw.h's corners (ui_fx_round_save says false). */
struct ui_fx {
    uint16_t *mask_mem;
    size_t mask_entries, mask_used;
    int32_t mask_r[UI_FX_MASKS];
    uint16_t *mask[UI_FX_MASKS];
    uint32_t n_masks;
    uint32_t *scratch;
    size_t scratch_entries;
    int32_t saved_r;            /* the radius ui_fx_round_save saved for (0: none) */
    struct rect saved;          /* and its rectangle */
};

void ui_fx_init(struct ui_fx *fx, uint16_t *masks, size_t mask_entries, uint32_t *scratch,
                size_t scratch_entries);

/* The toolkit's effects memory (null: none; the effects still draw, see
 * struct ui_fx). The desktop sets it once at its start. */
void ui_fx_use(struct ui_fx *fx);
struct ui_fx *ui_fx_current(void);

/* The coverage of corner pixel (i, j) of radius R (the rule above),
 * counted. */
int64_t ui_fx_corner_count(int32_t R, int32_t i, int32_t j);

/* The same from the current effects' mask (built on first use if there is
 * room), else counted. */
int64_t ui_fx_corner(int32_t R, int32_t i, int32_t j);

/* rgb `top` mixed over `below` by a (the rule above). 1.6a R1b: inline,
 * in closed form. The rule's mul((c - v) 256, a) is exact, so channel v
 * becomes byte(v (256 - a) + c a) with byte(x) = round half to even of
 * x / 256 = (x + 127 + bit 8 of x) >> 8 (x is 0 to 65,280: never clamped);
 * red and blue are computed together in the lanes of 0x00FF00FF (each lane
 * stays below 65,536, so no carry crosses), green alone.
 * tests/unit/test_ui_fx_fast.c checks it against R1's wp_mul and wp_byte
 * for every pair of channel values at every a. ui_mix_pre is the mix for
 * 0 < a < 256 with na = 256 - a and the top colour's lanes times a
 * (trb = (top & 0xFF00FF) a, tg = (top & 0xFF00) a) given: the fast
 * paths compute those once per call or per pixel of a source. */
static inline uint32_t ui_mix_pre(uint32_t below, uint32_t na, uint32_t trb, uint32_t tg)
{
    uint32_t rb = (below & 0x00FF00FFu) * na + trb, g = (below & 0x0000FF00u) * na + tg;
    rb = (rb + 0x007F007Fu + (rb >> 8 & 0x00010001u)) >> 8 & 0x00FF00FFu;
    g = (g + 0x00007F00u + (g >> 8 & 0x00000100u)) >> 8 & 0x0000FF00u;
    return rb | g;
}

static inline uint32_t ui_mix(uint32_t below, uint32_t top, int64_t a)
{
    if (a <= 0)
        return below;
    if (a >= 256)
        return top;
    uint32_t ua = (uint32_t)a;
    return ui_mix_pre(below, 256u - ua, (top & 0x00FF00FFu) * ua, (top & 0x0000FF00u) * ua);
}

void ui_fill_alpha(const struct ui_canvas *c, struct rect r, uint32_t rgb, int64_t a);
void ui_blit_alpha(const struct ui_canvas *c, struct rect r, const struct surface *src, int64_t a);
void ui_fill_round_aa(const struct ui_canvas *c, struct rect r, int32_t radius, uint32_t rgb, int64_t a);
void ui_frame_round_aa(const struct ui_canvas *c, struct rect r, int32_t radius, int32_t width, uint32_t rgb,
                       int64_t a);

/* A smooth window corner. ui_fx_round_save keeps the canvas's pixels of
 * r's four corner squares (radius R, clamped; inside the clip) in the
 * scratch: false if there is none or too little (the caller then draws
 * ui_draw.h's corners). ui_fx_round_compose then composes the corners:
 * the window's square pixel from src at (x - r.x, y - r.y), or, with src
 * null, from the canvas (the window painted square in place after the
 * save), the pixel under it from the canvas, or with src null from the
 * save. With src, the rest of r is copied from src too. */
bool ui_fx_round_save(const struct ui_canvas *c, struct rect r, int32_t radius);
void ui_fx_round_compose(const struct ui_canvas *c, struct rect r, int32_t radius, int32_t edge,
                         uint32_t border, const struct surface *src);

/* 1.6a R4 (blend while copying): what a translucent window is mixed over.
 * row(bd, y, x0, x1) gives pixel x0 of the backdrop's row y (bpp bytes a
 * pixel, pixels x0 to x1 - 1 readable), for 0 <= y < h and
 * 0 <= x0 < x1 <= w. ui_backdrop_plain: a surface's pixels in place (the
 * desktop's background cache; null: w = h = 0, nothing seen through). */
struct ui_backdrop {
    const uint8_t *(*row)(const struct ui_backdrop *bd, int32_t y, int32_t x0, int32_t x1);
    const void *ctx;
    int32_t w, h;
    uint32_t bpp;
};
void ui_backdrop_plain(struct ui_backdrop *bd, const struct surface *wall);

/* 1.6a R4-3 (desktop_core's R4-2c glass shape, shared): r's smooth shape
 * (radius R) in rgb, each pixel rgb mixed at `glass` over the backdrop's
 * pixel there (bd; without one, or outside it, at plain_a over the pixel
 * below), then mixed over the pixel below by its coverage. */
void ui_glass_round(const struct ui_canvas *c, struct rect r, int32_t R, uint32_t rgb, const struct ui_backdrop *bd,
                    int64_t glass, int64_t plain_a);

/* The two colours seen through (a window's surface.window and
 * surface.side) and the strength (ui_mix's, clamped to 0..256), with their
 * lanes multiplied once (ui_mix_pre's trb and tg; the ...2 fields the same
 * for two 4-byte pixels, ui_mix_pre2). */
struct ui_see_k {
    uint32_t win, side, na, wrb, wg, srb, sg;
    uint64_t win2, side2, wrb2, wg2, srb2, sg2;
};
void ui_see_keys(struct ui_see_k *k, uint32_t win, uint32_t side, int64_t alpha);

/* ui_mix_pre for two 4-byte pixels at once (below: their colours, the
 * fourth bytes 0): red and blue in the four 16-bit lanes of
 * 0x00FF00FF00FF00FF, green in the two of 0x0000FF000000FF00, each lane
 * below 65,536 as in ui_mix_pre, so no carry crosses into the next. */
static inline uint64_t ui_mix_pre2(uint64_t below, uint64_t na, uint64_t trb, uint64_t tg)
{
    uint64_t rb = (below & 0x00FF00FF00FF00FFull) * na + trb, g = (below & 0x0000FF000000FF00ull) * na + tg;
    rb = (rb + 0x007F007F007F007Full + (rb >> 8 & 0x0001000100010001ull)) >> 8 & 0x00FF00FF00FF00FFull;
    g = (g + 0x00007F0000007F00ull + (g >> 8 & 0x0000010000000100ull)) >> 8 & 0x0000FF000000FF00ull;
    return rb | g;
}

/* ui_fx_round_compose with a source (null: nothing drawn), each pixel
 * written once: a composed pixel exactly k->win or k->side, inside the
 * smooth shape (a corner pixel only at coverage 256) and inside bd, is
 * mixed over bd's pixel at the same place by k's strength, as
 * ui_window_see_through would mix it after the compose. Only clip, r and
 * src's size meet here: the caller blends the rest of r (a source smaller
 * than r) itself. */
void ui_fx_round_compose_see(const struct ui_canvas *c, struct rect r, int32_t radius, int32_t edge,
                             uint32_t border, const struct surface *src, const struct ui_see_k *k,
                             const struct ui_backdrop *bd);

/* The shadow styles (the Design Guide, section 2, Depth): dy and blur in
 * dp, alpha 0-256. */
struct ui_shadow_style {
    int32_t dy, blur;
    int64_t alpha;
};
extern const struct ui_shadow_style ui_shadow_window, ui_shadow_taskbar, ui_shadow_panel, ui_shadow_card;

/* 1.6a S4b: a style at the theme's strength (ui_theme.h's UI_X_SHADOW): the
 * windows', the dialogs' and the taskbar's. The styles hold Dark's. */
static inline struct ui_shadow_style ui_shadow_now(const struct ui_shadow_style *st)
{
    return (struct ui_shadow_style){ st->dy, st->blur, ui_mixv(UI_X_SHADOW) };
}

/* The pixels r's shadow can touch (r moved down by dy, grown by blur). */
struct rect ui_shadow_extent(struct rect r, const struct ui_shadow_style *st, uint32_t s);

/* P(d) of the rule above: d in 1/256 px, blur in px; 0 to 65,536. */
int64_t ui_shadow_cdf(int64_t d, int32_t blur);

/* Draws r's shadow (the rule above), r's corners of radius R left to it. */
void ui_shadow(const struct ui_canvas *c, struct rect r, int32_t radius, const struct ui_shadow_style *st,
               uint32_t s);

/* The scaled blits (the rules above). */
void ui_blit_scaled(const struct ui_canvas *c, struct rect dst, const struct surface *src, struct rect sr);
void ui_blit_half(const struct ui_canvas *c, int32_t x, int32_t y, const struct surface *src, struct rect sr);

#endif
