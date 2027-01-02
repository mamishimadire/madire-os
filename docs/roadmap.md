# Roadmap

Each milestone must build, pass `make test`, boot in VirtualBox, and update the docs before the next one starts. [PROGRESS.md](PROGRESS.md) has the commit history, the tests at each milestone, the decision log and the longer-term direction.

| Milestone | Goal | Status |
|---|---|---|
| **0.1** | Bootable ISO: GRUB, 32-bit kernel, boot screen | done (booted in VirtualBox 2026-09-27) |
| **0.2** | CPU foundation: own GDT, IDT, exception handlers, crash screen; PIC remapped and masked; VGA/serial split into `drivers/`; `kprintf`; Madire M logo drawn in text mode | done (booted in VirtualBox 2026-09-27) |
| **0.3** | Memory foundation: validated Multiboot memory map, reservations (low 1 MiB, kernel, boot data, modules), bitmap physical page allocator, boot self-test, real RAM figures on screen | done (booted in VirtualBox 2026-09-28) |
| **0.4** | Hardware interrupts: IRQ layer (registration, mask/unmask, single EOI point); PIT timer at 100 Hz on IRQ0 (uptime, bounded waits); PS/2 keyboard on IRQ1 (set 1 decoder, modifiers, extended keys, 64-event queue); idle event loop; timer/keyboard/IRQ self-tests and diagnostics | done (booted in VirtualBox 2026-09-28) |
| **0.5** | Kernel console and basic command shell: scrolling 80×25 console with hardware cursor; line editor (insert, Backspace, Delete, Left/Right/Home/End, 71 characters); parser; `help`, `clear`, `version`, `uptime`, `mem`, `cpu` (CPUID), `echo`; pure modules unit-tested; console session tested through the real keyboard path | done (booted in VirtualBox 2026-09-28) |
| **0.6** | Paging (virtual memory foundation) and kernel heap: identity-mapped kernel with page 0 unmapped (NULL guard), kernel code read-only (CR0.WP), free RAM unmapped; page tables walk-checked before paging is enabled; recursive page-table access; map/unmap/translate with per-page TLB flushes; physical-access window; decoded page-fault crash line; `kmalloc`/`kcalloc`/`kfree`; `mem` shows paging and heap figures | done (booted in VirtualBox 2026-09-28) |
| **0.7** | 64-bit long mode, kernel still identity-mapped at 1 MiB: 32-bit boot stub (CPU checks, clear message and halt without long mode or PAE, temporary tables, switch to long mode); 64-bit GDT, TSS and IDT; 4-level paging, walk-checked before it is loaded; NX on everything except kernel code; IST1 double-fault stack and unmapped guard pages below the kernel and IST1 stacks; heap moved to `0xFFFFFE8000000000`; 64-bit crash screen; `pfnx` and `stackoverflow` diagnostics; boot-module integrity check; the 32-bit build dropped | done (booted in VirtualBox 2026-09-29) |
| **0.8** | Higher-half kernel: reproducible build (sorted link order, `make repro`); `.devcontainer/` proven on a fresh Codespace; kernel linked and run at `0xFFFFFFFF80000000` + physical (PML4 slot 511, `-mcmodel=kernel`); physical view at `0xFFFF800000000000` (slot 256) for the low 1 MiB and the boot data only; the lower half empty once the kernel's tables are loaded, proven by the walk-check, the self-test and the new `pflow` diagnostic; kernel stack high-water mark (`mem` row); boot-module result on the screen | done (booted in VirtualBox 2026-09-30) |
| **0.9** | Processes, part 1: kernel threads and a preemptive scheduler. Threads with their own 16 KiB stacks and unmapped guards (PML4 slot 507); context switches that keep RFLAGS; round robin with a 50 ms slice, preempting at the end of an interrupt; sleep, join, exit codes, detached threads; a preemption-disable count that makes the heap, frame allocator, paging and output safe between threads; the screen kept to thread 0; a scheduler self-test at every boot; `ps`; two new Diagnostics entries; scripted VirtualBox acceptance (`scripts/vbox-acceptance.ps1`) | done (booted in VirtualBox 2026-10-05) |
| **0.9.1** | Shell commands that need no new kernel foundations: `history` (the last 16 lines, Up/Down recall), `uname [-a]`, `hostname` (fixed), `date` (from the RTC, no time zone), `dmesg [lines]` (a 32 KiB kernel log), `reboot` (with a `yes` confirmation; keyboard-controller reset with a triple-fault fallback), `help <command>` and `<command> --help` for every command; the command standard `docs/commands.md` at MOCS v0.2 | done (booted in VirtualBox 2026-10-06) |
| **0.9.2** | Console scrollback: the last 1000 lines with their colours, Shift+PgUp / Shift+PgDn (24 lines a page), a reverse-colour indicator on the last row while scrolled back, `clear` keeping the screen in scrollback. Key-event logging off by default: only with the boot option `keylog` or during the keyboard diagnostics, before any password input exists; a binding secret-input rule for future prompts. `commands.md` at MOCS v0.3 | done (booted in VirtualBox 2026-10-06) |
| **0.10** | Processes, part 2: user processes. User mode (ring 3) with SMEP, SMAP and CR0.EM; one address space per process, the kernel half frozen at boot; `SYSCALL` with six Linux x86-64 system calls (`write`, `sched_yield`, `nanosleep`, `getpid`, `exit`, `exit_group`; for porting Linux applications, Chromium and Wine later), returning with `IRETQ`; `copy_from_user`; faults in a program contained to that program; 19 built-in test programs; a user-mode self-test at every boot; Diagnostics entries 16–26; the crash screen names SMEP/SMAP faults; the tests read the version once; `commands.md` at MOCS v0.5 | done (booted in VirtualBox 2026-10-09) |
| **0.11** | Processes, part 3: programs and process management. A strict ELF64 loader; programs delivered as boot modules (7 on the default GRUB entry) and loaded through one path; `run`, `run -b`, `kill` (asks first), `ps` with process numbers, Ctrl+C; program output on the screen through a queue drained by thread 0, with back-pressure; policy (b) (turns at most 5 ticks); `timer_ticks()` without `cli`/`sti`; a stall-capture test harness and `scripts/remote-regress.ps1`; `commands.md` at MOCS v0.6 | done (booted in VirtualBox 2026-10-10) |
| **0.12** | Shell improvements, no filesystem: "Did you mean" suggestions, help in sections, `prompt`, `alias`/`unalias`, `set`/`unset`/`export`/`env` (in memory), `sleep`, `presskey`, `time`, `kill -y`; bounded diagnostic waits; GitHub Actions as the official, sharded regression; an automated VirtualBox `shell` group; `commands.md` at MOCS v0.7 | done (tag `v0.12`, `879342e`; booted in VirtualBox 2026-10-12) |
| **0.13** | The bootloader: GRUB → Limine v12.9.3 (BIOS only, still Multiboot 1; [plans/0.13.md](plans/0.13.md)): the ISO built with `xorriso` and `limine bios-install` from the pinned binary package (SHA-256 checked); `limine.conf` with the default entry and the Diagnostics directory; the kernel unchanged except its version string; `scripts/check-multiboot.py` instead of `grub-file`; the checks renamed "boot menu"; GRUB removed from the build; the VirtualBox automation for Limine's menu; `THIRD_PARTY_NOTICES` | done (tag `v0.13`; booted in VirtualBox 2026-10-12) |
| **1.0** | The filesystem ([plans/1.0.md](plans/1.0.md)): a VFS layer and a RAM filesystem (1024 nodes, 2 MiB per file, a budget of up to 32 MiB of file pages), the **Live mode** (files in memory only, labelled on the console, in `version` and `df`); 21 new Linux x86-64 system calls for files and folders, `write` through descriptors (16 per process, 256 open files); the VFS lock (a FIFO ticket lock, holders with preemption off); System V program start-up (argc, argv, envp, auxv); the console's file commands `pwd`, `cd`, `ls`, `mkdir`, `rmdir`, `touch`, `stat`, `cat`, `rm`, `cp`, `mv`, `df`, `du` and `>`/`>>`; `help` on one screen; the kernel gate moved to 4 MiB; Madire's licence files at the ISO root; the VirtualBox `files` group; `commands.md` at MOCS v0.8 | done (tag `v1.0`; booted in VirtualBox 2026-10-17) |
| **1.1** | "Polish" ([plans/1.1.md](plans/1.1.md)): **boot branding, phase A**: Limine's menu hidden behind a key (2 s, nothing drawn without a key), shown on a 1024×768 Madire wallpaper drawn by `scripts/make-wallpaper.py` (Python standard library only, the M from `kernel/logo.c`'s strokes, original letterforms), the Diagnostics entries unchanged; **keyboard polish**: Num Lock (on at start; the keypad follows it), Scroll Lock, the keyboard lights (a new pure exchange module, `drivers/keyboard/ps2leds.c`), Ctrl+C, Esc and Tab (command names) at the prompt, the ISO key; `tests/qmp_keys.py`'s greeting fix and 20 ms hold; QEMU checks of the menu read back from the screen and of the lights from QEMU's keyboard trace; the VirtualBox `keywindow` group and light rows; `commands.md` at MOCS v0.9 (with the planned commands, Linux equivalents) and [filesystem.md](filesystem.md) v0.1 | done (tag `v1.1`; booted in VirtualBox 2026-10-22) |
| **1.2** | "Graphical boot and console" ([plans/1.2.md](plans/1.2.md)): the Madire Design Guide v0.1; a framebuffer through Limine's Multiboot 1 video request (1024×768×32 asked for, VGA text kept as the fallback), mapped in PML4 slot 506 with a back buffer; the pure drawing library; the framebuffer console with the Terminus font (SIL OFL 1.1) and display scaling (100–200 %); the crash screen in graphics; the PS/2 mouse (IRQ12) and a pointer; the splash on a procedural wallpaper with its ready state (**boot branding, phase B**); the default entry in graphics, the Diagnostics in text mode; `display`; the shared i8042 module; the VirtualBox `graphics` group and the view VM `MadireOS-View`; `commands.md` at MOCS v0.10. The desktop moved to 1.3 at the checkpoint | done (tag `v1.2`; booted in VirtualBox 2026-10-23) |
| **1.3** | "The desktop" ([plans/1.3.md](plans/1.3.md)): the Madire Design Guide v0.2 (window chrome, menus, the dialog, the taskbar, the contrast table); a compositor on thread 0 that owns the back buffer from System ready, with damaged rectangles, a cached background and window surfaces in slot 506 (and their fallbacks); Madire's own pure toolkit (drawing, stroke icons, widgets, windows, menus, the dialog); **the desktop on the default path**: the wallpaper with the M, a taskbar with the M button and a clock, the pointer, the M menu (About, Console, Restart; also by the Windows key), a right-click menu, the About window, the **Console window** (the shell unchanged, 80×25 at the screen's scale), the Restart dialog; windows dragged, raised, focused and closed; the console keys Ctrl+L, Ctrl+A/E/K/U/W; Esc during the splash, `verbose`, failures and every other `test=` boot keep 1.2's full-screen console; the VirtualBox `desktop` group through injected mouse events; owner-run VM steps; `commands.md` at MOCS v0.11. The Calculator was skipped at the checkpoint | done (tag `v1.3`; booted in VirtualBox 2026-10-30) |
| **1.4** | "Storage" ([plans/1.4.md](plans/1.4.md)): a PCI scan; an AHCI driver (polled, one command at a time); MBR and GPT reading; the write guard (a virtual disk model, the Madire test marker, the label `madire-test`); ext2 from its specification (read and write cores, ordered save classes, pending frees) mounted at `/home` on a marked test disk: **Disk mode** with `/home/user` and seven folders, `sync`, an automatic save every 5 s and the save before Restart; Live mode unchanged without one; `sync` and `disk` (MOCS v0.12); power-cut tests checked by `e2fsck`; the VirtualBox `storage` group with pristine disk copies and the Kali disk check | done (tag `v1.4`; booted in VirtualBox 2026-11-12) |
| **1.5** | "The Files app and the desktop folders" ([plans/1.5.md](plans/1.5.md)): the Files app (list and grid, the home folders, This PC, the Trash with Restore, copy, move, rename, drag and drop, one action at a time with its progress), the desktop's icons, the M panel with pins, the taskbar's pins, menus everywhere (right-click, the Menu key, Alt+Space), the text clipboard, window management (minimise, maximise, snap, resize, Alt+Tab), the keyboard shortcuts, the pointer set, Shut down (ACPI power-off); details in [PROGRESS.md](PROGRESS.md) | done (tag `v1.5`) |

The milestones after 1.5 are listed below under [After 1.5](#after-15-the-owners-order); the earlier plan, as it was written after 0.12, under [Planned milestones](#planned-milestones-after-012).

**Test infrastructure milestone** (planned for when a full regression exceeds about 60 minutes; 0.11's runs took 46–53): test tiers (a quick set per stage, the full set before TESTED), consider a KVM-capable runner, and screenshot-comparison tests for graphics. **Done in 0.12:** the regression runs on GitHub Actions, sharded in parallel jobs (about 15–20 minutes); `scripts/remote-regress.ps1` downloads the per-boot serial logs; every diagnostic wait for ticks is bounded (the documented exceptions are in [PROGRESS.md](PROGRESS.md)). The local Kali VM is for builds and unit tests only ([AGENTS.md](../AGENTS.md)).

## Planned milestones after 0.12

In this order. 0.13, 1.0, 1.1, 1.2, 1.3, 1.4 (storage) and **1.5** (the Files app and desktop folders) are done. **Since 2026-12-07 the owner's order after 1.5 is in [After 1.5](#after-15-the-owners-order)**: the window interface and Settings first (v1.6), then UEFI boot (v1.7), the installer (v1.8), networking (v1.9) and users (v2.0); the version numbers below (for example "UEFI boot, as 1.6") are the earlier plan's. The others are unscheduled. Each needs its own plan and the owner's approval. The references are in [references.md](references.md), each read under its rule (READ FULLY, STUDY ONLY or INSPIRATION ONLY).

1. **0.13: the bootloader, GRUB → Limine: done** (tag `v0.13`; [plans/0.13.md](plans/0.13.md), [evaluations/limine.md](evaluations/limine.md)). Reference: [Limine](references.md#ref-limine). Limine replaced GRUB as the only separate boot tool (AGENTS.md section 11, item 5).
2. **1.0: the filesystem: done** (tag `v1.0`; [plans/1.0.md](plans/1.0.md); what it delivered is in the table above and in [architecture.md](architecture.md), *Filesystem*). As planned: a VFS layer with a RAM filesystem first. A **Live mode**: booting from the ISO with a RAM filesystem, clearly labelled as Live, with no saving. New system calls use Linux numbers and behaviour from the start. Decided at the 1.0 planning: whether program start-up moves to the System V layout (argc, argv, envp, auxv; see the follow-ups in [PROGRESS.md](PROGRESS.md)), and how to handle the kernel size (the margin below 2 MiB fell from 164 KiB to 128 KiB during 0.12). References: [xv6](references.md#ref-xv6), [SerenityOS](references.md#ref-serenity), [Linux](references.md#ref-linux) (documents only).
   - **1.1 "Polish" (done, tag `v1.1`; [plans/1.1.md](plans/1.1.md)),** added between 1.0 and graphics: the boot branding's phase A (the hidden, branded boot menu; *Boot experience*, item 1 below) and keyboard polish (Num Lock and the keypad, Scroll Lock, the lights, Ctrl+C, Esc and Tab at the prompt, the ISO key). The keyboard items it deferred are listed in [PROGRESS.md](PROGRESS.md) (follow-ups from 1.1).
3. **Graphics: done as 1.2, "graphical boot and console"** (tag `v1.2`; [plans/1.2.md](plans/1.2.md); what it delivered is in the table above and in [architecture.md](architecture.md), *Display*). The **Madire Design Guide** v0.1 first ([design/design-guide.md](design/design-guide.md)), then the framebuffer, the Terminus console with display scaling, the mouse and the pointer, and the boot branding's **phase B**, the splash (*Boot experience*, item 2). At its checkpoint the desktop moved to 1.3.
   - **1.3: the desktop, done** (tag `v1.3`; [plans/1.3.md](plans/1.3.md); what it delivered is in the table above and in [architecture.md](architecture.md), *Desktop*). It started with a report-only design session, as 1.2 did; the right-click menu was included, the **Calculator was skipped** at the checkpoint (it comes later as a user-space app, item 7 below).
   - **The resolution and Settings path:** first a choice of mode through **Limine's `resolution:` option** (per boot entry; proven in 1.2 by the 800×600×24 test ISO), so a mode can be picked at boot without a driver that sets modes; **run-time mode changes later** (a Display page in Settings, after storage: item 7 below), with a mode-setting driver, then UEFI's GOP and native resolutions on real hardware (1.6 and the modernisation track). `display` stays read-only until then.
   - **Desktop, later:** start menu with app search, widgets, notifications, system tray (the Files app, desktop icons and window management: 1.5, item 5 below).
   - **Settings categories:** Home, System, Display, Sound, Network, Bluetooth & devices, Apps, Accounts, Personalization, Time & language, Accessibility, Privacy & security (Madire Security Center), Updates, Developer.
   - References: [elementary](references.md#ref-elementary) (HIG), [KDE](references.md#ref-kde), [GNOME](references.md#ref-gnome), [XFCE](references.md#ref-xfce) and the other desktop entries, [Apple Open Source](references.md#ref-apple), [SerenityOS](references.md#ref-serenity), [Dunst](references.md#ref-dunst) (notifications), [Plank](references.md#ref-plank) (dock); icons: [Fluent UI System Icons](references.md#ref-fluent) (inspiration only) and [Papirus](references.md#ref-papirus) (study only, never shipped); Madire designs its own icon set.
   - References added in 1.0 (see [references.md](references.md), each under its rule): [LVGL](references.md#ref-lvgl) and [SDL](references.md#ref-sdl) (ideas; possible libraries only with approval), [ToaruOS](references.md#ref-toaruos) and SerenityOS's mouse and GUI code (ideas only), [Nano-X](references.md#ref-nanox) (study only), the [QEMU standard VGA](references.md#ref-qemu-vga) and [Bochs](references.md#ref-bochs) display interface and [Linux DRM](references.md#ref-linux-drm) (documentation only), the [OSDev PS/2 mouse page](references.md#ref-osdev-mouse) (ideas only); fonts: [Terminus](references.md#ref-terminus) as the default first bitmap font, [Spleen](references.md#ref-spleen) a candidate only, [Noto](references.md#ref-noto) and [Inter](references.md#ref-inter), rasterized by [stb_truetype](references.md#ref-stb) if approved; [Mesa](references.md#ref-mesa), [Vulkan](references.md#ref-vulkan) and [OpenXR](references.md#ref-openxr) for the far future.
4. **Storage, as 1.4: done** (tag `v1.4`; [plans/1.4.md](plans/1.4.md); what it delivered is in [architecture.md](architecture.md), *Storage*): an AHCI driver, MBR and GPT reading, the write guard, and **ext2** built from its specification only, mounted at `/home` on a marked virtual test disk (**Disk mode**: `/home/user` and its folders kept across restarts; Live mode unchanged without one); `sync` and `disk`. **Madire's own filesystem later**; the whole tree on disk and booting from it come with the installer.
5. **The Files app and the desktop folders, as 1.5: tested** ([plans/1.5.md](plans/1.5.md); the release is its stage 18b). As planned: **First, from 1.4:** (a) **a per-disk I/O lock**, so the VFS lock is no longer held while waiting for disk commands and FLUSHes (before any mount command, hot-plug or installer); (b) the ext2 write core's tables (about 139 KiB of `.bss`) moved to pages allocated at the mount, so Live mode costs nothing; (c) **Shut down**, as a small stage (see *Power and session* below). **Then** the **Files app** with the home folders (Desktop, Documents, Downloads, Pictures, Music, Videos) and a **Trash** that follows the [FreeDesktop Trash specification](https://specifications.freedesktop.org/trash/latest/) (`files/` and `info/` with each item's original path; Restore and Empty), a **Files-style desktop** (feature ideas from [Files](references.md#ref-owner-list), not its look; the design is 1.5's plan); **desktop icons**; the right-click menu's **New Folder** and **New File** (with a text box for the name); **window management** (minimise, with window buttons on the taskbar; maximise; resizing by the edges; maybe snapping; Madire's own stroke icons); and the **mouse scroll wheel** (the PS/2 IntelliMouse mode; a use for the middle button). **An idea, not committed:** boot-phase markers with a TSC or uptime timestamp in the serial log, so boot timing can be split into phases without VirtualBox's own log (1.4's risk 13 sample showed the spread in the kernel's early phase).
6. **UEFI boot, now v1.7** (the owner's order, 2026-12-07; before the installer): the switch of boot protocol (from Multiboot 1 to Limine's own protocol: the framebuffer through GOP, the memory map, later all CPU cores and ACPI), a UEFI ISO, and the test VMs in UEFI mode (a VM change, needing the owner's approval). The modernisation track's first step.
7. **Later desktop steps** (each needs its own plan and approval; since 2026-12-07 the window interface is v1.6 and the apps follow the order in [After 1.5](#after-15-the-owners-order)), as first planned:
   - **A window interface for user programs**, so programs, not only the kernel's toolkit, can open windows.
   - **The Madire Calculator:** a user-space app with Standard, Scientific and Financial modes, in Madire's own design (after storage and the Files app; skipped in 1.3).
   - **Typing on the desktop opens the M menu with a search box**, and the Console gets its own shortcut.
   - **The screen resolution chosen in Settings**, after storage (the display path in item 3 above).
   - **Media apps** (added in 1.4 stage 15a, the owner's wording): "Media apps (after the v1.5 Files app and the window interface for user programs): Picture Viewer first (an image decoder, e.g. stb_image, only after licence check and owner approval); Music Player with the audio milestone (sound driver HD Audio/AC'97, mixer, decoders e.g. miniaudio, dr_libs, stb_vorbis); Video Player with the audio+video milestone (e.g. dav1d, libvpx). Every library permissive-licensed and owner-approved; no GPL/LGPL in Madire's own code — FFmpeg-type software only ever as a separate app (e.g. in the Madire Store)."
8. **Installer.**
   - First a **text installer**: erase-the-whole-disk only, with a typed confirmation, on **VirtualBox virtual disks only**. It creates a small FAT boot partition (Limine reads only FAT and ISO 9660) and a Madire filesystem partition.
   - Then real-hardware USB boot (after UEFI), Secure Boot later, a graphical installer, and dual boot next to Windows last.
   - Installer and disk-writing code only ever runs against virtual disks, never the development laptop's real disks ([AGENTS.md](../AGENTS.md)).
9. **Networking:** a virtual network card driver, TCP/IP, DNS, HTTP. The first stack candidate is [lwIP](references.md#ref-lwip) (BSD), used **only behind Madire's own Linux-compatible socket layer**: applications never call lwIP directly, so it can be replaced later.
10. **The Linux-compatible foundation** (the C library / POSIX milestone): system calls that match Linux exactly (numbers and behaviour), [musl](references.md#ref-musl) (MIT) as the C library, System V program start-up, and timeouts or non-blocking forms for `thread_join` and `process_wait`. Reference: [Linux](references.md#ref-linux) (man pages and the system-call table only).
11. **TLS:** [Mbed TLS](references.md#ref-mbedtls) (Apache-2.0), licence-checked, in `third_party/`.
12. **Audio and video playback:** a sound driver and decoders. H.264 needs patent licensing; DRM (Widevine) is a business matter, much later.
13. **The Madire Browser:** a text-mode browser (Madire's own), then [Ladybird](references.md#ref-ladybird), then a [Chromium](references.md#ref-chromium)-based Madire Browser. At that milestone: choose between a native Chromium port and running Linux Chrome through the compatibility layer. [WebKit](references.md#ref-webkit) and [NetSurf](references.md#ref-netsurf) are study only (LGPL/GPL).
14. **Linux apps** through the same compatibility layer, to fill the Madire Store.
15. **Long-term direction: Windows apps** through [Wine](references.md#ref-wine) running **on top of the Linux layer**. Wine is installed separately by users and is never part of Madire's code. Reference for Windows itself: Microsoft's public documentation ([ReactOS](references.md#ref-reactos) entry).

**The modernisation track continues alongside** (see below): UEFI (with Limine's own protocol: framebuffer, all CPU cores, ACPI; its first step is v1.7, item 6 above), APIC, multi-core, USB, all RAM, Wi-Fi and Bluetooth; ARM64 later, for the phone version.

Order decided in 0.7 planning: 64-bit long mode (0.7), then the higher-half kernel (0.8), then processes and the filesystem (1.0). In 0.9 planning, processes were split in two: kernel threads and scheduling (0.9), then user processes (0.10); in 0.10 planning, programs and process management were split off into 0.11 (done 2026-10-10). The small 0.9.1 (shell commands) and 0.9.2 (scrollback, key logging off by default) were added afterwards, before 0.10.

Of the candidate items listed for 0.8, the reproducible build, the stack high-water mark and the boot-module result on screen were included. Making the `test_reserve` unit test independent of the test binary's load address was deferred to a later milestone.

## After 1.5: the owner's order

The owner's order of 2026-12-07 (each milestone needs its own plan and the owner's approval). The item-by-item list, with each item's prerequisites and origin, is [backlog.md](backlog.md) (sections 3 to 6, folded in here at 1.5 stage 18a); this section is its summary, and the backlog continues for the next milestone.

| Milestone | What |
|---|---|
| **v1.6** | The **window interface for programs** (decision 14 of [plans/1.5.md](plans/1.5.md); its blockers today: no FPU/SSE state saved, no `mmap`, no input-event system calls or window protocol) and **Madire Settings** with **Light mode** (Dark stays the default until the owner decides at v1.6); **Notepad**; **desktop shortcuts** (a shortcut file with the arrow overlay, "Create shortcut", a folder dragged onto the desktop makes one); **dragging items out of the Trash** onto a folder or the desktop (restored there, as on Windows); the 14 items of 1.5's audit of the desktop against Windows; Files' sidebar Pin/Unpin; the Console's file-name completion and shell quoting |
| **v1.7** | UEFI boot (item 6 above) |
| **v1.8** | The installer (virtual disks only, [AGENTS.md](../AGENTS.md) section 6; needs UEFI) |
| **v1.9** | Networking ([lwIP](references.md#ref-lwip) behind Madire's own socket layer, only with the owner's approval of the library) |
| **v2.0** | Users, login, Lock, permissions |

**The split of v1.6** (the owner's decisions; [plans/1.6.md](plans/1.6.md), section B, with every item's place in section B2; one release and one tag, `v1.6`, after 1.6c):

- **1.6a (done: TESTED and accepted, 2 Jan 2027; not released):** the desktop's keys (type-to-select, Ctrl+Alt+T); undo and redo; **the desktop refresh, part 1** (R0-R4: graphics foundations, Inter, the Dark palette v2, frosted glass, the floating taskbar, the M panel, the App grid); movable desktop icons with the View, Sort by and New menus; Light mode; Madire Settings v1 (Home, Colours with eight accents and the glass strength, Background, Desktop, About).
- **1.6b (next), in this order:** keys and mouse packets handled in the order they came (a small data-safety step); **W1, open many at once** (several Files, Text Viewer and app windows, more than six windows); **W2**, the flexible Console window and scrolling wherever it is needed; opening documents and "Open with..."; **the window interface for programs**, with **Notepad** as its first program; Settings' Display and Time & language, the custom accent and background colours, the accent on the taskbar and title bars; **Picture Viewer** and **Screenshot**.
- **1.6c (refresh part 2):** first R5-R9 (the Settings pages Taskbar, Effects, Devices and Pointer, and Settings search; the animation engine; the widgets; notifications and Quick settings; the top bar and dock); then Settings' second part (picture backgrounds, themes, fonts, Start and Taskbar options, Accessibility, Storage, Power) and the desktop refinements: desktop shortcuts, dragging out of the Trash, the audit's remaining items, several actions at once, the taskbar's overflow, Files' sidebar Pin/Unpin, the Console's file-name completion and quoting.

**Settings, later** (each with its milestone): Lock screen and Sign-in (v2.0 or later), Sounds (the audio milestone), transparency effects, pointer choices ([pointers.md](pointers.md)), Network (v1.9), Accounts (v2.0), online pictures (v1.9). **Left out of Settings** (the owner, 2026-12-12): store links, help from the web, Get help, Give feedback, an account and sign-in banner, suggestions in the M panel, online daily pictures. The owner's Windows Personalization screenshots are a local, feature-only reference, never committed; Settings has Madire's own look.

**The apps, in this order** (the owner, 2026-12-12; each library permissive and approved by the owner, AGENTS.md section 11):

1. **Notepad** (v1.6b).
2. **Picture Viewer** (v1.6b; an image decoder such as stb_image only after a licence check and the owner's approval), with **Screenshot** beside it (v1.6b): the whole screen, one window or an area, also from the Print Screen key, saved to `~/Pictures/Screenshots` (a PNG writer such as stb_image_write, proposed for the owner's approval); copying a screenshot waits for an image clipboard.
3. **The Madire Calculator** (Standard, Scientific, Financial; after the musl C library).
4. **Music** (the audio milestone: a sound driver, a mixer, decoders).
5. **Video** (the audio and video milestone).
6. **The Madire Browser** (after networking; item 13 above).

**The website** (after v1.6; the owner, 2026-12-12): GitHub Pages from this repository, on the owner's light-blue design concept; a Download button on the `releases/latest/download/<file>` link, so every release's ISO keeps one fixed file name (from 1.5's release on); a founder section; GitHub Sponsors (`.github/FUNDING.yml`).

**The Console and scrolling** (the owner, 2 Jan 2027; 1.6b's third step, W2, after W1): the Console window resized, maximised and with a scroll bar (it is 80×25 in 1.5 and 1.6a); and the rule that whatever does not fit in a window, page or app can be scrolled to, with a ready scroll area for programs in the window interface ([backlog.md](backlog.md), section 4).

**Long-term items** (each needs its own plan and the owner's approval; the prerequisites in brackets):

- **Enterprise directory and sign-in (v2.x)** (networking, the musl/POSIX layer, users and permissions, true UTC time, TLS): LDAP and Kerberos clients, Active Directory domain join, Settings → Accounts → Access work or school (no Microsoft logos; standards-based sign-in only for Entra), and Madire Directory Services as the long-term idea. Docs use `example.local`, never a real company domain. References: [references.md](references.md#ref-enterprise).
- **Linux GUI app compatibility (a Wayland compositor)** (the musl/POSIX layer, the window interface for programs, shared memory, the input and font stacks): needed before Linux desktop apps can run as separate apps.
- **Android apps** (networking, users and permissions, the installer): run Android apps as Madire windows with their own desktop icons. Two possible routes: (a) a VM route like ApkStart (a Madire hypervisor using VT-x/AMD-V, running an AOSP x86_64 image), or (b) a container route like Waydroid (needs the Linux compatibility layer with namespaces, a Binder driver written as Madire's own code from public documentation, memfd, the Wayland compositor above, GPU acceleration, and an installed system; it does not work in Live mode). Only vanilla AOSP or LineageOS images; never Google Play or GApps images. References: [references.md](references.md#ref-android).
- **The Madire Linux environment** (the Linux compatibility layer with exact system calls, glibc-linked programs being a decision for that milestone; networking; users and permissions (root); the installer; packet capture for network tools): run Debian or Kali Linux userlands inside Madire, started from the Console (similar in spirit to WSL), so tools like nmap, tcpdump, tshark and later Wireshark can be installed with apt. Command-line tools first; graphical apps after the Wayland compositor. GPL tools run only as separate programs inside the environment, never in Madire's own code. It feeds the Madire Security Platform's security toolkit.
- **The Madire Security Platform** (Madire Defender and Defender Server, after v2.0): [backlog.md](backlog.md) section 6 and [PROGRESS.md](PROGRESS.md).
- **A phone version**, behind **the desktop completion gate** (the owner's rule, 2026-11-20): the phone version starts only after the desktop OS is complete: every desktop item in [backlog.md](backlog.md) (including everything skipped or outstanding since the beginning) is done, or explicitly deferred by the owner in writing. The gate's state is the backlog's Gate checklist, updated at every milestone release.

## Power and session (planned; added in 1.4 stage 0)

Each item needs its own plan and the owner's approval; none changes 1.4's stages.

1. **Shut down: 1.5, as a small stage.** It reuses 1.4's save-before-Restart step (every changed file under `/home` saved first, [plans/1.4.md](plans/1.4.md)), then powers off through a minimal ACPI power-off (the S5 sleep state). The Restart dialog may become a power menu (Shut down, Restart; Lock and Sleep added later). The commands `shutdown` and `poweroff` are already PLANNED in [commands.md](commands.md).
2. **Lock, with user accounts: the Users and permissions milestone.** A login screen (with the secret-input mode, AGENTS.md section 3), passwords stored on disk, file permissions.
3. **Sleep and the battery: a later "power management / real laptops" milestone.** Full ACPI, including an AML interpreter; drivers save and restore their state on resume. Any ACPI library only after the owner's approval and a licence check (AGENTS.md section 11).

## Madire AI removed

Madire AI removed (owner's decision, 2026-11-19). Madire OS plans no AI layer; it is a normal general-purpose operating system: no assistant, wake word or voice tools, no AI centre or local model runner, and no assistant or voice-typing shortcuts ([plans/1.5.md](plans/1.5.md), note (7)). Speech stays only as accessibility (a screen reader and dictation; [references.md](references.md#ref-speech)).

The Settings layout ideas from the owner's source list (Home, System, Network, Personalization, Apps, Accounts, Security, Updates, About) are ideas only next to Madire's own Settings categories (*Planned milestones after 0.12*, item 3, *Settings categories*, and [After 1.5](#after-15-the-owners-order)).

## Other items from 1.4 (planned, unscheduled; added in 1.4 stage 15a)

1. **True UTC for file times** (1.4's risk 35, Option B): store UTC with a time-zone offset instead of the RTC's value as it is; real dual-boot PCs keep the RTC on local time, as VirtualBox does. Needs a time-zone setting (Settings, *Time & language*).
2. **`MadireOS-View` with its own marked test disk** (an idea): so the owner can see Disk mode by hand; a VM change, needing the owner's approval (AGENTS.md section 6).

## Boot experience, diagnostics and system information (planned, unscheduled; added after 0.13)

Each item needs its own plan and the owner's approval; none is scheduled.

1. **Boot branding, phase A: done in 1.1.** The menu hidden behind a key (2 s; without a key Limine draws nothing and Madire boots, so normal users auto-boot), a Limine wallpaper with the Madire logo, title, tagline and version (original artwork, drawn by Madire's own script), Limine's own name and help text hidden. The Diagnostics list kept flat, with its positions unchanged (decision D4 of 1.1: regrouping would make a 37-row list); regrouping stays possible later.
2. **Boot branding, phase B, with the Madire Design Guide: done in 1.2** (the splash).
   - The Madire splash on a procedural wallpaper drawn from the Design Guide, with "Booting Madire OS" and moving dots, and at System ready "Press any key to open the console". Since 1.3 the splash hands over to **the desktop** at System ready (the M stays where it was). **Still to come:** a login screen (with the secret-input mode, AGENTS.md section 3).
   - The wallpaper script in integer-only maths, byte-identical on every machine (the 1.1 follow-up): done.
3. **Diagnostics grow with each milestone.** Storage tests with 1.0 and the disk driver; graphics tests with graphics; PCI scan and disk detection with the disk driver; network tests with networking; USB and multi-core tests with the modernisation track; larger stress tests (10,000 processes, memory pressure) at any time. No empty diagnostic group before its feature exists.
4. **A hardware information command:** CPU, RAM, boot loader, kernel version, uptime and the memory map; later PCI devices. The command standard already plans a name for this summary, `system` ([commands.md](commands.md): "a readable summary of the whole system: OS, version, CPU, memory, disks, devices, uptime"), and `devices` and `lspci` for hardware lists; no new command name is added without the owner's approval.
5. **Study-only references for boot and desktop design:** Plymouth (a boot splash system; GPL-2.0-or-later) and COSMIC (a desktop; its components are GPL-3.0, its toolkit `libcosmic` MPL-2.0). Both are **study only**: their design may be studied, no code, text or assets are copied (AGENTS.md section 11). They are added to [references.md](references.md), with their read rule, before they are first used.

## Later stages (direction only; planned, not committed)

- **Toolchain:** a dedicated `x86_64-elf` cross-compiler if the host compiler ever becomes a problem; CI build on every push (GitHub Actions); `test_reserve` independent of the test binary's load address
- **Memory:** 2 MiB pages for the kernel, a heap that can give memory back, faster `kfree` validation (today it checks the whole heap on every free), per-CPU or interrupt-safe allocation; use RAM above 4 GiB; reclaim ACPI-reclaimable memory after the ACPI tables are parsed; revisit the whole-low-1 MiB reservation when something needs low memory (e.g. starting other CPU cores)
- **Platform:** UEFI boot and an installer, framebuffer graphics (the logo's stroke geometry can then be drawn with smooth edges), SMP (multiple CPUs; real locks replacing the 0.9 preemption-disable count), Local APIC/IOAPIC instead of the 8259 PIC
- **Scheduling:** priorities, a configurable slice (shorter turns inside guarded sections came with policy (b) in 0.11)
- **Processes (after 0.11):** saving FPU/SSE state so programs can use it (CR0.EM is set in 0.10); threads inside a process, signals, `fork`/`exec`; returning with `SYSRET` where it is safe; growing user stacks; atomic user copies before any unmapping system call (the binding check-then-copy rule)
- **Hardware and drivers:** storage (ATA/AHCI/NVMe), disk filesystems, mouse, USB, network, Wi-Fi, Bluetooth, audio, sensors, all behind a Hardware Abstraction Layer
- **Console:** completing file paths and aliases (command names since 1.1), Ctrl+D once `exit` exists (Ctrl+L, Ctrl+A/E/K/U/W came in 1.3; [commands.md](commands.md)), word-aware wrapping of long output lines, history and scrollback kept across restarts (command history exists since 0.9.1, scrollback since 0.9.2)
- **Input and time:** non-US layouts and AltGr, input methods, F1–F12, Insert's overwrite mode (keyboard lights and Num Lock came in 1.1); PS/2 waits bounded by the timer before real hardware; RTC interrupts, HPET or a calibrated TSC for finer timing
- **Security:** the Madire Security Platform (see [PROGRESS.md](PROGRESS.md))
- **User experience:** graphics and desktop, settings, accessibility, languages, power management, backup and recovery, built-in apps, system utilities
- **Apps and distribution:** application runtime, the Madire Browser, the Madire Store, update system
- **Later:** virtualisation and containers, speech for accessibility (a screen reader and dictation), enterprise management, media codecs (licensing required)

Phones (likely ARM64) come after computers and laptops, which is why CPU-specific code stays under `kernel/arch/`.

## Modernisation track (planned, not committed to milestones yet)

### 1. Legacy pieces used today, and their modern replacements

| Today (simple, legacy) | Modern replacement (later) |
|---|---|
| GRUB, Multiboot 1 (until 0.12; since 0.13 Limine with Multiboot 1) | Limine's own boot protocol: framebuffer, all CPU cores, ACPI |
| BIOS boot | UEFI boot, plus Secure Boot |
| PIC interrupt controller (8259) | APIC / x2APIC |
| PIT timer | APIC timer / HPET / TSC |
| One CPU core | Multi-core (SMP) |
| VGA text mode (80×25) (since 1.2 a BIOS VBE framebuffer, VGA text the fallback) | UEFI GOP at native resolutions, run-time mode changes, then GPU acceleration |
| PS/2 keyboard | USB keyboards, mice and touchpads; Bluetooth |
| RAM below 4 GiB only | All RAM |
| No storage, no network | NVMe and SATA disks, Wi-Fi, Ethernet, Bluetooth |
| x86-64 only | ARM64 later, for the phone version |

These legacy pieces were chosen **deliberately, as the simplest starting point**: each is small, well documented and works in QEMU and VirtualBox without drivers for complex hardware, so the kernel's foundations could be built and tested one step at a time. They are temporary by design: each one must be replaced over time.

### 2. What makes Madire OS feel modern to its users (goals)

- A fast, polished graphical desktop, with touch and high-resolution screen support.
- App sandboxing and permissions (camera, microphone, location).
- Encryption by default (Madire Vault), Secure Boot, and automatic security updates.
- Power management for laptops (sleep, battery life).
- A Store with web apps, open-source apps and Madire's own apps from day one.

### 3. Open decision for the drivers phase

- Whether new drivers and components are written in **Rust** (for memory safety), alongside the existing C kernel. To be decided when the drivers phase is planned, not now.

## Applications and compatibility strategy (planned, not tied to milestones yet)

**Goal:** Madire OS runs most of the applications its users need: its own and native apps, plus four compatibility layers.

### 1. Compatibility layers

| Layer | How | Depends on |
|---|---|---|
| **Windows apps** | Wine (LGPL-2.1-or-later), with Proton-style improvements for games, running **on top of the Linux layer** to run Windows `.exe` and `.msi` programs. Users install Wine separately; it is never part of Madire's code (changed in 0.12 stage 5 from "port Wine") | Linux/POSIX compatibility (the next layer), graphics, audio |
| **Linux apps** | Run Linux programs through the Linux x86-64 system-call interface chosen in 0.10, extended over time | Processes and system calls (0.10), the filesystem, then more of the Linux interface |
| **Virtualisation** | Run a complete Windows or Linux guest inside Madire OS (with the user's own licence), for the apps nothing else can run | Hardware virtualisation support (Intel VT-x / AMD-V) |
| **Web apps** | The Madire Browser (Chromium-based) and installable web apps, such as Teams, Outlook, Gmail, Microsoft 365 online, WhatsApp and Zoom | Graphics, networking, the browser port (through the Linux layer) |

- **Known exception:** macOS-only apps can't be supported, because of Apple's licence terms and its private frameworks. Most macOS apps have Windows or web equivalents, which the other layers cover.
- **Design rule:** later milestones (processes, filesystem, graphics, audio, networking) must not make choices that block these layers. Any such conflict is raised before it is implemented.

### 2. Where applications come from, over time

| Stage | Sources |
|---|---|
| Early | Madire's own apps, open-source apps, web apps |
| Middle | The early sources, plus Linux apps and Windows apps through the compatibility layers |
| Mature | All of the above, plus commercial apps made for Madire OS |

### 3. Open-source policy

- Open source is the main early source of apps, for example Chromium, LibreOffice, VLC, Thunderbird, GIMP and development tools.
- Inside Madire OS itself, the code-origin rules of [AGENTS.md](../AGENTS.md) apply: Madire's own code is written from scratch, and only approved libraries with a permissive licence are included (in `third_party/`). Applications that users install are separate programs.
- Every project included needs a licence check and approval first. GPL source obligations and trademark rules (for example Firefox's) are respected.
- The browser and every other internet-facing app must receive regular security updates.
- Madire's identity lives in the system: the kernel, the desktop, the Madire Store, the security platform and the settings.

### 4. Licences for commercial software

- Users bring their own licences for commercial services (for example Microsoft 365) and for Windows in a virtual machine.
- Madire OS never redistributes a proprietary app without the vendor's agreement.

### 5. Madire OS's own licence (decided)

**Licence decided 12 Oct 2026: Apache 2.0 + trademark note, DCO** (see [LICENSE](../LICENSE)). The candidates were MIT, Apache-2.0, GPL-3.0 or a proprietary licence; it had to be decided before any outside code is included, because the choice decides which open-source code can be combined with the kernel and how.

### 6. Compatibility strategy (the order; added in 1.1 stage 9b)

Each step builds on the one before it:

1. **Native apps:** Madire's own programs on Madire's own interfaces (the shell commands as programs, then the desktop's apps).
2. **Linux apps:** first statically linked programs built with [musl](references.md#ref-musl), in the Linux-compatible foundation milestone (Planned milestones, item 10); then dynamically linked programs (a dynamic loader, shared libraries, files mapped into memory). Both need the standard Linux file layout, [filesystem.md](filesystem.md).
3. **Windows apps:** [Wine](references.md#ref-wine) running on the Linux layer. Wine is LGPL-2.1-or-later, which is not on the permitted licence list (AGENTS.md section 11): how Madire may offer it (installed separately by users, as section 1 says, or through the package catalog) **needs a rule decision by the owner** before that milestone.
4. **Games (long term):** GPU drivers, then Vulkan, then Proton (Wine with the improvements for games), on top of steps 2 and 3.

**The storage milestone's filesystem (v1.4; the direction set at 1.3's end): ext2 first, Madire's own disk filesystem later.** ext2 lets Linux's own tools (`e2fsck`, `debugfs`) check the disk images Madire writes in its tests, an independent check of the on-disk format. It is implemented from the specification only (the format's documentation), never from GPL code (AGENTS.md section 11). The references are listed in [references.md](references.md#ref-filesystems).
