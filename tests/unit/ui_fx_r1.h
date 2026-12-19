#ifndef MADIRE_TESTS_UNIT_UI_FX_R1_H
#define MADIRE_TESTS_UNIT_UI_FX_R1_H

/*
 * The oracle of tests/unit/test_ui_fx_fast.c (1.6a R1b; the owner's
 * decision Q1, 18 Dec 2026): 1.6a R1's per-pixel drawing loops of
 * kernel/display/ui_fx.c (commit 770dc50, from "Pixels" to the end),
 * copied verbatim, test only, never built into the kernel. Each name the
 * file defines is renamed mechanically: fx_<name> -> fxr_<name> and
 * ui_<name> -> fxr_ui_<name> (fx_now -> fxr_now); nothing else changed,
 * so R1b's fast paths are compared with R1's own code. Include it after
 * kernel/display/ui_fx.c (its FB and ONE, SHADOW_PROFILE, ui_px,
 * ui_rect_* and wallpaper_core.c's wp_mul and wp_byte).
 */

static struct ui_fx *fxr_now;

/* ---- Pixels ---- */

static uint8_t *fxr_pixel(const struct surface *s, int64_t x, int64_t y)
{
    return s->pixels + (uint64_t)y * s->pitch + (uint64_t)x * s->bytes_per_pixel;
}

static uint32_t fxr_get(const struct surface *s, int64_t x, int64_t y)
{
    const uint8_t *p = fxr_pixel(s, x, y);
    return (uint32_t)p[2] << 16 | (uint32_t)p[1] << 8 | p[0];
}

static void fxr_put(const struct surface *s, int64_t x, int64_t y, uint32_t rgb)
{
    uint8_t *p = fxr_pixel(s, x, y);
    p[0] = (uint8_t)rgb;
    p[1] = (uint8_t)(rgb >> 8);
    p[2] = (uint8_t)(rgb >> 16);
    if (s->bytes_per_pixel == 4)        /* a 3-byte surface has no fourth byte */
        p[3] = 0;
}

static uint32_t fxr_ui_mix(uint32_t below, uint32_t top, int64_t a)
{
    if (a <= 0)
        return below;
    if (a >= ONE)
        return top;
    uint32_t out = 0;
    for (int ch = 0; ch < 3; ch++) {
        int64_t v = (int64_t)(below >> (16 - 8 * ch) & 0xFF) << FB, to = (int64_t)(top >> (16 - 8 * ch) & 0xFF) << FB;
        out = out << 8 | wp_byte(v + wp_mul(to - v, a));
    }
    return out;
}

static bool fxr_in(const struct rect *k, int64_t x, int64_t y)
{
    return x >= k->x && y >= k->y && x < (int64_t)k->x + k->w && y < (int64_t)k->y + k->h;
}

/* ---- Translucency ---- */

static void fxr_ui_fill_alpha(const struct ui_canvas *c, struct rect r, uint32_t rgb, int64_t a)
{
    struct rect k = ui_rect_intersect(c->clip, r);
    if (ui_rect_empty(k) || a <= 0)
        return;
    for (int64_t y = k.y; y < (int64_t)k.y + k.h; y++)
        for (int64_t x = k.x; x < (int64_t)k.x + k.w; x++) {
            uint32_t v = fxr_ui_mix(fxr_get(c->s, x, y), rgb, a);
            fxr_put(c->s, x, y, v);
            UI_TRACE_PAIR(UI_TRACE_UNDER, v, rgb);     /* marks on it are recorded on rgb */
        }
}

static void fxr_ui_blit_alpha(const struct ui_canvas *c, struct rect r, const struct surface *src, int64_t a)
{
    struct rect k = ui_rect_intersect(c->clip, (struct rect){ r.x, r.y, r.w < (int32_t)src->width ? r.w :
                                                              (int32_t)src->width, r.h < (int32_t)src->height ?
                                                              r.h : (int32_t)src->height });
    if (ui_rect_empty(k) || a <= 0)
        return;
    for (int64_t y = k.y; y < (int64_t)k.y + k.h; y++)
        for (int64_t x = k.x; x < (int64_t)k.x + k.w; x++)
            fxr_put(c->s, x, y, fxr_ui_mix(fxr_get(c->s, x, y), fxr_get(src, x - r.x, y - r.y), a));
}

/* ---- Smooth corners ---- */

static int64_t fxr_ui_fx_corner_count(int32_t R, int32_t i, int32_t j)
{
    int64_t n = 0, rr = 32 * (int64_t)R * 32 * R;
    for (int l = 0; l < 16; l++) {
        int64_t dy = 32 * (int64_t)R - 2 * (16 * (int64_t)j + l) - 1;
        for (int k = 0; k < 16; k++) {
            int64_t dx = 32 * (int64_t)R - 2 * (16 * (int64_t)i + k) - 1;
            n += dx * dx + dy * dy <= rr;
        }
    }
    return n;
}

/* The current effects' mask of radius R, built if there is room; null if
 * not. */
static const uint16_t *fxr_mask(int32_t R)
{
    struct ui_fx *fx = fxr_now;
    if (!fx || R <= 0 || R > UI_FX_MAX_R)
        return 0;
    for (uint32_t i = 0; i < fx->n_masks; i++)
        if (fx->mask_r[i] == R)
            return fx->mask[i];
    size_t n = (size_t)R * (size_t)R;
    if (fx->n_masks == UI_FX_MASKS || fx->mask_used + n > fx->mask_entries)
        return 0;
    uint16_t *m = fx->mask_mem + fx->mask_used;
    for (int32_t j = 0; j < R; j++)
        for (int32_t i = 0; i < R; i++)
            m[j * R + i] = (uint16_t)fxr_ui_fx_corner_count(R, i, j);
    fx->mask_used += n;
    fx->mask_r[fx->n_masks] = R;
    fx->mask[fx->n_masks++] = m;
    return m;
}

static int64_t fxr_ui_fx_corner(int32_t R, int32_t i, int32_t j)
{
    const uint16_t *m = fxr_mask(R);
    return m ? m[j * R + i] : fxr_ui_fx_corner_count(R, i, j);
}

static int32_t fxr_clamp_radius(struct rect r, int32_t radius)
{
    if (radius > r.w / 2)
        radius = r.w / 2;
    if (radius > r.h / 2)
        radius = r.h / 2;
    return radius < 0 ? 0 : radius;
}

/* The coverage of pixel (x, y) by the smooth rounded rectangle (r, R; R
 * clamped): 0 outside r. */
static int64_t fxr_shape(struct rect r, int32_t R, int64_t x, int64_t y)
{
    if (ui_rect_empty(r) || !fxr_in(&r, x, y))
        return 0;
    int64_t i = x - r.x, j = y - r.y, ri = (int64_t)r.x + r.w - 1 - x, rj = (int64_t)r.y + r.h - 1 - y;
    if (i > ri)
        i = ri;
    if (j > rj)
        j = rj;
    return i < R && j < R ? fxr_ui_fx_corner(R, (int32_t)i, (int32_t)j) : ONE;
}

static void fxr_cover(const struct ui_canvas *c, int64_t x, int64_t y, uint32_t rgb, int64_t cov, int64_t a)
{
    if (a != ONE)
        cov = wp_mul(cov, a);
    if (cov > 0)
        fxr_put(c->s, x, y, fxr_ui_mix(fxr_get(c->s, x, y), rgb, cov));
}

static void fxr_ui_fill_round_aa(const struct ui_canvas *c, struct rect r, int32_t radius, uint32_t rgb, int64_t a)
{
    struct rect k = ui_rect_intersect(c->clip, r);
    if (ui_rect_empty(k) || a <= 0)
        return;
    int32_t R = fxr_clamp_radius(r, radius);
    for (int64_t y = k.y; y < (int64_t)k.y + k.h; y++)
        for (int64_t x = k.x; x < (int64_t)k.x + k.w; x++)
            fxr_cover(c, x, y, rgb, fxr_shape(r, R, x, y), a);
}

static void fxr_ui_frame_round_aa(const struct ui_canvas *c, struct rect r, int32_t radius, int32_t width, uint32_t rgb,
                       int64_t a)
{
    struct rect k = ui_rect_intersect(c->clip, r);
    if (ui_rect_empty(k) || a <= 0 || width <= 0)
        return;
    int32_t R = fxr_clamp_radius(r, radius);
    struct rect in = ui_rect_inflate(r, -width);
    int32_t Rin = fxr_clamp_radius(in, R - width);
    for (int64_t y = k.y; y < (int64_t)k.y + k.h; y++)
        for (int64_t x = k.x; x < (int64_t)k.x + k.w; x++) {
            int64_t cov = fxr_shape(r, R, x, y) - fxr_shape(in, Rin, x, y);
            if (cov > 0)
                UI_TRACE_PAIR(UI_TRACE_EDGE, rgb, fxr_get(c->s, x, y));
            fxr_cover(c, x, y, rgb, cov, a);
        }
}

/* Corner pixel (x, y) of r (radius R): its corner number (0 top left,
 * 1 top right, 2 bottom left, 3 bottom right) and its place i, j in that
 * square counted from the corner; false if (x, y) is in no corner square. */
static bool fxr_corner_at(struct rect r, int32_t R, int64_t x, int64_t y, int *q, int32_t *i, int32_t *j)
{
    if (!fxr_in(&r, x, y))
        return false;
    int64_t l = x - r.x, t = y - r.y, rr = (int64_t)r.x + r.w - 1 - x, b = (int64_t)r.y + r.h - 1 - y;
    bool left = l < R, top = t < R;
    if (!(left || rr < R) || !(top || b < R))
        return false;
    *q = (left ? 0 : 1) + (top ? 0 : 2);
    *i = (int32_t)(left ? l : rr);
    *j = (int32_t)(top ? t : b);
    return true;
}

static bool fxr_ui_fx_round_save(const struct ui_canvas *c, struct rect r, int32_t radius)
{
    struct ui_fx *fx = fxr_now;
    int32_t R = fxr_clamp_radius(r, radius);
    if (!fx || R <= 0 || !fx->scratch || 4 * (size_t)R * (size_t)R > fx->scratch_entries)
        return false;
    struct rect k = ui_rect_intersect(c->clip, r);
    for (int64_t y = k.y; y < (int64_t)k.y + k.h; y++)
        for (int64_t x = k.x; x < (int64_t)k.x + k.w; x++) {
            int q;
            int32_t i, j;
            if (fxr_corner_at(r, R, x, y, &q, &i, &j))
                fx->scratch[((size_t)q * (size_t)R + (size_t)j) * (size_t)R + (size_t)i] = fxr_get(c->s, x, y);
        }
    fx->saved_r = R;
    fx->saved = r;
    return true;
}

static void fxr_ui_fx_round_compose(const struct ui_canvas *c, struct rect r, int32_t radius, int32_t edge,
                         uint32_t border, const struct surface *src)
{
    struct ui_fx *fx = fxr_now;
    int32_t R = fxr_clamp_radius(r, radius);
    struct rect k = ui_rect_intersect(c->clip, r);
    if (src)
        k = ui_rect_intersect(k, (struct rect){ r.x, r.y, (int32_t)src->width, (int32_t)src->height });
    if (ui_rect_empty(k)) {
        if (!src && fx)
            fx->saved_r = 0;                /* a save is used once, even when nothing was in the clip */
        return;
    }
    bool saved = fx && fx->saved_r == R && fx->saved.x == r.x && fx->saved.y == r.y && fx->saved.w == r.w &&
                 fx->saved.h == r.h;
    if (!src && !saved)
        return;                             /* nothing to compose with (the caller drew ui_draw.h's corners) */
    struct rect in = ui_rect_inflate(r, -edge);
    int32_t Rin = fxr_clamp_radius(in, R - edge);
    for (int64_t y = k.y; y < (int64_t)k.y + k.h; y++)
        for (int64_t x = k.x; x < (int64_t)k.x + k.w; x++) {
            int q;
            int32_t i, j;
            if (!fxr_corner_at(r, R, x, y, &q, &i, &j)) {
                if (src)
                    fxr_put(c->s, x, y, fxr_get(src, x - r.x, y - r.y));
                continue;
            }
            uint32_t top = src ? fxr_get(src, x - r.x, y - r.y) : fxr_get(c->s, x, y);
            uint32_t below = src ? fxr_get(c->s, x, y)
                                 : fx->scratch[((size_t)q * (size_t)R + (size_t)j) * (size_t)R + (size_t)i];
            int64_t outer = fxr_ui_fx_corner(R, i, j);
            uint32_t v = fxr_ui_mix(below, top, outer);
            if (edge > 0)
                v = fxr_ui_mix(v, border, outer - fxr_shape(in, Rin, x, y));
            fxr_put(c->s, x, y, v);
        }
    if (!src && fx)
        fx->saved_r = 0;
}

/* ---- Shadows ---- */

static struct rect fxr_ui_shadow_extent(struct rect r, const struct ui_shadow_style *st, uint32_t s)
{
    int32_t b = ui_px(st->blur, s);
    return ui_rect_inflate((struct rect){ r.x, r.y + ui_px(st->dy, s), r.w, r.h }, b);
}

static int64_t fxr_floor_div(int64_t n, int64_t d)
{
    return n >= 0 ? n / d : -((-n + d - 1) / d);
}

static int64_t fxr_ui_shadow_cdf(int64_t d, int32_t blur)
{
    if (blur <= 0)
        return d >= 0 ? SHADOW_PROFILE[64] : 0;     /* no blur: a hard edge (never a division by 0) */
    int64_t q = (32ll << 16) + fxr_floor_div(d * 8192, blur);
    if (q <= 0)
        return 0;
    if (q >= (64ll << 16))
        return SHADOW_PROFILE[64];
    int64_t i = q >> 16, f = q & 0xFFFF;
    return SHADOW_PROFILE[i] + (((int64_t)SHADOW_PROFILE[i + 1] - SHADOW_PROFILE[i]) * f >> 16);
}

static void fxr_ui_shadow(const struct ui_canvas *c, struct rect r, int32_t radius, const struct ui_shadow_style *st,
               uint32_t s)
{
    int32_t b = ui_px(st->blur, s), dy = ui_px(st->dy, s);
    if (b <= 0 || ui_rect_empty(r))
        return;
    struct rect k = ui_rect_intersect(c->clip, fxr_ui_shadow_extent(r, st, s));
    int32_t R = fxr_clamp_radius(r, radius);
    int64_t x0 = (int64_t)r.x << FB, x1 = ((int64_t)r.x + r.w) << FB;
    int64_t y0 = ((int64_t)r.y + dy) << FB, y1 = ((int64_t)r.y + dy + r.h) << FB;
    for (int64_t y = k.y; y < (int64_t)k.y + k.h; y++) {
        int64_t yc = (y << FB) + ONE / 2;
        int64_t py = fxr_ui_shadow_cdf(y1 - yc, b) - fxr_ui_shadow_cdf(y0 - yc, b);
        if (py <= 0)
            continue;
        for (int64_t x = k.x; x < (int64_t)k.x + k.w; x++) {
            int q;
            int32_t i, j;
            if (fxr_in(&r, x, y) && !fxr_corner_at(r, R, x, y, &q, &i, &j))
                continue;                   /* under the opaque window */
            int64_t xc = (x << FB) + ONE / 2;
            int64_t px = fxr_ui_shadow_cdf(x1 - xc, b) - fxr_ui_shadow_cdf(x0 - xc, b);
            int64_t a = (st->alpha * px * py + (1ll << 31)) >> 32;
            if (a > 0)
                fxr_put(c->s, x, y, fxr_ui_mix(fxr_get(c->s, x, y), 0x000000u, a));
        }
    }
}

/* ---- Scaled blits ---- */

static void fxr_ui_blit_scaled(const struct ui_canvas *c, struct rect dst, const struct surface *src, struct rect sr)
{
    if (ui_rect_empty(dst) || !rect_clip(&sr, src->width, src->height))
        return;
    struct rect k = ui_rect_intersect(c->clip, dst);
    int64_t sx_step = ((int64_t)sr.w << 16) / dst.w, sy_step = ((int64_t)sr.h << 16) / dst.h;
    for (int64_t y = k.y; y < (int64_t)k.y + k.h; y++) {
        /* Below sr.y + sr.h always: (2 dy + 1) step / 2^17 < sr.h for dy < dst.h. */
        int64_t sy = sr.y + (((2 * (y - dst.y) + 1) * sy_step) >> 17);
        for (int64_t x = k.x; x < (int64_t)k.x + k.w; x++) {
            int64_t sx = sr.x + (((2 * (x - dst.x) + 1) * sx_step) >> 17);
            fxr_put(c->s, x, y, fxr_get(src, sx, sy));
        }
    }
}

static void fxr_ui_blit_half(const struct ui_canvas *c, int32_t x, int32_t y, const struct surface *src, struct rect sr)
{
    if (!rect_clip(&sr, src->width, src->height))
        return;
    struct rect k = ui_rect_intersect(c->clip, (struct rect){ x, y, sr.w / 2, sr.h / 2 });
    for (int64_t py = k.y; py < (int64_t)k.y + k.h; py++)
        for (int64_t px = k.x; px < (int64_t)k.x + k.w; px++) {
            int64_t sx = sr.x + 2 * (px - x), sy = sr.y + 2 * (py - y);
            uint32_t p[4] = { fxr_get(src, sx, sy), fxr_get(src, sx + 1, sy), fxr_get(src, sx, sy + 1),
                              fxr_get(src, sx + 1, sy + 1) };
            uint32_t out = 0;
            for (int ch = 16; ch >= 0; ch -= 8) {
                uint32_t sum = 2;
                for (int n = 0; n < 4; n++)
                    sum += p[n] >> ch & 0xFF;
                out = out << 8 | (sum >> 2);
            }
            fxr_put(c->s, px, py, out);
        }
}

#endif
