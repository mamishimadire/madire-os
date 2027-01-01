#ifndef MADIRE_DISPLAY_UI_THEME_H
#define MADIRE_DISPLAY_UI_THEME_H

/*
 * The run-time colour table (1.6a stage 4a; docs/plans/1.6.md, C4 item 1
 * and C7.1): every colour the toolkit draws is read from the table at the
 * moment it is drawn, so a later stage switches the palette (Light mode,
 * the Dark palette v2, an accent) by changing the table, not the code.
 *
 *   - One token id per Design Guide token, in tokens.h's order: UI_C_<NAME>
 *     for tokens.h's UI_<NAME>.
 *   - A palette: per token its colour (0xRRGGBB) and an alpha byte (255 is
 *     opaque; 1.6a R1 reads it as 0 to 256: a + a / 128).
 *   - ui_palette_dark: tokens.h's values exactly, every alpha 255 (tokens.h
 *     stays the Dark twin of the Design Guide's tables, checked by part
 *     static's token check; tests/unit/test_ui_theme.c checks this table
 *     against it).
 *   - ui_theme_cur: the palette in use, a copy (so a later stage can write
 *     computed colours, the accent family, into it). It starts equal to
 *     Dark, so the colours are right before anything sets it.
 *   - ui_col(t) and ui_col_alpha(t): token t's colour and alpha now.
 *   - ui_theme_set(p): p copied in; a null p is refused (false) and the
 *     palette in use is left as it was. 1.6a S4b: the desktop calls it
 *     (Dark or Light), on the thread that draws, between compositions.
 *   - 1.6a S4b: ui_palette_light (tokens_light.h; the Design Guide, section
 *     19), and in each palette the amounts that differ by theme
 *     (ui_mix_token), the edges' colour and the label shadow's.
 *   - Lists that cannot call a function (the button styles, the colour
 *     icons' colours) hold a reference UI_TOK(t) instead of a colour, and
 *     resolve it when they draw with ui_rgb(v): a reference gives the
 *     palette's colour now; any other value (a colour, UI_COLOUR_NONE,
 *     UI_COLOUR_UNSET) comes back unchanged; a reference to no token gives
 *     UI_COLOUR_UNSET (a state that is not drawn).
 *
 * What stays fixed (not read from the table; the owner's decision on S4a's
 * pre-code report, 18 Dec 2026): kernel/logo.c's own colours, the
 * Console's 16 VGA colours, the wallpaper's and splash's copies of tokens
 * (wallpaper_core.h), the pointer's (pointer_core.h), display.c's
 * fbpattern, and tests/desktopdump.c's own scene colours.
 */

#include <stdbool.h>
#include <stdint.h>

enum ui_colour_token {
    /* v0.1 */
    UI_C_BG_DEEP,
    UI_C_BG_BASE,
    UI_C_BG_LOW,
    UI_C_SURFACE,
    UI_C_SURFACE_BAR,
    UI_C_SURFACE_ACTIVE,
    UI_C_ACCENT_GLOW,
    UI_C_ACCENT_LIGHT,
    UI_C_ACCENT_DEEP,
    UI_C_GLOW_HOT,
    UI_C_DANGER,
    UI_C_SUCCESS,
    UI_C_WARNING,
    /* v0.2 */
    UI_C_BORDER_WINDOW,
    UI_C_BORDER_INACTIVE,
    UI_C_BORDER_PANEL,
    UI_C_SURFACE_BAR_EDGE,
    UI_C_DANGER_PRESSED,
    /* The Dark palette v2 (v0.3, 1.6a R3; tokens.h's order) */
    UI_C_SURFACE_WINDOW,
    UI_C_BORDER,
    UI_C_ACCENT,
    UI_C_TEXT,
    UI_C_TEXT_MUTED,
    UI_C_TEXT_ON_ACCENT,
    UI_C_ACCENT_HOVER,
    UI_C_ACCENT_PRESSED,
    UI_C_SURFACE_HOVER,
    UI_C_TEXT_MUTED2,
    UI_C_ACCENT_2,
    UI_C_TEXT_SELECTED,
    UI_C_SURFACE_SIDE,
    UI_C_SWITCH_OFF,
    UI_C_DISABLED,
    UI_C_TEXT_ON_DANGER,
    UI_C_DANGER_TEXT,
    UI_C_ICON_TINT_FOLDER,
    UI_C_ICON_TINT_HOME,
    UI_C_ICON_TINT_TRASH,
    UI_C_ICON_TINT_PAGE,
    UI_C_ROW_SEL,
    UI_C_CELL_SEL,
    UI_C_COUNT
};

/* 1.6a S4b: the theme's mixing amounts (of 256), which are no colours. */
enum ui_mix_token {
    UI_X_M_EDGE,                    /* the M button's edge over its shape */
    UI_X_TILE_EDGE,                 /* a tile's edge over the tile */
    UI_X_PATH_EDGE,                 /* the path field's edge over surface.side */
    UI_X_DOT_MIN,                   /* a minimised window's dot */
    UI_X_PLATE,                     /* a selected desktop icon's plate */
    UI_X_CUT,                       /* a cut item's icon towards its ground */
    UI_X_SHADOW,                    /* the windows', the dialogs' and the taskbar's shadow */
    UI_X_COUNT
};

struct ui_palette {
    uint32_t rgb[UI_C_COUNT];       /* 0xRRGGBB */
    uint8_t alpha[UI_C_COUNT];      /* 255: opaque */
    uint16_t mix[UI_X_COUNT];       /* 1.6a S4b: of 256 */
    uint32_t edge;                  /* 1.6a S4b: the colour of the three edges above */
    uint32_t label_shadow;          /* 1.6a S4b: under the desktop icons' names */
    bool light;                     /* 1.6a S4b: the Light theme */
};

extern const struct ui_palette ui_palette_dark;
extern const struct ui_palette ui_palette_light;    /* 1.6a S4b: tokens_light.h's values */
extern struct ui_palette ui_theme_cur;

static inline uint32_t ui_mixv(enum ui_mix_token t)
{
    return ui_theme_cur.mix[t];
}

/* 1.6a S4b: while on, ui_rgb gives Dark's colours if the palette in use is
 * light: a colour icon on a slate tile, dark in both themes (ui_window.c).
 * No effect with a palette that is not light. */
void ui_theme_on_slate(bool on);

static inline uint32_t ui_col(enum ui_colour_token t)
{
    return ui_theme_cur.rgb[t];
}

static inline uint32_t ui_col_alpha(enum ui_colour_token t)
{
    return ui_theme_cur.alpha[t];
}

bool ui_theme_set(const struct ui_palette *p);

/* 1.6a S4c-2 (R-25): the eight accents in settings_core.h's order (Blue,
 * Teal, Green, Amber, Orange, Rose, Purple, Slate), each seven colours per
 * theme (the Design Guide, section 19): accent, accent.hover,
 * accent.pressed, surface.hover, text.selected, row.sel, cell.sel. Blue's
 * are the two palettes' own. ui_theme_accent writes accent `a`'s seven for
 * the theme of the palette in use into it (after ui_theme_set, which gives
 * Blue); false and nothing changed for no such accent. */
#define UI_ACCENTS 8
#define UI_ACCENT_TOKENS 7
bool ui_theme_accent(uint32_t a);
/* Accent a's own colour in a theme (Blue's for no such accent). */
uint32_t ui_theme_accent_rgb(bool light, uint32_t a);

#define UI_TOK_TAG 0xFD000000u
#define UI_TOK(t) (UI_TOK_TAG | (uint32_t)(t))

uint32_t ui_rgb(uint32_t v);

#endif
