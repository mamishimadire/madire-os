/*
 * The run-time colour table (1.6a stage 4a); see ui_theme.h.
 */
#include "kernel/display/ui_theme.h"
#include "kernel/display/tokens.h"
#include "kernel/display/tokens_light.h"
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
    {                                                                           \
        [UI_X_M_EDGE] = 102,        /* white at 0.40 (R-12), the three edges */ \
        [UI_X_TILE_EDGE] = 102,                                                 \
        [UI_X_PATH_EDGE] = 102,                                                 \
        [UI_X_DOT_MIN] = 128,       /* half strength */                         \
        [UI_X_PLATE] = 72,          /* 0.28 */                                  \
        [UI_X_CUT] = 77,            /* the icon at 0.70 */                      \
        [UI_X_SHADOW] = 102,        /* 0.40 */                                  \
    },                                                                          \
    0xFFFFFFu, 0x000000u, false,                                                \
}

const struct ui_palette ui_palette_dark = UI_THEME_DARK_INIT;
struct ui_palette ui_theme_cur = UI_THEME_DARK_INIT;

/* 1.6a S4b: the Light palette v2 (the Design Guide, section 19). */
const struct ui_palette ui_palette_light = {
    {
        [UI_C_BG_DEEP] = UI_LIGHT_BG_DEEP,
        [UI_C_BG_BASE] = UI_LIGHT_BG_BASE,
        [UI_C_BG_LOW] = UI_LIGHT_BG_LOW,
        [UI_C_SURFACE] = UI_LIGHT_SURFACE,
        [UI_C_SURFACE_BAR] = UI_LIGHT_SURFACE_BAR,
        [UI_C_SURFACE_ACTIVE] = UI_LIGHT_SURFACE_ACTIVE,
        [UI_C_ACCENT_GLOW] = UI_LIGHT_ACCENT_GLOW,
        [UI_C_ACCENT_LIGHT] = UI_LIGHT_ACCENT_LIGHT,
        [UI_C_ACCENT_DEEP] = UI_LIGHT_ACCENT_DEEP,
        [UI_C_GLOW_HOT] = UI_LIGHT_GLOW_HOT,
        [UI_C_DANGER] = UI_LIGHT_DANGER,
        [UI_C_SUCCESS] = UI_LIGHT_SUCCESS,
        [UI_C_WARNING] = UI_LIGHT_WARNING,
        [UI_C_BORDER_WINDOW] = UI_LIGHT_BORDER_WINDOW,
        [UI_C_BORDER_INACTIVE] = UI_LIGHT_BORDER_INACTIVE,
        [UI_C_BORDER_PANEL] = UI_LIGHT_BORDER_PANEL,
        [UI_C_SURFACE_BAR_EDGE] = UI_LIGHT_SURFACE_BAR_EDGE,
        [UI_C_DANGER_PRESSED] = UI_LIGHT_DANGER_PRESSED,
        [UI_C_SURFACE_WINDOW] = UI_LIGHT_SURFACE_WINDOW,
        [UI_C_BORDER] = UI_LIGHT_BORDER,
        [UI_C_ACCENT] = UI_LIGHT_ACCENT,
        [UI_C_TEXT] = UI_LIGHT_TEXT,
        [UI_C_TEXT_MUTED] = UI_LIGHT_TEXT_MUTED,
        [UI_C_TEXT_ON_ACCENT] = UI_LIGHT_TEXT_ON_ACCENT,
        [UI_C_ACCENT_HOVER] = UI_LIGHT_ACCENT_HOVER,
        [UI_C_ACCENT_PRESSED] = UI_LIGHT_ACCENT_PRESSED,
        [UI_C_SURFACE_HOVER] = UI_LIGHT_SURFACE_HOVER,
        [UI_C_TEXT_MUTED2] = UI_LIGHT_TEXT_MUTED2,
        [UI_C_ACCENT_2] = UI_LIGHT_ACCENT_2,
        [UI_C_TEXT_SELECTED] = UI_LIGHT_TEXT_SELECTED,
        [UI_C_SURFACE_SIDE] = UI_LIGHT_SURFACE_SIDE,
        [UI_C_SWITCH_OFF] = UI_LIGHT_SWITCH_OFF,
        [UI_C_DISABLED] = UI_LIGHT_DISABLED,
        [UI_C_TEXT_ON_DANGER] = UI_LIGHT_TEXT_ON_DANGER,
        [UI_C_DANGER_TEXT] = UI_LIGHT_DANGER_TEXT,
        [UI_C_ICON_TINT_FOLDER] = UI_LIGHT_ICON_TINT_FOLDER,
        [UI_C_ICON_TINT_HOME] = UI_LIGHT_ICON_TINT_HOME,
        [UI_C_ICON_TINT_TRASH] = UI_LIGHT_ICON_TINT_TRASH,
        [UI_C_ICON_TINT_PAGE] = UI_LIGHT_ICON_TINT_PAGE,
        [UI_C_ROW_SEL] = UI_LIGHT_ROW_SEL,
        [UI_C_CELL_SEL] = UI_LIGHT_CELL_SEL,
    },
    { [0 ... UI_C_COUNT - 1] = 255 },
    {
        [UI_X_M_EDGE] = 128,
        [UI_X_TILE_EDGE] = 64,
        [UI_X_PATH_EDGE] = 102,
        [UI_X_DOT_MIN] = 184,
        [UI_X_PLATE] = 46,
        [UI_X_CUT] = 51,
        [UI_X_SHADOW] = 46,
    },
    UI_LIGHT_TEXT, 0xFFFFFFu, true,
};

static bool theme_on_slate;

void ui_theme_on_slate(bool on)
{
    theme_on_slate = on;
}

bool ui_theme_set(const struct ui_palette *p)
{
    if (!p)
        return false;
    for (int i = 0; i < UI_C_COUNT; i++) {
        ui_theme_cur.rgb[i] = p->rgb[i];
        ui_theme_cur.alpha[i] = p->alpha[i];
    }
    for (int i = 0; i < UI_X_COUNT; i++)
        ui_theme_cur.mix[i] = p->mix[i];
    ui_theme_cur.edge = p->edge;
    ui_theme_cur.label_shadow = p->label_shadow;
    ui_theme_cur.light = p->light;
    return true;
}

/* 1.6a S4c-2: the accents (the Design Guide, section 19; part static's
 * check compares this table with it). */
static const uint8_t theme_accent_tokens[UI_ACCENT_TOKENS] = {
    UI_C_ACCENT, UI_C_ACCENT_HOVER, UI_C_ACCENT_PRESSED, UI_C_SURFACE_HOVER, UI_C_TEXT_SELECTED, UI_C_ROW_SEL, UI_C_CELL_SEL
};
static const uint32_t theme_accents[2][UI_ACCENTS][UI_ACCENT_TOKENS] = {
    {
        { UI_ACCENT, UI_ACCENT_HOVER, UI_ACCENT_PRESSED, UI_SURFACE_HOVER, UI_TEXT_SELECTED, UI_ROW_SEL, UI_CELL_SEL },
        { 0x14B8A6, 0x4FCABC, 0x0D786C, 0x12495F, 0x4FCABC, 0x0E333D, 0x123A46 },   /* Teal */
        { 0x3FB950, 0x6FCA7C, 0x297A34, 0x1C4949, 0x6FCA7C, 0x16332E, 0x1A3A35 },   /* Green */
        { 0xF0A020, 0xF4B858, 0x916013, 0x49433D, 0xF4B858, 0x362F25, 0x3D352B },   /* Amber */
        { 0xFF8A4C, 0xFFA779, 0xA15730, 0x4C3E48, 0xFFA779, 0x382B2D, 0x403134 },   /* Orange */
        { 0xFF7A90, 0xFF9BAC, 0xA74F5E, 0x4C3A59, 0xFF9BAC, 0x382839, 0x402E42 },   /* Rose */
        { 0xB08CFF, 0xC4A9FF, 0x755DAA, 0x393E75, 0xC4A9FF, 0x2A2B4D, 0x313258 },   /* Purple */
        { 0x94A9C4, 0xAFBED3, 0x5E6C7D, 0x324566, 0xAFBED3, 0x253042, 0x2B374C },   /* Slate */
    },
    {
        { UI_LIGHT_ACCENT, UI_LIGHT_ACCENT_HOVER, UI_LIGHT_ACCENT_PRESSED, UI_LIGHT_SURFACE_HOVER,
          UI_LIGHT_TEXT_SELECTED, UI_LIGHT_ROW_SEL, UI_LIGHT_CELL_SEL },
        { 0x0B6B62, 0x095D55, 0x5A9B95, 0xC1D9D9, 0x095750, 0xD0E1E7, 0xD1E3E4 },
        { 0x1B6E2E, 0x176028, 0x649C71, 0xC5DACD, 0x165A25, 0xD2E1E0, 0xD4E3DB },
        { 0x8A5200, 0x784700, 0xAF8952, 0xDFD3C3, 0x714300, 0xDFDEDB, 0xE6DED3 },
        { 0xA8430B, 0x933A09, 0xC47F59, 0xE6D0C5, 0x893609, 0xE3DCDC, 0xEBDCD5 },
        { 0xB4234A, 0x9D1E40, 0xD0748C, 0xE8C8D4, 0x931C3C, 0xE4D8E4, 0xEDD7E0 },
        { 0x6B3FC4, 0x5D37AB, 0x9D80D8, 0xD8CFF0, 0x5733A0, 0xDCDBF3, 0xE1DBF4 },
        { 0x44597A, 0x3B4D6A, 0x8290A6, 0xCFD5DF, 0x374864, 0xD7DFEA, 0xDAE0E8 },
    },
};

bool ui_theme_accent(uint32_t a)
{
    if (a >= UI_ACCENTS)
        return false;
    for (int i = 0; i < UI_ACCENT_TOKENS; i++)
        ui_theme_cur.rgb[theme_accent_tokens[i]] = theme_accents[ui_theme_cur.light ? 1 : 0][a][i];
    return true;
}

uint32_t ui_theme_accent_rgb(bool light, uint32_t a)
{
    return theme_accents[light ? 1 : 0][a < UI_ACCENTS ? a : 0][0];
}

uint32_t ui_rgb(uint32_t v)
{
    if ((v & 0xFF000000u) != UI_TOK_TAG)
        return v;
    uint32_t t = v & 0xFFFFFFu;
    if (t >= UI_C_COUNT)
        return UI_COLOUR_UNSET;
    if (theme_on_slate && ui_theme_cur.light)
        return ui_palette_dark.rgb[t];
    return ui_theme_cur.rgb[t];
}
