#ifndef MADIRE_TESTS_UNIT_SURFACE_BLIT_R2_H
#define MADIRE_TESTS_UNIT_SURFACE_BLIT_R2_H

/*
 * The oracle of tests/unit/test_blit_fast.c (1.6a R3; the owner's go on
 * R3's pre-code report, 25 Dec 2026): 1.6a R2's surface_fill and
 * surface_blit of kernel/display/surface_core.c (commit 99afbfa), with the
 * three helpers they call, copied verbatim, test only, never built into
 * the kernel. Each name the file defines is renamed mechanically:
 * <name> -> sbr_<name> (surface_fill -> sbr_surface_fill, pixel_at ->
 * sbr_pixel_at, ...); nothing else changed, so R3's grouped copies are
 * compared with R2's own code. Include it after
 * kernel/display/surface_core.c (rect_clip, unchanged since 1.2).
 */

static uint8_t *sbr_pixel_at(const struct surface *s, uint32_t x, uint32_t y)
{
    return s->pixels + (uint64_t)y * s->pitch + (uint64_t)x * s->bytes_per_pixel;
}

static uint32_t sbr_read_pixel(const uint8_t *p)
{
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16;
}

static void sbr_write_pixel(uint8_t *p, uint32_t bytes_per_pixel, uint32_t rgb)
{
    p[0] = (uint8_t)rgb;
    p[1] = (uint8_t)(rgb >> 8);
    p[2] = (uint8_t)(rgb >> 16);
    if (bytes_per_pixel == 4)
        p[3] = 0;
}

static void sbr_surface_fill(struct surface *s, struct rect r, uint32_t rgb)
{
    if (!rect_clip(&r, s->width, s->height))
        return;
    rgb &= 0xFFFFFFu;
    for (int32_t y = 0; y < r.h; y++) {
        uint8_t *p = sbr_pixel_at(s, (uint32_t)r.x, (uint32_t)(r.y + y));
        if (s->bytes_per_pixel == 4) {
            /* One aligned store per pixel when the row allows it. */
            if (((uintptr_t)p & 3) == 0) {
                uint32_t *q = (uint32_t *)(void *)p;
                for (int32_t x = 0; x < r.w; x++)
                    q[x] = rgb;
                continue;
            }
        }
        for (int32_t x = 0; x < r.w; x++, p += s->bytes_per_pixel)
            sbr_write_pixel(p, s->bytes_per_pixel, rgb);
    }
}

static void sbr_surface_blit(struct surface *dst, int32_t dx, int32_t dy, const struct surface *src,
                             int32_t sx, int32_t sy, int32_t w, int32_t h)
{
    /* Clip against the source first, moving the destination with it. */
    struct rect s = { sx, sy, w, h };
    if (!rect_clip(&s, src->width, src->height))
        return;
    int64_t ddx = (int64_t)dx + ((int64_t)s.x - sx), ddy = (int64_t)dy + ((int64_t)s.y - sy);
    /* Then against the destination, moving the source with it. */
    int64_t x0 = ddx, y0 = ddy, x1 = ddx + s.w, y1 = ddy + s.h;
    if (x0 < 0)
        x0 = 0;
    if (y0 < 0)
        y0 = 0;
    if (x1 > (int64_t)dst->width)
        x1 = dst->width;
    if (y1 > (int64_t)dst->height)
        y1 = dst->height;
    if (x0 >= x1 || y0 >= y1)
        return;
    uint32_t cw = (uint32_t)(x1 - x0), ch = (uint32_t)(y1 - y0);
    uint32_t fx = (uint32_t)(s.x + (x0 - ddx)), fy = (uint32_t)(s.y + (y0 - ddy));
    bool words = dst->bytes_per_pixel == 4 && src->bytes_per_pixel == 4;
    for (uint32_t y = 0; y < ch; y++) {
        uint8_t *d = sbr_pixel_at(dst, (uint32_t)x0, (uint32_t)y0 + y);
        const uint8_t *p = sbr_pixel_at(src, fx, fy + y);
        if (words && ((uintptr_t)d & 3) == 0 && ((uintptr_t)p & 3) == 0) {
            uint32_t *dw = (uint32_t *)(void *)d;
            const uint32_t *sw = (const uint32_t *)(const void *)p;
            for (uint32_t x = 0; x < cw; x++)
                dw[x] = sw[x] & 0xFFFFFFu;
            continue;
        }
        for (uint32_t x = 0; x < cw; x++, d += dst->bytes_per_pixel, p += src->bytes_per_pixel)
            sbr_write_pixel(d, dst->bytes_per_pixel, sbr_read_pixel(p));
    }
}

#endif
