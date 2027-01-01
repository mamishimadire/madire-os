/*
 * Madire Settings' window content (1.6a S4c-2); see ui_settings.h.
 */
#include "kernel/display/ui_settings.h"
#include "kernel/display/ui_about.h"
#include "kernel/display/ui_fx.h"
#include "kernel/display/ui_icon.h"
#include "kernel/display/ui_rect.h"
#include "kernel/display/ui_theme.h"
#include "kernel/display/wallpaper_core.h"

#define US_WHITE 0xFFFFFFu              /* the switch's knob while off (R-24) */

_Static_assert(UI_ACCENTS == SETTINGS_ACCENTS, "one colour set per accent");
_Static_assert(WP_SOLIDS == SETTINGS_BACKGROUNDS - 1, "one colour per background but the wallpaper");
_Static_assert(US_PARTS <= 255, "a part fits its byte");

static const char *const us_names[US_PAGES] = { "Home", "Colours", "Background", "Desktop", "About" };
static const int us_icons[US_PAGES] = { UI_ICON_PLACE_HOME, UI_ICON_PALETTE, UI_ICON_PLACE_PICTURES,
                                        UI_ICON_PLACE_DESKTOP, UI_ICON_ABOUT };
static const char *const us_sizes[3] = { "Small", "Medium", "Large" };

/* The groups, in Tab's order on each page: the first control, how many,
 * how many in a row, and the page (US_PAGES: every page). Home's cards are
 * a stop each: `single`. */
struct us_group {
    uint8_t first, n, row, page;
    bool single;
};
static const struct us_group us_groups[] = {
    { US_NAV, US_PAGES, 1, US_PAGES, false },
    { US_CARD, US_PAGES - 1, 2, US_HOME, true },
    { US_MODE, 2, 2, US_COLOURS, false },
    { US_ACCENT, SETTINGS_ACCENTS, SETTINGS_ACCENTS, US_COLOURS, false },
    { US_GLASS, SETTINGS_GLASSES, SETTINGS_GLASSES, US_COLOURS, false },
    { US_TILE, SETTINGS_BACKGROUNDS, 5, US_BACKGROUND, false },
    { US_SIZE, 3, 3, US_DESKTOP, false },
    { US_AUTO, 1, 1, US_DESKTOP, false },
    { US_ALIGN, 1, 1, US_DESKTOP, false },
    { US_SHOW, 1, 1, US_DESKTOP, false },
    { US_COPY, 1, 1, US_ABOUT, false },
};
#define US_GROUPS ((int)(sizeof(us_groups) / sizeof(us_groups[0])))

static const struct us_group *us_group_of(int part)
{
    for (int i = 0; i < US_GROUPS; i++)
        if (part >= us_groups[i].first && part < us_groups[i].first + us_groups[i].n)
            return &us_groups[i];
    return 0;
}

const char *ui_settings_page_name(uint8_t page)
{
    return us_names[page < US_PAGES ? page : US_HOME];
}

void ui_settings_page(struct ui_settings *u, uint8_t page)
{
    u->page = page < US_PAGES ? page : US_HOME;
    u->focus = (uint8_t)(US_NAV + u->page);
    u->hover = US_NONE;
    u->pressed = US_NONE;
}

void ui_settings_open(struct ui_settings *u)
{
    ui_settings_page(u, US_HOME);
    u->ring = false;
}

bool ui_settings_shown(const struct ui_settings *u, int part)
{
    const struct us_group *g = us_group_of(part);
    return g && (g->page == US_PAGES || g->page == u->page);
}

bool ui_settings_enabled(const struct ui_settings *u, int part)
{
    if (!ui_settings_shown(u, part))
        return false;
    if (part >= US_SIZE && part <= US_SHOW && !u->desk_on)
        return false;
    return part != US_ALIGN || !u->automatic;   /* Auto arrange keeps the grid */
}

void ui_settings_refresh(struct ui_settings *u)
{
    if (!ui_settings_enabled(u, u->focus))
        u->focus = (uint8_t)(US_NAV + u->page);
    if (!ui_settings_enabled(u, u->hover))
        u->hover = US_NONE;
    if (!ui_settings_enabled(u, u->pressed))
        u->pressed = US_NONE;
}

void ui_settings_look(const struct ui_settings *u, struct ui_settings_look *l)
{
    l->page = u->page;
    l->focus = u->focus;
    l->hover = u->hover;
    l->pressed = u->pressed;
    l->ring = u->ring;
}

struct rect ui_settings_moved(const struct ui_settings *u, struct rect r, const struct ui_settings_look *was)
{
    struct rect out = { 0, 0, 0, 0 };
    if (was->page != u->page)
        return r;
    if (was->focus == u->focus && was->hover == u->hover && was->pressed == u->pressed && was->ring == u->ring)
        return out;
    const uint8_t parts[6] = { was->focus, u->focus, was->hover, u->hover, was->pressed, u->pressed };
    for (int i = 0; i < 6; i++) {
        int p = parts[i], to = p;
        if (p >= US_GLASS && p < US_TILE)       /* a three-way control's ring is round all of it */
            p = US_GLASS, to = US_TILE - 1;
        else if (p >= US_SIZE && p < US_AUTO)
            p = US_SIZE, to = US_AUTO - 1;
        struct rect q = ui_rect_union(ui_settings_rect(u, r, p), ui_settings_rect(u, r, to));
        if (!ui_rect_empty(q))          /* 10: past the widest focus ring (7 outside, 2 wide) */
            out = ui_rect_union(out, ui_rect_inflate(q, ui_px(10, u->scale)));
    }
    return ui_rect_intersect(out, r);
}

/* The choice made in part's group (a single control: itself). */
static int us_choice(const struct ui_settings *u, const struct us_group *g)
{
    switch (g->first) {
    case US_NAV:
        return US_NAV + u->page;
    case US_MODE:
        return US_MODE + (u->set.light ? 1 : 0);
    case US_ACCENT:
        return US_ACCENT + u->set.accent;
    case US_GLASS:
        return US_GLASS + u->set.glass;
    case US_TILE:
        return US_TILE + u->set.background;
    case US_SIZE:
        return US_SIZE + u->icon_size;
    default:
        return g->first;
    }
}

/* ---- Layout ---- */

struct us_lay {
    uint32_t s;
    struct rect r;
    int32_t side;                       /* the sidebar's right edge */
    int32_t cx, cw;                     /* the page's column */
    int32_t top;                        /* the page's first line under the note, in dp */
};

static struct us_lay us_layout(const struct ui_settings *u, struct rect r)
{
    struct us_lay l = { u->scale, r, r.x + ui_px(200, u->scale), 0, ui_px(472, u->scale), 60 };
    l.cx = l.side + (r.x + r.w - l.side - l.cw) / 2;
    if (u->note != US_NOTE_NONE)
        l.top += 42;
    return l;
}

/* A rectangle of the page, in dp from the column's left and the window's top. */
static struct rect us_at(const struct us_lay *l, int32_t x, int32_t y, int32_t w, int32_t h)
{
    return (struct rect){ l->cx + ui_px(x, l->s), l->r.y + ui_px(y, l->s), ui_px(w, l->s), ui_px(h, l->s) };
}

/* A three-way control whose right edge is 12 dp inside the column, its top at y. */
#define US_SEG_W 76
static struct rect us_seg(const struct us_lay *l, int32_t y)
{
    return us_at(l, 472 - 12 - 3 * US_SEG_W - 6, y, 3 * US_SEG_W + 6, 32);
}

static struct rect us_segment(const struct us_lay *l, int32_t y, int32_t i)
{
    return us_at(l, 472 - 12 - 3 * US_SEG_W - 3 + i * US_SEG_W, y + 3, US_SEG_W, 26);
}

struct rect ui_settings_rect(const struct ui_settings *u, struct rect r, int part)
{
    struct us_lay l = us_layout(u, r);
    const struct us_group *g = us_group_of(part);
    if (!ui_settings_shown(u, part))
        return (struct rect){ 0, 0, 0, 0 };
    int32_t i = part - g->first, t = l.top;
    switch (g->first) {
    case US_NAV:
        return (struct rect){ r.x + ui_px(10, l.s), r.y + ui_px(56 + 38 * i, l.s), ui_px(180, l.s), ui_px(34, l.s) };
    case US_CARD:
        return us_at(&l, i % 2 * 240, t + 48 + i / 2 * 132, 232, 120);
    case US_MODE:
        return us_at(&l, i * 240, t + 24, 232, 142);
    case US_ACCENT:
        return us_at(&l, 18 + i * 42, t + 242, 28, 28);
    case US_GLASS:
        return us_segment(&l, t + 341, i);
    case US_TILE:
        return us_at(&l, i % 5 * 97, t + 216 + i / 5 * 92, 84, 56);
    case US_SIZE:
        return us_segment(&l, t + 57, i);
    case US_COPY:
        return us_at(&l, 472 - 16 - 88, t + 32, 88, 32);
    default:                            /* a switch */
        return us_at(&l, 472 - 16 - 40, t + 44 + 58 * (part - US_AUTO + 1) + 18, 40, 22);
    }
}

int ui_settings_hit(const struct ui_settings *u, struct rect r, int32_t x, int32_t y)
{
    for (int p = US_NONE + 1; p < US_PARTS; p++)
        if (ui_settings_enabled(u, p) && ui_rect_contains(ui_settings_rect(u, r, p), x, y))
            return p;
    return US_NONE;
}

/* ---- The pointer and the keys ---- */

/* A control acted on: a page's row or card shows the page. */
static void us_act(struct ui_settings *u, int part)
{
    bool ring = u->ring;
    if (part >= US_NAV && part < US_NAV + US_PAGES)
        ui_settings_page(u, (uint8_t)(part - US_NAV));
    else if (part >= US_CARD && part < US_CARD + US_PAGES - 1)
        ui_settings_page(u, (uint8_t)(part - US_CARD + 1));
    u->ring = ring;
}

int ui_settings_pointer(struct ui_settings *u, struct rect r, int32_t x, int32_t y, bool in, bool down, bool edge,
                        bool *changed)
{
    uint8_t hover = u->hover, focus = u->focus;
    bool ring = u->ring;
    int acted = US_NONE, at = in ? ui_settings_hit(u, r, x, y) : US_NONE;
    *changed = false;
    if (down && edge) {
        u->pressed = (uint8_t)at;
        if (in)
            u->ring = false;
        if (at != US_NONE)
            u->focus = (uint8_t)at;
    }
    u->hover = (uint8_t)(!down || at == u->pressed ? at : US_NONE);
    if (!down) {
        if (edge && at != US_NONE && at == u->pressed)
            acted = at;
        u->pressed = US_NONE;
    }
    if (acted != US_NONE) {
        us_act(u, acted);
        u->hover = (uint8_t)ui_settings_hit(u, r, x, y);
        *changed = true;
    }
    *changed |= u->hover != hover || u->ring != ring || (u->ring && u->focus != focus);
    return acted;
}

/* The next stop from the focus, `step` 1 or -1: a group's choice, or each
 * of Home's cards. Only groups with a control to use count. */
static int us_next_stop(const struct ui_settings *u, int step)
{
    int stops[16], n = 0, here = 0;
    for (int i = 0; i < US_GROUPS; i++) {
        const struct us_group *g = &us_groups[i];
        if (!ui_settings_enabled(u, g->first))
            continue;
        for (int k = 0; k < (g->single ? g->n : 1); k++) {
            if (g->single ? u->focus == g->first + k : us_group_of(u->focus) == g)
                here = n;
            stops[n++] = g->single ? g->first + k : us_choice(u, g);
        }
    }
    return stops[(here + step + n) % n];
}

int ui_settings_key(struct ui_settings *u, enum ui_settings_key k, bool *changed)
{
    *changed = true;                    /* the ring at least */
    bool ring = u->ring;
    u->ring = true;
    const struct us_group *g = us_group_of(u->focus);
    int32_t i = u->focus - g->first, to = i;
    switch (k) {
    case US_KEY_TAB:
    case US_KEY_BACKTAB:
        u->focus = (uint8_t)us_next_stop(u, k == US_KEY_TAB ? 1 : -1);
        return US_NONE;
    case US_KEY_LEFT:
        to = i - 1;
        break;
    case US_KEY_RIGHT:
        to = i + 1;
        break;
    case US_KEY_UP:
        to = i - g->row;
        if (g->n == g->row)             /* one row: up and down move too */
            to = i - 1;
        break;
    case US_KEY_DOWN:
        to = i + g->row;
        if (g->n == g->row)
            to = i + 1;
        break;
    case US_KEY_ACT: {
        int part = u->focus;
        us_act(u, part);
        return part;
    }
    }
    if (to >= 0 && to < g->n)
        u->focus = (uint8_t)(g->first + to);
    else
        *changed = !ring;
    return US_NONE;
}

/* ---- Drawing ---- */

static void us_text_mid(const struct ui_canvas *c, const struct font *f, int32_t x, int32_t w, int32_t y, const char *t,
                        uint32_t rgb)
{
    ui_text(c, f, x + (w - ui_text_width(f, t)) / 2, y, t, rgb);
}

static void us_text_right(const struct ui_canvas *c, const struct font *f, int32_t x1, int32_t y, const char *t,
                          uint32_t rgb)
{
    ui_text(c, f, x1 - ui_text_width(f, t), y, t, rgb);
}

static void us_card(const struct ui_canvas *c, uint32_t s, struct rect q, uint32_t edge)
{
    ui_fill_round_aa(c, q, ui_px(12, s), ui_col(UI_C_SURFACE), 256);
    ui_frame_round_aa(c, q, ui_px(12, s), ui_px(1, s), edge, 256);
}

/* The ring d dp outside q, whose radius is `rad` dp. */
static void us_ring(const struct ui_canvas *c, uint32_t s, struct rect q, int32_t rad, int32_t d, uint32_t rgb)
{
    ui_frame_round_aa(c, ui_rect_inflate(q, ui_px(d, s)), ui_px(rad + d, s), ui_px(2, s), rgb, 256);
}

static void us_check(const struct ui_canvas *c, uint32_t s, int32_t x, int32_t y)
{
    ui_fill_round_aa(c, (struct rect){ x, y, ui_px(20, s), ui_px(20, s) }, ui_px(10, s), ui_col(UI_C_ACCENT), 256);
    ui_icon_draw(c, UI_ICON_CHECK, x + ui_px(3, s), y + ui_px(3, s), ui_px(14, s), ui_col(UI_C_TEXT_ON_ACCENT));
}

/* A bold heading and, if given, its line of small text. */
static void us_head(const struct ui_canvas *c, const struct ui_settings *u, const struct us_lay *l, int32_t y,
                    const char *h, const char *d)
{
    ui_text(c, u->fonts.bold, l->cx, l->r.y + ui_px(y, l->s), h, ui_col(UI_C_TEXT));
    if (d)
        ui_text(c, ui_fonts_small(&u->fonts), l->cx, l->r.y + ui_px(y + 19, l->s), d, ui_col(UI_C_TEXT_MUTED));
}

/* A small desktop in q, of the theme `light` with the background and the
 * accent chosen: its ground (the wallpaper: a glow of five soft shapes on
 * bg.base), a window with its sidebar and three lines, the taskbar with
 * four tiles. */
static void us_mini(const struct ui_canvas *c, const struct ui_settings *u, struct rect q, bool light, uint32_t ground)
{
    uint32_t s = u->scale;
    const uint32_t *t = (light ? &ui_palette_light : &ui_palette_dark)->rgb;
    int32_t x = q.x, y = q.y, w = q.w, h = q.h, one = ui_px(1, s);
    ui_fill_round_aa(c, q, ui_px(8, s), ground ? wallpaper_solid_rgb(light, ground) : t[UI_C_BG_BASE], 256);
    for (int32_t k = 0; !ground && k < 5; k++)
        ui_fill_round_aa(c, (struct rect){ x + w * 2 / 5 + ui_px(6 * k, s), y + h / 3 + ui_px(5 * k, s),
                                           w / 2 - ui_px(12 * k, s), h / 2 - ui_px(8 * k, s) },
                         ui_px(20, s), t[UI_C_ACCENT_GLOW], 34);
    struct rect v = { x + w / 5, y + h / 6, w * 11 / 20, h / 2 };
    ui_fill_round_aa(c, v, ui_px(6, s), t[UI_C_SURFACE_WINDOW], 256);
    ui_frame_round_aa(c, v, ui_px(6, s), one, t[UI_C_BORDER_WINDOW], 256);
    ui_fill_round_aa(c, (struct rect){ v.x + one, v.y + one, w / 7, v.h - 2 * one }, ui_px(5, s), t[UI_C_SURFACE_SIDE], 256);
    for (int32_t k = 0; k < 3; k++)
        ui_fill_round_aa(c, (struct rect){ v.x + w / 7 + ui_px(10, s), v.y + ui_px(12 + 11 * k, s),
                                           w / 4 - ui_px(9 * k, s), ui_px(4, s) },
                         ui_px(2, s), t[UI_C_TEXT_MUTED], 200);
    int32_t bw = w * 2 / 5;
    struct rect b = { x + (w - bw) / 2, y + h - ui_px(17, s), bw, ui_px(11, s) };
    ui_fill_round_aa(c, b, ui_px(5, s), t[UI_C_SURFACE_BAR], 256);
    ui_frame_round_aa(c, b, ui_px(5, s), one, t[UI_C_SURFACE_BAR_EDGE], 256);
    for (int32_t k = 0; k < 4; k++)
        ui_fill_round_aa(c, (struct rect){ b.x + ui_px(8 + 11 * k, s), y + h - ui_px(14, s), ui_px(6, s), ui_px(6, s) },
                         ui_px(2, s), k == 0 ? ui_theme_accent_rgb(light, u->set.accent) : t[UI_C_TEXT_MUTED], 256);
}

/* The three-way control at y; `first` its first part. */
static void us_three(const struct ui_canvas *c, const struct ui_settings *u, const struct us_lay *l, int32_t y,
                     const char *const *names, int first, int32_t sel)
{
    uint32_t s = l->s;
    struct rect q = us_seg(l, y);
    bool on = ui_settings_enabled(u, first);
    ui_fill_round_aa(c, q, ui_px(8, s), ui_col(UI_C_SURFACE_ACTIVE), 256);
    for (int32_t i = 0; i < 3; i++) {
        struct rect g = us_segment(l, y, i);
        bool chosen = on && i == sel;
        if (chosen)
            ui_fill_round_aa(c, g, ui_px(6, s), ui_col(UI_C_ACCENT), 256);
        us_text_mid(c, chosen ? u->fonts.bold : u->fonts.regular, g.x, g.w, l->r.y + ui_px(y + 8, s), names[i],
                    ui_col(chosen ? UI_C_TEXT_ON_ACCENT : on ? UI_C_TEXT : UI_C_DISABLED));
        if (u->ring && u->focus == first + i && !chosen)
            ui_frame_round_aa(c, g, ui_px(6, s), ui_px(2, s), ui_col(UI_C_ACCENT), 256);
    }
    if (u->ring && u->focus >= first && u->focus < first + 3)
        us_ring(c, s, q, 8, 4, ui_col(UI_C_ACCENT));
}

static void us_switch(const struct ui_canvas *c, const struct ui_settings *u, struct rect r, int part, bool on)
{
    uint32_t s = u->scale;
    struct rect q = ui_settings_rect(u, r, part);
    bool grey = !ui_settings_enabled(u, part);
    ui_fill_round_aa(c, q, ui_px(11, s), ui_col(on ? UI_C_ACCENT : UI_C_SWITCH_OFF), grey ? 110 : 256);
    ui_fill_round_aa(c, (struct rect){ q.x + ui_px(on ? 21 : 3, s), q.y + ui_px(3, s), ui_px(16, s), ui_px(16, s) },
                     ui_px(8, s), on ? ui_col(UI_C_TEXT_ON_ACCENT) : US_WHITE, grey ? 140 : 256);
    if (u->ring && u->focus == part)
        us_ring(c, s, q, 11, 4, ui_col(UI_C_ACCENT));
}

static void us_sidebar(const struct ui_canvas *c, const struct ui_settings *u, struct rect r)
{
    uint32_t s = u->scale;
    int32_t w = ui_px(200, s), one = ui_px(1, s);
    ui_fill(c, (struct rect){ r.x, r.y, w, r.h }, ui_col(UI_C_SURFACE_SIDE));
    ui_fill(c, (struct rect){ r.x + w - one, r.y, one, r.h }, ui_col(UI_C_BORDER));
    ui_text(c, u->fonts.bold, r.x + ui_px(20, s), r.y + ui_px(17, s), UI_SETTINGS_TITLE, ui_col(UI_C_TEXT));
    for (int i = 0; i < US_PAGES; i++) {
        struct rect q = ui_settings_rect(u, r, US_NAV + i);
        bool on = i == u->page;
        if (on) {
            ui_fill_round_aa(c, q, ui_px(7, s), ui_col(UI_C_ROW_SEL), 256);
            ui_fill_round_aa(c, (struct rect){ q.x, q.y + ui_px(8, s), ui_px(3, s), ui_px(18, s) }, ui_px(1, s),
                             ui_col(UI_C_ACCENT), 256);
        } else if (u->hover == US_NAV + i) {
            ui_fill_round_aa(c, q, ui_px(7, s), ui_col(UI_C_SURFACE_ACTIVE), 256);
        }
        ui_icon_draw(c, us_icons[i], q.x + ui_px(12, s), q.y + ui_px(8, s), ui_px(18, s),
                     ui_col(on ? UI_C_ACCENT : UI_C_TEXT_MUTED));
        ui_text(c, on ? u->fonts.bold : u->fonts.regular, q.x + ui_px(42, s), q.y + ui_px(9, s), us_names[i],
                ui_col(on ? UI_C_TEXT_SELECTED : UI_C_TEXT));
        if (u->ring && u->focus == US_NAV + i)
            us_ring(c, s, q, 9, 0, ui_col(UI_C_ACCENT));
    }
}

/* a, b and z put together in out (size bytes), cut to fit. */
static const char *us_join(char *out, uint32_t size, const char *a, const char *b, const char *z)
{
    const char *part[3] = { a, b, z };
    uint32_t n = 0;
    for (int i = 0; i < 3; i++)
        for (const char *p = part[i]; *p && n + 1 < size; p++)
            out[n++] = *p;
    out[n] = 0;
    return out;
}

static void us_home(const struct ui_canvas *c, const struct ui_settings *u, struct rect r, const struct us_lay *l)
{
    uint32_t s = l->s;
    char a[4][48], b1[48];
    const char *first[4] = {
        u->set.light ? "Light" : "Dark",
        u->set.background == SETTINGS_WALLPAPER ? "Madire wallpaper" : settings_background_names[u->set.background],
        !u->desk_on ? "Not available" : u->show ? us_join(a[2], sizeof(a[2]), us_sizes[u->icon_size], " icons", "")
                                                : "Icons hidden",
        us_join(a[3], sizeof(a[3]), "Madire OS ", u->about[0], ""),
    };
    const char *second[4] = {
        us_join(b1, sizeof(b1), settings_accent_names[u->set.accent], " accent, ",
                us_join(a[0], sizeof(a[0]), settings_glass_names[u->set.glass], " glass", "")),
        u->set.background == SETTINGS_WALLPAPER ? "Or one of eight colours" : "Changes with Dark and Light",
        !u->desk_on ? "" : u->automatic ? "Auto arrange on" : u->align ? "Align to grid on" : "Align to grid off",
        u->about[4],
    };
    us_head(c, u, l, l->top, "Make Madire yours", "Choose a category. Changes apply at once.");
    for (int i = 0; i < 4; i++) {
        struct rect q = ui_settings_rect(u, r, US_CARD + i);
        us_card(c, s, q, ui_col(u->hover == US_CARD + i ? UI_C_ACCENT : UI_C_BORDER));
        ui_fill_round_aa(c, (struct rect){ q.x + ui_px(16, s), q.y + ui_px(16, s), ui_px(36, s), ui_px(36, s) },
                         ui_px(8, s), ui_col(UI_C_ROW_SEL), 256);
        ui_icon_draw(c, us_icons[i + 1], q.x + ui_px(25, s), q.y + ui_px(25, s), ui_px(18, s), ui_col(UI_C_ACCENT));
        ui_text(c, u->fonts.bold, q.x + ui_px(64, s), q.y + ui_px(26, s), us_names[i + 1], ui_col(UI_C_TEXT));
        ui_icon_draw(c, UI_ICON_CHEVRON, q.x + ui_px(204, s), q.y + ui_px(27, s), ui_px(14, s), ui_col(UI_C_TEXT_MUTED));
        ui_text(c, u->fonts.regular, q.x + ui_px(16, s), q.y + ui_px(66, s), first[i], ui_col(UI_C_TEXT));
        ui_text(c, ui_fonts_small(&u->fonts), q.x + ui_px(16, s), q.y + ui_px(88, s), second[i], ui_col(UI_C_TEXT_MUTED));
        if (u->ring && u->focus == US_CARD + i)
            us_ring(c, s, q, 12, 4, ui_col(UI_C_ACCENT));
    }
}

static void us_colours(const struct ui_canvas *c, const struct ui_settings *u, struct rect r, const struct us_lay *l)
{
    uint32_t s = l->s;
    int32_t t = l->top;
    us_head(c, u, l, t, "Mode", 0);
    for (int i = 0; i < 2; i++) {
        struct rect q = ui_settings_rect(u, r, US_MODE + i);
        bool on = (i == 1) == u->set.light;
        us_card(c, s, q, ui_col(u->hover == US_MODE + i ? UI_C_ACCENT : UI_C_BORDER));
        us_mini(c, u, (struct rect){ q.x + ui_px(8, s), q.y + ui_px(8, s), ui_px(216, s), ui_px(100, s) }, i == 1,
                u->set.background);
        ui_text(c, on ? u->fonts.bold : u->fonts.regular, q.x + ui_px(14, s), q.y + ui_px(117, s), i ? "Light" : "Dark",
                ui_col(UI_C_TEXT));
        if (on) {
            ui_frame_round_aa(c, q, ui_px(12, s), ui_px(2, s), ui_col(UI_C_ACCENT), 256);
            us_check(c, s, q.x + ui_px(202, s), q.y + ui_px(114, s));
        }
        if (u->ring && u->focus == US_MODE + i)
            us_ring(c, s, q, 12, 4, ui_col(UI_C_ACCENT));
    }
    us_head(c, u, l, t + 182, "Accent colour", "Used for buttons, switches and the selected row.");
    us_card(c, s, us_at(l, 0, t + 224, 472, 64), ui_col(UI_C_BORDER));
    for (int i = 0; i < SETTINGS_ACCENTS; i++) {
        struct rect q = ui_settings_rect(u, r, US_ACCENT + i);
        ui_fill_round_aa(c, q, ui_px(14, s), ui_theme_accent_rgb(u->set.light, (uint32_t)i), 256);
        if (i == u->set.accent) {
            us_ring(c, s, q, 14, 4, ui_col(UI_C_TEXT));
            ui_icon_draw(c, UI_ICON_CHECK, q.x + ui_px(6, s), q.y + ui_px(6, s), ui_px(16, s), ui_col(UI_C_TEXT_ON_ACCENT));
        }
        if (u->ring && u->focus == US_ACCENT + i)
            us_ring(c, s, q, 14, 7, ui_col(UI_C_ACCENT));
    }
    us_text_right(c, u->fonts.regular, l->cx + ui_px(472 - 18, s), r.y + ui_px(t + 249, s),
                  settings_accent_names[u->set.accent], ui_col(UI_C_TEXT));
    us_head(c, u, l, t + 304, "Transparency", 0);
    us_card(c, s, us_at(l, 0, t + 328, 472, 58), ui_col(UI_C_BORDER));
    ui_text(c, u->fonts.regular, l->cx + ui_px(16, s), r.y + ui_px(t + 340, s), "Glass strength", ui_col(UI_C_TEXT));
    ui_text(c, ui_fonts_small(&u->fonts), l->cx + ui_px(16, s), r.y + ui_px(t + 360, s), "How much shows through",
            ui_col(UI_C_TEXT_MUTED));
    us_three(c, u, l, t + 341, settings_glass_names, US_GLASS, u->set.glass);
}

static void us_background(const struct ui_canvas *c, const struct ui_settings *u, struct rect r, const struct us_lay *l)
{
    uint32_t s = l->s, bg = u->set.background;
    int32_t t = l->top;
    const struct font *sm = ui_fonts_small(&u->fonts);
    us_card(c, s, us_at(l, 0, t, 472, 156), ui_col(UI_C_BORDER));
    us_mini(c, u, us_at(l, 12, t + 12, 210, 132), u->set.light, bg);
    ui_text(c, u->fonts.bold, l->cx + ui_px(240, s), r.y + ui_px(t + 36, s),
            bg == SETTINGS_WALLPAPER ? "Madire wallpaper" : settings_background_names[bg], ui_col(UI_C_TEXT));
    ui_text(c, sm, l->cx + ui_px(240, s), r.y + ui_px(t + 60, s),
            bg == SETTINGS_WALLPAPER ? "The blue glow with the M" : "One plain colour", ui_col(UI_C_TEXT_MUTED));
    ui_text(c, sm, l->cx + ui_px(240, s), r.y + ui_px(t + 78, s), "Changes with Dark and Light", ui_col(UI_C_TEXT_MUTED));
    us_head(c, u, l, t + 172, "Choose a background", "Every colour has a Dark and a Light version.");
    for (uint32_t i = 0; i < SETTINGS_BACKGROUNDS; i++) {
        struct rect q = ui_settings_rect(u, r, US_TILE + (int)i);
        if (i == SETTINGS_WALLPAPER)
            us_mini(c, u, q, u->set.light, 0);
        else
            ui_fill_round_aa(c, q, ui_px(8, s), wallpaper_solid_rgb(u->set.light, i), 256);
        ui_frame_round_aa(c, q, ui_px(8, s), ui_px(1, s), ui_col(UI_C_TEXT_MUTED), 256);
        if (i == bg) {
            us_ring(c, s, q, 8, 4, ui_col(UI_C_ACCENT));
            us_check(c, s, q.x + ui_px(58, s), q.y + ui_px(6, s));
        }
        if (u->ring && u->focus == US_TILE + (int)i)
            us_ring(c, s, q, 8, 7, ui_col(UI_C_ACCENT));
        us_text_mid(c, sm, q.x, q.w, q.y + ui_px(64, s), i == SETTINGS_WALLPAPER ? "Madire" : settings_background_names[i],
                    ui_col(UI_C_TEXT));
    }
}

static void us_desktop(const struct ui_canvas *c, const struct ui_settings *u, struct rect r, const struct us_lay *l)
{
    static const char *const rows[4][2] = {
        { "Icon size", "How large desktop icons are" },
        { "Auto arrange", "Keeps icons in order, with no gaps" },
        { "Align to grid", "Icons move to the nearest free place" },
        { "Show desktop icons", "Hides icons; your files stay in Desktop" },
    };
    uint32_t s = l->s;
    int32_t t = l->top + 44;
    us_head(c, u, l, l->top, "Desktop icons", "The same choices as the desktop's View menu.");
    us_card(c, s, us_at(l, 0, t, 472, 4 * 58), ui_col(UI_C_BORDER));
    for (int i = 0; i < 4; i++) {
        ui_text(c, u->fonts.regular, l->cx + ui_px(16, s), r.y + ui_px(t + 58 * i + 12, s), rows[i][0], ui_col(UI_C_TEXT));
        ui_text(c, ui_fonts_small(&u->fonts), l->cx + ui_px(16, s), r.y + ui_px(t + 58 * i + 32, s), rows[i][1],
                ui_col(UI_C_TEXT_MUTED));
        if (i)
            ui_fill(c, us_at(l, 16, t + 58 * i, 472 - 32, 1), ui_col(UI_C_BORDER));
    }
    us_three(c, u, l, t + 13, us_sizes, US_SIZE, u->icon_size);
    us_switch(c, u, r, US_AUTO, u->automatic);
    us_switch(c, u, r, US_ALIGN, u->align);
    us_switch(c, u, r, US_SHOW, u->show);
}

static void us_about(const struct ui_canvas *c, const struct ui_settings *u, struct rect r, const struct us_lay *l)
{
    uint32_t s = l->s;
    int32_t t = l->top;
    char name[48];
    us_card(c, s, us_at(l, 0, t, 472, 96), ui_col(UI_C_BORDER));
    /* The logo's tile, dark in both themes, and the logo as About's (ui_about.c). */
    struct rect q = us_at(l, 20, t + 16, 64, 64);
    ui_fill_round_aa(c, q, ui_px(14, s), ui_palette_dark.rgb[UI_C_SURFACE_BAR], 256);
    int64_t m = wp_fx(56 * (int64_t)q.w, 64 * 210);
    wp_logo_draw(c->s, c->clip, ((int64_t)q.x << 8) + wp_fx(q.w, 2) - 144 * m,
                 ((int64_t)q.y << 8) + wp_fx(q.w, 2) - wp_mul(wp_fx(167, 2), m), m);
    ui_text(c, u->fonts.bold, l->cx + ui_px(104, s), r.y + ui_px(t + 26, s),
            us_join(name, sizeof(name), "Madire OS ", u->about[0], ""), ui_col(UI_C_TEXT));
    ui_text(c, ui_fonts_small(&u->fonts), l->cx + ui_px(104, s), r.y + ui_px(t + 50, s), "Simple. Secure. Further together.",
            ui_col(UI_C_TEXT_MUTED));
    q = ui_settings_rect(u, r, US_COPY);
    ui_fill_round_aa(c, q, ui_px(8, s), ui_col(u->hover == US_COPY ? UI_C_SURFACE_HOVER : UI_C_SURFACE_ACTIVE), 256);
    us_text_mid(c, u->fonts.regular, q.x, q.w, q.y + ui_px(8, s), "Copy", ui_col(UI_C_TEXT));
    if (u->ring && u->focus == US_COPY)
        us_ring(c, s, q, 8, 4, ui_col(UI_C_ACCENT));
    us_card(c, s, us_at(l, 0, t + 112, 472, 40 * UI_SETTINGS_ABOUT_ROWS), ui_col(UI_C_BORDER));
    for (int i = 0; i < UI_SETTINGS_ABOUT_ROWS; i++) {
        char v[UI_ABOUT_VALUE_MAX];
        ui_text_fit(u->fonts.regular, u->about[i], ui_px(300, s), v, sizeof(v));
        ui_text(c, u->fonts.regular, l->cx + ui_px(16, s), r.y + ui_px(t + 112 + 40 * i + 13, s), ui_about_labels[i],
                ui_col(UI_C_TEXT_MUTED));
        us_text_right(c, u->fonts.regular, l->cx + ui_px(472 - 16, s), r.y + ui_px(t + 112 + 40 * i + 13, s), v,
                      ui_col(UI_C_TEXT));
        if (i)
            ui_fill(c, us_at(l, 16, t + 112 + 40 * i, 472 - 32, 1), ui_col(UI_C_BORDER));
    }
}

void ui_settings_paint(const struct ui_canvas *c, struct rect r, void *ctx)
{
    const struct ui_settings *u = ctx;
    struct us_lay l = us_layout(u, r);
    uint32_t s = l.s;
    us_sidebar(c, u, r);
    us_text_mid(c, u->fonts.bold, l.side, r.x + r.w - l.side - ui_px(120, s), r.y + ui_px(17, s), us_names[u->page],
                ui_col(UI_C_TEXT));
    if (u->note != US_NOTE_NONE) {
        struct rect q = us_at(&l, 0, 60, 472, 32);
        ui_fill_round_aa(c, q, ui_px(8, s), ui_col(UI_C_SURFACE_ACTIVE), 256);
        ui_icon_draw(c, UI_ICON_ABOUT, q.x + ui_px(10, s), q.y + ui_px(8, s), ui_px(16, s), ui_col(UI_C_TEXT));
        ui_text(c, ui_fonts_small(&u->fonts), q.x + ui_px(34, s), q.y + ui_px(9, s),
                u->note == US_NOTE_LIVE ? "Live mode: changes last until you turn Madire off."
                                        : "/home is read-only: changes last until you restart.",
                ui_col(UI_C_TEXT));
    }
    switch (u->page) {
    case US_HOME:
        us_home(c, u, r, &l);
        break;
    case US_COLOURS:
        us_colours(c, u, r, &l);
        break;
    case US_BACKGROUND:
        us_background(c, u, r, &l);
        break;
    case US_DESKTOP:
        us_desktop(c, u, r, &l);
        break;
    default:
        us_about(c, u, r, &l);
        break;
    }
}
