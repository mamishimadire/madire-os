/*
 * The graphics foundations (1.6a R1); see ui_fx.h.
 */
#include "kernel/display/ui_fx.h"
#include "kernel/display/ui_rect.h"
#include "kernel/display/ui_trace.h"
#include "kernel/display/wallpaper_core.h"
#include "shadow_profile.h"         /* generated: build/gen/ (scripts/make-shadow.py) */

#define FB  8
#define ONE 256
#define FX_SHADOW_COLS 256          /* ui_shadow's column table, on the stack (1 KiB) */

static struct ui_fx *fx_now;

const struct ui_shadow_style ui_shadow_window = { 16, 40, 102 };     /* 0 16 40 0.40 */
const struct ui_shadow_style ui_shadow_taskbar = { 10, 28, 102 };    /* 0 10 28 0.40 */
const struct ui_shadow_style ui_shadow_panel = { 12, 32, 102 };      /* 0 12 32 0.40 */
const struct ui_shadow_style ui_shadow_card = { 8, 24, 64 };         /* 0 8 24 0.25 */

void ui_fx_init(struct ui_fx *fx, uint16_t *masks, size_t mask_entries, uint32_t *scratch,
                size_t scratch_entries)
{
    fx->mask_mem = masks;
    fx->mask_entries = masks ? mask_entries : 0;
    fx->mask_used = 0;
    fx->n_masks = 0;
    fx->scratch = scratch;
    fx->scratch_entries = scratch ? scratch_entries : 0;
    fx->saved_r = 0;
    fx->saved = (struct rect){ 0, 0, 0, 0 };
}

void ui_fx_use(struct ui_fx *fx)
{
    fx_now = fx;
}

struct ui_fx *ui_fx_current(void)
{
    return fx_now;
}

/* ---- Pixels ---- */

static uint8_t *fx_pixel(const struct surface *s, int64_t x, int64_t y)
{
    return s->pixels + (uint64_t)y * s->pitch + (uint64_t)x * s->bytes_per_pixel;
}

static uint32_t fx_get(const struct surface *s, int64_t x, int64_t y)
{
    const uint8_t *p = fx_pixel(s, x, y);
    return (uint32_t)p[2] << 16 | (uint32_t)p[1] << 8 | p[0];
}

static void fx_put(const struct surface *s, int64_t x, int64_t y, uint32_t rgb)
{
    uint8_t *p = fx_pixel(s, x, y);
    p[0] = (uint8_t)rgb;
    p[1] = (uint8_t)(rgb >> 8);
    p[2] = (uint8_t)(rgb >> 16);
    if (s->bytes_per_pixel == 4)        /* a 3-byte surface has no fourth byte */
        p[3] = 0;
}

/* 1.6a R1b: a row's pixels. A 4-byte pixel is one 32-bit word (read
 * through a type that may alias the bytes; the fourth byte ignored on
 * reading, written 0 as fx_put writes it); a 3-byte pixel is three bytes.
 * aligned(1): a surface's base and pitch need not be multiples of 4. */
typedef uint32_t fx_word __attribute__((may_alias, aligned(1)));
typedef uint64_t fx_qword __attribute__((may_alias, aligned(1)));     /* 1.6a R3: two pixels */

static inline uint32_t fx_ld(const uint8_t *p, uint32_t bpp)
{
    if (bpp == 4)
        return *(const fx_word *)(const void *)p & 0x00FFFFFFu;
    return (uint32_t)p[2] << 16 | (uint32_t)p[1] << 8 | p[0];
}

static inline void fx_st(uint8_t *p, uint32_t bpp, uint32_t rgb)
{
    if (bpp == 4) {
        *(fx_word *)(void *)p = rgb & 0x00FFFFFFu;
        return;
    }
    p[0] = (uint8_t)rgb;
    p[1] = (uint8_t)(rgb >> 8);
    p[2] = (uint8_t)(rgb >> 16);
}

/* One pixel mixed towards rgb by cov (ui_mix's rule: <= 0 nothing written,
 * >= 256 rgb). Only corner and edge pixels come here: kept out of line
 * (size), as are the span helpers below (called once per row). */
static __attribute__((noinline)) void fx_mix_px(uint8_t *p, uint32_t bpp, uint32_t rgb, int64_t cov)
{
    if (cov > 0)
        fx_st(p, bpp, ui_mix(fx_ld(p, bpp), rgb, cov));
}

/* n pixels from p mixed towards rgb by a (a > 0), as ui_fill_alpha mixes
 * each: a >= 256 stores rgb. The loops are kept apart per pixel size. */
static __attribute__((noinline)) void fx_span_fill(uint8_t *p, uint32_t bpp, int64_t n, uint32_t rgb, int64_t a)
{
    if (n <= 0)
        return;
    if (a >= ONE) {
        if (bpp == 4) {
            /* 1.6a R3: two pixels per store (fx_qword), the same bytes. */
            uint64_t pair = (uint64_t)(rgb & 0x00FFFFFFu) << 32 | (rgb & 0x00FFFFFFu);
            int64_t i = 0;
            for (; i + 2 <= n; i += 2, p += 8)
                *(fx_qword *)(void *)p = pair;
            if (i < n)
                *(fx_word *)(void *)p = rgb & 0x00FFFFFFu;
        } else {
            for (int64_t i = 0; i < n; i++, p += 3) {
                p[0] = (uint8_t)rgb;
                p[1] = (uint8_t)(rgb >> 8);
                p[2] = (uint8_t)(rgb >> 16);
            }
        }
        return;
    }
    uint32_t ua = (uint32_t)a, na = 256u - ua, trb = (rgb & 0x00FF00FFu) * ua, tg = (rgb & 0x0000FF00u) * ua;
    if (bpp == 4) {
        for (int64_t i = 0; i < n; i++, p += 4)
            *(fx_word *)(void *)p = ui_mix_pre(*(const fx_word *)(const void *)p, na, trb, tg);
    } else {
        for (int64_t i = 0; i < n; i++, p += 3) {
            uint32_t v = ui_mix_pre((uint32_t)p[2] << 16 | (uint32_t)p[1] << 8 | p[0], na, trb, tg);
            p[0] = (uint8_t)v;
            p[1] = (uint8_t)(v >> 8);
            p[2] = (uint8_t)(v >> 16);
        }
    }
}

/* n pixels from d set from the same-format source s, mixed by a (a > 0;
 * >= 256: copied). */
static __attribute__((noinline)) void fx_span_blit(uint8_t *d, const uint8_t *s, uint32_t bpp, int64_t n, int64_t a)
{
    if (n <= 0)
        return;
    if (a >= ONE) {
        if (bpp == 4) {
            /* 1.6a R3: two pixels per load and store, the same bytes. */
            int64_t i = 0;
            for (; i + 2 <= n; i += 2, d += 8, s += 8)
                *(fx_qword *)(void *)d = *(const fx_qword *)(const void *)s & 0x00FFFFFF00FFFFFFull;
            if (i < n)
                *(fx_word *)(void *)d = *(const fx_word *)(const void *)s & 0x00FFFFFFu;
        } else {
            for (int64_t i = 0; i < n; i++, d += 3, s += 3) {
                d[0] = s[0];
                d[1] = s[1];
                d[2] = s[2];
            }
        }
        return;
    }
    uint32_t ua = (uint32_t)a, na = 256u - ua;
    if (bpp == 4) {
        for (int64_t i = 0; i < n; i++, d += 4, s += 4) {
            uint32_t t = *(const fx_word *)(const void *)s;
            *(fx_word *)(void *)d = ui_mix_pre(*(const fx_word *)(const void *)d, na, (t & 0x00FF00FFu) * ua,
                                               (t & 0x0000FF00u) * ua);
        }
    } else {
        for (int64_t i = 0; i < n; i++, d += 3, s += 3) {
            uint32_t t = (uint32_t)s[2] << 16 | (uint32_t)s[1] << 8 | s[0];
            uint32_t v = ui_mix_pre((uint32_t)d[2] << 16 | (uint32_t)d[1] << 8 | d[0], na, (t & 0x00FF00FFu) * ua,
                                    (t & 0x0000FF00u) * ua);
            d[0] = (uint8_t)v;
            d[1] = (uint8_t)(v >> 8);
            d[2] = (uint8_t)(v >> 16);
        }
    }
}

static bool fx_in(const struct rect *k, int64_t x, int64_t y)
{
    return x >= k->x && y >= k->y && x < (int64_t)k->x + k->w && y < (int64_t)k->y + k->h;
}

/* ---- Translucency ---- */

void ui_fill_alpha(const struct ui_canvas *c, struct rect r, uint32_t rgb, int64_t a)
{
    struct rect k = ui_rect_intersect(c->clip, r);
    if (ui_rect_empty(k) || a <= 0)
        return;
    for (int64_t y = k.y; y < (int64_t)k.y + k.h; y++) {
        fx_span_fill(fx_pixel(c->s, k.x, y), c->s->bytes_per_pixel, k.w, rgb, a);
#ifdef UI_TRACE
        for (int64_t x = k.x; x < (int64_t)k.x + k.w; x++)  /* each pixel as written, in R1's order */
            UI_TRACE_PAIR(UI_TRACE_UNDER, fx_get(c->s, x, y), rgb);     /* marks on it are recorded on rgb */
#endif
    }
}

void ui_blit_alpha(const struct ui_canvas *c, struct rect r, const struct surface *src, int64_t a)
{
    struct rect k = ui_rect_intersect(c->clip, (struct rect){ r.x, r.y, r.w < (int32_t)src->width ? r.w :
                                                              (int32_t)src->width, r.h < (int32_t)src->height ?
                                                              r.h : (int32_t)src->height });
    if (ui_rect_empty(k) || a <= 0)
        return;
    uint32_t bpp = c->s->bytes_per_pixel;
    if (src->bytes_per_pixel != bpp) {          /* the other format: R1's general path */
        for (int64_t y = k.y; y < (int64_t)k.y + k.h; y++)
            for (int64_t x = k.x; x < (int64_t)k.x + k.w; x++)
                fx_put(c->s, x, y, ui_mix(fx_get(c->s, x, y), fx_get(src, x - r.x, y - r.y), a));
        return;
    }
    for (int64_t y = k.y; y < (int64_t)k.y + k.h; y++)
        fx_span_blit(fx_pixel(c->s, k.x, y), fx_pixel(src, (int64_t)k.x - r.x, y - r.y), bpp, k.w, a);
}

/* ---- Smooth corners ---- */

int64_t ui_fx_corner_count(int32_t R, int32_t i, int32_t j)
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
static const uint16_t *fx_mask(int32_t R)
{
    struct ui_fx *fx = fx_now;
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
            m[j * R + i] = (uint16_t)ui_fx_corner_count(R, i, j);
    fx->mask_used += n;
    fx->mask_r[fx->n_masks] = R;
    fx->mask[fx->n_masks++] = m;
    return m;
}

int64_t ui_fx_corner(int32_t R, int32_t i, int32_t j)
{
    const uint16_t *m = fx_mask(R);
    return m ? m[j * R + i] : ui_fx_corner_count(R, i, j);
}

static int32_t fx_clamp_radius(struct rect r, int32_t radius)
{
    if (radius > r.w / 2)
        radius = r.w / 2;
    if (radius > r.h / 2)
        radius = r.h / 2;
    return radius < 0 ? 0 : radius;
}

/* The coverage of pixel (x, y) by the smooth rounded rectangle (r, R; R
 * clamped): 0 outside r. */
static __attribute__((noinline)) int64_t fx_shape(struct rect r, int32_t R, int64_t x, int64_t y)
{
    if (ui_rect_empty(r) || !fx_in(&r, x, y))
        return 0;
    int64_t i = x - r.x, j = y - r.y, ri = (int64_t)r.x + r.w - 1 - x, rj = (int64_t)r.y + r.h - 1 - y;
    if (i > ri)
        i = ri;
    if (j > rj)
        j = rj;
    return i < R && j < R ? ui_fx_corner(R, (int32_t)i, (int32_t)j) : ONE;
}

static __attribute__((noinline)) void fx_cover(const struct ui_canvas *c, int64_t x, int64_t y, uint32_t rgb,
                                               int64_t cov, int64_t a)
{
    if (a != ONE)
        cov = wp_mul(cov, a);
    if (cov > 0)
        fx_put(c->s, x, y, ui_mix(fx_get(c->s, x, y), rgb, cov));
}

/* 1.6a R4-3: desktop_core's glass shape (R4-2c), shared with the M panel
 * and the App grid's field (ui_fx.h); the taskbar's pixels unchanged. */
void ui_glass_round(const struct ui_canvas *c, struct rect r, int32_t R, uint32_t rgb, const struct ui_backdrop *bd,
                    int64_t glass, int64_t plain_a)
{
    struct rect k = ui_rect_intersect(c->clip, r);
    if (ui_rect_empty(k))
        return;
    if (R > r.w / 2)
        R = r.w / 2;
    if (R > r.h / 2)
        R = r.h / 2;
    for (int32_t y = k.y; y < k.y + k.h; y++) {
        int32_t t = y - r.y, b = r.y + r.h - 1 - y, j = t < b ? t : b;
        bool in_bd = bd && y >= 0 && y < bd->h && k.x >= 0 && k.x + k.w <= bd->w;
        const uint8_t *row = in_bd ? bd->row(bd, y, k.x, k.x + k.w) : 0;
        for (int32_t x = k.x; x < k.x + k.w; x++) {
            int32_t l = x - r.x, rr = r.x + r.w - 1 - x, i = l < rr ? l : rr;
            int64_t cov = i < R && j < R ? ui_fx_corner(R, i, j) : 256;
            if (cov <= 0)
                continue;
            uint32_t below = surface_get(c->s, (uint32_t)x, (uint32_t)y), top;
            if (row) {
                const uint8_t *p = row + (uint32_t)(x - k.x) * bd->bpp;
                top = ui_mix((uint32_t)p[2] << 16 | (uint32_t)p[1] << 8 | p[0], rgb, glass);
            } else {
                top = ui_mix(below, rgb, plain_a);
            }
            surface_put(c->s, (uint32_t)x, (uint32_t)y, ui_mix(below, top, cov));
#ifdef UI_TRACE
            if (cov == 256)             /* as ui_fill_alpha: marks on it are recorded on rgb */
                UI_TRACE_PAIR(UI_TRACE_UNDER, top, rgb);
#endif
        }
    }
}

void ui_fill_round_aa(const struct ui_canvas *c, struct rect r, int32_t radius, uint32_t rgb, int64_t a)
{
    struct rect k = ui_rect_intersect(c->clip, r);
    if (ui_rect_empty(k) || a <= 0)
        return;
    int32_t R = fx_clamp_radius(r, radius);
    uint32_t bpp = c->s->bytes_per_pixel;
    const uint16_t *m = 0;
    /* Row by row: a row between the corner rows is coverage 256 across, so
     * each pixel mixes by a (fx_cover: mul(256, a) = a), one span; a corner
     * row reads its mask row (the mask looked up once, when the first
     * corner row comes, as R1's first corner pixel built it) at both ends
     * and is one span between. Without a mask (no effects memory, no room)
     * the row is R1's per-pixel loop, which counts each coverage. */
    bool corner_cols = k.x < (int64_t)r.x + R || (int64_t)k.x + k.w > (int64_t)r.x + r.w - R;
    for (int64_t y = k.y; y < (int64_t)k.y + k.h; y++) {
        int64_t t = y - r.y, bt = (int64_t)r.y + r.h - 1 - y, j = t < bt ? t : bt;
        uint8_t *p = fx_pixel(c->s, k.x, y);
        if (j >= R || !corner_cols) {       /* no corner pixel in this row of the clip */
            fx_span_fill(p, bpp, k.w, rgb, a);
            continue;
        }
        if (!m)
            m = fx_mask(R);
        if (!m) {
            for (int64_t x = k.x; x < (int64_t)k.x + k.w; x++)
                fx_cover(c, x, y, rgb, fx_shape(r, R, x, y), a);
            continue;
        }
        const uint16_t *mr = m + j * R;
        int64_t x = k.x, xe = (int64_t)k.x + k.w, lend = (int64_t)r.x + R, rbeg = (int64_t)r.x + r.w - R;
        for (; x < xe && x < lend; x++, p += bpp)          /* the left corner: i = x - r.x */
            fx_mix_px(p, bpp, rgb, a != ONE ? wp_mul(mr[x - r.x], a) : mr[x - r.x]);
        if (x < rbeg) {                                     /* between the corners */
            int64_t n = (xe < rbeg ? xe : rbeg) - x;
            fx_span_fill(p, bpp, n, rgb, a);
            x += n;
            p += n * bpp;
        }
        for (; x < xe; x++, p += bpp) {                     /* the right corner: i = r.x + r.w - 1 - x */
            int64_t i = (int64_t)r.x + r.w - 1 - x;
            fx_mix_px(p, bpp, rgb, a != ONE ? wp_mul(mr[i], a) : mr[i]);
        }
    }
}

void ui_frame_round_aa(const struct ui_canvas *c, struct rect r, int32_t radius, int32_t width, uint32_t rgb,
                       int64_t a)
{
    struct rect k = ui_rect_intersect(c->clip, r);
    if (ui_rect_empty(k) || a <= 0 || width <= 0)
        return;
    int32_t R = fx_clamp_radius(r, radius);
    struct rect in = ui_rect_inflate(r, -width);
    int32_t Rin = fx_clamp_radius(in, R - width);
    uint32_t bpp = c->s->bytes_per_pixel;
    bool has_in = !ui_rect_empty(in);
    int64_t xe = (int64_t)k.x + k.w;
    /* The clip reaches the outer corners' columns / the inner ones'. */
    bool ocols = k.x < (int64_t)r.x + R || xe > (int64_t)r.x + r.w - R;
    bool icols = has_in && ((k.x < (int64_t)in.x + Rin && xe > in.x) ||
                            (xe > (int64_t)in.x + in.w - Rin && k.x < (int64_t)in.x + in.w));
    const uint16_t *mo = 0, *mi = 0;
    /* Row by row. Where both shapes cover 256 (inside the frame's hole)
     * the coverage is 0: nothing written, nothing traced, so that run is
     * skipped; every other pixel takes R1's coverage from the mask rows.
     * The masks are looked up when the first row with a corner pixel in
     * the clip comes (the outer one first, as R1's first such pixel asks
     * for it first: every inner corner pixel is an outer corner pixel). */
    for (int64_t y = k.y; y < (int64_t)k.y + k.h; y++) {
        int64_t t = y - r.y, bt = (int64_t)r.y + r.h - 1 - y, j = t < bt ? t : bt;
        bool irow = has_in && y >= in.y && y < (int64_t)in.y + in.h;
        int64_t ti = y - in.y, bi = (int64_t)in.y + in.h - 1 - y, ji = ti < bi ? ti : bi;
        bool ocor = j < R && ocols, icor = irow && ji < Rin && icols;
        if (ocor && !mo)
            mo = fx_mask(R);
        if (icor && !mi)
            mi = fx_mask(Rin);
        if ((ocor && !mo) || (icor && !mi)) {           /* no mask: R1's per-pixel row */
            for (int64_t x = k.x; x < xe; x++) {
                int64_t cov = fx_shape(r, R, x, y) - fx_shape(in, Rin, x, y);
                if (cov > 0)
                    UI_TRACE_PAIR(UI_TRACE_EDGE, rgb, fx_get(c->s, x, y));
                fx_cover(c, x, y, rgb, cov, a);
            }
            continue;
        }
        const uint16_t *mro = ocor ? mo + j * R : 0, *mri = icor ? mi + ji * Rin : 0;
        /* The run where both shapes are 256. */
        int64_t s0 = j >= R ? r.x : (int64_t)r.x + R, s1 = j >= R ? (int64_t)r.x + r.w : (int64_t)r.x + r.w - R;
        if (!irow) {
            s1 = s0;
        } else {
            int64_t i0 = ji >= Rin ? in.x : (int64_t)in.x + Rin;
            int64_t i1 = ji >= Rin ? (int64_t)in.x + in.w : (int64_t)in.x + in.w - Rin;
            s0 = s0 > i0 ? s0 : i0;
            s1 = s1 < i1 ? s1 : i1;
        }
        uint8_t *p = fx_pixel(c->s, k.x, y);
        for (int64_t x = k.x; x < xe; x++, p += bpp) {
            if (x >= s0 && x < s1) {                        /* the hole: coverage 0 */
                int64_t n = (s1 < xe ? s1 : xe) - x;
                x += n - 1;
                p += (n - 1) * bpp;
                continue;
            }
            int64_t io = x - r.x, ro = (int64_t)r.x + r.w - 1 - x;
            io = io < ro ? io : ro;
            int64_t cov = io < R && j < R ? mro[io] : ONE;
            if (irow && x >= in.x && x < (int64_t)in.x + in.w) {
                int64_t ii = x - in.x, ri = (int64_t)in.x + in.w - 1 - x;
                ii = ii < ri ? ii : ri;
                cov -= ii < Rin && ji < Rin ? mri[ii] : ONE;
            }
            if (cov > 0)
                UI_TRACE_PAIR(UI_TRACE_EDGE, rgb, fx_ld(p, bpp));
            fx_mix_px(p, bpp, rgb, a != ONE ? wp_mul(cov, a) : cov);
        }
    }
}

/* Corner pixel (x, y) of r (radius R): its corner number (0 top left,
 * 1 top right, 2 bottom left, 3 bottom right) and its place i, j in that
 * square counted from the corner; false if (x, y) is in no corner square. */
static bool fx_corner_at(struct rect r, int32_t R, int64_t x, int64_t y, int *q, int32_t *i, int32_t *j)
{
    if (!fx_in(&r, x, y))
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

bool ui_fx_round_save(const struct ui_canvas *c, struct rect r, int32_t radius)
{
    struct ui_fx *fx = fx_now;
    int32_t R = fx_clamp_radius(r, radius);
    if (!fx || R <= 0 || !fx->scratch || 4 * (size_t)R * (size_t)R > fx->scratch_entries)
        return false;
    struct rect k = ui_rect_intersect(c->clip, r);
    /* Only the four corner squares (R <= w / 2 and h / 2: they never
     * overlap), each inside the clip. */
    for (int q = 0; q < 4; q++) {
        struct rect sq = { q & 1 ? r.x + r.w - R : r.x, q & 2 ? r.y + r.h - R : r.y, R, R };
        struct rect kq = ui_rect_intersect(k, sq);
        for (int64_t y = kq.y; y < (int64_t)kq.y + kq.h; y++) {
            int64_t j = q & 2 ? (int64_t)r.y + r.h - 1 - y : y - r.y;
            for (int64_t x = kq.x; x < (int64_t)kq.x + kq.w; x++) {
                int64_t i = q & 1 ? (int64_t)r.x + r.w - 1 - x : x - r.x;
                fx->scratch[((size_t)q * (size_t)R + (size_t)j) * (size_t)R + (size_t)i] = fx_get(c->s, x, y);
            }
        }
    }
    fx->saved_r = R;
    fx->saved = r;
    return true;
}

/* One pixel of ui_fx_round_compose, by R1's rule (outside the corner
 * squares: copied from src, or left; inside: mixed from the save or the
 * canvas, then towards the border by the frame's coverage). */
static void fx_compose_px(const struct ui_canvas *c, struct rect r, int32_t R, struct rect in, int32_t Rin,
                          int32_t edge, uint32_t border, const struct surface *src, int64_t x, int64_t y)
{
    struct ui_fx *fx = fx_now;
    int q;
    int32_t i, j;
    if (!fx_corner_at(r, R, x, y, &q, &i, &j)) {
        if (src)
            fx_put(c->s, x, y, fx_get(src, x - r.x, y - r.y));
        return;
    }
    uint32_t top = src ? fx_get(src, x - r.x, y - r.y) : fx_get(c->s, x, y);
    uint32_t below = src ? fx_get(c->s, x, y)
                         : fx->scratch[((size_t)q * (size_t)R + (size_t)j) * (size_t)R + (size_t)i];
    int64_t outer = ui_fx_corner(R, i, j);
    uint32_t v = ui_mix(below, top, outer);
    if (edge > 0)
        v = ui_mix(v, border, outer - fx_shape(in, Rin, x, y));
    fx_put(c->s, x, y, v);
}

void ui_fx_round_compose(const struct ui_canvas *c, struct rect r, int32_t radius, int32_t edge,
                         uint32_t border, const struct surface *src)
{
    struct ui_fx *fx = fx_now;
    int32_t R = fx_clamp_radius(r, radius);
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
    int32_t Rin = fx_clamp_radius(in, R - edge);
    uint32_t bpp = c->s->bytes_per_pixel;
    bool same = src && src->bytes_per_pixel == bpp;
    int64_t xe = (int64_t)k.x + k.w, lend = (int64_t)r.x + R, rbeg = (int64_t)r.x + r.w - R;
    /* Row by row: a row outside the corner rows, and the columns between
     * the corner squares, are copied from src (with src; nothing without);
     * the corner squares' pixels take R1's rule, one by one. */
    for (int64_t y = k.y; y < (int64_t)k.y + k.h; y++) {
        bool crow = y - r.y < R || (int64_t)r.y + r.h - 1 - y < R;
        int64_t x = k.x, mid0 = crow ? (lend > x ? lend : x) : x, mid1 = crow ? (rbeg < xe ? rbeg : xe) : xe;
        for (; x < xe && x < mid0; x++)
            fx_compose_px(c, r, R, in, Rin, edge, border, src, x, y);
        if (x < mid1) {
            if (same)
                fx_span_blit(fx_pixel(c->s, x, y), fx_pixel(src, x - r.x, y - r.y), bpp, mid1 - x, ONE);
            else if (src)
                for (int64_t xx = x; xx < mid1; xx++)
                    fx_put(c->s, xx, y, fx_get(src, xx - r.x, y - r.y));
            x = mid1;
        }
        for (; x < xe; x++)
            fx_compose_px(c, r, R, in, Rin, edge, border, src, x, y);
    }
    if (!src && fx)
        fx->saved_r = 0;
}

/* ---- 1.6a R4: blend while copying ---- */

static const uint8_t *fx_backdrop_plain_row(const struct ui_backdrop *bd, int32_t y, int32_t x0, int32_t x1)
{
    const struct surface *w = bd->ctx;
    (void)x1;
    return w->pixels + (uint64_t)(uint32_t)y * w->pitch + (uint64_t)(uint32_t)x0 * w->bytes_per_pixel;
}

void ui_backdrop_plain(struct ui_backdrop *bd, const struct surface *wall)
{
    bd->row = fx_backdrop_plain_row;
    bd->ctx = wall;
    bd->w = wall ? (int32_t)wall->width : 0;
    bd->h = wall ? (int32_t)wall->height : 0;
    bd->bpp = wall ? wall->bytes_per_pixel : 4;
}

void ui_see_keys(struct ui_see_k *k, uint32_t win, uint32_t side, int64_t alpha)
{
    uint32_t ua = alpha <= 0 ? 0u : alpha >= ONE ? (uint32_t)ONE : (uint32_t)alpha;
    k->win = win & 0x00FFFFFFu;
    k->side = side & 0x00FFFFFFu;
    k->na = (uint32_t)ONE - ua;
    k->wrb = (k->win & 0x00FF00FFu) * ua;
    k->wg = (k->win & 0x0000FF00u) * ua;
    k->srb = (k->side & 0x00FF00FFu) * ua;
    k->sg = (k->side & 0x0000FF00u) * ua;
    k->win2 = (uint64_t)k->win << 32 | k->win;
    k->side2 = (uint64_t)k->side << 32 | k->side;
    k->wrb2 = (uint64_t)k->wrb << 32 | k->wrb;
    k->wg2 = (uint64_t)k->wg << 32 | k->wg;
    k->srb2 = (uint64_t)k->srb << 32 | k->srb;
    k->sg2 = (uint64_t)k->sg << 32 | k->sg;
}

/* rgb seen through: k->win or k->side mixed over the backdrop's pixel b
 * (bbpp bytes), any other colour as it is. */
static inline uint32_t fx_see_one(uint32_t rgb, const uint8_t *b, uint32_t bbpp, const struct ui_see_k *k)
{
    if (rgb == k->win)
        return ui_mix_pre(fx_ld(b, bbpp), k->na, k->wrb, k->wg);
    if (rgb == k->side)
        return ui_mix_pre(fx_ld(b, bbpp), k->na, k->srb, k->sg);
    return rgb;
}

/* n pixels to d copied from the source s and seen through over the
 * backdrop b (each with its own pixel size): 4-byte pixels on all three
 * two at a time when both are the same seen colour (as win_see_span pairs
 * them), the fourth byte written 0 as fx_put writes it. */
static __attribute__((noinline)) void fx_see_span(uint8_t *d, uint32_t dbpp, const uint8_t *s, uint32_t sbpp,
                                                  const uint8_t *b, uint32_t bbpp, int64_t n,
                                                  const struct ui_see_k *k)
{
    if (dbpp == 4 && sbpp == 4 && bbpp == 4) {
        for (; n >= 2; n -= 2, d += 8, s += 8, b += 8) {
            uint64_t p2 = *(const fx_qword *)(const void *)s & 0x00FFFFFF00FFFFFFull;
            if (p2 == k->win2)
                *(fx_qword *)(void *)d = ui_mix_pre2(*(const fx_qword *)(const void *)b & 0x00FFFFFF00FFFFFFull,
                                                     k->na, k->wrb2, k->wg2);
            else if (p2 == k->side2)
                *(fx_qword *)(void *)d = ui_mix_pre2(*(const fx_qword *)(const void *)b & 0x00FFFFFF00FFFFFFull,
                                                     k->na, k->srb2, k->sg2);
            else {
                *(fx_word *)(void *)d = fx_see_one((uint32_t)p2 & 0x00FFFFFFu, b, 4, k);
                *(fx_word *)(void *)(d + 4) = fx_see_one((uint32_t)(p2 >> 32), b + 4, 4, k);
            }
        }
        if (n > 0)
            *(fx_word *)(void *)d = fx_see_one(fx_ld(s, 4), b, 4, k);
        return;
    }
    for (; n > 0; n--, d += dbpp, s += sbpp, b += bbpp)
        fx_st(d, dbpp, fx_see_one(fx_ld(s, sbpp), b, bbpp, k));
}

/* Pixels x0 to x1 - 1 of row y copied from src, as ui_fx_round_compose
 * copies its middle columns. */
static void fx_copy_span(const struct ui_canvas *c, struct rect r, const struct surface *src, int64_t y, int64_t x0,
                         int64_t x1)
{
    if (x1 <= x0)
        return;
    if (src->bytes_per_pixel == c->s->bytes_per_pixel)
        fx_span_blit(fx_pixel(c->s, x0, y), fx_pixel(src, x0 - r.x, y - r.y), c->s->bytes_per_pixel, x1 - x0, ONE);
    else
        for (int64_t x = x0; x < x1; x++)
            fx_put(c->s, x, y, fx_get(src, x - r.x, y - r.y));
}

/* One pixel of a corner row (fx_compose_px's rule with a source), then
 * seen through if it is inside the shape (coverage 256 in a corner square)
 * and b (its backdrop pixel) is not null. */
static void fx_see_px(const struct ui_canvas *c, struct rect r, int32_t R, struct rect in, int32_t Rin, int32_t edge,
                      uint32_t border, const struct surface *src, int64_t x, int64_t y, const uint8_t *b,
                      uint32_t bbpp, const struct ui_see_k *k)
{
    int q;
    int32_t i, j;
    uint32_t v = fx_get(src, x - r.x, y - r.y);
    bool inside = true;
    if (fx_corner_at(r, R, x, y, &q, &i, &j)) {
        int64_t outer = ui_fx_corner(R, i, j);
        v = ui_mix(fx_get(c->s, x, y), v, outer);
        if (edge > 0)
            v = ui_mix(v, border, outer - fx_shape(in, Rin, x, y));
        inside = outer >= ONE;
    }
    if (b && inside)
        v = fx_see_one(v, b, bbpp, k);
    fx_put(c->s, x, y, v);
}

void ui_fx_round_compose_see(const struct ui_canvas *c, struct rect r, int32_t radius, int32_t edge,
                             uint32_t border, const struct surface *src, const struct ui_see_k *k,
                             const struct ui_backdrop *bd)
{
    if (!src)
        return;
    int32_t R = fx_clamp_radius(r, radius);
    struct rect kr = ui_rect_intersect(ui_rect_intersect(c->clip, r),
                                       (struct rect){ r.x, r.y, (int32_t)src->width, (int32_t)src->height });
    if (ui_rect_empty(kr))
        return;
    struct rect in = ui_rect_inflate(r, -edge);
    int32_t Rin = fx_clamp_radius(in, R - edge);
    uint32_t db = c->s->bytes_per_pixel, sb = src->bytes_per_pixel, bb = bd ? bd->bpp : 4;
    int64_t xe = (int64_t)kr.x + kr.w, lend = (int64_t)r.x + R, rbeg = (int64_t)r.x + r.w - R;
    /* the backdrop's columns of kr (the same in every row) */
    int64_t lo = kr.x > 0 ? kr.x : 0, hi = bd && xe > bd->w ? bd->w : xe;
    for (int64_t y = kr.y; y < (int64_t)kr.y + kr.h; y++) {
        const uint8_t *b = 0;
        int64_t blo = xe, bhi = xe;         /* the row's seen columns [blo, bhi) */
        if (bd && y >= 0 && y < bd->h && lo < hi) {
            b = bd->row(bd, (int32_t)y, (int32_t)lo, (int32_t)hi);
            blo = lo;
            bhi = hi;
        }
        bool crow = y - r.y < R || (int64_t)r.y + r.h - 1 - y < R;
        int64_t x = kr.x, mid0 = crow ? (lend > x ? lend : x) : x, mid1 = crow ? (rbeg < xe ? rbeg : xe) : xe;
        for (; x < xe && x < mid0; x++)
            fx_see_px(c, r, R, in, Rin, edge, border, src, x, y,
                      b && x >= blo && x < bhi ? b + (uint64_t)(x - blo) * bb : 0, bb, k);
        if (x < mid1) {
            /* the middle: copied where there is no backdrop, copied and
             * seen through where there is */
            int64_t s0 = blo > x ? blo : x, s1 = bhi < mid1 ? bhi : mid1;
            fx_copy_span(c, r, src, y, x, s0 < mid1 ? s0 : mid1);
            if (s1 > s0)
                fx_see_span(fx_pixel(c->s, s0, y), db, fx_pixel(src, s0 - r.x, y - r.y), sb,
                            b + (uint64_t)(s0 - blo) * bb, bb, s1 - s0, k);
            fx_copy_span(c, r, src, y, s1 > x ? s1 : x, mid1);
            x = mid1;
        }
        for (; x < xe; x++)
            fx_see_px(c, r, R, in, Rin, edge, border, src, x, y,
                      b && x >= blo && x < bhi ? b + (uint64_t)(x - blo) * bb : 0, bb, k);
    }
}

/* ---- Shadows ---- */

struct rect ui_shadow_extent(struct rect r, const struct ui_shadow_style *st, uint32_t s)
{
    int32_t b = ui_px(st->blur, s);
    return ui_rect_inflate((struct rect){ r.x, r.y + ui_px(st->dy, s), r.w, r.h }, b);
}

static int64_t fx_floor_div(int64_t n, int64_t d)
{
    return n >= 0 ? n / d : -((-n + d - 1) / d);
}

int64_t ui_shadow_cdf(int64_t d, int32_t blur)
{
    if (blur <= 0)
        return d >= 0 ? SHADOW_PROFILE[64] : 0;     /* no blur: a hard edge (never a division by 0) */
    int64_t q = (32ll << 16) + fx_floor_div(d * 8192, blur);
    if (q <= 0)
        return 0;
    if (q >= (64ll << 16))
        return SHADOW_PROFILE[64];
    int64_t i = q >> 16, f = q & 0xFFFF;
    return SHADOW_PROFILE[i] + (((int64_t)SHADOW_PROFILE[i + 1] - SHADOW_PROFILE[i]) * f >> 16);
}

void ui_shadow(const struct ui_canvas *c, struct rect r, int32_t radius, const struct ui_shadow_style *st,
               uint32_t s)
{
    int32_t b = ui_px(st->blur, s), dy = ui_px(st->dy, s);
    if (b <= 0 || ui_rect_empty(r))
        return;
    struct rect k = ui_rect_intersect(c->clip, ui_shadow_extent(r, st, s));
    int32_t R = fx_clamp_radius(r, radius);
    int64_t x0 = (int64_t)r.x << FB, x1 = ((int64_t)r.x + r.w) << FB;
    int64_t y0 = ((int64_t)r.y + dy) << FB, y1 = ((int64_t)r.y + dy + r.h) << FB;
    uint32_t bpp = c->s->bytes_per_pixel;
    /* 1.6a R1b: Px depends on the column only, so it is computed once per
     * column, into a table of FX_SHADOW_COLS on the stack, the extent taken
     * FX_SHADOW_COLS columns at a time (each pixel is still written once and
     * reads only itself, so the order changes no pixel). A Py Px is the same
     * integer as A Px Py (at most 2^40). Under the window, the run of r's
     * pixels outside its corner squares is skipped in one step: a whole row
     * of r between the corner rows, the columns between the squares in a
     * corner row (R <= w / 2: the squares never overlap). */
    int32_t pxs[FX_SHADOW_COLS];
    for (int64_t cx = k.x; cx < (int64_t)k.x + k.w; cx += FX_SHADOW_COLS) {
        int64_t ce = (int64_t)k.x + k.w - cx < FX_SHADOW_COLS ? (int64_t)k.x + k.w : cx + FX_SHADOW_COLS;
        for (int64_t x = cx; x < ce; x++) {
            int64_t xc = (x << FB) + ONE / 2;
            pxs[x - cx] = (int32_t)(ui_shadow_cdf(x1 - xc, b) - ui_shadow_cdf(x0 - xc, b));
        }
        for (int64_t y = k.y; y < (int64_t)k.y + k.h; y++) {
            int64_t yc = (y << FB) + ONE / 2;
            int64_t py = ui_shadow_cdf(y1 - yc, b) - ui_shadow_cdf(y0 - yc, b);
            if (py <= 0)
                continue;
            int64_t apy = st->alpha * py, s0 = 0, s1 = 0;  /* [s0, s1): under the window */
            if (y >= r.y && y < (int64_t)r.y + r.h) {
                bool crow = y - r.y < R || (int64_t)r.y + r.h - 1 - y < R;
                s0 = crow ? (int64_t)r.x + R : r.x;
                s1 = crow ? (int64_t)r.x + r.w - R : (int64_t)r.x + r.w;
            }
            uint8_t *p = fx_pixel(c->s, cx, y);
            for (int64_t x = cx; x < ce; x++, p += bpp) {
                if (x >= s0 && x < s1) {
                    int64_t n = (s1 < ce ? s1 : ce) - x;
                    x += n - 1;
                    p += (n - 1) * bpp;
                    continue;
                }
                int64_t a = (apy * pxs[x - cx] + (1ll << 31)) >> 32;
                if (a > 0)
                    fx_st(p, bpp, ui_mix(fx_ld(p, bpp), 0x000000u, a));
            }
        }
    }
}

/* ---- Scaled blits ---- */

void ui_blit_scaled(const struct ui_canvas *c, struct rect dst, const struct surface *src, struct rect sr)
{
    if (ui_rect_empty(dst) || !rect_clip(&sr, src->width, src->height))
        return;
    struct rect k = ui_rect_intersect(c->clip, dst);
    int64_t sx_step = ((int64_t)sr.w << 16) / dst.w, sy_step = ((int64_t)sr.h << 16) / dst.h;
    uint32_t bpp = c->s->bytes_per_pixel;
    bool same = src->bytes_per_pixel == bpp;
    for (int64_t y = k.y; y < (int64_t)k.y + k.h; y++) {
        /* Below sr.y + sr.h always: (2 dy + 1) step / 2^17 < sr.h for dy < dst.h. */
        int64_t sy = sr.y + (((2 * (y - dst.y) + 1) * sy_step) >> 17);
        if (!same) {                        /* the other format: R1's general path */
            for (int64_t x = k.x; x < (int64_t)k.x + k.w; x++) {
                int64_t sx = sr.x + (((2 * (x - dst.x) + 1) * sx_step) >> 17);
                fx_put(c->s, x, y, fx_get(src, sx, sy));
            }
            continue;
        }
        /* 1.6a R1b: (2 dx + 1) step kept as a running sum (2 step per
         * column): the same integer as R1's product. */
        const uint8_t *s = src->pixels + (uint64_t)sy * src->pitch;
        uint8_t *d = fx_pixel(c->s, k.x, y);
        int64_t acc = (2 * ((int64_t)k.x - dst.x) + 1) * sx_step, step2 = 2 * sx_step;
        if (bpp == 4) {
            for (int64_t x = 0; x < k.w; x++, d += 4, acc += step2)
                *(fx_word *)(void *)d = *(const fx_word *)(const void *)(s + (uint64_t)(sr.x + (acc >> 17)) * 4u) &
                                        0x00FFFFFFu;
        } else {
            for (int64_t x = 0; x < k.w; x++, d += 3, acc += step2) {
                const uint8_t *q = s + (uint64_t)(sr.x + (acc >> 17)) * 3u;
                d[0] = q[0];
                d[1] = q[1];
                d[2] = q[2];
            }
        }
    }
}

void ui_blit_half(const struct ui_canvas *c, int32_t x, int32_t y, const struct surface *src, struct rect sr)
{
    if (!rect_clip(&sr, src->width, src->height))
        return;
    struct rect k = ui_rect_intersect(c->clip, (struct rect){ x, y, sr.w / 2, sr.h / 2 });
    uint32_t bpp = c->s->bytes_per_pixel;
    if (src->bytes_per_pixel == bpp) {
        /* 1.6a R1b: the four pixels' red and blue summed in the lanes of
         * 0x00FF00FF (each at most 4 x 255 + 2), green alone; then / 4. */
        for (int64_t py = k.y; py < (int64_t)k.y + k.h; py++) {
            const uint8_t *s0 = fx_pixel(src, sr.x + 2 * ((int64_t)k.x - x), sr.y + 2 * (py - y));
            const uint8_t *s1 = s0 + src->pitch;
            uint8_t *d = fx_pixel(c->s, k.x, py);
            for (int64_t px = 0; px < k.w; px++, s0 += 2 * bpp, s1 += 2 * bpp, d += bpp) {
                uint32_t a = fx_ld(s0, bpp), b = fx_ld(s0 + bpp, bpp), e = fx_ld(s1, bpp), f = fx_ld(s1 + bpp, bpp);
                uint32_t rb = (a & 0x00FF00FFu) + (b & 0x00FF00FFu) + (e & 0x00FF00FFu) + (f & 0x00FF00FFu) +
                              0x00020002u;
                uint32_t g = (a & 0x0000FF00u) + (b & 0x0000FF00u) + (e & 0x0000FF00u) + (f & 0x0000FF00u) +
                             0x00000200u;
                fx_st(d, bpp, (rb >> 2 & 0x00FF00FFu) | (g >> 2 & 0x0000FF00u));
            }
        }
        return;
    }
    for (int64_t py = k.y; py < (int64_t)k.y + k.h; py++)
        for (int64_t px = k.x; px < (int64_t)k.x + k.w; px++) {
            int64_t sx = sr.x + 2 * (px - x), sy = sr.y + 2 * (py - y);
            uint32_t p[4] = { fx_get(src, sx, sy), fx_get(src, sx + 1, sy), fx_get(src, sx, sy + 1),
                              fx_get(src, sx + 1, sy + 1) };
            uint32_t out = 0;
            for (int ch = 16; ch >= 0; ch -= 8) {
                uint32_t sum = 2;
                for (int n = 0; n < 4; n++)
                    sum += p[n] >> ch & 0xFF;
                out = out << 8 | (sum >> 2);
            }
            fx_put(c->s, px, py, out);
        }
}
