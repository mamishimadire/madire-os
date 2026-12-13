#ifndef MADIRE_CONSOLE_CONSOLE_H
#define MADIRE_CONSOLE_CONSOLE_H

/*
 * Interactive text console with the command shell. Normal (non-interrupt)
 * context only: the idle loop passes it the key events the 0.4 keyboard
 * driver queued.
 *
 * Once started it owns the whole 80x25 screen: its own character grid
 * (textbuf) is copied to VGA with vga_put_cell() and the hardware cursor
 * marks the edit position. Every submitted line ("madire> ...") and every
 * output line is also written to the serial log.
 */

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include "drivers/keyboard/scancode.h"
#include "kernel/memory/memory.h"

/* Checks the pure console/shell modules with known input: line editor,
 * parser, shell (echo), text grid scrolling. It does NOT test keyboard or
 * VGA hardware; those are proven by the QEMU and VirtualBox tests. */
bool console_selftest(void);

/* Clears the screen, shows the banner and the first prompt. mem is the
 * boot memory summary (used read-only by the "mem" command). */
void console_start(const struct memory_stats *mem);

bool console_active(void);

/* One key event from the keyboard queue. While a program runs in the
 * foreground (0.11, "run") or "sleep" waits (0.12) key events are ignored
 * except Ctrl+C; while "presskey" waits (0.12) the next key press ends the
 * wait and is not typed. */
void console_handle_key(const struct key_event *e);

/* 1.5 stage 7 (docs/plans/1.5.md, C8): the mouse wheel over the Console
 * window (desktop_take_wheel): `notches` up (negative, away from the user)
 * or down move the scrollback SB_WHEEL_LINES lines a notch, with the same
 * view, indicator and log lines as Shift+PgUp/PgDn's pages, and at the
 * same times (not while a program, "sleep", "cat", "cp" or "presskey"
 * has the keys). */
void console_wheel(int32_t notches);

/* 1.5 stage 15d (docs/plans/1.5.md, note (17)(c)): the Console window's
 * Paste: the n characters (the text clipboard's first line, printable
 * only: the caller's) typed into the line being edited, as the keys would
 * type them, never Enter, until the line is full; never logged (keylog
 * included: they never pass the keyboard queue). Nothing while a program,
 * "sleep", "cat", "cp" or "presskey" has the keys. The characters typed. */
uint32_t console_paste(const char *text, uint32_t n);

/* 0.11: called from the idle loop (thread 0) on every pass: collects the
 * foreground program once it has ended (its end line, then the prompt)
 * and any background program that has ended (its end line in the serial
 * log and dmesg only). */
void console_poll(void);

/* 0.11 stage 5: queues cleaned output from the calling process. Foreground
 * output waits for room; background output is accepted for serial only. */
size_t console_program_write(int32_t pid, const uint8_t *text, size_t len);

#endif
