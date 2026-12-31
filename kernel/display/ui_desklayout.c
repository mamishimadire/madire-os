/*
 * The desktop icons' places, the pure part (1.6a D1); see ui_desklayout.h.
 */
#include "kernel/display/ui_desklayout.h"

#define DL_PITCH_X (DESK_CELL_W_DP + DESK_GAP_DP)
#define DL_PITCH_Y (DESK_CELL_H_DP + DESK_GAP_DP)
#define DL_NONE    0xFFFFu

struct desk_place desk_layout_cell_place(uint32_t col, uint32_t row)
{
    int64_t x = DESK_MARGIN_X_DP + (int64_t)col * DL_PITCH_X, y = DESK_MARGIN_Y_DP + (int64_t)row * DL_PITCH_Y;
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

void desk_layout_snap(struct desk_place p, uint32_t cols, uint32_t rows, uint32_t *col, uint32_t *row)
{
    *col = dl_snap1(p.x, DESK_MARGIN_X_DP, DL_PITCH_X, cols);
    *row = dl_snap1(p.y, DESK_MARGIN_Y_DP, DL_PITCH_Y, rows);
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
static uint32_t dl_nearest(const uint32_t *taken, uint32_t used, uint32_t rows, int64_t c, int64_t r)
{
    uint32_t best = DL_NONE;
    int64_t bd = 0;
    for (uint32_t k = 0; k < used; k++) {
        if (dl_taken(taken, k))
            continue;
        int64_t dx = ((int64_t)(k / rows) - c) * DL_PITCH_X, dy = ((int64_t)(k % rows) - r) * DL_PITCH_Y;
        int64_t d = dx * dx + dy * dy;
        if (best == DL_NONE || d < bd) {
            best = k;
            bd = d;
        }
    }
    return best;
}

void desk_layout_arrange(const struct desk_place *want, uint32_t n, uint32_t cols, uint32_t rows, uint16_t *cell)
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
            desk_layout_snap(want[i], DESK_LAYOUT_CELLS, DESK_LAYOUT_CELLS, &uc, &ur);
            bool on = uc < cols && ur < rows && uc * rows + ur < used;
            if (on != (pass == 0))
                continue;
            desk_layout_snap(want[i], cols, rows, &c, &r);
            uint32_t k = c * rows + r;
            if (k >= used || dl_taken(taken, k))
                k = dl_nearest(taken, used, rows, c, r);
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

void desk_layout_move(const uint16_t *cell, uint32_t n, const uint8_t *sel, uint32_t held, int32_t tc, int32_t tr,
                      uint32_t cols, uint32_t rows, uint16_t *out)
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
            k = dl_nearest(taken, used, rows, c, r);
        if (k == DL_NONE)
            k = cell[i];                /* never: its own cell is free */
        dl_take(taken, k);
        out[i] = (uint16_t)k;
    }
}

/* ---- the layout file ---- */

void desk_layout_parse_init(struct desk_layout_parse *p)
{
    p->r = DESK_LAYOUT_OK;
    p->bytes = p->lines = p->len = 0;
    p->head = false;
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

bool desk_layout_overlap(struct desk_place a, struct desk_place b)
{
    return dl_abs(a.x - b.x) < DESK_CELL_W_DP && dl_abs(a.y - b.y) < DESK_CELL_H_DP;
}

/* A later version's first line (the owner's rule of 27 Dec 2026, the third
 * review): DESK_LAYOUT_HEAD_STEM, then a version that starts with a digit
 * (to the first space, tab, carriage return, line feed or the end) and is
 * not "1". "1" followed by a carriage return or a space is this version's
 * line, damaged. */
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
    return !(t - stem == 1u && s[stem] == '1');
}

/* The line read (p->line, p->len bytes, no line feed). */
static void dl_line_end(struct desk_layout_parse *p, desk_layout_each each, void *ctx)
{
    const char *s = p->line;
    uint32_t n = p->len;
    p->len = 0;
    if (!p->head) {
        if (dl_same(s, n, DESK_LAYOUT_HEAD)) {
            p->head = true;
            return;
        }
        p->r = dl_later(s, n) ? DESK_LAYOUT_E_VERSION : DESK_LAYOUT_E_HEAD;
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
        if (desk_layout_overlap(p->at[k], (struct desk_place){ (int16_t)x, (int16_t)y })) {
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
    return p->r;
}

enum desk_layout_result desk_layout_size(uint64_t size)
{
    return size > DESK_LAYOUT_FILE_MAX ? DESK_LAYOUT_E_BIG : DESK_LAYOUT_OK;
}

struct desk_place desk_layout_snap_place(struct desk_place p)
{
    uint32_t c, r;
    if (p.x < 0)
        return p;
    desk_layout_snap(p, DESK_LAYOUT_CELLS, DESK_LAYOUT_CELLS, &c, &r);
    return desk_layout_cell_place(c, r);
}

bool desk_layout_is_later(const char *s, uint32_t n)
{
    return dl_later(s, n);
}

bool desk_layout_may_save(enum desk_layout_result refused, bool later)
{
    if (refused == DESK_LAYOUT_OK)
        return true;
    return refused != DESK_LAYOUT_E_VERSION && !later;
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
