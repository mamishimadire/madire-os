/*
 * The toolkit's label and button (1.3 stage 2); see ui_widget.h.
 */
#include "kernel/display/ui_widget.h"
#include "kernel/display/ui_icon.h"
#include "kernel/display/ui_rect.h"
#include "kernel/display/ui_theme.h"
#include "kernel/display/ui_trace.h"

/* Hover and pressed colours are set only where the Design Guide gives
 * them (section 8: the close button; the Calculator's pressed key; 1.3
 * stage 5, section 9: the Restart dialog's buttons). 1.6a stage 4a: each
 * colour a reference to the colour table (UI_TOK), resolved when drawn. */
const struct ui_button_style ui_style_close = {
    { UI_COLOUR_NONE, UI_TOK(UI_C_DANGER), UI_TOK(UI_C_DANGER_PRESSED) },
    { UI_TOK(UI_C_TEXT), UI_TOK(UI_C_TEXT), UI_TOK(UI_C_TEXT) }, false, 0, 0, false,
};
const struct ui_button_style ui_style_secondary = {
    { UI_TOK(UI_C_SURFACE_ACTIVE), UI_COLOUR_UNSET, UI_COLOUR_UNSET },
    { UI_TOK(UI_C_TEXT), UI_COLOUR_UNSET, UI_COLOUR_UNSET }, false, 4, UI_CORNERS_ALL, false,
};
const struct ui_button_style ui_style_primary = {
    { UI_TOK(UI_C_ACCENT), UI_COLOUR_UNSET, UI_COLOUR_UNSET },
    { UI_TOK(UI_C_TEXT_ON_ACCENT), UI_COLOUR_UNSET, UI_COLOUR_UNSET }, true, 4, UI_CORNERS_ALL, false,
};
const struct ui_button_style ui_style_key = {
    { UI_TOK(UI_C_SURFACE_ACTIVE), UI_COLOUR_UNSET, UI_TOK(UI_C_ACCENT) },
    { UI_TOK(UI_C_TEXT), UI_COLOUR_UNSET, UI_TOK(UI_C_TEXT_ON_ACCENT) }, false, 4, UI_CORNERS_ALL, false,
};
const struct ui_button_style ui_style_key_equals = {
    { UI_TOK(UI_C_ACCENT), UI_COLOUR_UNSET, UI_TOK(UI_C_ACCENT) },
    { UI_TOK(UI_C_TEXT_ON_ACCENT), UI_COLOUR_UNSET, UI_TOK(UI_C_TEXT_ON_ACCENT) }, false, 4, UI_CORNERS_ALL, false,
};
/* 1.3 stage 5: the Restart dialog's buttons (the Design Guide, section 9:
 * hover surface.hover / accent.hover, labels unchanged; pressed
 * accent.pressed with the label in text). */
const struct ui_button_style ui_style_cancel = {
    { UI_TOK(UI_C_SURFACE_ACTIVE), UI_TOK(UI_C_SURFACE_HOVER), UI_TOK(UI_C_ACCENT_PRESSED) },
    { UI_TOK(UI_C_TEXT), UI_TOK(UI_C_TEXT), UI_TOK(UI_C_TEXT) }, false, 4, UI_CORNERS_ALL, true,
};
const struct ui_button_style ui_style_restart = {
    { UI_TOK(UI_C_ACCENT), UI_TOK(UI_C_ACCENT_HOVER), UI_TOK(UI_C_ACCENT_PRESSED) },
    { UI_TOK(UI_C_TEXT_ON_ACCENT), UI_TOK(UI_C_TEXT_ON_ACCENT), UI_TOK(UI_C_TEXT) }, true, 4, UI_CORNERS_ALL, false,
};

/* floor(a / 2) for any sign. */
static int32_t half_down(int64_t a)
{
    return (int32_t)(a >= 0 ? a / 2 : -((-a + 1) / 2));
}

void ui_label_draw(const struct ui_canvas *c, struct rect r, const struct font *f, const char *text,
                   uint32_t rgb, enum ui_align align)
{
    struct ui_canvas in = { c->s, ui_rect_intersect(c->clip, r) };
    if (ui_rect_empty(in.clip))
        return;
    int64_t tw = ui_text_width(f, text), x = r.x;
    if (align == UI_ALIGN_CENTRE)
        x = (int64_t)r.x + half_down((int64_t)r.w - tw);
    else if (align == UI_ALIGN_RIGHT)
        x = (int64_t)r.x + r.w - tw;
    ui_text(&in, f, (int32_t)x, (int32_t)((int64_t)r.y + half_down((int64_t)r.h - f->height)), text, rgb);
}

#ifdef UI_TRACE
/* 1.5 stage 16b: (x, y) is drawn on, inside the canvas's clip (which is
 * always inside the surface). */
static bool widget_in_clip(const struct ui_canvas *c, int64_t x, int64_t y)
{
    return x >= c->clip.x && y >= c->clip.y && x < (int64_t)c->clip.x + c->clip.w &&
           y < (int64_t)c->clip.y + c->clip.h;
}
#endif

bool ui_button_draw(const struct ui_canvas *c, const struct ui_button *b, const struct ui_button_style *style,
                    enum ui_button_state st, bool focused, uint32_t s, const struct ui_fonts *f)
{
    if ((unsigned)st >= UI_BUTTON_STATES)
        return false;
    /* 1.6a stage 4a: the style's colours resolved through the colour table
     * (a reference to no token: unset, not drawn). */
    uint32_t fill = ui_rgb(style->fill[st]), fg = ui_rgb(style->fg[st]);
    if (fill == UI_COLOUR_UNSET || fg == UI_COLOUR_UNSET || b->icon < UI_ICON_NONE || b->icon >= UI_ICON_COUNT)
        return false;
    struct rect r = b->r;
    int32_t radius = ui_px(style->radius_dp, s);
    if (radius > r.w / 2)
        radius = r.w / 2;
    if (radius > r.h / 2)
        radius = r.h / 2;
    if (radius < 0)
        radius = 0;
#ifdef UI_TRACE
    /* 1.3 stage 4a: a hover or pressed fill is a state mark (ui_trace.h).
     * 1.5 stage 16b: recorded only where it is drawn (inside the clip). */
    int64_t cx = (int64_t)r.x + r.w / 2, cy = (int64_t)r.y + r.h / 2;
    if (st != UI_BUTTON_NORMAL && fill != UI_COLOUR_NONE && widget_in_clip(c, cx, cy))
        UI_TRACE_PAIR(st == UI_BUTTON_HOVER && style->hover_by_pointer ? UI_TRACE_CARRIED_POINTER : UI_TRACE_STATE,
                      fill, surface_get(c->s, (uint32_t)cx, (uint32_t)cy));
#endif
    if (fill != UI_COLOUR_NONE)
        ui_fill_round(c, r, radius, style->corners, fill);
    if (b->icon != UI_ICON_NONE) {
        int32_t p = ui_px(b->icon_dp, s);
        struct ui_canvas in = { c->s, ui_rect_intersect(c->clip, r) };
        if (!ui_rect_empty(in.clip))
            ui_icon_draw(&in, b->icon, (int32_t)((int64_t)r.x + half_down((int64_t)r.w - p)),
                         (int32_t)((int64_t)r.y + half_down((int64_t)r.h - p)), p, fg);
    } else if (b->label) {
        ui_label_draw(c, r, style->bold ? f->bold : f->regular, b->label, fg, UI_ALIGN_CENTRE);
    }
    if (focused) {
        int32_t g = ui_px(2, s), w = ui_px(2, s);
        struct rect ring = ui_rect_inflate(r, g + w);
#ifdef UI_TRACE
        /* 1.3 stage 5: the focus ring is a state mark (ui_trace.h); 1.5
         * stage 16b: recorded only inside the clip. */
        int64_t rx = (int64_t)ring.x + ring.w / 2, ry = ring.y;
        if (widget_in_clip(c, rx, ry))
            UI_TRACE_PAIR(UI_TRACE_STATE, ui_col(UI_C_ACCENT), surface_get(c->s, (uint32_t)rx, (uint32_t)ry));
#endif
        ui_frame_round(c, ring, radius + g + w, w, style->corners, ui_col(UI_C_ACCENT));
    }
    return true;
}
