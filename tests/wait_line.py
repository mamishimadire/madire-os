#!/usr/bin/env python3
"""Waits for an exact line in a growing serial log, after a byte offset
(1.6a R1, the owner's decision on R1's pre-code report, Q8).

    wait_line.py LOG OFFSET LINE SECONDS [--prefix]

The offset is the log's size taken BEFORE the action whose output is
awaited, so a line the guest prints at once is never missed, and a line
printed before the action never counts. Only whole lines count (text
followed by a newline; a trailing carriage return is ignored); with
--prefix a line that starts with LINE counts. The log is read again
every 50 ms until SECONDS have passed (no fixed delay). Prints one line:
"WAIT_LINE found <LINE> at byte <n> after <ms> ms" (exit status 0) or
"WAIT_LINE missing <LINE> after <SECONDS> s (from byte <OFFSET>)" (1).
Python standard library only.
"""
import sys
import time


def find(path, offset, want, prefix):
    try:
        with open(path, "rb") as f:
            f.seek(offset)
            data = f.read()
    except FileNotFoundError:
        return None
    pos = 0
    for raw in data.split(b"\n")[:-1]:           # the last piece has no newline yet
        line = raw[:-1] if raw.endswith(b"\r") else raw
        if line == want or (prefix and line.startswith(want)):
            return offset + pos
        pos += len(raw) + 1
    return None


def main():
    args = [a for a in sys.argv[1:] if a != "--prefix"]
    prefix = len(args) != len(sys.argv) - 1
    if len(args) != 4:
        print("usage: wait_line.py LOG OFFSET LINE SECONDS [--prefix]")
        return 2
    path, offset, want, secs = args[0], int(args[1]), args[2].encode("utf-8"), float(args[3])
    start = time.monotonic()
    while True:
        at = find(path, offset, want, prefix)
        if at is not None:
            print("WAIT_LINE found %s at byte %d after %d ms" % (
                want.decode("utf-8"), at, int((time.monotonic() - start) * 1000)))
            return 0
        if time.monotonic() - start >= secs:
            print("WAIT_LINE missing %s after %g s (from byte %d)" % (want.decode("utf-8"), secs, offset))
            return 1
        time.sleep(0.05)


if __name__ == "__main__":
    sys.exit(main())
