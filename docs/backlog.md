# Madire OS backlog

## 1. Purpose

This is the single list of work that is planned but not done. Every stage
updates it in its own commit (items done are removed, new items added), and
every stage report says whether it changed. At 1.5 stage 18a its long-term
items are folded into [roadmap.md](roadmap.md); the list then continues for
the next milestone.

Each item names its target (a stage of the current milestone, a later
milestone, or "later" when no milestone is chosen yet), its prerequisites,
and its origin: an owner decision with its date, or a note of
[plans/1.5.md](plans/1.5.md) (its notes 1-14 are at the top of that file).
The approved plan and the notes win over this list; this list only makes
sure nothing is forgotten.

**The desktop completion gate (the owner's rule, 2026-11-20):** the phone
version starts only after the desktop OS is complete: every desktop item in
this backlog (including everything skipped or outstanding since the
beginning) is done, or explicitly deferred by the owner in writing.
Milestones after v1.5 work through this backlog in the agreed order. The
gate's state is the Gate checklist at the end of this file, updated at
every milestone release; the rule goes into [roadmap.md](roadmap.md) at 1.5
stage 18a.

Started in 1.5 stage 13 (2026-11-20).

## 2. Version 1.5: the stages left

| Stage | What it delivers | Prerequisites | Origin |
|---|---|---|---|
| S13 (done, TESTED 6633664 and f21524a) | The Trash in Live and Disk mode (Move to Trash, the Trash view with Name / Original location / Deleted, Restore, Restore all, Empty Trash; the FreeDesktop Trash rules; `.trashinfo` read only through the bounded parser); 1.4's visible `/home/user/Trash` removed only if empty (kept as a normal folder otherwise; never on `test=` boots); six home folders; Cut, Copy, Paste (64-item clipboard), Ctrl+X/C/V/A, multi-select actions; rule SL for every action (links never followed; fast and slow link image); the rename field opens with the whole name selected; the Files right-click menus (item, empty space, Trash) with the Menu key, Shift+F10 and key hints; Alt+Enter opens Properties; the in-window question panel | S12 | plan row S13; the owner's S13 decisions D1-D5 and Q1-Q9 (2026-11-20); note (13) |
| S14 (done in 14b, TESTED 1214815) | This PC: each storage area's name, used and free space, a free-space bar with "X free of Y", opening a drive | S13 | plan row S14 and C5 |
| S14 (done in 14b, TESTED 1214815) | The v1.5 pointer set: resize (four), move, I-beam, hand, busy (animated); the drag pointers move, copy and not allowed | S13 | note (11), (12)(b); note (14) adds the drag pointers |
| S14 (done in 14b, TESTED 1214815) | Box (rubber-band) selection by dragging on empty space, in the List and Grid views | S13 | note (14); the owner, 2026-11-20 |
| S14 (done in 14b, TESTED 1214815) | Drag and drop inside Files: selected items onto a folder (list, grid or sidebar) moves them; onto the sidebar Trash moves them to the Trash; Ctrl copies; another filesystem copies; Esc cancels; never a folder into itself; read-only targets and files refuse; name clashes get " 2"; links never followed | S13 (paste and Trash cores) | note (14) |
| S14a (done, TESTED 24dfa17) | The timing decision, decided: a sixth numbered QEMU part (part 6, "the Files part", a seventh job) with stage 13's Files section moved into it unchanged; stages 14 and 15 add their Files sessions there (the A3 move to part static would put that job over its ceiling of about 1,100 s) | S13's measured seconds | the owner's decision Q1 of the S14 report (2026-11-26); note (14) |
| S15 (done in 15b, TESTED 8eb05ca) | The desktop's icons (the items of `/home/user/Desktop` and the Trash icon, empty or full) and their menus | S13, S14 | plan row S15 and C7 |
| S15 (done in 15b, TESTED 8eb05ca) | The M menu's Files row | S12 | plan row S15; the owner, 2026-11-20 |
| S15 (done in 15b, TESTED 8eb05ca) | The desktop's right-click menus with the full Files features: on an icon Open, Cut, Copy, Paste, Rename, Move to Trash, Properties; on the empty desktop New Folder, New File, Paste, Refresh, plus Open Console and About Madire OS | S13 | plan C6b and C7; the owner, 2026-11-26 (Properties and Refresh added) |
| S15 (done in 15b, TESTED 8eb05ca) | The desktop's selection and keys as in Files: Ctrl- and Shift-click, box selection, Delete, Shift+Delete, Ctrl+C, Ctrl+X, Ctrl+V, Ctrl+A, Alt+Enter, the Menu key and Shift+F10 | S13, S14 | the owner, 2026-11-26 |
| S15 (done in 15b, TESTED 8eb05ca) | Refresh: a Refresh row in the empty-desktop menu and in Files' empty-space menu, and F5 in Files and on the desktop (the folder read again; no disk writes) | S13 | the owner, 2026-11-26 |
| S15 (done in 15b, TESTED 8eb05ca) | Drag between the desktop and Files in both directions, and onto the desktop's Trash icon | S14 | note (14); the owner, 2026-11-26 |
| S15 (done in 15b, TESTED 8eb05ca) | One clipboard shared by Files and the desktop, so the desktop's Paste works with Files closed (S13 keeps it in Files' memory) | S13 | the owner's S13 approval, Q8; the owner, 2026-11-26 |
| S15c (done, TESTED ef6e391) | Right-click everywhere, the rule (note (17)): every area shows a working menu or nothing, never a row that cannot work yet; the Menu key and Shift+F10 open the same menu at the focused item; Alt+Space the window menu | S15 | note (17); the owner, 2026-11-30 |
| S15c (done, TESTED ef6e391) | The window menu (a title bar, Alt+Space): Restore, Minimise, Maximise, Close, as the window's buttons allow; a taskbar window button's menu (the same rows); the empty taskbar's menu: Show the desktop, Minimise all, Restore all; the M button's right press opens the M menu | S15 | note (17); the owner, 2026-11-30 |
| S15c (done, TESTED ef6e391) | This PC's menus: a card that opens: Open, Properties (the name, the type ext2 or memory, the mount points, used, free and total with the bar); the empty space: Refresh | S14, S15 | note (17); the owner, 2026-11-30 |
| S15c (done, TESTED ef6e391) | The This PC tree: the sidebar's This PC with a chevron unfolds its storage areas as rows (open on a click, the card's menu on a right press) | S14 | note (17); the owner, 2026-11-30 |
| S15c (done, TESTED ef6e391) | Files' sidebar and path bar menus: a place: Open, Properties; the Trash: Open, Empty Trash; This PC: Open; a path bar part: Open, Properties | S15 | note (17); the owner, 2026-11-30 |
| S15c (done, TESTED ef6e391) | Tooling: part 1's threadleak section moved whole to part 7; S15b's part static and part 6 sections under their own headers | - | note (17); the owner, 2026-11-30 |
| S15d (done, TESTED e54f061) | A text clipboard (4 KiB, separate from the file clipboard); the text fields' selection (Shift with the arrows, Home, End, a drag, a double click, Ctrl+A), Ctrl+X, Ctrl+C, Ctrl+V and the menu Cut, Copy, Paste, Delete, Select all | S15c | note (17); the owner, 2026-11-30 |
| S15d (done, TESTED e54f061) | The Console window: a selection of its cells by a drag, Copy, Paste (the line being edited only, never Enter, never logged), Select all, Ctrl+Shift+C and Ctrl+Shift+V | S15c | note (17); the owner, 2026-11-30 |
| S15d (done, TESTED e54f061) | The Text Viewer: a selection by a drag, Copy, Select all, Ctrl+C, Ctrl+A; the About window: Copy (its values) | S15c | note (17); the owner, 2026-11-30 |
| S15d (done, TESTED e54f061) | Copy as path into the text clipboard: Files items, desktop icons (later M panel tiles), This PC cards and tree rows (the mount point), sidebar places; Copy address on the path bar; Ctrl+Shift+C in Files and on the desktop (never from a rename field); one path a line, a path with a space in double quotes, at most 4 KiB (longer refused whole); pasted into the Console as S15d's Paste (first line only, never Enter, never logged) | S15c | note (17); the owner, 2026-12-04 |
| S15d (done, TESTED e54f061) | Protected folders (the owner's bug report): "/", every mount point, /home/user and its six standard folders, the Trash's storage and its parents can't be deleted, trashed, cut, moved, renamed or replaced (Files, the desktop, the job engine, the Console's rm, rmdir and mv; one rule in files_core.c); copies allowed; a missing standard folder made again at the start (Live: every start; Disk mode: 1.4's D18 at the read-write mount, never on a test= boot) | S15c | note (17); the owner, 2026-12-04 |
| S15e (done, TESTED 2c7a853) | The M panel: the M menu as a grid of pinned tiles (the apps Files, Console, About, then pinned folders and files), Power at the bottom right, arrow-key grid navigation; nothing that cannot work yet | S15d | note (17); the owner, 2026-11-30 |
| S15e (done, TESTED 2c7a853) | Pinning: Pin to M panel and Unpin from M panel (desktop icons, Files items, the panel's tiles); pinned folders open in Files, files in their viewer, never run; the pins in /home/user/.config/madire/pins (at most 32, 4 KiB, strict path and size checks; kept in Disk mode); a pin whose item is gone dropped (no dead tiles) | S15d | note (17); the owner, 2026-11-30 |
| S15f (done, TESTED 6319b6f) | Pin to taskbar: Pin to taskbar and Unpin from taskbar (desktop icons, Files items, M panel tiles, taskbar buttons); pinned apps, folders and files as taskbar buttons that open them, never run; the pins in /home/user/.config/madire/taskbar-pins (at most 16, 2 KiB, strict path and size checks; kept in Disk mode); a gone item dropped; a running pinned app on its pinned button; no pins at first | S15e | note (17); the owner, 2026-11-30 |
| S16 (done, TESTED 6ca5fca) | The full run that uploads the ISO for S17; the VirtualBox `desktop` and `storage` groups and the Kali Trash check prepared; part static may need rebalancing if a measured run after S15f puts it above 85% (note (17)) | S15f | plan row S16; the owner, 2026-11-30 |
| S16 (done, TESTED 6ca5fca) | Cleanup: `tests/checks.sh` says "kernel not built (MAKE EXIT n)" when the kernel is missing | - | the owner, S12 |
| S16 (done, TESTED 6ca5fca) | Cleanup: make unit runs every suite and reports every failure (it stopped at the first one in the f859f8c trial, hiding 19 suites) | - | S8 notes; the owner, 2026-12-07 |
| S16 (done, TESTED 6ca5fca) | Cleanup: qmp_desktop wheel step, so the M panel's mouse-wheel page change gets a QEMU check | S15e | the owner, 2026-12-07 |
| S16 (done differently, TESTED 6ca5fca: the model caches the wallpaper, not the panel, by decision) | Cleanup: Faster panel rendering in the Python model (cache the panel image between screens when nothing changed); part 5 went 843 -> 925 s with the 640 dp panel. | S15e | the owner, 2026-12-07 (run 47828472409) |
| S16 (done, TESTED 6ca5fca) | Cleanup: Size report: use size -A so .text, .rodata and .data are shown separately (report only). | S15f | the owner, 2026-12-08 |
| v1.6c | Desktop shortcuts as on Windows: a shortcut file pointing to a folder or file, the arrow overlay on its icon, 'Create shortcut' and 'Send to > Desktop (create shortcut)' rows; the owner's picture of 'Documents - Shortcut' and 'Downloads - Shortcut' (2026-12-07). In v1.6 (the owner, 2026-12-12). Also: dragging a folder such as Downloads or Documents onto the desktop creates a shortcut there (the owner, 2026-12-07; today a protected folder dragged onto the desktop is refused, and Ctrl copies it). Needs a design: shortcuts open their target, while Files never follows a link today (rule SL). | - | the owner, 2026-12-07 |
| v1.6c | Taskbar overflow: a 'more' button showing the buttons that don't fit, as Windows 11 does; would allow more than 9 taskbar pins. | S15f | the owner, 2026-12-07 |
| later | Menu row icons for the rows that still have none, designed together with Light mode. | - | the owner, 2026-12-07 |
| S16 (done, TESTED 6ca5fca) | Cleanup: Colour audit for light mode: every colour drawn on screen comes from the Design Guide colour table (no colour values written directly in drawing code); list and fix any that don't. | - | the owner, 2026-12-07 |
| S16 (done, TESTED 6ca5fca) | Cleanup: `ui_button_draw`'s colour-pair recorder ignores the clip (make it clip-aware or document it) | - | S8 notes |
| S16 (done, TESTED 6ca5fca) | Cleanup: a bounded retry for `scripts/remote-regress.ps1`'s SSH and SCP (the banner timeout recurred in S4 and S9) | - | S9 notes |
| S16 (done, TESTED 6ca5fca) | Cleanup: the wordings "VFS lock hold" / "per hold of the VFS lock"; review the VirtualBox "at most 20 ticks" row (save-piece holders now yield; `blkslow` showed 400 ticks) | - | the owner, S4-S6 |
| S16 (done, TESTED 6ca5fca) | Cleanup: `scripts/vbox-storage.py`'s STEPS still use `to:row@Restart` (Power... since S6); the VirtualBox rows that name Restart (`vbox-acceptance.ps1`, the Restart log line) and `tests/screen_ref.py`'s shot names | - | the owner's S6 decisions |
| S16 (done, TESTED 6ca5fca) | Cleanup: rename the remaining "Windows key" texts to "Super key" (new texts already say Super) | - | S9b notes |
| S16 (done: 15b; tested by part 6's check "[1.5] Desktop (D6): Shift, Ctrl and Alt alone, ... open nothing", S16b) | Cleanup: modifier keys alone do not open the Console window | - | the owner, S9b |
| S16 (done, TESTED 6ca5fca) | Cleanup: consider a reference scene at 125 % for the grid | - | the owner, S10 |
| later (plan note (18)(e): B16 stays a backlog item, not committed in 1.5) | The offline replay simulator (the desktop sessions replayed through `qmp_desktop.py` against a simulated kernel, kept outside the repository until now) committed into the repository (for example `tests/replay/`) with a short README, so it is versioned, reviewable and used by every later session; it follows the kernel's real behaviour, each rule cited from the code or a run's log; every run writes into a fresh, empty output folder, and stopping a run kills all its child processes (the README says both); it delivers the serial lines with realistic delays (a burst such as a question's lines spread out as QEMU spreads them), so races between a waited line and the lines after it show up offline | - | the owner, 2026-11-21 (1.5 S13: the simulator had missed the state line logged after a job step; a stopped run's child processes went on writing into the next run's folder; the full run 44882570155 found an Esc judged before Files' "mode=ask" state line had arrived) |
| S17 (done, TESTED ee75181; evidence b2a1502) | Owner-run VirtualBox acceptance (every group; `storage` with the pristine disk copies), the Kali check of the used disk, `risk13` (30 boots with the phase lines) | S16 | plan row S17; the owner's answer 4 |
| v1.6c | VirtualBox Files screens (files-home, files-trash, trash-emptied): mask the Modified and Deleted columns like the clock, and teach the model to draw Files from VirtualBox logs. | S17 | the owner, 2026-12-08 (S16b); moved to v1.6c by the owner, 2026-12-12 (S18a) |
| S18a (done, TESTED bb2ccd8: `44da9b8`) | README and screenshots (PROGRESS.md, architecture, testing, `filesystem.md`, the `commands.md` check (MOCS v0.14) and the tooltip check were done in 1.5 stage 18a: the tooltips' texts follow the Design Guide, which records the owner's S12 decision to show each button's key, so plan C6b's bare names need no kernel change) | S17 | plan row S18; the owner, S12 |
| S18a (done, TESTED bb2ccd8: `b9436dc`, run 49070474272) | Design Guide: add the Console's VGA palette to the colour and contrast tables (console_sel is outside the contrast check today). Done as section 18's table of the 16 colours as shown (the VGA palette with the logo's six gradient slots), not as tokens; the contrast table and its check still leave the Console out (Light mode, v1.6a, decides whether the Console follows the theme) | - | 1.5 S15d; the owner, 2026-12-05 |
| S18a (done, TESTED bb2ccd8: `b9436dc`, run 49070474272) | Serial twins: ignore 'uptime: N s' heartbeat lines in the comparison (timing-dependent, like the clock mask); CHANGED-CHECK listed word for word. S18a's sharded run carries it. | - | the owner, 2026-12-10 (1.5 S17: full run 48626055356 failed only this check: QEMU's stop took 6.6 s, so the text twin logged 'uptime: 5 s') |
| S18a (done, TESTED bb2ccd8: `44da9b8`, `docs/images/v1.5-*.png`; the desktop retaken once with Projects and notes.txt) | README screenshots: real ones of the Stage 17 ISO, taken on the builder's laptop with QEMU's screendump through the View launcher (the View VM started once for this, nothing else running, no host details shown): the desktop with its wallpaper, Files, the M panel, the taskbar with pins, a dialog; shown to the owner before the commit | - | the owner, 2026-12-12 (S18a decision 6) |
| S18a (done, TESTED bb2ccd8: `b9436dc`, run 49070474272) | The second review's LOW 3: `test_close_cancels` reopens Files and checks the view is the list again (`view.mode = UI_FILES_LIST` tested on its own; today only boot O covers it, indirectly) | - | the owner, 2026-12-12 (1.5 S17: the second fresh-eyes review of `ebade15..b2a1502`) |
| S18a (done, TESTED bb2ccd8: `b9436dc`, `tests/vbox-retry-check.ps1`) | `scripts/vbox-acceptance.ps1`'s bounded `showvminfo` retry (`4ff4a8a`): check that its message match recognises `VBOX_E_INVALID_OBJECT_STATE` as VirtualBox words it (not proven by a run: the error did not come back) | - | the owner, 2026-12-12 (1.5 S17: the first fresh-eyes review) |
| S18a (watch) | The parts' seconds near their limits: part static 873 s (limit about 935) and part 1 859 s (about 890) in run 48944222183; any run above a limit stops, with a proposal to move a section (never passed by luck) | - | the owner, 2026-12-12 (1.5 S17) |
| S18a (watch) | A runner's package source: run 48831646513's part 3 failed its toolchain install on `403 Forbidden` from packages.microsoft.com (a source of the runner image, not one the build uses). If it comes back: STOP, with the `scripts/install-deps.sh` change that skips that source; no other workaround | - | the owner, 2026-12-12 (1.5 S17) |
| S18b (done: tag `v1.5` on `2c33083`, runs 49074670630, 49074685449, 49074699797) | The release: full, sharded and stress runs from `main`, then the tag `v1.5` | S18a | plan row S18 |

## 3. The Files app, later

None of these is in 1.5. Target "later" unless a milestone is named.

| Item | Prerequisites | Origin |
|---|---|---|
| Undo (done in 1.6a S3) | - | the owner, S12 (S18a list) |
| Undo of copies (Copy and Paste, Ctrl+drag, a drop that copies): the copy moved to the Trash, as Windows does; not undoable in 1.6a | 1.6a's undo | the owner, 2026-12-13 (decision 4 on the 1.6a plan) |
| Compress to ZIP | a ZIP writer (Madire's own, or an approved permissive library) | the owner, 2026-11-20 (note (13)) |
| Pin to sidebar / Unpin from sidebar (right-click on the sidebar's places), v1.6c | saved settings | note (13); the owner, 2026-12-10 (1.5 S17) |
| Copy path (Copy as path) | a text clipboard | note (13) |
| Select none; Invert selection | - | the owner, 2026-11-20 |
| Open Console here | the Console's start folder | note (13) |
| Options; Folder Options: start location, the same or its own window, single or double click, file name extensions SHOWN by default (security), the full path in the title bar, hide empty drives, protected system files | saved settings | the owner, 2026-11-20 |
| Sorting by Size, Type and Modified (name only in 1.5) | - | the owner, 2026-11-20; S11 Q1 |
| Icon sizes; Tiles, Content and compact views; item check boxes | - | the owner, 2026-11-20 |
| A details pane and a preview pane | - | the owner, 2026-11-20; plan section N |
| Tabs; search; filter | - | plan section N; the owner, 2026-11-20 |
| Share | networking | the owner, 2026-11-20 |
| The path bar's chevrons as icons; typing a path into the path bar | - | the owner, S12; plan section N |
| A Properties window (1.5 has the read-only info panel) | - | plan C5 and section N |
| Recent and frequent items, local only, with Clear history | - | the owner, 2026-11-20 |
| The CD card's Eject (This PC) | CD media | note (17); the owner, 2026-11-30 |
| The Console's Clear row in its menu | a clear safe from the desktop's thread | note (17); the owner, 2026-11-30 |
| Mouse integration (absolute pointer, no capture), optional | - | the owner, 2026-11-30 (S15e of the first draft dropped: the PS/2 mouse works on the owner's other laptop) |
| Task Manager (process list window: name, memory, end task) | the window interface (v1.6) | the owner, 2026-11-30 |
| Taskbar settings | Madire Settings (v1.6) | the owner, 2026-11-30 |
| Files sidebar scrolls when places and the This PC tree don't fit (was: later, with USB storage; now part of section 4's row "Scrolling wherever it is needed", 1.6b) | - | the owner, 2026-11-30 (1.5 S15c); the owner, 2027-01-02 |
| A friendlier `cd` error hint in the Console ("Did you mean 'Documents'?") | - | note (13) |
| Several Files windows | memory per window | plan section N |
| Typed names outside printable ASCII | keyboard layouts | plan section N; risk 57 |
| Watching folders: see section 8.10, row "Live refresh everywhere" | as there | as there |
| Saved desktop icon positions | - | plan section N; moved to 1.6a D1 (R-18); **done, TESTED c429590**: `fef13b4`, run 53036412636 |
| Per-volume `.Trash-$uid` folders; the `directorysizes` cache | more disks | plan section N |
| View and Sort by on the desktop (Refresh moved to S15, the owner, 2026-11-26; the taskbar's own menu moved to S15c, note (17)) | - | plan section N (the owner's screenshots); moved to 1.6a D2 (R-18); **done, TESTED 20648e5**: `07e8a43`, run 53079401201 |
| Optional byte-compare for cross-filesystem moves and their undo (today a cross-filesystem move checks that its copy walk finished with no link left out; its undo also checks the copy's kind and size, that the moved item's identity, size and time are unchanged, and (since 1.6a S3, the owner's must-fix of 2026-12-14) that nothing on the item's filesystem changed during the copy; neither compares the bytes the copy wrote with the item's) | - | the owner's rule with Q4 (1.6a S3, 2026-12-13) |

## 4. The Console

| Item | Target | Prerequisites | Origin |
|---|---|---|---|
| Tab completion of file and folder names | v1.6c (section 5; moved from S16, the owner, 2026-12-08) | - | the owner, 2026-11-20 |
| **A flexible Console window** (the variable console grid): resized by its edges and corners, maximised, snapped to half the screen, dragged by its title bar (works today), with a scroll bar at its right like Files' (today the wheel and Shift+PgUp / Shift+PgDn only); the text takes the window's new columns and rows, the lines already shown wrapped again, nothing of the last 1,000 lines lost; the typed line, the selection and Copy right at every size. The text screen without a desktop stays 80×25. Protected files it may need: `kernel/console/textbuf.c` and `lineedit.c` (80 columns, 25 rows and 71 typed characters are fixed there) | 1.6b W2, after W1 (plans/1.6.md R-32) | W1 (each window's memory) | the owner's answer 2 (1.5 plan); the owner, 2027-01-02 |
| **Scrolling wherever it is needed** (a rule for every window, page, panel and app): what does not fit can always be reached, by the wheel, a scroll bar that can be dragged, and the keys; nothing is cut off without a way to it. Have it today (this list is from reading the code, not yet tested): Files' list and grid, the Text Viewer, the Console (no bar); the M panel and the App grid turn pages. To do: the Console's bar; Files' sidebar and its This PC tree (section 3's row), This PC's cards and Properties checked at the smallest window; Settings' pages (none scrolls: the window is never smaller than they need); long menus, lists in dialogs and About checked at 200 %; the window interface for programs gives every program a ready scroll area, so Notepad, Picture Viewer and later apps don't each make their own. Each place is checked at the smallest window and at 200 % | 1.6b W2 (plans/1.6.md R-32): the list checked with the Console's step; the programs' scroll area with the window interface | the toolkit's scroll bar (1.5 S10) | the owner, 2027-01-02 |
| Keyboard polish (the gaps found 2026-10-16) | later; needs its own plan | - | post-1.0 note, not approved |

## 5. After 1.5 (the owner's order, 2026-12-07)

| Milestone | What | Prerequisites | Origin |
|---|---|---|---|
| v1.6b (the window interface, Display, Time & language), v1.6c (Personalization, Accessibility); Light mode and About done in 1.6a (S4b, S4c-2) | The window interface for programs (decision 14; its blockers: no FPU/SSE state saved, no `mmap`, no input-event system calls or window protocol) and Madire Settings: Light mode first (Light and Dark mode (Choose your mode: Light / Dark, as in Windows 11), saved per user, applied to the desktop, taskbar, M panel, menus, dialogs, Files, Console window frame and viewers; Dark stays the default until the owner decides at v1.6; the boot screen and splash stay dark. Needs a second colour table in the Design Guide and every static scene and contrast check in both modes (owner's request, 2026-12-07)); then Display; Time & language (date, time, time zone); About; Personalization (font choice, text size); Accessibility (pointer size and contrast) | - | the owner's proposal, 2026-11-20; the owner's order, 2026-12-07; plan section N; note (11) |
| v1.6c | The Console, moved from S16 (the owner, 2026-12-08): Tab completion of file and folder names (it completes command names only); shell quoting: the parser accepts "..." so quoted paths (Copy as path) work in the Console (`kernel/shell/parser.c` is protected: its full diff and the owner's approval when done) | - | the owner, 2026-11-20 and 2026-12-04; moved 2026-12-08 |
| v1.6c | The desktop's and Files' rename field commits the name when the focus leaves it (a click on a window or the taskbar), as Windows does; today it stays open until the next click on the desktop (audit item 1, early v1.6) | - | the owner, 2026-12-11 (1.5 S17's audit of the desktop's actions against Windows; no data lost) |
| v1.6c | An empty name in a rename field puts the old name back, as Windows does; today the field stays open (audit item 2, early v1.6) | - | the owner, 2026-12-11 (1.5 S17's audit of the desktop's actions against Windows; no data lost) |
| v1.6c | Rename selects the name without its extension, as Windows does (today the whole name: the owner's S13 decision, kept unless the owner changes it) (audit item 3) | - | the owner, 2026-12-11 (1.5 S17's audit of the desktop's actions against Windows; no data lost) |
| 1.6a D1 (R-18; was v1.6; done, TESTED c429590: `fef13b4`, run 53036412636) | Desktop icons dragged to a free spot and left there (today always arranged in the grid) (audit item 4) | - | the owner, 2026-12-11 (1.5 S17's audit of the desktop's actions against Windows; no data lost) |
| 1.6a D2 (done, TESTED 20648e5: `07e8a43`, run 53079401201) | A desktop icon keeps its place when it is renamed anywhere: in Files' window, at the Console (`mv`) and by an undo or redo of a rename (since D1 only the desktop's own rename field carries the place; renamed elsewhere, the item takes the first free cell); with a test: a QEMU session that renames a placed icon each of these ways and checks its cell (the "files: desk cells" line and the screen) | - | the owner, 2026-12-27 (D1's notes; was a known limitation of D1) |
| 1.6a D2 (done, TESTED 20648e5: `07e8a43`, run 53079401201) | A move of desktop icons, or its Ctrl+Z, refused while the Desktop folder cannot be read is said on the screen, not only in the system log (since D1 the icons snap back and `Files: desktop: the Desktop folder could not be read: nothing moved` is logged; the Trash icon's move likewise); with a test: the `deskfail` boot, a move and a Ctrl+Z while it fails, the message checked against the model's screen | - | the owner, 2026-12-27 (D1's second fresh-eyes review, item K) |
| 1.6a D2 (done, TESTED 20648e5: `07e8a43`, run 53079401201) | The taskbar's pins save waits while a copy, move or undo runs and is made when it ends, as the desktop's icon places save does since D1 (today its writes, outside the action's guard, can make a running action stop as "changed" or report its copies kept: the same pattern, from before D1); with a unit case: a pin added while a copy runs, the copy whole, the pins saved at its end | - | the owner, 2026-12-27 (D1's third fresh-eyes review, item 2) |
| 1.6a D2 (done, TESTED 20648e5: `07e8a43`, run 53079401201) | The desktop's waited places save (`files_app_poll`) waits for the Desktop folder's reading after an action (`!fa_dreading && !fa_dwant`); a unit case proves it (a save waiting while a reading is wanted: nothing saved in that pass, saved after the reading) with a mutation that removes the condition (since D1 no test fails without it; harmless: the reading's own save writes again) | - | the owner, 2026-12-27 (D1's fourth fresh-eyes review, LOW-1) |
| 1.6a D2 (done, TESTED 20648e5: `07e8a43`, run 53079401201) | The desktop's waited places save is made only while no desktop dialog is open (`fa_dlg == FA_DLG_NONE`), so its "Icon places not saved" message never replaces a dialog the user just opened (since D1 the window is one poll pass after the reading; no file is touched); with a unit case | - | the owner, 2026-12-27 (D1's fourth fresh-eyes review, LOW-2) |
| 1.6a D2 (done, TESTED 20648e5: `07e8a43`, run 53079401201) | Three small items from D1's fourth review: the waited save logs its first reason ("a move") instead of "after the action"; `ui_desklayout.h`'s version comment names the line feed among the bytes that end the version; the test's guard case (writer's fault) checks the message dialog is open before closing it | - | the owner, 2026-12-27 (D1's fourth fresh-eyes review, NITs) |
| to be decided | With Align icons to grid off, a change of the icons' size and back (Medium, Large, Medium) leaves touching icons where they were: the places of before the change kept until an icon is moved (since D2 one of two touching icons is moved aside at the larger size and stays there); with a unit case | - | D2's fresh-eyes review, LOW 3, 2027-01-01 |
| to be decided | A View setting changed while a copy, move or undo runs, and waiting to be saved, is kept if the Desktop folder's next reading fails (since D2 the next good reading takes the older settings from the places file again; no file is touched); and a sort or a move tried before the Desktop folder's first reading at a boot is not told "can't be read" | - | D2's fresh-eyes review, the rest of LOW 4 and a NIT, 2027-01-01 |
| to be decided | A rename field open on a desktop icon ends at every View change, Sort by and undo of a move, not only when its icon loses its cell (since D2 the field follows its icon, which may land under an open window while the desktop still has the keys; the file renamed is always the one the user chose); and New, File chosen with a field open does not open that field again after Enter; with unit cases | - | D2's second fresh-eyes review, LOW 1 and a NIT, 2027-01-01 |
| to be decided | With Align icons to grid off and more icons than the screen holds, a new file avoids the place of an icon not shown (since D2 it can take it, and that icon's place is left out of the places file, logged; the file itself is untouched) | - | D2's second fresh-eyes review, LOW 2, 2027-01-01 |
| to be decided | `desk_layout_free` stops searching for spots once one icon has none (its second loop goes on for every icon, though all go on the grid then: wasted time at each reading of a crowded, scattered desktop) | - | D2's second fresh-eyes review, LOW 3, 2027-01-01 |
| v1.6a (done in S2) | Type-to-select on the desktop: a letter selects the next icon starting with it, the same letter again the next one (cycling); a key on the empty desktop no longer opens the Console window (the behaviour since 1.3 changes here); the Console opens from the M panel's tile, the desktop's right-click row Open Console and **Ctrl+Alt+T** (new) (audit item 5) | - | the owner, 2026-12-11 (1.5 S17's audit of the desktop's actions against Windows; no data lost); moved to v1.6a's first items by the owner, 2026-12-13 (1.5 S18a) |
| v1.6a (done in S3) | **Ctrl+Z and Ctrl+Y: undo and redo** of moves, renames, new items (New Folder, New File) and Move to Trash; Delete permanently stays not undoable (its question already says so). A data-safety feature: v1.6a's plan gives it its own tests (both starting states: no window open and a window focused; a mutation check for every guard) (audit item 6) | - | the owner, 2026-12-11 (1.5 S17's audit of the desktop's actions against Windows; no data lost); moved to v1.6a's first items by the owner, 2026-12-13 (1.5 S18a) |
| v1.6c | Right-drag: on release a menu with Copy here, Move here, Cancel (audit item 7) | - | the owner, 2026-12-11 (1.5 S17's audit of the desktop's actions against Windows; no data lost) |
| v1.6c | Shift+drag onto the Trash: Windows deletes permanently after asking; Madire moves to the Trash (safer): kept unless the owner decides otherwise (audit item 8) | - | the owner, 2026-12-11 (1.5 S17's audit of the desktop's actions against Windows; no data lost) |
| v1.6c | Dragging items out of the Trash onto a folder or the desktop, as on Windows: the item moves to the drop place (restored there), its `.trashinfo` removed; a name clash asks "keep both?" as Restore does; Esc cancels; a drop into the Trash's own folders stays refused | - | the owner's decision Q6 of the S14 report (2026-11-26, then "later"); the owner, 2026-12-12: must be allowed, as Windows, with the desktop; in v1.6 (S18a decision 5) |
| v1.6c | Shift+F2 during an action shows "Another action is still running" (Shift+F2 counts as an action key, `files_app.c` `fa_action_key`); check whether Files' F2 ignores Shift and match it (a harmless extra message) | - | the owner, 2026-12-12 (1.5 S17: the second review's LOW 1) |
| v1.6c | During an action, the refusal written to Files' status line covers "Working... n items done" until the next progress update redraws it (cosmetic) | - | the owner, 2026-12-12 (1.5 S17: the second review's LOW 2) |
| v1.6c | Files showing `~/.local/share/Trash/files` as a plain folder (hidden files shown) accepts a drop as a move into it without an info file (through a folder row, and since S17 its empty space); such a drop handled as the Trash, or refused (not verified at run time) | - | the owner, 2026-12-11 (1.5 S17: the first review's LOW 3) |
| v1.6c | A marker on Files' taskbar button when Files is minimised with a question waiting | - | the owner, 2026-12-12 (1.5 S17: the second review's idea) |
| v1.6c | Shift during a drag forces a move between filesystems (today only Ctrl, which forces a copy) (audit item 9) | - | the owner, 2026-12-11 (1.5 S17's audit of the desktop's actions against Windows; no data lost) |
| v1.6c | Hover during a drag: hovering over a folder, or a taskbar button, opens it (audit item 10) | - | the owner, 2026-12-11 (1.5 S17's audit of the desktop's actions against Windows; no data lost) |
| v1.6c | Dropping onto the Console, the Text Viewer or About: opens the file or pastes its path, as Windows does (today refused, "nowhere") (audit item 11) | - | the owner, 2026-12-11 (1.5 S17's audit of the desktop's actions against Windows; no data lost) |
| v1.6c | The 64-item limit of a drag or a copy raised or removed (Windows has no fixed limit) (audit item 12) | - | the owner, 2026-12-11 (1.5 S17's audit of the desktop's actions against Windows; no data lost) |
| v1.6c | A paste clash asks Replace, Skip or Keep both, as Windows does (today always " 2", never overwritten) (audit item 13) | - | the owner, 2026-12-11 (1.5 S17's audit of the desktop's actions against Windows; no data lost) |
| v1.6a (done in S2) | Enter with nothing selected on the desktop does nothing, as Windows does (today it opens the Console window; changes with type-to-select) (audit item 14) | - | the owner, 2026-12-11 (1.5 S17's audit of the desktop's actions against Windows; no data lost); moved to v1.6a's first items by the owner, 2026-12-13 (1.5 S18a) |
| v1.6a (done in S1: part 8; static 734 s in run 53214350419) | Move one section out of the static shard and bring it back under about 880 s (stage 18a's sharded run 49070474272: 912 s; stage 17: 873 s; the v1.5 release's sharded run 49074685449 on `2c33083`: 873 s; the line 935 s, 85 % of the job's limit of 1,100 s) | - | the owner, 2026-12-13 (1.5 S18a) |
| v1.6a (done in S1) | regression.yml stress job: also hash build/madire-os.iso (sha256sum line 411); protected change, full diff and owner approval. (The v1.5 release's stress run 49074699797 built the ISO from the same 562 files, kernel and ELF as the other runs, but its job does not record the ISO hash.) | - | the owner, 2026-12-13 (1.5 S18b) |
| v1.6c | A log line when Ctrl+Alt+T cannot open the Console window (for example the window table full: `ui_wm_open` refuses in `desktop.c` `desk_console_key`); today nothing is logged (NIT 10) | - | the owner, 2026-12-13 (1.6 S2: the fresh-eyes review's NIT 10) |
| 1.6a S3b (done in S3b) | Apply the same change check to the forward cross-filesystem move: Paste of a cut item, or a drop that moves, into another filesystem deletes the item only if its filesystem's change count (`vfs_changes`) is the same as when the copy began, as undo's copy back does since 1.6a S3; otherwise the item is kept and the copy removed (today it checks only that the copy finished with no link left out: a change made meanwhile by another program is lost); and (F3 of S3's fresh-eyes review) the copy finds each file and its destination by path in separate holds, as in 1.5, so another program can swap an item between them: S3b checks, renames aside and deletes the moved item as undo's copy back does since S3's F1 fix | - | the owner, 2026-12-14 (1.6a S3's must-fix); the owner, 2026-12-17: stage S3b, right after S3 is TESTED; F3 added to it (the owner, 2026-12-17) |
| v1.6c | The desktop's message dialog holds three lines: a longer message of undo or of a move across filesystems (the item, where an old copy is kept, the pointer to dmesg) is cut with "..." at the end of its third line (the system log has it whole); give the dialog a fourth line or shorter texts for the desktop (LOW) | - | 1.6a S3b (found by its desktop case, `test_move_xfs_desk`; the same in S3's undo messages); the owner, 2026-12-18 (accepted) |
| v1.6c | A copy or move into Live mode's or Disk mode's `/tmp` of a file larger than 2 MiB (the RAM filesystem's limit per file) says "Can't paste '<name>': error 27." (EFBIG, no text for it); the message says in plain words that the file is too large for /tmp, for example "Can't paste '<name>': it is too large for /tmp (2 MiB at most per file)." (LOW; from 1.5; nothing is lost: the copy stops, the source stays) | - | 1.6a S3b (found by its first QEMU session U5); the owner, 2026-12-18 (accepted, the plain-words message added) |
| v1.6c | A move across filesystems whose items were both skipped as changed and skipped because their name appeared meanwhile: its message counts only the changed ones (each skip is in the system log); say both counts (LOW) | - | 1.6a S3b; the owner, 2026-12-18 (accepted) |
| v1.6c | A move across filesystems whose copy meets an item another program made inside its temporary folder (the walk's EEXIST) leaves that folder under its hidden name `.madire-move-<k>` in the target folder (logged only), so the other program's item is not visible in Files; give it a visible name, "<name> (partial copy by move)", and say so (LOW finding 3; nothing is lost) | - | 1.6a S3b (its fresh-eyes review) |
| v1.6c | A move across filesystems that stops for its own error (or whose final rename fails) shows only the error, while a temporary copy kept under a visible name ("(partial copy by move)", its filesystem changed meanwhile) is named in the system log only; add the kept line to the message (LOW finding 4) | - | 1.6a S3b (its fresh-eyes review) |
| v1.6c | A move across filesystems whose source cannot be renamed aside (no hidden name free, the source read-only, the path too long) counts the item as moved and records it for Undo with the source still in place, and says "Moved '<name>', but its old copy was kept."; a later Undo skips it as taken (safe, but confusing): say why and record nothing, with unit cases for this path and a failed final rename (LOW finding 5) | - | 1.6a S3b (its fresh-eyes review) |
| v1.6c | A paste of a cut that ends early (an error stops it, Files is closed, or Shut down) keeps the whole cut, items already moved included: the next Paste stops at the first moved item ("Can't paste '<name>'", it is gone), so the items not yet moved cannot be retried from the cut (and a new item made since at a moved item's old path would be pasted); keep only the items not moved (`files_clip_keep` with the skipped bits and every item from the one in progress on) (as before S3c; nothing lost) (LOW finding 1) | - | 1.6a S3c (its fresh-eyes review) |
| v1.6c | A cut kept after a move's skipped items is said only in Files' message panel ("Paste again to try again"; the owner's decision 2, 18 Dec 2026): a move whose only skips are names taken (Files' status line "<n> items skipped: ...") and the desktop's dialog give no hint (Paste stays on; the log says "the cut is kept") (LOW findings 2 and 6) | - | 1.6a S3c (its fresh-eyes review) |
| v1.6c | Files shows every -FS_EBUSY as "another program changed it" (its own guards); the VFS also returns EBUSY for a mount point or `/`: give the guards' refusal its own internal code so a real EBUSY keeps its own text (LOW finding 6; no known path reaches it today) | - | 1.6a S3b (its fresh-eyes review) |
| v1.6c | The splash's hint "Press Ctrl+Alt+T to open the Console" on the path where the desktop refuses to start (`desk_refuse_splash`, for example no layout for the screen): check what the chord does there and make the hint true on that path, or show another one (NIT 11) | - | the owner, 2026-12-13 (1.6 S2: the fresh-eyes review's NIT 11) |
| v1.6c | Several file operations at once, as Windows does: a queue of actions (each with its progress, paused or cancelled on its own), Files and the desktop fully usable during a copy (today one action at a time, note (20); the others refused with a message) | the window interface | the owner, 2026-12-11 (1.5 S17's fresh-eyes review) |
| v1.6c | A drop onto a drive's card in This PC copies or moves into that drive's root, as Windows does (today every drop in This PC is refused, "nowhere") | - | the owner, 2026-12-11 (1.5 S17's fresh-eyes review) |
| v1.6a (done in S4b and S4c-2: Home, Colours with Light and Dark and eight accents, Background, Desktop, About); **1.6b**: Display, Time & language, the custom colours, the accent on the taskbar and title bars; **1.6c R5**: the search | Madire Settings (the owner's scope, 2026-12-08): the Settings app (Windows-style layout: Home, "Find a setting" search, categories left, pages right; a category appears only when it works), Personalization > Colours (Light/Dark first, accent colour grid and custom colour, accent on taskbar and title bars), Background as a solid colour (colour grid, custom colour), Display (resolution, scale), Time & language (date, time, time zone, 12/24-hour, date format), System > About. Saved in ~/.config/madire/ (new file then rename; kept in Disk mode, defaults in Live mode) | v1.6's window interface | the owner, 2026-12-08 |
| v1.6c (was v1.6b; other rows still name it "v1.6b, Madire Settings, second part") | Madire Settings, second part (the owner's scope, 2026-12-08): picture backgrounds (built-in Madire original wallpapers, Browse, fit Fill/Fit/Stretch/Tile/Center/Span, slideshow; an image reader such as stb_image only with a licence check and the owner's approval), Themes (current theme, save, choose: background, colour, pointer), Fonts (font and text size), Start (M panel) and Taskbar options, Accessibility (pointer size and colour, text size, high contrast, key repeat), Devices (pointer speed, double-click speed, wheel lines, swap buttons, Num Lock at start), Storage, Power (Power... action, ask before shutting down). Saved in ~/.config/madire/ as v1.6a. Settings > Personalization > Start: panel size option (Default = Windows 11 size 640 x 720 dp; Compact about 520 x 560 dp), with pages recomputed for the chosen size. Added from the owner's Settings screenshots of 2026-12-12 (features only, Madire's own look, a row only when it works): Fonts lists the installed fonts with a sample text each, and adds a font dropped onto it; Start (M panel) switches: the app list, recently added, most used, full screen; Taskbar: auto-hide, small buttons, position (bottom, top, left, right), combine buttons (always, when full, never). | v1.6a | the owner, 2026-12-08; the owner, 2026-12-12 (S18a) |
| v1.6b | Screenshot, Madire's screenshot app: the whole screen, one window or an area chosen with the pointer, also from the Print Screen key; saved to `~/Pictures/Screenshots`; the PNG writer: the builder proposes a permissive library (for example stb_image_write), its licence and official repository checked, for the owner's approval (AGENTS.md section 11 item 2); copying a screenshot waits for an image clipboard (section 6); beside Picture Viewer, so a screenshot opens at once | v1.6a; the PNG writer's approval | the owner, 2026-12-12 (S18a) |
| 1.6a R4 (closed: R4's TESTED report's 4x crops of Files' sidebar and list at Subtle, Medium and Strong show no dark fringe; the owner's decision B, 27 Dec 2026) | Translucent windows' text edges: only a window's exact `surface.window` and `surface.side` pixels are blended with the wallpaper; the anti-aliased edge pixels of its text and icons stay mixed with the opaque surface, a faint dark fringe on the lighter blended surface. Judge it in R4's side-by-side images at each strength; if it shows, blend by the distance from the surface colour | 1.6a R3's see-through (ui_window_see_through) | the fresh-eyes review of 1.6a R3-2 (LOW), 2026-12-25 |
| later (the owner's decision) | Files background blended as painted (removes text-edge fringe; look change for owner decision with side-by-side images): Files' `surface.window` and `surface.side` fills drawn already mixed with the backdrop, so its text and icon edges mix over the blended background (the R4-1 report's option (c): no second pass, about 131-135 ms instead of 149 ms in WSL; not pixel-identical to today's picture, so the model and the screens change with it) | the owner's decision with side-by-side images | the owner, 2026-12-25 (R4-1 report: not now) |
| 1.6a S4c (done in S4c-2: the grip is set again at each resize and maximise, and with no free part nothing moves the window; moved from R4: S4c rebuilds Files' header; the owner's decision C on R4's report, 27 Dec 2026) | Files' header grip: the grip (the header's free part) is set again at each paint, so between a resize or maximise and the next paint a press can use the old one (briefly covering the path field); with no grip at all (not reachable at 480 dp today) the whole header left of the buttons moves the window, Back, Forward and Up included. Set it in the resize and maximise paths too, and fall back to no move area | - | the fresh-eyes review of 1.6a R3-2 (LOW), 2026-12-25 |
| 1.6c R6 (the animation engine) | The floating taskbar's magnify snaps back to rest when the number of tiles changes while the pointer is over the bar (a window opened or closed from the keyboard, a pin added): `dock_set_items` puts every size back at once, so the tiles jump and grow again on the next move. Keep the sizes of the items that stay and ease to the new targets | - | the fresh-eyes review of 1.6a R4-2c (LOW), 2026-12-26 |
| 1.6c R6 (the animation engine) | The magnify's anchor: moving to a neighbouring tile moves the anchor to it at once, so the row shifts by up to about 13 px at the Medium step before the ease catches up; and the fit of tiles into the bar assumes the extra width splits evenly on both sides, so at the Large step at 800x600 with a full taskbar the bar can come about 2 px into its 60 px margin (cosmetic; Medium is inside). Ease the anchor too, and fit by the worst side | - | the fresh-eyes review of 1.6a R4-2c (LOW and design), 2026-12-26 |
| 1.6c R6 (the animation engine) | The anti-aliased corners' coverage (`ui_fx_corner_count`) is computed again for every corner pixel of every draw: 66 % of test_ui_desktop's clock case, and part of every taskbar redraw (magnify-step 3.8 ms on Actions). Cache it per radius (one table of R x R values, the same pixels) | - | 1.6a R4-2c-3's measurement of part static's growth, 2026-12-26 |
| 1.6c R6 (with the dock's overflow; moved from R4-3, which added no overflow button: R4's TESTED report) | The name plate of a taskbar slot that does not fit (the desktop shows fewer buttons than there are, "no room for more") is placed at the screen's left margin (8 dp) when it is asked for by the keyboard; give such a slot no plate, or the plate of an overflow button once R4-3 adds one | - | the fresh-eyes review of 1.6a R4-2c (NIT), 2026-12-26 |
| 1.6c R6 (the animation engine, which reworks the dock's easing; moved from R4-3: R4's TESTED report) | The desktop's settling of the dock for each pointer packet (`desk_dock_settle` in desktop.c) is proven connected only by QEMU (part 6's Pin section and part 10's N1), not by a unit case: move the step into a core the unit suites build and test it there; with it, a unit check that `dock_hot_at` gives the same tile after `dock_set_hot` of its own result at every step (Large included), so the loop's cap of 8 is never reached | - | the second fresh-eyes review of 1.6a R4-2c (LOW), 2026-12-26 |
| 1.6c R5 | `desk_state_start` (desktop.c) maps the search state page each time the desktop starts; started twice, the second `paging_map` fails, the page is freed and "search off (no memory)" is logged, though search goes on from the first page (safe, as `desk_fx_start`'s same pattern). Skip it when already mapped, or note that the desktop starts once | - | the fresh-eyes review of 1.6a R4-3b (LOW), 2026-12-27 |
| 1.6c R5 (with Settings > Taskbar) | Console can be unpinned and pinned back (a right-click on its tile, and Settings > Taskbar); Files stays a fixed tile. This changes R4-2's "Unpin greyed" for Console (Design Guide section 10, the taskbar: "Files and Console are fixed (always first; their Unpin greyed)") from R5 on | Settings > Taskbar (R5) | the owner, 2026-12-27 (R4's report) |
| 1.6c R5 (with the M panel's styles) | A panel shorter than its fixed parts (the search, heading, dots and footer: 224 dp) leaves the grid 0 high but `ui_menu_panel_fit` still gives it one row, drawn over the dots and footer; not reachable at the supported modes (800x600 and up), and R5's styles change the parts. Give the grid no row, or drop the dots first | R5's styles | the fresh-eyes review of 1.6a R4-3b (NIT), 2026-12-27 |
| 1.6a D2 (moved from D1, the owner, 2026-12-27; done, TESTED 20648e5: `07e8a43`, run 53079401201) | The taskbar's pin list still accepts "Files" and "Console" in memory (`pins_add` with apps allowed; only the greyed menu row stops it), although the fixed tiles hold them and a read drops them; refuse them where a taskbar pin is added (harmless now: dropped at the next read); with a unit case and a mutation | - | the second fresh-eyes review of 1.6a R4-2c (NIT), 2026-12-26 |
| 1.6a S4b (done in S4b: both edges come from the colour table, `#0F1B2D` at 0.50 and at 0.40 in Light, white at 0.40 in Dark as before; the Design Guide, section 19) | Light mode's two white highlights: the M button's edge (`desktop_core.h`, white at 0.40, since R1) and Files' path field edge (`surface.side` mixed with white at 0.40, R3) are fixed colours, not tokens (part 8's S4a scan does not search for white as a number: it equals every 24-bit mask); decide their Light mode colours | S4b | 1.6a R3-2, 2026-12-25 |
| 1.6a S4c (done in S4c-1: the band is `accent.2` in both themes, at worst 4.10 in Dark and 4.78 in Light over five modes, checked by part static's band check; the two icons are left as they are, allowed by their edge) | The desktop's box-selection band in Dark: its contrast over the brightest part of the Glow wallpaper is 2.29 (computed in S4b's pre-code work, 1024x768 and 800x600); it must be at least 3:1 there, with a check on the bare wallpaper (Light's band is 3.62). In the same place the Dark folder icon is 2.88 and the Trash icon 2.62: allowed by the Design Guide's rule for icons with a `bg.deep` edge, listed here so that S4c looks at them together | - | the owner, 2027-01-01 (S4b's pre-code report, question 9) |
| 1.6a S4c (done in S4c-1) | Smooth the Dark wallpaper logo's colour steps (same method as Light), done together with the Dark selection-band contrast fix so Dark references change once. | S4b (the method) | the owner, 2027-01-01 (S4b) |
| 1.6a S4c (done in S4c-2; for the release notes' Known limitations) | Before S4c-2, a damaged, too-big, later-version or hand-replaced desktop-layout file could be overwritten; fixed in S4c-2 (never released). | - | S4c-2's fresh-eyes review (F1); the owner, 2027-01-01 |
| 1.6b | The taskbar's pins changed while a file action runs (their save waits since D2) are not saved if the computer is shut down or restarted before it ends; the settings' and the icon places' waiting saves are since S4c-2 (`files_app_end`): add the pins to it, with a test | - | found in S4c-2 (F3), 2027-01-01 |
| 1.6a S5 (done in S5-1: an earlier copy is never replaced; the next ones are `desktop-layout.damaged-2` to `-9`; same bytes are not copied twice) | Data safety, practically unreachable: a half-made copy of a file named `desktop-layout` that Files left in `~/.config/madire` (its removal failed at Shut down, or the power was cut during the paste) is known as such only until the restart (`fa_left`); after it, it is judged damaged, and the next save copies it over an earlier `desktop-layout.damaged`. Keep an earlier damaged copy under a second name, or never replace it, with a test that goes on past the restart | - | the fourth fresh-eyes review of S4c-2 (B1), 2027-01-01 |
| 1.6a S5 (done in S5-1: the failed removal is logged and recorded in `fa_fs_unlink`, for every caller) | Data safety, practically unreachable (two failures in a row): a copy that fails by itself (`files_core.c`: a read error or a full disk in a later piece) removes its half-made file and ignores the result: a removal that fails too is not logged and not known to the saves (`fa_left`), so for a file named `desktop-layout` the same can happen as in the row above. Report the result, log it and record it | - | the fourth fresh-eyes review of S4c-2 (B2; the ignored result is older than S4c-2), 2027-01-01 |
| 1.6a S5 (done in S5-1: `fa_replace` looks at both, also for the damaged file's copy) | Data safety, practically unreachable, older than S4c-2: between a save's read-back and its rename another program could open Madire's own `desktop-layout.new` or `settings.new` and write into it: `fa_replace` compares which file it is, not whether it is open or its bytes. Look at both in the same hold of the lock | - | the fourth fresh-eyes review of S4c-2 (B3), 2027-01-01 |
| 1.6b | Small ones in the saves: the pins' save (`fa_pins_save_to`) calls a short write a disk error instead of going on, and removes a `pins.new` that a program has open (the icon places' and the settings' saves don't since S4c-2); after three tries on a layout file that changes each time, the message says "Restart to use it" also when the file is damaged, or when it was Madire's own `.new` file that another program changed each time; "all nine names are taken" is also logged when a copy's name can't be read | with the pins' row above | the fourth fresh-eyes review of S4c-2 (C5, C7), 2027-01-01; S5-1's review (two NITs), 2027-01-02 |
| **1.6b's first step, before W1** (the owner, 2027-01-02; one of 1.6a's Known limitations) | Data safety, unlikely by hand: `kernel.c`'s `idle_loop` handles every waiting key before every waiting mouse packet, so a key pressed right after a click can be handled before the click (a very quick Delete after clicking another icon can move the item selected before it to the Trash; Undo brings it back). Handle both in the order they came, by one order number shared by the two queues (protected: `drivers/`, `kernel/input/`; the plan must name them), with a test | - | 1.6a S5's pre-code report (B4); the owner, 2027-01-01 |
| **1.6b's first step, next to the row above (B4)** (the owner, 2027-01-02; one of 1.6a's Known limitations) | Data safety, a kept copy can always be found: `dmesg` shows long lines whole (today `logbuf_fit` cuts each at 79 characters); the log lines about a kept copy put its path first; and Madire's own desktop messages about a kept copy name it (file name and folder) within their three lines, never sending the user to `dmesg` to find it (today "full path: dmesg" and "each is named in the system log (dmesg)", `files_app.c`). Tested with a long path | - | 1.6a S7's review; the owner, 2027-01-02 |
| 1.6b (for 1.6a's Known limitations) | Nothing lost: make a New Folder, rename it, undo both (Ctrl+Z twice), then redo both: the folder comes back, but the redo of its rename is refused ("Can't redo Rename: every item was changed or removed since"), because the folder made again is a new one to the history. Let a redo that makes an item again give its new identity to the later entries about it, with a test | - | 1.6a S5-2's replay (B5), 2027-01-02 |
| 1.6a S6 (done, 2027-01-02) | The v1.5 release ISO becomes `MadireOS-Test`'s resting medium: the script's defaults change from v1.4's to `f43755c9f39ee8690683a095a166dea3d7e66f56b1f4b07a1001e7f4cd8b12a3` (2,129,920 bytes; on the work laptop `madire-os-x86_64.iso` in the user's Downloads folder). Checked 2027-01-01: the owner's file, the GitHub release asset and a rebuild of `2c33083` with gcc 13.3 are the same bytes. The owner started it once by hand in S6: the desktop appeared, About says version 1.5 | - | the owner, 2027-01-01 |
| to be decided (the owner's choice after 1.6a's documents; a plan change and its own pre-code report first) | **Clearer glass** (the owner, 2 Jan 2027: "the strong one can be clear see through (glass)"; "like volume control"): (1) a clearer Strong, the look the owner chose from test pictures: windows at 102 of 256 over the sharp wallpaper, so about 60 % of it shows through, instead of 160 of 256 over the blurred copy; (2) the strength set by the user with a slider in Settings > Colours, in place of Subtle, Medium and Strong. What it needs, from a first calculation (not evidence): two Dark text colours made brighter to stay at 4.5:1 (`text.muted2` #8B9BB4, for example #9AA9C0; `danger.text` #F36D6D, for example #FFA3AC), Light's faint grey a little darker (its limit over the sharp wallpaper is 107), the edges of tiles and controls (3:1) and the speed measured again, a new form of the `glass=` line in the `settings` file that still reads today's three words, and a change to plan R-11. The glass shows the wallpaper, not the windows behind | - | the owner, 2027-01-02 (1.6a S7) |
| v1.6c (with user wallpapers) | Desktop contrast on any wallpaper: the desktop icons' names and icons, the selection plate and its `accent.2` edge (1 dp at 0.75 since 1.6a R3) are checked today against the Glow wallpaper only (part 10's labels check). With user-chosen wallpapers, re-check them against the chosen picture; where a picture makes one fail (names under 4.5:1, icons or the plate edge under 3:1), darken the plate or add a soft shadow automatically, so every pair passes on any wallpaper | the picture backgrounds (this section, row "v1.6c", Madire Settings, second part); 1.6a R3's labels check | the owner, 2026-12-25 (1.6a R3-2) |
| later (with their milestones) | Settings, later (the owner, 2026-12-08): transparency effects, accent from background, internet pictures (v1.9), Lock screen and Sign-in (v2.0 or later; section 8.2), Network (v1.9), Accounts (v2.0), Privacy & security, Sound, Bluetooth & devices, Apps and more themes (Store), Updates, Developer, Battery and sleep, web help links. The owner's Windows Personalization screenshots are a local feature-only reference for v1.6's design session: never committed, Madire's own look. Also later (the owner, 2026-12-12): Lock screen, Sounds, Transparency and pointer choices (the pointer-choice row in `docs/pointers.md`). Left out of Settings (the owner, 2026-12-12): store links, help from the web, Get help, Give feedback, an account and sign-in banner, suggestions in the M panel, online daily pictures | v1.6c | the owner, 2026-12-08; the owner, 2026-12-12 (S18a) |
| after v1.6 | The website: GitHub Pages from this repository, on the owner's light-blue design concept; Download on the `releases/latest/download/<file>` link (so every release's ISO keeps one fixed file name, from S18b on); a founder section; GitHub Sponsors | v1.6; S18b's fixed ISO name | the owner, 2026-12-12 (S18a decision 4) |
| v1.7 | UEFI boot | v1.6 | the owner's proposal, 2026-11-20; the owner's order, 2026-12-07 |
| v1.8 | The installer (virtual disks only, AGENTS.md section 6; needs UEFI) | v1.7 | the owner's proposal, 2026-11-20; the owner's order, 2026-12-07 |
| v1.9 | Networking (lwIP behind Madire's own socket layer, only with the owner's approval of the library) | v1.8 | the owner's proposal, 2026-11-20 |
| v2.0 | Users, login, Lock, permissions | v1.9 | the owner's proposal, 2026-11-20; plan section N |
| before real-hardware boot | [0.10] userspin expects RFLAGS.RF clear in the interrupt frame; QEMU 10.2.1 sets it. Check against the Intel/AMD manuals and VirtualBox whether the check is too strict. | - | the owner, 2026-12-13 (1.6 S2: part 2 failed only this check in the WSL pre-check on QEMU 10.2.1; Actions' QEMU 8.2.2 passes it) |
| WSL pre-check (a WSL-side adaptation proposed later) | Part 7's three `[1.4]` ext2 revision 0 checks fail in the WSL pre-check only: WSL's `mke2fs` no longer has the `-r` option (revision 0 images); Actions passes them. Propose a WSL-side adaptation (for example a revision 0 image made another way in WSL), never a change to Actions' checks | - | the owner, 2026-12-27 (R4's report: part 7 in R4-3b's WSL pre-check) |
| before real-hardware boot | [0.7] qemu32 wrote an empty serial log once on WSL QEMU 10.2.1 (passed 3/3 on rerun; Actions QEMU 8.2.2 passes) — watch, check on real hardware (S3c, 18 Dec 2026) | - | the owner, 2026-12-18 (1.6 S3c's WSL pre-check) |
| 1.6a R1 (done in R1's commit: a TSC deadline of 100 ticks (1 s; 4 ticks first, raised after R1's fresh-eyes review: a late tick under TCG), `tests/unit/test_perf_probe.c`, mutation R1-m5) | The perf probe's frame loops wait for the next timer tick with no time limit (`perf_probe.c`, `pp_frames_loop`): if the PIT stopped after the calibration, a test=perf boot would hang until part 8's 240 s limit, failing only the format check, with no hint why; bound the wait (a TSC deadline of a few ticks) and log "perf: <loop> skipped (timer stopped)" when R1 moves the probe onto R1's real operations (test boots only; no user effect) (LOW finding 1) | - | 1.6a R0 (its fresh-eyes review) |
| 1.6c R6 (not done in 1.6a) | Two log lines keep their pre-R1 wording although R1 put the splash and the desktop on the Glow wallpaper with a faint large logo: `Desktop: shown on ... : the wallpaper with the M, the taskbar, ...` (`desktop.c`) and `Splash: handed over to the desktop: the M kept, the splash's text gone` (`splash.c`); many checks in parts 1, 2, 3 and 8 match them exactly, so R1 kept them (no check text changed for wording only). Reword both, with every check that reads them, when R3 or R6 (the handover) changes these checks anyway | - | 1.6a R1 |
| 1.6a R4 (done: decided on R4's pre-code report, Strong 0.625, 160 of 256; moved from R3 by the owner's decision Q6 on R1b) | The translucent taskbar (alpha 225 of 256 over the wallpaper) differs from an opaque one by only 1-2 levels over the Glow's dark bottom (for example #091325 against #081123): measured, barely visible. Re-judge the strength with the owner when R3 makes the windows translucent (Q3) and the Glow is seen under them. **1.6a R1b's starting proposal (the owner's decision Q6, 18 Dec 2026: no value changed in R1b):** Subtle 0.80 (205), Medium 0.65 (166, the default), Strong 0.50 (128): 6 / 9 / 12 levels of the Glow along today's bar against R1's 3, every pair passing (text at least 16.81, muted 6.24, accent 4.91; the M edge's worst stays 3.60 on the pressed cell); even alpha 0 shows only about 26 levels over the Glow's bottom. Decided with the owner after R4's floating taskbar, on its images | - | 1.6a R1 (its measured composites); 1.6a R1b's pre-code report (images in madire-evidence) |
| to be decided (not done in 1.6a) | `tests/desktopdump.c`'s table of translucent fills (`UI_TRACE_UNDER`) maps a pair's background back to its token by colour alone: an opaque pixel elsewhere with exactly a translucent fill's colour would be judged against that token. Key it on the position (or record it only inside the fill) when R3's translucent windows add more such fills (tests only; no user effect) (LOW finding 4) | - | 1.6a R1 (its fresh-eyes review) |
| watch | Part 7's stage-15d boot now stops QEMU right after its `d18-done` line (`boot_line_steps`, `qemu_stop`), without `boot_text`'s 2 s wait: a guest write still in flight would be cut. The home folders are written before `System ready.`, so none is expected; a cut write would fail part 7's `e2fsck` and `debugfs` checks, never pass them. Watch part 7 (tests only) (LOW finding 5) | - | 1.6a R1 (its fresh-eyes review) |
| owner's choice | The desktop's windows layer draws the windows under the top one only around the top window's solid part (1.6a R3's speed-up, `desktop.c` `windows_layer`, `desk_occ_z`); a host test drawing two or three overlapping windows (with and without a surface, the Console's selection, a minimised one on top) with and without that skip, comparing the buffers, would prove it apart from the QEMU screens with overlapping windows that cover it today (tests only; no user effect) (MEDIUM finding M1) | - | 1.6a R3-1 (its fresh-eyes review) |

## 6. Later milestones

| Item | Prerequisites | Origin |
|---|---|---|
| Fonts: a proportional UI font from an OFL family (such as Inter or Noto Sans), a permissive rasterizer (such as stb_truetype), each with the owner's approval; never Microsoft fonts | 1.6a R2 (done: Inter and stb_truetype) | the owner, 2026-11-20 |
| A full start menu: pinned apps, search, recent items | 1.6a R4 (pinned apps, the search of app names and the App grid done); 1.6c (the rest) | the owner, 2026-11-20 |
| Updates; Madire Store | networking, installer | the owner, 2026-11-20 |
| A browser path | networking, window interface | the owner, 2026-11-20 |
| Sound; media apps: Music (the audio milestone), Video (the audio and video milestone) (PipeWire and WirePlumber as library candidates, note (8)); Picture Viewer moved to v1.6b (the apps order in [roadmap.md](roadmap.md)) | window interface; audio drivers | the owner, 2026-11-20; note (8); the owner, 2026-12-12 (the apps order) |
| USB, Wi-Fi, Bluetooth | drivers | the owner, 2026-11-20 |
| Drag and drop onto a USB drive follows note (14)/(19): another filesystem copies, write-protected refuses. | USB storage | the owner, 2026-12-10 (1.5 S17) |
| Pins to items on removable drives: when the drive is absent, show the pin as not available instead of dropping it (M panel and taskbar pins); decide with USB. | USB storage | the owner, 2026-12-05 (1.5 S15e) |
| The Madire Calculator (Standard, Scientific, Financial) | window interface; the musl C library (the owner's apps order) | 1.3 checkpoint; plan section N; the owner, 2026-12-12 |
| Notepad (the first app, v1.6b: the window interface's first program) | v1.6b's window interface | the owner, 2026-12-12 (the apps order) |
| Picture Viewer (v1.6b; an image decoder such as stb_image only after a licence check and the owner's approval) | v1.6b's window interface | the owner, 2026-12-12 (the apps order) |
| Screenshot: copy a screenshot (to paste it into another app) | an image clipboard | the owner, 2026-12-12 (S18a) |
| Enterprise directory and sign-in (v2.x): LDAP and Kerberos clients, Active Directory domain join, Settings -> Accounts -> Access work or school | networking, musl/POSIX, users and permissions, true UTC time, TLS | note (5) |
| The Madire Linux environment (Debian or Kali userlands from the Console) | Linux compatibility layer, networking, users (root), installer, packet capture | note (10) |
| Linux GUI app compatibility (a Wayland compositor) | musl/POSIX, window interface, shared memory, input and font stacks | note (8) |
| Android apps (a VM route or a container route; AOSP only; LineageOS may be studied as an AOSP-based reference) | networking, users and permissions, installer | note (9) |
| The Madire Security Platform | the Linux environment | note (10) |
| Real-hardware boot | UEFI, drivers | the owner, 2026-11-20 |
| A phone version | the desktop completion gate (section 1): every desktop item done or deferred by the owner in writing | the owner, 2026-11-20 |
| Lock and Sleep (full ACPI, an AML interpreter; any ACPI library only after a licence check and approval) | users; ACPI | plan section N |
| Disk reads outside the VFS lock (interrupt-driven AHCI) | - | plan C1 and section N |
| True UTC file times (risk 35's option B; the RTC kept on local time for dual boot) | Settings' time zone | 1.4 risk 35; plan section J |
| The splash's contrast (a 1.3 follow-up) | - | plan section J |
| Risk 13 (VirtualBox boots): open; 30 more boots in S17 | - | plan section J |

### The Madire Security Platform: Madire Defender (docs only; the owner, 2026-11-28)

"Madire Defender + Madire Defender Server ('Madire for Business', after v2.0).
Local Defender (each device): enforces signed policy on the device, also offline; browser upload controls per site
(Allow; Allow, no uploads - file picker, drag-and-drop, file paste; Read-only - also limits large text paste; Warn -
confirm + log; Block); file, download and USB checks; always tells the user what was blocked and why; local log the
user can view.
Defender Server (central): admin writes policy, signs it with the company key, pushes it to enrolled devices; urgent
push to all; receives reports of blocked events (facts only - never file contents or typed text); self-hosted option.
Rules: managed mode only (company-enrolled devices); personal devices are never controlled; open, readable policy
format for audit trails; honest limit - reduces risk, does not stop every leak.
Depends on: Browser, Networking (v1.9), Users and permissions (v2.0), a signing system, a separate server app."

## 7. Standards still to write (S18a)

None left: `docs/shortcuts.md` and `docs/pointers.md` were written in 1.5 stage 18a.

## 8. Complete feature backlog (18 Dec 2026)

The owner's complete feature list of 18 Dec 2026 (1.6a S3c's docs commit), one row per item, grouped. Where a row above already holds an item, this list points to it ("see section N, row ...") and does not repeat it; the row above stays the one that is updated. **Target:** a milestone or a stage. **Status:** planned (a milestone is chosen), in refresh R# (a stage of the desktop refresh, [plans/1.6.md](plans/1.6.md) C7: R0-R4 in 1.6a, R5-R9 in 1.6c (refresh part 2)), or later (no milestone yet). Every item shows in the interface only once it works (C7, R-7: unbuilt features stay hidden). "Protected" means AGENTS.md section 4: its full diff and the owner's approval first.

### 8.1 Input

| Item | Target | Depends on | Status |
|---|---|---|---|
| Natural scrolling for the wheel (Settings > Devices) | 1.6c R5 | the wheel (IntelliMouse mode, 1.5 S7); Settings (S4c) | in refresh R5 |
| Pointer speed (3 steps over a gain table) and acceleration ("precise pointing" turns it off); also in section 5, row "v1.6b, Madire Settings, second part" (Devices) | 1.6c R5 (C7.5) | Settings (S4c); `pointer_core`, not `drivers/` | in refresh R5 |
| Double-click speed; also in section 5, row "v1.6b, Madire Settings, second part" (Devices) | 1.6c R5 | Settings (S4c) | in refresh R5 |
| Wheel lines: see section 5, row "v1.6b, Madire Settings, second part" (Devices) | 1.6c | Settings (S4c) | planned |
| Swap buttons; also in section 5, row "v1.6b, Madire Settings, second part" (Devices) | 1.6c R5 | Settings (S4c) | in refresh R5 |
| Key repeat rate and delay: see section 5, row "v1.6b, Madire Settings, second part" (Accessibility: key repeat) | 1.6c | Settings (S4c); the keyboard's typematic command is in `drivers/keyboard/` (protected) | planned |
| Keyboard layouts and a layout switcher | later | `drivers/keyboard/scancode.c` (protected); typed text outside ASCII (section 3, row "Typed names outside printable ASCII"; Inter's Latin-1 glyphs, R2); section 4, row "Keyboard polish" | later |
| Caps Lock and Num Lock indicator on the screen | later | the keyboard's LED state (`drivers/keyboard/ps2leds.c`, read only); the status button (R4) or a notification (R8) | later |
| On-screen keyboard | later | the window interface (1.6b); the touch screen | later |
| Touchpad driver: PS/2 Synaptics or ELAN, and I2C-HID | a driver milestone of its own | `drivers/` (protected, its own plan); I2C-HID needs ACPI and an I2C controller driver; QEMU has no touchpad (design report D5) | later |
| Settings > Touchpad, the page (the rows below; read from the owner's concept for features only, never its code) | with the touchpad driver | the touchpad driver; Settings (S4c) | later |
| Touchpad: tracking speed (slow, normal, fast) | with the touchpad driver | the touchpad driver | later |
| Touchpad: tap to click | with the touchpad driver | the touchpad driver | later |
| Touchpad: right-click (two fingers, the bottom-right corner, or off) | with the touchpad driver | the touchpad driver | later |
| Touchpad: middle click (a three-finger tap) | with the touchpad driver | the touchpad driver | later |
| Touchpad: ignore the touchpad while typing | with the touchpad driver | the touchpad driver | later |
| Touchpad: turn off the touchpad when a mouse is connected | with the touchpad driver | the touchpad driver; USB mice (section 8.13) | later |
| Touchpad: two-finger scroll | with the touchpad driver | the touchpad driver | later |
| Touchpad: natural scrolling (shared with the wheel's setting, R5) | with the touchpad driver | the touchpad driver; R5 | later |
| Touchpad: smooth scrolling with momentum | with the touchpad driver | the touchpad driver; the animation engine (R6) | later |
| Touchpad: edge scrolling | with the touchpad driver | the touchpad driver | later |
| Touchpad: pinch to zoom | with the touchpad driver | the touchpad driver; apps that zoom (Picture Viewer, 1.6b) | later |
| Touchpad: smart zoom (a two-finger double tap) | with the touchpad driver | the touchpad driver; apps that zoom | later |
| Touchpad: rotate (two fingers turn a picture) | with the touchpad driver | the touchpad driver; Picture Viewer (1.6b) | later |
| Touchpad: three-finger drag | with the touchpad driver | the touchpad driver | later |
| Touchpad: drag lock (no lift, lift, off) | with the touchpad driver | the touchpad driver | later |
| Touchpad: swipe up with three fingers: Overview | with the touchpad driver | the touchpad driver; Overview (section 8.7) | later |
| Touchpad: swipe down with three fingers: App grid | with the touchpad driver | the touchpad driver; the App grid (R4) | later |
| Touchpad: swipe left or right with three fingers: switch workspace | with the touchpad driver | the touchpad driver; Workspaces (section 8.7) | later |
| Touchpad: swipe between pages (two fingers: Back and Forward in Files and the browser) | with the touchpad driver | the touchpad driver | later |
| Touchpad: spread four fingers: show the desktop | with the touchpad driver | the touchpad driver | later |
| Touchpad: pinch four fingers: App grid | with the touchpad driver | the touchpad driver; the App grid (R4) | later |
| Touch screen | after USB and I2C-HID | USB HID or I2C-HID (section 8.13) | later |
| Pen and stylus | later | the touch screen's HID path | later |
| Game controllers | later | USB HID | later |
| Mouse integration (absolute pointer), optional: see section 3, row "Mouse integration (absolute pointer, no capture), optional" | later | - | later |

### 8.2 Identity and security

| Item | Target | Depends on | Status |
|---|---|---|---|
| User accounts: see section 5, row "v2.0: Users, login, Lock, permissions" | v2.0 | v1.9 | planned |
| Login (the sign-in screen): see the same row | v2.0 | accounts; secret-input mode (AGENTS.md section 3) | planned |
| Lock screen: see section 5, rows "v2.0: Users, login, Lock, permissions" and "Settings, later" (Lock screen); its look from `lockscreen-concept.png` (a local reference in `%USERPROFILE%\madire-references\`, never committed) | v2.0 | accounts | planned |
| Password and PIN | v2.0 | accounts; secret-input mode in the same milestone (AGENTS.md section 3: keys never logged, the line not echoed, `*` on the screen) | planned |
| Fingerprint sign-in: **Madire Identity** | after v2.0 and USB | accounts; USB (section 8.13); a fingerprint reader driver; libfprint is LGPL: read for study only, its code never copied (AGENTS.md section 11; added to `docs/references.md` before it is read) | later |
| Auto-lock after a time without input | v2.0 | the lock screen | planned |
| Disk encryption | later | the installer (v1.8); accounts (v2.0); a cipher (Madire's own, or an approved permissive library) | later |
| Secure Boot | after UEFI (v1.7) | UEFI boot (v1.7); signing keys | later |
| Permission prompts (a program asks for files or devices): see section 5, row "v2.0: Users, login, Lock, permissions" | v2.0 | users and permissions; the window interface (1.6b) | planned |
| Firewall | after v1.9 | networking (v1.9) | later |
| Vault (its scope to be written with the owner) | later | disk encryption's cipher; accounts | later |
| Madire Defender: see section 6, "The Madire Security Platform: Madire Defender" | after v2.0 | as written there | later |
| Drivers/updates: any downloaded driver or program must be signature-checked before loading; no program may write driver files (Security platform / Store) (the owner, 2026-12-31; [research/picoos-v2.2-compatibility.md](research/picoos-v2.2-compatibility.md), finding S5) | with the Madire Store and Updates | the Madire Security Platform; the Madire Store; a signing system | later |

### 8.3 Display

| Item | Target | Depends on | Status |
|---|---|---|---|
| Resolution (Settings > Display; plans/1.6.md B2 moved it to 1.6b) | 1.6b | a mode-setting path (today Limine sets the mode) | planned |
| Scale 100-200 % (Settings > Display) | 1.6b | the scale steps (Design Guide section 6); Inter's faces per step (R2) | planned |
| Multiple monitors | later | a display driver beyond the boot framebuffer | later |
| Night light (a Quick settings tile; C7.5) | 1.6c R8 | the per-channel table at present time | in refresh R8 |
| Brightness (a laptop's backlight) | later | ACPI backlight or a graphics driver; real hardware | later |
| Refresh rate | later | a mode-setting driver | later |
| VirtualBox graphics controller: confirm which one MadireOS-View and MadireOS-Test use (VMSVGA expected), keep both the same, document why (matches the tests; VMSVGA is the path to later virtual-GPU/3D work), and say the VBoxVGA advisory can be ignored (the owner, 27 Dec 2026; note: docs/testing.md and `scripts/vbox-acceptance.ps1` record VBoxSVGA today, so S5 settles VMSVGA or VBoxSVGA). **Settled by the owner, 2027-01-01: VBoxSVGA stays in both VMs for 1.6a; VMSVGA waits for the later 3D work; the reasons are in [testing.md](testing.md), *In 1.6a (stage S5-2)*** | S5 | - | done in 1.6a S5-2 |
| HDR | later | a graphics driver | later |
| 3D graphics stack (for realistic games, e.g. Deep Current 3D, section 8.11): 1) virtual GPU first (virtio-gpu in QEMU, VMSVGA in VirtualBox) with 3D acceleration; 2) port Mesa (MIT) for Vulkan/OpenGL; 3) real GPU drivers (Intel/AMD first: open drivers; study each licence, owner approval per item); 4) a real game engine: Godot (MIT) once Linux compatibility runs it; 5) realistic art from CC0 libraries only (textures, rocks, sand, water); 6) Deep Current 3D sequel. Note: GTA-scale graphics are a thousands-of-people effort; target is high-quality indie realism (owner, 25 Dec 2026) | after v2.0 | Linux compatibility (musl, FPU/SSE per thread, threads), program windows | planned |
| ui_fx_round_save: guard rectangle sizes near INT32_MAX if a future caller can pass them (R1b review NIT 4) | when a caller can | - | planned |

### 8.4 Power

| Item | Target | Depends on | Status |
|---|---|---|---|
| Power button action (Settings > Power: see section 5, row "v1.6b, Madire Settings, second part", "Power... action"); the computer's own power button needs ACPI's power-button event | 1.6c (the setting); later (the button) | Settings (S4c); ACPI events | planned |
| Ask before shutting down: see section 5, row "v1.6b, Madire Settings, second part" (Power) | 1.6c | Settings (S4c) | planned |
| Sleep and hibernate: see section 6, row "Lock and Sleep (full ACPI, an AML interpreter ...)"; hibernate also needs a disk of its own (the installer, v1.8) | later | ACPI with AML | later |
| Battery percentage and power modes (section 5, row "Settings, later": Battery and sleep) | later | ACPI battery (AML); real hardware | later |

### 8.5 Sound

| Item | Target | Depends on | Status |
|---|---|---|---|
| Sound driver (Intel HDA, AC'97): see section 6, row "Sound; media apps" | the audio milestone | a new driver in `drivers/` (its own plan) | later |
| Volume and mute | the audio milestone | the sound driver; Quick settings shows it only then (C7.5) | later |
| Output and input chooser | the audio milestone | the sound driver | later |
| System sounds (section 5, row "Settings, later": Sounds) | the audio milestone | the sound driver | later |
| Media keys | the audio milestone | the sound driver; extended scancodes (`drivers/keyboard/scancode.c`, protected) | later |

### 8.6 Connectivity

| Item | Target | Depends on | Status |
|---|---|---|---|
| Networking (lwIP behind Madire's own socket layer): see section 5, row "v1.9: Networking" | v1.9 | v1.8; lwIP's approval | planned |
| v1.9/TLS: PicoOS findings become required tests (certificate and key-exchange signature checked; strong randomness for keys; unpredictable DNS IDs and TCP sequence numbers) (the owner, 2026-12-31; [research/picoos-v2.2-compatibility.md](research/picoos-v2.2-compatibility.md), findings S1, S2, S6 and S7) | v1.9; TLS | networking (v1.9); TLS (Mbed TLS, with approval) | planned |
| Ethernet (a wired network card driver) | v1.9 | networking | planned |
| Wi-Fi: see section 6, row "USB, Wi-Fi, Bluetooth" | later | networking (v1.9); a Wi-Fi driver and its firmware | later |
| Bluetooth: see the same row | later | USB (most adapters); a Bluetooth stack | later |
| Airplane mode | later | Wi-Fi and Bluetooth; Quick settings shows it only then (C7.5) | later |
| VPN | later | networking (v1.9); a VPN protocol | later |
| Hotspot | later | Wi-Fi | later |
| Madire Link (a link to the phone) | after the phone version | the phone version (after the desktop completion gate, section 1); networking; Bluetooth | later |

### 8.7 System interface

| Item | Target | Depends on | Status |
|---|---|---|---|
| Overview and Workspaces | later (design report: later; the owner's concept "Overview and Workspaces (later)") | the animation engine (R6); the App grid (R4) | later |
| Snap: halves exist since 1.5 S9b (Design Guide section 8: an edge drag, Super+Left and Super+Right); quarters next, then a snap preview | later | the new work area (R4); the animation engine for a preview (R6) | later (quarters) |
| Quick preview (Space in Files): see section 8.10 | later | the viewers | later |
| Madire Search: the M panel's search covers app names (R4), Settings page names once Settings search exists (R5), files later (C7, R-7); see section 6, row "A full start menu: pinned apps, search, recent items" | 1.6a R4, 1.6c R5; files later | a search index (section 8.10) for files | app names done in R4; R5 (Settings); later (files) |
| Active corners (a screen corner starts an action) | later | Overview | later |
| Do not disturb (C7.5) | 1.6c R8 | the notification list (R8) | in refresh R8 |
| Notification centre (the notification list with Clear all) | 1.6c R8 | - | in refresh R8 |
| Quick settings (only working tiles: Night light, Light/Dark, Do not disturb) | 1.6c R8 | Light mode (S4b) | in refresh R8 |
| Top bar and dock layout | 1.6c R8 | the floating taskbar (R4) | in refresh R8 |
| Floating taskbar with magnify, the M panel 560 | 1.6a R4 | R1-R3 | done in R4 |
| App grid | 1.6a R4 | the M panel (R4) | done in R4 |
| M panel alphabetical All apps list (as in the owner's reference picture) when Madire has enough apps; until then All apps > opens the App grid. Since 27 Dec 2026 part of R-17 (docs/plans/1.6.md: Pinned, Recommended, All A to Z with Show all / Show less, in every style) | 1.6c R5 (with the M panel styles; was "when apps grow (1.6b+)") | the M panel styles (R5) | planned in R5 (R-17, the owner's decision, 27 Dec 2026) |
| M panel styles as a setting (the owner, 26 Dec 2026, from the owner's reference pictures; ideas only, no Windows icons or assets copied): 1) Grid (the default, built in R4-3: search on top, the pinned grid, "All apps >", user and Power at the bottom); 2) Grid + list (two columns: the pinned grid on the left, an A-Z list of all apps with letter headings on the right); 3) Profile (a large avatar and the name centred at the top, then search, then a large pinned grid). Options: a quick-folders row (Documents, Downloads, Music, Pictures, Videos, Settings) on or off; Size Small/Medium/Large (approved in R4-3); user and Power at the top or the bottom; transparency follows Effects; a "Recent files" section later (when recent files exist). R4-3 builds style 1 data-driven, so styles 2-3 and the options are added without rewriting the panel | 1.6c R5 (Settings > Taskbar, an "M panel" section: Style, Size, Quick folders, User position; styles 2 and 3 and the quick folders, with tests, contrast checks and side-by-side images); Recent files later | the M panel (R4-3); Settings (S4c, R5) | planned |
| Settings search: a search field above the sidebar that finds a page or a control by its name (hidden in Settings v1, R-24; the M panel's search then finds the same names) | later | Settings (S4c) | later |
| Desktop widgets on the wallpaper, chosen in Settings (beyond row "Widgets" below) | later | Settings (S4c); the widgets of R7 | later |
| Widgets (Clock and System; C7.5) | 1.6c R7 | idle accounting (`in_hlt`); the RTC's date (R4) | in refresh R7 |
| Window switcher (Alt+Tab): the taskbar is the switcher since 1.5 S8 (Design Guide section 10); an overlay with window pictures later | later (the overlay) | the scaled blit (R1); the animation engine (R6) | later |
| Show desktop: done since 1.5 (Super+D; the taskbar's menu, S15c); the touchpad gesture is in section 8.1 | done | - | done (1.5) |
| Stacks on the desktop (the desktop's items grouped by kind) | later | section 3, row "View and Sort by on the desktop" | later |
| Wobbly windows while dragging: not built in 1.6a (R1b Actions: wobbly-drag 21.0 fps, drag-opaque 22.0 fps, line 25); re-measure in R6 after R3's compositor speed-up, build if both reach 25 fps | R6 | R3 compositor | re-measure |

### 8.8 Accessibility

| Item | Target | Depends on | Status |
|---|---|---|---|
| Reduced motion (C7.4: every duration 0) | 1.6c R6 | the animation engine (R6) | in refresh R6 |
| High contrast: see section 5, row "v1.6b, Madire Settings, second part" (Accessibility) | 1.6c | the run-time colour table (S4a) | planned |
| Text size: see the same row (Accessibility; Fonts: font and text size) | 1.6c | Inter's faces per size (R2) | planned |
| Magnifier (screen zoom) | later | the scaled blit (R1) | later |
| Sticky keys and slow keys | later | the desktop's key path (`kernel/input/` is protected) | later |
| Pointer size and colour (the Pointer page, C7.5); also in section 5, rows "v1.6b, Madire Settings, second part" (Accessibility) and "Settings, later" (pointer choices, [pointers.md](pointers.md)); the pointer adopts palette v2's accent #1E90FF in R9 (R3 keeps its 1.2 accent #2987F3: the owner, 25 Dec 2026) | 1.6c R9 | `pointer_core` | in refresh R9 |
| Screen reader | later | the sound driver; speech; an accessibility tree in the toolkit | later |
| Captions | later | the sound driver; the media apps | later |

### 8.9 Language and region

| Item | Target | Depends on | Status |
|---|---|---|---|
| Time zone (Settings > Time & language; plans/1.6.md B2) | 1.6b | section 6, row "True UTC file times" | planned |
| 12-hour or 24-hour clock | 1.6b | - | planned |
| Date format | 1.6b | the RTC's date (R4) | planned |
| Interface translations | later | text outside ASCII (Inter's Latin-1, R2; other scripts need more glyphs); every interface text in a table | later |
| Input methods | later | keyboard layouts (section 8.1); translations | later |
| Interface text encoding: move from CP437 to UTF-8 when translations come | language milestone | - | planned |
| The font module's refusal reason: "`<table>` out of bounds" is also logged for faults that are not bounds (a duplicate face, an unsorted kern table, a reserved field not 0); say "invalid" for those (1.6a R2 fresh-eyes review, NIT; the wording kept as the R2 pre-code report gave it) | owner's choice | - | planned |

### 8.10 Files

| Item | Target | Depends on | Status |
|---|---|---|---|
| The Files app's own list: see section 3, "The Files app, later" (every row there) | as there | as there | as there |
| Quick preview (Space shows the selected item) | later | the viewers (the Text Viewer; Picture Viewer, 1.6b) | later |
| Tags (coloured labels on items) | later | a tag store (extended attributes or Madire's own) | later |
| Recent: see section 3, row "Recent and frequent items, local only, with Clear history" | later | - | later |
| Search index (search itself: section 3, row "Tabs; search; filter") | later | section 8.10, row "Live refresh everywhere" (watching folders) | later |
| ZIP archives: open and extract (making one: section 3, row "Compress to ZIP") | later | a ZIP reader (Madire's own, or an approved permissive library) | later |
| Network places | after v1.9 | networking; a file-sharing protocol | later |
| Dropping a file into the 10 dp gap between desktop icons lands it on the desktop | 1.6c | - | planned |
| Cut items drawn dimmed until pasted (like other systems) | R3 Files redesign | - | **done in 1.6a R3**: the icon at 0.70 (77/256 towards what is under it) in Files' list and grid and on the desktop, its label unchanged; marked from the clipboard as it is (files_clip_has), no state of its own |
| Live refresh everywhere: the desktop, every Files window, Trash and This PC watch the per-filesystem change counter and update themselves when their folder changes; F5 and right-click Refresh refresh ALL open views at once (manual fallback); apps (Notepad etc.) never reload by themselves: they ask 'This file was changed on disk. Reload?' so unsaved work is safe | 1.6b (with Notepad) | change counter (S3) | planned (owner, 25 Dec 2026) |

### 8.11 Apps

**Standing rule (the owner, 26 Dec 2026):** every new app must declare its accepted types and drop behaviour (the shared drop rule set, last row of this table).

| Item | Target | Depends on | Status |
|---|---|---|---|
| Notepad: see section 6, row "Notepad" (plans/1.6.md B2: 1.6b) | 1.6b | the window interface (1.6b) | planned |
| Picture Viewer: see section 6, row "Picture Viewer" | 1.6b | the window interface; an image decoder (approval) | planned |
| Screenshot: see section 5, row "v1.6b: Screenshot" | 1.6b | the PNG writer's approval | planned |
| Calculator: see section 6, row "The Madire Calculator" | later | the window interface; musl | later |
| Clock and Calendar | later | the window interface; the RTC's date (R4); the time zone (1.6b) | later |
| System monitor (task manager): see section 3, row "Task Manager"; the System widget's CPU % (R7) comes first | later | the window interface | later |
| Disk utility | later | the installer's partitions (v1.8); virtual disks only (AGENTS.md section 6) | later |
| Archive manager | later | the ZIP reader (section 8.10) | later |
| PDF viewer | later | the window interface; a PDF reader (a licence check and approval) | later |
| Music: see section 6, row "Sound; media apps" | the audio milestone | the sound driver | later |
| Video: see the same row | the audio and video milestone | the sound driver; video decoding | later |
| Help and Tips (offline; help from the web is left out, section 5, row "Settings, later") | later | the window interface | later |
| Browser: see section 6, row "A browser path" | later | networking, the window interface | later |
| Madire Store: see section 6, row "Updates; Madire Store" | later | networking, the installer | later |
| Deep Current, Madire OS's first game, a NATIVE game that ships with the OS: preinstalled (in the ISO, installed by default), in the M panel and App grid with its own icon, a normal user program (ELF, ring 3) drawn with Madire's own graphics (art drawn in code, so small), updated with Madire updates (later the Store). Not a browser game; the owner's private browser prototype is a design reference only, never committed. Game: original 2D side-view underwater game; endless ocean generated as you swim, 6 repeating zones (Shallow Bay, Kelp Forest, Rocky Reef, Open Blue, The Deep, Coral Slope), each lap harder; the glowfin player chases and bites prey (mouth opens/snaps), dashes on stamina, hides in kelp, leaps out of the sea into sky/sun/islands and splashes back; schooling prey, big fish to avoid, gloomfin predators; sunken shipwrecks in every Deep zone; endless stages of rotating missions (hunt, travel, find a shipwreck, leap, hunt glowing fish); HUD: health, stamina, depth, distance, stage/mission, mini-map, growth. All creatures and art are Madire's own. Phases: P1 game design document (docs) -> P2 game foundations: FPU/SSE saved per thread, full-screen program surface, steady frame timer, keyboard/mouse events for programs, save file -> P3 v0.1 -> P4 evolution paths, caves, escort/survive, an original boss, achievements -> P5 sound (sound driver) -> P6 gamepad (USB) -> P7 photo mode, replays, online scores, streaming (v1.9+) -> P8 3D sequel (GPU/3D engine, much later). Language C first; candidate first Rust program after the Rust study (owner, 25 Dec 2026). Owner's vision (25 Dec 2026), the goal the phases grow towards: life inside the water; the 3D game (P8) shows all kinds of sea animals, realistic plants and trees, realistic water and realistic animals; as the fish grows it can eat other, bigger fish; missions, and coins earned to unlock other levels; sound and game settings; story missions, style and graphics at the level of today's biggest open-world games (the owner names GTA 6 as the bar for missions, style and graphics; Deep Current's world, story, characters and art stay Madire's own, never copied from any game) | P1 after the 1.6a acceptance; P2 with 1.6b's 'window interface for programs'; P3 after v1.6 | FPU/SSE per thread, program windows, timer | planned |
| Drag and drop everywhere responds correctly by target and file type (like other systems): one shared drop rule set used by the desktop, Files, taskbar, app windows and Trash. Files -> Trash = Move to Trash (undoable); -> folder/Files window = move (same drive) or copy (other drive), Ctrl copy / Shift move; -> an app (window, taskbar tile or desktop icon) = open with that app IF it accepts the type (e.g. an MP3 dropped on the music player plays it; an image on Picture Viewer shows it; a .txt on Notepad opens it); unsupported type = 'not allowed' pointer + short hint, nothing happens; -> Console = paste the path; image -> Settings > Background = set wallpaper; hovering over a taskbar tile brings that app's window forward; hovering over a folder springs it open; text/images between apps later (clipboard formats). Building blocks: file-type detection (extension + first bytes), an app registry where each app declares the types it opens and its actions, default apps + 'Open with...', the right pointer for copy/move/open/not-allowed. Related rows: section 5, rows "Right-drag", "Shift+drag onto the Trash", "Dragging items out of the Trash", "Shift during a drag", "Hover during a drag", "Dropping onto the Console" (audit items 7-11). RULE: every new app must declare its accepted types and drop behaviour (the owner, 26 Dec 2026) | D1/D2 keep today's drops; 1.6b: file types, app registry, Open with, drop-on-app (with Notepad and Picture Viewer); music player with the sound milestone uses the same system | app framework (1.6b) | planned |
| Open many at once, and open every document: several Files windows at the same time (each with its own folder, history and selection; today one, since its memory is one fixed area, VM_FILES_BASE), several documents at once (several Text Viewer and later Notepad / Picture Viewer windows; today one Text Viewer), several apps at once, and more open windows than today's 6 (UI_WINDOWS_MAX); "Open in new window" on folders (Files, desktop, sidebar, M panel pins) and a taskbar tile showing a count or a list of its windows; opening a document always does something useful: it opens in the app for its type, or "Open with..." offers the apps that can, and only a type nothing in Madire can read says so plainly with the type's name (today every file that is not text shows "No app can open this file yet."). Same app registry and file-type detection as the drag-and-drop row above. Every new app must allow several of its windows unless its design says why not. The bar: it behaves as the Windows 11 or macOS desktop does (double-click opens, a second double-click on another folder or document opens another window, the same document opened again brings its window forward, Alt+Tab and the taskbar reach every window), with Madire's own design (the owner, 26 Dec 2026: "i can not open documents and file"; "must behave the same as windows 11 or MAC os desktop") | 1.6b W1 (first stage); document opening and Open with in 1.6b after W1 | per-window memory for Files and the viewer; the app registry (1.6b) | planned |

### 8.12 System

| Item | Target | Depends on | Status |
|---|---|---|---|
| Updates: see section 6, row "Updates; Madire Store" | later | networking, the installer | later |
| Backups and restore points | later | the installer (v1.8); a copy or snapshot method on ext2 | later |
| Log viewer (the system log in a window; today `dmesg` in the Console) | later | the window interface | later |
| Crash reports (local only, never sent) | later | a crash record saved to the disk (Disk mode) | later |
| Developer settings (section 5, row "Settings, later": Developer) | later | Settings (S4c) | later |
| Part 5's check "[1.5] madire.elf's .bss fell by at least 130,000 bytes" proves that the ext2 tables left `.bss` by a byte line that page rounding has nearly used up (R1b: 131,072, 1,072 above it); check instead that no ext2 table symbol is in `.bss` (the same fact, not moved by other stages' bytes). Until then new kernel state that would push `.bss` a page on is kept in `.data` (1.6a R2: the interface font's 257 bytes, the owner's decision, 24 Dec 2026) | owner's choice | - | planned |

### 8.13 Hardware

| Item | Target | Depends on | Status |
|---|---|---|---|
| USB: HID (keyboard, mouse) and mass storage; see section 6, rows "USB, Wi-Fi, Bluetooth", "Drag and drop onto a USB drive ..." and "Pins to items on removable drives ..." | later | an xHCI driver (`drivers/`, its own plan) | later |
| AHCI: exists since 1.4 (polled, `kernel/storage/ahci.c`); interrupt-driven reads: see section 6, row "Disk reads outside the VFS lock (interrupt-driven AHCI)" | later | - | later (interrupts) |
| NVMe | later | PCI (exists, `kernel/storage/pci.c`); real hardware | later |
| SD cards | later | USB card readers (mass storage) or an SD host driver | later |
| Webcams | later | USB video | later |
| Printers | later | USB or networking; a print path | later |
| Real-hardware boot: see section 6, row "Real-hardware boot", and section 5, row "before real-hardware boot" | later | UEFI, drivers | later |

### 8.14 Later

| Item | Target | Depends on | Status |
|---|---|---|---|
| The Linux environment (Kali and Debian tools): see section 6, row "The Madire Linux environment" | later | as there | later |
| A Wayland compositor: see section 6, row "Linux GUI app compatibility (a Wayland compositor)" | later | as there | later |
| Android apps, AOSP only (the owner, 18 Dec 2026): see section 6, row "Android apps" | later | as there | later |
| Enterprise directory: see section 6, row "Enterprise directory and sign-in (v2.x)" | v2.x | as there | later |
| The phone version: see section 6, row "A phone version"; only **after** the desktop completion gate (section 1) | after the gate | the gate | later |
| Rust: (1) Rust user programs once musl/Linux compatibility works; (2) a design study for Rust inside the kernel for NEW self-contained parts only (e.g. a driver, a parser, v1.9 networking): pinned toolchain in WSL and Actions, make repro identical, no SSE/x87 (x86_64-unknown-none style target), C<->Rust boundary rules, size and test impact. Existing C code stays C. | after v1.6 (study), with v1.9 or later | musl | planned (owner, 24 Dec 2026) |
| Languages and toolchain roadmap (like Linux; the kernel stays language-neutral through ELF + Linux-style syscalls + libc): 0) FPU/SSE state saved per thread; 1) musl static C programs; 2) Rust (x86_64-unknown-linux-musl) static programs, cross-compiled on the host; 3) CPython built for musl (needs the extra syscalls, files, memory, threads it uses); 4) dynamic linker (ld.so) + shared libraries; 5) self-hosting: gcc/binutils (ld), rustc running on Madire; Fortran on request. Licences: musl MIT, CPython PSF, GCC/binutils GPL (separate programs only, owner approval per item) | after v1.6, alongside Linux compatibility | ELF loader, syscalls, musl, FPU/SSE per-thread state | planned (owner, 24 Dec 2026) |
| Which language where (guidance, owner 24 Dec 2026): C for the kernel, drivers and small core tools; Rust preferred for NEW network services/parsers and crash-critical apps (memory safety); Fortran: later, on request (needs libgfortran, libm, libquadmath on musl); Python for scripts and automation only (interpreter ~10-30 MB). Biggest memory savings come from OS design: shared libraries (ld.so), read in place, no copy (as the R2 font module), later copy-on-write and swap. | standing guidance | musl; FPU/SSE state saved and restored per thread at every switch (the kernel itself stays no-SSE/x87; user programs may use it) | guidance (owner, 24 Dec 2026) |

## Gate checklist

The desktop completion gate (section 1): each desktop section and its
status (open, done, or deferred by the owner in writing, with the date).
Updated at every milestone release. The phone version is not a desktop
section; it waits until every row below is done or deferred.

| Section | Status |
|---|---|
| 2. Version 1.5: the stages left | open |
| 3. The Files app, later | open |
| 4. The Console | open |
| 5. After 1.5 (v1.6-v2.0) | open |
| 6. Later milestones (every item but the phone version) | open |
| 7. Standards still to write | open |
| 8. Complete feature backlog (every item but the phone version and Madire Link) | open |
