/*
 * The desktop's icons, the pure part (1.5 stage 15b); see ui_deskicons.h.
 */
#include "kernel/display/ui_deskicons.h"
#include "drivers/keyboard/scancode.h"

/* ui_draw.h's ui_px, kept here so the core stands alone (its unit suite
 * links nothing else). */
static int32_t di_px(int32_t dp, uint32_t s)
{
    return (int32_t)(((int64_t)dp * s + 2) / 4);
}

/* 1.6a R3: the column's measures at d's scale, in pixels. */
struct di_metrics {
    int32_t mx, my, cw, ch, g;
};

/* 1.6a D2: the sizes (ui_deskicons.h), Medium first (enum desk_size). */
static const struct desk_size_def di_sizes[DESK_SIZES] = {
    { DESK_CELL_W_DP, DESK_CELL_H_DP, 44, 6, 56 },
    { 115, 102, 55, 8, 70 },
    { 74, 66, 35, 5, 45 },
};

const struct desk_size_def *desk_size_def(uint32_t z)
{
    return &di_sizes[z < DESK_SIZES ? z : 0u];
}

static struct di_metrics di_metrics(const struct desk_icons *d)
{
    const struct desk_size_def *z = desk_size_def(d->size);
    return (struct di_metrics){ di_px(DESK_MARGIN_X_DP, d->scale), di_px(DESK_MARGIN_Y_DP, d->scale),
                                di_px(z->cell_w, d->scale), di_px(z->cell_h, d->scale),
                                di_px(DESK_GAP_DP, d->scale) };
}

int32_t desk_icons_px(uint32_t z, uint32_t s, bool down, int32_t dp)
{
    int32_t m = down ? DESK_MARGIN_Y_DP : DESK_MARGIN_X_DP;
    int32_t c = down ? desk_size_def(z)->cell_h : desk_size_def(z)->cell_w;
    if (dp < m)
        return di_px(dp, s);
    int32_t k = (dp - m) / (c + DESK_GAP_DP), rest = (dp - m) % (c + DESK_GAP_DP);
    return di_px(m, s) + k * (di_px(c, s) + di_px(DESK_GAP_DP, s)) + di_px(rest, s);
}

int32_t desk_icons_dp(uint32_t z, uint32_t s, bool down, int32_t px)
{
    int32_t m = down ? DESK_MARGIN_Y_DP : DESK_MARGIN_X_DP;
    int32_t c = down ? desk_size_def(z)->cell_h : desk_size_def(z)->cell_w, mp = di_px(m, s);
    if (s == 0)
        return 0;
    if (px < mp)                        /* rounded down for a pixel left of the area too */
        return px >= 0 ? (px * 4 + (int32_t)s / 2) / (int32_t)s : -((-px * 4 + (int32_t)s / 2) / (int32_t)s);
    int32_t step = di_px(c, s) + di_px(DESK_GAP_DP, s), k = (px - mp) / step, rest = (px - mp) % step;
    int32_t r = (int32_t)(((int64_t)rest * 4 + s / 2) / s);
    return m + k * (c + DESK_GAP_DP) + r;
}

int32_t desk_icons_max(uint32_t z, uint32_t s, bool down, int32_t px)
{
    int32_t last = px - di_px(down ? desk_size_def(z)->cell_h : desk_size_def(z)->cell_w, s);
    if (last <= 0)
        return 0;
    int32_t v = desk_icons_dp(z, s, down, last) + 1;
    while (v > 0 && desk_icons_px(z, s, down, v) > last)
        v--;
    return v;
}

static void di_cells(struct desk_icons *d)
{
    struct di_metrics k = di_metrics(d);
    int32_t w = d->area.w - 2 * k.mx, h = d->area.h - 2 * k.my;
    int32_t cols = k.cw > 0 ? (w + k.g) / (k.cw + k.g) : 0, rows = k.ch > 0 ? (h + k.g) / (k.ch + k.g) : 0;
    d->cols = cols < 1 ? 1u : (uint32_t)cols;
    d->rows = rows < 1 ? 1u : (uint32_t)rows;
    uint64_t fit = (uint64_t)d->rows * d->cols, want = (uint64_t)d->items + 1u;
    if (fit > DESK_ICONS_MAX)
        fit = DESK_ICONS_MAX;
    d->n = d->hidden ? 0u : (uint32_t)(want < fit ? want : fit);     /* 1.6a D2: hidden: none */
}

void desk_icons_init(struct desk_icons *d, struct rect area, uint32_t s, uint32_t items)
{
    d->scale = s;
    d->area = area;
    d->items = items;
    d->size = DESK_SIZE_MEDIUM;         /* 1.6a D2 */
    d->hidden = false;
    d->at = 0;
    di_cells(d);
    for (uint32_t i = 0; i < DESK_ICONS_MAX; i++)
        d->sel[i] = 0;
    d->cursor = d->anchor = -1;
    d->ring = false;
    d->drop = -1;
    d->cells = 0;
}

#define DI_NONE 0xFFFFFFFFu

/* 1.6a D1: icon i's cell (cells, or i when packed), DI_NONE: not shown;
 * 1.6a D2: with free places its order (the nearest grid column, then from
 * the top, then from the left). */
static uint32_t di_cell_of(const struct desk_icons *d, uint32_t i)
{
    if (i >= d->n)
        return DI_NONE;
    if (d->at) {
        if (d->at[i].x < 0)
            return DI_NONE;
        uint32_t p = (uint32_t)desk_size_def(d->size)->cell_w + DESK_GAP_DP;
        uint32_t x = (uint32_t)d->at[i].x + p / 2u;
        x = x > DESK_MARGIN_X_DP ? x - DESK_MARGIN_X_DP : 0u;
        return ((x / p) << 22) | (((uint32_t)d->at[i].y & 0x7FFFu) << 7) | (x % p);
    }
    uint32_t c = d->cells ? d->cells[i] : i;
    return c == 0xFFFFu ? DI_NONE : c;
}

void desk_icons_resize(struct desk_icons *d, uint32_t items)
{
    d->items = items;
    di_cells(d);
    for (uint32_t i = d->n; i < DESK_ICONS_MAX; i++)
        d->sel[i] = 0;
    if (d->cursor >= (int32_t)d->n)
        d->cursor = -1;
    if (d->anchor >= (int32_t)d->n)
        d->anchor = -1;
    if (d->drop >= (int32_t)d->n)
        d->drop = -1;
    if (d->cursor < 0)
        d->ring = false;
}

struct rect desk_icons_cell(const struct desk_icons *d, uint32_t i)
{
    uint32_t c = di_cell_of(d, i);
    struct di_metrics k = di_metrics(d);
    if (c != DI_NONE && d->at)          /* 1.6a D2: a free place */
        return (struct rect){ d->area.x + desk_icons_px(d->size, d->scale, false, d->at[i].x),
                              d->area.y + desk_icons_px(d->size, d->scale, true, d->at[i].y), k.cw, k.ch };
    if (c == DI_NONE || d->rows == 0 || c >= d->rows * d->cols)
        return (struct rect){ 0, 0, 0, 0 };
    int64_t col = c / d->rows, row = c % d->rows;
    return (struct rect){ (int32_t)(d->area.x + k.mx + col * (k.cw + k.g)),
                          (int32_t)(d->area.y + k.my + row * (k.ch + k.g)), k.cw, k.ch };
}

int32_t desk_icons_at(const struct desk_icons *d, int32_t x, int32_t y)
{
    struct di_metrics k = di_metrics(d);
    if (d->at) {                        /* 1.6a D2: free places */
        for (uint32_t i = 0; i < d->n; i++) {
            struct rect r = desk_icons_cell(d, i);
            if (x >= r.x && x < (int64_t)r.x + r.w && y >= r.y && y < (int64_t)r.y + r.h)
                return (int32_t)i;
        }
        return -1;
    }
    int64_t rx = (int64_t)x - d->area.x - k.mx, ry = (int64_t)y - d->area.y - k.my;
    if (rx < 0 || ry < 0 || k.cw <= 0 || k.ch <= 0)
        return -1;
    int64_t col = rx / (k.cw + k.g), row = ry / (k.ch + k.g);
    if (col >= d->cols || row >= d->rows || rx % (k.cw + k.g) >= k.cw || ry % (k.ch + k.g) >= k.ch)
        return -1;                      /* 1.6a R3: or in a gap */
    int64_t c = col * d->rows + row;
    if (!d->cells)
        return c < d->n ? (int32_t)c : -1;
    for (uint32_t i = 0; i < d->n; i++)     /* 1.6a D1: the icon in that cell */
        if (d->cells[i] == c)
            return (int32_t)i;
    return -1;
}

/* Selects the icons from a to b (either order; 1.6a D1: those whose cells
 * lie from a's to b's, in cell order) and no other. */
static void di_range(struct desk_icons *d, uint32_t a, uint32_t b)
{
    uint32_t ca = di_cell_of(d, a), cb = di_cell_of(d, b);
    uint32_t lo = ca < cb ? ca : cb, hi = ca < cb ? cb : ca;
    for (uint32_t i = 0; i < d->n; i++) {
        uint32_t c = di_cell_of(d, i);
        d->sel[i] = c != DI_NONE && c >= lo && c <= hi ? 1u : 0u;
    }
}

/* 1.6a D1: the icon in the first (last: first false) cell, or 0. */
static uint32_t di_end(const struct desk_icons *d, bool first)
{
    uint32_t best = 0, bc = 0;
    bool any = false;
    for (uint32_t i = 0; i < d->n; i++) {
        uint32_t c = di_cell_of(d, i);
        if (c == DI_NONE)
            continue;
        if (!any || (first ? c < bc : c > bc)) {
            best = i;
            bc = c;
            any = true;
        }
    }
    return best;
}

/* 1.6a D2: the same with free places (the rules in the header). */
static uint32_t di_step_free(const struct desk_icons *d, uint32_t cur, uint8_t keycode)
{
    int64_t w = desk_size_def(d->size)->cell_w, bd = 0, bt = 0;
    uint32_t best = cur;
    bool vertical = keycode == KEY_UP || keycode == KEY_DOWN, back = keycode == KEY_UP || keycode == KEY_LEFT;
    for (uint32_t i = 0; i < d->n; i++) {
        if (i == cur || d->at[i].x < 0)
            continue;
        int64_t dx = (int64_t)d->at[i].x - d->at[cur].x, dy = (int64_t)d->at[i].y - d->at[cur].y;
        int64_t ax = dx < 0 ? -dx : dx, ay = dy < 0 ? -dy : dy, dist, tie;
        if (vertical) {
            if (ax >= w || (back ? dy >= 0 : dy <= 0))
                continue;
            dist = ay;
            tie = ax;
        } else {
            if ((back ? -dx : dx) * 2 < w)
                continue;
            dist = ax + 2 * ay;
            tie = dy > 0;
        }
        if (best == cur || dist < bd || (dist == bd && tie < bt)) {
            best = i;
            bd = dist;
            bt = tie;
        }
    }
    return best;
}

/* 1.6a D1: the key's target from icon cur by place (the rules in the header). */
static uint32_t di_step(const struct desk_icons *d, uint32_t cur, uint8_t keycode)
{
    uint32_t rows = d->rows ? d->rows : 1u, cc = di_cell_of(d, cur);
    if (cc == DI_NONE)
        return cur;
    if (d->at)
        return di_step_free(d, cur, keycode);
    int64_t col = cc / rows, row = cc % rows;
    int64_t best_col = -1, best_d = 0;
    uint32_t best = cur;
    bool vertical = keycode == KEY_UP || keycode == KEY_DOWN;
    if (!vertical) {                    /* the nearest column on that side with an icon */
        for (uint32_t i = 0; i < d->n; i++) {
            uint32_t c = di_cell_of(d, i);
            if (c == DI_NONE)
                continue;
            int64_t ic = c / rows;
            bool side = keycode == KEY_LEFT ? ic < col : ic > col;
            if (side && (best_col < 0 || (keycode == KEY_LEFT ? ic > best_col : ic < best_col)))
                best_col = ic;
        }
        if (best_col < 0)
            return cur;
    }
    bool found = false;
    for (uint32_t i = 0; i < d->n; i++) {
        uint32_t c = di_cell_of(d, i);
        if (c == DI_NONE || i == cur)
            continue;
        int64_t ic = c / rows, ir = c % rows, dist;
        if (vertical) {
            if (ic != col || (keycode == KEY_UP ? ir >= row : ir <= row))
                continue;
            dist = ir > row ? ir - row : row - ir;
        } else {
            if (ic != best_col)
                continue;
            dist = ir > row ? ir - row : row - ir;
            dist = dist * 2 + (ir > row);   /* ties: the upper one */
        }
        if (!found || dist < best_d) {
            best = i;
            best_d = dist;
            found = true;
        }
    }
    return best;
}

bool desk_icons_click(struct desk_icons *d, int32_t i, uint8_t mods)
{
    if (i < 0 || (uint32_t)i >= d->n) {
        if (mods & (KEY_SHIFT | KEY_CTRL))
            return false;
        bool any = d->ring;
        for (uint32_t k = 0; k < d->n; k++) {
            any |= d->sel[k] != 0;
            d->sel[k] = 0;
        }
        d->ring = false;
        return any;
    }
    uint32_t u = (uint32_t)i;
    if (mods & KEY_SHIFT) {
        if (d->anchor < 0 || (uint32_t)d->anchor >= d->n)
            d->anchor = i;
        di_range(d, (uint32_t)d->anchor, u);
    } else if (mods & KEY_CTRL) {
        d->sel[u] = d->sel[u] ? 0u : 1u;
        d->anchor = i;
    } else {
        di_range(d, u, u);
        d->anchor = i;
    }
    d->cursor = i;
    d->ring = false;
    return true;
}

void desk_icons_select_all(struct desk_icons *d)
{
    for (uint32_t i = 0; i < d->n; i++)
        d->sel[i] = i > 0 ? 1u : 0u;
}

struct rect desk_icons_band_rect(int32_t ax, int32_t ay, int32_t bx, int32_t by)
{
    int32_t x0 = ax < bx ? ax : bx, x1 = ax < bx ? bx : ax, y0 = ay < by ? ay : by, y1 = ay < by ? by : ay;
    return (struct rect){ x0, y0, x1 - x0 + 1, y1 - y0 + 1 };
}

void desk_icons_band(struct desk_icons *d, int32_t ax, int32_t ay, int32_t bx, int32_t by, const uint8_t *base,
                     bool add)
{
    struct rect b = desk_icons_band_rect(ax, ay, bx, by);
    int64_t bx1 = (int64_t)b.x + b.w, by1 = (int64_t)b.y + b.h;
    for (uint32_t i = 0; i < d->n; i++) {
        struct rect c = desk_icons_cell(d, i);
        bool hit = c.x < bx1 && b.x < (int64_t)c.x + c.w && c.y < by1 && b.y < (int64_t)c.y + c.h;
        d->sel[i] = hit || (add && base && base[i]) ? 1u : 0u;
    }
}

uint32_t desk_icons_nsel(const struct desk_icons *d)
{
    uint32_t n = 0;
    for (uint32_t i = 0; i < d->n; i++)
        n += d->sel[i] != 0;
    return n;
}

uint32_t desk_icons_nitems(const struct desk_icons *d)
{
    uint32_t n = 0;
    for (uint32_t i = 1; i < d->n; i++)
        n += d->sel[i] != 0;
    return n;
}

enum desk_key_result desk_icons_key(struct desk_icons *d, uint8_t keycode, uint8_t flags)
{
    if ((flags & KEY_ALT) || d->n == 0)
        return DESK_KEY_NONE;
    if (keycode == KEY_ENTER || keycode == KEY_KP_ENTER) {
        if (d->cursor >= 0 && (uint32_t)d->cursor < d->n && d->sel[d->cursor] && !(flags & KEY_CTRL))
            return DESK_KEY_OPEN;
        return DESK_KEY_NONE;
    }
    if (flags & KEY_CTRL)
        return DESK_KEY_NONE;
    uint32_t n = d->n, to;
    bool none = d->cursor < 0 || (uint32_t)d->cursor >= n;
    uint32_t cur = none ? 0u : (uint32_t)d->cursor;
    switch (keycode) {                  /* 1.6a D1: by place (packed: as before) */
    case KEY_UP:
    case KEY_DOWN:
    case KEY_LEFT:
    case KEY_RIGHT:
        to = none ? di_end(d, true) : di_step(d, cur, keycode);
        break;
    case KEY_HOME:
        to = di_end(d, true);
        break;
    case KEY_END:
        to = di_end(d, none);
        break;
    default:
        return DESK_KEY_NONE;
    }
    if ((flags & KEY_SHIFT) && !none) {
        if (d->anchor < 0 || (uint32_t)d->anchor >= n)
            d->anchor = (int32_t)cur;
        di_range(d, (uint32_t)d->anchor, to);
    } else {
        di_range(d, to, to);
        d->anchor = (int32_t)to;
    }
    d->cursor = (int32_t)to;
    d->ring = true;
    return DESK_KEY_MOVED;
}

/* ---- 1.6 stage 2: type-to-select ---- */

static char di_lower(char c)
{
    return c >= 'A' && c <= 'Z' ? (char)(c - 'A' + 'a') : c;
}

char desk_icons_type_key(uint8_t keycode, char ascii, uint8_t flags)
{
    if (keycode != KEY_CHAR || (flags & (KEY_CTRL | KEY_ALT)))
        return 0;
    char c = di_lower(ascii);
    if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9'))
        return c;                       /* proposal (a): letters and digits only */
    return 0;
}

bool desk_icons_type(struct desk_icons *d, char c, const char *(*name)(void *ctx, uint32_t i), void *ctx)
{
    if (c == 0 || d->n == 0 || !name)
        return false;
    c = di_lower(c);
    bool none = d->cursor < 0 || (uint32_t)d->cursor >= d->n;
    uint32_t start = none ? 0u : (uint32_t)d->cursor + 1u;
    for (uint32_t k = 0; k < d->n; k++) {
        uint32_t i = (start + k) % d->n;
        const char *nm = name(ctx, i);
        if (!nm || di_lower(nm[0]) != c)
            continue;                   /* no name: skipped */
        di_range(d, i, i);
        d->anchor = d->cursor = (int32_t)i;
        d->ring = true;
        return true;
    }
    return false;                       /* no match: nothing changes */
}
