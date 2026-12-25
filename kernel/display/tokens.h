#ifndef MADIRE_DISPLAY_TOKENS_H
#define MADIRE_DISPLAY_TOKENS_H

/*
 * The Madire Design Guide's colour tokens (docs/design/design-guide.md,
 * section 2: the adopted column of its colour tables, v0.1, v0.2, 1.3
 * stage 5 and, since 1.6a R3, the Dark palette v2 (v0.3), whose values
 * replace the earlier tables' where a token is in both), as
 * 0xRRGGBB (1.3 stage 2). One define per token: `a.b.c` is UI_A_B_C. Part
 * static checks that this file equals the guide's tables exactly. The
 * colour constants of wallpaper_core.h and pointer_core.h keep the 1.2
 * tables' values (1.6a R3, the owner's go: the splash and the pointer
 * unchanged), checked against those tables.
 */

/* v0.1 (those the v0.3 table replaces: below) */
#define UI_BG_DEEP          0x011239u
#define UI_BG_BASE          0x012060u
#define UI_BG_LOW           0x011A4Cu
#define UI_SURFACE          0x0C182Au
#define UI_SURFACE_BAR      0x081123u
#define UI_SURFACE_ACTIVE   0x112447u
#define UI_ACCENT_GLOW      0x029FF8u
#define UI_ACCENT_LIGHT     0x64F2F9u
#define UI_ACCENT_DEEP      0x023CA1u
#define UI_GLOW_HOT         0xFDFCFDu
#define UI_DANGER           0xF05252u
#define UI_SUCCESS          0x22C55Eu
#define UI_WARNING          0xF5A524u

/* v0.2 */
#define UI_BORDER_WINDOW    0x193050u
#define UI_BORDER_INACTIVE  0x171F37u
#define UI_BORDER_PANEL     0x182336u
#define UI_SURFACE_BAR_EDGE 0x14213Fu
#define UI_DANGER_PRESSED   0xC04141u

/* The Dark palette v2 (v0.3, 1.6a R3): the concept's values, the tokens
 * derived from them again (accent.hover, accent.pressed x 0.75,
 * surface.hover, row.sel, cell.sel) and the new tokens. */
#define UI_SURFACE_WINDOW   0x111B2Eu
#define UI_BORDER           0x22304Au
#define UI_ACCENT           0x1E90FFu
#define UI_TEXT             0xE6EDF3u
#define UI_TEXT_MUTED       0x9AA9C0u
#define UI_TEXT_ON_ACCENT   0x04121Fu
#define UI_ACCENT_HOVER     0x56ABFFu
#define UI_ACCENT_PRESSED   0x166CBFu
#define UI_SURFACE_HOVER    0x143F75u
#define UI_TEXT_MUTED2      0x8B9BB4u
#define UI_ACCENT_2         0x22D3EEu
#define UI_TEXT_SELECTED    0x5CB8FFu
#define UI_SURFACE_SIDE     0x0D1626u
#define UI_SWITCH_OFF       0x5B6B84u
#define UI_DISABLED         0x5B6B84u
#define UI_TEXT_ON_DANGER   0xFFFFFFu
#define UI_DANGER_TEXT      0xF36D6Du
#define UI_ICON_TINT_FOLDER 0x3BA7FFu   /* icon.tint.*: UI_ICON_* name icons (ui_icon.h) */
#define UI_ICON_TINT_HOME   0x22D3EEu
#define UI_ICON_TINT_TRASH  0x8B9BB4u
#define UI_ICON_TINT_PAGE   0xC9D4E3u
#define UI_ROW_SEL          0x102B4Cu
#define UI_CELL_SEL         0x133257u

#endif
