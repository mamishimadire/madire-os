/*
 * The desktop, the kernel side (1.3 stage 3); see desktop.h.
 */
#include "kernel/display/desktop.h"
#include "drivers/keyboard/ps2kbd.h"
#include "drivers/keyboard/scancode.h"
#include "drivers/mouse/ps2mouse.h"
#include "drivers/vga/vga_text.h"
#include "kernel/arch/x86/cmos.h"
#include "kernel/arch/x86/reset.h"
#include "kernel/console/console.h"     /* 1.5 stage 15d: the Console window's Paste */
#include "kernel/display/compositor.h"
#include "kernel/display/desktop_core.h"
#include "kernel/display/deskkeys_core.h"
#include "kernel/display/display.h"
#include "kernel/display/fbcon.h"
#include "kernel/display/fbcon_core.h"
#include "kernel/display/files_app.h"
#include "kernel/display/ui_files.h"     /* 1.6a R4-2: Files' default size (its surface's) */
#include "kernel/display/perf_probe.h"   /* 1.6a R0: test=perf */
#include "kernel/display/pointer.h"
#include "kernel/display/splash.h"
#include "kernel/display/ui_about.h"
#include "kernel/display/ui_console.h"
#include "kernel/display/ui_fx.h"         /* 1.6a R1 */
#include "kernel/display/ui_frost.h"      /* 1.6a R4-2 */
#include "kernel/display/ui_icon.h"
#include "kernel/display/ui_menus.h"
#include "kernel/display/ui_settings.h"   /* 1.6a S4c-2 */
#include "kernel/display/ui_textclip.h"   /* 1.5 stage 15d: the text clipboard (Files' memory) */
#include "kernel/display/ui_window.h"
#include "kernel/fs/ext2_disk.h"
#include "kernel/kernel.h"
#include "kernel/kprintf.h"
#include "kernel/memory/memory.h"
#include "kernel/memory/paging.h"
#include "kernel/memory/pmm.h"
#include "kernel/memory/pte.h"
#include "kernel/memory/vm_layout.h"
#include "kernel/panic.h"
#include "kernel/power/power.h"
#include "kernel/proc/diagwait.h"
#include "kernel/proc/fd.h"
#include "kernel/proc/thread.h"
#include "kernel/rtc_time.h"
#include "kernel/timer.h"

typedef unsigned long long ull;

static bool wanted, logging, nocache;
/* 1.3 stage 8: no test= option: the default path (desktop_start_default). */
static bool desk_default;
static bool showing;
static struct desktop_layout lay;
static struct wallpaper wp;
static struct compositor comp;
static struct surface *back;
static struct surface cache;
static bool cached;
/* 1.6a R4-2 (frosted glass, R-11): the wallpaper's frosted copy in VM_FX
 * (desk_frost_start; empty when off), the strength every translucent
 * surface is mixed at (the owner's Medium 184 by default; the test option
 * glass= on test=desktop boots: Subtle 220, Strong 160, off: opaque), and
 * glass=nomem (the copy refused, as when it does not fit). */
static struct ui_frost desk_frost;
static int64_t desk_glass_a = UI_WINDOW_SEE_A;
static bool desk_glass_off, desk_glass_nomem;
/* 1.6a S4b: the theme asked for (theme=light on a test boot, or the
 * Console's "theme" command) and the one on the screen; the change is made
 * in desktop_poll, between two compositions (desk_look_apply). 1.6a S4c-2
 * (docs/plans/1.6.md, C4): all four settings: desk_saved what the user
 * chose (read from the file at the start, saved at each change),
 * desk_want what is asked for (desk_saved with a test boot's theme=light
 * or glass= over it, never saved), desk_now what is on the screen. */
static struct settings desk_saved, desk_want, desk_now;
static bool desk_light_opt, desk_glass_opt;
static char clock[DESKTOP_CLOCK_SIZE];
static uint32_t clock_second = 0xFFFFFFFFu;

/* 1.3 stage 4a: the windows (ui_window.h) and their surfaces. */
struct desk_window {
    struct ui_window w;         /* first: the manager's windows are these */
    struct surface surf;
    bool has_surface;
    bool painted;               /* the surface painted whole once */
    int32_t painted_w, painted_h;   /* 1.5 stage 9: the size it was painted whole at */
    /* 1.6a R4-2 (Files' surface, the owner's option (a)): painted in the
     * screen's coordinates (surface_view_at), since its paint keeps
     * rectangles in them; the part of it damaged since it was last painted
     * (desk_files_damage), relative to the window (so a move between the
     * damage and the paint cannot misplace it). */
    bool screen_paint;
    struct rect pend;
};

/* 1.5 stage 9: d is drawn from its surface: it has one and the window's
 * rectangle fits in it (a resizable window's surface is the largest it can
 * be, desktop_surface_size); otherwise it is drawn on exposure. 1.6a R4-2:
 * a window painted in the screen's coordinates only while its top-left
 * corner is on the screen (surface_view_at); partly off its left or top
 * edge it is drawn on exposure, as before. */
static bool desk_from_surface(const struct desk_window *d)
{
    return d->has_surface && (uint32_t)d->w.r.w <= d->surf.width && (uint32_t)d->w.r.h <= d->surf.height &&
           (!d->screen_paint || (d->w.r.x >= 0 && d->w.r.y >= 0));
}

static bool nosurface, about_at_start;
static bool desk_panic;                 /* 1.3 stage 4b: the test option desktoppanic */
static struct ui_wm wm;
static struct ui_fonts fonts;
static uint32_t scale;
static struct desk_window console_win, about_win;
static struct ui_about about;
static uint16_t about_scratch[UI_ABOUT_SCRATCH];
static char loader_name[UI_ABOUT_VALUE_MAX] = "-";
static char about_display[24], about_memory[24];
static const char *about_mode = UI_ABOUT_MODE;      /* 1.4 stage 12: Disk mode's (C10) */
static uint32_t usable_mb;

/* 1.3 stage 4b: the frame log, throttled (desktop.h): the last frame
 * composed, whether its marker is still to be logged, the frames composed
 * since the last marker and the longest composition among them (TSC
 * cycles, turned into microseconds by the TSC's rate since the desktop
 * started), and the mouse bytes last seen (desk_settled). */
static uint32_t desk_frame, desk_burst_frames, desk_burst_first;
static bool desk_unlogged;
/* ... and the frames composed since a drag began, until the first settled
 * frame after it ended (desktoplog: one report-only line then). */
static uint32_t desk_drag_frames;
static uint64_t desk_drag_longest;
static bool desk_in_drag;
static uint64_t desk_burst_longest, desk_tsc0, desk_tick0, desk_bytes_tick;
static uint32_t desk_bytes_seen;

/* 1.3 stage 5: the menus and the Restart dialog (ui_menus.h), the M
 * menu's wordmark coverage, and the Console window opened from a menu by
 * the pointer (the idle loop starts the console: desktop_take_console). */
static struct ui_menus desk_menus;
static uint16_t desk_menu_scratch[UI_ABOUT_SCRATCH];
static bool desk_console_wanted;

/* 1.5 stage 7 (C8): the wheel's notches over the Console window, kept for
 * the idle loop (desktop_take_wheel); the boot's first notch logged once. */
static int32_t desk_wheel_kept;
static bool desk_wheel_seen;

/* 1.5 stage 9b: the Super key and the window shortcuts (deskkeys_core.h). */
static struct deskkeys desk_keys;

/* 1.5 stage 12 (C5): the Files window and the Text Viewer (files_app.h;
 * drawn on exposure, no surface), whether each was open after the last
 * window event (their close gives their memory back), the test options,
 * the Shift and Ctrl keys held (for a click in the list) and files_app's
 * view of the desktop. */
static struct desk_window files_win, viewer_win;
static bool desk_files_was_open, desk_viewer_was_open;
static bool desk_livehome, desk_files_nomem, desk_files_fill, desk_files_movehold;
static bool desk_files_deskfail;        /* 1.6a D1 (review F1): test=desktop deskfail */
static bool desk_files_stophold;        /* 1.6a S4c-2 (R2): test=desktop stophold */
static bool desk_files_savehold;        /* 1.6a S4c-2 (V3): test=desktop savehold */
static bool desk_perf;                  /* 1.6a R0: test=perf (perf_probe.h) */
static uint8_t desk_mods;
static struct files_app_env desk_files_env;

/* 1.6a S4c-2: the Settings window (ui_settings.h: its content), painted in
 * the screen's coordinates as Files is, and whether the left button is
 * held (for its controls). */
static struct desk_window settings_win;
static struct ui_settings desk_set;
static bool desk_set_left;

/* 1.5 stage 14b (notes (11), (12)(b), (14), (15)): the pointer's last
 * position (the loop chooses its kind there too) and, while the busy
 * pointer shows, since when and how many of its frames were drawn. */
static int32_t desk_px = -1, desk_py = -1;
static uint64_t desk_busy_since;
static uint32_t desk_busy_frames;

/* 1.3 stage 7b (report only, desktoplog): during a drag, the damage before
 * and after ui_damage_merge_overlaps (rectangles and pixels), and for each
 * key press passed to the console, the TSC cycles from its being taken out
 * of the key queue (desktop_key) to the first composition after it (its
 * echo composed), with the number of keys still waiting in the queue then.
 * A key event carries no time (kernel/input/ and drivers/ unchanged). */
#define DESK_KEYS_PENDING 32
#define DESK_KEYS_KEPT 128
static uint64_t desk_drag_rects_in = 0, desk_drag_rects_out = 0, desk_drag_px_in = 0, desk_drag_px_out = 0;
static uint64_t desk_key_taken[DESK_KEYS_PENDING] = { 0 };
static uint32_t desk_key_waiting[DESK_KEYS_PENDING] = { 0 };
static uint32_t desk_keys_pending = 0;
static uint64_t desk_key_cycles[DESK_KEYS_KEPT] = { 0 };
static uint32_t desk_key_queued[DESK_KEYS_KEPT] = { 0 };
static uint64_t desk_key_sorted[DESK_KEYS_KEPT] = { 0 };     /* the waiting counts, sorted (not on the stack) */
static uint32_t desk_drag_keys = 0, desk_drag_keys_lost = 0;
static uint64_t desk_key_longest = 0;

void desktop_options(bool w, bool default_path, bool l, bool n, bool ns, bool about_opt, bool panic_opt)
{
    wanted = w;
    desk_default = default_path && !w;
    logging = l;
    nocache = n;
    nosurface = ns;
    about_at_start = about_opt;
    desk_panic = panic_opt;
}

void desktop_files_options(bool livehome, bool nomem, bool fill, bool movehold, bool deskfail, bool stophold,
                           bool savehold)
{
    desk_files_stophold = stophold;
    desk_files_savehold = savehold;
    desk_livehome = livehome;
    desk_files_nomem = nomem;
    desk_files_fill = fill;
    desk_files_movehold = movehold;
    desk_files_deskfail = deskfail;
}

void desktop_perf_option(bool on)
{
    desk_perf = on;
}

/* 1.6a R4-3: the M panel's size (mpanel=small|large on test boots) and
 * search refused (search=nomem). */
static int desk_mpanel_size = UI_MPANEL_MEDIUM;
static bool desk_search_nomem;
static char *desk_query;                /* the search queries' state page (desk_state_start), or null: search off */
static char *desk_grid_query;           /* the App grid's query in it (or null) */

void desktop_mpanel_option(int size, bool search_nomem)
{
    desk_mpanel_size = size >= 0 && size < UI_MPANEL_SIZES ? size : UI_MPANEL_MEDIUM;
    desk_search_nomem = search_nomem;
}

void desktop_glass_option(bool subtle, bool strong, bool off, bool nomem)
{
    desk_glass_opt = subtle || strong;
    desk_want.glass = subtle ? SETTINGS_SUBTLE : SETTINGS_STRONG;   /* used only with desk_glass_opt */
    desk_glass_off = off;
    desk_glass_nomem = nomem;
}

void desktop_theme_option(bool light)
{
    desk_light_opt = light;
    desk_want.light = light;
}

bool desktop_theme_light(void)
{
    return desk_want.light;
}

bool desktop_theme_set(bool light)
{
    if (!showing)
        return false;
    desk_saved.light = desk_want.light = light;
    files_app_settings_save(&desk_saved, "the theme command");      /* 1.6a S4c-2 */
    return true;
}

bool desktop_theme_kept(void)
{
    struct settings next;
    files_app_settings_next(&next);
    return next.light == desk_want.light;
}

/* 1.6a R4-2: what a translucent window is mixed over: the frosted copy
 * where it was built, else the wallpaper (the cache), else nothing (and
 * nothing with glass=off); *bd is the caller's. */
static const struct ui_backdrop *desk_backdrop(struct ui_backdrop *bd)
{
    if (desk_glass_off || !cached)
        return 0;
    if (desk_frost.w > 0)
        ui_frost_backdrop(bd, &desk_frost);
    else
        ui_backdrop_plain(bd, &cache);
    return bd;
}

void desktop_about_info(const char *loader, uint32_t mb)
{
    if (loader && loader[0])
        ksnprintf(loader_name, sizeof(loader_name), "%s", loader);
    usable_mb = mb;
}

bool desktop_showing(void)
{
    return showing;
}

/* 1.6a R3-1c: on a test boot the clock shown is the first one read
 * (desktop_clock_hold). */
static bool desk_clock_held, desk_clock_kept;
static char desk_clock_first[DESKTOP_CLOCK_SIZE];

bool desktop_clock_hold(bool desktop_test, bool clockrun)
{
    desk_clock_held = desktop_clock_held(desktop_test, clockrun);
    return desk_clock_held;
}

_Static_assert(DESKTOP_DATE_SIZE == RTC_DATE_SIZE, "the taskbar's date holds rtc_date_text's text");

static void read_clock(char out[DESKTOP_CLOCK_SIZE])
{
    if (desk_clock_held && desk_clock_kept) {
        ksnprintf(out, DESKTOP_CLOCK_SIZE, "%s", desk_clock_first);
        return;                         /* 1.6a R4-2c: the date held with it (lay.date unchanged) */
    }
    struct rtc_raw raw;
    bool ok = cmos_rtc_read(&raw);
    rtc_clock_text(&raw, ok, out);
    rtc_date_text(&raw, ok, lay.date);  /* 1.6a R4-2c: the clock's second line */
    if (desk_clock_held) {
        ksnprintf(desk_clock_first, DESKTOP_CLOCK_SIZE, "%s", out);
        desk_clock_kept = true;
        kserialf("desktop: the clock held at %s, file times at the RTC's read at boot (a test boot; clockrun lets "
                 "them run)\n", out);
    }
}

/* ---- The layers and the present step (compositor.h) ---- */

static void background_layer(void *ctx, struct surface *b, struct rect r)
{
    (void)ctx;
    if (cached)
        surface_blit(b, r.x, r.y, &cache, r.x, r.y, r.w, r.h);
    else
        desktop_draw_background(b, &lay, &wp, r);
}

/* 1.5 stage 15b (C7): the desktop's icons, between the wallpaper and the
 * windows (files_app_desk_paint; never cached with the wallpaper). */
static void icons_layer(void *ctx, struct surface *b, struct rect r)
{
    (void)ctx;
    struct ui_canvas c;
    ui_canvas_init(&c, b);
    ui_canvas_clip(&c, r);
    if (!ui_rect_empty(c.clip))
        files_app_desk_paint(&c);
}

/* 1.5 stage 15d (docs/plans/1.5.md, note (17)(c)): the Console window's
 * selection (in Files' memory: files_app_console_sel), drawn above its
 * cells in reversed colours (ui_console.h). */
static bool desk_console_sel_shown(void)
{
    struct files_app_csel *cs = files_app_console_sel();
    return cs && cs->on && cs->anchor != cs->end;
}

static void desk_console_sel_paint(const struct ui_canvas *c, struct rect r)
{
    struct files_app_csel *cs = files_app_console_sel();
    if (!desk_console_sel_shown())
        return;
    uint32_t a = cs->anchor < cs->end ? cs->anchor : cs->end, b = cs->anchor < cs->end ? cs->end : cs->anchor;
    const struct vga_shadow *v = vga_text_shadow();
    struct ui_console_grid g = { v->cells, v->palette, false, 0, 0 };
    ui_console_paint_sel(c, r, scale, ui_fonts_mono(&fonts), &g, a, b);
}

/* 1.6a R3-2: set only while desk_draw_window paints the Console with its
 * selection through the v0.3 frame (desk_console_paint adds it there, never
 * into the surface, which fbcon writes), so the frame's rounded corners
 * clip the selection as they clip the cells (desktop_ref.console_client;
 * painted after the frame, it covered the two lower corners). */
static bool desk_csel_in_paint;

/* 1.3 stage 4a: the open windows, back to front: each one's surface through
 * its rounded shape, or, without a surface, the window painted here,
 * clipped to the damaged rectangle (docs/plans/1.3.md, C4, A1). */
static void desk_draw_window(struct desk_window *d, struct surface *b, struct rect r)
{
    struct ui_canvas c = { b, ui_rect_intersect(r, ui_window_extent(&d->w, d->w.r, scale)) };
    if (ui_rect_empty(c.clip))
        return;
    /* 1.5 stage 9: from its surface whenever it fits there (a
     * resizable window's surface is screen-wide, so maximised and
     * resized windows too; stage 8 drew a maximised one on exposure).
     * 1.6a R1: a window with the v0.3 frame (fx) through ui_fx. */
    /* 1.6a R3 (decision Q1): translucent, the wallpaper only (the cache;
     * without it, opaque); 1.6a R4 (the owner's decision Q7): dragged
     * windows too. 1.6a R4 (blend while copying): an fx window seen
     * through as it is composed (ui_window_draw_fx_see_bd since R4-2,
     * over desk_backdrop's backdrop). */
    if (d->w.fx) {
        /* 1.6a R3-2: the Console with a selection painted here, inside
         * the frame (desk_csel_in_paint), not from its surface. */
        /* 1.6a R4-2 (R-11): over the frosted copy at the glass strength. */
        bool sel = d == &console_win && desk_console_sel_shown();
        struct ui_backdrop bd;
        desk_csel_in_paint = sel;
        ui_window_draw_fx_see_bd(&c, &d->w, d->w.r, desk_from_surface(d) && !sel ? &d->surf : 0,
                                 wm.focus == &d->w, d->w.close, scale, &fonts, desk_backdrop(&bd), desk_glass_a);
        desk_csel_in_paint = false;
        return;
    }
    if (desk_from_surface(d))
        ui_blit_round(&c, d->w.r, &d->surf, ui_window_radius(scale), UI_CORNERS_ALL);
    else
        ui_window_draw(&c, &d->w, d->w.r, wm.focus == &d->w, d->w.close, scale, &fonts);
    if (d == &console_win)
        desk_console_sel_paint(&c, d->w.r);     /* 1.5 stage 15d: its selection, reversed */
    struct ui_backdrop bd;
    ui_window_see_through_bd(&c, d->w.r, scale, desk_backdrop(&bd), desk_glass_a);
}

/* 1.6a R3 (the speed-up; compositor.h, comp_occlude): during one
 * comp_compose, the top window's solid part (desk_occ, set by
 * desk_occlude) and its place in wm.z; the windows under it are drawn
 * only around that part, as the layers under the windows are. */
static struct rect desk_occ;
static uint32_t desk_occ_z;
static bool desk_occ_on;

static void windows_layer(void *ctx, struct surface *b, struct rect r)
{
    (void)ctx;
    for (uint32_t i = 0; i < wm.n; i++) {
        struct desk_window *d = (struct desk_window *)wm.z[i];
        if (d->w.minimised)                 /* 1.5 stage 8: a minimised window is not drawn */
            continue;
        if (desk_occ_on && i < desk_occ_z) {
            struct rect piece[4];
            uint32_t n = ui_rect_subtract(r, desk_occ, piece);
            for (uint32_t j = 0; j < n; j++)
                desk_draw_window(d, b, piece[j]);
            continue;
        }
        desk_draw_window(d, b, r);
    }
}

/* 1.6a R3: the top window that is shown, as an occluder for the next
 * comp_compose: its solid part (ui_window_solid: every pixel of it is set
 * from the window's own surface or paint, whatever lay under it), for the
 * windows layer, whose place desk_start records (desk_windows_k).
 * A lower window painted without a surface skips its paint call where it
 * lies under that part (its pixels would be covered anyway): Files'
 * paint, which also updates the list's rectangle and the path bar, runs
 * again before any of it shows (the R3-1 review's M2). */
static uint32_t desk_windows_k = COMP_LAYERS;    /* none until desk_start */

static void desk_occlude(void)
{
    desk_occ_on = false;
    for (uint32_t i = desk_windows_k < comp.n_layers ? wm.n : 0; i-- > 0;) {
        struct desk_window *d = (struct desk_window *)wm.z[i];
        if (d->w.minimised)
            continue;
        struct rect o = ui_window_solid(&d->w, d->w.r, scale);
        if (!ui_rect_empty(o)) {
            desk_occ = o;
            desk_occ_z = i;
            desk_occ_on = true;
        }
        break;
    }
    if (desk_occ_on)
        comp_occlude(&comp, desk_windows_k, desk_occ);      /* refused (none) past the last layer */
}

/* 1.6a R4-2c: the floating taskbar kept in step (desktop_core.h): the
 * dock's tiles with the taskbar's slots, the hot tile with the pointer or
 * the keyboard's focus, the easing a frame every DESK_DOCK_FRAME ticks; the
 * menus told where the M button and the clock went. */
#define DESK_DOCK_FRAME 2
static int32_t desk_dock_n = -1;        /* the slots last laid out */
static uint64_t desk_dock_at;           /* the last easing frame */

static void desk_dock_moved(struct rect dmg)
{
    comp_damage(&comp, dmg);
    desk_menus.m_cell = lay.m_cell;
    desk_menus.clock = lay.clock_box;
    desk_menus.apps_cell = lay.apps_cell;   /* 1.6a R4-3: the App grid button */
}

static bool desk_dock_step(void)
{
    struct ui_task_slot sl[UI_TASK_SLOTS];
    int32_t n = (int32_t)ui_wm_task_slots(&wm, sl);
    struct rect dmg;
    bool any = n != desk_dock_n;
    if (n != desk_dock_n) {
        struct rect was = desktop_dock_extent(&lay);
        int32_t got = desktop_layout_slots(&lay, n);
        if (got < n)
            klogf("Desktop: the taskbar shows %d of %d buttons (no room for more)\n", got, n);
        desk_dock_n = n;
        desk_dock_moved(ui_rect_union(was, desktop_dock_extent(&lay)));
    }
    uint64_t now = timer_ticks();
    bool inside = !desk_menus.menu_open && !desk_menus.dlg_open && !desk_menus.grid_open &&    /* 1.6a R4-3 */
                  !files_app_dialog_open() && !wm.drag &&
                  !wm.resize && !wm.switching;
    bool moved = wm.kfocus >= 0 ? desktop_dock_hot_slot(&lay, wm.kfocus, now, &dmg)
                                : desktop_dock_hot(&lay, desk_px, desk_py, inside, now, &dmg);
    if (moved)
        desk_dock_moved(dmg);
    if (lay.dock.moving && now - desk_dock_at >= DESK_DOCK_FRAME) {
        desk_dock_at = now;
        if (desktop_dock_tick(&lay, now, &dmg))
            desk_dock_moved(dmg);
    }
    return any || moved;
}

/* 1.6a R4-2c: the dock settled for a packet's place before the packet is
 * hit, so the tile hit is the tile magnified there (a test boot's sizes
 * change at once; eased, only the targets do and the tiles as drawn are
 * hit). Without it a pointer moved from a magnified tile to a gap was hit
 * on the old sizes: one tile's hover and name plate over another tile
 * magnified. */
static void desk_dock_settle(int32_t x, int32_t y)
{
    desk_px = x;
    desk_py = y;
    int i = 0;
    while (i < 8 && desk_dock_step())
        i++;
    if (i == 8)     /* the review: never seen; a tile that flips with its neighbour is said, not hidden */
        klogf("desktop: the dock not settled at (%d, %d) after 8 steps\n", (int)x, (int)y);
}

/* 1.6a R4-3: the App grid while it is open, over the windows and under the
 * taskbar (the owner's Q3): over the frosted copy (ui_appgrid.h); with no
 * backdrop (glass=off, or no background cache) the wallpaper is drawn
 * first and dimmed in place, so the windows are hidden either way. */
static void desk_appgrid_layer(void *ctx, struct surface *b, struct rect r)
{
    (void)ctx;
    if (!desk_menus.grid_open)
        return;
    struct ui_backdrop bd;
    const struct ui_backdrop *pbd = desk_backdrop(&bd);
    if (!pbd)
        background_layer(0, b, r);
    struct ui_canvas c;
    ui_canvas_init(&c, b);
    ui_canvas_clip(&c, r);
    if (!ui_rect_empty(c.clip))
        ui_appgrid_draw(&c, &desk_menus.grid, &fonts, pbd);
}

static void taskbar_layer(void *ctx, struct surface *b, struct rect r)
{
    (void)ctx;
    /* 1.6a R4-2c (R-11): the bar over the frosted copy at the glass strength. */
    struct ui_backdrop bd;
    lay.bd = desk_backdrop(&bd);
    lay.glass = desk_glass_a;
    lay.apps = (uint8_t)desk_menus.apps_state;     /* 1.6a R4-3: the App grid button's state */
    desktop_draw_taskbar_m(b, &lay, r, clock, desk_menus.m_state);    /* 1.3 stage 5: the M button's state */
    lay.bd = 0;
    struct ui_canvas c;                 /* 1.5 stage 8: the window buttons */
    ui_canvas_init(&c, b);
    ui_canvas_clip(&c, r);
    if (!ui_rect_empty(c.clip))
        ui_wm_draw_taskbar(&c, &wm, &fonts);
}

/* 1.3 stage 5: an open menu and the Restart dialog, above everything else,
 * painted into the back buffer, clipped to the damaged rectangle. */
static void desk_overlay_layer(void *ctx, struct surface *b, struct rect r)
{
    (void)ctx;
    struct ui_canvas c;
    ui_canvas_init(&c, b);
    ui_canvas_clip(&c, r);
    if (ui_rect_empty(c.clip))
        return;
    files_app_badge_paint(&c);          /* 1.5 stage 14b: a drag's badge, above the windows */
    ui_wm_draw_tip(&c, &wm, &fonts);    /* 1.5 stage 15f: the taskbar's tooltip, under the menus */
    /* 1.6a R4-3 (R-11): the M panel over the frosted copy at the glass
     * strength; opaque with no backdrop (glass=off, or no background
     * cache: as the windows, R3's decision Q1) */
    struct ui_backdrop bd;
    const struct ui_backdrop *pbd = desk_backdrop(&bd);
    ui_menu_set_glass(pbd, pbd ? desk_glass_a : 256);
    if (desk_menus.menu_open && desk_menus.panel_under)     /* 1.5 stage 15e: the panel under a tile's menu */
        ui_menu_draw_tiles(&c, &desk_menus.panel, &fonts, desk_menu_scratch, UI_ABOUT_SCRATCH,
                           files_app_panel_tiles());
    if (desk_menus.menu_open && desk_menus.sub_open)        /* 1.6a D2: the menu whose child is open */
        ui_menu_draw(&c, &desk_menus.parent, &fonts, desk_menu_scratch, UI_ABOUT_SCRATCH);
    if (desk_menus.menu_open)           /* 1.5 stage 15e: the M panel's pins from files_app */
        ui_menu_draw_tiles(&c, &desk_menus.menu, &fonts, desk_menu_scratch, UI_ABOUT_SCRATCH,
                           desk_menus.menu.kind == UI_MENU_M ? files_app_panel_tiles() : 0);
    ui_menu_set_glass(0, 256);
    if (desk_menus.dlg_open)
        ui_dialog_draw(&c, &desk_menus.dlg);
    files_app_dialog_paint(&c);         /* 1.5 stage 15b: the desktop's dialog (D3) */
}

/* The only copy to the framebuffer while the desktop shows; the pointer
 * stays on top (1.2's hooks). */
static void present(void *ctx, struct rect r)
{
    (void)ctx;
    bool hid = pointer_hide_over(r);
    surface_blit(display_front_buffer(), r.x, r.y, back, r.x, r.y, r.w, r.h);
    if (hid)
        pointer_unhide();
}

/* 1.6a R4-2: a window painted in the screen's coordinates (Files): its
 * surface painted through surface_view_at at the window's rectangle,
 * whole the first time or when its look changed (dirty: the window manager
 * sets it on every change of size, maximise, restore and resize), else
 * only where it was damaged since (d->pend). A move alone paints nothing:
 * every pixel painted is relative to the window (the surface's pixel (0, 0)
 * is its top-left corner). The only move without dirty is a pointer drag,
 * and every pointer packet reaches files_app_pointer after the window
 * manager (desktop_pointer; no menu or dialog is open during a drag),
 * which takes Files' rectangles (fa_m->list.r) from
 * the window's present rectangle again; the grip is kept relative to it.
 * A move added later that sets no dirty and is followed by no
 * files_app_pointer must set dirty (or refresh those rectangles). Each
 * pixel gets the same value whatever the clip, as below. Drawn on exposure
 * (partly off the screen's left or top edge), it is painted whole again
 * when it is back. */
static void refresh_screen_painted(struct desk_window *d)
{
    bool dirty = d->w.dirty;
    struct rect r = d->w.r, clip = d->pend;
    clip.x += r.x;                      /* d->pend is relative to the window */
    clip.y += r.y;
    clip = ui_rect_intersect(clip, r);
    d->w.dirty = false;
    d->pend = (struct rect){ 0, 0, 0, 0 };
    if (!desk_from_surface(d)) {
        d->painted = false;
        return;
    }
    if (!d->painted || dirty)
        clip = r;
    if (ui_rect_empty(clip))
        return;
    struct surface v;
    if (!surface_view_at(&v, &d->surf, r.x, r.y))
        return;                         /* not reached: desk_from_surface checked r.x, r.y >= 0 */
    struct ui_canvas c;
    ui_canvas_init(&c, &v);
    ui_canvas_clip(&c, clip);
    ui_window_draw(&c, &d->w, r, wm.focus == &d->w, d->w.close, scale, &fonts);
    d->painted = true;
}

/* 1.3 stage 4a: a window's surface painted again where its look changed:
 * whole the first time, then its title bar and edges (with the corners'
 * squares). Each pixel gets the same value whatever the clip. 1.5 stage 9:
 * at the window's present size (its rectangle's), whole again whenever that
 * size changed (maximise, restore, a resize). */
static void refresh_surfaces(void)
{
    for (uint32_t i = 0; i < wm.n; i++) {
        struct desk_window *d = (struct desk_window *)wm.z[i];
        if (d->screen_paint) {
            refresh_screen_painted(d);
            continue;
        }
        if (!d->w.dirty)
            continue;
        d->w.dirty = false;
        if (!desk_from_surface(d))
            continue;
        int32_t w = d->w.r.w, h = d->w.r.h, R = ui_window_radius(scale), tb = ui_window_head_h(&d->w, scale);
        if (w != d->painted_w || h != d->painted_h)
            d->painted = false;
        struct rect whole = { 0, 0, w, h };
        struct rect parts[4] = {
            { 0, 0, w, tb > R ? tb : R }, { 0, 0, R, h }, { w - R, 0, R, h }, { 0, h - R, w, R },
        };
        int n = d->painted ? 4 : 1;
        for (int k = 0; k < n; k++) {
            struct ui_canvas c;
            ui_canvas_init(&c, &d->surf);
            ui_canvas_clip(&c, d->painted ? parts[k] : whole);
            ui_window_draw(&c, &d->w, whole, wm.focus == &d->w, d->w.close, scale, &fonts);
        }
        d->painted = true;
        d->painted_w = w;
        d->painted_h = h;
    }
}

/* 1.3 stage 4b: no mouse byte waiting: every byte queued is in a decoded
 * packet or was a bad byte (the queue empty, no packet begun); or no byte
 * has come for half a second (a dropped byte may leave a packet begun). */
static bool desk_settled(void)
{
    if (!mouse_present())
        return true;
    struct mouse_counts c;
    mouse_counts(&c);
    uint64_t now = timer_ticks();
    if (c.irq_bytes != desk_bytes_seen) {
        desk_bytes_seen = c.irq_bytes;
        desk_bytes_tick = now;
    }
    return c.queued == 3u * c.packets + c.bad_bytes || now - desk_bytes_tick >= 50;
}

/* 1.3 stage 7b: the middle value of v[0..n) (n > 0), sorted in place
 * (insertion sort: n is at most DESK_KEYS_KEPT). */
static uint64_t desk_median(uint64_t *v, uint32_t n)
{
    for (uint32_t i = 1; i < n; i++) {
        uint64_t x = v[i];
        uint32_t j = i;
        for (; j > 0 && v[j - 1] > x; j--)
            v[j] = v[j - 1];
        v[j] = x;
    }
    return n % 2 ? v[n / 2] : (v[n / 2 - 1] + v[n / 2]) / 2;
}

/* 1.3 stage 7b: the drag's damage and key-latency lines (report only). */
static void desk_log_drag_figures(uint64_t per)
{
    kserialf("desktop: damage during the drag: %llu rectangles merged into %llu, %llu pixels into %llu\n",
             (ull)desk_drag_rects_in, (ull)desk_drag_rects_out, (ull)desk_drag_px_in, (ull)desk_drag_px_out);
    if (!desk_drag_keys)
        return;
    uint32_t kept = desk_drag_keys - desk_drag_keys_lost;
    uint32_t most = 0;
    for (uint32_t i = 0; i < kept; i++) {
        desk_key_sorted[i] = desk_key_queued[i];
        if (desk_key_queued[i] > most)
            most = desk_key_queued[i];
    }
    uint64_t mid = desk_median(desk_key_cycles, kept), mid_waiting = desk_median(desk_key_sorted, kept);
    kserialf("desktop: keys during the drag: %u (%u kept for the median), from the key queue to the echo composed: "
             "median %llu us, longest %llu us; keys waiting then: median %llu, at most %u\n", desk_drag_keys, kept,
             (ull)fd_cycles_us(mid, per), (ull)fd_cycles_us(desk_key_longest, per), (ull)mid_waiting, most);
}

/* The marker of the last frame composed (test=desktop boots only, stage
 * 3) and the clock it shows; with desktoplog, first the burst's line when
 * more than one frame was composed since the last marker (report only).
 * 1.3 stage 8: on the default path the marker and the clock line only
 * with desktoplog (a test option), so a normal boot's serial log and
 * dmesg gain no line per frame. */
static void desk_log_frame(void)
{
    if (logging && desk_burst_frames > 1) {
        uint64_t ticks = timer_ticks() - desk_tick0;
        uint64_t per = ticks ? (fd_tsc() - desk_tsc0) / ticks : 0;
        kserialf("desktop: burst: %u frames composed (frames %u to %u), the longest composition %llu us (%llu "
                 "TSC cycles; %llu cycles per tick over %llu ticks)\n", desk_burst_frames, desk_burst_first,
                 desk_frame, (ull)fd_cycles_us(desk_burst_longest, per), (ull)desk_burst_longest, (ull)per,
                 (ull)ticks);
    }
    if (desk_in_drag && !wm.drag) {
        if (logging) {
            uint64_t ticks = timer_ticks() - desk_tick0;
            uint64_t per = ticks ? (fd_tsc() - desk_tsc0) / ticks : 0;
            kserialf("desktop: frames during the drag: %u composed, the longest composition %llu us (%llu TSC "
                     "cycles)\n", desk_drag_frames, (ull)fd_cycles_us(desk_drag_longest, per),
                     (ull)desk_drag_longest);
            desk_log_drag_figures(per);                 /* 1.3 stage 7b */
        }
        desk_in_drag = false;
        desk_drag_frames = 0;
        desk_drag_longest = 0;
        desk_drag_rects_in = desk_drag_rects_out = desk_drag_px_in = desk_drag_px_out = 0;
        desk_drag_keys = desk_drag_keys_lost = 0;
        desk_key_longest = 0;
    }
    desk_burst_frames = 0;
    desk_burst_longest = 0;
    desk_unlogged = false;
    if (!wanted && !logging)
        return;                         /* 1.3 stage 8: the default path without desktoplog */
    klogf("display: frame %u\n", desk_frame);
    kserialf("desktop: clock %s\n", clock);
    /* 1.3 stage 4b: desktoppanic, once the Console window's frame is shown. */
    if (desk_panic && console_win.w.open) {
        klogf("Desktop fault test: a panic with the Console window open (test option desktoppanic)\n");
        panic("Desktop test: a panic with the Console window open (on purpose).");
    }
}

/* 1.3 stage 7b: the keys taken since the last composition have their echo
 * composed now (at `now`); during a drag each is kept for the figures. */
static void desk_keys_composed(uint64_t now)
{
    for (uint32_t i = 0; desk_in_drag && i < desk_keys_pending; i++) {
        uint64_t c = now - desk_key_taken[i];
        if (c > desk_key_longest)
            desk_key_longest = c;
        if (desk_drag_keys - desk_drag_keys_lost < DESK_KEYS_KEPT) {
            desk_key_cycles[desk_drag_keys - desk_drag_keys_lost] = c;
            desk_key_queued[desk_drag_keys - desk_drag_keys_lost] = desk_key_waiting[i];
        } else {
            desk_drag_keys_lost++;
        }
        desk_drag_keys++;
    }
    desk_keys_pending = 0;
}

/* One composition of whatever is damaged; its frame is logged only once
 * settled (1.3 stage 4b): frames composed while mouse bytes wait are
 * counted, and the marker comes with the first settled pass. 1.3 stage 7b:
 * the damaged rectangles merged first (ui_damage_merge_overlaps). */
static void compose(void)
{
    desk_dock_step();                   /* 1.6a R4-2c */
    refresh_surfaces();
    if (comp_pending(&comp)) {
        uint64_t rects_in = comp.damage.n, px_in = 0, px_out = 0;
        for (uint32_t i = 0; i < comp.damage.n; i++)
            px_in += ui_rect_area(comp.damage.r[i]);
        ui_damage_merge_overlaps(&comp.damage);
        for (uint32_t i = 0; i < comp.damage.n; i++)
            px_out += ui_rect_area(comp.damage.r[i]);
        struct rect first = comp.damage.r[0];
        uint64_t t0 = fd_tsc();
        desk_occlude();                                 /* 1.6a R3 */
        uint32_t n = comp_compose(&comp);
        desk_occ_on = false;
        uint64_t took = fd_tsc() - t0;
        desk_frame = display_frame_done();
        if (!desk_burst_frames)
            desk_burst_first = desk_frame;
        desk_burst_frames++;
        if (took > desk_burst_longest)
            desk_burst_longest = took;
        if (wm.drag)
            desk_in_drag = true;
        if (desk_in_drag) {
            desk_drag_frames++;
            if (took > desk_drag_longest)
                desk_drag_longest = took;
            desk_drag_rects_in += rects_in;             /* 1.3 stage 7b */
            desk_drag_rects_out += n;
            desk_drag_px_in += px_in;
            desk_drag_px_out += px_out;
        }
        desk_keys_composed(t0 + took);
        desk_unlogged = true;
        if (logging)
            kserialf("desktop: composed %u rectangle%s, the first at (%d, %d) %dx%d\n", n, n == 1 ? "" : "s",
                     first.x, first.y, first.w, first.h);
    }
    if (desk_unlogged && desk_settled())
        desk_log_frame();
}

/* ---- The window events (desktoplog) ---- */

static const char *const close_states[UI_BUTTON_STATES] = { "normal", "hover", "pressed" };

/* 1.3 stage 5: the menus' events (ui_menus.h), as "desktop: menu ...",
 * "desktop: M button: ..." and "desktop: dialog ..." lines. */
/* 1.5 stage 15e: the M menu is the M panel ("M panel"). */
static const char *const desk_menu_names[] = { "M panel", "desktop", "Files item", "Files space",
                                                            "Trash item", "Trash space",       /* 1.5 stage 13 */
                                                            "Desktop item", "Trash icon",      /* 1.5 stage 15b */
                                                            /* 1.5 stage 15c (note (17)) */
                                                            "Window", "Window maximised", "Window min only",
                                                            "Window close only", "Taskbar button minimised",
                                                            "Taskbar button minimised no maximise", "taskbar",
                                                            "This PC card", "This PC space", "location",
                                                            "location open only", "location properties only",
                                                            "Trash place",
                                                            /* 1.5 stage 15d (note (17)(c)) */
                                                            "path bar part", "path bar folder shown", "text field",
                                                            "Console window", "Text Viewer", "About window",
                                                            /* 1.5 stage 15e (note (17)(d)) */
                                                            "M app tile", "M pinned tile",
                                                            /* 1.5 stage 15f (note (17)(e)) */
                                                            "Taskbar button", "Taskbar button maximised",
                                                            "Taskbar button min only", "Taskbar button close only",
                                                            "Taskbar pin",
                                                            /* 1.6 stage 3: the empty-space menus with Undo and
                                                             * Redo rows keep their menu's name */
                                                            "desktop", "desktop", "desktop", "Files space",
                                                            "Files space", "Files space",
                                                            "Files more",       /* 1.6a R3: the header's "..." */
                                                            "View", "Sort by", "New" };     /* 1.6a D2: child menus */
_Static_assert(sizeof(desk_menu_names) / sizeof(desk_menu_names[0]) == UI_MENU_KINDS,
               "desk_menu_names: one name per kind (1.6 stage 3)");
static const char *const desk_whys[] = { "the mouse", "the Super key", "Esc", "a click outside", "the Super key",
                                         "the M button", "a row chosen", "Cancel", "the close button",
                                         "the keyboard",       /* 1.5 stage 13: UI_WHY_KEYBOARD */
                                         "a tile's menu",      /* 1.5 stage 15e: UI_WHY_TILE_MENU (unused) */
                                         "the App grid button",       /* 1.6a R4-3: UI_WHY_APPS_BUTTON */
                                         /* 1.6a D2: UI_WHY_REST, _LEFT, _ANOTHER_ROW, _CHILD */
                                         "a rest on its row", "Left", "another row", "its child menu closing" };
_Static_assert(sizeof(desk_whys) / sizeof(desk_whys[0]) == UI_WHY_CHILD + 1, "desk_whys: one per reason");

/* 1.5 stage 13: a Files menu's rows as one '0' or '1' each (row k bit k). */
static void desk_row_flags(uint16_t bits, int rows, char out[UI_MENU_ROWS_MAX + 1])
{
    int k = 0;
    for (; k < rows && k < UI_MENU_ROWS_MAX; k++)
        out[k] = (bits >> k) & 1u ? '1' : '0';
    out[k] = '\0';
}
static const char *const desk_m_states[4] = { "normal", "hover", "pressed", "open" };
/* 1.5 stage 6: the power dialog's parts in the events' order (ui_menus.h). */
static const char *const desk_dlg_parts[4] = { "Cancel", "Restart", "Shut down", "the close button" };

/* 1.5 stage 15e: row `row` of a menu of kind k for the log (the M panel's
 * tiles: the apps', the pins' from files_app, Power... after the last). */
static const char *desk_row_label(const struct ui_menus_event *e)
{
    enum ui_menu_kind k = e->menu;
    int row = e->row;
    uint32_t tiles = e->tiles;
    if (k != UI_MENU_M)     /* 1.6 stage 3: Undo and Redo rows named by their action */
        return ui_menu_label_top(k, row, e->alt, e->undo_act, e->redo_act);
    if (row == (int)tiles)
        return ui_menu_label(UI_MENU_M, UI_MENU_APPS);
    if (row == (int)tiles + 1)
        return "All apps";              /* 1.6a R4-3 */
    if (row >= 0 && row < UI_MENU_APPS)
        return ui_menu_label(UI_MENU_M, row);
    const struct ui_menu_tile *t = files_app_panel_tiles();
    return t && row >= 0 && row < (int)tiles && t[row].label ? t[row].label : "?";
}

/* 1.6a R4-3: the App grid item's name in its lines ("?" for an item with
 * none: the fresh-eyes review's NIT, items past the apps have no label). */
static const char *desk_grid_label(int row)
{
    const char *l = row >= 0 ? ui_appgrid_item(row).label : 0;
    return l ? l : "?";
}

static void desk_log_menus(void)
{
    for (uint32_t i = 0; logging && i < desk_menus.n_ev; i++) {
        const struct ui_menus_event *e = &desk_menus.ev[i];
        const char *menu = desk_menu_names[(uint32_t)e->menu < UI_MENU_KINDS ? (uint32_t)e->menu : 0u];
        switch (e->kind) {
        case UI_MEV_MENU_OPEN:
            /* 1.5 stage 13: with its greyed and ticked rows (1.5 stage 15b: the desktop menu too) */
            if (e->menu >= UI_MENU_FILES_ITEM || e->menu == UI_MENU_DESKTOP) {
                char grey[UI_MENU_ROWS_MAX + 1], tick[UI_MENU_ROWS_MAX + 1];
                char alt[UI_MENU_ROWS_MAX + 1];
                int rows = ui_menu_rows(e->menu);
                desk_row_flags(e->greyed, rows, grey);
                desk_row_flags(e->ticked, rows, tick);
                desk_row_flags(e->alt, rows, alt);  /* 1.5 stage 15e: " alt <bits>" only when a row shows Unpin */
                bool named = e->why == UI_WHY_KEYBOARD || e->why == UI_WHY_CHILD;     /* 1.6a D2: the row selected */
                kserialf("desktop: menu %s opened by %s at (%d, %d) %dx%d, greyed %s ticked %s%s%s%s%s%s\n", menu,
                         desk_whys[e->why], e->r.x, e->r.y, e->r.w, e->r.h, grey, tick, e->alt ? " alt " : "",
                         e->alt ? alt : "",
                         !named ? "" : e->row >= 0 ? ", " : ", no row selected",
                         named && e->row >= 0 ? desk_row_label(e) : "", named && e->row >= 0 ? " selected" : "");
                break;
            }
            /* 1.5 stage 15e: the M panel shown again after a tile's menu (Esc, a press on the panel, Unpin) */
            if (e->why == UI_WHY_TILE_MENU) {
                kserialf("desktop: menu %s shown again at (%d, %d) %dx%d, %u tiles, %s selected\n", menu, e->r.x,
                         e->r.y, e->r.w, e->r.h, (uint32_t)e->tiles,
                         e->row >= 0 ? desk_row_label(e) : "nothing");
                break;
            }
            /* 1.5 stage 15e: the M panel with its tiles; by the Super key its first tile selected */
            kserialf("desktop: menu %s opened by %s at (%d, %d) %dx%d, %u tiles%s%s%s\n", menu, desk_whys[e->why],
                     e->r.x, e->r.y, e->r.w, e->r.h, (uint32_t)e->tiles, e->why == UI_WHY_KEY ? ", " : "",
                     e->why == UI_WHY_KEY ? desk_row_label(e) : "",
                     e->why == UI_WHY_KEY ? " selected" : "");
            break;
        case UI_MEV_MENU_SELECT:
            if (e->row < 0)
                kserialf("desktop: menu %s: no row selected\n", menu);
            else
                kserialf("desktop: menu %s: %s selected (%s)\n", menu,
                         desk_row_label(e), e->ring ? "the keyboard" : "the pointer");
            break;
        case UI_MEV_MENU_CHOSEN:
            kserialf("desktop: menu %s: %s chosen\n", menu, desk_row_label(e));
            break;
        case UI_MEV_MENU_CLOSE:
            kserialf("desktop: menu %s closed (%s)\n", menu, desk_whys[e->why]);
            break;
        case UI_MEV_M_STATE:
            kserialf("desktop: M button: %s\n", desk_m_states[e->state & 3]);
            break;
        case UI_MEV_DLG_OPEN:
            kserialf("desktop: dialog Power opened at (%d, %d) %dx%d, Cancel focused%s\n", e->r.x, e->r.y, e->r.w,
                     e->r.h, e->ring ? " (the focus ring on)" : "");
            break;
        case UI_MEV_DLG_FOCUS:
            kserialf("desktop: dialog Power: %s focused\n", desk_dlg_parts[e->row < 0 || e->row > 2 ? 0 : e->row]);
            break;
        case UI_MEV_DLG_STATE:
            kserialf("desktop: dialog Power: %s %s\n", desk_dlg_parts[e->row < 0 || e->row > 3 ? 3 : e->row],
                     close_states[e->state < 0 || e->state > 2 ? 0 : e->state]);
            break;
        case UI_MEV_DLG_CLOSE:
            kserialf("desktop: dialog Power closed (%s)\n", desk_whys[e->why]);
            break;
        case UI_MEV_RESTART:
            kserialf("desktop: dialog Power: Restart chosen\n");
            break;
        case UI_MEV_SHUTDOWN:
            kserialf("desktop: dialog Power: Shut down chosen\n");
            break;
        case UI_MEV_MENU_PAGE:          /* 1.5 stage 15e: the M panel's pages */
            kserialf("desktop: menu %s page %d of %u\n", menu, e->state + 1, (uint32_t)e->pages);
            break;
        case UI_MEV_MENU_SEARCH:        /* 1.6a R4-3: the query as typed so far (the state page's) */
            if (e->state < 0)
                kserialf("desktop: menu %s search cleared\n", menu);
            else
                kserialf("desktop: menu %s search '%s': %d %s\n", menu, desk_query ? desk_query : "", e->state,
                         e->state == 1 ? "app" : "apps");
            break;
        case UI_MEV_MENU_FIELD:
            kserialf("desktop: menu %s: the search field focused\n", menu);
            break;
        /* 1.6a R4-3: the App grid */
        case UI_MEV_GRID_OPEN:
            kserialf("desktop: App grid opened by %s, %u apps, %d x %d a page%s%s%s\n",
                     e->why == UI_WHY_KEY ? "the keyboard" : "the mouse", (uint32_t)e->tiles,
                     ui_appgrid_cols(&desk_menus.grid), ui_appgrid_rows(&desk_menus.grid),
                     e->row >= 0 ? ", " : "", e->row >= 0 ? desk_grid_label(e->row) : "",
                     e->row >= 0 ? " selected" : "");
            break;
        case UI_MEV_GRID_CLOSE:
            kserialf("desktop: App grid closed (%s)\n", desk_whys[e->why]);
            break;
        case UI_MEV_GRID_SELECT:
            if (e->row < 0)
                kserialf("desktop: App grid: nothing selected\n");
            else
                kserialf("desktop: App grid: %s selected (%s)\n", desk_grid_label(e->row),
                         e->ring ? "the keyboard" : "the pointer");
            break;
        case UI_MEV_GRID_CHOSEN:
            kserialf("desktop: App grid: %s chosen\n", desk_grid_label(e->row));
            break;
        case UI_MEV_GRID_SEARCH:
            if (e->state < 0)
                kserialf("desktop: App grid search cleared\n");
            else
                kserialf("desktop: App grid search '%s': %d %s\n", desk_grid_query ? desk_grid_query : "",
                         e->state, e->state == 1 ? "app" : "apps");
            break;
        case UI_MEV_GRID_PAGE:
            kserialf("desktop: App grid page %d of %u\n", e->state + 1, (uint32_t)e->pages);
            break;
        case UI_MEV_GRID_FIELD:
            kserialf("desktop: App grid: the search field focused\n");
            break;
        case UI_MEV_APPS_STATE:
            kserialf("desktop: App grid button: %s\n", desk_m_states[e->state & 3]);
            break;
        }
    }
    if (logging && desk_menus.lost_ev) {
        kserialf("desktop: %u menu events not logged (the list was full)\n", desk_menus.lost_ev);
        desk_menus.lost_ev = 0;
    }
    ui_menus_clear_events(&desk_menus);
}

/* 1.5 stage 9b: a shortcut's line (ui_wm_shortcut's event). */
static void desk_log_shortcut(const struct ui_wm_event *e)
{
    static const char *const names[] = {
        [UI_SC_UP] = "Super+Up", [UI_SC_DOWN] = "Super+Down", [UI_SC_LEFT] = "Super+Left",
        [UI_SC_RIGHT] = "Super+Right", [UI_SC_SHOW_DESKTOP] = "Super+D", [UI_SC_MINIMISE_ALL] = "Super+M",
        [UI_SC_RESTORE_ALL] = "Super+Shift+M", [UI_SC_ABOUT] = "Super+Pause", [UI_SC_CLOSE] = "Alt+F4",
    };
    const char *n = (uint32_t)e->sc < sizeof(names) / sizeof(names[0]) && names[e->sc] ? names[e->sc] : "?";
    const char *wins = e->count == 1 ? "window" : "windows";
    if (e->sc == UI_SC_SHOW_DESKTOP)
        kserialf("desktop: shortcut %s: %u %s %s\n", n, e->count, wins, e->restored ? "restored" : "minimised");
    else if (e->sc == UI_SC_MINIMISE_ALL)
        kserialf("desktop: shortcut %s: %u %s minimised\n", n, e->count, wins);
    else if (e->sc == UI_SC_RESTORE_ALL)
        kserialf("desktop: shortcut %s: %u %s restored\n", n, e->count, wins);
    else if (e->sc == UI_SC_ABOUT || e->count)
        kserialf("desktop: shortcut %s\n", n);
    else
        kserialf("desktop: shortcut %s: nothing to do\n", n);
}

/* 1.5 stage 12: a Files or Text Viewer window the window manager closed
 * (its close button, Esc, Alt+F4, a middle click) gives its memory back. */
static void desk_files_check(void)
{
    if (desk_files_was_open && !files_win.w.open)
        files_app_closed(&files_win.w);
    if (desk_viewer_was_open && !viewer_win.w.open)
        files_app_closed(&viewer_win.w);
    desk_files_was_open = files_win.w.open;
    desk_viewer_was_open = viewer_win.w.open;
}

/* 1.5 stage 15f: the taskbar laid out again (files_app_taskbar_layout)
 * after a window opened or closed. */
static bool desk_relayout;

/* 1.6a R4 (the owner's decision Q7): a dragged window stays translucent,
 * so R3's drag watch (its redraw and its "drawn opaque" and "translucent
 * again" lines when the dragged window changed) is gone. */
static void log_events(void)
{
    desk_files_check();
    for (uint32_t i = 0; i < wm.n_ev; i++) {
        enum ui_wm_event_kind k = wm.ev[i].kind;
        if (k == UI_EV_OPEN || k == UI_EV_CLOSE_BUTTON || k == UI_EV_CLOSE_ESC || k == UI_EV_CLOSE_MIDDLE ||
            k == UI_EV_CLOSE_KEY || k == UI_EV_CLOSE_MENU)
            desk_relayout = true;
    }
    /* 1.5 stage 15b (C7): the desktop gained the focus (no window focused
     * any more): its icons read again. */
    for (uint32_t i = 0; i < wm.n_ev; i++)
        if (wm.ev[i].kind == UI_EV_UNFOCUS)
            files_app_desk_focus();
    desk_log_menus();
    if (!logging) {
        ui_wm_clear_events(&wm);
        if (desk_relayout) {
            desk_relayout = false;
            files_app_taskbar_layout();     /* 1.5 stage 15f */
            ui_wm_clear_events(&wm);
        }
        return;
    }
    for (uint32_t i = 0; i < wm.n_ev; i++) {
        const struct ui_wm_event *e = &wm.ev[i];
        const char *name = e->w ? e->w->name : "";
        switch (e->kind) {
        case UI_EV_OPEN:
            kserialf("desktop: open %s at (%d, %d) %dx%d\n", name, e->r.x, e->r.y, e->r.w, e->r.h);
            break;
        case UI_EV_RAISE:
            kserialf("desktop: raise %s\n", name);
            break;
        case UI_EV_FOCUS:
            kserialf("desktop: focus %s\n", name);
            break;
        case UI_EV_UNFOCUS:
            kserialf("desktop: focus none\n");
            break;
        case UI_EV_DRAG:
            kserialf("desktop: drag %s to (%d, %d) %dx%d\n", name, e->r.x, e->r.y, e->r.w, e->r.h);
            break;
        case UI_EV_CLOSE_BUTTON:
            kserialf("desktop: close %s (the close button)\n", name);
            break;
        case UI_EV_CLOSE_ESC:
            kserialf("desktop: close %s (Esc)\n", name);
            break;
        case UI_EV_CLOSE_STATE:
            kserialf("desktop: close button of %s: %s\n", name, close_states[e->state]);
            break;
        /* 1.5 stage 8 (C4) */
        case UI_EV_MINIMISE:
            kserialf("desktop: minimise %s\n", name);
            break;
        case UI_EV_RESTORE:
            kserialf("desktop: restore %s\n", name);
            break;
        case UI_EV_MAXIMISE:
            kserialf("desktop: maximise %s to (%d, %d) %dx%d\n", name, e->r.x, e->r.y, e->r.w, e->r.h);
            break;
        case UI_EV_UNMAXIMISE:
            kserialf("desktop: unmaximise %s to (%d, %d) %dx%d\n", name, e->r.x, e->r.y, e->r.w, e->r.h);
            break;
        case UI_EV_CLOSE_MIDDLE:
            kserialf("desktop: close %s (middle click)\n", name);
            break;
        case UI_EV_MIN_STATE:
            kserialf("desktop: minimise button of %s: %s\n", name, close_states[e->state]);
            break;
        case UI_EV_MAX_STATE:
            kserialf("desktop: maximise button of %s: %s\n", name, close_states[e->state]);
            break;
        case UI_EV_TASK_STATE:
            kserialf("desktop: taskbar button %s: %s\n", name, close_states[e->state]);
            break;
        case UI_EV_SWITCH_SELECT:
            kserialf("desktop: switch: %s marked (Alt+Tab)\n", name);
            break;
        case UI_EV_SWITCH_CHOSEN:
            kserialf("desktop: switch: %s chosen (Alt released)\n", name);
            break;
        case UI_EV_SWITCH_CANCEL:
            kserialf("desktop: switch: cancelled (Esc)\n");
            break;
        case UI_EV_RESIZE:                  /* 1.5 stage 9 */
            kserialf("desktop: resize %s to (%d, %d) %dx%d\n", name, e->r.x, e->r.y, e->r.w, e->r.h);
            break;
        /* 1.5 stage 9b */
        case UI_EV_SNAP:
            kserialf("desktop: snap %s to the %s half (%d, %d) %dx%d\n", name,
                     e->count == UI_SNAP_LEFT ? "left" : "right", e->r.x, e->r.y, e->r.w, e->r.h);
            break;
        case UI_EV_UNSNAP:
            kserialf("desktop: unsnap %s to (%d, %d) %dx%d\n", name, e->r.x, e->r.y, e->r.w, e->r.h);
            break;
        case UI_EV_CLOSE_KEY:
            kserialf("desktop: close %s (Alt+F4)\n", name);
            break;
        case UI_EV_CLOSE_MENU:              /* 1.5 stage 15c */
            kserialf("desktop: close %s (its menu)\n", name);
            break;
        case UI_EV_SHORTCUT:
            desk_log_shortcut(e);
            break;
        /* 1.5 stage 15f (note (17)(e)) */
        case UI_EV_PIN_STATE:
            kserialf("desktop: taskbar pin %s: %s\n", e->text ? e->text : "?", close_states[e->state]);
            break;
        case UI_EV_PIN_OPEN:
            kserialf("desktop: taskbar pin %s clicked\n", e->text ? e->text : "?");
            break;
        case UI_EV_TIP_SHOW:
            kserialf("desktop: tooltip '%s' shown at (%d, %d) %dx%d\n", e->text ? e->text : "", e->r.x, e->r.y, e->r.w,
                     e->r.h);
            break;
        case UI_EV_TIP_HIDE:
            kserialf("desktop: tooltip hidden\n");
            break;
        case UI_EV_TASK_FOCUS:
            kserialf("desktop: taskbar focus %u '%s'\n", e->count, e->text ? e->text : "");
            break;
        case UI_EV_TASK_UNFOCUS:
            kserialf("desktop: taskbar focus left\n");
            break;
        }
    }
    if (wm.lost_ev) {
        kserialf("desktop: %u window events not logged (the list was full)\n", wm.lost_ev);
        wm.lost_ev = 0;
    }
    ui_wm_clear_events(&wm);
    if (desk_relayout) {                    /* 1.5 stage 15f: its own lines on the next call */
        desk_relayout = false;
        files_app_taskbar_layout();
    }
}

/* 1.5 stage 15f: the taskbar's pins from files_app (ui_wm_set_pins). */
static void desk_taskbar_pins(uint32_t n, const struct ui_task_pin *pins)
{
    ui_wm_set_pins(&wm, n, pins);
    if (logging)                        /* 1.6a R4-2c: the owner's pins (the fixed ones not counted) */
        kserialf("desktop: taskbar pins %u\n", wm.npins - wm.nfixed);
}

/* ---- The background cache (slot 506's third area) ---- */

/* Maps `pages` frames of free RAM from page `first` of the area; on a
 * failure every frame mapped is returned and *why says why. */
static bool map_pages(uint32_t first, uint32_t pages, uint32_t *tables, const char **why, uint32_t *done)
{
    uint32_t before = paging_stats()->page_tables;
    uint64_t flags = PTE_WRITE | paging_nx_flag(), base = VM_DESKTOP_BASE + (uint64_t)first * VM_PAGE_SIZE;
    *why = 0;
    for (*done = 0; *done < pages; (*done)++) {
        uint32_t frame = memory_alloc_page();
        if (!frame) {
            *why = "no free page";
            break;
        }
        enum vmm_result r = paging_map(base + (uint64_t)*done * VM_PAGE_SIZE, frame, flags);
        if (r != VMM_OK) {
            memory_free_page(frame);
            *why = vmm_result_str(r);
            break;
        }
    }
    *tables = paging_stats()->page_tables - before;
    if (!*why)
        return true;
    for (uint32_t i = 0; i < *done; i++) {
        uint64_t phys = 0;
        if (paging_unmap(base + (uint64_t)i * VM_PAGE_SIZE, &phys) == VMM_OK)
            memory_free_page((uint32_t)phys);
    }
    return false;
}

static bool map_cache(const struct desktop_cache_plan *p, uint32_t *tables)
{
    const char *why;
    uint32_t done;
    if (map_pages(0, p->pages, tables, &why, &done))
        return true;
    klogf("Desktop: background not cached (page %u of %u not mapped: %s; %u frames returned): drawn per "
          "damaged rectangle\n", done + 1, p->pages, why, done);
    return false;
}

static void plan_cache(uint32_t free_pages)
{
    const struct fb_info *fi = display_info();
    const struct fb_plan *fp = display_slot_plan();
    if (nocache || !fp) {
        klogf("Desktop: background not cached (test option desktopnocache): drawn per damaged rectangle\n");
        return;
    }
    struct desktop_cache_plan p;
    if (!desktop_plan_cache(fi->width, fi->height, fi->bytes_per_pixel, fp->bb_pages + fp->tables,
                            free_pages, &p)) {
        klogf("Desktop: background not cached (%u pages over the share): drawn per damaged rectangle\n", p.over);
        return;
    }
    uint32_t tables;
    if (!map_cache(&p, &tables))
        return;
    cached = surface_init(&cache, (void *)(uintptr_t)VM_DESKTOP_BASE, fi->width, fi->height, p.pitch,
                          fi->bytes_per_pixel);
    if (!cached)
        return;
    desktop_draw_background(&cache, &lay, &wp, (struct rect){ 0, 0, (int32_t)fi->width, (int32_t)fi->height });
    klogf("Desktop: slot 506: background cache at 0x%016llx (%u pages of free RAM, pitch %u), %u page tables; "
          "the display's pages %u of a share of %u (a quarter of %u free pages)\n", (ull)VM_DESKTOP_BASE,
          p.pages, p.pitch, tables, p.display, p.share, p.free_pages);
}

/* ---- The window surfaces (1.3 stage 4a; after the cache, C4) ---- */

static void plan_surface(struct desktop_area *area, struct desk_window *d)
{
    const struct fb_info *fi = display_info();
    uint32_t sw, sh;                    /* 1.5 stage 9: a resizable window's is screen-wide */
    desktop_surface_size(d->w.resizable, (uint32_t)d->w.w, (uint32_t)d->w.h, fi->width, (uint32_t)lay.bar.y, &sw,
                         &sh);
    uint32_t pitch = sw * fi->bytes_per_pixel;
    uint32_t pages = desktop_surface_pages(sw, sh, fi->bytes_per_pixel);
    if (nosurface) {
        klogf("Desktop: window %s drawn on exposure (test option desktopnosurface)\n", d->w.name);
        return;
    }
    struct desktop_area_item it;
    if (!desktop_area_plan(area, pages, &it)) {
        klogf("Desktop: window %s drawn on exposure (its surface, %u pages, does not fit the share: %u pages "
              "over)\n", d->w.name, pages, it.over);
        return;
    }
    uint32_t tables, done;
    const char *why;
    if (!map_pages(it.first, pages, &tables, &why, &done)) {
        klogf("Desktop: window %s drawn on exposure (page %u of %u of its surface not mapped: %s; %u frames "
              "returned)\n", d->w.name, done + 1, pages, why, done);
        return;
    }
    desktop_area_take(area, &it);
    uint64_t va = VM_DESKTOP_BASE + (uint64_t)it.first * VM_PAGE_SIZE;
    d->has_surface = surface_init(&d->surf, (void *)(uintptr_t)va, sw, sh, pitch, fi->bytes_per_pixel);
    klogf("Desktop: slot 506: window surface %s at 0x%016llx (%u pages of free RAM, %ux%u, pitch %u), %u page "
          "tables; the display's pages %u of a share of %u\n", d->w.name, (ull)va, pages, sw, sh, pitch,
          tables, it.display, area->share);
}

static void plan_surfaces(uint32_t free_pages)
{
    const struct fb_plan *fp = display_slot_plan();
    if (!fp) {
        klogf("Desktop: windows drawn on exposure (no display plan)\n");
        return;
    }
    struct desktop_area area;
    desktop_area_init(&area, fp->bb_pages + fp->tables, free_pages);
    if (cached)
        area.pages = desktop_surface_pages(cache.width, cache.height, cache.bytes_per_pixel);
    plan_surface(&area, &console_win);
    /* 1.6a R4-2 (the owner's option (a)): Files' surface, painted in the
     * screen's coordinates, planned before About's (Files is opened far
     * more often); screen-wide as a resizable window's where the share has
     * room for it (files_app_open makes Files resizable; here before
     * files_app_setup names it), else at Files' own size (its default
     * window, UI_FILES_W_DP x UI_FILES_H_DP: from it while it is no
     * larger, on exposure when larger, maximised for example); with no room
     * for that either, drawn on exposure as before (plan_surface's line).
     * At 128 MiB: screen-wide at 1024x768 and 1920x1080 (where About is
     * then drawn on exposure), its own size at 2560x1440 (part 10's
     * sessions F1-F3). */
    files_win.w.name = "Files";
    files_win.w.resizable = true;
    files_win.screen_paint = true;
    {
        const struct fb_info *fi = display_info();
        uint32_t wide = desktop_surface_pages(fi->width, (uint32_t)lay.bar.y, fi->bytes_per_pixel);
        struct desktop_area_item it;
        if (!nosurface && !desktop_area_plan(&area, wide, &it)) {
            klogf("Desktop: window Files: the screen-wide surface, %u pages, does not fit the share: %u pages over; "
                  "its own size tried (drawn on exposure while larger)\n", wide, it.over);
            files_win.w.resizable = false;
            files_win.w.w = ui_px(UI_FILES_W_DP, scale);
            files_win.w.h = ui_px(UI_FILES_H_DP, scale);
        }
    }
    plan_surface(&area, &files_win);
    files_win.w.resizable = true;
    plan_surface(&area, &about_win);
    plan_surface(&area, &settings_win);     /* 1.6a S4c-2: last; on exposure where the share is full */
    uint32_t tables, pages;
    paging_slot_figures(VM_DISPLAY_INDEX, &tables, &pages);
    klogf("Desktop: slot 506 with the window surfaces: %u page tables, %u pages mapped (walked)\n", tables, pages);
}

/* ---- The windows ---- */

/* 1.3 stage 4b: the Console window's client, the grid as vga_shadow holds
 * it (ui_console.h): on its surface when painted whole or its edges
 * again, and on the back buffer when it has no surface (A1). */
static void desk_console_paint(const struct ui_canvas *c, struct rect r, void *ctx)
{
    (void)ctx;
    const struct vga_shadow *v = vga_text_shadow();
    struct ui_console_grid g = { v->cells, v->palette, v->cursor_visible, v->cursor_row, v->cursor_col };
    ui_console_paint(c, r, scale, ui_fonts_mono(&fonts), &g);     /* 1.6a R2: monospace */
    if (desk_csel_in_paint)
        desk_console_sel_paint(c, r);       /* 1.6a R3-2: inside the frame */
}

/* 1.3 stage 4b: fbcon's changed cells (fbcon_window), in the window's
 * coordinates; nothing while the window is hidden (its surface keeps
 * them, and opening it damages it whole). */
static void desk_console_damage(struct rect r)
{
    if (!console_win.w.open)
        return;
    r.x += console_win.w.r.x;
    r.y += console_win.w.r.y;
    comp_damage(&comp, r);
}

static void setup_windows(const struct fb_info *fi, const struct fbcon_layout *cl)
{
    int32_t w, h;
    ui_fonts_for_scale(scale, &fonts);
    ui_console_size(scale, cl->font, &w, &h);
    /* Field by field (the structs are static, zero already): no struct
     * copy the compiler could turn into a library call. */
    console_win.w.name = "Console";
    console_win.w.title = "Console";
    console_win.w.icon = UI_ICON_CONSOLE;
    console_win.w.w = w;
    console_win.w.h = h;
    console_win.w.paint = desk_console_paint;   /* 1.3 stage 4b */
    console_win.w.buttons = UI_WIN_MINIMISE;    /* 1.5 stage 8: 80x25 stays: minimise only (C4) */
    console_win.w.pin_key = "Console";          /* 1.5 stage 15f: the app's taskbar pin */
    console_win.w.tile = UI_TILE_CONSOLE;       /* 1.6a R4-2c */
    console_win.w.fx = true;                    /* 1.6a R3: the v0.3 frame on every window */
    ksnprintf(about_display, sizeof(about_display), "%ux%ux%u", fi->width, fi->height, fi->bpp);
    ksnprintf(about_memory, sizeof(about_memory), "%u MB", usable_mb);
    ui_about_setup(&about, scale, &fonts, MADIRE_OS_VERSION, loader_name, about_display, about_memory,
                   about_scratch, UI_ABOUT_SCRATCH);
    /* 1.4 stage 12 (C10): Disk mode's Mode row and Restart line; Live mode
     * keeps 1.3's. The mount happened before the desktop starts. */
    if (ext2_disk_mounted()) {
        bool rw = ext2_disk_rw();
        about_mode = rw ? UI_ABOUT_MODE_DISK : UI_ABOUT_MODE_DISKRO;
        ui_about_set_mode(&about, about_mode);
        ui_dialog_set_line2(rw ? UI_DIALOG_LINE2_DISK : UI_DIALOG_LINE2_DISKRO);
    }
    ui_about_size(scale, &w, &h);
    about_win.w.name = "About";
    about_win.w.title = UI_ABOUT_TITLE;
    about_win.w.icon = UI_ICON_ABOUT;
    about_win.w.w = w;
    about_win.w.h = h;
    about_win.w.esc_closes = true;
    about_win.w.pin_key = "About";              /* 1.5 stage 15f */
    about_win.w.tile = UI_TILE_ABOUT;           /* 1.6a R4-2c */
    about_win.w.buttons = UI_WIN_MINIMISE | UI_WIN_MAXIMISE;   /* 1.5 stage 8 (C4) */
    about_win.w.resizable = true;       /* 1.5 stage 9 (C4): it grows; its own size is the smallest */
    about_win.w.min_w = w;
    about_win.w.min_h = h;
    about_win.w.fx = true;              /* 1.6a R1 (decision Q2): the v0.3 frame; R3: every window */
    about_win.w.paint = ui_about_paint;
    about_win.w.ctx = &about;
    /* 1.6a S4c-2: Settings: 720 x 552 dp, 528 high where that does not fit
     * above the taskbar; the smallest 720 x 528 dp, or its own size. */
    struct ui_window *sw = &settings_win.w;
    sw->name = UI_SETTINGS_TITLE;
    sw->title = UI_SETTINGS_TITLE;
    sw->icon = UI_ICON_SETTINGS;
    sw->w = ui_px(UI_SETTINGS_W_DP, scale);
    sw->h = ui_px(UI_SETTINGS_H_DP, scale);
    if (sw->h > lay.bar.y)
        sw->h = ui_px(UI_SETTINGS_MIN_H_DP, scale);
    if (sw->w > (int32_t)fi->width)
        sw->w = (int32_t)fi->width;
    if (sw->h > lay.bar.y)
        sw->h = lay.bar.y;
    sw->min_w = sw->w;
    sw->min_h = ui_px(UI_SETTINGS_MIN_H_DP, scale);
    if (sw->min_h > sw->h)
        sw->min_h = sw->h;
    sw->esc_closes = true;
    sw->pin_key = UI_SETTINGS_TITLE;
    sw->tile = UI_TILE_SETTINGS;
    sw->buttons = UI_WIN_MINIMISE | UI_WIN_MAXIMISE;
    sw->resizable = true;
    sw->grows = true;
    sw->header = true;                  /* no grip set: the whole header moves it */
    sw->fx = true;
    sw->paint = ui_settings_paint;
    sw->ctx = &desk_set;
    settings_win.screen_paint = true;
    desk_set.scale = scale;
    desk_set.fonts = fonts;
    size_t need = ui_about_scratch(scale, fi->width, fi->height);
    if (need > UI_ABOUT_SCRATCH)
        klogf("Desktop: the About window's wordmark needs %u coverage entries (%u kept): not drawn whole\n",
              (uint32_t)need, (uint32_t)UI_ABOUT_SCRATCH);
}

/* The About window's values in full (the window may show them cut, ui_about.h). */
static void desk_about_values(void)
{
    const char *full[UI_ABOUT_ROWS] = { MADIRE_OS_VERSION, loader_name, about_display, about_memory,
                                        about_mode };
    if (logging)
        for (int i = 0; i < UI_ABOUT_ROWS; i++)
            kserialf("desktop: about %s: %s\n", ui_about_labels[i], full[i]);
}

/* The test-only way to open a window in stage 4a (stage 5's menus open it). */
static void open_about(void)
{
    if (!ui_wm_open(&wm, &about_win.w))
        return;
    desk_about_values();
    log_events();
}

/* ---- 1.5 stage 15d (docs/plans/1.5.md, note (17)(c)): the Console
 * window's selection, Copy, Paste and Select all; the About window's Copy.
 * The text clipboard is Files' (files_app.h); the log never holds the
 * text. ---- */

/* The selection changed: its cells drawn again; desktoplog "desktop:
 * console sel <a> <b>" (the cells [a, b) reversed; 0 0 for none), the
 * line tests/qmp_desktop.py draws the window's selection from. */
static void desk_console_sel_damage(void)
{
    struct files_app_csel *cs = files_app_console_sel();
    if (logging && cs) {
        uint32_t a = cs->on ? (cs->anchor < cs->end ? cs->anchor : cs->end) : 0u;
        uint32_t b = cs->on ? (cs->anchor < cs->end ? cs->end : cs->anchor) : 0u;
        kserialf("desktop: console sel %u %u\n", a, b);
    }
    if (console_win.w.open && !console_win.w.minimised)
        comp_damage(&comp, ui_console_client(console_win.w.r, scale, ui_fonts_mono(&fonts)));
}

/* The left button in the Console window (`on`: its body under the
 * pointer): a press in the grid clears the selection and starts a drag; a
 * drag moves its end; the release ends it. */
static void desk_console_pointer(bool on, int32_t x, int32_t y, bool down, bool up)
{
    struct files_app_csel *cs = files_app_console_sel();
    if (!cs)
        return;
    struct rect cl = ui_console_client(console_win.w.r, scale, ui_fonts_mono(&fonts));
    if (down && on && ui_rect_contains(cl, x, y)) {
        bool was = cs->on;
        cs->anchor = cs->end = (uint16_t)ui_console_boundary(console_win.w.r, scale, ui_fonts_mono(&fonts), x, y);
        cs->on = false;
        cs->drag = true;
        if (was)
            desk_console_sel_damage();
        return;
    }
    if (!cs->drag || down)
        return;
    uint16_t e = (uint16_t)ui_console_boundary(console_win.w.r, scale, ui_fonts_mono(&fonts), x, y);
    if (e != cs->end) {
        cs->end = e;
        cs->on = cs->end != cs->anchor;
        desk_console_sel_damage();
    }
    if (up) {
        cs->drag = false;
        if (cs->on)
            klogf("Desktop: Console window: %u cells selected\n",
                  (uint32_t)(cs->anchor < cs->end ? cs->end - cs->anchor : cs->anchor - cs->end));
    }
}

static void desk_console_copy(void)
{
    struct files_app_csel *cs = files_app_console_sel();
    struct ui_textclip *clip = files_app_textclip();
    if (!cs || !clip) {
        (void)files_app_text_copied("", 0, "the Console window");     /* logs: no text clipboard */
        return;
    }
    if (!cs->on || cs->anchor == cs->end) {
        klogf("Desktop: Console window: Copy: nothing selected\n");
        return;
    }
    uint32_t a = cs->anchor < cs->end ? cs->anchor : cs->end, b = cs->anchor < cs->end ? cs->end : cs->anchor;
    const struct vga_shadow *v = vga_text_shadow();
    struct ui_console_grid g = { v->cells, v->palette, false, 0, 0 };
    uint32_t n = ui_console_text(&g, a, b, clip->buf, UI_TEXTCLIP_MAX);
    (void)files_app_text_copied(clip->buf, n, "the Console window");
}

static void desk_console_select_all(void)
{
    struct files_app_csel *cs = files_app_console_sel();
    if (!cs)
        return;
    cs->anchor = 0;
    cs->end = UI_CONSOLE_COLS * UI_CONSOLE_ROWS;
    cs->on = true;
    cs->drag = false;
    desk_console_sel_damage();
    klogf("Desktop: Console window: all %u cells selected\n", (uint32_t)(UI_CONSOLE_COLS * UI_CONSOLE_ROWS));
}

/* Paste: the clipboard's first line (printable characters) typed into the
 * line being edited (console_paste), never Enter, never logged. */
static void desk_console_paste(void)
{
    char line[96];
    uint32_t n = files_app_text_line(line, sizeof(line));
    if (n == 0) {
        klogf("Desktop: Console window: Paste: nothing to paste\n");
        return;
    }
    uint32_t typed = console_paste(line, n);
    klogf("Desktop: Console window: Paste: %u characters typed (not logged)\n", typed);
}

/* The Console window's menu at (x, y): Copy greyed with nothing selected,
 * Paste with nothing to paste. */
static void desk_console_menu(int32_t x, int32_t y, bool by_key)
{
    struct files_app_csel *cs = files_app_console_sel();
    char one;
    uint8_t g = 0;
    if (!cs || !cs->on || cs->anchor == cs->end)
        g |= 1u << 0;
    if (files_app_text_line(&one, 1) == 0)
        g |= 1u << 1;
    if (!cs)
        g |= 1u << 2;
    ui_menus_open_at(&desk_menus, UI_MENU_CONSOLE_WIN, x, y, by_key, g, 0);
}

/* The About window's Copy: its values in full, one "<label>: <value>" a
 * line (1.6a S4c-2: and that of Settings' About page; from: for the log). */
static void desk_about_copy(const char *from)
{
    struct ui_textclip *clip = files_app_textclip();
    if (!clip) {
        (void)files_app_text_copied("", 0, from);
        return;
    }
    const char *full[UI_ABOUT_ROWS] = { MADIRE_OS_VERSION, loader_name, about_display, about_memory, about_mode };
    uint32_t k = 0;
    for (int i = 0; i < UI_ABOUT_ROWS; i++) {
        const char *parts[3] = { ui_about_labels[i], ": ", full[i] };
        if (i > 0 && k < UI_TEXTCLIP_MAX)
            clip->buf[k++] = '\n';
        for (int p = 0; p < 3; p++)
            for (const char *s = parts[p]; *s && k < UI_TEXTCLIP_MAX; s++)
                clip->buf[k++] = *s;
    }
    (void)files_app_text_copied(clip->buf, k, from);
}

static void desk_about_menu(int32_t x, int32_t y, bool by_key)
{
    ui_menus_open_at(&desk_menus, UI_MENU_ABOUT_WIN, x, y, by_key, files_app_textclip() ? 0u : 1u, 0);
}

/* The keys of the focused Console or About window that are the desktop's:
 * Ctrl+Shift+C and Ctrl+Shift+V (the Console's; pressed and released:
 * never typed), the Menu key and Shift+F10 (the window's menu below its
 * title bar's left end). True if taken. */
static bool desk_text_key(struct ui_window *w, uint8_t keycode, char ascii, bool pressed, uint8_t flags)
{
    bool ctrl_shift = (flags & KEY_CTRL) && (flags & KEY_SHIFT) && !(flags & KEY_ALT);
    bool menu = (keycode == KEY_MENU && !(flags & (KEY_CTRL | KEY_ALT))) ||
                (keycode == KEY_F10 && (flags & KEY_SHIFT) && !(flags & (KEY_CTRL | KEY_ALT)));
    char c = ascii;
    if (c >= 1 && c <= 26)
        c = (char)(c + 'a' - 1);        /* a control code, as conskeys.c reads it */
    if (c >= 'A' && c <= 'Z')
        c = (char)(c + 'a' - 'A');
    int32_t mx = w->r.x + ui_px(8, scale), my = w->r.y + ui_window_head_h(w, scale);    /* 1.6a R3 */
    if (w == &console_win.w && ctrl_shift && keycode == KEY_CHAR && (c == 'c' || c == 'v')) {
        if (pressed && c == 'c')
            desk_console_copy();
        else if (pressed)
            desk_console_paste();
        return true;
    }
    if (!menu)
        return false;
    if (pressed) {
        if (w == &console_win.w)
            desk_console_menu(mx, my, true);
        else
            desk_about_menu(mx, my, true);
    }
    return true;
}

/* 1.6a R4-2: r composed again, and window d's surface (Files'; 1.6a S4c-2:
 * Settings' too) painted again there before it is drawn
 * (refresh_screen_painted; the part on that window only, kept relative to
 * it). */
static void desk_screen_damage(struct desk_window *d, struct rect r)
{
    comp_damage(&comp, r);
    if (d->has_surface) {
        struct rect on = ui_rect_intersect(r, d->w.r);
        if (!ui_rect_empty(on)) {
            on.x -= d->w.r.x;
            on.y -= d->w.r.y;
            d->pend = ui_rect_union(d->pend, on);
        }
    }
}

/* 1.5 stage 12: files_app's calls into the desktop. */
static void desk_files_damage(struct rect r)
{
    desk_screen_damage(&files_win, r);
}

static bool desk_files_open(struct ui_window *w)
{
    bool ok = ui_wm_open(&wm, w);
    log_events();
    return ok;
}

/* 1.5 stage 13: a Files menu asked for by files_app (ui_menus_open_at). */
static void desk_files_menu(enum ui_menu_kind k, int32_t x, int32_t y, bool by_key, uint16_t greyed, uint16_t ticked,
                            uint16_t alt)
{
    ui_menus_open_alt(&desk_menus, k, x, y, by_key, greyed, ticked, alt);   /* 1.5 stage 15e: alt (the Pin row) */
    log_events();
}

/* Super+E: Files opened, or activated if it is open (one Files window). */
static void desk_open_files(void)
{
    if (files_win.w.open)
        ui_wm_activate(&wm, &files_win.w);
    else
        files_app_open();
    log_events();
}

/* ---- 1.6a S4c-2 (docs/plans/1.6.md, C4, R-24 to R-26): Settings ---- */

/* desktoplog: everything the window is drawn from; tests/qmp_desktop.py
 * draws it from the last of these lines. */
static void desk_settings_log(void)
{
    if (!logging)
        return;
    const struct ui_settings *u = &desk_set;
    kserialf("settings: state page=%u focus=%u hover=%u ring=%u light=%u accent=%u bg=%u glass=%u note=%u desk=%u "
             "size=%u auto=%u align=%u show=%u\n", u->page, u->focus, u->hover, u->ring, u->set.light, u->set.accent,
             u->set.background, u->set.glass, u->note, u->desk_on, u->icon_size, u->automatic, u->align, u->show);
}

/* The values the window shows, as they are now: the settings on the
 * screen, the desktop's View choices (its menu can change them) and how
 * long changes last. True if any changed. */
static bool desk_settings_sync(void)
{
    struct ui_settings *u = &desk_set;
    uint16_t t = 0;
    bool on = files_app_desk_child(UI_MENU_SUB_VIEW, &t) != 0x3Fu;
    uint8_t note = !ext2_disk_mounted() ? US_NOTE_LIVE : ext2_disk_rw() ? US_NOTE_NONE : US_NOTE_READONLY;
    uint8_t size = t & 1u ? 2 : t & 4u ? 0 : 1;
    bool automatic = t & 1u << 3, align = t & 1u << 4, show = !on || (t & 1u << 5) != 0;
    if (settings_same(&u->set, &desk_now) && u->note == note && u->desk_on == on && u->icon_size == size &&
        u->automatic == automatic && u->align == align && u->show == show)
        return false;
    u->set = desk_now;
    u->note = note;
    u->desk_on = on;
    u->icon_size = size;
    u->automatic = automatic;
    u->align = align;
    u->show = show;
    ui_settings_refresh(u);
    return true;
}

/* While the window is open: painted again when a value it shows changed. */
static void desk_settings_poll(void)
{
    if (!settings_win.w.open || !desk_settings_sync())
        return;
    desk_screen_damage(&settings_win, settings_win.w.r);
    desk_settings_log();
}

/* The window opened on Home, or activated if it is open (one of it). */
static void desk_open_settings(void)
{
    if (settings_win.w.open) {
        ui_wm_activate(&wm, &settings_win.w);
    } else {
        const char *about_rows[UI_SETTINGS_ABOUT_ROWS] = { MADIRE_OS_VERSION, loader_name, about_display, about_memory,
                                                           about_mode };
        for (int i = 0; i < UI_SETTINGS_ABOUT_ROWS; i++)
            desk_set.about[i] = about_rows[i];
        ui_settings_open(&desk_set);
        desk_set_left = false;
        (void)desk_settings_sync();
        settings_win.painted = false;
        if (ui_wm_open(&wm, &settings_win.w)) {
            desk_about_values();
            desk_settings_log();
        }
    }
    log_events();
}

/* Control `part` was used: its choice made (shown by the next
 * desk_look_apply) and saved. A page is shown by ui_settings.c itself. */
static void desk_settings_act(int part)
{
    const char *why;
    if (part >= US_MODE && part < US_ACCENT) {
        desk_saved.light = desk_want.light = part == US_MODE + 1;
        why = "the mode";
    } else if (part >= US_ACCENT && part < US_GLASS) {
        desk_saved.accent = desk_want.accent = (uint8_t)(part - US_ACCENT);
        why = "the accent";
    } else if (part >= US_GLASS && part < US_TILE) {
        desk_saved.glass = desk_want.glass = (uint8_t)(part - US_GLASS);
        why = "the glass";
    } else if (part >= US_TILE && part < US_SIZE) {
        desk_saved.background = desk_want.background = (uint8_t)(part - US_TILE);
        why = "the background";
    } else {
        if (part >= US_SIZE && part < US_AUTO)
            files_app_view_do(part == US_SIZE ? UI_MENU_D_SMALL : part == US_SIZE + 1 ? UI_MENU_D_MEDIUM
                                                                                      : UI_MENU_D_LARGE);
        else if (part == US_AUTO || part == US_ALIGN || part == US_SHOW)
            files_app_view_do(part == US_AUTO ? UI_MENU_D_AUTO : part == US_ALIGN ? UI_MENU_D_ALIGN : UI_MENU_D_SHOW);
        else if (part == US_COPY)
            desk_about_copy("the Settings window");
        return;
    }
    files_app_settings_save(&desk_saved, why);
}

/* After a pointer packet or a key: what moved painted again, the control
 * used. */
static void desk_settings_after(const struct ui_settings_look *was, int part, bool changed)
{
    if (changed)
        desk_screen_damage(&settings_win, ui_settings_moved(&desk_set, settings_win.w.r, was));
    desk_settings_act(part);
    desk_settings_poll();
    if (changed)
        desk_settings_log();
}

/* A pointer packet; `in`: over the window's body, nothing else has it. */
static void desk_settings_pointer(int32_t x, int32_t y, bool in, bool down, bool up)
{
    if (down)
        desk_set_left = true;
    if (up)
        desk_set_left = false;
    if (!settings_win.w.open)
        return;
    struct ui_settings_look was;
    bool changed = false;
    ui_settings_look(&desk_set, &was);
    int part = ui_settings_pointer(&desk_set, settings_win.w.r, x, y, in, desk_set_left, down || up, &changed);
    desk_settings_after(&was, part, changed);
}

/* A key pressed with the window focused: true if it is one of its own. */
static bool desk_settings_key(uint8_t keycode, uint8_t flags)
{
    enum ui_settings_key k;
    if (flags & (KEY_CTRL | KEY_ALT))
        return false;
    switch (keycode) {
    case KEY_TAB:
        k = flags & KEY_SHIFT ? US_KEY_BACKTAB : US_KEY_TAB;
        break;
    case KEY_LEFT:
        k = US_KEY_LEFT;
        break;
    case KEY_RIGHT:
        k = US_KEY_RIGHT;
        break;
    case KEY_UP:
        k = US_KEY_UP;
        break;
    case KEY_DOWN:
        k = US_KEY_DOWN;
        break;
    case KEY_SPACE:
    case KEY_ENTER:
        k = US_KEY_ACT;
        break;
    default:
        return false;
    }
    struct ui_settings_look was;
    bool changed = false;
    ui_settings_look(&desk_set, &was);
    int part = ui_settings_key(&desk_set, k, &changed);
    desk_settings_after(&was, part, changed);
    return true;
}

/* 1.3 stage 5: after the menus had a packet or a key: the About values when
 * a row opened the About window, a line when one opened the Console window
 * (returned: the caller starts the console), and the restart when the
 * dialog's Restart was pressed (kernel/arch/x86/reset.c, as "reboot").
 * 1.5 stage 6: the power dialog's Shut down: the save before power-off in
 * Disk mode, then the power-off (power.h; as "poweroff -y"; it does not
 * return). Restart's path is 1.4's. */
/* 1.5 stage 14b: the pointer's kind at (x, y) now (pointer_core.h's
 * pointer_choose over the window manager, the menus and Files); the busy
 * pointer's frame follows the clock. True if what is shown changed; with
 * `redraw` it is drawn at once (the loop; a packet's draw comes after it),
 * then logged (desktoplog): "desktop: pointer <kind> at (<x>, <y>)" when
 * the kind changes, and when the busy pointer ends "desktop: busy pointer:
 * <n> ticks, <f> frames drawn". */
static bool desk_pointer_kind(int32_t x, int32_t y, uint64_t now, bool redraw)
{
    if (x < 0 || y < 0)
        return false;
    struct ui_window *top = 0;
    enum ui_hit h = ui_wm_hit(&wm, x, y, &top);
    struct pointer_wants pw = { false, wm.drag != 0, wm.resize ? wm.resize_edges : 0u,
                                desk_menus.menu_open || desk_menus.dlg_open || desk_menus.grid_open, 0u, -1 };
    if (h == UI_HIT_RESIZE && top)
        pw.band = ui_window_edges(top, top->r, wm.scale, x, y);
    pw.files = files_app_pointer_kind(h == UI_HIT_BODY ? top : 0, x, y, now, &pw.files_drag);
    enum pointer_kind before = pointer_kind_shown(), k = pointer_choose(&pw);
    if (!pointer_set_kind(k, k == POINTER_BUSY ? pointer_busy_frame(now) : 0u))
        return false;
    if (redraw)
        pointer_redraw();
    if (k == before) {
        desk_busy_frames++;             /* the busy pointer's next frame */
        return true;
    }
    if (before == POINTER_BUSY && logging)
        kserialf("desktop: busy pointer: %llu ticks, %u frames drawn\n", (unsigned long long)(now - desk_busy_since),
                 desk_busy_frames);
    desk_busy_since = now;
    desk_busy_frames = 1;
    if (logging)
        kserialf("desktop: pointer %s at (%d, %d)\n", pointer_defs[k].name, x, y);
    return true;
}

/* 1.5 stage 14b (Q5): Shut down or Restart chosen: the busy pointer drawn
 * once (the loop does not run again, so it is not animated). */
static void desk_pointer_busy_once(const char *why)
{
    if (pointer_set_kind(POINTER_BUSY, 0))
        pointer_redraw();
    if (logging)
        kserialf("desktop: pointer busy (%s)\n", why);
}

/* 1.5 stage 15f: taskbar pin p opened (its button clicked, Enter on it,
 * its menu's Open): an app opened here (the Console window: true, the
 * caller starts the console), a path by files_app. */
static bool same(const char *a, const char *b);

static bool desk_pin_open(int p)
{
    /* 1.6a R4-2c: p is the window manager's pin; a fixed one (Files,
     * Console) opens its app here, any other files_app's pin src. */
    int src = ui_wm_pin_src(&wm, p);
    if (src == -2)
        return false;
    int app = src >= 0 ? files_app_tpin_open(src) : same(wm.pins[p].key, "Files") ? 0 : 1;
    if (src == -1)
        klogf("Taskbar: '%s' opened (a fixed tile)\n", wm.pins[p].key);
    if (app == 0) {
        desk_open_files();
    } else if (app == 1) {
        if (ui_wm_open(&wm, &console_win.w)) {
            klogf("Desktop: a taskbar pin opened the Console window\n");
            log_events();
            return true;
        }
    } else if (app == 2) {
        if (ui_wm_open(&wm, &about_win.w))
            desk_about_values();
    } else if (app == 3) {              /* 1.6a S4c-2 */
        desk_open_settings();
    }
    log_events();
    return false;
}

static enum ui_menu_action desk_menu_done(void)
{
    enum ui_menu_action a = ui_menus_take_done(&desk_menus);
    int pin = ui_menus_take_pin(&desk_menus);           /* 1.5 stage 15f: a taskbar button's menu */
    struct ui_window *pw = ui_menus_take_win(&desk_menus);
    if (pin >= 0 && (a == UI_MENU_F_OPEN || a == UI_MENU_TUNPIN)) {
        log_events();
        if (a == UI_MENU_TUNPIN) {
            files_app_tpin_remove(ui_wm_pin_src(&wm, pin));  /* 1.6a R4-2c: never a fixed one (-1: nothing) */
            log_events();
        } else if (desk_pin_open(pin)) {
            a = UI_MENU_CONSOLE;
        }
    } else if (pw && (a == UI_MENU_TPIN || a == UI_MENU_TUNPIN)) {
        log_events();
        files_app_tpin_key(pw->pin_key, a == UI_MENU_TUNPIN);
        log_events();
    } else if (a == UI_MENU_ABOUT)
        desk_about_values();
    else if (a == UI_MENU_CONSOLE)
        klogf("Desktop: a menu opened the Console window\n");
    else if (a == UI_MENU_FILES) {      /* 1.5 stage 15b (D9): the M menu's Files row, as Super+E */
        klogf("Desktop: the M menu opened Files\n");
        desk_open_files();
    } else if (a == UI_MENU_SETTINGS) { /* 1.6a S4c-2 */
        klogf("Desktop: the M menu opened Settings\n");
        desk_open_settings();
    } else if (a >= UI_MENU_E_CUT && a <= UI_MENU_E_SELECT_ALL &&
               (desk_menus.menu.kind == UI_MENU_CONSOLE_WIN || desk_menus.menu.kind == UI_MENU_ABOUT_WIN)) {
        /* 1.5 stage 15d: the Console window's and the About window's rows */
        if (desk_menus.menu.kind == UI_MENU_ABOUT_WIN)
            desk_about_copy("the About window");
        else if (a == UI_MENU_E_COPY)
            desk_console_copy();
        else if (a == UI_MENU_E_PASTE)
            desk_console_paste();
        else if (a == UI_MENU_E_SELECT_ALL)
            desk_console_select_all();
        log_events();
    } else if (desk_menus.done_tile >= 0 && (a == UI_MENU_M_TILE || a == UI_MENU_F_COPY_PATH || a == UI_MENU_UNPIN ||
                                             a == UI_MENU_TPIN || a == UI_MENU_TUNPIN)) {
        int tile = ui_menus_take_tile(&desk_menus);
        log_events();                       /* the panel's lines name its tiles before the action changes them */
        files_app_panel_action(a, tile);    /* 1.5 stage 15e: a pinned tile */
        if (a == UI_MENU_UNPIN)
            ui_menus_panel_refresh(&desk_menus, tile);     /* the panel stays open, the selection moved */
        log_events();
    } else if (a >= UI_MENU_F_OPEN) {
        files_app_menu(a);              /* 1.5 stage 13: a Files menu's row */
        log_events();
    }
    if (desk_menus.shutdown) {
        klogf("Desktop: Shut down chosen in the power dialog: shutting down\n");
        desk_pointer_busy_once("Shut down");    /* 1.5 stage 14b */
        files_app_end("shutting down");     /* 1.5 stage 13: no partial copy is saved; 1.6a S4c-2: the waiting saves */
        (void)power_save(timer_ticks());    /* 1.6a S4c-2 (V3): its 10 s begin here, after the stop and those saves */
        power_off();                        /* does not return */
    }
    if (desk_menus.restart) {
        klogf("Desktop: Restart chosen in the power dialog: restarting\n");
        desk_pointer_busy_once("Restart");  /* 1.5 stage 14b */
        files_app_end("restarting");        /* 1.5 stage 13; 1.6a S4c-2 (F3, R2) */
        /* 1.4 stage 10: in Disk mode /home is saved first (at most 10 s;
         * a failure is logged and the restart goes on, D9). */
        if (ext2_disk_rw())
            (void)ext2_disk_restart_save();
        reset_machine(true);                /* does not return */
    }
    return a;
}

/* ---- Start, poll, close ---- */

static bool refuse(const char *why)
{
    klogf("Desktop: not started (%s): the text boot screen kept\n", why);
    return false;
}

/* 1.3 stage 8: the default path's refusal once the splash was seen (the
 * splash stays, and 1.2's path goes on). */
static bool desk_refuse_splash(const char *why)
{
    klogf("Desktop: not started (%s): the splash kept\n", why);
    return false;
}

static bool desk_begin(const struct fb_info *fi, const struct fbcon_layout *cl);

bool desktop_start(bool console_offered)
{
    if (!wanted)
        return false;
    if (!console_offered)
        return refuse("the console is not offered");
    const struct fbcon_layout *cl = fbcon_current_layout();
    const struct fb_info *fi = display_info();
    back = display_back_buffer();
    if (!back || !cl || fbcon_held())
        return refuse("the console is not on the framebuffer");
    if (!desktop_layout(&lay, fi->width, fi->height, cl->scale, cl->font))
        return refuse("no layout for this screen");
    return desk_begin(fi, cl);
}

#define DESK_HOLD_TICKS 300             /* 3 s at 100 Hz: the splash held before the cut (desktoplog) */

bool desktop_start_default(bool console_offered)
{
    if (!desk_default || !console_offered || !splash_showing())
        return false;                   /* silent: 1.2's path (decision 6) */
    const struct fbcon_layout *cl = fbcon_current_layout();
    const struct fb_info *fi = display_info();
    back = display_back_buffer();
    if (!back || !cl || !desktop_layout(&lay, fi->width, fi->height, cl->scale, cl->font))
        return desk_refuse_splash("no layout for this screen");
    if (logging) {
        /* tests/qmp_desktop.py's screen of the splash's ready state, held
         * still as test=splash holds its screens. */
        uint32_t n = display_frame_done();
        klogf("display: frame %u\n", n);
        diag_sleep(DESK_HOLD_TICKS);
        kserialf("desktop: hold %u over: the splash's ready state held 3 s before the cut (desktoplog)\n", n);
    }
    if (!splash_handover())
        return desk_refuse_splash("the splash closed before the cut");
    return desk_begin(fi, cl);
}

/* 1.6a R0 (test=perf, perf_probe.h): the desktop's own layers and present
 * step lent to the probe, so that it times the real compositor's work.
 * The layers through the compositor's table, in desk_begin's order (0 the
 * background, 1 the icons, 2 the windows, 3 the App grid (1.6a R4-3;
 * nothing while it is closed), 4 the taskbar, 5 the overlay), so that no
 * copy of a layer's code is made for the probe. */
static void desk_perf_layers(uint32_t first, uint32_t last, struct rect r)
{
    for (uint32_t k = first; k <= last; k++)
        comp.layers[k].draw(comp.layers[k].ctx, back, r);
}

/* 1.6a R3: around occ, in the pieces comp_compose would draw. */
static void desk_perf_below(struct rect r, struct rect occ)
{
    struct rect piece[4];
    uint32_t n = 1;
    piece[0] = r;
    if (!ui_rect_empty(occ))
        n = ui_rect_subtract(r, occ, piece);
    for (uint32_t j = 0; j < n; j++)
        desk_perf_layers(0, 1, piece[j]);
}

static void desk_perf_above(struct rect r)
{
    desk_perf_layers(3, 5, r);          /* 1.6a R4-3: from the App grid's layer */
}

static void desk_perf_present(struct rect r)
{
    present(0, r);
}

/* The whole screen damaged, composed and presented (the window surfaces
 * are painted already: the probe changes none of them). */
static void desk_perf_compose_full(void)
{
    refresh_surfaces();                 /* 1.6a R4-2: Files' surface after files_open, as compose() does */
    comp_damage(&comp, (struct rect){ 0, 0, (int32_t)back->width, (int32_t)back->height });
    comp_compose(&comp);
}

/* Runs the probe once the desktop's first frame is composed, then damages
 * the whole screen (the idle loop's next pass composes it); only on
 * test=perf boots (desk_perf). */
static bool desk_frost_again(void);

/* 1.6a R4-2c: the probe's magnify-step: the dock's magnify on tile slot
 * (-1: at rest), as the pointer or the keyboard focus moves it, the whole
 * change at once (instant, as on test=desktop boots: a step's largest
 * damage, on every boot the probe runs on). */
static bool desk_perf_dock_step(int32_t slot, struct rect *dmg)
{
    bool was = lay.dock.instant;
    *dmg = (struct rect){ 0, 0, 0, 0 };
    lay.dock.instant = true;
    bool moved = desktop_dock_hot_slot(&lay, slot, timer_ticks(), dmg);
    lay.dock.instant = was;
    return moved;
}

/* 1.6a R4-3: the probe's appgrid-open: the App grid opened as its button
 * opens it (by the mouse), or closed. */
static void desk_perf_grid(bool open)
{
    if (open)
        ui_menus_open_grid(&desk_menus, false);
    else
        ui_menus_close(&desk_menus);
    ui_menus_clear_events(&desk_menus); /* the probe's opens are not logged */
}

static void desk_perf_run(void)
{
    struct perf_env pe;                 /* field by field (no struct copy the compiler could turn into a call) */
    pe.grid = desk_perf_grid;           /* 1.6a R4-3 */
    pe.frost = desk_frost.w > 0 && !desk_glass_off;     /* 1.6a R4-2 */
    pe.frost_build = desk_frost_again;
    pe.backdrop = desk_backdrop;
    pe.dock_step = desk_perf_dock_step;
    pe.back = back;
    pe.scale = scale;
    pe.work = (struct rect){ 0, 0, (int32_t)back->width, lay.bar.y };
    pe.tile = desktop_dock_slot(&lay, 0);  /* 1.6a R4-2c: Files' fixed tile */
    pe.below = desk_perf_below;
    pe.above = desk_perf_above;
    pe.present = desk_perf_present;
    pe.compose_full = desk_perf_compose_full;
    pe.files_open = desk_open_files;
    perf_probe_fonts(fonts.regular, ui_fonts_mono(&fonts));     /* 1.6a R2: the text ops */
    perf_probe_run(&pe);
    struct rect dock_dmg;
    desk_perf_dock_step(-1, &dock_dmg); /* 1.6a R4-2c: the dock back at rest (the whole screen follows) */
    comp_damage(&comp, (struct rect){ 0, 0, (int32_t)back->width, (int32_t)back->height });
}

/* 1.6a R1: the graphics effects' memory (ui_fx.h) at VM_FX_BASE, mapped
 * once: the masks' pages, then the corner scratch's. Without it the
 * effects still draw (masks counted per pixel), but a window painted in
 * place keeps ui_draw.h's corners. */
#define DESK_FX_MASK_PAGES    4u
#define DESK_FX_SCRATCH_PAGES 4u
#define DESK_FX_PAGES         (DESK_FX_MASK_PAGES + DESK_FX_SCRATCH_PAGES)
_Static_assert(DESK_FX_PAGES <= VM_FX_PAGES, "R1's effects fit VM_FX's area");
static struct ui_fx desk_fx;

static void desk_fx_start(void)
{
    uint32_t before = paging_stats()->page_tables, i = 0;
    const char *why = 0;
    for (; i < DESK_FX_PAGES; i++) {
        uint32_t frame = memory_alloc_page();
        if (!frame) {
            why = "no free page";
            break;
        }
        if (paging_map(VM_FX_BASE + (uint64_t)i * VM_PAGE_SIZE, frame, PTE_WRITE | paging_nx_flag()) != VMM_OK) {
            memory_free_page(frame);
            why = "a page could not be mapped";
            break;
        }
    }
    if (why) {
        for (uint32_t k = 0; k < i; k++) {
            uint64_t phys = 0;
            if (paging_unmap(VM_FX_BASE + (uint64_t)k * VM_PAGE_SIZE, &phys) == VMM_OK)
                memory_free_page((uint32_t)phys);
        }
        ui_fx_init(&desk_fx, 0, 0, 0, 0);
        ui_fx_use(&desk_fx);
        klogf("Desktop: fx: no memory for the smooth corners' masks and scratch (page %u of %u: %s); drawn "
              "without them\n", i + 1, DESK_FX_PAGES, why);
        return;
    }
    ui_fx_init(&desk_fx, (uint16_t *)(uintptr_t)VM_FX_BASE, DESK_FX_MASK_PAGES * VM_PAGE_SIZE / 2,
               (uint32_t *)(uintptr_t)(VM_FX_BASE + DESK_FX_MASK_PAGES * VM_PAGE_SIZE),
               DESK_FX_SCRATCH_PAGES * VM_PAGE_SIZE / 4);
    ui_fx_use(&desk_fx);
    klogf("Desktop: fx: effects memory at 0x%016llx (%u pages: masks %u, corner scratch %u), %u page tables\n",
          (ull)VM_FX_BASE, DESK_FX_PAGES, DESK_FX_MASK_PAGES, DESK_FX_SCRATCH_PAGES,
          paging_stats()->page_tables - before);
}

/* 1.6a R4-2 (frosted glass, R-11 and R-15): the wallpaper's frosted copy
 * (ui_frost.h), built from the background cache into VM_FX after
 * R1's pages, leaving DESK_FX_STATE_PAGES for R4's taskbar, M panel and
 * App grid state. At most the pages left are mapped; ui_frost_build's
 * size guard refuses a copy that needs more (and glass=nomem maps only
 * DESK_FROST_NOMEM_PAGES, so that the same guard refuses it): then the
 * copy is off, its pages returned, one log line, and translucent surfaces
 * see the plain wallpaper as in R3. Built again in its own pages at each
 * theme change (1.6a S4b, desk_theme_apply). */
#define DESK_FX_STATE_PAGES   3u
#define DESK_FROST_PAGES      (VM_FX_PAGES - DESK_FX_PAGES - DESK_FX_STATE_PAGES)
#define DESK_FROST_NOMEM_PAGES 8u
#define DESK_FROST_BASE       (VM_FX_BASE + (uint64_t)DESK_FX_PAGES * VM_PAGE_SIZE)
_Static_assert(DESK_FX_PAGES + DESK_FX_STATE_PAGES + DESK_FROST_NOMEM_PAGES <= VM_FX_PAGES,
               "R4's frosted copy has room in VM_FX's area");

/* 1.6a R4-3: the first of R4's state pages (the last DESK_FX_STATE_PAGES
 * of VM_FX) holds the search queries: the M panel's from its start, the App
 * grid's from DESK_QUERY_CAP on. If it cannot be mapped (or with the test
 * option search=nomem) search is off: no field is drawn and typing does
 * nothing, with one log line. */
#define DESK_STATE_BASE (VM_FX_BASE + (uint64_t)(VM_FX_PAGES - DESK_FX_STATE_PAGES) * VM_PAGE_SIZE)
#define DESK_QUERY_CAP  32u

static void desk_state_start(void)
{
    uint32_t frame = desk_search_nomem ? 0 : memory_alloc_page();
    if (frame && paging_map(DESK_STATE_BASE, frame, PTE_WRITE | paging_nx_flag()) != VMM_OK) {
        memory_free_page(frame);
        frame = 0;
    }
    if (!frame) {
        klogf("desktop: search off (no memory): the field is hidden\n");
        ui_menus_set_search(&desk_menus, 0, 0);
        ui_menus_set_grid_search(&desk_menus, 0, 0);
        return;
    }
    desk_query = (char *)(uintptr_t)DESK_STATE_BASE;
    ui_menus_set_search(&desk_menus, desk_query, DESK_QUERY_CAP);
    desk_grid_query = desk_query + DESK_QUERY_CAP;
    ui_menus_set_grid_search(&desk_menus, desk_grid_query, DESK_QUERY_CAP);
    klogf("Desktop: search on (app names; its state page at 0x%016llx)\n", (ull)DESK_STATE_BASE);
}

static void desk_frost_unmap(uint32_t pages)
{
    for (uint32_t k = 0; k < pages; k++) {
        uint64_t phys = 0;
        if (paging_unmap(DESK_FROST_BASE + (uint64_t)k * VM_PAGE_SIZE, &phys) == VMM_OK)
            memory_free_page((uint32_t)phys);
    }
}

static void desk_frost_build(void);

/* The strength line (tests/qmp_desktop.py reads it), then the copy. */
static void desk_frost_start(void)
{
    if (desk_glass_off) {               /* opaque windows: no copy (its pages kept free) */
        klogf("Desktop: glass off (test option glass=off): windows opaque\n");
        return;
    }
    klogf("Desktop: glass %s (%u/256)\n", settings_glass_names[desk_now.glass], (uint32_t)desk_glass_a);
    desk_frost_build();
}

static void desk_frost_build(void)
{
    if (!cached) {
        klogf("Desktop: frosted copy off (no background cache): windows opaque\n");
        return;
    }
    uint64_t bytes = ui_frost_bytes(cache.width, cache.height, scale);
    uint32_t need = (uint32_t)((bytes + VM_PAGE_SIZE - 1) / VM_PAGE_SIZE);
    uint32_t room = desk_glass_nomem ? DESK_FROST_NOMEM_PAGES : DESK_FROST_PAGES;
    uint32_t pages = need < room ? need : room, before = paging_stats()->page_tables, i = 0;
    for (; i < pages; i++) {
        uint32_t frame = memory_alloc_page();
        if (!frame)
            break;
        if (paging_map(DESK_FROST_BASE + (uint64_t)i * VM_PAGE_SIZE, frame, PTE_WRITE | paging_nx_flag()) !=
            VMM_OK) {
            memory_free_page(frame);
            break;
        }
    }
    uint64_t tick0 = timer_ticks(), tsc0 = fd_tsc();
    if (bytes == 0 || i < pages ||
        !ui_frost_build(&desk_frost, (void *)(uintptr_t)DESK_FROST_BASE, (uint64_t)pages * VM_PAGE_SIZE, &cache,
                        scale)) {
        desk_frost_unmap(i);
        desk_frost.w = desk_frost.h = 0;
        klogf("Desktop: frosted copy off (it needs %u pages; %u of %u mapped in the effects' area): windows see "
              "the plain wallpaper\n", need, i, room);
        return;
    }
    uint64_t cycles = fd_tsc() - tsc0, ticks = timer_ticks() - tick0;
    klogf("Desktop: frosted copy at 0x%016llx (%u pages, %ux%u cells of %u px), %u page tables; built in %llu "
          "ticks (%llu TSC cycles)\n", (ull)DESK_FROST_BASE, pages, (uint32_t)desk_frost.cw,
          (uint32_t)desk_frost.ch, (uint32_t)desk_frost.s, paging_stats()->page_tables - before, (ull)ticks,
          (ull)cycles);
}

/* 1.6a R4-2: the perf probe's frost-build: the copy built again in place,
 * in its own pages (nothing mapped), from the cache as it is now; false if
 * it is off. 1.6a S4b: also a theme change's (desk_look_apply). */
static bool desk_frost_again(void)
{
    if (desk_frost.w <= 0)
        return false;
    uint64_t bytes = ui_frost_bytes(cache.width, cache.height, scale);
    return ui_frost_build(&desk_frost, (void *)(uintptr_t)DESK_FROST_BASE, bytes, &cache, scale);
}

/* 1.6a S4b: the colour table and the wallpaper's rule as desk_want says
 * (nothing drawn yet). 1.6a S4c-2: with the accent, the background and the
 * glass strength. */
static void desk_look_colours(void)
{
    desk_now = desk_want;
    ui_theme_set(desk_now.light ? &ui_palette_light : &ui_palette_dark);
    (void)ui_theme_accent(desk_now.accent);
    wp.light_theme = desk_now.light;
    wp.solid = desk_now.background;     /* 0 the wallpaper, 1 to WP_SOLIDS one colour, both lists' order */
    desk_glass_a = desk_now.glass == SETTINGS_SUBTLE ? UI_GLASS_SUBTLE :
                   desk_now.glass == SETTINGS_STRONG ? UI_GLASS_STRONG : UI_GLASS_MEDIUM;
}

_Static_assert(SETTINGS_BACKGROUNDS == WP_SOLIDS + 1 && SETTINGS_ACCENTS == UI_ACCENTS,
               "the saved settings' lists are the wallpaper's and the theme's");

/* 1.6a S4c-2: the start's settings: the file's, with a test boot's options
 * over them (never saved). Before the first frame, so nothing else shows. */
static void desk_look_start(void)
{
    uint8_t glass = desk_want.glass;
    files_app_settings_load(&desk_saved);
    desk_want = desk_saved;
    if (desk_light_opt)
        desk_want.light = true;
    if (desk_glass_opt)
        desk_want.glass = glass;
    desk_look_colours();
    if (desk_now.light)
        klogf("Desktop: theme Light (%s)\n", desk_light_opt ? "test option" : "saved");
    if (desk_now.accent != SETTINGS_BLUE)
        klogf("Desktop: accent %s (saved)\n", settings_accent_names[desk_now.accent]);
    if (desk_now.background != SETTINGS_WALLPAPER)
        klogf("Desktop: background %s (saved)\n", settings_background_names[desk_now.background]);
}

/* 1.6a S4b: the theme changed while the desktop shows: on the thread that
 * draws, between two compositions. Nothing is mapped or freed: the
 * background cache and its frosted copy are drawn again in their own
 * pages (1.6a S4c-2: for a mode or a background; the picture has no
 * accent in it). Every window's surface is painted whole at its next
 * paint, the closed ones' too (they are kept, and opened again later; the
 * Text Viewer has none, it is painted at every composition), and the whole
 * screen is composed again. */
static void desk_look_apply(void)
{
    static struct desk_window *const all[] = { &console_win, &about_win, &files_win, &settings_win };
    struct rect screen = { 0, 0, (int32_t)lay.width, (int32_t)lay.height };
    struct settings was = desk_now;
    desk_look_colours();
    if (cached && (was.light != desk_now.light || was.background != desk_now.background)) {
        desktop_draw_background(&cache, &lay, &wp, screen);
        (void)desk_frost_again();
    }
    for (uint32_t i = 0; i < sizeof(all) / sizeof(all[0]); i++) {
        all[i]->painted = false;
        all[i]->w.dirty = true;
    }
    comp_damage(&comp, screen);
    if (was.light != desk_now.light)
        klogf("Desktop: theme %s\n", desk_now.light ? "Light" : "Dark");
    if (was.accent != desk_now.accent)
        klogf("Desktop: accent %s\n", settings_accent_names[desk_now.accent]);
    if (was.background != desk_now.background)
        klogf("Desktop: background %s\n", settings_background_names[desk_now.background]);
    if (was.glass != desk_now.glass && !desk_glass_off)
        klogf("Desktop: glass %s (%u/256)\n", settings_glass_names[desk_now.glass], (uint32_t)desk_glass_a);
}

/* 1.6a R2: the interface font (ui_font_aa.h): the module kernel.c claimed,
 * checked whole and read in place through the physical view (its pages
 * stay reserved, as every boot module's do; the owner's decision Q1). Its
 * 13/400 and 13/600 at the desktop's scale become the toolkit's regular
 * and bold (ui_fonts_use_aa); without the module, or with any fault, the
 * bitmap font stays. One line either way, serial and dmesg only (1.6a R3:
 * the three faces of ui_fonts_use_aa_more add none: part 8 counts one). */
static struct uifont_face desk_uf_face[5] UIFONT_DATA;     /* 1.6a R3: 2 -> 5 (12/400, 12/500, 11/600) */
static struct uifont_font desk_uf_font[5] UIFONT_DATA;

static void desk_uifont_open(uint32_t step)
{
    uint64_t phys = 0;
    uint32_t size = 0, pct = step * 25;
    struct uifont_check ck;
    const uint8_t *m = uifont_module(&phys, &size) ? (const uint8_t *)phys_view(phys) : 0;
    ui_fonts_use_aa(step, 0, 0);
    if (uifont_check(m, size, &ck) == UIFONT_OK && !(uifont_find(m, size, 13, 400, pct, &desk_uf_face[0]) &&
                                                     uifont_find(m, size, 13, 600, pct, &desk_uf_face[1]))) {
        ck.status = UIFONT_NO_FACE;
        ck.want = pct;
    }
    if (ck.status != UIFONT_OK) {
        char why[96];
        uifont_reason(&ck, why, sizeof(why));
        if (ck.status == UIFONT_NO_MODULE)
            klogf("uifont: %s; the bitmap font used\n", why);
        else
            klogf("uifont: %s refused (%s); the bitmap font used\n", UIFONT_MODULE_NAME, why);
        return;
    }
    struct ui_fonts bitmap;
    ui_fonts_for_scale(step, &bitmap);
    uifont_as_font(&desk_uf_face[0], bitmap.regular, &desk_uf_font[0]);
    uifont_as_font(&desk_uf_face[1], bitmap.regular, &desk_uf_font[1]);
    ui_fonts_use_aa(step, &desk_uf_font[0].f, &desk_uf_font[1].f);
    klogf("uifont: %s %u.%u: %u faces (%u at 4 scales), %u bytes, checksum 0x%08x; scale %u %%: 13/400 and "
          "13/600 in use\n", UIFONT_MODULE_NAME, ck.major, ck.minor, ck.faces, ck.faces / 4, size, ck.expected, pct);
    /* 1.6a R3: the small, label and heading faces (each missing one:
     * regular in its place). */
    static const uint16_t more[3][2] = { { 12, 400 }, { 12, 500 }, { 11, 600 } };
    const struct font *got[3] = { 0, 0, 0 };
    for (int i = 0; i < 3; i++)
        if (uifont_find(m, size, more[i][0], more[i][1], pct, &desk_uf_face[2 + i])) {
            uifont_as_font(&desk_uf_face[2 + i], bitmap.regular, &desk_uf_font[2 + i]);
            got[i] = &desk_uf_font[2 + i].f;
        }
    ui_fonts_use_aa_more(got[0], got[1], got[2]);
}

/* The desktop takes the screen (after the checks of either start). */
static bool desk_begin(const struct fb_info *fi, const struct fbcon_layout *cl)
{
    wallpaper_setup_glow(&wp, fi->width, fi->height, cl->scale);   /* 1.6a R1: the Glow, the default */
    desk_look_start();                  /* 1.6a S4b, S4c-2: before the cache is drawn */
    read_clock(clock);
    clock_second = timer_uptime_seconds();
    klogf("Desktop: shown on %ux%ux%u (scale %u %%): the wallpaper with the M, the taskbar, the clock %s; "
          "Ctrl+Alt+T opens the Console window (%s)\n", fi->width, fi->height, fi->bpp, cl->scale * 25, clock,
          wanted ? "test=desktop, 1.3 stage 4b" : "the default path, 1.3 stage 8");
    scale = cl->scale;
    desk_uifont_open(scale);            /* 1.6a R2: before the windows take their fonts */
    setup_windows(fi, cl);
    /* 1.6a R2: the clock in the interface font; 1.6a R4-2c: two lines (the
     * time 13/600, the date 12/400), the magnify instant on test boots. */
    desktop_layout_clock2(&lay, fonts.bold, ui_fonts_small(&fonts));     /* the bitmap faces without the module */
    lay.dock.instant = wanted;
    if (logging)                        /* the tests' proof (the ease ends before any screenshot) */
        kserialf("desktop: dock magnify %s\n", lay.dock.instant ? "instant (a test boot)" : "eased over 14 ticks");
    uint32_t free_pages = pmm_free_pages();
    plan_cache(free_pages);
    uint32_t tables, pages;
    paging_slot_figures(VM_DISPLAY_INDEX, &tables, &pages);
    klogf("Desktop: slot 506 now: %u page tables, %u pages mapped (walked)\n", tables, pages);
    plan_surfaces(free_pages);
    /* 1.3 stage 4b: from here the console draws into its window (C2). */
    if (!fbcon_window(console_win.has_surface ? &console_win.surf : 0, console_win.w.w, console_win.w.h,
                      desk_console_damage)) {
        if (!wanted)
            fbcon_redraw();             /* 1.3 stage 8: the splash gave the screen up: the text boot screen */
        return refuse("the console could not move into its window");
    }
    desk_tsc0 = fd_tsc();
    desk_tick0 = timer_ticks();
    comp_init(&comp, back, present, 0);
    comp_add_layer(&comp, background_layer, 0);
    comp_add_layer(&comp, icons_layer, 0);                       /* 1.5 stage 15b */
    desk_windows_k = comp.n_layers;                              /* 1.6a R3: desk_occlude's layer */
    comp_add_layer(&comp, windows_layer, 0);
    comp_add_layer(&comp, desk_appgrid_layer, 0);                /* 1.6a R4-3: under the taskbar */
    comp_add_layer(&comp, taskbar_layer, 0);
    comp_add_layer(&comp, desk_overlay_layer, 0);                /* 1.3 stage 5 */
    ui_wm_init(&wm, (int32_t)fi->width, (int32_t)fi->height, lay.bar.y, scale, &comp.damage);
    /* 1.6a R4-2c: the floating taskbar's tiles (the dock's items after the
     * M button and the separator), Files and Console fixed first. */
    ui_wm_set_dock(&wm, &lay.dock, DESKTOP_DOCK_LEAD);
    static const struct ui_task_pin fixed[UI_TASK_FIXED_MAX] = {
        { "Files", "Files", UI_ICON_FOLDER, UI_BUTTON_NORMAL, UI_TILE_FILES },
        { "Console", "Console", UI_ICON_CONSOLE, UI_BUTTON_NORMAL, UI_TILE_CONSOLE },
    };
    ui_wm_set_fixed(&wm, UI_TASK_FIXED_MAX, fixed);
    ui_wm_set_font(&wm, fonts.regular);     /* 1.5 stage 15f: the tooltip's */
    ui_menus_init(&desk_menus, &wm, &about_win.w, &console_win.w, lay.m_cell, &fonts);
    desk_menus.clock = lay.clock_box;   /* 1.5 stage 15c: no menu on the clock */
    desk_menus.apps_cell = lay.apps_cell;               /* 1.6a R4-3: the App grid button */
    desk_menus.panel_tiles = files_app_panel_count;     /* 1.5 stage 15e: the M panel's tiles, its pins checked */
    desk_menus.tile_key = files_app_tile_key;           /* 1.5 stage 15f: a pinned tile's path */
    desk_menus.undo_acts = files_app_undo_acts;         /* 1.6 stage 3: the Undo and Redo rows */
    desk_menus.child_bits = files_app_desk_child;       /* 1.6a D2: View's, Sort by's and New's greyed, ticked rows */
    desk_menus.mpanel_size = (uint8_t)desk_mpanel_size; /* 1.6a R4-3 */
    if (desk_mpanel_size != UI_MPANEL_MEDIUM)
        klogf("Desktop: M panel %s (test option)\n", desk_mpanel_size == UI_MPANEL_SMALL ? "Small" : "Large");
    deskkeys_init(&desk_keys, keyboard_dropped());     /* 1.5 stage 9b */
    size_t menu_need = ui_menu_scratch(scale, fi->width, fi->height);
    if (menu_need > UI_ABOUT_SCRATCH)
        klogf("Desktop: the M menu's wordmark needs %u coverage entries (%u kept): not drawn whole\n",
              (uint32_t)menu_need, (uint32_t)UI_ABOUT_SCRATCH);
    /* 1.5 stage 12 (C5): Files and the Text Viewer; Live mode's home
     * folders on the default path and with livehome (decision 6). Field by
     * field (no struct copy the compiler could turn into a library call). */
    files_app_options(desk_files_nomem, desk_files_fill, desk_files_movehold);
    files_app_deskfail_option(desk_files_deskfail);     /* 1.6a D1 (review F1) */
    files_app_stophold_option(desk_files_stophold);     /* 1.6a S4c-2 (R2) */
    files_app_savehold_option(desk_files_savehold);     /* 1.6a S4c-2 (V3) */
    desk_files_env.files = &files_win.w;
    desk_files_env.viewer = &viewer_win.w;
    desk_files_env.scale = scale;
    desk_files_env.fonts = &fonts;
    desk_files_env.area_w = (int32_t)fi->width;
    desk_files_env.area_h = lay.bar.y;
    desk_files_env.damage = desk_files_damage;
    desk_files_env.open = desk_files_open;
    desk_files_env.logging = logging;
    desk_files_env.menu = desk_files_menu;      /* 1.5 stage 13 */
    desk_files_env.taskbar = desk_taskbar_pins; /* 1.5 stage 15f */
    files_app_setup(&desk_files_env);
    /* 1.5 stage 15b (D1): Files' memory and the desktop icons', mapped
     * once now (after the slot-506 plans above, so their figures stay). */
    files_app_start();
    if (!ext2_disk_mounted() && (desk_default || desk_livehome))
        files_app_live_home();
    desk_fx_start();                    /* 1.6a R1: after Files' areas (their figures stay) */
    desk_frost_start();                 /* 1.6a R4-2: after R1's pages, from the cache */
    desk_state_start();                 /* 1.6a R4-3: the search queries (R4's state pages) */
    pointer_desktop();                 /* 1.3 stage 8: the default path's pointer (on already otherwise) */
    showing = true;
    comp_damage(&comp, (struct rect){ 0, 0, (int32_t)fi->width, (int32_t)fi->height });
    if (about_at_start) {
        klogf("Desktop: the About window opened at start (test option desktopabout; stage 5's menus open it)\n");
        open_about();
    }
    compose();
    if (desk_perf)                      /* 1.6a R0: test=perf only */
        desk_perf_run();
    return true;
}

static bool same(const char *a, const char *b)
{
    while (*a && *a == *b) {
        a++;
        b++;
    }
    return *a == *b;
}

void desktop_poll(void)
{
    if (!showing || panic_active || !thread_screen_allowed())
        return;
    uint32_t s = timer_uptime_seconds();
    if (s != clock_second) {
        clock_second = s;
        char now[DESKTOP_CLOCK_SIZE];
        read_clock(now);
        if (!same(now, clock)) {
            for (int i = 0; i < DESKTOP_CLOCK_SIZE; i++)
                clock[i] = now[i];
            comp_damage(&comp, desktop_clock_damage(&lay));     /* 1.6a R3-1c: the glyphs' edges too */
        }
    }
    files_app_poll(timer_ticks());      /* 1.5 stage 12: one hold of a folder or file read */
    /* 1.5 stage 14b: Ctrl during a drag; the pointer's kind (busy starts
     * and ends, its frames; keys changed what is under it). */
    files_app_mods(desk_mods);
    desk_pointer_kind(desk_px, desk_py, timer_ticks(), true);
    /* 1.5 stage 15f: the taskbar's tooltip after the pointer rested (none while a menu or a dialog is open) */
    ui_wm_tip_poll(&wm, timer_ticks(), !desk_menus.menu_open && !desk_menus.dlg_open && !desk_menus.grid_open &&
                                           !files_app_dialog_open());     /* 1.6a R4-3: none over the App grid */
    /* 1.6a D2: a child menu after a rest on its row (never under Files' or the desktop's dialog) */
    if (files_app_dialog_open())
        ui_menus_rest_end(&desk_menus);
    ui_menus_poll(&desk_menus, timer_ticks());
    if (wm.n_ev || desk_menus.n_ev)
        log_events();
    if (!settings_same(&desk_want, &desk_now))
        desk_look_apply();              /* 1.6a S4b: the "theme" command; 1.6a S4c-2: Settings */
    desk_settings_poll();
    compose();
}

void desktop_pointer(int32_t x, int32_t y, bool left_down, bool left_up, bool right_down, bool middle_down)
{
    if (!showing)
        return;
    if (left_down || right_down || middle_down)
        deskkeys_pointer(&desk_keys);   /* 1.5 stage 9b: with Super held, the menu stays shut */
    ui_wm_set_now(&wm, timer_ticks());  /* 1.5 stage 8: the double click's clock */
    desk_dock_settle(x, y);             /* 1.6a R4-2c */
    files_app_grip();                   /* 1.6a S4c-2: before any press is hit-tested */
    /* 1.5 stage 15b (D3): the desktop's dialog keeps every packet while open. */
    if (files_app_dialog_open()) {
        files_app_dialog_pointer(x, y, left_down, left_up);
        desk_settings_pointer(x, y, false, left_down, left_up);
        log_events();
        desk_px = x;
        desk_py = y;
        desk_pointer_kind(x, y, timer_ticks(), false);
        return;
    }
    bool modal = desk_menus.menu_open || desk_menus.dlg_open || desk_menus.grid_open;  /* 1.5 stage 13; 1.6a R4-3 */
    bool grid_was = desk_menus.grid_open;   /* 1.6a R4-3: the App grid keeps the packet that closes it */
    /* 1.5 stage 15b (C7): over the desktop itself (no window there, above
     * the taskbar); a right press on an icon opens the icon's menu (after
     * Files has seen the packet), not the desktop menu; the desktop menu
     * opens with the rows the Desktop folder and the clipboard allow. */
    struct ui_window *under = 0;
    bool over_desk = !modal && ui_wm_hit(&wm, x, y, &under) == UI_HIT_DESKTOP;
    bool icon_right = right_down && over_desk && !desk_menus.left && !wm.left && files_app_desk_icon_at(x, y);
    /* 1.5 stage 17 (note (19)(a)): a right press on the desktop or an icon
     * takes the focus from the windows first, as a left press there does,
     * so the names typed after New File, New Folder or Rename reach the
     * desktop's field, never the Console or Files. */
    if (right_down)
        (void)ui_wm_desk_right(&wm, over_desk, desk_menus.left);    /* 1.5 stage 17: unit-tested */
    desk_menus.desk_greyed = files_app_desk_greyed();
    ui_menus_pointer(&desk_menus, x, y, left_down, left_up, right_down && !icon_right);   /* 1.3 stage 5 */
    if (right_down && !modal && !icon_right && desk_menus.menu_open &&
        ui_menu_is_desktop(desk_menus.menu.kind))   /* 1.6 stage 3: with its Undo and Redo rows too */
        files_app_desk_space();
    /* 1.5 stage 8: a middle press on a taskbar button closes its window
     * (nothing while a menu or the dialog is open). */
    if (middle_down && !desk_menus.menu_open && !desk_menus.dlg_open && !desk_menus.grid_open && !grid_was)
        ui_wm_middle(&wm, x, y);
    if (right_down || middle_down)
        ui_wm_tip_press(&wm);           /* 1.5 stage 15f: the tooltip hidden, the taskbar's focus left */
    log_events();
    int pin = ui_wm_take_pin_open(&wm); /* 1.5 stage 15f: a pin's button clicked */
    if (pin >= 0 && desk_pin_open(pin))
        desk_console_wanted = true;
    /* 1.5 stage 12: Files and the Text Viewer see the pointer after the
     * window manager (a press on a window's body raised and focused it);
     * `top` the window whose body is under it, none over a title bar, a
     * grab band, the taskbar or while a menu or the dialog is open (1.6a
     * R4-3: or the App grid, or the packet that closed it). */
    if (!desk_menus.menu_open && !desk_menus.dlg_open && !desk_menus.grid_open && !grid_was) {
        struct ui_window *top = 0;
        enum ui_hit h = ui_wm_hit(&wm, x, y, &top);
        if (h != UI_HIT_BODY)
            top = 0;
        files_app_desk_over(h == UI_HIT_DESKTOP);   /* 1.5 stage 15b: a drag's desktop targets */
        files_app_pointer(top, x, y, left_down, left_up, desk_mods, timer_ticks());
        log_events();
        /* 1.5 stage 15d: the Console window's selection by a drag; its
         * and the About window's menus on a right press in their body. */
        desk_console_pointer(top == &console_win.w, x, y, left_down && top == &console_win.w, left_up);
        if (right_down && !modal && top == &console_win.w &&
            ui_rect_contains(ui_console_client(console_win.w.r, scale, ui_fonts_mono(&fonts)), x, y))
            desk_console_menu(x, y, false);
        else if (right_down && !modal && top == &about_win.w)
            desk_about_menu(x, y, false);
        /* 1.5 stage 15b: the desktop's icons (clicks, box selection, drags). */
        files_app_desk_pointer(x, y, left_down && h == UI_HIT_DESKTOP, left_up, desk_mods, timer_ticks());
        log_events();
        /* 1.5 stage 13: a right press in the Files window opens its menu
         * (not the press that closed a menu: that does nothing else). */
        if (right_down && !modal)
            files_app_right(top, x, y);
        if (icon_right)
            files_app_desk_right(x, y);     /* 1.5 stage 15b: the icon's menu */
        /* 1.6a S4c-2: Settings' controls (none under a window being moved
         * or resized, or a drag of files) */
        desk_settings_pointer(x, y, top == &settings_win.w && !wm.drag && !wm.resize && !files_app_gesture(),
                              left_down, left_up);
    } else {
        if (icon_right)
            files_app_desk_right(x, y);
        desk_settings_pointer(x, y, false, left_down, left_up);
    }
    if (desk_menu_done() == UI_MENU_CONSOLE)
        desk_console_wanted = true;
    /* 1.5 stage 14b: the pointer's kind for this packet (pointer_poll
     * draws it after this). */
    desk_px = x;
    desk_py = y;
    desk_pointer_kind(x, y, timer_ticks(), false);
}

void desktop_wheel(int32_t x, int32_t y, int32_t notches)
{
    if (!showing || notches == 0)
        return;
    struct ui_window *w = 0;
    const char *why = 0;
    bool grid = desk_menus.grid_open;   /* 1.6a R4-3 */
    if (ui_menus_wheel(&desk_menus, x, y, notches)) {   /* 1.5 stage 15e: over the open M panel, a page */
        if (logging)
            kserialf("desktop: wheel %c%u over the %s\n", notches < 0 ? '-' : '+',
                     (uint32_t)(notches < 0 ? -notches : notches), grid ? "App grid" : "M panel");
        log_events();
        return;
    }
    if (desk_menus.menu_open || desk_menus.dlg_open)
        why = "a menu or dialog is open";
    else if (ui_wm_hit(&wm, x, y, &w) == UI_HIT_BODY && (w == &files_win.w || w == &viewer_win.w)) {
        files_app_wheel(w, x, y, notches);  /* 1.5 stage 12 */
        if (logging)
            kserialf("desktop: wheel %c%u over %s\n", notches < 0 ? '-' : '+',
                     (uint32_t)(notches < 0 ? -notches : notches), w->name);
        return;
    } else if (ui_wm_hit(&wm, x, y, &w) != UI_HIT_BODY || w != &console_win.w)
        why = "not over the Console window";
    char n[16];
    ksnprintf(n, sizeof(n), "%c%u", notches < 0 ? '-' : '+', (uint32_t)(notches < 0 ? -notches : notches));
    if (!desk_wheel_seen) {
        desk_wheel_seen = true;
        klogf("Desktop: the wheel's first notch: %s at (%d, %d), %s\n", n, x, y, why ? why : "over the Console window");
    }
    if (logging) {
        if (why)
            kserialf("desktop: wheel %s ignored (%s)\n", n, why);
        else
            kserialf("desktop: wheel %s over the Console window\n", n);
    }
    if (!why)
        desk_wheel_kept += notches;
}

int32_t desktop_take_wheel(void)
{
    int32_t n = desk_wheel_kept;
    desk_wheel_kept = 0;
    return n;
}

bool desktop_take_console(void)
{
    bool wanted_now = desk_console_wanted;
    desk_console_wanted = false;
    return wanted_now;
}

/* 1.3 stage 5: the keys the menus and the dialog read. */
static enum ui_menus_key desk_key_of(uint8_t keycode, uint8_t flags)
{
    switch (keycode) {
    case KEY_UP:
        return UI_MKEY_UP;
    case KEY_DOWN:
        return UI_MKEY_DOWN;
    case KEY_LEFT:                      /* 1.5 stage 15e: the M panel's grid and its tiles' menus */
        return UI_MKEY_LEFT;
    case KEY_RIGHT:
        return UI_MKEY_RIGHT;
    case KEY_MENU:
        return flags & (KEY_CTRL | KEY_ALT) ? UI_MKEY_OTHER : UI_MKEY_MENU;
    case KEY_F10:
        return (flags & KEY_SHIFT) && !(flags & (KEY_CTRL | KEY_ALT)) ? UI_MKEY_MENU : UI_MKEY_OTHER;
    case KEY_PGUP:                      /* 1.5 stage 15e: the M panel's pages */
        return UI_MKEY_PGUP;
    case KEY_PGDN:
        return UI_MKEY_PGDN;
    case KEY_ENTER:
    case KEY_KP_ENTER:
        return UI_MKEY_ENTER;
    case KEY_TAB:                       /* 1.6a R4-3: Shift+Tab back (the M panel; the dialog as Tab) */
        return flags & KEY_SHIFT ? UI_MKEY_TAB_BACK : UI_MKEY_TAB;
    case KEY_ESC:
        return UI_MKEY_ESC;
    case KEY_LGUI:
    case KEY_RGUI:
        return UI_MKEY_WINDOWS;
    default:
        return UI_MKEY_OTHER;
    }
}

/* 1.5 stage 9b: the window manager's shortcut for each action (deskkeys_core.h). */
static enum ui_wm_shortcut desk_shortcut_of(enum deskkeys_action a)
{
    switch (a) {
    case DK_UP:
        return UI_SC_UP;
    case DK_DOWN:
        return UI_SC_DOWN;
    case DK_LEFT:
        return UI_SC_LEFT;
    case DK_RIGHT:
        return UI_SC_RIGHT;
    case DK_SHOW_DESKTOP:
        return UI_SC_SHOW_DESKTOP;
    case DK_MINIMISE_ALL:
        return UI_SC_MINIMISE_ALL;
    case DK_RESTORE_ALL:
        return UI_SC_RESTORE_ALL;
    case DK_CLOSE:
        return UI_SC_CLOSE;
    default:
        return UI_SC_ABOUT;
    }
}

/* 1.6 stage 2 (docs/plans/1.6.md, C2 item 3): Ctrl+Alt+T opens the Console
 * window, or shows it again (raised and focused); the key is not typed.
 * "opened" the first time (the console's session starts then), "showed"
 * once the session runs (the window hidden, minimised or behind another,
 * or closed and opened again: the same grid). True: the caller starts the
 * console if it is not running (DESKTOP_KEY_OPENED). */
static bool desk_console_key(void)
{
    if (desk_menus.menu_open || desk_menus.grid_open)
        ui_menus_close(&desk_menus);    /* a menu or the M panel closes first (1.6a R4-3: or the App grid) */
    bool was_open = console_win.w.open || console_active();
    if (logging)
        kserialf("desktop: shortcut Ctrl+Alt+T\n");
    if (!ui_wm_open(&wm, &console_win.w))
        return false;
    klogf("Desktop: Ctrl+Alt+T %s the Console window\n", was_open ? "showed" : "opened");
    return true;
}

/* 1.5 stage 9b: the Super key and the window shortcuts, before Alt+Tab and
 * the menus (desktop.h). True if the key was taken here; 1.6 stage 2:
 * *opened set when Ctrl+Alt+T opened or showed the Console window. */
static bool desk_keys_first(uint8_t keycode, char ascii, bool pressed, uint8_t flags, bool *opened)
{
    struct deskkeys_ctx kc = { desk_menus.menu_open || desk_menus.grid_open, desk_menus.dlg_open, wm.switching,
                               wm.focus != 0,
                               wm.focus == &console_win.w, files_app_gesture() };
    enum deskkeys_action a = deskkeys_key(&desk_keys, keycode, ascii, pressed, flags, &kc, keyboard_dropped());
    if (deskkeys_take_reset(&desk_keys))
        klogf("Desktop: a key event was lost: the Super key state cleared\n");
    if (a == DK_PASS)
        return false;
    if (a == DK_TAKEN && !desk_keys.held && logging && deskkeys_console_chord(keycode, ascii, pressed, flags)) {
        const char *why = deskkeys_console_refusal(&kc);
        kserialf("desktop: shortcut Ctrl+Alt+T ignored (%s)\n", why ? why : "?");
    }
    if (a != DK_TAKEN && a != DK_TASKBAR)
        ui_wm_task_unfocus(&wm);        /* 1.5 stage 15f: another shortcut leaves the taskbar's focus */
    if (a == DK_MENU) {
        ui_menus_key(&desk_menus, UI_MKEY_WINDOWS, true);   /* as the Super key's press did before */
    } else if (a == DK_FILES) {
        if (desk_menus.menu_open || desk_menus.grid_open)   /* 1.6a R4-3: the App grid too */
            ui_menus_close(&desk_menus);
        if (logging)
            kserialf("desktop: shortcut Super+E\n");     /* 1.5 stage 12 */
        desk_open_files();
    } else if (a == DK_SETTINGS) {      /* 1.6a S4c-2: as Super+E */
        if (desk_menus.menu_open || desk_menus.grid_open)
            ui_menus_close(&desk_menus);
        if (logging)
            kserialf("desktop: shortcut Super+I\n");
        desk_open_settings();
    } else if (a == DK_TASKBAR) {       /* 1.5 stage 15f: the taskbar's keyboard focus */
        if (desk_menus.menu_open || desk_menus.grid_open)   /* 1.6a R4-3: the App grid too */
            ui_menus_close(&desk_menus);
        if (wm.switching)
            ui_wm_switch_cancel(&wm);
        bool any = ui_wm_task_focus(&wm);
        if (logging)
            kserialf("desktop: shortcut Super+T%s\n", any ? "" : ": no taskbar button");
    } else if (a == DK_CONSOLE) {       /* 1.6 stage 2: Ctrl+Alt+T */
        *opened = desk_console_key();
    } else if (a != DK_TAKEN) {
        if (desk_menus.menu_open || desk_menus.grid_open)   /* 1.6a R4-3: the App grid too */
            ui_menus_close(&desk_menus);
        ui_wm_shortcut(&wm, desk_shortcut_of(a));
        if (a == DK_ABOUT && ui_wm_open(&wm, &about_win.w))
            desk_about_values();
    }
    log_events();
    return true;
}

enum desktop_key_route desktop_key(uint8_t keycode, char ascii, bool pressed, uint8_t flags)
{
    if (!showing)
        return DESKTOP_KEY_TAKEN;
    desk_mods = flags & (KEY_SHIFT | KEY_CTRL);     /* 1.5 stage 12: for a click in Files' list */
    files_app_mods(desk_mods);          /* 1.5 stage 14b: Ctrl pressed or released during a drag */
    /* 1.5 stage 15b (D3): the desktop's dialog keeps every key while open. */
    if (files_app_dialog_key(keycode, pressed)) {
        log_events();
        return DESKTOP_KEY_TAKEN;
    }
    bool opened = false;
    if (desk_keys_first(keycode, ascii, pressed, flags, &opened))
        return opened ? DESKTOP_KEY_OPENED : DESKTOP_KEY_TAKEN;
    enum desktop_key_route out = DESKTOP_KEY_TAKEN;
    /* 1.5 stage 15f: the taskbar's keyboard focus (Super+T) keeps every key:
     * Left and Right move it, Enter clicks the button, the Menu key or
     * Shift+F10 opens its menu, Esc and Tab leave; the rest does nothing. */
    if (wm.kfocus >= 0 && !desk_menus.menu_open && !desk_menus.dlg_open && !desk_menus.grid_open) {
        if (pressed) {
            enum ui_menus_key mk = desk_key_of(keycode, flags);
            int k = wm.kfocus;
            if (mk == UI_MKEY_LEFT || mk == UI_MKEY_RIGHT) {
                ui_wm_task_move(&wm, mk == UI_MKEY_LEFT ? -1 : 1);
            } else if (mk == UI_MKEY_ENTER) {
                ui_wm_task_enter(&wm);
                log_events();
                int pin = ui_wm_take_pin_open(&wm);
                if (pin >= 0 && desk_pin_open(pin))
                    out = DESKTOP_KEY_OPENED;
            } else if (mk == UI_MKEY_MENU) {
                struct rect b = ui_wm_task_rect(&wm, (uint32_t)k);
                ui_wm_task_unfocus(&wm);
                ui_menus_task_menu(&desk_menus, k, b.x + b.w / 2, b.y, true);
            } else if (mk == UI_MKEY_ESC || mk == UI_MKEY_TAB) {
                ui_wm_task_unfocus(&wm);
            }
        }
        log_events();
        return out;
    }
    /* 1.5 stage 8: Alt+Tab and Shift+Alt+Tab, before the menus and the
     * Console window see the key (desktop.h); with no menu and no dialog
     * open (1.6a R4-3: nor the App grid). Plain Tab goes on as before. */
    if (!desk_menus.menu_open && !desk_menus.dlg_open && !desk_menus.grid_open) {
        bool tab = keycode == KEY_TAB, alt = (flags & KEY_ALT) && !(flags & KEY_CTRL);
        if (tab && pressed && alt) {
            ui_wm_switch_step(&wm, (flags & KEY_SHIFT) != 0);
            log_events();
            return DESKTOP_KEY_TAKEN;
        }
        /* 1.5 stage 15c (note (17)): Alt+Space opens the focused window's
         * window menu by the keyboard, below its title bar's left end. */
        if (keycode == KEY_SPACE && alt && !wm.switching && wm.focus) {
            if (pressed) {
                ui_menus_window_menu(&desk_menus, wm.focus, wm.focus->r.x + ui_px(8, scale),
                                     wm.focus->r.y + ui_window_head_h(wm.focus, scale), true, false);
                log_events();
            }
            return DESKTOP_KEY_TAKEN;
        }
        if (wm.switching) {
            if (tab)
                return DESKTOP_KEY_TAKEN;           /* the Tab's release */
            if ((keycode == KEY_LALT || keycode == KEY_RALT) && !pressed) {
                ui_wm_switch_commit(&wm);
                log_events();
                return DESKTOP_KEY_TAKEN;
            }
            if (keycode == KEY_ESC && pressed) {
                ui_wm_switch_cancel(&wm);
                log_events();
                return DESKTOP_KEY_TAKEN;
            }
        }
    }
    /* 1.6a R4-3: type-to-search: a printable character or Backspace (no
     * Ctrl or Alt) goes into the open M panel's search field. */
    if (pressed && !(flags & (KEY_CTRL | KEY_ALT)) &&
        ui_menus_type(&desk_menus, keycode == KEY_BACKSPACE ? '\b' : ascii)) {
        log_events();
        return DESKTOP_KEY_TAKEN;
    }
    /* 1.3 stage 5: the dialog, the Super key and an open menu first.
     * 1.6 stage 2 (P8): then deskkeys_route: a focused window, the
     * desktop's icons, or nothing; with no window focused a key never
     * reaches ui_wm_key (it opened the Console window before). */
    if (ui_menus_key(&desk_menus, desk_key_of(keycode, flags), pressed) == UI_MENUS_TO_WM) {
        enum deskkeys_route route = deskkeys_route(wm.focus != 0, wm.switching);
        if (route == DR_ICONS) {
            /* 1.5 stage 15b (D6): the desktop's keys with no window focused;
             * 1.6 stage 2: type-to-select; any other key does nothing. */
            files_app_desk_key(&(struct key_event){ keycode, ascii, (uint8_t)(flags | (pressed ? KEY_PRESSED : 0)), 0 });
        } else if (route == DR_NONE) {
            /* Alt+Tab switching with no window focused: nothing. */
        } else if (wm.focus == &files_win.w || wm.focus == &viewer_win.w) {
            /* 1.5 stage 12: the focused Files or Text Viewer window takes
             * the key; Esc that nothing in it took closes it (in Files a
             * text field or the info panel takes Esc first). */
            struct key_event e = { keycode, ascii, (uint8_t)(flags | (pressed ? KEY_PRESSED : 0)), 0 };
            struct ui_window *w = wm.focus;
            if (!files_app_key(w, &e) && keycode == KEY_ESC && pressed) {
                bool keep = w->esc_closes;
                w->esc_closes = true;
                ui_wm_esc(&wm);
                w->esc_closes = keep;
            }
        } else if ((wm.focus == &console_win.w || wm.focus == &about_win.w) && !wm.switching &&
                   desk_text_key(wm.focus, keycode, ascii, pressed, flags)) {
            /* 1.5 stage 15d: Ctrl+Shift+C, Ctrl+Shift+V, the Menu key, Shift+F10 */
        } else if (wm.focus == &settings_win.w && !wm.switching && pressed && desk_settings_key(keycode, flags)) {
            /* 1.6a S4c-2: Tab, the arrows, Space and Enter (Esc below closes it) */
        } else {
            /* A focused window (the Console window: the console's key; About: Esc). */
            enum ui_key_route r = ui_wm_key(&wm, &console_win.w, pressed, keycode == KEY_ESC);
            out = r == UI_KEY_TO_CONSOLE ? DESKTOP_KEY_CONSOLE : DESKTOP_KEY_TAKEN;
        }
    }
    log_events();
    if (desk_menu_done() == UI_MENU_CONSOLE)
        out = DESKTOP_KEY_OPENED;
    /* 1.3 stage 7b: a key press the console gets, taken out of the queue
     * just now (report only: desk_keys_composed). */
    if (out == DESKTOP_KEY_CONSOLE && pressed && desk_keys_pending < DESK_KEYS_PENDING) {
        desk_key_taken[desk_keys_pending] = fd_tsc();
        desk_key_waiting[desk_keys_pending] = keyboard_queued();
        desk_keys_pending++;
    }
    return out;
}
