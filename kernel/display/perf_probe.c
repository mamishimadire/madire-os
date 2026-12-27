/*
 * The perf probe (1.6a R0); see perf_probe.h. Test boots only (test=perf).
 *
 * 1.6a R1: the drawing operations timed are the toolkit's own (ui_fx.h:
 * ui_fill_alpha, ui_blit_alpha, the corner masks, ui_fill_round_aa,
 * ui_shadow_cdf, ui_shadow, ui_blit_scaled); R0's seven probe-only copies
 * are deleted (the owner's condition on R0's size). What stays probe-only
 * is the App grid's box blur (pp_box, until R4) and the Jelly, Flow and
 * wobbly frame loops (until R6). The operations' and loops' names and
 * lines are R0's, so that R0's checks read R1's figures unchanged.
 */
#include "kernel/display/perf_probe.h"
#include "kernel/display/ui_draw.h"
#include "kernel/display/ui_font_aa.h"
#include "kernel/display/ui_fx.h"
#include "kernel/display/ui_rect.h"
#include "kernel/display/ui_theme.h"
#include "kernel/kprintf.h"
#include "kernel/memory/kmalloc.h"
#include "kernel/proc/fd.h"
#include "kernel/timer.h"

typedef unsigned long long ull;

#define PP_FRAMES_KEPT 1024u
#define PP_WIN_W 720
#define PP_WIN_H 520
#define PP_PANEL_W 560
#define PP_PANEL_H 420
#define PP_BAR_H 58
#define PP_BAR_GAP 14
#define PP_STRONG 143u                  /* a window at Strong: 0.56 (the owner, R0's Q5) */
#define PP_BAR_ALPHA 225u               /* the taskbar at Medium: 0.88 */
#define PP_PANEL_ALPHA 246u             /* the M panel: 0.96 */
#define PP_DIM_ALPHA 102u               /* the App grid's dim over its backdrop */
#define PP_BLUR 40                      /* the window shadow's blur at 100 % (shadow-profile's 80 x 80) */
#define PP_RADII 4
#define PP_MASK_ENTRIES (9 * 9 + 14 * 14 + 16 * 16 + 20 * 20)
#define PP_TICK_WAIT 100u               /* a timed loop waits at most 100 ticks (1 s) for the next tick:
                                           a late tick under TCG never counts as stopped */
#define PP_DRAG_STEPS 16
#define PP_DRAG_DX 32
#define PP_JELLY_TICKS 54u              /* 540 ms */
#define PP_FLOW_TICKS 36u               /* 360 ms (the owner, R0's Q6) */
#define PP_BANDS 8

/* Built for size (R0's size limit, the owner's STOP line), except every
 * function with a per-pixel loop (PP_HOT), which keeps the kernel's -O2,
 * so that the figures stay those of code built as R1's will be. */
#pragma GCC optimize("Os")
#define PP_HOT __attribute__((noinline, optimize("O2")))
#define PP_COLD __attribute__((noinline))

static const int32_t pp_radius[PP_RADII] = { 9, 14, 16, 20 };

/* Jelly's damped spring (about 8 % overshoot, settled at 540 ms), Q16, at
 * 27 equal steps; and a sine for the rows' bend, x 256, 16 steps. */
static const int32_t pp_spring[28] = {
    0, 1654, 5956, 12020, 19103, 26603, 34052, 41105, 47524, 53164, 57952, 61877, 64972, 67300,
    68946, 70007, 70580, 70764, 70649, 70317, 69841, 69280, 68683, 68087, 67522, 67006, 66551, 65536,
};
static const int32_t pp_sine[16] = { 0, 98, 181, 237, 256, 237, 181, 98, 0, -98, -181, -237, -256, -237, -181, -98 };

struct pp {
    const struct perf_env *e;
    struct surface *s;
    struct ui_canvas c;                 /* the back buffer, clipped to the screen */
    struct rect screen, win;            /* the screen; the window's place, centred in the work area */
    uint64_t per;                       /* TSC cycles per tick */
    uint32_t *wpix;                     /* the window's picture, PP_WIN_W x PP_WIN_H */
    struct surface wsurf, psurf;        /* the window's and the panel's pictures as surfaces */
    uint32_t *blur_a, *blur_b;          /* bw x bh each */
    int32_t bw, bh;
    struct ui_fx fx, *desk_fx;          /* the probe's corner masks; the desktop's effects */
    uint16_t *masks;                    /* PP_MASK_ENTRIES */
    uint64_t *frames;                   /* a loop's frames, TSC cycles */
    int64_t sink;                       /* shadow-profile's sums (kept, so they are computed) */
    uint32_t ops, loops, k;             /* k: the radius or the pass an operation uses */
    const struct font *text_aa;         /* 1.6a R2: the interface font's regular, or 0 */
    const struct font *text_bitmap;     /* 1.6a R2: the bitmap font of the same step */
    bool frost_on;                      /* 1.6a R4-2: the frosted copy built (frost-build, frost-rows) */
    uint32_t mag;                       /* 1.6a R4-2c: magnify-step's repetitions (the tile alternates) */
};

struct pp_loop {
    uint64_t t0, n, lo, hi;
};

typedef void (*pp_fn)(struct pp *p);

/* ---- Helpers ---- */

static inline uint32_t *pp_row(const struct surface *s, int32_t y)
{
    return (uint32_t *)(void *)(s->pixels + (uint64_t)(uint32_t)y * s->pitch);
}

static struct rect pp_on_screen(const struct pp *p, struct rect r)
{
    return ui_rect_intersect(r, p->screen);
}

static int32_t pp_lerp(int32_t a, int32_t b, int64_t t)     /* t in Q16 (may pass 65536) */
{
    return (int32_t)(a + (((int64_t)b - a) * t >> 16));
}

static struct rect pp_lerp_rect(struct rect a, struct rect b, int64_t t)
{
    return (struct rect){ pp_lerp(a.x, b.x, t), pp_lerp(a.y, b.y, t), pp_lerp(a.w, b.w, t), pp_lerp(a.h, b.h, t) };
}

static struct rect pp_grow(struct rect r, int32_t left, int32_t top, int32_t right, int32_t bottom)
{
    return (struct rect){ r.x - left, r.y - top, r.w + left + right, r.h + top + bottom };
}

/* The rectangle a window at r damages with its shadow. */
static struct rect pp_with_shadow(const struct pp *p, struct rect r)
{
    return ui_rect_union(r, ui_shadow_extent(r, &ui_shadow_window, p->e->scale));
}

static void pp_sort(uint64_t *v, uint32_t n)
{
    for (uint32_t i = 1; i < n; i++) {
        uint64_t x = v[i];
        uint32_t j = i;
        for (; j > 0 && v[j - 1] > x; j--)
            v[j] = v[j - 1];
        v[j] = x;
    }
}

static ull pp_us(const struct pp *p, uint64_t cycles)
{
    return (ull)fd_cycles_us(cycles, p->per);
}

/* ---- The toolkit's operations, as the probe calls them ---- */

/* The back buffer's canvas clipped to clip and the screen. */
static struct ui_canvas pp_clip(const struct pp *p, struct rect clip)
{
    struct ui_canvas c = p->c;
    c.clip = pp_on_screen(p, clip);
    return c;
}

/* Rows row0 to row1 of the window's picture, its top-left at (x, y),
 * inside clip (ui_blit_alpha; a = 256: copied, else mixed at a). */
static void pp_draw_rows(struct pp *p, int32_t x, int32_t y, int32_t row0, int32_t row1, struct rect clip,
                         uint32_t a)
{
    struct surface band;
    if (row1 <= row0 || !surface_init(&band, p->wpix + (int64_t)row0 * PP_WIN_W, PP_WIN_W,
                                      (uint32_t)(row1 - row0), PP_WIN_W * 4u, 4))
        return;
    struct ui_canvas c = pp_clip(p, clip);
    ui_blit_alpha(&c, (struct rect){ x, y + row0, PP_WIN_W, row1 - row0 }, &band, a);
}

static void pp_draw_win(struct pp *p, struct rect at, struct rect clip, uint32_t a)
{
    pp_draw_rows(p, at.x, at.y, 0, PP_WIN_H, clip, a);
}

/* Row `sy` of the window's picture scaled into w pixels from (x0, y),
 * inside clip (ui_blit_scaled). */
static void pp_span(struct pp *p, int32_t x0, int32_t y, int32_t w, int32_t sy, struct rect clip)
{
    if (w <= 0)
        return;
    struct ui_canvas c = pp_clip(p, clip);
    ui_blit_scaled(&c, (struct rect){ x0, y, w, 1 }, &p->wsurf, (struct rect){ 0, sy, PP_WIN_W, 1 });
}

/* rgb filled into r with smooth corners of radius pp_radius[k], from the
 * probe's own masks (ui_fill_round_aa). */
static void pp_round_fill(struct pp *p, struct rect r, uint32_t k, uint32_t rgb)
{
    ui_fx_use(&p->fx);
    ui_fill_round_aa(&p->c, r, pp_radius[k], rgb, 256);
    ui_fx_use(p->desk_fx);
}

/* The probe's four masks built (before the round-aa operations). */
static PP_COLD void pp_masks_ready(struct pp *p)
{
    ui_fx_init(&p->fx, p->masks, PP_MASK_ENTRIES, 0, 0);
    ui_fx_use(&p->fx);
    for (uint32_t k = 0; k < PP_RADII; k++)
        (void)ui_fx_corner(pp_radius[k], 0, 0);
    ui_fx_use(p->desk_fx);
}

/* The window shadow of a window at w (radius 14 dp), inside clip
 * (ui_shadow). */
static void pp_shadow(struct pp *p, struct rect w, struct rect clip)
{
    struct ui_canvas c = pp_clip(p, clip);
    ui_shadow(&c, w, ui_px(14, p->e->scale), &ui_shadow_window, p->e->scale);
}

/* One box pass of radius 2 over a rows x cols grid of the blur buffers,
 * along rows (stride 1) or columns (stride bw), from `from` into `to`. */
static PP_HOT void pp_box(const struct pp *p, const uint32_t *from, uint32_t *to, bool along_rows)
{
    int32_t lines = along_rows ? p->bh : p->bw, len = along_rows ? p->bw : p->bh;
    int32_t step = along_rows ? 1 : p->bw, next = along_rows ? p->bw : 1;
    for (int32_t l = 0; l < lines; l++) {
        const uint32_t *f = from + (int64_t)l * next;
        uint32_t *t = to + (int64_t)l * next;
        uint32_t r = 0, g = 0, b = 0;
        for (int32_t i = -2; i <= 2; i++) {
            uint32_t v = f[(int64_t)(i < 0 ? 0 : i) * step];
            r += v >> 16 & 0xFF;
            g += v >> 8 & 0xFF;
            b += v & 0xFF;
        }
        for (int32_t i = 0; i < len; i++) {
            t[(int64_t)i * step] = (r * 13108u >> 16) << 16 | (g * 13108u >> 16) << 8 | (b * 13108u >> 16);
            int32_t out = i - 2 < 0 ? 0 : i - 2, in = i + 3 >= len ? len - 1 : i + 3;
            uint32_t vo = f[(int64_t)out * step], vi = f[(int64_t)in * step];
            r += (vi >> 16 & 0xFF) - (vo >> 16 & 0xFF);
            g += (vi >> 8 & 0xFF) - (vo >> 8 & 0xFF);
            b += (vi & 0xFF) - (vo & 0xFF);
        }
    }
}

/* ---- The operations timed (each: one repetition) ---- */

static void pp_do_redraw(struct pp *p)
{
    p->e->compose_full();
}

static void pp_do_present(struct pp *p)
{
    p->e->present(p->screen);
}

/* 1.6a R4-2: the frosted copy built again (once at the desktop's start;
 * R5 again on a wallpaper or scale change), and a 720 x 520 window's rows
 * read through what windows are mixed over (a translucent window's extra
 * work a frame over the plain wallpaper's rows). */
static void pp_do_frost_build(struct pp *p)
{
    p->sink += p->e->frost_build ? p->e->frost_build() : 0;
}

static PP_HOT void pp_do_frost_rows(struct pp *p)
{
    struct ui_backdrop bdm;
    const struct ui_backdrop *bd = p->e->backdrop ? p->e->backdrop(&bdm) : 0;
    if (!bd)
        return;
    struct rect r = ui_rect_intersect(p->win, (struct rect){ 0, 0, bd->w, bd->h });
    for (int32_t y = r.y; y < r.y + r.h; y++)
        p->sink += bd->row(bd, y, r.x, r.x + r.w)[0];
}

/* 1.6a R4-2c: one magnify step: the taskbar's magnify moved to the first
 * tile, then (the next repetition) the second, and only its damage (the
 * bar's extents before and after) composed and presented, as the desktop
 * does for a step (on test boots the whole change at once: the step's
 * largest damage). */
static PP_HOT void pp_do_magnify_step(struct pp *p)
{
    struct rect d = { 0, 0, 0, 0 };
    if (!p->e->dock_step((int32_t)(p->mag++ & 1u), &d))
        return;
    d = pp_on_screen(p, d);
    p->e->below(d, (struct rect){ 0, 0, 0, 0 });
    p->e->above(d);
    p->e->present(d);
}

/* 1.6a R4-3: the App grid opened and the whole screen composed and
 * presented (its dimmed backdrop, its tiles, the taskbar over it), then
 * closed again (closing only drops the flag: nothing is composed). */
static PP_HOT void pp_do_appgrid_open(struct pp *p)
{
    p->e->grid(true);
    p->e->compose_full();
    p->e->grid(false);
}

/* 1.6a R2: the text ops' fonts, from the desktop (0: that op skipped). */
static const struct font *pp_font_aa UIFONT_DATA, *pp_font_bitmap UIFONT_DATA;

void perf_probe_fonts(const struct font *aa, const struct font *bitmap)
{
    pp_font_aa = aa && uifont_face_of(aa) ? aa : 0;
    pp_font_bitmap = bitmap && !uifont_face_of(bitmap) ? bitmap : 0;
}

/* 1.6a R2: one line of 60 characters (a Files row's worth) drawn on the
 * back buffer, in the interface font's 13/400 and in the bitmap font. */
static const char pp_line[] = "Documents  Pictures  report-2026.txt  Readme.md  Music  Wave";
_Static_assert(sizeof(pp_line) == 61, "the text ops' line is 60 characters");

static PP_HOT void pp_do_text_aa(struct pp *p)
{
    ui_text(&p->c, p->text_aa, 24, 24, pp_line, ui_col(UI_C_TEXT));
}

static PP_HOT void pp_do_text_bitmap(struct pp *p)
{
    ui_text(&p->c, p->text_bitmap, 24, 24 + 2 * (int32_t)p->text_bitmap->height, pp_line, ui_col(UI_C_TEXT));
}

static struct rect pp_bar(const struct pp *p)
{
    return (struct rect){ 0, p->screen.h - PP_BAR_GAP - PP_BAR_H, p->screen.w, PP_BAR_H };
}

static struct rect pp_centred(const struct pp *p, int32_t w, int32_t h)
{
    return (struct rect){ (p->screen.w - w) / 2, (p->screen.h - h) / 2, w, h };
}

static void pp_do_alpha_strip(struct pp *p)
{
    ui_fill_alpha(&p->c, pp_bar(p), ui_col(UI_C_SURFACE_BAR), PP_BAR_ALPHA);
}

static void pp_do_alpha_panel(struct pp *p)
{
    ui_fill_alpha(&p->c, pp_centred(p, PP_PANEL_W, PP_PANEL_H), ui_col(UI_C_SURFACE), PP_PANEL_ALPHA);
}

static void pp_do_blit_panel(struct pp *p)
{
    ui_blit_alpha(&p->c, pp_centred(p, PP_PANEL_W, PP_PANEL_H), &p->psurf, PP_PANEL_ALPHA);
}

/* Corner mask k built from nothing (each repetition starts the probe's
 * masks again): R x R coverages of 16 x 16 samples each. */
static void pp_do_mask(struct pp *p)
{
    ui_fx_init(&p->fx, p->masks, PP_MASK_ENTRIES, 0, 0);
    ui_fx_use(&p->fx);
    (void)ui_fx_corner(pp_radius[p->k], 0, 0);
    ui_fx_use(p->desk_fx);
}

static void pp_do_round_tiles9(struct pp *p)
{
    struct rect bar = pp_bar(p);
    for (int32_t i = 0; i < 8; i++)
        pp_round_fill(p, (struct rect){ bar.x + 200 + i * 42, bar.y + 12, 34, 34 }, 0, ui_col(UI_C_ACCENT));
}

static void pp_do_round_window(struct pp *p)
{
    pp_round_fill(p, p->win, 1, ui_col(UI_C_SURFACE_WINDOW));
}

static void pp_do_round_bar(struct pp *p)
{
    struct rect bar = pp_bar(p);
    pp_round_fill(p, (struct rect){ (p->screen.w - 600) / 2, bar.y, 600, PP_BAR_H }, 2, ui_col(UI_C_SURFACE_BAR));
}

static void pp_do_round_grid(struct pp *p)
{
    struct rect g = pp_centred(p, 6 * 120, 4 * 120);
    for (int32_t i = 0; i < 24; i++)
        pp_round_fill(p, (struct rect){ g.x + (i % 6) * 120 + 12, g.y + (i / 6) * 120 + 12, 96, 96 }, 3,
                      ui_col(UI_C_ACCENT_DEEP));
}

/* The shadow's profile at both axes of a 40 px blur, 80 pixel centres
 * each (ui_shadow_cdf; R1's profile is a table, so this times its
 * lookups). */
static void pp_do_shadow_profile(struct pp *p)
{
    int64_t sum = 0;
    for (int32_t i = 0; i < 2 * PP_BLUR; i++) {
        int64_t d = (int64_t)i * 256 + 128 - PP_BLUR * 256;
        sum += ui_shadow_cdf(d, PP_BLUR) + ui_shadow_cdf(-d, PP_BLUR);
    }
    p->sink += sum;
}

static void pp_do_shadow(struct pp *p)
{
    pp_shadow(p, p->win, p->screen);
}

static const struct rect pp_none = { 0, 0, 0, 0 };     /* 1.6a R3: no occluder */

static void pp_do_recompose_strong(struct pp *p)
{
    p->e->below(p->win, pp_none);           /* at Strong: mixed with the layers below */
    pp_draw_win(p, p->win, p->win, PP_STRONG);
    p->e->above(p->win);
    p->e->present(p->win);
}

/* The back buffer 4x smaller (a 4 x 4 average), then 3 box passes along
 * rows and 3 along columns. */
static PP_HOT void pp_do_blur_snapshot(struct pp *p)
{
    for (int32_t by = 0; by < p->bh; by++)
        for (int32_t bx = 0; bx < p->bw; bx++) {
            uint32_t r = 0, g = 0, b = 0;
            for (int32_t y = 0; y < 4; y++) {
                const uint32_t *s = pp_row(p->s, by * 4 + y) + bx * 4;
                for (int32_t x = 0; x < 4; x++) {
                    r += s[x] >> 16 & 0xFF;
                    g += s[x] >> 8 & 0xFF;
                    b += s[x] & 0xFF;
                }
            }
            p->blur_a[by * p->bw + bx] = (r >> 4) << 16 | (g >> 4) << 8 | (b >> 4);
        }
    for (int32_t pass = 0; pass < 3; pass++) {
        pp_box(p, p->blur_a, p->blur_b, true);
        pp_box(p, p->blur_b, p->blur_a, false);
    }
}

/* The blurred picture drawn back over the whole screen (nearest, 4x),
 * dimmed, and presented: the App grid's backdrop in one frame. */
static PP_HOT void pp_do_blur_backdrop(struct pp *p)
{
    uint32_t dim = ui_col(UI_C_BG_DEEP);
    for (int32_t y = 0; y < p->bh * 4; y++) {
        const uint32_t *s = p->blur_a + (y >> 2) * p->bw;
        uint32_t *d = pp_row(p->s, y);
        for (int32_t x = 0; x < p->bw * 4; x++)
            d[x] = ui_mix(s[x >> 2], dim, PP_DIM_ALPHA);
    }
    p->e->present(p->screen);
}

/* ---- Timing ---- */

static PP_COLD void pp_op(struct pp *p, const char *name, const char *dims, bool ok, pp_fn fn)
{
    p->ops++;
    if (!ok) {
        klogf("perf: %s %s skipped (no memory)\n", name, dims);
        return;
    }
    uint64_t v[PERF_REPS];
    for (uint32_t i = 0; i < PERF_REPS; i++) {
        uint64_t t0 = fd_tsc();
        fn(p);
        v[i] = fd_tsc() - t0;
    }
    pp_sort(v, PERF_REPS);
    klogf("perf: %s %s: %u reps, min %llu us, median %llu us, max %llu us\n", name, dims, PERF_REPS,
          pp_us(p, v[0]), pp_us(p, v[PERF_REPS / 2]), pp_us(p, v[PERF_REPS - 1]));
}

static void pp_loop_begin(struct pp_loop *l)
{
    l->n = 0;
    l->lo = ~0ull;
    l->hi = 0;
    l->t0 = fd_tsc();
}

static void pp_loop_frame(struct pp *p, struct pp_loop *l, uint64_t cycles)
{
    if (l->n < PP_FRAMES_KEPT)
        p->frames[l->n] = cycles;
    if (cycles < l->lo)
        l->lo = cycles;
    if (cycles > l->hi)
        l->hi = cycles;
    l->n++;
}

static PP_COLD void pp_loop_end(struct pp *p, struct pp_loop *l, const char *name, const char *dims,
                                const char *label)
{
    uint64_t ms = pp_us(p, fd_tsc() - l->t0) / 1000u;
    uint32_t kept = l->n < PP_FRAMES_KEPT ? (uint32_t)l->n : PP_FRAMES_KEPT;
    pp_sort(p->frames, kept);
    uint64_t fps10 = ms ? l->n * 10000u / ms : 0;
    klogf("perf: %s %s %s: %llu frames in %llu ms, %llu.%llu fps; frame min %llu us, median %llu us, max %llu us\n",
          name, dims, label, (ull)l->n, (ull)ms, (ull)(fps10 / 10), (ull)(fps10 % 10), pp_us(p, l->lo),
          pp_us(p, kept ? p->frames[kept / 2] : 0), pp_us(p, l->hi));
}

/* One frame of a moving window: d recomposed with what draw() puts
 * between the layers below and above it, then presented. 1.6a R3: the
 * layers below only around occ, the part the frame then covers with solid
 * pixels (the desktop's rule, compositor.h's comp_occlude; empty: none). */
static void pp_frame_begin(struct pp *p, struct rect d, struct rect occ)
{
    p->e->below(d, occ);
}

/* 1.6a R3: the occluder of a drag frame drawn opaque (a = 256): the
 * window's rows without the 14 dp corner rows, as the desktop takes a
 * window's (desk_occlude); wobbly (bands > 1, each band lag * k /
 * (bands - 1) to the left): only the columns every band covers. At Strong
 * (a < 256) the window mixes with the layers below: none. */
static struct rect pp_drag_occ(const struct pp *p, struct rect r, uint32_t a, int32_t lag)
{
    int32_t R = ui_px(14, p->e->scale);
    if (a < 256u || r.w - lag <= 0 || r.h - 2 * R <= 0)
        return pp_none;
    return (struct rect){ r.x, r.y + R, r.w - lag, r.h - 2 * R };
}

static void pp_frame_end(struct pp *p, struct rect d)
{
    p->e->above(d);
    p->e->present(d);
}

enum pp_mode { PP_DRAG, PP_JELLY, PP_FLOW };

/* e) and f): one frame loop; each frame damages the old and new places
 * (with the shadow band), recomposes the layers below, draws, recomposes
 * the layers above and presents.
 * - PP_DRAG: the window dragged in PP_DRAG_STEPS steps of PP_DRAG_DX
 *   across the screen with its shadow, opaque or at Strong (bands 1), or
 *   wobbly (PP_BANDS row bands, each lagging by its distance from the grab
 *   point, the top).
 * - PP_JELLY (time-based, at most one frame per 10 ms tick, as R6 will
 *   step it: the frames per second are those R6 would reach): the
 *   window to the work area along the spring, its rows bent by the sine
 *   while it overshoots, with its shadow; 540 ms.
 * - PP_FLOW (time-based): each row scaled and moved toward the taskbar
 *   tile, the lower rows ahead (one nearest span per row); 360 ms.
 * 1.6a R1 (R0's LOW 1): a timed loop waits for the next tick at most
 * PP_TICK_WAIT ticks' worth of TSC cycles; if the timer has stopped, it
 * logs "perf: <loop> skipped (timer stopped)" and returns. */
static PP_COLD void pp_frames_loop(struct pp *p, const char *name, enum pp_mode mode, uint32_t a, int32_t bands)
{
    p->loops++;
    struct pp_loop l;
    bool flow = mode == PP_FLOW, timed = mode != PP_DRAG;
    const char *label = !timed ? "16 steps" : flow ? "360 ms" : "540 ms";
    uint64_t dur = flow ? PP_FLOW_TICKS : PP_JELLY_TICKS, start = timer_ticks();
    struct rect from = p->win, to = flow ? p->e->tile : p->e->work;
    if (!timed)
        from = (struct rect){ 16, p->e->work.y + 40, PP_WIN_W, PP_WIN_H };
    struct rect prev = from;
    int32_t lag = bands > 1 ? PP_DRAG_DX - 4 : 0;
    uint64_t last = ~0ull;
    pp_loop_begin(&l);
    for (uint64_t i = 0;; i++) {
        uint64_t el = i;
        if (timed) {
            uint64_t deadline = fd_tsc() + PP_TICK_WAIT * p->per;
            while ((el = timer_ticks() - start) == last) {  /* at most one frame per tick, as R6 steps an animation */
                if (fd_tsc() > deadline) {
                    klogf("perf: %s 720x520 %s skipped (timer stopped)\n", name, label);
                    return;
                }
            }
            if (el > dur)
                el = dur;
            last = el;
        }
        uint64_t t0 = fd_tsc();
        int64_t t = 0, tmax = 0;
        int32_t bend = 0;
        struct rect r = from, box;
        if (!timed) {
            r.x = from.x + (int32_t)i * PP_DRAG_DX;
            box = pp_with_shadow(p, pp_grow(r, lag, 0, 0, 0));
        } else {
            if (flow) {
                t = (int64_t)(el * 65536u / dur);
                t = t * t >> 16;                                 /* ease in */
                tmax = t * 3 / 2 > 65536 ? 65536 : t * 3 / 2;
            } else {
                uint64_t pos = el * 27u * 256u / dur;            /* the table's place, x 256 */
                uint32_t k = (uint32_t)(pos >> 8), f = (uint32_t)(pos & 0xFF);
                t = k >= 27 ? pp_spring[27] : pp_spring[k] + (((int64_t)pp_spring[k + 1] - pp_spring[k]) * f >> 8);
            }
            r = pp_lerp_rect(from, to, t);
            if (flow) {
                struct rect b = pp_lerp_rect(from, to, tmax);
                box = ui_rect_union(r, (struct rect){ b.x, r.y, b.w, r.h });
            } else {
                bend = t > 65536 ? (int32_t)((t - 65536) * r.w >> 18) : 0;
                box = pp_grow(pp_with_shadow(p, r), bend, 0, bend, 0);
            }
        }
        struct rect d = pp_on_screen(p, ui_rect_union(prev, box));
        pp_frame_begin(p, d, timed ? pp_none : pp_drag_occ(p, r, a, lag));
        if (!flow)
            pp_shadow(p, r, d);
        if (!timed) {
            for (int32_t k = 0; k < bands; k++)
                pp_draw_rows(p, r.x - (bands > 1 ? lag * k / (bands - 1) : 0), r.y, k * PP_WIN_H / bands,
                             (k + 1) * PP_WIN_H / bands, d, a);
        } else {
            for (int32_t j = 0; j < r.h; j++) {
                int32_t sy = j * PP_WIN_H / r.h;
                if (flow) {
                    int64_t tr = t * (2 * (int64_t)r.h + j) / (2 * (int64_t)r.h);
                    if (tr > 65536)
                        tr = 65536;
                    int32_t wr = pp_lerp(from.w, to.w, tr);
                    int32_t cx = pp_lerp(from.x + from.w / 2, to.x + to.w / 2, tr);
                    pp_span(p, cx - wr / 2, r.y + j, wr, sy, d);
                } else {
                    pp_span(p, r.x + bend * pp_sine[(j * 16 / r.h) & 15] / 256, r.y + j, r.w, sy, d);
                }
            }
        }
        pp_frame_end(p, d);
        prev = box;
        pp_loop_frame(p, &l, fd_tsc() - t0);
        if (timed ? el >= dur : i + 1 >= PP_DRAG_STEPS)
            break;
    }
    pp_loop_end(p, &l, name, "720x520", label);
}

/* ---- The run ---- */

static void *pp_alloc(uint64_t bytes)
{
    return bytes <= 0xFFFFFFFFu ? kmalloc((uint32_t)bytes) : 0;
}

/* The window's picture: its title band, its body, rows of "text". */
static PP_COLD void pp_paint_pictures(struct pp *p)
{
    uint32_t bar = ui_col(UI_C_SURFACE_BAR), body = ui_col(UI_C_SURFACE_WINDOW), text = ui_col(UI_C_TEXT_MUTED);
    for (int32_t y = 0; y < PP_WIN_H; y++)
        for (int32_t x = 0; x < PP_WIN_W; x++)
            p->wpix[y * PP_WIN_W + x] = y < 32 ? bar : (y % 24 < 14 && x % 9 < 6 && x > 24) ? text : body;
    uint32_t a = ui_col(UI_C_SURFACE), b = ui_col(UI_C_ACCENT), *panel = (uint32_t *)(void *)p->psurf.pixels;
    for (int32_t y = 0; y < PP_PANEL_H; y++)
        for (int32_t x = 0; x < PP_PANEL_W; x++)
            panel[y * PP_PANEL_W + x] = ui_mix(a, b, x * 256 / PP_PANEL_W);
}

/* The operations, in their order: name, dimensions, the repetition, whether
 * it needs the scratch block, the corner mask it builds. */
struct pp_opdef {
    const char *name, *dims;
    pp_fn fn;
    bool scratch;
    uint8_t k;
};
static const struct pp_opdef pp_ops[] = {
    { "redraw-desktop", "1024x768", pp_do_redraw, false, 0 },
    { "redraw-files", "1024x768", pp_do_redraw, false, 0 },
    { "present", "1024x768", pp_do_present, false, 0 },
    { "text-aa-line", "60-chars", pp_do_text_aa, false, 0 },          /* 1.6a R2 */
    { "text-bitmap-line", "60-chars", pp_do_text_bitmap, false, 0 },  /* 1.6a R2 */
    { "alpha-fill-strip", "1024x58", pp_do_alpha_strip, false, 0 },
    { "alpha-fill-panel", "560x420", pp_do_alpha_panel, false, 0 },
    { "alpha-blit-panel", "560x420", pp_do_blit_panel, true, 0 },
    { "round-mask-r9", "9x9", pp_do_mask, true, 0 },
    { "round-mask-r14", "14x14", pp_do_mask, true, 1 },
    { "round-mask-r16", "16x16", pp_do_mask, true, 2 },
    { "round-mask-r20", "20x20", pp_do_mask, true, 3 },
    { "round-aa-r9", "34x34x8", pp_do_round_tiles9, true, 0 },
    { "round-aa-r14", "720x520", pp_do_round_window, true, 0 },
    { "round-aa-r16", "600x58", pp_do_round_bar, true, 0 },
    { "round-aa-r20", "96x96x24", pp_do_round_grid, true, 0 },
    { "shadow-profile", "80x80", pp_do_shadow_profile, true, 0 },
    { "shadow-9slice", "720x520", pp_do_shadow, true, 0 },
    { "recompose-strong", "720x520", pp_do_recompose_strong, true, 0 },
    { "frost-build", "1024x768", pp_do_frost_build, false, 0 },       /* 1.6a R4-2 */
    { "frost-rows", "720x520", pp_do_frost_rows, false, 0 },          /* 1.6a R4-2 */
    { "magnify-step", "two-tiles", pp_do_magnify_step, false, 0 },    /* 1.6a R4-2c */
    { "appgrid-open", "1024x768", pp_do_appgrid_open, false, 0 },     /* 1.6a R4-3 */
    { "blur-snapshot", "1024x768", pp_do_blur_snapshot, true, 0 },
    { "blur-backdrop", "1024x768", pp_do_blur_backdrop, true, 0 },
};
#define PP_OPS (sizeof(pp_ops) / sizeof(pp_ops[0]))

/* e) the window dragged opaque and at Strong; f) Jelly maximise, Flow
 * minimise, a wobbly drag. Each logs "skipped (no memory)" without the
 * scratch block. */
static PP_COLD void pp_loops(struct pp *p, bool ok)
{
    static const char *const names[5] = { "drag-opaque 720x520 16 steps", "drag-strong 720x520 16 steps",
                                          "jelly-maximise 720x520 540 ms", "flow-minimise 720x520 360 ms",
                                          "wobbly-drag 720x520 16 steps" };
    if (!ok) {
        for (uint32_t i = 0; i < 5; i++) {
            p->loops++;
            klogf("perf: %s skipped (no memory)\n", names[i]);
        }
        return;
    }
    pp_frames_loop(p, "drag-opaque", PP_DRAG, 256u, 1);
    pp_frames_loop(p, "drag-strong", PP_DRAG, PP_STRONG, 1);
    pp_frames_loop(p, "jelly-maximise", PP_JELLY, 256u, 1);
    pp_frames_loop(p, "flow-minimise", PP_FLOW, 256u, 1);
    pp_frames_loop(p, "wobbly-drag", PP_DRAG, 256u, PP_BANDS);
}

PP_COLD void perf_probe_run(const struct perf_env *e)
{
    struct pp pp, *p = &pp;
    struct surface *s = e->back;        /* never NULL: desk_begin runs only with a back buffer */
    if (s->bytes_per_pixel != 4) {
        klogf("perf: the back buffer has %u bytes per pixel (4 needed); nothing measured\n",
              s->bytes_per_pixel);
        return;
    }
    uint64_t spent = 0, tick0 = timer_ticks();
    p->e = e;
    p->s = s;
    p->screen = (struct rect){ 0, 0, (int32_t)s->width, (int32_t)s->height };
    p->win = (struct rect){ e->work.x + (e->work.w - PP_WIN_W) / 2, e->work.y + (e->work.h - PP_WIN_H) / 2,
                            PP_WIN_W, PP_WIN_H };
    p->per = fd_tsc_per_tick(&spent);
    if (!p->per) {
        klogf("perf: calibration failed (0 TSC cycles per tick); nothing measured\n");
        return;
    }
    klogf("perf: start %ux%ux32 scale %u %%: tsc_per_tick %llu over %llu ticks; %u repetitions per operation\n",
          s->width, s->height, e->scale * 25, (ull)p->per, (ull)spent, PERF_REPS);
    p->ops = p->loops = p->k = 0;
    p->mag = 0;                         /* 1.6a R4-2c: the first step to tile 0 */
    p->sink = 0;
    p->bw = (int32_t)s->width / 4;
    p->bh = (int32_t)s->height / 4;
    ui_canvas_init(&p->c, s);
    p->desk_fx = ui_fx_current();
    p->text_aa = pp_font_aa;            /* 1.6a R2: the text ops' fonts (perf_probe_fonts) */
    p->text_bitmap = pp_font_bitmap;
    p->frost_on = e->frost && e->frost_build && e->backdrop;
    /* One scratch block, carved: the pictures, the blur buffers, the
     * frames and the probe's corner masks. */
    uint64_t blur_px = (uint64_t)p->bw * (uint64_t)p->bh;
    uint64_t bytes = ((uint64_t)PP_WIN_W * PP_WIN_H + (uint64_t)PP_PANEL_W * PP_PANEL_H + 2 * blur_px) * 4 +
                     (uint64_t)PP_FRAMES_KEPT * 8 + (uint64_t)PP_MASK_ENTRIES * 2;
    uint8_t *mem = pp_alloc(bytes), *m = mem;
    bool ok = mem != 0;
    if (ok) {
        p->wpix = (uint32_t *)(void *)m;
        m += (uint64_t)PP_WIN_W * PP_WIN_H * 4;
        uint8_t *panel = m;
        m += (uint64_t)PP_PANEL_W * PP_PANEL_H * 4;
        p->blur_a = (uint32_t *)(void *)m;
        m += blur_px * 4;
        p->blur_b = (uint32_t *)(void *)m;
        m += blur_px * 4;
        p->frames = (uint64_t *)(void *)m;
        m += (uint64_t)PP_FRAMES_KEPT * 8;
        p->masks = (uint16_t *)(void *)m;
        ok = surface_init(&p->wsurf, p->wpix, PP_WIN_W, PP_WIN_H, PP_WIN_W * 4u, 4) &&
             surface_init(&p->psurf, panel, PP_PANEL_W, PP_PANEL_H, PP_PANEL_W * 4u, 4);
        if (ok)
            pp_paint_pictures(p);
    }
    uint32_t heap_kib = kheap_stats()->arena_bytes / 1024u;

    /* a)-e): the operations in their order (b) alpha, c) the corner masks
     * then the shapes, d) the shadow's profile then the shadow, e) the
     * window at Strong recomposed); a) with Files opened after the first;
     * e) and f)'s frame loops before g)'s blur. */
    for (uint32_t i = 0; i < PP_OPS; i++) {
        const struct pp_opdef *o = &pp_ops[i];
        if (i == 1) {
            e->files_open();
            e->compose_full();
        }
        if (i == PP_OPS - 2)
            pp_loops(p, ok);
        if (o->fn == pp_do_round_tiles9 && ok)
            pp_masks_ready(p);
        if ((o->fn == pp_do_frost_build || o->fn == pp_do_frost_rows) && !p->frost_on) {
            p->ops++;                   /* 1.6a R4-2: the frosted copy off at this boot */
            klogf("perf: %s %s skipped (frosted copy off)\n", o->name, o->dims);
            continue;
        }
        if (o->fn == pp_do_magnify_step && !e->dock_step) {
            p->ops++;                   /* 1.6a R4-2c: no dock at this boot */
            klogf("perf: %s %s skipped (no dock)\n", o->name, o->dims);
            continue;
        }
        if (o->fn == pp_do_appgrid_open && !e->grid) {
            p->ops++;                   /* 1.6a R4-3: no App grid at this boot */
            klogf("perf: %s %s skipped (no App grid)\n", o->name, o->dims);
            continue;
        }
        if ((o->fn == pp_do_text_aa && !p->text_aa) || (o->fn == pp_do_text_bitmap && !p->text_bitmap)) {
            p->ops++;                   /* 1.6a R2: no such font at this boot */
            klogf("perf: %s %s skipped (no %s font)\n", o->name, o->dims,
                  o->fn == pp_do_text_aa ? "interface" : "bitmap");
            continue;
        }
        p->k = o->k;
        pp_op(p, o->name, o->dims, ok || !o->scratch, o->fn);
    }

    kfree(mem);
    klogf("perf: total %llu ticks, heap arena %u KiB\n", (ull)(timer_ticks() - tick0), heap_kib);
    klogf("perf: done: %u operations, %u frame loops\n", p->ops, p->loops);     /* the tests' exact wait line */
}
