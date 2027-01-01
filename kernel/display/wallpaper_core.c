/*
 * The procedural wallpaper and the splash, the pure part (1.2 stage 8);
 * see wallpaper_core.h. Every step follows scripts/make-wallpaper.py's
 * (wallpaper(), splash_layout(), splash()), in the same order, with the
 * same roundings.
 */
#include "kernel/display/wallpaper_core.h"
#include "kernel/display/coverage_core.h"
#include "kernel/display/ui_trace.h"
#include "splash_data.h"            /* generated: build/gen/ (the Makefile) */

#define FB    8
#define ONE   256
#define HALF  128

/* The curves: centre x (per mille of W), y at the left and right edges
 * (per mille of H); make-wallpaper.py's CURVES. */
static const int32_t curves[WP_CURVES][3] = {
    { 1200, 1000, 400 }, { 1350, 1060, 600 }, { 1120, 560, 40 },
};

/* The logo's x extent in its units (kernel/logo.c's strokes with their
 * radius), and its height: 169 x 20 / 23 + 20, rounded up. */
#define LX0    (59 - SPLASH_LOGO_RX)
#define LX1    (229 + SPLASH_LOGO_RX)
#define LOGO_H 167

int64_t wp_fx(int64_t num, int64_t den)
{
    int64_t a = num < 0 ? -num : num;
    int64_t q = (a * ONE * 2 + den) / (2 * den);
    return num < 0 ? -q : q;
}

int64_t wp_mul(int64_t a, int64_t b)
{
    int64_t p = a * b;
    return p >= 0 ? (p + HALF) >> FB : -((-p + HALF) >> FB);
}

int64_t wp_div(int64_t a, int64_t b)
{
    uint64_t n = (uint64_t)(a < 0 ? -a : a) * ONE, d = (uint64_t)(b < 0 ? -b : b);
    uint64_t q = n / d, r = n % d;
    if (2 * r >= d)
        q++;
    return (a >= 0) == (b > 0) ? (int64_t)q : -(int64_t)q;
}

uint64_t wp_isqrt(uint64_t n)
{
    uint64_t r = 0, bit = 1ull << 62;
    while (bit > n)
        bit >>= 2;
    while (bit) {
        if (n >= r + bit) {
            n -= r + bit;
            r = (r >> 1) + bit;
        } else {
            r >>= 1;
        }
        bit >>= 2;
    }
    return r;
}

uint8_t wp_byte(int64_t v)
{
    int64_t q = v >> FB, r = v & (ONE - 1);
    if (r > HALF || (r == HALF && (q & 1)))
        q++;
    return (uint8_t)(q < 0 ? 0 : q > 255 ? 255 : q);
}

static struct wp_rgb rgb(uint32_t c)
{
    return (struct wp_rgb){ { (int64_t)(c >> 16 & 0xFF) << FB, (int64_t)(c >> 8 & 0xFF) << FB,
                              (int64_t)(c & 0xFF) << FB } };
}

static struct wp_rgb mix(struct wp_rgb a, struct wp_rgb b, int64_t t)
{
    for (int i = 0; i < 3; i++)
        a.c[i] += wp_mul(b.c[i] - a.c[i], t);
    return a;
}

static int64_t abs64(int64_t v)
{
    return v < 0 ? -v : v;
}

static uint32_t dpx(uint32_t dp, uint32_t s)
{
    return (dp * s + 2) / 4;
}

/* ---- Pixels ---- */

static uint8_t *pixel(struct surface *s, int64_t x, int64_t y)
{
    return s->pixels + (uint64_t)y * s->pitch + (uint64_t)x * s->bytes_per_pixel;
}

static void put(struct surface *s, int64_t x, int64_t y, uint8_t r, uint8_t g, uint8_t b)
{
    uint8_t *p = pixel(s, x, y);
    p[0] = b;
    p[1] = g;
    p[2] = r;
    if (s->bytes_per_pixel == 4)
        p[3] = 0;
}

/* The pixel's bytes mixed towards `c` by coverage a, rounded back. */
static void paint(struct surface *s, int64_t x, int64_t y, struct wp_rgb c, int64_t a)
{
    uint8_t *p = pixel(s, x, y);
    struct wp_rgb v = { { (int64_t)p[2] << FB, (int64_t)p[1] << FB, (int64_t)p[0] << FB } };
    v = mix(v, c, a);
    put(s, x, y, wp_byte(v.c[0]), wp_byte(v.c[1]), wp_byte(v.c[2]));
}

/* ---- The wallpaper ---- */

void wallpaper_setup(struct wallpaper *wp, uint32_t width, uint32_t height, uint32_t scale)
{
    wp->width = width;
    wp->height = height;
    wp->style = WP_STYLE_CURVES;
    wp->light_theme = false;            /* 1.6a S4b: the desktop sets it after the setup */
    wp->solid = 0;                      /* 1.6a S4c-2: likewise */
    wp->gx = wp->gy = wp->gr = 0;
    wp->deep = rgb(WP_BG_DEEP);
    wp->low = rgb(WP_BG_LOW);
    wp->base = rgb(WP_BG_BASE);
    wp->glow = rgb(WP_ACCENT_GLOW);
    wp->light = rgb(WP_ACCENT_LIGHT);
    wp->halo_w = (int64_t)dpx(40, scale) << FB;
    wp->core_r = 32 * (int64_t)scale;
    wp->ccx = width / 2;
    wp->ccy = (int64_t)height * 3 / 10;
    wp->rx = (int64_t)width * 3 / 5;
    wp->ry = height / 2;
    for (int i = 0; i < WP_CURVES; i++) {
        int64_t w = width, cx = w * curves[i][0] / 1000;
        int64_t yl = (int64_t)height * curves[i][1] / 1000, yr = (int64_t)height * curves[i][2] / 1000;
        int64_t cy = (cx * cx - (cx - w) * (cx - w) + yl * yl - yr * yr) / (2 * (yl - yr));
        wp->cx[i] = cx << FB;
        wp->cy[i] = cy << FB;
        wp->r[i] = (int64_t)wp_isqrt((uint64_t)(cx * cx + (cy - yl) * (cy - yl))) << FB;
    }
}

/* The columns of row y where curve i can reach (its halo, |distance - r|
 * < halo_w): |dx| from floor(sqrt(lo2)) - 1 to floor(sqrt(hi2)) + 1 on
 * either side of the centre, as pixel columns [x0, x1] and [x2, x3]. A
 * pixel outside them is left to the per-pixel test's verdict: none. */
static void curve_band(const struct wallpaper *wp, int i, int64_t py, int64_t span[4])
{
    int64_t dy = py - wp->cy[i], in = wp->r[i] - wp->halo_w, out = wp->r[i] + wp->halo_w;
    int64_t lo2 = (in > 0 ? in * in : 0) - dy * dy, hi2 = out * out - dy * dy;
    if (hi2 <= 0) {
        span[0] = span[2] = 1;
        span[1] = span[3] = 0;
        return;
    }
    int64_t a = lo2 > 0 ? (int64_t)wp_isqrt((uint64_t)lo2) - 1 : 0;
    int64_t b = (int64_t)wp_isqrt((uint64_t)hi2) + 1;
    if (a < 0)
        a = 0;
    /* A pixel's centre: x * 256 + 128 = cx + dx. */
    span[0] = ((wp->cx[i] - b - HALF) >> FB) - 1;
    span[1] = ((wp->cx[i] - a - HALF) >> FB) + 1;
    span[2] = ((wp->cx[i] + a - HALF) >> FB) - 1;
    span[3] = ((wp->cx[i] + b - HALF) >> FB) + 1;
}

/* 1.6a R1: the Glow's stops (t in 1/256, colour) and the 4 x 4 Bayer
 * matrix; make-wallpaper.py's GLOW_STOPS and BAYER. The stops stay here
 * until R3's palette v2 (decision Q5). */
static const uint32_t wp_glow_stops[2][3][2] = {
    { { 0, 0x16406Eu }, { 97, 0x0F2A4Au }, { 205, 0x0B1220u } },
    { { 0, 0xF6FAFFu }, { 97, 0xDCE8F7u }, { 205, 0xBDD0E8u } },       /* 1.6a S4b: Light */
};
static const uint8_t wp_bayer[4][4] = {
    { 0, 8, 2, 10 }, { 12, 4, 14, 6 }, { 3, 11, 1, 9 }, { 15, 7, 13, 5 },
};

void wallpaper_setup_glow(struct wallpaper *wp, uint32_t width, uint32_t height, uint32_t scale)
{
    wallpaper_setup(wp, width, height, scale);
    wp->style = WP_STYLE_GLOW;
    wp->gx = wp_fx(7 * (int64_t)width, 10);
    wp->gy = wp_fx(3 * (int64_t)height, 10);
    int64_t ey = ((int64_t)height << FB) - wp->gy;
    wp->gr = (int64_t)wp_isqrt((uint64_t)(wp->gx * wp->gx + ey * ey));
}

static void wp_glow_render(struct surface *s, const struct wallpaper *wp, struct rect r)
{
    const uint32_t (*st)[2] = wp_glow_stops[wp->light_theme ? 1 : 0];
    struct wp_rgb c0 = rgb(st[0][1]), c1 = rgb(st[1][1]), c2 = rgb(st[2][1]);
    int64_t t1 = st[1][0], t2 = st[2][0];
    for (int64_t y = r.y; y < (int64_t)r.y + r.h; y++) {
        int64_t ey = (y << FB) + HALF - wp->gy;
        for (int64_t x = r.x; x < (int64_t)r.x + r.w; x++) {
            int64_t ex = (x << FB) + HALF - wp->gx;
            int64_t t = wp_div((int64_t)wp_isqrt((uint64_t)(ex * ex + ey * ey)), wp->gr);
            struct wp_rgb c = t <= t1 ? mix(c0, c1, wp_div(t, t1))
                            : t <= t2 ? mix(c1, c2, wp_div(t - t1, t2 - t1)) : c2;
            int64_t d = (2 * (int64_t)wp_bayer[y & 3][x & 3] - 15) * 8;
            put(s, x, y, wp_byte(c.c[0] + d), wp_byte(c.c[1] + d), wp_byte(c.c[2] + d));
        }
    }
}

/* 1.6a S4c-2: the background colours (the Design Guide, section 19). */
static const uint32_t wp_solids[2][WP_SOLIDS] = {
    { 0x0B1220u, 0x16406Eu, 0x0F4440u, 0x3D3222u, 0x4A2A20u, 0x4A1F32u, 0x3B1F4Au, 0x2B3442u },
    { 0xC6D3E8u, 0xCFE0F4u, 0xCFE6DFu, 0xEFE6D6u, 0xF3DDD3u, 0xF3DAE2u, 0xE6DAF0u, 0xE2E6ECu },
};

uint32_t wallpaper_solid_rgb(bool light, uint32_t k)
{
    return wp_solids[light ? 1 : 0][k >= 1 && k <= WP_SOLIDS ? k - 1 : 0];
}

void wallpaper_render(struct surface *s, const struct wallpaper *wp, struct rect r)
{
    if (!rect_clip(&r, s->width, s->height))
        return;
    if (wp->solid) {
        surface_fill(s, r, wallpaper_solid_rgb(wp->light_theme, wp->solid));
        return;
    }
    if (wp->style == WP_STYLE_GLOW) {
        wp_glow_render(s, wp, r);
        return;
    }
    int64_t halo_a = wp_fx(30, 100), core_a = wp_fx(70, 100);
    for (int64_t y = r.y; y < (int64_t)r.y + r.h; y++) {
        struct wp_rgb row = mix(wp->deep, wp->low, wp_fx(y, (int64_t)wp->height - 1));
        int64_t dy = y - wp->ccy, qy = wp_div(dy * dy, wp->ry * wp->ry);
        int64_t py = (y << FB) + HALF;
        int64_t span[WP_CURVES][4];
        for (int i = 0; i < WP_CURVES; i++)
            curve_band(wp, i, py, span[i]);
        for (int64_t x = r.x; x < (int64_t)r.x + r.w; x++) {
            int64_t dx = x - wp->ccx;
            int64_t w = ONE - wp_div(dx * dx, wp->rx * wp->rx) - qy;
            struct wp_rgb c = w > 0 ? mix(row, wp->base, wp_mul(w, w)) : row;
            int64_t px = (x << FB) + HALF;
            for (int i = 0; i < WP_CURVES; i++) {
                if (!((x >= span[i][0] && x <= span[i][1]) || (x >= span[i][2] && x <= span[i][3])))
                    continue;
                int64_t ex = px - wp->cx[i], ey = py - wp->cy[i];
                int64_t d = abs64((int64_t)wp_isqrt((uint64_t)(ex * ex + ey * ey)) - wp->r[i]);
                if (d >= wp->halo_w)
                    continue;
                int64_t t = wp->halo_w - d;
                c = mix(c, wp->glow, wp_mul(halo_a, t * t / wp->halo_w * ONE / wp->halo_w));
                int64_t cov = wp->core_r + HALF - d;
                if (cov > 0)
                    c = mix(c, wp->light, wp_mul(core_a, cov < ONE ? cov : ONE));
            }
            put(s, x, y, wp_byte(c.c[0]), wp_byte(c.c[1]), wp_byte(c.c[2]));
        }
    }
}

/* ---- The splash ---- */

/* The capsules (strokes and dots) are covered by coverage_core.c's rule
 * (1.3 stage 3; until then this file had its own copy of it). */

bool splash_layout(struct splash_layout *l, uint32_t width, uint32_t height, uint32_t scale,
                   uint32_t cell_w, uint32_t cell_h)
{
    uint32_t s = scale;
    l->scale = s;
    l->cell_w = cell_w;
    l->cell_h = cell_h;
    l->ls = wp_fx(74 * (int64_t)s, 400);
    l->ts = wp_fx(23 * (int64_t)s, 40);
    int64_t logo_h = wp_mul(wp_fx(LOGO_H, 1), l->ls), cap_h = wp_mul(wp_fx(14, 1), l->ts);
    int64_t g1 = (int64_t)dpx(28, s) << FB, g2 = (int64_t)dpx(40, s) << FB;
    int64_t top = (((int64_t)height << FB) - (logo_h + g1 + cap_h + g2 + ((int64_t)cell_h << FB))) / 2;
    l->lox = wp_fx(width, 2) - wp_mul(wp_fx(LX0 + LX1, 2), l->ls);
    l->loy = top - wp_mul(wp_fx(23 * SPLASH_LOGO_RX, SPLASH_LOGO_RY) - wp_fx(SPLASH_LOGO_RX, 1), l->ls);
    l->title_y = top + logo_h + g1;
    l->r_title = wp_fx(25 * (int64_t)s, 40);
    l->r_os = wp_fx(125 * (int64_t)s, 400);
    l->track = wp_fx(6, 1);
    int64_t adv = 0;
    for (size_t i = 0; i < sizeof(splash_wm_glyphs) / sizeof(splash_wm_glyphs[0]); i++)
        adv += splash_wm_glyphs[i].advance + l->track;
    l->title_x = wp_fx(width, 2) - (wp_mul(adv, l->ts) - wp_mul(l->track, l->ts)) / 2;

    int64_t gap = dpx(6, s), spacing = dpx(8, s), tw = (int64_t)(sizeof(SPLASH_TEXT) - 1) * cell_w;
    int64_t total = tw + gap + 2 * spacing + dpx(3, s);
    if (top < 0 || total > (int64_t)width)
        return false;
    l->text_x = (int32_t)(((int64_t)width - total) / 2);
    l->text_y = (int32_t)((l->title_y + cap_h + g2) >> FB);
    l->rd = wp_fx(3 * (int64_t)s, 8);
    int64_t x0 = ((l->text_x + tw + gap) << FB) + l->rd;
    for (int i = 0; i < SPLASH_DOTS; i++)
        l->dot_x[i] = x0 + ((i * spacing) << FB);
    l->dot_y = ((int64_t)l->text_y << FB) + ((int64_t)cell_h << FB) * 11 / 16;
    int64_t bx0 = ((l->dot_x[0] - l->rd) >> FB) - 2, by0 = ((l->dot_y - l->rd) >> FB) - 2;
    int64_t bx1 = ((l->dot_x[SPLASH_DOTS - 1] + l->rd) >> FB) + 2, by1 = ((l->dot_y + l->rd) >> FB) + 2;
    l->dots_box = (struct rect){ (int32_t)bx0, (int32_t)by0, (int32_t)(bx1 - bx0 + 1), (int32_t)(by1 - by0 + 1) };
    /* The ready state: its line centred on the text line's row; its box
     * covers the text line, the dots' box and the ready line. */
    int64_t rw = (int64_t)(sizeof(SPLASH_READY_TEXT) - 1) * cell_w;
    if (rw > (int64_t)width)
        return false;
    l->ready_x = (int32_t)(((int64_t)width - rw) / 2);
    int64_t rx0 = l->text_x < l->ready_x ? l->text_x : l->ready_x;
    int64_t rx1 = bx1 + 1 > l->ready_x + rw ? bx1 + 1 : l->ready_x + rw;
    int64_t ry0 = l->text_y < by0 ? l->text_y : by0;
    int64_t ry1 = l->text_y + (int64_t)cell_h > by1 + 1 ? l->text_y + (int64_t)cell_h : by1 + 1;
    l->ready_box = (struct rect){ (int32_t)rx0, (int32_t)ry0, (int32_t)(rx1 - rx0), (int32_t)(ry1 - ry0) };
    return (int64_t)l->text_y + cell_h <= (int64_t)height;
}

/* 1.3 stage 3: the generated letters as a set (struct wp_text). */
const struct wp_text wp_wordmark = {
    splash_wm_glyphs, sizeof(splash_wm_glyphs) / sizeof(splash_wm_glyphs[0]), splash_wm_polys, splash_wm_points
};

/* Glyph g of a line at pen x: its segments' capsules, each through `fn`
 * (from its first to its last point; a one-point polyline is a dot). */
static void glyph_segments(const struct wp_line *l, size_t g, int64_t pen, int64_t r, uint32_t width,
                           uint32_t height, void (*fn)(const struct cov_capsule *, void *), void *arg)
{
    const struct wp_text *t = l->text;
    const struct wp_glyph *gl = &t->glyphs[g];
    for (uint32_t p = 0; p < gl->polys; p++) {
        const struct wp_poly *poly = &t->polys[gl->first_poly + p];
        for (uint32_t k = 0; k + 1 < poly->count || (k == 0 && poly->count == 1); k++) {
            const int16_t *a = t->points[poly->first + k];
            const int16_t *b = t->points[poly->first + (poly->count == 1 ? k : k + 1)];
            struct cov_capsule c;
            if (cov_capsule_setup(&c, pen + wp_mul(a[0], l->scale), l->top + wp_mul(a[1], l->scale),
                              pen + wp_mul(b[0], l->scale), l->top + wp_mul(b[1], l->scale), r, width, height))
                fn(&c, arg);
        }
    }
}

struct box {
    int64_t x0, y0, x1, y1;
    bool any;
};

static void grow_box(const struct cov_capsule *c, void *arg)
{
    struct box *b = arg;
    if (!b->any || c->bx0 < b->x0)
        b->x0 = c->bx0;
    if (!b->any || c->by0 < b->y0)
        b->y0 = c->by0;
    if (!b->any || c->bx1 > b->x1)
        b->x1 = c->bx1;
    if (!b->any || c->by1 > b->y1)
        b->y1 = c->by1;
    b->any = true;
}

struct cover {
    struct box box;
    uint16_t *cov;
};

/* The capsule's coverage, kept per pixel as the largest, over the part of
 * its box that lies in the cover's box (1.3 stage 3: that box may be
 * clipped; each pixel inside it gets the same value either way). */
static void add_cover(const struct cov_capsule *c, void *arg)
{
    struct cover *cv = arg;
    int64_t bw = cv->box.x1 - cv->box.x0 + 1;
    int64_t x0 = c->bx0 > cv->box.x0 ? c->bx0 : cv->box.x0, x1 = c->bx1 < cv->box.x1 ? c->bx1 : cv->box.x1;
    int64_t y0 = c->by0 > cv->box.y0 ? c->by0 : cv->box.y0, y1 = c->by1 < cv->box.y1 ? c->by1 : cv->box.y1;
    for (int64_t y = y0; y <= y1; y++)
        for (int64_t x = x0; x <= x1; x++) {
            int64_t a = cov_capsule_at(c, x, y);
            uint16_t *e = &cv->cov[(y - cv->box.y0) * bw + (x - cv->box.x0)];
            if (a > *e)
                *e = (uint16_t)a;
        }
}

static int64_t glyph_radius(const struct wp_line *l, size_t g)
{
    return g < l->n_first ? l->r_first : l->r_rest;
}

size_t wp_line_scratch(const struct wp_line *l, uint32_t width, uint32_t height)
{
    size_t most = 0;
    int64_t pen = l->pen;
    for (size_t g = 0; g < l->text->count; g++) {
        struct box b = { 0, 0, 0, 0, false };
        glyph_segments(l, g, pen, glyph_radius(l, g), width, height, grow_box, &b);
        if (b.any && (size_t)((b.x1 - b.x0 + 1) * (b.y1 - b.y0 + 1)) > most)
            most = (size_t)((b.x1 - b.x0 + 1) * (b.y1 - b.y0 + 1));
        pen += wp_mul(l->text->glyphs[g].advance + l->track, l->scale);
    }
    return most;
}

/* The splash's wordmark as a line: "MADIRE" heavier than "OS". */
static struct wp_line wordmark_line(const struct splash_layout *l)
{
    return (struct wp_line){ &wp_wordmark, l->title_x, l->title_y, l->ts, l->track, l->r_title, l->r_os, 6 };
}

size_t splash_scratch_entries(const struct splash_layout *l, uint32_t width, uint32_t height)
{
    struct wp_line line = wordmark_line(l);
    return wp_line_scratch(&line, width, height);
}

static bool in_clip(struct rect c, int64_t x, int64_t y)
{
    return x >= c.x && y >= c.y && x < (int64_t)c.x + c.w && y < (int64_t)c.y + c.h;
}

/* ---- 1.6a R1: the logo at every size (R-4) ---- */

uint32_t wp_logo_rgb(int step)
{
    const uint8_t *v = splash_logo_dac[step < 0 ? 0 : step > 5 ? 5 : step];
    uint32_t r = (uint32_t)(v[0] << 2 | v[0] >> 4), g = (uint32_t)(v[1] << 2 | v[1] >> 4);
    uint32_t b = (uint32_t)(v[2] << 2 | v[2] >> 4);
    return r << 16 | g << 8 | b;
}

/* Stroke k's x extent with the radius, in logo units (logo.c's lo, hi). */
static void wp_logo_span(int k, int32_t *lo, int32_t *hi)
{
    const int32_t *st = splash_logo_strokes[k];
    *lo = (st[0] < st[2] ? st[0] : st[2]) - SPLASH_LOGO_RX;
    *hi = (st[0] > st[2] ? st[0] : st[2]) + SPLASH_LOGO_RX;
}

int wp_logo_step(int k, int64_t x, int64_t lox, int64_t ls)
{
    int32_t lo, hi;
    wp_logo_span(k, &lo, &hi);
    int64_t u = wp_div((x << FB) + HALF - lox, ls);
    int64_t step = (u - ((int64_t)lo << FB)) * 6 / (((int64_t)hi - lo + 1) << FB);
    return u < ((int64_t)lo << FB) ? 0 : step > 5 ? 5 : (int)step;
}

void wp_logo_native(uint8_t out[WP_LOGO_ROWS][WP_LOGO_COLS])
{
    for (int y = 0; y < WP_LOGO_ROWS; y++)
        for (int x = 0; x < WP_LOGO_COLS; x++)
            out[y][x] = WP_LOGO_EMPTY;
    for (int k = 0; k < 4; k++) {
        const int32_t *st = splash_logo_strokes[k];
        int32_t lo, hi;
        wp_logo_span(k, &lo, &hi);
        int64_t x1 = st[0], y1 = st[1] * SPLASH_LOGO_RX / SPLASH_LOGO_RY;
        int64_t x2 = st[2], y2 = st[3] * SPLASH_LOGO_RX / SPLASH_LOGO_RY;
        int64_t dx = x2 - x1, dy = y2 - y1, l2 = dx * dx + dy * dy, r2 = SPLASH_LOGO_RX * SPLASH_LOGO_RX;
        for (int y = 0; y < WP_LOGO_ROWS; y++)
            for (int x = 0; x < WP_LOGO_COLS; x++) {
                int64_t px = x * 8 + 4, py = (y * 8 + 4) * SPLASH_LOGO_RX / SPLASH_LOGO_RY;
                int64_t ax = px - x1, ay = py - y1, dot = ax * dx + ay * dy;
                bool in;
                if (dot <= 0)
                    in = ax * ax + ay * ay <= r2;
                else if (dot >= l2)
                    in = (px - x2) * (px - x2) + (py - y2) * (py - y2) <= r2;
                else
                    in = (ax * dy - ay * dx) * (ax * dy - ay * dx) <= r2 * l2;
                if (in) {
                    int64_t step = (px - lo) * 6 / (hi - lo + 1);
                    out[y][x] = (uint8_t)(step < 0 ? 0 : step > 5 ? 5 : step);
                }
            }
    }
}

void wp_glow_logo_place(uint32_t width, uint32_t height, int64_t *lox, int64_t *loy, int64_t *ls)
{
    *ls = wp_fx(6 * (int64_t)height, 10 * LOGO_H);
    int64_t logo_h = wp_mul(wp_fx(LOGO_H, 1), *ls);
    int64_t top = (((int64_t)height << FB) - logo_h) / 2;
    *lox = wp_fx(58 * (int64_t)width, 100) - wp_mul(wp_fx(LX0 + LX1, 2), *ls);
    *loy = top - wp_mul(wp_fx(23 * SPLASH_LOGO_RX, SPLASH_LOGO_RY) - wp_fx(SPLASH_LOGO_RX, 1), *ls);
}

void wp_logo_draw(struct surface *s, struct rect clip, int64_t lox, int64_t loy, int64_t ls)
{
    wp_logo_paint(s, clip, lox, loy, ls, ONE);
}

/* 1.6a S4b: stroke k's colour at pixel column x with no steps (the rule of
 * wp_logo_paint_smooth in wallpaper_core.h). */
static struct wp_rgb wp_logo_smooth(int k, int64_t x, int64_t lox, int64_t ls)
{
    int32_t lo, hi;
    wp_logo_span(k, &lo, &hi);
    int64_t u = wp_div((x << FB) + HALF - lox, ls);
    int64_t q = (u - ((int64_t)lo << FB)) * 6 / ((int64_t)hi - lo + 1) - HALF;
    if (q <= 0)
        return rgb(wp_logo_rgb(0));
    if (q >= 5 * ONE)
        return rgb(wp_logo_rgb(5));
    int i = (int)(q >> FB);
    return mix(rgb(wp_logo_rgb(i)), rgb(wp_logo_rgb(i + 1)), q - ((int64_t)i << FB));
}

static void wp_logo_strokes(struct surface *s, struct rect clip, int64_t lox, int64_t loy, int64_t ls,
                            int64_t opacity, bool smooth)
{
    if (!rect_clip(&clip, s->width, s->height) || opacity <= 0)
        return;
    for (int i = 0; i < 4; i++) {
        const int32_t *st = splash_logo_strokes[i];
        struct cov_capsule c;
        if (!cov_capsule_setup(&c, lox + st[0] * ls,
                           loy + wp_mul(wp_fx(st[1] * SPLASH_LOGO_RX, SPLASH_LOGO_RY), ls),
                           lox + st[2] * ls,
                           loy + wp_mul(wp_fx(st[3] * SPLASH_LOGO_RX, SPLASH_LOGO_RY), ls),
                           SPLASH_LOGO_RX * ls, s->width, s->height))
            continue;
        for (int64_t y = c.by0; y <= c.by1; y++)
            for (int64_t x = c.bx0; x <= c.bx1; x++) {
                if (!in_clip(clip, x, y))
                    continue;
                int64_t a = cov_capsule_at(&c, x, y);
                if (opacity != ONE)
                    a = wp_mul(a, opacity);
                if (!a)
                    continue;
                struct wp_rgb col = smooth ? wp_logo_smooth(i, x, lox, ls)
                                           : rgb(wp_logo_rgb(wp_logo_step(i, x, lox, ls)));
                UI_TRACE_PAIR(UI_TRACE_LOGO, (uint32_t)wp_byte(col.c[0]) << 16 | (uint32_t)wp_byte(col.c[1]) << 8 |
                              (uint32_t)wp_byte(col.c[2]), surface_get(s, (uint32_t)x, (uint32_t)y));
                paint(s, x, y, col, a);
            }
    }
}

void wp_logo_paint(struct surface *s, struct rect clip, int64_t lox, int64_t loy, int64_t ls,
                   int64_t opacity)
{
    wp_logo_strokes(s, clip, lox, loy, ls, opacity, false);
}

void wp_logo_paint_smooth(struct surface *s, struct rect clip, int64_t lox, int64_t loy, int64_t ls,
                          int64_t opacity)
{
    wp_logo_strokes(s, clip, lox, loy, ls, opacity, true);
}

/* A text line at (x, y): the font's set pixels in text.muted, opaque. */
static void draw_line(struct surface *s, const struct font *f, const char *t, int32_t x0, int32_t y0)
{
    uint32_t muted = WP_TEXT_MUTED;
    for (uint32_t i = 0; t[i]; i++) {
        const uint8_t *glyph = f->bits + (uint32_t)(uint8_t)t[i] * f->height * f->row_bytes;
        for (uint32_t y = 0; y < f->height; y++)
            for (uint32_t x = 0; x < f->width; x++)
                if (glyph[y * f->row_bytes + (x >> 3)] & (0x80u >> (x & 7)))
                    put(s, x0 + (int64_t)(i * f->width + x), y0 + (int64_t)y,
                        (uint8_t)(muted >> 16), (uint8_t)(muted >> 8), (uint8_t)muted);
    }
}

bool wp_line_draw(struct surface *s, struct rect clip, const struct wp_line *l, uint32_t rgb_colour,
                  uint16_t *scratch, size_t entries)
{
    bool all = true;
    struct wp_rgb text = rgb(rgb_colour);
    if (!rect_clip(&clip, s->width, s->height))
        return true;
    int64_t pen = l->pen;
    for (size_t g = 0; g < l->text->count; g++) {
        struct cover cv = { { 0, 0, 0, 0, false }, scratch };
        int64_t r = glyph_radius(l, g), at = pen;
        glyph_segments(l, g, pen, r, s->width, s->height, grow_box, &cv.box);
        pen += wp_mul(l->text->glyphs[g].advance + l->track, l->scale);
        if (!cv.box.any)
            continue;
        /* Only the part inside the clip (1.3 stage 3). */
        if (cv.box.x0 < clip.x)
            cv.box.x0 = clip.x;
        if (cv.box.y0 < clip.y)
            cv.box.y0 = clip.y;
        if (cv.box.x1 > (int64_t)clip.x + clip.w - 1)
            cv.box.x1 = (int64_t)clip.x + clip.w - 1;
        if (cv.box.y1 > (int64_t)clip.y + clip.h - 1)
            cv.box.y1 = (int64_t)clip.y + clip.h - 1;
        if (cv.box.x0 > cv.box.x1 || cv.box.y0 > cv.box.y1)
            continue;
        size_t bw = (size_t)(cv.box.x1 - cv.box.x0 + 1), n = bw * (size_t)(cv.box.y1 - cv.box.y0 + 1);
        if (n > entries) {
            all = false;
            continue;
        }
        for (size_t i = 0; i < n; i++)
            scratch[i] = 0;
        glyph_segments(l, g, at, r, s->width, s->height, add_cover, &cv);
        for (int64_t y = cv.box.y0; y <= cv.box.y1; y++)
            for (int64_t x = cv.box.x0; x <= cv.box.x1; x++) {
                uint16_t a = scratch[(size_t)(y - cv.box.y0) * bw + (size_t)(x - cv.box.x0)];
                if (a) {
                    /* 1.3 stage 4a: a host tool's contrast record (ui_trace.h). */
                    UI_TRACE_PAIR(UI_TRACE_TEXT, rgb_colour, surface_get(s, (uint32_t)x, (uint32_t)y));
                    paint(s, x, y, text, a);
                }
            }
    }
    return all;
}

bool splash_draw(struct surface *s, const struct splash_layout *l, const struct font *f,
                 uint16_t *scratch, size_t entries)
{
    struct rect all = { 0, 0, (int32_t)s->width, (int32_t)s->height };
    wp_logo_draw(s, all, l->lox, l->loy, l->ls);
    struct wp_line line = wordmark_line(l);
    bool done = wp_line_draw(s, all, &line, WP_TEXT, scratch, entries);
    draw_line(s, f, SPLASH_TEXT, l->text_x, l->text_y);
    return done;
}

void splash_draw_ready(struct surface *s, const struct splash_layout *l, const struct font *f,
                       const struct wallpaper *wp)
{
    wallpaper_render(s, wp, l->ready_box);
    draw_line(s, f, SPLASH_READY_TEXT, l->ready_x, l->text_y);
}

void splash_draw_dots(struct surface *s, const struct splash_layout *l, uint32_t phase)
{
    struct wp_rgb lit = rgb(WP_TEXT), dim = rgb(WP_SURFACE_ACTIVE);
    for (uint32_t i = 0; i < SPLASH_DOTS; i++) {
        struct cov_capsule c;
        if (!cov_capsule_setup(&c, l->dot_x[i], l->dot_y, l->dot_x[i], l->dot_y, l->rd, s->width, s->height))
            continue;
        for (int64_t y = c.by0; y <= c.by1; y++)
            for (int64_t x = c.bx0; x <= c.bx1; x++) {
                int64_t a = cov_capsule_at(&c, x, y);
                if (a)
                    paint(s, x, y, i < phase ? lit : dim, a);
            }
    }
}
