# Madire OS QEMU tests, part 10 (1.6a R3; docs/plans/1.6.md R-9 and the
# owner's decision on the R3 pre-code report, section 5: an eleventh job,
# restoring part 6's headroom). Sourced by tests/qemu-tests.sh (a full run,
# or --shard 10). Apart from this header, its first section was moved
# unchanged (A3) from part 6, where it was the first section: the Trash,
# Cut, Copy and Paste, the rename field's selection and the Files menus
# (1.5 stage 13); R3's changes to its steps and checks are marked
# "1.6a R3 (CHANGED". R3's new checks follow it. 1.6a R4 (docs/plans/1.6.md,
# R-14): part 3's userio section moved unchanged to the end. Each section
# boots or builds what it reads itself (no file or variable from another
# part).
# Part 9 is 1.6 stage 4b's (S4b).

section "[1.5] The Trash, Cut, Copy and Paste, the rename field's selection and the Files menus: Live boots E1-E3, links and the Trash on disk (boot F) (test=desktop, 1024x768x32; stage 13)"
# docs/plans/1.5.md, C5, C6, C6b, C6c (rule SL), notes (13) and (14) and the
# S13 decisions D1-D5, Q1-Q9 and the multi-select rules; files_app.h,
# ui_files.h, ui_menu.h, ui_textfield.h. Each boot as stage 12's (desktoplog,
# mouselog; tests/qmp_desktop.py follows every packet and key with
# tests/desktop_ref.py's model and draws the Files window from the kernel's
# "files:" lines; a Files menu's rows greyed or ticked come from its
# "opened" line, fmenu:). E1 (livehome): the rename field opens with the
# whole name selected, a typed character replaces it, Right ends it, Ctrl
# keys stay in the field; Paste greyed with an empty clipboard; Copy and
# Paste, the " 2" name, Cut and Paste (the clipboard emptied), Ctrl+A. E2:
# a selection of a folder and a file copied, cut and moved to the Trash
# (its folders made when first needed); the Trash view; Restore from its
# menu; Restore with "Keep both"; Restore all; Empty Trash cancelled, then
# done. E3: an item in /tmp deleted permanently after its question; Shift+
# Delete answered by the keyboard; Paste into itself refused; the item and
# empty-space menus (Copy, Paste), the Menu key and Shift+F10, Esc and a
# click outside; Properties of a folder. F: a marked read-write disk with a
# fast and a slow link (one to a folder outside /home/user), two planted
# .trashinfo files (a Path outside the home folder; a Path through the
# link) and a big file: the link moved to the Trash and restored as a
# link; the refused info file; the restore through a link refused; the
# slow link deleted permanently (its target unchanged); copying a link
# refused; a paste that fills the disk leaves no partial file; the info
# file Madire writes (cat); Empty Trash; sync; debugfs and e2fsck -fn.
F13_T0=$(date +%s)
F13_W=$OUT/files13
rm -rf "${F13_W:?}" && mkdir -p "$F13_W"
F13_DOC=/home/user/Documents
F13_E1=$OUT/serial-files13-e1.log
F13_E2=$OUT/serial-files13-e2.log
F13_E3=$OUT/serial-files13-e3.log
F13_F=$OUT/serial-files13-f.log
# f13_ws <n> <qmp_desktop output>: screen n equals the reference.
f13_ws() { grep -qE "^WSCREEN $1 size=1024x768 differ=0 " <<< "$2"; }
# f13_order <log> <line>...: the lines, each exactly, in this order.
f13_order() {
    local log=$1
    shift
    awk -v want="$(printf '%s\n' "$@")" 'BEGIN { n = split(want, w, "\n"); if (w[n] == "") n--; k = 1 }
         k <= n && $0 == w[k] { k++ } END { exit !(k > n) }' "$log"
}
# f13_health <log> <output>: the model's window and menu lines equal the
# kernel's, every packet exact, no panic.
f13_health() {
    grep -qE "^EVENTS predicted=([0-9]+) logged=\1 same=yes$" <<< "$2" &&
        grep -qE "^MENUS predicted=([0-9]+) logged=\1 same=yes$" <<< "$2" &&
        grep -qE "^PACKETS sent=([0-9]+) exact=\1$" <<< "$2" && ! grep -q "qmp_desktop: ERROR" <<< "$2" &&
        [ -s "$1" ] && ! grep -qE "PANIC|FAILED" "$1"
}
# f13_en_sel <log> <after line> <sel> <button>: the same in the first state
# line after <after line> whose selection is exactly <sel>.
f13_en_sel() {
    awk -v a="$2" -v s="sel=$3" -v b="$4" '$0 == a { on = 1; next }
        on && /^files: state / { ok = 0; for (i = 1; i <= NF; i++) if ($i == s) ok = 1
            if (ok) for (i = 1; i <= NF; i++) if ($i ~ /^en=/) { print substr($i, 4 + b, 1); exit } }' "$1"
}
# f13_en <log> <after line> <button>: the state line's en flag of button
# (ui_files.h's part number) in the first state line after <after line>.
f13_en() {
    awk -v a="$2" -v b="$3" '$0 == a { on = 1; next }
        on && /^files: state / { for (i = 1; i <= NF; i++) if ($i ~ /^en=/) { print substr($i, 4 + b, 1); exit } }' "$1"
}
F13_SETUP1="type:mkdir $F13_DOC/Sub{ret}{wait:1}echo alpha > $F13_DOC/a.txt{ret}{wait:1}echo beta > $F13_DOC/b.txt{ret}{wait:1}"
desktop_iso "files13" "test=desktop livehome desktoplog mouselog" ""
DT_OUT=""
if [ -n "$DT_ISO" ]; then
    DT_UNTIL="" desktop_boot "$F13_E1" "$DT_ISO" 1024x768 ready rel:-1000,-1000 "type:{ctrl+alt+t}" "$F13_SETUP1" \
        to:min@Console click \
        "kseq:meta_l:down,e,meta_l:up" "wait:Files: read /home/user: 6 entries in 1 holds of at most 16, 6 shown" \
        "kseq:down,ret" "wait:Files: read $F13_DOC: 3 entries in 1 holds of at most 16, 3 shown" fsync \
        to:fempty rpress rrelease fmenu:mouse "kseq:esc" fsync \
        to:fitem@1 click fsync "kseq:f2" fsync to:desktop fsync wshot \
        "kseq:ctrl:down,a,ctrl:up" fsync "type:x" fsync "kseq:esc" fsync "kseq:f2" fsync "kseq:right" fsync \
        "kseq:esc" fsync \
        "kseq:ctrl:down,c,ctrl:up" "wait:Files: 1 items copied from $F13_DOC" \
        to:fitem@0 dclick "wait:Files: read $F13_DOC/Sub: 0 entries in 1 holds of at most 16, 0 shown" \
        "kseq:ctrl:down,v,ctrl:up" "wait:Files: pasted 1 items into $F13_DOC/Sub (copy)" \
        "wait:Files: read $F13_DOC/Sub: 1 entries in 1 holds of at most 16, 1 shown" fsync to:desktop fsync wshot \
        "kseq:ctrl:down,v,ctrl:up" "wait:Files: read $F13_DOC/Sub: 2 entries in 1 holds of at most 16, 2 shown" \
        "kseq:alt:down,left,alt:up" "wait:Files: read $F13_DOC: 3 entries in 1 holds of at most 16, 3 shown" \
        to:fitem@2 click "kseq:ctrl:down,x,ctrl:up" "wait:Files: 1 items cut from $F13_DOC" \
        to:fitem@0 dclick "wait:Files: read $F13_DOC/Sub: 2 entries in 1 holds of at most 16, 2 shown" \
        "kseq:ctrl:down,v,ctrl:up" "wait:Files: pasted 1 items into $F13_DOC/Sub (move)" \
        "wait:Files: read $F13_DOC/Sub: 3 entries in 1 holds of at most 16, 3 shown" \
        "kseq:ctrl:down,a,ctrl:up" fsync \
        "kseq:alt:down,left,alt:up" "wait:Files: read $F13_DOC: 2 entries in 1 holds of at most 16, 2 shown" fsync
else : > "$F13_E1"; fi
F13_O1=$DT_OUT
grep -E "^(Files: |desktop: menu Files)" "$F13_E1" | head -n 40 | sed 's/^/      /'
grep -E "^(WSCREEN|EVENTS|MENUS|PACKETS|qmp_desktop)" <<< "$F13_O1" | sed 's/^/      E1: /'
if f13_order "$F13_E1" "files: field 5 0 1 a.txt" && f13_ws 1 "$F13_O1"; then
    pass "[1.5] Files (D1): F2 opens the rename field with the whole name selected (files: field 5 0 1 a.txt; the name on the accent box, no cursor; the screen pixel for pixel)"
else
    fail "[1.5] Files (D1): the selected rename field: $(grep -E '^files: field ' "$F13_E1" | head -n 4 | tr '\n' ' ') $(grep -E '^(WSCREEN 1 |qmp_desktop)' <<< "$F13_O1" | tr '\n' ' ')"
fi
if f13_order "$F13_E1" "files: field 5 0 1 a.txt" "files: field 1 0 0 x" "files: field 5 0 1 a.txt" "files: field 5 0 0 a.txt" &&
   ! grep -qE "^Files: 'a\.txt' renamed" "$F13_E1"; then
    pass "[1.5] Files (D1): a typed character replaces the selected name (x), Esc cancels the rename (a.txt kept); F2 again selects the whole name and Right ends the selection with the cursor at the end"
else
    fail "[1.5] Files (D1): typing over the selection, Right, Esc: $(grep -E '^files: field ' "$F13_E1" | head -n 6 | tr '\n' ' ')"
fi
if f13_order "$F13_E1" "files: field 5 0 1 a.txt" "files: field 1 0 0 x" &&
   ! awk '/^files: field 5 0 1 a\.txt$/ { on = 1 } on && /^files: field 1 0 0 x$/ { exit } on && /^files: state .* sel=0,1/ { bad = 1 }
          END { exit !bad }' "$F13_E1"; then
    pass "[1.5] Files (S10 D2 kept): Ctrl+A while the rename field is open stays in the field (the items' selection unchanged, the name still selected: the next character replaced it whole)"
else
    fail "[1.5] Files: Ctrl+A in the rename field: $(grep -E '^files: (field|state) ' "$F13_E1" | sed -n 1,8p | tr '\n' ' ')"
fi
F13_RD1="Files: read $F13_DOC: 3 entries in 1 holds of at most 16, 3 shown"
# 1.5 stage 15b (CHANGED): the menu's Refresh row (264x170 -> 264x206 dp, 4 -> 5 rows).
if grep -qE "^desktop: menu Files space opened by the mouse at \([0-9]+, [0-9]+\) 264x206, greyed 00100 ticked 00000$" "$F13_E1" &&
   [ "$(f13_en "$F13_E1" "$F13_RD1" 14)" = 0 ] && grep -qxF "desktop: menu Files space closed (Esc)" "$F13_E1"; then
    pass "[1.5] Files: with an empty clipboard Paste is greyed, the button (its en flag 0) and the empty space's right-click menu (264x206 dp since 1.5 stage 15b's Refresh row, greyed 00100: Paste); Esc closes the menu"
else
    fail "[1.5] Files: Paste with an empty clipboard: $(grep -E '^desktop: menu Files' "$F13_E1" | head -n 3 | tr '\n' ' ') en[14]=$(f13_en "$F13_E1" "$F13_RD1" 14)"
fi
if f13_order "$F13_E1" "Files: 1 items copied from $F13_DOC" "Files: read $F13_DOC/Sub: 0 entries in 1 holds of at most 16, 0 shown" \
       "Files: pasted 1 items into $F13_DOC/Sub (copy)" "Files: read $F13_DOC/Sub: 1 entries in 1 holds of at most 16, 1 shown" &&
   grep -qE '^files: item 0 F 6 [0-9]+ a\.txt$' "$F13_E1" && f13_ws 2 "$F13_O1"; then
    pass "[1.5] Files: Ctrl+C copies the selected file, Ctrl+V in another folder pastes a copy (its 6 bytes; the screen pixel for pixel)"
else
    fail "[1.5] Files: Copy and Paste: $(grep -E '^Files: (1 items|pasted|read .*Sub)' "$F13_E1" | tr '\n' ' ') $(grep -E '^(WSCREEN 2 |qmp_desktop)' <<< "$F13_O1" | tr '\n' ' ')"
fi
if f13_order "$F13_E1" "Files: pasted 1 items into $F13_DOC/Sub (copy)" "Files: pasted 1 items into $F13_DOC/Sub (copy)" \
       "Files: read $F13_DOC/Sub: 2 entries in 1 holds of at most 16, 2 shown" &&
   grep -qE '^files: item 0 F 6 [0-9]+ a 2\.txt$' "$F13_E1"; then
    pass "[1.5] Files: pasting where the name is used gives 'a 2.txt' (C5)"
else
    fail "[1.5] Files: the ' 2' name: $(grep -E '^files: item [01] ' "$F13_E1" | tail -n 4 | tr '\n' ' ')"
fi
F13_RD2="Files: read $F13_DOC: 2 entries in 1 holds of at most 16, 2 shown"
if f13_order "$F13_E1" "Files: 1 items cut from $F13_DOC" "Files: pasted 1 items into $F13_DOC/Sub (move)" \
       "Files: read $F13_DOC/Sub: 3 entries in 1 holds of at most 16, 3 shown" "$F13_RD2" &&
   [ "$(f13_en "$F13_E1" "$F13_RD2" 14)" = 0 ]; then
    pass "[1.5] Files: Ctrl+X and Ctrl+V move the file (b.txt gone from Documents, in Sub: a rename on one filesystem); the clipboard is emptied after the move (Paste greyed again)"
else
    fail "[1.5] Files: Cut and Paste: $(grep -E '^Files: (1 items cut|pasted|read )' "$F13_E1" | tail -n 4 | tr '\n' ' ') en[14]=$(f13_en "$F13_E1" "$F13_RD2" 14)"
fi
if awk -v r="Files: read $F13_DOC/Sub: 3 entries in 1 holds of at most 16, 3 shown" '$0 == r { on = 1 }
        on && /^files: state .* sel=0,1,2( |$)/ { ok = 1; exit } END { exit !ok }' "$F13_E1"; then
    pass "[1.5] Files: Ctrl+A selects every item (sel=0,1,2)"
else
    fail "[1.5] Files: Ctrl+A: $(grep -E '^files: state ' "$F13_E1" | tail -n 3 | grep -oE 'sel=[^ ]*' | tr '\n' ' ')"
fi
if f13_health "$F13_E1" "$F13_O1"; then
    pass "[1.5] Files: boot E1's window and menu lines equal the model's (EVENTS, MENUS), every packet exact, no panic"
else
    fail "[1.5] Files: boot E1's lines: $(grep -E '^(EVENTS|MENUS|PACKETS|qmp_desktop)' <<< "$F13_O1" | tr '\n' ' ')"
fi
# E2: the Trash.
F13_SETUP2="type:mkdir $F13_DOC/Box{ret}{wait:1}echo gamma > $F13_DOC/Box/c.txt{ret}{wait:1}echo alpha > $F13_DOC/a.txt{ret}{wait:1}"
F13_TR="Files: the Trash's info files read"
F13_TF=/home/user/.local/share/Trash/files
# Files' own state line once a question is shown (mode=ask): the driver
# judges Esc (files_esc_closes) and finds the question's buttons from the
# lines read before it acts, and "Files: asks ..." comes before this line
# (full run 44882570155, boot E2: lines 1515 and 1521), so a key or click
# after a question waits for it.
# 1.6a R3 (CHANGED): en= and chosen= have 24 flags, not 22: the header's
# View and "..." buttons (UF_VIEW, UF_MORE) follow the question's two, both
# off while a question is shown (files_app.c: enabled only when idle).
F13_ASK_E2="files: state mode=ask view=list bar=live place=7 en=000000000000000000001100 chosen=000010000000000000000000 hover=- pressed=- tip=- top=0 cursor=0 ring=0 sb=0 rename=0 reading=0 sel=- trash=1 app=0 job=0 askfocus=0 askring=0 askst=00"
F13_ASK_E3="files: state mode=ask view=list bar=live place=2 en=000000000000000000001100 chosen=000010000000000000000000 hover=- pressed=- tip=- top=0 cursor=2 ring=0 sb=0 rename=0 reading=0 sel=2 trash=0 app=0 job=0 askfocus=0 askring=1 askst=00"
F13_ASK_F="files: state mode=ask view=list bar=none place=7 en=000000000000000000001100 chosen=000010000000000000000000 hover=- pressed=- tip=- top=0 cursor=0 ring=0 sb=0 rename=0 reading=0 sel=- trash=1 app=0 job=0 askfocus=0 askring=0 askst=00"
DT_OUT=""
if [ -n "$DT_ISO" ]; then
    DT_UNTIL="" desktop_boot "$F13_E2" "$DT_ISO" 1024x768 ready rel:-1000,-1000 "type:{ctrl+alt+t}" "$F13_SETUP2" \
        to:min@Console click \
        "kseq:meta_l:down,e,meta_l:up" "wait:Files: read /home/user: 6 entries in 1 holds of at most 16, 6 shown" \
        "kseq:down,ret" "wait:Files: read $F13_DOC: 2 entries in 1 holds of at most 16, 2 shown" fsync \
        to:fitem@0 click "kseq:ctrl:down" to:fitem@1 click "kseq:ctrl:up" \
        "kseq:ctrl:down,c,ctrl:up" "wait:Files: 2 items copied from $F13_DOC" \
        to:fplace@3 click "wait:Files: read /home/user/Downloads: 0 entries in 1 holds of at most 16, 0 shown" \
        "kseq:ctrl:down,v,ctrl:up" "wait:Files: pasted 2 items into /home/user/Downloads (copy)" \
        "wait:Files: read /home/user/Downloads: 2 entries in 1 holds of at most 16, 2 shown" fsync \
        "kseq:ctrl:down,a,ctrl:up" "kseq:ctrl:down,x,ctrl:up" "wait:Files: 2 items cut from /home/user/Downloads" \
        to:fplace@5 click "wait:Files: read /home/user/Music: 0 entries in 1 holds of at most 16, 0 shown" \
        "kseq:ctrl:down,v,ctrl:up" "wait:Files: pasted 2 items into /home/user/Music (move)" \
        "wait:Files: read /home/user/Music: 2 entries in 1 holds of at most 16, 2 shown" fsync \
        "kseq:ctrl:down,a,ctrl:up" "kseq:delete" "wait:Files: 2 items moved to the Trash" \
        "wait:Files: read /home/user/Music: 0 entries in 1 holds of at most 16, 0 shown" fsync \
        to:fplace@7 click "wait:$F13_TR: 2 items, 0 without a known original location" \
        "wait:Files: read $F13_TF: 2 entries in 1 holds of at most 16, 2 shown" fsync to:desktop fsync wshot \
        to:fitem@0 rpress rrelease fmenu:mouse to:row@Restore click "wait:Files: 'Box' restored to /home/user/Music" \
        "wait:Files: read $F13_TF: 1 entries in 1 holds of at most 16, 1 shown" fsync \
        to:task@Console click "type:echo again > /home/user/Music/a.txt{ret}{wait:1}" to:min@Console click fsync \
        to:fitem@0 click "to:fbtn@Restore" click \
        "wait:Files: asks ''a.txt' already exists in Home > Music.' (Keep both, Cancel)" fsync to:desktop fsync wshot \
        "to:fbtn@Ask OK" click "wait:Files: 'a (restored).txt' restored to /home/user/Music" \
        "wait:Files: read $F13_TF: 0 entries in 1 holds of at most 16, 0 shown" fsync \
        to:fplace@5 click "wait:Files: read /home/user/Music: 3 entries in 1 holds of at most 16, 3 shown" \
        "kseq:ctrl:down,a,ctrl:up" "kseq:delete" "wait:Files: 3 items moved to the Trash" \
        "wait:Files: read /home/user/Music: 0 entries in 1 holds of at most 16, 0 shown" fsync \
        to:fplace@7 click "wait:$F13_TR: 3 items, 0 without a known original location" \
        "wait:Files: read $F13_TF: 3 entries in 1 holds of at most 16, 3 shown" fsync \
        "to:fbtn@Restore all" click "wait:Files: 3 items restored, 0 without a known original location" \
        "wait:Files: read $F13_TF: 0 entries in 1 holds of at most 16, 0 shown" fsync \
        to:fplace@5 click "wait:Files: read /home/user/Music: 3 entries in 1 holds of at most 16, 3 shown" \
        to:fitem@0 click "kseq:delete" "wait:Files: 1 items moved to the Trash" \
        "wait:Files: read /home/user/Music: 2 entries in 1 holds of at most 16, 2 shown" fsync \
        to:fplace@7 click "wait:$F13_TR: 1 items, 0 without a known original location" \
        "wait:Files: read $F13_TF: 1 entries in 1 holds of at most 16, 1 shown" fsync \
        "to:fbtn@Empty Trash" click "wait:Files: asks 'Empty the Trash? 1 item will be deleted permanently.' (Empty Trash, Cancel)" \
        "wait:$F13_ASK_E2" \
        "kseq:esc" "wait:Files: the question answered: Cancel" fsync \
        "to:fbtn@Empty Trash" click "wait:Files: asks 'Empty the Trash? 1 item will be deleted permanently.' (Empty Trash, Cancel)" \
        "wait:$F13_ASK_E2" \
        "to:fbtn@Ask OK" click "wait:Files: the Trash emptied: 1 items deleted" fsync
else : > "$F13_E2"; fi
F13_O2=$DT_OUT
grep -E "^(Files: |files: t(loc|date) |desktop: menu (Files|Trash))" "$F13_E2" | head -n 60 | sed 's/^/      /'
grep -E "^(WSCREEN|EVENTS|MENUS|PACKETS|qmp_desktop)" <<< "$F13_O2" | sed 's/^/      E2: /'
if f13_order "$F13_E2" "Files: 2 items copied from $F13_DOC" "Files: pasted 2 items into /home/user/Downloads (copy)" \
       "Files: read /home/user/Downloads: 2 entries in 1 holds of at most 16, 2 shown" &&
   grep -qE '^files: item 0 D 0 [0-9]+ Box$' "$F13_E2" && grep -qE '^files: item 1 F 6 [0-9]+ a\.txt$' "$F13_E2"; then
    pass "[1.5] Files (multi-select): a folder and a file selected (a click, then Ctrl+click) are copied together (Ctrl+C, Ctrl+V: the folder with its file, and the file)"
else
    fail "[1.5] Files: copying a selection of a folder and a file: $(grep -E '^Files: (2 items|pasted|read /home/user/Downloads)' "$F13_E2" | tr '\n' ' ')"
fi
if f13_order "$F13_E2" "Files: 2 items cut from /home/user/Downloads" "Files: pasted 2 items into /home/user/Music (move)" \
       "Files: read /home/user/Music: 2 entries in 1 holds of at most 16, 2 shown"; then
    pass "[1.5] Files (multi-select): Ctrl+A and Ctrl+X cut the folder and the file, Ctrl+V moves both"
else
    fail "[1.5] Files: cutting a selection: $(grep -E '^Files: (2 items cut|pasted 2|read /home/user/Music)' "$F13_E2" | tr '\n' ' ')"
fi
if f13_order "$F13_E2" "Files: the Trash folders made in /home/user/.local/share/Trash" \
       "Files: 'Box' moved to the Trash as 'Box' (info file first)" "Files: 'a.txt' moved to the Trash as 'a.txt' (info file first)" \
       "Files: 2 items moved to the Trash" &&
   [ "$(grep -c '^Files: the Trash folders made' "$F13_E2")" -eq 1 ]; then
    pass "[1.5] Files (multi-select, D3): Delete moves the selected folder and file to the Trash, each its info file first; the Trash's folders are made when first needed (once)"
else
    fail "[1.5] Files: moving a selection to the Trash: $(grep -E "^Files: (the Trash folders|'.*' moved|[0-9]+ items moved)" "$F13_E2" | head -n 4 | tr '\n' ' ')"
fi
if grep -qE '^files: tloc 0 Home > Music$' "$F13_E2" && grep -qE '^files: tdate 0 1 [0-9]{4}-[0-9]{2}-[0-9]{2} [0-9]{2}:[0-9]{2}$' "$F13_E2" &&
   grep -qE '^files: state .* place=7 .* trash=1 ' "$F13_E2" && f13_ws 1 "$F13_O2"; then
    pass "[1.5] Files: the Trash view (the sidebar's Trash): Name, Original location ('Home > Music', the path bar's words) and Deleted (the info file's date), its own command row (the screen pixel for pixel)"
else
    fail "[1.5] Files: the Trash view: $(grep -E '^files: t(loc|date) ' "$F13_E2" | head -n 4 | tr '\n' ' ') $(grep -E '^(WSCREEN 1 |qmp_desktop)' <<< "$F13_O2" | tr '\n' ' ')"
fi
if grep -qE "^desktop: menu Trash item opened by the mouse at \([0-9]+, [0-9]+\) 264x134, greyed 000 ticked 000$" "$F13_E2" &&
   f13_order "$F13_E2" "desktop: menu Trash item: Restore chosen" "Files: 'Box' restored to /home/user/Music"; then
    pass "[1.5] Files (D5): the Trash item's right-click menu (Restore, Delete permanently, Properties; 264x134 dp) restores the folder to its original location"
else
    fail "[1.5] Files: the Trash menu's Restore: $(grep -E "^(desktop: menu Trash|Files: 'Box' restored)" "$F13_E2" | head -n 4 | tr '\n' ' ')"
fi
if f13_order "$F13_E2" "Files: asks ''a.txt' already exists in Home > Music.' (Keep both, Cancel)" "files: ask 'a.txt' already exists in Home > Music." \
       "Files: the question answered: Keep both" "Files: 'a (restored).txt' restored to /home/user/Music" &&
   f13_ws 2 "$F13_O2"; then
    pass "[1.5] Files: Restore where the name is used asks \"'a.txt' already exists in Home > Music.\" (Cancel, Keep both; the question panel pixel for pixel); Keep both restores it as 'a (restored).txt'"
else
    fail "[1.5] Files: Keep both: $(grep -E "^Files: (asks|the question|'a)" "$F13_E2" | head -n 4 | tr '\n' ' ') $(grep -E '^(WSCREEN 2 |qmp_desktop)' <<< "$F13_O2" | tr '\n' ' ')"
fi
if f13_order "$F13_E2" "Files: 3 items moved to the Trash" "$F13_TR: 3 items, 0 without a known original location" \
       "Files: 3 items restored, 0 without a known original location" "Files: read /home/user/Music: 3 entries in 1 holds of at most 16, 3 shown"; then
    pass "[1.5] Files: Restore all puts every item of the Trash back"
else
    fail "[1.5] Files: Restore all: $(grep -E '^Files: (3 items|read /home/user/Music)' "$F13_E2" | tr '\n' ' ')"
fi
if f13_order "$F13_E2" "Files: asks 'Empty the Trash? 1 item will be deleted permanently.' (Empty Trash, Cancel)" \
       "Files: the question answered: Cancel" "Files: asks 'Empty the Trash? 1 item will be deleted permanently.' (Empty Trash, Cancel)" \
       "Files: the question answered: Empty Trash" "Files: the Trash emptied: 1 items deleted" &&
   f13_health "$F13_E2" "$F13_O2"; then
    pass "[1.5] Files (D4): Empty Trash asks 'Empty the Trash? 1 item will be deleted permanently.'; Esc cancels (nothing deleted), Empty Trash deletes; the model's window and menu lines equal the kernel's"
else
    fail "[1.5] Files: Empty Trash: $(grep -E '^Files: (asks .Empty|the question|the Trash emptied)' "$F13_E2" | tr '\n' ' ') $(grep -E '^(EVENTS|MENUS|PACKETS|qmp_desktop)' <<< "$F13_O2" | tr '\n' ' ')"
fi
# E3: Delete permanently, Paste into itself, the menus.
F13_SETUP3="type:mkdir $F13_DOC/Sub{ret}{wait:1}mkdir $F13_DOC/Box{ret}{wait:1}echo alpha > $F13_DOC/a.txt{ret}{wait:1}echo tmp > /tmp/t.txt{ret}{wait:1}"
DT_OUT=""
if [ -n "$DT_ISO" ]; then
    DT_UNTIL="" desktop_boot "$F13_E3" "$DT_ISO" 1024x768 ready rel:-1000,-1000 "type:{ctrl+alt+t}" "$F13_SETUP3" \
        to:min@Console click \
        "kseq:meta_l:down,e,meta_l:up" "wait:Files: read /home/user: 6 entries in 1 holds of at most 16, 6 shown" \
        "kseq:alt:down,up,alt:up" "wait:Files: read /home: 1 entries in 1 holds of at most 16, 1 shown" \
        "kseq:alt:down,up,alt:up" "wait:Files: read /: 2 entries in 1 holds of at most 16, 2 shown" \
        to:fitem@1 dclick "wait:Files: read /tmp: 1 entries in 1 holds of at most 16, 1 shown" \
        to:fitem@0 click "kseq:delete" "wait:Files: asks 'Delete 't.txt' permanently? It can't go to the Trash.' (Delete, Cancel)" \
        fsync to:desktop fsync wshot "to:fbtn@Ask OK" click "wait:Files: 't.txt' deleted permanently" \
        "wait:Files: read /tmp: 0 entries in 1 holds of at most 16, 0 shown" fsync \
        to:fplace@2 click "wait:Files: read $F13_DOC: 3 entries in 1 holds of at most 16, 3 shown" \
        to:fitem@2 click "kseq:shift:down,delete,shift:up" "wait:Files: asks 'Delete 'a.txt' permanently?' (Delete, Cancel)" \
        "wait:$F13_ASK_E3" \
        "kseq:esc" "wait:Files: the question answered: Cancel" \
        "kseq:shift:down,delete,shift:up" "wait:Files: asks 'Delete 'a.txt' permanently?' (Delete, Cancel)" \
        "kseq:tab" fsync "kseq:ret" "wait:Files: 'a.txt' deleted permanently" \
        "wait:Files: read $F13_DOC: 2 entries in 1 holds of at most 16, 2 shown" fsync \
        to:fitem@1 click "kseq:ctrl:down,c,ctrl:up" "wait:Files: 1 items copied from $F13_DOC" \
        to:fitem@1 dclick "wait:Files: read $F13_DOC/Sub: 0 entries in 1 holds of at most 16, 0 shown" \
        "kseq:ctrl:down,v,ctrl:up" "wait:files: status 1 Can't paste 'Sub' into itself." \
        "wait:Files: read $F13_DOC/Sub: 0 entries in 1 holds of at most 16, 0 shown" \
        "kseq:alt:down,left,alt:up" "wait:Files: read $F13_DOC: 2 entries in 1 holds of at most 16, 2 shown" fsync \
        to:fitem@1 rpress rrelease fmenu:mouse to:desktop fsync wshot to:row@Copy click \
        "wait:Files: 1 items copied from $F13_DOC" \
        to:fempty rpress rrelease fmenu:mouse to:row@Paste click "wait:Files: pasted 1 items into $F13_DOC (copy)" \
        "wait:Files: read $F13_DOC: 3 entries in 1 holds of at most 16, 3 shown" fsync \
        to:fitem@0 click "kseq:compose" fmenu:key "kseq:esc" fsync \
        "kseq:shift:down,f10,shift:up" fmenu:key to:desktop click fsync \
        to:fitem@0 rpress rrelease fmenu:mouse to:row@Properties click fsync to:desktop fsync wshot "kseq:esc" fsync
else : > "$F13_E3"; fi
F13_O3=$DT_OUT
grep -E "^(Files: |desktop: menu Files)" "$F13_E3" | head -n 50 | sed 's/^/      /'
grep -E "^(WSCREEN|EVENTS|MENUS|PACKETS|qmp_desktop)" <<< "$F13_O3" | sed 's/^/      E3: /'
if f13_order "$F13_E3" "Files: asks 'Delete 't.txt' permanently? It can't go to the Trash.' (Delete, Cancel)" \
       "files: ask Delete 't.txt' permanently?" "files: ask2 It can't go to the Trash." "Files: the question answered: Delete" \
       "Files: 't.txt' deleted permanently" "Files: read /tmp: 0 entries in 1 holds of at most 16, 0 shown" &&
   f13_ws 1 "$F13_O3"; then
    pass "[1.5] Files (Q7): an item outside /home/user (in /tmp) can't go to the Trash: the question \"Delete 't.txt' permanently? It can't go to the Trash.\" (the panel pixel for pixel), then Delete deletes it"
else
    fail "[1.5] Files: deleting outside the home folder: $(grep -E "^Files: (asks .Delete .t|the question|'t\.txt')" "$F13_E3" | tr '\n' ' ') $(grep -E '^(WSCREEN 1 |qmp_desktop)' <<< "$F13_O3" | tr '\n' ' ')"
fi
if f13_order "$F13_E3" "Files: asks 'Delete 'a.txt' permanently?' (Delete, Cancel)" "Files: the question answered: Cancel" \
       "Files: asks 'Delete 'a.txt' permanently?' (Delete, Cancel)" "Files: the question answered: Delete" "Files: 'a.txt' deleted permanently" &&
   grep -qE '^files: state mode=ask .* askfocus=1 askring=1 ' "$F13_E3"; then
    pass "[1.5] Files: Shift+Delete asks \"Delete 'a.txt' permanently?\" with the focus ring (the keyboard); Esc cancels; Tab moves the focus to Delete and Enter deletes"
else
    fail "[1.5] Files: Shift+Delete: $(grep -E "^Files: (asks .Delete .a|the question|'a\.txt')" "$F13_E3" | tr '\n' ' ')"
fi
if grep -qxF "files: status 1 Can't paste 'Sub' into itself." "$F13_E3" && ! grep -qE "^Files: pasted [0-9]+ items into $F13_DOC/Sub " "$F13_E3"; then
    pass "[1.5] Files: pasting a folder into itself is refused: \"Can't paste 'Sub' into itself.\" (nothing made)"
else
    fail "[1.5] Files: Paste into itself: $(grep -E "^(files: status 1|Files: pasted)" "$F13_E3" | tr '\n' ' ')"
fi
# 1.5 stage 15e (CHANGED): the item menus gain Pin to M panel, row 8 (264x323 -> 264x368, 8 -> 9 bits; live
# for an item under /home/user). 1.5 stage 15f (CHANGED): and Pin to taskbar, row 9 (264x368 -> 264x404,
# 9 -> 10 bits; live as row 8).
if grep -qE "^desktop: menu Files item opened by the mouse at \([0-9]+, [0-9]+\) 264x404, greyed 0000000000 ticked 0000000000$" "$F13_E3" &&
   f13_order "$F13_E3" "desktop: menu Files item: Copy chosen" "desktop: menu Files item closed (a row chosen)" \
       "Files: 1 items copied from $F13_DOC" && f13_ws 2 "$F13_O3"; then
    pass "[1.5] Files (D5): a right click on an item opens its menu (Open, Cut, Copy, Copy as path, Paste, Rename, Move to Trash, Properties with their key hints, Pin to M panel, Pin to taskbar; 264x404 dp; the screen pixel for pixel); Copy copies it"
else
    fail "[1.5] Files: the item's menu: $(grep -E '^desktop: menu Files item' "$F13_E3" | head -n 3 | tr '\n' ' ') $(grep -E '^(WSCREEN 2 |qmp_desktop)' <<< "$F13_O3" | tr '\n' ' ')"
fi
if f13_order "$F13_E3" "desktop: menu Files space: Paste chosen" "Files: pasted 1 items into $F13_DOC (copy)" &&
   grep -qE '^files: item 2 D 0 [0-9]+ Sub 2$' "$F13_E3"; then
    pass "[1.5] Files (D5): a right click on empty space opens its menu (New Folder, New File, Paste, Show hidden files); Paste pastes into the folder shown ('Sub 2')"
else
    fail "[1.5] Files: the empty space's menu: $(grep -E '^(desktop: menu Files space|Files: pasted)' "$F13_E3" | tr '\n' ' ')"
fi
if grep -qE "^desktop: menu Files item opened by the keyboard at \([0-9]+, [0-9]+\) 264x404, greyed 0000000000 ticked 0000000000, Open selected$" "$F13_E3" &&
   f13_order "$F13_E3" "desktop: menu Files item closed (Esc)"; then
    pass "[1.5] Files (D5): the Menu key opens the selected item's menu at the item (Open selected, the focus ring); Esc closes it"
else
    fail "[1.5] Files: the Menu key: $(grep -E '^desktop: menu Files item (opened by the keyboard|closed)' "$F13_E3" | tr '\n' ' ')"
fi
if [ "$(grep -cE '^desktop: menu Files item opened by the keyboard ' "$F13_E3")" -eq 2 ] &&
   f13_order "$F13_E3" "desktop: menu Files item closed (Esc)" "desktop: menu Files item closed (a click outside)"; then
    pass "[1.5] Files (D5): Shift+F10 opens the same menu; a click outside closes it"
else
    fail "[1.5] Files: Shift+F10: $(grep -E '^desktop: menu Files item (opened by the keyboard|closed)' "$F13_E3" | tr '\n' ' ')"
fi
if f13_order "$F13_E3" "desktop: menu Files item: Properties chosen" && grep -qE '^files: panel D 0 [0-9]+ Box$' "$F13_E3" &&
   grep -qE '^files: state mode=panel .* app=1 ' "$F13_E3" && f13_ws 3 "$F13_O3" && f13_health "$F13_E3" "$F13_O3"; then
    pass "[1.5] Files (D5): Properties opens the info panel for a folder too, without 'No app can open this file yet.' (the screen pixel for pixel); boot E3's window and menu lines equal the model's, no panic"
else
    fail "[1.5] Files: Properties, or boot E3's lines: $(grep -E '^(files: panel|desktop: menu Files item: Prop)' "$F13_E3" | tr '\n' ' ') $(grep -E '^(WSCREEN 3 |EVENTS|MENUS|qmp_desktop)' <<< "$F13_O3" | tr '\n' ' ')"
fi
# Boot F: Disk mode, a marked read-write disk.
F13_T=$F13_W/tree
mkdir -p "$F13_T/outside" "$F13_T/user/Docs" "$F13_T/user/.local/share/Trash/files" "$F13_T/user/.local/share/Trash/info"
for d in Desktop Documents Downloads Pictures Music Videos; do mkdir -p "$F13_T/user/$d"; done
printf 'target\n' > "$F13_T/outside/target.txt"
printf 'keep me\n' > "$F13_T/user/Docs/keep.txt"
head -c 2600000 /dev/zero | tr '\0' 'b' > "$F13_T/user/Docs/big.bin"
ln -s /home/outside "$F13_T/user/Docs/fast"
F13_SLOWT="/home/outside/$(printf '%060d' 0)/../target.txt"
ln -s "$F13_SLOWT" "$F13_T/user/Docs/slow"
printf 'bad\n' > "$F13_T/user/.local/share/Trash/files/bad.txt"
printf 'via\n' > "$F13_T/user/.local/share/Trash/files/via.txt"
printf '[Trash Info]\nPath=/tmp/evil\nDeletionDate=2026-11-20T10:00:00\n' > "$F13_T/user/.local/share/Trash/info/bad.txt.trashinfo"
printf '[Trash Info]\nPath=/home/user/Docs/fast/via.txt\nDeletionDate=2026-11-20T10:00:00\n' > "$F13_T/user/.local/share/Trash/info/via.txt.trashinfo"
F13_FOK=1
disk_mkfs "$F13_W/fs.img" 4096 1024 256 256 "$F13_T" > "$F13_W/mkfs.txt" 2>&1 &&
    disk_image mbr "$F13_W/fs.img" "$F13_W/disk.img" > /dev/null 2>&1 || F13_FOK=0
F13_TARGET=$(sha256sum < "$F13_T/outside/target.txt" | cut -d' ' -f1)
F13_TI=/home/user/.local/share/Trash/info
desktop_iso "files13disk" "test=desktop desktoplog mouselog" ""
DT_OUT=""
if [ -n "$DT_ISO" ] && [ "$F13_FOK" -eq 1 ]; then
    DT_DISK="$F13_W/disk.img" DT_UNTIL="" desktop_boot "$F13_F" "$DT_ISO" 1024x768 ready rel:-1000,-1000 "type:{ctrl+alt+t}" \
        to:min@Console click \
        "kseq:meta_l:down,e,meta_l:up" "wait:Files: read /home/user: 8 entries in 1 holds of at most 16, 7 shown" \
        to:fitem@1 dclick "wait:Files: read /home/user/Docs: 4 entries in 1 holds of at most 16, 4 shown" \
        to:fitem@1 click "kseq:delete" "wait:Files: 'fast' moved to the Trash as 'fast' (info file first)" \
        "wait:Files: read /home/user/Docs: 3 entries in 1 holds of at most 16, 3 shown" \
        to:fplace@7 click "wait:Files: the Trash's info files read: 3 items, 1 without a known original location" \
        "wait:Files: read $F13_TF: 3 entries in 1 holds of at most 16, 3 shown" \
        to:fitem@0 click fsync \
        to:fitem@1 click "to:fbtn@Restore" click "wait:Files: 'fast' restored to /home/user/Docs" \
        "wait:Files: read $F13_TF: 2 entries in 1 holds of at most 16, 2 shown" fsync \
        to:fitem@1 click "to:fbtn@Restore" click \
        "wait:files: status 1 Can't restore 'via.txt': /home/user/Docs/fast is not a folder." \
        "wait:Files: read /home/user/.local/share/Trash/files: 2 entries in 1 holds of at most 16, 2 shown" \
        "kseq:alt:down,left,alt:up" "wait:Files: read /home/user/Docs: 4 entries in 1 holds of at most 16, 4 shown" \
        to:fitem@3 click "kseq:shift:down,delete,shift:up" "wait:Files: asks 'Delete 'slow' permanently?' (Delete, Cancel)" \
        "kseq:tab" fsync "kseq:ret" "wait:Files: 'slow' deleted permanently" \
        "wait:Files: read /home/user/Docs: 3 entries in 1 holds of at most 16, 3 shown" \
        to:fitem@1 click "kseq:ctrl:down,c,ctrl:up" "wait:Files: 1 items copied from /home/user/Docs" \
        to:fplace@1 click "wait:Files: read /home/user/Desktop: 0 entries in 1 holds of at most 16, 0 shown" \
        "kseq:ctrl:down,v,ctrl:up" "wait:files: status 1 Can't copy 'fast': it is a link, and links can't be copied yet." \
        "wait:Files: read /home/user/Desktop: 0 entries in 1 holds of at most 16, 0 shown" \
        "kseq:alt:down,left,alt:up" "wait:Files: read /home/user/Docs: 3 entries in 1 holds of at most 16, 3 shown" \
        to:fitem@0 click "kseq:ctrl:down,c,ctrl:up" "wait:Files: 1 items copied from /home/user/Docs" \
        to:fplace@1 click "wait:Files: read /home/user/Desktop: 0 entries in 1 holds of at most 16, 0 shown" \
        "kseq:ctrl:down,v,ctrl:up" "wait:files: status 1 Can't paste 'big.bin': the disk is full." \
        "wait:Files: read /home/user/Desktop: 0 entries in 1 holds of at most 16, 0 shown" \
        "kseq:alt:down,left,alt:up" "wait:Files: read /home/user/Docs: 3 entries in 1 holds of at most 16, 3 shown" \
        to:fitem@2 click "kseq:delete" "wait:Files: 'keep.txt' moved to the Trash as 'keep.txt' (info file first)" \
        "wait:Files: read /home/user/Docs: 2 entries in 1 holds of at most 16, 2 shown" fsync \
        to:task@Console click "type:cat $F13_TI/keep.txt.trashinfo{ret}{wait:2}" to:min@Console click fsync \
        to:fplace@7 click "wait:Files: the Trash's info files read: 3 items, 1 without a known original location" \
        "wait:Files: read $F13_TF: 3 entries in 1 holds of at most 16, 3 shown" \
        "to:fbtn@Empty Trash" click "wait:Files: asks 'Empty the Trash? 3 items will be deleted permanently.' (Empty Trash, Cancel)" \
        "wait:$F13_ASK_F" \
        "to:fbtn@Ask OK" click "wait:Files: the Trash emptied: 3 items deleted" fsync \
        to:task@Console click "type:sync{ret}{wait:4}"
else : > "$F13_F"; fi
F13_OF=$DT_OUT
grep -E "^(Files: |files: t(loc|date) |\[Trash Info\]|Path=|DeletionDate=)" "$F13_F" | head -n 60 | sed 's/^/      /'
grep -E "^(WSCREEN|EVENTS|MENUS|PACKETS|qmp_desktop)" <<< "$F13_OF" | sed 's/^/      F: /'
F13_P=$F13_W/part.img
disk_image extract "$F13_W/disk.img" "$F13_P" > /dev/null 2>&1 || F13_FOK=0
F13_FAST=$(disk_debugfs "$F13_P" "stat /user/Docs/fast" 2>/dev/null | grep -E 'Fast link dest|Type:' | tr '\n' ' ')
F13_DOCS=$(disk_debugfs "$F13_P" "ls -p /user/Docs" | awk -F/ 'NF >= 7 && $6 != "." && $6 != ".." { print $6 }' | LC_ALL=C sort | tr '\n' ' ')
F13_DESK=$(disk_debugfs "$F13_P" "ls -p /user/Desktop" | awk -F/ 'NF >= 7 && $6 != "." && $6 != ".." { print $6 }' | tr '\n' ' ')
F13_TF=$(disk_debugfs "$F13_P" "ls -p /user/.local/share/Trash/files" | awk -F/ 'NF >= 7 && $6 != "." && $6 != ".." { print $6 }' | tr '\n' ' ')
F13_TIN=$(disk_debugfs "$F13_P" "ls -p /user/.local/share/Trash/info" | awk -F/ 'NF >= 7 && $6 != "." && $6 != ".." { print $6 }' | tr '\n' ' ')
F13_TGT=$(disk_debugfs "$F13_P" "cat /outside/target.txt" | sha256sum | cut -d' ' -f1)
F13_FSCK=$(disk_fsck "$F13_P"); F13_FRC=$?
F13_FX=$(grep -vE '^(e2fsck [0-9]+\.[0-9]+.*|Pass [1-5]: .*|madire-test: [0-9]+/[0-9]+ files \(.*\), [0-9]+/[0-9]+ blocks|)$' <<< "$F13_FSCK")
echo "      F on disk: fast: $F13_FAST; Docs: $F13_DOCS; Desktop: [$F13_DESK]; Trash files: [$F13_TF] info: [$F13_TIN]; e2fsck -fn exit $F13_FRC${F13_FX:+: $F13_FX}"
if [ "$F13_FOK" -eq 1 ] && f13_order "$F13_F" "Files: 'fast' moved to the Trash as 'fast' (info file first)" &&
   grep -qE '^files: item 1 L [0-9]+ [0-9]+ fast$' "$F13_F"; then
    pass "[1.5] Files (rule SL): a link (to a folder outside /home/user) moves to the Trash as a link, its info file first, and shows in the Trash as a link"
else
    fail "[1.5] Files: a link to the Trash: $(grep -E "^Files: 'fast'" "$F13_F" | tr '\n' ' ')"
fi
if grep -qE '^files: tloc 0 \(unknown original location\)$' "$F13_F" && grep -qE '^files: tdate 0 0 2026-11-20 10:00$' "$F13_F" &&
   grep -qE "^Files: Trash item 'bad\.txt': its info file was refused \([^)]*\): it can't be restored$" "$F13_F" &&
   grep -qE '^files: tloc 2 Home > Docs > fast$' "$F13_F" &&
   [ "$(f13_en_sel "$F13_F" "Files: the Trash's info files read: 3 items, 1 without a known original location" 0 16)" = 0 ]; then
    pass "[1.5] Files (addition a): a .trashinfo whose Path is outside /home/user is refused: '(unknown original location)', its date kept, Restore greyed for it (the bounded parser)"
else
    fail "[1.5] Files: a refused .trashinfo: $(grep -E "^(files: t(loc|date) |Files: Trash item)" "$F13_F" | head -n 6 | tr '\n' ' ')"
fi
if f13_order "$F13_F" "Files: 'fast' moved to the Trash as 'fast' (info file first)" "Files: 'fast' restored to /home/user/Docs" &&
   grep -q 'Fast link dest: "/home/outside"' <<< "$F13_FAST"; then
    pass "[1.5] Files (rule SL): Restore puts the link back as the same fast link (debugfs: 'Fast link dest: \"/home/outside\"'), never its target"
else
    fail "[1.5] Files: restoring a link: $(grep -E "^Files: 'fast' restored" "$F13_F" | tr '\n' ' ') debugfs: $F13_FAST"
fi
if grep -qxF "files: status 1 Can't restore 'via.txt': /home/user/Docs/fast is not a folder." "$F13_F" &&
   ! grep -qE "^Files: 'via\.txt' restored" "$F13_F"; then
    pass "[1.5] Files (rule SL): a Path through a link is refused: \"Can't restore 'via.txt': /home/user/Docs/fast is not a folder.\" (nothing restored)"
else
    fail "[1.5] Files: Restore through a link: $(grep -E "^(files: status 1 Can.t restore|Files: 'via)" "$F13_F" | tr '\n' ' ')"
fi
if f13_order "$F13_F" "Files: asks 'Delete 'slow' permanently?' (Delete, Cancel)" "Files: 'slow' deleted permanently" &&
   ! grep -qw slow <<< "$F13_DOCS" && [ "$F13_TGT" = "$F13_TARGET" ]; then
    pass "[1.5] Files (rule SL): Delete permanently removes a slow link as a link: gone from the disk, its target (target.txt outside /home/user) unchanged"
else
    fail "[1.5] Files: deleting a link: Docs [$F13_DOCS] target ${F13_TGT:0:12} (want ${F13_TARGET:0:12})"
fi
if grep -qxF "files: status 1 Can't copy 'fast': it is a link, and links can't be copied yet." "$F13_F" && ! grep -qw fast <<< "$F13_DESK"; then
    pass "[1.5] Files (rule SL): copying a link is refused: \"Can't copy 'fast': it is a link, and links can't be copied yet.\" (nothing made)"
else
    fail "[1.5] Files: copying a link: $(grep -E "^files: status 1 Can.t copy" "$F13_F" | tr '\n' ' ') Desktop [$F13_DESK]"
fi
if grep -qxF "files: status 1 Can't paste 'big.bin': the disk is full." "$F13_F" && [ -z "${F13_DESK// /}" ]; then
    pass "[1.5] Files (D4): a paste that fills the disk stops with \"Can't paste 'big.bin': the disk is full.\" and leaves no partial file (debugfs: the Desktop folder empty)"
else
    fail "[1.5] Files: a full disk: $(grep -E "^files: status 1 Can.t paste" "$F13_F" | tr '\n' ' ') Desktop [$F13_DESK]"
fi
if f13_order "$F13_F" "Files: 'keep.txt' moved to the Trash as 'keep.txt' (info file first)" "[Trash Info]" "Path=/home/user/Docs/keep.txt" &&
   grep -qE '^DeletionDate=[0-9]{4}-[0-9]{2}-[0-9]{2}T[0-9]{2}:[0-9]{2}:[0-9]{2}$' "$F13_F"; then
    pass "[1.5] Files (C6): the info file Madire writes reads back: '[Trash Info]', 'Path=/home/user/Docs/keep.txt', 'DeletionDate=YYYY-MM-DDThh:mm:ss' (cat at the console)"
else
    fail "[1.5] Files: the info file written: $(grep -E '^(\[Trash Info\]|Path=|DeletionDate=)' "$F13_F" | tr '\n' ' ')"
fi
if f13_order "$F13_F" "Files: asks 'Empty the Trash? 3 items will be deleted permanently.' (Empty Trash, Cancel)" \
       "Files: the Trash emptied: 3 items deleted" &&
   [ -z "${F13_TF// /}" ] && [ -z "${F13_TIN// /}" ] && [ "$F13_TGT" = "$F13_TARGET" ] &&
   [ "$F13_FRC" -eq 0 ] && [ -z "$F13_FX" ] && f13_health "$F13_F" "$F13_OF"; then
    pass "[1.5] Files: Empty Trash in Disk mode deletes every item and every info file (the orphan and refused ones too: debugfs, files/ and info/ empty), the link's target unchanged; e2fsck -fn reports nothing; the model's lines equal the kernel's, no panic"
else
    fail "[1.5] Files: Empty Trash on disk: files [$F13_TF] info [$F13_TIN] e2fsck $F13_FRC${F13_FX:+: $F13_FX} $(grep -E '^(EVENTS|MENUS|qmp_desktop)' <<< "$F13_OF" | tr '\n' ' ')"
fi
echo "      [1.5] the Trash and the clipboard (part 5): $(( $(date +%s) - F13_T0 )) s (report only)"

# ---- 1.6a R3 (docs/plans/1.6.md R-9; the R3 pre-code report, sections 5.2 and 6) ----

section "[1.6] R3: Files' \"...\" menu, the narrow window and cut items against tests/desktop_ref.py; the contrast check; the desktop's labels; the spacing and radius tokens"
# build/desktopdump draws, with the kernel's toolkit, the Files window with
# the header's "..." menu open (files_more), 480 dp wide with its buttons
# folded into "..." and the menu open (files_narrow), and Work and Plan.md
# cut, drawn dimmed, in the list and the grid (files_cut, files_cut_grid);
# desktop_ref.py's scene_files_r3 draws the same. Five modes, both pixel
# formats. The colour pairs of those scenes and of desk_icons (a cut item on
# the desktop: its icon's colours mixed towards bg.deep, no token) against
# the Design Guide's section 12, the cut icon's pairs at >= 3:1 as computed
# (the owner's icon rule). desktop_ref.py --labels: the desktop's labels on
# the rendered wallpaper, every cell of the icon column, against `text`
# (rule T), on the selected plate too, the plate's edge and (R3-2, the
# owner's decision) the focus ring in `text` on the plate or bare (rule N);
# --metrics: kernel/display/ui_metrics.h against the guide's section 4.
R3S_T0=$(date +%s)
DREF=$(dirname "$0")/desktop_ref.py
R3S_PAIRS=$OUT/desktop-pairs-r3.txt
rm -f "$R3S_PAIRS"
declare -A R3S_OK=()
# r3s_scene <W> <H> <bytes per pixel> <scene>: the C and Python renderings, compared.
r3s_scene() {
    local a=$OUT/r3-c-$1x$2-$4.ppm b=$OUT/r3-py-$1x$2-$4.ppm n
    rm -f "$a" "$b"
    DESKTOP_PAIRS=$R3S_PAIRS "$OUT/desktopdump" "$1" "$2" "$3" "$4" "$a" 2>&1 | sed 's/^/      /'
    python3 "$DREF" "$1" "$2" "$4" "$b" 2>&1 | sed 's/^/      /'
    n=$(python3 - "$a" "$b" <<'PYEOF' 2>&1
import sys
a, b = open(sys.argv[1], "rb").read(), open(sys.argv[2], "rb").read()
print("same" if a == b and len(a) > 100 else
      "%d bytes differ" % sum(x != y for x, y in zip(a, b)) if len(a) == len(b) else "sizes differ")
PYEOF
)
    echo "      $1x$2x$(($3 * 8)), scene $4: $n"
    [ "$n" = same ] && R3S_OK[$4]=$(( ${R3S_OK[$4]:-0} + 1 ))
}
for mode in "800 600 4" "1024 768 4" "1280 800 3" "1920 1080 4" "2560 1440 4"; do
    for scene in files_more files_narrow files_cut files_cut_grid; do
        # shellcheck disable=SC2086
        r3s_scene $mode $scene
    done
    read -r r3s_w r3s_h r3s_b <<< "$mode"
    DESKTOP_PAIRS=$R3S_PAIRS "$OUT/desktopdump" "$r3s_w" "$r3s_h" "$r3s_b" desk_icons "$OUT/r3-c-desk.ppm" 2>&1 |
        sed 's/^/      /'
done
for scene in files_more files_narrow files_cut files_cut_grid; do
    case $scene in
        files_more) what="the Files window with the header's \"...\" menu open (the folder's rows: New File, Open, Rename, a divider, Show hidden files ticked; at the \"...\" button's right edge, 4 dp below it)" ;;
        files_narrow) what="the Files window 480 dp wide: View and \"...\" kept, the other five header buttons folded into \"...\" from the left (the path field the room left, 115 dp; the grip 48 dp), the \"...\" menu open with the folded buttons first" ;;
        files_cut) what="Work and Plan.md cut in the list: their icons dimmed (0.70 towards the row's colour), one of them selected" ;;
        *) what="Work and Plan.md cut in the grid: their icons dimmed, a selected cell (cell.sel) with the ring" ;;
    esac
    if [ "${R3S_OK[$scene]:-0}" -eq 5 ]; then
        pass "[1.6] R3: the scene $scene in five modes (both pixel formats): $what equals tests/desktop_ref.py's rendering pixel for pixel"
    else
        fail "[1.6] R3: the scene $scene: ${R3S_OK[$scene]:-0} of 5 modes equal (see the lines above)"
    fi
done
R3S_CONTRAST=$(python3 "$DREF" --contrast "$R3S_PAIRS" 2>&1)
printf '%s\n' "$R3S_CONTRAST" | sed 's/^/      /'
if [ "$(printf '%s\n' "$R3S_CONTRAST" | tail -n 1)" = "CONTRAST result: PASS" ] &&
   printf '%s\n' "$R3S_CONTRAST" | grep -qE '^CONTRAST tables: .*; [1-9][0-9]* distinct pairs from 5 scenes \(desk_icons files_cut files_cut_grid files_more files_narrow\)$' &&
   printf '%s\n' "$R3S_CONTRAST" | grep -qE '^CONTRAST pass cut icons >= 3:1: [1-9][0-9]* pairs '; then
    pass "[1.6] R3: contrast: every colour pair the \"...\" menu, the narrow header and the cut items draw (five modes) is a row of the Design Guide's section 12 table with a passing ratio, recomputed from tokens.h; a cut icon on the desktop reaches 3:1 in every pair (the owner's icon rule)"
else
    fail "[1.6] R3: contrast: a colour pair of the R3 scenes is not in section 12, does not pass, or the cut icons' pairs are missing or below 3:1 (see the CONTRAST lines)"
fi
R3S_LABELS=$(python3 "$DREF" --labels 800 600 1024 768 1280 800 1920 1080 2560 1440 2>&1)
printf '%s\n' "$R3S_LABELS" | sed 's/^/      /'
if [ "$(printf '%s\n' "$R3S_LABELS" | tail -n 1)" = "LABELS result: PASS" ] &&
   [ "$(grep -c '^LABELS pass ' <<< "$R3S_LABELS")" -eq 5 ]; then
    pass "[1.6] R3: the desktop's labels on the rendered wallpaper in five modes: in every cell of the icon column, text on the wallpaper and on the selected plate at least 4.5:1, the plate's edge and the focus ring (on the plate or the bare wallpaper) at least 3:1"
else
    fail "[1.6] R3: the desktop's labels: $(grep -E '^LABELS (FAIL|result)' <<< "$R3S_LABELS" | tr '\n' ' ')"
fi
R3S_METRICS=$(python3 "$DREF" --metrics 2>&1)
printf '%s\n' "$R3S_METRICS" | sed 's/^/      /'
if [ "$(printf '%s\n' "$R3S_METRICS" | tail -n 1)" = "METRICS result: PASS (21 defines)" ] &&
   [ "$(grep -c '^METRICS pass ' <<< "$R3S_METRICS")" -eq 6 ]; then
    pass "[1.6] R3: kernel/display/ui_metrics.h equals the Design Guide's section 4: the 7 spacing tokens, the 10 radius tokens (each value and its words) and the 4 named window sizes (21 defines)"
else
    fail "[1.6] R3: the spacing and radius tokens: $(grep -E '^METRICS (FAIL|result)' <<< "$R3S_METRICS" | tr '\n' ' ')"
fi
echo "      [1.6] R3: the static section: $(( $(date +%s) - R3S_T0 )) s (report only)"

section "[1.6] R3: translucent windows, cut items, the \"...\" menu and the narrow window in the real kernel: sessions L1 (1024x768x32) and L2 (800x600x24)"
# Each boot as stage 13's (desktoplog, mouselog, livehome; tests/qmp_desktop.py
# follows every packet and key with desktop_ref.py's model, which draws each
# window translucent the C way: its surface.window and surface.side pixels
# over the background cache by 184/256; since R4, the owner's decision Q7,
# dragged ones too). L1: Files at rest (with no window focused before it:
# the desktop's icons), a title drag (a screen mid-drag, the screen after,
# both translucent; R3's "drawn opaque" and "translucent again" lines gone
# since R4); the Desktop folder's two items cut (dimmed in
# Files and on the desktop: "files: cut", "files: desk cut"), pasted into
# Documents (no cut mark after); a copy (no cut mark); the "..." menu's
# Rename; Back, then Forward (Forward's en flag); the window narrowed to
# 480 dp (its buttons folded into "...", where Copy still copies);
# minimised and restored. L2: Files at 800x600x24 (the 3-byte present) at
# rest and mid-drag.
R3L_T0=$(date +%s)
R3L_L1=$OUT/serial-r3-l1.log
R3L_L2=$OUT/serial-r3-l2.log
R3L_DOC=/home/user/Documents
R3L_DESK=/home/user/Desktop
# r3l_ws <n> <WxH> <qmp_desktop output>: screen n equals the reference.
r3l_ws() { grep -qE "^WSCREEN $1 size=$2 differ=0 " <<< "$3"; }
# r3l_order <log> <line>...: the lines, each exactly, in this order.
r3l_order() {
    local log=$1
    shift
    awk -v want="$(printf '%s\n' "$@")" 'BEGIN { n = split(want, w, "\n"); if (w[n] == "") n--; k = 1 }
         k <= n && $0 == w[k] { k++ } END { exit !(k > n) }' "$log"
}
# r3l_health <log> <output>: the model's window and menu lines equal the
# kernel's, every packet exact, no panic.
r3l_health() {
    grep -qE "^EVENTS predicted=([0-9]+) logged=\1 same=yes$" <<< "$2" &&
        grep -qE "^MENUS predicted=([0-9]+) logged=\1 same=yes$" <<< "$2" &&
        grep -qE "^PACKETS sent=([0-9]+) exact=\1$" <<< "$2" && ! grep -q "qmp_desktop: ERROR" <<< "$2" &&
        [ -s "$1" ] && ! grep -qE "PANIC|FAILED" "$1"
}
# r3l_en <log> <after line> <button>: the en flag of button (ui_files.h's
# part number) in the first state line after <after line>.
r3l_en() {
    awk -v a="$2" -v b="$3" '$0 == a { on = 1; next }
        on && /^files: state / { for (i = 1; i <= NF; i++) if ($i ~ /^en=/) { print substr($i, 4 + b, 1); exit } }' "$1"
}
# r3l_en_after <log> <first line> <after line> <button>: as r3l_en, with
# the first <after line> that comes after <first line>.
r3l_en_after() {
    awk -v f="$2" -v a="$3" -v b="$4" '$0 == f { seen = 1; next } seen && $0 == a { on = 1; next }
        on && /^files: state / { for (i = 1; i <= NF; i++) if ($i ~ /^en=/) { print substr($i, 4 + b, 1); exit } }' "$1"
}
R3L_SETUP="type:mkdir $R3L_DESK/Work{ret}{wait:1}echo hi > $R3L_DESK/notes.txt{ret}{wait:1}echo alpha > $R3L_DOC/a.txt{ret}{wait:1}"
R3L_RDESK2="Files: read $R3L_DESK: 2 entries in 1 holds of at most 16, 2 shown"
R3L_RDOC1="Files: read $R3L_DOC: 1 entries in 1 holds of at most 16, 1 shown"
R3L_RDOC3="Files: read $R3L_DOC: 3 entries in 1 holds of at most 16, 3 shown"
R3L_RDESK0="Files: read $R3L_DESK: 0 entries in 1 holds of at most 16, 0 shown"
desktop_iso "r3l1" "test=desktop livehome desktoplog mouselog" ""
DT_OUT=""
if [ -n "$DT_ISO" ]; then
    DT_UNTIL="" desktop_boot "$R3L_L1" "$DT_ISO" 1024x768 ready rel:-1000,-1000 "type:{ctrl+alt+t}" "$R3L_SETUP" \
        to:min@Console click \
        "kseq:meta_l:down,e,meta_l:up" "wait:Files: read /home/user: 6 entries in 1 holds of at most 16, 6 shown" \
        fsync to:desktop fsync wshot \
        to:title@Files press rel:40,30 fsync wshot release fsync wshot \
        to:fplace@1 click "wait:$R3L_RDESK2" fsync \
        "kseq:ctrl:down,a,ctrl:up" "kseq:ctrl:down,x,ctrl:up" "wait:Files: 2 items cut from $R3L_DESK" fsync wshot \
        to:fplace@2 click "wait:$R3L_RDOC1" \
        "kseq:ctrl:down,v,ctrl:up" "wait:Files: pasted 2 items into $R3L_DOC (move)" "wait:$R3L_RDOC3" fsync wshot \
        to:fitem@2 click "kseq:ctrl:down,c,ctrl:up" "wait:Files: 1 items copied from $R3L_DOC" fsync wshot \
        "to:fbtn@More" click fmenu:mouse fsync wshot "to:row@Rename" click fsync wshot "kseq:esc" fsync \
        "kseq:alt:down,left,alt:up" "wait:$R3L_RDESK0" fsync \
        "kseq:alt:down,right,alt:up" "wait:$R3L_RDOC3" fsync \
        to:edge-right@Files resize:-1000,0 fsync wshot \
        to:fitem@2 click "to:fbtn@More" click fmenu:mouse fsync wshot "to:row@Copy" click \
        "wait:Files: 1 items copied from $R3L_DOC" fsync \
        to:min@Files click fsync to:task@Files click fsync wshot
else : > "$R3L_L1"; fi
R3L_O1=$DT_OUT
grep -E "^(Files: |files: (cut|desk cut) |desktop: (drag|menu Files more))" "$R3L_L1" | head -n 50 | sed 's/^/      /'
grep -E "^(WSCREEN|DRAG|RESIZE|EVENTS|MENUS|PACKETS|qmp_desktop)" <<< "$R3L_O1" | sed 's/^/      L1: /'
if r3l_ws 1 1024x768 "$R3L_O1" &&
   grep -qxF "Files: read /home/user: 6 entries in 1 holds of at most 16, 6 shown" "$R3L_L1"; then
    pass "[1.6] R3: L1: Files at rest is translucent: its surface.window and surface.side pixels over the wallpaper (184/256), text, icons and lines as drawn, the desktop's icons not seen through it; the screen equals tests/desktop_ref.py's pixel for pixel"
else
    fail "[1.6] R3: L1: Files at rest: $(grep -E '^(WSCREEN 1 |qmp_desktop)' <<< "$R3L_O1" | tr '\n' ' ')"
fi
# 1.6a R4 (the owner's decision Q7): CHANGED from "drawn opaque" mid-drag
# and "translucent again" after: Files stays translucent while dragged.
# 1.6a R4-2c (CHANGED): Files opens 16 px higher, centred in the work area
# above the floating bar (696 px high, was 728): the drag ends at (192, 102)
# (was 118); the same 100 px drag, the screens still equal the model's.
if ! grep -q "^desktop: drag: " "$R3L_L1" && grep -qxF "desktop: drag Files to (192, 102) 720x552" "$R3L_L1" &&
   r3l_ws 2 1024x768 "$R3L_O1" && r3l_ws 3 1024x768 "$R3L_O1"; then
    pass "[1.6] R3: L1: a title drag keeps Files translucent (R4, the owner's decision Q7: no 'drawn opaque' or 'translucent again' line; 'desktop: drag Files to (192, 102) 720x552'; the screen mid-drag and the screen after each equal the translucent model)"
else
    fail "[1.6] R3: L1: the drag: $(grep -E "^desktop: drag" "$R3L_L1" | tr '\n' ' ') $(grep -E '^WSCREEN [23] ' <<< "$R3L_O1" | tr '\n' ' ')"
fi
if r3l_order "$R3L_L1" "Files: 2 items cut from $R3L_DESK" "files: cut 0,1" "files: desk cut 1,2" && r3l_ws 4 1024x768 "$R3L_O1"; then
    pass "[1.6] R3: L1: Ctrl+X on the Desktop folder's two items dims them in Files ('files: cut 0,1') and on the desktop ('files: desk cut 1,2'), the screen pixel for pixel"
else
    fail "[1.6] R3: L1: cut items dimmed: $(grep -E '^files: (cut|desk cut) ' "$R3L_L1" | head -n 4 | tr '\n' ' ') $(grep -E '^WSCREEN 4 ' <<< "$R3L_O1")"
fi
if r3l_order "$R3L_L1" "Files: pasted 2 items into $R3L_DOC (move)" "$R3L_RDOC3" &&
   ! awk -v p="Files: pasted 2 items into $R3L_DOC (move)" '$0 == p { on = 1 } on && /^files: (cut|desk cut) / { bad = 1 } END { exit !bad }' "$R3L_L1" &&
   r3l_ws 5 1024x768 "$R3L_O1" && r3l_ws 6 1024x768 "$R3L_O1"; then
    pass "[1.6] R3: L1: after the paste no item is drawn cut (no 'files: cut' or 'files: desk cut' line after it), and a copy (Ctrl+C) dims nothing; both screens pixel for pixel"
else
    fail "[1.6] R3: L1: paste and copy: $(awk -v p="Files: pasted 2 items into $R3L_DOC (move)" '$0 == p { on = 1 } on && /^files: (cut|desk cut) /' "$R3L_L1" | head -n 3 | tr '\n' ' ') $(grep -E '^WSCREEN [56] ' <<< "$R3L_O1" | tr '\n' ' ')"
fi
if grep -qE "^desktop: menu Files more opened by the mouse at \([0-9]+, [0-9]+\) 264x161, greyed 0000 ticked 0000$" "$R3L_L1" &&
   r3l_order "$R3L_L1" "Files: the \"...\" menu: 4 rows (0 folded buttons)" "desktop: menu Files more: Rename chosen" &&
   grep -qxF 'files: field 9 0 1 notes.txt' "$R3L_L1" && r3l_ws 7 1024x768 "$R3L_O1" && r3l_ws 8 1024x768 "$R3L_O1"; then
    pass "[1.6] R3: L1: the header's \"...\" menu (New File, Open, Rename, Show hidden files; 264x161 dp, the screen pixel for pixel) opens by the mouse, and its Rename opens the rename field with the whole name selected"
else
    fail "[1.6] R3: L1: the \"...\" menu: $(grep -E '^(desktop: menu Files more|Files: the "\.\.\." menu|files: field )' "$R3L_L1" | head -n 4 | tr '\n' ' ') $(grep -E '^WSCREEN [78] ' <<< "$R3L_O1" | tr '\n' ' ')"
fi
if [ "$(r3l_en "$R3L_L1" "$R3L_RDESK0" 2)" = 1 ] && [ "$(r3l_en_after "$R3L_L1" "$R3L_RDESK0" "$R3L_RDOC3" 2)" = 0 ] &&
   [ "$(r3l_en "$R3L_L1" "$R3L_RDESK0" 1)" = 1 ]; then
    pass "[1.6] R3: L1: Back (Alt+Left) enables Forward (its en flag 1), Forward (Alt+Right) dims it again at the end of the history (0)"
else
    fail "[1.6] R3: L1: Forward's flag: after Back $(r3l_en "$R3L_L1" "$R3L_RDESK0" 2), after Forward $(r3l_en_after "$R3L_L1" "$R3L_RDESK0" "$R3L_RDOC3" 2)"
fi
if grep -qxF 'Files: the "..." menu: 9 rows (5 folded buttons)' "$R3L_L1" && r3l_ws 9 1024x768 "$R3L_O1" &&
   r3l_ws 10 1024x768 "$R3L_O1" &&
   [ "$(grep -c "^Files: 1 items copied from $R3L_DOC$" "$R3L_L1")" -eq 2 ]; then
    pass "[1.6] R3: L1: Files narrowed to 480 dp keeps View and \"...\" and folds its five other header buttons into \"...\" (the screen pixel for pixel), the menu lists them first (9 rows), and the folded Copy still copies"
else
    fail "[1.6] R3: L1: the narrow window: $(grep -E '^Files: the "\.\.\." menu' "$R3L_L1" | tr '\n' ' ') $(grep -E '^WSCREEN (9|10) ' <<< "$R3L_O1" | tr '\n' ' ')"
fi
if r3l_ws 11 1024x768 "$R3L_O1" && r3l_health "$R3L_L1" "$R3L_O1"; then
    pass "[1.6] R3: L1: minimised and restored, Files is translucent again (the screen pixel for pixel); the model's window and menu lines equal the kernel's, every packet exact, no panic"
else
    fail "[1.6] R3: L1: restored, or the lines: $(grep -E '^(WSCREEN 11 |EVENTS|MENUS|PACKETS|qmp_desktop)' <<< "$R3L_O1" | tr '\n' ' ')"
fi
desktop_iso "r3l2" "test=desktop livehome desktoplog mouselog" "resolution: 800x600x24"
DT_OUT=""
if [ -n "$DT_ISO" ]; then
    DT_UNTIL="" desktop_boot "$R3L_L2" "$DT_ISO" 800x600 ready rel:-1000,-1000 \
        "kseq:meta_l:down,e,meta_l:up" "wait:Files: read /home/user: 6 entries in 1 holds of at most 16, 6 shown" \
        fsync wshot to:title@Files press rel:-30,-10 fsync wshot release fsync wshot
else : > "$R3L_L2"; fi
R3L_O2=$DT_OUT
grep -E "^(Display: framebuffer |desktop: drag)" "$R3L_L2" | head -n 8 | sed 's/^/      /'
grep -E "^(WSCREEN|EVENTS|MENUS|PACKETS|qmp_desktop)" <<< "$R3L_O2" | sed 's/^/      L2: /'
if grep -qE "^Display: framebuffer 800x600x24 " "$R3L_L2" && r3l_ws 1 800x600 "$R3L_O2" && r3l_ws 3 800x600 "$R3L_O2"; then
    pass "[1.6] R3: L2: at 800x600x24 (the 3-byte present) Files is translucent at rest and after a drag, each screen equal to the model pixel for pixel"
else
    fail "[1.6] R3: L2: translucent at 24 bits: $(grep -E '^Display: framebuffer ' "$R3L_L2" | head -n 1) $(grep -E '^WSCREEN [13] ' <<< "$R3L_O2" | tr '\n' ' ')"
fi
# 1.6a R4 (the owner's decision Q7): CHANGED from opaque mid-drag.
# 1.6a R4-2c (CHANGED): at 800x600 the work area above the floating bar is
# 528 px high (was 560), so Files opens 720x528 (was 720x552, which no
# longer fits: its height is cut to the area); the same drag, the screen
# still the model's.
if ! grep -q "^desktop: drag: " "$R3L_L2" && grep -qxF "desktop: drag Files to (10, 0) 720x528" "$R3L_L2" &&
   r3l_ws 2 800x600 "$R3L_O2" && r3l_health "$R3L_L2" "$R3L_O2"; then
    pass "[1.6] R3: L2: mid-drag at 800x600x24 Files stays translucent (R4, the owner's decision Q7: no 'drawn opaque' or 'translucent again' line; 'desktop: drag Files to (10, 0) 720x528'; the screen equals the translucent model); the model's lines equal the kernel's, no panic"
else
    fail "[1.6] R3: L2: the drag or the lines: $(grep -E '^desktop: drag' "$R3L_L2" | tr '\n' ' ') $(grep -E '^(WSCREEN 2 |EVENTS|MENUS|qmp_desktop)' <<< "$R3L_O2" | tr '\n' ' ')"
fi
echo "      [1.6] R3: sessions L1 and L2: $(( $(date +%s) - R3L_T0 )) s (report only)"

# 1.6a R4 (docs/plans/1.6.md, R-14): moved unchanged from part 3, where it
# came after [0.10] usersys (66.2 s in run 51809551219).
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

section "[1.6] R4-2: Files' own window surface: screen-wide at 1024x768 and 1920x1080, its own size at 2560x1440 (maximised: on exposure); dragged partly off the screen and back (sessions F1-F3)"
# 1.6a R4-2 (the owner's option (a), 25 Dec 2026): Files is painted into
# its own surface in the screen's coordinates and drawn from it through the
# blend while copying. Its surface is planned after the Console's and
# before About's, screen-wide (as a resizable window's) where the display
# share has room for it; else (2560x1440 at 128 MiB) at Files' own default
# size, Files drawn on exposure while it is larger (maximised). Partly off
# the screen's left edge Files is drawn on exposure, and painted whole
# again when it is back. Each session as R3's (desktoplog, mouselog,
# livehome; tests/qmp_desktop.py follows every packet and key with
# desktop_ref.py's model). F1 (1024x768): Files opened, dragged 400 px left
# (partly off the screen), every item selected there (Ctrl+A: drawn on
# exposure, the selection shown), dragged back, then 100 px left on the
# screen (painted again: it moved), then a sidebar place clicked (the
# rectangles its paint keeps followed it). F2 (1920x1080) and F3
# (2560x1440): Files opened, maximised (Super+Up; F3: drawn on exposure)
# and restored (Super+Down: from its surface).
R4F_T0=$(date +%s)
R4F_L1=$OUT/serial-r4f-1.log
R4F_L2=$OUT/serial-r4f-2.log
R4F_L3=$OUT/serial-r4f-3.log
R4F_HOME="Files: read /home/user: 6 entries in 1 holds of at most 16, 6 shown"
R4F_DOCS="Files: read /home/user/Documents: 0 entries in 1 holds of at most 16, 0 shown"
desktop_iso "r4f1" "test=desktop livehome desktoplog mouselog" ""
DT_OUT=""
if [ -n "$DT_ISO" ]; then
    DT_UNTIL="" desktop_boot "$R4F_L1" "$DT_ISO" 1024x768 ready rel:-1000,-1000 \
        "kseq:meta_l:down,e,meta_l:up" "wait:$R4F_HOME" fsync wshot \
        to:title@Files press rel:-400,0 fsync wshot release fsync wshot \
        "kseq:ctrl:down,a,ctrl:up" fsync wshot \
        to:title@Files press rel:400,0 release fsync wshot \
        to:title@Files press rel:-100,0 release fsync wshot \
        to:fplace@2 click "wait:$R4F_DOCS" fsync wshot
else : > "$R4F_L1"; fi
R4F_O1=$DT_OUT
grep -E "^(Desktop: (slot 506: window surface Files|window Files)|desktop: drag Files|Files: read )" "$R4F_L1" | head -n 9 | sed 's/^/      /'
grep -E "^(WSCREEN|EVENTS|MENUS|PACKETS|qmp_desktop)" <<< "$R4F_O1" | sed 's/^/      F1: /'
R4F_PT1=$(python3 "$(dirname "$0")/pagetables.py" "$R4F_L1" --label r4f-1)
grep -E "^PAGETABLES_SURFACES" <<< "$R4F_PT1" | sed 's/^/      /'
# 1.6a R4-2c (CHANGED): the work area above the floating bar is 1024x696
# (was 1024x728, above the 40 px bar), so Files' screen-wide surface is
# 696 pages, 1024x696 (was 728 pages, 1024x728); tests/pagetables.py
# still models it (MATCH).
if grep -qE "^Desktop: slot 506: window surface Files at 0xfffffd00[0-9a-f]{8} \(696 pages of free RAM, 1024x696, pitch 4096\), [0-9]+ page tables; " "$R4F_L1" &&
   grep -qE "^PAGETABLES_SURFACES label=r4f-1 cache=present surfaces=Console,Files,About computed=([0-9]+/[0-9]+) logged=\1 MATCH$" <<< "$R4F_PT1" &&
   r3l_ws 1 1024x768 "$R4F_O1"; then
    pass "[1.6] R4-2: F1: at 1024x768 Files has its own surface (696 pages, 1024x696, pitch 4096, after the Console's in slot 506; tests/pagetables.py models it) and is drawn from it: the screen equals tests/desktop_ref.py's pixel for pixel"
else
    fail "[1.6] R4-2: F1: Files' surface: $(grep -E '^Desktop: (slot 506: window surface Files|window Files)' "$R4F_L1" | tr '\n' ' ') $(grep -E '^PAGETABLES_SURFACES' <<< "$R4F_PT1") $(grep -E '^WSCREEN 1 ' <<< "$R4F_O1")"
fi
# 1.6a R4-2c (CHANGED): Files opens centred in the 696 px work area, at
# y 72 (was 88 in 728 px); the same three drags, so each line's y is 72.
if grep -qxF "desktop: drag Files to (-248, 72) 720x552" "$R4F_L1" && grep -qxF "desktop: drag Files to (152, 72) 720x552" "$R4F_L1" &&
   grep -qxF "desktop: drag Files to (52, 72) 720x552" "$R4F_L1" &&
   r3l_ws 2 1024x768 "$R4F_O1" && r3l_ws 3 1024x768 "$R4F_O1" && r3l_ws 4 1024x768 "$R4F_O1" &&
   r3l_ws 5 1024x768 "$R4F_O1" && r3l_ws 6 1024x768 "$R4F_O1"; then
    pass "[1.6] R4-2: F1: Files dragged partly off the screen's left edge ('desktop: drag Files to (-248, 72) 720x552': drawn on exposure there, every item selected there with Ctrl+A), back ('desktop: drag Files to (152, 72) 720x552': painted whole again into its surface) and 100 px left on the screen ('desktop: drag Files to (52, 72) 720x552'): mid-drag, released, selected, back and moved, each screen pixel for pixel"
else
    fail "[1.6] R4-2: F1: the drags: $(grep -E '^desktop: drag Files' "$R4F_L1" | tr '\n' ' ') $(grep -E '^WSCREEN [2-6] ' <<< "$R4F_O1" | tr '\n' ' ')"
fi
# 1.6a R4-2c (CHANGED): the last drag's line at y 72 (was 88), as above.
if r3l_order "$R4F_L1" "desktop: drag Files to (52, 72) 720x552" "$R4F_DOCS" && r3l_ws 7 1024x768 "$R4F_O1" &&
   r3l_health "$R4F_L1" "$R4F_O1"; then
    pass "[1.6] R4-2: F1: after the drags a click on the sidebar's Documents opens it ('$R4F_DOCS'; the rectangles Files' paint keeps followed the window), the screen pixel for pixel; the model's window and menu lines equal the kernel's, every packet exact, no panic"
else
    fail "[1.6] R4-2: F1: the click after the drags, or the lines: $(grep -E '^Files: read /home/user/Documents' "$R4F_L1" | head -n 1) $(grep -E '^(WSCREEN 7 |EVENTS|MENUS|PACKETS|qmp_desktop)' <<< "$R4F_O1" | tr '\n' ' ')"
fi
desktop_iso "r4f2" "test=desktop livehome desktoplog mouselog" "resolution: 1920x1080x32"
DT_OUT=""
if [ -n "$DT_ISO" ]; then
    DT_UNTIL="" desktop_boot "$R4F_L2" "$DT_ISO" 1920x1080 ready rel:-1000,-1000 \
        "kseq:meta_l:down,e,meta_l:up" "wait:$R4F_HOME" fsync wshot \
        "kseq:meta_l:down,up,meta_l:up" fsync wshot "kseq:meta_l:down,down,meta_l:up" fsync wshot
else : > "$R4F_L2"; fi
R4F_O2=$DT_OUT
grep -E "^(Display: framebuffer |Desktop: (slot 506: window surface|window Files))" "$R4F_L2" | head -n 6 | sed 's/^/      /'
grep -E "^(WSCREEN|EVENTS|MENUS|PACKETS|qmp_desktop)" <<< "$R4F_O2" | sed 's/^/      F2: /'
R4F_PT2=$(python3 "$(dirname "$0")/pagetables.py" "$R4F_L2" --label r4f-2)
# r4f_own <log> <pagetables.py's output>: at 2560x1440 (scale 200 %, no
# background cache) Files' surface at its own size (the screen-wide one
# not fitting the share): 720x552 dp = 1440x1104, 1553 pages, after the
# Console's (tests/pagetables.py models it); Files maximised to 2560 px,
# wider than its surface (so drawn on exposure), and restored.
r4f_own() {
    grep -qE "^Desktop: window Files: the screen-wide surface, [0-9]+ pages, does not fit the share: [0-9]+ pages over; its own size tried \(drawn on exposure while larger\)$" "$1" &&
        grep -qE "^Desktop: slot 506: window surface Files at 0xfffffd00[0-9a-f]{8} \(1553 pages of free RAM, 1440x1104, pitch 5760\), [0-9]+ page tables; " "$1" &&
        grep -qE "^PAGETABLES_SURFACES label=r4f-3 cache=absent surfaces=Console,Files computed=([0-9]+/[0-9]+) logged=\1 MATCH$" <<< "$2" &&
        grep -qE "^desktop: maximise Files to \(0, 0\) 2560x[0-9]+$" "$1" && grep -qE "^desktop: unmaximise Files to " "$1"
}
if grep -qE "^Desktop: slot 506: window surface Files at 0xfffffd00[0-9a-f]{8} \([0-9]+ pages of free RAM, 1920x[0-9]+, pitch 7680\), [0-9]+ page tables; " "$R4F_L2" &&
   grep -qE "^Desktop: window About drawn on exposure \(its surface, [0-9]+ pages, does not fit the share: [0-9]+ pages over\)$" "$R4F_L2" &&
   grep -qE "^PAGETABLES_SURFACES label=r4f-2 cache=present surfaces=Console,Files computed=([0-9]+/[0-9]+) logged=\1 MATCH$" <<< "$R4F_PT2" &&
   grep -qE "^desktop: maximise Files to \(0, 0\) 1920x[0-9]+$" "$R4F_L2" && grep -qE "^desktop: unmaximise Files to " "$R4F_L2" &&
   r3l_ws 1 1920x1080 "$R4F_O2" && r3l_ws 2 1920x1080 "$R4F_O2" && r3l_ws 3 1920x1080 "$R4F_O2" &&
   r3l_health "$R4F_L2" "$R4F_O2"; then
    pass "[1.6] R4-2: F2: at 1920x1080 Files' surface is screen-wide (pitch 7680; planned before About's, which no longer fits and is drawn on exposure; tests/pagetables.py models it): Files drawn from it, maximised and restored, each screen pixel for pixel; no panic"
else
    fail "[1.6] R4-2: F2: Files' surface at 1920x1080: $(grep -E '^Desktop: (slot 506: window surface Files|window Files)|^desktop: (un)?maximise Files' "$R4F_L2" | tr '\n' ' ') $(grep -E '^PAGETABLES_SURFACES' <<< "$R4F_PT2") $(grep -E '^(WSCREEN [123] |EVENTS|qmp_desktop)' <<< "$R4F_O2" | tr '\n' ' ')"
fi
desktop_iso "r4f3" "test=desktop livehome desktoplog mouselog" "resolution: 2560x1440x32"
DT_OUT=""
if [ -n "$DT_ISO" ]; then
    DT_UNTIL="" desktop_boot "$R4F_L3" "$DT_ISO" 2560x1440 ready rel:-1000,-1000 \
        "kseq:meta_l:down,e,meta_l:up" "wait:$R4F_HOME" fsync wshot \
        "kseq:meta_l:down,up,meta_l:up" fsync wshot "kseq:meta_l:down,down,meta_l:up" fsync wshot
else : > "$R4F_L3"; fi
R4F_O3=$DT_OUT
grep -E "^(Display: framebuffer |Desktop: (slot 506: window surface|window ))" "$R4F_L3" | head -n 6 | sed 's/^/      /'
grep -E "^(WSCREEN|EVENTS|MENUS|PACKETS|qmp_desktop)" <<< "$R4F_O3" | sed 's/^/      F3: /'
R4F_PT3=$(python3 "$(dirname "$0")/pagetables.py" "$R4F_L3" --label r4f-3)
grep -E "^PAGETABLES_SURFACES" <<< "$R4F_PT3" | sed 's/^/      /'
if r4f_own "$R4F_L3" "$R4F_PT3" && r3l_ws 1 2560x1440 "$R4F_O3" && r3l_ws 2 2560x1440 "$R4F_O3" &&
   r3l_ws 3 2560x1440 "$R4F_O3" && r3l_health "$R4F_L3" "$R4F_O3"; then
    pass "[1.6] R4-2: F3: at 2560x1440 (no background cache there) Files' surface has its own size (1440x1104, 1553 pages; tests/pagetables.py models it): Files drawn from it, maximised to 2560 px (wider than its surface: drawn on exposure, the fallback) and restored (from it again), each screen pixel for pixel; no panic"
else
    fail "[1.6] R4-2: F3: Files at 2560x1440: $(grep -E '^Desktop: (slot 506: window surface Files|window Files)|^desktop: (un)?maximise Files' "$R4F_L3" | tr '\n' ' ') $(grep -E '^PAGETABLES_SURFACES' <<< "$R4F_PT3") $(grep -E '^(WSCREEN [123] |EVENTS|qmp_desktop)' <<< "$R4F_O3" | tr '\n' ' ')"
fi
echo "      [1.6] R4-2: sessions F1-F3: $(( $(date +%s) - R4F_T0 )) s (report only)"

section "[1.6] R4-2: frosted glass: the wallpaper's frosted copy (its log lines at three modes), a window over it at Subtle and Strong, glass off, and the copy refused (sessions G1-G4)"
# 1.6a R4-2 (docs/plans/1.6.md, R-11, R-13 and R-15): translucent windows
# are mixed over the wallpaper's frosted copy (kernel/display/ui_frost.c,
# built once into VM_FX after R1's pages; tests/desktop_ref.py's Frost
# gives the same pixels) at the glass strength the kernel logs ("Desktop:
# glass Medium (184/256)"). Every R3/R4 window screen of the other parts
# now reads the copy at Medium (the changed helper, desktop_ref.see_through).
# Here: the copy's lines on F1-F3's boots (1024x768: 51 pages, 256x192
# cells of 4 px; 1920x1080: 61 pages, 320x180 cells of 6 px; 2560x1440, no
# background cache: off, windows opaque), then one boot each with the test
# options glass=subtle (G1), glass=strong (G2), glass=off (G3: opaque, no
# copy built) and
# glass=nomem (G4: only 8 pages mapped, so ui_frost_build's size guard
# refuses the copy: "frosted copy off", the plain wallpaper seen through,
# as in R3), each with Files opened (Super+E) and its screen compared.
R4G_T0=$(date +%s)
R4G_COPY='\(51 pages, 256x192 cells of 4 px\), [0-9]+ page tables; built in [0-9]+ ticks \([0-9]+ TSC cycles\)$'
R4G_OFF="Desktop: frosted copy off (it needs 51 pages; 8 of 8 mapped in the effects' area): windows see the plain wallpaper"
# r4g_copy <log> <glass line>: the strength line once, then the copy's line
# at 1024x768 at VM_FX_BASE + 8 pages, once, no "frosted copy off" line.
r4g_copy() {
    [ "$(grep -cxF "$2" "$1")" -eq 1 ] &&
    [ "$(grep -cE "^Desktop: frosted copy at 0xfffffd00c01a8000 $R4G_COPY" "$1")" -eq 1 ] &&
    ! grep -q "^Desktop: frosted copy off" "$1"
}
grep -E "^Desktop: (glass|frosted copy)" "$R4F_L1" "$R4F_L2" "$R4F_L3" | sed 's/^/      /'
if r4g_copy "$R4F_L1" "Desktop: glass Medium (184/256)" &&
   grep -qxF "Desktop: glass Medium (184/256)" "$R4F_L2" &&
   grep -qE '^Desktop: frosted copy at 0xfffffd00c01a8000 \(61 pages, 320x180 cells of 6 px\), [0-9]+ page tables; built in [0-9]+ ticks \([0-9]+ TSC cycles\)$' "$R4F_L2" &&
   grep -qxF "Desktop: frosted copy off (no background cache): windows opaque" "$R4F_L3" &&
   ! grep -q "^Desktop: frosted copy at " "$R4F_L3"; then
    pass "[1.6] R4-2: G: the frosted copy is built at the desktop's start at the default Medium (184/256): at 1024x768 at VM_FX_BASE + 8 pages (51 pages, 256x192 cells of 4 px), at 1920x1080 (61 pages, 320x180 cells of 6 px); at 2560x1440 (no background cache) it is off and windows are opaque; F1-F3's window screens (above) read it pixel for pixel"
else
    fail "[1.6] R4-2: G: the frosted copy's lines: $(grep -hE '^Desktop: (glass|frosted copy)' "$R4F_L1" "$R4F_L2" "$R4F_L3" | tr '\n' ' ')"
fi
R4G_N=0
for R4G_K in subtle strong off nomem; do
    R4G_N=$((R4G_N + 1))
    R4G_L=$OUT/serial-r4g-$R4G_N.log
    desktop_iso "r4g$R4G_N" "test=desktop livehome desktoplog mouselog glass=$R4G_K" ""
    DT_OUT=""
    if [ -n "$DT_ISO" ]; then
        DT_UNTIL="" desktop_boot "$R4G_L" "$DT_ISO" 1024x768 ready rel:-1000,-1000 \
            "kseq:meta_l:down,e,meta_l:up" "wait:$R4F_HOME" fsync wshot
    else : > "$R4G_L"; fi
    grep -E "^Desktop: (glass|frosted copy)" "$R4G_L" | sed 's/^/      /'
    grep -E "^(WSCREEN|EVENTS|MENUS|PACKETS|qmp_desktop)" <<< "$DT_OUT" | sed "s/^/      G$R4G_N: /"
    eval "R4G_O$R4G_N=\$DT_OUT"
done
if r4g_copy "$OUT/serial-r4g-1.log" "Desktop: glass Subtle (220/256)" && r3l_ws 1 1024x768 "$R4G_O1" &&
   r3l_health "$OUT/serial-r4g-1.log" "$R4G_O1"; then
    pass "[1.6] R4-2: G1: glass=subtle: Files over the frosted copy at Subtle (220/256), the screen pixel for pixel; no panic"
else
    fail "[1.6] R4-2: G1: glass=subtle: $(grep -E '^Desktop: (glass|frosted copy)' "$OUT/serial-r4g-1.log" | tr '\n' ' ') $(grep -E '^(WSCREEN 1 |qmp_desktop)' <<< "$R4G_O1" | tr '\n' ' ')"
fi
if r4g_copy "$OUT/serial-r4g-2.log" "Desktop: glass Strong (160/256)" && r3l_ws 1 1024x768 "$R4G_O2" &&
   r3l_health "$OUT/serial-r4g-2.log" "$R4G_O2"; then
    pass "[1.6] R4-2: G2: glass=strong: Files over the frosted copy at Strong (160/256, the owner's 0.625), the screen pixel for pixel; no panic"
else
    fail "[1.6] R4-2: G2: glass=strong: $(grep -E '^Desktop: (glass|frosted copy)' "$OUT/serial-r4g-2.log" | tr '\n' ' ') $(grep -E '^(WSCREEN 1 |qmp_desktop)' <<< "$R4G_O2" | tr '\n' ' ')"
fi
if grep -qxF "Desktop: glass off (test option glass=off): windows opaque" "$OUT/serial-r4g-3.log" &&
   ! grep -q "^Desktop: glass [SM]" "$OUT/serial-r4g-3.log" && ! grep -q "^Desktop: frosted copy" "$OUT/serial-r4g-3.log" &&
   r3l_ws 1 1024x768 "$R4G_O3" && r3l_health "$OUT/serial-r4g-3.log" "$R4G_O3"; then
    pass "[1.6] R4-2: G3: glass=off: no frosted copy built (its pages kept free) and Files opaque (nothing seen through), the screen pixel for pixel; no panic"
else
    fail "[1.6] R4-2: G3: glass=off: $(grep -E '^Desktop: (glass|frosted copy)' "$OUT/serial-r4g-3.log" | tr '\n' ' ') $(grep -E '^(WSCREEN 1 |qmp_desktop)' <<< "$R4G_O3" | tr '\n' ' ')"
fi
if grep -qxF "Desktop: glass Medium (184/256)" "$OUT/serial-r4g-4.log" &&
   [ "$(grep -cxF "$R4G_OFF" "$OUT/serial-r4g-4.log")" -eq 1 ] &&
   ! grep -q "^Desktop: frosted copy at " "$OUT/serial-r4g-4.log" && r3l_ws 1 1024x768 "$R4G_O4" &&
   r3l_health "$OUT/serial-r4g-4.log" "$R4G_O4"; then
    pass "[1.6] R4-2: G4: glass=nomem: the copy refused by ui_frost_build's size guard ('$R4G_OFF'), Files over the plain wallpaper at Medium as in R3, the screen pixel for pixel; no panic"
else
    fail "[1.6] R4-2: G4: glass=nomem: $(grep -E '^Desktop: (glass|frosted copy)' "$OUT/serial-r4g-4.log" | tr '\n' ' ') $(grep -E '^(WSCREEN 1 |qmp_desktop)' <<< "$R4G_O4" | tr '\n' ' ')"
fi
echo "      [1.6] R4-2: sessions G1-G4: $(( $(date +%s) - R4G_T0 )) s (report only)"

section "[1.6] R4-2c: the floating taskbar over the frosted copy at Subtle, Medium and Strong against tests/desktop_ref.py, and its contrast check"
# build/desktopdump draws, with the kernel's toolkit, the Glow wallpaper,
# its frosted copy (ui_frost.c) and the floating taskbar over it at each
# glass strength (taskglass_subtle 220, taskglass_medium 184,
# taskglass_strong 160): Files and Console fixed, About open (its slate
# tile and open dot), the pointer on the Console tile (magnified, its name
# plate shown), the two-line clock (09:41, 1 Dec); desktop_ref.py's
# scene_taskglass draws the same from the rules. Five modes, both pixel
# formats. The colour pairs against the Design Guide's section 12 (the
# bar's mixed colours stand for surface.bar: UI_TRACE_UNDER), the tiles'
# white edges and the ring at 3:1 as computed; the same pairs over every
# frosted pixel at each strength are the unit suite test_ui_contrast's.
R4N_T0=$(date +%s)
R4N_PAIRS=$OUT/desktop-pairs-r4n.txt
rm -f "$R4N_PAIRS"
declare -A R4N_OK=()
# r4n_scene <W> <H> <bytes per pixel> <scene>: the C and Python renderings, compared.
r4n_scene() {
    local a=$OUT/r4n-c-$1x$2-$4.ppm b=$OUT/r4n-py-$1x$2-$4.ppm n
    rm -f "$a" "$b"
    DESKTOP_PAIRS=$R4N_PAIRS "$OUT/desktopdump" "$1" "$2" "$3" "$4" "$a" 2>&1 | sed 's/^/      /'
    python3 "$DREF" "$1" "$2" "$4" "$b" 2>&1 | sed 's/^/      /'
    n=$(python3 - "$a" "$b" <<'PYEOF' 2>&1
import sys
a, b = open(sys.argv[1], "rb").read(), open(sys.argv[2], "rb").read()
print("same" if a == b and len(a) > 100 else
      "%d bytes differ" % sum(x != y for x, y in zip(a, b)) if len(a) == len(b) else "sizes differ")
PYEOF
)
    echo "      $1x$2x$(($3 * 8)), scene $4: $n"
    [ "$n" = same ] && R4N_OK[$4]=$(( ${R4N_OK[$4]:-0} + 1 ))
}
for mode in "800 600 4" "1024 768 4" "1280 800 3" "1920 1080 4" "2560 1440 4"; do
    for scene in taskglass_subtle taskglass_medium taskglass_strong; do
        # shellcheck disable=SC2086
        r4n_scene $mode $scene
    done
done
for scene in taskglass_subtle taskglass_medium taskglass_strong; do
    case $scene in
        taskglass_subtle) what="Subtle (220/256)" ;;
        taskglass_medium) what="Medium (184/256, the default)" ;;
        *) what="Strong (160/256)" ;;
    esac
    if [ "${R4N_OK[$scene]:-0}" -eq 5 ]; then
        pass "[1.6] R4-2c: the scene $scene in five modes (both pixel formats): the floating taskbar over the frosted copy at $what (the M, the separator, Files and Console fixed, About's slate tile with its open dot, the Console tile magnified with its name plate, the two-line clock) equals tests/desktop_ref.py's rendering pixel for pixel"
    else
        fail "[1.6] R4-2c: the scene $scene: ${R4N_OK[$scene]:-0} of 5 modes equal (see the lines above)"
    fi
done
R4N_CONTRAST=$(python3 "$DREF" --contrast "$R4N_PAIRS" 2>&1)
printf '%s\n' "$R4N_CONTRAST" | sed 's/^/      /'
if [ "$(printf '%s\n' "$R4N_CONTRAST" | tail -n 1)" = "CONTRAST result: PASS" ] &&
   printf '%s\n' "$R4N_CONTRAST" | grep -qE '^CONTRAST tables: .*; [1-9][0-9]* distinct pairs from 3 scenes \(taskglass_medium taskglass_strong taskglass_subtle\)$' &&
   printf '%s\n' "$R4N_CONTRAST" | grep -qE '^CONTRAST pass tile edges >= 3:1: ' &&
   printf '%s\n' "$R4N_CONTRAST" | grep -qE '^CONTRAST pass the bar.s outline '; then
    pass "[1.6] R4-2c: contrast: every colour pair the floating taskbar draws over the frosted copy at the three strengths (five modes) is a row of the Design Guide's section 12 table with a passing ratio (the clock's time and date on surface.bar, the tiles' white icons), the tiles' white edges at 3:1 or more, the bar's outline counted"
else
    fail "[1.6] R4-2c: contrast: a colour pair of the taskglass scenes is not in section 12, does not pass, or the tile edges or the outline are missing (see the CONTRAST lines)"
fi
echo "      [1.6] R4-2c: the static section: $(( $(date +%s) - R4N_T0 )) s (report only)"

section "[1.6] R4-2c: the floating taskbar in the real kernel: magnify under the pointer and the keyboard focus, the name plate, a fixed tile opens Files, the open dot (sessions N1 at 1024x768x32 and N3 at 800x600x24)"
# Each boot as R3's L1 (desktoplog, mouselog, livehome; tests/qmp_desktop.py
# follows every packet and key with desktop_ref.py's model, whose WM.dock()
# magnifies the tile under the pointer or the keyboard focus, instantly on
# test boots). N1: the pointer on the Files tile (magnified, its name
# plate), on the Console tile, then away (the dock at rest); Super+T and
# Right (the focus magnifies as the pointer does), Esc; a click on the
# Files tile opens Files (the open dot under its tile); Files minimised
# (the dot at half strength). N3: the bar and the two-line clock at
# 800x600x24 (the 3-byte present), at rest and with the Console tile
# magnified.
R4N2_T0=$(date +%s)
R4N_L1=$OUT/serial-r4n-1.log
R4N_L3=$OUT/serial-r4n-3.log
# The name plates' exact lines (read from a WSL trial boot of these
# sessions, whose screens all equalled the model's, differ=0).
# 1.6a R4-3 (CHANGED): 21 px further left (the App grid button after the
# tiles widens the centred bar by 42 dp); read again from a WSL boot whose
# screens all equalled the model's (were 470, 501 and 389).
R4N_TIP_FILES="desktop: tooltip 'Files' shown at (449, 655) 44x28"
R4N_TIP_CONSOLE="desktop: tooltip 'Console' shown at (480, 655) 66x28"
R4N_TIP_CONSOLE3="desktop: tooltip 'Console' shown at (368, 487) 66x28"
desktop_iso "r4n1" "test=desktop livehome desktoplog mouselog" ""
DT_OUT=""
if [ -n "$DT_ISO" ]; then
    DT_UNTIL="" desktop_boot "$R4N_L1" "$DT_ISO" 1024x768 ready rel:-1000,-1000 \
        to:tbtn@0 "wait:desktop: taskbar pin Files: hover" fsync wshot \
        to:tbtn@1 "wait:desktop: taskbar pin Console: hover" fsync wshot \
        to:desktop "wait:desktop: tooltip hidden" fsync wshot \
        "kseq:meta_l:down,t,meta_l:up" "wait:desktop: taskbar focus 0 'Files'" fsync wshot \
        "kseq:right" "wait:desktop: taskbar focus 1 'Console'" fsync wshot \
        "kseq:esc" "wait:desktop: taskbar focus left" fsync \
        to:tbtn@0 click "wait:Taskbar: 'Files' opened (a fixed tile)" \
        "wait:Files: read /home/user: 6 entries in 1 holds of at most 16, 6 shown" fsync wshot \
        to:min@Files click fsync wshot
else : > "$R4N_L1"; fi
R4N_O1=$DT_OUT
grep -E "^(Taskbar: |desktop: (taskbar (pin|focus)|tooltip|shortcut Super\+T|minimise))" "$R4N_L1" | head -n 40 | sed 's/^/      /'
grep -E "^(WSCREEN|EVENTS|MENUS|PACKETS|qmp_desktop)" <<< "$R4N_O1" | sed 's/^/      N1: /'
# The magnify is instant on a test boot (its own line: the 14-tick ease
# would be over before any screenshot, so the screens cannot show it).
if grep -qxF "desktop: dock magnify instant (a test boot)" "$R4N_L1" &&
   r3l_order "$R4N_L1" "desktop: taskbar pin Files: hover" "$R4N_TIP_FILES" && r3l_ws 1 1024x768 "$R4N_O1"; then
    pass "[1.6] R4-2c: N1: the magnify instant on this test boot (logged); the pointer on the Files tile magnifies it (Medium, 1.5) about its rest centre, its neighbours less, the bar widening both ways, and shows its name plate at once ('$R4N_TIP_FILES'); the screen equals tests/desktop_ref.py's pixel for pixel"
else
    fail "[1.6] R4-2c: N1: the magnify's mode or the Files tile on hover: $(grep -E "^desktop: (dock magnify|taskbar pin Files|tooltip 'Files')" "$R4N_L1" | head -n 3 | tr '\n' ' ') $(grep -E '^(WSCREEN 1 |qmp_desktop)' <<< "$R4N_O1" | tr '\n' ' ')"
fi
if r3l_order "$R4N_L1" "desktop: taskbar pin Console: hover" "$R4N_TIP_CONSOLE" "desktop: tooltip hidden" &&
   r3l_ws 2 1024x768 "$R4N_O1" && r3l_ws 3 1024x768 "$R4N_O1"; then
    pass "[1.6] R4-2c: N1: moved to the Console tile, the magnify and the plate follow ('$R4N_TIP_CONSOLE'); away from the bar the dock is back at rest and the plate hidden; both screens pixel for pixel"
else
    fail "[1.6] R4-2c: N1: the Console tile, then away: $(grep -E "^desktop: (taskbar pin Console|tooltip)" "$R4N_L1" | head -n 4 | tr '\n' ' ') $(grep -E '^WSCREEN [23] ' <<< "$R4N_O1" | tr '\n' ' ')"
fi
if r3l_order "$R4N_L1" "desktop: shortcut Super+T" "desktop: taskbar focus 0 'Files'" "$R4N_TIP_FILES" \
       "desktop: taskbar focus 1 'Console'" "$R4N_TIP_CONSOLE" "desktop: taskbar focus left" &&
   r3l_ws 4 1024x768 "$R4N_O1" && r3l_ws 5 1024x768 "$R4N_O1"; then
    pass "[1.6] R4-2c: N1: Super+T focuses the Files tile and Right the Console tile: the focused tile magnified as under the pointer, with its ring and plate (both screens pixel for pixel); Esc leaves the taskbar"
else
    fail "[1.6] R4-2c: N1: the keyboard focus: $(grep -E '^desktop: (shortcut Super\+T|taskbar focus|tooltip)' "$R4N_L1" | head -n 8 | tr '\n' ' ') $(grep -E '^WSCREEN [45] ' <<< "$R4N_O1" | tr '\n' ' ')"
fi
if r3l_order "$R4N_L1" "desktop: taskbar focus left" "Taskbar: 'Files' opened (a fixed tile)" \
       "Files: read /home/user: 6 entries in 1 holds of at most 16, 6 shown" && r3l_ws 6 1024x768 "$R4N_O1"; then
    pass "[1.6] R4-2c: N1: a click on the fixed Files tile opens Files ('Taskbar: 'Files' opened (a fixed tile)'); its open dot under the tile, the tile still magnified under the pointer; the screen pixel for pixel"
else
    fail "[1.6] R4-2c: N1: the Files tile's click: $(grep -E "^(Taskbar: 'Files'|Files: read /home/user)" "$R4N_L1" | head -n 2 | tr '\n' ' ') $(grep -E '^WSCREEN 6 ' <<< "$R4N_O1")"
fi
if r3l_ws 7 1024x768 "$R4N_O1" && r3l_health "$R4N_L1" "$R4N_O1"; then
    pass "[1.6] R4-2c: N1: Files minimised: its open dot at half strength under the Files tile, the dock at rest (the screen pixel for pixel); the model's window and menu lines equal the kernel's, every packet exact, no panic"
else
    fail "[1.6] R4-2c: N1: minimised, or the lines: $(grep -E '^(WSCREEN 7 |EVENTS|MENUS|PACKETS|qmp_desktop)' <<< "$R4N_O1" | tr '\n' ' ')"
fi
desktop_iso "r4n3" "test=desktop livehome desktoplog mouselog" "resolution: 800x600x24"
DT_OUT=""
if [ -n "$DT_ISO" ]; then
    DT_UNTIL="" desktop_boot "$R4N_L3" "$DT_ISO" 800x600 ready rel:-1000,-1000 fsync wshot \
        to:tbtn@1 "wait:desktop: taskbar pin Console: hover" fsync wshot
else : > "$R4N_L3"; fi
R4N_O3=$DT_OUT
grep -E "^(Display: framebuffer |desktop: (taskbar pin|tooltip))" "$R4N_L3" | head -n 6 | sed 's/^/      /'
grep -E "^(WSCREEN|EVENTS|MENUS|PACKETS|qmp_desktop)" <<< "$R4N_O3" | sed 's/^/      N3: /'
if grep -qE "^Display: framebuffer 800x600x24 " "$R4N_L3" && r3l_ws 1 800x600 "$R4N_O3" && r3l_ws 2 800x600 "$R4N_O3" &&
   grep -qxF "$R4N_TIP_CONSOLE3" "$R4N_L3" && r3l_health "$R4N_L3" "$R4N_O3"; then
    pass "[1.6] R4-2c: N3: at 800x600x24 (the 3-byte present) the floating bar and the two-line clock at rest, and the Console tile magnified with its plate ('$R4N_TIP_CONSOLE3'), each screen equal to the model pixel for pixel; no panic"
else
    fail "[1.6] R4-2c: N3: at 800x600x24: $(grep -E '^(Display: framebuffer |desktop: tooltip)' "$R4N_L3" | head -n 2 | tr '\n' ' ') $(grep -E '^(WSCREEN|qmp_desktop)' <<< "$R4N_O3" | tr '\n' ' ')"
fi
echo "      [1.6] R4-2c: sessions N1 and N3: $(( $(date +%s) - R4N2_T0 )) s (report only)"

# 1.6a R4-2c (docs/plans/1.6.md, R-14): moved unchanged from part static,
# where it came after the Console window's scenes (27.7 s in run
# 51908074328), for part static's headroom. DREF and build/desktopdump are
# this part's own (the Makefile's test-shard rule builds desktopdump for
# part 10).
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
   [ "$(printf '%s\n' "$CONTRAST5" | grep -c '^CONTRAST carried pass ')" -eq 5 ]; then
    # 1.6a R4-3 (CHANGED): 5 carried pairs (were 4): the M panel is
    # surface.window since R4-3 (it was surface), so menu_key's and
    # menu_hover's selected tile adds surface.active on surface.window,
    # carried by its accent ring in the same scene as every other.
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

# 1.6a R4-2c-3 (the owner's fix B, 26 Dec 2026, as R-14): moved unchanged
# from part static, where it came after the M panel's scenes (15.4 s in run
# 51960118046), for part static's headroom. DREF and build/desktopdump are
# this part's own.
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

# ---- 1.6a R4-3a (the owner's Q6, 26 Dec 2026): moved unchanged from part
# static, to keep part static's wall under its line before R4-3b adds the
# new M panel and App grid scenes here; scripts/static-t2.sh reads it here ----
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
# 1.6a R4-3 (CHANGED, the owner's Q1, Q5', Q7-Q9): the panel is style 1
# (Grid) at Medium, 560 x 672 dp, centred above the floating taskbar: the
# search field on top (nothing typed), "Pinned" and "All apps", the
# tiles, the footer (the avatar and "user" left, Power... right); no
# header row; the taskbar shows the App grid button after the tiles.
# panel_ring's pages: 3 rows, 18 tiles a page, at 800x600 (512 px high);
# 5 rows, 30 a page, at 1024x768 and 1280x800; 4 rows, 24 a page, at
# 1920x1080 and 2560x1440 (the height fitted above the bar); page 2 of 2
# in every mode. The pass conditions are unchanged (each scene equal to
# the model's rendering, the pairs in section 12).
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

# ---- 1.6a R4-3 (the owner's GO on Q1-Q9, 26 Dec 2026; all of R4-3's new
# QEMU checks are in this part, none in part static) ----
section "[1.6] R4-3: the M panel at each size, its search and All apps, the App grid and its button against tests/desktop_ref.py, and their contrast check"
# build/desktopdump draws, with the kernel's toolkit, and desktop_ref.py
# draws from the rules (one run a mode, --many: the Glow drawn once):
# panel_small and panel_large (the M panel at Small, 480 x 560 dp, and
# Large, 640 x 680 dp, centred above the bar, Files with the ring),
# panel_search ("co" typed, the field focused: Console alone under "Apps",
# the first match with the ring)
# and panel_allapps (All apps selected by the keyboard, the ring), each
# over the taskbar with the M button open; apps_hover and apps_pressed
# (the taskbar with the App grid button on hover, and pressed: its fill
# and accent line); and the App grid (ui_appgrid.h) over the Glow's
# frosted copy dimmed toward bg.deep at 0.55, the taskbar over the same
# copy at Medium with the App grid button open: appgrid (as the mouse
# opens it, nothing selected), appgrid_key (by the keyboard, Files with
# its plate and ring), appgrid_search ("co" typed, the field focused),
# appgrid_none ("zz": "No apps match"), appgrid_nosearch (search off: no
# field) and appgrid_plain (no backdrop: the Glow dimmed in place, as
# glass=off draws it). 5 x 3 cells a page at 800x600, 6 x 4 in the other
# modes. Five modes, both pixel formats; the colour pairs against the
# Design Guide's section 12 (their own pairs file).
R43S_T0=$(date +%s)
R43S_PAIRS=$OUT/desktop-pairs-r43.txt
R43S_SCENES="panel_small panel_large panel_search panel_allapps apps_hover apps_pressed appgrid appgrid_key appgrid_search appgrid_none appgrid_nosearch appgrid_plain"
rm -f "$R43S_PAIRS"
declare -A R43S_OK=()
for mode in "800 600 4" "1024 768 4" "1280 800 3" "1920 1080 4" "2560 1440 4"; do
    read -r r43s_w r43s_h r43s_b <<< "$mode"
    r43s_dir=$OUT/r43s-$r43s_w
    rm -rf "$r43s_dir"
    mkdir -p "$r43s_dir"
    for scene in $R43S_SCENES; do
        DESKTOP_PAIRS=$R43S_PAIRS "$OUT/desktopdump" "$r43s_w" "$r43s_h" "$r43s_b" "$scene" "$r43s_dir/c-$scene.ppm" 2>&1 |
            sed 's/^/      /'
    done
    t0=$(date +%s)
    # shellcheck disable=SC2086
    python3 "$DREF" "$r43s_w" "$r43s_h" --many "$r43s_dir" $R43S_SCENES 2>&1 | sed 's/^/      /'
    echo "      ${r43s_w}x$r43s_h: the references in $(( $(date +%s) - t0 )) s"
    for scene in $R43S_SCENES; do
        n=$(python3 - "$r43s_dir/c-$scene.ppm" "$r43s_dir/py-$scene.ppm" <<'PYEOF' 2>&1
import sys
a, b = open(sys.argv[1], "rb").read(), open(sys.argv[2], "rb").read()
print("same" if a == b and len(a) > 100 else
      "%d bytes differ" % sum(x != y for x, y in zip(a, b)) if len(a) == len(b) else "sizes differ")
PYEOF
)
        echo "      ${r43s_w}x${r43s_h}x$((r43s_b * 8)), scene $scene: $n"
        [ "$n" = same ] && R43S_OK[$scene]=$(( ${R43S_OK[$scene]:-0} + 1 ))
    done
done
for scene in $R43S_SCENES; do
    case $scene in
        panel_small) what="the M panel at Small (480 x 560 dp) centred above the bar, Files with the ring" ;;
        panel_large) what="the M panel at Large (640 x 680 dp, as tall as fits) centred above the bar, Files with the ring" ;;
        panel_search) what="the M panel with \"co\" typed and the field focused (its 2 dp accent edge and caret): \"Apps\" and Console alone, the first match with the ring" ;;
        panel_allapps) what="the M panel with All apps selected by the keyboard (its fill and ring)" ;;
        apps_hover) what="the taskbar with the App grid button on hover (its surface.active fill, the white grid icon)" ;;
        apps_pressed) what="the taskbar with the App grid button pressed (its fill and the accent line under the icon)" ;;
        appgrid) what="the App grid as the mouse opens it (the frosted copy dimmed at 0.55, the field, Files, Console and About, nothing selected) under the taskbar with the button open" ;;
        appgrid_key) what="the App grid as the keyboard opens it (Files with its plate and ring)" ;;
        appgrid_search) what="the App grid with \"co\" typed and the field focused: Console alone, with its plate and ring" ;;
        appgrid_none) what="the App grid with \"zz\" typed: \"No apps match\"" ;;
        appgrid_nosearch) what="the App grid with search off (no field)" ;;
        *) what="the App grid with no backdrop (the Glow dimmed in place, the bar translucent over it)" ;;
    esac
    if [ "${R43S_OK[$scene]:-0}" -eq 5 ]; then
        pass "[1.6] R4-3: the scene $scene in five modes (both pixel formats): $what equals tests/desktop_ref.py's rendering pixel for pixel"
    else
        fail "[1.6] R4-3: the scene $scene: ${R43S_OK[$scene]:-0} of 5 modes equal (see the lines above)"
    fi
done
R43S_CONTRAST=$(python3 "$DREF" --contrast "$R43S_PAIRS" 2>&1)
printf '%s\n' "$R43S_CONTRAST" | sed 's/^/      /'
if [ "$(printf '%s\n' "$R43S_CONTRAST" | tail -n 1)" = "CONTRAST result: PASS" ] &&
   printf '%s\n' "$R43S_CONTRAST" | grep -qE '^CONTRAST tables: .*; [1-9][0-9]* distinct pairs from 12 scenes \(appgrid appgrid_key appgrid_none appgrid_nosearch appgrid_plain appgrid_search apps_hover apps_pressed panel_allapps panel_large panel_search panel_small\)$'; then
    pass "[1.6] R4-3: contrast: every colour pair the M panel's sizes, its search and All apps, the App grid and its button draw (five modes) is a row of the Design Guide's section 12 table with a passing ratio, recomputed from tokens.h"
else
    fail "[1.6] R4-3: contrast: a colour pair of the R4-3 scenes is not in the Design Guide's section 12 table, does not pass, or a carried fill lacks its mark (see the CONTRAST lines)"
fi
echo "      [1.6] R4-3: the static section: $(( $(date +%s) - R43S_T0 )) s (report only)"

section "[1.6] R4-3: the M panel's search, All apps, the App grid and its button in the real kernel: sessions N2 (1024x768x32), N4 (800x600x24, mpanel=small) and N5 (search=nomem)"
# Each boot as R4-2c's N1 (desktoplog, mouselog, livehome; tests/
# qmp_desktop.py follows every packet and key with desktop_ref.py's model,
# whose Menus class holds the App grid's rules, ui_menus.h's; R4-2c's
# sessions are N1 and N3, so these are N2, N4 and N5). N2: the pointer on
# the App grid button (hover), a click opens the App grid (by the mouse,
# nothing selected), the pointer on Console's item selects it; "co" typed
# goes into the grid's field (type-to-search: Console alone, then
# selected as by the keyboard: the owner's rule "typing wins"); Esc clears
# the query, Esc again closes the grid. The Super key opens the M panel,
# "con" typed filters it (no click on the field) and Enter opens the
# Console. The Super key again, "x" (no app matches), Esc clears, Esc
# closes. The Super key, Tab to All apps, Enter: the App grid opens by the
# keyboard (Files with the ring); Right twice and Enter open About (the
# grid closes, a row chosen). A click on the button opens the grid, a
# click on an empty cell closes it; the button opens and closes it. The M
# button, then Power...: the Power dialog opens; Esc. N4: at 800x600x24
# (the 3-byte present) with mpanel=small: the App grid 5 x 3 a page, the
# M panel at Small (480 x 512, as tall as fits). N5: search=nomem (the
# state page refused): the line, no field in the panel or the grid,
# typing ignored, Esc closes the grid at once. A key step (kseq) waits
# itself for every line the model predicts from its keys and moves the
# sync point to the last of them, so no "wait:" follows a key step (a wait
# for an earlier line of the same keys would start after it: the first WSL
# trial's N2, N4 and N5 stopped so); a "wait:" matches a whole line, never
# a prefix; the checks below read the lines.
R43N_T0=$(date +%s)
R43N_L2=$OUT/serial-r43n-2.log
R43N_L4=$OUT/serial-r43n-4.log
R43N_L5=$OUT/serial-r43n-5.log
R43N_PANEL="desktop: menu M panel opened by the Super key at (232, 16) 560x672, 3 tiles, Files selected"
desktop_iso "r43n2" "test=desktop livehome desktoplog mouselog" ""
# The Console window N2 opens is drawn from the kernel's cell grid (--shadow).
R43N_SHV=$(nm "$OUT/madire.elf" | awk '$3 == "vga_shadow" { print $1 }')
R43N_SHP=$(printf '0x%x' $(( 0x${R43N_SHV:-0} - 0xffffffff80000000 )))
DT_OUT=""
if [ -n "$DT_ISO" ]; then
    DT_UNTIL="" desktop_boot "$R43N_L2" "$DT_ISO" 1024x768 ready rel:-1000,-1000 \
        to:apps "wait:desktop: App grid button: hover" fsync wshot \
        click "wait:desktop: App grid opened by the mouse, 3 apps, 6 x 4 a page" fsync wshot \
        to:gitem@Console "wait:desktop: App grid: Console selected (the pointer)" fsync wshot \
        "kseq:c,o" fsync wshot "kseq:esc" fsync "kseq:esc" fsync wshot \
        "kseq:meta_l" "kseq:c,o,n" fsync wshot "kseq:ret" fsync wshot \
        "kseq:meta_l" "kseq:x" "kseq:esc" "kseq:esc" fsync \
        "kseq:meta_l" "kseq:tab" "kseq:ret" fsync wshot "kseq:right,right" "kseq:ret" fsync wshot \
        to:apps click "wait:desktop: App grid opened by the mouse, 3 apps, 6 x 4 a page" \
        rel:0,-300 click "wait:desktop: App grid closed (a click outside)" fsync \
        to:apps click "wait:desktop: App grid opened by the mouse, 3 apps, 6 x 4 a page" \
        click "wait:desktop: App grid closed (the App grid button)" fsync wshot \
        to:m click "to:row@Power..." click "wait:desktop: dialog Power opened at (332, 262) 360x172, Cancel focused" \
        fsync wshot "kseq:esc" fsync \
        --shadow "$R43N_SHP"
else : > "$R43N_L2"; fi
R43N_O2=$DT_OUT
grep -E "^desktop: (App grid|menu M panel|dialog Power (opened|closed)|open (Console|About) )" "$R43N_L2" | head -n 70 | sed 's/^/      /'
grep -E "^(WSCREEN|EVENTS|MENUS|PACKETS|qmp_desktop)" <<< "$R43N_O2" | sed 's/^/      N2: /'
if r3l_order "$R43N_L2" "desktop: App grid button: hover" "desktop: App grid button: pressed" \
       "desktop: App grid opened by the mouse, 3 apps, 6 x 4 a page" "desktop: App grid button: open" &&
   r3l_ws 1 1024x768 "$R43N_O2" && r3l_ws 2 1024x768 "$R43N_O2"; then
    pass "[1.6] R4-3: N2: the App grid button after the tiles shows its hover, then pressed; released on it, the App grid opens by the mouse (3 apps, 6 x 4 a page, nothing selected) over the frosted copy dimmed at 0.55, the taskbar over it with the button open; both screens equal tests/desktop_ref.py's pixel for pixel"
else
    fail "[1.6] R4-3: N2: the App grid button and the grid's opening: $(grep -E '^desktop: App grid' "$R43N_L2" | head -n 4 | tr '\n' ' ') $(grep -E '^(WSCREEN [12] |qmp_desktop)' <<< "$R43N_O2" | tr '\n' ' ')"
fi
# CHANGED-CHECK (the owner's rule on R4-3's review, "typing wins"): the
# order now also holds "Console selected (the keyboard)" after the first
# search line, in the grid here and in the M panel below.
if r3l_order "$R43N_L2" "desktop: App grid: Console selected (the pointer)" "desktop: App grid: nothing selected" \
       "desktop: App grid: the search field focused" "desktop: App grid search 'c': 1 app" \
       "desktop: App grid: Console selected (the keyboard)" \
       "desktop: App grid search 'co': 1 app" "desktop: App grid search cleared" "desktop: App grid closed (Esc)" &&
   r3l_ws 3 1024x768 "$R43N_O2" && r3l_ws 4 1024x768 "$R43N_O2" && r3l_ws 5 1024x768 "$R43N_O2"; then
    pass "[1.6] R4-3: N2: the pointer selects Console's item (its plate and ring); typed letters go into the grid's field (type-to-search, no click: the field focused, Console alone for \"co\", and typing wins: Console then selected as by the keyboard); Esc clears the query first, then closes the grid; the three screens pixel for pixel"
else
    fail "[1.6] R4-3: N2: the grid's selection, search and Esc: $(grep -E '^desktop: App grid(:| search| closed)' "$R43N_L2" | head -n 7 | tr '\n' ' ') $(grep -E '^WSCREEN [345] ' <<< "$R43N_O2" | tr '\n' ' ')"
fi
if r3l_order "$R43N_L2" "$R43N_PANEL" "desktop: menu M panel: the search field focused" \
       "desktop: menu M panel search 'c': 1 app" "desktop: menu M panel: Console selected (the keyboard)" \
       "desktop: menu M panel search 'con': 1 app" "desktop: menu M panel: Console chosen" &&
   grep -qE "^desktop: open Console at " "$R43N_L2" && r3l_ws 6 1024x768 "$R43N_O2" && r3l_ws 7 1024x768 "$R43N_O2"; then
    pass "[1.6] R4-3: N2: the Super key opens the M panel (560x672 at (232, 16), centred above the bar); \"con\" typed filters it with no click on the field (Console alone, selected as by the keyboard: typing wins); Enter opens the highlighted Console; both screens pixel for pixel"
else
    fail "[1.6] R4-3: N2: the M panel's search and Enter: $(grep -E '^desktop: (menu M panel (opened|search|: Console)|open Console )' "$R43N_L2" | head -n 4 | tr '\n' ' ') $(grep -E '^WSCREEN [67] ' <<< "$R43N_O2" | tr '\n' ' ')"
fi
if r3l_order "$R43N_L2" "desktop: menu M panel search 'x': 0 apps" "desktop: menu M panel search cleared" \
       "desktop: menu M panel closed (Esc)"; then
    pass "[1.6] R4-3: N2: in the M panel \"x\" matches no app ('desktop: menu M panel search 'x': 0 apps'); Esc clears the query, then Esc closes the panel"
else
    fail "[1.6] R4-3: N2: the M panel's Esc steps: $(grep -E '^desktop: menu M panel (search|closed)' "$R43N_L2" | head -n 6 | tr '\n' ' ')"
fi
if r3l_order "$R43N_L2" "desktop: menu M panel: All apps selected (the keyboard)" "desktop: menu M panel: All apps chosen" \
       "desktop: App grid opened by the keyboard, 3 apps, 6 x 4 a page, Files selected" \
       "desktop: App grid: Console selected (the keyboard)" "desktop: App grid: About selected (the keyboard)" \
       "desktop: App grid: About chosen" "desktop: App grid closed (a row chosen)" &&
   grep -qE "^desktop: open About at " "$R43N_L2" && r3l_ws 8 1024x768 "$R43N_O2" && r3l_ws 9 1024x768 "$R43N_O2"; then
    pass "[1.6] R4-3: N2: Tab moves the M panel's selection to All apps and Enter opens the App grid by the keyboard (Files with its plate and ring); Right twice selects About and Enter opens it (the grid closes, a row chosen); both screens pixel for pixel"
else
    fail "[1.6] R4-3: N2: All apps and the grid's keys: $(grep -E '^desktop: (menu M panel: All apps|App grid (opened|:|closed)|open About )' "$R43N_L2" | head -n 8 | tr '\n' ' ') $(grep -E '^WSCREEN [89] ' <<< "$R43N_O2" | tr '\n' ' ')"
fi
if [ "$(grep -cxF "desktop: App grid opened by the mouse, 3 apps, 6 x 4 a page" "$R43N_L2")" -eq 3 ] &&
   r3l_order "$R43N_L2" "desktop: App grid closed (a row chosen)" "desktop: App grid closed (a click outside)" \
       "desktop: App grid closed (the App grid button)" && r3l_ws 10 1024x768 "$R43N_O2"; then
    pass "[1.6] R4-3: N2: a click on an empty cell closes the App grid ('desktop: App grid closed (a click outside)'); the App grid button opens it and a second click closes it ('desktop: App grid closed (the App grid button)'); the screen after pixel for pixel"
else
    fail "[1.6] R4-3: N2: the empty click and the button's toggle: $(grep -E '^desktop: App grid (opened|closed)' "$R43N_L2" | tail -n 4 | tr '\n' ' ') $(grep -E '^WSCREEN 10 ' <<< "$R43N_O2")"
fi
if grep -qE "^desktop: dialog Power opened at " "$R43N_L2" && r3l_ws 11 1024x768 "$R43N_O2" &&
   r3l_health "$R43N_L2" "$R43N_O2"; then
    pass "[1.6] R4-3: N2: Power... in the M panel's footer opens the Power dialog (the screen pixel for pixel); the model's window and menu lines (the App grid's among them) equal the kernel's, every packet exact, no panic"
else
    fail "[1.6] R4-3: N2: Power..., or the lines: $(grep -E '^desktop: dialog Power' "$R43N_L2" | head -n 2 | tr '\n' ' ') $(grep -E '^(WSCREEN 11 |EVENTS|MENUS|PACKETS|qmp_desktop)' <<< "$R43N_O2" | tr '\n' ' ')"
fi
desktop_iso "r43n4" "test=desktop livehome desktoplog mouselog mpanel=small" "resolution: 800x600x24"
DT_OUT=""
if [ -n "$DT_ISO" ]; then
    DT_UNTIL="" desktop_boot "$R43N_L4" "$DT_ISO" 800x600 ready rel:-1000,-1000 \
        to:apps click "wait:desktop: App grid opened by the mouse, 3 apps, 5 x 3 a page" fsync wshot \
        "kseq:esc" fsync \
        to:m click "wait:desktop: menu M panel opened by the mouse at (160, 8) 480x512, 3 tiles" fsync wshot "kseq:esc" fsync
else : > "$R43N_L4"; fi
R43N_O4=$DT_OUT
grep -E "^(Display: framebuffer |Desktop: M panel |desktop: (App grid (opened|closed)|menu M panel opened))" "$R43N_L4" | head -n 8 | sed 's/^/      /'
grep -E "^(WSCREEN|EVENTS|MENUS|PACKETS|qmp_desktop)" <<< "$R43N_O4" | sed 's/^/      N4: /'
if grep -qE "^Display: framebuffer 800x600x24 " "$R43N_L4" && grep -qxF "Desktop: M panel Small (test option)" "$R43N_L4" &&
   grep -qxF "desktop: App grid opened by the mouse, 3 apps, 5 x 3 a page" "$R43N_L4" &&
   grep -qxF "desktop: menu M panel opened by the mouse at (160, 8) 480x512, 3 tiles" "$R43N_L4" &&
   r3l_ws 1 800x600 "$R43N_O4" && r3l_ws 2 800x600 "$R43N_O4" && r3l_health "$R43N_L4" "$R43N_O4"; then
    pass "[1.6] R4-3: N4: at 800x600x24 (the 3-byte present) the App grid shows 5 x 3 cells a page, and with mpanel=small (its line logged) the M panel is Small, 480 x 512 at (160, 8) (as tall as fits); both screens pixel for pixel; the lines equal the model's, no panic"
else
    fail "[1.6] R4-3: N4: at 800x600x24: $(grep -E '^(Display: framebuffer |Desktop: M panel |desktop: (App grid opened|menu M panel opened))' "$R43N_L4" | head -n 4 | tr '\n' ' ') $(grep -E '^(WSCREEN|EVENTS|MENUS|qmp_desktop)' <<< "$R43N_O4" | tr '\n' ' ')"
fi
desktop_iso "r43n5" "test=desktop livehome desktoplog mouselog search=nomem" ""
DT_OUT=""
if [ -n "$DT_ISO" ]; then
    DT_UNTIL="" desktop_boot "$R43N_L5" "$DT_ISO" 1024x768 ready rel:-1000,-1000 \
        to:m click "wait:desktop: menu M panel opened by the mouse at (232, 16) 560x672, 3 tiles" fsync wshot \
        "kseq:c" fsync "kseq:esc" fsync \
        to:apps click "wait:desktop: App grid opened by the mouse, 3 apps, 6 x 4 a page" fsync wshot \
        "kseq:c" fsync "kseq:esc" fsync
else : > "$R43N_L5"; fi
R43N_O5=$DT_OUT
grep -E "^desktop: (search off|menu M panel|App grid)" "$R43N_L5" | head -n 12 | sed 's/^/      /'
grep -E "^(WSCREEN|EVENTS|MENUS|PACKETS|qmp_desktop)" <<< "$R43N_O5" | sed 's/^/      N5: /'
if grep -qxF "desktop: search off (no memory): the field is hidden" "$R43N_L5" &&
   ! grep -qE "^desktop: (menu M panel|App grid)(:? search|: the search field focused)" "$R43N_L5" &&
   r3l_order "$R43N_L5" "desktop: menu M panel closed (Esc)" "desktop: App grid closed (Esc)" &&
   r3l_ws 1 1024x768 "$R43N_O5" && r3l_ws 2 1024x768 "$R43N_O5" && r3l_health "$R43N_L5" "$R43N_O5"; then
    pass "[1.6] R4-3: N5: with the state page refused (search=nomem) the desktop logs 'desktop: search off (no memory): the field is hidden'; the M panel and the App grid show no field (both screens pixel for pixel), a typed letter is ignored (no search line) and Esc closes each at once; the lines equal the model's, no panic"
else
    fail "[1.6] R4-3: N5: search off: $(grep -E '^desktop: (search off|menu M panel (search|closed)|App grid (search|closed|:))' "$R43N_L5" | head -n 6 | tr '\n' ' ') $(grep -E '^(WSCREEN|EVENTS|MENUS|qmp_desktop)' <<< "$R43N_O5" | tr '\n' ' ')"
fi
echo "      [1.6] R4-3: sessions N2, N4 and N5: $(( $(date +%s) - R43N_T0 )) s (report only)"

# ---- 1.6a D1 (docs/plans/1.6.md R-18; the D1 pre-code report, the owner's decisions of 27 Dec 2026) ----

section "[1.6] D1: movable desktop icons in the real kernel: dragged to a cell, a group, a taken cell, undo and redo, keys by place, rename, a drop on a folder, Files to the desktop (session P1, Live); the places file refused, saved, read back, at 800x600 (sessions P2-P5, Disk mode)"
# Every screen against tests/desktop_ref.py: the icons drawn in the cells the
# kernel's "files: desk cells" lines give (logged while places are in use,
# after the first move). Cells: 9 columns x 7 rows at 1024x768, cell number
# column x 7 + row; a place is its cell's top left in dp: x 20 + 102 x column,
# y 22 + 92 x row (ui_desklayout.c). P1 (livehome): the Desktop folder holds
# Box, a.txt, b.txt and c.txt, Documents d.txt. The Trash dragged to column 8,
# row 6 (the only change; the others keep their cells: 62,1,2,3,4; the file
# saved: the head (24 bytes), the settings line (34 bytes) and 5 lines, 123
# bytes; 1.6a D2, CHANGED: the file is version 2 with that line, so every
# size below is 34 bytes more than in D1); a.txt to c.txt (Shift
# click) dragged by a.txt to (4, 2): the group keeps its shape (30,31,32); by
# a.txt to (8, 4): c.txt's cell (8, 6) is the Trash's, so c.txt takes the free
# cell nearest it, (7, 6) = 55 (never two icons in a cell); Ctrl+Z puts the
# three back (30,31,32), Ctrl+Y again; the desktop menu then shows Undo Move
# (the owner's Q5). Keys by place from Box (0, 1): Right goes to the nearest
# column with icons (7: c.txt), Right again to column 8 at the nearest row
# (the Trash, row 6), Up to b.txt (8, 5); Home to the first cell (Box), End
# to the last (the Trash). F2 renames a.txt to z.txt: its place is kept
# (8, 4). b.txt and the Trash (Ctrl click) dragged onto Box: b.txt moves into
# Box as before, the Trash stays in its place (Q1). Files' d.txt dragged onto
# the desktop's cell (0, 5) lands there. d.txt then dragged to (0, 6); the
# places file read at the Console (cat): 125 bytes; d.txt removed at the
# Console, Ctrl+Z on the desktop: the move's icon left out (removed since).
# No file is ever touched by a move.
D1_T0=$(date +%s)
D1_W=$OUT/desk-d1
rm -rf "${D1_W:?}" && mkdir -p "$D1_W"
D1_D=/home/user/Desktop
D1_DOC=/home/user/Documents
D1_LAY=/home/user/.config/madire/desktop-layout
D1_L1=$OUT/serial-d1-p1.log
D1_L2=$OUT/serial-d1-p2.log
D1_L3=$OUT/serial-d1-p3.log
D1_L4=$OUT/serial-d1-p4.log
D1_L5=$OUT/serial-d1-p5.log
D1_SAVED="Files: desktop: the icon places saved"
D1_SETLINE="size=medium auto=0 align=1 show=1"         # 1.6a D2: the version 2 file's second line, the defaults
d1_read() { printf 'Files: desktop: %s read: %s items (%s shown), the Trash %s' "$D1_D" "$1" "$1" "$2"; }
d1_moved() { printf "Files: desktop: %s moved ('%s' to column %s, row %s); no file touched" "$1" "$2" "$3" "$4"; }
D1_SET="type:mkdir $D1_D/Box{ret}{wait:1}echo alpha > $D1_D/a.txt{ret}{wait:1}echo beta > $D1_D/b.txt{ret}{wait:1}"
D1_SET="${D1_SET}echo gamma > $D1_D/c.txt{ret}{wait:1}echo delta > $D1_DOC/d.txt{ret}{wait:1}echo eps > $D1_DOC/e.txt{ret}{wait:1}echo phi > $D1_DOC/f.txt{ret}{wait:1}"
D1_KEPT="Files: desktop: the Desktop folder could not be read: the icon places kept (read again from the file when it can be read)"
desktop_iso "d1p1" "test=desktop livehome desktoplog mouselog deskfail" ""
DT_OUT=""
if [ -n "$DT_ISO" ]; then
    DT_UNTIL="" desktop_boot "$D1_L1" "$DT_ISO" 1024x768 ready rel:-1000,-1000 "type:{ctrl+alt+t}" "$D1_SET" \
        to:min@Console click "wait:$(d1_read 4 empty)" fsync to:dspace fsync wshot \
        "kseq:meta_l:down,e,meta_l:up" "wait:Files: read /home/user: 6 entries in 1 holds of at most 16, 6 shown" \
        to:fplace@2 click "wait:Files: read $D1_DOC: 3 entries in 1 holds of at most 16, 3 shown" \
        to:fitem@1 click "kseq:shift:down" to:fitem@2 click "kseq:shift:up" \
        to:fitem@1 press to:dcell@0,5 release "wait:Files: 2 items dropped into $D1_D (move)" \
        "wait:$D1_SAVED (items dropped on the desktop): 7 places, 147 bytes" "wait:$(d1_read 6 empty)" fsync \
        to:close@Files click fsync to:task@Console click "type:rm -y $D1_D/e.txt{ret}{wait:1}rm -y $D1_D/f.txt{ret}{wait:1}" \
        to:min@Console click "wait:$D1_SAVED (the Desktop folder changed): 5 places, 121 bytes" \
        "wait:$(d1_read 4 empty)" fsync to:dspace fsync \
        to:dicon@0 press to:dcell@8,6 fsync wshot release "wait:$(d1_moved "1 icon" Trash 8 6)" \
        "wait:$D1_SAVED (a move): 5 places, 123 bytes" fsync wshot \
        to:dicon@2 click "kseq:shift:down" to:dicon@4 click "kseq:shift:up" \
        to:dicon@2 press to:dcell@4,2 release "wait:$(d1_moved "3 icons" a.txt 4 2)" fsync wshot \
        to:dicon@2 press to:dcell@8,4 release "wait:$(d1_moved "3 icons" a.txt 8 4)" fsync wshot \
        "kseq:ctrl:down,z,ctrl:up" "wait:Files: undo: Move of icons: 3 put back, 0 left out; no file touched" fsync wshot \
        "kseq:ctrl:down,y,ctrl:up" "wait:Files: redo: Move of icons: 3 put again, 0 left out; no file touched" fsync \
        "utop:Undo Move|" to:dspace rpress rrelease fsync wshot "kseq:esc" fsync \
        to:dicon@1 click "kseq:right" "kseq:right" "kseq:up" fsync wshot "kseq:home" "kseq:end" fsync \
        to:dicon@2 click "kseq:f2" fsync "type:z.txt{ret}" "wait:Files: desktop: 'a.txt' renamed to 'z.txt'" \
        "wait:$(d1_read 4 empty)" fsync \
        to:dspace click to:dicon@2 click "kseq:ctrl:down" to:dicon@0 click "kseq:ctrl:up" \
        to:dicon@2 press to:dicon@1 release "wait:Files: 1 item dropped into $D1_D/Box (move)" "wait:$(d1_read 3 empty)" fsync wshot \
        "kseq:meta_l:down,e,meta_l:up" "wait:Files: read /home/user: 7 entries in 1 holds of at most 16, 6 shown" \
        to:fplace@2 click "wait:Files: read $D1_DOC: 1 entries in 1 holds of at most 16, 1 shown" \
        to:fitem@0 press to:dcell@0,5 release "wait:Files: 1 item dropped into $D1_D (move)" "wait:$(d1_read 4 empty)" fsync wshot \
        to:dicon@3 press to:dcell@0,6 release "wait:$(d1_moved "1 icon" d.txt 0 6)" fsync \
        to:close@Files click fsync \
        to:task@Console click "type:cat $D1_LAY{ret}{wait:2}rm -y $D1_D/d.txt{ret}{wait:1}" \
        to:min@Console click "wait:$(d1_read 3 empty)" \
        "kseq:ctrl:down,z,ctrl:up" "wait:Files: undo: Move of icons: 0 put back, 1 left out; no file touched" fsync \
        to:task@Console click "type:echo x > /tmp/deskfail{ret}{wait:1}" to:min@Console click \
        "wait:Files: desktop: test option deskfail: the reading fails (/tmp/deskfail exists)" "wait:$D1_KEPT" \
        "wait:Files: desktop: $D1_D not there: 0 items (0 shown), the Trash empty" fsync to:dspace fsync wshot \
        to:task@Console click "type:rm -y /tmp/deskfail{ret}{wait:1}" to:min@Console click \
        "wait:Files: desktop: icon places read from $D1_LAY: 4 lines" "wait:$(d1_read 3 empty)" fsync to:dspace fsync wshot \
        to:task@Console click "type:cat $D1_LAY{ret}{wait:2}" fsync
else : > "$D1_L1"; fi
D1_O1=$DT_OUT
grep -E "^(Files: (desktop: |undo: |redo: |dragging the Trash|1 item dropped)|files: desk (place|cells|trash|layout)|madire-desktop-layout|[0-9]+ [0-9]+ )" "$D1_L1" |
    head -n 80 | sed 's/^/      /'
grep -E "^(WSCREEN|EVENTS|MENUS|PACKETS|qmp_desktop)" <<< "$D1_O1" | sed 's/^/      P1: /'
if r3l_order "$D1_L1" "$(d1_read 4 empty)" "Files: dragging the Trash icon (to another place only)" \
       "files: desk place 0 8 6" "$(d1_moved "1 icon" Trash 8 6)" "$D1_SAVED (a move): 5 places, 123 bytes" \
       "files: desk cells 0 62,1,2,3,4" &&
   ! awk -v m="Files: 2 items dropped into $D1_D (move)" '$0 == m { exit } /^files: desk cells / { bad = 1 } END { exit !bad }' "$D1_L1" &&
   r3l_ws 1 1024x768 "$D1_O1" && r3l_ws 2 1024x768 "$D1_O1" && r3l_ws 3 1024x768 "$D1_O1"; then
    pass "[1.6] D1: P1: the icons packed in a column as before D1 (no cells line before the first places); the Trash icon alone dragged (its badge, the move pointer) to the cell at column 8, row 6: only it moves, every other icon keeps its cell (62,1,2,3,4), the places saved (5 places, 123 bytes), no file touched; the three screens pixel for pixel"
else
    fail "[1.6] D1: P1: the Trash dragged to a cell: $(grep -E "^(Files: (dragging the Trash|desktop: .* moved)|files: desk (place|cells)|$D1_SAVED)" "$D1_L1" | head -n 5 | tr '\n' ' ') $(grep -E '^(WSCREEN [123] |qmp_desktop)' <<< "$D1_O1" | tr '\n' ' ')"
fi
# Review F4 (the owner's decision of 27 Dec 2026): Files' e.txt and f.txt
# dropped together on the packed desktop's free cell (0, 5), before any
# place is in use: every other icon keeps the cell it had (0,1,2,3,4),
# e.txt lands in (0, 5) = 5, f.txt in the free cell nearest it, (0, 6) = 6
# (before the fix f.txt took c.txt's cell (0, 4), nearer at the same
# distance and lower, and c.txt was packed again into 6: 0,1,2,3,6,5,4).
if r3l_order "$D1_L1" "Files: 2 items dropped into $D1_D (move)" "$D1_SAVED (items dropped on the desktop): 7 places, 147 bytes" \
       "$(d1_read 6 empty)" "files: desk cells 0 0,1,2,3,4,5,6" "$D1_SAVED (the Desktop folder changed): 5 places, 121 bytes" \
       "$(d1_read 4 empty)" "files: desk cells 0 0,1,2,3,4" "$(d1_moved "1 icon" Trash 8 6)" &&
   ! awk -v m="Files: 2 items dropped into $D1_D (move)" '$0 == m { exit } /^files: desk cells / { bad = 1 } END { exit !bad }' "$D1_L1"; then
    pass "[1.6] D1: P1: Files' e.txt and f.txt dropped together on a free cell of the packed desktop (no places in use yet): every other icon keeps its cell (0,1,2,3,4), e.txt lands in the cell dropped on (0, 5), f.txt in the free cell nearest it (0, 6) (cells 0,1,2,3,4,5,6; 7 places saved); both removed at the Console: the others still in their cells"
else
    fail "[1.6] D1: P1: the drop on the packed desktop: $(grep -E "^(Files: 2 items dropped into $D1_D \(|files: desk cells |$D1_SAVED \((items|the Desktop))" "$D1_L1" | head -n 5 | tr '\n' ' ')"
fi
if r3l_order "$D1_L1" "$(d1_moved "3 icons" a.txt 4 2)" "files: desk cells 0 62,1,30,31,32" \
       "files: desk place 4 7 6" "$(d1_moved "3 icons" a.txt 8 4)" "files: desk cells 0 62,1,60,61,55" &&
   r3l_ws 4 1024x768 "$D1_O1" && r3l_ws 5 1024x768 "$D1_O1"; then
    pass "[1.6] D1: P1: three selected icons dragged by one keep their shape (column 4, rows 2-4); dragged to column 8, row 4, c.txt's cell (8, 6) is the Trash's, so c.txt takes the free cell nearest it (7, 6): never two icons in a cell; both screens pixel for pixel"
else
    fail "[1.6] D1: P1: the group's moves: $(grep -E "^(Files: desktop: 3 icons moved|files: desk place [234] )" "$D1_L1" | head -n 8 | tr '\n' ' ') $(grep -E '^(WSCREEN [45] |qmp_desktop)' <<< "$D1_O1" | tr '\n' ' ')"
fi
if r3l_order "$D1_L1" "Files: undo: Move of icons: 3 put back, 0 left out; no file touched" "files: desk cells 0 62,1,30,31,32" \
       "Files: redo: Move of icons: 3 put again, 0 left out; no file touched" "files: desk cells 0 62,1,60,61,55" &&
   grep -qE "^desktop: menu desktop opened by the mouse at \([0-9]+, [0-9]+\) " "$D1_L1" &&
   r3l_ws 6 1024x768 "$D1_O1" && r3l_ws 7 1024x768 "$D1_O1"; then
    pass "[1.6] D1: P1: Ctrl+Z on the desktop puts the three icons back (one Move, 'Files: undo: Move of icons: 3 put back'), Ctrl+Y moves them again; the desktop menu's first row then reads Undo Move (the menu as the model draws it with 'Undo Move'); both screens pixel for pixel"
else
    fail "[1.6] D1: P1: undo and redo of a move: $(grep -E '^(Files: (undo|redo): |desktop: menu desktop opened)' "$D1_L1" | head -n 3 | tr '\n' ' ') $(grep -E '^(WSCREEN [67] |MENUS|qmp_desktop)' <<< "$D1_O1" | tr '\n' ' ')"
fi
if awk 'BEGIN { split("^files: desk state n=5 sel=4 cursor=4 ring=1 |^files: desk state n=5 sel=0 cursor=0 ring=1 |^files: desk state n=5 sel=3 cursor=3 ring=1 |^files: desk state n=5 sel=1 cursor=1 ring=1 |^files: desk state n=5 sel=0 cursor=0 ring=1 ", w, "|"); k = 1 }
        k <= 5 && $0 ~ w[k] { k++ } END { exit !(k > 5) }' "$D1_L1" && r3l_ws 8 1024x768 "$D1_O1"; then
    pass "[1.6] D1: P1: the arrow keys go by place: from Box (0, 1) Right goes to the nearest column with icons (7: c.txt), Right again to column 8 at the nearest row (the Trash), Up to b.txt above it; Home to the first cell (Box), End to the last (the Trash); the screen pixel for pixel"
else
    fail "[1.6] D1: P1: the keys by place: $(grep -E '^files: desk state n=5 .* ring=1 ' "$D1_L1" | tail -n 6 | cut -d' ' -f4-7 | tr '\n' ' ') $(grep -E '^(WSCREEN 8 |qmp_desktop)' <<< "$D1_O1" | tr '\n' ' ')"
fi
if r3l_order "$D1_L1" "Files: desktop: 'a.txt' renamed to 'z.txt'" "files: desk item 4 F z.txt" "files: desk cells 0 62,1,61,55,60" \
       "Files: desktop: the Trash icon stays in its place" "Files: 1 item dropped into $D1_D/Box (move)" \
       "$(d1_read 3 empty)" "files: desk cells 0 62,1,55,60" && r3l_ws 9 1024x768 "$D1_O1"; then
    pass "[1.6] D1: P1: a renamed icon keeps its place (z.txt at (8, 4)); b.txt and the Trash dragged onto the Box folder: b.txt moves into Box as before D1, the Trash icon stays in its place (logged; the owner's Q1); the screen pixel for pixel"
else
    fail "[1.6] D1: P1: rename, and the drop on a folder: $(grep -E "^(Files: (desktop: '|desktop: the Trash|1 item dropped)|files: desk cells )" "$D1_L1" | sed -n '4,10p' | tr '\n' ' ') $(grep -E '^(WSCREEN 9 |qmp_desktop)' <<< "$D1_O1" | tr '\n' ' ')"
fi
if r3l_order "$D1_L1" "$(d1_read 3 empty)" "Files: 1 item dropped into $D1_D (move)" "$(d1_read 4 empty)" "files: desk cells 0 62,1,55,5,60" \
       "$(d1_moved "1 icon" d.txt 0 6)" "$D1_SAVED (a move): 5 places, 125 bytes" &&
   r3l_order "$D1_L1" "madire-desktop-layout 2" "$D1_SETLINE" "836 574 /trash" "20 114 Box" "734 574 c.txt" "20 574 d.txt" "836 390 z.txt" &&
   r3l_ws 10 1024x768 "$D1_O1"; then
    pass "[1.6] D1: P1: Files' d.txt dragged onto the desktop lands in the cell it was dropped on (0, 5) (the screen pixel for pixel), then moves to (0, 6); the places file read at the Console holds the version line (2 since 1.6a D2), the settings line and one line a place, \"<x> <y> <name>\", in dp, the Trash as /trash (125 bytes, as saved)"
else
    fail "[1.6] D1: P1: Files to the desktop, the file: $(grep -E "^(Files: 1 item dropped into $D1_D |files: desk cells 0 62,1,55,|$D1_SAVED .* 125 bytes|size=|madire-desktop-layout|[0-9]+ [0-9]+ )" "$D1_L1" | head -n 10 | tr '\n' ' ') $(grep -E '^(WSCREEN 10 |qmp_desktop)' <<< "$D1_O1" | tr '\n' ' ')"
fi
if r3l_order "$D1_L1" "$(d1_read 3 empty)" "Files: undo: an icon left out (removed since)" \
       "Files: undo: Move of icons: 0 put back, 1 left out; no file touched" "files: undo place done=0 skipped=1" &&
   r3l_health "$D1_L1" "$D1_O1"; then
    pass "[1.6] D1: P1: with d.txt removed at the Console, Ctrl+Z of its move leaves it out ('removed since', 0 put back, 1 left out); the model's window and menu lines equal the kernel's, every packet exact, no panic"
else
    fail "[1.6] D1: P1: undo with the icon gone, or the lines: $(grep -E '^(Files: undo: |files: undo place )' "$D1_L1" | tail -n 3 | tr '\n' ' ') $(grep -E '^(EVENTS|MENUS|PACKETS|qmp_desktop)' <<< "$D1_O1" | tr '\n' ' ')"
fi
# Review F1 (the owner's decision of 27 Dec 2026, data safety; the owner's
# choice of the same day: the Console cannot move the Desktop folder, a
# system folder, so P1 boots with the test option deskfail): with
# /tmp/deskfail made at the Console the reading of the Desktop folder
# fails (an I/O error): the places are left alone (the Trash stays in
# (8, 6), nothing saved); with it removed the next reading takes them from
# the file again: every icon in its cell as before (62,1,55,60), the file
# as it was (cat).
if r3l_order "$D1_L1" "Files: undo: Move of icons: 0 put back, 1 left out; no file touched" \
       "Files: desktop: test option deskfail: the reading fails (/tmp/deskfail exists)" "$D1_KEPT" "files: desk layout kept" \
       "Files: desktop: $D1_D not there: 0 items (0 shown), the Trash empty" "files: desk cells 0 62" \
       "Files: desktop: icon places read from $D1_LAY: 4 lines" "files: desk layout read 4" "$(d1_read 3 empty)" \
       "files: desk cells 0 62,1,55,60" "madire-desktop-layout 2" "$D1_SETLINE" "836 574 /trash" "20 114 Box" "734 574 c.txt" "836 390 z.txt" &&
   ! awk -v m="$D1_KEPT" '$0 == m { on = 1 } on && /^Files: desktop: the icon places (saved|not saved)/ { bad = 1 } END { exit !bad }' "$D1_L1" &&
   r3l_ws 11 1024x768 "$D1_O1" && r3l_ws 12 1024x768 "$D1_O1"; then
    pass "[1.6] D1: P1: a reading of the Desktop folder that fails (the test option deskfail: an I/O error while /tmp/deskfail exists) leaves the icon places alone (the Trash stays at (8, 6), nothing saved; the screen pixel for pixel); the next reading takes them from the file again (4 lines): every icon in its cell as before (62,1,55,60; the screen pixel for pixel), the file as it was (cat)"
else
    fail "[1.6] D1: P1: a failed reading of the Desktop folder: $(grep -E "^(Files: desktop: (test option|the Desktop folder|$D1_D not there|icon places read|the icon places)|files: desk (layout|cells) )" "$D1_L1" | tail -n 8 | tr '\n' ' ') $(grep -E '^(WSCREEN 1[12] |qmp_desktop)' <<< "$D1_O1" | tr '\n' ' ')"
fi
# P2-P4: Disk mode, one disk. Its places file damaged (a good line, then a
# bad one) and a desktop-layout.new left by a save cut short. P2: the file
# refused whole (the good line not used: a.txt packed at (0, 2)); the Trash
# to (8, 6) and a.txt to (3, 2), each saved (the left-over .new removed
# first); Shut down. On the disk: the file as saved, no .new, the Desktop's
# files unchanged, e2fsck -fn clean. P3: the same disk: the places read back
# (4 lines), the same screen; Shut down. P4 (review F2, the owner's
# decision of 27 Dec 2026): P3's disk with 33 more files on the Desktop,
# f01.txt to f33.txt, and a place for f33.txt (836 114) added to the file
# (debugfs -w, on this test image only), at 800x600x24 (7 x 5 = 35 cells,
# 37 icons: f32 and f33 not shown): the Trash's place (8, 6) is off this
# screen, so it takes the free cell nearest it, (6, 4) = 34; the others
# fill every free cell; nothing saved at a boot. f01.txt removed at the
# Console: the save keeps every item's place, f33.txt's (not shown) and the
# Trash's (off the screen) too; f32.txt, shown now, the cell f01 left (0).
# Review A (the owner's decision of 27 Dec 2026): a0.txt made at the
# Console pushes f32.txt off the screen and takes its cell (0): the save
# writes the icons shown first and leaves out f32.txt's place (20 22, under
# a0.txt's), so the file is one the reader takes; Shut down, debugfs and
# e2fsck -fn again. P5: the same disk at 800x600 again: the 36 places read
# back (not refused), the same cells, nothing saved; Shut down, e2fsck -fn.
D1_T=$D1_W/tree
mkdir -p "$D1_T/user/Desktop/Box" "$D1_T/user/.config/madire"
for d in Documents Downloads Pictures Music Videos; do mkdir -p "$D1_T/user/$d"; done
printf 'alpha\n' > "$D1_T/user/Desktop/a.txt"
printf 'beta\n' > "$D1_T/user/Desktop/b.txt"
printf 'madire-desktop-layout 1\n326 22 a.txt\n20 b.txt\n' > "$D1_T/user/.config/madire/desktop-layout"
printf 'half a save\n' > "$D1_T/user/.config/madire/desktop-layout.new"
D1_OK=1
disk_mkfs "$D1_W/fs.img" 4096 1024 256 256 "$D1_T" > "$D1_W/mkfs.txt" 2>&1 &&
    disk_image mbr "$D1_W/fs.img" "$D1_W/disk.img" > /dev/null 2>&1 || D1_OK=0
D1_FILE="madire-desktop-layout 2|$D1_SETLINE|836 574 /trash|20 114 Box|326 206 a.txt|20 298 b.txt|"
d1_disk() {   # d1_disk: the places file, the .new entries, the Desktop's files, e2fsck (D1_ON, D1_NEW, D1_DESK, D1_FRC, D1_FX)
    local p=$D1_W/part.img
    disk_image extract "${D1_IMG:-$D1_W/disk.img}" "$p" > /dev/null 2>&1 || D1_OK=0
    D1_ON=$(disk_debugfs "$p" "cat /user/.config/madire/desktop-layout" 2>/dev/null | tr '\n' '|')
    D1_NEW=$(disk_debugfs "$p" "ls -p /user/.config/madire" 2>/dev/null | grep -c '/desktop-layout\.new/')
    D1_DESK="$(disk_debugfs "$p" "ls -p /user/Desktop" | awk -F/ 'NF >= 7 && $6 != "." && $6 != ".." { print $6 }' | LC_ALL=C sort | tr '\n' ' ')"
    D1_DESK="${D1_DESK}a.txt=$(disk_debugfs "$p" "cat /user/Desktop/a.txt") b.txt=$(disk_debugfs "$p" "cat /user/Desktop/b.txt")"
    D1_FSCK=$(disk_fsck "$p"); D1_FRC=$?
    D1_FX=$(grep -vE '^(e2fsck [0-9]+\.[0-9]+.*|Pass [1-5]: .*|madire-test: [0-9]+/[0-9]+ files \(.*\), [0-9]+/[0-9]+ blocks|)$' <<< "$D1_FSCK")
    echo "      on disk: [$D1_ON] .new entries $D1_NEW; Desktop: $(tr '\n' ' ' <<< "$D1_DESK"); e2fsck -fn exit $D1_FRC${D1_FX:+: $D1_FX}"
}
D1_DWANT="Box a.txt b.txt a.txt=alpha b.txt=beta"
desktop_iso "d1disk" "test=desktop desktoplog mouselog" ""
DT_OUT=""; DT_EXITED=no
if [ -n "$DT_ISO" ] && [ "$D1_OK" -eq 1 ]; then
    DT_DISK="$D1_W/disk.img" desktop_boot_end "$D1_L2" "$DT_ISO" 1024x768 ready rel:-1000,-1000 \
        "wait:Files: desktop: the icon places file was refused (a bad line): the icons arranged" \
        "wait:$(d1_read 3 empty)" fsync wshot \
        to:dicon@0 press to:dcell@8,6 release "wait:$(d1_moved "1 icon" Trash 8 6)" \
        "wait:$D1_SAVED (a move): 4 places, 110 bytes" \
        to:dicon@2 press to:dcell@3,2 release "wait:$(d1_moved "1 icon" a.txt 3 2)" \
        "wait:$D1_SAVED (a move): 4 places, 111 bytes" fsync wshot \
        to:m click "to:row@Power..." click "to:btn@Shut down" click "wait:Power: shutting down (Disk mode)"
else : > "$D1_L2"; fi
D1_O2=$DT_OUT
grep -E "^(Files: desktop: |files: desk (place|cells|layout)|Power: )" "$D1_L2" | head -n 20 | sed 's/^/      /'
grep -E "^(WSCREEN|EVENTS|MENUS|PACKETS|qmp_desktop)" <<< "$D1_O2" | sed 's/^/      P2: /'
d1_disk
if [ "$D1_OK" -eq 1 ] && r3l_order "$D1_L2" "Files: desktop: the icon places file was refused (a bad line): the icons arranged" \
       "files: desk layout refused a bad line" "$(d1_read 3 empty)" &&
   ! grep -qE "^files: desk cells " <<< "$(sed -n "1,/^Files: desktop: 1 icon moved/p" "$D1_L2")" && r3l_ws 1 1024x768 "$D1_O2"; then
    pass "[1.6] D1: P2: a damaged places file (a good line, then a bad one) is refused whole ('refused (a bad line): the icons arranged'): its good line is not used, the icons packed as before D1 (the screen pixel for pixel)"
else
    fail "[1.6] D1: P2: the damaged file: $(grep -E '^(files: desk layout|Files: desktop: (the icon places|/home))' "$D1_L2" | head -n 3 | tr '\n' ' ') $(grep -E '^(WSCREEN 1 |qmp_desktop)' <<< "$D1_O2" | tr '\n' ' ')"
fi
if [ "$D1_OK" -eq 1 ] && r3l_order "$D1_L2" "$(d1_moved "1 icon" Trash 8 6)" "$D1_SAVED (a move): 4 places, 110 bytes" \
       "$(d1_moved "1 icon" a.txt 3 2)" "$D1_SAVED (a move): 4 places, 111 bytes" "files: desk cells 0 62,1,23,3" \
       "Power: shutting down (Disk mode)" &&
   [ "$D1_ON" = "$D1_FILE" ] && [ "$D1_NEW" -eq 0 ] && [ "$D1_DESK" = "$D1_DWANT" ] && [ "$D1_FRC" -eq 0 ] && [ -z "$D1_FX" ] &&
   r3l_ws 2 1024x768 "$D1_O2" && r3l_health "$D1_L2" "$D1_O2"; then
    pass "[1.6] D1: P2: in Disk mode each move is saved at once (the left-over desktop-layout.new removed, the new file written whole, then renamed): on the disk the file reads the version line, the settings line and 4 places, no .new left; the Desktop's files unchanged (Box, a.txt 'alpha', b.txt 'beta'); e2fsck -fn clean after Shut down; the screen pixel for pixel; the lines equal the model's, no panic"
else
    fail "[1.6] D1: P2: the saves on the disk: [$D1_ON] .new $D1_NEW e2fsck $D1_FRC; $(grep -E "^($D1_SAVED|Files: desktop: the icon places not saved|Power: )" "$D1_L2" | tr '\n' ' ') $(grep -E '^(WSCREEN 2 |EVENTS|MENUS|qmp_desktop)' <<< "$D1_O2" | tr '\n' ' ')"
fi
DT_OUT=""; DT_EXITED=no
if [ -n "$DT_ISO" ] && [ "$D1_OK" -eq 1 ]; then
    DT_DISK="$D1_W/disk.img" desktop_boot_end "$D1_L3" "$DT_ISO" 1024x768 ready rel:-1000,-1000 \
        "wait:Files: desktop: icon places read from $D1_LAY: 4 lines" "wait:$(d1_read 3 empty)" fsync wshot \
        to:m click "to:row@Power..." click "to:btn@Shut down" click "wait:Power: shutting down (Disk mode)"
else : > "$D1_L3"; fi
D1_O3=$DT_OUT
grep -E "^(Files: desktop: |files: desk (cells|layout))" "$D1_L3" | head -n 8 | sed 's/^/      /'
grep -E "^(WSCREEN|EVENTS|MENUS|PACKETS|qmp_desktop)" <<< "$D1_O3" | sed 's/^/      P3: /'
if [ "$D1_OK" -eq 1 ] && r3l_order "$D1_L3" "Files: desktop: icon places read from $D1_LAY: 4 lines" "files: desk layout read 4" \
       "$(d1_read 3 empty)" "files: desk cells 0 62,1,23,3" && ! grep -qF "$D1_SAVED" "$D1_L3" &&
   r3l_ws 1 1024x768 "$D1_O3" && r3l_health "$D1_L3" "$D1_O3"; then
    pass "[1.6] D1: P3: after the restart the places are read back from the disk (4 lines): every icon in the cell it was moved to (62,1,23,3; the screen pixel for pixel, as P2's last), nothing saved at the boot; the lines equal the model's, no panic"
else
    fail "[1.6] D1: P3: the places read back: $(grep -E '^(files: desk (layout|cells)|Files: desktop: (icon places|the icon places))' "$D1_L3" | head -n 3 | tr '\n' ' ') $(grep -E '^(WSCREEN 1 |qmp_desktop)' <<< "$D1_O3" | tr '\n' ' ')"
fi
# P4's disk: P3's filesystem with f01.txt to f33.txt on the Desktop and
# f33.txt's place appended to the places file.
D1_P2=$D1_W/part2.img
D1_F=$D1_W/f
mkdir -p "$D1_F"
printf 'f\n' > "$D1_F/one"
{ printf '%s\n' "${D1_FILE//|/$'\n'}" | sed '/^$/d'; echo "836 114 f33.txt"; } > "$D1_F/layout"
{ echo "cd /user/Desktop"; for i in $(seq -w 1 33); do echo "write $D1_F/one f$i.txt"; done
  echo "cd /user/.config/madire"; echo "rm desktop-layout"; echo "write $D1_F/layout desktop-layout"; } > "$D1_F/d.cmd"
[ "$D1_OK" -eq 1 ] && disk_image extract "$D1_W/disk.img" "$D1_P2" > /dev/null 2>&1 &&
    LC_ALL=C "$(disk_tool debugfs)" -w -f "$D1_F/d.cmd" "$D1_P2" > "$D1_F/debugfs.txt" 2>&1 &&
    disk_image mbr "$D1_P2" "$D1_W/disk2.img" > /dev/null 2>&1 || D1_OK=0
echo "      P4's places file: $(wc -l < "$D1_F/layout") lines, the last: $(tail -n 1 "$D1_F/layout")"
# The cells at the boot: the Trash 34, Box 1, a.txt 17, b.txt 3 (their
# places), f01.txt to f31.txt every free cell in order; after f01.txt is
# removed f02.txt to f31.txt keep theirs, f32.txt takes cell 0.
D1_C4="34,1,17,3"; D1_FREE=""
for k in $(seq 0 34); do case $k in 1|3|17|34) ;; *) D1_FREE="$D1_FREE $k";; esac; done
for k in $D1_FREE; do D1_C4="$D1_C4,$k"; done
D1_C4A="files: desk cells 0 $(cut -d, -f1-32 <<< "$D1_C4")"
D1_C4B="files: desk cells 32 $(cut -d, -f33-35 <<< "$D1_C4")"
D1_C5="34,1,17,3,$(cut -d, -f6-35 <<< "$D1_C4"),0"
D1_C5A="files: desk cells 0 $(cut -d, -f1-32 <<< "$D1_C5")"
D1_C5B="files: desk cells 32 $(cut -d, -f33-35 <<< "$D1_C5")"
D1_WANT4="madire-desktop-layout 2|$D1_SETLINE|836 574 /trash|20 114 Box|326 206 a.txt|20 298 b.txt|"
D1_I=2
for k in $(cut -d, -f6-35 <<< "$D1_C4" | tr ',' ' ') 0; do
    D1_WANT4="${D1_WANT4}$(( 20 + 102 * (k / 5) )) $(( 22 + 92 * (k % 5) )) f$(printf '%02d' $D1_I).txt|"
    D1_I=$(( D1_I + 1 ))
done
D1_WANT4="${D1_WANT4}836 114 f33.txt|"
# After a0.txt: the Trash 34, Box 1, a.txt 17, a0.txt 0, b.txt 3, f02.txt to
# f31.txt as before; f32.txt and f33.txt not shown. The file: the icons
# shown, then f33.txt (836 114, on no place written); f32.txt's left out.
D1_C6="34,1,17,0,3,$(cut -d, -f6-35 <<< "$D1_C4")"
D1_C6A="files: desk cells 0 $(cut -d, -f1-32 <<< "$D1_C6")"
D1_C6B="files: desk cells 32 $(cut -d, -f33-35 <<< "$D1_C6")"
D1_WANT6="madire-desktop-layout 2|$D1_SETLINE|836 574 /trash|20 114 Box|326 206 a.txt|20 22 a0.txt|20 298 b.txt|"
D1_I=2
for k in $(cut -d, -f6-35 <<< "$D1_C4" | tr ',' ' '); do
    D1_WANT6="${D1_WANT6}$(( 20 + 102 * (k / 5) )) $(( 22 + 92 * (k % 5) )) f$(printf '%02d' $D1_I).txt|"
    D1_I=$(( D1_I + 1 ))
done
D1_WANT6="${D1_WANT6}836 114 f33.txt|"
D1_CROWD="Files: desktop: 1 icon place not saved (on another icon's place)"
D1_DWANT4="Box a.txt a0.txt b.txt $(for i in $(seq -w 2 33); do printf 'f%s.txt ' "$i"; done)a.txt=alpha b.txt=beta"
desktop_iso "d1disk6" "test=desktop desktoplog mouselog" "resolution: 800x600x24"
DT_OUT=""; DT_EXITED=no
if [ -n "$DT_ISO" ] && [ "$D1_OK" -eq 1 ]; then
    DT_DISK="$D1_W/disk2.img" desktop_boot_end "$D1_L4" "$DT_ISO" 800x600 ready rel:-1000,-1000 \
        "wait:Files: desktop: icon places read from $D1_LAY: 5 lines" "wait:Files: desktop: $D1_D read: 36 items (34 shown), the Trash empty" \
        fsync wshot "type:{ctrl+alt+t}" "type:rm -y $D1_D/f01.txt{ret}{wait:1}" to:min@Console click \
        "wait:Files: desktop: $D1_D read: 35 items (34 shown), the Trash empty" fsync to:dspace fsync wshot \
        to:task@Console click "type:echo x > $D1_D/a0.txt{ret}{wait:1}" to:min@Console click \
        "wait:Files: desktop: $D1_D read: 36 items (34 shown), the Trash empty" fsync to:dspace fsync wshot \
        to:m click "to:row@Power..." click "to:btn@Shut down" click "wait:Power: shutting down (Disk mode)"
else : > "$D1_L4"; fi
D1_O4=$DT_OUT
grep -E "^(Display: framebuffer |Files: desktop: |files: desk (cells|layout))" "$D1_L4" | head -n 12 | sed 's/^/      /'
grep -E "^(WSCREEN|EVENTS|MENUS|PACKETS|qmp_desktop)" <<< "$D1_O4" | sed 's/^/      P4: /'
D1_IMG=$D1_W/disk2.img d1_disk
if [ "$D1_OK" -eq 1 ] && grep -qE "^Display: framebuffer 800x600x24 " "$D1_L4" &&
   r3l_order "$D1_L4" "Files: desktop: icon places read from $D1_LAY: 5 lines" \
       "Files: desktop: $D1_D read: 36 items (34 shown), the Trash empty" "$D1_C4A" "$D1_C4B" &&
   ! awk -v m="$D1_C4B" -v s="$D1_SAVED" 'index($0, s) == 1 { bad = 1 } $0 == m { exit } END { exit !bad }' "$D1_L4" &&
   r3l_ws 1 800x600 "$D1_O4"; then
    pass "[1.6] D1: P4: a disk with more items than cells at 800x600x24 (7 x 5 cells, 37 icons): the Trash's place (column 8, row 6) is off this screen, so it shows in the free cell nearest it (6, 4); the icons with places in theirs, the others every free cell in order ($D1_C4; the screen pixel for pixel); nothing saved at the boot"
else
    fail "[1.6] D1: P4: 800x600: $(grep -E '^(Display: framebuffer |Files: desktop: (icon places|/home)|files: desk cells )' "$D1_L4" | head -n 5 | tr '\n' ' ') $(grep -E '^(WSCREEN 1 |EVENTS|MENUS|qmp_desktop)' <<< "$D1_O4" | tr '\n' ' ')"
fi
if [ "$D1_OK" -eq 1 ] &&
   r3l_order "$D1_L4" "$D1_SAVED (the Desktop folder changed): 36 places, ${#D1_WANT4} bytes" \
       "Files: desktop: $D1_D read: 35 items (34 shown), the Trash empty" "$D1_C5A" "$D1_C5B" \
       "$D1_SAVED (the Desktop folder changed): 36 places, ${#D1_WANT6} bytes" &&
   ! awk -v m="$D1_C5B" -v s="$D1_CROWD" 'index($0, s) == 1 { bad = 1 } $0 == m { exit } END { exit !bad }' "$D1_L4" &&
   [ "$(grep -cF "$D1_SAVED" "$D1_L4")" -eq 2 ] &&
   [ "$D1_NEW" -eq 0 ] && [ "$D1_DESK" = "$D1_DWANT4" ] && [ "$D1_FRC" -eq 0 ] && [ -z "$D1_FX" ] &&
   r3l_ws 2 800x600 "$D1_O4"; then
    pass "[1.6] D1: P4: f01.txt removed at the Console: the save keeps every item's place, f33.txt's though it is not shown and the Trash's for the larger screen (36 places, ${#D1_WANT4} bytes, none left out); f32.txt, shown now, in the cell f01.txt left (the screen pixel for pixel); no .new left, e2fsck -fn clean"
else
    fail "[1.6] D1: P4: the save with items not shown: .new $D1_NEW e2fsck $D1_FRC; $(grep -E "^($D1_SAVED|Files: desktop: [0-9]+ icon place|files: desk cells )" "$D1_L4" | tail -n 5 | tr '\n' ' ') $(grep -E '^(WSCREEN 2 |EVENTS|MENUS|qmp_desktop)' <<< "$D1_O4" | tr '\n' ' ')"
fi
if [ "$D1_OK" -eq 1 ] &&
   r3l_order "$D1_L4" "$D1_C5B" "$D1_CROWD" "$D1_SAVED (the Desktop folder changed): 36 places, ${#D1_WANT6} bytes" \
       "Files: desktop: $D1_D read: 36 items (34 shown), the Trash empty" "$D1_C6A" "$D1_C6B" "Power: shutting down (Disk mode)" &&
   [ "$(grep -cF "$D1_CROWD" "$D1_L4")" -eq 1 ] && ! grep -qF "layout not saved" "$D1_L4" && [ "$D1_ON" = "$D1_WANT6" ] &&
   r3l_ws 3 800x600 "$D1_O4" && r3l_health "$D1_L4" "$D1_O4"; then
    pass "[1.6] D1: P4: a0.txt made at the Console pushes f32.txt off the screen and takes its cell (0): the save writes the icons shown first and leaves out f32.txt's place, under a0.txt's ('1 icon place not saved (on another icon's place)', review A); on the disk 36 places, f33.txt's (836 114) and the Trash's (836 574) kept (the screen pixel for pixel); the lines equal the model's, no panic"
else
    fail "[1.6] D1: P4: the save with a place under another: [$D1_ON] $(grep -E "^($D1_SAVED|Files: desktop: ([0-9]+ icon place|layout not saved)|files: desk cells )" "$D1_L4" | tail -n 5 | tr '\n' ' ') $(grep -E '^(WSCREEN 3 |EVENTS|MENUS|qmp_desktop)' <<< "$D1_O4" | tr '\n' ' ')"
fi
DT_OUT=""; DT_EXITED=no
if [ -n "$DT_ISO" ] && [ "$D1_OK" -eq 1 ]; then
    DT_DISK="$D1_W/disk2.img" desktop_boot_end "$D1_L5" "$DT_ISO" 800x600 ready rel:-1000,-1000 \
        "wait:Files: desktop: icon places read from $D1_LAY: 36 lines" "wait:Files: desktop: $D1_D read: 36 items (34 shown), the Trash empty" \
        fsync wshot to:m click "to:row@Power..." click "to:btn@Shut down" click "wait:Power: shutting down (Disk mode)"
else : > "$D1_L5"; fi
D1_O5=$DT_OUT
grep -E "^(Files: desktop: |files: desk (cells|layout))" "$D1_L5" | head -n 8 | sed 's/^/      /'
grep -E "^(WSCREEN|EVENTS|MENUS|PACKETS|qmp_desktop)" <<< "$D1_O5" | sed 's/^/      P5: /'
D1_IMG=$D1_W/disk2.img d1_disk
if [ "$D1_OK" -eq 1 ] && r3l_order "$D1_L5" "Files: desktop: icon places read from $D1_LAY: 36 lines" "files: desk layout read 36" \
       "Files: desktop: $D1_D read: 36 items (34 shown), the Trash empty" "$D1_C6A" "$D1_C6B" "Power: shutting down (Disk mode)" &&
   ! grep -qF "$D1_SAVED" "$D1_L5" && ! grep -qF "icon places file was refused" "$D1_L5" &&
   [ "$D1_ON" = "$D1_WANT6" ] && [ "$D1_NEW" -eq 0 ] && [ "$D1_FRC" -eq 0 ] && [ -z "$D1_FX" ] &&
   r3l_ws 1 800x600 "$D1_O5" && r3l_health "$D1_L5" "$D1_O5"; then
    pass "[1.6] D1: P5: after the restart P4's last file is read back, not refused (36 lines): the same cells as P4's last ($D1_C6; the screen pixel for pixel), nothing saved at the boot, the file unchanged, e2fsck -fn clean; the lines equal the model's, no panic"
else
    fail "[1.6] D1: P5: the read-back: [$D1_ON] e2fsck $D1_FRC; $(grep -E '^(files: desk (layout|cells)|Files: desktop: (icon places|the icon places|/home))' "$D1_L5" | head -n 5 | tr '\n' ' ') $(grep -E '^(WSCREEN 1 |qmp_desktop)' <<< "$D1_O5" | tr '\n' ' ')"
fi
echo "      [1.6] D1: sessions P1-P5: $(( $(date +%s) - D1_T0 )) s (report only)"
