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
| S13 | The Trash in Live and Disk mode (Move to Trash, the Trash view with Name / Original location / Deleted, Restore, Restore all, Empty Trash; the FreeDesktop Trash rules; `.trashinfo` read only through the bounded parser); 1.4's visible `/home/user/Trash` removed only if empty (kept as a normal folder otherwise; never on `test=` boots); six home folders; Cut, Copy, Paste (64-item clipboard), Ctrl+X/C/V/A, multi-select actions; rule SL for every action (links never followed; fast and slow link image); the rename field opens with the whole name selected; the Files right-click menus (item, empty space, Trash) with the Menu key, Shift+F10 and key hints; Alt+Enter opens Properties; the in-window question panel | S12 | plan row S13; the owner's S13 decisions D1-D5 and Q1-Q9 (2026-11-20); note (13) |
| S14 (done in 14b, not yet tested) | This PC: each storage area's name, used and free space, a free-space bar with "X free of Y", opening a drive | S13 | plan row S14 and C5 |
| S14 (done in 14b, not yet tested) | The v1.5 pointer set: resize (four), move, I-beam, hand, busy (animated); the drag pointers move, copy and not allowed | S13 | note (11), (12)(b); note (14) adds the drag pointers |
| S14 (done in 14b, not yet tested) | Box (rubber-band) selection by dragging on empty space, in the List and Grid views | S13 | note (14); the owner, 2026-11-20 |
| S14 (done in 14b, not yet tested) | Drag and drop inside Files: selected items onto a folder (list, grid or sidebar) moves them; onto the sidebar Trash moves them to the Trash; Ctrl copies; another filesystem copies; Esc cancels; never a folder into itself; read-only targets and files refuse; name clashes get " 2"; links never followed | S13 (paste and Trash cores) | note (14) |
| S14a (done, TESTED 24dfa17) | The timing decision, decided: a sixth numbered QEMU part (part 6, "the Files part", a seventh job) with stage 13's Files section moved into it unchanged; stages 14 and 15 add their Files sessions there (the A3 move to part static would put that job over its ceiling of about 1,100 s) | S13's measured seconds | the owner's decision Q1 of the S14 report (2026-11-26); note (14) |
| S15 (done in 15b, not yet tested) | The desktop's icons (the items of `/home/user/Desktop` and the Trash icon, empty or full) and their menus | S13, S14 | plan row S15 and C7 |
| S15 (done in 15b, not yet tested) | The M menu's Files row | S12 | plan row S15; the owner, 2026-11-20 |
| S15 (done in 15b, not yet tested) | The desktop's right-click menus with the full Files features: on an icon Open, Cut, Copy, Paste, Rename, Move to Trash, Properties; on the empty desktop New Folder, New File, Paste, Refresh, plus Open Console and About Madire OS | S13 | plan C6b and C7; the owner, 2026-11-26 (Properties and Refresh added) |
| S15 (done in 15b, not yet tested) | The desktop's selection and keys as in Files: Ctrl- and Shift-click, box selection, Delete, Shift+Delete, Ctrl+C, Ctrl+X, Ctrl+V, Ctrl+A, Alt+Enter, the Menu key and Shift+F10 | S13, S14 | the owner, 2026-11-26 |
| S15 (done in 15b, not yet tested) | Refresh: a Refresh row in the empty-desktop menu and in Files' empty-space menu, and F5 in Files and on the desktop (the folder read again; no disk writes) | S13 | the owner, 2026-11-26 |
| S15 (done in 15b, not yet tested) | Drag between the desktop and Files in both directions, and onto the desktop's Trash icon | S14 | note (14); the owner, 2026-11-26 |
| S15 (done in 15b, not yet tested) | One clipboard shared by Files and the desktop, so the desktop's Paste works with Files closed (S13 keeps it in Files' memory) | S13 | the owner's S13 approval, Q8; the owner, 2026-11-26 |
| S15c | Right-click everywhere, the rule (note (17)): every area shows a working menu or nothing, never a row that cannot work yet; the Menu key and Shift+F10 open the same menu at the focused item; Alt+Space the window menu | S15 | note (17); the owner, 2026-11-30 |
| S15c | The window menu (a title bar, Alt+Space): Restore, Minimise, Maximise, Close, as the window's buttons allow; a taskbar window button's menu (the same rows); the empty taskbar's menu: Show the desktop, Minimise all, Restore all; the M button's right press opens the M menu | S15 | note (17); the owner, 2026-11-30 |
| S15c | This PC's menus: a card that opens: Open, Properties (the name, the type ext2 or memory, the mount points, used, free and total with the bar); the empty space: Refresh | S14, S15 | note (17); the owner, 2026-11-30 |
| S15c | The This PC tree: the sidebar's This PC with a chevron unfolds its storage areas as rows (open on a click, the card's menu on a right press) | S14 | note (17); the owner, 2026-11-30 |
| S15c | Files' sidebar and path bar menus: a place: Open, Properties; the Trash: Open, Empty Trash; This PC: Open; a path bar part: Open, Properties | S15 | note (17); the owner, 2026-11-30 |
| S15c | Tooling: part 1's threadleak section moved whole to part 7; S15b's part static and part 6 sections under their own headers | - | note (17); the owner, 2026-11-30 |
| S15d | A text clipboard (4 KiB, separate from the file clipboard); the text fields' selection (Shift with the arrows, Home, End, a drag, a double click, Ctrl+A), Ctrl+X, Ctrl+C, Ctrl+V and the menu Cut, Copy, Paste, Delete, Select all | S15c | note (17); the owner, 2026-11-30 |
| S15d | The Console window: a selection of its cells by a drag, Copy, Paste (the line being edited only, never Enter, never logged), Select all, Ctrl+Shift+C and Ctrl+Shift+V | S15c | note (17); the owner, 2026-11-30 |
| S15d | The Text Viewer: a selection by a drag, Copy, Select all, Ctrl+C, Ctrl+A; the About window: Copy (its values) | S15c | note (17); the owner, 2026-11-30 |
| S15d | Copy as path into the text clipboard: Files items, desktop icons (later M panel tiles), This PC cards and tree rows (the mount point), sidebar places; Copy address on the path bar; Ctrl+Shift+C in Files and on the desktop (never from a rename field); one path a line, a path with a space in double quotes, at most 4 KiB (longer refused whole); pasted into the Console as S15d's Paste (first line only, never Enter, never logged) | S15c | note (17); the owner, 2026-12-04 |
| S15d | Protected folders (the owner's bug report): "/", every mount point, /home/user and its six standard folders, the Trash's storage and its parents can't be deleted, trashed, cut, moved, renamed or replaced (Files, the desktop, the job engine, the Console's rm, rmdir and mv; one rule in files_core.c); copies allowed; a missing standard folder made again at the start (Live: every start; Disk mode: 1.4's D18 at the read-write mount, never on a test= boot) | S15c | note (17); the owner, 2026-12-04 |
| S15e | The M panel: the M menu as a grid of pinned tiles (the apps Files, Console, About, then pinned folders and files), Power at the bottom right, arrow-key grid navigation; nothing that cannot work yet | S15d | note (17); the owner, 2026-11-30 |
| S15e | Pinning: Pin to M panel and Unpin from M panel (desktop icons, Files items, the panel's tiles); pinned folders open in Files, files in their viewer, never run; the pins in /home/user/.config/madire/pins (at most 32, 4 KiB, strict path and size checks; kept in Disk mode); a pin whose item is gone dropped (no dead tiles) | S15d | note (17); the owner, 2026-11-30 |
| S15f | Pin to taskbar: Pin to taskbar and Unpin from taskbar (desktop icons, Files items, M panel tiles, taskbar buttons); pinned apps, folders and files as taskbar buttons that open them, never run; the pins in /home/user/.config/madire/taskbar-pins (at most 16, 2 KiB, strict path and size checks; kept in Disk mode); a gone item dropped; a running pinned app on its pinned button; no pins at first | S15e | note (17); the owner, 2026-11-30 |
| S16 (done, TESTED 6ca5fca) | The full run that uploads the ISO for S17; the VirtualBox `desktop` and `storage` groups and the Kali Trash check prepared; part static may need rebalancing if a measured run after S15f puts it above 85% (note (17)) | S15f | plan row S16; the owner, 2026-11-30 |
| S16 (done, TESTED 6ca5fca) | Cleanup: `tests/checks.sh` says "kernel not built (MAKE EXIT n)" when the kernel is missing | - | the owner, S12 |
| S16 (done, TESTED 6ca5fca) | Cleanup: make unit runs every suite and reports every failure (it stopped at the first one in the f859f8c trial, hiding 19 suites) | - | S8 notes; the owner, 2026-12-07 |
| S16 (done, TESTED 6ca5fca) | Cleanup: qmp_desktop wheel step, so the M panel's mouse-wheel page change gets a QEMU check | S15e | the owner, 2026-12-07 |
| S16 (done differently, TESTED 6ca5fca: the model caches the wallpaper, not the panel, by decision) | Cleanup: Faster panel rendering in the Python model (cache the panel image between screens when nothing changed); part 5 went 843 -> 925 s with the 640 dp panel. | S15e | the owner, 2026-12-07 (run 47828472409) |
| S16 (done, TESTED 6ca5fca) | Cleanup: Size report: use size -A so .text, .rodata and .data are shown separately (report only). | S15f | the owner, 2026-12-08 |
| v1.6 | Desktop shortcuts as on Windows: a shortcut file pointing to a folder or file, the arrow overlay on its icon, 'Create shortcut' and 'Send to > Desktop (create shortcut)' rows; the owner's picture of 'Documents - Shortcut' and 'Downloads - Shortcut' (2026-12-07). In v1.6 (the owner, 2026-12-12). Also: dragging a folder such as Downloads or Documents onto the desktop creates a shortcut there (the owner, 2026-12-07; today a protected folder dragged onto the desktop is refused, and Ctrl copies it). Needs a design: shortcuts open their target, while Files never follows a link today (rule SL). | - | the owner, 2026-12-07 |
| later | Taskbar overflow: a 'more' button showing the buttons that don't fit, as Windows 11 does; would allow more than 9 taskbar pins. | S15f | the owner, 2026-12-07 |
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
| after S17 | VirtualBox Files screens (files-home, files-trash, trash-emptied): mask the Modified and Deleted columns like the clock, and teach the model to draw Files from VirtualBox logs; decide after S17 checks the model on the owner's host. | S17 | the owner, 2026-12-08 (S16b) |
| S18a | `docs/shortcuts.md`, the Madire Keyboard Shortcuts Standard (section 7 below) | - | note (6) |
| S18a | `docs/pointers.md`, the Madire Pointer Standard (section 7 below) | - | note (11) |
| S18a | The Madire AI removal: the case-insensitive search first, every hit listed with file:line and a STOP for the owner's review; then `roadmap.md` and `references.md` edited | - | note (7) |
| S18a | `docs/references.md`: the Enterprise directory section (item 5), the Desktop and system list (item 8; KDE entries pointed at invent.kde.org; Open WebUI added to AVOID), the Android references (item 9); every licence and official repository verified | - | notes (5), (8), (9); the owner, 2026-11-19/20 |
| S18a | `docs/roadmap.md`: the variable console grid; the window interface milestone; Enterprise directory and sign-in (v2.x); Linux GUI app compatibility (a Wayland compositor); Android apps; the Madire Linux environment; "Madire AI removed"; the desktop completion gate (section 1) | - | the owner's answer 2; decision 14; notes (5), (7), (8), (9), (10); the owner, 2026-11-20 (the gate) |
| S18a | AGENTS.md (protected: full diff, STOP, approval): T1-T4; new C files with Write, existing ones only with Edit; the naming rule (a file prefix on new statics) and the name-clash scan; the Kali readiness checklist (commit pushed, tree clean, HEAD = the commit; scans; host memory and C: disk reported); the pre-commit scan "no `??` (no trigraph sequence) in string literals" (the owner, 1.5 S13: gcc 15's -Werror=trigraphs); the pre-commit rule "a unit case that checks every new kernel hook is connected" (each new callback or environment field proven wired as the kernel wires it, not only modelled; the owner, 1.5 S13: `files_app_setup` did not copy `env->menu`); `make test-shard` comment lists part 5; every stage report says whether `docs/backlog.md` changed | - | note (9) T1-T4; the owner's S11-S13 rules |
| S18a | PROGRESS.md (all of 1.5's changes happen here only), README and screenshots from S17, architecture, testing, `filesystem.md`, the `commands.md` final check; the tooltips' texts ("Back (Alt+Left)") against plan C6b's bare names | S17 | plan row S18; the owner, S12 |
| S18a | Design Guide: add the Console's VGA palette to the colour and contrast tables (console_sel is outside the contrast check today) | - | 1.5 S15d; the owner, 2026-12-05 |
| S18a | Serial twins: ignore 'uptime: N s' heartbeat lines in the comparison (timing-dependent, like the clock mask); CHANGED-CHECK listed word for word. S18a's sharded run carries it. | - | the owner, 2026-12-10 (1.5 S17: full run 48626055356 failed only this check: QEMU's stop took 6.6 s, so the text twin logged 'uptime: 5 s') |
| S18a | The WSL pre-check in full: `make all`, `make unit`, `make repro` (84 s in WSL on 2026-12-12: identical), `scripts/static-t2.sh` (21 s: STATIC T2 PASS) and `make iso` with a user-space Limine (the pinned package fetched and its SHA-256 checked as `scripts/install-deps.sh` does, the `limine` tool built under the home folder, passed as `LIMINE_DIR`/`LIMINE`; no sudo), replacing the routine Kali trial for each code change; Kali stays for the module ISO and the disk check after VirtualBox (optionally one trial per release). As an AGENTS.md diff (protected: full diff, STOP, approval) | - | the owner, 2026-12-12 (1.5 S17: the owner's question; WSL's `make iso` failed only for the missing `/usr/local/share/limine`) |
| S18a | AGENTS.md quality rules (in the same diff as row 85's rules and the WSL pre-check): testing in realistic states (with no window and with a window focused); an owner try-list at every TESTED; a fresh-eyes review before each stage's final commit; a mutation check for every new guard (the guard removed in a WSL build, its test shown to fail); a "Known limitations" list in every release's notes (nothing ships silently); section 2's sentence: README screenshots come from Madire OS itself, taken as QEMU screendumps of the milestone's tested ISO on the builder's laptop (no host details, Madire only), since VirtualBox results return as text only; section 6's "judges it from its result folder only" means the pasted BEGIN/END blocks (note (18)(b)); section 12's part list "(static, 1-4, final)" names parts 5 to 7 | - | the owner, 2026-12-12 (1.5 S17: "keep doing that for new guards"; S18a decisions 1 and 2) |
| S18a | `.github/FUNDING.yml` with exactly `github: mamishimadire` | - | the owner, 2026-12-12 (1.5 S17; S18a decision 3) |
| S18a | The website: a row in `docs/roadmap.md` and here (section 5, after v1.6) | - | the owner, 2026-12-12 (1.5 S17; S18a decision 4) |
| S18a | `docs/roadmap.md`: the apps order (section 5); desktop shortcuts and dragging items out of the Trash in v1.6; the proposed split of v1.6 into v1.6a, v1.6b and v1.6c (the owner decides) | - | the owner, 2026-12-12 (1.5 S17; S18a decision 5) |
| S18a | README screenshots: real ones of the Stage 17 ISO, taken on the builder's laptop with QEMU's screendump through the View launcher (the View VM started once for this, nothing else running, no host details shown): the desktop with its wallpaper, Files, the M panel, the taskbar with pins, a dialog; shown to the owner before the commit | - | the owner, 2026-12-12 (S18a decision 6) |
| S18a | The second review's LOW 3: `test_close_cancels` reopens Files and checks the view is the list again (`view.mode = UI_FILES_LIST` tested on its own; today only boot O covers it, indirectly) | - | the owner, 2026-12-12 (1.5 S17: the second fresh-eyes review of `ebade15..b2a1502`) |
| S18a | `scripts/vbox-acceptance.ps1`'s bounded `showvminfo` retry (`4ff4a8a`): check that its message match recognises `VBOX_E_INVALID_OBJECT_STATE` as VirtualBox words it (not proven by a run: the error did not come back) | - | the owner, 2026-12-12 (1.5 S17: the first fresh-eyes review) |
| S18a (watch) | The parts' seconds near their limits: part static 873 s (limit about 935) and part 1 859 s (about 890) in run 48944222183; any run above a limit stops, with a proposal to move a section (never passed by luck) | - | the owner, 2026-12-12 (1.5 S17) |
| S18a (watch) | A runner's package source: run 48831646513's part 3 failed its toolchain install on `403 Forbidden` from packages.microsoft.com (a source of the runner image, not one the build uses). If it comes back: STOP, with the `scripts/install-deps.sh` change that skips that source; no other workaround | - | the owner, 2026-12-12 (1.5 S17) |
| S18b | The release: full, sharded and stress runs from `main`, then the tag `v1.5` | S18a | plan row S18 |

## 3. The Files app, later

None of these is in 1.5. Target "later" unless a milestone is named.

| Item | Prerequisites | Origin |
|---|---|---|
| Undo | - | the owner, S12 (S18a list) |
| Compress to ZIP | a ZIP writer (Madire's own, or an approved permissive library) | the owner, 2026-11-20 (note (13)) |
| Pin to sidebar / Unpin from sidebar (right-click on the sidebar's places), v1.6 | saved settings | note (13); the owner, 2026-12-10 (1.5 S17) |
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
| Files sidebar scrolls when places and the This PC tree don't fit (later, with USB storage) | USB storage | the owner, 2026-11-30 (1.5 S15c) |
| A friendlier `cd` error hint in the Console ("Did you mean 'Documents'?") | - | note (13) |
| Several Files windows | memory per window | plan section N |
| Typed names outside printable ASCII | keyboard layouts | plan section N; risk 57 |
| Watching folders for changes made elsewhere; saved desktop icon positions | - | plan section N |
| Per-volume `.Trash-$uid` folders; the `directorysizes` cache | more disks | plan section N |
| View and Sort by on the desktop (Refresh moved to S15, the owner, 2026-11-26; the taskbar's own menu moved to S15c, note (17)) | - | plan section N (the owner's screenshots) |

## 4. The Console

| Item | Target | Prerequisites | Origin |
|---|---|---|---|
| Tab completion of file and folder names | v1.6 (section 5; moved from S16, the owner, 2026-12-08) | - | the owner, 2026-11-20 |
| The variable console grid (the Console window resized or maximised) | later (roadmap at S18a) | - | the owner's answer 2 (1.5 plan) |
| Keyboard polish (the gaps found 2026-10-16) | later; needs its own plan | - | post-1.0 note, not approved |

## 5. After 1.5 (the owner's order, 2026-12-07)

| Milestone | What | Prerequisites | Origin |
|---|---|---|---|
| v1.6 | The window interface for programs (decision 14; its blockers: no FPU/SSE state saved, no `mmap`, no input-event system calls or window protocol) and Madire Settings: Light mode first (Light and Dark mode (Choose your mode: Light / Dark, as in Windows 11), saved per user, applied to the desktop, taskbar, M panel, menus, dialogs, Files, Console window frame and viewers; Dark stays the default until the owner decides at v1.6; the boot screen and splash stay dark. Needs a second colour table in the Design Guide and every static scene and contrast check in both modes (owner's request, 2026-12-07)); then Display; Time & language (date, time, time zone); About; Personalization (font choice, text size); Accessibility (pointer size and contrast) | - | the owner's proposal, 2026-11-20; the owner's order, 2026-12-07; plan section N; note (11) |
| v1.6 | The Console, moved from S16 (the owner, 2026-12-08): Tab completion of file and folder names (it completes command names only); shell quoting: the parser accepts "..." so quoted paths (Copy as path) work in the Console (`kernel/shell/parser.c` is protected: its full diff and the owner's approval when done) | - | the owner, 2026-11-20 and 2026-12-04; moved 2026-12-08 |
| v1.6 | The desktop's and Files' rename field commits the name when the focus leaves it (a click on a window or the taskbar), as Windows does; today it stays open until the next click on the desktop (audit item 1, early v1.6) | - | the owner, 2026-12-11 (1.5 S17's audit of the desktop's actions against Windows; no data lost) |
| v1.6 | An empty name in a rename field puts the old name back, as Windows does; today the field stays open (audit item 2, early v1.6) | - | the owner, 2026-12-11 (1.5 S17's audit of the desktop's actions against Windows; no data lost) |
| v1.6 | Rename selects the name without its extension, as Windows does (today the whole name: the owner's S13 decision, kept unless the owner changes it) (audit item 3) | - | the owner, 2026-12-11 (1.5 S17's audit of the desktop's actions against Windows; no data lost) |
| v1.6 | Desktop icons dragged to a free spot and left there (today always arranged in the grid) (audit item 4) | - | the owner, 2026-12-11 (1.5 S17's audit of the desktop's actions against Windows; no data lost) |
| v1.6 | Type-to-select on the desktop: a letter selects the next icon starting with it (today a key on the empty desktop opens the Console window) (audit item 5) | - | the owner, 2026-12-11 (1.5 S17's audit of the desktop's actions against Windows; no data lost) |
| v1.6 | Ctrl+Z: undo of move, rename and delete (today none; the Trash's Restore covers delete) (audit item 6) | - | the owner, 2026-12-11 (1.5 S17's audit of the desktop's actions against Windows; no data lost) |
| v1.6 | Right-drag: on release a menu with Copy here, Move here, Cancel (audit item 7) | - | the owner, 2026-12-11 (1.5 S17's audit of the desktop's actions against Windows; no data lost) |
| v1.6 | Shift+drag onto the Trash: Windows deletes permanently after asking; Madire moves to the Trash (safer): kept unless the owner decides otherwise (audit item 8) | - | the owner, 2026-12-11 (1.5 S17's audit of the desktop's actions against Windows; no data lost) |
| v1.6 | Dragging items out of the Trash onto a folder or the desktop, as on Windows: the item moves to the drop place (restored there), its `.trashinfo` removed; a name clash asks "keep both?" as Restore does; Esc cancels; a drop into the Trash's own folders stays refused | - | the owner's decision Q6 of the S14 report (2026-11-26, then "later"); the owner, 2026-12-12: must be allowed, as Windows, with the desktop; in v1.6 (S18a decision 5) |
| v1.6 | Shift+F2 during an action shows "Another action is still running" (Shift+F2 counts as an action key, `files_app.c` `fa_action_key`); check whether Files' F2 ignores Shift and match it (a harmless extra message) | - | the owner, 2026-12-12 (1.5 S17: the second review's LOW 1) |
| v1.6 | During an action, the refusal written to Files' status line covers "Working... n items done" until the next progress update redraws it (cosmetic) | - | the owner, 2026-12-12 (1.5 S17: the second review's LOW 2) |
| v1.6 | Files showing `~/.local/share/Trash/files` as a plain folder (hidden files shown) accepts a drop as a move into it without an info file (through a folder row, and since S17 its empty space); such a drop handled as the Trash, or refused (not verified at run time) | - | the owner, 2026-12-11 (1.5 S17: the first review's LOW 3) |
| v1.6 | A marker on Files' taskbar button when Files is minimised with a question waiting | - | the owner, 2026-12-12 (1.5 S17: the second review's idea) |
| v1.6 | Shift during a drag forces a move between filesystems (today only Ctrl, which forces a copy) (audit item 9) | - | the owner, 2026-12-11 (1.5 S17's audit of the desktop's actions against Windows; no data lost) |
| v1.6 | Hover during a drag: hovering over a folder, or a taskbar button, opens it (audit item 10) | - | the owner, 2026-12-11 (1.5 S17's audit of the desktop's actions against Windows; no data lost) |
| v1.6 | Dropping onto the Console, the Text Viewer or About: opens the file or pastes its path, as Windows does (today refused, "nowhere") (audit item 11) | - | the owner, 2026-12-11 (1.5 S17's audit of the desktop's actions against Windows; no data lost) |
| v1.6 | The 64-item limit of a drag or a copy raised or removed (Windows has no fixed limit) (audit item 12) | - | the owner, 2026-12-11 (1.5 S17's audit of the desktop's actions against Windows; no data lost) |
| v1.6 | A paste clash asks Replace, Skip or Keep both, as Windows does (today always " 2", never overwritten) (audit item 13) | - | the owner, 2026-12-11 (1.5 S17's audit of the desktop's actions against Windows; no data lost) |
| v1.6 | Enter with nothing selected on the desktop does nothing, as Windows does (today it opens the Console window) (audit item 14) | - | the owner, 2026-12-11 (1.5 S17's audit of the desktop's actions against Windows; no data lost) |
| v1.6 | Several file operations at once, as Windows does: a queue of actions (each with its progress, paused or cancelled on its own), Files and the desktop fully usable during a copy (today one action at a time, note (20); the others refused with a message) | the window interface | the owner, 2026-12-11 (1.5 S17's fresh-eyes review) |
| v1.6 | A drop onto a drive's card in This PC copies or moves into that drive's root, as Windows does (today every drop in This PC is refused, "nowhere") | - | the owner, 2026-12-11 (1.5 S17's fresh-eyes review) |
| v1.6a | Madire Settings (the owner's scope, 2026-12-08): the Settings app (Windows-style layout: Home, "Find a setting" search, categories left, pages right; a category appears only when it works), Personalization > Colours (Light/Dark first, accent colour grid and custom colour, accent on taskbar and title bars), Background as a solid colour (colour grid, custom colour), Display (resolution, scale), Time & language (date, time, time zone, 12/24-hour, date format), System > About. Saved in ~/.config/madire/ (new file then rename; kept in Disk mode, defaults in Live mode) | v1.6's window interface | the owner, 2026-12-08 |
| v1.6b | Madire Settings, second part (the owner's scope, 2026-12-08): picture backgrounds (built-in Madire original wallpapers, Browse, fit Fill/Fit/Stretch/Tile/Center/Span, slideshow; an image reader such as stb_image only with a licence check and the owner's approval), Themes (current theme, save, choose: background, colour, pointer), Fonts (font and text size), Start (M panel) and Taskbar options, Accessibility (pointer size and colour, text size, high contrast, key repeat), Devices (pointer speed, double-click speed, wheel lines, swap buttons, Num Lock at start), Storage, Power (Power... action, ask before shutting down). Saved in ~/.config/madire/ as v1.6a. Settings > Personalization > Start: panel size option (Default = Windows 11 size 640 x 720 dp; Compact about 520 x 560 dp), with pages recomputed for the chosen size. Added from the owner's Settings screenshots of 2026-12-12 (features only, Madire's own look, a row only when it works): Fonts lists the installed fonts with a sample text each, and adds a font dropped onto it; Start (M panel) switches: the app list, recently added, most used, full screen; Taskbar: auto-hide, small buttons, position (bottom, top, left, right), combine buttons (always, when full, never). | v1.6a | the owner, 2026-12-08; the owner, 2026-12-12 (S18a) |
| v1.6b | Screenshot, Madire's screenshot app: the whole screen, one window or an area chosen with the pointer, also from the Print Screen key; saved to `~/Pictures/Screenshots`; the PNG writer: the builder proposes a permissive library (for example stb_image_write), its licence and official repository checked, for the owner's approval (AGENTS.md section 11 item 2); copying a screenshot waits for an image clipboard (section 6); beside Picture Viewer, so a screenshot opens at once | v1.6a; the PNG writer's approval | the owner, 2026-12-12 (S18a) |
| later (with their milestones) | Settings, later (the owner, 2026-12-08): transparency effects, accent from background, internet pictures (v1.9), Lock screen (v2.0), Network (v1.9), Accounts (v2.0), Privacy & security, Sound, Bluetooth & devices, Apps and more themes (Store), Updates, Developer, Battery and sleep, web help links. The owner's Windows Personalization screenshots are a local feature-only reference for v1.6's design session: never committed, Madire's own look. Also later (the owner, 2026-12-12): Lock screen, Sounds, Transparency and pointer choices (the pointer-choice row in `docs/pointers.md`). Left out of Settings (the owner, 2026-12-12): store links, help from the web, Get help, Give feedback, an account and sign-in banner, suggestions in the M panel, online daily pictures | v1.6b | the owner, 2026-12-08; the owner, 2026-12-12 (S18a) |
| after v1.6 | The website: GitHub Pages from this repository, on the owner's light-blue design concept; Download on the `releases/latest/download/<file>` link (so every release's ISO keeps one fixed file name, from S18b on); a founder section; GitHub Sponsors | v1.6; S18b's fixed ISO name | the owner, 2026-12-12 (S18a decision 4) |
| v1.7 | UEFI boot | v1.6 | the owner's proposal, 2026-11-20; the owner's order, 2026-12-07 |
| v1.8 | The installer (virtual disks only, AGENTS.md section 6; needs UEFI) | v1.7 | the owner's proposal, 2026-11-20; the owner's order, 2026-12-07 |
| v1.9 | Networking (lwIP behind Madire's own socket layer, only with the owner's approval of the library) | v1.8 | the owner's proposal, 2026-11-20 |
| v2.0 | Users, login, Lock, permissions | v1.9 | the owner's proposal, 2026-11-20; plan section N |

## 6. Later milestones

| Item | Prerequisites | Origin |
|---|---|---|
| Fonts: a proportional UI font from an OFL family (such as Inter or Noto Sans), a permissive rasterizer (such as stb_truetype), each with the owner's approval; never Microsoft fonts | v1.6 | the owner, 2026-11-20 |
| A full start menu: pinned apps, search, recent items | v1.6 | the owner, 2026-11-20 |
| Updates; Madire Store | networking, installer | the owner, 2026-11-20 |
| A browser path | networking, window interface | the owner, 2026-11-20 |
| Sound; media apps: Music (the audio milestone), Video (the audio and video milestone) (PipeWire and WirePlumber as library candidates, note (8)); Picture Viewer moved to v1.6b (the apps order in [roadmap.md](roadmap.md)) | window interface; audio drivers | the owner, 2026-11-20; note (8); the owner, 2026-12-12 (the apps order) |
| USB, Wi-Fi, Bluetooth | drivers | the owner, 2026-11-20 |
| Drag and drop onto a USB drive follows note (14)/(19): another filesystem copies, write-protected refuses. | USB storage | the owner, 2026-12-10 (1.5 S17) |
| Pins to items on removable drives: when the drive is absent, show the pin as not available instead of dropping it (M panel and taskbar pins); decide with USB. | USB storage | the owner, 2026-12-05 (1.5 S15e) |
| The Madire Calculator (Standard, Scientific, Financial) | window interface; the musl C library (the owner's apps order) | 1.3 checkpoint; plan section N; the owner, 2026-12-12 |
| Notepad (the first app, v1.6; its part decided with the v1.6 split) | v1.6's window interface | the owner, 2026-12-12 (the apps order) |
| Picture Viewer (v1.6b; an image decoder such as stb_image only after a licence check and the owner's approval) | v1.6's window interface | the owner, 2026-12-12 (the apps order) |
| Screenshot: copy a screenshot (to paste it into another app) | an image clipboard | the owner, 2026-12-12 (S18a) |
| Enterprise directory and sign-in (v2.x): LDAP and Kerberos clients, Active Directory domain join, Settings -> Accounts -> Access work or school | networking, musl/POSIX, users and permissions, true UTC time, TLS | note (5) |
| The Madire Linux environment (Debian or Kali userlands from the Console) | Linux compatibility layer, networking, users (root), installer, packet capture | note (10) |
| Linux GUI app compatibility (a Wayland compositor) | musl/POSIX, window interface, shared memory, input and font stacks | note (8) |
| Android apps (a VM route or a container route; vanilla AOSP or LineageOS only) | networking, users and permissions, installer | note (9) |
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

| Standard | Contents | Origin |
|---|---|---|
| `docs/pointers.md`, the Madire Pointer Standard | every v1.5 pointer with its milestone (the arrow; resize four; move; I-beam; hand; busy; drag move, copy, not allowed); later: wait (app not responding), crosshair and location/target, precision select, zoom in/out, help, pen; pointer size and contrast in Settings -> Accessibility | notes (11), (12)(b), (14) |
| `docs/shortcuts.md`, the Madire Keyboard Shortcuts Standard | the Super key and its shortcuts (Super+Up, Super+Down, Super+D, Super+M, Super+Shift+M, Super+Pause, Super+E, Super+Left/Right halves), Alt+F4, Alt+Tab and Shift+Alt+Tab, Files' Ctrl+X/C/V/A, Delete, Shift+Delete, F2, Alt+Enter, the Menu key and Shift+F10, Alt+Left/Right/Up and Backspace; the rest of the owner's list mapped to later milestones; no AI shortcuts | note (6); the owner's S13 approval (Alt+Enter) |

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
