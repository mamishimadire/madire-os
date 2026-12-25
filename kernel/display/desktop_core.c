/*
 * The desktop's pictures and its memory plan, the pure part (1.3 stage 3);
 * see desktop_core.h.
 */
#include "kernel/display/desktop_core.h"
#include "kernel/display/fbinfo_core.h"
#include "kernel/display/ui_draw.h"
#include "kernel/display/ui_fx.h"
#include "kernel/display/ui_icon.h"
#include "kernel/display/ui_rect.h"
#include "kernel/display/ui_theme.h"
#include "kernel/display/ui_trace.h"

#define FB   8
#define PAGE 4096u

bool desktop_layout(struct desktop_layout *l, uint32_t width, uint32_t height, uint32_t scale,
                    const struct font *f)
{
    struct splash_layout sl;
    int32_t bar = ui_px(40, scale);
    l->width = width;
    l->height = height;
    l->scale = scale;
    l->font = f;
    bool laid = splash_layout(&sl, width, height, scale, f->width, f->height);
    wp_glow_logo_place(width, height, &l->lox, &l->loy, &l->ls);    /* 1.6a R1: the faint logo */

    l->bar = (struct rect){ 0, (int32_t)height - bar, (int32_t)width, bar };
    l->bar_edge = (struct rect){ 0, (int32_t)height - bar, (int32_t)width, ui_px(1, scale) };
    l->m_cell = (struct rect){ 0, (int32_t)height - bar, bar, bar };
    int32_t in = ui_px(4, scale), top = l->bar_edge.y + l->bar_edge.h;
    l->m_edge = (struct rect){ l->m_cell.x + in, top + in, l->m_cell.w - 2 * in,
                               l->m_cell.y + l->m_cell.h - top - 2 * in };
    l->m_px = ui_px(24, scale);
    l->m_x = l->m_cell.x + (bar - l->m_px) / 2;
    l->m_y = l->m_cell.y + (bar - l->m_px) / 2;
    desktop_layout_clock(l, f);

    /* The logo's bottom (its height, 167 units) above the taskbar. */
    int64_t logo_bottom = sl.title_y - ((int64_t)ui_px(28, scale) << FB);
    return laid && logo_bottom <= ((int64_t)l->bar.y << FB) &&
           l->clock_box.x > l->m_cell.x + l->m_cell.w && l->clock_box.y >= l->bar_edge.y + l->bar_edge.h;
}

void desktop_layout_clock(struct desktop_layout *l, const struct font *f)
{
    int32_t digit = 0, bar = l->bar.h;
    for (char d = '0'; d <= '9'; d++) {
        int32_t w = ui_text_width_n(f, &d, 1);
        if (w > digit)
            digit = w;
    }
    int32_t clock_w = 4 * digit + ui_text_width_n(f, ":", 1);
    l->font = f;
    l->clock_box = (struct rect){ (int32_t)l->width - ui_px(16, l->scale) - clock_w,
                                  (int32_t)l->height - bar + (bar - f->height) / 2, clock_w, f->height };
}

struct rect desktop_clock_damage(const struct desktop_layout *l)
{
    int32_t x = l->clock_box.x - ui_px(8, l->scale);
    return (struct rect){ x, l->bar.y, (int32_t)l->width - x, l->bar.h };
}

bool desktop_clock_held(bool desktop_test, bool clockrun)
{
    return desktop_test && !clockrun;
}

void desktop_draw_background(struct surface *s, const struct desktop_layout *l, const struct wallpaper *wp,
                             struct rect clip)
{
    struct ui_canvas c;
    ui_canvas_init(&c, s);
    ui_canvas_clip(&c, clip);
    if (ui_rect_empty(c.clip))
        return;
    wallpaper_render(s, wp, c.clip);
    wp_logo_paint(s, c.clip, l->lox, l->loy, l->ls, WP_GLOW_LOGO_OPACITY);     /* 1.6a R1: faint */
}

void desktop_draw_taskbar(struct surface *s, const struct desktop_layout *l, struct rect clip,
                          const char *clock)
{
    desktop_draw_taskbar_m(s, l, clip, clock, UI_M_NORMAL);
}

/* The colour under (x, y) before a mark is drawn there, for the trace
 * (ui_trace.h). */
static void dcore_trace(const struct surface *s, int kind, uint32_t rgb, int64_t x, int64_t y)
{
#ifdef UI_TRACE
    if (x >= 0 && y >= 0 && x < s->width && y < s->height)
        UI_TRACE_PAIR(kind, rgb, surface_get(s, (uint32_t)x, (uint32_t)y));
#else
    (void)s;
    (void)kind;
    (void)rgb;
    (void)x;
    (void)y;
#endif
}

void desktop_draw_taskbar_m(struct surface *s, const struct desktop_layout *l, struct rect clip,
                            const char *clock, enum ui_m_state m)
{
    struct ui_canvas c;
    ui_canvas_init(&c, s);
    ui_canvas_clip(&c, clip);
    if (ui_rect_empty(c.clip))
        return;
    /* 1.6a R1 (decision Q2): translucent, over what the layers below drew. */
    struct rect body = { l->bar.x, l->bar_edge.y + l->bar_edge.h, l->bar.w, l->bar.h - l->bar_edge.h };
    ui_fill_alpha(&c, body, ui_col(UI_C_SURFACE_BAR), DESKTOP_BAR_ALPHA);
    ui_fill_alpha(&c, l->bar_edge, ui_col(UI_C_SURFACE_BAR_EDGE), DESKTOP_BAR_ALPHA);
    if (m != UI_M_NORMAL) {
        int32_t top = l->bar_edge.y + l->bar_edge.h;
        struct rect cell = { l->m_cell.x, top, l->m_cell.w, l->m_cell.y + l->m_cell.h - top };
        dcore_trace(s, m == UI_M_HOVER ? UI_TRACE_CARRIED_POINTER : UI_TRACE_CARRIED_BAR, ui_col(UI_C_SURFACE_ACTIVE),
                   (int64_t)cell.x + cell.w / 2, (int64_t)cell.y + cell.h / 2);
        ui_fill(&c, cell, ui_col(UI_C_SURFACE_ACTIVE));
        if (m != UI_M_HOVER) {
            int32_t b = ui_px(2, l->scale);
            struct rect bar = { cell.x, cell.y + cell.h - b, cell.w, b };
            dcore_trace(s, UI_TRACE_STATE, ui_col(UI_C_ACCENT), (int64_t)bar.x + bar.w / 2, (int64_t)bar.y + bar.h / 2);
            ui_fill(&c, bar, ui_col(UI_C_ACCENT));
        }
    }
    /* 1.6a R1 (decision Q6): the button's 1 dp white edge at 0.40. */
    ui_frame_round_aa(&c, l->m_edge, ui_px(12, l->scale), ui_px(1, l->scale), DESKTOP_M_EDGE_RGB,
                      DESKTOP_M_EDGE_ALPHA);
    ui_icon_draw(&c, UI_ICON_M, l->m_x, l->m_y, l->m_px, ui_col(UI_C_ACCENT));
    /* 1.6a R2: right-aligned in its box (the interface font's digits are
     * proportional; the bitmap font fills the box exactly, as before). */
    ui_text(&c, l->font, l->clock_box.x + l->clock_box.w - ui_text_width(l->font, clock), l->clock_box.y, clock,
            ui_col(UI_C_TEXT));
}

bool desktop_plan_cache(uint32_t width, uint32_t height, uint32_t bytes_per_pixel, uint32_t display_pages,
                        uint32_t free_pages, struct desktop_cache_plan *p)
{
    uint64_t bytes = (uint64_t)width * bytes_per_pixel * height;
    p->pitch = width * bytes_per_pixel;
    p->pages = (uint32_t)((bytes + PAGE - 1) / PAGE);
    p->tables = 1 + (p->pages + 511) / 512;
    p->free_pages = free_pages;
    p->share = free_pages / FBPLAN_SHARE;
    p->display = display_pages + p->pages + p->tables;
    p->fits = p->display <= p->share;
    p->over = p->fits ? 0 : p->display - p->share;
    return p->fits;
}

/* The area's tables with `pages` pages mapped from its page 0. */
static uint64_t area_tables(uint64_t pages)
{
    return pages ? 1 + (pages + 511) / 512 : 0;
}

void desktop_area_init(struct desktop_area *a, uint32_t taken, uint32_t free_pages)
{
    a->taken = taken;
    a->free_pages = free_pages;
    a->share = free_pages / FBPLAN_SHARE;
    a->pages = 0;
}

uint32_t desktop_surface_pages(uint32_t width, uint32_t height, uint32_t bytes_per_pixel)
{
    uint64_t bytes = (uint64_t)width * bytes_per_pixel * height;
    return (uint32_t)((bytes + PAGE - 1) / PAGE);
}

void desktop_surface_size(bool resizable, uint32_t w, uint32_t h, uint32_t screen_w, uint32_t bar_y,
                          uint32_t *sw, uint32_t *sh)
{
    *sw = w;
    *sh = h;
    if (!resizable)
        return;
    if (screen_w > *sw)
        *sw = screen_w;
    if (bar_y > *sh)
        *sh = bar_y;
}

bool desktop_area_plan(const struct desktop_area *a, uint32_t pages, struct desktop_area_item *it)
{
    uint64_t after = (uint64_t)a->pages + pages, display = (uint64_t)a->taken + after + area_tables(after);
    it->pages = pages;
    it->first = a->pages;
    it->tables = (uint32_t)(area_tables(after) - area_tables(a->pages));
    it->display = display > 0xFFFFFFFFu ? 0xFFFFFFFFu : (uint32_t)display;
    it->fits = pages > 0 && display <= a->share;
    it->over = display > a->share ? it->display - a->share : 0;
    return it->fits;
}

void desktop_area_take(struct desktop_area *a, const struct desktop_area_item *it)
{
    if (it->fits)
        a->pages += it->pages;
}
