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

static struct di_metrics di_metrics(const struct desk_icons *d)
{
    return (struct di_metrics){ di_px(DESK_MARGIN_X_DP, d->scale), di_px(DESK_MARGIN_Y_DP, d->scale),
                                di_px(DESK_CELL_W_DP, d->scale), di_px(DESK_CELL_H_DP, d->scale),
                                di_px(DESK_GAP_DP, d->scale) };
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
    d->n = (uint32_t)(want < fit ? want : fit);
}

void desk_icons_init(struct desk_icons *d, struct rect area, uint32_t s, uint32_t items)
{
    d->scale = s;
    d->area = area;
    d->items = items;
    di_cells(d);
    for (uint32_t i = 0; i < DESK_ICONS_MAX; i++)
        d->sel[i] = 0;
    d->cursor = d->anchor = -1;
    d->ring = false;
    d->drop = -1;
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
    if (i >= d->n || d->rows == 0)
        return (struct rect){ 0, 0, 0, 0 };
    struct di_metrics k = di_metrics(d);
    int64_t col = i / d->rows, row = i % d->rows;
    return (struct rect){ (int32_t)(d->area.x + k.mx + col * (k.cw + k.g)),
                          (int32_t)(d->area.y + k.my + row * (k.ch + k.g)), k.cw, k.ch };
}

int32_t desk_icons_at(const struct desk_icons *d, int32_t x, int32_t y)
{
    struct di_metrics k = di_metrics(d);
    int64_t rx = (int64_t)x - d->area.x - k.mx, ry = (int64_t)y - d->area.y - k.my;
    if (rx < 0 || ry < 0 || k.cw <= 0 || k.ch <= 0)
        return -1;
    int64_t col = rx / (k.cw + k.g), row = ry / (k.ch + k.g);
    if (col >= d->cols || row >= d->rows || rx % (k.cw + k.g) >= k.cw || ry % (k.ch + k.g) >= k.ch)
        return -1;                      /* 1.6a R3: or in a gap */
    int64_t i = col * d->rows + row;
    return i < d->n ? (int32_t)i : -1;
}

/* Selects the icons from a to b (either order) and no other. */
static void di_range(struct desk_icons *d, uint32_t a, uint32_t b)
{
    uint32_t lo = a < b ? a : b, hi = a < b ? b : a;
    for (uint32_t i = 0; i < d->n; i++)
        d->sel[i] = i >= lo && i <= hi ? 1u : 0u;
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
    uint32_t n = d->n, rows = d->rows ? d->rows : 1u, to;
    bool none = d->cursor < 0 || (uint32_t)d->cursor >= n;
    uint32_t cur = none ? 0u : (uint32_t)d->cursor;
    switch (keycode) {
    case KEY_UP:
        to = none ? 0u : cur % rows ? cur - 1u : cur;
        break;
    case KEY_DOWN:
        to = none ? 0u : (cur + 1u) % rows && cur + 1u < n ? cur + 1u : cur;
        break;
    case KEY_LEFT:
        to = none ? 0u : cur >= rows ? cur - rows : cur;
        break;
    case KEY_RIGHT:
        if (none)
            to = 0u;
        else if (cur + rows < n)
            to = cur + rows;
        else if (cur / rows + 1u < (n + rows - 1u) / rows)
            to = n - 1u;                /* the shorter last column: its last icon */
        else
            to = cur;
        break;
    case KEY_HOME:
        to = 0u;
        break;
    case KEY_END:
        to = none ? 0u : n - 1u;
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
