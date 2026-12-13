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
        desk_icons) what="the desktop's icons (the Trash and six items in columns, each with its bg.deep edge, the names on bg.deep plates, cut with '...')" ;;
        desk_selected) what="two desktop icons selected (their fill and accent bar), the focus ring on one" ;;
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
if [ "$(printf '%s\n' "$CONTRAST15" | tail -n 1)" = "CONTRAST result: PASS" ] &&
   printf '%s\n' "$CONTRAST15" | grep -qE '^CONTRAST tables: .*; [1-9][0-9]* distinct pairs from 8 scenes \(desk_ask desk_band desk_drop desk_full desk_icons desk_message desk_rename desk_selected\)$' &&
   printf '%s\n' "$CONTRAST15" | grep -qE '^CONTRAST carried pass carried-bar [0-9A-F]+ on [0-9A-F]+ .*: surface\.active on bg\.deep' &&
   printf '%s\n' "$CONTRAST15" | grep -qE '^CONTRAST carried pass carried-pointer [0-9A-F]+ on [0-9A-F]+ .*: surface\.hover on bg\.deep'; then
    pass "[1.5] contrast: every colour pair the desktop's icons (their edges, names on their plates, marks, the band, the rename field) and the desktop's dialog draw (five modes) is a row of the Design Guide's section 12 table with a passing ratio, recomputed from tokens.h; a selected icon's fill carried by its accent bar, a drop target's by the pointer"
else
    fail "[1.5] contrast: a colour pair of the S15b scenes is not in the Design Guide's section 12 table, does not pass, or a carried fill lacks its mark (see the CONTRAST lines)"
fi
echo "      [1.5] the S15b static section: $(( $(date +%s) - W15_T0 )) s (report only)"

# ---- 1.3 stage 8: the switch ----

section "[1.3] The splash-to-desktop handover and the VirtualBox desktop group's references (stage 8)"
# The handover's rule on the references themselves, in the five modes of the
# desktop's checks above: make-wallpaper.py's splash in its ready state
# against desktop_ref.py's desktop (tests/desktop_ref.py's handover_check):
# the M's box identical pixel for pixel, every other difference inside the
# wordmark, the ready line or the taskbar (the QEMU handover sections of
# parts 2 and 3 check the kernel's own two screens with the same rule).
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
if [ "$(grep -cE '^HANDOVER [0-9]+x[0-9]+ m_box=[0-9]+,[0-9]+,[0-9]+x[0-9]+ m_differ=0 outside=0$' <<< "$HO")" -eq 5 ]; then
    pass "[1.3] the handover on the references in five modes: make-wallpaper.py's ready state and desktop_ref.py's desktop have the M's box identical pixel for pixel and differ only in the wordmark, the ready line and the taskbar"
else
    fail "[1.3] the handover on the references: $(grep -vE 'm_differ=0 outside=0$' <<< "$HO" | tr '\n' ' ')"
fi
# The VirtualBox desktop group's plan and references (tests/screen_ref.py;
# the group runs in stage 9, on the owner's host): the plan replays its steps
# through desktop_ref.py's model without an error, and after the run every
# shot gets its reference; here with a fixed usable memory (4095 MB). The
# graphics group's two references (the desktop at System ready, the Console
# window after clear) are made too, and the first equals the plan's "ready".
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
   grep -qxF "MASK 968 740 40 16 (the clock's cells)" <<< "$VBG" && cmp -s "$VB/desktop.rgb" "$VB/desktop-ready.rgb" &&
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
        "wait:$(k16_read 6 empty)" fsync \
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
