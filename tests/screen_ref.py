#!/usr/bin/env python3
"""Reference screens for the VirtualBox graphics group (1.2 stage 10b;
standard library only, so it also runs on the Windows host).

    screen_ref.py splash WIDTH HEIGHT OUTDIR
    screen_ref.py console WIDTH HEIGHT OUT
    screen_ref.py check-console SOCKET

splash: writes the splash's five screens as raw RGB files (3 bytes a
pixel, rows top to bottom), rendered by scripts/make-wallpaper.py, the one
reference algorithm: OUTDIR/splash-dots0.rgb ... splash-dots3.rgb (that
many of its dots lit) and OUTDIR/splash-ready.rgb (its ready state at
System ready).

console: writes the screen of the framebuffer console right after the
command "clear" as a raw RGB file: tests/fbcon_ref.py's rendering of the
cell grid the console then holds (console_cleared below: the prompt
"madire> " on row 0 in light cyan, the input cells after it in white, the
cursor at row 0, column 8, every other cell blank), with the BIOS's 16
colours (the console uses only slots the boot logo never reprograms).

check-console: the same reference against a running QEMU guest's screen,
over QMP (one screendump; the guest must be showing the console just after
"clear"). Prints "CONSOLE size=<w>x<h> differ=<pixels> (...)"; the
QEMU check that this reference is the kernel's screen, so the VirtualBox
group's comparison with it is a comparison with the kernel's rendering.

1.3 stage 8, the switch (the real ISO shows the desktop at System ready):

    screen_ref.py font ISO OUT
    screen_ref.py desktop WIDTH HEIGHT OUT
    screen_ref.py desktop-console WIDTH HEIGHT OUT
    screen_ref.py check-desktop SOCKET CLOCK_PHYS
    screen_ref.py check-desktop-console SOCKET CLOCK_PHYS
    screen_ref.py desktop-plan WIDTH HEIGHT
    screen_ref.py desktop-render WIDTH HEIGHT OUTDIR USABLE_MB

font (1.6a S5-2): the interface font module of ISO (boot/madire-ui.font),
written to OUT: found by its header at a sector's start, and only if its
SHA-256 is the pinned one (third_party/inter/madire-ui.font.sha256). The
work laptop has no build, so the VirtualBox script takes the font out of
the ISO under test. desktop, desktop-console, desktop-plan and
desktop-render (and scripts/vbox-storage.py's plan and render) draw and
measure with it, as the kernel does: the file DESKTOP_FONT names, its
SHA-256 checked again; without it they stop (the bitmap font never stands
in for it: the kernel's screens would differ everywhere).
desktop, desktop-console: the VirtualBox graphics group's references
(tests/desktop_ref.py): the desktop at System ready, and the desktop with
the Console window (opened by a key, focused) right after "clear", both
with the clock "00:00"; each also prints "MASK x y w h", the clock's
cells, which VirtualBox masks (decision 12; its time is not known there).
check-desktop, check-desktop-console: the same against a running QEMU
guest's screen over QMP, with no mask: the clock is read from the
kernel's own string (desktop.c's clock, at physical CLOCK_PHYS from
madire.elf) while the guest is stopped for the screendump (the real ISO
logs no clock; the stage 8 decision Q3); one retry, only if the clock
string read again has changed. Prints "DESKTOP size=<w>x<h> differ=<n>
clock=<HH:MM> tries=<k> (...)" or "DESKTOP_CONSOLE ...".
desktop-plan, desktop-render: the VirtualBox desktop group (VBOX_DESKTOP
below): the events to send (MOUSE dx dy buttons, KEYS scancodes, TYPE
text, SHOT name, RESTART), and after the run each shot's reference as
OUTDIR/desktop-<name>.rgb, the About window's values from kernel/kernel.h,
scripts/install-deps.sh (Limine's pinned version) and the run's usable MB.
1.6a S5-2: desktop-render prints "SHOTMASK name x y w h" for every shot:
the clock's box where the model has it then (the floating taskbar is
centred, so a window with no pin, as About, widens it and moves the clock).

Each prints one line per file or result; any error prints
"screen_ref: ERROR: ..." and exits 1.
"""
import hashlib
import importlib.util
import os
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
# No __pycache__/ from these imports (tests/ and scripts/ are files under test).
sys.dont_write_bytecode = True
import fbcon_ref  # noqa: E402

FONTDIR = os.path.join(HERE, "..", "third_party", "terminus")

# drivers/vga/vga_text.c's vga_shadow palette: the BIOS's 16 text colours
# (6-bit DAC values).
BIOS_PALETTE = [
    (0x00, 0x00, 0x00), (0x00, 0x00, 0x2A), (0x00, 0x2A, 0x00), (0x00, 0x2A, 0x2A),
    (0x2A, 0x00, 0x00), (0x2A, 0x00, 0x2A), (0x2A, 0x15, 0x00), (0x2A, 0x2A, 0x2A),
    (0x15, 0x15, 0x15), (0x15, 0x15, 0x3F), (0x15, 0x3F, 0x15), (0x15, 0x3F, 0x3F),
    (0x3F, 0x15, 0x15), (0x3F, 0x15, 0x3F), (0x3F, 0x3F, 0x15), (0x3F, 0x3F, 0x3F),
]
# kernel/console/console.c and lineedit.h: the attributes, the prompt's
# width and the input line's length.
ATTR_TEXT, ATTR_INPUT, ATTR_PROMPT = 0x07, 0x0F, 0x0B
PROMPT = "madire> "
LINE_MAX = 71


def console_cleared():
    """The vga_shadow bytes (fbcon_ref.SHADOW_SIZE) of the console right
    after "clear": cells, palette, cursor (shown, row, column)."""
    cells = [ord(" ") | ATTR_TEXT << 8] * 2000
    for i, ch in enumerate(PROMPT):
        cells[i] = ord(ch) | ATTR_PROMPT << 8
    for i in range(len(PROMPT), len(PROMPT) + LINE_MAX):
        cells[i] = ord(" ") | ATTR_INPUT << 8
    shadow = struct.pack("<2000H", *cells) + bytes(v for rgb in BIOS_PALETTE for v in rgb)
    return shadow + bytes([1, 0, len(PROMPT)])


# ---- 1.3 stage 8: the desktop on the real ISO (the default path) ----

def desktop_mod():
    import desktop_ref  # noqa: E402
    return desktop_ref


# ---- 1.6a S5-2: the interface font for the VirtualBox references ----

FONT_MAGIC = b"MADIREUF"


def font_pin():
    """The pinned SHA-256 of the interface font module."""
    with open(os.path.join(HERE, "..", "third_party", "inter", "madire-ui.font.sha256")) as f:
        pin = f.read().split()[0]
    if len(pin) != 64:
        raise ValueError("no SHA-256 in third_party/inter/madire-ui.font.sha256")
    return pin


def font_from_iso(path):
    """The interface font module's bytes out of an ISO: a file starts at a
    2048-byte sector, and the module's header gives its size (offset 16).
    Only the module with the pinned SHA-256 is taken."""
    with open(path, "rb") as f:
        iso = f.read()
    pin, seen, at = font_pin(), [], iso.find(FONT_MAGIC)
    while at >= 0:
        if at % 2048 == 0 and at + 20 <= len(iso):
            m = iso[at:at + struct.unpack_from("<I", iso, at + 16)[0]]
            got = hashlib.sha256(m).hexdigest()
            if got == pin:
                return m
            seen.append(got)
        at = iso.find(FONT_MAGIC, at + 1)
    raise ValueError("%s holds no interface font module with the pinned SHA-256 %s (found: %s)" % (
        os.path.basename(path), pin, ", ".join(seen) or "none"))


def interface_font(w, h):
    """The model draws and measures with the interface font, as the kernel
    does: the module DESKTOP_FONT names, its SHA-256 the pinned one."""
    path = os.environ.get("DESKTOP_FONT")
    if not path:
        raise ValueError("DESKTOP_FONT names no interface font (screen_ref.py font ISO OUT makes it)")
    with open(path, "rb") as f:
        got = hashlib.sha256(f.read()).hexdigest()
    if got != font_pin():
        raise ValueError("the interface font %s has SHA-256 %s (pinned: %s)" % (os.path.basename(path), got, font_pin()))
    D = desktop_mod()
    D.use_uifont(path, D.scale_of(w, h))


def clock_mask(w, h):
    """The taskbar clock's cells (x, y, w, h): masked in VirtualBox, where
    the clock's time is not known (decision 12). 1.6a R4-2c: the clock's
    whole box (the time and the date under it)."""
    D = desktop_mod()
    return D.layout(w, h)["clock"]


def console_window_desktop(w, h, clock, pointer_at=None):
    """The desktop with the Console window opened from no focus (since 1.6
    stage 2 by Ctrl+Alt+T: tests/desktop_ref.py's WM.open_console), focused,
    holding the console's grid right after "clear"; the pointer drawn at
    pointer_at if given."""
    D = desktop_mod()
    s = D.scale_of(w, h)
    wm = D.WM(w, h, s)
    wm.open_console(D.console_size(s))
    # 1.5 stage 8: the minimise button and the taskbar's Console button.
    shown = D.wm_shown(wm, None, D.shadow_grid(console_cleared()))
    pix = D.desktop_windows(w, h, clock, shown, {"m": "normal", "menu": None, "dialog": None,
                                                  "task": wm.task_view(), "dock": wm.dock_layout()})
    if pointer_at is not None:
        import pointer_ref  # noqa: E402
        pix, _ = pointer_ref.paint(pix, w, h, *pointer_at)
    return pix, "the Console window (%d, %d) %dx%d, focused, after clear" % tuple(wm.z[-1]["r"])


def guest_clock(qmp, phys):
    """desktop.c's clock string (6 bytes, "HH:MM" and its NUL) at physical
    address phys, read while the guest is stopped."""
    mem = os.path.abspath(qmp_dump_base + ".clock")
    if os.path.exists(mem):
        os.remove(mem)
    qmp.command("pmemsave", val=int(phys, 16), size=6, filename=mem)
    raw = open(mem, "rb").read()
    os.remove(mem)
    return raw[:5]


def check_desktop(sock, phys, with_console):
    """One screen of a default-path desktop (the desktop alone, or with the
    Console window after clear) against its reference, the clock read from
    the kernel's memory at the same stop (no mask). One retry, only when the
    clock string read again differs (the minute changed)."""
    from qmp_menu import Qmp  # noqa: E402
    D = desktop_mod()
    qmp = Qmp(sock)
    global qmp_dump_base
    qmp_dump_base = sock
    dump = sock + ".ppm"
    tries, last = 0, None
    while True:
        tries += 1
        qmp.command("stop")
        clock = guest_clock(qmp, phys)
        w, h, pix = qmp.screendump(dump)
        qmp.command("cont")
        os.remove(dump)
        # 1.6a R2: the real ISO loads the interface font (DESKTOP_FONT, from
        # tests/qemu-lib.sh; the VirtualBox references too since 1.6a S5-2).
        D.use_uifont(os.environ.get("DESKTOP_FONT") or None, D.scale_of(w, h))
        if with_console:
            want, desc = console_window_desktop(w, h, clock)
        else:
            want, desc = D.desktop(w, h, clock), "the desktop alone"
        differ, first = fbcon_ref.compare(pix, want, w)
        if differ == 0 or tries == 2:
            break
        qmp.command("stop")
        again = guest_clock(qmp, phys)
        qmp.command("cont")
        if again == clock:
            break                           # the clock did not change: the difference stands
        last = clock
    extra = "" if first is None else ", first at %d,%d: screen %s, reference %s" % first
    if last is not None:
        extra += ", retried: the clock changed from %s" % last.decode("latin-1")
    return "size=%dx%d differ=%d clock=%s tries=%d (%s%s)" % (w, h, differ, clock.decode("latin-1"), tries, desc,
                                                          extra)


qmp_dump_base = ""

# The VirtualBox desktop group (scripts/vbox-acceptance.ps1, stage 9): one
# normal boot of the real ISO, these steps, each screenshot against its
# reference with the clock's cells masked. The pointer moves only by
# relative events (IMouse.PutMouseEvent; parked first by moves the clamp
# stops at 0, 0), at most 127 each (one PS/2 packet). The steps' places come
# from tests/desktop_ref.py's model (WM, Menus), the one tests/qmp_desktop.py
# proves against the kernel in QEMU; a Console window is shot only right
# after "clear" (its grid known without vga_shadow).
VBOX_DESKTOP = [
    "shot:ready", "park", "rel:127,100", "shot:pointer",
    "to:m", "click", "shot:menu", "to:row@About", "click", "shot:about",
    # 1.5 stage 16b (P1, D1 and D2): About maximised and restored by its
    # title bar's button, then minimised by it and restored by its taskbar
    # button (the window back where it was for the steps after it).
    "to:max@About", "click", "shot:about-maximised", "to:max@About", "click",
    "to:min@About", "click", "to:task@About", "click",
    "to:title", "drag:-120,-60", "shot:about-dragged", "to:close", "click", "shot:about-closed",
    "key:meta_l", "shot:winkey-menu", "key:esc", "shot:winkey-closed",
    "to:desktop", "key:ctrl+alt+t", "type:clear", "key:ret", "shot:console-cleared",
    "type:version", "key:ret", "type:clear", "key:ret",
    "to:desktop", "rpress", "rrelease", "shot:rightclick-menu", "key:esc",
    "to:body@Console", "click", "key:meta_l", "shot:winkey-console", "key:esc",
    "type:echo ok", "key:ret", "type:clear", "key:ret",
    "to:m", "click", "to:row@Power...", "click", "shot:restart-dialog",
    "to:btn@Cancel", "click", "shot:restart-cancelled",
    # 1.5 stage 16b (P1, D3-D5; no shot while Files is open: its dates and
    # its view come from the real clock and the kernel, which the model
    # cannot know here): Super+E opens Files at /home/user, closed; New File
    # on the desktop's menu, named x.txt, Delete on its icon (the Trash);
    # Files again, its Trash place, Empty Trash and the question's Empty
    # Trash; Files closed. Each step waits for the kernel's line (UNTIL).
    "chord:meta_l+e", "until:Files: opened at /home/user: ", "to:close@Files", "click",
    # 1.6a D2 (CHANGED): New File is New's File: a click on New opens the
    # child menu (a rest may have opened it already: the same state), then
    # across to Folder and down to File (never over another row's wait).
    "to:desktop", "rpress", "rrelease", "to:row@New", "click", "to:row@Folder", "to:row@File", "click",
    "until:Files: desktop: file 'New File.txt' made in /home/user/Desktop", "desk:newfile",
    "type:x.txt", "key:ret", "until:Files: desktop: 'New File.txt' renamed to 'x.txt'", "desk:x",
    "to:dicon@1", "click", "key:delete", "until:Files: 'x.txt' moved to the Trash as 'x.txt' (info file first)",
    "desk:trash", "chord:meta_l+e", "until:Files: opened at /home/user: ", "to:fplace@7", "click",
    "until:Files: the Trash's info files read: 1 items, 0 without a known original location",
    "to:fbtn@Empty Trash", "click",
    "until:Files: asks 'Empty the Trash? 1 item will be deleted permanently.' (Empty Trash, Cancel)",
    "to:fbtn@Ask OK", "click", "until:Files: the Trash emptied: 1 items deleted", "desk:empty",
    "to:close@Files", "click",
    # 1.6a S5-2 (docs/plans/1.6.md, R-28): no window open. Two folders made
    # by the desktop's menu, apple and avocado; then the keys with no window
    # open (1.6 stage 2): a letter selects, the same letter the next one, a
    # letter no name starts with changes nothing, and Enter with nothing
    # selected opens nothing. "utop:": the menu's Undo row (1.6 stage 3).
    "to:close@Console", "click", "utop:Undo Move to Trash|",
    "to:desktop", "rpress", "rrelease", "to:row@New", "click", "to:row@Folder", "click",
    "until:Files: desktop: folder 'New Folder' made in /home/user/Desktop", "desk:newfolder",
    "type:apple", "key:ret", "until:Files: desktop: 'New Folder' renamed to 'apple'", "desk:apple",
    "utop:Undo Rename|",
    "to:desktop", "rpress", "rrelease", "to:row@New", "click", "to:row@Folder", "click",
    "until:Files: desktop: folder 'New Folder' made in /home/user/Desktop", "desk:applenew",
    "type:avocado", "key:ret", "until:Files: desktop: 'New Folder' renamed to 'avocado'", "desk:two",
    "to:desktop", "click", "shot:desktop-two",
    "key:a", "desk:type-1", "shot:type-a", "key:a", "desk:type-2", "shot:type-a-again",
    "key:q", "shot:type-none", "to:desktop", "click", "desk:two", "key:ret", "shot:enter-nothing",
    # Each action undone and redone with no window open (1.6 stage 3): a
    # rename, a New Folder (its rename field closed by Esc), a Move to Trash.
    "key:a", "desk:type-1", "key:f2", "desk:type-1-field", "type:apricot", "key:ret",
    "until:Files: desktop: 'apple' renamed to 'apricot'", "desk:renamed",
    "key:ctrl+z", "until:Files: undo: Rename of 1 items: 1 undone, 0 skipped", "desk:type-1",
    "key:ctrl+y", "until:Files: redo: Rename of 1 items: 1 redone, 0 skipped", "desk:renamed",
    "to:desktop", "rpress", "rrelease", "to:row@New", "click", "to:row@Folder", "click",
    "until:Files: desktop: folder 'New Folder' made in /home/user/Desktop", "desk:threefield", "key:esc", "desk:three",
    "key:ctrl+z", "until:Files: undo: New Folder of 1 items: 1 undone, 0 skipped", "desk:renamed",
    "key:ctrl+y", "until:Files: redo: New Folder of 1 items: 1 redone, 0 skipped", "desk:three",
    "to:dicon@2", "click", "key:delete", "until:Files: 'avocado' moved to the Trash as 'avocado' (info file first)",
    "key:ctrl+z", "until:Files: undo: Move to Trash of 1 items: 1 undone, 0 skipped",
    "key:ctrl+y", "until:Files: redo: Move to Trash of 1 items: 1 redone, 0 skipped", "desk:end",
    "to:desktop", "click", "shot:undone",
    # Ctrl+Alt+T with no window open, then with Files focused. In Files the
    # same three actions, undone and redone (no shot: Files shows dates).
    # ("showed": the window was closed, its session ran on; the first
    # Ctrl+Alt+T above, with no window open too, said "opened".)
    "key:ctrl+alt+t", "until:Desktop: Ctrl+Alt+T showed the Console window", "shot:console-again",
    "files:trash=0", "chord:meta_l+e", "until:Files: opened at /home/user: ",
    "key:ctrl+alt+t", "until:Desktop: Ctrl+Alt+T showed the Console window",
    "to:task@Files", "click", "to:fbtn@New Folder", "click", "until:Files: folder 'New Folder' made in /home/user",
    "type:zebra", "key:ret", "until:Files: 'New Folder' renamed to 'zebra' in /home/user",
    "key:ctrl+z", "until:Files: undo: Rename of 1 items: 1 undone, 0 skipped",
    "key:ctrl+y", "until:Files: redo: Rename of 1 items: 1 redone, 0 skipped",
    "to:fbtn@New Folder", "click", "until:Files: folder 'New Folder' made in /home/user", "key:ret",
    "key:ctrl+z", "until:Files: undo: New Folder of 1 items: 1 undone, 0 skipped",
    "key:ctrl+y", "until:Files: redo: New Folder of 1 items: 1 redone, 0 skipped",
    # (End selects zebra, the last folder: a redo leaves nothing selected.)
    "key:end", "key:delete", "until:Files: 'zebra' moved to the Trash as 'zebra' (info file first)",
    "key:ctrl+z", "until:Files: undo: Move to Trash of 1 items: 1 undone, 0 skipped",
    "key:ctrl+y", "until:Files: redo: Move to Trash of 1 items: 1 redone, 0 skipped",
    "to:close@Files", "click", "to:close@Console", "click",
    # Super+I, Light mode and Dark again (1.6a S4b, S4c-2), each screen with
    # the Settings window at its Colours page.
    "chord:meta_l+i", "settings:page=0,note=1", "shot:settings",
    "to:set@nav-Colours", "click", "settings:page=1,focus=2,hover=2,note=1",
    "to:set@mode-1", "click", "until:Desktop: theme Light", "look:light",
    "settings:page=1,focus=11,hover=11,note=1", "shot:settings-light",
    "to:set@mode-0", "click", "until:Desktop: theme Dark", "look:dark",
    "settings:page=1,focus=10,hover=10,note=1", "shot:settings-dark",
    "to:close@Settings", "click",
    "to:m", "click", "to:row@Power...", "click", "to:btn@Restart", "click", "restart",
]


def desktop_desks(w, h):
    """1.5 stage 16b (P1): the desktop's icons the desktop group's steps
    leave (the model has no serial log in VirtualBox): New File.txt being
    renamed, x.txt, the Trash full, then empty again."""
    import qmp_desktop      # noqa: E402
    D = desktop_mod()
    one = lambda n: [(n, qmp_desktop.desk_icon_of("F", n))]    # noqa: E731

    def dirs(*names, **kw):             # 1.6a S5-2: folders, in the order the desktop shows them
        return D.desk_view(w, h, [(n, qmp_desktop.desk_icon_of("D", n)) for n in names], **kw)
    return {"newfile": D.desk_view(w, h, one(b"New File.txt"), sel=(1,), renaming=1),
            "x": D.desk_view(w, h, one(b"x.txt"), sel=(1,)),
            "trash": D.desk_view(w, h, [], trash=True),
            "empty": D.desk_view(w, h),
            # 1.6a S5-2: the folders apple (then apricot), avocado and New
            # Folder; "-field": a rename field open (the key goes to it).
            "newfolder": dirs(b"New Folder", sel=(1,), cursor=1, renaming=1),
            "apple": dirs(b"apple", sel=(1,), cursor=1),
            "applenew": dirs(b"apple", b"New Folder", sel=(2,), cursor=2, renaming=2),
            "two": dirs(b"apple", b"avocado"),
            "type-1": dirs(b"apple", b"avocado", sel=(1,), cursor=1, ring=True),
            "type-1-field": dirs(b"apple", b"avocado", sel=(1,), cursor=1, renaming=1),
            "type-2": dirs(b"apple", b"avocado", sel=(2,), cursor=2, ring=True),
            "renamed": dirs(b"apricot", b"avocado", sel=(1,), cursor=1),
            "threefield": dirs(b"apricot", b"avocado", b"New Folder", sel=(3,), cursor=3, renaming=3),
            "three": dirs(b"apricot", b"avocado", b"New Folder", sel=(3,), cursor=3),
            "end": dirs(b"apricot", b"New Folder", trash=True)}


SCANCODES = {"meta_l": "e0 5b e0 db", "esc": "01 81", "spc": "39 b9", "ret": "1c 9c",
             "delete": "e0 53 e0 d3",          # 1.5 stage 16a: the storage group's Delete
             "ctrl+alt+t": "1d 38 14 94 b8 9d",    # 1.6 stage 2: Ctrl+Alt+T opens the Console window
             # 1.6a S5-2: a letter on the desktop, F2, undo and redo
             "a": "1e 9e", "q": "10 90", "f2": "3c bc", "end": "e0 4f e0 cf", "ctrl+z": "1d 2c ac 9d", "ctrl+y": "1d 15 95 9d"}
# 1.5 stage 16a: a chord's keys (press, release), for "chord:a+b" (Super+E;
# 1.6a S5-2: Super+I).
CHORD_CODES = {"meta_l": ("e0 5b", "e0 db"), "e": ("12", "92"), "i": ("17", "97")}


def vbox_session(w, h, about=None, on_shot=None, desks=None, files_bar=None, light=False):
    """Replays VBOX_DESKTOP through the model. Returns the plan's lines
    (MOUSE dx dy buttons / KEYS scancodes / TYPE text / SHOT name /
    RESTART; 1.5 stage 16a: UNTIL text / SHUTDOWN); on_shot(name, pixels,
    clock) for each shot when `about` (the About window's values: version,
    loader, display, memory as bytes) is given; clock: the clock's box in
    that picture (1.6a S5-2).
    1.5 stage 16a (the storage group, scripts/vbox-storage.py): desks, a
    dict of the desktop's icons (desk_view's, or None: the default) by
    name, chosen by "desk:<name>" steps; with no serial log the model
    cannot read the kernel's desktop lines, so the group says what its own
    steps leave in /home/user/Desktop and the Trash. "until:<text>": the
    group waits for a serial line starting with text (the model has no
    log to wait on); "chord:a+b": a held while b is pressed and released;
    "shutdown": the power dialog's Shut down was chosen (the VM powers
    itself off). 1.5 stage 16b (P1): the desktop group uses them too
    (desktop_desks), and files_bar ("live": Live mode's bar, which moves
    Files' parts down) places Files' targets without its lines.
    1.6a S5-2: "files:trash=0" or "=1": the view Files shows from then on
    (a folder's, or the Trash's: their header buttons differ; the Trash's
    until a step says otherwise); "settings:<name>=<number>,...": the
    Settings window's state from then on (desktop_ref.settings_state's
    names); "look:light", "look:dark": the theme from then on; light: the
    theme the session starts in; "utop:<undo>|<redo>": the Undo and Redo
    rows a menu of the desktop has from then on (as in qmp_desktop.py)."""
    from qmp_desktop import Windows  # noqa: E402
    from qmp_keys import text_to_actions  # noqa: E402
    D = desktop_mod()
    win = Windows((w, h), False)
    desk = [None]                       # 1.5 stage 16a: the desktop's icons now (desks' entry)
    if desks is not None:
        win.desk_lines = lambda: (desk[0] if desk[0] is not None else D.desk_view(w, h), None)
    # 1.5 stage 16b: no "files:" lines in VirtualBox. 1.6a S5-2 (CHANGED):
    # the view said whole (it was "nomem", whose layout has no Live bar).
    trash = [True]
    win.files_view = lambda r: {"mode": "list", "trash": trash[0], "bar": files_bar or "none"}
    shown_set = [{"page": 0}]           # 1.6a S5-2: no "settings: state" line either
    values4 = about or (b"", b"", b"", b"")             # its Home and About pages; the Mode as the About window's
    win.settings_view = lambda: D.settings_state(about=tuple(values4) + (D.ABOUT_MODE,), **shown_set[0])
    D.set_light(light)
    x, y, moved, held = w // 2, h // 2, False, 0
    plan = []

    def ev(dx, dy, down=False, up=False, rdown=False, rup=False):
        """One packet: a move, or a button's edge (the buttons held are
        sent with every packet; the model sees the edges, as from
        tests/qmp_desktop.py's packets)."""
        nonlocal x, y, moved, held
        x, y = min(max(x + dx, 0), w - 1), min(max(y + dy, 0), h - 1)
        if dx or dy:
            moved = True
        held = (held | (1 if down else 0) | (2 if rdown else 0)) & ~((1 if up else 0) | (2 if rup else 0))
        plan.append("MOUSE %d %d %d" % (dx, dy, held))
        win.menus.pointer(x, y, down, up, rdown)

    def rel(dx, dy):
        while dx or dy:
            sx, sy = max(-127, min(127, dx)), max(-127, min(127, dy))
            ev(sx, sy)
            dx, dy = dx - sx, dy - sy

    def keys(qcodes):
        for k in qcodes:
            win.key(k, True)
        for k in reversed(qcodes):          # released in reverse, as the scancodes 1d 38 14 94 b8 9d
            win.key(k, False)

    def render():
        values = D.about_values(win.s, *about) if any(z["name"] == "About" for z in win.wm.z) else None
        # 1.5 stage 8: the title-bar buttons, minimised windows left out (desktop_ref.wm_shown).
        shown = D.wm_shown(win.wm, values, lambda: D.shadow_grid(console_cleared()))
        for one in shown:               # 1.6a S5-2
            if one["name"] == "Settings":
                one["settings"] = win.settings_view()
        pix = D.desktop_windows(w, h, b"00:00", shown, win.menus.view(), desk[0])
        if moved:
            import pointer_ref  # noqa: E402
            pix, _ = pointer_ref.paint(pix, w, h, x, y)
        return pix

    for step in VBOX_DESKTOP:
        if step.startswith("shot:"):
            plan.append("SHOT " + step[5:])
            if about is not None and on_shot:
                on_shot(step[5:], render(), win.menus.clock)
        elif step == "park":
            rel(-(w + 127), -(h + 127))
        elif step.startswith("rel:"):
            rel(*(int(v) for v in step[4:].split(",")))
        elif step.startswith("to:"):
            tx, ty = win.target(step[3:])
            rel(tx - x, ty - y)
        elif step == "click":
            ev(0, 0, down=True)
            ev(0, 0, up=True)
        elif step == "rpress":
            ev(0, 0, rdown=True)
        elif step == "rrelease":
            ev(0, 0, rup=True)
        elif step.startswith("drag:"):
            dx, dy = (int(v) for v in step[5:].split(","))
            ev(0, 0, down=True)
            if win.wm.drag is None:
                raise RuntimeError("drag: the press was not on a title bar (model)")
            rel(dx, dy)
            ev(0, 0, up=True)
        elif step.startswith("key:"):
            plan.append("KEYS " + SCANCODES[step[4:]])
            keys(step[4:].split("+"))           # 1.6 stage 2: ctrl+alt+t, pressed in order, released in reverse
        elif step.startswith("type:"):
            plan.append("TYPE " + step[5:])
            for kind, value in text_to_actions(step[5:]):
                keys(value)
        elif step == "restart":
            plan.append("RESTART")
        elif step.startswith("desk:") and desks is not None:    # 1.5 stage 16a
            desk[0] = desks[step[5:]]
        elif step.startswith("files:trash="):                   # 1.6a S5-2
            trash[0] = step[-1] == "1"
        elif step.startswith("utop:"):
            win.menus.utop = tuple(v.encode("ascii") or None for v in step[5:].split("|"))
        elif step.startswith("settings:"):
            shown_set[0] = {k: int(v) for k, v in (one.split("=") for one in step[9:].split(","))}
        elif step.startswith("look:"):
            D.set_light(step[5:] == "light")
        elif step.startswith("until:"):
            plan.append("UNTIL " + step[6:])
        elif step.startswith("chord:"):
            a, b = step[6:].split("+")
            plan.append("KEYS %s %s %s %s" % (CHORD_CODES[a][0], CHORD_CODES[b][0], CHORD_CODES[b][1],
                                              CHORD_CODES[a][1]))
            win.key(a, True)
            win.key(b, True)
            win.key(b, False)
            win.key(a, False)
        elif step == "shutdown":
            plan.append("SHUTDOWN")
        else:
            raise ValueError("unknown step %r" % step)
    D.set_light(False)
    return plan


def limine_name():
    """The boot loader's name the About window shows: "Limine <the pinned
    version>" (scripts/install-deps.sh, LIMINE_VERSION)."""
    with open(os.path.join(HERE, "..", "scripts", "install-deps.sh")) as f:
        for line in f:
            if line.startswith("LIMINE_VERSION="):
                return b"Limine " + line.strip().split("=", 1)[1].encode("ascii")
    raise ValueError("no LIMINE_VERSION in scripts/install-deps.sh")


def kernel_version():
    import re  # noqa: E402
    with open(os.path.join(HERE, "..", "kernel", "kernel.h")) as f:
        m = re.search(r'^#define MADIRE_OS_VERSION "([0-9.]+)"$', f.read(), re.M)
    if not m:
        raise ValueError("no MADIRE_OS_VERSION in kernel/kernel.h")
    return m.group(1).encode("ascii")


def load_make_wallpaper():
    spec = importlib.util.spec_from_file_location("make_wallpaper",
                                                  os.path.join(HERE, "..", "scripts", "make-wallpaper.py"))
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    return mod


def main():
    a = sys.argv[1:]
    try:
        if len(a) == 4 and a[0] == "splash":
            w, h, out = int(a[1]), int(a[2]), a[3]
            phases = load_make_wallpaper().splash_phases(w, h, [0, 1, 2, 3, "ready"], FONTDIR)
            for p, pix in phases.items():
                name = "splash-ready.rgb" if p == "ready" else f"splash-dots{p}.rgb"
                with open(os.path.join(out, name), "wb") as f:
                    f.write(pix)
                print(f"REFERENCE {name} {w}x{h} ({'its ready state' if p == 'ready' else f'{p} of the 3 dots lit'}; "
                      f"scripts/make-wallpaper.py)", flush=True)
            return 0
        if len(a) == 4 and a[0] == "console":
            w, h, out = int(a[1]), int(a[2]), a[3]
            pix, desc = fbcon_ref.render(FONTDIR, console_cleared(), w, h)
            with open(out, "wb") as f:
                f.write(pix)
            print(f"REFERENCE {os.path.basename(out)} {w}x{h} (the console after clear: {desc}; tests/fbcon_ref.py)",
                  flush=True)
            return 0
        if len(a) == 3 and a[0] == "font":                              # 1.6a S5-2
            m = font_from_iso(a[1])
            with open(a[2], "wb") as f:
                f.write(m)
            print("FONT %d bytes, SHA-256 %s (the interface font out of the ISO; the pinned one)" % (
                len(m), hashlib.sha256(m).hexdigest()), flush=True)
            return 0
        if len(a) == 4 and a[0] in ("desktop", "desktop-console"):      # 1.3 stage 8
            w, h, out = int(a[1]), int(a[2]), a[3]
            interface_font(w, h)
            if a[0] == "desktop":
                pix, desc = desktop_mod().desktop(w, h, b"00:00"), "the desktop at System ready"
            else:
                pix, desc = console_window_desktop(w, h, b"00:00")
            with open(out, "wb") as f:
                f.write(pix)
            print(f"REFERENCE {os.path.basename(out)} {w}x{h} ({desc}; tests/desktop_ref.py)", flush=True)
            print("MASK %d %d %d %d (the clock's cells)" % clock_mask(w, h), flush=True)
            return 0
        if len(a) == 3 and a[0] in ("check-desktop", "check-desktop-console"):      # 1.3 stage 8
            out = check_desktop(a[1], a[2], a[0] == "check-desktop-console")
            print(("DESKTOP_CONSOLE " if a[0] == "check-desktop-console" else "DESKTOP ") + out, flush=True)
            return 0
        if len(a) == 3 and a[0] == "desktop-plan":                      # 1.3 stage 8
            w, h = int(a[1]), int(a[2])
            interface_font(w, h)
            for line in vbox_session(w, h, desks=desktop_desks(w, h), files_bar="live"):    # 1.5 stage 16b
                print(line, flush=True)
            print("MASK %d %d %d %d (the clock's cells)" % clock_mask(int(a[1]), int(a[2])), flush=True)
            return 0
        if len(a) == 5 and a[0] == "desktop-render":                    # 1.3 stage 8
            w, h, outdir, mb = int(a[1]), int(a[2]), a[3], int(a[4])
            about = (kernel_version(), limine_name(), b"%dx%dx32" % (w, h), b"%d MB" % mb)
            interface_font(w, h)

            def save(name, pix, clock):
                with open(os.path.join(outdir, "desktop-%s.rgb" % name), "wb") as f:
                    f.write(pix)
                print(f"REFERENCE desktop-{name}.rgb {w}x{h} (the VirtualBox desktop group; tests/desktop_ref.py)",
                      flush=True)
                print("SHOTMASK %s %d %d %d %d" % ((name,) + tuple(clock)), flush=True)     # 1.6a S5-2
            vbox_session(w, h, about, save, desktop_desks(w, h), "live")       # 1.5 stage 16b
            print("MASK %d %d %d %d (the clock's cells)" % clock_mask(w, h), flush=True)
            return 0
        if len(a) == 2 and a[0] == "check-console":
            from qmp_menu import Qmp  # noqa: E402
            qmp = Qmp(a[1])
            dump = a[1] + ".ppm"
            w, h, pix = qmp.screendump(dump)
            os.remove(dump)
            want, desc = fbcon_ref.render(FONTDIR, console_cleared(), w, h)
            differ, first = fbcon_ref.compare(pix, want, w)
            extra = "" if first is None else ", first at %d,%d: screen %s, reference %s" % first
            print(f"CONSOLE size={w}x{h} differ={differ} (the console after clear: {desc}{extra})", flush=True)
            return 0
        print(__doc__)
        return 1
    except Exception as e:                   # reported as a test failure by the caller
        print(f"screen_ref: ERROR: {e}")
        return 1


if __name__ == "__main__":
    sys.exit(main())
