/* Unit tests for 1.6a R4-2's Files window surface (the owner's option (a),
 * 25 Dec 2026): a window painted into its surface in the screen's
 * coordinates (kernel/display/surface_core.c's surface_view_at, as
 * desktop.c's refresh_screen_painted paints Files) and then drawn from it
 * (ui_window_draw_fx_see with the surface) gives, byte for byte over the
 * whole screen arena, what drawing it in place gives (ui_window_draw_fx_see
 * without a surface: ui_window_draw_fx, then ui_window_see_through), with
 * the Files window's real picture (ui_files_layout, ui_files_pathbar and
 * ui_files_draw, the rectangles kept in the screen's coordinates as
 * files_app_paint keeps them): windows at many places and sizes on 4- and
 * 3-byte screens, every scale step, active and inactive, the surface full
 * of stale bytes first, screen-wide or exactly the window's size (Files'
 * own size; padded rows, guard bytes before and after it, none of them
 * ever written). And a part painted again (a hover, a pressed
 * button, a selection that changed: only their rectangles, as the
 * window's damage repaints them) equals the whole window painted with the
 * new state, while not painting that part again (a missed repaint) leaves
 * the old picture: the test can tell. And the window moved, its surface
 * not painted again, equals it painted in place at its new place. surface_view_at itself: a pixel of
 * the view is the surface's pixel at (x - ox, y - oy), and it refuses a
 * negative origin. The modules are included directly, as the toolkit's
 * suites do. */
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "tests/unit/unit.h"
#include "kernel/display/ui_theme.c"
#include "kernel/display/ui_rect.c"
#include "kernel/display/ui_draw.c"
#include "kernel/display/ui_font_aa.c"
#include "kernel/display/ui_fx.c"
#include "kernel/display/icons.c"
#include "kernel/display/ui_icon.c"
#include "kernel/display/cicons.c"
#include "kernel/display/ui_cicon.c"
#include "kernel/display/ui_about.c"
#include "kernel/display/ui_widget.c"
#include "kernel/display/ui_textfield.c"
#include "kernel/display/ui_textclip.c"
#include "kernel/display/ui_list.c"
#include "kernel/display/ui_files.c"
#include "kernel/display/ui_window.c"
#include "kernel/display/ui_font.c"
#include "kernel/files/files_core.c"

/* ui_font.c's bitmap fonts, stand-ins (never drawn here). */
static const uint8_t tsp_font_bits[1];
const struct font font_8x16 = { 8, 16, 1, tsp_font_bits }, font_8x16_bold = { 8, 16, 1, tsp_font_bits };
const struct font font_10x20 = { 10, 20, 2, tsp_font_bits }, font_10x20_bold = { 10, 20, 2, tsp_font_bits };
const struct font font_12x24 = { 12, 24, 2, tsp_font_bits }, font_12x24_bold = { 12, 24, 2, tsp_font_bits };
const struct font font_16x32 = { 16, 32, 2, tsp_font_bits }, font_16x32_bold = { 16, 32, 2, tsp_font_bits };

/* The fonts drawn: every glyph of noise, so every text leaves pixels. */
static uint8_t tsp_noise_bits[256 * 16];
static const struct font tsp_noise = { 8, 16, 1, tsp_noise_bits };
static const struct ui_fonts tsp_fonts = { &tsp_noise, &tsp_noise, &tsp_noise, &tsp_noise, &tsp_noise };

#define TSP_W 640
#define TSP_H 480
#define TSP_ARENA (TSP_W * TSP_H * 4 + TSP_H * 8 + 16)

/* Bytes before the surface, never written: more than any screen point
 * above or left of the window reaches through the view (oy * pitch +
 * ox * bpp, at most about half an arena). */
#define TSP_GUARD TSP_ARENA

static uint8_t tsp_a[TSP_ARENA], tsp_b[TSP_ARENA], tsp_bg[TSP_ARENA], tsp_wall[TSP_ARENA];
static uint8_t tsp_srf[TSP_GUARD + TSP_ARENA];
static uint8_t tsp_keep[TSP_GUARD + TSP_ARENA];   /* tsp_srf as it was: the guard bytes' values */
static uint32_t tsp_seed = 0x5C2Eu;
static int tsp_ncases, tsp_n3, tsp_nparts, tsp_nmissed, tsp_nexact, tsp_nkept, tsp_nmoved;

static uint32_t tsp_rnd(void)
{
    tsp_seed ^= tsp_seed << 13;
    tsp_seed ^= tsp_seed >> 17;
    tsp_seed ^= tsp_seed << 5;
    return tsp_seed;
}

static int32_t tsp_in(int32_t lo, int32_t hi)
{
    return lo + (int32_t)(tsp_rnd() % (uint32_t)(hi - lo + 1));
}

static void tsp_noise_fill(uint8_t *p, uint32_t n)
{
    for (uint32_t i = 0; i < n; i++)
        p[i] = (uint8_t)tsp_rnd();
}

/* The window's client: the Files picture, its state below. */
struct tsp_state {
    struct ui_files_view v;
    struct ui_list list;
    struct ui_list_item items[12];
    struct files_pathbar pb;
    uint32_t s;
};

static const char *const tsp_names[12] = { "Documents", "Pictures", "Music", "notes.txt", "report-2026.txt",
                                           "Readme.md", "Wave", "a", "bb", "ccc", "Downloads", "z.txt" };

static void tsp_state_init(struct tsp_state *t, uint32_t s)
{
    memset(t, 0, sizeof(*t));
    t->s = s;
    for (int k = 0; k < 12; k++) {
        t->items[k].name = tsp_names[k];
        t->items[k].size = k > 2 ? "1 KiB" : 0;
        t->items[k].type = k > 2 ? "Text file" : "Folder";
        t->items[k].modified = "25 Dec 2026";
        t->items[k].icon = k > 2 ? UI_ICON_TEXTFILE : UI_ICON_FOLDER;
    }
    t->v.mode = UI_FILES_LIST;
    t->v.bar = UI_FILES_BAR_NONE;
    t->v.place = 1;
    for (int k = 0; k < UF_BUTTONS; k++)
        t->v.enabled[k] = true;
    t->v.enabled[UF_FORWARD] = false;
    t->v.hover = UF_CUT;
    t->v.pressed = UF_NONE;
    t->v.status = "12 items, 1.0 MiB free";
    t->v.pb = &t->pb;
    t->v.list = &t->list;
    ui_list_init(&t->list, UI_LIST_DETAILS, t->items, 12, ui_files_panel_labels, (struct rect){ 0, 0, 0, 0 }, s);
}

/* As files_app_paint: the layout at r (the window's rectangle as given),
 * the list's rectangle and the path bar kept from it, then the picture. */
static void tsp_paint(const struct ui_canvas *c, struct rect r, void *ctx)
{
    struct tsp_state *t = ctx;
    struct ui_files_layout lay;
    ui_files_layout(r, t->s, tsp_fonts.regular, &t->v, &lay);
    t->list.r = lay.content;
    ui_files_pathbar(&lay, t->s, tsp_fonts.regular, FILES_VIEW_FOLDER, "/home/user/Documents", 20, &t->pb);
    ui_files_draw(c, r, t->s, &tsp_fonts, &t->v);
}

static void tsp_window(struct ui_window *w, struct tsp_state *t)
{
    memset(w, 0, sizeof(*w));
    w->name = w->title = "Files";
    w->paint = tsp_paint;
    w->ctx = t;
    w->grows = true;
    w->fx = true;
    w->header = true;
    w->resizable = true;
}

/* The window painted into the surface in the screen's coordinates, only
 * the part clip (as refresh_screen_painted paints it). */
static void tsp_paint_surface(struct surface *srf, struct ui_window *w, struct rect r, struct rect clip, bool active,
                              uint32_t s)
{
    struct surface v;
    CHECK(surface_view_at(&v, srf, r.x, r.y));
    struct ui_canvas c;
    ui_canvas_init(&c, &v);
    ui_canvas_clip(&c, clip);
    ui_window_draw(&c, w, r, active, UI_BUTTON_NORMAL, s, &tsp_fonts);
}

/* Every byte of tsp_srf outside the surface's pixels (the guard bytes
 * before it, each row's padding, the bytes after it) as it was. */
static bool tsp_guards_kept(const struct surface *srf, uint32_t bpp)
{
    size_t end = TSP_GUARD + (size_t)srf->pitch * srf->height, row = (size_t)srf->width * bpp;
    if (memcmp(tsp_srf, tsp_keep, TSP_GUARD) != 0 ||
        memcmp(tsp_srf + end, tsp_keep + end, sizeof(tsp_srf) - end) != 0)
        return false;
    for (uint32_t y = 0; y < srf->height; y++) {
        size_t o = TSP_GUARD + (size_t)y * srf->pitch + row;
        if (memcmp(tsp_srf + o, tsp_keep + o, srf->pitch - row) != 0)
            return false;
    }
    return true;
}

/* One case: a screen of bpp bytes, the wallpaper (the desktop's cache),
 * the window at a place on the screen (its top-left corner on it), the
 * surface the screen's size or exactly the window's (rows padded); in
 * place on tsp_a, from the surface on tsp_b; then each change of state
 * painted again in part. */
static void tsp_case(uint32_t bpp, uint32_t s, bool active)
{
    static struct tsp_state ta, tb;
    struct ui_window wa, wb;
    struct surface sa = { 0 }, sb = { 0 }, srf = { 0 }, wl = { 0 };
    tsp_state_init(&ta, s);
    tsp_state_init(&tb, s);
    tsp_window(&wa, &ta);
    tsp_window(&wb, &tb);
    uint32_t pitch = TSP_W * bpp + (uint32_t)tsp_in(0, 7);
    tsp_noise_fill(tsp_bg, sizeof(tsp_bg));     /* the layers under the window, as composed */
    tsp_noise_fill(tsp_srf, sizeof(tsp_srf));               /* stale bytes */
    tsp_noise_fill(tsp_wall, sizeof(tsp_wall));
    CHECK(surface_init(&sa, tsp_a, TSP_W, TSP_H, pitch, bpp));
    CHECK(surface_init(&sb, tsp_b, TSP_W, TSP_H, pitch, bpp));
    CHECK(surface_init(&wl, tsp_wall, TSP_W, TSP_H, TSP_W * bpp, bpp));
    int32_t ww = tsp_in(360, TSP_W), wh = tsp_in(240, TSP_H);
    struct rect r = { tsp_in(0, TSP_W - ww), tsp_in(0, TSP_H - wh), ww, wh };
    bool exact = (tsp_rnd() & 1) != 0;
    uint32_t sw = exact ? (uint32_t)ww : TSP_W, sh = exact ? (uint32_t)wh : TSP_H;
    CHECK(surface_init(&srf, tsp_srf + TSP_GUARD, sw, sh, sw * bpp + (exact ? (uint32_t)tsp_in(0, 7) : 0u), bpp));
    memcpy(tsp_keep, tsp_srf, sizeof(tsp_srf));
    CHECK((size_t)r.y * srf.pitch + (size_t)r.x * bpp <= TSP_GUARD);   /* the view's reach before it */
    if (exact)
        tsp_nexact++;
    struct rect clip = (tsp_rnd() & 1) ? (struct rect){ 0, 0, TSP_W, TSP_H }
                                       : (struct rect){ tsp_in(0, TSP_W / 2), tsp_in(0, TSP_H / 2),
                                                        tsp_in(TSP_W / 4, TSP_W), tsp_in(TSP_H / 4, TSP_H) };
    clip = ui_rect_intersect(clip, (struct rect){ 0, 0, TSP_W, TSP_H });
    struct ui_canvas ca = { &sa, clip }, cb = { &sb, clip };
    /* each composition draws the window over the layers under it again
     * (tsp_bg), as the compositor does */
    memcpy(tsp_a, tsp_bg, sizeof(tsp_a));
    ui_window_draw_fx_see(&ca, &wa, r, 0, active, UI_BUTTON_NORMAL, s, &tsp_fonts, &wl);
    tsp_paint_surface(&srf, &wb, r, r, active, s);
    CHECK(tsp_guards_kept(&srf, bpp));
    memcpy(tsp_b, tsp_bg, sizeof(tsp_b));
    ui_window_draw_fx_see(&cb, &wb, r, &srf, active, UI_BUTTON_NORMAL, s, &tsp_fonts, &wl);
    CHECK(memcmp(tsp_a, tsp_b, sizeof(tsp_a)) == 0);
    /* the rectangles the paint kept: the same in both (screen coordinates),
     * where the in-place drawing painted the whole window (its clip, as
     * the compositor's damage, may miss the window: then nothing is
     * painted in place, nor kept) */
    struct rect seen = ui_rect_intersect(clip, r);
    if (seen.x == r.x && seen.y == r.y && seen.w == r.w && seen.h == r.h) {
        CHECK(ta.list.r.x == tb.list.r.x && ta.list.r.y == tb.list.r.y && ta.list.r.w == tb.list.r.w &&
              ta.list.r.h == tb.list.r.h);
        tsp_nkept++;
    }
    tsp_ncases++;
    if (bpp == 3)
        tsp_n3++;
    /* changes of state, each painted again only where it shows */
    for (int step = 0; step < 3; step++) {
        struct ui_files_layout lay;
        ui_files_layout(r, s, tsp_fonts.regular, &tb.v, &lay);
        struct rect part;
        if (step == 0) {                    /* hover moves from Cut to Copy */
            part = ui_rect_union(lay.button[UF_CUT], lay.button[UF_COPY]);
            ta.v.hover = tb.v.hover = UF_COPY;
        } else if (step == 1) {             /* Copy pressed */
            part = lay.button[UF_COPY];
            ta.v.pressed = tb.v.pressed = UF_COPY;
        } else {                            /* item 3 selected */
            part = ui_list_item_rect(&tb.list, 3);
            ta.items[3].selected = tb.items[3].selected = true;
        }
        if (ui_rect_empty(ui_rect_intersect(part, r)))
            continue;
        memcpy(tsp_a, tsp_bg, sizeof(tsp_a));
        ui_window_draw_fx_see(&ca, &wa, r, 0, active, UI_BUTTON_NORMAL, s, &tsp_fonts, &wl);
        /* a missed repaint first: the surface as it was, the picture old */
        memcpy(tsp_b, tsp_bg, sizeof(tsp_b));
        ui_window_draw_fx_see(&cb, &wb, r, &srf, active, UI_BUTTON_NORMAL, s, &tsp_fonts, &wl);
        if (memcmp(tsp_a, tsp_b, sizeof(tsp_a)) != 0)
            tsp_nmissed++;
        tsp_paint_surface(&srf, &wb, r, ui_rect_intersect(part, r), active, s);
        CHECK(tsp_guards_kept(&srf, bpp));
        memcpy(tsp_b, tsp_bg, sizeof(tsp_b));
        ui_window_draw_fx_see(&cb, &wb, r, &srf, active, UI_BUTTON_NORMAL, s, &tsp_fonts, &wl);
        CHECK(memcmp(tsp_a, tsp_b, sizeof(tsp_a)) == 0);
        tsp_nparts++;
    }
    /* moved (its size kept): drawn from the surface as it is, not painted
     * again (refresh_screen_painted paints nothing for a move), it equals
     * the window painted in place at its new place: no pixel painted
     * depends on where the window is */
    struct rect m = { tsp_in(0, TSP_W - ww), tsp_in(0, TSP_H - wh), ww, wh };
    if (m.x == r.x && m.y == r.y)
        m.x = r.x > 0 ? r.x - 1 : r.x + 1 < TSP_W - ww ? r.x + 1 : r.x;
    if (m.x != r.x || m.y != r.y) {
        memcpy(tsp_a, tsp_bg, sizeof(tsp_a));
        ui_window_draw_fx_see(&ca, &wa, m, 0, active, UI_BUTTON_NORMAL, s, &tsp_fonts, &wl);
        memcpy(tsp_b, tsp_bg, sizeof(tsp_b));
        ui_window_draw_fx_see(&cb, &wb, m, &srf, active, UI_BUTTON_NORMAL, s, &tsp_fonts, &wl);
        CHECK(memcmp(tsp_a, tsp_b, sizeof(tsp_a)) == 0);
        tsp_nmoved++;
    }
}

static void test_screen_paint_random(void)
{
    static const uint32_t steps[] = { 4, 5, 6, 8 };
    int before = unit_failures;
    for (int i = 0; i < 160 && unit_failures - before < 5; i++)
        tsp_case(i % 3 == 0 ? 3u : 4u, steps[i % 4], (i / 4) % 2 == 0);
    CHECK(tsp_ncases == 160);
    CHECK(tsp_n3 > 40);
    CHECK(tsp_nexact > 50);             /* surfaces exactly the window's size */
    CHECK(tsp_nkept > 60);              /* the kept rectangles compared */
    CHECK(tsp_nmoved > 120);            /* moved, not painted again */
    CHECK(tsp_nparts > 100);
    CHECK(tsp_nmissed > 80);            /* a missed repaint shows */
}

/* surface_view_at: (x, y) of the view is (x - ox, y - oy) of the surface,
 * read and written; a negative origin refused. */
static void test_view_at(void)
{
    struct surface s = { 0 }, v = { 0 };
    tsp_noise_fill(tsp_srf, sizeof(tsp_srf));
    CHECK(surface_init(&s, tsp_srf, 100, 80, 100 * 4 + 12, 4));
    CHECK(surface_view_at(&v, &s, 37, 21));
    CHECK_EQ(v.width, 137u);
    CHECK_EQ(v.height, 101u);
    CHECK_EQ(v.pitch, s.pitch);
    for (uint32_t y = 0; y < 80; y += 7)
        for (uint32_t x = 0; x < 100; x += 9)
            CHECK_EQ(surface_get(&v, x + 37, y + 21), surface_get(&s, x, y));
    surface_put(&v, 37 + 5, 21 + 6, 0x123456u);
    CHECK_EQ(surface_get(&s, 5, 6), 0x123456u);
    struct surface keep = v;
    CHECK(!surface_view_at(&v, &s, -1, 0));
    CHECK(!surface_view_at(&v, &s, 0, -1));
    CHECK(v.pixels == keep.pixels && v.width == keep.width);
    CHECK(surface_view_at(&v, &s, 0, 0));
    CHECK(v.pixels == s.pixels && v.width == 100u && v.height == 80u);
}

/* The desktop's effects memory (the corner masks and the scratch, as
 * desk_fx_start sets them up): with it the window painted in place takes
 * ui_fx's smooth corners, as in the kernel. */
static uint16_t tsp_masks[4096 * 4];
static uint32_t tsp_scratch[4096];
static struct ui_fx tsp_fx;

int main(void)
{
    printf("test_ui_screen_paint\n");
    tsp_noise_fill(tsp_noise_bits, sizeof(tsp_noise_bits));
    ui_fx_init(&tsp_fx, tsp_masks, sizeof(tsp_masks) / sizeof(tsp_masks[0]), tsp_scratch,
               sizeof(tsp_scratch) / sizeof(tsp_scratch[0]));
    ui_fx_use(&tsp_fx);
    RUN(test_view_at);
    RUN(test_screen_paint_random);
    printf("  cases: %d windows (%d on 3-byte screens, %d surfaces of the window's size, %d with the kept "
           "rectangles compared, %d moved), %d parts painted again, %d of them shown wrong when not painted "
           "again\n", tsp_ncases, tsp_n3, tsp_nexact, tsp_nkept, tsp_nmoved, tsp_nparts, tsp_nmissed);
    return unit_report("test_ui_screen_paint");
}
