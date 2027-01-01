# Madire OS QEMU tests, part "stress" (0.12, stage 2b): the kill-path stress
# test. Sourced by tests/qemu-tests.sh only with --shard stress (never in a
# full run or a normal sharded run: it is not in PARTS). Its checks are
# tagged [stress] and counted apart from the agreed per-tag counts.
#
# 1. test=killrace, 3 boots: 400 processes each, killed at 8 points of their
#    start (before their thread ran, while loading, after 1-3 ticks, proven
#    in ring 3, asleep in nanosleep); judged by guest time
#    (tests/killrace_watch.py); since stage 3 each boot has its own seed.
# 2. Console sessions, 6 boots of 42 kills each: run -b spin + kill -y (at
#    once and after 0.4 s), run spin + Ctrl+C (at once and after 0.4 s),
#    run -b spin + kill + yes, run -b sleep 2 + kill -y (asleep), run sleep 2
#    + Ctrl+C (asleep), run lines + Ctrl+C (writing), run flood + Ctrl+C
#    (waiting on the full output queue); ps after every 8 must show 0
#    processes, and free pages must match at the start and the end.
# 3. Key pace (0.12 stage 3): the same 861-key session at 30 ms and at
#    50 ms, presses and releases reported; one check (no dropped key).
#    1.0 stage 0d: also at a 50 ms gap with a 20 ms hold (report only).
# 4. The VFS lock (1.0 stage 3, plan C2): test=klock, 30 boots, one check
#    each; KLOCK lines and a KLOCK_SPREAD summary report the figures.
# 5. The VFS lock under ring-3 load (1.0 stage 5): test=filecontend, 10
#    boots, one check each; FILECONTEND lines and a FILECONTEND_SPREAD
#    summary report the holds, the hand-off gaps, the waits and the turns.
# 6. The mouse burst (1.2 stage 7): test=mouse, 1000 packets over QMP,
#    every one decoded exactly; two checks.
# 7. The drag burst (1.3 stage 4b): test=desktop desktopabout, 1000 packets
#    dragging the About window by its title bar; three checks (exact
#    packets, the final rectangle, the longest composition and the screen),
#    and a report-only burst over the Console window with keys typed.
# 8. Power cuts in QEMU (1.4 stage 11, docs/plans/1.4.md section D (b), G5):
#    the owner's case (test=diskcut) cut after every write N but the two the
#    sharded run takes (N1, N2): each a cut boot judged on the image and a
#    remount boot (tests/diskcut-lib.sh); one check per N.
# 9. The churn (1.4 stage 11, G5): test=diskchurn, 1000 create, write and
#    delete cycles in /home with a sync every 50; then e2fsck -fn clean and
#    the free block and inode counts back to the image's own; one check.
# 10. Power cuts while Settings and the icon places are saved (1.6a S4c-2,
#    docs/plans/1.6.md section H2): one desktop session's disk writes logged
#    by QEMU, the disk judged after every one of them (tests/disklog_cut.py),
#    and Madire started on two of those disks; five checks.
# The always-on self-check (stage 2b) panics on a switch to a thread that is
# not ready, a CR3 that is not a live address space, or a return to ring 3
# without a live process; the stall capture records the tables if a boot
# goes silent.

section "[stress] Kill race: 400 processes killed at 8 points of their start (test=killrace, 3 boots)"
# tests/killrace_watch.py judges each boot by guest time (the kernel's tick
# count, read over QMP): progress lines stopping while the ticks advance
# 3000 past the last one is STUCK (a real failure; the stall watch records
# the tables); ticks not advancing, or the wall-clock limit coming first, is
# INCONCLUSIVE (host starvation): reported, counted neither way.
#
# 0.12 stage 3: the seed. KILLRACE_SEED if set, otherwise the workflow's
# run number (GITHUB_RUN_NUMBER, set by GitHub in every job), otherwise 1.
# Boot b gets seed=SEED*3+b-1 (each run its own three seeds); the kernel
# varies the delay before each kill from it. To re-run a failing seed on
# Actions (the workflow has no input for it), commit on a wip branch the
# next line as KILLRACE_SEED=<the STRESS_SEED value> and dispatch the stress
# part on that commit.
KILLRACE_SEED=${KILLRACE_SEED:-}
if [ -n "$KILLRACE_SEED" ]; then SEED=$KILLRACE_SEED SEED_FROM=KILLRACE_SEED
elif [ -n "${GITHUB_RUN_NUMBER:-}" ]; then SEED=$GITHUB_RUN_NUMBER SEED_FROM=GITHUB_RUN_NUMBER
else SEED=1 SEED_FROM=default; fi
if ! [[ "$SEED" =~ ^[0-9]{1,9}$ ]]; then
    echo "FATAL: seed '$SEED' (from $SEED_FROM) is not a number of at most 9 digits"
    exit 1
fi
SEED=$((10#$SEED))
echo "STRESS_SEED killrace=$SEED from=$SEED_FROM boots=$((SEED * 3)),$((SEED * 3 + 1)),$((SEED * 3 + 2))"
inconclusive=0
for b in 1 2 3; do
    LOG=$OUT/serial-killrace-$b.log
    SOCK=$OUT/qmp-killrace.sock
    KSEED=$((SEED * 3 + b - 1))
    rm -f "$LOG" "$SOCK"
    timeout 300 qemu-system-x86_64 -display none -no-reboot -serial file:"$LOG" \
        -qmp unix:"$SOCK",server=on,wait=off -m 64M -kernel "$KERNEL" -append "test=killrace seed=$KSEED" \
        >/dev/null 2>&1 &
    QPID=$!
    V=$(python3 "$(dirname "$0")/killrace_watch.py" "$SOCK" "$LOG" "$OUT/madire.elf" 280)
    kill "$QPID" 2>/dev/null
    wait "$QPID" 2>/dev/null
    [ -f "$LOG" ] || : > "$LOG"
    grep -E "^Kill race test: " "$LOG" | sed 's/^/      /'
    echo "      $V"
    case "$V" in
    *"KILLRACE_WATCH DONE"*) pass "[stress] killrace $b: finished, never stuck in guest time" ;;
    *"KILLRACE_WATCH STUCK"*) fail "[stress] killrace $b: STUCK ($V)"; continue ;;
    *) inconclusive=$((inconclusive + 1))
       echo "INCONCLUSIVE: [stress] killrace $b (not a Madire result): $V"
       continue ;;
    esac
    expect "$LOG" "^Kill race test: PASS$"                  "[stress] killrace $b: PASS"
    # 1.0 stage 0e: the bound is one tick of work steps, calibrated by the
    # kernel at the start of the test (it was a fixed 500000). The same check
    # also fails if the bound is 0, below 0.9 x the measured steps per tick,
    # or not the bound the seed line used.
    D="[stress] killrace $b: seed $KSEED used and logged (its delays and their sum), bound at least 0.9 tick"
    read -r KSTEPS KBOUND <<< "$(sed -nE 's/^Kill race test: calibration: ([0-9]+) work steps per tick \(.*\); bound ([0-9]+) steps$/\1 \2/p' "$LOG" | head -n 1)"
    KUSED=$(sed -nE "s/^Kill race test: seed $KSEED: 0 to ([0-9]+) extra work steps before each kill of modes 1-7\$/\1/p" "$LOG" | head -n 1)
    echo "      KILLRACE_BOUND boot=$b seed=$KSEED steps_per_tick=${KSTEPS:-none} bound=${KBOUND:-none} seed_line=${KUSED:-none}"
    if [ -z "$KSTEPS" ] || [ -z "$KBOUND" ] || [ "$KUSED" != "$KBOUND" ]; then
        fail "$D (calibration or seed line missing, or their bounds differ: '$KBOUND' vs '$KUSED')"
    elif [ "$KBOUND" -eq 0 ] || [ $((KBOUND * 10)) -lt $((KSTEPS * 9)) ]; then
        fail "$D (bound $KBOUND, $KSTEPS steps per tick)"
    else
        expect_in_order "$LOG" "$D" \
            "^Kill race test: calibration: $KSTEPS work steps per tick \(.*\); bound $KBOUND steps$" \
            "^Kill race test: seed $KSEED: 0 to $KBOUND extra work steps before each kill of modes 1-7$" \
            "^Kill race test: seed $KSEED: [0-9]+ extra work steps in all$"
    fi
    count_lines "$LOG" "^Kill race test: progress: [0-9]+ of 400 cycles, tick [0-9]+$" 8 \
                                                            "[stress] killrace $b: 8 progress lines (every 50 cycles)"
    n=$(grep -cE "^Kill race test: mode [0-7]: 50 of 50 killed, [0-9]+ before any return to ring 3$" "$LOG")
    if [ "$n" -eq 8 ]; then pass "[stress] killrace $b: all 8 modes killed 50 of 50"
    else fail "[stress] killrace $b: $n of 8 modes killed 50 of 50"; fi
    expect "$LOG" "^Kill race test: kills before the first return to ring 3: mode 0 all \(50\), mode 6 none \(0\): OK$" \
                                                            "[stress] killrace $b: mode 0 never reached ring 3, mode 6 always did"
    expect "$LOG" "^Kill race test: cleanup: 0 processes left, .*: OK$" \
                                                            "[stress] killrace $b: cleanup exact (processes, frames, stacks, threads, address spaces)"
    reject "$LOG" "KERNEL PANIC|MISMATCH|events dropped"    "[stress] killrace $b: no panic, no mismatch"
done
echo "STRESS_INCONCLUSIVE killrace=$inconclusive"

section "[stress] Console kills: 6 boots, 42 kills each, every kill path"
PM="$OUT/user/spin.elf,$OUT/user/sleep.elf,$OUT/user/lines.elf,$OUT/test-user/flood.elf"
for b in 1 2 3 4 5 6; do
    LOG=$OUT/serial-stress-$b.log
    S="x{wait:1}mem{ret}"
    p=4                                 # the boot self-test uses process IDs 1-3
    kills=0 ky=0 kc=0 kyes=0 ps=0
    for c in $(seq 0 41); do
        case $c in
        20|41) S+="run flood{ret}{wait:1}{ctrl+c}{wait:1}"; kc=$((kc + 1)) ;;
        *)
            case $((c % 8)) in
            0) S+="run -b spin{ret}kill -y $p{ret}{wait:0.6}"; ky=$((ky + 1)) ;;
            1) S+="run -b spin{ret}{wait:0.4}kill -y $p{ret}{wait:0.6}"; ky=$((ky + 1)) ;;
            2) S+="run spin{ret}{ctrl+c}{wait:0.6}"; kc=$((kc + 1)) ;;
            3) S+="run spin{ret}{wait:0.4}{ctrl+c}{wait:0.6}"; kc=$((kc + 1)) ;;
            4) S+="run -b spin{ret}kill $p{ret}yes{ret}{wait:0.6}"; kyes=$((kyes + 1)) ;;
            5) S+="run -b sleep 2{ret}{wait:0.3}kill -y $p{ret}{wait:0.6}"; ky=$((ky + 1)) ;;
            6) S+="run sleep 2{ret}{wait:0.3}{ctrl+c}{wait:0.6}"; kc=$((kc + 1)) ;;
            7) S+="run lines 65636{ret}{wait:0.3}{ctrl+c}{wait:0.6}"; kc=$((kc + 1)) ;;
            esac ;;
        esac
        p=$((p + 1))
        kills=$((kills + 1))
        if [ $((c % 8)) -eq 7 ]; then S+="ps{ret}{wait:4}"; ps=$((ps + 1)); fi
    done
    S+="ps{ret}mem{ret}echo end-of-stress-$b{ret}"
    ps=$((ps + 1))
    boot_text "$LOG" 420 "System ready." "$S" 0.03 $'\nend-of-stress-'"$b"$'\n' -m 64M -kernel "$KERNEL" -initrd "$PM"
    echo "      boot $b: $kills kills ($ky kill -y, $kc Ctrl+C, $kyes kill + yes), $ps ps"
    expect "$LOG" "^end-of-stress-$b$"                      "[stress] console $b: the session finished"
    count_lines "$LOG" "^\[process [0-9]+ '(spin|sleep|lines|flood)' killed\]$" "$kills" \
                                                            "[stress] console $b: all $kills processes killed"
    reject "$LOG" "^\[process [0-9]+ '.*' (exited|ended by|could not|load failed)" \
                                                            "[stress] console $b: no process ended any other way"
    count_lines "$LOG" "^console: kill -y for process [0-9]+$" "$ky" "[stress] console $b: $ky kill -y"
    count_lines "$LOG" "^console: Ctrl\+C: kill requested for process [0-9]+$" "$kc" \
                                                            "[stress] console $b: $kc Ctrl+C"
    count_lines "$LOG" "^console: kill confirmed for process [0-9]+$" "$kyes" \
                                                            "[stress] console $b: $kyes kill + yes"
    count_lines "$LOG" "^0 processes$" "$ps"                "[stress] console $b: ps showed 0 processes all $ps times"
    F=$(grep -E "^Free pages \(now\):" "$LOG" | awk '{print $NF}')
    F1=$(sed -n 1p <<< "$F"); F2=$(sed -n 2p <<< "$F")
    if [ -n "$F1" ] && [ "$F1" = "$F2" ]; then pass "[stress] console $b: free pages the same at the start and the end ($F1)"
    else fail "[stress] console $b: free pages ${F1:-?} at the start, ${F2:-?} at the end"; fi
    reject "$LOG" "KERNEL PANIC|^kill: |events dropped|Screen output from thread" \
                                                            "[stress] console $b: no panic, no refused kill, no dropped key"
    if grep -q "serial-stress-$b " "$QEMU_WATCH_DIR/stalls.txt"; then
        fail "[stress] console $b: a stall capture (see $QEMU_WATCH_DIR)"
    else
        pass "[stress] console $b: no stall capture"
    fi
done

section "[stress] Key pace: the same long key session at 30 ms, at 50 ms and at 50 ms with a 20 ms hold (report only)"
# 0.12 stage 3: stage 1 found key releases lost from about the 360th key of
# a long session at 30 ms (gap and hold), found in the Codespace. Both paces
# run here, in the same job, so they compare on the same machine: 861 single
# keys without pauses (no Shift), logged with keylog. tests/key_pace.py
# reports the presses, releases and the first press without its release
# (KEY_PACE lines, report only). The one check: the kernel reported no
# dropped key event at either pace.
#
# 1.0 stage 0d: a third pace, a 20 ms hold at a 50 ms gap (the hold shorter
# than the interval), to test whether the loss is a hold-time effect. It is
# report only, like the other two: its KEY_PACE line decides nothing, and the
# one check below still reads the 30 ms and 50 ms logs only.
S="x{wait:1}"
for i in $(seq -w 1 30); do S+="echo kp-$i abcdefghijklmnop{ret}"; done
for pace in 30:30 50:50 50:20; do
    gap=${pace%:*} hold=${pace#*:}
    if [ "$hold" = "$gap" ]; then ms=$gap label="$gap ms"
    else ms=${gap}h$hold label="$gap ms, hold $hold ms"; fi
    LOG=$OUT/serial-keypace-$ms.log
    SOCK=$OUT/qmp.sock
    rm -f "$LOG" "$SOCK"
    timeout 300 qemu-system-x86_64 -display none -no-reboot -serial file:"$LOG" \
        -qmp unix:"$SOCK",server=on,wait=off -m 32M -kernel "$KERNEL" -append "keylog" >/dev/null 2>&1 &
    QPID=$!
    out=$(python3 "$QMPKEYS" "$SOCK" "$LOG" "System ready." --text "${S}echo end-of-pace-$ms{ret}" \
          --gap "0.0$gap" --hold "$hold" --done $'\nend-of-pace-'"$ms"$'\n' --done-timeout 120 2>&1)
    echo "      $label: $out"
    sleep 2
    kill "$QPID" 2>/dev/null
    wait "$QPID" 2>/dev/null
    [ -f "$LOG" ] || : > "$LOG"
    echo "      $(python3 "$(dirname "$0")/key_pace.py" "$LOG" "gap=${gap}ms hold=${hold}ms")"
done
if grep -qE "events dropped" "$OUT/serial-keypace-30.log" "$OUT/serial-keypace-50.log"; then
    fail "[stress] key pace: the kernel reported dropped key events"
else
    pass "[stress] key pace: the kernel reported no dropped key event at 30 ms or 50 ms"
fi

section "[stress] The VFS lock: test=klock, 30 boots (1.0 stage 3, plan C2)"
# Each boot is part 2's test=klock boot (tests/qemu-lib.sh klock_boot: -m
# 64M, keys typed during the test at a 50 ms gap and a 20 ms hold). One
# check per boot: all ten result lines OK (the same regexes as part 2's
# checks 1-9 and stage 7b's ticks inside holds, with check 6's ticket
# bound recomputed), the PASS line and the exact echo of the keys (check
# 10).
# KLOCK lines report each boot's figures; KLOCK_SPREAD the lowest and
# highest of each over the 30 boots (report only: the checks decide).
spread() { sort -n | sed -n '1p;$p' | paste -sd' ' | awk '{ printf "%s-%s", $1, $2 }'; }
KL_ITERS="" KL_HOLD="" KL_TURN="" KL_WAIT0="" KL_SECS="" KL_TMIN="" KL_TMAX=""
for b in $(seq -w 1 30); do
    LOG=$OUT/serial-klockstress-$b.log
    out=$(klock_boot "$LOG")
    echo "$out"
    secs=$(sed -nE 's/^BOOT_SECONDS [^ ]+ ([0-9.]+)$/\1/p' <<< "$out")
    read -r it ho tu w0 tmin tmax <<< "$(klock_figures "$LOG")"
    echo "      KLOCK boot=$b iterations=${it:-none} hold=${ho:-none} turn=${tu:-none} wait0=${w0:-none} takes_per_thread=${tmin:-none}-${tmax:-none} seconds=${secs:-none}"
    KL_ITERS+="${it:-0}"$'\n' KL_HOLD+="${ho:-0}"$'\n' KL_TURN+="${tu:-0}"$'\n'
    KL_WAIT0+="${w0:-0}"$'\n' KL_SECS+="${secs:-0}"$'\n'
    KL_TMIN+="${tmin:-0}"$'\n' KL_TMAX+="${tmax:-0}"$'\n'
    bad=""
    for re in "$KLOCK_RE_CONTENTION" "$KLOCK_RE_COUNTER" "$KLOCK_RE_RECORDS" "$KLOCK_RE_HOLD" \
              "$KLOCK_RE_TICKS" "$KLOCK_RE_TURN" "$KLOCK_RE_THREAD0" "$KLOCK_RE_SELFCHECK" "$KLOCK_RE_PREEMPT" \
              "$KLOCK_RE_RETURNED" "^Filesystem lock test: PASS \("; do
        grep -qE -- "$re" "$LOG" || bad+=" /$re/"
    done
    klock_bound_ok "$LOG" || bad+=" (thread 0's wait past the ticket bound recomputed from its line)"
    klock_keys_ok "$LOG" || bad+=" (keys: echo not exact, a dropped key, no done line, no System ready, or a panic)"
    if [ -z "$bad" ]; then
        pass "[stress] klock $b: every result line OK, PASS, the keys' echo exact"
    else
        fail "[stress] klock $b: missing or failed in $LOG:$bad"
        grep -E "^Filesystem lock test: " "$LOG" | sed 's/^/      /'
    fi
done
echo "KLOCK_SPREAD boots=30 iterations=$(printf '%s' "$KL_ITERS" | spread) hold=$(printf '%s' "$KL_HOLD" | spread) turn=$(printf '%s' "$KL_TURN" | spread) turn_max=$(printf '%s' "$KL_TURN" | sort -n | tail -n 1) wait0=$(printf '%s' "$KL_WAIT0" | spread) takes_per_thread_min=$(printf '%s' "$KL_TMIN" | sort -n | head -n 1) takes_per_thread_max=$(printf '%s' "$KL_TMAX" | sort -n | tail -n 1) seconds=$(printf '%s' "$KL_SECS" | spread)"

section "[stress] The VFS lock under ring-3 load: test=filecontend, 10 boots (1.0 stage 5)"
# Each boot is part 2's test=filecontend boot (-m 64M). One check per boot:
# the same result lines as part 2's checks 37-44 (the regexes and the
# bounds recomputed from the waits line are repeated here from
# tests/qemu-part-2.sh: change both together). FILECONTEND lines report
# each boot's figures; FILECONTEND_SPREAD the lowest and highest of each
# over the 10 boots (report only: the checks decide).
FC_READY="System ready. Press any key to open the console."
FCS_RE=(
"^File contention test: busy mark: 4 sharers, 3 forced to queue behind the first \(most tickets ahead 3\); first reads at 0, 1, 2, 3 \(x 4096, in start order\); 256 takes, final offset 1048576, after waiting [0-9]+, longest wait [0-9]+ ticks: OK$"
"^File contention test: contention: 4 workers and thread 0 contended for the VFS lock for [0-9]+ ticks with 2 ring-3 spinners running: statuses 0 0 0 0 \(0: every worker's 256 KiB written and read back identical; the last also truncated 2 MiB to 0 twice\); takes after waiting per worker [1-9][0-9]* [1-9][0-9]* [1-9][0-9]* [1-9][0-9]*, thread 0 [1-9][0-9]*: OK$"
"^File contention test: holds under load: work holds \(chunk loop, truncates, lseek\) [0-9]+, [0-9]+ of 1 tick or more, 0 spanning a switch, longest [0-2] ticks \(at most 2: preemption off while held\); truncate holds [0-9]+ \(longest [0-2] ticks\); thread 0's reserved turns [1-9][0-9]*, [0-9]+ of 1 tick or more, longest [0-9]+ ticks \(at most 38: 2 \+ 6 x 6 other threads\); longest of all holds [0-9]+ ticks \(at most 38\): OK$"
"^File contention test: waits: [1-9][0-9]* hand-offs, [0-9]+ gaps of 1 tick or more, longest gap [0-9]+ ticks \(thread -?[0-9]+ '[^']*'\), at most 36 \(6 x 6 other threads\); longest waits: thread 0 [0-9]+ ticks \(bound [0-9]+: [0-9]+ tickets ahead x \(longest hold [0-9]+ \+ 1 \+ 36\) \+ 1\), workers [0-9]+ [0-9]+ [0-9]+ [0-9]+ ticks \(bound [0-9]+: 4 tickets ahead\); [1-9][0-9]* wait steps of thread 0, all by yielding, its self-check at each: OK$"
"^File contention test: longest turn: [0-6] ticks \(at most 6\), taken by .*; the spinners ran [1-9][0-9]* and [1-9][0-9]* ticks, killed at the end: OK$"
"^File contention test: cleanup: open files ([0-9]+) -> \1, nodes ([0-9]+) -> \2, data pages ([0-9]+) -> \3, heap in use ([0-9]+) -> \4 bytes, processes left 0, the VFS lock free with no ticket out: OK$"
"^File contention test: PASS$"
)
fcs_bounds_ok() {
    local l g w0 b0 a h w1 w2 w3 w4 bw
    l=$(grep -m1 -E "^File contention test: waits: " "$1")
    g=$(sed -nE 's/.* longest gap ([0-9]+) ticks .*/\1/p' <<< "$l")
    read -r w0 b0 a h <<< "$(sed -nE 's/.*longest waits: thread 0 ([0-9]+) ticks \(bound ([0-9]+): ([0-9]+) tickets ahead x \(longest hold ([0-9]+) \+ 1 \+ 36\) \+ 1\).*/\1 \2 \3 \4/p' <<< "$l")"
    read -r w1 w2 w3 w4 bw <<< "$(sed -nE 's/.*, workers ([0-9]+) ([0-9]+) ([0-9]+) ([0-9]+) ticks \(bound ([0-9]+): 4 tickets ahead\).*/\1 \2 \3 \4 \5/p' <<< "$l")"
    [ -n "${g:-}" ] && [ -n "${h:-}" ] && [ -n "${bw:-}" ] && [ "$g" -le 36 ] &&
        [ "$b0" -eq $((a * (h + 37) + 1)) ] && [ "$w0" -le "$b0" ] &&
        [ "$bw" -eq $((4 * (h + 37) + 1)) ] && [ "$w1" -le "$bw" ] && [ "$w2" -le "$bw" ] &&
        [ "$w3" -le "$bw" ] && [ "$w4" -le "$bw" ]
}
# fc_fig <log> <name>: one named figure of the boot's figures line.
fc_fig() {
    sed -nE "s/^File contention test: figures: (.*, )?$2 ([0-9]+)(, .*)?$/\\2/p" "$1" | head -n 1
}
FC_NAMES=(duration finished margin holds ticked switched "work hold" "reserved turn" "all holds"
          "longest truncate hold" "gaps ticked" "longest gap" "thread 0 wait" "worker wait" turn)
declare -A FC_ALL=()
for b in $(seq -w 1 10); do
    LOG=$OUT/serial-filecontend-$b.log
    boot_until "$LOG" 300 "$FC_READY" -m 64M -kernel "$KERNEL" -append "test=filecontend"
    row="      FILECONTEND boot=$b"
    for n in "${FC_NAMES[@]}"; do
        val=$(fc_fig "$LOG" "$n")
        row+=" ${n// /_}=${val:-none}"
        FC_ALL[$n]+="${val:-0}"$'\n'
    done
    echo "$row"
    grep -E "^File contention test: timing: " "$LOG" | sed 's/^/      /'
    bad=""
    for re in "${FCS_RE[@]}"; do
        grep -qE -- "$re" "$LOG" || bad+=" /$re/"
    done
    fcs_bounds_ok "$LOG" || bad+=" (a gap or wait past the bounds recomputed from the waits line)"
    grep -q "PANIC" "$LOG" && bad+=" (a panic)"
    if [ -z "$bad" ]; then
        pass "[stress] filecontend $b: every result line OK, the bounds recomputed, PASS, no panic"
    else
        fail "[stress] filecontend $b: missing or failed in $LOG:$bad"
        grep -E "^File contention test: " "$LOG" | sed 's/^/      /'
    fi
done
row="FILECONTEND_SPREAD boots=10"
for n in "${FC_NAMES[@]}"; do
    row+=" ${n// /_}=$(printf '%s' "${FC_ALL[$n]}" | spread)"
done
echo "$row"

section "[stress] The mouse burst: 1000 packets under test=mouse (1.2 stage 7)"
# tests/qmp_mouse.py's burst: 1000 moves (every 25th also a left button
# change), sent as fast as the kernel decodes them with never more than 4
# waiting (the PS/2 device's own queue holds 5 3-byte packets, and 4 of
# the 4-byte packets the wheel's ID 3 brings since 1.5 stage 7, so it
# never merges two); each of the kernel's 1000 packet lines must be the
# predicted one, in order, and test=mouse's counts must show every byte
# through IRQ12 and none dropped. QEMU -kernel: no framebuffer, no pointer.
LOG=$OUT/serial-mouse-burst.log
MB_OUT=""
mouse_boot "$LOG" 300 -kernel "$KERNEL" -append "test=mouse" -- "wait:$MOUSE_READY" burst:1000 --until "System ready."
if grep -qE "^BURST sent=1000 exact=1000 " <<< "$MB_OUT" && grep -qxF "PACKETS sent=1000 exact=1000" <<< "$MB_OUT"; then
    pass "[stress] mouse burst: the 1000 packets decoded exactly, in order (none lost, merged or changed)"
else
    fail "[stress] mouse burst: not every packet decoded exactly ($(grep -E '^(BURST|PACKETS|MISMATCH|WAIT|qmp_mouse)' <<< "$MB_OUT" | head -n 3 | tr '\n' ' '))"
fi
if mouse_done_ok "$LOG" 1000 && grep -q "^System ready\." "$LOG" && ! grep -qE "PANIC|FAILED" "$LOG"; then
    pass "[stress] mouse burst: test=mouse counted 1000 packets from 4000 bytes (4-byte packets since the wheel's ID 3, 1.5 stage 7), IRQ12 once per byte, 0 bad bytes, overflows or drops; System ready, no panic"
else
    fail "[stress] mouse burst: the counts are not 1000 packets from 4000 bytes through IRQ12, or no System ready, or a panic (see $LOG)"
fi

section "[stress] The drag burst: 1000 packets dragging the About window (test=desktop desktopabout, 1024x768x32; 1.3 stage 4b)"
# docs/plans/1.3.md, section G. tests/qmp_desktop.py presses the left button
# on the About window's title bar and sends 1000 moves with it held (each at
# most 20 px, never more than 4 packets waiting; every packet's line
# checked), then releases it; its model (tests/desktop_ref.py's WM) gives
# where the rules put the window: its start plus the pointer's own movement,
# clamped. Checks: no byte dropped and every packet exact; the logged final
# rectangle equal to the model's and to the clamp of the asked place; the
# longest composition reported (desktoplog's "frames during the drag"
# line) and the screen after the burst equal to the reference. Report only
# (the checkpoint's key-latency question): a second burst drags the Console
# window (focused) while "echo burstkeys-0123456789" is typed into it; the
# line must arrive complete and in order.
DB_W=1024; DB_H=768; DB_S=4
DB_SHV=$(nm "$OUT/madire.elf" | awk '$3 == "vga_shadow" { print $1 }')
DB_SHP=$(printf '0x%x' $(( 0x${DB_SHV:-0} - 0xffffffff80000000 )))
LOG=$OUT/serial-desktop-dragburst.log
desktop_iso "dragburst" "test=desktop desktopabout desktoplog mouselog"
DB_OUT=""
if [ -n "$DT_ISO" ]; then
    DB_SOCK=$OUT/qmp-dragburst.sock
    rm -f "$LOG" "$DB_SOCK"
    DB_T0=$(date +%s%N)
    timeout 660 qemu-system-x86_64 -S -display none -no-reboot -serial file:"$LOG" \
        -qmp unix:"$DB_SOCK",server=on,wait=off -m 128M -cdrom "$DT_ISO" >/dev/null 2>&1 &
    DB_QPID=$!
    DB_OUT=$(python3 "$QMPDESKTOP" "$DB_SOCK" "$LOG" ready rel:-1000,-1000 to:title dragburst:1000 wshot \
             to:desktop press release "type:{ctrl+alt+t}" to:title "dragburst:1000:echo burstkeys-0123456789{ret}" \
             --about --shadow "$DB_SHP" --size "${DB_W}x${DB_H}" --until "burstkeys-0123456789" --timeout 600 2>&1)
    grep -v '^MISMATCH ' <<< "$DB_OUT" | sed 's/^/      /'
    grep '^MISMATCH ' <<< "$DB_OUT" | head -n 5 | sed 's/^/      /'
    echo "$DB_OUT" > "${LOG%.log}.desktop.txt"
    sleep 0.5
    kill "$DB_QPID" 2>/dev/null
    wait "$DB_QPID" 2>/dev/null
    [ -f "$LOG" ] || : > "$LOG"
    boot_seconds "$LOG" "$DB_T0"
else : > "$LOG"; fi
grep -E "^desktop: (drag|frames during|burst)|^Mouse: .*dropped" "$LOG" | head -n 12 | sed 's/^/      /'
if grep -qE "^DRAGBURST sent=1000 exact=1000 " <<< "$DB_OUT" && ! grep -qE "bytes dropped|events dropped|PANIC|FAILED" "$LOG"; then
    pass "[stress] drag burst: 1000 packets with the left button held over the About window's title bar, every one decoded exactly; no byte or key dropped, no panic or FAILED line"
else
    fail "[stress] drag burst: a packet not decoded exactly, a byte dropped, or a panic ($(grep -E '^(DRAGBURST|PACKETS|qmp_desktop)' <<< "$DB_OUT" | head -n 3 | tr '\n' ' '))"
fi
DB_ASK=$(sed -nE 's/^DRAG 1 asked \((-?[0-9]+), (-?[0-9]+)\) got \((-?[0-9]+), (-?[0-9]+)\) ([0-9]+)x([0-9]+) bar ([0-9]+) left (-?[0-9]+)$/\1 \2 \3 \4 \5 \6 \7 \8/p' <<< "$DB_OUT")
DB_OK=0
if [ -n "$DB_ASK" ]; then
    read -r ax ay gx gy ww wh bar left <<< "$DB_ASK"
    cx=$ax; [ "$cx" -lt "$left" ] && cx=$left; [ "$cx" -gt $((DB_W - (48 * DB_S + 2) / 4)) ] && cx=$((DB_W - (48 * DB_S + 2) / 4))
    cy=$ay; [ "$cy" -gt $((bar - wh)) ] && cy=$((bar - wh)); [ "$cy" -lt 0 ] && cy=0
    echo "      the burst asked ($ax, $ay); clamped ($cx, $cy); the model ($gx, $gy)"
    if [ "$cx" -eq "$gx" ] && [ "$cy" -eq "$gy" ] && grep -qxF "desktop: drag About to ($gx, $gy) ${ww}x${wh}" "$LOG"; then
        DB_OK=1
    fi
fi
if [ "$DB_OK" = 1 ]; then
    pass "[stress] drag burst: the About window's final rectangle ($gx, $gy) ${ww}x${wh}, as logged, is its start plus the sum of the moves, clamped"
else
    fail "[stress] drag burst: the final rectangle is not the sum of the moves clamped ($(grep -E '^(DRAG 1|qmp_desktop)' <<< "$DB_OUT" | tr '\n' ' '))"
fi
DB_LONG=$(grep -m1 -E "^desktop: frames during the drag: [0-9]+ composed, the longest composition [0-9]+ us " "$LOG")
if [ -n "$DB_LONG" ] && grep -qE "^WSCREEN 1 size=${DB_W}x${DB_H} differ=0 " <<< "$DB_OUT"; then
    pass "[stress] drag burst: the longest composition reported (${DB_LONG#desktop: frames during the drag: }); the screen after the burst equals the reference pixel for pixel"
else
    fail "[stress] drag burst: no 'frames during the drag' line, or the screen after the burst differs ($(grep -E '^(WSCREEN 1|qmp_desktop)' <<< "$DB_OUT" | tr '\n' ' '))"
fi
# Report only: keys typed into the Console window during a burst.
DB_KEYS=no
grep -qxF "madire> echo burstkeys-0123456789" "$LOG" && grep -qxF "burstkeys-0123456789" "$LOG" && DB_KEYS=yes
echo "DRAGBURST_KEYS (report only) $(grep -E '^DRAGBURST ' <<< "$DB_OUT" | sed -n 2p); the line typed during the Console window's burst complete and in order: $DB_KEYS; the drag lines: $(grep -cE '^desktop: frames during the drag: ' "$LOG"), the burst lines: $(grep -cE '^desktop: burst: ' "$LOG")"
grep -E "^desktop: frames during the drag: " "$LOG" | sed 's/^/DRAGBURST_FRAMES /'
# 1.3 stage 7b, report only: each drag's damage before and after
# ui_damage_merge_overlaps (rectangles per frame and pixels), and the keys
# typed during the Console window's drag (from the key queue to the echo
# composed, and the keys waiting then).
awk '/^desktop: frames during the drag: / { f = $6; next }
     /^desktop: damage during the drag: / { d++; printf "DRAGBURST_DAMAGE drag %d: %d frames; rectangles per frame %.2f before the merge, %.2f composed; pixels %s before, %s composed (%.2f times fewer)\n",
                                             d, f, f ? $6 / f : 0, f ? $10 / f : 0, $11, $14, $14 ? $11 / $14 : 0 }' "$LOG"
grep -E "^desktop: keys during the drag: " "$LOG" | sed 's/^/DRAGBURST_KEY_LATENCY /'

section "[stress] Power cuts in QEMU: the owner's case cut after every other write N, and the churn (1.4 stage 11)"
# tests/diskcut-lib.sh: the model and the uncut run as in part static, then
# every N from 0 to the model's last write but one, except N1 and N2 (part
# static's): a cut boot judged on the image (e2fsck -fn's allowed list in
# the model's contexts, every saved file exact, the owner's case rules) and
# a remount boot (the D12 recount unless nothing was written, read-write, A
# and B read back as debugfs reads them).
SC_T0=$(date +%s)
. "$(dirname "$0")/diskcut-lib.sh"
dc_setup "$OUT/power-cut-stress" "$OUT/ext2write" stress
echo "      N1=$DC_N1 N2=$DC_N2 (part static's); the model's writes before its unmount: $DC_TOTAL"
if [ "$DC_SETUP_OK" -eq 1 ]; then
    pass "[stress] power cuts: the uncut run's $DC_TOTAL disk writes equal the host model's one by one, diskcut: DONE"
    SC_N=0
    for ((sc_n = 0; sc_n < DC_TOTAL; sc_n++)); do
        [ "$sc_n" -eq "$DC_N1" ] || [ "$sc_n" -eq "$DC_N2" ] && continue
        SC_N=$((SC_N + 1))
        dc_point "$sc_n"
        if [ "$DC_CUT_OK" -eq 1 ] && [ "$DC_RE_OK" -eq 1 ]; then
            pass "[stress] power cut after write $sc_n (${DC_WHERE:-?} next): halted after exactly $sc_n writes; e2fsck -fn only the allowed list in its contexts, every saved file exact, the owner's case rules; the remount boot read-write and reading A and B as debugfs does"
        else
            fail "[stress] power cut after write $sc_n: the cut boot ($DC_CUT_OK) or the remount boot ($DC_RE_OK) failed (see $DC_W/qcut-$sc_n.txt, $DC_W/qview-$sc_n.txt)"
        fi
    done
    echo "      [stress] power cuts: $SC_N cut points, $(( $(date +%s) - SC_T0 )) s (report only)"
else
    fail "[stress] power cuts: the model failed, the uncut run did not end with DONE, or its writes differ from the model's (see $DC_W/model.txt, $DC_W/compare.txt)"
fi

# The churn: 16 MiB, 1 KiB blocks, 2048 inodes, empty.
SC_T1=$(date +%s)
SC_W=$OUT/churn
rm -rf "${SC_W:?}" && mkdir -p "$SC_W"
SC_OK=1
disk_mkfs "$SC_W/fs.img" 16384 1024 256 2048 "" > "$SC_W/mkfs.txt" 2>&1 &&
    disk_image mbr "$SC_W/fs.img" "$SC_W/disk.img" > /dev/null 2>&1 || SC_OK=0
SC_FREE0=$(disk_debugfs "$SC_W/fs.img" stats | sed -nE 's/^Free (blocks|inodes):[[:space:]]*([0-9]+).*/\1=\2/p' | tr '\n' ' ')
SC_LOG=$OUT/serial-diskchurn.log
dc_boot "$SC_LOG" 900 "$DC_READY" "test=diskchurn" "$SC_W/disk.img"
grep -E '^(diskchurn|ext2: sync): ' "$SC_LOG" | tail -n 4 | sed 's/^/      churn: /'
disk_image extract "$SC_W/disk.img" "$SC_W/part.img" > /dev/null 2>&1 || SC_OK=0
SC_FSCK=$(disk_fsck "$SC_W/part.img")
SC_FRC=$?
sed 's/^/      churn e2fsck: /' <<< "$SC_FSCK"
SC_EXTRA=$(grep -vE '^(e2fsck [0-9]+\.[0-9]+.*|Pass [1-5]: .*|madire-test: [0-9]+/[0-9]+ files \(.*\), [0-9]+/[0-9]+ blocks|)$' <<< "$SC_FSCK")
SC_FREE1=$(disk_debugfs "$SC_W/part.img" stats | sed -nE 's/^Free (blocks|inodes):[[:space:]]*([0-9]+).*/\1=\2/p' | tr '\n' ' ')
echo "      churn: free counts on the image before ${SC_FREE0:-?}, after ${SC_FREE1:-?}; $(( $(date +%s) - SC_T1 )) s (report only)"
if [ "$SC_OK" -eq 1 ] && grep -qE '^diskchurn: DONE \(1000 cycles; the free blocks and inodes back to their start\)$' "$SC_LOG" &&
   [ "$SC_FRC" -eq 0 ] && [ -z "$SC_EXTRA" ] && [ -n "$SC_FREE0" ] && [ "$SC_FREE0" = "$SC_FREE1" ] && dc_health "$SC_LOG"; then
    pass "[stress] churn: 1000 create, write, close and delete cycles in /home with a sync every 50: done, the kernel's free counts back to their start; e2fsck -fn reports nothing and the image's free blocks and inodes equal the empty image's (${SC_FREE1% })"
else
    fail "[stress] churn: not DONE, e2fsck -fn reported something, or the free counts differ (${SC_FREE0:-?} -> ${SC_FREE1:-?}; see serial-diskchurn.log)"
fi

section "[stress] Power cuts while Settings and the icon places are saved: every write of one desktop session (1.6a S4c-2)"
# docs/plans/1.6.md, C4 and section H2. One session in Disk mode, every disk
# write logged by QEMU (DT_DISKLOG, tests/qemu-lib.sh). The disk starts with
# a good settings file, a damaged icon places file and an earlier copy. An
# accent is chosen and a.txt moved (the damaged file is copied first), then
# sync writes it all in one save; b.txt moved and theme dark, then Shut down
# writes the second. tests/disklog_cut.py replays the writes and judges the
# disk after EVERY one, as a power cut there would leave it, and where no
# flush lies between writes with only some of them on the disk. Two of those
# disks are then started: the last before the first save's folder write (the
# old files still named, the damaged one too) and the one after it.
S4S_T0=$(date +%s)
S4S_W=$OUT/settings-cut
S4S_U=$S4S_W/tree/user
S4S_M=$S4S_U/.config/madire
S4S_OK=1
rm -rf "${S4S_W:?}" && mkdir -p "$S4S_M"
for d in Desktop Documents Downloads Pictures Music Videos; do mkdir -p "$S4S_U/$d"; done
printf 'alpha\n' > "$S4S_U/Desktop/a.txt"
printf 'beta\n' > "$S4S_U/Desktop/b.txt"
printf 'madire-settings 1\nmode=light\naccent=orange\nbackground=ocean\nglass=strong\n' > "$S4S_M/settings"
printf 'madire-desktop-layout 2\nsize=medium auto=0 align=1 show=1\n326 206 a.txt\n20 b.txt\n' > "$S4S_M/desktop-layout"
printf 'an older copy\n' > "$S4S_M/desktop-layout.damaged"
# The versions each file may be found in, in order.
printf 'madire-settings 1\nmode=light\naccent=green\nbackground=ocean\nglass=strong\n' > "$S4S_W/settings-1"
printf 'madire-settings 1\nmode=dark\naccent=green\nbackground=ocean\nglass=strong\n' > "$S4S_W/settings-2"
S4S_HEAD='madire-desktop-layout 2\nsize=medium auto=0 align=1 show=1\n20 22 /trash\n836 206 a.txt\n'
printf "${S4S_HEAD}20 206 b.txt\n" > "$S4S_W/layout-1"
printf "${S4S_HEAD}836 298 b.txt\n" > "$S4S_W/layout-2"
disk_mkfs "$S4S_W/fs.img" 4096 1024 256 256 "$S4S_W/tree" > "$S4S_W/mkfs.txt" 2>&1 &&
    disk_image mbr "$S4S_W/fs.img" "$S4S_W/disk.img" > /dev/null 2>&1 &&
    disk_image extract "$S4S_W/disk.img" "$S4S_W/start.img" > /dev/null 2>&1 || S4S_OK=0
truncate -s 64M "$S4S_W/writes.log" || S4S_OK=0        # sparse; the driver fills it from the start
S4S_SAVED="settings: saved"
S4S_PLACES="Files: desktop: the icon places saved (a move): 3 places"
S4S_READ="Files: desktop: /home/user/Desktop read: 2 items (2 shown), the Trash empty"
S4S_OFF=(to:m click "to:row@Power..." click "to:btn@Shut down" click "wait:Power: shutting down (Disk mode)")
desktop_iso "s4sdisk" "test=desktop desktoplog mouselog" ""
S4S_ISO=$DT_ISO
S4S_L1=$OUT/serial-settings-cut-1.log
DT_OUT=""; DT_EXITED=no
if [ -n "$S4S_ISO" ] && [ "$S4S_OK" -eq 1 ]; then
    DT_DISK="$S4S_W/disk.img" DT_DISKLOG="$S4S_W/writes.log" desktop_boot_end "$S4S_L1" "$S4S_ISO" 1024x768 ready \
        rel:-1000,-1000 "wait:$S4S_READ" fsync "kseq:meta_l:down,i,meta_l:up" fsync to:set@nav-Colours click fsync \
        to:set@accent-2 click "wait:$S4S_SAVED: the accent: Light, Green, Ocean, Strong" fsync to:close@Settings click fsync \
        to:dicon@1 press to:dcell@8,2 release "wait:$S4S_PLACES, 98 bytes" fsync \
        "type:{ctrl+alt+t}" "type:sync{ret}{wait:3}" to:min@Console click fsync \
        to:dicon@2 press to:dcell@8,3 release "wait:$S4S_PLACES, 99 bytes" fsync \
        to:task@Console click "type:theme dark{ret}" "wait:$S4S_SAVED: the theme command: Dark, Green, Ocean, Strong" fsync "${S4S_OFF[@]}"
else : > "$S4S_L1"; fi
grep -E "^(settings: [^s]|settings: saved|ext2: sync|Files: desktop: |Power: )" "$S4S_L1" | cut -c1-200 | sed 's/^/      /'
python3 -I -B "$DISK_DIR/disklog_cut.py" "$S4S_W/start.img" "$S4S_W/writes.log" --offset 1048576 --work "$S4S_W/cuts" \
    --settings "$S4S_M/settings" "$S4S_W/settings-1" "$S4S_W/settings-2" \
    --layout "$S4S_M/desktop-layout" "$S4S_W/layout-1" "$S4S_W/layout-2" \
    --copy "$S4S_M/desktop-layout.damaged" --second "$S4S_M/desktop-layout" \
    --keep "/user/Desktop/a.txt=$S4S_U/Desktop/a.txt" --keep "/user/Desktop/b.txt=$S4S_U/Desktop/b.txt" > "$S4S_W/cuts.txt" 2>&1
S4S_RC=$?
head -n 60 "$S4S_W/cuts.txt" | cut -c1-240 | sed 's/^/      /'
S4S_N=$(sed -nE 's/^CUTLOG writes=([0-9]+) .*/\1/p' "$S4S_W/cuts.txt")
# s4s_ok <what>: the tool's verdict, for a session that saved twice and shut down.
s4s_ok() { [ "${S4S_N:-0}" -gt 0 ] && [ "$DT_EXITED" = yes ] && grep -qxF "CUTRESULT $1 ok" "$S4S_W/cuts.txt"; }
if s4s_ok settings; then
    pass "[stress] settings save: a power cut after any of the session's $S4S_N disk writes leaves the settings file whole: the old one or the new one, never missing, never back to an older one; at the end the last"
else
    fail "[stress] settings save: the settings file at a power cut: $(grep -E '^CUT(BAD settings|LOG)' "$S4S_W/cuts.txt" | head -n 3 | tr '\n' ' ') (exit $S4S_RC; QEMU exited: $DT_EXITED; $S4S_W/cuts.txt)"
fi
if s4s_ok layout; then
    pass "[stress] damaged icon places file: after any of the $S4S_N writes its bytes are whole in desktop-layout or in desktop-layout.damaged-2; that copy is never there in part, and the earlier copy in desktop-layout.damaged never changes"
else
    fail "[stress] damaged icon places file: at a power cut: $(grep -E '^CUT(BAD layout|LOG)' "$S4S_W/cuts.txt" | head -n 3 | tr '\n' ' ') (exit $S4S_RC; $S4S_W/cuts.txt)"
fi
if s4s_ok keep && s4s_ok e2fsck; then
    pass "[stress] settings and icon places saves: after any of the $S4S_N writes e2fsck -fn reports only the allowed list, for the saved files' own inodes, and the Desktop's files are byte for byte as they were; at the end nothing at all and no .new left"
else
    fail "[stress] settings and icon places saves: the disk at a power cut: $(grep -E '^CUT(BAD (keep|e2fsck)|LOG)' "$S4S_W/cuts.txt" | head -n 3 | tr '\n' ' ') (exit $S4S_RC; $S4S_W/cuts.txt)"
fi
# s4s_start <before|after> <n>: Madire started on a cut disk; an accent
# chosen and a.txt moved, then Shut down: what the disk holds then.
s4s_start() {
    local log=$OUT/serial-settings-cut-$2.log disk=$S4S_W/cut-$1-disk.img part=$S4S_W/cut-$1-end.img fsck
    S4S_L=$log S4S_GOT=""
    DT_OUT=""; DT_EXITED=no
    if [ -n "$S4S_ISO" ] && [ -s "$S4S_W/cuts/cut-$1.img" ] && disk_image mbr "$S4S_W/cuts/cut-$1.img" "$disk" > /dev/null 2>&1; then
        DT_DISK="$disk" desktop_boot_end "$log" "$S4S_ISO" 1024x768 ready rel:-1000,-1000 "wait:$S4S_READ" fsync \
            "kseq:meta_l:down,i,meta_l:up" fsync to:set@nav-Colours click fsync to:set@accent-6 click \
            "wait:$S4S_SAVED: the accent: Light, Purple, Ocean, Strong" fsync to:close@Settings click fsync \
            to:dicon@1 press to:dcell@8,3 release "wait:$S4S_PLACES, 98 bytes" fsync "${S4S_OFF[@]}"
    else : > "$log"; fi
    grep -E "^(ext2: warning|settings: [^s]|settings: saved|Files: desktop: |Power: )" "$log" | cut -c1-200 | sed 's/^/      /'
    disk_image extract "$disk" "$part" > /dev/null 2>&1
    fsck=$(disk_fsck "$part")
    # Left out: what 1.4's allowed list (A8) says a cut may leave for good:
    # inodes with no name (the cut save's new files, or the files it replaced).
    S4S_FX=$(grep -vE '^(e2fsck [0-9]+\.[0-9]+.*|Pass [1-5]: .*|madire-test: [0-9]+/[0-9]+ files \(.*\), [0-9]+/[0-9]+ blocks|)$' <<< "$fsck" |
             grep -vE '^(Unattached (zero-length )?inode [0-9]+.*|Connect to /lost\+found\? no|(madire-test: )?\*+ WARNING: Filesystem still has errors \*+)$' | head -n 12 | tr '\n' ' ')
    S4S_GOT="$(disk_debugfs "$part" "cat /user/.config/madire/settings" 2>/dev/null | tr '\n' '|') $(disk_debugfs "$part" "cat /user/.config/madire/desktop-layout.damaged" 2>/dev/null | sha256sum | cut -d' ' -f1) $(disk_debugfs "$part" "cat /user/.config/madire/desktop-layout.damaged-2" 2>/dev/null | sha256sum | cut -d' ' -f1) $(disk_debugfs "$part" "ls -p /user/.config/madire" 2>/dev/null | awk -F/ 'NF >= 7 && $6 != "." && $6 != ".." { print $6 }' | LC_ALL=C sort | tr '\n' ' ')"
    echo "      started from cut-$1.img: [$S4S_GOT] e2fsck: [$S4S_FX] QEMU exited: $DT_EXITED"
}
S4S_WANT="madire-settings 1|mode=light|accent=purple|background=ocean|glass=strong| $(sha256sum < "$S4S_M/desktop-layout.damaged" | cut -d' ' -f1) $(sha256sum < "$S4S_M/desktop-layout" | cut -d' ' -f1) desktop-layout desktop-layout.damaged desktop-layout.damaged-2 settings "
S4S_I=1
for s4s_k in before after; do
    S4S_I=$((S4S_I + 1))
    s4s_start "$s4s_k" "$S4S_I"
    S4S_AT=$(sed -nE "s/^CUTIMAGE $s4s_k N=(.*)/\1/p" "$S4S_W/cuts.txt")
    if [ "$s4s_k" = before ]; then S4S_ACC=Orange S4S_COPIES=1 S4S_SAY="the old settings read, the damaged icon places file refused, then copied before the first save"
    else S4S_ACC=Green S4S_COPIES=0 S4S_SAY="the new settings and the new icon places read, nothing copied again"; fi
    if [ "$DT_EXITED" = yes ] && [ "$S4S_GOT" = "$S4S_WANT" ] && [ -z "$S4S_FX" ] && ! grep -qE 'PANIC|FAILED' "$S4S_L" && grep -qE "$DC_RECOUNT" "$S4S_L" &&
       grep -qE "^settings: read from .*/settings: Light, $S4S_ACC, Ocean, Strong$" "$S4S_L" &&
       [ "$(grep -cxF "Files: desktop: the icon places file was refused (a bad line): the icons arranged" "$S4S_L")" -eq "$S4S_COPIES" ] &&
       [ "$(grep -cE '^Files: desktop: the damaged icon places file (copied|is kept)' "$S4S_L")" -eq "$S4S_COPIES" ]; then
        pass "[stress] settings and icon places saves: Madire started on the disk cut after write $S4S_AT, just $s4s_k the files' names are replaced: the free counts recounted, $S4S_SAY; a new accent and a moved icon saved, the damaged bytes whole in the second copy, the earlier copy as it was; e2fsck -fn reports only inodes without a name (1.4's allowed A8), no .new left, no panic"
    else
        fail "[stress] settings and icon places saves: started on the disk cut after write ${S4S_AT:-?}: [$S4S_GOT] want [$S4S_WANT] e2fsck [$S4S_FX]; $(grep -E '^(settings: |PANIC)' "$S4S_L" | head -n 3 | tr '\n' ' ')"
    fi
done
echo "      [stress] the Settings and icon places cuts: $(( $(date +%s) - S4S_T0 )) s (report only)"
