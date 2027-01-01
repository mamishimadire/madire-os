#ifndef MADIRE_DISPLAY_DESKTOP_H
#define MADIRE_DISPLAY_DESKTOP_H

/*
 * The desktop, the kernel side (1.3 stage 3; docs/plans/1.3.md, C1, C4, C6;
 * the pictures are desktop_core.h's, the composition compositor.h's). In
 * stage 3 only on a boot with the test option test=desktop (test ISOs; the
 * real ISO and every other boot are as in 1.2): at System ready, if the
 * console is offered and is on the framebuffer, the desktop takes the
 * screen from the console (since stage 4b: the console moves into the
 * Console window, fbcon_window) and the compositor owns the back
 * buffer: the background (the wallpaper with the M logo alone, at the
 * splash's place: the owner's decision in stage 3b), the taskbar with the M button
 * (drawn, its normal state only) and the clock, and the pointer from the
 * first mouse packet on (the 1.2 save-under overlay on the framebuffer).
 *
 * In stage 3 any key handed the screen back to 1.2's full-screen console;
 * stage 4b's Console window replaces this (below). A panic draws 1.2's
 * full-screen crash screen (fbcon, docs/plans/1.3.md, C3).
 *
 * The background cache: slot 506's third area (VM_DESKTOP_BASE), planned
 * and mapped once when the desktop starts, never freed; when it does not
 * fit the share (desktop_core.h), or with the test option desktopnocache,
 * the background is drawn again for each damaged rectangle. The clock is
 * read from the CMOS clock once per second of uptime and redrawn when its
 * text changes.
 *
 * Logged (serial and dmesg): the "Desktop: ..." lines when it starts, and
 * when a key closes it. On a test boot (every boot with test=desktop in
 * stage 3) each composed frame is followed by the marker "display: frame
 * N" and "desktop: clock HH:MM" (the clock it shows). With the test option
 * desktoplog, also "desktop: composed ..." per frame (serial only).
 *
 * 1.3 stage 4a: windows (ui_window.h): the window manager (z-order, focus,
 * the drag by the title bar, the close button, Esc), composed between the
 * background and the taskbar. Each window's surface lies in slot 506's
 * third area after the background cache, in the fixed order Console,
 * About, planned when the desktop starts and mapped only if it still fits
 * the share (desktop_core.h); the Console window's surface is planned and
 * mapped already, though only stage 4b draws that window. A window with no
 * surface (or with the test option desktopnosurface) is painted into the
 * back buffer during composition, clipped to the damaged rectangle
 * (docs/plans/1.3.md, C4, A1). The About window (ui_about.h) opens only
 * with the test option desktopabout, at the start (stage 5's menus will
 * open it). With the About window focused, Esc closes it and every other
 * key does nothing. With desktoplog, also "desktop: ..." lines
 * for each window opened (with its rectangle), raised, focused (or none),
 * dragged (its rectangle when the button is released), closed and each
 * close button state, and the About window's values in full.
 *
 * 1.3 stage 4b: the Console window (docs/plans/1.3.md, C2; decision 5;
 * ui_console.h): the console's 80 x 25 grid at the screen's scale, titled
 * "Console". With no window focused any key opens it (or shows it again)
 * and focuses it, and is not typed (decision 7, as amended in 3b); the
 * first such key starts the console, as at System ready in 1.2 ("Desktop:
 * a key opened the Console window (the key is not typed)" each time; since
 * 1.6 stage 2 only Ctrl+Alt+T does, logged "Desktop: Ctrl+Alt+T opened
 * the Console window" or "... showed the Console window": a key with no
 * window focused goes to the desktop's icons, deskkeys_route). With
 * it focused every key goes to the console unchanged, Esc included. Its
 * close button hides it: the shell session goes on, its surface keeps the
 * grid, and opening it again shows the same content and cursor (the window
 * placed as any window that opens). Without a surface (desktopnosurface,
 * or no room in the share) the compositor paints it from vga_shadow.
 *
 * 1.3 stage 4b, the frame log: a frame's marker and clock line are logged
 * only once settled, when no mouse byte waits after the composition (the
 * driver's counts: every byte queued decoded into a packet or counted
 * bad); frames composed meanwhile are counted, so N may jump, and the
 * marker of the last one comes with the first settled pass of the idle
 * loop. With desktoplog, when more than one frame was composed since the
 * last marker, one report-only line before it: "desktop: burst: <n>
 * frames composed (frames <a> to <b>), the longest composition <us> us
 * (...)".
 *
 * 1.3 stage 5: the menus and the Restart dialog (ui_menus.h, ui_menu.h,
 * ui_dialog.h; docs/plans/1.3.md, C5, decisions 9 and 20): the M button
 * (hover, pressed, open) and the M menu (About, Console, Restart), the
 * desktop menu on a right click (Open Console, About Madire OS), the
 * Restart dialog (Cancel, Restart), and the Super key, which toggles the
 * M menu from anywhere and never reaches a window. They are painted above
 * everything else, into the back buffer during composition. A row that
 * opens the About window logs its values ("desktop: about ..."); one that
 * opens the Console window logs "Desktop: a menu opened the Console
 * window", and the console starts if it is not running. Restart in the
 * dialog logs "Desktop: Restart chosen in the power dialog: restarting"
 * and takes the existing reset path (kernel/arch/x86/reset.c, as the
 * shell's reboot). With desktoplog, also a line for each change: "desktop:
 * menu <M|desktop> opened|closed|...", "desktop: M button: <state>",
 * "desktop: dialog Power ...". desktopabout stays a test option.
 * 1.5 stage 6 (docs/plans/1.5.md, C3): the M menu's Restart row is
 * Power..., which opens the power dialog (Cancel, Restart, Shut down); Shut
 * down logs "Desktop: Shut down chosen in the power dialog: shutting down"
 * and takes power.h's path (the save in Disk mode, the ACPI power-off, or
 * the fallback screen).
 *
 * 1.3 stage 8, the switch (docs/plans/1.3.md, decision 6; the stage 8
 * decisions D1 and D2): the desktop also shows on the default path, a boot
 * with no test= option whose splash is still showing at the first pass of
 * the idle loop after System ready (desktop_start_default). A key queued
 * by then decides first: Esc keeps 1.2's path (the splash closes and the
 * text boot screen shows, nothing opens); any other key starts the desktop
 * and then opens the Console window (not typed; since 1.6 stage 2 the
 * desktop takes that key as any other: type-to-select or nothing, and
 * Ctrl+Alt+T opens the Console window). `verbose`, a FAILED status
 * line, a console not offered and every boot without the splash keep 1.2's
 * full-screen console, with no "Desktop:" line (the refusals are logged on
 * test=desktop boots only). The splash hands the screen over (splash.h):
 * the M stays still and only the splash's text disappears. On the default
 * path the "Desktop: shown ..." line ends "(the default path, 1.3 stage
 * 8)", the pointer is turned on ("Desktop: the pointer shown ...",
 * pointer.h), and the frame markers and clock lines come only with
 * desktoplog; with desktoplog the splash's ready state is also held 3 s
 * before the cut, after its own marker ("display: frame N", then "desktop:
 * hold N over: ...").
 */

#include <stdbool.h>
#include <stdint.h>

/* The boot options: test=desktop (`wanted`), no test= option at all
 * (`default_path`, 1.3 stage 8), desktoplog, desktopnocache;
 * 1.3 stage 4a: desktopnosurface, desktopabout; 1.3 stage 4b: desktoppanic
 * (test-only: once a key has opened the Console window and its frame is
 * logged, "Desktop fault test: ..." and a deliberate panic through the
 * normal panic path; the crash screen is 1.2's full-screen one, C3). */
void desktop_options(bool wanted, bool default_path, bool log, bool nocache, bool nosurface, bool about,
                     bool panic_test);

/* 1.5 stage 12 (docs/plans/1.5.md, C5): livehome (Live mode's home folders
 * made when a test=desktop desktop starts, as on the default path),
 * filesnomem and filesfill (files_app.h's test options); 1.6a S3c:
 * test=move-hold (files_app.h); 1.6a D1 (review F1): deskfail, on a
 * test=desktop boot only (files_app.h); 1.6a S4c-2 (R2, V3): stophold and savehold,
 * the same. */
void desktop_files_options(bool livehome, bool nomem, bool fill, bool movehold, bool deskfail, bool stophold,
                           bool savehold);

/* 1.6a R0 (docs/plans/1.6.md, the R0 row): test=perf, a test option (the
 * desktop is then wanted as with test=desktop): once the desktop's first
 * frame is composed, the perf probe (perf_probe.h) runs once and logs its
 * "perf: ..." lines. Never on a boot without test=perf. */
void desktop_perf_option(bool on);

/* 1.6a R4-2 (frosted glass, R-11 and R-13): the test options glass=subtle,
 * glass=strong and glass=off (test=desktop boots only; kernel.c passes
 * false otherwise): the strength every translucent surface is mixed at
 * over the wallpaper's frosted copy (Subtle 0.86, Strong 0.625; Medium
 * 0.72 without one), or opaque (off). glass=nomem: the copy refused as
 * when it does not fit ("frosted copy off", the plain wallpaper seen
 * through instead). */
void desktop_glass_option(bool subtle, bool strong, bool off, bool nomem);

/* 1.6a S4b (the theme: Dark, the default, or Light; the Design Guide,
 * section 19): desktop_theme_option before the desktop starts (kernel.c:
 * theme=light on test=desktop boots only). desktop_theme_set (the
 * Console's "theme" command) asks for a theme and answers false, changing
 * nothing, while the desktop is not shown; the next desktop_poll draws it.
 * desktop_theme_light: whether Light was asked for last. 1.6a S4c-2 (C4):
 * the change is saved with Settings' (files_app.h); desktop_theme_kept:
 * whether the next start will show this theme too (not in Live mode, nor
 * when it could not be saved). theme=light and glass= are laid over the
 * saved settings of a test boot and never saved. */
void desktop_theme_option(bool light);
bool desktop_theme_set(bool light);
bool desktop_theme_light(void);
bool desktop_theme_kept(void);

/* 1.6a R4-3: the test options mpanel=small and mpanel=large (size 0 and 2;
 * 1 Medium, the default; test=desktop boots only) and search=nomem (the
 * search queries' state page refused: search off, the field hidden). */
void desktop_mpanel_option(int size, bool search_nomem);

/* 1.6a R3-1c: the taskbar clock held at its first read for the whole boot
 * when desktop_clock_held (desktop_core.h) says so for a desktop test boot
 * (test=desktop or test=perf) and the option clockrun; returned, for the
 * file clock (vfs_clock_hold). Logged once, at the first read: "desktop:
 * the clock held at HH:MM, file times at the RTC's read at boot (a test
 * boot; clockrun lets them run)" (the filesystem's own boot line still says
 * "plus uptime": it is logged for every boot). Never held on the default
 * path or any other boot. */
bool desktop_clock_hold(bool desktop_test, bool clockrun);

/* 1.3 stage 4a: the About window's values the desktop cannot read itself:
 * the boot loader's name (Multiboot's, or none) and the usable memory in
 * MB (the boot's "Memory: ... MB usable" figure). */
void desktop_about_info(const char *loader, uint32_t usable_mb);

/* At System ready, after its line: starts the desktop if wanted (above).
 * True if it shows. */
bool desktop_start(bool console_offered);
/* 1.3 stage 8: the default path (`default_path` above: no test= option),
 * at the first pass of the idle loop, unless the first key press queued
 * by then is Esc: starts the desktop if the console is offered and the
 * splash is still showing, taking the screen from it (above). False,
 * silently, otherwise. */
bool desktop_start_default(bool console_offered);

bool desktop_showing(void);

/* Thread 0's idle loop, after pointer_poll(): the clock, then one
 * composition of whatever is damaged. */
void desktop_poll(void);

/* 1.3 stage 4a: each mouse packet, after its move: the pointer's (clamped)
 * hot spot, the left button pressed or released in it; 1.3 stage 5: the
 * right button pressed in it (the menus first, ui_menus.h); 1.5 stage 7:
 * the middle button pressed in it (decoded and passed on; nothing uses it
 * yet: S8's taskbar buttons close a window on it). */
void desktop_pointer(int32_t x, int32_t y, bool left_down, bool left_up, bool right_down, bool middle_down);

/* 1.5 stage 7 (docs/plans/1.5.md, C8): a packet's wheel notches (negative
 * up, away from the user) at the pointer's hot spot, after desktop_pointer.
 * Over the Console window's body (the window at that point, from the top
 * down), with no menu or dialog open, the notches are kept for the idle
 * loop (desktop_take_wheel), which scrolls the console's scrollback 3
 * lines a notch (console_wheel); anywhere else they are ignored. The first
 * notch of the boot logs "Desktop: the wheel's first notch: <+-n> at (x,
 * y), <over the Console window|not over the Console window|a menu or
 * dialog is open>"; with
 * desktoplog each packet logs "desktop: wheel <+-n> over the Console
 * window" or "desktop: wheel <+-n> ignored (<why>)". */
void desktop_wheel(int32_t x, int32_t y, int32_t notches);

/* 1.5 stage 7: the notches kept since the last call (0: none), cleared. */
int32_t desktop_take_wheel(void);

/* 1.3 stage 5: true once after a menu row chosen with the pointer opened
 * the Console window (the idle loop then starts the console if it is not
 * running). */
bool desktop_take_console(void);

/* 1.3 stage 4b (replacing stage 4a's desktop_key and stage 3's
 * desktop_close_key): every key event while the desktop shows, pressed or
 * released (1.3 stage 5: its key code, read by the menus and the dialog
 * first, ui_menus.h; then ui_wm_key): DESKTOP_KEY_OPENED: the Console window
 * opened or shown (start the console if it is not running; the key is not
 * typed; since 1.6 stage 2 only by Ctrl+Alt+T); DESKTOP_KEY_CONSOLE: the
 * console takes the key; DESKTOP_KEY_TAKEN: nothing more to do. */
enum desktop_key_route { DESKTOP_KEY_TAKEN, DESKTOP_KEY_OPENED, DESKTOP_KEY_CONSOLE };
/* 1.5 stage 8: `flags`, the event's KEY_SHIFT / KEY_CTRL / KEY_ALT
 * (drivers/keyboard/scancode.h): with no menu or dialog open, Tab pressed
 * with Alt held (no Ctrl) is Alt+Tab (with Shift: back): the taskbar's
 * ring moves (ui_window.h); while a window is marked, the Tab's release is
 * taken, Alt's release chooses it and Esc cancels. None of these keys
 * reaches the console; plain Tab does, as before. 1.5 stage 9b: `ascii`,
 * the event's character; before everything else the Super key and the
 * window shortcuts (deskkeys_core.h): the Super key opens the M menu on
 * its release when no other key or mouse button came while it was held;
 * Super+Up, Down, Left, Right, D, M, Shift+M, Pause and Alt+F4 act on the
 * windows (ui_window.h's ui_wm_shortcut; Super+Pause opens About), an open
 * menu closed first; none of these keys reaches the console. */
enum desktop_key_route desktop_key(uint8_t keycode, char ascii, bool pressed, uint8_t flags);

#endif
