# Madire OS QEMU tests, part 8 (1.6 stage 1b; docs/plans/1.6.md sections
# C1 and C1b, the owner's decisions 2, 15, 16 and 17: a ninth job, so that
# every job stays at or below 85% of its limit by wall time). Sourced by
# tests/qemu-tests.sh (a full run, or --shard 8). In stage 1b, apart from
# this header and the two definitions below (the same lines as in part
# static), every line was moved unchanged (A3): from part static the
# kernel's splash code against make-wallpaper.py (1.2 stage 8), the
# desktop's background and taskbar (1.3 stage 3b) and the desktop's icons
# and its dialog (1.5 stage 15b); from part 6 the handover's rule on the
# references with the VirtualBox desktop group's plan and references (1.3
# stage 8); from part 1 the CPUs that cannot run Madire OS (0.7). Each
# section builds or boots what it reads itself (no file or variable from
# another part); build/splashdump and build/desktopdump are built for this
# part by the Makefile's test-shard rule. 1.6a's new sessions follow here.

WPGEN=$(dirname "$0")/../scripts/make-wallpaper.py
DREF=$(dirname "$0")/desktop_ref.py

section "[1.2] The kernel's splash code against make-wallpaper.py (tests/splashdump.c, stage 8)"
# wallpaper_core.c built as a host tool (build/splashdump, with the console
# fonts) draws the splash as the kernel does; make-wallpaper.py --splash, the
# reference, draws it from its own code and the BDF files. Four modes, the
# four scales and both pixel formats, one dot phase each. 1.2 stage 10: the
# ready state in two modes (splashdump draws it over the splash as the
# kernel does at System ready; make-wallpaper.py draws it whole).
splash_static() {   # splash_static <W> <H> <bytes per pixel> <phase or ready> <scale %>
    local a=$OUT/splash-c-$1x$2-$4.ppm b=$OUT/splash-py-$1x$2-$4.ppm t0 n what="$4 of the 3 dots lit"
    [ "$4" != ready ] || what="the ready state drawn over it at System ready"
    rm -f "$a" "$b"
    "$OUT/splashdump" "$1" "$2" "$3" "$4" "$a" 2>&1 | sed 's/^/      /'
    t0=$(date +%s)
    PYTHONDONTWRITEBYTECODE=1 python3 "$WPGEN" --splash "$1x$2" --phase "$4" "$b" 2>&1 | sed 's/^/      /'
    n=$(python3 - "$a" "$b" <<'EOF' 2>&1
import sys
a, b = open(sys.argv[1], "rb").read(), open(sys.argv[2], "rb").read()
print("same" if a == b and len(a) > 100 else
      "%d bytes differ" % sum(x != y for x, y in zip(a, b)) if len(a) == len(b) else "sizes differ")
EOF
)
    echo "      $1x$2x$(($3 * 8)), $what: $n (the reference in $(( $(date +%s) - t0 )) s)"
    if [ "$n" = same ]; then
        pass "[1.2] the kernel's splash code at $1x$2x$(($3 * 8)) (scale $5 %, $what) equals make-wallpaper.py's rendering pixel for pixel"
    else
        fail "[1.2] the kernel's splash code at $1x$2x$(($3 * 8)): $n"
    fi
}
splash_static 800 600 3 1 100
splash_static 1024 768 4 2 100
splash_static 1280 1024 4 3 125
splash_static 1920 1080 4 1 150
splash_static 2560 1440 4 0 200
splash_static 800 600 3 ready 100
splash_static 1280 1024 4 ready 125

# ---- 1.3 stage 3b: the desktop's pictures ----

section "[1.3] The desktop's background and taskbar against tests/desktop_ref.py (stage 3b)"
# kernel/display/desktop_core.c built as the host tool (build/desktopdump)
# draws the desktop's background (the wallpaper with the M at the splash's
# place) tile by tile, as the compositor does without the cache, and the
# taskbar with its clock drawn again in its box with a fixed time;
# desktop_ref.py draws both from desktop_core.h's rules. Five modes, both
# pixel formats, every scale but 125 %. No text lies on the desktop's
# wallpaper (the owner's decision in stage 3b), so the Design Guide's
# section 12 text-box check has nothing to check there.
desktop3_static() {   # desktop3_static <W> <H> <bytes per pixel> <scene>
    local a=$OUT/desktop-c-$1x$2-$4.ppm b=$OUT/desktop-py-$1x$2-$4.ppm t0 n
    rm -f "$a" "$b"
    "$OUT/desktopdump" "$1" "$2" "$3" "$4" "$a" 2>&1 | sed 's/^/      /'
    t0=$(date +%s)
    python3 "$DREF" "$1" "$2" "$4" "$b" 2>&1 | sed 's/^/      /'
    n=$(python3 - "$a" "$b" <<'EOF' 2>&1
import sys
a, b = open(sys.argv[1], "rb").read(), open(sys.argv[2], "rb").read()
print("same" if a == b and len(a) > 100 else
      "%d bytes differ" % sum(x != y for x, y in zip(a, b)) if len(a) == len(b) else "sizes differ")
EOF
)
    echo "      $1x$2x$(($3 * 8)), scene $4: $n (the reference in $(( $(date +%s) - t0 )) s)"
    if [ "$n" = same ]; then
        pass "[1.3] the desktop's $4 at $1x$2x$(($3 * 8)) (desktop_core.c) equals tests/desktop_ref.py's rendering pixel for pixel"
    else
        fail "[1.3] the desktop's $4 at $1x$2x$(($3 * 8)): $n"
    fi
}
for mode in "800 600 4" "1024 768 4" "1280 800 3" "1920 1080 4" "2560 1440 4"; do
    for scene in background taskbar; do
        # shellcheck disable=SC2086
        desktop3_static $mode $scene
    done
done

section "[1.5] The desktop's icons and its dialog against tests/desktop_ref.py, and their contrast check (stage 15b)"
# build/desktopdump draws the desktop's icons (ui_deskdraw.h) for a Desktop
# folder of six items (a folder, text files, a file, a link, a name longer
# than its cell, a name with a byte above 127 and a control byte) on bg.deep:
# desk_icons (the Trash and the six items, nothing selected), desk_selected
# (two icons selected, the ring on one), desk_band (the band and the three
# icons it selects), desk_drop (a folder icon as a drag's drop target),
# desk_rename (an icon's rename field, its whole name selected), desk_full
# (the full Trash selected, the ring on), desk_ask (the desktop's dialog: a
# question, Delete hovered, the ring on Cancel) and desk_message (a message
# on two lines, OK hovered); desktop_ref.py's scene_desk draws them from the
# same rules. Five modes, both pixel formats, every scale but 125 %; the
# colour pairs checked against the Design Guide's section 12 table (their own
# pairs file).
W15_T0=$(date +%s)
PAIRS15=$OUT/desktop-pairs-desk15.txt
rm -f "$PAIRS15"
desktop15_static() {   # desktop15_static <W> <H> <bytes per pixel> <scene>
    local a=$OUT/desktop-c-$1x$2-$4.ppm b=$OUT/desktop-py-$1x$2-$4.ppm t0 n what
    rm -f "$a" "$b"
    DESKTOP_PAIRS=$PAIRS15 "$OUT/desktopdump" "$1" "$2" "$3" "$4" "$a" 2>&1 | sed 's/^/      /'
    t0=$(date +%s)
    python3 "$DREF" "$1" "$2" "$4" "$b" 2>&1 | sed 's/^/      /'
    n=$(python3 - "$a" "$b" <<'PYEOF' 2>&1
import sys
a, b = open(sys.argv[1], "rb").read(), open(sys.argv[2], "rb").read()
print("same" if a == b and len(a) > 100 else
      "%d bytes differ" % sum(x != y for x, y in zip(a, b)) if len(a) == len(b) else "sizes differ")
PYEOF
)
    echo "      $1x$2x$(($3 * 8)), scene $4: $n (the reference in $(( $(date +%s) - t0 )) s)"
    case $4 in
        # 1.6a R3 (CHANGED, C-7): the names without plates, over a 1 dp
        # shadow; a selected icon's accent plate and accent.2 edge (no bar);
        # photo.png cut, drawn dimmed (the R3 desktop column and tints).
        desk_icons) what="the desktop's icons (the Trash and six items in the R3 column, each with its bg.deep edge, the names with their shadow on the wallpaper, cut with '...', a cut item dimmed)" ;;
        desk_selected) what="two desktop icons selected (the accent plate and its accent.2 edge), the focus ring on one" ;;
        desk_band) what="box selection on the desktop (the band and the three icons it selects)" ;;
        desk_drop) what="a desktop folder icon as a drag's drop target (its surface.hover fill and accent frame)" ;;
        desk_rename) what="a desktop icon renamed (the text field at the grid's field place, the whole name selected)" ;;
        desk_full) what="the full Trash icon selected with the focus ring" ;;
        desk_ask) what="the desktop's dialog asking (Cancel with the ring, Delete hovered)" ;;
        *) what="the desktop's dialog with a message on two lines (OK hovered)" ;;
    esac
    if [ "$n" = same ]; then
        pass "[1.5] the scene $4 at $1x$2x$(($3 * 8)): $what equals tests/desktop_ref.py's rendering pixel for pixel"
    else
        fail "[1.5] the $4 scene at $1x$2x$(($3 * 8)): $n"
    fi
}
for mode in "800 600 4" "1024 768 4" "1280 800 3" "1920 1080 4" "2560 1440 4"; do
    for scene in desk_icons desk_selected desk_band desk_drop desk_rename desk_full desk_ask desk_message; do
        # shellcheck disable=SC2086
        desktop15_static $mode $scene
    done
done
CONTRAST15=$(python3 "$DREF" --contrast "$PAIRS15" 2>&1)
printf '%s\n' "$CONTRAST15" | sed 's/^/      /'
# 1.6a R3 (CHANGED, C-7): a selected desktop icon has no fill carried by an
# accent bar any more; its state is the accent plate's accent.2 edge, a
# state pair on bg.deep that must pass (it replaces the carried-bar line).
# R3-2: accent.2 has icon.tint.home's value (#22D3EE), so the tool names
# the pair by either row (the same pair, the same ratio); and the edge as
# drawn, at 0.75 over the plate, passes too (the plate edge line).
if [ "$(printf '%s\n' "$CONTRAST15" | tail -n 1)" = "CONTRAST result: PASS" ] &&
   printf '%s\n' "$CONTRAST15" | grep -qE '^CONTRAST tables: .*; [1-9][0-9]* distinct pairs from 8 scenes \(desk_ask desk_band desk_drop desk_full desk_icons desk_message desk_rename desk_selected\)$' &&
   printf '%s\n' "$CONTRAST15" | grep -qE '^CONTRAST pass state 22D3EE on 011239 .*: (accent\.2|icon\.tint\.home) on bg\.deep' &&
   printf '%s\n' "$CONTRAST15" | grep -qE '^CONTRAST pass plate edge >= 3:1: ' &&
   printf '%s\n' "$CONTRAST15" | grep -qE '^CONTRAST carried pass carried-pointer [0-9A-F]+ on [0-9A-F]+ .*: surface\.hover on bg\.deep'; then
    pass "[1.5] contrast: every colour pair the desktop's icons (their edges, names with their shadow, marks, the band, the rename field) and the desktop's dialog draw (five modes) is a row of the Design Guide's section 12 table with a passing ratio, recomputed from tokens.h; a selected icon's state carried by its plate's accent.2 edge (since 1.6a R3), a drop target's by the pointer"
else
    fail "[1.5] contrast: a colour pair of the S15b scenes is not in the Design Guide's section 12 table, does not pass, or a carried fill lacks its mark (see the CONTRAST lines)"
fi
echo "      [1.5] the S15b static section: $(( $(date +%s) - W15_T0 )) s (report only)"

# ---- 1.3 stage 8: the switch ----

section "[1.3] The splash-to-desktop handover and the VirtualBox desktop group's references (stage 8)"
# The handover's rule on the references themselves, in the five modes of the
# desktop's checks above: make-wallpaper.py's splash in its ready state
# against desktop_ref.py's desktop (tests/desktop_ref.py's handover_check):
# every difference inside the splash's M, the wordmark, the ready line, the
# desktop's faint logo or the taskbar (1.6a R1: a plain cut on the shared
# Glow; the M's box is counted, no longer judged) (the QEMU handover
# sections of parts 2 and 3 check the kernel's own two screens with the
# same rule). 1.6a R4-2c (CHANGED): the taskbar's box is joined with the
# floating taskbar's soft shadow, which reaches above the bar's strip (the
# same fact: only the allowed places differ).
HO=$(python3 - "$(dirname "$0")" <<'EOF' 2>&1
import sys
sys.path.insert(0, sys.argv[1])
sys.dont_write_bytecode = True
import desktop_ref as D
for w, h in ((800, 600), (1024, 768), (1280, 800), (1920, 1080), (2560, 1440)):
    md, out, b, first = D.handover_check(w, h, D.MW.splash(w, h, "ready"), D.desktop(w, h, D.FIXED_CLOCK))
    print("HANDOVER %dx%d m_box=%d,%d,%dx%d m_differ=%d outside=%d%s" % (
        (w, h) + b["m"] + (md, out, "" if first is None else " first outside at %d,%d" % first)))
EOF
)
sed 's/^/      /' <<< "$HO"
if [ "$(grep -cE '^HANDOVER [0-9]+x[0-9]+ m_box=[0-9]+,[0-9]+,[0-9]+x[0-9]+ m_differ=[0-9]+ outside=0$' <<< "$HO")" -eq 5 ]; then
    pass "[1.3] the handover on the references in five modes: make-wallpaper.py's ready state and desktop_ref.py's desktop differ only in the splash's M, the wordmark, the ready line, the desktop's faint logo and the taskbar with its shadow (a plain cut until R6, decision Q5)"
else
    fail "[1.3] the handover on the references: $(grep -vE 'm_differ=[0-9]+ outside=0$' <<< "$HO" | tr '\n' ' ')"
fi
# The VirtualBox desktop group's plan and references (tests/screen_ref.py;
# the group runs in stage 9, on the owner's host): the plan replays its steps
# through desktop_ref.py's model without an error, and after the run every
# shot gets its reference; here with a fixed usable memory (4095 MB). The
# graphics group's two references (the desktop at System ready, the Console
# window after clear) are made too, and the first equals the plan's "ready".
# 1.6a R4-2c (CHANGED): the clock's mask was 968 740 40 16 (the time's five
# cells at the bar's right); the clock is now in the floating taskbar, on
# two lines (the time, the date under it), so its whole box 560 709 48 32
# is masked (screen_ref.py's clock_mask; vbox-acceptance.ps1 reads it).
# 1.6a R4-3 (CHANGED): 581 709 48 32 (was 560): the App grid button after
# the tiles widens the centred bar by 42 dp, so its right end, and the
# clock in it, moves 21 px right.
# 1.6a S5-2 (CHANGED): 584 709 43 31 (was 581 709 48 32): the references are
# drawn with the interface font, as the ISO draws (they were in the bitmap
# font), so the clock's two lines are 43 px wide; the same box, measured with
# the font the kernel uses. DESKTOP_FONT: tests/qemu-lib.sh exports it.
VB=$OUT/vbox-desktop-ref
rm -rf "$VB" && mkdir -p "$VB"
SR=$(dirname "$0")/screen_ref.py
VBP=$(python3 "$SR" desktop-plan 1024 768 2>&1)
VBR=$(python3 "$SR" desktop-render 1024 768 "$VB" 4095 2>&1)
VBG=$( { python3 "$SR" desktop 1024 768 "$VB/desktop.rgb" && python3 "$SR" desktop-console 1024 768 "$VB/desktop-console.rgb"; } 2>&1)
grep -vE '^MOUSE ' <<< "$VBP" | tr '\n' '|' | sed 's/^/      plan: /'; echo
echo "      plan: $(grep -c '^MOUSE ' <<< "$VBP") mouse packets; $(grep -c '^REFERENCE ' <<< "$VBR") references rendered"
VB_SHOTS=$(grep -c '^SHOT ' <<< "$VBP")
VB_FILES=$(find "$VB" -name 'desktop-*.rgb' ! -name 'desktop-console.rgb' -size "$((1024 * 768 * 3))c" | wc -l)
if [ "$VB_SHOTS" -gt 0 ] && [ "$VB_FILES" -eq "$VB_SHOTS" ] && ! grep -q "ERROR" <<< "$VBP$VBR$VBG" &&
   grep -qxF "MASK 584 709 43 31 (the clock's cells)" <<< "$VBG" && cmp -s "$VB/desktop.rgb" "$VB/desktop-ready.rgb" &&
   [ "$(stat -c%s "$VB/desktop-console.rgb")" -eq $((1024 * 768 * 3)) ]; then
    pass "[1.3] the VirtualBox desktop group's plan replays through desktop_ref.py's model ($VB_SHOTS shots), each shot's reference is rendered, and the graphics group's references are made (the desktop at System ready equal to the plan's first)"
else
    fail "[1.3] the VirtualBox desktop group's plan or references: $VB_SHOTS shots, $VB_FILES references ($(grep -E 'ERROR' <<< "$VBP$VBR$VBG" | head -n 2 | tr '\n' ' '))"
fi

# ---- 0.7: CPUs that cannot run Madire OS ----

# no_lm_test <label> <expected message> <qemu binary> <args...>: the stub
# prints the message and halts before any mode switch. QEMU must still be
# running at the timeout (exit 124): with -no-reboot a triple fault would
# have ended the run early.
no_lm_test() {
    local label=$1 message=$2 bin=$3 rc
    shift 3
    section "[0.7] No 64-bit CPU: $label"
    local log=$OUT/serial-nolm-${label//[^a-z0-9]/-}.log
    rm -f "$log"
    timeout 6 "$bin" -display none -no-reboot -serial file:"$log" -m 32M -kernel "$KERNEL" \
        "$@" >/dev/null 2>&1
    rc=$?
    [ -f "$log" ] || : > "$log"
    expect_in_order "$log" "[0.7] $label: stub started, then refused the CPU" \
        "^boot32: start$" "^$message$"
    reject "$log" "boot32: CPUID ok|boot64|PANIC|System ready" \
                                                      "[0.7] $label: no mode switch attempted"
    if [ "$rc" -eq 124 ]; then pass "[0.7] $label: halted, still running at the timeout (no reset)"
    else fail "[0.7] $label: QEMU exited with $rc before the timeout (reset or crash)"; fi
}
NO_LM="Madire OS needs a 64-bit \(x86-64\) CPU: long mode not supported\. Halted\."
NO_PAE="Madire OS needs a 64-bit \(x86-64\) CPU: PAE not supported\. Halted\."
no_lm_test "qemu32"         "$NO_LM"  qemu-system-x86_64 -cpu qemu32
no_lm_test "i386"           "$NO_LM"  qemu-system-i386
no_lm_test "486"            "$NO_LM"  qemu-system-x86_64 -cpu 486
no_lm_test "qemu64 no lm"   "$NO_LM"  qemu-system-x86_64 -cpu qemu64,-lm
no_lm_test "qemu64 no pae"  "$NO_PAE" qemu-system-x86_64 -cpu qemu64,-pae

# ---- 1.6 stage 2: the desktop's keys ----

section "[1.6] The desktop's keys: type-to-select and Ctrl+Alt+T (stage 2, sessions K1 and K2)"
# docs/plans/1.6.md S2 (decision 14, corrections P4-P8). With no window
# focused a key goes to the desktop's icons only (deskkeys_route): a letter
# or a digit (no Ctrl, no Alt) selects the next icon whose name starts with
# it (type-to-select, wrapping, the Trash as "Trash"); any other key opens
# nothing. Ctrl+Alt+T opens the Console window (or shows it again), except
# with the power dialog open, during Alt+Tab, with the Console window
# focused, or during a drag or a box selection (proposal (b)); a menu, the
# M panel and the taskbar's focus close first. The desktop's question
# dialog keeps every key. K1 (Live, one boot): first the D15 additions (x,
# Space, Enter, Esc, Tab, F1, Ctrl+B, Alt+A and ; with only the Trash open
# nothing); Ctrl+Alt+T; the Desktop items Alpha, apple, Beta, beta and Docs
# made in the console with notes.txt, beta and notes.txt then renamed in the
# desktop's rename field to "beta 2" and "9 notes.txt" (the shell has no
# quoting: a name with a space comes from the field; the letters typed
# there go into the field, not to type-to-select); the selection by letters;
# Enter opens beta 2; then each state. K2 (Disk mode): the Desktop folder
# read from the disk, letters select, Enter with nothing selected opens
# nothing, Ctrl+Alt+T opens the Console window; Shut down from the power
# dialog, e2fsck -fn reports nothing. Waits are on exact lines (wait:), the
# keys' lines read with keylog.
K16_T0=$(date +%s)
K16_D=/home/user/Desktop
K16_K1=$OUT/serial-deskkeys-k1.log
K16_K2=$OUT/serial-deskkeys-k2.log
k16_read() { printf 'Files: desktop: %s read: %s items (%s shown), the Trash %s' "$K16_D" "$1" "$1" "$2"; }
# k16_ws <n> <qmp_desktop output>: screen n equals the model's reference.
k16_ws() { grep -qE "^WSCREEN $1 size=1024x768 differ=0 " <<< "$2"; }
# k16_order <log> <line>...: the lines, each exactly, in this order (given
# through the environment: awk -v would change their backslashes).
k16_order() {
    local log=$1
    shift
    K16_WANT="$(printf '%s\n' "$@")" awk 'BEGIN { n = split(ENVIRON["K16_WANT"], w, "\n"); if (w[n] == "") n--; k = 1 }
         k <= n && $0 == w[k] { k++ } END { exit !(k > n) }' "$log"
}
# k16_rorder <log> <ERE>...: lines matching the expressions, in this order.
k16_rorder() {
    local log=$1
    shift
    K16_WANT="$(printf '%s\n' "$@")" awk 'BEGIN { n = split(ENVIRON["K16_WANT"], w, "\n"); if (w[n] == "") n--; k = 1 }
         k <= n && $0 ~ w[k] { k++ } END { exit !(k > n) }' "$log"
}
# k16_health <log> <output>: the model's window and menu lines equal the
# kernel's, every packet exact, no panic, failure or dropped event.
k16_health() {
    grep -qE "^EVENTS predicted=([0-9]+) logged=\1 same=yes$" <<< "$2" &&
        grep -qE "^MENUS predicted=([0-9]+) logged=\1 same=yes$" <<< "$2" &&
        grep -qE "^PACKETS sent=([0-9]+) exact=\1$" <<< "$2" && ! grep -q "qmp_desktop: ERROR" <<< "$2" &&
        [ -s "$1" ] && ! grep -qE "PANIC|FAILED|events dropped" "$1"
}
# k16_between <log> <from line> <to line>: the lines after the first <from>
# up to the first <to> after it (exact lines; empty if either is missing).
k16_between() {
    FROM="$2" TO="$3" awk '!on && $0 == ENVIRON["FROM"] { on = 1; next } on && $0 == ENVIRON["TO"] { done = 1; exit }
        on { buf = buf $0 "\n" } END { if (done) printf "%s", buf }' "$1"
}
# k16_sels: the "files: desk state" lines read on stdin as sel:cursor, each
# change once.
k16_sels() {
    awk '/^files: desk state / { s = $5 ":" $6; sub(/sel=/, "", s); sub(/cursor=/, "", s)
        if (s != last) { printf "%s ", s; last = s } }'
}
K16_MK="type:mkdir $K16_D/Alpha{ret}mkdir $K16_D/apple{ret}mkdir $K16_D/Beta{ret}mkdir $K16_D/beta{ret}"
K16_MK="${K16_MK}mkdir $K16_D/Docs{ret}echo nine > $K16_D/notes.txt{ret}echo k16-made{ret}"
K16_OPENED="Desktop: Ctrl+Alt+T opened the Console window"
K16_SHOWED="Desktop: Ctrl+Alt+T showed the Console window"
K16_SHOWED_RE='^Desktop: Ctrl\+Alt\+T showed the Console window$'
# K16_NOTHING: what a key that opens nothing must not log (a window opened,
# restored or focused, the Console's lines, a menu or the M panel opened,
# Files reading a folder or opening an icon).
K16_NOTHING="^(desktop: (open|restore|focus) |Desktop: (Ctrl\+Alt\+T|a key) (opened|showed)|console: started"
K16_NOTHING="$K16_NOTHING|desktop: menu .* opened|Files: (read |desktop: '.*' opened))"
# k16_quiet <log> <ERE>: from the first line matching <ERE> up to the next
# "desktop: shortcut Ctrl+Alt+T", the key a pressed and nothing changed (no
# icon state, no menu closed, no window opened, focused or restored, no
# taskbar focus left, no Desktop: line).
k16_quiet() {
    AT="$2" awk '!on && $0 ~ ENVIRON["AT"] { on = 1; next }
        on && $0 == "desktop: shortcut Ctrl+Alt+T" { done = 1; exit }
        on && /^key: press sc=0x1e / { a = 1 }
        on && /^(files: desk state |desktop: (menu .* closed|open |restore |focus |taskbar focus left)|Desktop: )/ { bad = 1 }
        END { exit !(done && a && !bad) }' "$1"
}
K16_ASK="Files: the desktop asks 'Delete '9 notes.txt' permanently?' (Delete, Cancel)"
desktop_iso "deskkeys1" "test=desktop livehome desktoplog mouselog keylog" ""
DT_OUT=""
if [ -n "$DT_ISO" ]; then
    DT_UNTIL="" desktop_boot "$K16_K1" "$DT_ISO" 1024x768 ready rel:-1000,-1000 "wait:$(k16_read 0 empty)" fsync \
        "kseq:x,spc,ret,esc,tab,f1,ctrl:down,b,ctrl:up,alt:down,a,alt:up,semicolon" fsync \
        "type:{ctrl+alt+t}" "$K16_MK" "wait:k16-made" \
        to:min@Console click "wait:$(k16_read 6 empty)" fsync \
        to:dicon@4 click "kseq:f2" fsync "type:beta 2{ret}" "wait:Files: desktop: 'beta' renamed to 'beta 2'" \
        "utop:Undo Rename|" "wait:$(k16_read 6 empty)" fsync \
        to:dicon@6 click "kseq:f2" fsync "type:9 notes.txt{ret}" "wait:Files: desktop: 'notes.txt' renamed to '9 notes.txt'" \
        "wait:$(k16_read 6 empty)" fsync \
        to:dspace click fsync "kseq:home,a" fsync wshot \
        "kseq:a,a,shift:down,a,shift:up,9,t,z,shift:down,b,shift:up,b" fsync \
        "kseq:ret" "wait:Files: desktop: 'beta 2' opened" fopen \
        "wait:Files: read $K16_D/beta 2: 0 entries in 1 holds of at most 16, 0 shown" fsync \
        "kseq:a" fsync "type:{ctrl+alt+t}" fsync \
        "type:echo k16a{ctrl+alt+t}b{ret}" "wait:k16ab" \
        to:min@Console click fsync to:close@Files click fsync \
        to:dspace rpress rrelease fsync "kseq:a" fsync wshot "type:{ctrl+alt+t}" fsync \
        to:min@Console click fsync to:m click fsync "kseq:a" fsync "type:{ctrl+alt+t}" fsync \
        to:min@Console click fsync "kseq:meta_l:down,t,meta_l:up" fsync "kseq:a" fsync "type:{ctrl+alt+t}" fsync \
        to:min@Console click fsync to:m click "to:row@Power..." click fsync "type:{ctrl+alt+t}" fsync "kseq:esc" fsync \
        to:dicon@6 click "kseq:shift:down,delete,shift:up" "wait:$K16_ASK" fsync "type:{ctrl+alt+t}" fsync \
        "kseq:esc" "wait:Desktop: dialog closed (Cancel)" fsync \
        "kseq:alt:down,tab,ctrl:down,t,ctrl:up,alt:up" fsync \
        to:min@Console click fsync to:dspace press to:dicon@1 fsync "type:{ctrl+alt+t}" fsync release fsync \
        "type:{ctrl+alt+t}" fsync "kseq:alt:down,f4,alt:up" fsync "type:{ctrl+alt+t}" fsync \
        "type:echo k16-end{ret}" "wait:k16-end"
else : > "$K16_K1"; fi
K16_O1=$DT_OUT
grep -E "^(Files: desktop|Desktop: |desktop: (shortcut|menu|dialog|taskbar focus|open|close|minimise|restore|focus) |files: desk (state|item) |key: press |k16)" "$K16_K1" |
    head -n 140 | sed 's/^/      /'
grep -E "^(WSCREEN|EVENTS|MENUS|PACKETS|qmp_desktop)" <<< "$K16_O1" | sed 's/^/      K1: /'
K16_FIRST=$(grep -nxF "desktop: shortcut Ctrl+Alt+T" "$K16_K1" | head -n 1 | cut -d: -f1)
K16_PRE=$(head -n "$(( ${K16_FIRST:-1} - 1 ))" "$K16_K1")
K16_SELS=$(k16_between "$K16_K1" "Files: desktop: 'notes.txt' renamed to '9 notes.txt'" "Files: desktop: 'beta 2' opened" | k16_sels)
K16_NOPEN=$(grep -cxF "$K16_OPENED" "$K16_K1")
K16_NSHOW=$(grep -cxF "$K16_SHOWED" "$K16_K1")
echo "      K1: first Ctrl+Alt+T at line ${K16_FIRST:-none}; opened $K16_NOPEN, showed $K16_NSHOW; selections: $K16_SELS"
# (1) The D15 additions: each key reached the kernel (keylog) and none opened
# anything; then Ctrl+Alt+T (its own key line) opened the Console window once.
if [ -n "$K16_FIRST" ] && grep -qxF "$(k16_read 0 empty)" <<< "$K16_PRE" &&
   k16_rorder <(printf '%s\n' "$K16_PRE") '^key: press sc=0x2d ' '^key: press sc=0x39 ' \
       '^key: press sc=0x1c ' '^key: press sc=0x01 ' '^key: press sc=0x0f ' '^key: press sc=0x3b ' '^key: press sc=0x30 ' \
       '^key: press sc=0x1e ' '^key: press sc=0x27 ' '^key: press sc=0x14 key=CHAR ' &&
   ! grep -qE "$K16_NOTHING" <<< "$K16_PRE" &&
   k16_order "$K16_K1" "desktop: shortcut Ctrl+Alt+T" "$K16_OPENED" "console: started" && [ "$K16_NOPEN" -eq 1 ]; then
    pass "[1.6] Desktop (D15 additions): with no window focused and only the Trash, x, Space, Enter, Esc, Tab, F1, Ctrl+B, Alt+A and ; reach the kernel and open nothing; Ctrl+Alt+T then opens the Console window, where the console starts (opened once)"
else
    fail "[1.6] Desktop: the keys before Ctrl+Alt+T: $(grep -E '^(key: press|desktop: (open|restore|focus) |Desktop: (Ctrl|a key)|console: started)' <<< "$K16_PRE" | head -n 14 | tr '\n' ' ') opened $K16_NOPEN"
fi
# (2) The items read; the rename field takes the letters typed in it.
if k16_order "$K16_K1" "$(k16_read 6 empty)" "files: desk item 1 D Alpha" "files: desk item 2 D apple" "files: desk item 3 D Beta" \
       "files: desk item 4 D beta" "files: desk item 5 D Docs" "files: desk item 6 F notes.txt" \
       "Files: desktop: 'beta' renamed to 'beta 2'" "files: desk item 4 D beta 2" \
       "Files: desktop: 'notes.txt' renamed to '9 notes.txt'" "files: desk item 6 F 9 notes.txt"; then
    pass "[1.6] Desktop: Alpha, apple, Beta, beta, Docs and notes.txt read as icons (folders first, by name, case ignored); in the rename field (F2) the letters typed go into the field, not to type-to-select: beta renamed 'beta 2', notes.txt renamed '9 notes.txt'"
else
    fail "[1.6] Desktop: the items or the renames: $(grep -E "^(files: desk item |Files: desktop: '.*' renamed)" "$K16_K1" | head -n 10 | tr '\n' ' ')"
fi
# (3) Type-to-select: Home (the Trash), a, a, a, Shift+A, 9, t, z, Shift+B, b.
if [[ "$K16_SELS" =~ (^|\ )0:0\ 1:1\ 2:2\ 1:1\ 2:2\ 6:6\ 0:0\ 3:3\ 4:4\ $ ]] &&
   grep -qE '^files: desk state n=7 sel=1 cursor=1 ring=1 ' "$K16_K1" && k16_ws 1 "$K16_O1"; then
    pass "[1.6] Desktop (type-to-select): with no window focused a a a select Alpha, apple, Alpha; Shift+A selects apple; 9 selects '9 notes.txt'; t the Trash (wrapping); z changes nothing; Shift+B selects Beta and b 'beta 2' (each alone, with the focus ring: the screen pixel for pixel)"
else
    fail "[1.6] Desktop: type-to-select: $K16_SELS $(grep -E '^(WSCREEN 1 |qmp_desktop)' <<< "$K16_O1" | tr '\n' ' ')"
fi
# (4) Enter opens the selected icon.
if k16_order "$K16_K1" "Files: desktop: 'beta 2' opened" "Files: read $K16_D/beta 2: 0 entries in 1 holds of at most 16, 0 shown"; then
    pass "[1.6] Desktop: Enter opens the icon type-to-select selected (beta 2 opened in Files)"
else
    fail "[1.6] Desktop: Enter on beta 2: $(grep -E "^Files: (desktop: '.*' opened|read $K16_D/)" "$K16_K1" | head -n 3 | tr '\n' ' ')"
fi
# (5) Files focused: a goes to Files (the desktop's selection unchanged);
# Ctrl+Alt+T shows the Console window again (it was minimised).
K16_FOC=$(k16_between "$K16_K1" "Files: read $K16_D/beta 2: 0 entries in 1 holds of at most 16, 0 shown" "$K16_SHOWED")
if [ -n "$K16_FOC" ] && grep -qE '^key: press sc=0x1e ' <<< "$K16_FOC" &&
   ! grep -E '^files: desk state ' <<< "$K16_FOC" | grep -qvE ' sel=4 cursor=4 ' &&
   grep -qxF "desktop: shortcut Ctrl+Alt+T" <<< "$K16_FOC"; then
    pass "[1.6] Desktop: with Files focused a goes to Files (the desktop's selection stays beta 2) and Ctrl+Alt+T shows the Console window again, not typed"
else
    fail "[1.6] Desktop: Files focused: $(grep -E '^(key: press sc=0x1e|files: desk state|desktop: shortcut)' <<< "$K16_FOC" | head -n 4 | tr '\n' ' ')"
fi
# (6) The Console window focused: the letters are typed, Ctrl+Alt+T is
# ignored (desktoplog) and not typed.
if k16_order "$K16_K1" "desktop: shortcut Ctrl+Alt+T ignored (the Console window is focused)" "k16ab" &&
   ! grep -qE '^k16a.+b$' "$K16_K1"; then
    pass "[1.6] Desktop: with the Console window focused letters are typed and Ctrl+Alt+T is ignored, not typed (echo k16ab gives k16ab)"
else
    fail "[1.6] Desktop: the Console focused: $(grep -E '^(desktop: shortcut Ctrl\+Alt\+T ignored|k16a)' "$K16_K1" | head -n 3 | tr '\n' ' ')"
fi
# (7) A menu, the M panel, the taskbar's focus: a does nothing (no
# selection, the menu or the focus stays); Ctrl+Alt+T closes them and
# shows the Console window (the screen with the menu open after a, pixel
# for pixel).
if k16_rorder "$K16_K1" '^desktop: menu desktop opened by the mouse ' '^key: press sc=0x1e ' '^desktop: shortcut Ctrl\+Alt\+T$' \
       "$K16_SHOWED_RE" '^desktop: menu desktop closed' \
       '^desktop: menu M panel opened by the mouse ' '^key: press sc=0x1e ' '^desktop: shortcut Ctrl\+Alt\+T$' "$K16_SHOWED_RE" \
       '^desktop: menu M panel closed' \
       '^desktop: taskbar focus 0 ' '^key: press sc=0x1e ' '^desktop: shortcut Ctrl\+Alt\+T$' "$K16_SHOWED_RE" \
       '^desktop: taskbar focus left$' &&
   k16_quiet "$K16_K1" '^desktop: menu desktop opened by the mouse ' && k16_quiet "$K16_K1" '^desktop: menu M panel opened by the mouse ' &&
   k16_quiet "$K16_K1" '^desktop: taskbar focus 0 ' && k16_ws 2 "$K16_O1"; then
    pass "[1.6] Desktop: with the desktop's menu, the M panel or the taskbar's focus, a does nothing (the menu still open after it: the screen pixel for pixel) and Ctrl+Alt+T closes the menu or leaves the focus, then shows the Console window"
else
    fail "[1.6] Desktop: menu, M panel, taskbar: $(grep -E '^(desktop: (menu|taskbar focus|shortcut) |Desktop: Ctrl)' "$K16_K1" | sed -n '4,20p' | tr '\n' ' ')"
fi
# (8) Ctrl+Alt+T does nothing with the power dialog, the question dialog,
# during Alt+Tab or a box selection.
K16_Q=$(k16_between "$K16_K1" "$K16_ASK" "Desktop: dialog closed (Cancel)")
if k16_order "$K16_K1" "desktop: shortcut Ctrl+Alt+T ignored (the power dialog is open)" "$K16_ASK" \
       "Desktop: dialog closed (Cancel)" "desktop: shortcut Ctrl+Alt+T ignored (Alt+Tab is switching)" \
       "desktop: shortcut Ctrl+Alt+T ignored (a drag is in progress)" &&
   [ -n "$K16_Q" ] && grep -qE '^key: press sc=0x14 ' <<< "$K16_Q" && ! grep -qE '^desktop: shortcut |^Desktop: Ctrl' <<< "$K16_Q"; then
    pass "[1.6] Desktop: Ctrl+Alt+T is ignored with the power dialog open, during Alt+Tab and during a box selection (each logged with its reason), and the desktop's question dialog keeps it"
else
    fail "[1.6] Desktop: the refusals: $(grep -E '^desktop: shortcut Ctrl\+Alt\+T ignored' "$K16_K1" | tr '\n' ' ') question: $(grep -cE '^desktop: shortcut ' <<< "$K16_Q")"
fi
# (9) Alt+F4 closes the Console window and Ctrl+Alt+T shows it again; one
# opened line, six showed lines; the model's lines equal the kernel's.
if k16_rorder "$K16_K1" "$K16_SHOWED_RE" '^desktop: close Console \(Alt\+F4\)$' '^desktop: shortcut Ctrl\+Alt\+T$' "$K16_SHOWED_RE" '^k16-end$' &&
   [ "$K16_NOPEN" -eq 1 ] && [ "$K16_NSHOW" -eq 6 ] && ! grep -qE '^madire> (x|t)' "$K16_K1" && k16_health "$K16_K1" "$K16_O1"; then
    pass "[1.6] Desktop: after Alt+F4 Ctrl+Alt+T shows the Console window again (opened once, shown again six times); the model's window and menu lines equal the kernel's, no panic or dropped event"
else
    fail "[1.6] Desktop: Alt+F4 then Ctrl+Alt+T, or the boot's health: opened $K16_NOPEN showed $K16_NSHOW $(grep -E '^(EVENTS|MENUS|PACKETS|qmp_desktop)' <<< "$K16_O1" | tr '\n' ' ')"
fi
# K2: Disk mode, a marked read-write disk whose Desktop holds Alpha,
# "beta 2" and "9 notes.txt" (names with spaces made on the image).
K16_W=$OUT/deskkeys
rm -rf "${K16_W:?}" && mkdir -p "$K16_W/tree/user/Desktop/Alpha" "$K16_W/tree/user/Desktop/beta 2"
for d in Documents Downloads Pictures Music Videos; do mkdir -p "$K16_W/tree/user/$d"; done
printf 'nine\n' > "$K16_W/tree/user/Desktop/9 notes.txt"
K16_OK=1
disk_mkfs "$K16_W/fs.img" 24576 1024 256 256 "$K16_W/tree" > "$K16_W/mkfs.txt" 2>&1 &&
    disk_image mbr "$K16_W/fs.img" "$K16_W/disk.img" > /dev/null 2>&1 || K16_OK=0
desktop_iso "deskkeys2" "test=desktop desktoplog mouselog keylog" ""
DT_OUT=""; DT_EXITED=no
if [ -n "$DT_ISO" ] && [ "$K16_OK" -eq 1 ]; then
    DT_DISK="$K16_W/disk.img" desktop_boot_end "$K16_K2" "$DT_ISO" 1024x768 ready rel:-1000,-1000 \
        "wait:$(k16_read 3 empty)" fsync "kseq:ret" fsync "kseq:b" fsync "kseq:9" fsync \
        "type:{ctrl+alt+t}" "type:echo k16-disk{ret}" "wait:k16-disk" \
        to:min@Console click fsync to:m click "to:row@Power..." click "to:btn@Shut down" click "wait:Power: shutting down (Disk mode)"
else : > "$K16_K2"; fi
K16_O2=$DT_OUT
grep -E "^(Files: desktop|Desktop: |desktop: (shortcut|open) |files: desk (state|item) |Power: |ext2: save before power-off|k16)" "$K16_K2" |
    head -n 40 | sed 's/^/      /'
grep -E "^(WSCREEN|EVENTS|MENUS|PACKETS|qmp_desktop)" <<< "$K16_O2" | sed 's/^/      K2: /'
K16_P=$K16_W/part.img
disk_image extract "$K16_W/disk.img" "$K16_P" > /dev/null 2>&1 || K16_OK=0
K16_DESK=$(disk_debugfs "$K16_P" "ls -p /user/Desktop" | awk -F/ 'NF >= 7 && $6 != "." && $6 != ".." { print $6 }' | LC_ALL=C sort | tr '\n' '|')
K16_FSCK=$(disk_fsck "$K16_P"); K16_FRC=$?
K16_FX=$(grep -vE '^(e2fsck [0-9]+\.[0-9]+.*|Pass [1-5]: .*|madire-test: [0-9]+/[0-9]+ files \(.*\), [0-9]+/[0-9]+ blocks|)$' <<< "$K16_FSCK")
K16_SELS2=$(k16_between "$K16_K2" "files: desk item 3 F 9 notes.txt" "desktop: shortcut Ctrl+Alt+T" | k16_sels)
echo "      K2 on disk: Desktop [$K16_DESK]; e2fsck -fn exit $K16_FRC${K16_FX:+: $K16_FX}; selections: $K16_SELS2; QEMU exited by itself: $DT_EXITED"
if [ "$K16_OK" -eq 1 ] && k16_order "$K16_K2" "$(k16_read 3 empty)" "files: desk item 1 D Alpha" "files: desk item 2 D beta 2" \
       "files: desk item 3 F 9 notes.txt" && [[ "$K16_SELS2" =~ (^|\ )2:2\ 3:3\ $ ]] &&
   ! grep -qE "^Files: desktop: '.*' opened" "$K16_K2"; then
    pass "[1.6] Desktop (Disk mode): the Desktop folder on the disk read as icons (Alpha, 'beta 2', '9 notes.txt'); Enter with nothing selected opens nothing; b selects 'beta 2', 9 selects '9 notes.txt'"
else
    fail "[1.6] Desktop (Disk mode): the icons or the letters: $(grep -E '^(files: desk item |Files: desktop: )' "$K16_K2" | head -n 5 | tr '\n' ' ') selections: $K16_SELS2"
fi
K16_KPRE=$(k16_between "$K16_K2" "$(k16_read 3 empty)" "desktop: shortcut Ctrl+Alt+T")
if [ -n "$K16_KPRE" ] && ! grep -qE "$K16_NOTHING" <<< "$K16_KPRE" &&
   k16_order "$K16_K2" "desktop: shortcut Ctrl+Alt+T" "$K16_OPENED" "console: started" "k16-disk" &&
   [ "$(grep -cxF "$K16_OPENED" "$K16_K2")" -eq 1 ] && k16_health "$K16_K2" "$K16_O2"; then
    pass "[1.6] Desktop (Disk mode): Ctrl+Alt+T opens the Console window, where the console starts (nothing opened it before); the model's window and menu lines equal the kernel's, no panic"
else
    fail "[1.6] Desktop (Disk mode): Ctrl+Alt+T: $(grep -E '^(desktop: (shortcut|open) |Desktop: |console: started)' "$K16_K2" | head -n 4 | tr '\n' ' ') $(grep -E '^(EVENTS|MENUS|PACKETS|qmp_desktop)' <<< "$K16_O2" | tr '\n' ' ')"
fi
if [ "$K16_OK" -eq 1 ] && [ "$DT_EXITED" = yes ] && grep -qxF "Power: shutting down (Disk mode)" "$K16_K2" &&
   grep -qE '^ext2: save before power-off: done in [0-9]+ ms .*; the volume marked clean$' "$K16_K2" &&
   [ "$K16_DESK" = "9 notes.txt|Alpha|beta 2|" ] && [ "$K16_FRC" -eq 0 ] && [ -z "$K16_FX" ]; then
    pass "[1.6] Desktop (Disk mode): Shut down from the power dialog saves first (the volume marked clean) and QEMU exits by itself; the Desktop folder on the disk is unchanged and e2fsck -fn reports nothing"
else
    fail "[1.6] Desktop (Disk mode): the shutdown or the disk: exited $DT_EXITED, Desktop [$K16_DESK], e2fsck -fn exit $K16_FRC${K16_FX:+: $K16_FX}"
fi
echo "      [1.6] the S2 K1 and K2 section: $(( $(date +%s) - K16_T0 )) s (report only)"

# ---- 1.6 stage 3: undo and redo ----

section "[1.6] Undo and redo: Ctrl+Z, Ctrl+Y and the menu rows (stage 3, sessions U1-U4)"
# docs/plans/1.6.md C3 and H1 (P11-P13). U1 (Live, the desktop, no window
# focused: the Console window minimised): a rename undone (Ctrl+Z) and
# redone (Ctrl+Y); New Folder undone (empty: removed) and redone; New File
# renamed nf.txt, text added in the Console, the rename undone, then New
# File's undo refused (changed: the desktop's message, its full list in
# dmesg); two items moved to the Trash, undone (both back, no info file
# left) and redone; an icon dragged into a folder, the move undone with the
# menu's Undo row; the desktop menu's rows at each step (none at the start,
# Redo alone, Undo and Redo: the screens pixel for pixel, the model's rows
# from utop:).
# 1.6a R2 (CHANGED, C5): in Inter "New Folder" fits the rename field, so
# its "files: desk field" line gives first 0 (in the bitmap font 2; also U3).
U16_T0=$(date +%s)
U16_D=/home/user/Desktop
U16_U1=$OUT/serial-undo-u1.log
u16_read() { printf 'Files: desktop: %s read: %s items (%s shown), the Trash %s' "$U16_D" "$1" "$1" "$2"; }
u16_ws() { grep -qE "^WSCREEN $1 size=1024x768 differ=0 " <<< "$2"; }
U16_SET1="type:mkdir $U16_D/Box{ret}{wait:1}echo alpha > $U16_D/a.txt{ret}{wait:1}"
U16_SET1="${U16_SET1}echo beta > $U16_D/b.txt{ret}{wait:1}echo gamma > $U16_D/c.txt{ret}{wait:1}"
U16_TRINFO=/home/user/.local/share/Trash/info
desktop_iso "undo1" "test=desktop livehome desktoplog mouselog" ""
DT_OUT=""
if [ -n "$DT_ISO" ]; then
    DT_UNTIL="" desktop_boot "$U16_U1" "$DT_ISO" 1024x768 ready rel:-1000,-1000 "type:{ctrl+alt+t}" "$U16_SET1" \
        to:min@Console click "wait:$(u16_read 4 empty)" fsync \
        to:dspace rpress rrelease fsync wshot "kseq:esc" fsync \
        to:dicon@2 click "kseq:f2" fsync "type:d.txt{ret}" "wait:Files: desktop: 'a.txt' renamed to 'd.txt'" \
        "utop:Undo Rename|" "wait:$(u16_read 4 empty)" fsync \
        "kseq:ctrl:down,z,ctrl:up" "wait:Files: undo: Rename of 1 items: 1 undone, 0 skipped" "utop:|Redo Rename" fsync \
        to:dspace rpress rrelease fsync wshot "kseq:esc" fsync \
        "kseq:ctrl:down,y,ctrl:up" "wait:Files: redo: Rename of 1 items: 1 redone, 0 skipped" "utop:Undo Rename|" fsync \
        to:dspace rpress rrelease to:row@New to:row@Folder click "wait:Files: desktop: folder 'New Folder' made in $U16_D" \
        "utop:Undo New Folder|" "wait:$(u16_read 5 empty)" "wait:files: desk field 10 0 1 New Folder" \
        "type:abcdefghijklmnopqrstuvwxyz" "wait:files: desk field 26 17 0 abcdefghijklmnopqrstuvwxyz" "kseq:esc" fsync \
        "kseq:ctrl:down,z,ctrl:up" "wait:Files: undo: New Folder of 1 items: 1 undone, 0 skipped" \
        "utop:Undo Rename|Redo New Folder" "wait:$(u16_read 4 empty)" fsync \
        to:dspace rpress rrelease fsync wshot "kseq:esc" fsync \
        "kseq:ctrl:down,y,ctrl:up" "wait:Files: redo: New Folder of 1 items: 1 redone, 0 skipped" \
        "utop:Undo New Folder|" "wait:$(u16_read 5 empty)" fsync \
        to:dspace rpress rrelease to:row@New to:row@Folder to:row@File click "wait:Files: desktop: file 'New File.txt' made in $U16_D" \
        "wait:$(u16_read 6 empty)" fsync "type:nf.txt{ret}" "wait:Files: desktop: 'New File.txt' renamed to 'nf.txt'" \
        "utop:Undo Rename|" "wait:$(u16_read 6 empty)" fsync \
        "type:{ctrl+alt+t}" "type:echo x > $U16_D/nf.txt{ret}{wait:1}echo u16-x{ret}" "wait:u16-x" \
        to:min@Console click fsync \
        "kseq:ctrl:down,z,ctrl:up" "wait:Files: undo: Rename of 1 items: 1 undone, 0 skipped" \
        "utop:Undo New File|Redo Rename" "wait:$(u16_read 6 empty)" fsync \
        "kseq:ctrl:down,z,ctrl:up" "wait:Files: undo: New File of 1 items: 0 undone, 1 skipped" fsync \
        "kseq:esc" "wait:Desktop: dialog closed (OK)" "utop:Undo New Folder|Redo Rename" fsync \
        to:dicon@3 click "kseq:ctrl:down" to:dicon@4 click "kseq:ctrl:up" "kseq:delete" \
        "wait:Files: 2 items moved to the Trash" "utop:Undo Move to Trash|" "wait:$(u16_read 4 full)" fsync \
        "kseq:ctrl:down,z,ctrl:up" "wait:Files: undo: Move to Trash of 2 items: 2 undone, 0 skipped" \
        "utop:Undo New Folder|Redo Move to Trash" "wait:$(u16_read 6 empty)" fsync \
        "type:{ctrl+alt+t}" "type:ls $U16_TRINFO{ret}{wait:1}echo u16-ls{ret}" "wait:u16-ls" to:min@Console click fsync \
        "kseq:ctrl:down,y,ctrl:up" "wait:Files: redo: Move to Trash of 2 items: 2 redone, 0 skipped" \
        "utop:Undo Move to Trash|" "wait:$(u16_read 4 full)" fsync \
        to:dspace click to:dicon@3 press to:dicon@1 fsync release "wait:Files: 1 item dropped into $U16_D/Box (move)" \
        "utop:Undo Move|" "wait:$(u16_read 3 full)" fsync \
        to:dspace rpress rrelease fsync wshot "to:row@Undo Move" click \
        "wait:Files: undo: Move of 1 items: 1 undone, 0 skipped" "utop:Undo Move to Trash|Redo Move" \
        "wait:$(u16_read 4 full)" fsync \
        "type:{ctrl+alt+t}" "type:echo u16-end{ret}" "wait:u16-end"
else : > "$U16_U1"; fi
U16_O1=$DT_OUT
grep -E "^(Files: (undo|redo|Undid|Redid|desktop: '|desktop: (file|folder) |[0-9]+ items? (moved|dropped))|Desktop: dialog|desktop: menu desktop|madire> (ls|echo x))" "$U16_U1" |
    head -n 80 | sed 's/^/      /'
grep -E "^(WSCREEN|EVENTS|MENUS|PACKETS|qmp_desktop)" <<< "$U16_O1" | sed 's/^/      U1: /'
# u16_order <log> <line>...: the lines, each exactly, in this order;
# u16_rorder <log> <ERE>...: lines matching the expressions, in this order
# (given through the environment: awk -v would change their backslashes).
u16_order() {
    local log=$1
    shift
    U16_WANT="$(printf '%s\n' "$@")" awk 'BEGIN { n = split(ENVIRON["U16_WANT"], w, "\n"); if (w[n] == "") n--; k = 1 }
         k <= n && $0 == w[k] { k++ } END { exit !(k > n) }' "$log"
}
u16_rorder() {
    local log=$1
    shift
    U16_WANT="$(printf '%s\n' "$@")" awk 'BEGIN { n = split(ENVIRON["U16_WANT"], w, "\n"); if (w[n] == "") n--; k = 1 }
         k <= n && $0 ~ w[k] { k++ } END { exit !(k > n) }' "$log"
}
# u16_health <log> <output>: the model's window and menu lines equal the
# kernel's, every packet exact, no panic, failure or dropped event.
u16_health() {
    grep -qE "^EVENTS predicted=([0-9]+) logged=\1 same=yes$" <<< "$2" &&
        grep -qE "^MENUS predicted=([0-9]+) logged=\1 same=yes$" <<< "$2" &&
        grep -qE "^PACKETS sent=([0-9]+) exact=\1$" <<< "$2" && ! grep -q "qmp_desktop: ERROR" <<< "$2" &&
        [ -s "$1" ] && ! grep -qE "PANIC|FAILED|events dropped" "$1"
}
# u16_between <log> <from line> <to line>: the lines after the first <from>
# up to the first <to> after it (exact lines; empty if either is missing).
u16_between() {
    FROM="$2" TO="$3" awk '!on && $0 == ENVIRON["FROM"] { on = 1; next } on && $0 == ENVIRON["TO"] { done = 1; exit }
        on { buf = buf $0 "\n" } END { if (done) printf "%s", buf }' "$1"
}
U16_MENU='^desktop: menu desktop opened by the mouse at \([0-9]+, [0-9]+\) '
U16_REC="Files: undo: recorded"
# (1) A rename undone and redone; the menu's rows: none before any action,
# Redo Rename alone after the undo; a full success shows no dialog.
# 1.6a D2 (CHANGED): 264x242 -> 264x278, 287 -> 323, 323 -> 359, one bit
# more each (the desktop menu is View, Sort by, Refresh, Paste, New, Open
# Console, About Madire OS); the same facts: Paste alone greyed, one row
# more on top with Undo or Redo, two with both.
if u16_rorder "$U16_U1" "${U16_MENU}264x278, greyed 0001000 ticked 0000000\$" \
       "^Files: desktop: 'a\\.txt' renamed to 'd\\.txt'\$" "^$U16_REC Rename of 1 items in $U16_D \\(1 in the history, " \
       '^Files: undo: Rename of 1 items: 1 undone, 0 skipped$' "^Files: Undid Rename: 'a\\.txt'\\.\$" \
       "${U16_MENU}264x323, greyed 00001000 ticked 00000000\$" \
       '^Files: redo: Rename of 1 items: 1 redone, 0 skipped$' "^Files: Redid Rename: 'd\\.txt'\\.\$" &&
   [ "$(grep -c '^Desktop: dialog: ' "$U16_U1")" -eq 1 ] && u16_ws 1 "$U16_O1" && u16_ws 2 "$U16_O1"; then
    pass "[1.6] Undo (U1, the desktop, no window focused): Ctrl+Z undoes a rename (a.txt back) and Ctrl+Y redoes it, the log only (no dialog for a full success); the desktop menu has no Undo or Redo row before any action and Redo Rename on top after the undo (the screens pixel for pixel)"
else
    fail "[1.6] Undo (U1): the rename: $(grep -E "^(desktop: menu desktop opened|Files: (desktop: 'a|undo: (recorded )?Rename|redo: Rename|Undid|Redid))" "$U16_U1" | head -n 8 | tr '\n' ' ') $(grep -E '^WSCREEN [12] ' <<< "$U16_O1" | cut -c1-40 | tr '\n' ' ')"
fi
# (2) New Folder undone (empty: removed) and redone; the menu then holds
# both rows (Undo Rename, Redo New Folder).
if u16_order "$U16_U1" "Files: desktop: folder 'New Folder' made in $U16_D" \
       "Files: undo: New Folder of 1 items: 1 undone, 0 skipped" "Files: Undid New Folder: 'New Folder'." \
       "$(u16_read 4 empty)" &&
   u16_rorder "$U16_U1" '^Files: Undid New Folder: ' "${U16_MENU}264x359, greyed 000001000 ticked 000000000\$" \
       '^Files: redo: New Folder of 1 items: 1 redone, 0 skipped$' "^Files: Redid New Folder: 'New Folder'\\.\$" &&
   u16_ws 3 "$U16_O1"; then
    pass "[1.6] Undo (U1): New Folder undone (the empty folder removed) and redone (made again); between them the desktop menu shows Undo Rename and Redo New Folder on top (the screen pixel for pixel)"
else
    fail "[1.6] Undo (U1): New Folder: $(grep -E "^(Files: (desktop: folder|undo: New Folder|Undid New|redo: New Folder|Redid New)|desktop: menu desktop opened)" "$U16_U1" | head -n 8 | tr '\n' ' ') $(grep -E '^WSCREEN 3 ' <<< "$U16_O1" | cut -c1-40)"
fi
# (2b) 1.6a R2 (the fresh-eyes review's LOW 5): the rename field scrolls
# in Inter on a real boot: 26 letters typed over 'New Folder' in the 92 px
# field show from byte 16 (desktop_ref.py field_fit_font; the bitmap font
# 18; the selection token 0: the typing replaced the selected name), Esc
# then leaves the folder's name as it was (no rename logged, New Folder's
# undo next as before). 1.6a R3-2 (CHANGED): the field is 88 px since the
# R3 icon column (its 92 dp cell less 4 dp), so from byte 17 (the model's
# field_fit_font gives 17; the session's wait above likewise).
U16_LONG=abcdefghijklmnopqrstuvwxyz
if u16_order "$U16_U1" "files: desk field 10 0 1 New Folder" "files: desk field 26 17 0 $U16_LONG" \
       "Files: undo: New Folder of 1 items: 1 undone, 0 skipped" &&
   ! grep -qE "^Files: desktop: 'New Folder' renamed to " "$U16_U1"; then
    pass "[1.6] R2: the desktop's rename field scrolls in the interface font: 26 letters typed into 'New Folder' log 'files: desk field 26 17 0 $U16_LONG' (the model's first byte 17 in the 88 px field), and Esc leaves the name as it was"
else
    fail "[1.6] R2: the rename field's scrolling: $(grep -E "^(files: desk field |Files: desktop: 'New Folder' renamed)" "$U16_U1" | tail -n 4 | tr '\n' ' ')"
fi
# (3) New File renamed nf.txt, text added in the Console, the rename
# undone; New File's undo then refused (not empty): the desktop's message
# names it and says where the full list is, whole in its two lines.
# (1.6a R2, CHANGED: two lines, was three: in Inter 13/400 the message
# wraps at 312 px after "'New" (265 px; with "File.txt'." 318 px) and
# the rest is 239 px, so it fits on line 2 and no third line is logged;
# the bitmap font needed three.)
U16_W3="Can't undo New File. Left as they are: 'New File.txt'. Full list: dmesg in the Console."
if u16_order "$U16_U1" "Files: desktop: file 'New File.txt' made in $U16_D" \
       "Files: desktop: 'New File.txt' renamed to 'nf.txt'" "madire> echo x > $U16_D/nf.txt" \
       "Files: undo: Rename of 1 items: 1 undone, 0 skipped" "Files: Undid Rename: 'New File.txt'." \
       "Files: undo: skipped 'New File.txt' (not empty)" "Files: undo: New File of 1 items: 0 undone, 1 skipped" \
       "Desktop: dialog: '$U16_W3' (OK)" "files: dialog text Can't undo New File. Left as they are: 'New" \
       "files: dialog text2 File.txt'. Full list: dmesg in the Console." \
       "Desktop: dialog closed (OK)" && ! grep -q '^files: dialog text3 ' "$U16_U1"; then
    pass "[1.6] Undo (U1): New File renamed nf.txt, text added in the Console, the rename undone; New File's undo refused (not empty: skipped, logged with its reason), the desktop's message '$U16_W3' whole in its two lines"
else
    fail "[1.6] Undo (U1): New File: $(grep -E "^(Files: (desktop: (file|'New)|undo: (skipped|New File|Rename))|Desktop: dialog|files: dialog text)" "$U16_U1" | head -n 10 | tr '\n' ' ')"
fi
# (4) Two items moved to the Trash: undone (both back, the Trash empty, no
# info file left: ls lists nothing) and redone.
U16_LS=$(u16_between "$U16_U1" "madire> ls $U16_TRINFO" "madire> echo u16-ls" | grep -E 'trashinfo|^ls: ')
if u16_order "$U16_U1" "Files: 2 items moved to the Trash" \
       "$U16_REC Move to Trash of 2 items from $U16_D to /home/user/.local/share/Trash/files (3 in the history, 248 bytes)" \
       "$(u16_read 4 full)" "Files: undo: Move to Trash of 2 items: 2 undone, 0 skipped" "Files: Undid Move to Trash: 2 items." \
       "$(u16_read 6 empty)" "madire> ls $U16_TRINFO" "madire> echo u16-ls" \
       "Files: redo: Move to Trash of 2 items: 2 redone, 0 skipped" "Files: Redid Move to Trash: 2 items." "$(u16_read 4 full)" &&
   grep -qxF "madire> echo u16-ls" "$U16_U1" && [ -z "$U16_LS" ]; then
    pass "[1.6] Undo (U1): two items moved to the Trash with Delete, undone (both back on the desktop, the Trash empty, its info folder empty) and redone (both in the Trash again)"
else
    fail "[1.6] Undo (U1): Move to Trash: $(grep -E "^(Files: (2 items moved|undo: (recorded )?Move to Trash|Undid Move|redo: Move|Redid Move))" "$U16_U1" | head -n 6 | tr '\n' ' ') ls: [$U16_LS]"
fi
# (5) An icon dragged into a folder (a move), undone with the menu's Undo
# Move row (the menu with it: the screen pixel for pixel).
if u16_order "$U16_U1" "Files: 1 item dropped into $U16_D/Box (move)" \
       "$U16_REC Move of 1 items from $U16_D to $U16_D/Box (4 in the history, 176 bytes)" "$(u16_read 3 full)" \
       "desktop: menu desktop: Undo Move chosen" "Files: undo: Move of 1 items: 1 undone, 0 skipped" \
       "Files: Undid Move: 'd.txt'." "$(u16_read 4 full)" &&
   u16_rorder "$U16_U1" '^Files: 1 item dropped into ' "${U16_MENU}264x323, greyed 00001000 ticked 00000000\$" \
       '^desktop: menu desktop: Undo Move chosen$' && u16_ws 4 "$U16_O1"; then
    pass "[1.6] Undo (U1): an icon dragged into a folder (a move) is undone with the desktop menu's Undo Move row (d.txt back on the desktop; the menu: the screen pixel for pixel)"
else
    fail "[1.6] Undo (U1): the drag and the Undo row: $(grep -E "^(Files: (1 item dropped|undo: (recorded )?Move of|Undid Move:)|desktop: menu desktop(: Undo| opened))" "$U16_U1" | tail -n 6 | tr '\n' ' ')"
fi
if grep -qxF "u16-end" "$U16_U1" && u16_health "$U16_U1" "$U16_O1"; then
    pass "[1.6] Undo (U1): the model's window and menu lines (its Undo and Redo rows from the session's actions) equal the kernel's, every packet exact, no panic or dropped event"
else
    fail "[1.6] Undo (U1): the boot's health: $(grep -E '^(EVENTS|MENUS|PACKETS|qmp_desktop)' <<< "$U16_O1" | tr '\n' ' ')"
fi
# U2 (Live, Files focused, its list view): a rename undone and redone; New
# Folder from Files' space menu undone (the menu's rows: Undo Rename, then
# with Redo New Folder: the screens pixel for pixel); five items moved
# from Five to Documents, then in the Console m2.txt renamed and m4.txt
# replaced by a new file (rm, touch): Ctrl+Z moves 3 of 5 back, the
# message word for word; two items moved out of Old, then Old renamed in
# the Console: every item skipped (its folder is gone), no folder made;
# e.txt moved into Five, then a new e.txt made in Documents: skipped, the
# other file's bytes unchanged; an item moved to the Trash, the Trash
# emptied: skipped (no longer in the Trash).
U16_U2=$OUT/serial-undo-u2.log
U16_DOC=/home/user/Documents
U16_TR="Files: the Trash's info files read"
U16_TF=/home/user/.local/share/Trash/files
u16_fread() { printf 'Files: read %s: %s entries in 1 holds of at most 16, %s shown' "$1" "$2" "$2"; }
U16_SET2="type:mkdir $U16_DOC/Five{ret}{wait:1}mkdir $U16_DOC/Old{ret}{wait:1}"
for k in 1 2 3 4 5; do U16_SET2="${U16_SET2}echo m$k > $U16_DOC/Five/m$k.txt{ret}{wait:1}"; done
U16_SET2="${U16_SET2}echo o1 > $U16_DOC/Old/o1.txt{ret}{wait:1}echo o2 > $U16_DOC/Old/o2.txt{ret}{wait:1}"
U16_SET2="${U16_SET2}echo e > $U16_DOC/e.txt{ret}{wait:1}echo t > $U16_DOC/t.txt{ret}{wait:1}echo u16-set{ret}"
U16_MSG5="Files: message 'Undid Move: 3 of 5 items. Left as they are (changed or removed since): 'm2.txt' and 'm4.txt'. The full list is in the system log: type dmesg in the Console.' (OK)"
DT_OUT=""
if [ -n "$DT_ISO" ]; then
    DT_UNTIL="" desktop_boot "$U16_U2" "$DT_ISO" 1024x768 ready rel:-1000,-1000 "type:{ctrl+alt+t}" "$U16_SET2" \
        "wait:u16-set" to:min@Console click fsync \
        "kseq:meta_l:down,e,meta_l:up" "wait:$(u16_fread /home/user 6)" \
        to:fplace@2 click "wait:$(u16_fread $U16_DOC 4)" fsync \
        to:fitem@3 click "kseq:f2" fsync "type:u.txt{ret}" "wait:Files: 't.txt' renamed to 'u.txt' in $U16_DOC" \
        "utop:Undo Rename|" "wait:$(u16_fread $U16_DOC 4)" fsync \
        "kseq:ctrl:down,z,ctrl:up" "wait:Files: undo: Rename of 1 items: 1 undone, 0 skipped" "utop:|Redo Rename" fsync \
        "kseq:ctrl:down,y,ctrl:up" "wait:Files: redo: Rename of 1 items: 1 redone, 0 skipped" "utop:Undo Rename|" fsync \
        to:fempty rpress rrelease fmenu:mouse fsync wshot "to:row@New Folder" click \
        "wait:Files: folder 'New Folder' made in $U16_DOC" "utop:Undo New Folder|" fsync "kseq:esc" fsync \
        "kseq:ctrl:down,z,ctrl:up" "wait:Files: undo: New Folder of 1 items: 1 undone, 0 skipped" \
        "utop:Undo Rename|Redo New Folder" fsync \
        to:fempty rpress rrelease fmenu:mouse fsync wshot "kseq:esc" fsync \
        to:fitem@0 dclick "wait:$(u16_fread $U16_DOC/Five 5)" fsync \
        "kseq:ctrl:down,a,ctrl:up" "kseq:ctrl:down,x,ctrl:up" "wait:Files: 5 items cut from $U16_DOC/Five" \
        to:fplace@2 click "wait:$(u16_fread $U16_DOC 4)" fsync \
        "kseq:ctrl:down,v,ctrl:up" "wait:Files: pasted 5 items into $U16_DOC (move)" "utop:Undo Move|" fsync \
        to:task@Console click "type:mv $U16_DOC/m2.txt $U16_DOC/m2b.txt{ret}{wait:1}rm -y $U16_DOC/m4.txt{ret}{wait:1}" \
        "type:touch $U16_DOC/m4.txt{ret}{wait:1}echo u16-b{ret}" "wait:u16-b" to:min@Console click fsync \
        "kseq:ctrl:down,z,ctrl:up" "wait:Files: undo: Move of 5 items: 3 undone, 2 skipped" "wait:$U16_MSG5" fsync \
        "to:fbtn@Ask OK" click "utop:Undo Rename|Redo Move" fsync \
        to:fitem@1 dclick "wait:$(u16_fread $U16_DOC/Old 2)" fsync \
        "kseq:ctrl:down,a,ctrl:up" "kseq:ctrl:down,x,ctrl:up" "wait:Files: 2 items cut from $U16_DOC/Old" \
        to:fplace@2 click fsync "kseq:ctrl:down,v,ctrl:up" "wait:Files: pasted 2 items into $U16_DOC (move)" \
        "utop:Undo Move|" fsync \
        to:task@Console click "type:mv $U16_DOC/Old $U16_DOC/Old2{ret}{wait:1}echo u16-c{ret}" "wait:u16-c" \
        to:min@Console click fsync \
        "kseq:ctrl:down,z,ctrl:up" "wait:Files: undo: Move of 2 items: 0 undone, 2 skipped" fsync \
        "to:fbtn@Ask OK" click "utop:Undo Rename|" fsync \
        to:fitem@2 click "kseq:ctrl:down,x,ctrl:up" "wait:Files: 1 items cut from $U16_DOC" \
        to:fitem@0 dclick "wait:$(u16_fread $U16_DOC/Five 3)" fsync \
        "kseq:ctrl:down,v,ctrl:up" "wait:Files: pasted 1 items into $U16_DOC/Five (move)" "utop:Undo Move|" fsync \
        to:task@Console click "type:echo other > $U16_DOC/e.txt{ret}{wait:1}echo u16-d{ret}" "wait:u16-d" \
        to:min@Console click fsync \
        "kseq:ctrl:down,z,ctrl:up" "wait:Files: undo: Move of 1 items: 0 undone, 1 skipped" fsync \
        "to:fbtn@Ask OK" click "utop:Undo Rename|" fsync \
        to:fitem@0 click "kseq:delete" "wait:Files: 1 items moved to the Trash" "utop:Undo Move to Trash|" fsync \
        to:fplace@7 click "wait:$U16_TR: 1 items, 0 without a known original location" fsync \
        "to:fbtn@Empty Trash" click "wait:Files: asks 'Empty the Trash? 1 item will be deleted permanently.' (Empty Trash, Cancel)" \
        fsync "to:fbtn@Ask OK" click "wait:Files: the Trash emptied: 1 items deleted" fsync \
        "kseq:ctrl:down,z,ctrl:up" "wait:Files: undo: Move to Trash of 1 items: 0 undone, 1 skipped" fsync \
        "to:fbtn@Ask OK" click "utop:Undo Rename|" fsync \
        to:task@Console click "type:cat $U16_DOC/e.txt{ret}{wait:1}ls $U16_DOC{ret}{wait:1}echo u16-end2{ret}" "wait:u16-end2"
else : > "$U16_U2"; fi
U16_O2=$DT_OUT
grep -E "^(Files: (undo|redo|Undid|Redid|message|pasted|'|folder|[0-9]+ items)|desktop: menu Files|madire> |u16)" "$U16_U2" |
    head -n 90 | sed 's/^/      /'
grep -E "^(WSCREEN|EVENTS|MENUS|PACKETS|qmp_desktop)" <<< "$U16_O2" | sed 's/^/      U2: /'
U16_FMENU='^desktop: menu Files space opened by the mouse at \([0-9]+, [0-9]+\) '
U16_GONE="Left as they are (changed or removed since):"
U16_FULL="The full list is in the system log: type dmesg in the Console."
# (1) Files focused: a rename undone and redone; New Folder from Files'
# space menu undone; that menu's rows (Undo Rename; then Undo Rename and
# Redo New Folder).
if u16_order "$U16_U2" "Files: 't.txt' renamed to 'u.txt' in $U16_DOC" \
       "Files: undo: Rename of 1 items: 1 undone, 0 skipped" "Files: Undid Rename: 't.txt'." \
       "Files: redo: Rename of 1 items: 1 redone, 0 skipped" "Files: Redid Rename: 'u.txt'." \
       "Files: folder 'New Folder' made in $U16_DOC" "Files: undo: New Folder of 1 items: 1 undone, 0 skipped" \
       "Files: Undid New Folder: 'New Folder'." &&
   u16_rorder "$U16_U2" "^Files: Redid Rename: " "${U16_FMENU}264x251, greyed 000100 ticked 000000\$" \
       "^Files: Undid New Folder: " "${U16_FMENU}264x287, greyed 0000100 ticked 0000000\$" &&
   u16_ws 1 "$U16_O2" && u16_ws 2 "$U16_O2"; then
    pass "[1.6] Undo (U2, Files focused): Ctrl+Z and Ctrl+Y undo and redo a rename in Files' list view; New Folder from Files' space menu is undone (removed); that menu shows Undo Rename on top, then Undo Rename and Redo New Folder (the screens pixel for pixel)"
else
    fail "[1.6] Undo (U2): rename and New Folder in Files: $(grep -E "^(Files: ('t|undo: (Rename|New)|redo: Rename|Undid|Redid|folder)|desktop: menu Files space opened)" "$U16_U2" | head -n 9 | tr '\n' ' ') $(grep -E '^WSCREEN [12] ' <<< "$U16_O2" | cut -c1-40 | tr '\n' ' ')"
fi
# (2) Five items moved; in the Console m2.txt renamed, m4.txt replaced by
# a new file: 3 of 5 moved back, each skip logged with its reason, the
# message word for word.
if u16_order "$U16_U2" "Files: 5 items cut from $U16_DOC/Five" "Files: pasted 5 items into $U16_DOC (move)" \
       "$U16_REC Move of 5 items from $U16_DOC/Five to $U16_DOC (2 in the history, 408 bytes)" \
       "madire> mv $U16_DOC/m2.txt $U16_DOC/m2b.txt" "madire> rm -y $U16_DOC/m4.txt" "madire> touch $U16_DOC/m4.txt" \
       "Files: undo: skipped 'm2.txt' (removed since)" "Files: undo: skipped 'm4.txt' (changed or replaced since)" \
       "Files: undo: Move of 5 items: 3 undone, 2 skipped" "$U16_MSG5" "Files: message closed"; then
    pass "[1.6] Undo (U2): five items moved, then in the Console one renamed and one replaced (rm, touch): Ctrl+Z moves the other 3 back and skips those two (each logged with its reason); the message: 'Undid Move: 3 of 5 items. $U16_GONE 'm2.txt' and 'm4.txt'. $U16_FULL'"
else
    fail "[1.6] Undo (U2): the five-item move: $(grep -E "^(Files: (5 items|pasted 5|undo: (skipped 'm|Move of 5)|message 'Undid))" "$U16_U2" | tr '\n' ' ')"
fi
# (3) Two items moved out of Old, Old then renamed Old2 in the Console:
# every item skipped (its folder is gone), no folder made (ls: Old2 only).
U16_LS2=$(u16_between "$U16_U2" "madire> ls $U16_DOC" "madire> echo u16-end2")
if u16_order "$U16_U2" "Files: 2 items cut from $U16_DOC/Old" "Files: pasted 2 items into $U16_DOC (move)" \
       "madire> mv $U16_DOC/Old $U16_DOC/Old2" "Files: undo: skipped 'o1.txt' (its folder is gone)" \
       "Files: undo: skipped 'o2.txt' (its folder is gone)" "Files: undo: Move of 2 items: 0 undone, 2 skipped" \
       "Files: message 'Can't undo Move: every item was changed or removed since. $U16_GONE 'o1.txt' and 'o2.txt'. $U16_FULL' (OK)" &&
   grep -qxF "Old2/" <<< "$U16_LS2" && ! grep -qxF "Old/" <<< "$U16_LS2" && grep -qxF "o1.txt" <<< "$U16_LS2"; then
    pass "[1.6] Undo (U2): a move whose original folder was renamed since in the Console: every item skipped (its folder is gone), no folder made (Documents holds Old2 and the two items, no Old)"
else
    fail "[1.6] Undo (U2): the folder renamed: $(grep -E "^Files: undo: (skipped 'o|Move of 2)" "$U16_U2" | tr '\n' ' ') ls: $(tr '\n' ' ' <<< "$U16_LS2" | cut -c1-200)"
fi
# (4) e.txt moved into Five, then a new e.txt made in Documents: skipped
# (its place is taken), nothing overwritten (the other file's bytes).
if u16_order "$U16_U2" "Files: pasted 1 items into $U16_DOC/Five (move)" "madire> echo other > $U16_DOC/e.txt" \
       "Files: undo: skipped 'e.txt' (its place is taken)" "Files: undo: Move of 1 items: 0 undone, 1 skipped" \
       "Files: message 'Can't undo Move: every item was changed or removed since. $U16_GONE 'e.txt'. $U16_FULL' (OK)" \
       "madire> cat $U16_DOC/e.txt" "other" "madire> ls $U16_DOC"; then
    pass "[1.6] Undo (U2): an undo whose original name is taken meanwhile is skipped (its place is taken) and overwrites nothing: the other e.txt still holds its own bytes"
else
    fail "[1.6] Undo (U2): the name taken: $(grep -E "^(Files: undo: (skipped 'e|Move of 1)|madire> cat|other$)" "$U16_U2" | tr '\n' ' ')"
fi
# (5) An item moved to the Trash, the Trash emptied: skipped.
if u16_order "$U16_U2" "Files: 1 items moved to the Trash" \
       "$U16_REC Move to Trash of 1 items from $U16_DOC/Five to $U16_TF (2 in the history, 200 bytes)" \
       "Files: the Trash emptied: 1 items deleted" "Files: undo: skipped 'e.txt' (no longer in the Trash)" \
       "Files: undo: Move to Trash of 1 items: 0 undone, 1 skipped" \
       "Files: message 'Can't undo Move to Trash: every item was changed or removed since. $U16_GONE 'e.txt'. $U16_FULL' (OK)"; then
    pass "[1.6] Undo (U2): an item moved to the Trash, then the Trash emptied: its undo is skipped (no longer in the Trash), with the message"
else
    fail "[1.6] Undo (U2): the Trash emptied: $(grep -E "^Files: (the Trash emptied|undo: (skipped 'e|Move to Trash))" "$U16_U2" | tr '\n' ' ')"
fi
if grep -qxF "u16-end2" "$U16_U2" && u16_health "$U16_U2" "$U16_O2"; then
    pass "[1.6] Undo (U2): the model's window and menu lines equal the kernel's, every packet exact, no panic or dropped event"
else
    fail "[1.6] Undo (U2): the boot's health: $(grep -E '^(EVENTS|MENUS|PACKETS|qmp_desktop)' <<< "$U16_O2" | tr '\n' ' ')"
fi
echo "      [1.6] U1 and U2: $(( $(date +%s) - U16_T0 )) s (report only)"
# U3 (Disk mode; P11, P13; the owner's decisions 2 and 3 of 17 Dec 2026).
# Boot A: rename, Move to Trash and New Folder, each undone and redone, on
# the desktop with no window and in Files focused; then Restart (the save
# before restart). Boot B, the same disk after the Restart: the history
# empty (Ctrl+Z and Ctrl+Y: nothing; no menu row); a nested folder with
# spaces copied into /tmp, moved from /tmp into Documents (another
# filesystem), undone and redone with no other writer (decision 2: the
# undo's own steps never change the count it compares, so it succeeds);
# a 1 MiB file moved from Downloads into /tmp, its undo stopped by
# closing Files part-way (nothing under its name, nothing left behind; it
# stays to undo), then undone in full; Shut down; the disk read with
# debugfs and checked with e2fsck -fn. Boot C (decision 3): /home turns
# read-only while running by the real path (test=blkdebug: every disk
# write fails, so sync's save fails: D9); an undo is then refused on the
# desktop and in Files, nothing changed.
U3_T0=$(date +%s)
U3_W=$OUT/undo3
U3_DL=/home/user/Downloads
U3_QB="Quiet Box"
u3_read() { printf 'Files: desktop: %s read: %s items (%s shown), the Trash %s' "$U16_D" "$1" "$1" "$2"; }
u3_fread() { printf 'Files: read %s: %s entries in 1 holds of at most 16, %s shown' "$1" "$2" "${3:-$2}"; }
rm -rf "${U3_W:?}" && mkdir -p "$U3_W/tree/user/Desktop" "$U3_W/tree/user/Downloads/$U3_QB/In Side"
for d in Documents Pictures Music Videos; do mkdir -p "$U3_W/tree/user/$d"; done
printf 'r\n' > "$U3_W/tree/user/Desktop/r.txt"
printf 't\n' > "$U3_W/tree/user/Desktop/t1.txt"
printf 'f\n' > "$U3_W/tree/user/Downloads/f.txt"
printf 'top\n' > "$U3_W/tree/user/Downloads/$U3_QB/top.txt"
yes 'quiet box' | head -c 9000 > "$U3_W/tree/user/Downloads/$U3_QB/In Side/q.txt"
yes 'madire undo' | head -c 1048576 > "$U3_W/tree/user/Downloads/big.bin"
U3_OK=1
disk_mkfs "$U3_W/fs.img" 24576 1024 256 256 "$U3_W/tree" > "$U3_W/mkfs.txt" 2>&1 &&
    disk_image mbr "$U3_W/fs.img" "$U3_W/disk.img" > /dev/null 2>&1 && cp "$U3_W/disk.img" "$U3_W/disk-ro.img" || U3_OK=0
U3_BEFORE=$(disk_listing "$U3_W/fs.img" "/user/Downloads/$U3_QB" "/user/Downloads/$U3_QB/In Side" /user/Downloads |
    grep -E "q\.txt|top\.txt|big\.bin" | awk '{ print $NF }' | tr '\n' ' ')
desktop_iso "undo3disk" "test=desktop desktoplog mouselog" ""
U3_ISO=$DT_ISO
U3_A=$OUT/serial-undo-u3a.log
DT_OUT=""; DT_EXITED=no
if [ -n "$U3_ISO" ] && [ "$U3_OK" -eq 1 ]; then
    DT_DISK="$U3_W/disk.img" desktop_boot_end "$U3_A" "$U3_ISO" 1024x768 ready rel:-1000,-1000 \
        "wait:$(u3_read 2 empty)" fsync \
        to:dicon@1 click "kseq:f2" fsync "type:s.txt{ret}" "wait:Files: desktop: 'r.txt' renamed to 's.txt'" \
        "utop:Undo Rename|" "wait:$(u3_read 2 empty)" fsync \
        "kseq:ctrl:down,z,ctrl:up" "wait:Files: undo: Rename of 1 items: 1 undone, 0 skipped" "utop:|Redo Rename" \
        "wait:$(u3_read 2 empty)" fsync \
        "kseq:ctrl:down,y,ctrl:up" "wait:Files: redo: Rename of 1 items: 1 redone, 0 skipped" "utop:Undo Rename|" \
        "wait:$(u3_read 2 empty)" fsync \
        to:dicon@2 click "kseq:delete" "wait:Files: 't1.txt' moved to the Trash as 't1.txt' (info file first)" \
        "utop:Undo Move to Trash|" "wait:$(u3_read 1 full)" fsync \
        "kseq:ctrl:down,z,ctrl:up" "wait:Files: undo: Move to Trash of 1 items: 1 undone, 0 skipped" \
        "utop:Undo Rename|Redo Move to Trash" "wait:$(u3_read 2 empty)" fsync \
        "kseq:ctrl:down,y,ctrl:up" "wait:Files: redo: Move to Trash of 1 items: 1 redone, 0 skipped" \
        "utop:Undo Move to Trash|" "wait:$(u3_read 1 full)" fsync \
        to:dspace rpress rrelease to:row@New to:row@Folder click "wait:Files: desktop: folder 'New Folder' made in $U16_D" \
        "utop:Undo New Folder|" "wait:$(u3_read 2 full)" "wait:files: desk field 10 0 1 New Folder" "kseq:esc" fsync \
        "kseq:ctrl:down,z,ctrl:up" "wait:Files: undo: New Folder of 1 items: 1 undone, 0 skipped" \
        "utop:Undo Move to Trash|Redo New Folder" "wait:$(u3_read 1 full)" fsync \
        "kseq:ctrl:down,y,ctrl:up" "wait:Files: redo: New Folder of 1 items: 1 redone, 0 skipped" \
        "utop:Undo New Folder|" "wait:$(u3_read 2 full)" fsync \
        "kseq:meta_l:down,e,meta_l:up" "wait:$(u3_fread /home/user 7 6)" \
        to:fplace@3 click "wait:$(u3_fread $U3_DL 3)" fsync \
        to:fitem@2 click "kseq:f2" fsync "type:g.txt{ret}" "wait:Files: 'f.txt' renamed to 'g.txt' in $U3_DL" \
        "utop:Undo Rename|" fsync \
        "kseq:ctrl:down,z,ctrl:up" "wait:Files: undo: Rename of 1 items: 1 undone, 0 skipped" \
        "utop:Undo New Folder|Redo Rename" fsync \
        "kseq:ctrl:down,y,ctrl:up" "wait:Files: redo: Rename of 1 items: 1 redone, 0 skipped" "utop:Undo Rename|" fsync \
        to:fitem@2 click "kseq:delete" "wait:Files: 1 items moved to the Trash" "utop:Undo Move to Trash|" fsync \
        "kseq:ctrl:down,z,ctrl:up" "wait:Files: undo: Move to Trash of 1 items: 1 undone, 0 skipped" \
        "utop:Undo Rename|Redo Move to Trash" fsync \
        "kseq:ctrl:down,y,ctrl:up" "wait:Files: redo: Move to Trash of 1 items: 1 redone, 0 skipped" \
        "utop:Undo Move to Trash|" fsync \
        to:fplace@4 click "wait:$(u3_fread /home/user/Pictures 0)" fsync \
        to:fempty rpress rrelease fmenu:mouse fsync "to:row@New Folder" click \
        "wait:Files: folder 'New Folder' made in /home/user/Pictures" "utop:Undo New Folder|" fsync "kseq:esc" fsync \
        "kseq:ctrl:down,z,ctrl:up" "wait:Files: undo: New Folder of 1 items: 1 undone, 0 skipped" \
        "utop:Undo Move to Trash|Redo New Folder" fsync \
        "kseq:ctrl:down,y,ctrl:up" "wait:Files: redo: New Folder of 1 items: 1 redone, 0 skipped" \
        "utop:Undo New Folder|" fsync \
        to:m click "to:row@Power..." click "to:btn@Restart" click "wait:Restart: keyboard controller reset (0xfe to port 0x64)"
else : > "$U3_A"; fi
U3_OA=$DT_OUT; U3_AEXIT=$DT_EXITED
U3_B=$OUT/serial-undo-u3b.log
DT_OUT=""; DT_EXITED=no
if [ -n "$U3_ISO" ] && [ "$U3_OK" -eq 1 ]; then
    DT_DISK="$U3_W/disk.img" desktop_boot_end "$U3_B" "$U3_ISO" 1024x768 ready rel:-1000,-1000 \
        "wait:$(u3_read 2 full)" fsync \
        "kseq:ctrl:down,z,ctrl:up" "wait:Files: undo: nothing to undo" \
        "kseq:ctrl:down,y,ctrl:up" "wait:Files: redo: nothing to redo" fsync \
        to:dspace rpress rrelease fsync wshot "kseq:esc" fsync \
        "kseq:meta_l:down,e,meta_l:up" "wait:$(u3_fread /home/user 7 6)" fsync \
        "kseq:ctrl:down,z,ctrl:up" "wait:Files: undo: nothing to undo" fsync \
        to:fplace@3 click "wait:$(u3_fread $U3_DL 2)" fsync \
        to:fitem@0 click "kseq:ctrl:down,c,ctrl:up" "wait:Files: 1 items copied from $U3_DL" \
        to:fplace@8 click "wait:Files: This PC: 2 storage areas" fsync \
        to:fcard@0 dclick "wait:Files: This PC: 'Memory: /, /tmp' opened at /" \
        "wait:$(u3_fread / 2)" fsync to:fitem@1 dclick "wait:$(u3_fread /tmp 0)" fsync \
        "kseq:ctrl:down,v,ctrl:up" "wait:Files: pasted 1 items into /tmp (copy)" "wait:$(u3_fread /tmp 1)" fsync \
        to:fitem@0 click "kseq:ctrl:down,x,ctrl:up" "wait:Files: 1 items cut from /tmp" \
        to:fplace@2 click "wait:$(u3_fread $U16_DOC 0)" fsync \
        "kseq:ctrl:down,v,ctrl:up" "wait:Files: pasted 1 items into $U16_DOC (move)" "utop:Undo Move|" fsync \
        "kseq:ctrl:down,z,ctrl:up" "wait:Files: undo: Move of 1 items: 1 undone, 0 skipped" "utop:|Redo Move" fsync \
        "kseq:ctrl:down,y,ctrl:up" "wait:Files: redo: Move of 1 items: 1 redone, 0 skipped" "utop:Undo Move|" fsync \
        to:fplace@3 click "wait:$(u3_fread $U3_DL 2)" fsync \
        to:fitem@1 click "kseq:ctrl:down,x,ctrl:up" "wait:Files: 1 items cut from $U3_DL" \
        to:fplace@8 click "wait:Files: This PC: 2 storage areas" fsync \
        to:fcard@0 dclick "wait:Files: This PC: 'Memory: /, /tmp' opened at /" \
        "wait:$(u3_fread / 2)" fsync to:fitem@1 dclick "wait:$(u3_fread /tmp 0)" fsync \
        "kseq:ctrl:down,v,ctrl:up" "wait:Files: pasted 1 items into /tmp (move)" "utop:Undo Move|" fsync \
        "kseq:ctrl:down,z,ctrl:up" to:close@Files click \
        "wait:Files: undo: stopped (the window was closed) after 0 of 1 items; 1 left to undo" fsync \
        "type:{ctrl+alt+t}" "type:ls $U3_DL{ret}{wait:1}ls -l /tmp{ret}{wait:1}echo u3-stop{ret}" "wait:u3-stop" \
        to:min@Console click fsync \
        "kseq:meta_l:down,e,meta_l:up" "wait:$(u3_fread /home/user 7 6)" fsync \
        "kseq:ctrl:down,z,ctrl:up" "wait:Files: undo: Move of 1 items: 1 undone, 0 skipped" "utop:Undo Move|Redo Move" fsync \
        to:m click "to:row@Power..." click "to:btn@Shut down" click "wait:Power: shutting down (Disk mode)"
else : > "$U3_B"; fi
U3_OB=$DT_OUT; U3_BEXIT=$DT_EXITED
U3_C=$OUT/serial-undo-u3c.log
desktop_iso "undo3ro" "test=desktop test=blkdebug desktoplog mouselog" ""
DT_OUT=""
if [ -n "$DT_ISO" ] && [ "$U3_OK" -eq 1 ]; then
    DT_DISK="$U3_W/disk-ro.img" DT_UNTIL="" desktop_boot "$U3_C" "$DT_ISO" 1024x768 ready rel:-1000,-1000 \
        "wait:$(u3_read 2 empty)" fsync \
        to:dicon@1 click "kseq:f2" fsync "type:s.txt{ret}" "wait:Files: desktop: 'r.txt' renamed to 's.txt'" \
        "utop:Undo Rename|" "wait:$(u3_read 2 empty)" fsync \
        "type:{ctrl+alt+t}" "type:sync{ret}{wait:1}echo u3-ro{ret}" "wait:u3-ro" to:min@Console click fsync \
        "kseq:ctrl:down,z,ctrl:up" "wait:Files: undo: refused: /home is read-only" \
        "wait:Desktop: dialog: 'Can't undo Rename: /home is read-only.' (OK)" fsync \
        "kseq:esc" "wait:Desktop: dialog closed (OK)" fsync \
        "kseq:meta_l:down,e,meta_l:up" "wait:$(u3_fread /home/user 6)" fsync \
        "kseq:ctrl:down,z,ctrl:up" "wait:Files: undo: refused: /home is read-only" fsync \
        "type:{ctrl+alt+t}" "type:ls $U16_D{ret}{wait:1}echo u3-end{ret}" "wait:u3-end"
else : > "$U3_C"; fi
U3_OC=$DT_OUT
for l in A B C; do
    eval "f=\$U3_$l; o=\$U3_O$l"
    grep -E "^(Files: (undo|redo|Undid|Redid|desktop: '|desktop: (file|folder) |'|folder|pasted|[0-9]+ items)|Desktop: (dialog|Restart)|desktop: menu desktop opened|ext2: (sync|save before|.*D9)|mount: ext2|Power: |madire> )" "$f" |
        head -n 70 | sed "s/^/      $l: /"
    grep -E "^(WSCREEN|EVENTS|MENUS|PACKETS|qmp_desktop)" <<< "$o" | sed "s/^/      U3 $l: /"
done
# The disk after boot B (debugfs, read only) and e2fsck -fn.
U3_P=$U3_W/part.img
disk_image extract "$U3_W/disk.img" "$U3_P" > /dev/null 2>&1 || U3_OK=0
u3_ls() {
    disk_debugfs "$U3_P" "ls -p $1" |
        awk -F/ 'NF >= 7 && $6 != "." && $6 != ".." { print $6 ($3 ~ /^10/ ? " " $7 : "") }' | LC_ALL=C sort | tr '\n' '|'
}
U3_LDESK=$(u3_ls /user/Desktop); U3_LDL=$(u3_ls /user/Downloads); U3_LDOC=$(u3_ls /user/Documents)
U3_LPIC=$(u3_ls /user/Pictures); U3_LTF=$(u3_ls /user/.local/share/Trash/files)
U3_AFTER=$(disk_listing "$U3_P" "/user/Documents/$U3_QB" "/user/Documents/$U3_QB/In Side" /user/Downloads |
    grep -E "q\.txt|top\.txt|big\.bin" | awk '{ print $NF }' | tr '\n' ' ')
U3_STATE=$(disk_debugfs "$U3_P" stats | sed -nE 's/^Filesystem state:[[:space:]]*(.*)$/\1/p')
U3_FSCK=$(disk_fsck "$U3_P"); U3_FRC=$?
U3_FX=$(grep -vE '^(e2fsck [0-9]+\.[0-9]+.*|Pass [1-5]: .*|madire-test: [0-9]+/[0-9]+ files \(.*\), [0-9]+/[0-9]+ blocks|)$' <<< "$U3_FSCK")
echo "      U3 on disk: Desktop [$U3_LDESK] Downloads [$U3_LDL] Documents [$U3_LDOC] Pictures [$U3_LPIC] Trash files [$U3_LTF]; state ${U3_STATE:-?}; e2fsck -fn exit $U3_FRC${U3_FX:+: $U3_FX}"
echo "      U3 contents (sha256 of q.txt, top.txt, big.bin): before [$U3_BEFORE] after [$U3_AFTER]"
# (1) Boot A, the desktop with no window: rename, Move to Trash, New Folder.
if u16_order "$U3_A" "Files: desktop: 'r.txt' renamed to 's.txt'" "Files: undo: Rename of 1 items: 1 undone, 0 skipped" \
       "Files: redo: Rename of 1 items: 1 redone, 0 skipped" \
       "Files: 't1.txt' moved to the Trash as 't1.txt' (info file first)" \
       "Files: undo: Move to Trash of 1 items: 1 undone, 0 skipped" "Files: redo: Move to Trash of 1 items: 1 redone, 0 skipped" \
       "Files: desktop: folder 'New Folder' made in $U16_D" "Files: undo: New Folder of 1 items: 1 undone, 0 skipped" \
       "Files: redo: New Folder of 1 items: 1 redone, 0 skipped" &&
   ! grep -q '^Desktop: dialog: ' "$U3_A"; then
    pass "[1.6] Undo (U3, Disk mode, the desktop, no window): a rename, a Move to Trash and a New Folder, each undone with Ctrl+Z and redone with Ctrl+Y (the log only, no dialog)"
else
    fail "[1.6] Undo (U3): Disk mode, the desktop: $(grep -E "^(Files: (undo|redo): |Desktop: dialog: )" "$U3_A" | head -n 8 | tr '\n' ' ')"
fi
# (2) Boot A, Files focused: the same three kinds; then Restart's save.
if u16_order "$U3_A" "Files: redo: New Folder of 1 items: 1 redone, 0 skipped" \
       "Files: 'f.txt' renamed to 'g.txt' in $U3_DL" "Files: undo: Rename of 1 items: 1 undone, 0 skipped" \
       "Files: redo: Rename of 1 items: 1 redone, 0 skipped" "Files: 1 items moved to the Trash" \
       "Files: undo: Move to Trash of 1 items: 1 undone, 0 skipped" "Files: redo: Move to Trash of 1 items: 1 redone, 0 skipped" \
       "Files: folder 'New Folder' made in /home/user/Pictures" "Files: undo: New Folder of 1 items: 1 undone, 0 skipped" \
       "Files: redo: New Folder of 1 items: 1 redone, 0 skipped" "Desktop: Restart chosen in the power dialog: restarting" &&
   grep -qE '^ext2: save before restart: done in [0-9]+ ms .*; the volume marked clean$' "$U3_A" && [ "$U3_AEXIT" = yes ] &&
   u16_health "$U3_A" "$U3_OA"; then
    pass "[1.6] Undo (U3, Disk mode, Files focused): a rename, a Move to Trash and a New Folder (Files' space menu), each undone and redone; Restart saves the disk (marked clean); the model's lines equal the kernel's, every packet exact"
else
    fail "[1.6] Undo (U3): Disk mode, Files focused: $(grep -E "^(Files: (undo|redo): |Desktop: Restart|ext2: save before restart)" "$U3_A" | tail -n 8 | tr '\n' ' ') exited $U3_AEXIT $(grep -E '^(EVENTS|MENUS|PACKETS|qmp_desktop)' <<< "$U3_OA" | tr '\n' ' ')"
fi
# (3) Boot B, after the Restart: the history is empty (in memory only).
if u16_order "$U3_B" "$(u3_read 2 full)" "Files: undo: nothing to undo" "Files: redo: nothing to redo" &&
   u16_rorder "$U3_B" '^Files: redo: nothing to redo$' "${U16_MENU}264x278, greyed 0001000 ticked 0000000\$" \
       '^Files: read /home/user: ' '^Files: undo: nothing to undo$' &&
   ! grep -qE '^Files: (undo|redo): [A-Z].* of [0-9]+ items: ' <(sed -n '1,/^Files: 1 items copied from /p' "$U3_B") &&
   u16_ws 1 "$U3_OB"; then
    pass "[1.6] Undo (U3): after Restart the history is empty: Ctrl+Z and Ctrl+Y on the desktop and Ctrl+Z in Files do nothing (nothing to undo or redo), the desktop menu has no Undo or Redo row (the screen pixel for pixel)"
else
    fail "[1.6] Undo (U3): after Restart: $(grep -E "^(Files: (undo|redo): |desktop: menu desktop opened)" "$U3_B" | head -n 5 | tr '\n' ' ') $(grep -E '^WSCREEN 1 ' <<< "$U3_OB" | cut -c1-40)"
fi
# (4) Boot B: a nested folder with spaces moved from /tmp (the RAM
# filesystem) into Documents (ext2), undone and redone with no other
# writer: each copied back under a temporary name, checked, renamed and
# only then the moved item deleted; both succeed (decision 2), and the
# guarded delete never stops at the undo's own steps (F1 (a), the owner's
# decision of 2026-12-17: no old copy kept; (6) lists no hidden name left).
if u16_order "$U3_B" "Files: pasted 1 items into /tmp (copy)" "Files: 1 items cut from /tmp" \
       "Files: pasted 1 items into $U16_DOC (move)" "$U16_REC Move of 1 items from /tmp to $U16_DOC (1 in the history, 168 bytes)" \
       "Files: undo: copied back '$U3_QB' under a temporary name, then renamed" \
       "Files: undo: Move of 1 items: 1 undone, 0 skipped" "Files: Undid Move: '$U3_QB'." \
       "Files: redo: copied back '$U3_QB' under a temporary name, then renamed" \
       "Files: redo: Move of 1 items: 1 redone, 0 skipped" "Files: Redid Move: '$U3_QB'." &&
   ! grep -qE 'changed during the undo|stopped deleting|kept as' "$U3_B"; then
    pass "[1.6] Undo (U3): a nested folder ('$U3_QB') moved from /tmp into Documents (another filesystem), undone and redone with no other writer: each copied back under a temporary name, checked, then renamed, the moved item deleted only then; both succeed (the undo's own steps never change the count it compares, and its delete never stops at its own steps: no old copy kept)"
else
    fail "[1.6] Undo (U3): across filesystems: $(grep -E "^(Files: (pasted|1 items cut|undo: (recorded|copied|Move)|redo: (copied|Move)|Undid|Redid))" "$U3_B" | head -n 10 | tr '\n' ' ')"
fi
# (5) Boot B: big.bin (1 MiB) moved from Downloads into /tmp; its undo
# stopped by closing Files part-way: nothing under its name in Downloads,
# no temporary copy, /tmp's big.bin whole; Ctrl+Z then moves it back.
U3_LSDL=$(u16_between "$U3_B" "madire> ls $U3_DL" "madire> ls -l /tmp")
U3_LSTMP=$(u16_between "$U3_B" "madire> ls -l /tmp" "madire> echo u3-stop")
if u16_order "$U3_B" "Files: pasted 1 items into /tmp (move)" \
       "Files: undo: Move of 1 items: 0 undone, 0 skipped" \
       "Files: undo: stopped (the window was closed) after 0 of 1 items; 1 left to undo" \
       "madire> ls $U3_DL" "madire> ls -l /tmp" "madire> echo u3-stop" \
       "Files: undo: copied back 'big.bin' under a temporary name, then renamed" \
       "Files: undo: Move of 1 items: 1 undone, 0 skipped" &&
   ! grep -qE 'big\.bin|madire-undo' <<< "$U3_LSDL" && grep -qE 'big\.bin' <<< "$U3_LSTMP" &&
   grep -qE '1048576' <<< "$U3_LSTMP"; then
    pass "[1.6] Undo (U3): Files closed while its undo copies a 1 MiB file back across filesystems: the undo stops, nothing under the file's name in Downloads and no temporary copy, the moved file whole in /tmp (1048576 bytes), the action still to undo; Ctrl+Z then moves it back"
else
    fail "[1.6] Undo (U3): the stop: $(grep -E "^Files: (undo: |action stopped)" "$U3_B" | tail -n 5 | tr '\n' ' ') Downloads [$(tr '\n' ' ' <<< "$U3_LSDL")] /tmp [$(tr '\n' ' ' <<< "$U3_LSTMP")]"
fi
# (6) The disk after boot B's Shut down: every name where the actions,
# their undos and redos left it, the contents unchanged, no temporary
# name anywhere, the volume clean.
U3_WDESK="New Folder|s.txt 2|"
U3_WDL="Quiet Box|big.bin 1048576|"
if [ "$U3_OK" -eq 1 ] && [ "$U3_BEXIT" = yes ] && [ "$U3_LDESK" = "$U3_WDESK" ] && [ "$U3_LDL" = "$U3_WDL" ] &&
   [ "$U3_LDOC" = "$U3_QB|" ] && [ "$U3_LPIC" = "New Folder|" ] && [ "$U3_LTF" = "g.txt 2|t1.txt 2|" ] &&
   [ -n "$U3_BEFORE" ] && [ "$U3_BEFORE" = "$U3_AFTER" ] && [ "$U3_STATE" = clean ] && [ "$U3_FRC" -eq 0 ] &&
   [ -z "$U3_FX" ] && u16_health "$U3_B" "$U3_OB"; then
    pass "[1.6] Undo (U3): after Shut down debugfs reads every item where the undone and redone actions left it (Desktop s.txt and New Folder, Documents/$U3_QB, Downloads/big.bin (and the $U3_QB copied from there), Pictures/New Folder, the Trash g.txt and t1.txt), the files' contents unchanged (SHA-256), no temporary name; e2fsck -fn finds nothing; boot B's lines equal the model's"
else
    fail "[1.6] Undo (U3): the disk: Desktop [$U3_LDESK] Downloads [$U3_LDL] Documents [$U3_LDOC] Pictures [$U3_LPIC] Trash [$U3_LTF]; contents $([ "$U3_BEFORE" = "$U3_AFTER" ] && echo same || echo differ); state ${U3_STATE:-?}; e2fsck $U3_FRC; exited $U3_BEXIT $(grep -E '^(EVENTS|MENUS|PACKETS|qmp_desktop)' <<< "$U3_OB" | tr '\n' ' ')"
fi
# (7) Boot C: /home turns read-only while running (sync's save fails:
# D9); Ctrl+Z refused on the desktop (its dialog) and in Files, the
# rename left as it is.
U3_LSC=$(u16_between "$U3_C" "madire> ls $U16_D" "madire> echo u3-end")
if u16_order "$U3_C" "Files: desktop: 'r.txt' renamed to 's.txt'" "madire> sync" \
       "Files: undo: refused: /home is read-only" "Desktop: dialog: 'Can't undo Rename: /home is read-only.' (OK)" \
       "Desktop: dialog closed (OK)" "Files: undo: refused: /home is read-only" "madire> ls $U16_D" &&
   grep -qE '^ext2: sync: not saved \(a disk write failed\); ' "$U3_C" &&
   grep -qxF "s.txt" <<< "$U3_LSC" && ! grep -qxF "r.txt" <<< "$U3_LSC" && u16_health "$U3_C" "$U3_OC"; then
    pass "[1.6] Undo (U3): /home turns read-only while running (test=blkdebug: sync's save fails, D9): Ctrl+Z is then refused on the desktop ('Can't undo Rename: /home is read-only.') and in Files, the rename left as it is (s.txt); the model's lines equal the kernel's"
else
    fail "[1.6] Undo (U3): read-only while running: $(grep -E "^(ext2: sync|Files: undo: |Desktop: dialog)" "$U3_C" | head -n 6 | tr '\n' ' ') ls [$(tr '\n' ' ' <<< "$U3_LSC")] $(grep -E '^(EVENTS|MENUS|PACKETS|qmp_desktop)' <<< "$U3_OC" | tr '\n' ' ')"
fi
echo "      [1.6] U3: $(( $(date +%s) - U3_T0 )) s (report only)"
# U4 (Disk mode: one action at a time; note (20)): f.txt renamed g.txt in
# Files; big.bin (8 MiB) copied into Documents; during the copy Ctrl+Z in
# Files, Ctrl+Z on the desktop and the desktop menu's Undo Rename row are
# refused with the existing message, nothing undone; with Files' question
# waiting (Shift+Delete), Ctrl+Z on the desktop is refused the same way;
# then Ctrl+Z undoes the rename (a copy is not recorded), the copy kept.
U4_T0=$(date +%s)
U4_W=$OUT/undo4
rm -rf "${U4_W:?}" && mkdir -p "$U4_W/tree/user/Desktop" "$U4_W/tree/user/Downloads"
for d in Documents Pictures Music Videos; do mkdir -p "$U4_W/tree/user/$d"; done
printf 'r\n' > "$U4_W/tree/user/Desktop/r.txt"
printf 'f\n' > "$U4_W/tree/user/Downloads/f.txt"
yes 'one action at a time' | head -c 8388608 > "$U4_W/tree/user/Downloads/big.bin"
U4_OK=1
disk_mkfs "$U4_W/fs.img" 24576 1024 256 256 "$U4_W/tree" > "$U4_W/mkfs.txt" 2>&1 &&
    disk_image mbr "$U4_W/fs.img" "$U4_W/disk.img" > /dev/null 2>&1 || U4_OK=0
U4_L=$OUT/serial-undo-u4.log
U4_BUSY="Files: refused: an action is running (one action at a time)"
U4_ASK="Files: refused: a question waits for its answer (one action at a time)"
DT_OUT=""
if [ -n "$U3_ISO" ] && [ "$U4_OK" -eq 1 ]; then
    DT_DISK="$U4_W/disk.img" DT_UNTIL="" desktop_boot "$U4_L" "$U3_ISO" 1024x768 ready rel:-1000,-1000 \
        "wait:$(u3_read 1 empty)" fsync \
        "kseq:meta_l:down,e,meta_l:up" "wait:$(u3_fread /home/user 6)" fsync \
        to:fplace@3 click "wait:$(u3_fread $U3_DL 2)" fsync \
        to:fitem@1 click "kseq:f2" fsync "type:g.txt{ret}" "wait:Files: 'f.txt' renamed to 'g.txt' in $U3_DL" \
        "utop:Undo Rename|" fsync \
        to:fitem@0 click "kseq:ctrl:down,c,ctrl:up" "wait:Files: 1 items copied from $U3_DL" \
        to:fplace@2 click "wait:$(u3_fread $U16_DOC 0)" fsync \
        "kseq:ctrl:down,v,ctrl:up" "kseq:ctrl:down,z,ctrl:up" "wait:$U4_BUSY" fsync \
        to:dspace click "kseq:ctrl:down,z,ctrl:up" "wait:$U4_BUSY" \
        "wait:Desktop: dialog: 'Another action is still running. Try again when it ends.' (OK)" fsync \
        "kseq:esc" "wait:Desktop: dialog closed (OK)" fsync \
        to:dspace rpress rrelease "to:row@Undo Rename" click "wait:desktop: menu desktop: Undo Rename chosen" "wait:$U4_BUSY" \
        "wait:Desktop: dialog: 'Another action is still running. Try again when it ends.' (OK)" fsync \
        "kseq:esc" "wait:Desktop: dialog closed (OK)" fsync \
        "wait:Files: pasted 1 items into $U16_DOC (copy)" "wait:$(u3_fread $U16_DOC 1)" fsync \
        to:task@Files click fsync to:fitem@0 click "kseq:shift:down,delete,shift:up" \
        "wait:Files: asks 'Delete 'big.bin' permanently?' (Delete, Cancel)" fsync \
        to:dspace click "kseq:ctrl:down,z,ctrl:up" "wait:$U4_ASK" \
        "wait:Desktop: dialog: 'Files is waiting for an answer. Answer its question first.' (OK)" fsync \
        "kseq:esc" "wait:Desktop: dialog closed (OK)" fsync \
        to:task@Files click fsync "kseq:esc" "wait:Files: the question answered: Cancel" fsync \
        "kseq:ctrl:down,z,ctrl:up" "wait:Files: undo: Rename of 1 items: 1 undone, 0 skipped" "utop:|Redo Rename" fsync \
        "type:{ctrl+alt+t}" "type:ls -l $U16_DOC{ret}{wait:1}ls $U3_DL{ret}{wait:1}echo u4-end{ret}" "wait:u4-end"
else : > "$U4_L"; fi
U4_O=$DT_OUT
grep -E "^(Files: (undo|redo|refused|asks|the question|pasted|'|[0-9]+ items)|Desktop: dialog|desktop: menu desktop|madire> )" "$U4_L" |
    head -n 40 | sed 's/^/      /'
grep -E "^(WSCREEN|EVENTS|MENUS|PACKETS|qmp_desktop)" <<< "$U4_O" | sed 's/^/      U4: /'
U4_LSDOC=$(u16_between "$U4_L" "madire> ls -l $U16_DOC" "madire> ls $U3_DL")
U4_LSDL=$(u16_between "$U4_L" "madire> ls $U3_DL" "madire> echo u4-end")
# (1) During the copy: Ctrl+Z in Files, Ctrl+Z on the desktop and the
# desktop menu's Undo Rename row refused, nothing undone.
if u16_order "$U4_L" "Files: 'f.txt' renamed to 'g.txt' in $U3_DL" "Files: 1 items copied from $U3_DL" "$U4_BUSY" "$U4_BUSY" \
       "Desktop: dialog: 'Another action is still running. Try again when it ends.' (OK)" \
       "desktop: menu desktop: Undo Rename chosen" "$U4_BUSY" "Files: pasted 1 items into $U16_DOC (copy)" &&
   ! grep -qE '^Files: (undo|redo): [A-Z].* of [0-9]+ items: ' <(sed -n "1,/^Files: pasted 1 items into ${U16_DOC//\//\\/} (copy)$/p" "$U4_L"); then
    pass "[1.6] Undo (U4): during a slow copy (8 MiB), Ctrl+Z in Files, Ctrl+Z on the desktop and the desktop menu's Undo Rename row are each refused ('Another action is still running. Try again when it ends.'), nothing undone"
else
    fail "[1.6] Undo (U4): during the copy: $(grep -E "^(Files: (refused|pasted|undo: )|desktop: menu desktop: )" "$U4_L" | head -n 8 | tr '\n' ' ')"
fi
# (2) A question waiting: refused the same way; then Ctrl+Z undoes the
# rename, the action before the copy (a copy is not recorded), the copy kept.
if u16_order "$U4_L" "Files: pasted 1 items into $U16_DOC (copy)" "Files: asks 'Delete 'big.bin' permanently?' (Delete, Cancel)" \
       "$U4_ASK" "Desktop: dialog: 'Files is waiting for an answer. Answer its question first.' (OK)" \
       "Files: the question answered: Cancel" "Files: undo: Rename of 1 items: 1 undone, 0 skipped" \
       "Files: Undid Rename: 'f.txt'." &&
   grep -qE 'big\.bin' <<< "$U4_LSDOC" && grep -qE '8388608' <<< "$U4_LSDOC" &&
   grep -qxF "f.txt" <<< "$U4_LSDL" && grep -qxF "big.bin" <<< "$U4_LSDL" && ! grep -qxF "g.txt" <<< "$U4_LSDL"; then
    pass "[1.6] Undo (U4): with Files' question waiting, Ctrl+Z on the desktop is refused ('Files is waiting for an answer. Answer its question first.'); after the copy Ctrl+Z undoes the rename made before it (a copy is not recorded), the copy kept (8388608 bytes)"
else
    fail "[1.6] Undo (U4): the question and the undo after the copy: $(grep -E "^(Files: (refused|asks|the question|undo: )|Desktop: dialog: 'Files)" "$U4_L" | head -n 6 | tr '\n' ' ') Documents [$(tr '\n' ' ' <<< "$U4_LSDOC")]"
fi
if grep -qxF "u4-end" "$U4_L" && u16_health "$U4_L" "$U4_O"; then
    pass "[1.6] Undo (U4): the model's window and menu lines (its rows unchanged by every refusal) equal the kernel's, every packet exact, no panic or dropped event"
else
    fail "[1.6] Undo (U4): the boot's health: $(grep -E '^(EVENTS|MENUS|PACKETS|qmp_desktop)' <<< "$U4_O" | tr '\n' ' ')"
fi
echo "      [1.6] U4: $(( $(date +%s) - U4_T0 )) s (report only)"
# ---- 1.6a stage 3b: the forward move across filesystems ----

section "[1.6] The forward move across filesystems: data safety (stage 3b, session U5)"
# U5 (1.6a S3b, Disk mode: the forward move across filesystems). BigBox
# (four files of 1,900,000 bytes: /tmp holds at most 2 MiB a file) cut in
# Downloads (ext2) and pasted into /tmp (the RAM filesystem); during its
# copy the Console appends to one of its files (another program): the
# move skips it, BigBox stays in Downloads with the new bytes, nothing
# under its name in /tmp, no hidden name left; Files' message says so. Then
# a nested folder (MoveBox) moved the same way with no other writer:
# copied under a temporary name, checked, renamed, its source deleted only
# then; Shut down; the disk read with debugfs and checked with e2fsck -fn.
# 1.6a S3c (finding 8): U5's own ISO adds test=move-hold: the first move
# holds after its start until the Console's write lands on the source's
# filesystem (no race, no fixed delay; the second move is not held), and
# every Console command is paced by an echo marker, waited on. Finding 11:
# the skipped folder stays in the cut.
U5_T0=$(date +%s)
U5_W=$OUT/move5
U5_BB=BigBox
U5_MB=MoveBox
rm -rf "${U5_W:?}" && mkdir -p "$U5_W/tree/user/Desktop" "$U5_W/tree/user/Downloads/$U5_MB/In" "$U5_W/tree/user/Downloads/$U5_BB"
for d in Documents Pictures Music Videos; do mkdir -p "$U5_W/tree/user/$d"; done
printf 'r\n' > "$U5_W/tree/user/Desktop/r.txt"
printf 'top\n' > "$U5_W/tree/user/Downloads/$U5_MB/top.txt"
yes 'move box' | head -c 9000 > "$U5_W/tree/user/Downloads/$U5_MB/In/q.txt"
for k in 1 2 3 4; do yes "forward move $k" | head -c 1900000 > "$U5_W/tree/user/Downloads/$U5_BB/f$k.bin"; done
U5_OK=1
disk_mkfs "$U5_W/fs.img" 24576 1024 256 256 "$U5_W/tree" > "$U5_W/mkfs.txt" 2>&1 &&
    disk_image mbr "$U5_W/fs.img" "$U5_W/disk.img" > /dev/null 2>&1 || U5_OK=0
U5_L=$OUT/serial-move-u5.log
U5_SKIP="Files: move: '$U5_BB' skipped: it changed during the copy; it stays where it was (nothing deleted)"
U5_MSG="Files: message ''$U5_BB' was not moved: it changed during the move. It stays where it was; nothing was deleted. Paste again to try again (the full list: dmesg).' (OK)"
U5_HELD="Files: move: held after its start (test=move-hold); waiting for a change on the source's filesystem"
U5_REL="Files: move: released (test=move-hold): the source's filesystem changed"
U5_KEPT="Files: the cut is kept: 1 items were not moved (paste again to retry them)"
desktop_iso "move5" "test=desktop desktoplog mouselog test=move-hold" ""
U5_ISO=$DT_ISO
DT_OUT=""; DT_EXITED=no
if [ -n "$U5_ISO" ] && [ "$U5_OK" -eq 1 ]; then
    DT_DISK="$U5_W/disk.img" desktop_boot_end "$U5_L" "$U5_ISO" 1024x768 ready rel:-1000,-1000 \
        "wait:$(u3_read 1 empty)" fsync \
        "kseq:meta_l:down,e,meta_l:up" "wait:$(u3_fread /home/user 6)" fsync \
        to:fplace@3 click "wait:$(u3_fread $U3_DL 2)" fsync \
        to:fitem@0 click "kseq:ctrl:down,x,ctrl:up" "wait:Files: 1 items cut from $U3_DL" \
        to:fplace@8 click "wait:Files: This PC: 2 storage areas" fsync \
        to:fcard@0 dclick "wait:Files: This PC: 'Memory: /, /tmp' opened at /" \
        "wait:$(u3_fread / 2)" fsync to:fitem@1 dclick "wait:$(u3_fread /tmp 0)" fsync \
        "kseq:ctrl:down,v,ctrl:up" "wait:$U5_HELD" "type:{ctrl+alt+t}" "type:echo changed >> $U3_DL/$U5_BB/f4.bin{ret}" \
        "wait:$U5_REL" "wait:$U5_SKIP" "wait:Files: pasted 0 items into /tmp (move)" "wait:$U5_KEPT" "wait:$U5_MSG" \
        "type:ls -l $U3_DL/$U5_BB{ret}echo u5-a1{ret}" "wait:u5-a1" "type:ls -l /tmp{ret}echo u5-a{ret}" "wait:u5-a" \
        to:min@Console click fsync "to:fbtn@Ask OK" click "wait:Files: message closed" fsync \
        to:fplace@3 click "wait:$(u3_fread $U3_DL 2)" fsync \
        to:fitem@1 click "kseq:ctrl:down,x,ctrl:up" "wait:Files: 1 items cut from $U3_DL" \
        to:fplace@8 click "wait:Files: This PC: 2 storage areas" fsync \
        to:fcard@0 dclick "wait:Files: This PC: 'Memory: /, /tmp' opened at /" \
        "wait:$(u3_fread / 2)" fsync to:fitem@1 dclick "wait:$(u3_fread /tmp 0)" fsync \
        "kseq:ctrl:down,v,ctrl:up" "wait:Files: pasted 1 items into /tmp (move)" "utop:Undo Move|" fsync \
        to:task@Console click "type:ls -l /tmp/{ret}echo u5-b1{ret}" "wait:u5-b1" \
        "type:ls -l /tmp/$U5_MB/In{ret}echo u5-b{ret}" "wait:u5-b" to:min@Console click fsync \
        to:m click "to:row@Power..." click "to:btn@Shut down" click "wait:Power: shutting down (Disk mode)"
else : > "$U5_L"; fi
U5_O=$DT_OUT; U5_EXIT=$DT_EXITED
grep -E "^(Files: (move|message|pasted|[0-9]+ items)|Power: |madire> )" "$U5_L" | head -n 40 | sed 's/^/      U5: /'
grep -E "^(WSCREEN|EVENTS|MENUS|PACKETS|qmp_desktop)" <<< "$U5_O" | sed 's/^/      U5: /'
U5_LSBB=$(u16_between "$U5_L" "madire> ls -l $U3_DL/$U5_BB" "madire> ls -l /tmp")
U5_LSTMP=$(u16_between "$U5_L" "madire> ls -l /tmp" "madire> echo u5-a")
U5_P=$U5_W/part.img
disk_image extract "$U5_W/disk.img" "$U5_P" > /dev/null 2>&1 || U5_OK=0
u5_ls() {
    disk_debugfs "$U5_P" "ls -p $1" |
        awk -F/ 'NF >= 7 && $6 != "." && $6 != ".." { print $6 ($3 ~ /^10/ ? " " $7 : "") }' | LC_ALL=C sort | tr '\n' '|'
}
U5_LDL=$(u5_ls /user/Downloads); U5_LDBB=$(u5_ls "/user/Downloads/$U5_BB")
U5_STATE=$(disk_debugfs "$U5_P" stats | sed -nE 's/^Filesystem state:[[:space:]]*(.*)$/\1/p')
U5_FSCK=$(disk_fsck "$U5_P"); U5_FRC=$?
U5_FX=$(grep -vE '^(e2fsck [0-9]+\.[0-9]+.*|Pass [1-5]: .*|madire-test: [0-9]+/[0-9]+ files \(.*\), [0-9]+/[0-9]+ blocks|)$' <<< "$U5_FSCK")
echo "      U5 on disk: Downloads [$U5_LDL] $U5_BB [$U5_LDBB]; state ${U5_STATE:-?}; e2fsck -fn exit $U5_FRC${U5_FX:+: $U5_FX}"
# (1) Another program's write during the copy (1.6a S3c: the move held
# until it lands): skipped, nothing lost, the cut kept.
if u16_order "$U5_L" "Files: 1 items cut from $U3_DL" "$U5_HELD" "madire> echo changed >> $U3_DL/$U5_BB/f4.bin" \
       "$U5_REL" "$U5_SKIP" "Files: pasted 0 items into /tmp (move)" "$U5_KEPT" "$U5_MSG" "madire> ls -l $U3_DL/$U5_BB" \
       "madire> ls -l /tmp" "madire> echo u5-a" "Files: message closed" &&
   grep -E 'f4\.bin' <<< "$U5_LSBB" | grep -q '1900008' && ! grep -qE "$U5_BB|madire-move" <<< "$U5_LSTMP" &&
   ! grep -qE "Files: move: copied '$U5_BB'" "$U5_L"; then
    pass "[1.6] Move (U5, Disk mode, test=move-hold): Files' move of $U5_BB (7.6 MB) from Downloads into /tmp (another filesystem) holds after its start until the Console's append to a file inside it has landed: the move skips it ('$U5_BB' was not moved: it changed during the move), the folder stays in Downloads with the new bytes (f4.bin 1900008 bytes), nothing under its name in /tmp, no temporary name left (the /tmp listing read), the cut kept with $U5_BB"
else
    fail "[1.6] Move (U5): a write during the copy: $(grep -E "^(Files: (move|message|pasted|the cut|.*Can't)|files: status 1|madire> echo changed)" "$U5_L" | head -n 8 | tr '\n' ' ') $U5_BB [$(tr '\n' ' ' <<< "$U5_LSBB")] /tmp [$(tr '\n' ' ' <<< "$U5_LSTMP")]"
fi
# (2) The nested folder with no other writer: moved (checked, renamed, its
# source deleted after), then the disk after Shut down.
U5_LSB=$(u16_between "$U5_L" "madire> ls -l /tmp/$U5_MB/In" "madire> echo u5-b")
U5_LSTMP2=$(u16_between "$U5_L" "madire> ls -l /tmp/" "madire> ls -l /tmp/$U5_MB/In")
if u16_order "$U5_L" "Files: message closed" "Files: move: copied '$U5_MB' under a temporary name, then renamed" \
       "Files: pasted 1 items into /tmp (move)" "Power: shutting down (Disk mode)" &&
   ! grep -qE "stopped deleting|kept as|'$U5_MB' skipped" "$U5_L" &&
   [ "$(grep -cxF "$U5_HELD" "$U5_L")" -eq 1 ] && [ "$(grep -c '^Files: the cut is kept' "$U5_L")" -eq 1 ] &&
   grep -E 'q\.txt' <<< "$U5_LSB" | grep -q '9000' && grep -q "$U5_MB" <<< "$U5_LSTMP2" &&
   ! grep -q 'madire-move' <<< "$U5_LSTMP2" && [ "$U5_OK" -eq 1 ] && [ "$U5_EXIT" = yes ] &&
   [ "$U5_LDL" = "$U5_BB|" ] && [ "$U5_LDBB" = "f1.bin 1900000|f2.bin 1900000|f3.bin 1900000|f4.bin 1900008|" ] &&
   [ "$U5_STATE" = clean ] && [ "$U5_FRC" -eq 0 ] && [ -z "$U5_FX" ] && u16_health "$U5_L" "$U5_O"; then
    pass "[1.6] Move (U5): a nested folder ('$U5_MB') moved from Downloads into /tmp with no other writer (not held: the hold is one-shot; the cut cleared): copied under a temporary name, checked, renamed, its source deleted only then (q.txt whole in /tmp, 9000 bytes; no temporary name left in /tmp); after Shut down debugfs reads Downloads as only $U5_BB with its four files (f4.bin with the Console's bytes), no temporary name; e2fsck -fn finds nothing; the model's lines equal the kernel's"
else
    fail "[1.6] Move (U5): the clean move and the disk: $(grep -E "^Files: (move|pasted)" "$U5_L" | tail -n 4 | tr '\n' ' ') In [$(tr '\n' ' ' <<< "$U5_LSB")] Downloads [$U5_LDL] $U5_BB [$U5_LDBB]; state ${U5_STATE:-?}; e2fsck $U5_FRC; exited $U5_EXIT $(grep -E '^(EVENTS|MENUS|PACKETS|qmp_desktop)' <<< "$U5_O" | tr '\n' ' ')"
fi
echo "      [1.6] U5: $(( $(date +%s) - U5_T0 )) s (report only)"
echo "      [1.6] the S3 U1-U4 section: $(( $(date +%s) - U16_T0 )) s (report only)"

section "[1.6] The run-time colour table: no fixed colour outside the fixed files (stage 4a)"
# 1.6a stage 4a (the owner's decision 4, 18 Dec 2026): the drawing code takes
# its colours from the run-time table (kernel/display/ui_theme.h: ui_col, and
# UI_TOK references resolved by ui_rgb when drawn), so that Settings can
# change them (S4b). A source scan, no boot: every kernel .c and .h file is
# searched for the 27 tokens.h names, the 13 wallpaper and pointer twins
# (WP_*, POINTER_*) and the 26 token values written as numbers (with or
# without an alpha byte: 0xRRGGBB or 0xAARRGGBB). Only the
# definitions (tokens.h, ui_theme.c) and exactly the files that use a fixed
# colour today may use them: the wallpaper's copies, also used by the
# splash (wallpaper_core.h, wallpaper_core.c), the pointer's (pointer_core.h,
# pointer_core.c) and fbpattern (display.c). 1.6a R0 (S4a's review LOW 1):
# the list narrowed to those 7 files; logo.c, fbcon_core.c, fbcon.c,
# ui_console.c and splash.c use no token or token value and are scanned
# like every other file. The fixtures of tests/desktopdump.c are outside
# kernel/. Any other file that uses one fails, and each of the 12 converted
# files must read the table. THEME_ROOT (the tree by default) lets the
# check's two-way proof scan a changed copy. 1.6a R3: 41 tokens, the names
# read with their digits (UI_ACCENT_2, UI_TEXT_MUTED2: missed before); the
# value FFFFFF (text.on.danger, white) is not searched for as a number,
# since it equals every 24-bit mask (& 0xFFFFFFu, 0xFFFFFFFFu), its name is;
# the two white highlights (the M button's edge, desktop_core.h, and the
# path field's edge, ui_files.c: the Design Guide's "white at 0.40") are
# known fixed colours, for S4b's Light mode. 1.6a S4b (CHANGED): those two
# edges come from the table too; the Light palette's file (tokens_light.h)
# is a definition, one more allowed file, and its UI_LIGHT_ names and its
# values (again without FFFFFF) are searched for like tokens.h's.
THEME_ROOT=${THEME_ROOT:-$(dirname "$0")/..}
THEME_FIXED="kernel/display/tokens.h kernel/display/tokens_light.h kernel/display/ui_theme.c kernel/display/wallpaper_core.h kernel/display/wallpaper_core.c kernel/display/pointer_core.h kernel/display/pointer_core.c kernel/display/display.c"
THEME_CONVERTED="desktop_core ui_about ui_cicon ui_deskdraw ui_dialog ui_files ui_list ui_menu ui_textfield ui_viewer ui_widget ui_window"
THEME_TWINS="WP_BG_DEEP|WP_BG_BASE|WP_BG_LOW|WP_SURFACE_ACTIVE|WP_ACCENT_GLOW|WP_ACCENT_LIGHT|WP_ACCENT_DEEP|WP_TEXT|WP_TEXT_MUTED|POINTER_EDGE|POINTER_FILL|POINTER_SPINE|POINTER_DANGER"
theme_scan() {   # theme_scan <tree>: one line per use found, then the anchor line
    local root=$1 names values ntok f rel hits n=0 bad=0 miss=0 c
    names=$(sed -n 's/^#define \(UI_[A-Z0-9_]*\) *0x[0-9A-F]*u.*/\1/p' "$root/kernel/display/tokens.h")
    values=$(sed -n 's/^#define UI_[A-Z0-9_]* *0x\([0-9A-F]*\)u.*/\1/p' "$root/kernel/display/tokens.h" \
        "$root/kernel/display/tokens_light.h" | grep -vx FFFFFF | sort -u)
    ntok=$(grep -c . <<< "$names")
    names="$(tr '\n' '|' <<< "$names")UI_LIGHT_[A-Z0-9_]+|$THEME_TWINS"
    values="\\b0x([0-9A-Fa-f]{2})?($(tr '\n' '|' <<< "$values" | sed 's/|$//'))[uUlL]*\\b"   # with or without an alpha byte
    while IFS= read -r f; do
        rel=${f#"$root"/}
        n=$((n + 1))
        case " $THEME_FIXED " in *" $rel "*) continue ;; esac
        hits=$( { grep -nwE "$names" "$f"; grep -niE "$values" "$f"; } | head -n 5)
        if [ -n "$hits" ]; then
            bad=$((bad + $( { grep -nwE "$names" "$f"; grep -niE "$values" "$f"; } | wc -l)))
            echo "THEME use: $rel: $(tr '\n' ' ' <<< "$hits")"
        fi
    done < <(find "$root/kernel" -type f \( -name '*.c' -o -name '*.h' \) | sort)
    for c in $THEME_CONVERTED; do
        f=$root/kernel/display/$c.c
        grep -qE 'ui_col\(|UI_TOK\(' "$f" 2>/dev/null || { miss=$((miss + 1)); echo "THEME table not read: kernel/display/$c.c"; }
    done
    echo "THEME scan: $n files, $bad fixed-colour uses; $miss converted files not reading the table; $ntok tokens"
}
THEME_O=$(theme_scan "$THEME_ROOT" 2>&1)
if grep -qE '^THEME scan: [0-9]{3,} files, 0 fixed-colour uses; 0 converted files not reading the table; 41 tokens$' <<< "$THEME_O"; then
    pass "[1.6] S4a: the drawing files take every colour from the run-time table: no tokens.h colour name, wallpaper or pointer twin or token value in kernel/ outside tokens.h, tokens_light.h, ui_theme.c and the fixed files (wallpaper_core.h, wallpaper_core.c, pointer_core.h, pointer_core.c, display.c); the 12 converted files read the table ($(grep '^THEME scan:' <<< "$THEME_O"))"
else
    fail "[1.6] S4a: a colour outside the run-time table, or a converted file not reading it: $(tr '\n' ' ' <<< "$THEME_O" | cut -c1-1500)"
fi

# ---- 1.6a R0: the perf probe ----

section "[1.6] The perf probe: test=perf at 1024x768 (R0; figures logged, not judged)"
# docs/plans/1.6.md, the R0 row (the owner's go on R0's pre-code report, 18
# Dec 2026): a test=perf boot (the desktop wanted, as with test=desktop)
# runs kernel/display/perf_probe.c once after the desktop's first frame. It
# times today's full redraw and probe-only copies of the refresh's drawing
# (alpha, anti-aliased corners, a 9-slice shadow, a window at Strong dragged
# and recomposed, Jelly maximise, Flow minimise, a wobbly drag, the App
# grid's blurred backdrop) and logs one exact "perf:" line per figure. The
# figures decide the defaults (R0's TESTED report, the owner's mapping);
# no check judges a figure. The checks: every line there in its format (1);
# the figures consistent with each other (2); no perf: line on part 8's
# other desktop boots, which never give test=perf (3). The boot waits for
# the probe's exact last line. R0_LOG and R0_OTHERS (empty by default: the
# boot below and part 8's own logs) let the checks' two-way proof read
# changed logs.
R0_T0=$(date +%s)
# 1.6a R2 (CHANGED, C3): two more operations after present, a 60-character
# line in the interface font and the same in the bitmap font (21, was 19).
# 1.6a R4-2 (CHANGED, R-11): two more after recompose-strong, frost-build
# (the wallpaper's frosted copy built again) and frost-rows (a window's
# rows read through it): 23 operations and 31 lines (were 21 and 29).
# 1.6a R4-2c (CHANGED, the R4 pre-code's probe op): one more after
# frost-rows, magnify-step (the taskbar's magnify moved between its first
# two tiles, its damage composed and presented): 24 operations and 32 lines.
# 1.6a R4-3 (CHANGED, the R4-3 pre-code's probe op): one more after
# magnify-step, appgrid-open (the App grid opened through the desktop's own
# hook, the whole screen composed with it open, then closed; "skipped (no
# App grid)" without the hook): 25 operations and 33 lines.
R0_DONE="perf: done: 25 operations, 5 frame loops"
R0_OPS="redraw-desktop 1024x768|redraw-files 1024x768|present 1024x768|text-aa-line 60-chars|text-bitmap-line 60-chars|alpha-fill-strip 1024x58|alpha-fill-panel 560x420|alpha-blit-panel 560x420|round-mask-r9 9x9|round-mask-r14 14x14|round-mask-r16 16x16|round-mask-r20 20x20|round-aa-r9 34x34x8|round-aa-r14 720x520|round-aa-r16 600x58|round-aa-r20 96x96x24|shadow-profile 80x80|shadow-9slice 720x520|recompose-strong 720x520|frost-build 1024x768|frost-rows 720x520|magnify-step two-tiles|appgrid-open 1024x768|blur-snapshot 1024x768|blur-backdrop 1024x768"
R0_LOOPS="drag-opaque 720x520 16 steps|drag-strong 720x520 16 steps|jelly-maximise 720x520 540 ms|flow-minimise 720x520 360 ms|wobbly-drag 720x520 16 steps"
R0_OTHERS=${R0_OTHERS:-"$OUT/serial-deskkeys-k1.log $OUT/serial-deskkeys-k2.log $OUT/serial-undo-u1.log $OUT/serial-undo-u2.log $OUT/serial-undo-u3a.log $OUT/serial-undo-u3b.log $OUT/serial-undo-u3c.log $OUT/serial-undo-u4.log $OUT/serial-move-u5.log"}
if [ -z "${R0_LOG:-}" ]; then
    R0_LOG=$OUT/serial-perf.log
    desktop_iso "perf" "test=perf" ""
    if [ -n "$DT_ISO" ]; then
        boot_until "$R0_LOG" 240 "$R0_DONE" -m 128M -cdrom "$DT_ISO"
    else
        : > "$R0_LOG"
    fi
fi
grep -E '^perf: ' "$R0_LOG" | sed 's/^/      /'
# r0_format <log>: "R0 FORMAT lines=<n> missing=<names> extra=<n>": each
# expected line once, in its format; any other perf: line counted as extra.
r0_format() {
    local log=$1 n=0 missing="" extra name c re
    re='^perf: start 1024x768x32 scale 100 %: tsc_per_tick [0-9]+ over [0-9]+ ticks; 5 repetitions per operation$'
    c=$(grep -cE "$re" "$log"); [ "$c" -eq 1 ] && n=$((n + 1)) || missing="$missing start"
    while IFS= read -r name; do
        re="^perf: ${name}: 5 reps, min [0-9]+ us, median [0-9]+ us, max [0-9]+ us\$"
        c=$(grep -cE "$re" "$log"); [ "$c" -eq 1 ] && n=$((n + 1)) || missing="$missing ${name%% *}"
    done < <(tr '|' '\n' <<< "$R0_OPS")
    while IFS= read -r name; do
        re="^perf: ${name}: [0-9]+ frames in [0-9]+ ms, [0-9]+\\.[0-9] fps; frame min [0-9]+ us, median [0-9]+ us, max [0-9]+ us\$"
        c=$(grep -cE "$re" "$log"); [ "$c" -eq 1 ] && n=$((n + 1)) || missing="$missing ${name%% *}"
    done < <(tr '|' '\n' <<< "$R0_LOOPS")
    re='^perf: total [0-9]+ ticks, heap arena [0-9]+ KiB$'
    c=$(grep -cE "$re" "$log"); [ "$c" -eq 1 ] && n=$((n + 1)) || missing="$missing total"
    c=$(grep -cxF "$R0_DONE" "$log"); [ "$c" -eq 1 ] && n=$((n + 1)) || missing="$missing done"
    extra=$(( $(grep -cE '^perf: ' "$log") - n ))
    echo "R0 FORMAT lines=$n missing=${missing:- none} extra=$extra"
}
R0_F=$(r0_format "$R0_LOG")
echo "      $R0_F"
if [ "$R0_F" = "R0 FORMAT lines=33 missing= none extra=0" ]; then
    pass "[1.6] R0: test=perf: the probe logged its calibration, all 25 operations' lines, all 5 frame loops' lines and its end line in the agreed format ($R0_DONE)"
else
    fail "[1.6] R0: test=perf: the probe's lines ($R0_F; $(grep -E '^perf: .*(skipped|failed|nothing measured)' "$R0_LOG" | head -n 3 | tr '\n' ' '))"
fi
# r0_figures <log>: "R0 FIGURES tsc=<n> ops=<n> loops=<n> bad=<n>": each
# operation's min <= median <= max; each loop at least 1 frame, its fps
# (tenths) = frames x 10000 / ms (whole numbers), min <= median <= max.
r0_figures() {
    awk '
        /^perf: start / { for (i = 1; i <= NF; i++) if ($i == "tsc_per_tick") tsc = $(i + 1) }
        /^perf: .*: 5 reps, / {
            ops++; for (i = 1; i <= NF; i++) { if ($i == "min") a = $(i + 1); if ($i == "median") b = $(i + 1); if ($i == "max") c = $(i + 1) }
            if (!(a + 0 <= b + 0 && b + 0 <= c + 0)) { bad++; print "R0 BAD " $0 }
        }
        /^perf: .* frames in [0-9]+ ms, / {
            loops++
            for (i = 1; i <= NF; i++) {
                if ($i == "frames" && $(i + 1) == "in") { f = $(i - 1); ms = $(i + 2) }
                if ($i == "fps;") fps = $(i - 1)
                if ($i == "min") a = $(i + 1); if ($i == "median") b = $(i + 1); if ($i == "max") c = $(i + 1)
            }
            split(fps, q, "."); want = (ms > 0) ? int(f * 10000 / ms) : -1
            if (!(f + 0 >= 1 && ms + 0 > 0 && q[1] * 10 + q[2] == want && a + 0 <= b + 0 && b + 0 <= c + 0)) { bad++; print "R0 BAD " $0 }
        }
        END { printf "R0 FIGURES tsc=%d ops=%d loops=%d bad=%d\n", tsc, ops, loops, bad }' "$1"
}
R0_G=$(r0_figures "$R0_LOG")
grep '^R0 BAD ' <<< "$R0_G" | head -n 5 | sed 's/^/      /'
R0_GL=$(grep '^R0 FIGURES ' <<< "$R0_G")
echo "      $R0_GL"
# 1.6a R4-2c (CHANGED): ops=24 (magnify-step; was 23).
# 1.6a R4-3 (CHANGED): ops=25 (appgrid-open; was 24).
if grep -qE '^R0 FIGURES tsc=[1-9][0-9]* ops=25 loops=5 bad=0$' <<< "$R0_GL"; then
    pass "[1.6] R0: test=perf: every figure is consistent (tsc_per_tick above 0; min <= median <= max for every operation; every frame loop at least 1 frame, its fps equal to frames x 10000 / ms in tenths)"
else
    fail "[1.6] R0: test=perf: the figures are not consistent ($R0_GL)"
fi
# The figures, one line for a later stage (report only).
echo "      PERF_FIGURES $(awk '/^perf: .*: 5 reps, / { for (i = 1; i <= NF; i++) if ($i == "median") printf "%s=%sus ", $2, $(i + 1) }
                             /^perf: .* frames in / { for (i = 1; i <= NF; i++) if ($i == "fps;") printf "%s=%sfps ", $2, $(i - 1) }' "$R0_LOG")"
# 1.6a R2 (the owner's rule from R2 on): every median also as a ratio to
# the same boot's present median, so the runner's speed cancels (report
# only; a frame loop's figure is its frame median).
echo "      PERF_RATIOS $(awk '/^perf: present 1024x768: / { for (i = 1; i <= NF; i++) if ($i == "median") p = $(i + 1) }
                            /^perf: .*(: 5 reps, | frames in )/ { for (i = 1; i <= NF; i++) if ($i == "median") { n[++k] = $2; v[k] = $(i + 1) } }
                            END { for (j = 1; j <= k; j++) printf "%s=%s ", n[j], (p > 0 ? sprintf("%.3f", v[j] / p) : "?") }' "$R0_LOG")"
# Check 3: each other desktop boot of part 8 reached the desktop (Desktop:
# shown) and logged no perf: line.
R0_N=0; R0_BADO=""
for f in $R0_OTHERS; do
    if [ -s "$f" ] && grep -qE '^Desktop: shown on ' "$f" && ! grep -qE '^perf: ' "$f"; then
        R0_N=$((R0_N + 1))
    else
        R0_BADO="$R0_BADO ${f##*/}"
    fi
done
echo "      R0 OTHERS $R0_N of $(wc -w <<< "$R0_OTHERS") desktop boots without a perf: line${R0_BADO:+ (not:$R0_BADO)}"
if [ "$R0_N" -eq 9 ] && [ -z "$R0_BADO" ]; then
    pass "[1.6] R0: the probe never runs without test=perf: part 8's 9 other desktop boots (K1, K2, U1, U2, U3 a-c, U4, U5; test=desktop) reached the desktop and logged no perf: line"
else
    fail "[1.6] R0: the probe without test=perf: $R0_N of 9 desktop boots qualify (not:$R0_BADO)"
fi
echo "      [1.6] R0: $(( $(date +%s) - R0_T0 )) s (report only)"

# ---- 1.6a R1: e) re-timed from three separate boots ----
# docs/plans/1.6.md, the R1 row (the owner's decision Q4, 18 Dec 2026): the
# probe now times R1's own drawing (ui_fx.h); two more test=perf boots
# (runs 2 and 3; run 1 is R0's boot above, which R0's checks keep judging)
# must each log every line in R0's format with consistent figures. Then e)
# is re-timed from the three runs, logged and not judged (a slow runner
# cannot fail the run): the median of the three drag-strong frame medians,
# and the band by the owner's mapping (pass: that median <= 40 ms, the
# median of the three drag-strong maxima <= 60 ms and the median of the
# three recompose-strong medians <= 40 ms; middle: only the drag over its
# lines; fail: recompose-strong over 40 ms). R1_LOGS (empty by default:
# the two boots below) lets the check's two-way proof read changed logs.
R1_T0=$(date +%s)
if [ -z "${R1_LOGS:-}" ]; then
    R1_LOGS="$OUT/serial-perf-2.log $OUT/serial-perf-3.log"
    [ -s "$OUT/madire-os-desktop-perf.iso" ] && DT_ISO=$OUT/madire-os-desktop-perf.iso || desktop_iso "perf" "test=perf" ""
    for f in $R1_LOGS; do
        if [ -n "$DT_ISO" ]; then
            boot_until "$f" 240 "$R0_DONE" -m 128M -cdrom "$DT_ISO"
        else
            : > "$f"
        fi
    done
fi
# r1_figure <log> <name> <field>: the field (median or max, in us) of the
# operation's or loop's line, or "?".
r1_figure() {
    awk -v name="$2" -v field="$3" '$2 == name || $2 == name ":" {
        for (i = 1; i <= NF; i++) if ($i == field) { v = $(i + 1) } }
        END { print (v == "" ? "?" : v) }' "$1"
}
R1_OK=0; R1_DS=""; R1_MX=""; R1_RC=""
for f in $R0_LOG $R1_LOGS; do
    R1_DS="$R1_DS $(r1_figure "$f" drag-strong median)"
    R1_MX="$R1_MX $(r1_figure "$f" drag-strong max)"
    R1_RC="$R1_RC $(r1_figure "$f" recompose-strong median)"
done
for f in $R1_LOGS; do
    grep -E '^perf: ' "$f" | sed 's/^/      /'
    fm=$(r0_format "$f"); fg=$(r0_figures "$f" | grep '^R0 FIGURES ')
    echo "      ${f##*/}: $fm; $fg"
    # 1.6a R4-2 (CHANGED): 31 lines and 23 operations (frost-build, frost-rows).
    # 1.6a R4-2c (CHANGED): 32 lines and 24 operations (magnify-step).
    # 1.6a R4-3 (CHANGED): 33 lines and 25 operations (appgrid-open).
    if [ "$fm" = "R0 FORMAT lines=33 missing= none extra=0" ] &&
       grep -qE '^R0 FIGURES tsc=[1-9][0-9]* ops=25 loops=5 bad=0$' <<< "$fg"; then
        R1_OK=$((R1_OK + 1))
    fi
done
# The figures in ms (one decimal), the medians of three, and the band.
R1_E=$(awk -v ds="$R1_DS" -v mx="$R1_MX" -v rc="$R1_RC" 'function med(s,   a, n) {
        n = split(s, a, " "); if (n != 3 || s ~ /\?/) return -1
        if (a[1] + 0 > a[2] + 0) { t = a[1]; a[1] = a[2]; a[2] = t }
        if (a[2] + 0 > a[3] + 0) { t = a[2]; a[2] = a[3]; a[3] = t }
        if (a[1] + 0 > a[2] + 0) { t = a[1]; a[1] = a[2]; a[2] = t }
        return a[2] + 0 }
    BEGIN {
        n = split(ds, d, " "); out = ""
        for (i = 1; i <= n; i++) out = out (i > 1 ? " / " : "") (d[i] == "?" ? "?" : sprintf("%.1f", d[i] / 1000))
        m = med(ds); x = med(mx); r = med(rc)
        band = (m < 0 || x < 0 || r < 0) ? "unknown" : (m <= 40000 && x <= 60000 && r <= 40000) ? "pass" : (r <= 40000) ? "middle" : "fail"
        printf "%s ms, median of medians %s ms (band: %s", out, (m < 0 ? "?" : sprintf("%.1f", m / 1000)), band }')
echo "      R1 E drag-strong medians $R1_E; maxima (us):$R1_MX; recompose-strong medians (us):$R1_RC)"
if [ "$R1_OK" -eq 2 ]; then
    pass "[1.6] R1: test=perf runs 2 and 3 each logged the calibration, all 25 operations', all 5 loops' lines and the end line, every figure consistent; e) re-timed: drag-strong medians $R1_E, logged, not judged)"
else
    fail "[1.6] R1: test=perf runs 2 and 3: $R1_OK of 2 logged every line in its format with consistent figures ($(grep -hE '^perf: .*(skipped|failed|nothing measured)' $R1_LOGS 2>/dev/null | head -n 3 | tr '\n' ' '))"
fi
echo "      [1.6] R1: $(( $(date +%s) - R1_T0 )) s (report only)"

# ---- 1.6a R2: the font module at boot ----

section "[1.6] R2: the font module at boot (B1-B4)"
# 1.6a R2 (the owner's GO, 19 Dec 2026; the pre-code report's section 11,
# B1-B4, decision Q10: four boots). Each ISO is the real one's tree and
# limine.conf (as the keylog fixture makes it: the 7 program modules and
# the module line of the default entry), with "cmdline: test=desktop
# desktoplog mouselog" after the default entry's path; only the module
# differs: B1 the build's, B2 none (the module lines removed), B3 one
# payload byte flipped, B4 cut by 4,096 bytes (Limine loads it shorter).
# Each boot's first screen is compared with tests/desktop_ref.py drawing
# with the font the kernel must have used (B2-B4 with DT_NOFONT=1: the
# bitmap font; qmp_desktop.py's FONT line checks the kernel's uifont line
# against it). R2_LOGDIR (empty by default: the boots below) lets the
# checks' two-way proof read changed logs and outputs.
R2_T0=$(date +%s)
R2_MOD=$OUT/isodir/boot/madire-ui.font
R2_SIZE=$(wc -c < "$R2_MOD")
R2_SUM=$(python3 -c 'import struct, sys; print("0x%08x" % struct.unpack_from("<I", open(sys.argv[1], "rb").read(), 20)[0])' "$R2_MOD")
r2_iso() {   # r2_iso <name> <none|good|flipped|cut>: R2_ISO, the ISO made (empty if not)
    local dir=$OUT/isofont-$1
    R2_ISO=$OUT/madire-os-font-$1.iso
    limine_tree "$dir"
    cp -r "$OUT/isodir/boot/prog" "$dir/boot/prog"
    sed '0,/^\( *\)path: boot():\/boot\/madire\.kernel$/s//&\n\1cmdline: test=desktop desktoplog mouselog/' \
        "$OUT/limine.conf" > "$dir/boot/limine/limine.conf"
    case $2 in
        none) rm -f "$dir/boot/madire-ui.font"
              sed -i '/^ *module_path: boot():\/boot\/madire-ui\.font$/d; /^ *module_string: madire-ui\.font$/d' \
                  "$dir/boot/limine/limine.conf" ;;
        flipped) python3 -c 'import sys; m = bytearray(open(sys.argv[1], "rb").read()); m[100000] ^= 1; open(sys.argv[1], "wb").write(m)' \
                     "$dir/boot/madire-ui.font" ;;
        cut) truncate -s "$((R2_SIZE - 4096))" "$dir/boot/madire-ui.font" ;;
    esac
    echo "      $1: module $(wc -c < "$dir/boot/madire-ui.font" 2>/dev/null || echo none) bytes; limine.conf module lines: $(grep -c 'madire-ui\.font$' "$dir/boot/limine/limine.conf")"
    limine_iso "$dir" "$R2_ISO" || { echo "      the test ISO could not be made"; R2_ISO=""; }
}
for r2_b in "b1 good 0" "b2 none 1" "b3 flipped 1" "b4 cut 1"; do
    # shellcheck disable=SC2086
    set -- $r2_b
    if [ -z "${R2_LOGDIR:-}" ]; then
        r2_iso "$1" "$2"
        if [ -n "$R2_ISO" ]; then
            DT_NOFONT=$3 DT_UNTIL="System ready." desktop_boot "$OUT/serial-font-$1.log" "$R2_ISO" 1024x768 screen
        else
            DT_OUT=""; : > "$OUT/serial-font-$1.log"
        fi
    else
        cp "$R2_LOGDIR/serial-font-$1.log" "$OUT/serial-font-$1.log"
        DT_OUT=$(cat "$R2_LOGDIR/serial-font-$1.desktop.txt")
    fi
    grep -E "^uifont: |^Program modules: |^Desktop: shown " "$OUT/serial-font-$1.log" | sed 's/^/      /'
    printf -v "R2_OUT_$1" '%s' "$DT_OUT"
done
r2_screen() {   # r2_screen <b> <interface|bitmap>: the first frame equal to the model drawing with that font
    local out
    out=$(eval "echo \"\$R2_OUT_$1\"")
    grep -qE "^SCREEN 1 size=1024x768 differ=0 " <<< "$out" && grep -qE "^FONT $2 \(the kernel: uifont: " <<< "$out"
}
r2_clean() {    # r2_clean <log>: reached System ready; no PANIC, no FAILED line
    grep -q "^System ready\. " "$1" && ! grep -qE "PANIC|FAILED" "$1"
}
R2_B1=$OUT/serial-font-b1.log
if grep -qxF "uifont: madire-ui.font 1.0: 28 faces (7 at 4 scales), $R2_SIZE bytes, checksum $R2_SUM; scale 100 %: 13/400 and 13/600 in use" "$R2_B1" &&
   [ "$(grep -c '^uifont: ' "$R2_B1")" -eq 1 ]; then
    pass "[1.6] R2: B1: the module loaded: uifont: madire-ui.font 1.0: 28 faces (7 at 4 scales), $R2_SIZE bytes, checksum $R2_SUM; scale 100 %: 13/400 and 13/600 in use (one uifont line)"
else
    fail "[1.6] R2: B1: no uifont line naming the module in use, or more than one ($(grep '^uifont: ' "$R2_B1" | tr '\n' ' '))"
fi
if grep -qE "^Program modules: 7 accepted, 0 refused \(at most 8\)$" "$R2_B1" && ! grep -q "^Program module [0-9]* 'madire-ui" "$R2_B1"; then
    pass "[1.6] R2: B1: the font module is not a program: Program modules: 7 accepted, 0 refused (at most 8)"
else
    fail "[1.6] R2: B1: the program modules ($(grep -E "^Program modules?" "$R2_B1" | tail -n 2 | tr '\n' ' '))"
fi
if r2_screen b1 interface && r2_clean "$R2_B1"; then
    pass "[1.6] R2: B1: the desktop's first frame in the interface font equals tests/desktop_ref.py's rendering with madire-ui.font pixel for pixel (FONT interface); no PANIC or FAILED line"
else
    fail "[1.6] R2: B1: the first frame or the boot ($(grep -E '^(SCREEN 1|FONT|qmp_desktop)' <<< "$R2_OUT_b1" | tr '\n' ' '); see ${R2_B1##*/})"
fi
# B2-B4: <boot>|<the uifont line, as an extended regex>|<what was done>.
for r2_b in "b2|uifont: no module madire-ui\\.font; the bitmap font used|no module" \
            "b3|uifont: madire-ui\\.font refused \\(checksum 0x[0-9a-f]{8}, expected $R2_SUM\\); the bitmap font used|one payload byte flipped" \
            "b4|uifont: madire-ui\\.font refused \\(truncated: $((R2_SIZE - 4096)) bytes, the header says $R2_SIZE\\); the bitmap font used|the module cut by 4,096 bytes"; do
    IFS='|' read -r r2_bn r2_want r2_what <<< "$r2_b"
    r2_log=$OUT/serial-font-$r2_bn.log
    if [ "$(grep -c '^uifont: ' "$r2_log")" -eq 1 ] && grep -qxE "$r2_want" "$r2_log" &&
       grep -qE "^Program modules: 7 accepted, 0 refused \(at most 8\)$" "$r2_log" && r2_clean "$r2_log"; then
        pass "[1.6] R2: ${r2_bn^^}: $r2_what: the one uifont line says so ($(grep '^uifont: ' "$r2_log")); the 7 programs accepted; System ready, no PANIC or FAILED line"
    else
        fail "[1.6] R2: ${r2_bn^^}: $r2_what: the uifont line, the programs or the boot ($(grep -E '^uifont: |PANIC' "$r2_log" | head -n 2 | tr '\n' ' '); see ${r2_log##*/})"
    fi
    if r2_screen "$r2_bn" bitmap; then
        pass "[1.6] R2: ${r2_bn^^}: $r2_what: the desktop's first frame in the bitmap font equals tests/desktop_ref.py's bitmap-font rendering pixel for pixel (FONT bitmap)"
    else
        fail "[1.6] R2: ${r2_bn^^}: $r2_what: the first frame ($(eval "echo \"\$R2_OUT_$r2_bn\"" | grep -E '^(SCREEN 1|FONT|qmp_desktop)' | tr '\n' ' '))"
    fi
done
echo "      [1.6] R2: $(( $(date +%s) - R2_T0 )) s (report only)"
