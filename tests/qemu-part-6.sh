# Madire OS QEMU tests, part 6, "the Files part" (1.5 stage 14a; the
# owner's decision Q1 of the stage 14 report: a seventh job, since part
# static has no room for the A3 move and parts 2 and 3 none for stages 14
# and 15). Sourced by tests/qemu-tests.sh (a full run, or --shard 6).
# In stage 14a, apart from this header, every line was moved unchanged from
# part 5: the Trash, Cut, Copy and Paste and the Files menus (1.5 stage
# 13). The Files sessions of stages 14 and 15 follow it here. Each section
# boots or builds what it reads itself (no file or variable from another
# part).
# 1.5 stage 15f: the handover's rule on the references with the VirtualBox
# desktop group's plan and references (1.3 stage 8) moved unchanged from
# part 3, at the end (docs/plans/1.5.md note (16): part 3 at 896 s).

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
    DT_UNTIL="" desktop_boot "$F13_E1" "$DT_ISO" 1024x768 ready rel:-1000,-1000 "type:x" "$F13_SETUP1" \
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
F13_ASK_E2="files: state mode=ask view=list bar=live place=7 en=0000000000000000000011 chosen=0000100000000000000000 hover=- pressed=- tip=- top=0 cursor=0 ring=0 sb=0 rename=0 reading=0 sel=- trash=1 app=0 job=0 askfocus=0 askring=0 askst=00"
F13_ASK_E3="files: state mode=ask view=list bar=live place=2 en=0000000000000000000011 chosen=0000100000000000000000 hover=- pressed=- tip=- top=0 cursor=2 ring=0 sb=0 rename=0 reading=0 sel=2 trash=0 app=0 job=0 askfocus=0 askring=1 askst=00"
F13_ASK_F="files: state mode=ask view=list bar=none place=7 en=0000000000000000000011 chosen=0000100000000000000000 hover=- pressed=- tip=- top=0 cursor=0 ring=0 sb=0 rename=0 reading=0 sel=- trash=1 app=0 job=0 askfocus=0 askring=0 askst=00"
DT_OUT=""
if [ -n "$DT_ISO" ]; then
    DT_UNTIL="" desktop_boot "$F13_E2" "$DT_ISO" 1024x768 ready rel:-1000,-1000 "type:x" "$F13_SETUP2" \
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
    DT_UNTIL="" desktop_boot "$F13_E3" "$DT_ISO" 1024x768 ready rel:-1000,-1000 "type:x" "$F13_SETUP3" \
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
    DT_DISK="$F13_W/disk.img" DT_UNTIL="" desktop_boot "$F13_F" "$DT_ISO" 1024x768 ready rel:-1000,-1000 "type:x" \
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

section "[1.5] This PC, the v1.5 pointer set, box selection, drag and drop in Files: Live boots G1, G2, Disk boots H (a CD drive), H2 (after a reboot) and I (read-only) (test=desktop, 1024x768x32; stage 14b)"
# docs/plans/1.5.md, C5, notes (11), (12), (14), (15) and item 7 of the
# stage 14b approval; files_app.h, ui_files.h, ui_list.h, pointer_core.h.
# Each boot as stage 13's (desktoplog, mouselog; tests/qmp_desktop.py follows
# every packet and key with tests/desktop_ref.py's model, draws the Files
# window from the kernel's "files:" lines, the pointer of the kernel's last
# "desktop: pointer" line and the drag's badge from "files: drag start").
# G1 (livehome): This PC in Live mode (two cards), opened by Enter and by a
# double click, Back; the hand over the path bar; the four resize pointers
# at the Files window's edges; the move pointer during a title drag; the
# I-beam over the rename field; a box selection, one with Ctrl (added to
# the selection), one with Ctrl cancelled by Esc (the selection put back).
# G2: a drag onto a file refused, cancelled by Esc; a file dragged onto a
# folder (move), one with Ctrl (copy); a selection of two dragged from one
# of them (press on a selected item) onto the sidebar's Desktop; a folder
# onto itself refused; a folder dropped on the sidebar's Trash; a drag out
# of the Trash refused; Restore. H: a marked read-write disk and an empty CD
# drive (AHCI port 1): This PC's three cards (the disk's figures from its
# superblock), the disk's card opens /home; a file of /tmp dropped on the
# sidebar's Documents (another filesystem: a copy, the file stays); an
# 8,000,000-byte copy by a Ctrl drop: the busy pointer, its frames, packets
# taken while it runs; a move onto a folder; sync. H2: the same disk after
# a reboot shows the move. I: a read-only disk: its card "(read-only)",
# drops refused, the image unchanged. Every value below was worked out from
# the rules.
F14_T0=$(date +%s)
F14_W=$OUT/files14
rm -rf "${F14_W:?}" && mkdir -p "$F14_W"
F14_DOC=/home/user/Documents
F14_TF=/home/user/.local/share/Trash/files
F14_G1=$OUT/serial-files14-g1.log
F14_G2=$OUT/serial-files14-g2.log
F14_H=$OUT/serial-files14-h.log
F14_H2=$OUT/serial-files14-h2.log
F14_I=$OUT/serial-files14-i.log
F14_XY='\(-?[0-9]+, -?[0-9]+\)'
# f14_ws <n> <qmp_desktop output>: screen n equals the reference.
f14_ws() { grep -qE "^WSCREEN $1 size=1024x768 differ=0 " <<< "$2"; }
# f14_order <log> <line>...: the lines, each exactly, in this order (given
# through the environment: awk -v would change their backslashes).
f14_order() {
    local log=$1
    shift
    F14_WANT="$(printf '%s\n' "$@")" awk 'BEGIN { n = split(ENVIRON["F14_WANT"], w, "\n"); if (w[n] == "") n--; k = 1 }
         k <= n && $0 == w[k] { k++ } END { exit !(k > n) }' "$log"
}
# f14_rorder <log> <ERE>...: lines matching the expressions, in this order.
f14_rorder() {
    local log=$1
    shift
    F14_WANT="$(printf '%s\n' "$@")" awk 'BEGIN { n = split(ENVIRON["F14_WANT"], w, "\n"); if (w[n] == "") n--; k = 1 }
         k <= n && $0 ~ w[k] { k++ } END { exit !(k > n) }' "$log"
}
# f14_health <log> <output>: the model's window and menu lines equal the
# kernel's, every packet exact, no panic.
f14_health() {
    grep -qE "^EVENTS predicted=([0-9]+) logged=\1 same=yes$" <<< "$2" &&
        grep -qE "^MENUS predicted=([0-9]+) logged=\1 same=yes$" <<< "$2" &&
        grep -qE "^PACKETS sent=([0-9]+) exact=\1$" <<< "$2" && ! grep -q "qmp_desktop: ERROR" <<< "$2" &&
        [ -s "$1" ] && ! grep -qE "PANIC|FAILED" "$1"
}
# f14_budget <log>: the RAM filesystem's budget in bytes (vfs.c's line).
f14_budget() {
    sed -nE 's/^Filesystem: live RAM filesystem, [0-9]+ nodes, [0-9]+ MiB per file, budget ([0-9]+) pages$/\1/p' "$1" |
        head -n 1 | awk '{ print $1 * 4096 }'
}
# f14_card <log> <k> <icon> <bar> <ro> <name>: card k's line (the first one)
# with these values; its used and total bytes on stdout.
f14_card() {
    awk -v k="$2" -v ic="$3" -v bar="bar=$4" -v ro="ro=$5" -v name="$6" '
        $1 == "files:" && $2 == "card" && $3 == k {
            rest = $0; sub(/^files: card [0-9]+ [a-z]+ bar=[01] ro=[01] used=[0-9]+ total=[0-9]+ /, "", rest)
            if ($4 == ic && $5 == bar && $6 == ro && rest == name) { print substr($7, 6), substr($8, 7); ok = 1 }
            exit }
        END { exit !ok }' "$1"
}
F14_SET="type:mkdir $F14_DOC/Box{ret}{wait:1}echo alpha > $F14_DOC/a.txt{ret}{wait:1}"
F14_SET="${F14_SET}echo beta > $F14_DOC/b.txt{ret}{wait:1}echo gamma > $F14_DOC/c.txt{ret}{wait:1}"
F14_RD4="Files: read $F14_DOC: 4 entries in 1 holds of at most 16, 4 shown"
F14_RD3="Files: read $F14_DOC: 3 entries in 1 holds of at most 16, 3 shown"
desktop_iso "files14" "test=desktop livehome desktoplog mouselog" ""
DT_OUT=""
if [ -n "$DT_ISO" ]; then
    DT_UNTIL="" desktop_boot "$F14_G1" "$DT_ISO" 1024x768 ready rel:-1000,-1000 "type:x" "$F14_SET" \
        to:min@Console click \
        "kseq:meta_l:down,e,meta_l:up" "wait:Files: read /home/user: 6 entries in 1 holds of at most 16, 6 shown" \
        to:fplace@8 click "wait:Files: This PC: 2 storage areas" fsync to:desktop fsync wshot \
        "kseq:down" fsync "kseq:ret" "wait:Files: This PC: 'Memory (Live): /, /tmp' opened at /" \
        "wait:Files: read /: 2 entries in 1 holds of at most 16, 2 shown" \
        "kseq:alt:down,left,alt:up" "wait:Files: This PC: 2 storage areas" fsync \
        to:fcard@1 dclick fsync to:fcard@0 dclick "wait:Files: This PC: 'Memory (Live): /, /tmp' opened at /" \
        "wait:Files: read /: 2 entries in 1 holds of at most 16, 2 shown" \
        to:fplace@2 click "wait:$F14_RD4" fsync \
        to:fpath@0 fsync wshot \
        to:edge-bottomleft@Files fsync wshot to:edge-right@Files fsync to:edge-bottom@Files fsync \
        to:edge-bottomright@Files fsync \
        to:title@Files drag:-40,-20 fsync \
        to:fitem@1 click to:desktop "kseq:f2" fsync to:ffield fsync wshot "kseq:esc" fsync \
        to:fempty press to:fitem@1 fsync wshot release "wait:Files: box selection done: 3 items selected" fsync \
        to:fitem@0 click fsync "kseq:ctrl:down" to:fempty press to:fitem@2 release \
        "wait:Files: box selection done: 3 items selected" fsync \
        to:fempty press to:fitem@1 fsync "kseq:esc" "wait:Files: box selection cancelled: 3 items selected" \
        release "kseq:ctrl:up" fsync to:desktop fsync
else : > "$F14_G1"; fi
F14_O1=$DT_OUT
grep -E "^(Files: |files: (pc|card|band [a-z]) |desktop: pointer )" "$F14_G1" | head -n 50 | sed 's/^/      /'
grep -E "^(WSCREEN|DRAG|EVENTS|MENUS|PACKETS|qmp_desktop)" <<< "$F14_O1" | sed 's/^/      G1: /'
F14_BUD=$(f14_budget "$F14_G1")
F14_C0=$(f14_card "$F14_G1" 0 memory 1 0 "Memory (Live): /, /tmp")
if [ -n "$F14_BUD" ] && [ -n "$F14_C0" ] && [ "${F14_C0#* }" = "$F14_BUD" ] && [ "${F14_C0% *}" -gt 0 ] &&
   [ "${F14_C0% *}" -le "$F14_BUD" ] && [ $(( ${F14_C0% *} % 4096 )) -eq 0 ] &&
   f14_card "$F14_G1" 1 disk 0 0 "No disk in use" > /dev/null && ! grep -qE '^files: card 2 ' "$F14_G1" &&
   grep -qxF "files: pc 2 -1 -1" "$F14_G1" && grep -qE '^files: state .* place=8 ' "$F14_G1" && f14_ws 1 "$F14_O1"; then
    pass "[1.5] Files (note 15, Q2, Q3): This PC in Live mode shows two cards: 'Memory (Live): /, /tmp' (used ${F14_C0% *} of the budget $F14_BUD bytes, a bar) and 'No disk in use'; no CD card without an ATAPI device; This PC active in the sidebar (the screen pixel for pixel)"
else
    fail "[1.5] Files: This PC in Live mode: budget [$F14_BUD] card 0 [$F14_C0] $(grep -E '^files: (pc|card) ' "$F14_G1" | head -n 3 | tr '\n' ' ') $(grep -E '^(WSCREEN 1 |qmp_desktop)' <<< "$F14_O1" | tr '\n' ' ')"
fi
if f14_order "$F14_G1" "Files: This PC: 2 storage areas" "files: pc 2 0 -1" "Files: This PC: 'Memory (Live): /, /tmp' opened at /" \
       "Files: read /: 2 entries in 1 holds of at most 16, 2 shown" "Files: This PC: 2 storage areas" \
       "Files: This PC: 'Memory (Live): /, /tmp' opened at /" "Files: read /: 2 entries in 1 holds of at most 16, 2 shown" &&
   [ "$(grep -cE "^Files: This PC: '" "$F14_G1")" -eq 2 ] && grep -qE '^files: pc 2 1 ' "$F14_G1"; then
    pass "[1.5] Files (C5): Down chooses the first card and Enter opens the memory at /; Alt+Left goes back to This PC; a double click on 'No disk in use' selects it and opens nothing, a double click on the memory card opens /"
else
    fail "[1.5] Files: opening This PC's cards: $(grep -E "^(Files: This PC|files: pc |Files: read /:)" "$F14_G1" | head -n 10 | tr '\n' ' ')"
fi
if f14_rorder "$F14_G1" "^$F14_RD4\$" "^desktop: pointer hand at $F14_XY\$" && f14_ws 2 "$F14_O1"; then
    pass "[1.5] Pointers (note 15): over a part of the path bar that jumps (Home) the pointer is the hand, its hotspot at the fingertip (the screen pixel for pixel)"
else
    fail "[1.5] Pointers: the hand: $(grep -E '^desktop: pointer ' "$F14_G1" | head -n 4 | tr '\n' ' ') $(grep -E '^(WSCREEN 2 |qmp_desktop)' <<< "$F14_O1" | tr '\n' ' ')"
fi
if f14_rorder "$F14_G1" "^desktop: pointer resize-nesw at $F14_XY\$" "^desktop: pointer resize-ew at $F14_XY\$" \
       "^desktop: pointer resize-ns at $F14_XY\$" "^desktop: pointer resize-nwse at $F14_XY\$" && f14_ws 3 "$F14_O1"; then
    pass "[1.5] Pointers (note 15): the Files window's grab band shows the resize pointer of its edge: bottom-left resize-nesw (the screen pixel for pixel), right resize-ew, bottom resize-ns, bottom-right resize-nwse"
else
    fail "[1.5] Pointers: the edges: $(grep -E '^desktop: pointer resize' "$F14_G1" | head -n 5 | tr '\n' ' ') $(grep -E '^(WSCREEN 3 |qmp_desktop)' <<< "$F14_O1" | tr '\n' ' ')"
fi
if f14_rorder "$F14_G1" "^desktop: pointer resize-nwse at $F14_XY\$" "^desktop: pointer move at $F14_XY\$" \
       "^desktop: drag Files to \(" "^desktop: pointer arrow at $F14_XY\$" &&
   grep -qE "^DRAG 1 asked \((-?[0-9]+), (-?[0-9]+)\) got \(\1, \2\) " <<< "$F14_O1"; then
    pass "[1.5] Pointers (note 15): a title drag shows the move pointer while the button is held, the arrow after the release"
else
    fail "[1.5] Pointers: the move pointer: $(grep -E '^(desktop: pointer (move|arrow)|desktop: drag Files)' "$F14_G1" | head -n 4 | tr '\n' ' ') $(grep -E '^DRAG 1' <<< "$F14_O1")"
fi
if f14_rorder "$F14_G1" "^files: field 5 0 1 a\.txt\$" "^desktop: pointer ibeam at $F14_XY\$" && f14_ws 4 "$F14_O1"; then
    pass "[1.5] Pointers (note 15): over the rename field the pointer is the I-beam (the screen pixel for pixel)"
else
    fail "[1.5] Pointers: the I-beam: $(grep -E '^(files: field|desktop: pointer ibeam)' "$F14_G1" | head -n 3 | tr '\n' ' ') $(grep -E '^(WSCREEN 4 |qmp_desktop)' <<< "$F14_O1" | tr '\n' ' ')"
fi
if f14_order "$F14_G1" "Files: box selection done: 3 items selected" "files: band done 3" &&
   grep -qE '^files: band [0-9]+ [0-9]+ [0-9]+ [0-9]+$' "$F14_G1" &&
   awk '/^files: band done 3$/ { on = 1 } on && /^files: state .* sel=1,2,3( |$)/ { ok = 1; exit } END { exit !ok }' "$F14_G1" &&
   f14_ws 5 "$F14_O1"; then
    pass "[1.5] Files (note 14): a press on empty space and a drag draws the box (the accent frame over its tint, the rows it touches selected: the screen pixel for pixel); the release keeps 3 items selected (sel=1,2,3)"
else
    fail "[1.5] Files: box selection: $(grep -E '^(files: band|Files: box)' "$F14_G1" | head -n 4 | tr '\n' ' ') $(grep -E '^(WSCREEN 5 |qmp_desktop)' <<< "$F14_O1" | tr '\n' ' ')"
fi
if [ "$(grep -cxF "Files: box selection done: 3 items selected" "$F14_G1")" -eq 2 ] &&
   awk 'n == 2 && /^files: state .* sel=0,2,3( |$)/ { ok = 1; exit } /^files: band done 3$/ { n++ } END { exit !ok }' "$F14_G1"; then
    pass "[1.5] Files (note 14): with Ctrl the box adds to the selection (Box kept, b.txt and c.txt added: sel=0,2,3)"
else
    fail "[1.5] Files: a box with Ctrl: $(grep -E '^files: band (done|cancelled)' "$F14_G1" | tr '\n' ' ') $(grep -E '^files: state ' "$F14_G1" | tail -n 2 | grep -oE 'sel=[^ ]*' | tr '\n' ' ')"
fi
if f14_order "$F14_G1" "Files: box selection cancelled: 3 items selected" "files: band cancelled 3" &&
   awk '/^files: band cancelled 3$/ { on = 1 } on && /^files: state / { ok = / sel=0,2,3( |$)/; exit } END { exit !ok }' "$F14_G1" &&
   grep -qE '^files: state .* sel=0,1,2,3( |$)' "$F14_G1" && ! grep -qxF "desktop: close Files" "$F14_G1"; then
    pass "[1.5] Files (item 7): Esc while drawing a box cancels it: the selection it started from is put back (sel=0,1,2,3 while drawn, sel=0,2,3 after); Esc does not close Files then"
else
    fail "[1.5] Files: Esc during a box: $(grep -E '^(files: band (done|cancelled)|desktop: close Files)' "$F14_G1" | tr '\n' ' ')"
fi
if f14_health "$F14_G1" "$F14_O1"; then
    pass "[1.5] Files: boot G1's window and menu lines equal the model's (EVENTS, MENUS), every packet exact, no panic"
else
    fail "[1.5] Files: boot G1's lines: $(grep -E '^(EVENTS|MENUS|PACKETS|qmp_desktop)' <<< "$F14_O1" | tr '\n' ' ')"
fi
# G2: drag and drop (Live mode, one filesystem: a drop moves, Ctrl copies).
F14_RD1="Files: read $F14_DOC: 1 entries in 1 holds of at most 16, 1 shown"
DT_OUT=""
if [ -n "$DT_ISO" ]; then
    DT_UNTIL="" desktop_boot "$F14_G2" "$DT_ISO" 1024x768 ready rel:-1000,-1000 "type:x" "$F14_SET" \
        to:min@Console click \
        "kseq:meta_l:down,e,meta_l:up" "wait:Files: read /home/user: 6 entries in 1 holds of at most 16, 6 shown" \
        to:fplace@2 click "wait:$F14_RD4" fsync \
        to:fitem@0 press to:fitem@3 fsync "kseq:esc" "wait:Files: drag cancelled (Esc): nothing changed" release fsync \
        to:fitem@1 press to:fitem@0 fsync wshot release "wait:Files: 1 item dropped into $F14_DOC/Box (move)" \
        "wait:Files: dropped 1 items into $F14_DOC/Box (move)" "wait:$F14_RD3" fsync \
        "kseq:ctrl:down" to:fitem@1 press to:fitem@0 fsync wshot release \
        "wait:Files: 1 item dropped into $F14_DOC/Box (copy)" "wait:Files: dropped 1 items into $F14_DOC/Box (copy)" \
        "wait:$F14_RD3" "kseq:ctrl:up" fsync \
        to:fitem@1 click "kseq:ctrl:down" to:fitem@2 click "kseq:ctrl:up" fsync \
        to:fitem@1 press to:fplace@1 fsync wshot release "wait:Files: 2 items dropped into /home/user/Desktop (move)" \
        "wait:Files: dropped 2 items into /home/user/Desktop (move)" "wait:$F14_RD1" fsync \
        to:fitem@0 press rel:24,0 fsync wshot release "wait:Files: drop refused (into itself): nothing changed" fsync \
        to:fitem@0 press to:fplace@7 fsync release "wait:Files: 1 item dropped on the Trash" \
        "wait:Files: 'Box' moved to the Trash as 'Box' (info file first)" \
        "wait:Files: read $F14_DOC: 0 entries in 1 holds of at most 16, 0 shown" fsync \
        to:fplace@7 click "wait:Files: the Trash's info files read: 1 items, 0 without a known original location" \
        "wait:Files: read $F14_TF: 1 entries in 1 holds of at most 16, 1 shown" fsync \
        to:fitem@0 press to:fplace@2 fsync release "wait:Files: drop refused (from the Trash): nothing changed" fsync \
        to:fitem@0 click "to:fbtn@Restore" click "wait:Files: 'Box' restored to $F14_DOC" \
        "wait:Files: read $F14_TF: 0 entries in 1 holds of at most 16, 0 shown" fsync \
        to:fplace@2 click "wait:$F14_RD1" to:fitem@0 dclick \
        "wait:Files: read $F14_DOC/Box: 2 entries in 1 holds of at most 16, 2 shown" fsync to:desktop fsync
else : > "$F14_G2"; fi
F14_O2=$DT_OUT
grep -E "^(Files: |files: (drag|drop [a-z]) )" "$F14_G2" | head -n 50 | sed 's/^/      /'
grep -E "^(WSCREEN|EVENTS|MENUS|PACKETS|qmp_desktop)" <<< "$F14_O2" | sed 's/^/      G2: /'
# 1.5 stage 17 (CHANGED, docs/plans/1.5.md note (19)(b)): a file's row is
# the folder shown, here the items' own: "here", was "not a folder".
if f14_order "$F14_G2" "files: drag start 1 Box" "files: drag over $F14_DOC no (here)" "Files: drag cancelled (Esc): nothing changed" \
       "files: drag cancelled (Esc)" "files: drag start 1 a.txt" &&
   ! grep -qxF "Files: drop refused (here): nothing changed" "$F14_G2" && ! grep -qxF "desktop: close Files" "$F14_G2"; then
    pass "[1.5] Files (note 15; note (19)(b)): a drag over a file in the items' own folder is refused as a drop into the folder shown (\"files: drag over $F14_DOC no (here)\"); Esc cancels the drag with nothing changed and does not close Files"
else
    fail "[1.5] Files: a drag onto a file, Esc: $(grep -E '^(files: drag|Files: drag)' "$F14_G2" | head -n 5 | tr '\n' ' ')"
fi
if f14_order "$F14_G2" "files: drag start 1 a.txt" "files: drag over $F14_DOC/Box move" "Files: 1 item dropped into $F14_DOC/Box (move)" \
       "files: drop move 1 $F14_DOC/Box" "Files: dropped 1 items into $F14_DOC/Box (move)" "$F14_RD3" &&
   f14_rorder "$F14_G2" "^files: drag start 1 a\.txt\$" "^desktop: pointer drag-move at $F14_XY\$" "^files: drop move 1 " &&
   f14_ws 1 "$F14_O2"; then
    pass "[1.5] Files (note 15): a file dragged onto a folder moves it (the drag-move pointer, the badge 'a.txt', the folder marked as the target: the screen pixel for pixel); the drop runs Paste's move"
else
    fail "[1.5] Files: a drop that moves: $(grep -E '^(files: (drag|drop)|Files: (1 item|dropped))' "$F14_G2" | sed -n 3,9p | tr '\n' ' ') $(grep -E '^(WSCREEN 1 |qmp_desktop)' <<< "$F14_O2" | tr '\n' ' ')"
fi
if f14_order "$F14_G2" "files: drag start 1 b.txt" "files: drag over $F14_DOC/Box copy" "Files: 1 item dropped into $F14_DOC/Box (copy)" \
       "files: drop copy 1 $F14_DOC/Box" "Files: dropped 1 items into $F14_DOC/Box (copy)" "$F14_RD3" &&
   f14_rorder "$F14_G2" "^files: drag start 1 b\.txt\$" "^desktop: pointer drag-copy at $F14_XY\$" "^files: drop copy 1 " &&
   f14_ws 2 "$F14_O2"; then
    pass "[1.5] Files (note 15): with Ctrl held the drop copies (the drag-copy pointer: the screen pixel for pixel); b.txt stays in Documents (3 items)"
else
    fail "[1.5] Files: a drop that copies: $(grep -E '^(files: drag over .* copy|files: drop copy|Files: (1 item|dropped) .*copy)' "$F14_G2" | tr '\n' ' ') $(grep -E '^(WSCREEN 2 |qmp_desktop)' <<< "$F14_O2" | tr '\n' ' ')"
fi
if f14_order "$F14_G2" "files: drag start 2 2 items" "files: drag over /home/user/Desktop move" \
       "Files: 2 items dropped into /home/user/Desktop (move)" "Files: dropped 2 items into /home/user/Desktop (move)" "$F14_RD1" &&
   grep -qE '^files: drop -1 1$' "$F14_G2" && f14_ws 3 "$F14_O2"; then
    pass "[1.5] Files (notes 14, 15): a press on an item already selected keeps the selection, so two items drag together (the badge '2 items') onto the sidebar's Desktop (the place marked: the screen pixel for pixel)"
else
    fail "[1.5] Files: dragging a selection: $(grep -E '^(files: drag start 2|files: drag over /home/user/Desktop|Files: 2 items)' "$F14_G2" | tr '\n' ' ') $(grep -E '^(WSCREEN 3 |qmp_desktop)' <<< "$F14_O2" | tr '\n' ' ')"
fi
if f14_order "$F14_G2" "files: drag over $F14_DOC/Box no (into itself)" "Files: drop refused (into itself): nothing changed" \
       "files: drop no (into itself)" &&
   f14_rorder "$F14_G2" "^files: drag over .*/Box no \(into itself\)\$" "^desktop: pointer no-drop at $F14_XY\$" &&
   f14_ws 4 "$F14_O2"; then
    pass "[1.5] Files (note 15): a folder dragged onto itself is refused (the no-drop pointer: the screen pixel for pixel); nothing changes"
else
    fail "[1.5] Files: a folder onto itself: $(grep -E '^(files: drag over .*itself|files: drop no|Files: drop refused)' "$F14_G2" | tr '\n' ' ') $(grep -E '^(WSCREEN 4 |qmp_desktop)' <<< "$F14_O2" | tr '\n' ' ')"
fi
if f14_order "$F14_G2" "files: drag over Trash trash" "Files: 1 item dropped on the Trash" "files: drop trash 1" \
       "Files: 'Box' moved to the Trash as 'Box' (info file first)" "Files: read $F14_DOC: 0 entries in 1 holds of at most 16, 0 shown"; then
    pass "[1.5] Files (note 15): a folder dropped on the sidebar's Trash moves to the Trash (its info file first, as the Delete key)"
else
    fail "[1.5] Files: a drop on the Trash: $(grep -E "^(files: drag over Trash|files: drop trash|Files: (1 item dropped on|'Box' moved))" "$F14_G2" | tr '\n' ' ')"
fi
if f14_order "$F14_G2" "Files: read $F14_TF: 1 entries in 1 holds of at most 16, 1 shown" \
       "files: drag over /home/user/Documents no (from the Trash)" "Files: drop refused (from the Trash): nothing changed" \
       "Files: 'Box' restored to $F14_DOC" &&
   f14_rorder "$F14_G2" "^Files: read $F14_DOC/Box: 2 entries in 1 holds of at most 16, 2 shown\$" \
       "^files: item 0 F 6 [0-9]+ a\.txt\$" "^files: item 1 F 5 [0-9]+ b\.txt\$" &&
   f14_health "$F14_G2" "$F14_O2"; then
    pass "[1.5] Files (Q6, item 7): nothing drags out of the Trash (refused: from the Trash); the folder dropped on the Trash is restored with what it held (a.txt moved, b.txt copied); boot G2's lines equal the model's, no panic"
else
    fail "[1.5] Files: the Trash after a drop: $(grep -E "^(files: drag over .*from the Trash|Files: drop refused .from|Files: 'Box' restored|Files: read .*Box:)" "$F14_G2" | tr '\n' ' ') $(grep -E '^(EVENTS|MENUS|qmp_desktop)' <<< "$F14_O2" | tr '\n' ' ')"
fi
# Boot H: Disk mode, a marked read-write disk on AHCI port 0, an empty CD
# drive on port 1.
F14_T=$F14_W/tree
mkdir -p "$F14_T/user/Documents/Box"
for d in Desktop Downloads Pictures Music Videos; do mkdir -p "$F14_T/user/$d"; done
printf 'alpha\n' > "$F14_T/user/Documents/a.txt"
head -c 8000000 /dev/zero | tr '\0' 'b' > "$F14_T/user/Documents/big.bin"
F14_HOK=1
disk_mkfs "$F14_W/fs.img" 24576 1024 256 256 "$F14_T" > "$F14_W/mkfs.txt" 2>&1 &&
    disk_image mbr "$F14_W/fs.img" "$F14_W/disk.img" > /dev/null 2>&1 || F14_HOK=0
F14_STATS=$(disk_debugfs "$F14_W/fs.img" "stats" 2>/dev/null)
F14_BC=$(sed -nE 's/^Block count: +([0-9]+)$/\1/p' <<< "$F14_STATS")
F14_FB=$(sed -nE 's/^Free blocks: +([0-9]+)$/\1/p' <<< "$F14_STATS")
F14_DTOT=$(( ${F14_BC:-0} * 1024 ))
F14_DUSED=$(( (${F14_BC:-0} - ${F14_FB:-0}) * 1024 ))
F14_DISK="Disk 0 'madire-test': /home"
desktop_iso "files14disk" "test=desktop desktoplog mouselog" ""
F14_DISO=$DT_ISO
DT_OUT=""
if [ -n "$F14_DISO" ] && [ "$F14_HOK" -eq 1 ]; then
    DT_DISK="$F14_W/disk.img" DT_CD=1 DT_UNTIL="" desktop_boot "$F14_H" "$F14_DISO" 1024x768 ready rel:-1000,-1000 \
        "type:x" "type:echo tdata > /tmp/t.txt{ret}{wait:1}" to:min@Console click \
        "kseq:meta_l:down,e,meta_l:up" "wait:Files: read /home/user: 6 entries in 1 holds of at most 16, 6 shown" \
        to:fplace@8 click "wait:Files: This PC: 3 storage areas" fsync to:desktop fsync wshot \
        to:fcard@1 dclick "wait:Files: This PC: '$F14_DISK' opened at /home" \
        "wait:Files: read /home: 2 entries in 1 holds of at most 16, 2 shown" fsync \
        "kseq:alt:down,left,alt:up" "wait:Files: This PC: 3 storage areas" fsync \
        to:fcard@0 dclick "wait:Files: This PC: 'Memory: /, /tmp' opened at /" \
        "wait:Files: read /: 2 entries in 1 holds of at most 16, 2 shown" fsync \
        to:fitem@1 dclick "wait:Files: read /tmp: 1 entries in 1 holds of at most 16, 1 shown" fsync \
        to:fitem@0 press to:fplace@2 fsync release "wait:Files: 1 item dropped into $F14_DOC (copy)" \
        "wait:Files: dropped 1 items into $F14_DOC (copy)" \
        "wait:Files: read /tmp: 1 entries in 1 holds of at most 16, 1 shown" fsync \
        to:fplace@2 click "wait:$F14_RD4" fsync \
        "kseq:ctrl:down" to:fitem@2 press to:fitem@0 fsync release "wait:Files: 1 item dropped into $F14_DOC/Box (copy)" \
        rel:6,0 rel:-6,0 "kseq:ctrl:up" "wait:Files: dropped 1 items into $F14_DOC/Box (copy)" "wait:$F14_RD4" fsync \
        to:fitem@1 press to:fitem@0 fsync release "wait:Files: 1 item dropped into $F14_DOC/Box (move)" \
        "wait:Files: dropped 1 items into $F14_DOC/Box (move)" "wait:$F14_RD3" fsync \
        to:task@Console click "type:sync{ret}sync{ret}" "wait:sync: nothing to save."
else : > "$F14_H"; fi
F14_OH=$DT_OUT
grep -E "^(Files: |files: (pc|card|drag|drop [a-z]) |desktop: (pointer|busy) |ahci: port 1|sync: )" "$F14_H" | head -n 50 | sed 's/^/      /'
grep -E "^(WSCREEN|EVENTS|MENUS|PACKETS|qmp_desktop)" <<< "$F14_OH" | sed 's/^/      H: /'
F14_HBUD=$(f14_budget "$F14_H")
F14_HC0=$(f14_card "$F14_H" 0 memory 1 0 "Memory: /, /tmp")
F14_HC1=$(f14_card "$F14_H" 1 disk 1 0 "$F14_DISK")
if [ "$F14_HOK" -eq 1 ] && [ -n "$F14_HBUD" ] && [ "${F14_HC0#* }" = "$F14_HBUD" ] && [ "$F14_DTOT" -gt 0 ] &&
   [ "$F14_HC1" = "$F14_DUSED $F14_DTOT" ] && f14_card "$F14_H" 2 cd 0 0 "CD drive: not used" > /dev/null &&
   grep -qxF "ahci: port 1: signature 0xeb140101: ATAPI device, ignored (no command sent)" "$F14_H" && f14_ws 1 "$F14_OH"; then
    pass "[1.5] Files (note 15, Q2-Q4): This PC in Disk mode: 'Memory: /, /tmp' (the budget $F14_HBUD bytes), '$F14_DISK' with its superblock's figures ($F14_DUSED used of $F14_DTOT bytes) and 'CD drive: not used' (the ATAPI device on port 1) (the screen pixel for pixel)"
else
    fail "[1.5] Files: This PC in Disk mode: superblock $F14_DUSED/$F14_DTOT cards [$F14_HC0] [$F14_HC1] $(grep -E '^(files: card|ahci: port 1)' "$F14_H" | head -n 4 | tr '\n' ' ') $(grep -E '^(WSCREEN 1 |qmp_desktop)' <<< "$F14_OH" | tr '\n' ' ')"
fi
if f14_order "$F14_H" "Files: This PC: '$F14_DISK' opened at /home" "Files: read /home: 2 entries in 1 holds of at most 16, 2 shown" \
       "Files: This PC: 'Memory: /, /tmp' opened at /" "Files: read /: 2 entries in 1 holds of at most 16, 2 shown"; then
    pass "[1.5] Files (C5): the disk's card opens /home (lost+found and user), the memory's card opens /"
else
    fail "[1.5] Files: opening the disk's card: $(grep -E "^(Files: This PC: '|Files: read /home:|Files: read /:)" "$F14_H" | tr '\n' ' ')"
fi
if f14_order "$F14_H" "files: drag start 1 t.txt" "files: drag over $F14_DOC copy" "Files: 1 item dropped into $F14_DOC (copy)" \
       "files: drop copy 1 $F14_DOC" "Files: dropped 1 items into $F14_DOC (copy)" \
       "Files: read /tmp: 1 entries in 1 holds of at most 16, 1 shown" "$F14_RD4"; then
    pass "[1.5] Files (owner's resolution 1): a file of /tmp dropped on the sidebar's Documents (on the disk) is copied without Ctrl (another filesystem); it stays in /tmp"
else
    fail "[1.5] Files: a drop across filesystems: $(grep -E '^(files: drag (start|over) .*t\.txt|files: drag over /home/user/Documents |files: drop copy 1 /home/user/Documents$|Files: (1 item|dropped) .* \(copy\))' "$F14_H" | tr '\n' ' ')"
fi
F14_BUSY=$(awk -v a="files: drop copy 1 $F14_DOC/Box" '$0 == a { on = 1; next }
    on && /^desktop: pointer busy at / { b = 1; next }
    on && b && /^mouse: packet [0-9]+: / { p++ ; next }
    on && b && /^desktop: busy pointer: [0-9]+ ticks, [0-9]+ frames drawn$/ { print p + 0, $4, $6; exit }' "$F14_H")
if [ -n "$F14_BUSY" ] && [ "$(cut -d' ' -f1 <<< "$F14_BUSY")" -ge 2 ] && [ "$(cut -d' ' -f3 <<< "$F14_BUSY")" -ge 2 ] &&
   f14_order "$F14_H" "files: drop copy 1 $F14_DOC/Box" "Files: dropped 1 items into $F14_DOC/Box (copy)"; then
    pass "[1.5] Pointers (note 15): during an 8,000,000-byte copy by a Ctrl drop the pointer is busy and animated (packets, ticks, frames: $F14_BUSY), and the pointer's packets are taken while it runs"
else
    fail "[1.5] Pointers: the busy pointer: [$F14_BUSY] $(grep -E '^desktop: (pointer busy|busy pointer)' "$F14_H" | head -n 3 | tr '\n' ' ')"
fi
F14_P=$F14_W/part.img
disk_image extract "$F14_W/disk.img" "$F14_P" > /dev/null 2>&1 || F14_HOK=0
# f14_ls <folder>: its names in the partition (debugfs ls -p), a file's with its size.
f14_ls() {
    disk_debugfs "$F14_P" "ls -p $1" |
        awk -F/ 'NF >= 7 && $6 != "." && $6 != ".." { print $6 ($3 ~ /^10/ ? " " $7 : "") }' | LC_ALL=C sort | tr '\n' ' '
}
F14_DOCS=$(f14_ls /user/Documents)
F14_BOX=$(f14_ls /user/Documents/Box)
F14_FSCK=$(disk_fsck "$F14_P"); F14_FRC=$?
F14_FX=$(grep -vE '^(e2fsck [0-9]+\.[0-9]+.*|Pass [1-5]: .*|madire-test: [0-9]+/[0-9]+ files \(.*\), [0-9]+/[0-9]+ blocks|)$' <<< "$F14_FSCK")
echo "      H on disk: Documents: [$F14_DOCS] Box: [$F14_BOX] e2fsck -fn exit $F14_FRC${F14_FX:+: $F14_FX}"
if [ "$F14_HOK" -eq 1 ] && f14_order "$F14_H" "files: drag start 1 a.txt" "files: drag over $F14_DOC/Box move" \
       "Files: 1 item dropped into $F14_DOC/Box (move)" "Files: dropped 1 items into $F14_DOC/Box (move)" "$F14_RD3" &&
   [ "$F14_DOCS" = "Box big.bin 8000000 t.txt 6 " ] && [ "$F14_BOX" = "a.txt 6 big.bin 8000000 " ] &&
   [ "$F14_FRC" -eq 0 ] && [ -z "$F14_FX" ] && f14_health "$F14_H" "$F14_OH"; then
    pass "[1.5] Files (item 7): in Disk mode a drop moves a file onto a folder; after sync the disk holds the result (debugfs: Documents Box, big.bin, t.txt; Box a.txt, big.bin, 8,000,000 bytes); e2fsck -fn reports nothing; boot H's lines equal the model's, no panic"
else
    fail "[1.5] Files: a move on the disk: Documents [$F14_DOCS] Box [$F14_BOX] e2fsck $F14_FRC${F14_FX:+: $F14_FX} $(grep -E '^(EVENTS|MENUS|qmp_desktop)' <<< "$F14_OH" | tr '\n' ' ')"
fi
# H2: the same disk after a reboot.
DT_OUT=""
if [ -n "$F14_DISO" ] && [ "$F14_HOK" -eq 1 ]; then
    DT_DISK="$F14_W/disk.img" DT_UNTIL="" desktop_boot "$F14_H2" "$F14_DISO" 1024x768 ready rel:-1000,-1000 \
        "kseq:meta_l:down,e,meta_l:up" "wait:Files: read /home/user: 6 entries in 1 holds of at most 16, 6 shown" \
        to:fplace@2 click "wait:$F14_RD3" to:fitem@0 dclick \
        "wait:Files: read $F14_DOC/Box: 2 entries in 1 holds of at most 16, 2 shown" fsync to:desktop fsync
else : > "$F14_H2"; fi
F14_OH2=$DT_OUT
grep -E "^(WSCREEN|EVENTS|PACKETS|qmp_desktop)" <<< "$F14_OH2" | sed 's/^/      H2: /'
if f14_order "$F14_H2" "$F14_RD3" &&
   f14_rorder "$F14_H2" "^Files: read $F14_DOC/Box: 2 entries in 1 holds of at most 16, 2 shown\$" \
       "^files: item 0 F 6 [0-9]+ a\.txt\$" "^files: item 1 F 8000000 [0-9]+ big\.bin\$" &&
   f14_health "$F14_H2" "$F14_OH2"; then
    pass "[1.5] Files (item 7): the drag's move survives a reboot: the same disk shows a.txt (6 bytes) and the copied big.bin (8,000,000 bytes) in Box; no panic"
else
    fail "[1.5] Files: after the reboot: $(grep -E '^(Files: read |files: item [01] )' "$F14_H2" | tail -n 4 | tr '\n' ' ') $(grep -E '^(EVENTS|qmp_desktop)' <<< "$F14_OH2" | tr '\n' ' ')"
fi
# Boot I: Disk mode, read-only (an unknown RO_COMPAT flag, D11).
F14_TR=$F14_W/rotree
mkdir -p "$F14_TR/user/Documents/Sub"
for d in Desktop Downloads Pictures Music Videos; do mkdir -p "$F14_TR/user/$d"; done
printf 'alpha\n' > "$F14_TR/user/Documents/a.txt"
F14_IOK=1
disk_mkfs "$F14_W/ro.img" 4096 1024 256 256 "$F14_TR" > "$F14_W/romkfs.txt" 2>&1 &&
    python3 -I -B "$(dirname "$0")/ext2_view.py" set "$F14_W/ro.img" "$F14_W/ro-fs.img" $((1024 + 100)) 4 0x8 or > /dev/null 2>&1 &&
    disk_image mbr "$F14_W/ro-fs.img" "$F14_W/rodisk.img" > /dev/null 2>&1 || F14_IOK=0
F14_RSTATS=$(disk_debugfs "$F14_W/ro.img" "stats" 2>/dev/null)
F14_RBC=$(sed -nE 's/^Block count: +([0-9]+)$/\1/p' <<< "$F14_RSTATS")
F14_RFB=$(sed -nE 's/^Free blocks: +([0-9]+)$/\1/p' <<< "$F14_RSTATS")
F14_RSUM0=$(sha256sum "$F14_W/rodisk.img" 2>/dev/null | cut -c1-64)
DT_OUT=""
if [ -n "$F14_DISO" ] && [ "$F14_IOK" -eq 1 ]; then
    DT_DISK="$F14_W/rodisk.img" DT_UNTIL="" desktop_boot "$F14_I" "$F14_DISO" 1024x768 ready rel:-1000,-1000 \
        "kseq:meta_l:down,e,meta_l:up" "wait:Files: read /home/user: 6 entries in 1 holds of at most 16, 6 shown" \
        to:fplace@8 click "wait:Files: This PC: 2 storage areas" fsync \
        to:fplace@2 click "wait:Files: read $F14_DOC: 2 entries in 1 holds of at most 16, 2 shown" fsync \
        to:fitem@1 press to:fitem@0 fsync release "wait:Files: drop refused (read-only): nothing changed" fsync \
        to:fitem@1 press to:fplace@7 fsync release "wait:Files: drop refused (read-only): nothing changed" fsync \
        to:desktop fsync
else : > "$F14_I"; fi
F14_OI=$DT_OUT
F14_RSUM1=$(sha256sum "$F14_W/rodisk.img" 2>/dev/null | cut -c1-64)
grep -E "^(Files: |files: (card|drag over|drop no) |ext2: )" "$F14_I" | head -n 20 | sed 's/^/      /'
grep -E "^(WSCREEN|EVENTS|PACKETS|qmp_desktop)" <<< "$F14_OI" | sed 's/^/      I: /'
F14_IC1=$(f14_card "$F14_I" 1 disk 1 1 "$F14_DISK (read-only)")
if [ "$F14_IOK" -eq 1 ] && [ -n "$F14_RBC" ] && [ "$F14_IC1" = "$(( (F14_RBC - F14_RFB) * 1024 )) $(( F14_RBC * 1024 ))" ] &&
   ! grep -qE '^files: card 2 ' "$F14_I"; then
    pass "[1.5] Files (note 15): a disk mounted read-only shows its card as '$F14_DISK (read-only)' with its figures (no CD card without a CD drive)"
else
    fail "[1.5] Files: the read-only card: [$F14_IC1] superblock $F14_RBC/$F14_RFB $(grep -E '^files: card ' "$F14_I" | head -n 3 | tr '\n' ' ')"
fi
if f14_order "$F14_I" "files: drag over $F14_DOC/Sub no (read-only)" "Files: drop refused (read-only): nothing changed" \
       "files: drag over Trash no (read-only)" "Files: drop refused (read-only): nothing changed" &&
   [ -n "$F14_RSUM0" ] && [ "$F14_RSUM0" = "$F14_RSUM1" ] && f14_health "$F14_I" "$F14_OI"; then
    pass "[1.5] Files (note 15): on a read-only disk a drop onto a folder or the Trash is refused (read-only), nothing changes (the disk image's SHA-256 unchanged); boot I's lines equal the model's, no panic"
else
    fail "[1.5] Files: drops on a read-only disk: $(grep -E '^(files: drag over|Files: drop refused)' "$F14_I" | head -n 4 | tr '\n' ' ') image ${F14_RSUM0:0:12} -> ${F14_RSUM1:0:12}"
fi
echo "      [1.5] This PC, pointers, box selection, drag and drop (part 6): $(( $(date +%s) - F14_T0 )) s (report only)"

section "[1.5] The desktop's icons, menus and dialog: Live boots J1-J3, K (no memory for Files) and Disk boot L (test=desktop, 1024x768x32; stage 15b)"
# docs/plans/1.5.md, C6b, C7, notes (12)(a), (14), (16) and the S15b
# decisions D1-D9. Five boots at 1024x768 (desktoplog, mouselog), each
# screen against tests/desktop_ref.py (the icons and the dialog drawn from
# the kernel's "files: desk" and "files: dialog" lines, the windows and
# menus from the model). J1 (livehome): a Desktop folder made in the Console
# (Projects, b.txt, notes.txt) read when the desktop gains the focus; a
# click and a Ctrl click; a box selection; Home and Down (the ring); Shift,
# Ctrl and Alt alone open nothing; F2 renames b.txt to c.txt; a desktop
# icon's menu and the Trash icon's; the desktop menu's New Folder (renamed
# Work); Ctrl+C on an icon and Files' Ctrl+V (one clipboard); a double click
# on a folder icon opens it in Files. J2 (livehome): the M menu's Files row;
# a desktop icon dragged onto Files' Documents (move); a Files item dragged
# onto the desktop (move); an icon dragged onto the Trash icon (the Trash
# full); Shift+Delete: the desktop's dialog, Esc, then Delete; the Trash
# icon's Empty Trash (its question in the dialog); a double click on the
# Trash icon opens Files' Trash view. J3 (livehome): Shift click and
# Ctrl+A; a refused drop; a Ctrl copy by drag; the Menu key; Ctrl+X and
# Files' Ctrl+V; F5 in Files and on the desktop; Alt+Enter; the desktop's
# Paste with Files closed; Shift+F10 and the desktop menu's Refresh.
# K (filesnomem, D1): no memory for
# Files when the desktop starts: only the Trash icon; the desktop menu's
# New Folder, New File, Paste and Refresh greyed; Files shows its message.
# L (Disk mode, a marked read-write disk): New Folder renamed Kept, New
# File renamed plan.txt, F2,
# a drag into Files' Documents, Delete to the Trash (stage 17: plan.txt
# dropped on Files showing /tmp, copied), Shut down; then
# debugfs and e2fsck -fn on the disk image.
# Every value below was worked out from the rules.
D15_T0=$(date +%s)
D15_D=/home/user/Desktop
D15_DOC=/home/user/Documents
D15_J1=$OUT/serial-desk15-j1.log
D15_J2=$OUT/serial-desk15-j2.log
D15_K=$OUT/serial-desk15-k.log
D15_XY='\(-?[0-9]+, -?[0-9]+\)'
d15_read() { printf 'Files: desktop: %s read: %s items (%s shown), the Trash %s' "$D15_D" "$1" "$1" "$2"; }
D15_SET1="type:mkdir $D15_D/Projects{ret}{wait:1}echo alpha > $D15_D/notes.txt{ret}{wait:1}"
D15_SET1="${D15_SET1}echo beta > $D15_D/b.txt{ret}{wait:1}"
desktop_iso "desk15" "test=desktop livehome desktoplog mouselog" ""
DT_OUT=""
if [ -n "$DT_ISO" ]; then
    DT_UNTIL="" desktop_boot "$D15_J1" "$DT_ISO" 1024x768 ready rel:-1000,-1000 "type:x" "$D15_SET1" \
        to:min@Console click "wait:$(d15_read 3 empty)" fsync to:dspace fsync wshot \
        to:dicon@2 click "kseq:ctrl:down" to:dicon@3 click "kseq:ctrl:up" fsync wshot \
        to:dspace press to:dicon@1 fsync wshot release "wait:Files: desktop: box selection done: 3 icons selected" fsync \
        to:dspace click fsync "kseq:home" "kseq:down" "kseq:down" fsync wshot \
        "kseq:shift" "kseq:ctrl" "kseq:alt" fsync \
        "kseq:f2" fsync to:dfield fsync wshot "type:c.txt{ret}" "wait:Files: desktop: 'b.txt' renamed to 'c.txt'" \
        "wait:$(d15_read 3 empty)" fsync \
        to:dicon@3 rpress rrelease fmenu:mouse fsync wshot "kseq:esc" fsync \
        to:dicon@0 rpress rrelease fmenu:mouse fsync "kseq:esc" fsync \
        to:dspace rpress rrelease fsync wshot "to:row@New Folder" click \
        "wait:Files: desktop: folder 'New Folder' made in $D15_D" "wait:files: desk field 10 2 1 New Folder" \
        "type:Work{ret}" "wait:Files: desktop: 'New Folder' renamed to 'Work'" "wait:$(d15_read 4 empty)" fsync \
        to:dicon@4 click "kseq:ctrl:down,c,ctrl:up" "wait:Files: desktop: 1 items copied from $D15_D" \
        "kseq:meta_l:down,e,meta_l:up" "wait:Files: read /home/user: 6 entries in 1 holds of at most 16, 6 shown" \
        to:fplace@2 click "wait:Files: read $D15_DOC: 0 entries in 1 holds of at most 16, 0 shown" fsync \
        "kseq:ctrl:down,v,ctrl:up" "wait:Files: pasted 1 items into $D15_DOC (copy)" \
        "wait:Files: read $D15_DOC: 1 entries in 1 holds of at most 16, 1 shown" fsync to:dspace fsync wshot \
        to:dicon@1 dclick "wait:Files: desktop: 'Projects' opened" fopen \
        "wait:Files: read $D15_D/Projects: 0 entries in 1 holds of at most 16, 0 shown" fsync to:dspace fsync
else : > "$D15_J1"; fi
D15_O1=$DT_OUT
grep -E "^(Files: desktop|Desktop: |files: desk (items|item|band)|desktop: menu (desktop|Desktop item|Trash icon) opened)" "$D15_J1" |
    head -n 60 | sed 's/^/      /'
grep -E "^(WSCREEN|EVENTS|MENUS|PACKETS|qmp_desktop)" <<< "$D15_O1" | sed 's/^/      J1: /'
if f14_order "$D15_J1" "$(d15_read 3 empty)" "files: desk items 3 3 exists=1 writable=1 trash=0" "files: desk item 1 D Projects" \
       "files: desk item 2 F b.txt" "files: desk item 3 F notes.txt" &&
   grep -qE "^Files: desktop: $D15_D read: 0 items \(0 shown\), the Trash empty$" "$D15_J1" && f14_ws 1 "$D15_O1"; then
    pass "[1.5] Desktop (C7): the Desktop folder is read when the desktop starts (0 items) and again when it gains the focus: the Trash, then Projects, b.txt and notes.txt (folders first, by name) as icons in a column from the top left, each with its edge and its name on a plate (the screen pixel for pixel)"
else
    fail "[1.5] Desktop: the icons read: $(grep -E '^(Files: desktop: .* read|files: desk items)' "$D15_J1" | head -n 4 | tr '\n' ' ') $(grep -E '^(WSCREEN 1 |qmp_desktop)' <<< "$D15_O1" | tr '\n' ' ')"
fi
if grep -qE '^files: desk state n=4 sel=2 cursor=2 ring=0 ' "$D15_J1" && grep -qE '^files: desk state n=4 sel=2,3 cursor=3 ring=0 ' "$D15_J1" &&
   f14_ws 2 "$D15_O1"; then
    pass "[1.5] Desktop (D6): a click selects an icon alone, a Ctrl click adds one (sel=2,3; their fill and accent bar: the screen pixel for pixel)"
else
    fail "[1.5] Desktop: click and Ctrl click: $(grep -E '^files: desk state ' "$D15_J1" | head -n 4 | tr '\n' ' ') $(grep -E '^(WSCREEN 2 |qmp_desktop)' <<< "$D15_O1" | tr '\n' ' ')"
fi
if f14_order "$D15_J1" "Files: desktop: box selection done: 3 icons selected" "files: desk band done 3" &&
   grep -qE '^files: desk state n=4 sel=1,2,3 .* band=[0-9]+,[0-9]+,[1-9][0-9]*,[1-9][0-9]*$' "$D15_J1" && f14_ws 3 "$D15_O1"; then
    pass "[1.5] Desktop (note 14): a press on the desktop's space and a drag draw the band; the icons it meets are selected (sel=1,2,3, the band drawn: the screen pixel for pixel); the release keeps them"
else
    fail "[1.5] Desktop: box selection: $(grep -E '^(Files: desktop: box|files: desk band)' "$D15_J1" | head -n 3 | tr '\n' ' ') $(grep -E '^(WSCREEN 3 |qmp_desktop)' <<< "$D15_O1" | tr '\n' ' ')"
fi
if f14_rorder "$D15_J1" '^files: desk state n=4 sel=0 cursor=0 ring=1 ' '^files: desk state n=4 sel=1 cursor=1 ring=1 ' \
       '^files: desk state n=4 sel=2 cursor=2 ring=1 ' && f14_ws 4 "$D15_O1"; then
    pass "[1.5] Desktop (D6): with no window focused Home focuses the Trash and Down moves down the column, each icon selected alone with the focus ring (the screen pixel for pixel)"
else
    fail "[1.5] Desktop: the keys: $(grep -E '^files: desk state .* ring=1 ' "$D15_J1" | head -n 3 | tr '\n' ' ') $(grep -E '^(WSCREEN 4 |qmp_desktop)' <<< "$D15_O1" | tr '\n' ' ')"
fi
if [ "$(grep -cxF "Desktop: a key opened the Console window (the key is not typed)" "$D15_J1")" -eq 1 ] &&
   grep -qxF "desktop: minimise Console" "$D15_J1" &&
   awk '$0 == "desktop: minimise Console" { m = 1; next } m && /^desktop: (restore|focus) Console/ { bad = 1 }
        END { exit !(m && !bad) }' "$D15_J1" && grep -qE "^EVENTS predicted=([0-9]+) logged=\1 same=yes$" <<< "$D15_O1"; then
    pass "[1.5] Desktop (D6): Shift, Ctrl and Alt alone, pressed and released with no window focused, open nothing (the minimised Console window stays minimised; the only key that opened it is the boot's first)"
else
    fail "[1.5] Desktop: modifiers alone: $(grep -cxF "Desktop: a key opened the Console window (the key is not typed)" "$D15_J1") opened lines; after the minimise: $(awk '$0 == "desktop: minimise Console" { m = 1; next } m && /^desktop: (restore|focus) Console/' "$D15_J1" | head -n 2 | tr '\n' ' ')"
fi
if f14_order "$D15_J1" "files: desk field 5 0 1 b.txt" "Files: desktop: 'b.txt' renamed to 'c.txt'" "files: desk item 2 F c.txt" &&
   f14_rorder "$D15_J1" '^files: desk field 5 0 1 b\.txt$' "^desktop: pointer ibeam at $D15_XY\$" && f14_ws 5 "$D15_O1"; then
    pass "[1.5] Desktop (D6): F2 opens the rename field at the icon's name (the whole name selected, the I-beam over it: the screen pixel for pixel); typing c.txt and Enter renames b.txt to c.txt"
else
    fail "[1.5] Desktop: rename: $(grep -E "^(files: desk field|Files: desktop: '.*' renamed)" "$D15_J1" | head -n 3 | tr '\n' ' ') $(grep -E '^(WSCREEN 5 |qmp_desktop)' <<< "$D15_O1" | tr '\n' ' ')"
fi
# 1.5 stage 15f (CHANGED): 264x368 -> 264x404, 9 -> 10 bits (Pin to taskbar, row 9).
if grep -qE "^desktop: menu Desktop item opened by the mouse at \(([0-9]+), ([0-9]+)\) 264x404, greyed 0000100000 ticked 0000000000$" "$D15_J1" &&
   grep -qxF "desktop: menu Desktop item closed (Esc)" "$D15_J1" &&
   grep -qE "^desktop: menu Trash icon opened by the mouse at $D15_XY 264x80, greyed 01 ticked 00$" "$D15_J1" &&
   grep -qxF "desktop: menu Trash icon closed (Esc)" "$D15_J1" && f14_ws 6 "$D15_O1"; then
    pass "[1.5] Desktop (C7): a right press on an icon selects it and opens its menu at the pointer (Open, Cut, Copy, Copy as path, Paste, Rename, Move to Trash, Properties, Pin to M panel; Paste greyed with nothing cut or copied: the screen pixel for pixel); on the Trash icon its own menu (Open; Empty Trash greyed while the Trash is empty); Esc closes each"
else
    fail "[1.5] Desktop: the icons' menus: $(grep -E '^desktop: menu (Desktop item|Trash icon) ' "$D15_J1" | head -n 4 | tr '\n' ' ') $(grep -E '^(WSCREEN 6 |qmp_desktop)' <<< "$D15_O1" | tr '\n' ' ')"
fi
if grep -qE "^desktop: menu desktop opened by the mouse at $D15_XY 264x242, greyed 001000 ticked 000000$" "$D15_J1" &&
   f14_order "$D15_J1" "desktop: menu desktop: New Folder chosen" "Files: desktop: folder 'New Folder' made in $D15_D" \
       "files: desk field 10 2 1 New Folder" "Files: desktop: 'New Folder' renamed to 'Work'" "$(d15_read 4 empty)" \
       "files: desk item 2 D Work" && f14_ws 7 "$D15_O1"; then
    pass "[1.5] Desktop (C6b): a right press on the desktop's space opens the desktop menu (New Folder, New File, Paste, Refresh, Open Console, About Madire OS; Paste greyed with nothing cut or copied: the screen pixel for pixel); New Folder makes 'New Folder' in the Desktop folder with its rename field open; Work and Enter rename it"
else
    fail "[1.5] Desktop: the desktop menu's New Folder: $(grep -E "^(desktop: menu desktop|Files: desktop: (folder|'New))" "$D15_J1" | head -n 4 | tr '\n' ' ') $(grep -E '^(WSCREEN 7 |qmp_desktop)' <<< "$D15_O1" | tr '\n' ' ')"
fi
if f14_order "$D15_J1" "Files: desktop: 1 items copied from $D15_D" "Files: pasted 1 items into $D15_DOC (copy)" \
       "Files: read $D15_DOC: 1 entries in 1 holds of at most 16, 1 shown" &&
   grep -qE '^files: item 0 F 6 [0-9]+ notes\.txt$' "$D15_J1" && f14_ws 8 "$D15_O1"; then
    pass "[1.5] Desktop (one clipboard): Ctrl+C on a desktop icon copies it; Files' Ctrl+V pastes it into Documents (notes.txt, 6 bytes; the screen pixel for pixel)"
else
    fail "[1.5] Desktop: the shared clipboard: $(grep -E '^(Files: desktop: .* copied|Files: pasted)' "$D15_J1" | head -n 2 | tr '\n' ' ') $(grep -E '^(WSCREEN 8 |qmp_desktop)' <<< "$D15_O1" | tr '\n' ' ')"
fi
if f14_order "$D15_J1" "Files: desktop: 'Projects' opened" "Files: read $D15_D/Projects: 0 entries in 1 holds of at most 16, 0 shown" &&
   grep -qE '^files: path [0-9]+ /home/user/Desktop/Projects$' "$D15_J1"; then
    pass "[1.5] Desktop (C7): a double click on a folder icon opens that folder in Files (Files raised and focused, at /home/user/Desktop/Projects)"
else
    fail "[1.5] Desktop: opening a folder icon: $(grep -E "^(Files: desktop: '.*' opened|Files: read $D15_D/)" "$D15_J1" | head -n 2 | tr '\n' ' ')"
fi
if f14_health "$D15_J1" "$D15_O1"; then
    pass "[1.5] Desktop: boot J1's window and menu lines equal the model's (EVENTS, MENUS), every packet exact, no panic"
else
    fail "[1.5] Desktop: boot J1's lines: $(grep -E '^(EVENTS|MENUS|PACKETS|qmp_desktop)' <<< "$D15_O1" | tr '\n' ' ')"
fi
# J2: drag and drop between the desktop and Files, the Trash icon, the dialog.
D15_SET2="type:mkdir $D15_D/Box{ret}{wait:1}echo alpha > $D15_D/a.txt{ret}{wait:1}"
D15_SET2="${D15_SET2}echo beta > $D15_D/b.txt{ret}{wait:1}echo delta > $D15_DOC/d.txt{ret}{wait:1}"
D15_TF=/home/user/.local/share/Trash/files
DT_OUT=""
if [ -n "$DT_ISO" ]; then
    DT_UNTIL="" desktop_boot "$D15_J2" "$DT_ISO" 1024x768 ready rel:-1000,-1000 "type:x" "$D15_SET2" \
        to:min@Console click "wait:$(d15_read 3 empty)" fsync \
        to:m click "to:row@Files" click "wait:Files: read /home/user: 6 entries in 1 holds of at most 16, 6 shown" \
        to:fplace@2 click "wait:Files: read $D15_DOC: 1 entries in 1 holds of at most 16, 1 shown" fsync to:dspace fsync wshot \
        to:dicon@2 press to:fplace@2 fsync wshot release "wait:Files: 1 item dropped into $D15_DOC (move)" \
        "wait:Files: dropped 1 items into $D15_DOC (move)" "wait:Files: read $D15_DOC: 2 entries in 1 holds of at most 16, 2 shown" \
        "wait:$(d15_read 2 empty)" fsync \
        to:fitem@1 press to:dspace fsync wshot release "wait:Files: 1 item dropped into $D15_D (move)" \
        "wait:Files: dropped 1 items into $D15_D (move)" "wait:$(d15_read 3 empty)" fsync \
        to:dspace click to:dicon@2 press to:dicon@0 fsync wshot release "wait:Files: 1 item dropped on the Trash" \
        "wait:Files: 'b.txt' moved to the Trash as 'b.txt' (info file first)" "wait:$(d15_read 2 full)" fsync to:dspace fsync wshot \
        to:dspace click to:dicon@2 click "kseq:shift:down,delete,shift:up" "wait:Desktop: dialog: 'Delete 'd.txt' permanently?' (Cancel, Delete)" \
        fsync wshot "kseq:esc" "wait:Desktop: dialog closed (Cancel)" fsync \
        "kseq:shift:down,delete,shift:up" "wait:Desktop: dialog: 'Delete 'd.txt' permanently?' (Cancel, Delete)" fsync \
        to:dbtn@Delete click "wait:Files: 'd.txt' deleted permanently" "wait:$(d15_read 1 full)" fsync \
        to:dicon@0 rpress rrelease fmenu:mouse "to:row@Empty Trash" click fsync wshot \
        "to:dbtn@Empty Trash" click "wait:$(d15_read 1 empty)" fsync \
        to:dicon@0 dclick "wait:Files: desktop: the Trash opened" fopen \
        "wait:Files: read $D15_TF: 0 entries in 1 holds of at most 16, 0 shown" fsync to:dspace fsync
else : > "$D15_J2"; fi
D15_O2=$DT_OUT
grep -E "^(Files: |Desktop: |files: (drag start|desk items))" "$D15_J2" | grep -vE '^Files: read /home/user: ' | head -n 60 | sed 's/^/      /'
grep -E "^(WSCREEN|EVENTS|MENUS|PACKETS|qmp_desktop)" <<< "$D15_O2" | sed 's/^/      J2: /'
if f14_order "$D15_J2" "desktop: menu M panel: Files chosen" "desktop: menu M panel closed (a row chosen)" "Desktop: the M menu opened Files" \
       "desktop: open Files at (152, 88) 720x552" && ! grep -qxF "desktop: shortcut Super+E" "$D15_J2" && f14_ws 1 "$D15_O2"; then
    pass "[1.5] Desktop (D9): the M menu's Files row opens the Files window as Super+E does (152, 88) 720x552, the desktop's icons beside it (the screen pixel for pixel)"
else
    fail "[1.5] Desktop: the M menu's Files row: $(grep -E '^(desktop: menu M|Desktop: the M menu|desktop: open Files)' "$D15_J2" | head -n 4 | tr '\n' ' ') $(grep -E '^(WSCREEN 1 |qmp_desktop)' <<< "$D15_O2" | tr '\n' ' ')"
fi
if f14_order "$D15_J2" "Files: dragging 1 item from $D15_D" "files: drag start 1 a.txt" "Files: 1 item dropped into $D15_DOC (move)" \
       "Files: dropped 1 items into $D15_DOC (move)" "$(d15_read 2 empty)" &&
   grep -qE '^files: item 0 F 6 [0-9]+ a\.txt$' "$D15_J2" && f14_ws 2 "$D15_O2"; then
    pass "[1.5] Desktop (C7): a desktop icon dragged onto Files' Documents (the badge 'a.txt' with its icon, the drop target: the screen pixel for pixel) is moved there; the desktop shows two items"
else
    fail "[1.5] Desktop: a drag from the desktop: $(grep -E '^(Files: dragging|files: drag start|Files: (1 item )?dropped)' "$D15_J2" | head -n 4 | tr '\n' ' ') $(grep -E '^(WSCREEN 2 |qmp_desktop)' <<< "$D15_O2" | tr '\n' ' ')"
fi
if f14_order "$D15_J2" "Files: dragging 1 item from $D15_DOC" "files: drag start 1 d.txt" "Files: 1 item dropped into $D15_D (move)" \
       "Files: dropped 1 items into $D15_D (move)" "$(d15_read 3 empty)" "files: desk item 3 F d.txt" && f14_ws 3 "$D15_O2"; then
    pass "[1.5] Desktop (C7): a Files item dragged onto the desktop's space (the screen pixel for pixel) is moved into the Desktop folder and shown as an icon"
else
    fail "[1.5] Desktop: a drag onto the desktop: $(grep -E "^(Files: dragging|Files: (1 item )?dropped .*$D15_D)" "$D15_J2" | head -n 3 | tr '\n' ' ') $(grep -E '^(WSCREEN 3 |qmp_desktop)' <<< "$D15_O2" | tr '\n' ' ')"
fi
if f14_order "$D15_J2" "files: drag start 1 b.txt" "Files: 1 item dropped on the Trash" \
       "Files: 'b.txt' moved to the Trash as 'b.txt' (info file first)" "$(d15_read 2 full)" &&
   grep -qE '^files: desk state n=4 sel=2 cursor=[0-9-]+ ring=0 drop=0 ' "$D15_J2" &&
   grep -qE '^files: desk items 2 2 exists=1 writable=1 trash=1$' "$D15_J2" && f14_ws 4 "$D15_O2" && f14_ws 5 "$D15_O2"; then
    pass "[1.5] Desktop (C7): an icon dragged onto the Trash icon (its drop mark: the screen pixel for pixel) goes to the Trash; the Trash icon shows it full (the screen pixel for pixel)"
else
    fail "[1.5] Desktop: a drop on the Trash icon: $(grep -E "^(Files: 1 item dropped on|Files: 'b.txt' moved|files: desk items 2 )" "$D15_J2" | head -n 3 | tr '\n' ' ') $(grep -E '^(WSCREEN [45] |qmp_desktop)' <<< "$D15_O2" | tr '\n' ' ')"
fi
if f14_order "$D15_J2" "Desktop: dialog: 'Delete 'd.txt' permanently?' (Cancel, Delete)" "files: dialog text Delete 'd.txt' permanently?" \
       "files: dialog buttons Cancel|Delete" "Desktop: dialog closed (Cancel)" "files: dialog closed" &&
   grep -qE '^files: dialog state at=332,278,360,172 focus=0 ring=1 st=00 close=0$' "$D15_J2" && f14_ws 6 "$D15_O2"; then
    pass "[1.5] Desktop (D3): Shift+Delete on an icon asks in the desktop's dialog (360x172 dp, centred above the taskbar, Cancel focused with the ring: the screen pixel for pixel); Esc answers Cancel and closes it, nothing deleted"
else
    fail "[1.5] Desktop: the dialog: $(grep -E '^(Desktop: dialog|files: dialog (state|closed))' "$D15_J2" | head -n 4 | tr '\n' ' ') $(grep -E '^(WSCREEN 6 |qmp_desktop)' <<< "$D15_O2" | tr '\n' ' ')"
fi
if f14_order "$D15_J2" "Desktop: dialog closed (Cancel)" "Desktop: dialog: 'Delete 'd.txt' permanently?' (Cancel, Delete)" \
       "Desktop: dialog closed (Delete)" "Files: 'd.txt' deleted permanently" "$(d15_read 1 full)" &&
   [ "$(grep -cxF "Files: 'd.txt' deleted permanently" "$D15_J2")" -eq 1 ]; then
    pass "[1.5] Desktop (D3): asked again, a click on the dialog's Delete deletes d.txt permanently (once); the desktop shows one item"
else
    fail "[1.5] Desktop: Delete in the dialog: $(grep -E "^(Desktop: dialog|Files: 'd.txt' deleted)" "$D15_J2" | head -n 5 | tr '\n' ' ')"
fi
if grep -qE "^desktop: menu Trash icon opened by the mouse at $D15_XY 264x80, greyed 00 ticked 00$" "$D15_J2" &&
   f14_order "$D15_J2" "desktop: menu Trash icon: Empty Trash chosen" "files: dialog buttons Cancel|Empty Trash" \
       "Desktop: dialog closed (Empty Trash)" "$(d15_read 1 empty)" &&
   grep -qE "^Desktop: dialog: 'Empty the Trash\? 1 item will be +deleted permanently\.' \(Cancel, Empty Trash\)$" "$D15_J2" &&
   f14_ws 7 "$D15_O2"; then
    pass "[1.5] Desktop (C7, D3): the full Trash icon's menu has Empty Trash live; it asks in the desktop's dialog ('Empty the Trash? 1 item will be deleted permanently.' on two lines: the screen pixel for pixel); Empty Trash empties it and the icon shows it empty"
else
    fail "[1.5] Desktop: Empty Trash: $(grep -E '^(desktop: menu Trash icon|Desktop: dialog)' "$D15_J2" | tail -n 4 | tr '\n' ' ') $(grep -E '^(WSCREEN 7 |qmp_desktop)' <<< "$D15_O2" | tr '\n' ' ')"
fi
if f14_order "$D15_J2" "$(d15_read 1 empty)" "Files: desktop: the Trash opened" "Files: read $D15_TF: 0 entries in 1 holds of at most 16, 0 shown" &&
   f14_health "$D15_J2" "$D15_O2"; then
    pass "[1.5] Desktop (C7): a double click on the Trash icon opens Files' Trash view; boot J2's window and menu lines equal the model's (EVENTS, MENUS), every packet exact, no panic"
else
    fail "[1.5] Desktop: the Trash icon opened, or boot J2's lines: $(grep -E '^Files: desktop: the Trash' "$D15_J2" | head -n 1) $(grep -E '^(EVENTS|MENUS|PACKETS|qmp_desktop)' <<< "$D15_O2" | tr '\n' ' ')"
fi
# J3: Shift and Ctrl+A, a refused drop, a Ctrl copy by drag, the Menu key,
# Ctrl+X with Files' Paste, F5 (Files and the desktop), Alt+Enter, the
# desktop's Paste with Files closed, Shift+F10 and the desktop menu's Refresh.
D15_J3=$OUT/serial-desk15-j3.log
D15_SET3="type:mkdir $D15_D/Box{ret}{wait:1}echo alpha > $D15_D/a.txt{ret}{wait:1}"
D15_SET3="${D15_SET3}echo beta > $D15_D/b.txt{ret}{wait:1}echo gamma > $D15_D/c.txt{ret}{wait:1}"
DT_OUT=""
if [ -n "$DT_ISO" ]; then
    DT_UNTIL="" desktop_boot "$D15_J3" "$DT_ISO" 1024x768 ready rel:-1000,-1000 "type:x" "$D15_SET3" \
        to:min@Console click "wait:$(d15_read 4 empty)" fsync \
        to:dicon@2 click "kseq:shift:down" to:dicon@4 click "kseq:shift:up" fsync \
        "kseq:ctrl:down,a,ctrl:up" fsync to:dspace fsync wshot \
        to:dspace click to:dicon@2 press to:dicon@3 fsync wshot release \
        "wait:Files: drop refused (not a folder): nothing changed" fsync \
        to:dspace click to:dicon@2 press to:dicon@1 "kseq:ctrl:down" fsync wshot release \
        "wait:Files: 1 item dropped into $D15_D/Box (copy)" "kseq:ctrl:up" "wait:Files: dropped 1 items into $D15_D/Box (copy)" fsync \
        to:dspace click to:dicon@2 click "kseq:compose" fmenu:key fsync wshot "kseq:esc" fsync \
        to:dicon@3 click "kseq:ctrl:down,x,ctrl:up" "wait:Files: desktop: 1 items cut from $D15_D" \
        "kseq:meta_l:down,e,meta_l:up" "wait:Files: read /home/user: 6 entries in 1 holds of at most 16, 6 shown" \
        to:fplace@2 click "wait:Files: read $D15_DOC: 0 entries in 1 holds of at most 16, 0 shown" fsync \
        "kseq:ctrl:down,v,ctrl:up" "wait:Files: pasted 1 items into $D15_DOC (move)" \
        "wait:Files: read $D15_DOC: 1 entries in 1 holds of at most 16, 1 shown" "wait:$(d15_read 3 empty)" fsync \
        "kseq:f5" "wait:Files: Refresh: $D15_DOC read again" fsync \
        to:dicon@2 click "kseq:alt:down,ret,alt:up" "wait:Files: desktop: Properties of 'a.txt'" fopen \
        "wait:Files: read $D15_D: 3 entries in 1 holds of at most 16, 3 shown" fsync to:dspace fsync wshot \
        to:fplace@2 click "wait:Files: read $D15_DOC: 1 entries in 1 holds of at most 16, 1 shown" fsync \
        to:fitem@0 click "kseq:ctrl:down,c,ctrl:up" "wait:Files: 1 items copied from $D15_DOC" \
        to:close@Files click fsync to:dspace click "kseq:ctrl:down,v,ctrl:up" \
        "wait:Files: pasted 1 items into $D15_D (copy)" "wait:$(d15_read 4 empty)" fsync \
        to:dspace click "kseq:f5" "wait:Files: desktop: Refresh: $D15_D read again" fsync \
        "kseq:shift:down,f10,shift:up" fmenu:key fsync wshot "to:row@Refresh" click fsync to:dspace fsync
else : > "$D15_J3"; fi
D15_O3=$DT_OUT
grep -E "^(Files: |files: (drag|drop|panel) |desktop: menu (desktop|Desktop item) opened)" "$D15_J3" |
    grep -vE '^Files: read /home/user: ' | head -n 60 | sed 's/^/      /'
grep -E "^(WSCREEN|EVENTS|MENUS|PACKETS|qmp_desktop)" <<< "$D15_O3" | sed 's/^/      J3: /'
if f14_rorder "$D15_J3" '^files: desk state n=5 sel=2 cursor=2 ' '^files: desk state n=5 sel=2,3,4 cursor=4 ' \
       '^files: desk state n=5 sel=1,2,3,4 ' && ! grep -qE '^files: desk state n=5 sel=0,' "$D15_J3" && f14_ws 1 "$D15_O3"; then
    pass "[1.5] Desktop (D6): a Shift click selects the icons from the anchor to it (sel=2,3,4); Ctrl+A selects every item but the Trash (sel=1,2,3,4: the screen pixel for pixel)"
else
    fail "[1.5] Desktop: Shift click and Ctrl+A: $(grep -E '^files: desk state ' "$D15_J3" | head -n 5 | grep -oE 'sel=[^ ]*' | tr '\n' ' ') $(grep -E '^(WSCREEN 1 |qmp_desktop)' <<< "$D15_O3" | tr '\n' ' ')"
fi
if f14_order "$D15_J3" "files: drag start 1 a.txt" "files: drag over b.txt no (not a folder)" \
       "Files: drop refused (not a folder): nothing changed" "files: drop no (not a folder)" &&
   ! grep -qE '^files: desk state .* drop=3 ' "$D15_J3" && f14_ws 2 "$D15_O3"; then
    pass "[1.5] Desktop (C7): an icon dragged onto a file icon is refused (not a folder: the not-allowed pointer, no drop mark: the screen pixel for pixel); nothing changes"
else
    fail "[1.5] Desktop: a refused drop: $(grep -E '^(files: drag over b\.txt|Files: drop refused|files: drop no)' "$D15_J3" | head -n 3 | tr '\n' ' ') $(grep -E '^(WSCREEN 2 |qmp_desktop)' <<< "$D15_O3" | tr '\n' ' ')"
fi
if f14_order "$D15_J3" "files: drag over $D15_D/Box move" "files: drag over $D15_D/Box copy" \
       "Files: 1 item dropped into $D15_D/Box (copy)" "Files: dropped 1 items into $D15_D/Box (copy)" &&
   grep -qE '^files: desk state n=5 sel=2 cursor=2 ring=0 drop=1 ' "$D15_J3" && f14_ws 3 "$D15_O3"; then
    pass "[1.5] Desktop (note 14): Ctrl pressed during a drag onto a folder icon turns the move into a copy (the drop mark on Box, the copy pointer: the screen pixel for pixel); a.txt is copied into Box and stays on the desktop"
else
    fail "[1.5] Desktop: a Ctrl copy by drag: $(grep -E "^(files: drag over $D15_D/Box|Files: (1 item )?dropped .*Box)" "$D15_J3" | head -n 4 | tr '\n' ' ') $(grep -E '^(WSCREEN 3 |qmp_desktop)' <<< "$D15_O3" | tr '\n' ' ')"
fi
# 1.5 stage 15f (CHANGED): 264x368 -> 264x404, 9 -> 10 bits (Pin to taskbar, row 9).
if grep -qE '^desktop: menu Desktop item opened by the keyboard at \(56, 272\) 264x404, greyed 0000100000 ticked 0000000000,' "$D15_J3" &&
   grep -qxF "desktop: menu Desktop item closed (Esc)" "$D15_J3" && f14_ws 4 "$D15_O3"; then
    pass "[1.5] Desktop (D6): the Menu key opens the selected icon's menu below its cell (56, 272), its first row selected with the ring (the screen pixel for pixel); Esc closes it"
else
    fail "[1.5] Desktop: the Menu key: $(grep -E '^desktop: menu Desktop item ' "$D15_J3" | head -n 2 | tr '\n' ' ') $(grep -E '^(WSCREEN 4 |qmp_desktop)' <<< "$D15_O3" | tr '\n' ' ')"
fi
if f14_order "$D15_J3" "Files: desktop: 1 items cut from $D15_D" "Files: pasted 1 items into $D15_DOC (move)" \
       "Files: read $D15_DOC: 1 entries in 1 holds of at most 16, 1 shown" "$(d15_read 3 empty)" &&
   grep -qE '^files: item 0 F 5 [0-9]+ b\.txt$' "$D15_J3"; then
    pass "[1.5] Desktop (one clipboard): Ctrl+X on a desktop icon cuts it; Files' Ctrl+V moves it into Documents (b.txt, 5 bytes) and the desktop shows one item less"
else
    fail "[1.5] Desktop: Ctrl+X and Files' Paste: $(grep -E '^(Files: desktop: .* cut|Files: pasted .*move)' "$D15_J3" | head -n 2 | tr '\n' ' ')"
fi
if f14_order "$D15_J3" "Files: Refresh: $D15_DOC read again" "Files: read $D15_DOC: 1 entries in 1 holds of at most 16, 1 shown" &&
   [ "$(grep -cxF "Files: desktop: Refresh: $D15_D read again" "$D15_J3")" -eq 2 ] &&
   f14_order "$D15_J3" "Files: desktop: Refresh: $D15_D read again" "desktop: menu desktop: Refresh chosen" \
       "Files: desktop: Refresh: $D15_D read again"; then
    pass "[1.5] Desktop (Refresh): F5 in Files reads its folder again; F5 on the desktop and the desktop menu's Refresh read the Desktop folder again (nothing written)"
else
    fail "[1.5] Desktop: Refresh and F5: $(grep -E '^(Files: (desktop: )?Refresh|desktop: menu desktop: Refresh)' "$D15_J3" | tr '\n' ' ')"
fi
if f14_order "$D15_J3" "Files: desktop: Properties of 'a.txt'" "Files: read $D15_D: 3 entries in 1 holds of at most 16, 3 shown" &&
   grep -qE '^files: panel F 6 [0-9]+ a\.txt$' "$D15_J3" && f14_ws 5 "$D15_O3"; then
    pass "[1.5] Desktop (D4): Alt+Enter on an icon opens Files at the Desktop folder with that item's info panel (a.txt, 6 bytes: the screen pixel for pixel)"
else
    fail "[1.5] Desktop: Properties: $(grep -E "^(Files: desktop: Properties|files: panel )" "$D15_J3" | head -n 2 | tr '\n' ' ') $(grep -E '^(WSCREEN 5 |qmp_desktop)' <<< "$D15_O3" | tr '\n' ' ')"
fi
if f14_order "$D15_J3" "Files: 1 items copied from $D15_DOC" "Files: pasted 1 items into $D15_D (copy)" "$(d15_read 4 empty)" &&
   f14_rorder "$D15_J3" "^Files: 1 items copied from $D15_DOC\$" \
       '^Files: closed: its memory stays mapped for the desktop and the clipboard \([0-9]+ pages at 0xfffffd00c0000000\)$' \
       "^Files: pasted 1 items into $D15_D \\(copy\\)\$"; then
    pass "[1.5] Desktop (one clipboard, D1): an item copied in Files is pasted on the desktop by Ctrl+V after Files was closed (the clipboard kept with Files' memory)"
else
    fail "[1.5] Desktop: Paste with Files closed: $(grep -E '^(Files: 1 items copied|Files: closed|Files: pasted .*Desktop)' "$D15_J3" | tr '\n' ' ')"
fi
if grep -qE '^desktop: menu desktop opened by the keyboard at \(8, 8\) 264x242, greyed 000000 ticked 000000, ' "$D15_J3" &&
   grep -qxF "desktop: menu desktop: Refresh chosen" "$D15_J3" && f14_ws 6 "$D15_O3"; then
    pass "[1.5] Desktop (D6): Shift+F10 with no icon selected opens the desktop menu at the area's top left (8, 8), Paste live with an item copied (the screen pixel for pixel); its Refresh row reads the folder again"
else
    fail "[1.5] Desktop: Shift+F10: $(grep -E '^desktop: menu desktop ' "$D15_J3" | head -n 3 | tr '\n' ' ') $(grep -E '^(WSCREEN 6 |qmp_desktop)' <<< "$D15_O3" | tr '\n' ' ')"
fi
if f14_health "$D15_J3" "$D15_O3"; then
    pass "[1.5] Desktop: boot J3's window and menu lines equal the model's (EVENTS, MENUS), every packet exact, no panic"
else
    fail "[1.5] Desktop: boot J3's lines: $(grep -E '^(EVENTS|MENUS|PACKETS|qmp_desktop)' <<< "$D15_O3" | tr '\n' ' ')"
fi
# K: no memory for Files when the desktop starts (filesnomem, D1).
desktop_iso "desk15nomem" "test=desktop livehome filesnomem desktoplog mouselog" ""
DT_OUT=""
if [ -n "$DT_ISO" ]; then
    DT_UNTIL="" desktop_boot "$D15_K" "$DT_ISO" 1024x768 ready rel:-1000,-1000 fsync to:dspace fsync wshot \
        rpress rrelease fsync wshot "kseq:esc" fsync to:dicon@0 rpress rrelease fmenu:mouse "kseq:esc" fsync \
        "kseq:meta_l:down,e,meta_l:up" fsync to:dspace fsync wshot --filesnomem
else : > "$D15_K"; fi
D15_OK=$DT_OUT
grep -E "^(Files: |files: desk )" "$D15_K" | head -n 20 | sed 's/^/      /'
grep -E "^(WSCREEN|EVENTS|MENUS|PACKETS|qmp_desktop)" <<< "$D15_OK" | sed 's/^/      K: /'
if grep -qxF "Files: not enough memory for Files and the desktop's icons (test option filesnomem): only the Trash icon on the desktop, the Files window shows only its message" "$D15_K" &&
   ! grep -qE '^files: desk items ' "$D15_K" && f14_ws 1 "$D15_OK"; then
    pass "[1.5] Desktop (D1): with no memory for Files when the desktop starts (filesnomem), the desktop shows only the Trash icon (no Desktop folder read; the screen pixel for pixel)"
else
    fail "[1.5] Desktop: no memory: $(grep -E '^(Files: not enough|files: desk )' "$D15_K" | head -n 3 | tr '
' ' ') $(grep -E '^(WSCREEN 1 |qmp_desktop)' <<< "$D15_OK" | tr '
' ' ')"
fi
if grep -qE "^desktop: menu desktop opened by the mouse at $D15_XY 264x242, greyed 111100 ticked 000000$" "$D15_K" &&
   grep -qE "^desktop: menu Trash icon opened by the mouse at $D15_XY 264x80, greyed 01 ticked 00$" "$D15_K" && f14_ws 2 "$D15_OK"; then
    pass "[1.5] Desktop (D1): with no memory the desktop menu's New Folder, New File, Paste and Refresh are greyed (Open Console and About Madire OS live: the screen pixel for pixel); the Trash icon's Empty Trash greyed"
else
    fail "[1.5] Desktop: the menus with no memory: $(grep -E '^desktop: menu (desktop|Trash icon) opened' "$D15_K" | tr '\n' ' ') $(grep -E '^(WSCREEN 2 |qmp_desktop)' <<< "$D15_OK" | tr '\n' ' ')"
fi
if grep -qxF "Files: not enough memory (test option filesnomem): only the message shown" "$D15_K" && f14_ws 3 "$D15_OK" &&
   f14_health "$D15_K" "$D15_OK"; then
    pass "[1.5] Desktop (D1): with no memory Super+E opens Files' message window beside the Trash icon (the screen pixel for pixel); boot K's lines equal the model's, every packet exact, no panic"
else
    fail "[1.5] Desktop: Files with no memory: $(grep -E '^Files: not enough memory \(' "$D15_K" | head -n 1) $(grep -E '^(WSCREEN 3 |EVENTS|MENUS|PACKETS|qmp_desktop)' <<< "$D15_OK" | tr '\n' ' ')"
fi
# L: Disk mode (a marked read-write disk): the desktop's New Folder renamed
# Kept, New File renamed plan.txt, F2 renames note.txt to memo.txt,
# memo.txt dragged into Files'
# Documents, Delete moves old.txt to the Trash; Shut down from the power
# dialog (the save before power-off); then the disk image read with debugfs
# and checked with e2fsck -fn.
D15_L=$OUT/serial-desk15-l.log
D15_W=$OUT/desk15
rm -rf "${D15_W:?}" && mkdir -p "$D15_W/tree/user/Desktop"
for d in Documents Downloads Pictures Music Videos; do mkdir -p "$D15_W/tree/user/$d"; done
printf 'alpha\n' > "$D15_W/tree/user/Desktop/note.txt"
printf 'beta\n' > "$D15_W/tree/user/Desktop/old.txt"
D15_LOK=1
disk_mkfs "$D15_W/fs.img" 24576 1024 256 256 "$D15_W/tree" > "$D15_W/mkfs.txt" 2>&1 &&
    disk_image mbr "$D15_W/fs.img" "$D15_W/disk.img" > /dev/null 2>&1 || D15_LOK=0
D15_TFP=/home/user/.local/share/Trash/files
DT_OUT=""; DT_EXITED=no
if [ -n "${F14_DISO:-}" ] && [ "$D15_LOK" -eq 1 ]; then
    DT_DISK="$D15_W/disk.img" desktop_boot_end "$D15_L" "$F14_DISO" 1024x768 ready rel:-1000,-1000 \
        "wait:$(d15_read 2 empty)" fsync to:dspace fsync wshot \
        to:dspace rpress rrelease "to:row@New Folder" click "wait:Files: desktop: folder 'New Folder' made in $D15_D" \
        "wait:files: desk field 10 2 1 New Folder" "type:Kept{ret}" "wait:Files: desktop: 'New Folder' renamed to 'Kept'" \
        "wait:$(d15_read 3 empty)" fsync \
        to:dspace rpress rrelease "to:row@New File" click "wait:Files: desktop: file 'New File.txt' made in $D15_D" \
        "wait:files: desk field 12 4 1 New File.txt" "type:plan.txt{ret}" "wait:Files: desktop: 'New File.txt' renamed to 'plan.txt'" \
        "wait:$(d15_read 4 empty)" fsync \
        to:dicon@2 click "kseq:f2" fsync "type:memo.txt{ret}" "wait:Files: desktop: 'note.txt' renamed to 'memo.txt'" \
        "wait:$(d15_read 4 empty)" fsync \
        "kseq:meta_l:down,e,meta_l:up" "wait:Files: read /home/user: 6 entries in 1 holds of at most 16, 6 shown" \
        to:fplace@2 click "wait:Files: read $D15_DOC: 0 entries in 1 holds of at most 16, 0 shown" fsync \
        to:dspace click to:dicon@2 press to:fplace@2 fsync release "wait:Files: 1 item dropped into $D15_DOC (move)" \
        "wait:Files: dropped 1 items into $D15_DOC (move)" "wait:Files: read $D15_DOC: 1 entries in 1 holds of at most 16, 1 shown" \
        "wait:$(d15_read 3 empty)" fsync \
        to:dspace click to:dicon@2 click "kseq:delete" "wait:Files: 'old.txt' moved to the Trash as 'old.txt' (info file first)" \
        "wait:$(d15_read 2 full)" fsync to:dspace fsync wshot \
        to:fplace@8 click "wait:Files: This PC: 2 storage areas" fsync \
        to:fcard@0 dclick "wait:Files: This PC: 'Memory: /, /tmp' opened at /" \
        "wait:Files: read /: 2 entries in 1 holds of at most 16, 2 shown" fsync \
        to:fitem@1 dclick "wait:Files: read /tmp: 0 entries in 1 holds of at most 16, 0 shown" fsync \
        to:dicon@2 press to:fempty fsync release "wait:Files: 1 item dropped into /tmp (copy)" \
        "wait:Files: dropped 1 items into /tmp (copy)" "wait:Files: read /tmp: 1 entries in 1 holds of at most 16, 1 shown" fsync \
        to:m click "to:row@Power..." click "to:btn@Shut down" click "wait:Power: shutting down (Disk mode)"
else : > "$D15_L"; fi
D15_OL=$DT_OUT
grep -E "^(Files: |Desktop: |Power: |ext2: save before power-off|ACPI: )" "$D15_L" | grep -vE '^Files: read /home/user: ' |
    head -n 40 | sed 's/^/      /'
grep -E "^(WSCREEN|EVENTS|MENUS|PACKETS|qmp_desktop)" <<< "$D15_OL" | sed 's/^/      L: /'
D15_P=$D15_W/part.img
disk_image extract "$D15_W/disk.img" "$D15_P" > /dev/null 2>&1 || D15_LOK=0
# d15_ls <folder>: its names in the partition (debugfs ls -p), a file's with its size.
d15_ls() {
    disk_debugfs "$D15_P" "ls -p $1" |
        awk -F/ 'NF >= 7 && $6 != "." && $6 != ".." { print $6 ($3 ~ /^10/ ? " " $7 : "") }' | LC_ALL=C sort | tr '\n' ' '
}
D15_LDESK=$(d15_ls /user/Desktop)
D15_LKEPT=$(d15_ls /user/Desktop/Kept)
D15_LDOCS=$(d15_ls /user/Documents)
D15_LTF=$(d15_ls /user/.local/share/Trash/files)
D15_LTI=$(d15_ls /user/.local/share/Trash/info)
D15_LSTATE=$(disk_debugfs "$D15_P" stats | sed -nE 's/^Filesystem state:[[:space:]]*(.*)$/\1/p')
D15_LFSCK=$(disk_fsck "$D15_P"); D15_LFRC=$?
D15_LFX=$(grep -vE '^(e2fsck [0-9]+\.[0-9]+.*|Pass [1-5]: .*|madire-test: [0-9]+/[0-9]+ files \(.*\), [0-9]+/[0-9]+ blocks|)$' <<< "$D15_LFSCK")
echo "      L on disk: Desktop [$D15_LDESK] Kept [$D15_LKEPT] Documents [$D15_LDOCS] Trash files [$D15_LTF] info [$D15_LTI]; state ${D15_LSTATE:-?}; e2fsck -fn exit $D15_LFRC${D15_LFX:+: $D15_LFX}"
if [ "$D15_LOK" -eq 1 ] && f14_order "$D15_L" "$(d15_read 2 empty)" "files: desk items 2 2 exists=1 writable=1 trash=0" \
       "files: desk item 1 F note.txt" "files: desk item 2 F old.txt" \
       "Files: desktop: folder 'New Folder' made in $D15_D" "Files: desktop: 'New Folder' renamed to 'Kept'" \
       "Files: desktop: file 'New File.txt' made in $D15_D" "files: desk field 12 4 1 New File.txt" \
       "Files: desktop: 'New File.txt' renamed to 'plan.txt'" \
       "Files: desktop: 'note.txt' renamed to 'memo.txt'" "Files: 1 item dropped into $D15_DOC (move)" \
       "Files: dropped 1 items into $D15_DOC (move)" "Files: 'old.txt' moved to the Trash as 'old.txt' (info file first)" \
       "$(d15_read 2 full)" && f14_ws 1 "$D15_OL" && f14_ws 2 "$D15_OL"; then
    pass "[1.5] Desktop (Disk mode): the Desktop folder on the disk shown as icons (note.txt, old.txt: the screen pixel for pixel); New Folder renamed Kept, New File renamed plan.txt, F2 renames note.txt to memo.txt, memo.txt dragged into Documents, Delete moves old.txt to the Trash (the full Trash icon: the screen pixel for pixel)"
else
    fail "[1.5] Desktop: the Disk-mode actions: $(grep -E "^(Files: desktop: |Files: (1 item|dropped) |Files: 'old\.txt')" "$D15_L" | head -n 8 | tr '\n' ' ') $(grep -E '^(WSCREEN [12] |qmp_desktop)' <<< "$D15_OL" | tr '\n' ' ')"
fi
# The power dialog's path (desktop.c, power.h): no console line ("Saving
# files..." is the Console's poweroff -y only); the ACPI: line as part
# static's power-off checks match it (PW_ACPI).
D15_ACPI='^ACPI: RSDP at 0x[0-9a-f]+ \(revision [0-9]+\), (RSDT|XSDT) at 0x[0-9a-f]+ \([0-9]+ entries\), FADT at 0x[0-9a-f]+ \([0-9]+ bytes\), DSDT at 0x[0-9a-f]+ \([0-9]+ bytes\); _S5 SLP_TYPa [0-7], SLP_TYPb [0-7]; PM1a_CNT 0x[0-9a-f]+, PM1b_CNT (0x[0-9a-f]+|none); SCI_EN (set|set after ACPI_ENABLE 0x[0-9a-f]+ to SMI_CMD 0x[0-9a-f]+)$'
if [ "$D15_LOK" -eq 1 ] && RE="$D15_ACPI" awk '
        $0 == "desktop: dialog Power: Shut down chosen" && !c { c = NR }
        $0 == "Desktop: Shut down chosen in the power dialog: shutting down" && c && !k { k = NR }
        $0 == "Power: shutting down (Disk mode)" && k && !p { p = NR }
        /^ext2: save before power-off: done in [0-9]+ ms \([0-9]+ saves, [0-9]+ writes; 0 open files with no name left forgotten first\); the volume marked clean$/ { s++; if (p && !sn) sn = NR }
        $0 ~ ENVIRON["RE"] { a++; if (sn && !an) an = NR }
        END { exit !(c && k && p && sn && an && s == 1 && a == 1) }' "$D15_L" && [ "$DT_EXITED" = yes ] &&
   [ "$(grep -c '^boot32: start$' "$D15_L")" -eq 1 ]; then
    pass "[1.5] Desktop (Disk mode): Shut down in the power dialog: 'Shut down chosen', the desktop's line, 'Power: shutting down (Disk mode)', the save before power-off once ('the volume marked clean'), then one ACPI: line; QEMU exits by itself; booted once"
else
    fail "[1.5] Desktop: the Disk-mode shutdown: QEMU exited by itself: $DT_EXITED; $(grep -E '^(desktop: dialog Power: Shut down chosen|Desktop: Shut down chosen|Power: |ext2: save before power-off|ACPI: )' "$D15_L" | tr '\n' ' ')"
fi
if [ "$D15_LOK" -eq 1 ] && [ "$D15_LDESK" = "Kept plan.txt 0 " ] && [ -z "$D15_LKEPT" ] && [ "$D15_LDOCS" = "memo.txt 6 " ]; then
    pass "[1.5] Desktop (Disk mode): after the power-off the disk holds the desktop's changes (debugfs: Desktop holds the empty folder Kept and the empty file plan.txt; Documents holds memo.txt, 6 bytes)"
else
    fail "[1.5] Desktop: the disk after the power-off: Desktop [$D15_LDESK] Kept [$D15_LKEPT] Documents [$D15_LDOCS]"
fi
# 1.5 stage 17 (note (19)(c); note (14): another filesystem copies): plan.txt
# (the disk's Desktop) dropped on the empty space of Files showing /tmp (memory).
if [ "$D15_LOK" -eq 1 ] && f14_order "$D15_L" "Files: This PC: 'Memory: /, /tmp' opened at /" \
       "Files: read /tmp: 0 entries in 1 holds of at most 16, 0 shown" "files: drag start 1 plan.txt" "files: drag over /tmp copy" \
       "Files: 1 item dropped into /tmp (copy)" "files: drop copy 1 /tmp" "Files: dropped 1 items into /tmp (copy)" \
       "Files: read /tmp: 1 entries in 1 holds of at most 16, 1 shown" &&
   [ "$D15_LDESK" = "Kept plan.txt 0 " ] && ! grep -qE "^files: drop move 1 /tmp$" "$D15_L"; then
    pass "[1.5] Desktop (Disk mode, notes (14) and (19)): a desktop icon on the disk (plan.txt) dropped on the empty space of Files showing /tmp (in memory) is copied, not moved: /tmp holds it and the disk's Desktop still holds plan.txt (debugfs)"
else
    fail "[1.5] Desktop: the copy onto /tmp: $(grep -E '^(files: (drag start 1 plan|drag over /tmp|drop [a-z]+ 1 /tmp)|Files: (1 item dropped into|dropped 1 items into|read) /tmp)' "$D15_L" | tr '\n' ' ') Desktop [$D15_LDESK]"
fi
if [ "$D15_LOK" -eq 1 ] && [ "$D15_LTF" = "old.txt 5 " ] && [[ "$D15_LTI" =~ ^old\.txt\.trashinfo\ [1-9][0-9]*\ $ ]] &&
   disk_debugfs "$D15_P" "cat /user/.local/share/Trash/info/old.txt.trashinfo" |
       grep -qxE "Path=$D15_D/old\.txt"; then
    pass "[1.5] Desktop (Disk mode): old.txt is in the disk's Trash (files/old.txt, 5 bytes) with its info file (Path=$D15_D/old.txt)"
else
    fail "[1.5] Desktop: the Trash on the disk: files [$D15_LTF] info [$D15_LTI]"
fi
if [ "$D15_LOK" -eq 1 ] && [ "$D15_LSTATE" = clean ] && [ "$D15_LFRC" -eq 0 ] && [ -z "$D15_LFX" ] && f14_health "$D15_L" "$D15_OL"; then
    pass "[1.5] Desktop (Disk mode): the volume is marked clean and e2fsck -fn reports nothing; boot L's window and menu lines equal the model's, every packet exact, no panic"
else
    fail "[1.5] Desktop: the disk's check or boot L's lines: state ${D15_LSTATE:-?}, e2fsck -fn exit $D15_LFRC${D15_LFX:+ ($D15_LFX)} $(grep -E '^(EVENTS|MENUS|PACKETS|qmp_desktop)' <<< "$D15_OL" | tr '\n' ' ')"
fi
echo "      [1.5] the desktop's icons, menus and dialog (part 6): $(( $(date +%s) - D15_T0 )) s (report only)"

section "[1.5] The desktop's focus and drops into the folder Files shows: Live boot N (test=desktop livehome, 1024x768x32; stage 17)"
# docs/plans/1.5.md, note (19). One Live boot (livehome, desktoplog,
# mouselog): a.txt to e.txt on the desktop and f.txt in Documents made in
# the Console, and the Trash's folders (so its view reads them); with the
# Console focused (its taskbar button), the desktop menu's New File named
# plan.txt and an icon's Rename (c.txt to memo.txt); the Console minimised
# (no Console window on the screen shot below); with Files focused at
# Documents and f.txt selected, an icon's Rename (d.txt to dd.txt; the
# screen pixel for pixel); then drops: a.txt onto the empty space of Files
# showing Documents (move), b.txt onto Documents' a.txt row (move, into
# Documents; the row not marked), Files' a.txt onto its own empty space
# (here), dd.txt onto the empty space of Files showing Pictures (move),
# e.txt onto the Trash view's empty space (the Trash), memo.txt onto This
# PC's empty space (nowhere). No second filesystem in a Live boot (one RAM
# filesystem for / and /tmp), so no cross-filesystem copy here. Every
# value below was worked out from the rules.
D17_T0=$(date +%s)
D17_N=$OUT/serial-desk17-n.log
D17_PIC=/home/user/Pictures
D17_SET="type:echo a > $D15_D/a.txt{ret}{wait:1}echo b > $D15_D/b.txt{ret}{wait:1}echo c > $D15_D/c.txt{ret}{wait:1}"
D17_SET="${D17_SET}echo d > $D15_D/d.txt{ret}{wait:1}echo e > $D15_D/e.txt{ret}{wait:1}echo f > $D15_DOC/f.txt{ret}{wait:1}"
D17_SET="${D17_SET}mkdir /home/user/.local{ret}{wait:1}mkdir /home/user/.local/share{ret}{wait:1}"
D17_SET="${D17_SET}mkdir /home/user/.local/share/Trash{ret}{wait:1}mkdir $D15_TF{ret}{wait:1}"
D17_SET="${D17_SET}mkdir /home/user/.local/share/Trash/info{ret}{wait:1}"
# d17_last <log> <ERE> <line>: the last line matching ERE before the first line equal to <line>.
d17_last() { RE="$2" AT="$3" awk '$0 == ENVIRON["AT"] { exit } $0 ~ ENVIRON["RE"] { l = $0 } END { print l }' "$1"; }
desktop_iso "desk17" "test=desktop livehome desktoplog mouselog" ""
DT_OUT=""
if [ -n "$DT_ISO" ]; then
    DT_UNTIL="" desktop_boot "$D17_N" "$DT_ISO" 1024x768 ready rel:-1000,-1000 "type:x" "$D17_SET" \
        to:min@Console click "wait:$(d15_read 5 empty)" fsync to:task@Console click fsync \
        to:dspace rpress rrelease "to:row@New File" click "wait:Files: desktop: file 'New File.txt' made in $D15_D" \
        "wait:files: desk field 12 4 1 New File.txt" "type:plan.txt{ret}" "wait:Files: desktop: 'New File.txt' renamed to 'plan.txt'" \
        "wait:$(d15_read 6 empty)" fsync \
        to:task@Console click fsync \
        to:dicon@3 rpress rrelease fmenu:mouse "to:row@Rename" click fsync "type:memo.txt{ret}" \
        "wait:Files: desktop: 'c.txt' renamed to 'memo.txt'" fsync to:min@Console click fsync \
        "kseq:meta_l:down,e,meta_l:up" "wait:Files: read /home/user: 7 entries in 1 holds of at most 16, 6 shown" \
        to:fplace@2 click "wait:Files: read $D15_DOC: 1 entries in 1 holds of at most 16, 1 shown" fsync to:fitem@0 click fsync \
        to:dicon@3 rpress rrelease fmenu:mouse "to:row@Rename" click fsync "type:dd.txt{ret}" \
        "wait:Files: desktop: 'd.txt' renamed to 'dd.txt'" fsync wshot \
        to:dicon@1 press to:fempty fsync release "wait:Files: 1 item dropped into $D15_DOC (move)" \
        "wait:Files: read $D15_DOC: 2 entries in 1 holds of at most 16, 2 shown" "wait:$(d15_read 5 empty)" fsync \
        to:dicon@1 press to:fitem@0 fsync release \
        "wait:Files: read $D15_DOC: 3 entries in 1 holds of at most 16, 3 shown" "wait:$(d15_read 4 empty)" fsync \
        to:fitem@0 press to:fempty fsync release "wait:Files: drop refused (here): nothing changed" fsync \
        to:fplace@4 click "wait:Files: read $D17_PIC: 0 entries in 1 holds of at most 16, 0 shown" fsync \
        to:dicon@1 press to:fempty fsync release "wait:Files: 1 item dropped into $D17_PIC (move)" \
        "wait:Files: read $D17_PIC: 1 entries in 1 holds of at most 16, 1 shown" "wait:$(d15_read 3 empty)" fsync \
        to:fplace@7 click "wait:Files: the Trash's info files read: 0 items, 0 without a known original location" fsync \
        to:dicon@1 press to:fempty fsync release "wait:Files: 1 item dropped on the Trash" \
        "wait:Files: 'e.txt' moved to the Trash as 'e.txt' (info file first)" "wait:$(d15_read 2 full)" fsync \
        to:fplace@8 click "wait:Files: This PC: 2 storage areas" fsync \
        to:dicon@1 press to:fempty fsync release "wait:Files: drop refused (nowhere): nothing changed" fsync
else : > "$D17_N"; fi
D17_ON=$DT_OUT
grep -E "^(Files: desktop: |Files: (1 item|dropped|drop refused)|files: (drag start|drop [a-z])|desktop: focus |madire> [a-z]+\.txt)" "$D17_N" |
    head -n 50 | sed 's/^/      /'
grep -E "^(WSCREEN|EVENTS|MENUS|PACKETS|qmp_desktop)" <<< "$D17_ON" | sed 's/^/      N: /'
D17_NF="Files: desktop: file 'New File.txt' made in $D15_D"
if [ "$(d17_last "$D17_N" '^desktop: focus ' "$D17_NF")" = "desktop: focus none" ] &&
   f14_rorder "$D17_N" "^desktop: focus Console$" "^desktop: focus none$" "^desktop: menu desktop opened by the mouse at $D15_XY " "^$D17_NF\$"; then
    pass "[1.5] Desktop (note (19)(a)): with the Console focused, a right press on the desktop takes the focus from it (desktop: focus none, as a left press does) and opens the desktop menu"
else
    fail "[1.5] Desktop: the right press's focus: $(grep -E '^(desktop: focus |desktop: menu desktop opened )' "$D17_N" | tail -n 6 | tr '\n' ' ')"
fi
if f14_order "$D17_N" "$D17_NF" "files: desk field 12 4 1 New File.txt" "Files: desktop: 'New File.txt' renamed to 'plan.txt'" &&
   ! grep -qxF "madire> plan.txt" "$D17_N" && ! grep -qE "^plan\.txt: (Unknown|unknown) command" "$D17_N"; then
    pass "[1.5] Desktop (note (19)(a)): with the Console focused, the desktop menu's New File, plan.txt and Enter rename the new file; nothing typed into the Console (no \"madire> plan.txt\")"
else
    fail "[1.5] Desktop: New File with the Console focused: $(grep -E "^(Files: desktop: |madire> plan)" "$D17_N" | head -n 6 | tr '\n' ' ')"
fi
D17_RM="Files: desktop: 'c.txt' renamed to 'memo.txt'"
if grep -qxF "$D17_RM" "$D17_N" && [ "$(d17_last "$D17_N" '^desktop: focus ' "$D17_RM")" = "desktop: focus none" ] &&
   [ "$(grep -c '^desktop: focus Console$' "$D17_N")" -ge 3 ] && ! grep -qxF "madire> memo.txt" "$D17_N"; then
    pass "[1.5] Desktop (note (19)(a)): with the Console focused, an icon's Rename, memo.txt and Enter rename c.txt to memo.txt; nothing typed into the Console"
else
    fail "[1.5] Desktop: an icon's Rename with the Console focused: $(grep -E "^(Files: desktop: 'c\.txt'|madire> memo|desktop: focus )" "$D17_N" | tail -n 6 | tr '\n' ' ')"
fi
D17_RD="Files: desktop: 'd.txt' renamed to 'dd.txt'"
D17_ST=$(d17_last "$D17_N" '^files: state ' "files: drag start 1 a.txt")
if grep -qxF "$D17_RD" "$D17_N" && [ "$(d17_last "$D17_N" '^desktop: focus ' "$D17_RD")" = "desktop: focus none" ] &&
   [[ "$D17_ST" == *" rename=0 "* ]] && [[ "$D17_ST" == *" sel=0 "* ]] && ! grep -qF "moved to the Trash as 'f.txt'" "$D17_N" &&
   ! grep -qE "^Text Viewer: opened at " "$D17_N" && f14_ws 1 "$D17_ON"; then
    pass "[1.5] Desktop (note (19)(a)): with Files focused and f.txt selected, an icon's Rename, dd.txt and Enter rename d.txt; Files' selection untouched (sel=0, nothing moved to the Trash, nothing opened); the screen pixel for pixel"
else
    fail "[1.5] Desktop: an icon's Rename with Files focused: [${D17_ST:0:160}] $(grep -E "^(Files: desktop: 'd\.txt'|Text Viewer: opened)" "$D17_N" | tr '\n' ' ') $(grep -E '^(WSCREEN 1 |qmp_desktop)' <<< "$D17_ON" | tr '\n' ' ')"
fi
if f14_order "$D17_N" "files: drag start 1 a.txt" "files: drag over $D15_DOC move" "Files: 1 item dropped into $D15_DOC (move)" \
       "files: drop move 1 $D15_DOC" "Files: dropped 1 items into $D15_DOC (move)" \
       "Files: read $D15_DOC: 2 entries in 1 holds of at most 16, 2 shown"; then
    pass "[1.5] Desktop (note (19)(b)): a desktop icon dropped on the empty space of Files showing Documents moves there (a.txt)"
else
    fail "[1.5] Desktop: a drop on Files' empty space: $(grep -E '^(files: (drag start|drag over|drop [a-z])|Files: (1 item|dropped))' "$D17_N" | head -n 6 | tr '\n' ' ')"
fi
if f14_order "$D17_N" "files: drag start 1 b.txt" "files: drop move 1 $D15_DOC" "Files: dropped 1 items into $D15_DOC (move)" \
       "Files: read $D15_DOC: 3 entries in 1 holds of at most 16, 3 shown" && ! grep -qE "^files: drop [0-9]+ -1$" "$D17_N"; then
    pass "[1.5] Desktop (note (19)(b)): a desktop icon dropped on a file's row in Files (Documents' a.txt) moves into the folder shown (b.txt); the file's row is never marked as the target"
else
    fail "[1.5] Desktop: a drop on a file's row: $(grep -E '^(files: (drag start 1 b|drop )|Files: dropped)' "$D17_N" | head -n 6 | tr '\n' ' ')"
fi
if f14_order "$D17_N" "Files: read $D15_DOC: 3 entries in 1 holds of at most 16, 3 shown" "files: drag over $D15_DOC no (here)" \
       "Files: drop refused (here): nothing changed" "files: drop no (here)"; then
    pass "[1.5] Files (note (19)(b)): an item dropped on the empty space of its own folder is refused (\"here\"), nothing changed"
else
    fail "[1.5] Files: a drop on its own folder's space: $(grep -E '^(files: (drag over .* no|drop no)|Files: drop refused)' "$D17_N" | tr '\n' ' ')"
fi
if f14_order "$D17_N" "Files: read $D17_PIC: 0 entries in 1 holds of at most 16, 0 shown" "files: drag start 1 dd.txt" \
       "Files: 1 item dropped into $D17_PIC (move)" "files: drop move 1 $D17_PIC" \
       "Files: read $D17_PIC: 1 entries in 1 holds of at most 16, 1 shown" "$(d15_read 3 empty)"; then
    pass "[1.5] Desktop (note (19)(b)): a desktop icon dropped on the empty space of Files showing Pictures moves there (dd.txt)"
else
    fail "[1.5] Desktop: a drop into Pictures: $(grep -E "^(files: (drag start 1 dd|drop [a-z]+ 1 $D17_PIC)|Files: (1 item dropped into|read) $D17_PIC)" "$D17_N" | tr '\n' ' ')"
fi
if f14_order "$D17_N" "Files: the Trash's info files read: 0 items, 0 without a known original location" "files: drag start 1 e.txt" \
       "files: drag over Trash trash" "Files: 1 item dropped on the Trash" "files: drop trash 1" \
       "Files: 'e.txt' moved to the Trash as 'e.txt' (info file first)" "$(d15_read 2 full)"; then
    pass "[1.5] Desktop (note (19)(b)): a desktop icon dropped on the empty space of Files' Trash view moves to the Trash (e.txt; the Trash icon full)"
else
    fail "[1.5] Desktop: a drop on the Trash view: $(grep -E "^(files: (drag start 1 e|drag over Trash|drop trash)|Files: (1 item dropped on|'e\.txt'))" "$D17_N" | tr '\n' ' ')"
fi
if f14_order "$D17_N" "Files: This PC: 2 storage areas" "files: drag start 1 memo.txt" "Files: drop refused (nowhere): nothing changed" \
       "files: drop no (nowhere)" && ! grep -qE "^Files: .*'memo\.txt' (moved|copied)" "$D17_N"; then
    pass "[1.5] Desktop (note (19)(b)): a desktop icon dropped on This PC's empty space is refused (\"nowhere\"), nothing changed"
else
    fail "[1.5] Desktop: a drop on This PC: $(grep -E '^(files: (drag start 1 memo|drop no)|Files: drop refused)' "$D17_N" | tr '\n' ' ')"
fi
if f14_health "$D17_N" "$D17_ON"; then
    pass "[1.5] Desktop: boot N's window and menu lines equal the model's (EVENTS, MENUS), every packet exact, no panic"
else
    fail "[1.5] Desktop: boot N's lines: $(grep -E '^(EVENTS|MENUS|PACKETS|qmp_desktop)' <<< "$D17_ON" | tr '\n' ' ')"
fi
echo "      [1.5] the desktop's focus and drops (part 6, stage 17): $(( $(date +%s) - D17_T0 )) s (report only)"

section "[1.5] One action at a time: Disk boot O (test=desktop, 1024x768x32; stage 17, note (20))"
# docs/plans/1.5.md, note (20) (D1, D2 of the S17 audit). One Disk boot
# (F14_DISO: desktoplog, mouselog): the Desktop folder holds Box, a.txt
# and big.bin (4,000,000 bytes, about ten seconds of copying, one 4 KiB
# chunk a timer tick whatever the runner's speed), the home folder q.txt.
# D1: big.bin copied and pasted on the desktop; once the copy's first
# chunk is written (the line "files: copy started <path>", so the copy
# is proven running, about 9.8 s still to go) a.txt dragged onto Box:
# the drag is refused at its start with the desktop's message (an action
# is running), the copy finishes
# ("big 2.bin" whole), a.txt stays. D2: Files (Super+E) asks to delete
# q.txt permanently (Shift+Delete), and while it waits a.txt dragged onto
# Box: refused at its start with the message (a question waits); Esc
# closes the message, the question's Delete deletes q.txt only. Shut down
# (the save before power-off); the disk image read with debugfs and
# checked with e2fsck -fn. The third rule (Yes refused while an action
# runs) can't be reached from the screen once the first two hold (no
# question can start while an action runs, no action while a question
# waits): it is checked by the unit suite only (test_ui_fileswire's
# test_one_action). The refusal is logged at the drag's move (its start),
# so each refusal is waited for before the fsync and the release (a wait
# in window mode reads only after the last fsync; run 48777069803).
# Every step's wait is a trywait (the owner, 2026-12-11): a line not seen
# in its time fails only its own check below, and the boot still runs
# D2 and the Shut down, so the disk is saved and checked.
# Note (20) (f) (the fresh-eyes review's finding): Files at Documents
# asks to delete r.txt permanently; Files closed by its close button with
# the question unanswered: the question is cancelled ("Files: question
# cancelled (the window was closed)"), r.txt kept. Files opened again
# (Super+E, focused); a right press on the desktop's space takes the
# focus from Files and opens the desktop menu; New Folder, plan17 and
# Enter rename it (the desktop works: nothing refused after the cancel,
# the name typed into the desktop's field, not Files); Shift+Delete and
# the dialog's Delete remove plan17 again, so the Desktop D1 and D2 read
# is as before.
# Every value below was worked out from the rules.
D18_T0=$(date +%s)
D18_O=$OUT/serial-desk17-o.log
D18_W=$OUT/desk17o
D18_BUSY="Another action is still running. Try again when it ends."
D18_ASKING="Files is waiting for an answer. Answer its question first."
D18_ASKQ="Files: asks 'Delete 'q.txt' permanently?' (Delete, Cancel)"
D18_ASKR="Files: asks 'Delete 'r.txt' permanently?' (Delete, Cancel)"
D18_CAN="Files: question cancelled (the window was closed)"
D18_NF="Files: desktop: folder 'New Folder' made in $D15_D"
D18_RN="Files: desktop: 'New Folder' renamed to 'plan17'"
rm -rf "${D18_W:?}" && mkdir -p "$D18_W/tree/user/Desktop/Box"
for d in Documents Downloads Pictures Music Videos; do mkdir -p "$D18_W/tree/user/$d"; done
printf 'a\n' > "$D18_W/tree/user/Desktop/a.txt"
head -c 4000000 /dev/zero | tr '\0' 'b' > "$D18_W/tree/user/Desktop/big.bin"
printf 'q\n' > "$D18_W/tree/user/q.txt"
printf 'r\n' > "$D18_W/tree/user/Documents/r.txt"
D18_OK=1
disk_mkfs "$D18_W/fs.img" 24576 1024 256 256 "$D18_W/tree" > "$D18_W/mkfs.txt" 2>&1 &&
    disk_image mbr "$D18_W/fs.img" "$D18_W/disk.img" > /dev/null 2>&1 || D18_OK=0
DT_OUT=""; DT_EXITED=no
if [ -n "${F14_DISO:-}" ] && [ "$D18_OK" -eq 1 ]; then
    DT_DISK="$D18_W/disk.img" desktop_boot_end "$D18_O" "$F14_DISO" 1024x768 ready rel:-1000,-1000 \
        "trywait:30:$(d15_read 3 empty)" fsync \
        to:dicon@3 click "kseq:ctrl:down,c,ctrl:up" "trywait:30:Files: desktop: 1 items copied from $D15_D" \
        "kseq:ctrl:down,v,ctrl:up" "trywait:30:files: copy started $D15_D/big 2.bin" to:dicon@2 press to:dicon@1 \
        "trywait:30:Files: refused: an action is running (one action at a time)" fsync release fsync "kseq:esc" \
        "trywait:60:Files: pasted 1 items into $D15_D (copy)" "trywait:60:$(d15_read 4 empty)" fsync \
        "kseq:meta_l:down,e,meta_l:up" "trywait:30:Files: read /home/user: 7 entries in 1 holds of at most 16, 7 shown" \
        to:fitem@6 click "kseq:shift:down,delete,shift:up" "trywait:30:$D18_ASKQ" fsync \
        to:dicon@2 press to:dicon@1 \
        "trywait:30:Files: refused: a question waits for its answer (one action at a time)" fsync release fsync "kseq:esc" fsync \
        "to:fbtn@Ask OK" click "trywait:30:Files: 'q.txt' deleted permanently" \
        "trywait:30:Files: read /home/user: 6 entries in 1 holds of at most 16, 6 shown" fsync \
        to:fplace@2 click "trywait:30:Files: read $D15_DOC: 1 entries in 1 holds of at most 16, 1 shown" fsync \
        to:fitem@0 click "kseq:shift:down,delete,shift:up" "trywait:30:$D18_ASKR" fsync \
        to:close@Files click "trywait:30:$D18_CAN" fsync \
        "kseq:meta_l:down,e,meta_l:up" "trywait:30:Files: read /home/user: 6 entries in 1 holds of at most 16, 6 shown" fsync \
        to:dspace rpress rrelease "to:row@New Folder" click "trywait:30:$D18_NF" "trywait:30:$(d15_read 5 empty)" fsync \
        "type:plan17{ret}" "trywait:30:$D18_RN" "trywait:30:$(d15_read 5 empty)" fsync \
        "kseq:shift:down,delete,shift:up" "trywait:30:Files: the desktop asks 'Delete 'plan17' permanently?' (Delete, Cancel)" fsync \
        "to:dbtn@Delete" click "trywait:30:$(d15_read 4 empty)" fsync \
        to:m click "to:row@Power..." click "to:btn@Shut down" click "trywait:30:Power: shutting down (Disk mode)"
else : > "$D18_O"; fi
D18_OO=$DT_OUT
grep -E "^(Files: (desktop: 1 items|refused|pasted|asks|the question|question|'q\.txt'|desktop: (folder|'New))|files: (refused|drag start|dialog text|question)|desktop: focus |Power: )" "$D18_O" |
    head -n 40 | sed 's/^/      /'
grep -E "^(WSCREEN|EVENTS|MENUS|PACKETS|TRYWAIT|qmp_desktop)" <<< "$D18_OO" | sed 's/^/      O: /'
# d18_says <log> <line>: the desktop message's text (its lines joined by a
# space) shown first after the line <line>.
d18_says() {
    AT="$2" awk '$0 == ENVIRON["AT"] { on = 1; next }
        on && /^files: dialog text / { t = substr($0, 20) }
        on && /^files: dialog text2 / { if (substr($0, 21) != "") t = t " " substr($0, 21) }
        on && /^files: dialog text3 / { t = t " " substr($0, 21) }
        on && /^files: dialog buttons / { print t; exit }' "$1"
}
D18_P=$D18_W/part.img
disk_image extract "$D18_W/disk.img" "$D18_P" > /dev/null 2>&1 || D18_OK=0
d18_ls() {
    disk_debugfs "$D18_P" "ls -p $1" |
        awk -F/ 'NF >= 7 && $6 != "." && $6 != ".." { print $6 ($3 ~ /^10/ ? " " $7 : "") }' | LC_ALL=C sort | tr '\n' ' '
}
D18_DESK=$(d18_ls /user/Desktop)
D18_BOX=$(d18_ls /user/Desktop/Box)
D18_HOME=$(d18_ls /user)
D18_DOCS=$(d18_ls /user/Documents)
D18_FSCK=$(disk_fsck "$D18_P"); D18_FRC=$?
D18_FX=$(grep -vE '^(e2fsck [0-9]+\.[0-9]+.*|Pass [1-5]: .*|madire-test: [0-9]+/[0-9]+ files \(.*\), [0-9]+/[0-9]+ blocks|)$' <<< "$D18_FSCK")
echo "      O on disk: Desktop [$D18_DESK] Box [$D18_BOX] home [$D18_HOME] Documents [$D18_DOCS]; e2fsck -fn exit $D18_FRC${D18_FX:+: $D18_FX}"
D18_R1="Files: refused: an action is running (one action at a time)"
D18_R2="Files: refused: a question waits for its answer (one action at a time)"
D18_S1=$(d18_says "$D18_O" "files: refused busy")
D18_S2=$(d18_says "$D18_O" "files: refused asking")
if [ "$D18_OK" -eq 1 ] && f14_order "$D18_O" "$(d15_read 3 empty)" "Files: desktop: 1 items copied from $D15_D" \
       "files: copy started $D15_D/big 2.bin" "$D18_R1" \
       "files: refused busy" "Files: pasted 1 items into $D15_D (copy)" "$(d15_read 4 empty)" &&
   [ "$D18_S1" = "$D18_BUSY" ] && ! grep -qE "^files: drag start " "$D18_O" &&
   [ "$D18_DESK" = "Box a.txt 2 big 2.bin 4000000 big.bin 4000000 " ] && [ -z "$D18_BOX" ]; then
    pass "[1.5] Desktop (note (20), D1): while a paste on the desktop copies big.bin, a drag of a.txt onto Box is refused at its start, with the message \"$D18_BUSY\"; the copy finishes (big 2.bin, 4,000,000 bytes on the disk), a.txt stays on the desktop, Box empty"
else
    fail "[1.5] Desktop: a drag while a copy runs: [$D18_S1] Desktop [$D18_DESK] Box [$D18_BOX] $(grep -E "^(Files: (refused|pasted|dropped)|files: (refused|drag start))" "$D18_O" | head -n 6 | tr '\n' ' ')"
fi
if [ "$D18_OK" -eq 1 ] && f14_order "$D18_O" "Files: read /home/user: 7 entries in 1 holds of at most 16, 7 shown" "$D18_ASKQ" "$D18_R2" \
       "files: refused asking" "Files: the question answered: Delete" "Files: 'q.txt' deleted permanently" \
       "Files: read /home/user: 6 entries in 1 holds of at most 16, 6 shown" &&
   [ "$D18_S2" = "$D18_ASKING" ] && ! grep -qE "^files: drag start " "$D18_O" &&
   [ "$D18_DESK" = "Box a.txt 2 big 2.bin 4000000 big.bin 4000000 " ] && [ -z "$D18_BOX" ] &&
   [ "$D18_HOME" = "Desktop Documents Downloads Music Pictures Videos " ]; then
    pass "[1.5] Desktop (note (20), D2): while Files asks to delete q.txt permanently, a drag of a.txt onto Box is refused at its start, with the message \"$D18_ASKING\"; the question's Delete then deletes q.txt only (a.txt, big.bin and big 2.bin kept, Box empty)"
else
    fail "[1.5] Desktop: a drag while Files asks: [$D18_S2] Desktop [$D18_DESK] Box [$D18_BOX] home [$D18_HOME] $(grep -E "^(Files: (refused|asks|the question|'q\.txt'|dropped)|files: (refused|drag start))" "$D18_O" | head -n 6 | tr '\n' ' ')"
fi
# The cancel's line comes after the question and before the desktop's
# New Folder, with no refusal after it (the lock-out before the fix).
D18_AFTER=$(awk -v at="$D18_CAN" '$0 == at { on = 1; next } on' "$D18_O")
if [ "$D18_OK" -eq 1 ] && f14_order "$D18_O" "$D18_ASKR" "$D18_CAN" "files: question cancelled" "$D18_NF" "$D18_RN" &&
   ! grep -q "^Files: the question answered" <<< "$(awk -v a="$D18_ASKR" -v b="$D18_CAN" '$0 == a { on = 1 } $0 == b { exit } on' "$D18_O")" &&
   ! grep -qE "^Files: refused: " <<< "$D18_AFTER" && [ "$D18_DOCS" = "r.txt 2 " ]; then
    pass "[1.5] Desktop (note (20) (f)): Files closed while its question (delete r.txt permanently) waits cancels the question (\"$D18_CAN\"); r.txt kept; nothing refused afterwards: the desktop's New Folder works"
else
    fail "[1.5] Desktop: Files closed with its question waiting: Documents [$D18_DOCS] $(grep -E "^(Files: (asks 'Delete 'r|question|refused|desktop: folder|the question)|files: question)" "$D18_O" | tail -n 6 | tr '\n' ' ')"
fi
# Between the cancel and the new folder, three focus lines: Files closed
# ("focus none"), Super+E ("focus Files"), the right press ("focus none",
# the last before New Folder). The desktop menu's "opened" line comes
# after "focus Files": desktop.c writes the window manager's lines at the
# end of the event, so the right press's "focus none" follows it (run
# 48831646513).
D18_SEG=$(awk -v a="$D18_CAN" -v b="$D18_NF" '$0 == a { on = 1; next } $0 == b { exit } on' "$D18_O")
D18_FOC=$(grep -E '^desktop: focus ' <<< "$D18_SEG" | tr '\n' '|')
if [ "$D18_OK" -eq 1 ] && [ "$D18_FOC" = "desktop: focus none|desktop: focus Files|desktop: focus none|" ] &&
   f14_rorder - "^desktop: focus Files$" "^desktop: menu desktop opened by the mouse at $D15_XY " <<< "$D18_SEG" &&
   f14_order "$D18_O" "$D18_CAN" "$D18_NF" "$D18_RN" &&
   [ "$D18_DESK" = "Box a.txt 2 big 2.bin 4000000 big.bin 4000000 " ]; then
    pass "[1.5] Desktop (note (20) (f)): with Files focused, a right press on the desktop's space takes the focus from it (desktop: focus none) and opens the desktop menu; New Folder, plan17 and Enter rename the new folder (the name reaches the desktop's field, not Files); Shift+Delete then deletes plan17"
else
    fail "[1.5] Desktop: a right press with Files focused: [$D18_FOC] Desktop [$D18_DESK] $(grep -E "^(desktop: focus |desktop: menu desktop opened |Files: desktop: (folder|'New))" "$D18_O" | tail -n 6 | tr '\n' ' ')"
fi
if [ "$D18_OK" -eq 1 ] && grep -qE '^ext2: save before power-off: done in [0-9]+ ms .*; the volume marked clean$' "$D18_O" && [ "$D18_FRC" -eq 0 ] && [ -z "$D18_FX" ]; then
    pass "[1.5] Desktop: boot O's disk saved before power-off (the volume marked clean) and clean (e2fsck -fn exit 0)"
else
    fail "[1.5] Desktop: boot O's disk: $(grep -E '^(ext2: save before power-off|Power: )' "$D18_O" | tr '\n' ' ') e2fsck exit $D18_FRC: ${D18_FX:0:200}"
fi
if f14_health "$D18_O" "$D18_OO"; then
    pass "[1.5] Desktop: boot O's window and menu lines equal the model's (EVENTS, MENUS), every packet exact, no panic"
else
    fail "[1.5] Desktop: boot O's lines: $(grep -E '^(EVENTS|MENUS|PACKETS|qmp_desktop)' <<< "$D18_OO" | tr '\n' ' ')"
fi
echo "      [1.5] one action at a time (part 6, stage 17, boot O): $(( $(date +%s) - D18_T0 )) s (report only)"

section "[1.5] Right-click everywhere and the This PC tree: Live boot M1, Disk boot M2 with a CD drive (test=desktop, 1024x768x32; stage 15c)"
# docs/plans/1.5.md, note (17)(b). Two boots at 1024x768 (desktoplog,
# mouselog), each screen against tests/desktop_ref.py (Files drawn from the
# kernel's "files:" lines, its tree from "files: tree" and a card's
# Properties from "files: cardpanel"; the windows and every menu from the
# model, a Files menu opened where the kernel's "opened" line says).
# M1 (livehome): t.txt made on the desktop in the Console and moved to the
# Trash; a right press on the M button (the M menu; Esc); Files (720x552
# at (152, 88)); the title bar's window menu (Esc);
# Alt+Space (the window menu by the keyboard), Maximise; the maximised
# window's menu, Restore; the taskbar button's menu, Minimise; the
# minimised button's menu, Restore; the empty taskbar's menu (Restore all
# greyed), Minimise all, the button's click; the This PC tree unfolded (two
# rows: Memory, No disk in use); a right press on No disk in use (no menu);
# the Memory row opens /; Documents' menu in the sidebar, Properties (Files
# at /home/user, Documents' info panel; Esc); Documents opened, the path
# bar's menus (Documents shown: Properties alone, Esc; Home: Open, Properties,
# Open); the Trash place's menu, Empty Trash (the desktop's dialog); This
# PC's place menu (Open alone), Open; the memory card's menu, Properties
# (the card's panel; Esc); This PC's space, Refresh; the tree folded; the
# window menu's Close. M2 (Disk mode, a marked disk, an empty CD drive): the tree
# unfolded (three rows: Memory, madire-test, CD drive); a click and a right
# press on the CD drive's row (nothing); the disk's row opens /home; its
# right press, the card's menu, Properties (This PC shown first, then the
# card's panel; Esc); Alt+Space, Close. Every value below was worked out
# from the rules.
C15_T0=$(date +%s)
C15_M1=$OUT/serial-rmenu15c-m1.log
C15_M2=$OUT/serial-rmenu15c-m2.log
C15_XY='\(-?[0-9]+, -?[0-9]+\)'
C15_SZ='[0-9]+x[0-9]+'
desktop_iso "rmenu15c" "test=desktop livehome desktoplog mouselog" ""
DT_OUT=""
if [ -n "$DT_ISO" ]; then
    DT_UNTIL="" desktop_boot "$C15_M1" "$DT_ISO" 1024x768 ready rel:-1000,-1000 "type:x" \
        "type:echo tdata > $D15_D/t.txt{ret}{wait:1}" to:min@Console click "wait:$(d15_read 1 empty)" fsync \
        to:dicon@1 click "kseq:delete" "wait:Files: 't.txt' moved to the Trash as 't.txt' (info file first)" \
        "wait:$(d15_read 0 full)" fsync to:m rpress rrelease fsync "kseq:esc" fsync \
        "kseq:meta_l:down,e,meta_l:up" "wait:Files: read /home/user: 7 entries in 1 holds of at most 16, 6 shown" fsync \
        to:title rpress rrelease fsync wshot "kseq:esc" fsync \
        "kseq:alt:down,spc,alt:up" fsync wshot "to:row@Maximise" click fsync \
        to:title rpress rrelease "to:row@Restore" click fsync \
        to:task@Files rpress rrelease "to:row@Minimise" click fsync \
        to:task@Files rpress rrelease fsync wshot "to:row@Restore" click fsync \
        to:tbspace rpress rrelease fsync wshot "to:row@Minimise all" click fsync to:task@Files click fsync \
        to:ftree click "wait:Files: This PC tree unfolded (2 storage areas)" fsync to:desktop fsync wshot \
        to:ftrow@1 rpress rrelease fsync \
        to:ftrow@0 click "wait:Files: This PC: 'Memory (Live): /, /tmp' opened at /" \
        "wait:Files: read /: 2 entries in 1 holds of at most 16, 2 shown" fsync \
        to:fplace@2 rpress rrelease fmenu:mouse fsync wshot "to:row@Properties" click \
        "wait:Files: read /home/user: 7 entries in 1 holds of at most 16, 6 shown" fsync "kseq:esc" fsync \
        to:fplace@2 click "wait:Files: read $D15_DOC: 0 entries in 1 holds of at most 16, 0 shown" fsync \
        to:fpath@1 rpress rrelease fmenu:mouse fsync "kseq:esc" fsync \
        to:fpath@0 rpress rrelease fmenu:mouse "to:row@Open" click \
        "wait:Files: read /home/user: 7 entries in 1 holds of at most 16, 6 shown" fsync \
        to:fplace@7 rpress rrelease fmenu:mouse "to:row@Empty Trash" click fsync wshot \
        "to:dbtn@Empty Trash" click "wait:$(d15_read 0 empty)" fsync \
        to:fplace@8 rpress rrelease fmenu:mouse "to:row@Open" click "wait:Files: This PC: 2 storage areas" fsync \
        to:fcard@0 rpress rrelease fmenu:mouse "to:row@Properties" click \
        "wait:Files: This PC: Properties of 'Memory (Live): /, /tmp'" fsync to:desktop fsync wshot "kseq:esc" fsync \
        to:fempty rpress rrelease fmenu:mouse "to:row@Refresh" click "wait:Files: Refresh: This PC read again" fsync \
        to:ftree click "wait:Files: This PC tree folded (0 storage areas)" fsync \
        to:title rpress rrelease "to:row@Close" click fsync
else : > "$C15_M1"; fi
C15_O1=$DT_OUT
grep -E "^(Files: |files: (tree|cardpanel|panel) |desktop: menu [^:]* opened |desktop: menu [^:]*: .* chosen|desktop: (maximise|unmaximise|minimise|restore|close) Files|Desktop: dialog)" "$C15_M1" |
    grep -vE '^Files: read /home/user: ' | head -n 70 | sed 's/^/      /'
grep -E "^(WSCREEN|EVENTS|MENUS|PACKETS|qmp_desktop)" <<< "$C15_O1" | sed 's/^/      M1: /'
if f14_rorder "$C15_M1" "^desktop: menu M panel opened by the mouse at \(8, 8\) 640x712, 3 tiles\$" "^desktop: menu M panel closed \(Esc\)\$" &&
   ! grep -qxF "desktop: M button: pressed" "$C15_M1"; then
    pass "[1.5] Right-click (note 17): a right press on the M button opens the M menu as its left click does (1.5 stage 15e, CHANGED: the M panel, (8, 8) 640x712 with its three app tiles; the button never pressed); Esc closes it"
else
    fail "[1.5] Right-click: the M button's right press: $(grep -E '^desktop: (menu M panel |M button: )' "$C15_M1" | head -n 3 | tr '\n' ' ')"
fi
if f14_rorder "$C15_M1" "^desktop: menu Window opened by the mouse at $C15_XY 264x125, greyed 000 ticked 000\$" \
       "^desktop: menu Window closed \(Esc\)\$" && f14_ws 1 "$C15_O1"; then
    pass "[1.5] Right-click (note 17): a right press on Files' title bar opens the window menu at the pointer (Minimise, Maximise, Close with Super+Down, Super+Up and Alt+F4: the screen pixel for pixel); Esc closes it"
else
    fail "[1.5] Right-click: the title bar's window menu: $(grep -E '^desktop: menu Window' "$C15_M1" | head -n 2 | tr '\n' ' ') $(grep -E '^(WSCREEN 1 |qmp_desktop)' <<< "$C15_O1" | tr '\n' ' ')"
fi
if f14_rorder "$C15_M1" "^desktop: menu Window opened by the keyboard at \(160, 120\) 264x125, greyed 000 ticked 000, Minimise selected\$" \
       "^desktop: menu Window: Maximise chosen\$" "^desktop: maximise Files " \
       "^desktop: menu Window maximised opened by the mouse at $C15_XY 264x125, greyed 000 ticked 000\$" \
       "^desktop: menu Window maximised: Restore chosen\$" "^desktop: unmaximise Files " && f14_ws 2 "$C15_O1"; then
    pass "[1.5] Right-click (note 17): Alt+Space opens the focused window's menu by the keyboard below its title bar's left end ((160, 120), Minimise selected with the ring: the screen pixel for pixel); Maximise maximises Files; the maximised window's menu has Restore first, which restores it"
else
    fail "[1.5] Right-click: Alt+Space and the maximised window's menu: $(grep -E '^desktop: (menu Window|maximise Files|unmaximise Files)' "$C15_M1" | head -n 6 | tr '\n' ' ') $(grep -E '^(WSCREEN 2 |qmp_desktop)' <<< "$C15_O1" | tr '\n' ' ')"
fi
# 1.5 stage 15f (CHANGED): a shown window's button has its own menu, Taskbar button (Window ... 264x125, 3
# bits -> Taskbar button ... 264x170, 4 bits); both gain Pin to taskbar (Taskbar button minimised 264x125 ->
# 264x170, 3 -> 4 bits).
if f14_rorder "$C15_M1" "^desktop: menu Taskbar button opened by the mouse at $C15_XY 264x170, greyed 0000 ticked 0000\$" \
       "^desktop: menu Taskbar button: Minimise chosen\$" "^desktop: minimise Files" \
       "^desktop: menu Taskbar button minimised opened by the mouse at $C15_XY 264x170, greyed 0000 ticked 0000\$" \
       "^desktop: menu Taskbar button minimised: Restore chosen\$" "^desktop: restore Files" && f14_ws 3 "$C15_O1"; then
    pass "[1.5] Right-click (note 17): a taskbar button's menu follows its window: Minimise, Maximise, Close, Pin to taskbar for Files shown (Minimise minimises it); Restore, Maximise, Close, Pin to taskbar once minimised (the screen pixel for pixel), Restore restores it"
else
    fail "[1.5] Right-click: the taskbar button's menus: $(grep -E '^desktop: (menu (Window|Taskbar)|minimise Files|restore Files)' "$C15_M1" | head -n 8 | tr '\n' ' ') $(grep -E '^(WSCREEN 3 |qmp_desktop)' <<< "$C15_O1" | tr '\n' ' ')"
fi
if f14_rorder "$C15_M1" "^desktop: menu taskbar opened by the mouse at $C15_XY 304x116, greyed 001 ticked 000\$" \
       "^desktop: menu taskbar: Minimise all chosen\$" "^desktop: minimise Files" "^desktop: restore Files" &&
   f14_ws 4 "$C15_O1"; then
    pass "[1.5] Right-click (note 17): a right press on the empty taskbar opens its menu (Show the desktop Super+D, Minimise all Super+M, Restore all Super+Shift+M greyed with nothing minimised by Minimise all: the screen pixel for pixel); Minimise all minimises Files, its button restores it"
else
    fail "[1.5] Right-click: the taskbar's menu: $(grep -E '^desktop: (menu taskbar|minimise Files|restore Files)' "$C15_M1" | tail -n 4 | tr '\n' ' ') $(grep -E '^(WSCREEN 4 |qmp_desktop)' <<< "$C15_O1" | tr '\n' ' ')"
fi
if f14_order "$C15_M1" "Files: This PC tree unfolded (2 storage areas)" "files: tree 2 memory|Memory disk|No disk in use" \
       "Files: This PC: 'Memory (Live): /, /tmp' opened at /" "Files: read /: 2 entries in 1 holds of at most 16, 2 shown" \
       "Files: This PC tree folded (0 storage areas)" &&
   [ "$(grep -c '^desktop: menu This PC card opened ' "$C15_M1")" -eq 1 ] && f14_ws 5 "$C15_O1"; then
    pass "[1.5] This PC tree (note 17): a click on This PC's chevron unfolds the tree in Live mode: Memory and No disk in use as 24 dp rows under This PC, the chevron down (the window 720x552: the screen pixel for pixel); a right press on No disk in use opens no menu; a click on Memory opens / as its card does; a second click on the chevron folds it"
else
    fail "[1.5] This PC tree in Live mode: $(grep -E '^(Files: This PC|files: tree |desktop: menu This PC card opened)' "$C15_M1" | head -n 5 | tr '\n' ' ') $(grep -E '^(WSCREEN 5 |qmp_desktop)' <<< "$C15_O1" | tr '\n' ' ')"
fi
if f14_rorder "$C15_M1" "^desktop: menu location opened by the mouse at $C15_XY 264x125, greyed 000 ticked 000\$" \
       "^desktop: menu location: Properties chosen\$" "^Files: read /home/user: 7 entries in 1 holds of at most 16, 6 shown\$" \
       "^files: panel D 0 [0-9]+ Documents\$" && f14_ws 6 "$C15_O1"; then
    pass "[1.5] Right-click (note 17): a sidebar place's menu (Open, Copy as path, Properties: the screen pixel for pixel); Properties of Documents opens Files at /home/user with Documents' info panel"
else
    fail "[1.5] Right-click: a place's menu: $(grep -E '^(desktop: menu location|files: panel )' "$C15_M1" | head -n 3 | tr '\n' ' ') $(grep -E '^(WSCREEN 6 |qmp_desktop)' <<< "$C15_O1" | tr '\n' ' ')"
fi
if f14_rorder "$C15_M1" "^Files: read $D15_DOC: 0 entries in 1 holds of at most 16, 0 shown\$" \
       "^desktop: menu path bar folder shown opened by the mouse at $C15_XY 264x89, greyed 00 ticked 00\$" \
       "^desktop: menu path bar folder shown closed \(Esc\)\$" \
       "^desktop: menu path bar part opened by the mouse at $C15_XY 264x125, greyed 000 ticked 000\$" \
       "^desktop: menu path bar part: Open chosen\$" "^Files: read /home/user: 7 entries in 1 holds of at most 16, 6 shown\$" \
       "^desktop: menu location open only opened by the mouse at $C15_XY 264x44, greyed 0 ticked 0\$" \
       "^desktop: menu location open only: Open chosen\$" "^Files: This PC: 2 storage areas\$"; then
    pass "[1.5] Right-click (note 17): the path bar's menus: on the folder shown (Documents) Copy address and Properties; on a part that jumps (Home) Open, Copy address and Properties, Open goes there; This PC's place in the sidebar has Open alone, which opens This PC"
else
    fail "[1.5] Right-click: the path bar's and This PC place's menus: $(grep -E '^desktop: menu location' "$C15_M1" | tail -n 6 | tr '\n' ' ')"
fi
if f14_rorder "$C15_M1" "^desktop: menu Trash place opened by the mouse at $C15_XY 264x80, greyed 00 ticked 00\$" \
       "^desktop: menu Trash place: Empty Trash chosen\$" \
       "^Desktop: dialog: 'Empty the Trash\? 1 item will be +deleted permanently\.' \(Cancel, Empty Trash\)\$" \
       "^Desktop: dialog closed \(Empty Trash\)\$" "^Files: desktop: $D15_D read: 0 items \(0 shown\), the Trash empty\$" &&
   f14_ws 7 "$C15_O1"; then
    pass "[1.5] Right-click (note 17): the Trash place's menu in the sidebar (Open, Empty Trash live with the Trash full); Empty Trash asks in the desktop's dialog (the screen pixel for pixel) and empties the Trash"
else
    fail "[1.5] Right-click: the Trash place's Empty Trash: $(grep -E '^(desktop: menu Trash place|Desktop: dialog)' "$C15_M1" | head -n 4 | tr '\n' ' ') $(grep -E '^(WSCREEN 7 |qmp_desktop)' <<< "$C15_O1" | tr '\n' ' ')"
fi
if f14_rorder "$C15_M1" "^desktop: menu This PC card opened by the mouse at $C15_XY 264x125, greyed 000 ticked 000\$" \
       "^desktop: menu This PC card: Properties chosen\$" "^Files: This PC: Properties of 'Memory \(Live\): /, /tmp'\$" \
       "^files: cardpanel 0 Memory \(Live\): /, /tmp\|Memory \(RAM filesystem\)\|/, /tmp, /home\|[0-9.]+ [KMG]?i?B\|[0-9.]+ [KMG]?i?B\|[0-9.]+ [KMG]?i?B\$" &&
   f14_ws 8 "$C15_O1"; then
    pass "[1.5] Right-click (note 17): This PC's memory card's menu (Open, Copy as path, Properties); Properties shows the card's info panel (Name, Type 'Memory (RAM filesystem)', Mounted at '/, /tmp, /home', Used, Free, Total, its bar: the screen pixel for pixel)"
else
    fail "[1.5] Right-click: a card's Properties: $(grep -E '^(desktop: menu This PC card|Files: This PC: Prop|files: cardpanel )' "$C15_M1" | head -n 4 | tr '\n' ' ') $(grep -E '^(WSCREEN 8 |qmp_desktop)' <<< "$C15_O1" | tr '\n' ' ')"
fi
if f14_rorder "$C15_M1" "^desktop: menu This PC space opened by the mouse at $C15_XY 264x44, greyed 0 ticked 0\$" \
       "^desktop: menu This PC space: Refresh chosen\$" "^Files: Refresh: This PC read again\$" \
       "^Files: This PC: 2 storage areas\$" \
       "^desktop: menu Window: Close chosen\$" "^desktop: close Files \(its menu\)\$" && f14_health "$C15_M1" "$C15_O1"; then
    pass "[1.5] Right-click (note 17): This PC's empty space has Refresh (the cards read again); the window menu's Close closes Files ('its menu'); boot M1's window and menu lines equal the model's, every packet exact, no panic"
else
    fail "[1.5] Right-click: Refresh, Close or boot M1's lines: $(grep -E '^(desktop: menu This PC space|Files: Refresh|desktop: close Files)' "$C15_M1" | tr '\n' ' ') $(grep -E '^(EVENTS|MENUS|PACKETS|qmp_desktop)' <<< "$C15_O1" | tr '\n' ' ')"
fi
C15_W=$OUT/rmenu15c
rm -rf "${C15_W:?}" && mkdir -p "$C15_W/tree/user"
for d in Desktop Documents Downloads Pictures Music Videos; do mkdir -p "$C15_W/tree/user/$d"; done
C15_OK=1
disk_mkfs "$C15_W/fs.img" 24576 1024 256 256 "$C15_W/tree" > "$C15_W/mkfs.txt" 2>&1 &&
    disk_image mbr "$C15_W/fs.img" "$C15_W/disk.img" > /dev/null 2>&1 || C15_OK=0
DT_OUT=""
if [ -n "${F14_DISO:-}" ] && [ "$C15_OK" -eq 1 ]; then
    DT_DISK="$C15_W/disk.img" DT_CD=1 DT_UNTIL="" desktop_boot "$C15_M2" "$F14_DISO" 1024x768 ready rel:-1000,-1000 \
        "type:x" to:min@Console click \
        "kseq:meta_l:down,e,meta_l:up" "wait:Files: read /home/user: 6 entries in 1 holds of at most 16, 6 shown" fsync \
        to:ftree click "wait:Files: This PC tree unfolded (3 storage areas)" fsync to:desktop fsync wshot \
        to:ftrow@2 click fsync to:ftrow@2 rpress rrelease fsync \
        to:ftrow@1 click "wait:Files: This PC: '$F14_DISK' opened at /home" \
        "wait:Files: read /home: 2 entries in 1 holds of at most 16, 2 shown" fsync \
        to:ftrow@1 rpress rrelease fmenu:mouse "to:row@Properties" click "wait:Files: This PC: Properties of '$F14_DISK'" \
        fsync to:desktop fsync wshot "kseq:esc" fsync \
        "kseq:alt:down,spc,alt:up" fsync "to:row@Close" click fsync
else : > "$C15_M2"; fi
C15_O2=$DT_OUT
grep -E "^(Files: |files: (tree|cardpanel) |desktop: menu [^:]* opened |desktop: menu [^:]*: .* chosen|desktop: close Files|ahci: port 1)" "$C15_M2" |
    grep -vE '^Files: read /home/user: ' | head -n 30 | sed 's/^/      /'
grep -E "^(WSCREEN|EVENTS|MENUS|PACKETS|qmp_desktop)" <<< "$C15_O2" | sed 's/^/      M2: /'
if f14_order "$C15_M2" "Files: This PC tree unfolded (3 storage areas)" "files: tree 3 memory|Memory disk|madire-test cd|CD drive" &&
   f14_ws 1 "$C15_O2"; then
    pass "[1.5] This PC tree (note 17): in Disk mode with a CD drive the tree has three 24 dp rows (Memory, madire-test by its label, CD drive), all inside the sidebar of the default window 720x552 above the status bar (the screen pixel for pixel)"
else
    fail "[1.5] This PC tree in Disk mode: $(grep -E '^(Files: This PC tree|files: tree )' "$C15_M2" | head -n 2 | tr '\n' ' ') $(grep -E '^(WSCREEN 1 |qmp_desktop)' <<< "$C15_O2" | tr '\n' ' ')"
fi
if ! grep -qE "^Files: This PC: 'CD drive" "$C15_M2" && [ "$(grep -c '^desktop: menu This PC card opened ' "$C15_M2")" -eq 1 ] &&
   f14_order "$C15_M2" "Files: This PC tree unfolded (3 storage areas)" "Files: This PC: '$F14_DISK' opened at /home" \
       "Files: read /home: 2 entries in 1 holds of at most 16, 2 shown"; then
    pass "[1.5] This PC tree (note 17): the CD drive's row opens nothing on a click and has no menu on a right press (as its card); a click on the disk's row opens /home as its card does"
else
    fail "[1.5] This PC tree: the CD drive's and the disk's rows: $(grep -E "^(Files: This PC|desktop: menu This PC card opened)" "$C15_M2" | head -n 6 | tr '\n' ' ')"
fi
if f14_rorder "$C15_M2" "^desktop: menu This PC card opened by the mouse at $C15_XY 264x125, greyed 000 ticked 000\$" \
       "^desktop: menu This PC card: Properties chosen\$" "^Files: This PC: 3 storage areas\$" \
       "^Files: This PC: Properties of 'Disk 0 'madire-test': /home'\$" \
       "^files: cardpanel 1 Disk 0 'madire-test': /home\|ext2\|/home\|[0-9.]+ [KMG]?i?B\|[0-9.]+ [KMG]?i?B\|[0-9.]+ [KMG]?i?B\$" &&
   f14_ws 2 "$C15_O2"; then
    pass "[1.5] This PC tree (note 17): a right press on the disk's row gives its card's menu; Properties while /home is shown goes to This PC first, then shows the card's info panel (Type ext2, Mounted at /home, Used, Free, Total, its bar: the screen pixel for pixel)"
else
    fail "[1.5] This PC tree: the disk row's Properties: $(grep -E '^(desktop: menu This PC card|Files: This PC|files: cardpanel )' "$C15_M2" | tail -n 4 | tr '\n' ' ') $(grep -E '^(WSCREEN 2 |qmp_desktop)' <<< "$C15_O2" | tr '\n' ' ')"
fi
if f14_rorder "$C15_M2" "^desktop: menu Window opened by the keyboard at \(160, 120\) 264x125, greyed 000 ticked 000, Minimise selected\$" \
       "^desktop: menu Window: Close chosen\$" "^desktop: close Files \(its menu\)\$" && f14_health "$C15_M2" "$C15_O2"; then
    pass "[1.5] Right-click (note 17): in Disk mode Alt+Space's window menu closes Files with Close; boot M2's window and menu lines equal the model's, every packet exact, no panic"
else
    fail "[1.5] Right-click: Alt+Space's Close or boot M2's lines: $(grep -E '^desktop: (menu Window|close Files)' "$C15_M2" | tr '\n' ' ') $(grep -E '^(EVENTS|MENUS|PACKETS|qmp_desktop)' <<< "$C15_O2" | tr '\n' ' ')"
fi
echo "      [1.5] right-click everywhere and the This PC tree (part 6): $(( $(date +%s) - C15_T0 )) s (report only)"

section "[1.5] The text clipboard, the selections, Copy as path and the protected folders: Live boots T1 and T2 (test=desktop, 1024x768x32; stage 15d)"
# docs/plans/1.5.md, note (17)(c). Two Live boots (livehome, desktoplog,
# mouselog), each screen against tests/desktop_ref.py (Files from the
# kernel's "files:" lines, a field's selection from its "s<anchor>"
# token, the Text Viewer's from "viewer: state ... sel=a,b", the Console
# window from vga_shadow with "desktop: console sel a b").
# T1: Files at Home; Documents (a protected folder) selected: its menu
# (Cut, Paste, Rename, Move to Trash greyed); Delete, Shift+Delete, F2,
# Ctrl+X refused with the message; Ctrl+Shift+C copies its path; New
# Folder named "My notes"; its rename field: "My" selected by Shift
# (screen), Ctrl+C, the field's menu (screen), Esc, Esc; Ctrl+Shift+C on
# "My notes" (in double quotes); the Console window (the M menu):
# "echo " and Ctrl+Shift+V types the path, Enter echoes it with its quotes;
# a drag selects cells (screen), Ctrl+Shift+C copies them, the window's
# menu (screen), Select all (screen); rmdir and mv refuse the standard
# folders and /tmp (each command's exact line waited for, at most 20 s,
# with trywait: a missing line fails its check only, the boot goes on and
# every later step runs); About's menu (screen), Copy.
# T2: n.txt ("hello world") made in Documents in the Console; opened in the
# Text Viewer; a drag selects bytes 2 to 12 (screen), Ctrl+C, the viewer's
# menu (screen), Select all (screen); Documents dragged onto the Trash
# place (refused: protected), Ctrl-dragged onto Desktop (a copy); the path
# bar's Copy address, a place's and the memory card's Copy as path; the
# desktop icon's Ctrl+Shift+C. Every value below was worked out from the
# rules.
T15_T0=$(date +%s)
T15_W=$OUT/text15d
rm -rf "${T15_W:?}" && mkdir -p "$T15_W"
T15_D1=$OUT/serial-text15d-t1.log
T15_D2=$OUT/serial-text15d-t2.log
T15_XY='\(-?[0-9]+, -?[0-9]+\)'
T15_DOC=/home/user/Documents
T15_P="Files: Copy as path: 1 path,"
T15_SHV=$(nm "$OUT/madire.elf" | awk '$3 == "vga_shadow" { print $1 }')
T15_SHP=$(printf '0x%x' $(( 0x${T15_SHV:-0} - 0xffffffff80000000 )))
printf 'hello world\n' > "$T15_W/n.txt"
desktop_iso "text15d" "test=desktop livehome desktoplog mouselog" ""
DT_OUT=""
if [ -n "$DT_ISO" ]; then
    DT_UNTIL="" desktop_boot "$T15_D1" "$DT_ISO" 1024x768 ready rel:-1000,-1000 \
        "kseq:meta_l:down,e,meta_l:up" "wait:Files: read /home/user: 6 entries in 1 holds of at most 16, 6 shown" fsync \
        to:fitem@1 click fsync rpress rrelease fmenu:mouse fsync wshot "kseq:esc" fsync \
        "kseq:delete" "wait:Files: Documents is a system folder and can't be deleted." \
        "kseq:shift:down,delete,shift:up" \
        "kseq:f2" "wait:Files: Documents is a system folder and can't be renamed." \
        "kseq:ctrl:down,x,ctrl:up" "wait:Files: Documents is a system folder and can't be moved." \
        "kseq:ctrl:down,shift:down,c,shift:up,ctrl:up" "wait:$T15_P 20 bytes in the text clipboard" fsync \
        "to:fbtn@New Folder" click "wait:Files: folder 'New Folder' made in /home/user" fsync \
        "type:My notes{ret}" "wait:Files: 'New Folder' renamed to 'My notes' in /home/user" \
        "wait:Files: read /home/user: 7 entries in 1 holds of at most 16, 7 shown" fsync \
        "kseq:f2" "wait:files: field 8 0 1 My notes" "kseq:home" "kseq:shift:down,right,right,shift:up" \
        "wait:files: field 2 0 s0 My notes" fsync to:ffield fsync wshot \
        "kseq:ctrl:down,c,ctrl:up" "wait:Desktop: text copied: 2 bytes (a rename field)" \
        rpress rrelease fmenu:mouse fsync wshot "kseq:esc" "kseq:esc" fsync \
        "kseq:ctrl:down,shift:down,c,shift:up,ctrl:up" "wait:$T15_P 21 bytes in the text clipboard" fsync \
        to:m click "to:row@Console" click "wait:console: started" \
        "type:echo " "kseq:ctrl:down,shift:down,v,shift:up,ctrl:up" \
        "wait:Desktop: Console window: Paste: 21 characters typed (not logged)" "type:{ret}" \
        "wait:\"/home/user/My notes\"" \
        to:body@Console press rel:120,0 rel:80,0 release wshot \
        "kseq:ctrl:down,shift:down,c,shift:up,ctrl:up" "type:{wait:1}" \
        rpress rrelease fmenu:mouse wshot "to:row@Select all" click \
        "wait:Desktop: Console window: all 2000 cells selected" wshot \
        "type:rmdir /home/user/Music{ret}" \
        "trywait:20:rmdir: '/home/user/Music' is a system folder and can't be deleted." \
        "type:mv /home/user/Videos /tmp/v{ret}" \
        "trywait:20:mv: '/home/user/Videos' is a system folder and can't be moved." \
        "type:rmdir /tmp{ret}" "trywait:20:rmdir: '/tmp' is a system folder and can't be deleted." \
        to:m click "to:row@About" click fsync to:body@About rpress rrelease fmenu:mouse wshot \
        "to:row@Copy" click "type:{wait:1}" --shadow "$T15_SHP"
else : > "$T15_D1"; fi
T15_O1=$DT_OUT
grep -E "^(Files: |Desktop: (text|Console window)|desktop: menu [^:]* opened |desktop: console sel |files: field |rmdir: |mv: )" "$T15_D1" |
    grep -vE '^Files: read /home/user: ' | head -n 60 | sed 's/^/      /'
grep -E "^(WSCREEN|GRID|EVENTS|MENUS|PACKETS|TRYWAIT|qmp_desktop)" <<< "$T15_O1" | sed 's/^/      T1: /'
# 1.5 stage 15f (CHANGED): 264x368 -> 264x404, 9 -> 10 bits (Pin to taskbar, row 9).
if f14_rorder "$T15_D1" "^desktop: menu Files item opened by the mouse at $T15_XY 264x404, greyed 0100111000 ticked 0000000000\$" \
       "^desktop: menu Files item closed \(Esc\)\$" && f14_ws 1 "$T15_O1"; then
    pass "[1.5] Protected folders (note 17): a right press on Documents opens its menu with Cut, Paste, Rename and Move to Trash greyed (Open, Copy, Copy as path, Properties live: the screen pixel for pixel)"
else
    fail "[1.5] Protected folders: Documents' menu: $(grep -E '^desktop: menu Files item' "$T15_D1" | head -n 2 | tr '\n' ' ') $(grep -E '^(WSCREEN 1 |qmp_desktop)' <<< "$T15_O1" | tr '\n' ' ')"
fi
if [ "$(grep -cxF "Files: Documents is a system folder and can't be deleted." "$T15_D1")" -eq 2 ] &&
   f14_order "$T15_D1" "Files: Documents is a system folder and can't be renamed." \
       "Files: Documents is a system folder and can't be moved." &&
   ! grep -qE "^Files: (.*moved to the Trash|1 items cut|'Documents' renamed)|^desktop: dialog|^files: state mode=ask" "$T15_D1" &&
   grep -qxF "files: status 1 Documents is a system folder and can't be moved." "$T15_D1"; then
    pass "[1.5] Protected folders (note 17): Delete and Shift+Delete (no question), F2 and Ctrl+X on Documents are refused with \"Documents is a system folder and can't be deleted.\" (renamed, moved) in the status line; nothing is trashed, renamed or cut"
else
    fail "[1.5] Protected folders: the keys on Documents: $(grep -E "^Files: Documents is a system folder|^files: status 1 " "$T15_D1" | head -n 5 | tr '\n' ' ')"
fi
if f14_order "$T15_D1" "$T15_P 20 bytes in the text clipboard" "Files: folder 'New Folder' made in /home/user" \
       "Files: 'New Folder' renamed to 'My notes' in /home/user" "$T15_P 21 bytes in the text clipboard"; then
    pass "[1.5] Copy as path (note 17): Ctrl+Shift+C copies a selected item's path (/home/user/Documents: 20 bytes; a protected folder may be copied); \"My notes\" in double quotes (21 bytes); never the items' clipboard"
else
    fail "[1.5] Copy as path: $(grep -E "^Files: (Copy as path|folder 'New Folder'|'New Folder' renamed)" "$T15_D1" | tr '\n' ' ')"
fi
if f14_order "$T15_D1" "files: field 8 0 1 My notes" "files: field 0 0 0 My notes" "files: field 1 0 s0 My notes" \
       "files: field 2 0 s0 My notes" "Desktop: text copied: 2 bytes (a rename field)" && f14_ws 2 "$T15_O1"; then
    pass "[1.5] Text fields (note 17): in the rename field Home then Shift+Right twice selects \"My\" (the bytes on accent, no cursor: the screen pixel for pixel); Ctrl+C copies its 2 bytes into the text clipboard"
else
    fail "[1.5] Text fields: Shift selection and Ctrl+C: $(grep -E '^(files: field |Desktop: text copied)' "$T15_D1" | head -n 6 | tr '\n' ' ') $(grep -E '^(WSCREEN 2 |qmp_desktop)' <<< "$T15_O1" | tr '\n' ' ')"
fi
if f14_rorder "$T15_D1" "^desktop: menu text field opened by the mouse at $T15_XY 264x197, greyed 00000 ticked 00000\$" \
       "^desktop: menu text field closed \(Esc\)\$" && f14_ws 3 "$T15_O1" &&
   ! grep -qE "^Files: 'My notes' renamed" "$T15_D1"; then
    pass "[1.5] Text fields (note 17): a right press on the rename field opens its menu (Cut, Copy, Paste, Delete, Select all with their keys, none greyed: the screen pixel for pixel); Esc closes it, a second Esc cancels the rename"
else
    fail "[1.5] Text fields: the field's menu: $(grep -E '^desktop: menu text field' "$T15_D1" | head -n 2 | tr '\n' ' ') $(grep -E '^(WSCREEN 3 |qmp_desktop)' <<< "$T15_O1" | tr '\n' ' ')"
fi
T15_PASTED=$(awk '/^Desktop: Console window: Paste: 21 characters typed \(not logged\)$/ { on = 1; next }
                  on && /^madire> echo / { exit } on && !/^[Ff]iles: / && /My notes/ { print }' "$T15_D1")
if f14_order "$T15_D1" "Desktop: Console window: Paste: 21 characters typed (not logged)" \
       "madire> echo \"/home/user/My notes\"" "\"/home/user/My notes\"" && [ -z "$T15_PASTED" ]; then
    pass "[1.5] The Console window (note 17): Ctrl+Shift+V types the text clipboard's first line into the line being edited (\"/home/user/My notes\", its quotes kept: the shell has no quoting yet), never Enter and never logged before Enter; Enter runs the line as typed"
else
    fail "[1.5] The Console window's Paste: $(grep -E '^(Desktop: Console window: Paste|madire> echo|"/home/user)' "$T15_D1" | head -n 3 | tr '\n' ' ') [logged early: $T15_PASTED]"
fi
T15_SEL=$(awk '$1 == "desktop:" && $2 == "console" && $3 == "sel" { s = $5 - $4 }
               /^Desktop: Console window: 25 cells selected$/ { print s; exit }' "$T15_D1")
if [ "$T15_SEL" = 25 ] &&
   grep -qE "^Desktop: text copied: [0-9]+ bytes \(the Console window\)$" "$T15_D1" && f14_ws 4 "$T15_O1"; then
    pass "[1.5] The Console window (note 17): a drag of 200 pixels selects 25 cells, shown in reversed colours (the screen from vga_shadow, pixel for pixel); Ctrl+Shift+C copies them into the text clipboard"
else
    fail "[1.5] The Console window's selection: $(grep -E '^(desktop: console sel |Desktop: (Console window: [0-9]+ cells|text copied))' "$T15_D1" | head -n 4 | tr '\n' ' ') $(grep -E '^(WSCREEN 4 |qmp_desktop)' <<< "$T15_O1" | tr '\n' ' ')"
fi
if f14_rorder "$T15_D1" "^desktop: menu Console window opened by the mouse at $T15_XY 264x125, greyed 0[01]0 ticked 000\$" \
       "^desktop: menu Console window: Select all chosen\$" "^desktop: console sel 0 2000\$" \
       "^Desktop: Console window: all 2000 cells selected\$" && f14_ws 5 "$T15_O1" && f14_ws 6 "$T15_O1"; then
    pass "[1.5] The Console window (note 17): a right press in the grid opens its menu (Copy Ctrl+Shift+C, Paste Ctrl+Shift+V, Select all: the screen pixel for pixel); Select all selects the 2000 cells (the screen pixel for pixel)"
else
    fail "[1.5] The Console window's menu: $(grep -E '^(desktop: menu Console window|desktop: console sel 0 2000|Desktop: Console window: all)' "$T15_D1" | head -n 4 | tr '\n' ' ') $(grep -E '^(WSCREEN [56] |qmp_desktop)' <<< "$T15_O1" | tr '\n' ' ')"
fi
if f14_order "$T15_D1" "madire> rmdir /home/user/Music" "rmdir: '/home/user/Music' is a system folder and can't be deleted." \
       "madire> mv /home/user/Videos /tmp/v" "mv: '/home/user/Videos' is a system folder and can't be moved." \
       "madire> rmdir /tmp" "rmdir: '/tmp' is a system folder and can't be deleted."; then
    pass "[1.5] Protected folders (note 17): the Console's rmdir and mv refuse the standard folders and /tmp with \"... is a system folder and can't be deleted.\" (moved)"
else
    fail "[1.5] Protected folders in the Console: $(grep -E "^(madire> (rmdir|mv) |rmdir: |mv: )" "$T15_D1" | head -n 6 | tr '\n' ' ')"
fi
if f14_rorder "$T15_D1" "^desktop: menu About window opened by the mouse at $T15_XY 264x44, greyed 0 ticked 0\$" \
       "^desktop: menu About window: Copy chosen\$" "^Desktop: text copied: [0-9]+ bytes \(the About window\)\$" &&
   f14_ws 7 "$T15_O1" && f14_health "$T15_D1" "$T15_O1"; then
    pass "[1.5] The About window (note 17): a right press opens its menu (Copy: the screen pixel for pixel), which copies its values; boot T1's window and menu lines equal the model's, every packet exact, no panic"
else
    fail "[1.5] The About window's Copy or boot T1's lines: $(grep -E '^(desktop: menu About window|Desktop: text copied: .* About)' "$T15_D1" | tr '\n' ' ') $(grep -E '^(WSCREEN 7 |EVENTS|MENUS|PACKETS|qmp_desktop)' <<< "$T15_O1" | tr '\n' ' ')"
fi
DT_OUT=""
if [ -n "$DT_ISO" ]; then
    DT_UNTIL="" desktop_boot "$T15_D2" "$DT_ISO" 1024x768 ready rel:-1000,-1000 \
        "type:x" "type:echo hello world > $T15_DOC/n.txt{ret}{wait:1}" to:min@Console click \
        "kseq:meta_l:down,e,meta_l:up" "wait:Files: read /home/user: 6 entries in 1 holds of at most 16, 6 shown" fsync \
        to:fitem@1 dclick "wait:Files: read $T15_DOC: 1 entries in 1 holds of at most 16, 1 shown" fsync \
        to:fitem@0 dclick vopen:n.txt fsync \
        "to:body@Text Viewer" rel:16,0 press rel:0,100 release fsync wshot \
        "kseq:ctrl:down,c,ctrl:up" "wait:Desktop: text copied: 10 bytes (the Text Viewer)" \
        rpress rrelease fmenu:mouse fsync wshot "to:row@Select all" click "wait:Text Viewer: all 12 bytes selected" \
        fsync wshot "to:close@Text Viewer" click fsync \
        to:fpath@0 click "wait:Files: read /home/user: 6 entries in 1 holds of at most 16, 6 shown" fsync \
        to:fitem@1 press to:fplace@7 fsync release "wait:Files: drop refused (protected): nothing changed" fsync \
        "kseq:ctrl:down" to:fitem@1 press to:fplace@1 fsync release \
        "wait:Files: 1 item dropped into /home/user/Desktop (copy)" rel:6,0 rel:-6,0 "kseq:ctrl:up" \
        "wait:Files: dropped 1 items into /home/user/Desktop (copy)" fsync \
        to:fpath@0 rpress rrelease fmenu:mouse "to:row@Copy address" click "wait:$T15_P 10 bytes in the text clipboard" \
        fsync to:fplace@2 rpress rrelease fmenu:mouse "to:row@Copy as path" click \
        "wait:$T15_P 20 bytes in the text clipboard" fsync \
        to:fplace@8 click "wait:Files: This PC: 2 storage areas" fsync \
        to:fcard@0 rpress rrelease fmenu:mouse "to:row@Copy as path" click "wait:$T15_P 1 bytes in the text clipboard" \
        fsync to:min@Files click fsync to:dicon@1 click fsync \
        "kseq:ctrl:down,shift:down,c,shift:up,ctrl:up" "wait:$T15_P 28 bytes in the text clipboard" \
        --viewerfile "$T15_W/n.txt"
else : > "$T15_D2"; fi
T15_O2=$DT_OUT
grep -E "^(Files: |Text Viewer: |Desktop: text|desktop: menu [^:]* opened |viewer: state .*sel=|files: drag over )" "$T15_D2" |
    grep -vE '^Files: read /home/user: ' | head -n 50 | sed 's/^/      /'
grep -E "^(WSCREEN|EVENTS|MENUS|PACKETS|qmp_desktop)" <<< "$T15_O2" | sed 's/^/      T2: /'
if f14_order "$T15_D2" "Text Viewer: 10 bytes selected (from 2)" "Desktop: text copied: 10 bytes (the Text Viewer)" &&
   grep -qE "^viewer: state top=0 cut=0 sb=0 len=12 reading=0 sel=2,12$" "$T15_D2" && f14_ws 1 "$T15_O2"; then
    pass "[1.5] The Text Viewer (note 17): a drag from its first line's third column down below the text selects bytes 2 to 12 (their columns on accent: the screen pixel for pixel); Ctrl+C copies the 10 bytes as shown"
else
    fail "[1.5] The Text Viewer's selection: $(grep -E '^(Text Viewer: [0-9]+ bytes|Desktop: text copied|viewer: state .*sel=)' "$T15_D2" | head -n 3 | tr '\n' ' ') $(grep -E '^(WSCREEN 1 |qmp_desktop)' <<< "$T15_O2" | tr '\n' ' ')"
fi
if f14_rorder "$T15_D2" "^desktop: menu Text Viewer opened by the mouse at $T15_XY 264x89, greyed 00 ticked 00\$" \
       "^desktop: menu Text Viewer: Select all chosen\$" "^Text Viewer: all 12 bytes selected\$" &&
   f14_ws 2 "$T15_O2" && f14_ws 3 "$T15_O2"; then
    pass "[1.5] The Text Viewer (note 17): a right press on the text opens its menu (Copy Ctrl+C, Select all Ctrl+A: the screen pixel for pixel); Select all selects the 12 bytes (the screen pixel for pixel)"
else
    fail "[1.5] The Text Viewer's menu: $(grep -E '^(desktop: menu Text Viewer|Text Viewer: all)' "$T15_D2" | head -n 3 | tr '\n' ' ') $(grep -E '^(WSCREEN [23] |qmp_desktop)' <<< "$T15_O2" | tr '\n' ' ')"
fi
if f14_order "$T15_D2" "files: drag over Trash no (protected)" "Files: drop refused (protected): nothing changed" \
       "Files: Documents is a system folder and can't be moved." "Files: 1 item dropped into /home/user/Desktop (copy)" \
       "Files: dropped 1 items into /home/user/Desktop (copy)" && grep -qE "^desktop: pointer no-drop at " "$T15_D2" &&
   ! grep -qE "^Files: 1 item dropped on the Trash" "$T15_D2"; then
    pass "[1.5] Protected folders (note 17): Documents dragged onto the Trash place is refused (the not-allowed pointer, \"files: drag over Trash no (protected)\", the message); Ctrl held, it is copied onto Desktop"
else
    fail "[1.5] Protected folders: the drags of Documents: $(grep -E '^(files: drag over |Files: (drop refused|Documents is|1 item dropped|dropped))' "$T15_D2" | head -n 6 | tr '\n' ' ')"
fi
if f14_rorder "$T15_D2" "^desktop: menu path bar folder shown opened by the mouse at $T15_XY 264x89, greyed 00 ticked 00\$" \
       "^desktop: menu path bar folder shown: Copy address chosen\$" "^$T15_P 10 bytes in the text clipboard\$" \
       "^desktop: menu location opened by the mouse at $T15_XY 264x125, greyed 000 ticked 000\$" \
       "^desktop: menu location: Copy as path chosen\$" "^$T15_P 20 bytes in the text clipboard\$" \
       "^desktop: menu This PC card opened by the mouse at $T15_XY 264x125, greyed 000 ticked 000\$" \
       "^desktop: menu This PC card: Copy as path chosen\$" "^$T15_P 1 bytes in the text clipboard\$"; then
    pass "[1.5] Copy as path (note 17): the path bar's Copy address (Home: /home/user, 10 bytes), a sidebar place's Copy as path (Documents, 20 bytes) and the memory card's (its mount point /, 1 byte)"
else
    fail "[1.5] Copy address and Copy as path in the menus: $(grep -E "^(desktop: menu (path bar|location|This PC card)|Files: Copy as path)" "$T15_D2" | tr '\n' ' ')"
fi
if grep -qxF "$T15_P 28 bytes in the text clipboard" "$T15_D2" && f14_health "$T15_D2" "$T15_O2"; then
    pass "[1.5] Copy as path (note 17): Ctrl+Shift+C on a desktop icon copies its path (/home/user/Desktop/Documents, 28 bytes); boot T2's window and menu lines equal the model's, every packet exact, no panic"
else
    fail "[1.5] Copy as path on the desktop or boot T2's lines: $(grep -E '^Files: Copy as path' "$T15_D2" | tail -n 1) $(grep -E '^(EVENTS|MENUS|PACKETS|qmp_desktop)' <<< "$T15_O2" | tr '\n' ' ')"
fi
echo "      [1.5] the text clipboard, Copy as path and the protected folders (part 6): $(( $(date +%s) - T15_T0 )) s (report only)"

section "[1.5] The M panel and pinning: Live boots P1 and P2, Disk-mode boots D1 and D2 (test=desktop, 1024x768x32; stage 15e)"
# docs/plans/1.5.md, note (17)(d), with the owner's decisions of
# 2026-12-05 and 2026-12-07 (the boots in part 6; an app tile's menu Open
# alone; a pinned tile's Open, Copy as path, Unpin from M panel; a gone pin
# dropped and the file saved at once; a tile's menu over the panel; the
# panel 640 dp wide, 720 dp tall or as tall as fits: 640x712 at (8, 8)
# here, under the heading "Pinned" its tiles 96x88 from (32, 112), 6 a
# row, 5 rows (30 tiles) a page, Power... at (496, 676)).
# Each screen against tests/desktop_ref.py (the panel's pins from the
# kernel's "files: pins" lines). Every value below was worked out from the
# rules: a pins file holds each path and a line feed (/home/user/Desktop/
# Work 23 bytes, note.txt's 27, Documents' 20, data.bin's 27, old.txt's
# 26, Music's 16).
# P1 (Live): the apps alone (no pins file); Work and note.txt pinned from
# their desktop icons' menus, then Work's menu shows Unpin from M panel;
# Documents pinned from Files; the panel with the three pins; note.txt's
# tile menu over the panel, Esc back to the panel (note.txt still
# selected), its Copy as path (both close); Work's tile opens Files there;
# note.txt's opens the Text Viewer; by the keyboard: the Super key, Right
# three times, the Menu key on Work (its menu at the tile's centre), Esc
# (back, Work selected), Shift+F10, Down, Down, Enter: Unpin from M panel,
# the panel stays with note.txt (the next tile) selected.
# P2 (Live): data.bin and old.txt pinned; old.txt removed in the Console
# (rm -y: no question);
# the panel drops its pin when it opens (the file saved at once); data.bin's
# tile opens Files' info panel in the Desktop folder (never run).
# D1 (Disk mode, a marked disk whose pins file names /tmp/x): the file
# refused whole, the apps alone; Documents and Music pinned from Files;
# Shut down; the disk read with debugfs (the pins file, no pins.new) and
# e2fsck -fn. D2 (the same filesystem, its pins file with D1's two lines
# first and 26 folder pins appended with debugfs, so 31 tiles take 2
# pages): the 28 pins read at the start (D1's first), the panel on page 1
# of 2 with its dots; PgDn shows page 2 ("page 2 of 2" waited for); the
# first page's dot shows page 1; the Super key opens on page 1 (Files
# selected), Up selects Power..., Up again the last tile on page 2; (1.5
# stage 16b, B4) the panel opened again by the mouse, over its first
# page's dot the wheel's notch +1 shows page 2, -1 page 1 (qmp_desktop's
# wheel step: the packet checked, the model pages the panel). The
# save message once a boot on a read-only /home has
# no QEMU boot (the owner's decision: none is added for it): the unit
# suite test_ui_fileswire proves it.
E15_T0=$(date +%s)
E15_D=/home/user/Desktop
E15_DOC=/home/user/Documents
E15_P1=$OUT/serial-panel15e-p1.log
E15_P2=$OUT/serial-panel15e-p2.log
E15_D1=$OUT/serial-panel15e-d1.log
E15_D2=$OUT/serial-panel15e-d2.log
E15_W=$OUT/panel15e
E15_XY='\(-?[0-9]+, -?[0-9]+\)'
E15_PANEL='at \(8, 8\) 640x712'
E15_SAVED="M panel: the pins file saved"
rm -rf "${E15_W:?}" && mkdir -p "$E15_W"
printf 'hello\n' > "$E15_W/note.txt"
e15_read() { printf 'Files: desktop: %s read: %s items (%s shown), the Trash empty' "$E15_D" "$1" "$1"; }
E15_SET1="type:mkdir $E15_D/Work{ret}{wait:1}echo hello > $E15_D/note.txt{ret}{wait:1}"
desktop_iso "panel15e" "test=desktop livehome desktoplog mouselog" ""
DT_OUT=""
if [ -n "$DT_ISO" ]; then
    DT_UNTIL="" desktop_boot "$E15_P1" "$DT_ISO" 1024x768 ready rel:-1000,-1000 "type:x" "$E15_SET1" \
        to:min@Console click "wait:$(e15_read 2)" fsync \
        to:m click fsync wshot "kseq:esc" fsync \
        to:dicon@1 rpress rrelease fmenu:mouse "to:row@Pin to M panel" click "wait:$E15_SAVED (pinned): 1 pins, 24 bytes" \
        to:dicon@2 rpress rrelease fmenu:mouse "to:row@Pin to M panel" click "wait:$E15_SAVED (pinned): 2 pins, 52 bytes" \
        to:dicon@1 rpress rrelease fmenu:mouse fsync wshot "kseq:esc" fsync \
        "kseq:meta_l:down,e,meta_l:up" "wait:Files: read /home/user: 7 entries in 1 holds of at most 16, 6 shown" fsync \
        to:fitem@1 click fsync rpress rrelease fmenu:mouse "to:row@Pin to M panel" click \
        "wait:$E15_SAVED (pinned): 3 pins, 73 bytes" fsync to:close@Files click fsync \
        to:m click fsync wshot \
        "to:row@note.txt" rpress rrelease fsync wshot "kseq:esc" fsync wshot \
        rpress rrelease "to:row@Copy as path" click "wait:Files: Copy as path: 1 path, 27 bytes in the text clipboard" \
        to:m click "to:row@Work" click "wait:M panel: '$E15_D/Work' opened" fopen \
        "wait:Files: read $E15_D/Work: 0 entries in 1 holds of at most 16, 0 shown" fsync to:close@Files click fsync \
        to:m click "to:row@note.txt" click vopen:note.txt fsync wshot "to:close@Text Viewer" click fsync \
        "kseq:meta_l" "kseq:right,right,right" "kseq:compose" fsync wshot "kseq:esc" \
        "kseq:shift:down,f10,shift:up" "kseq:down,down,ret" fsync wshot \
        "kseq:esc" fsync --viewerfile "$E15_W/note.txt"
else : > "$E15_P1"; fi
E15_O1=$DT_OUT
grep -E "^(M panel: |files: pins? |desktop: menu (M |Desktop item|Files item)[^:]*( opened| closed| shown again|: [^:]* chosen)|Files: Copy as path|Text Viewer: opened)" "$E15_P1" |
    head -n 70 | sed 's/^/      /'
grep -E "^(WSCREEN|EVENTS|MENUS|PACKETS|qmp_desktop)" <<< "$E15_O1" | sed 's/^/      P1: /'
if grep -qxF "M panel: no pins file (the apps alone)" "$E15_P1" &&
   f14_rorder "$E15_P1" "^files: pins 0\$" "^desktop: menu M panel opened by the mouse $E15_PANEL, 3 tiles\$" &&
   f14_ws 1 "$E15_O1"; then
    pass "[1.5] M panel (note 17): in Live mode no pins file: the M panel shows the apps alone (Files, Console, About and Power..., 640x712 at (8, 8): the screen pixel for pixel)"
else
    fail "[1.5] M panel: the apps alone: $(grep -E '^(M panel: |desktop: menu M panel opened)' "$E15_P1" | head -n 2 | tr '\n' ' ') $(grep -E '^(WSCREEN 1 |qmp_desktop)' <<< "$E15_O1" | tr '\n' ' ')"
fi
if f14_order "$E15_P1" "desktop: menu Desktop item: Pin to M panel chosen" \
       "M panel: Pin to M panel: 1 of 1 items pinned (the desktop), 1 pins now" "$E15_SAVED (pinned): 1 pins, 24 bytes" \
       "M panel: Pin to M panel: 1 of 1 items pinned (the desktop), 2 pins now" "$E15_SAVED (pinned): 2 pins, 52 bytes"; then
    pass "[1.5] M panel (note 17): Pin to M panel in a desktop icon's menu pins Work, then note.txt; each time the pins file is written whole (24, then 52 bytes)"
else
    fail "[1.5] M panel: pinning from the desktop: $(grep -E '^(M panel: |desktop: menu Desktop item: )' "$E15_P1" | head -n 6 | tr '\n' ' ')"
fi
# 1.5 stage 15f (CHANGED): 264x368 -> 264x404, 9 -> 10 bits (Pin to taskbar, row 9).
if grep -qE "^desktop: menu Desktop item opened by the mouse at $E15_XY 264x404, greyed 0000100000 ticked 0000000000 alt 0000000010\$" "$E15_P1" &&
   f14_ws 2 "$E15_O1"; then
    pass "[1.5] M panel (note 17): a pinned item's menu shows Unpin from M panel in the Pin row (alt bit 8 logged; the screen pixel for pixel)"
else
    fail "[1.5] M panel: the Unpin row: $(grep -E '^desktop: menu Desktop item opened' "$E15_P1" | tail -n 1) $(grep -E '^(WSCREEN 2 |qmp_desktop)' <<< "$E15_O1" | tr '\n' ' ')"
fi
if grep -qE "^desktop: menu Files item opened by the mouse at $E15_XY 264x404, greyed 0100111000 ticked 0000000000\$" "$E15_P1" &&
   f14_order "$E15_P1" "desktop: menu Files item: Pin to M panel chosen" \
       "M panel: Pin to M panel: 1 of 1 items pinned (Files), 3 pins now" "$E15_SAVED (pinned): 3 pins, 73 bytes" \
       "files: status 0 Pinned to the M panel."; then
    pass "[1.5] M panel (note 17): Pin to M panel in a Files item's menu pins Documents (a protected folder may be pinned; Files says \"Pinned to the M panel.\"); the file 73 bytes"
else
    fail "[1.5] M panel: pinning from Files: $(grep -E '^(M panel: Pin|desktop: menu Files item|files: status 0 Pinned)' "$E15_P1" | head -n 4 | tr '\n' ' ')"
fi
if f14_rorder "$E15_P1" "^files: pins 3\$" "^files: pin 0 D $E15_D/Work\$" "^files: pin 1 F $E15_D/note\\.txt\$" \
       "^files: pin 2 D $E15_DOC\$" "^desktop: menu M panel opened by the mouse $E15_PANEL, 6 tiles\$" && f14_ws 3 "$E15_O1"; then
    pass "[1.5] M panel (note 17): the panel shows the apps, then the pins in the order pinned (Work's folder, note.txt's text file, Documents' emblem: the screen pixel for pixel)"
else
    fail "[1.5] M panel: the pins on the panel: $(grep -E '^(files: pins? |desktop: menu M panel opened)' "$E15_P1" | tail -n 5 | tr '\n' ' ') $(grep -E '^(WSCREEN 3 |qmp_desktop)' <<< "$E15_O1" | tr '\n' ' ')"
fi
# 1.5 stage 15f (CHANGED): the pinned tile's menu gains Pin to taskbar (264x125 -> 264x161, 3 -> 4 bits).
if f14_rorder "$E15_P1" "^desktop: menu M pinned tile opened by the mouse at $E15_XY 264x161, greyed 0000 ticked 0000\$" \
       "^desktop: menu M pinned tile closed \\(Esc\\)\$" "^desktop: menu M panel shown again $E15_PANEL, 6 tiles, note\\.txt selected\$" &&
   ! awk '/^desktop: menu M pinned tile opened by the mouse/ { on = 1 } on { print } on && /^desktop: menu M panel shown again/ { exit }' \
       "$E15_P1" | grep -qE "^desktop: menu M panel closed" && f14_ws 4 "$E15_O1" && f14_ws 5 "$E15_O1"; then
    pass "[1.5] M panel (note 17): a right press on a pinned tile opens its menu over the panel (Open, Copy as path, Unpin from M panel, Pin to taskbar; the panel stays: the screen pixel for pixel); Esc closes the menu alone, the panel shown again with the tile selected (pixel for pixel)"
else
    fail "[1.5] M panel: the tile's menu and Esc: $(grep -E '^desktop: menu M (pinned tile|panel) (opened|closed|shown)' "$E15_P1" | head -n 4 | tr '\n' ' ') $(grep -E '^(WSCREEN [45] |qmp_desktop)' <<< "$E15_O1" | tr '\n' ' ')"
fi
if f14_order "$E15_P1" "desktop: menu M pinned tile: Copy as path chosen" "desktop: menu M pinned tile closed (a row chosen)" \
       "desktop: menu M panel closed (a row chosen)" "Files: Copy as path: 1 path, 27 bytes in the text clipboard"; then
    pass "[1.5] M panel (note 17): a pinned tile's Copy as path copies its path (/home/user/Desktop/note.txt, 27 bytes) and closes the menu and the panel"
else
    fail "[1.5] M panel: a tile's Copy as path: $(grep -E '^(desktop: menu M pinned tile: |Files: Copy as path)' "$E15_P1" | head -n 3 | tr '\n' ' ')"
fi
if f14_order "$E15_P1" "desktop: menu M panel: Work chosen" "M panel: '$E15_D/Work' opened" \
       "Files: read $E15_D/Work: 0 entries in 1 holds of at most 16, 0 shown" "desktop: menu M panel: note.txt chosen" \
       "M panel: '$E15_D/note.txt' opened" && grep -qE "^Text Viewer: opened at $E15_D/note\\.txt: " "$E15_P1" &&
   f14_ws 6 "$E15_O1"; then
    pass "[1.5] M panel (note 17): a pinned folder's tile opens it in Files; a pinned text file's opens it in the Text Viewer (the screen pixel for pixel)"
else
    fail "[1.5] M panel: opening pins: $(grep -E "^(M panel: '|Text Viewer: opened|desktop: menu M panel: .* chosen)" "$E15_P1" | head -n 4 | tr '\n' ' ') $(grep -E '^(WSCREEN 6 |qmp_desktop)' <<< "$E15_O1" | tr '\n' ' ')"
fi
if [ "$(grep -cE '^desktop: menu M pinned tile opened by the keyboard at \(368, 156\) 264x161, greyed 0000 ticked 0000, Open selected$' "$E15_P1")" -eq 2 ] &&
   f14_order "$E15_P1" "desktop: menu M panel shown again at (8, 8) 640x712, 6 tiles, Work selected" \
       "desktop: menu M pinned tile: Unpin from M panel chosen" "M panel: '$E15_D/Work' unpinned (its tile's menu)" \
       "$E15_SAVED (unpinned): 2 pins, 49 bytes" "desktop: menu M panel shown again at (8, 8) 640x712, 5 tiles, note.txt selected" &&
   f14_ws 7 "$E15_O1" && f14_ws 8 "$E15_O1"; then
    pass "[1.5] M panel (note 17): by the keyboard the Menu key, then Shift+F10, open the selected tile's menu at its centre (Open selected: the screen pixel for pixel); Esc returns to the panel; Unpin from M panel removes the tile and keeps the panel open, the next tile selected (pixel for pixel)"
else
    fail "[1.5] M panel: the keyboard and Unpin: $(grep -E '^(desktop: menu M (pinned tile opened by the keyboard|panel shown again|pinned tile: Unpin)|M panel: .*unpinned)' "$E15_P1" | head -n 6 | tr '\n' ' ') $(grep -E '^(WSCREEN [78] |qmp_desktop)' <<< "$E15_O1" | tr '\n' ' ')"
fi
if f14_health "$E15_P1" "$E15_O1"; then
    pass "[1.5] M panel (note 17): boot P1's window and menu lines (the panel's tiles, its tiles' menus, shown again) equal the model's, every packet exact, no panic"
else
    fail "[1.5] M panel: boot P1's lines: $(grep -E '^(EVENTS|MENUS|PACKETS|qmp_desktop)' <<< "$E15_O1" | tr '\n' ' ')"
fi
E15_SET2="type:echo data > $E15_D/data.bin{ret}{wait:1}echo old > $E15_D/old.txt{ret}{wait:1}"
DT_OUT=""
if [ -n "$DT_ISO" ]; then
    DT_UNTIL="" desktop_boot "$E15_P2" "$DT_ISO" 1024x768 ready rel:-1000,-1000 "type:x" "$E15_SET2" \
        to:min@Console click "wait:$(e15_read 2)" fsync \
        to:dicon@1 rpress rrelease fmenu:mouse "to:row@Pin to M panel" click "wait:$E15_SAVED (pinned): 1 pins, 28 bytes" \
        to:dicon@2 rpress rrelease fmenu:mouse "to:row@Pin to M panel" click "wait:$E15_SAVED (pinned): 2 pins, 55 bytes" \
        to:task@Console click "type:rm -y $E15_D/old.txt{ret}{wait:1}" to:min@Console click "wait:$(e15_read 1)" fsync \
        to:m click "wait:M panel: a pin's item is gone: '$E15_D/old.txt' dropped" fsync wshot \
        "to:row@data.bin" click "wait:M panel: '$E15_D/data.bin' opened" fopen \
        "wait:Files: read $E15_D: 1 entries in 1 holds of at most 16, 1 shown" fsync wshot
else : > "$E15_P2"; fi
E15_O2=$DT_OUT
grep -E "^(M panel: |files: pins? |files: panel |desktop: menu M panel (opened|closed)|Text Viewer: opened)" "$E15_P2" | head -n 30 | sed 's/^/      /'
grep -E "^(WSCREEN|EVENTS|MENUS|PACKETS|qmp_desktop)" <<< "$E15_O2" | sed 's/^/      P2: /'
if f14_order "$E15_P2" "$E15_SAVED (pinned): 2 pins, 55 bytes" "M panel: a pin's item is gone: '$E15_D/old.txt' dropped" \
       "$E15_SAVED (pins whose item is gone dropped): 1 pins, 28 bytes" \
       "desktop: menu M panel opened by the mouse at (8, 8) 640x712, 4 tiles" && f14_ws 1 "$E15_O2"; then
    pass "[1.5] M panel (note 17): a pin whose file was removed is dropped when the panel opens, and the pins file is saved again at once (no dead tile: the screen pixel for pixel)"
else
    fail "[1.5] M panel: the gone pin: $(grep -E "^(M panel: |desktop: menu M panel opened)" "$E15_P2" | head -n 6 | tr '\n' ' ') $(grep -E '^(WSCREEN 1 |qmp_desktop)' <<< "$E15_O2" | tr '\n' ' ')"
fi
if f14_order "$E15_P2" "M panel: '$E15_D/data.bin' opened" "Files: read $E15_D: 1 entries in 1 holds of at most 16, 1 shown" &&
   grep -qE "^files: panel F 5 -?[0-9]+ " "$E15_P2" && ! grep -qE "^(Text Viewer: opened|exec|program)" "$E15_P2" &&
   f14_ws 2 "$E15_O2" && f14_health "$E15_P2" "$E15_O2"; then
    pass "[1.5] M panel (note 17): a pinned file that is not text opens as Files' info panel in its folder, never run (the screen pixel for pixel); boot P2's lines equal the model's, every packet exact, no panic"
else
    fail "[1.5] M panel: a pinned other file: $(grep -E "^(M panel: '|files: panel )" "$E15_P2" | head -n 2 | tr '\n' ' ') $(grep -E '^(WSCREEN 2 |EVENTS|MENUS|PACKETS|qmp_desktop)' <<< "$E15_O2" | tr '\n' ' ')"
fi
# D1 and D2: Disk mode; the pins file on the disk names /tmp/x (outside
# /home/user); /home/user/Pins holds the 26 folders D2's pins add.
mkdir -p "$E15_W/tree/user/.config/madire"
for d in Desktop Documents Downloads Pictures Music Videos; do mkdir -p "$E15_W/tree/user/$d"; done
for i in $(seq -w 1 26); do mkdir -p "$E15_W/tree/user/Pins/P$i"; done
printf '/home/user/Documents\n/tmp/x\n' > "$E15_W/tree/user/.config/madire/pins"
E15_DOK=1
disk_mkfs "$E15_W/fs.img" 24576 1024 256 256 "$E15_W/tree" > "$E15_W/mkfs.txt" 2>&1 &&
    disk_image mbr "$E15_W/fs.img" "$E15_W/disk.img" > /dev/null 2>&1 || E15_DOK=0
DT_OUT=""; DT_EXITED=no
if [ -n "${F14_DISO:-}" ] && [ "$E15_DOK" -eq 1 ]; then
    DT_DISK="$E15_W/disk.img" desktop_boot_end "$E15_D1" "$F14_DISO" 1024x768 ready rel:-1000,-1000 \
        "wait:M panel: the pins file was refused (a path outside /home/user): the apps alone" \
        to:m click fsync wshot "kseq:esc" fsync \
        "kseq:meta_l:down,e,meta_l:up" "wait:Files: read /home/user: 8 entries in 1 holds of at most 16, 7 shown" fsync \
        to:fitem@1 click fsync rpress rrelease fmenu:mouse "to:row@Pin to M panel" click \
        "wait:$E15_SAVED (pinned): 1 pins, 21 bytes" fsync \
        to:fitem@3 click fsync rpress rrelease fmenu:mouse "to:row@Pin to M panel" click \
        "wait:$E15_SAVED (pinned): 2 pins, 38 bytes" fsync to:close@Files click fsync \
        to:m click "to:row@Power..." click "to:btn@Shut down" click "wait:Power: shutting down (Disk mode)"
else : > "$E15_D1"; fi
E15_OD1=$DT_OUT
grep -E "^(M panel: |files: pins? |desktop: menu M panel opened|Power: |ext2: save before power-off)" "$E15_D1" | head -n 20 | sed 's/^/      /'
grep -E "^(WSCREEN|EVENTS|MENUS|PACKETS|qmp_desktop)" <<< "$E15_OD1" | sed 's/^/      D1: /'
E15_PART=$E15_W/part.img
disk_image extract "$E15_W/disk.img" "$E15_PART" > /dev/null 2>&1 || E15_DOK=0
E15_ONDISK=$(disk_debugfs "$E15_PART" "cat /user/.config/madire/pins" 2>/dev/null | tr '\n' '|')
E15_NEW=$(disk_debugfs "$E15_PART" "ls -p /user/.config/madire" 2>/dev/null | grep -c '/pins\.new/')
E15_FSCK=$(disk_fsck "$E15_PART"); E15_FRC=$?
echo "      D1 on disk: pins [$E15_ONDISK] pins.new entries $E15_NEW; e2fsck -fn exit $E15_FRC"
if [ "$E15_DOK" -eq 1 ] && grep -qxF "M panel: the pins file was refused (a path outside /home/user): the apps alone" "$E15_D1" &&
   f14_rorder "$E15_D1" "^files: pins 0\$" "^desktop: menu M panel opened by the mouse $E15_PANEL, 3 tiles\$" &&
   f14_ws 1 "$E15_OD1"; then
    pass "[1.5] M panel (note 17): in Disk mode a pins file with a path outside /home/user is refused whole (logged): the panel shows the apps alone (the screen pixel for pixel)"
else
    fail "[1.5] M panel: the refused pins file: $(grep -E '^(M panel: |desktop: menu M panel opened)' "$E15_D1" | head -n 2 | tr '\n' ' ') $(grep -E '^(WSCREEN 1 |qmp_desktop)' <<< "$E15_OD1" | tr '\n' ' ')"
fi
if [ "$E15_DOK" -eq 1 ] && f14_order "$E15_D1" "$E15_SAVED (pinned): 1 pins, 21 bytes" "$E15_SAVED (pinned): 2 pins, 38 bytes" \
       "Power: shutting down (Disk mode)" &&
   [ "$E15_ONDISK" = "/home/user/Documents|/home/user/Music|" ] && [ "$E15_NEW" -eq 0 ] && [ "$E15_FRC" -eq 0 ]; then
    pass "[1.5] M panel (note 17): in Disk mode Documents and Music pinned from Files are saved on the disk (its pins file reads them, one path a line, no pins.new left; e2fsck -fn clean after Shut down)"
else
    fail "[1.5] M panel: the pins on the disk: [$E15_ONDISK] pins.new $E15_NEW, e2fsck $E15_FRC; $(grep -E "^($E15_SAVED|Power: )" "$E15_D1" | tr '\n' ' ')"
fi
# D2's disk: D1's filesystem, its pins file with 26 folder pins appended
# (debugfs -w, on this test image only), as a new MBR disk.
E15_P2IMG=$E15_W/part2.img
E15_PINS=$E15_W/pins-d2
{ disk_debugfs "$E15_PART" "cat /user/.config/madire/pins"; for i in $(seq -w 1 26); do echo "/home/user/Pins/P$i"; done; } \
    > "$E15_PINS" 2>/dev/null
printf 'cd /user/.config/madire\nrm pins\nwrite %s pins\n' "$E15_PINS" > "$E15_W/d2.cmd"
cp "$E15_PART" "$E15_P2IMG" 2>/dev/null &&
    (PATH=$PATH:/usr/sbin:/sbin; LC_ALL=C debugfs -w -f "$E15_W/d2.cmd" "$E15_P2IMG" > "$E15_W/d2-debugfs.txt" 2>&1) &&
    disk_image mbr "$E15_P2IMG" "$E15_W/disk2.img" > /dev/null 2>&1 || E15_DOK=0
echo "      D2's pins file: $(wc -l < "$E15_PINS") lines, the first two: $(head -n 2 "$E15_PINS" | tr '\n' '|')"
DT_OUT=""
if [ -n "${F14_DISO:-}" ] && [ "$E15_DOK" -eq 1 ]; then
    DT_DISK="$E15_W/disk2.img" DT_UNTIL="" desktop_boot "$E15_D2" "$F14_DISO" 1024x768 ready rel:-1000,-1000 \
        "wait:M panel: 28 pins read from /home/user/.config/madire/pins" to:m click fsync wshot \
        "kseq:pgdn" "wait:desktop: menu M panel page 2 of 2" fsync wshot \
        to:pdot@0 click "wait:desktop: menu M panel page 1 of 2" fsync "kseq:esc" fsync \
        "kseq:meta_l" "kseq:up" "kseq:up" "wait:desktop: menu M panel: P26 selected (the keyboard)" fsync wshot \
        "kseq:esc" fsync to:m click fsync to:pdot@0 \
        "wheel:1" "wait:desktop: menu M panel page 2 of 2" fsync wshot \
        "wheel:-1" "wait:desktop: menu M panel page 1 of 2" fsync wshot "kseq:esc" fsync
else : > "$E15_D2"; fi
E15_OD2=$DT_OUT
grep -E "^(M panel: |desktop: menu M panel (opened|page|closed)|desktop: wheel )" "$E15_D2" | head -n 24 | sed 's/^/      /'
# 1.5 stage 16b (B4): the pages check counts the page lines before the
# first wheel line (the wheel check below has its own two).
E15_PAGES=$(awk '/^desktop: wheel / { exit } /^desktop: menu M panel page / { n++ } END { print n + 0 }' "$E15_D2")
grep -E "^(WSCREEN|EVENTS|MENUS|PACKETS|qmp_desktop)" <<< "$E15_OD2" | sed 's/^/      D2: /'
if grep -qxF "M panel: 28 pins read from /home/user/.config/madire/pins" "$E15_D2" &&
   f14_rorder "$E15_D2" "^files: pin 0 D $E15_DOC\$" "^files: pin 1 D /home/user/Music\$" "^files: pin 27 D /home/user/Pins/P26\$" \
       "^desktop: menu M panel opened by the mouse $E15_PANEL, 31 tiles\$" && f14_ws 1 "$E15_OD2"; then
    pass "[1.5] M panel (note 17): at the next Disk-mode start the pins are read from the disk (D1's Documents and Music first, then the 26 added) and the panel shows its first page: 30 tiles, the page dots (the screen pixel for pixel)"
else
    fail "[1.5] M panel: the pins after the restart: $(grep -E '^(M panel: |desktop: menu M panel opened)' "$E15_D2" | head -n 2 | tr '\n' ' ') $(grep -E '^(WSCREEN 1 |qmp_desktop)' <<< "$E15_OD2" | tr '\n' ' ')"
fi
if f14_order "$E15_D2" "desktop: menu M panel page 2 of 2" "desktop: menu M panel page 1 of 2" \
       "desktop: menu M panel opened by the Super key at (8, 8) 640x712, 31 tiles, Files selected" \
       "desktop: menu M panel: Power... selected (the keyboard)" "desktop: menu M panel page 2 of 2" \
       "desktop: menu M panel: P26 selected (the keyboard)" &&
   [ "$E15_PAGES" -eq 3 ] && f14_ws 2 "$E15_OD2" && f14_ws 3 "$E15_OD2"; then
    pass "[1.5] M panel (note 17; pages, the owner's decision): PgDn shows page 2 of 2 (one tile, no tile cut: the screen pixel for pixel); a click on the first page's dot shows page 1; the Super key opens page 1 with Files selected; Up selects Power..., Up again the last tile, crossing to page 2 (pixel for pixel); each change of page logged"
else
    fail "[1.5] M panel: the pages: $(grep -E '^desktop: menu M panel (page|opened by the Windows)' "$E15_D2" | head -n 5 | tr '\n' ' ') $(grep -E '^(WSCREEN [23] |qmp_desktop)' <<< "$E15_OD2" | tr '\n' ' ')"
fi
if f14_order "$E15_D2" "desktop: wheel +1 over the M panel" "desktop: menu M panel page 2 of 2" \
       "desktop: wheel -1 over the M panel" "desktop: menu M panel page 1 of 2" &&
   [ "$(grep -c '^desktop: wheel ' "$E15_D2")" -eq 2 ] && f14_ws 4 "$E15_OD2" && f14_ws 5 "$E15_OD2"; then
    pass "[1.5] M panel (note 17; pages): over the open panel the wheel turns the page: a notch +1 shows page 2 of 2, a notch -1 page 1 of 2 ('desktop: wheel +1 over the M panel', 'desktop: wheel -1 over the M panel', each change of page logged); both screens pixel for pixel"
else
    fail "[1.5] M panel: the wheel: $(grep -E '^desktop: (wheel |menu M panel page )' "$E15_D2" | tail -n 4 | tr '\n' ' ') $(grep -E '^(WSCREEN [45] |qmp_desktop)' <<< "$E15_OD2" | tr '\n' ' ')"
fi
if f14_health "$E15_D1" "$E15_OD1" && f14_health "$E15_D2" "$E15_OD2"; then
    pass "[1.5] M panel (note 17): boots D1's and D2's window and menu lines equal the model's, every packet exact, no panic"
else
    fail "[1.5] M panel: boots D1 and D2's lines: $(grep -E '^(EVENTS|MENUS|PACKETS|qmp_desktop)' <<< "$E15_OD1$E15_OD2" | tr '\n' ' ')"
fi
echo "      [1.5] the M panel and pinning (part 6): $(( $(date +%s) - E15_T0 )) s (report only)"

section "[1.5] Pin to taskbar: Live boot T1, Disk-mode boots TD1 and TD2 (a restart) (test=desktop, 1024x768x32; stage 15f)"
# docs/plans/1.5.md, note (17)(e), with the owner's decisions of
# 2026-12-07 (the boots in part 6; at most 9 pins; the 4 KiB file
# /home/user/.config/madire/taskbar-pins; every button icon-only, 40 dp
# wide, 4 dp apart from (44, 729), the pins first; the title in a tooltip
# 28 dp tall, 8 dp above the taskbar (y 692), 8 dp padding around its 8 px
# characters, centred over its button). Each screen against
# tests/desktop_ref.py (the taskbar's pins from the kernel's "files: tpin"
# lines, read by the tpins step; the tooltip from its "desktop: tooltip"
# line). Every value below was worked out from the rules: the pins file
# holds each key and a line feed (Files 6 bytes, /home/user/Desktop/Work
# 24, /home/user/Desktop/note.txt 28, Console 8, /home/user/Documents 21,
# About 6). The tooltip and the keyboard focus are waited for on their
# exact lines, never by a fixed delay.
# T1 (Live): no pins file; Files pinned from its M panel tile's menu, Work
# and note.txt from their desktop icons' menus, Console from its minimised
# window's button's menu (4 pins; Console's window on its pin); the
# pointer resting on Work's pin: its tooltip; a click on it opens Work in
# Files (the Files window on the Files pin); Super+T, Right, Right: the
# keyboard's ring and tooltip on note.txt's pin; Enter opens it in the
# Text Viewer (on its pin); Super+T, Right three times, the Menu key:
# Console's button's menu by the keyboard with Unpin from taskbar, chosen;
# a right press on Work's pin: the Taskbar pin menu, Unpin from taskbar;
# note.txt's desktop icon's menu shows Unpin from taskbar, chosen.
# TD1 (Disk mode, a marked disk whose taskbar-pins file names Console,
# Documents and /home/user/Old): the three pins read; a click on Console's
# pin opens the Console window; Old removed there (rmdir); the window
# closed: the gone pin dropped and the file saved at once; About opened
# from the M panel and pinned from its button's menu; Shut down; the disk
# read with debugfs (the file, no taskbar-pins.new) and e2fsck -fn. TD2
# (the same disk, started again): the three pins read; Super+T and Right:
# Documents' tooltip; Enter opens Documents in Files.
F15_T0=$(date +%s)
F15_D=/home/user/Desktop
F15_T1=$OUT/serial-taskbar15f-t1.log
F15_D1=$OUT/serial-taskbar15f-d1.log
F15_D2=$OUT/serial-taskbar15f-d2.log
F15_W=$OUT/taskbar15f
F15_XY='\(-?[0-9]+, -?[0-9]+\)'
F15_SAVED="Taskbar: the pins file saved"
F15_FILE=/home/user/.config/madire/taskbar-pins
rm -rf "${F15_W:?}" && mkdir -p "$F15_W"
printf 'hello\n' > "$F15_W/note.txt"
f15_read() { printf 'Files: desktop: %s read: %s items (%s shown), the Trash empty' "$F15_D" "$1" "$1"; }
F15_SET1="type:mkdir $F15_D/Work{ret}{wait:1}echo hello > $F15_D/note.txt{ret}{wait:1}"
desktop_iso "taskbar15f" "test=desktop livehome desktoplog mouselog" ""
DT_OUT=""
if [ -n "$DT_ISO" ]; then
    DT_UNTIL="" desktop_boot "$F15_T1" "$DT_ISO" 1024x768 ready rel:-1000,-1000 "type:x" "$F15_SET1" \
        to:min@Console click "wait:$(f15_read 2)" fsync \
        to:m click "to:row@Files" rpress rrelease fsync "to:row@Pin to taskbar" click \
        "wait:$F15_SAVED (pinned): 1 pins, 6 bytes" tpins \
        to:dicon@1 rpress rrelease fmenu:mouse "to:row@Pin to taskbar" click "wait:$F15_SAVED (pinned): 2 pins, 30 bytes" tpins \
        to:dicon@2 rpress rrelease fmenu:mouse "to:row@Pin to taskbar" click "wait:$F15_SAVED (pinned): 3 pins, 58 bytes" tpins \
        to:task@Console rpress rrelease fsync "to:row@Pin to taskbar" click "wait:$F15_SAVED (pinned): 4 pins, 66 bytes" tpins \
        to:desktop fsync wshot \
        to:tbtn@1 "wait:desktop: tooltip 'Work' shown at (84, 692) 48x28" fsync wshot \
        click "wait:Taskbar: '$F15_D/Work' opened" fopen "wait:Files: read $F15_D/Work: 0 entries in 1 holds of at most 16, 0 shown" \
        fsync wshot to:desktop fsync \
        "kseq:meta_l:down,t,meta_l:up" "wait:desktop: tooltip 'Files' shown at (36, 692) 56x28" \
        "kseq:right" "wait:desktop: tooltip 'Work' shown at (84, 692) 48x28" \
        "kseq:right" "wait:desktop: tooltip 'note.txt' shown at (112, 692) 80x28" fsync wshot \
        "kseq:ret" vopen:note.txt fsync wshot \
        "kseq:meta_l:down,t,meta_l:up" "kseq:right,right,right" "wait:desktop: tooltip 'Console' shown at (160, 692) 72x28" \
        "kseq:compose" fsync wshot "kseq:up,ret" "wait:$F15_SAVED (unpinned): 3 pins, 58 bytes" tpins \
        to:tbtn@1 rpress rrelease fsync wshot "to:row@Unpin from taskbar" click \
        "wait:$F15_SAVED (unpinned): 2 pins, 34 bytes" tpins fsync wshot \
        to:dicon@2 rpress rrelease fmenu:mouse fsync wshot "to:row@Unpin from taskbar" click \
        "wait:$F15_SAVED (unpinned): 1 pins, 6 bytes" tpins fsync --viewerfile "$F15_W/note.txt"
else : > "$F15_T1"; fi
F15_O1=$DT_OUT
grep -E "^(Taskbar: |files: tpins? |desktop: (taskbar (pin|focus|pins)|tooltip|shortcut Super\+T)|desktop: menu (M app tile|Desktop item|Taskbar)[^:]*( opened|: [^:]* chosen)|Text Viewer: opened)" "$F15_T1" |
    head -n 90 | sed 's/^/      /'
grep -E "^(WSCREEN|TPINS|EVENTS|MENUS|PACKETS|qmp_desktop)" <<< "$F15_O1" | sed 's/^/      T1: /'
if grep -qxF "Taskbar: no pins file (no pins)" "$F15_T1" && f14_rorder "$F15_T1" "^files: tpins 0\$" "^desktop: taskbar pins 0\$"; then
    pass "[1.5] Pin to taskbar (note 17): in Live mode no taskbar-pins file: no pins (logged), the taskbar laid out with none"
else
    fail "[1.5] Pin to taskbar: no pins file: $(grep -E '^(Taskbar: |files: tpins |desktop: taskbar pins )' "$F15_T1" | head -n 3 | tr '\n' ' ')"
fi
if f14_rorder "$F15_T1" "^desktop: menu M app tile opened by the mouse at $F15_XY 264x89, greyed 00 ticked 00\$" \
       "^desktop: menu M app tile: Pin to taskbar chosen\$" "^Taskbar: 'Files' pinned \\(a menu\\), 1 pins now\$" \
       "^$F15_SAVED \\(pinned\\): 1 pins, 6 bytes\$"; then
    pass "[1.5] Pin to taskbar (note 17): an M panel app tile's menu has Open and Pin to taskbar (264x89); Pin to taskbar pins the app by its name (Files: the file 6 bytes)"
else
    fail "[1.5] Pin to taskbar: from an app tile: $(grep -E "^(desktop: menu M app tile|Taskbar: 'Files'|$F15_SAVED)" "$F15_T1" | head -n 4 | tr '\n' ' ')"
fi
if [ "$(grep -cE "^desktop: menu Desktop item opened by the mouse at $F15_XY 264x404, greyed 0000100000 ticked 0000000000\$" "$F15_T1")" -eq 2 ] &&
   f14_order "$F15_T1" "desktop: menu Desktop item: Pin to taskbar chosen" \
       "Taskbar: Pin to taskbar: 1 of 1 items pinned (the desktop), 2 pins now" "$F15_SAVED (pinned): 2 pins, 30 bytes" \
       "desktop: menu Desktop item: Pin to taskbar chosen" \
       "Taskbar: Pin to taskbar: 1 of 1 items pinned (the desktop), 3 pins now" "$F15_SAVED (pinned): 3 pins, 58 bytes"; then
    pass "[1.5] Pin to taskbar (note 17): a desktop icon's menu (264x404, row 9 Pin to taskbar) pins Work, then note.txt; the file written whole each time (30, then 58 bytes)"
else
    fail "[1.5] Pin to taskbar: from the desktop: $(grep -E '^(desktop: menu Desktop item|Taskbar: Pin to taskbar)' "$F15_T1" | head -n 6 | tr '\n' ' ')"
fi
if f14_rorder "$F15_T1" "^desktop: menu Taskbar button minimised no maximise opened by the mouse at $F15_XY 264x134, greyed 000 ticked 000\$" \
       "^desktop: menu Taskbar button minimised no maximise: Pin to taskbar chosen\$" \
       "^Taskbar: 'Console' pinned \\(a menu\\), 4 pins now\$" "^$F15_SAVED \\(pinned\\): 4 pins, 66 bytes\$" \
       "^files: tpins 4\$" "^files: tpin 0 A Files\$" "^files: tpin 1 D $F15_D/Work\$" "^files: tpin 2 F $F15_D/note\\.txt\$" \
       "^files: tpin 3 A Console\$" "^desktop: taskbar pins 4\$" && f14_ws 1 "$F15_O1"; then
    pass "[1.5] Pin to taskbar (note 17): a minimised window's button menu (Restore, Close, Pin to taskbar) pins Console; the taskbar shows the four pins first, Console's window on its own pin's button (icon-only, the 16 dp line: the screen pixel for pixel)"
else
    fail "[1.5] Pin to taskbar: a window's button: $(grep -E "^(desktop: menu Taskbar button|Taskbar: 'Console'|files: tpins? )" "$F15_T1" | head -n 8 | tr '\n' ' ') $(grep -E '^(WSCREEN 1 |qmp_desktop)' <<< "$F15_O1" | tr '\n' ' ')"
fi
if f14_order "$F15_T1" "desktop: taskbar pin Work: hover" "desktop: tooltip 'Work' shown at (84, 692) 48x28" && f14_ws 2 "$F15_O1"; then
    pass "[1.5] Pin to taskbar (note 17): the pointer resting on a pin's button shows its title in a tooltip above it ('Work' at (84, 692) 48x28; the button's hover plate: the screen pixel for pixel)"
else
    fail "[1.5] Pin to taskbar: the hover tooltip: $(grep -E "^desktop: (taskbar pin Work|tooltip 'Work')" "$F15_T1" | head -n 3 | tr '\n' ' ') $(grep -E '^(WSCREEN 2 |qmp_desktop)' <<< "$F15_O1" | tr '\n' ' ')"
fi
if f14_order "$F15_T1" "desktop: tooltip 'Work' shown at (84, 692) 48x28" "desktop: tooltip hidden" \
       "desktop: taskbar pin Work: pressed" "desktop: taskbar pin Work clicked" "Taskbar: '$F15_D/Work' opened" \
       "Files: read $F15_D/Work: 0 entries in 1 holds of at most 16, 0 shown" && f14_ws 3 "$F15_O1"; then
    pass "[1.5] Pin to taskbar (note 17): a press hides the tooltip; a click on a pinned folder's button opens it in Files, whose window then sits on the Files pin's button (the plate and the 24 dp line: the screen pixel for pixel)"
else
    fail "[1.5] Pin to taskbar: a pin clicked: $(grep -E "^(desktop: (taskbar pin Work|tooltip)|Taskbar: '$F15_D/Work')" "$F15_T1" | head -n 6 | tr '\n' ' ') $(grep -E '^(WSCREEN 3 |qmp_desktop)' <<< "$F15_O1" | tr '\n' ' ')"
fi
if f14_order "$F15_T1" "desktop: shortcut Super+T" "desktop: taskbar focus 0 'Files'" "desktop: tooltip 'Files' shown at (36, 692) 56x28" \
       "desktop: taskbar focus 1 'Work'" "desktop: tooltip 'Work' shown at (84, 692) 48x28" \
       "desktop: taskbar focus 2 'note.txt'" "desktop: tooltip 'note.txt' shown at (112, 692) 80x28" && f14_ws 4 "$F15_O1"; then
    pass "[1.5] Pin to taskbar (note 17): Super+T gives the taskbar the keyboard focus (the first button); Right moves it; the selected button shows the ring and its tooltip, so every name can be read without a mouse (the screen pixel for pixel)"
else
    fail "[1.5] Pin to taskbar: Super+T: $(grep -E '^desktop: (shortcut Super\+T|taskbar focus|tooltip)' "$F15_T1" | head -n 8 | tr '\n' ' ') $(grep -E '^(WSCREEN 4 |qmp_desktop)' <<< "$F15_O1" | tr '\n' ' ')"
fi
if f14_order "$F15_T1" "desktop: taskbar focus 2 'note.txt'" "desktop: taskbar focus left" "desktop: taskbar pin note.txt clicked" \
       "Taskbar: '$F15_D/note.txt' opened" && grep -qE "^Text Viewer: opened at $F15_D/note\\.txt: " "$F15_T1" &&
   f14_ws 5 "$F15_O1"; then
    pass "[1.5] Pin to taskbar (note 17): Enter on the focused pin clicks it: note.txt opens in the Text Viewer, whose window sits on note.txt's pin (the screen pixel for pixel)"
else
    fail "[1.5] Pin to taskbar: Enter on a pin: $(grep -E "^(desktop: taskbar (focus|pin note)|Taskbar: '$F15_D/note|Text Viewer: opened)" "$F15_T1" | head -n 5 | tr '\n' ' ') $(grep -E '^(WSCREEN 5 |qmp_desktop)' <<< "$F15_O1" | tr '\n' ' ')"
fi
if f14_rorder "$F15_T1" "^desktop: taskbar focus 3 'Console'\$" "^desktop: tooltip 'Console' shown at \\(160, 692\\) 72x28\$" \
       "^desktop: menu Taskbar button minimised no maximise opened by the keyboard at $F15_XY 264x134, greyed 000 ticked 000 alt 001, Restore selected\$" \
       "^desktop: taskbar focus left\$" \
       "^Taskbar: 'Console' unpinned \\(a menu\\), 3 pins now\$" "^$F15_SAVED \\(unpinned\\): 3 pins, 58 bytes\$" &&
   f14_ws 6 "$F15_O1"; then
    pass "[1.5] Pin to taskbar (note 17): the Menu key on the focused button opens its window's menu by the keyboard, its Pin row shown as Unpin from taskbar with the crossed pin (alt bit 2; the screen pixel for pixel); chosen, Console is unpinned (58 bytes)"
else
    fail "[1.5] Pin to taskbar: the Menu key and Unpin: $(grep -E "^(desktop: (taskbar focus 3|menu Taskbar button minimised no maximise opened by the keyboard)|Taskbar: 'Console')" "$F15_T1" | head -n 4 | tr '\n' ' ') $(grep -E '^(WSCREEN 6 |qmp_desktop)' <<< "$F15_O1" | tr '\n' ' ')"
fi
if f14_rorder "$F15_T1" "^desktop: menu Taskbar pin opened by the mouse at $F15_XY 264x89, greyed 00 ticked 00\$" \
       "^desktop: menu Taskbar pin: Unpin from taskbar chosen\$" "^Taskbar: '$F15_D/Work' unpinned \\(its button's menu\\)\$" \
       "^$F15_SAVED \\(unpinned\\): 2 pins, 34 bytes\$" && f14_ws 7 "$F15_O1" && f14_ws 8 "$F15_O1"; then
    pass "[1.5] Pin to taskbar (note 17): a right press on a pin's button with no window opens the Taskbar pin menu (Open, Unpin from taskbar with the crossed pin: the screen pixel for pixel); Unpin from taskbar removes the button (pixel for pixel; 34 bytes)"
else
    fail "[1.5] Pin to taskbar: the Taskbar pin menu: $(grep -E "^(desktop: menu Taskbar pin|Taskbar: '$F15_D/Work' unpinned)" "$F15_T1" | head -n 3 | tr '\n' ' ') $(grep -E '^(WSCREEN [78] |qmp_desktop)' <<< "$F15_O1" | tr '\n' ' ')"
fi
if grep -qE "^desktop: menu Desktop item opened by the mouse at $F15_XY 264x404, greyed 0000100000 ticked 0000000000 alt 0000000001\$" "$F15_T1" &&
   f14_order "$F15_T1" "Taskbar: Unpin from taskbar: 1 of 1 items unpinned (the desktop), 1 pins now" \
       "$F15_SAVED (unpinned): 1 pins, 6 bytes" && f14_ws 9 "$F15_O1"; then
    pass "[1.5] Pin to taskbar (note 17): a pinned item's menu shows Unpin from taskbar in its Pin row (alt bit 9 logged, the crossed pin: the screen pixel for pixel); chosen, note.txt is unpinned (6 bytes left: Files)"
else
    fail "[1.5] Pin to taskbar: the Unpin row: $(grep -E '^(desktop: menu Desktop item opened|Taskbar: Unpin from taskbar)' "$F15_T1" | tail -n 2 | tr '\n' ' ') $(grep -E '^(WSCREEN 9 |qmp_desktop)' <<< "$F15_O1" | tr '\n' ' ')"
fi
if f14_health "$F15_T1" "$F15_O1"; then
    pass "[1.5] Pin to taskbar (note 17): boot T1's window and menu lines (the pins' buttons, the keyboard's focus, the button menus) equal the model's, every packet exact, no panic"
else
    fail "[1.5] Pin to taskbar: boot T1's lines: $(grep -E '^(EVENTS|MENUS|PACKETS|qmp_desktop)' <<< "$F15_O1" | tr '\n' ' ')"
fi
# TD1 and TD2: Disk mode; the taskbar-pins file on the disk names Console,
# Documents and /home/user/Old (44 bytes); TD2 starts the same disk again.
mkdir -p "$F15_W/tree/user/.config/madire" "$F15_W/tree/user/Old"
for d in Desktop Documents Downloads Pictures Music Videos; do mkdir -p "$F15_W/tree/user/$d"; done
printf 'Console\n/home/user/Documents\n/home/user/Old\n' > "$F15_W/tree/user/.config/madire/taskbar-pins"
F15_DOK=1
disk_mkfs "$F15_W/fs.img" 24576 1024 256 256 "$F15_W/tree" > "$F15_W/mkfs.txt" 2>&1 &&
    disk_image mbr "$F15_W/fs.img" "$F15_W/disk.img" > /dev/null 2>&1 || F15_DOK=0
DT_OUT=""; DT_EXITED=no
if [ -n "${F14_DISO:-}" ] && [ "$F15_DOK" -eq 1 ]; then
    DT_DISK="$F15_W/disk.img" desktop_boot_end "$F15_D1" "$F14_DISO" 1024x768 ready rel:-1000,-1000 \
        "wait:Taskbar: 3 pins read from $F15_FILE" tpins fsync wshot \
        to:tbtn@0 click "wait:Desktop: a taskbar pin opened the Console window" \
        "type:rmdir /home/user/Old{ret}{wait:1}" to:close@Console click \
        "wait:$F15_SAVED (pins whose item is gone dropped): 2 pins, 29 bytes" tpins \
        to:m click "to:row@About" click to:task@About rpress rrelease fsync "to:row@Pin to taskbar" click \
        "wait:$F15_SAVED (pinned): 3 pins, 35 bytes" tpins fsync wshot \
        to:m click "to:row@Power..." click "to:btn@Shut down" click "wait:Power: shutting down (Disk mode)" --diskmode rw
else : > "$F15_D1"; fi
F15_OD1=$DT_OUT
grep -E "^(Taskbar: |files: tpins? |desktop: (taskbar pin |menu Taskbar)|Desktop: a taskbar pin|Power: )" "$F15_D1" | head -n 30 | sed 's/^/      /'
grep -E "^(WSCREEN|TPINS|EVENTS|MENUS|PACKETS|qmp_desktop)" <<< "$F15_OD1" | sed 's/^/      TD1: /'
F15_PART=$F15_W/part.img
disk_image extract "$F15_W/disk.img" "$F15_PART" > /dev/null 2>&1 || F15_DOK=0
F15_ONDISK=$(disk_debugfs "$F15_PART" "cat /user/.config/madire/taskbar-pins" 2>/dev/null | tr '\n' '|')
F15_NEW=$(disk_debugfs "$F15_PART" "ls -p /user/.config/madire" 2>/dev/null | grep -c '/taskbar-pins\.new/')
F15_FSCK=$(disk_fsck "$F15_PART"); F15_FRC=$?
echo "      TD1 on disk: taskbar-pins [$F15_ONDISK] taskbar-pins.new entries $F15_NEW; e2fsck -fn exit $F15_FRC"
if [ "$F15_DOK" -eq 1 ] && grep -qxF "Taskbar: 3 pins read from $F15_FILE" "$F15_D1" &&
   f14_rorder "$F15_D1" "^files: tpins 3\$" "^files: tpin 0 A Console\$" "^files: tpin 1 D /home/user/Documents\$" \
       "^files: tpin 2 D /home/user/Old\$" "^desktop: taskbar pins 3\$" && f14_ws 1 "$F15_OD1"; then
    pass "[1.5] Pin to taskbar (note 17): in Disk mode the taskbar-pins file is read at the start: three pins' buttons (Console, Documents' emblem, a folder: the screen pixel for pixel)"
else
    fail "[1.5] Pin to taskbar: the pins read: $(grep -E '^(Taskbar: |files: tpins? )' "$F15_D1" | head -n 5 | tr '\n' ' ') $(grep -E '^(WSCREEN 1 |qmp_desktop)' <<< "$F15_OD1" | tr '\n' ' ')"
fi
if [ "$F15_DOK" -eq 1 ] && f14_order "$F15_D1" "desktop: taskbar pin Console clicked" "Taskbar: 'Console' opened" \
       "Desktop: a taskbar pin opened the Console window" "Taskbar: a pin's item is gone: '/home/user/Old' dropped" \
       "$F15_SAVED (pins whose item is gone dropped): 2 pins, 29 bytes"; then
    pass "[1.5] Pin to taskbar (note 17): a click on an app's pin opens it (the Console window); a pin whose folder was removed is dropped when the taskbar is laid out again (the window closed), and the file is saved at once (29 bytes)"
else
    fail "[1.5] Pin to taskbar: the Console pin and the gone pin: $(grep -E "^(desktop: taskbar pin Console|Taskbar: |Desktop: a taskbar pin)" "$F15_D1" | head -n 6 | tr '\n' ' ')"
fi
if [ "$F15_DOK" -eq 1 ] && f14_rorder "$F15_D1" "^desktop: menu Taskbar button opened by the mouse at $F15_XY 264x170, greyed 0000 ticked 0000\$" \
       "^desktop: menu Taskbar button: Pin to taskbar chosen\$" "^Taskbar: 'About' pinned \\(a menu\\), 3 pins now\$" \
       "^$F15_SAVED \\(pinned\\): 3 pins, 35 bytes\$" && f14_ws 2 "$F15_OD1"; then
    pass "[1.5] Pin to taskbar (note 17): a shown window's button menu (Minimise, Maximise, Close, Pin to taskbar; 264x170) pins About; its window then sits on its pin's button (the screen pixel for pixel)"
else
    fail "[1.5] Pin to taskbar: About pinned: $(grep -E "^(desktop: menu Taskbar button|Taskbar: 'About')" "$F15_D1" | head -n 3 | tr '\n' ' ') $(grep -E '^(WSCREEN 2 |qmp_desktop)' <<< "$F15_OD1" | tr '\n' ' ')"
fi
if [ "$F15_DOK" -eq 1 ] && grep -qxF "Power: shutting down (Disk mode)" "$F15_D1" &&
   [ "$F15_ONDISK" = "Console|/home/user/Documents|About|" ] && [ "$F15_NEW" -eq 0 ] && [ "$F15_FRC" -eq 0 ]; then
    pass "[1.5] Pin to taskbar (note 17): in Disk mode the taskbar's pins are saved on the disk (taskbar-pins reads Console, Documents, About, one key a line, no taskbar-pins.new left; e2fsck -fn clean after Shut down)"
else
    fail "[1.5] Pin to taskbar: the pins on the disk: [$F15_ONDISK] taskbar-pins.new $F15_NEW, e2fsck $F15_FRC; $(grep -E '^Power: ' "$F15_D1" | tr '\n' ' ')"
fi
DT_OUT=""
if [ -n "${F14_DISO:-}" ] && [ "$F15_DOK" -eq 1 ]; then
    DT_DISK="$F15_W/disk.img" DT_UNTIL="" desktop_boot "$F15_D2" "$F14_DISO" 1024x768 ready rel:-1000,-1000 \
        "wait:Taskbar: 3 pins read from $F15_FILE" tpins fsync wshot \
        "kseq:meta_l:down,t,meta_l:up" "wait:desktop: tooltip 'Console' shown at (28, 692) 72x28" \
        "kseq:right" "wait:desktop: tooltip 'Documents' shown at (64, 692) 88x28" fsync wshot \
        "kseq:ret" "wait:Taskbar: '/home/user/Documents' opened" fopen \
        "wait:Files: read /home/user/Documents: 0 entries in 1 holds of at most 16, 0 shown" fsync wshot --diskmode rw
else : > "$F15_D2"; fi
F15_OD2=$DT_OUT
grep -E "^(Taskbar: |files: tpins? |desktop: (taskbar (pin|focus)|tooltip|shortcut Super\+T))" "$F15_D2" | head -n 20 | sed 's/^/      /'
grep -E "^(WSCREEN|TPINS|EVENTS|MENUS|PACKETS|qmp_desktop)" <<< "$F15_OD2" | sed 's/^/      TD2: /'
if [ "$F15_DOK" -eq 1 ] && grep -qxF "Taskbar: 3 pins read from $F15_FILE" "$F15_D2" &&
   f14_rorder "$F15_D2" "^files: tpins 3\$" "^files: tpin 0 A Console\$" "^files: tpin 1 D /home/user/Documents\$" \
       "^files: tpin 2 A About\$" "^desktop: taskbar pins 3\$" && f14_ws 1 "$F15_OD2"; then
    pass "[1.5] Pin to taskbar (note 17): after the restart the pins are read from the disk in their order (Console, Documents, About: the screen pixel for pixel)"
else
    fail "[1.5] Pin to taskbar: the pins after the restart: $(grep -E '^(Taskbar: |files: tpins? )' "$F15_D2" | head -n 5 | tr '\n' ' ') $(grep -E '^(WSCREEN 1 |qmp_desktop)' <<< "$F15_OD2" | tr '\n' ' ')"
fi
if f14_order "$F15_D2" "desktop: shortcut Super+T" "desktop: taskbar focus 0 'Console'" \
       "desktop: tooltip 'Console' shown at (28, 692) 72x28" "desktop: taskbar focus 1 'Documents'" \
       "desktop: tooltip 'Documents' shown at (64, 692) 88x28" "desktop: taskbar focus left" \
       "desktop: taskbar pin Documents clicked" "Taskbar: '/home/user/Documents' opened" \
       "Files: read /home/user/Documents: 0 entries in 1 holds of at most 16, 0 shown" &&
   f14_ws 2 "$F15_OD2" && f14_ws 3 "$F15_OD2"; then
    pass "[1.5] Pin to taskbar (note 17): by the keyboard alone (Super+T, Right: Documents' ring and tooltip, the screen pixel for pixel), Enter opens the pinned folder in Files (pixel for pixel)"
else
    fail "[1.5] Pin to taskbar: the keyboard after the restart: $(grep -E "^(desktop: (shortcut|taskbar (focus|pin)|tooltip)|Taskbar: '/home)" "$F15_D2" | head -n 8 | tr '\n' ' ') $(grep -E '^(WSCREEN [23] |qmp_desktop)' <<< "$F15_OD2" | tr '\n' ' ')"
fi
if f14_health "$F15_D1" "$F15_OD1" && f14_health "$F15_D2" "$F15_OD2"; then
    pass "[1.5] Pin to taskbar (note 17): boots TD1's and TD2's window and menu lines equal the model's, every packet exact, no panic"
else
    fail "[1.5] Pin to taskbar: boots TD1 and TD2's lines: $(grep -E '^(EVENTS|MENUS|PACKETS|qmp_desktop)' <<< "$F15_OD1$F15_OD2" | tr '\n' ' ')"
fi
echo "      [1.5] pin to taskbar (part 6): $(( $(date +%s) - F15_T0 )) s (report only)"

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
