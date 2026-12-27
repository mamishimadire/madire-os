#ifndef MADIRE_DISPLAY_PERF_PROBE_H
#define MADIRE_DISPLAY_PERF_PROBE_H

/*
 * The perf probe (1.6a R0; docs/plans/1.6.md, the R0 row; test boots
 * only, the boot option test=perf). Once the desktop has composed its
 * first frame, it times today's drawing and probe-only versions of the
 * refresh's operations (alpha, anti-aliased corners, a 9-slice shadow, a
 * translucent window dragged at Strong, a Jelly maximise, a Flow minimise,
 * a wobbly drag, the App grid's blurred backdrop) at the screen's size,
 * and logs one exact line per figure ("perf: ..."). The figures are logged
 * and never judged by a check; the owner's decisions on R0's thresholds
 * take them. Since 1.6a R1 it times the toolkit's own operations
 * (ui_fx.h); R0's seven test-only copies are deleted (the owner's
 * condition). A timed loop whose timer stops logs "skipped (timer
 * stopped)" instead of waiting forever; a back buffer that is not 4 bytes
 * per pixel is measured not at all.
 *
 * Timing: the TSC, calibrated against the PIT (fd_tsc_per_tick), turned
 * into microseconds with whole numbers only (fd_cycles_us). Each operation
 * runs PERF_REPS times: its minimum, median and maximum are logged. Each
 * frame loop logs its frames, the time they took, the frames per second in
 * tenths, and its frames' minimum, median and maximum.
 *
 * Memory: its scratch buffers come from kmalloc and are freed before it
 * returns; an operation whose buffer could not be had logs "skipped (no
 * memory)" instead of its figures.
 */

#include <stdbool.h>
#include <stdint.h>
#include "kernel/display/surface_core.h"

#define PERF_REPS 5u

/* What the desktop lends the probe: its back and front buffers and its
 * own layers, so that the probe times the real compositor's work. */
struct ui_backdrop;
struct perf_env {
    struct surface *back;
    uint32_t scale;                     /* the scale step (4 = 100 %) */
    struct rect work;                   /* the area above the taskbar */
    struct rect tile;                   /* Flow minimise's target on the taskbar */
    /* the background and icons layers, clipped to r; 1.6a R3: only around
     * occ, which the probe then covers with solid pixels (empty: none;
     * compositor.h, comp_occlude) */
    void (*below)(struct rect r, struct rect occ);
    void (*above)(struct rect r);       /* the taskbar and overlay layers, clipped to r */
    void (*present)(struct rect r);     /* r copied to the framebuffer */
    void (*compose_full)(void);         /* the whole screen damaged, composed and presented */
    void (*files_open)(void);           /* opens the Files window */
    /* 1.6a R4-2: frost-build builds the wallpaper's frosted copy again in
     * place (false: the copy is off); frost-rows reads a window's rows
     * through backdrop's (what windows are mixed over; null: none); both
     * logged "skipped (frosted copy off)" without frost */
    bool frost;
    bool (*frost_build)(void);
    const struct ui_backdrop *(*backdrop)(struct ui_backdrop *bd);
    /* 1.6a R4-2c: magnify-step moves the taskbar's magnify to tile slot
     * (-1: the dock at rest) and gives the damage (the bar's extents before
     * and after); false when nothing changed or there is no dock (null:
     * logged "skipped (no dock)") */
    bool (*dock_step)(int32_t slot, struct rect *dmg);
    /* 1.6a R4-3: appgrid-open opens (true) and closes the App grid (null:
     * logged "skipped (no App grid)") */
    void (*grid)(bool open);
};

/* Runs every measurement once and logs its lines; the caller damages and
 * composes the whole screen afterwards. */
void perf_probe_run(const struct perf_env *e);

/* 1.6a R2: the fonts of the text ops (text-aa-line: the interface font's
 * regular; text-bitmap-line: a bitmap font of the same step), set before
 * perf_probe_run; an op whose font is not set (or not of its kind) logs
 * "skipped (no interface font)" or "skipped (no bitmap font)". */
struct font;
void perf_probe_fonts(const struct font *aa, const struct font *bitmap);

#endif
