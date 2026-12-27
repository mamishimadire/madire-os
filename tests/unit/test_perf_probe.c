/* Unit tests for kernel/display/perf_probe.c (1.6a R1; docs/plans/1.6.md,
 * the R1 row): the probe itself, built on the host with its kernel calls
 * stubbed (klogf into a buffer, kmalloc from malloc, a fake TSC and a fake
 * PIT tick), drawing with the toolkit's real operations (ui_fx.c).
 *   1. The bytes-per-pixel guard (R0-m7, automated): an 800x600 back
 *      buffer at 3 bytes per pixel gives the "3 bytes per pixel (4
 *      needed); nothing measured" line alone, calls none of the desktop's
 *      layers and leaves the buffer and the canary after it untouched.
 *   2. The bounded tick wait (R0's LOW 1): with a timer that never moves
 *      after the calibration, each timed loop (Jelly, Flow) logs
 *      "skipped (timer stopped)" and the run still ends with its done
 *      line. Without the bound the probe would spin for ever: a call
 *      counter on timer_ticks stops this suite cleanly with "FAIL:
 *      unbounded wait" instead.
 *   3. With a moving timer, every one of R0's 27 lines once (the
 *      operations' and loops' names unchanged, so that part 8's R0 checks
 *      read R1's figures), no "skipped" line. 1.6a R2: 29 lines, with the
 *      two text operations (text-aa-line, text-bitmap-line) given both
 *      fonts.
 *   4. 1.6a R2, the hook (perf_probe_fonts, as desktop.c's desk_perf_run
 *      calls it: the interface's regular font and its monospace partner,
 *      ui_fonts_mono): each text operation draws its line in its own
 *      font (the interface font's ink where its line lies, the bitmap
 *      font's in its own row); a font not given (or of the wrong kind)
 *      logs "skipped (no interface font)" or "(no bitmap font)" and still
 *      counts as an operation.
 *   5. 1.6a R4-2, the frosted copy's hooks (desk_perf_run's frost,
 *      frost_build and backdrop): frost-build and frost-rows call them as
 *      the kernel connects them; without the copy both log "skipped
 *      (frosted copy off)". 23 operations, 31 lines (were 21 and 29).
 *   6. 1.6a R4-2c, the dock's hook (desk_perf_run's dock_step):
 *      magnify-step calls it once a repetition, the tile alternating;
 *      without it the op logs "skipped (no dock)". 24 operations, 32
 *      lines (were 23 and 31).
 *   7. 1.6a R4-3, the App grid's hook (desk_perf_run's grid):
 *      appgrid-open opens the grid, composes the whole screen with it open
 *      and closes it, once a repetition; without it the op logs "skipped
 *      (no App grid)". 25 operations, 33 lines (were 24 and 32). */
#include <stdarg.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "tests/unit/unit.h"
#include "kernel/display/tokens.h"
#include "kernel/display/ui_theme.c"
#include "kernel/display/ui_rect.c"
#include "kernel/display/ui_draw.c"
#include "kernel/display/ui_font_aa.c"
#include "kernel/display/ui_fx.c"
#include "kernel/display/perf_probe.c"

/* ---- The kernel's calls, stubbed ---- */

static char tpp_log[16384];
static size_t tpp_len;

void klogf(const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(tpp_log + tpp_len, sizeof(tpp_log) - tpp_len, fmt, ap);
    va_end(ap);
    if (n > 0)
        tpp_len += (size_t)n < sizeof(tpp_log) - tpp_len ? (size_t)n : sizeof(tpp_log) - 1 - tpp_len;
}

void *kmalloc(uint32_t size)
{
    return size ? malloc(size) : 0;
}

void kfree(void *p)
{
    free(p);
}

static struct heap_stats tpp_heap;

const struct heap_stats *kheap_stats(void)
{
    return &tpp_heap;
}

#define TPP_PER 1000u                   /* TSC cycles per tick */
#define TPP_UNBOUNDED 20000000ull       /* timer_ticks calls that mean a wait without a bound */

static uint64_t tpp_tsc, tpp_tick_calls, tpp_ticks;
static int tpp_timer_moves;             /* 1: a tick every 40 TSC steps; 0: stopped */

uint64_t fd_tsc(void)
{
    tpp_tsc += 25;
    if (tpp_timer_moves && tpp_tsc % TPP_PER < 25)
        tpp_ticks++;
    return tpp_tsc;
}

uint64_t fd_tsc_per_tick(uint64_t *spent)
{
    *spent = 1;
    return TPP_PER;
}

uint64_t fd_cycles_us(uint64_t cycles, uint64_t per_tick)
{
    return cycles * 10000u / per_tick;
}

uint64_t timer_ticks(void)
{
    if (++tpp_tick_calls > TPP_UNBOUNDED) {
        printf("FAIL: unbounded wait (timer_ticks called %llu times with the timer stopped)\n",
               (unsigned long long)tpp_tick_calls);
        exit(1);
    }
    if (tpp_timer_moves)
        tpp_ticks += tpp_tick_calls % 8 == 0;
    return tpp_ticks;
}

/* ---- The desktop's side ---- */

static int tpp_layer_calls;

static void tpp_rect(struct rect r)
{
    (void)r;
    tpp_layer_calls++;
}

static void tpp_none(void)
{
    tpp_layer_calls++;
}

/* 1.6a R3: the layers below, with the frame's occluder: how many calls
 * had one, and the widths and heights seen. */
static int tpp_occ_set, tpp_occ_w720, tpp_occ_w692, tpp_occ_bad;

static void tpp_below(struct rect r, struct rect occ)
{
    (void)r;
    tpp_layer_calls++;
    if (occ.w <= 0 || occ.h <= 0)
        return;
    tpp_occ_set++;
    tpp_occ_w720 += occ.w == 720;
    tpp_occ_w692 += occ.w == 692;                   /* wobbly: 720 less the lag (28) */
    tpp_occ_bad += occ.h != 520 - 2 * 14;           /* the 14 dp corner rows kept out (scale 4) */
}

/* 1.6a R4-2: the frosted copy's hooks (desk_perf_frost_build and
 * desk_backdrop in desktop.c): calls counted; the backdrop a plain one
 * over tpp_wall, its rows asked for counted with their spans. */
static int tpp_frost_calls, tpp_backdrop_calls, tpp_rows, tpp_rows_bad;
static uint8_t tpp_wall_px[1024 * 768 * 4];
static struct surface tpp_wall = { tpp_wall_px, 1024, 768, 1024 * 4, 4 };

static bool tpp_frost_build(void)
{
    tpp_frost_calls++;
    return true;
}

static const uint8_t *tpp_row(const struct ui_backdrop *bd, int32_t y, int32_t x0, int32_t x1)
{
    tpp_rows++;
    tpp_rows_bad += !(y >= 0 && y < bd->h && x0 >= 0 && x0 < x1 && x1 <= bd->w && x1 - x0 == 720);
    return tpp_wall_px + (size_t)y * 4096 + (size_t)x0 * 4;
}

static const struct ui_backdrop *tpp_backdrop(struct ui_backdrop *bd)
{
    tpp_backdrop_calls++;
    ui_backdrop_plain(bd, &tpp_wall);
    bd->row = tpp_row;
    return bd;
}

/* 1.6a R4-2c, the hook (desk_perf_run's dock_step, desktop.c's
 * desk_perf_dock_step: desktop_dock_hot_slot on the desktop's layout):
 * calls counted, each repetition's tile checked (0, 1, 0, ...: the step
 * alternates), the damage it gives a rectangle across the bar. */
static int tpp_dock_calls, tpp_dock_bad;

static bool tpp_dock_step(int32_t slot, struct rect *dmg)
{
    tpp_dock_bad += slot != (tpp_dock_calls & 1);
    tpp_dock_calls++;
    *dmg = (struct rect){ 280, 640, 240, 128 };
    return true;
}

/* 1.6a R4-3, the hook (desk_perf_run's grid, desktop.c's desk_perf_grid:
 * ui_menus_open_grid and the grid closed): opens and closes counted, a
 * call that does not flip the state counted as bad, the whole screen
 * composed while it is open counted (compose_full, tpp_compose). */
static int tpp_grid_opens, tpp_grid_closes, tpp_grid_bad, tpp_composed_open;
static bool tpp_grid_on;

static void tpp_grid(bool open)
{
    tpp_grid_bad += open == tpp_grid_on;
    tpp_grid_on = open;
    if (open)
        tpp_grid_opens++;
    else
        tpp_grid_closes++;
}

static void tpp_compose(void)
{
    tpp_composed_open += tpp_grid_on;
}

static struct perf_env tpp_env(struct surface *s)
{
    struct perf_env e = { s, 4, { 0, 0, (int32_t)s->width, (int32_t)s->height - 72 },
                          { 300, (int32_t)s->height - 50, 40, 40 }, tpp_below, tpp_rect, tpp_rect, tpp_compose,
                          tpp_none, true, tpp_frost_build, tpp_backdrop, tpp_dock_step, tpp_grid };
    return e;
}

static void tpp_reset(int moves)
{
    tpp_len = 0;
    tpp_log[0] = 0;
    tpp_tsc = tpp_tick_calls = tpp_ticks = 0;
    tpp_timer_moves = moves;
    tpp_layer_calls = 0;
    tpp_occ_set = tpp_occ_w720 = tpp_occ_w692 = tpp_occ_bad = 0;
    tpp_frost_calls = tpp_backdrop_calls = tpp_rows = tpp_rows_bad = 0;
    tpp_dock_calls = tpp_dock_bad = 0;
    tpp_grid_opens = tpp_grid_closes = tpp_grid_bad = tpp_composed_open = 0;     /* 1.6a R4-3 */
    tpp_grid_on = false;
}

static int tpp_count(const char *line)
{
    int n = 0;
    size_t l = strlen(line);
    for (const char *p = tpp_log; (p = strstr(p, line)) != 0; p += l)
        if (p == tpp_log || p[-1] == '\n')
            n++;
    return n;
}

/* ---- The cases ---- */

static void test_bpp_guard(void)
{
    uint32_t w = 800, h = 600;
    size_t bytes = (size_t)w * h * 3, canary = 64;
    uint8_t *pix = malloc(bytes + canary), *copy = malloc(bytes + canary);
    for (size_t i = 0; i < bytes + canary; i++)
        pix[i] = (uint8_t)(i * 7 + 3);
    memcpy(copy, pix, bytes + canary);
    struct surface s;
    CHECK(surface_init(&s, pix, w, h, w * 3, 3));
    struct perf_env e = tpp_env(&s);
    tpp_reset(1);
    perf_probe_run(&e);
    CHECK_EQ(strcmp(tpp_log, "perf: the back buffer has 3 bytes per pixel (4 needed); nothing measured\n"), 0);
    CHECK_EQ(tpp_layer_calls, 0);
    CHECK_EQ(memcmp(pix, copy, bytes + canary), 0);
    if (strcmp(tpp_log, "perf: the back buffer has 3 bytes per pixel (4 needed); nothing measured\n"))
        printf("    the log: %.400s\n", tpp_log);
    free(pix);
    free(copy);
}

static uint8_t *tpp_screen(struct surface *s)
{
    uint32_t w = 1024, h = 768;
    uint8_t *pix = calloc((size_t)w * h, 4);
    CHECK(surface_init(s, pix, w, h, w * 4, 4));
    return pix;
}

static void test_timer_stopped(void)
{
    struct surface s;
    uint8_t *pix = tpp_screen(&s);
    struct perf_env e = tpp_env(&s);
    tpp_reset(0);
    perf_probe_run(&e);
    CHECK_EQ(tpp_count("perf: jelly-maximise 720x520 540 ms skipped (timer stopped)\n"), 1);
    CHECK_EQ(tpp_count("perf: flow-minimise 720x520 360 ms skipped (timer stopped)\n"), 1);
    CHECK_EQ(tpp_count("perf: drag-opaque 720x520 16 steps: "), 1);
    CHECK_EQ(tpp_count("perf: wobbly-drag 720x520 16 steps: "), 1);
    CHECK_EQ(tpp_count("perf: done: 25 operations, 5 frame loops\n"), 1);
    CHECK_EQ(tpp_count("perf: jelly-maximise 720x520 540 ms: "), 0);
    /* 1.6a R3: an occluder in each opaque drag frame (drag-opaque and
     * wobbly-drag, 16 each), none at Strong or in recompose-strong. */
    CHECK_EQ(tpp_occ_set, 32);
    CHECK_EQ(tpp_occ_w720, 16);
    CHECK_EQ(tpp_occ_w692, 16);
    CHECK_EQ(tpp_occ_bad, 0);
    free(pix);
}

/* 1.6a R2: the fonts of the text operations. tpp_bitmap: an 8x16 bitmap
 * font, every glyph's top row full (0xFF), the rest empty. tpp_aa: an
 * interface font face, every byte the one glyph (10 px advance) of 2x2
 * full coverage, its top 2 px above the baseline (12 of a 16 px line). */
static uint8_t tpp_bits[256 * 16];
static const struct font tpp_bitmap = { 8, 16, 1, tpp_bits };
static uint8_t tpp_map[256];
static const uint8_t tpp_glyph[12] = { 0x80, 0x02, 2, 2, 0, (uint8_t)-2, 0, 0, 0, 0, 0, 0 };
static const uint8_t tpp_ink[2] = { 0xFF, 0xFF };
static const struct uifont_face tpp_face = { tpp_glyph, tpp_map, tpp_ink, 0, 0, 1, 832, 12, 16, 0, 13, 400, 100 };
static struct uifont_font tpp_aa;

static void tpp_fonts(void)
{
    for (int i = 0; i < 256; i++)
        tpp_bits[i * 16] = 0xFF;
    uifont_as_font(&tpp_face, &tpp_bitmap, &tpp_aa);
    perf_probe_fonts(&tpp_aa.f, uifont_mono(&tpp_aa.f));     /* desk_perf_run's call */
}

static uint32_t tpp_px(const struct surface *s, uint32_t x, uint32_t y)
{
    const uint8_t *p = s->pixels + (size_t)y * s->pitch + (size_t)x * 4;
    return (uint32_t)p[2] << 16 | (uint32_t)p[1] << 8 | p[0];
}

static void test_fonts_hook(void)
{
    struct surface s;
    uint8_t *pix = tpp_screen(&s);
    struct perf_env e = tpp_env(&s);
    uint32_t text = ui_col(UI_C_TEXT);
    tpp_fonts();
    CHECK_EQ(uifont_mono(&tpp_aa.f) == &tpp_bitmap, 1);
    tpp_reset(1);
    perf_probe_run(&e);
    CHECK_EQ(tpp_count("perf: text-aa-line 60-chars: 5 reps, min "), 1);
    CHECK_EQ(tpp_count("perf: text-bitmap-line 60-chars: 5 reps, min "), 1);
    CHECK(strstr(tpp_log, "skipped") == 0);
    /* The ink (the operations after them paint over the screen, so the two
     * operations again on a clear one, with the fonts the hook keeps, as
     * perf_probe_run hands them over): the interface font's 2x2 squares at
     * y 24 + 12 - 2 (the first at x 24, the next 10 px on), the bitmap
     * font's top rows at y 24 + 2 x 16 (8 px each, side by side). */
    struct pp p;
    memset(&p, 0, sizeof(p));
    memset(pix, 0, (size_t)s.pitch * s.height);
    ui_canvas_init(&p.c, &s);
    p.text_aa = pp_font_aa;
    p.text_bitmap = pp_font_bitmap;
    CHECK_EQ(p.text_aa == &tpp_aa.f && p.text_bitmap == &tpp_bitmap, 1);
    pp_do_text_aa(&p);
    pp_do_text_bitmap(&p);
    CHECK_EQ(tpp_px(&s, 24, 34), text);
    CHECK_EQ(tpp_px(&s, 25, 35), text);
    CHECK_EQ(tpp_px(&s, 34, 34), text);
    CHECK_EQ(tpp_px(&s, 26, 34) != text, 1);
    CHECK_EQ(tpp_px(&s, 24, 56), text);
    CHECK_EQ(tpp_px(&s, 31, 56), text);
    CHECK_EQ(tpp_px(&s, 24, 57) != text, 1);

    /* No interface font (the bitmap font given in its place, as on a boot
     * without the module, where both are the bitmap font): the AA line
     * skipped; no bitmap font (the interface font given): that line. */
    perf_probe_fonts(&tpp_bitmap, &tpp_bitmap);
    tpp_reset(1);
    perf_probe_run(&e);
    CHECK_EQ(tpp_count("perf: text-aa-line 60-chars skipped (no interface font)\n"), 1);
    CHECK_EQ(tpp_count("perf: text-bitmap-line 60-chars: 5 reps, min "), 1);
    CHECK_EQ(tpp_count("perf: done: 25 operations, 5 frame loops\n"), 1);
    perf_probe_fonts(&tpp_aa.f, &tpp_aa.f);
    tpp_reset(1);
    perf_probe_run(&e);
    CHECK_EQ(tpp_count("perf: text-aa-line 60-chars: 5 reps, min "), 1);
    CHECK_EQ(tpp_count("perf: text-bitmap-line 60-chars skipped (no bitmap font)\n"), 1);
    CHECK_EQ(tpp_count("perf: done: 25 operations, 5 frame loops\n"), 1);
    perf_probe_fonts(0, 0);
    free(pix);
}

static void test_all_lines(void)
{
    /* 1.6a R4-2 (CHANGED): frost-build and frost-rows after
     * recompose-strong (23 operations, 31 lines; were 21 and 29).
     * 1.6a R4-2c (CHANGED): magnify-step after frost-rows (24 operations,
     * 32 lines).
     * 1.6a R4-3 (CHANGED): appgrid-open after magnify-step (25 operations,
     * 33 lines). */
    static const char *const ops[25] = {
        "redraw-desktop 1024x768", "redraw-files 1024x768", "present 1024x768", "text-aa-line 60-chars",
        "text-bitmap-line 60-chars", "alpha-fill-strip 1024x58",
        "alpha-fill-panel 560x420", "alpha-blit-panel 560x420", "round-mask-r9 9x9", "round-mask-r14 14x14",
        "round-mask-r16 16x16", "round-mask-r20 20x20", "round-aa-r9 34x34x8", "round-aa-r14 720x520",
        "round-aa-r16 600x58", "round-aa-r20 96x96x24", "shadow-profile 80x80", "shadow-9slice 720x520",
        "recompose-strong 720x520", "frost-build 1024x768", "frost-rows 720x520", "magnify-step two-tiles",
        "appgrid-open 1024x768", "blur-snapshot 1024x768", "blur-backdrop 1024x768",
    };
    static const char *const loops[5] = { "drag-opaque 720x520 16 steps", "drag-strong 720x520 16 steps",
                                          "jelly-maximise 720x520 540 ms", "flow-minimise 720x520 360 ms",
                                          "wobbly-drag 720x520 16 steps" };
    struct surface s;
    uint8_t *pix = tpp_screen(&s);
    struct perf_env e = tpp_env(&s);
    tpp_fonts();
    tpp_reset(1);
    perf_probe_run(&e);
    perf_probe_fonts(0, 0);
    char want[96];
    int found = 0;
    for (int i = 0; i < 25; i++) {
        snprintf(want, sizeof(want), "perf: %s: 5 reps, min ", ops[i]);
        found += tpp_count(want) == 1;
    }
    for (int i = 0; i < 5; i++) {
        snprintf(want, sizeof(want), "perf: %s: ", loops[i]);
        found += tpp_count(want) == 1;
    }
    found += tpp_count("perf: start 1024x768x32 scale 100 %: tsc_per_tick 1000 over 1 ticks; 5 repetitions per operation\n");
    found += tpp_count("perf: total ");
    found += tpp_count("perf: done: 25 operations, 5 frame loops\n");
    CHECK_EQ(found, 33);
    CHECK_EQ(tpp_count("perf: "), 33);
    CHECK(strstr(tpp_log, "skipped") == 0);
    if (found != 33)
        printf("    the log: %.2000s\n", tpp_log);
    free(pix);
}

/* 1.6a R4-2, the hooks (desk_perf_run's frost, frost_build and backdrop):
 * frost-build calls frost_build once a rep; frost-rows asks backdrop once
 * a rep and reads the 720 x 520 window's 520 rows through it, each its
 * 720 columns, inside the backdrop; without frost both log "skipped
 * (frosted copy off)", call neither hook and still count as operations. */
static void test_frost_hooks(void)
{
    struct surface s;
    uint8_t *pix = tpp_screen(&s);
    struct perf_env e = tpp_env(&s);
    tpp_fonts();
    tpp_reset(1);
    perf_probe_run(&e);
    CHECK_EQ(tpp_frost_calls, 5);
    CHECK_EQ(tpp_backdrop_calls, 5);
    CHECK_EQ(tpp_rows, 5 * 520);
    CHECK_EQ(tpp_rows_bad, 0);
    CHECK_EQ(tpp_count("perf: frost-build 1024x768: 5 reps, min "), 1);
    CHECK_EQ(tpp_count("perf: frost-rows 720x520: 5 reps, min "), 1);
    e.frost = false;
    tpp_reset(1);
    perf_probe_run(&e);
    CHECK_EQ(tpp_frost_calls + tpp_backdrop_calls + tpp_rows, 0);
    CHECK_EQ(tpp_count("perf: frost-build 1024x768 skipped (frosted copy off)\n"), 1);
    CHECK_EQ(tpp_count("perf: frost-rows 720x520 skipped (frosted copy off)\n"), 1);
    CHECK_EQ(tpp_count("perf: done: 25 operations, 5 frame loops\n"), 1);
    perf_probe_fonts(0, 0);
    free(pix);
}

/* 1.6a R4-2c, the dock's hook (desk_perf_run's dock_step): magnify-step
 * calls it once a repetition, tile 0, 1, 0, 1, 0 (a second run starts at 0
 * again); without it the op logs "skipped (no dock)", calls nothing and
 * still counts as an operation. */
static void test_dock_hook(void)
{
    struct surface s;
    uint8_t *pix = tpp_screen(&s);
    struct perf_env e = tpp_env(&s);
    tpp_fonts();
    for (int run = 0; run < 2; run++) {
        tpp_reset(1);
        perf_probe_run(&e);
        CHECK_EQ(tpp_dock_calls, 5);
        CHECK_EQ(tpp_dock_bad, 0);
        CHECK_EQ(tpp_count("perf: magnify-step two-tiles: 5 reps, min "), 1);
    }
    e.dock_step = 0;
    tpp_reset(1);
    perf_probe_run(&e);
    CHECK_EQ(tpp_dock_calls, 0);
    CHECK_EQ(tpp_count("perf: magnify-step two-tiles skipped (no dock)\n"), 1);
    CHECK_EQ(tpp_count("perf: done: 25 operations, 5 frame loops\n"), 1);
    perf_probe_fonts(0, 0);
    free(pix);
}

/* 1.6a R4-3, the App grid's hook (desk_perf_run's grid): appgrid-open
 * opens it, composes the whole screen while it is open, and closes it,
 * once a repetition (5 opens, 5 closes, each flipping the state, 5 frames
 * composed with it open; the grid closed at the end); without it the op
 * logs "skipped (no App grid)", calls nothing and still counts. */
static void test_grid_hook(void)
{
    struct surface s;
    uint8_t *pix = tpp_screen(&s);
    struct perf_env e = tpp_env(&s);
    tpp_fonts();
    tpp_reset(1);
    perf_probe_run(&e);
    CHECK_EQ(tpp_grid_opens, 5);
    CHECK_EQ(tpp_grid_closes, 5);
    CHECK_EQ(tpp_grid_bad, 0);
    CHECK_EQ(tpp_composed_open, 5);
    CHECK(!tpp_grid_on);
    CHECK_EQ(tpp_count("perf: appgrid-open 1024x768: 5 reps, min "), 1);
    e.grid = 0;
    tpp_reset(1);
    perf_probe_run(&e);
    CHECK_EQ(tpp_grid_opens + tpp_grid_closes + tpp_composed_open, 0);
    CHECK_EQ(tpp_count("perf: appgrid-open 1024x768 skipped (no App grid)\n"), 1);
    CHECK_EQ(tpp_count("perf: done: 25 operations, 5 frame loops\n"), 1);
    perf_probe_fonts(0, 0);
    free(pix);
}

int main(void)
{
    printf("test_perf_probe\n");
    RUN(test_bpp_guard);
    RUN(test_timer_stopped);
    RUN(test_all_lines);
    RUN(test_fonts_hook);
    RUN(test_frost_hooks);
    RUN(test_dock_hook);
    RUN(test_grid_hook);
    return unit_report("test_perf_probe");
}
