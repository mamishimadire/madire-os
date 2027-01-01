# The Madire Keyboard Shortcuts Standard

**Version:** v0.6 (Madire OS 1.6a S4c): Super+I, Madire Settings (from section 7 into section 2). v0.5 (Madire OS 1.6a D2): Ctrl+Shift+2, 3 and 4, the desktop icons' sizes; Right, Left and Esc in a menu with child menus; the icons' keys while the icons are hidden (section 4). v0.4 (Madire OS 1.6a D1): the desktop's arrows, Home and End go by the icons' places; Ctrl+Z and Ctrl+Y undo and redo a move of icons (section 4). v0.3 (Madire OS 1.6 stage 3): Ctrl+Z and Ctrl+Y, undo and redo of Files' and the desktop's actions (from section 7 into section 4); a rename field keeps them (nothing happens there). v0.2 (Madire OS 1.6 stage 2): Ctrl+Alt+T, type-to-select on the desktop, and Enter with nothing selected doing nothing (from section 7 into sections 2 and 4). v0.1 (Madire OS 1.5 stage 18a): every keyboard shortcut of 1.5, and the shortcuts later milestones plan ([plans/1.5.md](plans/1.5.md), note (6)).

## 1. Rules

- **Madire names only.** The Windows key is the **Super key**, shown as **"M"** (the M button and the M panel); no Microsoft product names.
- **No AI, assistant or voice shortcuts** (Madire AI removed, the owner's decision of 2026-11-19; [roadmap.md](roadmap.md)).
- **The desktop's keys come first:** Alt+Tab, Alt+F4 and the Super key and its shortcuts reach the desktop before a window, a text field or a menu sees them.
- **Modifier keys alone never act:** Shift, Ctrl and Alt pressed on their own open nothing and change nothing.
- **Menus show their keys:** a menu row with a key shows it right-aligned (for example `Ctrl+C`), and a tooltip names its button's key (`Back (Alt+Left)`); the key works with the menu closed too.
- **Keeping this standard current:** whenever a milestone adds, changes or removes a shortcut, this file is updated in the same milestone (the row, its milestone, its version step), as [commands.md](commands.md) is for commands. The Console's own keys are in [commands.md](commands.md), *Console keys*.

## 2. The desktop and its windows (1.5)

| Keys | What they do | Since |
|---|---|---|
| Super (pressed and released alone) | opens or closes the M panel; only if no other key and no mouse button was pressed while it was held; holding it does not repeat | 1.3 (the M menu); the release rule 1.5 S9b |
| Super+Up | maximises the focused window | 1.5 S9b |
| Super+Down | restores a maximised or snapped window, else minimises it | 1.5 S9b |
| Super+Left, Super+Right | fills the left or right half of the screen (on the other half: restored) | 1.5 S9b |
| Super+D | shows the desktop (every window minimised); pressed again, brings them back as they were, unless a window changed in between | 1.5 S9b |
| Super+M, Super+Shift+M | minimises every window; restores what Super+M minimised | 1.5 S9b |
| Super+E | opens Files | 1.5 S12 |
| Super+I | opens Madire Settings, or brings its window back | 1.6a S4c |
| Super+T | gives the taskbar the keyboard focus: Left and Right move it along the buttons, Enter clicks, the Menu key or Shift+F10 opens the button's menu, Esc and Tab leave | 1.5 S15f |
| Super+Pause | opens About | 1.5 S9b |
| Ctrl+Alt+T | opens the Console window, or shows it again (raised and focused); not typed; it closes a menu or the M panel first and leaves the taskbar's focus; nothing with the dialog open, while Alt+Tab is switching, with the Console window focused, or during a drag or a box selection; Shift must not be held | 1.6 S2 |
| Alt+F4 | closes the focused window (the Console window hides); nothing with no window focused, while Alt+Tab is switching, or with a menu or the dialog open | 1.5 S9b |
| Alt+Tab, Shift+Alt+Tab | switches windows: the taskbar is the switcher (a ring moves over the window buttons in the order they were last focused, minimised ones included); releasing Alt chooses; Esc (Alt still held) cancels | 1.5 S8 |
| Alt+Space | opens the focused window's menu (Restore or Maximise, Minimise, Close) below its title bar's left end | 1.5 S15c |
| Esc | closes the focused About window | 1.3 |

With a menu open, a Super shortcut closes the menu first; with the dialog open, the Super key and its shortcuts do nothing.

## 3. Menus, the M panel and dialogs (1.5)

| Keys | What they do | Since |
|---|---|---|
| The Menu key, Shift+F10 | opens the menu of what has the keyboard focus, at the focused item (as a right press there) | 1.5 S13 (Files), S15c (everywhere) |
| Up, Down, Enter, Esc (in a menu) | move the selection, choose the row, close the menu | 1.3 |
| Arrows, Page Up, Page Down, Enter (in the M panel) | move through the tiles, change the page, open the tile | 1.5 S15e |
| Esc, Super (in the M panel) | close it | 1.5 S15e |
| Tab, Enter, Esc (in a dialog or Files' question panel) | move the focus between the buttons, press the focused button, cancel | 1.3 (the dialog); 1.5 S13 (the question panel) |

## 4. Files and the desktop's icons (1.5)

| Keys | What they do | Since |
|---|---|---|
| Up, Down, Home, End, Page Up, Page Down (and Left, Right in the grid) | Files: move the focus and select the focused item; with Shift, select the range | 1.5 S12 |
| The arrows, Home, End | the desktop's icons: move the focus and the selection (with nothing focused, the first press focuses the first icon); since 1.6a D1 by place, as the icons stand: Up and Down to the nearest icon above or below in the same column (none: it stays), Left and Right to the nearest column with icons at the nearest row (a tie: the upper icon), Home to the first cell (from the top left, down each column), End to the last | 1.5 S15b; by place 1.6a D1 |
| Enter | opens the selected item (on the desktop: with an icon selected; with nothing selected it does nothing, 1.6 S2) | 1.5 S12, S15b |
| A letter or a digit (no Ctrl, no Alt) | the desktop's icons, with no window focused: selects the next icon whose name starts with it (case ignored; the Trash as "Trash"), wrapping round; the same key again selects the next one; no match changes nothing; in a rename field the key is typed there | 1.6 S2 |
| Ctrl+A | selects every item | 1.5 S13 |
| Ctrl+X, Ctrl+C, Ctrl+V | cut, copy, paste | 1.5 S13 |
| Ctrl+Shift+C | Copy as path (the selected items' paths to the text clipboard; not in the Trash) | 1.5 S15d |
| F2 | renames the selected item (the rename field opens with the whole name selected) | 1.5 S13 |
| Ctrl+Z | undoes the last move, rename, New Folder, New File or Move to Trash, and since 1.6a D1 a move of desktop icons to other places ("Undo Move"; the icons go back, no file is touched; an icon removed since is left out) (one history for Files and the desktop, in memory only, empty at every start); an item changed, removed or whose place is taken since is skipped and named, never overwritten; Delete permanently and copies are not recorded; refused while another action runs or a question waits, or while /home is read-only; also the Undo row at the top of the desktop's and Files' space menus; in a rename field nothing happens | 1.6 S3 |
| Ctrl+Y | redoes what Ctrl+Z undid (the same checks); the Redo row of the same menus; Ctrl+Shift+Z does nothing | 1.6 S3 |
| Delete | moves the selected items to the Trash (in the Trash: Delete permanently, after asking) | 1.5 S13 |
| Shift+Delete | deletes permanently, after asking | 1.5 S13 |
| Alt+Enter | Properties (the info panel) | 1.5 S13 |
| F5 | Refresh | 1.5 S15b |
| Ctrl+Shift+2, Ctrl+Shift+3, Ctrl+Shift+4 | the desktop, with no window focused: Large, Medium, Small icons (View's rows) | 1.6a D2 |
| Right or Enter; Left or Esc | in a menu, on a row with ›: opens its child menu with the first row selected; in the child: closes it alone (Esc again closes the menu) | 1.6a D2 |
| Alt+Left, Alt+Right, Alt+Up | Back, Forward, Up (Files) | 1.5 S12 |
| Backspace | Up (Files) | 1.5 S12 |
| Esc | in Files: cancels the rename, else closes the info panel, else closes the window; cancels a drag or a box selection (the selection put back); answers Cancel in the question panel | 1.5 S12, S13 |

With no window focused, any other key on the desktop does nothing (since 1.6 S2; in 1.5 it opened the Console window, which now opens with Ctrl+Alt+T, section 2). While the desktop's icons are hidden (View, Show desktop icons off; 1.6a D2) the keys that act on them do nothing: the arrows, Home, End, Enter, F2, Delete, Ctrl+A, Ctrl+C, Ctrl+X, Copy as path, a letter or a digit.

## 5. Text fields, the Text Viewer and the Console window (1.5)

| Keys | What they do | Since |
|---|---|---|
| Left, Right, Home, End, Backspace, Delete (a text field) | move the cursor and edit; Enter accepts, Esc cancels, Tab moves the focus out | 1.5 S10 |
| Shift+Left, Shift+Right, Shift+Home, Shift+End (a text field) | select text | 1.5 S15d |
| Ctrl+X, Ctrl+C, Ctrl+V, Ctrl+A (a text field) | cut, copy, paste and select all, with the text clipboard | 1.5 S15d |
| Ctrl+C, Ctrl+A (the Text Viewer) | copy the selection, select all | 1.5 S15d |
| Ctrl+Shift+C, Ctrl+Shift+V (the Console window) | copy the selected text, paste the text clipboard at the prompt | 1.5 S15d |
| The Console's own keys | Tab completion, history, scrollback, Ctrl+C, Ctrl+L, line editing: [commands.md](commands.md), *Console keys* | 0.5 to 1.3 |

## 6. Boot

| Keys | What they do | Since |
|---|---|---|
| Any key, during the boot menu's 2 s | shows Limine's menu (the Diagnostics entries) | 1.1 |
| Esc, during the splash | the full-screen console instead of the desktop | 1.2 |

## 7. Later (planned; each with its milestone)

| Keys | What they will do | Milestone |
|---|---|---|
| Tab in the Console | also completes file and folder names | v1.6 |
| Print Screen | Screenshot: the whole screen, one window or an area | v1.6b |
| Super+Shift+S | Screenshot of an area | v1.6b |
| Super+L | locks the screen (with users and login) | v2.0 |
| Typing on the desktop | opens the M panel with a search box; the Console gets a shortcut of its own (its keys to be chosen) | with the full start menu (after v1.6) |
| Ctrl+D on an empty Console line | leaves the shell, as `exit` | when the shell runs as a process |

**The usual shortcuts of other desktops, with Madire names** (the owner, 2026-12-12; each gets its milestone when its feature is planned):

| Keys | What they will do | Milestone |
|---|---|---|
| Super+1 to Super+9 | opens or switches to the taskbar's pin at that place | later |
| Super+Tab | an overview of the open windows | later |
| Super+S | the M panel with its search box | later (with the full start menu) |
| Super+R | a Run box for a command or a path | later |
| Super+X | the M button's own menu (Settings, Files, the Console, Power...) | later |
| Super+V | the clipboard history | later |
| Super+N | the notifications | later |
| Super+Home | minimises every window except the focused one | later |
| Super+P | the display choices (with more than one screen) | later |
| Super+Period | the emoji and symbol picker | later |
| Ctrl+Shift+Esc | the Madire System Monitor | later |
| Ctrl+Alt+Delete | the secure screen (Lock, Sign out, the System Monitor) | later (after v2.0) |

**The owner's own list of shortcuts** (given in 1.5's stage 9, note (6)) is not in the repository; its other shortcuts are added here, each with its milestone, when the owner gives the list again. No AI, assistant or voice shortcut is ever added.
