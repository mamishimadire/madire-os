# Madire OS QEMU tests, part 3 (0.12, stage 0c): [0.10] usersys to
# userchurn, and [0.11]. Sourced by tests/qemu-tests.sh (a full run, or
# --shard 3). Apart from this header and the fixture calls, every line was
# moved unchanged from the single script. 1.3 stage 8: the real ISO's
# session shows the Console window (its screen after clear with the clock
# read from the kernel; the stack's peak after the desktop), and the
# splash-to-desktop handover at 800x600x24 comes at the end. 1.5 stage 10:
# the menus at 800x600x24 (1.3 stage 5) moved unchanged to part 5 (A3).
# 1.5 stage 15e: the handover's rule on the references with the VirtualBox
# desktop group's plan and references (1.3 stage 8) moved unchanged from
# part 5, at the end (docs/plans/1.5.md note (16): part 5 at 925 s).
# 1.5 stage 15f: that section moved unchanged to part 6, at its end
# (docs/plans/1.5.md note (16): part 3 at 896 s in run 47966178236).

fixture_normal_boot     # 0.12: tests/qemu-lib.sh (the normal boot is read below)
# Logs of part 1 that this part reads: the most-modules check reads the 32M
# boot's reserved ranges, the policy (b) checks the thread diagnostics'.
fixture_log "$OUT/serial-mem-32M.log" 10 -m 32M -kernel "$KERNEL"
fixture_log "$OUT/serial-preemptoff.log" 10 -m 32M -kernel "$KERNEL" -append "test=preemptoff"
fixture_log "$OUT/serial-heapthreads.log" 12 -m 32M -kernel "$KERNEL" -append "test=heapthreads"
fixture_log "$OUT/serial-framethreads.log" 12 -m 32M -kernel "$KERNEL" -append "test=framethreads"

section "[0.10] The first system calls: exit, exit_group, getpid, sched_yield, -ENOSYS (test=usersys)"
# The MSRs, read back at every boot (here the normal boot of the first group).
SC=$(grep -m1 -E '^SYSCALL: ' "$OUT/serial-boot.log")
echo "      $SC"
ENTRY=$(nm "$OUT/madire.elf" | awk '$3 == "syscall_entry" { print $1 }')
if grep -qE "^SYSCALL: EFER=0x[0-9a-f]{15}[13579bdf] \(SCE=1\) STAR=0x002b000800000000 LSTAR=0x$ENTRY SFMASK=0x0000000000047700, read back: OK$" <<< "$SC" &&
   [ -n "$ENTRY" ]; then
    pass "[0.10] SYSCALL MSRs read back: EFER.SCE=1, STAR 0x002b000800000000, LSTAR = syscall_entry (0x$ENTRY), SFMASK TF|IF|DF|IOPL|NT|AC"
else
    fail "[0.10] SYSCALL MSRs wrong (${SC:-no line}; syscall_entry 0x${ENTRY:-?})"
fi
LOG=$OUT/serial-usersys.log
boot_text "$LOG" 90 "System ready." "x{ret}version{ret}echo end-of-sys-test{ret}" 0.05 \
    $'\nend-of-sys-test\n' -m 32M -kernel "$KERNEL" -append "test=usersys"
grep -E "^User syscall test: " "$LOG" | grep -vE ': (PASS|FAIL)$|system calls\.\.\.$' | sed 's/^/      /'
for c in "exitcode 0 42" "exitcode 1 43" "exitcode 2 7" "exitcode 3 44" "yield 0 0" "enosys 0 0" "sysregs 0 0"; do
    read -r cp ca cs <<< "$c"
    expect "$LOG" "^User syscall test: $cp $ca \(.*\): process [0-9]+ exited, status $cs \(expected $cs\): OK$" \
                                                      "[0.10] usersys: $cp $ca: the kernel collected exit status $cs"
done
GP=$(grep -m1 -E "^User syscall test: getpid 0 " "$LOG")
GPID=$(sed -nE 's/.*: process ([0-9]+) exited, status ([0-9]+) .*/\1/p' <<< "$GP")
GST=$(sed -nE 's/.*: process ([0-9]+) exited, status ([0-9]+) .*/\2/p' <<< "$GP")
if [ -n "$GPID" ] && [ "$GST" = "$(( GPID & 255 ))" ] && grep -qE ': OK$' <<< "$GP"; then
    pass "[0.10] usersys: getpid returned the kernel's process ID (exit status $GST = PID $GPID & 0xFF)"
else
    fail "[0.10] usersys: getpid wrong (${GP:-no line})"
fi
# 1.0 stage 4: 1024 unknown numbers (1028 until read, close, dup and dup2
# were implemented; enosys skips those four). 1.0 stage 5: 1016 (open,
# stat, fstat, lstat, lseek, ftruncate, openat and newfstatat skipped too).
# 1.0 stage 6: 1007 (getcwd, chdir, rename, mkdir, rmdir, unlink,
# getdents64, mkdirat and unlinkat skipped too).
expect "$LOG" "^User syscall test: system calls made: getpid 3, sched_yield 100, exit 7, exit_group 1, write 4, -ENOSYS 1007: OK$" \
                                                      "[0.10] usersys: exactly the calls made were counted; 1007 unknown numbers (0-1023, x32, >= 2^32, -1, Madire range) gave -ENOSYS"
expect "$LOG" "^User syscall test: spin kept running in ring 3 meanwhile, then was killed: OK$" \
                                                      "[0.10] usersys: another process kept running in ring 3"
TD=$(grep -m1 -E '^User syscall test: [0-9]+ address spaces torn down' "$LOG")
F0=$(sed -nE 's/.*free pages ([0-9]+) -> ([0-9]+),.*/\1/p' <<< "$TD")
F1=$(sed -nE 's/.*free pages ([0-9]+) -> ([0-9]+),.*/\2/p' <<< "$TD")
if grep -qE '^User syscall test: 9 address spaces torn down by their own threads, 0 wrong; .*processes left 0: OK$' <<< "$TD" &&
   [ -n "$F0" ] && [ "$F0" = "$F1" ]; then
    pass "[0.10] usersys: free pages ($F0 -> $F1), page tables, stack slots, threads and process table exactly restored"
else
    fail "[0.10] usersys: teardown or free pages wrong (${TD:-no line})"
fi
expect "$LOG" "^User syscall test: PASS$"             "[0.10] usersys: PASS"
reject "$LOG" "PANIC"                                 "[0.10] usersys: no crash screen, no panic"
expect "$LOG" "System ready\."                        "[0.10] usersys: System ready afterwards"
expect_next "$LOG" "[0.10] usersys: the console still works afterwards (version)" \
    "^madire> version$" "^Madire OS v$VRE \(64-bit x86-64, Multiboot 1\)$"
LOG=$OUT/serial-usersys-smap.log
boot "$LOG" 60 -m 32M -cpu qemu64,+smep,+smap -kernel "$KERNEL" -append "test=usersys"
expect "$LOG" "^User syscall test: PASS$"             "[0.10] usersys with SMEP and SMAP on: PASS"
reject "$LOG" "PANIC"                                 "[0.10] usersys with SMEP and SMAP on: no crash screen, no panic"
expect "$LOG" "System ready\."                        "[0.10] usersys with SMEP and SMAP on: System ready afterwards"

section "[0.10] System calls with pointer arguments: write, nanosleep, bad pointers (test=userio)"
LOG=$OUT/serial-userio.log
boot_text "$LOG" 90 "System ready." "x{ret}version{ret}echo end-of-io-test{ret}" 0.05 \
    $'\nend-of-io-test\n' -m 32M -kernel "$KERNEL" -append "test=userio"
grep -E "^(User I/O test: |\[pid )" "$LOG" | grep -vE ': (PASS|FAIL)$|bad pointers\.\.\.$|^\[pid [0-9]+\] [a-z]{100}$' | sed 's/^/      /'
# uio_pid <case text>: the process ID of a case, from its result line
uio_pid() { grep -m1 -E "^User I/O test: $1.*: process [0-9]+ exited" "$LOG" | sed -nE 's/.*: process ([0-9]+) exited.*/\1/p'; }
for c in "hello 0" "hello 1" "hello 2" "sleep 0" "sleep 1" "badptr 0" "isolate 1" "isolate 2"; do
    expect "$LOG" "^User I/O test: $c \(.*\): process [0-9]+ exited, status 0 \(expected 0\): OK$" \
                                                      "[0.10] userio: $c exited with status 0 (every result it checked was right)"
done
P=$(uio_pid "hello 0")
expect "$LOG" "^\[pid $P\] Hello from user mode$"     "[0.10] userio: hello's line in the log, prefixed [pid $P]"
P=$(uio_pid "hello 1")
expect "$LOG" "^\[pid $P\] A\?\[2JB\?C\?D\?E\?F\?G$" \
                                                      "[0.10] userio: ESC, BEL, CR, TAB, DEL and 0xFF written by a program reach the log as '?'"
expect "$LOG" "^\[pid $P\] Process 99 'spin' ended by CPU exception 13 \(#GP General Protection Fault\); the kernel continues$" \
                                                      "[0.10] userio: a fake kernel line written by a program carries its [pid $P] prefix"
reject "$LOG" "^Process 99 "                          "[0.10] userio: no unprefixed fake kernel line in the log"
n=$(LC_ALL=C grep -cE '^\[pid [0-9]+\] .*[^ -~]' "$LOG")
if [ "$n" -eq 0 ]; then pass "[0.10] userio: no program line in the log holds a byte outside 0x20-0x7E"
else fail "[0.10] userio: $n program lines hold control or non-ASCII bytes"; fi
P=$(uio_pid "hello 2")
nl=$(grep -cE "^\[pid $P\] " "$LOG")
nc=$(grep -E "^\[pid $P\] " "$LOG" | sed -E "s/^\[pid $P\] //" | tr -d '\n' | wc -c)
n100=$(grep -cE "^\[pid $P\] [a-z]{100}$" "$LOG")
if [ "$nl" -eq 41 ] && [ "$nc" -eq 4096 ] && [ "$n100" -eq 40 ]; then
    pass "[0.10] userio: a 5000-byte write took 4096 bytes (short count), logged as 40 lines of 100 and one of 96"
else
    fail "[0.10] userio: 5000-byte write logged as $nl lines, $nc characters ($n100 of 100)"
fi
expect "$LOG" "^User I/O test: nanosleep 100 ms: 10 ticks asked for, 1[01] slept: OK$" \
                                                      "[0.10] userio: nanosleep 100 ms = 10 ticks, slept 10 or 11"
P=$(uio_pid "sleep 1")
expect "$LOG" "^\[pid $P\] sleep: wrong results: 0$"  "[0.10] userio: nanosleep argument errors: -EINVAL (tv_nsec 1e9 and -1, tv_sec -1), -EFAULT (NULL, kernel, across the top), 0 for 0, rem never written"
P=$(uio_pid "badptr 0")
BL=$(grep -E "^\[pid $P\] " "$LOG")
if [ "$BL" = "[pid $P] badptr: valid write
[pid $P] xxxxxxx
[pid $P] badptr: wrong results: 0" ]; then
    pass "[0.10] userio: badptr: every bad pointer gave -EFAULT (bad fd -EBADF) and logged nothing; only its 3 valid writes reached the log"
else
    fail "[0.10] userio: badptr's log lines: $(echo "$BL" | tr '\n' '|')"
fi
n=$(grep -cE "^\[pid [0-9]+\] isolate: foreign values seen: 0$" "$LOG")
if [ "$n" -eq 2 ]; then pass "[0.10] userio: two isolate processes at the same addresses, at the same time, each saw only its own data"
else fail "[0.10] userio: $n of 2 isolate processes saw only their own data"; fi
expect "$LOG" "^User I/O test: spin kept running in ring 3 meanwhile, then was killed: OK$" \
                                                      "[0.10] userio: another process kept running in ring 3"
TD=$(grep -m1 -E '^User I/O test: [0-9]+ address spaces torn down' "$LOG")
F0=$(sed -nE 's/.*free pages ([0-9]+) -> ([0-9]+),.*/\1/p' <<< "$TD")
F1=$(sed -nE 's/.*free pages ([0-9]+) -> ([0-9]+),.*/\2/p' <<< "$TD")
if grep -qE '^User I/O test: 9 address spaces torn down by their own threads, 0 wrong; .*processes left 0: OK$' <<< "$TD" &&
   [ -n "$F0" ] && [ "$F0" = "$F1" ]; then
    pass "[0.10] userio: free pages ($F0 -> $F1), page tables, stack slots, threads and process table exactly restored"
else
    fail "[0.10] userio: teardown or free pages wrong (${TD:-no line})"
fi
expect "$LOG" "^User I/O test: PASS$"                 "[0.10] userio: PASS"
reject "$LOG" "PANIC"                                 "[0.10] userio: no crash screen, no panic"
expect "$LOG" "System ready\."                        "[0.10] userio: System ready afterwards"
expect_next "$LOG" "[0.10] userio: the console still works afterwards (version)" \
    "^madire> version$" "^Madire OS v$VRE \(64-bit x86-64, Multiboot 1\)$"
LOG=$OUT/serial-userio-smap.log
boot "$LOG" 60 -m 32M -cpu qemu64,+smep,+smap -kernel "$KERNEL" -append "test=userio"
expect "$LOG" "^User I/O test: PASS$"                 "[0.10] userio with SMEP and SMAP on: PASS (copy_from_user's stac/clac)"
reject "$LOG" "PANIC"                                 "[0.10] userio with SMEP and SMAP on: no crash screen, no panic"
expect "$LOG" "System ready\."                        "[0.10] userio with SMEP and SMAP on: System ready afterwards"

section "[0.10] User processes under preemption: per-process longest turn (test=userpreempt)"
thread_diag userpreempt 40
grep -E "^User preemption test: " "$LOG" | grep -vE ': (PASS|FAIL)$|for 3 seconds\.\.\.$' | sed 's/^/      /'
n=$(grep -cE "^User preemption test: spin [0-3] \(.*\): process [0-9]+, thread [0-9]+: longest turn [0-6] ticks \(at most 6\), [0-9]+ ticks run, preempted [0-9]+ times, back in ring 3 [1-9][0-9]* times: OK$" "$LOG")
if [ "$n" -eq 5 ]; then pass "[0.10] userpreempt: each of the 5 user processes (2 pure loops, getpid, sched_yield, nanosleep) had a longest turn of at most 6 ticks"
else fail "[0.10] userpreempt: $n of 5 user processes within 6 ticks (policy (a) rule: STOP and report)"; fi
expect "$LOG" "^User preemption test: kernel frame thread: longest turn [0-9]+ ticks .*, 0 tag mismatches: OK$" \
                                                      "[0.10] userpreempt: the frame-allocating kernel thread ran alongside, no frame handed out twice (its longest turn logged)"
# 0.11: the record covers every thread the test started (it is reset at the
# start), so its ticks must be the largest of the six per-thread figures.
LT=$(grep -E "^User preemption test: (spin [0-9]+ \(.*\): process [0-9]+, thread [0-9]+|kernel frame thread): longest turn [0-9]+ ticks" "$LOG" |
     sed -nE 's/.*: longest turn ([0-9]+) ticks.*/\1/p' | sort -n | tail -1)
owner_check "userpreempt" "User preemption test" "$LT"
expect "$LOG" "^User preemption test: all killed; free pages ([0-9]+) -> \1, .*processes left 0: OK$" \
                                                      "[0.10] userpreempt: all killed; free pages, tables, stacks, threads and process table restored"
expect "$LOG" "^User preemption test: PASS$"          "[0.10] userpreempt: PASS"
reject "$LOG" "PANIC"                                 "[0.10] userpreempt: no panic"
expect "$LOG" "System ready\."                        "[0.10] userpreempt: System ready afterwards"

# 1.5 stage 15a: the [0.10] process churn (test=userchurn) moved unchanged
# to part 5.

section "[0.11] ELF checks on the host: the built programs and the malformed fixtures"
# The kernel's own elf_core.c, built as a host tool (build/elfcheck), on the
# 28 built programs (19 until stage 2b added lines, 20 until 1.0 stage 4
# added fdops and fdhold, 22 until stage 5 added fileio, fileerr and bigio,
# 25 until stage 6 added dirops, 26 until stage 7 added args, 27 until
# stage 8 added fsmake) and on
# fixtures made from hello.elf by tests/elf-fixtures.py (one broken rule
# each; manifest.txt holds the exact reason each must be refused with). No
# kernel uses elf_core yet (stage 1).
ELFCHECK=$OUT/elfcheck
FIX=$OUT/elf-fixtures
EC=$("$ELFCHECK" "$OUT"/user/*.elf 2>&1)
nprog=$(ls "$OUT"/user/*.elf 2>/dev/null | wc -l)
nok=$(grep -cE '^[a-z0-9_]+\.elf: OK, [1-4] segments, [0-9]+ pages, entry 0x400[0-9a-f]{3}$' <<< "$EC")
if [ "$nprog" -eq 28 ] && [ "$nok" -eq 28 ]; then pass "[0.11] elfcheck: all 28 built programs accepted"
else fail "[0.11] elfcheck: $nok of $nprog built programs accepted: $(grep -v ': OK' <<< "$EC" | head -3)"; fi
expect_line=$(grep -E '^hello\.elf: ' <<< "$EC")
echo "      $expect_line"
if [ "$expect_line" = "hello.elf: OK, 2 segments, 3 pages, entry 0x400000" ]; then
    pass "[0.11] elfcheck: hello's load plan exact (2 segments, 3 pages, entry 0x400000)"
else
    fail "[0.11] elfcheck: hello's plan: ${expect_line:-none}"
fi
rm -rf "$FIX"
if python3 "$(dirname "$0")/elf-fixtures.py" "$OUT/user/hello.elf" "$FIX" && [ "$(wc -l < "$FIX/manifest.txt")" -eq 30 ]; then
    pass "[0.11] elf-fixtures.py: 30 fixtures made from hello.elf (29 malformed, 1 unchanged)"
else
    fail "[0.11] elf-fixtures.py: fixtures not made"
fi
while IFS=$'\t' read -r name want; do
    got=$("$ELFCHECK" "$FIX/$name.elf" 2>&1)
    if [ "$want" = "OK" ]; then
        ok=0; grep -qE "^$name\.elf: OK, " <<< "$got" && ok=1
    else
        ok=0; [ "$got" = "$name.elf: refused: $want" ] && ok=1
    fi
    if [ "$ok" -eq 1 ]; then pass "[0.11] elfcheck fixture $name: ${want}"
    else fail "[0.11] elfcheck fixture $name: got '${got}', expected '${want}'"; fi
done < "$FIX/manifest.txt"

section "[0.11] Program modules found at boot (QEMU -initrd; nothing loaded yet)"
# Every boot module that is not a test module is a program candidate: named
# from its command line, checked by elf_core, kept (at most 8) or refused,
# one line each on serial and in dmesg, never on the screen.
PROGS7="hello spin exitcode nullptr sleep getpid yield"
PM=""
for p in $PROGS7; do PM+="${PM:+,}$OUT/user/$p.elf"; done
LOG=$OUT/serial-progmod.log
boot_text "$LOG" 60 "System ready." "x{ret}dmesg 9999{ret}echo end-of-progmod-test{ret}" 0.05 \
    $'\nend-of-progmod-test\n' -m 32M -kernel "$KERNEL" -initrd "$PM"
grep -E '^Program module' "$LOG" | head -8 | sed 's/^/      /'
n=1
for p in $PROGS7; do
    size=$(stat -c%s "$OUT/user/$p.elf")
    hp=$("$ELFCHECK" "$OUT/user/$p.elf" | sed -nE 's/^[a-z0-9_]+\.elf: OK, ([0-9]+) segments, ([0-9]+) pages, entry (0x[0-9a-f]+)$/\1 segments, \2 pages, entry \3/p')
    if [ -n "$hp" ] && grep -qxF "Program module $n '$p': $size bytes, ELF checked: $hp" "$LOG"; then
        pass "[0.11] program module $n '$p' accepted ($size bytes), its plan the same as the host elfcheck's ($hp)"
    else
        fail "[0.11] program module $n '$p': no line 'Program module $n '$p': $size bytes, ELF checked: ${hp:-?}'"
    fi
    n=$((n + 1))
done
expect "$LOG" "^Program modules: 7 accepted, 0 refused \(at most 8\)$" "[0.11] program modules: 7 accepted, 0 refused"
reject "$LOG" "^Boot module [0-9]"                   "[0.11] program modules: no 'Boot module' line (they are not test modules)"
expect_in_order "$LOG" "[0.11] program modules: the lines are in dmesg" \
    "^madire> dmesg 9999$" "^Program module 1 'hello': " "^Program module 7 'yield': " "^Program modules: 7 accepted"
reject "$LOG" "PANIC"                                "[0.11] program modules: no panic"
expect "$LOG" "System ready\."                       "[0.11] program modules: System ready"
# 1.0 stage 8 (report only, decides no check): the agreed size of dmesg, the
# bytes printed between the first "madire> dmesg 9999" line and the next
# line starting "madire>" (lines as the console printed them, each with its
# newline).
echo "DMESG_BYTES=$(LC_ALL=C awk '!on && $0 == "madire> dmesg 9999" { on = 1; next } on && /^madire>/ { exit } on { n += length($0) + 1 } END { print n + 0 }' "$LOG")"

# The screen's message line (row 23) shows nothing about program modules.
LOG=$OUT/serial-progmod-screen.log
SOCK=$OUT/qmp.sock
rm -f "$LOG" "$SOCK"
timeout 40 qemu-system-x86_64 -display none -no-reboot -serial file:"$LOG" \
    -qmp unix:"$SOCK",server=on,wait=off -m 32M -kernel "$KERNEL" -initrd "$PM" >/dev/null 2>&1 &
QPID=$!
for i in $(seq 60); do grep -q "System ready\." "$LOG" 2>/dev/null && break; sleep 0.5; done
if python3 "$QMPSCREEN" "$SOCK" "$OUT/screen-progmod.bin" --log "$LOG" --wait '^System ready\.' 1 \
       --not-row 23 'Program module|Boot module|ELF' > "$OUT/screen-progmod.txt" 2>&1 &&
   grep -q "^Program modules: 7 accepted" "$LOG"; then
    pass "[0.11] program modules: nothing about them on the screen (row 23 read from the VGA buffer)"
else
    fail "[0.11] program modules: screen check failed (see $OUT/screen-progmod.txt)"
fi
# 1.2 stage 10b: "display" on a -kernel boot (VGA text). The first key,
# x, opens the console and is not typed (as at every boot since 0.5).
python3 "$QMPKEYS" "$SOCK" "$LOG" "System ready." --text "x{wait:1}display{ret}" --gap 0.05 \
    --done "Screen:  VGA text 80x25" --done-timeout 20 >/dev/null 2>&1
expect_lines "$LOG" "[1.2] display under -kernel (VGA text): 'display' typed after the key that opens the console shows Screen:  VGA text 80x25" \
    "^madire> display$" "^Screen:  VGA text 80x25$"
kill "$QPID" 2>/dev/null; wait "$QPID" 2>/dev/null

# The 30 fixtures as modules, 10 per boot (each module takes 2 of the 32
# reserved ranges): each refused with its exact reason, the kernel going on.
mapfile -t FXN < <(cut -f1 "$FIX/manifest.txt")
mapfile -t FXW < <(cut -f2 "$FIX/manifest.txt")
for batch in 0 1 2; do
    PM=""
    for k in $(seq 0 9); do PM+="${PM:+,}$FIX/${FXN[$((batch * 10 + k))]}.elf"; done
    LOG=$OUT/serial-progmod-fixtures-$batch.log
    boot "$LOG" 20 -m 32M -kernel "$KERNEL" -initrd "$PM"
    acc=0; ref=0
    for k in $(seq 0 9); do
        name=${FXN[$((batch * 10 + k))]}; want=${FXW[$((batch * 10 + k))]}; n=$((k + 1))
        size=$(stat -c%s "$FIX/$name.elf")
        if [ "$want" = "OK" ]; then
            acc=$((acc + 1)); line="Program module $n '$name': $size bytes, ELF checked: "
            got=$(grep -F "$line" "$LOG" | head -1)
        else
            ref=$((ref + 1)); line="Program module $n '$name': $size bytes, refused: $want"
            got=$(grep -xF "$line" "$LOG" | head -1)
        fi
        if [ -n "$got" ]; then pass "[0.11] fixture module $name: ${want}"
        else fail "[0.11] fixture module $name: no line '$line'"; fi
    done
    if grep -qxF "Program modules: $acc accepted, $ref refused (at most 8)" "$LOG" &&
       grep -q "System ready\." "$LOG" && ! grep -q "PANIC" "$LOG"; then
        pass "[0.11] fixture modules, boot $((batch + 1)) of 3: $acc accepted, $ref refused; System ready, no panic"
    else
        fail "[0.11] fixture modules, boot $((batch + 1)) of 3: summary, System ready or no-panic missing"
    fi
done

# Names: a duplicate and three bad names refused; the rest kept.
LOG=$OUT/serial-progmod-names.log
U=$OUT/user
boot "$LOG" 20 -m 32M -kernel "$KERNEL" \
    -initrd "$U/hello.elf,$U/spin.elf hello,$U/spin.elf Bad-Name,$U/spin.elf abcdefghijklmnop,$U/spin.elf one two,$U/getpid.elf"
grep -E '^Program module' "$LOG" | sed 's/^/      /'
expect "$LOG" "^Program module 1 'hello': [0-9]+ bytes, ELF checked: " "[0.11] names: 'hello' from the path accepted"
expect "$LOG" "^Program module 2 'hello': [0-9]+ bytes, refused: duplicate name$" "[0.11] names: a second 'hello' (second word) refused as a duplicate"
expect "$LOG" "^Program module 3: refused: bad name \('.*Bad-Name'\)$" "[0.11] names: 'Bad-Name' (capitals, '-') refused"
expect "$LOG" "^Program module 4: refused: bad name \('.*'\)$" "[0.11] names: a 16-character name refused"
expect "$LOG" "^Program module 5: refused: bad name \('.*one two'\)$" "[0.11] names: three words refused"
expect "$LOG" "^Program module 6 'getpid': [0-9]+ bytes, ELF checked: " "[0.11] names: 'getpid' after the refusals accepted"
expect "$LOG" "^Program modules: 2 accepted, 4 refused \(at most 8\)$" "[0.11] names: 2 accepted, 4 refused"

# The most modules a boot can take: 32 reserved ranges, of which a -kernel
# boot without modules uses BASE; each module adds 2 (itself and its name)
# and the module table 1. 13 programs: 8 kept, 5 refused (at most 8); one
# module more no longer fits the reservation table (the protected
# reserve.c refuses it at boot: a documented limit, unchanged).
BASE=$(sed -nE 's/^Memory initialization: .*\(([0-9]+) reserved ranges.*/\1/p' "$OUT/serial-mem-32M.log" | head -1)
MAXMOD=$(( (32 - ${BASE:-32} - 1) / 2 ))
echo "      reserved ranges without modules: ${BASE:-?}; modules that fit: $MAXMOD"
ALL13="badptr enosys exitcode fpu getpid hello int80 isolate kread kwrite nullptr privileged sleep"
PM=""
for p in $(echo $ALL13 | cut -d' ' -f1-"$MAXMOD"); do PM+="${PM:+,}$U/$p.elf"; done
LOG=$OUT/serial-progmod-max.log
boot "$LOG" 20 -m 32M -kernel "$KERNEL" -initrd "$PM"
RR=$(sed -nE 's/^Memory initialization: .*\(([0-9]+) reserved ranges.*/\1/p' "$LOG" | head -1)
echo "      $MAXMOD modules: ${RR:-?} reserved ranges (limit 32)"
if [ "$MAXMOD" -eq 13 ] && [ -n "$RR" ] && [ "$RR" -eq $(( BASE + 1 + 2 * MAXMOD )) ] && [ "$RR" -le 32 ]; then
    pass "[0.11] most modules: 13 modules take $RR of the 32 reserved ranges ($BASE + 1 + 2 x 13)"
else
    fail "[0.11] most modules: $MAXMOD modules, ${RR:-?} reserved ranges (base ${BASE:-?})"
fi
na=$(grep -cE "^Program module [0-9]+ '[a-z0-9_]+': [0-9]+ bytes, ELF checked: " "$LOG")
nf=$(grep -cE "^Program module (9|1[0-3]) '[a-z0-9_]+': [0-9]+ bytes, refused: more than 8 program modules$" "$LOG")
if [ "$na" -eq 8 ] && [ "$nf" -eq 5 ] && grep -q "^Program modules: 8 accepted, 5 refused (at most 8)$" "$LOG" &&
   grep -q "System ready\." "$LOG"; then
    pass "[0.11] most modules: the first 8 programs kept, modules 9-13 refused (more than 8 program modules); System ready"
else
    fail "[0.11] most modules: $na kept, $nf refused as over the limit"
fi
LOG=$OUT/serial-progmod-over.log
boot "$LOG" 15 -m 32M -kernel "$KERNEL" -initrd "$PM,$U/stackover.elf"
if grep -q "Memory: cannot reserve kernel and boot data: too many reserved ranges\." "$LOG" &&
   ! grep -q "System ready" "$LOG"; then
    pass "[0.11] most modules: a 14th module exceeds the 32 reserved ranges and is stopped at boot (documented limit)"
else
    fail "[0.11] most modules: 14 modules did not stop at the reservation limit"
fi

section "[0.11] The default boot entry loads 7 programs (the real ISO)"
# The default entry's program modules (0.13: limine.conf's "module_path:
# boot():/boot/prog/<name>.elf" lines, each with "module_string: <name>");
# make iso copies exactly those files. The normal-boot logs (the real ISO
# and the keylog test ISO) must show all 7 accepted, nothing refused.
ISOPROGS="hello spin exitcode nullptr sleep getpid lines"
CFGPROGS=$(awk '/^ *module_path: boot\(\):\/boot\/prog\/[a-z0-9_]+\.elf$/ { p = $2; sub(/.*\//, "", p); sub(/\.elf$/, "", p); next }
                /^ *module_string: / && p != "" { if ($2 == p) printf "%s%s", (n++ ? " " : ""), p; p = "" }' "$OUT/limine.conf")
ISOFILES=$(ls "$OUT/isodir/boot/prog" 2>/dev/null | sed 's/\.elf$//' | sort | tr '\n' ' ' | sed 's/ $//')
if [ "$CFGPROGS" = "$ISOPROGS" ] && [ "$ISOFILES" = "$(tr ' ' '\n' <<< "$ISOPROGS" | sort | tr '\n' ' ' | sed 's/ $//')" ]; then
    pass "[0.11] ISO: the boot menu loads the 7 programs ($CFGPROGS) and the ISO holds exactly those files"
else
    fail "[0.11] ISO: limine.conf modules '$CFGPROGS', ISO files '$ISOFILES'"
fi
LOG=$OUT/serial-boot.log
grep -E '^Program module|^Memory initialization|^Free pages|^Paging tables|walk-check: PASS|Paging self-test: PASS' "$LOG" | sed 's/^/      /'
n=1
for p in $ISOPROGS; do
    size=$(stat -c%s "$OUT/user/$p.elf")
    expect "$LOG" "^Program module $n '$p': $size bytes, ELF checked: [1-4] segments, [0-9]+ pages, entry 0x400000$" \
                                                  "[0.11] normal boot: module $n '$p' accepted ($size bytes)"
    n=$((n + 1))
done
expect "$LOG" "^Program modules: 7 accepted, 0 refused \(at most 8\)$" "[0.11] normal boot: 7 program modules accepted, none refused"
expect "$KLOG" "^Program modules: 7 accepted, 0 refused \(at most 8\)$" "[0.11] keylog test ISO: the same 7 program modules accepted"
RR=$(sed -nE 's/^Memory initialization: .*\(([0-9]+) reserved ranges.*/\1/p' "$LOG" | head -1)
# 1.6a R2 (CHANGED, C4): 8 modules, the interface font's as well (22, was 20).
if [ "${RR:-0}" -eq $(( 5 + 1 + 2 * 8 )) ]; then
    pass "[0.11] normal boot: 22 reserved ranges (5 without modules + the module table + 2 x 8: 7 programs and the interface font)"
else
    fail "[0.11] normal boot: ${RR:-?} reserved ranges, expected 22"
fi
LOG=$OUT/serial-iso-screen.log
SOCK=$OUT/qmp.sock
rm -f "$LOG" "$SOCK"
# 1.2 stage 10b (D2): the real ISO boots in graphics, so its screen is a
# framebuffer and 0xB8000 holds nothing it shows. Row 23 is read from the
# console's cell grid instead: the kernel's vga_shadow (its address in
# madire.elf), whose cells have the VGA buffer's layout and hold the text
# boot screen behind the splash (kernel/display/splash.h).
CELLS_V=$(nm "$OUT/madire.elf" | awk '$3 == "vga_shadow" { print $1 }')
CELLS_P=$(printf '0x%x' $(( 0x${CELLS_V:-0} - 0xffffffff80000000 )))
echo "      the console's cell grid (vga_shadow) at 0x${CELLS_V:-?} (physical $CELLS_P)"
timeout 60 qemu-system-x86_64 -display none -no-reboot -serial file:"$LOG" \
    -qmp unix:"$SOCK",server=on,wait=off -cdrom "$ISO" >/dev/null 2>&1 &
QPID=$!
for i in $(seq 80); do grep -q "System ready\." "$LOG" 2>/dev/null && break; sleep 0.5; done
if [ -n "$CELLS_V" ] &&
   python3 "$QMPSCREEN" "$SOCK" "$OUT/screen-iso.bin" --log "$LOG" --wait '^System ready\.' 1 \
       --addr "$CELLS_P" --not-row 23 'Program module|Boot module|ELF' > "$OUT/screen-iso.txt" 2>&1 &&
   grep -q "^Program modules: 7 accepted" "$LOG"; then
    pass "[0.11] normal boot: no module line on the screen (row 23 read from the console's cell grid)"
else
    fail "[0.11] normal boot: screen check failed (see $OUT/screen-iso.txt)"
fi
# 1.2 stage 10b: "display" on the real ISO (graphics). The first key, x,
# closes the splash and opens the console, and is not typed (decision 17;
# the same key path as the text boot screen's since 0.5); every later key
# is typed: "madire> display" exactly, no x before it.
# 1.3 stage 8: the real ISO shows the desktop at System ready (the default
# path): the first key opens the Console window instead, not typed, and
# "display" in it gives the same two lines (the window's grid has the
# screen's scale and cells).
python3 "$QMPKEYS" "$SOCK" "$LOG" "System ready." --text "x{ctrl+alt+t}{wait:1}display{ret}" --gap 0.05 \
    --done "Scale:   100 % (console: 80x25 cells of 8x16 pixels)" --done-timeout 20 >/dev/null 2>&1
expect_lines "$LOG" "[1.2] display on the real ISO (graphics): 'display' typed whole after Ctrl+Alt+T opens the Console window shows Screen:  framebuffer 1024x768, 32 bits per pixel and Scale:   100 % (console: 80x25 cells of 8x16 pixels)" \
    "^madire> display$" "^Screen:  framebuffer 1024x768, 32 bits per pixel$" \
    "^Scale:   100 % \(console: 80x25 cells of 8x16 pixels\)$"
reject "$LOG" "^madire> (x|t)|PANIC|events dropped" \
    "[1.2] real ISO (graphics): x and Ctrl+Alt+T were not typed (no madire> x, no t); no panic, no dropped key"
# The console's screen right after "clear" against tests/screen_ref.py's
# reference for it, the one the VirtualBox graphics group compares its
# screenshot with (scripts/vbox-acceptance.ps1): proven here on the
# kernel's own rendering. 1.3 stage 8: the desktop with the Console window
# (focused, the grid right after clear, no pointer: no mouse movement), the
# clock read from the kernel's own string while the guest is stopped (the
# real ISO logs no clock: the stage 8 decision Q3; one retry only if the
# string changed); VirtualBox masks the clock's cells instead.
python3 "$QMPKEYS" "$SOCK" "$LOG" "System ready." --text "clear{ret}" --gap 0.05 \
    --done "console: cleared" --done-timeout 20 >/dev/null 2>&1
sleep 1
CLOCK_V=$(nm "$OUT/madire.elf" | awk '$3 == "clock" { print $1 }')
CLOCK_P=$(printf '0x%x' $(( 0x$(head -n 1 <<< "${CLOCK_V:-0}") - 0xffffffff80000000 )))
echo "      desktop.c's clock at 0x${CLOCK_V:-?} (physical $CLOCK_P; $(grep -c . <<< "$CLOCK_V") symbol(s) named clock)"
SREF=$(python3 "$(dirname "$0")/screen_ref.py" check-desktop-console "$SOCK" "$CLOCK_P" 2>&1)
echo "      $SREF"
if grep -qE "^DESKTOP_CONSOLE size=1024x768 differ=0 " <<< "$SREF"; then
    pass "[1.2] real ISO (graphics): the Console window's screen after clear equals tests/screen_ref.py's reference pixel for pixel, the clock drawn from the kernel's clock string (the VirtualBox graphics group's reference)"
else
    fail "[1.2] real ISO (graphics): the Console window after clear differs from tests/screen_ref.py's reference ($SREF)"
fi
# 1.3 stage 8: the kernel stack's peak after thread 0 composed the desktop
# and the Console window ("mem"'s last row; the [0.8] check of the boot
# reads the line logged at System ready, before the desktop starts).
python3 "$QMPKEYS" "$SOCK" "$LOG" "System ready." --text "mem{ret}" --gap 0.05 \
    --done "Kernel stack:  " --done-timeout 20 >/dev/null 2>&1      # mem's padded row (the boot's line has one space)
sleep 1
ISO_PEAK=$(awk '/^madire> mem$/ { on = 1 } on && /^Kernel stack: +[0-9]+ bytes at peak, of 16384$/ { print $3; exit }' "$LOG")
echo "      the kernel stack after the desktop: peak ${ISO_PEAK:-?} bytes"
if [ -n "$ISO_PEAK" ] && [ "$ISO_PEAK" -gt 0 ] && [ "$ISO_PEAK" -lt 16384 ]; then
    pass "[1.3] real ISO: the kernel stack's peak after thread 0 composed the desktop and the Console window ('mem'): 0 < peak < 16 KiB ($ISO_PEAK bytes)"
else
    fail "[1.3] real ISO: no 'mem' stack row after the desktop, or its peak out of range (${ISO_PEAK:-missing})"
fi
kill "$QPID" 2>/dev/null; wait "$QPID" 2>/dev/null

section "[0.11] ELF programs loaded into processes (test=elfrun)"
# One loading path: built-in images and ELF modules both become load plans.
# Each module program with a built-in twin must give the twin's result; two
# isolate instances run at once; no user page is a module page; the modules
# are unchanged afterwards; every fixture is refused again at load.
ER8="hello spin exitcode nullptr getpid sleep isolate lines"
PM=""
for p in $ER8; do PM+="${PM:+,}$OUT/user/$p.elf"; done
for cpu in default smep; do
    LOG=$OUT/serial-elfrun.log
    CPUARG=()
    label="elfrun"
    if [ "$cpu" = "smep" ]; then
        LOG=$OUT/serial-elfrun-smap.log
        CPUARG=(-cpu qemu64,+smep,+smap)
        label="elfrun with SMEP and SMAP on"
    fi
    boot "$LOG" 60 -m 32M "${CPUARG[@]}" -kernel "$KERNEL" -initrd "$PM" -append "test=elfrun"
    grep -E "^ELF run test: " "$LOG" | grep -vE ': (PASS|FAIL)$|against their built-in twins\.\.\.$' | sed 's/^/      /'
    if [ "$cpu" = "default" ]; then
        for n in hello exitcode getpid sleep spin; do
            expect "$LOG" "^ELF run test: $n: built-in process [0-9]+ [a-z ]+ \(-?[0-9]+\); module process [0-9]+ [a-z ]+ \(-?[0-9]+\); ring-3 returns [0-9]+, [0-9]+: OK$" \
                                              "[0.11] elfrun: '$n' from its module gives the same result as the built-in image"
        done
        expect "$LOG" "^ELF run test: nullptr: built-in process [0-9]+ killed by a CPU exception \(14\) at RIP (0x[0-9a-f]{16}); module process [0-9]+ killed by a CPU exception \(14\) at RIP \1, the same instruction: OK$" \
                                              "[0.11] elfrun: 'nullptr' from its module faults at the same instruction as the built-in image (#PF at address 0)"
        HL=$(grep -m1 -E '^ELF run test: hello: ' "$LOG")
        P1=$(sed -nE 's/.*built-in process ([0-9]+) .*/\1/p' <<< "$HL"); P2=$(sed -nE 's/.*module process ([0-9]+) .*/\1/p' <<< "$HL")
        if [ -n "$P1" ] && [ -n "$P2" ] && grep -qx "\[pid $P1\] Hello from user mode" "$LOG" &&
           grep -qx "\[pid $P2\] Hello from user mode" "$LOG"; then
            pass "[0.11] elfrun: hello's output the same from both (processes $P1 and $P2)"
        else
            fail "[0.11] elfrun: hello's output missing (processes ${P1:-?} and ${P2:-?})"
        fi
        expect "$LOG" "^ELF run test: 6 module programs compared with their built-in twins$" \
                                              "[0.11] elfrun: all 6 twins compared"
        expect "$LOG" "^ELF run test: isolate 1 and isolate 2 \(module, same addresses, at once\): processes [0-9]+ and [0-9]+ exited \(0\) and exited \(0\), each saw only its own data: OK$" \
                                              "[0.11] elfrun: two instances of one module program isolated"
        expect "$LOG" "^ELF run test: [1-9][0-9]* loads, [1-9][0-9]* pages mapped, 0 of them inside a boot module: OK$" \
                                              "[0.11] elfrun: every user page a fresh frame, none inside a boot module"
        expect "$LOG" "^ELF run test: checksums of 8 modules after the programs ran and wrote their data: 0 changed: OK$" \
                                              "[0.11] elfrun: all 8 modules unchanged after the programs ran"
        expect "$LOG" "^ELF run test: cleanup: free pages ([0-9]+) -> \1, kernel page tables ([0-9]+) -> \2, stack slots ([0-9]+) -> \3, live threads ([0-9]+) -> \4, processes left 0: OK$" \
                                              "[0.11] elfrun: cleanup exact"
    fi
    expect "$LOG" "^ELF run test: longest turn taken by thread [0-9]+ '[^']+' \(user process [0-9]+\): [0-6] ticks$" \
                                              "[0.11] $label: longest turn a user process's, at most 6 ticks (owner shown)"
    expect "$LOG" "^ELF run test: PASS$"     "[0.11] $label: PASS"
    reject "$LOG" "PANIC"                    "[0.11] $label: no panic"
done

# The fixtures as modules once more, now with test=elfrun: every file refused
# at boot is refused again at load, for the same reason, and never gets an
# address space (so never reaches ring 3); the kernel goes on.
for batch in 0 1 2; do
    PM=""
    for k in $(seq 0 9); do PM+="${PM:+,}$FIX/${FXN[$((batch * 10 + k))]}.elf"; done
    LOG=$OUT/serial-elfrun-fixtures-$batch.log
    boot "$LOG" 30 -m 32M -kernel "$KERNEL" -initrd "$PM" -append "test=elfrun"
    nref=0
    for k in $(seq 0 9); do
        name=${FXN[$((batch * 10 + k))]}; want=${FXW[$((batch * 10 + k))]}
        [ "$want" = "OK" ] && continue
        nref=$((nref + 1))
        if grep -qxF "ELF run test: refused file '$name' (module $((k + 1))): process $(grep -m1 -oE "^ELF run test: refused file '$name' \(module [0-9]+\): process [0-9]+" "$LOG" | grep -oE '[0-9]+$') load failed: $want (at boot: $want): OK" "$LOG" &&
           grep -qE "^Process [0-9]+ '$name': load failed: " "$LOG"; then
            pass "[0.11] elfrun fixture $name: refused again at load ($want)"
        else
            fail "[0.11] elfrun fixture $name: not refused again at load with '$want'"
        fi
    done
    expect "$LOG" "^ELF run test: $nref refused files refused again at load, 0 address spaces built for them: OK$" \
                                              "[0.11] elfrun fixtures, boot $((batch + 1)) of 3: $nref refused again, no address space built"
    expect "$LOG" "^ELF run test: PASS$"     "[0.11] elfrun fixtures, boot $((batch + 1)) of 3: PASS"
    reject "$LOG" "PANIC"                    "[0.11] elfrun fixtures, boot $((batch + 1)) of 3: no panic"
done

section "[0.11] Policy (b): preempt_enable switches at once, turns stay within 6 ticks"
# turn_bound <label> <log> <line prefix>: the "longest turn taken by" line
# names the thread, and its turn is at most 6 ticks (a slice of 5 plus the
# rest of one guarded section). Policy (b) rule: a turn over 6 ticks is a
# STOP, never a relaxed bound.
turn_bound() {
    local ow t
    ow=$(grep -E "^$3: longest turn taken by " "$2" | tail -1)
    echo "      ${ow:-no owner line}"
    t=$(sed -nE "s/^$3: longest turn taken by thread [0-9]+ '[^']+' \((kernel thread|user process [0-9]+)\): ([0-9]+) ticks$/\2/p" <<< "$ow")
    if [ -n "$t" ] && [ "$t" -le 6 ]; then
        pass "[0.11] $1: longest turn $t ticks (at most 6), its owner named"
    else
        fail "[0.11] $1: longest turn ${t:-?} ticks or no owner (${ow:-none}); over 6 is a STOP"
    fi
}
# Logs of the [0.9] and [0.10] groups above, read again.
turn_bound framethreads "$OUT/serial-framethreads.log" "Frame threads test"
turn_bound heapthreads "$OUT/serial-heapthreads.log" "Heap threads test"
LOG=$OUT/serial-userpreempt.log
kf=$(grep -E "^User preemption test: kernel frame thread: longest turn " "$LOG")
echo "      ${kf:-no kernel frame thread line}"
t=$(sed -nE "s/^User preemption test: kernel frame thread: longest turn ([0-9]+) ticks \(thread [0-9]+ 'frames'; policy \(b\): .*: OK$/\1/p" <<< "$kf")
if [ -n "$t" ] && [ "$t" -le 6 ]; then
    pass "[0.11] userpreempt: the kernel frame thread's longest turn $t ticks (at most 6), the thread named"
else
    fail "[0.11] userpreempt: the kernel frame thread's longest turn ${t:-?} ticks or not named; over 6 is a STOP"
fi
LOG=$OUT/serial-preemptoff.log
# 0.11 stage 4a (test-only change): 0 or 1 tick after the release, and the
# switch recorded at the release (by preempt_enable, or by the timer
# interrupt right after it, as a preemption). A tick that lands at the
# release must not fail a correct kernel; the strict proof of policy (b)
# is the next check.
po=$(grep -E "^Preemptoff test: switch at the release: by " "$LOG")
echo "      ${po:-no switch-at-release line}"
pa=$(sed -nE "s/^Preemptoff test: switch at the release: by (preempt_enable|the timer interrupt right after it); preemptions ([0-9]+) -> ([0-9]+)$/\2 \3/p" <<< "$po")
if grep -qE "^Preemptoff test: switch within one tick after the release: released at tick [0-9]+, other thread ran at tick [0-9]+: [01] tick\(s\) later \(at most 1\): OK$" "$LOG" &&
   [ -n "$pa" ] && [ "${pa#* }" -gt "${pa% *}" ]; then
    pass "[0.11] preemptoff: the other thread runs 0 or 1 tick after the release, the switch recorded at the release"
else
    fail "[0.11] preemptoff: no switch recorded at the release within 1 tick (${po:-none})"
fi
expect "$LOG" "^Preemptoff test: switch inside preempt_enable at the release \(policy \(b\)\): yes: OK$" \
                                              "[0.11] preemptoff: the switch happens inside the releasing preempt_enable"
po=$(grep -E "^Preemptoff test: thread [0-9]+ 'other': longest turn " "$LOG")
echo "      ${po:-no per-thread line}"
t=$(sed -nE "s/^Preemptoff test: thread [0-9]+ 'other': longest turn ([0-9]+) ticks; .*/\1/p" <<< "$po")
if [ -n "$t" ] && [ "$t" -le 6 ]; then pass "[0.11] preemptoff: the other thread's longest turn $t ticks (at most 6)"
else fail "[0.11] preemptoff: the other thread's longest turn ${t:-?} ticks; over 6 is a STOP"; fi
# The holder's turn is the test's own guarded section: exempt, by name.
ow=$(grep -E "^Preemptoff test: longest turn taken by " "$LOG")
t=$(sed -nE "s/^Preemptoff test: longest turn taken by thread [0-9]+ 'holder' \(kernel thread\): ([0-9]+) ticks$/\1/p" <<< "$ow")
if [ -n "$t" ] && [ "$t" -ge 20 ] && [ "$t" -le 21 ]; then
    pass "[0.11] preemptoff holder: deliberate 20-tick hold, exempt (its turn $t ticks, the test's own guarded section)"
else
    fail "[0.11] preemptoff holder: the longest turn is not the holder's 20-tick hold (${ow:-none})"
fi

section "[0.11] Threads that live in guarded sections (test=preemptlong)"
thread_diag preemptlong 15
grep -E "^Preemptlong test: " "$LOG" | grep -vE ': (PASS|FAIL)$|for 3 seconds\.\.\.$' | sed 's/^/      /'
expect "$LOG" "^Preemptlong test: create: 4 threads that keep preemption disabled until each next tick: OK$" \
                                              "[0.11] preemptlong: 4 threads created"
for i in 0 1 2 3; do
    expect "$LOG" "^Preemptlong test: long$i: thread [0-9]+: (9[5-9]|100)\.[0-9]% in guarded sections \([0-9]+\), ([5-9]|[1-9][0-9]+) turns, longest turn [0-6] ticks \(at most 6\): OK$" \
                                              "[0.11] preemptlong: long$i over 95% in guarded sections, at least 5 turns, longest turn at most 6 ticks"
done
expect "$LOG" "^Preemptlong test: everything returned: free pages ([0-9]+) -> \1, .*: OK$" \
                                              "[0.11] preemptlong: everything returned"
turn_bound preemptlong "$LOG" "Preemptlong test"
expect "$LOG" "^Preemptlong test: PASS \("   "[0.11] preemptlong: PASS"
reject "$LOG" "PANIC|MISMATCH"               "[0.11] preemptlong: no panic, no mismatch"
expect "$LOG" "System ready\."               "[0.11] preemptlong: System ready afterwards"

section "[0.11] Console: run, run -b and ps (a console session through QMP)"
# Four program modules; the console waits for a foreground program (keys
# are ignored meanwhile, hence the pauses) and collects it, then prompts.
LOG=$OUT/serial-run.log
PM=""
for p in hello exitcode nullptr spin; do PM+="${PM:+,}$OUT/user/$p.elf"; done
S="x{ret}"
S+="run hello{ret}{wait:1}"
S+="run exitcode{ret}{wait:1}"
S+="run nullptr{ret}{wait:1}"
S+="run -b spin{ret}{wait:1}"
S+="ps{ret}"
S+="run nosuch{ret}"
S+="run hello x{ret}{wait:1}"                       # 1.0 stage 7: hello runs (and refuses 'x')
S+="echo end-of-run-test{ret}"
boot_text "$LOG" 90 "System ready." "$S" 0.05 $'\nend-of-run-test\n' -m 32M -kernel "$KERNEL" -initrd "$PM"
grep -E "^madire> (run|ps)|^\[process |^run: |^PID |^ *[0-9]+  (running|ended) |^[0-9]+ process|Hello from user mode|'nullptr' ended by" "$LOG" | sed 's/^/      /'
expect_in_order "$LOG" "[0.11] run hello: its line in the log, then 'exited, status 0', then the prompt" \
    "^madire> run hello$" "^\[pid [0-9]+\] Hello from user mode$" "^\[process [0-9]+ 'hello' exited, status 0\]$" \
    "^madire> run exitcode$"
expect_in_order "$LOG" "[0.11] run exitcode: 'exited, status 42'" \
    "^madire> run exitcode$" "^\[process [0-9]+ 'exitcode' exited, status 42\]$" "^madire> run nullptr$"
NP=$(sed -nE "s/^\[process ([0-9]+) 'nullptr' ended by #PF at (0x[0-9a-f]{16})\]$/\1 \2/p" "$LOG")
KA=$(sed -nE "s/^Process ${NP% *} 'nullptr' ended by CPU exception 14 \(#PF Page Fault\) at RIP 0x[0-9a-f]+: address (0x[0-9a-f]{16}),.*/\1/p" "$LOG")
if [ -n "$NP" ] && [ "${NP#* }" = "0x0000000000000000" ] && [ "$KA" = "${NP#* }" ]; then
    pass "[0.11] run nullptr: 'ended by #PF at 0x0000000000000000', the address the kernel logged"
else
    fail "[0.11] run nullptr: end line '${NP:-none}', kernel address '${KA:-none}'"
fi
BP=$(sed -nE "s/^\[process ([0-9]+) 'spin' started in the background\]$/\1/p" "$LOG")
expect_in_order "$LOG" "[0.11] run -b spin: started in the background, the prompt at once" \
    "^madire> run -b spin$" "^\[process [0-9]+ 'spin' started in the background\]$" "^madire> ps$"
expect_in_order "$LOG" "[0.11] ps: the thread table as before, then the processes with PID, state and name" \
    "^madire> ps$" "^TID  STATE      TICKS    STACK PEAK    NAME$" "^  0  running +[0-9]+ +[0-9]+/16384   kernel$" \
    "^[0-9]+ threads?$" "^PID  STATE    TID  NAME$" "^ *${BP:-x}  running +[0-9]+  spin$" "^1 process$" \
    "^madire> run nosuch$"
expect_next "$LOG" "[0.11] run nosuch: refused, no program of that name" \
    "^madire> run nosuch$" "^run: no program named 'nosuch'\.$"
# 1.0 stage 7: the words after the name are the program's arguments; the
# program refuses a bad number itself (u_arg: one line, status 2).
expect_in_order "$LOG" "[0.11] run hello x: a bad argument refused (by the program since 1.0: one line, status 2)" \
    "^madire> run hello x$" "^\[pid [0-9]+\] hello: 'x' is not a number from 0 to 4294967295\.$" \
    "^\[process [0-9]+ 'hello' exited, status 2\]$"
# (after the first "run hello": the boot self-test runs hello once too)
n=$(sed -n '/^madire> run hello$/,$p' "$LOG" | grep -cE "^\[pid [0-9]+\] Hello from user mode$")
if [ "$n" -eq 1 ]; then pass "[0.11] run: hello's line exactly once (run nosuch started nothing; hello refused 'x' without it)"
else fail "[0.11] run: hello's line $n times, expected 1"; fi
# The console's own lines (the serial log also holds kernel log lines,
# which never reach the screen).
w=$(grep -E "^madire> |^\[process |^run: |^PID |^TID |^ *[0-9]+  |^[0-9]+ (threads?|process(es)?)$|^end-of-run-test$" "$LOG" |
    awk '{ if (length($0) > m) m = length($0) } END { print m + 0 }')
if grep -q "^end-of-run-test$" "$LOG" && [ "$w" -le 79 ]; then pass "[0.11] run session: every line at most 79 characters (longest $w)"
else fail "[0.11] run session: a line of $w characters (limit 79), or the session did not end"; fi
reject "$LOG" "^key: "                             "[0.11] run session: no key events logged (keylog off)"
reject "$LOG" "PANIC|Screen output from thread"    "[0.11] run session: no panic, no screen-rule violation"

section "[0.11] Console: kill (asks first) and Ctrl+C (a console session through QMP)"
# The boot self-test uses process IDs 1-3, so the first program is 4.
LOG=$OUT/serial-kill.log
PM=""
for p in spin sleep lines; do PM+="${PM:+,}$OUT/user/$p.elf"; done
S="x{ret}"
S+="mem{ret}"
S+="run -b spin{ret}{wait:1}"                        # process 4, in the background
S+="kill 4{ret}no{ret}"
S+="ps{ret}"
S+="kill 4{ret}yes{ret}{wait:1}"
S+="kill 0{ret}kill 99{ret}"
S+="run spin{ret}{wait:1}{ctrl+c}{wait:1}"           # process 5
S+="run sleep 2{ret}{wait:1}{ctrl+c}{wait:1}"        # process 6: a 10 s nanosleep
S+="run lines 65636{ret}{wait:1}{ctrl+c}{wait:1}"    # process 7: 100 lines, 100 ms apart
S+="ps{ret}mem{ret}"
S+="echo end-of-kill-test{ret}"
boot_text "$LOG" 120 "System ready." "$S" 0.05 $'\nend-of-kill-test\n' -m 32M -kernel "$KERNEL" -initrd "$PM"
grep -E "^madire> (run|kill|ps)|^yes/no> |^End process|^Kill cancelled|^kill: |^\[process |^console: (Ctrl\+C|kill confirmed|process [0-9]+ collected)|kill requested while asleep|^ *[0-9]+  (running|ended) |^[0-9]+ process|^Free pages \(now\)" "$LOG" | sed 's/^/      /'
expect "$LOG" "^\[process 4 'spin' started in the background\]$" \
                                              "[0.11] kill session: spin started in the background as process 4"
expect_next "$LOG" "[0.11] kill 4: asks first" \
    "^madire> kill 4$" "^End process 4 'spin'\? Type 'yes' to confirm:$"
expect_in_order "$LOG" "[0.11] kill 4, then 'no': cancelled, and ps still shows process 4 running" \
    "^madire> kill 4$" "^yes/no> no$" "^Kill cancelled\.$" "^madire> ps$" "^PID  STATE    TID  NAME$" \
    "^  4  running +[0-9]+  spin$" "^1 process$"
expect_in_order "$LOG" "[0.11] kill 4, then 'yes': kill confirmed, then its end line before the prompt" \
    "^madire> ps$" "^madire> kill 4$" "^yes/no> yes$" "^console: kill confirmed for process 4$" \
    "^\[process 4 'spin' killed\]$" "^madire> kill 0$"
expect_next "$LOG" "[0.11] kill 0: refused (the kernel, not a process)" \
    "^madire> kill 0$" "^kill: PID 0 is the kernel, not a process\.$"
expect_next "$LOG" "[0.11] kill 99: refused (no such process)" \
    "^madire> kill 99$" "^kill: no process with PID 99\.$"
expect_in_order "$LOG" "[0.11] Ctrl+C on spin: kill requested, then 'killed'" \
    "^madire> run spin$" "^console: Ctrl\+C: kill requested for process 5$" "^\[process 5 'spin' killed\]$" \
    "^madire> run sleep 2$"
expect_in_order "$LOG" "[0.11] Ctrl+C on sleep: its 10 s nanosleep woken early, then 'killed'" \
    "^madire> run sleep 2$" "^Process 6: kill requested while asleep; woken early$" \
    "^console: Ctrl\+C: kill requested for process 6$" "^\[process 6 'sleep' killed\]$"
expect_in_order "$LOG" "[0.11] Ctrl+C on lines: kill requested, then 'killed'" \
    "^madire> run lines 65636$" "^console: Ctrl\+C: kill requested for process 7$" "^\[process 7 'lines' killed\]$"
for p in 5 6 7; do
    t=$(sed -nE "s/^console: process $p collected ([0-9]+) ticks after Ctrl\+C$/\1/p" "$LOG")
    if [ -n "$t" ] && [ "$t" -le 2 ]; then pass "[0.11] Ctrl+C on process $p: the prompt back $t tick(s) later (at most 2)"
    else fail "[0.11] Ctrl+C on process $p: collected ${t:-?} ticks after Ctrl+C (at most 2)"; fi
done
n=$(grep -cE "^\[pid 7\] line [0-9]+ of 100$" "$LOG")
if [ "$n" -lt 100 ]; then pass "[0.11] Ctrl+C on lines: it stopped early ($n of 100 lines written)"
else fail "[0.11] Ctrl+C on lines: all 100 lines written (not stopped)"; fi
expect_in_order "$LOG" "[0.11] ps afterwards: no process left" \
    "^madire> ps$" "^madire> ps$" "^PID  STATE    TID  NAME$" "^0 processes$"
F=$(grep -E "^Free pages \(now\):" "$LOG" | awk '{print $NF}')
F1=$(sed -n 1p <<< "$F"); F2=$(sed -n 2p <<< "$F")
echo "      free pages before the first program ${F1:-?}, after the last ${F2:-?}"
if [ -n "$F1" ] && [ "$F1" = "$F2" ]; then pass "[0.11] kill session: free pages the same before and after (teardown exact)"
else fail "[0.11] kill session: free pages ${F1:-?} before, ${F2:-?} after"; fi
w=$(grep -E "^madire> |^yes/no> |^End process|^Kill cancelled|^kill: |^\[process |^PID |^TID |^ *[0-9]+  |^[0-9]+ (threads?|process(es)?)$|^end-of-kill-test$" "$LOG" |
    awk '{ if (length($0) > m) m = length($0) } END { print m + 0 }')
if grep -q "^end-of-kill-test$" "$LOG" && [ "$w" -le 79 ]; then pass "[0.11] kill session: every line at most 79 characters (longest $w)"
else fail "[0.11] kill session: a line of $w characters (limit 79), or the session did not end"; fi
reject "$LOG" "^key: "                             "[0.11] kill session: no key events logged (keylog off; Ctrl+C never logged as a key)"
reject "$LOG" "PANIC|Screen output from thread"    "[0.11] kill session: no panic, no screen-rule violation"

section "[0.11] Foreground program output on screen, scrollback and Q8 back-pressure"
LOG=$OUT/serial-program-output.log
SOCK=$OUT/qmp-program-output.sock
PM="$OUT/user/hello.elf,$OUT/user/lines.elf,$OUT/test-user/flood.elf"
rm -f "$LOG" "$SOCK" "$OUT"/screen-program-*.bin
timeout 240 qemu-system-x86_64 -display none -no-reboot -serial file:"$LOG" \
    -qmp unix:"$SOCK",server=on,wait=off -m 32M -kernel "$KERNEL" -initrd "$PM" \
    >/dev/null 2>&1 &
QPID=$!
program_text() {
    python3 "$QMPKEYS" "$SOCK" "$LOG" "System ready." --text "$1" --gap 0.05 \
        --done "$2" --done-timeout 90
}
program_keys() {
    python3 "$QMPKEYS" "$SOCK" "$LOG" "System ready." "$1" --gap 0.05 \
        --done "$2" --done-timeout 90
}
program_screen() {
    local name=$1 pattern=$2
    python3 "$QMPSCREEN" "$SOCK" "$OUT/$name.bin" --log "$LOG" --wait "$pattern" 1 \
        > "$OUT/$name.txt" 2>&1
}
screen_width_ok() {
    awk -F'|' '$1 ~ /^row [0-9][0-9]$/ { if (length($2) > 79) bad=1 } END { exit bad }' \
        "$OUT/$1.txt"
}

program_text "x{ret}run hello{ret}" "[process 4 'hello' exited, status 0]"
if program_screen screen-program-hello "^\\[process 4 'hello' exited, status 0\\]$" &&
   grep -qF "Hello from user mode" "$OUT/screen-program-hello.txt" &&
   screen_width_ok screen-program-hello; then
    pass "[0.11] run hello: qmp_screen sees its text on the VGA screen"
else
    fail "[0.11] run hello: text missing from the VGA screen (see $OUT/screen-program-hello.txt)"
fi
if [ "$(grep -cFx '[pid 4] Hello from user mode' "$LOG")" -eq 1 ] &&
   ! grep -qF '[pid 4]' "$OUT/screen-program-hello.txt"; then
    pass "[0.11] run hello: one unchanged [pid 4] serial line, no prefixed duplicate on screen"
else
    fail "[0.11] run hello: serial line missing/duplicated or [pid] prefix reached screen"
fi
program_text "dmesg 100{ret}echo dmesg-output-seen{ret}" "dmesg-output-seen"
expect_in_order "$LOG" "[0.11] run hello: its existing [pid 4] line remains in dmesg" \
    "^madire> dmesg 100$" "^\\[pid 4\\] Hello from user mode$" "^madire> echo dmesg-output-seen$"

program_text "clear{ret}run lines{ret}" "[process 5 'lines' exited, status 0]"
if program_screen screen-program-lines "^\\[process 5 'lines' exited, status 0\\]$" &&
   python3 - "$OUT/screen-program-lines.txt" <<'PY'
import re
import sys

rows = {}
for line in open(sys.argv[1], encoding="utf-8"):
    match = re.match(r"row (\d\d)\|(.*)\|$", line.rstrip("\n"))
    if match:
        rows[int(match.group(1))] = match.group(2)
numbered = {row for row in rows.values() if re.fullmatch(r"line (?:[1-9]|10) of 10", row)}
long_rows = [(row, text) for row, text in rows.items() if text.startswith("long: ")]
letters = "".join(chr(ord("a") + i % 26) for i in range(200))
expected = ["long: " + letters[:73], letters[73:152], letters[152:]]
long_ok = len(long_rows) == 1
if long_ok:
    first = long_rows[0][0]
    long_ok = [rows.get(first + i) for i in range(3)] == expected
controls = "ctl: tab?here bell? esc?[31mred cr?end del?"
ok = ("line 1 of 10" in numbered and "line 10 of 10" in numbered and long_ok and
      controls in rows.values() and max(map(len, rows.values()), default=0) <= 79)
print(f"screen rows: {len(rows)}, longest {max(map(len, rows.values()), default=0)} columns")
print(f"numbered lines: {len(numbered)}, exact 79-column wrapping: {long_ok}, controls: {controls in rows.values()}")
sys.exit(0 if ok else 1)
PY
then
    pass "[0.11] run lines: numbered text, exact 79-column wrap, controls as '?', all screen rows at most 79"
else
    fail "[0.11] run lines: numbered output, wrapping, controls or screen width failed (see $OUT/screen-program-lines.txt)"
fi
if [ "$(grep -cFx '[pid 5] line 1 of 10' "$LOG")" -eq 1 ] &&
   [ "$(grep -cFx '[pid 5] line 10 of 10' "$LOG")" -eq 1 ] &&
   [ "$(grep -cFx '[pid 5] ctl: tab?here bell? esc?[31mred cr?end del?' "$LOG")" -eq 1 ] &&
   [ "$(grep -cFx '[pid 5] lines: done' "$LOG")" -eq 1 ]; then
    pass "[0.11] run lines: serial [pid 5] records each appear once, with no doubled screen copy"
else
    fail "[0.11] run lines: serial records missing or duplicated"
fi

program_text "clear{ret}run -b hello{ret}" "[process 6 'hello' exited, status 0]"
if program_screen screen-program-background "^\\[process 6 'hello' exited, status 0\\]$" &&
   ! grep -qF "Hello from user mode" "$OUT/screen-program-background.txt" &&
   screen_width_ok screen-program-background; then
    pass "[0.11] run -b hello: background program payload never reaches the VGA screen"
else
    fail "[0.11] run -b hello: background output appeared on screen (see $OUT/screen-program-background.txt)"
fi
if [ "$(grep -cFx '[pid 6] Hello from user mode' "$LOG")" -eq 1 ]; then
    pass "[0.11] run -b hello: its serial [pid 6] line remains unchanged and appears once"
else
    fail "[0.11] run -b hello: serial output missing or duplicated"
fi

program_text "clear{ret}run lines 60{ret}" "[process 7 'lines' exited, status 0]"
program_screen screen-program-scroll-bottom "^\\[process 7 'lines' exited, status 0\\]$"
program_keys "shift+pgup" "console: scrolled back:"
if program_screen screen-program-scrollback "^console: scrolled back: " &&
   python3 - "$OUT/screen-program-scroll-bottom.txt" "$OUT/screen-program-scrollback.txt" <<'PY'
import re
import sys

def numbers(path):
    found = []
    for line in open(path, encoding="utf-8"):
        match = re.match(r"row \d\d\|line (\d+) of 60\|$", line.rstrip("\n"))
        if match:
            found.append(int(match.group(1)))
    return found

bottom, back = numbers(sys.argv[1]), numbers(sys.argv[2])
widths = []
for path in sys.argv[1:]:
    for line in open(path, encoding="utf-8"):
        match = re.match(r"row \d\d\|(.*)\|$", line.rstrip("\n"))
        if match:
            widths.append(len(match.group(1)))
ok = bool(bottom and back and min(back) < min(bottom) and max(widths, default=0) <= 79)
print(f"live lines start at {min(bottom) if bottom else 'none'}; scrolled view starts at {min(back) if back else 'none'}")
print(f"longest captured scrollback screen row: {max(widths, default=0)} columns")
sys.exit(0 if ok else 1)
PY
then
    pass "[0.11] Shift+PgUp shows earlier numbered program output from scrollback"
else
    fail "[0.11] Shift+PgUp did not show earlier program output (see $OUT/screen-program-scrollback.txt)"
fi

program_text "x{bs}run flood{ret}" "console: process 8 waiting for output queue"
program_text "{ctrl+c}" "[process 8 'flood' killed]"
expect_in_order "$LOG" "[0.11] Q8 FLOOD: queue filled, then Ctrl+C ended the waiting writer" \
    "^console: process 8 waiting for output queue$" "^console: Ctrl\\+C: kill requested for process 8$" \
    "^\\[process 8 'flood' killed\\]$"
if program_screen screen-program-flood "^\\[process 8 'flood' killed\\]$"; then
    if screen_width_ok screen-program-flood; then
        pass "[0.11] Q8 FLOOD: screen remains readable and every screen row is at most 79 columns"
    else
        fail "[0.11] Q8 FLOOD: a screen row exceeded 79 columns"
    fi
else
    fail "[0.11] Q8 FLOOD: no final screen capture (see $OUT/screen-program-flood.txt)"
fi
program_text "echo q8-console-responsive{ret}ps{ret}" "0 processes"
expect "$LOG" "^q8-console-responsive$" "[0.11] Q8 FLOOD: the prompt accepts another command after Ctrl+C"
expect_in_order "$LOG" "[0.11] Q8 FLOOD: ps shows no leftover process" "^madire> ps$" "^0 processes$"
reject "$LOG" "^key: " "[0.11] program output session: no key events logged"
reject "$LOG" "PANIC|Screen output from thread" "[0.11] program output session: no panic or screen-rule violation"
kill "$QPID" 2>/dev/null
wait "$QPID" 2>/dev/null


# ---- 1.3 stage 3b: the desktop behind test=desktop (tests/qemu-lib.sh) ----

section "[1.3] The desktop at 800x600x24: test=desktop (tests/qmp_desktop.py), desktopnocache, slot 506 (stage 3b)"
# The smallest mode, at 3 bytes per pixel. desktop_case: 8 checks, two boots.
desktop_case 800 800x600x24 100 "desktop at 800x600x24" "resolution: 800x600x24"

# ---- 1.6a R3-1c: the clock's minute turn (the owner's decision, option A) ----

section "[1.6] The clock's minute turn at 800x600x24: one boot started at the test time 00:00:50, the screen after 00:01 (R3-1c)"
# Every other boot starts at QEMU_TEST_RTC (00:00:00) and ends its screens
# before the clock turns, so this boot alone starts 10 s before a minute
# (QEMU_TEST_RTC for this boot only, tests/qemu-watch.sh's -rtc base=): its
# first frame shows 00:00, then the clock turns to 00:01 and only the
# clock's damage is drawn again. At 100 % the 00:00 glyphs reach 1 px left
# of the clock's box (runs 51688668715, 51693301324): the screen after the
# turn equals the reference only if that damage covers them. 1 check.
# A desktop test boot holds its clocks (the next check), so this one boot
# lets the clock run (clockrun).
CT_LOG=$OUT/serial-desktop-clockturn-800.log
desktop_iso "clockturn-800" "test=desktop desktoplog clockrun" "resolution: 800x600x24"
DT_OUT=""
if [ -n "$DT_ISO" ]; then
    QEMU_TEST_RTC=2026-12-01T00:00:50 DT_UNTIL="" desktop_boot "$CT_LOG" "$DT_ISO" 800x600 \
        "trywait:40:desktop: clock 00:01" screen
else : > "$CT_LOG"; fi
grep -E "^Filesystem: clock: |^display: frame |^desktop: clock " "$CT_LOG" | head -n 8 | sed 's/^/      /'
CT_FIRST=$(sed -nE 's/^desktop: clock (.*)$/\1/p' "$CT_LOG" | head -n 1)
if grep -qE "^Filesystem: clock: the RTC read 2026-12-01 00:00:5[0-9] at boot " "$CT_LOG" &&
   [ "$CT_FIRST" = "00:00" ] && grep -qxF "desktop: clock 00:01" "$CT_LOG" &&
   grep -qE "^SCREEN 1 size=800x600 differ=0 clock=00:01 " <<< "$DT_OUT" &&
   ! grep -qE "PANIC|FAILED|MISMATCH" "$CT_LOG"; then
    pass "[1.6] the clock's minute turn at 800x600x24 (scale 100 %): the boot read the RTC at 00:00:5x, its first clock 00:00, then 00:01; the screen after the turn equals tests/desktop_ref.py's rendering pixel for pixel (the old glyphs' edges drawn again)"
else
    fail "[1.6] the clock's minute turn at 800x600x24: no RTC read at 00:00:5x, the first clock not 00:00, no turn to 00:01, or the screen after it differs (first clock '${CT_FIRST}'; $(grep -E '^(SCREEN 1|TRYWAIT|MARKER|qmp_desktop)' <<< "$DT_OUT" | tr '\n' ' '))"
fi

section "[1.6] The held clocks of a desktop test boot at 800x600x24: started at 00:00:50, the taskbar and a file's time after the minute (R3-1c)"
# A test=desktop (or test=perf) boot without clockrun holds the taskbar
# clock at its first read and the file clock at the RTC's read at boot
# (desktop_clock_held, fsys_clock_now), so no screen of a long boot changes
# with the runner's speed (in run 51693301324 20 test boots' clocks turned
# while they ran). Started 10 s before a minute, the boot waits 20 s, then
# its screen still shows 00:00, and a file written from the Console
# window has the time the RTC was read at boot. 1 check.
HC_LOG=$OUT/serial-desktop-clockheld-800.log
HC_HELD="desktop: the clock held at 00:00, file times at the RTC's read at boot (a test boot; clockrun lets them run)"
desktop_iso "clockheld-800" "test=desktop desktoplog" "resolution: 800x600x24"
DT_OUT=""
if [ -n "$DT_ISO" ]; then
    QEMU_TEST_RTC=2026-12-01T00:00:50 DT_UNTIL="held-done" desktop_boot "$HC_LOG" "$DT_ISO" 800x600 \
        "trywait:40:$HC_HELD" "type:{wait:20}" screen \
        "type:{ctrl+alt+t}{wait:1}echo h > /tmp/held.txt{ret}{wait:1}stat /tmp/held.txt{ret}{wait:1}echo held-done{ret}"
else : > "$HC_LOG"; fi
grep -E "^Filesystem: clock: |^desktop: (the )?clock |^Modify: " "$HC_LOG" | head -n 8 | sed 's/^/      /'
HC_RTC=$(sed -nE 's/^Filesystem: clock: the RTC read (2026-12-01 00:00:5[0-9]) at boot .*/\1/p' "$HC_LOG" | head -n 1)
HC_MOD=$(awk '/^madire> stat \/tmp\/held\.txt$/ { on = 1 } on && /^Modify: / { print substr($0, 9); exit }' "$HC_LOG")
echo "      the RTC read at boot '$HC_RTC'; the file's Modify '$HC_MOD'"
if [ -n "$HC_RTC" ] && [ "$HC_MOD" = "$HC_RTC" ] && [ "$(grep -cxF "$HC_HELD" "$HC_LOG")" -eq 1 ] &&
   [ "$(grep -cE '^desktop: clock ' "$HC_LOG")" -ge 1 ] && ! grep -E '^desktop: clock ' "$HC_LOG" | grep -qvxF "desktop: clock 00:00" &&
   grep -qE "^SCREEN 1 size=800x600 differ=0 clock=00:00 " <<< "$DT_OUT" && grep -qxF "held-done" "$HC_LOG" &&
   ! grep -qE "PANIC|FAILED|MISMATCH" "$HC_LOG"; then
    pass "[1.6] the held clocks at 800x600x24: started at 00:00:50, 20 s after the first frame the screen still shows 00:00 (held once, every clock line 00:00) and equals the reference pixel for pixel; a file written then has the time the RTC was read at boot ($HC_MOD)"
else
    fail "[1.6] the held clocks at 800x600x24: no held line, a clock line other than 00:00, the screen differs, or the file's time '$HC_MOD' is not the RTC's at boot '$HC_RTC' ($(grep -E '^(SCREEN 1|TRYWAIT|UNTIL|qmp_desktop)' <<< "$DT_OUT" | tr '\n' ' '))"
fi

section "[1.3] Windows at 800x600x24: the About window (test=desktop desktopabout), drag, clamp, close, desktopnosurface (stage 4a)"
# desktop_about_case (tests/qemu-lib.sh): 13 checks, two boots.
desktop_about_case 800 800x600x24 100 "windows at 800x600x24" "resolution: 800x600x24"

section "[1.3] The Console window at 800x600x24: a key opens it, commands, Shift+PgUp, hide and show, focus, desktopnosurface (stage 4b)"
# desktop_console_case (tests/qemu-lib.sh): 7 checks, two boots.
desktop_console_case 800 800x600x24 100 "Console window at 800x600x24" "resolution: 800x600x24"

# ---- 1.3 stage 7b: the console keys (decision 16; docs/commands.md) ----

section "[1.3] Console keys: Ctrl+L, A, E, K, U and W in the Console window at 800x600x24 and the full-screen console; scrollback first (stage 7b)"
# One typed line uses every key, at the start, the middle and the end:
# "ho beta", Ctrl+A, "zzz ", Ctrl+U (gives "ho beta"), "ec", Ctrl+E,
# " gamma junk", Ctrl+W twice (gives "echo beta "), "delta", Left 6 times,
# Ctrl+K (gives "echo beta"), Left twice, Ctrl+L (the screen cleared, the
# line and its cursor on the top row), "-": the line run is "echo be-ta".
# Then "echo sbk", Ctrl+A, Shift+PgUp (scrolled back), Ctrl+E (back to the
# live view first, then the end of the line), "x": "echo sbkx". The same
# keys in the Console window (test=desktop desktoplog; the screens against
# the reference drawn from vga_shadow, row 0 of the grid read from it) and
# on the full-screen console (the default boot; row 0 read from the VGA
# text screen by tests/qmp_screen.py). 8 checks, two boots.
CK_LINE='ho beta{ctrl+a}zzz {ctrl+u}ec{ctrl+e} gamma junk{ctrl+w}{ctrl+w}delta{left}{left}{left}{left}{left}{left}{ctrl+k}{left}{left}{ctrl+l}-{wait:2}'
CK_SB='echo sbk{ctrl+a}{shift+pgup}{wait:2}{ctrl+e}x{ret}'
CK_CLEARED="console: Ctrl+L: screen cleared, the input line kept"
# ck_lines <log> <label>: the two lines run, their output, and the scrollback order.
ck_lines() {
    local log=$1 label=$2
    if grep -A1 -xF "madire> echo be-ta" "$log" | grep -qxF "be-ta" &&
       [ "$(grep -cE '^madire> ' "$log")" -eq 2 ] && ! grep -E "^(madire> |console: )" "$log" | grep -qE "zzz|gamma|junk|delta"; then
        pass "[1.3] console keys, $label: Ctrl+A, Ctrl+U, Ctrl+E, Ctrl+W (twice), Ctrl+K and Ctrl+L in one typed line give the line 'echo be-ta', run with its output; the deleted words never logged"
    else
        fail "[1.3] console keys, $label: the edited line is not 'echo be-ta' with its output ($(grep -E '^madire> ' "$log" | head -n 3 | tr '\n' ' '))"
    fi
    expect_in_order "$log" "[1.3] console keys, $label: in scrollback Ctrl+E first returns to the live view, then acts (the line run is 'echo sbkx')" \
        "^madire> echo be-ta$" "^console: scrolled back: line [0-9]+ of [0-9]+, top '" "^console: back at the bottom$" \
        "^madire> echo sbkx$" "^sbkx$"
}
# The Console window (800x600x24, part 3's mode).
CK_LOG=$OUT/serial-desktop-conskeys-800.log
CK_SHV=$(nm "$OUT/madire.elf" | awk '$3 == "vga_shadow" { print $1 }')
CK_SHP=$(printf '0x%x' $(( 0x${CK_SHV:-0} - 0xffffffff80000000 )))
desktop_iso "conskeys-800" "test=desktop desktoplog" "resolution: 800x600x24"
DT_OUT=""
if [ -n "$DT_ISO" ]; then
    DT_UNTIL="" desktop_boot "$CK_LOG" "$DT_ISO" 800x600 ready windowed "type:{ctrl+alt+t}" wshot \
        "type:$CK_LINE" "wait:$CK_CLEARED" wshot "type:{ret}" "wait:be-ta" \
        "type:$CK_SB" "wait:sbkx" wshot --shadow "$CK_SHP"
else : > "$CK_LOG"; fi
grep -E "^console: |^desktop: (open|focus)|^Desktop: a key" "$CK_LOG" | head -n 12 | sed 's/^/      /'
grep -E "^GRID " <<< "$DT_OUT" | sed 's/^/      /'
if [ "$(grep -cxF "$CK_CLEARED" "$CK_LOG")" -eq 1 ] &&
   grep -qE "^GRID 2 crc=[0-9a-f]+ row0='madire> echo be-ta' " <<< "$DT_OUT" &&
   grep -qE "^WSCREEN 2 size=800x600 differ=0 " <<< "$DT_OUT"; then
    pass "[1.3] console keys, the Console window: Ctrl+L clears the screen and keeps the typed line and its cursor (row 0 of the grid 'madire> echo be-ta', the '-' typed after it at the kept cursor); logged once by a fixed line; the window equals the reference pixel for pixel"
else
    fail "[1.3] console keys, the Console window: Ctrl+L did not keep the line on row 0, was not logged once, or the screen differs ($(grep -E '^(WSCREEN 2|GRID 2|qmp_desktop)' <<< "$DT_OUT" | tr '\n' ' '))"
fi
ck_lines "$CK_LOG" "the Console window"
if grep -qE "^WSCREEN 1 size=800x600 differ=0 " <<< "$DT_OUT" && grep -qE "^WSCREEN 3 size=800x600 differ=0 " <<< "$DT_OUT" &&
   grep -qxF "Desktop: Ctrl+Alt+T opened the Console window" "$CK_LOG" &&
   grep -qE "^EVENTS predicted=([0-9]+) logged=\1 same=yes$" <<< "$DT_OUT" &&
   ! grep -qE "^key: " "$CK_LOG" && ! grep -qE "PANIC|FAILED|events dropped|bytes dropped" "$CK_LOG"; then
    pass "[1.3] console keys, the Console window: the window opened by Ctrl+Alt+T and the screen after the scrollback key equal the reference pixel for pixel; every window line as predicted; no key logged, no panic, FAILED line or drop"
else
    fail "[1.3] console keys, the Console window: $(grep -E '^(WSCREEN 1|WSCREEN 3|EVENTS|qmp_desktop)' <<< "$DT_OUT" | tr '\n' ' ')"
fi
# The full-screen console (the default boot, VGA text).
CK_LOG=$OUT/serial-conskeys-fullscreen.log
SOCK=$OUT/qmp-conskeys.sock
rm -f "$CK_LOG" "$SOCK" "$OUT/screen-conskeys.bin"
timeout 240 qemu-system-x86_64 -display none -no-reboot -serial file:"$CK_LOG" \
    -qmp unix:"$SOCK",server=on,wait=off -m 32M -kernel "$KERNEL" >/dev/null 2>&1 &
QPID=$!
python3 "$QMPKEYS" "$SOCK" "$CK_LOG" "System ready." --text "x{wait:1}$CK_LINE" --gap 0.05 \
    --done "$CK_CLEARED" --done-timeout 90
CK_SCREEN=bad
python3 "$QMPSCREEN" "$SOCK" "$OUT/screen-conskeys.bin" --log "$CK_LOG" --wait '^console: Ctrl\+L: screen cleared, the input line kept$' 1 \
    --row 0 '^madire> echo be-ta$' > "$OUT/screen-conskeys.txt" 2>&1 && CK_SCREEN=ok
grep -E "^(row 0[0-2]|CHECK)" "$OUT/screen-conskeys.txt" | sed 's/^/      /'
python3 "$QMPKEYS" "$SOCK" "$CK_LOG" "System ready." --text "{ret}$CK_SB" --gap 0.05 --done "sbkx" --done-timeout 90
kill "$QPID" 2>/dev/null
wait "$QPID" 2>/dev/null
[ -f "$CK_LOG" ] || : > "$CK_LOG"
grep -E "^console: |^madire> " "$CK_LOG" | head -n 8 | sed 's/^/      /'
if [ "$CK_SCREEN" = ok ] && [ "$(grep -cxF "$CK_CLEARED" "$CK_LOG")" -eq 1 ]; then
    pass "[1.3] console keys, the full-screen console: Ctrl+L clears the screen and keeps the typed line and its cursor (VGA row 0 'madire> echo be-ta'); logged once by a fixed line"
else
    fail "[1.3] console keys, the full-screen console: Ctrl+L did not keep the line on row 0, or was not logged once (see $OUT/screen-conskeys.txt)"
fi
ck_lines "$CK_LOG" "the full-screen console"
reject "$CK_LOG" "^key: |PANIC|FAILED|Screen output from thread" "[1.3] console keys, the full-screen console: no key logged, no panic, FAILED line or screen-rule violation"

# ---- 1.3 stage 8: the switch: the default path shows the desktop ----

section "[1.3] The splash-to-desktop handover at 800x600x24: the default path (still desktoplog mouselog; stage 8)"
# desktop_handover_case (tests/qemu-lib.sh): 7 checks, one boot.
desktop_handover_case 800 800x600x24 100 "handover at 800x600x24" 1.3 "resolution: 800x600x24"

# ---- 1.4 stage 12: Disk mode on the desktop and at the console ----

section "[1.4] Disk mode: the About window and the Restart dialog against tests/desktop_ref.py, Restart saves first; a console session with version, df, du, disk, sync, mv and cd (stage 12)"
# docs/plans/1.4.md, C10-C12, G1 part 3. (1-3) The desktop at 1024x768x32
# with a marked disk on ich9-ahci (test=desktop desktopabout: no home
# folders, the automatic save off): the About window at start, its Mode
# row "Disk (home is saved)" (logged, and the screen pixel for pixel as
# tests/desktop_ref.py --diskmode rw draws it); closed; the M menu's
# Restart opens the dialog "Files in /home are saved first." (pixel for
# pixel; 1.5 stage 6: the row Power... opens the power dialog, and its
# Restart button is pressed); Restart: the save before Restart marks the volume clean, then the
# reset (QEMU -no-reboot exits); e2fsck -fn reports nothing. (4-10) A
# -kernel boot with a marked disk and no test= option (the home folders
# made at the mount): the console's Disk-mode lines and the start folder
# /home/user; version's Disk-mode line; df (the RAM block as before, then
# the disk's, its totals the image's); du in KiB from the disk's blocks;
# disk (port, model, size, partitions, the guard, the mount); sync; mv
# from /home to /tmp refused with its message; cd alone back to /home/user.
D12_W=$OUT/disk-mode
rm -rf "${D12_W:?}" && mkdir -p "$D12_W"
D12_OK=1
disk_mkfs "$D12_W/fs.img" 4096 1024 256 256 "" > "$D12_W/mkfs.txt" 2>&1 &&
    disk_image mbr "$D12_W/fs.img" "$D12_W/desktop-disk.img" > /dev/null 2>&1 &&
    cp "$D12_W/desktop-disk.img" "$D12_W/console-disk.img" || D12_OK=0
D12_BLOCKS=$(disk_debugfs "$D12_W/fs.img" stats | sed -nE 's/^Block count:[[:space:]]*([0-9]+).*/\1/p')
D12_INODES=$(disk_debugfs "$D12_W/fs.img" stats | sed -nE 's/^Inode count:[[:space:]]*([0-9]+).*/\1/p')
# (1-3) The desktop.
D12_LOG=$OUT/serial-desktop-disk.log
desktop_iso "disk" "test=desktop desktopabout desktoplog mouselog" ""
DT_OUT=""; DT_EXITED=no
if [ -n "$DT_ISO" ] && [ "$D12_OK" -eq 1 ]; then
    DT_DISK=$D12_W/desktop-disk.img desktop_boot_end "$D12_LOG" "$DT_ISO" 1024x768 wshot rel:-1000,-1000 \
        to:close press release wshot to:m click "to:row@Power..." click wshot "to:btn@Restart" press release \
        "wait:Restart: keyboard controller reset (0xfe to port 0x64)" --about --diskmode rw
else : > "$D12_LOG"; fi
grep -E "^(Storage|Desktop: Restart|ext2: save before restart|Restart: )|^desktop: (about Mode|dialog Power opened)" "$D12_LOG" |
    sed 's/^/      /'
d12_ws() { grep -qE "^WSCREEN $1 size=1024x768 differ=0 " <<< "$DT_OUT"; }
if grep -qxF "desktop: about Mode: Disk (home is saved)" "$D12_LOG" &&
   grep -qE "^Storage: .*; ext2 'madire-test' mounted read-write on /home \(Disk mode\)$" "$D12_LOG" && d12_ws 1; then
    pass "[1.4] Disk-mode desktop at 1024x768x32: the About window's Mode row is 'Disk (home is saved)' (logged), and the screen equals tests/desktop_ref.py's Disk-mode rendering pixel for pixel"
else
    fail "[1.4] Disk-mode desktop: the About window's Mode row or its screen ($(grep -E '^(WSCREEN 1|qmp_desktop)' <<< "$DT_OUT" | tr '\n' ' '); see ${D12_LOG##*/})"
fi
if grep -qE "^desktop: dialog Power opened at " "$D12_LOG" && d12_ws 2 && d12_ws 3; then
    pass "[1.4] Disk-mode desktop: the About window closed (the plain desktop) and the power dialog with 'Files in /home are saved first.', both screens pixel for pixel as tests/desktop_ref.py draws them"
else
    fail "[1.4] Disk-mode desktop: the power dialog or the desktop before it differs ($(grep -E '^(WSCREEN [23]|qmp_desktop)' <<< "$DT_OUT" | tr '\n' ' '))"
fi
disk_image extract "$D12_W/desktop-disk.img" "$D12_W/desktop-part.img" > /dev/null 2>&1
D12_STATE=$(disk_debugfs "$D12_W/desktop-part.img" stats | sed -nE 's/^Filesystem state:[[:space:]]*(.*)$/\1/p')
D12_FSCK=$(disk_fsck "$D12_W/desktop-part.img"); D12_FRC=$?
D12_FX=$(grep -vE '^(e2fsck [0-9]+\.[0-9]+.*|Pass [1-5]: .*|madire-test: [0-9]+/[0-9]+ files \(.*\), [0-9]+/[0-9]+ blocks|)$' <<< "$D12_FSCK")
echo "      after Restart: state ${D12_STATE:-?}; e2fsck -fn exit $D12_FRC${D12_FX:+: $D12_FX}; QEMU exited by itself: $DT_EXITED"
if [ "$DT_EXITED" = yes ] && awk '/^ext2: save before restart: done in [0-9]+ ms .*; the volume marked clean$/ { s = NR }
        /^Restart: keyboard controller reset \(0xfe to port 0x64\)$/ { r = NR } END { exit !(s && r && s < r) }' "$D12_LOG" &&
   [ "$D12_STATE" = clean ] && [ "$D12_FRC" -eq 0 ] && [ -z "$D12_FX" ]; then
    pass "[1.4] Disk-mode desktop: Restart saved first (the volume marked clean, logged before the reset), then restarted (QEMU -no-reboot exited by itself); the disk is clean and e2fsck -fn reports nothing"
else
    fail "[1.4] Disk-mode desktop: Restart did not save first, the reset did not come, or the disk is not clean afterwards (see ${D12_LOG##*/})"
fi
# (4-10) The console session.
D12_CL=$OUT/serial-disk-console.log
D12_K="x{wait:1}pwd{ret}version{ret}df{ret}du{ret}disk{ret}echo hello > note.txt{ret}{wait:1}du note.txt{ret}"
D12_K+="sync{ret}{wait:2}mv note.txt /tmp/note.txt{ret}{wait:1}cd /tmp{ret}cd{ret}pwd{ret}echo end-of-disk-session{ret}"
if [ "$D12_OK" -eq 1 ]; then
    boot_text "$D12_CL" 120 "System ready." "$D12_K" 0.05 $'\nend-of-disk-session\n' -m 128M -kernel "$KERNEL" \
        -drive file="$D12_W/console-disk.img",if=none,id=d12-disk,format=raw -device ich9-ahci,id=d12-ahci,addr=0x5 \
        -device ide-hd,drive=d12-disk,bus=d12-ahci.0
else : > "$D12_CL"; fi
grep -E '^(home: |Disk mode|Files elsewhere|madire> |Filesystem: |Blocks: |Inodes: |Disk on port|  (Partitions|Write guard|Use): |sync: |mv: |[0-9]+ KiB )' "$D12_CL" |
    sed 's/^/      console: /'
D12_NEXT="^(console: |madire> )"
expect_in_order "$D12_CL" "[1.4] Disk-mode console: the home folders made at the mount; the start lines say Disk mode (C10) and the shell starts in /home/user (C11)" \
    "^home: 7 folders made, 0 already there " "^Disk mode: files in /home are saved on the disk\.$" \
    "^Files elsewhere \(such as /tmp\) are lost when the computer restarts\.$" "^madire> pwd$" "^/home/user$"
expect_lines "$D12_CL" "[1.4] Disk-mode console: version's second line is 'Disk mode (/home is saved on the disk)'" \
    "^madire> version$" "^Madire OS v$VRE \(64-bit x86-64, Multiboot 1\)$" "^Disk mode \(/home is saved on the disk\)$" \
    "$D12_NEXT"
expect_lines "$D12_CL" "[1.4] Disk-mode console: df shows the RAM filesystem as before, then the disk's volume on /home with its blocks and inodes (the image's $D12_BLOCKS blocks and $D12_INODES inodes)" \
    "^madire> df$" "^Filesystem: live \(RAM\), mounted on / \(files in memory only\)$" "^Nodes: " "^Pages: " \
    "^Space: " "^Filesystem: ext2 'madire-test' \(disk 0, partition 1\), mounted on /home$" \
    "^Blocks:      *[0-9]+ used of ${D12_BLOCKS:-x} \([0-9]+ free\), 1 KiB each$" \
    "^Inodes:      *[0-9]+ used of ${D12_INODES:-x} \([0-9]+ free\)$" "$D12_NEXT"
expect_in_order "$D12_CL" "[1.4] Disk-mode console: du counts the disk's own blocks in KiB: the 6 empty home folders 0 KiB, a 6-byte file 1 KiB (one 1 KiB block)" \
    "^madire> du$" "^0 KiB on the disk in 0 files and 6 folders$" "^madire> du note\.txt$" \
    "^1 KiB on the disk in 1 file and 0 folders$"
expect_lines "$D12_CL" "[1.4] Disk-mode console: disk shows the disk (port 0, QEMU's model and size, AHCI 00:05.0), its partitions, the write guard's decision and the read-write mount on /home" \
    "^madire> disk$" "^Disk on port 0: QEMU HARDDISK, [0-9]+ MiB \(AHCI 00:05\.0\)$" "^  Partitions:  MBR, 1 partition$" \
    "^  Write guard: ALLOWED on partition 1$" "^  Use:         ext2 'madire-test' mounted read-write on /home \(Disk mode\)$" \
    "$D12_NEXT"
# The automatic save (on: a normal boot) may save note.txt before sync
# does, so sync says either line (runs 42376255543, 42376272505); the file
# on the disk is checked after the session (below).
expect_in_order "$D12_CL" "[1.4] Disk-mode console: sync answers (blocks saved, or nothing to save when the automatic save came first); mv from /home to /tmp is refused with 'mv: cannot move between filesystems (copy, then remove).'" \
    "^madire> sync$" "^sync: ([1-9][0-9]* blocks? saved|nothing to save)\.$" "^madire> mv note\.txt /tmp/note\.txt$" \
    "^mv: cannot move between filesystems \(copy, then remove\)\.$"
expect_in_order "$D12_CL" "[1.4] Disk-mode console: cd alone goes back to /home/user (C11)" \
    "^madire> cd /tmp$" "^madire> cd$" "^madire> pwd$" "^/home/user$"
# The file on the disk after the session (QEMU stopped, no reboot): saved
# by sync or the automatic save, still in /home/user (mv was refused).
disk_image extract "$D12_W/console-disk.img" "$D12_W/console-part.img" > /dev/null 2>&1
D12_NOTE=$(disk_debugfs "$D12_W/console-part.img" "cat /user/note.txt" | od -An -c | tr -s ' ' | tr -d '\n')
echo "      console: /user/note.txt on the image:${D12_NOTE:- (none)}"
if [ "$D12_OK" -eq 1 ] && [ "$(disk_debugfs "$D12_W/console-part.img" "cat /user/note.txt" | sha256sum | cut -d' ' -f1)" = \
     "$(printf 'hello\n' | sha256sum | cut -d' ' -f1)" ]; then
    pass "[1.4] Disk-mode console: after the session /user/note.txt on the disk image is exactly 'hello' and a newline (saved; still in /home/user after the refused mv)"
else
    fail "[1.4] Disk-mode console: /user/note.txt on the disk image is not exactly 'hello' and a newline (got:${D12_NOTE:- nothing})"
fi
