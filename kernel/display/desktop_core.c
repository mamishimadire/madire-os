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

/* 1.6a R4-2c: the dock's first items: the M button, the separator, then
 * Files' and Console's fixed tiles until the desktop gives the slots. */
#define DCORE_FIRST_TILES 2

bool desktop_layout(struct desktop_layout *l, uint32_t width, uint32_t height, uint32_t scale,
                    const struct font *f)
{
    struct splash_layout sl;
    l->width = width;
    l->height = height;
    l->scale = scale;
    l->font = f;
    l->date_font = f;
    l->date[0] = '\0';
    l->bd = 0;
    l->glass = DESKTOP_BAR_ALPHA;
    l->clock_w = 0;
    l->apps_cell = (struct rect){ 0, 0, 0, 0 };     /* 1.6a R4-3: the App grid button */
    l->apps = UI_M_NORMAL;
    bool laid = splash_layout(&sl, width, height, scale, f->width, f->height);
    wp_glow_logo_place(width, height, &l->lox, &l->loy, &l->ls);    /* 1.6a R1: the faint logo */

    /* 1.6a R4-2c: the floating taskbar (dock_core.h); bar is its band. */
    dock_init(&l->dock, (int32_t)width, (int32_t)height, scale, DOCK_STEP_MEDIUM, false);
    l->bar = (struct rect){ 0, l->dock.bar_y, (int32_t)width, (int32_t)height - l->dock.bar_y };
    l->kinds[0] = DOCK_KIND_M;
    l->kinds[1] = DOCK_KIND_SEP;
    l->n_items = DESKTOP_DOCK_LEAD;
    desktop_layout_clock(l, f);
    int32_t got = desktop_layout_slots(l, DCORE_FIRST_TILES);

    /* The logo's bottom (its height, 167 units) above the taskbar. */
    int64_t logo_bottom = sl.title_y - ((int64_t)ui_px(28, scale) << FB);
    return laid && logo_bottom <= ((int64_t)l->bar.y << FB) && got == DCORE_FIRST_TILES;
}

void desktop_layout_clock(struct desktop_layout *l, const struct font *f)
{
    desktop_layout_clock2(l, f, f);
}

/* The widest of the glyphs in s (one at a time). */
static int32_t dcore_widest(const struct font *f, const char *s)
{
    int32_t most = 0;
    for (; *s; s++) {
        int32_t w = ui_text_width_n(f, s, 1);
        if (w > most)
            most = w;
    }
    return most;
}

void desktop_layout_clock2(struct desktop_layout *l, const struct font *time_f, const struct font *date_f)
{
    static const char *const months[12] = { "Jan", "Feb", "Mar", "Apr", "May", "Jun",
                                            "Jul", "Aug", "Sep", "Oct", "Nov", "Dec" };
    if (!date_f)                        /* no small face (no font module): the time's */
        date_f = time_f;
    int32_t tw = 4 * dcore_widest(time_f, "0123456789") + ui_text_width_n(time_f, ":", 1);
    int32_t mw = 0;
    for (int i = 0; i < 12; i++) {
        int32_t w = ui_text_width(date_f, months[i]);
        if (w > mw)
            mw = w;
    }
    int32_t dw = 2 * dcore_widest(date_f, "0123456789") + ui_text_width_n(date_f, " ", 1) + mw;
    l->font = time_f;
    l->date_font = date_f;
    l->clock_w = tw > dw ? tw : dw;
    dock_set_items(&l->dock, l->kinds, l->n_items, l->clock_w);
    desktop_layout_sync(l);
}

int32_t desktop_layout_slots(struct desktop_layout *l, int32_t n)
{
    if (n < 0)
        n = 0;
    if (n > DESKTOP_DOCK_SLOTS)
        n = DESKTOP_DOCK_SLOTS;
    uint32_t s = l->scale;
    int32_t tile = dock_px(DOCK_TILE_DP, s), gap = dock_px(DOCK_GAP, s);
    /* The bar at rest without tiles, and the most magnify can add, plus a
     * pixel on each side: the bar's centring and the hot tile's anchored
     * centre each round down, which can move it one pixel left. */
    int32_t base = dock_px(DOCK_PAD_L, s) + dock_px(DOCK_M_DP, s) + gap + dock_px(DOCK_SEP_W_DP, s) +
                   gap + tile +         /* 1.6a R4-3: the App grid button */
                   dock_px(DOCK_CLOCK_GAP, s) + l->clock_w + dock_px(DOCK_PAD_R, s);
    int64_t extra = (int64_t)(DOCK_STEP_LARGE - 256) * tile;
    int32_t grow = (int32_t)((extra + 128) / 256) + 2 * (int32_t)((extra * 128 + 32768) / 65536) +
                   2 * (int32_t)((extra * 51 + 32768) / 65536) + 2;
    int32_t room = (int32_t)l->width - 2 * dock_px(DOCK_BAR_BOTTOM, s) - base - grow;
    int32_t fit = room > 0 ? room / (gap + tile) : 0;
    if (n > fit)
        n = fit;
    l->kinds[0] = DOCK_KIND_M;
    l->kinds[1] = DOCK_KIND_SEP;
    for (int32_t i = 0; i < n; i++)
        l->kinds[DESKTOP_DOCK_LEAD + i] = DOCK_KIND_TILE;
    l->kinds[DESKTOP_DOCK_LEAD + n] = DOCK_KIND_APPS;       /* 1.6a R4-3: after the tiles */
    l->n_items = DESKTOP_DOCK_LEAD + n + 1;
    dock_set_items(&l->dock, l->kinds, l->n_items, l->clock_w);
    desktop_layout_sync(l);
    return n;
}

void desktop_layout_sync(struct desktop_layout *l)
{
    l->m_cell = l->dock.item[0];
    l->m_edge = l->m_cell;
    l->m_px = ui_px(24, l->scale);
    l->m_x = l->m_cell.x + (l->m_cell.w - l->m_px) / 2;
    l->m_y = l->m_cell.y + (l->m_cell.h - l->m_px) / 2;
    int32_t last = l->dock.n - 1;       /* 1.6a R4-3: the App grid button, the last item */
    l->apps_cell = last >= 0 && l->dock.kind[last] == DOCK_KIND_APPS ? l->dock.item[last] : (struct rect){ 0, 0, 0, 0 };
    int32_t h = (int32_t)l->font->height + (int32_t)l->date_font->height;
    l->clock_box = (struct rect){ l->dock.clock.x, l->dock.bar_y + (l->dock.bar_h - h) / 2, l->clock_w, h };
}

struct rect desktop_dock_extent(const struct desktop_layout *l)
{
    /* 1.6a R4-2c (the review): the focus ring included (ui_window.c draws it
     * 2 g outside a tile, g = 2 dp) */
    struct rect r = ui_rect_inflate(dock_bounds(&l->dock), 2 * ui_px(2, l->scale));
    return ui_rect_union(r, ui_shadow_extent(l->dock.bar, &ui_shadow_taskbar, l->scale));
}

/* After a move: the extent before (was) and after, joined. */
static bool dcore_moved(struct desktop_layout *l, bool moved, struct rect was, struct rect *dmg)
{
    if (!moved)
        return false;
    desktop_layout_sync(l);
    if (dmg)
        *dmg = ui_rect_union(was, desktop_dock_extent(l));
    return true;
}

bool desktop_dock_hot(struct desktop_layout *l, int32_t x, int32_t y, bool inside, uint64_t now, struct rect *dmg)
{
    struct rect was = desktop_dock_extent(l);
    int32_t hot = inside ? dock_hot_at(&l->dock, x, y) : -1;
    struct rect before = l->dock.bar;
    bool moved = dock_set_hot(&l->dock, hot, now) || before.x != l->dock.bar.x || before.w != l->dock.bar.w;
    return dcore_moved(l, moved, was, dmg);
}

bool desktop_dock_hot_slot(struct desktop_layout *l, int32_t slot, uint64_t now, struct rect *dmg)
{
    struct rect was = desktop_dock_extent(l);
    int32_t i = slot >= 0 ? DESKTOP_DOCK_LEAD + slot : -1;
    struct rect before = l->dock.bar;
    bool moved = dock_set_hot(&l->dock, i < l->dock.n ? i : -1, now) || before.x != l->dock.bar.x ||
                 before.w != l->dock.bar.w;
    return dcore_moved(l, moved, was, dmg);
}

bool desktop_dock_tick(struct desktop_layout *l, uint64_t now, struct rect *dmg)
{
    struct rect was = desktop_dock_extent(l);
    return dcore_moved(l, dock_tick(&l->dock, now), was, dmg);
}

struct rect desktop_dock_slot(const struct desktop_layout *l, int32_t slot)
{
    int32_t i = DESKTOP_DOCK_LEAD + slot;
    if (slot < 0 || i >= l->dock.n || l->dock.kind[i] != DOCK_KIND_TILE)  /* 1.6a R4-3: never the App grid button */
        return (struct rect){ 0, 0, 0, 0 };
    return l->dock.item[i];
}

int32_t desktop_dock_slot_at(const struct desktop_layout *l, int32_t x, int32_t y)
{
    int32_t i = dock_hit(&l->dock, x, y);
    return i >= DESKTOP_DOCK_LEAD && l->dock.kind[i] == DOCK_KIND_TILE ? i - DESKTOP_DOCK_LEAD : -1;
}

struct rect desktop_clock_damage(const struct desktop_layout *l)
{
    /* 1.6a R4-2c: the box d(8) wider on each side (glyphs may reach past
     * their advance), the bar's full height. */
    int32_t g = ui_px(8, l->scale);
    return (struct rect){ l->clock_box.x - g, l->dock.bar_y, l->clock_box.w + 2 * g, l->dock.bar_h };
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
    if (wp->light_theme)                /* 1.6a S4b: no colour steps in Light (the owner, 1 Jan 2027) */
        wp_logo_paint_smooth(s, c.clip, l->lox, l->loy, l->ls, WP_GLOW_LOGO_OPACITY);
    else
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

/* 1.6a R4-2c: r's smooth shape (radius R) in rgb: each pixel's colour rgb
 * mixed at `glass` over the backdrop's pixel there (bd; without one, or
 * outside it, rgb mixed at DESKTOP_BAR_ALPHA over the pixel below), then
 * mixed over the pixel below by its coverage (256 inside, ui_fx_corner's
 * in the corners). */
static void dcore_glass_round(const struct ui_canvas *c, struct rect r, int32_t R, uint32_t rgb,
                              const struct ui_backdrop *bd, int64_t glass)
{
    ui_glass_round(c, r, R, rgb, bd, glass, DESKTOP_BAR_ALPHA);     /* 1.6a R4-3: shared (ui_fx.h) */
}

void desktop_draw_taskbar_m(struct surface *s, const struct desktop_layout *l, struct rect clip,
                            const char *clock, enum ui_m_state m)
{
    struct ui_canvas c;
    ui_canvas_init(&c, s);
    ui_canvas_clip(&c, clip);
    if (ui_rect_empty(c.clip))
        return;
    uint32_t sc = l->scale;
    struct rect bar = l->dock.bar;
    int32_t R = ui_px(DOCK_RADIUS, sc);
    /* 1.6a R4-2c: the floating bar: its shadow, its shape over the frosted
     * copy at the glass strength (else translucent over the layers below,
     * as R1's bar), its edge. */
    struct ui_shadow_style sh = ui_shadow_now(&ui_shadow_taskbar);      /* 1.6a S4b */
    ui_shadow(&c, bar, R, &sh, sc);
    dcore_glass_round(&c, bar, R, ui_col(UI_C_SURFACE_BAR), l->bd, l->glass);
    ui_frame_round_aa(&c, bar, R, ui_px(1, sc), ui_col(UI_C_SURFACE_BAR_EDGE), DESKTOP_BAR_ALPHA);
    struct rect cell = l->m_cell;
    int32_t mr = ui_px(DESKTOP_M_RADIUS, sc);
    if (m != UI_M_NORMAL) {
        dcore_trace(s, m == UI_M_HOVER ? UI_TRACE_CARRIED_POINTER : UI_TRACE_CARRIED_BAR, ui_col(UI_C_SURFACE_ACTIVE),
                   (int64_t)cell.x + cell.w / 2, (int64_t)cell.y + cell.h / 2);
        ui_fill_round_aa(&c, cell, mr, ui_col(UI_C_SURFACE_ACTIVE), 256);
        if (m != UI_M_HOVER) {
            int32_t b = ui_px(2, sc), lw = ui_px(16, sc);
            struct rect line = { cell.x + (cell.w - lw) / 2, cell.y + cell.h - ui_px(4, sc) - b, lw, b };
            dcore_trace(s, UI_TRACE_STATE, ui_col(UI_C_ACCENT), (int64_t)line.x + line.w / 2,
                        (int64_t)line.y + line.h / 2);
            ui_fill(&c, line, ui_col(UI_C_ACCENT));
        }
    }
    /* 1.6a R1 (decision Q6), R4-2c (R-12): the button's 1 dp edge on its
     * shape's border (the theme's colour and strength, 1.6a S4b). */
    ui_frame_round_aa(&c, l->m_edge, mr, ui_px(1, sc), DESKTOP_M_EDGE_RGB, DESKTOP_M_EDGE_ALPHA);
    ui_icon_draw(&c, UI_ICON_M, l->m_x, l->m_y, l->m_px, ui_col(UI_C_ACCENT));
    if (l->dock.n > 1 && l->dock.kind[1] == DOCK_KIND_SEP)
        ui_fill(&c, l->dock.item[1], ui_col(UI_C_BORDER));
    struct rect ac = l->apps_cell;      /* 1.6a R4-3: the App grid button (desktop_core.h) */
    if (!ui_rect_empty(ac)) {
        if (l->apps != UI_M_NORMAL) {   /* as the M button's: on hover the pointer carries the fill */
            dcore_trace(s, l->apps == UI_M_HOVER ? UI_TRACE_CARRIED_POINTER : UI_TRACE_CARRIED_BAR,
                        ui_col(UI_C_SURFACE_ACTIVE), (int64_t)ac.x + ac.w / 2, (int64_t)ac.y + ac.h / 2);
            ui_fill_round_aa(&c, ac, ui_px(10, sc), ui_col(UI_C_SURFACE_ACTIVE), 256);
            if (l->apps != UI_M_HOVER) {
                int32_t b = ui_px(2, sc), lw = ui_px(12, sc);
                struct rect line = { ac.x + (ac.w - lw) / 2, ac.y + ac.h - ui_px(3, sc) - b, lw, b };
                dcore_trace(s, UI_TRACE_STATE, ui_col(UI_C_ACCENT), (int64_t)line.x + line.w / 2,
                            (int64_t)line.y + line.h / 2);
                ui_fill(&c, line, ui_col(UI_C_ACCENT));
            }
        }
        int32_t ap = ui_px(20, sc);
        ui_icon_draw(&c, UI_ICON_APPS, ac.x + (ac.w - ap) / 2, ac.y + (ac.h - ap) / 2, ap, ui_col(UI_C_TEXT));
    }
    /* 1.6a R2: right-aligned in its box (the interface font's digits are
     * proportional). 1.6a R4-2c: the date under the time, muted. */
    struct rect ck = l->clock_box;
    ui_text(&c, l->font, ck.x + ck.w - ui_text_width(l->font, clock), ck.y, clock, ui_col(UI_C_TEXT));
    if (l->date[0])
        ui_text(&c, l->date_font, ck.x + ck.w - ui_text_width(l->date_font, l->date),
                ck.y + (int32_t)l->font->height, l->date, ui_col(UI_C_TEXT_MUTED));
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
