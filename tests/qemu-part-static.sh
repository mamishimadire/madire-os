# Madire OS QEMU tests, part static (0.12, stage 0c): the checks that boot
# nothing (since 1.3 stage 8a, one section at the end boots: the hidden
# boot menu's, moved unchanged from part 4 for the shards' balance):
# Multiboot header, [0.8] reproducible build (needs make repro),
# [0.10] version read once. Sourced by tests/qemu-tests.sh (a full run, or
# --shard static). Apart from this header, every line was moved unchanged
# from the single script. 0.13 stage 3a: the Multiboot header check uses
# scripts/check-multiboot.py, the default-entry title comes from limine.conf,
# and the [0.13] checks of the Limine ISO are added at the end. 1.0 stage 0a:
# the [1.0] check of Madire's licence files at the ISO root. 1.0 stage 1:
# the 0.13 report's comparison with v0.12's kernel (decided no check) removed.
# 1.1 stage 1: the default entry's title is "Boot Madire OS" (C1), and the
# [1.1] checks of the boot menu's global options and its wallpaper (S1-S3)
# are added at the end. 1.2 stage 2: the size report (no check) at the end;
# stage 3 labels its lines shipped or test-only. 1.2 stage 6: the [1.2]
# checks of the console font (pinned files, regeneration, the ISO's
# notices, the name) before the size report. 1.2 stage 8: after them, the
# integer make-wallpaper.py against v1.1's wallpaper, the splash's
# generated data, and the kernel's splash code (tests/splashdump.c) against
# make-wallpaper.py in five modes. 1.2 stage 10: the splash's ready state
# in two more. 1.3 stage 2: before the size report, the [1.3] checks of
# the desktop toolkit (tokens.h against the Design Guide, the toolkit's
# objects compiled with the kernel's flags, tests/desktopdump.c against
# tests/desktop_ref.py in five modes). 1.3 stage 3b: after them, the
# desktop's background and taskbar against desktop_ref.py in five modes.
# 1.3 stage 4a: the windows and the contrast check; stage 4b: the Console
# window's scenes and their contrast check. 1.3 stage 7a: before the size
# report, the self-test of boot_until's stop with a fake QEMU. 1.3 stage 8:
# before the moved boot-menu section, the handover's rule on the references
# and the VirtualBox desktop group's plan and references. 1.4 stage 2: at
# the end, the test-image tools' probe and self-checks (tests/disk-lib.sh).
# 1.4 stage 3: after them, the PCI scan's three -kernel boots (tests/qmp_pci.py).
# 1.4 stage 4: at the end, the AHCI driver's read-only checks (source and
# madire.elf) and its test=diskread boot. 1.4 stage 6: at the end, the ext2
# read core's checks (tests/ext2dump.c against debugfs, the feature policy,
# the sanitizers over corrupted images); no boot.
# 1.5 stage 2: the boot_until self-test (1.3 stage 7a), the handover's
# references (1.3 stage 8) and the hidden boot menu's section moved,
# unchanged, to part 5 (tests/qemu-part-5.sh; the shards' balance).
# 1.5 stage 15a: the 1.4 storage sections (stages 2-11, from the
# test-image tools to the power cuts) moved, unchanged, to part 7
# (tests/qemu-part-7.sh; docs/plans/1.5.md note (16)); one line of the PCI
# scan's, PCI_READY, stays here for the [1.5] Trash section.
# 1.6 stage 1b: the kernel's splash code against make-wallpaper.py (1.2
# stage 8), the desktop's background and taskbar (1.3 stage 3b) and the
# desktop's icons and its dialog (1.5 stage 15b) moved, unchanged, to part
# 8 (tests/qemu-part-8.sh; docs/plans/1.6.md section C1b).

section "Multiboot header"
# 0.13: scripts/check-multiboot.py (Madire's own, at least as strict as
# grub-file --is-x86-multiboot, which it replaced in 0.13).
MBCHECK=$(dirname "$0")/../scripts/check-multiboot.py
python3 "$MBCHECK" "$KERNEL" | sed 's/^/      /'
if python3 "$MBCHECK" "$KERNEL" >/dev/null; then pass "kernel has a valid Multiboot header"
else fail "kernel has no valid Multiboot header"; fi

# ---- 0.8: reproducible build ----

# `make repro` (run by `make test` before this script) built the kernel
# twice from clean, in two trees created in opposite file orders, and
# recorded the sha256 sums in build/repro/sha256.txt.
section "[0.8] Reproducible build (make repro)"
SUMS=$OUT/repro/sha256.txt
cat "$SUMS" 2>/dev/null | sed 's/^/      /'
sum_of() { F="$1" awk '$2 == ENVIRON["F"] { print $1 }' "$SUMS" 2>/dev/null; }
same_sum() {   # same_sum <description> <file> <file>
    local x y
    x=$(sum_of "$2"); y=$(sum_of "$3")
    if [ -n "$x" ] && [ "$x" = "$y" ]; then pass "$1 ($x)"
    else fail "$1 (${x:-missing} vs ${y:-missing})"; fi
}
same_sum "[0.8] madire.elf byte-identical in two clean builds" a/build/madire.elf b/build/madire.elf
same_sum "[0.8] madire.kernel byte-identical in two clean builds" a/build/madire.kernel b/build/madire.kernel
same_sum "[0.8] the kernel under test is the reproducible one" a/build/madire.kernel ../madire.kernel

section "[0.10] Version read once by the test harness"
if [ -n "$VERSION" ]; then pass "[0.10] version read from kernel/kernel.h: $VERSION (every version check uses it)"
else fail "[0.10] no version read from kernel/kernel.h"; fi
# 0.13: the boot menu is limine.conf; its first entry (the first line starting
# with a single "/") is the default one. 1.1: the title no longer carries the
# version; the wallpaper does (checked by S2a).
TITLE=$(grep -m1 -E '^/[^/]' "$OUT/limine.conf")
if [ "$TITLE" = "/Boot Madire OS" ]; then
    pass "[0.10] boot menu: the default entry is titled 'Boot Madire OS'"
else
    fail "[0.10] default boot entry: '$TITLE', expected '/Boot Madire OS'"
fi

# ---- 0.13: the Limine ISO (checks that boot nothing) ----

section "[0.13] scripts/check-multiboot.py: the real kernel, and each refusal"
MBOUT=$(python3 "$MBCHECK" "$KERNEL")
# 1.2 stage 5 (docs/plans/1.2.md, D1): flags 0x00010003 -> 0x00010007, the
# video request (bit 2) added; the mode fields are checked by [1.2] below.
if [ $? -eq 0 ] && grep -qE '^MULTIBOOT OK: header at offset [0-9]+, flags 0x00010007, a\.out kludge: load 0x00100000-0x[0-9a-f]{8}, bss end 0x[0-9a-f]{8}, entry 0x[0-9a-f]{8}$' <<< "$MBOUT"; then
    pass "[0.13] check-multiboot.py accepts the real kernel (flags 0x00010007, a.out kludge, video mode requested, loaded at 1 MiB)"
else
    fail "[0.13] check-multiboot.py on the real kernel: $MBOUT"
fi
mb_refuses() {   # mb_refuses <mutation> <reason regex> <description>
    local out
    out=$(python3 "$MBCHECK" "$KERNEL" --mutate "$1")
    if [ $? -eq 1 ] && grep -qE "^MULTIBOOT BAD: $2" <<< "$out"; then pass "[0.13] check-multiboot.py refuses $3"
    else fail "[0.13] check-multiboot.py with --mutate $1: $out"; fi
}
mb_refuses magic "no Multiboot magic" "a wrong magic"
mb_refuses checksum "checksum 0x[0-9a-f]{8} at offset [0-9]+" "a wrong checksum"
mb_refuses aout-outside "load_end_addr 0x[0-9a-f]{8} is beyond the file" "a.out fields outside the file"

section "[0.13] The ISO: Limine's files, the notices, no file of the previous boot loader"
# The files that stay byte-identical to the pinned v12.9.3 package (0.13
# stage 1: bios-install changes only the ISO's system area; xorriso's
# -boot-info-table changes limine-bios-cd.bin, so it is not compared).
LPIN="limine-bios.sys 67ba6238aaaa34d5e2c6206932b979f6115fd427b8203aca06c88c3a36a5b0ab
LICENSE f174b8ff78f6f8982a1fc992668f8486eb8cf598f6938923c22e9bb50f8338a8
3RDPARTY.md 292659d622cddafe3ddab7506e9c501d4a2f7af395090767d9357203e30029a8"
rm -rf "$OUT/iso-extract" && mkdir -p "$OUT/iso-extract"
xorriso -osirrox on -indev "$ISO" -extract /boot/limine "$OUT/iso-extract" >/dev/null 2>&1
LBAD=""
while read -r f want; do
    got=$(sha256sum < "$OUT/iso-extract/$f" 2>/dev/null | cut -d' ' -f1)
    echo "      /boot/limine/$f: ${got:-missing}"
    [ "$got" = "$want" ] || LBAD="$LBAD $f"
done <<< "$LPIN"
if [ -z "$LBAD" ]; then pass "[0.13] ISO: limine-bios.sys, LICENSE and 3RDPARTY.md match the pinned package's SHA-256"
else fail "[0.13] ISO: differs from the pinned package:$LBAD"; fi
ISOLIST=$(xorriso -indev "$ISO" -find / -type f 2>/dev/null | tr -d "'")
if grep -qx '/boot/limine/LICENSE' <<< "$ISOLIST" && grep -qx '/boot/limine/3RDPARTY.md' <<< "$ISOLIST" &&
   ! grep -qi 'grub' <<< "$ISOLIST"; then
    pass "[0.13] ISO: Limine's LICENSE and 3RDPARTY.md included, no file of the previous boot loader"
else
    fail "[0.13] ISO: notices missing or a file of the previous boot loader present ($(grep -ci grub <<< "$ISOLIST") paths)"
fi

section "[1.0] The ISO: Madire's licence files at its root"
# 1.0 stage 0a (Apache 2.0, section 4): each file extracted from the ISO root
# must have the SHA-256 of the repository's copy.
REPO=$(dirname "$0")/..
rm -rf "$OUT/iso-root" && mkdir -p "$OUT/iso-root"
RBAD=""
for f in LICENSE NOTICE THIRD_PARTY_NOTICES; do
    xorriso -osirrox on -indev "$ISO" -extract "/$f" "$OUT/iso-root/$f" >/dev/null 2>&1
    got=$(sha256sum < "$OUT/iso-root/$f" 2>/dev/null | cut -d' ' -f1)
    want=$(sha256sum < "$REPO/$f" | cut -d' ' -f1)
    echo "      /$f: ${got:-missing} (repository: $want)"
    [ -n "$got" ] && [ "$got" = "$want" ] || RBAD="$RBAD $f"
done
if [ -z "$RBAD" ]; then pass "[1.0] ISO: /LICENSE, /NOTICE and /THIRD_PARTY_NOTICES present and byte-identical to the repository's"
else fail "[1.0] ISO: missing or different from the repository's:$RBAD"; fi

section "[1.5] The ISO built again from the same files (make isorepro)"
# 1.5 stage 1 (plan C9): every staged file and folder gets the modification
# time SOURCE_DATE_EPOCH before xorriso runs, so a second build of the same
# files, at least 2 s later (make isorepro), must be byte-identical (before
# 1.5 two builds differed in 364 ISO 9660 recording times: the build time).
I1=$(sha256sum < "$ISO" | cut -d' ' -f1)
I2=$(sha256sum < "$OUT/isorepro/madire-os.iso" 2>/dev/null | cut -d' ' -f1)
echo "      first build:  $I1"
echo "      second build: ${I2:-missing}"
if [ -n "$I2" ] && [ "$I1" = "$I2" ]; then pass "[1.5] ISO byte-identical when built again from the same files ($I1)"
else fail "[1.5] ISO built again from the same files differs or is missing ($I1 vs ${I2:-missing})"; fi

section "[1.0] docs: every .md file valid UTF-8"
# 1.0 stage 10: two Windows-1252 bytes reached docs/commands.md in stage 8
# (5cd7daf); every Markdown file under docs/ must decode as UTF-8 (the
# images are not text and are left out).
UBAD="" UN=0
while IFS= read -r f; do
    UN=$((UN + 1))
    iconv -f UTF-8 -t UTF-8 "$f" >/dev/null 2>&1 || UBAD="$UBAD ${f#"$REPO"/}"
done < <(find "$REPO/docs" -type f -name '*.md' | LC_ALL=C sort)
echo "      $UN files"
if [ "$UN" -gt 0 ] && [ -z "$UBAD" ]; then pass "[1.0] docs: every .md file under docs/ is valid UTF-8"
else fail "[1.0] docs: not valid UTF-8:${UBAD:- no .md file found}"; fi

section "[0.13] limine.conf: every program module names itself"
# Limine passes only module_string to the kernel, so every program module of
# the default entry needs "module_string: <its file name without .elf>"
# (1.6a R2: and the interface font "module_string: madire-ui.font").
MSBAD=$(awk '/^\// { n++ } n == 1 && /^ *module_path: / { if (p != "") print "no string for " p; p = $2; sub(/.*\//, "", p); sub(/\.elf$/, "", p); next }
             n == 1 && /^ *module_string: / { if (p == "" || $2 != p || NF != 2) print "string \"" $2 "\" for \"" p "\""; p = ""; c++ }
             END { if (p != "") print "no string for " p; if (c == 0) print "no modules" }' "$OUT/limine.conf")
if [ -z "$MSBAD" ]; then pass "[0.13] limine.conf: every module's module_string is its file name ($(grep -c '^ *module_string: ' "$OUT/limine.conf") modules)"
else fail "[0.13] limine.conf: ${MSBAD//$'\n'/; }"; fi

# ---- 1.1: the boot menu hidden behind a key, on Madire's wallpaper ----

section "[1.1] limine.conf: the global options (docs/plans/1.1.md, section E)"
# S1: the lines before the first entry, without comments and blank lines,
# must be exactly this list, and no default_entry line may exist (the first
# entry is the default one).
GWANT="timeout: 2
quiet: yes
mouse: no
interface_resolution: 1024x768
interface_branding:
interface_help_hidden: yes
editor_enabled: no
terse: yes
wallpaper: boot():/boot/limine/wallpaper.png
wallpaper_style: centered
backdrop: 0B1220
term_foreground: E6EDF3
term_background: FF000000
term_margin: 240
term_margin_gradient: 0"
GGOT=$(awk '/^\// { exit } /^#/ || /^[ \t]*$/ { next } { print }' "$OUT/limine.conf")
GDEF=$(grep -c '^[ \t]*default_entry:' "$OUT/limine.conf")
echo "      $(printf '%s\n' "$GGOT" | grep -c .) global lines, $GDEF default_entry line(s)"
if [ "$GGOT" = "$GWANT" ] && [ "$GDEF" -eq 0 ]; then
    pass "[1.1] boot menu: hidden behind a key (quiet, 2 s, no default_entry, mouse and editor off, terse, no branding or help, 1024x768, term_margin 240)"
else
    diff <(printf '%s\n' "$GWANT") <(printf '%s\n' "$GGOT") | sed 's/^/      /'
    fail "[1.1] boot menu: the global options differ from the plan's list, or $GDEF default_entry line(s)"
fi

section "[1.1] The ISO: the boot menu's wallpaper"
# S2a: the ISO's file (extracted with /boot/limine above) must be the bytes
# that scripts/make-wallpaper.py makes again here with the harness's version
# (read once from kernel/kernel.h): the proof that the version shown is the
# current one. Both are made by the same Python and zlib (one job).
WPGEN=$(dirname "$0")/../scripts/make-wallpaper.py
WPISO=$OUT/iso-extract/wallpaper.png
WPNEW=$OUT/wallpaper-regenerated.png
rm -f "$WPNEW"
python3 "$WPGEN" "$WPNEW" --version "$VERSION" 2>&1 | sed 's/^/      /'
echo "      ISO: $(sha256sum < "$WPISO" 2>/dev/null | cut -d' ' -f1) (regenerated: $(sha256sum < "$WPNEW" 2>/dev/null | cut -d' ' -f1))"
if [ -s "$WPISO" ] && [ -s "$WPNEW" ] && cmp -s "$WPISO" "$WPNEW"; then
    pass "[1.1] ISO: /boot/limine/wallpaper.png is byte-identical to make-wallpaper.py run again with v$VERSION"
else
    fail "[1.1] ISO: /boot/limine/wallpaper.png missing or different from make-wallpaper.py run again with v$VERSION"
fi
# S2b: the size gate and the readable version field (tEXt "Madire-Version");
# not the proof (S2a is). Prints "PNG <width>x<height> <bytes> <version>".
WPINFO=$(python3 - "$WPISO" <<'EOF' 2>&1
import struct, sys
d = open(sys.argv[1], "rb").read()
if d[:8] != b"\x89PNG\r\n\x1a\n":
    sys.exit("not a PNG")
i, kinds, w, h, ver = 8, [], 0, 0, "none"
while i + 8 <= len(d):
    n, kind = struct.unpack(">I", d[i:i + 4])[0], d[i + 4:i + 8]
    body = d[i + 8:i + 8 + n]
    kinds.append(kind)
    if kind == b"IHDR":
        w, h = struct.unpack(">II", body[:8])
    elif kind == b"tEXt" and body.startswith(b"Madire-Version\x00"):
        ver = body[15:].decode("ascii", "replace")
    i += 12 + n
if not kinds or kinds[0] != b"IHDR" or kinds[-1] != b"IEND" or i != len(d):
    sys.exit("malformed chunks")
print(f"PNG {w}x{h} {len(d)} {ver}")
EOF
)
echo "      $WPINFO"
read -r WPKIND WPDIM WPBYTES WPVER <<< "$WPINFO"
if [ "$WPKIND" = PNG ] && [ "$WPDIM" = 1024x768 ] && [ "$WPBYTES" -le 262144 ] 2>/dev/null && [ "$WPVER" = "$VERSION" ]; then
    pass "[1.1] ISO: wallpaper.png is a 1024x768 PNG of at most 256 KiB, its Madire-Version text is $VERSION"
else
    fail "[1.1] ISO: wallpaper.png: $WPINFO (expected a 1024x768 PNG of at most 262144 bytes, Madire-Version $VERSION)"
fi

section "[1.1] make-wallpaper.py: the M of kernel/logo.c"
# S3: the stroke table of kernel/logo.c (x1, y1, x2, y2 per stroke, in its
# order) must equal the one the wallpaper draws (--print-strokes).
SLOGO=$(awk '/strokes\[\] = \{/ { on = 1; next } on && /^\};/ { exit }
             on { sub(/\/\*.*/, ""); gsub(/[{},]/, " "); $1 = $1; if (NF == 4) print }' "$(dirname "$0")/../kernel/logo.c")
SWP=$(python3 "$WPGEN" --print-strokes 2>&1)
echo "      kernel/logo.c: ${SLOGO//$'\n'/; }"
echo "      make-wallpaper.py: ${SWP//$'\n'/; }"
if [ "$(printf '%s\n' "$SLOGO" | grep -c .)" -eq 4 ] && [ "$SLOGO" = "$SWP" ]; then
    pass "[1.1] make-wallpaper.py: the M's four strokes equal kernel/logo.c's"
else
    fail "[1.1] make-wallpaper.py: the M's strokes differ from kernel/logo.c's"
fi

# ---- 1.2: the video request, and text mode until the switch stage ----

section "[1.2] The Multiboot header's video request (stage 5)"
# The mode fields after the a.out kludge's (header offsets 32-44): a linear
# framebuffer (mode_type 0) of 1024x768x32 (docs/plans/1.2.md, decision 2).
MBMODE=$(python3 - "$KERNEL" <<'EOF' 2>&1
import struct, sys
d = open(sys.argv[1], "rb").read()
for off in range(0, min(len(d), 8192) - 48 + 1, 4):
    magic, flags, checksum = struct.unpack_from("<III", d, off)
    if magic == 0x1BADB002 and (magic + flags + checksum) & 0xFFFFFFFF == 0:
        print("MODE flags 0x%08x mode_type %d width %d height %d depth %d" % ((flags,) + struct.unpack_from("<IIII", d, off + 32)))
        break
else:
    print("MODE no header")
EOF
)
echo "      $MBMODE"
if [ "$MBMODE" = "MODE flags 0x00010007 mode_type 0 width 1024 height 768 depth 32" ]; then
    pass "[1.2] the Multiboot header asks for a 1024x768x32 linear framebuffer (flag bit 2; mode_type 0, width 1024, height 768, depth 32)"
else
    fail "[1.2] the Multiboot header's video request: $MBMODE"
fi

section "[1.2] limine.conf: the default entry in graphics, every other entry in text mode (stage 10b, decision 3)"
# Since the switch (stage 10b): the first entry (the default one, "/Boot
# Madire OS") holds no textmode line; every other entry (a line starting
# "/" with a "protocol:" line: the Diagnostics) holds exactly one
# "    textmode: yes" and no other textmode line; no textmode line outside
# an entry. (Stage 5's check: every entry exactly one "textmode: yes".)
TM=$(awk 'function done() { if (blk == "") return
                            if (proto && ent == 0) { ent++; def = blk; if (tm || other) bad = bad blk " (the default entry: " tm " textmode: yes, " other " other); " }
                            else if (proto) { ent++; if (tm != 1 || other) bad = bad blk " (" tm " textmode: yes, " other " other); " }
                            else if (tm || other) bad = bad blk " (a textmode line, no protocol); " }
          /^\// { done(); blk = $0; proto = 0; tm = 0; other = 0; next }
          /^[ \t]*textmode:/ { if (blk == "") bad = bad "a textmode line before the first entry; "
                               else if ($0 == "    textmode: yes") tm++; else other++; next }
          /^[ \t]*protocol:/ { proto = 1 }
          END { done(); printf "%d|%s|%s\n", ent, def, bad }' "$OUT/limine.conf")
TMN=${TM%%|*}
TMDEF=${TM#*|}
TMDEF=${TMDEF%%|*}
TMBAD=${TM##*|}
echo "      $TMN entries; the default entry: ${TMDEF:-none}"
if [ -z "$TMBAD" ] && [ "$TMDEF" = "/Boot Madire OS" ] && [ "$TMN" -gt 1 ]; then
    pass "[1.2] limine.conf: the default entry boots in graphics (no textmode line) and every other entry in text mode (one 'textmode: yes' in each of the other $((TMN - 1)) entries)"
else
    fail "[1.2] limine.conf: text mode: ${TMBAD:-the default entry '${TMDEF:-none}', $TMN entries}"
fi

# ---- 1.2 stage 6: the console font (decision 8) ----

section "[1.2] third_party/terminus: the pinned font files (stage 6)"
# The hashes are written here (as the Limine package's are above), not read
# from the repository's SHA256SUMS: the BDF files are the release package's
# (terminus-font-4.49.1.tar.gz, SHA-256 d961c1b7...ef79), OFL.txt its
# OFL.TXT with LF line endings.
TPIN="ter-u16n.bdf 5197662b22bf9f3e68d4af9f969a7fefa3edae40dd82ae969a147381130fb4ae
ter-u16b.bdf 92861fecd6f94c5ecc764fc43df5a69eb000ae13a75f652c6525db0495274f0a
ter-u20n.bdf b3868699145f51f1c059b955110c35db990d10a07536995cbcf7a4a901f82178
ter-u20b.bdf 3051598391e5f7f59f09dc5aa26a97700fcbbe57ac315495878c52fc74aba500
ter-u24n.bdf ff640e9e097983355e8f70ed8fb645bd850184a0d590de17f6fc9ceec1bf8eaf
ter-u24b.bdf 759e0dbbd137d0132cee5d83b681cea1c8a656f161e04f83e121525ea4eb1824
ter-u32n.bdf 5ad01972d58adfee75077e2c65ba5947e260043031664cb8ad8f98b5473b23a4
ter-u32b.bdf f6295e92ebbf95afbb6274f4621608d255c1287ec90d3fefbc50f077bf09dab4
OFL.txt 29e51260692fca30c51c3c81c5aa12205cfaa1be7180bf5e7c8192e745e78308"
TBAD=""
while read -r f want; do
    got=$(sha256sum < "$REPO/third_party/terminus/$f" 2>/dev/null | cut -d' ' -f1)
    echo "      third_party/terminus/$f: ${got:-missing}"
    [ "$got" = "$want" ] || TBAD="$TBAD $f"
done <<< "$TPIN"
if [ -z "$TBAD" ]; then pass "[1.2] third_party/terminus: the 8 BDF files and OFL.txt have their pinned SHA-256 (Terminus 4.49.1)"
else fail "[1.2] third_party/terminus: not the pinned file:$TBAD"; fi

section "[1.2] scripts/make-font.py: the font C files regenerate byte-identically (stage 6)"
# The build converted all 8 files (build/font/); converted again here into
# a fresh folder, each must be byte-identical.
rm -rf "$OUT/font-regen" && mkdir -p "$OUT/font-regen"
FBAD="" FN=0
for s in 8x16:16 10x20:20 12x24:24 16x32:32; do
    for w in n b; do
        name=font_${s%%:*}; [ "$w" = b ] && name=${name}_bold
        PYTHONDONTWRITEBYTECODE=1 python3 "$REPO/scripts/make-font.py" "$REPO/third_party/terminus/ter-u${s##*:}$w.bdf" \
            "$OUT/font-regen/$name.c" "$name" --sums "$REPO/third_party/terminus/SHA256SUMS" | sed 's/^/      /'
        FN=$((FN + 1))
        echo "      $name.c: build $(sha256sum < "$OUT/font/$name.c" 2>/dev/null | cut -c1-16), again $(sha256sum < "$OUT/font-regen/$name.c" 2>/dev/null | cut -c1-16)"
        [ -s "$OUT/font-regen/$name.c" ] && cmp -s "$OUT/font/$name.c" "$OUT/font-regen/$name.c" || FBAD="$FBAD $name.c"
    done
done
if [ "$FN" -eq 8 ] && [ -z "$FBAD" ]; then pass "[1.2] scripts/make-font.py regenerates the 8 font C files byte-identically from the pinned BDF files"
else fail "[1.2] font C files not regenerated byte-identically:${FBAD:- none made}"; fi

section "[1.2] The ISO: the font's notices; the font never named in the interface (stage 6)"
rm -rf "$OUT/iso-assets" && mkdir -p "$OUT/iso-assets"
ABAD=""
for f in THIRD_PARTY_ASSETS.md third_party/terminus/OFL.txt; do
    xorriso -osirrox on -indev "$ISO" -extract "/$f" "$OUT/iso-assets/${f##*/}" >/dev/null 2>&1
    got=$(sha256sum < "$OUT/iso-assets/${f##*/}" 2>/dev/null | cut -d' ' -f1)
    want=$(sha256sum < "$REPO/$f" | cut -d' ' -f1)
    echo "      /$f: ${got:-missing} (repository: $want)"
    [ -n "$got" ] && [ "$got" = "$want" ] || ABAD="$ABAD $f"
done
if [ -z "$ABAD" ]; then pass "[1.2] ISO: /THIRD_PARTY_ASSETS.md and /third_party/terminus/OFL.txt present and byte-identical to the repository's"
else fail "[1.2] ISO: missing or different from the repository's:$ABAD"; fi
# OFL: the converted font is a Modified Version and must not use the
# Reserved Font Name, so nothing the kernel can show names the font.
TNAME="madire.kernel $(grep -c 'Terminus' "$OUT/madire.kernel"), limine.conf $(grep -c 'Terminus' "$OUT/limine.conf")"
echo "      lines naming the font: $TNAME"
if [ -s "$OUT/madire.kernel" ] && ! grep -q 'Terminus' "$OUT/madire.kernel" "$OUT/limine.conf"; then
    pass "[1.2] the font is never named in the interface: no 'Terminus' in madire.kernel or limine.conf"
else
    fail "[1.2] 'Terminus' found: $TNAME"
fi

# ---- 1.2 stage 8: the wallpaper's integer maths and the splash ----

section "[1.2] make-wallpaper.py in integer maths: v1.1's boot-menu wallpaper, pixel for pixel (stage 8)"
# The script has no floating point since stage 8. Run with --version 1.1,
# its pixels must be those of the wallpaper.png v1.1's ISO shipped (made by
# the 1.1 floating-point script; run 39836152722, kernel a21b0cd6): the
# SHA-256 of their RGB bytes, row by row, is written out below. The PNG's
# own bytes depend on zlib, so the pixels are compared (S2a compares the
# shipped file's bytes in one job, as before).
WP11=$OUT/wallpaper-v1.1.png
rm -f "$WP11"
python3 "$WPGEN" "$WP11" --version 1.1 2>&1 | sed 's/^/      /'
WP11RGB=$(python3 - "$WP11" <<'EOF' 2>&1
import hashlib, struct, sys, zlib
d = open(sys.argv[1], "rb").read()
i, idat, w, h = 8, b"", 0, 0
while i + 8 <= len(d):
    n, kind = struct.unpack(">I", d[i:i + 4])[0], d[i + 4:i + 8]
    if kind == b"IHDR":
        w, h = struct.unpack(">II", d[i + 8:i + 16])
    if kind == b"IDAT":
        idat += d[i + 8:i + 8 + n]
    i += 12 + n
raw = zlib.decompress(idat)
rows = [raw[y * (w * 3 + 1):(y + 1) * (w * 3 + 1)] for y in range(h)]
if any(r[0] != 0 for r in rows):
    sys.exit("a row filter other than 0")
print(f"{w}x{h} {hashlib.sha256(b''.join(r[1:] for r in rows)).hexdigest()}")
EOF
)
echo "      RGB pixels: $WP11RGB (v1.1's: 1024x768 4d228736e103df153c041b196c401e3c7b06464968dee12b3d7ea98ed1945318)"
if [ "$WP11RGB" = "1024x768 4d228736e103df153c041b196c401e3c7b06464968dee12b3d7ea98ed1945318" ]; then
    pass "[1.2] make-wallpaper.py in integer maths renders v1.1's boot-menu wallpaper pixel for pixel (--version 1.1: the RGB bytes of the v1.1 ISO's wallpaper.png, SHA-256 4d228736...)"
else
    fail "[1.2] make-wallpaper.py --version 1.1: the pixels are not v1.1's ($WP11RGB)"
fi

section "[1.2] The splash's generated data (stage 8)"
# build/gen/splash_data.h: made by the build, made again here; and its copy
# of the M against kernel/logo.c's stroke table (SLOGO, read for S3 above).
SDGEN=$OUT/splash_data-regenerated.h
rm -f "$SDGEN"
PYTHONDONTWRITEBYTECODE=1 python3 "$WPGEN" --emit-c "$SDGEN"
echo "      splash_data.h: build $(sha256sum < "$OUT/gen/splash_data.h" 2>/dev/null | cut -c1-16), again $(sha256sum < "$SDGEN" 2>/dev/null | cut -c1-16)"
if [ -s "$SDGEN" ] && cmp -s "$OUT/gen/splash_data.h" "$SDGEN"; then
    pass "[1.2] make-wallpaper.py --emit-c regenerates build/gen/splash_data.h byte-identically"
else
    fail "[1.2] build/gen/splash_data.h missing or not regenerated byte-identically"
fi
SDLOGO=$(awk '/splash_logo_strokes\[4\]\[4\] = \{/ { on = 1; next } on && /^\};/ { exit }
              on { gsub(/[{},]/, " "); $1 = $1; if (NF == 4) print }' "$OUT/gen/splash_data.h" 2>/dev/null)
echo "      splash_data.h: ${SDLOGO//$'\n'/; }"
if [ "$(printf '%s\n' "$SDLOGO" | grep -c .)" -eq 4 ] && [ "$SDLOGO" = "$SLOGO" ]; then
    pass "[1.2] the splash's copy of the M (build/gen/splash_data.h) equals kernel/logo.c's four strokes"
else
    fail "[1.2] the splash's copy of the M differs from kernel/logo.c's strokes"
fi

# ---- 1.3 stage 2: the desktop toolkit (pure, not linked into the kernel) ----

section "[1.3] kernel/display/tokens.h against the Design Guide (stage 2)"
# tests/desktop_ref.py --tokens: every adopted token of the guide's three
# colour tables (section 2: v0.1, v0.2 and 1.3 stage 5) is a UI_* define of tokens.h with
# the same value and tokens.h has no other; the colour constants that
# predate it (wallpaper_core.h's WP_*, pointer_core.h's POINTER_*) each
# equal their token (the list is desktop_ref.py's TOKEN_TWINS).
# 1.6a R3 (CHANGED, C-1): a fourth table, the Dark palette v2 (v0.3), lists
# 9 tokens again with new values (in force in tokens.h) and 14 new ones;
# the 13 constants stay at the 1.2 tables' values (frozen), and the count
# of twin lines is fixed (13), not only of the equal ones.
DREF=$(dirname "$0")/desktop_ref.py
TOK=$(python3 "$DREF" --tokens 2>&1)
printf '%s\n' "$TOK" | sed 's/^/      /'
if [ "$(printf '%s\n' "$TOK" | tail -n 1)" = "TOKENS result: PASS" ] &&
   printf '%s\n' "$TOK" | grep -q '^TOKENS guide: 41 tokens in 4 tables .*; tokens.h: 41 defines$' &&
   printf '%s\n' "$TOK" | grep -q '^TOKENS v0.3: table 4, 23 tokens (9 replace a 1.2 value, 14 new)$' &&
   [ "$(printf '%s\n' "$TOK" | grep -c '^TOKENS twin ')" -eq 13 ] &&
   [ "$(printf '%s\n' "$TOK" | grep -c '^TOKENS twin .* (1.2) equal$')" -eq 13 ]; then
    pass "[1.3] kernel/display/tokens.h equals the Design Guide's four colour tables (41 tokens: the v0.3 table's values in force), and the 13 colour constants of wallpaper_core.h and pointer_core.h equal the 1.2 tables' values (frozen)"
else
    fail "[1.3] kernel/display/tokens.h or a 1.2 colour constant differs from the Design Guide's colour tables"
fi

section "[1.3] The toolkit compiled with the kernel's flags, not linked (stage 2)"
# make toolkit built the toolkit (kernel/display/ui_*.c, icons.c,
# coverage_core.c) with the kernel's own CFLAGS, and the bold fonts it uses,
# none of them in madire.elf (1.3 stage 3: except coverage_core.c, now linked
# and built by the kernel's build; still checked here with the toolkit).
# Linked together (ld -r), every symbol they leave undefined must be one
# madire.elf defines, so linking them into the kernel (stage 3) needs
# nothing else; they must call no libgcc or libc
# helper and use no SSE/x87 register (the workflow's patterns).
TKOBJS=""
TKROOT=$(dirname "$0")/..
for f in "$TKROOT"/kernel/display/ui_*.c "$TKROOT"/kernel/display/icons.c "$TKROOT"/kernel/display/coverage_core.c; do
    f=${f#"$TKROOT"/}
    TKOBJS="$TKOBJS $OUT/${f%.c}.o"
done
for s in 8x16 10x20 12x24 16x32; do TKOBJS="$TKOBJS $OUT/font/font_${s}_bold.o"; done
TKLINK=$OUT/toolkit-linked.o
rm -f "$TKLINK"
# shellcheck disable=SC2086
ld -m elf_x86_64 -r -o "$TKLINK" $TKOBJS 2>&1 | sed 's/^/      /'
TKUNDEF=$(nm -u "$TKLINK" 2>/dev/null | awk '{ print $2 }' | LC_ALL=C sort -u)
ELFDEF=$(nm --defined-only "$OUT/madire.elf" 2>/dev/null | awk '{ print $3 }' | LC_ALL=C sort -u)
TKMISSING=$(LC_ALL=C comm -23 <(printf '%s\n' "$TKUNDEF" | grep .) <(printf '%s\n' "$ELFDEF"))
echo "      $(echo $TKOBJS | wc -w) objects; undefined after ld -r: $(printf '%s\n' "$TKUNDEF" | grep -c .) ($(echo $TKUNDEF)); not in madire.elf: $(printf '%s\n' "$TKMISSING" | grep -c .)"
if [ -s "$TKLINK" ] && [ -z "$TKMISSING" ]; then
    pass "[1.3] the toolkit's objects (kernel flags, linked together with the bold fonts) leave only symbols that madire.elf defines undefined"
else
    fail "[1.3] the toolkit's objects need symbols madire.elf does not define: $(echo $TKMISSING)"
fi
# shellcheck disable=SC2086
TKHELP=$(for o in $TKOBJS; do nm -u "$o"; done 2>&1 | grep -cE '__(udiv|div|mod|umod|mul|popcount|stack_chk)|^ *U (memset|memcpy|memmove|memcmp|strlen)$')
echo "      libgcc/libc helpers: $TKHELP"
if [ -s "$TKLINK" ] && [ "$TKHELP" -eq 0 ]; then
    pass "[1.3] the toolkit's objects call no libgcc or libc helper"
else
    fail "[1.3] the toolkit's objects call $TKHELP libgcc/libc helper(s)"
fi
TKSSE=$(objdump -d "$TKLINK" 2>/dev/null | grep -cE '%(x|y|z)mm[0-9]|%st(\(|$)|%mm[0-9]')
echo "      SSE/x87 register uses: $TKSSE"
if [ -s "$TKLINK" ] && [ "$TKSSE" -eq 0 ]; then
    pass "[1.3] the toolkit's objects use no SSE/x87 register"
else
    fail "[1.3] the toolkit's objects use SSE/x87 registers ($TKSSE)"
fi

section "[1.3] The toolkit against tests/desktop_ref.py (tests/desktopdump.c, stage 2)"
# The pure toolkit built as a host tool (build/desktopdump, with the
# console fonts) draws each scene as the kernel will; desktop_ref.py, the
# reference, draws it from the rules, the Design Guide's tables and the
# BDF files. Three scenes (primitives with clipping and the damage list;
# every icon at every scale; labels and buttons in each state the guide
# defines) in five modes: the scales 100 %, 150 % and 200 % (the icons
# and buttons also at 125 %) and both pixel formats.
desktop_static() {   # desktop_static <W> <H> <bytes per pixel> <scene>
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
        pass "[1.3] the toolkit's $4 scene at $1x$2x$(($3 * 8)) equals tests/desktop_ref.py's rendering pixel for pixel"
    else
        fail "[1.3] the toolkit's $4 scene at $1x$2x$(($3 * 8)): $n"
    fi
}
for mode in "800 600 4" "1024 768 4" "1280 800 3" "1920 1080 4" "2560 1440 4"; do
    for scene in prims icons widgets; do
        # shellcheck disable=SC2086
        desktop_static $mode $scene
    done
done

# ---- 1.3 stage 4a: windows ----

section "[1.3] Windows against tests/desktop_ref.py, and the contrast check (stage 4a)"
# kernel/display/ui_window.c and ui_about.c built into the host tool
# (build/desktopdump) draw two About windows placed by the window manager
# (the second where the first's place was taken), the first inactive, the
# second active with its close button normal, on hover or pressed, each
# painted on its own surface and composed through its rounded shape (the
# compositor's way); windows_exposed is the first scene painted in tiles
# without surfaces (docs/plans/1.3.md, C4, A1) and must equal the same
# reference. desktop_ref.py draws them from ui_window.h's and ui_about.h's
# rules (the boot loader's value longer than its column: cut with "...").
# Five modes, both pixel formats, every scale but 125 %. Every run records
# the colour pairs it draws (desktopdump is built with -DUI_TRACE); with
# the taskbar's in the five modes, desktop_ref.py --contrast checks each
# against the Design Guide's section 12 table: a row for it whose result
# is pass, its ratio recomputed from tokens.h equal to the table's and at
# or above its rule's minimum; a pair that is no row fails.
PAIRS=$OUT/desktop-pairs.txt
rm -f "$PAIRS"
desktop4_static() {   # desktop4_static <W> <H> <bytes per pixel> <scene> [reference scene]
    local a=$OUT/desktop-c-$1x$2-$4.ppm b=$OUT/desktop-py-$1x$2-$4.ppm t0 n
    rm -f "$a" "$b"
    DESKTOP_PAIRS=$PAIRS "$OUT/desktopdump" "$1" "$2" "$3" "$4" "$a" 2>&1 | sed 's/^/      /'
    t0=$(date +%s)
    python3 "$DREF" "$1" "$2" "${5:-$4}" "$b" 2>&1 | sed 's/^/      /'
    n=$(python3 - "$a" "$b" <<'EOF' 2>&1
import sys
a, b = open(sys.argv[1], "rb").read(), open(sys.argv[2], "rb").read()
print("same" if a == b and len(a) > 100 else
      "%d bytes differ" % sum(x != y for x, y in zip(a, b)) if len(a) == len(b) else "sizes differ")
EOF
)
    echo "      $1x$2x$(($3 * 8)), scene $4: $n (the reference in $(( $(date +%s) - t0 )) s)"
    if [ "$n" = same ]; then
        pass "[1.3] the window scene $4 at $1x$2x$(($3 * 8)) (ui_window.c, ui_about.c) equals tests/desktop_ref.py's rendering pixel for pixel"
    else
        fail "[1.3] the window scene $4 at $1x$2x$(($3 * 8)): $n"
    fi
}
for mode in "800 600 4" "1024 768 4" "1280 800 3" "1920 1080 4" "2560 1440 4"; do
    for scene in windows windows_hover windows_pressed; do
        # shellcheck disable=SC2086
        desktop4_static $mode $scene
    done
    # shellcheck disable=SC2086
    desktop4_static $mode windows_exposed windows
    read -r mw mh mb <<< "$mode"
    DESKTOP_PAIRS=$PAIRS "$OUT/desktopdump" "$mw" "$mh" "$mb" taskbar "$OUT/desktop-pairs-taskbar.ppm" > /dev/null 2>&1 ||
        echo "PAIRS LOST taskbar-run-failed ${mw}x${mh}" >> "$PAIRS"
done
CONTRAST=$(python3 "$DREF" --contrast "$PAIRS" 2>&1)
printf '%s\n' "$CONTRAST" | sed 's/^/      /'
if [ "$(printf '%s\n' "$CONTRAST" | tail -n 1)" = "CONTRAST result: PASS" ] &&
   printf '%s\n' "$CONTRAST" | grep -qE '^CONTRAST tables: .*; [1-9][0-9]* distinct pairs from 5 scenes \(taskbar windows windows_exposed windows_hover windows_pressed\)$'; then
    pass "[1.3] contrast: every colour pair the toolkit draws in the window scenes and the taskbar (five modes) is a row of the Design Guide's section 12 table with a passing ratio, recomputed from tokens.h"
else
    fail "[1.3] contrast: a colour pair drawn is not in the Design Guide's section 12 table, or its ratio does not pass (see the CONTRAST lines)"
fi

# ---- 1.3 stage 4b: the Console window ----

section "[1.3] The Console window against tests/desktop_ref.py, and its contrast check (stage 4b)"
# kernel/display/ui_console.c (with ui_window.c and fbcon_core.c) built into
# the host tool (build/desktopdump) draws the Console window with a fixed
# grid (every character, colours by row and column, a full block in both
# bottom corners, the cursor in the bottom-left one), active (console) and
# inactive (console_inactive), and under an About window opened over it
# (console_about), each painted on its own surface and composed through
# its rounded shape; console_exposed is console_about painted in tiles
# without surfaces (docs/plans/1.3.md, C4, A1) and must equal the same
# reference. desktop_ref.py draws them from ui_console.h's rules (the grid
# in tests/fbcon_ref.py's way, only inside the window's inner rounded
# shape). Five modes, both pixel formats, every scale but 125 %. The
# colour pairs these scenes draw are checked against the Design Guide's
# section 12 table as in stage 4a (their own pairs file); the grid keeps
# 1.2's VGA palette, outside the table (section 12), and records no pair.
PAIRS4B=$OUT/desktop-pairs-console.txt
rm -f "$PAIRS4B"
desktop4b_static() {   # desktop4b_static <W> <H> <bytes per pixel> <scene> [reference scene]
    local a=$OUT/desktop-c-$1x$2-$4.ppm b=$OUT/desktop-py-$1x$2-$4.ppm t0 n
    rm -f "$a" "$b"
    DESKTOP_PAIRS=$PAIRS4B "$OUT/desktopdump" "$1" "$2" "$3" "$4" "$a" 2>&1 | sed 's/^/      /'
    t0=$(date +%s)
    python3 "$DREF" "$1" "$2" "${5:-$4}" "$b" 2>&1 | sed 's/^/      /'
    n=$(python3 - "$a" "$b" <<'EOF' 2>&1
import sys
a, b = open(sys.argv[1], "rb").read(), open(sys.argv[2], "rb").read()
print("same" if a == b and len(a) > 100 else
      "%d bytes differ" % sum(x != y for x, y in zip(a, b)) if len(a) == len(b) else "sizes differ")
EOF
)
    echo "      $1x$2x$(($3 * 8)), scene $4: $n (the reference in $(( $(date +%s) - t0 )) s)"
    if [ "$n" = same ]; then
        pass "[1.3] the Console window scene $4 at $1x$2x$(($3 * 8)) (ui_console.c, ui_window.c) equals tests/desktop_ref.py's rendering pixel for pixel"
    else
        fail "[1.3] the Console window scene $4 at $1x$2x$(($3 * 8)): $n"
    fi
}
for mode in "800 600 4" "1024 768 4" "1280 800 3" "1920 1080 4" "2560 1440 4"; do
    for scene in console console_inactive console_about; do
        # shellcheck disable=SC2086
        desktop4b_static $mode $scene
    done
    # shellcheck disable=SC2086
    desktop4b_static $mode console_exposed console_about
done
CONTRAST4B=$(python3 "$DREF" --contrast "$PAIRS4B" 2>&1)
printf '%s\n' "$CONTRAST4B" | sed 's/^/      /'
if [ "$(printf '%s\n' "$CONTRAST4B" | tail -n 1)" = "CONTRAST result: PASS" ] &&
   printf '%s\n' "$CONTRAST4B" | grep -qE '^CONTRAST tables: .*; [1-9][0-9]* distinct pairs from 4 scenes \(console console_about console_exposed console_inactive\)$'; then
    pass "[1.3] contrast: every colour pair the Console window scenes draw (five modes) is a row of the Design Guide's section 12 table with a passing ratio, recomputed from tokens.h; the grid's VGA colours record none"
else
    fail "[1.3] contrast: a colour pair the Console window scenes draw is not in the Design Guide's section 12 table, or its ratio does not pass (see the CONTRAST lines)"
fi

# ---- 1.3 stage 5: the menus, the M button and the Restart dialog ----

section "[1.3] The menus, the M button and the Restart dialog against tests/desktop_ref.py, and their contrast check (stage 5)"
# kernel/display/ui_menu.c, ui_dialog.c and desktop_core.c's M button
# states built into the host tool (build/desktopdump) draw, each on bg.deep
# with the taskbar: the M button on hover and pressed; the M menu as the
# mouse opens it (no row selected), as the Super key opens it (About
# selected, the focus ring) and with Restart selected by the pointer (1.5
# stage 15e, CHANGED: the M panel with its apps alone: no tile selected,
# Files with the ring, About on hover); the
# desktop menu moved left and up to stay on the screen and above the
# taskbar, its second row selected; the Restart dialog with its close button
# on hover, the ring on Cancel with Restart on hover, the ring on Restart
# with Cancel on hover, Cancel pressed, Restart pressed (1.5 stage 6: the
# power dialog, Cancel, Restart and Shut down; the ring on Cancel with Shut
# down on hover, and a twelfth scene, Shut down pressed; the M menu's row
# Power...). menu_tiles and
# dialog_tiles are the key-opened M menu and the Tab-focused dialog painted
# in tiles (as the compositor paints them, clipped to each damaged
# rectangle) and must equal the same references. desktop_ref.py draws them
# from ui_menu.h's, ui_dialog.h's and desktop_core.h's rules. Five modes,
# both pixel formats, every scale but 125 %. The colour pairs the eleven
# whole scenes draw are checked against the Design Guide's section 12 table
# as in stage 4a (their own pairs file); a fill the table marks "fail alone"
# is recorded as carried: by its accent bar (which the same scene must have
# recorded, passing) or by the pointer.
PAIRS5=$OUT/desktop-pairs-menus.txt
rm -f "$PAIRS5"
desktop5_static() {   # desktop5_static <W> <H> <bytes per pixel> <scene> [reference scene]
    # 1.5 stage 6: the check's tag is D5_TAG's, [1.3] when it is not set.
    local a=$OUT/desktop-c-$1x$2-$4.ppm b=$OUT/desktop-py-$1x$2-$4.ppm t0 n tag=${D5_TAG:-1.3}
    rm -f "$a" "$b"
    DESKTOP_PAIRS=$PAIRS5 "$OUT/desktopdump" "$1" "$2" "$3" "$4" "$a" 2>&1 | sed 's/^/      /'
    t0=$(date +%s)
    python3 "$DREF" "$1" "$2" "${5:-$4}" "$b" 2>&1 | sed 's/^/      /'
    n=$(python3 - "$a" "$b" <<'EOF' 2>&1
import sys
a, b = open(sys.argv[1], "rb").read(), open(sys.argv[2], "rb").read()
print("same" if a == b and len(a) > 100 else
      "%d bytes differ" % sum(x != y for x, y in zip(a, b)) if len(a) == len(b) else "sizes differ")
EOF
)
    echo "      $1x$2x$(($3 * 8)), scene $4: $n (the reference in $(( $(date +%s) - t0 )) s)"
    if [ "$n" = same ]; then
        pass "[$tag] the menu scene $4 at $1x$2x$(($3 * 8)) (ui_menu.c, ui_dialog.c, desktop_core.c) equals tests/desktop_ref.py's rendering pixel for pixel"
    else
        fail "[$tag] the menu scene $4 at $1x$2x$(($3 * 8)): $n"
    fi
}
for mode in "800 600 4" "1024 768 4" "1280 800 3" "1920 1080 4" "2560 1440 4"; do
    for scene in mbutton_hover mbutton_pressed menu_mouse menu_key menu_hover menu_desktop dialog dialog_key \
                 dialog_tab dialog_pressed_cancel dialog_pressed_restart; do
        # shellcheck disable=SC2086
        desktop5_static $mode $scene
    done
    # 1.5 stage 6: the power dialog's Shut down pressed, a scene of its own ([1.5]).
    # shellcheck disable=SC2086
    D5_TAG=1.5 desktop5_static $mode dialog_pressed_shutdown
    # shellcheck disable=SC2086
    desktop5_static $mode menu_tiles menu_key
    # shellcheck disable=SC2086
    desktop5_static $mode dialog_tiles dialog_tab
done
CONTRAST5=$(python3 "$DREF" --contrast "$PAIRS5" 2>&1)
printf '%s\n' "$CONTRAST5" | sed 's/^/      /'
if [ "$(printf '%s\n' "$CONTRAST5" | tail -n 1)" = "CONTRAST result: PASS" ] &&
   printf '%s\n' "$CONTRAST5" | grep -qE '^CONTRAST tables: .*; [1-9][0-9]* distinct pairs from 12 scenes \(dialog dialog_key dialog_pressed_cancel dialog_pressed_restart dialog_pressed_shutdown dialog_tab mbutton_hover mbutton_pressed menu_desktop menu_hover menu_key menu_mouse\)$' &&
   [ "$(printf '%s\n' "$CONTRAST5" | grep -c '^CONTRAST carried pass ')" -eq 4 ]; then
    pass "[1.3] contrast: every colour pair the menus, the M button and the dialog draw (five modes) is a row of the Design Guide's section 12 table with a passing ratio, recomputed from tokens.h; each fill marked fail alone is carried by its passing accent bar in the same scene, or by the pointer"
else
    fail "[1.3] contrast: a colour pair the menus, the M button or the dialog draw is not in the Design Guide's section 12 table, does not pass, or a carried fill lacks its bar (see the CONTRAST lines)"
fi
# The contrast check's own self-test (the owner's mutation test, made
# permanent): two fixture pairs files (tests/contrast-fixtures/) that it
# must FAIL, each for the missing bar: a selected row's fill with no accent
# bar recorded, and one whose bar was recorded only in another scene.
for fx in row-no-bar:fixture_nobar bar-other-scene:fixture_row; do
    FXOUT=$(python3 "$DREF" --contrast "$(dirname "$0")/contrast-fixtures/${fx%%:*}.txt" 2>&1)
    printf '%s\n' "$FXOUT" | grep -E '^CONTRAST (carried|result)' | sed 's/^/      /'
    if [ "$(printf '%s\n' "$FXOUT" | tail -n 1)" = "CONTRAST result: FAIL (1)" ] &&
       printf '%s\n' "$FXOUT" | grep -qE "^CONTRAST carried FAIL carried-bar 112447 on 0C182A .*; no passing accent bar on it in: ${fx##*:}: "; then
        pass "[1.3] contrast self-test: the fixture ${fx%%:*} (a selected row's fill without its accent bar in the same scene) makes the contrast check FAIL, for the missing bar"
    else
        fail "[1.3] contrast self-test: the fixture ${fx%%:*} did not make the contrast check fail for the missing bar"
    fi
done

# ---- 1.2: the size report (decides no check) ----

section "Size report (1.2 stage 2; report only)"
# Stage 2 (docs/plans/1.2.md, decision 13): `size` of the kernel and of every
# program ELF, and the kernel margin below 4 MiB (computed as the workflow
# does) against the 524,288-byte trigger for a size-gate stage. Every line
# starts with SIZE or KERNEL_MARGIN_TRIGGER, so tests/combine-shards.sh can
# repeat them; none is a PASS or FAIL line. 1.2 stage 3: each file's line
# ends with its label: "shipped" (madire.elf, and every user/*.elf, which
# the kernel links as a built-in program) or "test-only" (test-user/*.elf,
# never in the kernel or the ISO).
(cd "$OUT" && size madire.elf user/*.elf test-user/*.elf 2>&1) |
    awk '$NF == "filename" { print $0 "\tlabel"; next }
         $NF == "madire.elf" || $NF ~ /^user\// { print $0 "\tshipped"; next }
         $NF ~ /^test-user\// { print $0 "\ttest-only"; next }
         { print }' | sed 's/^/SIZE /'
# 1.5 stage 16a: the kernel's sections apart (size -A; `size` above adds
# .rodata into text), on one line starting with SIZE (report only).
(cd "$OUT" && size -A madire.elf 2>&1) |
    awk '$1 ~ /^\.(text|rodata|data|bss)$/ { s[$1] = $2 }
         END { printf "SIZE sections madire.elf .text %s .rodata %s .data %s .bss %s\n",
                      s[".text"], s[".rodata"], s[".data"], s[".bss"] }'
KEND=$(nm -n "$OUT/madire.elf" 2>/dev/null | awk '$3 == "__kernel_end" { print $1; exit }')
if [ -n "$KEND" ]; then
    KMARGIN=$(( 0x400000 - (0x$KEND - 0xffffffff80000000) ))
    if [ "$KMARGIN" -ge 524288 ]; then KVERDICT="at or above the trigger: no gate stage"
    else KVERDICT="BELOW the trigger: STOP for a gate stage"; fi
    echo "KERNEL_MARGIN_TRIGGER KERNEL_MARGIN_BYTES $KMARGIN, trigger 524288 (decision 13): $KVERDICT"
else
    echo "KERNEL_MARGIN_TRIGGER KERNEL_MARGIN_BYTES unknown (no __kernel_end in madire.elf), trigger 524288 (decision 13)"
fi

# ---- 1.5 stage 15a: the 1.4 storage sections (stages 2-11) moved ----
# unchanged to part 7 (tests/qemu-part-7.sh). The PCI scan's line below
# stays here too, for the [1.5] Trash section's boots (stage 13).
PCI_READY="System ready. Press any key to open the console."

# ---- 1.4 stage 12: Disk mode's About and Restart scenes ----

section "[1.4] Disk mode's About window and Restart dialog against tests/desktop_ref.py, five modes (stage 12)"
# docs/plans/1.4.md, C10: the toolkit built into the host tool
# (build/desktopdump) draws stage 4a's two About windows and stage 5's
# Restart dialog with Disk mode's texts, read-write ("Disk (home is
# saved)", "Files in /home are saved first.") and read-only ("Disk (home
# read-only)", "Disk is read-only; /home is unchanged."): scenes
# windows_disk, windows_diskro, dialog_disk and dialog_diskro; each equals
# tests/desktop_ref.py's rendering pixel for pixel. Five modes, both pixel
# formats. Live mode's scenes (stages 4a and 5) are unchanged.
desktop12_static() {   # desktop12_static <W> <H> <bytes per pixel> <scene>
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
        pass "[1.4] the Disk-mode scene $4 at $1x$2x$(($3 * 8)) (ui_about.c, ui_dialog.c) equals tests/desktop_ref.py's rendering pixel for pixel"
    else
        fail "[1.4] the Disk-mode scene $4 at $1x$2x$(($3 * 8)): $n"
    fi
}
for mode in "800 600 4" "1024 768 4" "1280 800 3" "1920 1080 4" "2560 1440 4"; do
    for scene in windows_disk windows_diskro dialog_disk dialog_diskro; do
        # shellcheck disable=SC2086
        desktop12_static $mode $scene
    done
done

# ---- 1.5 stage 6: Shut down ----

section "[1.5] Shut down: poweroff -y in Live mode and in Disk mode (QEMU's guest-shutdown event), the fallback screen with -machine acpi=off (stage 6)"
# docs/plans/1.5.md, C3, C6b, D, G (S6), risks 47-49 and 64. Each boot types
# "poweroff -y" at the console (tests/qmp_keys.py on one QMP monitor);
# tests/qmp_power.py watches QEMU's events on another (power_boot,
# qemu-lib.sh): QEMU's PIIX4 power management sends SHUTDOWN with "reason":
# "guest-shutdown" when the guest writes SLP_TYP and SLP_EN (ACPI S5), then
# QEMU exits. (1-2) Live mode (-kernel, no disk): the console's line,
# "Power: shutting down (Live mode)", one ACPI: line (the tables, _S5's two
# values, PM1a_CNT, SCI_EN), no save and no fallback screen; the event
# within 5 s of the Power: line, QEMU's own exit. (3-5) Disk mode (a marked
# read-write test disk, no test= option: the home folders made, the
# automatic save on): a file written, then poweroff -y: the save before
# power-off ("done ...; the volume marked clean"), "Saving files... done.",
# the ACPI: line, the event within 10 s (the save's limit, D9); the image
# afterwards: e2fsck -fn reports nothing, the volume clean, the file there.
# (6-7) -machine acpi=off (QEMU builds no ACPI tables): "ACPI: no ACPI tables
# found (...)", the fallback screen's two lines on serial and in the cell
# grid (VGA text, read through QMP, rows 1 and 3), and QEMU still running
# 2 s later (halted with interrupts off; stopped within the stall watch's
# 6 s).
PW_T0=$(date +%s)
PW_W=$OUT/poweroff
rm -rf "${PW_W:?}" && mkdir -p "$PW_W/tree"
PW_OK=1
PW_ACPI='^ACPI: RSDP at 0x[0-9a-f]+ \(revision [0-9]+\), (RSDT|XSDT) at 0x[0-9a-f]+ \([0-9]+ entries\), FADT at 0x[0-9a-f]+ \([0-9]+ bytes\), DSDT at 0x[0-9a-f]+ \([0-9]+ bytes\); _S5 SLP_TYPa [0-7], SLP_TYPb [0-7]; PM1a_CNT 0x[0-9a-f]+, PM1b_CNT (0x[0-9a-f]+|none); SCI_EN (set|set after ACPI_ENABLE 0x[0-9a-f]+ to SMI_CMD 0x[0-9a-f]+)$'
PW_SAFE="It is now safe to turn off the computer."
pw_lines() { grep -E '^(console: power-off|Power: |ACPI: |ext2: save before power-off|Saving files)|safe to turn off|could not power off' "$1" | sed "s/^/      $2: /"; }

# (1-2) Live mode.
PW_LL=$OUT/serial-poweroff-live.log
power_boot "$PW_LL" 90 "x{wait:1}poweroff -y{ret}" "Power: shutting down (Live mode)" -m 128M -kernel "$KERNEL"
pw_lines "$PW_LL" live
if RE="$PW_ACPI" awk '
        $0 == "console: power-off confirmed (-y)" && !c { c = NR }
        $0 == "Power: shutting down (Live mode)" && c && !p { p = NR }
        $0 ~ ENVIRON["RE"] { a++; if (p && !an) an = NR }
        END { exit !(c && p && an && c < p && p < an && a == 1) }' "$PW_LL" &&
   ! grep -qE '^ext2: save before power-off|^Saving files|safe to turn off|could not power off' "$PW_LL"; then
    pass "[1.5] poweroff -y in Live mode: 'console: power-off confirmed (-y)', then 'Power: shutting down (Live mode)', then one ACPI: line (RSDP, RSDT or XSDT, FADT, DSDT, _S5's SLP_TYPa and SLP_TYPb, PM1a_CNT, SCI_EN); no save and no fallback screen"
else
    fail "[1.5] poweroff -y in Live mode: the console's, Power: and ACPI: lines not in order and once, or a save or the fallback screen (see ${PW_LL##*/})"
fi
if [ "$POWER_EVENT" = SHUTDOWN:guest-shutdown ] && [[ "$POWER_MS" =~ ^[0-9]+$ ]] && [ "$POWER_MS" -le 5000 ] &&
   [ "$POWER_RC" -eq 0 ] && [ "$(grep -c '^boot32: start$' "$PW_LL")" -eq 1 ] && ! grep -qE 'PANIC|FAILED|^Restart: ' "$PW_LL"; then
    pass "[1.5] poweroff -y in Live mode: QEMU sent SHUTDOWN (reason guest-shutdown) $POWER_MS ms after 'Power: shutting down (Live mode)' (limit 5 s) and exited by itself; booted once; no PANIC, FAILED or Restart: line"
else
    fail "[1.5] poweroff -y in Live mode: no guest-shutdown event within 5 s, or QEMU did not exit by itself (${POWER_OUT:-no POWER line}; status $POWER_RC)"
fi

# (3-5) Disk mode.
printf 'kept on the disk\n' > "$PW_W/tree/note.txt"
disk_mkfs "$PW_W/fs.img" 16384 1024 256 2048 "$PW_W/tree" > "$PW_W/mkfs.txt" 2>&1 &&
    disk_image mbr "$PW_W/fs.img" "$PW_W/disk.img" > /dev/null 2>&1 || PW_OK=0
PW_DL=$OUT/serial-poweroff-disk.log
if [ "$PW_OK" -eq 1 ]; then
    power_boot "$PW_DL" 120 "x{wait:1}echo power-file > /home/user/power.txt{ret}{wait:1}poweroff -y{ret}" \
        "Power: shutting down (Disk mode)" -m 128M -kernel "$KERNEL" \
        -drive file="$PW_W/disk.img",if=none,id=pw-disk,format=raw -device ich9-ahci,id=pw-ahci,addr=0x5 \
        -device ide-hd,drive=pw-disk,bus=pw-ahci.0
else : > "$PW_DL"; POWER_EVENT=none; POWER_MS=none; POWER_RC=1; fi
pw_lines "$PW_DL" disk
if [ "$PW_OK" -eq 1 ] && RE="$PW_ACPI" awk '
        $0 == "console: power-off confirmed (-y)" && !c { c = NR }
        $0 == "Power: shutting down (Disk mode)" && c && !p { p = NR }
        /^ext2: save before power-off: done in [0-9]+ ms \([0-9]+ saves, [0-9]+ writes; 0 open files with no name left forgotten first\); the volume marked clean$/ { s++; if (p && !sn) sn = NR }
        $0 == "Saving files... done." && sn && !d { d = NR }
        $0 ~ ENVIRON["RE"] { a++; if (d && !an) an = NR }
        END { exit !(c && p && sn && d && an && c < p && p < sn && sn < d && d < an && s == 1 && a == 1) }' "$PW_DL" &&
   ! grep -qE 'safe to turn off|could not power off|powering off anyway' "$PW_DL"; then
    pass "[1.5] poweroff -y in Disk mode: the console's line, 'Power: shutting down (Disk mode)', the save before power-off ('done in <n> ms ...; the volume marked clean'), 'Saving files... done.', then one ACPI: line; no fallback screen"
else
    fail "[1.5] poweroff -y in Disk mode: the lines not in order and once, the save not done, or the fallback screen (see ${PW_DL##*/})"
fi
if [ "$POWER_EVENT" = SHUTDOWN:guest-shutdown ] && [[ "$POWER_MS" =~ ^[0-9]+$ ]] && [ "$POWER_MS" -le 10000 ] &&
   [ "$POWER_RC" -eq 0 ] && [ "$(grep -c '^boot32: start$' "$PW_DL")" -eq 1 ] && ! grep -qE 'PANIC|FAILED|^Restart: ' "$PW_DL"; then
    pass "[1.5] poweroff -y in Disk mode: QEMU sent SHUTDOWN (reason guest-shutdown) $POWER_MS ms after 'Power: shutting down (Disk mode)' (the save included; limit 10 s) and exited by itself; booted once; no PANIC, FAILED or Restart: line"
else
    fail "[1.5] poweroff -y in Disk mode: no guest-shutdown event within 10 s, or QEMU did not exit by itself (${POWER_OUT:-no POWER line}; status $POWER_RC)"
fi
disk_image extract "$PW_W/disk.img" "$PW_W/part.img" > /dev/null 2>&1
PW_STATE=$(disk_debugfs "$PW_W/part.img" stats | sed -nE 's/^Filesystem state:[[:space:]]*(.*)$/\1/p')
PW_FSCK=$(disk_fsck "$PW_W/part.img"); PW_FRC=$?
PW_FX=$(grep -vE '^(e2fsck [0-9]+\.[0-9]+.*|Pass [1-5]: .*|madire-test: [0-9]+/[0-9]+ files \(.*\), [0-9]+/[0-9]+ blocks|)$' <<< "$PW_FSCK")
PW_FILE=$(disk_debugfs "$PW_W/part.img" "cat /user/power.txt" | sha256sum | cut -d' ' -f1)
echo "      disk after the power-off: state ${PW_STATE:-?}; e2fsck -fn exit $PW_FRC${PW_FX:+: $PW_FX}"
if [ "$PW_OK" -eq 1 ] && [ "$PW_STATE" = clean ] && [ "$PW_FRC" -eq 0 ] && [ -z "$PW_FX" ] &&
   [ "$PW_FILE" = "$(printf 'power-file\n' | sha256sum | cut -d' ' -f1)" ]; then
    pass "[1.5] poweroff -y in Disk mode: after the power-off the volume is marked clean, e2fsck -fn reports nothing, and /user/power.txt (written just before) is on the disk"
else
    fail "[1.5] poweroff -y in Disk mode: the volume not clean (${PW_STATE:-?}), e2fsck -fn exit $PW_FRC${PW_FX:+ ($PW_FX)}, or /user/power.txt not saved"
fi

# (6-7) -machine acpi=off: the fallback screen.
PW_AL=$OUT/serial-poweroff-acpioff.log
PW_SOCK=$OUT/qmp-poweroff.sock
rm -f "$PW_AL" "$PW_SOCK"
timeout 90 qemu-system-x86_64 -display none -no-reboot -serial file:"$PW_AL" \
    -qmp unix:"$PW_SOCK",server=on,wait=off -machine acpi=off -m 128M -kernel "$KERNEL" >/dev/null 2>&1 &
PW_QPID=$!
python3 "$QMPKEYS" "$PW_SOCK" "$PW_AL" "System ready." --text "x{wait:1}poweroff -y{ret}" --gap 0.05 2>&1 |
    sed 's/^/      /'
PW_WHY='(no ACPI tables found|an ACPI table failed its checks|no _S5 sleep state|ACPI mode could not be enabled|the computer did not power off)'
python3 "$QMPSCREEN" "$PW_SOCK" "$OUT/screen-poweroff-acpioff.bin" --log "$PW_AL" \
    --wait '^Madire OS could not power off by itself' 1 --row 1 "^It is now safe to turn off the computer\.$" \
    --row 3 "^Madire OS could not power off by itself \\($PW_WHY\\)\\.$" > "$OUT/screen-poweroff-acpioff.txt" 2>&1
PW_SCREEN_RC=$?
sleep 2
if kill -0 "$PW_QPID" 2>/dev/null; then PW_ALIVE=yes; else PW_ALIVE=no; fi
kill "$PW_QPID" 2>/dev/null
wait "$PW_QPID" 2>/dev/null
[ -f "$PW_AL" ] || : > "$PW_AL"
pw_lines "$PW_AL" acpi=off
grep -E '^(row 0[0-4]|CHECK)' "$OUT/screen-poweroff-acpioff.txt" | sed 's/^/      acpi=off screen: /'
echo "      acpi=off: QEMU still running 2 s after the fallback screen: $PW_ALIVE"
PW_REASON=$(sed -nE "s/^Madire OS could not power off by itself \\($PW_WHY\\)\\.$/\\1/p" "$PW_AL" | head -n 1)
PW_ROW3=$(sed -nE 's/^row 03\|(.*)\|$/\1/p' "$OUT/screen-poweroff-acpioff.txt")
echo "      acpi=off: the reason '${PW_REASON:-none}' (expected with QEMU's -machine acpi=off: no ACPI tables found)"
if SAFE="$PW_SAFE" WHY="$PW_REASON" awk '
        $0 == "Power: shutting down (Live mode)" && !p { p = NR }
        /^ACPI: / { a++; if (p && !an) an = NR }
        $0 == ENVIRON["SAFE"] && an && !s { s = NR }
        $0 == "Madire OS could not power off by itself (" ENVIRON["WHY"] ")." && s && !r { r = NR }
        END { exit !(p && an && s && r && a == 1) }' "$PW_AL" && [ -n "$PW_REASON" ] && ! grep -qE 'PANIC|FAILED' "$PW_AL"; then
    pass "[1.5] -machine acpi=off: 'Power: shutting down (Live mode)', one ACPI: line, then the fallback screen's two lines on serial: '$PW_SAFE' and 'Madire OS could not power off by itself ($PW_REASON).' (one of C6b's reasons); no PANIC or FAILED line"
else
    fail "[1.5] -machine acpi=off: the ACPI: line or the fallback screen's lines missing or out of order on serial (see ${PW_AL##*/})"
fi
if [ "$PW_SCREEN_RC" -eq 0 ] && [ "$PW_ROW3" = "Madire OS could not power off by itself ($PW_REASON)." ] && [ "$PW_ALIVE" = yes ]; then
    pass "[1.5] -machine acpi=off: the fallback screen's two lines in the cell grid (rows 1 and 3, read through QMP; the reason as on serial), and QEMU still running 2 s later (halted, not powered off)"
else
    fail "[1.5] -machine acpi=off: the fallback screen not in the cell grid (screen-poweroff-acpioff.txt) or QEMU not running (still running: $PW_ALIVE)"
fi
echo "      [1.5] Shut down: $(( $(date +%s) - PW_T0 )) s (report only)"

section "[1.5] The mouse wheel: test=mouse under QEMU -kernel, the IntelliMouse ID 3 and 4-byte packets (stage 7)"
# docs/plans/1.5.md, C8, risks 50 and 51. After 1.2's start sequence the
# driver turns reporting off, sets the sample rate to 200, 100 and 80, reads
# the device ID (0xF2), sets the rate back to 100 and turns reporting on;
# QEMU's PS/2 mouse answers ID 3 and sends 4-byte packets from then on, the
# fourth byte the wheel (QEMU counts wheel-up as -1). Three packets through
# tests/qmp_wheel.py (QMP input-send-event; wheel_boot, qemu-lib.sh): a
# wheel-up notch, a move (+5, -3), two wheel-down notches in one packet;
# each of the kernel's packet lines as predicted ("wheel -1", "wheel +2");
# test=mouse's counts: 3 packets from 12 bytes. QEMU -kernel: no
# framebuffer, no pointer.
MW_T0=$(date +%s)
MW_L=$OUT/serial-mouse-wheel.log
WB_OUT=""
wheel_boot "$MW_L" 120 -kernel "$KERNEL" -append "test=mouse" -- "wait:$MOUSE_READY" wheel:-1 move:5,-3 wheel:2 \
    --until "System ready."
grep -E "^Mouse|^mouse: packet " "$MW_L" | sed 's/^/      /'
if START="$MOUSE_START" WHEEL="$MOUSE_WHEEL" MASK="$MOUSE_MASK" awk '
        $0 == ENVIRON["START"] && !s { s = NR }
        $0 == ENVIRON["WHEEL"] { w++; if (!wn) wn = NR }
        $0 == ENVIRON["MASK"] && !m { m = NR }
        /^Mouse: standard 3-byte packets / { std++ }
        END { exit !(s && wn && m && s < wn && wn < m && w == 1 && !std) }' "$MW_L"; then
    pass "[1.5] test=mouse under QEMU -kernel: '$MOUSE_WHEEL' logged once, after 1.2's start line (unchanged) and before the IRQ12 line; no 'standard 3-byte packets' line"
else
    fail "[1.5] test=mouse under QEMU -kernel: no '$MOUSE_WHEEL' line once between the start line and the IRQ12 line, or a 'standard 3-byte packets' line (see ${MW_L##*/})"
fi
if grep -qxF "PACKETS sent=3 exact=3" <<< "$WB_OUT" &&
   grep -qxF "mouse: packet 1: dx +0 dy +0 buttons --- wheel -1" "$MW_L" &&
   grep -qxF "mouse: packet 3: dx +0 dy +0 buttons --- wheel +2" "$MW_L"; then
    pass "[1.5] test=mouse: a wheel-up notch ('wheel -1'), a move (+5, -3) and two wheel-down notches in one packet ('wheel +2') decoded exactly from 4-byte packets, in order"
else
    fail "[1.5] test=mouse: the wheel packets not decoded exactly ($(grep -E '^(PACKETS|MISMATCH|WAIT|qmp_wheel)' <<< "$WB_OUT" | head -n 3 | tr '\n' ' '))"
fi
if mouse_done_ok "$MW_L" 3 && grep -qxF "Mouse test: motion dx +5 dy -3; pressed L 0 M 0 R 0, released L 0 M 0 R 0" "$MW_L" &&
   grep -q "^System ready\." "$MW_L" && ! grep -q "FAILED" "$MW_L" && ! grep -qE "PANIC|MISMATCH" "$MW_L"; then
    pass "[1.5] test=mouse: 3 packets from 12 bytes (4 each), IRQ12 once per byte, no bad byte, overflow or drop; the motion as injected; System ready, no FAILED status line, no panic"
else
    fail "[1.5] test=mouse: the counts are not 3 packets from 12 bytes through IRQ12, the motion differs, or no System ready, a FAILED status line or a panic (see ${MW_L##*/})"
fi
echo "      [1.5] the mouse wheel (static): $(( $(date +%s) - MW_T0 )) s (report only)"

section "[1.5] Shut down in Disk mode while another thread waits for the disk lock: -machine acpi=off, and the 2 s wait with the ACPI tables (test=poweroffwait; stage 7)"
# The S6 review's case (docs/plans/1.5.md, C3, C6b, D; the disk lock's
# rules, kernel/proc/disklock.h). test=poweroffwait (kernel/power/power.h)
# starts a kernel thread, "pw-waiter", that makes a file call every tick
# (fd_vfs_acquire: in Disk mode the disk lock first), and leaves PM1a_CNT
# and PM1b_CNT unwritten. Thread 0's Shut down ("poweroff -y", the same
# path as the dialog's Shut down) takes the disk lock and keeps it; the
# waiter then waits for it, yielding (thread 0, its holder, stays ready, so
# no "can never take its turn" panic). Both boots: a marked read-write test
# disk, a file written, then poweroff -y. (1-2) -machine acpi=off with
# test=blkslow=20 (each disk write of the save waits 20 ms more, yielding
# while it holds the disk lock, so the waiter runs during the save): no
# ACPI tables, so the fallback screen comes at once after the save. (3-4)
# ACPI on: the tables found and checked, PM1a_CNT not written, the 2 s
# "still running?" wait (thread 0 yields: the waiter waits for the disk
# lock during it), then the reason "the computer did not power off". Each:
# the waiter's line before the fallback screen (it waits for the disk lock
# now; other threads' waits since Shut down began above 0), the fallback
# screen's two lines, no PANIC, FAILED or "can never take its turn" line,
# QEMU still running 1 s later (halted, not powered off).
PWW_T0=$(date +%s)
PWW_W=$OUT/poweroffwait
rm -rf "${PWW_W:?}" && mkdir -p "$PWW_W/tree"
printf 'kept on the disk\n' > "$PWW_W/tree/note.txt"
PWW_OK=1
for pww_n in 1 2; do
    disk_mkfs "$PWW_W/fs$pww_n.img" 16384 1024 256 2048 "$PWW_W/tree" > "$PWW_W/mkfs$pww_n.txt" 2>&1 &&
        disk_image mbr "$PWW_W/fs$pww_n.img" "$PWW_W/disk$pww_n.img" > /dev/null 2>&1 || PWW_OK=0
done
# pww_boot <log> <disk image> <qemu args...>: the boot with the disk; the
# keys after System ready; returns once the fallback screen's second line
# is logged (at most 60 s after the keys). PWW_ALIVE: yes if QEMU still ran
# 1 s after it; PWW_GAP: the host's seconds from the first line matching
# PWW_FROM to the fallback's second line (report only).
pww_boot() {
    local log=$1 img=$2 sock=$OUT/qmp-pww.sock qpid out i t1=""
    shift 2
    rm -f "$log" "$sock"
    timeout 150 qemu-system-x86_64 -display none -no-reboot -serial file:"$log" \
        -qmp unix:"$sock",server=on,wait=off -m 128M -kernel "$KERNEL" "$@" \
        -drive file="$img",if=none,id=pww-disk,format=raw -device ich9-ahci,id=pww-ahci,addr=0x5 \
        -device ide-hd,drive=pww-disk,bus=pww-ahci.0 >/dev/null 2>&1 &
    qpid=$!
    out=$(python3 "$QMPKEYS" "$sock" "$log" "System ready." \
          --text "x{wait:1}echo pw-wait > /home/pw.txt{ret}{wait:1}poweroff -y{ret}" --gap 0.05 2>&1)
    echo "$out" | sed 's/^/      /'
    case "$out" in *ERROR*) fail "[1.5] key injection into ${log##*/}" ;; esac
    PWW_GAP=none
    for i in $(seq 1 600); do
        [ -z "$t1" ] && grep -qE "$PWW_FROM" "$log" 2>/dev/null && t1=$(date +%s%N)
        grep -q '^Madire OS could not power off by itself' "$log" 2>/dev/null && break
        sleep 0.1
    done
    [ -n "$t1" ] && PWW_GAP=$(( ($(date +%s%N) - t1) / 100000000 )) && PWW_GAP="$((PWW_GAP / 10)).$((PWW_GAP % 10))"
    sleep 1
    if kill -0 "$qpid" 2>/dev/null; then PWW_ALIVE=yes; else PWW_ALIVE=no; fi
    kill "$qpid" 2>/dev/null
    wait "$qpid" 2>/dev/null
    [ -f "$log" ] || : > "$log"
}
pww_lines() { grep -E '^(console: power-off|Power: |Power test|ACPI: |ext2: save before power-off|Saving files)|safe to turn off|could not power off|never take its turn|PANIC' "$1" | sed "s/^/      $2: /"; }
# pww_waiter_ok <log>: the waiter started, and its line on Shut down says
# it waits for the disk lock now, with other threads' waits above 0.
PWW_WAITER='^Power test \(test=poweroffwait\): since Shut down began the waiter \(thread [0-9]+\) began ([0-9]+) file calls and finished [0-9]+; other threads'"'"' waits for the disk lock: ([0-9]+) yields; the waiter waits for it now: yes \(thread state (ready|running)\)$'
pww_waiter_ok() {
    local b y
    grep -qE '^Power test \(test=poweroffwait\): the waiter thread started \(thread [0-9]+\): a file call every tick; the ACPI power-off will not write PM1a_CNT or PM1b_CNT$' "$1" || return 1
    read -r b y <<< "$(sed -nE "s/$PWW_WAITER/\\1 \\2/p" "$1" | head -n 1)"
    [ -n "${y:-}" ] && [ "$b" -ge 1 ] && [ "$y" -ge 1 ]
}

# (1-2) -machine acpi=off, test=blkslow=20.
PWW_L1=$OUT/serial-poweroffwait-acpioff.log
if [ "$PWW_OK" -eq 1 ]; then
    PWW_FROM='^Power: shutting down \(Disk mode\)$'
    pww_boot "$PWW_L1" "$PWW_W/disk1.img" -machine acpi=off -append "test=blkslow=20 test=poweroffwait"
else : > "$PWW_L1"; PWW_ALIVE=no; PWW_GAP=none; fi
pww_lines "$PWW_L1" acpi=off
echo "      acpi=off: blkslow lines during the save: $(grep -cE "^blk: test=blkslow: thread 0 " "$PWW_L1"); from 'Power: shutting down' to the fallback: ${PWW_GAP} s (host, report only); QEMU still running 1 s after the fallback: $PWW_ALIVE"
if [ "$PWW_OK" -eq 1 ] && RE="$PWW_WAITER" awk '
        $0 == "console: power-off confirmed (-y)" && !c { c = NR }
        $0 == "Power: shutting down (Disk mode)" && c && !p { p = NR }
        /^ext2: save before power-off: done in [0-9]+ ms / { if (p && !sv) sv = NR }
        /^ACPI: no ACPI tables found \(/ { a++; if (sv && !an) an = NR }
        $0 ~ ENVIRON["RE"] { if (an && !w) w = NR }
        END { exit !(c && p && sv && an && w && c < p && p < sv && sv < an && an < w && a == 1) }' "$PWW_L1" &&
   pww_waiter_ok "$PWW_L1"; then
    pass "[1.5] Shut down in Disk mode, -machine acpi=off, a waiter on the disk lock (test=blkslow=20 test=poweroffwait): 'Power: shutting down (Disk mode)', the save before power-off done, 'ACPI: no ACPI tables found (...)', then the waiter's line: it waits for the disk lock now, other threads' waits since Shut down began above 0"
else
    fail "[1.5] Shut down in Disk mode, -machine acpi=off, a waiter on the disk lock: the lines not in order, the save not done, or the waiter not waiting for the disk lock (see ${PWW_L1##*/})"
fi
if SAFE="$PW_SAFE" awk '
        /^Power test \(test=poweroffwait\): since Shut down began / && !w { w = NR }
        $0 == ENVIRON["SAFE"] && w && !s { s = NR }
        $0 == "Madire OS could not power off by itself (no ACPI tables found)." && s && !r { r = NR }
        END { exit !(w && s && r) }' "$PWW_L1" && [ "$PWW_ALIVE" = yes ] &&
   ! grep -qE 'PANIC|FAILED|never take its turn' "$PWW_L1"; then
    pass "[1.5] Shut down in Disk mode, -machine acpi=off, a waiter on the disk lock: after the waiter's line the fallback screen's two lines ('$PW_SAFE', 'Madire OS could not power off by itself (no ACPI tables found).'); no PANIC, FAILED or 'can never take its turn' line; QEMU still running 1 s later (halted, not powered off)"
else
    fail "[1.5] Shut down in Disk mode, -machine acpi=off, a waiter on the disk lock: no fallback screen after the waiter's line, a PANIC, FAILED or 'can never take its turn' line, or QEMU not running (still running: $PWW_ALIVE)"
fi

# (3-4) ACPI on: the 2 s wait.
PWW_L2=$OUT/serial-poweroffwait-acpi.log
if [ "$PWW_OK" -eq 1 ]; then
    PWW_FROM='^ACPI: test=poweroffwait: '
    pww_boot "$PWW_L2" "$PWW_W/disk2.img" -append "test=poweroffwait"
else : > "$PWW_L2"; PWW_ALIVE=no; PWW_GAP=none; fi
pww_lines "$PWW_L2" acpi
echo "      acpi: from the 'ACPI: test=poweroffwait' line to the fallback: ${PWW_GAP} s (host; the kernel's wait is 2 s; report only); QEMU still running 1 s after the fallback: $PWW_ALIVE"
if [ "$PWW_OK" -eq 1 ] && RE="$PW_ACPI" W="$PWW_WAITER" awk '
        $0 == "Power: shutting down (Disk mode)" && !p { p = NR }
        /^ext2: save before power-off: done in [0-9]+ ms / { if (p && !sv) sv = NR }
        $0 ~ ENVIRON["RE"] { a++; if (sv && !an) an = NR }
        $0 == "ACPI: test=poweroffwait: PM1a_CNT and PM1b_CNT not written (the computer stays on for the 2 s wait)" { t++; if (an && !tn) tn = NR }
        $0 ~ ENVIRON["W"] { if (tn && !w) w = NR }
        END { exit !(p && sv && an && tn && w && p < sv && sv < an && an < tn && tn < w && a == 1 && t == 1) }' "$PWW_L2" &&
   pww_waiter_ok "$PWW_L2"; then
    pass "[1.5] Shut down's 2 s wait in Disk mode with the ACPI tables (test=poweroffwait): the save done, one ACPI: line (the tables, _S5, PM1a_CNT, SCI_EN), 'ACPI: test=poweroffwait: PM1a_CNT and PM1b_CNT not written ...', then after the wait the waiter's line: it waits for the disk lock now, other threads' waits since Shut down began above 0"
else
    fail "[1.5] Shut down's 2 s wait with the ACPI tables: the lines not in order and once, or the waiter not waiting for the disk lock (see ${PWW_L2##*/})"
fi
if SAFE="$PW_SAFE" awk '
        /^Power test \(test=poweroffwait\): since Shut down began / && !w { w = NR }
        $0 == ENVIRON["SAFE"] && w && !s { s = NR }
        $0 == "Madire OS could not power off by itself (the computer did not power off)." && s && !r { r = NR }
        END { exit !(w && s && r) }' "$PWW_L2" && [ "$PWW_ALIVE" = yes ] &&
   ! grep -qE 'PANIC|FAILED|never take its turn' "$PWW_L2"; then
    pass "[1.5] Shut down's 2 s wait with the ACPI tables: after the waiter's line the fallback screen's two lines ('$PW_SAFE', 'Madire OS could not power off by itself (the computer did not power off).'); no PANIC, FAILED or 'can never take its turn' line; QEMU still running 1 s later (halted, not powered off)"
else
    fail "[1.5] Shut down's 2 s wait with the ACPI tables: no fallback screen after the waiter's line, a PANIC, FAILED or 'can never take its turn' line, or QEMU not running (still running: $PWW_ALIVE)"
fi
echo "      [1.5] Shut down with a waiter: $(( $(date +%s) - PWW_T0 )) s (report only)"

section "[1.5] The title-bar buttons, a maximised window and the taskbar's window buttons against tests/desktop_ref.py, and their contrast check (stage 8)"
# docs/plans/1.5.md, C4; kernel/display/ui_window.h. The host tool
# (build/desktopdump) draws, each window painted whole (as the traced 1.3
# window scenes: the colour pairs are recorded from a button's centre
# whatever the clip): chrome (the Console window with its minimise button, an About
# window over it with minimise and maximise, every button normal);
# chrome_hover (About's minimise on hover, its maximise pressed, the
# Console window's minimise on hover); chrome_max (an About window alone,
# maximised: the area above the taskbar, the restore icon, its content in
# its own size centred across); taskbuttons (the taskbar with six window
# buttons: the focused window's fill and accent bar, hover, pressed with
# a long title clipped, minimised, the Alt+Tab ring, normal; the span
# shared). 1.5 stage 15f (CHANGED): every button icon-only, 40 dp wide,
# 4 dp apart; the title in a tooltip (stage 15f's section). desktop_ref.py draws them from ui_window.h's rules. Five modes,
# both pixel formats, every scale but 125 %. The colour pairs they draw are
# checked against the Design Guide's section 12 table as in 1.3 stage 4a
# (their own pairs file; the hover fills carried by the pointer, the
# focused and pressed taskbar fills by their accent bar).
W8_T0=$(date +%s)
PAIRS8=$OUT/desktop-pairs-chrome.txt
rm -f "$PAIRS8"
desktop8_static() {   # desktop8_static <W> <H> <bytes per pixel> <scene>
    local a=$OUT/desktop-c-$1x$2-$4.ppm b=$OUT/desktop-py-$1x$2-$4.ppm t0 n
    rm -f "$a" "$b"
    DESKTOP_PAIRS=$PAIRS8 "$OUT/desktopdump" "$1" "$2" "$3" "$4" "$a" 2>&1 | sed 's/^/      /'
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
        pass "[1.5] the window scene $4 at $1x$2x$(($3 * 8)) (ui_window.c: the title-bar buttons, maximise, the taskbar's window buttons) equals tests/desktop_ref.py's rendering pixel for pixel"
    else
        fail "[1.5] the window scene $4 at $1x$2x$(($3 * 8)): $n"
    fi
}
for mode in "800 600 4" "1024 768 4" "1280 800 3" "1920 1080 4" "2560 1440 4"; do
    for scene in chrome chrome_hover chrome_max taskbuttons; do
        # shellcheck disable=SC2086
        desktop8_static $mode $scene
    done
done
CONTRAST8=$(python3 "$DREF" --contrast "$PAIRS8" 2>&1)
printf '%s\n' "$CONTRAST8" | sed 's/^/      /'
if [ "$(printf '%s\n' "$CONTRAST8" | tail -n 1)" = "CONTRAST result: PASS" ] &&
   printf '%s\n' "$CONTRAST8" | grep -qE '^CONTRAST tables: .*; [1-9][0-9]* distinct pairs from 4 scenes \(chrome chrome_hover chrome_max taskbuttons\)$' &&
   printf '%s\n' "$CONTRAST8" | grep -qE '^CONTRAST carried pass carried-bar ' &&
   printf '%s\n' "$CONTRAST8" | grep -qE '^CONTRAST carried pass carried-pointer '; then
    pass "[1.5] contrast: every colour pair the title-bar buttons and the taskbar's window buttons draw (five modes) is a row of the Design Guide's section 12 table with a passing ratio, recomputed from tokens.h; the hover fills carried by the pointer, the focused and pressed taskbar fills by their passing accent bar"
else
    fail "[1.5] contrast: a colour pair the title-bar or taskbar buttons draw is not in the Design Guide's section 12 table, does not pass, or a carried fill lacks its bar or pointer (see the CONTRAST lines)"
fi
echo "      [1.5] the window buttons (static): $(( $(date +%s) - W8_T0 )) s (report only)"

# ---- 1.5 stage 10: the text field, the list and grid views, the scroll bar ----

section "[1.5] The text field, the list and grid views and the scroll bar against tests/desktop_ref.py, and their contrast check (stage 10)"
# docs/plans/1.5.md, C5 and the change in S10; kernel/display/
# ui_textfield.h and ui_list.h; the Design Guide, section 13. The host tool
# (build/desktopdump) draws textfield (eight fields on a surface.window
# panel: unfocused and focused, empty, the cursor in the middle, a long
# name scrolled to its end and shown from its start, bytes outside
# printable ASCII shown as '?', a narrow field), list (20 items scrolled,
# a range selected, the ring on an item not selected, names, sizes and
# dates cut with "...", the thumb; 3 items, the first selected with the
# ring, no thumb), grid (14 items, two selected, the ring; the same
# scrolled a line, the thumb on hover) and scrollbar (eight scroll bars:
# the top, the middle on hover, the end dragged, the least thumb, half, one
# line more, two with no thumb). desktop_ref.py draws them from
# ui_textfield.h's and ui_list.h's rules. Five modes, both pixel formats,
# every scale but 125 %. The colour pairs they draw are checked against
# the Design Guide's section 12 table as in 1.3 stage 4a (their own pairs
# file; the selected rows' and cells' fills carried by their accent bar).
W10_T0=$(date +%s)
PAIRS10=$OUT/desktop-pairs-widgets10.txt
rm -f "$PAIRS10"
desktop10_static() {   # desktop10_static <W> <H> <bytes per pixel> <scene>
    local a=$OUT/desktop-c-$1x$2-$4.ppm b=$OUT/desktop-py-$1x$2-$4.ppm t0 n
    rm -f "$a" "$b"
    DESKTOP_PAIRS=$PAIRS10 "$OUT/desktopdump" "$1" "$2" "$3" "$4" "$a" 2>&1 | sed 's/^/      /'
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
    if [ "$n" = same ]; then
        pass "[1.5] the widget scene $4 at $1x$2x$(($3 * 8)) (ui_textfield.c, ui_list.c: the text field, the list and grid views, the scroll bar) equals tests/desktop_ref.py's rendering pixel for pixel"
    else
        fail "[1.5] the widget scene $4 at $1x$2x$(($3 * 8)): $n"
    fi
}
for mode in "800 600 4" "1024 768 4" "1280 800 3" "1920 1080 4" "2560 1440 4"; do
    for scene in textfield list grid scrollbar; do
        # shellcheck disable=SC2086
        desktop10_static $mode $scene
    done
done
CONTRAST10=$(python3 "$DREF" --contrast "$PAIRS10" 2>&1)
printf '%s\n' "$CONTRAST10" | sed 's/^/      /'
if [ "$(printf '%s\n' "$CONTRAST10" | tail -n 1)" = "CONTRAST result: PASS" ] &&
   printf '%s\n' "$CONTRAST10" | grep -qE '^CONTRAST tables: .*; [1-9][0-9]* distinct pairs from 4 scenes \(grid list scrollbar textfield\)$' &&
   printf '%s\n' "$CONTRAST10" | grep -qE '^CONTRAST carried pass carried-bar '; then
    pass "[1.5] contrast: every colour pair the text field, the list and grid views and the scroll bar draw (five modes) is a row of the Design Guide's section 12 table with a passing ratio, recomputed from tokens.h; the selected rows' and cells' fills carried by their passing accent bar"
else
    fail "[1.5] contrast: a colour pair the text field, the list, the grid or the scroll bar draws is not in the Design Guide's section 12 table, does not pass, or a selected fill lacks its bar (see the CONTRAST lines)"
fi
echo "      [1.5] the widgets (static): $(( $(date +%s) - W10_T0 )) s (report only)"

section "[1.5] The Files and Trash cores: pure objects, and the host tool against tests/files_ref.py (stage 11)"
# docs/plans/1.5.md, C5, C6 (addition a), C6c rule SL and the S11 row;
# kernel/files/files_core.h and trash_core.h. The two cores are pure: built
# with the kernel's flags they may leave no symbol undefined outside the two
# of them, call no libgcc or libc helper, use no SSE/x87 register, keep no
# .data or .bss (every buffer is the caller's: the owner's memory rule) and
# use at most 512 bytes in any one stack frame; both are linked into
# madire.elf. tests/files_ref.py then sends fixed, generated inputs to the
# host tool build/filesdump (the same cores) and to build/filesdump-asan
# (with AddressSanitizer and UndefinedBehaviorSanitizer) and compares every
# answer with its own model: one FILESREF line per check.
F11_T0=$(date +%s)
F11_OBJS="$OUT/kernel/files/files_core.o $OUT/kernel/files/trash_core.o"
# shellcheck disable=SC2086
F11_DEF=$(nm --defined-only $F11_OBJS 2>/dev/null | awk 'NF == 3 { print $3 }' | LC_ALL=C sort -u)
# shellcheck disable=SC2086
F11_UNDEF=$(nm -u $F11_OBJS 2>/dev/null | awk 'NF == 2 { print $2 }' | LC_ALL=C sort -u | grep -vxFf <(echo "$F11_DEF") | tr '\n' ' ' | sed 's/ *$//')
F11_HAVE=0
for o in $F11_OBJS; do [ -s "$o" ] && F11_HAVE=$((F11_HAVE + 1)); done
echo "      objects: $F11_HAVE of 2; undefined outside them: ${F11_UNDEF:-none}"
if [ "$F11_HAVE" -eq 2 ] && [ -z "$F11_UNDEF" ]; then
    pass "[1.5] files_core.o and trash_core.o (kernel flags) leave no symbol undefined outside the two of them"
else
    fail "[1.5] files_core.o and trash_core.o: missing ($F11_HAVE of 2) or they need other symbols: $F11_UNDEF"
fi
# shellcheck disable=SC2086
F11_HELP=$(nm -u $F11_OBJS 2>&1 | grep -cE '__(udiv|div|mod|umod|mul|popcount|stack_chk)|^ *U (memset|memcpy|memmove|memcmp|strlen)$')
# shellcheck disable=SC2086
F11_SSE=$(objdump -d $F11_OBJS 2>/dev/null | grep -cE '%(x|y|z)mm[0-9]|%st(\(|$)|%mm[0-9]')
echo "      libgcc/libc helpers: $F11_HELP; SSE/x87 register uses: $F11_SSE"
if [ "$F11_HAVE" -eq 2 ] && [ "$F11_HELP" -eq 0 ]; then
    pass "[1.5] files_core.o and trash_core.o call no libgcc or libc helper"
else
    fail "[1.5] files_core.o and trash_core.o call $F11_HELP libgcc/libc helper(s) (or are missing)"
fi
if [ "$F11_HAVE" -eq 2 ] && [ "$F11_SSE" -eq 0 ]; then
    pass "[1.5] files_core.o and trash_core.o use no SSE/x87 register"
else
    fail "[1.5] files_core.o and trash_core.o use SSE/x87 registers ($F11_SSE) (or are missing)"
fi
# shellcheck disable=SC2086
F11_DATA=$(size -A $F11_OBJS 2>/dev/null | awk '$1 ~ /^\.(data|bss)/ || $1 == "COMMON" { s += $2 } END { print s + 0 }')
# shellcheck disable=SC2086
F11_FRAME=$(objdump -d $F11_OBJS 2>/dev/null | grep -oE 'sub +\$0x[0-9a-f]+,%rsp' | sed -E 's/.*\$0x([0-9a-f]+),.*/\1/' |
            while read -r h; do echo $((16#$h)); done | sort -n | tail -n 1)
F11_FRAME=${F11_FRAME:-0}
echo "      .data and .bss: $F11_DATA bytes; largest stack frame: $F11_FRAME bytes"
if [ "$F11_HAVE" -eq 2 ] && [ "$F11_DATA" -eq 0 ]; then
    pass "[1.5] files_core.o and trash_core.o keep no .data or .bss (every buffer is the caller's, allocated when Files opens)"
else
    fail "[1.5] files_core.o and trash_core.o keep $F11_DATA bytes of .data or .bss (or are missing)"
fi
if [ "$F11_HAVE" -eq 2 ] && [ "$F11_FRAME" -le 512 ]; then
    pass "[1.5] files_core.o and trash_core.o use at most 512 bytes in any one stack frame ($F11_FRAME)"
else
    fail "[1.5] files_core.o and trash_core.o: a stack frame of $F11_FRAME bytes (over 512), or the objects are missing"
fi
F11_REF=$(python3 "$(dirname "$0")/files_ref.py" --static "$OUT/filesdump" "$OUT/filesdump-asan" 2>&1)
printf '%s\n' "$F11_REF" | sed 's/^/      /'
f11_ref() {   # f11_ref <name> <pass text> <fail text>
    if printf '%s\n' "$F11_REF" | grep -qE "^FILESREF $1 PASS "; then
        pass "$2"
    else
        fail "$3"
    fi
}
f11_ref asan "[1.5] files_ref.py: the host tool built with AddressSanitizer and UndefinedBehaviorSanitizer runs every mode (trash, encode, sort, limit, pathbar, history, walk, clip) with exit 0, no sanitizer report and the plain build's output" \
    "[1.5] files_ref.py: the sanitizer build failed, reported, or answered differently (see the FILESREF asan line)"
f11_ref trash "[1.5] files_ref.py: 20,000 generated and mutated .trashinfo files: trash_info_parse's result, path and date equal the model's for every one (C6, addition a)" \
    "[1.5] files_ref.py: trash_info_parse differs from the model (see the FILESREF trash line)"
f11_ref encode "[1.5] files_ref.py: 5,000 paths: trash_path_encode and trash_path_decode equal the model, and every file trash_info_build writes reads back to the same path and date (refused exactly where the model refuses)" \
    "[1.5] files_ref.py: the encoding, the decoding or the file Madire writes differs from the model (see the FILESREF encode line)"
f11_ref sort "[1.5] files_ref.py: 200 folders of up to 1,000 entries sorted as the model sorts them: folders first, then by name with ASCII case folded, then by the raw bytes" \
    "[1.5] files_ref.py: files_folder_sort differs from the model (see the FILESREF sort line)"
f11_ref limit "[1.5] files_ref.py: 30 folders of up to 1,500 entries: the first 1,000 shown entries kept in the folder's order and the next refused (truncated); '.', '..' and hidden names (Show hidden files off) skipped and never counted; bad names refused" \
    "[1.5] files_ref.py: the folder's limit, its hidden names or its refusals differ from the model (see the FILESREF limit line)"
f11_ref pathbar "[1.5] files_ref.py: 600 path bars (Home, '/', Trash, This PC; 0 to 400 cells): the parts, their cells, their jump targets and the '...' clip equal the model" \
    "[1.5] files_ref.py: files_pathbar differs from the model (see the FILESREF pathbar line)"
f11_ref history "[1.5] files_ref.py: 2,000 history moves (go, Back, Forward, Up; folders removed and back): the entries, the position, the greyed buttons and the entries skipped equal the model (64 entries at most)" \
    "[1.5] files_ref.py: the history differs from the model (see the FILESREF history line)"
f11_ref walk "[1.5] files_ref.py: 100 recursive deletes and copies of generated trees (links, chains 63 to 66 folders deep, paths past 4,096 bytes, failing calls): the result, the items done, the links skipped and the tree left equal the model; no link followed; Paste's target checks equal the model" \
    "[1.5] files_ref.py: the recursive steps or the target checks differ from the model (see the FILESREF walk line)"
f11_ref clip "[1.5] files_ref.py: the clipboard (64 paths, cut and copy, up to 4,096 bytes each) and the names for Paste and Restore (' 2' to ' 999', ' (restored)', the base cut to fit 255 bytes) equal the model" \
    "[1.5] files_ref.py: the clipboard or the names differ from the model (see the FILESREF clip line)"
F11_LINKED=$(nm --defined-only "$OUT/madire.elf" 2>/dev/null | awk '$2 ~ /^[Tt]$/ { print $3 }' |
             grep -cxE 'files_folder_add|files_walk_step|trash_info_parse|trash_restore_check')
# shellcheck disable=SC2086
echo "      text: $(size $F11_OBJS 2>/dev/null | awk 'NR > 1 { printf "%s %s bytes; ", $6, $1 }')in madire.elf: $F11_LINKED of 4 public calls (report only: text)"
if [ "$F11_LINKED" -eq 4 ]; then
    pass "[1.5] files_core.c and trash_core.c are linked into madire.elf (files_folder_add, files_walk_step, trash_info_parse, trash_restore_check)"
else
    fail "[1.5] files_core.c or trash_core.c is not linked into madire.elf ($F11_LINKED of 4 calls found)"
fi
echo "      [1.5] the Files and Trash cores (static): $(( $(date +%s) - F11_T0 )) s (report only)"

section "[1.5] The Files window's icons and the Files window against tests/desktop_ref.py, and their contrast check (stage 12)"
# docs/plans/1.5.md, note (12)(a) with the S12 change and the owner's
# mockup decisions (S12); kernel/display/ui_cicon.h, icons.h's second
# table, ui_files.h; the Design Guide, sections 5, 12 and 14. The host tool
# (build/desktopdump) draws fileicons (every colour icon at 16 and 48 dp on
# surface.window, surface and surface.active; the Files window's stroke
# icons at 16 and 48 dp in eight colour pairs; 1.5 stage 15f (CHANGED): two
# more, the pin and the crossed pin) and files (the Files window,
# active: the Live bar, the path Home > Documents with its home icon,
# Forward greyed, List chosen, Show hidden files on, New File on hover,
# Open pressed, the tooltip of Back, Documents the current place, seven
# items with two selected and the rename field on one) and files_grid (the
# same window in the grid view, one item selected with the ring; List and
# Grid marked by the view drawn: the owner's review, S12). desktop_ref.py
# draws them from ui_cicon.h's, icons.h's and ui_files.h's rules. Five
# modes, both pixel formats, every scale but 125 %; (1.5 stage 16b, B13)
# files_grid also at 1280x1024x32, the 125 % scale (no colour pairs
# recorded: the contrast check below keeps its five modes). The colour
# pairs they draw are checked against the Design Guide's section 12 table as in 1.3
# stage 4a (their own pairs file; the selected rows', the current place's
# and the chosen button's fills carried by their accent marks, the hover
# fill by the pointer).
W12_T0=$(date +%s)
PAIRS12=$OUT/desktop-pairs-files12.txt
rm -f "$PAIRS12"
desktop12_static() {   # desktop12_static <W> <H> <bytes per pixel> <scene> [nopairs]
    local a=$OUT/desktop-c-$1x$2-$4.ppm b=$OUT/desktop-py-$1x$2-$4.ppm t0 n
    rm -f "$a" "$b"
    if [ "${5:-}" = nopairs ]; then          # 1.5 stage 16b (B13): no colour pairs recorded
        "$OUT/desktopdump" "$1" "$2" "$3" "$4" "$a" 2>&1 | sed 's/^/      /'
    else
        DESKTOP_PAIRS=$PAIRS12 "$OUT/desktopdump" "$1" "$2" "$3" "$4" "$a" 2>&1 | sed 's/^/      /'
    fi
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
    if [ "$n" = same ]; then
        if [ "$4" = fileicons ]; then
            pass "[1.5] the icon scene at $1x$2x$(($3 * 8)) (ui_cicon.c, cicons.c, icons.c's second table: the colour icons at 16 and 48 dp on three surfaces, the Files window's stroke icons) equals tests/desktop_ref.py's rendering pixel for pixel"
        else
            pass "[1.5] the Files window scene $4 at $1x$2x$(($3 * 8))$([ "$1x$2" = 1280x1024 ] && echo ' (125 %)') (ui_files.c with ui_list.c and ui_textfield.c: the bar, the buttons, the checkbox, the path bar, the sidebar, the $([ "$4" = files ] && echo "list with List marked, the rename field, the tooltip" || echo "grid with Grid marked (a stale List flag not shown)"), the status line) equals tests/desktop_ref.py's rendering pixel for pixel"
        fi
    else
        fail "[1.5] the $4 scene at $1x$2x$(($3 * 8)): $n"
    fi
}
for mode in "800 600 4" "1024 768 4" "1280 800 3" "1920 1080 4" "2560 1440 4"; do
    for scene in fileicons files files_grid; do
        # shellcheck disable=SC2086
        desktop12_static $mode $scene
    done
done
desktop12_static 1280 1024 4 files_grid nopairs     # 1.5 stage 16b (B13): the grid at 125 %
CONTRAST12=$(python3 "$DREF" --contrast "$PAIRS12" 2>&1)
printf '%s\n' "$CONTRAST12" | sed 's/^/      /'
if [ "$(printf '%s\n' "$CONTRAST12" | tail -n 1)" = "CONTRAST result: PASS" ] &&
   printf '%s\n' "$CONTRAST12" | grep -qE '^CONTRAST tables: .*; [1-9][0-9]* distinct pairs from 3 scenes \(fileicons files files_grid\)$' &&
   printf '%s\n' "$CONTRAST12" | grep -qE '^CONTRAST carried pass carried-bar ' &&
   printf '%s\n' "$CONTRAST12" | grep -qE '^CONTRAST carried pass carried-pointer '; then
    pass "[1.5] contrast: every colour pair the Files window's icons and the Files window draw (five modes) is a row of the Design Guide's section 12 table with a passing ratio, recomputed from tokens.h (the icons' outlines and emblems at least 3:1); the selected fills carried by their passing accent marks, the hover fill by the pointer"
else
    fail "[1.5] contrast: a colour pair the Files window's icons or the Files window draws is not in the Design Guide's section 12 table, does not pass, or a carried fill lacks its mark (see the CONTRAST lines)"
fi
echo "      [1.5] the Files window's scenes (static): $(( $(date +%s) - W12_T0 )) s (report only)"

section "[1.5] The Trash view, the question panel, the selected rename field and the Files menus against tests/desktop_ref.py, their contrast check, and 1.4's visible Trash at the mount (stage 13)"
# docs/plans/1.5.md, C6, C6b, note (13) and the S13 decisions D1-D5 and
# Q1-Q9; ui_files.h, ui_menu.h, ui_textfield.h and ui_list.h's 1.5 stage 13
# rules. The host tool (build/desktopdump) draws files_trash (the Files
# window in the Trash view: its command row Restore, Restore all on hover,
# Empty Trash and the Delete permanently square, the three columns Name,
# Original location and Deleted, an item whose original location and date
# are unknown, one item selected, Trash the current place), files_ask (the
# question "Empty the Trash?" over it: Cancel focused with the ring, Empty
# Trash on hover), files_rename_sel (the folder view's six squares, the
# rename field with the whole name selected, Paste on hover with its
# tooltip), files_menu_item (the item's menu above the window: Paste greyed,
# Cut selected, the key hints; 1.5 stage 15f (CHANGED): Pin to taskbar,
# row 9, 264x404 dp, and the pin icon on rows 8 and 9) and files_menu_space (the empty space's menu:
# Show hidden files ticked, New Folder selected by the keyboard with the
# ring); desktop_ref.py draws them from the same rules. Five modes, both
# pixel formats, every scale but 125 %; the colour pairs checked against
# the Design Guide's section 12 table as in stage 12 (their own pairs
# file). Then two -kernel boots (no test= option, as 1.4 stage 12's home
# boots) of marked disks written as 1.4 left them: /home/user with its
# seven folders, Trash empty (A) or holding old.txt (B). A: the empty Trash
# removed and saved at the mount (its home: line), then the six folders
# found; debugfs lists exactly those six under /user; e2fsck -fn clean. B:
# Trash kept as a normal folder (its line) with old.txt unchanged; the six
# folders found; e2fsck -fn clean.
W13_T0=$(date +%s)
PAIRS13=$OUT/desktop-pairs-files13.txt
rm -f "$PAIRS13"
desktop13_static() {   # desktop13_static <W> <H> <bytes per pixel> <scene>
    local a=$OUT/desktop-c-$1x$2-$4.ppm b=$OUT/desktop-py-$1x$2-$4.ppm t0 n
    rm -f "$a" "$b"
    DESKTOP_PAIRS=$PAIRS13 "$OUT/desktopdump" "$1" "$2" "$3" "$4" "$a" 2>&1 | sed 's/^/      /'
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
    local what
    case $4 in
        files_trash) what="the Trash view (its command row, the three columns, an unknown original location and date, Trash the current place)" ;;
        files_ask) what="the question panel over the Trash view (Cancel focused with the ring, Empty Trash on hover)" ;;
        files_rename_sel) what="the folder view's six squares, the rename field with the whole name selected, Paste's tooltip" ;;
        files_menu_item) what="the item's right-click menu (Paste greyed, Cut selected, the key hints; Pin to M panel and Pin to taskbar with the pin icon)" ;;
        *) what="the empty space's right-click menu (Show hidden files ticked, New Folder selected by the keyboard)" ;;
    esac
    if [ "$n" = same ]; then
        pass "[1.5] the Files scene $4 at $1x$2x$(($3 * 8)): $what equals tests/desktop_ref.py's rendering pixel for pixel"
    else
        fail "[1.5] the $4 scene at $1x$2x$(($3 * 8)): $n"
    fi
}
for mode in "800 600 4" "1024 768 4" "1280 800 3" "1920 1080 4" "2560 1440 4"; do
    for scene in files_trash files_ask files_rename_sel files_menu_item files_menu_space; do
        # shellcheck disable=SC2086
        desktop13_static $mode $scene
    done
done
CONTRAST13=$(python3 "$DREF" --contrast "$PAIRS13" 2>&1)
printf '%s\n' "$CONTRAST13" | sed 's/^/      /'
if [ "$(printf '%s\n' "$CONTRAST13" | tail -n 1)" = "CONTRAST result: PASS" ] &&
   printf '%s\n' "$CONTRAST13" | grep -qE '^CONTRAST tables: .*; [1-9][0-9]* distinct pairs from 5 scenes \(files_ask files_menu_item files_menu_space files_rename_sel files_trash\)$' &&
   printf '%s\n' "$CONTRAST13" | grep -qE '^CONTRAST carried pass carried-bar ' &&
   printf '%s\n' "$CONTRAST13" | grep -qE '^CONTRAST carried pass carried-pointer '; then
    pass "[1.5] contrast: every colour pair the Trash view, the question panel, the selected rename field and the Files menus draw (five modes) is a row of the Design Guide's section 12 table with a passing ratio, recomputed from tokens.h; the selected fills carried by their accent marks, the hover fills by the pointer"
else
    fail "[1.5] contrast: a colour pair of the S13 Files scenes is not in the Design Guide's section 12 table, does not pass, or a carried fill lacks its mark (see the CONTRAST lines)"
fi
echo "      [1.5] the S13 Files scenes (static): $(( $(date +%s) - W13_T0 )) s (report only)"
T13_W=$OUT/old-trash
rm -rf "${T13_W:?}" && mkdir -p "$T13_W/a/user" "$T13_W/b/user"
T13_OK=1
for t in a b; do
    for d in Desktop Documents Downloads Pictures Music Videos Trash; do mkdir -p "$T13_W/$t/user/$d"; done
done
printf 'kept by 1.4\n' > "$T13_W/b/user/Trash/old.txt"
T13_OLD=$(sha256sum < "$T13_W/b/user/Trash/old.txt" | cut -d' ' -f1)
for t in a b; do
    disk_mkfs "$T13_W/fs-$t.img" 4096 1024 256 256 "$T13_W/$t" > "$T13_W/mkfs-$t.txt" 2>&1 &&
        disk_image mbr "$T13_W/fs-$t.img" "$T13_W/disk-$t.img" > /dev/null 2>&1 || T13_OK=0
done
t13_boot() {   # t13_boot <a|b>: the boot and its /user listing ("name mode" per entry, sorted)
    local log=$OUT/serial-oldtrash-$1.log
    boot_until "$log" 60 "$PCI_READY" -m 128M -kernel "$KERNEL" \
        -drive file="$T13_W/disk-$1.img",if=none,id=t13-disk,format=raw -device ich9-ahci,id=t13-ahci,addr=0x5 \
        -device ide-hd,drive=t13-disk,bus=t13-ahci.0
    grep -E '^home: ' "$log" | sed "s/^/      $1: /"
    disk_image extract "$T13_W/disk-$1.img" "$T13_W/part-$1.img" > /dev/null 2>&1
}
t13_user() {   # t13_user <a|b>: the folders under /user, sorted by name, one per line
    disk_debugfs "$T13_W/part-$1.img" "ls -p /user" |
        awk -F/ 'NF >= 7 && $6 != "." && $6 != ".." && $3 ~ /^0?40/ { print $6 }' | LC_ALL=C sort
}
t13_fsck() {   # t13_fsck <a|b>: e2fsck -fn reports nothing
    local out rc extra
    out=$(disk_fsck "$T13_W/part-$1.img"); rc=$?
    extra=$(grep -vE '^(e2fsck [0-9]+\.[0-9]+.*|Pass [1-5]: .*|madire-test: [0-9]+/[0-9]+ files \(.*\), [0-9]+/[0-9]+ blocks|)$' <<< "$out")
    echo "      $1: e2fsck -fn exit $rc${extra:+: $extra}"
    [ "$rc" -eq 0 ] && [ -z "$extra" ]
}
T13_SIX=$(printf '%s\n' Desktop Documents Downloads Music Pictures Videos)
t13_boot a
T13_UA=$(t13_user a)
echo "      a: /user holds $(tr '\n' ' ' <<< "$T13_UA")"
T13_LA=$OUT/serial-oldtrash-a.log
if [ "$T13_OK" -eq 1 ] && [ -s "$T13_LA" ] && grep -qxF "$PCI_READY" "$T13_LA" && ! grep -qE 'PANIC|FAILED' "$T13_LA" &&
   [ "$(grep -c '^home: ' "$T13_LA")" -eq 2 ] &&
   grep -qE '^home: the empty /home/user/Trash of 1\.4 removed \(the Trash is now /home/user/\.local/share/Trash\); saved: [1-9][0-9]* saves, [1-9][0-9]* writes$' "$T13_LA" &&
   grep -qxF "home: /home/user and its 6 folders are already there; nothing made (D18: never recreated)" "$T13_LA" &&
   [ "$T13_UA" = "$T13_SIX" ] && t13_fsck a; then
    pass "[1.5] 1.4's visible Trash: an empty /home/user/Trash is removed at the first read-write mount and saved (its home: line), the six home folders found (nothing made); debugfs lists exactly those six under /user; e2fsck -fn reports nothing"
else
    fail "[1.5] 1.4's empty Trash at the mount: $(grep -E '^home: ' "$T13_LA" | tr '\n' ' ')/user: $(tr '\n' ' ' <<< "$T13_UA")"
fi
t13_boot b
T13_UB=$(t13_user b)
echo "      b: /user holds $(tr '\n' ' ' <<< "$T13_UB")"
T13_LB=$OUT/serial-oldtrash-b.log
T13_GOT=$(disk_debugfs "$T13_W/part-b.img" "cat /user/Trash/old.txt" | sha256sum | cut -d' ' -f1)
if [ "$T13_OK" -eq 1 ] && [ -s "$T13_LB" ] && grep -qxF "$PCI_READY" "$T13_LB" && ! grep -qE 'PANIC|FAILED' "$T13_LB" &&
   [ "$(grep -c '^home: ' "$T13_LB")" -eq 2 ] &&
   grep -qxF "home: /home/user/Trash of 1.4 kept as a normal folder (it is not empty)" "$T13_LB" &&
   grep -qxF "home: /home/user and its 6 folders are already there; nothing made (D18: never recreated)" "$T13_LB" &&
   [ "$T13_UB" = "$(printf '%s\n' Desktop Documents Downloads Music Pictures Trash Videos)" ] &&
   [ "$T13_GOT" = "$T13_OLD" ] && t13_fsck b; then
    pass "[1.5] 1.4's visible Trash: a /home/user/Trash that holds a file stays as a normal folder (its home: line), the file unchanged (debugfs's SHA-256), the six home folders found; e2fsck -fn reports nothing"
else
    fail "[1.5] 1.4's non-empty Trash at the mount: $(grep -E '^home: ' "$T13_LB" | tr '\n' ' ')/user: $(tr '\n' ' ' <<< "$T13_UB")"
fi
echo "      [1.5] the S13 static section: $(( $(date +%s) - W13_T0 )) s (report only)"

section "[1.5] The v1.5 pointer set, This PC, box selection and the drag's marks against tests/pointer_ref.py and tests/desktop_ref.py, and their contrast check (stage 14b)"
# docs/plans/1.5.md, notes (11), (12), (14), (15); pointer_core.h, ui_files.h,
# ui_list.h and files_app.h's 1.5 stage 14b rules. The host tool
# build/pointerdump (kernel/display/pointer_core.c itself) prints every kind's
# sprite at the four scales (the busy pointer at its 8 frames) and the arrow
# as pointer_sprite_make makes it; tests/pointer_ref.py renders the same from
# the rules and pointer_core.c's table: one check per kind, and the arrow
# unchanged (its sprite at every scale, and its 18 rows byte for byte those
# of f21524a, the commit before this stage: their SHA-256 below). Then
# build/desktopdump draws files_thispc (Live: the memory card hovered, No disk
# in use), files_thispc_cd (Disk mode: the disk card selected, the CD drive),
# files_thispc_ro (read-only: a full disk's bar in text.muted, Open's
# tooltip), files_band and files_band_grid (the band and the rows or cells it
# selects), files_drag (two items dragged onto Work: the drop target and the
# badge) and storageicons (the four new colour icons at 16 and 48 dp on three
# surfaces); desktop_ref.py draws them from the same rules. Five modes, both
# pixel formats, every scale but 125 %; the colour pairs checked against the
# Design Guide's section 12 table (their own pairs file).
W14_T0=$(date +%s)
P14_OUT=$OUT/pointerdump.txt
rm -f "$P14_OUT"
"$OUT/pointerdump" > "$P14_OUT" 2>&1
P14_RC=$?
echo "      pointerdump exit $P14_RC, $(grep -c '^KIND ' "$P14_OUT") kind blocks, $(grep -c '^ARROW ' "$P14_OUT") arrow blocks"
P14_RES=$(python3 - "$P14_OUT" "$P14_RC" <<'PYEOF' 2>&1
import hashlib, re, sys
sys.path.insert(0, "tests")
import pointer_ref as P
lines = open(sys.argv[1], encoding="ascii").read().split("\n")
rc = int(sys.argv[2])
blocks, i = [], 0
while i < len(lines):
    m = re.match(r"^KIND (\S+) scale (\d+) frame (\d+) size (\d+)x(\d+) hot (\d+),(\d+)$", lines[i])
    a = re.match(r"^ARROW scale (\d+) size (\d+)x(\d+)$", lines[i])
    if m:
        name, s, f, w, h, hx, hy = m.group(1), *(int(m.group(k)) for k in range(2, 8))
        blocks.append(("kind", name, s, f, w, h, hx, hy, lines[i + 1:i + 1 + h]))
        i += 1 + h
    elif a:
        s, w, h = (int(a.group(k)) for k in range(1, 4))
        blocks.append(("arrow", "arrow", s, 0, w, h, 0, 0, lines[i + 1:i + 1 + h]))
        i += 1 + h
    else:
        i += 1
kinds = [k for k in P.read_kinds() if k != "arrow"]
for name in kinds:
    want = {(s, f) for s in (4, 5, 6, 8) for f in (range(8) if name == "busy" else [0])}
    got, bad = set(), []
    for b in blocks:
        if b[0] != "kind" or b[1] != name:
            continue
        _, _, s, f, w, h, hx, hy, rows = b
        rw, rh, rhx, rhy, rrows = P.kind_sprite(name, s, f)
        got.add((s, f))
        if (w, h, hx, hy) != (rw, rh, rhx, rhy) or rows != rrows:
            bad.append("scale %d frame %d" % (s, f))
    print("KIND %s %s %d blocks%s" % (name, "same" if got == want and not bad and rc == 0 else "DIFFERENT",
                                     len(got), (": " + ", ".join(bad)) if bad else ""))
arrow_ok = rc == 0
for s in (4, 5, 6, 8):
    w, h, rows = P.sprite(s)
    ab = [b for b in blocks if b[0] == "arrow" and b[2] == s]
    kb = [b for b in blocks if b[0] == "kind" and b[1] == "arrow" and b[2] == s]
    if len(ab) != 1 or len(kb) != 1 or (ab[0][4], ab[0][5]) != (w, h) or ab[0][8] != rows or kb[0][8] != rows:
        arrow_ok = False
src = open("kernel/display/pointer_core.c", encoding="ascii").read()
arows = re.findall(r'"([^"]*)"', re.search(r"pointer_shape\[POINTER_DP_H\] = \{(.*?)\};", src, re.S).group(1))
digest = hashlib.sha256("\n".join(arows).encode()).hexdigest()
print("ARROW %s rows %s" % ("same" if arrow_ok else "DIFFERENT", digest))
PYEOF
)
printf '%s\n' "$P14_RES" | sed 's/^/      /'
for k in resize-ew resize-ns resize-nwse resize-nesw move ibeam hand busy drag-move drag-copy no-drop; do
    P14_N=4                             # the four scales; the busy pointer at each of its 8 frames
    [ "$k" = busy ] && P14_N=32
    if printf '%s\n' "$P14_RES" | grep -qx "KIND $k same $P14_N blocks"; then
        pass "[1.5] the pointer $k: the kernel's sprite at 100, 125, 150 and 200 %$([ "$k" = busy ] && echo ', each of its 8 frames,') with its size and hot spot equals tests/pointer_ref.py's rendering of pointer_core.c's rules, cell for cell"
    else
        fail "[1.5] the pointer $k: $(printf '%s\n' "$P14_RES" | grep -E "^KIND $k " || echo 'no block')"
    fi
done
if printf '%s\n' "$P14_RES" | grep -qx "ARROW same rows da738574064c122450a86d28efd94fb9d8e78eb0026900d9715198ae88088118"; then
    pass "[1.5] the arrow unchanged: pointer_sprite_kind's arrow and pointer_sprite_make's equal tests/pointer_ref.py's 1.2 rendering at every scale, and its 18 rows are byte for byte those of f21524a (SHA-256 da738574...)"
else
    fail "[1.5] the arrow changed: $(printf '%s\n' "$P14_RES" | grep -E '^ARROW ' || echo 'no ARROW line')"
fi
PAIRS14=$OUT/desktop-pairs-files14.txt
rm -f "$PAIRS14"
desktop14_static() {   # desktop14_static <W> <H> <bytes per pixel> <scene>
    local a=$OUT/desktop-c-$1x$2-$4.ppm b=$OUT/desktop-py-$1x$2-$4.ppm t0 n what
    rm -f "$a" "$b"
    DESKTOP_PAIRS=$PAIRS14 "$OUT/desktopdump" "$1" "$2" "$3" "$4" "$a" 2>&1 | sed 's/^/      /'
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
        files_thispc) what="This PC in Live mode (the memory card hovered with its figures in text, No disk in use)" ;;
        files_thispc_cd) what="This PC in Disk mode (the disk card selected, the CD drive's card)" ;;
        files_thispc_ro) what="This PC with a read-only full disk (its bar in text.muted, Open's tooltip)" ;;
        files_band) what="box selection in the list (the band and the three rows it selects)" ;;
        files_band_grid) what="box selection in the grid (the band and the cells it selects)" ;;
        files_drag) what="a drag (the drop target row and the badge '2 items')" ;;
        *) what="the four storage colour icons at 16 and 48 dp on three surfaces" ;;
    esac
    if [ "$n" = same ]; then
        pass "[1.5] the scene $4 at $1x$2x$(($3 * 8)): $what equals tests/desktop_ref.py's rendering pixel for pixel"
    else
        fail "[1.5] the $4 scene at $1x$2x$(($3 * 8)): $n"
    fi
}
for mode in "800 600 4" "1024 768 4" "1280 800 3" "1920 1080 4" "2560 1440 4"; do
    for scene in files_thispc files_thispc_cd files_thispc_ro files_band files_band_grid files_drag storageicons; do
        # shellcheck disable=SC2086
        desktop14_static $mode $scene
    done
done
CONTRAST14=$(python3 "$DREF" --contrast "$PAIRS14" 2>&1)
printf '%s\n' "$CONTRAST14" | sed 's/^/      /'
if [ "$(printf '%s\n' "$CONTRAST14" | tail -n 1)" = "CONTRAST result: PASS" ] &&
   printf '%s\n' "$CONTRAST14" | grep -qE '^CONTRAST tables: .*; [1-9][0-9]* distinct pairs from 7 scenes \(files_band files_band_grid files_drag files_thispc files_thispc_cd files_thispc_ro storageicons\)$' &&
   printf '%s\n' "$CONTRAST14" | grep -qE '^CONTRAST carried pass carried-bar ' &&
   printf '%s\n' "$CONTRAST14" | grep -qE '^CONTRAST carried pass carried-pointer '; then
    pass "[1.5] contrast: every colour pair This PC, the band, the drop target, the badge and the storage icons draw (five modes) is a row of the Design Guide's section 12 table with a passing ratio, recomputed from tokens.h; the selected card carried by its accent edge, the hovered card and the drop target by the pointer"
else
    fail "[1.5] contrast: a colour pair of the S14 scenes is not in the Design Guide's section 12 table, does not pass, or a carried fill lacks its mark (see the CONTRAST lines)"
fi
echo "      [1.5] the S14 static section: $(( $(date +%s) - W14_T0 )) s (report only)"

section "[1.5] The right-click menus, the This PC tree and a card's Properties against tests/desktop_ref.py, and their contrast check (stage 15c)"
# docs/plans/1.5.md, note (17)(b). build/desktopdump draws, with
# desktop_ref.py drawing the same from the rules: files_tree (This PC in
# Disk mode, the tree unfolded: Memory, madire-test and CD drive, 24 dp
# rows under This PC, the chevron down; the Files window 720 x 552 dp),
# files_cardpanel (the disk card's Properties: its colour icon, Name, Type,
# Mounted at, Used, Free, Total, its bar and Close) and, over the taskbar
# (09:41), the new menus: rmenu_win (the window menu, the ring on Minimise),
# rmenu_winmax (a maximised window's: Restore, Minimise, Close; Minimise
# selected), rmenu_taskmin (a minimised window's taskbar button menu,
# Close selected; 1.5 stage 15f (CHANGED): and Pin to taskbar with the pin
# icon, 264x170 dp), rmenu_taskbar (the empty taskbar's: Restore all
# greyed), rmenu_pccard (a This PC card's: Open, Properties selected) and
# rmenu_loc (a sidebar place's: Open, Properties). Five modes, both pixel
# formats; the colour pairs checked against the Design Guide's section 12
# table (their own pairs file).
W15C_T0=$(date +%s)
PAIRS15C=$OUT/desktop-pairs-rmenus15c.txt
rm -f "$PAIRS15C"
desktop15c_static() {   # desktop15c_static <W> <H> <bytes per pixel> <scene>
    local a=$OUT/desktop-c-$1x$2-$4.ppm b=$OUT/desktop-py-$1x$2-$4.ppm t0 n what
    rm -f "$a" "$b"
    DESKTOP_PAIRS=$PAIRS15C "$OUT/desktopdump" "$1" "$2" "$3" "$4" "$a" 2>&1 | sed 's/^/      /'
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
        files_tree) what="the This PC tree unfolded (Memory, madire-test and CD drive in 24 dp rows under This PC, the chevron down, inside the sidebar; the window 720x552 dp)" ;;
        files_cardpanel) what="a This PC card's Properties (the disk's colour icon, Name, Type, Mounted at, Used, Free, Total, its bar and Close)" ;;
        rmenu_win) what="the window menu (Minimise, Maximise, Close with their shortcuts; the ring on Minimise)" ;;
        rmenu_winmax) what="a maximised window's menu (Restore, Minimise, Close; Minimise selected)" ;;
        rmenu_taskmin) what="a minimised window's taskbar button menu (Restore, Maximise, Close, Pin to taskbar with the pin icon; Close selected)" ;;
        rmenu_taskbar) what="the empty taskbar's menu (Show the desktop, Minimise all, Restore all greyed)" ;;
        rmenu_pccard) what="a This PC card's menu (Open, Copy as path, Properties selected)" ;;
        *) what="a sidebar place's menu (Open, Copy as path, Properties)" ;;
    esac
    if [ "$n" = same ]; then
        pass "[1.5] the scene $4 at $1x$2x$(($3 * 8)): $what equals tests/desktop_ref.py's rendering pixel for pixel"
    else
        fail "[1.5] the $4 scene at $1x$2x$(($3 * 8)): $n"
    fi
}
for mode in "800 600 4" "1024 768 4" "1280 800 3" "1920 1080 4" "2560 1440 4"; do
    for scene in files_tree files_cardpanel rmenu_win rmenu_winmax rmenu_taskmin rmenu_taskbar rmenu_pccard rmenu_loc; do
        # shellcheck disable=SC2086
        desktop15c_static $mode $scene
    done
done
CONTRAST15C=$(python3 "$DREF" --contrast "$PAIRS15C" 2>&1)
printf '%s\n' "$CONTRAST15C" | sed 's/^/      /'
if [ "$(printf '%s\n' "$CONTRAST15C" | tail -n 1)" = "CONTRAST result: PASS" ] &&
   printf '%s\n' "$CONTRAST15C" | grep -qE '^CONTRAST tables: .*; [1-9][0-9]* distinct pairs from 8 scenes \(files_cardpanel files_tree rmenu_loc rmenu_pccard rmenu_taskbar rmenu_taskmin rmenu_win rmenu_winmax\)$'; then
    pass "[1.5] contrast: every colour pair the new menus (their rows, shortcuts, greyed rows, selection and ring), the This PC tree (its 24 dp rows' names and icons) and a card's Properties draw (five modes) is a row of the Design Guide's section 12 table with a passing ratio, recomputed from tokens.h"
else
    fail "[1.5] contrast: a colour pair of the S15c scenes is not in the Design Guide's section 12 table, does not pass, or a carried fill lacks its mark (see the CONTRAST lines)"
fi
echo "      [1.5] the S15c static section: $(( $(date +%s) - W15C_T0 )) s (report only)"

section "[1.5] The text selections and the text menus against tests/desktop_ref.py, and their contrast check (stage 15d)"
# docs/plans/1.5.md, note (17)(c). build/desktopdump draws, with
# desktop_ref.py drawing the same from the rules: textfield_sel (eight
# fields with a part selected: the start, the end, the middle, the middle
# chosen backwards and unfocused, a long name scrolled with the selection
# before and past what is shown, the whole text, a narrow field),
# viewer_sel (the Text Viewer, bytes 30 to 170 selected across a tab and a
# wrapped line), console_sel (the Console window, cells 85 to 1289 in
# reversed colours) and, over the taskbar (09:41), the new menus:
# rmenu_pathbar (a path bar part's: Open, Copy address selected,
# Properties), rmenu_field (a text field's by the keyboard: Cut, Copy with
# the ring, Paste greyed, Delete, Select all), rmenu_console (the Console
# window's: Copy, Paste selected, Select all) and rmenu_viewer (the Text
# Viewer's: Copy greyed, Select all selected). Five modes, both pixel
# formats; the colour pairs of every scene but console_sel (the Console
# keeps 1.2's VGA palette, which the Design Guide's table does not cover)
# checked against the Design Guide's section 12 table (their own pairs
# file).
W15D_T0=$(date +%s)
PAIRS15D=$OUT/desktop-pairs-text15d.txt
rm -f "$PAIRS15D"
desktop15d_static() {   # desktop15d_static <W> <H> <bytes per pixel> <scene>
    local a=$OUT/desktop-c-$1x$2-$4.ppm b=$OUT/desktop-py-$1x$2-$4.ppm t0 n what
    rm -f "$a" "$b"
    if [ "$4" = console_sel ]; then     # no pairs file: the VGA palette is not the Design Guide's
        env -u DESKTOP_PAIRS "$OUT/desktopdump" "$1" "$2" "$3" "$4" "$a" 2>&1 | sed 's/^/      /'
    else
        DESKTOP_PAIRS=$PAIRS15D "$OUT/desktopdump" "$1" "$2" "$3" "$4" "$a" 2>&1 | sed 's/^/      /'
    fi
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
        textfield_sel) what="eight text fields with a part selected (start, end, middle, backwards unfocused, scrolled before and past what is shown, the whole text, a narrow field: the selected bytes on accent, no cursor)" ;;
        viewer_sel) what="the Text Viewer with bytes 30-170 selected (across a tab and a wrapped line: their columns on accent, their characters in text.on.accent)" ;;
        console_sel) what="the Console window with cells 85-1289 selected (reversed colours, no cursor in them)" ;;
        rmenu_pathbar) what="a path bar part's menu (Open, Copy address selected, Properties)" ;;
        rmenu_field) what="a text field's menu by the keyboard (Cut, Copy with the ring, Paste greyed, Delete, Select all, with their shortcuts)" ;;
        rmenu_console) what="the Console window's menu (Copy Ctrl+Shift+C, Paste Ctrl+Shift+V selected, Select all)" ;;
        *) what="the Text Viewer's menu (Copy greyed, Select all selected, Ctrl+C and Ctrl+A)" ;;
    esac
    if [ "$n" = same ]; then
        pass "[1.5] the scene $4 at $1x$2x$(($3 * 8)): $what equals tests/desktop_ref.py's rendering pixel for pixel"
    else
        fail "[1.5] the $4 scene at $1x$2x$(($3 * 8)): $n"
    fi
}
for mode in "800 600 4" "1024 768 4" "1280 800 3" "1920 1080 4" "2560 1440 4"; do
    for scene in textfield_sel viewer_sel console_sel rmenu_pathbar rmenu_field rmenu_console rmenu_viewer; do
        # shellcheck disable=SC2086
        desktop15d_static $mode $scene
    done
done
CONTRAST15D=$(python3 "$DREF" --contrast "$PAIRS15D" 2>&1)
printf '%s\n' "$CONTRAST15D" | sed 's/^/      /'
if [ "$(printf '%s\n' "$CONTRAST15D" | tail -n 1)" = "CONTRAST result: PASS" ] &&
   printf '%s\n' "$CONTRAST15D" | grep -qE '^CONTRAST tables: .*; [1-9][0-9]* distinct pairs from 6 scenes \(rmenu_console rmenu_field rmenu_pathbar rmenu_viewer textfield_sel viewer_sel\)$'; then
    pass "[1.5] contrast: every colour pair the text selections (a field's and the Text Viewer's) and the text menus (their rows, shortcuts, greyed rows, selection and ring) draw (five modes) is a row of the Design Guide's section 12 table with a passing ratio, recomputed from tokens.h"
else
    fail "[1.5] contrast: a colour pair of the S15d scenes is not in the Design Guide's section 12 table, does not pass, or a carried fill lacks its mark (see the CONTRAST lines)"
fi
echo "      [1.5] the S15d static section: $(( $(date +%s) - W15D_T0 )) s (report only)"

section "[1.5] The M panel with pins against tests/desktop_ref.py, and its contrast check (stage 15e)"
# docs/plans/1.5.md, note (17)(d). build/desktopdump draws, with
# desktop_ref.py drawing the same from the rules, over the taskbar (09:41,
# the M button open), the M panel with six pins (two home folders'
# emblems, a folder, a text file, a long name cut with "...", a link):
# nine tiles in two rows, Power... at the bottom right: panel_pins (as the
# mouse opens it, no tile selected), panel_hover (a pin on hover),
# panel_power (Power... with the ring) and panel_tilemenu (a pinned tile's
# menu over the panel at its tile's centre: Open, Copy as path on hover,
# Unpin from M panel; 1.5 stage 15f (CHANGED): Unpin with the crossed pin,
# and Pin to taskbar with the pin, 264x161 dp); and panel_ring, the panel full (32 pins, 35 tiles
# in 6 rows), the ring on the last tile, shown on its page: page 2 of 2
# with the page dots in every mode (3 rows, 18 tiles a page, at 800x600;
# 5 rows, 30 a page, in the others) (the owner's decision,
# 2026-12-07: 640 x 720 dp, as tall as fits). Five modes, both pixel
# formats; their colour pairs checked against the Design Guide's section
# 12 table (their own pairs file).
W15E_T0=$(date +%s)
PAIRS15E=$OUT/desktop-pairs-panel15e.txt
rm -f "$PAIRS15E"
desktop15e_static() {   # desktop15e_static <W> <H> <bytes per pixel> <scene>
    local a=$OUT/desktop-c-$1x$2-$4.ppm b=$OUT/desktop-py-$1x$2-$4.ppm t0 n what
    rm -f "$a" "$b"
    DESKTOP_PAIRS=$PAIRS15E "$OUT/desktopdump" "$1" "$2" "$3" "$4" "$a" 2>&1 | sed 's/^/      /'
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
        panel_pins) what="the M panel with six pins (nine tiles in two rows: the apps, two home emblems, a folder, a text file, a long name cut with \"...\", a link; Power... at the bottom right), as the mouse opens it" ;;
        panel_hover) what="the M panel with a pin on hover (its fill and accent bar)" ;;
        panel_ring) what="the M panel full (35 tiles) with the last tile selected by the keyboard (the ring), on its page with the page dots (no tile cut)" ;;
        panel_power) what="the M panel with Power... selected by the keyboard (its fill, bar and ring)" ;;
        *) what="a pinned tile's menu (Open, Copy as path on hover, Unpin from M panel with the crossed pin, Pin to taskbar with the pin) over the M panel, the tile selected" ;;
    esac
    if [ "$n" = same ]; then
        pass "[1.5] the scene $4 at $1x$2x$(($3 * 8)): $what equals tests/desktop_ref.py's rendering pixel for pixel"
    else
        fail "[1.5] the $4 scene at $1x$2x$(($3 * 8)): $n"
    fi
}
for mode in "800 600 4" "1024 768 4" "1280 800 3" "1920 1080 4" "2560 1440 4"; do
    for scene in panel_pins panel_hover panel_ring panel_power panel_tilemenu; do
        # shellcheck disable=SC2086
        desktop15e_static $mode $scene
    done
done
CONTRAST15E=$(python3 "$DREF" --contrast "$PAIRS15E" 2>&1)
printf '%s\n' "$CONTRAST15E" | sed 's/^/      /'
if [ "$(printf '%s\n' "$CONTRAST15E" | tail -n 1)" = "CONTRAST result: PASS" ] &&
   printf '%s\n' "$CONTRAST15E" | grep -qE '^CONTRAST tables: .*; [1-9][0-9]* distinct pairs from 5 scenes \(panel_hover panel_pins panel_power panel_ring panel_tilemenu\)$'; then
    pass "[1.5] contrast: every colour pair the M panel draws with pins (its tiles' labels, the selected tile's fill, bar and ring, Power..., a pinned tile's menu over it; five modes) is a row of the Design Guide's section 12 table with a passing ratio, recomputed from tokens.h"
else
    fail "[1.5] contrast: a colour pair of the S15e panel scenes is not in the Design Guide's section 12 table, does not pass, or a carried fill lacks its mark (see the CONTRAST lines)"
fi
echo "      [1.5] the S15e static section: $(( $(date +%s) - W15E_T0 )) s (report only)"

section "[1.5] Taskbar pins, the tooltip, the taskbar's keyboard focus and the taskbar button menus against tests/desktop_ref.py, and their contrast check (stage 15f)"
# docs/plans/1.5.md, note (17)(e), with the owner's decisions of
# 2026-12-07 (every button icon-only, 40 dp wide, 4 dp apart from (44,
# 729) at 1024x768, the pins first; a pinned item's open window a 2 dp
# accent line under its icon, 16 dp, 24 dp focused; the title in a tooltip
# 28 dp tall, 8 dp above the taskbar, cut with "..." to 320 dp).
# build/desktopdump draws, with desktop_ref.py drawing the same from the
# rules, over the taskbar (09:41): taskpins (four pins: Files, Documents,
# notes.txt, Console; Files' window on its pin, focused; Console's on its
# pin, minimised; About and a long title after them; Documents on hover,
# notes.txt pressed), tasktip (the pointer resting on the long title's
# button: its tooltip, the title cut with "..."), taskfocus (Super+T and
# Right twice: the ring and the tooltip on notes.txt's pin), rmenu_taskbtn
# (a shown window's button menu: Minimise, Maximise, Close, Pin to taskbar
# with its pin icon; Pin to taskbar selected) and rmenu_taskpin (a pin's
# menu: Open, Unpin from taskbar with the crossed pin; Unpin selected).
# Five modes, both pixel formats; their colour pairs checked against the
# Design Guide's section 12 table (their own pairs file).
W15F_T0=$(date +%s)
PAIRS15F=$OUT/desktop-pairs-taskbar15f.txt
rm -f "$PAIRS15F"
desktop15f_static() {   # desktop15f_static <W> <H> <bytes per pixel> <scene>
    local a=$OUT/desktop-c-$1x$2-$4.ppm b=$OUT/desktop-py-$1x$2-$4.ppm t0 n what
    rm -f "$a" "$b"
    DESKTOP_PAIRS=$PAIRS15F "$OUT/desktopdump" "$1" "$2" "$3" "$4" "$a" 2>&1 | sed 's/^/      /'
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
        taskpins) what="the taskbar with four pins and two windows after them (icon-only buttons; a pinned window's accent line, the focused one's plate and longer line, a minimised one's short line; a pin on hover, a pin pressed)" ;;
        tasktip) what="the taskbar with the pointer resting on a window's button: its tooltip over the button, the long title cut with \"...\"" ;;
        taskfocus) what="the taskbar with the keyboard focus (Super+T, Right twice): the ring and the tooltip on the third pin" ;;
        rmenu_taskbtn) what="a shown window's taskbar button menu (Minimise, Maximise, Close, Pin to taskbar with the pin icon; Pin to taskbar selected)" ;;
        *) what="a taskbar pin's menu (Open, Unpin from taskbar with the crossed pin icon; Unpin selected)" ;;
    esac
    if [ "$n" = same ]; then
        pass "[1.5] the scene $4 at $1x$2x$(($3 * 8)): $what equals tests/desktop_ref.py's rendering pixel for pixel"
    else
        fail "[1.5] the $4 scene at $1x$2x$(($3 * 8)): $n"
    fi
}
for mode in "800 600 4" "1024 768 4" "1280 800 3" "1920 1080 4" "2560 1440 4"; do
    for scene in taskpins tasktip taskfocus rmenu_taskbtn rmenu_taskpin; do
        # shellcheck disable=SC2086
        desktop15f_static $mode $scene
    done
done
CONTRAST15F=$(python3 "$DREF" --contrast "$PAIRS15F" 2>&1)
printf '%s\n' "$CONTRAST15F" | sed 's/^/      /'
if [ "$(printf '%s\n' "$CONTRAST15F" | tail -n 1)" = "CONTRAST result: PASS" ] &&
   printf '%s\n' "$CONTRAST15F" | grep -qE '^CONTRAST tables: .*; [1-9][0-9]* distinct pairs from 5 scenes \(rmenu_taskbtn rmenu_taskpin taskfocus taskpins tasktip\)$'; then
    pass "[1.5] contrast: every colour pair the taskbar's pins, its tooltip, its keyboard focus and the taskbar button menus draw (five modes) is a row of the Design Guide's section 12 table with a passing ratio, recomputed from tokens.h"
else
    fail "[1.5] contrast: a colour pair of the S15f taskbar scenes is not in the Design Guide's section 12 table, does not pass, or a carried fill lacks its mark (see the CONTRAST lines)"
fi
echo "      [1.5] the S15f static section: $(( $(date +%s) - W15F_T0 )) s (report only)"

# ---- 1.6a R1b: the references' cache of the shadow and the translucent fill ----

section "[1.6] R1b: tests/desktop_ref.py's stored shadows and translucent fills against a fresh rendering"
# 1.6a R1b (the owner's decision Q5, 18 Dec 2026): desktop_ref.py keeps the
# results of its shadow and fill_alpha rules on disk (MADIRE_REF_CACHE), each
# under the SHA-256 of the rule's code, its arguments and the pixels under
# it, so a scene drawn again reads them instead of running the rule. Each of
# three scenes (an About window pair at 1024x768 and at 1920x1080, the
# taskbar at 1280x800) is drawn twice with the cache (the first draw stores
# any result still missing; the second must take every one from the store:
# REF MEMO hits >= 1, stored 0) and once with the cache off
# (MADIRE_REF_NOMEMO=1: every rule run afresh); the second and the fresh
# rendering must be the same bytes. A stored result that differed from its
# rule's (T2: an entry altered, its own SHA-256 recomputed) fails here.
R1B_T0=$(date +%s)
R1B_LOG=$OUT/r1b-memo.txt
: > "$R1B_LOG"
r1b_sha() {   # r1b_sha <file>: its SHA-256's first 16 hex digits, or "none"
    if [ -s "$1" ]; then sha256sum < "$1" | cut -c1-16; else echo none; fi
}
while IFS= read -r r1b_sc; do
    # shellcheck disable=SC2086
    set -- $r1b_sc
    rm -f "$OUT/r1b-c1.ppm" "$OUT/r1b-c2.ppm" "$OUT/r1b-f.ppm"
    MADIRE_REF_MEMO_REPORT=1 python3 "$DREF" "$1" "$2" "$3" "$OUT/r1b-c1.ppm" > /dev/null 2>&1
    r1b_warm=$(MADIRE_REF_MEMO_REPORT=1 python3 "$DREF" "$1" "$2" "$3" "$OUT/r1b-c2.ppm" 2>&1 | grep -E '^REF MEMO ')
    MADIRE_REF_NOMEMO=1 python3 "$DREF" "$1" "$2" "$3" "$OUT/r1b-f.ppm" > /dev/null 2>&1
    echo "R1B MEMO $3 $1x$2: ${r1b_warm:-REF MEMO none} cached=$(r1b_sha "$OUT/r1b-c2.ppm") fresh=$(r1b_sha "$OUT/r1b-f.ppm")" >> "$R1B_LOG"
done < <(printf '%s\n' "1024 768 windows_hover" "1920 1080 windows_pressed" "1280 800 taskbar")
sed 's/^/      /' "$R1B_LOG"
R1B_OK=$(grep -cE '^R1B MEMO [a-z_]+ [0-9]+x[0-9]+: REF MEMO hits=[1-9][0-9]* stored=0 cached=([0-9a-f]{16}) fresh=\1$' "$R1B_LOG")
if [ "$R1B_OK" -eq 3 ] && [ "$(grep -c . "$R1B_LOG")" -eq 3 ]; then
    pass "[1.6] R1b: the reference cache gives the fresh rendering: 3 scenes (windows_hover 1024x768, windows_pressed 1920x1080, taskbar 1280x800) drawn with every shadow and translucent fill of 4096 pixels or more taken from the store equal the same scenes drawn with the cache off, byte for byte"
else
    fail "[1.6] R1b: the reference cache: $R1B_OK of 3 scenes drawn from the store equal their fresh rendering ($(grep -vE 'hits=[1-9][0-9]* stored=0 cached=([0-9a-f]{16}) fresh=\1$' "$R1B_LOG" | head -n 3 | tr '\n' ' '))"
fi
echo "      [1.6] the R1b static section: $(( $(date +%s) - R1B_T0 )) s (report only)"

# ---- 1.6a R2: the interface font (Inter) and its boot module ----

section "[1.6] R2: the interface font (Inter) and its boot module"
# 1.6a R2 (the owner's GO, 19 Dec 2026; the pre-code report's section 11,
# S1-S11): the pinned sources (Inter 4.1, stb_truetype v1.28), the module
# regenerated byte for byte, its faces, no stb_truetype in the kernel, the
# ISO's copies, limine.conf's entries, the text sampler (every face, both
# text colours, a cut text, kerned pairs) drawn by the kernel's code
# (build/desktopdump) against tests/desktop_ref.py with the module and
# without it, the kernel's reader refusing five crafted modules, and the
# solid text colours present among the sampler's pixels. The hashes are
# written here, not read from the repository's SHA256SUMS.
R2_T0=$(date +%s)
R2_FONT=$OUT/madire-ui.font
R2_PIN=7839fc8a629ba1fef9ba93ee70331433d158fae6b2824de634487b1e09edc9bc
# S1: Inter 4.1's four TTF files and its OFL.txt.
R2_IPIN="Inter-Light.ttf 164414f0aacbe98a7e64addc43f7b3bfd2e32f7b90e101feeab227f14c371bda
Inter-Regular.ttf 40d692fce188e4471e2b3cba937be967878f631ad3ebbbdcd587687c7ebe0c82
Inter-Medium.ttf 97ad806f526e41546d46365bb3a393145f75b7b1568913db74549ad8b8dba872
Inter-SemiBold.ttf 78a843fade9d4612a5567302fb595b56976eb5fcebf4fea5a5912d638bafcde3
OFL.txt 262481e844521b326f5ecd053e59b98c8b2da78c8ee1bdbb6e8174305e54935a"
R2_BAD=""
while read -r f want; do
    got=$(sha256sum < "$REPO/third_party/inter/$f" 2>/dev/null | cut -d' ' -f1)
    echo "      third_party/inter/$f: ${got:-missing}"
    [ "$got" = "$want" ] || R2_BAD="$R2_BAD $f"
done <<< "$R2_IPIN"
if [ -z "$R2_BAD" ]; then pass "[1.6] R2: third_party/inter: the 4 TTF files and OFL.txt have their pinned SHA-256 (Inter 4.1)"
else fail "[1.6] R2: third_party/inter: not the pinned file:$R2_BAD"; fi
# S2: stb_truetype v1.28 (commit 9f755b6) and its licence.
got=$(sha256sum < "$REPO/third_party/stb_truetype/stb_truetype.h" 2>/dev/null | cut -d' ' -f1)
echo "      third_party/stb_truetype/stb_truetype.h: ${got:-missing}; LICENSE: $(wc -c < "$REPO/third_party/stb_truetype/LICENSE" 2>/dev/null || echo missing) bytes"
if [ "$got" = 428cfe93520f2aed5e413a220b0db5bba5b17e2ebe5a64e4a8efa9eeeb67ec5f ] && grep -q 'MIT License' "$REPO/third_party/stb_truetype/LICENSE" 2>/dev/null; then
    pass "[1.6] R2: third_party/stb_truetype: stb_truetype.h has its pinned SHA-256 (v1.28, commit 9f755b6) and LICENSE holds the MIT licence"
else
    fail "[1.6] R2: third_party/stb_truetype: stb_truetype.h ${got:-missing}, or LICENSE without the MIT licence"
fi
# S3: the build tool run again into a new file: byte for byte the build's
# module, and the pinned SHA-256.
rm -f "$OUT/uifont-regen.font"
"$OUT/uifont/make-uifont" "$REPO/third_party/inter" "$OUT/uifont-regen.font" 2>&1 | sed 's/^/      /'
got=$(sha256sum < "$OUT/uifont-regen.font" 2>/dev/null | cut -d' ' -f1)
echo "      madire-ui.font: build $(sha256sum < "$R2_FONT" 2>/dev/null | cut -c1-16), again ${got:-missing}"
if [ "$got" = "$R2_PIN" ] && cmp -s "$OUT/uifont-regen.font" "$R2_FONT"; then
    pass "[1.6] R2: scripts/make-uifont.c regenerates madire-ui.font byte for byte (SHA-256 7839fc8a...09edc9bc, pinned)"
else
    fail "[1.6] R2: madire-ui.font not regenerated byte for byte (${got:-none made})"
fi
# S4: the module's faces: 28 records (7 faces x 4 scales); every 13 px
# face's line height is the console font's cell height of its scale; at
# 100 % every 12-13 px face has at least 25 % of its ink pixels (bytes
# 0x21-0x7E) at full coverage (level 15; the x1.35 curve's effect).
R2_S4=$(python3 - "$R2_FONT" <<'EOF' 2>&1
import struct, sys
m = open(sys.argv[1], "rb").read()
faces, foff, data = struct.unpack_from("<H", m, 24)[0], struct.unpack_from("<I", m, 36)[0], struct.unpack_from("<I", m, 48)[0]
bad, lh = [], {}
for i in range(faces):
    rec = foff + 32 * i
    size, weight, scale, count = struct.unpack_from("<HHHH", m, rec)
    h = struct.unpack_from("<H", m, rec + 12)[0]
    moff, goff = struct.unpack_from("<II", m, rec + 24)
    if size == 13:
        lh.setdefault(weight, {})[scale] = h
    if size in (12, 13) and scale == 100:
        ink = full = 0
        for b in range(0x21, 0x7F):
            adv, w, gh, xo, yo, _, off = struct.unpack_from("<HBBbbHI", m, goff + 12 * m[moff + b])
            for r in range(gh):
                for c in range(w):
                    q = m[data + off + r * ((w + 1) // 2) + c // 2] >> (0 if c & 1 else 4) & 15
                    ink += q > 0
                    full += q == 15
        share = 100.0 * full / max(ink, 1)
        print("%d/%d: %.1f %% of %d ink pixels at level 15" % (size, weight, share, ink))
        if share < 25.0:
            bad.append("%d/%d %.1f %%" % (size, weight, share))
for w in sorted(lh):
    print("13/%d line heights: %s" % (w, ", ".join("%d %%: %d" % (s, lh[w][s]) for s in sorted(lh[w]))))
    if [lh[w].get(s) for s in (100, 125, 150, 200)] != [16, 20, 24, 32]:
        bad.append("13/%d line heights" % w)
if faces != 28 or sorted(lh) != [400, 500, 600]:
    bad.append("%d face records, 13 px weights %s" % (faces, sorted(lh)))
print("S4 " + ("PASS" if not bad else "BAD: " + "; ".join(bad)))
EOF
)
echo "${R2_S4}" | sed 's/^/      /'
if [ "$(echo "$R2_S4" | tail -n 1)" = "S4 PASS" ]; then
    pass "[1.6] R2: madire-ui.font holds 28 face records; the 13 px faces' line heights are 16, 20, 24 and 32 px (the console font's cells); every 12-13 px face at 100 % has at least 25 % of its ink at full coverage"
else
    fail "[1.6] R2: madire-ui.font's faces: $(echo "$R2_S4" | tail -n 1)"
fi
# S5: stb_truetype is a build tool only (C7.2): no stbtt_ name in
# madire.elf or in any kernel object, and no kernel source includes it.
R2_STB=$( { grep -l 'stbtt_' "$OUT/madire.elf" "$KERNEL" 2>/dev/null; find "$OUT/kernel" -name '*.o' -exec grep -l 'stbtt_' {} + 2>/dev/null;
            grep -rlE '#[[:space:]]*include[[:space:]]*"[^"]*stb_truetype' "$REPO/kernel" 2>/dev/null; } | sed "s|^$REPO/||; s|^$OUT/|build/|")
R2_OBJS=$(find "$OUT/kernel" -name '*.o' 2>/dev/null | wc -l)
echo "      $R2_OBJS kernel objects searched; found in: ${R2_STB:-nothing}"
if [ -s "$OUT/madire.elf" ] && [ -s "$KERNEL" ] && [ "$R2_OBJS" -gt 50 ] && [ -z "$R2_STB" ]; then
    pass "[1.6] R2: no stb_truetype in the kernel: no 'stbtt_' in madire.elf, madire.kernel or any of its $R2_OBJS objects, and no kernel source includes stb_truetype.h"
else
    fail "[1.6] R2: stb_truetype in the kernel, or nothing searched ($R2_OBJS objects): ${R2_STB//$'\n'/ }"
fi
# S6: the ISO's module and OFL.txt.
rm -rf "$OUT/iso-r2" && mkdir -p "$OUT/iso-r2"
xorriso -osirrox on -indev "$ISO" -extract /boot/madire-ui.font "$OUT/iso-r2/madire-ui.font" >/dev/null 2>&1
xorriso -osirrox on -indev "$ISO" -extract /third_party/inter/OFL.txt "$OUT/iso-r2/OFL.txt" >/dev/null 2>&1
echo "      /boot/madire-ui.font: $(sha256sum < "$OUT/iso-r2/madire-ui.font" 2>/dev/null | cut -c1-16); /third_party/inter/OFL.txt: $(sha256sum < "$OUT/iso-r2/OFL.txt" 2>/dev/null | cut -c1-16)"
if [ -s "$OUT/iso-r2/madire-ui.font" ] && cmp -s "$OUT/iso-r2/madire-ui.font" "$R2_FONT" && cmp -s "$OUT/iso-r2/OFL.txt" "$REPO/third_party/inter/OFL.txt"; then
    pass "[1.6] R2: ISO: /boot/madire-ui.font is byte-identical to the build's and /third_party/inter/OFL.txt to the repository's"
else
    fail "[1.6] R2: ISO: /boot/madire-ui.font or /third_party/inter/OFL.txt missing or different"
fi
# S7: limine.conf: only the default (first) entry loads the module, named
# madire-ui.font; no Diagnostics entry loads it.
R2_CONF=$(awk '/^\// { e++ } /madire-ui\.font/ && !/^ *#/ { print e ":" $1 $2 }' "$OUT/limine.conf")
echo "      ${R2_CONF//$'\n'/; }"
if [ "$R2_CONF" = "1:module_path:boot():/boot/madire-ui.font"$'\n'"1:module_string:madire-ui.font" ]; then
    pass "[1.6] R2: limine.conf: the default entry loads /boot/madire-ui.font as module_string madire-ui.font, and no other entry loads it"
else
    fail "[1.6] R2: limine.conf: the module's lines are not the default entry's two (${R2_CONF//$'\n'/; })"
fi
# S8a-d, S9: the text sampler, the kernel's code against the model, with
# the module (S8, one check per scale) and without it (S9: the bitmap font
# of the scale for every face, as the kernel's fallback).
r2_same() {   # r2_same <a.ppm> <b.ppm>: "same" or why not
    if [ -s "$1" ] && cmp -s "$1" "$2"; then echo same
    elif [ -s "$1" ] && [ -s "$2" ]; then echo "different pixels"; else echo "no picture"; fi
}
R2_NOFONT=0
for r2_m in "1024 768 4 100" "1600 900 4 125" "1920 1080 3 150" "2560 1440 4 200"; do
    # shellcheck disable=SC2086
    set -- $r2_m
    a=$OUT/r2-sampler-c-$4.ppm b=$OUT/r2-sampler-py-$4.ppm
    rm -f "$a" "$b" "$OUT/r2-nofont-c.ppm" "$OUT/r2-nofont-py.ppm"
    r2_c=$(DESKTOP_FONT=$R2_FONT "$OUT/desktopdump" "$1" "$2" "$3" textsampler "$a" 2>&1)
    r2_p=$(DESKTOP_FONT=$R2_FONT python3 "$DREF" "$1" "$2" textsampler "$b" 2>&1)
    r2_n=$(r2_same "$a" "$b")
    echo "      $1x$2x$(($3 * 8)) ($4 %), the module: $r2_n; kernel: $r2_c; model: ${r2_p#*%, }"
    if [ "$r2_n" = same ] && [ "$r2_c" = "${r2_p#*%, }" ] && [ "${r2_c%%,*}" = "sampler: 7 interface faces" ]; then
        pass "[1.6] R2: the text sampler at $4 % ($1x$2x$(($3 * 8))): the kernel's text code with madire-ui.font's 7 faces equals tests/desktop_ref.py pixel for pixel"
    else
        fail "[1.6] R2: the text sampler at $4 % ($1x$2x$(($3 * 8))): $r2_n ($r2_c; $r2_p)"
    fi
    r2_c=$(DESKTOP_FONT= "$OUT/desktopdump" "$1" "$2" "$3" textsampler "$OUT/r2-nofont-c.ppm" 2>&1)
    r2_p=$(DESKTOP_FONT= python3 "$DREF" "$1" "$2" textsampler "$OUT/r2-nofont-py.ppm" 2>&1)
    r2_n=$(r2_same "$OUT/r2-nofont-c.ppm" "$OUT/r2-nofont-py.ppm")
    echo "      $1x$2x$(($3 * 8)) ($4 %), no module: $r2_n; kernel: $r2_c"
    [ "$r2_n" = same ] && [ "${r2_c%%,*}" = "sampler: 0 interface faces" ] && R2_NOFONT=$((R2_NOFONT + 1))
done
if [ "$R2_NOFONT" -eq 4 ]; then
    pass "[1.6] R2: the fallback: with no module the text sampler draws every face in the bitmap font of its scale, the kernel's code equal to tests/desktop_ref.py pixel for pixel at 100, 125, 150 and 200 %"
else
    fail "[1.6] R2: the fallback: $R2_NOFONT of 4 scales' sampler without the module equal the model's"
fi
# S10: the kernel's reader (uifont_check, through desktopdump) refuses five
# crafted modules, each with its reason.
R2_TOTAL=$(wc -c < "$R2_FONT")
R2_CHK=$(python3 - "$R2_FONT" "$OUT/r2-bad" <<'EOF' 2>&1
import struct, sys
m = open(sys.argv[1], "rb").read()
def put(name, b):
    open(sys.argv[2] + "-" + name + ".font", "wb").write(b)
put("magic", b"X" + m[1:])
put("version", m[:8] + struct.pack("<H", 2) + m[10:])
put("truncated", m[:len(m) - 4096])
put("flipped", m[:100000] + bytes([m[100000] ^ 1]) + m[100001:])
put("offset", m[:36] + struct.pack("<I", len(m)) + m[40:])
print("%08x" % struct.unpack_from("<I", m, 20)[0])
EOF
)
R2_OK=0
for r2_case in "magic|bad magic" "version|version 2.0 not supported" \
               "truncated|truncated: $((R2_TOTAL - 4096)) bytes, the header says $R2_TOTAL" \
               "flipped|checksum 0x[0-9a-f]{8}, expected 0x$R2_CHK" "offset|face table out of bounds"; do
    r2_f=$OUT/r2-bad-${r2_case%%|*}.font
    r2_out=$(DESKTOP_FONT=$r2_f "$OUT/desktopdump" 1024 768 4 textsampler "$OUT/r2-bad.ppm" 2>&1); r2_rc=$?
    echo "      ${r2_case%%|*} (exit $r2_rc): $r2_out"
    [ "$r2_rc" -eq 1 ] && echo "$r2_out" | grep -qxE "desktopdump: DESKTOP_FONT $r2_f refused \\(${r2_case#*|}\\)" && R2_OK=$((R2_OK + 1))
done
if [ "$R2_OK" -eq 5 ]; then
    pass "[1.6] R2: the kernel's reader refuses 5 crafted modules, each with its reason: bad magic, version 2.0, truncated by 4,096 bytes, one payload byte flipped (checksum), the face table's offset out of bounds"
else
    fail "[1.6] R2: the kernel's reader: $R2_OK of 5 crafted modules refused with their reason"
fi
# S11: the solid text colours appear among the sampler's pixels (level 15
# writes the exact token colour), in every scale's picture of S8.
R2_COL=$(python3 - "$REPO/kernel/display/tokens.h" "$OUT"/r2-sampler-c-100.ppm "$OUT"/r2-sampler-c-125.ppm "$OUT"/r2-sampler-c-150.ppm "$OUT"/r2-sampler-c-200.ppm <<'EOF' 2>&1
import re, sys
tok = dict(re.findall(r"#define (UI_TEXT|UI_TEXT_MUTED) +0x([0-9A-F]{6})u", open(sys.argv[1]).read()))
ok = 0
for path in sys.argv[2:]:
    d = open(path, "rb").read()
    head = d.split(b"\n", 3)
    pix = head[3] if len(head) == 4 else b""
    cnt = {}
    for k, v in tok.items():
        c = bytes.fromhex(v)
        cnt[k] = sum(1 for i in range(0, len(pix) - 2, 3) if pix[i:i + 3] == c)
    print("%s: %s" % (path.rsplit("/", 1)[-1], ", ".join("%s %d px" % kv for kv in sorted(cnt.items()))))
    ok += len(cnt) == 2 and min(cnt.values()) > 0
print("S11 %d" % ok)
EOF
)
echo "${R2_COL}" | sed 's/^/      /'
if [ "$(echo "$R2_COL" | tail -n 1)" = "S11 4" ]; then
    pass "[1.6] R2: the solid colours: text and text.muted appear exactly among the text sampler's pixels at 100, 125, 150 and 200 %"
else
    fail "[1.6] R2: the solid colours: $(echo "$R2_COL" | tail -n 1) of 4 sampler pictures hold both text colours exactly"
fi
echo "      [1.6] the R2 static section: $(( $(date +%s) - R2_T0 )) s (report only)"
