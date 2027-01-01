/*
 * The desktop's icons and its dialog, drawn (1.5 stage 15b); see
 * ui_deskdraw.h.
 */
#include "kernel/display/ui_deskdraw.h"
#include "kernel/display/ui_about.h"        /* ui_text_fit */
#include "kernel/display/ui_cicon.h"
#include "kernel/display/ui_fx.h"
#include "kernel/display/ui_icon.h"
#include "kernel/display/ui_rect.h"
#include "kernel/display/ui_theme.h"
#include "kernel/display/ui_trace.h"

#define DD_NAME_MAX (UI_TEXTFIELD_MAX + 1)
/* 1.6a R3 (the concept, report G20-G23): a 44 dp icon 6 dp down the 92 x 82
 * cell, its name 56 dp down over a 1 dp black shadow at 0.50, the selected
 * plate accent at 0.28 with a 1 dp accent.2 edge at 0.75 (the owner; 0.60
 * planned), radius 10. 1.6a S4b: those are Dark's; in Light a white shadow
 * and the plate at 0.18 (ui_theme.h). 1.6a D2: these are Medium's measures;
 * every size's icon and name lie where desk_size_def (ui_deskicons.h) says. */
#define DD_RADIUS_DP 10
#define DD_PLATE_A   ui_mixv(UI_X_PLATE)    /* 1.6a S4b: 0.28 in Dark, 0.18 in Light */
#define DD_EDGE_A    192                /* 1.6a R3: 0.75 (the owner, 0.60 was 2.68:1 at worst) */
#define DD_SHADOW_A  128
#define DD_CUT_A     ui_mixv(UI_X_CUT)  /* as ui_list.c's LIST_CUT_A */

/* A pair for the contrast trace (ui_trace.h): rgb against `bg.deep`, the
 * edge and plate colour between the desktop's marks and the wallpaper. */
static void dd_trace(int kind, uint32_t rgb, uint32_t on)
{
#ifdef UI_TRACE
    UI_TRACE_PAIR(kind, rgb, on);
#else
    (void)kind;
    (void)rgb;
    (void)on;
#endif
}

struct rect ui_desk_field_rect(const struct desk_icons *d, uint32_t i)
{
    uint32_t s = d->scale;
    struct rect it = desk_icons_cell(d, i);
    /* 1.6a R3: on the 82 dp cell, its text where the name is (label_y). */
    return (struct rect){ it.x + ui_px(2, s), it.y + ui_px(desk_size_def(d->size)->label_y - 6, s), it.w - ui_px(4, s),
                          ui_px(26, s) };
}

struct rect ui_desk_bounds(const struct desk_icons *d, uint32_t n)
{
    struct rect b = { 0, 0, 0, 0 };
    for (uint32_t i = 0; i < n && i < d->n; i++)
        b = ui_rect_empty(b) ? desk_icons_cell(d, i) : ui_rect_union(b, desk_icons_cell(d, i));
    return b;
}

/* Icon i's marks (1.6a R3: the concept's plate on the cell). */
static void dd_marks(const struct ui_canvas *c, const struct desk_icons *d, uint32_t i, struct rect cell)
{
    uint32_t s = d->scale;
    int32_t g = ui_px(2, s), R = ui_px(DD_RADIUS_DP, s);
    bool sel = d->sel[i] != 0;
    if (sel) {
        dd_trace(UI_TRACE_STATE, ui_col(UI_C_ACCENT_2), ui_col(UI_C_BG_DEEP));
        ui_fill_round_aa(c, cell, R, ui_col(UI_C_ACCENT), DD_PLATE_A);
        ui_frame_round_aa(c, cell, R, ui_px(1, s), ui_col(UI_C_ACCENT_2), DD_EDGE_A);
    }
    if (d->ring && d->cursor >= 0 && (uint32_t)d->cursor == i) {
        /* 1.6a R3-2 (the owner's decision): `text`, over the wallpaper and
         * the plate at least 4.92:1; `accent` fell to 1.80:1 there. */
        dd_trace(UI_TRACE_STATE, ui_col(UI_C_TEXT), sel ? ui_mix(ui_col(UI_C_BG_DEEP), ui_col(UI_C_ACCENT), DD_PLATE_A)
                                                        : ui_col(UI_C_BG_DEEP));
        ui_frame_round(c, ui_rect_inflate(cell, -g), R - g, g, UI_CORNERS_ALL, ui_col(UI_C_TEXT));
    }
    if (d->drop >= 0 && (uint32_t)d->drop == i) {
        dd_trace(UI_TRACE_CARRIED_POINTER, ui_col(UI_C_SURFACE_HOVER), ui_col(UI_C_BG_DEEP));
        ui_fill_round(c, cell, R, UI_CORNERS_ALL, ui_col(UI_C_SURFACE_HOVER));
        dd_trace(UI_TRACE_STATE, ui_col(UI_C_ACCENT), ui_col(UI_C_SURFACE_HOVER));
        ui_frame_round(c, cell, R, ui_px(1, s), UI_CORNERS_ALL, ui_col(UI_C_ACCENT));
    }
}

/* The icon at (x, y), px pixels, with its 1 dp bg.deep edge; a cut icon
 * (1.6a R3) on a bg.deep silhouette, its colours mixed DD_CUT_A (as
 * LIST_CUT_A: 77/256 in Dark, 51/256 in Light) towards bg.deep: the icon at
 * 0.70, in Light 0.80. */
static void dd_icon(const struct ui_canvas *c, int icon, int32_t x, int32_t y, int32_t px, uint32_t s, bool cut)
{
    static const int8_t around[8][2] = { { -1, -1 }, { 0, -1 }, { 1, -1 }, { -1, 0 },
                                         { 1, 0 },   { -1, 1 }, { 0, 1 },  { 1, 1 } };
    int32_t e = ui_px(1, s);
    for (int k = 0; k < 8; k++)
        ui_cicon_draw_mono(c, icon, x + around[k][0] * e, y + around[k][1] * e, px, ui_col(UI_C_BG_DEEP));
    if (!cut) {
        ui_cicon_draw_on(c, icon, x, y, px, ui_col(UI_C_BG_DEEP));
        return;
    }
    ui_cicon_draw_mono(c, icon, x, y, px, ui_col(UI_C_BG_DEEP));
    ui_cicon_draw_on_dim(c, icon, x, y, px, ui_col(UI_C_BG_DEEP), DD_CUT_A);
}

/* Icon i's name, centred label_y down its cell, over its shadow (1.6a
 * R3: no plate). */
static void dd_name(const struct ui_canvas *c, const struct desk_icons *d, struct rect cell, const char *name,
                    const struct font *f)
{
    uint32_t s = d->scale;
    char shown[DD_NAME_MAX], cut[DD_NAME_MAX];
    if (!name)
        return;
    ui_name_shown(name, shown, sizeof(shown));
    ui_text_fit(f, shown, cell.w - 4 * ui_px(2, s), cut, sizeof(cut));
    int32_t tw = ui_text_width(f, cut), tx = cell.x + (cell.w - tw) / 2;
    int32_t ty = cell.y + ui_px(desk_size_def(d->size)->label_y, s);
    /* The trace (ui_trace.h): the shadow on bg.deep stands for bg.deep (it
     * only darkens), so the name's pixels on it are judged on bg.deep; every
     * shade of it (the interface font's shadow is anti-aliased: bg.deep
     * mixed towards black by 1 to DD_SHADOW_A / 256). Likewise on what a
     * name can lie on in the trace scenes besides: a selected icon's plate
     * (`accent` at DD_PLATE_A over bg.deep, no token: the tool judges it as
     * computed) and a drop target's surface.hover. The trace build only. */
#ifdef UI_TRACE
    const uint32_t dd_under[3] = { ui_col(UI_C_BG_DEEP),
                                   ui_mix(ui_col(UI_C_BG_DEEP), ui_col(UI_C_ACCENT), DD_PLATE_A),
                                   ui_col(UI_C_SURFACE_HOVER) };
    for (int u = 0; u < 3; u++)
        for (int64_t k = 1; k <= DD_SHADOW_A; k++)
            dd_trace(UI_TRACE_UNDER, ui_mix(dd_under[u], ui_theme_cur.label_shadow, k), dd_under[u]);
#endif
    ui_text_alpha(c, f, tx, ty + ui_px(1, s), cut, ui_theme_cur.label_shadow, DD_SHADOW_A);   /* 1.6a S4b: white in Light */
    ui_text(c, f, tx, ty, cut, ui_col(UI_C_TEXT));
}

void ui_desk_draw(const struct ui_canvas *c, const struct ui_desk_view *v, const struct ui_fonts *f)
{
    const struct desk_icons *d = v->icons;
    uint32_t s = d->scale;
    if (ui_rect_empty(c->clip))
        return;
    const struct desk_size_def *z = desk_size_def(d->size);     /* 1.6a D2 */
    int32_t ip = ui_px(z->icon, s);
    for (uint32_t i = 0; i < d->n; i++) {
        struct rect cell = desk_icons_cell(d, i);
        struct ui_canvas cc = { c->s, ui_rect_intersect(c->clip, cell) };
        if (ui_rect_empty(cc.clip))
            continue;
        dd_marks(&cc, d, i, cell);
        int icon = i == 0 ? (v->trash_full ? UI_ICON_TRASH_FULL : UI_ICON_TRASH) : v->items[i - 1u].icon;
        const char *name = i == 0 ? UI_DESK_TRASH_NAME : v->items[i - 1u].name;
        if (icon != UI_ICON_NONE)
            dd_icon(&cc, icon, cell.x + (cell.w - ip) / 2, cell.y + ui_px(z->icon_y, s), ip, s,
                    i > 0 && v->items[i - 1u].cut);
        if (v->renaming >= 0 && (uint32_t)v->renaming == i && v->field)
            ui_textfield_draw(&cc, v->field, ui_desk_field_rect(d, i), s, f, true);
        else
            dd_name(&cc, d, cell, name, ui_fonts_label(f));
    }
    if (v->band_on) {
        /* 1.6a S4c (R-25): accent.2; the accent was 2.29:1 on the Dark
         * wallpaper's brightest part. */
        dd_trace(UI_TRACE_STATE, ui_col(UI_C_ACCENT_2), ui_col(UI_C_BG_DEEP));
        ui_frame_round(c, v->band, 0, ui_px(1, s), UI_CORNERS_ALL, ui_col(UI_C_ACCENT_2));
    }
}

/* ---- the dialog ---- */

void ui_desk_dialog_init(struct ui_desk_dialog *d, uint32_t s, const struct ui_fonts *f, int32_t width, int32_t bar_y,
                         const char *line1, const char *line2, const char *action, bool ring)
{
    ui_desk_dialog_init3(d, s, f, width, bar_y, line1, line2, 0, action, ring);
}

/* 1.5 stage 15e: d's extra height for a third line (dp). */
static int32_t dd_extra(const struct ui_desk_dialog *d)
{
    return d->line3 && d->line3[0] ? 20 : 0;
}

void ui_desk_dialog_init3(struct ui_desk_dialog *d, uint32_t s, const struct ui_fonts *f, int32_t width,
                          int32_t bar_y, const char *line1, const char *line2, const char *line3, const char *action,
                          bool ring)
{
    d->line3 = line3;                   /* 1.5 stage 15e: a third line makes the dialog 192 dp tall */
    int32_t w = ui_px(360, s), h = ui_px(172 + dd_extra(d), s), y = (bar_y - h) / 2;
    /* Field by field: no struct copy the compiler could turn into a library call. */
    d->w.name = UI_DESK_DLG_TITLE;
    d->w.title = UI_DESK_DLG_TITLE;
    d->w.icon = UI_ICON_DESKTOP;
    d->w.w = w;
    d->w.h = h;
    d->w.esc_closes = false;
    d->w.buttons = 0;
    d->w.minimised = false;
    d->w.maximised = false;
    d->w.min_st = UI_BUTTON_NORMAL;
    d->w.max_st = UI_BUTTON_NORMAL;
    d->w.fx = true;                     /* 1.6a R3: the v0.3 frame (opaque: Q1) */
    d->w.paint = ui_desk_dialog_paint;
    d->w.ctx = d;
    d->w.open = true;
    d->w.r = (struct rect){ (width - w) / 2, y < 0 ? 0 : y, w, h };
    d->w.close = UI_BUTTON_NORMAL;
    d->w.dirty = false;
    d->scale = s;
    d->fonts.regular = f->regular;
    d->fonts.bold = f->bold;
    d->line1 = line1;
    d->line2 = line2;
    d->buttons = action ? 2 : 1;
    d->label[0] = action ? "Cancel" : UI_DESK_DLG_OK;
    d->label[1] = action;
    d->st[0] = d->st[1] = UI_BUTTON_NORMAL;
    d->focus = 0;
    d->ring = ring;
}

/* Button b in a dialog at r: a question's from 136 and 240 dp, a message's one from 240; 116 dp down (1.5
 * stage 15e: `extra` dp lower with a third line). */
static struct rect dd_button_at(struct rect r, uint32_t s, int buttons, int b, int32_t extra)
{
    int32_t a = buttons == 2 && b == 0 ? 136 : 240;
    int32_t x0 = ui_px(a, s), x1 = ui_px(a + 96, s), y0 = ui_px(116 + extra, s), y1 = ui_px(148 + extra, s);
    return (struct rect){ r.x + x0, r.y + y0, x1 - x0, y1 - y0 };
}

struct rect ui_desk_dialog_button(const struct ui_desk_dialog *d, int b)
{
    return dd_button_at(d->w.r, d->scale, d->buttons, b, dd_extra(d));
}

void ui_desk_dialog_paint(const struct ui_canvas *c, struct rect r, void *ctx)
{
    const struct ui_desk_dialog *d = ctx;
    uint32_t s = d->scale;
    char cut[96];
    ui_text_fit(d->fonts.regular, d->line1 ? d->line1 : "", ui_px(312, s), cut, sizeof(cut));
    ui_text(c, d->fonts.regular, r.x + ui_px(24, s), r.y + ui_px(56, s), cut, ui_col(UI_C_TEXT));
    ui_text_fit(d->fonts.regular, d->line2 ? d->line2 : "", ui_px(312, s), cut, sizeof(cut));
    ui_text(c, d->fonts.regular, r.x + ui_px(24, s), r.y + ui_px(76, s), cut, ui_col(UI_C_TEXT));
    if (dd_extra(d)) {                  /* 1.5 stage 15e: the third line */
        ui_text_fit(d->fonts.regular, d->line3, ui_px(312, s), cut, sizeof(cut));
        ui_text(c, d->fonts.regular, r.x + ui_px(24, s), r.y + ui_px(96, s), cut, ui_col(UI_C_TEXT));
    }
    for (int b = 0; b < d->buttons && b < 2; b++) {
        bool primary = b == d->buttons - 1;     /* the last button: the action, or a message's OK */
        struct ui_button btn = { dd_button_at(r, s, d->buttons, b, dd_extra(d)), d->label[b], UI_ICON_NONE, 0 };
        ui_button_draw(c, &btn, primary ? &ui_style_restart : &ui_style_cancel, d->st[b], d->ring && d->focus == b, s,
                       &d->fonts);
    }
}

void ui_desk_dialog_draw(const struct ui_canvas *c, const struct ui_desk_dialog *d)
{
    ui_window_draw_fx(c, &d->w, d->w.r, 0, true, d->w.close, d->scale, &d->fonts);    /* 1.6a R3 */
}

/* One line of text into line (size bytes): as much as fits in max_px,
 * broken after a space where one is (else cut); the rest after it (its
 * leading spaces skipped). */
static const char *dd_wrap_line(const struct font *f, const char *text, int32_t max_px, char *line, uint32_t size)
{
    uint32_t n = 0, cut = 0, space = 0;
    /* The longest start that fits (in bytes), and its last space. 1.6a R2:
     * each start measured whole (kerning; for a bitmap font the sum of
     * its bytes' widths, as before). */
    while (text[n] && n + 1 < size) {
        if (ui_text_width_n(f, text, n + 1) > max_px)
            break;
        if (text[n] == ' ')
            space = n;
        n++;
    }
    cut = !text[n] ? n : space ? space : n;
    for (uint32_t i = 0; i < cut; i++)
        line[i] = text[i];
    line[cut] = '\0';
    const char *rest = text + cut;
    while (*rest == ' ')
        rest++;
    return rest;
}

void ui_desk_wrap(const struct font *f, const char *text, int32_t max_px, char *line1, char *line2, uint32_t size)
{
    line1[0] = line2[0] = '\0';
    if (!text || size < 2)
        return;
    ui_text_fit(f, dd_wrap_line(f, text, max_px, line1, size), max_px, line2, size);
}

void ui_desk_wrap3(const struct font *f, const char *text, int32_t max_px, char *line1, char *line2, char *line3,
                   uint32_t size)
{
    line1[0] = line2[0] = line3[0] = '\0';
    if (!text || size < 2)
        return;
    const char *rest = dd_wrap_line(f, text, max_px, line1, size);
    if (ui_text_width(f, rest) <= max_px) {     /* two lines hold it: ui_desk_wrap's */
        ui_text_fit(f, rest, max_px, line2, size);
        return;
    }
    ui_text_fit(f, dd_wrap_line(f, rest, max_px, line2, size), max_px, line3, size);
}

bool ui_desk_fits3(const struct font *f, const char *text, int32_t max_px, uint32_t size)
{
    char line[256];
    if (!text)
        return true;
    if (size > sizeof(line))
        size = sizeof(line);
    if (size < 2)
        return !text[0];
    const char *rest = dd_wrap_line(f, text, max_px, line, size);
    rest = dd_wrap_line(f, rest, max_px, line, size);
    uint32_t n = 0;
    while (rest[n])
        n++;
    return n < size && ui_text_width(f, rest) <= max_px;     /* the third line, as ui_text_fit takes it */
}
