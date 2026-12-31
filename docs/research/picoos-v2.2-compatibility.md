# PicoOS Pro v2.2: compatibility research for Madire OS

**Status:** research report only. Nothing from PicoOS is in Madire OS, and nothing is proposed for a stage yet. Every use this report suggests needs its own plan and the owner's approval (AGENTS.md sections 2 and 11).

**Studied:** https://github.com/ognjen-bogdanovic/PicoOS-Pro-v2.2, branch `main`, commit `1d5245a1d4dd7c1b2fb538fd1865777a8a6d16a9` (2026-12-27, "Add files via upload"), read on 2026-12-31. **Compared with:** Madire OS at v1.5 (released, `3bf495b`) and the 1.6 work on `wip/1.6`, against [roadmap.md](../roadmap.md), [architecture.md](../architecture.md), [PROGRESS.md](../PROGRESS.md) and [AGENTS.md](../../AGENTS.md).

## 1. Executive summary

- **No PicoOS code can be adapted into Madire OS.** AGENTS.md section 11 says Madire's own code is written from scratch, and reference projects are read for ideas only. Outside code enters only as an approved permissive library in `third_party/`. PicoOS is not a library, so class A ("suitable for adaptation") is empty by rule, whatever PicoOS's licence.
- **The architectures are incompatible at the base.** PicoOS is a 32-bit kernel with paging off, no user mode and one shared address space. Every program runs in ring 0: Store apps, the browser and its JavaScript engine, a Win32 loader, and an NVIDIA kernel driver host. Madire is a 64-bit higher-half kernel with ring-3 processes, SMEP, SMAP, NX and an address space per process. PicoOS code assumes "a pointer is a physical address" throughout (DMA rings, descriptors, framebuffers), which is false in Madire.
- **Licence:** PicoOS's own code is MIT (`LICENSE`). Under [references.md](../references.md) rule 1 that makes it READ FULLY: ideas only, nothing copied. Its bundled parts carry their own licences. `apps/doom/` and `apps/quake/` are GPL-2.0 (STUDY ONLY: they were not read). The Intel Wi-Fi firmware has a binary-only licence that Madire's rules do not cover. The Doom and Quake shareware data files keep id Software's own terms.
- **Security:** the reported HTTPS weakness is real, and worse than "no certificate authentication". PicoOS's TLS ignores the server's Certificate message and never checks the ServerKeyExchange signature, so anyone on the path can stand in for any site. Its random numbers come from the cycle counter. Beyond TLS:
  - the Store's downloadable drivers run in kernel mode, and at boot they are loaded again with no signature check;
  - any program can write any file, so any program can plant such a driver;
  - DNS IDs and TCP sequence numbers come from a linear congruential generator.
- **Classification:** UEFI boot, the browser and HTTPS, Wi-Fi, and the Doom/Quake ports are **D (unsuitable)**. Sound, USB, TCP/IP, Ethernet, the Store's design, the widgets and the small games are **C (reference only)**. Some bundled third-party libraries are **B**, as candidates taken from their own upstream projects and never from PicoOS's modified copies: the ed25519 code, QuickJS, stb_image, minimp4 and libxaac.
- **Recommendation:** study PicoOS only when the matching Madire milestone is planned, in the owner's order. The first such use is the widgets (v1.6c, refresh part 2), then UEFI boot ideas (v1.7), then networking (v1.9). Nothing changes the approved roadmap.

## 2. Scope, method and read rules

- **The read rule applied:** PicoOS's `LICENSE` is the MIT licence ("Copyright (c) 2026 the PicoOS authors"), with a note that `doom1.wad` is not covered. GitHub's licence field shows "Other" (`NOASSERTION`) only because of that note. Under [references.md](../references.md) rule 1 its own code is **READ FULLY: ideas, architecture and design only; nothing copied or closely reproduced**. Each bundled component was judged by its own licence file (section 3).
- **Not read** (STUDY ONLY, GPL-2.0): `apps/doom/src/`, `apps/doom/pico/`, `apps/quake/` and `apps/quake/pico/`. PicoOS's glue code for these ports is a derivative of GPL code, so it was treated as GPL too. Only their `LICENSE` files and PicoOS's `docs/DOOM.md` were read.
- **How it was read:**
  - The complete file list (1,452 files) was read through GitHub's API.
  - The licence files of every bundled component were read in full.
  - The files below were fetched into a scratch folder outside the repository (references.md rule 2) and read: their header comments, the functions named in this report, and the code around each cited line.
  - A full `git clone --depth 1` broke off on the slow link ("early EOF"), so files were fetched one by one.
  - **Not every line of every file was read.** `apps/browser.c` alone has 194,629 bytes. The findings below cite exact lines; anything not cited was not checked.
- **Provenance note:** the repository was created on 2026-12-26 and holds 27 commits, the latest named "Add files via upload". It has no development history. The README credits all code to "the PicoOS authors" and also says some parts follow other projects (OpenBSD's `if_iwx.c` for Wi-Fi). The README claims tests on real hardware, while its own `TEST-RESULTS.txt` begins "All tests in QEMU 8 (TCG) on Linux, not on physical hardware". So the hardware claims are unproven by PicoOS's own test record. Madire never copies PicoOS code in any case, so this affects only how far its designs can be trusted.

## 3. Licence compatibility assessment

Madire's rules: AGENTS.md section 11, items 2, 3 and 6. Only MIT, BSD, Apache-2.0, zlib, 0BSD and CC0-1.0 libraries, each with the owner's approval. Never GPL, LGPL or code with no licence. Assets: original, CC0, public domain, CC-BY or SIL OFL.

| Part of PicoOS | Licence (read from the file) | What Madire's rules allow |
|---|---|---|
| PicoOS's own code (kernel, `net/`, `drivers/`, `efi/`, `apps/` except below) | MIT (`LICENSE`) | READ FULLY, ideas only. Never copied (section 11, item 1) |
| Wi-Fi register layout and step order in `net/wifi_intel.c` | Follows OpenBSD `if_iwx.c`: ISC, plus Intel's dual BSD/GPL-2.0 notice for the iwlwifi parts it was based on (`NOTICE-wifi.txt`) | Ideas only. The upstream OpenBSD file is the better reference if Wi-Fi is ever planned (it is not in references.md yet) |
| `firmware/ax211.fw`, `firmware/ax211.pnv` | Intel's firmware licence (`firmware/LICENCE.iwlwifi_firmware`): binary redistribution without modification, no reverse engineering | **Not covered by section 11.** Shipping any firmware needs a new rule decision by the owner |
| `apps/doom/`, `apps/quake/` (doomgeneric and Quake ports) | GPL-2.0 (`LICENSE` files) | Never in Madire's code. doomgeneric is already listed as "a separate application only" in references.md |
| `doom1.wad`, `quake-pak0.pak` | id Software's shareware terms (the `LICENSE` note) | Not an allowed asset licence (item 6). Never shipped by Madire |
| `apps/quickjs/` (QuickJS, VERSION 2026-06-04) | MIT (Bellard, Gordon) | A possible library from upstream, with approval. Not on the roadmap |
| `apps/edge264/` (H.264 decoder) | BSD-3-Clause | A possible library from upstream; H.264 also needs patent licensing (roadmap item 12) |
| `apps/libxaac/` (AAC decoder, upstream ittiam-systems/libxaac `2fbadd57`) | Apache-2.0 | A possible library from upstream; AAC patents as above |
| `apps/minimp4/` (upstream lieff/minimp4 `2a3014a7`) | CC0-1.0 | A possible library from upstream, with approval |
| `apps/stb_image.h` | MIT or public domain (stb) | Already listed in references.md as the v1.6b Picture Viewer candidate. Take it from upstream `nothings/stb`, not from this copy |
| `apps/storecrypto/` (ed25519, Orson Peters) | zlib | A possible library from upstream (orlp/ed25519), with approval |
| `apps/qjslibc/math/` (from musl) | MIT (`MUSL-COPYRIGHT`) | musl is already Madire's C-library candidate, from its official git |
| `apps/qjslibc/runtime/libgcc-pico32.a` | A prebuilt GCC runtime binary (GPL-3.0 with the GCC Runtime Library Exception, `COPYRIGHT.GCC`) | Not usable; a 32-bit binary in any case |
| `store_apps/assets/` (DejaVu fonts) | Bitstream Vera licence | Not on the asset list (item 6); Madire ships Terminus and Inter |
| `tests/web/wikipedia-*.html`, `tests/media/player-response*.json` | Wikipedia text (CC BY-SA); YouTube's own responses (YouTube's terms) | Never copied into Madire's tests |

**Attribution:** if the owner approves one of the B libraries, the usual section 11 steps apply, taken from the upstream project: `third_party/<name>/` with its licence file, an entry in `THIRD_PARTY_NOTICES`, and "No third-party code added" replaced by the library's line in that stage's report. Nothing written by PicoOS's authors needs attribution in Madire, because none of it is used.

## 4. Component-by-component comparison

Each entry gives PicoOS's source files and functions, Madire's state, the 32-bit to 64-bit problems, and the class.

### 4.1 Sound and audio drivers: class C (reference only)

- **PicoOS:**
  - [kernel/hda.c](https://github.com/ognjen-bogdanovic/PicoOS-Pro-v2.2/blob/main/kernel/hda.c) (915 lines): "polled Intel High Definition Audio PCM output". It finds codec paths with CORB/RIRB verbs and streams 48 kHz 16-bit stereo through a 32-entry Buffer Descriptor List.
  - `kernel/audio.c` (385 lines): AC'97 output, polled; it reads CIV instead of taking an IRQ.
  - `drivers/audio_es1370.c` (163 lines): the ES1370 that QEMU emulates.
  - None of them takes an interrupt, and none has a mixer or capture.
- **Madire:** no sound code. The audio milestone comes after the browser path in the roadmap ("Music (the audio milestone: a sound driver, a mixer, decoders)"); the Sounds Settings page waits for it.
- **32 to 64-bit:**
  - `hda.c:749` and `hda.c:780` write the BDL address as `(u32)c->bdl` and set the upper half (`SD_BDPU`) to 0. That relies on virtual address = physical address below 4 GiB.
  - In Madire every DMA buffer needs a physical address from the page allocator, and an uncached mapping for the MMIO registers.
  - AC'97 descriptors hold 32-bit addresses (`ac97_bd_t`), so its buffers would also need to sit below 4 GiB in Madire.
- **Use:** the order of HDA bring-up (reset, CORB/RIRB, the widget walk from DAC to pin) is a reading guide for the audio milestone, next to the Intel HDA specification. Madire would need interrupts and a mixer, which PicoOS does not have.

### 4.2 USB controllers and storage: class C (reference only)

- **PicoOS:**
  - `kernel/xhci.c` (927 lines): "no interrupts: the event ring is polled"; "no hubs, no streams, no isochronous transfers".
  - `kernel/ehci.c` (549), `kernel/uhci.c` (367) and `kernel/ohci.c` (344).
  - `kernel/usb.c` (501): HID boot-protocol mouse and keyboard, turned into the PS/2 scancode stream.
  - `kernel/usbmsc.c` (205): Bulk-Only Transport and SCSI block I/O.
  - The xHCI header says: "Everything the controller reads (rings, contexts, buffers) is plain kernel memory: the kernel runs with paging off, so a pointer is already a physical address."
- **Madire:** no USB code. USB is on the modernisation track ("USB keyboards, mice and touchpads"), after UEFI. Madire's disk-writing code is bound by AGENTS.md section 6, "Virtual disks only" (the write guard of 1.4).
- **32 to 64-bit:**
  - Every ring and context pointer would need a physical-address translation.
  - `kernel/drv.c:129` moves a 64-bit memory BAR below 4 GiB ("out of reach without paging: move it"). Madire maps BARs through its page tables and must never move them.
  - PicoOS's EHCI hand-off and companion handling assume BIOS boot; on UEFI the handoff rules are the same, but the code paths differ.
- **Data safety:** PicoOS writes to real USB sticks (`usbmsc.c`, `kernel/pstore.c`, `kernel/dstore.c`). Any Madire mass-storage write path must go through the write guard, so PicoOS's design here is the opposite of Madire's rule.
- **Use:** the controller notes (EHCI with and without companion controllers, BIOS handoff) are a good reading guide when the USB milestone is planned. [TinyUSB](../references.md#ref-tinyusb) (MIT) stays the listed library candidate.

### 4.3 TCP/IP networking: class C (reference only)

- **PicoOS:** `net/net.c` (2,452 lines) covers Ethernet, ARP, IPv4, ICMP, UDP, DHCP, DNS, TCP and an HTTP client. It is polled through `net_pump()`. Its own limits: "no IP fragmentation"; "TCP is stop-and-wait on the way out". There is no IPv6 and no socket interface: programs call `tcp_open`, `tcp_write` and `tcp_read` (`net.c:1309`, `1344`, `1382`) through the ring-0 function table `picoapi_t`.
- **Madire:** no network code. v1.9 is networking with [lwIP](../references.md#ref-lwip) behind Madire's own Linux-compatible socket layer, only with the owner's approval of the library (roadmap, *After 1.5*).
- **32 to 64-bit:** `net_alloc` stores a pointer in a 32-bit slot (`((u32 *)a)[-1] = (u32)raw;`, `net.c:112`). The stack is otherwise ordinary C, but it uses interrupts-off and spin flags as its locking (`net.c:177`, `net.c:476`). Madire would need a lock design of its own.
- **Use:** the DHCP renew and rebind timers (`dhcp_lease_arm`, `net.c:488`) and the ARP probe with a cached entry (`net_arp_probe`, `net.c:238`) are useful ideas for v1.9 test cases. The stack itself is weaker than lwIP (section 5, findings S5 to S7).

### 4.4 Ethernet and Wi-Fi: Ethernet class C, Wi-Fi class D

- **PicoOS, Ethernet:**
  - `net/e1000.c` (191 lines; legacy descriptors, polled, 32 receive and 16 transmit buffers).
  - `net/rtl8139.c` (93) and `net/rtl8168.c` (316, "written from the datasheet and public register layout").
  - `drivers/net_virtio.c`, a downloadable driver.
- **PicoOS, Wi-Fi:**
  - `net/wifi_intel.c` (1,386 lines) drives one chip, the Intel AX211 (8086:54f0), with Intel's firmware blob.
  - `net/wpa.c` (102 lines) holds SHA-1, HMAC, PBKDF2 (`wpa_pmk`) and the 802.11 PRF (`wpa_prf`).
  - Its README's limits: WPA2-Personal CCMP only, legacy rates, no group key, no reconnect.
- **Madire:** no network driver. The roadmap names "a virtual network card driver" first (virtio-net or e1000 in QEMU and VirtualBox); Wi-Fi is on the modernisation track, much later.
- **32 to 64-bit:** the descriptor rings put `(u32)` virtual addresses in fields the hardware reads as 64-bit physical ones, with the upper half set to 0 (`e1000.c:72`, `161`, `162`, `168`). PicoOS's Wi-Fi code also builds firmware queues from virtual addresses (`wifi_intel.c:270` to `311`).
- **Why Wi-Fi is D:**
  - It needs Intel's firmware, whose licence is outside AGENTS.md section 11, so a rule decision by the owner comes first.
  - It is built on one chip only.
  - Its WPA2 code has weaknesses (section 5, S9).
  - Its upstream reference (OpenBSD `if_iwx.c`, ISC) is the better source of ideas if Wi-Fi is ever planned.
- **Use:** e1000 is the card QEMU emulates by default, so PicoOS's register order is a small reading guide for v1.9's first driver, next to Intel's published manual.

### 4.5 Application Store: class C (design reference), D for its code

- **PicoOS:**
  - `apps/store.c` (13,001 bytes) fetches a catalogue from Google Drive (`store.c:33`, `url()`). It checks the catalogue's ed25519 signature (`store.c:45`, `catalogue()`, with `store_public_key.h`) and each package's SHA-256 against the catalogue (`checkhash`, `download()`).
  - `kernel/pki.c` installs `.pki` packages with backups and an atomic commit.
  - `apps/store_drivers.inc` adds a "Drivers" page, whose `.pdrv` files run in kernel mode (`kernel/drv.c`).
- **Madire:** the Madire Store is a long-term item ("Linux apps through the same compatibility layer, to fill the Madire Store"). Store links are left out of Settings for now (roadmap, 2026-12-12).
- **Good ideas:**
  - a signed index with a hash per package, so packages can sit on any host;
  - refusing to install anything when the signature fails;
  - an install that keeps backups and commits atomically.
- **What Madire would do differently:**
  - Store apps would run as ring-3 programs, never in the kernel.
  - The index would carry a version and an expiry date (PicoOS's has neither: S3).
  - Drivers would never come from the Store without a separate design.
  - Downloads would use authenticated TLS (S1).
  - The index would not sit on a personal Google Drive link (`README-ENGLISH.txt`: "accessible to anyone with the link").

### 4.6 Games and game engines: class C (small games), D (Doom and Quake)

- **PicoOS:**
  - `apps/gl3d.c` (480 lines): an integer software 3D renderer (rotate, cull, flat light, project, z-buffer), split across cores with `cpu_parallel` (`picoapp.h:292`).
  - `apps/snake.c` (180), `apps/tetris.c` (392), `apps/pong.c` and the Store games in `store_apps/`.
  - Doom (doomgeneric) and Quake ports (GPL-2.0, not read).
- **Madire:** games come as separate programs once programs can open windows: v1.6's window interface for programs, then the compatibility layers. Long-term games go through GPU drivers, Vulkan and Proton.
- **32 to 64-bit:** the games use the ring-0 `picoapi_t` function table (`apps/picoapp.h`), not system calls, and avoid floating point because "the apps have no FPU state" (`apps/aurora.h`). A Madire game would be a ring-3 ELF program using system calls.
- **Use:** the shape of `gl3d.c`'s pipeline is a textbook design, documented the same way in many places. Doom and Quake can only ever run on Madire as separate GPL applications, as references.md already says for doomgeneric. Their shareware data is never shipped.

### 4.7 Web browser and HTTPS: class D (unsuitable)

- **PicoOS:**
  - `apps/browser.c` (194,629 bytes) with `browser_dom.c`, `browser_js.c` (QuickJS bindings), `browser_media.c`, `browser_sites.c` and `browser_youtube.h`.
  - HTTPS is `net/tls.c` (799 lines): TLS 1.2 only, cipher suites 0xC02F and 0xC02B (`tls.c:1-19`).
  - The browser shows an amber padlock: "encrypted, identity not verified" (`browser.c:15-16`).
  - The YouTube view reads YouTube's internal page data (`ytInitialData`, `browser_sites.c:3-7`) and plays the progressive MP4 streams through the bundled H.264 and AAC decoders.
- **Madire:** item 13 of the roadmap: Madire's own text-mode browser, then Ladybird, then a Chromium-based Madire Browser. TLS is [Mbed TLS](../references.md#ref-mbedtls) (Apache-2.0) in `third_party/` (item 11). "The browser and every other internet-facing app must receive regular security updates."
- **Why D:**
  - A JavaScript engine running downloaded pages in ring 0 (S4) is the opposite of Madire's isolation.
  - The TLS layer has no server authentication at all (S1) and weak randomness (S2).
  - The YouTube view depends on YouTube's undocumented responses and terms.
  - H.264 and AAC need patent licensing (roadmap item 12).
- **Use:** none for code. As a lesson for item 13, PicoOS shows how far a tiny engine can go, and why the roadmap's Ladybird and Chromium path, with a maintained TLS library, is the safer one.

### 4.8 Desktop widgets: class C (reference only)

- **PicoOS:** inside `apps/menu.c` (6,213 lines, the desktop shell, which also runs in ring 0):
  - five widgets: digital clock, analog clock, calendar, system monitor, network status (`menu.c:287-292`, `3687-3689`);
  - an "Edit desktop" window to add, remove and resize them;
  - a new widget takes the free spot nearest the top-right that covers neither a widget nor an icon (`menu.c:3737`);
  - a grown widget pushes its neighbours away (`menu.c:3766`);
  - the layout is saved to `widgets.cfg` and read back to check the write (`wid_save`, `menu.c:3780-3794`; `wid_load`, `3811-3829`).
- **Madire:** the widgets are part of the desktop refresh's part 2 in v1.6c ("R5-R9: ... the widgets; notifications and Quick settings"), under the Madire Design Guide.
- **32 to 64-bit:** none of note; this is plain drawing code against PicoOS's own back buffer. Its look (glass, gradients) belongs to PicoOS and would not be reproduced.
- **Use:** behaviour ideas for v1.6c's widget pre-code report:
  - placement that avoids icons;
  - neighbours pushed on resize;
  - edit mode only while the editor is open;
  - a saved layout that falls back to defaults when its file is damaged.

  Madire's 1.6a D1 stage (in progress) already uses the same read-back check for its icon-places file, with a stricter format (a version line, a damaged file refused whole).

### 4.9 UEFI boot support: class D for code, C for two ideas

- **PicoOS:**
  - `efi/loader.c` (852 lines) is its own UEFI application. It finds GOP, reads `\picoos\kernel.bin`, puts it at physical 0x10000, exits boot services and leaves long mode (`efi/trampoline.S`, `enter_kernel32`) to start the 32-bit kernel.
  - It keeps the firmware's mode or picks the monitor's native size from EDID, and passes the mode list to the kernel (`bootinfo_t`, `loader.c:20-40`).
  - There is no Secure Boot support.
- **Madire:** v1.7 is UEFI boot through **Limine's own protocol** (framebuffer through GOP, the memory map, later all cores and ACPI). Limine is already Madire's approved boot tool (BSD-2-Clause, AGENTS.md section 11, item 5). Secure Boot comes later.
- **Why D:** Madire does not write its own UEFI loader; Limine does that job. PicoOS's loader exists to step down from 64-bit to 32-bit, which Madire never does.
- **Use (C):** two ideas for v1.7's plan:
  - keep the firmware's mode unless a setting asks otherwise;
  - pass the list of GOP modes to the kernel for a later Display page.

  Limine's documentation is the reference for how each is done.

## 5. Security findings

Severity is for a user running PicoOS. "Madire" says what Madire's rules or plans already do.

| ID | Severity | Finding | Evidence | Madire |
|---|---|---|---|---|
| S1 | Critical | **No server authentication in TLS.** The Certificate message (type 11) is hashed but never kept or parsed. The ServerKeyExchange (type 12) is read for its X25519 key only; its signature is never checked. Anyone on the path can complete the handshake as any site and read or change the traffic, passwords included. This is worse than "no list of trusted authorities": even a pinned certificate could not help. | `tls.c:604` (`h->keep = h->type != 11 && ...`), `tls.c:585-588` (the key copied, the signature ignored), the header's own limits `tls.c:9-15`, README "HTTPS certificates are not verified yet" | Mbed TLS with certificate and hostname checks (roadmap item 11) |
| S2 | High | **Weak randomness for keys.** The client random, the X25519 private key and the Wi-Fi SNonce come from the cycle counter, the timer and packet timing, hashed. There is no RDRAND or RDSEED, and the pool can be nearly empty early after boot. | `tls.c:42-54`, `tls.c:182-200`, `tls.c:670-671`; `wifi_intel.c:679-682` | A later design item: an entropy source that includes RDRAND/RDSEED where present |
| S3 | High | **The Store's catalogue can be replayed.** It is signed (ed25519), but carries no version, date or expiry, so an attacker who controls the path (S1) can serve an older signed catalogue with older, vulnerable packages. | `store.c:45` (`catalogue()`: magic, signature, parse; nothing else checked) | Store design item (long term) |
| S4 | Critical | **Everything runs in ring 0.** There is no paging and no user mode: every task is kernel code in one address space. A bug in any app is a kernel compromise, including the browser's HTML, CSS and JavaScript handling, the media decoders and downloaded Store games. | `task.c:7-9` ("Every task is kernel code sharing one address space"), `mem.c:3-4` ("no paging"), `exec.c:1-17` (the "crash guard" is the only protection) | Ring-3 processes, SMEP/SMAP, NX, per-process address spaces (0.7-0.10) |
| S5 | High | **Downloaded kernel drivers, not re-checked at boot.** `drv_autoload` loads every `Drivers/*.pdrv` on the stick into the kernel, checking only a 6-byte magic. The signed hash is checked only when the Store downloads the file. Programs can write any file (`api_fs_write` passes the name straight to `fs_write`), so any program can plant a driver that runs in the kernel at the next boot. | `drv.c:223-271` (`drv_load`), `drv.c:233` (the magic check), `drv.c:274-287` (`drv_autoload`), `exec.c:383-386` | Madire loads no drivers from files; any future module loading would need a signature check at every load |
| S6 | Medium | **Predictable DNS and TCP numbers.** DHCP transaction IDs, DNS query IDs and source ports, and TCP initial sequence numbers come from a linear congruential generator seeded with the timer. TCP local ports are handed out in order. Off-path DNS spoofing and TCP injection are made easier. | `net.c:411-415` (`rnd()`), `net.c:1074-1075`, `net.c:1323-1324` | lwIP (v1.9) behind Madire's socket layer, with a proper random source |
| S7 | Medium | **TCP accepts any RST.** A reset that matches the four-tuple ends the connection whatever its sequence number (no in-window check as RFC 5961 recommends). | `net.c:1248` | As S6 |
| S8 | High | **Native Windows and NVIDIA code in ring 0.** WinLite (`apps/winlite/`) runs downloaded 32-bit Windows programs natively in the kernel. The download manager suggests PuTTY, 7-Zip and Notepad++ installers (`apps/dlmgr/dlmgr.c:771-774`). NVHost (`apps/nvhost/nh.h`) loads NVIDIA's proprietary `nvlddmkm.sys` into ring 0 ("a PicoOS Store app (ring 0, flat memory, no paging)"). Any of these programs has full control of the machine. NVIDIA's driver licence for such use was not checked. | `apps/winlite/wl.h:1-12`, `apps/nvhost/nh.h:1-17` | Windows programs only through Wine on the Linux layer, installed separately (roadmap, compatibility strategy); never in the kernel |
| S9 | Medium | **WPA2 gaps.** Message 3 of the 4-way handshake is checked only by its MIC. The replay counter is not compared, and the RSN element is not compared with the access point's beacon, so a downgrade would go unnoticed. The MIC is compared with `memcmp`, not in constant time. The group key is never installed. | `wifi_intel.c:697-712`, `wifi_intel.c:708`; `README-wifi.txt` | Wi-Fi is not planned yet |
| S10 | Low | **Store and web services on third-party hosts.** The catalogue and packages live on a personal Google Drive link. Translate sends text to an unofficial Google service and to MyMemory; Weather sends the city to Open-Meteo (`README-ENGLISH.txt`, "PRIVACY AND SECURITY"). | `store.c:33`, `README-ENGLISH.txt` | Madire's own rules keep Settings free of online services for now (roadmap, 2026-12-12) |

**Not verified:** whether PicoOS hides the Wi-Fi password while it is typed. AGENTS.md section 3 would require Madire's secret-input mode for any such prompt. The terminal command `wifi join <name>` asks for it, but `kernel/shell.c` was not read.

## 6. 32-bit to 64-bit problems (across all components)

1. **Pointers held in 32-bit fields.** Examples: `net.c:112`; `bootinfo_t`'s `fb_base`, `heap_base` and `rsdp` (`efi/loader.c:20-40`); `hda.c:749`. Every such field would be a truncation bug in a 64-bit kernel.
2. **Physical address = virtual address.** PicoOS runs with paging off, so DMA rings, descriptors and buffers are handed to hardware as plain pointers. Madire's kernel is in the higher half, so each would need a physical address from the page allocator and an uncached MMIO mapping.
3. **BARs moved below 4 GiB** (`drv.c:129`), where Madire would map them anywhere through its page tables.
4. **The i386 ABI:**
   - `stdcall` and an FS-segment thread block in WinLite (`wl.h`);
   - `setjmp32.S`;
   - a 32-bit `libgcc` binary;
   - TLS arithmetic limited to 32x32->64 multiplies (`tls.c:18-19`).

   None of these carries over to x86-64.
5. **No FPU state for programs** (`apps/aurora.h:10`: "No floating point (the apps have no FPU state)"). Madire's roadmap lists the missing FPU/SSE state as one of the blockers of v1.6's window interface for programs.
6. **A ring-0 function table instead of system calls** (`apps/picoapp.h`, `picoapi_t`). Madire's programs use the Linux x86-64 system calls of 0.10 and later.
7. **Interrupts off as the lock, and single global sessions** (`task.c:17-20`; TLS's one `cur` session, `tls.c:484`). Madire has the preemption-disable count and its own locks (the VFS ticket lock), and PicoOS's `smp.c` core start-up has no counterpart yet.
8. **The kernel at physical 0x10000** (`efi/loader.c`). Madire's kernel is a higher-half ELF loaded by Limine.

## 7. Classification summary

| Component | Class | Why, in one line |
|---|---|---|
| Sound and audio drivers | C | Polled output only, physical-address DMA; a reading guide for HDA bring-up |
| USB controllers and storage | C | Polled, no xHCI hubs, writes real sticks; controller notes are useful reading |
| TCP/IP networking | C | Small, polled, weak randomness; lwIP is the planned stack |
| Ethernet | C | e1000 notes help v1.9's first driver; Madire writes its own |
| Wi-Fi | D | One chip, a firmware licence outside Madire's rules, WPA2 gaps |
| Application Store | C (design), D (code) | Signed index and per-package hash are good ideas; ring-0 apps and drivers, no rollback protection |
| Games and game engines | C (small games), D (Doom, Quake) | Ideas only; the ports are GPL and the data is id Software's |
| Web browser and HTTPS | D | Ring-0 JavaScript, unauthenticated TLS, YouTube terms, codec patents |
| Desktop widgets | C | Behaviour ideas for v1.6c's widgets |
| UEFI boot support | D (code), C (two ideas) | Limine does UEFI for Madire; mode-choice ideas only |
| Bundled libraries (QuickJS, ed25519, stb_image, minimp4, libxaac, edge264) | B | Candidates only from their own upstream projects, each with the owner's approval and section 11's steps; codec patents for H.264 and AAC |

**Class A is empty:** AGENTS.md section 11 forbids adapting another project's code, whatever its licence.

## 8. Recommended order (within the approved roadmap)

The roadmap's order is unchanged: v1.6 (with 1.6b and 1.6c), v1.7 UEFI, v1.8 the installer, v1.9 networking, v2.0 users. PicoOS is only read when a milestone that touches the same area is planned. Each item needs that milestone's plan and the owner's approval.

1. **v1.6c, the widgets (refresh part 2, R8):** read section 4.8's behaviour ideas for the pre-code report. No code, no look reproduced.
2. **v1.7, UEFI boot:** two ideas for the plan: keep the firmware's mode, and pass the GOP mode list (section 4.9). Limine's documentation stays the reference.
3. **v1.9, networking:** use PicoOS's DHCP renew and rebind and ARP probe behaviour as extra test cases, and its e1000 notes as a reading guide next to Intel's manual. Add section 5's S6 and S7 to the plan as cases lwIP must pass. The stack stays lwIP behind Madire's socket layer.
4. **TLS (roadmap item 11):** take S1 and S2 as required tests, before the first HTTPS connection is allowed:
   - a wrong certificate, a wrong host name and a bad ServerKeyExchange signature are each refused;
   - keys use a strong random source.
5. **The Store (long term):** take section 4.5's ideas into its design: a signed index with versions and expiry, a hash per package, atomic installs, ring-3 apps only, and no Store drivers.
6. **Audio and USB (later milestones):** read sections 4.1 and 4.2 as reading guides when those milestones are planned.
7. **Never:** PicoOS's browser engine, its TLS, its Wi-Fi and firmware, its Doom and Quake ports and data, WinLite and NVHost.

## 9. Open items for the owner

These are only needed if one of the uses above is wanted:

1. **A references.md entry for PicoOS** (READ FULLY, MIT, with the GPL folders STUDY ONLY), as references.md rule 5 asks when a plan uses a project. This report does not add it.
2. **A rule decision on device firmware** (for example Intel's Wi-Fi firmware), since AGENTS.md section 11 does not cover binary firmware. Only needed if Wi-Fi is ever planned.
3. **Whether any B library is wanted.** None is needed by the approved roadmap today, except stb_image, already approved in principle for v1.6b.
