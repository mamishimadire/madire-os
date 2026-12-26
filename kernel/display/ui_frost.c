/*
 * The frosted copy of the wallpaper (1.6a R4-2); see ui_frost.h.
 */
#include "kernel/display/ui_frost.h"

#define FROST_BOX (2 * UI_FROST_RADIUS + 1)

static uint64_t frost_align8(uint64_t n)
{
    return (n + 7u) & ~(uint64_t)7u;
}

static uint64_t frost_cells_of(uint32_t n, uint32_t s)
{
    return ((uint64_t)n + s - 1u) / s;
}

uint64_t ui_frost_bytes(uint32_t w, uint32_t h, uint32_t s)
{
    if (w == 0 || h == 0 || w > UI_FROST_MAX_SIDE || h > UI_FROST_MAX_SIDE || s == 0 || s > 64)
        return 0;
    uint64_t cw = frost_cells_of(w, s), ch = frost_cells_of(h, s);
    uint64_t line = (w > ch ? w : ch) * 4u;
    return frost_align8(cw * ch * 4u) + frost_align8((uint64_t)w * 4u) + frost_align8(cw * 6u) + frost_align8(line);
}

/* Pixel x's (cell, weight) along an axis of cn cells of s pixels. */
static uint32_t frost_axis(int32_t x, int32_t s, int32_t cn)
{
    int32_t num = 2 * x + 1 - s, den = 2 * s;
    if (num <= 0)
        return 0;
    int32_t i = num / den;
    if (i >= cn - 1)
        return (uint32_t)(cn - 1) << 8;
    return (uint32_t)i << 8 | (uint32_t)((num - den * i) * 256 / den);
}

/* One box pass over n cells at p, stride apart; tmp holds n cells. */
static void frost_box(uint32_t *p, int32_t n, int32_t stride, uint32_t *tmp)
{
    for (int32_t i = 0; i < n; i++)
        tmp[i] = p[(int64_t)i * stride];
    uint32_t r = 0, g = 0, b = 0;
    for (int32_t k = -UI_FROST_RADIUS; k <= UI_FROST_RADIUS; k++) {
        uint32_t c = tmp[k < 0 ? 0 : k >= n ? n - 1 : k];
        r += c >> 16 & 0xFFu;
        g += c >> 8 & 0xFFu;
        b += c & 0xFFu;
    }
    for (int32_t i = 0; i < n; i++) {
        p[(int64_t)i * stride] = ((r + FROST_BOX / 2) / FROST_BOX) << 16 | ((g + FROST_BOX / 2) / FROST_BOX) << 8 |
                                 (b + FROST_BOX / 2) / FROST_BOX;
        int32_t in = i + UI_FROST_RADIUS + 1, out = i - UI_FROST_RADIUS;
        uint32_t a = tmp[in >= n ? n - 1 : in], o = tmp[out < 0 ? 0 : out];
        r += (a >> 16 & 0xFFu) - (o >> 16 & 0xFFu);
        g += (a >> 8 & 0xFFu) - (o >> 8 & 0xFFu);
        b += (a & 0xFFu) - (o & 0xFFu);
    }
}

static uint32_t frost_sat1(uint32_t v, int64_t lum)
{
    int64_t num = 1000 * (int64_t)v * UI_FROST_SAT - (UI_FROST_SAT - 1000) * lum + 500000;
    if (num < 0)
        return 0;
    int64_t q = num / 1000000;
    return q > 255 ? 255u : (uint32_t)q;
}

static uint32_t frost_saturate(uint32_t c)
{
    uint32_t r = c >> 16 & 0xFFu, g = c >> 8 & 0xFFu, b = c & 0xFFu;
    int64_t lum = 213 * (int64_t)r + 715 * (int64_t)g + 72 * (int64_t)b;
    return frost_sat1(r, lum) << 16 | frost_sat1(g, lum) << 8 | frost_sat1(b, lum);
}

bool ui_frost_build(struct ui_frost *f, void *mem, uint64_t bytes, const struct surface *wall, uint32_t s)
{
    f->cells = 0;
    f->col = 0;
    f->vrow = 0;
    f->line = 0;
    f->w = f->h = f->cw = f->ch = f->s = 0;
    if (!wall || !mem || (wall->bytes_per_pixel != 4 && wall->bytes_per_pixel != 3))
        return false;
    uint64_t need = ui_frost_bytes(wall->width, wall->height, s);
    if (need == 0 || bytes < need)
        return false;                   /* the size guard: nothing written */
    int32_t w = (int32_t)wall->width, h = (int32_t)wall->height, si = (int32_t)s;
    int32_t cw = (int32_t)frost_cells_of(wall->width, s), ch = (int32_t)frost_cells_of(wall->height, s);
    uint8_t *m = mem;
    uint32_t *cells = (uint32_t *)(void *)m;
    m += frost_align8((uint64_t)cw * (uint64_t)ch * 4u);
    uint32_t *col = (uint32_t *)(void *)m;
    m += frost_align8((uint64_t)w * 4u);
    uint16_t *vrow = (uint16_t *)(void *)m;
    m += frost_align8((uint64_t)cw * 6u);
    uint8_t *line = m;
    uint32_t bpp = wall->bytes_per_pixel;

    /* 1. the cells: rounded means of their real pixels */
    for (int32_t cy = 0; cy < ch; cy++) {
        int32_t y0 = cy * si, y1 = y0 + si < h ? y0 + si : h;
        for (int32_t cx = 0; cx < cw; cx++) {
            int32_t x0 = cx * si, x1 = x0 + si < w ? x0 + si : w;
            uint32_t r = 0, g = 0, b = 0, n = (uint32_t)((x1 - x0) * (y1 - y0));
            for (int32_t y = y0; y < y1; y++) {
                const uint8_t *p = wall->pixels + (uint64_t)(uint32_t)y * wall->pitch + (uint64_t)(uint32_t)x0 * bpp;
                for (int32_t x = x0; x < x1; x++, p += bpp) {
                    b += p[0];
                    g += p[1];
                    r += p[2];
                }
            }
            cells[(int64_t)cy * cw + cx] = ((r + n / 2) / n) << 16 | ((g + n / 2) / n) << 8 | (b + n / 2) / n;
        }
    }
    /* 2. the blur: rows, then columns, three times */
    uint32_t *tmp = (uint32_t *)(void *)line;
    for (int pass = 0; pass < UI_FROST_PASSES; pass++) {
        for (int32_t cy = 0; cy < ch; cy++)
            frost_box(cells + (int64_t)cy * cw, cw, 1, tmp);
        for (int32_t cx = 0; cx < cw; cx++)
            frost_box(cells + cx, ch, cw, tmp);
    }
    /* 3. the saturation */
    for (int64_t i = 0; i < (int64_t)cw * ch; i++)
        cells[i] = frost_saturate(cells[i]);
    /* 4. the columns' table (the rows' is worked out per row) */
    for (int32_t x = 0; x < w; x++)
        col[x] = frost_axis(x, si, cw);

    f->cells = cells;
    f->col = col;
    f->vrow = vrow;
    f->line = line;
    f->w = w;
    f->h = h;
    f->cw = cw;
    f->ch = ch;
    f->s = si;
    return true;
}

static const uint8_t *frost_row(const struct ui_backdrop *bd, int32_t y, int32_t x0, int32_t x1)
{
    const struct ui_frost *f = bd->ctx;
    uint32_t ay = frost_axis(y, f->s, f->ch);
    int32_t i = (int32_t)(ay >> 8), fy = (int32_t)(ay & 0xFFu), i2 = i + 1 < f->ch ? i + 1 : i;
    const uint32_t *ra = f->cells + (int64_t)i * f->cw, *rb = f->cells + (int64_t)i2 * f->cw;
    int32_t j0 = (int32_t)(f->col[x0] >> 8), j1 = (int32_t)(f->col[x1 - 1] >> 8);
    if (j1 + 1 < f->cw)
        j1++;
    uint16_t *v = f->vrow;
    for (int32_t j = j0; j <= j1; j++) {
        uint32_t a = ra[j], b = rb[j];
        v[3 * j + 0] = (uint16_t)((a & 0xFFu) * (uint32_t)(256 - fy) + (b & 0xFFu) * (uint32_t)fy);
        v[3 * j + 1] = (uint16_t)((a >> 8 & 0xFFu) * (uint32_t)(256 - fy) + (b >> 8 & 0xFFu) * (uint32_t)fy);
        v[3 * j + 2] = (uint16_t)((a >> 16 & 0xFFu) * (uint32_t)(256 - fy) + (b >> 16 & 0xFFu) * (uint32_t)fy);
    }
    uint8_t *out = f->line + (uint64_t)(uint32_t)x0 * 4u, *o = out;
    for (int32_t x = x0; x < x1; x++, o += 4) {
        uint32_t t = f->col[x];
        int32_t j = (int32_t)(t >> 8), j2 = j + 1 < f->cw ? j + 1 : j;
        uint32_t fx = t & 0xFFu, gx = 256u - fx;
        const uint16_t *p = v + 3 * j, *q = v + 3 * j2;
        o[0] = (uint8_t)((p[0] * gx + q[0] * fx + 32768u) >> 16);
        o[1] = (uint8_t)((p[1] * gx + q[1] * fx + 32768u) >> 16);
        o[2] = (uint8_t)((p[2] * gx + q[2] * fx + 32768u) >> 16);
        o[3] = 0;
    }
    return out;
}

void ui_frost_backdrop(struct ui_backdrop *bd, const struct ui_frost *f)
{
    bd->row = frost_row;
    bd->ctx = f;
    bd->w = f ? f->w : 0;
    bd->h = f ? f->h : 0;
    bd->bpp = 4;
}
