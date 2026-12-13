#!/usr/bin/env python3
"""Madire OS 1.4 stage 13: the VirtualBox storage group's fixed data
(docs/plans/1.4.md, C13, G6; docs/testing.md, "In 1.4 (stage 13)").

One source for what the marked test disk holds and what the storage
group's session leaves on it, used on Kali (scripts/kali-disk.sh: the
marked image and the check of a used disk) and on Windows
(scripts/vbox-acceptance.ps1 -Only storage: the session's check and the
reference screens). Standard library only; run it with python3 -I (on
Windows python -I).

  vbox-storage.py seed <dir>        the tree the marked image is made from
                                    (mke2fs -d): /seed with three files
  vbox-storage.py expected <dir> [<date>]
                                    the tree after the storage group's
                                    first boot: the home folders (D18) and
                                    the session's files, as its commands
                                    leave them (scripts/vbox-acceptance.ps1),
                                    and the Trash (1.5 stage 16a: p-moved.txt
                                    and its info file, whose DeletionDate is
                                    <date>, YYYY-MM-DDThh:mm:ss, the one the
                                    disk holds; without it a stand-in of the
                                    same length: the sizes and names exact)
  vbox-storage.py plan <w> <h> <boot>
                                    the storage group's events in boot 1 or
                                    2 (MOUSE dx dy buttons, KEYS scancodes,
                                    TYPE text, SHOT name, SESSION, UNTIL
                                    text, RESTART, SHUTDOWN), then "MASK x y
                                    w h" (the clock's cells)
  vbox-storage.py render <w> <h> <outdir> <usable MB> <boot>
                                    each SHOT's reference screen in Disk
                                    mode, <outdir>/storage<boot>-<name>.rgb

seed and expected refuse a folder that exists and is not empty; each
prints one line per folder ("DIR <path>") and file ("FILE <path> <size>
<sha256>"), sorted. plan and render reuse tests/screen_ref.py's model of
the desktop (its vbox_session, the VirtualBox desktop group's), loaded by
path and given this group's steps; tests/ is not changed. The session's
own commands are typed by scripts/vbox-acceptance.ps1 at the SESSION line.

Any error prints "vbox-storage: ERROR: ..." and exits 1.
"""
import hashlib
import importlib.util
import os
import re
import sys

HERE = os.path.dirname(os.path.abspath(__file__))
TESTS = os.path.join(HERE, "..", "tests")

# The marked image (scripts/kali-disk.sh image): mke2fs -d of this tree.
# big.txt needs the single indirect block at 1 KiB blocks (13,720 bytes, 14
# blocks); the session copies it and appends it to the copy (27,440 bytes).
BIG = "".join("big %04d: abcdefghijklmnopqrstuvwxyz0123456789ABCD\n" % i for i in range(1, 281)).encode("ascii")
NOTES = "".join("note %02d: the marked VirtualBox disk (stage 13)\n" % i for i in range(1, 41)).encode("ascii")
SEED_FILES = {
    "seed/big.txt": BIG,
    "seed/notes.txt": NOTES,
    "seed/old.txt": b"old\n",
}
SEED_DIRS = ["seed"]

# The home folders the first read-write mount makes (D18, C11; 1.5 stage
# 13: six, the Trash is .local/share/Trash, made by Files when first needed).
HOME = ["Desktop", "Documents", "Downloads", "Pictures", "Music", "Videos"]

# What the storage group's first-boot session leaves (its commands, in
# scripts/vbox-acceptance.ps1, from /home):
#   mkdir user/Documents/work
#   echo first line > user/Documents/work/one.txt
#   echo second line >> user/Documents/work/one.txt
#   cp -y seed/big.txt user/Documents/big2.txt
#   cat seed/big.txt >> user/Documents/big2.txt      (through the single indirect block)
#   echo picture > user/Pictures/p.txt
#   mv -y user/Pictures/p.txt user/Desktop/p-moved.txt     (between folders)
#   mv -y seed/notes.txt user/Documents/notes.txt          (between folders)
#   mkdir user/Music/gone ; rmdir user/Music/gone
#   rm -y seed/old.txt
#   time sync
#   echo after sync > user/Documents/work/late.txt         (saved by Restart, or the automatic save)
# 1.5 stage 16a: then, on the desktop (STEPS[1]): Delete on p-moved.txt's
# icon moves it to the Trash (files_app.c: the Trash's folders made when
# first needed, the info file first; trash_core.c's trash_info_build).
TRASH = "user/.local/share/Trash"
EXPECTED_DIRS = ["seed", "user"] + ["user/" + d for d in HOME] + ["user/Documents/work"] + \
    ["user/.local", "user/.local/share", TRASH, TRASH + "/files", TRASH + "/info"]
EXPECTED_FILES = {
    "seed/big.txt": BIG,
    "user/Documents/work/one.txt": b"first line\nsecond line\n",
    "user/Documents/work/late.txt": b"after sync\n",
    "user/Documents/big2.txt": BIG + BIG,
    "user/Documents/notes.txt": NOTES,
    TRASH + "/files/p-moved.txt": b"picture\n",
}
TRASH_INFO = TRASH + "/info/p-moved.txt.trashinfo"
TRASH_PATH = "/home/user/Desktop/p-moved.txt"
STAND_IN_DATE = "2000-01-01T00:00:00"


def trash_info(date):
    """The info file trash_info_build writes for p-moved.txt (82 bytes)."""
    if not re.fullmatch(r"[0-9]{4}-[0-9]{2}-[0-9]{2}T[0-9]{2}:[0-9]{2}:[0-9]{2}", date):
        raise ValueError("a DeletionDate %r not of the form YYYY-MM-DDThh:mm:ss" % date)
    return ("[Trash Info]\nPath=%s\nDeletionDate=%s\n" % (TRASH_PATH, date)).encode("ascii")

# Each boot's events (tests/screen_ref.py's step names; each boot starts
# with a fresh pointer at the screen's centre): the desktop at System
# ready; the pointer parked and moved; the M panel's About (the Mode row
# says Disk mode); closed; Ctrl+Alt+T opens the Console window (a key
# did before 1.6 stage 2); SESSION (the
# group types its commands); clear; then (1.5 stage 16a):
#   boot 1: a click on the desktop (it gains the focus and reads its
#   folder again: the session's mv put p-moved.txt there), Delete on
#   p-moved.txt's icon (the Trash), a click on the desktop; the M panel's
#   Power..., the power dialog ("Files in /home are saved first."), Restart;
#   boot 2: Super+E opens Files at /home/user, its Trash place lists
#   p-moved.txt, Files closed; Power..., the power dialog, Shut down (the
#   VM powers itself off; scripts/vbox-acceptance.ps1 then starts boot 3
#   itself: poweroff -y, no plan).
# "desk:" names the desktop's icons from then on (DESKS): the model reads
# no serial log here. "until:" waits for the kernel's line before the next
# step (the desktop and Files read their folders in later passes).
DESK_READ = "Files: desktop: /home/user/Desktop read: "
BEGIN = [
    "shot:ready", "park", "rel:127,100",
    "to:m", "click", "to:row@About", "click", "shot:about", "to:close", "click",
    "to:desktop", "key:ctrl+alt+t", "shot:session", "type:clear", "key:ret", "shot:console-cleared",
]
STEPS = {
    1: BEGIN + [
        "to:desktop", "click", "until:" + DESK_READ + "1 items (1 shown), the Trash empty", "desk:item",
        "to:dicon@1", "click", "key:delete",
        "until:Files: 'p-moved.txt' moved to the Trash as 'p-moved.txt' (info file first)",
        "until:" + DESK_READ + "0 items (0 shown), the Trash full", "desk:trash",
        "to:desktop", "click",
        "to:m", "click", "to:row@Power...", "click", "shot:restart-dialog",
        "to:btn@Restart", "click", "restart",
    ],
    2: ["desk:trash"] + BEGIN + [
        "chord:meta_l+e", "until:Files: opened at /home/user: ",
        "to:fplace@7", "click",
        "until:Files: read /home/user/.local/share/Trash/files: 1 entries in 1 holds of at most 16, 1 shown",
        "to:close@Files", "click",
        "to:m", "click", "to:row@Power...", "click", "shot:restart-dialog",
        "to:btn@Shut down", "click", "shutdown",
    ],
}


def listing(top):
    out = []
    for base, dirs, files in os.walk(top):
        rel = os.path.relpath(base, top)
        pre = "" if rel == "." else "/" + rel.replace(os.sep, "/")
        for d in dirs:
            out.append("DIR %s/%s" % (pre, d))
        for f in files:
            with open(os.path.join(base, f), "rb") as fh:
                data = fh.read()
            out.append("FILE %s/%s %d %s" % (pre, f, len(data), hashlib.sha256(data).hexdigest()))
    return sorted(out)


def make(top, dirs, files):
    if os.path.exists(top) and os.listdir(top):
        raise ValueError("%s exists and is not empty" % top)
    os.makedirs(top, exist_ok=True)
    for d in dirs:
        os.makedirs(os.path.join(top, *d.split("/")), exist_ok=True)
    for p, data in files.items():
        with open(os.path.join(top, *p.split("/")), "wb") as fh:
            fh.write(data)
    for line in listing(top):
        print(line, flush=True)


def screen_ref(boot):
    """tests/screen_ref.py, loaded by path, with this group's steps in boot
    1 or 2."""
    sys.dont_write_bytecode = True
    spec = importlib.util.spec_from_file_location("screen_ref", os.path.join(TESTS, "screen_ref.py"))
    mod = importlib.util.module_from_spec(spec)
    spec.loader.exec_module(mod)
    mod.VBOX_DESKTOP = list(STEPS[boot])
    return mod


def desks(S, w, h):
    """1.5 stage 16a: the desktop's icons the steps name: None (the default:
    the Trash alone, empty), p-moved.txt on the desktop, or the Trash full
    and the Desktop folder empty."""
    import qmp_desktop      # noqa: E402 (tests/ is on the path once screen_ref ran)
    D = S.desktop_mod()
    return {"item": D.desk_view(w, h, [(b"p-moved.txt", qmp_desktop.desk_icon_of("F", b"p-moved.txt"))]),
            "trash": D.desk_view(w, h, [], trash=True)}


def main():
    a = sys.argv[1:]
    try:
        if len(a) == 2 and a[0] == "seed":
            make(a[1], SEED_DIRS, SEED_FILES)
            return 0
        if len(a) in (2, 3) and a[0] == "expected":
            files = dict(EXPECTED_FILES)
            files[TRASH_INFO] = trash_info(a[2] if len(a) == 3 else STAND_IN_DATE)
            make(a[1], EXPECTED_DIRS, files)
            return 0
        if len(a) == 4 and a[0] == "plan" and a[3] in ("1", "2"):
            S = screen_ref(int(a[3]))
            w, h = int(a[1]), int(a[2])
            for line in S.vbox_session(w, h, desks=desks(S, w, h)):
                print("SESSION" if line == "SHOT session" else line, flush=True)
            print("MASK %d %d %d %d (the clock's cells)" % S.clock_mask(w, h), flush=True)
            return 0
        if len(a) == 6 and a[0] == "render" and a[5] in ("1", "2"):
            S = screen_ref(int(a[5]))
            w, h, outdir, mb, boot = int(a[1]), int(a[2]), a[3], int(a[4]), int(a[5])
            S.desktop_mod().set_disk_mode("rw")      # the About Mode row and the Restart line of Disk mode (C10)
            about = (S.kernel_version(), S.limine_name(), b"%dx%dx32" % (w, h), b"%d MB" % mb)

            def save(name, pix):
                if name == "session":
                    return
                with open(os.path.join(outdir, "storage%d-%s.rgb" % (boot, name)), "wb") as f:
                    f.write(pix)
                print("REFERENCE storage%d-%s.rgb %dx%d (the storage group, boot %d, Disk mode; tests/desktop_ref.py)" %
                      (boot, name, w, h, boot), flush=True)
            S.vbox_session(w, h, about, save, desks(S, w, h))
            print("MASK %d %d %d %d (the clock's cells)" % S.clock_mask(w, h), flush=True)
            return 0
        print(__doc__)
        return 1
    except Exception as e:                   # reported as a failure by the caller
        print("vbox-storage: ERROR: %s" % e)
        return 1


if __name__ == "__main__":
    sys.exit(main())
