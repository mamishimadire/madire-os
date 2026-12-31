/*
 * Undo and redo, the pure part (1.6 stage 3); see undo_core.h.
 */
#include "kernel/files/undo_core.h"

#define UNDO_REC_BYTES  ((uint32_t)sizeof(struct undo_rec))
#define UNDO_ITEM_BYTES ((uint32_t)sizeof(struct undo_item))

_Static_assert(sizeof(struct undo_ident) == 32, "an identity is 32 bytes");
_Static_assert(sizeof(struct undo_rec) % 8 == 0, "a record's header keeps 8-byte alignment");
_Static_assert(sizeof(struct undo_item) % 8 == 0, "an item keeps 8-byte alignment");

static uint32_t undo_pad8(uint32_t x)
{
    return (x + 7u) & ~7u;
}

/* n bytes from src to dst (the ranges may overlap). */
static void undo_bytes_move(uint8_t *dst, const uint8_t *src, uint32_t n)
{
    if (dst == src || n == 0)
        return;
    if (dst < src) {
        for (uint32_t i = 0; i < n; i++)
            dst[i] = src[i];
    } else {
        for (uint32_t i = n; i > 0; i--)
            dst[i - 1] = src[i - 1];
    }
}

/* Field by field (no struct copy the compiler could turn into a library
 * call); a null source gives "nothing" (kind 0). */
static void undo_ident_copy(struct undo_ident *d, const struct undo_ident *s)
{
    d->ino = s ? s->ino : 0;
    d->size = s ? s->size : 0;
    d->mtime = s ? s->mtime : 0;
    d->gen = s ? s->gen : 0;
    d->fs_id = s ? s->fs_id : 0;
    d->kind = s ? s->kind : 0;
    d->pad = 0;
}

void undo_init(struct undo_hist *h, uint8_t *arena, uint32_t size)
{
    h->arena = arena;
    h->size = size & ~7u;
    h->used = 0;
    h->n = 0;
    h->building = false;
    h->too_large = false;
    h->b_off = h->b_items = h->b_bytes = 0;
}

bool undo_same(const struct undo_ident *a, const struct undo_ident *b)
{
    return a->kind != 0 && a->kind == b->kind && a->fs_id == b->fs_id && a->ino == b->ino && a->gen == b->gen;
}

bool undo_same_exact(const struct undo_ident *a, const struct undo_ident *b)
{
    return undo_same(a, b) && a->size == b->size && a->mtime == b->mtime;
}

struct undo_rec *undo_rec_at(const struct undo_hist *h, int32_t k)
{
    if (k < 0 || (uint32_t)k >= h->n)
        return 0;
    return (struct undo_rec *)(void *)(h->arena + h->off[k]);
}

/* The end of the bytes in use: the record being built included. */
static uint32_t undo_end(const struct undo_hist *h)
{
    return h->building && !h->too_large ? h->b_off + h->b_bytes : h->used;
}

/* Record k taken out (counted in dr when dr is given); everything after
 * it moved down. */
static void undo_drop(struct undo_hist *h, uint32_t k, struct undo_dropped *dr)
{
    struct undo_rec *r = undo_rec_at(h, (int32_t)k);
    uint32_t off = h->off[k], b = r->bytes, end = undo_end(h);
    if (dr) {
        dr->count++;
        dr->action = r->action;
        dr->n = r->n;
    }
    undo_bytes_move(h->arena + off, h->arena + off + b, end - off - b);
    for (uint32_t j = k; j + 1u < h->n; j++)
        h->off[j] = h->off[j + 1u] - b;
    h->n--;
    h->used -= b;
    if (h->building && !h->too_large)
        h->b_off -= b;
}

/* Record k's bytes cut to `bytes` (its kept part already at its start);
 * everything after it moved down. */
static void undo_shrink(struct undo_hist *h, uint32_t k, uint32_t bytes)
{
    struct undo_rec *r = undo_rec_at(h, (int32_t)k);
    uint32_t off = h->off[k], old = r->bytes, cut = old - bytes, end = undo_end(h);
    undo_bytes_move(h->arena + off + bytes, h->arena + off + old, end - off - old);
    r->bytes = bytes;
    for (uint32_t j = k + 1u; j < h->n; j++)
        h->off[j] -= cut;
    h->used -= cut;
    if (h->building && !h->too_large)
        h->b_off -= cut;
}

/* Room for `need` more bytes past the end: the oldest records dropped
 * (never record *keep; its index followed). False if there is no room
 * even then. */
static bool undo_room(struct undo_hist *h, uint32_t need, int32_t *keep, struct undo_dropped *dr)
{
    while (h->size < undo_end(h) || h->size - undo_end(h) < need) {
        uint32_t j = 0;
        if (keep && *keep == 0)
            j = 1;
        if (j >= h->n)
            return false;
        undo_drop(h, j, dr);
        if (keep && *keep > (int32_t)j)
            (*keep)--;
    }
    return true;
}

void undo_abandon(struct undo_hist *h)
{
    h->building = false;
    h->too_large = false;
    h->b_items = h->b_bytes = 0;
    h->b_off = h->used;
}

const char *undo_building_src(const struct undo_hist *h, uint32_t *len)
{
    *len = 0;
    if (!h->building || h->too_large)
        return 0;
    const struct undo_rec *r = (const struct undo_rec *)(const void *)(h->arena + h->b_off);
    *len = r->src_len;
    return undo_rec_src(r);
}

void undo_begin(struct undo_hist *h, enum undo_action a, const char *src, uint32_t src_len,
                const struct undo_ident *src_id, const char *dst, uint32_t dst_len, const struct undo_ident *dst_id,
                struct undo_dropped *dropped)
{
    undo_abandon(h);
    uint32_t need = UNDO_REC_BYTES + undo_pad8(src_len + dst_len);
    h->building = true;
    h->too_large = true;                /* while room is made: the end is the records' */
    h->b_bytes = need;
    if (src_len == 0 || dst_len == 0 || src_len > UNDO_PATH_MAX || dst_len > UNDO_PATH_MAX ||
        !undo_room(h, need, 0, dropped))
        return;                         /* never recorded */
    h->too_large = false;
    h->b_off = h->used;
    struct undo_rec *r = (struct undo_rec *)(void *)(h->arena + h->b_off);
    r->bytes = need;
    r->action = (uint8_t)a;
    r->list = UNDO_L_UNDO;
    r->n = 0;
    r->src_len = (uint16_t)src_len;
    r->dst_len = (uint16_t)dst_len;
    r->pad = 0;
    undo_ident_copy(&r->src_id, src_id);
    undo_ident_copy(&r->dst_id, dst_id);
    uint8_t *p = (uint8_t *)(r + 1);
    for (uint32_t i = 0; i < src_len; i++)
        *p++ = (uint8_t)src[i];
    for (uint32_t i = 0; i < dst_len; i++)
        *p++ = (uint8_t)dst[i];
    for (uint32_t i = src_len + dst_len; i < undo_pad8(src_len + dst_len); i++)
        *p++ = 0;
}

bool undo_add(struct undo_hist *h, const char *before, uint32_t before_len, const char *after, uint32_t after_len,
              const struct undo_ident *id, struct undo_dropped *dropped)
{
    if (!h->building || before_len > UNDO_NAME_MAX || after_len > UNDO_NAME_MAX)
        return false;
    uint32_t need = UNDO_ITEM_BYTES + undo_pad8(before_len + after_len);
    h->b_items++;
    if (!h->too_large && !undo_room(h, need, 0, dropped))
        h->too_large = true;            /* larger than the arena: never recorded (Q2) */
    if (h->too_large) {
        h->b_bytes += need;
        return true;
    }
    struct undo_item *it = (struct undo_item *)(void *)(h->arena + h->b_off + h->b_bytes);
    undo_ident_copy(&it->id, id);
    it->before_len = (uint16_t)before_len;
    it->after_len = (uint16_t)after_len;
    it->state = UNDO_S_NONE;
    it->pad[0] = it->pad[1] = it->pad[2] = 0;
    uint8_t *p = (uint8_t *)(it + 1);
    for (uint32_t i = 0; i < before_len; i++)
        *p++ = (uint8_t)before[i];
    for (uint32_t i = 0; i < after_len; i++)
        *p++ = (uint8_t)after[i];
    for (uint32_t i = before_len + after_len; i < undo_pad8(before_len + after_len); i++)
        *p++ = 0;
    h->b_bytes += need;
    struct undo_rec *r = (struct undo_rec *)(void *)(h->arena + h->b_off);
    r->n++;
    r->bytes = h->b_bytes;
    return true;
}

uint32_t undo_count(const struct undo_hist *h, enum undo_list l)
{
    uint32_t c = 0;
    for (uint32_t j = 0; j < h->n; j++)
        c += undo_rec_at(h, (int32_t)j)->list == (uint8_t)l;
    return c;
}

int32_t undo_top(const struct undo_hist *h, enum undo_list l)
{
    for (uint32_t j = h->n; j > 0; j--)
        if (undo_rec_at(h, (int32_t)(j - 1u))->list == (uint8_t)l)
            return (int32_t)(j - 1u);
    return -1;
}

/* The oldest record of list l (its index), or -1. */
static int32_t undo_oldest(const struct undo_hist *h, enum undo_list l)
{
    for (uint32_t j = 0; j < h->n; j++)
        if (undo_rec_at(h, (int32_t)j)->list == (uint8_t)l)
            return (int32_t)j;
    return -1;
}

/* The undo list held to UNDO_UNDO_MAX records (the oldest dropped). */
static void undo_cap(struct undo_hist *h, struct undo_dropped *dr)
{
    while (undo_count(h, UNDO_L_UNDO) > UNDO_UNDO_MAX)
        undo_drop(h, (uint32_t)undo_oldest(h, UNDO_L_UNDO), dr);
}

enum undo_commit undo_commit(struct undo_hist *h, uint32_t *cleared, uint32_t *bytes, struct undo_dropped *dropped)
{
    *cleared = 0;
    *bytes = h->b_bytes;
    if (!h->building || h->b_items == 0) {
        undo_abandon(h);
        return UNDO_C_EMPTY;
    }
    /* A new action clears the redo list (the record being built moves down with it). */
    for (uint32_t j = h->n; j > 0; j--)
        if (undo_rec_at(h, (int32_t)(j - 1u))->list == UNDO_L_REDO) {
            undo_drop(h, j - 1u, 0);
            (*cleared)++;
        }
    if (h->too_large) {
        undo_abandon(h);
        return UNDO_C_TOO_LARGE;
    }
    if (h->n >= UNDO_SLOTS)
        undo_drop(h, 0, dropped);
    h->off[h->n++] = h->b_off;
    h->used = h->b_off + h->b_bytes;
    h->building = false;
    h->b_items = h->b_bytes = 0;
    undo_cap(h, dropped);
    return UNDO_C_RECORDED;
}

const char *undo_rec_src(const struct undo_rec *r)
{
    return (const char *)(r + 1);
}

const char *undo_rec_dst(const struct undo_rec *r)
{
    return (const char *)(r + 1) + r->src_len;
}

/* The first item's place in record r. */
static uint8_t *undo_items(const struct undo_rec *r)
{
    return (uint8_t *)(r + 1) + undo_pad8((uint32_t)r->src_len + r->dst_len);
}

static uint32_t undo_item_bytes(const struct undo_item *it)
{
    return UNDO_ITEM_BYTES + undo_pad8((uint32_t)it->before_len + it->after_len);
}

struct undo_item *undo_item_at(const struct undo_rec *r, uint32_t i)
{
    if (!r || i >= r->n)
        return 0;
    uint8_t *p = undo_items(r);
    for (uint32_t k = 0; k < i; k++)
        p += undo_item_bytes((const struct undo_item *)(const void *)p);
    return (struct undo_item *)(void *)p;
}

const char *undo_item_before(const struct undo_item *it)
{
    return (const char *)(it + 1);
}

const char *undo_item_after(const struct undo_item *it)
{
    return (const char *)(it + 1) + it->before_len;
}

void undo_unmark(struct undo_hist *h, int32_t k)
{
    struct undo_rec *r = undo_rec_at(h, k);
    for (uint32_t i = 0; r && i < r->n; i++)
        undo_item_at(r, i)->state = UNDO_S_NONE;
}

void undo_mark(struct undo_hist *h, int32_t k, uint32_t i, bool done, const struct undo_ident *id)
{
    struct undo_item *it = undo_item_at(undo_rec_at(h, k), i);
    if (!it)
        return;
    it->state = done ? UNDO_S_DONE : UNDO_S_SKIPPED;
    if (done && id)
        undo_ident_copy(&it->id, id);
}

void undo_finish(struct undo_hist *h, int32_t k, uint32_t *done, uint32_t *skipped, uint32_t *left, bool *kept,
                 struct undo_dropped *dropped)
{
    *done = *skipped = *left = 0;
    *kept = false;
    struct undo_rec *r = undo_rec_at(h, k);
    if (!r || h->building)
        return;
    uint32_t need = UNDO_REC_BYTES + undo_pad8((uint32_t)r->src_len + r->dst_len);
    for (uint32_t i = 0; i < r->n; i++) {
        const struct undo_item *it = undo_item_at(r, i);
        if (it->state == UNDO_S_DONE) {
            (*done)++;
            need += undo_item_bytes(it);
        } else if (it->state == UNDO_S_SKIPPED) {
            (*skipped)++;
        } else {
            (*left)++;
        }
    }
    enum undo_list to = r->list == UNDO_L_UNDO ? UNDO_L_REDO : UNDO_L_UNDO;
    /* The items done, as a new record on the other list (newest). */
    if (*done > 0) {
        bool room = true;
        if (h->n >= UNDO_SLOTS) {
            if (h->n < 2) {
                room = false;
            } else {
                undo_drop(h, k == 0 ? 1u : 0u, dropped);
                if (k > 0)
                    k--;
            }
        }
        if (room)
            room = undo_room(h, need, &k, dropped);
        if (room) {
            r = undo_rec_at(h, k);
            uint8_t *d = h->arena + h->used;
            struct undo_rec *nr = (struct undo_rec *)(void *)d;
            uint32_t head = UNDO_REC_BYTES + undo_pad8((uint32_t)r->src_len + r->dst_len);
            undo_bytes_move(d, (const uint8_t *)r, head);
            nr->list = (uint8_t)to;
            nr->n = 0;
            uint32_t at = head;
            for (uint32_t i = 0; i < r->n; i++) {
                const struct undo_item *it = undo_item_at(r, i);
                if (it->state != UNDO_S_DONE)
                    continue;
                uint32_t b = undo_item_bytes(it);
                undo_bytes_move(d + at, (const uint8_t *)it, b);
                ((struct undo_item *)(void *)(d + at))->state = UNDO_S_NONE;
                at += b;
                nr->n++;
            }
            nr->bytes = at;
            h->off[h->n++] = h->used;
            h->used += at;
            *kept = true;
        }
    }
    /* The record itself: the items not reached kept, in their order. */
    r = undo_rec_at(h, k);
    if (*left == 0) {
        undo_drop(h, (uint32_t)k, 0);
    } else {
        uint8_t *base = undo_items(r), *w = base, *p = base;
        uint32_t n = r->n, kept_n = 0;
        for (uint32_t i = 0; i < n; i++) {
            struct undo_item *it = (struct undo_item *)(void *)p;
            uint32_t b = undo_item_bytes(it);
            if (it->state == UNDO_S_NONE) {
                undo_bytes_move(w, p, b);
                w += b;
                kept_n++;
            }
            p += b;
        }
        r->n = (uint16_t)kept_n;
        undo_shrink(h, (uint32_t)k, (uint32_t)(w - (uint8_t *)r));
    }
    if (*kept && to == UNDO_L_UNDO)
        undo_cap(h, dropped);
}

enum undo_skip undo_check(enum undo_action a, bool redo, const struct undo_item *it,
                          const struct undo_ident *want_folder, const struct undo_seen *s)
{
    bool remake = redo && (a == UNDO_A_NEW_FOLDER || a == UNDO_A_NEW_FILE);
    bool from_trash = a == UNDO_A_TRASH && !redo;
    if (s->protected_item)
        return UNDO_SKIP_PROTECTED;
    if (remake) {
        if (s->folder.kind != 1 || !undo_same(&s->folder, want_folder))
            return UNDO_SKIP_FOLDER_GONE;
        return s->item.kind != 0 || s->taken ? UNDO_SKIP_TAKEN : UNDO_GO;
    }
    if (s->item.kind == 0)
        return from_trash ? UNDO_SKIP_NOT_IN_TRASH : UNDO_SKIP_GONE;
    if (!undo_same(&s->item, &it->id))
        return from_trash ? UNDO_SKIP_NOT_IN_TRASH : UNDO_SKIP_CHANGED;
    if (s->folder.kind != 1 || !undo_same(&s->folder, want_folder))
        return UNDO_SKIP_FOLDER_GONE;
    if (from_trash && !s->trash_info_ok)
        return UNDO_SKIP_NOT_IN_TRASH;
    if (!redo && a == UNDO_A_NEW_FOLDER && s->entries > 0)
        return UNDO_SKIP_NOT_EMPTY;
    if (!redo && a == UNDO_A_NEW_FILE && s->item.size > 0)
        return UNDO_SKIP_NOT_EMPTY;
    if (s->taken)
        return UNDO_SKIP_TAKEN;
    return UNDO_GO;
}

const char *undo_action_name(enum undo_action a)
{
    switch (a) {
    case UNDO_A_MOVE:
        return "Move";
    case UNDO_A_RENAME:
        return "Rename";
    case UNDO_A_NEW_FOLDER:
        return "New Folder";
    case UNDO_A_NEW_FILE:
        return "New File";
    case UNDO_A_TRASH:
        return "Move to Trash";
    case UNDO_A_PLACE:
        return "Move";                  /* 1.6a D1: "Undo Move", the owner's Q5 */
    default:
        return "";
    }
}

const char *undo_skip_text(enum undo_skip s)
{
    switch (s) {
    case UNDO_SKIP_CHANGED:
        return "changed or replaced since";
    case UNDO_SKIP_GONE:
        return "removed since";
    case UNDO_SKIP_TAKEN:
        return "its place is taken";
    case UNDO_SKIP_FOLDER_GONE:
        return "its folder is gone";
    case UNDO_SKIP_NOT_EMPTY:
        return "not empty";
    case UNDO_SKIP_NOT_IN_TRASH:
        return "no longer in the Trash";
    case UNDO_SKIP_PROTECTED:
        return "protected";
    case UNDO_SKIP_CHANGED_DURING:
        return "changed during the undo";
    default:
        return 0;
    }
}

/* ---- the texts ---- */

struct undo_out {
    char *out;
    uint32_t size, len;
    bool over;
};

static void undo_put(struct undo_out *o, const char *s, uint32_t n)
{
    for (uint32_t i = 0; i < n; i++) {
        if (o->len + 1u >= o->size) {
            o->over = true;
            break;
        }
        o->out[o->len++] = s[i];
    }
    if (o->size)
        o->out[o->len] = '\0';
}

static void undo_puts(struct undo_out *o, const char *s)
{
    uint32_t n = 0;
    while (s[n])
        n++;
    undo_put(o, s, n);
}

static void undo_putu(struct undo_out *o, uint32_t v)
{
    char d[10];
    uint32_t n = 0;
    do {
        d[n++] = (char)('0' + v % 10u);
        v /= 10u;
    } while (v && n < 10u);
    while (n)
        undo_put(o, &d[--n], 1);
}

uint32_t undo_row_label(enum undo_action a, bool redo, char *out, uint32_t size)
{
    struct undo_out o = { out, size, 0, false };
    if (size)
        out[0] = '\0';
    undo_puts(&o, redo ? "Redo " : "Undo ");
    undo_puts(&o, undo_action_name(a));
    return o.len;
}

#define UNDO_NAMES_HEAD "Left as they are (changed or removed since): "
#define UNDO_NAMES_BRIEF "Left as they are: "

/* The line with the first `shown` of the k names (the rest as "and N more"). */
static bool undo_names_try(const char *head, const char *const *names, const uint32_t *len, uint32_t k,
                           uint32_t shown, char *out, uint32_t size, uint32_t *n)
{
    struct undo_out o = { out, size, 0, false };
    if (size)
        out[0] = '\0';
    undo_puts(&o, head);
    if (shown == 0) {
        undo_putu(&o, k);
        undo_puts(&o, k == 1 ? " item." : " items.");
    }
    for (uint32_t i = 0; i < shown; i++) {
        if (i > 0)
            undo_puts(&o, shown == k && i + 1u == shown ? " and " : ", ");
        undo_put(&o, "'", 1);
        undo_put(&o, names[i], len[i]);
        undo_put(&o, "'", 1);
    }
    if (shown > 0 && shown < k) {
        undo_puts(&o, " and ");
        undo_putu(&o, k - shown);
        undo_puts(&o, " more");
    }
    if (shown > 0)
        undo_put(&o, ".", 1);
    *n = o.len;
    return !o.over;
}

uint32_t undo_names_line(const char *const *names, const uint32_t *len, uint32_t given, uint32_t k, char *out,
                         uint32_t size)
{
    uint32_t n = 0;
    for (uint32_t shown = given < k ? given : k; shown > 0; shown--)
        if (undo_names_try(UNDO_NAMES_HEAD, names, len, k, shown, out, size, &n))
            return n;
    undo_names_try(UNDO_NAMES_HEAD, names, len, k, 0, out, size, &n);
    return n;
}

bool undo_names_brief(const char *const *names, const uint32_t *len, uint32_t k, uint32_t shown, char *out,
                      uint32_t size)
{
    uint32_t n = 0;
    return undo_names_try(UNDO_NAMES_BRIEF, names, len, k, shown < k ? shown : k, out, size, &n);
}
