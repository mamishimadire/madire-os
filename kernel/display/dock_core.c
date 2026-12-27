/*
 * The floating taskbar's layout and magnify, the pure part (1.6a R4-2c):
 * see dock_core.h for the rules.
 */

#include "kernel/display/dock_core.h"

int32_t dock_px(int32_t dp, uint32_t s)
{
    return (dp * (int32_t)s + 2) / 4;
}

int32_t dock_work_h(int32_t screen_h, uint32_t s)
{
    return screen_h - dock_px(DOCK_BAR_BOTTOM, s) - dock_px(DOCK_BAR_H, s);
}

/* floor(num / 65536) for any sign. */
static int64_t dock_floor16(int64_t num)
{
    int64_t q = num / 65536;
    if (num % 65536 != 0 && num < 0)
        q--;
    return q;
}

static int32_t dock_rest_size(const struct dock *d, int32_t i)
{
    switch (d->kind[i]) {
    case DOCK_KIND_M:
        return dock_px(DOCK_M_DP, d->s);
    case DOCK_KIND_TILE:
    case DOCK_KIND_APPS:                /* 1.6a R4-3: the App grid button */
        return dock_px(DOCK_TILE_DP, d->s);
    default:
        return dock_px(DOCK_SEP_W_DP, d->s);
    }
}

static int32_t dock_rest_h(const struct dock *d, int32_t i)
{
    return d->kind[i] == DOCK_KIND_SEP ? dock_px(DOCK_SEP_H_DP, d->s) : d->rest_w[i];
}

static bool dock_is_tile(const struct dock *d, int32_t i)
{
    return i >= 0 && i < d->n && d->kind[i] == DOCK_KIND_TILE;
}

void dock_init(struct dock *d, int32_t screen_w, int32_t screen_h, uint32_t s, int32_t step, bool instant)
{
    d->screen_w = screen_w;
    d->screen_h = screen_h;
    d->s = s;
    d->step = step;
    d->instant = instant;
    d->n = 0;
    d->clock_w = 0;
    d->bar_h = dock_px(DOCK_BAR_H, s);
    d->bar_bottom = screen_h - dock_px(DOCK_BAR_BOTTOM, s);
    d->bar_y = d->bar_bottom - d->bar_h;
    d->rest_x0 = screen_w / 2;
    d->hot = -1;
    d->anchor = -1;
    d->t0 = 0;
    d->moving = false;
    dock_layout(d);
}

void dock_set_items(struct dock *d, const uint8_t *kinds, int32_t n, int32_t clock_w)
{
    if (n < 0)
        n = 0;
    if (n > DOCK_ITEMS_MAX)
        n = DOCK_ITEMS_MAX;
    d->n = n;
    d->clock_w = clock_w > 0 ? clock_w : 0;
    int32_t gap = dock_px(DOCK_GAP, d->s);
    int32_t total = dock_px(DOCK_PAD_L, d->s) + dock_px(DOCK_CLOCK_GAP, d->s) + d->clock_w + dock_px(DOCK_PAD_R, d->s);
    for (int32_t i = 0; i < n; i++) {
        d->kind[i] = kinds[i] <= DOCK_KIND_APPS ? kinds[i] : DOCK_KIND_SEP;
        d->rest_w[i] = dock_rest_size(d, i);
        total += d->rest_w[i] + (i > 0 ? gap : 0);
    }
    d->rest_x0 = (d->screen_w - total) / 2;
    int32_t x = d->rest_x0 + dock_px(DOCK_PAD_L, d->s);
    for (int32_t i = 0; i < n; i++) {
        d->rest_cx2[i] = 2 * x + d->rest_w[i];
        x += d->rest_w[i] + gap;
        d->cur[i] = d->from[i] = d->to[i] = d->rest_w[i];
    }
    for (int32_t i = 0; i < n; i++)
        d->peak[i] = dock_target(d, i, i);
    d->hot = -1;
    d->anchor = -1;
    d->moving = false;
    dock_layout(d);
}

int32_t dock_target(const struct dock *d, int32_t i, int32_t hot)
{
    if (i < 0 || i >= d->n)
        return 0;
    if (!dock_is_tile(d, i) || !dock_is_tile(d, hot))
        return d->rest_w[i];
    int32_t ti = 0, th = 0;         /* the tiles' own indices (separators and the M skipped) */
    for (int32_t j = 0; j < d->n; j++) {
        if (d->kind[j] != DOCK_KIND_TILE)
            continue;
        if (j < i)
            ti++;
        if (j < hot)
            th++;
    }
    int32_t dist = ti > th ? ti - th : th - ti;
    int64_t extra = (int64_t)(d->step - 256) * d->rest_w[i];     /* 1/256 px */
    if (extra < 0)
        extra = 0;
    switch (dist) {
    case 0:
        return d->rest_w[i] + (int32_t)((extra + 128) / 256);
    case 1:
        return d->rest_w[i] + (int32_t)((extra * 128 + 32768) / 65536);
    case 2:
        return d->rest_w[i] + (int32_t)((extra * 51 + 32768) / 65536);
    default:
        return d->rest_w[i];
    }
}

uint32_t dock_ease(int32_t k)
{
    if (k < 0)
        k = 0;
    if (k > DOCK_EASE_TICKS)
        k = DOCK_EASE_TICKS;
    int64_t t = DOCK_EASE_TICKS - k, n3 = (int64_t)DOCK_EASE_TICKS * DOCK_EASE_TICKS * DOCK_EASE_TICKS;
    return (uint32_t)(65536 - (65536 * t * t * t) / n3);
}

static bool dock_all_rest(const struct dock *d)
{
    for (int32_t i = 0; i < d->n; i++)
        if (d->cur[i] != d->rest_w[i])
            return false;
    return true;
}

bool dock_set_hot(struct dock *d, int32_t hot, uint64_t now)
{
    if (!dock_is_tile(d, hot))
        hot = -1;
    if (hot == d->hot)
        return false;
    d->hot = hot;
    if (hot >= 0)
        d->anchor = hot;
    bool changed = false;
    for (int32_t i = 0; i < d->n; i++) {
        int32_t t = dock_target(d, i, hot);
        if (t != d->to[i])
            changed = true;
        d->from[i] = d->cur[i];
        d->to[i] = t;
    }
    if (d->instant) {
        for (int32_t i = 0; i < d->n; i++)
            d->cur[i] = d->to[i];
        d->moving = false;
    } else {
        d->t0 = now;
        d->moving = false;
        for (int32_t i = 0; i < d->n; i++)
            if (d->cur[i] != d->to[i])
                d->moving = true;
    }
    if (hot < 0 && dock_all_rest(d))
        d->anchor = -1;
    dock_layout(d);
    return changed;
}

bool dock_tick(struct dock *d, uint64_t now)
{
    if (!d->moving)
        return false;
    int64_t k64 = (int64_t)(now - d->t0);
    int32_t k = k64 > DOCK_EASE_TICKS ? DOCK_EASE_TICKS : (int32_t)k64;
    uint32_t e = dock_ease(k);
    bool changed = false;
    for (int32_t i = 0; i < d->n; i++) {
        int32_t v = d->from[i] + (int32_t)dock_floor16((int64_t)(d->to[i] - d->from[i]) * e + 32768);
        if (k >= DOCK_EASE_TICKS)
            v = d->to[i];
        if (v != d->cur[i]) {
            d->cur[i] = v;
            changed = true;
        }
    }
    if (k >= DOCK_EASE_TICKS) {
        d->moving = false;
        if (d->hot < 0 && dock_all_rest(d))
            d->anchor = -1;
    }
    if (changed)
        dock_layout(d);
    return changed;
}

void dock_layout(struct dock *d)
{
    int32_t gap = dock_px(DOCK_GAP, d->s);
    int32_t xs[DOCK_ITEMS_MAX];
    int32_t a = dock_is_tile(d, d->anchor) ? d->anchor : -1;
    if (a < 0) {
        int32_t x = d->rest_x0 + dock_px(DOCK_PAD_L, d->s);
        for (int32_t i = 0; i < d->n; i++) {
            xs[i] = x;
            x += d->cur[i] + gap;
        }
    } else {
        xs[a] = (d->rest_cx2[a] - d->cur[a]) / 2;
        for (int32_t j = a - 1; j >= 0; j--)
            xs[j] = xs[j + 1] - gap - d->cur[j];
        for (int32_t j = a + 1; j < d->n; j++)
            xs[j] = xs[j - 1] + d->cur[j - 1] + gap;
    }
    for (int32_t i = 0; i < d->n; i++) {
        int32_t rh = dock_rest_h(d, i);
        int32_t bottom = d->bar_y + (d->bar_h - rh) / 2 + rh;
        int32_t h = d->kind[i] == DOCK_KIND_SEP ? rh : d->cur[i];
        d->item[i] = (struct rect){ xs[i], bottom - h, d->cur[i], h };
    }
    int32_t x0 = d->n > 0 ? xs[0] - dock_px(DOCK_PAD_L, d->s) : d->rest_x0;
    int32_t last = d->n > 0 ? xs[d->n - 1] + d->cur[d->n - 1] : x0 + dock_px(DOCK_PAD_L, d->s);
    int32_t cx = last + dock_px(DOCK_CLOCK_GAP, d->s);
    d->clock = (struct rect){ cx, d->bar_y, d->clock_w, d->bar_h };
    int32_t x1 = cx + d->clock_w + dock_px(DOCK_PAD_R, d->s);
    d->bar = (struct rect){ x0, d->bar_y, x1 - x0, d->bar_h };
    d->bounds = dock_bounds(d);
}

static bool dock_in(struct rect r, int32_t x, int32_t y)
{
    return r.w > 0 && r.h > 0 && x >= r.x && x < r.x + r.w && y >= r.y && y < r.y + r.h;
}

int32_t dock_hit(const struct dock *d, int32_t x, int32_t y)
{
    for (int32_t i = 0; i < d->n; i++)
        if (dock_in(d->item[i], x, y))
            return i;
    return -1;
}

int32_t dock_hot_at(const struct dock *d, int32_t x, int32_t y)
{
    bool over = dock_in(d->bar, x, y);
    int32_t first = -1, last = -1;
    for (int32_t i = 0; i < d->n; i++) {
        if (d->kind[i] != DOCK_KIND_TILE)
            continue;
        if (dock_in(d->item[i], x, y))
            return i;
        if (first < 0)
            first = i;
        last = i;
    }
    if (!over || first < 0)
        return -1;
    if (x < d->item[first].x || x >= d->item[last].x + d->item[last].w)
        return -1;
    /* In a gap between tiles: the tile whose drawn centre is nearest (the
     * left one on a tie), so crossing a gap never drops the magnify. */
    int32_t best = -1;
    int64_t bd = 0;
    for (int32_t i = first; i <= last; i++) {
        if (d->kind[i] != DOCK_KIND_TILE)
            continue;
        int64_t dx = 2 * (int64_t)x + 1 - (2 * (int64_t)d->item[i].x + d->item[i].w);
        if (dx < 0)
            dx = -dx;
        if (best < 0 || dx < bd) {
            best = i;
            bd = dx;
        }
    }
    return best;
}

struct rect dock_bounds(const struct dock *d)
{
    int32_t x0 = d->bar.x, y0 = d->bar.y, x1 = d->bar.x + d->bar.w, y1 = d->bar.y + d->bar.h;
    for (int32_t i = 0; i < d->n; i++) {
        struct rect r = d->item[i];
        if (r.w <= 0 || r.h <= 0)
            continue;
        if (r.x < x0)
            x0 = r.x;
        if (r.y < y0)
            y0 = r.y;
        if (r.x + r.w > x1)
            x1 = r.x + r.w;
        if (r.y + r.h > y1)
            y1 = r.y + r.h;
    }
    return (struct rect){ x0, y0, x1 - x0, y1 - y0 };
}
