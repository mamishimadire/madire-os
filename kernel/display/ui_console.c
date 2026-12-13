/*
 * The Console window's client (1.3 stage 4b); see ui_console.h.
 */
#include "kernel/display/ui_console.h"
#include "kernel/display/fbcon_core.h"
#include "kernel/display/ui_rect.h"
#include "kernel/display/ui_window.h"

struct rect ui_console_client(struct rect r, uint32_t s, const struct font *f)
{
    return (struct rect){ r.x + ui_window_edge(s), r.y + ui_window_title_h(s),
                          UI_CONSOLE_COLS * (int32_t)f->width, UI_CONSOLE_ROWS * (int32_t)f->height };
}

void ui_console_size(uint32_t s, const struct font *f, int32_t *w, int32_t *h)
{
    ui_window_size_for_client(s, UI_CONSOLE_COLS * (int32_t)f->width, UI_CONSOLE_ROWS * (int32_t)f->height, w, h);
}

void ui_console_cell(const struct ui_canvas *c, struct rect r, uint32_t s, const struct font *f, uint32_t row,
                     uint32_t col, uint8_t ch, uint32_t fg, uint32_t bg, bool cursor)
{
    if (row >= UI_CONSOLE_ROWS || col >= UI_CONSOLE_COLS)
        return;
    struct rect g = ui_console_client(r, s, f);
    struct rect cell = { g.x + (int32_t)(col * f->width), g.y + (int32_t)(row * f->height), (int32_t)f->width,
                         (int32_t)f->height };
    struct rect k = ui_rect_intersect(c->clip, cell);
    if (ui_rect_empty(k))
        return;
    int32_t e = ui_window_edge(s);
    struct rect in = ui_rect_inflate(r, -e);
    int32_t rin = ui_window_radius(s) - e;
    /* Row by row only where the inner shape's bottom corners can cut. */
    if ((int64_t)k.y + k.h <= (int64_t)in.y + in.h - rin) {
        fbcon_draw_cell_at(c->s, f, cell.x, cell.y, ch, fg, bg, cursor, k);
        return;
    }
    for (int64_t y = k.y; y < (int64_t)k.y + k.h; y++) {
        int64_t x0, x1;
        if (!ui_round_span(in, rin, UI_CORNERS_ALL, y, &x0, &x1))
            continue;
        if (x0 < k.x)
            x0 = k.x;
        if (x1 > (int64_t)k.x + k.w)
            x1 = (int64_t)k.x + k.w;
        if (x1 > x0)
            fbcon_draw_cell_at(c->s, f, cell.x, cell.y, ch, fg, bg, cursor,
                               (struct rect){ (int32_t)x0, (int32_t)y, (int32_t)(x1 - x0), 1 });
    }
}

void ui_console_paint(const struct ui_canvas *c, struct rect r, uint32_t s, const struct font *f,
                      const struct ui_console_grid *g)
{
    struct rect k = ui_rect_intersect(c->clip, ui_console_client(r, s, f));
    if (ui_rect_empty(k))
        return;
    struct rect cl = ui_console_client(r, s, f);
    uint32_t c0 = (uint32_t)(k.x - cl.x) / f->width, c1 = (uint32_t)(k.x + k.w - 1 - cl.x) / f->width;
    uint32_t r0 = (uint32_t)(k.y - cl.y) / f->height, r1 = (uint32_t)(k.y + k.h - 1 - cl.y) / f->height;
    for (uint32_t row = r0; row <= r1; row++)
        for (uint32_t col = c0; col <= c1; col++) {
            uint16_t e = g->cells[row * UI_CONSOLE_COLS + col];
            uint8_t attr = (uint8_t)(e >> 8);
            ui_console_cell(c, r, s, f, row, col, (uint8_t)(e & 0xFF), fbcon_rgb6(g->palette[attr & 0x0F]),
                            fbcon_rgb6(g->palette[attr >> 4]),
                            g->cursor && g->cursor_row == row && g->cursor_col == col);
        }
}

/* 1.5 stage 15d: the selected cells [a, b) in reversed colours (see
 * ui_console.h). */
void ui_console_paint_sel(const struct ui_canvas *c, struct rect r, uint32_t s, const struct font *f,
                          const struct ui_console_grid *g, uint32_t a, uint32_t b)
{
    struct rect k = ui_rect_intersect(c->clip, ui_console_client(r, s, f));
    if (ui_rect_empty(k) || a >= b)
        return;
    if (b > UI_CONSOLE_COLS * UI_CONSOLE_ROWS)
        b = UI_CONSOLE_COLS * UI_CONSOLE_ROWS;
    for (uint32_t i = a; i < b; i++) {
        uint16_t e = g->cells[i];
        uint8_t attr = (uint8_t)(e >> 8);
        ui_console_cell(c, r, s, f, i / UI_CONSOLE_COLS, i % UI_CONSOLE_COLS, (uint8_t)(e & 0xFF),
                        fbcon_rgb6(g->palette[attr >> 4]), fbcon_rgb6(g->palette[attr & 0x0F]), false);
    }
}

uint32_t ui_console_boundary(struct rect r, uint32_t s, const struct font *f, int32_t x, int32_t y)
{
    struct rect cl = ui_console_client(r, s, f);
    int64_t row = f->height ? ((int64_t)y - cl.y) / (int64_t)f->height : 0;
    int64_t col = f->width ? ((int64_t)x - cl.x + (int64_t)f->width / 2) / (int64_t)f->width : 0;
    if (y < cl.y)
        row = 0;
    if (row < 0)
        row = 0;
    if (row >= UI_CONSOLE_ROWS)
        return UI_CONSOLE_COLS * UI_CONSOLE_ROWS;
    if (col < 0)
        col = 0;
    if (col > UI_CONSOLE_COLS)
        col = UI_CONSOLE_COLS;
    return (uint32_t)row * UI_CONSOLE_COLS + (uint32_t)col;
}

uint32_t ui_console_text(const struct ui_console_grid *g, uint32_t a, uint32_t b, char *out, uint32_t max)
{
    uint32_t k = 0, line = 0;
    if (b > UI_CONSOLE_COLS * UI_CONSOLE_ROWS)
        b = UI_CONSOLE_COLS * UI_CONSOLE_ROWS;
    for (uint32_t i = a; i < b && k < max; i++) {
        if (i > a && i % UI_CONSOLE_COLS == 0) {
            while (k > line && out[k - 1] == ' ')
                k--;                        /* a row's trailing spaces left out */
            out[k++] = '\n';
            line = k;
            if (k >= max)
                break;
        }
        uint8_t ch = (uint8_t)(g->cells[i] & 0xFF);
        out[k++] = ch == 0 ? ' ' : ch >= 0x20 && ch <= 0x7E ? (char)ch : '?';
    }
    while (k > line && out[k - 1] == ' ')
        k--;
    return k;
}
