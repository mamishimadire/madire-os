# Madire Filesystem Layout v0.6

**Versions:** v0.1 (Madire OS 1.1, stage 9b, docs only): the layout, the reason for it, what exists today and when each part arrives. v0.2 (Madire OS 1.4, stage 0, docs only): the home folders are `Desktop`, `Documents`, `Downloads`, `Pictures`, `Music`, `Videos` and `Trash` (`Projects` dropped, the owner's decision); in 1.4 the disk holds `/home` only, the rest of the tree stays in memory (the plan, [plans/1.4.md](plans/1.4.md), decision D15). v0.3 (Madire OS 1.4, stage 15a, docs only): Disk mode built as planned; the home folders are never made on a `test=` boot. v0.4 (Madire OS 1.5, stage 13): six home folders (`Trash` is no longer one of them); the Trash is `/home/user/.local/share/Trash` with `files/` and `info/` (the FreeDesktop Trash specification), made by the Files app when first needed; 1.4's visible `/home/user/Trash` is removed at a read-write mount if it is an empty folder, otherwise kept as a normal folder (never on a `test=` boot); Live mode has `/home/user` and its six folders in memory from the desktop's start (1.5 stage 12). v0.5 (Madire OS 1.5, stage 18a, docs only): the protected system folders (1.5 stage 15d); in Disk mode `/home/user` and each missing standard folder made again at every read-write mount (1.4's D18, never on a `test=` boot); the settings files under `/home/user/.config/madire` (the M panel's `pins`, 1.5 stage 15e; the taskbar's `taskbar-pins`, 1.5 stage 15f). v0.6 (Madire OS 1.6a, stage S4c): `desktop-layout` (D1, D2), `settings` and `desktop-layout.damaged` in that folder; stage S5: the further copies `desktop-layout.damaged-2` to `-9`.

This document sets where things live in Madire OS's file tree. It is a plan, not a commitment: every folder not marked as existing today arrives with its milestone, which still needs its own plan and approval. The commands that work on files are in the command standard ([commands.md](commands.md)).

## 1. The layout

Madire OS uses the standard Linux layout (the Filesystem Hierarchy Standard, as Linux distributions use it):

| Path | What it holds |
|---|---|
| `/boot` | The boot loader's files and the kernel |
| `/dev` | Devices, as files (disks, the console, `null`, random numbers) |
| `/etc` | System-wide settings, as text files (for example `fstab` and `sudoers`, section 4) |
| `/home/<user>` | Each user's own files, with the folders `Desktop`, `Documents`, `Downloads`, `Pictures`, `Music` and `Videos` (v0.4; v0.2 and v0.3 also had a visible `Trash`), and the Trash at `.local/share/Trash` (`files/` holds the items, `info/` one `<name>.trashinfo` each; made when first needed) |
| `/media` | Removable media (USB drives, discs), attached automatically |
| `/mnt` | Filesystems attached by hand, for a while |
| `/opt` | Optional add-on applications installed as one folder each |
| `/proc` | Processes and kernel state, as files (made by the kernel, not stored) |
| `/root` | The administrator's home folder |
| `/run` | State of the running system (process numbers, sockets); emptied at every start |
| `/sys` | Devices, drivers and kernel settings, as files (made by the kernel, not stored) |
| `/tmp` | Temporary files; may be emptied at every start |
| `/usr/bin` | Programs: the SYSTEM commands and installed applications |
| `/usr/lib` | Libraries the programs use |
| `/usr/share` | Data the programs share, independent of the processor (manual pages, icons, fonts, the time zones) |
| `/var` | Data that changes while the system runs (caches, queues, the package manager's state) |
| `/var/log` | The system log (`logs`) and the services' logs |

`/bin` and `/lib` are links into `/usr` (`/bin` → `/usr/bin`, `/lib` → `/usr/lib`), as in current Linux distributions, so programs are found under either name.

## 2. Why the Linux layout

- **Madire implements Linux system calls** (numbers and behaviour, since 0.10), so Linux programs can run on it in the Linux-compatibility milestone ([roadmap.md](roadmap.md)).
- **Linux programs hard-code these paths:** the C library reads `/etc` (for example the time zone and name lookup), programs look for `/tmp`, `/dev/null` and `/proc/self`, scripts start with `#!/bin/sh`, and a dynamically linked program names its loader under `/lib`. A different layout would break them, or would need a translation layer in the kernel.
- **Friendly names belong in the graphical file manager**, not in the tree: it can show `/home/<user>/Documents` as "Documents" and `/media` as "Removable drives", and hide the system folders from users who don't need them. The paths stay the same for programs and the command line.

## 3. What exists today, and when each part arrives

**Today, Live mode (since 1.0; every boot without a usable disk):** a RAM filesystem with `/`, `/home` and `/tmp`, made at boot; every file is in memory only and is lost at restart. The shell starts in `/home`. There are no users yet: the one home folder is `/home/user` (in Live mode made when the desktop starts, below). **Today, Disk mode (since 1.4):** with a marked virtual test disk (the write guard's three conditions, [plans/1.4.md](plans/1.4.md) C4), `/home` is that disk's ext2 filesystem, holding `/home/user` and its six folders (made at the first mount if missing, never on a `test=` boot; 1.5 stage 13: six, the Trash at `.local/share/Trash`), and the shell starts in `/home/user`; `/` and `/tmp` stay in memory. Files under `/home` are saved by `sync`, by the automatic save every 5 s and before Restart. Since 1.5 stage 12 Live mode makes `/home/user` and its six folders in memory when the desktop starts; the Trash is made in memory when first needed (1.5 stage 13). Since 1.5 stage 15d Disk mode makes `/home/user` and each of its six folders that is missing again at every read-write mount (saved at once and logged `home: <n> folders made, <m> already there ...`; never on a `test=` boot), and Shut down saves `/home` before the power-off (1.5 stage 6).

**Protected system folders (since 1.5 stage 15d):** `/` and every mount point, `/tmp` and `/home` (in every mode), `/home/user` and its six standard folders, and the Trash's storage `/home/user/.local/share/Trash` with its `files` and `info` folders and their parents `/home/user/.local` and `/home/user/.local/share`. They can't be deleted, moved to the Trash, cut, moved, renamed or replaced, by Files, the desktop or the Console (`rm`, `rmdir`, `mv`; [commands.md](commands.md)); they can be opened and copied, and what is inside them stays fully usable.

**Settings files (since 1.5 stages 15e and 15f):** `/home/user/.config/madire/pins` (the M panel's pinned folders and files: one absolute path a line, at most 32, the file at most 4 KiB) and `/home/user/.config/madire/taskbar-pins` (the taskbar's pins: an absolute path or an app name `Files`, `Console`, `About` or (since 1.6a S4c-2) `Settings` a line, at most 9, at most 4 KiB). Both are read with strict checks (under `/home/user` only, no `.` or `..` part, no control byte; a bad file refused whole and logged), written whole through a `.new` file, kept on the disk in Disk mode and in memory in Live mode. System-wide settings go under `/etc` later (section 4). Since 1.6a three more files are in that folder:

- **`desktop-layout`** (D1, D2): the desktop icons' places, and on its second line the icon size, Auto arrange, Align to grid and Show desktop icons; at most 36,864 bytes.
- **`settings`** (S4c): the theme, the accent colour, the background and the glass strength, as Madire Settings or the `theme` command set them; exactly five lines, at most 512 bytes:

  ```
  madire-settings 1
  mode=dark|light
  accent=blue|teal|green|amber|orange|rose|purple|slate
  background=wallpaper|night|ocean|pine|sand|clay|rose|plum|graphite
  glass=subtle|medium|strong
  ```

  No file, or a file with anything wrong in it: the defaults (Dark, Blue, the wallpaper, Medium), and the file is replaced only when a setting changes. A file of a later version, or one that can't be read whole, is never written over: a change then lasts until the restart, and a message says so once.
- **`desktop-layout.damaged`** (S4c): when `desktop-layout` can't be read as written (a bad line), its bytes are copied here unchanged before the first save that replaces it (at most 36,864 bytes). An earlier copy is never replaced (S5): the next ones are `desktop-layout.damaged-2` to `desktop-layout.damaged-9`, the first free name each time, and bytes that one of them holds already are not copied again. Nothing reads them back: they are there for you, and you may delete them. If the damaged file can't be copied (it is bigger than that, all nine names are taken, or the copy fails), it is not written over: a message says which file is damaged and that icon places are not being saved; move the file away (to the Trash or another folder) and saving works again. The folder `.config` is hidden: turn on *Show hidden files* (right-click in Files' empty space) first.
- **What Madire writes over** (S4c): before *every* save of `desktop-layout`, the file that is there at that moment is looked at, not only the one found at the start. No file, or the one Madire read or wrote itself: it is replaced. A damaged one: copied first, as above. Never written over: a file of a later version (kept silently; the log says so), one that can't be read, one too big to copy, a half-made copy that Files itself left there and could not remove (until the restart: after it, what is left looks like a damaged file), and a good file you put there yourself while Madire runs (a message says so once; your file is used at the next start). The file is looked at once more in the same hold of the file lock as the rename, so a file that arrives in between is not lost either; so is the new file itself (S5): if a program has it open, or its bytes are not the ones Madire wrote, it is not renamed, and the save is made again. If the disk is full, the message says so and what to do. `settings` is checked the same way, by its own rules above: a good or damaged file put there by hand while Madire runs is replaced at the next change.
- **Saves that wait** (S4c): while Files copies, moves or asks a question, both files' saves wait until it ends. They also wait while a program has the file open (a `cp` onto it, for example): a file that may be half written is never read as finished, copied as damaged or replaced. Your change shows at once and is kept in memory; it is saved when the program closes the file, by the rules above.
- **Turning off or restarting** (S4c): Shut down, Restart, `poweroff` and `reboot` first stop a running file action, for at most 3 seconds, and then make the saves that wait, for at most 2 seconds more. The last save of everything in `/home` then has up to 10 seconds of its own, so turning off or restarting takes about 15 seconds at most, and normally far less. If the stop runs out of time, what is left of the half-made copy stays in the target folder under its name; a move between two disks uses hidden names, so show hidden items in Files to find them: `.madire-move-1` in the target folder is a half-made copy, and `.madire-move-del-1` in the original folder is the original, or what is left of it, whose full copy is already in the target folder. Your other files are not touched. If a save fails, its time is up or a program still has the file open, the save is skipped, and the old file stays as it was. Madire turns off or restarts in every case.

Each is written as `<name>.new`, read back and compared, then renamed over the old one, so a power cut leaves the old file or the new one, whole (checked after every disk write of a saving session, and with only some of the writes between two flushes on the disk: `tests/disklog_cut.py`, part stress). These `.new` names are Madire's own: each save first removes one left there by a save that was cut short, unless a program has it open (the save then waits), and a save that fails removes the one it made, and only that one.

| Part | Arrives with | Note |
|---|---|---|
| `/`, `/home`, `/tmp` | 1.0 (done) | In memory (Live mode) |
| `/home` on disk (an ext2 filesystem mounted at `/home`), with `/home/user` and its six folders (seven until 1.5 stage 13) | 1.4 (storage; done), **Disk mode only** | Only on a marked virtual test disk ([plans/1.4.md](plans/1.4.md)); everything else (`/`, `/tmp`) stays in memory exactly as in 1.0. While there are no user accounts the user is called `user`; the folders are made at the first mount if missing. Live mode is unchanged: `/home` stays an empty folder in memory, with no `/home/user` |
| The whole tree on disk (`/boot`, `/etc`, `/opt`, `/root`, `/usr`, `/var`, `/var/log`, the `/bin` and `/lib` links, and the empty `/media`, `/mnt`, `/run`) | Later (the installer, which creates a disk to boot from) | The disk filesystem creates the tree; files kept across restarts. Live mode keeps the tree in memory |
| `/home/<user>` for real users, `/root` as the administrator's home | Users | Created when a user is created (`user` is renamed or replaced then) |
| `/dev` | A virtual filesystem for devices | Needs the disk and hardware drivers to have devices to show |
| `/proc`, `/sys` | Virtual filesystems made by the kernel | Needed by many Linux programs; with or before the Linux-compatibility milestone |
| `/etc` with real settings | Settings storage | Settings kept as text files under `/etc` |
| `/usr/bin` with programs | The SYSTEM commands as separate programs (today they run inside the kernel console), then the package manager | Programs are boot modules until then |
| `/var/log` with the system log | The service manager and `logs` | `dmesg` stays the kernel's own log |

## 4. Configuration files under `/etc`

Configuration that Linux keeps in files stays in files, under `/etc`. They are not commands (see [commands.md](commands.md), section 9):

| File | What it holds | Read by |
|---|---|---|
| `/etc/fstab` | The filesystems attached at start, and where | The start-up; `mount` and `umount` attach and detach filesystems by hand |
| `/etc/sudoers` | Who may run commands with administrator rights | `sudo` |

More files are added to this table as their milestones arrive (for example the host name and the time zone, with settings storage).
