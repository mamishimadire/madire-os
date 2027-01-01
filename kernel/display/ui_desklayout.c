/*
 * The desktop icons' places, the pure part (1.6a D1); see ui_desklayout.h.
 */
#include "kernel/display/ui_desklayout.h"

#define DL_NONE    0xFFFFu

/* Size z's grid step across and down, in dp (1.6a D2). */
static int32_t dl_pitch_x(uint32_t z)
{
    return desk_size_def(z)->cell_w + DESK_GAP_DP;
}

static int32_t dl_pitch_y(uint32_t z)
{
    return desk_size_def(z)->cell_h + DESK_GAP_DP;
}

void desk_settings_default(struct desk_settings *set)
{
    set->size = DESK_SIZE_MEDIUM;
    set->automatic = false;
    set->align = set->show = true;
}

struct desk_place desk_layout_cell_place(uint32_t z, uint32_t col, uint32_t row)
{
    int64_t x = DESK_MARGIN_X_DP + (int64_t)col * dl_pitch_x(z), y = DESK_MARGIN_Y_DP + (int64_t)row * dl_pitch_y(z);
    if (x > DESK_LAYOUT_DP_MAX)
        x = DESK_LAYOUT_DP_MAX;
    if (y > DESK_LAYOUT_DP_MAX)
        y = DESK_LAYOUT_DP_MAX;
    return (struct desk_place){ (int16_t)x, (int16_t)y };
}

static uint32_t dl_snap1(int32_t v, int32_t margin, int32_t pitch, uint32_t count)
{
    int32_t c = v <= margin ? 0 : (v - margin + pitch / 2) / pitch;
    if (count == 0)
        return 0;
    return (uint32_t)c >= count ? count - 1u : (uint32_t)c;
}

void desk_layout_snap(uint32_t z, struct desk_place p, uint32_t cols, uint32_t rows, uint32_t *col, uint32_t *row)
{
    *col = dl_snap1(p.x, DESK_MARGIN_X_DP, dl_pitch_x(z), cols);
    *row = dl_snap1(p.y, DESK_MARGIN_Y_DP, dl_pitch_y(z), rows);
}

/* v dp along one axis with grid step `from`, as with step `to` (1.6a D2). */
static int16_t dl_convert1(int32_t v, int32_t margin, int32_t from, int32_t to)
{
    if (v > margin) {
        int32_t k = (v - margin) / from, rest = (v - margin) % from;
        v = margin + k * to + (rest * to + from / 2) / from;
    }
    return (int16_t)(v > DESK_LAYOUT_DP_MAX ? DESK_LAYOUT_DP_MAX : v);
}

struct desk_place desk_layout_convert(struct desk_place p, uint32_t from, uint32_t to)
{
    if (p.x < 0 || from == to)
        return p;
    return (struct desk_place){ dl_convert1(p.x, DESK_MARGIN_X_DP, dl_pitch_x(from), dl_pitch_x(to)),
                                dl_convert1(p.y, DESK_MARGIN_Y_DP, dl_pitch_y(from), dl_pitch_y(to)) };
}

uint32_t desk_layout_cells(uint32_t cols, uint32_t rows)
{
    uint64_t c = (uint64_t)cols * rows;
    return c > DESK_LAYOUT_CELLS ? DESK_LAYOUT_CELLS : (uint32_t)c;
}

static bool dl_taken(const uint32_t *taken, uint32_t k)
{
    return (taken[k / 32u] >> (k % 32u)) & 1u;
}

static void dl_take(uint32_t *taken, uint32_t k)
{
    taken[k / 32u] |= 1u << (k % 32u);
}

/* The free cell nearest cell (c, r) (either may lie off the grid), or
 * DL_NONE: the smallest squared distance in dp, ties to the lower cell. */
static uint32_t dl_nearest(uint32_t z, const uint32_t *taken, uint32_t used, uint32_t rows, int64_t c, int64_t r)
{
    int64_t px = dl_pitch_x(z), py = dl_pitch_y(z);
    uint32_t best = DL_NONE;
    int64_t bd = 0;
    for (uint32_t k = 0; k < used; k++) {
        if (dl_taken(taken, k))
            continue;
        int64_t dx = ((int64_t)(k / rows) - c) * px, dy = ((int64_t)(k % rows) - r) * py;
        int64_t d = dx * dx + dy * dy;
        if (best == DL_NONE || d < bd) {
            best = k;
            bd = d;
        }
    }
    return best;
}

void desk_layout_arrange(uint32_t z, const struct desk_place *want, uint32_t n, uint32_t cols, uint32_t rows,
                         uint16_t *cell)
{
    uint32_t taken[DESK_LAYOUT_CELLS / 32u];
    for (uint32_t k = 0; k < DESK_LAYOUT_CELLS / 32u; k++)
        taken[k] = 0;
    if (n > DESK_ICONS_MAX)
        n = DESK_ICONS_MAX;
    uint32_t used = rows ? desk_layout_cells(cols, rows) : 0u;
    for (uint32_t i = 0; i < n; i++)
        cell[i] = (uint16_t)DL_NONE;
    /* Pass 0: the places on this screen; pass 1: those off it (clamped
     * to its edge), so they never take an on-screen place's cell
     * (review F5). */
    for (uint32_t pass = 0; pass < 2u; pass++)
        for (uint32_t i = 0; i < n; i++) {
            if (want[i].x < 0 || used == 0)
                continue;
            uint32_t uc, ur, c, r;
            desk_layout_snap(z, want[i], DESK_LAYOUT_CELLS, DESK_LAYOUT_CELLS, &uc, &ur);
            bool on = uc < cols && ur < rows && uc * rows + ur < used;
            if (on != (pass == 0))
                continue;
            desk_layout_snap(z, want[i], cols, rows, &c, &r);
            uint32_t k = c * rows + r;
            if (k >= used || dl_taken(taken, k))
                k = dl_nearest(z, taken, used, rows, c, r);
            if (k == DL_NONE)
                continue;
            dl_take(taken, k);
            cell[i] = (uint16_t)k;
        }
    uint32_t next = 0;
    for (uint32_t i = 0; i < n; i++) {
        if (want[i].x >= 0)
            continue;                   /* placed (a cell, or none left) */
        while (next < used && dl_taken(taken, next))
            next++;
        if (next >= used)
            continue;
        dl_take(taken, next);
        cell[i] = (uint16_t)next;
    }
}

void desk_layout_move(uint32_t z, const uint16_t *cell, uint32_t n, const uint8_t *sel, uint32_t held, int32_t tc,
                      int32_t tr, uint32_t cols, uint32_t rows, uint16_t *out)
{
    uint32_t taken[DESK_LAYOUT_CELLS / 32u];
    for (uint32_t k = 0; k < DESK_LAYOUT_CELLS / 32u; k++)
        taken[k] = 0;
    if (n > DESK_ICONS_MAX)
        n = DESK_ICONS_MAX;
    uint32_t used = rows ? desk_layout_cells(cols, rows) : 0u;
    for (uint32_t i = 0; i < n; i++) {
        out[i] = cell[i];
        if (!sel[i] && cell[i] < used)
            dl_take(taken, cell[i]);
    }
    if (held >= n || !sel[held] || cell[held] >= used)
        return;                         /* nothing to move by */
    int64_t dc = (int64_t)tc - cell[held] / rows, dr = (int64_t)tr - cell[held] % rows;
    for (uint32_t step = 0; step <= n; step++) {
        uint32_t i = step == 0 ? held : step - 1u;
        if (i >= n || (step > 0 && i == held) || !sel[i] || cell[i] >= used)
            continue;
        int64_t c = (int64_t)(cell[i] / rows) + dc, r = (int64_t)(cell[i] % rows) + dr;
        uint32_t k = DL_NONE;
        if (c >= 0 && r >= 0 && c < (int64_t)cols && r < (int64_t)rows) {
            k = (uint32_t)c * rows + (uint32_t)r;
            if (k >= used || dl_taken(taken, k))
                k = DL_NONE;
        }
        if (k == DL_NONE)
            k = dl_nearest(z, taken, used, rows, c, r);
        if (k == DL_NONE)
            k = cell[i];                /* never: its own cell is free */
        dl_take(taken, k);
        out[i] = (uint16_t)k;
    }
}

/* ---- 1.6a D2: free places (Align icons to grid off) ---- */

/* True if a cell at (x, y) overlaps no icon with a place in at. */
static bool dl_spot_free(uint32_t z, const struct desk_place *at, uint32_t n, int32_t x, int32_t y)
{
    struct desk_place p = { (int16_t)x, (int16_t)y };
    for (uint32_t i = 0; i < n; i++)
        if (at[i].x >= 0 && desk_layout_overlap(z, at[i], p))
            return false;
    return true;
}

static int32_t dl_clamp(int32_t v, int32_t max)
{
    return v < 0 ? 0 : v > max ? max : v;
}

/* The free spot nearest (x, y) (on the area): itself, else beside a placed
 * icon, else a free grid cell, else one touching an icon or the area's edge
 * at its left and at its top; x < 0 if there is none (D2's review: any free
 * spot moved left, then up, until it touches one each way is such a spot,
 * so none is missed). */
static struct desk_place dl_spot(uint32_t z, const struct desk_place *at, uint32_t n, int32_t x, int32_t y,
                                 int32_t mx, int32_t my, uint32_t cols, uint32_t rows)
{
    const struct desk_size_def *sz = desk_size_def(z);
    struct desk_place best = { -1, -1 };
    int64_t bd = 0;
    if (dl_spot_free(z, at, n, x, y))
        return (struct desk_place){ (int16_t)x, (int16_t)y };
    for (uint32_t i = 0; i < n; i++) {
        if (at[i].x < 0)
            continue;
        for (uint32_t side = 0; side < 4u; side++) {
            int32_t cx = side == 0 ? at[i].x - sz->cell_w : side == 1 ? at[i].x + sz->cell_w : x;
            int32_t cy = side == 2 ? at[i].y - sz->cell_h : side == 3 ? at[i].y + sz->cell_h : y;
            int64_t d = (int64_t)(cx - x) * (cx - x) + (int64_t)(cy - y) * (cy - y);
            if (cx < 0 || cy < 0 || cx > mx || cy > my || (best.x >= 0 && d >= bd) || !dl_spot_free(z, at, n, cx, cy))
                continue;
            best = (struct desk_place){ (int16_t)cx, (int16_t)cy };
            bd = d;
        }
    }
    if (best.x >= 0)
        return best;
    uint32_t used = rows ? desk_layout_cells(cols, rows) : 0u;
    for (uint32_t k = 0; k < used; k++) {
        struct desk_place p = desk_layout_cell_place(z, k / rows, k % rows);
        int64_t d = (int64_t)(p.x - x) * (p.x - x) + (int64_t)(p.y - y) * (p.y - y);
        if ((best.x >= 0 && d >= bd) || !dl_spot_free(z, at, n, p.x, p.y))
            continue;
        best = p;
        bd = d;
    }
    if (best.x >= 0)
        return best;
    for (uint32_t i = 0; i <= n; i++) {         /* n: the area's edge */
        int32_t cx = i == n ? 0 : at[i].x + sz->cell_w;
        if ((i < n && at[i].x < 0) || cx > mx)
            continue;
        for (uint32_t j = 0; j <= n; j++) {
            int32_t cy = j == n ? 0 : at[j].y + sz->cell_h;
            int64_t d = (int64_t)(cx - x) * (cx - x) + (int64_t)(cy - y) * (cy - y);
            if ((j < n && at[j].x < 0) || cy > my || (best.x >= 0 && d >= bd) || !dl_spot_free(z, at, n, cx, cy))
                continue;
            best = (struct desk_place){ (int16_t)cx, (int16_t)cy };
            bd = d;
        }
    }
    return best;
}

struct desk_place desk_layout_spot(uint32_t z, const struct desk_place *at, uint32_t n, struct desk_place p,
                                   struct desk_place m, uint32_t cols, uint32_t rows)
{
    return dl_spot(z, at, n, dl_clamp(p.x, m.x), dl_clamp(p.y, m.y), m.x, m.y, cols, rows);
}

bool desk_layout_free(uint32_t z, const struct desk_place *want, uint32_t n, int32_t mx, int32_t my, uint32_t cols,
                      uint32_t rows, struct desk_place *at)
{
    uint32_t used = rows ? desk_layout_cells(cols, rows) : 0u, next = 0;
    bool lost = false;
    if (n > DESK_ICONS_MAX)
        n = DESK_ICONS_MAX;
    for (uint32_t i = 0; i < n; i++)
        at[i] = (struct desk_place){ -1, -1 };
    for (uint32_t i = 0; i < n; i++)    /* on the area, on no other */
        if (want[i].x >= 0 && want[i].x <= mx && want[i].y >= 0 && want[i].y <= my &&
            dl_spot_free(z, at, n, want[i].x, want[i].y))
            at[i] = want[i];
    for (uint32_t i = 0; i < n; i++)    /* the others with a place: the nearest free spot */
        if (want[i].x >= 0 && at[i].x < 0) {
            at[i] = dl_spot(z, at, n, dl_clamp(want[i].x, mx), dl_clamp(want[i].y, my), mx, my, cols, rows);
            lost |= at[i].x < 0;
        }
    for (uint32_t i = 0; i < n; i++) {  /* no place: the first grid cell that touches no icon */
        if (want[i].x >= 0)
            continue;
        for (; next < used && at[i].x < 0; next++) {
            struct desk_place p = desk_layout_cell_place(z, next / rows, next % rows);
            if (dl_spot_free(z, at, n, p.x, p.y))
                at[i] = p;
        }
        if (at[i].x < 0 && !lost)       /* D2's review: every grid cell touches an icon: a spot between them */
            at[i] = dl_spot(z, at, n, dl_clamp(DESK_MARGIN_X_DP, mx), dl_clamp(DESK_MARGIN_Y_DP, my), mx, my, cols, rows);
        lost |= at[i].x < 0;
    }
    if (!lost || used == 0)
        return !lost;
    uint16_t cell[DESK_ICONS_MAX];      /* no room between scattered icons: all on the grid */
    desk_layout_arrange(z, want, n, cols, rows, cell);
    for (uint32_t i = 0; i < n; i++)
        at[i] = cell[i] == DL_NONE ? (struct desk_place){ -1, -1 }
                                   : desk_layout_cell_place(z, cell[i] / rows, cell[i] % rows);
    return false;
}

bool desk_layout_free_move(uint32_t z, const struct desk_place *at, uint32_t n, const uint8_t *sel, uint32_t held,
                           int32_t tx, int32_t ty, int32_t mx, int32_t my, uint32_t cols, uint32_t rows,
                           struct desk_place *out)
{
    bool ok = held < n && sel[held] && at[held].x >= 0;
    if (n > DESK_ICONS_MAX)
        n = DESK_ICONS_MAX;
    for (uint32_t i = 0; i < n; i++)
        out[i] = ok && sel[i] ? (struct desk_place){ -1, -1 } : at[i];
    if (!ok)
        return false;
    int32_t dx = tx - at[held].x, dy = ty - at[held].y;
    for (uint32_t step = 0; step <= n && ok; step++) {
        uint32_t i = step == 0 ? held : step - 1u;
        if (i >= n || (step > 0 && i == held) || !sel[i] || at[i].x < 0)
            continue;
        out[i] = dl_spot(z, out, n, dl_clamp(at[i].x + dx, mx), dl_clamp(at[i].y + dy, my), mx, my, cols, rows);
        ok = out[i].x >= 0;
    }
    for (uint32_t i = 0; i < n && !ok; i++)
        out[i] = at[i];
    return ok;
}

/* ---- 1.6a D2: Auto arrange and Sort by ---- */

/* Icon i's rank by its place: its cell on an endless grid, or last. */
static uint32_t dl_rank(uint32_t z, struct desk_place p)
{
    uint32_t c, r;
    if (p.x < 0)
        return 0xFFFFFFFFu;
    desk_layout_snap(z, p, DESK_LAYOUT_CELLS, DESK_LAYOUT_CELLS, &c, &r);
    return c * DESK_LAYOUT_CELLS + r;
}

void desk_layout_auto(uint32_t z, const struct desk_place *want, uint32_t n, uint32_t cols, uint32_t rows,
                      uint16_t *cell)
{
    uint32_t used = rows ? desk_layout_cells(cols, rows) : 0u;
    if (n > DESK_ICONS_MAX)
        n = DESK_ICONS_MAX;
    for (uint32_t i = 0; i < n; i++) {
        uint32_t k = 0, ri = dl_rank(z, want[i]);
        for (uint32_t j = 0; j < n; j++) {
            uint32_t rj = dl_rank(z, want[j]);
            k += rj < ri || (rj == ri && j < i);
        }
        cell[i] = (uint16_t)(k < used ? k : DL_NONE);
    }
}

void desk_layout_auto_move(const uint16_t *cell, uint32_t n, const uint8_t *sel, uint32_t held, int32_t tc,
                           int32_t tr, uint32_t cols, uint32_t rows, uint16_t *out)
{
    uint32_t nsel = 0, before = 0;
    if (n > DESK_ICONS_MAX)
        n = DESK_ICONS_MAX;
    for (uint32_t i = 0; i < n; i++)
        out[i] = cell[i];
    if (held >= n || !sel[held] || cell[held] == DL_NONE || cols == 0 || rows == 0)
        return;
    for (uint32_t i = 0; i < n; i++)
        if (sel[i] && cell[i] != DL_NONE) {
            nsel++;
            before += cell[i] < cell[held];     /* the selected ones ahead of the held one */
        }
    int64_t t = (int64_t)dl_clamp(tc, (int32_t)cols - 1) * rows + dl_clamp(tr, (int32_t)rows - 1);
    int64_t start = t - before, last = (int64_t)n - nsel;
    start = start < 0 ? 0 : start > last ? last : start;
    for (uint32_t i = 0; i < n; i++) {
        if (cell[i] == DL_NONE)
            continue;
        uint32_t same = 0;              /* how many of its own kind come before it */
        for (uint32_t j = 0; j < n; j++)
            same += cell[j] != DL_NONE && !sel[j] == !sel[i] && cell[j] < cell[i];
        out[i] = (uint16_t)(sel[i] ? (uint32_t)start + same : same < (uint32_t)start ? same : same + nsel);
    }
}

static uint8_t dl_lower(char c)
{
    return (uint8_t)(c >= 'A' && c <= 'Z' ? c + 32 : c);
}

/* A name's ending (after its last '.', not its first byte); its length, 0 if none. */
static uint32_t dl_ending(const struct desk_sort_item *a, const char **e)
{
    uint32_t d = a->len;
    while (d > 0 && a->name[d - 1u] != '.')
        d--;
    if (d < 2u)
        d = a->len;
    *e = a->name + d;
    return a->len - d;
}

/* True if b goes before a (a comes first in the order given). */
static bool dl_sort_before(enum desk_sort by, const struct desk_sort_item *b, const struct desk_sort_item *a)
{
    if (a->folder != b->folder)
        return b->folder;
    if (by == DESK_SORT_SIZE)
        return !a->folder && b->size > a->size;
    if (by == DESK_SORT_DATE)
        return b->mtime > a->mtime;
    if (by != DESK_SORT_TYPE || a->folder)
        return false;
    const char *ea, *eb;
    uint32_t la = dl_ending(a, &ea), lb = dl_ending(b, &eb);
    for (uint32_t i = 0; i < la && i < lb; i++)
        if (dl_lower(ea[i]) != dl_lower(eb[i]))
            return dl_lower(eb[i]) < dl_lower(ea[i]);
    return lb < la;
}

void desk_layout_sort(enum desk_sort by, uint32_t n, void (*item)(void *ctx, uint32_t i, struct desk_sort_item *it),
                      void *ctx, uint8_t *order)
{
    if (n > DESK_ICONS_MAX)
        n = DESK_ICONS_MAX;
    for (uint32_t i = 0; i < n; i++) {
        uint32_t k = i;
        struct desk_sort_item it, o;
        if (i > 0)
            item(ctx, i, &it);
        while (k > 1u) {                /* icon 0, the Trash, stays first */
            item(ctx, order[k - 1u], &o);
            if (!dl_sort_before(by, &it, &o))
                break;
            order[k] = order[k - 1u];
            k--;
        }
        order[k] = (uint8_t)i;
    }
}

/* ---- the layout file ---- */

void desk_layout_parse_init(struct desk_layout_parse *p)
{
    p->r = DESK_LAYOUT_OK;
    p->bytes = p->lines = p->len = 0;
    p->head = p->set_due = false;
    p->version = 0;
    desk_settings_default(&p->set);
}

static bool dl_same(const char *a, uint32_t n, const char *b)
{
    uint32_t i = 0;
    for (; i < n; i++)
        if (b[i] != a[i] || b[i] == 0)
            return false;
    return b[i] == 0;
}

static uint64_t dl_hash(const char *s, uint32_t n)
{
    uint64_t h = 14695981039346656037ull;
    for (uint32_t i = 0; i < n; i++) {
        h ^= (uint8_t)s[i];
        h *= 1099511628211ull;
    }
    return h;
}

/* A plain decimal from 0 to DESK_LAYOUT_DP_MAX at s[*i], up to `end`. */
static bool dl_num(const char *s, uint32_t end, uint32_t *i, int32_t *v)
{
    uint32_t k = *i;
    int32_t x = 0;
    if (k >= end || s[k] < '0' || s[k] > '9')
        return false;
    if (s[k] == '0') {
        k++;
    } else {
        while (k < end && s[k] >= '0' && s[k] <= '9') {
            x = x * 10 + (s[k] - '0');
            if (x > DESK_LAYOUT_DP_MAX)
                return false;
            k++;
        }
    }
    *i = k;
    *v = x;
    return true;
}

/* A name's verdict: OK, E_CTRL or E_NAME (the Trash's own name allowed with trash). */
static enum desk_layout_result dl_name(const char *s, uint32_t n, bool trash)
{
    if (n == 0 || n > DESK_LAYOUT_NAME_MAX)
        return DESK_LAYOUT_E_FORM;
    for (uint32_t i = 0; i < n; i++)
        if ((uint8_t)s[i] < 0x20u || (uint8_t)s[i] == 0x7Fu)
            return DESK_LAYOUT_E_CTRL;
    if (trash && dl_same(s, n, DESK_LAYOUT_TRASH))
        return DESK_LAYOUT_OK;
    for (uint32_t i = 0; i < n; i++)
        if (s[i] == '/')
            return DESK_LAYOUT_E_NAME;
    if ((n == 1 && s[0] == '.') || (n == 2 && s[0] == '.' && s[1] == '.'))
        return DESK_LAYOUT_E_NAME;
    return DESK_LAYOUT_OK;
}

static int32_t dl_abs(int32_t v)
{
    return v < 0 ? -v : v;
}

bool desk_layout_overlap(uint32_t z, struct desk_place a, struct desk_place b)
{
    const struct desk_size_def *d = desk_size_def(z);
    return dl_abs(a.x - b.x) < d->cell_w && dl_abs(a.y - b.y) < d->cell_h;
}

/* 1.6a D2: the settings line's words, in the sizes' order (enum desk_size). */
static const char *const dl_sizes[DESK_SIZES] = { "medium", "large", "small" };

/* w at s[*i] (up to n): stepped over; false if it is not there. */
static bool dl_word(const char *s, uint32_t n, uint32_t *i, const char *w)
{
    uint32_t k = *i;
    for (; *w; w++, k++)
        if (k >= n || s[k] != *w)
            return false;
    *i = k;
    return true;
}

static bool dl_flag(const char *s, uint32_t n, uint32_t *i, const char *w, bool *v)
{
    if (!dl_word(s, n, i, w) || *i >= n || (s[*i] != '0' && s[*i] != '1'))
        return false;
    *v = s[(*i)++] == '1';
    return true;
}

/* The settings line, n bytes, no line feed, exactly as it is written. */
static bool dl_settings(const char *s, uint32_t n, struct desk_settings *set)
{
    uint32_t i = 0, z = 0;
    if (!dl_word(s, n, &i, "size="))
        return false;
    while (z < DESK_SIZES && !dl_word(s, n, &i, dl_sizes[z]))
        z++;
    if (z >= DESK_SIZES)
        return false;
    set->size = (uint8_t)z;
    return dl_flag(s, n, &i, " auto=", &set->automatic) && dl_flag(s, n, &i, " align=", &set->align) &&
           dl_flag(s, n, &i, " show=", &set->show) && i == n;
}

static bool dl_put(char *out, uint32_t size, uint32_t *k, const char *w)
{
    for (; *w; w++) {
        if (*k >= size)
            return false;
        out[(*k)++] = *w;
    }
    return true;
}

uint32_t desk_layout_settings_line(char *out, uint32_t size, const struct desk_settings *set)
{
    uint32_t k = 0;
    if (set->size >= DESK_SIZES || !dl_put(out, size, &k, "size=") || !dl_put(out, size, &k, dl_sizes[set->size]) ||
        !dl_put(out, size, &k, set->automatic ? " auto=1" : " auto=0") ||
        !dl_put(out, size, &k, set->align ? " align=1" : " align=0") ||
        !dl_put(out, size, &k, set->show ? " show=1\n" : " show=0\n"))
        return 0;
    return k;
}

/* A later version's first line (the owner's rule of 27 Dec 2026, the third
 * review): DESK_LAYOUT_HEAD_STEM, then a version that starts with a digit
 * (to the first space, tab, carriage return, line feed or the end) and is
 * neither "1" nor "2" (1.6a D2). "1" or "2" followed by a carriage return
 * or a space is this version's line, damaged. */
static bool dl_later(const char *s, uint32_t n)
{
    uint32_t stem = sizeof(DESK_LAYOUT_HEAD_STEM) - 1u, t = stem;
    if (n <= stem)
        return false;
    for (uint32_t i = 0; i < stem; i++)
        if (s[i] != DESK_LAYOUT_HEAD_STEM[i])
            return false;
    if (s[stem] < '0' || s[stem] > '9')
        return false;
    while (t < n && s[t] != ' ' && s[t] != '\t' && s[t] != '\r' && s[t] != '\n')
        t++;
    return !(t - stem == 1u && (s[stem] == '1' || s[stem] == '2'));
}

/* The line read (p->line, p->len bytes, no line feed). */
static void dl_line_end(struct desk_layout_parse *p, desk_layout_each each, void *ctx)
{
    const char *s = p->line;
    uint32_t n = p->len;
    p->len = 0;
    if (!p->head) {
        p->set_due = dl_same(s, n, DESK_LAYOUT_HEAD2);     /* 1.6a D2 */
        if (p->set_due || dl_same(s, n, DESK_LAYOUT_HEAD)) {
            p->head = true;
            p->version = p->set_due ? 2 : 1;
            return;
        }
        p->r = dl_later(s, n) ? DESK_LAYOUT_E_VERSION : DESK_LAYOUT_E_HEAD;
        return;
    }
    if (p->set_due) {
        p->set_due = false;
        if (!dl_settings(s, n, &p->set))
            p->r = DESK_LAYOUT_E_FORM;
        return;
    }
    if (p->lines >= DESK_LAYOUT_LINES) {
        p->r = DESK_LAYOUT_E_MANY;
        return;
    }
    uint32_t i = 0;
    int32_t x, y;
    if (!dl_num(s, n, &i, &x) || i >= n || s[i] != ' ') {
        p->r = DESK_LAYOUT_E_FORM;
        return;
    }
    i++;
    if (!dl_num(s, n, &i, &y) || i >= n || s[i] != ' ') {
        p->r = DESK_LAYOUT_E_FORM;
        return;
    }
    i++;
    enum desk_layout_result nr = dl_name(s + i, n - i, true);
    if (nr != DESK_LAYOUT_OK) {
        p->r = nr;
        return;
    }
    uint64_t h = dl_hash(s + i, n - i);
    for (uint32_t k = 0; k < p->lines; k++) {
        if (p->hash[k] == h) {
            p->r = DESK_LAYOUT_E_DUP;
            return;
        }
        if (desk_layout_overlap(p->set.size, p->at[k], (struct desk_place){ (int16_t)x, (int16_t)y })) {
            p->r = DESK_LAYOUT_E_OVERLAP;
            return;
        }
    }
    struct desk_place pl = { (int16_t)x, (int16_t)y };
    p->hash[p->lines] = h;
    p->at[p->lines] = pl;
    p->lines++;
    if (each)
        each(ctx, s + i, n - i, pl);
}

enum desk_layout_result desk_layout_parse_feed(struct desk_layout_parse *p, const char *buf, uint32_t n,
                                               desk_layout_each each, void *ctx)
{
    for (uint32_t k = 0; k < n && p->r == DESK_LAYOUT_OK; k++) {
        char c = buf[k];
        p->bytes++;
        if (c == '\n') {
            dl_line_end(p, each, ctx);
            continue;
        }
        if (p->len >= DESK_LAYOUT_LINE_MAX) {
            p->r = p->head ? DESK_LAYOUT_E_LONG : DESK_LAYOUT_E_HEAD;
            break;
        }
        p->line[p->len++] = c;
    }
    return p->r;
}

enum desk_layout_result desk_layout_parse_end(struct desk_layout_parse *p, desk_layout_each each, void *ctx)
{
    if (p->r == DESK_LAYOUT_OK && p->len > 0)
        dl_line_end(p, each, ctx);      /* the last line's line feed missing */
    if (p->r == DESK_LAYOUT_OK && !p->head)
        p->r = DESK_LAYOUT_E_HEAD;      /* an empty file */
    if (p->r == DESK_LAYOUT_OK && p->set_due)
        p->r = DESK_LAYOUT_E_FORM;      /* 1.6a D2: cut before its settings line */
    return p->r;
}

enum desk_layout_result desk_layout_size(uint64_t size)
{
    return size > DESK_LAYOUT_FILE_MAX ? DESK_LAYOUT_E_BIG : DESK_LAYOUT_OK;
}

struct desk_place desk_layout_snap_place(uint32_t z, struct desk_place p)
{
    uint32_t c, r;
    if (p.x < 0)
        return p;
    desk_layout_snap(z, p, DESK_LAYOUT_CELLS, DESK_LAYOUT_CELLS, &c, &r);
    return desk_layout_cell_place(z, c, r);
}

bool desk_layout_is_later(const char *s, uint32_t n)
{
    return dl_later(s, n);
}

bool desk_layout_may_save(enum desk_layout_result refused, bool later)
{
    if (refused == DESK_LAYOUT_OK)
        return true;
    return refused != DESK_LAYOUT_E_VERSION && refused != DESK_LAYOUT_E_BIG && !later;
}

const char *desk_layout_reason(enum desk_layout_result r)
{
    switch (r) {
    case DESK_LAYOUT_OK:
        return "ok";
    case DESK_LAYOUT_E_BIG:
        return "too big";
    case DESK_LAYOUT_E_HEAD:
        return "not a layout file";
    case DESK_LAYOUT_E_VERSION:
        return "a later version";
    case DESK_LAYOUT_E_MANY:
        return "too many lines";
    case DESK_LAYOUT_E_LONG:
        return "a line too long";
    case DESK_LAYOUT_E_FORM:
        return "a bad line";
    case DESK_LAYOUT_E_CTRL:
        return "a control byte in a name";
    case DESK_LAYOUT_E_NAME:
        return "a bad name";
    case DESK_LAYOUT_E_DUP:
        return "a name twice";
    case DESK_LAYOUT_E_OVERLAP:
        return "two icons in one place";
    }
    return "?";
}

bool desk_layout_name_ok(const char *name, uint32_t len)
{
    return dl_name(name, len, false) == DESK_LAYOUT_OK;
}

static uint32_t dl_put_num(char *out, int32_t v)
{
    char t[8];
    uint32_t n = 0, k = 0;
    do {
        t[n++] = (char)('0' + v % 10);
        v /= 10;
    } while (v > 0);
    while (n > 0)
        out[k++] = t[--n];
    return k;
}

uint32_t desk_layout_line(char *out, uint32_t size, struct desk_place p, const char *name, uint32_t len)
{
    if (p.x < 0 || p.y < 0 || p.x > DESK_LAYOUT_DP_MAX || p.y > DESK_LAYOUT_DP_MAX ||
        dl_name(name, len, true) != DESK_LAYOUT_OK)
        return 0;
    char t[16];
    uint32_t k = dl_put_num(t, p.x);
    t[k++] = ' ';
    k += dl_put_num(t + k, p.y);
    t[k++] = ' ';
    if ((uint64_t)k + len + 1u > size)
        return 0;
    for (uint32_t i = 0; i < k; i++)
        out[i] = t[i];
    for (uint32_t i = 0; i < len; i++)
        out[k + i] = name[i];
    out[k + len] = '\n';
    return k + len + 1u;
}
