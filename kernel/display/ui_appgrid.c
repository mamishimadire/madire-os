/*
 * The App grid (1.6a R4-3); see ui_appgrid.h.
 */
#include "kernel/display/ui_appgrid.h"
#include "kernel/display/ui_icon.h"
#include "kernel/display/ui_theme.h"
#include "kernel/display/ui_trace.h"
#include "kernel/display/ui_window.h"

#define AGRID_NONE "No apps match"

void ui_appgrid_init(struct ui_appgrid *g, uint32_t s, int32_t width, int32_t height, int32_t bar_y, int n,
                     const char *query)
{
    g->scale = s;
    g->width = width;
    g->height = height;
    g->bar_y = bar_y;
    g->n = n < 0 ? 0 : n > UI_AGRID_ITEMS_MAX ? UI_AGRID_ITEMS_MAX : n;
    g->sel = -1;
    g->by_key = false;
    g->field = false;
    g->page = 0;
    ui_appgrid_search(g, query);
}

/* A length in pixels as dp at the grid's scale (rounded down). */
static int32_t agrid_dp(const struct ui_appgrid *g, int32_t px)
{
    return g->scale ? (int32_t)((int64_t)px * 4 / (int64_t)g->scale) : 0;
}

int ui_appgrid_cols(const struct ui_appgrid *g)
{
    int32_t c = (agrid_dp(g, g->width) - 2 * UI_AGRID_SIDE) / UI_AGRID_CELL_W;
    return c < 1 ? 1 : c > UI_AGRID_COLS_MAX ? UI_AGRID_COLS_MAX : (int)c;
}

int ui_appgrid_rows(const struct ui_appgrid *g)
{
    int32_t r = (agrid_dp(g, g->bar_y) - UI_AGRID_TOP - UI_AGRID_DOTS_H) / UI_AGRID_CELL_H;
    return r < 1 ? 1 : r > UI_AGRID_ROWS_MAX ? UI_AGRID_ROWS_MAX : (int)r;
}

int ui_appgrid_per_page(const struct ui_appgrid *g)
{
    return ui_appgrid_cols(g) * ui_appgrid_rows(g);
}

struct ui_menu_tile ui_appgrid_item(int k)
{
    if (k >= 0 && k < UI_MENU_APPS)
        return ui_menu_app_tile(k);
    return (struct ui_menu_tile){ 0, UI_ICON_NONE, 0 };
}

bool ui_appgrid_searching(const struct ui_appgrid *g)
{
    return g->query && g->query[0];
}

void ui_appgrid_search(struct ui_appgrid *g, const char *query)
{
    g->query = query;
    g->match = 0;
    for (int k = 0; k < UI_MENU_APPS && k < g->n; k++)     /* app names only */
        if (ui_menu_name_matches(ui_appgrid_item(k).label, query))
            g->match = (uint16_t)(g->match | (1u << k));
    if (ui_appgrid_searching(g))
        g->page = 0;
}

/* Item k's place among the items shown (-1: not shown), and the item at place j. */
static int agrid_pos(const struct ui_appgrid *g, int k)
{
    if (k < 0 || k >= g->n)
        return -1;
    if (!ui_appgrid_searching(g))
        return k;
    if (k >= UI_MENU_APPS || !(g->match & (1u << k)))
        return -1;
    int j = 0;
    for (int i = 0; i < k; i++)
        if (g->match & (1u << i))
            j++;
    return j;
}

static int agrid_item_at(const struct ui_appgrid *g, int j)
{
    if (!ui_appgrid_searching(g))
        return j >= 0 && j < g->n ? j : -1;
    for (int k = 0; k < UI_MENU_APPS && k < g->n; k++)
        if ((g->match & (1u << k)) && j-- == 0)
            return k;
    return -1;
}

int ui_appgrid_shown(const struct ui_appgrid *g)
{
    if (!ui_appgrid_searching(g))
        return g->n;
    int n = 0;
    for (int k = 0; k < UI_MENU_APPS && k < g->n; k++)
        if (g->match & (1u << k))
            n++;
    return n;
}

int ui_appgrid_first(const struct ui_appgrid *g)
{
    return agrid_item_at(g, 0);
}

int ui_appgrid_pages(const struct ui_appgrid *g)
{
    int per = ui_appgrid_per_page(g), n = ui_appgrid_shown(g);
    return n > per ? (n + per - 1) / per : 1;
}

int ui_appgrid_page_of(const struct ui_appgrid *g, int k)
{
    int p = agrid_pos(g, k);
    return p < 0 ? -1 : p / ui_appgrid_per_page(g);
}

bool ui_appgrid_turn(struct ui_appgrid *g, int page)
{
    int pages = ui_appgrid_pages(g);
    if (page < 0)
        page = 0;
    if (page >= pages)
        page = pages - 1;
    if (page == (int)g->page)
        return false;
    g->page = (uint8_t)page;
    return true;
}

struct rect ui_appgrid_field(const struct ui_appgrid *g)
{
    if (!g->query)
        return (struct rect){ 0, 0, 0, 0 };
    uint32_t s = g->scale;
    int32_t fw = ui_px(UI_AGRID_FIELD_W, s);
    return (struct rect){ (g->width - fw) / 2, ui_px(UI_AGRID_FIELD_Y, s), fw, ui_px(UI_AGRID_FIELD_H, s) };
}

struct rect ui_appgrid_area(const struct ui_appgrid *g)
{
    uint32_t s = g->scale;
    int32_t cw = ui_px(UI_AGRID_CELL_W, s), ch = ui_px(UI_AGRID_CELL_H, s);
    int32_t w = cw * ui_appgrid_cols(g);
    return (struct rect){ (g->width - w) / 2, ui_px(UI_AGRID_TOP, s), w, ch * ui_appgrid_rows(g) };
}

struct rect ui_appgrid_cell(const struct ui_appgrid *g, int k)
{
    if (ui_appgrid_page_of(g, k) != (int)g->page)
        return (struct rect){ 0, 0, 0, 0 };
    uint32_t s = g->scale;
    int cols = ui_appgrid_cols(g);
    int j = agrid_pos(g, k) - (int)g->page * ui_appgrid_per_page(g);
    int32_t cw = ui_px(UI_AGRID_CELL_W, s), ch = ui_px(UI_AGRID_CELL_H, s);
    struct rect a = ui_appgrid_area(g);
    return (struct rect){ a.x + cw * (j % cols), a.y + ch * (j / cols), cw, ch };
}

struct rect ui_appgrid_dot_cell(const struct ui_appgrid *g, int i)
{
    int pages = ui_appgrid_pages(g);
    if (pages < 2 || i < 0 || i >= pages)
        return (struct rect){ 0, 0, 0, 0 };
    uint32_t s = g->scale;
    struct rect a = ui_appgrid_area(g);
    int32_t dw = ui_px(16, s);
    return (struct rect){ (g->width - pages * dw) / 2 + dw * i, a.y + a.h, dw, ui_px(UI_AGRID_DOTS_H, s) };
}

int ui_appgrid_at(const struct ui_appgrid *g, int32_t x, int32_t y)
{
    for (int k = 0; k < g->n; k++)
        if (ui_rect_contains(ui_appgrid_cell(g, k), x, y))
            return k;
    return -1;
}

int ui_appgrid_dot_at(const struct ui_appgrid *g, int32_t x, int32_t y)
{
    int pages = ui_appgrid_pages(g);
    for (int i = 0; pages > 1 && i < pages; i++)
        if (ui_rect_contains(ui_appgrid_dot_cell(g, i), x, y))
            return i;
    return -1;
}

int ui_appgrid_move(const struct ui_appgrid *g, int dx, int dy)
{
    int n = ui_appgrid_shown(g), cols = ui_appgrid_cols(g);
    int i = g->field ? -1 : agrid_pos(g, g->sel);
    if (n == 0)
        return -1;
    if (i < 0)                          /* nothing or the field: the first item shown */
        return agrid_item_at(g, 0);
    int j = i;
    if (dx > 0)
        j = (i + 1) % n;
    else if (dx < 0)
        j = (i + n - 1) % n;
    else if (dy > 0)
        j = i + cols < n ? i + cols : i / cols < (n - 1) / cols ? n - 1 : i;
    else if (dy < 0) {
        if (i - cols >= 0)
            j = i - cols;
        else
            return g->query ? UI_AGRID_TO_FIELD : agrid_item_at(g, i);
    }
    return agrid_item_at(g, j);
}

/* The colour under (x, y) before a mark is drawn there, for the trace
 * (ui_trace.h); nothing outside the surface. */
static void agrid_trace(const struct ui_canvas *c, int kind, uint32_t rgb, int64_t x, int64_t y)
{
#ifdef UI_TRACE
    if (x >= 0 && y >= 0 && x < c->s->width && y < c->s->height)
        UI_TRACE_PAIR(kind, rgb, surface_get(c->s, (uint32_t)x, (uint32_t)y));
#else
    (void)c;
    (void)kind;
    (void)rgb;
    (void)x;
    (void)y;
#endif
}

/* The backdrop (ui_appgrid.h): each pixel of the clip, the frosted copy's
 * (or the pixel below) mixed toward bg.deep; for the trace (ui_trace.h)
 * each colour written stands for bg.deep, as the bar's for surface.bar. */
static void agrid_backdrop(const struct ui_canvas *c, const struct ui_backdrop *bd)
{
    struct rect k = c->clip;
    uint32_t deep = ui_col(UI_C_BG_DEEP);
    for (int32_t y = k.y; y < k.y + k.h; y++) {
        bool in_bd = bd && y >= 0 && y < bd->h && k.x >= 0 && k.x + k.w <= bd->w;
        const uint8_t *row = in_bd ? bd->row(bd, y, k.x, k.x + k.w) : 0;
        for (int32_t x = k.x; x < k.x + k.w; x++) {
            uint32_t src;
            if (row) {
                const uint8_t *p = row + (uint32_t)(x - k.x) * bd->bpp;
                src = (uint32_t)p[2] << 16 | (uint32_t)p[1] << 8 | p[0];
            } else {
                src = surface_get(c->s, (uint32_t)x, (uint32_t)y);
            }
            uint32_t dim = ui_mix(src, deep, UI_AGRID_DIM);
            surface_put(c->s, (uint32_t)x, (uint32_t)y, dim);
#ifdef UI_TRACE
            UI_TRACE_PAIR(UI_TRACE_UNDER, dim, deep);  /* marks on it are recorded on bg.deep (test_ui_contrast's
                                                         * dim rows judge every frosted pixel) */
#endif
        }
    }
}

void ui_appgrid_draw(const struct ui_canvas *c, const struct ui_appgrid *g, const struct ui_fonts *f,
                     const struct ui_backdrop *bd)
{
    if (ui_rect_empty(c->clip))
        return;
    uint32_t s = g->scale;
    agrid_backdrop(c, bd);
    struct rect fr = ui_appgrid_field(g);
    if (!ui_rect_empty(fr) && !ui_rect_empty(ui_rect_intersect(c->clip, fr)))
        ui_menu_field_draw(c, s, fr, g->query, g->field, f);
    int32_t tp = ui_px(UI_AGRID_TILE, s), ty = ui_px(UI_AGRID_TILE_Y, s), g2 = ui_px(2, s);
    for (int k = 0; k < g->n; k++) {
        struct rect t = ui_appgrid_cell(g, k);
        if (ui_rect_empty(t) || ui_rect_empty(ui_rect_intersect(c->clip, t)))
            continue;
        if (k == g->sel) {              /* the plate, and always the ring */
            agrid_trace(c, UI_TRACE_CARRIED_BAR, ui_col(UI_C_SURFACE_ACTIVE), (int64_t)t.x + t.w / 2,
                        (int64_t)t.y + t.h / 2);
            ui_fill_round_aa(c, ui_rect_inflate(t, -2 * g2), ui_px(12, s), ui_col(UI_C_SURFACE_ACTIVE), 256);
            struct rect ring = ui_rect_inflate(t, -g2);
            agrid_trace(c, UI_TRACE_STATE, ui_col(UI_C_ACCENT), (int64_t)ring.x + ring.w / 2, ring.y);
            ui_frame_round_aa(c, ring, ui_px(14, s), g2, ui_col(UI_C_ACCENT), 256);
        }
        struct ui_menu_tile it = ui_appgrid_item(k);
        struct rect tb = { t.x + (t.w - tp) / 2, t.y + ty, tp, tp };
        if (it.icon != UI_ICON_NONE)
            ui_wm_tile_paint(c, tb, ui_px(UI_AGRID_TILE_R, s), it.tile, it.icon, false, ui_px(1, s));
        if (it.label)
            ui_menu_tile_label(c, f->regular, t, tb.y + tb.h + ty, t.w - ui_px(16, s), it.label);
    }
    struct rect a = ui_appgrid_area(g);
    if (ui_appgrid_searching(g) && ui_appgrid_shown(g) == 0) {
        int32_t nw = ui_text_width(f->regular, AGRID_NONE);
        ui_text(c, f->regular, (g->width - nw) / 2, a.y + ui_px(24, s), AGRID_NONE, ui_col(UI_C_TEXT_MUTED));
    }
    int pages = ui_appgrid_pages(g);
    for (int i = 0; pages > 1 && i < pages; i++) {     /* the page dots */
        struct rect cell = ui_appgrid_dot_cell(g, i);
        struct rect dot = { cell.x + ui_px(4, s), cell.y + ui_px(8, s), ui_px(8, s), ui_px(8, s) };
        uint32_t rgb = i == (int)g->page ? ui_col(UI_C_ACCENT) : ui_col(UI_C_TEXT_MUTED);
        agrid_trace(c, UI_TRACE_STATE, rgb, (int64_t)dot.x + dot.w / 2, (int64_t)dot.y + dot.h / 2);
        ui_fill_round_aa(c, dot, ui_px(4, s), rgb, 256);
    }
}
