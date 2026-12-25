/* Unit tests for kernel/display/ui_font_aa.c (1.6a R2; docs/plans/1.6.md,
 * C7.2): the interface font module's reader, measuring and drawing.
 *   1. The real module (build/madire-ui.font, built by scripts/make-uifont.c
 *      and pinned by its SHA-256) is accepted: 28 faces, every face of the
 *      seven at each of the four scales found, the 13 px faces' line
 *      heights the console font's cells (16, 20, 24, 32).
 *   2. Every refusal, on copies of it changed one way each (a change after
 *      the header has its checksum made right again, so that the refusal
 *      under test is the one met): no module, bad magic, versions 2.0 and
 *      0.9, truncated by 1 and by 4,096 bytes, one byte too many, a flipped
 *      byte, every header field, every table at the module's end and one
 *      byte before it, a glyph's bitmap one byte past the data, a glyph of
 *      129 px, a map entry equal to the glyph count, kerning unsorted or
 *      out of range, reserved bytes; each with its log reason.
 *   3. A scale with no faces: the check passes, uifont_find does not.
 *   4. uifont_claim: the exact name only; the hook: kernel.c's
 *      check_boot_modules' two calls (uifont_claim, uifont_module_record) on
 *      a module list as Limine gives it: the first madire-ui.font recorded,
 *      a second ignored, no other name taken.
 *   5. Kerning in the real module: each order of a pair on its own, the
 *      rounding of units x em64 / 2048, an absent pair.
 *   6. Measuring on a small face of known advances and kerning: width, x,
 *      fits, hit and under, against values worked by hand.
 *   7. Drawing on 4- and 3-byte surfaces: one glyph of all 16 coverages,
 *      each pixel against ui_mix's rule (level 15 the exact colour, level 0
 *      nothing), no other pixel touched; clipped at each edge of the
 *      surface and by a clip rectangle; the real module's missing-glyph
 *      box drawn for a byte Inter has no glyph for. */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "tests/unit/unit.h"
#include "kernel/display/ui_font_aa.c"

/* ---- The real module and its copies ---- */

static uint8_t *tuf_mod;
static uint32_t tuf_size;

static int tuf_load(void)
{
    FILE *f = fopen("build/madire-ui.font", "rb");
    if (!f)
        return 0;
    long n = fseek(f, 0, SEEK_END) == 0 ? ftell(f) : -1;
    if (n > 64 && fseek(f, 0, SEEK_SET) == 0 && (tuf_mod = malloc((size_t)n + 8192)) != 0 &&
        fread(tuf_mod, 1, (size_t)n, f) == (size_t)n)
        tuf_size = (uint32_t)n;
    fclose(f);
    return tuf_size != 0;
}

static uint8_t *tuf_copy(void)
{
    uint8_t *m = malloc((size_t)tuf_size + 8192);
    memcpy(m, tuf_mod, tuf_size);
    memset(m + tuf_size, 0, 8192);
    return m;
}

static uint32_t tuf_rd16(const uint8_t *p)
{
    return (uint32_t)p[0] | (uint32_t)p[1] << 8;
}

static uint32_t tuf_rd32(const uint8_t *p)
{
    return tuf_rd16(p) | tuf_rd16(p + 2) << 16;
}

static void tuf_wr16(uint8_t *p, uint32_t v)
{
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8);
}

static void tuf_wr32(uint8_t *p, uint32_t v)
{
    tuf_wr16(p, v & 0xFFFFu);
    tuf_wr16(p + 2, v >> 16);
}

/* The checksum made right again after a change past the header (FNV-1a 32
 * of [64, total), written here independently of the reader). */
static void tuf_fix(uint8_t *m)
{
    uint32_t total = tuf_rd32(m + 16), h = 0x811C9DC5u;
    for (uint32_t i = 64; i < total; i++)
        h = (h ^ m[i]) * 0x01000193u;
    tuf_wr32(m + 20, h);
}

static char tuf_why[128];

static enum uifont_status tuf_check(const uint8_t *m, uint32_t size)
{
    struct uifont_check ck;
    enum uifont_status st = uifont_check(m, size, &ck);
    CHECK_EQ(ck.status, st);
    uifont_reason(&ck, tuf_why, sizeof(tuf_why));
    return st;
}

/* A changed copy refused with the reason given; fix: the checksum redone. */
static void tuf_refused(uint8_t *m, uint32_t size, int fix, enum uifont_status st, const char *why)
{
    if (fix)
        tuf_fix(m);
    CHECK_EQ(tuf_check(m, size), st);
    CHECK_EQ(strcmp(tuf_why, why), 0);
    if (strcmp(tuf_why, why))
        printf("    the reason: '%s', expected '%s'\n", tuf_why, why);
    free(m);
}

static uint32_t tuf_face_off(const uint8_t *m, uint32_t i)
{
    return tuf_rd32(m + 36) + 32u * i;
}

/* ---- 1. The real module ---- */

static void test_real_module(void)
{
    static const uint32_t sizes[7][2] = { { 11, 600 }, { 12, 400 }, { 12, 500 }, { 13, 400 },
                                          { 13, 500 }, { 13, 600 }, { 44, 300 } };
    static const uint32_t scales[4] = { 100, 125, 150, 200 }, cells[4] = { 16, 20, 24, 32 };
    struct uifont_check ck;
    CHECK_EQ(uifont_check(tuf_mod, tuf_size, &ck), UIFONT_OK);
    CHECK_EQ(ck.faces, 28);
    CHECK_EQ(ck.size, tuf_size);
    uifont_reason(&ck, tuf_why, sizeof(tuf_why));
    CHECK_EQ(strcmp(tuf_why, "accepted"), 0);
    int found = 0;
    for (int k = 0; k < 4; k++)
        for (int i = 0; i < 7; i++) {
            struct uifont_face f;
            if (!uifont_find(tuf_mod, tuf_size, sizes[i][0], sizes[i][1], scales[k], &f))
                continue;
            found++;
            if (sizes[i][0] == 13)
                CHECK_EQ(f.line_height, cells[k]);
            CHECK_EQ(f.size == sizes[i][0] && f.weight == sizes[i][1] && f.scale == scales[k], 1);
        }
    CHECK_EQ(found, 28);
    struct uifont_face f;
    CHECK_EQ(uifont_find(tuf_mod, tuf_size, 13, 700, 100, &f), 0);
    CHECK_EQ(uifont_find(tuf_mod, tuf_size, 13, 400, 175, &f), 0);
}

/* ---- 2. The refusals ---- */

static void test_refusals_header(void)
{
    char why[128];
    uint32_t n = tuf_size;
    struct uifont_check ck;
    CHECK_EQ(uifont_check(0, 0, &ck), UIFONT_NO_MODULE);
    uifont_reason(&ck, why, sizeof(why));
    CHECK_EQ(strcmp(why, "no module madire-ui.font"), 0);

    uint8_t *m = tuf_copy();
    m[0] = 'X';
    tuf_refused(m, n, 0, UIFONT_BAD_MAGIC, "bad magic");
    m = tuf_copy();
    tuf_wr16(m + 8, 2);
    tuf_wr16(m + 10, 0);
    tuf_refused(m, n, 0, UIFONT_BAD_VERSION, "version 2.0 not supported");
    m = tuf_copy();
    tuf_wr16(m + 8, 0);
    tuf_wr16(m + 10, 9);
    tuf_refused(m, n, 0, UIFONT_BAD_VERSION, "version 0.9 not supported");

    snprintf(why, sizeof(why), "truncated: %u bytes, the header says %u", n - 1, n);
    tuf_refused(tuf_copy(), n - 1, 0, UIFONT_TRUNCATED, why);
    snprintf(why, sizeof(why), "truncated: %u bytes, the header says %u", n - 4096, n);
    tuf_refused(tuf_copy(), n - 4096, 0, UIFONT_TRUNCATED, why);
    snprintf(why, sizeof(why), "wrong size: %u bytes, the header says %u", n + 1, n);
    tuf_refused(tuf_copy(), n + 1, 0, UIFONT_TRUNCATED, why);
    tuf_refused(tuf_copy(), 40, 0, UIFONT_TRUNCATED, "truncated: 40 bytes, the header says 64");

    m = tuf_copy();
    m[n / 2] ^= 0x01;
    {
        struct uifont_check c2;
        CHECK_EQ(uifont_check(m, n, &c2), UIFONT_BAD_CHECKSUM);
        CHECK_EQ(c2.expected, tuf_rd32(m + 20));
        CHECK(c2.actual != c2.expected);
        snprintf(why, sizeof(why), "checksum 0x%08x, expected 0x%08x", c2.actual, c2.expected);
    }
    tuf_refused(m, n, 0, UIFONT_BAD_CHECKSUM, why);

    m = tuf_copy();
    tuf_wr32(m + 12, 65);
    tuf_refused(m, n, 0, UIFONT_BAD_HEADER, "bad header (header size)");
    m = tuf_copy();
    tuf_wr16(m + 24, 0);
    tuf_refused(m, n, 0, UIFONT_BAD_HEADER, "bad header (face count)");
    m = tuf_copy();
    tuf_wr16(m + 24, 33);
    tuf_refused(m, n, 0, UIFONT_BAD_HEADER, "bad header (face count)");
    m = tuf_copy();
    tuf_wr16(m + 26, 3);
    tuf_refused(m, n, 0, UIFONT_BAD_HEADER, "bad header (scale count)");
    m = tuf_copy();
    tuf_wr16(m + 30, 120);
    tuf_refused(m, n, 0, UIFONT_BAD_HEADER, "bad header (scales)");
    m = tuf_copy();
    tuf_wr16(m + 44, 9);
    tuf_refused(m, n, 0, UIFONT_BAD_HEADER, "bad header (kern table count)");
    m = tuf_copy();
    tuf_wr16(m + 46, 1);
    tuf_refused(m, n, 0, UIFONT_BAD_HEADER, "bad header (kern table count)");
    m = tuf_copy();
    m[63] = 1;
    tuf_refused(m, n, 0, UIFONT_BAD_HEADER, "bad header (reserved bytes)");
}

static void test_refusals_tables(void)
{
    uint32_t n = tuf_size;
    uint8_t *m;
    /* The face table at the module's end, one byte before it, misaligned. */
    m = tuf_copy();
    tuf_wr32(m + 36, n);
    tuf_refused(m, n, 0, UIFONT_BAD_TABLE, "face table out of bounds");
    m = tuf_copy();
    tuf_wr32(m + 36, (n - 1) & ~3u);
    tuf_refused(m, n, 0, UIFONT_BAD_TABLE, "face table out of bounds");
    m = tuf_copy();
    tuf_wr32(m + 36, tuf_rd32(m + 36) + 2);
    tuf_refused(m, n, 0, UIFONT_BAD_TABLE, "face table out of bounds");
    /* The glyph data. */
    m = tuf_copy();
    tuf_wr32(m + 48, n);
    tuf_refused(m, n, 0, UIFONT_BAD_TABLE, "glyph data out of bounds");
    m = tuf_copy();
    tuf_wr32(m + 52, n - tuf_rd32(m + 48) + 1);
    tuf_refused(m, n, 0, UIFONT_BAD_TABLE, "glyph data out of bounds");
    /* The kern directory and its tables. */
    m = tuf_copy();
    tuf_wr32(m + 40, n);
    tuf_refused(m, n, 0, UIFONT_BAD_TABLE, "kern directory out of bounds");
    m = tuf_copy();
    tuf_wr32(m + 40, (n - 1) & ~3u);
    tuf_refused(m, n, 0, UIFONT_BAD_TABLE, "kern directory out of bounds");
    m = tuf_copy();
    tuf_wr32(m + tuf_rd32(m + 40), n);                    /* table 0 at the end */
    tuf_refused(m, n, 1, UIFONT_BAD_TABLE, "kern table out of bounds");
    m = tuf_copy();
    tuf_wr32(m + tuf_rd32(m + 40) + 4, n);                /* table 0: too many pairs */
    tuf_refused(m, n, 1, UIFONT_BAD_TABLE, "kern table out of bounds");
    m = tuf_copy();
    {                                                     /* table 0: its first two pairs swapped */
        uint8_t *p = m + tuf_rd32(m + tuf_rd32(m + 40)), t[4];
        memcpy(t, p, 4);
        memcpy(p, p + 4, 4);
        memcpy(p + 4, t, 4);
    }
    tuf_refused(m, n, 1, UIFONT_BAD_TABLE, "kern table out of bounds");
    m = tuf_copy();
    {                                                     /* table 3 (the clock's 13 glyphs): a glyph 200 */
        uint8_t *d = m + tuf_rd32(m + 40) + 3 * 8;
        uint8_t *p = m + tuf_rd32(d) + 4 * (tuf_rd32(d + 4) - 1);
        p[0] = 200;
    }
    tuf_refused(m, n, 1, UIFONT_BAD_TABLE, "kern table out of bounds");

    /* A face record's fields, and a face given twice. */
    uint32_t f0 = tuf_face_off(tuf_mod, 0), f1 = tuf_face_off(tuf_mod, 1);
    m = tuf_copy();
    tuf_wr32(m + f0 + 20, 0);
    tuf_refused(m, n, 1, UIFONT_BAD_TABLE, "face record out of bounds");
    m = tuf_copy();
    tuf_wr16(m + f0 + 14, tuf_rd16(m + f0 + 12) + 1);
    tuf_refused(m, n, 1, UIFONT_BAD_TABLE, "face record out of bounds");
    m = tuf_copy();
    tuf_wr16(m + f0 + 4, 175);
    tuf_refused(m, n, 1, UIFONT_BAD_TABLE, "face record out of bounds");
    m = tuf_copy();
    tuf_wr16(m + f0 + 18, tuf_rd16(m + 44));
    tuf_refused(m, n, 1, UIFONT_BAD_TABLE, "face record out of bounds");
    m = tuf_copy();
    memcpy(m + f1, m + f0, 6);
    tuf_refused(m, n, 1, UIFONT_BAD_TABLE, "face record out of bounds");
    /* The byte map and the glyph records. */
    m = tuf_copy();
    tuf_wr32(m + f0 + 24, n);
    tuf_refused(m, n, 1, UIFONT_BAD_TABLE, "byte map out of bounds");
    m = tuf_copy();
    tuf_wr32(m + f0 + 24, n - 255);
    tuf_refused(m, n, 1, UIFONT_BAD_TABLE, "byte map out of bounds");
    m = tuf_copy();
    m[tuf_rd32(m + f0 + 24) + 'A'] = (uint8_t)tuf_rd16(m + f0 + 6);     /* = the glyph count */
    tuf_refused(m, n, 1, UIFONT_BAD_TABLE, "byte map out of bounds");
    m = tuf_copy();
    tuf_wr32(m + f0 + 28, n - 1);
    tuf_refused(m, n, 1, UIFONT_BAD_TABLE, "glyph records out of bounds");
    /* One glyph: 129 px, its bitmap one byte past the data, a reserved field. */
    uint32_t gr = tuf_rd32(tuf_mod + f0 + 28) + 12u * tuf_mod[tuf_rd32(tuf_mod + f0 + 24) + 'A'];
    uint32_t w = tuf_mod[gr + 2], h = tuf_mod[gr + 3], gsize = tuf_rd32(tuf_mod + 52);
    CHECK(w > 0 && h > 0);
    m = tuf_copy();
    m[gr + 2] = 129;
    tuf_refused(m, n, 1, UIFONT_BAD_TABLE, "glyph bitmap out of bounds");
    m = tuf_copy();
    m[gr + 3] = 129;
    tuf_refused(m, n, 1, UIFONT_BAD_TABLE, "glyph bitmap out of bounds");
    m = tuf_copy();
    tuf_wr32(m + gr + 8, gsize - (w + 1) / 2 * h + 1);
    tuf_refused(m, n, 1, UIFONT_BAD_TABLE, "glyph bitmap out of bounds");
    m = tuf_copy();
    tuf_wr32(m + gr + 8, gsize - (w + 1) / 2 * h);        /* exactly at the end: accepted */
    tuf_fix(m);
    CHECK_EQ(tuf_check(m, n), UIFONT_OK);
    free(m);
    m = tuf_copy();
    tuf_wr16(m + gr + 6, 1);
    tuf_refused(m, n, 1, UIFONT_BAD_TABLE, "glyph bitmap out of bounds");
}

/* ---- 3. A scale with no faces ---- */

static void test_missing_scale(void)
{
    uint8_t *m = tuf_copy();
    struct uifont_face f;
    int changed = 0;
    for (uint32_t i = 0; i < 28; i++) {             /* 13/400 at 100 % becomes 14/400 */
        uint32_t r = tuf_face_off(m, i);
        if (tuf_rd16(m + r) == 13 && tuf_rd16(m + r + 2) == 400 && tuf_rd16(m + r + 4) == 100) {
            tuf_wr16(m + r, 14);
            changed++;
        }
    }
    CHECK_EQ(changed, 1);
    tuf_fix(m);
    CHECK_EQ(tuf_check(m, tuf_size), UIFONT_OK);
    CHECK_EQ(uifont_find(m, tuf_size, 13, 400, 100, &f), 0);
    CHECK_EQ(uifont_find(m, tuf_size, 13, 400, 125, &f), 1);
    struct uifont_check ck = { UIFONT_NO_FACE, 0, 100, 0, 0, 0, 0, 0, 0 };   /* as desktop.c sets it */
    uifont_reason(&ck, tuf_why, sizeof(tuf_why));
    CHECK_EQ(strcmp(tuf_why, "no faces for scale 100 %"), 0);
    free(m);
}

/* ---- 4. The claim and the hook ---- */

static void test_claim_and_hook(void)
{
    CHECK_EQ(uifont_claim("madire-ui.font"), 1);
    CHECK_EQ(uifont_claim("madire-ui.fontX"), 0);
    CHECK_EQ(uifont_claim("madire-ui.fon"), 0);
    CHECK_EQ(uifont_claim("Madire-ui.font"), 0);
    CHECK_EQ(uifont_claim("/boot/madire-ui.font"), 0);
    CHECK_EQ(uifont_claim(""), 0);
    CHECK_EQ(uifont_claim(0), 0);

    /* kernel.c's check_boot_modules: for each module, claimed by name first;
     * the first recorded, a later one ignored; the rest go on to the program
     * modules. */
    static const char *const names[6] = { "hello", "madire-ui.fontX", "madire-ui.font", 0, "madire-ui.font",
                                          "lines" };
    uint64_t phys = 0;
    uint32_t size = 0;
    int claimed = 0, ignored = 0, passed = 0;
    CHECK_EQ(uifont_module(&phys, &size), 0);
    for (uint32_t i = 0; i < 6; i++) {
        if (uifont_claim(names[i])) {
            claimed++;
            if (!uifont_module_record(0x100000u * (i + 1), 1000u + i))
                ignored++;
            continue;
        }
        passed++;
    }
    CHECK_EQ(claimed, 2);
    CHECK_EQ(ignored, 1);
    CHECK_EQ(passed, 4);
    CHECK_EQ(uifont_module(&phys, &size), 1);
    CHECK_EQ(phys, 0x300000u);
    CHECK_EQ(size, 1002u);
}

/* ---- 5. Kerning in the real module ---- */

static int64_t tuf_round(int64_t units, uint32_t em64)
{
    int64_t v = units * (int64_t)em64;
    return v >= 0 ? (v + 1024) / 2048 : -((-v + 1024) / 2048);
}

static int tuf_byte_of(const struct uifont_face *f, uint32_t g)
{
    for (int b = 0x20; b < 0x7F; b++)
        if (f->map[b] == g)
            return b;
    return -1;
}

static void test_kerning(void)
{
    struct uifont_face f;
    CHECK(uifont_find(tuf_mod, tuf_size, 13, 400, 200, &f));
    CHECK(f.kern_pairs > 100);
    int neg = 0, pos = 0, absent = 0;
    for (uint32_t i = 0; i < f.kern_pairs; i++) {
        const uint8_t *p = f.kern + 4 * i;
        int a = tuf_byte_of(&f, p[0]), b = tuf_byte_of(&f, p[1]);
        int32_t units = (int16_t)tuf_rd16(p + 2);
        if (a < 0 || b < 0)
            continue;
        int64_t k = uifont_advance(&f, (uint8_t)a, b) - uifont_advance(&f, (uint8_t)a, -1);
        CHECK_EQ(k, tuf_round(units, f.em64));
        if (units < 0)
            neg++;
        else
            pos++;
        /* The other order on its own: its table entry, or none. */
        int64_t back = uifont_advance(&f, (uint8_t)b, a) - uifont_advance(&f, (uint8_t)b, -1), want = 0;
        for (uint32_t j = 0; j < f.kern_pairs; j++)
            if (f.kern[4 * j] == p[1] && f.kern[4 * j + 1] == p[0])
                want = tuf_round((int16_t)tuf_rd16(f.kern + 4 * j + 2), f.em64);
        CHECK_EQ(back, want);
        absent += want == 0;
    }
    CHECK(neg > 0 && pos > 0 && absent > 0);
    /* A pair absent: "AV" is kerned, "A|" is not (no step change). */
    CHECK(uifont_advance(&f, 'A', 'V') < uifont_advance(&f, 'A', -1));
    CHECK_EQ(uifont_advance(&f, 'A', '|'), uifont_advance(&f, 'A', -1));
    CHECK_EQ(uifont_pen(&f, "AV", 2), uifont_advance(&f, 'A', 'V') + uifont_advance(&f, 'V', -1));
}

/* ---- 6. Measuring on a small face ----
 * Glyph 1 ('A'): 640/64 px, 16x1, the 16 coverages; glyph 2 ('V'): 448;
 * glyph 3 ('i'): 200; every other byte the box (glyph 0, 640, 2x2 full).
 * Kerning (em64 832): A then V -205 units (-83/64 px), V then A +100 (+41).
 * "AVi": pens 0, 557, 1005, 1205: boundaries 0, 9, 16, 19. "VA": 0, 8, 18. */
static uint8_t tuf_map[256];
static const uint8_t tuf_glyphs[48] = {
    0x80, 0x02, 2, 2, 0, (uint8_t)-2, 0, 0, 8, 0, 0, 0,
    0x80, 0x02, 16, 1, 0, (uint8_t)-1, 0, 0, 0, 0, 0, 0,
    0xC0, 0x01, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
    0xC8, 0x00, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0,
};
static const uint8_t tuf_ink[10] = { 0x01, 0x23, 0x45, 0x67, 0x89, 0xAB, 0xCD, 0xEF, 0xFF, 0xFF };
static const uint8_t tuf_kern[8] = { 1, 2, 0x33, 0xFF, 2, 1, 100, 0 };
static struct uifont_face tuf_face;
static struct uifont_font tuf_font;
static const uint8_t tuf_bits[256 * 16];
static const struct font tuf_bitmap = { 8, 16, 1, tuf_bits };

static void tuf_small(void)
{
    tuf_map['A'] = 1;
    tuf_map['V'] = 2;
    tuf_map['i'] = 3;
    tuf_face = (struct uifont_face){ tuf_glyphs, tuf_map, tuf_ink, tuf_kern, 2, 4, 832, 12, 16, 0, 13, 400, 100 };
    uifont_as_font(&tuf_face, &tuf_bitmap, &tuf_font);
}

static void test_measuring(void)
{
    tuf_small();
    const struct uifont_face *f = &tuf_face;
    CHECK_EQ(uifont_advance(f, 'A', 'V'), 640 - 83);
    CHECK_EQ(uifont_advance(f, 'V', 'A'), 448 + 41);
    CHECK_EQ(uifont_advance(f, 'V', 'i'), 448);
    CHECK_EQ(uifont_advance(f, 'i', -1), 200);
    CHECK_EQ(uifont_pen(f, "AVi", 3), 1205);
    CHECK_EQ(uifont_pen(f, "AVi", 2), 1005);
    CHECK_EQ(uifont_pen(f, "VA", 2), 1129);
    CHECK_EQ(uifont_pen(f, "", 0), 0);
    /* uifont_as_font: the digit 0 (the box here, 10 px), the line height,
     * row_bytes 0, the monospace partner. */
    CHECK_EQ(tuf_font.f.width, 10);
    CHECK_EQ(tuf_font.f.height, 16);
    CHECK_EQ(tuf_font.f.row_bytes, 0);
    CHECK_EQ(uifont_face_of(&tuf_font.f) == f, 1);
    CHECK_EQ(uifont_mono(&tuf_font.f) == &tuf_bitmap, 1);
    CHECK_EQ(uifont_face_of(&tuf_bitmap) == 0, 1);
    CHECK_EQ(uifont_mono(&tuf_bitmap) == &tuf_bitmap, 1);
    /* uifont_pen of the first n bytes as a text of their own (no kerning
     * after the last), in pixels: "A" 10, "V" 7, "AVi" 19, "VA" 18. */
    CHECK_EQ((uifont_pen(f, "AVi", 1) + 32) >> 6, 10);
    CHECK_EQ((uifont_pen(f, "AVi", 3) + 32) >> 6, 19);
    CHECK_EQ((uifont_pen(f, "VA", 1) + 32) >> 6, 7);
    CHECK_EQ((uifont_pen(f, "VA", 2) + 32) >> 6, 18);
    /* The review's LOW 6: a crafted tracking (or kerning) never moves the
     * pen back: with tracking -500, 'i' (200) and 'V' before 'i' (448)
     * step 0, 'A' before 'V' 640 - 500 - 83 = 57, 'V' before 'A'
     * 448 - 500 + 41 = -11, so 0: widths and boundaries never fall. */
    struct uifont_face neg = tuf_face;
    neg.tracking = -500;
    CHECK_EQ(uifont_advance(&neg, 'i', -1), 0);
    CHECK_EQ(uifont_advance(&neg, 'V', 'i'), 0);
    CHECK_EQ(uifont_advance(&neg, 'A', 'V'), 57);
    CHECK_EQ(uifont_advance(&neg, 'V', 'A'), 0);
    CHECK_EQ(uifont_advance(&neg, 'Q', -1), 140);
    CHECK_EQ(uifont_pen(&neg, "AVAi", 4), 57 + 0 + 140 + 0);
    CHECK_EQ(uifont_pen(&neg, "ii", 2), 0);
}

/* ---- 7. Drawing ---- */

#define TUF_W 24
#define TUF_H 20

static uint32_t tuf_get(const struct surface *s, int32_t x, int32_t y)
{
    const uint8_t *p = s->pixels + (size_t)y * s->pitch + (size_t)x * s->bytes_per_pixel;
    return (uint32_t)p[2] << 16 | (uint32_t)p[1] << 8 | p[0];
}

static void tuf_clear(struct surface *s, uint8_t *pix, uint32_t bpp, uint32_t bg)
{
    for (uint32_t i = 0; i < TUF_W * TUF_H; i++) {
        pix[i * bpp] = (uint8_t)bg;
        pix[i * bpp + 1] = (uint8_t)(bg >> 8);
        pix[i * bpp + 2] = (uint8_t)(bg >> 16);
        if (bpp == 4)
            pix[i * bpp + 3] = 0;
    }
    CHECK(surface_init(s, pix, TUF_W, TUF_H, TUF_W * bpp, bpp));
}

/* The surface after "A" drawn at (x, y) inside clip: glyph A's 16 pixels
 * at row y + 11 from column x, those inside the clip and the surface mixed
 * by level, every other pixel bg. Returns the pixels written. */
static int tuf_expect(const struct surface *s, int32_t x, int32_t y, struct rect clip, uint32_t bg, uint32_t fg)
{
    int bad = 0, inked = 0;
    for (int32_t py = 0; py < TUF_H; py++)
        for (int32_t px = 0; px < TUF_W; px++) {
            uint32_t want = bg;
            int32_t c = px - x;
            bool in = px >= clip.x && px < clip.x + clip.w && py >= clip.y && py < clip.y + clip.h;
            if (in && py == y + 11 && c >= 0 && c < 16 && c > 0) {
                want = c == 15 ? fg : ui_mix(bg, fg, (c * 256 + 7) / 15);
                inked++;
            }
            if (tuf_get(s, px, py) != want && bad++ < 4)
                printf("    pixel (%d, %d): 0x%06x, expected 0x%06x\n", px, py, tuf_get(s, px, py), want);
        }
    CHECK_EQ(bad, 0);
    return inked;
}

static void test_drawing(void)
{
    static uint8_t pix[TUF_W * TUF_H * 4];
    static const uint32_t bpps[2] = { 4, 3 };
    static const uint32_t cols[2][2] = { { 0x102030, 0xF0E0D0 }, { 0xFAF9FE, 0x0A1B2C } };
    const struct rect all = { 0, 0, TUF_W, TUF_H };
    tuf_small();
    for (int b = 0; b < 2; b++)
        for (int k = 0; k < 2; k++) {
            uint32_t bpp = bpps[b], bg = cols[k][0], fg = cols[k][1];
            struct surface s;
            tuf_clear(&s, pix, bpp, bg);
            uifont_draw(&s, all, &tuf_face, 2, 0, "A", 1, fg);
            CHECK_EQ(tuf_expect(&s, 2, 0, all, bg, fg), 15);
            CHECK_EQ(tuf_get(&s, 2 + 15, 11), fg);          /* level 15: the exact colour */
            CHECK_EQ(tuf_get(&s, 2, 11), bg);               /* level 0: nothing */
            if (bpp == 4)
                CHECK_EQ(pix[(11 * TUF_W + 17) * 4 + 3], 0);
            /* Clipped by a rectangle, and at each edge of the surface. */
            struct rect k5 = { 5, 0, 6, TUF_H };
            tuf_clear(&s, pix, bpp, bg);
            uifont_draw(&s, k5, &tuf_face, 2, 0, "A", 1, fg);
            CHECK_EQ(tuf_expect(&s, 2, 0, k5, bg, fg), 6);
            tuf_clear(&s, pix, bpp, bg);
            uifont_draw(&s, all, &tuf_face, -5, 0, "A", 1, fg);
            CHECK_EQ(tuf_expect(&s, -5, 0, all, bg, fg), 11);
            tuf_clear(&s, pix, bpp, bg);
            uifont_draw(&s, all, &tuf_face, 16, 0, "A", 1, fg);
            CHECK_EQ(tuf_expect(&s, 16, 0, all, bg, fg), 7);
            tuf_clear(&s, pix, bpp, bg);
            uifont_draw(&s, all, &tuf_face, 2, -11, "A", 1, fg);
            CHECK_EQ(tuf_expect(&s, 2, -11, all, bg, fg), 15);
            tuf_clear(&s, pix, bpp, bg);
            uifont_draw(&s, all, &tuf_face, 2, -12, "A", 1, fg);
            CHECK_EQ(tuf_expect(&s, 2, -12, all, bg, fg), 0);
            tuf_clear(&s, pix, bpp, bg);
            uifont_draw(&s, all, &tuf_face, 2, 8, "A", 1, fg);
            CHECK_EQ(tuf_expect(&s, 2, 8, all, bg, fg), 15);
            tuf_clear(&s, pix, bpp, bg);
            uifont_draw(&s, all, &tuf_face, 2, 9, "A", 1, fg);
            CHECK_EQ(tuf_expect(&s, 2, 9, all, bg, fg), 0);
            tuf_clear(&s, pix, bpp, bg);
            struct rect off = { -40, -40, 10, 10 }, wide = { -100, -100, 1000, 1000 };
            uifont_draw(&s, off, &tuf_face, 2, 0, "A", 1, fg);
            CHECK_EQ(tuf_expect(&s, 2, 0, off, bg, fg), 0);
            uifont_draw(&s, wide, &tuf_face, 2, 0, "A", 1, fg);
            CHECK_EQ(tuf_expect(&s, 2, 0, all, bg, fg), 15);
            /* The second glyph after the first's kerned pen: "VA" puts A at
             * x + 8 (V has no ink). */
            tuf_clear(&s, pix, bpp, bg);
            uifont_draw(&s, all, &tuf_face, -6, 0, "VA", 2, fg);
            CHECK_EQ(tuf_expect(&s, 2, 0, all, bg, fg), 15);
        }

    /* The real module: a byte Inter has no glyph for draws the box. */
    struct uifont_face f;
    CHECK(uifont_find(tuf_mod, tuf_size, 13, 400, 100, &f));
    CHECK_EQ(f.map[0x01], 0);
    CHECK(f.glyphs[2] > 0 && f.glyphs[3] > 0);
    struct surface s;
    tuf_clear(&s, pix, 4, 0x000000);
    uifont_draw(&s, all, &f, 2, 0, "\x01", 1, 0xFFFFFF);
    int ink = 0;
    for (int32_t y = 0; y < TUF_H; y++)
        for (int32_t x = 0; x < TUF_W; x++)
            ink += tuf_get(&s, x, y) != 0;
    CHECK(ink > 4);
}

/* 1.6a R3 (the review, R3-2): uifont_draw_alpha, glyph A at a / 256: each
 * level's coverage (c 256 + 7) / 15 (256 at level 15) times a, rounded
 * ((cov a + 128) >> 8), mixed by ui_mix's rule; a 0 (or less) draws
 * nothing, a 256 or more is uifont_draw's picture; clipped as it is. */
static int tuf_expect_alpha(const struct surface *s, int32_t x, struct rect clip, uint32_t bg, uint32_t fg,
                            int64_t a)
{
    int bad = 0, inked = 0;
    for (int32_t py = 0; py < TUF_H; py++)
        for (int32_t px = 0; px < TUF_W; px++) {
            uint32_t want = bg;
            int32_t c = px - x;
            bool in = px >= clip.x && px < clip.x + clip.w && py >= clip.y && py < clip.y + clip.h;
            if (a > 0 && in && py == 11 && c > 0 && c < 16) {
                int64_t cov = c == 15 ? 256 : (c * 256 + 7) / 15;
                if (a < 256)
                    cov = (cov * a + 128) >> 8;
                want = cov >= 256 ? fg : ui_mix(bg, fg, (uint32_t)cov);
                inked++;
            }
            if (tuf_get(s, px, py) != want && bad++ < 4)
                printf("    a %lld pixel (%d, %d): 0x%06x, expected 0x%06x\n", (long long)a, px, py,
                       tuf_get(s, px, py), want);
        }
    CHECK_EQ(bad, 0);
    return inked;
}

static void test_drawing_alpha(void)
{
    static uint8_t pix[TUF_W * TUF_H * 4];
    static const int64_t as[6] = { 0, 1, 128, 255, 256, 300 };
    const struct rect all = { 0, 0, TUF_W, TUF_H }, k5 = { 5, 0, 6, TUF_H };
    const uint32_t bg = 0x102030, fg = 0xF0E0D0;
    tuf_small();
    for (uint32_t bpp = 3; bpp <= 4; bpp++)
        for (int i = 0; i < 6; i++) {
            struct surface s;
            tuf_clear(&s, pix, bpp, bg);
            uifont_draw_alpha(&s, all, &tuf_face, 2, 0, "A", 1, fg, as[i]);
            CHECK_EQ(tuf_expect_alpha(&s, 2, all, bg, fg, as[i]), as[i] > 0 ? 15 : 0);
            tuf_clear(&s, pix, bpp, bg);
            uifont_draw_alpha(&s, k5, &tuf_face, 2, 0, "A", 1, fg, as[i]);
            CHECK_EQ(tuf_expect_alpha(&s, 2, k5, bg, fg, as[i]), as[i] > 0 ? 6 : 0);
        }
    /* At 128 the level-15 pixel is the half mix, not the colour; at 256 it is the colour. */
    struct surface s;
    tuf_clear(&s, pix, 4, bg);
    uifont_draw_alpha(&s, all, &tuf_face, 2, 0, "A", 1, fg, 128);
    CHECK_EQ(tuf_get(&s, 2 + 15, 11), ui_mix(bg, fg, 128));
    tuf_clear(&s, pix, 4, bg);
    uifont_draw_alpha(&s, all, &tuf_face, 2, 0, "A", 1, fg, 256);
    CHECK_EQ(tuf_get(&s, 2 + 15, 11), fg);
}

int main(void)
{
    printf("test_uifont\n");
    if (!tuf_load()) {
        printf("FAIL: build/madire-ui.font not found (make builds it)\n");
        return 1;
    }
    RUN(test_real_module);
    RUN(test_refusals_header);
    RUN(test_refusals_tables);
    RUN(test_missing_scale);
    RUN(test_claim_and_hook);
    RUN(test_kerning);
    RUN(test_measuring);
    RUN(test_drawing);
    RUN(test_drawing_alpha);
    free(tuf_mod);
    return unit_report("test_uifont");
}
