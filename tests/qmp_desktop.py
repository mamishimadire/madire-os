#!/usr/bin/env python3
"""Reads the desktop's screens over QMP and compares each with
tests/desktop_ref.py's rendering (1.3 stage 3b, the [1.3] desktop checks of
tests/qemu-part-2.sh and qemu-part-3.sh; standard library only).

QEMU must be started paused (-S) with a QMP socket on a test=desktop boot;
this script connects, starts the guest (cont) and reports facts as lines
the caller's checks read. It decides no check itself.

    qmp_desktop.py SOCKET SERIAL STEP... [--size WxH] [--until TEXT]
                   [--timeout SECONDS]

The steps run in order:
    screen        wait for the next "display: frame N" line (the desktop's
                  frame marker), then take a screen (below), the pointer
                  not drawn yet;
    move:DX,DY    one relative move (tests/qmp_mouse.py's: the kernel's
                  packet line, with its clamped position, must be the one
                  predicted; the pointer starts at the screen's centre);
    pointer       wait for "pointer: drawn at (X, Y)" (the predicted
                  place) after the last packet's line, then take a screen
                  with the pointer at (X, Y) (tests/pointer_ref.py);
    type:TEXT     type TEXT on the PS/2 keyboard (as tests/qmp_keys.py);
    wait:LINE     wait until LINE is a whole line of the serial log.
    waitre:RE     the same for a line the regular expression RE matches whole
                  (1.6a S4c-2).
Taking a screen: stop the guest (QMP stop), take a screendump, read the
serial log, and let the guest go on (cont). The reference is the desktop
(desktop_ref.desktop) with the clock of the last "desktop: clock HH:MM"
line logged so far (each frame marker is followed by the clock that frame
shows), no mask. If the screen differs and a newer frame marker comes
within 3 s (the minute changed between a frame and its lines), the screen
is taken again, at most twice. Prints

    SCREEN <n> size=<w>x<h> differ=<pixels> clock=<HH:MM> tries=<k> (<descriptions>)
    PACKETS sent=<n> exact=<n> (each mismatch: MISMATCH <n> want '...' got '...')
    UNTIL '<text>': seen after <s> s      (or: not seen in <t> s)

and "qmp_desktop: ERROR: ..." (exit 1) on any error. --size renders the
background for a WxH screen before the guest starts. One QMP client at a
time.

1.3 stage 4a: the windows. tests/desktop_ref.py's WM (the window manager's
rules written again) follows every packet and key, and predicts the
kernel's desktoplog lines and the windows on the screen. --about: the
boot has desktopabout (the About window opens at the start). More steps
(--size is needed; mouselog and desktoplog on the boot):
    to:WHERE      relative moves (at most 127 each) to a point of the top
                  window: title (100 dp, 16 dp into it), title-right (312
                  dp, 16 dp into it: a drag from there to the screen's
                  left edge reaches the clamp), close (its close
                  button's centre), body (40 dp, 250 dp into it), or
                  desktop (a corner of the area above the taskbar outside
                  every window);
    rel:DX,DY     relative moves adding up to (DX, DY);
    press, release  the left button, no move;
    drag:DX,DY    press, rel:DX,DY, release; prints
                  DRAG <n> asked (<x>, <y>) got (<x>, <y>) <w>x<h> bar <top> left <x min>
                  (the window's start plus the pointer's own movement,
                  and where the rules put it);
    key:NAME      one key (a qcode) that the model says changes nothing;
    esc           Esc (the model closes the focused window if it may);
1.5 stage 12, the Files window and the Text Viewer (drawn from the kernel's
desktoplog "files:" and "viewer:" lines: the folder's items, the path, the
status, the rename field and the view's state; the model predicts the
windows themselves):
    to:fbtn@LABEL, to:fplace@K, to:fpath@K, to:fitem@I, to:fempty
                  a point of the Files window: a button by its label (its
                  centre), place K of the sidebar, part K of the path bar,
                  item I of the list or grid, the content below its items;
    to:ftree, to:ftrow@J, to:tbspace  (1.5 stage 15c) This PC's chevron
                  in the sidebar, the This PC tree's row J (the kernel's
                  "files: tree" line), the empty taskbar (between the last
                  window button and the clock); kseq:alt:down,spc,alt:up opens
                  the focused window's menu by the keyboard;
    to:fcard@K, to:ffield  (1.5 stage 14b) This PC's card K, the rename
                  field (its centre); press, a to: step and release drag
                  with the left button held (a band, a drag and drop), and
                  kseq:ctrl:down ... kseq:ctrl:up hold Ctrl over them; the
                  pointer drawn is the kind of the kernel's last "desktop:
                  pointer" line, the drag's badge from "files: drag start";
    fsync        wait until the "files:" and "viewer:" lines have been
                  quiet for 0.6 s; the next screen comes after the last;
    iops:N        (1.6a S4c-2) from now on the test disk (DT_DISK) takes at
                  most N writes a second (QEMU's own throttle): a slow disk;
    vopen:TITLE   the Text Viewer opens now (the key or click just sent
                  opened a text file), titled TITLE;
    --filesnomem  the Files window opens with no memory (filesnomem);
    --viewerfile PATH  the bytes the Text Viewer shows (its first "len").
    fmenu:mouse, fmenu:key  (1.5 stage 13) the right press or key just
                  sent opened a Files menu: wait for the kernel's "desktop:
                  menu (Files|Trash) (item|space) opened ..." line and open
                  the same menu in the model (its greyed and ticked rows from
                  the line; by the mouse at the pointer, so the model checks
                  its place; by the keyboard at the line's place);
    wshot         a screen against the desktop with the model's windows
                  (each with its logged About values, cut as ui_about.h
                  says) and, after the first packet, the pointer: taken at
                  the first frame marker after the last step that changed
                  what the model shows, once the last packet's "pointer:
                  drawn at" line is there; prints
                  WSCREEN <n> size=<w>x<h> differ=<pixels> clock=<HH:MM> tries=<k> (<descriptions>)
At the end (with --about or any of these steps): the kernel's window lines
("desktop: open|raise|focus|drag|close ...") against the model's, in order:
    EVENTS predicted=<n> logged=<n> same=<yes|no>[ first difference <i>: want '...' got '...']

1.3 stage 4b: the Console window. The model also follows every key the
type: step sends (desktop_ref.WM.key: with no window focused a key opens
the Console window and is not typed (1.6 stage 2: only Ctrl+Alt+T does,
desktop_ref.DeskKeys and WM.open_console; with no window focused any other
key goes to the desktop's icons); with it focused the console takes
the key; with the About window focused Esc closes it), and waits for the
kernel's window lines of what it changed. --shadow PHYS (vga_shadow's
physical address): each wshot with a Console window also saves the
kernel's cell grid while the guest is stopped and draws the window from
it (desktop_ref.console_window), and prints
    GRID <n> crc=<crc32 of the 4051 bytes> row0='...' row24='...'
(the rows' characters as bytes, trailing spaces cut). More steps:
    to:WHERE@NAME a point of window NAME's title bar (title) or body (body)
                  that the hit test gives to it (no window above it there);
    wait:LINE     (in window mode) also the point after which wshot waits
                  for a frame;
    dragburst:N[:TEXT]  press on the top window's title bar (the pointer
                  must be there), N moves with the left button held (each
                  at most 20 px, never more than 4 packets waiting, every
                  packet's line checked), release; with TEXT, its keys
                  spread over the burst (tests/qmp_keys.py's syntax);
                  prints the DRAG line and
    DRAGBURST sent=<n> exact=<n> seconds=<s> keys=<k>
    ready         wait for the desktop's first frame marker (the mouse is
                  started before it), taking no screen: the first step of
                  a boot that sends input before its first wshot;
    crash:LINE    (with --shadow) wait for LINE (spaces around it ignored),
                  then the crash screen against tests/fbcon_ref.py's
                  full-screen rendering of the saved grid, the screen taken
                  again 1 s later (held: unchanged); prints
    CRASH size=<w>x<h> differ=<pixels> held=<yes|no> (<description>)

1.3 stage 5: the menus, the M button and the Restart dialog. The model
also follows them (desktop_ref.Menus, before the window manager: every
packet and every key goes through it), each wshot draws the M button's
state, an open menu and the dialog, and at the end the kernel's menu lines
("desktop: menu|dialog|M button ...") are compared with the model's:
    MENUS predicted=<n> logged=<n> same=<yes|no>[ first difference <i>: want '...' got '...']
More steps:
    to:m          the M button's centre;
    to:row@LABEL  the centre of the open menu's row LABEL (1.5 stage 15e: the
                  M panel's tile or Power... LABEL); 1.6a D2: with a child
                  menu open its row, else its parent's; a to: or rel: that
                  ends on a row with a child menu waits for the child the
                  rest opens (a click right after opens nothing more);
    to:set@NAME   (1.6a S4c-2) a control of the Settings window, its centre:
                  nav-PAGE, card-K, mode-K (0 Dark, 1 Light), accent-K,
                  glass-K, tile-K (the backgrounds), size-K, auto, align,
                  show, copy; the window drawn from the kernel's "settings:
                  state" line, the look from its "Desktop: ..." lines;
    utop:U|R      (1.6 stage 3) the undo and redo lists' top rows the session
                  expects from now on ("Undo Rename|", "|Redo Move", "|" for
                  none): the model's desktop and empty-space menus get them;
    to:btn@Cancel, to:btn@Restart, to:btn@Shut down (1.5 stage 6: the
                  power dialog), to:dlgclose  the dialog's buttons' and
                  close button's centres;
    click         press, then release (the left button, no move);
    wheel:N       (1.5 stage 16b) one packet turning the wheel N notches
                  (tests/qmp_wheel.py: wheel-down +1 each, wheel-up -1),
                  checked; only over the open M panel (the model pages it);
    rpress, rrelease  the right button, no move;
    windowed      no input: the steps after it are in window mode (type:
                  waits for its lines, wshot for a frame after them, the
                  EVENTS and MENUS lines at the end), for a boot that
                  begins with keys.
type: keys go through the model's menus first (the Super key is
{meta_l}), and the step waits for the kernel's lines of what it changed
(window and menu lines). to:desktop also avoids an open menu.

1.3 stage 8: the splash-to-desktop handover, on a default-path boot (no
test= option) with desktoplog, whose kernel holds the splash's ready
state 3 s after its own frame marker before the cut. More steps:
    splash        wait for the next frame marker, then a screen of the
                  splash's ready state against scripts/make-wallpaper.py's
                  rendering of it ("held=yes" when the log, read while the
                  guest was stopped, does not yet hold "desktop: hold N
                  over"); prints
    SPLASHSCREEN size=<w>x<h> held=<yes|no> differ=<pixels> (...)
    handover      (after splash, then screen) the two screens compared by
                  tests/desktop_ref.py's handover_check: the pixels that
                  differ inside the M's box and outside the boxes where
                  they may (the wordmark, the ready line, the taskbar);
                  prints
    HANDOVER m_box=<x>,<y>,<w>x<h> m_differ=<n> outside=<n> (...)

1.5 stage 8 (window management; docs/plans/1.5.md, C4) more steps:
    to:min@NAME, to:max@NAME, to:close@NAME  the centre of window NAME's
                  minimise, maximise (or restore) or close button;
    to:task@NAME  the centre of window NAME's taskbar button;
    mpress        the middle button pressed, then released (no move);
    dclick        a click, then a second click at once: the model takes
                  the second press as a double click (any other left press
                  that follows a click on a title bar is sent at least
                  0.7 s after it, so the kernel, whose double click lasts
                  UI_WM_DCLICK_TICKS (500 ms), never sees one by chance);
    kseq:K[:down|:up],...  key events one at a time through QMP's
                  input-send-event (a K alone: pressed, then released), the
                  model following each with the modifiers held (Alt+Tab:
                  kseq:alt:down,tab,tab,alt:up).

1.5 stage 15b (the desktop's icons and dialog; docs/plans/1.5.md, C6b,
C7): every screen draws the desktop's icons from the kernel's desktoplog
"files: desk items|item|state|field" lines (the Trash alone, empty, before
any) and the desktop's dialog from its "files: dialog ..." lines; with no
window focused the model gives the desktop's keys to the icons (files_app.c's
files_app_desk_key: Shift, Ctrl and Alt alone open nothing); the M menu's
Files row opens Files; the desktop menu's greyed rows are read from the
kernel's "desktop: menu desktop opened ..." line. More steps:
    to:dicon@I    the centre of desktop icon I (0: the Trash);
    to:dname@I    a point of icon I's name (its cell, 66 dp down);
    to:dfield     the centre of the desktop's rename field;
    to:dspace     a point of the desktop below its icons, outside every
                  window and icon;
    to:dbtn@LABEL the centre of the desktop's dialog's button LABEL;
    to:dcell@C,R  1.6a D1: the centre of the desktop's grid cell (column
                  C, row R), an icon there or not (the icons' cells from
                  the kernel's "files: desk cells" lines while places are
                  in use);
    fopen         Files opens now (the key or click just sent opened a
                  folder or the Trash from the desktop): as Super+E;
    fmenu:mouse, fmenu:key  also the desktop menu and a desktop icon's
                  menus (Desktop item, Trash icon).

1.5 stage 15e (the M panel and its pins; docs/plans/1.5.md, note (17)(d)):
the M menu is the M panel; when the model opens it, its pins are the
kernel's: the last "files: pins N" line and its "files: pin I K PATH"
lines before the kernel's "desktop: menu M panel opened ..." line (the
kernel drops a pin whose item is gone first); a right press on a tile, the
Menu key (compose) or Shift+F10 opens the tile's menu over the panel; after
Unpin from M panel on a tile's menu the model takes the tile out and the
panel stays (desktop.c's ui_menus_panel_refresh). A Files menu's "opened"
line may end its flags with " alt <bits>" (a row shown as Unpin from M
panel). to:row@LABEL also names a tile; fopen and vopen:TITLE follow a
pinned tile's Open as they follow a desktop icon's. With more than one page
of tiles (the owner's decision, 2026-12-07), to:pdot@I is page dot I's
centre; the wheel's notches, PgUp and PgDn and a dot change the page ("desktop:
menu M panel page N of M").

1.5 stage 15f (the taskbar's pins; docs/plans/1.5.md, note (17)(e)): the
model's taskbar has the pins first, each window on the pin its pin key
names (Files, Console, About, the Text Viewer's file), the pins' buttons'
states ("desktop: taskbar pin NAME: STATE", "... clicked"), Super+T and
the taskbar's keyboard focus ("desktop: taskbar focus K 'TITLE'", "...
left"; Left, Right, Enter, the Menu key or Shift+F10, Esc, Tab). Each
screen draws the tooltip of the kernel's last "desktop: tooltip 'TITLE'
shown at (X, Y) WxH" line up to it (none after "desktop: tooltip
hidden"), its title cut as the kernel cuts it. The window lines leave out
"desktop: taskbar pins N" (desktop.c's own line after files_app lays the
pins out). More steps:
    tpins         the pins the kernel just laid out: wait for the next
                  "desktop: taskbar pins N" line after the sync point and
                  give the model the "files: tpin I K KEY" lines before
                  it; prints TPINS <n>: <keys>;
    to:tbtn@K     the centre of taskbar button K (the pins first); to:task@NAME
                  is window NAME's button wherever the pins put it.

1.6a S4b (the theme): each screen is drawn in the theme of the kernel's
last "Desktop: theme Light|Dark" line up to it (none: Dark). One more step:
    wsame:N       the last wshot's screen against wshot N's own pixels (two
                  screens, not the reference); prints
    WSAME <N> <last> same=<yes|no>

1.5 stage 9 (resizing by the edges and corners; docs/plans/1.5.md, C4)
more steps (the window lines now include "desktop: resize ..."):
    to:edge-SIDE@NAME  a point of window NAME's grab band (8 dp inside its
                  edges), half the band in from SIDE (left, right, top,
                  bottom, topleft, bottomleft, bottomright: the top-right
                  corner is the close button), centred along the other
                  axis; the model must give that point to the band of
                  exactly those edges;
    resize:DX,DY  press (the pointer in a grab band), rel:DX,DY, release;
                  prints
    RESIZE <n> <name> edges <e> from (<x>, <y>) <w>x<h> moved (<dx>, <dy>) got (<x>, <y>) <w>x<h>
                  (the window before, the pointer's own movement, and
                  where the rules put the window).
"""
import argparse
import os
import re
import sys
import time
import zlib

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
# No tests/__pycache__/ from these imports (tests/ is in the files under test).
sys.dont_write_bytecode = True
from qmp_menu import Qmp, wait_serial  # noqa: E402
from qmp_keys import text_to_actions  # noqa: E402
from qmp_mouse import Mouse, Serial, PACKET_WAIT  # noqa: E402
from qmp_wheel import wheel as wheel_packet  # noqa: E402
import desktop_ref  # noqa: E402
import fbcon_ref  # noqa: E402
import pointer_ref  # noqa: E402

MARKER = re.compile(r"^display: frame (\d+)$")
CLOCK = re.compile(r"^desktop: clock (\d\d:\d\d|--:--)$")


QCODE_PLAIN = {"spc": b" ", "minus": b"-", "equal": b"=", "bracket_left": b"[", "bracket_right": b"]",
               "semicolon": b";", "apostrophe": b"'", "grave_accent": b"`", "backslash": b"\\", "comma": b",",
               "dot": b".", "slash": b"/"}
QCODE_SHIFTED = {"1": b"!", "2": b"@", "3": b"#", "4": b"$", "5": b"%", "6": b"^", "7": b"&", "8": b"*",
                 "9": b"(", "0": b")", "minus": b"_", "equal": b"+", "semicolon": b":", "apostrophe": b'"',
                 "grave_accent": b"~", "backslash": b"|", "comma": b"<", "dot": b">", "slash": b"?"}


def qcode_char(qcode, shift):
    """1.6a R4-3: the character a key types (the keyboard's ascii as
    desktop_key gets it, US layout, no Caps Lock), or None."""
    if len(qcode) == 1 and qcode.isalpha():
        return (qcode.upper() if shift else qcode).encode()
    if shift and qcode in QCODE_SHIFTED:
        return QCODE_SHIFTED[qcode]
    if len(qcode) == 1 and qcode.isdigit():
        return qcode.encode()
    return QCODE_PLAIN.get(qcode)


def last_clock(serial):
    """(frame number, clock) of the last frame marker that has its clock line."""
    serial.poll()
    found = (None, None)
    for i, line in enumerate(serial.lines):
        m = MARKER.match(line)
        if m and i + 1 < len(serial.lines):
            c = CLOCK.match(serial.lines[i + 1])
            if c:
                found = (int(m.group(1)), c.group(1))
    return found


def markers(serial):
    serial.poll()
    return sum(1 for line in serial.lines if MARKER.match(line))


HANDOVER = {}                               # 1.3 stage 8: the screens before and after the cut


def desk_icon_of(kind, name):
    """1.5 stage 15b (files_app.c's fa_desk_icon_for): a desktop icon's
    colour icon from its kind (D, F, L) and name."""
    import files_ref
    if kind == "D":
        return "folder"
    if kind == "L":
        return "link"
    return "textfile" if files_ref.type_text(files_ref.K_FILE, name) == "Text file" else "file"


def field_sel_token(c):
    """1.5 stage 15d: a field line's selection token: "0" none, "1" the whole
    text (stage 13's), "s<anchor>" a part (files_app.c's fa_field_sel_token)."""
    if c.startswith("s") and c[1:].isdigit():
        return True, int(c[1:])
    return c == "1", None


def desk_from_lines(lines, w, h):
    """1.5 stage 15b: (desk_view, dialog) as the kernel's desktoplog lines
    up to the screen say: the icons from the last "files: desk items" line
    and its item lines, their state from the last "files: desk state" line
    (and its "files: desk field" line while an icon is renamed; 1.6a R3:
    its "files: desk cut" line before it, the icons drawn cut); the
    dialog from the last "files: dialog" line (None when it says closed)."""
    s = desktop_ref.scale_of(w, h)
    items, st, field = [], {}, None
    i = len(lines) - 1
    while i >= 0 and not lines[i].startswith("files: desk items "):
        i -= 1
    if i >= 0:
        n = int(lines[i].split()[3])
        for ln in lines[i + 1:]:
            if len(items) == n:
                break
            if ln.startswith("files: desk item "):
                _, _, _, _, kd, name = (ln.split(" ", 5) + [""])[:6]
                nm = name.encode("latin-1")
                items.append((nm, desk_icon_of(kd, nm)))
    k = len(lines) - 1
    while k >= 0 and not lines[k].startswith("files: desk state "):
        k -= 1
    if k >= 0:
        st = parse_state(lines[k][len("files: desk state "):])
        # 1.6a R3: the icons drawn cut, the line just before the state (only while any is).
        if k > 0 and lines[k - 1].startswith("files: desk cut "):
            cut = {int(x) for x in lines[k - 1][len("files: desk cut "):].split(",") if x.isdigit()}
            items = [it + (True,) if j + 1 in cut else it for j, it in enumerate(items)]
        if st.get("rename") == "1" and k + 1 < len(lines) and lines[k + 1].startswith("files: desk field "):
            a, b, c, rest = (lines[k + 1][len("files: desk field "):].split(" ", 3) + [""])[:4]
            field = desktop_ref.Field(rest.encode("latin-1"))
            field.pos, field.first = int(a), int(b)
            field.sel, field.anchor = field_sel_token(c)
    # 1.6a D1: each icon's cell while places are in use: the "files: desk
    # cells <first> c,c,..." lines after the state (and its field) line.
    cells = None
    if k >= 0:
        m = k + 1
        if m < len(lines) and lines[m].startswith("files: desk field "):
            m += 1
        while m < len(lines) and lines[m].startswith("files: desk cells "):
            first, _, cl = lines[m][len("files: desk cells "):].partition(" ")
            if cells is None:
                cells = []
            if int(first) == len(cells):
                cells += [int(x) for x in cl.split(",") if x.isdigit()]
            m += 1
    # 1.6a D2: then, once the View settings are in use, "files: desk view",
    # and with Align icons to grid off in effect the icons' places in dp.
    view, at = {}, None
    if k >= 0 and m < len(lines) and lines[m].startswith("files: desk view "):
        view = {a: int(b) for a, b in parse_state(lines[m][len("files: desk view "):]).items()}
        m += 1
        while view.get("free") and m < len(lines) and lines[m].startswith("files: desk at "):
            first, _, pl = lines[m][len("files: desk at "):].partition(" ")
            if at is None:
                at = []
            if int(first) == len(at):
                at += [None if p == "-" else tuple(int(v) for v in p.split(",")) for p in pl.split()]
            m += 1
    band = tuple(int(v) for v in st.get("band", "0,0,0,0").split(","))
    v = desktop_ref.desk_view(w, h, items, [int(x) for x in st.get("sel", "-").split(",") if x.isdigit()],
                              int(st.get("cursor", -1)), st.get("ring") == "1", int(st.get("drop", -1)),
                              int(st.get("cursor", -1)) if st.get("rename") == "1" else -1, field,
                              st.get("trash") == "1", band if band[2] > 0 and band[3] > 0 else None, cells,
                              view.get("size", 0), view.get("show", 1) == 0, at)
    v["settings"] = {**{"size": 0, "auto": 0, "align": 1, "show": 1}, **view}       # 1.6a D2: the View menu's ticks
    dlg = None
    j = len(lines) - 1
    while j >= 0 and not lines[j].startswith("files: dialog "):
        j -= 1
    if j >= 0 and lines[j].startswith("files: dialog state "):
        t = parse_state(lines[j][len("files: dialog state "):])
        got = {}
        for ln in reversed(lines[max(j - 4, 0):j]):         # 1.6a S4c-2: a third line too; the nearest block's
            if ln.startswith("files: dialog state ") or ln == "files: dialog closed":
                break
            for key in ("text3", "text2", "text", "buttons"):
                if ln.startswith("files: dialog %s " % key) or ln == "files: dialog %s" % key:
                    got.setdefault(key, ln[len("files: dialog %s " % key):])
                    break
        a, _, b = got.get("buttons", "OK|").partition("|")
        labels = [a.encode("latin-1")] + ([b.encode("latin-1")] if b else [])
        names = {"0": "normal", "1": "hover", "2": "pressed"}
        stc = t.get("st", "00")
        dlg = desktop_ref.desk_dialog_new(w, h, s, got.get("text", "").encode("latin-1"),
                                          got.get("text2", "").encode("latin-1"), labels, int(t.get("focus", 0)),
                                          t.get("ring") == "1", (names.get(stc[:1], "normal"),
                                                                 names.get(stc[1:2], "normal")),
                                          names.get(t.get("close", "0"), "normal"),
                                          got.get("text3", "").encode("latin-1"))
    return v, dlg


def glass_of(lines):
    """(see, alpha, frost) from the kernel's lines: 1.6a R3 (decision Q1):
    translucent windows need the background cache (see); 1.6a R4-2 (R-11):
    over the frosted copy unless the kernel logged "frosted copy off"
    (frost), at the strength of its "Desktop: glass" line (alpha; glass
    off: opaque). 1.6a R4-2c: the taskbar's glass the same."""
    see = not any(ln.startswith("Desktop: background not cached") for ln in lines)
    frost = not any(ln.startswith("Desktop: frosted copy off") for ln in lines)
    alpha = desktop_ref.WINDOW_SEE_A
    for ln in lines:
        mg = re.match(r"Desktop: glass (Subtle|Medium|Strong) \((\d+)/256\)$", ln.rstrip())
        if mg:
            alpha = int(mg.group(2))
        elif ln.startswith("Desktop: glass off"):
            see = False
    return see, alpha, frost


def theme_of(lines):
    """1.6a S4b: the model takes the theme of the kernel's last "Desktop:
    theme" line up to the screen (none: Dark, the default)."""
    last = next((ln for ln in reversed(lines) if ln.startswith("Desktop: theme ")), "")
    light = last.startswith("Desktop: theme Light")
    if light != desktop_ref.LIGHT:
        desktop_ref.set_light(light)
    # 1.6a S4c-2: the accent and the background the same way ("Desktop: accent NAME", "Desktop: background NAME",
    # also with " (saved)"; none: Blue, the wallpaper). "background not cached" is another line.
    acc = back = 0
    for ln in lines:
        mm = LOOK_LINE.match(ln)
        if mm and mm.group(1) == "accent":
            acc = desktop_ref.ACCENT_NAMES.index(mm.group(2))
        elif mm and mm.group(2) == "Wallpaper":
            back = 0
        elif mm and mm.group(2) in desktop_ref.BACKGROUND_NAMES:
            back = desktop_ref.BACKGROUND_NAMES.index(mm.group(2))
    desktop_ref.set_accent(acc)
    desktop_ref.set_background(back)


LOOK_LINE = re.compile(r"^Desktop: (accent|background) ([A-Z][a-z]+)(?: \(saved\))?$")
SETTINGS_STATE = re.compile(r"^settings: state ((?:[a-z]+=\d+ ?)+)$")       # desktop.c's desk_settings_log


def take(qmp, serial, dump, pointer_at):
    """One screen against the desktop with the last logged clock."""
    qmp.command("stop")
    w, h, pix = qmp.screendump(dump)
    HANDOVER["after"] = (w, h, pix)
    frame, clock = last_clock(serial)
    seen = markers(serial)
    desk = desk_from_lines(list(serial.lines), w, h)[0]    # 1.5 stage 15b: the icons as logged
    theme_of(list(serial.lines))                # 1.6a S4b
    qmp.command("cont")
    if clock is None:
        return w, h, -1, None, "no 'desktop: clock' line after a frame marker", seen
    want = desktop_ref.desktop(w, h, clock.encode("ascii"), desk, *glass_of(list(serial.lines)),
                               pointer=pointer_at)     # 1.6a R4-2c: a tile under the pointer magnified
    desc = "the desktop with the clock %s (frame %d), %d desktop icons" % (clock, frame, desk["layout"]["n"])
    if pointer_at is not None:
        want, pdesc = pointer_ref.paint(want, w, h, *pointer_at)
        desc += "; " + pdesc
    differ, first = fbcon_ref.compare(pix, want, w)
    if first is not None:
        desc += ", first at %d,%d: screen %s, reference %s" % first
    return w, h, differ, clock, desc, seen


def screen(qmp, serial, dump, n, pointer_at):
    tries = 0
    while True:
        tries += 1
        w, h, differ, clock, desc, seen = take(qmp, serial, dump, pointer_at)
        if differ == 0 or tries == 3:
            break
        t0 = time.monotonic()
        while markers(serial) == seen and time.monotonic() - t0 < 3:
            time.sleep(0.05)
        if markers(serial) == seen:
            break                       # no newer frame: the difference stands
    print("SCREEN %d size=%dx%d differ=%d clock=%s tries=%d (%s)" % (n, w, h, differ, clock, tries, desc),
          flush=True)


# ---- 1.3 stage 4a: the windows ----

# 1.5 stage 9: resize lines too.
# 1.5 stage 9b: snap, unsnap and shortcut lines too.
# 1.5 stage 15f (CHANGED): "desktop: taskbar pins N" left out (desktop.c's own line each time files_app
# lays the taskbar's pins out, after the window lines; the tpins step reads it); the pins' lines
# ("taskbar pin", "taskbar focus") are the window manager's and stay.
WIN_EVENT = re.compile(r"^desktop: (open|raise|focus|drag|close|minimise|restore|maximise|unmaximise|switch:|"
                       r"taskbar(?! pins )|resize|snap|unsnap|shortcut) ")
MENU_EVENT = re.compile(r"^desktop: (menu|dialog|M button|App grid)[ :]")      # 1.3 stage 5; 1.6a R4-3: App grid
# 1.5 stage 13: a Files menu's "opened" line (desktop.c's).
# 1.5 stage 15b: the desktop menu and the desktop icons' menus too.
# 1.5 stage 15c (note (17)): the window, taskbar, This PC and location menus too.
FILES_MENU_OPEN = re.compile(r"^desktop: menu ((?:Files|Trash) (?:item|space)|desktop|Desktop item|Trash icon|"
                             r"Window(?: maximised| min only| close only)?|"
                             r"Taskbar button minimised(?: no maximise)?|taskbar|This PC (?:card|space)|"
                             r"location(?: open only| properties only)?|Trash place|"
                             # 1.5 stage 15d (note (17)(c)): the path bar's, a text field's, the Console
                             # window's, the Text Viewer's, the About window's
                             r"path bar (?:part|folder shown)|text field|Console window|Text Viewer|"
                             r"About window|"
                             r"Files more) opened by "                  # 1.6a R3: the header's "..." menu
                             r"(the mouse|the keyboard) "
                             r"at \((-?\d+), (-?\d+)\) (\d+)x(\d+), greyed ([01]+) ticked ([01]+)"
                             r"(?: alt ([01]+))?")                  # 1.5 stage 15e: the rows shown as Unpin
# 1.5 stage 15e: files_app.c's pins lines (desktoplog).
PINS_LINE = re.compile(r"^files: pin (\d+) ([DFLEN]) (.*)$")
# 1.5 stage 15f: the taskbar's pins (files_app.c's fa_tpins_log; A an app's name), the tooltip (desktop.c).
TPINS_LINE = re.compile(r"^files: tpin (\d+) ([ADFLEN]) (.*)$")
TASK_PINS_SET = re.compile(r"^desktop: taskbar pins (\d+)$")
TIP_LINE = re.compile(r"^desktop: tooltip '(.*)' shown at \((-?\d+), (-?\d+)\) (\d+)x(\d+)$")
TPIN_APP_ICONS = {"Files": "folder", "Console": "console", "About": "about", "Settings": "settings"}   # 1.6a S4c-2
# 1.5 stage 14b: desktop.c's pointer lines (desktoplog).
POINTER_KIND = re.compile(r"^desktop: pointer ([a-z-]+) (?:at \(-?\d+, -?\d+\)|\(.*\))$")


def files_tree_line(ln):
    """1.5 stage 15c: files_app.c's "files: tree N icon|name ..." line as
    [(icon, name bytes)]; a name may hold spaces ("No disk in use"), so
    the line is cut at each " memory|", " disk|" or " cd|"."""
    parts = re.split(r" (memory|disk|cd)\|", ln[len("files: tree "):])
    n = int(parts[0])
    rows = [(parts[i], parts[i + 1].encode("latin-1")) for i in range(1, len(parts) - 1, 2)]
    if len(rows) != n:
        raise RuntimeError("a files: tree line with %d rows for %d: %r" % (len(rows), n, ln))
    return rows


def parse_state(text):
    """1.5 stage 13: a "files: state" line's keys and values; a value may
    hold spaces (a button's name), so it ends where the next " key=" starts."""
    return dict(w.split("=", 1) for w in re.split(r" (?=[a-z]+=)", text) if "=" in w)
ABOUT_VALUE = re.compile(r"^desktop: about (Version|Boot loader|Display|Memory|Mode): (.*)$")


class Windows:
    """The model (desktop_ref.WM) and what follows it: the last serial line
    that showed a change, the About window's logged values."""

    def __init__(self, size, about, shadow=None):
        self.w, self.h = size
        self.s = desktop_ref.scale_of(self.w, self.h)
        self.wm = desktop_ref.WM(self.w, self.h, self.s)
        self.sync = 0                   # the serial line after which the next frame shows the model
        self.drags = 0
        self.resizes = 0                # 1.5 stage 9: RESIZE lines
        self.shadow = shadow            # 1.3 stage 4b: vga_shadow's physical address (hex), or None
        self.console_size = desktop_ref.console_size(self.s)
        if about:
            aw, ah = desktop_ref.about_size(self.s)
            self.wm.open("About", aw, ah, True, desktop_ref.WINDOW_BUTTONS["About"])
        self.menus = desktop_ref.Menus(self.wm)            # 1.3 stage 5
        self.mods = set()                                   # 1.5 stage 8: the modifiers held
        self.serial = None                                  # 1.5 stage 12 (main sets it)
        self.lines_cut = None                               # wtake: the lines up to the screen
        self.key_cut = None                                 # mark_send: the lines before the last key sent
        self.files_nomem = False
        self.viewer_bytes = b""
        self.click_t = None                                 # 1.5 stage 8: when the last title click ended
        self.menus.desk_greyed = self.desk_greyed           # 1.5 stage 15b
        self.menus.child_bits = self.child_bits             # 1.6a D2
        self.menus.icon_at = self.desk_icon_at
        self.dmenu_at = 0                                   # the line after the last desktop menu's "opened"
        self.menus.panel_pins = self.panel_pins             # 1.5 stage 15e
        self.pmenu_at = 0                                   # the line after the last M panel's "opened"
        self.key_dialog = False                             # the desktop's dialog open when the key was sent

    def desk_lines(self):
        """1.5 stage 15b: (desk_view, dialog) from the lines up to the cut."""
        if self.serial:
            self.serial.poll()
        return desk_from_lines(self.cut_lines(), self.w, self.h)

    def dialog_open(self):
        """1.5 stage 15b (D3): the desktop's dialog is open (its last
        "files: dialog" line up to now is not "closed"): it is modal, so
        the model's menus and windows see no packet and no key."""
        if self.serial:
            self.serial.poll()
        for ln in reversed(self.serial.lines if self.serial else []):
            if ln.startswith("files: dialog "):
                return ln != "files: dialog closed"
        return False

    def desk_icon_at(self, x, y):
        """Whether (x, y) is on a desktop icon (the kernel's icons now)."""
        return desktop_ref.desk_at(self.desk_lines()[0]["layout"], x, y) >= 0

    def desk_greyed(self):
        """The desktop menu's greyed rows: the kernel's own, from its
        "desktop: menu desktop opened by the mouse ..." line (the packet
        that opened it has been sent). With no serial log (tests/
        screen_ref.py's VirtualBox desktop group: one normal boot of the
        real ISO, the default path in Live mode, the resting empty disk):
        Paste alone (0x08, "0001000"; 1.6a D2, CHANGED: row 3, it was row
        2): the default path makes the Live home
        folders when the desktop starts (files_app_live_home), so
        /home/user/Desktop exists and can change, and its first reading
        ends in the desktop loop's first passes, long before the session's
        right click; nothing is cut or copied before it, so the clipboard
        is empty; Refresh, Open Console and About Madire OS are never
        greyed (files_ops_greyed, FILES_OPS_MENU_DESKTOP)."""
        if not self.serial:
            return 0x08
        i = self.serial.wait(lambda l: l.startswith("desktop: menu desktop opened by the mouse "), 20,
                             max(self.dmenu_at, self.sync))
        if i is None:
            raise RuntimeError("no 'desktop: menu desktop opened by the mouse' line")
        self.dmenu_at = i + 1
        g = FILES_MENU_OPEN.match(self.serial.lines[i]).groups()
        return sum(1 << k for k, c in enumerate(g[6]) if c == "1")

    def child_bits(self, kind):
        """1.6a D2 (files_app_desk_child): (greyed, ticked) of a desktop
        child menu's rows, predicted from the settings the icons show: the
        size's dot, the three ticks, Align greyed while Auto arrange is on;
        nothing to sort while the icons are hidden. New's rows need the
        Desktop folder's state: they are live unless the kernel's last
        "desktop: menu desktop" line greys New (a boot with no Desktop
        folder)."""
        st = self.desk_lines()[0].get("settings", {"size": 0, "auto": 0, "align": 1, "show": 1})
        if kind == "View":
            size = {1: 1, 0: 2, 2: 4}[st["size"]]
            return 0x10 if st["auto"] else 0, size | st["auto"] << 3 | st["align"] << 4 | st["show"] << 5
        if kind == "Sort by":
            return 0 if st["show"] else 0xF, 0
        return 0, 0

    def panel_pins(self):
        """1.5 stage 15e: the M panel's pins as the kernel opened it: the
        last "files: pins" block before its "desktop: menu M panel opened"
        line (the packet or key that opened it has been sent); none with
        no serial log (tests/screen_ref.py: a normal Live boot, no pins)."""
        if not self.serial:
            return []
        i = self.serial.wait(lambda l: l.startswith("desktop: menu M panel opened by "), 20,
                             max(self.pmenu_at, self.sync))
        if i is None:
            raise RuntimeError("no 'desktop: menu M panel opened' line")
        self.pmenu_at = i + 1
        lines = self.serial.lines
        j = i - 1
        while j >= 0 and not lines[j].startswith("files: pins "):
            j -= 1
        if j < 0:
            return []
        n, out = int(lines[j].split()[2]), []
        for ln in lines[j + 1:i]:
            mm = PINS_LINE.match(ln)
            if mm and len(out) < n:
                out.append(desktop_ref.pin_tile(mm.group(2), mm.group(3).encode("latin-1")))
        return out

    def after_menus(self):
        """1.5 stage 15b (D9): the M menu's Files row chosen opens Files.
        1.5 stage 15e: Unpin from M panel on a tile's menu: the pin taken
        out, the panel left open (desktop.c's ui_menus_panel_refresh)."""
        if self.menus.done == "files":
            self.menus.done = None
            self.files_open()
        elif self.menus.done == "settings":             # 1.6a S4c-2: the M menu's, the App grid's
            self.menus.done = None
            self.settings_open()
        # 1.5 stage 15f: a pin's button clicked (or Enter on it), or a Taskbar pin menu's Open: an app's
        # window opened (desktop.c's desk_pin_open); a folder's or a file's comes with the fopen or vopen step.
        p = self.wm.take_pin_open()
        if p < 0 and self.menus.done == "f_open" and self.menus.done_pin >= 0:
            p, self.menus.done = self.menus.done_pin, None
        if self.menus.done_pin >= 0:
            self.menus.done_pin = -1
        if 0 <= p < len(self.wm.pins):
            key = self.wm.pins[p]["key"]
            if key == "Files":
                self.files_open()
            elif key == "Settings":                     # 1.6a S4c-2
                self.settings_open()
            elif key in ("Console", "About"):
                self.menus.wm_open(key)
        if self.menus.done_tile >= 0:
            tile, self.menus.done_tile = self.menus.done_tile, -1
            if self.menus.done == "unpin":
                self.menus.done = None
                self.menus.panel_refresh(tile)

    def desk_key(self, qcode, pressed):
        """1.5 stage 15b (D6, files_app_desk_key): with no window focused,
        True if the desktop's icons take the key (judged on the lines before
        it was sent): a modifier alone; any key during a gesture or a
        rename; pressed: F5, the arrows, Home, End, F2, Delete, Alt+Enter,
        Ctrl+X, C, V and A, the Menu key, Shift+F10, and Enter on a
        selected focused icon (before 1.6 stage 2 Enter otherwise opened the
        Console window). 1.6 stage 2: type-to-select (a letter or a digit, no Ctrl, no Alt)
        and every other pressed key are taken too; only a release is not.
        Whatever it says, desktop.c now does nothing more with the key
        (deskkeys_route): its answer is no longer used to open the Console
        window. The selection type-to-select makes is read from the
        kernel's "files: desk state" lines, as every desktop selection is."""
        if qcode in ("shift", "shift_r", "ctrl", "ctrl_r", "alt", "alt_r"):
            return True
        cut, self.lines_cut = self.lines_cut, self.key_cut
        try:
            v = self.desk_lines()[0]
            gesture = v["band"] is not None or v["renaming"] >= 0 or \
                (self.drag_badge() is not None and self.drag_badge()[2])
        finally:
            self.lines_cut = cut
        if gesture:
            return True
        if not pressed:
            return False
        mods = self.mods
        ctrl = bool(mods & {"ctrl", "ctrl_r"}) and not mods & {"alt", "alt_r"}
        alt = bool(mods & {"alt", "alt_r"}) and not mods & {"ctrl", "ctrl_r"}
        shift = bool(mods & {"shift", "shift_r"})
        plain = not mods & {"ctrl", "ctrl_r", "alt", "alt_r"}
        # compose: the Menu key's qcode
        if plain and qcode in ("f5", "up", "down", "left", "right", "home", "end", "f2", "delete", "compose"):
            return True
        if plain and shift and qcode == "f10":
            return True
        if ctrl and shift and qcode in ("2", "3", "4"):         # 1.6a D2: the icons' sizes
            return True
        if qcode in ("ret", "kp_enter"):
            if alt:
                return True
            c = v["cursor"]
            return plain and c >= 0 and c in v["sel"]
        return ctrl and qcode in ("x", "c", "v", "a")

    def changed(self, before):
        """True if the model's look changed since `before` (its state())."""
        return self.state() != before

    def state(self):
        return [(w["name"], w["r"], w["close"], w is self.wm.focus, w["min"], w["max"], w["task"], w["minimised"],
                 w["maximised"]) for w in self.wm.z] + [self.menus.state(), self.wm.switching,
                                                        self.wm.target and self.wm.target["name"]]

    def target(self, where):
        d = lambda n: desktop_ref.px(n, self.s)  # noqa: E731
        mn = self.menus                                 # 1.3 stage 5
        if where == "m":
            c = mn.m_cell
            return c[0] + c[2] // 2, c[1] + c[3] // 2
        # 1.6a R4-3: the App grid button; with the App grid open, its item NAME (gitem@NAME), its
        # search field (gfield), its page dot I (gdot@I)
        if where == "apps":
            c = mn.apps_cell
            if c[2] <= 0:
                raise RuntimeError("no App grid button (model)")
            return c[0] + c[2] // 2, c[1] + c[3] // 2
        if where.startswith("gitem@") or where == "gfield" or where.startswith("gdot@"):
            if not mn.grid_open:
                raise RuntimeError("no App grid (model)")
            g = mn.grid
            if where == "gfield":
                c = desktop_ref.agrid_field(g)
            elif where.startswith("gdot@"):
                c = desktop_ref.agrid_dot_cell(g, int(where[5:]))
            else:
                labels = [lab.decode() for lab in desktop_ref.MENU_DEFS["M"]["labels"][:desktop_ref.MENU_APPS]]
                c = desktop_ref.agrid_cell(g, labels.index(where[6:]))
            if c[2] <= 0:
                raise RuntimeError("%s not shown (model)" % where)
            return c[0] + c[2] // 2, c[1] + c[3] // 2
        if where.startswith("set@"):                    # 1.6a S4c-2: a control of the Settings window
            return self.settings_target(where[4:])
        if where.startswith("pdot@"):                   # 1.5 stage 15e: the M panel's page dot I
            if not mn.menu or mn.menu["kind"] != "M" or desktop_ref.panel_pages(mn.menu) < 2:
                raise RuntimeError("no page dots (model)")
            c = desktop_ref.panel_dot_cell(mn.menu, int(where[5:]))
            return c[0] + c[2] // 2, c[1] + c[3] // 2
        if where.startswith("row@"):
            if not mn.menu:
                raise RuntimeError("no open menu (model)")
            labels = desktop_ref.menu_labels(mn.menu)  # 1.5 stage 15e: the M panel's tiles too
            lab, of = where[4:].encode("latin-1"), mn.menu
            if lab not in labels and mn.parent is not None:     # 1.6a D2: the parent's row
                labels, of = desktop_ref.menu_labels(mn.parent), mn.parent
            r = desktop_ref.menu_row_rect(of, labels.index(lab))
            return r[0] + r[2] // 2, r[1] + r[3] // 2
        if where.startswith("btn@") or where == "dlgclose":
            if not mn.dlg:
                raise RuntimeError("no dialog (model)")
            if where == "dlgclose":
                c = self.wm.close_rect(mn.dlg["r"])
            else:
                # 1.5 stage 6: the power dialog's three buttons, by label.
                labels = [lab.decode() for lab in desktop_ref.DIALOG_LABELS]
                c = desktop_ref.dialog_button(mn.dlg["r"], self.s, labels.index(where[4:]))
            return c[0] + c[2] // 2, c[1] + c[3] // 2
        if where.startswith("tbtn@"):                   # 1.5 stage 15f: taskbar button K (the pins first)
            c = desktop_ref.task_rect(self.wm, int(where[5:]))
            if c[2] <= 0:
                raise RuntimeError("no taskbar button %s (model)" % where[5:])
            return c[0] + c[2] // 2, c[1] + c[3] // 2
        if where == "tbspace":                          # 1.5 stage 15c: the empty taskbar
            k = len(desktop_ref.task_slots(self.wm))    # 1.5 stage 15f: after the pins too
            x0 = desktop_ref.task_rect(self.wm, k)[0] if k else self.wm.task_x0
            x = (x0 + mn.clock[0]) // 2
            y = self.wm.bar + (self.h - self.wm.bar) // 2
            if x >= mn.clock[0] - d(16) or x < x0:
                raise RuntimeError("no empty taskbar space (model)")
            return x, y
        if where.split("@")[0] in ("fbtn", "fplace", "fpath", "fitem", "fempty", "fcard", "ffield",   # 1.5 stage 12; 14b
                                   "ftree", "ftrow"):                                                  # 1.5 stage 15c
            fw = next((w for w in self.wm.z if w["name"] == "Files"), None)
            if fw is None:
                raise RuntimeError("no Files window (model)")
            v = self.files_view(fw["r"])
            L = desktop_ref.files_layout(fw["r"], self.s, v if v.get("mode") != "nomem" else {"bar": "none"})
            part, _, arg = where.partition("@")
            if part == "fbtn":                  # 1.5 stage 14b: where the view puts it (This PC's Open)
                r = desktop_ref.files_brect(L, v, desktop_ref.FILES_PART_NAMES[arg])
            elif part == "fcard":               # 1.5 stage 14b: This PC's card
                r = desktop_ref.files_card_rect(L, self.s, int(arg))
            elif part == "fplace":
                r = desktop_ref.files_place_rect(L, self.s, int(arg))
            elif part == "ftree":               # 1.5 stage 15c: This PC's chevron (the row's last 36 dp)
                pc = desktop_ref.files_place_rect(L, self.s, 8)
                r = (pc[0] + pc[2] - d(36), pc[1], d(36), pc[3])
            elif part == "ftrow":               # 1.5 stage 15c: the tree's row J (the kernel's rows)
                if not v.get("tree_open") or int(arg) >= len(v.get("tree") or []):
                    raise RuntimeError("no tree row %s (kernel lines)" % arg)
                r = desktop_ref.files_tree_rect(L, self.s, int(arg))
                sd = L["side"]
                if r[1] + r[3] > sd[1] + sd[3]:
                    raise RuntimeError("tree row %s is cut by the sidebar's bottom (model)" % arg)
            elif part == "fpath":
                t, cx, _ = v["pb"][3][int(arg)]
                f = desktop_ref.font(self.s, False)     # 1.6a R2: the bar's units, the part measured
                r = (L["path"][0] + d(32) + desktop_ref.files_pb_x(f, cx), L["path"][1],
                     desktop_ref.files_pb_measure(f, t), L["path"][3])
            elif part == "fitem":
                r = v["list"].item_rect(int(arg))
            elif part == "ffield":              # 1.5 stage 14b: the rename field (the I-beam)
                if v.get("field") is None:
                    raise RuntimeError("no rename field (model)")
                r = desktop_ref.files_field_rect(v["list"], v["list"].cursor)
            else:
                b = v["list"].body()
                r = (b[0] + d(200), b[1] + b[3] - d(16), 2, 2)
            return r[0] + r[2] // 2, r[1] + r[3] // 2
        if where.split("@")[0] in ("dicon", "dname", "dfield", "dspace", "dbtn", "dcell"):     # 1.5 stage 15b
            dv, dlg = self.desk_lines()
            lay = dv["layout"]
            part, _, arg = where.partition("@")
            if part == "dcell":                 # 1.6a D1: the centre of grid cell (col, row)
                col, _, row = arg.partition(",")
                r = desktop_ref.desk_cell_rect(lay, int(col), int(row))
                x, y = r[0] + r[2] // 2, r[1] + r[3] // 2
                if self.wm.hit(x, y)[0] != "desktop":
                    raise RuntimeError("%s is under a window (model)" % where)
                return x, y
            if part == "dbtn":
                if dlg is None:
                    raise RuntimeError("no desktop dialog (kernel lines)")
                b = [lab.decode("latin-1") for lab in dlg["labels"]].index(arg)
                r = desktop_ref.desk_dialog_button(dlg["r"], self.s, len(dlg["labels"]), b)
            elif part == "dfield":
                if dv["renaming"] < 0:
                    raise RuntimeError("no desktop rename field (kernel lines)")
                r = desktop_ref.desk_field_rect(lay, dv["renaming"])
            elif part == "dspace":
                if lay["n"] == 0 or lay.get("at") is not None:  # 1.6a D2: hidden, or free places: the right half
                    c = (self.w // 2, 0, 0, 0)
                else:
                    c = desktop_ref.desk_cell(lay, lay["n"] - 1)
                x, y = c[0] + c[2] + d(24), self.wm.bar - d(24)
                if self.wm.hit(x, y)[0] != "desktop" or desktop_ref.desk_at(lay, x, y) >= 0:
                    raise RuntimeError("the desktop's space at (%d, %d) is not free (model)" % (x, y))
                return x, y
            else:
                c = desktop_ref.desk_cell(lay, int(arg))
                if c[2] == 0:
                    raise RuntimeError("no desktop icon %s (kernel lines)" % arg)
                r = c if part == "dicon" else (c[0], c[1] + d(62), c[2], d(8))
            x, y = r[0] + r[2] // 2, r[1] + r[3] // 2
            if part != "dbtn" and self.wm.hit(x, y)[0] != "desktop":
                raise RuntimeError("%s is under a window (model)" % where)
            return x, y
        if "@" in where and where.split("@")[0] in ("min", "max", "close", "task"):     # 1.5 stage 8
            part, name = where.split("@")
            win = next((w for w in self.wm.z if w["name"] == name), None)
            if win is None:
                raise RuntimeError("no open window %s (model)" % name)
            if part == "task":                  # 1.5 stage 15f: its button after the pins (or a pin's)
                c = desktop_ref.task_rect(self.wm, next(k for k, (_, w) in enumerate(desktop_ref.task_slots(self.wm))
                                                        if w is win))
            else:
                c = desktop_ref.part_rect(win["r"], self.s, win["buttons"],
                                          {"min": "minimise", "max": "maximise", "close": "close"}[part])
                if c is None or win["minimised"]:
                    raise RuntimeError("window %s has no %s button shown (model)" % (name, part))
            return c[0] + c[2] // 2, c[1] + c[3] // 2
        if "@" in where and where.split("@")[0].startswith("edge-"):    # 1.5 stage 9: the grab band
            part, name = where.split("@")
            want = EDGE_SIDES.get(part[5:])
            win = next((w for w in self.wm.z if w["name"] == name), None)
            if want is None or win is None:
                raise RuntimeError("no side %r or no open window %s (model)" % (part[5:], name))
            r, b = win["r"], d(8)
            x = (r[0] + b // 2 if want & desktop_ref.EDGE_LEFT else
                 r[0] + r[2] - 1 - b // 2 if want & desktop_ref.EDGE_RIGHT else r[0] + r[2] // 2)
            y = (r[1] + b // 2 if want & desktop_ref.EDGE_TOP else
                 r[1] + r[3] - 1 - b // 2 if want & desktop_ref.EDGE_BOTTOM else r[1] + r[3] // 2)
            if not (0 <= x < self.w and 0 <= y < self.wm.bar) or self.wm.hit(x, y) != ("resize", win) or \
                    self.wm.edges(win, x, y) != want:
                raise RuntimeError("%s's %s band not under the pointer at (%d, %d) (model)" % (name, part[5:], x, y))
            return x, y
        if "@" in where:                # 1.3 stage 4b: a named window's own visible point
            part, name = where.split("@")
            win = next((w for w in self.wm.z if w["name"] == name), None)
            if win is None:
                raise RuntimeError("no open window %s (model)" % name)
            r, tb = win["r"], d(32)
            ys = [r[1] + d(16)] if part == "title" else range(r[1] + tb + d(8), r[1] + r[3] - d(8), d(8))
            for y in ys:
                for x in range(r[0] + d(8), r[0] + r[2] - tb - d(8), d(8)):
                    if 0 <= x < self.w and 0 <= y < self.wm.bar and self.wm.hit(x, y) == (part, win):
                        return x, y
            raise RuntimeError("no visible point of %s's %s (model)" % (name, part))
        if where == "desktop":
            # 1.5 stage 15b (CHANGED): never on a desktop icon (the Trash is in
            # the top left corner now: a click there would select it).
            lay = self.desk_lines()[0]["layout"]
            for x, y in ((d(8), d(8)), (self.w - d(8), d(8)), (d(8), self.wm.bar - d(8)),
                         (self.w - d(8), self.wm.bar - d(8))):
                if self.wm.hit(x, y)[0] == "desktop" and not (mn.menu and self.wm.inside(mn.menu["r"], x, y)) and \
                        desktop_ref.desk_at(lay, x, y) < 0:
                    return x, y
            raise RuntimeError("no corner of the desktop outside every window")
        r = self.wm.z[-1]["r"]
        top = self.wm.z[-1]
        if where in ("title", "title-right") and top.get("header"):
            # 1.6a R3-2: a header window (Files) has no title bar: its title is
            # the header's grip (ui_wm_hit; fa_grip_set), so "title" is the
            # grip's middle and "title-right" 8 dp before the grip's right end.
            # 1.6a S4c-2: Settings' header is the grip up to its buttons.
            self.files_hit_view()
            if top["name"] == "Settings":
                g = (r[0], r[1], desktop_ref.part_rect(r, self.s, top["buttons"], "minimise", True)[0] - r[0],
                     desktop_ref.head_h(self.s, True))
            else:
                g = desktop_ref.files_layout(r, self.s, top.get("view") or {"bar": "none"})["grip"]
            if g[2] <= d(16):
                raise RuntimeError("the grip too narrow at %r (model)" % (g,))
            x = g[0] + g[2] // 2 if where == "title" else g[0] + g[2] - d(8)
            if self.wm.hit(x, g[1] + g[3] // 2) != ("title", top):
                raise RuntimeError("the grip not under the pointer at (%d, %d) (model)" % (x, g[1] + g[3] // 2))
            return x, g[1] + g[3] // 2
        if where == "title":
            return r[0] + d(100), r[1] + d(16)
        if where == "title-right":                      # the title bar's right end, before its buttons
            # 1.5 stage 8: 8 dp before the leftmost title-bar button (was r.x + 312 dp,
            # 8 dp before the close button of a 352 dp window).
            top = self.wm.z[-1]
            return r[0] + r[2] - (1 + len(top["buttons"])) * d(32) - d(8), r[1] + d(16)
        if where == "close":
            c = self.wm.close_rect(r)
            return c[0] + c[2] // 2, c[1] + c[3] // 2
        if where == "body":
            return r[0] + d(40), r[1] + d(250)
        raise ValueError("unknown place %r" % where)

    def files_open(self):
        """1.5 stage 12: Super+E: Files opened (files_app_open: its size, or
        the no-memory message's), or activated if it is open."""
        win = next((w for w in self.wm.z if w["name"] == "Files"), None)
        if win is not None:
            self.wm.activate(win)
            return
        d = lambda n: desktop_ref.px(n, self.s)  # noqa: E731
        if self.files_nomem:
            win = self.wm.open("Files", d(480), d(120), False, (), ("folder", b"Files"))
            win["resizable"] = False
            return
        w, h = min(d(desktop_ref.FILES_W), self.w), min(d(desktop_ref.FILES_H), self.wm.bar)
        win = self.wm.open("Files", w, h, False, ("min", "max"), ("folder", b"Files"))
        win["resizable"] = True
        win["min_size"] = (min(d(480), w), min(d(320), h))

    def settings_open(self):
        """1.6a S4c-2 (desktop.c's desk_open_settings): the one Settings
        window opened, or activated if it is open."""
        win = next((w for w in self.wm.z if w["name"] == "Settings"), None)
        if win is not None:
            self.wm.activate(win)
            return
        w, h, low = desktop_ref.settings_size(self.w, self.wm.bar, self.s)
        win = self.wm.open("Settings", w, h, True, desktop_ref.WINDOW_BUTTONS["Settings"])
        win["resizable"] = True
        win["min_size"] = low

    def settings_view(self):
        """The Settings window's state: the kernel's last "settings: state"
        line up to the screen; the About values as it logged them."""
        st, about = None, {}
        for ln in self.cut_lines():
            mm = SETTINGS_STATE.match(ln)
            if mm:
                st = {k: int(v) for k, v in (w.split("=") for w in mm.group(1).split())}
            mm = ABOUT_VALUE.match(ln)
            if mm:
                about[mm.group(1)] = mm.group(2).encode("latin-1")
        if st is None:
            raise RuntimeError("no 'settings: state' line")
        return desktop_ref.settings_state(
            page=st["page"], light=bool(st["light"]), accent=st["accent"], background=st["bg"], glass=st["glass"],
            note=st["note"], desk_on=bool(st["desk"]), size=st["size"], auto=bool(st["auto"]), align=bool(st["align"]),
            show=bool(st["show"]), focus=st["focus"], hover=st["hover"], ring=bool(st["ring"]),
            about=tuple(about[k] for k in ("Version", "Boot loader", "Display", "Memory", "Mode")))

    def settings_target(self, name):
        """set@NAME: the middle of the Settings window's control NAME
        (nav-Colours, card-2, mode-1, accent-5, glass-0, tile-3, size-2,
        auto, align, show, copy) on the page it shows."""
        win = next((w for w in self.wm.z if w["name"] == "Settings"), None)
        if win is None:
            raise RuntimeError("no Settings window (model)")
        group, _, k = name.partition("-")
        k = desktop_ref.SET_PAGES.index(k) if group == "nav" else int(k or 0)
        first, n = desktop_ref.SET_GROUPS[group]
        c = desktop_ref.settings_rect(self.settings_view(), self.s, win["r"], first + k) if k < n else None
        if c is None:
            raise RuntimeError("no control %s on the Settings page (model)" % name)
        x, y = c[0] + c[2] // 2, c[1] + c[3] // 2
        if self.wm.hit(x, y) != ("body", win):
            raise RuntimeError("the control %s is not visible at (%d, %d) (model)" % (name, x, y))
        return x, y

    def viewer_open(self, title):
        """1.5 stage 12: the Text Viewer opened by Files (files_app.c)."""
        win = next((w for w in self.wm.z if w["name"] == "Text Viewer"), None)
        if win is not None:
            win["look"] = ("textfile", title)
            return
        d = lambda n: desktop_ref.px(n, self.s)  # noqa: E731
        w, h = min(d(desktop_ref.VIEWER_W), self.w), min(d(desktop_ref.VIEWER_H), self.wm.bar)
        win = self.wm.open("Text Viewer", w, h, True, ("min", "max"), ("textfile", title))
        win["resizable"] = True
        win["min_size"] = (min(d(320), w), min(d(240), h))

    def files_lines(self):
        """The kernel's latest Files lines: (state dict, path (view, bytes),
        status (error, bytes), field (pos, first, bytes) or None, panel or
        None, items [(kind, size, mtime, name)], truncated)."""
        if self.serial:
            self.serial.poll()
        lines = self.serial.lines if self.serial else []
        if self.lines_cut is not None:
            lines = lines[:self.lines_cut]
        st, path, status, field, panel, items, trunc = {}, (0, b""), (0, b""), None, None, [], False
        self.ask = {}                   # 1.5 stage 13: the question's lines
        self.trash_cols = {}            # 1.5 stage 13: item -> (location, restorable, date)
        self.pc, self.cards = None, {}  # 1.5 stage 14b: This PC (n, sel, hover) and its cards
        self.band, self.drop = None, None   # 1.5 stage 14b: the band (x, y, w, h); the drop (item, place)
        self.tree, self.cardpanel = None, None  # 1.5 stage 15c: [(icon, name)]; (card, [6 values])
        self.cut = None                 # 1.6a R3: the items drawn cut (a set), only while any is
        k = len(lines) - 1
        while k >= 0 and not lines[k].startswith("files: state "):
            k -= 1
        if k >= 0:
            st = parse_state(lines[k][len("files: state "):])      # 1.5 stage 13: values with spaces
            j = k - 1
            while j >= 0 and lines[j].startswith("files: ") and not lines[j].startswith("files: state "):
                ln = lines[j]
                if ln.startswith("files: path ") and path == (0, b""):
                    v, _, rest = ln[len("files: path "):].partition(" ")
                    path = (int(v), rest.encode("latin-1"))
                elif ln.startswith("files: status "):
                    e, _, rest = ln[len("files: status "):].partition(" ")
                    status = (int(e), rest.encode("latin-1"))
                elif ln.startswith("files: field "):            # 1.5 stage 13: and its selection
                    a, b, c, rest = (ln[len("files: field "):].split(" ", 3) + [""])[:4]
                    field = (int(a), int(b), rest.encode("latin-1"), c)
                elif ln.startswith("files: ask "):              # 1.5 stage 13: the question
                    self.ask.setdefault("line1", ln[len("files: ask "):].encode("latin-1"))
                elif ln.startswith("files: ask2 "):
                    self.ask.setdefault("line2", ln[len("files: ask2 "):].encode("latin-1"))
                elif ln.startswith("files: asklabel "):
                    self.ask.setdefault("label", ln[len("files: asklabel "):].encode("latin-1"))
                elif ln.startswith("files: panel "):
                    kd, sz, mt, rest = ln[len("files: panel "):].split(" ", 3)
                    panel = (kd, int(sz), int(mt), rest.encode("latin-1"))
                elif ln.startswith("files: pc ") and self.pc is None:      # 1.5 stage 14b
                    self.pc = tuple(int(v) for v in ln.split()[2:5])
                elif ln.startswith("files: card "):
                    k, ic, bar, ro, used, total, name = ln[len("files: card "):].split(" ", 6)
                    self.cards.setdefault(int(k), {"icon": ic, "bar": bar == "bar=1", "ro": ro == "ro=1",
                                                   "used": int(used[5:]), "total": int(total[6:]),
                                                   "name": name.encode("latin-1")})
                elif ln.startswith("files: band ") and self.band is None and ln.split()[2].lstrip("-").isdigit():
                    self.band = tuple(int(v) for v in ln.split()[2:6])
                elif ln.startswith("files: drop ") and self.drop is None and ln.split()[2].lstrip("-").isdigit():
                    self.drop = tuple(int(v) for v in ln.split()[2:4])
                elif ln.startswith("files: cut ") and self.cut is None:      # 1.6a R3
                    self.cut = set(int(x) for x in ln[len("files: cut "):].split(",") if x.isdigit())
                elif ln.startswith("files: tree ") and self.tree is None:     # 1.5 stage 15c
                    self.tree = files_tree_line(ln)
                elif ln.startswith("files: cardpanel ") and self.cardpanel is None:
                    k, _, rest = ln[len("files: cardpanel "):].partition(" ")
                    self.cardpanel = (int(k), [x.encode("latin-1") for x in rest.split("|")])
                j -= 1
        i = len(lines) - 1
        while i >= 0 and not lines[i].startswith("files: items "):
            i -= 1
        if i >= 0:
            n, t = (int(v) for v in lines[i].split()[2:4])
            trunc = t == 1
            for ln in lines[i + 1:i + 1 + n]:
                _, _, idx, kd, sz, mt, rest = (ln.split(" ", 6) + [""])[:7]
                items.append((kd, int(sz), int(mt), rest.encode("latin-1")))
            for ln in lines[i + 1 + n:i + 1 + 3 * n]:          # 1.5 stage 13: the Trash's columns
                if ln.startswith("files: tloc "):
                    idx, _, loc = ln[len("files: tloc "):].partition(" ")
                    self.trash_cols.setdefault(int(idx), [b"", 0, b""])[0] = loc.encode("latin-1")
                elif ln.startswith("files: tdate "):
                    idx, r, date = (ln[len("files: tdate "):].split(" ", 2) + [""])[:3]
                    c = self.trash_cols.setdefault(int(idx), [b"", 0, b""])
                    c[1], c[2] = int(r), date.encode("latin-1")
        return st, path, status, field, panel, items, trunc

    def files_hit_view(self):
        """1.6a R3-2: give the model's Files window the view its grip is laid
        out with (fa_grip_set: This PC's header has fewer buttons, so its path
        field is wider and its grip narrower than a folder's), from the
        kernel's latest Files lines, before a press or a title target."""
        fw = next((w for w in self.wm.z if w["name"] == "Files"), None)
        if fw is None:
            return
        st = self.files_lines()[0]
        if not st or st.get("mode") == "nomem" or self.files_nomem:
            fw["view"] = {"bar": "none"}
        else:
            fw["view"] = {"bar": st.get("bar", "none"), "trash": st.get("trash") == "1",
                          "thispc": self.pc is not None, "tree_open": self.tree is not None,
                          "tree": self.tree}

    def files_view(self, r):
        """The Files window's view at r (ui_files_draw's), from its lines."""
        import files_ref
        st, (pv, path), (err, status), field, panel, items, trunc = self.files_lines()
        if not st or st.get("mode") == "nomem" or self.files_nomem:
            return {"mode": "nomem"}
        s = self.s
        bar = st.get("bar", "none")
        L = desktop_ref.files_layout(r, s, {"bar": bar, "trash": st.get("trash") == "1",     # 1.6a R3: the view's
                                            "thispc": self.pc is not None, "tree_open": self.tree is not None,
                                            "tree": self.tree})
        kinds ={"D": files_ref.K_DIR, "F": files_ref.K_FILE, "L": files_ref.K_LINK}
        home = path == b"/home/user"
        emblems = {b"Desktop": "desktop", b"Documents": "documents", b"Downloads": "downloads",
                   b"Pictures": "pictures", b"Music": "music", b"Videos": "videos"}
        sel = set(int(v) for v in st.get("sel", "-").split(",") if v.isdigit())
        rows = []
        trash = st.get("trash") == "1"                  # 1.5 stage 13: the Trash view's columns
        for i, (kd, size, mtime, name) in enumerate(items):
            if trash:
                loc, _, date = self.trash_cols.get(i, [b"", 0, b""])
                ic = "folder" if kd == "D" else "link" if kd == "L" else \
                    "textfile" if files_ref.type_text(kinds[kd], name) == "Text file" else "file"
                rows.append([name, None, loc, date, ic, i in sel])
                continue
            typ = files_ref.type_text(kinds[kd], name)
            ic = ("folder" if not (home and name in emblems) else emblems[name]) if kd == "D" else                 "link" if kd == "L" else "textfile" if typ == "Text file" else "file"
            rows.append([name, None if kd == "D" else files_ref.size_text(size).encode(), typ.encode(),
                         files_ref.date_text(mtime).encode(), ic, i in sel])
        for i, row in enumerate(rows):  # 1.6a R3: the items drawn cut (files_app.c's "files: cut")
            row.append(self.cut is not None and i in self.cut)
        if trunc:
            rows.append([b"Showing the first 1000 items of this folder.", None, None, None, None, len(items) in sel])
        if st.get("reading") == "1":
            rows = []
        lv = desktop_ref.ListView(st.get("view", "list"), rows,
                                  desktop_ref.TRASH_TITLES if trash else desktop_ref.LIST_TITLES, L["content"], s)
        lv.wide = trash
        lv.top, lv.cursor = int(st.get("top", 0)), int(st.get("cursor", 0))
        lv.ring = st.get("ring") == "1"
        lv.sb = {"0": "normal", "1": "hover", "2": "drag"}.get(st.get("sb", "0"), "normal")
        lv.top = min(lv.top, max(lv.lines() - lv.page(), 0))
        names = desktop_ref.FILES_PART_NAMES
        v = {"mode": st.get("mode", "list"), "bar": bar,
             "enabled": [c == "1" for c in st.get("en", "0" * desktop_ref.UF_BUTTONS)],
             "chosen": [c == "1" for c in st.get("chosen", "0" * desktop_ref.UF_BUTTONS)],
             "hover": names.get(st.get("hover"), 0), "pressed": names.get(st.get("pressed"), 0),
             "tip": names.get(st.get("tip"), 0), "place": int(st.get("place", -1)),
             "pb": desktop_ref.files_pathbar(L, s, pv, path), "list": lv,
             "renaming": st.get("rename") == "1", "status": status, "status_error": err == 1,
             # 1.5 stage 13: the Trash view, the panel's app, the question
             "trash": trash, "panel_has_app": st.get("app") == "1", "ask_line1": self.ask.get("line1"),
             "ask_line2": self.ask.get("line2"), "ask_label": self.ask.get("label"),
             "ask_focus": int(st.get("askfocus", 0)), "ask_ring": st.get("askring") == "1",
             "ask_state": [{"0": "normal", "1": "hover", "2": "pressed"}.get(c, "normal")
                           for c in st.get("askst", "00")[:2]]}
        if self.pc is not None:         # 1.5 stage 14b: This PC's cards (files_app.c's "files: pc" and "card")
            n, sel, hover = self.pc
            v.update({"thispc": True, "card_sel": sel, "card_hover": hover,
                      "cards": [self.cards[k] for k in range(n) if k in self.cards]})
        if self.tree is not None:       # 1.5 stage 15c: the This PC tree unfolded (folded: no line)
            v.update({"tree_open": True, "tree": self.tree})
        if self.cardpanel is not None and v.get("mode") == "panel" and self.cardpanel[0] in self.cards:
            cd = self.cards[self.cardpanel[0]]  # 1.5 stage 15c: a card's Properties
            v.update({"panel_card": cd, "panel_icon": cd["icon"], "panel_card_values": self.cardpanel[1]})
        if self.band is not None:       # 1.5 stage 14b: the band, on the screen
            v["band"] = self.band
        if self.drop is not None:       # 1.5 stage 14b: the drop target (an item, or a sidebar place)
            lv.drop = self.drop[0]
            if self.drop[1] >= 0:
                v.update({"drop_on": True, "drop_place": self.drop[1]})
        if field is not None:
            f = desktop_ref.Field(field[2])
            f.pos, f.first = field[0], field[1]
            f.sel, f.anchor = field_sel_token(field[3])
            v["field"] = f
        if panel is not None:
            kd, size, mtime, name = panel
            typ = files_ref.type_text(kinds[kd], name)
            v["panel_icon"] = "link" if kd == "L" else "textfile" if typ == "Text file" else                 "folder" if kd == "D" else "file"
            v["panel_values"] = [name, files_ref.size_text(size).encode(), typ.encode(),
                                 files_ref.date_text(mtime).encode()]
        return v

    def cut_lines(self):
        lines = self.serial.lines if self.serial else []
        return lines[:self.lines_cut] if self.lines_cut is not None else lines

    def pointer_kind(self):
        """1.5 stage 14b: the pointer the kernel shows at the screen: its last
        "desktop: pointer <kind> at ..." (or "desktop: pointer busy (...)")
        line up to the screen (desktop.c logs a kind before the packet's
        draw, or after the loop's redraw); the arrow before any."""
        for ln in reversed(self.cut_lines()):
            k = POINTER_KIND.match(ln)
            if k:
                return k.group(1)
        return "arrow"

    def drag_badge(self):
        """1.5 stage 14b: (count, text, from the desktop) of the drag running
        at the screen: the last "files: drag start <n> <text>" line with no
        drop, cancel or refusal after it ("files: drop <item> <place>", the
        target's line, is not an end); None without a drag. 1.5 stage 15b:
        from the desktop when the kernel's line before it says "Files:
        dragging ... from /home/user/Desktop"."""
        lines = self.cut_lines()
        for k in range(len(lines) - 1, -1, -1):
            ln = lines[k]
            if ln.startswith("files: drop ") and not ln.split()[2].lstrip("-").isdigit():
                return None
            if ln.startswith(("files: drag cancelled", "files: drag refused")):
                return None
            if ln.startswith("files: drag start "):
                n, _, text = ln[len("files: drag start "):].partition(" ")
                desk = k > 0 and lines[k - 1].startswith("Files: dragging ") and \
                    (lines[k - 1].endswith(" from /home/user/Desktop") or     # 1.6a D1: or the Trash alone
                     lines[k - 1] == "Files: dragging the Trash icon (to another place only)")
                return int(n), text.encode("latin-1"), desk
        return None

    def viewer_view(self, title):
        lines = self.serial.lines if self.serial else []
        if self.lines_cut is not None:
            lines = lines[:self.lines_cut]
        st = {}
        for ln in reversed(lines):
            if ln.startswith("viewer: state "):
                st = dict(w.split("=", 1) for w in ln[len("viewer: state "):].split(" ") if "=" in w)
                break
        n = int(st.get("len", 0))
        sel = tuple(int(x) for x in st["sel"].split(",")) if "sel" in st else None      # 1.5 stage 15d
        return {"title": title, "buf": self.viewer_bytes[:n], "cut": st.get("cut") == "1",
                "top": int(st.get("top", 0)), "sb": {"0": "normal", "1": "hover", "2": "drag"}.get(st.get("sb", "0")),
                "sel": sel}

    def mark_send(self):
        """Called just before a key is sent to the guest: the lines logged
        up to then, so the model judges a key on the state before it (the
        kernel may log the key's own result before the model reads it)."""
        if self.serial:
            self.serial.poll()
            self.key_cut = len(self.serial.lines)
        self.key_dialog = self.dialog_open()            # 1.5 stage 15b

    def files_esc_closes(self):
        """files_app.c: Esc closes Files unless a rename or the info panel
        takes it (ui_files_esc); judged on the lines logged before the Esc
        was sent (mark_send)."""
        cut, self.lines_cut = self.lines_cut, self.key_cut
        try:
            st = self.files_lines()[0]
            gesture = self.band is not None or self.drag_badge() is not None
        finally:
            self.lines_cut = cut
        if gesture:                     # 1.5 stage 14b: Esc ends a band or a drag (fa_files_key)
            return False
        return not st or st.get("mode") == "nomem" or (st.get("mode") == "list" and st.get("rename") != "1")

    def key(self, qcode, pressed):
        """One key event: 1.5 stage 9b: the Super key and the window
        shortcuts first; 1.5 stage 8: Alt+Tab (desktop_key: with no menu or
        dialog open); the menus (1.3 stage 5), then the window manager."""
        mods = self.mods
        if qcode in ("alt", "alt_r", "shift", "shift_r", "ctrl", "ctrl_r"):
            (mods.add if pressed else mods.discard)(qcode)
        if self.key_dialog:             # 1.5 stage 15b (D3): the desktop's dialog keeps every key
            return "taken"
        # 1.5 stage 9b: the Super key and the window shortcuts first
        # (desktop.c's desk_keys_first, deskkeys_core.h).
        foc = self.wm.focus
        chord = desktop_ref.DeskKeys.console_chord(qcode, pressed, mods) and not self.menus.dk.held
        a = self.menus.dk.key(qcode, pressed, mods, bool(self.menus.menu) or self.menus.grid_open,   # 1.6a R4-3
                              bool(self.menus.dlg),
                              self.wm.switching, foc is not None,
                              foc is not None and foc["name"] == "Console", chord and self.gesture_now())
        if a == "none":
            return "taken"
        if a == "console_refused":                      # 1.6 stage 2: Ctrl+Alt+T refused (desktoplog)
            why = desktop_ref.DeskKeys.console_refusal(bool(self.menus.dlg), self.wm.switching,
                                                       foc is not None and foc["name"] == "Console", True)
            self.wm.ev("shortcut Ctrl+Alt+T ignored (%s)" % why)
            return "taken"
        if a == "console":                              # 1.6 stage 2: Ctrl+Alt+T (desk_console_key)
            # Its line is written at once; the window manager's events
            # (the taskbar's focus left among them) are logged after it.
            self.wm.ev("shortcut Ctrl+Alt+T")
            self.wm.task_unfocus()
            if self.menus.menu or self.menus.grid_open:     # 1.6a R4-3: the App grid too
                self.menus.close()
            self.wm.open_console(self.console_size)
            return "opened"
        if a not in ("pass", "taken", "taskbar"):
            self.wm.task_unfocus()                      # 1.5 stage 15f: another shortcut leaves the taskbar
        if a == "taskbar":                              # 1.5 stage 15f: Super+T
            if self.menus.menu or self.menus.grid_open:     # 1.6a R4-3: the App grid too
                self.menus.close()
            if self.wm.switching:
                self.wm.switch_cancel()
            n = len(desktop_ref.task_slots(self.wm))
            self.wm.ev("shortcut Super+T" + ("" if n else ": no taskbar button"))
            self.wm.task_focus()
            return "taken"
        if a != "pass":
            if a == "files":                            # 1.5 stage 12: Super+E
                if self.menus.menu or self.menus.grid_open:     # 1.6a R4-3: the App grid too
                    self.menus.close()
                self.wm.ev("shortcut Super+E")          # desktop.c logs it before opening (desktoplog)
                self.files_open()
                return "taken"
            if a == "settings":                         # 1.6a S4c-2: Super+I
                if self.menus.menu or self.menus.grid_open:
                    self.menus.close()
                self.wm.ev("shortcut Super+I")
                self.settings_open()
                return "taken"
            if a == "menu":
                self.menus.key(qcode, True)             # the Super key's press, as before 9b
            elif a != "taken":
                if self.menus.menu or self.menus.grid_open:     # 1.6a R4-3: the App grid too
                    self.menus.close()
                self.wm.shortcut(a)
                if a == "about":
                    self.menus.wm_open("About")
            return "taken"
        # 1.5 stage 15f: the taskbar's keyboard focus keeps every key (desktop_key): Left and Right move
        # it, Enter clicks the button, the Menu key or Shift+F10 opens its menu, Esc and Tab leave.
        if self.wm.kfocus >= 0 and not self.menus.menu and not self.menus.dlg and not self.menus.grid_open:
            if pressed:
                plain = not mods & {"ctrl", "ctrl_r", "alt", "alt_r"}
                k = self.wm.kfocus
                if qcode in ("left", "right"):
                    self.wm.task_move(-1 if qcode == "left" else 1)
                elif qcode in ("ret", "kp_enter"):
                    self.wm.task_enter()
                    self.after_menus()
                elif (qcode == "compose" and plain) or (qcode == "f10" and plain and mods & {"shift", "shift_r"}):
                    b = desktop_ref.task_rect(self.wm, k)
                    self.wm.task_unfocus()
                    self.menus.task_menu(k, b[0] + b[2] // 2, b[1], True)
                elif qcode in ("esc", "tab"):
                    self.wm.task_unfocus()
            return "taken"
        if not self.menus.menu and not self.menus.dlg and not self.menus.grid_open:     # 1.6a R4-3
            alt = bool(mods & {"alt", "alt_r"}) and not mods & {"ctrl", "ctrl_r"}
            if qcode == "tab" and pressed and alt:
                self.wm.switch_step(bool(mods & {"shift", "shift_r"}))
                return "taken"
            # 1.5 stage 15c (note (17)): Alt+Space, the focused window's menu by the keyboard.
            if qcode == "spc" and alt and not self.wm.switching and self.wm.focus is not None:
                if pressed:
                    f = self.wm.focus
                    # 1.6a R3-2: below the title bar, or a header window's header (ui_window_head_h)
                    self.menus.window_menu(f, f["r"][0] + desktop_ref.px(8, self.s),
                                           f["r"][1] + desktop_ref.head_h(self.s, bool(f.get("header"))), True, False)
                return "taken"
            if self.wm.switching:
                if qcode == "tab":
                    return "taken"
                if qcode in ("alt", "alt_r") and not pressed:
                    self.wm.switch_commit()
                    return "taken"
                if qcode == "esc" and pressed:
                    self.wm.switch_cancel()
                    return "taken"
        # 1.6a R4-3 (desktop.c): type-to-search: a printable character or
        # Backspace (no Ctrl or Alt) goes into the open M panel's search field.
        if pressed and not mods & {"ctrl", "ctrl_r", "alt", "alt_r"}:
            ch = b"\b" if qcode == "backspace" else qcode_char(qcode, bool(mods & {"shift", "shift_r"}))
            if ch is not None and self.menus.type(ch):
                return "taken"
        route = self.menus.key(qcode, pressed, frozenset(mods))    # 1.5 stage 15e: the Menu key, Shift+F10
        self.after_menus()                              # 1.5 stage 15b
        if route == "wm":
            foc = self.wm.focus
            if foc is not None and foc["name"] == "Files" and qcode == "esc" and pressed:
                foc["esc"] = self.files_esc_closes()    # 1.5 stage 12 (desktop.c, files_app.c)
            if foc is None:
                # 1.6 stage 2 (deskkeys_route): with no window focused the key goes
                # to the desktop's icons (or, while Alt+Tab switches, to nothing);
                # it never opens the Console window.
                if not self.wm.switching:
                    self.desk_key(qcode, pressed)       # 1.5 stage 15b (D6): the desktop's icons
                return "taken"
            return self.wm.key(self.console_size, pressed, qcode == "esc")
        return "taken"

    def gesture_now(self):
        """1.6 stage 2 (files_app_gesture, judged on the lines before the key
        was sent): a drag (Files or the desktop) or a box selection running.
        Not modelled: a press that has not moved yet (the kernel's fa_press
        or fa_dpress), which files_app_gesture also counts; no step sends
        Ctrl+Alt+T there (the review's LOW 2: EVENTS would differ)."""
        cut, self.lines_cut = self.lines_cut, self.key_cut
        try:
            if not self.serial:
                return False
            self.files_lines()                  # sets self.band (Files' band)
            if self.drag_badge() is not None or getattr(self, "band", None) is not None:
                return True
            return self.desk_lines()[0]["band"] is not None
        finally:
            self.lines_cut = cut

    def values(self, serial):
        serial.poll()
        got = {}
        for line in serial.lines:
            m = ABOUT_VALUE.match(line)
            if m:
                got[m.group(1)] = m.group(2).encode("latin-1")
        keys = ("Version", "Boot loader", "Display", "Memory")
        if any(k not in got for k in keys):
            raise RuntimeError("no 'desktop: about ...' line for %s" % ", ".join(k for k in keys if k not in got))
        return desktop_ref.about_values(self.s, *(got[k] for k in keys))


def packet(m, win, serial, dx, dy, button=None, which="left", double=False):
    """One packet (a move, or a button with no move), checked, then given
    to the model (1.3 stage 5: its menus first; `which` button, left or
    right; 1.5 stage 8: or middle, and `double`: the second press of a
    double click); a change moves the sync point to its line."""
    before = win.state()
    modal = win.dialog_open()                           # 1.5 stage 15b (D3): before the packet
    left = which == "left"
    if left and button is True and not double and win.wm.click_w is not None and win.click_t is not None:
        wait = 0.7 - (time.monotonic() - win.click_t)   # 1.5 stage 8: never a double click by chance
        if wait > 0:
            time.sleep(wait)
    if button is None:
        n, want = m.move(dx, dy)
    else:
        n, want = m.button(which, button)
    m.check(n, want)
    if modal:                                           # the dialog's own lines are compared by wshot
        if button is True:
            win.menus.dk.pointer()                      # desktop_pointer: before the dialog takes it
        return
    if button is True:
        win.files_hit_view()                            # 1.6a R3-2: the grip of Files' view as it is
    win.menus.pointer(m.x, m.y, left and button is True, left and button is False,
                      which == "right" and button is True, double)
    win.after_menus()                                   # 1.5 stage 15b: the M menu's Files row
    if which == "middle" and button is True:
        win.menus.middle(m.x, m.y)
    if left and button is False and win.wm.click_w is not None:
        win.click_t = time.monotonic()
    if win.changed(before):
        win.sync = m.last_line


def rel(m, win, serial, dx, dy):
    """1.6a D2: a move that ends on a row where a child menu opens (or
    gives way to another row) after 200 ms waits for the kernel's lines of
    it; a longer move that would only pass over such a row between two
    packets is refused: whether the wait ends there depends on the host.
    A move that stays on the row to its end is not one: the same child
    opens, by the same line, whenever the wait ends."""
    while dx or dy:
        sx, sy = max(-127, min(127, dx)), max(-127, min(127, dy))
        packet(m, win, serial, sx, sy)
        dx, dy = dx - sx, dy - sy
        mn = win.menus
        if mn.rest and (dx or dy) and desktop_ref.menu_row_at(mn.parent or mn.menu, m.x + dx, m.y + dy) != mn.rest_row:
            raise RuntimeError("the move passes over a row with a child menu's wait at (%d, %d): take another path"
                               % (m.x, m.y))
    if win.menus.rest:
        mbefore = len(win.menus.events)
        win.menus.rested()
        wait_events(serial, win, len(win.wm.events), mbefore)


def wtake(qmp, serial, dump, win, pointer_at):
    qmp.command("stop")
    w, h, pix = qmp.screendump(dump)
    shadow = None
    if win.shadow and any(x["name"] == "Console" for x in win.wm.z):     # 1.3 stage 4b
        mem = os.path.abspath(dump + ".shadow")
        if os.path.exists(mem):
            os.remove(mem)
        qmp.command("pmemsave", val=int(win.shadow, 16), size=fbcon_ref.SHADOW_SIZE, filename=mem)
    frame, clock = last_clock(serial)
    seen = markers(serial)
    serial.poll()
    win.lines_cut = len(serial.lines)          # 1.5 stage 12: the Files lines up to the screen only
    qmp.command("cont")
    if win.shadow and any(x["name"] == "Console" for x in win.wm.z):
        shadow = open(mem, "rb").read()
        os.remove(mem)
    win.last_shadow = shadow
    win.shots = getattr(win, "shots", []) + [pix]   # 1.6a S4b: wsame
    theme_of(win.cut_lines())                   # 1.6a S4b
    win.wm.files_dialog = win.dialog_open()     # 1.6a R4-2c: no tile magnified under a dialog
    shell = win.menus.view()                    # 1.3 stage 5
    # 1.5 stage 15f: the taskbar's tooltip from the kernel's last tooltip line up to the screen (shown after
    # the pointer rested 500 ms, or with the taskbar's keyboard focus); its title cut as the kernel cuts it.
    shell["tip"] = None
    for ln in reversed(win.cut_lines()):
        if ln == "desktop: tooltip hidden":
            break
        mt = TIP_LINE.match(ln)
        if mt:
            r = tuple(int(v) for v in mt.groups()[1:])
            shell["tip"] = (r, desktop_ref.tip_fit(mt.group(1).encode("latin-1"), win.s))
            break
    if clock is None:
        return w, h, -1, None, "no 'desktop: clock' line after a frame marker", seen
    values = win.values(serial) if any(x["name"] == "About" for x in win.wm.z) else None
    if shadow is None and any(x["name"] == "Console" and not x["minimised"] for x in win.wm.z):
        raise RuntimeError("a Console window to draw but no --shadow")
    grid = desktop_ref.shadow_grid(shadow) if shadow is not None else None
    if grid is not None:                        # 1.5 stage 15d: the Console window's selection, up to the screen
        csel = None
        for ln in reversed(win.cut_lines()):
            if ln.startswith("desktop: console sel "):
                a, b = ln[len("desktop: console sel "):].split()[:2]
                csel = (int(a), int(b))
                break
        grid = tuple(grid) + (csel,)
    shown = desktop_ref.wm_shown(win.wm, values, grid)
    for one in shown:                           # 1.5 stage 12: from the kernel's "files:" and "viewer:" lines
        if one["name"] == "Files":
            one["files"] = win.files_view(one["r"])
        elif one["name"] == "Settings":         # 1.6a S4c-2: from the kernel's "settings: state" line
            one["settings"] = win.settings_view()
        elif one["name"] == "Text Viewer":
            look = next((w["look"] for w in win.wm.z if w["name"] == "Text Viewer"), ("textfile", b"Text Viewer"))
            one["viewer"] = win.viewer_view(look[1])
    kind, badge = win.pointer_kind(), win.drag_badge()   # 1.5 stage 14b: up to the screen too
    desk, ddlg = desk_from_lines(win.cut_lines(), w, h)  # 1.5 stage 15b
    see, alpha, frost = glass_of(win.cut_lines())
    win.lines_cut = None
    want = desktop_ref.desktop_windows(w, h, clock.encode("ascii"), shown, shell, desk, ddlg, see, alpha, frost)
    if badge is not None and pointer_at is not None:    # 1.5 stage 14b: the drag's badge, above the windows
        files = next((one.get("files") for one in shown if one["name"] == "Files"), None)
        rows = files["list"].items if files and files.get("list") is not None else []
        icon = next((it[4] for it in rows if it[5]), None)
        if badge[2]:                    # 1.5 stage 15b: the desktop's first selected item's icon
            icon = next((desk["items"][i - 1][1] for i in sorted(desk["sel"]) if 0 < i <= len(desk["items"])), None)
            if icon is None and 0 in desk["sel"]:   # 1.6a D1: the Trash alone (a move of its place)
                icon = "trash_full" if desk["trash"] else "trash"
        scr = desktop_ref.Screen(w, h, 0)
        scr.pix = bytearray(want)
        br = desktop_ref.files_badge_rect(pointer_at[0], pointer_at[1], win.s, badge[1])
        desktop_ref.files_badge_draw(scr, desktop_ref.colours(), br, win.s, icon, badge[1])
        want = bytes(scr.pix)
    desc = "the desktop with the clock %s (frame %d), %d desktop icons" % (clock, frame, desk["layout"]["n"])
    if desk["sel"]:
        desc += " (selected %s)" % ",".join(str(i) for i in sorted(desk["sel"]))
    if ddlg is not None:
        desc += "; the desktop's dialog %r" % (ddlg["lines"],)
    for x in win.wm.z:
        desc += "; %s at (%d, %d) %dx%d, %s, close %s" % (x["name"], x["r"][0], x["r"][1], x["r"][2], x["r"][3],
                                                       "active" if x is win.wm.focus else "inactive", x["close"])
    if shell["m"] != "normal" or shell["menu"] or shell["dialog"]:
        desc += "; M button %s" % shell["m"]
        if shell["menu"]:
            desc += ", %s menu row %d%s" % (shell["menu"]["kind"], shell["menu"]["sel"],
                                            " (ring)" if shell["menu"]["ring"] else "")
        if shell["dialog"]:
            dl = shell["dialog"]
            desc += ", dialog focus %d%s, %s/%s, close %s" % (dl["focus"], " (ring)" if dl["ring"] else "",
                                                             dl["btn"][0], dl["btn"][1], dl["close"])
    if badge is not None:
        desc += "; the drag's badge %r" % badge[1]
    if shell["tip"] is not None:                # 1.5 stage 15f
        desc += "; the tooltip %r at (%d, %d) %dx%d" % ((shell["tip"][1],) + shell["tip"][0])
    if pointer_at is not None:
        want, pdesc = pointer_ref.paint(want, w, h, *pointer_at, shape=kind)
        desc += "; " + pdesc
    differ, first = fbcon_ref.compare(pix, want, w)
    if first is not None:
        desc += ", first at %d,%d: screen %s, reference %s" % first
    return w, h, differ, clock, desc, seen


def wshot(qmp, serial, dump, win, m, n):
    if m.sent:
        drawn = "pointer: drawn at (%d, %d)" % (m.x, m.y)
        if serial.wait(lambda l: l == drawn, PACKET_WAIT, m.last_line) is None:
            raise RuntimeError("no line %r after packet %d" % (drawn, m.n))
    if serial.wait(lambda l: MARKER.match(l) is not None, 30, win.sync + 1 if win.sync else 0) is None:
        raise RuntimeError("no frame marker after line %d" % win.sync)
    pointer_at = (m.x, m.y) if m.sent else None
    tries = 0
    while True:
        tries += 1
        w, h, differ, clock, desc, seen = wtake(qmp, serial, dump, win, pointer_at)
        if differ == 0 or tries == 3:
            break
        t0 = time.monotonic()
        while markers(serial) == seen and time.monotonic() - t0 < 3:
            time.sleep(0.05)
        if markers(serial) == seen:
            break
    print("WSCREEN %d size=%dx%d differ=%d clock=%s tries=%d (%s)" % (n, w, h, differ, clock, tries, desc),
          flush=True)
    if win.last_shadow is not None:         # 1.3 stage 4b
        g = win.last_shadow
        rows = [bytes(g[2 * (80 * r + c)] for c in range(80)).rstrip(b" ") for r in (0, 24)]
        print("GRID %d crc=%08x row0=%r row24=%r" % (n, zlib.crc32(g[:fbcon_ref.SHADOW_SIZE]),
                                                   rows[0].decode("latin-1"), rows[1].decode("latin-1")), flush=True)


def crash_screen(qmp, a, dump):
    """1.3 stage 4b: the crash screen after a panic (the guest halted): the
    screen and vga_shadow, then the screen again 1 s later; against
    tests/fbcon_ref.py's full-screen rendering of the cell grid (no window,
    no taskbar, no pointer)."""
    if not a.shadow:
        raise RuntimeError("crash: needs --shadow")
    time.sleep(1)
    mem = os.path.abspath(dump + ".shadow")
    if os.path.exists(mem):
        os.remove(mem)
    qmp.command("stop")
    w, h, pix = qmp.screendump(dump)
    qmp.command("pmemsave", val=int(a.shadow, 16), size=fbcon_ref.SHADOW_SIZE, filename=mem)
    qmp.command("cont")
    shadow = open(mem, "rb").read()
    os.remove(mem)
    time.sleep(1)
    _, _, again = qmp.screendump(dump)
    want, desc = fbcon_ref.render(desktop_ref.FONTDIR, shadow, w, h)
    differ, first = fbcon_ref.compare(pix, want, w)
    if first is not None:
        desc += ", first at %d,%d: screen %s, reference %s" % first
    print("CRASH size=%dx%d differ=%d held=%s (the console's cell grid full-screen, no pointer: %s)" % (
        w, h, differ, "yes" if again == pix else "no", desc), flush=True)


def model_keys(win, actions):
    """1.3 stage 4b: what the keys of one send-key do in the model (each
    pressed in order, then released)."""
    for k in actions:
        win.key(k, True)
    for k in actions:
        win.key(k, False)


def wait_events(serial, win, before, mbefore=None):
    """The kernel's lines of the model's events since `before` (their
    number then); 1.3 stage 5: and of its menus' since `mbefore` (each list
    in its own order, from the same point: the kernel interleaves them);
    the sync point moves to the last one."""
    start = end = win.sync
    lists = [win.wm.events[before:]] + ([win.menus.events[mbefore:]] if mbefore is not None else [])
    for wants in lists:
        at = start
        for want in wants:
            i = serial.wait(lambda l, w=want: l == w, 20, at)
            if i is None:
                raise RuntimeError("no line %r" % want)
            at = i
        end = max(end, at)
    win.sync = end


def drag_burst(qmp, serial, win, m, count, keys):
    """1.3 stage 4b: press on the top window's title bar, `count` moves with
    the left button held, release; `keys` spread over the moves."""
    packet(m, win, serial, 0, 0, True)
    if win.wm.drag is None:
        raise RuntimeError("dragburst: the press was not on a title bar (model)")
    target, start, x0, y0 = win.wm.drag, win.wm.drag["r"], m.x, m.y
    actions = [a for a in text_to_actions(keys) if a[0] != "wait"] if keys else []
    every = max(count // (len(actions) + 1), 1)
    t0 = time.monotonic()
    first = m.n + 1                     # the burst's first packet
    pending, sent_keys = [], 0
    for i in range(count):
        while len(pending) >= 4:
            m.check(*pending.pop(0))
        dx = (i * 37) % 41 - 20 or 3
        dy = (i * 53) % 31 - 15 or -2
        pending.append(m.move(dx, dy))
        win.wm.pointer(m.x, m.y)
        if sent_keys < len(actions) and i % every == every - 1:
            value = actions[sent_keys][1]
            sent_keys += 1
            win.mark_send()
            qmp.command("send-key", keys=[{"type": "qcode", "data": k} for k in value], **{"hold-time": 20})
            model_keys(win, value)
    for n, want in pending:
        m.check(n, want)
    seconds = time.monotonic() - t0
    packet(m, win, serial, 0, 0, False)
    for _, value in actions[sent_keys:]:
        win.mark_send()
        qmp.command("send-key", keys=[{"type": "qcode", "data": k} for k in value], **{"hold-time": 20})
        model_keys(win, value)
        sent_keys += 1
        time.sleep(0.05)
    win.drags += 1
    asked = (start[0] + m.x - x0, start[1] + m.y - y0)
    print("DRAG %d asked (%d, %d) got (%d, %d) %dx%d bar %d left %d" % (
        win.drags, asked[0], asked[1], target["r"][0], target["r"][1], target["r"][2], target["r"][3],
        win.wm.bar, desktop_ref.px(48, win.s) - target["r"][2]), flush=True)
    bad = sum(1 for n, _, _ in m.mismatches if first <= n < first + count)
    print("DRAGBURST sent=%d exact=%d seconds=%.1f keys=%d" % (count, count - bad, seconds, sent_keys), flush=True)


# The steps main() hands to window_step (1.5 stage 8: one list each, so a
# step window_step handles is never left out of main()'s router).
WINDOW_STEPS = ("wshot", "press", "release", "esc", "click", "rpress", "rrelease", "mpress", "dclick", "fsync",
                "fopen",                                                                # 1.5 stage 15b
                "tpins")                                                                # 1.5 stage 15f
WINDOW_PREFIXES = ("to", "rel", "drag", "key", "dragburst", "kseq", "resize", "vopen",   # 1.5 stage 12: vopen
                   "fmenu",                                                             # 1.5 stage 13
                   "wheel",                                                             # 1.5 stage 16b
                   "utop",                                                              # 1.6 stage 3
                   "wsame",                                                             # 1.6a S4b
                   "iops")                                                              # 1.6a S4c-2
# 1.5 stage 9: to:edge-SIDE@NAME (ui_window.h's UI_EDGE_*; the top-right corner is the close button).
EDGE_SIDES = {"left": 1, "right": 2, "top": 4, "bottom": 8, "topleft": 5, "bottomleft": 9, "bottomright": 10}


def window_step(step, qmp, serial, dump, win, m, shots):
    """One of the window steps; returns the new number of screens taken."""
    if step == "wshot":
        shots += 1
        wshot(qmp, serial, dump, win, m, shots)
        win.final = getattr(win, "final", {})
        win.final[shots] = win.shots[-1]
        win.shots = []
    elif step.startswith("wsame:"):                             # 1.6a S4b
        k = int(step[6:])
        print("WSAME %d %d same=%s" % (k, shots, "yes" if win.final[k] == win.final[shots] and k != shots else "no"),
              flush=True)
    elif step.startswith("iops:"):                              # 1.6a S4c-2 (V3)
        qmp.command("block_set_io_throttle", device="dt-disk", bps=0, bps_rd=0, bps_wr=0, iops=0, iops_rd=0,
                    iops_wr=int(step[5:]))
        print("IOPS %d" % int(step[5:]), flush=True)
    elif step == "fsync":                                       # 1.5 stage 12
        last, quiet = -1, time.monotonic()
        while time.monotonic() - quiet < 0.6:
            serial.poll()
            # 1.6a S4c-2: Settings' lines and the look's ("Desktop: accent ...") too
            k = max((i for i, ln in enumerate(serial.lines)
                     if ln.startswith(("files: ", "viewer: ", "settings: ", "Desktop: "))), default=-1)
            if k != last:
                last, quiet = k, time.monotonic()
            time.sleep(0.1)
        win.sync = max(win.sync, last)
        win.fsyncs = getattr(win, "fsyncs", 0) + 1
        print("FSYNC %d line %d" % (win.fsyncs, len(serial.lines)), flush=True)    # lines seen (0-based next)
    elif step == "fopen":                                       # 1.5 stage 15b
        before = len(win.wm.events)
        win.files_open()
        wait_events(serial, win, before)
    elif step.startswith("vopen:"):
        before = len(win.wm.events)
        win.viewer_open(step[6:].encode("latin-1"))
        wait_events(serial, win, before)
        # 1.5 stage 15f: its file's taskbar pin key (files_app.c: the path, which here can always be pinned)
        vw = next((w for w in win.wm.z if w["name"] == "Text Viewer"), None)
        path = next((ln[len("Text Viewer: opened at "):].split(": ")[0] for ln in reversed(serial.lines)
                     if ln.startswith("Text Viewer: opened at ")), None)
        if vw is not None and path is not None:
            vw["pin_key"] = path
    elif step == "tpins":                                       # 1.5 stage 15f
        i = serial.wait(lambda l: TASK_PINS_SET.match(l) is not None, 20, win.sync)
        if i is None:
            raise RuntimeError("no 'desktop: taskbar pins' line after line %d" % win.sync)
        lines, j = serial.lines, i - 1
        while j >= 0 and not lines[j].startswith("files: tpins "):
            j -= 1
        pins = []
        for ln in lines[j + 1:i] if j >= 0 else []:
            mm = TPINS_LINE.match(ln)
            if mm:
                key = mm.group(3)
                if mm.group(2) == "A":
                    pins.append({"key": key, "title": key.encode("latin-1"), "icon": TPIN_APP_ICONS[key]})
                else:
                    name, icon = desktop_ref.pin_tile(mm.group(2), key.encode("latin-1"))
                    pins.append({"key": key, "title": name, "icon": icon})
        # 1.6a R4-2c: the kernel counts the owner's pins it lays out
        # (npins - nfixed): at most 9, and none with a fixed tile's key
        # (WM.set_pins drops them the same way).
        fixed = {p["key"] for p in win.wm.fixed}
        kept = [p for p in pins[:9] if p["key"] not in fixed]
        if len(kept) != int(TASK_PINS_SET.match(lines[i]).group(1)):
            raise RuntimeError("the taskbar's pins: %d lines (%d laid out), the kernel says %s" % (
                len(pins), len(kept), lines[i]))
        before = len(win.wm.events)
        win.sync = i
        win.wm.set_pins(pins)
        wait_events(serial, win, before)
        print("TPINS %d: %s" % (len(pins), ", ".join(p["key"] for p in pins)), flush=True)
    elif step.startswith("fmenu:"):                             # 1.5 stage 13
        by_key = step[6:] == "key"
        i = serial.wait(lambda l: FILES_MENU_OPEN.match(l) is not None, 20, win.sync)
        if i is None:
            raise RuntimeError("no Files menu opened (%s)" % step)
        g = FILES_MENU_OPEN.match(serial.lines[i]).groups()
        flags = lambda t: sum(1 << k for k, c in enumerate(t) if c == "1")  # noqa: E731
        x, y = (int(g[2]), int(g[3])) if by_key else (m.x, m.y)
        if g[0] == "Files more":                                # 1.6a R3: rows from the model's own view
            fw = next((w_ for w_ in win.wm.z if w_["name"] == "Files"), None)
            if fw is None:
                raise RuntimeError("the \"...\" menu with no Files window (model)")
            fv = win.files_view(fw["r"])
            fl = desktop_ref.files_layout(fw["r"], win.s, fv)
            rows, gr, tk = desktop_ref.files_more_rows(fv, fl)
            desktop_ref.menu_more_set(rows)
            if (gr, tk) != (flags(g[6]), flags(g[7])):
                raise RuntimeError("the \"...\" menu: greyed/ticked %s/%s, the model %x/%x" % (g[6], g[7], gr, tk))
            x, y = desktop_ref.files_more_point(fl, win.s, fw["r"])
        mbefore = len(win.menus.events)
        win.menus.open_files(g[0], x, y, by_key, flags(g[6]), flags(g[7]), flags(g[8] or ""))   # 15e: alt
        wait_events(serial, win, len(win.wm.events), mbefore)
    elif step.startswith("utop:"):                              # 1.6 stage 3
        # The undo and redo lists' top rows as the session expects them after
        # its last action ("utop:Undo Rename|", "utop:|Redo Move", "utop:|"):
        # the model's desktop and empty-space menus get those rows, so the
        # kernel's menu (its size, rows and labels) must match.
        u, _, r = step[5:].partition("|")
        win.menus.utop = (u.encode("latin-1") or None, r.encode("latin-1") or None)
    elif step.startswith("to:"):
        x, y = win.target(step[3:])
        rel(m, win, serial, x - m.x, y - m.y)
    elif step.startswith("rel:"):
        dx, dy = (int(v) for v in step[4:].split(","))
        rel(m, win, serial, dx, dy)
    elif step in ("press", "release"):
        packet(m, win, serial, 0, 0, step == "press")
    elif step == "click":                                       # 1.3 stage 5
        packet(m, win, serial, 0, 0, True)
        packet(m, win, serial, 0, 0, False)
    elif step in ("rpress", "rrelease"):
        packet(m, win, serial, 0, 0, step == "rpress", "right")
    elif step == "mpress":                                      # 1.5 stage 8
        packet(m, win, serial, 0, 0, True, "middle")
        packet(m, win, serial, 0, 0, False, "middle")
    elif step.startswith("wheel:"):                             # 1.5 stage 16b (B4)
        n = int(step[6:])
        if n == 0:
            raise ValueError("wheel:0 sends no notch")
        before = win.state()
        m.check(*wheel_packet(m, n))
        if not win.menus.wheel(m.x, m.y, n):
            raise RuntimeError("wheel:%d at (%d, %d): the model turns the wheel only over the open M panel "
                               "or with the App grid open"     # 1.6a R4-3
                               % (n, m.x, m.y))
        if win.changed(before):
            win.sync = m.last_line
    elif step == "dclick":
        packet(m, win, serial, 0, 0, True)
        packet(m, win, serial, 0, 0, False)
        packet(m, win, serial, 0, 0, True, double=True)
        packet(m, win, serial, 0, 0, False)
    elif step.startswith("kseq:"):
        before, mbefore = len(win.wm.events), len(win.menus.events)
        for item in step[5:].split(","):
            k, _, how = item.partition(":")
            for down in ((True, False) if how == "" else (how == "down",)):
                win.mark_send()
                qmp.command("input-send-event",
                            events=[{"type": "key", "data": {"down": down, "key": {"type": "qcode", "data": k}}}])
                win.key(k, down)
                time.sleep(0.05)
        wait_events(serial, win, before, mbefore)
        if len(win.wm.events) == before and len(win.menus.events) == mbefore:
            time.sleep(1.5)
    elif step.startswith("drag:"):
        dx, dy = (int(v) for v in step[5:].split(","))
        packet(m, win, serial, 0, 0, True)
        if win.wm.drag is None:
            raise RuntimeError("drag: the press was not on a title bar (model)")
        target, start, x0, y0 = win.wm.drag, win.wm.drag["r"], m.x, m.y
        rel(m, win, serial, dx, dy)
        packet(m, win, serial, 0, 0, False)
        win.drags += 1
        asked = (start[0] + m.x - x0, start[1] + m.y - y0)      # 1:1 with the pointer (itself kept on the screen)
        print("DRAG %d asked (%d, %d) got (%d, %d) %dx%d bar %d left %d" % (
            win.drags, asked[0], asked[1], target["r"][0], target["r"][1], target["r"][2], target["r"][3],
            win.wm.bar, desktop_ref.px(48, win.s) - target["r"][2]), flush=True)
    elif step.startswith("resize:"):                             # 1.5 stage 9
        dx, dy = (int(v) for v in step[7:].split(","))
        packet(m, win, serial, 0, 0, True)
        if win.wm.resize is None:
            raise RuntimeError("resize: the press was not in a window's grab band (model)")
        target, start, edges, x0, y0 = win.wm.resize, tuple(win.wm.resize["r"]), win.wm.resize_edges, m.x, m.y
        rel(m, win, serial, dx, dy)
        packet(m, win, serial, 0, 0, False)
        win.resizes += 1
        print("RESIZE %d %s edges %d from (%d, %d) %dx%d moved (%d, %d) got (%d, %d) %dx%d" % (
            (win.resizes, target["name"], edges) + start + (m.x - x0, m.y - y0) + tuple(target["r"])), flush=True)
    elif step.startswith("dragburst:"):                          # 1.3 stage 4b
        parts = step.split(":", 2)
        drag_burst(qmp, serial, win, m, int(parts[1]), parts[2] if len(parts) > 2 else "")
    elif step.startswith("key:"):
        qmp.command("send-key", keys=[{"type": "qcode", "data": step[4:]}], **{"hold-time": 20})
        time.sleep(1.5)
    elif step == "esc":
        before = len(win.wm.events)
        win.wm.esc()
        qmp.command("send-key", keys=[{"type": "qcode", "data": "esc"}], **{"hold-time": 20})
        if len(win.wm.events) > before:
            want = win.wm.events[before]
            i = serial.wait(lambda l: l == want, 20, win.sync)
            if i is None:
                raise RuntimeError("no line %r after Esc" % want)
            win.sync = i
        else:
            time.sleep(1.5)
    else:
        raise ValueError("unknown step %r" % step)
    return shots


def events_report(serial, win):
    want = win.wm.events
    t0 = time.monotonic()
    while True:
        serial.poll()
        got = [line for line in serial.lines if WIN_EVENT.match(line)]
        if len(got) >= len(want) or time.monotonic() - t0 > 5:
            break
        time.sleep(0.1)
    same = got == want
    out = "EVENTS predicted=%d logged=%d same=%s" % (len(want), len(got), "yes" if same else "no")
    if not same:
        i = next((k for k in range(min(len(want), len(got))) if want[k] != got[k]), min(len(want), len(got)))
        out += " first difference %d: want %r got %r" % (i, want[i] if i < len(want) else None,
                                                       got[i] if i < len(got) else None)
    print(out, flush=True)
    # 1.3 stage 5: the menus' lines.
    want = win.menus.events
    serial.poll()
    got = [line for line in serial.lines if MENU_EVENT.match(line)]
    same = got == want
    out = "MENUS predicted=%d logged=%d same=%s" % (len(want), len(got), "yes" if same else "no")
    if not same:
        i = next((k for k in range(min(len(want), len(got))) if want[k] != got[k]), min(len(want), len(got)))
        out += " first difference %d: want %r got %r" % (i, want[i] if i < len(want) else None,
                                                       got[i] if i < len(got) else None)
    print(out, flush=True)


UIFONT_LINE = re.compile(r"^uifont: (.*)$")


def font_check(serial, font):
    """1.6a R2: the model drew with the font the kernel used: with a module
    given (DESKTOP_FONT), the kernel's line must say "13/400 and 13/600 in
    use"; without one, "the bitmap font used". Prints FONT; a difference
    (or more than one line) is an error; no line (a boot whose desktop never
    started) says so."""
    serial.poll()
    got = [UIFONT_LINE.match(l).group(1) for l in serial.lines if UIFONT_LINE.match(l)]
    want = "13/400 and 13/600 in use" if font else "; the bitmap font used"
    if not got:
        print("FONT none (no uifont line: the desktop did not start)", flush=True)
        return
    if len(got) != 1 or not got[0].endswith(want):
        raise RuntimeError("the model drew with %s, the kernel's uifont lines: %r" %
                           ("the interface font" if font else "the bitmap font", got))
    print("FONT %s (the kernel: uifont: %s)" % ("interface" if font else "bitmap", got[0]), flush=True)


def main():
    ap = argparse.ArgumentParser(description="desktop screens over QMP")
    ap.add_argument("socket")
    ap.add_argument("serial")
    ap.add_argument("steps", nargs="+")
    ap.add_argument("--size")
    ap.add_argument("--until")
    ap.add_argument("--timeout", type=float, default=150)
    ap.add_argument("--about", action="store_true")         # 1.3 stage 4a
    ap.add_argument("--shadow")                                 # 1.3 stage 4b
    ap.add_argument("--diskmode", choices=("rw", "ro"))         # 1.4 stage 12: Disk mode's texts
    ap.add_argument("--filesnomem", action="store_true")        # 1.5 stage 12
    ap.add_argument("--viewerfile")
    a = ap.parse_args()
    if a.diskmode:
        desktop_ref.set_disk_mode(a.diskmode)
    dump = a.socket + ".ppm"
    font = os.environ.get("DESKTOP_FONT") or None       # 1.6a R2: the interface font module, or none
    try:
        size = None
        if a.size:
            size = tuple(int(v) for v in a.size.split("x"))
            desktop_ref.use_uifont(font, desktop_ref.scale_of(*size))
            t = time.monotonic()
            desktop_ref.desktop(size[0], size[1], b"00:00")
            print("REFERENCE %dx%d: the background rendered in %.1f s" % (size[0], size[1], time.monotonic() - t),
                  flush=True)
        qmp = Qmp(a.socket)
        serial = Serial(a.serial)
        m = Mouse(qmp, serial, size)
        win = Windows(size, a.about, a.shadow) if size else None
        if win:
            win.last_shadow = None
            win.serial = serial                         # 1.5 stage 12
            win.files_nomem = a.filesnomem
            if a.viewerfile:
                win.viewer_bytes = open(a.viewerfile, "rb").read()
        windowed = a.about
        t0 = time.monotonic()
        qmp.command("cont")
        shots, used = 0, 0              # used: serial lines already consumed by screen steps
        wshots = 0                      # 1.3 stage 4a: WSCREEN steps
        for step in a.steps:
            left = max(a.timeout - (time.monotonic() - t0), 1)
            # 1.5 stage 8: mpress, dclick and kseq: as well (window_step's steps).
            if win and (step in WINDOW_STEPS or step.split(":")[0] in WINDOW_PREFIXES):
                windowed = True
                wshots = window_step(step, qmp, serial, dump, win, m, wshots)
            elif step == "screen":
                i = serial.wait(lambda l: MARKER.match(l) is not None, left, used)
                if i is None:
                    print("MARKER not seen in %.0f s" % left, flush=True)
                    return 0
                used = i + 1
                serial.wait(lambda l: CLOCK.match(l) is not None, 5, used)
                shots += 1
                screen(qmp, serial, dump, shots, None)
            elif step == "pointer":
                drawn = "pointer: drawn at (%d, %d)" % (m.x, m.y)
                if serial.wait(lambda l: l == drawn, PACKET_WAIT, m.last_line) is None:
                    raise RuntimeError("no line %r after packet %d" % (drawn, m.n))
                shots += 1
                screen(qmp, serial, dump, shots, (m.x, m.y))
            elif step.startswith("move:"):
                dx, dy = (int(v) for v in step[5:].split(","))
                m.check(*m.move(dx, dy))
            elif step.startswith("wait:"):
                i = serial.wait(lambda l, s=step[5:]: l == s, left, win.sync if windowed else 0)
                if i is None:
                    print(f"WAIT {step[5:]!r}: not seen in {left:.0f} s", flush=True)
                    return 0
                if windowed:
                    win.sync = max(win.sync, i)         # 1.3 stage 4b
            elif step.startswith("waitre:"):                    # 1.6a S4c-2: a line with a figure no one can know
                i = serial.wait(lambda l, s=step[7:]: re.fullmatch(s, l) is not None, left,
                                win.sync if windowed else 0)
                if i is None:
                    print(f"WAIT {step[7:]!r}: not seen in {left:.0f} s", flush=True)
                    return 0
                if windowed:
                    win.sync = max(win.sync, i)
            elif step.startswith("trywait:"):                   # 1.5 stage 15d, after run 47546695642
                # "trywait:<seconds>:<line>": the line waited for at most
                # <seconds>; never seen, the boot goes on (that check fails
                # on its own) and every later step still runs.
                secs, want = step[8:].split(":", 1)
                lim = min(float(secs), left)
                i = serial.wait(lambda l, s=want: l == s, lim, win.sync if windowed else 0)
                print(f"TRYWAIT {want!r}: " + ("not seen in %.0f s, going on" % lim if i is None else "seen"),
                      flush=True)
                if i is not None and windowed:
                    win.sync = max(win.sync, i)
            elif step == "windowed":                            # 1.3 stage 5
                if not win:
                    raise ValueError("windowed needs --size")
                windowed = True
            elif step == "splash":                              # 1.3 stage 8
                i = serial.wait(lambda l: MARKER.match(l) is not None, left, used)
                if i is None:
                    print("MARKER not seen in %.0f s" % left, flush=True)
                    return 0
                used = i + 1
                n = int(MARKER.match(serial.lines[i]).group(1))
                qmp.command("stop")
                w, h, pix = qmp.screendump(dump)
                serial.poll()
                held = not any(l.startswith("desktop: hold %d over" % n) for l in serial.lines)
                qmp.command("cont")
                HANDOVER["before"] = (w, h, pix)
                want = desktop_ref.MW.splash(w, h, "ready", desktop_ref.FONTDIR)
                differ, first = fbcon_ref.compare(pix, want, w)
                extra = "" if first is None else ", first at %d,%d: screen %s, reference %s" % first
                print("SPLASHSCREEN size=%dx%d held=%s differ=%d (frame %d: the splash's ready state, "
                      "scripts/make-wallpaper.py%s)" % (w, h, "yes" if held else "no", differ, n, extra), flush=True)
            elif step == "handover":                            # 1.3 stage 8
                if "before" not in HANDOVER or "after" not in HANDOVER:
                    raise RuntimeError("handover: needs a splash step, then a screen step")
                (w, h, before), (w2, h2, after) = HANDOVER["before"], HANDOVER["after"]
                if (w, h) != (w2, h2):
                    raise RuntimeError("handover: the screens' sizes differ")
                md, out, b, first = desktop_ref.handover_check(w, h, before, after)
                allowed = "; ".join("%s %d,%d %dx%d" % ((k,) + tuple(r)) for k, r in b["allowed"].items())
                print("HANDOVER m_box=%d,%d,%dx%d m_differ=%d outside=%d (allowed: %s%s)" % (
                    b["m"] + (md, out, allowed, "" if first is None else "; the first outside at %d,%d" % first)),
                    flush=True)
            elif step == "ready":                               # 1.3 stage 4b
                if serial.wait(lambda l: MARKER.match(l) is not None, left) is None:
                    print("MARKER not seen in %.0f s" % left, flush=True)
                    return 0
                if win:                                         # 1.6a R4-3: the test options, as logged
                    lines = {ln.rstrip() for ln in serial.lines}
                    if "desktop: search off (no memory): the field is hidden" in lines:
                        win.menus.search = win.menus.grid_search = None
                    for size, word in ((desktop_ref.MPANEL_SMALL, "Small"), (desktop_ref.MPANEL_LARGE, "Large")):
                        if "Desktop: M panel %s (test option)" % word in lines:
                            win.menus.mpanel_size = size
            elif step.startswith("crash:"):                     # 1.3 stage 4b
                i = serial.wait(lambda l, s=step[6:]: l.strip() == s.strip(), left)
                if i is None:
                    print(f"CRASH {step[6:]!r}: not seen in {left:.0f} s", flush=True)
                    return 0
                crash_screen(qmp, a, dump)
            elif step.startswith("type:"):
                before = len(win.wm.events) if win else 0
                mbefore = len(win.menus.events) if win else 0       # 1.3 stage 5
                for kind, value in text_to_actions(step[5:]):
                    if kind == "wait":
                        time.sleep(value)
                        continue
                    if win:
                        win.mark_send()
                    qmp.command("send-key", keys=[{"type": "qcode", "data": k} for k in value],
                                **{"hold-time": 20})
                    if win:
                        model_keys(win, value)          # 1.3 stage 4b
                    time.sleep(0.05)
                if windowed and (len(win.wm.events) > before or len(win.menus.events) > mbefore):
                    wait_events(serial, win, before, mbefore)
            else:
                raise ValueError("unknown step %r" % step)
        print(f"PACKETS sent={m.sent} exact={m.exact}", flush=True)
        if size:
            font_check(serial, font)                    # 1.6a R2
        if windowed and win:
            events_report(serial, win)
        if a.until:
            left = max(a.timeout - (time.monotonic() - t0), 1)
            s = wait_serial(a.serial, a.until, left)
            print(f"UNTIL {a.until!r}: " + ("not seen in %.0f s" % left if s is None else f"seen after {s:.1f} s"),
                  flush=True)
        if os.path.exists(dump):
            os.remove(dump)
        return 0
    except Exception as e:                   # reported as a test failure by the caller
        print(f"qmp_desktop: ERROR: {e}")
        return 1


if __name__ == "__main__":
    sys.exit(main())
