#!/usr/bin/env python3
"""The desktop toolkit's reference renderer (1.3 stage 2; standard library
only).

Draws the test scenes of tests/desktopdump.c independently of the C
toolkit: from the rules written in kernel/display/ui_draw.h, ui_icon.h,
ui_widget.h and ui_rect.h, the Design Guide's colour tables
(docs/design/design-guide.md, section 2, read here, never tokens.h), the
pinned BDF files in third_party/terminus/ (never the generated C fonts),
and its own description of the icons (ICONS below, in dp, the arcs
computed here). It reuses scripts/make-wallpaper.py's fixed point (class
Fixed at 8 fraction bits: fx, mul, mix, byte), its capsule coverage, the
logo's strokes (STROKES, RX, RY) and tests/fbcon_ref.py's BDF reader and
code page 437 table. It never calls or translates the C toolkit.

    desktop_ref.py WIDTH HEIGHT SCENE OUT.ppm   the scene as a PPM (P6)
    desktop_ref.py WIDTH HEIGHT --many DIR SCENE...   each scene as DIR/py-SCENE.ppm, one run
                                                (the Glow drawn once; 1.6a R4-3)
    desktop_ref.py --tokens                    the token check (part static)
    desktop_ref.py --coverage-table OUT.h       test_coverage's reference table
    desktop_ref.py --contrast PAIRS             the contrast check (part static, 1.3 stage 4a)
    desktop_ref.py --contrast-light PAIRS       the same for the Light scenes (<scene>_light; 1.6a S4b)
    desktop_ref.py --light                      the Design Guide's section 19 against the code (1.6a S4b)

SCENE is prims, icons or widgets (tests/desktopdump.c describes them),
or (1.3 stage 3b) background or taskbar, the desktop's own pictures from
the rules of kernel/display/desktop_core.h (the wallpaper and the M at the
splash's place, from make-wallpaper.py, as the splash's reference does;
no text lies on the desktop's wallpaper). desktop(w, h, clock) is the
whole desktop for tests/qmp_desktop.py. 1.3 stage 4a: the window scenes
windows, windows_hover, windows_pressed and windows_exposed (two About
windows, from kernel/display/ui_window.h's and ui_about.h's rules; the
last is the first scene, drawn by the C side through the exposure path);
WM, the window manager's rules written again (tests/qmp_desktop.py
predicts the kernel's desktoplog lines and its windows with it);
desktop_windows(w, h, clock, windows), the desktop with windows on it.
1.3 stage 4b: the Console window's scenes console, console_inactive,
console_about and console_exposed (kernel/display/ui_console.h's rules: the
grid in tests/fbcon_ref.py's way, drawn only inside the window's inner
rounded shape; a fixed grid, DUMP_GRID; the last scene is console_about,
drawn by the C side through the exposure path); desktop_windows also
draws Console windows (a window with a "grid": the cells, the palette and
the cursor, as shadow_grid reads them from a saved vga_shadow).
1.3 stage 5: the menus, the M button and the Restart dialog (1.5 stage 6:
the power dialog; the M menu's row Power...)
(kernel/display/ui_menu.h, ui_dialog.h, desktop_core.h's M button
states): the scenes mbutton_hover, mbutton_pressed, menu_mouse, menu_key,
menu_hover, menu_desktop, dialog, dialog_key, dialog_tab,
dialog_pressed_cancel, dialog_pressed_restart and (1.5 stage 6)
dialog_pressed_shutdown (tests/desktopdump.c
describes them; menu_tiles and dialog_tiles are menu_key and dialog_tab
painted by the C side in tiles); Menus, the rules of ui_menus.h written
again (what the pointer and the keys do to the menus and the dialog, and
the desktoplog lines they give), which tests/qmp_desktop.py's model
follows; desktop_windows draws its M button, menu and dialog too.
--contrast reads the colour pairs tests/desktopdump.c recorded and checks
each against the Design Guide's section 12 table, recomputing the ratios
from tokens.h (CONTRAST lines; exit 1 on any failure).
--tokens compares kernel/display/tokens.h with both of the guide's colour
tables, and the colour constants of kernel/display/wallpaper_core.h and
pointer_core.h with their tokens (TOKEN_TWINS), printing "TOKENS ..." lines
and exiting 1 on any difference. --coverage-table (1.3 stage 3) writes the
capsule coverage that tests/unit/test_coverage.c compares
kernel/display/coverage_core.c with: its fixed-seed capsules, each one's
pixel box and the coverage of every pixel of the box and a 2-pixel margin
around it, from make-wallpaper.py's capsule rule (build/gen/coverage_ref.h,
never committed).
"""
import importlib.util
import math
import os
import re
import struct
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.join(HERE, "..")
sys.path.insert(0, HERE)
sys.dont_write_bytecode = True
import fbcon_ref  # noqa: E402

_spec = importlib.util.spec_from_file_location("make_wallpaper", os.path.join(ROOT, "scripts", "make-wallpaper.py"))
MW = importlib.util.module_from_spec(_spec)
_spec.loader.exec_module(MW)
K = MW.K                                    # Fixed(8): 24.8

# 1.5 stage 16a: the wallpaper (make-wallpaper.py's wallpaper(), about 9 s
# a size, once in every Python process that draws a desktop or a splash) is
# kept on disk when MADIRE_REF_CACHE names a folder (tests/qemu-tests.sh
# sets it in the build folder), so each test job computes each size once.
# The file's name is the SHA-256 of everything that decides the pixels:
# make-wallpaper.py's bytes (its code and fixed point), the width and
# height, and the colours (read from the Design Guide), so a change to any
# of them can never reuse an old file. The file holds the pixels and their
# own SHA-256; a file of the wrong length or whose bytes do not match it
# (damaged) is computed again. It is written under a temporary name and
# renamed into place, so a partly written file is never read.
_REF_CACHE = os.environ.get("MADIRE_REF_CACHE")
if _REF_CACHE:
    import hashlib
    with open(_spec.origin, "rb") as _f:
        _MW_SOURCE = hashlib.sha256(_f.read()).hexdigest()
    # 1.6a R1: the Glow (glow) and the desktop's background (the Glow with
    # the faint logo, desktop_wallpaper) are kept the same way, each under
    # its own name (the colours are fixed in make-wallpaper.py: tok unused).
    def _kept(computed, name):
        def kept(width, height, tok=None):
            tok = tok or MW.read_tokens()
            key = hashlib.sha256(("%s 2 %s %d %d %r" % (name, _MW_SOURCE, width, height,
                                                        sorted(tok.items()))).encode()).hexdigest()
            path = os.path.join(_REF_CACHE, "%s-%s.rgb" % (name, key))
            n = width * height * 3
            try:
                with open(path, "rb") as f:
                    data = f.read()
                if len(data) == n + 32 and hashlib.sha256(data[:n]).digest() == data[n:]:
                    return bytearray(data[:n])
            except OSError:
                pass
            out = computed(width, height, tok) if name == "wallpaper" else computed(width, height)
            os.makedirs(_REF_CACHE, exist_ok=True)
            tmp = "%s.%d.tmp" % (path, os.getpid())
            with open(tmp, "wb") as f:
                f.write(bytes(out) + hashlib.sha256(bytes(out)).digest())
            os.replace(tmp, path)
            return bytearray(out)
        return kept

    MW.wallpaper = _kept(MW.wallpaper, "wallpaper")
    MW.glow = _kept(MW.glow, "glow")
    MW.desktop_wallpaper = _kept(MW.desktop_wallpaper, "desktop")
    MW.glow_light = _kept(MW.glow_light, "glow-light")                          # 1.6a S4b
    MW.desktop_wallpaper_light = _kept(MW.desktop_wallpaper_light, "desktop-light")

FONTDIR = os.path.join(ROOT, "third_party", "terminus")
FONT_PX = {4: 16, 5: 20, 6: 24, 8: 32}      # the font height per scale step (Design Guide, section 3)
SCALES = (4, 5, 6, 8)

# The colour constants that predate tokens.h (1.2), each with its token.
TOKEN_TWINS = {
    "kernel/display/wallpaper_core.h": {
        "WP_BG_DEEP": "bg.deep", "WP_BG_BASE": "bg.base", "WP_BG_LOW": "bg.low",
        "WP_SURFACE_ACTIVE": "surface.active", "WP_ACCENT_GLOW": "accent.glow",
        "WP_ACCENT_LIGHT": "accent.light", "WP_ACCENT_DEEP": "accent.deep",
        "WP_TEXT": "text", "WP_TEXT_MUTED": "text.muted",
    },
    "kernel/display/pointer_core.h": {
        "POINTER_EDGE": "bg.deep", "POINTER_FILL": "text", "POINTER_SPINE": "accent",
        "POINTER_DANGER": "danger",     # 1.5 stage 14b: the not-allowed pointer's circle and slash
    },
}


# ---- Tokens ----

def guide_tokens(root=ROOT, headers=None):
    """[(token, 0xRRGGBB, table number)]: every row of the guide's tables
    whose header has an "Adopted" column, in order (the colour tables).
    headers, if given, gets {table number: that column's header}."""
    out, adopted, table = [], None, 0
    for line in open(os.path.join(root, "docs/design/design-guide.md"), encoding="utf-8"):
        s = line.strip()
        if not s.startswith("|"):
            adopted = None
            continue
        cols = [c.strip() for c in s.strip("|").split("|")]
        if cols[0] == "Token":
            adopted = next((i for i, c in enumerate(cols) if c.startswith("Adopted")), None)
            table += adopted is not None
            if adopted is not None and headers is not None:
                headers[table] = cols[adopted]
            continue
        if adopted is None or not re.fullmatch(r"`[a-z][a-z0-9.]*`", cols[0]):    # 1.6a R3: digits (accent.2)
            continue
        m = re.match(r"`#([0-9A-Fa-f]{6})`", cols[adopted])
        if not m:
            raise ValueError("Design Guide: no adopted colour for %s" % cols[0])
        out.append((cols[0].strip("`"), int(m.group(1), 16), table))
    return out


def colours(root=ROOT):
    """The tokens of the theme in use (1.6a S4b: set_light), with the accent
    in use (1.6a S4c: set_accent)."""
    return theme_colours(LIGHT, ACCENT, root)


ACCENT, BACKGROUND = 0, 0               # 1.6a S4c: set_accent, set_background (0: Blue, the Madire wallpaper)
ACCENT_NAMES = ("Blue", "Teal", "Green", "Amber", "Orange", "Rose", "Purple", "Slate")
BACKGROUND_NAMES = ("Madire wallpaper", "Night", "Ocean", "Pine", "Sand", "Clay", "Rose", "Plum", "Graphite")


def theme_colours(light, accent, root=ROOT):
    """1.6a S4c: a theme's tokens with an accent's seven (Blue: the theme's own)."""
    tok = dict(light_tables(root)[0]) if light else {t: v for t, v, _ in guide_tokens(root)}
    if accent:
        tok.update(accent_tables(root)[0][(ACCENT_NAMES[accent], bool(light))])
    return tok


def accent_tables(root=ROOT):
    """1.6a S4c: section 19's accents and backgrounds: ({(name, light):
    {token: 0xRRGGBB}}, {name: (Dark, Light)})."""
    acc, back, head = {}, {}, None
    text = open(os.path.join(root, "docs/design/design-guide.md"), encoding="utf-8").read().split("\n## 19.", 1)[-1]
    for line in text.split("\n"):
        if not line.startswith("|"):
            head = None
            continue
        cols = [c.strip().strip("`") for c in line.strip().strip("|").split("|")]
        if cols[0] in ("Accent", "Background"):
            head = cols
        elif head and not set(cols[0]) <= set("-"):
            vals = [int(c[1:], 16) for c in cols[1:] if re.fullmatch(r"#[0-9A-F]{6}", c)]
            if head[0] == "Accent" and len(vals) == 7 and cols[1] in ("Dark", "Light"):
                acc[(cols[0], cols[1] == "Light")] = dict(zip(head[2:], vals))
            elif head[0] == "Background" and len(vals) == 2:
                back[cols[0]] = tuple(vals)
            else:
                raise ValueError("Design Guide, section 19: a bad row: %s" % line)
    return acc, back


def solid_rgb(light, k):
    """Background k's colour (1 to 8; wallpaper_solid_rgb)."""
    return accent_tables()[1][BACKGROUND_NAMES[k]][1 if light else 0]


def _drop_kept():
    global _CICON_TOK
    _CICON_TOK = None
    for kept in (_glows, _glow_frosts, _backgrounds, _desk_cache, _frosts):
        kept.clear()


def set_accent(i):
    """1.6a S4c: the accent of every later rendering."""
    global ACCENT
    if i != ACCENT:
        ACCENT = i
        _drop_kept()


def set_background(i):
    """1.6a S4c: the background of every later rendering."""
    global BACKGROUND
    if i != BACKGROUND:
        BACKGROUND = i
        _drop_kept()


# ---- The Light theme (1.6a S4b; the Design Guide, section 19) ----

LIGHT = False                           # set_light


def light_tables(root=ROOT):
    """Section 19's two tables: ({token: 0xRRGGBB}, {amount: (Dark, Light)}),
    a colour there as 0xRRGGBB, a number as itself."""
    tok, amounts, in19 = {}, {}, False
    for line in open(os.path.join(root, "docs/design/design-guide.md"), encoding="utf-8"):
        s = line.strip()
        if s.startswith("## "):
            in19 = s.startswith("## 19.")
            continue
        if not in19 or not s.startswith("| `"):
            continue
        cols = [c.strip().strip("`") for c in s.strip("|").split("|")]
        vals = [int(c[1:], 16) if c.startswith("#") else int(c) if c.isdigit() else None for c in cols[1:3]]
        if len(cols) == 3:
            if cols[0] in tok or vals[0] is None:
                raise ValueError("Design Guide, section 19: %s twice, or without a colour" % cols[0])
            tok[cols[0]] = vals[0]
        else:
            if cols[0] in amounts or None in vals:
                raise ValueError("Design Guide, section 19: %s twice, or without its values" % cols[0])
            amounts[cols[0]] = tuple(vals)
    return tok, amounts


def set_light(on):
    """The theme of every later rendering: the colours (colours()), the
    amounts that differ (below) and the wallpaper. What was drawn in the
    other theme and kept is dropped."""
    global LIGHT, M_EDGE_RGB, M_EDGE_ALPHA, TASK_EDGE_ALPHA, PATH_EDGE_ALPHA, DOT_MIN_ALPHA
    global DESK_PLATE_A, DESK_CUT_A, LIST_CUT_A, SHADOW_WINDOW, SHADOW_TASKBAR, LABEL_SHADOW_RGB
    LIGHT = bool(on)
    a = {k: v[1 if on else 0] for k, v in light_tables()[1].items()}
    M_EDGE_RGB, M_EDGE_ALPHA = a["edge"], a["edge.m"]
    TASK_EDGE_ALPHA, PATH_EDGE_ALPHA, DOT_MIN_ALPHA = a["edge.tile"], a["edge.path"], a["dot.minimised"]
    DESK_PLATE_A, DESK_CUT_A, LIST_CUT_A = a["plate"], a["cut"], a["cut"]
    SHADOW_WINDOW = SHADOW_WINDOW[:2] + (a["shadow"],)
    SHADOW_TASKBAR = SHADOW_TASKBAR[:2] + (a["shadow"],)
    LABEL_SHADOW_RGB = a["label.shadow"]
    _drop_kept()


def c_defines(path):
    """{name: value} of the `#define NAME 0xRRGGBBu` lines of a header."""
    src = open(os.path.join(ROOT, path), encoding="ascii").read()
    return {n: int(v, 16) for n, v in re.findall(r"^#define\s+(\w+)\s+0x([0-9A-Fa-f]{6})u\b", src, re.M)}


def twin_defines(path, ui):
    """{name: (value, token define or None)} of a header's colour constants:
    `#define NAME 0xRRGGBBu`, or `#define NAME UI_TOKEN` (1.3 stage 3: the
    1.2 constants taken from tokens.h) with its value from tokens.h's
    defines `ui` (None for a name tokens.h does not define)."""
    src = open(os.path.join(ROOT, path), encoding="ascii").read()
    out = {n: (v, None) for n, v in c_defines(path).items()}
    for n, ref in re.findall(r"^#define\s+(\w+)\s+(UI_\w+)\s*(?:/\*.*\*/)?$", src, re.M):
        out[n] = (ui.get(ref), ref)
    return out


def tokens_check():
    headers = {}
    rows = guide_tokens(headers=headers)
    bad = 0
    # 1.6a R3: the Dark palette v2's table ("Adopted v0.3", one table, after
    # the 1.2 ones) may list a token of the 1.2 tables again; its value is
    # the one in force (tokens.h). The 1.2 tables keep the 1.2 values, which
    # the 13 frozen twins below must still equal.
    v3 = sorted(n for n, h in headers.items() if h == "Adopted v0.3")
    if len(v3) > 1:
        print("TOKENS FAIL: %d tables are headed Adopted v0.3" % len(v3))
        bad += 1
    tok = {t: v for t, v, _ in rows}          # later rows win: v0.3's values
    tok12 = {t: v for t, v, n in rows if n not in v3}
    n12 = sum(1 for r in rows if r[2] not in v3)
    if len(tok12) != n12:
        print("TOKENS FAIL: a token appears twice in the guide's 1.2 tables")
        bad += 1
    v3rows = [r for r in rows if r[2] in v3]
    if len({t for t, _, _ in v3rows}) != len(v3rows):
        print("TOKENS FAIL: a token appears twice in the v0.3 table")
        bad += 1
    if v3 and any(n > v3[0] for _, _, n in rows if n not in v3):
        print("TOKENS FAIL: a 1.2 colour table comes after the v0.3 table")
        bad += 1
    if v3:
        print("TOKENS v0.3: table %d, %d tokens (%d replace a 1.2 value, %d new)" %
              (v3[0], len(v3rows), sum(1 for t, _, _ in v3rows if t in tok12),
               sum(1 for t, _, _ in v3rows if t not in tok12)))
    defs = c_defines("kernel/display/tokens.h")
    want = {"UI_" + t.upper().replace(".", "_"): (t, v) for t, v in tok.items()}
    for name, (t, v) in want.items():
        if defs.get(name) != v:
            print("TOKENS FAIL: %s (%s) is %s in tokens.h, #%06X in the guide" %
                  (name, t, "missing" if name not in defs else "0x%06X" % defs[name], v))
            bad += 1
    for name in sorted(set(defs) - set(want)):
        print("TOKENS FAIL: %s in tokens.h is no token of the guide" % name)
        bad += 1
    tables = sorted({n for _, _, n in rows})
    print("TOKENS guide: %d tokens in %d tables (%s); tokens.h: %d defines" %
          (len(tok), len(tables), ", ".join("%d in table %d" % (sum(1 for r in rows if r[2] == n), n)
                                             for n in tables), len(defs)))
    for path, twins in TOKEN_TWINS.items():
        got = twin_defines(path, defs)
        for name in sorted(set(got) - set(twins)):
            print("TOKENS FAIL: %s in %s has no token assigned (TOKEN_TWINS)" % (name, path))
            bad += 1
        for name, t in twins.items():
            v, ref = got.get(name, (None, None))
            # A constant named by a token must name its own token's define;
            # since 1.6a R3 each equals its token's 1.2 value (frozen).
            ok = v is not None and v == tok12.get(t) and ref in (None, "UI_" + t.upper().replace(".", "_"))
            print("TOKENS twin %s %s = %s -> %s (1.2) %s" % (path.split("/")[-1], name,
                  "0x%06X" % v if v is not None else "missing", t, "equal" if ok else "DIFFERENT"))
            bad += not ok
    print("TOKENS result: %s" % ("PASS" if bad == 0 else "FAIL (%d)" % bad))
    return 0 if bad == 0 else 1


# ---- The screen ----

def px(dp, s):
    return (dp * s + 2) // 4


def rgb3(v):
    return bytes(((v >> 16) & 0xFF, (v >> 8) & 0xFF, v & 0xFF))


def meet(a, b):
    """The overlap of two (x, y, w, h), or None."""
    if a is None or b is None or a[2] <= 0 or a[3] <= 0 or b[2] <= 0 or b[3] <= 0:
        return None
    x0, y0 = max(a[0], b[0]), max(a[1], b[1])
    x1, y1 = min(a[0] + a[2], b[0] + b[2]), min(a[1] + a[3], b[1] + b[3])
    return (x0, y0, x1 - x0, y1 - y0) if x1 > x0 and y1 > y0 else None


class Screen:
    def __init__(self, w, h, fill):
        self.w, self.h = w, h
        self.pix = bytearray(rgb3(fill) * (w * h))
        self.clip = (0, 0, w, h)

    def set_clip(self, r):
        self.clip = meet(r, (0, 0, self.w, self.h))

    def span(self, y, x0, x1, c):
        k = self.clip
        if k is None or not k[1] <= y < k[1] + k[3]:
            return
        x0, x1 = max(x0, k[0]), min(x1, k[0] + k[2])
        if x1 > x0:
            o = (y * self.w + x0) * 3
            self.pix[o:o + (x1 - x0) * 3] = rgb3(c) * (x1 - x0)

    def put(self, x, y, c):
        self.span(y, x, x + 1, c)

    def blend(self, x, y, c, a):
        k = self.clip
        if a <= 0 or k is None or not (k[0] <= x < k[0] + k[2] and k[1] <= y < k[1] + k[3]):
            return
        o = (y * self.w + x) * 3
        v = K.mix(K.rgb(self.pix[o:o + 3]), K.rgb(rgb3(c)), a)
        self.pix[o:o + 3] = bytes(K.byte(t) for t in v)


def fill(scr, r, c):
    if r[2] <= 0 or r[3] <= 0:
        return
    for y in range(r[1], r[1] + r[3]):
        scr.span(y, r[0], r[0] + r[2], c)


TL, TR, BL, BR = 1, 2, 4, 8


def radius_of(r, radius):
    return max(0, min(radius, r[2] // 2, r[3] // 2))


def inset(R, j):
    """Columns left out of a corner square's row j (from the corner): the
    pixels whose centre is outside the quarter-circle of radius R."""
    q = 4 * R * R - (2 * R - 2 * j - 1) ** 2
    return max(0, -(-(2 * R - 1 - math.isqrt(q)) // 2))


def row_of(r, R, corners, y):
    """[x0, x1) of row y inside the rounded rectangle, or None."""
    if r[2] <= 0 or r[3] <= 0 or not r[1] <= y < r[1] + r[3]:
        return None
    top, bottom = y - r[1], r[1] + r[3] - 1 - y
    left = right = 0
    if top < R:
        left, right = (inset(R, top) if corners & TL else 0), (inset(R, top) if corners & TR else 0)
    elif bottom < R:
        left, right = (inset(R, bottom) if corners & BL else 0), (inset(R, bottom) if corners & BR else 0)
    return r[0] + left, r[0] + r[2] - right


def fill_round(scr, r, radius, corners, c):
    R = radius_of(r, radius)
    for y in range(r[1], r[1] + max(r[3], 0)):
        sp = row_of(r, R, corners, y)
        if sp:
            scr.span(y, sp[0], sp[1], c)


def inflate(r, d):
    x0, y0, x1, y1 = r[0] - d, r[1] - d, r[0] + r[2] + d, r[1] + r[3] + d
    return (x0, y0, x1 - x0, y1 - y0) if x1 > x0 and y1 > y0 and r[2] > 0 and r[3] > 0 else (0, 0, 0, 0)


def frame_round(scr, r, radius, width, corners, c):
    if r[2] <= 0 or r[3] <= 0 or width <= 0:
        return
    R = radius_of(r, radius)
    inner = inflate(r, -width)
    Ri = radius_of(inner, R - width)
    for y in range(r[1], r[1] + r[3]):
        a = row_of(r, R, corners, y)
        if not a:
            continue
        b = row_of(inner, Ri, corners, y)
        if b and b[0] < b[1]:
            scr.span(y, a[0], b[0], c)
            scr.span(y, b[1], a[1], c)
        else:
            scr.span(y, a[0], a[1], c)


_fonts = {}


def font(s, bold):
    """The interface's font of step s (1.6a R2: the interface font where
    use_uifont registered it, else the bitmap font)."""
    if UIFONT["step"] == s:
        return UIFONT["faces"][bool(bold)]
    return _bitmap_font(s, bold)


def _bitmap_font(s, bold):
    key = (s, bold)
    if key not in _fonts:
        h = FONT_PX[s]
        glyphs, w, fh = fbcon_ref.read_bdf(os.path.join(FONTDIR, "ter-u%d%s.bdf" % (h, "b" if bold else "n")))
        if fh != h:
            raise ValueError("ter-u%d: height %d" % (h, fh))
        _fonts[key] = (glyphs, w, h)
    return _fonts[key]


def text(scr, f, x, y, s, c):
    if isinstance(f, UIFace):           # 1.6a R2: the interface font
        f.draw(scr, x, y, s, c)
        return
    glyphs, w, h = f
    for i, byte in enumerate(s):
        rows = glyphs[fbcon_ref.code_point(byte)]
        for gy in range(h):
            for gx in range(w):
                if (rows[gy] >> (w - 1 - gx)) & 1:
                    scr.put(x + i * w + gx, y + gy, c)


def text_alpha(scr, f, x, y, s, c, a):
    """1.6a R3 (ui_text_alpha): text at a / 256: the interface font by its
    coverage times a, a bitmap font's inked pixels each blended by a."""
    if isinstance(f, UIFace):
        f.draw(scr, x, y, s, c, min(a, 256))
        return
    glyphs, w, h = f
    for i, byte in enumerate(s):
        rows = glyphs[fbcon_ref.code_point(byte)]
        for gy in range(h):
            for gx in range(w):
                if (rows[gy] >> (w - 1 - gx)) & 1:
                    scr.blend(x + i * w + gx, y + gy, c, a)


# ---- 1.6a R2: the interface font (Inter, the boot module madire-ui.font) ----
#
# The module's format and drawing rules are kernel/display/ui_font_aa.h's
# comment, read here from the module file itself (the faces' glyphs, maps
# and kerning; never the C code). use_uifont(path, step) registers the faces
# 13/400 and 13/600 of one scale step, as desktop.c's desk_uifont_open does
# for the boot's step; font(s, bold) then returns them at that step (the
# bitmap fonts at every other). mono(s) is the bitmap regular (the Console,
# the Text Viewer's body and the About footer stay monospace). Text is
# measured by boundaries (ui_draw.h): B(i) is i x width for a bitmap font
# and the rounded pen before byte i for the interface font.

UIFONT = {"step": 0, "faces": {}}


class UIFace:
    """One face at one scale of the module (ui_font_aa.h's format 1.0)."""

    def __init__(self, m, rec):
        self.size, self.weight, self.scale, count = struct.unpack_from("<HHHH", m, rec)
        _, _, self.h, self.base, self.track, kt = struct.unpack_from("<hhHHhH", m, rec + 8)
        self.em64, moff, goff = struct.unpack_from("<III", m, rec + 20)
        data = struct.unpack_from("<I", m, 48)[0]
        self.map = m[moff:moff + 256]
        self.glyphs = []
        for g in range(count):
            adv, w, h, xo, yo, _, off = struct.unpack_from("<HBBbbHI", m, goff + 12 * g)
            self.glyphs.append((adv, w, h, xo, yo, m[data + off:data + off + (w + 1) // 2 * h]))
        self.kern = {}
        if kt != 0xFFFF:
            koff, pairs = struct.unpack_from("<II", m, struct.unpack_from("<I", m, 40)[0] + 8 * kt)
            for i in range(pairs):
                a, b, units = struct.unpack_from("<BBh", m, koff + 4 * i)
                v = units * self.em64          # round(units x em64 / 2048), halves away from zero
                self.kern[(a, b)] = (v + 1024) // 2048 if v >= 0 else -((-v + 1024) // 2048)
        self.width = max(1, min(255, (self.step(0x30, None) + 32) >> 6))    # uifont_as_font: the digit 0

    def step(self, byte, nxt):
        """uifont_advance: the pen's step (1/64 px) at byte, the kerning
        towards nxt (None: the last byte) included."""
        g = self.map[byte]
        st = self.glyphs[g][0] + self.track
        if nxt is not None:
            st += self.kern.get((g, self.map[nxt]), 0)
        return max(st, 0)               # 1.6a R2 review: never back (Inter's least step: 104)

    def pens(self, s):
        """The pens before each byte and after the last (len(s) + 1 values)."""
        out, pen = [0], 0
        for i, b in enumerate(s):
            pen += self.step(b, s[i + 1] if i + 1 < len(s) else None)
            out.append(pen)
        return out

    def draw(self, scr, x, y, s, c, a=256):
        """a < 256 (1.6a R3, uifont_draw_alpha): each coverage times a / 256,
        rounded ((cov a + 128) >> 8)."""
        k = scr.clip
        if k is None or a <= 0:
            return
        pens = self.pens(s)
        for i, b in enumerate(s):
            _, w, h, xo, yo, bits = self.glyphs[self.map[b]]
            gx, gy, stride = x + ((pens[i] + 32) >> 6) + xo, y + self.base + yo, (w + 1) // 2
            for r in range(h):
                py = gy + r
                if not k[1] <= py < k[1] + k[3]:
                    continue
                for col in range(w):
                    px_ = gx + col
                    if not k[0] <= px_ < k[0] + k[2]:
                        continue
                    q = bits[r * stride + col // 2] >> (0 if col & 1 else 4) & 15
                    if not q:
                        continue
                    cov = 256 if q == 15 else (q * 256 + 7) // 15
                    if a < 256:
                        cov = (cov * a + 128) >> 8
                    if cov >= 256:
                        scr.put(px_, py, c)
                    else:
                        scr.put(px_, py, mix(get(scr, px_, py), c, cov))


def use_uifont(path, step):
    """Registers the module's 13/400 and 13/600 faces at step (0: none,
    the bitmap fonts everywhere, as with no module)."""
    UIFONT["step"], UIFONT["faces"], UIFONT["module"] = 0, {}, None
    if not path or not step:
        return
    with open(path, "rb") as fh:
        m = fh.read()
    if m[:8] != b"MADIREUF" or struct.unpack_from("<HH", m, 8) != (1, 0) or struct.unpack_from("<I", m, 16)[0] != len(m):
        raise ValueError("%s: not a madire-ui.font 1.0 module" % path)
    faces, foff = struct.unpack_from("<H", m, 24)[0], struct.unpack_from("<I", m, 36)[0]
    got = {}
    for i in range(faces):
        rec = foff + 32 * i
        size, weight, scale = struct.unpack_from("<HHH", m, rec)
        if size == 13 and weight in (400, 600) and scale == step * 25:
            got[weight == 600] = UIFace(m, rec)
    if len(got) != 2:
        raise ValueError("%s: no 13/400 and 13/600 at %d %%" % (path, step * 25))
    UIFONT["step"], UIFONT["faces"] = step, got
    UIFONT["module"] = m


def uifont_face(size, weight, step):
    """uifont_find: the registered module's face size/weight at step, or
    None (no module, or no such face)."""
    m = UIFONT.get("module")
    if not m or UIFONT["step"] != step:
        return None
    faces, foff = struct.unpack_from("<H", m, 24)[0], struct.unpack_from("<I", m, 36)[0]
    for i in range(faces):
        if struct.unpack_from("<HHH", m, foff + 32 * i) == (size, weight, step * 25):
            return UIFace(m, foff + 32 * i)
    return None


def font_small(s):
    """1.6a R3: ui_fonts_small: the module's 12/400 where registered, else regular."""
    return uifont_face(12, 400, s) or font(s, False)


def font_label(s):
    """1.6a R3: ui_fonts_label: the module's 12/500 where registered, else regular."""
    return uifont_face(12, 500, s) or font(s, False)


def font_heading(s):
    """1.6a R3: ui_fonts_heading: the module's 11/600 where registered, else regular."""
    return uifont_face(11, 600, s) or font(s, False)


def mono(s):
    """The bitmap regular font of step s (ui_fonts_mono)."""
    return _bitmap_font(s, False)


def fwidth(f):
    """The font's width (struct font's: a bitmap font's cell, the interface
    font's digit 0)."""
    return f.width if isinstance(f, UIFace) else f[1]


def fheight(f):
    return f.h if isinstance(f, UIFace) else f[2]


def text_w(f, s, n=None):
    """ui_text_width_n: the width of s[:n] as a text of its own."""
    s = s if n is None else s[:n]
    if isinstance(f, UIFace):
        return (f.pens(s)[-1] + 32) >> 6
    return len(s) * f[1]


def text_x(f, s, i):
    """ui_text_x: B(i) of the text s (i clamped to len(s))."""
    i = min(i, len(s))
    if isinstance(f, UIFace):
        return (f.pens(s)[i] + 32) >> 6
    return i * f[1]


def text_fits(f, s, most):
    """ui_text_fits: the most leading bytes whose own width is at most most."""
    if most < 0:
        return 0
    if not isinstance(f, UIFace):
        return len(s) if f[1] == 0 else min(most // f[1], len(s))
    pen, k = 0, 0
    while k < len(s):
        if (pen + f.step(s[k], None) + 32) >> 6 > most:
            break
        pen += f.step(s[k], s[k + 1] if k + 1 < len(s) else None)
        k += 1
    return k


def text_hit(f, s, x):
    """ui_text_hit: the boundary nearest x (bytes i with 2x >= B(i) + B(i + 1))."""
    if x <= 0:
        return 0
    if not isinstance(f, UIFace):
        return 0 if f[1] == 0 else min((2 * x + f[1]) // (2 * f[1]), len(s))
    b = [(p + 32) >> 6 for p in f.pens(s)]
    i = 0
    while i < len(s) and 2 * x >= b[i] + b[i + 1]:
        i += 1
    return i


def text_under(f, s, x):
    """ui_text_under: the byte under x (bytes i with B(i + 1) <= x)."""
    if x < 0:
        return 0
    if not isinstance(f, UIFace):
        return 0 if f[1] == 0 else min(x // f[1], len(s))
    b = [(p + 32) >> 6 for p in f.pens(s)]
    i = 0
    while i < len(s) and b[i + 1] <= x:
        i += 1
    return i


# ---- Icons (Design Guide, section 5) ----

def arc(cx, cy, r, a0, a1, step):
    """Points of a circle from a0 to a1 degrees clockwise from the top."""
    return [(cx + r * math.sin(math.radians(a)), cy - r * math.cos(math.radians(a))) for a in range(a0, a1 + 1, step)]


def box(x0, y0, x1, y1):
    return [(x0, y0), (x1, y0), (x1, y1), (x0, y1), (x0, y0)]


ICONS = {   # in dp on the 24 dp grid; the M is the logo's strokes (below)
    "console": [box(3, 5, 21, 19), [(7, 9), (10, 12), (7, 15)], [(12, 15), (16, 15)]],
    "about": [arc(12, 12, 9, 0, 360, 15), [(12, 7.5)], [(12, 11), (12, 16.5)]],
    "restart": [arc(12, 13, 8, 60, 360, 15), [(9, 2), (12, 5), (9, 8)]],
    "calculator": [box(5, 3, 19, 21), [(8, 7), (16, 7)], [(9, 12)], [(15, 12)], [(9, 17)], [(15, 17)]],
    "close": [[(6, 6), (18, 18)], [(18, 6), (6, 18)]],
    "plus": [[(12, 5), (12, 19)], [(5, 12), (19, 12)]],
    "minus": [[(5, 12), (19, 12)]],
    "times": [[(7, 7), (17, 17)], [(17, 7), (7, 17)]],
    "divide": [[(5, 12), (19, 12)], [(12, 6.5)], [(12, 17.5)]],
    "backspace": [[(8, 5), (21, 5), (21, 19), (8, 19), (2, 12), (8, 5)], [(12, 9.5), (17, 14.5)],
                  [(17, 9.5), (12, 14.5)]],
    "chevron": [[(9, 5), (16, 12), (9, 19)]],
    # 1.5 stage 8: the title-bar buttons' icons and the power icon.
    "minimise": [[(6, 12), (18, 12)]],
    "maximise": [box(6, 6, 18, 18)],
    "unmaximise": [box(5, 9, 15, 19), [(9, 9), (9, 5), (19, 5), (19, 15), (15, 15)]],
    "power": [arc(12, 13, 8, 30, 330, 15), [(12, 3), (12, 12)]],
    # 1.5 stage 12: the Files toolbar's Back, Forward and Up.
    "back": [[(5, 12), (19, 12)], [(11, 6), (5, 12), (11, 18)]],
    "forward": [[(5, 12), (19, 12)], [(13, 6), (19, 12), (13, 18)]],
    "up": [[(12, 5), (12, 19)], [(6, 11), (12, 5), (18, 11)]],
}
# 1.5 stage 12 (the owner's mockup decisions): the Files window's own stroke
# icons, a second table (icons.c's icon_points2 ...) outside the 1.3 icon
# scene's list (ICON_ORDER): its buttons, the checkbox's tick and the
# sidebar's places (the path bar's home icon is the place's).
ICONS.update({
    "new_folder": [[(3, 6), (9, 6), (11, 8), (21, 8), (21, 19), (3, 19), (3, 6)], [(12, 11), (12, 17)],
                   [(9, 14), (15, 14)]],
    "new_file": [[(6, 3), (14, 3), (19, 8), (19, 21), (6, 21), (6, 3)], [(14, 3), (14, 8), (19, 8)],
                 [(12.5, 11), (12.5, 17)], [(9.5, 14), (15.5, 14)]],
    "open": [[(3, 19), (3, 6), (9, 6), (11, 8), (19, 8), (19, 11)], [(3, 19), (6, 11), (21, 11), (18, 19), (3, 19)]],
    "rename": [[(5, 19), (5, 15), (16, 4), (20, 8), (9, 19), (5, 19)], [(13, 7), (17, 11)]],
    "list": [[(9, 7), (20, 7)], [(9, 12), (20, 12)], [(9, 17), (20, 17)], [(5, 7)], [(5, 12)], [(5, 17)]],
    "grid": [box(4, 4, 10, 10), box(14, 4, 20, 10), box(4, 14, 10, 20), box(14, 14, 20, 20)],
    "check": [[(6, 12), (10, 16), (18, 8)]],
    "place_home": [[(4, 11), (12, 4), (20, 11)], [(6, 9), (6, 20), (18, 20), (18, 9)],
                   [(10, 20), (10, 14), (14, 14), (14, 20)]],
    "place_desktop": [box(3, 4, 21, 16), [(12, 16), (12, 20)], [(8, 20), (16, 20)]],
    "place_documents": [[(6, 3), (14, 3), (19, 8), (19, 21), (6, 21), (6, 3)], [(14, 3), (14, 8), (19, 8)],
                        [(9, 13), (16, 13)], [(9, 17), (16, 17)]],
    "place_downloads": [[(12, 4), (12, 15)], [(7, 10), (12, 15), (17, 10)], [(5, 20), (19, 20)]],
    "place_pictures": [box(3, 5, 21, 19), [(6, 16), (10, 11), (14, 15), (16, 13), (18, 16)], [(16, 9)]],
    "place_music": [[(10, 17), (10, 5), (19, 3), (19, 15)], arc(7.5, 17, 2.5, 0, 360, 45), arc(16.5, 15, 2.5, 0, 360, 45)],
    "place_videos": [[(8, 5), (19, 12), (8, 19), (8, 5)]],
    "place_trash": [[(4, 7), (20, 7)], [(9, 7), (9, 4), (15, 4), (15, 7)], [(6, 7), (7, 20), (17, 20), (18, 7)],
                    [(10, 10), (10, 17)], [(14, 10), (14, 17)]],
    "place_thispc": [box(5, 5, 19, 15), [(3, 19), (21, 19)], [(5, 15), (3, 19)], [(19, 15), (21, 19)]],
    # 1.5 stage 13: Cut, Copy, Paste and Restore (icons.c's second table).
    "cut": [arc(7, 17, 3, 0, 360, 45), arc(17, 17, 3, 0, 360, 45), [(9, 15), (17, 5)], [(15, 15), (7, 5)]],
    "copy": [[(9, 7), (9, 3), (19, 3), (19, 15), (15, 15)], box(5, 7, 15, 21)],
    "paste": [[(9, 5), (6, 5), (6, 21), (18, 21), (18, 5), (15, 5)], box(9, 3, 15, 7), [(9, 12), (15, 12)],
              [(9, 16), (15, 16)]],
    "restore": [[(9, 5), (5, 9), (9, 13)], [(5, 9)] + arc(15, 14, 5, 0, 180, 15) + [(8, 19)]],
    # 1.5 stage 15c: the This PC tree's unfolded chevron.
    "chevron_down": [[(5, 9), (12, 16), (19, 9)]],
    # 1.5 stage 15f (the owner's decision, 2026-12-07): the Pin rows' push pin and the pin crossed out.
    "pin": [[(6, 3), (18, 3)], [(8, 3), (8, 10), (4, 15), (20, 15), (16, 10), (16, 3)], [(12, 15), (12, 21)]],
    "unpin": [[(6, 3), (18, 3)], [(8, 3), (8, 10), (4, 15), (20, 15), (16, 10), (16, 3)], [(12, 15), (12, 21)],
              [(3, 3), (21, 21)]],
    # 1.6a R3: Files' "..." button, three dots.
    "more": [[(6, 12)], [(12, 12)], [(18, 12)]],
    # 1.6a R4-3: the search fields' magnifier and the App grid button's nine dots.
    "search": [arc(10.5, 10.5, 6.5, 0, 360, 30), [(15.5, 15.5), (20, 20)]],
    "apps": [[(x, y)] for y in (6, 12, 18) for x in (6, 12, 18)],
    # 1.6a S4c-2: Madire Settings (a gear: two circles, eight teeth) and its Colours page (a palette).
    "settings": [arc(12, 12, 3, 0, 360, 30), arc(12, 12, 6.5, 0, 360, 15)] +
                [[(12 + 6.5 * c, 12 + 6.5 * d), (12 + 9.3 * c, 12 + 9.3 * d)] for c, d in (
                    (1, 0), (.707, .707), (0, 1), (-.707, .707), (-1, 0), (-.707, -.707), (0, -1), (.707, -.707))],
    "palette": [arc(12, 12, 9, 0, 360, 15), [(8, 10)], [(12, 7.5)], [(16, 10)], [(15.5, 14.5)]],
})
S12_ICON_ORDER = ["new_folder", "new_file", "open", "rename", "list", "grid", "check", "place_home", "place_desktop",
                  "place_documents", "place_downloads", "place_pictures", "place_music", "place_videos",
                  "place_trash", "place_thispc", "cut", "copy", "paste", "restore", "chevron_down",
                  "pin", "unpin", "more", "search", "apps", "settings", "palette"]
ICON_ORDER = ["M", "console", "about", "restart", "calculator", "close", "plus", "minus", "times", "divide",
              "backspace", "chevron", "minimise", "maximise", "unmaximise", "power", "back", "forward", "up"]


def unit(v):
    return int(math.floor(8 * v + 0.5))      # 1/8 dp


def icon(scr, name, x, y, p, c):
    """Icon `name` in the p x p box at (x, y) (ui_icon.h's rules; 1.5 stage
    12: a colour icon's own colours, c unused)."""
    if name in CICONS:
        return cicon(scr, name, x, y, p)
    ox, oy, caps = x << 8, y << 8, []
    if name == "M":
        # 1.6a R1 (R-4): the logo's rule (make-wallpaper.py's logo_paint)
        # inside the box: each stroke in turn, in its steps' colours; c unused.
        m = K.fx(22 * p, 24 * 210)
        mid, half = K.fx(p, 2), K.fx(167, 2)
        lox = ox + mid - 144 * m
        for k, (x1, y1, x2, y2) in enumerate(MW.STROKES):
            cov = {}
            MW.capsule(K, cov, ox + mid + (x1 - 144) * m, oy + mid + K.mul(K.fx(y1 * MW.RX, MW.RY) - half, m),
                       ox + mid + (x2 - 144) * m, oy + mid + K.mul(K.fx(y2 * MW.RX, MW.RY) - half, m),
                       MW.RX * m, scr.w, scr.h)
            for (qx, qy), a in sorted(cov.items()):
                if x <= qx < x + p and y <= qy < y + p:
                    r_, g_, b_ = MW.LOGO_RGB[MW.logo_step(k, qx, lox, m)]
                    scr.blend(qx, qy, r_ << 16 | g_ << 8 | b_, a)
        return
    else:
        r = K.fx(8 * p, 192)
        for poly in ICONS[name]:
            pts = [(ox + K.fx(unit(a) * p, 192), oy + K.fx(unit(b) * p, 192)) for a, b in poly]
            segs = [(pts[0], pts[0])] if len(pts) == 1 else list(zip(pts, pts[1:]))
            caps += [(a[0], a[1], b[0], b[1], r) for a, b in segs]
    cov = {}
    for x1, y1, x2, y2, r in caps:
        MW.capsule(K, cov, x1, y1, x2, y2, r, scr.w, scr.h)
    for (qx, qy), a in sorted(cov.items()):
        if x <= qx < x + p and y <= qy < y + p:
            scr.blend(qx, qy, c, a)


# ---- Colour icons (1.5 stage 12; docs/plans/1.5.md, note (12)(a); the
# Design Guide, section 5; kernel/display/ui_cicon.h) ----
#
# Each icon has two designs, on a 16 dp and a 48 dp grid, given here in dp
# (stored in 1/8 dp units: unit()). A shape is ("rrect", colour, (x0, y0,
# x1, y1, radius), trace), ("poly", colour, [points], trace) or ("stroke",
# colour, [points], trace): a filled rounded rectangle, a filled polygon
# (even-odd) or a 2 dp polyline of capsules (as the stroke icons). trace:
# None, "bg" (the pair it makes with the background is checked) or a token
# (the pair with that token's shape under it).

def _folder(sz, tint="icon.tint.folder"):
    """1.6a R3 (the owner, 25 Dec 2026): the back and the front flat in the
    tint (accent.hover and accent before)."""
    if sz == 16:
        return [("rrect", tint, (1.5, 4, 14.5, 13.5, 1), "bg"),
                ("poly", tint, [(9, 4.5), (10.25, 2.5), (14, 2.5), (14.5, 3), (14.5, 4.5)], "bg"),
                ("rrect", tint, (1.5, 5.5, 14.5, 13.5, 1), "bg"),
                ("rrect", "accent.light", (2.5, 5.5, 13.5, 6.5, 0), None)]
    return [("rrect", tint, (4, 12, 44, 40, 2), "bg"),
            ("poly", tint, [(28, 13), (31, 8), (42, 8), (44, 10), (44, 13)], "bg"),
            ("rrect", tint, (4, 15, 44, 40, 2), "bg"),
            ("rrect", "accent.light", (6, 15, 42, 16, 0), None)]


def _folder_tint(name):
    return "icon.tint.home" if name == "home" else "icon.tint.folder"


def _emblem(name, sz):
    e, t = "text.on.accent", _folder_tint(name)      # 1.6a R3: traced against the folder's tint
    if sz == 16:
        return {
            "home": [("poly", e, [(8, 7), (10.75, 9.5), (10, 9.5), (10, 12), (6, 12), (6, 9.5), (5.25, 9.5)], t)],
            "desktop": [("rrect", e, (5.25, 7.5, 10.75, 10.75, 0), t), ("rrect", e, (6.75, 11, 9.25, 12, 0), t)],
            "documents": [("poly", e, [(6, 7), (9, 7), (10.25, 8.25), (10.25, 12.25), (6, 12.25)], t)],
            "downloads": [("poly", e, [(7.25, 7), (8.75, 7), (8.75, 9.5), (10.5, 9.5), (8, 12), (5.5, 9.5),
                                       (7.25, 9.5)], t)],
            "pictures": [("poly", e, [(5.25, 12.25), (7.5, 9), (9, 10.5), (9.75, 9.75), (10.75, 12.25)], t),
                         ("rrect", e, (9, 6.75, 10.5, 8.25, 0.75), t)],
            "music": [("rrect", e, (8.5, 7, 9.5, 11.5, 0), t), ("rrect", e, (6, 10, 9.5, 12.5, 1.25), t),
                      ("poly", e, [(9.5, 7), (11, 7.75), (11, 9), (9.5, 8.25)], t)],
            "videos": [("poly", e, [(6.5, 7.25), (10.75, 9.75), (6.5, 12.25)], t)],
        }[name]
    return {
        "home": [("stroke", e, [(17, 28), (24, 21), (31, 28)], t), ("stroke", e, [(20, 26), (20, 34), (28, 34), (28, 26)], t)],
        "desktop": [("stroke", e, [(17, 22), (31, 22), (31, 31), (17, 31), (17, 22)], t),
                    ("stroke", e, [(24, 31), (24, 34)], t), ("stroke", e, [(20, 34), (28, 34)], t)],
        "documents": [("stroke", e, [(19, 21), (26, 21), (29, 24), (29, 35), (19, 35), (19, 21)], t),
                      ("stroke", e, [(21.5, 27), (26.5, 27)], t), ("stroke", e, [(21.5, 31), (26.5, 31)], t)],
        "downloads": [("stroke", e, [(24, 21), (24, 30)], t), ("stroke", e, [(19.5, 25.5), (24, 30), (28.5, 25.5)], t),
                      ("stroke", e, [(18, 34), (30, 34)], t)],
        "pictures": [("stroke", e, [(17, 22), (31, 22), (31, 34), (17, 34), (17, 22)], t),
                     ("stroke", e, [(20, 31), (24, 26.5), (28, 31)], t), ("stroke", e, [(27.5, 25.5)], t)],
        "music": [("stroke", e, [(27, 21), (27, 32)], t), ("stroke", e, [(27, 21), (31, 23)], t),
                  ("stroke", e, [(27, 32), (26.4, 33.4), (25, 34), (23.6, 33.4), (23, 32), (23.6, 30.6), (25, 30),
                                 (26.4, 30.6), (27, 32)], t)],
        "videos": [("stroke", e, [(21, 22), (30, 28), (21, 34), (21, 22)], t)],
    }[name]


def _file(sz, lines):
    """1.6a R3: the page in icon.tint.page (text before), the lines in
    accent.pressed (accent before: 2.16:1 on the page)."""
    pg, ln = "icon.tint.page", "accent.pressed"
    if sz == 16:
        out = [("poly", pg, [(3, 1.5), (10, 1.5), (13, 4.5), (13, 14.5), (3, 14.5)], "bg"),
               ("poly", "text.muted", [(10, 1.5), (13, 4.5), (10, 4.5)], None)]
        if lines:
            out += [("rrect", ln, (5, 7, 11, 8, 0), pg), ("rrect", ln, (5, 9.5, 11, 10.5, 0), pg),
                    ("rrect", ln, (5, 12, 9, 13, 0), pg)]
        return out
    out = [("poly", pg, [(10, 4), (30, 4), (38, 12), (38, 44), (10, 44)], "bg"),
           ("poly", "text.muted", [(30, 4), (38, 12), (30, 12)], None)]
    if lines:
        out += [("rrect", ln, (15, 20, 33, 22, 0), pg), ("rrect", ln, (15, 26, 33, 28, 0), pg),
                ("rrect", ln, (15, 32, 27, 34, 0), pg)]
    return out


def _badge(sz):
    if sz == 16:
        return [("rrect", "surface", (0, 9, 7, 16, 3.5), None),
                ("poly", "text", [(2.25, 10.75), (5.25, 10.75), (5.25, 13.75)], "surface"),
                ("poly", "text", [(1.5, 13.75), (3.75, 11.5), (4.5, 12.25), (2.25, 14.5)], "surface")]
    return [("rrect", "surface", (2, 30, 18, 46, 8), None),
            ("stroke", "text", [(6.5, 41.5), (13, 35)], "surface"),
            ("stroke", "text", [(9, 35), (13, 35), (13, 39)], "surface")]


def _trash(sz, full):
    """1.6a R3: the can, its lid and handle in icon.tint.trash (text.muted
    and text before)."""
    tt = "icon.tint.trash"
    if sz == 16:
        out = [("poly", tt, [(4, 5.5), (12, 5.5), (11.25, 14.5), (4.75, 14.5)], "bg"),
               ("rrect", "bg.deep", (5.75, 7, 6.5, 13, 0), None), ("rrect", "bg.deep", (7.625, 7, 8.375, 13, 0), None),
               ("rrect", "bg.deep", (9.5, 7, 10.25, 13, 0), None),
               ("rrect", tt, (3, 3.5, 13, 5, 0.5), "bg")]
        if full:
            out += [("poly", "accent.light", [(3.5, 3.5), (6.5, 1), (8, 2.5), (6, 3.5)], "bg"),
                    ("poly", "warning", [(8, 3.5), (11, 1.25), (12.5, 2.75), (11.5, 3.5)], "bg")]
        else:
            out += [("rrect", tt, (6.5, 2, 9.5, 3.5, 0), "bg")]
        return out
    out = [("poly", tt, [(12, 15), (36, 15), (33.5, 44), (14.5, 44)], "bg"),
           ("rrect", "bg.deep", (18, 20, 20, 39, 0), None), ("rrect", "bg.deep", (23, 20, 25, 39, 0), None),
           ("rrect", "bg.deep", (28, 20, 30, 39, 0), None),
           ("rrect", tt, (9, 10, 39, 14, 1), "bg")]
    if full:
        out += [("poly", "accent.light", [(12, 10), (20, 3.5), (23.5, 7.5), (17.5, 10)], "bg"),
                ("poly", "warning", [(22, 10), (31, 4), (35, 8.5), (32, 10)], "bg")]
    else:
        out += [("rrect", tt, (19, 6.5, 29, 10, 0), "bg")]
    return out


def _storage(name, sz):
    """1.5 stage 14b (note (12)(a)): This PC, the disk, the memory and the CD
    drive, Madire's own designs (dp; the same rules as the icons above)."""
    if name == "thispc":            # a monitor on a stand
        if sz == 16:
            return [("rrect", "text", (1.5, 2.5, 14.5, 11.5, 1), "bg"),
                    ("rrect", "accent.pressed", (3, 4, 13, 10, 0), "text"),    # 1.6a R3: accent 2.74:1
                    ("poly", "text.muted", [(6.5, 11.5), (9.5, 11.5), (10, 13), (6, 13)], "bg"),
                    ("rrect", "text", (4, 13, 12, 14.5, 0.5), "bg")]
        return [("rrect", "text", (5, 8, 43, 34, 2), "bg"),
                ("rrect", "accent.pressed", (8, 11, 40, 31, 1), "text"),
                ("poly", "text.muted", [(20, 34), (28, 34), (30, 40), (18, 40)], "bg"),
                ("rrect", "text", (13, 40, 35, 43.5, 1.5), "bg")]
    if name == "disk":              # a drive with a slot and a light
        if sz == 16:
            return [("rrect", "text", (1, 4.5, 15, 11.5, 1), "bg"),
                    ("rrect", "bg.deep", (3, 7, 9, 8.5, 0), "text"),
                    ("rrect", "accent.pressed", (11, 6.5, 13.5, 9, 1.25), "text")]   # 1.6a R3
        return [("rrect", "text", (5, 15, 43, 35, 3), "bg"),
                ("rrect", "bg.deep", (10, 23.5, 28, 26.5, 1), "text"),
                ("rrect", "accent.pressed", (33, 22.5, 38, 27.5, 2.5), "text")]
    if name == "memory":            # a module with chips and contacts
        if sz == 16:
            return [("rrect", "accent", (1, 4, 15, 10.5, 0.5), "bg"),
                    ("rrect", "bg.deep", (3, 5.5, 6, 9, 0), "accent"),
                    ("rrect", "bg.deep", (6.5, 5.5, 9.5, 9, 0), "accent"),
                    ("rrect", "bg.deep", (10, 5.5, 13, 9, 0), "accent"),
                    ("rrect", "warning", (2, 10.5, 14, 12.5, 0), "bg")]
        out = [("rrect", "accent", (4, 14, 44, 30, 1.5), "bg")]
        out += [("rrect", "bg.deep", (x, 17, x + 8, 25, 0), "accent") for x in (8, 20, 32)]
        out += [("rrect", "warning", (x, 30, x + 2.5, 34, 0), "bg") for x in (7, 12, 17, 22, 27, 32, 37)]
        return out
    if sz == 16:                    # cd: a disc with its hole and a highlight
        return [("rrect", "text.muted", (1.5, 1.5, 14.5, 14.5, 6.5), "bg"),
                ("rrect", "bg.deep", (6, 6, 10, 10, 2), "text.muted"),
                ("poly", "text", [(3.5, 8), (4.5, 5), (7, 3.25), (7.375, 4.25), (5.5, 5.75), (4.75, 8)], None)]
    return [("rrect", "text.muted", (6, 6, 42, 42, 18), "bg"),
            ("rrect", "bg.deep", (18.5, 18.5, 29.5, 29.5, 5.5), "text.muted"),
            ("poly", "text", [(12, 24), (14, 16), (20, 11), (21, 13), (16, 17), (14.5, 24)], None)]


CICON_ORDER = ["folder", "home", "desktop", "documents", "downloads", "pictures", "music", "videos", "file",
               "textfile", "link", "badge", "trash", "trash_full",
               "thispc", "disk", "memory", "cd"]           # 1.5 stage 14b
S12_CICON_ORDER = CICON_ORDER[:14]  # the fileicons scene's colour icons (stages 12 and 13)


def _cicon(name, sz):
    if name in ("thispc", "disk", "memory", "cd"):
        return _storage(name, sz)
    if name == "folder":
        return _folder(sz)
    if name in ("home", "desktop", "documents", "downloads", "pictures", "music", "videos"):
        return _folder(sz, _folder_tint(name)) + _emblem(name, sz)
    if name == "file":
        return _file(sz, False)
    if name == "textfile":
        return _file(sz, True)
    if name == "link":
        return _file(sz, False) + _badge(sz)
    if name == "badge":
        return _badge(sz)
    return _trash(sz, name == "trash_full")


CICONS = {n: {16: _cicon(n, 16), 48: _cicon(n, 48)} for n in CICON_ORDER}
CICON_GRID = {16: 128, 48: 384}
CICON_SMALL_MAX = 40        # a box of at most 40 pixels uses the 16 dp design
_CICON_TOK = None


def _ceil_div(a, b):
    return -((-a) // b)


def cicon_shape_cov(kind, pts, r, G, P, bx, by, w, h):
    """{(x, y): coverage 0-256} of one filled shape ("rrect": two corner
    points and radius r; "poly": its points, even-odd) in the P x P box at
    (bx, by) on a grid of G units, for the pixels [bx, bx + w) x [by, by +
    h). 4 x 4 samples per pixel: sample (i, j) of pixel (px, py) at X = (8
    (px - bx) + 2 i + 1) G, Y = (8 (py - by) + 2 j + 1) G, a point u of the
    shape at u 8 P; 16 per sample inside (integers only). Row by row with
    each edge's last sample column (the same as cicon_shape_cov_direct)."""
    S = 8 * P
    sc = [(a * S, b * S) for a, b in pts]
    out = {}
    ys = [y for _, y in sc]
    xs = [x for x, _ in sc]
    # sample rows k (global, from the box's top): Y_k = (2 k + 1) G
    k0 = max(0, (min(ys) // G - 1) // 2)
    k1 = min(4 * h - 1, (max(ys) // G + 1) // 2 + 1)
    rows = {}
    for k in range(k0, k1 + 1):
        Y = (2 * k + 1) * G
        iv = []             # sample columns inside, as (first, last) global indexes
        if kind == "rrect":
            X0, Y0, X1, Y1 = sc[0][0], sc[0][1], sc[1][0], sc[1][1]
            R = r * S
            if not (Y0 <= Y < Y1):
                continue
            # columns with X0 <= X < X1: (2c + 1) G >= X0 and (2c + 1) G < X1
            c0 = max(0, _ceil_div(_ceil_div(X0, G) - 1, 2))
            c1 = (_ceil_div(X1, G) - 2) // 2
            for c in range(c0, min(c1, 4 * w - 1) + 1):
                X = (2 * c + 1) * G
                if R > 0:
                    cx = X0 + R if X < X0 + R else X1 - R if X >= X1 - R else None
                    cy = Y0 + R if Y < Y0 + R else Y1 - R if Y >= Y1 - R else None
                    if cx is not None and cy is not None and (X - cx) ** 2 + (Y - cy) ** 2 > R * R:
                        continue
                iv.append(c)
        else:
            ths = []
            n = len(sc)
            for j in range(n):
                (ax, ay), (bx_, by_) = sc[j], sc[(j + 1) % n]
                if (ay > Y) == (by_ > Y):
                    continue
                D, T = by_ - ay, (Y - ay) * (bx_ - ax)
                if D < 0:
                    D, T = -D, -T
                # the edge toggles sample columns c with (X_c - ax) D < T
                N = T + ax * D
                q = _ceil_div(N, G * D)
                ths.append((q - 2) // 2)        # columns 0 .. this
            for c in range(0, 4 * w):
                if sum(1 for t in ths if c <= t) % 2:
                    iv.append(c)
        if iv:
            rows[k] = iv
    for k, cols in rows.items():
        py = by + k // 4
        for c in cols:
            key = (bx + c // 4, py)
            out[key] = out.get(key, 0) + 16
    return out


def cicon_shape_cov_direct(kind, pts, r, G, P, bx, by, w, h):
    """The same by the definition, sample by sample (tests/desktop_ref.py's
    self-check of cicon_shape_cov)."""
    S = 8 * P
    sc = [(a * S, b * S) for a, b in pts]
    out = {}
    for py in range(h):
        for px_ in range(w):
            n = 0
            for j in range(4):
                Y = (8 * py + 2 * j + 1) * G
                for i in range(4):
                    X = (8 * px_ + 2 * i + 1) * G
                    if kind == "rrect":
                        X0, Y0, X1, Y1 = sc[0][0], sc[0][1], sc[1][0], sc[1][1]
                        R = r * S
                        ok = X0 <= X < X1 and Y0 <= Y < Y1
                        if ok and R > 0:
                            cx = X0 + R if X < X0 + R else X1 - R if X >= X1 - R else None
                            cy = Y0 + R if Y < Y0 + R else Y1 - R if Y >= Y1 - R else None
                            if cx is not None and cy is not None and (X - cx) ** 2 + (Y - cy) ** 2 > R * R:
                                ok = False
                    else:
                        ok = False
                        m = len(sc)
                        for e in range(m):
                            (ax, ay), (bx_, by_) = sc[e], sc[(e + 1) % m]
                            if (ay > Y) != (by_ > Y):
                                lhs, t = (X - ax) * (by_ - ay), (Y - ay) * (bx_ - ax)
                                if (lhs < t) if by_ > ay else (lhs > t):
                                    ok = not ok
                    n += ok
            if n:
                out[(bx + px_, by + py)] = 16 * n
    return out


_CICON_COV = {}


def cicon_cov(name, p):
    """Icon `name` at p pixels: each shape's colour and its coverage in its
    box, [(qx, qy, a)] from the box's corner (ui_cicon.h's rules; the same
    for every box, which starts on a whole pixel: computed once, 1.5 stage
    15b, for the desktop icons' nine draws each)."""
    key = (name, p)
    if key not in _CICON_COV:
        sz = 16 if p <= CICON_SMALL_MAX else 48
        G = CICON_GRID[sz]
        shapes = []
        for kind, colour, data, _ in CICONS[name][sz]:
            if kind == "stroke":
                rr = K.fx(8 * p, G)
                pts = [(K.fx(unit(a) * p, G), K.fx(unit(b) * p, G)) for a, b in data]
                segs = [(pts[0], pts[0])] if len(pts) == 1 else list(zip(pts, pts[1:]))
                cov = {}
                for a, b in segs:
                    MW.capsule(K, cov, a[0], a[1], b[0], b[1], rr, 4096, 4096)
            elif kind == "rrect":
                x0, y0, x1, y1, rad = data
                cov = cicon_shape_cov("rrect", [(unit(x0), unit(y0)), (unit(x1), unit(y1))], unit(rad), G, p, 0, 0, p,
                                      p)
            else:
                cov = cicon_shape_cov("poly", [(unit(a), unit(b)) for a, b in data], 0, G, p, 0, 0, p, p)
            shapes.append((colour, [(qx, qy, a) for (qx, qy), a in sorted(cov.items()) if 0 <= qx < p and 0 <= qy < p]))
        _CICON_COV[key] = shapes
    return _CICON_COV[key]


def cicon(scr, name, x, y, p, mono=None, on=None, dim=0, slate=False):
    """Colour icon `name` in the p x p box at (x, y) (ui_cicon.h's rules);
    1.5 stage 15b: with mono, every shape in that one colour
    (ui_cicon_draw_mono); 1.6a R3: with on and dim, each colour first mixed
    dim / 256 towards on (ui_cicon_draw_on_dim, a cut desktop icon); 1.6a
    S4b: slate, Dark's colours whatever the theme (an icon on a slate tile)."""
    global _CICON_TOK
    if _CICON_TOK is None:
        _CICON_TOK = (colours(), {t: v for t, v, _ in guide_tokens()})
    tok = _CICON_TOK[1 if slate and LIGHT else 0]        # 1.6a S4c: in Dark the accent in use, as ui_theme_on_slate
    for colour, cov in cicon_cov(name, p):
        c = tok[colour] if mono is None else mono
        if mono is None and on is not None and dim > 0:
            c = mix(c, on, dim)
        for qx, qy, a in cov:
            scr.blend(x + qx, y + qy, c, a)


# ---- Rectangles and the damage list (ui_rect.h) ----

def union(a, b):
    if a is None or a[2] <= 0 or a[3] <= 0:
        return b
    if b is None or b[2] <= 0 or b[3] <= 0:
        return a
    x0, y0 = min(a[0], b[0]), min(a[1], b[1])
    return (x0, y0, max(a[0] + a[2], b[0] + b[2]) - x0, max(a[1] + a[3], b[1] + b[3]) - y0)


def inside(a, b):
    return a[0] >= b[0] and a[1] >= b[1] and a[0] + a[2] <= b[0] + b[2] and a[1] + a[3] <= b[1] + b[3]


class Damage:
    MAX = 32

    def __init__(self, w, h):
        self.screen, self.rects = (0, 0, w, h), []

    def add(self, r):
        r = meet(r, self.screen)
        if r is None or any(inside(r, q) for q in self.rects):
            return
        if len(self.rects) < self.MAX:
            self.rects.append(r)
            return
        for q in self.rects:
            r = union(r, q)
        self.rects = [r]


# ---- Widgets (ui_widget.h) ----

def label(scr, r, f, s, c, align):
    h, w_ = fheight(f), text_w(f, s)
    x = r[0] if align == "left" else r[0] + (r[2] - w_) // 2 if align == "centre" else r[0] + r[2] - w_
    keep = scr.clip
    scr.clip = meet(keep, r)
    if scr.clip is not None:
        text(scr, f, x, r[1] + (r[3] - h) // 2, s, c)
    scr.clip = keep


NONE, UNSET = "none", "unset"
STATES = ("normal", "hover", "pressed")


def styles(tok):
    t = tok
    return {   # fill and foreground per state, bold, radius in dp, corners (Design Guide, sections 8 and 9)
        "close": ([NONE, t["danger"], t["danger.pressed"]], [t["text"]] * 3, False, 0, 0),
        "secondary": ([t["surface.active"], UNSET, UNSET], [t["text"], UNSET, UNSET], False, 4, 15),
        "primary": ([t["accent"], UNSET, UNSET], [t["text.on.accent"], UNSET, UNSET], True, 4, 15),
        "key": ([t["surface.active"], UNSET, t["accent"]], [t["text"], UNSET, t["text.on.accent"]], False, 4, 15),
        "equals": ([t["accent"], UNSET, t["accent"]], [t["text.on.accent"], UNSET, t["text.on.accent"]], False, 4, 15),
    }


def button(scr, tok, r, style, state, focused, s, lab=None, ic=None, icon_dp=0):
    fills, fgs, bold, radius_dp, corners = style
    k = STATES.index(state)
    if fills[k] == UNSET or fgs[k] == UNSET:
        return False
    R = radius_of(r, px(radius_dp, s))
    if fills[k] != NONE:
        fill_round(scr, r, R, corners, fills[k])
    if ic is not None:
        p = px(icon_dp, s)
        keep = scr.clip
        scr.clip = meet(keep, r)
        if scr.clip is not None:
            icon(scr, ic, r[0] + (r[2] - p) // 2, r[1] + (r[3] - p) // 2, p, fgs[k])
        scr.clip = keep
    elif lab is not None:
        label(scr, r, font(s, bold), lab, fgs[k], "centre")
    if focused:
        g = w = px(2, s)
        frame_round(scr, inflate(r, g + w), R + g + w, w, corners, tok["accent"])
    return True


# ---- The scenes (tests/desktopdump.c) ----

class Flow:
    def __init__(self, w, margin, gap):
        self.w, self.m, self.gap = w, margin, gap
        self.x = self.y = margin
        self.row_h = 0

    def brk(self):
        if self.x != self.m:
            self.x, self.y, self.row_h = self.m, self.y + self.row_h + self.gap, 0

    def place(self, w, h):
        if self.x != self.m and self.x + w > self.w - self.m:
            self.brk()
        r = (self.x, self.y, w, h)
        self.x += w + self.gap
        self.row_h = max(self.row_h, h)
        return r

    def bottom(self):
        return self.y + self.row_h


def scene_prims(scr, tok, s):
    W, H = scr.w, scr.h
    d = lambda n: px(n, s)  # noqa: E731
    fill(scr, (-d(8), d(8), d(40), d(24)), tok["surface"])
    fill(scr, (W - d(24), d(8), d(48), d(24)), tok["surface.window"])
    fill(scr, (d(48), -d(10), d(32), d(24)), tok["surface.active"])
    f = Flow(W, d(16), d(8))
    f.y = d(40)
    for rad in (0, 2, 4, 6, 12, 40):
        fill_round(scr, f.place(d(64), d(40)), d(rad), 15, tok["surface.window"])
    for corners in (TL, TR, BL, BR, TL | BR, 0):
        fill_round(scr, f.place(d(64), d(40)), d(12), corners, tok["surface"])
    fill_round(scr, f.place(d(33) + 1, d(21) + 1), d(8), 15, tok["surface.active"])
    fill_round(scr, f.place(d(7), d(40)), d(6), 15, tok["surface.active"])
    f.brk()
    edges = ("border.window", "border.panel", "border")
    for i, (rad, wd) in enumerate(((0, 1), (6, 1), (6, 2), (12, 3), (40, 2), (2, 4), (6, 30))):
        frame_round(scr, f.place(d(64), d(40)), d(rad), d(wd), 15, tok[edges[i % 3]])
    frame_round(scr, f.place(d(64), d(40)), d(12), d(2), TR | BL, tok["border.inactive"])
    f.brk()
    line = b"Madire 1.3 \xfa Ag{}|_@ 0189 \x10"
    ph = d(8) + sum(2 * (FONT_PX[k] + d(4)) for k in SCALES)
    panel = f.place(W - 2 * d(16), ph)
    fill(scr, panel, tok["surface.window"])
    ty = panel[1] + d(4)
    for k in SCALES:
        for bold in (False, True):
            text(scr, font(k, bold), panel[0] + d(8), ty, line, tok["text" if bold else "text.muted"])
            ty += FONT_PX[k] + d(4)
    f.brk()
    k = f.place(d(120), d(30))
    fill(scr, k, tok["surface"])
    scr.set_clip(k)
    fill_round(scr, (k[0] - d(20), k[1] - d(10), d(100), d(50)), d(12), 15, tok["surface.active"])
    text(scr, font(4, False), k[0] + d(60), k[1] + d(4), b"clipped text here", tok["text"])
    scr.set_clip((0, 0, W, H))
    f.brk()
    ya = f.place(d(100), d(52))[1]
    a = Damage(W, H)
    for r in ((d(16), ya, d(40), d(20)), (d(26), ya + d(5), d(10), d(5)), (d(76), ya, d(30), d(30)),
              (-d(10), ya + d(40), d(30), d(10)), (W - d(20), ya, d(60), d(10)), (0, 0, 0, 5)):
        a.add(r)
    for r in a.rects:
        frame_round(scr, r, 0, 1, 0, tok["border.panel"])
    f.brk()
    yb = f.place(d(210), d(20))[1]
    b = Damage(W, H)
    for i in range(33):
        b.add((d(16) + i * d(6), yb + (i % 3) * d(6), d(4), d(4)))
    for r in b.rects:
        frame_round(scr, r, 0, 1, 0, tok["border.window"])
    return "bottom %d, damage lists %d and %d rectangles, the full list's (%d, %d) %dx%d" % (
        f.bottom(), len(a.rects), len(b.rects), *b.rects[0])


ICON_PAIRS = [("text", "surface.window"), ("text", "surface"), ("text", "surface.active"), ("text", "danger"),
              ("text", "danger.pressed"), ("text.on.accent", "accent"), ("accent", "surface.bar"),
              ("accent", "surface.active"), ("accent", "surface")]


def scene_icons(scr, tok, s):
    W = scr.w
    f = Flow(W, 8, 4)
    k = 0
    for sc, size in ((4, 16), (4, 24), (5, 16), (5, 24), (6, 16), (6, 24), (8, 16), (8, 24), (s, 32), (s, 48)):
        p = px(size, sc)
        for name in ICON_ORDER:
            cell = f.place(p + 4, p + 4)
            fg, bg = ICON_PAIRS[k % 9]
            fill(scr, cell, tok[bg])
            icon(scr, name, cell[0] + 2, cell[1] + 2, p, tok[fg])
            k += 1
        f.brk()
    p = px(24, s)
    y = f.place(p + 4, p + 4)[1]
    fill(scr, (-(p // 2) - 2, y, p + 4, p + 4), tok["surface.window"])
    icon(scr, "about", -(p // 2), y + 2, p, tok["text"])
    fill(scr, (W - p // 2 - 2, y, p + 4, p + 4), tok["surface.window"])
    icon(scr, "restart", W - p // 2, y + 2, p, tok["text"])
    cell = (W // 2, y, p + 4, p + 4)
    fill(scr, cell, tok["surface"])
    scr.set_clip((cell[0], cell[1], cell[2] // 2, cell[3]))
    icon(scr, "M", cell[0] + 2, cell[1] + 2, p, tok["accent"])
    scr.set_clip((0, 0, W, scr.h))
    return "%d icons, bottom %d" % (k, f.bottom())


LABEL_PAIRS = [("text", "surface.window"), ("text.muted", "surface.window"), ("text", "surface"),
               ("text", "surface.bar"), ("text", "surface.active"), ("text.on.accent", "accent")]
BUTTONS = [   # style, w and h in dp, label, icon, icon dp, state, focused (tests/desktopdump.c)
    ("close", 32, 32, None, "close", 16, "normal", False),
    ("close", 32, 32, None, "close", 16, "hover", False),
    ("close", 32, 32, None, "close", 16, "pressed", False),
    ("secondary", 96, 32, b"Cancel", None, 0, "normal", False),
    ("secondary", 96, 32, b"Cancel", None, 0, "normal", True),
    ("primary", 96, 32, b"Restart", None, 0, "normal", False),
    ("primary", 96, 32, b"Restart", None, 0, "normal", True),
    ("key", 52, 40, b"7", None, 0, "normal", False),
    ("key", 52, 40, b"7", None, 0, "pressed", False),
    ("key", 52, 40, b"7", None, 0, "normal", True),
    ("key", 52, 40, None, "times", 16, "normal", False),
    ("key", 52, 40, None, "times", 16, "pressed", False),
    ("key", 52, 40, None, "backspace", 16, "normal", False),
    ("key", 52, 40, None, "backspace", 16, "pressed", True),
    ("equals", 52, 40, b"=", None, 0, "normal", False),
    ("equals", 52, 40, b"=", None, 0, "pressed", False),
]


# 1.6a R2: the text sampler (desktopdump.c's scene_textsampler; part
# static's S8, S9 and S11): every face of the module at the screen's scale,
# the bitmap font of the scale standing in for a face missing.
SAMPLER_FACES = ((11, 600), (12, 400), (12, 500), (13, 400), (13, 500), (13, 600), (44, 300))
SAMPLER_TEXT = b"Madire OS: Files, Trash, This PC - AV To Wa Ty 0123456789 (5 items)"


def scene_textsampler(scr, tok, s):
    d = lambda n: px(n, s)  # noqa: E731
    fill(scr, (0, 0, scr.w, scr.h), tok["surface.window"])
    y, faces = d(8), 0
    for size, weight in SAMPLER_FACES:
        f = uifont_face(size, weight, s)
        if f is None:
            f = _bitmap_font(s, weight >= 600)
        else:
            faces += 1
        t = b"12:34 05:06" if size == 44 else SAMPLER_TEXT     # the clock's face: its glyphs only
        text(scr, f, d(16), y, t, tok["text"])
        y += fheight(f) + d(2)
        text(scr, f, d(16), y, t, tok["text.muted"])
        y += fheight(f) + d(2)
        text(scr, f, d(16), y, b"0123456789" if size == 44 else fit(f, t, d(200), 96), tok["text"])
        y += fheight(f) + d(6)
    return "sampler: %d interface faces, bottom %d" % (faces, y)


def scene_widgets(scr, tok, s):
    W = scr.w
    d = lambda n: px(n, s)  # noqa: E731
    f = Flow(W, d(16), d(8))
    for i in range(8):
        r = f.place(d(160), d(32) if i < 7 else d(8))
        fg, bg = LABEL_PAIRS[i % 6]
        fill(scr, r, tok[bg])
        s_ = b"A label longer than its box" if i == 6 else b"Low" if i == 7 else b"Label"
        label(scr, r, font(s, i % 2 == 1), s_, tok[fg], ("left", "centre", "right")[i // 2] if i < 6 else "centre")
    f.brk()
    st, drawn = styles(tok), 0
    for sc in (s, 5):
        pad = px(6, sc)
        for style, w, h, lab, ic, idp, state, focused in BUTTONS:
            bw, bh = px(w, sc), px(h, sc)
            cell = f.place(bw + 2 * pad, bh + 2 * pad)
            fill(scr, cell, tok["surface.window"])
            drawn += button(scr, tok, (cell[0] + pad, cell[1] + pad, bw, bh), st[style], state, focused, sc,
                            lab, ic, idp)
        f.brk()
    return "%d buttons drawn, bottom %d" % (drawn, f.bottom())


# ---- The desktop (1.3 stage 3b; kernel/display/desktop_core.h's rules) ----

FIXED_CLOCK = b"09:41"                      # the taskbar scene's time (tests/desktopdump.c)
# 1.6a R4-2c: the taskbar's date on every test boot (qemu-tests.sh's
# QEMU_TEST_RTC starts the clock at 2026-12-01) and in tests/desktopdump.c.
TEST_DATE = b"1 Dec"

# ---- 1.6a R4-2c: the floating taskbar (kernel/display/dock_core.h's rules,
# written here again; desktop_core.h's DESKTOP_DOCK_LEAD, desktop_layout_slots) ----

DOCK_BAR_H, DOCK_BAR_BOTTOM, DOCK_RADIUS = 58, 14, 16
DOCK_PAD_L, DOCK_PAD_R, DOCK_GAP, DOCK_CLOCK_GAP = 8, 12, 8, 12
DOCK_M_DP, DOCK_TILE_DP, DOCK_SEP_W_DP, DOCK_SEP_H_DP = 44, 34, 1, 26
DOCK_ITEMS_MAX, DOCK_LEAD = 24, 2
DOCK_STEPS = {"Small": 320, "Medium": 384, "Large": 461}
DESKTOP_M_RADIUS = 12
SHADOW_TASKBAR = (10, 28, 102)          # ui_fx.h's taskbar style: dy, blur (dp), alpha


def work_h(h, s):
    """dock_work_h: the work area's height (the windows' bottom, the
    kernel's bar_y): the screen's less the bar and its gap (696 at 768)."""
    return h - px(DOCK_BAR_BOTTOM, s) - px(DOCK_BAR_H, s)


def _tdiv(a, b):
    """C's integer division (toward zero)."""
    q = abs(a) // abs(b)
    return q if (a >= 0) == (b > 0) else -q


class Dock:
    """dock_core.c with `instant` (every test boot): kinds is a list of
    "M", "tile" and "sep"; set_hot(i) makes item i the hot tile (anything
    not a tile: none), its sizes at their targets at once; lay() fills
    item (the drawn rectangles), bar, clock and bounds."""

    def __init__(self, w, h, s, kinds, clock_w, step=DOCK_STEPS["Medium"]):
        self.w, self.s, self.step = w, s, step
        self.kinds = list(kinds[:DOCK_ITEMS_MAX])
        self.n = len(self.kinds)
        self.clock_w = max(clock_w, 0)
        self.bar_h = px(DOCK_BAR_H, s)
        self.bar_y = h - px(DOCK_BAR_BOTTOM, s) - self.bar_h
        gap = px(DOCK_GAP, s)
        # 1.6a R4-3: "apps", the App grid button, a tile's size, never magnified
        self.rest = [px(DOCK_M_DP if k == "M" else DOCK_TILE_DP if k in ("tile", "apps") else DOCK_SEP_W_DP, s)
                     for k in self.kinds]
        total = px(DOCK_PAD_L, s) + px(DOCK_CLOCK_GAP, s) + self.clock_w + px(DOCK_PAD_R, s)
        total += sum(self.rest) + gap * max(self.n - 1, 0)
        self.rest_x0 = _tdiv(w - total, 2)
        x, self.cx2 = self.rest_x0 + px(DOCK_PAD_L, s), []
        for r in self.rest:
            self.cx2.append(2 * x + r)
            x += r + gap
        self.peak = [self.target(i, i) for i in range(self.n)]
        self.hot = self.anchor = -1
        self.cur = list(self.rest)
        self.lay()

    def is_tile(self, i):
        return 0 <= i < self.n and self.kinds[i] == "tile"

    def rest_h(self, i):
        return px(DOCK_SEP_H_DP, self.s) if self.kinds[i] == "sep" else self.rest[i]

    def target(self, i, hot):
        """dock_target: item i's size with tile hot hot."""
        if not self.is_tile(i) or not self.is_tile(hot):
            return self.rest[i]
        ti = sum(1 for j in range(i) if self.kinds[j] == "tile")
        th = sum(1 for j in range(hot) if self.kinds[j] == "tile")
        extra = max(0, (self.step - 256) * self.rest[i])
        add = {0: (extra + 128) // 256, 1: (extra * 128 + 32768) // 65536,
               2: (extra * 51 + 32768) // 65536}.get(abs(ti - th), 0)
        return self.rest[i] + add

    def set_hot(self, hot):
        """dock_set_hot (instant): True if a size changed."""
        hot = hot if self.is_tile(hot) else -1
        if hot == self.hot:
            return False
        self.hot = hot
        was, self.cur = self.cur, [self.target(i, hot) for i in range(self.n)]
        self.anchor = hot               # instant: at rest with none hot, the rest layout
        self.lay()
        return was != self.cur

    def lay(self):
        s, gap, n = self.s, px(DOCK_GAP, self.s), self.n
        a, xs = self.anchor if self.is_tile(self.anchor) else -1, [0] * n
        if a < 0:
            x = self.rest_x0 + px(DOCK_PAD_L, s)
            for i in range(n):
                xs[i] = x
                x += self.cur[i] + gap
        else:
            xs[a] = _tdiv(self.cx2[a] - self.cur[a], 2)
            for j in range(a - 1, -1, -1):
                xs[j] = xs[j + 1] - gap - self.cur[j]
            for j in range(a + 1, n):
                xs[j] = xs[j - 1] + self.cur[j - 1] + gap
        self.item = []
        for i in range(n):
            rh = self.rest_h(i)
            bottom = self.bar_y + _tdiv(self.bar_h - rh, 2) + rh
            hh = rh if self.kinds[i] == "sep" else self.cur[i]
            self.item.append((xs[i], bottom - hh, self.cur[i], hh))
        x0 = xs[0] - px(DOCK_PAD_L, s) if n else self.rest_x0
        last = xs[-1] + self.cur[-1] if n else x0 + px(DOCK_PAD_L, s)
        cx = last + px(DOCK_CLOCK_GAP, s)
        self.clock = (cx, self.bar_y, self.clock_w, self.bar_h)
        self.bar = (x0, self.bar_y, cx + self.clock_w + px(DOCK_PAD_R, s) - x0, self.bar_h)
        b = self.bar
        for r in self.item:
            if r[2] > 0 and r[3] > 0:
                b = union(b, r)
        self.bounds = b

    def hit(self, x, y):
        """dock_hit: the item whose drawn rectangle holds (x, y), or -1."""
        return next((i for i, r in enumerate(self.item) if WM.inside(r, x, y) and r[2] > 0 and r[3] > 0), -1)

    def hot_at(self, x, y):
        """dock_hot_at: the tile under (x, y) by the drawn rectangles; in a
        gap between tiles over the bar, the nearest drawn centre (the left
        one on a tie); -1 elsewhere."""
        tiles = [i for i in range(self.n) if self.kinds[i] == "tile"]
        for i in tiles:
            if WM.inside(self.item[i], x, y):
                return i
        if not WM.inside(self.bar, x, y) or not tiles:
            return -1
        first, last = self.item[tiles[0]], self.item[tiles[-1]]
        if x < first[0] or x >= last[0] + last[2]:
            return -1
        return min(tiles, key=lambda i: (abs(2 * x + 1 - (2 * self.item[i][0] + self.item[i][2])), i))


def dock_fit(w, s, clock_w, n):
    """desktop_layout_slots: how many of n tiles the bar holds (the bar at
    rest without tiles, the most Large magnify adds and a rounding pixel
    each side, left inside the screen less 14 dp each side)."""
    n = max(0, min(n, DOCK_ITEMS_MAX - DOCK_LEAD - 1))     # 1.6a R4-3: less the App grid button
    tile, gap = px(DOCK_TILE_DP, s), px(DOCK_GAP, s)
    base = (px(DOCK_PAD_L, s) + px(DOCK_M_DP, s) + gap + px(DOCK_SEP_W_DP, s) + gap + tile +
            px(DOCK_CLOCK_GAP, s) + clock_w + px(DOCK_PAD_R, s))
    extra = (DOCK_STEPS["Large"] - 256) * tile
    grow = (extra + 128) // 256 + 2 * ((extra * 128 + 32768) // 65536) + 2 * ((extra * 51 + 32768) // 65536) + 2
    room = w - 2 * px(DOCK_BAR_BOTTOM, s) - base - grow
    return min(n, room // (gap + tile) if room > 0 else 0)


def clock_width(time_f, date_f):
    """desktop_layout_clock2: the clock box's width: the wider of four of
    the widest digit and a colon (the time) and two of the widest digit, a
    space and the widest month (the date)."""
    dig = lambda f: max(text_w(f, bytes([d])) for d in b"0123456789")     # noqa: E731
    tw = 4 * dig(time_f) + text_w(time_f, b":")
    months = (b"Jan", b"Feb", b"Mar", b"Apr", b"May", b"Jun", b"Jul", b"Aug", b"Sep", b"Oct", b"Nov", b"Dec")
    dw = 2 * dig(date_f) + text_w(date_f, b" ") + max(text_w(date_f, m) for m in months)
    return max(tw, dw)


_small = {}


def small_face(s):
    """font_small, built once per step and module (it parses the module)."""
    key = (s, id(UIFONT.get("module")))
    if key not in _small:
        _small.clear()
        _small[key] = font_small(s)
    return _small[key]


def layout(w, h, slots=2, hot=-1):
    """The taskbar's places (desktop_layout, then desk_begin's
    desktop_layout_clock2 with the bold and small faces; 1.6a R4-2c,
    CHANGED from the 40 dp bar along the bottom): the band the floating bar
    lies in ("bar": the work area ends at its top), the dock with the M,
    the separator and `slots` tiles (as many as fit), tile `hot` (a slot,
    -1: none) magnified; the M's cell and edge, the clock's box (two lines,
    the time over the date). Kept per font module (nothing changes it)."""
    key = (w, h, slots, hot, UIFONT["step"], id(UIFONT.get("module")))
    if key not in _layouts:
        if len(_layouts) > 256:
            _layouts.clear()
        _layouts[key] = _layout(w, h, slots, hot)
    return _layouts[key]


_layouts = {}


def _layout(w, h, slots, hot):
    s = scale_of(w, h)
    f, df = font(s, True), small_face(s)
    cw = clock_width(f, df)
    n = dock_fit(w, s, cw, slots)
    d = Dock(w, h, s, ["M", "sep"] + ["tile"] * n + ["apps"], cw)     # 1.6a R4-3: the App grid button
    d.set_hot(DOCK_LEAD + hot if 0 <= hot < n else -1)
    return dock_places(w, h, s, f, df, d)


def dock_places(w, h, s, f, df, d):
    """The layout's places from the dock d as laid out (desktop_layout_sync)."""
    cell, mp = d.item[0], px(24, s)
    ch = fheight(f) + fheight(df)
    return {
        "s": s, "font": f, "date_font": df, "splash": MW.splash_layout(w, h), "dock": d,
        "bar": (0, d.bar_y, w, h - d.bar_y), "m_edge": cell, "m_cell": cell,
        "m": (cell[0] + _tdiv(cell[2] - mp, 2), cell[1] + _tdiv(cell[3] - mp, 2), mp),
        "clock": (d.clock[0], d.bar_y + _tdiv(d.bar_h - ch, 2), d.clock_w, ch),
        # 1.6a R4-3: the App grid button (the last item)
        "apps": d.item[-1] if d.n and d.kinds[-1] == "apps" else (0, 0, 0, 0),
    }


def paint_k(scr, cov, colour_at):
    """Coverage painted with a colour in 24.8 (the logo's gradient)."""
    for (x, y), a in cov.items():
        if a > 0:
            o = (y * scr.w + x) * 3
            v = K.mix(K.rgb(scr.pix[o:o + 3]), colour_at(x), a)
            scr.pix[o:o + 3] = bytes(K.byte(t) for t in v)


_glows, _glow_frosts = {}, {}           # 1.6a R4-3: the Glow and its frosted copy by screen size


def scene_background(scr, tok, s):
    """1.6a R1 (decisions Q1, Q5): the Glow wallpaper with the logo faint
    (26/256) at 60 % of the height, its centre at 0.58 W (make-wallpaper.py's
    desktop_wallpaper; until R1 the 1.2 wallpaper with the splash's M)."""
    W, H = scr.w, scr.h
    if BACKGROUND:                      # 1.6a S4c: one plain colour, no logo
        c = solid_rgb(LIGHT, BACKGROUND)
        scr.pix = bytearray(bytes((c >> 16, c >> 8 & 255, c & 255)) * (W * H))
        return "the background %s" % BACKGROUND_NAMES[BACKGROUND]
    if (W, H) not in _glows:          # 1.6a R4-3: kept for the next scene of the same run (--many)
        _glows[(W, H)] = bytes((MW.desktop_wallpaper_light if LIGHT else MW.desktop_wallpaper)(W, H))
    scr.pix = bytearray(_glows[(W, H)])
    lox, loy, ls = MW.glow_logo_place(W, H)
    return "the Glow with the faint logo (origin %d, %d in 1/256 px, %d per unit)" % (lox, loy, ls)


# ---- 1.6a R1: the graphics foundations (kernel/display/ui_fx.h's rules) ----

_sp = importlib.util.spec_from_file_location("make_shadow", os.path.join(ROOT, "scripts", "make-shadow.py"))
MS = importlib.util.module_from_spec(_sp)
_sp.loader.exec_module(MS)
SHADOW_PROFILE = MS.table()
BAR_ALPHA, M_EDGE_RGB, M_EDGE_ALPHA = 225, 0xFFFFFF, 102         # desktop_core.h
SHADOW_WINDOW = (16, 40, 102)                                    # ui_fx.h's window style: dy, blur (dp), alpha


def mix(below, top, a):
    """ui_mix: 0xRRGGBB top over below by a (0-256)."""
    if a <= 0:
        return below
    if a >= 256:
        return top
    out = 0
    for sh in (16, 8, 0):
        v, t = (below >> sh & 0xFF) << 8, (top >> sh & 0xFF) << 8
        out = out << 8 | K.byte(v + K.mul(t - v, a))
    return out


def get(scr, x, y):
    o = (y * scr.w + x) * 3
    return scr.pix[o] << 16 | scr.pix[o + 1] << 8 | scr.pix[o + 2]


def in_clip(scr, x, y):
    k = scr.clip
    return k is not None and k[0] <= x < k[0] + k[2] and k[1] <= y < k[1] + k[3]


def fill_alpha(scr, r, c, a):
    k = meet(scr.clip, r)
    if k is None or a <= 0:
        return
    for y in range(k[1], k[1] + k[3]):
        for x in range(k[0], k[0] + k[2]):
            scr.put(x, y, mix(get(scr, x, y), c, a))


_masks = {}


def corner_cov(R, i, j):
    """The smooth corner's coverage of pixel (i, j) of radius R: its 16 x 16
    sample points inside the quarter circle."""
    m = _masks.get(R)
    if m is None:
        rr = (32 * R) ** 2
        m = [[sum(1 for l_ in range(16) for k_ in range(16)
                  if (32 * R - 2 * (16 * i_ + k_) - 1) ** 2 + (32 * R - 2 * (16 * j_ + l_) - 1) ** 2 <= rr)
              for i_ in range(R)] for j_ in range(R)]
        _masks[R] = m
    return m[j][i]


def shape_cov(r, R, x, y):
    """The smooth rounded rectangle (r, R clamped)'s coverage of (x, y)."""
    if r[2] <= 0 or r[3] <= 0 or not (r[0] <= x < r[0] + r[2] and r[1] <= y < r[1] + r[3]):
        return 0
    i, j = min(x - r[0], r[0] + r[2] - 1 - x), min(y - r[1], r[1] + r[3] - 1 - y)
    return corner_cov(R, i, j) if i < R and j < R else 256


def inner_cols(r, R, y):
    """1.6a R4-3c: the run [x0, x1) of row y where shape_cov(r, R) is 256
    (R clamped as shape_cov's callers clamp it): the whole row outside the
    corners' rows, else between the corners; (0, 0) when the row misses r."""
    if r[2] <= 0 or r[3] <= 0 or not r[1] <= y < r[1] + r[3]:
        return 0, 0
    if min(y - r[1], r[1] + r[3] - 1 - y) >= R:
        return r[0], r[0] + r[2]
    return r[0] + R, r[0] + r[2] - R


_mix_tabs = {}


def mix_tables(rgb, a):
    """1.6a R4-3c: mix(below, rgb, a) one channel at a time (mix works on
    each channel alone): three 256-byte tables (red, green, blue) for
    bytes.translate, each entry mix's own result for that channel."""
    t = _mix_tabs.get((rgb, a))
    if t is None:
        t = tuple(bytes((mix(b << sh, rgb & (0xFF << sh), a) >> sh) & 0xFF for b in range(256))
                  for sh in (16, 8, 0))
        _mix_tabs[(rgb, a)] = t
    return t


def mix_run(src, tabs):
    """1.6a R4-3c: src's pixels (bytes, 3 a pixel) each through mix_tables'
    tables."""
    out = bytearray(src)
    for c in range(3):
        out[c::3] = src[c::3].translate(tabs[c])
    return out


def fill_round_aa(scr, r, radius, c, a):
    """ui_fill_round_aa: the smooth rounded rectangle, each pixel mixed by
    its coverage times a (1.6a R3's model of it: the desktop's plate)."""
    k = meet(scr.clip, r)
    if k is None or a <= 0:
        return
    R = radius_of(r, radius)
    for y in range(k[1], k[1] + k[3]):
        for x in range(k[0], k[0] + k[2]):
            cov = shape_cov(r, R, x, y)
            if a != 256:
                cov = K.mul(cov, a)
            if cov > 0:
                scr.put(x, y, mix(get(scr, x, y), c, cov))


def frame_round_aa(scr, r, radius, width, c, a):
    k = meet(scr.clip, r)
    if k is None or a <= 0 or width <= 0:
        return
    R = radius_of(r, radius)
    inner = inflate(r, -width)
    Ri = radius_of(inner, R - width)
    for y in range(k[1], k[1] + k[3]):
        # 1.6a R4-3c (the owner's decision A on the R4 report; the same pixels): where the inner shape
        # covers a pixel fully its coverage here is at most 0 and nothing is drawn, so those columns
        # are skipped (inner_cols: the row's run of them, or none).
        sx0, sx1 = inner_cols(inner, Ri, y)
        for x in range(k[0], k[0] + k[2]):
            if sx0 <= x < sx1:
                continue
            cov = shape_cov(r, R, x, y) - shape_cov(inner, Ri, x, y)
            if a != 256:
                cov = K.mul(cov, a)
            if cov > 0:
                scr.put(x, y, mix(get(scr, x, y), c, cov))


def shadow_cdf(d, blur):
    q = (32 << 16) + (d * 8192) // blur
    if q <= 0:
        return 0
    if q >= 64 << 16:
        return SHADOW_PROFILE[64]
    i, f = q >> 16, q & 0xFFFF
    return SHADOW_PROFILE[i] + ((SHADOW_PROFILE[i + 1] - SHADOW_PROFILE[i]) * f >> 16)


def corner_at(r, R, x, y):
    """(i, j) of (x, y) in one of r's corner squares (radius R), or None."""
    if not (r[0] <= x < r[0] + r[2] and r[1] <= y < r[1] + r[3]):
        return None
    lft, top, rgt, bot = x - r[0], y - r[1], r[0] + r[2] - 1 - x, r[1] + r[3] - 1 - y
    if (lft < R or rgt < R) and (top < R or bot < R):
        return (lft if lft < R else rgt), (top if top < R else bot)
    return None


def shadow(scr, r, radius, style, s):
    """ui_shadow: r's soft shadow, its corners (radius) left to it."""
    dy, blur, alpha = px(style[0], s), px(style[1], s), style[2]
    if blur <= 0 or r[2] <= 0 or r[3] <= 0:
        return
    ext = inflate((r[0], r[1] + dy, r[2], r[3]), blur)
    k = meet(scr.clip, ext)
    if k is None:
        return
    R = radius_of(r, radius)
    x0, x1, y0, y1 = r[0] << 8, (r[0] + r[2]) << 8, (r[1] + dy) << 8, (r[1] + dy + r[3]) << 8
    pxs = {x: shadow_cdf(x1 - ((x << 8) + 128), blur) - shadow_cdf(x0 - ((x << 8) + 128), blur)
           for x in range(k[0], k[0] + k[2])}
    for y in range(k[1], k[1] + k[3]):
        yc = (y << 8) + 128
        py = shadow_cdf(y1 - yc, blur) - shadow_cdf(y0 - yc, blur)
        if py <= 0:
            continue
        for x in range(k[0], k[0] + k[2]):
            if r[0] <= x < r[0] + r[2] and r[1] <= y < r[1] + r[3] and corner_at(r, R, x, y) is None:
                continue
            a = (alpha * pxs[x] * py + (1 << 31)) >> 32
            if a > 0:
                scr.put(x, y, mix(get(scr, x, y), 0, a))


def window_fx(scr, tok, s, r, active, paint_square):
    """ui_window_draw_fx (a window with the v0.3 frame, About in R1): its
    shadow, then the window painted square (paint_square(scr)), its
    corners composed smooth at 14 dp with the frame's colour on the arc."""
    R, E = radius_of(r, px(14, s)), px(1, s)
    border = tok["border.window" if active else "border.inactive"]
    shadow(scr, r, R, SHADOW_WINDOW, s)
    k = meet(scr.clip, r)
    saved = {}
    if k is not None:
        for y in range(k[1], k[1] + k[3]):
            for x in range(k[0], k[0] + k[2]):
                if corner_at(r, R, x, y) is not None:
                    saved[(x, y)] = get(scr, x, y)
    paint_square(scr)
    inner = inflate(r, -E)
    Ri = radius_of(inner, R - E)
    for (x, y), below in saved.items():
        i, j = corner_at(r, R, x, y)
        outer = corner_cov(R, i, j)
        v = mix(below, get(scr, x, y), outer)
        if E > 0:
            v = mix(v, border, outer - shape_cov(inner, Ri, x, y))
        scr.put(x, y, v)


# 1.6a R1b (the owner's decision Q5, 18 Dec 2026): the two rules that cost
# most per scene since R1, shadow (the About window's) and fill_alpha (the
# translucent taskbar), are kept on disk beside the Glow (MADIRE_REF_CACHE),
# each result under the SHA-256 of everything that decides it: this file's,
# make-wallpaper.py's and make-shadow.py's bytes, the rule's name and
# arguments, the region it may touch (the clip met with its rectangle, or
# its shadow's extent) and that region's pixels before it runs. Each rule
# reads and writes only inside that region, so the same key can only stand
# for the same result; the rule's code is not changed, only not run again
# for inputs it has already seen. A stored file holds the region's pixels
# after the rule and their own SHA-256 (damaged or of the wrong length:
# computed again), written under a temporary name and renamed. Regions under
# REF_MEMO_MIN pixels are always computed. MADIRE_REF_NOMEMO=1 turns the
# memo off (part static's check renders scenes both ways and compares them).
REF_MEMO_MIN = 4096
_REF_MEMO = None if os.environ.get("MADIRE_REF_NOMEMO") else os.environ.get("MADIRE_REF_CACHE")
_ref_memo_src = []
_ref_memo_n = {"hits": 0, "stored": 0}
if os.environ.get("MADIRE_REF_MEMO_REPORT"):     # part static's check: was each result a stored one?
    import atexit
    atexit.register(lambda: print("REF MEMO hits=%d stored=%d" % (_ref_memo_n["hits"], _ref_memo_n["stored"])))


def _ref_memo_source():
    if not _ref_memo_src:
        import hashlib
        h = hashlib.sha256()
        for path in (os.path.abspath(__file__), _spec.origin, _sp.origin):
            with open(path, "rb") as f:
                h.update(f.read())
        _ref_memo_src.append(h.hexdigest())
    return _ref_memo_src[0]


def _ref_memoised(name, region_of, rule):
    def run(scr, *args):
        k = region_of(scr, *args) if _REF_MEMO else None
        if k is None or k[2] * k[3] < REF_MEMO_MIN:
            return rule(scr, *args)
        import hashlib
        x, y, w, h = k

        def region():
            return b"".join(bytes(scr.pix[((y + j) * scr.w + x) * 3:((y + j) * scr.w + x + w) * 3])
                            for j in range(h))

        key = hashlib.sha256(("%s %s %r %r " % (name, _ref_memo_source(), args, k)).encode() +
                             region()).hexdigest()
        path = os.path.join(_REF_MEMO, "memo-%s-%s.rgb" % (name, key))
        n = w * h * 3
        try:
            with open(path, "rb") as f:
                data = f.read()
            if len(data) == n + 32 and hashlib.sha256(data[:n]).digest() == data[n:]:
                for j in range(h):
                    o = ((y + j) * scr.w + x) * 3
                    scr.pix[o:o + w * 3] = data[j * w * 3:(j + 1) * w * 3]
                _ref_memo_n["hits"] += 1
                return None
        except OSError:
            pass
        out = rule(scr, *args)
        after = region()
        try:
            os.makedirs(_REF_MEMO, exist_ok=True)
            tmp = "%s.%d.tmp" % (path, os.getpid())
            with open(tmp, "wb") as f:
                f.write(after + hashlib.sha256(after).digest())
            os.replace(tmp, path)
            _ref_memo_n["stored"] += 1
        except OSError:
            pass
        return out
    return run


def _shadow_region(scr, r, radius, style, s):
    dy, blur = px(style[0], s), px(style[1], s)
    if blur <= 0 or r[2] <= 0 or r[3] <= 0:
        return None
    return meet(scr.clip, inflate((r[0], r[1] + dy, r[2], r[3]), blur))


shadow = _ref_memoised("shadow", _shadow_region, shadow)
fill_alpha = _ref_memoised("fill", lambda scr, r, c, a: meet(scr.clip, r) if a > 0 else None, fill_alpha)


def glass_round(scr, r, R, rgb, backdrop, glass, plain_a=None):
    """desktop_core.c's dcore_glass_round (1.6a R4-2c): the rounded shape r
    (radius R): where a backdrop is given (a Frost's rows, or the
    wallpaper's bytes) and the row lies on it, rgb over the backdrop's
    pixel at glass, else rgb over the pixel below at BAR_ALPHA; then that
    over the pixel below by the shape's coverage. 1.6a R4-3: ui_fx.c's
    ui_glass_round, the plain strength plain_a given (None: BAR_ALPHA, the
    taskbar's)."""
    k = meet(scr.clip, r)
    if k is None:
        return
    plain_a = BAR_ALPHA if plain_a is None else plain_a
    R = min(R, r[2] // 2, r[3] // 2)
    pix, W = scr.pix, scr.w
    for y in range(k[1], k[1] + k[3]):
        row = None
        if backdrop is not None and 0 <= y < scr.h and k[0] >= 0 and k[0] + k[2] <= scr.w:
            row = backdrop.row(y) if isinstance(backdrop, Frost) else backdrop[y * scr.w * 3:(y + 1) * scr.w * 3]
        # 1.6a R4-3c (the owner's decision A on the R4 report; the same pixels): the row's run of full
        # coverage at once (there the pixel is top itself: rgb over the backdrop's pixel at glass, or
        # over the pixel below at plain_a, through mix_tables); the rest (the corners) pixel by pixel.
        sx0, sx1 = inner_cols(r, R, y)
        sx0, sx1 = max(sx0, k[0]), min(sx1, k[0] + k[2])
        if sx1 > sx0:
            o0, o1 = (y * W + sx0) * 3, (y * W + sx1) * 3
            if row is not None:
                pix[o0:o1] = mix_run(bytes(row[sx0 * 3:sx1 * 3]), mix_tables(rgb, glass))
            else:
                pix[o0:o1] = mix_run(bytes(pix[o0:o1]), mix_tables(rgb, plain_a))
        for x in range(k[0], k[0] + k[2]):
            if sx0 <= x < sx1:
                continue
            cov = shape_cov(r, R, x, y)
            if cov <= 0:
                continue
            below = get(scr, x, y)
            if row is not None:
                top = mix(row[x * 3] << 16 | row[x * 3 + 1] << 8 | row[x * 3 + 2], rgb, glass)
            else:
                top = mix(below, rgb, plain_a)
            scr.put(x, y, mix(below, top, cov))


def taskbar(scr, tok, clock, m="normal", L=None, backdrop=None, glass=None, date=TEST_DATE, apps="normal"):
    """The taskbar (desktop_draw_taskbar_m); 1.3 stage 5: the M button in
    state m. 1.6a R4-2c (CHANGED from the bar along the bottom): the
    floating bar of layout L (layout()'s; None: the desktop's two fixed
    tiles, none hot): its shadow (the taskbar style), its rounded shape
    (radius 16) over backdrop at glass (glass_round; None: translucent
    over what is under it), its 1 dp edge; the M button a 44 dp tile:
    hover and open fill it (radius 12) in surface.active, pressed and open
    add a 16 dp, 2 dp accent line 4 dp above its bottom; its smooth white
    edge at M_EDGE_ALPHA, the M in the logo's colours; the separator in
    border; the time (bold) right-aligned in the clock's box, the date
    (small, muted) under it. glass None: Medium (WINDOW_SEE_A)."""
    L = L or layout(scr.w, scr.h)
    s, d = L["s"], L["dock"]
    glass = WINDOW_SEE_A if glass is None else glass
    R = px(DOCK_RADIUS, s)
    shadow(scr, d.bar, R, SHADOW_TASKBAR, s)
    glass_round(scr, d.bar, R, tok["surface.bar"], backdrop, glass)
    frame_round_aa(scr, d.bar, R, px(1, s), tok["surface.bar.edge"], BAR_ALPHA)
    cell, mr = L["m_cell"], px(DESKTOP_M_RADIUS, s)
    if m != "normal":
        fill_round_aa(scr, cell, mr, tok["surface.active"], 256)
        if m != "hover":
            b, lw = px(2, s), px(16, s)
            fill(scr, (cell[0] + _tdiv(cell[2] - lw, 2), cell[1] + cell[3] - px(4, s) - b, lw, b), tok["accent"])
    frame_round_aa(scr, L["m_edge"], mr, px(1, s), M_EDGE_RGB, M_EDGE_ALPHA)
    mx, my, mp = L["m"]
    icon(scr, "M", mx, my, mp, tok["accent"])
    if d.n > 1 and d.kinds[1] == "sep":
        fill(scr, d.item[1], tok["border"])
    ac = L["apps"]          # 1.6a R4-3: the App grid button in state apps
    if ac[2] > 0 and ac[3] > 0:
        if apps != "normal":
            fill_round_aa(scr, ac, px(10, s), tok["surface.active"], 256)
            if apps != "hover":
                b, lw = px(2, s), px(12, s)
                fill(scr, (ac[0] + _tdiv(ac[2] - lw, 2), ac[1] + ac[3] - px(3, s) - b, lw, b), tok["accent"])
        ap = px(20, s)
        icon(scr, "apps", ac[0] + _tdiv(ac[2] - ap, 2), ac[1] + _tdiv(ac[3] - ap, 2), ap, tok["text"])
    ck, f, df = L["clock"], L["font"], L["date_font"]
    text(scr, f, ck[0] + ck[2] - text_w(f, clock), ck[1], clock, tok["text"])
    if date:
        text(scr, df, ck[0] + ck[2] - text_w(df, date), ck[1] + fheight(f), date, tok["text.muted"])
    return L


def scene_taskbar(scr, tok, s):
    L = taskbar(scr, tok, FIXED_CLOCK)
    return "the bar at y %d (%d high), the clock at (%d, %d)" % (L["bar"][1], L["bar"][3], *L["clock"][:2])


_backgrounds = {}


def desktop(w, h, clock, desk=None, see=True, alpha=None, frost=True, pointer=None):
    """The whole desktop as tests/qmp_desktop.py expects it on the screen:
    the background, the taskbar with the clock `clock` (bytes, "HH:MM").
    1.5 stage 15b: and the desktop's icons between them (desk_view's; by
    default the Trash alone, empty, nothing selected: the icons every
    desktop shows before its Desktop folder holds anything)."""
    tok = colours()
    scr = Screen(w, h, tok["bg.deep"])
    scr.pix = bytearray(desktop_base(w, h, desk))
    # 1.6a R4-2c: the bar over the backdrop as desktop_windows (see, alpha,
    # frost: its rules), Files' and Console's tiles, the one under pointer
    # ((x, y); None: the screen's centre, where it starts) magnified.
    wm = WM(w, h, scale_of(w, h))
    if pointer is not None:
        wm.x, wm.y = pointer[0], pointer[1]
    backdrop = (frost_of(w, h) if frost else _backgrounds.get((w, h))) if see else None
    taskbar(scr, tok, clock, L=wm.dock_layout(), backdrop=backdrop, glass=alpha)
    task_buttons(scr, tok, wm.s, wm.task_view())
    return bytes(scr.pix)


def desktop_base(w, h, desk=None):
    """1.6a R1: the layers under the windows (the background and the
    desktop's icons), without the taskbar: the taskbar is translucent and
    drawn once, over the windows too (the kernel's layer order)."""
    tok = colours()
    if (w, h) not in _backgrounds:
        scr = Screen(w, h, tok["bg.deep"])
        scene_background(scr, tok, scale_of(w, h))
        _backgrounds[(w, h)] = bytes(scr.pix)
    if desk is None:
        desk = desk_view(w, h)
    key = (w, h, desk_key(desk))
    if key not in _desk_cache:
        if len(_desk_cache) >= 32:
            _desk_cache.clear()
        scr = Screen(w, h, tok["bg.deep"])
        scr.pix = bytearray(_backgrounds[(w, h)])
        desk_draw(scr, tok, desk)
        _desk_cache[key] = bytes(scr.pix)
    return _desk_cache[key]


_desk_cache = {}


# ---- The splash-to-desktop handover (1.3 stage 8) ----

def handover_boxes(w, h):
    """The handover's places, in pixels (x, y, w, h), from the splash's
    layout (make-wallpaper.py) and the taskbar's (layout above): the M's
    box (its strokes' capsules, 2 px around them), and the boxes where the
    splash's ready state and the desktop may differ: the wordmark (its
    strokes' radius and 2 px around), the ready line's cells, the taskbar."""
    lay, L = MW.splash_layout(w, h), layout(w, h)
    ls, lox, loy, ts, track = lay["ls"], lay["lox"], lay["loy"], lay["ts"], lay["track"]
    r = MW.RX * ls
    ys = [loy + K.mul(K.fx(y * MW.RX, MW.RY), ls) for s_ in MW.STROKES for y in (s_[1], s_[3])]
    m_box = ((lox + MW.LX0 * ls >> 8) - 2, (min(ys) - r >> 8) - 2)
    m_box += (((lox + MW.LX1 * ls + 255) >> 8) + 2 - m_box[0], ((max(ys) + r + 255) >> 8) + 2 - m_box[1])
    adv = sum(MW.kernel_glyph(ch)[0] + track for ch in MW.WORDMARK)
    width = K.mul(adv, ts) - K.mul(track, ts)
    pen = K.fx(w, 2) - width // 2
    rt = max(lay["r_title"], lay["r_os"])
    wx0, wy0 = (pen - rt >> 8) - 2, (lay["title_y"] - rt >> 8) - 2
    word = (wx0, wy0, ((pen + width + rt + 255) >> 8) + 2 - wx0,
            ((lay["title_y"] + K.mul(K.fx(14), ts) + rt + 255) >> 8) + 2 - wy0)
    ready = (lay["ready_x"], lay["text_y"], len(MW.READY_TEXT) * lay["cw"], lay["ch"])
    # 1.5 stage 15b (D5, CHANGED): the Trash icon (the desktop's icon 0,
    # its cell) comes with the desktop's first frame; the M's box is
    # unchanged and must still not differ.
    trash = desk_cell(desk_layout(w, h, scale_of(w, h), 0), 0)
    # 1.6a R1 (CHANGED; a plain cut until R6, decision Q5 of the design
    # report): the splash's M is no longer the desktop's (the desktop's logo
    # is the faint one at the Glow's place), so the M's box is one of the
    # allowed boxes, with the faint logo's box (its capsules, 2 px around).
    fx, fy, fs = MW.glow_logo_place(w, h)
    fr = MW.RX * fs
    fys = [fy + K.mul(K.fx(y * MW.RX, MW.RY), fs) for s_ in MW.STROKES for y in (s_[1], s_[3])]
    faint = ((fx + MW.LX0 * fs >> 8) - 2, (min(fys) - fr >> 8) - 2)
    faint += (((fx + MW.LX1 * fs + 255) >> 8) + 2 - faint[0], ((max(fys) + fr + 255) >> 8) + 2 - faint[1])
    # 1.6a R4-2c (CHANGED): the floating taskbar's soft shadow (ui_fx.h's
    # taskbar style, as dock_draw casts it) reaches above the bar's strip,
    # so the taskbar's box is the strip joined with the shadow's extent.
    s, bar = L["s"], L["dock"].bar
    sh = inflate((bar[0], bar[1] + px(SHADOW_TASKBAR[0], s), bar[2], bar[3]), px(SHADOW_TASKBAR[1], s))
    x0, y0 = min(L["bar"][0], sh[0]), min(L["bar"][1], sh[1])
    x1 = max(L["bar"][0] + L["bar"][2], sh[0] + sh[2])
    y1 = max(L["bar"][1] + L["bar"][3], sh[1] + sh[3])
    return {"m": m_box, "allowed": {"splash M": m_box, "wordmark": word, "ready line": ready,
                                    "faint logo": faint, "taskbar": (x0, y0, x1 - x0, y1 - y0),
                                    "Trash icon": trash}}


def handover_check(w, h, before, after):
    """The splash's ready state (`before`) against the desktop's first
    frame (`after`), both RGB bytes of a w x h screen: the pixels that
    differ inside the splash M's box (counted only: 1.6a R1, a plain cut,
    the M's box is allowed) and outside every allowed box (none expected:
    only the splash's M and text go, the faint logo, the Trash icon and
    the taskbar come; the shared Glow stays). Returns (m_differ, outside,
    boxes, the first pixel outside or None)."""
    b = handover_boxes(w, h)
    mx, my, mw, mh = b["m"]

    def inside(x, y, r):
        return r[0] <= x < r[0] + r[2] and r[1] <= y < r[1] + r[3]
    m_differ = outside = 0
    first = None
    for y in range(h):
        row = y * w * 3
        if before[row:row + w * 3] == after[row:row + w * 3]:
            continue
        for x in range(w):
            o = row + 3 * x
            if before[o:o + 3] == after[o:o + 3]:
                continue
            if mx <= x < mx + mw and my <= y < my + mh:
                m_differ += 1
            if not any(inside(x, y, r) for r in b["allowed"].values()):
                outside += 1
                if first is None:
                    first = (x, y)
    return m_differ, outside, b, first


# ---- Windows and the About window (1.3 stage 4a; kernel/display/ui_window.h, ui_about.h) ----

ABOUT_TITLE = b"About Madire OS"
ABOUT_LABELS = [b"Version", b"Boot loader", b"Display", b"Memory", b"Mode"]
ABOUT_MODE = b"Live (memory only)"
ABOUT_FOOTER = b"SIMPLE \xfa SECURE \xfa FURTHER TOGETHER"
VALUE_MAX = 64                              # a value's buffer, its NUL included (ui_about.h)
DUMP_LOADER = b"Limine 12.9.3 (a boot loader name much longer than the column)"   # tests/desktopdump.c
DUMP_DISPLAY = b"2560x1440x32"


def about_size(s):
    return px(352, s), px(377, s)


def fit(f, s, max_px, size=VALUE_MAX):
    """ui_text_fit: s unchanged if it fits (and its buffer), else its
    longest beginning that leaves room for "..." and the dots (1.6a R2:
    measured; in the interface font the cut text with its dots must fit
    too, the kerning before them included)."""
    n = min(len(s), size - 1)
    if len(s) <= n and text_w(f, s) <= max_px:
        return s
    keep = text_fits(f, s[:n], max_px - text_w(f, b"..."))
    if keep + 3 > size - 1:
        keep = max(size - 1 - 3, 0)
    while True:
        out = s[:keep] + (b"..."[:max(size - 1 - keep, 0)] if keep < n or len(s) > n else b"")
        if keep == 0 or keep == n or not isinstance(f, UIFace) or text_w(f, out) <= max_px:
            return out
        keep -= 1


def about_values(s, version, loader, display, memory):
    f = font(s, False)
    col = px(328, s) - px(136, s)
    return [fit(f, v, col) for v in (version, loader, display, memory, ABOUT_MODE)]


def logo(scr, tok, lox, loy, ls, opacity=None):
    """The logo, its origin and px per unit given (1.6a R1, R-4:
    make-wallpaper.py's logo_paint: logo.c's six colours, each stroke in
    turn; `opacity` 0-256, None full)."""
    for k, (x1, y1, x2, y2, r) in enumerate(MW.logo_caps(lox, loy, ls)):
        cov = {}
        MW.capsule(K, cov, x1, y1, x2, y2, r, scr.w, scr.h)
        for (qx, qy), a in cov.items():
            if opacity is not None:
                a = K.mul(a, opacity)
            r_, g_, b_ = MW.LOGO_RGB[MW.logo_step(k, qx, lox, ls)]
            scr.blend(qx, qy, r_ << 16 | g_ << 8 | b_, a)


def about_client(scr, tok, s, r, values):
    """The About window's content inside the window at r (ui_about.h)."""
    P = px(64, s)
    bx, by = r[0] + (r[2] - P) // 2, r[1] + px(56, s)
    m = K.fx(56 * P, 64 * 210)
    logo(scr, tok, (bx << 8) + K.fx(P, 2) - 144 * m, (by << 8) + K.fx(P, 2) - K.mul(K.fx(167, 2), m), m)
    ts, track = K.fx(4 * s, 14), K.fx(6)
    adv = sum(MW.kernel_glyph(ch)[0] + track for ch in MW.WORDMARK)
    pen = (r[0] << 8) + K.fx(r[2], 2) - (K.mul(adv, ts) - K.mul(track, ts)) // 2
    top = (r[1] + px(136, s)) << 8
    text_c = K.rgb(rgb3(tok["text"]))
    for i, ch in enumerate(MW.WORDMARK):
        a, polys = MW.kernel_glyph(ch)
        cov = {}
        placed = [[(pen + K.mul(qx, ts), top + K.mul(qy, ts)) for qx, qy in poly] for poly in polys]
        MW.polys_coverage(K, cov, placed, K.fx(50 * s, 161) if i < 6 else K.fx(25 * s, 161), scr.w, scr.h)
        paint_k(scr, cov, lambda x: text_c)
        pen += K.mul(a + track, ts)
    f = font(s, False)
    for i in range(5):
        y = r[1] + px(176 + 28 * i, s)
        text(scr, f, r[0] + px(24, s), y, ABOUT_LABELS[i], tok["text.muted"])
        text(scr, f, r[0] + px(136, s), y, values[i], tok["text"])
    fill(scr, (r[0] + px(24, s), r[1] + px(320, s), px(328, s) - px(24, s), px(1, s)), tok["border"])
    fm = mono(s)                        # 1.6a R2: the footer monospace (its 0xFA is code page 437's)
    text(scr, fm, r[0] + (r[2] - text_w(fm, ABOUT_FOOTER)) // 2, r[1] + px(337, s), ABOUT_FOOTER, tok["text.muted"])


WINDOW_TITLE_H, WINDOW_BUTTON_W, WINDOW_BUTTON_ICON, HEADER_H = 32, 40, 12, 48     # 1.6a R3 (ui_metrics.h)


def part_rect(r, s, buttons, part, header=False):
    """1.5 stage 8 (ui_window_part_rect): the title-bar button `part`
    (close, maximise, minimise) from the right: close, then maximise if
    the window has it, then minimise; None if it has no such button. 1.6a
    R3: each 40 dp wide, as tall as the title bar; in a header window d(8)
    down."""
    tb, bw = px(WINDOW_TITLE_H, s), px(WINDOW_BUTTON_W, s)
    if part == "close":
        k = 0
    elif part == "maximise" and "max" in buttons:
        k = 1
    elif part == "minimise" and "min" in buttons:
        k = 2 if "max" in buttons else 1
    else:
        return None
    return (r[0] + r[2] - (k + 1) * bw, r[1] + (px(8, s) if header else 0), bw, tb)


def head_h(s, header):
    """1.6a R3 (ui_window_head_h): the part of the top a window's frame owns."""
    return px(HEADER_H if header else WINDOW_TITLE_H, s)


def window(scr, tok, s, r, title, icon_name, active, close, client, extra=None):
    """A window at r (ui_window.h): the frame, the client, the title bar,
    the close button in state `close` (normal, hover, pressed). 1.5 stage
    8: `extra` (or None: close only) a dict buttons (a set of "min",
    "max"), min and max (their states), maximised, size (w, h: the client
    painted in its own size, centred across the window, when maximised)."""
    extra = extra or {"buttons": set(), "min": "normal", "max": "normal", "maximised": False, "size": None}
    buttons = extra["buttons"]
    if extra.get("fx"):                 # 1.6a R1: the v0.3 frame (window_fx), painted square first
        ex = dict(extra, fx=False, square=True)
        window_fx(scr, tok, s, r, active,
                  lambda scr_: window(scr_, tok, s, r, title, icon_name, active, close, client, ex))
        return
    R, tb = (0 if extra.get("square") else px(6, s)), px(WINDOW_TITLE_H, s)
    hd = bool(extra.get("header"))      # 1.6a R3: the integrated header (Files): no icon or title
    fill_round(scr, r, R, 15, tok["surface.window"])
    frame_round(scr, r, R, px(1, s), 15, tok["border.window" if active else "border.inactive"])
    # 1.5 stage 9: a resizable window's client too (its own size, centred
    # across; the same as r while the window has its own size).
    # 1.5 stage 12: a window that grows (Files, the Text Viewer): at its rectangle.
    if not extra.get("grows") and (extra["maximised"] or (extra.get("resizable") and
                                                         tuple(r[2:4]) != tuple(extra["size"]))):
        w, h = extra["size"]
        client(scr, (r[0] + (r[2] - w) // 2, r[1], w, h))
    else:
        client(scr, r)
    if not hd:
        ip = px(16, s)
        icon(scr, icon_name, r[0] + px(8, s), r[1] + (tb - ip) // 2, ip, tok["text"])
        left = r[0] + r[2] - (1 + len(buttons)) * px(WINDOW_BUTTON_W, s)
        tx = r[0] + px(32, s)
        keep = scr.clip
        scr.clip = meet(keep, (tx, r[1], left - px(8, s) - tx, tb))
        if scr.clip is not None:
            text(scr, font(s, True), tx, r[1] + (tb - FONT_PX[s]) // 2, title,
                 tok["text" if active else "text.muted"])
        scr.clip = keep
    # 1.6a R3: the close glyph text.on.danger on its fills; 12 dp icons
    style = ([NONE, tok["danger"], tok["danger.pressed"]], [tok["text"], tok["text.on.danger"], tok["text.on.danger"]],
             False, 6, TR)
    button(scr, tok, part_rect(r, s, buttons, "close", hd), style, close, False, s, ic="close",
           icon_dp=WINDOW_BUTTON_ICON)
    tstyle = ([NONE, tok["surface.hover"], tok["accent.pressed"]], [tok["text"]] * 3, False, 0, 0)
    if "max" in buttons:
        button(scr, tok, part_rect(r, s, buttons, "maximise", hd), tstyle, extra["max"], False, s,
               ic="unmaximise" if extra["maximised"] else "maximise", icon_dp=WINDOW_BUTTON_ICON)
    if "min" in buttons:
        button(scr, tok, part_rect(r, s, buttons, "minimise", hd), tstyle, extra["min"], False, s,
               ic="minimise", icon_dp=WINDOW_BUTTON_ICON)


def task_slots(wm):
    """1.5 stage 15f (note (17)(e); ui_wm_task_slots): the taskbar's
    buttons in order, (pin, window): the pins first (pin -1: none), each
    with the first open window (in the taskbar's order) whose pin_key is
    the pin's key, then the windows no pin names."""
    used, out = [], []
    for i, pin in enumerate(wm.pins):
        w = next((win for win in wm.order if not any(win is u for u in used)
                  and win.get("pin_key") is not None and win.get("pin_key") == pin["key"]), None)
        if w is not None:
            used.append(w)
        out.append((i, w))
    out += [(-1, win) for win in wm.order if not any(win is u for u in used)]
    return out


def task_rect(wm, k):
    """ui_wm_task_rect; 1.6a R4-2c (CHANGED from 1.5 stage 15f's 40 dp
    buttons 4 dp apart): slot k's tile as the dock draws it; no such
    slot, or no room for its tile: (0, 0, 0, 0), neither drawn nor hit."""
    d = wm.dock()
    if k < 0 or k >= len(task_slots(wm)) or DOCK_LEAD + k >= d.n or d.kinds[DOCK_LEAD + k] != "tile":
        return (0, 0, 0, 0)             # 1.6a R4-3: never the App grid button
    return d.item[DOCK_LEAD + k]


def tip_fit(title, s):
    """1.5 stage 15f (win_tip_fit): the tooltip's text: title (at most 127
    bytes) if it fits 320 dp, else its longest beginning that fits with
    "..." after it."""
    f, most = font(s, False), px(320, s)
    shown = title[:127]
    if len(shown) == len(title) and text_w(f, shown) <= most:
        return shown
    n = len(shown)
    while n > 0:
        n -= 1
        if n + 4 > 128:
            continue
        shown = title[:n] + b"..."
        if text_w(f, shown) <= most:
            break
    return shown


def task_tip(scr, tok, s, r, shown):
    """1.5 stage 15f (ui_wm_draw_tip): the taskbar's tooltip: a surface
    box, a 1 dp border.panel edge, its text (already cut) 8 dp in, centred
    down; 1.6a R4-2c: the name plate over a tile, radius 6 (4 before)."""
    f = font(s, False)
    fill_round(scr, r, px(6, s), 15, tok["surface"])
    frame_round(scr, r, px(6, s), px(1, s), 15, tok["border.panel"])
    text(scr, f, r[0] + px(8, s), r[1] + (r[3] - fheight(f)) // 2, shown, tok["text"])


# 1.6a R4-2c: the tiles' colours and rules (ui_window.h's UI_TASK_* and UI_TILE_*).
TASK_TILE_RADIUS, TASK_EDGE_ALPHA, TASK_PRESS_MIX = 9, 102, 31     # the open dot: accent.2 (the table)
TASK_PRESS_RGB = 0x000000           # ui_window.h: pressed, 0.12 toward black
DOT_MIN_ALPHA, PATH_EDGE_ALPHA, LABEL_SHADOW_RGB = 128, 102, 0x000000   # 1.6a S4b: Dark's (set_light)
TILE_RGB = {"folder": 0x1E6FD9, "console": 0x334155, "about": 0x0F2A4A, "settings": 0x475569}   # 1.6a S4c-2: the last
TILE_PIN = 0x334155                     # a tile with no app colour (a pinned item, a window): slate
# An app's pin and window take its colour (files_app.c's fa_tpin_app_tiles, the windows' tile).
APP_TILE = {"Files": TILE_RGB["folder"], "Console": TILE_RGB["console"], "About": TILE_RGB["about"],
            "Settings": TILE_RGB["settings"]}
# desktop.c's ui_wm_set_fixed: Files' and Console's tiles, always first.
FIXED_PINS = [{"key": "Files", "title": b"Files", "icon": "folder", "tile": APP_TILE["Files"]},
              {"key": "Console", "title": b"Console", "icon": "console", "tile": APP_TILE["Console"]}]


def tile_paint(scr, r, R, tile, ic, pressed, edge):
    """ui_window.c's ui_wm_tile_paint (1.6a R4-3, taken out of the
    taskbar's tiles unchanged): the tile r (radius R) in its colour (None
    or 0: TILE_PIN), pressed mixed 31/256 toward black; its white edge
    (edge wide) at 102/256; the icon 60 % of the tile, centred, white (on
    an app's tile a colour icon as its white silhouette; on a pin with no
    app colour its own)."""
    c = tile or TILE_PIN
    if pressed:
        c = mix(c, TASK_PRESS_RGB, TASK_PRESS_MIX)     # toward black (the owner, 26 Dec)
    fill_round_aa(scr, r, R, c, 256)
    frame_round_aa(scr, r, R, edge, M_EDGE_RGB, TASK_EDGE_ALPHA)    # 1.6a S4b: the theme's edge colour
    ip = r[2] * 60 // 100
    ix, iy = r[0] + _tdiv(r[2] - ip, 2), r[1] + _tdiv(r[3] - ip, 2)
    if tile and ic in CICONS:
        cicon(scr, ic, ix, iy, ip, mono=0xFFFFFF)    # an app's tile: the white silhouette
    elif ic in CICONS:
        cicon(scr, ic, ix, iy, ip, slate=True)       # 1.6a S4b: slate in both themes
    else:
        icon(scr, ic, ix, iy, ip, 0xFFFFFF)


def task_buttons(scr, tok, s, task):
    """The taskbar's tiles (ui_wm_draw_taskbar's win_draw_tiles; 1.6a
    R4-2c, CHANGED from 1.5 stage 15f's 40 dp icon buttons): task is a
    list of dicts r (the dock's rectangle), icon, tile (the app's colour;
    None: TILE_PIN, slate), state, window (a window uses the tile),
    minimised, target, kfocus; each drawn clipped to its rectangle 4 dp
    larger, and 4 dp + the dot taller. The tile (radius 9) in its colour,
    pressed mixed 31/256 toward black; its 1 dp white edge at 102/256;
    the icon 60 % of the tile, centred, white (on an app's tile a colour
    icon as its white silhouette; on a pin with no app colour its own); a
    window's open dot (5 dp, 4 dp under the tile, half strength while
    minimised); the Alt+Tab or keyboard focus ring 2 dp outside it,
    2 dp wide."""
    g, dot = px(2, s), px(5, s)
    for b in task:
        r = b["r"]
        if r[2] <= 0 or r[3] <= 0:
            continue
        al = inflate(r, 2 * g)
        al = (al[0], al[1], al[2], al[3] + px(4, s) + dot)
        keep = scr.clip
        scr.clip = meet(keep, al)
        if scr.clip is not None:
            R = px(TASK_TILE_RADIUS, s)
            tile_paint(scr, r, R, b.get("tile"), b["icon"], b["state"] == "pressed", px(1, s))
            if b.get("window", True):
                d = (r[0] + _tdiv(r[2] - dot, 2), r[1] + r[3] + px(4, s), dot, dot)
                fill_round_aa(scr, d, dot // 2, tok["accent.2"], DOT_MIN_ALPHA if b.get("minimised") else 256)
            if b["target"] or b.get("kfocus"):
                frame_round_aa(scr, inflate(r, 2 * g), R + 2 * g, g, tok["accent"], 256)
        scr.clip = keep


def about_window(scr, tok, s, r, active, close, values, extra=None):
    # 1.6a R1 (decision Q2): the About window has the v0.3 frame (fx).
    extra = dict(extra or {"buttons": set(), "min": "normal", "max": "normal", "maximised": False, "size": None},
                 fx=True)
    window(scr, tok, s, r, ABOUT_TITLE, "about", active, close,
           lambda scr_, r_: about_client(scr_, tok, s, r_, values), extra)


# ---- The Console window (1.3 stage 4b; kernel/display/ui_console.h) ----

CONSOLE_TITLE = b"Console"
# The VGA's 16 default colours as 6-bit DAC values (tests/desktopdump.c's grid).
VGA_PALETTE = [(0, 0, 0), (0, 0, 42), (0, 42, 0), (0, 42, 42), (42, 0, 0), (42, 0, 42), (42, 21, 0),
               (42, 42, 42), (21, 21, 21), (21, 21, 63), (21, 63, 21), (21, 63, 63), (63, 21, 21),
               (63, 21, 63), (63, 63, 21), (63, 63, 63)]


def console_size(s):
    """The Console window: the 80 x 25 grid, the edge at both sides and
    the bottom, the title bar above."""
    f = mono(s)                         # 1.6a R2: the Console stays monospace
    return 80 * f[1] + 2 * px(1, s), px(32, s) + 25 * f[2] + px(1, s)


def dump_grid():
    """tests/desktopdump.c's grid: cell i (row r, column c) holds character
    (7i + r) mod 256 in colour slot (r + c) mod 16 on slot (r div 5) mod 8;
    both bottom corner cells a full block (0xDB), white on blue; the cursor
    in the bottom-left one."""
    cells = []
    for i in range(2000):
        row, col = divmod(i, 80)
        cells.append(((i * 7 + row) & 0xFF) | ((row + col) % 16) << 8 | ((row // 5) % 8) << 12)
    cells[24 * 80] = cells[24 * 80 + 79] = 0x1FDB
    return cells, VGA_PALETTE, (True, 24, 0)


def shadow_grid(shadow):
    """The grid of a saved vga_shadow (tests/fbcon_ref.py's layout)."""
    cells = list(struct.unpack_from("<2000H", shadow, 0))
    pal = [tuple(shadow[4000 + 3 * k + c] for c in range(3)) for k in range(16)]
    return cells, pal, (bool(shadow[4048]), shadow[4049], shadow[4050])


def console_client(scr, s, r, grid):
    """The grid in the Console window at r: each cell as tests/fbcon_ref.py
    draws it, its top-left at (r.x + edge, r.y + title bar); a pixel only
    inside the window's inner rounded shape (r shrunk by the edge, radius
    6 dp - edge) and the clip."""
    cells, pal, (cur_on, cur_row, cur_col) = grid[:3]
    # 1.5 stage 15d: the selection's cells [a, b) reversed, no cursor (ui_console_paint_sel)
    sel = grid[3] if len(grid) > 3 and grid[3] and grid[3][0] < grid[3][1] else None
    glyphs, cw, ch = mono(s)
    e = px(1, s)
    inner = inflate(r, -e)
    Ri = radius_of(inner, px(6, s) - e)
    gx0, gy0 = r[0] + e, r[1] + px(32, s)
    colours = [bytes(fbcon_ref.widen(v) for v in p) for p in pal]
    first, end = ch * 13 // 16, ch * 15 // 16
    k = scr.clip
    if k is None:
        return
    rows = {}
    for i, ent in enumerate(cells):
        row, col = divmod(i, 80)
        code = fbcon_ref.code_point(ent & 0xFF)
        fgi, bgi = (ent >> 8) & 0x0F, ent >> 12
        cursor = cur_on and row == cur_row and col == cur_col
        if sel and sel[0] <= i < sel[1]:
            fgi, bgi, cursor = bgi, fgi, False
        x0 = gx0 + col * cw
        for y in range(ch):
            py = gy0 + row * ch + y
            if not k[1] <= py < k[1] + k[3]:
                continue
            sp = row_of(inner, Ri, 15, py)
            if not sp:
                continue
            a, b = max(x0, sp[0], k[0]), min(x0 + cw, sp[1], k[0] + k[2])
            if b <= a:
                continue
            under = cursor and first <= y < end
            key = (code, y, fgi, bgi, under)
            if key not in rows:
                bits, fg, bg = glyphs[code][y], colours[fgi], colours[bgi]
                rows[key] = b"".join(fg if under or (bits >> (cw - 1 - x)) & 1 else bg for x in range(cw))
            o = (py * scr.w + a) * 3
            scr.pix[o:o + (b - a) * 3] = rows[key][(a - x0) * 3:(b - x0) * 3]


def console_window(scr, tok, s, r, active, close, grid, extra=None):
    window(scr, tok, s, r, CONSOLE_TITLE, "console", active, close,
           lambda scr_, r_: console_client(scr_, s, r_, grid), extra)


WINDOW_BUTTONS = {"About": {"min", "max"}, "Console": {"min"},     # 1.5 stage 8 (desktop.c)
                  "Settings": {"min", "max"}}                       # 1.6a S4c-2
WINDOW_RESIZABLE = {"About", "Settings"}     # 1.5 stage 9 (desktop.c): its own size the smallest (Settings': settings_open)
EDGE_LEFT, EDGE_RIGHT, EDGE_TOP, EDGE_BOTTOM = 1, 2, 4, 8           # ui_window.h's UI_EDGE_*
SNAP_LEFT, SNAP_RIGHT = 1, 2                                        # 1.5 stage 9b: UI_SNAP_*
SHORTCUT_NAMES = {"up": "Super+Up", "down": "Super+Down", "left": "Super+Left", "right": "Super+Right",
                  "show_desktop": "Super+D", "minimise_all": "Super+M", "restore_all": "Super+Shift+M",
                  "about": "Super+Pause", "close": "Alt+F4"}
WINDOW_LOOK = {"About": ("about", ABOUT_TITLE), "Console": ("console", CONSOLE_TITLE),
               "Settings": ("settings", b"Settings"),       # 1.6a S4c-2
               "Files": ("folder", b"Files")}       # 1.5 stage 12 (the Text Viewer's: its file's name)


class WM:
    """The window manager's rules (ui_window.h), written here again: where
    windows open, the clamp, hit testing, focus and z-order, the drag, the
    close button, Esc; 1.5 stage 8: the minimise and maximise buttons,
    minimised and maximised windows, the double click on a title bar, the
    taskbar's window buttons (the order they opened, their states), the
    middle button on them, Alt+Tab over the most-recently-focused order;
    1.5 stage 9: the grab band of a resizable window (8 dp inside each
    edge, after the title-bar buttons) and the resize (resize_rect).
    Each change is kept as the kernel's desktoplog line would say it
    (desktop: ...), in the kernel's order."""

    def __init__(self, w, h, s, fixed=True):
        self.w, self.h, self.s = w, h, s
        self.bar = work_h(h, s)                 # 1.6a R4-2c (CHANGED from h - 40 dp): the work area's end
        self.z, self.focus = [], None           # windows: dicts name, w, h, r, esc, close, ...
        self.order, self.mru = [], []           # 1.5 stage 8: the taskbar's order; most recently focused first
        self.x, self.y = w // 2, h // 2
        self.resize, self.resize_edges = None, 0    # 1.5 stage 9: the window being resized, its moving edges
        # 1.5 stage 9b: a drag dragged away; the changes counted for Super+D;
        # its kept set ({"set", "focus", "changes"} or None) and Super+M's.
        self.dragged_away, self.changes, self.shown, self.minall = False, 0, None, []
        self.left, self.drag, self.pressed = False, None, None
        self.pressed_part, self.task_pressed, self.click_w = "close", None, None
        self.switching, self.switch_i, self.target = False, 0, None
        self.pins, self.kfocus = [], -1     # 1.5 stage 15f: the taskbar's pins (key, title, icon, state)
        # 1.6a R4-2c: the dock (desktop.c's lay.dock: its tiles the slots, the
        # hot one with the pointer or the keyboard's focus; dock_block: a menu
        # or dialog open, the pointer then never over it), Files' and Console's
        # fixed pins first (desktop.c's ui_wm_set_fixed; fixed False: none).
        self.dock_block, self.dock_hot, self._dock, self._dock_key = False, -1, None, None
        self.files_dialog = False
        self.fixed = [dict(p) for p in FIXED_PINS] if fixed else []
        self.pin_pressed, self.pin_open = -1, -1    # 1.5 stage 15f: a pin's button pressed, clicked
        self.tip = None                     # 1.5 stage 15f: the tooltip shown ((x, y, w, h), text) or None
        # 1.5 stage 15f: a window opened or closed: the pins set again (desktop.c's files_app_taskbar_layout
        # after the window lines: each pin's button normal, then its state again).
        self.relayout_due = False
        self.events = []
        self.pins = [dict(p, state="normal", src=-1) for p in self.fixed]     # 1.6a R4-2c
        self.user_pins = []

    def dock(self):
        """1.6a R4-2c: the dock as the last compose left it (desktop.c's
        desk_dock_step at each compose: the tiles the slots, as many as fit;
        the hot tile the keyboard's focus, else dock_hot_at over the dock as
        last drawn, while the pointer may reach it; again until it settles,
        as the damage it makes composes again)."""
        n = len(task_slots(self))
        inside = not self.dock_block and not self.drag and not self.resize and not self.switching
        key = (n, self.kfocus, self.x, self.y, inside)
        if key == self._dock_key and self._dock is not None:
            return self._dock
        L = layout(self.w, self.h, n, self.dock_hot)
        if L["dock"].n - DOCK_LEAD != (self._dock.n - DOCK_LEAD if self._dock else -1):
            self.dock_hot = -1                  # desktop_layout_slots: the sizes back at rest
            L = layout(self.w, self.h, n, -1)
        for _ in range(8):
            d = L["dock"]
            if self.kfocus >= 0:
                hot = self.kfocus if self.kfocus < d.n - DOCK_LEAD else -1
            else:
                i = d.hot_at(self.x, self.y) if inside else -1
                hot = i - DOCK_LEAD if i >= 0 else -1
            if hot == self.dock_hot:
                break
            self.dock_hot = hot
            L = layout(self.w, self.h, n, hot)
        else:
            raise RuntimeError("the dock's hot tile never settles at (%d, %d)" % (self.x, self.y))
        self._dock, self._dock_key, self._dock_layout = L["dock"], key, L
        return self._dock

    def dock_layout(self):
        """layout()'s places for the dock as dock() left it."""
        self.dock()
        return self._dock_layout

    def clamp(self, r):
        keep = px(48, self.s)
        x = min(max(r[0], keep - r[2]), self.w - keep)
        y = min(max(r[1], 0), max(self.bar - r[3], 0))
        return (x, y, r[2], r[3])

    def place(self, w, h):
        step = px(24, self.s)
        x, y = int((self.w - w) / 2), max(int((self.bar - h) / 2), 0)
        for _ in range(6):                      # 1.5 stage 8: UI_WINDOWS_MAX 4 -> 6
            if not any(o["r"][0] == x and o["r"][1] == y for o in self.z):
                break
            x, y = x + step, y + step
        return self.clamp((x, y, w, h))

    def close_rect(self, r, header=False):
        return part_rect(r, self.s, set(), "close", header)    # 1.6a R3: 40 dp wide

    @staticmethod
    def inside(r, x, y):
        return r is not None and r[0] <= x < r[0] + r[2] and r[1] <= y < r[1] + r[3]

    def hit(self, x, y):
        if y < self.bar:                # 1.6a R4-2c: a magnified tile, drawn over the windows
            k = self.task_at(x, y)
            if k >= 0:
                pin, win = task_slots(self)[k]
                return ("taskbutton", win) if win is not None else ("taskpin", pin)
        for win in reversed(self.z):
            if win["minimised"] or not self.inside(win["r"], x, y):
                continue
            hd = bool(win.get("header"))                # 1.6a R3
            if self.inside(self.close_rect(win["r"], hd), x, y):
                return "close", win
            if self.inside(part_rect(win["r"], self.s, win["buttons"], "maximise", hd), x, y):
                return "maximise", win
            if self.inside(part_rect(win["r"], self.s, win["buttons"], "minimise", hd), x, y):
                return "minimise", win
            if self.edges(win, x, y):                   # 1.5 stage 9: after the buttons
                return "resize", win
            if hd:                                      # 1.6a R3: only a header's grip
                if win["name"] == "Settings":           # 1.6a S4c-2: no grip: the header left of the buttons
                    left = part_rect(win["r"], self.s, win["buttons"], "minimise", hd)[0]
                    return ("title" if x < left and y < win["r"][1] + head_h(self.s, hd) else "body"), win
                # the grip as fa_grip_set sets it: the layout's (the view given, else a folder's)
                g = files_layout(win["r"], self.s, win.get("view") or {"bar": "none"})["grip"]
                return ("title" if self.inside(g, x, y) else "body"), win
            return ("title" if y < win["r"][1] + px(WINDOW_TITLE_H, self.s) else "body"), win
        if y >= self.bar:
            for k, (pin, win) in enumerate(task_slots(self)):     # 1.5 stage 15f: the pins first
                if self.inside(task_rect(self, k), x, y):
                    return ("taskbutton", win) if win is not None else ("taskpin", pin)
            return "taskbar", None
        return "desktop", None

    def edges(self, win, x, y):
        """1.5 stage 9 (ui_window_edges): the edges whose band (8 dp inside
        the rectangle) holds (x, y); 0 when not resizable, maximised or
        minimised, or outside."""
        r = win["r"]
        if (not win.get("resizable") or win["maximised"] or win["minimised"] or win.get("snapped")
                or not self.inside(r, x, y)):           # 1.5 stage 9b: no band while snapped
            return 0
        b, e = px(8, self.s), 0
        if x < r[0] + b:
            e |= EDGE_LEFT
        elif x >= r[0] + r[2] - b:
            e |= EDGE_RIGHT
        if y < r[1] + b:
            e |= EDGE_TOP
        elif y >= r[1] + r[3] - b:
            e |= EDGE_BOTTOM
        return e

    def resize_rect(self, win, g, edges, dx, dy):
        """1.5 stage 9 (ui_wm_resize_rect): the moving edges 1:1, the size
        between the minimum and the area above the taskbar (each never past
        the start), no edge further off the screen than it started, 48 dp
        on the screen."""
        keep = px(48, self.s)
        minw, minh = min(max(win["min_size"][0], 1), g[2]), min(max(win["min_size"][1], 1), g[3])
        maxw, maxh = max(self.w, g[2]), max(self.bar, g[3])
        clamp = lambda v, lo, hi: min(max(v, lo), hi)  # noqa: E731
        left, top, right, bottom = g[0], g[1], g[0] + g[2], g[1] + g[3]
        if edges & EDGE_LEFT:
            left = clamp(g[0] + dx, max(right - maxw, min(0, g[0])), min(right - minw, max(self.w - keep, g[0])))
        elif edges & EDGE_RIGHT:
            right = clamp(right + dx, max(left + minw, min(keep, right)), min(left + maxw, max(self.w, right)))
        if edges & EDGE_TOP:
            top = clamp(g[1] + dy, max(bottom - maxh, min(0, g[1])), bottom - minh)
        elif edges & EDGE_BOTTOM:
            bottom = clamp(bottom + dy, top + minh, min(top + maxh, max(self.bar, bottom)))
        return (left, top, right - left, bottom - top)

    def resize_end(self):
        win, self.resize = self.resize, None
        if win and tuple(win["r"]) != tuple(self.grab[2]):
            self.ev("resize %s to (%d, %d) %dx%d" % ((win["name"],) + tuple(win["r"])))

    def ev(self, line):
        self.events.append("desktop: " + line)

    def set_focus(self, win):
        if self.focus is win:
            return
        self.focus = win
        if win:
            self.mru.remove(win)
            self.mru.insert(0, win)
        self.ev("focus %s" % win["name"] if win else "focus none")

    def raise_(self, win):
        if self.z[-1] is not win:
            self.z.remove(win)
            self.z.append(win)
            self.ev("raise %s" % win["name"])

    def part_state(self, win, part):
        if self.drag or self.resize or win["minimised"]:     # 1.5 stage 9: a resize as a drag
            return "normal"
        over = self.hit(self.x, self.y) == (part, win)
        if self.pressed:
            return "pressed" if self.pressed is win and self.pressed_part == part and over else "normal"
        return "hover" if over and not self.left else "normal"

    def state(self, win):
        return self.part_state(win, "close")

    def task_state(self, win):
        if self.drag or self.resize:                    # 1.5 stage 9: a resize as a drag
            return "normal"
        over = self.hit(self.x, self.y) == ("taskbutton", win)
        if self.task_pressed:
            return "pressed" if self.task_pressed is win and over else "normal"
        return "hover" if over and not self.left and not self.pressed and self.pin_pressed < 0 else "normal"

    def task_at(self, x, y):
        """1.5 stage 15f (ui_wm_task_at): the taskbar button at (x, y), or
        -1; 1.6a R4-2c: above the work area's end too (a magnified tile)."""
        for k in range(len(task_slots(self))):
            if self.inside(task_rect(self, k), x, y):
                return k
        return -1

    def pin_states(self):
        """1.5 stage 15f (win_pin_states): the pins' buttons with no window,
        as a window button's state; a line when one with no window changes."""
        at = -1 if self.drag or self.resize else self.task_at(self.x, self.y)
        for k, (p, win) in enumerate(task_slots(self)):
            if p < 0:
                continue
            over = at == k
            if win is not None:
                st = "normal"
            elif self.pin_pressed >= 0:
                st = "pressed" if self.pin_pressed == p and over else "normal"
            elif over and not self.left and not self.pressed and not self.task_pressed:
                st = "hover"
            else:
                st = "normal"
            if st != self.pins[p].get("state", "normal"):
                self.pins[p]["state"] = st
                if win is None:
                    self.ev("taskbar pin %s: %s" % (self.pins[p]["title"].decode("latin-1"), st))

    def set_pins(self, pins):
        """1.5 stage 15f (ui_wm_set_pins): the taskbar's pins (dicts key,
        title, icon), each button normal again; the keyboard's focus kept
        on a button that is still there. 1.6a R4-2c: the fixed pins first
        (src -1), then the owner's pins (at most 9; src: the index given)
        but those with a fixed pin's key; each with its app's colour."""
        self.tip = None
        self.user_pins = list(pins[:9])
        fixed = {p["key"] for p in self.fixed}
        self.pins = [dict(p, state="normal", src=-1) for p in self.fixed]
        self.pins += [{"key": p["key"], "title": p["title"], "icon": p["icon"], "state": "normal", "src": i,
                       "tile": p.get("tile", APP_TILE.get(p["key"]))}
                      for i, p in enumerate(pins[:9]) if p["key"] not in fixed]
        self.pin_pressed = self.pin_open = -1
        n = len(task_slots(self))
        if self.kfocus >= n:
            self.kfocus = n - 1 if n else -1
        self.states()

    def slot_title(self, k):
        """win_slot_title: button k's window's title, else its pin's (bytes)."""
        sl = task_slots(self)
        if k < 0 or k >= len(sl):
            return None
        p, win = sl[k]
        return win["look"][1] if win is not None else self.pins[p]["title"]

    def tip_show(self, k):
        """win_tip_show: button k's tooltip: its title cut with "..." to
        320 dp, 8 dp padding, 28 dp tall, centred over the button, 8 dp
        from the screen's edges and above the taskbar."""
        title, b = self.slot_title(k), task_rect(self, k)
        if title is None or b[2] <= 0:
            return
        shown = tip_fit(title, self.s)
        pad, h = px(8, self.s), px(28, self.s)
        w = text_w(font(self.s, False), shown) + 2 * pad
        self.tip = (self.plate_rect(k, w, h), shown)

    def plate_rect(self, k, w, h):
        """ui_wm_plate_rect (1.6a R4-2c, CHANGED from centred over the
        button and above the taskbar): centred over slot k's tile's rest
        centre, its bottom 8 dp above the tile's largest size; 8 dp from
        the screen's edges."""
        d, i = self.dock(), DOCK_LEAD + k
        rh = d.rest[i]
        top = d.bar_y + _tdiv(d.bar_h - rh, 2) + rh - d.peak[i]
        x = _tdiv(d.cx2[i], 2) - _tdiv(w, 2)
        x = max(min(x, self.w - px(8, self.s) - w), px(8, self.s))
        return (x, top - px(8, self.s) - h, w, h)

    def task_focus(self):
        """ui_wm_task_focus (Super+T): the first button, its tooltip."""
        if not task_slots(self):
            return False
        self.kfocus = -1
        self.task_move(1)
        return True

    def task_move(self, d):
        n = len(task_slots(self))
        if n == 0:
            self.task_unfocus()
            return
        self.kfocus = 0 if self.kfocus < 0 else (self.kfocus + (n - 1 if d < 0 else 1)) % n
        self.ev("taskbar focus %d '%s'" % (self.kfocus, self.slot_title(self.kfocus).decode("latin-1")))
        self.tip_show(self.kfocus)

    def task_unfocus(self):
        if self.kfocus < 0:
            return
        self.kfocus = -1
        self.tip = None
        self.ev("taskbar focus left")

    def task_enter(self):
        """ui_wm_task_enter: Enter on the focused button, as its click."""
        sl, k = task_slots(self), self.kfocus
        self.task_unfocus()
        if 0 <= k < len(sl):
            p, win = sl[k]
            if win is None:
                self.pin_open = p
                self.ev("taskbar pin %s clicked" % self.pins[p]["title"].decode("latin-1"))
            elif not win["minimised"] and self.focus is win:
                self.minimise(win)
            else:
                self.activate(win)
        self.states()

    def take_pin_open(self):
        p, self.pin_open = self.pin_open, -1
        return p

    def states(self):
        for win in self.z:
            for key, part, line in (("close", "close", "close button of %s: %s"),
                                    ("max", "maximise", "maximise button of %s: %s"),
                                    ("min", "minimise", "minimise button of %s: %s")):
                st = self.part_state(win, part)
                if st != win[key]:
                    win[key] = st
                    self.ev(line % (win["name"], st))
            st = self.task_state(win)
            if st != win["task"]:
                win["task"] = st
                self.ev("taskbar button %s: %s" % (win["name"], st))
        self.pin_states()                               # 1.5 stage 15f
        if self.relayout_due:
            self.relayout_due = False
            self.set_pins(self.user_pins)       # 1.6a R4-2c: the owner's pins, as files_app gives them

    def open(self, name, w, h, esc, buttons=None, look=None):
        win = {"name": name, "w": w, "h": h, "esc": esc, "close": "normal", "min": "normal", "max": "normal",
               "task": "normal", "buttons": set(buttons or ()), "minimised": False, "maximised": False,
               "normal": None, "look": look or WINDOW_LOOK.get(name),
               "resizable": name in WINDOW_RESIZABLE, "min_size": (w, h),   # 1.5 stage 9
               "snapped": 0,                                                # 1.5 stage 9b
               # 1.5 stage 15f: the key of the pin its button sits on (an app's name; the Text Viewer's
               # file, set by the caller; files_app.c, desktop.c)
               "pin_key": name if name in ("Files", "Console", "About", "Settings") else None,
               "tile": APP_TILE.get(name),      # 1.6a R4-2c: its tile's colour (desktop.c, files_app.c)
               "header": name in ("Files", "Settings")}     # 1.6a R3: files_app.c's 48 dp header; S4c-2: Settings'
        win["r"] = self.place(w, h)
        self.changes += 1
        self.z.append(win)
        self.order.append(win)
        self.mru.append(win)
        self.ev("open %s at (%d, %d) %dx%d" % ((name,) + win["r"]))
        self.set_focus(win)
        self.relayout_due = True                        # 1.5 stage 15f
        self.states()
        return win

    def top_shown(self):
        return next((x for x in reversed(self.z) if not x["minimised"]), None)

    def close(self, win, why):
        self.z.remove(win)
        self.order.remove(win)
        self.mru.remove(win)
        self.changes += 1                               # 1.5 stage 9b
        if self.pressed is win:
            self.pressed = None
        if self.drag is win:
            self.drag = None
        if self.resize is win:                          # 1.5 stage 9
            self.resize = None
        if self.task_pressed is win:
            self.task_pressed = None
        if self.click_w is win:
            self.click_w = None
        if self.switching and self.target is win:
            self.switching, self.target = False, None
        self.ev("close %s (%s)" % (win["name"], why))
        self.relayout_due = True                        # 1.5 stage 15f
        if self.focus is win:
            self.focus = None
            top = self.top_shown()
            if top:
                self.set_focus(top)
            else:
                self.ev("focus none")

    def minimise(self, win):
        if win["minimised"]:
            return
        win["minimised"] = True
        self.changes += 1                               # 1.5 stage 9b
        if self.drag is win:
            self.drag = None
        if self.resize is win:                          # 1.5 stage 9
            self.resize = None
        if self.pressed is win:
            self.pressed = None
        if self.click_w is win:
            self.click_w = None
        self.ev("minimise %s" % win["name"])
        if self.focus is win:
            self.focus = None
            top = self.top_shown()
            if top:
                self.set_focus(top)
            else:
                self.ev("focus none")

    def activate(self, win):
        """ui_wm_activate: restored (if minimised), raised, focused."""
        if win["minimised"]:
            win["minimised"] = False
            self.changes += 1                           # 1.5 stage 9b
            self.ev("restore %s" % win["name"])
        self.raise_(win)
        self.set_focus(win)
        self.states()

    def toggle_max(self, win):
        if win["minimised"] or "max" not in win["buttons"]:
            return
        if win["maximised"]:
            win["maximised"], win["r"] = False, win["normal"]
        else:
            if not win.get("snapped"):                  # 1.5 stage 9b: a snapped window keeps its kept rectangle
                win["normal"] = win["r"]
            win["snapped"], win["maximised"], win["r"] = 0, True, (0, 0, self.w, self.bar)
        self.changes += 1
        self.ev("%s %s to (%d, %d) %dx%d" % (("maximise" if win["maximised"] else "unmaximise", win["name"])
                                              + tuple(win["r"])))

    # ---- 1.5 stage 9b: snapping and the window shortcuts (ui_window.h) ----

    def half_rect(self, side):
        half = self.w // 2
        return (0, 0, half, self.bar) if side == SNAP_LEFT else (half, 0, self.w - half, self.bar)

    def half_fits(self, win, side):
        h = self.half_rect(side)
        return bool(win.get("resizable")) and h[2] >= win["min_size"][0] and h[3] >= win["min_size"][1]

    def place_win(self, win, r, side):
        win["r"], win["snapped"] = tuple(r), side
        self.changes += 1

    def snap_line(self, win):
        self.ev("snap %s to the %s half (%d, %d) %dx%d" % (
            (win["name"], "left" if win["snapped"] == SNAP_LEFT else "right") + tuple(win["r"])))

    def snap(self, win, side):
        """ui_wm_snap: True if it changed."""
        if win not in self.z or win["minimised"]:
            return False
        if side == 0 or (win["snapped"] and win["snapped"] != side):
            if not win["snapped"]:
                return False
            self.place_win(win, win["normal"], 0)
            self.ev("unsnap %s to (%d, %d) %dx%d" % ((win["name"],) + tuple(win["r"])))
            return True
        if win["snapped"] == side or not self.half_fits(win, side):
            return False
        if not win["maximised"]:
            win["normal"] = win["r"]
        win["maximised"] = False
        self.place_win(win, self.half_rect(side), side)
        self.snap_line(win)
        return True

    def snap_release(self, win, x, y):
        """win_snap_release: a moved drag ended at (x, y)."""
        z = px(4, self.s)
        if y >= self.bar:
            return False
        if y < z:
            if "max" not in win["buttons"]:
                return False
            win["normal"], win["maximised"] = self.grab[2], True
            self.place_win(win, (0, 0, self.w, self.bar), 0)
            self.ev("maximise %s to (%d, %d) %dx%d" % ((win["name"],) + tuple(win["r"])))
            return True
        side = SNAP_LEFT if x < z else SNAP_RIGHT if x >= self.w - z else 0
        if not side or not self.half_fits(win, side):
            return False
        win["normal"] = self.grab[2]
        self.place_win(win, self.half_rect(side), side)
        self.snap_line(win)
        return True

    def drag_away(self, win, x, y):
        """win_drag_away: restored at its kept size under the pointer."""
        r, n = win["r"], win["normal"]
        gx, gy, _ = self.grab
        ox, oy = gx - r[0], gy - r[1]
        nx = x - (ox * n[2] // r[2] if r[2] > 0 else 0)
        to = self.clamp((nx, y - oy, n[2], n[3]))
        was_max = win["maximised"]
        win["maximised"] = False
        self.place_win(win, to, 0)
        self.ev("%s %s to (%d, %d) %dx%d" % (("unmaximise" if was_max else "unsnap", win["name"]) + tuple(to)))
        self.grab, self.dragged_away = (x, y, tuple(to)), True

    def minimise_shown(self):
        out = [w for w in self.z if not w["minimised"] and "min" in w["buttons"]]
        for w in out:
            self.minimise(w)
        return out

    def restore_set(self, wins):
        done = 0
        for w in wins:
            if w in self.z and w["minimised"]:
                self.activate(w)
                done += 1
        return done

    def shortcut(self, sc):
        """ui_wm_shortcut (sc: up, down, left, right, show_desktop,
        minimise_all, restore_all, about, close): its line first, then the
        windows' lines; returns the windows it changed."""
        f = self.focus
        at = len(self.events)
        self.events.append(None)
        n, restored = 0, False
        if sc == "up":
            if f and "max" in f["buttons"] and not f["maximised"]:
                self.toggle_max(f)
                n = 1
        elif sc == "down":
            if f and f["maximised"]:
                self.toggle_max(f)
                n = 1
            elif f and f["snapped"]:
                n = 1 if self.snap(f, 0) else 0
            elif f and "min" in f["buttons"]:
                self.minimise(f)
                n = 1
        elif sc in ("left", "right"):
            if f:
                n = 1 if self.snap(f, SNAP_LEFT if sc == "left" else SNAP_RIGHT) else 0
        elif sc == "show_desktop":
            if self.shown and self.shown["changes"] == self.changes:
                n, kept = self.restore_set(self.shown["set"]), self.shown["focus"]
                if kept is not None and kept in self.z and not kept["minimised"]:
                    self.activate(kept)
                elif kept is None:
                    self.set_focus(None)
                self.shown, restored = None, True
            else:
                kept = f
                wins = self.minimise_shown()
                n = len(wins)
                self.shown = {"set": wins, "focus": kept, "changes": self.changes} if wins else None
        elif sc == "minimise_all":
            self.minall = self.minimise_shown()
            n = len(self.minall)
        elif sc == "restore_all":
            n = self.restore_set(self.minall)
            self.minall = []
        elif sc == "close":
            if f:
                self.close(f, "Alt+F4")
                n = 1
        name, wins = SHORTCUT_NAMES[sc], "window" if n == 1 else "windows"
        if sc == "show_desktop":
            line = "shortcut %s: %d %s %s" % (name, n, wins, "restored" if restored else "minimised")
        elif sc == "minimise_all":
            line = "shortcut %s: %d %s minimised" % (name, n, wins)
        elif sc == "restore_all":
            line = "shortcut %s: %d %s restored" % (name, n, wins)
        elif sc == "about" or n:
            line = "shortcut %s" % name
        else:
            line = "shortcut %s: nothing to do" % name
        self.events[at] = "desktop: " + line
        self.states()
        return n

    def pointer(self, x, y, down=False, up=False, double=False):
        """One packet; `double`: a press the test sends right after a
        click on the same title bar (the kernel's double click, within
        UI_WM_DCLICK_TICKS: tests/qmp_desktop.py keeps other clicks apart)."""
        self.x, self.y = x, y
        if self.drag and (self.drag["maximised"] or self.drag["snapped"]):     # 1.5 stage 9b: dragged away
            z, (gx, gy, _) = px(4, self.s), self.grab
            if abs(x - gx) > z or abs(y - gy) > z:
                self.drag_away(self.drag, x, y)
        if self.drag and not self.drag["maximised"] and not self.drag["snapped"]:
            win, (gx, gy, gr) = self.drag, self.grab
            win["r"] = self.clamp((gr[0] + x - gx, gr[1] + y - gy, gr[2], gr[3]))
        if self.resize:                                 # 1.5 stage 9
            gx, gy, gr = self.grab
            self.resize["r"] = self.resize_rect(self.resize, gr, self.resize_edges, x - gx, y - gy)
        if down and not self.left:
            self.left = True
            part, win = self.hit(x, y)
            dclick = double and self.click_w is win and part == "title"
            self.click_w = None
            self.tip = None
            self.task_unfocus()                         # 1.5 stage 15f: ui_wm_tip_press
            if part == "taskbutton":
                self.task_pressed = win
            elif part == "taskpin":                     # 1.5 stage 15f: a pin's button; opened on the release
                self.pin_pressed = win
            elif part == "desktop":
                self.set_focus(None)
            elif part != "taskbar":
                self.raise_(win)
                self.set_focus(win)
                if part in ("close", "minimise", "maximise"):
                    self.pressed, self.pressed_part = win, part
                elif part == "resize":                  # 1.5 stage 9: the grab band
                    self.resize, self.resize_edges = win, self.edges(win, x, y)
                    self.grab = (x, y, win["r"])
                elif part == "title" and dclick and "max" in win["buttons"]:
                    self.toggle_max(win)
                elif part == "title":
                    self.drag, self.grab = win, (x, y, win["r"])
                    self.dragged_away = False           # 1.5 stage 9b
        if up and self.left:
            self.left = False
            self.resize_end()                           # 1.5 stage 9
            if self.drag:
                win, self.drag = self.drag, None
                # 1.5 stage 9b: a drag that moved may end in a snap zone (no drag line then).
                if tuple(win["r"][:2]) != tuple(self.grab[2][:2]) or self.dragged_away:
                    if not self.snap_release(win, x, y):
                        self.ev("drag %s to (%d, %d) %dx%d" % ((win["name"],) + tuple(win["r"])))
                else:
                    self.click_w = win
            if self.pressed:
                win, part, self.pressed = self.pressed, self.pressed_part, None
                if self.hit(x, y) == (part, win):
                    if part == "close":
                        self.close(win, "the close button")
                    elif part == "minimise":
                        self.minimise(win)
                    else:
                        self.toggle_max(win)
            if self.task_pressed:
                win, self.task_pressed = self.task_pressed, None
                if self.hit(x, y) == ("taskbutton", win):
                    if win["minimised"] or self.focus is not win:
                        self.activate(win)
                    else:
                        self.minimise(win)
            if self.pin_pressed >= 0:                   # 1.5 stage 15f: a pin's button clicked
                p, self.pin_pressed = self.pin_pressed, -1
                sl, k = task_slots(self), self.task_at(x, y)
                if 0 <= k < len(sl) and sl[k][0] == p and sl[k][1] is None and p < len(self.pins):
                    self.pin_open = p
                    self.ev("taskbar pin %s clicked" % self.pins[p]["title"].decode("latin-1"))
        self.states()

    def middle(self, x, y):
        """1.5 stage 8 (ui_wm_middle): the middle button pressed."""
        self.x, self.y = x, y
        part, win = self.hit(x, y)
        if part == "taskbutton":
            self.close(win, "middle click")
        self.states()

    def tip_press(self):
        """1.5 stage 15f (ui_wm_tip_press): a right or middle press
        (desktop.c, after the menus): the tooltip hidden, the keyboard's
        focus left."""
        self.tip = None
        self.task_unfocus()

    def switch_step(self, back):
        n = len(self.mru)
        if n == 0:
            return False
        if not self.switching:
            self.switching, self.switch_i = True, (n - 1 if back else (1 if n > 1 else 0))
        else:
            self.switch_i = (self.switch_i + (n - 1 if back else 1)) % n
        self.target = self.mru[self.switch_i]
        self.ev("switch: %s marked (Alt+Tab)" % self.target["name"])
        return True

    def switch_commit(self):
        if not self.switching:
            return
        win, self.switching, self.target = self.target, False, None
        self.ev("switch: %s chosen (Alt released)" % win["name"])
        self.activate(win)

    def switch_cancel(self):
        if not self.switching:
            return
        self.switching, self.target = False, None
        self.ev("switch: cancelled (Esc)")

    def task_view(self):
        """The taskbar buttons as task_buttons() draws them (1.6a R4-2c:
        the tile's colour the window's, else its pin's)."""
        out = []
        for k, (pin, win) in enumerate(task_slots(self)):        # 1.5 stage 15f: the pins first
            tile = None
            if win is not None:
                ic, title = win["look"]
                state = win["task"]
                tile = win.get("tile")
            if pin >= 0:
                ic, title = self.pins[pin]["icon"], self.pins[pin]["title"]
                tile = tile or self.pins[pin].get("tile")
                if win is None:
                    state = self.pins[pin].get("state", "normal")
            out.append({"r": task_rect(self, k), "icon": ic, "title": title, "state": state, "tile": tile,
                        "window": win is not None, "focused": win is not None and self.focus is win,
                        "minimised": win is not None and win["minimised"],
                        "target": self.switching and win is not None and self.target is win,
                        "kfocus": self.kfocus == k})
        return out

    def cancel(self):
        """1.3 stage 5 (ui_wm_cancel): a held left button let go, nothing
        closed: a drag ends where it is, the close button not pressed."""
        if not self.left:
            return
        self.left = False
        self.resize_end()                               # 1.5 stage 9
        if self.drag:
            win, self.drag = self.drag, None
            if win["r"][:2] != self.grab[2][:2]:
                self.ev("drag %s to (%d, %d) %dx%d" % ((win["name"],) + win["r"]))
        self.pressed = None
        self.task_pressed = None
        self.pin_pressed = -1                           # 1.5 stage 15f
        self.click_w = None
        self.states()

    def esc(self):
        win = self.focus
        if not win or not win["esc"]:
            return False
        self.close(win, "Esc")
        self.states()
        return True

    def open_console(self, console_size):
        """1.6 stage 2 (desktop.c's desk_console_key: ui_wm_open): the
        Console window opened, or shown again (raised and focused). Returns
        "opened" if the window was not open, else "showed" (the kernel's
        "Desktop:" line says "showed" also when the console's session ran
        before: checked from the serial log, not modelled)."""
        con = next((w for w in self.z if w["name"] == "Console"), None)
        if con is None:
            self.open("Console", console_size[0], console_size[1], False, WINDOW_BUTTONS["Console"])
            return "opened"
        self.activate(con)
        return "showed"

    def key(self, console_size, pressed=True, esc=False):
        """1.3 stage 4b (ui_wm_key): one key event; "opened" (no window
        focused, a press: the Console window opened, or raised, and focused;
        not typed), "console" (the Console window focused: the console's) or
        "taken" (nothing more; Esc pressed closes a focused window that
        closes on Esc). 1.6 stage 2: desktop.c calls it only with a window
        focused (deskkeys_route); with none, a key reaches the desktop's
        icons and opens nothing ("taken"); Ctrl+Alt+T opens the Console
        window (open_console)."""
        if self.focus is None:
            return "taken"
        if self.focus["name"] == "Console":
            return "console"
        if pressed and esc:
            self.esc()
        return "taken"


def wm_shown(wm, values, grid=None):
    """1.5 stage 8: the windows to draw (desktop_windows' list), bottom to
    top, minimised ones left out: a dict r, active, close, values, extra
    (window()'s), and grid for the Console window."""
    shown = []
    for z in wm.z:
        if z["minimised"]:
            continue
        one = {"name": z["name"], "r": z["r"], "active": z is wm.focus, "close": z["close"], "values": values,
               "extra": {"buttons": z["buttons"], "min": z["min"], "max": z["max"], "maximised": z["maximised"],
                         "size": (z["w"], z["h"]), "resizable": z.get("resizable", False),
                         "fx": True}}                       # 1.6a R3: the v0.3 frame on every window
        if z["name"] == "Console":
            one["grid"] = grid() if callable(grid) else grid
        shown.append(one)
    return shown

def scene_windows(scr, tok, s, close="normal"):
    """tests/desktopdump.c's window scenes: two About windows on bg.deep,
    placed by the rules (the second where the first's place was taken),
    the first inactive, the second active with its close button in state
    `close`."""
    wm = WM(scr.w, scr.h, s)
    w, h = about_size(s)
    a, b = wm.open("About", w, h, True), wm.open("About", w, h, True)
    values = about_values(s, b"1.3", DUMP_LOADER, DUMP_DISPLAY, b"127 MB")
    about_window(scr, tok, s, a["r"], False, "normal", values)
    about_window(scr, tok, s, b["r"], True, close, values)
    return "close %s; the windows at (%d, %d) and (%d, %d), %dx%d; the boot loader's value %r" % (
        close, a["r"][0], a["r"][1], b["r"][0], b["r"][1], w, h, values[1].decode("latin-1"))


# 1.6a R3 (decision Q1): translucent windows, "wallpaper only" (ui_window.h,
# UI_WINDOW_SEE_A). Each window, once drawn, has every pixel inside its
# smooth shape that is exactly surface.window or surface.side mixed over the
# background cache (the wallpaper and its faint logo, without the icons) by
# 184/256 (0.72); text, icons, lines and the frame's arc stay as drawn.
# Without the cache every window is opaque; 1.6a R4 (the owner's decision
# Q7): a dragged window stays translucent.
WINDOW_SEE_A = 184
RADIUS_WINDOW = 14                     # ui_metrics.h UI_RADIUS_WINDOW
_see_mix = {}
# 1.6a R4-2 (R-11): the strengths (ui_window.h UI_GLASS_*), one for every
# translucent surface; the kernel logs it ("Desktop: glass Medium (184/256)").
GLASS = {"Subtle": 220, "Medium": WINDOW_SEE_A, "Strong": 160}


class Frost:
    """1.6a R4-2 (R-11; kernel/display/ui_frost.h, the same rules): the
    wallpaper's frosted copy, from wall (bytes, w x h, 3 per pixel, red
    first) at cell size s pixels (a cell is 4 dp): the cells' rounded means
    (the screen's last cells of their real pixels only), three passes of an
    11-wide box (rows, then columns; the ends repeated; rounded means),
    saturation 140 %, then bilinear back to pixels, row by row on demand
    (row(y): the row's bytes, 3 per pixel)."""

    def __init__(self, wall, w, h, s):
        cw, ch = (w + s - 1) // s, (h + s - 1) // s
        self.w, self.h, self.s, self.cw, self.ch = w, h, s, cw, ch
        sums = [[0] * (cw * ch) for _ in range(3)]
        for y in range(h):
            base = (y // s) * cw
            row = wall[y * w * 3:(y + 1) * w * 3]
            for k in range(3):
                ch_ = row[k::3]
                acc = sums[k]
                for cx in range(cw):
                    acc[base + cx] += sum(ch_[cx * s:cx * s + s])
        cells = []
        for k in range(3):
            out = []
            for cy in range(ch):
                ny = min(h, cy * s + s) - cy * s
                for cx in range(cw):
                    n = (min(w, cx * s + s) - cx * s) * ny
                    out.append((sums[k][cy * cw + cx] + n // 2) // n)
            cells.append(out)
        for _ in range(3):
            for k in range(3):
                c = cells[k]
                for cy in range(ch):
                    c[cy * cw:(cy + 1) * cw] = Frost._box(c[cy * cw:(cy + 1) * cw])
                for cx in range(cw):
                    c[cx::cw] = Frost._box(c[cx::cw])
        r, g, b = cells
        for i in range(cw * ch):
            lum = 213 * r[i] + 715 * g[i] + 72 * b[i]
            r[i], g[i], b[i] = (min(255, max(0, (1000 * v * 1400 - 400 * lum + 500000) // 1000000))
                                for v in (r[i], g[i], b[i]))
        self.cells = cells
        self.cols = [Frost._axis(x, s, cw) for x in range(w)]
        self.rows = {}

    @staticmethod
    def _box(line):
        n, out = len(line), []
        if n < 6:                       # short lines: each window summed one by one
            return [(sum(line[min(n - 1, max(0, j))] for j in range(i - 5, i + 6)) + 5) // 11 for i in range(n)]
        t = line[0] * 5 + sum(line[0:6])        # cells -5..5 of cell 0, the end repeated
        for i in range(n):
            out.append((t + 5) // 11)
            t += line[min(n - 1, i + 6)] - line[max(0, i - 5)]
        return out

    @staticmethod
    def _axis(x, s, n):
        num = 2 * x + 1 - s
        if num <= 0:
            return 0, 0
        i = num // (2 * s)
        if i >= n - 1:
            return n - 1, 0
        return i, (num - 2 * s * i) * 256 // (2 * s)

    def row(self, y):
        got = self.rows.get(y)
        if got is not None:
            return got
        i, fy = Frost._axis(y, self.s, self.ch)
        i2, cw = min(self.ch - 1, i + 1), self.cw
        v = [[c[i * cw + j] * (256 - fy) + c[i2 * cw + j] * fy for j in range(cw)] for c in self.cells]
        out = bytearray(self.w * 3)
        for x, (j, fx) in enumerate(self.cols):
            j2 = min(cw - 1, j + 1)
            for k in range(3):
                out[x * 3 + k] = (v[k][j] * (256 - fx) + v[k][j2] * fx + 32768) >> 16
        got = bytes(out)
        if len(self.rows) > 4096:
            self.rows.clear()
        self.rows[y] = got
        return got


_frosts = {}


def frost_of(w, h):
    """The frosted copy of the w x h desktop's wallpaper (desktop_base's
    background), built once per size (the cell size: scale_of's step)."""
    if (w, h) not in _frosts:
        desktop_base(w, h)
        _frosts[(w, h)] = Frost(_backgrounds[(w, h)], w, h, px(4, scale_of(w, h)))
    return _frosts[(w, h)]


def see_through(scr, tok, s, r, wall, alpha=WINDOW_SEE_A):
    """ui_window_see_through: r's window over wall (bytes, the screen's
    size, 3 per pixel), as the kernel does after drawing it. 1.6a R4-2:
    wall may be a Frost (its rows), and alpha the glass strength
    (ui_window_see_through_bd)."""
    k = meet(scr.clip, r)
    if k is None or wall is None:
        return
    win, side = rgb3(tok["surface.window"]), rgb3(tok["surface.side"])
    R = radius_of(r, px(RADIUS_WINDOW, s))
    rows = wall.row if isinstance(wall, Frost) else None
    pix, W, memo = scr.pix, scr.w, _see_mix.setdefault(alpha, {})
    if len(memo) > 1 << 16:
        memo.clear()
    for y in range(k[1], k[1] + k[3]):
        j = y - r[1] if y < r[1] + R else r[1] + r[3] - 1 - y if y >= r[1] + r[3] - R else -1
        o = (y * W + k[0]) * 3
        wrow, wo = (rows(y), k[0] * 3) if rows else (wall, o)
        for x in range(k[0], k[0] + k[2]):
            p = pix[o:o + 3]
            if p == win or p == side:
                i = x - r[0] if x < r[0] + R else r[0] + r[2] - 1 - x if x >= r[0] + r[2] - R else -1
                if j < 0 or i < 0 or corner_cov(R, i, j) >= 256:
                    key = bytes(wrow[wo:wo + 3]) + bytes(p)
                    v = memo.get(key)
                    if v is None:
                        v = rgb3(mix(key[0] << 16 | key[1] << 8 | key[2], key[3] << 16 | key[4] << 8 | key[5],
                                     alpha))
                        memo[key] = v
                    pix[o:o + 3] = v
            o += 3
            wo += 3


def desktop_windows(w, h, clock, windows, shell=None, desk=None, desk_dialog=None, see=True, alpha=WINDOW_SEE_A,
                    frost=True):
    """The desktop (desktop()) with windows on it, bottom to top: each a
    dict r, active, close, values (the About window, the only one in 4a);
    1.3 stage 4b: a dict with a "grid" (shadow_grid's) is a Console window.
    1.3 stage 5: shell (Menus.view()): the M button's state, then an open
    menu and the dialog above everything. 1.5 stage 15b: desk, the
    desktop's icons (desk_view's; None: the default); desk_dialog, the
    desktop's dialog (desk_dialog_new's), above everything else.
    1.6a R3: see, the background cache present (the kernel's "background
    not cached" line absent): each window is translucent (see_through);
    1.6a R4 (the owner's decision Q7): dragged ones too. 1.6a R4-2 (R-11):
    over the wallpaper's frosted copy (frost_of; frost False: the kernel's
    "frosted copy off" line, the plain wallpaper) at alpha (the kernel's
    "Desktop: glass" strength; see False with glass=off)."""
    tok = colours()
    s = scale_of(w, h)
    backdrop = (frost_of(w, h) if frost else _backgrounds.get((w, h))) if see else None
    scr = Screen(w, h, tok["bg.deep"])
    scr.pix = bytearray(desktop_base(w, h, desk))
    for win in windows:
        if win.get("files") is not None:                            # 1.5 stage 12
            files_window(scr, tok, s, win["r"], win["active"], win["close"], win["files"], win.get("extra"))
        elif win.get("viewer") is not None:
            viewer_window(scr, tok, s, win["r"], win["active"], win["close"], win["viewer"]["title"],
                          win["viewer"], win.get("extra"))
        elif win.get("grid") is not None:
            console_window(scr, tok, s, win["r"], win["active"], win["close"], win["grid"], win.get("extra"))
        elif win.get("settings") is not None:                       # 1.6a S4c-2
            settings_window(scr, tok, s, win["r"], win["active"], win["close"], win["settings"], win.get("extra"))
        else:
            about_window(scr, tok, s, win["r"], win["active"], win["close"], win["values"], win.get("extra"))
        if see:                                                     # 1.6a R3 (decision Q1); R4 (Q7)
            see_through(scr, tok, s, win["r"], backdrop if backdrop is not None else _backgrounds[(w, h)],
                        alpha)                                      # 1.6a R4-2: the frosted copy
    # 1.6a R1: the taskbar once, above the windows (translucent). 1.6a
    # R4-2c: over the windows' backdrop at their strength (none: translucent
    # over what is under it); the tiles (with no shell: the fixed ones).
    L = shell.get("dock") if shell is not None else None
    if L is None:
        wm = WM(w, h, s)
        L, task = wm.dock_layout(), wm.task_view()
    else:
        task = shell.get("task", [])
    # 1.6a R4-3: the App grid over the windows, under the taskbar (desktop.c's desk_appgrid_layer): over the
    # backdrop; with none the wallpaper drawn first and dimmed in place.
    if shell is not None and shell.get("grid") is not None:
        if backdrop is None:
            scr.pix = bytearray(_backgrounds[(w, h)])
        agrid_draw(scr, tok, shell["grid"], backdrop)
    taskbar(scr, tok, clock, shell["m"] if shell is not None else "normal", L=L, backdrop=backdrop, glass=alpha,
            apps=shell.get("apps", "normal") if shell is not None else "normal")
    task_buttons(scr, tok, s, task)                                 # 1.5 stage 8
    if shell is not None:
        if shell.get("tip") is not None:                # 1.5 stage 15f: under the menus
            task_tip(scr, tok, s, *shell["tip"])
        # 1.6a R4-3 (R-11): the M panel over the windows' backdrop at their strength; opaque with none
        # (glass off, or no background cache: desktop.c's overlay).
        pg = (backdrop, alpha) if backdrop is not None else (None, 256)
        if shell.get("panel") is not None:              # 1.5 stage 15e: the panel under a tile's menu
            menu_draw(scr, tok, shell["panel"], *pg)
        if shell.get("parent") is not None:             # 1.6a D2: the menu whose child is open
            menu_draw(scr, tok, shell["parent"], *pg)
        if shell["menu"] is not None:
            menu_draw(scr, tok, shell["menu"], *pg)
        if shell["dialog"] is not None:
            dialog_draw(scr, tok, s, shell["dialog"])
    if desk_dialog is not None:
        desk_dialog_draw(scr, tok, s, desk_dialog)
    return bytes(scr.pix)


def scene_console(scr, tok, s, kind):
    """tests/desktopdump.c's Console window scenes on bg.deep, the window
    placed by the rules with DUMP_GRID in it: console (active), console_inactive,
    console_about (the Console window, then an About window opened over it:
    the Console window inactive, the About window active, overlapping it)."""
    wm = WM(scr.w, scr.h, s)
    cw, chh = console_size(s)
    c = wm.open("Console", cw, chh, False)
    grid = dump_grid()
    if kind == "sel":                   # 1.5 stage 15d: console_sel, cells 85 .. 1289 reversed
        grid = tuple(grid) + ((85, 1290),)
        kind = "active"
    if kind != "about":
        console_window(scr, tok, s, c["r"], kind == "active", "normal", grid)
        return "%s; the window at (%d, %d), %dx%d" % (kind, c["r"][0], c["r"][1], cw, chh)
    aw, ah = about_size(s)
    a = wm.open("About", aw, ah, True)
    values = about_values(s, b"1.3", DUMP_LOADER, DUMP_DISPLAY, b"127 MB")
    console_window(scr, tok, s, c["r"], False, "normal", grid)
    about_window(scr, tok, s, a["r"], True, "normal", values)
    return "the Console window at (%d, %d), %dx%d, under the About window at (%d, %d)" % (
        c["r"][0], c["r"][1], cw, chh, a["r"][0], a["r"][1])


# ---- 1.5 stage 8: the title-bar buttons and the taskbar's window buttons ----

def scene_chrome(scr, tok, s, variant):
    """tests/desktopdump.c's chrome scenes: chrome (the Console window,
    minimise only, then an About window over it, minimise and maximise,
    every button normal), chrome_hover (About's minimise on hover, its
    maximise pressed, the Console window's minimise on hover), chrome_max
    (an About window alone, maximised)."""
    wm = WM(scr.w, scr.h, s)
    c = None
    if variant != "max":
        cw, chh = console_size(s)
        c = wm.open("Console", cw, chh, False, WINDOW_BUTTONS["Console"])
    aw, ah = about_size(s)
    a = wm.open("About", aw, ah, True, WINDOW_BUTTONS["About"])
    if variant == "hover":
        a["min"], a["max"], c["min"] = "hover", "pressed", "hover"
    elif variant == "max":
        wm.toggle_max(a)
    values = about_values(s, b"1.3", DUMP_LOADER, DUMP_DISPLAY, b"127 MB")
    for win in wm_shown(wm, values, dump_grid()):
        if win.get("grid") is not None:
            console_window(scr, tok, s, win["r"], win["active"], "normal", win["grid"], win["extra"])
        else:
            about_window(scr, tok, s, win["r"], win["active"], "normal", values, win["extra"])
    return "%s; the About window at (%d, %d) %dx%d" % ((variant,) + a["r"])


TASK_SCENE = [(ABOUT_TITLE, "about"), (b"Console", "console"), (b"A title much longer than its button", "calculator"),
              (b"Power", "power"), (b"Restart", "restart"), (b"Close", "close")]


def scene_taskbuttons(scr, tok, s):
    """tests/desktopdump.c's taskbuttons scene: the taskbar with six window
    buttons: focused, hover, pressed, minimised, the Alt+Tab ring, normal;
    1.6a R4-2c (CHANGED): the dock's tiles, none magnified (switching)."""
    wm = WM(scr.w, scr.h, s, fixed=False)
    wins = [wm.open(t.decode(), 100, 100, False, None, (ic, t)) for t, ic in TASK_SCENE]
    for win in wins:
        win["tile"] = None              # desktopdump.c's windows give no colour
    wm.activate(wins[0])
    wins[1]["task"], wins[2]["task"] = "hover", "pressed"
    wm.minimise(wins[3])
    wm.switching, wm.target = True, wins[4]
    taskbar(scr, tok, FIXED_CLOCK, L=wm.dock_layout())
    task_buttons(scr, tok, s, wm.task_view())
    r = task_rect(wm, 0)
    return "six tiles %dx%d from (%d, %d)" % (r[2], r[3], r[0], r[1])


TASK_GLASS_SCENES = {"taskglass_subtle": "Subtle", "taskglass_medium": "Medium", "taskglass_strong": "Strong"}


def scene_taskglass(scr, tok, s, name):
    """tests/desktopdump.c's scene_taskglass (1.6a R4-2c): the Glow, its
    frosted copy (Frost, cells 4 dp), the bar over it at the scene's
    strength, Files' and Console's fixed tiles, About open, the pointer
    resting on Console's tile (magnified) and its name plate."""
    scene_background(scr, tok, s)
    frost = Frost(bytes(scr.pix), scr.w, scr.h, px(4, s))
    wm = WM(scr.w, scr.h, s)
    wm.open("About", 100, 100, False, None, ("about", ABOUT_TITLE))
    wm.x, wm.y = dock_rest_point(wm, 1)
    b = task_rect(wm, 1)
    wm.pointer(b[0] + _tdiv(b[2], 2), b[1] + _tdiv(b[3], 2))
    wm.tip_show(1)
    glass = GLASS[TASK_GLASS_SCENES[name]]
    L = taskbar(scr, tok, FIXED_CLOCK, L=wm.dock_layout(), backdrop=frost, glass=glass)
    task_buttons(scr, tok, s, wm.task_view())
    task_tip(scr, tok, s, *wm.tip)
    d = L["dock"]
    return "the bar (%d, %d) %dx%d over the frosted copy at %d/256, the hot tile %dx%d at (%d, %d), the plate at " \
        "(%d, %d) %dx%d" % (d.bar + (glass,) + (b[2], b[3], b[0], b[1]) + wm.tip[0])


def dock_rest_point(wm, k):
    """The centre of slot k's tile at rest (desktopdump.c's dump_dock's
    pointer)."""
    r = layout(wm.w, wm.h, len(task_slots(wm)), -1)["dock"].item[DOCK_LEAD + k]
    return r[0] + _tdiv(r[2], 2), r[1] + _tdiv(r[3], 2)


# 1.5 stage 15f (note (17)(e)): tests/desktopdump.c's scene_taskpins: the
# taskbar's pins (key, title, icon) and its windows (name, title, icon).
TASK_PINS = [("Files", b"Files", "folder"), ("/home/user/Documents", b"Documents", "documents"),
             ("/home/user/Desktop/notes.txt", b"notes.txt", "textfile"), ("Console", b"Console", "console")]
TASK_PIN_WINDOWS = [("Files", b"Files", "folder"), ("Console", b"Console", "console"), ("About", ABOUT_TITLE, "about"),
                    ("Long", b"A title much longer than its button, cut in the tooltip", "calculator")]
TASK_PIN_SCENES = ("taskpins", "tasktip", "taskfocus")


def scene_taskpins(scr, tok, s, name):
    """tests/desktopdump.c's scene_taskpins: four pins, Files on its pin
    (focused), Console on its pin (minimised), About and a long title
    after them; taskpins: the Documents pin on hover, notes.txt's pressed;
    tasktip: the pointer resting on the long title's button, its tooltip;
    taskfocus: Super+T and Right twice (the ring and the tooltip on
    notes.txt's pin). 1.6a R4-2c (CHANGED): the dock's tiles in the apps'
    colours, the hovered or focused one magnified, the plate at once."""
    wm = WM(scr.w, scr.h, s, fixed=False)
    wm.set_pins([{"key": k, "title": t, "icon": ic} for k, t, ic in TASK_PINS])
    wins = [wm.open(n, 100, 100, False, None, (ic, t)) for n, t, ic in TASK_PIN_WINDOWS]
    wm.minimise(wins[1])
    wm.activate(wins[0])
    if name == "taskpins":
        wm.pins[1]["state"], wm.pins[2]["state"] = "hover", "pressed"
        wm.x, wm.y = dock_rest_point(wm, 1)
    elif name == "tasktip":
        wm.x, wm.y = dock_rest_point(wm, 5)
        b = task_rect(wm, 5)
        wm.pointer(b[0] + b[2] // 2, b[1] + b[3] // 2)
        wm.tip_show(5)
    else:
        wm.task_focus()
        wm.task_move(1)
        wm.task_move(1)
    taskbar(scr, tok, FIXED_CLOCK, L=wm.dock_layout())
    task_buttons(scr, tok, s, wm.task_view())
    if wm.tip is not None:
        task_tip(scr, tok, s, *wm.tip)
    r = task_rect(wm, 0)
    out = "six tiles, the first %dx%d at (%d, %d)" % (r[2], r[3], r[0], r[1])
    if wm.tip is not None:
        out += ", the tooltip %r at (%d, %d) %dx%d" % ((wm.tip[1],) + wm.tip[0])
    return out


# ---- 1.5 stage 10: the text field, the list and grid views, the scroll
# bar (kernel/display/ui_textfield.h, ui_list.h; the Design Guide,
# section 13) ----

FIELD_MAX = 255
LIST_TEXT_MAX = FIELD_MAX + 1


def shown_name(b):
    """ui_name_shown: each byte outside printable ASCII as '?'."""
    return bytes(c if 0x20 <= c <= 0x7E else 0x3F for c in b[:LIST_TEXT_MAX - 1])


class Field:
    def __init__(self, text):
        self.buf = bytes(text[:FIELD_MAX])
        self.pos, self.first = len(self.buf), 0
        self.sel = False                # 1.5 stage 13: the whole text selected
        self.anchor = None              # 1.5 stage 15d: the selection's other end (None: the whole text)


def field_selection(t):
    """ui_textfield_selection (1.5 stage 15d): the selected bytes [a, b), or None."""
    if not getattr(t, "sel", False):
        return None
    an = getattr(t, "anchor", None)
    an = 0 if an is None else min(an, len(t.buf))
    if an == t.pos:
        return None
    return (min(an, t.pos), max(an, t.pos))


def field_cols(r, s, f):
    room = r[2] - 2 * px(8, s)
    return room // fwidth(f) if room > 0 else 0


def field_shown(t, start):
    """tf_shown: the field's bytes from start ('?' outside 0x20-0x7E)."""
    return bytes(c if 0x20 <= c <= 0x7E else 0x3F for c in t.buf[start:])


def field_fit_font(t, r, s, f):
    """ui_textfield_fit_font (1.6a R2): a bitmap font's cells as before;
    the interface font: the bytes up to the cursor in view in the room less
    the cursor's 2 dp, and no room left unused at the end."""
    if not isinstance(f, UIFace):
        field_fit(t, field_cols(r, s, f))
        return
    room = r[2] - 2 * px(8, s) - px(2, s)
    if t.pos < t.first:
        t.first = t.pos
    while t.first < t.pos and text_w(f, field_shown(t, t.first), t.pos - t.first) > room:
        t.first += 1
    while t.first > 0 and text_w(f, field_shown(t, t.first - 1)) <= room:
        t.first -= 1


def field_hit(t, r, s, f, x):
    """ui_textfield_click's and _drag's place: first + the boundary nearest x."""
    return min(t.first + text_hit(f, field_shown(t, t.first), x - r[0] - px(8, s)), len(t.buf))


def field_under(t, r, s, f, x):
    """ui_textfield_word's byte: first + the byte under x."""
    return t.first + text_under(f, field_shown(t, t.first), x - r[0] - px(8, s))


def field_fit(t, cols):
    k = max(cols, 1)
    if t.pos < t.first:
        t.first = t.pos
    elif t.pos - t.first > k - 1:
        t.first = t.pos - (k - 1)
    if t.first > 0 and len(t.buf) - t.first < k - 1:
        t.first = max(0, len(t.buf) - (k - 1))


def field_draw(scr, tok, t, r, s, focused):
    f = font(s, False)
    R = px(4, s)
    fill_round(scr, r, R, 15, tok["surface"])
    frame_round(scr, r, R, px(2, s) if focused else px(1, s), 15, tok["accent"] if focused else tok["text.muted"])
    fh = fheight(f)
    tx, ty = r[0] + px(8, s), r[1] + (r[3] - fh) // 2
    every = field_shown(t, t.first)     # 1.6a R2: the bytes that fit, measured
    shown = every[:text_fits(f, every, r[2] - 2 * px(8, s))]
    sel = field_selection(t)
    n = len(shown)
    s0 = max(sel[0] - t.first, 0) if sel else 0
    s1 = min(sel[1] - t.first, n) if sel else 0
    if sel and n and s0 == 0 and s1 == n:
        # 1.5 stage 13 (15d: every byte shown selected): the selected bytes on accent, in text.on.accent; no cursor.
        keep = scr.clip
        scr.clip = meet(keep, inflate(r, -px(2, s)))
        if scr.clip is not None:
            fill(scr, (tx, ty, text_w(f, shown), fh), tok["accent"])
        scr.clip = keep
        text(scr, f, tx, ty, shown, tok["text.on.accent"])
        return
    text(scr, f, tx, ty, shown, tok["text"])
    if sel and s1 > s0:
        # 1.5 stage 15d: a part selected: its bytes shown on the accent box, in text.on.accent.
        keep = scr.clip
        scr.clip = meet(keep, inflate(r, -px(2, s)))
        if scr.clip is not None:
            x0, x1 = text_x(f, shown, s0), text_x(f, shown, s1)
            box = (tx + x0, ty, x1 - x0, fh)
            fill(scr, box, tok["accent"])
            # 1.6a R2: every byte shown drawn again at tx, clipped to the box.
            scr.clip = meet(scr.clip, box)
            if scr.clip is not None:
                text(scr, f, tx, ty, shown, tok["text.on.accent"])
        scr.clip = keep
        return
    if sel and n:
        return                          # a selection not shown: no cursor
    if focused:
        keep = scr.clip
        scr.clip = meet(keep, inflate(r, -px(2, s)))
        if scr.clip is not None:
            k = t.pos - t.first
            fill(scr, (tx + (k * fwidth(f) if k <= 0 else text_x(f, every, k)), ty, px(2, s), fh), tok["text"])
        scr.clip = keep


def scrollbar_thumb(sb, lines, page, top, s):
    pad = px(4, s)
    L = sb[3] - 2 * pad
    if page == 0 or lines <= page or L <= 0:
        return None
    maxtop = lines - page
    T = min(max(L * page // lines, px(24, s)), L)
    off = (L - T) * min(top, maxtop) // maxtop
    w = px(8, s)
    return (sb[0] + (sb[2] - w) // 2, sb[1] + pad + off, w, T)


def scrollbar_draw(scr, tok, sb, lines, page, top, state, s):
    th = scrollbar_thumb(sb, lines, page, top, s)
    if th:
        fill_round(scr, th, px(4, s), 15, tok["text.muted"] if state == "normal" else tok["text"])


LIST_CELL_H, LIST_ICON, LIST_LABEL, LIST_CUT_A = 96, 52, 66, 77     # 1.6a R3 (ui_list.c): 88, 48, 64 before


def item_cut(it):
    """1.6a R3: an item's cut flag (a seventh element; absent: not cut)."""
    return len(it) > 6 and bool(it[6])


class ListView:
    """struct ui_list: items are [name, size, type, modified, icon, selected]
    (1.6a R3: and cut, optional)."""

    def __init__(self, view, items, titles, r, s):
        self.view, self.items, self.titles, self.r, self.s = view, items, titles, r, s
        self.top = self.cursor = self.anchor = 0
        self.ring, self.sb = False, "normal"
        self.wide = False               # 1.5 stage 13: three columns (the Trash view)
        self.drop = -1                  # 1.5 stage 14b: the drop target item

    def body(self):
        s, r = self.s, self.r
        hd = px(28, s) if self.view == "list" else 0
        return (r[0], r[1] + hd, max(r[2] - px(24, s), 0), max(r[3] - hd, 0))

    def sb_rect(self):
        b, w = self.body(), px(24, self.s)
        return (self.r[0] + self.r[2] - w, b[1], w, b[3])

    def columns(self):
        return 1 if self.view == "list" else max(1, self.body()[2] // px(96, self.s))

    def lines(self):
        c = self.columns()
        return (len(self.items) + c - 1) // c

    def page(self):
        step, h = px(28 if self.view == "list" else LIST_CELL_H, self.s), self.body()[3]
        return h // step if step > 0 and h > 0 else 0

    def item_rect(self, i):
        s, b, cols = self.s, self.body(), self.columns()
        line = i // cols - self.top
        if self.view == "list":
            rh = px(28, s)
            return (b[0], b[1] + line * rh, b[2], rh)
        cw, ch = px(96, s), px(LIST_CELL_H, s)
        return (b[0] + (i % cols) * cw, b[1] + line * ch, cw, ch)


def list_text(scr, f, x, y, room, t, c, right):
    if t is None:
        return
    cut = fit(f, shown_name(t), max(room, 0), LIST_TEXT_MAX)
    text(scr, f, x - text_w(f, cut) if right else x, y, cut, c)


def list_marks(scr, tok, lv, i, r):
    s = lv.s
    g, in4, grid = px(2, s), px(4, s), lv.view == "grid"
    shape = inflate(r, -g) if grid else r
    if lv.items[i][5]:                  # 1.6a R3: cell.sel (surface.active before)
        if grid:
            fill_round(scr, shape, in4, 15, tok["cell.sel"])
            bar = (shape[0] + in4, shape[1] + shape[3] - in4, shape[2] - 2 * in4, g)
        else:
            fill(scr, r, tok["cell.sel"])
            bar = (r[0], r[1] + in4, g, r[3] - 2 * in4)
        fill(scr, bar, tok["accent"])
    if lv.ring and i == lv.cursor:
        ring = shape if grid else (r[0] + g, r[1], r[2] - 2 * g, r[3])
        frame_round(scr, ring, in4, g, 15, tok["accent"])
    if lv.drop == i:                    # 1.5 stage 14b: the drop target
        if grid:
            fill_round(scr, shape, in4, 15, tok["surface.hover"])
        else:
            fill(scr, shape, tok["surface.hover"])
        frame_round(scr, shape, in4, px(1, s), 15, tok["accent"])


def list_icon(scr, tok, lv, i, x, y, ip):
    """1.6a R3 (ui_list.c's list_icon): the icon in text; a cut item's box
    then mixed towards the colour under it by LIST_CUT_A."""
    it = lv.items[i]
    if it[4] is None:
        return
    icon(scr, it[4], x, y, ip, tok["text"])
    if item_cut(it):
        under = "surface.hover" if lv.drop == i else "cell.sel" if it[5] else "surface.window"
        fill_alpha(scr, (x, y, ip, ip), tok[under], LIST_CUT_A)


def list_content_y(lv, y):
    """1.5 stage 14b: ui_list_content_y."""
    return y - lv.body()[1] + lv.top * px(28 if lv.view == "list" else LIST_CELL_H, lv.s)


def list_band(lv, ax, ay, bx, by, base=None, add=False):
    """1.5 stage 14b: ui_list_band: each item selected if its row or cell
    (content pixels) overlaps the band (x clamped to the body), or with add
    if base[i]."""
    s, b, grid = lv.s, lv.body(), lv.view == "grid"
    cols, step, cw = lv.columns(), px(LIST_CELL_H if grid else 28, s), px(96, s)
    x0, x1 = max(min(ax, bx), b[0]), min(max(ax, bx) + 1, b[0] + b[2])
    y0, y1 = min(ay, by), max(ay, by) + 1
    for i, it in enumerate(lv.items):
        line = i // cols
        iy0, iy1 = line * step, line * step + step
        ix0 = b[0] + (i % cols) * cw if grid else b[0]
        ix1 = ix0 + cw if grid else b[0] + b[2]
        hit = x0 < x1 and ix0 < x1 and x0 < ix1 and iy0 < y1 and y0 < iy1
        it[5] = hit or bool(add and base and base[i])


def list_band_rect(lv, ax, ay, bx, by):
    """1.5 stage 14b: ui_list_band_rect (the band on the screen)."""
    base = lv.body()[1] - lv.top * px(28 if lv.view == "list" else LIST_CELL_H, lv.s)
    x0, x1 = min(ax, bx), max(ax, bx) + 1
    y0, y1 = min(ay, by) + base, max(ay, by) + 1 + base
    return (x0, y0, x1 - x0, y1 - y0)


LIST_NAME_MIN = 120                     # ui_list.c LIST_NAME_MIN_DP (1.6a R3)


def list_cols(lv):
    """ui_list_details_cols (1.6a R3, the owner's decision: a narrow list
    hides columns): (xs, x3, xm, size, third, mod): Modified hidden first,
    then the third column, then Size, while the Name column's room would
    be under d(120)."""
    s, b = lv.s, lv.body()
    e = b[0] + b[2]
    wm, w3, ws = px(144, s), px(192 if lv.wide else 112, s), 0 if lv.wide else px(80, s)
    need = px(LIST_NAME_MIN, s) + px(44, s)
    size, third, mod = not lv.wide, True, True
    if e - wm - w3 - ws - lv.r[0] < need:
        mod, wm = False, 0
    if e - wm - w3 - ws - lv.r[0] < need:
        third, w3 = False, 0
    if e - wm - w3 - ws - lv.r[0] < need:
        size, ws = False, 0
    xm = e - wm
    x3 = xm - w3
    return x3 - ws, x3, xm, size, third, mod


def list_draw(scr, tok, lv):
    s, r, b = lv.s, lv.r, lv.body()
    f = font(s, False)
    fh = fheight(f)
    fill(scr, r, tok["surface.window"])
    keep = scr.clip
    body = meet(keep, b)
    n = len(lv.items)
    if lv.view == "list":
        hd, rh, d8 = px(28, s), px(28, s), px(8, s)
        xs, x3, xm, c_size, c_third, c_mod = list_cols(lv)        # 1.6a R3: the columns that fit
        hy = r[1] + (hd - fh) // 2
        room3 = px(192, s) - px(16, s) if lv.wide else px(112, s) - px(16, s)   # 1.5 stage 13
        if lv.titles:
            t = lv.titles
            text(scr, f, r[0] + px(36, s), hy, t[0], tok["text.muted"])
            if c_size:
                text(scr, f, xs + px(80, s) - d8 - text_w(f, t[1]), hy, t[1], tok["text.muted"])
            if c_third:
                text(scr, f, x3 + d8, hy, t[2], tok["text.muted"])
            if c_mod:
                text(scr, f, xm + d8, hy, t[3], tok["text.muted"])
        fill(scr, (r[0], r[1] + hd - px(1, s), b[2], px(1, s)), tok["border"])
        if body is not None:
            scr.clip = body
            for i in range(lv.top, n):
                row = lv.item_rect(i)
                if row[1] >= b[1] + b[3]:
                    break
                name, size, typ, mod = lv.items[i][:4]
                ty, ip = row[1] + (rh - fh) // 2, px(16, s)
                # 1.5 stage 14b: text.muted on surface.hover is below rule T (3.87:1): the drop target in text
                mc = tok["text" if lv.drop == i else "text.muted"]
                list_marks(scr, tok, lv, i, row)
                list_icon(scr, tok, lv, i, r[0] + px(12, s), row[1] + (rh - ip) // 2, ip)
                list_text(scr, f, r[0] + px(36, s), ty, xs - r[0] - px(44, s), name, tok["text"], False)
                if c_size:
                    list_text(scr, f, xs + px(80, s) - d8, ty, px(80, s) - px(16, s), size, mc, True)
                if c_third:
                    list_text(scr, f, x3 + d8, ty, room3, typ, mc, False)
                if c_mod:
                    list_text(scr, f, xm + d8, ty, px(144, s) - px(16, s), mod, mc, False)
            scr.clip = keep
    elif body is not None:
        scr.clip = body
        cols, cw, ip = lv.columns(), px(96, s), px(LIST_ICON, s)
        fs = font_small(s)              # 1.6a R3: the labels in 12/400
        for i in range(lv.top * cols, n):
            cell = lv.item_rect(i)
            if cell[1] >= b[1] + b[3]:
                break
            name = lv.items[i][0]
            list_marks(scr, tok, lv, i, cell)
            list_icon(scr, tok, lv, i, cell[0] + (cw - ip) // 2, cell[1] + px(8, s), ip)
            if name is not None:
                cut = fit(fs, shown_name(name), px(96, s) - 4 * px(2, s), LIST_TEXT_MAX)
                text(scr, fs, cell[0] + (cw - text_w(fs, cut)) // 2, cell[1] + px(LIST_LABEL, s), cut, tok["text"])
        scr.clip = keep
    scrollbar_draw(scr, tok, lv.sb_rect(), lv.lines(), lv.page(), lv.top, lv.sb, s)


# The scenes' items (tests/desktopdump.c builds the same).
LIST_TITLES = (b"Name", b"Size", b"Type", b"Modified")
LIST_LONG = b"A very long file name that cannot fit in the name column at all.txt"
LIST_ODD = b"caf\xe9 \x01menu.txt"
LIST_ICONS = ("console", "about", "calculator", "restart")
FIELD_LONG = b"A long name that does not fit its field at all, so it scrolls.txt"


def scene_items(n, selected):
    out = []
    for i in range(n):
        name = LIST_LONG if i == 4 else LIST_ODD if i == 5 else b"Folder %d" % (i + 1) if i < 4 else \
            b"file-%02d.txt" % i
        size = None if i < 4 else b"123456789 KiB" if i == 7 else b"%d KiB" % (3 * i + 1)
        typ = b"Folder" if i < 4 else b"Text file"
        mod = b"2026-11-%02d 14:%02d" % (i + 1, 3 * i)
        out.append([name, size, typ, mod, None if i == 2 else LIST_ICONS[i % 4], i in selected])
    return out


def scene_textfield(scr, tok, s):
    """tests/desktopdump.c's textfield scene: eight fields on a
    surface.window panel (unfocused and focused, empty, the cursor in the
    middle, a long name scrolled to its end and shown from its start,
    bytes outside printable ASCII, a narrow field)."""
    W, H = scr.w, scr.h
    d = lambda n: px(n, s)  # noqa: E731
    fill(scr, (d(16), d(16), W - 2 * d(16), H - 2 * d(16)), tok["surface.window"])
    fl = Flow(W, d(32), d(16))
    fl.y = d(32)
    cases = [(b"New Folder", None, 240, False), (b"New Folder", None, 240, True), (b"", None, 240, True),
             (b"report-2026.txt", 6, 240, True), (FIELD_LONG, None, 240, True), (FIELD_LONG, 0, 240, True),
             (b"caf\xe9 \x01name.txt", None, 240, False), (b"abcdef", 1, 40, True)]
    f = font(s, False)
    for t_, pos, w_dp, focused in cases:
        r = fl.place(d(w_dp), d(32))
        t = Field(t_)
        if pos is not None:
            t.pos = pos
        field_fit_font(t, r, s, f)
        field_draw(scr, tok, t, r, s, focused)
    return "8 fields, bottom %d" % fl.bottom()


def scene_textfield_sel(scr, tok, s):
    """1.5 stage 15d: tests/desktopdump.c's textfield_sel scene: eight
    fields with a part selected (anchor, cursor; None: the end)."""
    W, H = scr.w, scr.h
    d = lambda n: px(n, s)  # noqa: E731
    fill(scr, (d(16), d(16), W - 2 * d(16), H - 2 * d(16)), tok["surface.window"])
    fl = Flow(W, d(32), d(16))
    fl.y = d(32)
    cases = [(b"New Folder", 0, 3, 240, True), (b"New Folder", 4, None, 240, True),
             (b"report-2026.txt", 7, 11, 240, True), (b"report-2026.txt", 11, 7, 240, False),
             (FIELD_LONG, 10, None, 240, True), (FIELD_LONG, 40, 0, 240, True), (b"abcdef", 0, None, 240, True),
             (b"abcdef", 2, 4, 40, True)]
    f = font(s, False)
    for t_, anchor, pos, w_dp, focused in cases:
        r = fl.place(d(w_dp), d(32))
        t = Field(t_)
        t.anchor = len(t.buf) if anchor is None else anchor
        t.pos = len(t.buf) if pos is None else pos
        t.sel = t.anchor != t.pos
        field_fit_font(t, r, s, f)
        field_draw(scr, tok, t, r, s, focused)
    return "8 fields, bottom %d" % fl.bottom()


VIEWER_SCENE_TEXT = (b"Madire OS notes\n\nThe text clipboard holds 4 KiB.\tA tab before this.\n"
                     b"A long line that runs on past the right edge of the Text Viewer's text area so that it wraps "
                     b"onto the next line as the viewer's rules say.\nshort\n")


def scene_viewer_sel(scr, tok, s):
    """1.5 stage 15d: tests/desktopdump.c's viewer_sel scene: the Text
    Viewer at (40, 24) dp, 640 x 480 dp, active, bytes 30 to 170 selected."""
    r = (px(40, s), px(24, s), px(640, s), px(480, s))
    vw = {"buf": VIEWER_SCENE_TEXT, "cut": False, "top": 0, "sb": "normal", "sel": (30, 170)}
    viewer_window(scr, tok, s, r, True, "normal", b"notes.txt", vw)
    return "the window at (%d, %d) %dx%d, bytes 30-170 selected" % r


def scene_list(scr, tok, s):
    """tests/desktopdump.c's list scene: a list of 20 items scrolled to the
    fourth, items 4 and 5 selected, the ring on item 6, the thumb; below
    it, a list of 3 (no thumb), the first selected with the ring."""
    d = lambda n: px(n, s)  # noqa: E731
    a = ListView("list", scene_items(20, (4, 5)), LIST_TITLES, (d(16), d(16), d(600), d(266)), s)
    a.top, a.cursor, a.anchor, a.ring = 3, 6, 4, True
    list_draw(scr, tok, a)
    b = ListView("list", scene_items(3, (0,)), LIST_TITLES, (d(16), d(16) + d(266) + d(16), d(600), d(140)), s)
    b.ring = True
    list_draw(scr, tok, b)
    return "page %d of %d lines; page %d of %d" % (a.page(), a.lines(), b.page(), b.lines())


def scene_grid(scr, tok, s):
    """tests/desktopdump.c's grid scene: 14 items, 1 and 2 selected, the
    ring on 7; below, the same scrolled one line, 8 selected with the
    ring, the thumb on hover."""
    d = lambda n: px(n, s)  # noqa: E731
    a = ListView("grid", scene_items(14, (1, 2)), None, (d(16), d(16), d(504), d(216)), s)
    a.cursor, a.ring = 7, True
    list_draw(scr, tok, a)
    b = ListView("grid", scene_items(14, (8,)), None, (d(16), d(16) + d(216) + d(16), d(504), d(216)), s)
    b.top, b.cursor, b.anchor, b.ring, b.sb = 1, 8, 8, True, "hover"
    list_draw(scr, tok, b)
    return "%d columns, page %d of %d lines" % (a.columns(), a.page(), a.lines())


SCROLL_CASES = [(100, 10, 0, "normal"), (100, 10, 45, "hover"), (100, 10, 90, "drag"), (1000, 10, 500, "normal"),
                (20, 10, 10, "normal"), (11, 10, 1, "hover"), (10, 10, 0, "normal"), (3, 10, 0, "normal")]


def scene_scrollbar(scr, tok, s):
    """tests/desktopdump.c's scrollbar scene: eight scroll bars (24 dp x
    160 dp on surface.window): the top, the middle (hover), the end
    (dragged), the least thumb, half, one line more (hover), all fitting
    (no thumb) twice."""
    d = lambda n: px(n, s)  # noqa: E731
    fl = Flow(scr.w, d(16), d(16))
    for lines, page, top, state in SCROLL_CASES:
        r = fl.place(d(24), d(160))
        fill(scr, r, tok["surface.window"])
        scrollbar_draw(scr, tok, r, lines, page, top, state, s)
    return "8 scroll bars, bottom %d" % fl.bottom()



# ---- The Files window and the Text Viewer (1.5 stage 12; kernel/display/
# ui_files.h, ui_viewer.h; the owner's mockup decisions) ----

FILES_PLACES = [b"Home", b"Desktop", b"Documents", b"Downloads", b"Pictures", b"Music", b"Videos", b"Trash",
                b"This PC"]
FILES_PLACE_ICONS = ["place_home", "place_desktop", "place_documents", "place_downloads", "place_pictures",
                     "place_music", "place_videos", "place_trash", "place_thispc"]
# 1.6a R3 (the owner's decision): each place's icon in its kind's flat tint,
# selected or not; This PC in `text` (its body's colour in the list and grid)
FILES_PLACE_TINTS = ["icon.tint.home"] + ["icon.tint.folder"] * 6 + ["icon.tint.trash", "text"]
# The parts (ui_files.h's enum ui_files_part), the buttons first.
# 1.5 stage 13: the buttons from UF_CUT on (after UF_CLOSE).
UF_NONE, UF_BACK, UF_FORWARD, UF_UP, UF_LIST, UF_GRID, UF_NEWFOLDER, UF_NEWFILE, UF_OPEN, UF_RENAME, UF_HIDDEN, \
    UF_CLOSE, UF_CUT, UF_COPY, UF_PASTE, UF_TRASH, UF_RESTORE, UF_RESTORE_ALL, UF_EMPTY, UF_TDELETE, UF_ASK_CANCEL, \
    UF_ASK_OK, UF_VIEW, UF_MORE = range(24)     # 1.6a R3: the header's View and "..."
UF_BUTTONS = 24
FILES_BUTTONS = [b"", b"Back", b"Forward", b"Up", b"List", b"Grid", b"New Folder", b"New File", b"Open", b"Rename",
                 b"Show hidden files", b"Close", b"Cut", b"Copy", b"Paste", b"Move to Trash", b"Restore",
                 b"Restore all", b"Empty Trash", b"Delete permanently", b"Cancel", b"Ask OK", b"View", b"More"]
FILES_BUTTON_ICONS = [None, "back", "forward", "up", "list", "grid", "new_folder", "new_file", "open", "rename",
                      None, None, "cut", "copy", "paste", "place_trash", "restore", "restore", "place_trash",
                      "place_trash", None, None, "grid", "more"]
FILES_PART_NAMES = {b.decode(): i for i, b in enumerate(FILES_BUTTONS) if b}
FILES_PANEL_LABELS = [b"Name", b"Size", b"Type", b"Modified"]
FILES_TIPS = {UF_BACK: b"Back (Alt+Left)", UF_FORWARD: b"Forward (Alt+Right)", UF_UP: b"Up (Alt+Up)",
              UF_OPEN: b"Open (Enter)", UF_RENAME: b"Rename (F2)", UF_CUT: b"Cut (Ctrl+X)", UF_COPY: b"Copy (Ctrl+C)",
              UF_PASTE: b"Paste (Ctrl+V)", UF_TRASH: b"Move to Trash (Delete)",
              UF_TDELETE: b"Delete permanently (Delete)",
              # 1.6a R3: every header button has a tooltip
              UF_NEWFOLDER: b"New Folder", UF_RESTORE: b"Restore", UF_RESTORE_ALL: b"Restore all",
              UF_EMPTY: b"Empty Trash", UF_VIEW: b"Grid view", UF_MORE: b"More"}
TRASH_TITLES = [b"Name", b"", b"Original location", b"Deleted"]     # 1.5 stage 13 (Q4)
# 1.6a R3 (ui_files.c's files_slot): a header button's slot from the right ("..." 0) by view
FILES_SLOTS = {"folder": {UF_MORE: 0, UF_VIEW: 1, UF_TRASH: 2, UF_PASTE: 3, UF_COPY: 4, UF_CUT: 5, UF_NEWFOLDER: 6},
               "trash": {UF_MORE: 0, UF_VIEW: 1, UF_TDELETE: 2, UF_EMPTY: 3, UF_RESTORE_ALL: 4, UF_RESTORE: 5},
               "thispc": {UF_MORE: 0, UF_OPEN: 1}}
FILES_FOLD_MAX = 6                     # slots 1-6 ("..." itself, slot 0, never folds)


def files_square(p):
    """ui_files_square (1.6a R3: every header button)."""
    return (UF_BACK <= p <= UF_UP or p in (UF_NEWFOLDER, UF_OPEN, UF_CUT, UF_COPY, UF_PASTE, UF_TRASH, UF_VIEW, UF_MORE)
            or UF_RESTORE <= p <= UF_TDELETE)


def files_slots(v):
    return FILES_SLOTS["thispc" if v.get("thispc") else "trash" if v.get("trash") else "folder"]


def files_shown(v, part, L=None):
    """files_shown (1.6a R3): Back, Forward, Up, and the view's header
    buttons that did not fold (L given: its rectangle not empty)."""
    if UF_BACK <= part <= UF_UP:
        return True
    if part not in files_slots(v):
        return False
    return L is None or L["button"][part][2] > 0


def files_grid_shown(v):
    """1.6a R3: the grid is the view drawn (View shows the other one)."""
    return v["list"].view == "grid" if v.get("list") is not None else bool(v["chosen"][UF_GRID])


def files_tip_text(v, part):
    if part == UF_VIEW:
        return b"List view" if files_grid_shown(v) else b"Grid view"
    return FILES_TIPS[part]
FILES_LIVE = b"Live mode: files are kept in memory only and are lost at restart."
FILES_RO = b"/home is read-only: changes can't be saved."
FILES_NOMEM = b"Not enough memory to open Files."
FILES_NOAPP = b"No app can open this file yet."
FILES_TEXT_MAX = 320
FILES_W, FILES_H = 720, 552         # dp (1.5 stage 15c: 480 -> 552, the This PC tree's rows fit)
VIEWER_W, VIEWER_H = 640, 480
VIEWER_MAX = 65536
VIEWER_CUT = b"Only the first 64 KiB are shown."


def files_button_w(f, part, s):
    return px(36, s) + text_w(f, FILES_BUTTONS[part]) + px(12, s)


def files_layout(r, s, v):
    """ui_files_layout (1.6a R3: the view's layout): a dict of rectangles
    and buttons (a list by part); the header (head, path, grip, the folded
    buttons fold), the bar, the body, the sidebar (190 dp), the content."""
    f = font(s, False)
    d = lambda n: px(n, s)  # noqa: E731
    E, d4, d8, d32, d48 = d(1), d(4), d(8), d(32), d(HEADER_H)
    x0, x1 = r[0] + E, r[0] + r[2] - E
    iw, hy = x1 - x0, r[1] + d8
    L = {"x0": x0, "iw": iw, "button": [(0, 0, 0, 0)] * UF_BUTTONS, "fold": []}
    b = L["button"]
    tree = v.get("tree") or []
    L["tree_rows"] = min(len(tree), 3) if v.get("tree_open") else 0
    L["head"] = (x0, r[1], iw, d48)
    for i in range(3):
        b[UF_BACK + i] = (x0 + d8 + i * (d32 + d4), hy, d32, d32)
    px0 = b[UF_UP][0] + d32 + d8
    xr = r[0] + r[2] - 3 * d(WINDOW_BUTTON_W) - d8
    lmin, left = px0 + d(160) + d48, xr
    slots = files_slots(v)
    for i in range(UF_BACK, UF_BUTTONS):
        k = slots.get(i)
        if k is None:
            continue
        bx = xr - (k + 1) * d32 - k * d4
        if k == 0 or i == UF_VIEW or bx >= lmin:   # "..." and View never fold (the R3 pre-code report)
            b[i] = (bx, hy, d32, d32)
            left = min(left, bx)
    for k in range(FILES_FOLD_MAX, 0, -1):     # the folded ones, from the left
        for i in range(UF_BACK, UF_BUTTONS):
            if slots.get(i) == k and b[i][2] == 0 and len(L["fold"]) < FILES_FOLD_MAX:
                L["fold"].append(i)
    pw = min(max(left - d48 - px0, 0), d(360))
    L["path"] = (px0, hy, pw, d32)
    L["grip"] = (px0 + pw, r[1], left - px0 - pw if left > px0 + pw else 0, d48)
    y = r[1] + d48 + E
    bar = v["bar"] != "none"
    L["bar"] = (x0, y, iw if bar else 0, d(28) if bar else 0)
    y += L["bar"][3]
    L["status"] = (x0, r[1] + r[3] - E - d(28), iw, d(28))
    by, bb = y, L["status"][1] - E
    bh = max(bb - by, 0)
    L["body"] = (x0, by, iw, bh)
    sw = d(190)
    L["side"] = (x0, by, min(sw, iw), bh)
    cx = x0 + sw + E
    L["content"] = (cx, by, max(x1 - cx, 0), bh)
    c = L["content"]
    my = c[1] + d(24) + 4 * d(28) + d(8)
    b[UF_CLOSE] = (c[0] + d(96), my + d(28) + d(8), text_w(f, FILES_BUTTONS[UF_CLOSE]) + 2 * d(12), d(32))
    L["panel_close"] = b[UF_CLOSE]
    cy = c[1] + d(24) + 6 * d(28) + d(8)     # 1.5 stage 15c: a card's panel: six rows and the bar's row
    L["panel_close_card"] = (c[0] + d(96), cy + d(28) + d(8), text_w(f, FILES_BUTTONS[UF_CLOSE]) + 2 * d(12), d(32))
    ay, ax = c[1] + d(88), c[0] + d(24)     # 1.5 stage 13: the question panel's buttons
    b[UF_ASK_CANCEL] = (ax, ay, d(96), d(32))
    b[UF_ASK_OK] = (ax + d(96) + d(8), ay, d(128), d(32))
    return L


def files_brect(L, v, part):
    """Where a button is in view v (1.6a R3: the layout is the view's)."""
    return L["button"][part]


def files_card_rect(L, s, k):
    """1.5 stage 14b: ui_files_card_rect."""
    c = L["content"]
    w = c[2] - px(32, s)
    return (c[0] + px(16, s), c[1] + px(16, s) + k * (px(64, s) + px(8, s)), min(max(w, 0), px(480, s)), px(64, s))


def files_badge_text(t, s):
    """1.5 stage 14b: the badge's text as drawn (cut to d(160))."""
    f = font(s, False)
    return fit(f, shown_name_n(t, 256), px(160, s), 256)


def files_badge_rect(x, y, s, t):
    """1.5 stage 14b: ui_files_badge_rect."""
    f = font(s, False)
    return (x + px(16, s), y + px(20, s), px(40, s) + text_w(f, files_badge_text(t, s)), px(28, s))


def files_badge_draw(scr, tok, r, s, ic, t):
    """1.5 stage 14b: ui_files_badge_draw."""
    f = font(s, False)
    d4, ip = px(4, s), px(16, s)
    fill_round(scr, r, d4, 15, tok["surface"])
    frame_round(scr, r, d4, px(1, s), 15, tok["border.panel"])
    if ic:
        icon(scr, ic, r[0] + px(8, s), r[1] + (r[3] - ip) // 2, ip, tok["text"])
    text(scr, f, r[0] + px(32, s), r[1] + (r[3] - fheight(f)) // 2, files_badge_text(t, s), tok["text"])


FILES_CARD_PANEL_LABELS = [b"Name", b"Type", b"Mounted at", b"Used", b"Free", b"Total"]   # 1.5 stage 15c


def files_card_bar(scr, tok, bar, s, cd):
    """1.5 stage 15c (ui_files.c's files_card_bar): a card's bar, its track
    and its used part (the cards' and a card's panel's)."""
    import files_ref
    fill_round(scr, bar, px(4, s), 15, tok["border"])
    used = files_ref.bar_fill(cd["used"], cd["total"], bar[2])
    if used > 0:
        fill_round(scr, (bar[0], bar[1], used, bar[3]), px(4, s), 15, tok["text.muted" if cd["ro"] else "accent"])


def files_cards(scr, tok, L, s, v):
    """1.5 stage 14b: the This PC view's cards (ui_files.c's files_cards)."""
    import files_ref
    f = font(s, False)
    fh, d8, x68, bw = fheight(f), px(8, s), px(68, s), px(200, s)
    fill(scr, L["content"], tok["surface.window"])
    for k, cd in enumerate(v.get("cards", [])[:3]):
        r = files_card_rect(L, s, k)
        sel, hover = v.get("card_sel") == k, v.get("card_sel") != k and v.get("card_hover") == k
        fill_round(scr, r, px(6, s), 15, tok["surface.active" if sel else "surface.hover" if hover else "surface"])
        frame_round(scr, r, px(6, s), px(1, s), 15, tok["accent" if sel else "border"])
        icon(scr, cd["icon"], r[0] + d8, r[1] + d8, px(48, s), tok["text"])
        room = r[2] - px(76, s)
        if not cd["bar"]:
            files_text(scr, f, r[0] + x68, r[1] + (r[3] - fh) // 2, room, cd["name"], tok["text"])
            continue
        files_text(scr, f, r[0] + x68, r[1] + d8, room, cd["name"], tok["text"])
        files_card_bar(scr, tok, (r[0] + x68, r[1] + px(30, s), bw, d8), s, cd)
        files_text(scr, f, r[0] + x68, r[1] + px(44, s), room, files_ref.usage_text(cd["used"], cd["total"]).encode(),
                   tok["text" if hover else "text.muted"])


def files_path_cells(L, s):
    room = L["path"][2] - px(32, s) - px(8, s)
    return room // fwidth(font(s, False)) if room > 0 else 0


def files_pb_measure(f, t):
    """1.6a R2 (ui_files.c's files_pb_measure): the width of t as the path
    bar shows it (ui_name_shown's bytes, at most 255)."""
    return max(text_w(f, bytes(c if 0x20 <= c <= 0x7E else 0x3F for c in t[:255])), 0)


def files_pb_x(f, units):
    """files_pb_x: a path bar unit in pixels: a cell for a bitmap font, a
    pixel for the interface font."""
    return units if isinstance(f, UIFace) else units * f[1]


def files_pathbar(L, s, view, path):
    """ui_files_pathbar (1.6a R2): the parts in cells (a bitmap font, as
    before) or in the interface font's pixels."""
    import files_ref
    f = font(s, False)
    if not isinstance(f, UIFace):
        return files_ref.pathbar(view, path, files_path_cells(L, s))
    room = L["path"][2] - px(32, s) - px(8, s)
    return files_ref.pathbar_px(view, path, max(room, 0), lambda t: files_pb_measure(f, t))


def files_place_rect(L, s, k):
    """ui_files_place_rect (1.6a R3): Home to Videos below FAVOURITES; This
    PC below PLACES, then the tree's rows, then Trash."""
    sd = L["side"]
    d8, d28, d32 = px(8, s), px(28, s), px(32, s)
    x, w, y0 = sd[0] + d8, max(sd[2] - 2 * d8, 0), sd[1] + d8 + d28
    if k < 7:
        return (x, y0 + k * d32, w, d32)
    py = y0 + 7 * d32 + d8 + d28
    if k == 8:
        return (x, py, w, d32)
    return (x, py + d32 + L["tree_rows"] * px(24, s), w, d32)


def files_tree_rect(L, s, j):
    """1.5 stage 15c (ui_files_tree_rect): the This PC tree's row j, 24 dp high."""
    pc = files_place_rect(L, s, 8)
    return (pc[0], pc[1] + pc[3] + j * px(24, s), pc[2], px(24, s))


def files_field_rect(lv, i):
    s = lv.s
    it = lv.item_rect(i)
    if lv.view == "grid":
        return (it[0] + px(2, s), it[1] + px(58, s), it[2] - px(4, s), px(26, s))
    xs = list_cols(lv)[0]                       # 1.6a R3: the columns that fit
    return (it[0] + px(32, s), it[1], max(xs - lv.r[0] - px(36, s), 0), it[3])


def files_hit(L, v, s, x, y):
    """ui_files_hit: (part, index); part a button number or "path", "place",
    "content", "panel", "bar", "status", or None."""
    def inside(r):
        return r[0] <= x < r[0] + r[2] and r[1] <= y < r[1] + r[3]
    if v["mode"] == "nomem":
        return None, -1
    for i in range(UF_BACK, UF_BUTTONS):
        if files_shown(v, i, L) and inside(files_brect(L, v, i)):
            return i, -1
    if inside(L["path"]):
        tx, f = L["path"][0] + px(32, s), font(s, False)
        pb = v.get("pb")
        if pb and x >= tx:              # 1.6a R2: in the bar's units (files_pb_x), each part measured
            for k, (t, cx, _) in enumerate(pb[3]):
                x_ = files_pb_x(f, cx)
                if x_ <= x - tx < x_ + files_pb_measure(f, t):
                    return "path", k
        return None, -1
    if inside(L["side"]):
        pc = files_place_rect(L, s, 8)          # 1.5 stage 15c: This PC's chevron, then the tree's rows
        if inside((pc[0] + pc[2] - px(36, s), pc[1], px(36, s), pc[3])):
            return "tree", 8
        for k in range(9):
            if inside(files_place_rect(L, s, k)):
                return "place", k
        for j in range(min(len(v.get("tree") or []), 3) if v.get("tree_open") else 0):
            if inside(files_tree_rect(L, s, j)):
                return "place", 9 + j
        return None, -1
    if inside(L["content"]):
        if v["mode"] == "panel":
            close = L["panel_close_card"] if v.get("panel_card") else L["panel_close"]
            return (UF_CLOSE, -1) if inside(close) else ("panel", -1)
        if v["mode"] == "ask":
            for i in (UF_ASK_CANCEL, UF_ASK_OK):
                if inside(L["button"][i]):
                    return i, -1
            return "panel", -1
        if v.get("thispc"):                 # 1.5 stage 14b: This PC's cards
            for k in range(min(len(v.get("cards", [])), 3)):
                if inside(files_card_rect(L, s, k)):
                    return "content", k
        return "content", -1
    if inside(L["bar"]):
        return "bar", -1
    if inside(L["status"]):
        return "status", -1
    return None, -1


def files_button(scr, tok, v, b, part, s, f):
    d = lambda n: px(n, s)  # noqa: E731
    on, chosen, check = v["enabled"][part], v["chosen"][part], part == UF_HIDDEN
    if part in (UF_LIST, UF_GRID) and v.get("list") is not None:     # the mark follows the view drawn
        chosen = (v["list"].view == "grid") == (part == UF_GRID)
    pressed = on and v["pressed"] == part
    hover = on and not pressed and v["hover"] == part
    R, E = d(4), d(1)
    if pressed:
        fill_round(scr, b, R, 15, tok["accent.pressed"])
    elif hover:
        fill_round(scr, b, R, 15, tok["surface.hover"])
    elif chosen and not check:
        fill_round(scr, b, R, 15, tok["surface.active"])
    elif not check:
        fill_round(scr, b, R, 15, tok["surface"])
    if not check:
        frame_round(scr, b, R, E, 15, tok["accent" if chosen and not pressed and not hover else "border"])
    fg = tok["text" if on else "text.muted"]
    ip = d(16)
    iy, ty = b[1] + (b[3] - ip) // 2, b[1] + (b[3] - fheight(f)) // 2
    if files_square(part):
        icon(scr, FILES_BUTTON_ICONS[part], b[0] + (b[2] - ip) // 2, iy, ip, fg)
        return
    label = FILES_BUTTONS[part]
    if part == UF_CLOSE:
        text(scr, f, b[0] + (b[2] - text_w(f, label)) // 2, ty, label, fg)
        return
    ix = b[0] + d(12)
    if check:
        box = (ix, iy, ip, ip)
        if chosen:
            fill_round(scr, box, d(3), 15, tok["accent"])
            icon(scr, "check", box[0], box[1], ip, tok["text.on.accent"])
        else:
            frame_round(scr, box, d(3), d(2), 15, tok["text.muted"])
    else:
        icon(scr, FILES_BUTTON_ICONS[part], ix, iy, ip, fg)
    text(scr, f, b[0] + d(36), ty, label, fg)


def files_text(scr, f, x, y, room, t, c):
    if t is None:
        return
    text(scr, f, x, y, fit(f, shown_name_n(t, FILES_TEXT_MAX), max(room, 0), FILES_TEXT_MAX), c)


def shown_name_n(b, size):
    """ui_name_shown into a buffer of size bytes."""
    return bytes(c if 0x20 <= c <= 0x7E else 0x3F for c in b[:size - 1])


def files_draw(scr, tok, r, s, v):
    """ui_files_draw: the client of the Files window at r from view v (a
    dict: mode list/panel/nomem, bar none/live/ro, enabled and chosen (12
    each), hover, pressed, tip (button numbers or 0), place, pb
    (files_ref.pathbar's), list (a ListView), renaming, field (a Field),
    panel_icon, panel_values, status, status_error)."""
    f = font(s, False)
    d = lambda n: px(n, s)  # noqa: E731
    E, fh = d(1), fheight(f)
    inner = (r[0] + E, r[1] + E, r[2] - 2 * E, r[3] - 2 * E)     # 1.6a R3: no title bar
    keep = scr.clip
    scr.clip = meet(keep, inner)
    if scr.clip is None:
        scr.clip = keep
        return
    cv = scr.clip
    if v["mode"] == "nomem":
        text(scr, f, inner[0] + d(24), r[1] + d(HEADER_H) + d(24), FILES_NOMEM, tok["text"])
        scr.clip = keep
        return
    L = files_layout(r, s, v)
    if L["bar"][2] > 0:
        scr.clip = meet(cv, L["bar"])
        if scr.clip is not None:
            fill(scr, L["bar"], tok["surface"])
            text(scr, f, L["bar"][0] + d(12), L["bar"][1] + (L["bar"][3] - fh) // 2,
                 FILES_LIVE if v["bar"] == "live" else FILES_RO, tok["text"])
            fill(scr, (L["bar"][0], L["bar"][1] + L["bar"][3] - E, L["bar"][2], E), tok["border"])
        scr.clip = cv
    p = L["path"]
    if p[2] > 0 and p[3] > 0:
        fill_round(scr, p, d(8), 15, tok["surface.side"])       # 1.6a R3: the path field
        frame_round(scr, p, d(8), E, 15, mix(tok["surface.side"], M_EDGE_RGB, PATH_EDGE_ALPHA))
        scr.clip = meet(cv, p)
        if scr.clip is not None:
            ip = d(16)
            icon(scr, "thispc" if v.get("thispc") else "place_trash" if v.get("trash") else "place_home",
                 p[0] + d(8), p[1] + (p[3] - ip) // 2, ip,
                 tok["icon.tint.trash" if v.get("trash") and not v.get("thispc") else "icon.tint.home"])
            # 1.5 stage 13: the Trash view's icon; 14b: This PC's; 1.6a R3: the flat tints
            pb = v.get("pb")
            if pb:
                # 1.6a R2: the parts' x in the bar's units (files_pb_x), " > " and "..." measured
                tx, ty = p[0] + d(32), p[1] + (p[3] - fh) // 2
                sep = text_w(f, b" > ")
                after = text_w(f, b"...") + sep
                if pb[1]:
                    text(scr, f, tx, ty, b"...", tok["text.muted"])
                for k, (t, cx, _) in enumerate(pb[3]):
                    x_ = files_pb_x(f, cx)
                    if k > 0 or (pb[1] and x_ >= after):
                        text(scr, f, tx + x_ - sep, ty, b" > ", tok["text.muted"])
                    text(scr, f, tx + x_, ty, shown_name_n(t[:255], 256), tok["text"])
        scr.clip = cv
    for i in range(UF_BACK, UF_BUTTONS):        # 1.6a R3: the header's buttons
        if files_shown(v, i, L):
            files_head_button(scr, tok, v, L["button"][i], i, s)
    fill(scr, (L["x0"], L["head"][1] + L["head"][3], L["iw"], E), tok["border"])
    fill(scr, (L["side"][0] + L["side"][2], L["body"][1], E, L["body"][3]), tok["border"])
    fill(scr, (L["x0"], L["status"][1] - E, L["iw"], E), tok["border"])
    sd = L["side"]
    if sd[2] > 0 and sd[3] > 0:                 # 1.6a R3: the sidebar (ui_files.c's files_side)
        fill(scr, sd, tok["surface.side"])
        scr.clip = meet(cv, sd)
        if scr.clip is not None:
            hf = font_heading(s)                # ui_fonts_heading: regular without the module's (desktopdump)
            ip, d8, d28, R = d(16), d(8), d(28), d(7)
            hh = fheight(hf)
            hy, py = sd[1] + d8, sd[1] + d8 + d28 + 7 * d(32) + d8
            text(scr, hf, sd[0] + d(16), hy + (d28 - hh) // 2, b"FAVOURITES", tok["text.muted2"])
            text(scr, hf, sd[0] + d(16), py + (d28 - hh) // 2, b"PLACES", tok["text.muted2"])
            for k in range(9):
                it = files_place_rect(L, s, k)
                if it[1] >= sd[1] + sd[3]:
                    continue                    # Trash (below the tree) may be out, This PC not
                sel = v["place"] == k
                if sel:
                    fill_round(scr, it, R, 15, tok["row.sel"])
                    fill(scr, (it[0], it[1] + d8, d(2), it[3] - 2 * d8), tok["accent"])
                if v.get("drop_on") and v.get("drop_place") == k:     # 1.5 stage 14b: the drop target
                    fill_round(scr, it, R, 15, tok["surface.hover"])
                    frame_round(scr, it, R, d(1), 15, tok["accent"])
                ic, tc = tok[FILES_PLACE_TINTS[k]], tok["text.selected"] if sel else tok["text"]
                icon(scr, FILES_PLACE_ICONS[k], it[0] + d8, it[1] + (it[3] - ip) // 2, ip, ic)
                text(scr, f, it[0] + d(32), it[1] + (it[3] - fh) // 2, FILES_PLACES[k], tc)
                if k == 8:                      # 1.5 stage 15c: This PC's chevron
                    icon(scr, "chevron_down" if v.get("tree_open") else "chevron", it[0] + it[2] - d28,
                         it[1] + (it[3] - ip) // 2, ip, tok["text.muted"])
            for j in range(L["tree_rows"]):
                ic, name = v["tree"][j]
                it = files_tree_rect(L, s, j)       # 1.5 stage 15c: the tree's rows (24 dp)
                if it[1] >= sd[1] + sd[3]:
                    break
                icon(scr, ic, it[0] + d(24), it[1] + (it[3] - ip) // 2, ip, tok["text"])
                files_text(scr, f, it[0] + d(48), it[1] + (it[3] - fh) // 2, it[2] - d(48) - d8, name, tok["text"])
        scr.clip = cv
    c = L["content"]
    if v["mode"] == "panel":
        scr.clip = meet(cv, c)
        if scr.clip is not None:
            if v.get("panel_icon"):
                icon(scr, v["panel_icon"], c[0] + d(24), c[1] + d(24), d(48), tok["text"])
            lx, vx = c[0] + d(96), c[0] + d(192)
            room = c[0] + c[2] - d(16) - vx
            cd = v.get("panel_card")
            for k in range(6 if cd else 0):     # 1.5 stage 15c: a This PC card's panel
                ty = c[1] + d(24) + k * d(28) + (d(28) - fh) // 2
                text(scr, f, lx, ty, FILES_CARD_PANEL_LABELS[k], tok["text.muted"])
                files_text(scr, f, vx, ty, room, v["panel_card_values"][k], tok["text"])
            if cd and cd["bar"]:
                files_card_bar(scr, tok, (lx, c[1] + d(24) + 6 * d(28) + d(8) + d(10), d(200), d(8)), s, cd)
            if cd:
                files_button(scr, tok, v, L["panel_close_card"], UF_CLOSE, s, f)
            for k in range(0 if cd else 4):
                ty = c[1] + d(24) + k * d(28) + (d(28) - fh) // 2
                text(scr, f, lx, ty, FILES_PANEL_LABELS[k], tok["text.muted"])
                files_text(scr, f, vx, ty, room, v["panel_values"][k], tok["text"])
            my = c[1] + d(24) + 4 * d(28) + d(8)
            if not cd and not v.get("panel_has_app"):
                text(scr, f, lx, my + (d(28) - fh) // 2, FILES_NOAPP, tok["text"])
            if not cd:
                files_button(scr, tok, v, L["panel_close"], UF_CLOSE, s, f)
        scr.clip = cv
    elif v["mode"] == "ask":                    # 1.5 stage 13: the question panel
        scr.clip = meet(cv, c)
        if scr.clip is not None:
            room = c[2] - d(48)
            files_text(scr, f, c[0] + d(24), c[1] + d(24), room, v.get("ask_line1"), tok["text"])
            files_text(scr, f, c[0] + d(24), c[1] + d(44), room, v.get("ask_line2"), tok["text"])
            states = v.get("ask_state", ["normal", "normal"])
            for k, part in enumerate((UF_ASK_CANCEL, UF_ASK_OK)):
                button(scr, tok, L["button"][part], ASK_STYLES(tok)[k], states[k],
                       bool(v.get("ask_ring")) and v.get("ask_focus") == k, s,
                       lab=b"Cancel" if k == 0 else (v.get("ask_label") or b""))
        scr.clip = cv
    elif v.get("thispc"):                       # 1.5 stage 14b
        scr.clip = meet(cv, c)
        if scr.clip is not None:
            files_cards(scr, tok, L, s, v)
        scr.clip = cv
    elif v.get("list") is not None:
        scr.clip = meet(cv, c)
        if scr.clip is not None:
            lv = v["list"]
            lc = scr.clip
            list_draw(scr, tok, lv)
            scr.clip = lc
            if v.get("renaming") and lv.cursor < len(lv.items):
                scr.clip = meet(lc, lv.body())
                if scr.clip is not None:
                    field_draw(scr, tok, v["field"], files_field_rect(lv, lv.cursor), s, True)
            scr.clip = lc
            if v.get("band"):                   # 1.5 stage 14b: box selection's band
                scr.clip = meet(lc, lv.body())
                if scr.clip is not None:
                    frame_round(scr, v["band"], 0, E, 15, tok["accent"])
        scr.clip = cv
    st = L["status"]
    scr.clip = meet(cv, st)
    if scr.clip is not None:
        t = v.get("status")             # 1.6a R3: files_status_text keeps 0xFA (the separator)
        if t is not None:
            t = bytes(c if 0x20 <= c <= 0x7E or c == 0xFA else 0x3F for c in t[:FILES_TEXT_MAX - 1])
            text(scr, f, st[0] + d(12), st[1] + (st[3] - fh) // 2, fit(f, t, max(st[2] - d(24), 0), FILES_TEXT_MAX),
                 tok["danger.text" if v.get("status_error") else "text.muted2"])  # 1.6a R3: both tokens v0.3's
    scr.clip = cv
    tip = v.get("tip", 0)
    if files_square(tip) and files_shown(v, tip, L):
        b = files_brect(L, v, tip)
        name = files_tip_text(v, tip)
        bx = b[0]
        w = text_w(f, name) + 2 * d(8)
        bx1 = L["x0"] + L["iw"]             # 1.6a R3: kept inside the window
        if bx + w > bx1:
            bx = bx1 - w
        if bx < L["x0"]:
            bx = L["x0"]
        box = (bx, b[1] + b[3] + d(4), w, d(24))
        fill_round(scr, box, d(6), 15, tok["surface"])
        frame_round(scr, box, d(6), E, 15, tok["border.panel"])
        text(scr, f, box[0] + d(8), box[1] + (box[3] - fh) // 2, name, tok["text"])
    scr.clip = keep


def files_head_button(scr, tok, v, b, part, s):
    """1.6a R3 (ui_files.c's files_head_button): no resting fill; on hover
    a radius d(8) rectangle in surface.hover, while pressed accent.pressed;
    its 16 dp icon centred in text (disabled when greyed); View shows the
    other view's icon."""
    on = v["enabled"][part]
    pressed = on and v["pressed"] == part
    hover = on and not pressed and v["hover"] == part
    R, ip = px(8, s), px(16, s)
    if pressed:
        fill_round(scr, b, R, 15, tok["accent.pressed"])
    elif hover:
        fill_round(scr, b, R, 15, tok["surface.hover"])
    ic = FILES_BUTTON_ICONS[part]
    if part == UF_VIEW:
        ic = "list" if files_grid_shown(v) else "grid"
    icon(scr, ic, b[0] + (b[2] - ip) // 2, b[1] + (b[3] - ip) // 2, ip, tok["text" if on else "disabled"])


def ASK_STYLES(t):
    """1.5 stage 13: the question panel's buttons: ui_style_cancel and
    ui_style_restart (the power dialog's)."""
    return [([t["surface.active"], t["surface.hover"], t["accent.pressed"]], [t["text"]] * 3, False, 4, 15),
            ([t["accent"], t["accent.hover"], t["accent.pressed"]], [t["text.on.accent"], t["text.on.accent"], t["text"]],
             True, 4, 15)]


def files_window(scr, tok, s, r, active, close, v, extra=None):
    extra = dict(extra or {"buttons": {"min", "max"}, "min": "normal", "max": "normal", "maximised": False,
                           "size": (r[2], r[3])})
    extra["grows"] = True
    extra["header"] = True              # 1.6a R3: files_app.c's window (its header, no title)
    if v["mode"] == "nomem":
        extra["buttons"] = set()
    window(scr, tok, s, r, b"Files", "folder", active, close, lambda scr_, r_: files_draw(scr_, tok, r_, s, v),
           extra)


# The Text Viewer (ui_viewer.h).

def viewer_shown(b):
    return b if 0x20 <= b <= 0x7E else 0x3F


def viewer_next(buf, off, cols):
    """(the bytes drawn, the next line's offset)."""
    cols = max(cols, 1)
    col = drawn = 0
    i = off
    while i < len(buf):
        b = buf[i]
        if b == 0x0A:
            i += 1
            break
        w = 8 - col % 8 if b == 0x09 else 1
        if col + w > cols:
            if col > 0:
                break
            w = cols
        col += w
        drawn += 1
        i += 1
        if col >= cols:
            if i < len(buf) and buf[i] == 0x0A:
                i += 1
            break
    return drawn, i


def viewer_lines(buf, cols):
    n = off = 0
    while off < len(buf):
        off = viewer_next(buf, off, cols)[1]
        n += 1
    return n


def viewer_line_start(buf, cols, n):
    off = 0
    for _ in range(n):
        if off >= len(buf):
            break
        off = viewer_next(buf, off, cols)[1]
    return off


def viewer_body(cut, r, s):
    E = px(1, s)
    y = r[1] + px(32, s) + (px(28, s) if cut else 0)
    b = r[1] + r[3] - E
    return (r[0] + E, y, r[2] - 2 * E, max(b - y, 0))


def viewer_area(cut, r, s):
    b = viewer_body(cut, r, s)
    return (b[0], b[1], max(b[2] - px(24, s), 0), b[3])


def viewer_sb(cut, r, s):
    b, a = viewer_body(cut, r, s), viewer_area(cut, r, s)
    return (a[0] + a[2], b[1], b[2] - a[2], b[3])


def viewer_cols(cut, r, s):
    room = viewer_area(cut, r, s)[2] - 2 * px(8, s)
    return max(room // mono(s)[1] if room > 0 else 0, 1)      # 1.6a R2: the body monospace


def viewer_page(cut, r, s):
    room = viewer_area(cut, r, s)[3] - 2 * px(8, s)
    return room // mono(s)[2] if room > 0 else 0


def viewer_draw(scr, tok, r, s, buf, cut, top, sb, sel=None):
    f, fr = mono(s), font(s, False)     # 1.6a R2: the body monospace, the cut bar in the interface font
    d = lambda n: px(n, s)  # noqa: E731
    E, fh, fw = d(1), f[2], f[1]
    inner = (r[0] + E, r[1] + d(32), r[2] - 2 * E, r[3] - d(32) - E)
    keep = scr.clip
    cv = meet(keep, inner)
    if cv is None:
        return
    if cut:
        bar = (inner[0], inner[1], inner[2], d(28))
        scr.clip = meet(cv, bar)
        if scr.clip is not None:
            fill(scr, bar, tok["surface"])
            text(scr, fr, bar[0] + d(12), bar[1] + (bar[3] - fheight(fr)) // 2, VIEWER_CUT, tok["text"])
            fill(scr, (bar[0], bar[1] + bar[3] - E, bar[2], E), tok["border"])
    a = viewer_area(cut, r, s)
    cols, page = viewer_cols(cut, r, s), viewer_page(cut, r, s)
    lines = viewer_lines(buf, cols)
    scr.clip = meet(cv, a)
    if scr.clip is not None:
        off, k = viewer_line_start(buf, cols, top), 0
        while off < len(buf):
            ty = a[1] + d(8) + k * fh
            if ty >= a[1] + a[3]:
                break
            n, nxt = viewer_next(buf, off, cols)
            col = 0
            for i in range(n):
                b = buf[off + i]
                w = 8 - col % 8 if b == 0x09 else 1
                # 1.5 stage 15d: a selected byte's columns on accent, its character in text.on.accent
                on = sel is not None and sel[0] <= off + i < sel[1]
                if on:
                    fill(scr, (a[0] + d(8) + col * fw, ty, w * fw, fh), tok["accent"])
                if b == 0x09:
                    col += w
                    continue
                ch = viewer_shown(b)
                if ch != 0x20:
                    text(scr, f, a[0] + d(8) + col * fw, ty, bytes([ch]), tok["text.on.accent" if on else "text"])
                col += 1
            off, k = nxt, k + 1
    scr.clip = cv
    scrollbar_draw(scr, tok, viewer_sb(cut, r, s), lines, page, top, sb, s)
    scr.clip = keep


def viewer_window(scr, tok, s, r, active, close, title, vw, extra=None):
    extra = dict(extra or {"buttons": {"min", "max"}, "min": "normal", "max": "normal", "maximised": False,
                           "size": (r[2], r[3])})
    extra["grows"] = True
    window(scr, tok, s, r, title, "textfile", active, close,
           lambda scr_, r_: viewer_draw(scr_, tok, r_, s, vw["buf"], vw["cut"], vw["top"], vw["sb"], vw.get("sel")),
           extra)


# The scenes (tests/desktopdump.c builds the same).

FILEICON_PAIRS = [("text", "surface"), ("text.muted", "surface"), ("accent", "surface"), ("accent", "surface.active"),
                  ("text.on.accent", "accent"), ("text", "surface.hover"), ("text", "accent.pressed"),
                  ("text", "surface.active")]


def scene_fileicons(scr, tok, s):
    """tests/desktopdump.c's fileicons scene: every colour icon at 16 and
    48 dp (the screen's scale) on surface.window, surface and
    surface.active; the Files window's stroke icons at 16 and 48 dp in
    the colour pairs FILEICON_PAIRS."""
    fl = Flow(scr.w, 8, 4)
    k = 0
    for bg in ("surface.window", "surface", "surface.active"):
        for size in (16, 48):
            p = px(size, s)
            for name in S12_CICON_ORDER:    # 1.5 stage 14b: the scene's icons stay stage 12's
                cell = fl.place(p + 4, p + 4)
                fill(scr, cell, tok[bg])
                icon(scr, name, cell[0] + 2, cell[1] + 2, p, tok["text"])
                k += 1
            fl.brk()
    j = 0
    for size in (16, 48):
        p = px(size, s)
        for name in S12_ICON_ORDER:
            fg, bg = FILEICON_PAIRS[j % len(FILEICON_PAIRS)]
            cell = fl.place(p + 4, p + 4)
            fill(scr, cell, tok[bg])
            icon(scr, name, cell[0] + 2, cell[1] + 2, p, tok[fg])
            j += 1
        fl.brk()
    return "%d colour icons, %d stroke icons, bottom %d" % (k, j, fl.bottom())


SCENE_FILES_ITEMS = [   # name, kind, size text, type, modified, icon (tests/desktopdump.c's)
    (b"Projects", "D", None, b"Folder", b"2026-11-20 09:15", "folder"),
    (b"Work", "D", None, b"Folder", b"2026-11-19 17:02", "folder"),
    (b".hidden-notes", "F", b"0 B", b"File", b"2026-11-18 08:00", "file"),
    (b"Notes.txt", "F", b"1.2 KiB", b"Text file", b"2026-11-20 10:41", "textfile"),
    (b"Plan.md", "F", b"3.4 KiB", b"Text file", b"2026-11-20 11:05", "textfile"),
    (b"Project Link", "L", b"24 B", b"Link", b"2026-11-17 12:30", "link"),
    (b"data.bin", "F", b"12.0 MiB", b"File", b"2026-11-16 22:59", "file"),
]


def scene_files_view(r, s):
    """The view of the files scene at window r (1.6a R3: the layout is the
    view's: the Live bar, the folder's header)."""
    L = files_layout(r, s, {"bar": "live"})
    items = [[n, sz, t, m, ic, i in (3, 4)] for i, (n, _, sz, t, m, ic) in enumerate(SCENE_FILES_ITEMS)]
    lv = ListView("list", items, LIST_TITLES, L["content"], s)
    lv.cursor = 4
    field = Field(b"Plan-2026.md")
    field_fit_font(field, files_field_rect(lv, 4), s, font(s, False))
    enabled = [True] * UF_BUTTONS
    enabled[UF_FORWARD] = False
    chosen = [False] * UF_BUTTONS
    chosen[UF_LIST] = chosen[UF_HIDDEN] = True
    import files_ref
    pb = files_pathbar(L, s, files_ref.V_FOLDER, b"/home/user/Documents")
    return {"mode": "list", "bar": "live", "trash": False, "thispc": False, "enabled": enabled, "chosen": chosen,
            "hover": UF_NEWFOLDER, "pressed": UF_COPY, "tip": UF_BACK,     # 1.6a R3: header buttons
            "place": 2, "pb": pb, "list": lv, "renaming": True,
            "field": field, "status": b"7 items \xfa 300.0 MiB free on /", "status_error": False}


def scene_files_grid(scr, tok, s):
    """tests/desktopdump.c's files_grid scene (the owner's review, S12):
    the files scene's window in the grid view, item 3 selected with the
    ring, no rename field, no hover, press or tooltip; List and Grid
    marked by the view drawn (a stale List flag set on purpose must not
    show)."""
    r = (px(16, s), px(4, s), px(FILES_W, s), px(FILES_H, s))     # 1.5 stage 15c: (16, 4) dp
    v = scene_files_view(r, s)
    lv = v["list"]
    lv.view, lv.cursor, lv.ring = "grid", 3, True
    for i, it in enumerate(lv.items):
        it[5] = i == 3
    v["chosen"] = [False] * UF_BUTTONS
    v["chosen"][UF_LIST] = v["chosen"][UF_HIDDEN] = True     # List stale on purpose; .hidden-notes listed
    v.update({"hover": 0, "pressed": 0, "tip": 0, "renaming": False})
    files_window(scr, tok, s, r, True, "normal", v)
    return "the window %dx%d, %d columns" % (r[2], r[3], lv.columns())


def scene_files(scr, tok, s):
    """tests/desktopdump.c's files scene: the Files window at (16, 4) dp
    (1.5 stage 15c: (16, 16) before; 4 + 552 fits above 800x600's taskbar),
    FILES_W x FILES_H dp, active: the Live bar, the path Home > Documents, Forward
    greyed, List chosen, Show hidden files on, New Folder on hover, Copy
    pressed (1.6a R3: header buttons), the tooltip of Back, Documents the current place, seven items
    (folders, a hidden file, text files, a link, a file), two selected, the
    rename field on the fifth."""
    r = (px(16, s), px(4, s), px(FILES_W, s), px(FILES_H, s))     # 1.5 stage 15c: (16, 4) dp
    v = scene_files_view(r, s)
    files_window(scr, tok, s, r, True, "normal", v)
    return "the window %dx%d, %d path cells" % (r[2], r[3], files_path_cells(files_layout(r, s, v), s))


# 1.5 stage 13: the Trash view, the question over it, the selected rename
# field and the two Files menus (tests/desktopdump.c's DUMP_* variants).
FILES_S13_SCENES = ("files_trash", "files_ask", "files_rename_sel", "files_menu_item", "files_menu_space")

# 1.5 stage 14b (notes (12), (14), (15)): This PC (Live; Disk with the CD
# drive, a card selected; read-only, a card hovered and Open's tooltip),
# box selection in the list and the grid, a drag (the drop target row and
# the badge). tests/desktopdump.c's scene_files_s14 draws the same.
FILES_S14_SCENES = ("files_thispc", "files_thispc_cd", "files_thispc_ro", "files_band", "files_band_grid",
                    "files_drag")
FILES_S15C_SCENES = ("files_tree", "files_cardpanel")     # 1.5 stage 15c

# 1.5 stage 15c (note (17)): the right-click menus' scenes on the taskbar
# (tests/desktopdump.c's scene_rmenus): kind, the point it opens at (from
# the screen's right edge and the taskbar's top, in dp; None: centred
# across), the row selected, the ring, the greyed rows.
RMENU_SCENES = {
    "rmenu_win": ("Window", (400, 300), 0, True, 0),
    "rmenu_winmax": ("Window maximised", (400, 300), 1, False, 0),
    "rmenu_taskmin": ("Taskbar button minimised", (300, 10), 2, False, 0),
    "rmenu_taskbar": ("taskbar", (200, 10), 0, False, 4),
    "rmenu_pccard": ("This PC card", (500, 400), 2, False, 0),        # 1.5 stage 15d: Properties is row 2
    "rmenu_loc": ("location", (600, 200), 0, False, 0),
    # 1.5 stage 15d (note (17)(c)): the path bar's, a text field's (by the keyboard, Paste greyed), the
    # Console window's, the Text Viewer's (Copy greyed).
    "rmenu_pathbar": ("path bar part", (600, 300), 1, False, 0),
    "rmenu_field": ("text field", (500, 300), 1, True, 4),
    "rmenu_console": ("Console window", (400, 200), 1, False, 0),
    "rmenu_viewer": ("Text Viewer", (300, 200), 1, False, 1),
    # 1.5 stage 15f (note (17)(e)): a window's taskbar button menu, a pin's button with no window.
    "rmenu_taskbtn": ("Taskbar button", (300, 10), 3, False, 0),
    "rmenu_taskpin": ("Taskbar pin", (300, 10), 1, False, 0),
}


def scene_rmenus(scr, tok, s, name):
    """tests/desktopdump.c's stage 15c menu scenes: the taskbar (09:41), a
    menu of RMENU_SCENES at its point (placed as the Files menus)."""
    W, H = scr.w, scr.h
    bar = work_h(H, s)                  # 1.6a R4-2c: the work area's end (desktopdump's l.bar.y)
    kind, (dx, dy), sel, ring, greyed = RMENU_SCENES[name]
    menu = menu_new(kind, s, menu_place_at(s, W, bar, W - px(dx, s), bar - px(dy, s), kind), greyed)
    menu["sel"], menu["ring"] = sel, ring
    taskbar(scr, tok, FIXED_CLOCK, "normal")
    menu_draw(scr, tok, menu)
    return "the %s menu at (%d, %d) %dx%d, row %d selected%s" % ((kind,) + menu["r"] + (sel, ", the ring on" if ring else ""))


S14_CARDS = {
    "files_thispc": ([(b"Memory (Live): /, /tmp", "memory", True, False, 4194304, 67108864),
                      (b"No disk in use", "disk", False, False, 0, 0)], -1, 0),
    "files_thispc_cd": ([(b"Memory: /, /tmp", "memory", True, False, 1048576, 67108864),
                         (b"Disk 0 'madire-test': /home", "disk", True, False, 2621440, 66060288),
                         (b"CD drive: not used", "cd", False, False, 0, 0)], 1, -1),
    "files_thispc_ro": ([(b"Memory: /, /tmp", "memory", True, False, 0, 67108864),
                         (b"Disk 1 'madire-test': /home (read-only)", "disk", True, True, 66060288, 66060288)], 1, 0),
}


def scene_files_s14(scr, tok, s, name):
    """tests/desktopdump.c's S14 scenes (FILES_S14_SCENES)."""
    import files_ref
    r = (px(16, s), px(4, s), px(FILES_W, s), px(FILES_H, s))     # 1.5 stage 15c: (16, 4) dp
    v = scene_files_view(r, s)
    L = files_layout(r, s, v)
    lv = v["list"]
    v.update({"hover": 0, "pressed": 0, "tip": 0, "renaming": False})
    for it in lv.items:
        it[5] = False
    extra = "the window %dx%d" % (r[2], r[3])
    if name.startswith("files_thispc") or name in FILES_S15C_SCENES:
        # 1.5 stage 15c: files_tree and files_cardpanel on files_thispc_cd's This PC (Disk mode).
        key = "files_thispc_cd" if name in FILES_S15C_SCENES else name
        cards, sel, hover = S14_CARDS[key]
        bar = {"files_thispc": "live", "files_thispc_cd": "none", "files_thispc_ro": "ro"}[key]
        L = files_layout(r, s, {"bar": bar, "thispc": True})     # 1.6a R3: the layout is the view's
        v["enabled"] = [True] * UF_BUTTONS
        for p in (UF_FORWARD, UF_UP, UF_LIST, UF_GRID):
            v["enabled"][p] = False
        v["enabled"][UF_OPEN] = sel >= 0 and cards[sel][2]      # a card that opens: the ones with a bar here
        v.update({"bar": bar, "thispc": True, "place": 8, "status": b"", "card_sel": sel, "card_hover": hover,
                  "cards": [{"name": n, "icon": ic, "bar": b, "ro": ro, "used": u, "total": t}
                            for n, ic, b, ro, u, t in cards],
                  "list": ListView("list", [], LIST_TITLES, L["content"], s),
                  "tip": UF_OPEN if name == "files_thispc_ro" else 0,
                  "pb": files_pathbar(L, s, files_ref.V_THISPC, b"/")})
        extra += ", %d cards" % len(cards)
        if name == "files_tree":            # 1.5 stage 15c: the tree unfolded (every card, note (17)(b))
            v.update({"tree_open": True,
                      "tree": [("memory", b"Memory"), ("disk", b"madire-test"), ("cd", b"CD drive")]})
            extra += ", the tree unfolded (3 rows)"
        elif name == "files_cardpanel":     # 1.5 stage 15c: the disk card's Properties
            cd = v["cards"][1]
            v.update({"mode": "panel", "panel_card": cd, "panel_icon": "disk",
                      "panel_card_values": [cd["name"], b"ext2", b"/home", files_ref.size_text(cd["used"]).encode(),
                                            files_ref.size_text(cd["total"] - cd["used"]).encode(),
                                            files_ref.size_text(cd["total"]).encode()]})
            extra += ", the disk card's panel"
    elif name in ("files_band", "files_band_grid"):
        c = L["content"]
        if name == "files_band":
            ax, ay, bx, by = c[0] + px(200, s), px(10, s), c[0] + px(400, s), px(80, s)
        else:
            lv.view = "grid"
            ax, ay, bx, by = c[0] + px(110, s), px(20, s), c[0] + px(290, s), px(120, s)
        list_band(lv, ax, ay, bx, by)
        v["band"] = list_band_rect(lv, ax, ay, bx, by)
        extra += ", %d selected" % sum(1 for it in lv.items if it[5])
    else:                               # files_drag: Notes.txt and Plan.md dragged onto Work
        lv.items[3][5] = lv.items[4][5] = True
        lv.drop = 1
    files_window(scr, tok, s, r, True, "normal", v)
    if name == "files_drag":
        b = lv.body()
        x, y = L["content"][0] + px(300, s), b[1] + px(28, s) + px(14, s)
        br = files_badge_rect(x, y, s, b"2 items")
        files_badge_draw(scr, tok, br, s, "textfile", b"2 items")
        extra += ", the badge at (%d, %d) %dx%d" % br
    return extra


def scene_storageicons(scr, tok, s):
    """tests/desktopdump.c's storageicons scene (1.5 stage 14b): This PC,
    the disk, the memory and the CD drive at 16 and 48 dp on surface.window,
    surface and surface.active."""
    fl = Flow(scr.w, 8, 4)
    k = 0
    for bg in ("surface.window", "surface", "surface.active"):
        for size in (16, 48):
            p = px(size, s)
            for name in ("thispc", "disk", "memory", "cd"):
                cell = fl.place(p + 4, p + 4)
                fill(scr, cell, tok[bg])
                icon(scr, name, cell[0] + 2, cell[1] + 2, p, tok["text"])
                k += 1
            fl.brk()
    return "%d colour icons, bottom %d" % (k, fl.bottom())
SCENE_TRASH_ROWS = [    # name, Original location, Deleted, icon (tests/desktopdump.c's trows)
    (b"Old Projects", b"Home > Documents", b"2026-11-20 09:15", "folder"),
    (b"notes.txt", b"Home", b"2026-11-20 10:41", "textfile"),
    (b"Project Link", b"... > Projects > 2026", b"2026-11-19 17:02", "link"),
    (b"lost.bin", b"(unknown original location)", b"(unknown date)", "file"),
]


def scene_files_s13(scr, tok, s, name):
    """tests/desktopdump.c's files_trash, files_ask, files_rename_sel,
    files_menu_item and files_menu_space scenes: the files scene's window
    changed as each says (the menus drawn above it at (300, 200) dp)."""
    import files_ref
    r = (px(16, s), px(4, s), px(FILES_W, s), px(FILES_H, s))     # 1.5 stage 15c: (16, 4) dp
    v = scene_files_view(r, s)
    L = files_layout(r, s, {"bar": "live", "trash": name in ("files_trash", "files_ask")})     # 1.6a R3
    if name in ("files_trash", "files_ask"):
        rows = [[n, None, loc, date, ic, i == 1] for i, (n, loc, date, ic) in enumerate(SCENE_TRASH_ROWS)]
        lv = ListView("list", rows, TRASH_TITLES, L["content"], s)
        lv.wide, lv.cursor = True, 1
        v.update({"list": lv, "trash": True, "place": 7, "renaming": False, "pressed": 0, "tip": 0,
                  "hover": UF_RESTORE_ALL if name == "files_trash" else 0, "status": b"4 items \xfa 300.0 MiB free on /",
                  "pb": files_pathbar(L, s, files_ref.V_TRASH, b"")})
        if name == "files_ask":
            v.update({"mode": "ask", "ask_line1": b"Empty the Trash?",
                      "ask_line2": b"4 items will be deleted permanently.", "ask_label": b"Empty Trash",
                      "ask_focus": 0, "ask_ring": True, "ask_state": ["normal", "hover"]})
    else:
        field = Field(b"Plan.md")
        field.sel = True
        field_fit_font(field, files_field_rect(v["list"], 4), s, font(s, False))
        sel = name == "files_rename_sel"
        v.update({"field": field, "renaming": sel, "hover": UF_PASTE if sel else 0, "pressed": 0,
                  "tip": UF_PASTE if sel else 0})
        v["chosen"][UF_HIDDEN] = name == "files_menu_space"
    files_window(scr, tok, s, r, True, "normal", v)
    if name in ("files_menu_item", "files_menu_space"):
        kind = "Files item" if name == "files_menu_item" else "Files space"
        m = menu_new(kind, s, menu_place_at(s, scr.w, work_h(scr.h, s), px(300, s), px(200, s), kind),
                     greyed=1 << 4 if kind == "Files item" else 0,       # 1.5 stage 15d: Paste is row 4
                     ticked=1 << 3 if kind == "Files space" else 0)
        if kind == "Files item":
            m["sel"] = 1
        else:
            m["sel"], m["ring"] = 0, True
        menu_draw(scr, tok, m)
    return "the window %dx%d, %d path cells" % (r[2], r[3], files_path_cells(L, s))


# 1.6a R3 (part 10): the header's "..." menu open (files_more), the window
# 480 dp wide with its buttons folded into "..." and the menu open
# (files_narrow), Work and Plan.md cut in the list and the grid (files_cut,
# files_cut_grid); tests/desktopdump.c's DUMP_MORE .. DUMP_CUT_GRID.
FILES_R3_SCENES = ("files_more", "files_narrow", "files_cut", "files_cut_grid")


def scene_files_r3(scr, tok, s, name):
    r = (px(16, s), px(4, s), px(480 if name == "files_narrow" else FILES_W, s), px(FILES_H, s))
    v = scene_files_view(r, s)
    lv = v["list"]
    if name == "files_cut_grid":
        lv.view, lv.cursor, lv.ring = "grid", 3, True
    for i, it in enumerate(lv.items):
        if name == "files_cut_grid":
            it[5] = i == 3
        del it[6:]
        it.append(name in ("files_cut", "files_cut_grid") and i in (1, 4))
    v.update({"renaming": False, "hover": 0, "pressed": 0, "tip": 0})
    files_window(scr, tok, s, r, True, "normal", v)
    L = files_layout(r, s, v)
    if name in ("files_more", "files_narrow"):
        rows, greyed, ticked = files_more_rows(v, L)
        menu_more_set(rows)
        x, y = files_more_point(L, s, r)
        m = menu_new("Files more", s, menu_place_at(s, scr.w, work_h(scr.h, s), x, y, "Files more"),
                     greyed=greyed, ticked=ticked)
        menu_draw(scr, tok, m)
        return "the \"...\" menu: %d rows (%d folded buttons) at (%d, %d); the window %dx%d" % (
            len(rows), len(L["fold"]), m["r"][0], m["r"][1], r[2], r[3])
    return "the window %dx%d, %d path cells" % (r[2], r[3], files_path_cells(L, s))


# ---- The menus, the M button and the Restart dialog (1.3 stage 5) ----

# kernel/display/ui_menu.h: size in dp, a header, the rows' tops and the
# dividers in dp, each row's label, icon and action.
MENU_DEFS = {
    # 1.5 stage 15b (D9): the M menu's Files row (Files' open-folder stroke icon). 1.5 stage 15e (note
    # (17)(d)): the M panel (its geometry: panel_*; the apps Files, Console, About, then the pins, then
    # Power...); 640 x 720 dp before it is fitted above the taskbar (the owner's decision, 2026-12-07).
    # 1.6a R4-3: the Medium size, 560 x 672 dp; no header row (the owner's Q8).
    "M": {"w": 560, "h": 672, "header": False, "rows": [], "dividers": [],
          # 1.6a S4c-2: Settings, the fourth app.
          "labels": [b"Files", b"Console", b"About", b"Settings", b"Power..."],
          "icons": ["open", "console", "about", "settings", "power"],
          "actions": ["files", "console", "about", "settings", "power"]},
    # 1.5 stage 15b (C6b, C7; the owner's S15 rows): the desktop menu with the Files features.
    # 1.6a D2 (R-18; CHANGED from 264 x 242 with New Folder and New File): View, Sort by and New open the
    # child menus below (MENU_CHILD).
    "desktop": {"w": 264, "h": 278, "header": False, "rows": [4, 40, 76, 121, 157, 202, 238], "dividers": [116, 197],
                "labels": [b"View", b"Sort by", b"Refresh", b"Paste", b"New", b"Open Console", b"About Madire OS"],
                "icons": ["grid", "list", None, "paste", "plus", "console", "about"],
                "actions": ["s_view", "s_sort", "f_refresh", "f_paste", "s_new", "console", "about"],
                "hints": [None, None, b"F5", b"Ctrl+V", None, None, None]},
    "View": {"w": 264, "h": 233, "header": False, "rows": [4, 40, 76, 121, 157, 193], "dividers": [116],
             "labels": [b"Large icons", b"Medium icons", b"Small icons", b"Auto arrange icons",
                        b"Align icons to grid", b"Show desktop icons"],
             "icons": [None] * 6, "actions": ["d_large", "d_medium", "d_small", "d_auto", "d_align", "d_show"],
             "hints": [b"Ctrl+Shift+2", b"Ctrl+Shift+3", b"Ctrl+Shift+4", None, None, None]},
    "Sort by": {"w": 264, "h": 152, "header": False, "rows": [4, 40, 76, 112], "dividers": [],
                "labels": [b"Name", b"Size", b"Item type", b"Date modified"], "icons": [None] * 4,
                "actions": ["d_sort_name", "d_sort_size", "d_sort_type", "d_sort_date"], "hints": [None] * 4},
    "New": {"w": 264, "h": 80, "header": False, "rows": [4, 40], "dividers": [], "labels": [b"Folder", b"File"],
            "icons": ["new_folder", "new_file"], "actions": ["f_new_folder", "f_new_file"], "hints": [None, None]},
    # 1.5 stage 13 (note (13)): the Files menus (ui_menu.h), with key hints.
    # 1.5 stage 15d (note (17)(c)): Copy as path, row 3.
    # 1.5 stage 15e (note (17)(d)): Pin to M panel, row 8 (its alternative in MENU_ALTS).
    # 1.5 stage 15f (note (17)(e)): Pin to taskbar, row 9 (its alternative in MENU_ALTS).
    "Files item": {"w": 264, "h": 404, "header": False,
                   "rows": [4, 49, 85, 121, 157, 202, 238, 283, 328, 364], "dividers": [44, 197, 278, 323],
                   "labels": [b"Open", b"Cut", b"Copy", b"Copy as path", b"Paste", b"Rename", b"Move to Trash",
                              b"Properties", b"Pin to M panel", b"Pin to taskbar"],
                   "icons": ["open", "cut", "copy", None, "paste", "rename", "place_trash", "about", "pin", "pin"],
                   "actions": ["f_open", "f_cut", "f_copy", "f_copy_path", "f_paste", "f_rename", "f_trash",
                               "f_properties", "pin", "tpin"],
                   "hints": [b"Enter", b"Ctrl+X", b"Ctrl+C", b"Ctrl+Shift+C", b"Ctrl+V", b"F2", b"Delete",
                             b"Alt+Enter", None, None]},
    # 1.5 stage 15b: Refresh (F5) before Show hidden files.
    "Files space": {"w": 264, "h": 206, "header": False, "rows": [4, 40, 85, 121, 166], "dividers": [80, 161],
                    "labels": [b"New Folder", b"New File", b"Paste", b"Refresh", b"Show hidden files"],
                    "icons": ["new_folder", "new_file", "paste", None, None],
                    "actions": ["f_new_folder", "f_new_file", "f_paste", "f_refresh", "f_hidden"],
                    "hints": [None, None, b"Ctrl+V", b"F5", None]},
    # 1.6 stage 3 (ui_menu.c's six kinds): the desktop menu and Files' empty-space menu with Undo, Redo or both
    # at the top (36 dp rows; the menu's own rows 45 dp lower for one, 81 dp for two); the rows' labels are the
    # menu's "top" (undo_menu_kind), "Undo"/"Redo" alone if none.
    **{k: {"w": 264, "h": h, "header": False, "rows": rows, "dividers": dv,
           "labels": top + base["labels"], "icons": [None] * len(top) + base["icons"],
           "actions": acts + base["actions"], "hints": hints + base["hints"]}
       # 1.6a D2 (CHANGED): the desktop menu's rows as above, 45 or 81 dp lower
       for base in ({"labels": [b"View", b"Sort by", b"Refresh", b"Paste", b"New", b"Open Console",
                                b"About Madire OS"],
                     "icons": ["grid", "list", None, "paste", "plus", "console", "about"],
                     "actions": ["s_view", "s_sort", "f_refresh", "f_paste", "s_new", "console", "about"],
                     "hints": [None, None, b"F5", b"Ctrl+V", None, None, None], "name": "desktop"},
                    {"labels": [b"New Folder", b"New File", b"Paste", b"Refresh", b"Show hidden files"],
                     "icons": ["new_folder", "new_file", "paste", None, None],
                     "actions": ["f_new_folder", "f_new_file", "f_paste", "f_refresh", "f_hidden"],
                     "hints": [None, None, b"Ctrl+V", b"F5", None], "name": "Files space"})
       for k, h, rows, dv, top, acts, hints in (
           (base["name"] + " undo",) + ((323, [4, 49, 85, 121, 166, 202, 247, 283], [44, 161, 242])
                                        if base["name"] == "desktop" else
                                        (251, [4, 49, 85, 130, 166, 211], [44, 125, 206])) +
           ([b"Undo"], ["f_undo"], [b"Ctrl+Z"]),
           (base["name"] + " redo",) + ((323, [4, 49, 85, 121, 166, 202, 247, 283], [44, 161, 242])
                                        if base["name"] == "desktop" else
                                        (251, [4, 49, 85, 130, 166, 211], [44, 125, 206])) +
           ([b"Redo"], ["f_redo"], [b"Ctrl+Y"]),
           (base["name"] + " undo redo",) + ((359, [4, 40, 85, 121, 157, 202, 238, 283, 319], [80, 197, 278])
                                             if base["name"] == "desktop" else
                                             (287, [4, 40, 85, 121, 166, 202, 247], [80, 161, 242])) +
           ([b"Undo", b"Redo"], ["f_undo", "f_redo"], [b"Ctrl+Z", b"Ctrl+Y"]))},
    "Trash item": {"w": 264, "h": 134, "header": False, "rows": [4, 49, 94], "dividers": [44, 89],
                   "labels": [b"Restore", b"Delete permanently", b"Properties"],
                   "icons": ["restore", "place_trash", "about"],
                   "actions": ["f_restore", "f_delete", "f_properties"], "hints": [None, b"Delete", b"Alt+Enter"]},
    "Trash space": {"w": 264, "h": 125, "header": False, "rows": [4, 40, 85], "dividers": [80],
                    "labels": [b"Restore all", b"Empty Trash", b"Show hidden files"],
                    "icons": ["restore", "place_trash", None],
                    "actions": ["f_restore_all", "f_empty", "f_hidden"], "hints": [None, None, None]},
    # 1.5 stage 15b: a desktop icon's menu (the Files item menu's rows) and the Trash icon's.
    "Desktop item": {"w": 264, "h": 404, "header": False,
                     "rows": [4, 49, 85, 121, 157, 202, 238, 283, 328, 364], "dividers": [44, 197, 278, 323],
                     "labels": [b"Open", b"Cut", b"Copy", b"Copy as path", b"Paste", b"Rename", b"Move to Trash",
                                b"Properties", b"Pin to M panel", b"Pin to taskbar"],
                     "icons": ["open", "cut", "copy", None, "paste", "rename", "place_trash", "about", "pin", "pin"],
                     "actions": ["f_open", "f_cut", "f_copy", "f_copy_path", "f_paste", "f_rename", "f_trash",
                                 "f_properties", "pin", "tpin"],
                     "hints": [b"Enter", b"Ctrl+X", b"Ctrl+C", b"Ctrl+Shift+C", b"Ctrl+V", b"F2", b"Delete",
                               b"Alt+Enter", None, None]},
    # 1.5 stage 15c (note (17)): the window menus, the taskbar's, This PC's, the locations'.
    "Window": {"w": 264, "h": 125, "header": False, "rows": [4, 40, 85], "dividers": [80],
               "labels": [b"Minimise", b"Maximise", b"Close"], "icons": ["minimise", "maximise", "close"],
               "actions": ["w_minimise", "w_maximise", "w_close"], "hints": [b"Super+Down", b"Super+Up", b"Alt+F4"]},
    "Window maximised": {"w": 264, "h": 125, "header": False, "rows": [4, 40, 85], "dividers": [80],
                         "labels": [b"Restore", b"Minimise", b"Close"], "icons": ["unmaximise", "minimise", "close"],
                         "actions": ["w_restore", "w_minimise", "w_close"], "hints": [b"Super+Down", None, b"Alt+F4"]},
    "Window min only": {"w": 264, "h": 89, "header": False, "rows": [4, 49], "dividers": [44],
                        "labels": [b"Minimise", b"Close"], "icons": ["minimise", "close"],
                        "actions": ["w_minimise", "w_close"], "hints": [b"Super+Down", b"Alt+F4"]},
    "Window close only": {"w": 264, "h": 44, "header": False, "rows": [4], "dividers": [], "labels": [b"Close"],
                          "icons": ["close"], "actions": ["w_close"], "hints": [b"Alt+F4"]},
    # 1.5 stage 15f (note (17)(e)): every taskbar button menu ends with Pin to taskbar after a divider.
    "Taskbar button minimised": {"w": 264, "h": 170, "header": False, "rows": [4, 40, 85, 130], "dividers": [80, 125],
                                 "labels": [b"Restore", b"Maximise", b"Close", b"Pin to taskbar"],
                                 "icons": ["restore", "maximise", "close", "pin"],
                                 "actions": ["w_unminimise", "w_maximise", "w_close", "tpin"],
                                 "hints": [None, None, None, None]},
    "Taskbar button minimised no maximise": {"w": 264, "h": 134, "header": False, "rows": [4, 49, 94],
                                             "dividers": [44, 89], "labels": [b"Restore", b"Close", b"Pin to taskbar"],
                                             "icons": ["restore", "close", "pin"],
                                             "actions": ["w_unminimise", "w_close", "tpin"], "hints": [None, None, None]},
    "taskbar": {"w": 304, "h": 116, "header": False, "rows": [4, 40, 76], "dividers": [],
                "labels": [b"Show the desktop", b"Minimise all", b"Restore all"],
                "icons": ["place_desktop", "minimise", "restore"],
                "actions": ["t_show_desktop", "t_min_all", "t_restore_all"],
                "hints": [b"Super+D", b"Super+M", b"Super+Shift+M"]},
    # 1.5 stage 15d: Copy as path (the card's mount point) on the card and on a sidebar place.
    "This PC card": {"w": 264, "h": 125, "header": False, "rows": [4, 40, 85], "dividers": [80],
                     "labels": [b"Open", b"Copy as path", b"Properties"], "icons": ["open", None, "about"],
                     "actions": ["f_open", "f_copy_path", "f_properties"], "hints": [b"Enter", None, b"Alt+Enter"]},
    "This PC space": {"w": 264, "h": 44, "header": False, "rows": [4], "dividers": [], "labels": [b"Refresh"],
                      "icons": [None], "actions": ["f_refresh"], "hints": [b"F5"]},
    "location": {"w": 264, "h": 125, "header": False, "rows": [4, 40, 85], "dividers": [80],
                 "labels": [b"Open", b"Copy as path", b"Properties"], "icons": ["open", None, "about"],
                 "actions": ["f_open", "f_copy_path", "f_properties"], "hints": [None, None, None]},
    "location open only": {"w": 264, "h": 44, "header": False, "rows": [4], "dividers": [], "labels": [b"Open"],
                           "icons": ["open"], "actions": ["f_open"], "hints": [None]},
    "location properties only": {"w": 264, "h": 44, "header": False, "rows": [4], "dividers": [],
                                 "labels": [b"Properties"], "icons": ["about"], "actions": ["f_properties"],
                                 "hints": [None]},
    "Trash place": {"w": 264, "h": 80, "header": False, "rows": [4, 40], "dividers": [],
                    "labels": [b"Open", b"Empty Trash"], "icons": ["open", "place_trash"],
                    "actions": ["f_open", "f_empty"], "hints": [None, None]},
    "Trash icon": {"w": 264, "h": 80, "header": False, "rows": [4, 40], "dividers": [],
                   "labels": [b"Open", b"Empty Trash"], "icons": ["open", "place_trash"],
                   "actions": ["f_open", "f_empty"], "hints": [b"Enter", None]},
    # 1.5 stage 15d (note (17)(c)): the path bar's menus (Copy address: the part pressed), a text
    # field's, the Console window's, the Text Viewer's, the About window's.
    "path bar part": {"w": 264, "h": 125, "header": False, "rows": [4, 40, 85], "dividers": [80],
                      "labels": [b"Open", b"Copy address", b"Properties"], "icons": ["open", None, "about"],
                      "actions": ["f_open", "f_copy_path", "f_properties"], "hints": [None, None, None]},
    "path bar folder shown": {"w": 264, "h": 89, "header": False, "rows": [4, 49], "dividers": [44],
                              "labels": [b"Copy address", b"Properties"], "icons": [None, "about"],
                              "actions": ["f_copy_path", "f_properties"], "hints": [None, None]},
    "text field": {"w": 264, "h": 197, "header": False, "rows": [4, 40, 76, 112, 157], "dividers": [152],
                   "labels": [b"Cut", b"Copy", b"Paste", b"Delete", b"Select all"],
                   "icons": ["cut", "copy", "paste", None, None],
                   "actions": ["e_cut", "e_copy", "e_paste", "e_delete", "e_select_all"],
                   "hints": [b"Ctrl+X", b"Ctrl+C", b"Ctrl+V", b"Delete", b"Ctrl+A"]},
    "Console window": {"w": 264, "h": 125, "header": False, "rows": [4, 40, 85], "dividers": [80],
                       "labels": [b"Copy", b"Paste", b"Select all"], "icons": ["copy", "paste", None],
                       "actions": ["e_copy", "e_paste", "e_select_all"],
                       "hints": [b"Ctrl+Shift+C", b"Ctrl+Shift+V", None]},
    "Text Viewer": {"w": 264, "h": 89, "header": False, "rows": [4, 49], "dividers": [44],
                    "labels": [b"Copy", b"Select all"], "icons": ["copy", None],
                    "actions": ["e_copy", "e_select_all"], "hints": [b"Ctrl+C", b"Ctrl+A"]},
    "About window": {"w": 264, "h": 44, "header": False, "rows": [4], "dividers": [], "labels": [b"Copy"],
                     "icons": ["copy"], "actions": ["e_copy"], "hints": [None]},
    # 1.5 stage 15e (note (17)(d)): an M panel app tile's menu, a pinned tile's.
    # 1.5 stage 15f (note (17)(e)): both gain Pin to taskbar.
    "M app tile": {"w": 264, "h": 89, "header": False, "rows": [4, 49], "dividers": [44],
                   "labels": [b"Open", b"Pin to taskbar"], "icons": ["open", "pin"], "actions": ["f_open", "tpin"],
                   "hints": [b"Enter", None]},
    "M pinned tile": {"w": 264, "h": 161, "header": False, "rows": [4, 40, 85, 121], "dividers": [80],
                      "labels": [b"Open", b"Copy as path", b"Unpin from M panel", b"Pin to taskbar"],
                      "icons": ["open", None, "unpin", "pin"], "actions": ["f_open", "f_copy_path", "unpin", "tpin"],
                      "hints": [b"Enter", None, None, None]},
    # 1.5 stage 15f (note (17)(e)): a shown window's taskbar button menus, a pin's button with no window.
    "Taskbar button": {"w": 264, "h": 170, "header": False, "rows": [4, 40, 85, 130], "dividers": [80, 125],
                       "labels": [b"Minimise", b"Maximise", b"Close", b"Pin to taskbar"],
                       "icons": ["minimise", "maximise", "close", "pin"],
                       "actions": ["w_minimise", "w_maximise", "w_close", "tpin"],
                       "hints": [b"Super+Down", b"Super+Up", b"Alt+F4", None]},
    "Taskbar button maximised": {"w": 264, "h": 170, "header": False, "rows": [4, 40, 85, 130], "dividers": [80, 125],
                                 "labels": [b"Restore", b"Minimise", b"Close", b"Pin to taskbar"],
                                 "icons": ["unmaximise", "minimise", "close", "pin"],
                                 "actions": ["w_restore", "w_minimise", "w_close", "tpin"],
                                 "hints": [b"Super+Down", None, b"Alt+F4", None]},
    "Taskbar button min only": {"w": 264, "h": 134, "header": False, "rows": [4, 49, 94], "dividers": [44, 89],
                                "labels": [b"Minimise", b"Close", b"Pin to taskbar"],
                                "icons": ["minimise", "close", "pin"], "actions": ["w_minimise", "w_close", "tpin"],
                                "hints": [b"Super+Down", b"Alt+F4", None]},
    "Taskbar button close only": {"w": 264, "h": 89, "header": False, "rows": [4, 49], "dividers": [44],
                                  "labels": [b"Close", b"Pin to taskbar"], "icons": ["close", "pin"],
                                  "actions": ["w_close", "tpin"], "hints": [b"Alt+F4", None]},
    "Taskbar pin": {"w": 264, "h": 89, "header": False, "rows": [4, 49], "dividers": [44],
                    "labels": [b"Open", b"Unpin from taskbar"], "icons": ["open", "unpin"],
                    "actions": ["f_open", "tunpin"], "hints": [b"Enter", None]},
    # 1.6a R3: the Files header's "..." menu, its rows set by menu_more_set (ui_menu_more_set).
    "Files more": {"w": 264, "h": 8, "header": False, "rows": [], "dividers": [], "labels": [], "icons": [],
                   "actions": [], "hints": []},
}

MENU_ROWS_MAX = 10                  # ui_menu.h's UI_MENU_ROWS_MAX
# 1.6a R3: a header button's action in the "..." menu (files_app.c's fa_more_act).
FILES_MORE_ACTS = {UF_NEWFOLDER: "f_new_folder", UF_NEWFILE: "f_new_file", UF_CUT: "f_cut", UF_COPY: "f_copy",
                   UF_PASTE: "f_paste", UF_TRASH: "f_trash", UF_TDELETE: "f_delete", UF_RESTORE: "f_restore",
                   UF_RESTORE_ALL: "f_restore_all", UF_EMPTY: "f_empty", UF_OPEN: "f_open", UF_RENAME: "f_rename",
                   UF_HIDDEN: "f_hidden", UF_VIEW: "f_view"}


def menu_more_set(rows):
    """ui_menu_more_set (1.6a R3): rows [(label, icon, action, hint,
    divider)], 36 dp apart from 4 dp; a divider (at most four; past four
    the row is kept without it, and never above the first row) 4 dp below
    the row above it and its row 5 dp below the divider; 264 dp wide, the
    last row's bottom + 4 dp tall."""
    d = {"w": 264, "header": False, "rows": [], "dividers": [], "labels": [], "icons": [], "actions": [],
         "hints": []}
    y = 4
    for label, icon, act, hint, div in rows[:MENU_ROWS_MAX]:
        if div and d["rows"] and len(d["dividers"]) < 4:
            d["dividers"].append(y + 4)
            y += 9
        d["rows"].append(y)
        d["labels"].append(label)
        d["icons"].append(icon)
        d["actions"].append(act)
        d["hints"].append(hint)
        y += 36
    d["h"] = y + 4
    MENU_DEFS["Files more"] = d


def files_more_rows(v, L):
    """files_app.c's fa_more_open (1.6a R3): the "..." menu of view v laid
    out as L: the header buttons that folded (L["fold"], from the left),
    then a folder's New File, Open (Enter), Rename (F2), a divider and Show
    hidden files (ticked while shown); the Trash's divider and Show hidden
    files; This PC's Refresh (F5). (rows, greyed, ticked), a button's row
    greyed while the button is."""
    rows, greyed, ticked = [], 0, 0
    own = [] if v.get("thispc") else [UF_HIDDEN] if v.get("trash") else [UF_NEWFILE, UF_OPEN, UF_RENAME, UF_HIDDEN]
    for p in list(L["fold"]) + own:
        n = len(rows)
        if p == UF_VIEW:
            grid = files_grid_shown(v)
            label, icon = (b"List view", "list") if grid else (b"Grid view", "grid")
        else:
            label, icon = FILES_BUTTONS[p], FILES_BUTTON_ICONS[p]
        hint = b"Enter" if p == UF_OPEN else b"F2" if p == UF_RENAME else None
        rows.append((label, icon, FILES_MORE_ACTS[p], hint, p == UF_HIDDEN))
        if not v["enabled"][p]:
            greyed |= 1 << n
        if p == UF_HIDDEN and v["chosen"][UF_HIDDEN]:
            ticked |= 1 << n
    if v.get("thispc"):
        rows.append((b"Refresh", None, "f_refresh", b"F5", False))
    keep = (1 << MENU_ROWS_MAX) - 1     # the kernel stops at UI_MENU_ROWS_MAX rows
    return rows[:MENU_ROWS_MAX], greyed & keep, ticked & keep


def files_more_point(L, s, win_r):
    """Where fa_more_open opens the menu: its right edge at the "..."
    button's, 4 dp below it, never left of the window."""
    b = L["button"][UF_MORE]
    return max(b[0] + b[2] - px(264, s), win_r[0]), b[1] + b[3] + px(4, s)

# 1.5 stage 15e: the rows with an alternative, shown while the menu's alt bit is set (ui_menu.c's menu_alts).
MENU_ALTS = {("Files item", 8): (b"Unpin from M panel", "unpin", "unpin"),
             ("Desktop item", 8): (b"Unpin from M panel", "unpin", "unpin"),
             # 1.5 stage 15f: Pin to taskbar's alternative (what it is on is pinned).
             **{(k, r): (b"Unpin from taskbar", "tunpin", "unpin")
                for k, r in (("Files item", 9), ("Desktop item", 9), ("M app tile", 1), ("M pinned tile", 3),
                             ("Taskbar button minimised", 3), ("Taskbar button minimised no maximise", 2),
                             ("Taskbar button", 3), ("Taskbar button maximised", 3), ("Taskbar button min only", 2),
                             ("Taskbar button close only", 1))}}

# ---- 1.5 stage 15e (note (17)(d)): the M panel (ui_menu.h; the owner's decision, 2026-12-07: Windows 11's size) ----
MENU_APPS, MENU_TILES_MAX, MENU_COLS = 4, 36, 6          # 1.6a S4c-2: 3, 35 before Settings
PANEL_PLACES = (b"Desktop", b"Documents", b"Downloads", b"Pictures", b"Music", b"Videos")
PANEL_PLACE_ICONS = ("desktop", "documents", "downloads", "pictures", "music", "videos")
# 1.6a R4-3 (CHANGED; the owner's decisions on R4-3's pre-code report, 26 Dec 2026): the sizes
# (ui_menu.c's panel_sizes: w, h, cell_w, cell_h, tile, in dp) and style 1, Grid (panel_styles: its
# parts top-down and their heights; 0: the rest), data-driven so styles 2-3 come in R5.
MPANEL_SMALL, MPANEL_MEDIUM, MPANEL_LARGE = 0, 1, 2
PANEL_SIZES = {0: (480, 560, 72, 76, 40), 1: (560, 672, 84, 84, 44), 2: (640, 680, 96, 88, 48)}
PANEL_STYLES = {0: (("search", 80), ("heading", 40), ("grid", 0), ("dots", 40), ("footer", 64))}
PANEL_RADIUS, PANEL_FIELD_Y, PANEL_FIELD_H, PANEL_SIDE, PANEL_ROW_H = 18, 24, 40, 24, 32
PANEL_TILE_Y, PANEL_TILE_R, PANEL_POWER_W = 6, 12, 144
PANEL_HEADING, PANEL_HEADING_SEARCH, PANEL_ALL = b"Pinned", b"Apps", b"All apps"
PANEL_NONE, PANEL_PLACEHOLDER = b"No apps match", b"Search apps"
QUERY_CAP = 32                                          # desktop.c's DESK_QUERY_CAP
PANEL_APP_ICONS = ("folder", "console", "about", "settings")   # the taskbar's (white silhouettes on their tiles)
PANEL_APP_TILES = tuple(TILE_RGB[k] for k in PANEL_APP_ICONS)


def panel_def(m):
    """ui_mpanel_size_def: the panel's size (Medium for any other)."""
    return PANEL_SIZES.get(m.get("psize", MPANEL_MEDIUM), PANEL_SIZES[MPANEL_MEDIUM])


def panel_size(s, bar, size=MPANEL_MEDIUM):
    """ui_menu_panel_size: the size's w x h dp, or as tall as fits above
    the taskbar with 8 dp above and below."""
    d = PANEL_SIZES.get(size, PANEL_SIZES[MPANEL_MEDIUM])
    return px(d[0], s), min(px(d[1], s), bar - 2 * px(8, s))


def menu_place_panel(s, bar, tiles=None, width=None, size=MPANEL_MEDIUM):
    """ui_menu_place_panel (1.6a R4-3, CHANGED from 8 dp from the left):
    centred across, kept 8 dp inside both sides (the left first); 8 dp
    above the taskbar."""
    w, h = panel_size(s, bar, size)
    m8 = px(8, s)
    x = (width - w) // 2
    x = min(x, width - m8 - w)
    x = max(x, m8)
    return (x, max(bar - m8 - h, 0), w, h)


def name_matches(name, q):
    """ui_menu_name_matches: q (bytes) starts a word of name, any case."""
    if not name or not q:
        return False
    name, q = name.lower(), q.lower()
    return any(name[i:i + len(q)] == q for i in range(len(name)) if i == 0 or name[i - 1:i] == b" ")


def panel_searching(m):
    return bool(m.get("query"))


def panel_search(m, query):
    """ui_menu_panel_search: the apps' matches (pins never match); page 0
    while searching. query None: search off (no field)."""
    m["query"] = query
    m["match"] = 0
    for k in range(min(MENU_APPS, m["tiles"])):
        if name_matches(MENU_DEFS["M"]["labels"][k], query):
            m["match"] |= 1 << k
    if panel_searching(m):
        m["page"] = 0


def panel_pos(m, k):
    if not 0 <= k < m["tiles"]:
        return -1
    if not panel_searching(m):
        return k
    if k >= MENU_APPS or not (m["match"] >> k) & 1:
        return -1
    return sum(1 for i in range(k) if (m["match"] >> i) & 1)


def panel_item(m, j):
    if not panel_searching(m):
        return j if 0 <= j < m["tiles"] else -1
    for k in range(min(MENU_APPS, m["tiles"])):
        if (m["match"] >> k) & 1:
            if j == 0:
                return k
            j -= 1
    return -1


def panel_shown(m):
    if not panel_searching(m):
        return m["tiles"]
    return sum(1 for k in range(min(MENU_APPS, m["tiles"])) if (m["match"] >> k) & 1)


def panel_part(m, p):
    """ui_menu_panel_part: the style's fixed parts down from the top to
    the part of height 0, then up from the bottom; that part the rest."""
    s, r = m["s"], m["r"]
    parts = PANEL_STYLES[m.get("pstyle", 0)]
    top, bottom, flex = r[1], r[1] + r[3], -1
    for i, (name, h) in enumerate(parts):
        if not h:
            flex = i
            break
        y1 = top + px(h, s)
        if name == p:
            return (r[0], top, r[2], y1 - top)
        top = y1
    for i in range(len(parts) - 1, flex, -1):
        name, h = parts[i]
        y0 = bottom - px(h, s)
        if name == p:
            return (r[0], y0, r[2], bottom - y0)
        bottom = y0
    if flex >= 0 and parts[flex][0] == p:
        return (r[0], top, r[2], max(bottom - top, 0))
    return (0, 0, 0, 0)


def panel_field(m):
    """ui_menu_panel_field: the search field (empty while search is off)."""
    pr = panel_part(m, "search")
    if m.get("query") is None or pr[2] <= 0 or pr[3] <= 0:
        return (0, 0, 0, 0)
    s = m["s"]
    x0, x1 = pr[0] + px(PANEL_SIDE, s), pr[0] + pr[2] - px(PANEL_SIDE, s)
    y0, y1 = pr[1] + px(PANEL_FIELD_Y, s), pr[1] + px(PANEL_FIELD_Y + PANEL_FIELD_H, s)
    return (x0, y0, x1 - x0, y1 - y0)


def panel_area(m):
    """ui_menu_panel_area: the tile area (the grid part)."""
    return panel_part(m, "grid")


def panel_fit(m):
    """The rows a page holds (at least 1)."""
    h, n = panel_area(m)[3], 0
    while px(panel_def(m)[3] * (n + 1), m["s"]) <= h:
        n += 1
    return max(n, 1)


def panel_per_page(m):
    return panel_fit(m) * MENU_COLS


def panel_pages(m):
    per = panel_per_page(m)
    return max((panel_shown(m) + per - 1) // per, 1)


def panel_page_of(m, row):
    j = panel_pos(m, row)
    return j // panel_per_page(m) if j >= 0 else -1


def panel_turn(m, page):
    """ui_menu_panel_turn: True if the page changed."""
    page = min(max(page, 0), panel_pages(m) - 1)
    if page == m["page"]:
        return False
    m["page"] = page
    return True


def panel_dot_cell(m, i):
    s, r = m["s"], m["r"]
    row = panel_part(m, "dots")
    dx = (panel_def(m)[0] - 16 * panel_pages(m)) // 2 + 16 * i
    x0, x1 = r[0] + px(dx, s), r[0] + px(dx + 16, s)
    return (x0, row[1], x1 - x0, row[3])


def panel_dot_at(m, x, y):
    n = panel_pages(m)
    for i in range(n if n > 1 else 0):
        if WM.inside(panel_dot_cell(m, i), x, y):
            return i
    return -1


def panel_tile_rect(m, k):
    """Tile k on the page shown (empty if it is on another)."""
    s, r = m["s"], m["r"]
    if panel_page_of(m, k) != m["page"]:
        return (0, 0, 0, 0)
    w, _, cw, ch, _ = panel_def(m)
    j = panel_pos(m, k) - m["page"] * panel_per_page(m)
    gx = (w - MENU_COLS * cw) // 2
    cx, cy = gx + cw * (j % MENU_COLS), ch * (j // MENU_COLS)
    x0, x1 = r[0] + px(cx, s), r[0] + px(cx + cw, s)
    top = panel_area(m)[1]
    y0, y1 = top + px(cy, s), top + px(cy + ch, s)
    return (x0, y0, x1 - x0, y1 - y0)


def panel_rect(m, k):
    """Tile k (k < tiles: its part in the tile area, empty if none),
    Power... (k == tiles: in the footer, 16 dp in from the right) or
    1.6a R4-3's All apps (k == tiles + 1: at the heading row's right)."""
    s, r, n = m["s"], m["r"], m["tiles"]
    wdp = panel_def(m)[0]
    if k < 0 or k > n + 1:
        return (0, 0, 0, 0)
    if k == n:
        f = panel_part(m, "footer")
        if f[2] <= 0 or f[3] <= 0:
            return f
        x0, x1 = r[0] + px(wdp - 16 - PANEL_POWER_W, s), r[0] + px(wdp - 16, s)
        y0, y1 = f[1] + px(12, s), f[1] + px(52, s)
        return (x0, y0, x1 - x0, y1 - y0)
    if k == n + 1:
        h = panel_part(m, "heading")
        if h[2] <= 0 or h[3] <= 0:
            return h
        x0, x1 = r[0] + px(wdp - PANEL_SIDE - 112, s), r[0] + px(wdp - PANEL_SIDE, s)
        return (x0, h[1], x1 - x0, px(PANEL_ROW_H, s))
    return panel_tile_rect(m, k)


def pin_tile(kind, path):
    """A pin's tile (files_app.c's fa_pin_icon): its name and icon from the
    kernel's "files: pin" line (kind D, F, L, E or N; the path as bytes)."""
    import files_ref
    parent, _, name = path.rpartition(b"/")
    if kind == "D":
        if parent == b"/home/user" and name in PANEL_PLACES:
            return name, PANEL_PLACE_ICONS[PANEL_PLACES.index(name)]
        return name, "folder"
    if kind == "L":
        return name, "link"
    if kind == "F" and files_ref.type_text(files_ref.K_FILE, name) == "Text file":
        return name, "textfile"
    return name, "file"


def grid_move(m, dx, dy):
    """ui_menu_grid_move (1.6a R4-3: over the places of the tiles shown,
    n of them, n standing for Power...; GRID_TO_FIELD from the first row
    with search on)."""
    tiles, n = m["tiles"], panel_shown(m)
    sel = m["sel"]
    i = n if sel == tiles else panel_pos(m, sel) if 0 <= sel < tiles else -1
    if i < 0:
        return panel_item(m, 0) if n > 0 else tiles
    j = i
    if dx:
        j = (i + 1) % (n + 1) if dx > 0 else (i + n) % (n + 1)
    elif dy > 0:
        j = n if n == 0 else 0 if i == n else i + MENU_COLS if i + MENU_COLS < n else n
    elif dy < 0:
        if i == n:
            j = n - 1 if n > 0 else n
        elif i - MENU_COLS >= 0:
            j = i - MENU_COLS
        else:
            return GRID_TO_FIELD if m.get("query") is not None else tiles
    return tiles if j == n else panel_item(m, j)


GRID_TO_FIELD = -2


def menu_place_m(s, bar, width=None, size=MPANEL_MEDIUM):
    return menu_place_panel(s, bar, MENU_APPS, width, size)     # 1.5 stage 15e: the M panel with its apps alone


def menu_place_at(s, width, bar, x, y, kind="desktop"):
    d = MENU_DEFS[kind]                 # 1.5 stage 13: ui_menu_place_kind for the Files menus
    w, h = px(d["w"], s), px(d["h"], s)
    return (max(min(x, width - w), 0), max(min(y, bar - h), 0), w, h)


# 1.6a D2 (ui_menu.h): the rows that open a child menu (by action), and the radio group whose ticked row
# shows a dot.
MENU_CHILD = {"s_view": "View", "s_sort": "Sort by", "s_new": "New"}
MENU_RADIO = ("d_large", "d_medium", "d_small")


def menu_place_child(kind, s, width, bar, parent, row):
    """1.6a D2 (ui_menu.h): child menu `kind` beside its parent (rectangle
    `parent`), its first row level with the parent's row: at the right if
    it fits there, else at the left if it fits there, else at the screen's
    right edge; moved up to end at the taskbar's top; never past 0."""
    d = MENU_DEFS[kind]
    w, h = px(d["w"], s), px(d["h"], s)
    right_of, left_of = parent[0] + parent[2], parent[0] - w
    if right_of + w <= width:
        x = right_of
    elif left_of >= 0:
        x = left_of
    else:
        x = width - w
    return max(x, 0), max(min(row[1] - px(d["rows"][0], s), bar - h), 0), w, h


def menu_new(kind, s, r, greyed=0, ticked=0, alt=0, pins=None):
    """1.5 stage 15e: alt (the rows showing their alternative); the M
    panel's pins [(name, icon)], its tiles the apps and the pins."""
    pins = list(pins or [])
    # 1.6a R4-3: the panel's size and style, its query (None: search off), matches, the field's focus.
    return {"kind": kind, "s": s, "r": r, "sel": -1, "ring": False, "greyed": greyed, "ticked": ticked, "alt": alt,
            "pins": pins, "tiles": MENU_APPS + len(pins), "page": 0, "psize": MPANEL_MEDIUM, "pstyle": 0,
            "query": None, "match": 0, "field": False}


def menu_count(m):
    """ui_menu_count: the M panel's tiles, Power... and All apps (1.6a
    R4-3), another menu's rows."""
    return m["tiles"] + 2 if m["kind"] == "M" else len(MENU_DEFS[m["kind"]]["rows"])


def menu_label(m, row):
    """Row `row`'s label as shown (desktop.c's desk_row_label; ui_menu_label_alt)."""
    d, k = MENU_DEFS[m["kind"]], m["kind"]
    if k == "M":
        if 0 <= row < MENU_APPS:
            return d["labels"][row]
        if row == m["tiles"]:
            return d["labels"][MENU_APPS]
        if row == m["tiles"] + 1:
            return PANEL_ALL                            # 1.6a R4-3 (desktop.c's desk_row_label)
        i = row - MENU_APPS
        return m["pins"][i][0] if 0 <= i < len(m["pins"]) else b"?"
    a = MENU_ALTS.get((k, row))
    if a and (m.get("alt", 0) >> row) & 1:
        return a[0]
    act = d["actions"][row] if 0 <= row < len(d["actions"]) else None
    if act in ("f_undo", "f_redo") and m.get("top"):            # 1.6 stage 3: ui_menu_label_top
        lab = m["top"][0 if act == "f_undo" else 1]
        if lab:
            return lab
    return d["labels"][row] if 0 <= row < len(d["labels"]) else b""


def menu_action(m, row):
    """ui_menu_row_action."""
    d, k = MENU_DEFS[m["kind"]], m["kind"]
    if k == "M":
        if 0 <= row < MENU_APPS:
            return d["actions"][row]
        if row == m["tiles"]:
            return "power"
        if row == m["tiles"] + 1:
            return "m_all"                              # 1.6a R4-3
        return "m_tile" if MENU_APPS <= row < m["tiles"] else None
    a = MENU_ALTS.get((k, row))
    if a and (m.get("alt", 0) >> row) & 1:
        return a[1]
    return d["actions"][row] if 0 <= row < len(d["actions"]) else None


def menu_labels(m):
    """Every row's label as shown, in order (tests/qmp_desktop.py's to:row@)."""
    return [menu_label(m, i) for i in range(menu_count(m))]


def files_menu_line(m, by_key):
    """1.5 stage 13: a Files menu's "opened" line (desktop.c's), without
    "desktop: ": the greyed and ticked rows as one 0/1 per row; by the
    keyboard, the row selected. 1.6a D2: by_key may be the reason itself
    (a key of WHY); the parent shown again after its child names its row
    too."""
    why = by_key if isinstance(by_key, str) else "keyboard" if by_key else "mouse"
    by_key = why in ("keyboard", "child")
    d = MENU_DEFS[m["kind"]]
    n = len(d["rows"])
    flags = lambda v: "".join("1" if (v >> k) & 1 else "0" for k in range(n))  # noqa: E731
    tail = ""
    if by_key:
        tail = ", %s selected" % menu_label(m, m["sel"]).decode() if m["sel"] >= 0 else ", no row selected"
    alt = " alt " + flags(m["alt"]) if m.get("alt") else ""        # 1.5 stage 15e: only when a row shows Unpin
    return "menu %s opened by %s at (%d, %d) %dx%d, greyed %s ticked %s%s%s" % (
        (MENU_NAMES.get(m["kind"], m["kind"]), WHY[why]) + tuple(m["r"]) + (flags(m["greyed"]), flags(m["ticked"]), alt,
                                                                            tail))


def menu_live(m, row):
    """ui_menu_row_live: the row exists and is not greyed (1.5 stage 13;
    1.5 stage 15e: the M panel's rows are never greyed)."""
    if not 0 <= row < menu_count(m):
        return False
    return m["kind"] == "M" or (row < 16 and not (m.get("greyed", 0) >> row) & 1)


def menu_row_rect(m, row):
    if m["kind"] == "M":
        return panel_rect(m, row)                       # 1.5 stage 15e: a tile, or Power...
    d, s, r = MENU_DEFS[m["kind"]], m["s"], m["r"]
    if not 0 <= row < len(d["rows"]):
        return (0, 0, 0, 0)
    e, t = px(1, s), d["rows"][row]
    y0, y1 = r[1] + px(t, s), r[1] + px(t + 36, s)
    return (r[0] + e, y0, r[2] - 2 * e, y1 - y0)


def menu_row_at(m, x, y):
    for i in range(menu_count(m)):
        if WM.inside(menu_row_rect(m, i), x, y):
            return i
    return -1


def menu_next(m, d):
    """ui_menu_next (1.5 stage 13: greyed rows skipped; -1 if all are)."""
    n = menu_count(m)
    at = m["sel"] if 0 <= m["sel"] < n else (n - 1 if d > 0 else 0)
    for _ in range(n):
        at = (at + (1 if d > 0 else n - 1)) % n
        if menu_live(m, at):
            return at
    return -1


def wordmark(scr, tok, pen, top, ts, r_heavy, r_light):
    """The wordmark "MADIRE OS" in text (make-wallpaper.py's capsule
    letters, the About window's way), its pen and cap top in 24.8."""
    track = K.fx(6)
    text_c = K.rgb(rgb3(tok["text"]))
    for i, ch in enumerate(MW.WORDMARK):
        a, polys = MW.kernel_glyph(ch)
        cov = {}
        placed = [[(pen + K.mul(qx, ts), top + K.mul(qy, ts)) for qx, qy in poly] for poly in polys]
        MW.polys_coverage(K, cov, placed, r_heavy if i < 6 else r_light, scr.w, scr.h)
        paint_k(scr, cov, lambda x: text_c)
        pen += K.mul(a + track, ts)


def panel_selected(scr, tok, m, t, row):
    """1.5 stage 15e: the selected tile's or Power...'s marks. 1.6a R4-3
    (CHANGED): a cell's plate (radius 8, inset 2 dp) and ring (radius 10,
    2 dp), a row's (Power..., All apps) plate and ring at its edge
    (radius 8)."""
    s = m["s"]
    g = px(2, s)
    fill_round_aa(scr, t if row else inflate(t, -g), px(8, s), tok["surface.active"], 256)
    if m["ring"]:
        frame_round_aa(scr, t, px(8 if row else 10, s), g, tok["accent"], 256)


def panel_label(scr, tok, f, t, y, most, label):
    """1.5 stage 15e: a tile's label centred across, cut to fit `most`
    pixels with "..." (ui_menu.c's panel_label)."""
    show = label
    if text_w(f, label) > most:
        k = min(len(label), 36)
        while True:
            show = label[:k] + b"..."
            if k == 0 or text_w(f, show) <= most:
                break
            k -= 1
    w = text_w(f, show)
    text(scr, f, t[0] + (t[2] - w) // 2, y, show, tok["text"])


def panel_field_draw(scr, tok, m, f, fr):
    """1.6a R4-3: the search field (ui_menu.c's panel_field): surface.side
    (radius 8); a 1 dp text.muted2 edge, or 2 dp accent while focused;
    the search icon (16 dp, muted) 12 dp in; the query (text) or the
    placeholder (text.muted2) 40 dp in; the caret after the query while
    focused."""
    s = m["s"]
    R, ip = px(8, s), px(16, s)
    fill_round_aa(scr, fr, R, tok["surface.side"], 256)
    edge = tok["accent"] if m["field"] else tok["text.muted2"]
    frame_round_aa(scr, fr, R, px(2 if m["field"] else 1, s), edge, 256)
    icon(scr, "search", fr[0] + px(12, s), fr[1] + (fr[3] - ip) // 2, ip, tok["text.muted"])
    typed = bool(m.get("query"))
    t = m["query"] if typed else PANEL_PLACEHOLDER
    tx, ty = fr[0] + px(40, s), fr[1] + (fr[3] - fheight(f)) // 2
    text(scr, f, tx, ty, t, tok["text"] if typed else tok["text.muted2"])
    if m["field"]:
        cx = tx + (text_w(f, t) if typed else 0) + px(1, s)
        fill(scr, (cx, ty, px(1, s), fheight(f)), tok["text"])


def panel_draw(scr, tok, m, backdrop=None, glass=256):
    """1.5 stage 15e: the M panel (ui_menu_draw_tiles). 1.6a R4-3
    (CHANGED; the owner's Q1-Q9): style 1 (Grid) of size m["psize"]: the
    rounded shape (radius 18) in surface.window over backdrop at glass
    (glass_round; none: plain at glass); the search field (search on); the
    heading row ("Pinned", or "Apps" while searching, bold; All apps, its
    text and chevron right-aligned); the tiles shown (the taskbar's tile
    paint, radius 12, 1 dp edge; the apps in their colours, the pins
    slate) with their labels (small) below; "No apps match" (muted) when
    nothing matches; the page dots; the footer (its divider, the avatar
    in accent with a bold "u", "user", Power...); the 1 dp edge in
    border.panel. No header row (Q8)."""
    d, s, r = MENU_DEFS["M"], m["s"], m["r"]
    pd = panel_def(m)
    R, e, sp = px(PANEL_RADIUS, s), px(1, s), px(16, s)
    glass_round(scr, r, R, tok["surface.window"], backdrop, glass, glass)
    f, fb, fs = font(s, False), font(s, True), font_small(s)
    fr = panel_field(m)
    if fr[2] > 0 and fr[3] > 0:
        panel_field_draw(scr, tok, m, f, fr)
    hr = panel_part(m, "heading")
    if hr[2] > 0 and hr[3] > 0:
        rh = px(PANEL_ROW_H, s)
        text(scr, fb, r[0] + px(PANEL_SIDE, s), hr[1] + (rh - fheight(fb)) // 2,
             PANEL_HEADING_SEARCH if panel_searching(m) else PANEL_HEADING, tok["text"])
        ar = panel_rect(m, m["tiles"] + 1)
        if m["sel"] == m["tiles"] + 1:
            panel_selected(scr, tok, m, ar, True)
        ix, tw = ar[0] + ar[2] - px(12, s) - sp, text_w(f, PANEL_ALL)
        icon(scr, "chevron", ix, ar[1] + (ar[3] - sp) // 2, sp, tok["text"])
        text(scr, f, ix - px(4, s) - tw, ar[1] + (ar[3] - fheight(f)) // 2, PANEL_ALL, tok["text"])
    tp, ty0 = px(pd[4], s), px(PANEL_TILE_Y, s)
    for k in range(m["tiles"]):
        tr = panel_tile_rect(m, k)
        if tr[2] <= 0 or tr[3] <= 0:
            continue
        if k == m["sel"]:
            panel_selected(scr, tok, m, tr, False)
        if k < MENU_APPS:
            lab, ic, tile = d["labels"][k], PANEL_APP_ICONS[k], PANEL_APP_TILES[k]
        else:
            lab, ic = m["pins"][k - MENU_APPS] if k - MENU_APPS < len(m["pins"]) else (b"", None)
            tile = None
        tb = (tr[0] + (tr[2] - tp) // 2, tr[1] + ty0, tp, tp)
        if ic:
            tile_paint(scr, tb, px(PANEL_TILE_R, s), tile, ic, False, e)
        panel_label(scr, tok, fs, tr, tb[1] + tb[3] + ty0, tr[2] - px(8, s), lab)
    ga = panel_area(m)
    if panel_searching(m) and panel_shown(m) == 0 and ga[2] > 0 and ga[3] > 0:
        nw = text_w(f, PANEL_NONE)
        text(scr, f, r[0] + (r[2] - nw) // 2, ga[1] + px(24, s), PANEL_NONE, tok["text.muted"])
    pages = panel_pages(m)
    for i in range(pages if pages > 1 else 0):          # the page dots
        cell = panel_dot_cell(m, i)
        d0, d1, e0, e1 = px(4, s), px(12, s), px(16, s), px(24, s)
        fill_round_aa(scr, (cell[0] + d0, cell[1] + e0, d1 - d0, e1 - e0), px(4, s),
                      tok["accent"] if i == m["page"] else tok["text.muted"], 256)
    ft = panel_part(m, "footer")
    if ft[2] > 0 and ft[3] > 0:
        x0, x1 = r[0] + px(16, s), r[0] + r[2] - px(16, s)
        fill(scr, (x0, ft[1], x1 - x0, e), tok["border"])
        av = px(32, s)
        a = (r[0] + px(PANEL_SIDE, s), ft[1] + (ft[3] - av) // 2, av, av)
        fill_round_aa(scr, a, av // 2, tok["accent"], 256)
        uw = text_w(fb, b"u")
        text(scr, fb, a[0] + (a[2] - uw) // 2, a[1] + (a[3] - fheight(fb)) // 2, b"u", tok["text.on.accent"])
        text(scr, f, a[0] + a[2] + px(12, s), ft[1] + (ft[3] - fheight(f)) // 2, b"user", tok["text"])
        pw = panel_rect(m, m["tiles"])
        if m["sel"] == m["tiles"]:
            panel_selected(scr, tok, m, pw, True)
        ty = pw[1] + (pw[3] - fheight(f)) // 2
        icon(scr, "power", pw[0] + px(16, s), pw[1] + (pw[3] - sp) // 2, sp, tok["text"])
        text(scr, f, pw[0] + px(44, s), ty, d["labels"][MENU_APPS], tok["text"])
    frame_round_aa(scr, r, R, e, tok["border.panel"], 256)


def menu_draw(scr, tok, m, backdrop=None, glass=256):
    """A menu (ui_menu.h's rules); 1.6a R4-3: the M panel's backdrop and
    glass (ui_menu_set_glass's; another menu ignores them)."""
    if m["kind"] == "M":
        return panel_draw(scr, tok, m, backdrop, glass)     # 1.5 stage 15e: the M panel
    d, s, r = MENU_DEFS[m["kind"]], m["s"], m["r"]
    R, e = px(6, s), px(1, s)
    fill_round(scr, r, R, 15, tok["surface"])
    if d["header"]:
        P, hy, hh = px(24, s), r[1] + px(4, s), px(52, s) - px(4, s)
        icon(scr, "M", r[0] + px(16, s), hy + (hh - P) // 2, P, tok["accent"])
        wordmark(scr, tok, (r[0] + px(52, s)) << 8, (hy + (hh - px(10, s)) // 2) << 8, K.fx(10 * s, 56),
                 K.fx(500 * s, 2576), K.fx(250 * s, 2576))
    for dv in d["dividers"]:
        y0, y1 = r[1] + px(dv, s), r[1] + px(dv + 1, s)
        x0, x1 = r[0] + px(16, s), r[0] + px(d["w"] - 16, s)
        fill(scr, (x0, y0, x1 - x0, y1 - y0), tok["border"])
    f = font(s, False)
    for i, label_text in enumerate(d["labels"]):
        row = menu_row_rect(m, i)
        if i == m["sel"]:
            keep = scr.clip
            scr.clip = meet(keep, row)
            if scr.clip is not None:
                fill_round(scr, inflate(r, -e), max(R - e, 0), 15, tok["surface.active"])
            scr.clip = keep
            g, inset_px = px(2, s), px(4, s)
            fill(scr, (row[0], row[1] + inset_px, g, row[3] - 2 * inset_px), tok["accent"])
            if m["ring"]:
                frame_round(scr, (row[0] + g, row[1], row[2] - 2 * g, row[3]), px(4, s), g, 15, tok["accent"])
        ip = px(16, s)
        grey, tick = (m.get("greyed", 0) >> i) & 1, (m.get("ticked", 0) >> i) & 1     # 1.5 stage 13
        fg = tok["text.muted" if grey else "text"]
        ic = "check" if tick else d["icons"][i]
        a = MENU_ALTS.get((m["kind"], i))                   # 1.5 stage 15f: its alternative's icon
        if not tick and a and (m.get("alt", 0) >> i) & 1:
            ic = a[2]
        act = d["actions"][i]
        if tick and act in MENU_RADIO:      # 1.6a D2: a disc 8 dp across, centred in the icon's 16 dp
            x0, x1 = r[0] + px(20, s), r[0] + px(28, s)
            fill_round_aa(scr, (x0, row[1] + (row[3] - (x1 - x0)) // 2, x1 - x0, x1 - x0), px(4, s),
                          tok["text.muted" if grey else "accent"], 256)
            ic = None
        if act in MENU_CHILD:               # 1.6a D2: the chevron where a hint would end
            icon(scr, "chevron", r[0] + px(d["w"] - 16, s) - ip, row[1] + (row[3] - ip) // 2, ip, tok["text.muted"])
        if ic:
            icon(scr, ic, r[0] + px(16, s), row[1] + (row[3] - ip) // 2, ip, fg)
        ty = row[1] + (row[3] - fheight(f)) // 2
        text(scr, f, r[0] + px(44, s), ty, menu_label(m, i), fg)        # 1.5 stage 15e: its alternative's
        hint = d.get("hints", [None] * 9)[i]
        if hint:
            text(scr, f, r[0] + px(d["w"] - 16, s) - text_w(f, hint), ty, hint, tok["text.muted"])
    frame_round(scr, r, R, e, 15, tok["border.panel"])


DIALOG_LINES = (b"Shut down or restart Madire OS?", b"Files in Live mode are lost.")
# 1.5 stage 6: the power dialog's buttons left to right (Tab's order), then
# its close button, as the desktoplog lines name them.
DIALOG_PARTS = ("Cancel", "Restart", "Shut down", "the close button")
DIALOG_LABELS = (b"Cancel", b"Restart", b"Shut down")
DIALOG_HITS = ("cancel", "restart", "shutdown")


def dialog_new(w, h, s, ring):
    """The power dialog (ui_dialog.h) on a w x h screen: centred above
    the taskbar, Cancel focused, the ring as given, every button normal."""
    dw, dh, bar = px(360, s), px(172, s), work_h(h, s)     # 1.6a R4-2c: the work area's end
    return {"r": ((w - dw) // 2, max((bar - dh) // 2, 0), dw, dh), "s": s, "focus": 0, "ring": ring,
            "btn": ["normal", "normal", "normal"], "close": "normal"}


def dialog_button(r, s, b):
    """Button b (0 Cancel, 1 Restart, 2 Shut down): 96 dp wide from 32,
    136 or 240 dp across, from 116 to 148 dp down."""
    a = (32, 136, 240)[b]
    x0, x1 = px(a, s), px(a + 96, s)
    return (r[0] + x0, r[1] + px(116, s), x1 - x0, px(148, s) - px(116, s))


def dialog_hit(dlg, x, y):
    r, s = dlg["r"], dlg["s"]
    if not WM.inside(r, x, y):
        return None
    tb = px(32, s)
    if WM.inside((r[0] + r[2] - tb, r[1], tb, tb), x, y):
        return "close"
    for b, name in enumerate(DIALOG_HITS):
        if WM.inside(dialog_button(r, s, b), x, y):
            return name
    return "body"


def dialog_draw(scr, tok, s, dlg):
    """The dialog: a window (always active) with its text and buttons
    (Cancel and Restart in the neutral style, Shut down in the accent
    style, bold)."""
    t = tok
    st = [([t["surface.active"], t["surface.hover"], t["accent.pressed"]], [t["text"]] * 3, False, 4, 15),
          ([t["accent"], t["accent.hover"], t["accent.pressed"]], [t["text.on.accent"], t["text.on.accent"], t["text"]],
           True, 4, 15)]

    def client(scr_, r):
        f = font(s, False)
        text(scr_, f, r[0] + px(24, s), r[1] + px(56, s), DIALOG_LINES[0], tok["text"])
        text(scr_, f, r[0] + px(24, s), r[1] + px(76, s), DIALOG_LINES[1], tok["text"])
        for b in (0, 1, 2):
            button(scr_, tok, dialog_button(r, s, b), st[1 if b == 2 else 0], dlg["btn"][b],
                   dlg["ring"] and dlg["focus"] == b, s, lab=DIALOG_LABELS[b])
    # 1.6a R3: the v0.3 frame (ui_dialog_draw through ui_window_draw_fx), opaque (Q1)
    window(scr, tok, s, dlg["r"], b"Power", "power", True, dlg["close"], client,
           {"buttons": set(), "min": "normal", "max": "normal", "maximised": False, "size": None, "fx": True})


# 1.5 stage 15e: the M menu is the M panel.
MENU_NAMES = {"M": "M panel", "desktop": "desktop", "Files item": "Files item", "Files space": "Files space",
              "Trash item": "Trash item", "Trash space": "Trash space",        # 1.5 stage 13
              "Desktop item": "Desktop item", "Trash icon": "Trash icon",      # 1.5 stage 15b
              **{k: k for k in ("Window", "Window maximised", "Window min only", "Window close only",
                                "Taskbar button minimised", "Taskbar button minimised no maximise", "taskbar",
                                "This PC card", "This PC space", "location", "location open only",
                                "location properties only", "Trash place")},       # 1.5 stage 15c
              **{k: k for k in ("path bar part", "path bar folder shown", "text field", "Console window",
                                "Text Viewer", "About window")},                    # 1.5 stage 15d
              **{k: k for k in ("M app tile", "M pinned tile")},                   # 1.5 stage 15e
              **{k: k for k in ("Taskbar button", "Taskbar button maximised", "Taskbar button min only",
                                "Taskbar button close only", "Taskbar pin")},      # 1.5 stage 15f
              "Files more": "Files more",                                           # 1.6a R3: the header's "..."
              **{k: k for k in ("View", "Sort by", "New")},                         # 1.6a D2: the child menus
              **{b + t: b for b in ("desktop", "Files space")                       # 1.6 stage 3: logged as
                 for t in (" undo", " redo", " undo redo")}}                       # the menu without the rows


def undo_menu_kind(kind, top):
    """1.6 stage 3 (ui_menu_undo_kind): the desktop menu or Files' empty-
    space menu with the Undo row, the Redo row or both at the top: top is
    (undo label, redo label), None for an empty list."""
    if kind not in ("desktop", "Files space") or not top or (not top[0] and not top[1]):
        return kind
    return kind + (" undo redo" if top[0] and top[1] else " undo" if top[0] else " redo")
WHY = {"keyboard": "the keyboard",      # 1.5 stage 13: a Files menu by the Menu key or Shift+F10
       "mouse": "the mouse", "key": "the Super key", "esc": "Esc", "outside": "a click outside",
       "windows": "the Super key", "m": "the M button", "chosen": "a row chosen", "cancel": "Cancel",
       "close": "the close button", "apps": "the App grid button",     # 1.6a R4-3: the last
       # 1.6a D2: a child menu opened by a rest, closed by Left or for another row; its parent shown again
       "rest": "a rest on its row", "left": "Left", "another": "another row", "child": "its child menu closing"}
KEYS = {"up": "up", "down": "down", "ret": "enter", "kp_enter": "enter", "tab": "tab", "esc": "esc",
        "meta_l": "windows", "meta_r": "windows",
        "left": "left", "right": "right",             # 1.5 stage 15e: the M panel's grid (the Menu key: key())
        "pgup": "pgup", "pgdn": "pgdn"}


class DeskKeys:
    """1.5 stage 9b: kernel/display/deskkeys_core.h written again: the Super
    key (opens the M menu on its release, alone) and the window shortcuts.
    key() takes a qcode and the modifiers held (qmp_desktop.py's mods);
    QEMU sends Pause only when it is pressed, so its release is no event."""

    SUPER = {"meta_l": 1, "meta_r": 2}
    WITH_SUPER = {"up": "up", "down": "down", "left": "left", "right": "right", "pause": "about",
                  "d": "show_desktop", "e": "files",          # 1.5 stage 12: Super+E opens Files
                  "t": "taskbar",                             # 1.5 stage 15f: Super+T, the taskbar's focus
                  "i": "settings"}                            # 1.6a S4c-2: Super+I opens Settings

    def __init__(self):
        self.held, self.other = 0, False

    def pointer(self):
        if self.held:
            self.other = True

    def lost(self):
        """A key event dropped (the kernel's keyboard_dropped() moved)."""
        self.held, self.other = 0, False

    @staticmethod
    def console_chord(qcode, pressed, mods):
        """1.6 stage 2 (deskkeys_console_chord): T pressed with Ctrl and Alt
        held and Shift not (proposal (c): the exact chord)."""
        return pressed and qcode == "t" and bool(mods & {"ctrl", "ctrl_r"}) and \
            bool(mods & {"alt", "alt_r"}) and not mods & {"shift", "shift_r"}

    @staticmethod
    def console_refusal(dlg_open, switching, console_focused, gesture):
        """1.6 stage 2 (deskkeys_console_refusal): why Ctrl+Alt+T does
        nothing now, or None."""
        if dlg_open:
            return "the power dialog is open"
        if switching:
            return "Alt+Tab is switching"
        if console_focused:
            return "the Console window is focused"
        if gesture:
            return "a drag is in progress"
        return None

    def key(self, qcode, pressed, mods, menu_open, dlg_open, switching, focused, console_focused=False,
            gesture=False):
        """"pass", "taken", "none" (no kernel event: Pause's release),
        "menu" or a shortcut name for WM.shortcut; 1.6 stage 2: "console"
        (Ctrl+Alt+T) or "console_refused" (taken: deskkeys_console_refusal
        gives the reason)."""
        if qcode == "pause" and not pressed:
            return "none"
        bit = self.SUPER.get(qcode)
        if bit:
            if pressed:
                if self.held & bit:
                    return "taken"
                if not self.held:
                    self.other = False
                self.held |= bit
                return "taken"
            if not self.held & bit:
                return "taken"
            self.held &= ~bit
            if self.held:
                return "taken"
            alone, self.other = not self.other, False
            return "menu" if alone and not dlg_open else "taken"
        if self.held:
            if not pressed:
                return "pass"
            self.other = True
            if dlg_open:
                return "taken"
            if qcode == "m":
                return "restore_all" if mods & {"shift", "shift_r"} else "minimise_all"
            return self.WITH_SUPER.get(qcode, "taken")
        if qcode == "f4" and pressed and mods & {"alt", "alt_r"} and not mods & {"ctrl", "ctrl_r"}:
            if switching or menu_open or dlg_open or not focused:
                return "taken"
            return "close"
        if self.console_chord(qcode, pressed, mods):     # 1.6 stage 2
            if self.console_refusal(dlg_open, switching, console_focused, gesture):
                return "console_refused"
            return "console"
        return "pass"


class Menus:
    """ui_menus.h's rules written again: the pointer and the keys on the
    menus and the dialog, before the window manager (WM); each change kept
    as the kernel's desktoplog line would say it, in the kernel's order.
    1.5 stage 9b: it holds the Super key's state (dk, DeskKeys), which
    every mouse button press reaches first (desktop_pointer)."""

    def __init__(self, wm):
        self.wm = wm
        self.dk = DeskKeys()
        self.menu, self.dlg = None, None
        self.x, self.y = wm.x, wm.y
        self.moved = False
        self.left, self.press = False, None
        self.m_state = "normal"
        self.done, self.restart, self.shutdown = None, False, False
        self.events = []
        # 1.5 stage 15b: the desktop menu's greyed rows when it opens and
        # whether (x, y) is on a desktop icon (the caller's view of the
        # kernel's Desktop folder and clipboard; desktop.c's desk_greyed).
        self.desk_greyed = lambda: 0
        self.icon_at = lambda x, y: False
        # 1.6 stage 3: the undo and redo lists' top rows as the session
        # states them (qmp_desktop.py's utop: step): (undo label, redo
        # label), None for an empty list; empty at every boot.
        self.utop = (None, None)
        # 1.5 stage 15c: the window menu's window; the clock's box (no menu there).
        self.menu_win = None
        # 1.5 stage 15e: the M panel's pins when it opens [(name, icon)] (the
        # caller's: the kernel's "files: pins" lines); the panel kept under a
        # tile's menu; the tile a tile's menu is about; the tile a pinned
        # tile's choice left (done_tile).
        self.panel_pins = lambda: []
        # 1.5 stage 15f: a pinned tile's key for its Pin to taskbar row (the
        # kernel's: the pin's path, never an app's name; files_app_tile_key).
        self.tile_key = lambda tile: "pin %d" % tile
        self.panel, self.menu_tile, self.done_tile = None, -1, -1
        self.menu_pin, self.done_pin, self.done_win = -1, -1, None     # 1.5 stage 15f
        # 1.6a R4-3: the M panel's size (desktop.c's mpanel= test option) and
        # its query (the state page's; None: search off, the boot option
        # search=nomem), at most QUERY_CAP - 1 characters.
        self.mpanel_size, self.search = MPANEL_MEDIUM, b""
        # 1.6a R4-3: the App grid (ui_menus.h's rules): open or not, its
        # state (agrid_new's), the item a left press is on, its query
        # (None: search off, as the M panel's), the App grid button's
        # state; grid_was: the grid was open when the last packet came
        # (desktop.c keeps that packet from the window manager and Files).
        self.grid_open, self.grid, self.grid_press, self.grid_search = False, None, -1, b""
        self.apps_state, self.grid_was = "normal", False
        # 1.6a D2 (ui_menus.h's child menus): the menu whose child is open
        # (`menu` is the child then), or None; the parent row the pointer
        # last came to (-1), and whether its child waits for the rest (the
        # caller says when it is over: rested()); (greyed, ticked) of a
        # child's rows (the caller's; here: Medium, aligned, shown).
        self.parent, self.rest_row, self.rest = None, -1, False
        self.child_bits = lambda kind: (0, 0x32 if kind == "View" else 0)

    # ---- 1.6a D2: the child menus ----

    def grey_parents(self):
        """A menu opened: a row whose child has no live row is greyed."""
        for i, act in enumerate(MENU_DEFS[self.menu["kind"]]["actions"] if self.menu["kind"] != "M" else ()):
            if act in MENU_CHILD:
                live = (1 << len(MENU_DEFS[MENU_CHILD[act]]["rows"])) - 1
                if self.child_bits(MENU_CHILD[act])[0] & live == live:
                    self.menu["greyed"] |= 1 << i

    def child_open(self, row, why):
        """Row `row`'s child opens; by the keyboard its first live row is
        selected. True if it did."""
        m = self.menu
        kind = MENU_CHILD.get(menu_action(m, row)) if m["kind"] != "M" and row >= 0 else None
        if kind is None or self.parent is not None or not menu_live(m, row):
            return False
        r = menu_place_child(kind, m["s"], self.wm.w, self.wm.bar, m["r"], menu_row_rect(m, row))
        m["sel"], m["ring"] = row, False
        greyed, ticked = self.child_bits(kind)
        self.parent, self.menu = m, menu_new(kind, m["s"], r, greyed, ticked)
        if why == "keyboard":
            self.menu["sel"], self.menu["ring"] = menu_next(self.menu, 1), True
        self.rest, self.rest_row = False, row
        self.ev(files_menu_line(self.menu, why))
        return True

    def child_drop(self, why):
        """The child closed: its parent is the menu again."""
        self.ev("menu %s closed (%s)" % (self.name(), WHY[why]))
        self.menu, self.parent, self.rest = self.parent, None, False

    def child_back(self, why, row, ring):
        """The child closed alone, the parent's row `row` selected."""
        self.child_drop(why)
        self.menu["sel"], self.menu["ring"] = row, ring
        self.ev(files_menu_line(self.menu, "child"))

    def rest_on(self, row):
        """A move: onto row `row` of a menu, if it waits (else -1). Moves
        on the same row change nothing."""
        if row != self.rest_row:
            self.rest_row, self.rest = row, row >= 0

    def rested(self):
        """The pointer has rested on rest_row for 200 ms."""
        self.rest = False
        if self.parent is not None:
            self.child_back("another", self.rest_row, False)
        self.child_open(self.rest_row, "rest")
        self.update_m()

    def parent_pointer(self, down, up):
        """The pointer on the parent, beside its open child."""
        row = menu_row_at(self.parent, self.x, self.y)
        if row == self.parent["sel"] or not menu_live(self.parent, row):
            row = -1                                    # its open row, a greyed one, a divider: nothing
        if not self.menu["ring"]:
            self.select(-1, False)
        if self.moved and not self.left:
            self.rest_on(row)
        if down and not self.left:
            self.left, self.press, self.rest = True, "menu", False
            if row >= 0:
                self.child_back("another", row, False)
        if up and self.left:
            self.release()

    # 1.6a R4-2c: the M button's cell and the clock's box where the dock
    # last put them (desktop.c's desk_dock_moved tells the menus).
    @property
    def m_cell(self):
        return self.wm.dock_layout()["m_cell"]

    @property
    def apps_cell(self):
        """1.6a R4-3: the App grid button's cell (the dock's last item)."""
        return self.wm.dock_layout()["apps"]

    def over_apps(self):
        return WM.inside(self.apps_cell, self.x, self.y)

    # ---- 1.6a R4-3: the App grid (ui_menus.c's menus_grid_*; the lines desktop.c logs) ----

    def grid_label(self, k):
        return MENU_DEFS["M"]["labels"][k].decode() if 0 <= k < MENU_APPS else "?"

    def grid_select(self, k, by_key):
        g = self.grid
        if g["sel"] == k and g["by_key"] == by_key:
            return
        g["sel"], g["by_key"] = k, by_key
        if k < 0:
            self.ev("App grid: nothing selected")
        else:
            self.ev("App grid: %s selected (%s)" % (self.grid_label(k), "the keyboard" if by_key else "the pointer"))

    def grid_field(self, on):
        g = self.grid
        if (on and g["query"] is None) or g["field"] == on:
            return
        g["field"] = on
        if on:
            self.grid_select(-1, False)
            self.ev("App grid: the search field focused")

    def grid_page_to(self, page):
        g = self.grid
        if not agrid_turn(g, page):
            return
        self.ev("App grid page %d of %d" % (g["page"] + 1, agrid_pages(g)))
        sel = g["sel"]
        if sel >= 0 and agrid_page_of(g, sel) != g["page"]:
            first = next((k for k in range(g["n"]) if agrid_page_of(g, k) == g["page"]), -1)
            self.grid_select(first if g["by_key"] else -1, g["by_key"])

    def grid_query(self, clear, ch):
        if self.grid_search is None:
            return
        q = b"" if clear else self.grid_search[:-1] if ch == b"\b" else \
            self.grid_search + ch if len(self.grid_search) + 1 < QUERY_CAP else self.grid_search
        self.grid_search = q
        g = self.grid
        agrid_search(g, q)
        first = agrid_first(g) if agrid_searching(g) else -1     # 1.6a R4-3: typing wins
        if first < 0:
            self.grid_select(-1, False)
        if agrid_searching(g):
            n = agrid_shown(g)
            self.ev("App grid search '%s': %d %s" % (q.decode(), n, "app" if n == 1 else "apps"))
        else:
            self.ev("App grid search cleared")
        if first >= 0:
            self.grid_select(first, True)

    def open_grid(self, by_key):
        """ui_menus_open_grid: the query cleared (search on), the first
        item selected by the keyboard."""
        if self.grid_open or self.menu or self.dlg:
            return
        if self.grid_search is not None:
            self.grid_search = b""
        g = self.grid = agrid_new(self.wm.s, self.wm.w, self.wm.h, self.wm.bar, MENU_APPS, self.grid_search)
        if by_key:
            g["sel"], g["by_key"] = agrid_first(g), True
        self.grid_open, self.grid_press = True, -1
        self.ev("App grid opened by %s, %d apps, %d x %d a page%s" % (
            "the keyboard" if by_key else "the mouse", g["n"], agrid_cols(g), agrid_rows(g),
            ", %s selected" % self.grid_label(g["sel"]) if g["sel"] >= 0 else ""))

    def grid_close(self, why):
        if not self.grid_open:
            return
        self.grid_open, self.grid_press = False, -1
        self.ev("App grid closed (%s)" % WHY[why])
        self.wm_follows()

    def grid_choose(self, k):
        self.ev("App grid: %s chosen" % self.grid_label(k))
        self.grid_close("chosen")
        if 0 <= k < MENU_APPS:
            self.app(k)

    def grid_pointer(self, down, up, right):
        """menus_grid_pointer: a packet while the App grid is open."""
        g, x, y = self.grid, self.x, self.y
        at = -1 if self.over_apps() or self.over_m() else agrid_at(g, x, y)     # the taskbar is over the grid
        if self.moved and at >= 0:                      # 1.6a R4-3: only a move changes the selection
            self.grid_select(at, False)
        elif self.moved and not g["by_key"]:
            self.grid_select(-1, False)
        if down and not self.left:
            self.left, self.grid_press = True, -1
            if self.over_apps():
                self.press = "apps"
            elif self.over_m():
                self.grid_close("m")
                self.press = "m"
            elif at >= 0:
                self.press, self.grid_press = "grid", at
            elif WM.inside(agrid_field(g), x, y):
                self.press = "grid"
                self.grid_field(True)
            elif agrid_dot_at(g, x, y) >= 0:
                self.press = "grid"
                self.grid_page_to(agrid_dot_at(g, x, y))
            else:
                self.press = "outside"
                self.grid_close("outside")              # the empty-click close
        elif right and not self.left and at < 0:
            self.grid_close("outside")
        if up and self.left:
            if self.press == "grid":
                k = self.grid_press
                self.left, self.press, self.grid_press = False, None, -1
                if k >= 0 and k == at:
                    self.grid_choose(k)
            else:
                self.release()

    def grid_key(self, k, pressed):
        """menus_grid_key: the App grid keeps every key."""
        if not pressed:
            return
        g = self.grid
        if k == "windows":
            self.grid_close("windows")
        elif k in ("up", "down", "left", "right"):
            if g["field"] and k != "down":
                return                                  # in the field only Down moves
            to = agrid_move(g, {"left": -1, "right": 1}.get(k, 0), {"up": -1, "down": 1}.get(k, 0))
            if to == AGRID_TO_FIELD:
                self.grid_field(True)
            elif to >= 0:
                tp = agrid_page_of(g, to)
                self.grid_field(False)
                self.grid_select(to, True)
                self.grid_page_to(tp)                   # across a page's edge: its page shown
        elif k == "tab":
            if not g["field"] and g["query"] is not None:
                self.grid_field(True)
                return
            first = next((i for i in range(g["n"]) if agrid_page_of(g, i) == g["page"]), -1)
            self.grid_field(False)
            if first >= 0:
                self.grid_select(first, True)
        elif k in ("pgup", "pgdn"):
            self.grid_page_to(g["page"] + (1 if k == "pgdn" else -1))
        elif k == "enter":
            first = agrid_first(g) if agrid_searching(g) else -1
            if g["sel"] >= 0:
                self.grid_choose(g["sel"])
            elif first >= 0:                            # a query typed, nothing selected: its first match
                self.grid_choose(first)
        elif k == "esc":
            if agrid_searching(g):
                self.grid_query(True, b"")              # the query cleared first; the grid stays
            else:
                self.grid_close("esc")

    @property
    def clock(self):
        return self.wm.dock_layout()["clock"]

    def ev(self, line):
        self.events.append("desktop: " + line)

    def view(self):
        # 1.6a R4-2c: no tile magnified while a menu or a dialog is open
        # (desktop.c's desk_dock_step; files_dialog: the desktop's or Files'
        # dialog, set by the caller).
        self.wm.dock_block = self.menu is not None or self.dlg is not None or self.wm.files_dialog or \
            self.grid_open                              # 1.6a R4-3: the App grid too
        return {"m": self.m_state, "menu": dict(self.menu) if self.menu else None,
                "grid": dict(self.grid) if self.grid_open else None, "apps": self.apps_state,    # 1.6a R4-3
                "dock": self.wm.dock_layout(),                  # 1.6a R4-2c: the taskbar's layout
                "panel": dict(self.panel) if self.panel else None,     # 1.5 stage 15e
                "parent": dict(self.parent) if self.parent else None,  # 1.6a D2
                "dialog": {**self.dlg, "btn": list(self.dlg["btn"])} if self.dlg else None,
                "task": self.wm.task_view(),                    # 1.5 stage 8
                "tip": self.wm.tip}                             # 1.5 stage 15f

    def state(self):
        m = self.menu
        d = self.dlg
        return (self.m_state, (m["kind"], m["r"], m["sel"], m["ring"], m["tiles"]) if m else None,
                (self.panel["sel"], self.panel["tiles"]) if self.panel else None,
                (self.parent["kind"], self.parent["sel"]) if self.parent else None,      # 1.6a D2
                (d["focus"], d["ring"], tuple(d["btn"]), d["close"]) if d else None,
                # 1.6a R4-3: the App grid and its button
                self.apps_state, (self.grid["sel"], self.grid["by_key"], self.grid["field"], self.grid["page"],
                                  self.grid["query"]) if self.grid_open else None)

    def over_m(self):
        return WM.inside(self.m_cell, self.x, self.y)

    def name(self):
        return MENU_NAMES[self.menu["kind"]]

    def open_menu(self, kind, by_key):
        self.parent, self.rest_row, self.rest = None, -1, False         # 1.6a D2
        s = self.wm.s
        if kind == "M":
            # 1.5 stage 15e: the M panel with the pins the caller gives (the kernel drops the gone ones first).
            pins = list(self.panel_pins())[:MENU_TILES_MAX - MENU_APPS]
            # 1.6a R4-3: centred, its size; the query cleared (search on), its matches.
            self.menu = menu_new(kind, s, menu_place_panel(s, self.wm.bar, None, self.wm.w, self.mpanel_size),
                                 pins=pins)
            self.menu["psize"] = self.mpanel_size
            if self.search is not None:
                self.search = b""
            panel_search(self.menu, self.search)
        else:
            k = undo_menu_kind(kind, self.utop)         # 1.6 stage 3: the Undo/Redo rows on top
            self.menu = menu_new(k, s, menu_place_at(s, self.wm.w, self.wm.bar, self.x, self.y, k))
            self.menu["top"] = self.utop
        r = self.menu["r"]
        if by_key:
            self.menu["sel"], self.menu["ring"] = 0, True
        if kind == "desktop":
            # 1.5 stage 15b: its greyed rows, logged as a Files menu's are (desktop.c).
            self.menu["greyed"] = self.desk_greyed()
            self.grey_parents()                 # 1.6a D2
            self.ev(files_menu_line(self.menu, False))
            return
        self.ev("menu %s opened by %s at (%d, %d) %dx%d, %d tiles%s" % (
            (MENU_NAMES[kind], WHY["key" if by_key else "mouse"]) + r +
            (self.menu["tiles"], ", %s selected" % menu_label(self.menu, 0).decode() if by_key else "")))

    def open_files(self, kind, x, y, by_key, greyed, ticked, alt=0):
        """1.5 stage 13 (ui_menus_open_at): a Files menu at (x, y) with its
        greyed and ticked rows (from the kernel's view of Files); 1.5 stage
        15e: and the rows showing their alternative (alt)."""
        # 1.5 stage 15b: the desktop menu and the desktop icons' menus too (never the M menu).
        if self.menu or self.dlg or kind not in MENU_DEFS or kind == "M":
            return
        self.open_kind(kind, x, y, by_key, greyed, ticked, alt)

    def open_kind(self, kind, x, y, by_key, greyed, ticked, alt):
        """ui_menus.c's menus_open_kind (1.5 stage 15e: also over the panel, a tile's menu)."""
        self.menu_win = None                    # 1.5 stage 15c: window_menu sets it after
        self.parent, self.rest_row, self.rest = None, -1, False         # 1.6a D2
        s = self.wm.s
        kind = undo_menu_kind(kind, self.utop)  # 1.6 stage 3: the Undo/Redo rows on top
        r = menu_place_at(s, self.wm.w, self.wm.bar, x, y, kind)
        self.menu = menu_new(kind, s, r, greyed, ticked, alt)
        self.menu["top"] = self.utop
        self.grey_parents()                     # 1.6a D2
        if by_key:
            self.menu["sel"], self.menu["ring"] = menu_next(self.menu, 1), True
        self.ev(files_menu_line(self.menu, by_key))
        self.update_m()

    def wm_follows(self):
        self.wm.pointer(self.x, self.y)

    def window_menu(self, win, x, y, by_key, task):
        """1.5 stage 15c (ui_menus_window_menu): window win's menu, its kind
        by the window's state and buttons."""
        if self.menu or self.dlg or win is None or win not in self.wm.z:
            return
        if task and win["minimised"]:
            kind = "Taskbar button minimised" if "max" in win["buttons"] and not win["maximised"] else \
                "Taskbar button minimised no maximise"
        elif win["maximised"]:
            kind = "Taskbar button maximised" if task else "Window maximised"    # 1.5 stage 15f
        elif "max" in win["buttons"]:
            kind = "Taskbar button" if task else "Window"
        elif "min" in win["buttons"]:
            kind = "Taskbar button min only" if task else "Window min only"
        else:
            kind = "Taskbar button close only" if task else "Window close only"
        greyed = alt = 0
        if task:                                    # 1.5 stage 15f: the Pin row, the last (menus_tpin_bits)
            greyed, alt = self.tpin_bits(win.get("pin_key"), len(MENU_DEFS[kind]["rows"]) - 1)
        self.open_files(kind, x, y, by_key, greyed, 0, alt)
        if self.menu and self.menu["kind"] == kind:
            self.menu_win = win

    def task_menu(self, k, x, y, by_key):
        """1.5 stage 15f (ui_menus_task_menu): taskbar button k's menu: its
        window's (as a right press on it), or a pin's with no window."""
        sl = task_slots(self.wm)
        if self.menu or self.dlg or k < 0 or k >= len(sl):
            return
        p, win = sl[k]
        if win is not None:
            self.window_menu(win, x, y, by_key, True)
            return
        # 1.6a R4-2c: a fixed tile's Unpin row (row 1) greyed
        self.open_files("Taskbar pin", x, y, by_key, 2 if self.wm.pins[p].get("src") == -1 else 0, 0)
        if self.menu and self.menu["kind"] == "Taskbar pin":
            self.menu_pin = p

    def tpin_bits(self, key, row):
        """1.5 stage 15f (menus_tpin_bits): (greyed, alt) for the Pin to
        taskbar row: shown as Unpin when key is pinned, greyed when there is
        no key or the taskbar holds 9 pins. 1.6a R4-2c: a fixed tile's key
        (Files, Console) shows Unpin greyed: a fixed tile is never unpinned."""
        if key is not None and any(p["key"] == key for p in self.wm.fixed):
            return 1 << row, 1 << row
        if key is not None and any(p["key"] == key for p in self.wm.pins):
            return 0, 1 << row
        if key is None or len(self.wm.pins) - len(self.wm.fixed) >= 9:     # the user's pins (R4-2c)
            return 1 << row, 0
        return 0, 0

    def taskbar_greyed(self):
        """1.5 stage 15c (menus_taskbar_greyed)."""
        shown = sum(1 for w in self.wm.order if not w["minimised"])
        g = 0
        if not shown and self.wm.shown is None:
            g |= 1
        if not shown:
            g |= 2
        if not self.wm.minall:
            g |= 4
        return g

    def close_menu(self, why, back=None):
        """The open menu closed; 1.5 stage 15e: a tile's menu over the panel
        closes alone with `back` (Esc by default: the panel shown again),
        else the panel closes with it."""
        if not self.menu:
            return
        if self.parent is not None:             # 1.6a D2: Esc closes the child alone, all else both
            if why == "esc":
                self.child_back("esc", self.parent["sel"], True)
                return
            self.child_drop(why)
        self.rest = False
        if back is None:
            back = why == "esc"
        self.ev("menu %s closed (%s)" % (self.name(), WHY[why]))
        self.menu = None
        if self.panel is not None:
            self.menu, self.panel, self.menu_tile = self.panel, None, -1
            if back:
                self.ev_shown_again()
                return
            self.ev("menu %s closed (%s)" % (self.name(), WHY[why]))
            self.menu = None
        self.wm_follows()

    def ev_paged(self):
        self.ev("menu %s page %d of %d" % (self.name(), self.menu["page"] + 1, panel_pages(self.menu)))

    def page_to(self, page):
        """menus_page_to: a tile selected by the keyboard moves to the new
        page's first tile, one selected by the pointer is no longer selected."""
        m = self.menu
        if not panel_turn(m, page):
            return
        self.ev_paged()
        if 0 <= m["sel"] < m["tiles"] and panel_page_of(m, m["sel"]) != m["page"]:
            self.select(m["page"] * panel_per_page(m) if m["ring"] else -1, m["ring"])

    def wheel(self, x, y, notches):
        """ui_menus_wheel: True if the open M panel takes the notches (1.6a
        R4-3: or the App grid, anywhere)."""
        if self.grid_open and not self.dlg:
            self.grid_page_to(self.grid["page"] + notches)
            return True
        m = self.menu
        if self.dlg or not m or m["kind"] != "M" or not WM.inside(m["r"], x, y):
            return False
        self.page_to(m["page"] + notches)
        return True

    def ev_shown_again(self):
        m = self.menu
        self.ev("menu %s shown again at (%d, %d) %dx%d, %d tiles, %s selected" % (
            (self.name(),) + m["r"] + (m["tiles"], menu_label(m, m["sel"]).decode() if m["sel"] >= 0 else "nothing")))

    def tile_menu(self, tile, by_key):
        """1.5 stage 15e (menus_tile_menu): tile `tile`'s menu over the panel
        (kept, that tile selected), at the pointer or by the keyboard at the
        tile's centre."""
        m = self.menu
        if not m or m["kind"] != "M" or not 0 <= tile < m["tiles"]:
            return
        tr = menu_row_rect(m, tile)
        x, y = (tr[0] + tr[2] // 2, tr[1] + tr[3] // 2) if by_key else (self.x, self.y)
        self.panel = dict(m)
        self.panel["sel"] = tile
        self.menu_tile = tile
        # 1.5 stage 15f: the Pin to taskbar row (an app's key: its name; a pin's: the caller's path).
        kind = "M app tile" if tile < MENU_APPS else "M pinned tile"
        key = MENU_DEFS["M"]["labels"][tile].decode() if tile < MENU_APPS else self.tile_key(tile)
        greyed, alt = self.tpin_bits(key, len(MENU_DEFS[kind]["rows"]) - 1)
        self.open_kind(kind, x, y, by_key, greyed, 0, alt)

    def panel_refresh(self, removed):
        """1.5 stage 15e (ui_menus_panel_refresh): after the caller removed
        pin `removed` (a tile; Unpin from M panel, the panel left open)."""
        m = self.menu
        if not m or m["kind"] != "M":
            return
        i = removed - MENU_APPS
        pins = [p_ for k, p_ in enumerate(m["pins"]) if k != i]
        tiles, old = MENU_APPS + len(pins), m["tiles"]
        m["pins"], m["tiles"] = pins, tiles
        m["r"] = menu_place_panel(m["s"], self.wm.bar, None, self.wm.w, m["psize"])
        panel_search(m, m["query"])                     # 1.6a R4-3: the matches for the tiles now
        if removed >= 0:
            m["sel"] = removed if removed < tiles else tiles - 1
        elif m["sel"] == old + 1:                       # 1.6a R4-3: All apps follows the tiles
            m["sel"] = tiles + 1
        elif m["sel"] == old or m["sel"] > tiles:       # Power... too
            m["sel"] = tiles
        sp = panel_page_of(m, m["sel"])                  # the selected tile's page (or the page shown)
        if panel_turn(m, sp if sp >= 0 else m["page"]):
            self.ev_paged()
        self.ev_shown_again()
        self.update_m()

    def select(self, row, ring):
        m = self.menu
        if m["sel"] == row and m["ring"] == ring:
            return
        m["sel"], m["ring"] = row, ring
        if row < 0:
            self.ev("menu %s: no row selected" % self.name())
        else:
            self.ev("menu %s: %s selected (%s)" % (self.name(), menu_label(m, row).decode(),
                                                   "the keyboard" if ring else "the pointer"))

    def field(self, on):
        """1.6a R4-3 (menus_field): the search field takes (on) or leaves
        the keyboard focus; on it nothing is selected."""
        m = self.menu
        if (on and m.get("query") is None) or m["field"] == on:
            return
        m["field"] = on
        if on:
            self.select(-1, False)
            self.ev("menu %s: the search field focused" % self.name())

    def query_edit(self, clear, ch):
        """1.6a R4-3 (menus_query): the query cleared, ch (bytes) added, or
        b"\\b" its last character removed; nothing selected; the line."""
        if self.search is None:
            return
        q = b"" if clear else self.search[:-1] if ch == b"\b" else \
            self.search + ch if len(self.search) + 1 < QUERY_CAP else self.search
        self.search = q
        m = self.menu
        panel_search(m, q)
        first = panel_item(m, 0) if panel_searching(m) else -1   # 1.6a R4-3: typing wins
        if first < 0:
            self.select(-1, False)
        if panel_searching(m):
            n = panel_shown(m)
            self.ev("menu %s search '%s': %d %s" % (self.name(), q.decode(), n, "app" if n == 1 else "apps"))
        else:
            self.ev("menu %s search cleared" % self.name())
        if first >= 0:
            self.select(first, True)

    def tab(self, back):
        """1.6a R4-3 (menus_tab): the field, the grid's first tile on the
        page shown, All apps, Power... and round; the field skipped while
        search is off, the grid while it shows no tile."""
        m = self.menu
        tiles, sel = m["tiles"], m["sel"]
        cur = 0 if m["field"] else 1 if 0 <= sel < tiles else 2 if sel == tiles + 1 else 3 if sel == tiles else \
            (0 if back else 3)
        shown = panel_shown(m)
        for _ in range(4):
            cur = (cur + 3) % 4 if back else (cur + 1) % 4
            if (cur == 0 and m.get("query") is None) or (cur == 1 and shown == 0):
                continue
            break
        if cur == 0:
            self.field(True)
            return
        self.field(False)
        if cur == 1:
            k = next((t for t in range(tiles) if panel_page_of(m, t) == m["page"]), -1)
            self.select(k if k >= 0 else panel_item(m, 0), True)
        else:
            self.select(tiles + 1 if cur == 2 else tiles, True)

    def type(self, ch):
        """1.6a R4-3 (ui_menus_type): a printable character (bytes) or
        b"\\b" typed with the panel open: the field takes the focus and the
        query changes; False if nothing takes it. 1.6a R4-3: with the App
        grid open, into its query."""
        if self.grid_open and not self.dlg:
            if self.grid_search is None or (ch != b"\b" and not 0x20 <= ch[0] <= 0x7E):
                return False
            self.grid_field(True)
            self.grid_query(False, ch)
            self.update_m()
            return True
        m = self.menu
        if not m or m["kind"] != "M" or self.panel is not None or self.dlg or self.search is None:
            return False
        if ch != b"\b" and not 0x20 <= ch[0] <= 0x7E:
            return False
        self.field(True)
        self.query_edit(False, ch)
        self.update_m()
        return True

    def wm_open(self, name):
        """ui_wm_open: open the window, or raise and focus it if it is open
        (1.5 stage 8: restored first if it is minimised)."""
        win = next((w for w in self.wm.z if w["name"] == name), None)
        if win is None:
            w, h = about_size(self.wm.s) if name == "About" else console_size(self.wm.s)
            self.wm.open(name, w, h, name == "About", WINDOW_BUTTONS[name])
        else:
            self.wm.activate(win)

    def app(self, tile):
        """1.5 stage 15e (menus_app): an app tile chosen (or its menu's Open)."""
        action = MENU_DEFS["M"]["actions"][tile]
        if action in ("about", "console"):
            self.wm_open("About" if action == "about" else "Console")
        self.done = action

    def choose(self, row, by_key):
        m = self.menu
        kind, action, tile = m["kind"], menu_action(m, row), self.menu_tile
        if action in MENU_CHILD:                        # 1.6a D2: its child opens, the menu stays
            self.child_open(row, "keyboard" if by_key else "mouse")
            return
        self.ev("menu %s: %s chosen" % (self.name(), menu_label(m, row).decode()))
        # 1.5 stage 15e: Unpin from M panel leaves the panel open; every other row closes both.
        self.close_menu("chosen", kind == "M pinned tile" and action == "unpin")
        win, self.menu_win = self.menu_win, None
        if kind == "M" and 0 <= row < MENU_APPS:        # 1.5 stage 15e: the panel's tiles and the tiles' menus
            self.app(row)
            return
        if kind == "M" and action == "m_tile":
            self.done, self.done_tile = action, row
            return
        if kind == "M" and action == "m_all":           # 1.6a R4-3: All apps opens the App grid
            self.open_grid(by_key)
            return
        if kind in ("M app tile", "M pinned tile"):
            if tile < 0:
                return
            if action == "f_open" and tile < MENU_APPS:
                self.app(tile)
                return
            self.done, self.done_tile = ("m_tile" if action == "f_open" else action), tile
            return
        if kind == "Taskbar pin":               # 1.5 stage 15f: Open, Unpin from taskbar (the pin in done_pin)
            if self.menu_pin >= 0:
                self.done, self.done_pin = action, self.menu_pin
            self.menu_pin = -1
            return
        if action in ("tpin", "tunpin") and win is not None:     # 1.5 stage 15f: a window's button
            if win in self.wm.z:
                self.done, self.done_win = action, win
            return
        if action.startswith("w_"):             # 1.5 stage 15c: the window menus' rows
            if win is None or win not in self.wm.z:
                return
            if action == "w_minimise":
                self.wm.minimise(win)
            elif action in ("w_maximise", "w_restore"):
                if win["minimised"]:
                    self.wm.activate(win)
                self.wm.toggle_max(win)
            elif action == "w_unminimise":
                self.wm.activate(win)
            else:
                self.wm.close(win, "its menu")
            return
        if action.startswith("t_"):             # the taskbar menu's rows, as their shortcuts
            self.wm.shortcut({"t_show_desktop": "show_desktop", "t_min_all": "minimise_all",
                              "t_restore_all": "restore_all"}[action])
            return
        if action in ("about", "console"):
            self.wm_open("About" if action == "about" else "Console")
            self.done = action
        elif action[:2] in ("f_", "e_", "d_") or action in ("files", "settings", "pin", "unpin", "tpin", "tunpin"):
            # 1.6a S4c-2: "settings", the M menu's Settings (the caller opens it)
            # 1.6a D2: "d_", View's and Sort by's rows (files_app.c)
            # 1.5 stage 13: a Files row (files_app_menu); 15b: the M menu's Files; 15d: a text menu's row;
            # 15e: the item menus' Pin row (desktop.c or files_app.c acts on it; nothing here)
            self.done = action
        else:
            self.dlg_open(by_key)

    def dlg_open(self, ring):
        self.dlg = dialog_new(self.wm.w, self.wm.h, self.wm.s, ring)
        self.ev("dialog Power opened at (%d, %d) %dx%d, Cancel focused%s" % (
            self.dlg["r"] + (" (the focus ring on)" if ring else "",)))
        self.dlg_states()

    def dlg_close(self, why):
        self.dlg = None
        self.ev("dialog Power closed (%s)" % WHY[why])
        self.wm_follows()

    def do_restart(self):
        self.restart = True
        self.ev("dialog Power: Restart chosen")

    def do_shutdown(self):
        self.shutdown = True
        self.ev("dialog Power: Shut down chosen")

    def dlg_states(self):
        at = dialog_hit(self.dlg, self.x, self.y)
        for i, part in enumerate(DIALOG_HITS + ("close",)):
            over = at == part
            if self.left and self.press == part:
                st = "pressed" if over else "normal"
            else:
                st = "hover" if over and not self.left else "normal"
            now = self.dlg["btn"][i] if i < 3 else self.dlg["close"]
            if st == now:
                continue
            if i < 3:
                self.dlg["btn"][i] = st
            else:
                self.dlg["close"] = st
            self.ev("dialog Power: %s %s" % (DIALOG_PARTS[i], st))

    def update_m(self):
        over = self.over_m()
        if self.menu and (self.menu["kind"] == "M" or self.panel is not None):     # 1.5 stage 15e
            st = "open"
        elif self.left and self.press == "m":
            st = "pressed" if over else "normal"
        elif over and not self.left and not self.wm.left and not self.menu and not self.dlg:
            st = "hover"
        else:
            st = "normal"
        # 1.6a R4-3: the App grid button's state, before the M button's (ui_menus.c)
        aover = self.over_apps()
        if self.grid_open:
            ast = "open"
        elif self.left and self.press == "apps":
            ast = "pressed" if aover else "normal"
        elif aover and not self.left and not self.wm.left and not self.menu and not self.dlg:
            ast = "hover"
        else:
            ast = "normal"
        if ast != self.apps_state:
            self.apps_state = ast
            self.ev("App grid button: %s" % ast)
        if st != self.m_state:
            self.m_state = st
            self.ev("M button: %s" % st)

    def release(self):
        press, self.left, self.press = self.press, False, None
        if press == "m" and self.over_m():
            if self.menu and self.menu["kind"] == "M":
                self.close_menu("m")
            elif not self.menu:
                self.open_menu("M", False)
        elif press == "apps" and self.over_apps():      # 1.6a R4-3: the App grid button
            if self.grid_open:
                self.grid_close("apps")
            else:
                self.open_grid(False)
        elif press == "menu" and self.menu:
            row = menu_row_at(self.menu, self.x, self.y)
            if row >= 0 and menu_live(self.menu, row):     # 1.5 stage 13: never a greyed row
                self.choose(row, False)

    def pointer(self, x, y, down=False, up=False, right=False, double=False):
        self.moved = (x, y) != (self.x, self.y)         # 1.6a R4-3: a resting pointer selects nothing (M panel, App grid)
        self.x, self.y = x, y
        self.grid_was = self.grid_open                  # 1.6a R4-3
        if down or right:
            self.dk.pointer()                           # 1.5 stage 9b
        if self.dlg is None and self.grid_open:
            self.grid_pointer(down, up, right)          # 1.6a R4-3
        elif self.dlg:
            at = dialog_hit(self.dlg, x, y)
            if down and not self.left:
                self.left = True
                self.press = at if at in DIALOG_HITS + ("close",) else "outside"
            closed = False
            if up and self.left:
                press, self.left, self.press = self.press, False, None
                if press == "cancel" and at == "cancel":
                    self.dlg_close("cancel")
                    closed = True
                elif press == "close" and at == "close":
                    self.dlg_close("close")
                    closed = True
                elif press == "restart" and at == "restart":
                    self.do_restart()
                elif press == "shutdown" and at == "shutdown":
                    self.do_shutdown()
            if not closed:
                self.dlg_states()
        elif self.menu and self.parent is not None and not WM.inside(self.menu["r"], x, y) and \
                WM.inside(self.parent["r"], x, y):
            self.parent_pointer(down, up)               # 1.6a D2
        elif self.menu:
            row = menu_row_at(self.menu, x, y)
            if row >= 0 and not menu_live(self.menu, row):
                row = -1                                # 1.5 stage 13: a greyed row is as no row
            if down:                                    # 1.6a D2: a press ends the wait for a child
                self.rest = False
            elif self.moved and not self.left and self.menu["kind"] != "M":
                self.rest_on(row if self.parent is None and row >= 0 and
                             menu_action(self.menu, row) in MENU_CHILD else -1)
            rests = self.menu["kind"] == "M" and not self.moved     # 1.6a R4-3: the owner's rule
            if not rests and row >= 0:
                self.select(row, False)
            elif not rests and not self.menu["ring"]:
                self.select(-1, False)
            inside = WM.inside(self.menu["r"], x, y)
            if down and not self.left:
                self.left = True
                if self.menu["kind"] == "M" and self.over_m():
                    self.press = "m"
                elif inside:
                    self.press = "menu"
                    if self.menu["kind"] == "M":            # 1.5 stage 15e: a press on a page dot
                        dot = panel_dot_at(self.menu, x, y)
                        if dot >= 0:
                            self.page_to(dot)
                        # 1.6a R4-3: a press on the search field gives it the keyboard focus
                        self.field(WM.inside(panel_field(self.menu), x, y))
                else:
                    self.press = "outside"
                    # 1.5 stage 15e: on the panel under a tile's menu: the menu alone
                    self.close_menu("outside", self.panel is not None and WM.inside(self.panel["r"], x, y))
                    # 1.6a R4-3: on the App grid button with the M panel open: kept as the button's
                    if not self.menu and self.over_apps():
                        self.press = "apps"
            elif right and not inside:
                self.close_menu("outside", self.panel is not None and WM.inside(self.panel["r"], x, y))
            elif right and self.menu["kind"] == "M" and not self.left:
                t_ = menu_row_at(self.menu, x, y)       # 1.5 stage 15e: a tile's menu
                if 0 <= t_ < self.menu["tiles"]:
                    self.tile_menu(t_, False)
            if up and self.left:
                self.release()
        elif self.left:
            if up:
                self.release()
        elif down and self.over_m() and not self.wm.left:
            self.left, self.press = True, "m"
        elif down and self.over_apps() and not self.wm.left:
            self.left, self.press = True, "apps"        # 1.6a R4-3: the App grid button
        elif right and self.over_m() and not self.wm.left:
            self.open_menu("M", False)              # 1.5 stage 15c: as its left click
        else:
            self.wm.pointer(x, y, down, up, double)
            # 1.5 stage 15b: a right press on a desktop icon opens the icon's
            # menu (files_app.c, through ui_menus_open_at), not this one.
            part, win = self.wm.hit(x, y) if right and not self.wm.left else (None, None)
            if part == "desktop" and not self.wm.switching:
                # 1.5 stage 17 (note (19)(a), desktop.c's ui_wm_unfocus): a
                # right press on the desktop or an icon unfocuses first.
                self.wm.set_focus(None)
            if part == "desktop" and not self.icon_at(x, y):
                self.open_menu("desktop", False)
            elif part == "title" and win is not None:      # 1.5 stage 15c
                self.wm.activate(win)
                self.window_menu(win, x, y, False, False)
            elif part == "taskbutton" and win is not None:
                self.window_menu(win, x, y, False, True)
            elif part == "taskpin":                     # 1.5 stage 15f: a pin's button with no window
                self.open_files("Taskbar pin", x, y, False, 0, 0)
                if self.menu and self.menu["kind"] == "Taskbar pin":
                    self.menu_pin = win
            elif part == "taskbar" and not WM.inside(self.clock, x, y):
                self.open_files("taskbar", x, y, False, self.taskbar_greyed(), 0)
        if right:
            self.wm.tip_press()                         # 1.5 stage 15f
        self.update_m()

    def middle(self, x, y):
        """1.5 stage 8 (desktop_pointer): the middle button pressed, after
        the packet's pointer() call; nothing with a menu or the dialog open."""
        self.dk.pointer()                               # 1.5 stage 9b
        if not self.menu and not self.dlg and not self.grid_open and not self.grid_was:     # 1.6a R4-3
            self.wm.middle(x, y)
        self.wm.tip_press()                             # 1.5 stage 15f

    def close(self):
        """1.5 stage 9b (ui_menus_close): a Super key shortcut closes an open
        menu first (1.6a R4-3: and the App grid)."""
        self.grid_close("windows")
        if self.menu:
            self.close_menu("windows")
        self.update_m()

    def key(self, qcode, pressed=True, mods=frozenset()):
        """One key event (its qcode); "wm" if the window manager takes it.
        1.5 stage 15e: the Menu key (compose) and Shift+F10 with the
        modifiers held (desktop.c's desk_key_of)."""
        k = KEYS.get(qcode, "other")
        ctrl_alt = bool(mods & {"ctrl", "ctrl_r", "alt", "alt_r"})
        if qcode == "compose" and not ctrl_alt:
            k = "menu"
        elif qcode == "f10" and mods & {"shift", "shift_r"} and not ctrl_alt:
            k = "menu"
        route = "taken"
        if self.dlg:
            if pressed and k == "enter":
                if self.dlg["focus"] == 0:
                    self.dlg_close("cancel")
                elif self.dlg["focus"] == 1:
                    self.do_restart()
                else:
                    self.do_shutdown()
            elif pressed and k == "tab":
                self.dlg["focus"], self.dlg["ring"] = (self.dlg["focus"] + 1) % 3, True
                self.ev("dialog Power: %s focused" % DIALOG_PARTS[self.dlg["focus"]])
            elif pressed and k == "esc":
                self.dlg_close("esc")
        elif self.grid_open:
            self.grid_key(k, pressed)                   # 1.6a R4-3: the App grid keeps every key
        elif k == "windows":
            if pressed and self.menu and (self.menu["kind"] == "M" or self.panel is not None):     # 1.5 stage 15e
                self.close_menu("windows")
            elif pressed:
                self.close_menu("windows")
                self.left, self.press = False, None
                self.wm.cancel()
                self.open_menu("M", True)
        elif self.menu and self.menu["kind"] == "M":
            # 1.5 stage 15e: the M panel's grid, its tiles' menus. 1.6a R4-3: the field (in it only Down
            # moves), Tab's order (Shift+Tab back), Enter's first match, Esc's two steps.
            m = self.menu
            if pressed and k in ("up", "down", "left", "right"):
                if not m["field"] or k == "down":
                    to = grid_move(m, 0, 0) if m["field"] else \
                        grid_move(m, {"left": -1, "right": 1}.get(k, 0), {"up": -1, "down": 1}.get(k, 0))
                    if to == GRID_TO_FIELD:
                        self.field(True)
                    else:
                        tp = panel_page_of(m, to)
                        if tp >= 0 and panel_turn(m, tp):     # across a page's edge: its page shown
                            self.ev_paged()
                        self.field(False)
                        self.select(to, True)
            elif pressed and k == "tab":
                self.tab(bool(mods & {"shift", "shift_r"}))
            elif pressed and k in ("pgup", "pgdn"):
                self.page_to(m["page"] + (1 if k == "pgdn" else -1))
            elif pressed and k == "enter":
                first = panel_item(m, 0) if panel_searching(m) else -1
                if m["sel"] >= 0:
                    self.choose(m["sel"], True)
                elif first >= 0:                        # a query typed, nothing selected: its first match
                    self.choose(first, True)
            elif pressed and k == "esc":
                if panel_searching(m):
                    self.query_edit(True, b"")          # the query cleared first; the panel stays
                else:
                    self.close_menu("esc")
            elif pressed and k == "menu":
                self.tile_menu(self.menu["sel"], True)
        elif self.menu:
            if pressed:
                self.rest = False                       # 1.6a D2: a key ends the wait for a child
            if pressed and k == "right" and self.parent is not None and self.menu["sel"] < 0:
                self.select(menu_next(self.menu, 1), True)      # 1.6a D2: into the child opened by the pointer
            elif pressed and k == "right":
                self.child_open(self.menu["sel"], "keyboard")
            elif pressed and k == "left" and self.parent is not None:
                self.child_back("left", self.parent["sel"], True)
            elif pressed and k in ("up", "down"):
                self.select(menu_next(self.menu, 1 if k == "down" else -1), True)
            elif pressed and k == "enter" and self.menu["sel"] >= 0:
                self.choose(self.menu["sel"], True)
            elif pressed and k == "esc":
                self.close_menu("esc")
        else:
            route = "wm"
        self.update_m()
        return route


def scene_menus(scr, tok, s, name):
    """tests/desktopdump.c's stage 5 scenes on bg.deep: the taskbar with the
    clock 09:41 and the M button in its state, a menu or the dialog."""
    W, H = scr.w, scr.h
    bar = work_h(H, s)                  # 1.6a R4-2c: the work area's end (desktopdump's l.bar.y)
    m, menu, dlg = "normal", None, None
    if name == "mbutton_hover":
        m = "hover"
    elif name == "mbutton_pressed":
        m = "pressed"
    elif name == "menu_desktop":
        menu = menu_new("desktop", s, menu_place_at(s, W, bar, W - px(10, s), bar - px(10, s)))
        menu["sel"] = 1
    elif name.startswith("menu_"):
        m = "open"
        menu = menu_new("M", s, menu_place_m(s, bar, W))       # 1.6a R4-3: centred
        panel_search(menu, b"")                                 # search on, nothing typed
        if name == "menu_key":
            menu["sel"], menu["ring"] = 0, True
        elif name == "menu_hover":
            menu["sel"] = 2
    else:
        dlg = dialog_new(W, H, s, False)
        if name == "dialog":
            dlg["close"] = "hover"
        elif name == "dialog_key":
            dlg["ring"], dlg["btn"][2] = True, "hover"      # 1.5 stage 6: Shut down (was Restart)
        elif name == "dialog_tab":
            dlg["focus"], dlg["ring"], dlg["btn"][0] = 1, True, "hover"
        elif name == "dialog_pressed_cancel":
            dlg["focus"], dlg["ring"], dlg["btn"][0] = 1, True, "pressed"
        elif name == "dialog_pressed_restart":
            dlg["ring"], dlg["btn"][1] = True, "pressed"
        elif name == "dialog_pressed_shutdown":                 # 1.5 stage 6
            dlg["ring"], dlg["btn"][2] = True, "pressed"
    taskbar(scr, tok, FIXED_CLOCK, m)
    desc = "the M button %s" % m
    if menu is not None:
        menu_draw(scr, tok, menu)
        desc += "; the %s menu at (%d, %d) %dx%d, row %d selected%s" % (
            (menu["kind"],) + menu["r"] + (menu["sel"], ", the ring on" if menu["ring"] else ""))
    if dlg is not None:
        dialog_draw(scr, tok, s, dlg)
        desc += "; the dialog at (%d, %d) %dx%d, focus %s%s, buttons %s %s %s, close %s" % (
            dlg["r"] + (DIALOG_PARTS[dlg["focus"]], " (ring)" if dlg["ring"] else "", dlg["btn"][0], dlg["btn"][1],
                        dlg["btn"][2], dlg["close"]))
    return desc


def scene_submenu(scr, tok, s, name):
    """1.6a D2: tests/desktopdump.c's scene_submenu: the desktop menu with
    a child menu open beside its row (submenu_view, _sort, _new)."""
    W, bar = scr.w, work_h(scr.h, s)
    kind, row = {"submenu_view": ("View", 0), "submenu_sort": ("Sort by", 1), "submenu_new": ("New", 4)}[name]
    at = (W - px(10, s), bar - px(10, s)) if kind == "View" else (px(40, s), px(30, s))
    menu = menu_new("desktop", s, menu_place_at(s, W, bar, *at))
    menu["sel"] = row
    r = menu_place_child(kind, s, W, bar, menu["r"], menu_row_rect(menu, row))
    child = menu_new(kind, s, r, *{"View": (0x10, 0x3C), "Sort by": (0, 0), "New": (1, 0)}[kind])
    child["sel"] = {"View": 2, "Sort by": 0, "New": -1}[kind]
    child["ring"] = kind == "Sort by"
    taskbar(scr, tok, FIXED_CLOCK, "normal")
    menu_draw(scr, tok, menu)
    menu_draw(scr, tok, child)
    return "the %s menu at (%d, %d) %dx%d beside (%d, %d)" % ((kind,) + r + menu["r"][:2])


SUBMENU_SCENES = ("submenu_view", "submenu_sort", "submenu_new")
MENU_SCENES = ("mbutton_hover", "mbutton_pressed", "menu_mouse", "menu_key", "menu_hover", "menu_desktop", "dialog",
               "dialog_key", "dialog_tab", "dialog_pressed_cancel", "dialog_pressed_restart",
               "dialog_pressed_shutdown")

# 1.5 stage 15e (note (17)(d)): the M panel with six pins (tests/desktopdump.c's PANEL_PINS: a home
# folder's emblem twice, a folder, a text file, a long name cut with "...", a link): nine tiles in two
# rows; the scenes: as the mouse opens it, a pin on hover, Power... focused by the keyboard, a pinned
# tile's menu over it (Copy as path on hover); and panel_ring, the panel full (32 pins: the six and
# "Pin 06" to "Pin 31", folders), the ring on the last tile, on its page (2 of 2 where the rows do not
# all fit: 800 x 600, 3 rows a page; 1024 x 768, 5) with the page dots (the owner's decision, 2026-12-07).
PANEL_PINS = (("D", b"/home/user/Documents"), ("D", b"/home/user/Music"), ("D", b"/home/user/Work/Projects"),
              ("F", b"/home/user/Desktop/notes.txt"), ("F", b"/home/user/Documents/Quarterly report 2026.pdf"),
              ("L", b"/home/user/Desktop/shortcut"))
PANEL_SCENES = ("panel_pins", "panel_hover", "panel_ring", "panel_power", "panel_tilemenu",
                "panel_small", "panel_large", "panel_search", "panel_allapps")     # 1.6a R4-3: the last four


def scene_panel(scr, tok, s, name):
    """tests/desktopdump.c's stage 15e scenes on bg.deep: the taskbar (09:41,
    the M button open), the M panel with PANEL_PINS."""
    W, H = scr.w, scr.h
    bar = work_h(H, s)                  # 1.6a R4-2c: the work area's end (desktopdump's l.bar.y)
    pins = [pin_tile(k, pth) for k, pth in PANEL_PINS]
    if name == "panel_ring":
        pins += [pin_tile("D", b"/home/user/Pins/Pin %02d" % k) for k in range(6, 32)]
    # 1.6a R4-3: each size's placement, search on as the desktop opens it (the field); panel_search ("co"
    # typed, the field focused), panel_allapps (All apps selected by the keyboard, the ring).
    size = {"panel_small": MPANEL_SMALL, "panel_large": MPANEL_LARGE}.get(name, MPANEL_MEDIUM)
    m = menu_new("M", s, menu_place_panel(s, bar, None, W, size), pins=pins)
    m["psize"] = size
    panel_search(m, b"")
    tm = None
    if name in ("panel_small", "panel_large"):
        m["sel"], m["ring"] = 0, True
    elif name == "panel_search":
        panel_search(m, b"co")
        m["field"] = True
        m["sel"], m["ring"] = panel_item(m, 0), True    # typing wins: the first match with the ring
    elif name == "panel_allapps":
        m["sel"], m["ring"] = m["tiles"] + 1, True
    elif name == "panel_hover":
        m["sel"] = 4
    elif name == "panel_ring":
        m["sel"], m["ring"] = m["tiles"] - 1, True
        panel_turn(m, panel_page_of(m, m["sel"]))
    elif name == "panel_power":
        m["sel"], m["ring"] = m["tiles"], True
    elif name == "panel_tilemenu":
        m["sel"] = 5
        tr = panel_rect(m, 5)
        tm = menu_new("M pinned tile", s, menu_place_at(s, W, bar, tr[0] + tr[2] // 2, tr[1] + tr[3] // 2,
                                                         "M pinned tile"))
        tm["sel"] = 1
    taskbar(scr, tok, FIXED_CLOCK, "open")
    menu_draw(scr, tok, m)
    desc = "the M panel at (%d, %d) %dx%d, %d tiles, tile %d selected%s, page %d of %d" % (
        m["r"] + (m["tiles"], m["sel"], ", the ring on" if m["ring"] else "", m["page"] + 1, panel_pages(m)))
    if panel_searching(m):                              # 1.6a R4-3
        desc += ", search '%s': %d shown%s" % (m["query"].decode(), panel_shown(m),
                                               ", the field focused" if m["field"] else "")
    if tm is not None:
        menu_draw(scr, tok, tm)
        desc += "; the M pinned tile menu at (%d, %d) %dx%d, row %d selected" % (tm["r"] + (tm["sel"],))
    return desc


# ---- 1.6a R4-3: the App grid (kernel/display/ui_appgrid.h) ----

AGRID_FIELD_W, AGRID_FIELD_H, AGRID_FIELD_Y, AGRID_TOP, AGRID_SIDE = 360, 40, 48, 120, 64
AGRID_CELL_W, AGRID_CELL_H, AGRID_DOTS_H, AGRID_COLS_MAX, AGRID_ROWS_MAX = 128, 124, 24, 6, 4
AGRID_TILE, AGRID_TILE_R, AGRID_TILE_Y, AGRID_DIM, AGRID_ITEMS_MAX, AGRID_TO_FIELD = 76, 20, 8, 141, 64, -2
AGRID_NONE = b"No apps match"


def agrid_new(s, w, h, bar_y, n, query):
    """ui_appgrid_init: n items (the apps), nothing selected, page 0;
    query None: search off (no field)."""
    g = {"s": s, "w": w, "h": h, "bar_y": bar_y, "n": max(0, min(n, AGRID_ITEMS_MAX)), "sel": -1,
         "by_key": False, "field": False, "page": 0}
    agrid_search(g, query)
    return g


def agrid_cols(g):
    c = (g["w"] * 4 // g["s"] - 2 * AGRID_SIDE) // AGRID_CELL_W
    return max(1, min(c, AGRID_COLS_MAX))


def agrid_rows(g):
    r = (g["bar_y"] * 4 // g["s"] - AGRID_TOP - AGRID_DOTS_H) // AGRID_CELL_H
    return max(1, min(r, AGRID_ROWS_MAX))


def agrid_per_page(g):
    return agrid_cols(g) * agrid_rows(g)


def agrid_searching(g):
    return bool(g["query"])


def agrid_search(g, query):
    """ui_appgrid_search: app names only, word starts; page 0 while searching."""
    g["query"], g["match"] = query, 0
    for k in range(min(MENU_APPS, g["n"])):
        if name_matches(MENU_DEFS["M"]["labels"][k], query):
            g["match"] |= 1 << k
    if agrid_searching(g):
        g["page"] = 0


def agrid_pos(g, k):
    if not 0 <= k < g["n"]:
        return -1
    if not agrid_searching(g):
        return k
    if k >= MENU_APPS or not g["match"] >> k & 1:
        return -1
    return sum(1 for i in range(k) if g["match"] >> i & 1)


def agrid_item_at(g, j):
    if not agrid_searching(g):
        return j if 0 <= j < g["n"] else -1
    shown = [k for k in range(min(MENU_APPS, g["n"])) if g["match"] >> k & 1]
    return shown[j] if 0 <= j < len(shown) else -1


def agrid_shown(g):
    if not agrid_searching(g):
        return g["n"]
    return sum(1 for k in range(min(MENU_APPS, g["n"])) if g["match"] >> k & 1)


def agrid_first(g):
    return agrid_item_at(g, 0)


def agrid_pages(g):
    per, n = agrid_per_page(g), agrid_shown(g)
    return (n + per - 1) // per if n > per else 1


def agrid_page_of(g, k):
    p = agrid_pos(g, k)
    return -1 if p < 0 else p // agrid_per_page(g)


def agrid_turn(g, page):
    page = max(0, min(page, agrid_pages(g) - 1))
    if page == g["page"]:
        return False
    g["page"] = page
    return True


def agrid_field(g):
    if g["query"] is None:
        return (0, 0, 0, 0)
    s, fw = g["s"], px(AGRID_FIELD_W, g["s"])
    return ((g["w"] - fw) // 2, px(AGRID_FIELD_Y, s), fw, px(AGRID_FIELD_H, s))


def agrid_area(g):
    s = g["s"]
    w = px(AGRID_CELL_W, s) * agrid_cols(g)
    return ((g["w"] - w) // 2, px(AGRID_TOP, s), w, px(AGRID_CELL_H, s) * agrid_rows(g))


def agrid_cell(g, k):
    if agrid_page_of(g, k) != g["page"]:
        return (0, 0, 0, 0)
    s, cols = g["s"], agrid_cols(g)
    j = agrid_pos(g, k) - g["page"] * agrid_per_page(g)
    cw, ch = px(AGRID_CELL_W, s), px(AGRID_CELL_H, s)
    a = agrid_area(g)
    return (a[0] + cw * (j % cols), a[1] + ch * (j // cols), cw, ch)


def agrid_dot_cell(g, i):
    pages = agrid_pages(g)
    if pages < 2 or not 0 <= i < pages:
        return (0, 0, 0, 0)
    s, a = g["s"], agrid_area(g)
    dw = px(16, s)
    return ((g["w"] - pages * dw) // 2 + dw * i, a[1] + a[3], dw, px(AGRID_DOTS_H, s))


def _agrid_in(r, x, y):
    return r[0] <= x < r[0] + r[2] and r[1] <= y < r[1] + r[3]


def agrid_at(g, x, y):
    return next((k for k in range(g["n"]) if _agrid_in(agrid_cell(g, k), x, y)), -1)


def agrid_dot_at(g, x, y):
    pages = agrid_pages(g)
    return next((i for i in range(pages if pages > 1 else 0) if _agrid_in(agrid_dot_cell(g, i), x, y)), -1)


def agrid_move(g, dx, dy):
    """ui_appgrid_move: Right/Left wrap; Down a row on, else the last item
    when a later row exists, else stays; Up a row back, else the field
    (AGRID_TO_FIELD) when it exists, else stays; from nothing or the
    field: the first item shown; nothing shown: -1."""
    n, cols = agrid_shown(g), agrid_cols(g)
    i = -1 if g["field"] else agrid_pos(g, g["sel"])
    if n == 0:
        return -1
    if i < 0:
        return agrid_item_at(g, 0)
    j = i
    if dx > 0:
        j = (i + 1) % n
    elif dx < 0:
        j = (i + n - 1) % n
    elif dy > 0:
        j = i + cols if i + cols < n else n - 1 if i // cols < (n - 1) // cols else i
    elif dy < 0:
        if i - cols >= 0:
            j = i - cols
        else:
            return AGRID_TO_FIELD if g["query"] is not None else agrid_item_at(g, i)
    return agrid_item_at(g, j)


def agrid_draw(scr, tok, g, backdrop=None):
    """ui_appgrid_draw: every pixel of the clip from the backdrop (a
    Frost; None: the pixel below) mixed toward bg.deep at AGRID_DIM; the
    field (ui_menu_field_draw); each item shown: when selected its plate
    (inset 4 dp, radius 12, surface.active) and always the ring (inset
    2 dp, radius 14, 2 dp accent); its tile (76 dp, radius 20, the
    taskbar's tile paint) 8 dp down, its label (regular) 8 dp under it;
    "No apps match" (text.muted) 24 dp into the area when nothing
    matches; the page dots (8 dp, accent on the page shown)."""
    s, k0 = g["s"], scr.clip
    deep, pix, W, memo = tok["bg.deep"], scr.pix, scr.w, {}
    x0, x1 = max(k0[0], 0), min(k0[0] + k0[2], scr.w)
    for y in range(max(k0[1], 0), min(k0[1] + k0[3], scr.h)):
        if backdrop is not None and k0[0] >= 0 and k0[0] + k0[2] <= scr.w:
            row = bytes(backdrop.row(y) if isinstance(backdrop, Frost) else backdrop[y * W * 3:(y + 1) * W * 3])
            src, so = row, x0 * 3
        else:
            src, so = bytes(pix[(y * W + x0) * 3:(y * W + x1) * 3]), 0
        out = bytearray()
        for o in range(so, so + (x1 - x0) * 3, 3):      # each pixel mixed toward bg.deep (memoised)
            key = src[o:o + 3]
            v = memo.get(key)
            if v is None:
                v = memo[key] = rgb3(mix(key[0] << 16 | key[1] << 8 | key[2], deep, AGRID_DIM))
            out += v
        pix[(y * W + x0) * 3:(y * W + x1) * 3] = out
    f = font(s, False)
    fr = agrid_field(g)
    if fr[2] > 0 and fr[3] > 0:
        panel_field_draw(scr, tok, {"s": s, "field": g["field"], "query": g["query"]}, f, fr)
    tp, ty, g2 = px(AGRID_TILE, s), px(AGRID_TILE_Y, s), px(2, s)
    for k in range(g["n"]):
        t = agrid_cell(g, k)
        if t[2] <= 0 or t[3] <= 0:
            continue
        if k == g["sel"]:
            fill_round_aa(scr, inflate(t, -2 * g2), px(12, s), tok["surface.active"], 256)
            frame_round_aa(scr, inflate(t, -g2), px(14, s), g2, tok["accent"], 256)
        if k >= MENU_APPS:
            continue
        tb = (t[0] + (t[2] - tp) // 2, t[1] + ty, tp, tp)
        tile_paint(scr, tb, px(AGRID_TILE_R, s), PANEL_APP_TILES[k], PANEL_APP_ICONS[k], False, px(1, s))
        panel_label(scr, tok, f, t, tb[1] + tb[3] + ty, t[2] - px(16, s), MENU_DEFS["M"]["labels"][k])
    a = agrid_area(g)
    if agrid_searching(g) and agrid_shown(g) == 0:
        text(scr, f, (g["w"] - text_w(f, AGRID_NONE)) // 2, a[1] + px(24, s), AGRID_NONE, tok["text.muted"])
    pages = agrid_pages(g)
    for i in range(pages if pages > 1 else 0):
        cell = agrid_dot_cell(g, i)
        fill_round_aa(scr, (cell[0] + px(4, s), cell[1] + px(8, s), px(8, s), px(8, s)), px(4, s),
                      tok["accent"] if i == g["page"] else tok["text.muted"], 256)


AGRID_SCENES = ("appgrid", "appgrid_key", "appgrid_search", "appgrid_none", "appgrid_nosearch", "appgrid_plain",
                "apps_hover", "apps_pressed")


def scene_appgrid(scr, tok, s, name):
    """tests/desktopdump.c's scene_appgrid (1.6a R4-3)."""
    W, H = scr.w, scr.h
    if name in ("apps_hover", "apps_pressed"):
        L = taskbar(scr, tok, FIXED_CLOCK, apps="hover" if name == "apps_hover" else "pressed")
        return "the App grid button at (%d, %d) %dx%d" % L["apps"]
    query = {"appgrid_search": b"co", "appgrid_none": b"zz", "appgrid_nosearch": None}.get(name, b"")
    plain = name == "appgrid_plain"
    scene_background(scr, tok, s)
    if (W, H) not in _glow_frosts:
        _glow_frosts[(W, H)] = Frost(bytes(scr.pix), W, H, px(4, s))
    frost = _glow_frosts[(W, H)]
    g = agrid_new(s, W, H, work_h(H, s), MENU_APPS, query)
    if name != "appgrid":
        g["sel"], g["by_key"] = agrid_first(g), True
    if name == "appgrid_search":
        g["field"] = True
    agrid_draw(scr, tok, g, None if plain else frost)
    taskbar(scr, tok, FIXED_CLOCK, backdrop=None if plain else frost, glass=GLASS["Medium"], apps="open")
    a, fd = agrid_area(g), agrid_field(g)
    return "the App grid %d x %d a page (area (%d, %d) %dx%d), the field (%d, %d) %dx%d, %d shown, item %d " \
        "selected%s%s" % ((agrid_cols(g), agrid_rows(g)) + a + fd + (agrid_shown(g), g["sel"]) +
                          (", the field focused" if g["field"] else "", ", no backdrop" if plain else ""))


# ---- 1.6a S4c: Madire Settings (kernel/display/ui_settings.h's rules) ----

SETTINGS_SIZE, SETTINGS_MIN = (720, 552), (720, 528)
SET_PAGES = ("Home", "Colours", "Background", "Desktop", "About")
SET_ICONS = ("place_home", "palette", "place_pictures", "place_desktop", "about")
SET_GLASS = ("Subtle", "Medium", "Strong")
SET_SIZES = ("Small", "Medium", "Large")
SET_NOTES = (None, "Live mode: changes last until you turn Madire off.",
             "/home is read-only: changes last until you restart.")
# The controls' numbers (ui_settings.h's enum): each group's first and count.
SET_GROUPS = {"nav": (1, 5), "card": (6, 4), "mode": (10, 2), "accent": (12, 8), "glass": (20, 3), "tile": (23, 9),
              "size": (32, 3), "auto": (35, 1), "align": (36, 1), "show": (37, 1), "copy": (38, 1)}
SET_ON_PAGE = (("nav", "card"), ("nav", "mode", "accent", "glass"), ("nav", "tile"),
               ("nav", "size", "auto", "align", "show"), ("nav", "copy"))


def settings_state(**kw):
    """A state of the window: what ui_settings.h's struct holds."""
    v = {"page": 0, "light": LIGHT, "accent": 0, "background": 0, "glass": 1, "note": 0, "desk_on": True, "size": 1,
         "auto": False, "align": True, "show": True, "focus": 0, "hover": 0, "ring": False,
         "about": (b"1.6", b"Limine 12.9.3", DUMP_DISPLAY, b"127 MB", DISK_TEXTS["rw"][0])}
    v.update(kw)
    return v


def _set_at(s, r, x, y, w, h):
    """A rectangle of the page's 472 dp column, in dp from its left and the window's top."""
    side = r[0] + px(200, s)
    cx = side + (r[0] + r[2] - side - px(472, s)) // 2
    return (cx + px(x, s), r[1] + px(y, s), px(w, s), px(h, s))


def settings_rect(v, s, r, part):
    """A control's rectangle, or None when it is not on the page."""
    for name in SET_ON_PAGE[v["page"]]:
        first, n = SET_GROUPS[name]
        if first <= part < first + n:
            break
    else:
        return None
    i, t = part - first, 60 + (42 if v["note"] else 0)
    if name == "nav":
        return (r[0] + px(10, s), r[1] + px(56 + 38 * i, s), px(180, s), px(34, s))
    if name == "glass" or name == "size":
        return _set_at(s, r, 229 + 76 * i, t + (344 if name == "glass" else 60), 76, 26)
    x, y, w, h = {"card": (i % 2 * 240, 48 + i // 2 * 132, 232, 120), "mode": (i * 240, 24, 232, 142),
                  "accent": (18 + 42 * i, 242, 28, 28), "tile": (i % 5 * 97, 216 + i // 5 * 92, 84, 56),
                  "auto": (416, 120, 40, 22), "align": (416, 178, 40, 22), "show": (416, 236, 40, 22),
                  "copy": (368, 32, 88, 32)}[name]
    return _set_at(s, r, x, t + y, w, h)


def settings_client(scr, s, r, v):
    """The window's content at r, in state v (settings_state)."""
    light, acc, bg = v["light"], v["accent"], v["background"]
    T = theme_colours(light, acc)
    F, B, SM = font(s, False), font(s, True), font_small(s)
    d = lambda n: px(n, s)
    ring_part = v["focus"] if v["ring"] else 0
    top = 60 + (42 if v["note"] else 0)
    cx = _set_at(s, r, 0, 0, 1, 1)[0]
    at = lambda x, y, w, h: _set_at(s, r, x, y, w, h)

    def tx(f, x, y, t, c):
        text(scr, f, x, y, t if isinstance(t, bytes) else t.encode("latin-1"), T[c])

    def mid(f, x, w, y, t, c):
        tx(f, x + _tdiv(w - text_w(f, t.encode("latin-1")), 2), y, t, c)

    def right(f, x1, y, t, c):
        t = t if isinstance(t, bytes) else t.encode("latin-1")
        tx(f, x1 - text_w(f, t), y, t, c)

    def rr(q, rad, c, a=256):
        fill_round_aa(scr, q, d(rad), c, a)

    def card(q, edge="border"):
        rr(q, 12, T["surface"])
        frame_round_aa(scr, q, d(12), d(1), T[edge], 256)

    def ring(q, rad, by=4, c="accent"):
        frame_round_aa(scr, inflate(q, d(by)), d(rad + by), d(2), T[c], 256)

    def check(x, y):
        rr((x, y, d(20), d(20)), 10, T["accent"])
        icon(scr, "check", x + d(3), y + d(3), d(14), T["text.on.accent"])

    def head(y, t, line=None):
        tx(B, cx, r[1] + d(y), t, "text")
        if line:
            tx(SM, cx, r[1] + d(y + 19), line, "text.muted")

    def rect_of(name, i=0):
        return settings_rect(v, s, r, SET_GROUPS[name][0] + i)

    def num(name, i=0):
        return SET_GROUPS[name][0] + i

    def mini(q, lt, ground):
        """A small desktop of the theme lt."""
        t = theme_colours(lt, acc)
        x, y, w, h = q
        rr(q, 8, solid_rgb(lt, ground) if ground else t["bg.base"])
        if not ground:
            for k in range(5):
                rr((x + w * 2 // 5 + d(6 * k), y + h // 3 + d(5 * k), w // 2 - d(12 * k), h // 2 - d(8 * k)), 20,
                   t["accent.glow"], 34)
        vx, vy, vw, vh = x + w // 5, y + h // 6, w * 11 // 20, h // 2
        rr((vx, vy, vw, vh), 6, t["surface.window"])
        frame_round_aa(scr, (vx, vy, vw, vh), d(6), d(1), t["border.window"], 256)
        rr((vx + d(1), vy + d(1), w // 7, vh - 2 * d(1)), 5, t["surface.side"])
        for k in range(3):
            rr((vx + w // 7 + d(10), vy + d(12 + 11 * k), w // 4 - d(9 * k), d(4)), 2, t["text.muted"], 200)
        bw = w * 2 // 5
        bx = x + (w - bw) // 2
        rr((bx, y + h - d(17), bw, d(11)), 5, t["surface.bar"])
        frame_round_aa(scr, (bx, y + h - d(17), bw, d(11)), d(5), d(1), t["surface.bar.edge"], 256)
        for k in range(4):
            rr((bx + d(8 + 11 * k), y + h - d(14), d(6), d(6)), 2, t["text.muted"] if k else t["accent"])

    def three(y, names, group, sel, on):
        q = at(226, y, 234, 32)
        rr(q, 8, T["surface.active"])
        for i, n in enumerate(names):
            g = at(229 + 76 * i, y + 3, 76, 26)
            chosen = on and i == sel
            if chosen:
                rr(g, 6, T["accent"])
            mid(B if chosen else F, g[0], g[2], r[1] + d(y + 8), n,
                "text.on.accent" if chosen else "text" if on else "disabled")
            if ring_part == num(group, i) and not chosen:
                frame_round_aa(scr, g, d(6), d(2), T["accent"], 256)
        if num(group) <= ring_part < num(group, 3):
            ring(q, 8)

    def switch(name, on, grey):
        q = rect_of(name)
        rr(q, 11, T["accent" if on else "switch.off"], 110 if grey else 256)
        rr((q[0] + d(21 if on else 3), q[1] + d(3), d(16), d(16)), 8, T["text.on.accent"] if on else 0xFFFFFF,
           140 if grey else 256)
        if ring_part == num(name):
            ring(q, 11)

    # The sidebar.
    fill(scr, (r[0], r[1], d(200), r[3]), T["surface.side"])
    fill(scr, (r[0] + d(200) - d(1), r[1], d(1), r[3]), T["border"])
    tx(B, r[0] + d(20), r[1] + d(17), "Settings", "text")
    for i, name in enumerate(SET_PAGES):
        q, on = rect_of("nav", i), i == v["page"]
        if on:
            rr(q, 7, T["row.sel"])
            rr((q[0], q[1] + d(8), d(3), d(18)), 1, T["accent"])
        elif v["hover"] == num("nav", i):
            rr(q, 7, T["surface.active"])
        icon(scr, SET_ICONS[i], q[0] + d(12), q[1] + d(8), d(18), T["accent" if on else "text.muted"])
        tx(B if on else F, q[0] + d(42), q[1] + d(9), name, "text.selected" if on else "text")
        if ring_part == num("nav", i):
            ring(q, 9, 0)
    side = r[0] + d(200)
    mid(B, side, r[0] + r[2] - side - d(120), r[1] + d(17), SET_PAGES[v["page"]], "text")
    if v["note"]:
        q = at(0, 60, 472, 32)
        rr(q, 8, T["surface.active"])
        icon(scr, "about", q[0] + d(10), q[1] + d(8), d(16), T["text"])
        tx(SM, q[0] + d(34), q[1] + d(9), SET_NOTES[v["note"]], "text")
    page = SET_PAGES[v["page"]]
    version = v["about"][0].decode("latin-1")
    if page == "Home":
        head(top, "Make Madire yours", "Choose a category. Changes apply at once.")
        icons = "Not available" if not v["desk_on"] else SET_SIZES[v["size"]] + " icons" if v["show"] else "Icons hidden"
        grid = ("" if not v["desk_on"] else "Auto arrange on" if v["auto"] else
                "Align to grid on" if v["align"] else "Align to grid off")
        cards = (("Light" if light else "Dark", "%s accent, %s glass" % (ACCENT_NAMES[acc], SET_GLASS[v["glass"]])),
                 (BACKGROUND_NAMES[bg], "Changes with Dark and Light" if bg else "Or one of eight colours"),
                 (icons, grid), ("Madire OS " + version, v["about"][4]))
        for i, (a, b) in enumerate(cards):
            q = rect_of("card", i)
            card(q, "accent" if v["hover"] == num("card", i) else "border")
            rr((q[0] + d(16), q[1] + d(16), d(36), d(36)), 8, T["row.sel"])
            icon(scr, SET_ICONS[i + 1], q[0] + d(25), q[1] + d(25), d(18), T["accent"])
            tx(B, q[0] + d(64), q[1] + d(26), SET_PAGES[i + 1], "text")
            icon(scr, "chevron", q[0] + d(204), q[1] + d(27), d(14), T["text.muted"])
            tx(F, q[0] + d(16), q[1] + d(66), a, "text")
            tx(SM, q[0] + d(16), q[1] + d(88), b, "text.muted")
            if ring_part == num("card", i):
                ring(q, 12)
    elif page == "Colours":
        head(top, "Mode")
        for i in range(2):
            q, on = rect_of("mode", i), (i == 1) == bool(light)
            card(q, "accent" if v["hover"] == num("mode", i) else "border")
            mini((q[0] + d(8), q[1] + d(8), d(216), d(100)), i == 1, bg)
            tx(B if on else F, q[0] + d(14), q[1] + d(117), ("Dark", "Light")[i], "text")
            if on:
                frame_round_aa(scr, q, d(12), d(2), T["accent"], 256)
                check(q[0] + d(202), q[1] + d(114))
            if ring_part == num("mode", i):
                ring(q, 12)
        head(top + 182, "Accent colour", "Used for buttons, switches and the selected row.")
        card(at(0, top + 224, 472, 64))
        for i in range(8):
            q = rect_of("accent", i)
            rr(q, 14, theme_colours(light, i)["accent"])
            if i == acc:
                ring(q, 14, 4, "text")
                icon(scr, "check", q[0] + d(6), q[1] + d(6), d(16), T["text.on.accent"])
            if ring_part == num("accent", i):
                ring(q, 14, 7)
        right(F, cx + d(454), r[1] + d(top + 249), ACCENT_NAMES[acc], "text")
        head(top + 304, "Transparency")
        card(at(0, top + 328, 472, 58))
        tx(F, cx + d(16), r[1] + d(top + 340), "Glass strength", "text")
        tx(SM, cx + d(16), r[1] + d(top + 360), "How much shows through", "text.muted")
        three(top + 341, SET_GLASS, "glass", v["glass"], True)
    elif page == "Background":
        card(at(0, top, 472, 156))
        mini(at(12, top + 12, 210, 132), light, bg)
        tx(B, cx + d(240), r[1] + d(top + 36), BACKGROUND_NAMES[bg], "text")
        tx(SM, cx + d(240), r[1] + d(top + 60), "One plain colour" if bg else "The blue glow with the M", "text.muted")
        tx(SM, cx + d(240), r[1] + d(top + 78), "Changes with Dark and Light", "text.muted")
        head(top + 172, "Choose a background", "Every colour has a Dark and a Light version.")
        for i in range(9):
            q = rect_of("tile", i)
            if i:
                rr(q, 8, solid_rgb(light, i))
            else:
                mini(q, light, 0)
            frame_round_aa(scr, q, d(8), d(1), T["text.muted"], 256)
            if i == bg:
                ring(q, 8)
                check(q[0] + d(58), q[1] + d(6))
            if ring_part == num("tile", i):
                ring(q, 8, 7)
            mid(SM, q[0], q[2], q[1] + d(64), BACKGROUND_NAMES[i] if i else "Madire", "text")
    elif page == "Desktop":
        t = top + 44
        head(top, "Desktop icons", "The same choices as the desktop's View menu.")
        card(at(0, t, 472, 232))
        for i, (a, b) in enumerate((("Icon size", "How large desktop icons are"),
                                    ("Auto arrange", "Keeps icons in order, with no gaps"),
                                    ("Align to grid", "Icons move to the nearest free place"),
                                    ("Show desktop icons", "Hides icons; your files stay in Desktop"))):
            tx(F, cx + d(16), r[1] + d(t + 58 * i + 12), a, "text")
            tx(SM, cx + d(16), r[1] + d(t + 58 * i + 32), b, "text.muted")
            if i:
                fill(scr, at(16, t + 58 * i, 440, 1), T["border"])
        three(t + 13, SET_SIZES, "size", v["size"], v["desk_on"])
        switch("auto", v["auto"], not v["desk_on"])
        switch("align", v["align"], not v["desk_on"] or v["auto"])
        switch("show", v["show"], not v["desk_on"])
    else:
        card(at(0, top, 472, 96))
        q = at(20, top + 16, 64, 64)
        rr(q, 14, theme_colours(False, 0)["surface.bar"])
        m = K.fx(56 * q[2], 64 * 210)
        logo(scr, T, (q[0] << 8) + K.fx(q[2], 2) - 144 * m, (q[1] << 8) + K.fx(q[2], 2) - K.mul(K.fx(167, 2), m), m)
        tx(B, cx + d(104), r[1] + d(top + 26), "Madire OS " + version, "text")
        tx(SM, cx + d(104), r[1] + d(top + 50), "Simple. Secure. Further together.", "text.muted")
        q = rect_of("copy")
        rr(q, 8, T["surface.hover" if v["hover"] == num("copy") else "surface.active"])
        mid(F, q[0], q[2], q[1] + d(8), "Copy", "text")
        if ring_part == num("copy"):
            ring(q, 8)
        card(at(0, top + 112, 472, 200))
        for i, (a, b) in enumerate(zip(ABOUT_LABELS, v["about"])):
            y = r[1] + d(top + 112 + 40 * i + 13)
            tx(F, cx + d(16), y, a, "text.muted")
            right(F, cx + d(456), y, fit(F, b, d(300)), "text")
            if i:
                fill(scr, at(16, top + 112 + 40 * i, 440, 1), T["border"])


def settings_size(w, bar, s):
    """desktop.c's setup_windows: 720 x 552 dp, 528 high where that does not
    fit above the taskbar, never larger than the area; its smallest size."""
    h = px(SETTINGS_SIZE[1], s)
    low = px(SETTINGS_MIN[1], s)
    h = min(h if h <= bar else low, bar)
    ww = min(px(SETTINGS_SIZE[0], s), w)
    return ww, h, (ww, min(low, h))


def settings_window(scr, tok, s, r, active, close, v, extra=None):
    extra = dict(extra or {"buttons": {"min", "max"}, "min": "normal", "max": "normal", "maximised": False,
                           "size": (r[2], r[3])}, grows=True, header=True)
    window(scr, tok, s, r, b"Settings", "settings", active, close, lambda scr_, r_: settings_client(scr_, s, r_, v), extra)


# tests/desktopdump.c's scenes (the same table there).
SETTINGS_SCENES = {
    "settings_home": {},
    "settings_home_key": dict(accent=3, background=2, glass=2, note=1, show=False, focus=7, hover=9, ring=True),
    "settings_colours": dict(page=1),
    "settings_background": dict(page=2),
    "settings_background_key": dict(page=2, accent=5, background=7, note=2, focus=26, hover=1, ring=True),
    "settings_desktop": dict(page=3),
    "settings_desktop_key": dict(page=3, accent=2, size=2, auto=True, show=False, focus=35, ring=True),
    "settings_desktop_off": dict(page=3, accent=6, note=1, desk_on=False, focus=4, ring=True),
    "settings_about": dict(page=4),
    "settings_about_key": dict(page=4, accent=7, focus=38, hover=38, ring=True),
    **{"settings_" + n.lower(): dict(page=1, accent=i, background=i, glass=i % 3, ring=True, hover=10 + i % 2,
                                     focus=(1, 12, 13, 20, 22, 10, 11, 19)[i])
       for i, n in enumerate(ACCENT_NAMES) if i},
}


def scene_settings(scr, tok, s, name):
    """tests/desktopdump.c's scene_settings: the window centred above the
    taskbar on bg.deep, focused (at 800x600 528 dp high)."""
    v = settings_state(light=LIGHT, **SETTINGS_SCENES[name])
    W, H = scr.w, work_h(scr.h, s)
    w, h = px(SETTINGS_SIZE[0], s), px(SETTINGS_SIZE[1], s)
    if h > H:
        h = px(SETTINGS_MIN[1], s)
    r = (max(0, (W - w) // 2), max(0, (H - h) // 2), w, h)
    settings_window(scr, theme_colours(LIGHT, v["accent"]), s, r, True, "normal", v, dict(
        buttons={"min", "max"}, min="normal", max="normal", maximised=False, size=(w, h), fx=True))
    return "the page %s, the window at (%d, %d) %dx%d" % ((SET_PAGES[v["page"]],) + r)


# ---- 1.5 stage 15b: the desktop's icons and dialog (kernel/display/ui_deskicons.h, ui_deskdraw.h) ----

DESK_ICONS_MAX = 128
DESK_TRASH_NAME = b"Trash"
DESK_DLG_TITLE = b"Desktop"
DESK_AROUND = ((-1, -1), (0, -1), (1, -1), (-1, 0), (1, 0), (-1, 1), (0, 1), (1, 1))


# 1.6a D2 (ui_deskicons.h): each size's cell w and h, icon, icon's top and name's top, in dp, by the
# kernel's numbers (0 Medium, every measure before D2; 1 Large; 2 Small).
DESK_SIZES = ((92, 82, 44, 6, 56), (115, 102, 55, 8, 70), (74, 66, 35, 5, 45))
DESK_GAP, DESK_MARGIN_X, DESK_MARGIN_Y, DESK_RADIUS = 10, 20, 22, 10
DESK_PLATE_A, DESK_EDGE_A, DESK_SHADOW_A, DESK_CUT_A = 72, 192, 128, 77   # edge 0.75 (the owner, 1.6a R3)


def desk_metrics(s, size=0):
    """ui_deskicons.c's di_metrics (1.6a R3): margins x and y, cell w and h, gap; 1.6a D2: at a size."""
    cw, ch = DESK_SIZES[size][:2]
    return (px(DESK_MARGIN_X, s), px(DESK_MARGIN_Y, s), px(cw, s), px(ch, s), px(DESK_GAP, s))


def desk_place_px(size, s, dp, down):
    """1.6a D2 (ui_deskicons.h's desk_icons_px): the pixel of a place's x
    (or y with `down`) in dp: the whole grid steps in the grid's own
    pixels, the rest scaled."""
    m, c = (DESK_MARGIN_Y, DESK_SIZES[size][1]) if down else (DESK_MARGIN_X, DESK_SIZES[size][0])
    if dp < m:
        return px(dp, s)
    steps, rest = divmod(dp - m, c + DESK_GAP)
    return px(m, s) + steps * (px(c, s) + px(DESK_GAP, s)) + px(rest, s)


def _c_div(a, b):
    """C's integer division (towards zero)."""
    q = abs(a) // abs(b)
    return q if (a >= 0) == (b > 0) else -q


def desk_layout(w, h, s, items, size=0, hidden=False):
    """ui_deskicons.h (1.6a R3, the concept's column): 92 x 82 dp cells
    10 dp apart in columns from the top left of the area above the taskbar,
    20 dp in across and 22 dp down; the Trash and `items` items, as many as
    fit, at most DESK_ICONS_MAX. 1.6a D2: another size's cells; hidden:
    no icon, the Trash neither."""
    bar = work_h(h, s)                  # 1.6a R4-2c: the work area's end
    mx, my, cw, ch, g = desk_metrics(s, size)
    cols = max(_c_div(w - 2 * mx + g, cw + g), 1)
    rows = max(_c_div(bar - 2 * my + g, ch + g), 1)
    return {"s": s, "rows": rows, "cols": cols, "size": size, "hidden": hidden,
            "n": 0 if hidden else min(items + 1, rows * cols, DESK_ICONS_MAX)}


def desk_cell_of(d, i):
    """1.6a D1: icon i's cell number (col x rows + row): from the kernel's
    "files: desk cells" lines while places are in use (d["cells"]), else i
    (the packed grid); None if it has none."""
    cells = d.get("cells")
    if cells is None:
        return i
    c = cells[i] if i < len(cells) else 0xFFFF
    return None if c == 0xFFFF else c


def desk_cell(d, i):
    if not 0 <= i < d["n"]:
        return (0, 0, 0, 0)
    mx, my, cw, ch, g = desk_metrics(d["s"], d["size"])
    if d.get("at") is not None:         # 1.6a D2: free places, in dp
        p = d["at"][i] if i < len(d["at"]) else None
        if p is None:
            return (0, 0, 0, 0)
        return (desk_place_px(d["size"], d["s"], p[0], False), desk_place_px(d["size"], d["s"], p[1], True), cw, ch)
    c = desk_cell_of(d, i)
    if c is None or c >= d["rows"] * d["cols"]:
        return (0, 0, 0, 0)
    return (mx + (c // d["rows"]) * (cw + g), my + (c % d["rows"]) * (ch + g), cw, ch)


def desk_cell_rect(d, col, row):
    """1.6a D1: cell (col, row)'s rectangle (an icon there or not)."""
    mx, my, cw, ch, g = desk_metrics(d["s"], d["size"])
    return (mx + col * (cw + g), my + row * (ch + g), cw, ch)


def desk_at(d, x, y):
    """desk_icons_at: the icon whose cell holds (x, y), or -1 (the gaps too)."""
    if d.get("at") is not None:         # 1.6a D2: free places
        return next((i for i in range(d["n"]) if WM.inside(desk_cell(d, i), x, y)), -1)
    mx, my, cw, ch, g = desk_metrics(d["s"], d["size"])
    rx, ry = x - mx, y - my
    if rx < 0 or ry < 0:
        return -1
    col, row = rx // (cw + g), ry // (ch + g)
    if col >= d["cols"] or row >= d["rows"] or rx % (cw + g) >= cw or ry % (ch + g) >= ch:
        return -1
    c = col * d["rows"] + row
    if d.get("cells") is None:
        return c if c < d["n"] else -1
    for i in range(d["n"]):             # 1.6a D1: the icon in that cell
        if desk_cell_of(d, i) == c:
            return i
    return -1


def desk_field_rect(d, i):
    s, c = d["s"], desk_cell(d, i)
    return (c[0] + px(2, s), c[1] + px(DESK_SIZES[d["size"]][4] - 6, s), c[2] - px(4, s), px(26, s))


def desk_view(w, h, items=(), sel=(), cursor=-1, ring=False, drop=-1, renaming=-1, field=None, trash=False,
              band=None, cells=None, size=0, hidden=False, at=None):
    """The desktop's icons as drawn: items [(name bytes, colour icon)] of
    the Desktop folder (icon k + 1 is items[k]), the icons selected, the
    cursor and its ring, a drag's target icon, the icon renamed and its
    Field, whether the Trash holds something, the band (x, y, w, h);
    1.6a D1: each icon's cell (None: packed); 1.6a D2: the size, hidden,
    each icon's free place [(x, y) in dp or None] (None: on the grid)."""
    s = scale_of(w, h)
    lay = desk_layout(w, h, s, len(items), size, hidden)
    if cells is not None:
        lay["cells"] = list(cells)
    if at is not None:
        lay["at"] = list(at)
    return {"layout": lay, "items": list(items), "sel": set(sel), "cursor": cursor,
            "ring": ring, "drop": drop, "renaming": renaming, "field": field, "trash": trash, "band": band}


def desk_key(v):
    f = v["field"]
    cells, at = v["layout"].get("cells"), v["layout"].get("at")
    return (v["layout"]["n"], v["layout"]["size"], tuple(at) if at is not None else None, tuple(v["items"]), tuple(sorted(v["sel"])), v["cursor"], v["ring"], v["drop"],
            v["renaming"], (f.buf, f.pos, f.first, getattr(f, "sel", False)) if f else None, v["trash"], v["band"],
            tuple(cells) if cells is not None else None)


def desk_icon(scr, tok, name, x, y, p, s, cut=False):
    """A desktop icon with its 1 dp bg.deep edge: the icon in bg.deep alone,
    shifted by 1 dp to each of its eight neighbours, then in its colours;
    1.6a R3: a cut icon on its bg.deep silhouette, its colours mixed
    DESK_CUT_A towards bg.deep (the icon at 0.70)."""
    e = px(1, s)
    for dx, dy in DESK_AROUND:
        cicon(scr, name, x + dx * e, y + dy * e, p, mono=tok["bg.deep"])
    if cut:
        cicon(scr, name, x, y, p, mono=tok["bg.deep"])
        cicon(scr, name, x, y, p, on=tok["bg.deep"], dim=DESK_CUT_A)
    else:
        cicon(scr, name, x, y, p)


DESK_BAND = "accent.2"                  # 1.6a S4c: the box-selection band (`accent` before)


def desk_draw(scr, tok, v):
    """ui_desk_draw (1.6a R3, the concept): each icon's marks (the accent
    plate at 0.28 with its accent.2 edge at 0.75, radius 10 dp; the focus
    ring in `text`), its 44 dp icon with its edge, its name in the label
    face over a black 0.50
    shadow 1 dp lower (no plate) or the rename field; then the band.
    1.6a D2: the icon and the name where the size says (DESK_SIZES)."""
    d = v["layout"]
    s = d["s"]
    f = font_label(s)
    _, _, icon_dp, icon_y, label_y = DESK_SIZES[d["size"]]
    ip, g, R = px(icon_dp, s), px(2, s), px(DESK_RADIUS, s)
    keep = scr.clip
    for i in range(d["n"]):
        cell = desk_cell(d, i)
        scr.clip = meet(keep, cell)
        if scr.clip is None:
            continue
        if i in v["sel"]:
            fill_round_aa(scr, cell, R, tok["accent"], DESK_PLATE_A)
            frame_round_aa(scr, cell, R, px(1, s), tok["accent.2"], DESK_EDGE_A)
        if v["ring"] and v["cursor"] == i:      # `text` since R3-2 (the owner): `accent` was 1.80:1 on the plate
            frame_round(scr, inflate(cell, -g), R - g, g, 15, tok["text"])
        if v["drop"] == i:
            fill_round(scr, cell, R, 15, tok["surface.hover"])
            frame_round(scr, cell, R, px(1, s), 15, tok["accent"])
        cut_ = False
        if i == 0:
            name, ic = DESK_TRASH_NAME, "trash_full" if v["trash"] else "trash"
        else:
            name, ic = v["items"][i - 1][:2]
            cut_ = len(v["items"][i - 1]) > 2 and bool(v["items"][i - 1][2])
        if ic:
            desk_icon(scr, tok, ic, cell[0] + (cell[2] - ip) // 2, cell[1] + px(icon_y, s), ip, s, cut_)
        if v["renaming"] == i and v["field"] is not None:
            field_draw(scr, tok, v["field"], desk_field_rect(d, i), s, True)
        else:
            cut = fit(f, shown_name(name), cell[2] - 4 * g, LIST_TEXT_MAX)
            cw_ = text_w(f, cut)
            tx, ty = cell[0] + (cell[2] - cw_) // 2, cell[1] + px(label_y, s)
            text_alpha(scr, f, tx, ty + px(1, s), cut, LABEL_SHADOW_RGB, DESK_SHADOW_A)
            text(scr, f, tx, ty, cut, tok["text"])
    scr.clip = keep
    if v["band"] is not None:
        frame_round(scr, v["band"], 0, px(1, s), 15, tok[DESK_BAND])


def desk_dialog_new(w, h, s, line1, line2, labels, focus=0, ring=False, st=("normal", "normal"), close="normal",
                    line3=b""):
    """ui_deskdraw.h's dialog on a w x h screen: centred above the taskbar;
    labels: [b"OK"] (a message) or [b"Cancel", action] (a question). 1.6a
    S4c-2: a third line (1.5 stage 15e's) makes it 20 dp taller."""
    dw, dh, bar = px(360, s), px(192 if line3 else 172, s), work_h(h, s)     # 1.6a R4-2c: the work area's end
    return {"r": ((w - dw) // 2, max((bar - dh) // 2, 0), dw, dh), "s": s,
            "lines": (line1, line2) + ((line3,) if line3 else ()),
            "labels": list(labels), "focus": focus, "ring": ring, "st": list(st), "close": close}


def desk_dialog_button(r, s, buttons, b):
    """A question's buttons from 136 and 240 dp across, a message's one from
    240 dp; 96 dp wide, from 116 to 148 dp down (20 dp lower in a dialog
    with a third line, 192 dp tall)."""
    a = 136 if buttons == 2 and b == 0 else 240
    x0, x1 = px(a, s), px(a + 96, s)
    y = 136 if r[3] == px(192, s) else 116
    return (r[0] + x0, r[1] + px(y, s), x1 - x0, px(y + 32, s) - px(y, s))


def desk_dialog_draw(scr, tok, s, dlg):
    """The desktop's dialog: a window (always active) titled "Desktop" with
    the Desktop folder's icon, its two lines cut to 312 dp, its buttons (the
    last in the accent style, bold: the action, or a message's OK)."""
    t = tok
    st = [([t["surface.active"], t["surface.hover"], t["accent.pressed"]], [t["text"]] * 3, False, 4, 15),
          ([t["accent"], t["accent.hover"], t["accent.pressed"]], [t["text.on.accent"], t["text.on.accent"], t["text"]],
           True, 4, 15)]
    n = len(dlg["labels"])

    def client(scr_, r):
        f = font(s, False)
        for k, y in ((0, 56), (1, 76), (2, 96))[:len(dlg["lines"])]:
            text(scr_, f, r[0] + px(24, s), r[1] + px(y, s), fit(f, dlg["lines"][k] or b"", px(312, s), 96),
                 tok["text"])
        for b in range(n):
            button(scr_, tok, desk_dialog_button(r, s, n, b), st[1 if b == n - 1 else 0], dlg["st"][b],
                   dlg["ring"] and dlg["focus"] == b, s, lab=dlg["labels"][b])
    # 1.6a R3: the v0.3 frame (ui_deskdraw.c's dialog through ui_window_draw_fx), opaque (Q1)
    window(scr, tok, s, dlg["r"], DESK_DLG_TITLE, "desktop", True, dlg["close"], client,
           {"buttons": set(), "min": "normal", "max": "normal", "maximised": False, "size": None, "fx": True})


# The desktop's static scenes (tests/desktopdump.c builds the same; part static compares them).
# 1.6a R3: photo.png (icon 3) cut, drawn dimmed.
DESK_SCENE_ITEMS = [(b"Projects", "folder"), (b"notes.txt", "textfile"), (b"photo.png", "file", True),
                    (b"A name much longer than its cell.txt", "textfile"), (b"shortcut", "link"),
                    (b"caf\xe9 \x01menu.txt", "textfile")]
DESK_SCENES = ("desk_icons", "desk_selected", "desk_band", "desk_drop", "desk_rename", "desk_full", "desk_ask",
               "desk_message", "desk_large", "desk_small", "desk_free")     # 1.6a D2: the last three
# desk_free's places in dp (tests/desktopdump.c's dsize_at): Align icons to grid off
DESK_SCENE_AT = ((0, 0), (131, 7), (233, 101), (37, 190), (340, 55), (338, 243), (501, 333))


def scene_desk(scr, tok, s, name):
    """tests/desktopdump.c's stage 15b scenes on bg.deep: the icons of a
    Desktop folder of DESK_SCENE_ITEMS in their states, or the dialog."""
    W, H = scr.w, scr.h
    items = DESK_SCENE_ITEMS
    v = desk_view(W, H, items)
    if name in ("desk_large", "desk_small", "desk_free"):       # 1.6a D2
        v = desk_view(W, H, items, (1, 2), 2, True, size={"desk_large": 1, "desk_small": 2}.get(name, 0),
                      at=DESK_SCENE_AT if name == "desk_free" else None)
    desc = "the desktop's icons (%d of %d items shown)" % (v["layout"]["n"] - 1, len(items))
    if name == "desk_selected":
        v.update({"sel": {2, 4}, "cursor": 4, "ring": True})
        desc += ", icons 2 and 4 selected, the ring on 4"
    elif name == "desk_band":
        c1, c3 = desk_cell(v["layout"], 1), desk_cell(v["layout"], 3)
        v.update({"sel": {1, 2, 3}, "band": (c1[0] + px(20, s), c1[1] + px(30, s), px(60, s),
                                             c3[1] + px(10, s) - c1[1] - px(30, s))})
        desc += ", the band across icons 1 to 3"
    elif name == "desk_drop":
        v.update({"sel": {2}, "drop": 1})
        desc += ", icon 2 selected, the folder icon 1 a drop target"
    elif name == "desk_rename":
        fl = Field(items[1][0])
        fl.sel = True
        field_fit_font(fl, desk_field_rect(v["layout"], 2), s, font(s, False))
        v.update({"sel": {2}, "cursor": 2, "renaming": 2, "field": fl})
        desc += ", icon 2 renamed (its whole name selected)"
    elif name == "desk_full":
        v.update({"trash": True, "sel": {0}, "cursor": 0, "ring": True})
        desc += ", the Trash full, selected, the ring on"
    if name in ("desk_ask", "desk_message"):
        if name == "desk_ask":
            dlg = desk_dialog_new(W, H, s, b"Delete 'notes.txt' permanently?", b"", [b"Cancel", b"Delete"], 0, True,
                                  ("normal", "hover"))
        else:
            dlg = desk_dialog_new(W, H, s, b"Can't paste 'notes.txt': the disk is", b"full.", [b"OK"], 0, False,
                                  ("hover", "normal"), "normal")
        desk_dialog_draw(scr, tok, s, dlg)
        return "the desktop's dialog at (%d, %d) %dx%d: %r, buttons %s" % (dlg["r"] + (dlg["lines"],
                                                                                    b"/".join(dlg["labels"])))
    desk_draw(scr, tok, v)
    return desc


# ---- The contrast check (1.3 stage 4a; the Design Guide, section 12) ----

RULES = {"T": 4.5, "L": 3.0, "N": 3.0}


def luminance(v):
    def ch(c):
        c /= 255
        return c / 12.92 if c <= 0.04045 else ((c + 0.055) / 1.055) ** 2.4
    return 0.2126 * ch(v >> 16 & 255) + 0.7152 * ch(v >> 8 & 255) + 0.0722 * ch(v & 255)


def contrast(a, b):
    la, lb = sorted((luminance(a), luminance(b)), reverse=True)
    return (la + 0.05) / (lb + 0.05)


def contrast_tables(root=ROOT):
    """{"Text": [...], "Icons": [...]}: section 12's two tables, each row
    (foreground, [backgrounds], [stated ratios], rule, result, where)."""
    tables, cur, in12 = {}, None, False
    for line in open(os.path.join(root, "docs/design/design-guide.md"), encoding="utf-8"):
        s = line.strip()
        if s.startswith("## "):
            in12 = s.startswith("## 12.")
            continue
        if not in12:
            continue
        if s == "**Text**":
            cur = tables.setdefault("Text", [])
        elif s == "**Icons and non-text parts**":
            cur = tables.setdefault("Icons", [])
        elif cur is not None and s.startswith("|"):
            cols = [c.strip() for c in s.strip("|").split("|")]
            if len(cols) != 6 or cols[0] == "Foreground" or set(cols[0]) <= set("-"):
                continue
            fg = re.findall(r"`([a-z][a-z0-9.]*)`", cols[0])     # 1.6a R3: digits (text.muted2)
            bgs = re.findall(r"`([a-z][a-z0-9.]*)`", cols[1])
            ratios = [float(v) for v in re.findall(r"(\d+\.\d\d)", cols[3])]
            if len(fg) == 1 and bgs and len(ratios) == len(bgs):
                cur.append((fg[0], bgs, ratios, cols[4], cols[5], cols[2]))
    return tables


CARRIED = ("carried-bar", "carried-pointer")     # 1.3 stage 5 (kernel/display/ui_trace.h)


LIGHT_AMOUNTS = {"edge.m": "UI_X_M_EDGE", "edge.tile": "UI_X_TILE_EDGE", "edge.path": "UI_X_PATH_EDGE",
                 "dot.minimised": "UI_X_DOT_MIN", "plate": "UI_X_PLATE", "cut": "UI_X_CUT", "shadow": "UI_X_SHADOW"}


def light_defines(root=ROOT):
    """tokens_light.h's colours under tokens.h's names (UI_LIGHT_X as UI_X)."""
    src = open(os.path.join(root, "kernel/display/tokens_light.h"), encoding="ascii").read()
    return {"UI_" + n: int(v, 16) for n, v in re.findall(r"^#define\s+UI_LIGHT_(\w+)\s+0x([0-9A-Fa-f]{6})u\b", src, re.M)}


def light_check():
    """1.6a S4b: the Design Guide's section 19 against the code: its colours
    against tokens_light.h (both ways, and one for every token of the
    guide), its amounts and two other colours against ui_theme.c's two
    palettes, and its wallpaper stops against wallpaper_core.c and
    make-wallpaper.py."""
    tok, amounts = light_tables()
    bad = 0

    def fail(text):
        nonlocal bad
        bad += 1
        print("LIGHT FAIL: " + text)

    defs = light_defines()
    want = {"UI_" + t.upper().replace(".", "_"): v for t, v in tok.items()}
    for n in sorted(set(want) | set(defs)):
        if want.get(n) != defs.get(n):
            fail("%s: the guide %s, tokens_light.h %s" % (n, "%06X" % want[n] if n in want else "has none",
                                                           "%06X" % defs[n] if n in defs else "has none"))
    dark = {t for t, _, _ in guide_tokens()}
    for t in sorted(dark ^ set(tok)):
        fail("%s is in only one of the two themes' tables" % t)
    src = open(os.path.join(ROOT, "kernel/display/ui_theme.c"), encoding="ascii").read()
    code = {n: [int(v) for v in re.findall(r"\[%s\]\s*=\s*(\d+)," % n, src)] for n in LIGHT_AMOUNTS.values()}
    for t, n in LIGHT_AMOUNTS.items():
        if t not in amounts or code[n] != list(amounts[t]):
            fail("%s: the guide %s, ui_theme.c (Dark, Light) %s" % (t, amounts.get(t), code[n]))
    # The two colours that close each palette: the edge, the label's shadow.
    ends = [[int(v, 16) for v in m] for m in re.findall(r"^    (?:0x|)(\w+), 0x([0-9A-F]{6})u, (?:true|false),", src.replace(
        "UI_LIGHT_TEXT, ", "0x%06Xu, " % defs.get("UI_TEXT", 0)).replace("u, 0x", ", 0x"), re.M)]
    if [list(amounts.get(t, (None, None))) for t in ("edge", "label.shadow")] != [list(c) for c in zip(*ends)]:
        fail("edge and label.shadow: the guide %s, ui_theme.c %s" % ([amounts.get("edge"), amounts.get("label.shadow")], ends))
    if set(amounts) != set(LIGHT_AMOUNTS) | {"edge", "label.shadow"}:
        fail("the amounts table's rows are %s" % sorted(amounts))
    text = open(os.path.join(ROOT, "docs/design/design-guide.md"), encoding="utf-8").read().split("\n## 19.", 1)[-1]
    m = re.search(r"three stops are `#(\w{6})`, `#(\w{6})` and `#(\w{6})`", text)
    guide = [int(v, 16) for v in m.groups()] if m else None
    model = [c[0] << 16 | c[1] << 8 | c[2] for _, c in MW.GLOW_STOPS_LIGHT]
    wsrc = open(os.path.join(ROOT, "kernel/display/wallpaper_core.c"), encoding="ascii").read()
    core = [[int(v, 16) for v in r] for r in
            re.findall(r"\{ \{ 0, 0x(\w{6})u \}, \{ 97, 0x(\w{6})u \}, \{ 205, 0x(\w{6})u \} \}", wsrc)]
    if guide != model or len(core) != 2 or core[1] != guide:
        fail("the wallpaper's stops: the guide %s, make-wallpaper.py %s, wallpaper_core.c %s" % (guide, model, core))
    print("LIGHT section 19: %d tokens, %d amounts, 3 wallpaper stops" % (len(tok), len(amounts)))
    print("LIGHT result: %s" % ("PASS" if bad == 0 else "FAIL (%d)" % bad))
    return 0 if bad == 0 else 1


def light_rows(tables, names, dark):
    """1.6a S4b: every pair of section 12 whose result is pass, computed in
    the Light theme's colours against its rule. Returns the failures. A row
    whose place is in brackets is history (a pair no longer drawn): left
    out. On a slate tile (tile.*) an icon keeps Dark's colours (dark:
    colour -> names)."""
    value = {n: v for v, ns in names.items() for n in ns}
    dvalue = {n: v for v, ns in dark.items() for n in ns}
    bad, n, low, missing = 0, 0, {"Text": (99.0, ""), "Icons": (99.0, "")}, 0
    for kind, rows in sorted(tables.items()):
        for fg, bgs, _, rule, result, where in rows:
            if rule not in RULES or not result.startswith("pass") or where.startswith("("):
                continue
            for bg in bgs:
                if fg not in value or bg not in value:
                    missing += 1
                    print("CONTRAST FAIL light row: %s on %s has no Light colour" % (fg, bg))
                    continue
                got = contrast(dvalue.get(fg, value[fg]) if bg.startswith("tile.") else value[fg], value[bg])
                n += 1
                low[kind] = min(low[kind], (got, "%s on %s" % (fg, bg)))
                if got < RULES[rule]:
                    bad += 1
                    print("CONTRAST FAIL light row: %s on %s, rule %s, ratio %.2f: %s" % (fg, bg, rule, got, where))
    bad += missing or (1 if n == 0 else 0)
    print("CONTRAST light rows: %d pairs of section 12 computed in Light, %d failures; lowest text %.2f (%s), lowest icon "
          "or control %.2f (%s)" % (n, bad, low["Text"][0], low["Text"][1], low["Icons"][0], low["Icons"][1]))
    return bad


def contrast_check(path, light=False):
    """Every pair recorded by tests/desktopdump.c (PAIR lines) must be a row
    of section 12's table (Text for text, Icons for icons and state marks)
    whose result is pass, with its stated ratio equal to the ratio
    recomputed here from tokens.h's values (WCAG 2.x, two decimals), at or
    above its rule's minimum. 1.3 stage 5: a carried pair (a fill whose
    state a bar or the pointer carries) must be a row of the Icons table
    whose result starts with "**fail alone**", its stated ratio equal to
    the recomputed one; carried-bar: the row's result names the `accent`
    bar, and in every scene that recorded the pair, the same scene also
    recorded the bar as a state pair (`accent` on that fill) that passes;
    carried-pointer: the row's result names the pointer. 1.6a R3: a pair
    on the selected desktop icon's plate (`accent` at DESK_PLATE_A over a
    token, no token itself) is computed against its rule, and the plate's
    `accent.2` edge against the token under the plate (N). 1.6a S4b: light,
    the pairs of Light scenes: the colours are tokens_light.h's, the
    amounts section 19's, each ratio is judged by its rule (the table
    states Dark's ratios), a pair on a slate tile is judged as Dark's (the
    icon keeps Dark's colours there), and every passing row of section 12
    is computed in Light too (light_rows)."""
    if light != LIGHT:
        set_light(light)
    defs = light_defines() if light else c_defines("kernel/display/tokens.h")
    edge_name = "#%06X" % M_EDGE_RGB if light else "white"
    names = {}
    for t, _, _ in guide_tokens():
        v = defs.get("UI_" + t.upper().replace(".", "_"))
        if v is not None and t not in names.get(v, []):    # 1.6a R3: v0.3 lists 9 tokens again
            names.setdefault(v, []).append(t)
    # 1.6a R4-2c: the taskbar's tiles (ui_window.h's UI_TILE_*, not tokens)
    # are named for section 12's rows: tile.files, tile.console, tile.about,
    # tile.settings (1.6a S4c-2), tile.pin and tile.icon (white), each fill
    # also pressed (tile.*.pressed).
    wdefs = c_defines("kernel/display/ui_window.h")
    for k, v in sorted(wdefs.items()):
        if k.startswith("UI_TILE_"):
            n = "tile." + k[len("UI_TILE_"):].lower()
            names.setdefault(v, []).append(n)
            if n != "tile.icon":
                names.setdefault(mix(v, TASK_PRESS_RGB, TASK_PRESS_MIX), []).append(n + ".pressed")
    dark_names = {}                     # 1.6a S4b: on a slate tile, in both themes
    for t, v, _ in guide_tokens() if light else []:
        dark_names.setdefault(c_defines("kernel/display/tokens.h").get("UI_" + t.upper().replace(".", "_")), []).append(t)
    slate = {TILE_PIN, mix(TILE_PIN, TASK_PRESS_RGB, TASK_PRESS_MIX)} if light else set()
    # Two tokens with one colour in Dark share section 12's row (the open
    # dot's accent.2 is found as icon.tint.home); Light can part them.
    shared = {n: [m for m in ns if m != n] for ns in dark_names.values() for n in ns}
    tables = contrast_tables()
    pairs, scenes, lost = {}, set(), 0
    in_scene = {}                       # (kind, fg, bg) -> the scenes that recorded it
    for line in open(path, encoding="ascii"):
        w = line.split()
        if w[:2] == ["PAIRS", "LOST"]:
            lost += 1
        if len(w) != 6 or w[0] != "PAIR":
            continue
        key = (w[1], int(w[2], 16), int(w[3], 16))
        pairs[key] = pairs.get(key, 0) + int(w[4])
        scenes.add(w[5])
        in_scene.setdefault(key, set()).add(w[5])
    bad = lost
    state_ok = {}                       # (fg, bg) of a state pair -> it passes
    carried = []
    print("CONTRAST tables: %s; %d distinct pairs from %d scenes (%s)" % (
        ", ".join("%s %d rows" % (k, len(v)) for k, v in sorted(tables.items())), len(pairs), len(scenes),
        " ".join(sorted(scenes))))
    # 1.6a R1 (decision Q6): "logo exempt; button edge >= 3:1". The logo's
    # pixels (logo.c's colours, never changed: R-4) are counted, not judged;
    # the M button's edge (white at M_EDGE_ALPHA) must reach 3:1 against the
    # darkest it can lie on: the taskbar at each transparency strength
    # (Subtle 0.96, Medium 0.88, Strong 0.80) over the Glow's three stops,
    # and the pressed (or hover) cell, whatever the scenes recorded.
    logo_n = sum(n for (kind, _, _), n in pairs.items() if kind == "logo")
    # 1.6a R3: the selected desktop icon's plate (`accent` at DESK_PLATE_A
    # over a token; the trace scenes draw it over bg.deep) has no token: the
    # Design Guide's section 12 judges it as computed (its paragraph "Text
    # on the wallpaper"; over the wallpaper itself part 10's labels check).
    # plates: the plate's colour -> (the token under it, its colour).
    acc_p = defs.get("UI_ACCENT")
    plates = {mix(c, acc_p, DESK_PLATE_A): ("/".join(nms), c) for c, nms in names.items()} if acc_p is not None else {}
    # Its 1 dp `accent.2` edge is drawn by the frame that also draws the M
    # button's edge (ui_fx.c traces both as "edge"): an edge pair in
    # `accent.2` on a plate is that edge, judged at >= 3:1 (N) as drawn
    # (accent.2 at DESK_EDGE_A over the plate) against the token under the
    # plate; only white edges are the M button's.
    acc2_p = defs.get("UI_ACCENT_2")
    # The edge lies on the plate's rim too, where its anti-aliased fill
    # covers less: `accent` at 0 to DESK_PLATE_A over the token.
    rims = {mix(c, acc_p, a): ("/".join(nms), c) for c, nms in names.items()
            for a in range(DESK_PLATE_A + 1)} if acc_p is not None else {}
    pedge = {k: n for k, n in pairs.items() if k[0] == "edge" and k[1] == acc2_p and k[1] != M_EDGE_RGB}
    if pedge:
        worst = min((contrast(mix(bg, fg, DESK_EDGE_A), rims[bg][1]) if bg in rims else 0.0, bg)
                    for (_, fg, bg) in pedge)
        ok = worst[0] >= RULES["N"]
        print("CONTRAST %s plate edge >= 3:1: accent.2 at %d/256 over the selected plate (%d pixels, %d colours under "
              "it), at worst %.2f (on #%06X%s)" % (
                  "pass" if ok else "FAIL", DESK_EDGE_A, sum(pedge.values()), len(pedge), worst[0], worst[1],
                  ", the plate over " + rims[worst[1]][0] if worst[1] in rims else ", no plate"))
        bad += not ok
    # 1.6a R4-2c: the floating bar's own outline (a frame in
    # surface.bar.edge, R1's decorative line) is counted, not judged.
    bar_edge = defs.get("UI_SURFACE_BAR_EDGE")
    outline = {k: n for k, n in pairs.items() if k[0] == "edge" and k[1] == bar_edge and k not in pedge}
    if outline:
        print("CONTRAST pass the bar's outline (surface.bar.edge, decorative): %d pixels counted" %
              sum(outline.values()))
    # 1.6a R4-3: the M panel's 1 dp outline (a frame in border.panel, as a
    # window's) is decorative too: counted, not judged.
    pnl_edge = defs.get("UI_BORDER_PANEL")
    poutline = {k: n for k, n in pairs.items() if k[0] == "edge" and k[1] == pnl_edge and k not in pedge}
    if poutline:
        print("CONTRAST pass the M panel's outline (border.panel, decorative): %d pixels counted" %
              sum(poutline.values()))
        outline = {**outline, **poutline}
    # 1.6a R4-3 (the owner's Q7): the search field's 1 dp text.muted2 edge
    # (the M panel's, the App grid's) must reach 3:1 (N) as computed against
    # each colour recorded under it (the field's fill and its rim); focused,
    # its 2 dp accent edge is judged with the rings below.
    mut2 = defs.get("UI_TEXT_MUTED2")
    fedge = {k: n for k, n in pairs.items() if k[0] == "edge" and k[1] == mut2 and k not in pedge and k not in outline}
    if fedge:
        worst = min((contrast(fg, bg), bg) for (_, fg, bg) in fedge)
        ok = worst[0] >= RULES["N"]
        print("CONTRAST %s field edges >= 3:1: text.muted2 (%d pixels, %d colours under it), at worst %.2f (on #%06X)" %
              ("pass" if ok else "FAIL", sum(fedge.values()), len(fedge), worst[0], worst[1]))
        bad += not ok
        outline = {**outline, **fedge}
    edge = {k: n for k, n in pairs.items() if k[0] == "edge" and k not in pedge and k not in outline}
    # 1.6a R4-2c: the taskbar's focus and Alt+Tab ring (an `accent` frame 2 dp
    # outside a tile) is a frame too: judged at >= 3:1 (N) as computed against
    # each colour recorded under it (the bar, a tile's rim, and the wallpaper
    # just above the bar where a magnified tile's ring rises over it).
    # 1.6a R4-3: the M panel's and the App grid's rings and the focused
    # search field's 2 dp edge are `accent` frames too, judged here.
    acc = defs.get("UI_ACCENT")
    ring = {k: n for k, n in edge.items() if k[1] == acc}
    if ring:
        worst = min((contrast(fg, bg), bg) for (_, fg, bg) in ring)
        ok = worst[0] >= RULES["N"]
        print("CONTRAST %s tile ring >= 3:1: accent (%d pixels, %d colours under it), at worst %.2f (on #%06X)" % (
            "pass" if ok else "FAIL", sum(ring.values()), len(ring), worst[0], worst[1]))
        bad += not ok
        edge = {k: n for k, n in edge.items() if k not in ring}
    bar, active = defs.get("UI_SURFACE_BAR"), defs.get("UI_SURFACE_ACTIVE")
    under = [("surface.bar at %.2f over #%06X" % (a / 256, g), mix(g, bar, a))
             for a in (246, 225, 205)
             for g in (c[0] << 16 | c[1] << 8 | c[2] for _, c in (MW.GLOW_STOPS_LIGHT if light else MW.GLOW_STOPS))]
    # 1.6a R4-2c (R-12): a taskbar tile's edge (white at TASK_EDGE_ALPHA
    # over the tile, ui_trace.h's tile marks) must reach 3:1 as its colour
    # against the taskbar it borders, each tile fill recorded (at rest or
    # pressed) against every bar above; its smooth rim (the fill's edge
    # mixed with the bar) is counted. Over the frosted copy at each glass
    # strength the unit suite test_ui_contrast checks the same edges.
    tedge = {k: n for k, n in pairs.items() if k[0] == "tile-edge"}
    if tedge:
        fills = {wdefs[k] for k in ("UI_TILE_FILES", "UI_TILE_CONSOLE", "UI_TILE_ABOUT", "UI_TILE_PIN") if k in wdefs}
        fills |= {mix(t, TASK_PRESS_RGB, TASK_PRESS_MIX) for t in fills}
        seen = sorted({bg for (_, _, bg) in tedge if bg in fills})
        worst = min([(contrast(mix(t, M_EDGE_RGB, TASK_EDGE_ALPHA), u), "#%06X against %s" % (t, name))
                     for t in seen for name, u in under] or [(0.0, "no tile fill")])
        ok = bool(seen) and worst[0] >= RULES["N"] and all(fg == M_EDGE_RGB for _, fg, _ in tedge)
        print("CONTRAST %s tile edges >= 3:1: %s at %d/256 over %d tile fills (%d pixels, %d over a rim), at worst "
              "%.2f (%s)" % ("pass" if ok else "FAIL", edge_name, TASK_EDGE_ALPHA, len(seen), sum(tedge.values()),
                             sum(n for (_, _, bg), n in tedge.items() if bg not in fills), worst[0], worst[1]))
        bad += not ok
    if logo_n or edge:
        under.append(("surface.active (the pressed cell)", active))
        # The backgrounds the scenes recorded under the edge count too (R1's
        # fresh-eyes review: a lighter fill under it must fail here).
        # A recorded one is named only when it is strictly worse.
        worst = min((contrast(mix(b, M_EDGE_RGB, M_EDGE_ALPHA), b), 0, name) for name, b in under)
        rec = [(contrast(mix(bg, M_EDGE_RGB, M_EDGE_ALPHA), bg), 1, "recorded #%06X" % bg) for (_, _, bg) in edge]
        worst = min([worst] + rec)
        worst = (worst[0], worst[2])
        # A pairs file with the taskbar scene must hold the edge (its
        # removal fails here); others (the About window's logo) need not.
        ok = (bool(edge) or "taskbar" not in scenes) and worst[0] >= 3.0 and \
            all(fg == M_EDGE_RGB for _, fg, _ in edge)
        print("CONTRAST %s logo exempt; button edge >= 3:1: the logo's %d pixels counted (exempt as a logo); "
              "the edge (%s at %d/256, %d pixels) at worst %.2f on %s" % (
                  "pass" if ok else "FAIL", logo_n, edge_name, M_EDGE_ALPHA, sum(edge.values()), worst[0], worst[1]))
        bad += not ok
    # 1.6a R3 (the owner's icon rule, every icon >= 3:1 everywhere): a cut
    # item's icon on the desktop, its colours mixed towards the background
    # (UI_TRACE_CUT), has no token: each pair must reach 3:1 as computed.
    cut = {k: n for k, n in pairs.items() if k[0] == "cut"}
    if cut:
        worst = min((contrast(fg, bg), fg, bg) for (_, fg, bg) in cut)
        ok = worst[0] >= RULES["N"]
        print("CONTRAST %s cut icons >= 3:1: %d pairs (%d pixels), at worst %.2f (%06X on %06X)" % (
            "pass" if ok else "FAIL", len(cut), sum(cut.values()), worst[0], worst[1], worst[2]))
        bad += not ok
    for (kind, fg, bg), n in sorted(pairs.items()):
        if kind in ("logo", "edge", "cut", "tile-edge"):
            continue
        table = tables.get("Text" if kind == "text" else "Icons", [])
        found = None
        for fname in (names.get(fg, []) + dark_names.get(fg, []) if bg in slate else names.get(fg, [])):
            for bname in names.get(bg, []):
                for row in table:
                    if row[0] == fname and bname in row[1] and not (light and found and found[2][4].startswith("pass")):
                        found = (fname, bname, row)
        desc = "%s %06X on %06X (%d pixels)" % (kind, fg, bg, n)
        if light and not found:
            # 1.6a S4b: the inner shapes of an icon on a slate tile are Dark's
            # pairs (only where every scene of the pair drew on a slate tile);
            # else a row of a token that shares this one's colour in Dark.
            on_slate = all(any(p[2] in slate and sc in s for p, s in in_scene.items()) for sc in in_scene[(kind, fg, bg)])
            tries = [(f, b) for f in dark_names.get(fg, []) for b in dark_names.get(bg, [])] if on_slate else []
            tries += [(f, b) for t in names.get(fg, []) for f in shared.get(t, []) for b in names.get(bg, [])]
            for f, b in tries:
                for row in table:
                    if row[0] == f and b in row[1] and row[4].startswith("pass") and not found:
                        found = (f, b, row)
        if not found and bg in plates and kind not in CARRIED:
            # 1.6a R3: on the selected plate (above): computed, rule T for
            # text, N for an icon or a mark; the foreground must be a token.
            rule = "T" if kind == "text" else "N"
            got = contrast(fg, bg)
            ok = fg in names and got >= RULES[rule]
            print("CONTRAST %s %s: %s on the selected plate (`accent` at %d/256 over %s; no token: computed, the "
                  "Design Guide's section 12), rule %s, ratio %.2f" % (
                      "pass" if ok else "FAIL", desc, "/".join(names.get(fg, ["no token"])), DESK_PLATE_A,
                      plates[bg][0], rule, got))
            bad += not ok
            continue
        if not found and kind == "state" and fg == acc and bg not in names:
            # 1.6a R4-2c: a magnified tile's ring rises above the bar, so its
            # mark (the middle of its top side) can lie on the wallpaper, no
            # token: computed against it, rule N.
            got = contrast(fg, bg)
            ok = got >= RULES["N"]
            print("CONTRAST %s %s: accent on the wallpaper above the bar (no token: computed), rule N, ratio %.2f" % (
                "pass" if ok else "FAIL", desc, got))
            bad += not ok
            continue
        if not found:
            print("CONTRAST FAIL %s: %s on %s is no row of the %s table" % (
                desc, "/".join(names.get(fg, ["no token"])), "/".join(names.get(bg, ["no token"])),
                "Text" if kind == "text" else "Icons"))
            bad += 1
            continue
        fname, bname, (_, bgs, ratios, rule, result, where) = found
        got = contrast(fg, bg)
        stated = ratios[bgs.index(bname)]
        if kind in CARRIED:
            carried.append((kind, fg, bg, desc, fname, bname, rule, got, stated, result, where))
            continue
        ok = (rule in RULES and result.startswith("pass") and (light or round(got, 2) == stated) and got >= RULES[rule])
        print("CONTRAST %s %s: %s on %s, rule %s, ratio %.2f (the table: %.2f, %s): %s" % (
            "pass" if ok else "FAIL", desc, fname, bname, rule, got, stated, result, where))
        bad += not ok
        if kind == "state":
            state_ok[(fg, bg)] = ok
    accent = defs.get("UI_ACCENT")
    for kind, fg, bg, desc, fname, bname, rule, got, stated, result, where in carried:
        ok = result.startswith("**fail alone**") and (light or round(got, 2) == stated)
        why = ""
        if kind == "carried-bar":
            missing = sorted(sc for sc in in_scene[(kind, fg, bg)]
                             if sc not in in_scene.get(("state", accent, fg), set()))
            ok = ok and "`accent` bar" in result and state_ok.get((accent, fg), False) and not missing
            why = "; its accent bar recorded and passing in every scene" if ok else \
                  "; no passing accent bar on it in: %s" % (" ".join(missing) or "(the bar's pair fails)")
        else:
            ok = ok and "pointer" in result
        print("CONTRAST carried %s %s: %s on %s, rule %s, ratio %.2f (the table: %.2f, %s)%s: %s" % (
            "pass" if ok else "FAIL", desc, fname, bname, rule, got, stated, result, why, where))
        bad += not ok
    if light:
        bad += light_rows(tables, names, dark_names)
    if not pairs:
        print("CONTRAST FAIL: no pair recorded")
        bad += 1
    print("CONTRAST result: %s" % ("PASS" if bad == 0 else "FAIL (%d)" % bad))
    return 0 if bad == 0 else 1


SCENES = {"fileicons": scene_fileicons, "files": scene_files, "files_grid": scene_files_grid,  # 1.5 stage 12
          **{n: (lambda scr, tok, s, n=n: scene_files_s13(scr, tok, s, n)) for n in FILES_S13_SCENES},  # 13
          **{n: (lambda scr, tok, s, n=n: scene_files_r3(scr, tok, s, n)) for n in FILES_R3_SCENES},   # 1.6a R3
          **{n: (lambda scr, tok, s, n=n: scene_files_s14(scr, tok, s, n)) for n in FILES_S14_SCENES},  # 14b
          "storageicons": scene_storageicons,                                                     # 14b
          **{n: (lambda scr, tok, s, n=n: scene_files_s14(scr, tok, s, n)) for n in FILES_S15C_SCENES},  # 15c
          **{n: (lambda scr, tok, s, n=n: scene_rmenus(scr, tok, s, n)) for n in RMENU_SCENES},          # 15c
          **{n: (lambda scr, tok, s, n=n: scene_desk(scr, tok, s, n)) for n in DESK_SCENES},       # 15b
          "prims": scene_prims, "icons": scene_icons, "widgets": scene_widgets, "background": scene_background,
          "textsampler": scene_textsampler,                                                       # 1.6a R2
          "taskbar": scene_taskbar, "windows": scene_windows, "windows_exposed": scene_windows,
          "windows_hover": lambda scr, tok, s: scene_windows(scr, tok, s, "hover"),
          "windows_pressed": lambda scr, tok, s: scene_windows(scr, tok, s, "pressed"),
          "console": lambda scr, tok, s: scene_console(scr, tok, s, "active"),
          "console_inactive": lambda scr, tok, s: scene_console(scr, tok, s, "inactive"),
          "console_about": lambda scr, tok, s: scene_console(scr, tok, s, "about"),
          "console_sel": lambda scr, tok, s: scene_console(scr, tok, s, "sel"),        # 1.5 stage 15d
          "textfield_sel": scene_textfield_sel, "viewer_sel": scene_viewer_sel,
          # 1.5 stage 8
          "chrome": lambda scr, tok, s: scene_chrome(scr, tok, s, "normal"),
          "chrome_hover": lambda scr, tok, s: scene_chrome(scr, tok, s, "hover"),
          "chrome_max": lambda scr, tok, s: scene_chrome(scr, tok, s, "max"),
          "taskbuttons": scene_taskbuttons,
          **{n: (lambda scr, tok, s, n=n: scene_taskpins(scr, tok, s, n)) for n in TASK_PIN_SCENES},   # 15f
          **{n: (lambda scr, tok, s, n=n: scene_taskglass(scr, tok, s, n)) for n in TASK_GLASS_SCENES},  # R4-2c
          # 1.5 stage 10
          "textfield": scene_textfield, "list": scene_list, "grid": scene_grid, "scrollbar": scene_scrollbar}
SCENES.update({name: (lambda scr, tok, s, n=name: scene_menus(scr, tok, s, n)) for name in MENU_SCENES})
SCENES.update({name: (lambda scr, tok, s, n=name: scene_submenu(scr, tok, s, n)) for name in SUBMENU_SCENES})   # D2
SCENES.update({name: (lambda scr, tok, s, n=name: scene_panel(scr, tok, s, n)) for name in PANEL_SCENES})  # 15e
SCENES.update({name: (lambda scr, tok, s, n=name: scene_appgrid(scr, tok, s, n)) for name in AGRID_SCENES})  # R4-3
SCENES.update({name: (lambda scr, tok, s, n=name: scene_settings(scr, tok, s, n)) for name in SETTINGS_SCENES})  # S4c


LIGHT_NONE = ("prims", "icons", "widgets", "textsampler", "fileicons", "storageicons", "list", "grid", "scrollbar",
              "taskbar")                # 1.6a S4b: desktopdump.c's own fixed Dark grounds


def scale_of(w, h):
    """The console's scale (fbcon_core.h): from the height, then smaller until 80 x 25 cells fit."""
    want = 4 if h < 900 else 5 if h < 1080 else 6 if h < 1440 else 8
    for s in (8, 6, 5, 4):
        if s <= want and 80 * (FONT_PX[s] // 2) <= w and 25 * FONT_PX[s] <= h:
            return s
    return None


# 1.4 stage 12 (docs/plans/1.4.md, C10): Disk mode's About Mode row and
# Restart line (ui_about.h, ui_dialog.h); "rw" or "ro", None for Live mode.
DISK_TEXTS = {
    "rw": (b"Disk (home is saved)", b"Files in /home are saved first."),
    "ro": (b"Disk (home read-only)", b"Disk is read-only; /home is unchanged."),
}
LIVE_TEXTS = (ABOUT_MODE, DIALOG_LINES[1])


def set_disk_mode(kind):
    """The About and Restart texts of Live mode (None) or Disk mode ("rw",
    "ro"), for every later rendering (tests/qmp_desktop.py --diskmode)."""
    global ABOUT_MODE, DIALOG_LINES
    mode, line = DISK_TEXTS[kind] if kind else LIVE_TEXTS
    ABOUT_MODE = mode
    DIALOG_LINES = (DIALOG_LINES[0], line)


def render(w, h, scene):
    # 1.6a S4b: <base>_light: <base> in the Light theme (not the scenes whose
    # grounds are fixed Dark colours, LIGHT_NONE).
    light = scene.endswith("_light") and scene[:-len("_light")] not in LIGHT_NONE
    if light != LIGHT:
        set_light(light)
    if light:
        scene = scene[:-len("_light")]
    tok = colours()
    s = scale_of(w, h)
    # 1.4 stage 12: <base>_disk and <base>_diskro: <base> in Disk mode.
    for suffix, kind in (("_diskro", "ro"), ("_disk", "rw")):
        if scene.endswith(suffix) and scene[:-len(suffix)] in SCENES:
            set_disk_mode(kind)
            scene = scene[:-len(suffix)]
            break
    if s is None or scene not in SCENES:
        raise ValueError("no scene %s on %dx%d" % (scene, w, h))
    scr = Screen(w, h, tok["bg.deep"])
    desc = SCENES[scene](scr, tok, s)
    return bytes(scr.pix), "scale %d %%, %s" % (s * 25, desc)


# ---- The capsule coverage table (tests/unit/test_coverage.c, 1.3 stage 3) ----

def coverage_capsules():
    """test_coverage.c's capsules (x1, y1, x2, y2, r, w, h), in its order:
    the same generator (its 64-bit LCG and seed), each argument drawn in
    the order the suite draws it."""
    st = [0x13C0FFEE2026]

    def rnd():
        st[0] = (st[0] * 6364136223846793005 + 1442695040888963407) & (2 ** 64 - 1)
        return st[0] >> 17

    def between(lo, hi):
        return lo + rnd() % (hi - lo + 1)

    def radius(k):
        s = SCALES[k % 4]
        p = ((16, 24, 32, 48)[(k // 4) % 4] * s + 2) // 4
        kind = (k // 16) % 4
        if kind == 0:
            return K.fx(8 * p, 192)                     # an icon's stroke
        if kind == 1:
            return MW.RX * K.fx(22 * p, 24 * 210)       # the M icon's
        if kind == 2:
            return K.fx(25 * s, 40)                     # the wordmark's
        return between(1, 6 * 256)                      # anything up to 6 px

    caps = []
    for i in range(400):                                # general
        x1 = between(-2000, 30000)
        y1 = between(-2000, 30000)
        r = radius(i)
        dy = between(-10000, 10000)
        dx = between(-10000, 10000)
        caps.append((x1, y1, x1 + dx, y1 + dy, r, 120, 120))
    for i in range(200):                                # dots
        x = between(-1000, 30000)
        y = between(-1000, 30000)
        caps.append((x, y, x, y, radius(i), 120, 120))
    for i in range(300):                                # short
        x = between(0, 25000)
        y = between(0, 25000)
        r = radius(i)
        dy = between(-255, 255)
        dx = between(-255, 255)
        caps.append((x, y, x + dx, y + dy, r, 120, 120))
    for i in range(24):                                 # long
        x = between(0, 2000)
        y = between(0, 2000)
        ln = between(300 * 256, 1500 * 256)
        off = between(-3 * 256, 3 * 256)
        r = radius(i)
        if i % 3 == 0:
            caps.append((x, y, x + ln, y + off, r, 2048, 2048))
        elif i % 3 == 1:
            caps.append((x, y, x + off, y + ln, r, 2048, 2048))
        else:
            caps.append((x, y, x + ln // 3, y + ln // 4, r, 2048, 2048))
    for i in range(300):                                # near the axes
        x = between(0, 25000)
        y = between(0, 25000)
        ln = between(256, 60 * 256)
        off = between(-3, 3)
        r = radius(i)
        if i % 2:
            caps.append((x, y, x + off, y + (ln if i % 4 == 1 else -ln), r, 160, 160))
        else:
            caps.append((x, y, x + (ln if i % 4 == 0 else -ln), y + off, r, 160, 160))
    for i in range(300):                                # clipped
        x1 = between(-4000, 20000)
        y1 = between(-4000, 16000)
        h = between(1, 48)
        w = between(1, 64)
        r = radius(i)
        dy = between(-6000, 6000)
        dx = between(-6000, 6000)
        caps.append((x1, y1, x1 + dx, y1 + dy, r, w, h))
    return caps


def coverage_of(cap):
    """(ok, (bx0, by0, bx1, by1), samples) of one capsule: its pixel box
    (make-wallpaper.py's capsule() box, clipped to the w x h surface), and
    if the box is not empty the coverage of every pixel of the box and a
    2-pixel margin, row by row. The margin may lie off the surface, where
    make-wallpaper.py's capsule() computes nothing, so it is run on the
    capsule and the surface moved SHIFT whole pixels right and down: the
    same distances, so the same coverage, at every pixel that is asked."""
    x1, y1, x2, y2, r, w, h = cap
    one = K.one
    bx0, bx1 = max(0, (min(x1, x2) - r - 2 * one) >> K.fb), min(w - 1, (max(x1, x2) + r + 2 * one) >> K.fb)
    by0, by1 = max(0, (min(y1, y2) - r - 2 * one) >> K.fb), min(h - 1, (max(y1, y2) + r + 2 * one) >> K.fb)
    ok = bx0 <= bx1 and by0 <= by1
    if not ok:
        return ok, (bx0, by0, bx1, by1), []
    shift, d = 4, 4 << K.fb
    cov = {}
    MW.capsule(K, cov, x1 + d, y1 + d, x2 + d, y2 + d, r, bx1 + 3 + shift, by1 + 3 + shift)
    samples = [cov.get((x + shift, y + shift), 0)
               for y in range(by0 - 2, by1 + 3) for x in range(bx0 - 2, bx1 + 3)]
    return ok, (bx0, by0, bx1, by1), samples


def coverage_table(path):
    caps = coverage_capsules()
    rows, samples = [], []
    for cap in caps:
        ok, b, s = coverage_of(cap)
        rows.append("    { %d, %d, %d, %d, %d, %d, %d, %d, %d, %d, %d, %d }," % (cap + (int(ok),) + b))
        samples += s
    lines = ["/* Generated by tests/desktop_ref.py --coverage-table (1.3 stage 3): never",
             " * edited, never committed. test_coverage.c's capsules, each one's pixel box",
             " * and the coverage of every pixel of the box and a 2-pixel margin around",
             " * it (row by row, in the capsules' order), from scripts/make-wallpaper.py's",
             " * capsule rule. */",
             "#ifndef MADIRE_GEN_COVERAGE_REF_H", "#define MADIRE_GEN_COVERAGE_REF_H",
             "#define COV_REF_CAPSULES %d" % len(caps), "#define COV_REF_SAMPLES %d" % len(samples),
             "struct cov_ref {",
             "    int64_t x1, y1, x2, y2, r;",
             "    uint32_t w, h;",
             "    int32_t ok;",
             "    int64_t bx0, by0, bx1, by1;",
             "};",
             "static const struct cov_ref cov_ref_caps[COV_REF_CAPSULES] = {"] + rows + ["};",
             "static const uint16_t cov_ref_samples[COV_REF_SAMPLES] = {"]
    for i in range(0, len(samples), 24):
        lines.append("    " + ",".join(str(v) for v in samples[i:i + 24]) + ",")
    lines += ["};", "#endif"]
    with open(path, "w", encoding="ascii", newline="\n") as f:
        f.write("\n".join(lines) + "\n")
    print("REF coverage table: %d capsules, %d samples" % (len(caps), len(samples)))
    return 0


# ---- 1.6a R3: the spacing and radius tokens (kernel/display/ui_metrics.h) ----

METRICS_NAMED = {"UI_WINDOW_TITLE_H": "a %d dp title bar", "UI_WINDOW_BUTTON_W": "%d\u00d732 dp targets",
                 "UI_WINDOW_BUTTON_ICON": "with %d dp stroke icons", "UI_HEADER_H": "the %d dp integrated header"}


def metrics_check(root=ROOT):
    """ui_metrics.h against the Design Guide's section 4: the UI_SPACE_n
    defines are exactly its "Spacing tokens" list (each n its value); the
    UI_RADIUS_* defines are exactly its "Radius tokens" list (each entry's
    value, and the define's comment equal to the entry's words); each
    named size is the number in the sentence that names it. A define none
    of these accounts for fails."""
    src = open(os.path.join(root, "kernel/display/ui_metrics.h"), encoding="ascii").read()
    defs = re.findall(r"^#define\s+(UI_\w+)\s+(\d+)\s*(?:/\*\s*(.*?)\s*\*/)?\s*$", src, re.M)
    guide = open(os.path.join(root, "docs/design/design-guide.md"), encoding="utf-8").read()
    sec = re.search(r"^## 4\. .*?(?=^## 5\. )", guide, re.M | re.S)
    sec = sec.group(0) if sec else ""
    bad, seen = 0, set()
    sp = re.search(r"\*\*Spacing tokens:\*\* ([0-9, ]+) dp\.", sec)
    want = [int(v) for v in sp.group(1).split(",")] if sp else []
    got = sorted(int(v) for n, v, _ in defs if n.startswith("UI_SPACE_") and n == "UI_SPACE_%s" % v)
    names = [n for n, _, _ in defs if n.startswith("UI_SPACE_")]
    ok = bool(want) and got == sorted(want) and len(names) == len(want)
    print("METRICS %s spacing: the guide %s, ui_metrics.h %s" % ("pass" if ok else "FAIL", want, got))
    bad += not ok
    seen.update(names)
    corners = re.search(r"Radius tokens:\n((?:  - .*\n)+)", sec)
    entries = re.findall(r"^  - (\d+) dp: (.*?);?$", corners.group(1), re.M) if corners else []
    radii = [(n, int(v), (c or "")) for n, v, c in defs if n.startswith("UI_RADIUS_")]
    ok = bool(entries) and len(radii) == len(entries) and \
        all(v == int(ev) and c == ew for (n, v, c), (ev, ew) in zip(radii, entries))
    print("METRICS %s radius: %d entries in the guide, %d defines%s" % (
        "pass" if ok else "FAIL", len(entries), len(radii),
        "" if ok else ": " + "; ".join("%s %d '%s' / %s '%s'" % (n, v, c, ev, ew) for (n, v, c), (ev, ew) in
                                       zip(radii + [("-", 0, "")] * len(entries), entries + [("-", "")] * len(radii)))))
    bad += not ok
    seen.update(n for n, _, _ in radii)
    for n, v, _ in defs:
        if n in METRICS_NAMED:
            phrase = METRICS_NAMED[n] % int(v)
            ok = phrase in sec
            print("METRICS %s named: %s %s, the guide says '%s'" % ("pass" if ok else "FAIL", n, v, phrase))
            bad += not ok
            seen.add(n)
    missing = sorted(set(METRICS_NAMED) - seen)
    rest = [n for n, _, _ in defs if n not in seen]
    if missing or rest:
        print("METRICS FAIL: not in ui_metrics.h %s; not accounted for %s" % (missing, rest))
        bad += 1
    print("METRICS result: %s (%d defines)" % ("PASS" if bad == 0 else "FAIL (%d)" % bad, len(defs)))
    return 0 if bad == 0 else 1


def labels_check(modes):
    """1.6a R3 (the report's section 2.5): the desktop's labels on the
    rendered wallpaper, in each mode (w, h): in every cell of the icon
    column (as many as fit), every background pixel of the label band (from
    the label's top to the cell's bottom, the cell's width) against `text`
    (rule T), and under the selected plate (`accent` at DESK_PLATE_A) too;
    the plate's edge (`accent.2` at DESK_EDGE_A over the plate) against the
    wallpaper just outside it (rule N), every pixel of the cell's outline.
    R3-2 (the owner's decision): the focus ring (`text`, 2 dp on the cell
    shrunk by 2 dp) on the plate and on the bare wallpaper (rule N), every
    pixel of its band."""
    tok, bad = colours(), 0
    text, acc, acc2 = tok["text"], tok["accent"], tok["accent.2"]
    for w, h in modes:
        s = scale_of(w, h)
        desktop_base(w, h)
        wall = _backgrounds[(w, h)]
        d = desk_layout(w, h, s, DESK_ICONS_MAX)
        tw, pw, ew, n = (99.0, 0), (99.0, 0), (99.0, 0), 0
        g, under = px(2, s), set()
        for i in range(d["n"]):
            c = desk_cell(d, i)
            for y in range(c[1] + g, min(c[1] + c[3] - g, h)):
                for x in range(c[0] + g, min(c[0] + c[2] - g, w)):
                    if c[0] + 2 * g <= x < c[0] + c[2] - 2 * g and c[1] + 2 * g <= y < c[1] + c[3] - 2 * g:
                        continue
                    o = (y * w + x) * 3
                    under.add(wall[o] << 16 | wall[o + 1] << 8 | wall[o + 2])
            for y in range(c[1] + px(DESK_SIZES[0][4], s), min(c[1] + c[3], h)):
                for x in range(c[0], min(c[0] + c[2], w)):
                    o = (y * w + x) * 3
                    p = wall[o] << 16 | wall[o + 1] << 8 | wall[o + 2]
                    tw = min(tw, (contrast(text, p), p))
                    pw = min(pw, (contrast(text, mix(p, acc, DESK_PLATE_A)), p))
                    n += 1
            for y in range(c[1], min(c[1] + c[3], h)):
                for x in range(c[0], min(c[0] + c[2], w)):
                    if c[0] < x < c[0] + c[2] - 1 and c[1] < y < c[1] + c[3] - 1:
                        continue
                    o = (y * w + x) * 3
                    p = wall[o] << 16 | wall[o + 1] << 8 | wall[o + 2]
                    ew = min(ew, (contrast(mix(mix(p, acc, DESK_PLATE_A), acc2, DESK_EDGE_A), p), p))
        rw = min([(min(contrast(text, mix(p, acc, DESK_PLATE_A)), contrast(text, p)), p) for p in under] or
                 [(0.0, 0)])
        ok = tw[0] >= RULES["T"] and pw[0] >= RULES["T"] and ew[0] >= RULES["N"] and rw[0] >= RULES["N"] and n > 0
        print("LABELS %s %dx%d: %d cells, %d label pixels: text on the wallpaper at worst %.2f (#%06X), on the "
              "selected plate %.2f (#%06X); the plate's edge %.2f (#%06X); the focus ring (%d colours under it, "
              "plate or bare) %.2f (#%06X)" % (
                  "pass" if ok else "FAIL", w, h, d["n"], n, tw[0], tw[1], pw[0], pw[1], ew[0], ew[1], len(under),
                  rw[0], rw[1]))
        bad += not ok
    print("LABELS result: %s" % ("PASS" if bad == 0 else "FAIL (%d)" % bad))
    return 0 if bad == 0 else 1


def places_check(modes):
    """1.6a D2 (Align icons to grid off: an icon may lie anywhere above the
    taskbar, at any size): labels_check's four pairs, each against every
    colour of the rendered wallpaper's work area, not only the grid's
    cells."""
    tok, bad = colours(), 0
    text, acc, acc2 = tok["text"], tok["accent"], tok["accent.2"]
    for w, h in modes:
        desktop_base(w, h)
        area = _backgrounds[(w, h)][:work_h(h, scale_of(w, h)) * w * 3]
        cols = set(zip(area[0::3], area[1::3], area[2::3]))
        worst = [(99.0, 0)] * 4
        for r, g, b in cols:
            p = r << 16 | g << 8 | b
            plate = mix(p, acc, DESK_PLATE_A)
            on_p, on_plate = contrast(text, p), contrast(text, plate)
            for k, v in enumerate((on_p, on_plate, contrast(mix(plate, acc2, DESK_EDGE_A), p), min(on_p, on_plate))):
                worst[k] = min(worst[k], (v, p))
        ok = len(cols) > 1 and all(worst[k][0] >= RULES["TTNN"[k]] for k in range(4))
        print("PLACES %s %dx%d: %d colours: a name %.2f (#%06X), on the selected plate %.2f (#%06X); the plate's edge "
              "%.2f (#%06X); the focus ring %.2f (#%06X)" % (("pass" if ok else "FAIL", w, h, len(cols)) + worst[0] +
                                                              worst[1] + worst[2] + worst[3]))
        bad += not ok
    print("PLACES result: %s" % ("PASS" if bad == 0 else "FAIL (%d)" % bad))
    return 0 if bad == 0 else 1


def band_check(modes):
    """1.6a S4c (R-25): the desktop's box-selection band (DESK_BAND, as
    desk_draw draws it) in both themes against every colour of the rendered
    wallpaper above the taskbar: at least 3:1 (rule N)."""
    bad = 0
    for light in (False, True):
        set_light(light)
        c = colours()[DESK_BAND]
        for w, h in modes:
            desktop_base(w, h)
            area = _backgrounds[(w, h)][:work_h(h, scale_of(w, h)) * w * 3]
            cols = set(zip(area[0::3], area[1::3], area[2::3]))
            worst = min((contrast(c, r << 16 | g << 8 | b), r << 16 | g << 8 | b) for r, g, b in cols)
            ok = len(cols) > 1 and worst[0] >= RULES["N"]
            print("BAND %s %s %dx%d: %d colours: `%s` #%06X at worst %.2f (#%06X)" % (
                "pass" if ok else "FAIL", "Light" if light else "Dark", w, h, len(cols), DESK_BAND, c, worst[0],
                worst[1]))
            bad += not ok
    set_light(False)
    print("BAND result: %s" % ("PASS" if bad == 0 else "FAIL (%d)" % bad))
    return 0 if bad == 0 else 1


def settings_check(dark_pairs, light_pairs):
    """1.6a S4c (R-24, R-25): the accents, the backgrounds and Madire
    Settings' own pairs, computed.
      - Section 19's accents against ui_theme.c (Blue: each theme's own
        tokens) and its backgrounds against wallpaper_core.c.
      - Every passing pair of section 12 with each accent in each theme.
      - Text, controls and the ring over glass at the three strengths, the
        App grid's text and the desktop icons' names, plates, edges, ring
        and the band, on each background with each accent.
      - Every colour pair desktopdump drew in the settings_* scenes (one
        file a theme), each in its scene's accent; the marks that carry a
        state or a limit at >= 3:1, the other lines decorative, counted."""
    bad = 0

    def fail(t):
        nonlocal bad
        bad += 1
        if bad <= 40:
            print("SETTINGS FAIL: " + t)

    acc, back = accent_tables()
    if set(acc) != {(n, lt) for n in ACCENT_NAMES for lt in (False, True)} or tuple(back) != BACKGROUND_NAMES[1:]:
        fail("section 19 lists the accents %s and the backgrounds %s" % (sorted(acc), list(back)))
    src = open(os.path.join(ROOT, "kernel/display/ui_theme.c"), encoding="ascii").read()
    sets = [[int(v, 16) for v in re.findall(r"0x(\w{6})", m)] for m in
            re.findall(r"\{ ((?:0x[0-9A-F]{6}, ){6}0x[0-9A-F]{6}) \}", src)]
    guide = [list(acc[(n, lt)].values()) for lt in (False, True) for n in ACCENT_NAMES[1:]]
    if sets != guide:
        fail("the accents: section 19 and ui_theme.c differ")
    for lt in (False, True):
        t = theme_colours(lt, 0)
        for k, v in acc[("Blue", lt)].items():
            if t.get(k) != v:
                fail("Blue %s: %s is not the theme's own" % ("Light" if lt else "Dark", k))
    wsrc = open(os.path.join(ROOT, "kernel/display/wallpaper_core.c"), encoding="ascii").read()
    solids = [[int(v, 16) for v in re.findall(r"0x(\w{6})u", m)] for m in
              re.findall(r"\{ ((?:0x[0-9A-F]{6}u, ){7}0x[0-9A-F]{6}u) \}", wsrc)]
    if solids != [[v[i] for v in back.values()] for i in (0, 1)]:
        fail("the backgrounds: section 19 and wallpaper_core.c differ")
    print("SETTINGS section 19: %d accent sets, %d backgrounds" % (len(acc), len(back)))

    n, low = 0, {"T": (99.0, ""), "N": (99.0, "")}

    def need(rule, fg, bg, what):
        nonlocal n
        n += 1
        got = contrast(fg, bg)
        k = "N" if rule == "N" else "T"
        if rule != "L":
            low[k] = min(low[k], (got, what))
        if got < RULES[rule]:
            fail("%s: #%06X on #%06X is %.2f, rule %s" % (what, fg, bg, got, rule))

    def report(name):
        nonlocal n, low
        print("SETTINGS %s: %d pairs; lowest text %.2f (%s), lowest control %.2f (%s)" % (
            name, n, low["T"][0], low["T"][1], low["N"][0], low["N"][1]))
        n, low = 0, {"T": (99.0, ""), "N": (99.0, "")}

    tables = contrast_tables()
    amounts = light_tables()[1]
    for lt in (False, True):
        for a, name in enumerate(ACCENT_NAMES):
            t = theme_colours(lt, a)
            who = "%s %s" % ("Light" if lt else "Dark", name)
            for rows in tables.values():
                for fg, bgs, _, rule, result, where in rows:
                    if rule in RULES and result.startswith("pass") and not where.startswith("("):
                        for bg in bgs:
                            if fg in t and bg in t:
                                need(rule, t[fg], t[bg], "%s %s on %s" % (who, fg, bg))
            # Settings' own fills (desktopdump records no pair for a fill).
            for rule, fg, bg in (("N", "accent", "surface"), ("N", "accent", "surface.active"), ("N", "switch.off", "surface"),
                                 ("T", "text.on.accent", "accent"), ("N", "text.muted", "surface.window")):
                need(rule, t[fg], t[bg], "%s %s on %s" % (who, fg, bg))
            need("N", 0xFFFFFF, t["switch.off"], who + " the knob while off")
            for b in range(8):
                need("N", theme_colours(lt, b)["accent"], t["surface"], "%s swatch on surface" % who)
    report("section 12 with every accent")

    def frosted(v):                     # a flat ground's frosted copy: its saturation at 140 % (Frost)
        c = rgb3(v)
        lum = 213 * c[0] + 715 * c[1] + 72 * c[2]
        r, g, b = (min(255, max(0, (1000 * x * 1400 - 400 * lum + 500000) // 1000000)) for x in c)
        return r << 16 | g << 8 | b

    for lt in (False, True):
        plate_a = amounts["plate"][1 if lt else 0]
        for b, ground in ((k, v[1 if lt else 0]) for k, v in back.items()):
            f = frosted(ground)
            for a, name in enumerate(ACCENT_NAMES):
                t = theme_colours(lt, a)
                who = "%s %s on %s" % ("Light" if lt else "Dark", name, b)
                for strength in GLASS.values():
                    for rule, fg, bg in [("T", x, y) for y in ("surface.window", "surface.side")
                                         for x in ("text", "text.muted", "text.muted2")] + [
                            ("T", "danger.text", "surface.window"), ("T", "text", "surface.bar"), ("T", "text.muted", "surface.bar"),
                            ("N", "accent", "surface.window"), ("N", "accent", "surface.side"), ("N", "accent", "surface.bar"),
                            ("N", "accent.2", "surface.bar"), ("N", "icon.tint.folder", "surface.window"),
                            ("N", "icon.tint.home", "surface.window"), ("N", "icon.tint.trash", "surface.window"),
                            ("N", "warning", "surface.side")]:
                        need(rule, t[fg], mix(f, t[bg], strength), "%s, glass %d, %s on %s" % (who, strength, fg, bg))
                grid = mix(f, t["bg.deep"], AGRID_DIM)
                need("T", t["text"], grid, who + ", the App grid's names")
                need("N", t["accent"], grid, who + ", the App grid's ring")
                plate = mix(ground, t["accent"], plate_a)
                need("T", t["text"], ground, who + ", an icon's name")
                need("T", t["text"], plate, who + ", a selected icon's name")
                need("N", mix(plate, t["accent.2"], DESK_EDGE_A), ground, who + ", a selected icon's edge")
                need("N", t["accent.2"], ground, who + ", the band")
    report("the backgrounds")

    scenes, judged, marks, lines, greyed = set(), set(), 0, 0, 0
    for lt, path in ((False, dark_pairs), (True, light_pairs)):
        for line in open(path, encoding="ascii"):
            w = line.split()
            if w[:2] == ["PAIRS", "LOST"] or len(w) != 6 or w[5] not in SETTINGS_SCENES:
                fail("a pairs file's line: %s" % line.strip())
                continue
            kind, fg, bg, sc = w[1], int(w[2], 16), int(w[3], 16), w[5]
            t = theme_colours(lt, SETTINGS_SCENES[sc].get("accent", 0))
            who = "%s %s %s" % ("Light" if lt else "Dark", sc, kind)
            scenes.add((lt, sc))
            if kind == "logo":
                continue
            if kind == "text" and fg == t["disabled"]:
                greyed += 1             # a greyed control: exempt (WCAG 2.x, inactive)
            elif kind in ("text", "icon"):
                need("T" if kind == "text" else "N", fg, bg, who)
            elif kind == "edge" and fg in (t["accent"], t["text"]):
                # Judged on every flat colour under it; where it meets another
                # mark of its own colour, or a shape's smooth rim, counted.
                marks += 1
                if bg != fg and bg in t.values():
                    judged.add((lt, sc))
                    need("N", fg, bg, who + " mark")
            elif kind == "edge" and fg in (t["border"], t["text.muted"]) + tuple(
                    theme_colours(x, 0)[k] for x in (False, True) for k in ("border.window", "surface.bar.edge")):
                lines += 1
            else:
                fail("%s: #%06X on #%06X is no pair Settings draws" % (who, fg, bg))
    want = {(lt, sc) for lt in (False, True) for sc, v in SETTINGS_SCENES.items()
            if v.get("ring") or v.get("page") in (1, 2)}        # a scene with a ring or a chosen mark
    if len(scenes) != 2 * len(SETTINGS_SCENES) or judged != want or not lines or not greyed:
        fail("%d scenes, marks judged in %d of %d, %d lines, %d greyed" % (len(scenes), len(judged), len(want), lines, greyed))
    print("SETTINGS scenes: %d; marks %d, decorative lines %d, greyed texts %d" % (len(scenes), marks, lines, greyed))
    report("the scenes")
    print("SETTINGS result: %s" % ("PASS" if bad == 0 else "FAIL (%d)" % bad))
    return 0 if bad == 0 else 1


def main():
    if sys.argv[1:2] == ["--settings"] and len(sys.argv) == 4:                         # 1.6a S4c
        return settings_check(sys.argv[2], sys.argv[3])
    if sys.argv[1:] == ["--tokens"]:
        return tokens_check()
    if sys.argv[1:] == ["--metrics"]:                   # 1.6a R3
        return metrics_check()
    if len(sys.argv) >= 4 and sys.argv[1] == "--labels" and len(sys.argv) % 2 == 0:    # 1.6a R3
        return labels_check([(int(sys.argv[i]), int(sys.argv[i + 1])) for i in range(2, len(sys.argv), 2)])
    if len(sys.argv) >= 4 and sys.argv[1] == "--places" and len(sys.argv) % 2 == 0:    # 1.6a D2
        return places_check([(int(sys.argv[i]), int(sys.argv[i + 1])) for i in range(2, len(sys.argv), 2)])
    if len(sys.argv) >= 4 and sys.argv[1] == "--band" and len(sys.argv) % 2 == 0:      # 1.6a S4c
        return band_check([(int(sys.argv[i]), int(sys.argv[i + 1])) for i in range(2, len(sys.argv), 2)])
    if len(sys.argv) == 3 and sys.argv[1] == "--coverage-table":
        return coverage_table(sys.argv[2])
    if len(sys.argv) == 3 and sys.argv[1] == "--contrast":
        return contrast_check(sys.argv[2])
    if len(sys.argv) == 3 and sys.argv[1] == "--contrast-light":                       # 1.6a S4b
        return contrast_check(sys.argv[2], light=True)
    if sys.argv[1:] == ["--light"]:
        return light_check()
    if len(sys.argv) >= 6 and sys.argv[3] == "--many":  # 1.6a R4-3: W H --many DIR SCENE...: DIR/py-SCENE.ppm each
        w, h = int(sys.argv[1]), int(sys.argv[2])
        use_uifont(os.environ.get("DESKTOP_FONT") or None, scale_of(w, h))
        for scene in sys.argv[5:]:
            pix, desc = render(w, h, scene)
            with open(os.path.join(sys.argv[4], "py-%s.ppm" % scene), "wb") as f:
                f.write(b"P6\n%d %d\n255\n" % (w, h) + pix)
            print("REF %s %dx%d: %s" % (scene, w, h, desc))
        return 0
    if len(sys.argv) != 5:
        print(__doc__)
        return 1
    w, h, scene, out = int(sys.argv[1]), int(sys.argv[2]), sys.argv[3], sys.argv[4]
    use_uifont(os.environ.get("DESKTOP_FONT") or None, scale_of(w, h))      # 1.6a R2, as desktopdump
    pix, desc = render(w, h, scene)
    with open(out, "wb") as f:
        f.write(b"P6\n%d %d\n255\n" % (w, h) + pix)
    print("REF %s %dx%d: %s" % (scene, w, h, desc))
    return 0


if __name__ == "__main__":
    sys.exit(main())
