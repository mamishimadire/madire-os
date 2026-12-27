# Madire OS QEMU tests, part 5 (1.5 stage 2, plan section E, decision 16):
# a sixth shard for the shards' balance and 1.5's desktop and Files
# sessions. Sourced by tests/qemu-tests.sh (a full run, or --shard 5).
# In stage 2, apart from this header, every line was moved unchanged: from
# part static the self-test of boot_until's stop with a fake QEMU (1.3
# stage 7a), the handover's rule on the references with the VirtualBox
# desktop group's plan and references (1.3 stage 8) and the hidden boot
# menu's checks (1.1; moved to part static in 1.3 stage 8a); from part 4
# the console's file commands and the Live label (1.0 stage 8). New since:
# the per-disk I/O lock's boots (1.5 stage 4); in 1.5 stage 5, moved
# unchanged from part 1 for its headroom (A3), the unexpected IRQ (0.4),
# the uptime heartbeat (0.12 stage 4) and the console keys (1.1 stage 8),
# before the 1.5 sections, and
# the ext2 tables' boots (1.5 stage 5, the last section); in 1.5 stage 10,
# moved unchanged from part 3 for its headroom (A3), the menus at
# 800x600x24 (1.3 stage 5), after the console keys; in 1.5 stage 12, moved
# unchanged from part 2 for its headroom (A3), the SMEP and SMAP enforced
# boots (0.10), after the menus at 800x600x24. In 1.5 stage 14a the
# Trash, Cut, Copy and Paste section (1.5 stage 13), the last one, moved
# unchanged to part 6, the Files part. In 1.5 stage 15a the process
# churn (0.10, test=userchurn) moved unchanged from part 3 (A3), at the
# end (docs/plans/1.5.md note (16)). In 1.5 stage 15e the handover's rule
# on the references with the VirtualBox desktop group's plan and
# references (1.3 stage 8) moved unchanged to part 3, at its end (note
# (16): part 5 at 925 s after the 640 dp M panel). Each
# section boots or builds what it reads itself (no file or variable from
# another part).

# ---- 1.3 stage 7a: boot_until's stop ----

section "[1.3] boot_until's stop: its four paths with a fake QEMU (stage 7a)"
# The real boot_until (tests/qemu-lib.sh) through the real wrapper chain
# (timeout -> qemu-system-x86_64 -> tests/qemu-watch.sh -> setsid), with
# tests/boot-until-fake-qemu.sh as QEMU_REAL for these four boots only. Each
# must report its path on its BOOT_UNTIL line, and afterwards no process may
# name the self-test's folder on its command line (ps; the fake's own
# "sleep 0.2" children name nothing and end within 0.2 s). The logs stay
# outside serial-*.log (part final's every-boot checks keep their boots).
BU_DIR=$OUT/boot-until-selftest
rm -rf "$BU_DIR" && mkdir -p "$BU_DIR"
printf '#!/bin/sh\nexec bash "%s" "$@"\n' "$(cd "$(dirname "$0")" && pwd)/boot-until-fake-qemu.sh" \
    > "$BU_DIR/fake-qemu"
chmod +x "$BU_DIR/fake-qemu"
BU_REAL=$QEMU_REAL
# 1.6a R4-2b: every case runs under load (one busy loop per CPU alongside,
# ended after the last case; run 0 of WSL part 5 left the ignore case's
# fake running under load), and two cases are added: gap (the term fake,
# with qemu-watch.sh waiting 5 s after starting it, so the stop comes
# before its stop() is in place: it must hold the stop and hand it on,
# and its "HELD STOP gap.log:" line in stalls.txt proves the stop came in
# that window, so the case cannot pass without testing it) and
# orphan (the fake ends on SIGTERM but leaves a process of its own session
# that ignores it: boot_until must SIGKILL it although timeout has ended).
# Each loop ends by itself after 120 s (the six cases take about 40 s), so
# none is left spinning if the run is cut short.
BU_BUSY=""
for ((bu_i = 0; bu_i < $(nproc); bu_i++)); do
    ( bu_end=$((SECONDS + 120)); while [ "$SECONDS" -lt "$bu_end" ]; do :; done ) &
    BU_BUSY="$BU_BUSY $!"
done
for bu in "term 20 line_seen=[0-9]+\.[0-9] stop=term:SIGTERM ends it" \
          "ignore 20 line_seen=[0-9]+\.[0-9] stop=forced:it ignores SIGTERM, so SIGKILL ends it after 5 s" \
          "limit 3 line_seen=none stop=limit:it never writes the line, so timeout ends it at its 3 s limit" \
          "exited 20 line_seen=none stop=exited:it ends by itself without the line" \
          "gap 20 line_seen=[0-9]+\.[0-9] stop=term:the stop comes while qemu-watch.sh starts, which holds it and hands it on" \
          "orphan 20 line_seen=[0-9]+\.[0-9] stop=forced:it ends on SIGTERM but leaves a process ignoring it, which SIGKILL ends after 5 s"; do
    read -r bu_mode bu_secs bu_want <<< "${bu%%:*}"
    bu_tag=1.3; bu_fake=$bu_mode
    case $bu_mode in
    gap) bu_tag=1.6; bu_fake=term; export QEMU_WATCH_TEST_GAP=5 ;;
    orphan) bu_tag=1.6 ;;
    esac
    export QEMU_REAL=$BU_DIR/fake-qemu BOOT_UNTIL_FAKE=$bu_fake
    boot_until "$BU_DIR/$bu_mode.log" "$bu_secs" "System ready." -m 32M > "$BU_DIR/$bu_mode.out" 2>&1
    export QEMU_REAL=$BU_REAL
    unset BOOT_UNTIL_FAKE QEMU_WATCH_TEST_GAP
    sed 's/^/      /' "$BU_DIR/$bu_mode.out"
    sleep 1                             # anything killed is reaped by now
    bu_left=$(ps -eo pid=,args= | BU_DIR=$BU_DIR awk 'index($0, ENVIRON["BU_DIR"])')
    [ -z "$bu_left" ] || printf '%s\n' "$bu_left" | sed 's/^/      left: /'
    bu_held=yes
    if [ "$bu_mode" = gap ]; then
        grep -F "HELD STOP gap.log:" "$QEMU_WATCH_DIR/stalls.txt" | sed 's/^/      /'
        grep -qF "HELD STOP gap.log:" "$QEMU_WATCH_DIR/stalls.txt" || bu_held=no
    fi
    if grep -qxE "BOOT_UNTIL $bu_mode\.log $bu_want" "$BU_DIR/$bu_mode.out" && [ -z "$bu_left" ] && [ "$bu_held" = yes ]; then
        pass "[$bu_tag] boot_until self-test, the fake QEMU's $bu_mode case (${bu#*:}): its BOOT_UNTIL line says ${bu_want##* }, and none of its processes is left"
    else
        fail "[$bu_tag] boot_until self-test, the fake QEMU's $bu_mode case: its BOOT_UNTIL line does not say ${bu_want##* }, or one of its processes is left$([ "$bu_held" = yes ] || echo ", or no HELD STOP line")"
    fi
done
# shellcheck disable=SC2086
kill $BU_BUSY 2>/dev/null
# shellcheck disable=SC2086
wait $BU_BUSY 2>/dev/null
echo "      under load: $(wc -w <<< "$BU_BUSY") busy loops alongside, ended"

section "[1.1] The boot menu: hidden behind a key (the real ISO, driven over QMP)"
# 1.1 stage 2 (docs/plans/1.1.md, D1 Q1-Q6): the real ISO's boot menu
# (limine.conf: quiet, timeout 2, term_margin 240), driven by
# tests/qmp_menu.py, never together with qmp_keys.py. QEMU starts paused,
# so power-on is time 0. Each state's screen is compared pixel by pixel with
# the ISO tree's wallpaper.png; the panel, header, hint and version boxes
# come from scripts/make-wallpaper.py --layout-json (one source). The marker
# rows: the up markers in y 288-303, the down markers in y 464-479 (plan,
# section E). The logs are in $OUT/menu/, not serial-*.log, so part final
# counts the same boots as before (as the padded test kernel's).
MENU_T0=$(date +%s)
QMPMENU=$(dirname "$0")/qmp_menu.py
MENUDIR=$OUT/menu
rm -rf "$MENUDIR" && mkdir -p "$MENUDIR"
MENU_WP=$OUT/isodir/boot/limine/wallpaper.png
MENU_LAYOUT=$MENUDIR/layout.json
python3 "$(dirname "$0")/../scripts/make-wallpaper.py" "$MENUDIR/wallpaper-layout.png" --version "$VERSION" \
    --layout-json "$MENU_LAYOUT" | sed 's/^/      /'
echo "      layout: $(tr -d ' \n' < "$MENU_LAYOUT" 2>/dev/null)"
# menu_boot <log> <seconds> <qmp_menu.py mode> <its arguments after the
# socket and the log...>: boots the real ISO paused with a QMP socket, runs
# qmp_menu.py, then stops QEMU. MENU_OUT holds qmp_menu.py's output (also
# printed and kept in <log>.menu.txt).
menu_boot() {
    local log=$1 secs=$2 mode=$3 sock=$MENUDIR/qmp.sock t0 qpid
    shift 3
    rm -f "$log" "$sock"
    t0=$(date +%s%N)
    timeout "$secs" qemu-system-x86_64 -S -display none -no-reboot -serial file:"$log" \
        -qmp unix:"$sock",server=on,wait=off -cdrom "$ISO" >/dev/null 2>&1 &
    qpid=$!
    MENU_OUT=$(python3 "$QMPMENU" "$mode" "$sock" "$log" "$@" 2>&1)
    sed 's/^/      /' <<< "$MENU_OUT"
    echo "$MENU_OUT" > "${log%.log}.menu.txt"
    sleep 0.5
    kill "$qpid" 2>/dev/null
    wait "$qpid" 2>/dev/null
    [ -f "$log" ] || : > "$log"
    boot_seconds "$log" "$t0"
}
# menu_state <name>: qmp_menu.py's STATE line of that shot, if 1024x768.
menu_state() { grep -E "^STATE $1 size=1024x768 " <<< "$MENU_OUT"; }

# Q1-Q4: one boot. Home every 300 ms until the menu shows, 5 s held, then
# the four states: collapsed; Down, Enter (Diagnostics open, the top of
# the list); Down x27 (position 26, the end of the list); Up x28 (back at
# the top).
LOG=$MENUDIR/reveal.log
menu_boot "$LOG" 150 menu "$MENU_WP" "$MENU_LAYOUT" hold:5 shot:collapsed down ret shot:open \
    'down*27' shot:position-26 'up*28' shot:back-top --band up=288-303 --band down=464-479 --shots "$MENUDIR"
if grep -qE '^REVEAL [0-9]+\.[0-9] s, [0-9]+ presses, 1024x768$' <<< "$MENU_OUT" &&
   grep -qxF 'HOLD 5 s: serial 0 bytes, screen 1024x768, header match' <<< "$MENU_OUT"; then
    pass "[1.1] boot menu: a key during the 2 s shows the menu (1024x768), and nothing boots for 5 s"
else
    fail "[1.1] boot menu: no 1024x768 menu within 30 s of keys, or the serial log not empty 5 s later (see ${LOG%.log}.menu.txt)"
fi
ok=1
for s in collapsed open position-26 back-top; do
    menu_state "$s" | grep -qE ' drawn=[1-9][0-9]* inside_panel=yes ' || ok=0
done
if [ "$ok" = 1 ]; then
    pass "[1.1] boot menu: in every state Limine draws only inside the panel (collapsed, Diagnostics open, scrolled to position 26, back at the top)"
else
    fail "[1.1] boot menu: a state drew outside the panel, nothing, or was not 1024x768 (see ${LOG%.log}.menu.txt)"
fi
ok=1
for s in collapsed open position-26 back-top; do
    menu_state "$s" | grep -qE ' header=0 hint=0 version=0 ' || ok=0
done
if [ "$ok" = 1 ]; then
    pass "[1.1] boot menu: no Limine name or help text (the header, hint and version areas are the wallpaper's own pixels)"
else
    fail "[1.1] boot menu: Limine drew in the header, hint or version area, or a state was not 1024x768 (see ${LOG%.log}.menu.txt)"
fi
if menu_state collapsed | grep -qE ' band_up=0 band_down=0$' &&
   menu_state open | grep -qE ' band_down=[1-9][0-9]*$' &&
   menu_state position-26 | grep -qE ' band_up=[1-9][0-9]* '; then
    pass "[1.1] boot menu: scroll markers only when the list overflows (down markers at the top of the list, up markers at position 26)"
else
    fail "[1.1] boot menu: scroll markers wrong (collapsed: none in y 288-303 and 464-479; open: some in 464-479; position 26: some in 288-303; see ${LOG%.log}.menu.txt)"
fi

# Q5: a second boot, the keys of the VirtualBox automation: Down, Enter,
# Down x27, Enter (1 s after the menu shows; Home only selects the first
# entry, so a Home still queued changes nothing). "No PANIC" relies on
# QEMU's default CPU lacking SMAP: position 26 then reports NOT APPLICABLE.
# With a SMAP-capable -cpu the crash test would panic by design, and this
# check would need changing.
LOG=$MENUDIR/position-26.log
menu_boot "$LOG" 150 menu "$MENU_WP" "$MENU_LAYOUT" hold:1 down ret 'down*27' ret 'until:SMAP test:'
if grep -qE '^REVEAL ' <<< "$MENU_OUT" && grep -qxF 'HOLD 1 s: serial 0 bytes, screen 1024x768, header match' <<< "$MENU_OUT" &&
   grep -q '^SMAP test: ' "$LOG" && ! grep -q "PANIC" "$LOG"; then
    pass "[1.1] boot menu: Down, Enter, Down x27 boots Diagnostics position 26 to 'SMAP test:'"
else
    fail "[1.1] boot menu: Down, Enter, Down x27, Enter did not boot position 26 to 'SMAP test:' (or booted early, or a panic; see $LOG)"
fi

# Q6: no key: a screendump every 250 ms until System ready. 1.2 stage 10b
# (docs/plans/1.2.md, D2): the real ISO now boots in graphics at 1024x768,
# so the width no longer tells the menu apart. Each screendump is placed
# by the serial log's size read just before it: before the first serial
# byte (Limine's time) only 640x480, 720x400 or a blank screen in the
# kernel's mode; after it, only the kernel's mode; no screendump at any
# time with the menu's header box; one boot (boot32: start once).
LOG=$MENUDIR/no-key.log
menu_boot "$LOG" 150 nokey "System ready." --wallpaper "$MENU_WP" --layout "$MENU_LAYOUT"
Q6MODE=$(sed -n 's/^MODE //p' <<< "$MENU_OUT")
if grep -qE "^BEFORE( (640x480|720x400)(/blank)?:[0-9]+| ${Q6MODE:-none}/blank:[0-9]+)+$" <<< "$MENU_OUT" &&
   grep -qE "^AFTER( ${Q6MODE:-none}(/blank)?:[0-9]+)+$" <<< "$MENU_OUT" &&
   grep -qxF "HEADER matches=0" <<< "$MENU_OUT" && grep -qxF "BOOTS boot32=1" <<< "$MENU_OUT" &&
   [ "${Q6MODE:-none}" != none ] && grep -qE "^UNTIL 'System ready\.': seen after " <<< "$MENU_OUT"; then
    pass "[1.1] no key: the real ISO boots to System ready and Limine's menu is never shown (before the first serial byte only 640x480, 720x400 or a blank screen; no screen ever matches the menu wallpaper's header)"
else
    fail "[1.1] no key: no System ready, a non-blank or other-size screen before the first serial byte, or a screen matching the menu wallpaper's header (see ${LOG%.log}.menu.txt)"
fi
echo "      [1.1] boot menu checks: $(( $(date +%s) - MENU_T0 )) s (report only)"

# ---- 1.0 stage 8: the console's file commands and the Live label ----

section "[1.0] Console: the file commands (pwd, cd, ls, mkdir, rmdir, touch, stat, cat) and the Live label"
# One console session through QMP at the pace proven in stage 0d (a 50 ms
# gap and a 20 ms hold). The test program fsmake (user/prog/fsmake.c) is a
# module given with -initrd (not in limine.conf): it makes files with known
# contents, as stage 8 has no command that writes data. Keys typed while a
# foreground program or "cat" runs are not typed (only Ctrl+C reaches
# them), so the session waits after each. Each check finds its typed line
# by the prompt logged in front of it; a typed line that comes twice is
# read in order (expect_in_order) from an earlier unique line, or typed with
# trailing spaces, which the shell ignores, so its logged line is unique
# ("pwd ", "pwd  ", "pwd   "). Between two typed lines the console may log
# "console: scrolled N lines", so a check that spans several typed lines
# matches each one's output with fs_lines.
# fs_lines <log> <start regex> <regex>...: expect_lines without counting a
# check (a part of a check).
fs_lines() {
    local log=$1 start=$2
    shift 2
    START="$start" PATS="$(printf '%s\034' "$@")" awk '
        BEGIN { n = split(ENVIRON["PATS"], p, "\034") - 1 }
        on && !/^key: / { i++; if ($0 !~ p[i]) exit; if (i == n) { ok = 1; exit } }
        !on && $0 ~ ENVIRON["START"] { on = 1 }
        END { exit !ok }' "$log"
}
LOG=$OUT/serial-files.log
FSOCK=$OUT/qmp-files.sock
S="x{wait:1}pwd{ret}version{ret}help files{ret}help cat{ret}ls --help{ret}"
S+="ls /{ret}ls -l /{ret}cd /tmp{ret}cd{ret}pwd {ret}"
S+="mkdir docs{ret}mkdir /home/docs{ret}mkdir /nosuch/x{ret}stat /home{ret}"
S+="touch docs/a.txt{ret}stat docs/a.txt{ret}{wait:2}touch /home/docs/a.txt{ret}stat /home/docs/a.txt{ret}"
S+="{wait:2}cd docs{ret}pwd  {ret}cd ..{ret}pwd   {ret}cd /home/docs/a.txt{ret}cd /nosuch{ret}"
S+="run -b fsmake big.dat 2097152{ret}{wait:1}"
S+="run fsmake data.txt 12300{ret}{wait:2}ls /home{ret}cat data.txt{ret}{wait:2}"
S+="run fsmake bin.dat 300 bin{ret}{wait:2}cat bin.dat{ret}{wait:1}"
S+="run fsmake long.txt 200 long{ret}{wait:2}cat long.txt{ret}{wait:1}"
S+="cat docs{ret}cat nosuch{ret}rmdir docs{ret}rmdir /{ret}rmdir .{ret}"
S+="{wait:2}mkdir empty{ret}rmdir empty{ret}ls -l /home{ret}"
S+="mkdir{ret}rmdir{ret}touch{ret}stat{ret}cat{ret}ls a b{ret}ls -x{ret}"
S+="{wait:3}cat big.dat{ret}{ctrl+c}{wait:2}echo after-cancel{ret}"
S+="mkdir /tmp/gone{ret}cd /tmp/gone{ret}rmdir /tmp/gone{ret}pwd{ret}ls{ret}cd ..{ret}cd /{ret}pwd{ret}"
S+="echo end-of-fs-test{ret}"
rm -f "$LOG" "$FSOCK"
T0F=$(date +%s%N)
timeout 240 qemu-system-x86_64 -display none -no-reboot -serial file:"$LOG" \
    -qmp unix:"$FSOCK",server=on,wait=off -m 64M -kernel "$KERNEL" -initrd "$OUT/user/fsmake.elf" \
    >/dev/null 2>&1 &
FQPID=$!
FOUT=$(python3 "$QMPKEYS" "$FSOCK" "$LOG" "System ready." --text "$S" --gap 0.05 --hold 20 \
       --done $'\nend-of-fs-test\n' --done-timeout 200 2>&1)
echo "      $FOUT"
echo "$FOUT" > "${LOG%.log}.keys.txt"
sleep 1
kill "$FQPID" 2>/dev/null
wait "$FQPID" 2>/dev/null
[ -f "$LOG" ] || : > "$LOG"
boot_seconds "$LOG" "$T0F"
grep -E "^madire> |^\[pid [0-9]+\] fsmake|^\[process |^console: (cat|Ctrl\+C)" "$LOG" | sed 's/^/      /'

NEXT="^(console: |madire> |uptime: [0-9]+ s$)"
D="[0-9]{4}-[0-9]{2}-[0-9]{2} [0-9]{2}:[0-9]{2}"
expect_in_order "$LOG" "[1.0] Live label: the console's first lines after the title say Live mode and that nothing is saved" \
    "System ready\. Press any key" "^Live mode: files are kept in memory only\.$" \
    "^Nothing is saved: all files are lost when the computer restarts\.$" "^console: started$"
expect_lines "$LOG" "[1.0] version: the version line, then 'Live mode (files in memory only)'" \
    "^madire> version$" "^Madire OS v$VRE \(64-bit x86-64, Multiboot 1\)$" "^Live mode \(files in memory only\)$" "$NEXT"
expect_lines "$LOG" "[1.0] pwd: the shell starts in /home" "^madire> pwd$" "^/home$" "$NEXT"
# 1.0 stage 9: rm, cp, mv, df and du after cat (13 commands; was 8). 1.4
# stage 12: sync and disk after du (15).
expect_lines "$LOG" "[1.0] help files: the section's title and its 15 commands in help order" \
    "^madire> help files$" "^files: Files and folders$" "^  pwd      Show the current folder$" \
    "^  cd       Change the current folder: cd \[path\]$" "^  ls       List a folder: ls \[-l\] \[path\]$" \
    "^  mkdir    Create a folder: mkdir <path>$" "^  rmdir    Remove an empty folder: rmdir <path>$" \
    "^  touch    Create an empty file, or update its time$" \
    "^  stat     Show a file's or folder's details: stat <path>$" \
    "^  cat      Show a file's contents: cat <path>$" \
    "^  rm       Remove a file: rm \[-y\] <path> \(asks first\)$" "^  cp       Copy a file: cp \[-y\] <from> <to>$" \
    "^  mv       Move or rename: mv \[-y\] <from> <to>$" "^  df       Show the filesystem's nodes and pages in use$" \
    "^  du       Show the pages under a folder: du \[path\]$" "^  sync     Save changed files to the disk$" \
    "^  disk     Show disks and how they are used$" "$NEXT"
expect_lines "$LOG" "[1.0] help cat: purpose and usage" \
    "^madire> help cat$" "^cat: Show a file's contents: cat <path>$" "^Usage: cat <path>$" "$NEXT"
expect_lines "$LOG" "[1.0] ls --help: purpose and usage" \
    "^madire> ls --help$" "^ls: List a folder: ls \[-l\] \[path\]$" "^Usage: ls \[-l\] \[path\]$" "$NEXT"
expect_lines "$LOG" "[1.0] ls: / holds home/ and tmp/ (folders marked /)" "^madire> ls /$" "^home/$" "^tmp/$" "$NEXT"
expect_lines "$LOG" "[1.0] ls -l /: type, size, date and name per row" \
    "^madire> ls -l /$" "^d       0 $D home/$" "^d       0 $D tmp/$" "$NEXT"
if fs_lines "$LOG" "^madire> cd /tmp$" "$NEXT" && fs_lines "$LOG" "^madire> cd$" "$NEXT" &&
        fs_lines "$LOG" "^madire> pwd $" "^/home$" "$NEXT"; then
    pass "[1.0] cd with no argument: /home"
else
    fail "[1.0] cd with no argument: not /home after cd /tmp, cd"
fi
expect_lines "$LOG" "[1.0] mkdir docs: created, nothing printed" "^madire> mkdir docs$" "$NEXT"
expect_lines "$LOG" "[1.0] mkdir of an existing name: already exists" \
    "^madire> mkdir /home/docs$" "^mkdir: '/home/docs': already exists\.$"
expect_lines "$LOG" "[1.0] mkdir in a missing folder: no such file or folder" \
    "^madire> mkdir /nosuch/x$" "^mkdir: '/nosuch/x': no such file or folder\.$"
if fs_lines "$LOG" "^madire> touch docs/a\.txt$" "$NEXT" &&
        fs_lines "$LOG" "^madire> stat docs/a\.txt$" "^File:   docs/a\.txt$" "^Type:   file$" \
            "^Size:   0 bytes$" "^Pages:  0 \(4 KiB each, the index page included\)$" "^Node:   [0-9]+$" \
            "^Links:  1$" "^Mode:   0644$"; then
    pass "[1.0] touch docs/a.txt: an empty file (stat: file, 0 bytes, 0 pages, mode 0644)"
else
    fail "[1.0] touch docs/a.txt: not silent, or stat does not show an empty file with mode 0644"
fi
M1=$(awk '/^madire> stat docs\/a\.txt$/ { on = 1 } on && /^Modify: / { print substr($0, 9); exit }' "$LOG")
M2=$(awk '/^madire> stat \/home\/docs\/a\.txt$/ { on = 1 } on && /^Modify: / { print substr($0, 9); exit }' "$LOG")
echo "      modify times: '$M1', then '$M2'"
if [ -n "$M1" ] && [ -n "$M2" ] && [[ "$M2" > "$M1" ]]; then
    pass "[1.0] touch of an existing file: its modify time moves forward"
else
    fail "[1.0] touch of an existing file: modify time '$M1' then '$M2'"
fi
expect_lines "$LOG" "[1.0] stat of a file: type, size, pages, node, links, mode and three times" \
    "^madire> stat docs/a\.txt$" "^File:   docs/a\.txt$" "^Type:   file$" "^Size:   0 bytes$" \
    "^Pages:  0 \(4 KiB each, the index page included\)$" "^Node:   [1-9][0-9]*$" "^Links:  1$" \
    "^Mode:   0644$" "^Access: $D:[0-9]{2}$" "^Modify: $D:[0-9]{2}$" "^Change: $D:[0-9]{2}$" "$NEXT"
expect_lines "$LOG" "[1.0] stat of a folder: type folder, links 2 + subfolders" \
    "^madire> stat /home$" "^File:   /home$" "^Type:   folder$" "^Size:   0 bytes$" \
    "^Pages:  0 \(4 KiB each, the index page included\)$" "^Node:   [1-9][0-9]*$" "^Links:  3$" \
    "^Mode:   0755$" "^Access: " "^Modify: " "^Change: " "$NEXT"
if fs_lines "$LOG" "^madire> cd docs$" "$NEXT" && fs_lines "$LOG" "^madire> pwd  $" "^/home/docs$" "$NEXT" &&
        fs_lines "$LOG" "^madire> cd \.\.$" "$NEXT" && fs_lines "$LOG" "^madire> pwd   $" "^/home$" "$NEXT"; then
    pass "[1.0] cd docs then cd ..: pwd follows (/home/docs, then /home)"
else
    fail "[1.0] cd docs then cd ..: pwd does not show /home/docs, then /home"
fi
expect_lines "$LOG" "[1.0] cd to a file: not a folder" \
    "^madire> cd /home/docs/a\.txt$" "^cd: '/home/docs/a\.txt': not a folder\.$"
expect_lines "$LOG" "[1.0] cd to a missing folder: no such file or folder" \
    "^madire> cd /nosuch$" "^cd: '/nosuch': no such file or folder\.$"
expect_in_order "$LOG" "[1.0] run starts a program in the shell's current folder: fsmake reports cwd /home" \
    "^madire> run fsmake data\.txt 12300$" "^\[pid [0-9]+\] fsmake: cwd /home, wrote to data\.txt: 12300$" \
    "^\[process [0-9]+ 'fsmake' exited, status 0\]$"
expect_in_order "$LOG" "[1.0] the program's relative file is in the shell's folder: ls /home shows data.txt" \
    "^madire> ls /home$" "^docs/$" "^data\.txt$"
# The text cat printed for a file, as the console prints it: the lines after
# "madire> cat <file>" up to its "console: cat:" line, without the lines
# other threads may log meanwhile; compared with the file fsmake made.
CATCHK=$(python3 - "$LOG" <<'PYEOF'
import re, sys
log = open(sys.argv[1], encoding="latin-1").read().split("\n")
def shown(data):
    lines, cur = [], ""
    for b in data:
        if b == 10:
            lines.append(cur); cur = ""; continue
        if len(cur) == 79:
            lines.append(cur); cur = ""
        cur += chr(b) if 0x20 <= b <= 0x7E else "?"
    if cur:
        lines.append(cur)
    return lines
def text(n):
    out = bytearray()
    for off in range(n):
        line, col = off // 64 + 1, off % 64
        if col == 63: out.append(10)
        elif col < 11: out += ("line %05d " % line).encode()[col:col + 1]
        else: out.append(ord("a") + (line + col) % 26)
    return out
def printed(name):
    try:
        i = log.index("madire> cat " + name)
    except ValueError:
        return None, None
    got = []
    for l in log[i + 1:]:
        if l.startswith("console: cat: "):
            return got, l
        if l.startswith("madire> "):
            return got, None
        if re.match(r"^(\[pid \d+\] |\[process \d+ |uptime: \d+ s$|console: )", l):
            continue
        got.append(l)
    return got, None
cases = [("data.txt", text(12300), 12300),
         ("bin.dat", bytes(i % 256 for i in range(300)), 300),
         ("long.txt", bytes(ord("a") + i % 26 for i in range(200)), 200)]
for name, data, size in cases:
    got, end = printed(name)
    want = shown(data)
    ok = got == want and end is not None and end.startswith("console: cat: %d bytes in " % size)
    print("%s %s %d %d" % (name, "OK" if ok else "BAD", len(got or []), len(want)))
PYEOF
)
echo "$CATCHK" | sed 's/^/      /'
if grep -qx "data.txt OK 193 193" <<< "$CATCHK"; then
    pass "[1.0] cat: a 12,300-byte file (4 chunks) prints its 192 lines and its last 12 bytes exactly"
else
    fail "[1.0] cat: the 12,300-byte file not printed exactly ($(grep '^data' <<< "$CATCHK"))"
fi
if grep -qx "bin.dat OK 6 6" <<< "$CATCHK"; then
    pass "[1.0] cat: bytes outside 0x20-0x7E (except newline) shown as '?'"
else
    fail "[1.0] cat: bin.dat not shown as expected ($(grep '^bin' <<< "$CATCHK"))"
fi
if grep -qx "long.txt OK 3 3" <<< "$CATCHK"; then
    pass "[1.0] cat: a 200-character line shown in lines of 79, 79 and 42 characters"
else
    fail "[1.0] cat: long.txt not cut 79, 79, 42 ($(grep '^long' <<< "$CATCHK"))"
fi
expect_in_order "$LOG" "[1.0] cat: the 2 MiB file written by a background run (status 0) before the cat" \
    "^madire> run -b fsmake big\.dat 2097152$" "^\[pid [0-9]+\] fsmake: cwd /home, wrote to big\.dat: 2097152$" \
    "^\[process [0-9]+ 'fsmake' exited, status 0\]$" "^madire> cat big\.dat$"
CB=$(sed -nE 's/^console: Ctrl\+C: cat cancelled after ([0-9]+) bytes \([0-9]+ ticks\)$/\1/p' "$LOG" | head -n 1)
echo "      cat big.dat: cancelled after ${CB:-?} bytes"
CC=$(awk '/^madire> cat big\.dat$/ { on = 1; next } on && /^madire> / { exit } on && /^cat: cancelled\.$/ { n++ } END { print n + 0 }' "$LOG")
if [ -n "$CB" ] && [ "$CB" -lt 2097152 ] && [ "$CC" = 1 ]; then
    pass "[1.0] cat of a 2 MiB file: Ctrl+C cancels it (cat: cancelled.) after fewer than 2,097,152 bytes"
else
    fail "[1.0] cat of a 2 MiB file: not cancelled (${CB:-no cancel line} bytes)"
fi
expect_in_order "$LOG" "[1.0] after a cancelled cat the next command runs" \
    "^cat: cancelled\.$" "^madire> echo after-cancel$" "^after-cancel$"
expect_lines "$LOG" "[1.0] cat of a folder: is a folder" "^madire> cat docs$" "^cat: 'docs': is a folder\.$"
expect_lines "$LOG" "[1.0] cat of a missing file: no such file or folder" \
    "^madire> cat nosuch$" "^cat: 'nosuch': no such file or folder\.$"
expect_lines "$LOG" "[1.0] rmdir of a non-empty folder: refused" \
    "^madire> rmdir docs$" "^rmdir: 'docs': the folder is not empty\.$"
if fs_lines "$LOG" "^madire> rmdir /$" "^rmdir: '/': the root folder cannot be removed\.$" &&
        fs_lines "$LOG" "^madire> rmdir \.$" "^rmdir: '\.': the path ends in '\.'\.$"; then
    pass "[1.0] rmdir / and rmdir .: refused (root, '.')"
else
    fail "[1.0] rmdir / and rmdir .: not refused as expected"
fi
RE=$(awk '/^madire> rmdir empty$/ { on = 1; next } on { print; exit }' "$LOG")
if grep -qE "$NEXT" <<< "$RE" &&
        [ "$(awk '/^madire> ls -l \/home$/ { on = 1; next } on && /^madire> / { exit } on' "$LOG" | grep -c 'empty/$')" = 0 ] &&
        [ "$(awk '/^madire> ls -l \/home$/ { on = 1; next } on && /^madire> / { exit } on' "$LOG" | grep -cE '^-   12300 [0-9-]+ [0-9:]+ data\.txt$')" = 1 ]; then
    pass "[1.0] rmdir of an empty folder: removed, ls no longer lists it"
else
    fail "[1.0] rmdir of an empty folder: not removed silently, or still listed"
fi
expect_in_order "$LOG" "[1.0] the shell's current folder removed: pwd says so" \
    "^madire> rmdir /tmp/gone$" "^madire> pwd$" "^pwd: the current folder was removed \(cd / to leave it\)\.$"
expect_in_order "$LOG" "[1.0] in a removed current folder, ls and cd .. fail with no such file or folder and the hint" \
    "^madire> rmdir /tmp/gone$" "^madire> ls$" "^ls: '\.': no such file or folder\.$" \
    "^\(The current folder was removed: use an absolute path, for example cd /\.\)$" \
    "^madire> cd \.\.$" "^cd: '\.\.': no such file or folder\.$" \
    "^\(The current folder was removed: use an absolute path, for example cd /\.\)$"
expect_in_order "$LOG" "[1.0] cd / leaves a removed folder: pwd shows /" \
    "^madire> rmdir /tmp/gone$" "^madire> cd /$" "^madire> pwd$" "^/$"
if fs_lines "$LOG" "^madire> mkdir$" "^Usage: mkdir <path>$" && fs_lines "$LOG" "^madire> rmdir$" "^Usage: rmdir <path>$" &&
        fs_lines "$LOG" "^madire> touch$" "^Usage: touch <path>$" && fs_lines "$LOG" "^madire> stat$" "^Usage: stat <path>$" &&
        fs_lines "$LOG" "^madire> cat$" "^Usage: cat <path>$" && fs_lines "$LOG" "^madire> ls a b$" "^Usage: ls \[-l\] \[path\]$" &&
        fs_lines "$LOG" "^madire> ls -x$" "^Usage: ls \[-l\] \[path\]$"; then
    pass "[1.0] usage errors: mkdir, rmdir, touch, stat and cat without a path; ls with two paths; ls -x"
else
    fail "[1.0] usage errors: a usage line missing or different"
fi
w=$(max_width "$LOG" "^console: started$" "^end-of-fs-test$")
if grep -q "^end-of-fs-test$" "$LOG" && [ "$w" -le 79 ]; then
    pass "[1.0] file session: every console line at most 79 characters (longest $w)"
else
    fail "[1.0] file session: a console line of $w characters (limit 79), or the session did not finish"
fi
reject "$LOG" "PANIC|events dropped|Screen output from thread|Unexpected IRQ" \
                                                      "[1.0] file session: no panic, dropped key, screen-rule violation or self-check"

# ---- 0.4: the unexpected IRQ (moved unchanged from part 1 in 1.5 stage 5, A3) ----

section "[0.4] Unexpected IRQ"
LOG=$OUT/serial-irqunexpected.log
boot "$LOG" 8 -m 32M -kernel "$KERNEL" -append "test=irqunexpected"
expect "$LOG" "Unexpected IRQ test: PASS \(IRQ 2 counted and acknowledged, total 1\)" \
                                                      "[0.4] unexpected IRQ counted and acknowledged"
expect "$LOG" "Unexpected IRQ 2 \(total 1\)"          "[0.4] unexpected IRQ reported from normal context"
expect "$LOG" "System ready\."                        "[0.4] unexpected IRQ: system ready afterwards"
reject "$LOG" "PANIC"                                 "[0.4] unexpected IRQ: no panic"

# ---- 0.12 stage 4: the uptime heartbeat (moved unchanged from part 1 in 1.5 stage 5, A3) ----

section "[0.12] The uptime heartbeat: serial log only, never in dmesg (stage 4, option B)"
# The console idles for 15 s (at least 10 s of guest time, so two or more
# heartbeats even on a slow host), then "dmesg 5". The command runs on
# thread 0, which also writes the heartbeat, so no heartbeat can come
# between the command's line and its 5 output lines.
LOG=$OUT/serial-dmesgidle.log
boot_text "$LOG" 90 "System ready." "x{wait:1}echo before-idle{ret}{wait:15}dmesg 5{ret}echo end-of-dmesgidle-test{ret}" \
    0.05 $'\nend-of-dmesgidle-test\n' -kernel "$KERNEL"
DM=$(awk '/^madire> dmesg 5$/ && !n { n = 1; next } n >= 1 && n <= 5 { print; n++ }' "$LOG")
sed 's/^/      dmesg 5: /' <<< "$DM"
if [ "$(grep -c '' <<< "$DM")" -eq 5 ] && ! grep -q '^uptime: ' <<< "$DM" &&
   [ "$(sed -n 4p <<< "$DM")" = "madire> echo before-idle" ] && [ "$(sed -n 5p <<< "$DM")" = "madire> dmesg 5" ]; then
    pass "[0.12] dmesg 5 after 15 s idle: no uptime line; the last two are the command before the pause and dmesg 5"
else
    fail "[0.12] dmesg 5 after 15 s idle: an uptime line in dmesg, or not the last 5 kernel-log lines"
fi
HB=$(awk '/^madire> echo before-idle$/ && !d { n = 1; next } /^madire> dmesg 5$/ && n { n = 0; d = 1 }
          n && /^uptime: [0-9]+ s$/' "$LOG" | grep -c '')
if [ "$HB" -ge 2 ]; then
    pass "[0.12] the heartbeat is still in the serial log during the idle period ($HB lines)"
else
    fail "[0.12] the heartbeat is missing from the serial log during the idle period ($HB lines, at least 2 expected)"
fi

# ---- 1.1 stage 8: the console keys (moved unchanged from part 1 in 1.5 stage 5, A3) ----

# 1.1 stage 8: Ctrl+C, Esc and Tab at the prompt, in a normal boot (no
# keylog): C1-C10 and L6. The cleared lines' text must never reach the
# serial log (C3: the history and dmesg output is on it too).
section "[1.1] Console keys: Ctrl+C, Esc and Tab (no keylog)"
LOG=$OUT/serial-conskeys11.log
S="x{wait:1}"
S+="echo secretmarker11{ctrl+c}"                      # C1 Ctrl+C with text
S+="{ctrl+c}"                                         # C1 Ctrl+C on an empty line
S+="echo escmarker11{esc}"                            # C2 Esc
S+="echo after-clear{ret}"
S+="history{ret}"                                     # C3 (the markers must not be listed)
S+="reboot{ret}{wait:1}ye{ctrl+c}{wait:1}"            # C4 Ctrl+C at the question
S+="his{tab}{ret}"                                    # C5 unique: "history "
S+="un{tab}{tab}{ctrl+c}"                             # C6 ambiguous: the list
S+="echo a{tab}b{ret}"                                # C7 a later word: nothing
S+="zz{tab}{bs}{bs}echo nomatch-ok{ret}"              # C7 no match: nothing
S+="echo {caps}q{caps}r{ret}"                         # C8, L6 Caps Lock without keylog
S+="dmesg 9999{ret}"                                  # C3 dmesg's text on the serial log
S+="echo end-of-conskeys-test{ret}"
boot_text "$LOG" 120 "System ready." "$S" 0.05 $'\nend-of-conskeys-test\n' -m 32M -kernel "$KERNEL"
expect_in_order "$LOG" "[1.1] Ctrl+C at the prompt clears the line, with text and on an empty line (logged only as a fixed line)" \
    '^console: Ctrl\+C: line cleared$' '^console: Ctrl\+C: line cleared$' '^madire> echo after-clear$'
expect_next "$LOG" "[1.1] Esc clears the line: the next line runs exactly as echo after-clear" \
    '^madire> echo after-clear$' '^after-clear$'
reject "$LOG" 'secretmarker11|escmarker11' \
    "[1.1] cleared lines reach neither the serial log, the history nor dmesg (secretmarker11, escmarker11)"
expect_in_order "$LOG" "[1.1] Ctrl+C at a yes/no question answers no: Restart cancelled., no restart" \
    '^madire> reboot$' '^console: Ctrl\+C: answered no$' '^Restart cancelled\.$' '^madire> history $'
expect "$LOG" '^madire> history $' \
    "[1.1] Tab completes a unique command name and adds a space (his: history)"
expect_in_order "$LOG" "[1.1] Tab on an ambiguous name: the second Tab lists the matches (un: unalias  uname  unset)" \
    '^unalias  uname  unset$' '^console: Ctrl\+C: line cleared$'
expect_in_order "$LOG" "[1.1] Tab in a later word, or with no match, types nothing (echo ab, echo nomatch-ok)" \
    '^madire> echo ab$' '^ab$' '^madire> echo nomatch-ok$' '^nomatch-ok$'
expect_next "$LOG" "[1.1] Caps Lock in a normal boot types exactly (echo Qr)" \
    '^madire> echo Qr$' '^Qr$'
reject "$LOG" '^Keyboard lights: Num Lock on, Caps Lock on|^key: ' \
    "[1.1] keyboard lights: Caps Lock changes not logged without keylog (no light or key lines)"
expect_next "$LOG" "[1.1] console keys boot: the session ran to its end" \
    '^madire> echo end-of-conskeys-test$' '^end-of-conskeys-test$'
reject "$LOG" 'PANIC|events dropped|Keyboard lights: not acknowledged' \
    "[1.1] console keys boot: no panic, nothing dropped, no light failure"

# ---- 1.3 stage 5: the menus at 800x600x24 (moved unchanged from part 3 in 1.5 stage 10, A3) ----

section "[1.3] The menus at 800x600x24: the M button and menu, the right-click menu, the Restart dialog, the Super key, no mouse (stage 5)"
# desktop_menu_case (tests/qemu-lib.sh): 18 checks, three boots (the mouse,
# ending with Restart; the decision 20 key session; test=mousefail=4).
desktop_menu_case 800 800x600x24 100 "menus at 800x600x24" "resolution: 800x600x24"

section "[0.10] SMEP and SMAP enforced: the kernel touches a user page (test=smep, test=smap)"
UVA=0x0000000000400000
LOG=$OUT/serial-smep.log
boot "$LOG" 8 -m 32M -cpu qemu64,+smep,+smap -kernel "$KERNEL" -append "test=smep"
expect "$LOG" "^SMEP test: user page $UVA \(present, user, executable: ret\); CR4.SMEP=1: the kernel calls it, this must fault$" \
                                                      "[0.10] smep: present, executable user page built and entered first"
expect "$LOG" "KERNEL PANIC"                          "[0.10] smep: crash screen shown"
expect "$LOG" "CPU exception 14: Page Fault \(#PF\)"  "[0.10] smep: exception 14"
expect "$LOG" "Error code: 0x00000011"                "[0.10] smep: error code 0x11 (present, instruction fetch, kernel mode)"
expect_in_order "$LOG" "[0.10] smep: decoded and named as a SMEP violation at the user page" \
    "^ Page fault: protection violation, read, kernel mode$" "^ Details: instruction fetch$" \
    "^ Cause: SMEP violation \(the kernel executed a user page\)$" "^ Address: $UVA$"
expect "$LOG" "RIP=$UVA  CS=0x0008"                   "[0.10] smep: RIP is the user page, CS the kernel's (ring 0)"
expect "$LOG" "CR2=$UVA"                              "[0.10] smep: CR2 is the fetched user address"
reject "$LOG" "NX violation"                          "[0.10] smep: not misnamed as an NX violation"
reject "$LOG" "System ready|without a fault"          "[0.10] smep: halted, the fetch was refused"
w=$(max_width "$LOG" "KERNEL PANIC" "System halted")
if grep -q "KERNEL PANIC" "$LOG" && [ "$w" -le 79 ]; then
    pass "[0.10] smep: crash screen lines at most 79 characters (longest $w)"
else
    fail "[0.10] smep: crash screen line of $w characters (limit 79), or no crash screen"
fi
UVA=0x0000000000500000
LOG=$OUT/serial-smapread.log
boot "$LOG" 8 -m 32M -cpu qemu64,+smep,+smap -kernel "$KERNEL" -append "test=smap"
expect "$LOG" "^SMAP test: user page $UVA \(present, user, writable, holds 0x5a5a5a5a5a5a5a5a\); RFLAGS.AC=0, CR4.SMAP=1: the kernel reads it, this must fault$" \
                                                      "[0.10] smap: present user data page built and entered first"
expect "$LOG" "KERNEL PANIC"                          "[0.10] smap: crash screen shown"
expect "$LOG" "CPU exception 14: Page Fault \(#PF\)"  "[0.10] smap: exception 14"
expect "$LOG" "Error code: 0x00000001"                "[0.10] smap: error code 0x01 (present, read, kernel mode)"
expect_in_order "$LOG" "[0.10] smap: decoded and named as a SMAP violation at the user page" \
    "^ Page fault: protection violation, read, kernel mode$" \
    "^ Cause: SMAP violation \(the kernel read a user page, AC=0\)$" "^ Address: $UVA$"
expect "$LOG" "CR2=$UVA"                              "[0.10] smap: CR2 is the user address read"
RF=$(grep -m1 -oE 'CS=0x0008  RFLAGS=0x[0-9a-f]{16}' "$LOG" | grep -oE '0x[0-9a-f]{16}$')
if [ -n "${RF:-}" ] && [ $(( RF & 0x40000 )) -eq 0 ]; then
    pass "[0.10] smap: faulted in ring 0 with RFLAGS.AC clear ($RF)"
else
    fail "[0.10] smap: ring-0 RFLAGS with AC clear not found (${RF:-missing})"
fi
reject "$LOG" "System ready|without a fault"          "[0.10] smap: halted, the read was refused"
w=$(max_width "$LOG" "KERNEL PANIC" "System halted")
if grep -q "KERNEL PANIC" "$LOG" && [ "$w" -le 79 ]; then
    pass "[0.10] smap: crash screen lines at most 79 characters (longest $w)"
else
    fail "[0.10] smap: crash screen line of $w characters (limit 79), or no crash screen"
fi
for t in smep smap; do
    T=$(tr 'a-z' 'A-Z' <<< "$t")
    LOG=$OUT/serial-$t-default.log
    boot "$LOG" 15 -m 32M -kernel "$KERNEL" -append "test=$t"
    expect "$LOG" "^$T test: NOT APPLICABLE \(not supported by this CPU\)$" \
                                                      "[0.10] $t on the default CPU: NOT APPLICABLE"
    expect "$LOG" "System ready\."                    "[0.10] $t on the default CPU: boots normally"
    reject "$LOG" "PANIC|$T test: user page"          "[0.10] $t on the default CPU: no access tried, no panic"
done

# ---- 1.5 stage 4: the per-disk I/O lock ----

section "[1.5] The per-disk I/O lock: test=blkslow, test=diskcontend and the self-check boots (stage 4)"
# docs/plans/1.5.md, C1 (rules L1-L6), risks 44, 45, 60. Each boot has its
# own marked read-write test disk (16 MiB, 1 KiB blocks; tests/disk-lib.sh
# and tests/disk_image.py, as part static's [1.4] disk sections make them).
# (1-3) test=blkslow=500: after each write and FLUSH command the thread
# waits 500 ms more, yielding, when it holds the disk lock with preemption
# on (a slow disk); the automatic save is on in this boot. At the console a
# file is written under /home; the automatic save sends its writes and its
# FLUSH while thread 0 sits in its idle loop; then sync. Each slow wait
# logs what ran meanwhile (thread 0's idle loop, a ticker thread) and the
# write and FLUSH commands sent while the VFS lock was held since boot,
# which must stay 0 from the boot mount's save 0 to the last command
# after System ready. The image: e2fsck -fn reports nothing, the file
# exact (debugfs). (4-6) test=diskcontend: the program bigio (writer 1)
# appends 8 writes of 32 KiB to /home/contend.bin while a kernel thread
# saves whenever something is dirty; both finish, the file is exact in the
# kernel and on the image (debugfs, its SHA-256 computed here), e2fsck -fn
# reports nothing. (7-10) test=selfcheckdisklock (the disk lock taken
# while the VFS lock is held: L1) and test=selfcheckdiskrelock (taken
# again by its owner: L3), in Disk mode: each panics with its rule's text
# and halts. The disk lock's figures are report only.
DL_T0=$(date +%s)
DL_W=$OUT/disklock
rm -rf "${DL_W:?}" && mkdir -p "$DL_W"
DL_READY="System ready. Press any key to open the console."
DL_BOOT_OK=1
# dl_disk <name>: a marked read-write test disk at $DL_W/<name>-disk.img.
dl_disk() {
    disk_mkfs "$DL_W/$1-fs.img" 16384 1024 256 2048 "" > "$DL_W/$1-mkfs.txt" 2>&1 &&
        disk_image mbr "$DL_W/$1-fs.img" "$DL_W/$1-disk.img" > /dev/null 2>&1
}
# dl_drive <name>: QEMU's options for that disk on ich9-ahci.
dl_drive() {
    printf '%s\n' -drive "file=$DL_W/$1-disk.img,if=none,id=dl$1-disk,format=raw" \
        -device "ich9-ahci,id=dl$1-ahci,addr=0x5" -device "ide-hd,drive=dl$1-disk,bus=dl$1-ahci.0"
}
# dl_fsck <name>: e2fsck -fn on the disk's partition; true when it exits 0
# and prints only its frame lines (nothing to report).
dl_fsck() {
    local part=$DL_W/$1-part.img out rc extra
    disk_image extract "$DL_W/$1-disk.img" "$part" > /dev/null 2>&1 || { echo "      e2fsck ($1): no partition"; return 1; }
    out=$(disk_fsck "$part"); rc=$?
    extra=$(grep -vE '^(e2fsck [0-9]+\.[0-9]+.*|Pass [1-5]: .*|madire-test: [0-9]+/[0-9]+ files \(.*\), [0-9]+/[0-9]+ blocks|)$' <<< "$out")
    sed "s/^/      e2fsck ($1, exit $rc): /" <<< "$out"
    [ "$rc" -eq 0 ] && [ -z "$extra" ]
}
# dl_health <log>: System ready, no PANIC or FAILED line (case-sensitive).
dl_health() { [ -s "$1" ] && grep -q '^System ready\.' "$1" && ! grep -qE 'PANIC|FAILED' "$1"; }
DL_MOUNT0="^blk: the mount: save 0 under the disk lock only; 0 write or FLUSH commands sent while the VFS lock was held \(since boot\); "

# (1-3) test=blkslow=500.
dl_disk blkslow || DL_BOOT_OK=0
mapfile -t DL_DRV < <(dl_drive blkslow)
DL_SL=$OUT/serial-blkslow.log
DL_SLTEXT=blkslow-line
boot_text "$DL_SL" 180 "System ready." "x{wait:1}echo $DL_SLTEXT > /home/slow.txt{ret}{wait:20}sync{ret}" 0.05 \
    $'\next2: sync: ' -m 128M -kernel "$KERNEL" -append "test=blkslow=500" "${DL_DRV[@]}"
grep -E '^(blkslow|blk: test=blkslow|blk: the mount|mount: changes|ext2: sync)' "$DL_SL" | sed 's/^/      blkslow: /'
DL_FL=$(sed -nE "s/^blk: test=blkslow: thread [0-9]+ 'autosave': FLUSH CACHE EXT done, then 500 ms more, yielding: thread 0's idle loop ran ([0-9]+) times, the ticker thread ([0-9]+) times; write or FLUSH commands sent while the VFS lock was held, since boot: ([0-9]+)$/\1 \2 \3/p" "$DL_SL" | head -n 1)
read -r dl_idle dl_tick dl_vfs <<< "${DL_FL:-0 0 x}"
echo "      [1.5] blkslow: during the automatic save's first 500 ms FLUSH wait: thread 0's idle loop $dl_idle passes, the ticker $dl_tick wake-ups (report: the counts)"
if [ "$DL_BOOT_OK" -eq 1 ] && [ -n "$DL_FL" ] && [ "$dl_idle" -ge 25 ] && [ "$dl_tick" -ge 25 ] &&
   grep -qE '^blkslow: armed: after every write and FLUSH command the thread waits 500 ms more, yielding, when it holds the disk lock with preemption on; the ticker thread started \(thread [0-9]+\); ' "$DL_SL" &&
   grep -qE '^mount: changes are kept in memory .*; automatic save every 5 s: on \(test=blkslow\)$' "$DL_SL"; then
    pass "[1.5] test=blkslow=500: the automatic save's FLUSH CACHE EXT was followed by a 500 ms wait, yielding, holding the disk lock; meanwhile thread 0's idle loop ran ($dl_idle passes) and the ticker thread ran ($dl_tick wake-ups, at least 25 of the wait's 50 ticks)"
else
    fail "[1.5] test=blkslow=500: no slow FLUSH by the automatic save, or thread 0's idle loop or the ticker did not run during it (idle ${dl_idle:-?}, ticker ${dl_tick:-?}; see serial-blkslow.log)"
fi
DL_SLN=$(grep -cE '^blk: test=blkslow: thread [0-9]+ ' "$DL_SL")
DL_SLBAD=$(grep -E '^blk: test=blkslow: thread [0-9]+ ' "$DL_SL" | grep -cvE '; write or FLUSH commands sent while the VFS lock was held, since boot: 0$')
DL_SLAFTER=$(awk '/^System ready\./ { r = 1 } r && /^blk: test=blkslow: thread [0-9]+ / { n++ } END { print n + 0 }' "$DL_SL")
DL_SLBEFORE=$(awk '/^System ready\./ { exit } /^blk: test=blkslow: thread [0-9]+ .kernel.: / { n++ } END { print n + 0 }' "$DL_SL")
if [ "$DL_SLN" -ge 2 ] && [ "$DL_SLBAD" -eq 0 ] && [ "$DL_SLAFTER" -ge 1 ] && [ "$DL_SLBEFORE" -ge 1 ] &&
   [ "$(grep -cE "$DL_MOUNT0" "$DL_SL")" -eq 1 ]; then
    pass "[1.5] test=blkslow=500: no write or FLUSH command was sent while the VFS lock was held, the boot mount included: 0 on the mount's line and on all $DL_SLN slow commands' lines ($DL_SLBEFORE by the mount's save 0 before System ready, $DL_SLAFTER after it)"
else
    fail "[1.5] test=blkslow=500: a write or FLUSH was sent under the VFS lock, or the slow commands' lines are missing ($DL_SLN lines, $DL_SLBAD not 0, $DL_SLBEFORE by the mount, $DL_SLAFTER after System ready; see serial-blkslow.log)"
fi
DL_SLGOT=$(disk_image extract "$DL_W/blkslow-disk.img" "$DL_W/blkslow-part.img" > /dev/null 2>&1 &&
           disk_debugfs "$DL_W/blkslow-part.img" "cat /slow.txt" | sha256sum | cut -d' ' -f1)
DL_SLWANT=$(printf '%s\n' "$DL_SLTEXT" | sha256sum | cut -d' ' -f1)
if dl_fsck blkslow && [ "$DL_SLGOT" = "$DL_SLWANT" ] && dl_health "$DL_SL" && grep -qE '^ext2: sync: saved; ' "$DL_SL"; then
    pass "[1.5] test=blkslow=500: after the boot e2fsck -fn reports nothing, /slow.txt on the image is exact ('$DL_SLTEXT' and a newline), sync said saved; no PANIC or FAILED line"
else
    fail "[1.5] test=blkslow=500: e2fsck -fn reported something, /slow.txt differs (${DL_SLGOT:-none}), sync did not save, or the boot was not healthy (see serial-blkslow.log)"
fi

# (4-6) test=diskcontend.
dl_disk contend || DL_BOOT_OK=0
mapfile -t DL_DRV < <(dl_drive contend)
DL_CT=$OUT/serial-diskcontend.log
boot_until "$DL_CT" 240 "$DL_READY" -m 128M -kernel "$KERNEL" -append "test=diskcontend" "${DL_DRV[@]}"
grep -E '^(diskcontend|blk: the mount): ' "$DL_CT" | sed 's/^/      diskcontend: /'
echo "      [1.5] diskcontend: $(grep -c '^ext2: sync: ' "$DL_CT") sync lines (report only)"
if [ "$DL_BOOT_OK" -eq 1 ] &&
   grep -qE "^diskcontend: a program \(bigio, writer 1\) appended 8 writes of 32 KiB to /home/contend\.bin through an O_APPEND open file while a kernel thread saved whenever something was dirty: [1-9][0-9]* saves \([1-9][0-9]* ended while the program ran\), 0 failed; the program finished \(exit status 0\); " "$DL_CT" &&
   grep -qE "^diskcontend: the file holds 262144 bytes, 8 blocks of 32 KiB each one write's words in order; the last sync: saved; write or FLUSH commands sent while the VFS lock was held, since boot: 0; " "$DL_CT" &&
   grep -qxF "diskcontend: DONE (the program and the saves both finished; the file exact; nothing sent under the VFS lock)" "$DL_CT"; then
    pass "[1.5] test=diskcontend: a program appended 8 writes of 32 KiB to /home/contend.bin while a kernel thread saved (saves ended while it ran, none failed); both finished (exit status 0); the file holds exactly the program's 262144 bytes; nothing sent under the VFS lock"
else
    fail "[1.5] test=diskcontend: not DONE, the program or the saves did not finish, a save failed, or the file is not exact (see serial-diskcontend.log)"
fi
DL_CTGOT=$(disk_image extract "$DL_W/contend-disk.img" "$DL_W/contend-part.img" > /dev/null 2>&1 &&
           disk_debugfs "$DL_W/contend-part.img" "cat /contend.bin" | sha256sum | cut -d' ' -f1)
DL_CTWANT=$(python3 -I -B -c 'import hashlib, struct; print(hashlib.sha256(b"".join(struct.pack("<Q", (1 << 56) | (c << 48) | k) for c in range(8) for k in range(4096))).hexdigest())')
echo "      diskcontend: /contend.bin on the image: SHA-256 ${DL_CTGOT:-none} (expected $DL_CTWANT)"
if dl_fsck contend && [ "$DL_CTGOT" = "$DL_CTWANT" ]; then
    pass "[1.5] test=diskcontend: after the boot e2fsck -fn reports nothing and debugfs reads /contend.bin with the program's SHA-256"
else
    fail "[1.5] test=diskcontend: e2fsck -fn reported something, or /contend.bin on the image differs from the program's bytes (see $DL_W)"
fi
if dl_health "$DL_CT" && [ "$(grep -cE "$DL_MOUNT0" "$DL_CT")" -eq 1 ] &&
   grep -qE "^mount: ext2 'madire-test' \(port 0, partition 1\) on /home as filesystem 1, read-write; " "$DL_CT"; then
    pass "[1.5] test=diskcontend: mounted read-write with save 0 under the disk lock only (0 write or FLUSH commands under the VFS lock at the mount); System ready; no PANIC or FAILED line"
else
    fail "[1.5] test=diskcontend: not mounted read-write, the mount's line not 0, or the boot was not healthy (see serial-diskcontend.log)"
fi

# (7-10) The self-check boots (Disk mode).
for dl_sc in "selfcheckdisklock|disk lock taken while the VFS lock is held \(L1\)|the disk lock taken while the VFS lock is held (L1)" \
             "selfcheckdiskrelock|disk lock taken again by its owner \(L3\)|the disk lock taken again by its owner (L3)"; do
    IFS='|' read -r dl_name dl_re dl_what <<< "$dl_sc"
    dl_disk "$dl_name" || DL_BOOT_OK=0
    mapfile -t DL_DRV < <(dl_drive "$dl_name")
    LOG=$OUT/serial-$dl_name.log
    boot_until "$LOG" 30 " System halted. Power off the machine." -m 128M -kernel "$KERNEL" -append "test=$dl_name" \
        "${DL_DRV[@]}"
    expect_lines "$LOG" "[1.5] self-check: $dl_what panics with its rule's text, naming the function and the thread (test=$dl_name)" \
        "$dl_re\$" "^ disklock_acquire: thread 0 'kernel'\.\$"
    if [ "$DL_BOOT_OK" -eq 1 ] && grep -q "System halted\. Power off the machine\." "$LOG" &&
       [ "$(grep -c '^boot32: start$' "$LOG")" = 1 ] && ! grep -qE "\(WRONG\)|System ready" "$LOG" &&
       grep -qE "^mount: ext2 'madire-test' \(port 0, partition 1\) on /home as filesystem 1, read-write; " "$LOG"; then
        pass "[1.5] self-check (test=$dl_name): in Disk mode (mounted read-write), the panic screen shown and the kernel halted; booted once, no (WRONG) and no System ready"
    else
        fail "[1.5] self-check (test=$dl_name): not mounted read-write, no halt, a reset, a returned take or System ready in $LOG"
    fi
done
echo "      [1.5] the per-disk I/O lock: $(( $(date +%s) - DL_T0 )) s (report only)"

# ---- 1.5 stage 5: the ext2 tables at the mount ----

section "[1.5] The ext2 tables at the mount: the .bss drop, test=diskwmem and test=diskrmem (stage 5)"
# docs/plans/1.5.md, C2 (decision 2), C6b's two mount lines, risk 46. The
# ext2 read core's buffers and the write core's tables are no longer in
# .bss: the mount maps them in slot 508 (the read core's 7 pages first,
# then the write tables' 28, each page zeroed when mapped); a refused mount
# gives both back, a read-only mount the write tables. (1) size: madire.elf's
# .bss at least 130,000 bytes below 974,848 (v1.4, 28ef17d, and 1.5 stage
# 4, e79cb40). Each boot has its own marked read-write test disk (16 MiB,
# 1 KiB blocks, one file /note.txt; tests/disk-lib.sh and
# tests/disk_image.py, as part static's [1.4] disk sections make them).
# (2-5) test=diskwmem: the write tables' last page fails on purpose (every
# page taken before it given back): mounted read-only with C6b's line, the
# store of changes not made; at the console the file reads back and a
# write is refused; nothing is written (the image's SHA-256 unchanged);
# slot 508 then maps the registers', DMA and cache pages and the read
# core's 7 pages (struct ext2_bufs: 1024 + 6 x 4096 bytes), nothing more.
# (6-7) test=diskrmem: the read core's last page fails on purpose: not
# mounted, Live mode, with C6b's line, before any mount line; the image
# unchanged; slot 508 maps the registers', DMA and cache pages only.
TM_T0=$(date +%s)
TM_W=$OUT/ext2mem
rm -rf "${TM_W:?}" && mkdir -p "$TM_W/tree"
TM_READY="System ready. Press any key to open the console."
TM_OK=1
TM_BSS0=974848
TM_CORE=7
printf 'kept on the disk\n' > "$TM_W/tree/note.txt"
# tm_disk <name>: a marked test disk holding /note.txt at $TM_W/<name>-disk.img.
tm_disk() {
    disk_mkfs "$TM_W/$1-fs.img" 16384 1024 256 2048 "$TM_W/tree" > "$TM_W/$1-mkfs.txt" 2>&1 &&
        disk_image mbr "$TM_W/$1-fs.img" "$TM_W/$1-disk.img" > /dev/null 2>&1
}
# tm_drive <name>: QEMU's options for that disk on ich9-ahci.
tm_drive() {
    printf '%s\n' -drive "file=$TM_W/$1-disk.img,if=none,id=tm$1-disk,format=raw" \
        -device "ich9-ahci,id=tm$1-ahci,addr=0x5" -device "ide-hd,drive=tm$1-disk,bus=tm$1-ahci.0"
}
# tm_slot <log>: "<registers' pages> <pages mapped> <DMA pages> <cache
# pages>" from the AHCI driver's two slot 508 lines (x when missing).
tm_slot() {
    local n m d c
    n=$(sed -nE 's/^ahci: slot 508: registers 0x[0-9a-f]{8} at 0x[0-9a-f]{16} \(([0-9]+) pages, uncached: .*/\1/p' "$1" | head -n 1)
    read -r m d c <<< "$(sed -nE 's/^ahci: slot 508 now: [0-9]+ page tables, ([0-9]+) pages mapped \(walked\); [0-9]+ page tables added, ([0-9]+) DMA pages, ([0-9]+) cache pages$/\1 \2 \3/p' "$1" | head -n 1)"
    echo "${n:-x} ${m:-x} ${d:-x} ${c:-x}"
}

# (1) The .bss drop.
TM_BSS=$(size "$OUT/madire.elf" 2>/dev/null | awk 'NR == 2 { print $3 }')
echo "      madire.elf .bss: ${TM_BSS:-?} bytes (v1.4 and stage 4: $TM_BSS0)"
if [ -n "$TM_BSS" ] && [ "$((TM_BSS0 - TM_BSS))" -ge 130000 ]; then
    pass "[1.5] madire.elf's .bss fell by at least 130,000 bytes: $TM_BSS bytes, $((TM_BSS0 - TM_BSS)) fewer than v1.4's $TM_BSS0 (the ext2 tables are mapped at the mount instead)"
else
    fail "[1.5] madire.elf's .bss did not fall by at least 130,000 bytes (${TM_BSS:-no size}; v1.4: $TM_BSS0)"
fi

# (2-5) test=diskwmem.
tm_disk wmem || TM_OK=0
TM_WSHA0=$(sha256sum < "$TM_W/wmem-disk.img" | cut -d' ' -f1)
mapfile -t TM_DRV < <(tm_drive wmem)
TM_WL=$OUT/serial-diskwmem.log
boot_text "$TM_WL" 120 "System ready." "x{wait:1}cat /home/note.txt{ret}{wait:1}touch /home/new.txt{ret}echo end-of-diskwmem{ret}" \
    0.05 $'\nend-of-diskwmem\n' -m 128M -kernel "$KERNEL" -append "test=diskwmem" "${TM_DRV[@]}"
TM_WSHA1=$(sha256sum < "$TM_W/wmem-disk.img" | cut -d' ' -f1)
grep -E '^(ext2|mount|Storage): |^ahci: slot 508' "$TM_WL" | sed 's/^/      diskwmem: /'
if [ "$TM_OK" -eq 1 ] && [ "$(grep -cxF 'ext2: too little memory for the write tables: mounted read-only' "$TM_WL")" -eq 1 ] &&
   grep -qE "^mount: ext2 'madire-test' \(port 0, partition 1\) on /home as filesystem 1, read-only \(too little memory for the write tables\); " "$TM_WL" &&
   [ "$(grep '^Storage: ' "$TM_WL" | grep -cF "; ext2 'madire-test' mounted read-only on /home (Disk mode, read-only)")" -eq 1 ] &&
   ! grep -qE '^mount: changes are kept in memory|^ext2: too little memory for the read core' "$TM_WL" &&
   grep -qxF "$TM_READY" "$TM_WL" && ! grep -qE 'PANIC|FAILED' "$TM_WL"; then
    pass "[1.5] test=diskwmem: the write tables' pages missing (the last one failed on purpose): 'ext2: too little memory for the write tables: mounted read-only' once, the mount: line read-only (too little memory for the write tables), no store of changes, 'Disk mode, read-only'; System ready; no PANIC or FAILED line"
else
    fail "[1.5] test=diskwmem: not mounted read-only with the write tables' line, a store of changes made, or the boot not healthy (see serial-diskwmem.log)"
fi
expect_in_order "$TM_WL" "[1.5] test=diskwmem: at the console /home/note.txt reads back through the read core's pages and touch /home/new.txt is refused (the filesystem is read-only)" \
    "^madire> cat /home/note.txt$" "^kept on the disk$" "^madire> touch /home/new.txt$" \
    "^touch: '/home/new\.txt': the filesystem is read-only\.$" "^madire> echo end-of-diskwmem$"
echo "      diskwmem: SHA-256 before ${TM_WSHA0:-?}, after ${TM_WSHA1:-?}"
if [ -n "$TM_WSHA0" ] && [ "$TM_WSHA0" = "$TM_WSHA1" ]; then
    pass "[1.5] test=diskwmem: nothing written: the disk image's SHA-256 is the same before and after the boot ($TM_WSHA0)"
else
    fail "[1.5] test=diskwmem: the disk image's SHA-256 changed (${TM_WSHA0:-?} -> ${TM_WSHA1:-?})"
fi
read -r tm_n tm_m tm_d tm_c <<< "$(tm_slot "$TM_WL")"
echo "      diskwmem: slot 508: $tm_m pages mapped; registers $tm_n, DMA $tm_d, cache $tm_c, the read core $TM_CORE"
if [[ "$tm_n$tm_m$tm_d$tm_c" =~ ^[0-9]+$ ]] && [ "$tm_m" -eq "$((tm_n + tm_d + tm_c + TM_CORE))" ]; then
    pass "[1.5] test=diskwmem: slot 508 maps the registers' ($tm_n), DMA ($tm_d) and cache ($tm_c) pages and the read core's $TM_CORE, $tm_m in all: every write-table page taken was given back"
else
    fail "[1.5] test=diskwmem: slot 508 maps $tm_m pages, not registers $tm_n + DMA $tm_d + cache $tm_c + the read core's $TM_CORE (a write-table page kept, or a line missing)"
fi

# (6-7) test=diskrmem.
tm_disk rmem || TM_OK=0
TM_RSHA0=$(sha256sum < "$TM_W/rmem-disk.img" | cut -d' ' -f1)
mapfile -t TM_DRV < <(tm_drive rmem)
TM_RL=$OUT/serial-diskrmem.log
boot_until "$TM_RL" 120 "$TM_READY" -m 128M -kernel "$KERNEL" -append "test=diskrmem" "${TM_DRV[@]}"
TM_RSHA1=$(sha256sum < "$TM_W/rmem-disk.img" | cut -d' ' -f1)
grep -E '^(ext2|mount|Storage): |^ahci: slot 508' "$TM_RL" | sed 's/^/      diskrmem: /'
echo "      diskrmem: SHA-256 before ${TM_RSHA0:-?}, after ${TM_RSHA1:-?}"
if [ "$TM_OK" -eq 1 ] && [ "$(grep -c '^ext2: ' "$TM_RL")" -eq 1 ] &&
   grep -qxF 'ext2: too little memory for the read core: not mounted (Live mode)' "$TM_RL" &&
   [ "$(grep '^Storage: ' "$TM_RL" | grep -cF ", writes would be ALLOWED on partition 1; not mounted: too little memory (Live mode)")" -eq 1 ] &&
   ! grep -qE '^(mount|blk: the mount): ' "$TM_RL" && [ -n "$TM_RSHA0" ] && [ "$TM_RSHA0" = "$TM_RSHA1" ] &&
   grep -qxF "$TM_READY" "$TM_RL" && ! grep -qE 'PANIC|FAILED' "$TM_RL"; then
    pass "[1.5] test=diskrmem: the read core's pages missing (the last one failed on purpose): 'ext2: too little memory for the read core: not mounted (Live mode)' the only ext2: line, no mount line, the Storage: line 'not mounted: too little memory (Live mode)'; the image unchanged; System ready; no PANIC or FAILED line"
else
    fail "[1.5] test=diskrmem: not Live mode with the read core's line, a mount line, the image changed, or the boot not healthy (see serial-diskrmem.log)"
fi
read -r tm_n tm_m tm_d tm_c <<< "$(tm_slot "$TM_RL")"
echo "      diskrmem: slot 508: $tm_m pages mapped; registers $tm_n, DMA $tm_d, cache $tm_c"
if [[ "$tm_n$tm_m$tm_d$tm_c" =~ ^[0-9]+$ ]] && [ "$tm_m" -eq "$((tm_n + tm_d + tm_c))" ]; then
    pass "[1.5] test=diskrmem: slot 508 maps the registers' ($tm_n), DMA ($tm_d) and cache ($tm_c) pages only, $tm_m in all: every read-core page taken was given back"
else
    fail "[1.5] test=diskrmem: slot 508 maps $tm_m pages, not registers $tm_n + DMA $tm_d + cache $tm_c (a read-core page kept, or a line missing)"
fi
echo "      [1.5] the ext2 tables at the mount: $(( $(date +%s) - TM_T0 )) s (report only)"

# ---- 1.5 stage 6: the power dialog on the desktop ----

section "[1.5] The power dialog on the desktop: Power... in the M menu, Shut down by the mouse and by the keyboard (stage 6)"
# docs/plans/1.5.md, C3 (decision 4) and C6b; the dialog's scenes in five
# modes are part static's (tests/desktop_ref.py; H2 item 7). Two boots of a
# test ISO at 1024x768x32 (test=desktop desktoplog mouselog), each followed
# by tests/qmp_desktop.py's model (desktop_ref.Menus). (1-3) The mouse: the
# M menu's Power... opens the power dialog (360x172 dp, Cancel focused, no
# ring); Shut down on hover, then pressed (each screen pixel for pixel),
# then released: "Shut down chosen", the power-off in Live mode (one ACPI:
# line) and QEMU's own exit (the guest powered itself off: no reset line,
# booted once); every window and menu line as the model predicts. (4-5)
# The keyboard: meta_l, Up and Enter open the dialog (the ring on Cancel);
# Tab and Tab focus Restart, then Shut down (the screen pixel for pixel);
# Enter: the same power-off. QEMU's guest-shutdown event itself is timed by
# part static's poweroff -y boots (the desktop's harness has one QMP
# monitor, for its own input).
PD_T0=$(date +%s)
PD_ACPI='^ACPI: RSDP at 0x[0-9a-f]+ \(revision [0-9]+\), (RSDT|XSDT) at 0x[0-9a-f]+ \([0-9]+ entries\), FADT at 0x[0-9a-f]+ \([0-9]+ bytes\), DSDT at 0x[0-9a-f]+ \([0-9]+ bytes\); _S5 SLP_TYPa [0-7], SLP_TYPb [0-7]; PM1a_CNT 0x[0-9a-f]+, PM1b_CNT (0x[0-9a-f]+|none); SCI_EN (set|set after ACPI_ENABLE 0x[0-9a-f]+ to SMI_CMD 0x[0-9a-f]+)$'
pd_ws() { grep -qE "^WSCREEN $1 size=1024x768 differ=0 " <<< "$DT_OUT"; }
# pd_off <log>: "Shut down chosen", the desktop's line, the Power: line and
# one ACPI: line, in that order; QEMU exited by itself; no reset, fallback
# screen, PANIC or FAILED line; booted once.
pd_off() {
    RE="$PD_ACPI" awk '
        $0 == "desktop: dialog Power: Shut down chosen" && !c { c = NR }
        $0 == "Desktop: Shut down chosen in the power dialog: shutting down" && c && !d { d = NR }
        $0 == "Power: shutting down (Live mode)" && d && !p { p = NR }
        $0 ~ ENVIRON["RE"] { a++; if (p && !an) an = NR }
        END { exit !(c && d && p && an && a == 1) }' "$1" &&
        [ "$DT_EXITED" = yes ] && [ "$(grep -c '^boot32: start$' "$1")" -eq 1 ] &&
        ! grep -qE "^Restart: |safe to turn off|could not power off|PANIC|FAILED" "$1"
}
pd_model() {
    grep -qE "^EVENTS predicted=([0-9]+) logged=\1 same=yes$" <<< "$DT_OUT" &&
        grep -qE "^MENUS predicted=([0-9]+) logged=\1 same=yes$" <<< "$DT_OUT"
}
# (1-3) The mouse.
PD_ML=$OUT/serial-power-dialog-mouse.log
desktop_iso "power-mouse" "test=desktop desktoplog mouselog" ""
DT_OUT=""; DT_EXITED=no
if [ -n "$DT_ISO" ]; then
    desktop_boot_end "$PD_ML" "$DT_ISO" 1024x768 ready rel:-1000,-1000 to:m click "to:row@Power..." click wshot \
        "to:btn@Shut down" wshot press wshot release "wait:Power: shutting down (Live mode)"
else : > "$PD_ML"; fi
grep -E "^(Desktop: |Power: |ACPI: |Restart: )|^desktop: (menu M panel: Power|dialog Power)" "$PD_ML" | sed 's/^/      mouse: /'
# 1.5 stage 15e (CHANGED): the M menu is the M panel ("menu M panel: Power... chosen").
if grep -qxF "desktop: menu M panel: Power... chosen" "$PD_ML" &&
   grep -qE "^desktop: dialog Power opened at \([0-9]+, [0-9]+\) 360x172, Cancel focused$" "$PD_ML" &&
   grep -qxF "desktop: dialog Power: Shut down hover" "$PD_ML" && grep -qxF "desktop: dialog Power: Shut down pressed" "$PD_ML" &&
   pd_ws 1 && pd_ws 2 && pd_ws 3; then
    pass "[1.5] power dialog by the mouse: the M menu's Power... opens the power dialog (360x172 dp, Cancel focused, no ring); Shut down on hover, then pressed; the three screens equal tests/desktop_ref.py's rendering pixel for pixel"
else
    fail "[1.5] power dialog by the mouse: Power..., the dialog or Shut down's states: $(grep -E '^(WSCREEN [1-3]|qmp_desktop)' <<< "$DT_OUT" | tr '\n' ' ') (see ${PD_ML##*/})"
fi
if pd_off "$PD_ML"; then
    pass "[1.5] power dialog by the mouse: Shut down released on itself: 'Shut down chosen', 'Desktop: Shut down chosen in the power dialog: shutting down', 'Power: shutting down (Live mode)', one ACPI: line, and QEMU exited by itself (no reset, no fallback screen; booted once)"
else
    fail "[1.5] power dialog by the mouse: Shut down did not power off (QEMU exited by itself: $DT_EXITED; see ${PD_ML##*/})"
fi
if pd_model && grep -qE "^PACKETS sent=([0-9]+) exact=\1$" <<< "$DT_OUT"; then
    pass "[1.5] power dialog by the mouse: every window, menu, M button and dialog line as the model predicts, in order; every packet exact"
else
    fail "[1.5] power dialog by the mouse: the lines: $(grep -E '^(EVENTS|MENUS|PACKETS|qmp_desktop)' <<< "$DT_OUT" | tr '\n' ' ')"
fi
# (4-5) The keyboard.
PD_KL=$OUT/serial-power-dialog-keys.log
desktop_iso "power-keys" "test=desktop desktoplog mouselog" ""
DT_OUT=""; DT_EXITED=no
# 1.6a R4-3 (CHANGED): {left} in place of {up}: in the M panel Up from the
# first row now reaches the search field (the owner's key rules on the R4-3
# pre-code report), and Left from the first tile wraps to Power... (as Up
# did before); the same dialog, focus and power-off follow.
if [ -n "$DT_ISO" ]; then
    desktop_boot_end "$PD_KL" "$DT_ISO" 1024x768 ready windowed "type:{meta_l}{left}{ret}" wshot "type:{tab}{tab}" wshot \
        "type:{ret}" "wait:Power: shutting down (Live mode)"
else : > "$PD_KL"; fi
grep -E "^(Desktop: |Power: |ACPI: |Restart: )|^desktop: (menu M panel: Power|dialog Power)" "$PD_KL" | sed 's/^/      keys: /'
if grep -qE "^desktop: dialog Power opened at \([0-9]+, [0-9]+\) 360x172, Cancel focused \(the focus ring on\)$" "$PD_KL" &&
   awk '$0 == "desktop: dialog Power: Restart focused" && !r { r = NR }
        $0 == "desktop: dialog Power: Shut down focused" && r && !s { s = NR }
        END { exit !(r && s) }' "$PD_KL" && pd_ws 1 && pd_ws 2; then
    pass "[1.5] power dialog by the keyboard: meta_l, Left and Enter open it with the ring on Cancel; Tab focuses Restart, then Shut down; both screens pixel for pixel"
else
    fail "[1.5] power dialog by the keyboard: the dialog or Tab's focus: $(grep -E '^(WSCREEN [12]|qmp_desktop)' <<< "$DT_OUT" | tr '\n' ' ') (see ${PD_KL##*/})"
fi
if pd_off "$PD_KL" && pd_model; then
    pass "[1.5] power dialog by the keyboard: Enter on Shut down powers off as the mouse's click does (the same lines, QEMU exited by itself); every line as the model predicts"
else
    fail "[1.5] power dialog by the keyboard: Enter on Shut down: QEMU exited by itself: $DT_EXITED; $(grep -E '^(EVENTS|MENUS|qmp_desktop)' <<< "$DT_OUT" | tr '\n' ' ') (see ${PD_KL##*/})"
fi
echo "      [1.5] the power dialog: $(( $(date +%s) - PD_T0 )) s (report only)"

# ---- 1.5 stage 6: the D9 fix ----

section "[1.5] The D9 fix: save 0 fails at the mount (test=disksavefail), the store's dirty chunks dropped, later reads from the disk without a fault (stage 6)"
# docs/testing.md (the note found in S5, present since 1.4): when save 0 or
# the recount failed at the mount (D9), the store of changes was unmapped
# while its entry count stayed above 0, so the next read of /home searched
# entries in unmapped pages and faulted. kernel/fs/ext2_disk.c's
# ext2_d_unstore now empties the store first (no entry, no save in
# progress) and logs how many chunks it dropped. test=disksavefail makes
# every disk write of the mount fail (the AHCI driver's injected error, as
# test=blkdebug's): save 0 fails, so the volume mounts read-only with a
# dirty superblock chunk left. (1) The dropped line (at least 1 chunk), the
# mount: line read-only (a save failed), 'Disk mode, read-only', System
# ready, no PANIC or page fault. (2) At the console /home/note.txt reads
# back twice (each read searched the store before the fix) and touch
# /home/new.txt is refused (read-only). (The injected error is seen on the
# status register only, so a write may still reach the image: the image is
# not checked here.)
D9_T0=$(date +%s)
D9_W=$OUT/d9fix
rm -rf "${D9_W:?}" && mkdir -p "$D9_W/tree"
D9_OK=1
printf 'kept on the disk\n' > "$D9_W/tree/note.txt"
disk_mkfs "$D9_W/fs.img" 16384 1024 256 2048 "$D9_W/tree" > "$D9_W/mkfs.txt" 2>&1 &&
    disk_image mbr "$D9_W/fs.img" "$D9_W/disk.img" > /dev/null 2>&1 || D9_OK=0
D9_L=$OUT/serial-disksavefail.log
if [ "$D9_OK" -eq 1 ]; then
    boot_text "$D9_L" 120 "System ready." "x{wait:1}cat /home/note.txt{ret}{wait:1}cat /home/note.txt{ret}touch /home/new.txt{ret}echo end-of-d9fix{ret}" \
        0.05 $'\nend-of-d9fix\n' -m 128M -kernel "$KERNEL" -append "test=disksavefail" \
        -drive file="$D9_W/disk.img",if=none,id=d9-disk,format=raw -device ich9-ahci,id=d9-ahci,addr=0x5 \
        -device ide-hd,drive=d9-disk,bus=d9-ahci.0
else : > "$D9_L"; fi
grep -E '^(ext2|mount|Storage): |^ahci: port 0: WRITE' "$D9_L" | sed 's/^/      disksavefail: /'
if [ "$D9_OK" -eq 1 ] &&
   [ "$(grep -cE '^ext2: [1-9][0-9]* unsaved chunks dropped with the store of changes \(a save failed\): reads show the disk as it is; mounted read-only \(D9\)$' "$D9_L")" -eq 1 ] &&
   grep -qE "^mount: ext2 'madire-test' \(port 0, partition 1\) on /home as filesystem 1, read-only \(a save failed\); " "$D9_L" &&
   [ "$(grep '^Storage: ' "$D9_L" | grep -cF "; ext2 'madire-test' mounted read-only on /home (Disk mode, read-only)")" -eq 1 ] &&
   grep -qxF "System ready. Press any key to open the console." "$D9_L" && ! grep -qE 'PANIC|Page fault' "$D9_L"; then
    pass "[1.5] test=disksavefail: save 0 failed at the mount (D9): 'ext2: <n> unsaved chunks dropped with the store of changes (a save failed): reads show the disk as it is; mounted read-only (D9)' once, the mount: line read-only (a save failed), 'Disk mode, read-only'; System ready; no PANIC or page fault"
else
    fail "[1.5] test=disksavefail: the dropped line, the read-only mount or a healthy boot missing (see ${D9_L##*/})"
fi
expect_in_order "$D9_L" "[1.5] test=disksavefail: after the mount /home/note.txt reads back twice from the disk (no fault: the store is empty) and touch /home/new.txt is refused (read-only)" \
    "^madire> cat /home/note.txt$" "^kept on the disk$" "^madire> cat /home/note.txt$" "^kept on the disk$" \
    "^madire> touch /home/new.txt$" "^touch: '/home/new\.txt': the filesystem is read-only\.$" "^madire> echo end-of-d9fix$"
echo "      [1.5] the D9 fix: $(( $(date +%s) - D9_T0 )) s (report only)"

section "[1.5] The mouse wheel scrolls the Console window: 3 lines a notch, the desktop elsewhere ignores it (test=desktop, 1024x768x32; stage 7)"
# docs/plans/1.5.md, C8 (decision 13). One boot of a test ISO (test=desktop
# desktoplog mouselog); tests/qmp_wheel.py (wheel_boot, qemu-lib.sh) drives
# QMP's wheel-up and wheel-down buttons (QEMU's PS/2 mouse: ID 3, 4-byte
# packets; wheel-up -1). A key opens the Console window (not typed); "help"
# twice fills the scrollback; the pointer appears at (513, 384) (the
# screen's centre, moved by 1), inside the Console window's body as its
# "desktop: open Console" line places it. Over the window: one notch up
# scrolls back 3 lines (the view's top 3 lines above the live screen: line
# Y-27 of Y), a second 3 more (Y-30), one notch down 3 forward (Y-27), one
# more back at the bottom, then two notches in one packet 6 lines (Y-30);
# each console line after its "desktop: wheel <n> over the Console window"
# line; the cell grid (vga_shadow) while scrolled back shows the indicator
# on row 24 and the logged top line on row 0, and at the bottom no
# indicator. Then over the desktop at (13, 4) a notch is ignored ("desktop:
# wheel -1 ignored (not over the Console window)"), and no console line
# follows it. The same moves as the VirtualBox wheel probe (-Only wheel).
WH_T0=$(date +%s)
WH_L=$OUT/serial-wheel-console.log
WB_OUT=""
desktop_iso "wheel" "test=desktop desktoplog mouselog" ""
WH_SHV=$(nm "$OUT/madire.elf" | awk '$3 == "vga_shadow" { print $1 }')
WH_SHP=$(printf '0x%x' $(( 0x${WH_SHV:-0} - 0xffffffff80000000 )))
WH_SB='^console: scrolled back: line [0-9]+ of [0-9]+, top '
if [ -n "$DT_ISO" ]; then
    wheel_boot "$WH_L" 150 -cdrom "$DT_ISO" -- --screen 1024x768 --shadow "$WH_SHP" \
        "waitre:1:^display: frame [0-9]+$" "type:{ctrl+alt+t}" "waitre:1:^console: started$" \
        "type:help{ret}help{ret}echo wheel-fill{ret}" "wait:wheel-fill" move:1,0 \
        wheel:-1 "waitre:1:$WH_SB" grid:1 wheel:-1 "waitre:2:$WH_SB" wheel:1 "waitre:3:$WH_SB" \
        wheel:1 "waitre:1:^console: back at the bottom$" grid:2 wheel:-2 "waitre:4:$WH_SB" \
        move:-125,-95 move:-125,-95 move:-125,-95 move:-125,-95 wheel:-1 \
        "waitre:1:^desktop: wheel -1 ignored " move:1,0
else : > "$WH_L"; fi
grep -E "^Mouse: IntelliMouse|^Desktop: (shown|the wheel)|^desktop: (open Console|wheel)|^console: (scrolled|back)" "$WH_L" |
    sed 's/^/      /'
grep -E "^GRID " <<< "$WB_OUT" | sed 's/^/      /'
read -r WH_X WH_Y WH_W WH_H <<< "$(sed -nE 's/^desktop: open Console at \((-?[0-9]+), (-?[0-9]+)\) ([0-9]+)x([0-9]+)$/\1 \2 \3 \4/p' "$WH_L" | head -n 1)"
if grep -qxF "$MOUSE_WHEEL" "$WH_L" && grep -qxF "Desktop: Ctrl+Alt+T opened the Console window" "$WH_L" &&
   [ -n "${WH_H:-}" ] && [ "$WH_X" -lt 513 ] && [ "$((WH_X + WH_W - 1))" -gt 513 ] &&
   [ "$((WH_Y + 32))" -lt 384 ] && [ "$((WH_Y + WH_H - 1))" -gt 384 ] &&
   grep -qxF "Desktop: the wheel's first notch: -1 at (513, 384), over the Console window" "$WH_L" &&
   [ "$(grep -c "^Desktop: the wheel's first notch: " "$WH_L")" -eq 1 ]; then
    pass "[1.5] wheel: '$MOUSE_WHEEL' on the desktop boot; Ctrl+Alt+T opened the Console window ($WH_X, $WH_Y) ${WH_W}x${WH_H}; the pointer at (513, 384) inside its body; 'Desktop: the wheel's first notch: -1 at (513, 384), over the Console window' logged once"
else
    fail "[1.5] wheel: no ID 3 line, the Console window not opened by the key, the pointer not inside its body, or the first-notch line missing or repeated (see ${WH_L##*/})"
fi
WH_Y1=$(sed -nE "s/^console: scrolled back: line [0-9]+ of ([0-9]+), top .*/\\1/p" "$WH_L" | head -n 1)
WH_XS=$(sed -nE "s/^console: scrolled back: line ([0-9]+) of [0-9]+, top .*/\\1/p" "$WH_L" | tr '\n' ' ')
echo "      the scrolled-back lines' first lines: ${WH_XS:-none}of ${WH_Y1:-?} (expected Y-27 Y-30 Y-27 Y-30)"
if [ -n "${WH_Y1:-}" ] && [ "$WH_XS" = "$((WH_Y1 - 27)) $((WH_Y1 - 30)) $((WH_Y1 - 27)) $((WH_Y1 - 30)) " ] &&
   [ "$(grep -cE "^console: scrolled back: line [0-9]+ of $WH_Y1, top " "$WH_L")" -eq 4 ] && awk '
        /^desktop: wheel -1 over the Console window$/ { u++; if (u <= 2) { if (ex) bad = 1; ex = 1 } }
        /^desktop: wheel \+1 over the Console window$/ { d++; if (ex) bad = 1; ex = 1 }
        /^desktop: wheel -2 over the Console window$/ { t++; if (ex) bad = 1; ex = 1 }
        /^console: (scrolled back: line |back at the bottom$)/ { c++; if (!ex) bad = 1; ex = 0; if ($0 ~ /^console: back/) { b++; if (c != 4) bad = 1 } }
        END { exit !(u == 2 && d == 2 && t == 1 && c == 5 && b == 1 && !bad) }' "$WH_L"; then
    pass "[1.5] wheel: over the Console window one notch up scrolls back 3 lines (line $((WH_Y1 - 27)) of $WH_Y1), a second 3 more ($((WH_Y1 - 30))), one down 3 forward ($((WH_Y1 - 27))), one more back at the bottom, two notches in one packet 6 lines ($((WH_Y1 - 30))); each console line after its 'desktop: wheel <n> over the Console window' line"
else
    fail "[1.5] wheel: the scrolled-back lines are not ${WH_Y1:-Y}-27, -30, -27, the bottom, -30, or not each after its desktop: wheel line (got: ${WH_XS:-none})"
fi
WH_TOP=$(sed -nE "s/^console: scrolled back: line [0-9]+ of [0-9]+, top '(.*)'$/\\1/p" "$WH_L" | head -n 1)
WH_G1=$(grep -E "^GRID 1 " <<< "$WB_OUT")
WH_G2=$(grep -E "^GRID 2 " <<< "$WB_OUT")
WH_R0=$(sed -nE "s/^GRID 1 row0='(.*)' row24='.*'$/\\1/p" <<< "$WH_G1")
if [ -n "${WH_Y1:-}" ] && [ -n "$WH_TOP" ] && [[ "$WH_R0" == "$WH_TOP"* ]] &&
   grep -qxF "GRID 1 row0='$WH_R0' row24='-- scrolled back: line $((WH_Y1 - 27)) of $WH_Y1 (Shift+PgUp/PgDn; any key returns) --'" <<< "$WH_G1" &&
   [ -n "$WH_G2" ] && ! grep -qE "row24='-- scrolled back: " <<< "$WH_G2"; then
    pass "[1.5] wheel: the Console window shows the view: the grid's row 24 is the indicator '-- scrolled back: line $((WH_Y1 - 27)) of $WH_Y1 (Shift+PgUp/PgDn; any key returns) --' and row 0 the logged top line '$WH_TOP'; back at the bottom row 24 is not the indicator"
else
    fail "[1.5] wheel: the grid does not show the scrolled-back view (row 24, row 0 '$WH_TOP') or still shows the indicator at the bottom (${WH_G1:-no GRID 1}; ${WH_G2:-no GRID 2})"
fi
if grep -qxF "desktop: wheel -1 ignored (not over the Console window)" "$WH_L" &&
   ! sed -n '/^desktop: wheel -1 ignored (not over the Console window)$/,$p' "$WH_L" | grep -qE "^console: (scrolled back|back at the bottom)"; then
    pass "[1.5] wheel: over the desktop at (13, 4) a notch is ignored ('desktop: wheel -1 ignored (not over the Console window)'), and no console line follows it"
else
    fail "[1.5] wheel: the notch over the desktop was not ignored, or a console line followed it (see ${WH_L##*/})"
fi
if grep -qE "^PACKETS sent=([0-9]+) exact=\1$" <<< "$WB_OUT" && grep -qxF "PACKETS sent=12 exact=12" <<< "$WB_OUT" &&
   grep -qxF "mouse: packet 2: dx +0 dy +0 buttons --- wheel -1 at (513, 384)" "$WH_L" &&
   grep -qxF "mouse: packet 6: dx +0 dy +0 buttons --- wheel -2 at (513, 384)" "$WH_L" &&
   ! grep -qE "PANIC|FAILED|MISMATCH|events dropped|bytes dropped|qmp_wheel: ERROR" "$WH_L" &&
   ! grep -qE "^(qmp_wheel: ERROR|WAIT )" <<< "$WB_OUT"; then
    pass "[1.5] wheel: every packet exact (12: moves and the wheel's 'wheel -1', 'wheel +1', 'wheel -2' with their position); no panic, FAILED line, MISMATCH or dropped byte"
else
    fail "[1.5] wheel: a packet not exact, a wait not met, or a panic, FAILED line or dropped byte ($(grep -E '^(PACKETS|MISMATCH|WAIT|qmp_wheel)' <<< "$WB_OUT" | head -n 3 | tr '\n' ' '))"
fi
echo "      [1.5] the mouse wheel (part 5): $(( $(date +%s) - WH_T0 )) s (report only)"

section "[1.5] Window management: the taskbar's window buttons, minimise, maximise, the double click, the middle click, Alt+Tab (test=desktop desktopabout, 1024x768x32; stage 8)"
# docs/plans/1.5.md, C4 and the note at the top (Alt+Tab); ui_window.h. One
# boot of a test ISO (test=desktop desktopabout desktoplog mouselog: the
# About window open at the start); tests/qmp_desktop.py follows every packet
# and key with tests/desktop_ref.py's model (WM, Menus) and compares seven
# screens with its rendering (the Console window's grid from vga_shadow):
# (1) a click on the desktop, Ctrl+Alt+T opens the Console window: two windows,
# two taskbar buttons (the Console window's focused); (2) the focused
# window's taskbar button minimises it; its button again restores it;
# About's taskbar button raises and focuses it (it lies under the Console
# window); (3) About's maximise button: the area above the taskbar (its
# content centred);
# the restore button puts it back; a double click on its title bar
# maximises it, another restores it; (4) back to normal; the Console
# window's minimise button, then a middle click on its taskbar button
# closes it (hides); (5) About alone; a click on the desktop, a key opens
# the Console window again, then Alt+Tab (Alt held, Tab, Alt released)
# chooses About; (6) About focused; About minimised by its button;
# Shift+Alt+Tab marks it and restores it; Alt+Tab, Tab, Esc cancels; Alt
# held with one Tab: (7) the ring on the Console window's taskbar button;
# Alt released chooses it; then plain Tab completes "ech" in the Console
# window ("echo tab-ok"). Every window and menu line as the model predicts,
# in order; every packet exact.
W8P_T0=$(date +%s)
W8P_L=$OUT/serial-window-management.log
# 1.6 stage 2: Ctrl+Alt+T opens the Console window here as kseq steps (in
# order through input-send-event): a type: step's send-key releases the
# chord 20 ms later on QEMU's own timer, after the next kseq's Alt and Tab
# could already be in (Ctrl still held: Ctrl+Alt+Tab, no switch). The same
# in R9B's second boot, where Super+D follows at once.
desktop_iso "winmgmt" "test=desktop desktopabout desktoplog mouselog" ""
W8P_SHV=$(nm "$OUT/madire.elf" | awk '$3 == "vga_shadow" { print $1 }')
W8P_SHP=$(printf '0x%x' $(( 0x${W8P_SHV:-0} - 0xffffffff80000000 )))
DT_OUT=""
if [ -n "$DT_ISO" ]; then
    DT_UNTIL="" desktop_boot "$W8P_L" "$DT_ISO" 1024x768 ready rel:-1000,-1000 to:desktop click "type:{ctrl+alt+t}" wshot \
        to:task@Console click wshot to:task@Console click to:task@About click \
        to:max@About click wshot to:max@About click to:title@About dclick to:title@About dclick wshot \
        to:min@Console click to:task@Console mpress wshot \
        to:desktop click "kseq:ctrl:down,alt:down,t,alt:up,ctrl:up" "kseq:alt:down,tab,alt:up" wshot \
        to:min@About click "kseq:shift:down,alt:down,tab,alt:up,shift:up" "kseq:alt:down,tab,tab,esc,alt:up" \
        "kseq:alt:down,tab" wshot "kseq:alt:up" "type:ech{tab}tab-ok{ret}" "wait:tab-ok" \
        --about --shadow "$W8P_SHP"
else : > "$W8P_L"; fi
grep -E "^desktop: (open|close|focus|minimise [A-Z]|restore|maximise [A-Z]|unmaximise|switch)" "$W8P_L" | head -n 40 | sed 's/^/      /'
grep -E "^(WSCREEN|EVENTS|MENUS|PACKETS|qmp_desktop)" <<< "$DT_OUT" | sed 's/^/      /'
w8_ws() { grep -qE "^WSCREEN $1 size=1024x768 differ=0 " <<< "$DT_OUT"; }
if grep -qxF "Desktop: Ctrl+Alt+T opened the Console window" "$W8P_L" && w8_ws 1; then
    pass "[1.5] window management: About and the Console window open, the taskbar shows a button for each (icon-only since 1.5 stage 15f, the title in a tooltip; the Console window's focused: the plate and the accent line); the title bars show minimise and maximise (About) and minimise (the Console window); the screen equals the reference pixel for pixel"
else
    fail "[1.5] window management: two windows and their taskbar buttons: $(grep -E '^(WSCREEN 1|qmp_desktop)' <<< "$DT_OUT" | tr '\n' ' ') (see ${W8P_L##*/})"
fi
if awk '$0 == "desktop: minimise Console" && !m { m = NR } $0 == "desktop: restore Console" && m && !r { r = NR }
        END { exit !(m && r) }' "$W8P_L" && w8_ws 2; then
    pass "[1.5] window management: the focused Console window's taskbar button minimises it (logged; the screen without it pixel for pixel) and the button again restores it (logged)"
else
    fail "[1.5] window management: minimise and restore by the taskbar button: $(grep -E '^(WSCREEN 2|qmp_desktop)' <<< "$DT_OUT" | tr '\n' ' ')"
fi
# 1.6a R4-2c (CHANGED): the area above the floating taskbar is 1024x696
# (was 1024x728 above the 40 px bar), and About opens centred in it at
# (336, 159) (was 175); the same steps, each screen still the model's.
if [ "$(grep -cxF "desktop: maximise About to (0, 0) 1024x696" "$W8P_L")" -eq 2 ] &&
   [ "$(grep -cxF "desktop: unmaximise About to (336, 159) 352x377" "$W8P_L")" -eq 2 ] && w8_ws 3 && w8_ws 4; then
    pass "[1.5] window management: About's maximise button fills the area above the taskbar (0, 0) 1024x696 (its content centred; the restore icon) pixel for pixel; its restore button and a double click on the title bar (maximise, then restore) each logged; back at (336, 159) 352x377 pixel for pixel"
else
    fail "[1.5] window management: maximise, restore or the double click: $(grep -E '^(WSCREEN [34]|qmp_desktop)' <<< "$DT_OUT" | tr '\n' ' ')"
fi
if grep -qxF "desktop: close Console (middle click)" "$W8P_L" && w8_ws 5; then
    pass "[1.5] window management: a middle click on the minimised Console window's taskbar button closes (hides) it: logged; About alone with one taskbar button pixel for pixel"
else
    fail "[1.5] window management: the middle click: $(grep -E '^(WSCREEN 5|qmp_desktop)' <<< "$DT_OUT" | tr '\n' ' ')"
fi
if awk '$0 == "desktop: switch: About marked (Alt+Tab)" { a++ } $0 == "desktop: switch: About chosen (Alt released)" { c++ }
        $0 == "desktop: switch: cancelled (Esc)" { x++ }
        $0 == "desktop: restore About" && c >= 1 { r++ }
        END { exit !(a >= 2 && c == 2 && x == 1 && r >= 1) }' "$W8P_L" && w8_ws 6; then
    pass "[1.5] window management: Alt+Tab marks the previous window (About) and Alt's release chooses it (the screen pixel for pixel); Shift+Alt+Tab marks the minimised About and restores it; Alt+Tab, Tab, Esc cancels (logged)"
else
    fail "[1.5] window management: Alt+Tab, Shift+Alt+Tab or Esc: $(grep -E '^(WSCREEN 6|qmp_desktop)' <<< "$DT_OUT" | tr '\n' ' ')"
fi
if grep -qxF "desktop: switch: Console marked (Alt+Tab)" "$W8P_L" && grep -qxF "desktop: switch: Console chosen (Alt released)" "$W8P_L" &&
   w8_ws 7; then
    pass "[1.5] window management: with Alt held after one Tab the ring is on the Console window's taskbar button and nothing else has moved (pixel for pixel); Alt's release chooses it"
else
    fail "[1.5] window management: the Alt+Tab ring: $(grep -E '^(WSCREEN 7|qmp_desktop)' <<< "$DT_OUT" | tr '\n' ' ')"
fi
if grep -qxF "madire> echo tab-ok" "$W8P_L" && grep -qxF "tab-ok" "$W8P_L" &&
   grep -qxF "desktop: switch: Console chosen (Alt released)" "$W8P_L" &&
   ! sed '0,/^desktop: switch: Console chosen (Alt released)$/d' "$W8P_L" | grep -q "^desktop: switch:"; then
    pass "[1.5] window management: plain Tab still reaches the focused Console window: \"ech\" Tab completes to \"echo \" (madire> echo tab-ok, then tab-ok); no switch line after it"
else
    fail "[1.5] window management: plain Tab in the Console window did not complete, or a switch line followed it (see ${W8P_L##*/})"
fi
if grep -qE "^EVENTS predicted=([0-9]+) logged=\1 same=yes$" <<< "$DT_OUT" &&
   grep -qE "^MENUS predicted=([0-9]+) logged=\1 same=yes$" <<< "$DT_OUT" &&
   grep -qE "^PACKETS sent=([0-9]+) exact=\1$" <<< "$DT_OUT" &&
   ! grep -qE "PANIC|FAILED|events dropped|bytes dropped|events not logged|MISMATCH" "$W8P_L"; then
    pass "[1.5] window management: every window line (open, raise, focus, minimise, restore, maximise, the buttons' states, the taskbar buttons' states, switch) and every menu line as the model predicts, in order; every packet exact; no panic, FAILED line or drop"
else
    fail "[1.5] window management: the lines: $(grep -E '^(EVENTS|MENUS|PACKETS|qmp_desktop)' <<< "$DT_OUT" | tr '\n' ' ')"
fi
echo "      [1.5] window management (part 5): $(( $(date +%s) - W8P_T0 )) s (report only)"

section "[1.5] Resizing by the edges and corners: About's grab band, its minimum, the area above the taskbar, its full-width surface, desktopnosurface (test=desktop desktopabout, 1024x768x32; stage 9)"
# docs/plans/1.5.md, C4; ui_window.h (1.5 stage 9). Boot 1 (test=desktop
# desktopabout desktoplog mouselog: About open at the start, (336, 175)
# 352x377, resizable, its own size the smallest): tests/qmp_desktop.py
# follows every packet with tests/desktop_ref.py's model and compares eight
# screens with its rendering (the Console window's grid from vga_shadow):
# (1) About's right edge dragged 100 px right: 452x377; (2) its bottom-left
# corner 80 px left and 60 down: (256, 175) 532x437; (3) its top edge 100
# up: (256, 75) 532x537; (4) maximised by its button (drawn from its
# surface); (5) restored to the resized rectangle, then dragged by its title
# bar 100 right and 50 down: (356, 125); (6) its right edge, then its bottom
# edge, dragged far inwards (the pointer stops at the screen's edge): each
# stops at the minimum, 352 and 377; (7) its bottom-right corner dragged far
# out (the pointer stops at the screen's corner): the right edge stops at
# the screen's, the bottom at the taskbar's top, 668x603; then its top-left
# corner far out: (0, 0) 1024x728, the whole area above the taskbar, not
# maximised; (8) About minimised, Ctrl+Alt+T opens the Console window (not
# resizable): a press 2 px inside its left edge and a move of 100 px left
# change nothing. About's surface is the screen's width by the area above
# the taskbar (desktop_surface_size), modelled by tests/pagetables.py. Boot
# 2 (the same with desktopnosurface): the right edge and the bottom-left
# corner as in (1) and (2), then maximised: both screens drawn on exposure.
# The RESIZE lines give each resize: the window before, the pointer's own
# movement and where the rules put it; every value below was worked out
# from the rules by hand.
# 1.6a R4-2c (CHANGED): the area above the floating taskbar is 1024x696
# (was 1024x728 above the 40 px bar). About opens centred in it at
# (336, 159) (was 175), so every y above is 16 less: (256, 159), (256, 59),
# (356, 109); the bottom stops at 696: 668x587 (was 668x603); the full area
# 1024x696; the bottom edge's move to the top 641 px (was 657) and the
# top-left corner's 113 (was 129), the pointer starting 16 px higher; the
# Console window opens at (191, 131) (was 147). Worked out by hand again.
R9_T0=$(date +%s)
R9_L=$OUT/serial-window-resize.log
R9_N=$OUT/serial-window-resize-nosurface.log
desktop_iso "winresize" "test=desktop desktopabout desktoplog mouselog" ""
R9_SHV=$(nm "$OUT/madire.elf" | awk '$3 == "vga_shadow" { print $1 }')
R9_SHP=$(printf '0x%x' $(( 0x${R9_SHV:-0} - 0xffffffff80000000 )))
DT_OUT=""
if [ -n "$DT_ISO" ]; then
    DT_UNTIL="" desktop_boot "$R9_L" "$DT_ISO" 1024x768 ready rel:-1000,-1000 \
        to:edge-right@About resize:100,0 wshot to:edge-bottomleft@About resize:-80,60 wshot \
        to:edge-top@About resize:0,-100 wshot to:max@About click wshot to:max@About click to:title drag:100,50 wshot \
        to:edge-right@About resize:-1000,0 to:edge-bottom@About resize:0,-1000 wshot \
        to:edge-bottomright@About resize:2000,2000 to:edge-topleft@About resize:-2000,-2000 wshot \
        to:min@About click "type:{ctrl+alt+t}" to:body@Console rel:-6,0 press rel:-100,0 release wshot \
        --about --shadow "$R9_SHP"
else : > "$R9_L"; fi
R9_OUT=$DT_OUT
desktop_iso "winresize-nosurface" "test=desktop desktopabout desktopnosurface desktoplog mouselog" ""
DT_OUT=""
if [ -n "$DT_ISO" ]; then
    DT_UNTIL="" desktop_boot "$R9_N" "$DT_ISO" 1024x768 ready rel:-1000,-1000 \
        to:edge-right@About resize:100,0 to:edge-bottomleft@About resize:-80,60 wshot to:max@About click wshot --about
else : > "$R9_N"; fi
R9_NOUT=$DT_OUT
R9_PT=$(python3 "$(dirname "$0")/pagetables.py" "$R9_L" --label "window-resize")
grep -E "^Desktop: (slot 506: window surface|window About)|^desktop: (resize|maximise|unmaximise|drag|open Console)" "$R9_L" |
    head -n 20 | sed 's/^/      /'
grep -E "^(WSCREEN|RESIZE|DRAG|EVENTS|MENUS|PACKETS|qmp_desktop)" <<< "$R9_OUT" | sed 's/^/      /'
grep -E "^(WSCREEN|RESIZE|EVENTS|PACKETS|qmp_desktop)" <<< "$R9_NOUT" | sed 's/^/      nosurface: /'
grep -E "^PAGETABLES_SURFACES" <<< "$R9_PT" | sed 's/^/      /'
# r9_ws <n> <qmp_desktop output>: screen n equals the reference.
r9_ws() { grep -qE "^WSCREEN $1 size=1024x768 differ=0 " <<< "$2"; }
# r9_rs <output> <n> <edges> <from> <moved> <got>: RESIZE line n, whole.
r9_rs() { grep -qxF "RESIZE $2 About edges $3 from $4 moved $5 got $6" <<< "$1"; }
if r9_rs "$R9_OUT" 1 2 "(336, 159) 352x377" "(100, 0)" "(336, 159) 452x377" &&
   grep -qxF "desktop: resize About to (336, 159) 452x377" "$R9_L" && r9_ws 1 "$R9_OUT"; then
    pass "[1.5] window resize: About's right edge dragged 100 px right: 452x377, its left edge where it was (logged as predicted: desktop: resize About to (336, 159) 452x377); its content centred in its own size; the screen equals the reference pixel for pixel"
else
    fail "[1.5] window resize: the right edge: $(grep -E '^(RESIZE 1 |WSCREEN 1 |qmp_desktop)' <<< "$R9_OUT" | tr '\n' ' ') (see ${R9_L##*/})"
fi
if r9_rs "$R9_OUT" 2 9 "(336, 159) 452x377" "(-80, 60)" "(256, 159) 532x437" &&
   grep -qxF "desktop: resize About to (256, 159) 532x437" "$R9_L" && r9_ws 2 "$R9_OUT"; then
    pass "[1.5] window resize: About's bottom-left corner dragged 80 px left and 60 down moves its left and bottom edges together: (256, 159) 532x437 (logged as predicted); the screen equals the reference pixel for pixel"
else
    fail "[1.5] window resize: the bottom-left corner: $(grep -E '^(RESIZE 2 |WSCREEN 2 |qmp_desktop)' <<< "$R9_OUT" | tr '\n' ' ')"
fi
if r9_rs "$R9_OUT" 3 4 "(256, 159) 532x437" "(0, -100)" "(256, 59) 532x537" &&
   grep -qxF "desktop: resize About to (256, 59) 532x537" "$R9_L" && r9_ws 3 "$R9_OUT"; then
    pass "[1.5] window resize: About's top edge dragged 100 px up: (256, 59) 532x537, its bottom edge where it was (logged as predicted); the screen equals the reference pixel for pixel"
else
    fail "[1.5] window resize: the top edge: $(grep -E '^(RESIZE 3 |WSCREEN 3 |qmp_desktop)' <<< "$R9_OUT" | tr '\n' ' ')"
fi
if grep -qxF "desktop: maximise About to (0, 0) 1024x696" "$R9_L" &&
   grep -qxF "desktop: unmaximise About to (256, 59) 532x537" "$R9_L" &&
   grep -qxF "DRAG 1 asked (356, 109) got (356, 109) 532x537 bar 696 left -484" <<< "$R9_OUT" &&
   grep -qxF "desktop: drag About to (356, 109) 532x537" "$R9_L" && r9_ws 4 "$R9_OUT" && r9_ws 5 "$R9_OUT"; then
    pass "[1.5] window resize: the resized About maximised (the area above the taskbar, pixel for pixel) and restored to its resized rectangle (256, 59) 532x537 (logged); then a drag by its title bar moves it 1:1 at its new size, to (356, 109) (logged as predicted); the screen equals the reference pixel for pixel"
else
    fail "[1.5] window resize: maximise and restore after a resize, or the drag: $(grep -E '^(DRAG 1 |WSCREEN [45] |qmp_desktop)' <<< "$R9_OUT" | tr '\n' ' ')"
fi
if r9_rs "$R9_OUT" 4 2 "(356, 109) 532x537" "(-883, 0)" "(356, 109) 352x537" &&
   r9_rs "$R9_OUT" 5 8 "(356, 109) 352x537" "(0, -641)" "(356, 109) 352x377" &&
   grep -qxF "desktop: resize About to (356, 109) 352x537" "$R9_L" &&
   grep -qxF "desktop: resize About to (356, 109) 352x377" "$R9_L" && r9_ws 6 "$R9_OUT"; then
    pass "[1.5] window resize: About's right edge and then its bottom edge dragged to the screen's left and top edges stop at its minimum, its own size 352x377 (logged as predicted); the screen equals the reference pixel for pixel"
else
    fail "[1.5] window resize: the minimum: $(grep -E '^(RESIZE [45] |WSCREEN 6 |qmp_desktop)' <<< "$R9_OUT" | tr '\n' ' ')"
fi
if r9_rs "$R9_OUT" 6 10 "(356, 109) 352x377" "(320, 286)" "(356, 109) 668x587" &&
   r9_rs "$R9_OUT" 7 5 "(356, 109) 668x587" "(-360, -113)" "(0, 0) 1024x696" &&
   grep -qxF "desktop: resize About to (356, 109) 668x587" "$R9_L" &&
   grep -qxF "desktop: resize About to (0, 0) 1024x696" "$R9_L" &&
   [ "$(grep -cxF "desktop: maximise About to (0, 0) 1024x696" "$R9_L")" -eq 1 ] && r9_ws 7 "$R9_OUT"; then
    pass "[1.5] window resize: About's bottom-right corner dragged past the screen's corner stops at the screen's right edge and the taskbar's top (668x587), its top-left corner past the screen's top-left at (0, 0): 1024x696, the whole area above the taskbar, not maximised (logged as predicted; no second maximise line); the screen equals the reference pixel for pixel"
else
    fail "[1.5] window resize: the area's limits: $(grep -E '^(RESIZE [67] |WSCREEN 7 |qmp_desktop)' <<< "$R9_OUT" | tr '\n' ' ')"
fi
if grep -qxF "Desktop: Ctrl+Alt+T opened the Console window" "$R9_L" &&
   grep -qxF "desktop: open Console at (191, 131) 642x433" "$R9_L" &&
   ! grep -qE "^desktop: (resize|drag) Console " "$R9_L" && r9_ws 8 "$R9_OUT"; then
    pass "[1.5] window resize: the Console window (not resizable, 80x25) has no grab band: a press 2 px inside its left edge and a move of 100 px to the left change nothing (no resize or drag line; it stays at (191, 131) 642x433); the screen equals the reference pixel for pixel"
else
    fail "[1.5] window resize: the Console window's edge: $(grep -E '^(WSCREEN 8 |qmp_desktop)' <<< "$R9_OUT" | tr '\n' ' ')"
fi
# 1.6a R4-2 (CHANGED: Files' surface, the owner's option (a)): Console, Files, then About.
# 1.6a R4-2c (CHANGED): 1024x696, 696 pages (the area above the floating bar).
if grep -qE "^Desktop: slot 506: window surface About at 0xfffffd00[0-9a-f]{8} \(696 pages of free RAM, 1024x696, pitch 4096\), [0-9]+ page tables; " "$R9_L" &&
   grep -qE "^PAGETABLES_SURFACES label=window-resize cache=present surfaces=Console,Files,About computed=([0-9]+/[0-9]+) logged=\1 MATCH$" <<< "$R9_PT" &&
   ! grep -q "^Desktop: window About drawn on exposure" "$R9_L" && r9_ws 4 "$R9_OUT" && r9_ws 7 "$R9_OUT"; then
    pass "[1.5] window resize: About's surface is the screen's width by the area above the taskbar (1024x696, 696 pages, pitch 4096), so its resized and maximised screens are drawn from it (pixel for pixel); tests/pagetables.py models slot 506 with it (and Files' surface before it, 1.6a R4-2): tables and pages equal the kernel's walk"
else
    fail "[1.5] window resize: About's full-width surface: $(grep -E '^Desktop: (slot 506: window surface About|window About)' "$R9_L" | tr '\n' ' ') $(grep -E '^PAGETABLES_SURFACES' <<< "$R9_PT")"
fi
if grep -qxF "Desktop: window About drawn on exposure (test option desktopnosurface)" "$R9_N" &&
   r9_rs "$R9_NOUT" 1 2 "(336, 159) 352x377" "(100, 0)" "(336, 159) 452x377" &&
   r9_rs "$R9_NOUT" 2 9 "(336, 159) 452x377" "(-80, 60)" "(256, 159) 532x437" &&
   grep -qxF "desktop: resize About to (256, 159) 532x437" "$R9_N" &&
   grep -qxF "desktop: maximise About to (0, 0) 1024x696" "$R9_N" && r9_ws 1 "$R9_NOUT" && r9_ws 2 "$R9_NOUT" &&
   grep -qE "^EVENTS predicted=([0-9]+) logged=\1 same=yes$" <<< "$R9_NOUT" &&
   grep -qE "^PACKETS sent=([0-9]+) exact=\1$" <<< "$R9_NOUT" &&
   ! grep -qE "PANIC|FAILED|events dropped|bytes dropped|events not logged|MISMATCH" "$R9_N"; then
    pass "[1.5] window resize, desktopnosurface: About drawn on exposure, resized by its right edge and its bottom-left corner as with a surface (logged as predicted) and then maximised: both screens equal the reference pixel for pixel; every window line as the model predicts, every packet exact; no panic, FAILED line or drop"
else
    fail "[1.5] window resize, desktopnosurface: $(grep -E '^(RESIZE|WSCREEN|EVENTS|PACKETS|qmp_desktop)' <<< "$R9_NOUT" | tr '\n' ' ') (see ${R9_N##*/})"
fi
if grep -qE "^EVENTS predicted=([0-9]+) logged=\1 same=yes$" <<< "$R9_OUT" &&
   grep -qE "^MENUS predicted=([0-9]+) logged=\1 same=yes$" <<< "$R9_OUT" &&
   grep -qE "^PACKETS sent=([0-9]+) exact=\1$" <<< "$R9_OUT" &&
   ! grep -qE "PANIC|FAILED|events dropped|bytes dropped|events not logged|MISMATCH" "$R9_L"; then
    pass "[1.5] window resize: every window line (raise, focus, resize, maximise, unmaximise, drag, minimise, open, the buttons' and taskbar buttons' states) and every menu line as the model predicts, in order; every packet exact; no panic, FAILED line or drop"
else
    fail "[1.5] window resize: the lines: $(grep -E '^(EVENTS|MENUS|PACKETS|qmp_desktop)' <<< "$R9_OUT" | tr '\n' ' ')"
fi
echo "      [1.5] window resize (part 5): $(( $(date +%s) - R9_T0 )) s (report only)"

section "[1.5] Snapping and the window shortcuts: snap to the top and to the halves, dragging away, the Super key's shortcuts, the Super key opening the menu on its release, Alt+F4 (test=desktop desktopabout, 1024x768x32; stage 9b)"
# docs/plans/1.5.md, C4 and item (6) with its S9b rules; ui_window.h and
# deskkeys_core.h (1.5 stage 9b). Two boots of a test ISO (test=desktop
# desktopabout desktoplog mouselog: About open at the start, (336, 175)
# 352x377); tests/qmp_desktop.py follows every packet and key with
# tests/desktop_ref.py's model (its DeskKeys, Menus and WM) and compares the
# screens with its rendering (the Console window's grid from vga_shadow);
# keys are sent one event at a time (kseq: QMP input-send-event; Pause gives
# E1 1D 45 E1 9D C5 and no release). Boot A: (1) About's title bar dragged
# to the screen's top edge: maximised, no drag line; (2) dragged away from
# the top: restored at its size under the pointer, (193, 127), then dragged
# on to (266, 150); (3) dragged to the left edge: the left half; (4)
# Super+Right on the left half restores it, Super+Right again: the right
# half; Super+Left restores it; (5) Super+Up maximises, Super+Down
# restores, Super+Down again minimises; (6) Super+Pause restores About; (7)
# the Console window (opened by a key): dragged to the top and to the left
# edge it only moves (it cannot maximise and is not resizable), Super+Up
# does nothing, Super+Down minimises it. Boot B: (1) the Super key held: no
# menu; released alone: the M menu; held while the mouse clicks: no menu;
# (2) Super+D minimises About and the Console window, again restores both;
# (3) Super+D, Super+Pause (About restored), Super+D: a fresh set (About
# alone), Super+D restores it; (4) Super+M minimises both, Super+Shift+M
# restores both; (5) with Alt held, F4 closes About, F4 hides the Console
# window, F4 with no window focused does nothing (no line, no window
# opened); Super+Pause opens About, then F4 while Alt+Tab is switching is
# ignored and Esc cancels. Every value below was worked out from the rules.
R9B_T0=$(date +%s)
R9B_A=$OUT/serial-window-snap.log
R9B_B=$OUT/serial-window-shortcuts.log
desktop_iso "winsnap" "test=desktop desktopabout desktoplog mouselog" ""
R9B_SHV=$(nm "$OUT/madire.elf" | awk '$3 == "vga_shadow" { print $1 }')
R9B_SHP=$(printf '0x%x' $(( 0x${R9B_SHV:-0} - 0xffffffff80000000 )))
DT_OUT=""
if [ -n "$DT_ISO" ]; then
    DT_UNTIL="" desktop_boot "$R9B_A" "$DT_ISO" 1024x768 ready rel:-1000,-1000 \
        to:title drag:-100,-400 wshot to:title drag:200,150 wshot to:title drag:-1000,0 wshot \
        "kseq:meta_l:down,right,meta_l:up" "kseq:meta_l:down,right,meta_l:up" wshot "kseq:meta_l:down,left,meta_l:up" \
        "kseq:meta_l:down,up,meta_l:up" "kseq:meta_l:down,down,meta_l:up" "kseq:meta_l:down,down,meta_l:up" wshot \
        "kseq:meta_l:down,pause,meta_l:up" wshot \
        to:desktop click "type:{ctrl+alt+t}" to:title drag:0,-400 to:title drag:-1000,0 \
        "kseq:meta_l:down,up,meta_l:up" "kseq:meta_l:down,down,meta_l:up" wshot \
        --about --shadow "$R9B_SHP"
else : > "$R9B_A"; fi
R9B_AOUT=$DT_OUT
DT_OUT=""
if [ -n "$DT_ISO" ]; then
    DT_UNTIL="" desktop_boot "$R9B_B" "$DT_ISO" 1024x768 ready rel:-1000,-1000 \
        "kseq:meta_l:down" wshot "kseq:meta_l:up" wshot "type:{esc}" "kseq:meta_l:down" to:desktop click \
        "kseq:meta_l:up" wshot \
        "kseq:ctrl:down,alt:down,t,alt:up,ctrl:up" "kseq:meta_l:down,d,meta_l:up" wshot "kseq:meta_l:down,d,meta_l:up" wshot \
        "kseq:meta_l:down,d,meta_l:up" "kseq:meta_l:down,pause,meta_l:up" "kseq:meta_l:down,d,meta_l:up" \
        "kseq:meta_l:down,d,meta_l:up" \
        to:task@Console click "kseq:meta_l:down,m,meta_l:up" wshot "kseq:meta_l:down,shift:down,m,shift:up,meta_l:up" wshot \
        "kseq:meta_l:down,pause,meta_l:up" "kseq:alt:down,f4,f4,f4,alt:up" wshot \
        "kseq:meta_l:down,pause,meta_l:up" "kseq:alt:down,tab,f4,esc,alt:up" \
        --about --shadow "$R9B_SHP"
else : > "$R9B_B"; fi
R9B_BOUT=$DT_OUT
grep -E "^desktop: (maximise|unmaximise|snap|unsnap|drag|shortcut|minimise [A-Z]|restore|close|open|switch|menu M panel (opened|closed))" "$R9B_A" "$R9B_B" |
    head -n 60 | sed 's/^/      /'
grep -E "^(WSCREEN|DRAG|EVENTS|MENUS|PACKETS|qmp_desktop)" <<< "$R9B_AOUT" | sed 's/^/      boot A: /'
grep -E "^(WSCREEN|EVENTS|MENUS|PACKETS|qmp_desktop)" <<< "$R9B_BOUT" | sed 's/^/      boot B: /'
# r9b_ws <n> <qmp_desktop output>: screen n equals the reference.
r9b_ws() { grep -qE "^WSCREEN $1 size=1024x768 differ=0 " <<< "$2"; }
# r9b_order <log> <line>...: the lines, each exactly, in this order (later
# ones after earlier ones; other lines may come between).
r9b_order() {
    local log=$1
    shift
    awk -v want="$(printf '%s\n' "$@")" 'BEGIN { n = split(want, w, "\n"); if (w[n] == "") n--; k = 1 }
         k <= n && $0 == w[k] { k++ } END { exit !(k > n) }' "$log"
}
# 1.6a R4-2c (CHANGED): the area above the floating taskbar is 1024x696
# (was 1024x728 above the 40 px bar): maximised 1024x696, the halves
# 512x696, every DRAG line's "bar 696" (was 728); About opens at
# (336, 159) and the Console window at (191, 131) (were 175 and 147). The
# places the drags and Super+arrows give, (193, 127) and (266, 150), are
# the pointer's and stay; each screen still equals the model's.
if grep -qxF "DRAG 1 asked (236, -16) got (0, 0) 1024x696 bar 696 left -976" <<< "$R9B_AOUT" &&
   r9b_order "$R9B_A" "desktop: maximise About to (0, 0) 1024x696" "desktop: unmaximise About to (193, 127) 352x377" &&
   [ "$(grep -c "^desktop: drag About to " "$R9B_A")" -eq 1 ] && r9b_ws 1 "$R9B_AOUT"; then
    pass "[1.5] window snapping: About's title bar dragged to the screen's top edge maximises it (0, 0) 1024x696, with no drag line (logged as predicted); the screen equals the reference pixel for pixel"
else
    fail "[1.5] window snapping: snap to the top: $(grep -E '^(DRAG 1 |WSCREEN 1 |qmp_desktop)' <<< "$R9B_AOUT" | tr '\n' ' ') (see ${R9B_A##*/})"
fi
if grep -qxF "DRAG 2 asked (200, 150) got (266, 150) 352x377 bar 696 left -304" <<< "$R9B_AOUT" &&
   r9b_order "$R9B_A" "desktop: unmaximise About to (193, 127) 352x377" "desktop: drag About to (266, 150) 352x377" &&
   r9b_ws 2 "$R9B_AOUT"; then
    pass "[1.5] window snapping: dragging the maximised About away (more than 4 dp) restores it at its size under the pointer, (193, 127), and the drag goes on to (266, 150) (logged as predicted); the screen equals the reference pixel for pixel"
else
    fail "[1.5] window snapping: dragging away: $(grep -E '^(DRAG 2 |WSCREEN 2 |qmp_desktop)' <<< "$R9B_AOUT" | tr '\n' ' ')"
fi
if grep -qxF "DRAG 3 asked (-100, 150) got (0, 0) 512x696 bar 696 left -464" <<< "$R9B_AOUT" &&
   grep -qxF "desktop: snap About to the left half (0, 0) 512x696" "$R9B_A" && r9b_ws 3 "$R9B_AOUT"; then
    pass "[1.5] window snapping: About dragged to the screen's left edge fills the left half (0, 0) 512x696 (logged as predicted); the screen equals the reference pixel for pixel"
else
    fail "[1.5] window snapping: the left half: $(grep -E '^(DRAG 3 |WSCREEN 3 |qmp_desktop)' <<< "$R9B_AOUT" | tr '\n' ' ')"
fi
if r9b_order "$R9B_A" "desktop: snap About to the left half (0, 0) 512x696" "desktop: shortcut Super+Right" \
       "desktop: unsnap About to (266, 150) 352x377" "desktop: shortcut Super+Right" \
       "desktop: snap About to the right half (512, 0) 512x696" "desktop: shortcut Super+Left" \
       "desktop: unsnap About to (266, 150) 352x377" && r9b_ws 4 "$R9B_AOUT"; then
    pass "[1.5] window shortcuts: Super+Right on the left half restores About (266, 150), Super+Right again fills the right half (512, 0) 512x696 (the screen pixel for pixel), Super+Left restores it (logged in order)"
else
    fail "[1.5] window shortcuts: Super+Left and Super+Right: $(grep -E '^(WSCREEN 4 |qmp_desktop)' <<< "$R9B_AOUT" | tr '\n' ' ')"
fi
if r9b_order "$R9B_A" "desktop: shortcut Super+Left" "desktop: shortcut Super+Up" "desktop: maximise About to (0, 0) 1024x696" \
       "desktop: shortcut Super+Down" "desktop: unmaximise About to (266, 150) 352x377" "desktop: shortcut Super+Down" \
       "desktop: minimise About" && r9b_ws 5 "$R9B_AOUT"; then
    pass "[1.5] window shortcuts: Super+Up maximises About, Super+Down restores it to (266, 150), Super+Down again minimises it (logged in order; the screen without it pixel for pixel)"
else
    fail "[1.5] window shortcuts: Super+Up and Super+Down: $(grep -E '^(WSCREEN 5 |qmp_desktop)' <<< "$R9B_AOUT" | tr '\n' ' ')"
fi
if r9b_order "$R9B_A" "desktop: minimise About" "desktop: shortcut Super+Pause" "desktop: restore About" &&
   r9b_ws 6 "$R9B_AOUT"; then
    pass "[1.5] window shortcuts: Super+Pause (E1 1D 45 E1 9D C5 with the Super key held) restores the minimised About and focuses it (logged in order); the screen equals the reference pixel for pixel"
else
    fail "[1.5] window shortcuts: Super+Pause: $(grep -E '^(WSCREEN 6 |qmp_desktop)' <<< "$R9B_AOUT" | tr '\n' ' ')"
fi
if r9b_order "$R9B_A" "desktop: open Console at (191, 131) 642x433" "desktop: drag Console to (191, 0) 642x433" \
       "desktop: drag Console to (-100, 0) 642x433" "desktop: shortcut Super+Up: nothing to do" \
       "desktop: shortcut Super+Down" "desktop: minimise Console" &&
   ! grep -qE "^desktop: (maximise|snap) Console " "$R9B_A" && r9b_ws 7 "$R9B_AOUT"; then
    pass "[1.5] window snapping: the Console window dragged to the top and to the left edge only moves (no maximise or snap line: it cannot maximise and is not resizable); Super+Up does nothing on it, Super+Down minimises it (logged in order); the screen equals the reference pixel for pixel"
else
    fail "[1.5] window snapping: the Console window: $(grep -E '^(DRAG [45] |WSCREEN 7 |qmp_desktop)' <<< "$R9B_AOUT" | tr '\n' ' ')"
fi
if grep -qE "^EVENTS predicted=([0-9]+) logged=\1 same=yes$" <<< "$R9B_AOUT" &&
   grep -qE "^MENUS predicted=([0-9]+) logged=\1 same=yes$" <<< "$R9B_AOUT" &&
   grep -qE "^PACKETS sent=([0-9]+) exact=\1$" <<< "$R9B_AOUT" &&
   ! grep -qE "PANIC|FAILED|events dropped|bytes dropped|events not logged|MISMATCH|key event was lost" "$R9B_A"; then
    pass "[1.5] window snapping and shortcuts (boot A): every window line (snap, unsnap, maximise, unmaximise, drag, shortcut, minimise, restore, open, focus, the buttons' states) and every menu line as the model predicts, in order; every packet exact; no panic, FAILED line, drop or lost key"
else
    fail "[1.5] window snapping and shortcuts (boot A): the lines: $(grep -E '^(EVENTS|MENUS|PACKETS|qmp_desktop)' <<< "$R9B_AOUT" | tr '\n' ' ')"
fi
if r9b_ws 1 "$R9B_BOUT" && r9b_ws 2 "$R9B_BOUT" && r9b_ws 3 "$R9B_BOUT" &&
   [ "$(grep -cE "^desktop: menu M panel opened by the Super key at \([0-9]+, [0-9]+\) [0-9]+x[0-9]+, 3 tiles, Files selected$" "$R9B_B")" -eq 1 ] &&
   grep -qxF "desktop: menu M panel closed (Esc)" "$R9B_B"; then
    pass "[1.5] the Super key: held, no menu (the screen pixel for pixel); released alone, the M menu opens with its first row selected (1.5 stage 15e, CHANGED: the M panel with its first tile, Files, focused; pixel for pixel); held while the mouse clicks, no menu when it is released (one menu line in the boot; the screen pixel for pixel)"
else
    fail "[1.5] the Super key: the menu on its release: $(grep -E '^(WSCREEN [123] |qmp_desktop)' <<< "$R9B_BOUT" | tr '\n' ' ') (see ${R9B_B##*/})"
fi
if r9b_order "$R9B_B" "desktop: open Console at (191, 131) 642x433" "desktop: shortcut Super+D: 2 windows minimised" \
       "desktop: minimise About" "desktop: minimise Console" "desktop: shortcut Super+D: 2 windows restored" \
       "desktop: restore About" "desktop: restore Console" "desktop: focus Console" &&
   r9b_ws 4 "$R9B_BOUT" && r9b_ws 5 "$R9B_BOUT"; then
    pass "[1.5] window shortcuts: Super+D minimises About and the Console window (the empty desktop pixel for pixel) and Super+D again restores both in their order, the Console window focused as before (pixel for pixel; logged in order)"
else
    fail "[1.5] window shortcuts: Super+D: $(grep -E '^(WSCREEN [45] |qmp_desktop)' <<< "$R9B_BOUT" | tr '\n' ' ')"
fi
if r9b_order "$R9B_B" "desktop: shortcut Super+D: 2 windows restored" "desktop: shortcut Super+D: 2 windows minimised" \
       "desktop: shortcut Super+Pause" "desktop: restore About" "desktop: shortcut Super+D: 1 window minimised" \
       "desktop: shortcut Super+D: 1 window restored" "desktop: restore About"; then
    pass "[1.5] window shortcuts: a window restored between two Super+D presses (Super+Pause) starts a fresh set: the next Super+D minimises About alone and the one after restores About alone (logged in order)"
else
    fail "[1.5] window shortcuts: Super+D's fresh set: $(grep -E '^desktop: shortcut ' "$R9B_B" | tr '\n' ' ')"
fi
if r9b_order "$R9B_B" "desktop: shortcut Super+M: 2 windows minimised" "desktop: shortcut Super+Shift+M: 2 windows restored" \
       "desktop: restore About" "desktop: restore Console" && r9b_ws 6 "$R9B_BOUT" && r9b_ws 7 "$R9B_BOUT"; then
    pass "[1.5] window shortcuts: Super+M minimises both windows (pixel for pixel) and Super+Shift+M restores both (pixel for pixel; logged in order)"
else
    fail "[1.5] window shortcuts: Super+M and Super+Shift+M: $(grep -E '^(WSCREEN [67] |qmp_desktop)' <<< "$R9B_BOUT" | tr '\n' ' ')"
fi
if r9b_order "$R9B_B" "desktop: shortcut Alt+F4" "desktop: close About (Alt+F4)" "desktop: shortcut Alt+F4" \
       "desktop: close Console (Alt+F4)" "desktop: focus none" "desktop: shortcut Super+Pause" \
       "desktop: switch: About marked (Alt+Tab)" "desktop: switch: cancelled (Esc)" &&
   [ "$(grep -c "^desktop: shortcut Alt+F4$" "$R9B_B")" -eq 2 ] && [ "$(grep -c "(Alt+F4)$" "$R9B_B")" -eq 2 ] &&
   [ "$(grep -cxF "Desktop: Ctrl+Alt+T opened the Console window" "$R9B_B")" -eq 1 ] &&
   r9b_ws 8 "$R9B_BOUT"; then
    pass "[1.5] window shortcuts: with Alt held, F4 closes About, F4 hides the Console window, and F4 with no window focused does nothing (two Alt+F4 lines; no window opened; the empty desktop pixel for pixel); F4 while Alt+Tab is switching is ignored and Esc cancels"
else
    fail "[1.5] window shortcuts: Alt+F4: $(grep -E '(Alt\+F4|^desktop: switch)' "$R9B_B" | tr '\n' ' ') $(grep -E '^(WSCREEN 8 |qmp_desktop)' <<< "$R9B_BOUT" | tr '\n' ' ')"
fi
if grep -qE "^EVENTS predicted=([0-9]+) logged=\1 same=yes$" <<< "$R9B_BOUT" &&
   grep -qE "^MENUS predicted=([0-9]+) logged=\1 same=yes$" <<< "$R9B_BOUT" &&
   grep -qE "^PACKETS sent=([0-9]+) exact=\1$" <<< "$R9B_BOUT" &&
   ! grep -qE "PANIC|FAILED|events dropped|bytes dropped|events not logged|MISMATCH|key event was lost" "$R9B_B"; then
    pass "[1.5] window shortcuts (boot B): every window line (shortcut, minimise, restore, raise, focus, close, open, switch, the buttons' states) and every menu line as the model predicts, in order; every packet exact; no panic, FAILED line, drop or lost key"
else
    fail "[1.5] window shortcuts (boot B): the lines: $(grep -E '^(EVENTS|MENUS|PACKETS|qmp_desktop)' <<< "$R9B_BOUT" | tr '\n' ' ')"
fi
echo "      [1.5] window snapping and shortcuts (part 5): $(( $(date +%s) - R9B_T0 )) s (report only)"

section "[1.5] The Files window: Super+E, the Live home folders, folders, New Folder, New File, rename, the Text Viewer, the info panel, hidden files, Back, Forward, Up, the path bar, the history of 64, the limits, the memory given back, links in Disk mode (test=desktop, 1024x768x32; stage 12)"
# docs/plans/1.5.md, C5, C6b, C6c (rule SL) and the S12 row with the owner's
# approvals (Q1-Q10, the mockup decisions, the Esc rule); files_app.h,
# ui_files.h, ui_viewer.h. Four boots of test ISOs, each with desktoplog and
# mouselog; tests/qmp_desktop.py follows every packet and key with
# tests/desktop_ref.py's model (the windows) and draws the Files window and
# the Text Viewer from the kernel's "files:" and "viewer:" lines (the
# folder's items, its path, the status line, the rename field and the
# view's state), comparing the screens pixel for pixel. Boot A (livehome):
# the Console window makes the test files in /home/user/Documents (the
# folder old, notes.txt, data.bin, .hidden, and big.txt from four dmesg
# outputs, over 64 KiB), then is minimised; Super+E opens Files at Home;
# Down and Enter open Documents; New Folder and the name Work; the refused
# names (a '/', '..', a name in use) and Esc; New File twice and a rename;
# notes.txt in the Text Viewer, then big.txt (only its first 64 KiB, Page
# Down) and Esc; data.bin in the info panel and Esc (the panel only); Show
# hidden files on and off; Back, Forward and Up; Alt+Left, Alt+Right,
# Backspace and Alt+Up; a path-bar jump; a folder removed from the history
# (rmdir from the Console window, then Forward); 65 moves, then 70 times
# Alt+Left (63 go back: the history keeps 64); the window at its least
# width (the path bar clipped); the close (its memory given back) and
# Super+E again. Boot B (livehome filesfill): /home/user/Many's 1,005
# files read in holds of 16 (1,000 shown, the limit's row). Boot C
# (livehome filesnomem): only the message and the close button. Boot D: a
# marked disk mounted read-only (an unknown RO_COMPAT flag) with a fast and
# a slow link under /user: the read-only bar, the greyed actions, the links
# as items (the badge, the type Link), a link opened in the info panel and
# never followed; the disk image unchanged. Every value below was worked
# out from the rules.
F12_T0=$(date +%s)
F12_A=$OUT/serial-files-live.log
F12_B=$OUT/serial-files-fill.log
F12_C=$OUT/serial-files-nomem.log
F12_D=$OUT/serial-files-disk.log
F12_W=$OUT/files12
rm -rf "${F12_W:?}" && mkdir -p "$F12_W/tree/user/Docs"
printf 'Madire Text Viewer\n' > "$F12_W/notes.txt"
F12_DOC=/home/user/Documents
F12_TYPE="type:mkdir $F12_DOC/old{ret}{wait:1}echo Madire Text Viewer > $F12_DOC/notes.txt{ret}{wait:2}"
F12_TYPE="${F12_TYPE}echo x > $F12_DOC/data.bin{ret}{wait:2}touch $F12_DOC/.hidden{ret}{wait:1}"
for _ in 1 2 3 4; do F12_TYPE="${F12_TYPE}dmesg 9999 >> $F12_DOC/big.txt{ret}{wait:4}"; done
F12_BS4="{backspace}{backspace}{backspace}{backspace}"
F12_HIST=""
for k in $(seq 1 65); do F12_HIST="$F12_HIST to:fplace@$((k % 2 == 1 ? 1 : 2)) click"; done
F12_BACK=""
for _ in $(seq 1 70); do F12_BACK="$F12_BACK kseq:alt:down,left,alt:up"; done
desktop_iso "fileslive" "test=desktop livehome desktoplog mouselog" ""
DT_OUT=""
if [ -n "$DT_ISO" ]; then
    # 1.6a R3-2 (the owner's decision, 25 Dec 2026): QEMU's limit 300 s for
    # this boot alone (DT_LIMIT; 240 elsewhere): the "..." menu's four
    # openings and the translucent windows took it to 242 s in WSL (233 s
    # after R3-2's faster translucency pass; 6.6 s left under 240).
    # shellcheck disable=SC2086
    DT_LIMIT=300 DT_UNTIL="" desktop_boot "$F12_A" "$DT_ISO" 1024x768 ready rel:-1000,-1000 "type:{ctrl+alt+t}" "$F12_TYPE" \
        to:min@Console click \
        "kseq:meta_l:down,e,meta_l:up" "wait:Files: read /home/user: 6 entries in 1 holds of at most 16, 6 shown" \
        to:desktop fsync wshot \
        "kseq:down,ret" "wait:Files: read $F12_DOC: 5 entries in 1 holds of at most 16, 4 shown" fsync wshot \
        "to:fbtn@New Folder" click "wait:Files: folder 'New Folder' made in $F12_DOC" fsync \
        "type:${F12_BS4}${F12_BS4}{backspace}{backspace}Work{ret}" \
        "wait:Files: 'New Folder' renamed to 'Work' in $F12_DOC" to:desktop fsync wshot \
        "kseq:f2" "type:${F12_BS4}a/b{ret}" "wait:files: status 1 A name can't contain '/'." \
        "type:{backspace}{backspace}{backspace}..{ret}" "wait:files: status 1 This name is reserved." \
        "type:{backspace}{backspace}notes.txt{ret}" "wait:files: status 1 That name is already used here." \
        fsync wshot "kseq:esc" fsync \
        to:fbtn@More click fmenu:mouse "to:row@New File" click \
        "wait:Files: file 'New File.txt' made in $F12_DOC" fsync "kseq:esc" fsync \
        to:fbtn@More click fmenu:mouse "to:row@New File" click \
        "wait:Files: file 'New File 2.txt' made in $F12_DOC" fsync \
        "type:${F12_BS4}${F12_BS4}${F12_BS4}{backspace}{backspace}plan.md{ret}" \
        "wait:Files: 'New File 2.txt' renamed to 'plan.md' in $F12_DOC" fsync \
        to:fitem@5 dclick vopen:notes.txt \
        "wait:Text Viewer: read $F12_DOC/notes.txt: 19 bytes in 2 holds of at most 4096" to:desktop fsync wshot \
        "kseq:esc" fsync \
        to:fitem@2 dclick vopen:big.txt \
        "wait:Text Viewer: read $F12_DOC/big.txt: 65536 bytes in 16 holds of at most 4096 (only the first 64 KiB)" \
        fsync "kseq:pgdn" fsync "kseq:esc" fsync \
        to:fitem@3 dclick fsync to:desktop fsync wshot "kseq:esc" fsync \
        to:fbtn@More click fmenu:mouse "to:row@Show hidden files" click \
        "wait:Files: read $F12_DOC: 8 entries in 1 holds of at most 16, 8 shown" \
        to:desktop fsync wshot \
        to:fbtn@More click fmenu:mouse "to:row@Show hidden files" click \
        "wait:Files: read $F12_DOC: 8 entries in 1 holds of at most 16, 7 shown" \
        fsync to:fbtn@Back click fsync to:desktop fsync wshot \
        to:fbtn@Forward click fsync to:fbtn@Up click fsync \
        "kseq:alt:down,left,alt:up" fsync "kseq:alt:down,right,alt:up" fsync "kseq:backspace" fsync \
        "kseq:alt:down,up,alt:up" fsync \
        to:fplace@2 click fsync to:fpath@0 click fsync \
        to:fplace@2 click fsync to:fitem@0 dclick fsync to:fbtn@Back click fsync \
        to:task@Console click "type:rmdir $F12_DOC/old{ret}{wait:1}" to:min@Console click fsync \
        to:fbtn@Forward click fsync \
        $F12_HIST fsync $F12_BACK fsync \
        to:fplace@2 click fsync to:fitem@0 dclick fsync \
        to:edge-right@Files resize:-400,0 fsync to:desktop fsync wshot \
        to:close@Files click fsync "kseq:meta_l:down,e,meta_l:up" fsync \
        --viewerfile "$F12_W/notes.txt"
else : > "$F12_A"; fi
F12_AOUT=$DT_OUT
grep -E "^(Files|Text Viewer|home): |^desktop: (shortcut Super\+E|open (Files|Text Viewer)|close (Files|Text Viewer))" "$F12_A" |
    head -n 80 | sed 's/^/      /'
grep -E "^(WSCREEN|EVENTS|MENUS|PACKETS|RESIZE|qmp_desktop)" <<< "$F12_AOUT" | sed 's/^/      boot A: /'
# f12_ws <n> <qmp_desktop output>: screen n equals the reference.
f12_ws() { grep -qE "^WSCREEN $1 size=1024x768 differ=0 " <<< "$2"; }
# f12_order <log> <line>...: the lines, each exactly, in this order.
f12_order() {
    local log=$1
    shift
    awk -v want="$(printf '%s\n' "$@")" 'BEGIN { n = split(want, w, "\n"); if (w[n] == "") n--; k = 1 }
         k <= n && $0 == w[k] { k++ } END { exit !(k > n) }' "$log"
}
# f12_fsync <n>: the serial line count FSYNC n reported.
f12_fsync() { sed -nE "s/^FSYNC $1 line ([0-9]+)$/\1/p" <<< "$F12_AOUT"; }
# 1.5 stage 15b (D1, CHANGED): Files' memory and the desktop icons' are
# mapped and zeroed once when the desktop starts (was: at each open); an
# open zeroes only the window's part.
F12_START=$(grep -E "^Files: memory for Files and the desktop's icons mapped when the desktop starts: [0-9]+ pages of free RAM at 0xfffffd00c0000000 and [0-9]+ at 0xfffffd00c0140000, zeroed once; 2 page tables added \(free pages [0-9]+ -> [0-9]+\)$" "$F12_A")
read -r F12_P F12_DP <<< "$(sed -nE 's/^Files: memory for Files and the desktop.s icons mapped when the desktop starts: ([0-9]+) pages of free RAM at 0x[0-9a-f]+ and ([0-9]+) at .*/\1 \2/p' <<< "$F12_START")"
F12_OPEN=$(grep -m1 -E "^Files: opened at /home/user: its window's part of the memory at 0xfffffd00c0000000 zeroed \([0-9]+ bytes; mapped since the desktop started\)$" "$F12_A")
# 1.6a R4-2c (CHANGED): Files opens centred in the 696 px area above the
# floating taskbar, at (152, 72) (was 88 in 728 px); the screen the model's.
if [ "$(grep -c "^Files: memory for Files and the desktop's icons mapped when the desktop starts: " "$F12_A")" -eq 1 ] &&
   [ -n "$F12_START" ] && [ "${F12_P:-0}" -ge 240 ] && [ "${F12_P:-999}" -le 256 ] && [ "${F12_DP:-0}" -ge 1 ] &&
   [ "${F12_DP:-99}" -le 32 ] && [ -n "$F12_OPEN" ] &&
   f12_order "$F12_A" "Files: memory for Files and the desktop's icons mapped when the desktop starts: $F12_P pages of free RAM at 0xfffffd00c0000000 and $F12_DP at 0xfffffd00c0140000, zeroed once; ${F12_START##*zeroed once; }" \
       "desktop: shortcut Super+E" "desktop: open Files at (152, 72) 720x552" \
       "Files: read /home/user: 6 entries in 1 holds of at most 16, 6 shown" && f12_ws 1 "$F12_AOUT"; then
    pass "[1.5] Files: Super+E opens the Files window (152, 72) 720x552 at Home: its memory mapped once when the desktop started, at VM_FILES_BASE ($F12_P pages, at most 256) and the desktop icons' at VM_DESKF_BASE ($F12_DP pages, at most 32), zeroed once, 2 page tables added; the open zeroes the window's part; the six home folders read in one hold, the Live bar; the screen equals the reference pixel for pixel"
else
    fail "[1.5] Files: Super+E: ${F12_START:-no start line} ${F12_OPEN:-no opened line} $(grep -E '^(WSCREEN 1 |qmp_desktop)' <<< "$F12_AOUT" | tr '\n' ' ')"
fi
if grep -qxF "home: Live mode: /home/user and its 6 folders made in memory (Desktop, Documents, Downloads, Pictures, Music, Videos)" "$F12_A" &&
   grep -qxF "Filesystem: / holds home, tmp; 3 nodes, 0 data pages" "$F12_A" &&
   [ "$(grep -c '^home: Live mode: ' "$F12_A")" -eq 1 ]; then
    pass "[1.5] Files: Live mode's home folders made once when the desktop starts (livehome): /home/user with Desktop, Documents, Downloads, Pictures, Music and Videos; the boot's filesystem line unchanged (3 nodes, 0 data pages)"
else
    fail "[1.5] Files: the Live home folders: $(grep -E '^(home|Filesystem): ' "$F12_A" | tr '\n' ' ')"
fi
if f12_order "$F12_A" "Files: read /home/user: 6 entries in 1 holds of at most 16, 6 shown" \
       "Files: read $F12_DOC: 5 entries in 1 holds of at most 16, 4 shown" && f12_ws 2 "$F12_AOUT"; then
    pass "[1.5] Files: Down and Enter open Documents (four items shown, .hidden not; the path Home > Documents, Back enabled); the screen equals the reference pixel for pixel"
else
    fail "[1.5] Files: opening a folder: $(grep -E '^(WSCREEN 2 |qmp_desktop)' <<< "$F12_AOUT" | tr '\n' ' ')"
fi
if f12_order "$F12_A" "Files: folder 'New Folder' made in $F12_DOC" \
       "Files: read $F12_DOC: 6 entries in 1 holds of at most 16, 5 shown" \
       "Files: 'New Folder' renamed to 'Work' in $F12_DOC" && f12_ws 3 "$F12_AOUT"; then
    pass "[1.5] Files: New Folder makes 'New Folder' and opens its rename field; typing Work and Enter renames it (selected after the reading); the screen equals the reference pixel for pixel"
else
    fail "[1.5] Files: New Folder and rename: $(grep -E "^Files: (folder|'New Folder')" "$F12_A" | tr '\n' ' ') $(grep -E '^(WSCREEN 3 |qmp_desktop)' <<< "$F12_AOUT" | tr '\n' ' ')"
fi
if f12_order "$F12_A" "files: status 1 A name can't contain '/'." "files: status 1 This name is reserved." \
       "files: status 1 That name is already used here." && f12_ws 4 "$F12_AOUT" &&
   ! grep -qE "^Files: 'Work' renamed" "$F12_A" &&
   [ "$(grep -c '^desktop: close Files' "$F12_A")" -eq 1 ]; then
    pass "[1.5] Files: the rename field refuses a '/', '..' and a name in use with their messages (in danger in the status line; the screen pixel for pixel) and Esc cancels the rename without closing the window (Work unchanged; Files closed only once, at the end)"
else
    fail "[1.5] Files: the refused names: $(grep -E '^files: status 1 ' "$F12_A" | tr '\n' ' ') $(grep -E '^(WSCREEN 4 |qmp_desktop)' <<< "$F12_AOUT" | tr '\n' ' ')"
fi
if f12_order "$F12_A" "Files: file 'New File.txt' made in $F12_DOC" "Files: file 'New File 2.txt' made in $F12_DOC" \
       "Files: 'New File 2.txt' renamed to 'plan.md' in $F12_DOC" &&
   ! grep -qE "^Files: 'New File\.txt' renamed" "$F12_A"; then
    pass "[1.5] Files: New File makes 'New File.txt', Esc keeps that name; New File again makes 'New File 2.txt', renamed plan.md"
else
    fail "[1.5] Files: New File: $(grep -E "^Files: (file|'New File)" "$F12_A" | tr '\n' ' ')"
fi
F12_VC=$(grep -cE '^Text Viewer: closed: [0-9]+ pages unmapped \(TLB invalidated\) and returned; free pages [0-9]+ -> [0-9]+$' "$F12_A")
# 1.6a R4-2c (CHANGED): the Text Viewer opens centred in the 696 px area,
# at (192, 108) (was 124 in 728 px).
if f12_order "$F12_A" "desktop: open Text Viewer at (192, 108) 640x480" \
       "Text Viewer: read $F12_DOC/notes.txt: 19 bytes in 2 holds of at most 4096" \
       "desktop: close Text Viewer (Esc)" \
       "Text Viewer: read $F12_DOC/big.txt: 65536 bytes in 16 holds of at most 4096 (only the first 64 KiB)" &&
   grep -qE '^Text Viewer: opened at /home/user/Documents/notes\.txt: [0-9]+ pages of free RAM at 0xfffffd00c0100000, zeroed; 0 page tables added ' "$F12_A" &&
   grep -qE '^viewer: state top=[1-9][0-9]* cut=1 ' "$F12_A" && [ "$F12_VC" -eq 2 ] && f12_ws 5 "$F12_AOUT"; then
    pass "[1.5] Files: a text file opens in the Text Viewer (its pages at VM_VIEWER_BASE, zeroed; the screen pixel for pixel); a file over 64 KiB shows only its first 64 KiB (the bar; Page Down scrolls); Esc closes it and each close gives its pages back"
else
    fail "[1.5] Files: the Text Viewer: $(grep -E '^(Text Viewer|desktop: (open|close) Text)' "$F12_A" | tr '\n' ' ') $(grep -E '^(WSCREEN 5 |qmp_desktop)' <<< "$F12_AOUT" | tr '\n' ' ')"
fi
if grep -qE '^files: panel F 2 [0-9]+ data\.bin$' "$F12_A" && f12_ws 6 "$F12_AOUT" &&
   awk '/^files: panel F 2 [0-9]+ data\.bin$/ { p = 1 } p && /^files: state mode=list / { ok = 1; exit } END { exit !ok }' "$F12_A"; then
    pass "[1.5] Files: a file that is not a text file opens in the info panel (Name, Size, Type, Modified, 'No app can open this file yet.', Close; the screen pixel for pixel); Esc closes only the panel (the list back, the window open)"
else
    fail "[1.5] Files: the info panel: $(grep -E '^files: panel ' "$F12_A" | tr '\n' ' ') $(grep -E '^(WSCREEN 6 |qmp_desktop)' <<< "$F12_AOUT" | tr '\n' ' ')"
fi
# f12_hidden <read line> <count> <shown: 1 or 0>: after that read line, the
# items logged include .hidden (1) or not (0) up to the status line, which
# counts <count> items (the owner's review, S12: dot entries never counted
# while the checkbox is off). 1.6a R3 (CHANGED: the status reads "<n> items
# <middle dot> <free> free on <mount>", "<n> items, " before): its start.
f12_hidden() {
    awk -v d="$1" -v c="files: status 0 $2 items " -v want="$3" '
        $0 == d { on = 1; seen = 0; next }
        on && /^files: item / && / \.hidden$/ { seen = 1 }
        on && index($0, c) == 1 { ok = (seen == want); exit }
        END { exit !ok }' "$F12_A"
}
if f12_order "$F12_A" "Files: read $F12_DOC: 5 entries in 1 holds of at most 16, 4 shown" \
       "Files: read $F12_DOC: 8 entries in 1 holds of at most 16, 8 shown" \
       "Files: read $F12_DOC: 8 entries in 1 holds of at most 16, 7 shown" &&
   f12_hidden "Files: read $F12_DOC: 5 entries in 1 holds of at most 16, 4 shown" 4 0 &&
   f12_hidden "Files: read $F12_DOC: 8 entries in 1 holds of at most 16, 8 shown" 8 1 &&
   f12_hidden "Files: read $F12_DOC: 8 entries in 1 holds of at most 16, 7 shown" 7 0 && f12_ws 7 "$F12_AOUT"; then
    pass "[1.5] Files: Show hidden files unticked: .hidden neither shown nor counted (4 items); ticked: the folder read again, .hidden shown and counted (8 items; the checkbox on, the screen pixel for pixel); unticked again: hidden and not counted (7 items)"
else
    fail "[1.5] Files: hidden files: $(grep -E "^Files: read $F12_DOC: 8 " "$F12_A" | tr '\n' ' ') $(grep -E '^(WSCREEN 7 |qmp_desktop)' <<< "$F12_AOUT" | tr '\n' ' ')"
fi
if f12_order "$F12_A" "Files: read $F12_DOC: 8 entries in 1 holds of at most 16, 7 shown" \
       "Files: read /home/user: 6 entries in 1 holds of at most 16, 6 shown" \
       "Files: read $F12_DOC: 8 entries in 1 holds of at most 16, 7 shown" \
       "Files: read /home/user: 6 entries in 1 holds of at most 16, 6 shown" && f12_ws 8 "$F12_AOUT"; then
    pass "[1.5] Files: the Back, Forward and Up buttons move through the history (Home, Documents, Home); after Back the screen (Forward enabled) equals the reference pixel for pixel"
else
    fail "[1.5] Files: Back, Forward, Up: $(grep -E '^Files: read ' "$F12_A" | tail -n 12 | tr '\n' ' ') $(grep -E '^(WSCREEN 8 |qmp_desktop)' <<< "$F12_AOUT" | tr '\n' ' ')"
fi
if f12_order "$F12_A" "Files: read /home/user: 6 entries in 1 holds of at most 16, 6 shown" \
       "Files: read $F12_DOC: 8 entries in 1 holds of at most 16, 7 shown" \
       "Files: read /home/user: 6 entries in 1 holds of at most 16, 6 shown" \
       "Files: read /home: 1 entries in 1 holds of at most 16, 1 shown" \
       "Files: read /: 2 entries in 1 holds of at most 16, 2 shown"; then
    pass "[1.5] Files: Alt+Left, Alt+Right, Backspace and Alt+Up move as Back, Forward, Up and Up (Documents, Home, /home, /)"
else
    fail "[1.5] Files: the navigation keys: $(grep -E '^Files: read ' "$F12_A" | tail -n 16 | tr '\n' ' ')"
fi
if f12_order "$F12_A" "Files: read /: 2 entries in 1 holds of at most 16, 2 shown" \
       "Files: read $F12_DOC: 8 entries in 1 holds of at most 16, 7 shown" \
       "Files: read /home/user: 6 entries in 1 holds of at most 16, 6 shown"; then
    pass "[1.5] Files: a click on the path bar's first part (Home, in Documents) jumps to /home/user"
else
    fail "[1.5] Files: the path-bar jump: $(grep -E '^Files: read ' "$F12_A" | tail -n 16 | tr '\n' ' ')"
fi
if f12_order "$F12_A" "Files: read $F12_DOC/old: 0 entries in 1 holds of at most 16, 0 shown" \
       "Files: 1 folder no longer there: removed from the history" "files: status 1 That folder no longer exists."; then
    pass "[1.5] Files: a folder removed meanwhile (rmdir in the Console window) is skipped and removed from the history by Forward, with 'That folder no longer exists.'"
else
    fail "[1.5] Files: the removed folder: $(grep -E '^Files: [0-9]+ folder|no longer exists' "$F12_A" | tr '\n' ' ')"
fi
F12_H0=$(f12_fsync "$(sed -nE 's/^FSYNC ([0-9]+) .*/\1/p' <<< "$F12_AOUT" | awk 'END { print NR - 7 }')")
F12_H1=$(f12_fsync "$(sed -nE 's/^FSYNC ([0-9]+) .*/\1/p' <<< "$F12_AOUT" | awk 'END { print NR - 6 }')")
F12_HN=$(awk -v a="${F12_H0:-0}" -v b="${F12_H1:-0}" 'NR > a && NR <= b && /^Files: read \/home\/user\/(Desktop|Documents): /' "$F12_A" | wc -l)
if [ -n "$F12_H0" ] && [ -n "$F12_H1" ] && [ "$F12_HN" -eq 63 ]; then
    pass "[1.5] Files: after 65 moves, 70 times Alt+Left goes back 63 times: the history keeps 64 entries, the oldest dropped first"
else
    fail "[1.5] Files: the history's limit: $F12_HN moves back (expected 63; lines ${F12_H0:-?} to ${F12_H1:-?})"
fi
if grep -qE '^RESIZE [0-9]+ Files edges 2 ' <<< "$F12_AOUT" && f12_ws 9 "$F12_AOUT"; then
    pass "[1.5] Files: at its least width (480 dp) the path bar of /home/user/Documents/Work is clipped at its start ('...' and the last part); the screen equals the reference pixel for pixel"
else
    fail "[1.5] Files: the clipped path bar: $(grep -E '^(RESIZE|WSCREEN 9 |qmp_desktop)' <<< "$F12_AOUT" | tr '\n' ' ')"
fi
# 1.5 stage 15b (D1, CHANGED): the close keeps the memory mapped (was:
# unmapped and returned); the second open zeroes the window's part again.
F12_CL=$(grep -m1 -E '^Files: closed: its memory stays mapped for the desktop and the clipboard \([0-9]+ pages at 0xfffffd00c0000000\)$' "$F12_A")
F12_CN=$(sed -nE 's/^Files: closed: .* \(([0-9]+) pages at .*/\1/p' <<< "$F12_CL")
if [ -n "$F12_CL" ] && [ "${F12_CN:-0}" = "${F12_P:-x}" ] &&
   [ "$(grep -cE "^Files: opened at /home/user: its window's part of the memory at 0xfffffd00c0000000 zeroed " "$F12_A")" -eq 2 ] &&
   [ "$(grep -c "^Files: memory for Files and the desktop's icons mapped when the desktop starts: " "$F12_A")" -eq 1 ] &&
   ! grep -qE '^Files: closed: [0-9]+ pages unmapped' "$F12_A"; then
    pass "[1.5] Files: the close keeps Files' memory mapped for the desktop and the clipboard ($F12_CN pages, nothing unmapped); Super+E opens Files again, its window's part zeroed again, nothing mapped again"
else
    fail "[1.5] Files: the close: ${F12_CL:-no closed line} (mapped with ${F12_P:-?} pages)"
fi
if grep -qE "^EVENTS predicted=([0-9]+) logged=\1 same=yes$" <<< "$F12_AOUT" &&
   grep -qE "^MENUS predicted=([0-9]+) logged=\1 same=yes$" <<< "$F12_AOUT" &&
   grep -qE "^PACKETS sent=([0-9]+) exact=\1$" <<< "$F12_AOUT" &&
   ! grep -qE "PANIC|FAILED|events dropped|bytes dropped|events not logged|MISMATCH|key event was lost|stopped \(error" "$F12_A"; then
    pass "[1.5] Files (boot A): every window line and every menu line as the model predicts, in order; every packet exact; no panic, FAILED line, drop, lost key or failed reading"
else
    fail "[1.5] Files (boot A): the lines: $(grep -E '^(EVENTS|MENUS|PACKETS|qmp_desktop)' <<< "$F12_AOUT" | tr '\n' ' ')"
fi
# Boot B: 1,005 files.
desktop_iso "filesfill" "test=desktop livehome filesfill desktoplog mouselog" ""
DT_OUT=""
if [ -n "$DT_ISO" ]; then
    DT_UNTIL="" desktop_boot "$F12_B" "$DT_ISO" 1024x768 ready rel:-1000,-1000 \
        "kseq:meta_l:down,e,meta_l:up" "wait:Files: read /home/user: 7 entries in 1 holds of at most 16, 7 shown" \
        "kseq:down,down,down,ret" "wait:Files: read /home/user/Many: 1001 entries in 63 holds of at most 16, 1000 shown" \
        fsync "kseq:end" to:desktop fsync wshot
else : > "$F12_B"; fi
F12_BOUT=$DT_OUT
grep -E "^(Files|Files fill test): " "$F12_B" | sed 's/^/      /'
grep -E "^(WSCREEN|qmp_desktop)" <<< "$F12_BOUT" | sed 's/^/      boot B: /'
if grep -qxF "Files fill test: /home/user/Many with 1005 empty files (test option filesfill)" "$F12_B" &&
   grep -qxF "Files: read /home/user/Many: 1001 entries in 63 holds of at most 16, 1000 shown" "$F12_B" &&
   grep -qE '^files: items 1000 1$' "$F12_B" && grep -qE '^WSCREEN 1 size=1024x768 differ=0 ' <<< "$F12_BOUT"; then
    pass "[1.5] Files: a folder of 1,005 files is read in holds of 16 entries, one per pass of the desktop's loop (63 holds), stopping at the limit: 1,000 shown and the row 'Showing the first 1000 items of this folder.' (End: the last item; the screen pixel for pixel)"
else
    fail "[1.5] Files: the 1,000 limit: $(grep -E '^(Files|Files fill test): ' "$F12_B" | tr '\n' ' ') $(grep -E '^(WSCREEN|qmp_desktop)' <<< "$F12_BOUT" | tr '\n' ' ')"
fi
# Boot C: no memory.
desktop_iso "filesnomem" "test=desktop livehome filesnomem desktoplog mouselog" ""
DT_OUT=""
if [ -n "$DT_ISO" ]; then
    DT_UNTIL="" desktop_boot "$F12_C" "$DT_ISO" 1024x768 ready rel:-1000,-1000 \
        "kseq:meta_l:down,e,meta_l:up" fsync \
        to:desktop fsync wshot to:close@Files click fsync --filesnomem
else : > "$F12_C"; fi
F12_COUT=$DT_OUT
grep -E "^Files: " "$F12_C" | sed 's/^/      /'
grep -E "^(WSCREEN|EVENTS|qmp_desktop)" <<< "$F12_COUT" | sed 's/^/      boot C: /'
# 1.5 stage 15b (D1, CHANGED): the memory is refused when the desktop starts;
# the desktop then shows only the Trash icon (the screen's reference).
if grep -qxF "Files: not enough memory for Files and the desktop's icons (test option filesnomem): only the Trash icon on the desktop, the Files window shows only its message" "$F12_C" &&
   grep -qxF "Files: not enough memory (test option filesnomem): only the message shown" "$F12_C" &&
   grep -qxF "Files: closed (no memory was mapped)" "$F12_C" && ! grep -qE '^Files: opened at ' "$F12_C" &&
   ! grep -qE "^Files: memory for Files and the desktop's icons mapped " "$F12_C" &&
   grep -qE '^WSCREEN 1 size=1024x768 differ=0 ' <<< "$F12_COUT" &&
   grep -qE "^EVENTS predicted=([0-9]+) logged=\1 same=yes$" <<< "$F12_COUT" && ! grep -qE "PANIC|FAILED" "$F12_C"; then
    pass "[1.5] Files: with no memory for Files (filesnomem: the last page refused when the desktop starts, every page given back) the desktop shows only the Trash icon and the window only 'Not enough memory to open Files.' and the close button (the screen pixel for pixel); the close maps nothing back; no panic"
else
    fail "[1.5] Files: no memory: $(grep -E '^Files: ' "$F12_C" | tr '\n' ' ') $(grep -E '^(WSCREEN|EVENTS|qmp_desktop)' <<< "$F12_COUT" | tr '\n' ' ')"
fi
# Boot D: Disk mode, read-only, links.
F12_SLOW=$(printf 'Docs/%070d' 0)
printf 'Madire Text Viewer\n' > "$F12_W/tree/user/notes.txt"
ln -s notes.txt "$F12_W/tree/user/link-fast"
ln -s "$F12_SLOW" "$F12_W/tree/user/link-slow"
F12_DOK=1
disk_mkfs "$F12_W/fs.img" 4096 1024 256 256 "$F12_W/tree" > "$F12_W/mkfs.txt" 2>&1 &&
    python3 -I -B "$(dirname "$0")/ext2_view.py" set "$F12_W/fs.img" "$F12_W/ro-fs.img" $((1024 + 100)) 4 0x8 or > /dev/null 2>&1 &&
    disk_image mbr "$F12_W/ro-fs.img" "$F12_W/disk.img" > /dev/null 2>&1 || F12_DOK=0
F12_SUM0=$(sha256sum "$F12_W/disk.img" 2>/dev/null | cut -c1-64)
desktop_iso "filesdisk" "test=desktop desktoplog mouselog" ""
DT_OUT=""
if [ -n "$DT_ISO" ] && [ "$F12_DOK" -eq 1 ]; then
    DT_DISK="$F12_W/disk.img" DT_UNTIL="" desktop_boot "$F12_D" "$DT_ISO" 1024x768 ready rel:-1000,-1000 \
        "kseq:meta_l:down,e,meta_l:up" "wait:Files: read /home/user: 4 entries in 1 holds of at most 16, 4 shown" \
        to:desktop fsync wshot to:fitem@1 dclick fsync to:desktop fsync wshot
else : > "$F12_D"; fi
F12_DOUT=$DT_OUT
F12_SUM1=$(sha256sum "$F12_W/disk.img" 2>/dev/null | cut -c1-64)
grep -E "^(Files|Text Viewer|mount|Storage): " "$F12_D" | sed 's/^/      /'
grep -E "^(WSCREEN|qmp_desktop)" <<< "$F12_DOUT" | sed 's/^/      boot D: /'
# 1.6a R3-2 (CHANGED): two more buttons, View and "..." (UF_VIEW,
# UF_MORE), so 24 flags, both enabled ("11" added at the end; was 22
# flags). The same fact: New Folder, New File and Rename greyed.
if [ "$F12_DOK" -eq 1 ] && grep -qE '^files: state mode=list view=list bar=ro place=0 en=000111000010000000000011 ' "$F12_D" &&
   grep -qE '^files: item 1 L 9 [0-9]+ link-fast$' "$F12_D" && grep -qE '^files: item 2 L 75 [0-9]+ link-slow$' "$F12_D" &&
   grep -qE '^WSCREEN 1 size=1024x768 differ=0 ' <<< "$F12_DOUT"; then
    pass "[1.5] Files in Disk mode, read-only: the bar '/home is read-only: changes can't be saved.', New Folder, New File and Rename greyed; a fast and a slow link shown as items with the link badge and the type Link (the screen pixel for pixel)"
else
    fail "[1.5] Files read-only with links: $(grep -E '^files: (state|item) ' "$F12_D" | head -n 6 | tr '\n' ' ') $(grep -E '^(WSCREEN 1 |qmp_desktop)' <<< "$F12_DOUT" | tr '\n' ' ')"
fi
if [ "$F12_DOK" -eq 1 ] && grep -qxF "Files: 'link-fast' is a link: shown in the info panel (never followed)" "$F12_D" &&
   grep -qE '^files: panel L 9 [0-9]+ link-fast$' "$F12_D" && ! grep -qE '^(Text Viewer|desktop: open Text Viewer)' "$F12_D" &&
   grep -qE '^WSCREEN 2 size=1024x768 differ=0 ' <<< "$F12_DOUT" && [ -n "$F12_SUM0" ] && [ "$F12_SUM0" = "$F12_SUM1" ] &&
   ! grep -qE "PANIC|FAILED" "$F12_D"; then
    pass "[1.5] Files: a link opens in the info panel with the type Link and is never followed (no Text Viewer; rule SL; the screen pixel for pixel); the disk image unchanged"
else
    fail "[1.5] Files: opening a link: $(grep -E "^(Files: 'link|files: panel|Text Viewer)" "$F12_D" | tr '\n' ' ') image ${F12_SUM0:0:12} -> ${F12_SUM1:0:12} $(grep -E '^(WSCREEN 2 |qmp_desktop)' <<< "$F12_DOUT" | tr '\n' ' ')"
fi
echo "      [1.5] the Files window (part 5): $(( $(date +%s) - F12_T0 )) s (report only)"

# ---- 1.5 stage 15a: moved unchanged from part 3 (A3) ----

section "[0.10] Process churn: 1000 processes (test=userchurn)"
thread_diag userchurn 180
grep -E "^User churn test: " "$LOG" | grep -vE ': (PASS|FAIL)$|started and ended\.\.\.$' | sed 's/^/      /'
expect "$LOG" "^User churn test: 500 hello processes one after another: 500 exited with status 0: OK$" \
                                                      "[0.10] userchurn: 500 hello processes in sequence, each status 0"
expect "$LOG" "^User churn test: 200 nullptr processes one after another: 200 ended by #PF: OK$" \
                                                      "[0.10] userchurn: 200 nullptr processes in sequence, each ended by #PF"
expect "$LOG" "^User churn test: 10 batches of 30 at once \(hello and nullptr alternating; at most 30 alive\): 300 of 300 results right: OK$" \
                                                      "[0.10] userchurn: 10 batches of 30 processes alive at once, every result right"
TD=$(grep -m1 -E '^User churn test: [0-9]+ address spaces torn down' "$LOG")
F0=$(sed -nE 's/.*free pages ([0-9]+) -> ([0-9]+),.*/\1/p' <<< "$TD")
F1=$(sed -nE 's/.*free pages ([0-9]+) -> ([0-9]+),.*/\2/p' <<< "$TD")
if grep -qE '^User churn test: 1000 address spaces torn down by their own threads: [0-9]+ user frames and 6000 lower-half tables freed, 0 wrong; .*processes left 0: OK$' <<< "$TD" &&
   [ -n "$F0" ] && [ "$F0" = "$F1" ]; then
    pass "[0.10] userchurn: 1000 address spaces torn down; free pages ($F0 -> $F1), tables, stack slots, threads and process table exactly restored"
else
    fail "[0.10] userchurn: teardown or free pages wrong (${TD:-no line})"
fi
expect "$LOG" "^User churn test: PASS$"               "[0.10] userchurn: PASS"
reject "$LOG" "PANIC"                                 "[0.10] userchurn: no panic"
expect "$LOG" "System ready\."                        "[0.10] userchurn: System ready afterwards"
