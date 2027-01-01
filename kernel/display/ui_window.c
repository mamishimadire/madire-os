/*
 * Windows and the window manager (1.3 stage 4a); see ui_window.h.
 */
#include "kernel/display/ui_window.h"
#include "kernel/display/ui_fx.h"
#include "kernel/display/ui_icon.h"
#include "kernel/display/ui_cicon.h"       /* 1.6a R4-2c: an app tile's white silhouette */
#include "kernel/display/ui_metrics.h"     /* 1.6a R3 */
#include "kernel/display/ui_theme.h"
#include "kernel/display/ui_trace.h"

/* 1.5 stage 15f: the taskbar's pins and its tooltip (below). */
static void win_tip_update(struct ui_wm *m);
static void win_tip_hide(struct ui_wm *m);
static void win_pin_states(struct ui_wm *m);

/* The close button: the guide's close style (ui_widget.c), filled at the
 * window's top-right corner only, with the window's radius. */
static const struct ui_button_style window_close = {
    { UI_COLOUR_NONE, UI_TOK(UI_C_DANGER), UI_TOK(UI_C_DANGER_PRESSED) },
    /* 1.6a R3: the glyph white on the danger fills (3.48:1; `text` 2.95) */
    { UI_TOK(UI_C_TEXT), UI_TOK(UI_C_TEXT_ON_DANGER), UI_TOK(UI_C_TEXT_ON_DANGER) }, false, 6, UI_CORNER_TR, false,
};

/* 1.5 stage 8: the minimise and maximise buttons (ui_window.h): square,
 * `surface.hover` on hover (a state the pointer shows, as Cancel's), and
 * `accent.pressed` while pressed. */
static const struct ui_button_style win_titlebtn = {
    { UI_COLOUR_NONE, UI_TOK(UI_C_SURFACE_HOVER), UI_TOK(UI_C_ACCENT_PRESSED) },
    { UI_TOK(UI_C_TEXT), UI_TOK(UI_C_TEXT), UI_TOK(UI_C_TEXT) }, false, 0, 0, true,
};

int32_t ui_window_title_h(uint32_t s)
{
    return ui_px(UI_WINDOW_TITLE_H, s);
}

int32_t ui_window_edge(uint32_t s)
{
    return ui_px(1, s);
}

int32_t ui_window_radius(uint32_t s)
{
    return ui_px(6, s);
}

void ui_window_size_for_client(uint32_t s, int32_t cw, int32_t ch, int32_t *w, int32_t *h)
{
    *w = cw + 2 * ui_window_edge(s);
    *h = ui_window_title_h(s) + ch + ui_window_edge(s);
}

int32_t ui_window_button_w(uint32_t s)
{
    return ui_px(UI_WINDOW_BUTTON_W, s);
}

int32_t ui_window_head_h(const struct ui_window *w, uint32_t s)
{
    return w->header ? ui_px(UI_HEADER_H, s) : ui_window_title_h(s);
}

struct rect ui_window_close_rect(struct rect r, uint32_t s)
{
    int32_t tb = ui_window_title_h(s), bw = ui_window_button_w(s);
    return (struct rect){ r.x + r.w - bw, r.y, bw, tb };
}

/* 1.5 stage 8: the title-bar buttons from the right: close (k 0), then
 * maximise if the window has it, then minimise if it has it. 1.6a R3: each
 * 40 dp wide (ui_window_button_w), as tall as the title bar. */
struct rect ui_window_part_rect(const struct ui_window *w, struct rect r, uint32_t s, enum ui_hit part)
{
    int32_t tb = ui_window_title_h(s), bw = ui_window_button_w(s), k;
    if (part == UI_HIT_CLOSE)
        k = 0;
    else if (part == UI_HIT_MAXIMISE && (w->buttons & UI_WIN_MAXIMISE))
        k = 1;
    else if (part == UI_HIT_MINIMISE && (w->buttons & UI_WIN_MINIMISE))
        k = (w->buttons & UI_WIN_MAXIMISE) ? 2 : 1;
    else
        return (struct rect){ 0, 0, 0, 0 };
    int32_t dy = w->header ? ui_px(UI_SPACE_8, s) : 0;     /* 1.6a R3: in the 48 dp header, d(8) down */
    return (struct rect){ r.x + r.w - (k + 1) * bw, r.y + dy, bw, tb };
}

/* The leftmost title-bar button's left edge. */
static int32_t win_buttons_left(const struct ui_window *w, struct rect r, uint32_t s)
{
    int32_t k = 1 + ((w->buttons & UI_WIN_MAXIMISE) ? 1 : 0) + ((w->buttons & UI_WIN_MINIMISE) ? 1 : 0);
    return r.x + r.w - k * ui_window_button_w(s);
}

static void win_draw(const struct ui_canvas *c, const struct ui_window *w, struct rect r, bool active,
                     enum ui_button_state close, uint32_t s, const struct ui_fonts *f, int32_t R);

void ui_window_draw(const struct ui_canvas *c, const struct ui_window *w, struct rect r, bool active,
                    enum ui_button_state close, uint32_t s, const struct ui_fonts *f)
{
    win_draw(c, w, r, active, close, s, f, w->fx ? 0 : ui_window_radius(s));     /* 1.6a R1: fx square */
}

int32_t ui_window_fx_radius(uint32_t s)
{
    return ui_px(UI_RADIUS_WINDOW, s);
}

struct rect ui_window_solid(const struct ui_window *w, struct rect r, uint32_t s)
{
    int32_t R = w->fx ? ui_window_fx_radius(s) : ui_window_radius(s);
    if (ui_window_radius(s) > R)
        R = ui_window_radius(s);            /* fx without the corner scratch: ui_draw.h's corners */
    if (r.w <= 0 || r.h <= 2 * R)
        return (struct rect){ 0, 0, 0, 0 };
    return (struct rect){ r.x, r.y + R, r.w, r.h - 2 * R };
}

/* 1.6a R3-2 (the owner's decision, 25 Dec 2026: the pass made a full
 * composition with Files open 97 ms slower in WSL): the blend by rows,
 * pixel for pixel what R3-2's first loop gave (one pixel at a time through
 * surface_get and surface_put; tests/unit/see_through_r3.h keeps it, and
 * test_ui_see_fast compares the two at every strength). The two background
 * colours' lanes are multiplied once per call (ui_mix_pre, which with the
 * strength clamped to 0..256 equals ui_mix for every strength); a corner
 * row tests the coverage only in its two corners, never in the span
 * between them; 4-byte pixels move as whole words (a stored pixel's fourth
 * byte 0, as surface_put stores it), two at a time when both are the same
 * background colour (ui_mix_pre2), 3-byte ones by bytes. 1.6a R4: the
 * keys (struct ui_see_k, ui_see_keys) and the pair mix (ui_mix_pre2) moved
 * to ui_fx.h for the blend while copying, the same arithmetic (ui_see_keys
 * also masks the two colours to 24 bits, which ui_col's 0xRRGGBB values
 * already are). */
typedef uint32_t win_word __attribute__((may_alias, aligned(1)));
typedef uint64_t win_qword __attribute__((may_alias, aligned(1)));
#define WIN_PAIR_RGB 0x00FFFFFF00FFFFFFull

/* n pixels from d (the screen, dbpp bytes each) and w (the wallpaper at
 * the same place, wbpp bytes each): each one exactly `win` or `side` mixed
 * over the wallpaper's pixel. */
static void win_see_span(uint8_t *d, uint32_t dbpp, const uint8_t *w, uint32_t wbpp, int32_t n,
                         const struct ui_see_k *k)
{
    if (dbpp == 4 && wbpp == 4) {
        /* two pixels of one background colour (the common case) in one
         * step; any other pair, and the last odd pixel, one at a time */
        for (; n >= 2; n -= 2, d += 8, w += 8) {
            uint64_t p2 = *(const win_qword *)d & WIN_PAIR_RGB;
            if (p2 == k->win2)
                *(win_qword *)d = ui_mix_pre2(*(const win_qword *)w & WIN_PAIR_RGB, k->na, k->wrb2, k->wg2);
            else if (p2 == k->side2)
                *(win_qword *)d = ui_mix_pre2(*(const win_qword *)w & WIN_PAIR_RGB, k->na, k->srb2, k->sg2);
            else
                for (int h = 0; h < 8; h += 4) {
                    uint32_t p = *(const win_word *)(d + h) & 0x00FFFFFFu;
                    if (p == k->win)
                        *(win_word *)(d + h) = ui_mix_pre(*(const win_word *)(w + h) & 0x00FFFFFFu, k->na, k->wrb,
                                                          k->wg);
                    else if (p == k->side)
                        *(win_word *)(d + h) = ui_mix_pre(*(const win_word *)(w + h) & 0x00FFFFFFu, k->na, k->srb,
                                                          k->sg);
                }
        }
        for (; n > 0; n--, d += 4, w += 4) {
            uint32_t p = *(const win_word *)d & 0x00FFFFFFu;
            if (p == k->win)
                *(win_word *)d = ui_mix_pre(*(const win_word *)w & 0x00FFFFFFu, k->na, k->wrb, k->wg);
            else if (p == k->side)
                *(win_word *)d = ui_mix_pre(*(const win_word *)w & 0x00FFFFFFu, k->na, k->srb, k->sg);
        }
        return;
    }
    for (; n > 0; n--, d += dbpp, w += wbpp) {
        uint32_t p = (uint32_t)d[0] | (uint32_t)d[1] << 8 | (uint32_t)d[2] << 16, q;
        uint32_t below = (uint32_t)w[0] | (uint32_t)w[1] << 8 | (uint32_t)w[2] << 16;
        if (p == k->win)
            q = ui_mix_pre(below, k->na, k->wrb, k->wg);
        else if (p == k->side)
            q = ui_mix_pre(below, k->na, k->srb, k->sg);
        else
            continue;
        d[0] = (uint8_t)q;
        d[1] = (uint8_t)(q >> 8);
        d[2] = (uint8_t)(q >> 16);
        if (dbpp == 4)
            d[3] = 0;
    }
}

/* The blend at strength alpha (ui_mix's: <= 0 the wallpaper, >= 256 the
 * window's own colour); ui_window_see_through passes UI_WINDOW_SEE_A. */
static void win_see_through(const struct ui_canvas *c, struct rect r, uint32_t s, const struct ui_backdrop *bd,
                            int64_t alpha)
{
    struct rect a = ui_rect_intersect(c->clip, r);
    if (!bd || !rect_clip(&a, (uint32_t)bd->w, (uint32_t)bd->h))     /* an empty backdrop: nothing */
        return;
    struct ui_see_k k;
    ui_see_keys(&k, ui_col(UI_C_SURFACE_WINDOW), ui_col(UI_C_SURFACE_SIDE), alpha);
    int32_t R = ui_window_fx_radius(s);
    if (R > r.w / 2)
        R = r.w / 2;
    if (R > r.h / 2)
        R = r.h / 2;
    /* 1.6a R4-2: the backdrop's row, from column a.x (wrow + (x - a.x) wb) */
    uint32_t db = c->s->bytes_per_pixel, wb = bd->bpp;
    int32_t ax1 = a.x + a.w, cl = r.x + R, cr = r.x + r.w - R;     /* the corners: [r.x, cl) and [cr, r.x + r.w) */
    for (int32_t y = a.y; y < a.y + a.h; y++) {
        uint8_t *drow = c->s->pixels + (uint64_t)(uint32_t)y * c->s->pitch;
        const uint8_t *wrow = bd->row(bd, y, a.x, ax1);
        int32_t j = y < r.y + R ? y - r.y : y >= r.y + r.h - R ? r.y + r.h - 1 - y : -1;
        int32_t x0 = a.x, x1 = ax1;
        if (j >= 0) {
            /* a corner row: each corner pixel only inside the shape
             * (coverage 256, not its edge); the span between untested */
            for (int32_t x = a.x; x < ax1 && x < cl; x++)
                if (ui_fx_corner(R, x - r.x, j) >= 256)
                    win_see_span(drow + (uint32_t)x * db, db, wrow + (uint32_t)(x - a.x) * wb, wb, 1, &k);
            for (int32_t x = a.x > cr ? a.x : cr; x < ax1; x++)
                if (ui_fx_corner(R, r.x + r.w - 1 - x, j) >= 256)
                    win_see_span(drow + (uint32_t)x * db, db, wrow + (uint32_t)(x - a.x) * wb, wb, 1, &k);
            if (x0 < cl)
                x0 = cl;
            if (x1 > cr)
                x1 = cr;
        }
        if (x1 > x0)
            win_see_span(drow + (uint32_t)x0 * db, db, wrow + (uint32_t)(x0 - a.x) * wb, wb, x1 - x0, &k);
    }
}

void ui_window_see_through_bd(const struct ui_canvas *c, struct rect r, uint32_t s, const struct ui_backdrop *bd,
                              int64_t alpha)
{
    win_see_through(c, r, s, bd, alpha);
}

void ui_window_see_through(const struct ui_canvas *c, struct rect r, uint32_t s, const struct surface *wall)
{
    struct ui_backdrop bd;
    ui_backdrop_plain(&bd, wall);
    win_see_through(c, r, s, &bd, UI_WINDOW_SEE_A);
}

/* 1.6a R4 (blend while copying; docs/plans/1.6.md, R-13): a window's
 * surface composed (ui_fx_round_compose's corners and frame) and seen
 * through in one pass, each pixel written once, pixel for pixel what
 * ui_fx_round_compose and then win_see_through at alpha give
 * (tests/unit/test_ui_see_copy.c compares the two). The pixels of r
 * outside src (a surface smaller than r), which the compose leaves, still
 * get win_see_through, as before. */
static void win_compose_see(const struct ui_canvas *c, struct rect r, uint32_t s, const struct surface *src,
                            uint32_t border, const struct ui_backdrop *bd, int64_t alpha)
{
    struct ui_see_k k;
    ui_see_keys(&k, ui_col(UI_C_SURFACE_WINDOW), ui_col(UI_C_SURFACE_SIDE), alpha);
    ui_fx_round_compose_see(c, r, ui_window_fx_radius(s), ui_window_edge(s), border, src, &k, bd);
    int32_t sw = (int32_t)src->width, sh = (int32_t)src->height;
    struct rect strip[2] = {
        { r.x + sw, r.y, r.w - sw, r.h },                       /* right of src (empty if src is as wide) */
        { r.x, r.y + sh, sw < r.w ? sw : r.w, r.h - sh },        /* below it, as far as src reaches */
    };
    for (int i = 0; i < 2; i++) {
        struct ui_canvas cs = { c->s, ui_rect_intersect(c->clip, strip[i]) };
        if (!ui_rect_empty(cs.clip))
            win_see_through(&cs, r, s, bd, alpha);
    }
}

void ui_window_draw_fx_see_bd(const struct ui_canvas *c, const struct ui_window *w, struct rect r,
                              const struct surface *src, bool active, enum ui_button_state close, uint32_t s,
                              const struct ui_fonts *f, const struct ui_backdrop *bd, int64_t alpha)
{
    /* No backdrop (null or empty) needs no test here: nothing is seen
     * through on either path (ui_fx_round_compose_see and win_see_through
     * leave each pixel as ui_window_draw_fx draws it; test_frost). */
    if (!src) {
        ui_window_draw_fx(c, w, r, src, active, close, s, f);
        win_see_through(c, r, s, bd, alpha);
        return;
    }
    uint32_t border = active ? ui_col(UI_C_BORDER_WINDOW) : ui_col(UI_C_BORDER_INACTIVE);
    if (ui_rect_empty(ui_rect_intersect(c->clip, ui_window_extent(w, r, s))))
        return;
    struct ui_shadow_style sh = ui_shadow_now(&ui_shadow_window);       /* 1.6a S4b */
    ui_shadow(c, r, ui_window_fx_radius(s), &sh, s);
    win_compose_see(c, r, s, src, border, bd, alpha);
}

void ui_window_draw_fx_see(const struct ui_canvas *c, const struct ui_window *w, struct rect r,
                           const struct surface *src, bool active, enum ui_button_state close, uint32_t s,
                           const struct ui_fonts *f, const struct surface *wall)
{
    struct ui_backdrop bd;
    ui_backdrop_plain(&bd, wall);
    ui_window_draw_fx_see_bd(c, w, r, src, active, close, s, f, &bd, UI_WINDOW_SEE_A);
}

struct rect ui_window_extent(const struct ui_window *w, struct rect r, uint32_t s)
{
    return w->fx ? ui_rect_union(r, ui_shadow_extent(r, &ui_shadow_window, s)) : r;
}

void ui_window_draw_fx(const struct ui_canvas *c, const struct ui_window *w, struct rect r, const struct surface *src,
                       bool active, enum ui_button_state close, uint32_t s, const struct ui_fonts *f)
{
    int32_t R = ui_window_fx_radius(s);
    uint32_t border = active ? ui_col(UI_C_BORDER_WINDOW) : ui_col(UI_C_BORDER_INACTIVE);
    if (ui_rect_empty(ui_rect_intersect(c->clip, ui_window_extent(w, r, s))))
        return;
    struct ui_shadow_style sh = ui_shadow_now(&ui_shadow_window);       /* 1.6a S4b */
    ui_shadow(c, r, R, &sh, s);
    if (src) {
        ui_fx_round_compose(c, r, R, ui_window_edge(s), border, src);
    } else if (ui_fx_round_save(c, r, R)) {
        win_draw(c, w, r, active, close, s, f, 0);
        ui_fx_round_compose(c, r, R, ui_window_edge(s), border, 0);
    } else {
        win_draw(c, w, r, active, close, s, f, ui_window_radius(s));    /* no scratch: as before */
    }
}

static void win_draw(const struct ui_canvas *c, const struct ui_window *w, struct rect r, bool active,
                     enum ui_button_state close, uint32_t s, const struct ui_fonts *f, int32_t R)
{
    int32_t tb = ui_window_title_h(s);
    if (ui_rect_empty(ui_rect_intersect(c->clip, r)))
        return;
    ui_fill_round(c, r, R, UI_CORNERS_ALL, ui_col(UI_C_SURFACE_WINDOW));
    ui_frame_round(c, r, R, ui_window_edge(s), UI_CORNERS_ALL, active ? ui_col(UI_C_BORDER_WINDOW) : ui_col(UI_C_BORDER_INACTIVE));
    /* 1.5 stage 8: a maximised window's client in its own size, centred
     * across the window, from its top; 1.5 stage 9: a resized one's too. */
    struct rect client = r;
    if (!w->grows && (w->maximised || (w->resizable && (r.w != w->w || r.h != w->h))))
        client = (struct rect){ r.x + (r.w - w->w) / 2, r.y, w->w, w->h };
    if (w->paint)
        w->paint(c, client, w->ctx);
    if (!w->header) {                   /* 1.6a R3: a header's client draws its own */
        int32_t ip = ui_px(16, s);
        ui_icon_draw(c, w->icon, r.x + ui_px(8, s), r.y + (tb - ip) / 2, ip, ui_col(UI_C_TEXT));
        int32_t tx = r.x + ui_px(32, s), end = win_buttons_left(w, r, s) - ui_px(8, s);
        struct ui_canvas t = { c->s, ui_rect_intersect(c->clip, (struct rect){ tx, r.y, end - tx, tb }) };
        if (!ui_rect_empty(t.clip))
            ui_text(&t, f->bold, tx, r.y + (tb - (int32_t)f->bold->height) / 2, w->title,
                    active ? ui_col(UI_C_TEXT) : ui_col(UI_C_TEXT_MUTED));
    }
    struct ui_button b = { ui_window_part_rect(w, r, s, UI_HIT_CLOSE), 0, UI_ICON_CLOSE,
                           UI_WINDOW_BUTTON_ICON };    /* 1.6a R3: 12 dp */
    ui_button_draw(c, &b, &window_close, close, false, s, f);
    if (w->buttons & UI_WIN_MAXIMISE) {
        struct ui_button mb = { ui_window_part_rect(w, r, s, UI_HIT_MAXIMISE), 0,
                                w->maximised ? UI_ICON_UNMAXIMISE : UI_ICON_MAXIMISE, UI_WINDOW_BUTTON_ICON };
        ui_button_draw(c, &mb, &win_titlebtn, w->max_st, false, s, f);
    }
    if (w->buttons & UI_WIN_MINIMISE) {
        struct ui_button nb = { ui_window_part_rect(w, r, s, UI_HIT_MINIMISE), 0, UI_ICON_MINIMISE,
                                UI_WINDOW_BUTTON_ICON };
        ui_button_draw(c, &nb, &win_titlebtn, w->min_st, false, s, f);
    }
}

/* ---- The window manager ---- */

void ui_wm_init(struct ui_wm *m, int32_t width, int32_t height, int32_t bar_y, uint32_t s, struct ui_damage *d)
{
    m->width = width;
    m->height = height;
    m->bar_y = bar_y;
    m->scale = s;
    m->damage = d;
    m->n = 0;
    m->focus = 0;
    m->x = width / 2;
    m->y = height / 2;
    m->left = false;
    m->drag = 0;
    m->pressed = 0;
    m->n_ev = 0;
    m->lost_ev = 0;
    /* 1.5 stage 8 */
    m->pressed_part = UI_HIT_CLOSE;
    m->task_pressed = 0;
    m->task_x0 = 0;
    m->task_x1 = 0;
    m->switching = false;
    m->switch_i = 0;
    m->target = 0;
    m->now = 0;
    m->click_w = 0;
    m->click_at = 0;
    m->click_x = 0;
    m->click_y = 0;
    m->press_x = 0;
    m->press_y = 0;
    m->resize = 0;                      /* 1.5 stage 9 */
    m->resize_edges = 0;
    m->dragged_away = false;            /* 1.5 stage 9b */
    m->shown_n = 0;
    m->shown_focus = 0;
    m->shown_valid = false;
    m->changes = 0;
    m->shown_changes = 0;
    m->minall_n = 0;
    m->npins = 0;                       /* 1.5 stage 15f */
    m->pin_pressed = -1;
    m->pin_open = -1;
    m->tip_slot = -1;
    m->tip_block = -1;
    m->tip_shown = -1;
    m->tip_since = 0;
    m->tip_on = false;
    m->tip_r = (struct rect){ 0, 0, 0, 0 };
    m->tip_text[0] = '\0';
    m->kfocus = -1;
    m->font = 0;
    m->nfixed = 0;                      /* 1.6a R4-2c */
    m->dock = 0;
    m->dock_lead = 0;
}

void ui_wm_clear_events(struct ui_wm *m)
{
    m->n_ev = 0;
}

/* An event with a state (1.5 stage 8: the button states' events); 1.5
 * stage 9b: the event kept (or none: the list full). */
static struct ui_wm_event *event_state(struct ui_wm *m, enum ui_wm_event_kind kind, struct ui_window *w,
                                       enum ui_button_state st)
{
    if (m->n_ev >= UI_WM_EVENTS) {
        m->lost_ev++;
        return 0;
    }
    struct ui_wm_event *e = &m->ev[m->n_ev++];
    e->kind = kind;
    e->w = w;
    e->r = w ? w->r : (struct rect){ 0, 0, 0, 0 };
    e->state = st;
    e->sc = UI_SC_UP;
    e->count = 0;
    e->restored = false;
    e->text = 0;                        /* 1.5 stage 15f */
    return e;
}

static void event(struct ui_wm *m, enum ui_wm_event_kind kind, struct ui_window *w)
{
    event_state(m, kind, w, w ? w->close : UI_BUTTON_NORMAL);
}

static void damage(struct ui_wm *m, struct rect r)
{
    if (m->damage)
        ui_damage_add(m->damage, r);
}

/* 1.6a R1: a window's own pixels changed or moved: with fx, its shadow's
 * too (ui_window_extent). */
static void win_damage(struct ui_wm *m, const struct ui_window *w)
{
    damage(m, ui_window_extent(w, w->r, m->scale));
}

/* 1.5 stage 8: the taskbar buttons changed (their number, a state, the
 * focus, the Alt+Tab mark): the whole strip is drawn again. */
static void task_damage(struct ui_wm *m)
{
    damage(m, ui_wm_task_strip(m));
}

/* Removes w from list a of n entries (if it is there); true if it was. */
static bool win_list_remove(struct ui_window **a, uint32_t n, const struct ui_window *w)
{
    for (uint32_t i = 0; i < n; i++)
        if (a[i] == w) {
            for (uint32_t k = i; k + 1 < n; k++)
                a[k] = a[k + 1];
            return true;
        }
    return false;
}

/* The top window that is not minimised, or none. */
static struct ui_window *win_top_shown(const struct ui_wm *m)
{
    for (uint32_t i = m->n; i-- > 0;)
        if (!m->z[i]->minimised)
            return m->z[i];
    return 0;
}

/* w's look changed (focus or close button): its surface needs painting again. */
static void look_changed(struct ui_wm *m, struct ui_window *w)
{
    w->dirty = true;
    win_damage(m, w);
}

static int32_t win_clamp(int64_t v, int64_t lo, int64_t hi)
{
    if (v > hi)
        v = hi;
    if (v < lo)
        v = lo;
    return (int32_t)v;
}

struct rect ui_wm_clamp(const struct ui_wm *m, struct rect r)
{
    int32_t keep = ui_px(48, m->scale);
    int64_t ymax = (int64_t)m->bar_y - r.h;
    r.x = win_clamp(r.x, (int64_t)keep - r.w, (int64_t)m->width - keep);
    r.y = win_clamp(r.y, 0, ymax < 0 ? 0 : ymax);
    return r;
}

static bool place_taken(const struct ui_wm *m, int32_t x, int32_t y)
{
    for (uint32_t i = 0; i < m->n; i++)
        if (m->z[i]->r.x == x && m->z[i]->r.y == y)
            return true;
    return false;
}

struct rect ui_wm_place(const struct ui_wm *m, int32_t w, int32_t h)
{
    int32_t step = ui_px(24, m->scale);
    int32_t x = (m->width - w) / 2, y = (m->bar_y - h) / 2;
    if (y < 0)
        y = 0;
    for (uint32_t i = 0; i < UI_WINDOWS_MAX && place_taken(m, x, y); i++) {
        x += step;
        y += step;
    }
    return ui_wm_clamp(m, (struct rect){ x, y, w, h });
}

enum ui_hit ui_wm_hit(const struct ui_wm *m, int32_t x, int32_t y, struct ui_window **w)
{
    *w = 0;
    if (m->dock && y < m->bar_y) {      /* 1.6a R4-2c: a magnified tile, drawn over the windows */
        struct ui_task_slot sl[UI_TASK_SLOTS];
        uint32_t n = ui_wm_task_slots(m, sl);
        int k = ui_wm_task_at(m, x, y);
        if (k >= 0 && (uint32_t)k < n) {
            *w = sl[k].w;
            return sl[k].w ? UI_HIT_TASKBUTTON : UI_HIT_TASKPIN;
        }
    }
    for (uint32_t i = m->n; i-- > 0;) {
        struct ui_window *win = m->z[i];
        if (win->minimised || !ui_rect_contains(win->r, x, y))     /* 1.5 stage 8: minimised: no hit */
            continue;
        *w = win;
        if (ui_rect_contains(ui_window_part_rect(win, win->r, m->scale, UI_HIT_CLOSE), x, y))
            return UI_HIT_CLOSE;
        if (ui_rect_contains(ui_window_part_rect(win, win->r, m->scale, UI_HIT_MAXIMISE), x, y))
            return UI_HIT_MAXIMISE;
        if (ui_rect_contains(ui_window_part_rect(win, win->r, m->scale, UI_HIT_MINIMISE), x, y))
            return UI_HIT_MINIMISE;
        if (ui_window_edges(win, win->r, m->scale, x, y))   /* 1.5 stage 9: after the buttons */
            return UI_HIT_RESIZE;
        if (win->header && win->grip.w < 0)     /* 1.6a S4c-2: a header with no free part moves nothing */
            return UI_HIT_BODY;
        if (win->header) {              /* 1.6a R3: only the grip of a header */
            struct rect g = ui_rect_empty(win->grip)
                ? (struct rect){ 0, 0, win_buttons_left(win, win->r, m->scale) - win->r.x,
                                 ui_window_head_h(win, m->scale) }
                : win->grip;
            g.x += win->r.x;
            g.y += win->r.y;
            return ui_rect_contains(g, x, y) ? UI_HIT_TITLE : UI_HIT_BODY;
        }
        if (y < (int64_t)win->r.y + ui_window_title_h(m->scale))
            return UI_HIT_TITLE;
        return UI_HIT_BODY;
    }
    if (y >= m->bar_y) {
        /* 1.5 stage 8: the window buttons; 1.5 stage 15f: the pins' first */
        struct ui_task_slot sl[UI_TASK_SLOTS];
        uint32_t n = ui_wm_task_slots(m, sl);
        int k = ui_wm_task_at(m, x, y);
        if (k >= 0 && (uint32_t)k < n) {
            *w = sl[k].w;
            return sl[k].w ? UI_HIT_TASKBUTTON : UI_HIT_TASKPIN;
        }
        return UI_HIT_TASKBAR;
    }
    return UI_HIT_DESKTOP;
}

static int find(const struct ui_wm *m, const struct ui_window *w)
{
    for (uint32_t i = 0; i < m->n; i++)
        if (m->z[i] == w)
            return (int)i;
    return -1;
}

static void set_focus(struct ui_wm *m, struct ui_window *w)
{
    if (m->focus == w)
        return;
    struct ui_window *old = m->focus;
    m->focus = w;
    if (old)
        look_changed(m, old);
    task_damage(m);                     /* 1.5 stage 8: the focused window's button */
    if (w) {
        /* 1.5 stage 8: most recently focused first. */
        if (win_list_remove(m->mru, m->n, w))
            for (uint32_t k = m->n - 1; k > 0; k--)
                m->mru[k] = m->mru[k - 1];
        m->mru[0] = w;
        look_changed(m, w);
        event(m, UI_EV_FOCUS, w);
    } else {
        event(m, UI_EV_UNFOCUS, 0);
    }
}

static void raise_window(struct ui_wm *m, struct ui_window *w)
{
    int i = find(m, w);
    if (i < 0 || (uint32_t)i == m->n - 1)
        return;
    for (uint32_t k = (uint32_t)i; k + 1 < m->n; k++)
        m->z[k] = m->z[k + 1];
    m->z[m->n - 1] = w;
    win_damage(m, w);
    event(m, UI_EV_RAISE, w);
}

/* 1.5 stage 8: a taskbar button's state (as the M button's): pressed while
 * the button pressed on it is held over it; hover while the pointer is over
 * it with no button held and nothing pressed; else normal. */
static enum ui_button_state win_task_state(const struct ui_wm *m, const struct ui_window *w)
{
    if (!w->open || m->drag || m->resize)   /* 1.5 stage 9: a resize as a drag */
        return UI_BUTTON_NORMAL;
    struct ui_window *at;
    bool over = ui_wm_hit(m, m->x, m->y, &at) == UI_HIT_TASKBUTTON && at == w;
    if (m->task_pressed)
        return m->task_pressed == w && over ? UI_BUTTON_PRESSED : UI_BUTTON_NORMAL;
    return over && !m->left && !m->pressed && m->pin_pressed < 0 ? UI_BUTTON_HOVER : UI_BUTTON_NORMAL;
}

/* The title-bar buttons' and the taskbar buttons' states, after any change
 * of the pointer or the windows (1.5 stage 8: close, maximise, minimise,
 * then the taskbar button, window by window from the bottom). */
static void update_close_states(struct ui_wm *m)
{
    for (uint32_t i = 0; i < m->n; i++) {
        struct ui_window *w = m->z[i];
        enum ui_button_state st = ui_wm_close_state(m, w);
        if (st != w->close) {
            w->close = st;
            w->dirty = true;
            damage(m, ui_window_part_rect(w, w->r, m->scale, UI_HIT_CLOSE));     /* 1.6a R3: a header's too */
            event(m, UI_EV_CLOSE_STATE, w);
        }
        st = ui_wm_part_state(m, w, UI_HIT_MAXIMISE);
        if (st != w->max_st) {
            w->max_st = st;
            w->dirty = true;
            damage(m, ui_window_part_rect(w, w->r, m->scale, UI_HIT_MAXIMISE));
            event_state(m, UI_EV_MAX_STATE, w, st);
        }
        st = ui_wm_part_state(m, w, UI_HIT_MINIMISE);
        if (st != w->min_st) {
            w->min_st = st;
            w->dirty = true;
            damage(m, ui_window_part_rect(w, w->r, m->scale, UI_HIT_MINIMISE));
            event_state(m, UI_EV_MIN_STATE, w, st);
        }
        st = win_task_state(m, w);
        if (st != w->task_st) {
            w->task_st = st;
            task_damage(m);
            event_state(m, UI_EV_TASK_STATE, w, st);
        }
    }
    win_pin_states(m);                  /* 1.5 stage 15f */
    win_tip_update(m);
}

enum ui_button_state ui_wm_part_state(const struct ui_wm *m, const struct ui_window *w, enum ui_hit part)
{
    if (!w->open || m->drag || m->resize || w->minimised)      /* 1.5 stage 9: a resize as a drag */
        return UI_BUTTON_NORMAL;
    struct ui_window *at;
    bool over = ui_wm_hit(m, m->x, m->y, &at) == part && at == w;
    if (m->pressed)
        return m->pressed == w && m->pressed_part == part && over ? UI_BUTTON_PRESSED : UI_BUTTON_NORMAL;
    return over && !m->left ? UI_BUTTON_HOVER : UI_BUTTON_NORMAL;
}

enum ui_button_state ui_wm_close_state(const struct ui_wm *m, const struct ui_window *w)
{
    return ui_wm_part_state(m, w, UI_HIT_CLOSE);
}

bool ui_wm_open(struct ui_wm *m, struct ui_window *w)
{
    if (!w->open) {
        if (m->n >= UI_WINDOWS_MAX)
            return false;
        w->r = ui_wm_place(m, w->w, w->h);
        w->open = true;
        w->close = UI_BUTTON_NORMAL;
        w->min_st = UI_BUTTON_NORMAL;       /* 1.5 stage 8 */
        w->max_st = UI_BUTTON_NORMAL;
        w->task_st = UI_BUTTON_NORMAL;
        w->minimised = false;
        w->maximised = false;
        w->snapped = UI_SNAP_NONE;          /* 1.5 stage 9b */
        w->dirty = true;
        m->changes++;
        m->order[m->n] = w;
        m->mru[m->n] = w;
        m->z[m->n++] = w;
        win_damage(m, w);
        task_damage(m);
        event(m, UI_EV_OPEN, w);
    } else if (w->minimised) {
        ui_wm_activate(m, w);               /* 1.5 stage 8: restored, raised and focused */
        return true;
    } else {
        raise_window(m, w);
    }
    set_focus(m, w);
    update_close_states(m);
    return true;
}

static void close_window(struct ui_wm *m, struct ui_window *w, enum ui_wm_event_kind why)
{
    int i = find(m, w);
    if (i < 0)
        return;
    for (uint32_t k = (uint32_t)i; k + 1 < m->n; k++)
        m->z[k] = m->z[k + 1];
    win_list_remove(m->order, m->n, w);     /* 1.5 stage 8 */
    win_list_remove(m->mru, m->n, w);
    m->n--;
    m->changes++;                           /* 1.5 stage 9b */
    w->open = false;
    w->close = UI_BUTTON_NORMAL;
    if (m->pressed == w)
        m->pressed = 0;
    if (m->drag == w)
        m->drag = 0;
    if (m->resize == w)                     /* 1.5 stage 9 */
        m->resize = 0;
    if (m->task_pressed == w)
        m->task_pressed = 0;
    if (m->click_w == w)
        m->click_w = 0;
    if (m->switching && m->target == w) {   /* the marked window gone: no switch */
        m->switching = false;
        m->target = 0;
    }
    win_damage(m, w);
    task_damage(m);
    event(m, why, w);
    if (m->focus == w) {
        m->focus = 0;
        struct ui_window *top = win_top_shown(m);       /* 1.5 stage 8: not a minimised one */
        if (top)
            set_focus(m, top);
        else
            event(m, UI_EV_UNFOCUS, 0);
    }
}

/* 1.5 stage 8: minimise, restore, maximise (ui_window.h). */
void ui_wm_minimise(struct ui_wm *m, struct ui_window *w)
{
    if (!w->open || w->minimised)
        return;
    w->minimised = true;
    m->changes++;                           /* 1.5 stage 9b */
    if (m->drag == w)
        m->drag = 0;
    if (m->resize == w)                     /* 1.5 stage 9 */
        m->resize = 0;
    if (m->pressed == w)
        m->pressed = 0;
    if (m->click_w == w)
        m->click_w = 0;
    win_damage(m, w);
    task_damage(m);
    event(m, UI_EV_MINIMISE, w);
    if (m->focus == w) {
        m->focus = 0;
        look_changed(m, w);
        struct ui_window *top = win_top_shown(m);
        if (top)
            set_focus(m, top);
        else
            event(m, UI_EV_UNFOCUS, 0);
    }
}

void ui_wm_activate(struct ui_wm *m, struct ui_window *w)
{
    if (!w->open)
        return;
    if (w->minimised) {
        w->minimised = false;
        w->dirty = true;
        m->changes++;                       /* 1.5 stage 9b */
        win_damage(m, w);
        task_damage(m);
        event(m, UI_EV_RESTORE, w);
    }
    raise_window(m, w);
    set_focus(m, w);
    update_close_states(m);
}

void ui_wm_toggle_maximise(struct ui_wm *m, struct ui_window *w)
{
    if (!w->open || w->minimised || !(w->buttons & UI_WIN_MAXIMISE))
        return;
    win_damage(m, w);
    if (w->maximised) {
        w->maximised = false;
        w->r = w->normal_r;
    } else {
        if (!w->snapped)                    /* 1.5 stage 9b: a snapped window keeps its kept rectangle */
            w->normal_r = w->r;
        w->snapped = UI_SNAP_NONE;
        w->maximised = true;
        w->r = (struct rect){ 0, 0, m->width, m->bar_y };
    }
    w->dirty = true;
    m->changes++;                           /* 1.5 stage 9b */
    win_damage(m, w);
    event(m, w->maximised ? UI_EV_MAXIMISE : UI_EV_UNMAXIMISE, w);
}

static int32_t win_abs(int32_t v)
{
    return v < 0 ? -v : v;
}

static void press(struct ui_wm *m)
{
    struct ui_window *w;
    enum ui_hit hit = ui_wm_hit(m, m->x, m->y, &w);
    /* 1.5 stage 8: a click is two presses' business (the double click). */
    struct ui_window *click = m->click_w;
    bool dclick = click && click == w && hit == UI_HIT_TITLE && m->now - m->click_at <= UI_WM_DCLICK_TICKS &&
                  win_abs(m->x - m->click_x) <= ui_px(4, m->scale) && win_abs(m->y - m->click_y) <= ui_px(4, m->scale);
    m->click_w = 0;
    m->press_x = m->x;
    m->press_y = m->y;
    ui_wm_tip_press(m);                     /* 1.5 stage 15f: the tooltip hidden, the keyboard focus left */
    if (hit == UI_HIT_TASKBUTTON) {         /* 1.5 stage 8: pressed; its action on the release */
        m->task_pressed = w;
        return;
    }
    if (hit == UI_HIT_TASKPIN) {            /* 1.5 stage 15f: a pin's button; opened on the release */
        struct ui_task_slot sl[UI_TASK_SLOTS];
        uint32_t n = ui_wm_task_slots(m, sl);
        int k = ui_wm_task_at(m, m->x, m->y);
        if (k >= 0 && (uint32_t)k < n)
            m->pin_pressed = sl[k].pin;
        return;
    }
    if (hit == UI_HIT_TASKBAR)
        return;
    if (hit == UI_HIT_DESKTOP) {
        set_focus(m, 0);
        return;
    }
    raise_window(m, w);
    set_focus(m, w);
    if (hit == UI_HIT_CLOSE || hit == UI_HIT_MINIMISE || hit == UI_HIT_MAXIMISE) {
        m->pressed = w;
        m->pressed_part = hit;
    } else if (hit == UI_HIT_RESIZE) {      /* 1.5 stage 9: the grab band */
        m->resize = w;
        m->resize_edges = ui_window_edges(w, w->r, m->scale, m->x, m->y);
        m->grab_x = m->x;
        m->grab_y = m->y;
        m->grab_r = w->r;
    } else if (hit == UI_HIT_TITLE && dclick && (w->buttons & UI_WIN_MAXIMISE)) {
        ui_wm_toggle_maximise(m, w);        /* 1.5 stage 8: the double click; no drag */
    } else if (hit == UI_HIT_TITLE) {
        m->drag = w;
        m->grab_x = m->x;
        m->grab_y = m->y;
        m->grab_r = w->r;
        m->dragged_away = false;            /* 1.5 stage 9b */
    }
}

/* ---- 1.5 stage 9b: snapping ---- */

int32_t ui_window_snap_zone(uint32_t s)
{
    return ui_px(4, s);
}

struct rect ui_wm_half_rect(const struct ui_wm *m, uint32_t side)
{
    int32_t half = m->width / 2;
    if (side == UI_SNAP_LEFT)
        return (struct rect){ 0, 0, half, m->bar_y };
    return (struct rect){ half, 0, m->width - half, m->bar_y };
}

/* w may fill half `side`: resizable, and its minimum fits the half. */
static bool win_half_fits(const struct ui_wm *m, const struct ui_window *w, uint32_t side)
{
    struct rect h = ui_wm_half_rect(m, side);
    return w->resizable && h.w >= w->min_w && h.h >= w->min_h;
}

/* w takes rectangle r as snapped half `side` (UI_SNAP_NONE: as itself again). */
static void win_place(struct ui_wm *m, struct ui_window *w, struct rect r, uint32_t side)
{
    win_damage(m, w);
    w->r = r;
    w->snapped = side;
    w->dirty = true;
    win_damage(m, w);
    m->changes++;
}

bool ui_wm_snap(struct ui_wm *m, struct ui_window *w, uint32_t side)
{
    if (!w->open || w->minimised)
        return false;
    if (side == UI_SNAP_NONE || (w->snapped && w->snapped != side)) {
        if (!w->snapped)
            return false;
        win_place(m, w, w->normal_r, UI_SNAP_NONE);
        event(m, UI_EV_UNSNAP, w);
        return true;
    }
    if (w->snapped == side || !win_half_fits(m, w, side))
        return false;
    if (!w->maximised)
        w->normal_r = w->r;
    w->maximised = false;
    win_place(m, w, ui_wm_half_rect(m, side), side);
    struct ui_wm_event *e = event_state(m, UI_EV_SNAP, w, UI_BUTTON_NORMAL);
    if (e)
        e->count = side;
    return true;
}

/* A drag ended with the pointer in a snap zone above the taskbar: the top
 * maximises a window that can maximise, the left or right edge snaps a
 * window whose minimum fits that half; the rectangle the drag began with is
 * kept. True if it snapped. */
static bool win_snap_release(struct ui_wm *m, struct ui_window *w)
{
    int32_t z = ui_window_snap_zone(m->scale);
    if (m->y >= m->bar_y)
        return false;
    if (m->y < z) {
        if (!(w->buttons & UI_WIN_MAXIMISE))
            return false;
        w->normal_r = m->grab_r;
        w->maximised = true;
        win_place(m, w, (struct rect){ 0, 0, m->width, m->bar_y }, UI_SNAP_NONE);
        event(m, UI_EV_MAXIMISE, w);
        return true;
    }
    uint32_t side = m->x < z ? UI_SNAP_LEFT : (int64_t)m->x >= (int64_t)m->width - z ? UI_SNAP_RIGHT : UI_SNAP_NONE;
    if (side == UI_SNAP_NONE || !win_half_fits(m, w, side))
        return false;
    w->normal_r = m->grab_r;
    win_place(m, w, ui_wm_half_rect(m, side), side);
    struct ui_wm_event *e = event_state(m, UI_EV_SNAP, w, UI_BUTTON_NORMAL);
    if (e)
        e->count = side;
    return true;
}

/* A title-bar drag of a maximised or snapped window moved more than 4 dp:
 * restored at its kept size under the pointer, and the drag goes on. */
static void win_drag_away(struct ui_wm *m, struct ui_window *w, int32_t x, int32_t y)
{
    struct rect r = w->r, n = w->normal_r;
    int64_t ox = (int64_t)m->grab_x - r.x, oy = (int64_t)m->grab_y - r.y;
    int64_t nx = (int64_t)x - (r.w > 0 ? ox * n.w / r.w : 0), ny = (int64_t)y - oy;
    struct rect to = ui_wm_clamp(m, (struct rect){ win_clamp(nx, INT32_MIN, INT32_MAX),
                                                   win_clamp(ny, INT32_MIN, INT32_MAX), n.w, n.h });
    bool was_max = w->maximised;
    w->maximised = false;
    win_place(m, w, to, UI_SNAP_NONE);
    event(m, was_max ? UI_EV_UNMAXIMISE : UI_EV_UNSNAP, w);
    m->grab_x = x;
    m->grab_y = y;
    m->grab_r = to;
    m->dragged_away = true;
}

/* 1.5 stage 9: a resize ends (the release, or the menus taking the pointer):
 * its event if the rectangle changed. */
static void win_resize_end(struct ui_wm *m)
{
    struct ui_window *w = m->resize;
    if (!w)
        return;
    m->resize = 0;
    struct rect g = m->grab_r;
    if (w->r.x != g.x || w->r.y != g.y || w->r.w != g.w || w->r.h != g.h)
        event(m, UI_EV_RESIZE, w);
}

static void release(struct ui_wm *m)
{
    win_resize_end(m);                      /* 1.5 stage 9 */
    if (m->drag) {
        struct ui_window *w = m->drag;
        m->drag = 0;
        /* 1.5 stage 9b: a drag that moved (or dragged the window away)
         * may end in a snap zone: snapped, no drag event. */
        bool moved = w->r.x != m->grab_r.x || w->r.y != m->grab_r.y || m->dragged_away;
        if (moved) {
            if (!win_snap_release(m, w))
                event(m, UI_EV_DRAG, w);
        } else {                            /* 1.5 stage 8: a click on the title bar */
            m->click_w = w;
            m->click_at = m->now;
            m->click_x = m->press_x;
            m->click_y = m->press_y;
        }
    }
    if (m->pressed) {
        struct ui_window *w = m->pressed, *at;
        enum ui_hit part = m->pressed_part;
        m->pressed = 0;
        if (ui_wm_hit(m, m->x, m->y, &at) == part && at == w) {
            if (part == UI_HIT_CLOSE)
                close_window(m, w, UI_EV_CLOSE_BUTTON);
            else if (part == UI_HIT_MINIMISE)
                ui_wm_minimise(m, w);
            else
                ui_wm_toggle_maximise(m, w);
        }
    }
    if (m->task_pressed) {                  /* 1.5 stage 8: the taskbar button's click */
        struct ui_window *w = m->task_pressed, *at;
        m->task_pressed = 0;
        if (ui_wm_hit(m, m->x, m->y, &at) == UI_HIT_TASKBUTTON && at == w) {
            if (w->minimised)
                ui_wm_activate(m, w);
            else if (m->focus == w)
                ui_wm_minimise(m, w);
            else
                ui_wm_activate(m, w);
        }
    }
    if (m->pin_pressed >= 0) {              /* 1.5 stage 15f: a pin's button clicked */
        int p = m->pin_pressed;
        struct ui_task_slot sl[UI_TASK_SLOTS];
        uint32_t n = ui_wm_task_slots(m, sl);
        int k = ui_wm_task_at(m, m->x, m->y);
        m->pin_pressed = -1;
        if (k >= 0 && (uint32_t)k < n && sl[k].pin == p && !sl[k].w && (uint32_t)p < m->npins) {
            m->pin_open = p;
            struct ui_wm_event *e = event_state(m, UI_EV_PIN_OPEN, 0, UI_BUTTON_NORMAL);
            if (e) {
                e->count = (uint32_t)p;
                e->text = m->pins[p].title;
            }
        }
    }
}

void ui_wm_pointer(struct ui_wm *m, int32_t x, int32_t y, bool down, bool up)
{
    m->x = x;
    m->y = y;
    /* 1.5 stage 9b: a maximised or snapped window stays until the pointer
     * is more than 4 dp from the press, then it is dragged away. */
    if (m->drag && (m->drag->maximised || m->drag->snapped)) {
        int64_t z = ui_window_snap_zone(m->scale), dx = (int64_t)x - m->grab_x, dy = (int64_t)y - m->grab_y;
        if (dx > z || dx < -z || dy > z || dy < -z)
            win_drag_away(m, m->drag, x, y);
    }
    if (m->drag && !m->drag->maximised && !m->drag->snapped) {     /* 1.5 stage 8: a maximised window stays */
        struct ui_window *w = m->drag;
        struct rect r = m->grab_r;
        r.x = win_clamp((int64_t)r.x + x - m->grab_x, INT32_MIN, INT32_MAX);
        r.y = win_clamp((int64_t)r.y + y - m->grab_y, INT32_MIN, INT32_MAX);
        r = ui_wm_clamp(m, r);
        if (r.x != w->r.x || r.y != w->r.y) {
            win_damage(m, w);
            w->r = r;
            win_damage(m, w);
        }
    }
    if (m->resize) {                        /* 1.5 stage 9 */
        struct ui_window *w = m->resize;
        struct rect r = ui_wm_resize_rect(m, w, m->grab_r, m->resize_edges, (int64_t)x - m->grab_x,
                                          (int64_t)y - m->grab_y);
        if (r.x != w->r.x || r.y != w->r.y || r.w != w->r.w || r.h != w->r.h) {
            win_damage(m, w);
            w->r = r;
            w->dirty = true;                /* its surface painted again at the new size */
            win_damage(m, w);
        }
    }
    if (down && !m->left) {
        m->left = true;
        press(m);
    }
    if (up && m->left) {
        m->left = false;
        release(m);
    }
    update_close_states(m);
}

bool ui_wm_esc(struct ui_wm *m)
{
    struct ui_window *w = m->focus;
    if (!w || !w->esc_closes)
        return false;
    close_window(m, w, UI_EV_CLOSE_ESC);
    update_close_states(m);
    return true;
}

void ui_wm_cancel(struct ui_wm *m)
{
    if (!m->left)
        return;
    m->left = false;
    win_resize_end(m);                      /* 1.5 stage 9 */
    if (m->drag) {
        struct ui_window *w = m->drag;
        m->drag = 0;
        if (w->r.x != m->grab_r.x || w->r.y != m->grab_r.y)
            event(m, UI_EV_DRAG, w);
    }
    m->pressed = 0;
    m->task_pressed = 0;                    /* 1.5 stage 8 */
    m->pin_pressed = -1;                    /* 1.5 stage 15f */
    m->click_w = 0;
    update_close_states(m);
}

enum ui_key_route ui_wm_key(struct ui_wm *m, struct ui_window *console, bool pressed, bool esc)
{
    if (!m->focus) {
        if (!pressed || !ui_wm_open(m, console))
            return UI_KEY_TAKEN;
        return UI_KEY_OPENED;
    }
    if (m->focus == console)
        return UI_KEY_TO_CONSOLE;
    if (pressed && esc)
        ui_wm_esc(m);
    return UI_KEY_TAKEN;
}

/* ---- 1.5 stage 8: the taskbar's window buttons, the middle button, Alt+Tab ---- */

void ui_wm_set_taskbar(struct ui_wm *m, int32_t x0, int32_t x1)
{
    m->task_x0 = x0;
    m->task_x1 = x1;
}

void ui_wm_set_dock(struct ui_wm *m, const struct dock *d, int32_t lead)
{
    m->dock = d;
    m->dock_lead = lead;
}

/* 1.5 stage 15f: every button 40 dp wide (icon-only), 4 dp apart. 1.6a
 * R4-2c: with a dock, its tile as drawn. */
struct rect ui_wm_task_rect(const struct ui_wm *m, uint32_t k)
{
    struct ui_task_slot sl[UI_TASK_SLOTS];
    if (k >= ui_wm_task_slots(m, sl))
        return (struct rect){ 0, 0, 0, 0 };
    if (m->dock) {
        int64_t i = (int64_t)m->dock_lead + k;
        if (i >= m->dock->n || m->dock->kind[i] != DOCK_KIND_TILE)
            return (struct rect){ 0, 0, 0, 0 };
        return m->dock->item[i];
    }
    int32_t top = m->bar_y + ui_window_edge(m->scale), bw = ui_px(40, m->scale), gap = ui_px(4, m->scale);
    int32_t x = m->task_x0 + (int32_t)k * (bw + gap);
    if ((int64_t)x + bw > m->task_x1)       /* past the span: neither drawn nor hit */
        return (struct rect){ 0, 0, 0, 0 };
    return (struct rect){ x, top, bw, m->height - top };
}

struct rect ui_wm_task_strip(const struct ui_wm *m)
{
    if (m->dock)                        /* 1.6a R4-2c: every tile as drawn, and the dots under them */
        return ui_rect_inflate(m->dock->bounds, ui_px(8, m->scale));
    int32_t top = m->bar_y + ui_window_edge(m->scale);
    return (struct rect){ m->task_x0, top, m->task_x1 - m->task_x0, m->height - top };
}

/* The colour under (x, y) before a state mark is drawn there (ui_trace.h). */
static void win_trace(const struct ui_canvas *c, int kind, uint32_t rgb, int64_t x, int64_t y)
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

/* 1.6a R4-2c: a tile (the rules in ui_window.h); 1.6a R4-3: shared with the
 * M panel and the App grid (ui_wm_tile_paint). */
void ui_wm_tile_paint(const struct ui_canvas *in, struct rect b, int32_t R, uint32_t tile, int icon, bool pressed,
                      int32_t edge)
{
    uint32_t fill = tile ? tile : UI_TILE_PIN;
    if (pressed)
        fill = ui_mix(fill, UI_TASK_PRESS_RGB, UI_TASK_PRESS_MIX);
    ui_fill_round_aa(in, b, R, fill, 256);
    UI_TRACE_PAIR(UI_TRACE_TILE_MARK, 1, 0);    /* the edge's pairs are a tile's (ui_trace.h) */
    ui_frame_round_aa(in, b, R, edge, ui_theme_cur.edge, UI_TASK_EDGE_ALPHA);
    UI_TRACE_PAIR(UI_TRACE_TILE_MARK, 0, 0);
    int32_t ip = b.w * 60 / 100, ix = b.x + (b.w - ip) / 2, iy = b.y + (b.h - ip) / 2;
    if (tile && icon >= UI_CICON_FIRST) {
        /* An app's tile (its own colour): the icon in white, a colour
         * icon as its white silhouette (C7.3: white on the tiles; its
         * own tints on Files' blue are under 3:1); the pair traced, as
         * the mono drawing records none. */
        win_trace(in, UI_TRACE_ICON, UI_TILE_ICON, (int64_t)b.x + b.w / 2, (int64_t)b.y + b.h / 2);
        ui_cicon_draw_mono(in, icon, ix, iy, ip, UI_TILE_ICON);
    } else {                        /* a pin with no app colour: a colour icon keeps its tints */
        ui_theme_on_slate(true);        /* 1.6a S4b: the tile is slate in Light too: Dark's tints there */
        ui_icon_draw(in, icon, ix, iy, ip, icon >= UI_CICON_FIRST ? ui_rgb(UI_TOK(UI_C_TEXT)) : UI_TILE_ICON);
        ui_theme_on_slate(false);
    }
}

/* 1.6a R4-2c: the tiles (the rules in ui_window.h). */
static void win_draw_tiles(const struct ui_canvas *c, const struct ui_wm *m)
{
    uint32_t s = m->scale;
    struct ui_task_slot sl[UI_TASK_SLOTS];
    uint32_t n = ui_wm_task_slots(m, sl);
    int32_t g = ui_px(2, s), dot = ui_px(5, s);
    for (uint32_t k = 0; k < n; k++) {
        const struct ui_window *w = sl[k].w;
        struct rect b = ui_wm_task_rect(m, k);
        struct rect all = ui_rect_inflate(b, 2 * g);
        all.h += ui_px(4, s) + dot;
        struct ui_canvas in = { c->s, ui_rect_intersect(c->clip, all) };
        if (ui_rect_empty(b) || ui_rect_empty(in.clip))
            continue;
        const struct ui_task_pin *p = sl[k].pin >= 0 ? &m->pins[sl[k].pin] : 0;
        enum ui_button_state st = w ? w->task_st : p->st;
        uint32_t tile = w && w->tile ? w->tile : p && p->tile ? p->tile : 0;
        int32_t R = ui_px(UI_TASK_TILE_RADIUS, s);
        ui_wm_tile_paint(&in, b, R, tile, p ? p->icon : w->icon, st == UI_BUTTON_PRESSED, ui_px(1, s));
        if (w) {                        /* the open dot (accent.2, C7.3), half strength while minimised */
            struct rect d = { b.x + (b.w - dot) / 2, b.y + b.h + ui_px(4, s), dot, dot };
            uint32_t dc = ui_col(UI_C_ACCENT_2);
            win_trace(&in, UI_TRACE_STATE, dc, (int64_t)d.x + d.w / 2, (int64_t)d.y + d.h / 2);
            ui_fill_round_aa(&in, d, dot / 2, dc, w->minimised ? ui_mixv(UI_X_DOT_MIN) : 256);
        }
        if ((m->switching && w && m->target == w) || m->kfocus == (int)k) {  /* the Alt+Tab mark, the focus */
            struct rect ring = ui_rect_inflate(b, 2 * g);
            win_trace(&in, UI_TRACE_STATE, ui_col(UI_C_ACCENT), (int64_t)ring.x + ring.w / 2, ring.y);
            ui_frame_round_aa(&in, ring, R + 2 * g, g, ui_col(UI_C_ACCENT), 256);
        }
    }
}

void ui_wm_draw_taskbar(const struct ui_canvas *c, const struct ui_wm *m, const struct ui_fonts *f)
{
    (void)f;                            /* 1.5 stage 15f: icon-only (the title in the tooltip) */
    if (m->dock) {
        win_draw_tiles(c, m);
        return;
    }
    uint32_t s = m->scale;
    struct ui_task_slot sl[UI_TASK_SLOTS];
    uint32_t n = ui_wm_task_slots(m, sl);
    for (uint32_t k = 0; k < n; k++) {
        const struct ui_window *w = sl[k].w;
        struct rect b = ui_wm_task_rect(m, k);
        struct ui_canvas in = { c->s, ui_rect_intersect(c->clip, b) };
        if (ui_rect_empty(b) || ui_rect_empty(in.clip))
            continue;
        enum ui_button_state st = w ? w->task_st : m->pins[sl[k].pin].st;
        bool focused = w && m->focus == w, pressed = st == UI_BUTTON_PRESSED;
        bool line_long = w && (focused || pressed);
        if (focused || pressed || st == UI_BUTTON_HOVER) {
            win_trace(&in, line_long ? UI_TRACE_CARRIED_BAR : UI_TRACE_CARRIED_POINTER, ui_col(UI_C_SURFACE_ACTIVE),
                      (int64_t)b.x + b.w / 2, (int64_t)b.y + b.h / 2);
            ui_fill(&in, b, ui_col(UI_C_SURFACE_ACTIVE));
        }
        if (w) {                        /* a window: the line under its icon (24 dp focused or pressed) */
            int32_t h = ui_px(2, s), lw = ui_px(line_long ? 24 : 16, s);
            struct rect line = { b.x + (b.w - lw) / 2, b.y + b.h - h, lw, h };
            win_trace(&in, UI_TRACE_STATE, ui_col(UI_C_ACCENT), (int64_t)line.x + line.w / 2, line.y);
            ui_fill(&in, line, ui_col(UI_C_ACCENT));
        }
        int icon = sl[k].pin >= 0 ? m->pins[sl[k].pin].icon : w->icon;
        int32_t ip = ui_px(24, s);
        ui_icon_draw(&in, icon, b.x + (b.w - ip) / 2, b.y + (b.h - ip) / 2, ip,
                     icon >= UI_CICON_FIRST ? ui_col(UI_C_TEXT) : ui_col(UI_C_ACCENT));
        if ((m->switching && w && m->target == w) || m->kfocus == (int)k) {  /* the Alt+Tab mark, the focus */
            int32_t g = ui_px(2, s);
            struct rect ring = ui_rect_inflate(b, -g);
            win_trace(&in, UI_TRACE_STATE, ui_col(UI_C_ACCENT), (int64_t)ring.x + ring.w / 2, ring.y);
            ui_frame_round(&in, ring, ui_px(4, s), g, UI_CORNERS_ALL, ui_col(UI_C_ACCENT));
        }
    }
}

void ui_wm_set_now(struct ui_wm *m, uint64_t now)
{
    m->now = now;
}

void ui_wm_close_menu(struct ui_wm *m, struct ui_window *w)
{
    if (!w || !w->open)
        return;
    close_window(m, w, UI_EV_CLOSE_MENU);
    update_close_states(m);
}

void ui_wm_middle(struct ui_wm *m, int32_t x, int32_t y)
{
    struct ui_window *w;
    m->x = x;
    m->y = y;
    if (ui_wm_hit(m, x, y, &w) == UI_HIT_TASKBUTTON)
        close_window(m, w, UI_EV_CLOSE_MIDDLE);
    update_close_states(m);
}

bool ui_wm_switch_step(struct ui_wm *m, bool back)
{
    if (m->n == 0)
        return false;
    if (!m->switching) {
        m->switching = true;
        m->switch_i = back ? m->n - 1 : (m->n > 1 ? 1 : 0);
    } else {
        m->switch_i = (m->switch_i + (back ? m->n - 1 : 1)) % m->n;
    }
    m->target = m->mru[m->switch_i];
    task_damage(m);
    event(m, UI_EV_SWITCH_SELECT, m->target);
    return true;
}

void ui_wm_switch_commit(struct ui_wm *m)
{
    if (!m->switching)
        return;
    struct ui_window *w = m->target;
    m->switching = false;
    m->target = 0;
    task_damage(m);
    event(m, UI_EV_SWITCH_CHOSEN, w);
    ui_wm_activate(m, w);
}

void ui_wm_switch_cancel(struct ui_wm *m)
{
    if (!m->switching)
        return;
    m->switching = false;
    m->target = 0;
    task_damage(m);
    event(m, UI_EV_SWITCH_CANCEL, 0);
}

/* ---- 1.5 stage 9: resizing by the edges and corners ---- */

int32_t ui_window_band(uint32_t s)
{
    return ui_px(8, s);
}

uint32_t ui_window_edges(const struct ui_window *w, struct rect r, uint32_t s, int32_t x, int32_t y)
{
    if (!w->resizable || w->maximised || w->minimised || w->snapped || !ui_rect_contains(r, x, y))
        return 0;                           /* 1.5 stage 9b: no band while snapped */
    int64_t b = ui_window_band(s);
    uint32_t e = 0;
    if ((int64_t)x < (int64_t)r.x + b)
        e |= UI_EDGE_LEFT;
    else if ((int64_t)x >= (int64_t)r.x + r.w - b)
        e |= UI_EDGE_RIGHT;
    if ((int64_t)y < (int64_t)r.y + b)
        e |= UI_EDGE_TOP;
    else if ((int64_t)y >= (int64_t)r.y + r.h - b)
        e |= UI_EDGE_BOTTOM;
    return e;
}

static int64_t win_max64(int64_t a, int64_t b)
{
    return a > b ? a : b;
}

static int64_t win_min64(int64_t a, int64_t b)
{
    return a < b ? a : b;
}

/* v kept in [lo, hi]; the callers' ranges always hold the edge's start, so
 * lo <= hi. */
static int64_t win_clamp64(int64_t v, int64_t lo, int64_t hi)
{
    return v > hi ? hi : v < lo ? lo : v;
}

struct rect ui_wm_resize_rect(const struct ui_wm *m, const struct ui_window *w, struct rect g, uint32_t edges,
                              int64_t dx, int64_t dy)
{
    int64_t keep = ui_px(48, m->scale);
    /* The smallest: the window's minimum (at least 1 px), never above the
     * size it started with; the largest: the area above the taskbar, never
     * below the size it started with. */
    int64_t minw = win_min64(win_max64(w->min_w, 1), g.w), minh = win_min64(win_max64(w->min_h, 1), g.h);
    int64_t maxw = win_max64(m->width, g.w), maxh = win_max64(m->bar_y, g.h);
    int64_t left = g.x, top = g.y, right = (int64_t)g.x + g.w, bottom = (int64_t)g.y + g.h;
    if (edges & UI_EDGE_LEFT)
        left = win_clamp64(g.x + dx, win_max64(right - maxw, win_min64(0, g.x)),
                           win_min64(right - minw, win_max64((int64_t)m->width - keep, g.x)));
    else if (edges & UI_EDGE_RIGHT)
        right = win_clamp64(right + dx, win_max64(left + minw, win_min64(keep, right)),
                            win_min64(left + maxw, win_max64(m->width, right)));
    if (edges & UI_EDGE_TOP)
        top = win_clamp64(g.y + dy, win_max64(bottom - maxh, win_min64(0, g.y)), bottom - minh);
    else if (edges & UI_EDGE_BOTTOM)
        bottom = win_clamp64(bottom + dy, top + minh, win_min64(top + maxh, win_max64(m->bar_y, bottom)));
    return (struct rect){ (int32_t)left, (int32_t)top, (int32_t)(right - left), (int32_t)(bottom - top) };
}

/* ---- 1.5 stage 9b: the window shortcuts ---- */

/* The shown windows with a minimise button, bottom to top, into set;
 * each minimised. Returns how many. */
static uint32_t win_minimise_shown(struct ui_wm *m, struct ui_window **set)
{
    uint32_t n = 0;
    for (uint32_t i = 0; i < m->n; i++)
        if (!m->z[i]->minimised && (m->z[i]->buttons & UI_WIN_MINIMISE))
            set[n++] = m->z[i];
    for (uint32_t k = 0; k < n; k++)
        ui_wm_minimise(m, set[k]);
    return n;
}

/* The windows of set still open and minimised restored (raised and
 * focused), in their order. Returns how many. */
static uint32_t win_restore_set(struct ui_wm *m, struct ui_window **set, uint32_t n)
{
    uint32_t done = 0;
    for (uint32_t k = 0; k < n; k++)
        if (set[k]->open && set[k]->minimised) {
            ui_wm_activate(m, set[k]);
            done++;
        }
    return done;
}

/* Super+D: the kept set restored if nothing else changed since it was
 * kept, else every shown window minimised and kept. */
static uint32_t win_show_desktop(struct ui_wm *m, bool *restored)
{
    if (m->shown_valid && m->shown_changes == m->changes) {
        uint32_t n = win_restore_set(m, m->shown_set, m->shown_n);
        struct ui_window *f = m->shown_focus;
        if (f && f->open && !f->minimised)
            ui_wm_activate(m, f);
        else if (!f)
            set_focus(m, 0);
        m->shown_valid = false;
        *restored = true;
        return n;
    }
    struct ui_window *f = m->focus;
    uint32_t n = win_minimise_shown(m, m->shown_set);
    m->shown_n = n;
    m->shown_focus = f;
    m->shown_valid = n > 0;
    m->shown_changes = m->changes;
    *restored = false;
    return n;
}

uint32_t ui_wm_shortcut(struct ui_wm *m, enum ui_wm_shortcut sc)
{
    struct ui_window *f = m->focus;
    struct ui_wm_event *e = event_state(m, UI_EV_SHORTCUT, f, UI_BUTTON_NORMAL);
    uint32_t n = 0;
    bool restored = false;
    switch (sc) {
    case UI_SC_UP:
        if (f && (f->buttons & UI_WIN_MAXIMISE) && !f->maximised) {
            ui_wm_toggle_maximise(m, f);
            n = 1;
        }
        break;
    case UI_SC_DOWN:
        if (f && f->maximised) {
            ui_wm_toggle_maximise(m, f);
            n = 1;
        } else if (f && f->snapped) {
            n = ui_wm_snap(m, f, UI_SNAP_NONE) ? 1 : 0;
        } else if (f && (f->buttons & UI_WIN_MINIMISE)) {
            ui_wm_minimise(m, f);
            n = 1;
        }
        break;
    case UI_SC_LEFT:
    case UI_SC_RIGHT:
        if (f)
            n = ui_wm_snap(m, f, sc == UI_SC_LEFT ? UI_SNAP_LEFT : UI_SNAP_RIGHT) ? 1 : 0;
        break;
    case UI_SC_SHOW_DESKTOP:
        n = win_show_desktop(m, &restored);
        break;
    case UI_SC_MINIMISE_ALL:
        n = win_minimise_shown(m, m->minall_set);
        m->minall_n = n;
        break;
    case UI_SC_RESTORE_ALL:
        n = win_restore_set(m, m->minall_set, m->minall_n);
        m->minall_n = 0;
        break;
    case UI_SC_CLOSE:
        if (f) {
            close_window(m, f, UI_EV_CLOSE_KEY);
            n = 1;
        }
        break;
    case UI_SC_ABOUT:
        break;
    }
    if (e) {
        e->sc = sc;
        e->count = n;
        e->restored = restored;
    }
    update_close_states(m);
    return n;
}

/* ---- 1.5 stage 15f (docs/plans/1.5.md, note (17)(e)): the taskbar's pins,
 * the tooltip and the keyboard focus ---- */

static bool win_same(const char *a, const char *b)
{
    if (!a || !b)
        return false;
    while (*a && *a == *b) {
        a++;
        b++;
    }
    return *a == *b;
}

/* 1.6a R4-2c: one pin into m->pins[at] (its state normal). */
static void win_pin_copy(struct ui_wm *m, uint32_t at, const struct ui_task_pin *p, int src)
{
    m->pins[at].key = p->key;
    m->pins[at].title = p->title;
    m->pins[at].icon = p->icon;
    m->pins[at].tile = p->tile;
    m->pins[at].st = UI_BUTTON_NORMAL;
    m->pin_src[at] = (int8_t)src;
}

void ui_wm_set_fixed(struct ui_wm *m, uint32_t n, const struct ui_task_pin *pins)
{
    if (n > UI_TASK_FIXED_MAX)
        n = UI_TASK_FIXED_MAX;
    for (uint32_t i = 0; i < n; i++)
        m->fixed[i] = pins[i];
    m->nfixed = n;
    ui_wm_set_pins(m, 0, 0);            /* the owner's pins come again (ui_wm_set_pins) */
}

int ui_wm_pin_src(const struct ui_wm *m, int p)
{
    if (p < 0 || (uint32_t)p >= m->npins)
        return -2;
    return m->pin_src[p];
}

void ui_wm_set_pins(struct ui_wm *m, uint32_t n, const struct ui_task_pin *pins)
{
    if (n > UI_TASK_PINS_MAX)
        n = UI_TASK_PINS_MAX;
    win_tip_hide(m);
    /* 1.6a R4-2c: the fixed pins first; an owner's pin with a fixed key
     * left out (the fixed tile is that button). */
    uint32_t at = 0;
    for (uint32_t i = 0; i < m->nfixed; i++)
        win_pin_copy(m, at++, &m->fixed[i], -1);
    for (uint32_t i = 0; i < n; i++) {
        bool dup = false;
        for (uint32_t j = 0; j < m->nfixed; j++)
            dup = dup || win_same(m->fixed[j].key, pins[i].key);
        if (!dup)
            win_pin_copy(m, at++, &pins[i], (int)i);
    }
    n = at;
    m->npins = n;
    m->pin_pressed = -1;
    m->pin_open = -1;
    m->tip_slot = -1;
    m->tip_block = -1;
    struct ui_task_slot sl[UI_TASK_SLOTS];
    uint32_t slots = ui_wm_task_slots(m, sl);
    if (m->kfocus >= (int)slots)
        m->kfocus = slots ? (int)slots - 1 : -1;
    task_damage(m);
    update_close_states(m);
}

int ui_wm_pin_of(const struct ui_wm *m, const char *key)
{
    for (uint32_t i = 0; key && i < m->npins; i++)
        if (win_same(m->pins[i].key, key))
            return (int)i;
    return -1;
}

uint32_t ui_wm_task_slots(const struct ui_wm *m, struct ui_task_slot *out)
{
    bool used[UI_WINDOWS_MAX] = { false };
    uint32_t n = 0;
    for (uint32_t i = 0; i < m->npins; i++) {
        out[n].pin = (int)i;
        out[n].w = 0;
        for (uint32_t k = 0; k < m->n; k++)
            if (!used[k] && win_same(m->order[k]->pin_key, m->pins[i].key)) {
                used[k] = true;
                out[n].w = m->order[k];
                break;
            }
        n++;
    }
    for (uint32_t k = 0; k < m->n; k++)
        if (!used[k]) {
            out[n].pin = -1;
            out[n].w = m->order[k];
            n++;
        }
    return n;
}

int ui_wm_task_at(const struct ui_wm *m, int32_t x, int32_t y)
{
    if (y < m->bar_y && !m->dock)       /* 1.6a R4-2c: a magnified tile rises above bar_y */
        return -1;
    struct ui_task_slot sl[UI_TASK_SLOTS];
    uint32_t n = ui_wm_task_slots(m, sl);
    for (uint32_t k = 0; k < n; k++)
        if (ui_rect_contains(ui_wm_task_rect(m, k), x, y))
            return (int)k;
    return -1;
}

int ui_wm_task_slot_of(const struct ui_wm *m, const struct ui_window *w)
{
    struct ui_task_slot sl[UI_TASK_SLOTS];
    uint32_t n = ui_wm_task_slots(m, sl);
    for (uint32_t k = 0; w && k < n; k++)
        if (sl[k].w == w)
            return (int)k;
    return -1;
}

int ui_wm_take_pin_open(struct ui_wm *m)
{
    int p = m->pin_open;
    m->pin_open = -1;
    return p;
}

void ui_wm_set_font(struct ui_wm *m, const struct font *f)
{
    m->font = f;
}

/* The pins' buttons with no window: as a window button's state (pressed
 * while the press on it is held over it, hover while the pointer is over
 * it with nothing held or pressed). */
static void win_pin_states(struct ui_wm *m)
{
    struct ui_task_slot sl[UI_TASK_SLOTS];
    uint32_t n = ui_wm_task_slots(m, sl);
    int at = m->drag || m->resize ? -1 : ui_wm_task_at(m, m->x, m->y);
    for (uint32_t k = 0; k < n; k++) {
        int p = sl[k].pin;
        if (p < 0)
            continue;
        enum ui_button_state st = UI_BUTTON_NORMAL;
        bool over = at == (int)k;
        if (sl[k].w)
            st = UI_BUTTON_NORMAL;      /* the window's task_st is drawn */
        else if (m->pin_pressed >= 0)
            st = m->pin_pressed == p && over ? UI_BUTTON_PRESSED : UI_BUTTON_NORMAL;
        else if (over && !m->left && !m->pressed && !m->task_pressed)
            st = UI_BUTTON_HOVER;
        if (st == m->pins[p].st)
            continue;
        m->pins[p].st = st;
        task_damage(m);
        if (!sl[k].w) {
            struct ui_wm_event *e = event_state(m, UI_EV_PIN_STATE, 0, st);
            if (e) {
                e->count = (uint32_t)p;
                e->text = m->pins[p].title;
            }
        }
    }
}

/* Button k's title (its window's, or its pin's), or null. */
static const char *win_slot_title(const struct ui_wm *m, int k)
{
    struct ui_task_slot sl[UI_TASK_SLOTS];
    uint32_t n = ui_wm_task_slots(m, sl);
    if (k < 0 || (uint32_t)k >= n)
        return 0;
    if (sl[k].w)
        return sl[k].w->title;
    return m->pins[sl[k].pin].title;
}

static int32_t win_text_w(const struct ui_wm *m, const char *s)
{
    if (m->font)
        return ui_text_width(m->font, s);
    int32_t n = 0;
    while (s[n])
        n++;
    return n * 8;
}

/* title into m->tip_text, cut with "..." to max pixels. */
static void win_tip_fit(struct ui_wm *m, const char *title, int32_t max)
{
    uint32_t n = 0;
    while (title[n] && n + 1 < UI_WM_TIP_TEXT) {
        m->tip_text[n] = title[n];
        n++;
    }
    m->tip_text[n] = '\0';
    if (!title[n] && win_text_w(m, m->tip_text) <= max)
        return;
    while (n > 0) {                     /* the longest beginning that fits with "..." */
        n--;
        if (n + 4 > UI_WM_TIP_TEXT)
            continue;
        m->tip_text[n] = '.';
        m->tip_text[n + 1] = '.';
        m->tip_text[n + 2] = '.';
        m->tip_text[n + 3] = '\0';
        if (win_text_w(m, m->tip_text) <= max)
            return;
    }
}

static void win_tip_hide(struct ui_wm *m)
{
    if (!m->tip_on)
        return;
    m->tip_on = false;
    m->tip_shown = -1;
    damage(m, m->tip_r);
    event_state(m, UI_EV_TIP_HIDE, 0, UI_BUTTON_NORMAL);
}

struct rect ui_wm_plate_rect(const struct ui_wm *m, uint32_t k, int32_t w, int32_t h)
{
    uint32_t s = m->scale;
    struct rect b = ui_wm_task_rect(m, k);
    int32_t cx = b.x + b.w / 2, top = m->bar_y;
    if (m->dock && !ui_rect_empty(b)) {  /* 1.6a R4-2c: over the tile's rest centre and its largest size */
        int32_t i = m->dock_lead + (int32_t)k;
        int32_t rh = m->dock->rest_w[i], bottom = m->dock->bar_y + (m->dock->bar_h - rh) / 2 + rh;
        cx = m->dock->rest_cx2[i] / 2;
        top = bottom - m->dock->peak[i];
    }
    int32_t x = cx - w / 2, lo = ui_px(8, s), hi = m->width - ui_px(8, s) - w;
    if (x > hi)
        x = hi;
    if (x < lo)
        x = lo;
    return (struct rect){ x, top - ui_px(8, s) - h, w, h };
}

/* The tooltip of button k shown (the rules in ui_window.h). */
static void win_tip_show(struct ui_wm *m, int k)
{
    const char *title = win_slot_title(m, k);
    struct rect b = ui_wm_task_rect(m, (uint32_t)k);
    if (!title || ui_rect_empty(b))
        return;
    if (m->tip_on && m->tip_shown == k)
        return;
    win_tip_hide(m);
    uint32_t s = m->scale;
    win_tip_fit(m, title, ui_px(320, s));
    int32_t pad = ui_px(8, s), w = win_text_w(m, m->tip_text) + 2 * pad, h = ui_px(28, s);
    m->tip_r = ui_wm_plate_rect(m, (uint32_t)k, w, h);
    m->tip_on = true;
    m->tip_shown = k;
    damage(m, m->tip_r);
    struct ui_wm_event *e = event_state(m, UI_EV_TIP_SHOW, 0, UI_BUTTON_NORMAL);
    if (e) {
        e->count = (uint32_t)k;
        e->r = m->tip_r;
        e->text = title;
    }
}

/* After the pointer or the windows changed: the button the pointer rests
 * on (nothing held or pressed, no drag), its clock started again when it
 * changes; a tooltip shown elsewhere hidden. */
/* 1.6a R4-2c (the review): the slot under the pointer, and in a gap between
 * two tiles on the dock's bar the slot of the tile whose drawn centre is
 * nearest (the left one on a tie), as dock_core.c's dock_hot_at chooses the
 * tile it magnifies (test_ui_window compares the two across the bar). Read
 * from the pointer, never from the dock's hot tile, which a keyboard focus
 * just left still holds until the next frame. -1: none. */
static int win_slot_near(const struct ui_wm *m)
{
    int at = ui_wm_task_at(m, m->x, m->y);
    const struct dock *d = m->dock;
    if (at >= 0 || !d)
        return at;
    struct rect b = d->bar;
    if (m->x < b.x || m->x >= b.x + b.w || m->y < b.y || m->y >= b.y + b.h)
        return -1;
    int32_t first = -1, last = -1;
    for (int32_t i = 0; i < d->n; i++)
        if (d->kind[i] == DOCK_KIND_TILE) {
            if (first < 0)
                first = i;
            last = i;
        }
    if (first < 0 || m->x < d->item[first].x || m->x >= d->item[last].x + d->item[last].w)
        return -1;
    int32_t best = -1;
    int64_t bd = 0;
    for (int32_t i = first; i <= last; i++) {
        if (d->kind[i] != DOCK_KIND_TILE)
            continue;
        int64_t dx = 2 * (int64_t)m->x + 1 - (2 * (int64_t)d->item[i].x + d->item[i].w);
        if (dx < 0)
            dx = -dx;
        if (best < 0 || dx < bd) {
            best = i;
            bd = dx;
        }
    }
    if (best < m->dock_lead || !win_slot_title(m, (int)(best - m->dock_lead)))
        return -1;
    return (int)(best - m->dock_lead);
}

static void win_tip_update(struct ui_wm *m)
{
    /* 1.6a R4-2c (the review): in a gap the nearest tile's plate stays, as its magnify does */
    int at = m->drag || m->resize ? -1 : win_slot_near(m);
    if (m->tip_block >= 0 && at != m->tip_block)
        m->tip_block = -1;
    if (m->kfocus >= 0)
        return;                         /* the keyboard's tooltip stays */
    bool idle = !m->left && !m->pressed && !m->task_pressed && m->pin_pressed < 0;
    int k = idle && at != m->tip_block ? at : -1;
    if (k != m->tip_slot) {
        m->tip_slot = k;
        m->tip_since = m->now;
    }
    if (m->tip_on && m->tip_shown != k)
        win_tip_hide(m);
}

void ui_wm_tip_press(struct ui_wm *m)
{
    int at = win_slot_near(m);              /* 1.6a R4-2c (the review): a press in a gap blocks that plate too */
    m->tip_block = at;
    m->tip_slot = -1;
    win_tip_hide(m);
    ui_wm_task_unfocus(m);
}

void ui_wm_tip_poll(struct ui_wm *m, uint64_t now, bool allowed)
{
    if (!allowed) {
        win_tip_hide(m);
        return;
    }
    if (m->kfocus >= 0) {
        win_tip_show(m, m->kfocus);
        return;
    }
    if (m->tip_on && !win_slot_title(m, m->tip_shown))
        win_tip_hide(m);                /* its button gone */
    /* 1.6a R4-2c: the name plate at once (no rest) with a dock */
    if (m->tip_slot >= 0 && !m->tip_on && (m->dock || now - m->tip_since >= UI_WM_TIP_TICKS))
        win_tip_show(m, m->tip_slot);
}

void ui_wm_draw_tip(const struct ui_canvas *c, const struct ui_wm *m, const struct ui_fonts *f)
{
    if (!m->tip_on)
        return;
    struct ui_canvas in = { c->s, ui_rect_intersect(c->clip, m->tip_r) };
    if (ui_rect_empty(in.clip))
        return;
    uint32_t s = m->scale;
    struct rect r = m->tip_r;
    int32_t R = ui_px(m->dock ? 6 : 4, s);  /* 1.6a R4-2c: the name plate's radius */
    ui_fill_round(&in, r, R, UI_CORNERS_ALL, ui_col(UI_C_SURFACE));
    ui_frame_round(&in, r, R, ui_px(1, s), UI_CORNERS_ALL, ui_col(UI_C_BORDER_PANEL));
    ui_text(&in, f->regular, r.x + ui_px(8, s), r.y + (r.h - (int32_t)f->regular->height) / 2, m->tip_text, ui_col(UI_C_TEXT));
}

bool ui_wm_task_focus(struct ui_wm *m)
{
    struct ui_task_slot sl[UI_TASK_SLOTS];
    if (!ui_wm_task_slots(m, sl))
        return false;
    m->kfocus = -1;
    ui_wm_task_move(m, 1);
    return true;
}

void ui_wm_task_move(struct ui_wm *m, int dir)
{
    struct ui_task_slot sl[UI_TASK_SLOTS];
    int n = (int)ui_wm_task_slots(m, sl);
    if (n == 0) {
        ui_wm_task_unfocus(m);
        return;
    }
    int k = m->kfocus < 0 ? 0 : ((m->kfocus + (dir < 0 ? n - 1 : 1)) % n);
    m->kfocus = k;
    task_damage(m);
    struct ui_wm_event *e = event_state(m, UI_EV_TASK_FOCUS, 0, UI_BUTTON_NORMAL);
    if (e) {
        e->count = (uint32_t)k;
        e->text = win_slot_title(m, k);
    }
    win_tip_show(m, k);
}

void ui_wm_task_unfocus(struct ui_wm *m)
{
    if (m->kfocus < 0)
        return;
    m->kfocus = -1;
    task_damage(m);
    win_tip_hide(m);
    m->tip_slot = -1;
    event_state(m, UI_EV_TASK_UNFOCUS, 0, UI_BUTTON_NORMAL);
}

void ui_wm_unfocus(struct ui_wm *m)
{
    set_focus(m, 0);                    /* 1.5 stage 17 (note (19)(a)) */
}

bool ui_wm_desk_right(struct ui_wm *m, bool over_desk, bool menus_left)
{
    if (!over_desk || menus_left || m->left || m->switching)
        return false;
    ui_wm_unfocus(m);                   /* 1.5 stage 17 (note (19)(a), note (20) (f)) */
    return true;
}

void ui_wm_task_enter(struct ui_wm *m)
{
    struct ui_task_slot sl[UI_TASK_SLOTS];
    int n = (int)ui_wm_task_slots(m, sl), k = m->kfocus;
    ui_wm_task_unfocus(m);
    if (k < 0 || k >= n)
        return;
    struct ui_window *w = sl[k].w;
    if (!w) {
        m->pin_open = sl[k].pin;
        struct ui_wm_event *e = event_state(m, UI_EV_PIN_OPEN, 0, UI_BUTTON_NORMAL);
        if (e) {
            e->count = (uint32_t)sl[k].pin;
            e->text = m->pins[sl[k].pin].title;
        }
    } else if (!w->minimised && m->focus == w) {
        ui_wm_minimise(m, w);
    } else {
        ui_wm_activate(m, w);
    }
    update_close_states(m);
}
