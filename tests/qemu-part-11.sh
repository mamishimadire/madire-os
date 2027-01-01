# Madire OS QEMU tests, part 11 (1.6a D2; docs/plans/1.6.md R-20 and the
# owner's GO on the D2 pre-code report, 31 Dec 2026: a thirteenth job, for
# part 2's headroom and D2's sessions). Sourced by tests/qemu-tests.sh (a
# full run, or --shard 11). Apart from this header, its first two sections
# were moved unchanged (A3): from part 2 the file descriptors' test=fdsys
# (1.0 stage 4), from part 5 the menus at 800x600x24 (1.3 stage 5). Each
# section boots or builds what it reads itself (no file or variable from
# another part). D2's own sections follow: the static scenes (8 checks) and
# sessions S1 to S6 (15 checks). 1.6a S4b (R-21): two sections moved
# unchanged from part 1, after the menus (0.4's timer rate, 1.2 stage 7's
# mouse give-up path), and S4b's own after D2's: the Light scenes (27
# checks) and sessions T1 to T6 (11 checks). 1.6a S4c-1: the desktop's
# selection band on the bare wallpaper (1 check), before S4b's sessions.

# ---- 1.0 stage 4: test=fdsys (moved unchanged from part 2 in 1.6a D2; the
# stage's deviations are at part 2's "Descriptors at boot") ----

section "[1.0] test=fdsys: read, write, close, dup, dup2 from fdops (-m 32M; files given at start)"
LOG=$OUT/serial-fdsys.log
boot_text "$LOG" 120 "System ready." "x{ret}version{ret}echo end-of-fd-test{ret}" 0.05 \
    $'\nend-of-fd-test\n' -m 32M -kernel "$KERNEL" -append "test=fdsys"
grep -E "^Descriptor test: " "$LOG" | sed 's/^/      /'
# fdsys_case <arg> <regex after the status> <description>: fdops <arg>
# exited with status 0 (every result it checked was right) and the
# kernel's own conditions after it held.
fdsys_case() {
    expect "$LOG" "^Descriptor test: fdops $1 \(.*\): process [0-9]+ exited, status 0 \(expected 0\)$2: OK$" "$3"
}
fdsys_case 0 "" \
    "[1.0] fdsys: fds 0, 1, 2 open at start: write(1) and write(2) as before, write(0) EBADF (read-only), read(0) returns 0, read(1) EBADF (write-only)"
fdsys_case 1 "" \
    "[1.0] fdsys: close(2) returns 0, then write(2) and close(2) EBADF; close(16), close(-1), close(2^32+1) EBADF"
P=$(grep -m1 -E "^Descriptor test: fdops 2 " "$LOG" | sed -nE 's/.*: process ([0-9]+) exited.*/\1/p')
if grep -qE "^Descriptor test: fdops 2 \(.*\): process [0-9]+ exited, status 0 \(expected 0\): OK$" "$LOG" &&
   [ -n "$P" ] && grep -qxF "[pid $P] fdops: through a dup" "$LOG"; then
    pass "[1.0] fdsys: dup returns the lowest free fd (3 with 0-2 open, 2 after close(2)); a write through it reaches the log with the [pid N] prefix"
else
    fail "[1.0] fdsys: dup case not OK, or no '[pid ${P:-?}] fdops: through a dup' line, in $LOG"
fi
fdsys_case 3 "" \
    "[1.0] fdsys: dup2: oldfd = newfd returns newfd; an open newfd is closed first and reused; newfd 16 or -1 EBADF; oldfd not open EBADF, newfd left open"
fdsys_case 4 "" \
    "[1.0] fdsys: EMFILE: 13 dups fill fds 3-15, the next dup returns EMFILE and changes nothing; after a close the next dup gets that fd"
fdsys_case 5 "" \
    "[1.0] fdsys: a 5000-byte write through a dup of fd 1 returns 4096 (the console's short count, unchanged)"
fdsys_case 10 "; offset 10000" \
    "[1.0] fdsys: a 10000-byte read through an inherited file fd returns 10000 in one call (3 chunks), bytes identical; the next read returns 0 at end of file"
fdsys_case 11 "; the file holds 9000 bytes, each as written" \
    "[1.0] fdsys: a 9000-byte write through an inherited O_RDWR file fd returns 9000 (the full count, 3 chunks); the kernel reads the same bytes back"
fdsys_case 12 "; the shared offset 200" \
    "[1.0] fdsys: dup'd descriptors share one offset: 100 bytes through fd 3, then 100 through its dup, read bytes 0-99 and 100-199"
fdsys_case 13 "; both files unchanged \(offsets 0, 0; sizes 10000 and 9000\)" \
    "[1.0] fdsys: files: write to a read-only fd EBADF, read from a write-only fd EBADF; nothing changed"
fdsys_case 14 "; offset 100 \(unchanged by the 3 EFAULT reads\)" \
    "[1.0] fdsys: read into an unmapped, read-only (text) or kernel buffer returns EFAULT; no byte written, the offset unchanged"
expect "$LOG" "^Descriptor test: busy mark: the second read waited \([1-9][0-9]* wait steps\) until the first call \(40960 bytes, 10 chunks\) ended, then read at its end offset \(status 10, in 4096-byte units\); 3 sharers: 192 reads, final offset 786432, takes 192, after waiting [0-9]+, most tickets ahead [0-2] \(at most 2\), longest wait [0-9]+ ticks: OK$" \
    "[1.0] fdsys: the busy mark: a second read on an open file shared by two processes waited until the first call ended and continued at its end offset"
expect "$LOG" "^Descriptor test: VFS lock holds of the chunk loop: [1-9][0-9]* chunks, longest hold [0-2] ticks \(at most 2\): OK$" \
    "[1.0] fdsys: the console path and the chunk loop held the VFS lock only in bounded chunks: longest hold at most 2 ticks"
expect "$LOG" "^Descriptor test: cleanup: open files ([0-9]+) -> \1, nodes ([0-9]+) -> \2, data pages ([0-9]+) -> \3, heap in use ([0-9]+) -> \4 bytes, processes left 0, the VFS lock free with no ticket out: OK$" \
    "[1.0] fdsys: cleanup: open files, fd entries, node holds, data pages, heap bytes and VFS lock tickets back to the start"
expect "$LOG" "^Descriptor test: PASS$"              "[1.0] fdsys: PASS"
reject "$LOG" "PANIC"                                 "[1.0] fdsys: no crash screen, no panic"
expect_next "$LOG" "[1.0] fdsys: the console still works afterwards (version)" \
    "^madire> version$" "^Madire OS v$VRE \(64-bit x86-64, Multiboot 1\)$"
LOG=$OUT/serial-fdsys-smap.log
boot "$LOG" 90 -m 32M -cpu qemu64,+smep,+smap -kernel "$KERNEL" -append "test=fdsys"
expect "$LOG" "^Descriptor test: PASS$"              "[1.0] fdsys with SMEP and SMAP on: PASS (copy_to_user's stac/clac)"

# ---- 1.3 stage 5: the menus at 800x600x24 (moved unchanged from part 3 in
# 1.5 stage 10, A3, and from part 5 in 1.6a D2) ----

section "[1.3] The menus at 800x600x24: the M button and menu, the right-click menu, the Restart dialog, the Super key, no mouse (stage 5)"
# desktop_menu_case (tests/qemu-lib.sh): 18 checks, three boots (the mouse,
# ending with Restart; the decision 20 key session; test=mousefail=4).
desktop_menu_case 800 800x600x24 100 "menus at 800x600x24" "resolution: 800x600x24"

# ---- 0.4: the timer's rate; 1.2 stage 7: the mouse's give-up path (both
# moved unchanged from part 1 in 1.6a S4b, R-21) ----

section "[0.4] Timer rate against the RTC"
# Deterministic time (-icount shift=0,sleep=off -rtc clock=vm) was tried and
# does not reach a result: the diagnostic busy-polls the RTC and each port
# access costs far more real time than the virtual time it advances. The
# documented fallback is QEMU's normal clock with the kernel's +-10% band.
LOG=$OUT/serial-timer.log
boot "$LOG" 15 -m 32M -kernel "$KERNEL" -append "test=timer"
expect "$LOG" "Timer diagnostic: PASS \([0-9]+ ticks in 3 RTC seconds, expected 270-330\)" \
                                                      "[0.4] timer: 300 +-10% ticks in 3 RTC seconds"
grep -o "Timer diagnostic: [A-Z]* ([0-9]* ticks" "$LOG" | sed 's/^/      measured: /'
expect "$LOG" "System ready\."                        "[0.4] timer: system ready afterwards"
reject "$LOG" "PANIC"                                 "[0.4] timer: no panic"

section "[1.2] The mouse's give-up path: test=mousefail=N under QEMU -kernel"
# What a machine without a PS/2 mouse goes through: start-up step N fails
# as if no reply came (drivers/mouse/mouse_core.h: 4 is set defaults,
# before port 2 is owned; 6 the configuration with IRQ12 on and 7 port 1
# back on, after it).
# The undo must leave the controller and the PIC as before the start, and
# the keyboard must still work: a key session opens the console and types
# "version".
# mousefail_case <N> <the failed step, as the Mouse: none line gives it>
mousefail_case() {
    local log=$OUT/serial-mousefail-$1.log label="test=mousefail=$1"
    local none="Mouse: none ($2); configuration 0x61 restored, port 2 not used; boot continues without a mouse"
    local after
    boot_text "$log" 90 "System ready." "x{wait:1}version{ret}echo end-of-mousefail-test{ret}" 0.05 \
        $'\nend-of-mousefail-test\n' -kernel "$KERNEL" -append "test=mousefail=$1"
    grep -E "^IRQ mask: |^Mouse|^madire> version|^Madire OS v" "$log" | sed 's/^/      /'
    after=$(grep -E '^Mouse: after the undo: ' "$log" | head -n 1)
    expect_line "$log" "$none" "[1.2] $label: $none"
    if grep -qxF "$none" "$log" && grep -qE '^Mouse: after the undo: configuration 0x61, ' <<< "$after"; then
        pass "[1.2] $label: the configuration read back after the undo is 0x61, the logged starting value"
    else
        fail "[1.2] $label: the configuration after the undo is not the starting value 0x61 (${after:-no after-the-undo line})"
    fi
    if grep -qE ', port 2 not owned, ' <<< "$after"; then
        pass "[1.2] $label: port 2 not owned after the undo (IRQ1 reads its bytes again, as before the start)"
    else
        fail "[1.2] $label: port 2 ownership not given back (${after:-no after-the-undo line})"
    fi
    if grep -qE ', IRQ mask 0xfffc \(before the start: 0xfffc\)$' <<< "$after" && grep -qxF "IRQ mask: 0xfffc (expected 0xfffc)" "$log"; then
        pass "[1.2] $label: the IRQ mask after the undo is 0xfffc, as before the start (IRQ12 and IRQ2 masked, IRQ1 unmasked)"
    else
        fail "[1.2] $label: the IRQ mask after the undo is not the one before the start (${after:-no after-the-undo line})"
    fi
    if grep -qxF "Mouse fault test: start-up step $1 failed on purpose (the Mouse: lines above); the keyboard and the console go on" "$log" &&
       grep -q "^System ready\." "$log" && ! grep -q "^Mouse: IRQ12 " "$log" && ! grep -q "FAILED" "$log" && ! grep -qE "PANIC|MISMATCH" "$log"; then
        pass "[1.2] $label: no mouse, System ready, no FAILED status line, no panic"
    else
        fail "[1.2] $label: no fault-test line or System ready, a mouse started, a FAILED status line, or a panic (see $log)"
    fi
    expect_next "$log" "[1.2] $label: the keyboard still works: the console opened and 'version' typed on it answered 'Madire OS v$VERSION (64-bit x86-64, Multiboot 1)'" \
        "^madire> version$" "^Madire OS v$VRE \(64-bit x86-64, Multiboot 1\)$"
}
mousefail_case 4 "set defaults: no reply (test=mousefail=4)"
mousefail_case 6 "the configuration with IRQ12 on: no reply (test=mousefail=6)"
mousefail_case 7 "port 1 back on: no reply (test=mousefail=7)"

# ---- 1.6a D2 (docs/plans/1.6.md R-18, R-20; the D2 pre-code report, the owner's GO of 31 Dec 2026) ----

section "[1.6] D2: the desktop's child menus, the icon sizes and free places against tests/desktop_ref.py; their contrast"
# build/desktopdump draws, with the kernel's toolkit, the desktop menu with
# a child menu beside its row (submenu_view at the right edge, so View opens
# to its left, Auto arrange on: Align greyed; submenu_sort by the keyboard;
# submenu_new with Folder greyed) and the desktop's icons at the Large and
# Small sizes (desk_large, desk_small) and at free places (desk_free);
# desktop_ref.py draws the same. Five modes, both pixel formats. Every
# colour pair they draw against the Design Guide's section 12; --places: a
# name, its plate and ring against every colour of the wallpaper above the
# taskbar (with Align icons to grid off an icon may lie anywhere).
D2S_T0=$(date +%s)
D2_REF=$(dirname "$0")/desktop_ref.py
D2S_PAIRS=$OUT/desktop-pairs-d2.txt
D2S_SCENES="submenu_view submenu_sort submenu_new desk_large desk_small desk_free"
rm -f "$D2S_PAIRS"
declare -A D2S_OK=()
# d2s_scene <W> <H> <bytes per pixel> <scene>: the C and Python renderings, compared.
d2s_scene() {
    local a=$OUT/d2-c-$1x$2-$4.ppm b=$OUT/d2-py-$1x$2-$4.ppm n
    rm -f "$a" "$b"
    DESKTOP_PAIRS=$D2S_PAIRS "$OUT/desktopdump" "$1" "$2" "$3" "$4" "$a" 2>&1 | sed 's/^/      /'
    python3 "$D2_REF" "$1" "$2" "$4" "$b" 2>&1 | sed 's/^/      /'
    if [ -s "$a" ] && [ "$(stat -c %s "$a")" -gt 100 ] && cmp -s "$a" "$b"; then n=same; else n=differ; fi
    echo "      $1x$2x$(($3 * 8)), scene $4: $n"
    [ "$n" = same ] && D2S_OK[$4]=$(( ${D2S_OK[$4]:-0} + 1 ))
}
for mode in "800 600 4" "1024 768 4" "1280 800 3" "1920 1080 4" "2560 1440 4"; do
    for scene in $D2S_SCENES; do
        # shellcheck disable=SC2086
        d2s_scene $mode $scene
    done
done
for scene in $D2S_SCENES; do
    case $scene in
        submenu_view) what="the desktop menu at the right edge, View open to its left: the dot at Medium icons, ticks at Auto arrange icons and Show desktop icons, Align icons to grid greyed" ;;
        submenu_sort) what="Sort by open beside its row by the keyboard (the ring on Name)" ;;
        submenu_new) what="New open beside its row, Folder greyed" ;;
        desk_large) what="the Large icons (55 dp, cells 115 x 102 dp)" ;;
        desk_small) what="the Small icons (35 dp, cells 74 x 66 dp)" ;;
        *) what="Medium icons at free places (Align icons to grid off)" ;;
    esac
    if [ "${D2S_OK[$scene]:-0}" -eq 5 ]; then
        pass "[1.6] D2: the scene $scene in five modes (both pixel formats): $what equals tests/desktop_ref.py's rendering pixel for pixel"
    else
        fail "[1.6] D2: the scene $scene: ${D2S_OK[$scene]:-0} of 5 modes equal (see the lines above)"
    fi
done
D2S_CONTRAST=$(python3 "$D2_REF" --contrast "$D2S_PAIRS" 2>&1)
printf '%s\n' "$D2S_CONTRAST" | sed 's/^/      /'
if [ "$(printf '%s\n' "$D2S_CONTRAST" | tail -n 1)" = "CONTRAST result: PASS" ] &&
   printf '%s\n' "$D2S_CONTRAST" | grep -qE '^CONTRAST tables: .*; [1-9][0-9]* distinct pairs from 6 scenes \(desk_free desk_large desk_small submenu_new submenu_sort submenu_view\)$'; then
    pass "[1.6] D2: contrast: every colour pair the child menus and the three icon sizes draw (five modes) is a row of the Design Guide's section 12 table with a passing ratio, recomputed from tokens.h"
else
    fail "[1.6] D2: contrast: a colour pair of the D2 scenes is not in section 12 or does not pass (see the CONTRAST lines)"
fi
D2S_PLACES=$(python3 "$D2_REF" --places 800 600 1024 768 1280 800 1920 1080 2560 1440 2>&1)
printf '%s\n' "$D2S_PLACES" | sed 's/^/      /'
if [ "$(printf '%s\n' "$D2S_PLACES" | tail -n 1)" = "PLACES result: PASS" ] &&
   [ "$(grep -c '^PLACES pass ' <<< "$D2S_PLACES")" -eq 5 ]; then
    pass "[1.6] D2: an icon's name at any place of the desktop, not only the grid's: against every colour of the wallpaper above the taskbar in five modes, the name and the name on its selected plate at least 4.5:1, the plate's edge and the focus ring at least 3:1"
else
    fail "[1.6] D2: names at any place: $(grep -E '^PLACES (FAIL|result)' <<< "$D2S_PLACES" | tr '\n' ' ')"
fi
echo "      [1.6] D2: the static section: $(( $(date +%s) - D2S_T0 )) s (report only)"

section "[1.6] D2: the desktop's View, Sort by and New menus in the real kernel: by the pointer and the keys, icon sizes, the sorts, Auto arrange, hidden icons (sessions S1, S2, Live); at 800x600 (S3); free places, renames and settings on a disk (S4-S6)"
D2_T0=$(date +%s)
D2_W=$OUT/d2
rm -rf "$D2_W"
mkdir -p "$D2_W"
D2_D=/home/user/Desktop
D2_LAY=/home/user/.config/madire/desktop-layout
D2_SAVED="Files: desktop: the icon places saved"
D2_L1=$OUT/serial-d2-s1.log
D2_L2=$OUT/serial-d2-s2.log
D2_L3=$OUT/serial-d2-s3.log
D2_L4=$OUT/serial-d2-s4.log
D2_L5=$OUT/serial-d2-s5.log
D2_L6=$OUT/serial-d2-s6.log
# d2_ws <n> <WxH> <qmp_desktop output>: screen n equals the reference.
d2_ws() { grep -qE "^WSCREEN $1 size=$2 differ=0 " <<< "$3"; }
# d2_order <log> <line>...: the lines, each exactly, in this order.
d2_order() {
    local log=$1
    shift
    awk -v want="$(printf '%s\n' "$@")" 'BEGIN { n = split(want, w, "\n"); if (w[n] == "") n--; k = 1 }
         k <= n && $0 == w[k] { k++ } END { exit !(k > n) }' "$log"
}
# d2_health <log> <output>: the model's window and menu lines equal the
# kernel's, every packet exact, no panic.
d2_health() {
    grep -qE "^EVENTS predicted=([0-9]+) logged=\1 same=yes$" <<< "$2" &&
        grep -qE "^MENUS predicted=([0-9]+) logged=\1 same=yes$" <<< "$2" &&
        grep -qE "^PACKETS sent=([0-9]+) exact=\1$" <<< "$2" && ! grep -q "qmp_desktop: ERROR" <<< "$2" &&
        [ -s "$1" ] && ! grep -qE "PANIC|FAILED" "$1"
}
# d2_show <log> <output> <session>: the lines the checks read, into the job's log.
d2_show() {
    grep -E "^(Files: (desktop: |undo: |redo: )|files: desk (sort|place|cells|view|at|layout)|desktop: menu (desktop|View|Sort by|New) |Power: )" "$1" |
        head -n 120 | cut -c1-200 | sed 's/^/      /'
    grep -E "^(WSCREEN|EVENTS|MENUS|PACKETS|qmp_desktop)" <<< "$2" | sed "s/^/      $3: /"
}
d2_read() { printf 'Files: desktop: %s read: %s items (%s shown), the Trash %s' "$D2_D" "$1" "$1" "${2:-empty}"; }
# d2_set <why> <Large|Medium|Small> <auto> <align> <shown|hidden>: the line of a View change.
d2_set() { printf 'Files: desktop: %s: %s icons, Auto arrange %s, Align to grid %s, icons %s' "$1" "$2" "$3" "$4" "$5"; }
# d2_quiet <log>: while the icons are hidden (from "icons hidden" to the
# next "icons shown", or the log's end) nothing is deleted, renamed, moved,
# asked or undone: no line of Files but the places' own save, no dialog, no
# rename field. Fails if the log never says "icons hidden".
d2_quiet() {
    awk '/^Files: desktop: .*, icons shown$/ { h = 0 }
         h && /^(Files: |files: (dialog|desk field|drag))/ && !/^Files: desktop: the icon places saved \(Show desktop icons\): / { bad = 1 }
         /^Files: desktop: .*, icons hidden$/ { h = 1; seen = 1 } END { exit !(seen && !bad) }' "$1"
}
# d2_lines <log>: the lines a failed check quotes.
d2_lines() { grep -E "^(Files: (desktop: |undo: |redo: )|files: desk (cells|at|view) )" "$1" | uniq | tail -n 12 | cut -c1-160 | tr '\n' ' '; }
d2_screens() { grep -E '^(WSCREEN .* differ=[1-9]|EVENTS|MENUS|PACKETS|qmp_desktop)' <<< "$1" | cut -c1-200 | tr '\n' ' '; }
d2_all_ws() {   # d2_all_ws <first> <last> <WxH> <output>: screens first to last equal the reference
    local i
    for (( i = $1; i <= $2; i++ )); do d2_ws "$i" "$3" "$4" || return 1; done
}
# The Desktop folder of S1 and S2: Box, then alpha.txt (11 bytes), gamma.log
# (25), beta.md (2), so the orders by name, size and type differ. Icons in
# name order: 0 the Trash, 1 Box, 2 alpha.txt, 3 beta.md, 4 gamma.log.
D2_SETUP="type:mkdir $D2_D/Box{ret}{wait:1}echo alphaalpha > $D2_D/alpha.txt{ret}{wait:1}echo hugehugehugehugehugehuge > $D2_D/gamma.log{ret}{wait:1}echo b > $D2_D/beta.md{ret}{wait:1}"
desktop_iso "d2live" "test=desktop livehome desktoplog mouselog deskfail" ""
D2_ISO=$DT_ISO
# S1: the menu by the right button; View opened by a rest on its row, then
# Sort by and New as the pointer goes down; Esc closes New alone, then the
# menu. The Menu key: Right opens View on its first row, Left closes it
# alone, Enter opens it, Down twice and Enter choose Small icons. Then
# Medium by Ctrl+Shift+3, the Trash and gamma.log moved, Large
# (Ctrl+Shift+2: the Trash's cell is off its grid), Small, Medium: every
# icon in the cell it had.
DT_OUT=""
if [ -n "$D2_ISO" ]; then
    DT_UNTIL="" desktop_boot "$D2_L1" "$D2_ISO" 1024x768 ready rel:-1000,-1000 "type:{ctrl+alt+t}" "$D2_SETUP" \
        to:min@Console click "wait:$(d2_read 4)" fsync to:dspace fsync \
        rpress rrelease fsync wshot to:row@View fsync wshot "to:row@Sort by" fsync wshot to:row@New fsync wshot \
        "kseq:esc" fsync wshot "kseq:esc" fsync to:dspace click \
        "kseq:compose" fmenu:key fsync "kseq:right" fsync wshot "kseq:left" fsync wshot "kseq:ret" "kseq:down,down,ret" \
        "wait:$(d2_set "the icons' size" Small off on shown)" "wait:$D2_SAVED (the icons' size): 0 places, 57 bytes" fsync wshot \
        "kseq:ctrl:down,shift:down,3,shift:up,ctrl:up" "wait:$(d2_set "the icons' size" Medium off on shown)" fsync \
        to:dicon@0 press to:dcell@8,6 release "wait:Files: desktop: 1 icon moved ('Trash' to column 8, row 6); no file touched" fsync \
        to:dicon@4 press to:dcell@4,2 release "wait:Files: desktop: 1 icon moved ('gamma.log' to column 4, row 2); no file touched" fsync wshot \
        "kseq:ctrl:down,shift:down,2,shift:up,ctrl:up" "wait:$(d2_set "the icons' size" Large off on shown)" fsync wshot \
        "kseq:ctrl:down,shift:down,4,shift:up,ctrl:up" "wait:$(d2_set "the icons' size" Small off on shown)" fsync wshot \
        "kseq:ctrl:down,shift:down,3,shift:up,ctrl:up" "wait:$(d2_set "the icons' size" Medium off on shown)" fsync wshot
else : > "$D2_L1"; fi
D2_O1=$DT_OUT
d2_show "$D2_L1" "$D2_O1" S1
D2_MV="greyed 000000 ticked 010011"      # View's rows with the default settings
if d2_order "$D2_L1" "desktop: menu desktop opened by the mouse at (136, 418) 264x278, greyed 0001000 ticked 0000000" \
       "desktop: menu View opened by a rest on its row at (400, 418) 264x233, $D2_MV" "desktop: menu View closed (another row)" \
       "desktop: menu desktop opened by its child menu closing at (136, 418) 264x278, greyed 0001000 ticked 0000000, Sort by selected" \
       "desktop: menu Sort by opened by a rest on its row at (400, 454) 264x152, greyed 0000 ticked 0000" \
       "desktop: menu Sort by closed (another row)" \
       "desktop: menu New opened by a rest on its row at (400, 571) 264x80, greyed 00 ticked 00" \
       "desktop: menu New closed (Esc)" \
       "desktop: menu desktop opened by its child menu closing at (136, 418) 264x278, greyed 0001000 ticked 0000000, New selected" \
       "desktop: menu desktop closed (Esc)" && d2_all_ws 1 5 1024x768 "$D2_O1"; then
    pass "[1.6] D2: S1: the desktop's menu by the right button: the pointer resting on View opens it beside its row (Medium icons, Align icons to grid and Show desktop icons ticked), on Sort by and on New each in turn closes the one before; Esc closes New alone, Esc again the menu; the five screens pixel for pixel"
else
    fail "[1.6] D2: S1: the child menus by the pointer: $(grep -E '^desktop: menu (desktop|View|Sort by|New) (opened|closed)' "$D2_L1" | head -n 11 | tr '\n' ' ') $(d2_screens "$D2_O1")"
fi
if d2_order "$D2_L1" "desktop: menu desktop opened by the keyboard at (8, 8) 264x278, greyed 0001000 ticked 0000000, View selected" \
       "desktop: menu View opened by the keyboard at (272, 8) 264x233, $D2_MV, Large icons selected" \
       "desktop: menu View closed (Left)" \
       "desktop: menu desktop opened by its child menu closing at (8, 8) 264x278, greyed 0001000 ticked 0000000, View selected" \
       "desktop: menu View opened by the keyboard at (272, 8) 264x233, $D2_MV, Large icons selected" \
       "desktop: menu View: Small icons chosen" "desktop: menu View closed (a row chosen)" "desktop: menu desktop closed (a row chosen)" \
       "$(d2_set "the icons' size" Small off on shown)" "$D2_SAVED (the icons' size): 0 places, 57 bytes" \
       "files: desk view size=2 auto=0 align=1 show=1 free=0" && d2_all_ws 6 8 1024x768 "$D2_O1"; then
    pass "[1.6] D2: S1: by the keyboard: the Menu key opens the desktop's menu, Right opens View on its first row, Left closes it alone, Enter opens it again, Down twice and Enter choose Small icons; the setting is saved though no icon has a place of its own (0 places, 57 bytes); the three screens pixel for pixel"
else
    fail "[1.6] D2: S1: the child menus by the keyboard: $(grep -E '^desktop: menu (desktop|View)[ :].*(keyboard|Left|chosen)' "$D2_L1" | head -n 9 | tr '\n' ' ') $(d2_lines "$D2_L1") $(d2_screens "$D2_O1")"
fi
if d2_order "$D2_L1" "files: desk cells 0 62,1,2,3,4" "files: desk cells 0 62,1,2,3,30" \
       "$(d2_set "the icons' size" Large off on shown)" "files: desk cells 0 34,1,2,3,22" "files: desk view size=1 auto=0 align=1 show=1 free=0" \
       "$(d2_set "the icons' size" Small off on shown)" "files: desk cells 0 70,1,2,3,34" "files: desk view size=2 auto=0 align=1 show=1 free=0" \
       "$(d2_set "the icons' size" Medium off on shown)" "files: desk cells 0 62,1,2,3,30" "files: desk view size=0 auto=0 align=1 show=1 free=0" &&
   d2_all_ws 9 12 1024x768 "$D2_O1"; then
    pass "[1.6] D2: S1: the three icon sizes by Ctrl+Shift+2, 4 and 3 with the Trash at column 8, row 6 and gamma.log at column 4, row 2: at Large (7 x 5 cells) the Trash shows in the last cell and every other icon in its own column and row, at Small (rows of 8) each in its own, back at Medium every icon in the cell it had (62,1,2,3,30); the four screens pixel for pixel"
else
    fail "[1.6] D2: S1: the icon sizes: $(d2_lines "$D2_L1") $(d2_screens "$D2_O1")"
fi
if d2_health "$D2_L1" "$D2_O1"; then
    pass "[1.6] D2: S1: the model's window and menu lines (the child menus' opening, closing and rows among them) equal the kernel's, every packet exact, no panic"
else
    fail "[1.6] D2: S1: the lines: $(d2_screens "$D2_O1")"
fi
# S2: gamma.log moved to (4, 2), then Sort by Size from the menu, Ctrl+Z,
# Item type, Name (Date modified: S6, on the disk: a test boot holds the
# file clock, so files made here have one date); Auto arrange on (gamma.log
# had been moved off again), a drag there changes the order only; Show
# desktop icons off: Delete, F2 and Ctrl+A do nothing; shown again. Then the
# test option deskfail: a move and Ctrl+Z refused in the dialog.
DT_OUT=""
if [ -n "$D2_ISO" ]; then
    DT_UNTIL="" desktop_boot "$D2_L2" "$D2_ISO" 1024x768 ready rel:-1000,-1000 "type:{ctrl+alt+t}" "$D2_SETUP" \
        to:min@Console click "wait:$(d2_read 4)" fsync \
        to:dicon@4 press to:dcell@4,2 release "wait:Files: desktop: 1 icon moved ('gamma.log' to column 4, row 2); no file touched" fsync \
        "utop:Undo Move|" to:dspace rpress rrelease "to:row@Sort by" to:row@Name to:row@Size click \
        "wait:Files: desktop: icons sorted by size: 3 moved; no file touched" fsync wshot \
        "kseq:ctrl:down,z,ctrl:up" "wait:Files: undo: Move of icons: 3 put back, 0 left out; no file touched" fsync wshot \
        "utop:Undo Move|Redo Move" to:dspace rpress rrelease "to:row@Sort by" to:row@Name "to:row@Item type" click \
        "wait:Files: desktop: icons sorted by type: 2 moved; no file touched" fsync \
        "utop:Undo Move|" to:dspace rpress rrelease "to:row@Sort by" to:row@Name click \
        "wait:Files: desktop: icons sorted by name: 2 moved; no file touched" fsync wshot \
        to:dicon@4 press to:dcell@5,3 release "wait:Files: desktop: 1 icon moved ('gamma.log' to column 5, row 3); no file touched" fsync \
        to:dspace rpress rrelease to:row@View "to:row@Large icons" "to:row@Auto arrange icons" click \
        "wait:$(d2_set "Auto arrange" Medium on on shown)" fsync wshot \
        to:dicon@4 press to:dcell@0,2 release "wait:Files: desktop: 3 icons moved ('gamma.log' to column 0, row 2); no file touched" fsync \
        to:dspace rpress rrelease to:row@View fsync wshot "kseq:esc" "kseq:esc" fsync \
        to:dicon@2 click fsync to:dspace rpress rrelease to:row@View "to:row@Large icons" "to:row@Show desktop icons" click \
        "wait:$(d2_set "Show desktop icons" Medium on on hidden)" fsync wshot \
        "kseq:delete" "kseq:ctrl:down,a,ctrl:up" "kseq:f2" "kseq:delete" fsync \
        to:dspace rpress rrelease to:row@View "to:row@Large icons" "to:row@Show desktop icons" click \
        "wait:$(d2_set "Show desktop icons" Medium on on shown)" fsync wshot \
        to:task@Console click "type:ls $D2_D{ret}{wait:1}cat $D2_LAY{ret}{wait:1}echo x > /tmp/deskfail{ret}{wait:1}" to:min@Console click \
        "wait:Files: desktop: $D2_D not there: 0 items (0 shown), the Trash empty" fsync \
        to:dicon@0 press to:dcell@3,3 release "wait:Files: desktop: the Desktop folder could not be read: nothing moved" fsync wshot \
        to:dbtn@OK click fsync \
        "kseq:ctrl:down,z,ctrl:up" "wait:Files: undo: the Desktop folder could not be read: nothing moved (the Move kept)" fsync wshot \
        "kseq:ret" fsync wshot
else : > "$D2_L2"; fi
D2_O2=$DT_OUT
d2_show "$D2_L2" "$D2_O2" S2
if d2_order "$D2_L2" "files: desk cells 0 0,1,2,3,30" "desktop: menu Sort by: Size chosen" \
       "Files: desktop: icons sorted by size: 3 moved; no file touched" "$D2_SAVED (a sort): 5 places, 131 bytes" "files: desk cells 0 0,1,3,4,2" \
       "Files: undo: Move of icons: 3 put back, 0 left out; no file touched" "files: desk cells 0 0,1,2,3,30" \
       "desktop: menu Sort by: Item type chosen" "Files: desktop: icons sorted by type: 2 moved; no file touched" "files: desk cells 0 0,1,4,3,2" \
       "desktop: menu Sort by: Name chosen" "Files: desktop: icons sorted by name: 2 moved; no file touched" "files: desk cells 0 0,1,2,3,4" &&
   d2_all_ws 1 3 1024x768 "$D2_O2"; then
    pass "[1.6] D2: S2: Sort by with gamma.log in a place of its own (30): Size (the largest file first: 0,1,3,4,2), one Ctrl+Z puts all three icons back (0,1,2,3,30), Item type (.log, .md, .txt: 0,1,4,3,2), Name (0,1,2,3,4): the Trash first, then the folder, the icons packed with no gap, no file touched; the three screens pixel for pixel"
else
    fail "[1.6] D2: S2: Sort by: $(grep -E '^(Files: (desktop: icons sorted|undo: Move)|files: desk cells )' "$D2_L2" | uniq | head -n 10 | tr '\n' ' ') $(d2_screens "$D2_O2")"
fi
if d2_order "$D2_L2" "files: desk cells 0 0,1,2,3,38" "desktop: menu View: Auto arrange icons chosen" "$(d2_set "Auto arrange" Medium on on shown)" \
       "files: desk cells 0 0,1,2,3,4" "files: desk view size=0 auto=1 align=1 show=1 free=0" \
       "Files: desktop: 3 icons moved ('gamma.log' to column 0, row 2); no file touched" "files: desk cells 0 0,1,3,4,2" \
       "desktop: menu View opened by a rest on its row at (400, 418) 264x233, greyed 000010 ticked 010111" && d2_all_ws 4 5 1024x768 "$D2_O2"; then
    pass "[1.6] D2: S2: Auto arrange icons, with gamma.log moved off to column 5, row 3 (38): every icon packed again (0,1,2,3,4); gamma.log dropped on alpha.txt's icon takes its cell and the files after it go one down (0,1,3,4,2): the order changes, no gap; View then shows Auto arrange icons ticked and Align icons to grid greyed; both screens pixel for pixel"
else
    fail "[1.6] D2: S2: Auto arrange: $(grep -E '^(Files: desktop: (Auto|3 icons)|files: desk cells |Files: drop )' "$D2_L2" | uniq | tail -n 8 | tr '\n' ' ') $(d2_screens "$D2_O2")"
fi
if d2_order "$D2_L2" "$(d2_set "Show desktop icons" Medium on on hidden)" "files: desk view size=0 auto=1 align=1 show=0 free=0" \
       "desktop: menu desktop opened by the mouse at (536, 373) 264x323, greyed 00101000 ticked 00000000" \
       "desktop: menu View opened by a rest on its row at (272, 418) 264x233, greyed 000010 ticked 010110" \
       "$(d2_set "Show desktop icons" Medium on on shown)" "files: desk cells 0 0,1,3,4,2" \
       "madire> ls $D2_D" "Box/" "alpha.txt" "gamma.log" "beta.md" \
       "madire> cat $D2_LAY" "madire-desktop-layout 2" "size=medium auto=1 align=1 show=1" "20 22 /trash" "20 114 Box" "20 298 alpha.txt" \
       "20 390 beta.md" "20 206 gamma.log" && d2_quiet "$D2_L2" && d2_all_ws 6 7 1024x768 "$D2_O2"; then
    pass "[1.6] D2: S2: Show desktop icons off with alpha.txt selected: no icon drawn, Sort by greyed in the desktop's menu; Delete (twice), Ctrl+A and F2 then do nothing (no dialog, no job, no rename field: the four items still listed by ls); shown again, every icon in its cell; the places file read at the Console holds version 2, the settings and the 5 places; both screens pixel for pixel"
else
    fail "[1.6] D2: S2: hidden icons: quiet $(d2_quiet "$D2_L2" && echo yes || echo no) $(grep -E '^(Files: desktop: Show|madire-desktop-layout|size=|20 [0-9]+ )' "$D2_L2" | tr '\n' ' ') $(d2_screens "$D2_O2")"
fi
if d2_order "$D2_L2" "Files: desktop: the Desktop folder could not be read: nothing moved" \
       "files: dialog text Icons not moved: the Desktop folder can't be read." "files: dialog closed" \
       "Files: undo: the Desktop folder could not be read: nothing moved (the Move kept)" \
       "files: dialog text Icons not moved: the Desktop folder can't be read." "files: dialog closed" && d2_all_ws 8 10 1024x768 "$D2_O2"; then
    pass "[1.6] D2: S2: while the Desktop folder cannot be read (the test option deskfail), the Trash dragged to another cell and then Ctrl+Z of a move are refused on the screen too: 'Icons not moved: the Desktop folder can't be read.' (closed by OK, then by Enter), nothing moved, the undo kept; the three screens pixel for pixel"
else
    fail "[1.6] D2: S2: a move and an undo refused: $(grep -E '^(Files: .*could not be read|files: dialog (text |closed))' "$D2_L2" | tr '\n' ' ') $(d2_screens "$D2_O2")"
fi
if d2_health "$D2_L2" "$D2_O2"; then
    pass "[1.6] D2: S2: the model's window and menu lines equal the kernel's, every packet exact, no panic"
else
    fail "[1.6] D2: S2: the lines: $(d2_screens "$D2_O2")"
fi
# S3 (800x600x24): the menu by the bottom right corner opens up and to the
# left, View and then New to its left; New's Folder chosen by a click: the
# folder made on the desktop, its name typed.
desktop_iso "d2live8" "test=desktop livehome desktoplog mouselog" "resolution: 800x600x24"
DT_OUT=""
if [ -n "$DT_ISO" ]; then
    DT_UNTIL="" desktop_boot "$D2_L3" "$DT_ISO" 800x600 ready rel:-1000,-1000 "wait:$(d2_read 0)" fsync \
        rel:790,520 rpress rrelease fsync wshot to:row@View fsync wshot to:row@New fsync wshot to:row@Folder click \
        "wait:Files: desktop: folder 'New Folder' made in $D2_D" "wait:files: desk field 10 0 1 New Folder" "type:Work{ret}" \
        "wait:Files: desktop: 'New Folder' renamed to 'Work'" "wait:$(d2_read 1)" fsync wshot
else : > "$D2_L3"; fi
D2_O3=$DT_OUT
d2_show "$D2_L3" "$D2_O3" S3
if d2_order "$D2_L3" "desktop: menu desktop opened by the mouse at (536, 250) 264x278, greyed 0001000 ticked 0000000" \
       "desktop: menu View opened by a rest on its row at (272, 250) 264x233, $D2_MV" "desktop: menu View closed (another row)" \
       "desktop: menu New opened by a rest on its row at (272, 403) 264x80, greyed 00 ticked 00" "desktop: menu New: Folder chosen" \
       "Files: desktop: folder 'New Folder' made in $D2_D" "Files: desktop: 'New Folder' renamed to 'Work'" "$(d2_read 1)" &&
   d2_all_ws 1 4 800x600 "$D2_O3" && d2_health "$D2_L3" "$D2_O3"; then
    pass "[1.6] D2: S3: at 800x600x24 the desktop's menu by the bottom right corner has no room for a child at its right: View and New open at its left; New's Folder, chosen by a click, makes the folder on the desktop with its name ready to type (Work); the four screens pixel for pixel; the lines equal the model's, no panic"
else
    fail "[1.6] D2: S3: the child menus at 800x600: $(grep -E '^(desktop: menu (desktop|View|New) opened|Files: desktop: (folder|.New))' "$D2_L3" | tr '\n' ' ') $(d2_screens "$D2_O3")"
fi
# S4 to S6: Disk mode, one disk with a places file of version 1 (as D1
# writes it). S4: read with the default settings; a.txt renamed to m.txt by
# mv at the Console, to n.txt in Files, Ctrl+Z and Ctrl+Y on the desktop:
# its place kept each time. Align icons to grid off: n.txt dropped exactly
# 57 dp right and 33 down; b.txt dropped onto n.txt goes to the free spot
# nearest; b.txt selected, the icons hidden, Delete does nothing; Shut
# down. S5: the same disk: no icon shown; shown again, every icon exactly
# where it was; Align on: each in the cell nearest; Shut down. S6: the
# disk's places file replaced by one of a later version (debugfs -w, on
# this test image only): the icons arranged, Small icons and a sort work
# but the file is kept as it is; Shut down.
D2_T=$D2_W/tree
mkdir -p "$D2_T/user/Desktop/Box" "$D2_T/user/.config/madire"
for d in Documents Downloads Pictures Music Videos; do mkdir -p "$D2_T/user/$d"; done
printf 'alpha\n' > "$D2_T/user/Desktop/a.txt"
printf 'beta\n' > "$D2_T/user/Desktop/b.txt"
touch -d "2026-12-10 12:00:00 UTC" "$D2_T/user/Desktop/b.txt"          # the older one (S6's Date modified)
touch -d "2026-12-20 12:00:00 UTC" "$D2_T/user/Desktop/a.txt"
printf 'madire-desktop-layout 1\n836 574 /trash\n20 114 Box\n326 206 a.txt\n20 298 b.txt\n' \
    > "$D2_T/user/.config/madire/desktop-layout"
D2_OK=1
disk_mkfs "$D2_W/fs.img" 4096 1024 256 256 "$D2_T" > "$D2_W/mkfs.txt" 2>&1 &&
    disk_image mbr "$D2_W/fs.img" "$D2_W/disk.img" > /dev/null 2>&1 || D2_OK=0
d2_disk() {   # d2_disk <image>: the places file, the .new entries, the Desktop's files, e2fsck (D2_ON, D2_NEW, D2_DESK, D2_FRC, D2_FX)
    local p=$D2_W/part.img fsck
    disk_image extract "$1" "$p" > /dev/null 2>&1 || D2_OK=0
    D2_ON=$(disk_debugfs "$p" "cat /user/.config/madire/desktop-layout" 2>/dev/null | tr '\n' '|')
    D2_NEW=$(disk_debugfs "$p" "ls -p /user/.config/madire" 2>/dev/null | grep -c '/desktop-layout\.new/')
    D2_DESK="$(disk_debugfs "$p" "ls -p /user/Desktop" | awk -F/ 'NF >= 7 && $6 != "." && $6 != ".." { print $6 }' | LC_ALL=C sort | tr '\n' ' ')"
    D2_DESK="${D2_DESK}n.txt=$(disk_debugfs "$p" "cat /user/Desktop/n.txt") b.txt=$(disk_debugfs "$p" "cat /user/Desktop/b.txt")"
    fsck=$(disk_fsck "$p"); D2_FRC=$?
    D2_FX=$(grep -vE '^(e2fsck [0-9]+\.[0-9]+.*|Pass [1-5]: .*|madire-test: [0-9]+/[0-9]+ files \(.*\), [0-9]+/[0-9]+ blocks|)$' <<< "$fsck")
    echo "      on disk: [$D2_ON] .new entries $D2_NEW; Desktop: $(tr '\n' ' ' <<< "$D2_DESK"); e2fsck -fn exit $D2_FRC${D2_FX:+: $D2_FX}"
}
D2_DWANT="Box b.txt n.txt n.txt=alpha b.txt=beta"
desktop_iso "d2disk" "test=desktop desktoplog mouselog" ""
D2_ISO=$DT_ISO
DT_OUT=""; DT_EXITED=no
if [ -n "$D2_ISO" ] && [ "$D2_OK" -eq 1 ]; then
    DT_DISK="$D2_W/disk.img" desktop_boot_end "$D2_L4" "$D2_ISO" 1024x768 ready rel:-1000,-1000 \
        "wait:Files: desktop: icon places read from $D2_LAY: 4 lines" "wait:$(d2_read 3)" fsync wshot \
        "type:{ctrl+alt+t}" "type:mv $D2_D/a.txt $D2_D/m.txt{ret}{wait:1}" to:min@Console click \
        "wait:files: desk item 3 F m.txt" fsync to:dspace fsync wshot \
        "kseq:meta_l:down,e,meta_l:up" "wait:Files: read /home/user: 7 entries in 1 holds of at most 16, 6 shown" \
        to:fplace@1 click "wait:Files: read $D2_D: 3 entries in 1 holds of at most 16, 3 shown" \
        to:fitem@2 click "kseq:f2" fsync "type:n.txt{ret}" "wait:Files: 'm.txt' renamed to 'n.txt' in $D2_D" fsync \
        to:close@Files click "wait:files: desk item 3 F n.txt" fsync \
        to:dspace click "kseq:ctrl:down,z,ctrl:up" "wait:Files: undo: Rename of 1 items: 1 undone, 0 skipped" fsync \
        "kseq:ctrl:down,y,ctrl:up" "wait:Files: redo: Rename of 1 items: 1 redone, 0 skipped" "utop:Undo Rename|" fsync wshot \
        to:dspace rpress rrelease to:row@View "to:row@Large icons" "to:row@Align icons to grid" click \
        "wait:$(d2_set "Align to grid" Medium off off shown)" fsync \
        to:dicon@3 press rel:57,33 release "wait:Files: desktop: 1 icon moved ('n.txt' to 383, 239); no file touched" fsync wshot \
        to:dicon@2 press to:dicon@3 rel:7,5 release "wait:Files: desktop: 1 icon moved ('b.txt' to 390, 321); no file touched" fsync wshot \
        "utop:Undo Move|" to:dspace rpress rrelease to:row@View "to:row@Large icons" "to:row@Show desktop icons" click \
        "wait:$(d2_set "Show desktop icons" Medium off off hidden)" fsync "kseq:delete" fsync wshot \
        to:m click "to:row@Power..." click "to:btn@Shut down" click "wait:Power: shutting down (Disk mode)"
else : > "$D2_L4"; fi
D2_O4=$DT_OUT
d2_show "$D2_L4" "$D2_O4" S4
d2_disk "$D2_W/disk.img"
D2_K="files: desk place kept 3"
D2_KC="files: desk cells 0 62,1,3,23"       # b.txt is icon 2 and the renamed item icon 3, in the cell it had
if [ "$D2_OK" -eq 1 ] && d2_order "$D2_L4" "Files: desktop: icon places read from $D2_LAY: 4 lines" "files: desk layout read 4" "files: desk cells 0 62,1,23,3" \
       "$D2_K" "$D2_KC" "Files: 'm.txt' renamed to 'n.txt' in $D2_D" "$D2_K" "$D2_KC" \
       "Files: undo: Rename of 1 items: 1 undone, 0 skipped" "$D2_K" "$D2_KC" "Files: redo: Rename of 1 items: 1 redone, 0 skipped" "$D2_K" "$D2_KC" &&
   d2_all_ws 1 3 1024x768 "$D2_O4"; then
    pass "[1.6] D2: S4: a places file of version 1 is read with the default settings (62,1,23,3); a.txt then keeps its place (cell 23) each time it is renamed: to m.txt by mv at the Console, to n.txt in Files' window, back by Ctrl+Z and again by Ctrl+Y; the three screens pixel for pixel"
else
    fail "[1.6] D2: S4: the places of renamed icons: $(grep -E "^(files: desk (layout read|place kept|cells)|Files: (undo|redo|'m))" "$D2_L4" | uniq | head -n 16 | tr '\n' ' ') $(d2_screens "$D2_O4")"
fi
if d2_order "$D2_L4" "$(d2_set "Align to grid" Medium off off shown)" "files: desk view size=0 auto=0 align=0 show=1 free=1" \
       "files: desk at 0 836,574 20,114 20,298 326,206" "Files: desktop: 1 icon moved ('n.txt' to 383, 239); no file touched" \
       "files: desk at 0 836,574 20,114 20,298 383,239" "Files: desktop: 1 icon moved ('b.txt' to 390, 321); no file touched" \
       "files: desk at 0 836,574 20,114 390,321 383,239" && d2_all_ws 4 5 1024x768 "$D2_O4"; then
    pass "[1.6] D2: S4: Align icons to grid off: no icon moves; n.txt dragged 57 right and 33 down stays exactly there (383, 239); b.txt dropped onto n.txt goes to the free spot nearest, touching it below (390, 321 = 239 + 82): never two icons on each other; both screens pixel for pixel"
else
    fail "[1.6] D2: S4: free places: $(grep -E '^(files: desk at |Files: desktop: (1 icon|Align))' "$D2_L4" | uniq | tr '\n' ' ') $(d2_screens "$D2_O4")"
fi
if [ "$D2_OK" -eq 1 ] && d2_order "$D2_L4" "$(d2_set "Show desktop icons" Medium off off hidden)" "$D2_SAVED (Show desktop icons): 4 places, 112 bytes" \
       "files: desk view size=0 auto=0 align=0 show=0 free=1" "Power: shutting down (Disk mode)" && d2_quiet "$D2_L4" &&
   [ "$D2_ON" = "madire-desktop-layout 2|size=medium auto=0 align=0 show=0|836 574 /trash|20 114 Box|390 321 b.txt|383 239 n.txt|" ] &&
   [ "$D2_NEW" -eq 0 ] && [ "$D2_DESK" = "$D2_DWANT" ] && [ "$D2_FRC" -eq 0 ] && [ -z "$D2_FX" ] &&
   d2_ws 6 1024x768 "$D2_O4" && d2_health "$D2_L4" "$D2_O4"; then
    pass "[1.6] D2: S4: with b.txt selected and the icons hidden, Delete deletes nothing: after Shut down the disk holds Box, b.txt ('beta') and n.txt ('alpha'); the places file is version 2 with the settings and the exact free places, no .new left; e2fsck -fn clean; the screen pixel for pixel; the lines equal the model's, no panic"
else
    fail "[1.6] D2: S4: hidden icons and the disk: quiet $(d2_quiet "$D2_L4" && echo yes || echo no) [$D2_ON] .new $D2_NEW [$(tr '\n' ' ' <<< "$D2_DESK")] e2fsck $D2_FRC $(grep -E '^Power: ' "$D2_L4" | tr '\n' ' ') $(d2_screens "$D2_O4")"
fi
DT_OUT=""; DT_EXITED=no
if [ -n "$D2_ISO" ] && [ "$D2_OK" -eq 1 ]; then
    DT_DISK="$D2_W/disk.img" desktop_boot_end "$D2_L5" "$D2_ISO" 1024x768 ready rel:-1000,-1000 \
        "wait:Files: desktop: icon places read from $D2_LAY: 4 lines" "wait:Files: desktop: $D2_D read: 3 items (0 shown), the Trash empty" \
        fsync wshot to:dspace rpress rrelease to:row@View "to:row@Large icons" "to:row@Show desktop icons" click \
        "wait:$(d2_set "Show desktop icons" Medium off off shown)" fsync wshot \
        to:dspace rpress rrelease to:row@View "to:row@Large icons" "to:row@Align icons to grid" click \
        "wait:$(d2_set "Align to grid" Medium off on shown)" fsync wshot \
        to:m click "to:row@Power..." click "to:btn@Shut down" click "wait:Power: shutting down (Disk mode)"
else : > "$D2_L5"; fi
D2_O5=$DT_OUT
d2_show "$D2_L5" "$D2_O5" S5
d2_disk "$D2_W/disk.img"
if [ "$D2_OK" -eq 1 ] && d2_order "$D2_L5" "files: desk layout read 4" "Files: desktop: $D2_D read: 3 items (0 shown), the Trash empty" \
       "files: desk view size=0 auto=0 align=0 show=0 free=1" "$(d2_set "Show desktop icons" Medium off off shown)" \
       "files: desk at 0 836,574 20,114 390,321 383,239" "$(d2_set "Align to grid" Medium off on shown)" "files: desk cells 0 62,1,31,30" \
       "files: desk view size=0 auto=0 align=1 show=1 free=0" "Power: shutting down (Disk mode)" &&
   [ "$D2_ON" = "madire-desktop-layout 2|size=medium auto=0 align=1 show=1|836 574 /trash|20 114 Box|428 298 b.txt|428 206 n.txt|" ] &&
   [ "$D2_NEW" -eq 0 ] && [ "$D2_DESK" = "$D2_DWANT" ] && [ "$D2_FRC" -eq 0 ] && [ -z "$D2_FX" ] &&
   d2_all_ws 1 3 1024x768 "$D2_O5" && d2_health "$D2_L5" "$D2_O5"; then
    pass "[1.6] D2: S5: after the restart the settings are read back: no icon shown; shown again, every icon exactly at the free place it had; Align icons to grid on puts each in the cell nearest (62,1,31,30), and the places file on the disk says so (428 298 b.txt, 428 206 n.txt), the files unchanged, e2fsck -fn clean; the three screens pixel for pixel; the lines equal the model's, no panic"
else
    fail "[1.6] D2: S5: the settings read back: [$D2_ON] .new $D2_NEW e2fsck $D2_FRC $(d2_lines "$D2_L5") $(d2_screens "$D2_O5")"
fi
printf 'madire-desktop-layout 3\nsize=huge theme=light\n20 22 b.txt\n' > "$D2_W/later"
printf 'cd /user/.config/madire\nrm desktop-layout\nwrite %s desktop-layout\n' "$D2_W/later" > "$D2_W/later.cmd"
[ "$D2_OK" -eq 1 ] && disk_image extract "$D2_W/disk.img" "$D2_W/part6.img" > /dev/null 2>&1 &&
    LC_ALL=C "$(disk_tool debugfs)" -w -f "$D2_W/later.cmd" "$D2_W/part6.img" > "$D2_W/debugfs.txt" 2>&1 &&
    disk_image mbr "$D2_W/part6.img" "$D2_W/disk6.img" > /dev/null 2>&1 || D2_OK=0
DT_OUT=""; DT_EXITED=no
if [ -n "$D2_ISO" ] && [ "$D2_OK" -eq 1 ]; then
    DT_DISK="$D2_W/disk6.img" desktop_boot_end "$D2_L6" "$D2_ISO" 1024x768 ready rel:-1000,-1000 \
        "wait:$(d2_read 3)" fsync "kseq:ctrl:down,shift:down,4,shift:up,ctrl:up" \
        "wait:$(d2_set "the icons' size" Small off on shown)" fsync \
        to:dspace rpress rrelease "to:row@Sort by" to:row@Name "to:row@Date modified" click \
        "wait:Files: desktop: the icon places not saved (a sort): a later version's file is kept" fsync wshot \
        to:m click "to:row@Power..." click "to:btn@Shut down" click "wait:Power: shutting down (Disk mode)"
else : > "$D2_L6"; fi
D2_O6=$DT_OUT
d2_show "$D2_L6" "$D2_O6" S6
d2_disk "$D2_W/disk6.img"
if [ "$D2_OK" -eq 1 ] && d2_order "$D2_L6" "Files: desktop: the icon places file was refused (a later version): the icons arranged" \
       "$(d2_set "the icons' size" Small off on shown)" "Files: desktop: the icon places not saved (the icons' size): a later version's file is kept" \
       "files: desk view size=2 auto=0 align=1 show=1 free=0" "desktop: menu Sort by: Date modified chosen" \
       "Files: desktop: icons sorted by date: 2 moved; no file touched" \
       "Files: desktop: the icon places not saved (a sort): a later version's file is kept" "files: desk cells 0 0,1,3,2" "Power: shutting down (Disk mode)" &&
   [ "$D2_ON" = "madire-desktop-layout 3|size=huge theme=light|20 22 b.txt|" ] &&
   [ "$D2_NEW" -eq 0 ] && [ "$D2_DESK" = "$D2_DWANT" ] && [ "$D2_FRC" -eq 0 ] && [ -z "$D2_FX" ] &&
   d2_ws 1 1024x768 "$D2_O6" && d2_health "$D2_L6" "$D2_O6"; then
    pass "[1.6] D2: S6: a places file of a later version (3, with settings this Madire doesn't know) is refused and the icons arranged; Small icons and Sort by, Date modified (n.txt, the newer, before b.txt) work for this boot and the log says they are not saved; after Shut down the file on the disk is unchanged, e2fsck -fn clean; the screen pixel for pixel; the lines equal the model's, no panic"
else
    fail "[1.6] D2: S6: a later version's places file: [$D2_ON] .new $D2_NEW e2fsck $D2_FRC $(d2_lines "$D2_L6") $(d2_screens "$D2_O6")"
fi
echo "      [1.6] D2: the sessions: $(( $(date +%s) - D2_T0 )) s (report only)"

# ---- 1.6a S4b (docs/plans/1.6.md R-21 to R-23; the S4b pre-code report, the owner's GO of 1 Jan 2027) ----

section "[1.6] S4b: the Light theme: 25 scenes against tests/desktop_ref.py; the Design Guide's section 19; their contrast"
# build/desktopdump draws a scene named <scene>_light with the kernel's
# toolkit and the Light palette; desktop_ref.py draws the same from the
# Design Guide's section 19. Two modes, one of each pixel format. Each
# scene's colour pairs go to a file of its own, so that four scenes are
# drawn at a time (the background records none: as in Dark, its logo is
# more colours than the trace holds). --light: section 19's tables and
# wallpaper stops against tokens_light.h, ui_theme.c, wallpaper_core.c and
# make-wallpaper.py. --contrast-light: every recorded pair, and every
# passing row of section 12, computed in Light against its rule.
S4BS_T0=$(date +%s)
S4B_REF=$(dirname "$0")/desktop_ref.py
S4B_W=$OUT/s4b
S4B_SCENES="taskglass_subtle taskglass_medium taskglass_strong taskpins files files_grid files_cut files_thispc files_more viewer_sel textfield windows console menu_key dialog_key submenu_view panel_pins panel_search appgrid appgrid_key desk_selected desk_drop desk_rename desk_icons background"
rm -rf "$S4B_W"
mkdir -p "$S4B_W"
# s4b_scene <W> <H> <bytes per pixel> <scene>: the C and Python renderings,
# compared; the result in <scene>-<W>.txt (run in the background).
s4b_scene() {
    local b=$S4B_W/$4-$1 pairs=(env "DESKTOP_PAIRS=$S4B_W/$4-$1.pairs")
    [ "$4" = background ] && pairs=(env -u DESKTOP_PAIRS)
    {
        "${pairs[@]}" "$OUT/desktopdump" "$1" "$2" "$3" "$4_light" "$b-c.ppm"
        python3 "$S4B_REF" "$1" "$2" "$4_light" "$b-py.ppm"
        if [ -s "$b-c.ppm" ] && [ "$(stat -c %s "$b-c.ppm")" -gt 100 ] && cmp -s "$b-c.ppm" "$b-py.ppm"; then
            echo "RESULT same"
        else
            echo "RESULT differ"
        fi
    } > "$b.txt" 2>&1
}
for mode in "1024 768 4" "800 600 3"; do
    for scene in $S4B_SCENES; do
        while [ "$(jobs -rp | wc -l)" -ge 4 ]; do wait -n; done
        # shellcheck disable=SC2086
        s4b_scene $mode "$scene" &
    done
done
wait
for scene in $S4B_SCENES; do
    if [ "$(cat "$S4B_W/$scene-1024.txt" "$S4B_W/$scene-800.txt" 2>/dev/null | grep -cx "RESULT same")" -eq 2 ]; then
        pass "[1.6] S4b: the scene $scene in Light at 1024x768x32 and 800x600x24 equals tests/desktop_ref.py's rendering pixel for pixel"
    else
        fail "[1.6] S4b: the scene $scene in Light: $(cat "$S4B_W/$scene-1024.txt" "$S4B_W/$scene-800.txt" 2>&1 | tr '\n' ' ' | cut -c1-600)"
    fi
done
S4B_LIGHT=$(python3 "$S4B_REF" --light 2>&1)
printf '%s\n' "$S4B_LIGHT" | sed 's/^/      /'
if [ "$(printf '%s\n' "$S4B_LIGHT" | tail -n 1)" = "LIGHT result: PASS" ] &&
   grep -qxF "LIGHT section 19: 41 tokens, 9 amounts, 3 wallpaper stops" <<< "$S4B_LIGHT"; then
    pass "[1.6] S4b: the Design Guide's section 19 equals the code: its 41 Light colours tokens_light.h's, its 9 amounts both palettes' in ui_theme.c, its wallpaper stops wallpaper_core.c's and make-wallpaper.py's"
else
    fail "[1.6] S4b: section 19 and the code differ: $(grep -E '^LIGHT (FAIL|section|result)' <<< "$S4B_LIGHT" | tr '\n' ' ' | cut -c1-800)"
fi
cat "$S4B_W"/*.pairs > "$S4B_W/all-pairs.txt" 2>/dev/null
S4B_CON=$(python3 "$S4B_REF" --contrast-light "$S4B_W/all-pairs.txt" 2>&1)
printf '%s\n' "$S4B_CON" | grep -vE '^CONTRAST pass (text|icon|state) ' | cut -c1-260 | sed 's/^/      /'
if [ "$(printf '%s\n' "$S4B_CON" | tail -n 1)" = "CONTRAST result: PASS" ] &&
   grep -qE '^CONTRAST tables: .*; [1-9][0-9]* distinct pairs from 24 scenes ' <<< "$S4B_CON" &&
   grep -qE '^CONTRAST light rows: 1[0-9][0-9] pairs of section 12 computed in Light, 0 failures; ' <<< "$S4B_CON"; then
    pass "[1.6] S4b: contrast in Light: every colour pair the 24 scenes draw, and every passing pair of the Design Guide's section 12, is at least 4.5:1 for text and 3:1 for icons and controls, computed from tokens_light.h ($(grep '^CONTRAST light rows:' <<< "$S4B_CON" | cut -d: -f2-))"
else
    fail "[1.6] S4b: contrast in Light: $(grep -E 'FAIL|^CONTRAST (tables|result|light rows)' <<< "$S4B_CON" | tr '\n' ' ' | cut -c1-900)"
fi
echo "      [1.6] S4b: the static section: $(( $(date +%s) - S4BS_T0 )) s (report only)"

# ---- 1.6a S4c-1 (docs/plans/1.6.md R-25) ----

section "[1.6] S4c: the desktop's box-selection band on the bare wallpaper, both themes"
# desktop_ref.py --band: the colour its desk_draw gives the band (the same
# constant) against every colour of the rendered wallpaper above the
# taskbar. Ten lines must say pass: two themes, five modes. That the kernel
# draws the band in that colour: in Dark part 8's scene desk_band, in both
# themes the unit suite ui_contrast (test_band_bare, the real ui_desk_draw).
S4C_BAND=$(python3 "$S4B_REF" --band 800 600 1024 768 1280 800 1920 1080 2560 1440 2>&1)
printf '%s\n' "$S4C_BAND" | sed 's/^/      /'
if [ "$(printf '%s\n' "$S4C_BAND" | tail -n 1)" = "BAND result: PASS" ] &&
   [ "$(grep -cE '^BAND pass Dark [0-9]+x[0-9]+: [1-9][0-9]* colours: ' <<< "$S4C_BAND")" -eq 5 ] &&
   [ "$(grep -cE '^BAND pass Light [0-9]+x[0-9]+: [1-9][0-9]* colours: ' <<< "$S4C_BAND")" -eq 5 ]; then
    pass "[1.6] S4c: the desktop's box-selection band is at least 3:1 against every colour of the bare wallpaper above the taskbar, in Dark and in Light, in five modes"
else
    fail "[1.6] S4c: the box-selection band on the bare wallpaper: $(grep -vE '^BAND pass' <<< "$S4C_BAND" | tr '\n' ' ' | cut -c1-800)"
fi

section "[1.6] S4b: the theme in the real kernel: theme=light (session T1), the Console's theme command at 800x600x24 (T2), theme=light ignored on a normal boot (T3); no desktop (T4); open and closed windows (T5); no background cache and no surfaces (T6)"
# T1: test=desktop theme=light: the desktop's very first frame is Light;
# then the Console ("theme" answers Light), Files, the M panel, the App
# grid, the desktop's menu and the power dialog, each screen pixel for
# pixel. T2: a normal test boot, Dark: with the Console on top of About and
# Files minimised, "theme light" answers, then the desktop changes (the
# change is the desktop's own, between two frames, never the command's);
# Files, minimised while it changed, comes back in Light; "theme light"
# again changes nothing; "theme dark" gives back the first screen, byte for
# byte (wsame: screen against screen, the clock held by test=desktop's
# boot); 20 more changes leave every memory figure as it was and the same
# screen; a change while the Console window is dragged ("clear" typed after
# it keeps the burst going past the change; the log's order shows it). T3:
# the default path with theme=light on the command line: ignored (a test
# option): the splash and the desktop's first frame as always. T5 (the
# review's LOW 1 and mutation m7): a change with Files open behind the
# Console, and with About and the Text Viewer closed after they were drawn
# in Dark; each screen whole in Light, the two opened again too. T6 (the
# review's LOW 2): the same command with no background cache and no window
# surface (desktopnocache desktopnosurface), to Light and back.
S4B_T0=$(date +%s)
S4B_L1=$OUT/serial-s4b-1.log
S4B_L2=$OUT/serial-s4b-2.log
S4B_L3=$OUT/serial-s4b-3.log
S4B_SHV=$(nm "$OUT/madire.elf" | awk '$3 == "vga_shadow" { print $1 }')
S4B_SHP=$(printf '0x%x' $(( 0x${S4B_SHV:-0} - 0xffffffff80000000 )))
S4B_SET="Theme: Light (until the computer restarts)."
# s4b_show <log> <output> <session>: the lines the checks read, into the job's log.
s4b_show() {
    grep -E "^(Desktop: (theme|shown on)|Theme: |theme: |madire> theme|Free pages|Splash: )" "$1" | head -n 60 | cut -c1-200 | sed 's/^/      /'
    grep -E "^(SCREEN|SPLASHSCREEN|WSCREEN|WSAME|WAIT|EVENTS|MENUS|PACKETS|DRAG|qmp_desktop)" <<< "$2" | cut -c1-200 | sed "s/^/      $3: /"
}
s4b_bad() { grep -E '^(SCREEN .* differ=-?[1-9]|WSCREEN .* differ=-?[1-9]|WSAME|WAIT|EVENTS|MENUS|PACKETS|qmp_desktop)' <<< "$1" | cut -c1-220 | tr '\n' ' '; }
desktop_iso "s4blight" "test=desktop theme=light livehome desktoplog mouselog" ""
DT_OUT=""
if [ -n "$DT_ISO" ]; then
    DT_UNTIL="" desktop_boot "$S4B_L1" "$DT_ISO" 1024x768 screen rel:-1000,-1000 "type:{ctrl+alt+t}" \
        "type:theme{ret}" "wait:Theme: Light." fsync wshot "kseq:meta_l:down,e,meta_l:up" fsync wshot \
        to:m click fsync wshot "kseq:esc" \
        to:apps click "wait:desktop: App grid opened by the mouse, 4 apps, 6 x 4 a page" fsync wshot "kseq:esc" \
        to:dspace rpress rrelease fsync wshot "kseq:esc" \
        to:m click "to:row@Power..." click fsync wshot "kseq:esc" --shadow "$S4B_SHP"
else : > "$S4B_L1"; fi
S4B_O1=$DT_OUT
s4b_show "$S4B_L1" "$S4B_O1" T1
if [ "$(grep -c '^Desktop: theme ' "$S4B_L1")" -eq 1 ] &&
   awk '/^Desktop: theme Light \(test option\)$/ { t = NR } /^Desktop: shown on 1024x768x32 / { s = NR } /^display: frame / && !f { f = NR }
        END { exit !(t && s && f && t < s && s < f) }' "$S4B_L1" &&
   grep -qE "^SCREEN 1 size=1024x768 differ=0 " <<< "$S4B_O1"; then
    pass "[1.6] S4b: T1: theme=light on a test=desktop boot: the desktop's very first frame is Light (the line before Desktop: shown, once) and equals the reference pixel for pixel"
else
    fail "[1.6] S4b: T1: the first frame with theme=light: $(grep -E '^Desktop: (theme|shown)' "$S4B_L1" | tr '\n' ' ') $(grep -E '^(SCREEN|MARKER|qmp_desktop)' <<< "$S4B_O1" | tr '\n' ' ')"
fi
if d2_order "$S4B_L1" "madire> theme" "Theme: Light." && d2_all_ws 1 6 1024x768 "$S4B_O1" && d2_health "$S4B_L1" "$S4B_O1"; then
    pass "[1.6] S4b: T1: in Light the Console window (its text area dark, its title bar Light; theme answers Theme: Light.), Files, the M panel, the App grid, the desktop's menu and the power dialog: six screens pixel for pixel; the window and menu lines as in the model, no panic"
else
    fail "[1.6] S4b: T1: the Light desktop: $(grep -E '^(Theme|theme): ' "$S4B_L1" | tr '\n' ' ') $(s4b_bad "$S4B_O1")"
fi
desktop_iso "s4bcmd" "test=desktop desktopabout livehome desktoplog mouselog" "resolution: 800x600x24"
S4B_TEN=()
for _ in 1 2 3 4 5 6 7 8 9 10; do
    S4B_TEN+=("type:theme light{ret}" "wait:Desktop: theme Light" "type:theme dark{ret}" "wait:Desktop: theme Dark")
done
DT_OUT=""
if [ -n "$DT_ISO" ]; then
    DT_UNTIL="" desktop_boot "$S4B_L2" "$DT_ISO" 800x600 ready rel:-1000,-1000 "type:{ctrl+alt+t}" \
        "kseq:meta_l:down,e,meta_l:up" fsync to:min@Files click "type:theme{ret}" "wait:Theme: Dark." "type:clear{ret}" fsync wshot \
        "type:theme light{ret}" "wait:Desktop: theme Light" "type:clear{ret}" fsync wshot \
        to:task@Files click fsync wshot to:min@Files click \
        "type:theme light{ret}" "wait:$S4B_SET" "type:theme dark{ret}" "wait:Desktop: theme Dark" "type:clear{ret}" fsync wshot wsame:1 \
        "type:mem{ret}" fsync "type:mem{ret}" fsync "${S4B_TEN[@]}" "type:mem{ret}" fsync "type:clear{ret}" fsync wshot wsame:1 \
        to:title@Console "dragburst:80:theme light{ret}clear{ret}" "wait:Desktop: theme Light" fsync wshot \
        --about --shadow "$S4B_SHP"
else : > "$S4B_L2"; fi
S4B_O2=$DT_OUT
s4b_show "$S4B_L2" "$S4B_O2" T2
if d2_order "$S4B_L2" "madire> theme" "Theme: Dark." "madire> theme light" "$S4B_SET" "Desktop: theme Light" &&
   ! awk -v s="$S4B_SET" '$0 == s { exit } { print }' "$S4B_L2" | grep -q "^Desktop: theme" &&
   d2_all_ws 1 2 800x600 "$S4B_O2"; then
    pass "[1.6] S4b: T2: every boot starts Dark (theme answers Theme: Dark.); theme light answers, then the desktop itself changes, between two frames; the whole screen (the wallpaper, the taskbar, the Console on top of About) before and after, pixel for pixel at 800x600x24"
else
    fail "[1.6] S4b: T2: theme light: $(grep -E '^(Theme: |theme: |Desktop: theme)' "$S4B_L2" | head -n 6 | tr '\n' ' ') $(s4b_bad "$S4B_O2")"
fi
if d2_order "$S4B_L2" "Desktop: theme Light" "desktop: restore Files" && d2_ws 3 800x600 "$S4B_O2"; then
    pass "[1.6] S4b: T2: a window minimised while the theme changed (Files) comes back in Light: the screen pixel for pixel"
elif d2_ws 3 800x600 "$S4B_O2"; then
    fail "[1.6] S4b: T2: Files was not restored after the change: $(grep -E '^desktop: (restore|minimise)' "$S4B_L2" | tr '\n' ' ')"
else
    fail "[1.6] S4b: T2: a window minimised while the theme changed: $(s4b_bad "$S4B_O2")"
fi
if [ "$(grep -xF -c "$S4B_SET" "$S4B_L2")" -eq 13 ] && [ "$(grep -xc 'Desktop: theme Light' "$S4B_L2")" -eq 12 ] &&
   d2_ws 4 800x600 "$S4B_O2" && grep -qx "WSAME 1 4 same=yes" <<< "$S4B_O2"; then
    pass "[1.6] S4b: T2: theme light given twice changes the desktop once; theme dark gives back exactly the first screen, byte for byte"
else
    fail "[1.6] S4b: T2: back to Dark: $(grep -xF -c "$S4B_SET" "$S4B_L2") answers (13 expected), $(grep -xc 'Desktop: theme Light' "$S4B_L2") changes to Light (12 expected) $(s4b_bad "$S4B_O2")"
fi
# s4b_mem <n>: the n-th "mem" of T2, without the stack's peak (a maximum, not memory in use).
s4b_mem() {
    awk -v n="$1" '/^(madire> |Desktop: |console: )/ { on = 0 } $0 == "madire> mem" { k++; on = k == n; next }
                   on && !/^Kernel stack: / && !/^uptime: / && !/^key: / && !/^(desktop|display|mouse|files): / { print }' "$S4B_L2"
}
if [ -n "$(s4b_mem 3)" ] && grep -q "^Free pages (now):" <<< "$(s4b_mem 3)" && [ "$(s4b_mem 2)" = "$(s4b_mem 3)" ] &&
   [ "$(grep -xc 'Desktop: theme Dark' "$S4B_L2")" -eq 11 ] && d2_ws 5 800x600 "$S4B_O2" && grep -qx "WSAME 1 5 same=yes" <<< "$S4B_O2"; then
    pass "[1.6] S4b: T2: 20 more changes: every figure of mem (free pages, page tables, heap) as before them ($(s4b_mem 3 | grep '^Free pages' | tr -s ' ')), and the first screen again, byte for byte"
else
    fail "[1.6] S4b: T2: 20 changes: $(grep -xc 'Desktop: theme Dark' "$S4B_L2") to Dark (11 expected); mem before/after: $(diff <(s4b_mem 2) <(s4b_mem 3) | tr '\n' ' ') $(s4b_bad "$S4B_O2")"
fi
# The change inside the drag: after its pointer line, before its end line.
if awk '/^desktop: pointer move at / { p = NR } /^Desktop: theme Light$/ { t = NR } /^desktop: drag Console to / { d = NR }
        END { exit !(p && p < t && t < d) }' "$S4B_L2" &&
   d2_ws 6 800x600 "$S4B_O2" && grep -qE "^DRAGBURST sent=80 exact=80 " <<< "$S4B_O2" && d2_health "$S4B_L2" "$S4B_O2"; then
    pass "[1.6] S4b: T2: the theme changes to Light while the Console window is dragged (logged between the drag's start and its end): every move exact, the screen after it pixel for pixel; the window and menu lines as in the model, no panic"
else
    fail "[1.6] S4b: T2: a change during a drag: $(grep '^DRAG' <<< "$S4B_O2" | tr '\n' ' ') $(s4b_bad "$S4B_O2")"
fi
desktop_iso "s4bnormal" "still theme=light desktoplog mouselog" ""
DT_OUT=""
if [ -n "$DT_ISO" ]; then
    DT_UNTIL="" desktop_boot "$S4B_L3" "$DT_ISO" 1024x768 splash screen windowed "type:{ctrl+alt+t}" "type:theme{ret}" \
        "wait:Theme: Dark." fsync wshot --shadow "$S4B_SHP"
else : > "$S4B_L3"; fi
S4B_O3=$DT_OUT
s4b_show "$S4B_L3" "$S4B_O3" T3
if grep -qE "^SPLASHSCREEN size=1024x768 held=yes differ=0 " <<< "$S4B_O3" && grep -qE "^SCREEN 1 size=1024x768 differ=0 " <<< "$S4B_O3" &&
   grep -qE "^Desktop: shown on 1024x768x32 .*\(the default path, 1\.3 stage 8\)$" "$S4B_L3" && ! grep -q "^Desktop: theme" "$S4B_L3" &&
   d2_order "$S4B_L3" "madire> theme" "Theme: Dark." && d2_ws 1 1024x768 "$S4B_O3" && ! grep -qE "PANIC|FAILED" "$S4B_L3"; then
    pass "[1.6] S4b: T3: theme=light on a normal boot is ignored (a test option): the splash equals make-wallpaper.py's rendering, the desktop starts Dark, theme answers Theme: Dark.; the screens pixel for pixel"
else
    fail "[1.6] S4b: T3: a normal boot with theme=light: $(grep -E '^(Theme: |Desktop: (theme|shown))' "$S4B_L3" | tr '\n' ' ') $(grep -E '^SPLASHSCREEN' <<< "$S4B_O3" | cut -c1-160) $(s4b_bad "$S4B_O3")"
fi
# T4: a text boot (-kernel, no framebuffer, so no desktop): nothing to
# change. "x" and Enter open the console first (the first key is not typed).
LOG=$OUT/serial-s4b-4.log
boot_text "$LOG" 90 "System ready." "x{ret}theme light{ret}theme{ret}echo end-of-theme{ret}" 0.03 $'\nend-of-theme\n' -kernel "$KERNEL"
expect_lines "$LOG" "[1.6] S4b: T4: without a desktop (a text boot) theme light changes nothing and says so; theme still answers Dark" \
    "^madire> theme light$" "^theme: the desktop is not shown; nothing changed\.$" "^madire> theme$" "^Theme: Dark\.$"
S4B_L5=$OUT/serial-s4b-5.log
S4B_L6=$OUT/serial-s4b-6.log
desktop_iso "s4bwindows" "test=desktop desktopabout livehome desktoplog mouselog" ""
printf 'hello\n' > "$OUT/s4b-n.txt"     # the file the Text Viewer shows, for the model
DT_OUT=""
if [ -n "$DT_ISO" ]; then
    DT_UNTIL="" desktop_boot "$S4B_L5" "$DT_ISO" 1024x768 ready rel:-1000,-1000 "type:{ctrl+alt+t}" \
        "type:echo hello > /home/user/Documents/n.txt{ret}{wait:1}" "kseq:meta_l:down,e,meta_l:up" fsync \
        to:fitem@1 dclick "wait:Files: read /home/user/Documents: 1 entries in 1 holds of at most 16, 1 shown" fsync \
        to:fitem@0 dclick vopen:n.txt fsync "to:close@Text Viewer" click fsync to:task@About click esc \
        to:task@Console click "type:theme light{ret}" "wait:Desktop: theme Light" "type:clear{ret}" fsync wshot \
        to:task@Files click fsync to:fitem@0 dclick vopen:n.txt fsync wshot \
        to:m click "to:row@About" click fsync wshot --about --viewerfile "$OUT/s4b-n.txt" --shadow "$S4B_SHP"
else : > "$S4B_L5"; fi
S4B_O5=$DT_OUT
s4b_show "$S4B_L5" "$S4B_O5" T5
if d2_order "$S4B_L5" "desktop: close Text Viewer (the close button)" "desktop: close About (Esc)" "Desktop: theme Light" &&
   [ "$(grep -c '^Desktop: theme' "$S4B_L5")" -eq 1 ] && d2_all_ws 1 3 1024x768 "$S4B_O5" && d2_health "$S4B_L5" "$S4B_O5"; then
    pass "[1.6] S4b: T5: a change with Files open behind the Console: all of it Light at once; the Text Viewer and About, drawn in Dark and closed before the change, are Light when opened again: three screens pixel for pixel; the lines as in the model, no panic"
else
    fail "[1.6] S4b: T5: open and closed windows: $(grep -E '^(desktop: (open|close) |Desktop: theme)' "$S4B_L5" | tr '\n' ' ') $(s4b_bad "$S4B_O5")"
fi
desktop_iso "s4bplain" "test=desktop desktopabout desktopnocache desktopnosurface livehome desktoplog mouselog" ""
DT_OUT=""
if [ -n "$DT_ISO" ]; then
    DT_UNTIL="" desktop_boot "$S4B_L6" "$DT_ISO" 1024x768 ready rel:-1000,-1000 "type:{ctrl+alt+t}" \
        "kseq:meta_l:down,e,meta_l:up" fsync to:task@Console click \
        "type:theme light{ret}" "wait:Desktop: theme Light" "type:clear{ret}" fsync wshot \
        "type:theme dark{ret}" "wait:Desktop: theme Dark" "type:clear{ret}" fsync wshot --about --shadow "$S4B_SHP"
else : > "$S4B_L6"; fi
S4B_O6=$DT_OUT
s4b_show "$S4B_L6" "$S4B_O6" T6
if grep -qxF "Desktop: background not cached (test option desktopnocache): drawn per damaged rectangle" "$S4B_L6" &&
   [ "$(grep -cE '^Desktop: window (Console|Files|About) drawn on exposure \(test option desktopnosurface\)$' "$S4B_L6")" -eq 3 ] &&
   d2_order "$S4B_L6" "Desktop: theme Light" "Desktop: theme Dark" &&
   d2_all_ws 1 2 1024x768 "$S4B_O6" && d2_health "$S4B_L6" "$S4B_O6"; then
    pass "[1.6] S4b: T6: with no background cache and no window surface (desktopnocache desktopnosurface) theme light and theme dark change the whole desktop all the same: both screens (the Console on top of Files and About) pixel for pixel, no panic"
else
    fail "[1.6] S4b: T6: no cache and no surfaces: $(grep -E '^Desktop: (theme|window|background)' "$S4B_L6" | cut -c1-120 | tr '\n' ' ') $(s4b_bad "$S4B_O6")"
fi
echo "      [1.6] S4b: the sessions: $(( $(date +%s) - S4B_T0 )) s (report only)"

# ---- 1.6a S4c-2 (docs/plans/1.6.md R-24 to R-27, C4; the owner's GO of 1 Jan 2027) ----

# Its 17 scenes and their contrast are at the end of part static (for this
# part's time: docs/plans/1.6.md, section H3, "S4c after its pre-code report").
S4C_W=$OUT/s4c
rm -rf "$S4C_W"
mkdir -p "$S4C_W"

section "[1.6] S4c: Settings in the real kernel: kept across a restart (session U1, U2); every control by the pointer (U3); the theme command and the View menu agree with it, at 800x600 with no cache and no surfaces (U4); damaged files (U5); a later version's file, an icon places file too big to copy (U6, U7); /home read-only (U8); turned off and restarted while saves wait (U9 to U12), a copy runs (U13, U14), a stop never ends (U15) or a program writes the icon places' file (U16)"
# U1 (Disk mode, no settings file yet, the keyboard only): Super+I, then
# Tab, the arrows and Enter: Light, Orange, Strong, Ocean, Small icons and
# Auto arrange, each saved at once; Align to grid, greyed then, is skipped
# by Tab; Super+I with the power dialog open does nothing; Shut down. U2
# (the same disk): the very first frame is already right; the theme command
# saves too; on the disk then the one change, the icon places' file as U1
# left it. U3 (Live mode, the pointer; Files open behind): every page and
# kind of control, the whole screen after each, the window minimised,
# raised, made larger, maximised and closed, opened by the M panel's tile,
# the App grid and Super+I. U4: a change made elsewhere shows in the open
# window at once. U5: both files damaged: the defaults; a change of a
# setting writes the settings file only; the first icon moved copies the
# damaged icon places file, byte for byte, before it is replaced. U6: a
# later version's settings file is never written over; an icon places file
# over its limit (40,000 bytes) is not copied and not replaced, and the
# message says what to do: the file moved away at the Console, the next
# move of an icon is saved. U7 (the same disk): the place comes back and no
# message appears. U8: a disk mounted read-only: the note, nothing saved.
# U9 to U16: Madire turned off and restarted while saves wait, a file action
# runs or a program has the icon places' file open (below).
S4C_T0=$(date +%s)
S4C_CONF=/home/user/.config/madire
S4C_SAVED="settings: saved"
S4C_LAYNO="Files: desktop: the icon places not saved"
s4c_log() { printf '%s/serial-s4c-%s.log' "$OUT" "$1"; }
# s4c_show <log> <output> <session>: the lines the checks read, into the job's log.
s4c_show() {
    grep -E "^(settings: |Desktop: (theme|accent|background|glass|shown|text|the M menu)|Theme: |Files: desktop: |files: (dialog|desk (cells|layout))|desktop: shortcut|Power: )" "$1" |
        head -n 90 | cut -c1-200 | sed 's/^/      /'
    grep -E "^(SCREEN|WSCREEN|WSAME|WAIT|EVENTS|MENUS|PACKETS|RESIZE|qmp_desktop)" <<< "$2" | cut -c1-200 | sed "s/^/      $3: /"
}
s4c_lines() { grep -E "^(settings: [^s]|settings: saved|Desktop: (theme|accent|background|glass)|files: dialog text|Files: desktop: the (icon places|damaged))" "$1" | tail -n 14 | cut -c1-170 | tr '\n' ' '; }
# s4c_mk <name> <tree> [KiB]: a partitioned image of the tree.
S4C_OK=1
s4c_mk() {
    disk_mkfs "$S4C_W/$1-fs.img" "${3:-4096}" 1024 256 256 "$2" > "$S4C_W/$1-mkfs.txt" 2>&1 &&
        disk_image mbr "$S4C_W/$1-fs.img" "$S4C_W/$1.img" > /dev/null 2>&1 || S4C_OK=0
}
# s4c_tree <name>: a home with a.txt and b.txt on the Desktop.
s4c_tree() {
    local d
    for d in Desktop Documents Downloads Pictures Music Videos; do mkdir -p "$S4C_W/$1/user/$d"; done
    printf 'alpha\n' > "$S4C_W/$1/user/Desktop/a.txt"
    printf 'beta\n' > "$S4C_W/$1/user/Desktop/b.txt"
}
# s4c_disk <name>: what the disk holds: S4C_SET and S4C_LAY (the files, | for
# a line end), S4C_LS (the folder's names), S4C_DSK (the Desktop's files),
# S4C_FRC and S4C_FX (e2fsck -fn); the partition stays in part.img.
s4c_disk() {
    local p=$S4C_W/part.img fsck
    disk_image extract "$S4C_W/$1.img" "$p" > /dev/null 2>&1 || S4C_OK=0
    S4C_SET=$(disk_debugfs "$p" "cat /user/.config/madire/settings" 2>/dev/null | tr '\n' '|')
    S4C_LAY=$(disk_debugfs "$p" "cat /user/.config/madire/desktop-layout" 2>/dev/null | tr '\n' '|')
    S4C_LS=$(disk_debugfs "$p" "ls -p /user/.config/madire" 2>/dev/null | awk -F/ 'NF >= 7 && $6 != "." && $6 != ".." { print $6 }' | LC_ALL=C sort | tr '\n' ' ')
    S4C_DSK="a.txt=$(disk_debugfs "$p" "cat /user/Desktop/a.txt") b.txt=$(disk_debugfs "$p" "cat /user/Desktop/b.txt")"
    fsck=$(disk_fsck "$p"); S4C_FRC=$?
    S4C_FX=$(grep -vE '^(e2fsck [0-9]+\.[0-9]+.*|Pass [1-5]: .*|madire-test: [0-9]+/[0-9]+ files \(.*\), [0-9]+/[0-9]+ blocks|)$' <<< "$fsck")
    echo "      on disk: [$S4C_LS] settings [$S4C_SET] places [$(cut -c1-300 <<< "$S4C_LAY")] $(tr '\n' ' ' <<< "$S4C_DSK"); e2fsck -fn exit $S4C_FRC${S4C_FX:+: $S4C_FX}"
}
# s4c_sha <path in the partition just read>: the file's SHA-256.
s4c_sha() { disk_debugfs "$S4C_W/part.img" "cat $1" 2>/dev/null | sha256sum | cut -d' ' -f1; }
s4c_clean() { [ "$S4C_OK" -eq 1 ] && [ "$S4C_FRC" -eq 0 ] && [ -z "$S4C_FX" ] && [ "$S4C_DSK" = "a.txt=alpha b.txt=beta" ]; }
S4C_OFF=(to:m click "to:row@Power..." click "to:btn@Shut down" click "wait:Power: shutting down (Disk mode)")
S4C_OPEN="kseq:meta_l:down,i,meta_l:up"
desktop_iso "s4cdisk" "test=desktop desktoplog mouselog" ""
S4C_ISO=$DT_ISO
s4c_tree u1
s4c_mk u1 "$S4C_W/u1"
S4C_L1=$(s4c_log 1)
DT_OUT=""; DT_EXITED=no
if [ -n "$S4C_ISO" ] && [ "$S4C_OK" -eq 1 ]; then
    DT_DISK="$S4C_W/u1.img" desktop_boot_end "$S4C_L1" "$S4C_ISO" 1024x768 ready rel:-1000,-1000 "wait:$(d2_read 2)" fsync \
        "$S4C_OPEN" fsync wshot "kseq:down,ret" fsync "kseq:tab,right,ret" "wait:$S4C_SAVED: the mode: Light, Blue, Wallpaper, Medium" fsync wshot \
        "kseq:tab,right,right,right,right,ret" "wait:$S4C_SAVED: the accent: Light, Orange, Wallpaper, Medium" fsync \
        "kseq:tab,right,ret" "wait:$S4C_SAVED: the glass: Light, Orange, Wallpaper, Strong" fsync wshot \
        "kseq:tab,down,ret" fsync "kseq:tab,right,right,ret" "wait:$S4C_SAVED: the background: Light, Orange, Ocean, Strong" fsync wshot \
        "kseq:tab,down,ret" fsync "kseq:tab,left,ret" "wait:$(d2_set "the icons' size" Small off on shown)" fsync \
        "kseq:tab,ret" "wait:$(d2_set "Auto arrange" Small on on shown)" fsync "kseq:tab" fsync wshot \
        to:m click "to:row@Power..." click "$S4C_OPEN" fsync wshot "kseq:esc" "kseq:esc" fsync wshot "${S4C_OFF[@]}" --diskmode rw
else : > "$S4C_L1"; fi
S4C_O1=$DT_OUT
s4c_show "$S4C_L1" "$S4C_O1" U1
s4c_disk u1
S4C_LAY1=$S4C_LAY
if [ "$(grep -cxF "settings: no settings file; the defaults used" "$S4C_L1")" -eq 1 ] &&
   d2_order "$S4C_L1" "settings: no settings file; the defaults used" "desktop: shortcut Super+I" "$S4C_SAVED: the mode: Light, Blue, Wallpaper, Medium" "Desktop: theme Light" \
       "$S4C_SAVED: the accent: Light, Orange, Wallpaper, Medium" "Desktop: accent Orange" "$S4C_SAVED: the glass: Light, Orange, Wallpaper, Strong" "Desktop: glass Strong (160/256)" \
       "$S4C_SAVED: the background: Light, Orange, Ocean, Strong" "Desktop: background Ocean" "$(d2_set "the icons' size" Small off on shown)" "files: desk view size=2 auto=0 align=1 show=1 free=0" \
       "$(d2_set "Auto arrange" Small on on shown)" "files: desk view size=2 auto=1 align=1 show=1 free=0" &&
   [ "$(grep -c "^$S4C_SAVED: " "$S4C_L1")" -eq 4 ] && d2_all_ws 1 5 1024x768 "$S4C_O1"; then
    pass "[1.6] S4c: U1: with no settings file the defaults; Settings opened by Super+I and used with the keyboard alone (Tab, the arrows, Enter): Light, Orange, Strong glass, the Ocean background, Small icons and Auto arrange change the whole desktop at once, each setting saved once; Tab then skips Align to grid, greyed; five screens pixel for pixel"
else
    fail "[1.6] S4c: U1: the keyboard: $(s4c_lines "$S4C_L1") $(s4b_bad "$S4C_O1")"
fi
if [ "$(grep -cxF "desktop: shortcut Super+I" "$S4C_L1")" -eq 1 ] && d2_all_ws 6 7 1024x768 "$S4C_O1" && d2_health "$S4C_L1" "$S4C_O1" &&
   d2_order "$S4C_L1" "desktop: dialog Power closed (Esc)" "desktop: close Settings (Esc)" && s4c_clean && [ "$S4C_LS" = "desktop-layout settings " ] &&
   [ "$S4C_SET" = "madire-settings 1|mode=light|accent=orange|background=ocean|glass=strong|" ] &&
   grep -q '^madire-desktop-layout 2|size=small auto=1 align=1 show=1|' <<< "$S4C_LAY"; then
    pass "[1.6] S4c: U1: Super+I with the power dialog open does nothing; Esc closes the dialog, then Settings; after Shut down the disk holds the settings file (its five lines) and the icon choices in desktop-layout, no .new left, the user's files unchanged, e2fsck -fn clean; the lines equal the model's, no panic"
else
    fail "[1.6] S4c: U1: the dialog and the disk: [$S4C_LS] [$S4C_SET] [$S4C_LAY] e2fsck $S4C_FRC $S4C_FX $(grep -E '^desktop: (shortcut|dialog|close)' "$S4C_L1" | tr '\n' ' ') $(s4b_bad "$S4C_O1")"
fi
S4C_L2=$(s4c_log 2)
DT_OUT=""; DT_EXITED=no
if [ -n "$S4C_ISO" ] && [ "$S4C_OK" -eq 1 ]; then
    DT_DISK="$S4C_W/u1.img" desktop_boot_end "$S4C_L2" "$S4C_ISO" 1024x768 screen rel:-1000,-1000 "wait:$(d2_read 2)" fsync wshot \
        "$S4C_OPEN" fsync to:set@nav-Colours click fsync wshot to:close@Settings click \
        "type:{ctrl+alt+t}" "type:theme dark{ret}" "wait:$S4C_SAVED: the theme command: Dark, Orange, Ocean, Strong" "type:clear{ret}" fsync wshot \
        "${S4C_OFF[@]}" --shadow "$S4B_SHP"
else : > "$S4C_L2"; fi
S4C_O2=$DT_OUT
s4c_show "$S4C_L2" "$S4C_O2" U2
s4c_disk u1
if awk '/^settings: read from .*\/settings: Light, Orange, Ocean, Strong$/ { r = NR } /^Desktop: theme Light \(saved\)$/ { t = NR } /^Desktop: accent Orange \(saved\)$/ { a = NR }
        /^Desktop: background Ocean \(saved\)$/ { b = NR } /^Desktop: shown on 1024x768x32 / { s = NR } /^display: frame / && !f { f = NR }
        END { exit !(r && t && a && b && s && f && r < t && t < s && a < s && b < s && s < f) }' "$S4C_L2" &&
   grep -qE "^SCREEN 1 size=1024x768 differ=0 " <<< "$S4C_O2" && d2_all_ws 1 2 1024x768 "$S4C_O2"; then
    pass "[1.6] S4c: U2: after the restart the settings are read before the first frame, which is already Light, Orange, on Ocean: never a Dark flash; the icons Small and packed, Settings shows every choice: three screens pixel for pixel"
else
    fail "[1.6] S4c: U2: the restart: $(s4c_lines "$S4C_L2") $(grep -E '^(SCREEN|MARKER)' <<< "$S4C_O2" | cut -c1-200 | tr '\n' ' ') $(s4b_bad "$S4C_O2")"
fi
if d2_order "$S4C_L2" "madire> theme dark" "$S4C_SAVED: the theme command: Dark, Orange, Ocean, Strong" "Theme: Dark." &&
   [ "$(grep -c "^$S4C_SAVED: " "$S4C_L2")" -eq 1 ] && s4c_clean && [ "$S4C_LS" = "desktop-layout settings " ] &&
   [ "$S4C_SET" = "madire-settings 1|mode=dark|accent=orange|background=ocean|glass=strong|" ] && [ -n "$S4C_LAY" ] && [ "$S4C_LAY" = "$S4C_LAY1" ] &&
   d2_ws 3 1024x768 "$S4C_O2" && d2_health "$S4C_L2" "$S4C_O2"; then
    pass "[1.6] S4c: U2: theme dark at the Console answers Theme: Dark. and is saved as Settings' choice is; on the disk only the mode changed, the icon places' file byte for byte as it was; the screen pixel for pixel, the lines equal the model's, e2fsck -fn clean, no panic"
else
    fail "[1.6] S4c: U2: the theme command: $(grep '^Theme: ' "$S4C_L2" | tr '\n' ' ') [$S4C_LS] [$S4C_SET] e2fsck $S4C_FRC $(s4b_bad "$S4C_O2")"
fi
S4C_L3=$(s4c_log 3)
desktop_iso "s4clive" "test=desktop livehome desktoplog mouselog" ""
DT_OUT=""
if [ -n "$DT_ISO" ]; then
    DT_UNTIL="" desktop_boot "$S4C_L3" "$DT_ISO" 1024x768 ready rel:-1000,-1000 "wait:$(d2_read 0)" "kseq:meta_l:down,e,meta_l:up" fsync \
        to:m click "to:row@Settings" click fsync wshot to:set@card-0 click fsync to:set@mode-1 click "wait:Desktop: theme Light" fsync wshot \
        to:set@accent-6 click "wait:Desktop: accent Purple" fsync wshot to:set@glass-0 click "wait:Desktop: glass Subtle (220/256)" fsync wshot \
        to:set@nav-Background click fsync to:set@tile-7 click "wait:Desktop: background Plum" fsync wshot to:set@tile-0 click "wait:Desktop: background Wallpaper" fsync wshot \
        to:set@nav-Desktop click fsync to:set@size-2 click "wait:$(d2_set "the icons' size" Large off on shown)" fsync to:set@auto click "wait:$(d2_set "Auto arrange" Large on on shown)" fsync \
        to:set@align click fsync wshot to:set@show click "wait:$(d2_set "Show desktop icons" Large on on hidden)" fsync wshot \
        to:set@nav-About click fsync to:set@copy click "wait:Desktop: text copied: 100 bytes (the Settings window)" fsync wshot \
        to:min@Settings click fsync "$S4C_OPEN" fsync wshot to:edge-right@Settings resize:60,0 fsync wshot \
        to:max@Settings click fsync wshot to:close@Settings click fsync \
        to:apps click "wait:desktop: App grid opened by the mouse, 4 apps, 6 x 4 a page" to:gitem@Settings click fsync wshot "kseq:esc" fsync wshot
else : > "$S4C_L3"; fi
S4C_O3=$DT_OUT
s4c_show "$S4C_L3" "$S4C_O3" U3
if d2_order "$S4C_L3" "Desktop: the M menu opened Settings" "settings: not saved (the mode): Live mode: kept until the power-off" "Desktop: theme Light" "Desktop: accent Purple" \
       "Desktop: glass Subtle (220/256)" "Desktop: background Plum" "Desktop: background Wallpaper" && d2_all_ws 1 6 1024x768 "$S4C_O3"; then
    pass "[1.6] S4c: U3: in Live mode, opened by the M panel's tile, with Files behind it: Light, Purple, Subtle glass, the Plum background and the wallpaper again, each by a click, change every window and the taskbar at once; the note says changes last until Madire is turned off and nothing is written: six screens pixel for pixel"
else
    fail "[1.6] S4c: U3: the look by the pointer: $(s4c_lines "$S4C_L3") $(s4b_bad "$S4C_O3")"
fi
if d2_order "$S4C_L3" "$(d2_set "the icons' size" Large off on shown)" "files: desk view size=1 auto=0 align=1 show=1 free=0" "$(d2_set "Auto arrange" Large on on shown)" \
       "files: desk view size=1 auto=1 align=1 show=1 free=0" "$(d2_set "Show desktop icons" Large on on hidden)" "files: desk view size=1 auto=1 align=1 show=0 free=0" &&
   ! grep -q '^Files: desktop: Align to grid: ' "$S4C_L3" && grep -qE '^Desktop: text copied: [1-9][0-9]* bytes \(the Settings window\)$' "$S4C_L3" && d2_all_ws 7 9 1024x768 "$S4C_O3"; then
    pass "[1.6] S4c: U3: the Desktop page makes the View menu's own changes: Large icons, Auto arrange, no icons shown; a click on Align to grid, greyed, does nothing; About copies its values: three screens pixel for pixel"
else
    fail "[1.6] S4c: U3: the Desktop and About pages: $(grep -E '^(Files: desktop: .*icons|Desktop: text)' "$S4C_L3" | tr '\n' ' ') $(s4b_bad "$S4C_O3")"
fi
if [ "$(grep -c '^desktop: open Settings ' "$S4C_L3")" -eq 2 ] && ! grep -q "^$S4C_SAVED" "$S4C_L3" && d2_all_ws 10 14 1024x768 "$S4C_O3" && d2_health "$S4C_L3" "$S4C_O3"; then
    pass "[1.6] S4c: U3: minimised, then back by Super+I (one window only), made 60 wider, maximised, closed, and opened again from the App grid, on Home; Esc closes it: five screens pixel for pixel; the lines equal the model's, no panic"
else
    fail "[1.6] S4c: U3: the window: $(grep -E '^desktop: (open|minimise|restore|resize|maximise|close) ' "$S4C_L3" | tr '\n' ' ') $(s4b_bad "$S4C_O3")"
fi
S4C_L4=$(s4c_log 4)
desktop_iso "s4cplain" "test=desktop desktopnocache desktopnosurface livehome desktoplog mouselog" "resolution: 800x600x24"
DT_OUT=""
if [ -n "$DT_ISO" ]; then
    DT_UNTIL="" desktop_boot "$S4C_L4" "$DT_ISO" 800x600 ready rel:-1000,-1000 "wait:$(d2_read 0)" fsync "type:{ctrl+alt+t}" "$S4C_OPEN" fsync \
        to:set@nav-Colours click fsync wshot to:task@Console click "type:theme light{ret}" "wait:Desktop: theme Light" "type:clear{ret}" fsync to:task@Settings click fsync wshot \
        to:set@accent-1 click "wait:Desktop: accent Teal" fsync wshot to:set@nav-Background click fsync to:set@tile-3 click "wait:Desktop: background Pine" fsync wshot \
        to:set@nav-Desktop click fsync to:min@Settings click to:min@Console click fsync \
        "kseq:ctrl:down,shift:down,2,shift:up,ctrl:up" "wait:$(d2_set "the icons' size" Large off on shown)" fsync \
        to:dspace rpress rrelease to:row@View "to:row@Large icons" "to:row@Auto arrange icons" click "wait:$(d2_set "Auto arrange" Large on on shown)" fsync \
        to:task@Settings click fsync wshot --shadow "$S4B_SHP"
else : > "$S4C_L4"; fi
S4C_O4=$DT_OUT
s4c_show "$S4C_L4" "$S4C_O4" U4
if grep -qxF "Desktop: window Settings drawn on exposure (test option desktopnosurface)" "$S4C_L4" &&
   d2_order "$S4C_L4" "Theme: Light (until the computer restarts)." "Desktop: theme Light" "Desktop: accent Teal" "Desktop: background Pine" \
       "$(d2_set "the icons' size" Large off on shown)" "$(d2_set "Auto arrange" Large on on shown)" &&
   d2_all_ws 1 5 800x600 "$S4C_O4" && d2_health "$S4C_L4" "$S4C_O4"; then
    pass "[1.6] S4c: U4: at 800x600x24, with no background cache and no window surfaces: theme light typed at the Console while Settings is open turns its Mode to Light; the size and Auto arrange chosen on the desktop show on its Desktop page; an accent and a background change the whole screen: five screens pixel for pixel; the lines equal the model's, no panic"
else
    fail "[1.6] S4c: U4: changes made elsewhere: $(grep -E '^(Theme: |Desktop: (theme|accent|window Settings|background [A-Z])|Files: desktop: .*icons)' "$S4C_L4" | cut -c1-120 | tr '\n' ' ') $(s4b_bad "$S4C_O4")"
fi
# U5: the damaged icon places file holds a good place for a.txt, then a bad
# line; an older copy and a settings.new cut short lie beside it.
s4c_tree u5
mkdir -p "$S4C_W/u5/user/.config/madire"
printf 'madire-settings 1\nmode=light\naccent=pink\nbackground=ocean\nglass=strong\n' > "$S4C_W/u5/user/.config/madire/settings"
printf 'madire-settings 1\nmode=li' > "$S4C_W/u5/user/.config/madire/settings.new"
printf 'madire-desktop-layout 2\nsize=medium auto=0 align=1 show=1\n326 206 a.txt\n20 b.txt\n' > "$S4C_W/u5/user/.config/madire/desktop-layout"
printf 'an older copy\n' > "$S4C_W/u5/user/.config/madire/desktop-layout.damaged"
S4C_SHA5=$(sha256sum < "$S4C_W/u5/user/.config/madire/desktop-layout" | cut -d' ' -f1)
S4C_N5=$(stat -c %s "$S4C_W/u5/user/.config/madire/desktop-layout")
s4c_mk u5 "$S4C_W/u5"
S4C_L5=$(s4c_log 5)
# A test boot's glass=subtle is on the screen, and never in the file.
desktop_iso "s4cglass" "test=desktop desktoplog mouselog glass=subtle" ""
S4C_ISO5=$DT_ISO
DT_OUT=""; DT_EXITED=no
if [ -n "$S4C_ISO5" ] && [ "$S4C_OK" -eq 1 ]; then
    DT_DISK="$S4C_W/u5.img" desktop_boot_end "$S4C_L5" "$S4C_ISO5" 1024x768 screen rel:-1000,-1000 "wait:$(d2_read 2)" fsync \
        "$S4C_OPEN" fsync to:set@nav-Colours click fsync to:set@accent-2 click "wait:$S4C_SAVED: the accent: Dark, Green, Wallpaper, Medium" fsync wshot \
        to:close@Settings click fsync to:dicon@1 press to:dcell@8,2 release "wait:$D2_SAVED (a move): 3 places, 98 bytes" fsync wshot \
        to:dicon@2 press to:dcell@8,3 release "wait:$D2_SAVED (a move): 3 places, 99 bytes" fsync "${S4C_OFF[@]}"
else : > "$S4C_L5"; fi
S4C_O5=$DT_OUT
s4c_show "$S4C_L5" "$S4C_O5" U5
s4c_disk u5
if grep -qxF "settings: $S4C_CONF/settings ignored (a wrong value); the defaults used" "$S4C_L5" && ! grep -qE '^Desktop: (theme|accent .*saved|background [A-Z])' "$S4C_L5" &&
   grep -qE "^SCREEN 1 size=1024x768 differ=0 " <<< "$S4C_O5" && grep -qxF "Desktop: glass Subtle (220/256)" "$S4C_L5" &&
   d2_order "$S4C_L5" "$S4C_SAVED: the accent: Dark, Green, Wallpaper, Medium" "Desktop: accent Green" &&
   ! awk -v m="$S4C_SAVED: the accent: Dark, Green, Wallpaper, Medium" '{ l = l "\n" $0 } $0 == m { print l; exit }' "$S4C_L5" | grep -qE '^Files: desktop: the (icon places (saved|not saved)|damaged)' &&
   [ "$S4C_SET" = "madire-settings 1|mode=dark|accent=green|background=wallpaper|glass=medium|" ] && d2_ws 1 1024x768 "$S4C_O5"; then
    pass "[1.6] S4c: U5: a damaged settings file (a colour that is not in the list) is ignored whole: the defaults, the first frame too, the file left alone until a setting changes, then replaced by a good one; the test boot's glass=subtle is shown but not saved; the settings' save never touches the icon places' file; two screens pixel for pixel"
else
    fail "[1.6] S4c: U5: a damaged settings file: $(s4c_lines "$S4C_L5") [$S4C_SET] $(s4b_bad "$S4C_O5")"
fi
if s4c_clean && d2_order "$S4C_L5" "Files: desktop: the icon places file was refused (a bad line): the icons arranged" \
       "Files: desktop: the damaged icon places file copied to $S4C_CONF/desktop-layout.damaged: $S4C_N5 bytes" "$D2_SAVED (a move): 3 places, 98 bytes" "$D2_SAVED (a move): 3 places, 99 bytes" &&
   [ "$(grep -c '^Files: desktop: the damaged icon places file copied' "$S4C_L5")" -eq 1 ] && [ "$(s4c_sha /user/.config/madire/desktop-layout.damaged)" = "$S4C_SHA5" ] &&
   [ "$S4C_LS" = "desktop-layout desktop-layout.damaged settings " ] &&
   [ "$S4C_LAY" = "madire-desktop-layout 2|size=medium auto=0 align=1 show=1|20 22 /trash|836 206 a.txt|836 298 b.txt|" ] &&
   ! grep -q '^files: dialog text' "$S4C_L5" && d2_ws 2 1024x768 "$S4C_O5" && d2_health "$S4C_L5" "$S4C_O5"; then
    pass "[1.6] S4c: U5: a damaged icon places file is copied once to desktop-layout.damaged, byte for byte ($S4C_N5 bytes, the same SHA-256; the older copy replaced), before the first save replaces it; a second move copies nothing more; on the disk the new places, no .new left (the settings.new cut short removed), e2fsck -fn clean; no message; the screen pixel for pixel, the lines equal the model's, no panic"
else
    fail "[1.6] S4c: U5: the damaged icon places file: [$S4C_LS] [$S4C_LAY] copy $(s4c_sha /user/.config/madire/desktop-layout.damaged) (want $S4C_SHA5) e2fsck $S4C_FRC $S4C_FX $(s4c_lines "$S4C_L5") $(s4b_bad "$S4C_O5")"
fi
# U6 and U7: 40,000 bytes: a good version line, then lines of places.
s4c_tree u6
mkdir -p "$S4C_W/u6/user/.config/madire"
printf 'madire-settings 2\nmode=sepia\nfont=large\n' > "$S4C_W/u6/user/.config/madire/settings"
{ printf 'madire-desktop-layout 2\nsize=medium auto=0 align=1 show=1\n'; yes '20 114 an-old-place.txt'; } | head -c 40000 > "$S4C_W/u6/user/.config/madire/desktop-layout"
S4C_SHA6=$(sha256sum < "$S4C_W/u6/user/.config/madire/desktop-layout" | cut -d' ' -f1)
s4c_mk u6 "$S4C_W/u6"
S4C_L6=$(s4c_log 6)
S4C_BIG="$S4C_LAYNO (a move): the damaged file is too big to copy, it is kept"
DT_OUT=""; DT_EXITED=no
if [ -n "$S4C_ISO" ] && [ "$S4C_OK" -eq 1 ]; then
    DT_DISK="$S4C_W/u6.img" desktop_boot_end "$S4C_L6" "$S4C_ISO" 1024x768 ready rel:-1000,-1000 "wait:$(d2_read 2)" fsync \
        to:dicon@1 press to:dcell@4,2 release "wait:$S4C_BIG" fsync wshot "kseq:ret" fsync \
        "$S4C_OPEN" fsync to:set@nav-Colours click fsync to:set@mode-1 click "wait:Desktop: theme Light" fsync wshot "kseq:ret" fsync \
        to:set@accent-3 click "wait:Desktop: accent Amber" fsync to:close@Settings click fsync \
        "type:{ctrl+alt+t}" "type:mv $D2_LAY /home/user/old-layout{ret}{wait:1}" to:min@Console click fsync \
        to:dicon@1 press to:dcell@8,4 release "wait:$D2_SAVED (a move): 3 places, 98 bytes" fsync wshot \
        to:task@Console click "type:mv $D2_LAY /home/user/mine{ret}{wait:1}cp /home/user/old-layout $D2_LAY{ret}{wait:2}" to:min@Console click fsync \
        to:dicon@1 press to:dcell@6,4 release "wait:$S4C_BIG" fsync \
        to:task@Console click "type:mv $D2_LAY /home/user/put-back{ret}{wait:1}mv /home/user/mine $D2_LAY{ret}{wait:1}" to:min@Console click fsync "${S4C_OFF[@]}"
else : > "$S4C_L6"; fi
S4C_O6=$DT_OUT
s4c_show "$S4C_L6" "$S4C_O6" U6
s4c_disk u6
S4C_LATER="the mode): a later version's file is there: kept until the power-off"
if d2_order "$S4C_L6" "settings: $S4C_CONF/settings ignored (a later version); the defaults used" "settings: not saved ($S4C_LATER" \
       "files: dialog text Settings can't be saved because a later version's" "Desktop: accent Amber" &&
   [ "$(grep -c "^files: dialog text Settings can't be saved" "$S4C_L6")" -eq 1 ] && ! grep -q "^$S4C_SAVED" "$S4C_L6" &&
   [ "$S4C_SET" = "madire-settings 2|mode=sepia|font=large|" ] && d2_ws 2 1024x768 "$S4C_O6"; then
    pass "[1.6] S4c: U6: a later version's settings file: the defaults; a change is shown but not saved, the message says so once (a second change says nothing more); after Shut down the file is byte for byte as it was; the screen with the message pixel for pixel"
else
    fail "[1.6] S4c: U6: a later version's settings file: [$S4C_SET] $(s4c_lines "$S4C_L6") $(s4b_bad "$S4C_O6")"
fi
if s4c_clean && d2_order "$S4C_L6" "Files: desktop: the icon places file was refused (too big): the icons arranged" "$S4C_BIG" \
       "files: dialog text Icon places are not being saved. Damaged file:" "files: dialog text2 $D2_LAY" \
       "files: dialog text3 Move it to the Trash or a folder to save again." "$D2_SAVED (a move): 3 places, 98 bytes" "$S4C_BIG" &&
   [ "$(grep -c '^files: dialog text Icon places' "$S4C_L6")" -eq 1 ] && ! grep -q 'damaged icon places file' "$S4C_L6" &&
   [ "$(s4c_sha /user/old-layout)" = "$S4C_SHA6" ] && [ "$(s4c_sha /user/put-back)" = "$S4C_SHA6" ] && [ "$S4C_LS" = "desktop-layout settings " ] &&
   [ "$S4C_LAY" = "madire-desktop-layout 2|size=medium auto=0 align=1 show=1|20 22 /trash|836 390 a.txt|20 206 b.txt|" ] &&
   d2_all_ws 1 3 1024x768 "$S4C_O6" && d2_health "$S4C_L6" "$S4C_O6"; then
    pass "[1.6] S4c: U6: no dead end: an icon places file too big to copy is never written over; the message, once, names the file, says icon places are not being saved and that moving it to the Trash or a folder lets saving work again; moved away with mv (byte for byte the same file there), the next move of an icon is saved; the same file put back while Madire runs is kept too, byte for byte, at the move after it (F1); the screens pixel for pixel, the lines equal the model's, e2fsck -fn clean, no panic"
else
    fail "[1.6] S4c: U6: the file too big to copy: [$S4C_LS] [$(cut -c1-300 <<< "$S4C_LAY")] moved $(s4c_sha /user/old-layout) put back $(s4c_sha /user/put-back) (want $S4C_SHA6) e2fsck $S4C_FRC $S4C_FX $(s4c_lines "$S4C_L6") $(s4b_bad "$S4C_O6")"
fi
S4C_L7=$(s4c_log 7)
DT_OUT=""; DT_EXITED=no
if [ -n "$S4C_ISO" ] && [ "$S4C_OK" -eq 1 ]; then
    DT_DISK="$S4C_W/u6.img" desktop_boot_end "$S4C_L7" "$S4C_ISO" 1024x768 ready rel:-1000,-1000 "wait:Files: desktop: icon places read from $D2_LAY: 3 lines" \
        "wait:$(d2_read 2)" fsync wshot to:dicon@2 press to:dcell@5,1 release "wait:$D2_SAVED (a move): 3 places, 99 bytes" fsync "${S4C_OFF[@]}"
else : > "$S4C_L7"; fi
S4C_O7=$DT_OUT
s4c_show "$S4C_L7" "$S4C_O7" U7
if d2_order "$S4C_L7" "Files: desktop: icon places read from $D2_LAY: 3 lines" "files: desk cells 0 0,60,2" "$D2_SAVED (a move): 3 places, 99 bytes" "Power: shutting down (Disk mode)" &&
   ! grep -q '^files: dialog text' "$S4C_L7" && d2_ws 1 1024x768 "$S4C_O7" && d2_health "$S4C_L7" "$S4C_O7"; then
    pass "[1.6] S4c: U7: after the restart a.txt is back in the place it was moved to, no message appears and the next move is saved too; the screen pixel for pixel, the lines equal the model's, no panic"
else
    fail "[1.6] S4c: U7: after the file was moved away: $(grep -E '^(files: (desk cells|dialog)|Files: desktop: (icon places|the icon places))' "$S4C_L7" | tr '\n' ' ') $(s4b_bad "$S4C_O7")"
fi
# U8: an unknown RO_COMPAT flag mounts the disk read-only (as part 1's home folders' case).
s4c_tree u8
mkdir -p "$S4C_W/u8/user/.config/madire"
printf 'madire-settings 1\nmode=light\naccent=rose\nbackground=sand\nglass=subtle\n' > "$S4C_W/u8/user/.config/madire/settings"
s4c_mk u8 "$S4C_W/u8"
python3 -I -B "$(dirname "$0")/ext2_view.py" set "$S4C_W/u8-fs.img" "$S4C_W/u8-ro.img" $((1024 + 100)) 4 0x8 or > /dev/null 2>&1 &&
    disk_image mbr "$S4C_W/u8-ro.img" "$S4C_W/u8.img" > /dev/null 2>&1 || S4C_OK=0
S4C_RO0=$(sha256sum < "$S4C_W/u8.img")
S4C_L8=$(s4c_log 8)
DT_OUT=""
if [ -n "$S4C_ISO" ] && [ "$S4C_OK" -eq 1 ]; then
    DT_DISK="$S4C_W/u8.img" DT_UNTIL="" desktop_boot "$S4C_L8" "$S4C_ISO" 1024x768 ready rel:-1000,-1000 "wait:$(d2_read 2)" fsync \
        "$S4C_OPEN" fsync to:set@nav-Colours click fsync to:set@mode-0 click "wait:Desktop: theme Dark" fsync wshot "kseq:ret" fsync \
        to:set@accent-0 click "wait:Desktop: accent Blue" fsync wshot
else : > "$S4C_L8"; fi
S4C_O8=$DT_OUT
s4c_show "$S4C_L8" "$S4C_O8" U8
if d2_order "$S4C_L8" "settings: read from $S4C_CONF/settings: Light, Rose, Sand, Subtle" "Desktop: theme Dark" "Desktop: accent Blue" &&
   [ "$(grep -c "^files: dialog text Settings can't be saved" "$S4C_L8")" -eq 1 ] && ! grep -q "^$S4C_SAVED" "$S4C_L8" &&
   grep -qE '^settings: not saved \(the mode\): .*: kept until the power-off$' "$S4C_L8" &&
   [ "$(sha256sum < "$S4C_W/u8.img")" = "$S4C_RO0" ] && d2_all_ws 1 2 1024x768 "$S4C_O8" && d2_health "$S4C_L8" "$S4C_O8"; then
    pass "[1.6] S4c: U8: with /home read-only the saved settings are read; a change is shown with the note that it lasts until the restart, the message says so once, and the disk is unchanged to the byte; both screens pixel for pixel, the lines equal the model's, no panic"
else
    fail "[1.6] S4c: U8: /home read-only: $(s4c_lines "$S4C_L8") $(s4b_bad "$S4C_O8")"
fi
# U9 to U12 (finding F3): a Restore in Files asks about a name that is used
# and is left open, so the settings' save (theme) and the icon places' save
# (the icons' size, by its keys) wait; then Madire is turned off or
# restarted in each of the four ways. U9 and U10 (one disk): both saves are
# made first. U11 and U12 (one disk): a folder that is not empty lies in
# each .new file's place, so both saves fail: Madire turns off all the same,
# the old files as they were.
s4c_held() {
    local c=$S4C_W/$1/user/.config/madire t=$S4C_W/$1/user/.local/share/Trash
    s4c_tree "$1"
    mkdir -p "$c" "$t/files" "$t/info"
    printf 'gone\n' > "$t/files/a.txt"
    printf '[Trash Info]\nPath=%s/a.txt\nDeletionDate=2026-12-30T10:00:00\n' "$D2_D" > "$t/info/a.txt.trashinfo"
    printf 'madire-settings 1\nmode=dark\naccent=rose\nbackground=sand\nglass=medium\n' > "$c/settings"
    printf 'madire-desktop-layout 2\nsize=medium auto=0 align=1 show=1\n20 22 /trash\n836 206 a.txt\n20 206 b.txt\n' > "$c/desktop-layout"
}
# s4c_off <n> <disk> <Light|Dark> <the size's key> <steps...>: one such session.
s4c_off() {
    local n=$1 disk=$2 mode=$3 key=$4 log
    shift 4
    log=$(s4c_log "$n")
    DT_OUT=""; DT_EXITED=no
    if [ -n "$S4C_ISO" ] && [ "$S4C_OK" -eq 1 ]; then
        DT_DISK="$S4C_W/$disk.img" desktop_boot_end "$log" "$S4C_ISO" 1024x768 ready rel:-1000,-1000 "wait:$(d2_read 2 full)" fsync \
            "type:{ctrl+alt+t}" to:min@Console click fsync "kseq:meta_l:down,e,meta_l:up" fsync \
            to:fplace@7 click "wait:Files: the Trash's info files read: 1 items, 0 without a known original location" fsync \
            to:fitem@0 click "to:fbtn@Restore" click "wait:Files: asks ''a.txt' already exists in Home > Desktop.' (Keep both, Cancel)" fsync \
            to:min@Files click fsync to:dspace click "kseq:ctrl:down,shift:down,$key,shift:up,ctrl:up" "wait:$S4C_HOLD" fsync \
            to:task@Console click "type:theme ${mode,,}{ret}" "wait:settings: the save waits for the action to end (the theme command)" \
            "wait:Desktop: theme $mode" "$@"
    else : > "$log"; fi
    s4c_show "$log" "$DT_OUT" "U$n"
    s4c_disk "$disk"
}
S4C_HOLD="Files: desktop: the icon places wait for the action to end (the icons' size)"
S4C_NOW="Files: the saves that wait are made now: settings, icon places"
# s4c_limits <log> <the least ms the stop takes>: the action's stop within its
# 3 s and the saves within their 2 s (the second review's R2), each with 1 s
# more for a disk command under way at the limit.
s4c_limits() {
    sed -nE 's/^Files: before (shutting down|restarting): the action stopped in ([0-9]+) ms, the saves that wait took ([0-9]+) ms$/\2 \3/p' "$1" |
        awk -v least="$2" '{ n++; ok = $1 >= least && $1 <= 4000 && $2 <= 3000 } END { exit !(n == 1 && ok) }'
}
# s4c_offok <n> <the line that turns Madire off>: the action stopped (R3) and
# nothing saved before it, both limits kept, QEMU ended by itself.
s4c_offok() {
    local log why="shutting down"
    log=$(s4c_log "$1")
    case "$1" in 10 | 12) why=restarting ;; esac
    s4c_clean && [ "$DT_EXITED" = yes ] && d2_order "$log" "$S4C_HOLD" "$2" "Files: action stopped ($why)" "$S4C_NOW" && d2_health "$log" "$DT_OUT" && s4c_limits "$log" 0 &&
        [ "$(grep -cxF "$S4C_NOW" "$log")" -eq 1 ] && ! grep -qE '^files: dialog text' "$log" &&
        ! awk -v m="$S4C_NOW" '$0 == m { exit } { print }' "$log" | grep -qE '^(settings: saved|Files: desktop: the icon places saved)'
}
s4c_held u9; s4c_mk u9 "$S4C_W/u9"
s4c_held u11
for s4c_k in settings.new desktop-layout.new; do
    mkdir -p "$S4C_W/u11/user/.config/madire/$s4c_k"
    printf 'keep me\n' > "$S4C_W/u11/user/.config/madire/$s4c_k/note.txt"
done
s4c_mk u11 "$S4C_W/u11"
s4c_waits() {       # s4c_waits <n> <way> <off line> <Mode> <mode> <size> <a.txt's and b.txt's places in that size's grid> <bytes>: both saves made
    local log
    log=$(s4c_log "$1")
    if s4c_offok "$1" "$3" && d2_order "$log" "$S4C_NOW" "$S4C_SAVED: the theme command: $4, Rose, Sand, Medium" "$D2_SAVED (the icons' size): 3 places, $8 bytes" &&
       [ "$S4C_SET" = "madire-settings 1|mode=$5|accent=rose|background=sand|glass=medium|" ] &&
       [ "$S4C_LAY" = "madire-desktop-layout 2|size=$6 auto=0 align=1 show=1|20 22 /trash|$7|" ] &&
       [ "$S4C_LS" = "desktop-layout settings " ]; then
        pass "[1.6] S4c: U$1: $2 while a question in Files is open and a new theme and icon size wait to be saved: both are saved first (on the disk mode=$5 and size=$6 with every place, no .new left, the Desktop's files unchanged, e2fsck -fn clean), then the computer stops, no panic"
    else
        fail "[1.6] S4c: U$1: $2 with saves that wait: [$S4C_LS] [$S4C_SET] [$S4C_LAY] QEMU exited: $DT_EXITED; $(s4c_lines "$log") $(s4b_bad "$DT_OUT")"
    fi
}
s4c_fails() {       # s4c_fails <n> <way> <off line>: both saves fail
    local log
    log=$(s4c_log "$1")
    if s4c_offok "$1" "$3" && grep -qE '^settings: not saved \(the theme command\): ' "$log" && grep -qF "$S4C_LAYNO (the icons' size): " "$log" &&
       ! grep -qE "^($S4C_SAVED|$D2_SAVED)" "$log" && [ "$S4C_SET" = "madire-settings 1|mode=dark|accent=rose|background=sand|glass=medium|" ] &&
       [ "$S4C_LAY" = "madire-desktop-layout 2|size=medium auto=0 align=1 show=1|20 22 /trash|836 206 a.txt|20 206 b.txt|" ] && [ "$S4C_LS" = "desktop-layout desktop-layout.new settings settings.new " ]; then
        pass "[1.6] S4c: U$1: $2 when those saves fail (a folder in the place of each .new file): each failure is logged, the computer stops all the same, and both old files are on the disk as they were, e2fsck -fn clean, no panic"
    else
        fail "[1.6] S4c: U$1: $2 with saves that fail: [$S4C_LS] [$S4C_SET] [$S4C_LAY] QEMU exited: $DT_EXITED; $(s4c_lines "$log") $(s4b_bad "$DT_OUT")"
    fi
}
s4c_off 9 u9 Light 4 "type:poweroff -y{ret}" "wait:$S4C_NOW"
s4c_waits 9 "poweroff -y at the Console" "console: power-off confirmed (-y)" Light light small "692 174 a.txt|20 174 b.txt" 97
s4c_off 10 u9 Dark 2 fsync to:m click "to:row@Power..." click "to:btn@Restart" click "wait:$S4C_NOW"
s4c_waits 10 "Restart in the power dialog" "Desktop: Restart chosen in the power dialog: restarting" Dark dark large "1020 246 a.txt|20 246 b.txt" 98
s4c_off 11 u11 Light 4 fsync "${S4C_OFF[@]}"
s4c_fails 11 "Shut down in the power dialog" "Desktop: Shut down chosen in the power dialog: shutting down"
s4c_off 12 u11 Light 4 "type:reboot{ret}{wait:1}yes{ret}" "wait:console: restart confirmed"
s4c_fails 12 "reboot at the Console" "madire> reboot"
# U13 to U16 (one disk; the second review's R1 to R3): U13 and U14: an 8 MiB
# copy runs when poweroff -y and reboot come: it is stopped, its partial file
# removed, the theme that waits saved. U15 (the test option stophold): a
# folder's move into /tmp whose stop would never finish: after the stop's
# limit the computer turns off all the same, the half-made copy left and
# logged, the folder whole. U16: cp at the Console is writing the icon
# places' file when the icons' size changes and Madire is turned off: the
# save waits, then is skipped: the file is cp's alone, no copy made of it.
S4C_DL=/home/user/Downloads
S4C_DOC=/home/user/Documents
s4c_held u13
mkdir -p "$S4C_W/u13/user/Downloads/Mv"
yes 'a copy that runs' | head -c 8388608 > "$S4C_W/u13/user/Downloads/big.bin"
for s4c_k in 1 2 3; do yes "moved file $s4c_k" | head -c 300000 > "$S4C_W/u13/user/Downloads/Mv/f$s4c_k.bin"; done
yes 'a file for U17 and U18' | head -c 4194304 > "$S4C_W/u13/user/Music/mid.bin"
s4c_mk u13 "$S4C_W/u13" 32768
cp "$S4C_W/u13.img" "$S4C_W/u17.img"; cp "$S4C_W/u13.img" "$S4C_W/u18.img"     # U17's and U18's, never booted before
desktop_iso "s4cstop" "test=desktop stophold desktoplog mouselog" ""
S4C_ISO2=$DT_ISO
s4c_fread() { printf 'wait:Files: read %s: %s entries in 1 holds of at most 16, %s shown' "$1" "$2" "$2"; }
# s4c_busy <n> <iso> <steps...>: one such session on the disk S4C_BD, Downloads shown in Files at its start.
S4C_BD=u13
s4c_busy() {
    local n=$1 iso=$2 log
    shift 2
    log=$(s4c_log "$n")
    DT_OUT=""; DT_EXITED=no
    if [ -n "$iso" ] && [ "$S4C_OK" -eq 1 ]; then
        DT_DISK="$S4C_W/$S4C_BD.img" desktop_boot_end "$log" "$iso" 1024x768 ready rel:-1000,-1000 "wait:$(d2_read 2 full)" fsync \
            "type:{ctrl+alt+t}" to:min@Console click fsync "$@"
    else : > "$log"; fi
    s4c_show "$log" "$DT_OUT" "U$n"
    grep -E '^(Files: (action stopped|before|move: |the partial|the saves that wait are held)|files: copy started|ext2: save before)' "$log" | sed 's/^/      /'
    s4c_disk "$S4C_BD"
    S4C_DOCS=$(disk_debugfs "$S4C_W/part.img" "ls -p /user/Documents" 2>/dev/null | awk -F/ 'NF >= 7 && $6 != "." && $6 != ".." { print $6 }' | tr '\n' ' ')
}
# s4c_whole: the files in Downloads are as they were made.
s4c_whole() {
    local k
    for k in big.bin Mv/f1.bin Mv/f2.bin Mv/f3.bin; do
        [ "$(s4c_sha "/user/Downloads/$k")" = "$(sha256sum < "$S4C_W/u13/user/Downloads/$k" | cut -d' ' -f1)" ] || return 1
    done
}
# s4c_busyok <n>: the disk clean, Downloads whole, nothing in Documents, QEMU ended by itself.
s4c_busyok() {
    local log
    log=$(s4c_log "$1")
    s4c_whole && s4c_clean && [ "$DT_EXITED" = yes ] && [ -z "$S4C_DOCS" ] && d2_health "$log" "$DT_OUT"
}
S4C_FILES=("kseq:meta_l:down,e,meta_l:up" fsync to:fplace@3 click "$(s4c_fread $S4C_DL 2)" fsync)
S4C_COPY=("${S4C_FILES[@]}" to:fitem@1 click "kseq:ctrl:down,c,ctrl:up" "wait:Files: 1 items copied from $S4C_DL"
    to:fplace@2 click "$(s4c_fread $S4C_DOC 0)" fsync "kseq:ctrl:down,v,ctrl:up" "wait:files: copy started $S4C_DOC/big.bin" to:task@Console click)
S4C_SETW="settings: the save waits for the action to end (the theme command)"
s4c_stops() {       # s4c_stops <n> <way> <off line> <shutting down|restarting> <Mode>: the copy stopped, the theme saved
    local log
    log=$(s4c_log "$1")
    if s4c_busyok "$1" && d2_order "$log" "files: copy started $S4C_DOC/big.bin" "$S4C_SETW" "$3" "Files: action stopped ($4): the partial copy removed" \
           "Files: the saves that wait are made now: settings" "$S4C_SAVED: the theme command: $5, Rose, Sand, Medium" && s4c_limits "$log" 0 &&
       ! grep -q '^Files: pasted ' "$log" && [ "$S4C_SET" = "madire-settings 1|mode=${5,,}|accent=rose|background=sand|glass=medium|" ]; then
        pass "[1.6] S4c: U$1: $2 while Files copies an 8 MiB file: the copy is stopped and its partial file removed (Documents is empty, the file in Downloads is whole), the theme that waited for it is saved, the computer stops within the limits, e2fsck -fn clean, no panic"
    else
        fail "[1.6] S4c: U$1: $2 during a copy: [$S4C_SET] Documents [$S4C_DOCS] QEMU exited: $DT_EXITED; $(grep -E '^Files: (action|before|pasted)' "$log" | tr '\n' ' ') $(s4c_lines "$log") $(s4b_bad "$DT_OUT")"
    fi
}
s4c_busy 13 "$S4C_ISO" "${S4C_COPY[@]}" "type:theme light{ret}" "wait:$S4C_SETW" "type:poweroff -y{ret}" "wait:Power: shutting down (Disk mode)"
s4c_stops 13 "poweroff -y at the Console" "console: power-off confirmed (-y)" "shutting down" Light
s4c_busy 14 "$S4C_ISO" "${S4C_COPY[@]}" "type:theme dark{ret}" "wait:$S4C_SETW" "type:reboot{ret}{wait:1}yes{ret}" "wait:console: restart confirmed"
s4c_stops 14 "reboot at the Console" "madire> reboot" restarting Dark
S4C_LEFT="Files: move: no time was left to remove the temporary copy /tmp/.madire-move-1 (shutting down): left as it is"
s4c_busy 15 "$S4C_ISO2" "${S4C_FILES[@]}" to:fitem@0 click "kseq:ctrl:down,x,ctrl:up" "wait:Files: 1 items cut from $S4C_DL" \
    to:fplace@8 click "wait:Files: This PC: 2 storage areas" fsync to:fcard@0 dclick "$(s4c_fread / 2)" fsync \
    to:fitem@1 dclick "$(s4c_fread /tmp 0)" fsync "kseq:ctrl:down,v,ctrl:up" \
    "wait:Files: move: held, its copy begun (the test option stophold)" to:task@Console click "type:theme light{ret}" "wait:$S4C_SETW" \
    "type:poweroff -y{ret}" "wait:Power: shutting down (Disk mode)"
S4C_L15=$(s4c_log 15)
if s4c_busyok 15 && d2_order "$S4C_L15" "Files: move: held, its copy begun (the test option stophold)" "$S4C_SETW" "console: power-off confirmed (-y)" "$S4C_LEFT" \
       "Files: action stopped (shutting down)" "Files: the saves that wait are made now: settings" "$S4C_SAVED: the theme command: Light, Rose, Sand, Medium" &&
   s4c_limits "$S4C_L15" 3000 && [ "$S4C_SET" = "madire-settings 1|mode=light|accent=rose|background=sand|glass=medium|" ]; then
    pass "[1.6] S4c: U15: poweroff -y while a folder's move into /tmp can't be stopped (the test option stophold: the removal of its half-made copy never ends): after the stop's 3 s the copy is left and logged, the theme that waited is saved within its 2 s, the computer turns off, the folder in Downloads is whole, e2fsck -fn clean, no panic"
else
    fail "[1.6] S4c: U15: a stop that never ends: [$S4C_SET] QEMU exited: $DT_EXITED; $(grep -E '^Files: (action|before|move)' "$S4C_L15" | tr '\n' ' ') $(s4c_lines "$S4C_L15") $(s4b_bad "$DT_OUT")"
fi
S4C_LAYW="Files: desktop: the icon places wait for another program to close the file (the icons' size)"
S4C_LAYO="$S4C_LAYNO (the icons' size): another program has the file open, it is kept"
s4c_busy 16 "$S4C_ISO" to:task@Console click "type:cp -y Downloads/big.bin .config/madire/desktop-layout{ret}" to:min@Console click fsync \
    to:dspace click "kseq:ctrl:down,shift:down,4,shift:up,ctrl:up" "wait:$S4C_LAYW" fsync "${S4C_OFF[@]}"
S4C_L16=$(s4c_log 16)
disk_debugfs "$S4C_W/part.img" "cat /user/.config/madire/desktop-layout" > "$S4C_W/u16.part" 2>/dev/null
S4C_N16=$(stat -c %s "$S4C_W/u16.part")
echo "      U16: the icon places' file on the disk: $S4C_N16 bytes"
if s4c_busyok 16 && d2_order "$S4C_L16" "$S4C_LAYW" "Desktop: Shut down chosen in the power dialog: shutting down" "$S4C_LAYO" &&
   [ "$(grep -cxF "$S4C_LAYW" "$S4C_L16")" -eq 1 ] && ! grep -qE "^($D2_SAVED|files: dialog text)" "$S4C_L16" && s4c_limits "$S4C_L16" 0 &&
   [ "$S4C_N16" -gt 0 ] && cmp -s -n "$S4C_N16" "$S4C_W/u16.part" "$S4C_W/u13/user/Downloads/big.bin" && [ "$S4C_LS" = "desktop-layout settings " ]; then
    pass "[1.6] S4c: U16: a new icon size while cp at the Console writes over the icon places' file: the save waits for it (said once in the log, no message), and Shut down skips it: on the disk the file holds only what cp wrote, no copy of it was made, no .new left, e2fsck -fn clean, no panic"
else
    fail "[1.6] S4c: U16: the icon places' file open in cp: [$S4C_LS] $S4C_N16 bytes QEMU exited: $DT_EXITED; $(grep -E '^Files: (before|desktop: the icon places)' "$S4C_L16" | tr '\n' ' ') $(s4b_bad "$DT_OUT")"
fi
# U17 and U18 (the third review's V3, the owner's condition): the worst case
# end to end, a disk of its own each: 4 MiB copied by cp are not on the disk
# yet, a folder's move can't be stopped (stophold), the waiting saves never
# end (savehold) and the disk then takes only 4 writes a second, so the final
# save can't finish either: each ends at its own limit (3 s, 2 s, 10 s; the
# final save's 10 s begin after the other two) and the computer stops all the
# same, about 15 s after it was asked to, the old files whole.
desktop_iso "s4cworst" "test=desktop stophold savehold desktoplog mouselog" ""
S4C_ISO3=$DT_ISO
S4C_HELD="Files: the saves that wait are held (the test option savehold)"
S4C_MV=("${S4C_FILES[@]}" to:fitem@0 click "kseq:ctrl:down,x,ctrl:up" "wait:Files: 1 items cut from $S4C_DL"
    to:fplace@8 click "wait:Files: This PC: 2 storage areas" fsync to:fcard@0 dclick "$(s4c_fread / 2)" fsync
    to:fitem@1 dclick "$(s4c_fread /tmp 0)" fsync "kseq:ctrl:down,v,ctrl:up"
    "wait:Files: move: held, its copy begun (the test option stophold)")
S4C_SLOW=("type:cp Music/mid.bin Videos/new.bin{ret}" "waitre:console: cp: 4194304 bytes in .*" to:min@Console click fsync)
# s4c_worst <n> <way> <off line> <shutting down|restarting> <power-off|restart> [<the least ms from
# "Power: shutting down" to QEMU's end: the final save's 10 s are its own, not what the stop and the saves left>]
s4c_worst() {
    local log ms bad tail=$DT_TAIL
    log=$(s4c_log "$1")
    # the final save is cut short: e2fsck may report 1.4's leaks and counts only, as after a power cut there
    bad=$(python3 "$(dirname "$0")/ext2_cut.py" fsckstrict "$S4C_W/part.img" 2>&1 | grep -v '^  e2fsck: ')
    echo "      U$1: $bad"
    # the three times: the stop's, the saves' and the final save's (its limit
    # is looked at between pieces of 8 disk commands, 2 s each here)
    ms=$(sed -nE -e "s/^Files: before $4: the action stopped in ([0-9]+) ms, the saves that wait took ([0-9]+) ms\$/\\1 \\2/p" \
        -e "s/^ext2: save before $5: not finished \\(not finished within 10 s after ([0-9]+) ms\\): (powering off|restarting) anyway \\(D9\\)\$/\\1/p" "$log" | tr '\n' ' ')
    echo "      U$1: the stop, the waiting saves, the final save: $ms ms; from the last step to QEMU's end: $tail ms"
    if [ "$tail" -ge "${6:-0}" ] && awk '{ ok = NF == 3 && $1 >= 3000 && $1 <= 4000 && $2 >= 2000 && $2 <= 3000 && $3 >= 10000 && $3 <= 13000 && $1 + $2 + $3 <= 18000 } END { exit !(NR == 1 && ok) }' <<< "$ms" &&
       d2_order "$log" "$S4C_SETW" "$3" "Files: action stopped ($4)" "$S4C_HELD" "settings: not saved (the theme command): no time was left: kept until the power-off" &&
       [[ "$bad" == "FSCK ok; "* ]] && s4c_whole && [ "$S4C_OK" -eq 1 ] && [ "$DT_EXITED" = yes ] && d2_health "$log" "$DT_OUT" && [ "$S4C_DSK" = "a.txt=alpha b.txt=beta" ] &&
       [ "$S4C_SET" = "madire-settings 1|mode=dark|accent=rose|background=sand|glass=medium|" ] &&
       [ "$S4C_LAY" = "madire-desktop-layout 2|size=medium auto=0 align=1 show=1|20 22 /trash|836 206 a.txt|20 206 b.txt|" ]; then
        pass "[1.6] S4c: U$1: $2 in the worst case (a move that can't be stopped, saves that never end and a disk that takes 4 writes a second with 4 MiB not saved yet): each ends at its own limit of 3, 2 and 10 s, one after the other, and the computer stops within 18 s in all; the settings, the icon places, the Desktop's files and Downloads are whole, e2fsck -fn only 1.4's allowed leaks and counts, no panic"
    else
        fail "[1.6] S4c: U$1: $2 in the worst case: [$ms] ms [$S4C_SET] [$S4C_LAY] $bad; QEMU exited: $DT_EXITED; $(grep -E '^(Files: (action|before|move|the saves)|ext2: save before)' "$log" | tr '\n' ' ') $(s4b_bad "$DT_OUT")"
    fi
}
S4C_BD=u17
s4c_busy 17 "$S4C_ISO3" to:task@Console click "${S4C_SLOW[@]}" "${S4C_MV[@]}" to:task@Console click "type:theme light{ret}" "wait:$S4C_SETW" \
    to:min@Console click fsync iops:4 "${S4C_OFF[@]}"
s4c_worst 17 "Shut down in the power dialog" "Desktop: Shut down chosen in the power dialog: shutting down" "shutting down" power-off 9500
S4C_BD=u18
s4c_busy 18 "$S4C_ISO3" to:task@Console click "${S4C_SLOW[@]}" "${S4C_MV[@]}" to:task@Console click "type:theme light{ret}" "wait:$S4C_SETW" \
    iops:4 "type:reboot{ret}{wait:1}yes{ret}" "wait:console: restart confirmed"
s4c_worst 18 "reboot at the Console" "madire> reboot" restarting restart
echo "      [1.6] S4c: the sessions: $(( $(date +%s) - S4C_T0 )) s (report only)"
