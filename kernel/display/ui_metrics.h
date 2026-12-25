#ifndef MADIRE_DISPLAY_UI_METRICS_H
#define MADIRE_DISPLAY_UI_METRICS_H

/*
 * The spacing and radius tokens (1.6a R3; docs/plans/1.6.md, C7.3; the
 * Design Guide v0.3, section 4), in dp (ui_px(dp, s) gives pixels). Part
 * 10 checks every define here against section 4 (tests/desktop_ref.py
 * --metrics): the spacing tokens against its "Spacing tokens" list, the
 * radius tokens against its "Radius tokens" list (one define per entry,
 * the same value), and the named sizes against the sentence that names
 * them. Drawing code that R3 changed takes its numbers from here; older
 * code keeps its literals until it is changed.
 */

/* Spacing tokens: 4, 8, 12, 16, 24, 32, 48 dp. */
#define UI_SPACE_4   4
#define UI_SPACE_8   8
#define UI_SPACE_12  12
#define UI_SPACE_16  16
#define UI_SPACE_24  24
#define UI_SPACE_32  32
#define UI_SPACE_48  48

/* Radius tokens (section 4, "Corners"). */
#define UI_RADIUS_GRID_TILE   20    /* App grid tiles */
#define UI_RADIUS_PANEL       18    /* the M panel and Quick settings */
#define UI_RADIUS_CARD        16    /* the taskbar and cards */
#define UI_RADIUS_WINDOW      14    /* windows and dialogs */
#define UI_RADIUS_M_BUTTON    12    /* the M button and Quick settings tiles */
#define UI_RADIUS_PLATE       10    /* the desktop icon plate and the status button */
#define UI_RADIUS_TASK_TILE   9     /* taskbar tiles */
#define UI_RADIUS_BUTTON      8     /* buttons, fields and the path bar */
#define UI_RADIUS_ROW         7     /* list and sidebar rows */
#define UI_RADIUS_SEGMENT     6     /* segments and tooltips */

/* Named sizes (section 4, "Windows"): the title bar, its buttons and their
 * icons, the integrated header. */
#define UI_WINDOW_TITLE_H     32
#define UI_WINDOW_BUTTON_W    40
#define UI_WINDOW_BUTTON_ICON 12
#define UI_HEADER_H           48

#endif
