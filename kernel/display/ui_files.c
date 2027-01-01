/*
 * The Files window's picture and hit testing (1.5 stage 12); see
 * ui_files.h.
 */
#include "kernel/display/ui_files.h"
#include "kernel/display/ui_about.h"
#include "kernel/display/ui_font_aa.h"
#include "kernel/display/ui_fx.h"
#include "kernel/display/ui_icon.h"
#include "kernel/display/ui_metrics.h"
#include "kernel/display/ui_rect.h"
#include "kernel/display/ui_theme.h"
#include "kernel/display/ui_trace.h"

#define FILES_TEXT_MAX 320          /* a status or panel text as drawn, its NUL included */

const char *const ui_files_place_names[UI_FILES_PLACES] = {
    "Home", "Desktop", "Documents", "Downloads", "Pictures", "Music", "Videos", "Trash", "This PC",
};

const int ui_files_place_icons[UI_FILES_PLACES] = {
    UI_ICON_PLACE_HOME, UI_ICON_PLACE_DESKTOP, UI_ICON_PLACE_DOCUMENTS, UI_ICON_PLACE_DOWNLOADS,
    UI_ICON_PLACE_PICTURES, UI_ICON_PLACE_MUSIC, UI_ICON_PLACE_VIDEOS, UI_ICON_PLACE_TRASH, UI_ICON_PLACE_THISPC,
};

/* 1.6a R3 (the owner's decision: one flat tint per icon kind everywhere):
 * a place's icon in the sidebar, selected or not; This PC keeps `text`,
 * its body's colour in the list and grid. */
static const enum ui_colour_token files_place_tint[UI_FILES_PLACES] = {
    UI_C_ICON_TINT_HOME, UI_C_ICON_TINT_FOLDER, UI_C_ICON_TINT_FOLDER, UI_C_ICON_TINT_FOLDER,
    UI_C_ICON_TINT_FOLDER, UI_C_ICON_TINT_FOLDER, UI_C_ICON_TINT_FOLDER, UI_C_ICON_TINT_TRASH, UI_C_TEXT,
};

const char *const ui_files_button_labels[UF_BUTTONS] = {
    [UF_NONE] = "", [UF_BACK] = "Back", [UF_FORWARD] = "Forward", [UF_UP] = "Up", [UF_LIST] = "List",
    [UF_GRID] = "Grid", [UF_NEWFOLDER] = "New Folder", [UF_NEWFILE] = "New File", [UF_OPEN] = "Open",
    [UF_RENAME] = "Rename", [UF_HIDDEN] = "Show hidden files", [UF_CLOSE] = "Close",
    /* 1.5 stage 13 (the squares' names are their tooltips' first words) */
    [UF_CUT] = "Cut", [UF_COPY] = "Copy", [UF_PASTE] = "Paste", [UF_TRASH] = "Move to Trash",
    [UF_RESTORE] = "Restore", [UF_RESTORE_ALL] = "Restore all", [UF_EMPTY] = "Empty Trash",
    [UF_TDELETE] = "Delete permanently", [UF_ASK_CANCEL] = "Cancel", [UF_ASK_OK] = "Ask OK",
    [UF_VIEW] = "View", [UF_MORE] = "More",                 /* 1.6a R3 */
};

const int ui_files_button_icons[UF_BUTTONS] = {
    [UF_NONE] = UI_ICON_NONE, [UF_BACK] = UI_ICON_BACK, [UF_FORWARD] = UI_ICON_FORWARD, [UF_UP] = UI_ICON_UP,
    [UF_LIST] = UI_ICON_LIST, [UF_GRID] = UI_ICON_GRID, [UF_NEWFOLDER] = UI_ICON_NEW_FOLDER,
    [UF_NEWFILE] = UI_ICON_NEW_FILE, [UF_OPEN] = UI_ICON_OPEN, [UF_RENAME] = UI_ICON_RENAME,
    [UF_HIDDEN] = UI_ICON_NONE, [UF_CLOSE] = UI_ICON_NONE, [UF_CUT] = UI_ICON_CUT, [UF_COPY] = UI_ICON_COPY,
    [UF_PASTE] = UI_ICON_PASTE, [UF_TRASH] = UI_ICON_PLACE_TRASH, [UF_RESTORE] = UI_ICON_RESTORE,
    [UF_RESTORE_ALL] = UI_ICON_RESTORE, [UF_EMPTY] = UI_ICON_PLACE_TRASH, [UF_TDELETE] = UI_ICON_PLACE_TRASH,
    [UF_ASK_CANCEL] = UI_ICON_NONE, [UF_ASK_OK] = UI_ICON_NONE,
    [UF_VIEW] = UI_ICON_GRID, [UF_MORE] = UI_ICON_MORE,     /* 1.6a R3 (View: the other view's icon) */
};

const char *const ui_files_panel_labels[4] = { "Name", "Size", "Type", "Modified" };
/* 1.5 stage 15c: a This PC card's info panel. */
const char *const ui_files_card_panel_labels[6] = { "Name", "Type", "Mounted at", "Used", "Free", "Total" };

const char *const ui_files_tip_texts[UF_BUTTONS] = {
    [UF_NONE] = "", [UF_BACK] = "Back (Alt+Left)", [UF_FORWARD] = "Forward (Alt+Right)", [UF_UP] = "Up (Alt+Up)",
    [UF_LIST] = "", [UF_GRID] = "", [UF_NEWFOLDER] = "New Folder", [UF_NEWFILE] = "", [UF_OPEN] = "Open (Enter)",
    [UF_RENAME] = "Rename (F2)", [UF_HIDDEN] = "", [UF_CLOSE] = "", [UF_CUT] = "Cut (Ctrl+X)",
    [UF_COPY] = "Copy (Ctrl+C)", [UF_PASTE] = "Paste (Ctrl+V)", [UF_TRASH] = "Move to Trash (Delete)",
    [UF_RESTORE] = "Restore", [UF_RESTORE_ALL] = "Restore all", [UF_EMPTY] = "Empty Trash",
    [UF_TDELETE] = "Delete permanently (Delete)", [UF_ASK_CANCEL] = "", [UF_ASK_OK] = "",
    /* 1.6a R3: the header's other squares (and New Folder; View's text follows the view: files_tip_text) */
    [UF_VIEW] = "Grid view", [UF_MORE] = "More",
};

bool ui_files_square(enum ui_files_part p)
{
    /* 1.6a R3: every header button (Rename moved to the "..." menu) */
    return (p >= UF_BACK && p <= UF_UP) || p == UF_NEWFOLDER || p == UF_OPEN || (p >= UF_CUT && p <= UF_TRASH) ||
           (p >= UF_RESTORE && p <= UF_TDELETE) || p == UF_VIEW || p == UF_MORE;
}

/* 1.6a R3: a header button's slot in the view, counted from the right
 * ("..." 0), or -1 when the view's header has no such button. */
static int files_slot(const struct ui_files_view *v, int part)
{
    static const int8_t files_folder_slots[UF_BUTTONS] = {
        [UF_MORE] = 1, [UF_VIEW] = 2, [UF_TRASH] = 3, [UF_PASTE] = 4, [UF_COPY] = 5, [UF_CUT] = 6, [UF_NEWFOLDER] = 7,
    };
    static const int8_t files_trash_slots[UF_BUTTONS] = {
        [UF_MORE] = 1, [UF_VIEW] = 2, [UF_TDELETE] = 3, [UF_EMPTY] = 4, [UF_RESTORE_ALL] = 5, [UF_RESTORE] = 6,
    };
    static const int8_t files_pc_slots[UF_BUTTONS] = { [UF_MORE] = 1, [UF_OPEN] = 2 };
    if (part <= UF_NONE || part >= UF_BUTTONS)
        return -1;
    const int8_t *t = v->thispc ? files_pc_slots : v->trash ? files_trash_slots : files_folder_slots;
    return t[part] - 1;
}

/* The buttons a view shows and hits: Back, Forward and Up, and the
 * header's buttons of the view that did not fold (1.6a R3; the panel's
 * Close and the question's buttons are the content's own). */
static bool files_shown(const struct ui_files_layout *lay, const struct ui_files_view *v, int part)
{
    if (part >= UF_BACK && part <= UF_UP)
        return true;
    return files_slot(v, part) >= 0 && !ui_rect_empty(lay->button[part]);
}

/* 1.6a R3: the grid is the view shown (View shows the other one). */
static bool files_grid_shown(const struct ui_files_view *v)
{
    return v->list ? v->list->view == UI_LIST_GRID : v->chosen[UF_GRID];
}

/* 1.6a R3: a square's tooltip (View's names the view it switches to). */
static const char *files_tip_text(const struct ui_files_view *v, int part)
{
    if (part == UF_VIEW)
        return files_grid_shown(v) ? "List view" : "Grid view";
    return ui_files_tip_texts[part];
}

/* The colour under (x, y) before a mark is drawn there, for the trace
 * (ui_trace.h); nothing outside the surface. */
static void files_trace(const struct ui_canvas *c, int kind, uint32_t rgb, int64_t x, int64_t y)
{
#ifdef UI_TRACE
    if (x >= 0 && y >= 0 && x < c->s->width && y < c->s->height)
        UI_TRACE_PAIR(kind, rgb, surface_get(c->s, (uint32_t)x, (uint32_t)y));
#else
    (void)c;
    (void)kind;
    (void)rgb;
    (void)x;
    (void)y;
#endif
}

enum ui_files_esc ui_files_esc(const struct ui_files_view *v)
{
    if (v->mode == UI_FILES_LIST && v->renaming)
        return UF_ESC_CANCEL_RENAME;
    if (v->mode == UI_FILES_PANEL)
        return UF_ESC_CLOSE_PANEL;
    if (v->mode == UI_FILES_ASK)
        return UF_ESC_CANCEL_ASK;       /* 1.5 stage 13 */
    return UF_ESC_CLOSE_WINDOW;
}

/* Appends text to out (size bytes, k used), as much as fits with the NUL. */
static void files_append(char *out, uint32_t size, uint32_t *k, const char *text)
{
    for (uint32_t i = 0; text && text[i] && *k + 1 < size; i++)
        out[(*k)++] = text[i];
}

void ui_files_count_text(uint32_t n, const char *free_text, const char *mount, char *out, uint32_t size)
{
    char digits[12];
    uint32_t nd = 0, k = 0;
    if (size == 0)
        return;
    do {
        digits[nd++] = (char)('0' + n % 10u);
        n /= 10u;
    } while (n && nd < sizeof(digits));
    bool one = nd == 1 && digits[0] == '1';
    while (nd > 0 && k + 1 < size)
        out[k++] = digits[--nd];
    /* 1.6a R3: "<n> items \xFA <X> free on <mount>" (0xFA: code page 437's
     * middle dot, in both fonts); "<n> items, <X> free" before. */
    files_append(out, size, &k, one ? " item \xFA " : " items \xFA ");
    files_append(out, size, &k, free_text);
    files_append(out, size, &k, " free on ");
    files_append(out, size, &k, mount);
    out[k] = '\0';
}

void ui_files_layout(struct rect r, uint32_t s, const struct font *f, const struct ui_files_view *v,
                     struct ui_files_layout *out)
{
    int32_t E = ui_px(1, s), d4 = ui_px(4, s), d8 = ui_px(8, s), d32 = ui_px(32, s), d48 = ui_px(UI_HEADER_H, s);
    int32_t x0 = r.x + E, x1 = r.x + r.w - E, iw = x1 - x0, hy = r.y + d8;
    for (int i = 0; i < UF_BUTTONS; i++)
        out->button[i] = (struct rect){ 0, 0, 0, 0 };
    out->x0 = x0;
    out->iw = iw;
    out->nfold = 0;
    out->tree_rows = v->tree_open ? (int32_t)(v->tree_n < UI_FILES_CARDS ? v->tree_n : UI_FILES_CARDS) : 0;
    /* 1.6a R3: the header (the rules above). */
    out->head = (struct rect){ x0, r.y, iw, d48 };
    for (int i = 0; i < 3; i++)
        out->button[UF_BACK + i] = (struct rect){ x0 + d8 + i * (d32 + d4), hy, d32, d32 };
    int32_t px0 = out->button[UF_UP].x + d32 + d8;
    int32_t xr = r.x + r.w - 3 * ui_px(UI_WINDOW_BUTTON_W, s) - d8;      /* the buttons' right end */
    int32_t lmin = px0 + ui_px(160, s) + d48, left = xr;
    for (int i = UF_BACK; i < UF_BUTTONS; i++) {
        int k = files_slot(v, i);
        if (k < 0)
            continue;
        int32_t bx = xr - (k + 1) * d32 - k * d4;
        /* "..." and View never fold (at 480 dp a folder shows View and
         * "...": the R3 pre-code report; the path field then under its
         * 160 dp there, 115 dp at the minimum width). */
        if (k == 0 || i == UF_VIEW || bx >= lmin) {
            out->button[i] = (struct rect){ bx, hy, d32, d32 };
            if (bx < left)
                left = bx;
        }
    }
    for (int k = UI_FILES_FOLD_MAX; k >= 1; k--)    /* the folded ones, from the left */
        for (int i = UF_BACK; i < UF_BUTTONS; i++)
            if (files_slot(v, i) == k && ui_rect_empty(out->button[i]) && out->nfold < UI_FILES_FOLD_MAX)
                out->fold[out->nfold++] = i;
    int32_t pw = left - d48 - px0, pmax = ui_px(360, s);
    pw = pw < 0 ? 0 : pw > pmax ? pmax : pw;
    out->path = (struct rect){ px0, hy, pw, d32 };
    out->grip = (struct rect){ px0 + pw, r.y, left > px0 + pw ? left - px0 - pw : 0, d48 };
    int32_t y = r.y + d48 + E;
    bool bar = v->bar != UI_FILES_BAR_NONE;
    out->bar = (struct rect){ x0, y, bar ? iw : 0, bar ? ui_px(28, s) : 0 };
    y += out->bar.h;
    out->status = (struct rect){ x0, r.y + r.h - E - ui_px(28, s), iw, ui_px(28, s) };
    int32_t by = y, bb = out->status.y - E, bh = bb > by ? bb - by : 0;
    out->body = (struct rect){ x0, by, iw, bh };
    int32_t sw = ui_px(190, s);
    out->side = (struct rect){ x0, by, sw < iw ? sw : iw, bh };
    int32_t cx = x0 + sw + E;
    out->content = (struct rect){ cx, by, x1 > cx ? x1 - cx : 0, bh };
    struct rect c = out->content;
    int32_t d28 = ui_px(28, s), msg_y = c.y + ui_px(24, s) + 4 * d28 + d8;
    out->panel_close = (struct rect){ c.x + ui_px(96, s), msg_y + d28 + d8,
                                      ui_text_width(f, ui_files_button_labels[UF_CLOSE]) + 2 * ui_px(12, s), d32 };
    out->button[UF_CLOSE] = out->panel_close;
    /* 1.5 stage 15c: a card's panel: six rows and the bar's row. */
    int32_t card_y = c.y + ui_px(24, s) + 6 * d28 + d8;
    out->panel_close_card = (struct rect){ c.x + ui_px(96, s), card_y + d28 + d8,
                                           ui_text_width(f, ui_files_button_labels[UF_CLOSE]) + 2 * ui_px(12, s), d32 };
    /* 1.5 stage 13: the question panel's buttons. */
    int32_t ay = c.y + ui_px(88, s), ax = c.x + ui_px(24, s);
    out->button[UF_ASK_CANCEL] = (struct rect){ ax, ay, ui_px(96, s), d32 };
    out->button[UF_ASK_OK] = (struct rect){ ax + ui_px(96, s) + d8, ay, ui_px(128, s), d32 };
}

uint32_t ui_files_path_cells(const struct ui_files_layout *lay, uint32_t s, const struct font *f)
{
    int32_t room = lay->path.w - ui_px(32, s) - ui_px(8, s);
    return room > 0 && f->width > 0 ? (uint32_t)room / f->width : 0;
}

/* 1.6a R2: the width of text[0..n) as the path bar shows it (ui_name_shown's
 * bytes) in the font ctx. */
static uint32_t files_pb_measure(void *ctx, const char *text, uint32_t n)
{
    char shown[FILES_NAME_MAX + 1];
    uint32_t k = 0;
    for (; k < n && k < FILES_NAME_MAX; k++)
        shown[k] = text[k] >= 0x20 && text[k] <= 0x7E ? text[k] : '?';
    int32_t w = ui_text_width_n((const struct font *)ctx, shown, k);
    return w > 0 ? (uint32_t)w : 0;
}

void ui_files_pathbar(const struct ui_files_layout *lay, uint32_t s, const struct font *f, enum files_view view,
                      const char *path, uint32_t len, struct files_pathbar *pb)
{
    if (!uifont_face_of(f)) {           /* a bitmap font: cells, as before */
        files_pathbar(view, path, len, ui_files_path_cells(lay, s, f), pb);
        return;
    }
    int32_t room = lay->path.w - ui_px(32, s) - ui_px(8, s);
    files_pathbar_px(view, path, len, room > 0 ? (uint32_t)room : 0, files_pb_measure, (void *)(uintptr_t)f, pb);
}

/* A path bar unit of font f in pixels from the bar's text start: a cell
 * (the font's width) for a bitmap font, a pixel for the interface font. */
static int32_t files_pb_x(const struct font *f, uint32_t units)
{
    return uifont_face_of(f) ? (int32_t)units : (int32_t)units * (int32_t)f->width;
}

/* 1.6a R3: Home to Videos below FAVOURITES; This PC below PLACES, then
 * the tree's rows, then Trash (the rules above). */
struct rect ui_files_place_rect(const struct ui_files_layout *lay, uint32_t s, int32_t k)
{
    struct rect sd = lay->side;
    int32_t d8 = ui_px(8, s), d28 = ui_px(28, s), d32 = ui_px(32, s);
    int32_t x = sd.x + d8, w = sd.w - 2 * d8, y0 = sd.y + d8 + d28;
    w = w > 0 ? w : 0;
    if (k < 7)
        return (struct rect){ x, y0 + k * d32, w, d32 };
    int32_t py = y0 + 7 * d32 + d8 + d28;
    if (k == UI_FILES_PLACES - 1)
        return (struct rect){ x, py, w, d32 };
    return (struct rect){ x, py + d32 + lay->tree_rows * ui_px(24, s), w, d32 };
}

struct rect ui_files_tree_rect(const struct ui_files_layout *lay, uint32_t s, int32_t j)
{
    struct rect pc = ui_files_place_rect(lay, s, UI_FILES_PLACES - 1);
    int32_t h = ui_px(24, s);
    return (struct rect){ pc.x, pc.y + pc.h + j * h, pc.w, h };
}

struct rect ui_files_field_rect(const struct ui_list *l, uint32_t i)
{
    uint32_t s = l->scale;
    struct rect it = ui_list_item_rect(l, i);
    if (l->view == UI_LIST_GRID)
        return (struct rect){ it.x + ui_px(2, s), it.y + ui_px(58, s), it.w - ui_px(4, s), ui_px(26, s) };
    int32_t xs = ui_list_details_cols(l).xs;        /* 1.6a R3: the columns that fit */
    int32_t x = it.x + ui_px(32, s), w = xs - l->r.x - ui_px(36, s);
    return (struct rect){ x, it.y, w > 0 ? w : 0, it.h };
}

/* The badge's text as drawn: shown ('?' for other bytes), cut to d(160). */
static void files_badge_text(const char *text, uint32_t s, const struct font *f, char *cut, uint32_t size)
{
    char shown[FILES_NAME_MAX + 1];
    ui_name_shown(text ? text : "", shown, sizeof(shown));
    ui_text_fit(f, shown, ui_px(160, s), cut, size);
}

struct rect ui_files_badge_rect(int32_t x, int32_t y, uint32_t s, const struct font *f, const char *text)
{
    char cut[FILES_NAME_MAX + 1];
    files_badge_text(text, s, f, cut, sizeof(cut));
    return (struct rect){ x + ui_px(16, s), y + ui_px(20, s), ui_px(40, s) + ui_text_width(f, cut), ui_px(28, s) };
}

void ui_files_badge_draw(const struct ui_canvas *c, struct rect r, uint32_t s, const struct font *f, int icon,
                         const char *text)
{
    char cut[FILES_NAME_MAX + 1];
    int32_t d4 = ui_px(4, s), ip = ui_px(16, s);
    if (ui_rect_empty(r))
        return;
    files_badge_text(text, s, f, cut, sizeof(cut));
    ui_fill_round(c, r, d4, UI_CORNERS_ALL, ui_col(UI_C_SURFACE));
    ui_frame_round(c, r, d4, ui_px(1, s), UI_CORNERS_ALL, ui_col(UI_C_BORDER_PANEL));
    if (icon != UI_ICON_NONE)
        ui_icon_draw(c, icon, r.x + ui_px(8, s), r.y + (r.h - ip) / 2, ip, ui_col(UI_C_TEXT));
    ui_text(c, f, r.x + ui_px(32, s), r.y + (r.h - (int32_t)f->height) / 2, cut, ui_col(UI_C_TEXT));
}

struct rect ui_files_card_rect(const struct ui_files_layout *lay, uint32_t s, int32_t k)
{
    struct rect c = lay->content;
    int32_t w = c.w - ui_px(32, s), mw = ui_px(480, s);
    return (struct rect){ c.x + ui_px(16, s), c.y + ui_px(16, s) + k * (ui_px(64, s) + ui_px(8, s)),
                          w < mw ? (w > 0 ? w : 0) : mw, ui_px(64, s) };
}

enum ui_files_part ui_files_hit(const struct ui_files_layout *lay, const struct ui_files_view *v, uint32_t s,
                                const struct font *f, int32_t x, int32_t y, int32_t *index)
{
    *index = -1;
    if (v->mode == UI_FILES_NOMEM)
        return UF_NONE;
    for (int i = UF_BACK; i < UF_BUTTONS; i++)            /* 1.5 stage 13: the view's own buttons */
        if (files_shown(lay, v, i) && ui_rect_contains(lay->button[i], x, y))
            return (enum ui_files_part)i;
    if (ui_rect_contains(lay->path, x, y)) {
        int32_t tx = lay->path.x + ui_px(32, s);
        if (v->pb && x >= tx && f->width > 0) {
            /* 1.6a R2: in pixels (ui_files_pathbar's units; for a bitmap
             * font the cells of before). */
            int64_t rel = (int64_t)x - tx;
            for (uint32_t k = 0; k < v->pb->n && k < FILES_PB_MAX; k++) {
                const struct files_pb_part *q = &v->pb->part[k];
                int64_t px = files_pb_x(f, q->x);
                if (rel >= px && rel < px + files_pb_measure((void *)(uintptr_t)f, q->text, q->len)) {
                    *index = (int32_t)k;
                    return UF_PATH;
                }
            }
        }
        return UF_NONE;
    }
    if (ui_rect_contains(lay->side, x, y)) {
        /* 1.5 stage 15c: This PC's chevron, then the places and the tree's rows. */
        struct rect pc = ui_files_place_rect(lay, s, UI_FILES_PLACES - 1);
        int32_t d36 = ui_px(36, s);
        if (ui_rect_contains((struct rect){ pc.x + pc.w - d36, pc.y, d36, pc.h }, x, y)) {
            *index = UI_FILES_PLACES - 1;
            return UF_TREE;
        }
        for (int32_t k = 0; k < UI_FILES_PLACES; k++)
            if (ui_rect_contains(ui_files_place_rect(lay, s, k), x, y)) {
                *index = k;
                return UF_PLACE;
            }
        for (int32_t j = 0; v->tree_open && j < (int32_t)v->tree_n && j < UI_FILES_CARDS; j++)
            if (ui_rect_contains(ui_files_tree_rect(lay, s, j), x, y)) {
                *index = UI_FILES_PLACES + j;
                return UF_PLACE;
            }
        return UF_NONE;
    }
    if (ui_rect_contains(lay->content, x, y)) {
        if (v->mode == UI_FILES_PANEL)
            return ui_rect_contains(v->panel_card ? lay->panel_close_card : lay->panel_close, x, y) ? UF_CLOSE
                                                                                                 : UF_PANEL;
        if (v->mode == UI_FILES_ASK) {      /* 1.5 stage 13: the question panel */
            if (!v->ask_ok_only && ui_rect_contains(lay->button[UF_ASK_CANCEL], x, y))  /* 1.6 stage 3 */
                return UF_ASK_CANCEL;
            return ui_rect_contains(lay->button[UF_ASK_OK], x, y) ? UF_ASK_OK : UF_PANEL;
        }
        if (v->thispc)                      /* 1.5 stage 14b: This PC's cards */
            for (int32_t k = 0; k < (int32_t)v->ncards && k < UI_FILES_CARDS; k++)
                if (ui_rect_contains(ui_files_card_rect(lay, s, k), x, y)) {
                    *index = k;
                    break;
                }
        return UF_CONTENT;
    }
    if (ui_rect_contains(lay->bar, x, y))
        return UF_BAR;
    if (ui_rect_contains(lay->status, x, y))
        return UF_STATUS;
    return UF_NONE;
}

/* The panels' Close (the rules in ui_files.h): a rounded rectangle of
 * radius d(4) filled `surface` with a d(1) `border` edge (`surface.hover`
 * on hover, `accent.pressed` while pressed), its label centred. */
static void files_close_button(const struct ui_canvas *c, const struct ui_files_view *v, struct rect b, uint32_t s,
                               const struct font *f)
{
    bool on = v->enabled[UF_CLOSE];
    bool pressed = on && v->pressed == UF_CLOSE, hover = on && !pressed && v->hover == UF_CLOSE;
    int32_t R = ui_px(4, s);
    int64_t mx = (int64_t)b.x + b.w / 2, my = (int64_t)b.y + b.h / 2;
    if (pressed) {
        files_trace(c, UI_TRACE_STATE, ui_col(UI_C_ACCENT_PRESSED), mx, my);
        ui_fill_round(c, b, R, UI_CORNERS_ALL, ui_col(UI_C_ACCENT_PRESSED));
    } else if (hover) {
        files_trace(c, UI_TRACE_CARRIED_POINTER, ui_col(UI_C_SURFACE_HOVER), mx, my);
        ui_fill_round(c, b, R, UI_CORNERS_ALL, ui_col(UI_C_SURFACE_HOVER));
    } else {
        ui_fill_round(c, b, R, UI_CORNERS_ALL, ui_col(UI_C_SURFACE));
    }
    ui_frame_round(c, b, R, ui_px(1, s), UI_CORNERS_ALL, ui_col(UI_C_BORDER));
    const char *label = ui_files_button_labels[UF_CLOSE];
    ui_text(c, f, b.x + (b.w - ui_text_width(f, label)) / 2, b.y + (b.h - (int32_t)f->height) / 2, label,
            on ? ui_col(UI_C_TEXT) : ui_col(UI_C_TEXT_MUTED));
}

/* 1.6a R3: a header button (the rules in ui_files.h). */
static void files_head_button(const struct ui_canvas *c, const struct ui_files_view *v, struct rect b, int part,
                              uint32_t s)
{
    if (part <= UF_NONE || part >= UF_BUTTONS)
        return;
    bool on = v->enabled[part];
    bool pressed = on && v->pressed == (enum ui_files_part)part;
    bool hover = on && !pressed && v->hover == (enum ui_files_part)part;
    int32_t R = ui_px(UI_RADIUS_BUTTON, s), ip = ui_px(16, s);
    int64_t mx = (int64_t)b.x + b.w / 2, my = (int64_t)b.y + b.h / 2;
    if (pressed) {
        files_trace(c, UI_TRACE_STATE, ui_col(UI_C_ACCENT_PRESSED), mx, my);
        ui_fill_round(c, b, R, UI_CORNERS_ALL, ui_col(UI_C_ACCENT_PRESSED));
    } else if (hover) {
        files_trace(c, UI_TRACE_CARRIED_POINTER, ui_col(UI_C_SURFACE_HOVER), mx, my);
        ui_fill_round(c, b, R, UI_CORNERS_ALL, ui_col(UI_C_SURFACE_HOVER));
    }
    int icon = ui_files_button_icons[part];
    if (part == UF_VIEW)
        icon = files_grid_shown(v) ? UI_ICON_LIST : UI_ICON_GRID;
    ui_icon_draw(c, icon, b.x + (b.w - ip) / 2, b.y + (b.h - ip) / 2, ip,
                 on ? ui_col(UI_C_TEXT) : ui_col(UI_C_DISABLED));
}

/* Text cut with "..." to room pixels (bytes outside printable ASCII as '?'). */
static void files_text(const struct ui_canvas *c, const struct font *f, int32_t x, int32_t y, int32_t room,
                       const char *text, uint32_t rgb)
{
    char shown[FILES_TEXT_MAX], cut[FILES_TEXT_MAX];
    if (!text)
        return;
    ui_name_shown(text, shown, sizeof(shown));
    ui_text_fit(f, shown, room < 0 ? 0 : room, cut, sizeof(cut));
    ui_text(c, f, x, y, cut, rgb);
}

/* 1.6a R3: the status line as files_text draws it, but code page 437's
 * 0xFA kept: the separator of ui_files_count_text ("7 items \xFA ..."),
 * the About footer's dot; every other byte outside printable ASCII as '?'
 * (a status naming a file). */
static void files_status_text(const struct ui_canvas *c, const struct font *f, int32_t x, int32_t y, int32_t room,
                              const char *text, uint32_t rgb)
{
    char shown[FILES_TEXT_MAX], cut[FILES_TEXT_MAX];
    if (!text)
        return;
    uint32_t k = 0;
    for (; text[k] && k + 1 < sizeof(shown); k++) {
        unsigned char b = (unsigned char)text[k];
        shown[k] = (char)((b >= 0x20 && b <= 0x7E) || b == 0xFA ? b : '?');
    }
    shown[k] = 0;
    ui_text_fit(f, shown, room < 0 ? 0 : room, cut, sizeof(cut));
    ui_text(c, f, x, y, cut, rgb);
}

static void files_path(const struct ui_canvas *c, const struct ui_files_layout *lay,
                       const struct files_pathbar *pb, uint32_t s, const struct font *f, int icon)
{
    struct rect p = lay->path;
    if (ui_rect_empty(p))
        return;
    int32_t R = ui_px(UI_RADIUS_BUTTON, s);             /* 1.6a R3: the path field */
    ui_fill_round(c, p, R, UI_CORNERS_ALL, ui_col(UI_C_SURFACE_SIDE));
    ui_frame_round(c, p, R, ui_px(1, s), UI_CORNERS_ALL,
                   ui_mix(ui_col(UI_C_SURFACE_SIDE), ui_theme_cur.edge, ui_mixv(UI_X_PATH_EDGE)));  /* 1.6a S4b */
    struct ui_canvas in = { c->s, ui_rect_intersect(c->clip, p) };
    int32_t ip = ui_px(16, s);
    /* 1.5 stage 13: the Trash view shows the trash place's icon; 1.5 stage
     * 14b: the This PC view its colour icon. */
    /* 1.6a R3: in its kind's flat tint (This PC's is a colour icon) */
    ui_icon_draw(&in, icon, p.x + ui_px(8, s), p.y + (p.h - ip) / 2, ip,
                 ui_col(icon == UI_ICON_PLACE_TRASH ? UI_C_ICON_TINT_TRASH : UI_C_ICON_TINT_HOME));
    if (!pb)
        return;
    /* 1.6a R2: the parts' x in pixels (ui_files_pathbar's units; for a
     * bitmap font cells x its width, as before). */
    int32_t tx = p.x + ui_px(32, s), ty = p.y + (p.h - (int32_t)f->height) / 2;
    int32_t sep = ui_text_width(f, " > "), after = ui_text_width(f, "...") + sep;
    if (pb->clipped)
        ui_text(&in, f, tx, ty, "...", ui_col(UI_C_TEXT_MUTED));
    char part[FILES_NAME_MAX + 1], shown[FILES_NAME_MAX + 1];
    for (uint32_t k = 0; k < pb->n && k < FILES_PB_MAX; k++) {
        const struct files_pb_part *q = &pb->part[k];
        int32_t px = files_pb_x(f, q->x);
        if (k > 0 || (pb->clipped && px >= after))
            ui_text(&in, f, tx + px - sep, ty, " > ", ui_col(UI_C_TEXT_MUTED));
        uint32_t n = q->len < FILES_NAME_MAX ? q->len : FILES_NAME_MAX;
        for (uint32_t i = 0; i < n; i++)
            part[i] = q->text[i];
        part[n] = '\0';
        ui_name_shown(part, shown, sizeof(shown));
        ui_text(&in, f, tx + px, ty, shown, ui_col(UI_C_TEXT));
    }
}

/* 1.6a R3: the sidebar (the rules in ui_files.h). */
static void files_side(const struct ui_canvas *c, const struct ui_files_layout *lay, const struct ui_files_view *v,
                       uint32_t s, const struct ui_fonts *fs)
{
    struct rect sd = lay->side;
    if (ui_rect_empty(sd))
        return;
    const struct font *f = fs->regular, *hf = ui_fonts_heading(fs);
    ui_fill(c, sd, ui_col(UI_C_SURFACE_SIDE));
    struct ui_canvas in = { c->s, ui_rect_intersect(c->clip, sd) };
    int32_t ip = ui_px(16, s), d8 = ui_px(8, s), d28 = ui_px(28, s), R = ui_px(UI_RADIUS_ROW, s);
    int32_t fh = (int32_t)f->height, hh = (int32_t)hf->height;
    int32_t hy = sd.y + d8, py = sd.y + d8 + d28 + 7 * ui_px(32, s) + d8;
    ui_text(&in, hf, sd.x + ui_px(16, s), hy + (d28 - hh) / 2, "FAVOURITES", ui_col(UI_C_TEXT_MUTED2));
    ui_text(&in, hf, sd.x + ui_px(16, s), py + (d28 - hh) / 2, "PLACES", ui_col(UI_C_TEXT_MUTED2));
    for (int32_t k = 0; k < UI_FILES_PLACES; k++) {
        struct rect it = ui_files_place_rect(lay, s, k);
        if (it.y >= (int64_t)sd.y + sd.h)
            continue;                       /* Trash (below the tree) may be out, This PC not */
        bool sel = v->place == k;
        int64_t mx = (int64_t)it.x + it.w / 2, my = (int64_t)it.y + it.h / 2;
        if (sel) {
            files_trace(&in, UI_TRACE_CARRIED_BAR, ui_col(UI_C_ROW_SEL), mx, my);
            ui_fill_round(&in, it, R, UI_CORNERS_ALL, ui_col(UI_C_ROW_SEL));
            struct rect bar = { it.x, it.y + d8, ui_px(2, s), it.h - 2 * d8 };
            files_trace(&in, UI_TRACE_STATE, ui_col(UI_C_ACCENT), (int64_t)bar.x, (int64_t)bar.y + bar.h / 2);
            ui_fill(&in, bar, ui_col(UI_C_ACCENT));
        }
        if (v->drop_on && v->drop_place == k) {     /* 1.5 stage 14b: the drop target */
            files_trace(&in, UI_TRACE_CARRIED_POINTER, ui_col(UI_C_SURFACE_HOVER), mx, my);
            ui_fill_round(&in, it, R, UI_CORNERS_ALL, ui_col(UI_C_SURFACE_HOVER));
            files_trace(&in, UI_TRACE_STATE, ui_col(UI_C_ACCENT), mx, it.y);
            ui_frame_round(&in, it, R, ui_px(1, s), UI_CORNERS_ALL, ui_col(UI_C_ACCENT));
        }
        uint32_t ic = ui_col(files_place_tint[k]);
        uint32_t tc = sel ? ui_col(UI_C_TEXT_SELECTED) : ui_col(UI_C_TEXT);
        ui_icon_draw(&in, ui_files_place_icons[k], it.x + d8, it.y + (it.h - ip) / 2, ip, ic);
        ui_text(&in, f, it.x + ui_px(32, s), it.y + (it.h - fh) / 2, ui_files_place_names[k], tc);
        if (k == UI_FILES_PLACES - 1)       /* 1.5 stage 15c: This PC's chevron */
            ui_icon_draw(&in, v->tree_open ? UI_ICON_CHEVRON_DOWN : UI_ICON_CHEVRON, it.x + it.w - d28,
                         it.y + (it.h - ip) / 2, ip, ui_col(UI_C_TEXT_MUTED));
    }
    /* 1.5 stage 15c: the This PC tree's rows (unfolded). */
    for (int32_t j = 0; j < lay->tree_rows; j++) {
        struct rect it = ui_files_tree_rect(lay, s, j);
        if (it.y >= (int64_t)sd.y + sd.h)
            break;
        int32_t d24 = ui_px(24, s), d48 = ui_px(48, s);
        ui_icon_draw(&in, v->tree_icon[j], it.x + d24, it.y + (it.h - ip) / 2, ip, ui_col(UI_C_TEXT));
        files_text(&in, f, it.x + d48, it.y + (it.h - fh) / 2, it.w - d48 - d8, v->tree_name[j], ui_col(UI_C_TEXT));
    }
}

/* 1.5 stage 15c: a card's bar at `bar` (the cards' and a card's panel's): its track, its used part. */
static void files_card_bar(const struct ui_canvas *c, struct rect bar, uint32_t s, const struct ui_files_card *cd)
{
    ui_fill_round(c, bar, ui_px(4, s), UI_CORNERS_ALL, ui_col(UI_C_BORDER));
    int32_t used = files_bar_fill(cd->used, cd->total, bar.w);
    if (used > 0) {
        uint32_t uc = cd->ro ? ui_col(UI_C_TEXT_MUTED) : ui_col(UI_C_ACCENT);
        files_trace(c, UI_TRACE_STATE, uc, bar.x, (int64_t)bar.y + bar.h / 2);
        ui_fill_round(c, (struct rect){ bar.x, bar.y, used, bar.h }, ui_px(4, s), UI_CORNERS_ALL, uc);
    }
}

/* 1.5 stage 14b: the This PC view's cards (the rules in ui_files.h). */
static void files_cards(const struct ui_canvas *c, const struct ui_files_layout *lay, const struct ui_files_view *v,
                        uint32_t s, const struct font *f)
{
    struct rect cr = lay->content;
    struct ui_canvas in = { c->s, ui_rect_intersect(c->clip, cr) };
    if (ui_rect_empty(in.clip))
        return;
    ui_fill(&in, cr, ui_col(UI_C_SURFACE_WINDOW));
    int32_t fh = (int32_t)f->height, d8 = ui_px(8, s), x68 = ui_px(68, s), bw = ui_px(200, s);
    for (int32_t k = 0; k < (int32_t)v->ncards && k < UI_FILES_CARDS && v->cards; k++) {
        const struct ui_files_card *cd = &v->cards[k];
        struct rect r = ui_files_card_rect(lay, s, k);
        bool sel = v->card_sel == k, hover = !sel && v->card_hover == k;
        uint32_t fill = sel ? ui_col(UI_C_SURFACE_ACTIVE) : hover ? ui_col(UI_C_SURFACE_HOVER) : ui_col(UI_C_SURFACE);
        int64_t mx = (int64_t)r.x + r.w / 2, my = (int64_t)r.y + r.h / 2;
        if (sel || hover)
            files_trace(&in, sel ? UI_TRACE_CARRIED_BAR : UI_TRACE_CARRIED_POINTER, fill, mx, my);
        ui_fill_round(&in, r, ui_px(6, s), UI_CORNERS_ALL, fill);
        if (sel)
            files_trace(&in, UI_TRACE_STATE, ui_col(UI_C_ACCENT), mx, r.y);
        ui_frame_round(&in, r, ui_px(6, s), ui_px(1, s), UI_CORNERS_ALL, sel ? ui_col(UI_C_ACCENT) : ui_col(UI_C_BORDER));
        ui_icon_draw(&in, cd->icon, r.x + d8, r.y + d8, ui_px(48, s), ui_col(UI_C_TEXT));
        int32_t room = r.w - ui_px(76, s);
        if (!cd->bar) {
            files_text(&in, f, r.x + x68, r.y + (r.h - fh) / 2, room, cd->name, ui_col(UI_C_TEXT));
            continue;
        }
        files_text(&in, f, r.x + x68, r.y + d8, room, cd->name, ui_col(UI_C_TEXT));
        files_card_bar(&in, (struct rect){ r.x + x68, r.y + ui_px(30, s), bw, d8 }, s, cd);
        /* text.muted on surface.hover is below the text rule (3.87:1): on hover in text */
        files_text(&in, f, r.x + x68, r.y + ui_px(44, s), room, cd->figures, hover ? ui_col(UI_C_TEXT) : ui_col(UI_C_TEXT_MUTED));
    }
}

static void files_panel(const struct ui_canvas *c, const struct ui_files_layout *lay, const struct ui_files_view *v,
                        uint32_t s, const struct font *f)
{
    struct rect cr = lay->content;
    struct ui_canvas in = { c->s, ui_rect_intersect(c->clip, cr) };
    if (ui_rect_empty(in.clip))
        return;
    int32_t d24 = ui_px(24, s), d28 = ui_px(28, s), fh = (int32_t)f->height;
    if (v->panel_icon != UI_ICON_NONE)
        ui_icon_draw(&in, v->panel_icon, cr.x + d24, cr.y + d24, ui_px(48, s), ui_col(UI_C_TEXT));
    int32_t lx = cr.x + ui_px(96, s), vx = cr.x + ui_px(192, s), room = cr.x + cr.w - ui_px(16, s) - vx;
    if (v->panel_card) {                    /* 1.5 stage 15c: a This PC card's panel */
        for (int k = 0; k < 6; k++) {
            int32_t ty = cr.y + d24 + k * d28 + (d28 - fh) / 2;
            ui_text(&in, f, lx, ty, ui_files_card_panel_labels[k], ui_col(UI_C_TEXT_MUTED));
            files_text(&in, f, vx, ty, room, v->panel_card_values[k], ui_col(UI_C_TEXT));
        }
        const struct ui_files_card *cd = v->panel_cardp;
        if (cd && cd->bar)
            files_card_bar(&in, (struct rect){ lx, cr.y + d24 + 6 * d28 + ui_px(8, s) + ui_px(10, s), ui_px(200, s),
                                              ui_px(8, s) }, s, cd);
        files_close_button(&in, v, lay->panel_close_card, s, f);
        return;
    }
    for (int k = 0; k < 4; k++) {
        int32_t ty = cr.y + d24 + k * d28 + (d28 - fh) / 2;
        ui_text(&in, f, lx, ty, ui_files_panel_labels[k], ui_col(UI_C_TEXT_MUTED));
        files_text(&in, f, vx, ty, room, v->panel_values[k], ui_col(UI_C_TEXT));
    }
    int32_t my = cr.y + d24 + 4 * d28 + ui_px(8, s);
    if (!v->panel_has_app)                  /* 1.5 stage 13: Properties of a folder or a text file */
        ui_text(&in, f, lx, my + (d28 - fh) / 2, UI_FILES_NOAPP_TEXT, ui_col(UI_C_TEXT));
    files_close_button(&in, v, lay->panel_close, s, f);
}

/* 1.5 stage 13: the question panel (the rules in ui_files.h). */
static void files_ask(const struct ui_canvas *c, const struct ui_files_layout *lay, const struct ui_files_view *v,
                      uint32_t s, const struct ui_fonts *fs)
{
    struct rect cr = lay->content;
    struct ui_canvas in = { c->s, ui_rect_intersect(c->clip, cr) };
    if (ui_rect_empty(in.clip))
        return;
    const struct font *f = fs->regular;
    int32_t room = cr.w - ui_px(48, s);
    files_text(&in, f, cr.x + ui_px(24, s), cr.y + ui_px(24, s), room, v->ask_line1, ui_col(UI_C_TEXT));
    files_text(&in, f, cr.x + ui_px(24, s), cr.y + ui_px(44, s), room, v->ask_line2, ui_col(UI_C_TEXT));
    if (v->ask_line3 && v->ask_line3[0])    /* 1.6 stage 3: a message's third line */
        files_text(&in, f, cr.x + ui_px(24, s), cr.y + ui_px(64, s), room, v->ask_line3, ui_col(UI_C_TEXT));
    struct ui_button cancel = { lay->button[UF_ASK_CANCEL], "Cancel", UI_ICON_NONE, 0 };
    struct ui_button ok = { lay->button[UF_ASK_OK], v->ask_label ? v->ask_label : "", UI_ICON_NONE, 0 };
    if (!v->ask_ok_only)                    /* 1.6 stage 3: a message has OK alone */
        ui_button_draw(&in, &cancel, &ui_style_cancel, v->ask_state[0], v->ask_ring && v->ask_focus == 0, s, fs);
    ui_button_draw(&in, &ok, &ui_style_restart, v->ask_state[1], v->ask_ring && v->ask_focus == 1, s, fs);
}

void ui_files_draw(const struct ui_canvas *c, struct rect r, uint32_t s, const struct ui_fonts *f,
                   const struct ui_files_view *v)
{
    const struct font *fr = f->regular;
    int32_t E = ui_px(1, s), fh = (int32_t)fr->height;
    /* 1.6a R3: no title bar; the header is the client's own */
    struct rect inner = { r.x + E, r.y + E, r.w - 2 * E, r.h - 2 * E };
    struct ui_canvas cv = { c->s, ui_rect_intersect(c->clip, inner) };
    if (ui_rect_empty(cv.clip))
        return;
    if (v->mode == UI_FILES_NOMEM) {
        ui_text(&cv, fr, inner.x + ui_px(24, s), r.y + ui_px(UI_HEADER_H, s) + ui_px(24, s), UI_FILES_NOMEM_TEXT,
                ui_col(UI_C_TEXT));
        return;
    }
    struct ui_files_layout lay;
    ui_files_layout(r, s, fr, v, &lay);
    if (!ui_rect_empty(lay.bar)) {
        struct ui_canvas bc = { c->s, ui_rect_intersect(cv.clip, lay.bar) };
        ui_fill(&bc, lay.bar, ui_col(UI_C_SURFACE));
        ui_text(&bc, fr, lay.bar.x + ui_px(12, s), lay.bar.y + (lay.bar.h - fh) / 2,
                v->bar == UI_FILES_BAR_LIVE ? UI_FILES_LIVE_TEXT : UI_FILES_RO_TEXT, ui_col(UI_C_TEXT));
        ui_fill(&bc, (struct rect){ lay.bar.x, lay.bar.y + lay.bar.h - E, lay.bar.w, E }, ui_col(UI_C_BORDER));
    }
    files_path(&cv, &lay, v->pb, s, fr,
               v->thispc ? UI_ICON_THISPC : v->trash ? UI_ICON_PLACE_TRASH : UI_ICON_PLACE_HOME);
    for (int i = UF_BACK; i < UF_BUTTONS; i++)            /* 1.6a R3: the header's buttons */
        if (files_shown(&lay, v, i))
            files_head_button(&cv, v, lay.button[i], i, s);
    ui_fill(&cv, (struct rect){ lay.x0, lay.head.y + lay.head.h, lay.iw, E }, ui_col(UI_C_BORDER));
    ui_fill(&cv, (struct rect){ lay.side.x + lay.side.w, lay.body.y, E, lay.body.h }, ui_col(UI_C_BORDER));
    ui_fill(&cv, (struct rect){ lay.x0, lay.status.y - E, lay.iw, E }, ui_col(UI_C_BORDER));
    files_side(&cv, &lay, v, s, f);
    if (v->mode == UI_FILES_PANEL) {
        files_panel(&cv, &lay, v, s, fr);
    } else if (v->mode == UI_FILES_ASK) {
        files_ask(&cv, &lay, v, s, f);
    } else if (v->thispc) {                 /* 1.5 stage 14b */
        files_cards(&cv, &lay, v, s, fr);
    } else if (v->list) {
        struct ui_canvas lc = { c->s, ui_rect_intersect(cv.clip, lay.content) };
        if (!ui_rect_empty(lc.clip)) {
            ui_list_draw(&lc, v->list, f);
            if (v->renaming && v->field && v->list->cursor < v->list->n) {
                struct ui_canvas fc = { c->s, ui_rect_intersect(lc.clip, ui_list_body(v->list)) };
                if (!ui_rect_empty(fc.clip))
                    ui_textfield_draw(&fc, v->field, ui_files_field_rect(v->list, v->list->cursor), s, f, true);
            }
            if (v->band_on) {               /* 1.5 stage 14b: box selection's band */
                struct ui_canvas bc = { c->s, ui_rect_intersect(lc.clip, ui_list_body(v->list)) };
                if (!ui_rect_empty(bc.clip)) {
                    files_trace(&bc, UI_TRACE_STATE, ui_col(UI_C_ACCENT), v->band.x, (int64_t)v->band.y + v->band.h / 2);
                    ui_frame_round(&bc, v->band, 0, E, UI_CORNERS_ALL, ui_col(UI_C_ACCENT));
                }
            }
        }
    }
    struct ui_canvas sc = { c->s, ui_rect_intersect(cv.clip, lay.status) };
    files_status_text(&sc, fr, lay.status.x + ui_px(12, s), lay.status.y + (lay.status.h - fh) / 2,
                      lay.status.w - ui_px(24, s), v->status,
                      v->status_error ? ui_col(UI_C_DANGER_TEXT) : ui_col(UI_C_TEXT_MUTED2));
    if (ui_files_square(v->tip) && files_shown(&lay, v, v->tip)) {   /* 1.5 stage 13: every square */
        struct rect b = lay.button[v->tip];
        const char *name = files_tip_text(v, v->tip);
        struct rect box = { b.x, b.y + b.h + ui_px(4, s), ui_text_width(fr, name) + 2 * ui_px(8, s), ui_px(24, s) };
        int32_t bx1 = lay.x0 + lay.iw;      /* 1.6a R3: kept inside the window */
        if (box.x + box.w > bx1)
            box.x = bx1 - box.w;
        if (box.x < lay.x0)
            box.x = lay.x0;
        int32_t TR = ui_px(UI_RADIUS_SEGMENT, s);
        ui_fill_round(&cv, box, TR, UI_CORNERS_ALL, ui_col(UI_C_SURFACE));
        ui_frame_round(&cv, box, TR, E, UI_CORNERS_ALL, ui_col(UI_C_BORDER_PANEL));
        ui_text(&cv, fr, box.x + ui_px(8, s), box.y + (box.h - fh) / 2, name, ui_col(UI_C_TEXT));
    }
}
