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
