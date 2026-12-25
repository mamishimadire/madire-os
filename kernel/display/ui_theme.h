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
 *     palette in use is left as it was. No kernel caller in 1.6a S4a.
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

struct ui_palette {
    uint32_t rgb[UI_C_COUNT];       /* 0xRRGGBB */
    uint8_t alpha[UI_C_COUNT];      /* 255: opaque */
};

extern const struct ui_palette ui_palette_dark;
extern struct ui_palette ui_theme_cur;

static inline uint32_t ui_col(enum ui_colour_token t)
{
    return ui_theme_cur.rgb[t];
}

static inline uint32_t ui_col_alpha(enum ui_colour_token t)
{
    return ui_theme_cur.alpha[t];
}

bool ui_theme_set(const struct ui_palette *p);

#define UI_TOK_TAG 0xFD000000u
#define UI_TOK(t) (UI_TOK_TAG | (uint32_t)(t))

uint32_t ui_rgb(uint32_t v);

#endif
