# Madire OS QEMU tests: what more than one part uses (0.12, stage 0c).
# tests/qemu-tests.sh sources this file after its own helpers and before the
# parts. Apart from this header, the fixtures' comments, fixture_log, the
# first three lines and the closing brace of fixture_normal_boot and blank
# lines, every line below was moved unchanged from the single script.
# 0.13 stage 3a adds limine_iso and limine_tree, and builds the keylog test
# ISO with Limine instead of GRUB. 1.2 stage 7 adds the mouse sessions'
# helpers at the end (parts 1 and stress). 1.3 stage 7a bounds boot_until's
# stop and adds boot_until_below. 1.3 stage 8 adds the splash-to-desktop
# handover's case at the end (parts 2 and 3).

# limine_iso <dir> <iso> (0.13): makes a bootable ISO from <dir> as `make iso`
# does (xorriso, then limine bios-install). <dir> must hold boot/limine/ with
# limine-bios.sys, limine-bios-cd.bin and limine.conf. Fails if either step
# fails. Every test ISO is made with it.
LIMINE=${LIMINE:-limine}
LIMINE_DIR=${LIMINE_DIR:-/usr/local/share/limine}
limine_iso() {
    rm -f "$2"
    SOURCE_DATE_EPOCH=1791763200 xorriso -as mkisofs -R -r -J -b boot/limine/limine-bios-cd.bin \
        -no-emul-boot -boot-load-size 4 -boot-info-table --protective-msdos-label -partition_offset 16 \
        -o "$2" "$1" >/dev/null 2>&1 && "$LIMINE" bios-install "$2" >/dev/null 2>&1
}

# limine_tree <dir> (0.13): a fresh test-ISO tree holding the kernel under test
# and Limine's BIOS files (from the real ISO's tree); the caller writes
# <dir>/boot/limine/limine.conf. 1.1: also the boot menu's wallpaper, so
# every test ISO looks like the real one. 1.6a R2: also the interface font
# module (madire-ui.font), which a limine.conf copied from the real one names.
limine_tree() {
    rm -rf "$1" && mkdir -p "$1/boot/limine"
    cp "$KERNEL" "$1/boot/madire.kernel"
    cp "$OUT/isodir/boot/madire-ui.font" "$1/boot/madire-ui.font"
    cp "$OUT/isodir/boot/limine/limine-bios.sys" "$OUT/isodir/boot/limine/limine-bios-cd.bin" \
       "$OUT/isodir/boot/limine/wallpaper.png" "$1/boot/limine/"
}

# fixture_normal_boot: the normal boot of the real ISO (serial-boot.log; since
# 0.13 through Limine) and the boot of the keylog test ISO (KLOG), whose logs
# parts 1, 2 and 3 read. A full
# run boots them once, in part 1; a shard run of part 2 or 3 boots them
# itself. A boot is not a check: the checks on these logs stay in their
# sections and run once. (The body keeps its original indentation.)
fixture_normal_boot() {
[ -z "${FIXTURE_NORMAL_BOOT:-}" ] || return 0
FIXTURE_NORMAL_BOOT=done
LOG=$OUT/serial-boot.log
# 0.4: also type one key after boot, to prove input works in normal mode.
# 1.6 stage 2: x (it starts the desktop and opens nothing), then Ctrl+Alt+T,
# which opens the Console window, where the console starts. The guard below
# prints only when that fails (a fail-only line, as boot_keys' "[0.4] key
# injection" line), so a full and a sharded run count the same passes.
boot_keys "$LOG" 15 "System ready." "x,ctrl+alt+t" 0.15 -cdrom "$ISO"
fixture_console_guard "$LOG"
# 0.9.2: key events are logged only with the boot option "keylog" (off by
# default). The checks below that read key lines use a test-only ISO: the
# same kernel and boot menu, with "keylog" added to the default entry only
# (0.13: limine.conf gains the line "cmdline: keylog" after the default
# entry's "path:" line; the ISO is made with Limine).
KLOG=$OUT/serial-boot-keylog.log
KISO=$OUT/madire-os-keylog.iso
limine_tree "$OUT/isokeylog"
cp -r "$OUT/isodir/boot/prog" "$OUT/isokeylog/boot/prog"   # 0.11: the modules the default entry loads
sed '0,/^\( *\)path: boot():\/boot\/madire\.kernel$/s//&\n\1cmdline: keylog/' \
    "$OUT/limine.conf" > "$OUT/isokeylog/boot/limine/limine.conf"
limine_iso "$OUT/isokeylog" "$KISO" || : > "$KISO"
boot_keys "$KLOG" 15 "System ready." "x,ctrl+alt+t" 0.15 -cdrom "$KISO"
fixture_console_guard "$KLOG"
}

# fixture_console_guard <log> (1.6 stage 2): a fail-only line when the
# fixture's keys did not start the console (nothing on success).
fixture_console_guard() {
    grep -qxF "console: started" "$1" ||
        fail "[1.6] fixture_normal_boot: x then Ctrl+Alt+T did not start the console in $1"
}

# fixture_log <log> <seconds> <qemu args...>: a boot whose log a part reads
# but an earlier part makes (the same command as there). A full run made it
# already, so only a shard run boots it. A boot is not a check.
fixture_log() {
    [ "$SHARD" = all ] && return 0
    boot "$@"
}

# max_width <log> <start regex> <end regex>: longest line from the first
# line matching <start> to the next line matching <end> (both included).
max_width() {
    helper_trace width "$1" "$2" "$3"
    S="$2" E="$3" awk '
        !on && $0 ~ ENVIRON["S"] { on = 1 }
        on { if (length($0) > m) m = length($0) }
        on && $0 ~ ENVIRON["E"] && !($0 ~ ENVIRON["S"]) { on = 0 }
        END { print m + 0 }' "$1"
}

# count_lines <log> <regex> <expected count> <description>
count_lines() {
    local n
    n=$(grep -cE -- "$2" "$1")
    if [ "$n" -eq "$3" ]; then pass "$4"; else fail "$4 ($n lines, expected $3)"; fi
}

# owner_check <label> <line prefix regex> <ticks>: 0.11, the line "<prefix>:
# longest turn taken by ..." exists, names the thread (with its process, or
# "kernel thread", or "ring-3 thread, no process") and gives exactly the
# ticks the existing longest-turn line reported. The last such line in $LOG
# is the one checked (a diagnostic's own lines come after the boot's).
owner_check() {
    local ow
    ow=$(grep -E "^$2: longest turn taken by " "$LOG" | tail -1)
    echo "      ${ow:-no owner line}"
    if [ -n "$3" ] && { grep -qE ": longest turn taken by thread [0-9]+ '[^']+' \((kernel thread|user process [0-9]+|ring-3 thread, no process)\): $3 ticks$" <<< "$ow" ||
         { [ "$3" = 0 ] && grep -qE ": longest turn taken by no thread \(no turn of 1 tick or more\)$" <<< "$ow"; }; }; then
        pass "[0.11] $1: the longest turn's owner logged, with the $3 ticks reported"
    else
        fail "[0.11] $1: owner line missing or inconsistent (${ow:-none}; reported ${3:-?} ticks)"
    fi
}

# boot_until <log> <seconds> <line> <qemu args...>: like boot, but stops QEMU
# as soon as a line of the log is exactly <line> (the whole line, compared as
# text), so a deliberate halt need not wait for its time limit (0.12 stage
# 2b). If the line never comes, QEMU runs to its time limit as with boot, and
# the checks on the log fail.
# 1.3 stage 7a: the stop is bounded (run 41001624985: test=fileio ran to its
# 240 s limit although "System ready." came at about 1.5 s). 0.5 s after the
# line, SIGTERM to timeout; if timeout has not ended within 5 s, SIGKILL to
# its process group (GNU timeout makes itself a group leader, as it is not
# run with --foreground) and to every process below it, listed before the
# kill: tests/qemu-watch.sh starts the real QEMU with setsid, outside that
# group (pgrep lists them; its absence is a FAIL, checked once). Report
# only (decides no check): "BOOT_UNTIL <log> line_seen=<s>
# stop=term|forced|limit|exited"; without the line, line_seen=none and
# stop=limit if timeout ended the boot at its time limit (status 124),
# stop=exited if QEMU ended by itself. Part static's self-test proves the
# four paths with a fake QEMU (tests/boot-until-fake-qemu.sh).
# 1.6a R4-2b: the processes are listed (with their start times) before the
# SIGTERM, and the wait is for all of them, not only timeout; whatever still
# runs after 5 s gets SIGKILL (with timeout's group) whether timeout has
# ended or not, then must be gone within 1 s, else a FAIL names it. Part 5's
# self-test adds two cases: the stop coming while qemu-watch.sh starts, and
# a process left by the one that ends on SIGTERM; all run under load.
boot_until() {
    local log=$1 secs=$2 line=$3 t0 seen=none stop="" ms i rc
    shift 3
    if [ -z "${BOOT_UNTIL_PGREP:-}" ]; then
        BOOT_UNTIL_PGREP=checked
        command -v pgrep >/dev/null 2>&1 ||
            fail "[1.3] boot_until: pgrep not found (it lists the processes below timeout for a forced stop)"
    fi
    rm -f "$log"
    t0=$(date +%s%N)
    timeout "$secs" qemu-system-x86_64 -display none -no-reboot \
        -serial file:"$log" "$@" >/dev/null 2>&1 &
    local qpid=$!
    while kill -0 "$qpid" 2>/dev/null; do
        if [ -f "$log" ] && grep -qxF -- "$line" "$log"; then
            ms=$(( ($(date +%s%N) - t0) / 1000000 ))
            seen=$((ms / 1000)).$((ms % 1000 / 100))
            sleep 0.5                   # anything still in flight reaches the log
            # 1.6a R4-2b: timeout and every process below it, listed with
            # its start time before the stop, and all waited for, not only
            # timeout: QEMU (setsid'd, outside timeout's group) could run
            # on after the processes above it had ended.
            local procs left
            procs=$({ echo "$qpid"; boot_until_below "$qpid"; } | boot_until_stamp)
            kill "$qpid" 2>/dev/null
            stop=term
            i=$(( $(date +%s%N) + 5000000000 ))     # the grace: 5 s by the clock
            while :; do
                left=$(boot_until_alive <<< "$procs")
                [ -n "$left" ] && [ "$(date +%s%N)" -lt "$i" ] || break
                sleep 0.1
            done
            if [ -n "$left" ]; then
                # timeout's group only while timeout itself still runs (its
                # pid, the group's id, is free once it has ended)
                if grep -qx "$qpid" <<< "$left"; then kill -KILL -- -"$qpid" 2>/dev/null; fi
                # shellcheck disable=SC2086
                kill -KILL $left 2>/dev/null
                stop=forced
                i=$(( $(date +%s%N) + 1000000000 ))
                while :; do
                    left=$(boot_until_alive <<< "$procs")
                    [ -n "$left" ] && [ "$(date +%s%N)" -lt "$i" ] || break
                    sleep 0.1
                done
                [ -z "$left" ] ||
                    fail "[1.6] boot_until: ${log##*/}: still running 1 s after SIGKILL: $(ps -o pid=,args= -p "$(tr '\n' ',' <<< "$left" | sed 's/,$//')" | tr '\n' ';')"
            fi
            break
        fi
        sleep 0.2
    done
    wait "$qpid" 2>/dev/null
    rc=$?
    if [ -z "$stop" ]; then
        if [ "$rc" -eq 124 ]; then stop=limit; else stop=exited; fi
    fi
    [ -f "$log" ] || : > "$log"
    boot_seconds "$log" "$t0"           # 1.0 stage 3: report only
    echo "BOOT_UNTIL ${log##*/} line_seen=$seen stop=$stop"
}

# boot_until_below <pid> (1.3 stage 7a): the pids of every process below
# <pid> (children, their children, ...), one per line.
boot_until_below() {
    local c
    for c in $(pgrep -P "$1"); do
        echo "$c"
        boot_until_below "$c"
    done
}

# boot_until_start <pid> (1.6a R4-2b): the process's start time (field 22
# of /proc/<pid>/stat); fails if it is gone or a zombie (ended, not reaped).
boot_until_start() {
    local st
    read -r st 2>/dev/null < "/proc/$1/stat" || return 1
    st=${st##*) }
    # shellcheck disable=SC2086
    set -- $st
    [ "${1:-Z}" != Z ] && [ -n "${20:-}" ] || return 1
    echo "${20}"
}

# boot_until_stamp (1.6a R4-2b): each pid read (one per line) as "<pid>
# <start time>"; a pid already gone is left out.
boot_until_stamp() {
    local p s
    while read -r p; do
        s=$(boot_until_start "$p") && echo "$p $s"
    done
}

# boot_until_alive (1.6a R4-2b): of the "<pid> <start time>" lines read,
# the pids still running with the same start time (never a reused pid).
boot_until_alive() {
    local p s
    while read -r p s; do
        [ -n "$p" ] && [ "$(boot_until_start "$p")" = "$s" ] && echo "$p"
    done
}

# thread_diag <name> <seconds>: boots test=<name> into serial-<name>.log.
thread_diag() {
    LOG=$OUT/serial-$1.log
    boot "$LOG" "$2" -m 32M -kernel "$KERNEL" -append "test=$1"
}

# 1.5 stage 15c: moved unchanged from part 1 (part 7's threadleak section uses it too).
# diag_clean <label>: no panic, no mismatch, System ready afterwards, and the
# longest-turn metric (0.9 known limitation of the deferred switch) logged.
diag_clean() {
    reject "$LOG" "PANIC|MISMATCH"                    "[0.9] $1: no panic, no mismatch"
    expect "$LOG" "System ready\."                     "[0.9] $1: System ready afterwards"
    expect "$LOG" ": longest turn: [0-9]+ ticks \(slice 5\); highest thread stack peak: [0-9]+ of 16384 bytes$" \
                                                      "[0.9] $1: longest turn and highest stack peak logged"
    grep -E ": longest turn: " "$LOG" | tail -1 | sed 's/^/      /'
    local lt
    lt=$(grep -E ": longest turn: [0-9]+ ticks" "$LOG" | tail -1 | sed -nE 's/.*: longest turn: ([0-9]+) ticks.*/\1/p')
    owner_check "$1" ".*" "$lt"
}

# expect_lines <log> <description> <start regex> <regex>...: the lines right
# after the first line matching <start>, ignoring "key:" event lines, must
# match the regexes one by one. (The regexes go through the environment, so
# awk does not process their backslashes.)
expect_lines() {
    local log=$1 desc=$2 start=$3
    shift 3
    if START="$start" PATS="$(printf '%s\034' "$@")" awk '
            BEGIN { n = split(ENVIRON["PATS"], p, "\034") - 1 }
            on && !/^key: / { i++; if ($0 !~ p[i]) exit; if (i == n) { ok = 1; exit } }
            !on && $0 ~ ENVIRON["START"] { on = 1 }
            END { exit !ok }' "$log"; then
        pass "$desc"
    else
        fail "$desc (the lines after /$start/ in $log do not match)"
    fi
}

# ---- 1.0 stage 3: test=klock (the VFS lock under contention) ----

# klock_boot <log>: test=klock under QEMU -kernel -m 64M, with keys typed
# during the test over QMP at the pace proven in stage 0d (a 50 ms gap and
# a 20 ms hold, through qmp_keys.py's own --gap and --hold): "x", which
# opens the console once the test has ended (that key is not typed), then
# "echo klock-keys-ok" and Enter. All 20 keys (40 events) wait in the
# kernel's key queue (64 events) while thread 0 runs the test. QEMU stops
# once the echo's output is in the log, or at its time limit. Prints the
# injector's output and BOOT_SECONDS.
KLOCK_READY="(keys may be typed now)"
KLOCK_KEYS="xecho klock-keys-ok{ret}"
klock_boot() {
    local log=$1 sock=$OUT/qmp-klock.sock t0 out qpid
    rm -f "$log" "$sock"
    t0=$(date +%s%N)
    timeout 180 qemu-system-x86_64 -display none -no-reboot -serial file:"$log" \
        -qmp unix:"$sock",server=on,wait=off -m 64M -kernel "$KERNEL" -append "test=klock" \
        >/dev/null 2>&1 &
    qpid=$!
    out=$(python3 "$QMPKEYS" "$sock" "$log" "$KLOCK_READY" --text "$KLOCK_KEYS" \
          --gap 0.05 --hold 20 --done $'\nklock-keys-ok\n' --done-timeout 150 2>&1)
    echo "      $out"
    sleep 1
    kill "$qpid" 2>/dev/null
    wait "$qpid" 2>/dev/null
    [ -f "$log" ] || : > "$log"
    boot_seconds "$log" "$t0"
}

# The result lines of test=klock (kernel/fs/fstest.c), one regex each, in
# the order of the checks in part 2 (1-9; 10 is the keys; 1.0 stage 7b:
# KLOCK_RE_TICKS, a tick inside a hold never switches, and KLOCK_RE_PREEMPT
# changed from "0 at a release" to "1 at every release", the hold's own).
KLOCK_RE_CONTENTION="^Filesystem lock test: contention: 7 of 7 threads took the lock, each at least once after waiting; takes per thread [0-9]+-[0-9]+ \(mean [0-9]+, each at least 25% of it\); every worker took it while thread 0's loop ran \(fewest [1-9][0-9]*\); [0-9]+ takes, [0-9]+ after waiting: OK$"
KLOCK_RE_COUNTER="^Filesystem lock test: counter: ([1-9][0-9]*) increments made, the file holds \1: OK$"
KLOCK_RE_RECORDS="^Filesystem lock test: records: [1-9][0-9]* written, [1-9][0-9]* read across a page boundary \(4096 bytes at 2048\), 0 torn: OK$"
KLOCK_RE_HOLD="^Filesystem lock test: longest hold: [0-2] ticks \(at most 2\): OK$"
KLOCK_RE_TURN="^Filesystem lock test: longest turn: [0-6] ticks \(at most 6\), taken by (thread [0-9]+ 'klock[0-5]' \(kernel thread\): [0-6] ticks|no thread \(no turn of 1 tick or more\)): OK$"
KLOCK_RE_THREAD0="^Filesystem lock test: thread 0: longest wait [0-9]+ ticks, bound [0-9]+ \(at most [0-9]+ tickets ahead x \(longest hold [0-9]+ \+ 1\) \+ 1\); [1-9][0-9]* wait steps, all by yielding: OK$"
KLOCK_RE_SELFCHECK="^Filesystem lock test: thread-0 self-check: never fired; checked at each of thread 0's [1-9][0-9]* wait steps: OK$"
KLOCK_RE_TICKS="^Filesystem lock test: ticks inside holds: [1-9][0-9]* holds kept the lock across the next tick \(longest [0-9]+ ticks of their 4-tick limit, margin [0-9]+%\), 0 switched inside a hold: OK$"
KLOCK_RE_PREEMPT="^Filesystem lock test: preemption count: at every release 1 \(lowest 1, highest 1: the hold's own\), now 0 \(1 and 0 expected\): OK$"
KLOCK_RE_RETURNED="^Filesystem lock test: threads ([0-9]+) -> \1, stack slots ([0-9]+) -> \2, heap in use ([0-9]+) -> \3 bytes, the lock free, 0 errors: OK$"

# klock_keys_ok <log>: the keys typed during the test reached the console
# exactly: one "madire> echo klock-keys-ok" line, the next line (key event
# lines aside) exactly "klock-keys-ok", the test's "done" line, System
# ready, no dropped key event, no panic.
klock_keys_ok() {
    local log=$1
    grep -qxF "Filesystem lock test: done" "$log" && grep -qxF "System ready. Press any key to open the console." "$log" &&
        [ "$(grep -c '^madire> echo' "$log")" = 1 ] && ! grep -q "events dropped" "$log" &&
        ! grep -q "PANIC" "$log" &&
        [ "$(awk '/^key:/ { next } on { print; exit } $0 == "madire> echo klock-keys-ok" { on = 1 }' "$log")" = "klock-keys-ok" ]
}

# klock_figures <log>: "iterations hold turn wait0 takes_min takes_max" from
# the figures line.
klock_figures() {
    sed -nE 's/^Filesystem lock test: figures: iterations ([0-9]+), longest hold ([0-9]+), longest turn ([0-9]+), thread 0 longest wait ([0-9]+), takes per thread ([0-9]+)-([0-9]+)$/\1 \2 \3 \4 \5 \6/p' "$1" | head -n 1
}

# klock_bound_ok <log>: the stage 3 fix's bound, recomputed from thread 0's
# line: the bound is (tickets ahead) x (longest hold + 1) + 1 and the
# longest wait is at most it.
klock_bound_ok() {
    local w b a h
    read -r w b a h <<< "$(sed -nE 's/^Filesystem lock test: thread 0: longest wait ([0-9]+) ticks, bound ([0-9]+) \(at most ([0-9]+) tickets ahead x \(longest hold ([0-9]+) \+ 1\) \+ 1\);.*/\1 \2 \3 \4/p' "$1" | head -n 1)"
    [ -n "${h:-}" ] && [ "$b" -eq $((a * (h + 1) + 1)) ] && [ "$w" -le "$b" ]
}

# ---- 1.2 stage 7: the mouse sessions (parts 1 and stress) ----

# tests/qmp_mouse.py injects every packet over QMP (input-send-event) and
# compares each of the kernel's "mouse: packet" lines with the one it
# predicts (the motion, the buttons, the edges and, on the framebuffer, the
# clamped position); at "screen" it compares the screendump with
# tests/fbcon_ref.py's cell grid plus tests/pointer_ref.py's pointer (the
# sprite's rows from kernel/display/pointer_core.c, the colours from the
# Design Guide). QEMU's controller starts with configuration 0x61 (port 2's
# clock off; stage 3); VirtualBox's 0x45 is a unit-test case (test_mouse).
QMPMOUSE=$(dirname "$0")/qmp_mouse.py
MOUSE_START="Mouse: PS/2 aux port enabled and tested, defaults set, reporting on; configuration 0x61 -> 0x43 (port 2 clock on, IRQ12 on)"
MOUSE_MASK="Mouse: IRQ12 and the cascade IRQ2 unmasked: IRQ mask 0xeff8 (expected 0xeff8)"
MOUSE_READY="Mouse test: ready: every packet is logged; the test ends 5 s after the last packet, or after 60 s without any"
# mouse_boot <log> <seconds> <qemu disk args> -- <qmp_mouse.py args...>:
# boots paused with a QMP socket at -m 128M, runs qmp_mouse.py, then stops
# QEMU. MB_OUT holds its output (also kept in <log>.mouse.txt).
mouse_boot() {
    local log=$1 secs=$2 sock=$OUT/qmp-mouse.sock t0 qpid qargs=()
    shift 2
    while [ "$1" != "--" ]; do qargs+=("$1"); shift; done
    shift
    rm -f "$log" "$sock"
    t0=$(date +%s%N)
    timeout "$secs" qemu-system-x86_64 -S -display none -no-reboot -serial file:"$log" \
        -qmp unix:"$sock",server=on,wait=off -m 128M "${qargs[@]}" >/dev/null 2>&1 &
    qpid=$!
    MB_OUT=$(python3 "$QMPMOUSE" "$sock" "$log" "$@" --timeout $((secs - 15)) 2>&1)
    grep -v '^MISMATCH ' <<< "$MB_OUT" | sed 's/^/      /'
    grep '^MISMATCH ' <<< "$MB_OUT" | head -n 5 | sed 's/^/      /'
    echo "$MB_OUT" > "${log%.log}.mouse.txt"
    sleep 0.5
    kill "$qpid" 2>/dev/null
    wait "$qpid" 2>/dev/null
    [ -f "$log" ] || : > "$log"
    boot_seconds "$log" "$t0"
}
# expect_line <log> <line> <description>: <line> is a whole line of <log>.
expect_line() {
    if grep -qxF -- "$2" "$1"; then pass "$3"; else fail "$3 (no line '$2' in $1)"; fi
}
# mouse_done_ok <log> <packets>: test=mouse's summary: every packet from
# its bytes (3 each; 1.5 stage 7: 4 each when the boot logged "Mouse:
# IntelliMouse wheel (ID 3)"), no bad byte, overflow or drop; IRQ12
# delivered once per byte read (plus at most one edge latched while it
# was masked, with nothing waiting), never with a port 1 byte. Prints the
# figures.
mouse_done_ok() {
    local d i b e per=3
    grep -qxF "Mouse: IntelliMouse wheel (ID 3)" "$1" && per=4
    d=$(grep -E '^Mouse test: done: ' "$1" | head -n 1)
    echo "      ${d:-no Mouse test: done line} ($per bytes a packet)"
    read -r i b e <<< "$(sed -nE "s/^Mouse test: done: $2 packets from $(( $2 * per )) bytes \(0 bad bytes, 0 overflows, 0 dropped: queue full\); IRQ12 delivered ([0-9]+) times: ([0-9]+) bytes read, ([0-9]+) with nothing waiting, 0 with a port 1 byte$/\1 \2 \3/p" <<< "$d")"
    [ -n "${e:-}" ] && [ "$b" -eq $(( $2 * per )) ] && [ "$e" -le 1 ] && [ "$i" -eq $(( b + e )) ]
}

# ---- 1.5 stage 7: the mouse wheel (parts static and 5) ----

# wheel_boot <log> <seconds> <qemu args> -- <qmp_wheel.py args...>: as
# mouse_boot, with tests/qmp_wheel.py (QMP input-send-event's wheel-up and
# wheel-down buttons; tests/qmp_keys.py unchanged, only imported). WB_OUT
# holds its output (also kept in <log>.wheel.txt).
QMPWHEEL=$(dirname "$0")/qmp_wheel.py
MOUSE_WHEEL="Mouse: IntelliMouse wheel (ID 3)"
wheel_boot() {
    local log=$1 secs=$2 sock=$OUT/qmp-wheel.sock t0 qpid qargs=()
    shift 2
    while [ "$1" != "--" ]; do qargs+=("$1"); shift; done
    shift
    rm -f "$log" "$sock"
    t0=$(date +%s%N)
    timeout "$secs" qemu-system-x86_64 -S -display none -no-reboot -serial file:"$log" \
        -qmp unix:"$sock",server=on,wait=off -m 128M "${qargs[@]}" >/dev/null 2>&1 &
    qpid=$!
    WB_OUT=$(python3 "$QMPWHEEL" "$sock" "$log" "$@" --timeout $((secs - 15)) 2>&1)
    grep -v '^MISMATCH ' <<< "$WB_OUT" | sed 's/^/      /'
    grep '^MISMATCH ' <<< "$WB_OUT" | head -n 5 | sed 's/^/      /'
    echo "$WB_OUT" > "${log%.log}.wheel.txt"
    sleep 0.5
    kill "$qpid" 2>/dev/null
    wait "$qpid" 2>/dev/null
    [ -f "$log" ] || : > "$log"
    boot_seconds "$log" "$t0"
}

# ---- 1.3 stage 3b: the desktop behind test=desktop (parts 2 and 3) ----

# Test ISOs with one entry (no "textmode" line) and "cmdline: test=desktop
# ...": at System ready the desktop takes the screen (kernel/display/
# desktop.h). tests/qmp_desktop.py stops the guest at the desktop's frame
# marker and compares the screendump with tests/desktop_ref.py's desktop,
# its clock drawn from the logged "desktop: clock HH:MM" (no mask); then
# the pointer after relative moves (parked at 0, 0 first), and a key that
# hands the screen back to the console without being typed (since stage
# 4b: that opens the Console window without being typed; since 1.6 stage
# 2: x, which opens nothing, then Ctrl+Alt+T). A second boot
# with desktopnocache must give the same screen. tests/pagetables.py
# models slot 506 with and without the background cache.
QMPDESKTOP=$(dirname "$0")/qmp_desktop.py
# 1.6a R2: the interface font module for qmp_desktop.py's model (which then
# requires the kernel's "uifont: ... in use" line); empty for a boot of an
# ISO made with DT_NOFONT=1 (the model then requires "the bitmap font used").
export DESKTOP_FONT=$OUT/isodir/boot/madire-ui.font
dt_font() { [ "${DT_NOFONT:-0}" = 1 ] || echo "$DESKTOP_FONT"; }
# desktop_iso <name> <cmdline> [a limine.conf line]: DT_ISO, empty if it failed.
# 1.6a R2: the entry loads the interface font module, as the real ISO's default
# entry does, unless DT_NOFONT=1 (the bitmap font's boot).
desktop_iso() {
    local dir=$OUT/isodesktop-$1
    DT_ISO=$OUT/madire-os-desktop-$1.iso
    limine_tree "$dir"
    {
        printf 'timeout: 0\n\n/Madire OS (desktop test)\n    protocol: multiboot1\n'
        [ -z "${3:-}" ] || printf '    %s\n' "$3"
        printf '    path: boot():/boot/madire.kernel\n'
        printf '    cmdline: %s\n' "$2"
        [ "${DT_NOFONT:-0}" = 1 ] || printf '    module_path: boot():/boot/madire-ui.font\n    module_string: madire-ui.font\n'
    } > "$dir/boot/limine/limine.conf"
    sed 's/^/      limine.conf: /' "$dir/boot/limine/limine.conf"
    limine_iso "$dir" "$DT_ISO" || { echo "      the test ISO could not be made"; DT_ISO=""; }
}
# desktop_boot <log> <iso> <WxH> <qmp_desktop.py steps...>: boots paused at
# -m 128M, runs qmp_desktop.py, then stops QEMU. DT_OUT holds its output
# (also kept in <log>.desktop.txt); it waits for DT_UNTIL at the end.
# 1.6a R3-2 (the owner's decision, 25 Dec 2026): DT_LIMIT, when set, is
# QEMU's time limit in seconds (240 otherwise, as before; part 5's boot A
# sets 300: R3-2's "..." menu steps took it to 242 s in WSL, 233 s after
# R3-2's faster translucency pass; back to 240 after R4's blend-while-copying
# if the session then fits with a clear margin).
desktop_boot() {
    local log=$1 iso=$2 size=$3 sock=$OUT/qmp-desktop.sock t0 qpid
    shift 3
    rm -f "$log" "$sock"
    t0=$(date +%s%N)
    # 1.4 stage 12: DT_DISK (a disk image), when set, on ich9-ahci (Disk mode);
    # with it, -boot d: the firmware boots the CD, not the test disk (its MBR
    # has the signature but no boot code; runs 42376255543, 42376272505).
    # 1.5 stage 14b: DT_CD=1 (with DT_DISK) adds an empty CD drive on the
    # same controller's port 1 (an ATAPI device: This PC's CD card).
    timeout "${DT_LIMIT:-240}" qemu-system-x86_64 -S -display none -no-reboot -serial file:"$log" \
        -qmp unix:"$sock",server=on,wait=off -m 128M -cdrom "$iso" ${DT_DISK:+-boot d} \
        ${DT_DISK:+-drive file="$DT_DISK",if=none,id=dt-disk,format=raw -device ich9-ahci,id=dt-ahci,addr=0x5} \
        ${DT_DISK:+-device ide-hd,drive=dt-disk,bus=dt-ahci.0} \
        ${DT_CD:+-drive if=none,id=dt-cd,media=cdrom -device ide-cd,drive=dt-cd,bus=dt-ahci.1} >/dev/null 2>&1 &
    qpid=$!
    DT_OUT=$(DESKTOP_FONT=$(dt_font) python3 "$QMPDESKTOP" "$sock" "$log" "$@" --size "$size" \
             ${DT_UNTIL:+--until "$DT_UNTIL"} --timeout 180 2>&1)
    grep -v '^MISMATCH ' <<< "$DT_OUT" | sed 's/^/      /'
    grep '^MISMATCH ' <<< "$DT_OUT" | head -n 5 | sed 's/^/      /'
    echo "$DT_OUT" > "${log%.log}.desktop.txt"
    sleep 0.5
    kill "$qpid" 2>/dev/null
    wait "$qpid" 2>/dev/null
    [ -f "$log" ] || : > "$log"
    boot_seconds "$log" "$t0"
}
# desktop_moves <dx> <dy>: qmp_desktop.py move steps adding up to (dx, dy),
# none larger than 127 on either axis (one PS/2 packet each).
desktop_moves() {
    local dx=$1 dy=$2 sx sy
    while [ "$dx" -ne 0 ] || [ "$dy" -ne 0 ]; do
        sx=$dx; [ "$sx" -gt 127 ] && sx=127; [ "$sx" -lt -127 ] && sx=-127
        sy=$dy; [ "$sy" -gt 127 ] && sy=127; [ "$sy" -lt -127 ] && sy=-127
        printf 'move:%d,%d ' "$sx" "$sy"
        dx=$((dx - sx)); dy=$((dy - sy))
    done
}
# desktop_case <name> <mode WxHxD> <percent> <label> [a limine.conf line]:
# the desktop's 8 checks in one mode (two boots).
desktop_case() {
    local name=$1 mode=$2 pct=$3 label=$4 extra=${5:-} log w h pt px py first
    w=${mode%%x*}; h=${mode#*x}; h=${h%%x*}
    # Boot 1: the desktop (cached background), the pointer, a key.
    log=$OUT/serial-desktop-$name.log
    desktop_iso "$name" "test=desktop desktoplog mouselog" "$extra"
    px=$((w - 30)); py=$((h - 12))
    DT_OUT=""
    if [ -n "$DT_ISO" ]; then
        # shellcheck disable=SC2046
        DT_UNTIL="desktop-key-ok" desktop_boot "$log" "$DT_ISO" "${w}x${h}" screen \
            $(desktop_moves -635 -635) $(desktop_moves 127 100) pointer \
            $(desktop_moves $((px - 127)) $((py - 100))) pointer \
            "type:x{wait:1}{ctrl+alt+t}{wait:1}echo desktop-key-ok{ret}"
    else : > "$log"; fi
    grep -E "^Desktop|^Mouse: pointer|^display: frame |^desktop: clock " "$log" | head -n 12 | sed 's/^/      /'
    first=$(sed -nE 's/^desktop: clock (.*)$/\1/p' "$log" | head -n 1)
    if grep -qxF "Desktop: shown on $mode (scale $pct %): the wallpaper with the M, the taskbar, the clock $first; Ctrl+Alt+T opens the Console window (test=desktop, 1.3 stage 4b)" "$log" &&
       grep -qE "^Desktop: slot 506: background cache at 0xfffffd0080000000 \([0-9]+ pages of free RAM, pitch $((w * ${mode##*x} / 8))\), [0-9]+ page tables; " "$log" &&
       grep -qE "^Desktop: slot 506 now: [0-9]+ page tables, [0-9]+ pages mapped \(walked\)$" "$log"; then
        pass "[1.3] $label: Desktop: shown on $mode (scale $pct %) with its first clock; the background cached in slot 506 at 0xfffffd0080000000; slot 506 walked"
    else
        fail "[1.3] $label: no Desktop: shown line with the first logged clock, no background cache line, or no slot 506 walk line (see $log)"
    fi
    if grep -qE "^SCREEN 1 size=${w}x${h} differ=0 " <<< "$DT_OUT"; then
        pass "[1.3] $label: the desktop at its first frame (the wallpaper with the M at the splash's place, the taskbar, the clock as logged) equals tests/desktop_ref.py's rendering pixel for pixel"
    else
        fail "[1.3] $label: the desktop's first frame differs from tests/desktop_ref.py's rendering ($(grep -E '^(SCREEN 1|MARKER|qmp_desktop)' <<< "$DT_OUT" | tr '\n' ' '))"
    fi
    if grep -qE "^PACKETS sent=([0-9]+) exact=\1$" <<< "$DT_OUT" && grep -qE "^mouse: packet 5: .* at \(0, 0\)$" "$log" &&
       grep -qE "^SCREEN 2 size=${w}x${h} differ=0 " <<< "$DT_OUT"; then
        pass "[1.3] $label: the pointer parked at (0, 0), then moved to (127, 100): every packet exact, the screen (the pointer on the desktop) equals the reference pixel for pixel"
    else
        fail "[1.3] $label: a packet not as predicted, not parked at (0, 0), or the pointer's screen at (127, 100) differs ($(grep -E '^(PACKETS|SCREEN 2|MISMATCH|qmp_desktop)' <<< "$DT_OUT" | head -n 3 | tr '\n' ' '))"
    fi
    if grep -qE "^SCREEN 3 size=${w}x${h} differ=0 " <<< "$DT_OUT"; then
        pass "[1.3] $label: the pointer moved over the taskbar's clock to ($px, $py): the screen equals the reference pixel for pixel (its earlier place shows the desktop again)"
    else
        fail "[1.3] $label: the pointer's screen at ($px, $py) differs ($(grep -E '^(SCREEN 3|qmp_desktop)' <<< "$DT_OUT" | tr '\n' ' '))"
    fi
    # 1.6 stage 2 (CHANGED): x first (it opens nothing), then Ctrl+Alt+T: one
    # opened line, the window opened only after the shortcut's line.
    if [ "$(grep -cE "^Desktop: (Ctrl\+Alt\+T|a key) opened the Console window" "$log")" -eq 1 ] &&
       grep -qxF "Desktop: Ctrl+Alt+T opened the Console window" "$log" &&
       awk '$0 == "desktop: shortcut Ctrl+Alt+T" { s = 1 } /^desktop: open Console at / { o = 1; if (!s) bad = 1 }
            END { exit !(s && o && !bad) }' "$log" &&
       grep -qxF "madire> echo desktop-key-ok" "$log" && grep -qxF "desktop-key-ok" "$log" &&
       ! grep -qE "^madire> (x|t)|PANIC|events dropped|FAILED|MISMATCH" "$log"; then
        pass "[1.3] $label: x opens nothing and is not typed; Ctrl+Alt+T opens the Console window, where the console opens (madire> echo desktop-key-ok, no x, no t); no FAILED line, panic or dropped key"
    else
        fail "[1.3] $label: the key did not open the Console window, was typed, or a FAILED line, panic or dropped key (see $log)"
    fi
    pt=$(python3 "$(dirname "$0")/pagetables.py" "$log" --label "desktop-$name")
    sed 's/^/      /' <<< "$pt"
    if grep -qE "^PAGETABLES_RESULT label=desktop-$name computed=([0-9]+) logged=\1 .* MATCH$" <<< "$pt" &&
       grep -qE "^PAGETABLES_DESKTOP label=desktop-$name cache=present computed=([0-9]+/[0-9]+) logged=\1 MATCH$" <<< "$pt"; then
        pass "[1.3] $label: tests/pagetables.py models slot 506 with the background cache: its tables and pages equal the kernel's walk, the cache's tables as logged"
    else
        fail "[1.3] $label: tests/pagetables.py: $(grep -E '^PAGETABLES_(RESULT|DESKTOP)' <<< "$pt" | tr '\n' ' ')"
    fi
    # Boot 2: desktopnocache: the background drawn per damaged rectangle.
    log=$OUT/serial-desktop-$name-nocache.log
    desktop_iso "$name-nocache" "test=desktop desktopnocache" "$extra"
    DT_OUT=""
    if [ -n "$DT_ISO" ]; then
        DT_UNTIL="" desktop_boot "$log" "$DT_ISO" "${w}x${h}" screen
    else : > "$log"; fi
    grep -E "^Desktop|^display: frame |^desktop: clock " "$log" | head -n 6 | sed 's/^/      /'
    if grep -qxF "Desktop: background not cached (test option desktopnocache): drawn per damaged rectangle" "$log" &&
       grep -qE "^SCREEN 1 size=${w}x${h} differ=0 " <<< "$DT_OUT" &&
       ! grep -qE "PANIC|FAILED|MISMATCH" "$log"; then
        pass "[1.3] $label, desktopnocache: the background not cached, drawn per damaged rectangle: the same screen as the reference pixel for pixel"
    else
        fail "[1.3] $label, desktopnocache: no 'not cached' line, a different screen, or a FAILED line or panic ($(grep -E '^(SCREEN 1|MARKER|qmp_desktop)' <<< "$DT_OUT" | tr '\n' ' '))"
    fi
    pt=$(python3 "$(dirname "$0")/pagetables.py" "$log" --label "desktop-$name-nocache")
    sed 's/^/      /' <<< "$pt"
    if grep -qE "^PAGETABLES_RESULT label=desktop-$name-nocache computed=([0-9]+) logged=\1 .* MATCH$" <<< "$pt" &&
       grep -qE "^PAGETABLES_DESKTOP label=desktop-$name-nocache cache=absent computed=([0-9]+/[0-9]+) logged=\1 MATCH$" <<< "$pt"; then
        pass "[1.3] $label, desktopnocache: tests/pagetables.py models slot 506 without the cache: its tables and pages equal the kernel's walk"
    else
        fail "[1.3] $label, desktopnocache: tests/pagetables.py: $(grep -E '^PAGETABLES_(RESULT|DESKTOP)' <<< "$pt" | tr '\n' ' ')"
    fi
}

# ---- 1.3 stage 4a: windows: the About window behind test=desktop desktopabout ----

# desktop_about_case <name> <mode WxHxD> <percent> <label> [a limine.conf
# line]: the window manager's 13 checks in one mode (two boots, both with
# desktoplog and mouselog). tests/qmp_desktop.py follows every packet and
# key with tests/desktop_ref.py's model of the window manager's rules (WM):
# its WSCREEN lines compare each screen with the desktop, the model's
# windows (with their logged About values, cut as ui_about.h says) and the
# pointer; its EVENTS line compares the kernel's window lines ("desktop:
# open|raise|focus|drag|close ...") with the model's, in order; its DRAG
# lines give where each drag asked to go and where the rules put it.
# Boot 1, the window surfaces (slot 506, after the cache): the first frame,
# a drag by the title bar, a drag that asks to go under the taskbar and
# past the left edge (clamped), hover, press and release on the close
# button. Boot 2, desktopnosurface (every window painted on exposure): the
# first frame, a drag, a click on the desktop (no window focused) and on
# the window (focused again), a key that does nothing, Esc, then a key
# back to the console (since stage 4b: a key that opens the Console
# window; since 1.6 stage 2: Ctrl+Alt+T; tests/qmp_desktop.py's model follows it, so the EVENTS line
# includes its lines).
desktop_about_case() {
    local name=$1 mode=$2 pct=$3 label=$4 extra=${5:-} log w h s mb ok d1 d2 pt
    local ax ay gx gy ww wh bar left right
    w=${mode%%x*}; h=${mode#*x}; h=${h%%x*}; s=$((pct / 25))
    # Boot 1: surfaces.
    log=$OUT/serial-desktop-about-$name.log
    desktop_iso "about-$name" "test=desktop desktopabout desktoplog mouselog" "$extra"
    DT_OUT=""
    if [ -n "$DT_ISO" ]; then
        DT_UNTIL="" desktop_boot "$log" "$DT_ISO" "${w}x${h}" wshot rel:-1000,-1000 to:title drag:-120,-60 wshot \
            to:title@About drag:2000,1000 wshot to:title@About drag:-400,0 to:close wshot press wshot release wshot --about
    else : > "$log"; fi
    grep -E "^Desktop|^desktop: (about|open|drag|close|focus)" "$log" | head -n 24 | sed 's/^/      /'
    mb=$(sed -nE 's/^Memory: [0-9]+ MB detected, ([0-9]+) MB usable below 4 GiB, .*/\1/p' "$log" | head -n 1)
    if grep -qxF "Desktop: the About window opened at start (test option desktopabout; stage 5's menus open it)" "$log" &&
       grep -qxF "desktop: about Version: $VERSION" "$log" && grep -qE "^desktop: about Boot loader: Limine" "$log" &&
       grep -qxF "desktop: about Display: $mode" "$log" && [ -n "$mb" ] && grep -qxF "desktop: about Memory: $mb MB" "$log" &&
       grep -qxF "desktop: about Mode: Live (memory only)" "$log"; then
        pass "[1.3] $label: the About window opened at start (desktopabout); its values logged in full: Version $VERSION, Boot loader Limine's name, Display $mode, Memory $mb MB (the boot's usable MB), Mode Live (memory only)"
    else
        fail "[1.3] $label: no 'About window opened at start' line, or an About value not as expected (see $log)"
    fi
    pt=$(python3 "$(dirname "$0")/pagetables.py" "$log" --label "desktop-about-$name")
    grep -E "window surface|PAGETABLES_SURFACES" <<< "$pt" | sed 's/^/      /'
    # 1.6a R4-2 (CHANGED: Files' surface, the owner's option (a)): Console, Files, then About.
    # 1.6a R4-2c (CHANGED): About's surface is the screen's width by the work
    # area above the floating taskbar (dock_work_h: the screen less 14 dp
    # and 58 dp; was less the 40 dp bar).
    # 1.6a S4c-2 (CHANGED): Settings' surface is planned last, where the share has room.
    if grep -qE "^Desktop: slot 506: window surface Console at 0xfffffd00[0-9a-f]{8} \([0-9]+ pages of free RAM, [0-9]+x[0-9]+, pitch [0-9]+\), [0-9]+ page tables; " "$log" &&
       grep -qE "^Desktop: slot 506: window surface About at 0xfffffd00[0-9a-f]{8} \([0-9]+ pages of free RAM, ${w}x$(( h - (14 * s + 2) / 4 - (58 * s + 2) / 4 )), pitch [0-9]+\), [0-9]+ page tables; " "$log" &&
       grep -qE "^PAGETABLES_SURFACES label=desktop-about-$name cache=present surfaces=Console,Files,About,Settings computed=([0-9]+/[0-9]+) logged=\1 MATCH$" <<< "$pt"; then
        pass "[1.3] $label: the window surfaces (Console, then Files since 1.6a R4-2, then About: the screen's width by the area above the taskbar, resizable since 1.5 stage 9; then Settings since 1.6a S4c-2) in slot 506 right after the background cache, under the share; tests/pagetables.py models them: tables and pages equal the kernel's walk"
    else
        fail "[1.3] $label: window surface lines or tests/pagetables.py's model: $(grep -E '^PAGETABLES_SURFACES' <<< "$pt")"
    fi
    if grep -qE "^WSCREEN 1 size=${w}x${h} differ=0 " <<< "$DT_OUT"; then
        pass "[1.3] $label: the About window's first frame (active, centred above the taskbar, from its surface) equals tests/desktop_ref.py's rendering pixel for pixel"
    else
        fail "[1.3] $label: the About window's first frame differs ($(grep -E '^(WSCREEN 1|qmp_desktop)' <<< "$DT_OUT" | tr '\n' ' '))"
    fi
    d1=$(sed -nE 's/^DRAG 1 asked \((-?[0-9]+), (-?[0-9]+)\) got \(\1, \2\) ([0-9]+x[0-9]+) .*/\1, \2) \3/p' <<< "$DT_OUT")
    if [ -n "$d1" ] && grep -qxF "desktop: drag About to ($d1" "$log" && grep -qE "^WSCREEN 2 size=${w}x${h} differ=0 " <<< "$DT_OUT"; then
        pass "[1.3] $label: a drag by the title bar moves the window 1:1 (logged as predicted: to ($d1); the screen equals the reference pixel for pixel"
    else
        fail "[1.3] $label: the drag by the title bar: $(grep -E '^(DRAG 1|WSCREEN 2|qmp_desktop)' <<< "$DT_OUT" | tr '\n' ' ')"
    fi
    d2=$(sed -nE 's/^DRAG 2 asked \((-?[0-9]+), (-?[0-9]+)\) got \((-?[0-9]+), (-?[0-9]+)\) ([0-9]+)x([0-9]+) bar ([0-9]+) left (-?[0-9]+)$/\1 \2 \3 \4 \5 \6 \7 \8/p' <<< "$DT_OUT")
    ok=0
    if [ -n "$d2" ]; then
        read -r ax ay gx gy ww wh bar left <<< "$d2"
        # 1.5 stage 8: the right edge (the title-bar buttons leave no title
        # point far enough right to reach the left clamp; test_place_clamp
        # keeps the left one): 48 dp of the window on the screen at the right.
        right=$((w - (48 * s + 2) / 4))
        if [ $((ay + wh)) -gt "$bar" ] && [ $((gy + wh)) -eq "$bar" ] && [ "$ax" -gt "$right" ] && [ "$gx" -eq "$right" ] &&
           grep -qxF "desktop: drag About to ($gx, $gy) ${ww}x${wh}" "$log" &&
           grep -qE "^WSCREEN 3 size=${w}x${h} differ=0 " <<< "$DT_OUT"; then
            ok=1
        fi
    fi
    if [ "$ok" = 1 ]; then
        pass "[1.3] $label: a drag that asks to go under the taskbar and past the right edge is clamped (its bottom on the taskbar's top, 48 dp left on the screen; logged as predicted: ($gx, $gy)); the screen equals the reference"
    else
        fail "[1.3] $label: the clamped drag: $(grep -E '^(DRAG 2|WSCREEN 3|qmp_desktop)' <<< "$DT_OUT" | tr '\n' ' ')"
    fi
    if grep -qxF "desktop: close button of About: hover" "$log" && grep -qE "^WSCREEN 4 size=${w}x${h} differ=0 " <<< "$DT_OUT"; then
        pass "[1.3] $label: the pointer on the close button: hover (logged), filled in danger; the screen equals the reference pixel for pixel"
    else
        fail "[1.3] $label: the close button's hover: $(grep -E '^(WSCREEN 4|qmp_desktop)' <<< "$DT_OUT" | tr '\n' ' ')"
    fi
    if grep -qxF "desktop: close button of About: pressed" "$log" && grep -qE "^WSCREEN 5 size=${w}x${h} differ=0 " <<< "$DT_OUT"; then
        pass "[1.3] $label: the left button pressed on the close button: pressed (logged), filled in danger.pressed; the screen equals the reference pixel for pixel"
    else
        fail "[1.3] $label: the close button pressed: $(grep -E '^(WSCREEN 5|qmp_desktop)' <<< "$DT_OUT" | tr '\n' ' ')"
    fi
    if grep -qxF "desktop: close About (the close button)" "$log" && grep -qE "^WSCREEN 6 size=${w}x${h} differ=0 " <<< "$DT_OUT" &&
       grep -qE "^EVENTS predicted=([0-9]+) logged=\1 same=yes$" <<< "$DT_OUT" && grep -qE "^PACKETS sent=([0-9]+) exact=\1$" <<< "$DT_OUT" &&
       ! grep -qE "PANIC|FAILED|events dropped|bytes dropped|MISMATCH" "$log"; then
        pass "[1.3] $label: released on the close button: the window closes (logged), the screen back to the plain desktop with the pointer, pixel for pixel; every window line as the model predicts, every packet exact; no panic, FAILED line or drop"
    else
        fail "[1.3] $label: the close: $(grep -E '^(WSCREEN 6|EVENTS|PACKETS|qmp_desktop)' <<< "$DT_OUT" | tr '\n' ' ')"
    fi
    # Boot 2: desktopnosurface: every window painted on exposure (A1).
    log=$OUT/serial-desktop-about-$name-nosurface.log
    desktop_iso "about-$name-nosurface" "test=desktop desktopabout desktopnosurface desktoplog mouselog" "$extra"
    DT_OUT=""
    if [ -n "$DT_ISO" ]; then
        DT_UNTIL="desktop-about-ok" desktop_boot "$log" "$DT_ISO" "${w}x${h}" wshot rel:-1000,-1000 to:title \
            drag:-100,-50 wshot to:desktop press release wshot to:body press release wshot key:a esc wshot \
            "type:{ctrl+alt+t}{wait:1}echo desktop-about-ok{ret}" --about
    else : > "$log"; fi
    grep -E "^Desktop|^desktop: (open|drag|close|focus)" "$log" | head -n 20 | sed 's/^/      /'
    pt=$(python3 "$(dirname "$0")/pagetables.py" "$log" --label "desktop-about-$name-nosurface")
    grep -E "PAGETABLES_SURFACES" <<< "$pt" | sed 's/^/      /'
    if grep -qxF "Desktop: window Console drawn on exposure (test option desktopnosurface)" "$log" &&
       grep -qxF "Desktop: window About drawn on exposure (test option desktopnosurface)" "$log" &&
       grep -qE "^PAGETABLES_SURFACES label=desktop-about-$name-nosurface cache=present surfaces=none computed=([0-9]+/[0-9]+) logged=\1 MATCH$" <<< "$pt" &&
       grep -qE "^WSCREEN 1 size=${w}x${h} differ=0 " <<< "$DT_OUT"; then
        pass "[1.3] $label, desktopnosurface: no window surface (slot 506 modelled without them); the About window painted on exposure: its first frame equals the reference pixel for pixel (as with its surface)"
    else
        fail "[1.3] $label, desktopnosurface: no 'drawn on exposure' lines, slot 506 not as modelled, or the first frame differs ($(grep -E '^(WSCREEN 1|qmp_desktop)' <<< "$DT_OUT" | tr '\n' ' ') $(grep -E '^PAGETABLES_SURFACES' <<< "$pt"))"
    fi
    d1=$(sed -nE 's/^DRAG 1 asked \((-?[0-9]+), (-?[0-9]+)\) got \(\1, \2\) ([0-9]+x[0-9]+) .*/\1, \2) \3/p' <<< "$DT_OUT")
    if [ -n "$d1" ] && grep -qxF "desktop: drag About to ($d1" "$log" && grep -qE "^WSCREEN 2 size=${w}x${h} differ=0 " <<< "$DT_OUT"; then
        pass "[1.3] $label, desktopnosurface: a drag by the title bar (the damaged rectangles painted on exposure; logged as predicted: to ($d1); the screen equals the reference pixel for pixel"
    else
        fail "[1.3] $label, desktopnosurface: the drag: $(grep -E '^(DRAG 1|WSCREEN 2|qmp_desktop)' <<< "$DT_OUT" | tr '\n' ' ')"
    fi
    if grep -qxF "desktop: focus none" "$log" && grep -qE "^WSCREEN 3 size=${w}x${h} differ=0 " <<< "$DT_OUT" &&
       [ "$(grep -cxF "desktop: focus About" "$log")" -ge 2 ] && grep -qE "^WSCREEN 4 size=${w}x${h} differ=0 " <<< "$DT_OUT"; then
        pass "[1.3] $label, desktopnosurface: a click on the desktop leaves no window focused (the window inactive: its edge and title), a click on the window focuses it again (active); both screens equal the reference pixel for pixel"
    else
        fail "[1.3] $label, desktopnosurface: focus by clicks: $(grep -E '^(WSCREEN 3|WSCREEN 4|qmp_desktop)' <<< "$DT_OUT" | tr '\n' ' ')"
    fi
    if grep -qxF "desktop: close About (Esc)" "$log" &&
       ! sed -n '1,/^desktop: close About (Esc)$/p' "$log" | grep -qE "^Desktop: (Ctrl\+Alt\+T|a key) opened the Console window" &&
       grep -qE "^WSCREEN 5 size=${w}x${h} differ=0 " <<< "$DT_OUT" && grep -qE "^EVENTS predicted=([0-9]+) logged=\1 same=yes$" <<< "$DT_OUT"; then
        pass "[1.3] $label, desktopnosurface: with the About window focused a key (a) does nothing and Esc closes it (logged); the screen back to the plain desktop, pixel for pixel; every window line as the model predicts"
    else
        fail "[1.3] $label, desktopnosurface: the keys with the window focused: $(grep -E '^(WSCREEN 5|EVENTS|qmp_desktop)' <<< "$DT_OUT" | tr '\n' ' ')"
    fi
    if grep -qxF "Desktop: Ctrl+Alt+T opened the Console window" "$log" &&
       grep -qxF "madire> echo desktop-about-ok" "$log" && grep -qxF "desktop-about-ok" "$log" &&
       ! grep -qE "^madire> (a|x|t)|PANIC|FAILED|events dropped|bytes dropped|MISMATCH" "$log" &&
       grep -qE "^PACKETS sent=([0-9]+) exact=\1$" <<< "$DT_OUT"; then
        pass "[1.3] $label, desktopnosurface: with no window focused Ctrl+Alt+T opens the Console window, not typed (stage 4b; Ctrl+Alt+T since 1.6 stage 2); no panic, FAILED line or drop; every packet exact"
    else
        fail "[1.3] $label, desktopnosurface: the key that opens the Console window, or a panic, FAILED line or drop (see $log)"
    fi
}

# ---- 1.3 stage 4b: the Console window behind test=desktop ----

# desktop_console_case <name> <mode WxHxD> <percent> <label> [a limine.conf
# line]: the Console window's 7 checks in one mode (two boots, both with
# desktopabout, desktoplog and mouselog). tests/qmp_desktop.py's model
# (tests/desktop_ref.py's WM) follows every packet and key: with no window
# focused Ctrl+Alt+T (a key before 1.6 stage 2) opens the Console window
# and is not typed, with it focused
# the console takes the key, with the About window focused keys do
# nothing. Each WSCREEN compares the screen with the desktop, the model's
# windows and the pointer, the Console window drawn from the kernel's cell
# grid (vga_shadow, saved over QMP at the same stop: --shadow); its GRID
# line gives the grid's CRC and rows 0 and 24. The commands typed in the
# window are checked against the same lines as on the full-screen console
# (version and uname -a as [0.5] and [0.9.1] read them, echo). Boot 1, the
# window surfaces: a click on the desktop (no window focused), Ctrl+Alt+T opens
# the Console window, three commands, help and Shift+PgUp (scrolled back:
# row 0 is the logged top line), its close button hides it, a click on the
# desktop and Ctrl+Alt+T show it again (the same grid), the Console window
# dragged aside, a click on the About window's title bar (keys do nothing
# there), a click on the Console window's body (keys go to the console
# again). Boot 2, desktopnosurface (both windows painted on exposure): the
# same without help and Shift+PgUp.
desktop_console_case() {
    local name=$1 mode=$2 pct=$3 label=$4 extra=${5:-} log w h s cw ch shv shp top g2 g3 g4 g5
    w=${mode%%x*}; h=${mode#*x}; h=${h%%x*}; s=$((pct / 25))
    # The Console window: 80 x 25 cells of the scale's font, the edge, the title bar.
    case $s in 4) cw=8; ch=16 ;; 5) cw=10; ch=20 ;; 6) cw=12; ch=24 ;; *) cw=16; ch=32 ;; esac
    local ww=$((80 * cw + 2 * ((s + 2) / 4))) wh=$(( (32 * s + 2) / 4 + 25 * ch + (s + 2) / 4 ))
    shv=$(nm "$OUT/madire.elf" | awk '$3 == "vga_shadow" { print $1 }')
    shp=$(printf '0x%x' $(( 0x${shv:-0} - 0xffffffff80000000 )))
    # Boot 1: surfaces.
    log=$OUT/serial-desktop-console-$name.log
    desktop_iso "console-$name" "test=desktop desktopabout desktoplog mouselog" "$extra"
    DT_OUT=""
    if [ -n "$DT_ISO" ]; then
        DT_UNTIL="" desktop_boot "$log" "$DT_ISO" "${w}x${h}" ready rel:-1000,-1000 to:desktop press release "type:{ctrl+alt+t}" wshot \
            "type:version{ret}uname -a{ret}echo console-window-ok{ret}" "wait:console-window-ok" wshot \
            "type:help{ret}echo help-done{ret}" "wait:help-done" "type:{shift+pgup}{wait:2}" wshot \
            to:close press release wshot to:desktop press release "type:{ctrl+alt+t}" wshot \
            to:title drag:400,0 to:title@About press release "type:a{wait:1}" wshot \
            to:body@Console press release "type:echo focus-ok{ret}" "wait:focus-ok" wshot \
            --about --shadow "$shp"
    else : > "$log"; fi
    grep -E "^Desktop|^desktop: (open|close|focus|raise)|^console: scrolled" "$log" | head -n 24 | sed 's/^/      /'
    grep -E "^GRID " <<< "$DT_OUT" | sed 's/^/      /'
    if grep -qE "^Desktop: shown on $mode \(scale $pct %\): .*; Ctrl\+Alt\+T opens the Console window \(test=desktop, 1\.3 stage 4b\)$" "$log" &&
       grep -qxF "Desktop: Ctrl+Alt+T opened the Console window" "$log" &&
       grep -qE "^desktop: open Console at \(-?[0-9]+, -?[0-9]+\) ${ww}x${wh}$" "$log" && grep -qxF "desktop: focus Console" "$log" &&
       ! grep -qE "^madire> (x|t)" "$log" && grep -qE "^WSCREEN 1 size=${w}x${h} differ=0 " <<< "$DT_OUT"; then
        pass "[1.3] $label: with no window focused Ctrl+Alt+T opens the Console window (${ww}x${wh}: the 80x25 grid at $pct %), focused, the key not typed; its first frame (over the inactive About window) equals the reference drawn from vga_shadow pixel for pixel"
    else
        fail "[1.3] $label: the key did not open the Console window as predicted, was typed, or its first frame differs ($(grep -E '^(WSCREEN 1|qmp_desktop)' <<< "$DT_OUT" | tr '\n' ' '))"
    fi
    if grep -A1 -xF "madire> version" "$log" | grep -qE "^Madire OS v$VRE \(64-bit x86-64, Multiboot 1\)$" &&
       grep -A1 -xF "madire> uname -a" "$log" | grep -qE "^Madire OS madire $VRE x86_64$" &&
       grep -A1 -xF "madire> echo console-window-ok" "$log" | grep -qxF "console-window-ok" &&
       grep -qE "^WSCREEN 2 size=${w}x${h} differ=0 " <<< "$DT_OUT"; then
        pass "[1.3] $label: version, uname -a and echo typed in the Console window give the same serial lines as on the full-screen console; the window's screen equals the reference pixel for pixel"
    else
        fail "[1.3] $label: a command in the Console window not as on the full-screen console, or its screen differs ($(grep -E '^(WSCREEN 2|qmp_desktop)' <<< "$DT_OUT" | tr '\n' ' '))"
    fi
    top=$(sed -nE "s/^console: scrolled back: line [0-9]+ of [0-9]+, top '(.*)'$/\1/p" "$log" | head -n 1)
    g2=$(sed -nE 's/^GRID 2 crc=([0-9a-f]+) .*/\1/p' <<< "$DT_OUT")
    g3=$(sed -nE 's/^GRID 3 crc=([0-9a-f]+) .*/\1/p' <<< "$DT_OUT")
    if [ -n "$top" ] && grep -qxF "GRID 3 crc=$g3 row0='$top' row24=$(sed -nE 's/^GRID 3 crc=[0-9a-f]+ row0=.* row24=(.*)$/\1/p' <<< "$DT_OUT")" <<< "$DT_OUT" &&
       [ -n "$g2" ] && [ "$g2" != "$g3" ] && grep -qE "^WSCREEN 3 size=${w}x${h} differ=0 " <<< "$DT_OUT"; then
        pass "[1.3] $label: Shift+PgUp in the Console window scrolls back (logged; row 0 of the grid is the logged top line '$top'); the window shows it, equal to the reference pixel for pixel"
    else
        fail "[1.3] $label: Shift+PgUp in the Console window: no scrolled-back line, row 0 not its top line, or the screen differs ($(grep -E '^(WSCREEN 3|GRID 3|qmp_desktop)' <<< "$DT_OUT" | tr '\n' ' '))"
    fi
    g4=$(sed -nE 's/^GRID 4 crc=([0-9a-f]+) .*/\1/p' <<< "$DT_OUT")
    g5=$(sed -nE 's/^GRID 5 crc=([0-9a-f]+) .*/\1/p' <<< "$DT_OUT")
    if grep -qxF "desktop: close Console (the close button)" "$log" && grep -qE "^WSCREEN 4 size=${w}x${h} differ=0 " <<< "$DT_OUT" &&
       [ "$(grep -cxF "Desktop: Ctrl+Alt+T opened the Console window" "$log")" -eq 1 ] &&
       [ "$(grep -cxF "Desktop: Ctrl+Alt+T showed the Console window" "$log")" -eq 1 ] &&
       [ -n "$g5" ] && [ "$g5" = "$g3" ] && [ -z "$g4" ] && ! grep -qE "^madire> (t|.*y$)" "$log" &&
       grep -qE "^WSCREEN 5 size=${w}x${h} differ=0 " <<< "$DT_OUT"; then
        pass "[1.3] $label: the close button hides the Console window (the About window alone, pixel for pixel); after a click on the desktop Ctrl+Alt+T shows it again, not typed, with the same grid and cursor (CRC $g5), pixel for pixel"
    else
        fail "[1.3] $label: hiding and showing the Console window again: $(grep -E '^(WSCREEN 4|WSCREEN 5|GRID 5|qmp_desktop)' <<< "$DT_OUT" | tr '\n' ' ')"
    fi
    if grep -qE "^WSCREEN 6 size=${w}x${h} differ=0 " <<< "$DT_OUT" && grep -qE "^WSCREEN 7 size=${w}x${h} differ=0 " <<< "$DT_OUT" &&
       grep -qxF "madire> echo focus-ok" "$log" && grep -qxF "focus-ok" "$log" && ! grep -qE "^madire> a" "$log" &&
       grep -qE "^EVENTS predicted=([0-9]+) logged=\1 same=yes$" <<< "$DT_OUT" && grep -qE "^PACKETS sent=([0-9]+) exact=\1$" <<< "$DT_OUT" &&
       ! grep -qE "PANIC|FAILED|events dropped|bytes dropped|MISMATCH" "$log"; then
        pass "[1.3] $label: focus moves by clicks between the Console and About windows and keys go only to the focused one (a with About focused: nothing; echo focus-ok in the Console window); both screens pixel for pixel; every window line and packet as predicted; no panic, FAILED line or drop"
    else
        fail "[1.3] $label: focus between the Console and About windows: $(grep -E '^(WSCREEN 6|WSCREEN 7|EVENTS|PACKETS|qmp_desktop)' <<< "$DT_OUT" | tr '\n' ' ')"
    fi
    # Boot 2: desktopnosurface: both windows painted on exposure (A1).
    log=$OUT/serial-desktop-console-$name-nosurface.log
    desktop_iso "console-$name-nosurface" "test=desktop desktopabout desktopnosurface desktoplog mouselog" "$extra"
    DT_OUT=""
    if [ -n "$DT_ISO" ]; then
        DT_UNTIL="" desktop_boot "$log" "$DT_ISO" "${w}x${h}" ready rel:-1000,-1000 to:desktop press release "type:{ctrl+alt+t}" wshot \
            "type:version{ret}echo console-window-ok{ret}" "wait:console-window-ok" wshot \
            to:close press release wshot to:desktop press release "type:{ctrl+alt+t}" wshot \
            to:title drag:400,0 to:title@About press release "type:a{wait:1}" wshot \
            to:body@Console press release "type:echo focus-ok{ret}" "wait:focus-ok" wshot \
            --about --shadow "$shp"
    else : > "$log"; fi
    grep -E "^Desktop|^desktop: (open|close|focus|raise)" "$log" | head -n 20 | sed 's/^/      /'
    grep -E "^GRID " <<< "$DT_OUT" | sed 's/^/      /'
    if grep -qxF "Desktop: window Console drawn on exposure (test option desktopnosurface)" "$log" &&
       grep -qxF "Desktop: Ctrl+Alt+T opened the Console window" "$log" && ! grep -qE "^madire> (x|t)" "$log" &&
       grep -A1 -xF "madire> version" "$log" | grep -qE "^Madire OS v$VRE \(64-bit x86-64, Multiboot 1\)$" &&
       grep -A1 -xF "madire> echo console-window-ok" "$log" | grep -qxF "console-window-ok" &&
       grep -qE "^WSCREEN 1 size=${w}x${h} differ=0 " <<< "$DT_OUT" && grep -qE "^WSCREEN 2 size=${w}x${h} differ=0 " <<< "$DT_OUT"; then
        pass "[1.3] $label, desktopnosurface: the Console window without a surface (painted from vga_shadow on exposure): Ctrl+Alt+T opens it, not typed; version and echo as on the full-screen console; both screens equal the reference pixel for pixel (as with its surface)"
    else
        fail "[1.3] $label, desktopnosurface: no 'drawn on exposure' line, the key or a command not as expected, or a screen differs ($(grep -E '^(WSCREEN 1|WSCREEN 2|qmp_desktop)' <<< "$DT_OUT" | tr '\n' ' '))"
    fi
    g2=$(sed -nE 's/^GRID 2 crc=([0-9a-f]+) .*/\1/p' <<< "$DT_OUT")
    g4=$(sed -nE 's/^GRID 4 crc=([0-9a-f]+) .*/\1/p' <<< "$DT_OUT")
    if grep -qE "^WSCREEN 3 size=${w}x${h} differ=0 " <<< "$DT_OUT" && grep -qE "^WSCREEN 4 size=${w}x${h} differ=0 " <<< "$DT_OUT" &&
       [ -n "$g4" ] && [ "$g4" = "$g2" ] && grep -qE "^WSCREEN 5 size=${w}x${h} differ=0 " <<< "$DT_OUT" &&
       grep -qE "^WSCREEN 6 size=${w}x${h} differ=0 " <<< "$DT_OUT" && grep -qxF "focus-ok" "$log" && ! grep -qE "^madire> (a|.*y$)" "$log" &&
       grep -qE "^EVENTS predicted=([0-9]+) logged=\1 same=yes$" <<< "$DT_OUT" && grep -qE "^PACKETS sent=([0-9]+) exact=\1$" <<< "$DT_OUT" &&
       ! grep -qE "PANIC|FAILED|events dropped|bytes dropped|MISMATCH" "$log"; then
        pass "[1.3] $label, desktopnosurface: hidden and shown again with the same grid (CRC $g4), focus moved by clicks, keys only to the focused window; every screen pixel for pixel; every window line and packet as predicted; no panic, FAILED line or drop"
    else
        fail "[1.3] $label, desktopnosurface: hide, show and focus: $(grep -E '^(WSCREEN [3-6]|GRID 4|EVENTS|PACKETS|qmp_desktop)' <<< "$DT_OUT" | tr '\n' ' ')"
    fi
}

# ---- 1.5 stage 6: a boot that powers itself off ----

# power_boot <log> <seconds> <keys> <marker> <qemu args...>: QEMU with two
# QMP monitors: tests/qmp_keys.py types <keys> on one once "System ready."
# is in the log (no --done: the guest may power off before any end text);
# tests/qmp_power.py watches the other for QEMU's SHUTDOWN event and times
# it from the first log line equal to <marker>. QEMU runs until it exits by
# itself or <seconds> pass. Sets POWER_RC (QEMU's status through timeout: 0
# when it exited by itself, 124 at the time limit), POWER_OUT (qmp_power.py's
# POWER line), POWER_EVENT (e.g. SHUTDOWN:guest-shutdown, or none) and
# POWER_MS (the marker to the event in ms, or none); prints the injector's
# output, the POWER line and BOOT_SECONDS.
power_boot() {
    local log=$1 secs=$2 keys=$3 marker=$4 ksock=$OUT/qmp-pkeys.sock esock=$OUT/qmp-pevents.sock t0 qpid wpid out
    shift 4
    rm -f "$log" "$ksock" "$esock" "${log%.log}.power.txt"
    t0=$(date +%s%N)
    timeout "$secs" qemu-system-x86_64 -display none -no-reboot -serial file:"$log" \
        -qmp unix:"$ksock",server=on,wait=off -qmp unix:"$esock",server=on,wait=off "$@" >/dev/null 2>&1 &
    qpid=$!
    python3 "$QMPPOWER" "$esock" "$log" "$marker" --timeout "$secs" > "${log%.log}.power.txt" 2>&1 &
    wpid=$!
    out=$(python3 "$QMPKEYS" "$ksock" "$log" "System ready." --text "$keys" --gap 0.05 2>&1)
    echo "$out" | sed 's/^/      /'
    case "$out" in *ERROR*) fail "[1.5] key injection into ${log##*/}" ;; esac
    wait "$qpid"
    POWER_RC=$?
    wait "$wpid"
    POWER_OUT=$(cat "${log%.log}.power.txt" 2>/dev/null)
    POWER_EVENT=$(sed -nE 's/^POWER .* event=([^ ]+) .*/\1/p' <<< "$POWER_OUT")
    POWER_MS=$(sed -nE 's/^POWER .* after_ms=([^ ]+) .*/\1/p' <<< "$POWER_OUT")
    echo "      ${POWER_OUT:-no POWER line}; QEMU status $POWER_RC"
    [ -f "$log" ] || : > "$log"
    boot_seconds "$log" "$t0"
}

# ---- 1.3 stage 5: the menus, the Restart dialog (1.5: the power dialog) and the Super key ----

# desktop_boot_end <log> <iso> <WxH> <qmp_desktop.py steps...>: as
# desktop_boot, for a boot that ends by itself (the Restart dialog's
# Restart: QEMU -no-reboot exits on the reset); after qmp_desktop.py it
# waits up to 20 s for QEMU to exit. DT_EXITED is yes if it did, no if it
# had to be stopped.
desktop_boot_end() {
    local log=$1 iso=$2 size=$3 sock=$OUT/qmp-desktop.sock t0 qpid k
    shift 3
    rm -f "$log" "$sock"
    t0=$(date +%s%N)
    # 1.4 stage 12: DT_DISK (and -boot d with it) as desktop_boot's.
    # 1.6a S4c-2: DT_DISKLOG (with DT_DISK), a file that exists: QEMU's
    # blklogwrites driver logs every disk write into it, in order
    # (tests/disklog_cut.py reads it).
    local drive="file=${DT_DISK:-},format=raw"
    [ -z "${DT_DISKLOG:-}" ] ||
        drive="driver=blklogwrites,file.driver=file,file.filename=${DT_DISK:-},log.driver=file,log.filename=$DT_DISKLOG"
    timeout 240 qemu-system-x86_64 -S -display none -no-reboot -serial file:"$log" \
        -qmp unix:"$sock",server=on,wait=off -m 128M -cdrom "$iso" ${DT_DISK:+-boot d} \
        ${DT_DISK:+-drive "$drive",if=none,id=dt-disk -device ich9-ahci,id=dt-ahci,addr=0x5} \
        ${DT_DISK:+-device ide-hd,drive=dt-disk,bus=dt-ahci.0} >/dev/null 2>&1 &
    qpid=$!
    DT_OUT=$(DESKTOP_FONT=$(dt_font) python3 "$QMPDESKTOP" "$sock" "$log" "$@" --size "$size" --timeout 200 2>&1)
    grep -v '^MISMATCH ' <<< "$DT_OUT" | sed 's/^/      /'
    grep '^MISMATCH ' <<< "$DT_OUT" | head -n 5 | sed 's/^/      /'
    echo "$DT_OUT" > "${log%.log}.desktop.txt"
    DT_EXITED=no
    DT_TAIL=$(date +%s%N)               # 1.6a S4c-2 (V3): then the ms from the last step's end to QEMU's own end
    for k in $(seq 1 40); do
        if ! kill -0 "$qpid" 2>/dev/null; then DT_EXITED=yes; break; fi
        sleep 0.5
    done
    DT_TAIL=$(( ($(date +%s%N) - DT_TAIL) / 1000000 ))
    echo "      QEMU exited by itself: $DT_EXITED"
    kill "$qpid" 2>/dev/null
    wait "$qpid" 2>/dev/null
    [ -f "$log" ] || : > "$log"
    boot_seconds "$log" "$t0"
}

# desktop_menu_case <name> <mode WxHxD> <percent> <label> [a limine.conf
# line]: the menus' 18 checks in one mode (three boots). tests/qmp_desktop.py's
# model (tests/desktop_ref.py's Menus before its WM) follows every packet and
# key; each WSCREEN compares the screen with the desktop, the M button's
# state, an open menu, the dialog, the windows (the Console window from
# vga_shadow) and the pointer; its EVENTS and MENUS lines compare the
# kernel's window and menu lines with the model's, in order.
# Boot 1, the mouse (test=desktop desktoplog mouselog): the M button on hover
# and pressed, the M menu opened by a click (no row selected), About hovered
# and chosen (the About window opens), the M menu's Console (the Console
# window opens, focused, and the console starts), a click on the desktop
# (no window focused), the right-click menu on the desktop and Esc, its two
# rows (About Madire OS raises and focuses the About window, Open Console
# the Console window), the M menu closed by a click outside (the click does
# nothing else), Restart then Cancel (the Console window still takes keys),
# Restart then Restart (the reset path; QEMU -no-reboot exits by itself).
# 1.5 stage 6: the M menu's row Restart is Power... and the dialog the power
# dialog (Cancel, Restart, Shut down; its desktoplog lines "desktop: dialog
# Power ..."); the steps and checks above use them, Restart's path unchanged.
# Boot 2, the decision 20 key session (the same options; no mouse packet):
# the Super key (meta_l) opens the M menu with About selected and the
# focus ring; Down, Down, Up; Esc; meta_l twice (open, close); with the
# Console window focused and "ech" typed, meta_l opens the M menu and Esc
# closes it, then "o key-line-ok" completes the line (nothing typed by the
# Super key, nothing in history); meta_l and Enter (About), meta_l, Down
# and Enter (Console, focused); meta_l, Up and Enter (Restart: the dialog,
# the ring on Cancel); meta_l with the dialog open changes nothing; Tab;
# Esc. Boot 3, no mouse (test=desktop test=mousefail=4 desktoplog mouselog:
# the mouse's start fails at step 4, so no pointer and no packet): meta_l,
# Enter (the About window opens), Esc (it closes).
# 1.5 stage 15e (CHANGED, docs/plans/1.5.md note (17)(d); the owner's
# decision, 2026-12-07: Windows 11's size): the M menu is the M panel,
# 640 dp wide and 720 dp tall or as tall as fits above the taskbar with
# 8 dp above and below (logged "menu M panel ..., 3 tiles"); its tiles
# Files, Console, About, then Power...; the Windows
# key selects the first tile (Files); the arrows move through the grid:
# boot 2's Down, Down, Up become Right, Down (Power...: the only row of
# tiles), Left, Left (Console again); Enter on About is Right, Right,
# Enter; Down and Enter on Console is Right, Enter; Up and Enter still
# reach Power... (Up from the first row); boot 3's Enter on About is Right,
# Right, Enter.
# 1.6a R4-3 (CHANGED, the owner's key rules on the R4-3 pre-code report):
# Up from the first row now reaches the search field, so boot 2 reaches
# Power... by Left from the first tile (it wraps); the pass text says so.
# The panel's size is Medium, 560 x 672 dp (below).
# 1.6a S4c-2 (CHANGED, docs/plans/1.6.md R-24): a fourth tile, Settings,
# after About ("4 tiles"); from Power... Left now selects Settings, so boot
# 2 takes Left three times to Console.
desktop_menu_case() {
    local name=$1 mode=$2 pct=$3 label=$4 extra=${5:-} log w h s shv shp ws ok i pw ph pmost
    w=${mode%%x*}; h=${mode#*x}; h=${h%%x*}; s=$((pct / 25))
    # 1.5 stage 15e: the M panel's size (ui_menu_panel_size).
    # 1.6a R4-3 (CHANGED, the owner's Q5'): the panel's default size is
    # Medium, 560 x 672 dp (was 640 x 720), fitted by the same rule below:
    # 560x512 at 800x600 and 560x672 at 1024x768.
    pw=$(( (560 * s + 2) / 4 )); ph=$(( (672 * s + 2) / 4 ))
    # 1.6a R4-2c (CHANGED): the panel fits above the floating taskbar's
    # work area (dock_work_h: the screen less the bar's 14 dp gap and its
    # 58 dp height; was the 40 dp bar): 640x512 at 800x600 (was 640x544) and
    # 640x680 at 1024x768 (was 640x712); the same rule, 8 dp above and below.
    pmost=$(( h - (14 * s + 2) / 4 - (58 * s + 2) / 4 - 2 * ((8 * s + 2) / 4) ))
    [ "$ph" -gt "$pmost" ] && ph=$pmost
    shv=$(nm "$OUT/madire.elf" | awk '$3 == "vga_shadow" { print $1 }')
    shp=$(printf '0x%x' $(( 0x${shv:-0} - 0xffffffff80000000 )))
    ws() { grep -qE "^WSCREEN $1 size=${w}x${h} differ=0 " <<< "$DT_OUT"; }
    # Boot 1: the mouse.
    log=$OUT/serial-desktop-menus-$name.log
    desktop_iso "menus-$name" "test=desktop desktoplog mouselog" "$extra"
    DT_OUT=""; DT_EXITED=no
    if [ -n "$DT_ISO" ]; then
        desktop_boot_end "$log" "$DT_ISO" "${w}x${h}" ready rel:-1000,-1000 \
            to:m wshot press wshot release wshot "to:row@About" wshot click wshot \
            to:m click "to:row@Console" click "type:echo menu-console-ok{ret}" "wait:menu-console-ok" wshot \
            to:desktop press release rpress rrelease wshot "type:{esc}" wshot \
            rpress rrelease "to:row@About Madire OS" click wshot \
            to:desktop rpress rrelease "to:row@Open Console" click "type:echo open-console-ok{ret}" \
            "wait:open-console-ok" wshot \
            to:m click to:desktop press release wshot \
            to:m click "to:row@Power..." click wshot "to:btn@Cancel" wshot click wshot \
            "type:echo still-running{ret}" "wait:still-running" \
            to:m click "to:row@Power..." click "to:btn@Restart" press wshot release \
            "wait:Restart: keyboard controller reset (0xfe to port 0x64)" --shadow "$shp"
    else : > "$log"; fi
    grep -E "^Desktop|^desktop: (menu|dialog|M button|open|focus|raise|close)|^Restart:" "$log" | head -n 60 | sed 's/^/      /'
    if grep -qxF "desktop: M button: hover" "$log" && grep -qxF "desktop: M button: pressed" "$log" &&
       grep -qE "^desktop: menu M panel opened by the mouse at \([0-9]+, [0-9]+\) ${pw}x${ph}, 4 tiles$" "$log" &&
       ws 1 && ws 2 && ws 3; then
        pass "[1.3] $label: the M button on hover, pressed (a click), then the M menu opened by the mouse (no row selected, the M button open; 1.5 stage 15e: the M panel, since 1.6a R4-3 at Medium, 560 dp wide, 672 dp tall or as tall as fits, with its four app tiles, 1.6a S4c-2: Settings after About, logged); the three screens equal tests/desktop_ref.py's rendering pixel for pixel"
    else
        fail "[1.3] $label: the M button's states or the M menu opened by a click: $(grep -E '^(WSCREEN [1-3]|qmp_desktop)' <<< "$DT_OUT" | tr '\n' ' ')"
    fi
    if grep -qxF "desktop: menu M panel: About selected (the pointer)" "$log" && grep -qxF "desktop: menu M panel: About chosen" "$log" &&
       grep -qxF "desktop: menu M panel closed (a row chosen)" "$log" && grep -qE "^desktop: open About at " "$log" &&
       grep -qxF "desktop: about Mode: Live (memory only)" "$log" && ws 4 && ws 5; then
        pass "[1.3] $label: the pointer on About selects it; a click chooses it: the menu closes and the About window opens (its values logged); both screens pixel for pixel"
    else
        fail "[1.3] $label: About from the M menu: $(grep -E '^(WSCREEN [45]|qmp_desktop)' <<< "$DT_OUT" | tr '\n' ' ')"
    fi
    if grep -qxF "desktop: menu M panel: Console chosen" "$log" && grep -qxF "Desktop: a menu opened the Console window" "$log" &&
       grep -qE "^desktop: open Console at " "$log" && grep -qxF "madire> echo menu-console-ok" "$log" &&
       grep -qxF "menu-console-ok" "$log" && ws 6; then
        pass "[1.3] $label: Console from the M menu opens the Console window, focused, and starts the console (echo menu-console-ok typed there); the screen pixel for pixel"
    else
        fail "[1.3] $label: Console from the M menu: $(grep -E '^(WSCREEN 6|qmp_desktop)' <<< "$DT_OUT" | tr '\n' ' ')"
    fi
    # 1.6a D2 (CHANGED): 264x242 -> 264x278, 6 -> 7 bits (View, Sort by, Refresh, Paste, New, Open Console, About);
    # the same fact: with no Desktop folder Paste and New (its Folder and File) are greyed.
    if grep -qE "^desktop: menu desktop opened by the mouse at \([0-9]+, [0-9]+\) $(( (264 * s + 2) / 4 ))x$(( (278 * s + 2) / 4 )), greyed 0001100 ticked 0000000$" "$log" &&
       grep -qxF "desktop: menu desktop closed (Esc)" "$log" && ws 7 && ws 8; then
        pass "[1.3] $label: a right click on the desktop opens the desktop menu at the pointer (264x278 dp since 1.6a D2, its greyed and ticked rows logged: Paste and New greyed: no Desktop folder on this boot (no livehome)); Esc closes it; both screens pixel for pixel"
    else
        fail "[1.3] $label: the right-click menu and Esc: $(grep -E '^(WSCREEN [78]|qmp_desktop)' <<< "$DT_OUT" | tr '\n' ' ')"
    fi
    if grep -qxF "desktop: menu desktop: About Madire OS chosen" "$log" && grep -qxF "desktop: menu desktop: Open Console chosen" "$log" &&
       grep -qxF "madire> echo open-console-ok" "$log" && grep -qxF "open-console-ok" "$log" && ws 9 && ws 10; then
        pass "[1.3] $label: the desktop menu's rows: About Madire OS raises and focuses the About window, Open Console the Console window (echo open-console-ok typed there); both screens pixel for pixel"
    else
        fail "[1.3] $label: the desktop menu's rows: $(grep -E '^(WSCREEN 9|WSCREEN 10|qmp_desktop)' <<< "$DT_OUT" | tr '\n' ' ')"
    fi
    if grep -qxF "desktop: menu M panel closed (a click outside)" "$log" && ws 11; then
        pass "[1.3] $label: a click outside the M menu closes it and does nothing else (the Console window keeps the focus: the model's lines); the screen pixel for pixel"
    else
        fail "[1.3] $label: the click outside the menu: $(grep -E '^(WSCREEN 11|qmp_desktop)' <<< "$DT_OUT" | tr '\n' ' ')"
    fi
    if grep -qE "^desktop: dialog Power opened at \([0-9]+, [0-9]+\) $(( (360 * s + 2) / 4 ))x$(( (172 * s + 2) / 4 )), Cancel focused$" "$log" &&
       grep -qxF "desktop: dialog Power: Cancel hover" "$log" && grep -qxF "desktop: dialog Power closed (Cancel)" "$log" &&
       grep -qxF "madire> echo still-running" "$log" && grep -qxF "still-running" "$log" && ws 12 && ws 13 && ws 14; then
        pass "[1.3] $label: Power... opens the power dialog (360x172 dp, Cancel focused, no ring by the mouse); Cancel on hover, then clicked: the dialog closes and the system keeps running (echo still-running); three screens pixel for pixel"
    else
        fail "[1.3] $label: Power... then Cancel: $(grep -E '^(WSCREEN 1[234]|qmp_desktop)' <<< "$DT_OUT" | tr '\n' ' ')"
    fi
    if ws 15 && grep -qxF "desktop: dialog Power: Restart pressed" "$log" && grep -qxF "desktop: dialog Power: Restart chosen" "$log" &&
       grep -qxF "Desktop: Restart chosen in the power dialog: restarting" "$log" &&
       grep -qxF "Restart: keyboard controller reset (0xfe to port 0x64)" "$log" &&
       ! grep -qE "did not reset the machine|forcing a triple fault" "$log" && [ "$DT_EXITED" = yes ] &&
       [ "$(grep -c '^boot32: start$' "$log")" -eq 1 ]; then
        pass "[1.3] $label: Power... then Restart (pressed: the screen pixel for pixel): the reset path's lines logged (keyboard controller reset, no fallback), QEMU -no-reboot exited by itself; booted once"
    else
        fail "[1.3] $label: Power... then Restart: QEMU exited by itself: $DT_EXITED; $(grep -E '^(WSCREEN 15|qmp_desktop)' <<< "$DT_OUT" | tr '\n' ' ') (see $log)"
    fi
    if grep -qE "^EVENTS predicted=([0-9]+) logged=\1 same=yes$" <<< "$DT_OUT" &&
       grep -qE "^MENUS predicted=([0-9]+) logged=\1 same=yes$" <<< "$DT_OUT" &&
       grep -qE "^PACKETS sent=([0-9]+) exact=\1$" <<< "$DT_OUT" &&
       ! grep -qE "PANIC|FAILED|events dropped|bytes dropped|MISMATCH|events not logged" "$log"; then
        pass "[1.3] $label: every window line and every menu, M button and dialog line as the model predicts, in order; every packet exact; no panic, FAILED line or drop"
    else
        fail "[1.3] $label: the menus' lines: $(grep -E '^(EVENTS|MENUS|PACKETS|qmp_desktop)' <<< "$DT_OUT" | tr '\n' ' ')"
    fi
    # Boot 2: the decision 20 key session.
    log=$OUT/serial-desktop-keys-$name.log
    desktop_iso "keys-$name" "test=desktop desktoplog mouselog" "$extra"
    DT_OUT=""
    if [ -n "$DT_ISO" ]; then
        DT_UNTIL="" desktop_boot "$log" "$DT_ISO" "${w}x${h}" ready windowed \
            "type:{meta_l}" wshot "type:{right}{down}" "type:{left}{left}{left}" wshot "type:{esc}" wshot \
            "type:{meta_l}" "type:{meta_l}" wshot \
            "type:{ctrl+alt+t}" "type:echo hist-a{ret}" "wait:hist-a" "type:ech" "type:{meta_l}" wshot \
            "type:{esc}" "type:o key-line-ok{ret}" "wait:key-line-ok" "type:history{ret}" "wait:    3  history" \
            "type:{meta_l}{right}{right}{ret}" wshot "type:{meta_l}{right}{ret}" "type:echo enter-console-ok{ret}" \
            "wait:enter-console-ok" wshot \
            "type:{meta_l}{left}{ret}" wshot "type:{meta_l}" wshot "type:{tab}" wshot \
            "type:{esc}" "type:echo after-dialog-ok{ret}" "wait:after-dialog-ok" wshot --shadow "$shp"
    else : > "$log"; fi
    grep -E "^Desktop|^desktop: (menu|dialog|open|focus|close)" "$log" | head -n 40 | sed 's/^/      /'
    if grep -qE "^desktop: menu M panel opened by the Super key at \([0-9]+, [0-9]+\) [0-9]+x[0-9]+, 4 tiles, Files selected$" "$log" && ws 1; then
        pass "[1.3] $label: the Super key (meta_l) opens the M menu with its first row selected and the focus ring (1.5 stage 15e: the M panel, Files, logged); the screen pixel for pixel"
    else
        fail "[1.3] $label: the Super key and the M menu: $(grep -E '^(WSCREEN 1|qmp_desktop)' <<< "$DT_OUT" | tr '\n' ' ')"
    fi
    ok=0
    if grep -qxF "desktop: menu M panel: Power... selected (the keyboard)" "$log" &&
       [ "$(grep -cxF "desktop: menu M panel: Console selected (the keyboard)" "$log")" -ge 2 ] &&
       grep -qxF "desktop: menu M panel closed (Esc)" "$log" && grep -qxF "desktop: menu M panel closed (the Super key)" "$log" &&
       ws 2 && ws 3 && ws 4; then ok=1; fi
    if [ "$ok" = 1 ]; then
        pass "[1.3] $label: the arrows move the selection (1.5 stage 15e: the M panel's grid: Right selects Console, Down Power... from the only row of tiles, Left three times Console again (1.6a S4c-2: was twice, Settings is the last tile); the ring moves); Esc closes the menu; meta_l opens it and meta_l closes it; three screens pixel for pixel"
    else
        fail "[1.3] $label: the arrows, Esc and the Super key toggling: $(grep -E '^(WSCREEN [234]|qmp_desktop)' <<< "$DT_OUT" | tr '\n' ' ')"
    fi
    if grep -qxF "madire> echo key-line-ok" "$log" && grep -qxF "key-line-ok" "$log" && ws 5 &&
       [ "$(grep -A4 -xF "madire> history" "$log" | sed -n '2,4p' | tr '\n' '|')" = "    1  echo hist-a|    2  echo key-line-ok|    3  history|" ] &&
       ! grep -qE "^madire> ech$" "$log"; then
        pass "[1.3] $label: with the Console window focused, meta_l opens the M menu over it and the console's line is unchanged (ech + o key-line-ok gives madire> echo key-line-ok); history holds only the commands typed"
    else
        fail "[1.3] $label: the Super key with the Console window focused: $(grep -E '^(WSCREEN 5|qmp_desktop)' <<< "$DT_OUT" | tr '\n' ' ') (see $log)"
    fi
    if [ "$(grep -cxF "desktop: menu M panel: About chosen" "$log")" -eq 1 ] && grep -qxF "desktop: menu M panel: Console chosen" "$log" &&
       grep -qxF "madire> echo enter-console-ok" "$log" && grep -qxF "enter-console-ok" "$log" && ws 6 && ws 7; then
        pass "[1.3] $label: Enter chooses the selected row: About opens the About window (focused; 1.5 stage 15e: Right, Right and Enter on the panel's About tile); Console focuses the Console window (Right and Enter; echo enter-console-ok typed there); both screens pixel for pixel"
    else
        fail "[1.3] $label: Enter in the M menu: $(grep -E '^(WSCREEN [67]|qmp_desktop)' <<< "$DT_OUT" | tr '\n' ' ')"
    fi
    if grep -qE "^desktop: dialog Power opened at \([0-9]+, [0-9]+\) [0-9]+x[0-9]+, Cancel focused \(the focus ring on\)$" "$log" &&
       ! sed -n '/^desktop: dialog Power opened/,/^desktop: dialog Power closed/p' "$log" | grep -qE "^desktop: menu " &&
       grep -qxF "desktop: dialog Power: Restart focused" "$log" && grep -qxF "desktop: dialog Power closed (Esc)" "$log" &&
       grep -qxF "madire> echo after-dialog-ok" "$log" && grep -qxF "after-dialog-ok" "$log" &&
       ws 8 && ws 9 && ws 10 && ws 11; then
        pass "[1.3] $label: Left (1.6a R4-3: from the first tile, wrapping; was Up) and Enter on Power... open the power dialog with the ring on Cancel; with the dialog open meta_l changes nothing; Tab focuses Restart; Esc cancels and the console goes on (echo after-dialog-ok); four screens pixel for pixel"
    else
        fail "[1.3] $label: the dialog by the keyboard: $(grep -E '^(WSCREEN (8|9|10|11)|qmp_desktop)' <<< "$DT_OUT" | tr '\n' ' ')"
    fi
    if grep -qE "^EVENTS predicted=([0-9]+) logged=\1 same=yes$" <<< "$DT_OUT" &&
       grep -qE "^MENUS predicted=([0-9]+) logged=\1 same=yes$" <<< "$DT_OUT" &&
       ! grep -qE "^mouse: packet |PANIC|FAILED|events dropped|events not logged" "$log"; then
        pass "[1.3] $label: the key session's window and menu lines as the model predicts, in order; no mouse packet; no panic, FAILED line or drop"
    else
        fail "[1.3] $label: the key session's lines: $(grep -E '^(EVENTS|MENUS|qmp_desktop)' <<< "$DT_OUT" | tr '\n' ' ')"
    fi
    # Boot 3: no mouse.
    log=$OUT/serial-desktop-nomouse-$name.log
    desktop_iso "nomouse-$name" "test=desktop test=mousefail=4 desktoplog mouselog" "$extra"
    DT_OUT=""
    if [ -n "$DT_ISO" ]; then
        DT_UNTIL="" desktop_boot "$log" "$DT_ISO" "${w}x${h}" ready windowed "type:{meta_l}" wshot \
            "type:{right}{right}{ret}" wshot "type:{esc}" wshot
    else : > "$log"; fi
    grep -E "^Mouse|^Desktop|^desktop: (menu|open|close)" "$log" | head -n 16 | sed 's/^/      /'
    if grep -qE "^Mouse fault test: start-up step 4 failed on purpose" "$log" &&
       ! grep -qE "^(mouse: packet |pointer: drawn)" "$log" &&
       grep -qE "^desktop: menu M panel opened by the Super key at .*, 4 tiles, Files selected$" "$log" && ws 1; then
        pass "[1.3] $label, no mouse (test=mousefail=4): the mouse never starts (no packet, no pointer); meta_l opens the M menu with its first row selected (1.5 stage 15e: the M panel, Files); the screen pixel for pixel"
    else
        fail "[1.3] $label, no mouse: $(grep -E '^(WSCREEN 1|qmp_desktop)' <<< "$DT_OUT" | tr '\n' ' ') (see $log)"
    fi
    if grep -qxF "desktop: menu M panel: About chosen" "$log" && grep -qE "^desktop: open About at " "$log" && ws 2; then
        pass "[1.3] $label, no mouse: Enter opens the About window (1.5 stage 15e: Right, Right and Enter on the panel's About tile; logged); the screen pixel for pixel"
    else
        fail "[1.3] $label, no mouse: Enter on About: $(grep -E '^(WSCREEN 2|qmp_desktop)' <<< "$DT_OUT" | tr '\n' ' ')"
    fi
    if grep -qxF "desktop: close About (Esc)" "$log" && ws 3 &&
       grep -qE "^EVENTS predicted=([0-9]+) logged=\1 same=yes$" <<< "$DT_OUT" &&
       grep -qE "^MENUS predicted=([0-9]+) logged=\1 same=yes$" <<< "$DT_OUT" &&
       ! grep -qE "^mouse: packet |PANIC|FAILED|events dropped" "$log"; then
        pass "[1.3] $label, no mouse: Esc closes the About window; the screen back to the plain desktop pixel for pixel; every line as predicted; no mouse packet, panic or FAILED line"
    else
        fail "[1.3] $label, no mouse: Esc: $(grep -E '^(WSCREEN 3|EVENTS|MENUS|qmp_desktop)' <<< "$DT_OUT" | tr '\n' ' ')"
    fi
}

# ---- 1.3 stage 8: the splash-to-desktop handover on the default path ----

# desktop_handover_case <name> <mode WxHxD> <percent> <label> <the first
# check's tag> [a limine.conf line]: the handover's 7 checks in one mode, one
# boot of a test ISO whose one entry has no test= option ("cmdline: still
# desktoplog mouselog": the splash's lines, the desktop's frame log, the
# mouse's packets), so it takes the default path (kernel/display/desktop.h).
# With desktoplog the kernel holds the splash's ready state 3 s after its own
# frame marker before the cut. tests/qmp_desktop.py takes that screen
# (splash, against scripts/make-wallpaper.py's ready state), the desktop's
# first frame (screen), and compares the two (handover: every difference
# inside the splash's M, the wordmark, the ready line, the desktop's faint
# logo or the taskbar, since 1.6a R1 a plain cut on the shared Glow;
# tests/desktop_ref.py's handover_check); then the pointer
# after relative moves (parked at 0, 0 first), and a key that opens the
# Console window without being typed (its frame drawn from vga_shadow;
# since 1.6 stage 2: x, which opens nothing, then Ctrl+Alt+T). The
# first check is 1.2's ready-state check (moved here from part 1's Esc
# section in stage 8, where Esc now comes during the splash) in part 2, and
# its [1.3] twin in the other mode.
desktop_handover_case() {
    local name=$1 mode=$2 pct=$3 label=$4 tag=$5 extra=${6:-} log w h first n shv shp ready_at hold_at hand_at shown_at
    w=${mode%%x*}; h=${mode#*x}; h=${h%%x*}
    shv=$(nm "$OUT/madire.elf" | awk '$3 == "vga_shadow" { print $1 }')
    shp=$(printf '0x%x' $(( 0x${shv:-0} - 0xffffffff80000000 )))
    log=$OUT/serial-handover-$name.log
    desktop_iso "handover-$name" "still desktoplog mouselog" "$extra"
    DT_OUT=""
    if [ -n "$DT_ISO" ]; then
        # shellcheck disable=SC2046
        DT_UNTIL="" desktop_boot "$log" "$DT_ISO" "${w}x${h}" splash screen handover \
            $(desktop_moves -635 -635) $(desktop_moves 127 100) pointer windowed "type:x{wait:1}{ctrl+alt+t}" wshot \
            "type:{wait:1}echo handover-ok{ret}" "wait:handover-ok" --shadow "$shp"
    else : > "$log"; fi
    grep -E "^Splash|^System ready|^Desktop|^display: frame |^desktop: (clock|hold) " "$log" | head -n 16 | sed 's/^/      /'
    grep -E "^(SPLASHSCREEN|HANDOVER) " <<< "$DT_OUT" | sed 's/^/      /'
    n=$(sed -nE 's/^SPLASHSCREEN size=[0-9]+x[0-9]+ held=[a-z]+ differ=-?[0-9]+ \(frame ([0-9]+): .*/\1/p' <<< "$DT_OUT" | head -n 1)
    if grep -qE "^SPLASHSCREEN size=${w}x${h} held=yes differ=0 \(" <<< "$DT_OUT" &&
       grep -qxF "Splash: shown on $mode (scale $pct %, frame 1); the dots frozen (boot option 'still')" "$log" &&
       grep -qxF "Splash: ready: the dots stopped, \"Press Ctrl+Alt+T to open the Console\" shown" "$log"; then
        pass "[$tag] still at $mode: at System ready the splash shows its ready state (the dots stopped, \"Press Ctrl+Alt+T to open the Console\"), equal to make-wallpaper.py's rendering pixel for pixel (held before the cut to the desktop)"
    else
        fail "[$tag] still at $mode: no splash in its ready state at System ready, or it differs from make-wallpaper.py's rendering ($(grep -E '^(SPLASHSCREEN|MARKER|qmp_desktop)' <<< "$DT_OUT" | tr '\n' ' '))"
    fi
    first=$(sed -nE 's/^desktop: clock (.*)$/\1/p' "$log" | head -n 1)
    if grep -qxF "Desktop: shown on $mode (scale $pct %): the wallpaper with the M, the taskbar, the clock $first; Ctrl+Alt+T opens the Console window (the default path, 1.3 stage 8)" "$log" &&
       grep -qE "^SCREEN 1 size=${w}x${h} differ=0 " <<< "$DT_OUT"; then
        pass "[1.3] $label: after the cut the desktop shows on the default path (Desktop: shown on $mode (scale $pct %) ... (the default path, 1.3 stage 8), with its first clock); its first frame equals tests/desktop_ref.py's rendering pixel for pixel"
    else
        fail "[1.3] $label: no default-path Desktop: shown line with the first logged clock, or the first frame differs ($(grep -E '^(SCREEN 1|MARKER|qmp_desktop)' <<< "$DT_OUT" | tr '\n' ' '))"
    fi
    if grep -qE "^HANDOVER m_box=[0-9]+,[0-9]+,[0-9]+x[0-9]+ m_differ=[0-9]+ outside=0 " <<< "$DT_OUT"; then
        pass "[1.3] $label: across the cut (a plain cut until R6, decision Q5) the screens differ only in the splash's M, the wordmark and the ready line, the desktop's faint logo and the taskbar; every other pixel (the shared Glow wallpaper) identical"
    else
        fail "[1.3] $label: the handover: $(grep -E '^(HANDOVER|qmp_desktop)' <<< "$DT_OUT" | tr '\n' ' ')"
    fi
    ready_at=$(grep -nxF "Splash: ready: the dots stopped, \"Press Ctrl+Alt+T to open the Console\" shown" "$log" | head -n 1 | cut -d: -f1)
    hold_at=$(grep -nE "^desktop: hold ${n:-x} over: the splash's ready state held 3 s before the cut \(desktoplog\)$" "$log" | head -n 1 | cut -d: -f1)
    hand_at=$(grep -nxF "Splash: handed over to the desktop: the M kept, the splash's text gone" "$log" | head -n 1 | cut -d: -f1)
    shown_at=$(grep -nE "^Desktop: shown on .*\(the default path, 1\.3 stage 8\)$" "$log" | head -n 1 | cut -d: -f1)
    if [ -n "$ready_at" ] && [ -n "$hold_at" ] && [ -n "$hand_at" ] && [ -n "$shown_at" ] &&
       [ "$ready_at" -lt "$hold_at" ] && [ "$hold_at" -lt "$hand_at" ] && [ "$hand_at" -lt "$shown_at" ] &&
       grep -qxF "display: frame $n" "$log" && ! grep -q "^Splash: closed" "$log" &&
       grep -qE "^Desktop: the pointer shown from the first mouse movement: [0-9]+x[0-9]+ pixels \(scale $pct %\), first at \($((w / 2)), $((h / 2))\)$" "$log"; then
        pass "[1.3] $label: the cut in order: the splash's ready state, its held frame (display: frame $n), Splash: handed over to the desktop, Desktop: shown (the default path); no Splash: closed line (the text boot screen never drawn); the pointer turned on"
    else
        fail "[1.3] $label: the handover's lines are missing or out of order, a Splash: closed line, or no pointer line (see $log)"
    fi
    if grep -qE "^PACKETS sent=([0-9]+) exact=\1$" <<< "$DT_OUT" && grep -qE "^mouse: packet 5: .* at \(0, 0\)$" "$log" &&
       grep -qE "^SCREEN 2 size=${w}x${h} differ=0 " <<< "$DT_OUT"; then
        pass "[1.3] $label: on the default path the pointer appears from the first mouse movement: parked at (0, 0), then moved to (127, 100); every packet exact; the screen equals the reference pixel for pixel"
    else
        fail "[1.3] $label: a packet not as predicted, not parked at (0, 0), or the pointer's screen at (127, 100) differs ($(grep -E '^(PACKETS|SCREEN 2|MISMATCH|qmp_desktop)' <<< "$DT_OUT" | head -n 3 | tr '\n' ' '))"
    fi
    # 1.6 stage 2 (CHANGED): x first (it starts the desktop and opens
    # nothing), then Ctrl+Alt+T: one opened line, after the shortcut's line.
    if [ "$(grep -cE "^Desktop: (Ctrl\+Alt\+T|a key) (opened|showed) the Console window" "$log")" -eq 1 ] &&
       grep -qxF "Desktop: Ctrl+Alt+T opened the Console window" "$log" &&
       awk '$0 == "desktop: shortcut Ctrl+Alt+T" { s = 1 } /^desktop: open Console at / { o = 1; if (!s) bad = 1 }
            END { exit !(s && o && !bad) }' "$log" &&
       grep -qxF "madire> echo handover-ok" "$log" && grep -qxF "handover-ok" "$log" && ! grep -qE "^madire> (x|t)" "$log" &&
       grep -qE "^WSCREEN 1 size=${w}x${h} differ=0 " <<< "$DT_OUT" && grep -qE "^EVENTS predicted=([0-9]+) logged=\1 same=yes$" <<< "$DT_OUT"; then
        pass "[1.3] $label: x opens nothing; Ctrl+Alt+T opens the Console window, not typed (madire> echo handover-ok, no x, no t); its first frame equals the reference drawn from vga_shadow pixel for pixel; every window line as the model predicts"
    else
        fail "[1.3] $label: the key that opens the Console window: $(grep -E '^(WSCREEN 1|EVENTS|qmp_desktop)' <<< "$DT_OUT" | tr '\n' ' ')"
    fi
    if grep -q "^System ready\." "$log" && ! grep -qE "PANIC|FAILED|MISMATCH|events dropped|bytes dropped" "$log"; then
        pass "[1.3] $label: System ready; no FAILED status line, panic, mismatch or drop"
    else
        fail "[1.3] $label: no System ready, or a FAILED status line, panic, mismatch or drop (see $log)"
    fi
}

# boot_line_steps <log> <seconds> <ready line> <n> <keys 1> <line 1> ... <keys n> <line n> <qemu args...>
# 1.6a R1 (the owner's decision on R1's pre-code report, Q8; used by part
# 7's stage-15d section): boots QEMU like boot_text, waits for the line
# starting with <ready line>, then for each step takes the log's size, types
# <keys i> (qmp_keys.py --text) and waits for the exact line <line i> after
# that size (tests/wait_line.py: whole lines only, read every 50 ms, no
# fixed delay). A step whose line is missing ends the steps. Every wait
# shares the <seconds> budget. QEMU is then stopped by qemu_stop (bounded).
boot_line_steps() {
    local log=$1 secs=$2 ready=$3 n=$4 sock=$OUT/qmp.sock i out off left
    local wl t0=$SECONDS
    shift 4
    local -a keys=() lines=()
    for ((i = 0; i < n; i++)); do
        keys+=("$1")
        lines+=("$2")
        shift 2
    done
    wl=$(dirname "$0")/wait_line.py
    rm -f "$log" "$sock"
    timeout "$secs" qemu-system-x86_64 -display none -no-reboot -serial file:"$log" \
        -qmp unix:"$sock",server=on,wait=off "$@" >/dev/null 2>&1 &
    local qpid=$!
    out=$(python3 "$wl" "$log" 0 "$ready" "$secs" --prefix)
    echo "      $out"
    for ((i = 0; i < n; i++)); do
        case "$out" in "WAIT_LINE missing"*) break ;; esac
        off=$(stat -c %s "$log" 2>/dev/null || echo 0)
        out=$(python3 "$QMPKEYS" "$sock" "$log" "$ready" --text "${keys[$i]}" --gap 0.05 2>&1)
        echo "$out"
        case "$out" in *ERROR*) fail "[0.5] key injection into $log"; break ;; esac
        left=$((secs - (SECONDS - t0)))
        [ "$left" -gt 0 ] || left=1
        out=$(python3 "$wl" "$log" "$off" "${lines[$i]}" "$left")
        echo "      $out"
    done
    qemu_stop "$qpid" "$log"
    [ -f "$log" ] || : > "$log"
}
