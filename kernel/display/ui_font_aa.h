#ifndef MADIRE_DISPLAY_UI_FONT_AA_H
#define MADIRE_DISPLAY_UI_FONT_AA_H

/*
 * The interface font (1.6a R2; docs/plans/1.6.md, C7.2): Inter's glyphs,
 * rendered at build time by Madire's own host tool scripts/make-uifont.c
 * (around stb_truetype, a build tool only, never in the kernel) into the
 * boot module "madire-ui.font", which Limine loads and the kernel reads in
 * place (never copied, never freed: the module's pages stay reserved as
 * every boot module's do; the owner's decision Q1). The pure part: no
 * hardware, no allocation (host unit tests in tests/unit/test_uifont.c;
 * tests/desktop_ref.py reads the same module and draws the same pixels).
 * Integers only.
 *
 * The module, format 1.0 (every number little-endian, every offset from
 * the module's first byte):
 *   header, 64 bytes:
 *     0  magic "MADIREUF"           8  u16 major (1), u16 minor (0)
 *     12 u32 header size (64)       16 u32 total size (= the module's size)
 *     20 u32 FNV-1a 32 of the bytes [64, total size)
 *     24 u16 face count (1-32)      26 u16 scale count (4)
 *     28 u16 scales[4]: 100, 125, 150, 200
 *     36 u32 face table offset      40 u32 kern directory offset
 *     44 u16 kern table count (0-8) 46 u16 reserved (0)
 *     48 u32 glyph data offset      52 u32 glyph data size
 *     56 8 reserved bytes (0)
 *   face record, 32 bytes (one per face and scale):
 *     0  u16 size (px at 100 %)     2  u16 weight (100-900)
 *     4  u16 scale (one of the four) 6 u16 glyph count (1-256)
 *     8  i16 ascent (px, >= 0)      10 i16 descent (px, <= 0)
 *     12 u16 line height (1-128)    14 u16 baseline (px from the line's
 *                                      top, <= the line height)
 *     16 i16 tracking (1/64 px, added after every glyph)
 *     18 u16 kern table (0xFFFF: none)
 *     20 u32 em64 (the size in 1/64 px at this scale, 1-65,535)
 *     24 u32 byte map offset (256 bytes: a byte's glyph; 0 is the box)
 *     28 u32 glyph record offset (glyph count x 12 bytes)
 *   glyph record, 12 bytes:
 *     0  u16 advance (1/64 px)      2  u8 width, u8 height (0-128)
 *     4  i8 x offset (from the pen) 5  i8 y offset (top from the baseline)
 *     6  u16 reserved (0)           8  u32 bitmap offset (in the glyph data;
 *                                      rows of (width + 1) / 2 bytes, two
 *                                      4-bit coverages a byte, the left one
 *                                      in the high half)
 *   kern directory: kern table count entries of 8 bytes, u32 offset and
 *   u32 pair count; a kern table: pair count entries of 4 bytes, u8 left
 *   glyph, u8 right glyph, i16 adjustment in font units (2,048 an em),
 *   sorted strictly ascending by (left, right).
 *   make-uifont writes the header, the face table, the kern directory and
 *   tables, then one block per scale (its faces' byte maps and glyph
 *   records, then their bitmaps), so one scale's bytes lie together; the
 *   glyph data spans the blocks. The reader relies on no order: only on
 *   the bounds below.
 * uifont_check validates all of it once, in 64-bit arithmetic, before any
 * glyph is used: every offset and length inside the module, every map
 * entry and kern glyph below the face's glyph count, every glyph's bitmap
 * inside the glyph data, every reserved field 0. After it, drawing needs
 * only the canvas's clip.
 *
 * Drawing (the rules desktop_ref.py repeats): the pen in 1/64 px starts at
 * 0; byte i's glyph g_i sits with its left edge at x + ((pen_i + 32) >> 6)
 * + its x offset and its top at y + baseline + its y offset; then pen +=
 * advance(g_i) + tracking + kern(g_i, g_{i+1}) (kern 0 after the last),
 * kern in 1/64 px = round(units x em64 / 2048) (halves away from zero).
 * A text's width is (pen_n + 32) >> 6 after its n glyphs (pen_0 = 0).
 * Each pixel of coverage q (0-15) is mixed towards the colour by
 * (q x 256 + 7) / 15 (ui_fx.h's ui_mix; q = 15 writes the colour exactly,
 * q = 0 nothing).
 */

#include <stdbool.h>
#include <stdint.h>
#include "kernel/display/font.h"
#include "kernel/display/surface_core.h"

/* 1.6a R2 (the owner's decision, 24 Dec 2026): the interface font's
 * kernel state (257 bytes: the desktop's two faces and fonts, the module's
 * place, the fonts in use) is kept in .data, whose last page has room, not
 * in .bss: in .bss it would push the page-aligned objects after it one
 * page on, and part 5's v1.5 check (.bss at least 130,000 bytes below
 * v1.4's) would fail. The kernel's footprint is the same either way; the
 * values start zero as in .bss. */
#define UIFONT_DATA __attribute__((section(".data")))

#define UIFONT_MODULE_NAME   "madire-ui.font"
#define UIFONT_MAGIC         "MADIREUF"
#define UIFONT_MAJOR         1u
#define UIFONT_MINOR         0u
#define UIFONT_HEADER_SIZE   64u
#define UIFONT_FACE_SIZE     32u
#define UIFONT_GLYPH_SIZE    12u
#define UIFONT_KDIR_SIZE     8u
#define UIFONT_PAIR_SIZE     4u
#define UIFONT_MAX_FACES     32u
#define UIFONT_MAX_GLYPHS    256u
#define UIFONT_MAX_KERN      8u
#define UIFONT_MAX_DIM       128u
#define UIFONT_NO_KERN       0xFFFFu
#define UIFONT_UNITS_PER_EM  2048

enum uifont_status {
    UIFONT_OK,
    UIFONT_NO_MODULE,           /* no module named madire-ui.font */
    UIFONT_BAD_MAGIC,
    UIFONT_BAD_VERSION,
    UIFONT_TRUNCATED,           /* the module is not the size its header gives */
    UIFONT_BAD_HEADER,          /* header size, counts, scales or reserved bytes */
    UIFONT_BAD_CHECKSUM,
    UIFONT_BAD_TABLE,           /* a table out of bounds or inconsistent (detail names it) */
    UIFONT_NO_FACE,             /* the faces asked for are not in the module */
};

/* What uifont_check found, for the log line (uifont_reason). */
struct uifont_check {
    enum uifont_status status;
    uint32_t size;              /* the module's size */
    uint32_t want;              /* the header's total size (UIFONT_TRUNCATED) */
    uint32_t major, minor;      /* the header's version (UIFONT_BAD_VERSION) */
    uint32_t expected, actual;  /* the checksums (UIFONT_BAD_CHECKSUM) */
    const char *table;          /* the table (UIFONT_BAD_TABLE, UIFONT_BAD_HEADER) */
    uint32_t faces;             /* the face count (UIFONT_OK) */
};

/* One face at one scale, as the drawing code reads it (pointers into the
 * module; valid while the module is, which in the kernel is always). */
struct uifont_face {
    const uint8_t *glyphs;      /* glyph count x 12-byte records */
    const uint8_t *map;         /* 256 bytes */
    const uint8_t *data;        /* the glyph data */
    const uint8_t *kern;        /* pair count x 4 bytes, or 0 */
    uint32_t kern_pairs;
    uint32_t glyph_count;
    uint32_t em64;
    int32_t baseline;
    int32_t line_height;
    int32_t tracking;
    uint32_t size, weight, scale;
};

/* A face as a struct font (font.h): f first, so a struct font pointer to
 * it leads back here (uifont_face_of). mono is its monospace partner, the
 * bitmap font of the same scale step (ui_font.h's ui_fonts_mono). */
struct uifont_font {
    struct font f;              /* row_bytes 0, bits 0 */
    const struct uifont_face *face;
    const struct font *mono;
};

/* The face of a font made by uifont_as_font, or 0 for a bitmap font. */
static inline const struct uifont_face *uifont_face_of(const struct font *f)
{
    return f->row_bytes ? 0 : ((const struct uifont_font *)(const void *)f)->face;
}

/* f's monospace partner if f is the interface font, else f itself. */
static inline const struct font *uifont_mono(const struct font *f)
{
    return f->row_bytes ? f : ((const struct uifont_font *)(const void *)f)->mono;
}

/* True if a boot module's name is exactly UIFONT_MODULE_NAME (no prefix
 * match, no NULL). */
bool uifont_claim(const char *name);

/* The claimed module's physical start and size (kernel.c's
 * check_boot_modules records it before the program modules are looked at,
 * so the font is never taken for a program). Only the first is kept:
 * uifont_module_record returns false for any later one. uifont_module is
 * false while none is recorded. */
bool uifont_module_record(uint64_t phys, uint32_t size);
bool uifont_module(uint64_t *phys, uint32_t *size);

/* Checks the whole module (m, size bytes) as the comment above says; the
 * result also in *out. */
enum uifont_status uifont_check(const uint8_t *m, uint32_t size, struct uifont_check *out);

/* The face (size px, weight, scale %) of a module that passed uifont_check;
 * false (and *out unchanged) if it has no such face. */
bool uifont_find(const uint8_t *m, uint32_t size, uint32_t px, uint32_t weight, uint32_t scale,
                 struct uifont_face *out);

/* The check's result as the log line's reason ("bad magic", "version 2.0
 * not supported", ...), into out (at most size bytes, NUL-terminated). */
void uifont_reason(const struct uifont_check *c, char *out, uint32_t size);

/* The pen in 1/64 px after the first n bytes of text (kerning between
 * them, none after the last). */
int64_t uifont_pen(const struct uifont_face *f, const char *text, uint32_t n);

/* One byte's step of the pen in 1/64 px: its glyph's advance and the
 * tracking, plus the kerning towards byte `next` (next < 0: none, the last
 * byte of a text). uifont_pen is the sum of these steps. */
int64_t uifont_advance(const struct uifont_face *f, uint8_t byte, int32_t next);

/* The face as a font (out->f is the struct font to pass around): height
 * its line height, width the digit 0's advance in whole pixels (a
 * representative width for code that needs one; text is measured with
 * ui_draw.h's helpers), row_bytes 0 and no bitmap, mono the bitmap font
 * given (non-zero); face and mono must outlive it. */
void uifont_as_font(const struct uifont_face *face, const struct font *mono, struct uifont_font *out);

/* The first n bytes of text with the face at (x, y): y the line's top; only
 * pixels inside clip are written. */
void uifont_draw(struct surface *s, struct rect clip, const struct uifont_face *f, int32_t x, int32_t y,
                 const char *text, uint32_t n, uint32_t rgb);
/* 1.6a R3: the same at a / 256 (each pixel's coverage, 0 to 256, times a,
 * rounded: (cov a + 128) >> 8; a at least 256 is uifont_draw's picture);
 * never traced (a shadow, not a text pair). */
void uifont_draw_alpha(struct surface *s, struct rect clip, const struct uifont_face *f, int32_t x, int32_t y,
                       const char *text, uint32_t n, uint32_t rgb, int64_t a);

#endif
