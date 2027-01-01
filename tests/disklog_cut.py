#!/usr/bin/env python3
"""Madire OS: power cuts worked out from a log of the disk's writes (1.6a
S4c-2; docs/plans/1.6.md section H2, "Stress").

disklog_cut.py <start partition> <log> --offset <bytes> --work <folder>
    --settings <file>... --layout <file>... --copy <file> --second <file> [--keep <path>=<file>]...

One desktop session runs in QEMU with the disk under QEMU's own blklogwrites
driver, which logs every write (its bytes) in order. This tool replays the
log on the partition as it was before the session, and after EVERY write N
(0 to the last) judges the partition as a power cut there would leave it:

  settings  /user/.config/madire/settings is one of the --settings files,
            whole, and never goes back to an earlier one;
  layout    desktop-layout the same with the --layout files;
            desktop-layout.damaged (an earlier copy) is always the --copy
            file (1.6a S5-1); desktop-layout.damaged-2 is not there, or is
            the --second file whole, and once there it stays; the first
            --layout file (the damaged one) is whole in desktop-layout or in
            that second copy;
  keep      the --keep files are byte for byte as they were;
  e2fsck    -fn reports only 1.4's allowed list (tests/ext2_cut.py,
            classify): no block or inode in use marked free, and a name or
            link count behind only for the saved files' own inodes.

A disk may keep the writes since its last flush in any order, so where the log
has more than one write between two flushes, the partition is also judged as if
only some of them had reached it: every choice of up to four writes, and of
more each one alone and all but each one. There a file may be as old as it was
at the last flush, never older. So a flush that Madire leaves out shows as a
fault, not as the same order with a smaller count (finding F6).

After the last write the files are the last of each list, nothing is left
over and a flush follows. Lines: CUTLOG (the writes, the flushes and the
choices judged), CUTSTATE (each N where a file changes), CUTBAD (each fault;
"N=6 of 5-8" is write 6 alone of the writes 5 to 8), then CUTRESULT <what>
ok|BAD for the four.
Two of the cut partitions are written into the work folder, for the kernel
to start from: cut-after.img (the first N at which settings is no longer its
first version) and cut-before.img (the write before it: the new files' blocks
and inodes on the disk, no name naming them yet); CUTIMAGE lines give their N,
or "none".
"""
import argparse
import itertools
import os
import shutil
import struct
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import ext2_cut  # noqa: E402  (tests/ext2_cut.py: e2fsck's allowed list, debugfs)

MAGIC = 0x6A736677736872
FLUSH, FUA, DISCARD, MARK = 1, 2, 4, 8
FOLDER = "/user/.config/madire"
SECOND = "desktop-layout.damaged-2"
NAMES = ("settings", "desktop-layout", "desktop-layout.damaged", SECOND)


def read_log(path):
    """[(byte offset, bytes)] in order, and for each flush the number of
    writes before it."""
    with open(path, "rb") as f:
        head = f.read(28)
        magic, version, entries, sector = struct.unpack("<QQQI", head)
        if magic != MAGIC or version != 1 or sector not in (512, 1024, 2048, 4096):
            raise SystemExit("disklog_cut.py: not a write log (magic %x, version %d, sector %d)" % (magic, version, sector))
        writes, flushes, pos = [], [], sector
        for _ in range(entries):
            f.seek(pos)
            at, count, flags, length = struct.unpack("<QQQQ", f.read(32))
            pos += sector
            if flags & FLUSH:
                flushes.append(len(writes))     # before the entry's own bytes, if it has any
            if flags & (FUA | DISCARD | MARK):
                raise SystemExit("disklog_cut.py: an entry this tool cannot judge (flags %d)" % flags)
            if count:
                f.seek(pos)
                data = f.read(count * sector)
                if len(data) != count * sector:
                    raise SystemExit("disklog_cut.py: the log ends inside a write")
                writes.append((at * sector, data))
                pos += count * sector
    return writes, flushes


def choices(writes, flushes):
    """[(first, end, the writes kept)]: what a cut may leave of each run of
    writes between two flushes, but for the ones in order (judged anyway)."""
    got = []
    ends = sorted(set(flushes) | {len(writes)})
    for first, end in zip([0] + ends, ends):
        run = range(first, end)
        if len(run) <= 4:
            some = [c for k in range(1, len(run)) for c in itertools.combinations(run, k)]
        else:
            some = [(i,) for i in run] + [tuple(j for j in run if j != i) for i in run]
        got += [(first, end, c) for c in some if c != tuple(range(first, first + len(c)))]
    return got


def folder(img):
    """{name: inode} of Madire's settings folder, "." included."""
    got = {}
    for line in ext2_cut.debugfs(img, "ls -p " + FOLDER).splitlines():
        f = line.split("/")
        if len(f) >= 7 and f[1].isdigit() and int(f[1]):
            got[f[5]] = int(f[1])
    return got


def content(img, path, work):
    """A file's bytes, or None if there is no such file."""
    out = os.path.join(work, "dump.bin")
    if os.path.exists(out):
        os.unlink(out)
    ext2_cut.debugfs(img, "dump %s %s" % (path, out))
    if not os.path.exists(out):
        return None
    with open(out, "rb") as f:
        return f.read()


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("start")
    ap.add_argument("log")
    ap.add_argument("--offset", type=int, required=True)
    ap.add_argument("--work", required=True)
    ap.add_argument("--settings", nargs="+", required=True)
    ap.add_argument("--layout", nargs="+", required=True)
    ap.add_argument("--copy", required=True)
    ap.add_argument("--second", required=True)
    ap.add_argument("--keep", action="append", default=[])
    a = ap.parse_args()
    os.makedirs(a.work, exist_ok=True)
    lists = {}
    for name, files in zip(NAMES, (a.settings, a.layout, [a.copy], [a.second])):
        lists[name] = [open(f, "rb").read() for f in files]
    lists[SECOND].insert(0, None)       # version 0: not there yet
    keep = [(k.split("=", 1)[0], open(k.split("=", 1)[1], "rb").read()) for k in a.keep]
    writes, flushes = read_log(a.log)
    size = os.path.getsize(a.start)
    for at, data in writes:
        if at < a.offset or at + len(data) > a.offset + size:
            print("CUTBAD a write outside the partition: byte %d, %d bytes" % (at, len(data)))
            sys.exit(1)
    some = choices(writes, flushes)
    print("CUTLOG writes=%d flushes=%d choices=%d" % (len(writes), len(flushes), len(some)))
    img = os.path.join(a.work, "cut.img")
    bad = {"settings": 0, "layout": 0, "keep": 0, "e2fsck": 0}
    images = {"before": None, "after": None}
    # The inodes the saved files and their folder ever had: the only ones
    # whose name or link count may be behind at a cut.
    own = set()
    shutil.copyfile(a.start, img)
    with open(img, "r+b") as f:
        for n in range(len(writes) + 1):
            if n:
                f.seek(writes[n - 1][0] - a.offset)
                f.write(writes[n - 1][1])
                f.flush()
            own.update(folder(img).values())
    shutil.copyfile(a.start, img)
    last = {name: 0 for name in NAMES}
    shown = None
    rules = {}
    ctx = {"strict": False, "t_cut": own, "t_before": own, "r3_before": own, "r3_dir_before": set(), "moved_cut": set()}

    def fault(what, n, text):
        bad[what] += 1
        print("CUTBAD %s N=%s: %s" % (what, n, text))

    def judge(img, n, last):
        """The partition at a cut: its names, {name: version} and e2fsck's exit."""
        names = folder(img)
        at = {}
        for name in NAMES:
            what = "settings" if name == "settings" else "layout"
            got = content(img, FOLDER + "/" + name, a.work) if name in names else None
            at[name] = lists[name].index(got) if got in lists[name] else -1
            if got is None and name in names:
                at[name] = -1           # named, but its bytes cannot be read
            if at[name] < 0:
                fault(what, n, "%s is %s" % (name, "missing" if got is None else "none of its versions (%d bytes)" % len(got)))
            elif at[name] < last[name]:
                fault(what, n, "%s went back from version %d to %d" % (name, last[name], at[name]))
        copied = at[SECOND] > 0 and lists[SECOND][at[SECOND]] == lists["desktop-layout"][0]
        if at["desktop-layout"] != 0 and not copied:
            fault("layout", n, "the damaged file's bytes are in neither file")
        for path, want in keep:
            if content(img, path, a.work) != want:
                fault("keep", n, path + " is not as it was")
        rc, lines = ext2_cut.fsck(img)
        counts, wrong, _, _ = ext2_cut.classify(lines, ctx)
        for r, c in counts.items():
            rules[r] = rules.get(r, 0) + c
        if rc not in (0, 4) or wrong:
            fault("e2fsck", n, "exit %d; %s" % (rc, "; ".join(wrong[:3])))
        return names, at, rc

    with open(img, "r+b") as f:
        for n in range(len(writes) + 1):
            if n:
                f.seek(writes[n - 1][0] - a.offset)
                f.write(writes[n - 1][1])
                f.flush()
            names, at, rc = judge(img, n, last)
            for name in NAMES:
                last[name] = max(last[name], at[name])
            # What a cut may leave of the writes up to the next flush.
            for first, end, kept in some:
                if first != n:
                    continue
                part = os.path.join(a.work, "some.img")
                shutil.copyfile(img, part)
                with open(part, "r+b") as g:
                    for i in kept:
                        g.seek(writes[i][0] - a.offset)
                        g.write(writes[i][1])
                judge(part, "%s of %d-%d" % (",".join(str(i + 1) for i in kept), first + 1, end), last)
            new = sorted(x for x in names if x.endswith(".new"))
            state = "settings=%d layout=%d copy=%d second=%d new=%s" % (at["settings"], at["desktop-layout"],
                                                                        at["desktop-layout.damaged"], at[SECOND], ",".join(new) or "-")
            if state != shown:
                print("CUTSTATE N=%d %s" % (n, state))
                shown = state
            if images["after"] is None:
                which = "before" if at["settings"] == 0 else "after"
                images[which] = n
                shutil.copyfile(img, os.path.join(a.work, "cut-%s.img" % which))
            if n == len(writes):
                for name in NAMES:
                    if at[name] != len(lists[name]) - 1:
                        fault("settings" if name == "settings" else "layout", n, name + " is not its last version at the end")
                if len(writes) not in flushes:
                    fault("e2fsck", n, "at the end: no flush after the last write")
                if new or rc != 0:
                    fault("e2fsck", n, "at the end: left over %s, e2fsck exit %d" % (",".join(new) or "-", rc))
    for k in ("before", "after"):
        print("CUTIMAGE %s N=%s" % (k, "none" if images[k] is None else images[k]))
    print("CUTRULES %s" % (" ".join("%s=%d" % kv for kv in sorted(rules.items())) or "none"))
    for k in ("settings", "layout", "keep", "e2fsck"):
        print("CUTRESULT %s %s" % (k, "BAD (%d)" % bad[k] if bad[k] else "ok"))
    sys.exit(1 if any(bad.values()) or not writes else 0)


if __name__ == "__main__":
    main()
