/*
 * The interface font (1.6a R2); see ui_font_aa.h.
 */
#include "kernel/display/ui_font_aa.h"
#include "kernel/display/ui_fx.h"
#include "kernel/display/ui_trace.h"

/* Self-contained (the toolkit's host tools and suites link no kernel
 * file): FNV-1a 32 as kernel/bootmod.c's bootmod_fnv1a computes it, and a
 * small formatter for uifont_reason. */
static uint32_t ufa_fnv1a(const uint8_t *data, uint32_t length)
{
    uint32_t h = 0x811C9DC5u;
    for (uint32_t i = 0; i < length; i++) {
        h ^= data[i];
        h *= 0x01000193u;
    }
    return h;
}

/* Text appended to out[0..size) at *at, always NUL-terminated (size > 0). */
static void ufa_cat(char *out, uint32_t size, uint32_t *at, const char *s)
{
    while (*s && *at + 1 < size)
        out[(*at)++] = *s++;
    out[*at] = '\0';
}

static void ufa_dec(char *out, uint32_t size, uint32_t *at, uint32_t v)
{
    char d[11];
    uint32_t n = 0;
    do {
        d[n++] = (char)('0' + v % 10);
        v /= 10;
    } while (v);
    char s[11];
    for (uint32_t i = 0; i < n; i++)
        s[i] = d[n - 1 - i];
    s[n] = '\0';
    ufa_cat(out, size, at, s);
}

static void ufa_hex(char *out, uint32_t size, uint32_t *at, uint32_t v)
{
    char s[11] = "0x";
    for (int i = 0; i < 8; i++)
        s[2 + i] = "0123456789abcdef"[(v >> (28 - 4 * i)) & 15u];
    s[10] = '\0';
    ufa_cat(out, size, at, s);
}

static uint32_t ufa_u16(const uint8_t *p)
{
    return (uint32_t)p[0] | (uint32_t)p[1] << 8;
}

static uint32_t ufa_u32(const uint8_t *p)
{
    return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24;
}

static int32_t ufa_i16(const uint8_t *p)
{
    return (int32_t)(int16_t)(uint16_t)ufa_u16(p);
}

static int32_t ufa_i8(const uint8_t *p)
{
    return (int32_t)(int8_t)p[0];
}

bool uifont_claim(const char *name)
{
    static const char want[] = UIFONT_MODULE_NAME;
    if (!name)
        return false;
    for (uint32_t i = 0; i < sizeof(want); i++)     /* the NUL included: no prefix match */
        if (name[i] != want[i])
            return false;
    return true;
}

static uint64_t ufa_mod_phys UIFONT_DATA;
static uint32_t ufa_mod_size UIFONT_DATA;
static bool ufa_mod_have UIFONT_DATA;

bool uifont_module_record(uint64_t phys, uint32_t size)
{
    if (ufa_mod_have)
        return false;
    ufa_mod_phys = phys;
    ufa_mod_size = size;
    ufa_mod_have = true;
    return true;
}

bool uifont_module(uint64_t *phys, uint32_t *size)
{
    if (!ufa_mod_have)
        return false;
    *phys = ufa_mod_phys;
    *size = ufa_mod_size;
    return true;
}

/* [off, off + len) inside [UIFONT_HEADER_SIZE, total), in 64-bit sums. */
static bool ufa_inside(uint64_t off, uint64_t len, uint64_t total)
{
    return off >= UIFONT_HEADER_SIZE && off <= total && len <= total - off;
}

static enum uifont_status ufa_fail(struct uifont_check *out, enum uifont_status st, const char *table)
{
    out->status = st;
    out->table = table;
    return st;
}

static const uint16_t ufa_scales[4] = { 100, 125, 150, 200 };

/* Every pair of kern table k: inside, sorted strictly, glyphs below limit
 * (0: only the bounds and the order). */
static bool ufa_kern_ok(const uint8_t *m, uint32_t total, uint32_t k, uint32_t limit)
{
    const uint8_t *d = m + ufa_u32(m + 40) + (uint64_t)k * UIFONT_KDIR_SIZE;
    uint32_t off = ufa_u32(d), pairs = ufa_u32(d + 4);
    if (!ufa_inside(off, (uint64_t)pairs * UIFONT_PAIR_SIZE, total))
        return false;
    uint32_t prev = 0;
    for (uint32_t i = 0; i < pairs; i++) {
        const uint8_t *p = m + off + (uint64_t)i * UIFONT_PAIR_SIZE;
        uint32_t key = (uint32_t)p[0] << 8 | p[1];
        if (i > 0 && key <= prev)
            return false;
        if (limit && (p[0] >= limit || p[1] >= limit))
            return false;
        prev = key;
    }
    return true;
}

enum uifont_status uifont_check(const uint8_t *m, uint32_t size, struct uifont_check *out)
{
    /* Field by field (no struct copy the compiler could turn into a call). */
    out->status = UIFONT_OK;
    out->size = size;
    out->want = 0;
    out->major = 0;
    out->minor = 0;
    out->expected = 0;
    out->actual = 0;
    out->table = 0;
    out->faces = 0;
    if (!m)
        return ufa_fail(out, UIFONT_NO_MODULE, 0);
    if (size < 8) {
        out->want = UIFONT_HEADER_SIZE;
        return ufa_fail(out, UIFONT_TRUNCATED, 0);
    }
    for (uint32_t i = 0; i < 8; i++)
        if (m[i] != (uint8_t)UIFONT_MAGIC[i])
            return ufa_fail(out, UIFONT_BAD_MAGIC, 0);
    if (size < UIFONT_HEADER_SIZE) {
        out->want = UIFONT_HEADER_SIZE;
        return ufa_fail(out, UIFONT_TRUNCATED, 0);
    }
    out->major = ufa_u16(m + 8);
    out->minor = ufa_u16(m + 10);
    if (out->major != UIFONT_MAJOR)
        return ufa_fail(out, UIFONT_BAD_VERSION, 0);
    if (ufa_u32(m + 12) != UIFONT_HEADER_SIZE)
        return ufa_fail(out, UIFONT_BAD_HEADER, "header size");
    uint32_t total = ufa_u32(m + 16);
    if (total != size) {
        out->want = total;
        return ufa_fail(out, UIFONT_TRUNCATED, 0);
    }
    out->expected = ufa_u32(m + 20);
    out->actual = ufa_fnv1a(m + UIFONT_HEADER_SIZE, total - UIFONT_HEADER_SIZE);
    if (out->actual != out->expected)
        return ufa_fail(out, UIFONT_BAD_CHECKSUM, 0);

    uint32_t faces = ufa_u16(m + 24), kcount = ufa_u16(m + 44);
    if (faces < 1 || faces > UIFONT_MAX_FACES)
        return ufa_fail(out, UIFONT_BAD_HEADER, "face count");
    if (ufa_u16(m + 26) != 4)
        return ufa_fail(out, UIFONT_BAD_HEADER, "scale count");
    for (uint32_t i = 0; i < 4; i++)
        if (ufa_u16(m + 28 + 2 * i) != ufa_scales[i])
            return ufa_fail(out, UIFONT_BAD_HEADER, "scales");
    if (kcount > UIFONT_MAX_KERN || ufa_u16(m + 46) != 0)
        return ufa_fail(out, UIFONT_BAD_HEADER, "kern table count");
    for (uint32_t i = 56; i < UIFONT_HEADER_SIZE; i++)
        if (m[i])
            return ufa_fail(out, UIFONT_BAD_HEADER, "reserved bytes");

    uint32_t foff = ufa_u32(m + 36), goff = ufa_u32(m + 48), gsize = ufa_u32(m + 52);
    if ((foff & 3u) || !ufa_inside(foff, (uint64_t)faces * UIFONT_FACE_SIZE, total))
        return ufa_fail(out, UIFONT_BAD_TABLE, "face table");
    if (!ufa_inside(goff, gsize, total))
        return ufa_fail(out, UIFONT_BAD_TABLE, "glyph data");
    if (kcount > 0) {
        uint32_t koff = ufa_u32(m + 40);
        if ((koff & 3u) || !ufa_inside(koff, (uint64_t)kcount * UIFONT_KDIR_SIZE, total))
            return ufa_fail(out, UIFONT_BAD_TABLE, "kern directory");
        for (uint32_t k = 0; k < kcount; k++)
            if (!ufa_kern_ok(m, total, k, 0))
                return ufa_fail(out, UIFONT_BAD_TABLE, "kern table");
    }

    for (uint32_t i = 0; i < faces; i++) {
        const uint8_t *r = m + foff + (uint64_t)i * UIFONT_FACE_SIZE;
        uint32_t px = ufa_u16(r), weight = ufa_u16(r + 2), scale = ufa_u16(r + 4), count = ufa_u16(r + 6);
        int32_t asc = ufa_i16(r + 8), desc = ufa_i16(r + 10);
        uint32_t lh = ufa_u16(r + 12), base = ufa_u16(r + 14), kt = ufa_u16(r + 18), em64 = ufa_u32(r + 20);
        bool scale_ok = false;
        for (uint32_t k = 0; k < 4; k++)
            scale_ok = scale_ok || scale == ufa_scales[k];
        if (px < 1 || px > 255 || weight < 100 || weight > 900 || !scale_ok || count < 1 ||
            count > UIFONT_MAX_GLYPHS || asc < 0 || asc > (int32_t)UIFONT_MAX_DIM || desc > 0 ||
            desc < -(int32_t)UIFONT_MAX_DIM || lh < 1 || lh > UIFONT_MAX_DIM || base > lh || em64 < 1 ||
            em64 > 65535u || (kt != UIFONT_NO_KERN && kt >= kcount))
            return ufa_fail(out, UIFONT_BAD_TABLE, "face record");
        for (uint32_t j = 0; j < i; j++) {
            const uint8_t *q = m + foff + (uint64_t)j * UIFONT_FACE_SIZE;
            if (ufa_u16(q) == px && ufa_u16(q + 2) == weight && ufa_u16(q + 4) == scale)
                return ufa_fail(out, UIFONT_BAD_TABLE, "face record");
        }
        uint32_t moff = ufa_u32(r + 24), groff = ufa_u32(r + 28);
        if (!ufa_inside(moff, 256, total))
            return ufa_fail(out, UIFONT_BAD_TABLE, "byte map");
        for (uint32_t b = 0; b < 256; b++)
            if (m[moff + b] >= count)
                return ufa_fail(out, UIFONT_BAD_TABLE, "byte map");
        if (!ufa_inside(groff, (uint64_t)count * UIFONT_GLYPH_SIZE, total))
            return ufa_fail(out, UIFONT_BAD_TABLE, "glyph records");
        for (uint32_t g = 0; g < count; g++) {
            const uint8_t *gr = m + groff + (uint64_t)g * UIFONT_GLYPH_SIZE;
            uint32_t w = gr[2], h = gr[3];
            uint64_t need = (uint64_t)((w + 1) / 2) * h;
            uint32_t boff = ufa_u32(gr + 8);
            if (w > UIFONT_MAX_DIM || h > UIFONT_MAX_DIM || ufa_u16(gr + 6) != 0 || boff > gsize ||
                need > (uint64_t)gsize - boff)
                return ufa_fail(out, UIFONT_BAD_TABLE, "glyph bitmap");
        }
        if (kt != UIFONT_NO_KERN && !ufa_kern_ok(m, total, kt, count))
            return ufa_fail(out, UIFONT_BAD_TABLE, "kern table");
    }
    out->faces = faces;
    return UIFONT_OK;
}

bool uifont_find(const uint8_t *m, uint32_t size, uint32_t px, uint32_t weight, uint32_t scale,
                 struct uifont_face *out)
{
    (void)size;
    uint32_t faces = ufa_u16(m + 24), foff = ufa_u32(m + 36), goff = ufa_u32(m + 48);
    for (uint32_t i = 0; i < faces; i++) {
        const uint8_t *r = m + foff + (uint64_t)i * UIFONT_FACE_SIZE;
        if (ufa_u16(r) != px || ufa_u16(r + 2) != weight || ufa_u16(r + 4) != scale)
            continue;
        uint32_t kt = ufa_u16(r + 18);
        out->glyphs = m + ufa_u32(r + 28);
        out->map = m + ufa_u32(r + 24);
        out->data = m + goff;
        out->kern = 0;
        out->kern_pairs = 0;
        if (kt != UIFONT_NO_KERN) {
            const uint8_t *d = m + ufa_u32(m + 40) + (uint64_t)kt * UIFONT_KDIR_SIZE;
            out->kern = m + ufa_u32(d);
            out->kern_pairs = ufa_u32(d + 4);
        }
        out->glyph_count = ufa_u16(r + 6);
        out->em64 = ufa_u32(r + 20);
        out->baseline = (int32_t)ufa_u16(r + 14);
        out->line_height = (int32_t)ufa_u16(r + 12);
        out->tracking = ufa_i16(r + 16);
        out->size = px;
        out->weight = weight;
        out->scale = scale;
        return true;
    }
    return false;
}

void uifont_reason(const struct uifont_check *c, char *out, uint32_t size)
{
    uint32_t at = 0;
    if (!size)
        return;
    out[0] = '\0';
    const char *table = c->table ? c->table : "a table";
    switch (c->status) {
    case UIFONT_OK:
        ufa_cat(out, size, &at, "accepted");
        break;
    case UIFONT_NO_MODULE:
        ufa_cat(out, size, &at, "no module " UIFONT_MODULE_NAME);
        break;
    case UIFONT_BAD_MAGIC:
        ufa_cat(out, size, &at, "bad magic");
        break;
    case UIFONT_BAD_VERSION:
        ufa_cat(out, size, &at, "version ");
        ufa_dec(out, size, &at, c->major);
        ufa_cat(out, size, &at, ".");
        ufa_dec(out, size, &at, c->minor);
        ufa_cat(out, size, &at, " not supported");
        break;
    case UIFONT_TRUNCATED:
        ufa_cat(out, size, &at, c->size < c->want ? "truncated: " : "wrong size: ");
        ufa_dec(out, size, &at, c->size);
        ufa_cat(out, size, &at, " bytes, the header says ");
        ufa_dec(out, size, &at, c->want);
        break;
    case UIFONT_BAD_HEADER:
        ufa_cat(out, size, &at, "bad header (");
        ufa_cat(out, size, &at, table);
        ufa_cat(out, size, &at, ")");
        break;
    case UIFONT_BAD_CHECKSUM:
        ufa_cat(out, size, &at, "checksum ");
        ufa_hex(out, size, &at, c->actual);
        ufa_cat(out, size, &at, ", expected ");
        ufa_hex(out, size, &at, c->expected);
        break;
    case UIFONT_BAD_TABLE:
        ufa_cat(out, size, &at, table);
        ufa_cat(out, size, &at, " out of bounds");
        break;
    case UIFONT_NO_FACE:
        ufa_cat(out, size, &at, "no faces for scale ");
        ufa_dec(out, size, &at, c->want);
        ufa_cat(out, size, &at, " %");
        break;
    }
}

/* The kerning of the pair (a, b) in 1/64 px (0 if the face has none). */
static int64_t ufa_kern(const struct uifont_face *f, uint32_t a, uint32_t b)
{
    if (!f->kern)
        return 0;
    uint32_t key = a << 8 | b, lo = 0, hi = f->kern_pairs;
    while (lo < hi) {
        uint32_t mid = lo + (hi - lo) / 2;
        const uint8_t *p = f->kern + (uint64_t)mid * UIFONT_PAIR_SIZE;
        uint32_t k = (uint32_t)p[0] << 8 | p[1];
        if (k == key) {
            int64_t v = (int64_t)ufa_i16(p + 2) * f->em64;
            return v >= 0 ? (v + UIFONT_UNITS_PER_EM / 2) / UIFONT_UNITS_PER_EM
                          : -((-v + UIFONT_UNITS_PER_EM / 2) / UIFONT_UNITS_PER_EM);
        }
        if (k < key)
            lo = mid + 1;
        else
            hi = mid;
    }
    return 0;
}

int64_t uifont_advance(const struct uifont_face *f, uint8_t byte, int32_t next)
{
    uint32_t g = f->map[byte];
    int64_t step = (int64_t)ufa_u16(f->glyphs + (uint64_t)g * UIFONT_GLYPH_SIZE) + f->tracking;
    if (next >= 0)
        step += ufa_kern(f, g, f->map[(uint8_t)next]);
    return step < 0 ? 0 : step;     /* a crafted tracking or kerning never moves the pen back (Inter's least step: 104) */
}

int64_t uifont_pen(const struct uifont_face *f, const char *text, uint32_t n)
{
    int64_t pen = 0;
    for (uint32_t i = 0; i < n; i++)
        pen += uifont_advance(f, (uint8_t)text[i], i + 1 < n ? (int32_t)(uint8_t)text[i + 1] : -1);
    return pen;
}

void uifont_as_font(const struct uifont_face *face, const struct font *mono, struct uifont_font *out)
{
    out->mono = mono;
    int64_t w = (uifont_advance(face, '0', -1) + 32) >> 6;
    out->f.width = (uint8_t)(w < 1 ? 1 : w > 255 ? 255 : w);
    out->f.height = (uint8_t)face->line_height;
    out->f.row_bytes = 0;
    out->f.bits = 0;
    out->face = face;
}

/* A row's pixels (ui_fx.c's rule): a 4-byte pixel one 32-bit word, the
 * fourth byte written 0; a 3-byte pixel three bytes. */
typedef uint32_t ufa_word __attribute__((may_alias, aligned(1)));

static inline uint32_t ufa_ld(const uint8_t *p, uint32_t bpp)
{
    if (bpp == 4)
        return *(const ufa_word *)(const void *)p & 0x00FFFFFFu;
    return (uint32_t)p[2] << 16 | (uint32_t)p[1] << 8 | p[0];
}

static inline void ufa_st(uint8_t *p, uint32_t bpp, uint32_t rgb)
{
    if (bpp == 4) {
        *(ufa_word *)(void *)p = rgb & 0x00FFFFFFu;
        return;
    }
    p[0] = (uint8_t)rgb;
    p[1] = (uint8_t)(rgb >> 8);
    p[2] = (uint8_t)(rgb >> 16);
}

/* One glyph's pixels: with a 0, only traced (the colour under each inked
 * pixel before the text is drawn: ui_trace.h's UI_TRACE_TEXT); with a 256,
 * mixed; 1.6a R3: with 0 < a < 256, mixed by the coverage times a / 256
 * (uifont_draw_alpha). */
static void ufa_glyph(struct surface *s, struct rect k, const struct uifont_face *f, const uint8_t *gr,
                      int64_t gx, int64_t gy, uint32_t rgb, int64_t a)
{
    bool paint = a > 0;
    uint32_t w = gr[2], h = gr[3], stride = (w + 1) / 2, bpp = s->bytes_per_pixel;
    const uint8_t *bits = f->data + ufa_u32(gr + 8);
    int64_t c0 = (int64_t)k.x - gx, c1 = (int64_t)k.x + k.w - gx;
    if (c0 < 0)
        c0 = 0;
    if (c1 > (int64_t)w)
        c1 = w;
    if (c0 >= c1)
        return;
    for (uint32_t r = 0; r < h; r++) {
        int64_t py = gy + r;
        if (py < k.y || py >= (int64_t)k.y + k.h)
            continue;
        uint8_t *row = s->pixels + (uint64_t)py * s->pitch;     /* gx may be negative: added per pixel */
        const uint8_t *src = bits + (uint64_t)r * stride;
        for (int64_t c = c0; c < c1; c++) {
            uint32_t q = (src[c >> 1] >> ((c & 1) ? 0 : 4)) & 15u;
            if (!q)
                continue;
            uint8_t *p = row + (uint64_t)(gx + c) * bpp;     /* gx + c >= k.x >= 0 by c0 */
            if (!paint) {
                UI_TRACE_PAIR(UI_TRACE_TEXT, rgb, ufa_ld(p, bpp));
                continue;
            }
            int64_t cov = q == 15 ? 256 : (int64_t)((q * 256 + 7) / 15);
            if (a < 256)
                cov = (cov * a + 128) >> 8;
            ufa_st(p, bpp, cov >= 256 ? rgb : ui_mix(ufa_ld(p, bpp), rgb, cov));
        }
    }
}

static void ufa_run(struct surface *s, struct rect k, const struct uifont_face *f, int32_t x, int32_t y,
                    const char *text, uint32_t n, uint32_t rgb, int64_t paint)
{
    int64_t pen = 0;
    for (uint32_t i = 0; i < n; i++) {
        uint32_t g = f->map[(uint8_t)text[i]];
        const uint8_t *gr = f->glyphs + (uint64_t)g * UIFONT_GLYPH_SIZE;
        if (gr[2] && gr[3])
            ufa_glyph(s, k, f, gr, (int64_t)x + ((pen + 32) >> 6) + ufa_i8(gr + 4),
                      (int64_t)y + f->baseline + ufa_i8(gr + 5), rgb, paint);
        pen += uifont_advance(f, (uint8_t)text[i], i + 1 < n ? (int32_t)(uint8_t)text[i + 1] : -1);
    }
}

/* The clip inside the surface; false if nothing of it is. */
static bool ufa_clip(const struct surface *s, struct rect clip, struct rect *k)
{
    int64_t x0 = clip.x < 0 ? 0 : clip.x, y0 = clip.y < 0 ? 0 : clip.y;
    int64_t x1 = (int64_t)clip.x + clip.w, y1 = (int64_t)clip.y + clip.h;
    if (x1 > (int64_t)s->width)
        x1 = s->width;
    if (y1 > (int64_t)s->height)
        y1 = s->height;
    if (x0 >= x1 || y0 >= y1)
        return false;
    *k = (struct rect){ (int32_t)x0, (int32_t)y0, (int32_t)(x1 - x0), (int32_t)(y1 - y0) };
    return true;
}

void uifont_draw_alpha(struct surface *s, struct rect clip, const struct uifont_face *f, int32_t x, int32_t y,
                       const char *text, uint32_t n, uint32_t rgb, int64_t a)
{
    struct rect k;
    if (a <= 0 || !ufa_clip(s, clip, &k))
        return;
    ufa_run(s, k, f, x, y, text, n, rgb, a > 256 ? 256 : a);     /* never traced (ui_font_aa.h) */
}

void uifont_draw(struct surface *s, struct rect clip, const struct uifont_face *f, int32_t x, int32_t y,
                 const char *text, uint32_t n, uint32_t rgb)
{
    /* The clip inside the surface (nothing outside it is read or written). */
    int64_t x0 = clip.x < 0 ? 0 : clip.x, y0 = clip.y < 0 ? 0 : clip.y;
    int64_t x1 = (int64_t)clip.x + clip.w, y1 = (int64_t)clip.y + clip.h;
    if (x1 > (int64_t)s->width)
        x1 = s->width;
    if (y1 > (int64_t)s->height)
        y1 = s->height;
    if (x0 >= x1 || y0 >= y1)
        return;
    struct rect k = { (int32_t)x0, (int32_t)y0, (int32_t)(x1 - x0), (int32_t)(y1 - y0) };
#ifdef UI_TRACE
    ufa_run(s, k, f, x, y, text, n, rgb, 0);
#endif
    ufa_run(s, k, f, x, y, text, n, rgb, 256);
}
