#!/usr/bin/env python3
"""Compares a framebuffer boot's serial log with its text twin's (1.2
stage 6; standard library only).

The twins boot the same test ISO entry on the same machine, once with
"textmode: yes" (VGA text) and once without (the framebuffer and its
console). Their serial logs must be the same apart from these allowed
differences, each named in the output:

  fb-only    lines only the framebuffer boot logs: "Display: slot 506: ...",
             "Display: console on the framebuffer: ...", and the paging
             walk-check's items for slot 506 (every "Paging check: display
             ..." line: the slot, the framebuffer, the back buffer and the
             unmapped page after each); since 1.2 stage 7 also every
             "Mouse: ..." line (the mouse starts on framebuffer boots
             only, decision 10); since 1.3 stage 3b also every
             "Desktop: ..." line (the desktop runs on framebuffer boots
             only, docs/plans/1.3.md, section G); since 1.5 stage 12 also
             the "home: Live mode: ..." line (Live mode's home folders
             are made when the desktop starts, so on framebuffer boots
             only, docs/plans/1.5.md, C5); since 1.5 stage 15b also the
             lines "Files: memory for Files and the desktop's icons ..."
             (or "Files: not enough memory for Files and the desktop's
             icons ...") and "Files: desktop: ..." (Files' memory is
             mapped and the Desktop folder read when the desktop starts,
             D1, C7); since 1.5 stage 15e also every "M panel: ..." line
             (the M panel's pins are read when the desktop starts, note
             (17)(d); run 47828472409's twin found the first); since
             1.5 stage 15f also every "Taskbar: ..." line (the taskbar's
             pins are read when the desktop starts, note (17)(e));
             since 1.6 stage 3 also the line "Files: undo history: ..."
             (the undo history's memory is mapped with Files' when the
             desktop starts, docs/plans/1.6.md, Q1; run 50171640931's
             twin found it); since 1.6a R2 also the desktop's line
             "uifont: no module ..." or "uifont: madire-ui.font ..."
             (the interface font is opened, or its absence logged, when
             the desktop starts; kernel.c's "uifont: module N is
             another ..." is not fb-only; the twins' ISO has no modules, so it
             reads "uifont: no module madire-ui.font; the bitmap font
             used"; R2's WSL pre-check twin found it); since 1.6a S4c-2
             also the line "settings: no settings file; ..." (the saved
             settings are read when the desktop starts, docs/plans/1.6.md,
             C4; the twins have no disk, so no file; S4c-2's WSL part 1
             found it);
  frames     the walk-check's free-frame items ("Paging check: PML4 frame
             (free RAM) ..." and "Paging check: page table frame (free
             RAM) ..."), one pair per page table: slot 506 adds page
             tables, so these are compared by count only (reported);
  display    the "Display: " line of what the boot loader gave (the
             framebuffer's mode, or VGA text);
  kernel-half  "Kernel half frozen: ...": the framebuffer boot's list is the
             text boot's with slot 506 added (7 entries instead of 6);
  figures    lines that are equal once every number is masked, from the
             figures slot 506 changes: those starting with "Paging",
             "Kernel heap self-test: no page leak", "Scheduler self-test:
             everything returned", "User-mode self-test: ", "Filesystem:
             budget", "Filesystem self-test: data". In these, every free-page
             figure ("free pages N", "of N free pages") must be lower by
             exactly the slot's cost (its back-buffer pages and page tables,
             from the "Display: slot 506" line), and every page-table count
             ("N page tables", "kernel page tables N", "expected N tables")
             higher by exactly its page tables;
  timing     the lines that differ between any two boots: "Diagnostic
             waits: calibrated: ..." and "Filesystem: clock: ..." (the RTC's
             time), and since 1.5 stage 3 "boot-phase: ..." (the TSC count
             and the ticks at each boot phase), equal once every number is
             masked;
  uptime     since 1.5 stage 18a, the kernel loop's serial heartbeat
             "uptime: N s" (every 5 s, serial only): how many a boot logs
             before QEMU stops depends on the host's timing (run
             48626055356's text twin logged "uptime: 5 s" when QEMU's stop
             took 6.6 s), so these lines are left out of both logs before
             the comparison and counted only (reported). Only lines that
             are exactly "uptime: " and a number and " s" are left out.

Every other line must be identical, in the same order.

    serial_twin.py TEXT_LOG FB_LOG

Prints the counts per kind, every allowed difference (both lines), every
other difference, and a last line
    TWIN_RESULT lines=<n> identical=<n> fb-only=<n> frames=<t>/<f> display=<n> kernel-half=<n> figures=<n> timing=<n> uptime=<t>/<f> other=<n> MATCH|MISMATCH
MATCH only with other=0 and the slot's cost read. Exit status 0 always:
it reports, the caller's check decides.
"""
import re
import sys

FB_ONLY = re.compile(r"^(Display: slot 506: |Display: console on the framebuffer: |Paging check: display |Mouse: |"
                     r"Desktop: |home: Live mode: |Files: memory for Files and the desktop's icons |"
                     r"Files: not enough memory for Files and the desktop's icons |Files: desktop: |M panel: |Taskbar: |"
                     r"Files: undo history: |settings: no settings file; |uifont: (no module |madire-ui\.font ))")
FRAMES = re.compile(r"^Paging check: (PML4 frame|page table frame) \(free RAM\) ")
DISPLAY = re.compile(r"^Display: (framebuffer |VGA text )")
FIGURES = re.compile(r"^(Paging|Kernel heap self-test: no page leak|Scheduler self-test: everything returned|"
                     r"User-mode self-test: |Filesystem: budget|Filesystem self-test: data)")
TIMING = re.compile(r"^(Diagnostic waits: calibrated: |Filesystem: clock: |boot-phase: )")
UPTIME = re.compile(r"^uptime: \d+ s$")
SLOT = re.compile(r"^Display: slot 506: .* back buffer at 0x[0-9a-f]+ \((\d+) pages of free RAM, pitch \d+\), (\d+) page tables$")
FREE = re.compile(r"free pages (\d+)|of (\d+) free pages")
TABLES = re.compile(r"(\d+) page tables|kernel page tables (\d+)|kernel page tables \d+ -> (\d+)|expected (\d+) tables")


def mask(line):
    return re.sub(r"\d+", "N", re.sub(r"0x[0-9a-fA-F]+", "0xH", line))


def numbers(regex, line):
    return [int(next(g for g in m.groups() if g is not None)) for m in regex.finditer(line)]


def lines(path):
    with open(path, encoding="latin-1") as f:
        return [l.rstrip("\n") for l in f]


def figures_ok(a, b, cost, tables):
    """Masked-equal, every free-page figure lower by `cost`, every page-table
    count higher by `tables`."""
    if mask(a) != mask(b) or cost is None:
        return False
    fa, fb = numbers(FREE, a), numbers(FREE, b)
    ta, tb = numbers(TABLES, a), numbers(TABLES, b)
    return (len(fa) == len(fb) and all(x - y == cost for x, y in zip(fa, fb)) and
            len(ta) == len(tb) and all(y - x == tables for x, y in zip(ta, tb)))


def main():
    if len(sys.argv) != 3:
        print(__doc__)
        return 0
    text, fb = lines(sys.argv[1]), lines(sys.argv[2])
    t_uptime = [l for l in text if UPTIME.match(l)]
    f_uptime = [l for l in fb if UPTIME.match(l)]
    text = [l for l in text if not UPTIME.match(l)]
    fb = [l for l in fb if not UPTIME.match(l)]
    cost = tables = None
    for l in fb:
        m = SLOT.match(l)
        if m:
            tables = int(m.group(2))
            cost = int(m.group(1)) + tables
    fb_only = [l for l in fb if FB_ONLY.match(l)]
    t_frames = [l for l in text if FRAMES.match(l)]
    f_frames = [l for l in fb if FRAMES.match(l)]
    t = [l for l in text if not FRAMES.match(l)]
    f = [l for l in fb if not FB_ONLY.match(l) and not FRAMES.match(l)]
    n = dict(identical=0, display=0, kernel_half=0, figures=0, timing=0, other=0)
    for l in fb_only:
        print("  fb-only: %s" % l)
    print("  frames: %d free-frame items in the text boot, %d in the framebuffer boot" % (len(t_frames), len(f_frames)))
    print("  slot 506's cost: %s pages (back buffer and page tables), %s page tables" % (
        "?" if cost is None else cost, "?" if tables is None else tables))
    print("  uptime: %d heartbeat lines in the text boot, %d in the framebuffer boot (left out)" % (
        len(t_uptime), len(f_uptime)))
    for i in range(max(len(t), len(f))):
        a = t[i] if i < len(t) else None
        b = f[i] if i < len(f) else None
        if a == b:
            n["identical"] += 1
            continue
        both = a is not None and b is not None
        if both and DISPLAY.match(a) and DISPLAY.match(b):
            kind = "display"
        elif (both and a.startswith("Kernel half frozen: PML4 slots 256, 507, ") and "(6 entries)" in a and
              b == a.replace("slots 256, 507, ", "slots 256, 506, 507, ").replace("(6 entries)", "(7 entries)")):
            kind = "kernel_half"
        elif both and FIGURES.match(a) and FIGURES.match(b) and figures_ok(a, b, cost, tables):
            kind = "figures"
        elif both and TIMING.match(a) and TIMING.match(b) and mask(a) == mask(b):
            kind = "timing"
        else:
            kind = "other"
        n[kind] += 1
        print("  %s, line %d:" % ("OTHER" if kind == "other" else kind.replace("_", "-"), i + 1))
        print("    text: %s" % ("(none)" if a is None else a))
        print("    fb:   %s" % ("(none)" if b is None else b))
        if kind == "other" and n["other"] >= 20:
            print("  (more differences not listed)")
            break
    ok = n["other"] == 0 and cost is not None and bool(fb)
    print("TWIN_RESULT lines=%d identical=%d fb-only=%d frames=%d/%d display=%d kernel-half=%d figures=%d "
          "timing=%d uptime=%d/%d other=%d %s" % (len(f), n["identical"], len(fb_only), len(t_frames), len(f_frames),
                                                  n["display"], n["kernel_half"], n["figures"], n["timing"],
                                                  len(t_uptime), len(f_uptime), n["other"],
                                                  "MATCH" if ok else "MISMATCH"))
    return 0


if __name__ == "__main__":
    sys.exit(main())
