#!/usr/bin/env python3
"""1.6a S5-2 (docs/plans/1.6.md, R-28): the VirtualBox groups' step lists
replayed in QEMU, before the owner runs them (docs/testing.md).

    vbox_replay.py ISO OUTDIR desktop
    vbox_replay.py ISO OUTDIR storage DISK_IMAGE

A pre-check in WSL, never evidence and never an Actions check: it finds a
step list, a reference or a wait that is wrong before an acceptance run
on the owner's work laptop is spent on it.

It plays what scripts/vbox-acceptance.ps1 plays: the same plans
(tests/screen_ref.py desktop-plan; scripts/vbox-storage.py plan, boots 1
and 2), the same commands at SESSION (read out of vbox-acceptance.ps1's
$session1 and $session2), boot 3's poweroff -y, and the same references
with the same masks (desktop-render, vbox-storage.py render), the interface
font taken out of ISO. DISK_IMAGE: a copy of the marked image
(scripts/kali-disk.sh image); it is written to.

Not the same as VirtualBox: QEMU's mouse, keyboard, RTC (UTC), disk name
and 512 MB of memory.

Each screen: "REPLAY shot <name>: <n> pixels differ outside the clock's
box", and OUTDIR/<name>.png (with a difference also <name>-reference.png).
Each wait not met in 30 s is named. The serial logs are
OUTDIR/<group>.serial.log and storage-boot3.serial.log. The last line,
"REPLAY_RESULT <group> ...", ends with OK or BAD; exit status 0 for OK.
"""
import os
import re
import subprocess
import sys
import time

HERE = os.path.dirname(os.path.abspath(__file__))
sys.path.insert(0, HERE)
sys.dont_write_bytecode = True
from qmp_keys import text_to_actions  # noqa: E402
from qmp_menu import Qmp, save_png  # noqa: E402

W, H = 1024, 768
SCREEN_REF = os.path.join(HERE, "screen_ref.py")
STORAGE = os.path.join(HERE, "..", "scripts", "vbox-storage.py")
ACCEPTANCE = os.path.join(HERE, "..", "scripts", "vbox-acceptance.ps1")
SHOWN = "Desktop: shown on "
# The plans' scancodes (tests/screen_ref.py, SCANCODES and CHORD_CODES) as
# QEMU's key names: set 1, a break code is the make code + 0x80.
QCODES = {"01": "esc", "0e": "backspace", "10": "q", "12": "e", "14": "t", "15": "y", "17": "i", "1c": "ret",
          "1d": "ctrl", "1e": "a", "2c": "z", "38": "alt", "39": "spc", "3c": "f2", "e0 5b": "meta_l",
          "e0 4f": "end", "e0 53": "delete"}


def tool(*args):
    """A tool's lines, run as vbox-acceptance.ps1 runs it (python -I)."""
    r = subprocess.run([sys.executable, "-I", "-B"] + list(args), stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
    lines = r.stdout.decode("latin-1").splitlines()
    if r.returncode or any("ERROR:" in ln for ln in lines):
        raise RuntimeError("%s: %s" % (" ".join(os.path.basename(a) for a in args[:2]), " ".join(lines[-2:])))
    return lines


def session_commands(boot):
    """The commands vbox-acceptance.ps1 types at boot's SESSION line, in
    order: every Cmd and CmdWait of its $session1 or $session2 block."""
    with open(ACCEPTANCE, encoding="utf-8") as f:
        text = f.read()
    body = text.split("    $session%d = {\n" % boot, 1)[1].split("\n    }\n", 1)[0]
    names = dict(re.findall(r'^    \$(TRASHF|TRASHI) = "([^"]+)"$', text, re.M))

    def fill(s):
        return re.sub(r"\$(TRASHF|TRASHI)", lambda m: names[m.group(1)], s)
    out, body = [], re.sub(r",\n +", ", ", body)
    for line in body.split("\n"):
        loop = re.match(r'^ +foreach \(\$\w in @\((.*)\)\) \{ Cmd(?:Wait)? (?:\("([^"]*)" \+ \$\w\)|"([^"]*)\$\w") ?', line)
        one = re.match(r'^ +Cmd(?:Wait)? "([^"]*)"', line)
        if loop:
            out += [fill((loop.group(2) or loop.group(3)) + v) for v in re.findall(r'"([^"]*)"', loop.group(1))]
        elif one:
            out.append(fill(one.group(1)))
        elif re.search(r"\bCmd(Wait)? ", line):
            raise RuntimeError("a command of $session%d not understood: %s" % (boot, line.strip()))
    if len(out) < 10:
        raise RuntimeError("$session%d has %d commands" % (boot, len(out)))
    return out


class Machine:
    """One power-on of the ISO in QEMU."""

    def __init__(self, iso, log, disk):
        self.log, self.sock = log, "/tmp/vbox-replay-%d.sock" % os.getpid()
        for p in (log, self.sock):
            if os.path.exists(p):
                os.remove(p)
        cmd = ["qemu-system-x86_64", "-S", "-display", "none", "-serial", "file:" + log, "-m", "512M",
               "-qmp", "unix:%s,server=on,wait=off" % self.sock, "-cdrom", iso, "-boot", "d"]
        if disk:
            cmd += ["-device", "ich9-ahci,id=ahci1", "-drive", "if=none,id=disk1,format=raw,file=" + disk,
                    "-device", "ide-hd,drive=disk1,bus=ahci1.0"]
        self.proc = subprocess.Popen(cmd)
        self.qmp = Qmp(self.sock)
        self.qmp.command("cont")
        self.held, self.moused, self.at, self.missed = 0, False, 0, []

    def close(self):
        if self.proc.poll() is None:
            self.proc.kill()
            self.proc.wait()
        if os.path.exists(self.sock):
            os.remove(self.sock)

    def lines(self):
        try:
            with open(self.log, encoding="latin-1") as f:
                return f.read().split("\n")[:-1]
        except OSError:
            return []

    def wait(self, start, seconds, count=1, frm=0):
        """The index of the count-th line starting with start, from line
        frm on, or -1."""
        end = time.time() + seconds
        while time.time() < end:
            hits = [i for i, ln in enumerate(self.lines()) if i >= frm and ln.startswith(start)]
            if len(hits) >= count:
                return hits[count - 1]
            time.sleep(0.3)
        return -1

    def until(self, text):
        """vbox-acceptance.ps1's UNTIL: after the line the last one found."""
        i = self.wait(text, 30, frm=self.at)
        if i < 0:
            self.missed.append(text)
            print("REPLAY wait NOT met in 30 s: %s" % text, flush=True)
        else:
            self.at = i + 1
        time.sleep(0.5)

    def press(self, qcodes):
        self.qmp.command("send-key", keys=[{"type": "qcode", "data": k} for k in qcodes], **{"hold-time": 40})
        time.sleep(0.25)

    def settle(self):
        """The pause between a mouse step and a key (finding B4)."""
        if self.moused:
            time.sleep(0.3)
        self.moused = False

    def keys(self, codes):
        self.settle()
        down, parts, i = [], codes.split(" "), 0
        while i < len(parts):
            pre = parts[i] == "e0"
            code = int(parts[i + pre], 16)
            if not code & 0x80:
                down.append(QCODES[("e0 " if pre else "") + "%02x" % code])
            i += 1 + pre
        self.press(down)
        time.sleep(0.4)

    def text(self, s):
        self.settle()
        for _, value in text_to_actions(s):
            self.press(value)

    def mouse(self, dx, dy, buttons):
        ev = [{"type": "rel", "data": {"axis": a, "value": v}} for a, v in (("x", dx), ("y", dy)) if v]
        ev += [{"type": "btn", "data": {"down": bool(buttons & bit), "button": name}}
               for bit, name in ((1, "left"), (2, "right")) if (buttons ^ self.held) & bit]
        self.held, self.moused = buttons, True
        if ev:
            self.qmp.command("input-send-event", events=ev)
        time.sleep(0.06)

    def shot(self):
        time.sleep(1)
        return self.qmp.screendump(self.log + ".ppm")

    def ended(self, seconds):
        try:
            self.proc.wait(seconds)
            return True
        except subprocess.TimeoutExpired:
            return False

    def play(self, plan, commands):
        """One boot's plan; {shot name: (w, h, pixels)}, and whether it
        ended as its last step says (a restart's desktop, a power-off)."""
        shots, ok = {}, True
        for p in plan:
            kind, _, arg = p.partition(" ")
            if kind == "MOUSE":
                self.mouse(*(int(v) for v in arg.split()))
            elif kind == "KEYS":
                self.keys(arg)
            elif kind == "TYPE":
                self.text(arg)
            elif kind == "SHOT":
                shots[arg] = self.shot()
            elif kind == "UNTIL":
                self.until(arg)
            elif kind == "SESSION":
                self.settle()
                time.sleep(1)
                for c in commands:
                    n = sum(ln.startswith("madire> ") for ln in self.lines())
                    self.text(c)
                    self.press(["ret"])
                    for _ in range(100):        # the next prompt's line comes with the next command
                        if sum(ln.startswith("madire> ") for ln in self.lines()) > n:
                            break
                        time.sleep(0.1)
                    time.sleep(0.8)
            elif kind == "RESTART":
                ok = self.wait(SHOWN, 120, 2) >= 0
                time.sleep(2)
                self.at = len(self.lines())
            elif kind == "SHUTDOWN":
                ok = self.ended(40)
            else:
                raise ValueError("unknown plan line %r" % p)
        return shots, ok


def differing(got, rgb, box):
    w, h, pix = got
    with open(rgb, "rb") as f:
        ref = f.read()
    if (w, h) != (W, H) or len(ref) != len(pix):
        return -1, ref
    x0, y0, bw, bh = box
    n = 0
    for y in range(h):
        a, b = pix[y * w * 3:(y + 1) * w * 3], ref[y * w * 3:(y + 1) * w * 3]
        if a != b:
            n += sum(a[3 * x:3 * x + 3] != b[3 * x:3 * x + 3] and not (x0 <= x < x0 + bw and y0 <= y < y0 + bh)
                     for x in range(w))
    return n, ref


def compare(out, prefix, shots, rendered):
    """How many of the shots differ from their references."""
    box = {}
    for ln in rendered:
        m = re.match(r"^SHOTMASK (\S+) (\d+) (\d+) (\d+) (\d+)$", ln)
        if m:
            box[m.group(1)] = tuple(int(v) for v in m.groups()[1:])
    bad = 0
    for name, got in shots.items():
        ref = "ready" if name == "after-restart" else name
        n, pix = differing(got, os.path.join(out, "%s-%s.rgb" % (prefix, ref)), box[ref])
        print("REPLAY shot %s-%s: %d pixels differ outside the clock's box (%d, %d) %dx%d" % (
            (prefix, name, n) + box[ref]), flush=True)
        save_png(os.path.join(out, "%s-%s.png" % (prefix, name)), *got)
        if n:
            bad += 1
            save_png(os.path.join(out, "%s-%s-reference.png" % (prefix, name)), W, H, pix)
    return bad


def usable_mb(lines):
    for ln in lines:
        m = re.match(r"^Memory: \d+ MB detected, (\d+) MB usable below 4 GiB, ", ln)
        if m:
            return m.group(1)
    raise RuntimeError("no usable memory line in the serial log")


def split_plan(lines):
    return [ln for ln in lines if not ln.startswith("MASK ")]


def main():
    a = sys.argv[1:]
    if len(a) != (4 if a[2:3] == ["storage"] else 3) or a[2] not in ("desktop", "storage"):
        print(__doc__)
        return 2
    iso, out, group = a[0], os.path.abspath(a[1]), a[2]
    os.makedirs(out, exist_ok=True)
    font = os.path.join(out, "madire-ui.font")
    print("REPLAY " + tool(SCREEN_REF, "font", iso, font)[0], flush=True)
    os.environ["DESKTOP_FONT"] = font
    log = os.path.join(out, group + ".serial.log")
    size = [str(W), str(H)]
    machine, shots, bad, ends = None, 0, 0, []
    try:
        machine = Machine(iso, log, a[3] if group == "storage" else None)
        if machine.wait(SHOWN, 120) < 0:
            raise RuntimeError("no desktop within 120 s")
        time.sleep(2)
        if group == "desktop":
            got, ok = machine.play(split_plan(tool(SCREEN_REF, "desktop-plan", *size)), [])
            ends.append(("the restart", ok))
            got["after-restart"] = machine.shot()
            shots = len(got)
            bad = compare(out, "desktop", got,
                          tool(SCREEN_REF, "desktop-render", *size, out, usable_mb(machine.lines())))
        else:
            for boot in (1, 2):
                plan = split_plan(tool(STORAGE, "plan", *size, str(boot)))
                machine.moused, machine.held = False, 0
                got, ok = machine.play(plan, session_commands(boot))
                ends.append(("the restart" if boot == 1 else "the power-off by itself", ok))
                shots += len(got)
                bad += compare(out, "storage%d" % boot, got,
                               tool(STORAGE, "render", *size, out, usable_mb(machine.lines()), str(boot)))
            missed = machine.missed
            machine.close()
            machine = Machine(iso, os.path.join(out, "storage-boot3.serial.log"), a[3])
            machine.missed = missed
            ok = machine.wait(SHOWN, 120) >= 0
            time.sleep(2)
            machine.keys("1d 38 14 94 b8 9d")
            time.sleep(2)
            machine.text("poweroff -y")
            machine.press(["ret"])
            ends.append(("boot 3's poweroff -y", ok and machine.ended(40)))
        for name, ok in ends:
            print("REPLAY %s: %s" % (name, "seen" if ok else "NOT seen"), flush=True)
        good = bad == 0 and not machine.missed and all(ok for _, ok in ends) and shots > 0
        print("REPLAY_RESULT %s: %d screens, %d differ; %d waits not met; %s" % (
            group, shots, bad, len(machine.missed), "OK" if good else "BAD"), flush=True)
        return 0 if good else 1
    except Exception as e:
        print("REPLAY_RESULT %s: ERROR: %s; BAD" % (group, e), flush=True)
        return 1
    finally:
        if machine:
            machine.close()


if __name__ == "__main__":
    sys.exit(main())
