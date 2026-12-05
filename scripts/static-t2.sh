#!/bin/bash
# scripts/static-t2.sh <source folder>: T2 for part static's 1.5 stage 15d
# checks (never evidence; the owner runs it by hand in the Kali VM after
# scripts/kali-trial.sh, on the folder that script printed, its src/; or
# scripts/remote-regress.ps1 -Target Kali -Trial -StaticT2 runs it).
# It builds build/desktopdump there, extracts the section "[1.5] The text
# selections and the text menus ... (stage 15d)" from
# tests/qemu-part-static.sh unchanged except its mode and scene lists (one
# mode, 1024x768x32, three scenes: textfield_sel, viewer_sel, rmenu_field)
# and its contrast check's scene list (those three), and runs it three
# times in three new folders, each with a wrapper in place of
# build/desktopdump:
#   good    the tool's own output;
#   broken  one byte of each picture changed, and a colour pair that is no
#           row of the Design Guide's table (text 112447 on bg.deep) added
#           to the pairs file;
#   anchor  each picture missing, and the pairs file removed.
# Expected: good passes the three scene checks and the contrast check;
# broken and anchor fail all four. It installs and deletes nothing outside
# the new folders. (1.5 stage 14b's version proved the hand pointer and
# files_band the same way: run 46279174610's trial; 1.5 stage 15b's
# desk_selected, desk_drop and desk_ask: the trials of 0b09369 and 3925dd4;
# 1.5 stage 15c's files_tree, rmenu_win and rmenu_taskbar: the trials of
# ac31499, 9048b72, fc5d76e and fd5fc3f.)
set -u
export PYTHONDONTWRITEBYTECODE=1        # no bytecode cache in the source tree (the trial's final hash check)
SRC=${1:?usage: bash static-t2.sh <source folder>}
cd "$SRC" || { echo "static-t2: cannot enter $SRC" >&2; exit 2; }
[ -f tests/qemu-part-static.sh ] || { echo "static-t2: $SRC is not a Madire OS source folder" >&2; exit 2; }
if command -v gcc-15 > /dev/null && ! gcc --version | head -n 1 | grep -q ' 15\.'; then
    mkdir -p build/t2bin && ln -sf "$(command -v gcc-15)" build/t2bin/gcc && export PATH="$PWD/build/t2bin:$PATH"
fi
make build/desktopdump > build/static-t2-make.log 2>&1 ||
    { echo "static-t2: the host tool did not build (build/static-t2-make.log)" >&2; exit 1; }
T2=$PWD/build/static-t2-$(date +%Y%m%d-%H%M%S)
mkdir "$T2" || exit 2                   # no -p: never reuse a folder
sed -n '/^section "\[1\.5\] The text selections and the text menus .*(stage 15d)"$/,/^echo "      \[1\.5\] the S15d static section: /p' \
    tests/qemu-part-static.sh |
    sed 's/^for mode in "800 600 4" .*; do$/for mode in "1024 768 4"; do/;
         s/^    for scene in textfield_sel viewer_sel .*; do$/    for scene in textfield_sel viewer_sel rmenu_field; do/' |
    python3 -c 'import sys
s = sys.stdin.read()
old = r"distinct pairs from 6 scenes \(rmenu_console rmenu_field rmenu_pathbar rmenu_viewer textfield_sel viewer_sel\)"
sys.stdout.write(s.replace(old, r"distinct pairs from 3 scenes \(rmenu_field textfield_sel viewer_sel\)"))' > "$T2/section.sh"
grep -q '^for mode in "1024 768 4"; do$' "$T2/section.sh" &&
    grep -q '^    for scene in textfield_sel viewer_sel rmenu_field; do$' "$T2/section.sh" &&
    grep -qF 'distinct pairs from 3 scenes \(rmenu_field textfield_sel viewer_sel\)' "$T2/section.sh" ||
    { echo "static-t2: the section's mode, scene or contrast scene list was not found" >&2; exit 1; }
REAL_D=$PWD/build/desktopdump
for c in good broken anchor; do
    mkdir "$T2/$c"
    cat > "$T2/$c/desktopdump" <<EOF
#!/bin/bash
"$REAL_D" "\$@"
rc=\$?
case $c in
broken) python3 -c 'import sys; p = sys.argv[1]; b = bytearray(open(p, "rb").read()); i = len(b) // 2; b[i] ^= 0x40; open(p, "wb").write(b)' "\$5"
        [ -n "\${DESKTOP_PAIRS:-}" ] && echo "PAIR text 112447 0B1220 1 \$4" >> "\$DESKTOP_PAIRS" ;;
anchor) rm -f "\$5"
        [ -n "\${DESKTOP_PAIRS:-}" ] && rm -f "\$DESKTOP_PAIRS" ;;
esac
exit \$rc
EOF
    chmod +x "$T2/$c/desktopdump"
    (
        OUT=$T2/$c
        DREF=$PWD/tests/desktop_ref.py
        section() { :; }
        pass() { echo "PASS $1"; }
        fail() { echo "FAIL $1"; }
        # shellcheck disable=SC1091
        . "$T2/section.sh"
    ) > "$T2/$c/checks.txt" 2>&1
done
echo "static-t2 result (never evidence): $T2"
SC='(the scene (textfield_sel|viewer_sel|rmenu_field) at|the (textfield_sel|viewer_sel|rmenu_field) scene at)'
for c in good broken anchor; do
    s=$(grep -E "^(PASS|FAIL) \[1\.5\] $SC" "$T2/$c/checks.txt" | cut -c1-4 | tr '\n' ' ')
    k=$(grep -E '^(PASS|FAIL) \[1\.5\] contrast: .*(the text selections|S15d scenes)' "$T2/$c/checks.txt" | cut -c1-4)
    echo "case $c: scenes textfield_sel, viewer_sel, rmenu_field 1024x768x32 ${s:-NONE}; contrast ${k:-NONE}"
done
G=$(grep -cE "^PASS \[1\.5\] ($SC|contrast: every colour pair the text selections)" "$T2/good/checks.txt")
B=$(grep -cE "^FAIL \[1\.5\] ($SC|contrast: a colour pair of the S15d scenes)" "$T2/broken/checks.txt")
A=$(grep -cE "^FAIL \[1\.5\] ($SC|contrast: a colour pair of the S15d scenes)" "$T2/anchor/checks.txt")
if [ "$G" -eq 4 ] && [ "$B" -eq 4 ] && [ "$A" -eq 4 ]; then
    echo "STATIC T2: PASS (good passes all four; broken and anchor fail all four)"
else
    echo "STATIC T2: FAIL (good $G/4 passed, broken $B/4 failed, anchor $A/4 failed; see $T2/*/checks.txt)"
fi
