/* Unit tests for kernel/display/ui_settings.c (Madire Settings' window
 * content, 1.6a S4c-2): every control inside the window on every page, at
 * every scale, with and without the line about Live mode, none over
 * another; the control under the pointer; a control acts when it is
 * pressed and let go on it, and only then; the pages by the sidebar and by
 * Home's cards; Tab and Shift+Tab through every page's stops, the arrows
 * inside a group (never out of it), Space and Enter; Align to grid greyed
 * while Auto arrange is on, and every desktop control while the desktop's
 * icons cannot be changed: no press, no Tab stop, no focus left on them;
 * every page painted in tiles equal to the page painted whole, with
 * nothing drawn outside the window, and every choice, hover and ring seen
 * in the picture. The pixels themselves are compared with the Python
 * model's (tests/desktop_ref.py, part static). Fonts are made here. The
 * toolkit's modules are included directly; surface_core.c,
 * wallpaper_core.c and coverage_core.c are linked (the Makefile). */
#include <stdint.h>
#include <stdlib.h>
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
#include "kernel/display/ui_widget.c"
#include "kernel/display/ui_window.c"
#include "kernel/display/ui_about.c"
#include "kernel/display/ui_settings.c"
#include "kernel/settings/settings_core.c"

static uint8_t font_bits[8][256 * 32 * 2];
static struct font font_store[8];

static struct ui_fonts fonts_for(uint32_t s)
{
    static const uint8_t w[4] = { 8, 10, 12, 16 }, h[4] = { 16, 20, 24, 32 };
    int i = s == 4 ? 0 : s == 5 ? 1 : s == 6 ? 2 : 3;
    for (int b = 0; b < 2; b++) {
        struct font *f = &font_store[2 * i + b];
        if (!f->bits) {
            uint8_t rb = (uint8_t)((w[i] + 7) / 8);
            for (uint32_t k = 0; k < 256u * h[i] * rb; k++)
                font_bits[2 * i + b][k] = (uint8_t)((k * (37u + 6u * b) + (k >> 3)) & (b ? 0xB5u : 0xA5u));
            *f = (struct font){ w[i], h[i], rb, font_bits[2 * i + b] };
        }
    }
    return (struct ui_fonts){ &font_store[2 * i], &font_store[2 * i + 1], 0, 0, 0 };
}

static const uint32_t scales[4] = { 4, 5, 6, 8 };

static struct ui_settings make(uint32_t s)
{
    struct ui_settings u;
    memset(&u, 0xA5, sizeof(u));            /* open sets everything of its own */
    u.scale = s;
    u.fonts = fonts_for(s);
    settings_default(&u.set);
    u.note = US_NOTE_NONE;
    u.desk_on = true;
    u.icon_size = 1;
    u.automatic = false;
    u.align = true;
    u.show = true;
    static const char *const about[UI_SETTINGS_ABOUT_ROWS] = {
        "1.5", "Limine 12.9.3 (a boot loader name much longer than the column)", "1024x768x32", "127 MB", "Live" };
    for (int i = 0; i < UI_SETTINGS_ABOUT_ROWS; i++)
        u.about[i] = about[i];
    ui_settings_open(&u);
    return u;
}

static bool inside(struct rect a, struct rect r)
{
    return a.w > 0 && a.h > 0 && a.x >= r.x && a.y >= r.y && a.x + a.w <= r.x + r.w && a.y + a.h <= r.y + r.h;
}

static void test_open(void)
{
    struct ui_settings u = make(4);
    CHECK(u.page == US_HOME && u.focus == US_NAV && u.hover == US_NONE && u.pressed == US_NONE && !u.ring);
    ui_settings_page(&u, US_ABOUT);
    CHECK(u.page == US_ABOUT && u.focus == US_NAV + US_ABOUT);
    ui_settings_page(&u, US_PAGES);         /* no such page: Home */
    CHECK(u.page == US_HOME && u.focus == US_NAV);
    CHECK(strcmp(ui_settings_page_name(US_COLOURS), "Colours") == 0);
    CHECK(strcmp(ui_settings_page_name(US_PAGES), "Home") == 0);
    CHECK_EQ(US_PARTS, 39);
}

/* Every control of every page, at the smallest and a large size. */
static void test_layout(void)
{
    static const int count[US_PAGES] = { 4, 13, 9, 6, 1 };
    for (int i = 0; i < 4; i++)
        for (int big = 0; big < 2; big++)
            for (int note = 0; note < 3; note++)
                for (int page = 0; page < US_PAGES; page++) {
                    uint32_t s = scales[i];
                    struct ui_settings u = make(s);
                    u.note = (uint8_t)note;
                    ui_settings_page(&u, (uint8_t)page);
                    struct rect r = { -37, 91, ui_px(big ? 1000 : UI_SETTINGS_W_DP, s),
                                      ui_px(big ? 700 : UI_SETTINGS_MIN_H_DP, s) };
                    int shown = 0, out = 0, over = 0, hit = 0, ghosts = 0, head = 0;
                    for (int p = US_NONE + 1; p < US_PARTS; p++) {
                        struct rect a = ui_settings_rect(&u, r, p);
                        if (!ui_settings_shown(&u, p)) {
                            ghosts += a.w != 0 || a.h != 0;
                            continue;
                        }
                        shown++;
                        /* with its ring (7 dp outside at most) and under the header */
                        int32_t d = p < US_NAV + US_PAGES ? 0 : ui_px(7, s);
                        out += !inside(ui_rect_inflate(a, d), r);
                        head += a.y - d < r.y + ui_px(48, s);
                        hit += ui_settings_hit(&u, r, a.x + a.w / 2, a.y + a.h / 2) != p ||
                               ui_settings_hit(&u, r, a.x, a.y) != p ||
                               ui_settings_hit(&u, r, a.x + a.w - 1, a.y + a.h - 1) != p;
                        for (int q = p + 1; q < US_PARTS; q++)
                            over += !ui_rect_empty(ui_rect_intersect(a, ui_settings_rect(&u, r, q)));
                    }
                    CHECK_EQ(shown, US_PAGES + count[page]);
                    CHECK(out == 0 && head == 0 && over == 0 && hit == 0 && ghosts == 0);
                    CHECK_EQ(ui_settings_hit(&u, r, r.x + 1, r.y + 1), US_NONE);
                }
}

/* The pointer moved, pressed or let go on part p (US_NONE: on nothing). */
static const struct rect R = { 40, 30, UI_SETTINGS_W_DP, UI_SETTINGS_H_DP };
static int ptr(struct ui_settings *u, int p, bool down, bool edge, bool *ch)
{
    struct rect a = ui_settings_rect(u, R, p);
    return ui_settings_pointer(u, R, p ? a.x + a.w / 2 : R.x + 2, p ? a.y + a.h / 2 : R.y + 2, true, down, edge, ch);
}

static int click(struct ui_settings *u, int p)
{
    bool ch;
    (void)ptr(u, p, false, false, &ch);
    (void)ptr(u, p, true, true, &ch);
    return ptr(u, p, false, true, &ch);
}

static void test_pointer(void)
{
    bool ch;
    struct ui_settings u = make(4);
    /* Hover: drawn again when it changes, and only then. */
    CHECK_EQ(ptr(&u, US_CARD + 1, false, false, &ch), US_NONE);
    CHECK(ch && u.hover == US_CARD + 1);
    CHECK_EQ(ptr(&u, US_CARD + 1, false, false, &ch), US_NONE);
    CHECK(!ch);
    (void)ui_settings_pointer(&u, R, 0, 0, false, false, false, &ch);      /* it left the window */
    CHECK(ch && u.hover == US_NONE);
    /* Every control of every page acts on a press and a release on it. */
    for (int page = 0; page < US_PAGES; page++)
        for (int p = US_NONE + 1; p < US_PARTS; p++) {
            ui_settings_page(&u, (uint8_t)page);
            if (!ui_settings_shown(&u, p))
                continue;
            CHECK_EQ(ptr(&u, p, true, true, &ch), US_NONE);                 /* not at the press */
            CHECK(u.focus == p);
            CHECK_EQ(ptr(&u, p, false, true, &ch), p);
            CHECK(ch && u.pressed == US_NONE);
            int want = p < US_NAV + US_PAGES ? p - US_NAV : p < US_CARD + US_PAGES - 1 ? p - US_CARD + 1 : page;
            CHECK_EQ(u.page, want);
        }
    /* Let go elsewhere, or pressed elsewhere: nothing. */
    ui_settings_page(&u, US_COLOURS);
    (void)ptr(&u, US_ACCENT + 2, true, true, &ch);
    CHECK_EQ(ptr(&u, US_ACCENT + 3, true, false, &ch), US_NONE);
    CHECK_EQ(u.hover, US_NONE);
    CHECK_EQ(ptr(&u, US_ACCENT + 3, false, true, &ch), US_NONE);
    (void)ptr(&u, US_NONE, true, true, &ch);
    CHECK_EQ(ptr(&u, US_ACCENT + 3, false, true, &ch), US_NONE);
    CHECK_EQ(ptr(&u, US_ACCENT + 3, false, true, &ch), US_NONE);            /* a release with no press */
    (void)ui_settings_pointer(&u, R, 0, 0, false, true, true, &ch);         /* a press outside the window */
    CHECK_EQ(ptr(&u, US_ACCENT + 3, false, true, &ch), US_NONE);
    (void)ptr(&u, US_ACCENT + 3, true, true, &ch);
    struct rect a = ui_settings_rect(&u, R, US_ACCENT + 3);                 /* let go there, but under another window */
    CHECK_EQ(ui_settings_pointer(&u, R, a.x + 5, a.y + 5, false, false, true, &ch), US_NONE);
    CHECK_EQ(u.pressed, US_NONE);
    /* A press in the window hides the ring; one outside leaves it. */
    (void)ui_settings_key(&u, US_KEY_TAB, &ch);
    CHECK(u.ring);
    (void)ui_settings_pointer(&u, R, 0, 0, false, true, true, &ch);
    CHECK(u.ring);
    (void)ptr(&u, US_NONE, true, true, &ch);
    CHECK(!u.ring && ch);
}

/* Tab from the sidebar: the stops named, then the sidebar again; Shift+Tab
 * the same way back. */
static void check_tabs(struct ui_settings *u, const int *stops, int n)
{
    bool ch;
    ui_settings_page(u, u->page);
    u->ring = false;
    for (int i = 0; i <= n; i++) {
        CHECK_EQ(ui_settings_key(u, US_KEY_TAB, &ch), US_NONE);
        CHECK(ch && u->ring);
        CHECK_EQ(u->focus, i < n ? stops[i] : US_NAV + u->page);
    }
    for (int i = n; i >= 0; i--) {
        CHECK_EQ(ui_settings_key(u, US_KEY_BACKTAB, &ch), US_NONE);
        CHECK_EQ(u->focus, i > 0 ? stops[i - 1] : US_NAV + u->page);
    }
}

static void test_tabs(void)
{
    struct ui_settings u = make(4);
    check_tabs(&u, (const int[]){ US_CARD, US_CARD + 1, US_CARD + 2, US_CARD + 3 }, 4);
    u.set = (struct settings){ true, SETTINGS_ROSE, SETTINGS_CLAY, SETTINGS_STRONG };
    u.page = US_COLOURS;                    /* each group entered at its choice */
    check_tabs(&u, (const int[]){ US_MODE + 1, US_ACCENT + SETTINGS_ROSE, US_GLASS + SETTINGS_STRONG }, 3);
    u.page = US_BACKGROUND;
    check_tabs(&u, (const int[]){ US_TILE + SETTINGS_CLAY }, 1);
    u.page = US_DESKTOP;
    check_tabs(&u, (const int[]){ US_SIZE + 1, US_AUTO, US_ALIGN, US_SHOW }, 4);
    u.automatic = true;                     /* Align to grid greyed: no stop */
    check_tabs(&u, (const int[]){ US_SIZE + 1, US_AUTO, US_SHOW }, 3);
    u.desk_on = false;                      /* the desktop's icons cannot be changed: the sidebar only */
    check_tabs(&u, 0, 0);
    u.page = US_ABOUT;
    check_tabs(&u, (const int[]){ US_COPY }, 1);
}

static int arrow(struct ui_settings *u, enum ui_settings_key k)
{
    bool ch;
    CHECK_EQ(ui_settings_key(u, k, &ch), US_NONE);      /* an arrow chooses nothing by itself */
    return u->focus;
}

static void test_arrows(void)
{
    struct ui_settings u = make(4);
    struct settings before = u.set;
    bool ch;
    /* The sidebar: up and down, never out of it; the page stays until it is chosen. */
    CHECK_EQ(arrow(&u, US_KEY_UP), US_NAV);
    for (int i = 1; i < US_PAGES; i++)
        CHECK_EQ(arrow(&u, US_KEY_DOWN), US_NAV + i);
    CHECK_EQ(arrow(&u, US_KEY_DOWN), US_NAV + US_ABOUT);
    (void)ui_settings_key(&u, US_KEY_DOWN, &ch);
    CHECK(!ch);                             /* nothing changed */
    CHECK_EQ(u.page, US_HOME);
    CHECK_EQ(ui_settings_key(&u, US_KEY_ACT, &ch), US_NAV + US_ABOUT);
    CHECK(u.page == US_ABOUT && u.ring && u.focus == US_NAV + US_ABOUT);
    /* Home's cards, two in a row. */
    ui_settings_page(&u, US_HOME);
    u.focus = US_CARD;
    CHECK_EQ(arrow(&u, US_KEY_RIGHT), US_CARD + 1);
    CHECK_EQ(arrow(&u, US_KEY_DOWN), US_CARD + 3);
    CHECK_EQ(arrow(&u, US_KEY_DOWN), US_CARD + 3);
    CHECK_EQ(arrow(&u, US_KEY_LEFT), US_CARD + 2);
    CHECK_EQ(arrow(&u, US_KEY_UP), US_CARD);
    CHECK_EQ(arrow(&u, US_KEY_UP), US_CARD);
    CHECK_EQ(arrow(&u, US_KEY_LEFT), US_CARD);
    CHECK_EQ(ui_settings_key(&u, US_KEY_ACT, &ch), US_CARD);
    CHECK_EQ(u.page, US_COLOURS);
    /* One row: up and down move too. */
    u.focus = US_ACCENT;
    CHECK_EQ(arrow(&u, US_KEY_DOWN), US_ACCENT + 1);
    CHECK_EQ(arrow(&u, US_KEY_UP), US_ACCENT);
    CHECK_EQ(arrow(&u, US_KEY_LEFT), US_ACCENT);
    u.focus = US_ACCENT + SETTINGS_ACCENTS - 1;
    CHECK_EQ(arrow(&u, US_KEY_RIGHT), US_ACCENT + SETTINGS_ACCENTS - 1);
    CHECK_EQ(ui_settings_key(&u, US_KEY_ACT, &ch), US_ACCENT + SETTINGS_ACCENTS - 1);
    /* The backgrounds, five in a row of nine. */
    ui_settings_page(&u, US_BACKGROUND);
    u.focus = US_TILE + 4;
    CHECK_EQ(arrow(&u, US_KEY_DOWN), US_TILE + 4);      /* none below the fifth */
    CHECK_EQ(arrow(&u, US_KEY_LEFT), US_TILE + 3);
    CHECK_EQ(arrow(&u, US_KEY_DOWN), US_TILE + 8);
    CHECK_EQ(arrow(&u, US_KEY_RIGHT), US_TILE + 8);
    CHECK_EQ(arrow(&u, US_KEY_UP), US_TILE + 3);
    CHECK_EQ(arrow(&u, US_KEY_UP), US_TILE + 3);
    /* A switch has nothing to move to. */
    ui_settings_page(&u, US_DESKTOP);
    u.focus = US_AUTO;
    for (int k = US_KEY_LEFT; k <= US_KEY_DOWN; k++)
        CHECK_EQ(arrow(&u, (enum ui_settings_key)k), US_AUTO);
    CHECK_EQ(ui_settings_key(&u, US_KEY_ACT, &ch), US_AUTO);
    CHECK(settings_same(&u.set, &before));  /* this file chooses, the desktop applies */
}

static void test_greyed(void)
{
    struct ui_settings u = make(4);
    ui_settings_page(&u, US_DESKTOP);
    CHECK(ui_settings_enabled(&u, US_ALIGN));
    CHECK_EQ(click(&u, US_ALIGN), US_ALIGN);
    u.ring = true;
    u.automatic = true;                     /* turned on elsewhere, the focus and the pointer on Align */
    CHECK(u.focus == US_ALIGN && u.hover == US_ALIGN);
    ui_settings_refresh(&u);
    CHECK(u.focus == US_NAV + US_DESKTOP && u.hover == US_NONE && u.pressed == US_NONE);
    CHECK(!ui_settings_enabled(&u, US_ALIGN) && ui_settings_shown(&u, US_ALIGN));
    CHECK_EQ(click(&u, US_ALIGN), US_NONE);
    CHECK_EQ(click(&u, US_AUTO), US_AUTO);
    u.desk_on = false;
    for (int p = US_SIZE; p <= US_SHOW; p++) {
        CHECK(!ui_settings_enabled(&u, p) && ui_settings_shown(&u, p));
        CHECK_EQ(click(&u, p), US_NONE);
    }
    CHECK_EQ(click(&u, US_NAV + US_ABOUT), US_NAV + US_ABOUT);      /* the sidebar always */
    /* Nothing to move: refresh leaves the focus. */
    u = make(4);
    ui_settings_page(&u, US_COLOURS);
    u.focus = US_GLASS + 2;
    ui_settings_refresh(&u);
    CHECK_EQ(u.focus, US_GLASS + 2);
}

/* ---- The picture ---- */

static uint32_t sum(const uint8_t *p, size_t n)
{
    uint32_t h = 2166136261u;
    for (size_t i = 0; i < n; i++)
        h = (h ^ p[i]) * 16777619u;
    return h;
}

static uint32_t picture(const struct ui_settings *u)
{
    uint32_t W = (uint32_t)R.w, H = (uint32_t)R.h;
    uint8_t *px = calloc((size_t)W * H, 4);
    struct surface sf;
    surface_init(&sf, px, W, H, W * 4, 4);
    struct ui_canvas c;
    ui_canvas_init(&c, &sf);
    ui_settings_paint(&c, (struct rect){ 0, 0, R.w, R.h }, (void *)(uintptr_t)u);
    uint32_t h = sum(px, (size_t)W * H * 4);
    free(px);
    return h;
}

static void check_paint(uint32_t s, uint32_t bpp, uint8_t page, uint8_t note)
{
    struct ui_settings u = make(s);
    u.note = note;
    ui_settings_page(&u, page);
    u.ring = true;
    u.focus = page == US_COLOURS ? US_ACCENT + 7 : page == US_BACKGROUND ? US_TILE + 8 : page == US_DESKTOP ? US_SHOW :
              page == US_HOME ? US_CARD + 3 : US_COPY;
    struct rect r = { 23, 17, ui_px(UI_SETTINGS_W_DP, s), ui_px(UI_SETTINGS_MIN_H_DP, s) };
    uint32_t W = (uint32_t)(r.w + 50), H = (uint32_t)(r.h + 40);
    size_t n = (size_t)W * H * bpp;
    uint8_t *pa = malloc(n), *pb = malloc(n);
    for (size_t i = 0; i < n; i++)
        pa[i] = pb[i] = (uint8_t)(i * 13 + (i >> 10));
    struct surface sa, sb;
    surface_init(&sa, pa, W, H, W * bpp, bpp);
    surface_init(&sb, pb, W, H, W * bpp, bpp);
    struct ui_canvas ca, cb;
    ui_canvas_init(&ca, &sa);
    ui_settings_paint(&ca, r, &u);
    int outside = 0;
    for (uint32_t y = 0; y < H; y++)
        for (uint32_t x = 0; x < W; x++)
            if (!ui_rect_contains(r, (int32_t)x, (int32_t)y))
                outside += memcmp(pa + ((size_t)y * W + x) * bpp, pb + ((size_t)y * W + x) * bpp, bpp) != 0;
    CHECK_EQ(outside, 0);
    /* In tiles; the page's own ground (the window's) is not drawn here, so
     * the tiles start from the same pixels. */
    ui_canvas_init(&cb, &sb);
    for (int32_t ty = -9; ty < (int32_t)H; ty += 97)
        for (int32_t tx = -3; tx < (int32_t)W; tx += 183) {
            ui_canvas_clip(&cb, (struct rect){ tx, ty, 183, 97 });
            ui_settings_paint(&cb, r, &u);
        }
    CHECK(memcmp(pa, pb, n) == 0);
    free(pa);
    free(pb);
}

static void test_paint(void)
{
    for (uint8_t page = 0; page < US_PAGES; page++) {
        check_paint(4, 4, page, US_NOTE_NONE);
        check_paint(5, 3, page, US_NOTE_LIVE);
        check_paint(8, 4, page, US_NOTE_READONLY);
    }
}

/* Every choice and state is seen: each picture differs from the others. */
static void test_seen(void)
{
    static uint32_t h[96];
    int n = 0, twins = 0;
    struct ui_settings u = make(4);
#define SEEN() (h[n++] = picture(&u))
    for (uint8_t note = 0; note < 3; note++) {
        u.note = note;
        SEEN();
    }
    u.note = US_NOTE_NONE;
    ui_settings_page(&u, US_COLOURS);
    for (uint8_t a = 0; a < SETTINGS_ACCENTS; a++) {
        u.set.accent = a;
        SEEN();
    }
    u.set.accent = 0;
    u.set.glass = SETTINGS_SUBTLE;
    SEEN();
    u.set.glass = SETTINGS_STRONG;
    SEEN();
    u.set.light = true;
    SEEN();
    ui_settings_page(&u, US_BACKGROUND);
    for (uint8_t b = 0; b < SETTINGS_BACKGROUNDS; b++) {
        u.set.background = b;
        SEEN();
    }
    ui_settings_page(&u, US_DESKTOP);
    for (uint8_t z = 0; z < 3; z++) {
        u.icon_size = z;
        SEEN();
    }
    u.automatic = true;                     /* with Align to grid greyed */
    SEEN();
    u.automatic = false;
    u.align = false;
    SEEN();
    u.show = false;
    SEEN();
    u.desk_on = false;
    SEEN();
    u.desk_on = true;
    u.ring = true;                          /* the ring on every control */
    for (uint8_t page = 0; page < US_PAGES; page++) {
        ui_settings_page(&u, page);
        for (int p = US_CARD; p < US_PARTS; p++)
            if (ui_settings_shown(&u, p)) {
                u.focus = (uint8_t)p;
                SEEN();
            }
        for (int p = US_NAV; p < US_NAV + US_PAGES && page == US_ABOUT; p++) {
            u.focus = (uint8_t)p;
            SEEN();
        }
    }
    CHECK_EQ(n, 3 + 8 + 3 + 9 + 7 + 33 + 5);
    for (int i = 0; i < n; i++)
        for (int k = i + 1; k < n; k++)
            twins += h[i] == h[k];
    CHECK_EQ(twins, 0);
    /* A control drawn for the pointer: the cards, the modes, Copy, the sidebar. */
    u = make(4);
    uint32_t rest = picture(&u);
    u.hover = US_CARD + 2;
    CHECK(picture(&u) != rest);
    u.hover = US_NAV + 2;
    CHECK(picture(&u) != rest);
    u.hover = US_NAV;                       /* the page shown: its row stays as it is */
    CHECK(picture(&u) == rest);
#undef SEEN
}

/* What is painted again after a pointer or key call (ui_settings_moved) is
 * enough: the old picture with that part painted again equals the new one
 * whole, for every control gaining and losing the pointer, the press and
 * the ring, on every page. */
static void draw_on(uint8_t *px, struct ui_settings *u, struct rect r, struct rect clip)
{
    struct surface sf;
    surface_init(&sf, px, (uint32_t)r.w, (uint32_t)r.h, (uint32_t)r.w * 4, 4);
    for (int32_t y = clip.y; y < clip.y + clip.h; y++)
        memset(px + ((size_t)y * (size_t)r.w + (size_t)clip.x) * 4, 0x31, (size_t)clip.w * 4);
    struct ui_canvas c;
    ui_canvas_init(&c, &sf);
    ui_canvas_clip(&c, clip);
    ui_settings_paint(&c, r, u);
}

static void check_moved(uint32_t s, uint8_t page)
{
    struct ui_settings u = make(s);
    ui_settings_page(&u, page);
    struct rect r = { 0, 0, ui_px(UI_SETTINGS_W_DP, s), ui_px(UI_SETTINGS_MIN_H_DP, s) };
    size_t n = (size_t)r.w * (size_t)r.h * 4;
    uint8_t *kept = malloc(n), *whole = malloc(n);
    struct ui_settings_look was;
    int bad = 0, steps = 0;
    draw_on(kept, &u, r, r);
    ui_settings_look(&u, &was);
    CHECK(ui_rect_empty(ui_settings_moved(&u, r, &was)));      /* nothing changed: nothing to paint */
    for (int p = US_NAV; p <= US_PARTS; p++) {
        if (p < US_PARTS && !ui_settings_shown(&u, p))
            continue;
        for (int k = 0; k < 4; k++) {       /* the pointer, the press, the focus with its ring, the focus alone */
            ui_settings_look(&u, &was);
            uint8_t part = p == US_PARTS ? US_NONE : (uint8_t)p;
            u.hover = k == 0 ? part : u.hover;
            u.pressed = k == 1 ? part : US_NONE;
            u.focus = k >= 2 && part ? part : u.focus;
            u.ring = k == 2;
            struct rect q = ui_settings_moved(&u, r, &was);
            if (!ui_rect_empty(q))
                draw_on(kept, &u, r, q);
            draw_on(whole, &u, r, r);
            bad += memcmp(kept, whole, n) != 0;
            steps++;
        }
    }
    CHECK_EQ(bad, 0);
    CHECK(steps >= 28);
    ui_settings_look(&u, &was);
    ui_settings_page(&u, (uint8_t)((page + 1) % US_PAGES));
    struct rect q = ui_settings_moved(&u, r, &was);
    CHECK(q.x == r.x && q.y == r.y && q.w == r.w && q.h == r.h);        /* another page: all of it */
    free(kept);
    free(whole);
}

static void test_moved(void)
{
    for (uint8_t page = 0; page < US_PAGES; page++)
        check_moved(page & 1 ? 5 : 4, page);
}

int main(void)
{
    printf("test_ui_settings\n");
    RUN(test_moved);
    RUN(test_open);
    RUN(test_layout);
    RUN(test_pointer);
    RUN(test_tabs);
    RUN(test_arrows);
    RUN(test_greyed);
    RUN(test_paint);
    RUN(test_seen);
    return unit_report("test_ui_settings");
}
