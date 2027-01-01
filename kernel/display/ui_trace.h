#ifndef MADIRE_DISPLAY_UI_TRACE_H
#define MADIRE_DISPLAY_UI_TRACE_H

/*
 * The colour pairs the toolkit draws (1.3 stage 4a), for part static's
 * contrast check (tests/desktop_ref.py --contrast; the Design Guide,
 * section 12). Only a host tool built with -DUI_TRACE (tests/desktopdump.c)
 * defines ui_trace() and records them; everywhere else, the kernel
 * included, the hook is no code at all.
 *
 * Recorded, as (kind, foreground, background), each 0xRRGGBB:
 *   - UI_TRACE_TEXT: every pixel ui_text() sets, and every pixel a capsule
 *     text line (wp_line_draw: the About window's wordmark) paints, with
 *     the pixel's colour just before;
 *   - UI_TRACE_ICON: every pixel ui_icon_draw() blends, with the pixel's
 *     colour just before;
 *   - UI_TRACE_STATE: a button's fill in its hover or pressed state (a
 *     state mark), with the colour under the centre of the button's
 *     rectangle just before it is filled.
 * 1.3 stage 5: also the marks and fills of the menus, the M button and the
 * dialog:
 *   - UI_TRACE_STATE also for an `accent` selection bar (a menu row's, the
 *     M button's) and a focus ring, with the colour under the mark's
 *     centre (the ring: the middle of its top side) just before;
 *   - UI_TRACE_CARRIED_BAR: a fill that section 12 marks "fail alone",
 *     whose state an `accent` bar carries (a selected menu row, the pressed
 *     or open M button), with the colour under its centre just before;
 *   - UI_TRACE_CARRIED_POINTER: a hover fill that section 12 marks "fail
 *     alone", whose state the pointer over it shows (the M button's hover,
 *     the dialog's Cancel on hover), likewise.
 * 1.6a R1 (decision Q6):
 *   - UI_TRACE_LOGO: every pixel the logo paints (wallpaper_core.h's
 *     wp_logo_paint, the M icon), in its step's colour (wp_logo_paint_smooth:
 *     in the mixed one): exempt as a logo (the guide, section 12), counted
 *     only;
 *   - UI_TRACE_EDGE: the M button's edge (white at DESKTOP_M_EDGE_ALPHA), with
 *     the colour under it: checked at >= 3:1 against the darkest
 *     backgrounds it can lie on ("logo exempt; button edge >= 3:1");
 *   - UI_TRACE_UNDER: not a pair: a translucent fill (ui_fx.h's
 *     ui_fill_alpha) tells the tool that the colour it wrote (fg) stands
 *     for its token (bg), so a mark drawn on it later is recorded on the
 *     token.
 * 1.6a R3 (the owner's icon rule: every icon >= 3:1 on every background):
 *   - UI_TRACE_CUT: a cut item's icon on the desktop (ui_cicon_draw_on_dim),
 *     each colour already mixed towards the background, against the same
 *     background (or its mixed trace colour): no token, so checked at
 *     >= 3:1 as computed.
 * 1.6a R4-2c (R-12: every taskbar tile's 1 dp white edge at 0.40):
 *   - UI_TRACE_TILE_MARK: not a pair: fg 1 before a tile's edge is drawn,
 *     0 after it; the tool records the UI_TRACE_EDGE pairs in between as
 *   - UI_TRACE_TILE_EDGE: a tile's edge, white over the tile's fill (or
 *     its smooth rim), checked as the edge's colour against the taskbar.
 */

#include <stdint.h>

enum { UI_TRACE_TEXT, UI_TRACE_ICON, UI_TRACE_STATE, UI_TRACE_CARRIED_BAR, UI_TRACE_CARRIED_POINTER,
       UI_TRACE_LOGO, UI_TRACE_EDGE, UI_TRACE_UNDER, UI_TRACE_CUT, UI_TRACE_TILE_MARK, UI_TRACE_TILE_EDGE };

#ifdef UI_TRACE
void ui_trace(int kind, uint32_t fg, uint32_t bg);
#define UI_TRACE_PAIR(kind, fg, bg) ui_trace((kind), (fg), (bg))
#else
#define UI_TRACE_PAIR(kind, fg, bg) ((void)0)
#endif

#endif
