/*
 * The run-time colour table (1.6a stage 4a); see ui_theme.h.
 */
#include "kernel/display/ui_theme.h"
#include "kernel/display/tokens.h"
#include "kernel/display/ui_widget.h"

_Static_assert(UI_C_COUNT == 41, "one token id per tokens.h define");     /* 1.6a R3: 27 -> 41 */
_Static_assert((UI_TOK_TAG & 0xFFFFFFu) == 0 && UI_TOK_TAG != UI_COLOUR_NONE && UI_TOK_TAG != UI_COLOUR_UNSET,
               "a token reference is neither a colour nor a sentinel");

#define UI_THEME_DARK_INIT {                                                    \
    {                                                                           \
        [UI_C_BG_DEEP] = UI_BG_DEEP,                                            \
        [UI_C_BG_BASE] = UI_BG_BASE,                                            \
        [UI_C_BG_LOW] = UI_BG_LOW,                                              \
        [UI_C_SURFACE] = UI_SURFACE,                                            \
        [UI_C_SURFACE_BAR] = UI_SURFACE_BAR,                                    \
        [UI_C_SURFACE_WINDOW] = UI_SURFACE_WINDOW,                              \
        [UI_C_SURFACE_ACTIVE] = UI_SURFACE_ACTIVE,                              \
        [UI_C_BORDER] = UI_BORDER,                                              \
        [UI_C_ACCENT] = UI_ACCENT,                                              \
        [UI_C_ACCENT_GLOW] = UI_ACCENT_GLOW,                                    \
        [UI_C_ACCENT_LIGHT] = UI_ACCENT_LIGHT,                                  \
        [UI_C_ACCENT_DEEP] = UI_ACCENT_DEEP,                                    \
        [UI_C_GLOW_HOT] = UI_GLOW_HOT,                                          \
        [UI_C_TEXT] = UI_TEXT,                                                  \
        [UI_C_TEXT_MUTED] = UI_TEXT_MUTED,                                      \
        [UI_C_DANGER] = UI_DANGER,                                              \
        [UI_C_SUCCESS] = UI_SUCCESS,                                            \
        [UI_C_WARNING] = UI_WARNING,                                            \
        [UI_C_BORDER_WINDOW] = UI_BORDER_WINDOW,                                \
        [UI_C_BORDER_INACTIVE] = UI_BORDER_INACTIVE,                            \
        [UI_C_BORDER_PANEL] = UI_BORDER_PANEL,                                  \
        [UI_C_SURFACE_BAR_EDGE] = UI_SURFACE_BAR_EDGE,                          \
        [UI_C_DANGER_PRESSED] = UI_DANGER_PRESSED,                              \
        [UI_C_TEXT_ON_ACCENT] = UI_TEXT_ON_ACCENT,                              \
        [UI_C_ACCENT_HOVER] = UI_ACCENT_HOVER,                                  \
        [UI_C_ACCENT_PRESSED] = UI_ACCENT_PRESSED,                              \
        [UI_C_SURFACE_HOVER] = UI_SURFACE_HOVER,                                \
        [UI_C_TEXT_MUTED2] = UI_TEXT_MUTED2,                                    \
        [UI_C_ACCENT_2] = UI_ACCENT_2,                                          \
        [UI_C_TEXT_SELECTED] = UI_TEXT_SELECTED,                                \
        [UI_C_SURFACE_SIDE] = UI_SURFACE_SIDE,                                  \
        [UI_C_SWITCH_OFF] = UI_SWITCH_OFF,                                      \
        [UI_C_DISABLED] = UI_DISABLED,                                          \
        [UI_C_TEXT_ON_DANGER] = UI_TEXT_ON_DANGER,                              \
        [UI_C_DANGER_TEXT] = UI_DANGER_TEXT,                                    \
        [UI_C_ICON_TINT_FOLDER] = UI_ICON_TINT_FOLDER,                          \
        [UI_C_ICON_TINT_HOME] = UI_ICON_TINT_HOME,                              \
        [UI_C_ICON_TINT_TRASH] = UI_ICON_TINT_TRASH,                            \
        [UI_C_ICON_TINT_PAGE] = UI_ICON_TINT_PAGE,                              \
        [UI_C_ROW_SEL] = UI_ROW_SEL,                                            \
        [UI_C_CELL_SEL] = UI_CELL_SEL,                                          \
    },                                                                          \
    { [0 ... UI_C_COUNT - 1] = 255 },                                           \
}

const struct ui_palette ui_palette_dark = UI_THEME_DARK_INIT;
struct ui_palette ui_theme_cur = UI_THEME_DARK_INIT;

bool ui_theme_set(const struct ui_palette *p)
{
    if (!p)
        return false;
    for (int i = 0; i < UI_C_COUNT; i++) {
        ui_theme_cur.rgb[i] = p->rgb[i];
        ui_theme_cur.alpha[i] = p->alpha[i];
    }
    return true;
}

uint32_t ui_rgb(uint32_t v)
{
    if ((v & 0xFF000000u) != UI_TOK_TAG)
        return v;
    uint32_t t = v & 0xFFFFFFu;
    if (t >= UI_C_COUNT)
        return UI_COLOUR_UNSET;
    return ui_theme_cur.rgb[t];
}
