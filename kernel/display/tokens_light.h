#ifndef MADIRE_DISPLAY_TOKENS_LIGHT_H
#define MADIRE_DISPLAY_TOKENS_LIGHT_H

/*
 * The Light palette v2 (1.6a S4b; the Madire Design Guide, section 19), as
 * 0xRRGGBB: one define per token of tokens.h, in its order, UI_LIGHT_A_B_C
 * for `a.b.c`. Part 11 checks that this file equals section 19's table
 * exactly. Used only by ui_theme.c (ui_palette_light).
 */

#define UI_LIGHT_BG_DEEP          0xF4F8FDu
#define UI_LIGHT_BG_BASE          0xE3EDF9u
#define UI_LIGHT_BG_LOW           0xD3E1F2u
#define UI_LIGHT_SURFACE          0xFFFFFFu
#define UI_LIGHT_SURFACE_BAR      0xF3F7FCu
#define UI_LIGHT_SURFACE_ACTIVE   0xDDE9F8u
#define UI_LIGHT_ACCENT_GLOW      0x029FF8u
#define UI_LIGHT_ACCENT_LIGHT     0x0E6F86u
#define UI_LIGHT_ACCENT_DEEP      0x023CA1u
#define UI_LIGHT_GLOW_HOT         0xFDFCFDu
#define UI_LIGHT_DANGER           0xD92D2Du
#define UI_LIGHT_SUCCESS          0x15803Du
#define UI_LIGHT_WARNING          0x9A5B00u
#define UI_LIGHT_BORDER_WINDOW    0xB4C4DAu
#define UI_LIGHT_BORDER_INACTIVE  0xCBD6E5u
#define UI_LIGHT_BORDER_PANEL     0xBFCDE0u
#define UI_LIGHT_SURFACE_BAR_EDGE 0xC3D0E2u
#define UI_LIGHT_DANGER_PRESSED   0xAD2424u
#define UI_LIGHT_SURFACE_WINDOW   0xF8FAFDu
#define UI_LIGHT_BORDER           0xCDD8E6u
#define UI_LIGHT_ACCENT           0x0F62C4u
#define UI_LIGHT_TEXT             0x0F1B2Du
#define UI_LIGHT_TEXT_MUTED       0x45566Fu
#define UI_LIGHT_TEXT_ON_ACCENT   0xFFFFFFu
#define UI_LIGHT_ACCENT_HOVER     0x0D56ACu
#define UI_LIGHT_ACCENT_PRESSED   0x4A93E6u
#define UI_LIGHT_SURFACE_HOVER    0xC3D8F1u
#define UI_LIGHT_TEXT_MUTED2      0x50617Au
#define UI_LIGHT_ACCENT_2         0x075A6Eu
#define UI_LIGHT_TEXT_SELECTED    0x0A4FA3u
#define UI_LIGHT_SURFACE_SIDE     0xEBF1F9u
#define UI_LIGHT_SWITCH_OFF       0x6B7B93u
#define UI_LIGHT_DISABLED         0x8090A5u
#define UI_LIGHT_TEXT_ON_DANGER   0xFFFFFFu
#define UI_LIGHT_DANGER_TEXT      0xB42318u
#define UI_LIGHT_ICON_TINT_FOLDER 0x1263BEu
#define UI_LIGHT_ICON_TINT_HOME   0x0B6E86u
#define UI_LIGHT_ICON_TINT_TRASH  0x50617Au
#define UI_LIGHT_ICON_TINT_PAGE   0x33445Cu
#define UI_LIGHT_ROW_SEL          0xD0DFF2u
#define UI_LIGHT_CELL_SEL         0xD2E1F3u

#endif
