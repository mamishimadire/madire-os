/* The oracle of tests/unit/test_ui_see_fast.c: kernel/display/ui_window.c's
 * ui_window_see_through as R3-2 first wrote it (one pixel at a time through
 * surface_get and surface_put), copied verbatim with two changes only: the
 * name, and the mix's strength `alpha` as a parameter where the code had
 * UI_WINDOW_SEE_A. Never built into the kernel. */
static void see_r3(const struct ui_canvas *c, struct rect r, uint32_t s, const struct surface *wall, int64_t alpha)
{
    struct rect a = ui_rect_intersect(c->clip, r);
    if (!wall || !rect_clip(&a, wall->width, wall->height))
        return;
    uint32_t win = ui_col(UI_C_SURFACE_WINDOW), side = ui_col(UI_C_SURFACE_SIDE);
    int32_t R = ui_window_fx_radius(s);
    if (R > r.w / 2)
        R = r.w / 2;
    if (R > r.h / 2)
        R = r.h / 2;
    for (int32_t y = a.y; y < a.y + a.h; y++) {
        int32_t j = y < r.y + R ? y - r.y : y >= r.y + r.h - R ? r.y + r.h - 1 - y : -1;
        for (int32_t x = a.x; x < a.x + a.w; x++) {
            if (j >= 0) {
                int32_t i = x < r.x + R ? x - r.x : x >= r.x + r.w - R ? r.x + r.w - 1 - x : -1;
                if (i >= 0 && ui_fx_corner(R, i, j) < 256)
                    continue;               /* outside the shape, or its edge */
            }
            uint32_t p = surface_get(c->s, (uint32_t)x, (uint32_t)y);
            if (p == win || p == side)
                surface_put(c->s, (uint32_t)x, (uint32_t)y,
                            ui_mix(surface_get(wall, (uint32_t)x, (uint32_t)y), p, alpha));
        }
    }
}
