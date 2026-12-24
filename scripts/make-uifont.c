/*
 * make-uifont: builds the interface font module "madire-ui.font" (1.6a R2;
 * the format is kernel/display/ui_font_aa.h's) from the pinned Inter TTFs
 * in third_party/inter/. Madire's own host tool; stb_truetype (MIT
 * alternative, third_party/stb_truetype/) rasterises the outlines here and
 * is never part of the kernel.
 *
 *   make-uifont <inter folder> <output file>
 *
 * It refuses to run unless every TTF it reads has the SHA-256 that
 * <inter folder>/SHA256SUMS pins. Everything but the rasteriser's own
 * arithmetic is integer: advances, kerning, metrics and tracking come from
 * the font units with em64 = size x scale x 16 / 25 (the size in 1/64 px),
 * and the rasteriser's scale em64 / 131072 is exact in a float. The output
 * has no timestamps and a fixed order; the Makefile checks its SHA-256
 * against third_party/inter/madire-ui.font.sha256 on every build.
 *
 * Coverage c (0-255) becomes 4 bits through the fixed curve x1.35 (the
 * owner's decision Q2): q = min(15, (c x 2025 + 12750) / 25500), that is
 * c x 15 x 1.35 / 255 rounded half up.
 */
#define STB_TRUETYPE_IMPLEMENTATION
#define STBTT_STATIC
#include "stb_truetype.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define UPM          2048
#define MAX_GLYPHS   256
#define MAX_DIM      128
#define FACES        7
#define SCALES       4
#define KERNS        4

static const int mu_scales[SCALES] = { 100, 125, 150, 200 };

/* The TTFs, one per weight. */
enum { MU_LIGHT, MU_REGULAR, MU_MEDIUM, MU_SEMIBOLD, MU_FILES };
static const char *const mu_file[MU_FILES] = { "Inter-Light.ttf", "Inter-Regular.ttf", "Inter-Medium.ttf",
                                               "Inter-SemiBold.ttf" };
static const int mu_weight[MU_FILES] = { 300, 400, 500, 600 };

/* The glyph sets: full (the box, ASCII 0x20-0x7E, CP437 0x80-0xFF where
 * Inter has the character) and clock (the box, space, digits, ':'). */
enum { MU_FULL, MU_CLOCK };

/* The faces (size px at 100 %, TTF, glyph set, kern table). Tracking is
 * +0.4 dp for 11/600 (the design guide's section headings), 0 otherwise. */
static const struct {
    int px, file, set, kern;
} mu_face[FACES] = {
    { 11, MU_SEMIBOLD, MU_FULL, 0 }, { 12, MU_REGULAR, MU_FULL, 1 }, { 12, MU_MEDIUM, MU_FULL, 2 },
    { 13, MU_REGULAR, MU_FULL, 1 },  { 13, MU_MEDIUM, MU_FULL, 2 },  { 13, MU_SEMIBOLD, MU_FULL, 0 },
    { 44, MU_LIGHT, MU_CLOCK, 3 },
};
/* The kern tables: (TTF, glyph set). */
static const struct {
    int file, set;
} mu_kern[KERNS] = { { MU_SEMIBOLD, MU_FULL }, { MU_REGULAR, MU_FULL }, { MU_MEDIUM, MU_FULL }, { MU_LIGHT, MU_CLOCK } };

/* CP437's 0x80-0xFF as Unicode code points. */
static const int mu_cp437[128] = {
    0x00C7, 0x00FC, 0x00E9, 0x00E2, 0x00E4, 0x00E0, 0x00E5, 0x00E7, 0x00EA, 0x00EB, 0x00E8, 0x00EF, 0x00EE,
    0x00EC, 0x00C4, 0x00C5, 0x00C9, 0x00E6, 0x00C6, 0x00F4, 0x00F6, 0x00F2, 0x00FB, 0x00F9, 0x00FF, 0x00D6,
    0x00DC, 0x00A2, 0x00A3, 0x00A5, 0x20A7, 0x0192, 0x00E1, 0x00ED, 0x00F3, 0x00FA, 0x00F1, 0x00D1, 0x00AA,
    0x00BA, 0x00BF, 0x2310, 0x00AC, 0x00BD, 0x00BC, 0x00A1, 0x00AB, 0x00BB, 0x2591, 0x2592, 0x2593, 0x2502,
    0x2524, 0x2561, 0x2562, 0x2556, 0x2555, 0x2563, 0x2551, 0x2557, 0x255D, 0x255C, 0x255B, 0x2510, 0x2514,
    0x2534, 0x252C, 0x251C, 0x2500, 0x253C, 0x255E, 0x255F, 0x255A, 0x2554, 0x2569, 0x2566, 0x2560, 0x2550,
    0x256C, 0x2567, 0x2568, 0x2564, 0x2565, 0x2559, 0x2558, 0x2552, 0x2553, 0x256B, 0x256A, 0x2518, 0x250C,
    0x2588, 0x2584, 0x258C, 0x2590, 0x2580, 0x03B1, 0x00DF, 0x0393, 0x03C0, 0x03A3, 0x03C3, 0x00B5, 0x03C4,
    0x03A6, 0x0398, 0x03A9, 0x03B4, 0x221E, 0x03C6, 0x03B5, 0x2229, 0x2261, 0x00B1, 0x2265, 0x2264, 0x2320,
    0x2321, 0x00F7, 0x2248, 0x00B0, 0x2219, 0x00B7, 0x221A, 0x207F, 0x00B2, 0x25A0, 0x00A0,
};

static void mu_die(const char *what, const char *detail)
{
    fprintf(stderr, "make-uifont: %s%s%s\n", what, detail ? ": " : "", detail ? detail : "");
    exit(1);
}

/* ---- SHA-256 (FIPS 180-4), for the input pins ---- */

static const uint32_t mu_k256[64] = {
    0x428a2f98, 0x71374491, 0xb5c0fbcf, 0xe9b5dba5, 0x3956c25b, 0x59f111f1, 0x923f82a4, 0xab1c5ed5,
    0xd807aa98, 0x12835b01, 0x243185be, 0x550c7dc3, 0x72be5d74, 0x80deb1fe, 0x9bdc06a7, 0xc19bf174,
    0xe49b69c1, 0xefbe4786, 0x0fc19dc6, 0x240ca1cc, 0x2de92c6f, 0x4a7484aa, 0x5cb0a9dc, 0x76f988da,
    0x983e5152, 0xa831c66d, 0xb00327c8, 0xbf597fc7, 0xc6e00bf3, 0xd5a79147, 0x06ca6351, 0x14292967,
    0x27b70a85, 0x2e1b2138, 0x4d2c6dfc, 0x53380d13, 0x650a7354, 0x766a0abb, 0x81c2c92e, 0x92722c85,
    0xa2bfe8a1, 0xa81a664b, 0xc24b8b70, 0xc76c51a3, 0xd192e819, 0xd6990624, 0xf40e3585, 0x106aa070,
    0x19a4c116, 0x1e376c08, 0x2748774c, 0x34b0bcb5, 0x391c0cb3, 0x4ed8aa4a, 0x5b9cca4f, 0x682e6ff3,
    0x748f82ee, 0x78a5636f, 0x84c87814, 0x8cc70208, 0x90befffa, 0xa4506ceb, 0xbef9a3f7, 0xc67178f2,
};

static uint32_t mu_ror(uint32_t x, int n)
{
    return x >> n | x << (32 - n);
}

static void mu_sha_block(uint32_t h[8], const uint8_t *p)
{
    uint32_t w[64], a[8];
    for (int i = 0; i < 16; i++)
        w[i] = (uint32_t)p[4 * i] << 24 | (uint32_t)p[4 * i + 1] << 16 | (uint32_t)p[4 * i + 2] << 8 | p[4 * i + 3];
    for (int i = 16; i < 64; i++) {
        uint32_t s0 = mu_ror(w[i - 15], 7) ^ mu_ror(w[i - 15], 18) ^ (w[i - 15] >> 3);
        uint32_t s1 = mu_ror(w[i - 2], 17) ^ mu_ror(w[i - 2], 19) ^ (w[i - 2] >> 10);
        w[i] = w[i - 16] + s0 + w[i - 7] + s1;
    }
    memcpy(a, h, sizeof(a));
    for (int i = 0; i < 64; i++) {
        uint32_t s1 = mu_ror(a[4], 6) ^ mu_ror(a[4], 11) ^ mu_ror(a[4], 25);
        uint32_t ch = (a[4] & a[5]) ^ (~a[4] & a[6]);
        uint32_t t1 = a[7] + s1 + ch + mu_k256[i] + w[i];
        uint32_t s0 = mu_ror(a[0], 2) ^ mu_ror(a[0], 13) ^ mu_ror(a[0], 22);
        uint32_t maj = (a[0] & a[1]) ^ (a[0] & a[2]) ^ (a[1] & a[2]);
        uint32_t t2 = s0 + maj;
        memmove(a + 1, a, 7 * sizeof(a[0]));
        a[4] += t1;
        a[0] = t1 + t2;
    }
    for (int i = 0; i < 8; i++)
        h[i] += a[i];
}

/* The SHA-256 of data as 64 lower-case hex digits and a NUL. */
static void mu_sha256(const uint8_t *data, size_t n, char hex[65])
{
    uint32_t h[8] = { 0x6a09e667, 0xbb67ae85, 0x3c6ef372, 0xa54ff53a, 0x510e527f, 0x9b05688c, 0x1f83d9ab, 0x5be0cd19 };
    uint8_t tail[128] = { 0 };
    size_t full = n / 64 * 64, rest = n - full;
    for (size_t i = 0; i < full; i += 64)
        mu_sha_block(h, data + i);
    memcpy(tail, data + full, rest);
    tail[rest] = 0x80;
    size_t blocks = rest + 9 > 64 ? 2 : 1;
    uint64_t bits = (uint64_t)n * 8;
    for (int i = 0; i < 8; i++)
        tail[blocks * 64 - 1 - i] = (uint8_t)(bits >> (8 * i));
    for (size_t b = 0; b < blocks; b++)
        mu_sha_block(h, tail + 64 * b);
    for (int i = 0; i < 8; i++)
        snprintf(hex + 8 * i, 9, "%08x", h[i]);
}

/* ---- inputs ---- */

static uint8_t *mu_read(const char *path, size_t *n)
{
    FILE *f = fopen(path, "rb");
    if (!f)
        mu_die("cannot open", path);
    if (fseek(f, 0, SEEK_END) != 0)
        mu_die("cannot read", path);
    long len = ftell(f);
    if (len < 0 || fseek(f, 0, SEEK_SET) != 0)
        mu_die("cannot read", path);
    uint8_t *b = malloc((size_t)len + 1);
    if (!b || fread(b, 1, (size_t)len, f) != (size_t)len)
        mu_die("cannot read", path);
    fclose(f);
    b[len] = 0;
    *n = (size_t)len;
    return b;
}

/* The pinned SHA-256 of name in the SHA256SUMS text (lines "<hex>  <name>"). */
static int mu_pinned(const char *sums, const char *name, char hex[65])
{
    size_t nl = strlen(name);
    for (const char *line = sums; *line;) {
        const char *end = strchr(line, '\n');
        size_t len = end ? (size_t)(end - line) : strlen(line);
        if (len == 66 + nl && line[64] == ' ' && line[65] == ' ' && memcmp(line + 66, name, nl) == 0) {
            memcpy(hex, line, 64);
            hex[64] = 0;
            return 1;
        }
        line += len + (end ? 1 : 0);
    }
    return 0;
}

/* ---- integer metrics ---- */

/* round(num / den), halves away from zero (den > 0). */
static int64_t mu_round(int64_t num, int64_t den)
{
    return num >= 0 ? (num + den / 2) / den : -((-num + den / 2) / den);
}

/* ---- the glyphs ---- */

struct mu_glyph {
    uint16_t adv64;
    uint8_t w, h;
    int8_t xoff, yoff;
    uint8_t *bits;              /* (w + 1) / 2 x h bytes */
    uint32_t off;               /* in the glyph data */
};

struct mu_out_face {
    int px, weight, scale, kern, count;
    int ascent, descent, line_height, baseline, tracking;
    uint32_t em64;
    uint8_t map[256];
    struct mu_glyph g[MAX_GLYPHS];
    uint32_t map_off, rec_off;
};

static stbtt_fontinfo mu_font[MU_FILES];

/* The glyph set's code points (-1: the box, glyph 0) and its byte map. */
static int mu_set(int file, int set, int cps[MAX_GLYPHS], uint8_t map[256])
{
    int n = 0;
    memset(map, 0, 256);
    cps[n++] = -1;
    if (set == MU_CLOCK) {
        static const char clock[] = " 0123456789:";
        for (const char *c = clock; *c; c++) {
            map[(uint8_t)*c] = (uint8_t)n;
            cps[n++] = *c;
        }
        return n;
    }
    for (int c = 0x20; c <= 0x7E; c++) {
        if (!stbtt_FindGlyphIndex(&mu_font[file], c))
            mu_die("an ASCII character is missing from", mu_file[file]);
        map[c] = (uint8_t)n;
        cps[n++] = c;
    }
    for (int b = 0x80; b <= 0xFF; b++)
        if (stbtt_FindGlyphIndex(&mu_font[file], mu_cp437[b - 0x80])) {
            map[b] = (uint8_t)n;
            cps[n++] = mu_cp437[b - 0x80];
        }
    return n;
}

static int mu_glyph_index(int file, int cp)
{
    return cp < 0 ? 0 : stbtt_FindGlyphIndex(&mu_font[file], cp);
}

static void mu_render(struct mu_glyph *out, int file, int gi, uint32_t em64)
{
    const stbtt_fontinfo *f = &mu_font[file];
    float s = (float)em64 / 131072.0f;          /* em64 / (64 x 2048), exact */
    int adv, lsb;
    stbtt_GetGlyphHMetrics(f, gi, &adv, &lsb);
    int64_t a64 = mu_round((int64_t)adv * em64, UPM);
    if (a64 < 0 || a64 > 65535)
        mu_die("an advance out of range in", mu_file[file]);
    memset(out, 0, sizeof(*out));
    out->adv64 = (uint16_t)a64;
    int x0, y0, x1, y1;
    stbtt_GetGlyphBitmapBox(f, gi, s, s, &x0, &y0, &x1, &y1);
    int w = x1 - x0, h = y1 - y0;
    if (w <= 0 || h <= 0)
        return;
    uint8_t *cov = calloc((size_t)w * h, 1);
    if (!cov)
        mu_die("out of memory", 0);
    stbtt_MakeGlyphBitmap(f, cov, w, h, w, s, s, gi);
    for (int i = 0; i < w * h; i++) {
        int q = (cov[i] * 2025 + 12750) / 25500;
        cov[i] = (uint8_t)(q > 15 ? 15 : q);
    }
    int r0 = h, r1 = -1, c0 = w, c1 = -1;
    for (int r = 0; r < h; r++)
        for (int c = 0; c < w; c++)
            if (cov[r * w + c]) {
                if (r < r0)
                    r0 = r;
                if (r > r1)
                    r1 = r;
                if (c < c0)
                    c0 = c;
                if (c > c1)
                    c1 = c;
            }
    if (r1 < 0) {
        free(cov);
        return;
    }
    int tw = c1 - c0 + 1, th = r1 - r0 + 1, xo = x0 + c0, yo = y0 + r0;
    if (tw > MAX_DIM || th > MAX_DIM || xo < -128 || xo > 127 || yo < -128 || yo > 127)
        mu_die("a glyph too large in", mu_file[file]);
    int stride = (tw + 1) / 2;
    out->w = (uint8_t)tw;
    out->h = (uint8_t)th;
    out->xoff = (int8_t)xo;
    out->yoff = (int8_t)yo;
    out->bits = calloc((size_t)stride * th, 1);
    if (!out->bits)
        mu_die("out of memory", 0);
    for (int r = 0; r < th; r++)
        for (int c = 0; c < tw; c++) {
            uint8_t q = cov[(r0 + r) * w + c0 + c];
            out->bits[r * stride + c / 2] |= (uint8_t)(c & 1 ? q : q << 4);
        }
    free(cov);
}

/* ---- the output ---- */

static uint8_t *mu_buf;
static size_t mu_len, mu_cap;

static void mu_reserve(size_t n)
{
    if (mu_len + n <= mu_cap)
        return;
    while (mu_len + n > mu_cap)
        mu_cap = mu_cap ? mu_cap * 2 : 65536;
    mu_buf = realloc(mu_buf, mu_cap);
    if (!mu_buf)
        mu_die("out of memory", 0);
}

static size_t mu_put(const void *p, size_t n)
{
    mu_reserve(n);
    size_t at = mu_len;
    if (p)
        memcpy(mu_buf + at, p, n);
    else
        memset(mu_buf + at, 0, n);
    mu_len += n;
    return at;
}

static void mu_align4(void)
{
    while (mu_len & 3u)
        mu_put(0, 1);
}

static void mu_set16(size_t at, uint32_t v)
{
    mu_buf[at] = (uint8_t)v;
    mu_buf[at + 1] = (uint8_t)(v >> 8);
}

static void mu_set32(size_t at, uint32_t v)
{
    mu_set16(at, v & 0xFFFFu);
    mu_set16(at + 2, v >> 16);
}

static struct mu_out_face mu_out[SCALES * FACES];

int main(int argc, char **argv)
{
    if (argc != 3)
        mu_die("usage: make-uifont <inter folder> <output file>", 0);
    char path[4096];
    size_t n;
    snprintf(path, sizeof(path), "%s/SHA256SUMS", argv[1]);
    char *sums = (char *)mu_read(path, &n);
    for (int i = 0; i < MU_FILES; i++) {
        char want[65], got[65];
        snprintf(path, sizeof(path), "%s/%s", argv[1], mu_file[i]);
        uint8_t *ttf = mu_read(path, &n);
        if (!mu_pinned(sums, mu_file[i], want))
            mu_die("no SHA-256 pinned for", mu_file[i]);
        mu_sha256(ttf, n, got);
        if (strcmp(want, got) != 0) {
            fprintf(stderr, "make-uifont: %s has SHA-256 %s, SHA256SUMS pins %s\n", mu_file[i], got, want);
            return 1;
        }
        if (!stbtt_InitFont(&mu_font[i], ttf, stbtt_GetFontOffsetForIndex(ttf, 0)))
            mu_die("not a font", mu_file[i]);
        if (ttUSHORT(ttf + mu_font[i].head + 18) != UPM)
            mu_die("units per em is not 2048 in", mu_file[i]);
    }

    /* Every face at every scale, scale-major (a scale's faces together). */
    for (int si = 0; si < SCALES; si++)
        for (int fi = 0; fi < FACES; fi++) {
            struct mu_out_face *o = &mu_out[si * FACES + fi];
            int file = mu_face[fi].file, cps[MAX_GLYPHS];
            const stbtt_fontinfo *f = &mu_font[file];
            o->px = mu_face[fi].px;
            o->weight = mu_weight[file];
            o->scale = mu_scales[si];
            o->kern = mu_face[fi].kern;
            o->em64 = (uint32_t)(o->px * (o->scale * 16 / 25));
            o->count = mu_set(file, mu_face[fi].set, cps, o->map);
            int asc, desc, gap;
            stbtt_GetFontVMetrics(f, &asc, &desc, &gap);
            o->ascent = (int)mu_round((int64_t)asc * o->em64, 64 * UPM);
            o->descent = (int)mu_round((int64_t)desc * o->em64, 64 * UPM);
            int natural = o->ascent - o->descent;
            if (o->px == 13) {
                /* The console font's cell (8x16 ... 16x32): the 13 px faces
                 * keep every line exactly as tall as before. */
                o->line_height = 16 * o->scale / 100;
                o->baseline = o->ascent + (o->line_height - natural) / 2;
            } else {
                o->line_height = natural;
                o->baseline = o->ascent;
            }
            if (o->line_height < 1 || o->line_height > MAX_DIM || o->baseline < 0 || o->baseline > o->line_height)
                mu_die("line metrics out of range in", mu_file[file]);
            o->tracking = o->px == 11 && o->weight == 600 ? (4 * 64 * o->scale + 500) / 1000 : 0;
            for (int g = 0; g < o->count; g++)
                mu_render(&o->g[g], file, mu_glyph_index(file, cps[g]), o->em64);
        }

    /* The kern tables: ASCII x ASCII pairs, in font units. */
    uint8_t *kpairs[KERNS];
    uint32_t kcount[KERNS];
    for (int k = 0; k < KERNS; k++) {
        int file = mu_kern[k].file, cps[MAX_GLYPHS];
        uint8_t map[256];
        int count = mu_set(file, mu_kern[k].set, cps, map);
        kpairs[k] = malloc((size_t)MAX_GLYPHS * MAX_GLYPHS * 4);
        if (!kpairs[k])
            mu_die("out of memory", 0);
        kcount[k] = 0;
        for (int a = 1; a < count; a++)
            for (int b = 1; b < count; b++) {
                if (cps[a] > 0x7E || cps[b] > 0x7E)
                    continue;
                int v = stbtt_GetGlyphKernAdvance(&mu_font[file], mu_glyph_index(file, cps[a]),
                                                  mu_glyph_index(file, cps[b]));
                if (!v)
                    continue;
                if (v < -32768 || v > 32767)
                    mu_die("a kerning value out of range in", mu_file[file]);
                uint8_t *p = kpairs[k] + 4 * kcount[k]++;
                p[0] = (uint8_t)a;
                p[1] = (uint8_t)b;
                p[2] = (uint8_t)(v & 0xFF);
                p[3] = (uint8_t)((unsigned)v >> 8 & 0xFF);
            }
    }

    /* The layout: header, face table, kern directory, kern tables, then
     * each scale's block (its faces' byte maps and glyph records, then
     * their bitmaps), so one scale's bytes lie together. */
    mu_put(0, 64);
    size_t face_table = mu_len;
    mu_put(0, (size_t)SCALES * FACES * 32);
    size_t kdir = mu_len;
    mu_put(0, (size_t)KERNS * 8);
    for (int k = 0; k < KERNS; k++) {
        mu_align4();
        mu_set32(kdir + 8 * k, (uint32_t)mu_len);
        mu_set32(kdir + 8 * k + 4, kcount[k]);
        mu_put(kpairs[k], (size_t)kcount[k] * 4);
    }
    mu_align4();
    size_t data = mu_len;
    for (int si = 0; si < SCALES; si++) {
        for (int fi = 0; fi < FACES; fi++) {
            struct mu_out_face *o = &mu_out[si * FACES + fi];
            o->map_off = (uint32_t)mu_put(o->map, 256);
            mu_align4();
            o->rec_off = (uint32_t)mu_put(0, (size_t)o->count * 12);
        }
        for (int fi = 0; fi < FACES; fi++) {
            struct mu_out_face *o = &mu_out[si * FACES + fi];
            for (int g = 0; g < o->count; g++) {
                struct mu_glyph *gl = &o->g[g];
                gl->off = (uint32_t)(mu_len - data);
                if (gl->w && gl->h)
                    mu_put(gl->bits, (size_t)((gl->w + 1) / 2) * gl->h);
            }
        }
    }
    mu_align4();
    if (mu_len > 0xFFFFFFFFu)
        mu_die("the module is too large", 0);

    for (int i = 0; i < SCALES * FACES; i++) {
        struct mu_out_face *o = &mu_out[i];
        size_t r = face_table + 32 * (size_t)i;
        mu_set16(r, (uint32_t)o->px);
        mu_set16(r + 2, (uint32_t)o->weight);
        mu_set16(r + 4, (uint32_t)o->scale);
        mu_set16(r + 6, (uint32_t)o->count);
        mu_set16(r + 8, (uint32_t)(uint16_t)o->ascent);
        mu_set16(r + 10, (uint32_t)(uint16_t)o->descent);
        mu_set16(r + 12, (uint32_t)o->line_height);
        mu_set16(r + 14, (uint32_t)o->baseline);
        mu_set16(r + 16, (uint32_t)(uint16_t)o->tracking);
        mu_set16(r + 18, (uint32_t)o->kern);
        mu_set32(r + 20, o->em64);
        mu_set32(r + 24, o->map_off);
        mu_set32(r + 28, o->rec_off);
        for (int g = 0; g < o->count; g++) {
            const struct mu_glyph *gl = &o->g[g];
            size_t q = o->rec_off + 12 * (size_t)g;
            mu_set16(q, gl->adv64);
            mu_buf[q + 2] = gl->w;
            mu_buf[q + 3] = gl->h;
            mu_buf[q + 4] = (uint8_t)gl->xoff;
            mu_buf[q + 5] = (uint8_t)gl->yoff;
            mu_set32(q + 8, gl->off);
        }
    }

    memcpy(mu_buf, "MADIREUF", 8);
    mu_set16(8, 1);
    mu_set16(10, 0);
    mu_set32(12, 64);
    mu_set32(16, (uint32_t)mu_len);
    uint32_t h = 0x811C9DC5u;
    for (size_t i = 64; i < mu_len; i++) {
        h ^= mu_buf[i];
        h *= 0x01000193u;
    }
    mu_set32(20, h);
    mu_set16(24, SCALES * FACES);
    mu_set16(26, SCALES);
    for (int i = 0; i < SCALES; i++)
        mu_set16(28 + 2 * (size_t)i, (uint32_t)mu_scales[i]);
    mu_set32(36, (uint32_t)face_table);
    mu_set32(40, (uint32_t)kdir);
    mu_set16(44, KERNS);
    mu_set32(48, (uint32_t)data);
    mu_set32(52, (uint32_t)(mu_len - data));

    FILE *out = fopen(argv[2], "wb");
    if (!out || fwrite(mu_buf, 1, mu_len, out) != mu_len || fclose(out) != 0) {
        remove(argv[2]);
        mu_die("cannot write", argv[2]);
    }
    printf("make-uifont: %s: %zu bytes, %d faces, kern pairs %u/%u/%u/%u, checksum 0x%08x\n", argv[2], mu_len,
           SCALES * FACES, kcount[0], kcount[1], kcount[2], kcount[3], h);
    return 0;
}
