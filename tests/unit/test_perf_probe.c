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
 *      read R1's figures), no "skipped" line. */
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

static struct perf_env tpp_env(struct surface *s)
{
    struct perf_env e = { s, 4, { 0, 0, (int32_t)s->width, (int32_t)s->height - 72 },
                          { 300, (int32_t)s->height - 50, 40, 40 }, tpp_rect, tpp_rect, tpp_rect, tpp_none, tpp_none };
    return e;
}

static void tpp_reset(int moves)
{
    tpp_len = 0;
    tpp_log[0] = 0;
    tpp_tsc = tpp_tick_calls = tpp_ticks = 0;
    tpp_timer_moves = moves;
    tpp_layer_calls = 0;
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
    CHECK_EQ(tpp_count("perf: done: 19 operations, 5 frame loops\n"), 1);
    CHECK_EQ(tpp_count("perf: jelly-maximise 720x520 540 ms: "), 0);
    free(pix);
}

static void test_all_lines(void)
{
    static const char *const ops[19] = {
        "redraw-desktop 1024x768", "redraw-files 1024x768", "present 1024x768", "alpha-fill-strip 1024x58",
        "alpha-fill-panel 560x420", "alpha-blit-panel 560x420", "round-mask-r9 9x9", "round-mask-r14 14x14",
        "round-mask-r16 16x16", "round-mask-r20 20x20", "round-aa-r9 34x34x8", "round-aa-r14 720x520",
        "round-aa-r16 600x58", "round-aa-r20 96x96x24", "shadow-profile 80x80", "shadow-9slice 720x520",
        "recompose-strong 720x520", "blur-snapshot 1024x768", "blur-backdrop 1024x768",
    };
    static const char *const loops[5] = { "drag-opaque 720x520 16 steps", "drag-strong 720x520 16 steps",
                                          "jelly-maximise 720x520 540 ms", "flow-minimise 720x520 360 ms",
                                          "wobbly-drag 720x520 16 steps" };
    struct surface s;
    uint8_t *pix = tpp_screen(&s);
    struct perf_env e = tpp_env(&s);
    tpp_reset(1);
    perf_probe_run(&e);
    char want[96];
    int found = 0;
    for (int i = 0; i < 19; i++) {
        snprintf(want, sizeof(want), "perf: %s: 5 reps, min ", ops[i]);
        found += tpp_count(want) == 1;
    }
    for (int i = 0; i < 5; i++) {
        snprintf(want, sizeof(want), "perf: %s: ", loops[i]);
        found += tpp_count(want) == 1;
    }
    found += tpp_count("perf: start 1024x768x32 scale 100 %: tsc_per_tick 1000 over 1 ticks; 5 repetitions per operation\n");
    found += tpp_count("perf: total ");
    found += tpp_count("perf: done: 19 operations, 5 frame loops\n");
    CHECK_EQ(found, 27);
    CHECK_EQ(tpp_count("perf: "), 27);
    CHECK(strstr(tpp_log, "skipped") == 0);
    if (found != 27)
        printf("    the log: %.2000s\n", tpp_log);
    free(pix);
}

int main(void)
{
    printf("test_perf_probe\n");
    RUN(test_bpp_guard);
    RUN(test_timer_stopped);
    RUN(test_all_lines);
    return unit_report("test_perf_probe");
}
