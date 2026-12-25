/* The oracle of tests/unit/test_ui_see_copy.c (1.6a R4, blend while
 * copying): kernel/display/ui_fx.c's ui_fx_round_compose and its pixel
 * rule fx_compose_px as R3-2 left them (commit cb05434), copied verbatim
 * with one change only: the names (r32_compose, r32_compose_px; their
 * continuation lines aligned to them). The
 * see-through after it is R3-2's own oracle, see_r3
 * (tests/unit/see_through_r3.h, which test_ui_see_fast proves equal to the
 * kernel's fast pass). The lower helpers (fx_corner_at, fx_shape,
 * fx_span_blit, fx_get, fx_put) are ui_fx.c's, unchanged by R4. Never
 * built into the kernel. */

/* One pixel of ui_fx_round_compose, by R1's rule (outside the corner
 * squares: copied from src, or left; inside: mixed from the save or the
 * canvas, then towards the border by the frame's coverage). */
static void r32_compose_px(const struct ui_canvas *c, struct rect r, int32_t R, struct rect in, int32_t Rin,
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

static void r32_compose(const struct ui_canvas *c, struct rect r, int32_t radius, int32_t edge,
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
            r32_compose_px(c, r, R, in, Rin, edge, border, src, x, y);
        if (x < mid1) {
            if (same)
                fx_span_blit(fx_pixel(c->s, x, y), fx_pixel(src, x - r.x, y - r.y), bpp, mid1 - x, ONE);
            else if (src)
                for (int64_t xx = x; xx < mid1; xx++)
                    fx_put(c->s, xx, y, fx_get(src, xx - r.x, y - r.y));
            x = mid1;
        }
        for (; x < xe; x++)
            r32_compose_px(c, r, R, in, Rin, edge, border, src, x, y);
    }
    if (!src && fx)
        fx->saved_r = 0;
}
