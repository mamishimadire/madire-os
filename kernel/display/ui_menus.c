/*
 * The desktop's menus and the power dialog (1.3 stage 5; 1.5 stage 6); see
 * ui_menus.h.
 */
#include "kernel/display/ui_menus.h"

static void menus_dlg_states(struct ui_menus *m);
static void menus_update_m(struct ui_menus *m);
static uint8_t menus_taskbar_greyed(const struct ui_menus *m);     /* 1.5 stage 15c */

void ui_menus_init(struct ui_menus *m, struct ui_wm *wm, struct ui_window *about, struct ui_window *console,
                   struct rect m_cell, const struct ui_fonts *f)
{
    m->wm = wm;
    m->about = about;
    m->console = console;
    m->m_cell = m_cell;
    m->fonts.regular = f->regular;
    m->fonts.bold = f->bold;
    m->menu_open = false;
    ui_menu_init(&m->menu, UI_MENU_M, wm->scale, (struct rect){ 0, 0, 0, 0 });
    m->dlg_open = false;
    ui_dialog_init(&m->dlg, wm->scale, f, wm->width, wm->bar_y, false);
    m->x = wm->x;
    m->y = wm->y;
    m->left = false;
    m->press = UI_MPRESS_NONE;
    m->m_state = UI_M_NORMAL;
    m->done = UI_MENU_NONE;
    m->restart = false;
    m->shutdown = false;
    m->desk_greyed = 0;                 /* 1.5 stage 15b */
    m->menu_win = 0;                    /* 1.5 stage 15c */
    m->clock = (struct rect){ 0, 0, 0, 0 };
    m->panel_tiles = 0;                 /* 1.5 stage 15e */
    m->done_tile = -1;
    m->menu_tile = -1;
    m->panel_under = false;
    ui_menu_init(&m->panel, UI_MENU_M, wm->scale, (struct rect){ 0, 0, 0, 0 });
    m->tile_key = 0;                    /* 1.5 stage 15f */
    m->undo_acts = 0;                   /* 1.6 stage 3 */
    m->menu_pin = -1;
    m->done_pin = -1;
    m->done_win = 0;
    m->mpanel_size = UI_MPANEL_MEDIUM;  /* 1.6a R4-3 */
    m->query = 0;
    m->query_cap = 0;
    m->grid_open = false;               /* 1.6a R4-3: the App grid */
    ui_appgrid_init(&m->grid, wm->scale, wm->width, wm->height, wm->bar_y, UI_MENU_APPS, 0);
    m->grid_press = -1;
    m->grid_query = 0;
    m->grid_query_cap = 0;
    m->apps_cell = (struct rect){ 0, 0, 0, 0 };
    m->apps_state = UI_M_NORMAL;
    m->sub_open = false;                /* 1.6a D2 */
    m->rest = 0;
    m->rest_row = -1;
    m->rest_at = 0;
    m->child_bits = 0;
    ui_menu_init(&m->parent, UI_MENU_DESKTOP, wm->scale, (struct rect){ 0, 0, 0, 0 });
    m->n_ev = 0;
    m->lost_ev = 0;
}

void ui_menus_set_grid_search(struct ui_menus *m, char *query, uint32_t cap)
{
    m->grid_query = query && cap > 1 ? query : 0;
    m->grid_query_cap = m->grid_query ? cap : 0;
    if (m->grid_query)
        m->grid_query[0] = '\0';
}

void ui_menus_set_search(struct ui_menus *m, char *query, uint32_t cap)
{
    m->query = query && cap > 1 ? query : 0;
    m->query_cap = m->query ? cap : 0;
    if (m->query)
        m->query[0] = '\0';
}

void ui_menus_clear_events(struct ui_menus *m)
{
    m->n_ev = 0;
}

enum ui_menu_action ui_menus_take_done(struct ui_menus *m)
{
    enum ui_menu_action a = m->done;
    m->done = UI_MENU_NONE;
    return a;
}

int ui_menus_take_tile(struct ui_menus *m)
{
    int t = m->done_tile;
    m->done_tile = -1;
    return t;
}

int ui_menus_take_pin(struct ui_menus *m)
{
    int p = m->done_pin;
    m->done_pin = -1;
    return p;
}

struct ui_window *ui_menus_take_win(struct ui_menus *m)
{
    struct ui_window *w = m->done_win;
    m->done_win = 0;
    return w;
}

/* 1.5 stage 15f: the Pin to taskbar row `row` of a menu about key: greyed
 * (no key, or not pinned with the taskbar full) or shown as Unpin. */
static void menus_tpin_bits(const struct ui_menus *m, const char *key, int row, uint16_t *greyed, uint16_t *alt)
{
    if (row < 0 || row >= 16)
        return;
    int p = key ? ui_wm_pin_of(m->wm, key) : -1;
    if (p >= 0) {
        *alt = (uint16_t)(*alt | (1u << row));
        if (ui_wm_pin_src(m->wm, p) == -1)      /* 1.6a R4-2c: a fixed tile is never unpinned */
            *greyed = (uint16_t)(*greyed | (1u << row));
    } else if (!key || m->wm->npins - m->wm->nfixed >= UI_TASK_PINS_MAX) {
        *greyed = (uint16_t)(*greyed | (1u << row));
    }
}

/* A new event, filled from the menu as it is now (0 if the list is full). */
static struct ui_menus_event *menus_event(struct ui_menus *m, enum ui_menus_ev_kind kind)
{
    if (m->n_ev >= UI_MENUS_EVENTS) {
        m->lost_ev++;
        return 0;
    }
    struct ui_menus_event *e = &m->ev[m->n_ev++];
    e->kind = kind;
    e->menu = m->menu.kind;
    e->row = m->menu.sel;
    e->ring = m->menu.ring;
    e->why = UI_WHY_MOUSE;
    e->state = 0;
    e->r = m->menu.r;
    e->greyed = m->menu.greyed;
    e->ticked = m->menu.ticked;
    e->alt = m->menu.alt;               /* 1.5 stage 15e */
    e->tiles = m->menu.tiles;
    e->pages = 0;                       /* 1.5 stage 15e: set for UI_MEV_MENU_PAGE */
    e->undo_act = m->menu.undo_act;     /* 1.6 stage 3 */
    e->redo_act = m->menu.redo_act;
    return e;
}

static void menus_damage(struct ui_menus *m, struct rect r)
{
    if (m->wm->damage)
        ui_damage_add(m->wm->damage, r);
}

static bool menus_over_m(const struct ui_menus *m)
{
    return ui_rect_contains(m->m_cell, m->x, m->y);
}

/* 1.6a R4-3: the App grid (the rules in ui_menus.h). */
static bool menus_over_apps(const struct ui_menus *m)
{
    return ui_rect_contains(m->apps_cell, m->x, m->y);
}

static struct rect menus_screen(const struct ui_menus *m)
{
    return (struct rect){ 0, 0, m->wm->width, m->wm->height };
}

/* A new App grid event, filled from the grid as it is now (0 if the list is full). */
static struct ui_menus_event *menus_grid_event(struct ui_menus *m, enum ui_menus_ev_kind kind)
{
    struct ui_menus_event *e = menus_event(m, kind);
    if (e) {
        e->row = m->grid.sel;
        e->ring = m->grid.by_key;
        e->r = menus_screen(m);
        e->tiles = (uint8_t)m->grid.n;
    }
    return e;
}

static void menus_grid_select(struct ui_menus *m, int k, bool by_key)
{
    if (m->grid.sel == k && m->grid.by_key == by_key)
        return;
    m->grid.sel = k;
    m->grid.by_key = by_key;
    menus_damage(m, menus_screen(m));
    menus_grid_event(m, UI_MEV_GRID_SELECT);
}

/* The grid's search field takes (on) or leaves the keyboard focus; on it
 * nothing is selected (UI_MEV_GRID_FIELD). */
static void menus_grid_field(struct ui_menus *m, bool on)
{
    if (on && !m->grid.query)
        return;                         /* search off: no field */
    if (m->grid.field == on)
        return;
    m->grid.field = on;
    menus_damage(m, menus_screen(m));
    if (on) {
        menus_grid_select(m, -1, false);
        menus_grid_event(m, UI_MEV_GRID_FIELD);
    }
}

static void menus_grid_page_to(struct ui_menus *m, int page)
{
    if (!ui_appgrid_turn(&m->grid, page))
        return;
    menus_damage(m, menus_screen(m));
    struct ui_menus_event *e = menus_grid_event(m, UI_MEV_GRID_PAGE);
    if (e) {
        e->state = m->grid.page;
        e->pages = (uint8_t)ui_appgrid_pages(&m->grid);
    }
    int sel = m->grid.sel;              /* a keyboard's selection to the page's first item; a pointer's dropped */
    if (sel >= 0 && ui_appgrid_page_of(&m->grid, sel) != (int)m->grid.page) {
        int first = -1;
        for (int k = 0; k < m->grid.n && first < 0; k++)
            if (ui_appgrid_page_of(&m->grid, k) == (int)m->grid.page)
                first = k;
        menus_grid_select(m, m->grid.by_key ? first : -1, m->grid.by_key);
    }
}

/* The grid's query cleared (clear), ch added, or '\b' its last character
 * removed: the matches recomputed (UI_MEV_GRID_SEARCH); the first match
 * selected as by the keyboard, or nothing when none ("typing wins", the
 * owner's rule on R4-3's review). */
static void menus_grid_query(struct ui_menus *m, bool clear, char ch)
{
    char *q = m->grid_query;
    if (!q)
        return;
    uint32_t n = 0;
    while (q[n] && n + 1 < m->grid_query_cap)
        n++;
    if (clear)
        n = 0;
    else if (ch == '\b')
        n = n ? n - 1 : 0;
    else if (n + 1 < m->grid_query_cap)
        q[n++] = ch;
    q[n] = '\0';
    ui_appgrid_search(&m->grid, q);
    menus_damage(m, menus_screen(m));
    int first = ui_appgrid_searching(&m->grid) ? ui_appgrid_first(&m->grid) : -1;
    if (first < 0)
        menus_grid_select(m, -1, false);
    struct ui_menus_event *e = menus_grid_event(m, UI_MEV_GRID_SEARCH);
    if (e)
        e->state = ui_appgrid_searching(&m->grid) ? ui_appgrid_shown(&m->grid) : -1;
    if (first >= 0)
        menus_grid_select(m, first, true);
}

void ui_menus_open_grid(struct ui_menus *m, bool by_key)
{
    if (m->grid_open || m->menu_open || m->dlg_open)
        return;
    if (m->grid_query)
        m->grid_query[0] = '\0';
    ui_appgrid_init(&m->grid, m->wm->scale, m->wm->width, m->wm->height, m->wm->bar_y, UI_MENU_APPS, m->grid_query);
    if (by_key) {
        m->grid.sel = ui_appgrid_first(&m->grid);
        m->grid.by_key = true;
    }
    m->grid_open = true;
    m->grid_press = -1;
    menus_damage(m, menus_screen(m));
    struct ui_menus_event *e = menus_grid_event(m, UI_MEV_GRID_OPEN);
    if (e)
        e->why = by_key ? UI_WHY_KEY : UI_WHY_MOUSE;
}

static void menus_wm_follows(struct ui_menus *m);

static void menus_grid_close(struct ui_menus *m, enum ui_menus_why why)
{
    if (!m->grid_open)
        return;
    m->grid_open = false;
    m->grid_press = -1;
    menus_damage(m, menus_screen(m));
    struct ui_menus_event *e = menus_grid_event(m, UI_MEV_GRID_CLOSE);
    if (e)
        e->why = why;
    menus_wm_follows(m);
}

static void menus_app(struct ui_menus *m, int tile);

/* Item k chosen: the grid closes, its app opens. */
static void menus_grid_choose(struct ui_menus *m, int k)
{
    struct ui_menus_event *e = menus_grid_event(m, UI_MEV_GRID_CHOSEN);
    if (e)
        e->row = k;
    menus_grid_close(m, UI_WHY_CHOSEN);
    if (k >= 0 && k < UI_MENU_APPS)
        menus_app(m, k);
}

/* 1.6 stage 3: the desktop menu or the Files space menu (k) with its Undo
 * and Redo rows on top while the caller's lists have them: the kind to
 * open, the greyed and ticked rows moved below them, the rows' actions in
 * undo and redo (0 for none). Any other kind is returned as it is. */
static enum ui_menu_kind menus_undo_kind(const struct ui_menus *m, enum ui_menu_kind k, uint16_t *greyed,
                                         uint16_t *ticked, uint8_t *undo, uint8_t *redo)
{
    *undo = *redo = 0;
    if ((k != UI_MENU_DESKTOP && k != UI_MENU_FILES_SPACE) || !m->undo_acts)
        return k;
    m->undo_acts(undo, redo);
    int extra = 0;
    enum ui_menu_kind u = ui_menu_undo_kind(k, *undo != 0, *redo != 0, &extra);
    *greyed = ui_menu_shift_rows(*greyed, extra);
    *ticked = ui_menu_shift_rows(*ticked, extra);
    return u;
}

/* 1.6a D2: a menu just opened: no child open, no wait; its parent rows
 * whose child has no live row greyed. */
static void menus_opened(struct ui_menus *m)
{
    m->sub_open = false;
    m->rest = 0;
    m->rest_row = -1;
    if (m->menu.kind == UI_MENU_M || !m->child_bits)
        return;
    for (int i = 0; i < ui_menu_count(&m->menu) && i < 16; i++) {
        enum ui_menu_kind k = ui_menu_child(ui_menu_row_action(&m->menu, i));
        if (k == UI_MENU_KINDS)
            continue;
        uint16_t ticked = 0, all = (uint16_t)((1u << ui_menu_rows(k)) - 1u);
        if ((m->child_bits(k, &ticked) & all) == all)
            m->menu.greyed = (uint16_t)(m->menu.greyed | (1u << i));
    }
}

static void menus_open(struct ui_menus *m, enum ui_menu_kind k, bool by_key)
{
    uint8_t undo = 0, redo = 0;
    uint16_t greyed = m->desk_greyed, ticked = 0;
    if (k == UI_MENU_DESKTOP)
        k = menus_undo_kind(m, k, &greyed, &ticked, &undo, &redo);     /* 1.6 stage 3 */
    uint32_t s = m->wm->scale;
    /* 1.5 stage 15e: the M panel with the caller's tiles (its pins checked first). */
    uint32_t tiles = k == UI_MENU_M && m->panel_tiles ? m->panel_tiles() : UI_MENU_APPS;
    if (tiles < UI_MENU_APPS)
        tiles = UI_MENU_APPS;
    if (tiles > UI_MENU_TILES_MAX)
        tiles = UI_MENU_TILES_MAX;
    struct rect r = k == UI_MENU_M ? ui_menu_place_panel(s, m->wm->width, m->wm->bar_y, m->mpanel_size)
                                   : ui_menu_place_kind(k, s, m->wm->width, m->wm->bar_y, m->x, m->y);
    ui_menu_init(&m->menu, k, s, r);
    m->menu.tiles = (uint8_t)tiles;
    if (k == UI_MENU_M) {               /* 1.6a R4-3: its size, its search (empty at each opening) */
        m->menu.psize = m->mpanel_size;
        if (m->query)
            m->query[0] = '\0';
        ui_menu_panel_search(&m->menu, m->query);
    }
    if (k != UI_MENU_M) {
        m->menu.greyed = greyed;        /* 1.5 stage 15b: the caller's greyed rows (1.6 stage 3: moved) */
        m->menu.undo_act = undo;
        m->menu.redo_act = redo;
    }
    menus_opened(m);                    /* 1.6a D2 */
    if (by_key) {
        m->menu.sel = 0;
        m->menu.ring = true;
    }
    m->menu_open = true;
    menus_damage(m, r);
    struct ui_menus_event *e = menus_event(m, UI_MEV_MENU_OPEN);
    if (e)
        e->why = by_key ? UI_WHY_KEY : UI_WHY_MOUSE;
}

/* After a menu or the dialog closed: the window manager follows the pointer again. */
static void menus_wm_follows(struct ui_menus *m)
{
    ui_wm_pointer(m->wm, m->x, m->y, false, false);
}

/* 1.5 stage 15e: menu src into dst, field by field (no struct copy the
 * compiler could turn into a library call). */
static void menus_copy_menu(struct ui_menu *dst, const struct ui_menu *src)
{
    dst->kind = src->kind;
    dst->scale = src->scale;
    dst->r = src->r;
    dst->sel = src->sel;
    dst->ring = src->ring;
    dst->greyed = src->greyed;
    dst->ticked = src->ticked;
    dst->alt = src->alt;
    dst->tiles = src->tiles;
    dst->page = src->page;
    dst->undo_act = src->undo_act;      /* 1.6 stage 3 */
    dst->redo_act = src->redo_act;
    dst->psize = src->psize;            /* 1.6a R4-3 */
    dst->pstyle = src->pstyle;
    dst->query = src->query;
    dst->match = src->match;
    dst->field = src->field;
}

/* 1.6a D2: the open child closed: its parent is `menu` again, as it was. */
static void menus_sub_drop(struct ui_menus *m, enum ui_menus_why why)
{
    menus_damage(m, m->menu.r);
    struct ui_menus_event *e = menus_event(m, UI_MEV_MENU_CLOSE);
    if (e)
        e->why = why;
    m->sub_open = false;
    m->rest = 0;
    menus_copy_menu(&m->menu, &m->parent);
    menus_damage(m, m->menu.r);
}

/* 1.6a D2: the child closed alone, its parent shown with row `row`
 * selected (ring: by the keyboard). */
static void menus_sub_back(struct ui_menus *m, enum ui_menus_why why, int row, bool ring)
{
    menus_sub_drop(m, why);
    m->menu.sel = row;
    m->menu.ring = ring;
    struct ui_menus_event *e = menus_event(m, UI_MEV_MENU_OPEN);
    if (e)
        e->why = UI_WHY_CHILD;
}

/* 1.6a D2: the child of row `row` of the open menu opens beside it; false
 * (nothing changes) if the row has none or is greyed, or a child is open. */
static bool menus_open_child(struct ui_menus *m, int row, bool by_key, enum ui_menus_why why)
{
    if (!m->menu_open || m->sub_open || m->menu.kind == UI_MENU_M || !ui_menu_row_live(&m->menu, row))
        return false;
    enum ui_menu_kind k = ui_menu_child(ui_menu_row_action(&m->menu, row));
    if (k == UI_MENU_KINDS)
        return false;
    uint32_t s = m->wm->scale;
    struct rect r = ui_menu_place_child(k, s, m->wm->width, m->wm->bar_y, m->menu.r, ui_menu_row_rect(&m->menu, row));
    menus_damage(m, m->menu.r);
    menus_copy_menu(&m->parent, &m->menu);
    m->parent.sel = row;
    m->parent.ring = false;
    ui_menu_init(&m->menu, k, s, r);
    if (m->child_bits)
        m->menu.greyed = m->child_bits(k, &m->menu.ticked);
    if (by_key) {
        m->menu.sel = ui_menu_next(&m->menu, 1);
        m->menu.ring = true;
    }
    m->sub_open = true;
    m->rest = 0;
    m->rest_row = (int16_t)row;         /* the pointer must leave the row before it opens again by resting */
    menus_damage(m, r);
    struct ui_menus_event *e = menus_event(m, UI_MEV_MENU_OPEN);
    if (e)
        e->why = why;
    return true;
}

/* The open menu closed; 1.5 stage 15e: a tile's menu over the panel
 * closes alone with `back` (the panel shown again, an "opened" event with
 * UI_WHY_TILE_MENU), else the panel closes with it. */
static void menus_close_to(struct ui_menus *m, enum ui_menus_why why, bool back)
{
    if (!m->menu_open)
        return;
    if (m->sub_open)
        menus_sub_drop(m, why);         /* 1.6a D2: the child, then its parent */
    m->rest = 0;
    m->menu_open = false;
    menus_damage(m, m->menu.r);
    struct ui_menus_event *e = menus_event(m, UI_MEV_MENU_CLOSE);
    if (e)
        e->why = why;
    if (m->panel_under) {
        m->panel_under = false;
        m->menu_tile = -1;
        menus_copy_menu(&m->menu, &m->panel);
        menus_damage(m, m->menu.r);
        if (back) {
            m->menu_open = true;
            e = menus_event(m, UI_MEV_MENU_OPEN);
            if (e)
                e->why = UI_WHY_TILE_MENU;
            return;
        }
        e = menus_event(m, UI_MEV_MENU_CLOSE);
        if (e)
            e->why = why;
    }
    menus_wm_follows(m);
}

static void menus_close(struct ui_menus *m, enum ui_menus_why why)
{
    if (m->menu_open && m->sub_open && why == UI_WHY_ESC) {
        menus_sub_back(m, why, m->parent.sel, true);    /* 1.6a D2: Esc closes the child alone */
        return;
    }
    menus_close_to(m, why, why == UI_WHY_ESC);  /* 1.5 stage 15e: Esc on a tile's menu: back to the panel */
}

static void menus_select(struct ui_menus *m, int row, bool ring)
{
    if (m->menu.sel == row && m->menu.ring == ring)
        return;
    m->menu.sel = row;
    m->menu.ring = ring;
    menus_damage(m, m->menu.r);
    menus_event(m, UI_MEV_MENU_SELECT);
}

static void menus_dlg_open(struct ui_menus *m, bool ring)
{
    ui_dialog_init(&m->dlg, m->wm->scale, &m->fonts, m->wm->width, m->wm->bar_y, ring);
    m->dlg_open = true;
    menus_damage(m, ui_window_extent(&m->dlg.w, m->dlg.w.r, m->wm->scale));     /* 1.6a R3: its shadow */
    struct ui_menus_event *e = menus_event(m, UI_MEV_DLG_OPEN);
    if (e) {
        e->r = m->dlg.w.r;
        e->ring = ring;
    }
    menus_dlg_states(m);
}

static void menus_dlg_close(struct ui_menus *m, enum ui_menus_why why)
{
    m->dlg_open = false;
    menus_damage(m, ui_window_extent(&m->dlg.w, m->dlg.w.r, m->wm->scale));     /* 1.6a R3: its shadow */
    struct ui_menus_event *e = menus_event(m, UI_MEV_DLG_CLOSE);
    if (e)
        e->why = why;
    menus_wm_follows(m);
}

static void menus_restart(struct ui_menus *m)
{
    m->restart = true;
    menus_event(m, UI_MEV_RESTART);
}

static void menus_shutdown(struct ui_menus *m)
{
    m->shutdown = true;
    menus_event(m, UI_MEV_SHUTDOWN);
}

/* The focused button pressed by Enter (1.5 stage 6: three buttons). */
static void menus_dlg_enter(struct ui_menus *m)
{
    if (m->dlg.focus == UI_DLG_CANCEL)
        menus_dlg_close(m, UI_WHY_CANCEL);
    else if (m->dlg.focus == UI_DLG_RESTART)
        menus_restart(m);
    else
        menus_shutdown(m);
}

/* 1.5 stage 15e: an app tile chosen (or its menu's Open): as the M menu's row did. */
static void menus_app(struct ui_menus *m, int tile)
{
    enum ui_menu_action a = ui_menu_action(UI_MENU_M, tile);
    if (a == UI_MENU_ABOUT || a == UI_MENU_CONSOLE) {
        if (ui_wm_open(m->wm, a == UI_MENU_ABOUT ? m->about : m->console))
            m->done = a;
    } else if (a == UI_MENU_FILES || a == UI_MENU_SETTINGS) {  /* 1.6a S4c-2: Settings, for the caller too */
        m->done = a;
    }
}

static void menus_choose(struct ui_menus *m, int row, bool by_key)
{
    enum ui_menu_action a = ui_menu_row_action(&m->menu, row);    /* 1.5 stage 15e: its alternative's too */
    enum ui_menu_kind kind = m->menu.kind;
    if (ui_menu_child(a) != UI_MENU_KINDS) {
        (void)menus_open_child(m, row, by_key, by_key ? UI_WHY_KEYBOARD : UI_WHY_MOUSE);   /* 1.6a D2: the menu stays */
        return;
    }
    int tile = m->menu_tile;            /* 1.5 stage 15e: a tile's menu's tile (the close clears it) */
    struct ui_menus_event *e = menus_event(m, UI_MEV_MENU_CHOSEN);
    if (e)
        e->row = row;
    /* 1.5 stage 15e: Unpin from M panel leaves the panel open; every other row closes both. */
    menus_close_to(m, UI_WHY_CHOSEN, kind == UI_MENU_M_PIN && a == UI_MENU_UNPIN);
    /* 1.5 stage 15c: the window menus' rows act on the menu's window (if
     * it is still open), the taskbar menu's as their shortcuts. */
    struct ui_window *w = m->menu_win;
    int pin = m->menu_pin;              /* 1.5 stage 15f: a Taskbar pin menu's pin */
    m->menu_win = 0;
    m->menu_pin = -1;
    if (kind == UI_MENU_TASK_PIN) {     /* 1.5 stage 15f: Open, Unpin from taskbar */
        if (pin >= 0) {
            m->done = a;
            m->done_pin = (int16_t)pin;
        }
        return;
    }
    if ((a == UI_MENU_TPIN || a == UI_MENU_TUNPIN) && w) {     /* 1.5 stage 15f: a window's button */
        if (w->open) {
            m->done = a;
            m->done_win = w;
        }
        return;
    }
    if (a >= UI_MENU_W_RESTORE && a <= UI_MENU_W_UNMINIMISE) {
        if (!w || !w->open)
            return;
        if (a == UI_MENU_W_MINIMISE)
            ui_wm_minimise(m->wm, w);
        else if (a == UI_MENU_W_MAXIMISE || a == UI_MENU_W_RESTORE) {
            if (w->minimised)
                ui_wm_activate(m->wm, w);   /* a minimised window's Maximise: shown first */
            ui_wm_toggle_maximise(m->wm, w);
        }
        else if (a == UI_MENU_W_UNMINIMISE)
            ui_wm_activate(m->wm, w);
        else
            ui_wm_close_menu(m->wm, w);
        return;
    }
    if (a >= UI_MENU_T_SHOW_DESKTOP && a <= UI_MENU_T_RESTORE_ALL) {
        ui_wm_shortcut(m->wm, a == UI_MENU_T_SHOW_DESKTOP ? UI_SC_SHOW_DESKTOP
                              : a == UI_MENU_T_MIN_ALL    ? UI_SC_MINIMISE_ALL
                                                          : UI_SC_RESTORE_ALL);
        return;
    }
    if (kind == UI_MENU_M && a == UI_MENU_M_ALL) {      /* 1.6a R4-3: All apps opens the App grid */
        ui_menus_open_grid(m, by_key);
        return;
    }
    /* 1.5 stage 15e: the M panel's tiles and the tiles' menus. */
    if (kind == UI_MENU_M && row >= 0 && row < UI_MENU_APPS) {
        menus_app(m, row);
        return;
    }
    if (kind == UI_MENU_M && a == UI_MENU_M_TILE) {
        m->done = a;
        m->done_tile = (int16_t)row;
        return;
    }
    if (kind == UI_MENU_M_APP || kind == UI_MENU_M_PIN) {
        if (tile < 0)
            return;
        if (a == UI_MENU_F_OPEN && tile < UI_MENU_APPS) {
            menus_app(m, tile);
            return;
        }
        m->done = a == UI_MENU_F_OPEN ? UI_MENU_M_TILE : a;
        m->done_tile = (int16_t)tile;
        return;
    }
    if (a == UI_MENU_ABOUT || a == UI_MENU_CONSOLE) {
        if (ui_wm_open(m->wm, a == UI_MENU_ABOUT ? m->about : m->console))
            m->done = a;
    } else if (a == UI_MENU_POWER) {
        menus_dlg_open(m, by_key);
    } else if (a >= UI_MENU_F_OPEN) {
        m->done = a;                    /* 1.5 stage 13: a Files row, for the caller */
    }
}

void ui_menus_open_at(struct ui_menus *m, enum ui_menu_kind k, int32_t x, int32_t y, bool by_key, uint16_t greyed,
                      uint16_t ticked)
{
    ui_menus_open_alt(m, k, x, y, by_key, greyed, ticked, 0);
}

static void menus_open_kind(struct ui_menus *m, enum ui_menu_kind k, int32_t x, int32_t y, bool by_key,
                            uint16_t greyed, uint16_t ticked, uint16_t alt);

void ui_menus_open_alt(struct ui_menus *m, enum ui_menu_kind k, int32_t x, int32_t y, bool by_key, uint16_t greyed,
                       uint16_t ticked, uint16_t alt)
{
    /* 1.5 stage 15b: also the desktop menu (by the keyboard on the desktop). */
    if (m->menu_open || m->dlg_open || (k < UI_MENU_FILES_ITEM && k != UI_MENU_DESKTOP) || k >= UI_MENU_KINDS)
        return;
    menus_open_kind(m, k, x, y, by_key, greyed, ticked, alt);
}

/* Menu k opened at (x, y) (1.5 stage 15e: also over the M panel, for a tile's menu). */
static void menus_open_kind(struct ui_menus *m, enum ui_menu_kind k, int32_t x, int32_t y, bool by_key,
                            uint16_t greyed, uint16_t ticked, uint16_t alt)
{
    m->menu_win = 0;                    /* 1.5 stage 15c: ui_menus_window_menu sets it after */
    m->menu_pin = -1;                   /* 1.5 stage 15f: ui_menus_task_menu sets it after */
    uint8_t undo = 0, redo = 0;
    k = menus_undo_kind(m, k, &greyed, &ticked, &undo, &redo);     /* 1.6 stage 3: Undo and Redo on top */
    uint32_t s = m->wm->scale;
    struct rect r = ui_menu_place_kind(k, s, m->wm->width, m->wm->bar_y, x, y);
    ui_menu_init(&m->menu, k, s, r);
    m->menu.undo_act = undo;
    m->menu.redo_act = redo;
    m->menu.greyed = greyed;
    m->menu.ticked = ticked;
    m->menu.alt = alt;                  /* 1.5 stage 15e */
    menus_opened(m);                    /* 1.6a D2 */
    if (by_key) {
        m->menu.sel = ui_menu_next(&m->menu, 1);
        m->menu.ring = true;
    }
    m->menu_open = true;
    menus_damage(m, r);
    struct ui_menus_event *e = menus_event(m, UI_MEV_MENU_OPEN);
    if (e)
        e->why = by_key ? UI_WHY_KEYBOARD : UI_WHY_MOUSE;
    menus_update_m(m);
}

/* A button's (or the close button's) state: pressed while the press on it
 * is held and the pointer is over it, hover while over it with no press
 * held, else normal. */
static enum ui_button_state menus_part_state(const struct ui_menus *m, enum ui_menus_press p,
                                             enum ui_dialog_part part, enum ui_dialog_part at)
{
    bool over = at == part;
    if (m->left && m->press == p)
        return over ? UI_BUTTON_PRESSED : UI_BUTTON_NORMAL;
    return over && !m->left ? UI_BUTTON_HOVER : UI_BUTTON_NORMAL;
}

/* 1.5 stage 6: the dialog's parts in their order for the events: the three
 * buttons (enum ui_dialog_button), then the close button (row 3). */
static const enum ui_menus_press menus_dlg_press[4] = { UI_MPRESS_CANCEL, UI_MPRESS_RESTART, UI_MPRESS_SHUTDOWN,
                                                        UI_MPRESS_CLOSE };
static const enum ui_dialog_part menus_dlg_part[4] = { UI_DLG_PART_CANCEL, UI_DLG_PART_RESTART, UI_DLG_PART_SHUTDOWN,
                                                       UI_DLG_PART_CLOSE };

static void menus_dlg_states(struct ui_menus *m)
{
    enum ui_dialog_part at = ui_dialog_hit(&m->dlg, m->x, m->y);
    for (int i = 0; i < 4; i++) {
        enum ui_button_state st = menus_part_state(m, menus_dlg_press[i], menus_dlg_part[i], at);
        enum ui_button_state *now = i < UI_DLG_BUTTONS ? &m->dlg.btn[i] : &m->dlg.w.close;
        if (st == *now)
            continue;
        *now = st;
        menus_damage(m, m->dlg.w.r);
        struct ui_menus_event *e = menus_event(m, UI_MEV_DLG_STATE);
        if (e) {
            e->row = i;
            e->state = st;
        }
    }
}

static void menus_update_m(struct ui_menus *m)
{
    bool over = menus_over_m(m);
    enum ui_m_state st = UI_M_NORMAL;
    if (m->menu_open && (m->menu.kind == UI_MENU_M || m->panel_under))     /* 1.5 stage 15e */
        st = UI_M_OPEN;
    else if (m->left && m->press == UI_MPRESS_M)
        st = over ? UI_M_PRESSED : UI_M_NORMAL;
    else if (over && !m->left && !m->wm->left && !m->menu_open && !m->dlg_open)
        st = UI_M_HOVER;
    /* 1.6a R4-3: the App grid button's state (the rules in ui_menus.h) */
    bool aover = menus_over_apps(m);
    enum ui_m_state ast = UI_M_NORMAL;
    if (m->grid_open)
        ast = UI_M_OPEN;
    else if (m->left && m->press == UI_MPRESS_APPS)
        ast = aover ? UI_M_PRESSED : UI_M_NORMAL;
    else if (aover && !m->left && !m->wm->left && !m->menu_open && !m->dlg_open)
        ast = UI_M_HOVER;
    if (ast != m->apps_state) {
        m->apps_state = ast;
        menus_damage(m, m->apps_cell);
        struct ui_menus_event *e = menus_event(m, UI_MEV_APPS_STATE);
        if (e)
            e->state = ast;
    }
    if (st == m->m_state)
        return;
    m->m_state = st;
    menus_damage(m, m->m_cell);
    struct ui_menus_event *e = menus_event(m, UI_MEV_M_STATE);
    if (e)
        e->state = st;
}

/* The left button released after a press the menus kept. */
static void menus_release(struct ui_menus *m)
{
    enum ui_menus_press p = m->press;
    m->left = false;
    m->press = UI_MPRESS_NONE;
    if (p == UI_MPRESS_M && menus_over_m(m)) {
        if (m->menu_open && m->menu.kind == UI_MENU_M)
            menus_close(m, UI_WHY_M_BUTTON);
        else if (!m->menu_open)
            menus_open(m, UI_MENU_M, false);
    } else if (p == UI_MPRESS_APPS && menus_over_apps(m)) {     /* 1.6a R4-3: the App grid button */
        if (m->grid_open)
            menus_grid_close(m, UI_WHY_APPS_BUTTON);
        else
            ui_menus_open_grid(m, false);
    } else if (p == UI_MPRESS_MENU && m->menu_open) {
        int row = ui_menu_row_at(&m->menu, m->x, m->y);
        if (row >= 0 && ui_menu_row_live(&m->menu, row))    /* 1.5 stage 13: never a greyed row */
            menus_choose(m, row, false);
    }
}

static void menus_dlg_pointer(struct ui_menus *m, bool down, bool up)
{
    enum ui_dialog_part at = ui_dialog_hit(&m->dlg, m->x, m->y);
    if (down && !m->left) {
        m->left = true;
        m->press = UI_MPRESS_OUTSIDE;
        for (int i = 0; i < 4; i++)
            if (at == menus_dlg_part[i])
                m->press = menus_dlg_press[i];
    }
    if (up && m->left) {
        enum ui_menus_press p = m->press;
        m->left = false;
        m->press = UI_MPRESS_NONE;
        if (p == UI_MPRESS_CANCEL && at == UI_DLG_PART_CANCEL) {
            menus_dlg_close(m, UI_WHY_CANCEL);
            return;
        }
        if (p == UI_MPRESS_CLOSE && at == UI_DLG_PART_CLOSE) {
            menus_dlg_close(m, UI_WHY_CLOSE_BUTTON);
            return;
        }
        if (p == UI_MPRESS_RESTART && at == UI_DLG_PART_RESTART)
            menus_restart(m);
        if (p == UI_MPRESS_SHUTDOWN && at == UI_DLG_PART_SHUTDOWN)
            menus_shutdown(m);
    }
    menus_dlg_states(m);
}

/* 1.5 stage 15e: the M panel's page changed: redrawn, the event. */
static void menus_paged(struct ui_menus *m)
{
    menus_damage(m, m->menu.r);
    struct ui_menus_event *e = menus_event(m, UI_MEV_MENU_PAGE);
    if (e) {
        e->state = m->menu.page;
        e->pages = (uint8_t)ui_menu_panel_pages(&m->menu);
    }
}

/* 1.5 stage 15e: the M panel shows page `page` (a press on a dot, the
 * wheel, PgUp, PgDn): a tile selected by the keyboard moves to its first
 * tile, one selected by the pointer is no longer selected. */
static void menus_page_to(struct ui_menus *m, int page)
{
    if (!ui_menu_panel_turn(&m->menu, page))
        return;
    menus_paged(m);
    int sel = m->menu.sel;
    if (sel >= 0 && sel < (int)m->menu.tiles && ui_menu_panel_page_of(&m->menu, sel) != (int)m->menu.page)
        menus_select(m, m->menu.ring ? (int)m->menu.page * ui_menu_panel_per_page(&m->menu) : -1, m->menu.ring);
}

/* 1.6a R4-3: the search field takes (on) or leaves the keyboard focus; on
 * it nothing is selected (UI_MEV_MENU_FIELD). */
static void menus_field(struct ui_menus *m, bool on)
{
    if (on && !m->menu.query)
        return;                         /* search off: no field */
    if (m->menu.field == on)
        return;
    m->menu.field = on;
    menus_damage(m, m->menu.r);
    if (on) {
        menus_select(m, -1, false);
        menus_event(m, UI_MEV_MENU_FIELD);
    }
}

/* 1.6a R4-3: the query cleared (clear), ch added at its end, or '\b' its
 * last character removed: the matches recomputed (UI_MEV_MENU_SEARCH,
 * state: the tiles shown); the first match selected as by the keyboard,
 * or nothing when none ("typing wins", the owner's rule on R4-3's review). */
static void menus_query(struct ui_menus *m, bool clear, char ch)
{
    char *q = m->query;
    if (!q)
        return;
    uint32_t n = 0;
    while (q[n] && n + 1 < m->query_cap)
        n++;
    if (clear)
        n = 0;
    else if (ch == '\b')
        n = n ? n - 1 : 0;
    else if (n + 1 < m->query_cap)
        q[n++] = ch;
    q[n] = '\0';
    ui_menu_panel_search(&m->menu, q);
    menus_damage(m, m->menu.r);
    int first = ui_menu_panel_searching(&m->menu) ? ui_menu_panel_first(&m->menu) : -1;
    if (first < 0)
        menus_select(m, -1, false);
    struct ui_menus_event *e = menus_event(m, UI_MEV_MENU_SEARCH);
    if (e)
        e->state = ui_menu_panel_searching(&m->menu) ? ui_menu_panel_shown(&m->menu) : -1;
    if (first >= 0)
        menus_select(m, first, true);
}

/* 1.6a R4-3: Tab (back: Shift+Tab) in the M panel: the field, the grid
 * (the first tile on the page shown), All apps, Power... and round; the
 * field skipped while search is off, the grid while it shows no tile. */
static void menus_tab(struct ui_menus *m, bool back)
{
    int tiles = (int)m->menu.tiles, sel = m->menu.sel, cur;
    if (m->menu.field)
        cur = 0;
    else if (sel >= 0 && sel < tiles)
        cur = 1;
    else if (sel == tiles + 1)
        cur = 2;
    else if (sel == tiles)
        cur = 3;
    else
        cur = back ? 0 : 3;             /* nothing: forward to the field, back to Power... */
    int shown = ui_menu_panel_shown(&m->menu);
    for (int i = 0; i < 4; i++) {
        cur = back ? (cur + 3) % 4 : (cur + 1) % 4;
        if ((cur == 0 && !m->menu.query) || (cur == 1 && shown == 0))
            continue;
        break;
    }
    if (cur == 0) {
        menus_field(m, true);
        return;
    }
    menus_field(m, false);
    if (cur == 1) {
        int k = -1;
        for (int t = 0; t < tiles && k < 0; t++)    /* the first tile on the page shown (places follow tiles) */
            if (ui_menu_panel_page_of(&m->menu, t) == (int)m->menu.page)
                k = t;
        menus_select(m, k >= 0 ? k : ui_menu_panel_first(&m->menu), true);
    } else {
        menus_select(m, cur == 2 ? tiles + 1 : tiles, true);
    }
}

bool ui_menus_type(struct ui_menus *m, char ch)
{
    if (m->grid_open && !m->dlg_open) {  /* 1.6a R4-3: into the App grid's query */
        if (!m->grid_query || (ch != '\b' && (ch < 0x20 || ch > 0x7e)))
            return false;
        menus_grid_field(m, true);
        menus_grid_query(m, false, ch);
        menus_update_m(m);
        return true;
    }
    if (!m->menu_open || m->menu.kind != UI_MENU_M || m->panel_under || m->dlg_open || !m->query)
        return false;
    if (ch != '\b' && (ch < 0x20 || ch > 0x7e))
        return false;
    menus_field(m, true);               /* type-to-search: the field takes the focus */
    menus_query(m, false, ch);
    menus_update_m(m);
    return true;
}

bool ui_menus_wheel(struct ui_menus *m, int32_t x, int32_t y, int32_t notches)
{
    if (m->grid_open && !m->dlg_open) { /* 1.6a R4-3: the App grid takes the wheel */
        menus_grid_page_to(m, (int)m->grid.page + notches);
        return true;
    }
    if (m->dlg_open || !m->menu_open || m->menu.kind != UI_MENU_M || !ui_rect_contains(m->menu.r, x, y))
        return false;
    menus_page_to(m, (int)m->menu.page + notches);
    return true;
}

/* 1.5 stage 15e: tile `tile`'s menu opens over the M panel (kept in
 * `panel`, the tile selected), at the pointer or by the keyboard at the
 * tile's centre. */
static void menus_tile_menu(struct ui_menus *m, int tile, bool by_key)
{
    if (!m->menu_open || m->menu.kind != UI_MENU_M || tile < 0 || tile >= (int)m->menu.tiles)
        return;
    struct rect t = ui_menu_row_rect(&m->menu, tile);
    int32_t x = by_key ? t.x + t.w / 2 : m->x, y = by_key ? t.y + t.h / 2 : m->y;
    menus_copy_menu(&m->panel, &m->menu);
    m->panel.sel = tile;
    menus_damage(m, m->panel.r);
    m->panel_under = true;              /* first: the M button stays open */
    m->menu_tile = (int16_t)tile;
    /* 1.5 stage 15f: the Pin to taskbar row (an app's key: its label; a pin's: the caller's path) */
    enum ui_menu_kind k = tile < UI_MENU_APPS ? UI_MENU_M_APP : UI_MENU_M_PIN;
    const char *key = tile < UI_MENU_APPS ? ui_menu_app_tile(tile).label : m->tile_key ? m->tile_key(tile) : 0;
    uint16_t greyed = 0, alt = 0;
    menus_tpin_bits(m, key, ui_menu_rows(k) - 1, &greyed, &alt);
    menus_open_kind(m, k, x, y, by_key, greyed, 0, alt);
}

void ui_menus_panel_refresh(struct ui_menus *m, int removed)
{
    if (!m->menu_open || m->menu.kind != UI_MENU_M)
        return;
    uint32_t tiles = m->panel_tiles ? m->panel_tiles() : UI_MENU_APPS;
    if (tiles < UI_MENU_APPS)
        tiles = UI_MENU_APPS;
    if (tiles > UI_MENU_TILES_MAX)
        tiles = UI_MENU_TILES_MAX;
    menus_damage(m, m->menu.r);
    m->menu.r = ui_menu_place_panel(m->wm->scale, m->wm->width, m->wm->bar_y, m->menu.psize);
    int old = (int)m->menu.tiles;       /* 1.6a R4-3: Power... and All apps follow the tiles (the review's LOW) */
    m->menu.tiles = (uint8_t)tiles;
    ui_menu_panel_search(&m->menu, m->menu.query);     /* 1.6a R4-3: the matches for the tiles now */
    if (removed >= 0)
        m->menu.sel = removed < (int)tiles ? removed : (int)tiles - 1;
    else if (m->menu.sel == old + 1)
        m->menu.sel = (int)tiles + 1;
    else if (m->menu.sel == old || m->menu.sel > (int)tiles)
        m->menu.sel = (int)tiles;
    /* the selected tile's page (or the page shown, the last if it is gone) */
    int sp = ui_menu_panel_page_of(&m->menu, m->menu.sel);
    if (ui_menu_panel_turn(&m->menu, sp >= 0 ? sp : (int)m->menu.page))
        menus_paged(m);
    menus_damage(m, m->menu.r);
    struct ui_menus_event *e = menus_event(m, UI_MEV_MENU_OPEN);
    if (e)
        e->why = UI_WHY_TILE_MENU;
    menus_update_m(m);
}

/* 1.6a D2: the pointer moved onto row `row` (-1: none that waits): the wait
 * for its child starts at the next poll, once for each time it is entered. */
static void menus_rest_on(struct ui_menus *m, int row)
{
    if (row == m->rest_row)
        return;
    m->rest_row = (int16_t)row;
    m->rest = row >= 0 ? 1 : 0;
}

/* 1.6a D2: the child gives way to row `row` of its parent. */
static void menus_sub_switch(struct ui_menus *m, int row)
{
    menus_sub_back(m, UI_WHY_ANOTHER_ROW, row, false);
}

/* 1.6a D2: a packet with a child open and the pointer on its parent, beside
 * the child (the rules in ui_menus.h). */
static void menus_parent_pointer(struct ui_menus *m, bool down, bool up)
{
    int row = ui_menu_row_at(&m->parent, m->x, m->y);
    if (row == m->parent.sel || !ui_menu_row_live(&m->parent, row))
        row = -1;
    if (!m->menu.ring)
        menus_select(m, -1, false);
    if (m->moved && !m->left)
        menus_rest_on(m, row);
    if (down && !m->left) {
        m->left = true;
        m->press = UI_MPRESS_MENU;
        m->rest = 0;
        if (row >= 0)
            menus_sub_switch(m, row);
    }
    if (up && m->left)
        menus_release(m);
}

void ui_menus_rest_end(struct ui_menus *m)
{
    m->rest = 0;
}

void ui_menus_poll(struct ui_menus *m, uint64_t now)
{
    if (!m->rest)
        return;
    if (!m->menu_open || m->dlg_open || m->left) {
        m->rest = 0;
        return;
    }
    if (m->rest == 1) {
        m->rest = 2;
        m->rest_at = now;
        return;
    }
    if (now - m->rest_at < UI_MENU_REST_TICKS)
        return;
    int row = m->rest_row;
    m->rest = 0;
    if (m->sub_open)
        menus_sub_switch(m, row);
    (void)menus_open_child(m, row, false, UI_WHY_REST);
    menus_update_m(m);
}

static void menus_menu_pointer(struct ui_menus *m, bool down, bool up, bool right)
{
    if (m->sub_open && !ui_rect_contains(m->menu.r, m->x, m->y) && ui_rect_contains(m->parent.r, m->x, m->y)) {
        menus_parent_pointer(m, down, up);
        return;
    }
    int row = ui_menu_row_at(&m->menu, m->x, m->y);
    if (row >= 0 && !ui_menu_row_live(&m->menu, row))
        row = -1;                       /* 1.5 stage 13: a greyed row is as no row */
    if (down)
        m->rest = 0;                    /* 1.6a D2: a press ends the wait */
    else if (m->moved && !m->left && m->menu.kind != UI_MENU_M)
        menus_rest_on(m, !m->sub_open && row >= 0 && ui_menu_child(ui_menu_row_action(&m->menu, row)) != UI_MENU_KINDS
                             ? row : -1);
    /* 1.6a R4-3: in the M panel only a move changes the selection ("what
     * is highlighted is what Enter opens; typing wins", the owner's rule) */
    bool rests = m->menu.kind == UI_MENU_M && !m->moved;
    if (!rests && row >= 0)
        menus_select(m, row, false);
    else if (!rests && !m->menu.ring)
        menus_select(m, -1, false);
    bool inside = ui_rect_contains(m->menu.r, m->x, m->y);
    if (down && !m->left) {
        m->left = true;
        if (m->menu.kind == UI_MENU_M && menus_over_m(m)) {
            m->press = UI_MPRESS_M;
        } else if (inside) {
            m->press = UI_MPRESS_MENU;
            if (m->menu.kind == UI_MENU_M) {    /* 1.5 stage 15e: a press on a page dot */
                int dot = ui_menu_panel_dot_at(&m->menu, m->x, m->y);
                if (dot >= 0)
                    menus_page_to(m, dot);
                /* 1.6a R4-3: a press on the search field gives it the keyboard focus */
                menus_field(m, ui_rect_contains(ui_menu_panel_field(&m->menu), m->x, m->y));
            }
        } else {
            m->press = UI_MPRESS_OUTSIDE;
            /* 1.5 stage 15e: on the panel under a tile's menu: the menu alone */
            menus_close_to(m, UI_WHY_OUTSIDE, m->panel_under && ui_rect_contains(m->panel.r, m->x, m->y));
            /* 1.6a R4-3: on the App grid button with the M panel open: kept
             * as the button's (released on it, the grid opens) */
            if (!m->menu_open && menus_over_apps(m))
                m->press = UI_MPRESS_APPS;
        }
    } else if (right && !inside) {
        menus_close_to(m, UI_WHY_OUTSIDE, m->panel_under && ui_rect_contains(m->panel.r, m->x, m->y));
    } else if (right && m->menu.kind == UI_MENU_M && !m->left) {
        int t = ui_menu_row_at(&m->menu, m->x, m->y);    /* 1.5 stage 15e: a tile's menu */
        if (t >= 0 && t < (int)m->menu.tiles)
            menus_tile_menu(m, t, false);
    }
    if (up && m->left)
        menus_release(m);
}

/* 1.6a R4-3: a packet while the App grid is open (the rules in ui_menus.h). */
static void menus_grid_pointer(struct ui_menus *m, bool down, bool up, bool right)
{
    int at = ui_appgrid_at(&m->grid, m->x, m->y);
    if (menus_over_apps(m) || menus_over_m(m))
        at = -1;                        /* the taskbar is drawn over the grid */
    if (m->moved && at >= 0)            /* only a move changes the selection (the owner's rule on R4-3's review) */
        menus_grid_select(m, at, false);
    else if (m->moved && !m->grid.by_key)
        menus_grid_select(m, -1, false);
    if (down && !m->left) {
        m->left = true;
        m->grid_press = -1;
        if (menus_over_apps(m)) {
            m->press = UI_MPRESS_APPS;
        } else if (menus_over_m(m)) {
            menus_grid_close(m, UI_WHY_M_BUTTON);
            m->press = UI_MPRESS_M;
        } else if (at >= 0) {
            m->press = UI_MPRESS_GRID;
            m->grid_press = (int16_t)at;
        } else if (ui_rect_contains(ui_appgrid_field(&m->grid), m->x, m->y)) {
            m->press = UI_MPRESS_GRID;
            menus_grid_field(m, true);
        } else if (ui_appgrid_dot_at(&m->grid, m->x, m->y) >= 0) {
            m->press = UI_MPRESS_GRID;
            menus_grid_page_to(m, ui_appgrid_dot_at(&m->grid, m->x, m->y));
        } else {
            m->press = UI_MPRESS_OUTSIDE;
            menus_grid_close(m, UI_WHY_OUTSIDE);    /* the empty-click close */
        }
    } else if (right && !m->left && at < 0) {
        menus_grid_close(m, UI_WHY_OUTSIDE);
    }
    if (up && m->left) {
        if (m->press == UI_MPRESS_GRID) {
            int k = m->grid_press;
            m->left = false;
            m->press = UI_MPRESS_NONE;
            m->grid_press = -1;
            if (k >= 0 && k == at)
                menus_grid_choose(m, k);
        } else {
            menus_release(m);
        }
    }
}

void ui_menus_pointer(struct ui_menus *m, int32_t x, int32_t y, bool down, bool up, bool right)
{
    m->moved = x != m->x || y != m->y;  /* 1.6a R4-3 */
    m->x = x;
    m->y = y;
    if (m->dlg_open) {
        menus_dlg_pointer(m, down, up);
    } else if (m->grid_open) {
        menus_grid_pointer(m, down, up, right);     /* 1.6a R4-3 */
    } else if (m->menu_open) {
        menus_menu_pointer(m, down, up, right);
    } else if (m->left) {
        if (up)
            menus_release(m);
    } else if (down && menus_over_m(m) && !m->wm->left) {
        m->left = true;
        m->press = UI_MPRESS_M;
    } else if (down && menus_over_apps(m) && !m->wm->left) {
        m->left = true;                 /* 1.6a R4-3: the App grid button */
        m->press = UI_MPRESS_APPS;
    } else if (right && menus_over_m(m) && !m->wm->left) {
        menus_open(m, UI_MENU_M, false);    /* 1.5 stage 15c: as its left click */
    } else {
        ui_wm_pointer(m->wm, x, y, down, up);
        struct ui_window *w = 0;
        enum ui_hit h = right && !m->wm->left ? ui_wm_hit(m->wm, x, y, &w) : UI_HIT_BODY;
        if (right && !m->wm->left && h == UI_HIT_DESKTOP) {
            menus_open(m, UI_MENU_DESKTOP, false);
        } else if (right && !m->wm->left && h == UI_HIT_TITLE && w) {    /* 1.5 stage 15c */
            ui_wm_activate(m->wm, w);
            ui_menus_window_menu(m, w, x, y, false, false);
        } else if (right && !m->wm->left && (h == UI_HIT_TASKBUTTON || h == UI_HIT_TASKPIN)) {
            ui_menus_task_menu(m, ui_wm_task_at(m->wm, x, y), x, y, false);    /* 1.5 stage 15f */
        } else if (right && !m->wm->left && h == UI_HIT_TASKBAR && !ui_rect_contains(m->clock, x, y)) {
            ui_menus_open_at(m, UI_MENU_TASKBAR, x, y, false, menus_taskbar_greyed(m), 0);
        }
    }
    menus_update_m(m);
}

/* 1.5 stage 15c: the taskbar menu's greyed rows (the rules in ui_menus.h). */
static uint8_t menus_taskbar_greyed(const struct ui_menus *m)
{
    uint32_t shown = 0;
    for (uint32_t i = 0; i < m->wm->n; i++)
        if (m->wm->order[i] && !m->wm->order[i]->minimised)
            shown++;
    uint8_t g = 0;
    if (!shown && !m->wm->shown_valid)
        g |= 1u << 0;
    if (!shown)
        g |= 1u << 1;
    if (!m->wm->minall_n)
        g |= 1u << 2;
    return g;
}

void ui_menus_window_menu(struct ui_menus *m, struct ui_window *w, int32_t x, int32_t y, bool by_key, bool task)
{
    if (m->menu_open || m->dlg_open || !w || !w->open)
        return;
    enum ui_menu_kind k;
    if (task && w->minimised)
        k = (w->buttons & UI_WIN_MAXIMISE) && !w->maximised ? UI_MENU_TASK_MIN : UI_MENU_TASK_MIN_NOMAX;
    else if (w->maximised)
        k = task ? UI_MENU_TASK_WIN_MAX : UI_MENU_WIN_MAX;     /* 1.5 stage 15f: the button's own kinds */
    else if (w->buttons & UI_WIN_MAXIMISE)
        k = task ? UI_MENU_TASK_WIN : UI_MENU_WIN;
    else if (w->buttons & UI_WIN_MINIMISE)
        k = task ? UI_MENU_TASK_WIN_MIN : UI_MENU_WIN_MIN;
    else
        k = task ? UI_MENU_TASK_WIN_CLOSE : UI_MENU_WIN_CLOSE;
    uint16_t greyed = 0, alt = 0;
    if (task)                               /* 1.5 stage 15f: the Pin row, the last */
        menus_tpin_bits(m, w->pin_key, ui_menu_rows(k) - 1, &greyed, &alt);
    ui_menus_open_alt(m, k, x, y, by_key, greyed, 0, alt);
    if (m->menu_open && m->menu.kind == k)
        m->menu_win = w;
}

void ui_menus_task_menu(struct ui_menus *m, int k, int32_t x, int32_t y, bool by_key)
{
    struct ui_task_slot sl[UI_TASK_SLOTS];
    uint32_t n = ui_wm_task_slots(m->wm, sl);
    if (m->menu_open || m->dlg_open || k < 0 || (uint32_t)k >= n)
        return;
    if (sl[k].w) {
        ui_menus_window_menu(m, sl[k].w, x, y, by_key, true);
        return;
    }
    /* 1.6a R4-2c: a fixed tile's Unpin row (row 1) greyed */
    uint16_t greyed = ui_wm_pin_src(m->wm, sl[k].pin) == -1 ? (uint16_t)(1u << 1) : 0;
    ui_menus_open_alt(m, UI_MENU_TASK_PIN, x, y, by_key, greyed, 0, 0);
    if (m->menu_open && m->menu.kind == UI_MENU_TASK_PIN)
        m->menu_pin = (int16_t)sl[k].pin;
}

void ui_menus_close(struct ui_menus *m)
{
    menus_grid_close(m, UI_WHY_WINDOWS);    /* 1.6a R4-3: and the App grid */
    menus_close(m, UI_WHY_WINDOWS);
    menus_update_m(m);
}

/* 1.6a R4-3: a key while the App grid is open (the rules in ui_menus.h). */
static void menus_grid_key(struct ui_menus *m, enum ui_menus_key k, bool pressed)
{
    if (!pressed)
        return;
    struct ui_appgrid *g = &m->grid;
    if (k == UI_MKEY_WINDOWS) {
        menus_grid_close(m, UI_WHY_WINDOWS);
    } else if (k == UI_MKEY_UP || k == UI_MKEY_DOWN || k == UI_MKEY_LEFT || k == UI_MKEY_RIGHT) {
        if (g->field && k != UI_MKEY_DOWN)
            return;                     /* in the field only Down moves */
        int to = ui_appgrid_move(g, k == UI_MKEY_LEFT ? -1 : k == UI_MKEY_RIGHT ? 1 : 0,
                                 k == UI_MKEY_UP ? -1 : k == UI_MKEY_DOWN ? 1 : 0);
        if (to == UI_AGRID_TO_FIELD) {
            menus_grid_field(m, true);
        } else if (to >= 0) {
            int tp = ui_appgrid_page_of(g, to);
            menus_grid_field(m, false);
            menus_grid_select(m, to, true);
            menus_grid_page_to(m, tp);  /* across a page's edge: its page shown */
        }
    } else if (k == UI_MKEY_TAB || k == UI_MKEY_TAB_BACK) {
        if (!g->field && g->query) {    /* the grid to the field; the field (or search off) to the grid */
            menus_grid_field(m, true);
            return;
        }
        int first = -1;
        for (int i = 0; i < g->n && first < 0; i++)
            if (ui_appgrid_page_of(g, i) == (int)g->page)
                first = i;
        menus_grid_field(m, false);
        if (first >= 0)
            menus_grid_select(m, first, true);
    } else if (k == UI_MKEY_PGUP || k == UI_MKEY_PGDN) {
        menus_grid_page_to(m, (int)g->page + (k == UI_MKEY_PGDN ? 1 : -1));
    } else if (k == UI_MKEY_ENTER) {
        int first = ui_appgrid_searching(g) ? ui_appgrid_first(g) : -1;
        if (g->sel >= 0)
            menus_grid_choose(m, g->sel);
        else if (first >= 0)            /* a query typed, nothing selected: its first match */
            menus_grid_choose(m, first);
    } else if (k == UI_MKEY_ESC) {
        if (ui_appgrid_searching(g))
            menus_grid_query(m, true, '\0');    /* the query cleared first; the grid stays */
        else
            menus_grid_close(m, UI_WHY_ESC);
    }
}

enum ui_menus_route ui_menus_key(struct ui_menus *m, enum ui_menus_key k, bool pressed)
{
    enum ui_menus_route route = UI_MENUS_TAKEN;
    if (m->dlg_open) {
        if (pressed && k == UI_MKEY_ENTER) {
            menus_dlg_enter(m);
        } else if (pressed && (k == UI_MKEY_TAB || k == UI_MKEY_TAB_BACK)) {    /* 1.6a R4-3: Shift+Tab as before */
            m->dlg.focus = (enum ui_dialog_button)((m->dlg.focus + 1) % UI_DLG_BUTTONS);
            m->dlg.ring = true;
            menus_damage(m, m->dlg.w.r);
            struct ui_menus_event *e = menus_event(m, UI_MEV_DLG_FOCUS);
            if (e)
                e->row = m->dlg.focus;
        } else if (pressed && k == UI_MKEY_ESC) {
            menus_dlg_close(m, UI_WHY_ESC);
        }
    } else if (m->grid_open) {
        menus_grid_key(m, k, pressed);  /* 1.6a R4-3: the App grid keeps every key */
    } else if (k == UI_MKEY_WINDOWS) {
        if (pressed && m->menu_open && (m->menu.kind == UI_MENU_M || m->panel_under)) {
            menus_close(m, UI_WHY_WINDOWS);     /* 1.5 stage 15e: a tile's menu and the panel under it */
        } else if (pressed) {
            menus_close(m, UI_WHY_WINDOWS);
            m->left = false;
            m->press = UI_MPRESS_NONE;
            ui_wm_cancel(m->wm);
            menus_open(m, UI_MENU_M, true);
        }
    } else if (m->menu_open && m->menu.kind == UI_MENU_M) {
        /* 1.5 stage 15e: the M panel's grid (the selected tile kept wholly shown), its tiles' menus.
         * 1.6a R4-3: the field, Tab's order, Enter's first match, Esc's two steps. */
        if (pressed && (k == UI_MKEY_UP || k == UI_MKEY_DOWN || k == UI_MKEY_LEFT || k == UI_MKEY_RIGHT)) {
            /* In the field only Down moves (the field is the top; the caret
             * stays at the query's end, so Left and Right do nothing). */
            if (!m->menu.field || k == UI_MKEY_DOWN) {
                int to = m->menu.field ? ui_menu_grid_move(&m->menu, 0, 0)
                                       : ui_menu_grid_move(&m->menu, k == UI_MKEY_LEFT ? -1 : k == UI_MKEY_RIGHT ? 1 : 0,
                                                           k == UI_MKEY_UP ? -1 : k == UI_MKEY_DOWN ? 1 : 0);
                if (to == UI_MENU_GRID_TO_FIELD) {
                    menus_field(m, true);
                } else {
                    int tp = ui_menu_panel_page_of(&m->menu, to);
                    if (tp >= 0 && ui_menu_panel_turn(&m->menu, tp))  /* across a page's edge: its page shown */
                        menus_paged(m);
                    menus_field(m, false);
                    menus_select(m, to, true);
                }
            }
        } else if (pressed && (k == UI_MKEY_TAB || k == UI_MKEY_TAB_BACK)) {
            menus_tab(m, k == UI_MKEY_TAB_BACK);
        } else if (pressed && (k == UI_MKEY_PGUP || k == UI_MKEY_PGDN)) {
            menus_page_to(m, (int)m->menu.page + (k == UI_MKEY_PGDN ? 1 : -1));
        } else if (pressed && k == UI_MKEY_ENTER) {
            int first = ui_menu_panel_searching(&m->menu) ? ui_menu_panel_first(&m->menu) : -1;
            if (m->menu.sel >= 0)
                menus_choose(m, m->menu.sel, true);
            else if (first >= 0)        /* a query typed, nothing selected: its first match */
                menus_choose(m, first, true);
        } else if (pressed && k == UI_MKEY_ESC) {
            if (ui_menu_panel_searching(&m->menu))
                menus_query(m, true, '\0');     /* the query cleared first; the panel stays */
            else
                menus_close(m, UI_WHY_ESC);
        } else if (pressed && k == UI_MKEY_MENU) {
            menus_tile_menu(m, m->menu.sel, true);
        }
    } else if (m->menu_open) {
        if (pressed)
            m->rest = 0;                /* 1.6a D2: a key ends the wait for a child menu */
        if (pressed && (k == UI_MKEY_UP || k == UI_MKEY_DOWN))
            menus_select(m, ui_menu_next(&m->menu, k == UI_MKEY_DOWN ? 1 : -1), true);
        else if (pressed && k == UI_MKEY_RIGHT && m->sub_open && m->menu.sel < 0)
            menus_select(m, ui_menu_next(&m->menu, 1), true);   /* 1.6a D2: into the child opened by the pointer */
        else if (pressed && k == UI_MKEY_RIGHT)
            (void)menus_open_child(m, m->menu.sel, true, UI_WHY_KEYBOARD);
        else if (pressed && k == UI_MKEY_LEFT && m->sub_open)
            menus_sub_back(m, UI_WHY_LEFT, m->parent.sel, true);
        else if (pressed && k == UI_MKEY_ENTER && m->menu.sel >= 0)
            menus_choose(m, m->menu.sel, true);
        else if (pressed && k == UI_MKEY_ESC)
            menus_close(m, UI_WHY_ESC);
    } else {
        route = UI_MENUS_TO_WM;
    }
    menus_update_m(m);
    return route;
}
