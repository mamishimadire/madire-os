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
    m->n_ev = 0;
    m->lost_ev = 0;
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
    struct rect r = k == UI_MENU_M ? ui_menu_place_panel(s, m->wm->bar_y)
                                   : ui_menu_place_kind(k, s, m->wm->width, m->wm->bar_y, m->x, m->y);
    ui_menu_init(&m->menu, k, s, r);
    m->menu.tiles = (uint8_t)tiles;
    if (k != UI_MENU_M) {
        m->menu.greyed = greyed;        /* 1.5 stage 15b: the caller's greyed rows (1.6 stage 3: moved) */
        m->menu.undo_act = undo;
        m->menu.redo_act = redo;
    }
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
}

/* The open menu closed; 1.5 stage 15e: a tile's menu over the panel
 * closes alone with `back` (the panel shown again, an "opened" event with
 * UI_WHY_TILE_MENU), else the panel closes with it. */
static void menus_close_to(struct ui_menus *m, enum ui_menus_why why, bool back)
{
    if (!m->menu_open)
        return;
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
    } else if (a == UI_MENU_FILES) {
        m->done = a;
    }
}

static void menus_choose(struct ui_menus *m, int row, bool by_key)
{
    enum ui_menu_action a = ui_menu_row_action(&m->menu, row);    /* 1.5 stage 15e: its alternative's too */
    enum ui_menu_kind kind = m->menu.kind;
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

bool ui_menus_wheel(struct ui_menus *m, int32_t x, int32_t y, int32_t notches)
{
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
    m->menu.r = ui_menu_place_panel(m->wm->scale, m->wm->bar_y);
    m->menu.tiles = (uint8_t)tiles;
    if (removed >= 0)
        m->menu.sel = removed < (int)tiles ? removed : (int)tiles - 1;
    else if (m->menu.sel > (int)tiles)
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

static void menus_menu_pointer(struct ui_menus *m, bool down, bool up, bool right)
{
    int row = ui_menu_row_at(&m->menu, m->x, m->y);
    if (row >= 0 && !ui_menu_row_live(&m->menu, row))
        row = -1;                       /* 1.5 stage 13: a greyed row is as no row */
    if (row >= 0)
        menus_select(m, row, false);
    else if (!m->menu.ring)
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
            }
        } else {
            m->press = UI_MPRESS_OUTSIDE;
            /* 1.5 stage 15e: on the panel under a tile's menu: the menu alone */
            menus_close_to(m, UI_WHY_OUTSIDE, m->panel_under && ui_rect_contains(m->panel.r, m->x, m->y));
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

void ui_menus_pointer(struct ui_menus *m, int32_t x, int32_t y, bool down, bool up, bool right)
{
    m->x = x;
    m->y = y;
    if (m->dlg_open) {
        menus_dlg_pointer(m, down, up);
    } else if (m->menu_open) {
        menus_menu_pointer(m, down, up, right);
    } else if (m->left) {
        if (up)
            menus_release(m);
    } else if (down && menus_over_m(m) && !m->wm->left) {
        m->left = true;
        m->press = UI_MPRESS_M;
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
    menus_close(m, UI_WHY_WINDOWS);
    menus_update_m(m);
}

enum ui_menus_route ui_menus_key(struct ui_menus *m, enum ui_menus_key k, bool pressed)
{
    enum ui_menus_route route = UI_MENUS_TAKEN;
    if (m->dlg_open) {
        if (pressed && k == UI_MKEY_ENTER) {
            menus_dlg_enter(m);
        } else if (pressed && k == UI_MKEY_TAB) {
            m->dlg.focus = (enum ui_dialog_button)((m->dlg.focus + 1) % UI_DLG_BUTTONS);
            m->dlg.ring = true;
            menus_damage(m, m->dlg.w.r);
            struct ui_menus_event *e = menus_event(m, UI_MEV_DLG_FOCUS);
            if (e)
                e->row = m->dlg.focus;
        } else if (pressed && k == UI_MKEY_ESC) {
            menus_dlg_close(m, UI_WHY_ESC);
        }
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
        /* 1.5 stage 15e: the M panel's grid (the selected tile kept wholly shown), its tiles' menus. */
        if (pressed && (k == UI_MKEY_UP || k == UI_MKEY_DOWN || k == UI_MKEY_LEFT || k == UI_MKEY_RIGHT)) {
            int to = ui_menu_grid_move(&m->menu, k == UI_MKEY_LEFT ? -1 : k == UI_MKEY_RIGHT ? 1 : 0,
                                       k == UI_MKEY_UP ? -1 : k == UI_MKEY_DOWN ? 1 : 0);
            int tp = ui_menu_panel_page_of(&m->menu, to);
            if (tp >= 0 && ui_menu_panel_turn(&m->menu, tp))  /* across a page's edge: its page shown */
                menus_paged(m);
            menus_select(m, to, true);
        } else if (pressed && (k == UI_MKEY_PGUP || k == UI_MKEY_PGDN)) {
            menus_page_to(m, (int)m->menu.page + (k == UI_MKEY_PGDN ? 1 : -1));
        } else if (pressed && k == UI_MKEY_ENTER && m->menu.sel >= 0)
            menus_choose(m, m->menu.sel, true);
        else if (pressed && k == UI_MKEY_ESC)
            menus_close(m, UI_WHY_ESC);
        else if (pressed && k == UI_MKEY_MENU)
            menus_tile_menu(m, m->menu.sel, true);
    } else if (m->menu_open) {
        if (pressed && (k == UI_MKEY_UP || k == UI_MKEY_DOWN))
            menus_select(m, ui_menu_next(&m->menu, k == UI_MKEY_DOWN ? 1 : -1), true);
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
