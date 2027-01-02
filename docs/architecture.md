# Madire OS Architecture

Status key: **[built]** exists in the current version, **[planned]** is designed but not written yet.

## Boot process [built]

```
VirtualBox power-on
  -> BIOS firmware        finds the ISO in the optical drive (El Torito boot)
  -> Limine 12.9.3        reads /boot/limine/limine.conf; the menu hidden
                          behind a key (2 s; since 1.1); for the default
                          entry (since 1.2) sets the video mode the kernel's
                          header asks for (1024x768x32), the Diagnostics
                          entries stay in text mode (GRUB 2 until 0.12)
  -> Multiboot load       Limine loads build/madire.kernel (a flat binary, through
                          the a.out kludge fields) at 1 MiB, in 32-bit protected mode
  -> boot/boot.asm        _start (32-bit stub, 0.7; runs at its load address):
                            zero .bss; serial marker "boot32: start"
                            CPUID present? long mode? PAE? — if not: message on
                              serial and screen, halt (no mode switch, no reset)
                            temporary tables, 2 MiB pages (0.8: three views):
                              0-4 GiB identity (page 0 included), the same
                              0-4 GiB in the physical view, and the kernel's
                              first 1 GiB in the higher half
                            CR4.PAE, EFER.LME, CR0.PG|WP → long mode; boot GDT;
                            far jump to 64-bit code; jump to the kernel's
                            higher-half address (0.8); "boot64" markers;
                            16 KiB kernel stack; call kernel_main(magic, info)
  -> kernel/kernel.c      kernel_main (64-bit, in the higher half):
       0. stack paint (0.8)        fill the unused kernel stack with 0xA5 (for
                                   the high-water mark); interrupts still off
       1. serial_init, vga_init    drivers ready; cursor off, blink off; VGA
                                   and boot data read through the physical view
       2. check Multiboot magic    and info pointer (wrong → crash screen)
       2a. display_probe (1.2)     the framebuffer fields of the Multiboot
                                   information (before memory_init: they
                                   reach byte 117) → the "Display:" line;
                                   the splash's boot options
       3. boot screen header       logo (custom palette), title, version
       4. gdt_init                 64-bit GDT: code 0x08, data 0x10, TSS 0x18
                                   (IST1 = double-fault stack, IST2 (0.10) =
                                   NMI and machine-check stack), 0x28 an
                                   all-zero placeholder, user data 0x30 and
                                   user code 0x38 (0.10); ltr; read back
       5. idt_init                 256-entry IDT (16-byte gates), vector 8 on
                                   IST1, vectors 2 and 18 on IST2 (0.10); read
                                   back; CPU mode logged (EFER, CR0, CR4, CS
                                   L-bit, TR, 64-bit arithmetic) and the user
                                   segments (0.10)
       6. pic_init                 PIC moved to vectors 32-47, all IRQs masked
       7. sti + int3 self-test     exception path works and returns
                                   (sti is safe: every IRQ is still masked)
       8. memory_init              validate memory map → reservations →
                                   kernel-in-RAM check → page allocator;
                                   then (1.2) display_plan_slot: a usable
                                   framebuffer checked against usable RAM
                                   and the free pages → slot 506 planned
       9. memtest_boot             allocate / write / read / free self-test
      10. status + memory panel    "Memory initialization: OK" only now
      10a. paging_init             NX detected and enabled (EFER.NXE); build
                                   the 4-level tables (still on the boot
                                   tables): kernel in the higher half,
                                   physical view, nothing in the lower half
                                   → walk-check them → load CR3
                                   (check fails → the boot tables stay, FAILED)
           paging_selftest         map/read back, TLB flush, window, no leak
                                   (fails once the tables are loaded → crash screen)
                                   (1.2: slot 506, the framebuffer and the
                                   back buffer, built here when planned)
      10b. kheap_init + selftest   first 64 KiB of the heap; mixed allocations,
                                   growth, no leak (fails → kmalloc returns NULL)
           fbcon_start (1.2)       on a framebuffer boot: the console on the
                                   framebuffer, held behind the splash, which
                                   draws its first frame (a cut from the
                                   black hand-off screen)
           status                  "Paging & kernel heap: OK" (one screen line,
                                   two serial lines)
      10b'. thread_init (0.9)      kernel_main becomes thread 0 ("kernel");
                                   other threads can be created from now on
                                   (their stacks need paging)
      10b''. user_mode_setup (0.10) SMEP and SMAP when the CPU has them,
                                   CR0.EM (no x87/MMX/SSE); SYSCALL (EFER.SCE,
                                   STAR, LSTAR, SFMASK, read back); then the
                                   kernel half of the PML4 is frozen (a
                                   failure is fatal; paging off → NOT
                                   APPLICABLE)
      10c. check_boot_modules      a test module must be intact (serial log;
                                   since 0.8 also the screen's message line)
      11. start_devices:
            timer_init             register IRQ0 handler → program PIT →
                                   unmask IRQ0 → verify mask
            timer_selftest         PIT counting? IRQ0 delivering ticks?
            keyboard_init          probe/configure i8042 → echo → register
                                   IRQ1 handler → clear pending → unmask IRQ1
            keyboard_selftest      echo reply through IRQ1, decoder, queue
            PIC mask check         must be exactly 0xFFFC (only IRQ0/IRQ1)
            mouse_init (1.2)       framebuffer boots and test=mouse only:
                                   the aux port (polled, IRQ1 masked) →
                                   IRQ12 handler → port 2 owned → IRQ12
                                   and the cascade IRQ2 unmasked (mask
                                   0xEFF8, verified); pointer_start
      12. console_selftest         pure console/shell code (not hardware)
      12a. schedtest_boot (0.9)    scheduler self-test, serial only: two threads
                                   ping-pong through yield, preemption of a
                                   thread that never yields, sleep(10),
                                   everything returned (fails → crash screen;
                                   paging off → NOT APPLICABLE)
      12a'. usertest_boot (0.10)   user-mode self-test, serial only: the
                                   programs hello, exitcode and nullptr run as
                                   processes 1-3; each result and the cleanup
                                   are checked (fails → crash screen)
      12a''. vfs_boot (1.0)        the live RAM filesystem (/, /home, /tmp)
                                   and its self-test: create, write, read
                                   back, rename, remove; nothing left
                                   (fails → crash screen; heap off → NOT
                                   AVAILABLE)
      12b. key logging (0.9.2)     "Key events: …" on serial: logged only with the
                                   boot option keylog or a keyboard diagnostic
      13. diagnostics if requested (test=… on the boot command line)
      14. "System ready. Press any key to open the console."; the stack's
          high-water mark so far goes to serial (0.8); just before it
          (1.2) the splash goes to its ready state
      15. idle loop                handle queued keys, uptime, counters;
                                   (1.3) at its first pass on the default path
                                   the desktop starts, unless the first queued
                                   key is Esc; once per pass the compositor
                                   draws the damaged rectangles;
                                   first key press → console (1.3: the Console
                                   window on the desktop); then keys → shell;
                                   then thread_idle (0.9): free exited
                                   detached threads, yield if another thread
                                   is ready, else hlt
  any CPU exception → isr.asm stub → interrupt_dispatch → panic → crash screen
            (0.10: one raised in ring 3 by a process → process_fault: only
            that process ends, the kernel continues)
  IRQ0/IRQ1 (and IRQ12, 1.2) → isr.asm stub → interrupt_dispatch → irq_dispatch → driver handler → EOI
            → (0.9) thread_tick (IRQ0 only) → thread_preempt_point (may switch threads)
            → (0.10) if it interrupted ring 3: process_return_to_user (a
              pending kill ends the process here)
  SYSCALL (0.10) → syscall_entry.asm → syscall_dispatch → IRETQ back to ring 3
```

**Why memory comes after the CPU set-up (steps 4–7):** if reading bootloader data hits a bad address, the IDT turns the fault into the crash screen rather than a silent reset. Nothing allocates memory before step 8, so the bootloader's structures can't be overwritten before they're reserved.

**Why paging comes here (step 10a):** after the IDT, so a mistake shows the crash screen instead of a reset; after the boot memory self-test, which reaches pages directly through the stub's temporary identity tables; and before any IRQ is unmasked, so no interrupt arrives while the address space is being switched. The heap comes right after, because it needs mappings.

**The temporary boot tables** map, with 2 MiB pages: 0–4 GiB identity (**including page 0**) in PML4[0]; the same 0–4 GiB in the physical view (PML4[256]); and the kernel's first 1 GiB at `0xFFFFFFFF80000000` (PML4[511]). They are only a bridge: long mode can't run with paging off, so the stub needs *some* tables before it can call C. The identity part lets the 32-bit stub keep running after paging is switched on, and lets memory set-up and the boot self-test use physical addresses directly. `paging_init` replaces them with the kernel's own 4-level tables, which map **nothing in the lower half** (0.8; page 0 was already unmapped since 0.6); the walk-check, the self-test and QEMU tests prove it.

**How the kernel gets to the higher half (0.8):** everything except `.boot` (the Multiboot header and the 32-bit stub) is linked at `0xFFFFFFFF80000000` + physical, but loaded at 1 MiB. The stub uses physical addresses (`symbol - 0xFFFFFFFF80000000`) for everything it touches outside `.boot`. After the far jump into 64-bit mode it is still running at its load address; it then jumps (through a 64-bit absolute address) to `long_entry` in `.text`, at its high address, which loads the data segments and the stack, logs `boot64: running at the higher half, RIP=0xffffffff80…`, and calls `kernel_main`. From the first C instruction on, the kernel runs high.

**Why the user-mode set-up comes here (step 10b'', 0.10):** after paging and `thread_init`, because the freeze needs the kernel half complete (the thread-stack area in slot 507 is made by `paging_init`, the heap's slot exists) and every process shares it from then on; before any device, self-test thread or process exists, so CR4 and the SYSCALL registers are set once, with nothing running that could notice the change. The user-mode self-test (step 12a') runs after the scheduler self-test, because each process is a thread.

**Why devices come after memory (step 11):** memory set-up and its self-test behave exactly as in 0.3 (IRQs masked). Each IRQ line is unmasked only once its handler is registered and its device configured. The timer comes first, so the keyboard self-test can use it for bounded waits.

| Stage | File | Responsibility |
|---|---|---|
| Bootloader config | `iso/boot/limine/limine.conf` (since 0.13; `grub.cfg` before) | Normal entry plus a Diagnostics directory (crash, page-fault, memory, timer, keyboard, since 0.9 thread tests, and since 0.10 the user-mode tests and the SMEP/SMAP crash tests: 27 entries) |
| Multiboot header | `boot/boot.asm` (`.multiboot`) | Magic `0x1BADB002`, flags (page-aligned modules, memory map, a.out kludge), checksum, then the physical load addresses: `load_addr = __kernel_phys_start`, `load_end_addr = __data_end_phys`, `bss_end_addr = __kernel_end_phys`, `entry_addr = _start`; must be within the first 8 KiB of the file |
| Entry point | `boot/boot.asm` (`_start`, `.boot32`) | 32-bit stub: CPU checks, temporary tables, switch to long mode, jump to the higher half; passes `eax` (magic) and `ebx` (info pointer) to C as the first two arguments |
| Memory layout | `linker/linker.ld` | 64-bit ELF, loaded at 1 MiB; since 0.8 linked and run at `0xFFFFFFFF80000000` + physical (`.boot` alone is linked at its load address); `.text`, `.rodata`, `.data`, `.bss` 4 KiB-aligned; `.bss` ends with the boot tables and the stacks; exports `__kernel_start/end` and per-section start/end symbols (virtual), plus the `*_phys` symbols the loader and the stub need |
| Start-up sequence | `kernel/kernel.c` | Calls each subsystem in order and reports each result on the boot screen |

**Why Multiboot and a separate boot loader:** a boot loader handles BIOS disk access, reading the ISO filesystem and switching the CPU into protected mode, so the project could start with kernel code instead of a hand-written boot sector. From 0.1 to 0.12 that loader was GRUB 2; **since 0.13 it is Limine** (BSD-2-Clause, a separate tool fetched at build time; AGENTS.md section 11, item 5), still with Multiboot 1 and the same kernel entry: only the version string of `madire.kernel` changed. A custom bootloader could replace it later without changing the kernel's entry contract. See [evaluations/limine.md](evaluations/limine.md).

**Why a 32-bit stub:** Multiboot (version 1) hands over in 32-bit protected mode, so the first instructions must be 32-bit. The stub does only what long mode needs: check the CPU, build temporary tables, switch. Everything else is 64-bit C. Up to 0.6 the whole kernel was 32-bit; 0.7 made it 64-bit and dropped the 32-bit build.

**Why Multiboot 1 and a flat binary:** most QEMU tests boot with `-kernel … -append … -initrd`, and QEMU's `-kernel` loader supports Multiboot 1 (not Multiboot 2) and refuses 64-bit ELF files. The a.out kludge fields give the physical load addresses and the end of `.bss`, so the boot loader (Limine since 0.13, GRUB before) and QEMU both load `objcopy`'s flat output directly, whatever the format. The ELF (`build/madire.elf`) is kept for symbols and debugging. The approach still works with the higher-half link (0.8): the kludge fields are physical addresses, and a stage-3 probe confirmed GRUB and QEMU `-kernel` both load the high-linked flat binary.

**CPUs that can't run it:** without CPUID, long mode or PAE, the stub prints `Madire OS needs a 64-bit (x86-64) CPU: … not supported. Halted.` on serial and in white on red on the screen's top row, and halts. No mode switch is attempted, so there is no triple fault.

## Source layout

```
boot/                 entry point: 32-bit stub, switch to long mode (assembly)
kernel/               architecture-independent kernel code
  arch/x86/           everything specific to the x86 CPU (incl. IRQ layer, CMOS,
                      restart (0.9.1))
  memory/             memory map, reservations, page allocator, paging,
                      kernel heap, self-tests and diagnostics
  input/              key-event queue
  timer.c             system tick, uptime, bounded waits
  devtest.c           timer / keyboard / IRQ diagnostics
  console/            console: text grid, line editor, screen + serial output,
                      command history (0.9.1), scrollback (0.9.2), program
                      output queue (0.11)
  shell/              command parser, shell commands, CPUID decoding
  proc/               kernel threads: scheduler core, thread layer, context
                      switch, preemption-disable count, self-test (0.9);
                      user processes: process table, ring-3 entry, system
                      calls, fault containment, user-mode tests (0.10);
                      the ELF checks, program modules and load plans (0.11);
                      descriptors, the VFS lock, the start-up block (1.0)
  fs/                 (1.0) paths, the VFS, the RAM filesystem, file pages,
                      the file and folder system calls, storage diagnostics;
                      (1.4) the mount table, ext2 (read core, write core,
                      the VFS adapter, the disk glue), the disk tests
  storage/            (1.4) the PCI scan, the AHCI driver, the block layer
                      and its save classes, MBR/GPT, the write guard
drivers/              hardware drivers
  vga/  serial/  pit/  keyboard/
user/                 (0.10) the user programs: crt0, system-call stubs, a
                      tiny library, prog/*.c (linked at fixed addresses;
                      built into the kernel as raw images, and since 0.11
                      also as ELF files for the ISO's program modules)
tests/                host unit tests, QEMU tests and their helpers (the
                      stall watch, 0.11); tests/user/ test-only programs
```

`kernel/memory/` doesn't depend on the display or the logo. The boot screen only displays the `struct memory_stats` that `kernel.c` hands it.

Code under `kernel/` (outside `arch/`) and `drivers/` doesn't use x86 instructions directly. Port I/O goes through `kernel/arch/x86/io.h`. That file is where a Hardware Abstraction Layer (HAL) boundary will go.

## CPU [built: 0.2, 64-bit since 0.7]

### Long mode (0.7)

The kernel runs in 64-bit long mode. At start-up it logs the proof to serial: EFER (LME and LMA set, NXE once paging is set up), CR0 (PE, PG, WP), CR4 (PAE), the code segment's descriptor (L = 1, D = 0), the task register (`0x18`) and a 64-bit multiply and divide on values above 2^32 (checked against known results; no `libgcc`). `cpu` shows `64-bit long mode` whenever EFER.LMA is set, and `version` says `64-bit x86-64`.

### GDT and TSS (`kernel/arch/x86/gdt.c`, `gdt_flush.asm`)

The GDT is the table of memory segments. The stub's temporary GDT is replaced at once.

| Selector | Segment | Notes |
|---|---|---|
| `0x00` | null | – |
| `0x08` | kernel code | 64-bit (L = 1), ring 0 |
| `0x10` | kernel data | ring 0, read/write |
| `0x18` | TSS (16-byte descriptor, entries 3 and 4) | RSP0 = the running thread's kernel stack top (0.10, set on every switch); IST1 = top of the double-fault stack; IST2 = top of the NMI / machine-check stack (0.10) |
| `0x28` | **all zero** (0.10) | a placeholder, never loaded: `SYSRET`'s selector arithmetic starts here (STAR[63:48]); a 32-bit `SYSRET` would load it, and Madire OS has no 32-bit user code. Loading it into a data segment register raises #GP(0x28), which the `gpf` diagnostic relies on |
| `0x30` | user data (0.10) | ring 3, read/write; used as `0x33` (RPL 3) |
| `0x38` | user code (0.10) | 64-bit (L = 1, D = 0), ring 3; used as `0x3B` (RPL 3) |

In long mode segmentation does no translation; protection comes from paging. `gdt_flush` loads the table, reloads the data segment registers and reloads `CS` with a far return; `ltr` loads the TSS. `gdt_init` then reads back `sgdt`, `CS`, `DS`, `SS` and `TR` to confirm the CPU is using the new values. The GDT has 8 entries (limit `0x3F`); `test=gpflimit` loads selector `0x40`, the first one past it, and gets #GP(0x40).

**The STAR MSR (0.10)** is `(0x28 | 3) << 48 | 0x08 << 32`: `SYSCALL` loads CS = `0x08` and SS = `0x10`; a 64-bit `SYSRET` would load CS = `0x28 + 16` = `0x3B` and SS = `0x28 + 8` = `0x33`, the same selectors `IRETQ` uses for user mode. Madire OS returns with `IRETQ` only (see *User processes*), but the layout keeps `SYSRET` possible. The decoding is pure and unit-tested (`gdt_desc.h`, `test_gdt010`); the boot log reads the descriptors back and the QEMU tests check their bits, and that entry 5 (`0x28`) is zero.

### IDT and interrupts (`idt.c`, `isr.asm`, `interrupts.c`)

- **IDT:** 256 16-byte gates. Vectors 0–31 (CPU exceptions) and 32–47 (hardware IRQs) point at stubs; 48–255 are marked not-present, and reaching one raises a #GP, which is reported. **Vector 8 (double fault) runs on IST1**, its own stack, so it works even when the kernel stack is unusable. **Since 0.10, vectors 2 (NMI) and 18 (machine check) run on IST2**, a second stack: they can arrive at any instruction, including the first instructions of the `SYSCALL` entry, where RSP is still the program's. Every gate is DPL 0, so `int n` from ring 3 raises #GP (the gate number in the error code); `SYSCALL` is the only way in from a program.
- **Entry from ring 3 (0.10):** the CPU switches to the TSS's RSP0, the running thread's own kernel stack top. With SMAP on, `isr_common` executes `clac` first, so an AC flag a program set never lifts SMAP inside the kernel (without SMAP, `clac` would be #UD and is skipped); `test=clac` checks both cases.
- **Entry path:** each stub pushes a dummy error code where the CPU doesn't push one, then its vector number, then jumps to `isr_common`. `isr_common` saves the 15 general registers, aligns RSP to 16 bytes and calls `interrupt_dispatch(struct interrupt_frame *)`. On return it restores everything and executes `iretq`. The CPU always saves SS:RSP in long mode, so the frame holds the interrupted stack pointer.
- **Policy:**
  - Breakpoint (`int3`) is counted and execution resumes. The boot self-test relies on this.
  - Any other exception (vectors 0–31) is fatal and goes to the crash screen. This behaviour is unchanged since 0.2, with one exception since 0.10: an exception raised by a process's code in ring 3 ends only that process (see *Fault containment*). NMI, double fault and machine check stay fatal wherever they come from.
  - Vectors 32–47 (hardware IRQs) go to `irq_dispatch` (below). Since 0.9, after `irq_dispatch` returns (the EOI is already sent), IRQ0 charges the tick to the scheduler, and every IRQ ends at the preemption point, which may switch to another thread (see *Kernel threads and scheduler*). Exceptions never switch threads.
- All gates are interrupt gates, so interrupts are disabled while a handler runs.

### Interrupt controller (`pic.c`)

The two 8259 PICs are moved from vectors 8–15 (which collide with CPU exceptions, e.g. 8 = Double Fault) to 32–47. Every IRQ is then masked, and `pic_init` confirms both masks read back as `0xFF`. Since 0.4:

- `pic_is_spurious` and `pic_send_eoi` are separate calls, so the dispatcher can check for a spurious IRQ *before* the handler runs and send the EOI *after* it.
- `pic_unmask`, `pic_mask` and `pic_get_mask` control individual lines.
- Spurious IRQs 7 and 15 are detected through the in-service register. They get no EOI, except that a spurious IRQ 15 still gets the master's cascade EOI.

### IRQ layer (`irq.c`) [built: 0.4]

- **Registration:** `irq_register(irq, handler)` allows one handler per line. It's static and never removed. It refuses lines ≥ 16, a null handler, or a line that already has one.
- **Enabling:** `irq_enable_line(irq)` refuses a line with no handler, unmasks it, and checks the mask actually changed. So a line can never be unmasked before its handler is ready.
- **Dispatch:** `irq_dispatch(irq)` is the only EOI point:
  1. spurious? count it and return, with no EOI;
  2. count the IRQ;
  3. call the handler, or count the IRQ as *unexpected* if there is none;
  4. send exactly one EOI.
- **Counters:** per line, spurious, unexpected (plus the line of the last unexpected one). Normal context reads and reports them; interrupt context never logs.
- **Critical sections:** `irq_save`/`irq_restore` save EFLAGS and disable interrupts, then re-enable them only if they were enabled before.
- **Masking:** only IRQ0 and IRQ1 are unmasked. Start-up panics if the final mask isn't exactly the expected value (`0xFFFC` when both devices work).

**Rules for interrupt handlers:**

- **Allowed:** reading the device, updating counters and state, pushing to a queue.
- **Never:** writing to VGA or serial, allocating memory, waiting, looping without a bound, running diagnostics, or panicking over a device problem.

### Crash screen (`kernel/panic.c`)

- `panic_exception(frame)` shows the vector, name, mnemonic, error code, `RIP/CS/RFLAGS`, `RAX`–`R15` (three per line), the interrupted `RSP`, segment registers, `CR0/CR2/CR3`, `CR4` and `EFER`, white on red.
- For a page fault (exception 14) it adds the decoded error code after it, on up to three lines (0.6; split in 0.7 so no line reaches the 80th column):

  ```
   Page fault: protection violation, read, kernel mode
   Details: instruction fetch (NX violation)
   Address: 0x000000000015b000
  ```

  `Details:` appears only when the reserved-bit or instruction-fetch bits are set. Error-code bits: 0 not present / protection violation, 1 read / write, 2 kernel / user mode, 3 reserved bit set, 4 instruction fetch; a protection violation on an instruction fetch is an **NX violation**. The address is CR2. Every page fault in the kernel is fatal: nothing is loaded on demand.
- **The `Cause:` line (0.10).** The error code alone can't name SMEP or SMAP: a kernel instruction fetch from a user page under SMEP reads exactly like an NX violation (present + fetch, `0x11`), and a kernel read of a user page under SMAP like any protection violation. `pf_smx_str()` (`pagefault.h`, pure, `test_pfcause010`) recognises them: a **kernel-mode protection violation at a lower-half address** (the kernel's own tables map nothing there, so a present lower-half page is a process's user page) is SMEP for a fetch when CR4.SMEP is set, and SMAP for a read or write when CR4.SMAP is set and RFLAGS.AC was clear. The crash screen then adds a line, and the fetch is no longer called an NX violation:

  ```
   Page fault: protection violation, read, kernel mode
   Details: instruction fetch
   Cause: SMEP violation (the kernel executed a user page)
   Address: 0x0000000000400000
  ```

  (or `Cause: SMAP violation (the kernel read a user page, AC=0)` / `… wrote …`). Every other page fault is decoded exactly as before, so `pfnx` (a kernel-half page) still says `(NX violation)`.
- For a double fault (exception 8) it says why, when it can tell: `Double fault: kernel stack overflow (RSP is in the stack guard page)` with the RSP and the guard page's range; or that the stack reached its guard page (CR2 in the guard); since 0.9, that a kernel thread's stack overflowed, naming the thread (`Double fault: kernel thread stack overflow (thread 1 'overflow')`, then the RSP or CR2 and that thread's guard range); or that the IST1 stack overflowed; otherwise that it was handled on its own stack and RSP is not in the guard page.
- `panic(message)` and `panicf(format, ...)` show a text message instead, for fatal start-up errors and memory misuse (e.g. `Double free of physical page 0x0014c000`).
- Both copy everything to serial, then halt with `cli; hlt`. Since 0.9 the crash screen first sets `panic_active`, which exempts it from the rule that only thread 0 writes to the screen: whichever thread crashed, the screen shows it.
- **Line width:** every crash-screen line is at most 79 characters. The VGA driver moves to the next row after column 79, so an 80-character line would leave a blank line. A QEMU test checks every crash screen.

**Stack overflow (0.7):** the kernel stack (16 KiB) and the IST1 stack (8 KiB) each have an unmapped guard page directly below them. When the kernel stack runs into its guard page, the CPU can't push the page-fault frame there and raises a double fault instead, which runs on IST1 and reaches the crash screen. Before 0.7 this reset the machine.

**Stack high-water mark (0.8, `kernel/stackpeak.c`):** the guard page catches an overflow, but not how close the stack comes to one. So the very first thing `kernel_main` does is paint the unused part of the kernel stack with `0xA5`: from the stack's bottom up to 256 bytes below the current RSP. Interrupts are still off at that point (the stub cleared RFLAGS), so no interrupt frame can land in the painted area, and the 256-byte margin keeps the paint clear of the live frames (`stack_paint` is a leaf call that touches only its return address). Later, `stack_peak` finds the lowest byte that no longer holds the pattern; everything above it counts as used.

- The result goes to serial at "System ready." (`Kernel stack: 1496 bytes at peak, of 16384` in 0.9) and is the last row of `mem`. The paint itself is logged too (`painted 0x…-0x…, 256 bytes below RSP 0x…`).
- The 0.8 baseline is **1480 of 16384 bytes** after booting, after the keyboard flood and after the console session, in QEMU and VirtualBox alike; in 0.9 it is **1496**, in 0.10 **1512** (the boot stack; each process's thread has its own stack, with a peak of 2376 bytes for the boot self-test's programs).
- Since 0.9 every kernel thread's stack is painted the same way when the thread is created, and the thread's final peak is logged when it exits (see *Kernel threads and scheduler*).
- It can read a few bytes too low (if the deepest byte ever written happened to equal `0xA5`), never too high. The top 736 bytes (the stub's frames plus the margin) are never painted and always count as used, so 736 is the smallest value it can report.
- It covers the kernel stack only; the IST1 stack isn't painted.
- `stackpeak.c` is pure and unit-tested (`test_stackpeak`).

## Memory [built: 0.3]

Physical memory management. It runs before the kernel's own page tables are loaded, on the boot stub's identity tables (since 0.7; with paging off up to 0.6), when a physical address is also a pointer. Every figure is calculated at runtime from the bootloader's memory map; nothing about the machine is hard-coded. Virtual memory is described in *Virtual memory and kernel heap* below.

| Module | Pure? | Responsibility |
|---|---|---|
| `kernel/multiboot.h` | – | Multiboot 1 structures, with field offsets checked at compile time |
| `kernel/memory/mmap.c` | yes | Validate the Multiboot memory map, then iterate over it in place |
| `kernel/memory/reserve.c` | yes | Build the list of memory that must never be allocated |
| `kernel/memory/pmm.c` | yes | Bitmap page allocator |
| `kernel/memory/memory.c` | no | Put the pieces together, compute statistics, write the serial log, panic on fatal errors; `memory_alloc_page` / `memory_free_page` |
| `kernel/memory/memtest.c` | no | Boot self-test and the Diagnostics memory tests |

A **pure** module doesn't access hardware, print or panic. That lets the host compile it and unit-test it with synthetic memory maps (`tests/unit/`).

### Assumptions

- **Multiboot 1** (spec 0.6.96): magic `0x2BADB002`, memory map present when info flag bit 6 is set. `boot.asm` asks for it with header flag `MEMINFO`. Multiboot 2 isn't supported.
- **Below 4 GiB only:** only physical addresses below 4 GiB are managed (the allocator's bitmaps cover the 32-bit space). RAM above 4 GiB is counted and shown, but not used yet.
- **Before the kernel's tables:** memory set-up and the boot self-test run on the stub's temporary tables, which identity-map 0–4 GiB, so a physical address below 4 GiB is also a pointer. Once the kernel's tables are loaded (0.6; 4-level since 0.7), nothing below 4 GiB is mapped any more (0.8). The Multiboot data stay reachable through the physical view (`phys_view()`), which maps every boot-data reservation; free pages are not mapped, so `memtest_exhaust` reaches them through the physical-access window.
- **Physical addresses of the kernel (0.8):** the linker symbols are high virtual addresses. `memory.c` and `memtest.c` convert them with `kernel_phys()` before using them as physical addresses (so the pure `reserve.c` still receives physical ranges and is unchanged), and `memory.c` reads the memory map through the physical view. `mmap_validate()` keeps validating the map's **physical** address (null, wrap past 4 GiB) but reads the bytes through a separate `view` pointer, and `mmap_iter_init()` iterates through that view; the checks are unchanged and the unit tests cover the two addresses separately.

### Memory map handling (`mmap.c`)

Entries are `{u32 size; u64 base; u64 length; u32 type}`. The next entry starts at `entry + size + 4`, and a `size` larger than 20 is allowed (the extra bytes are skipped). The whole buffer is validated **before any entry is used**:

| Problem | Result |
|---|---|
| Flag bit 6 missing | crash screen: "no memory map" |
| Length 0, or no non-empty entry | `memory map is empty` |
| Null address, or buffer wraps past 4 GiB | `buffer address is invalid` |
| Entry `size < 20` | `entry size is too small` |
| Entry extends past the buffer | `entry is truncated` |
| `base + length` overflows 64 bits | `entry overflows 64 bits` |

Zero-length entries are skipped. The map is never copied, so there's no entry limit that could silently drop a reserved region.

| Type | Meaning | 0.3 treatment |
|---|---|---|
| 1 | available | **usable** |
| 3 | ACPI reclaimable | RAM, but **not used**. It can be reclaimed once ACPI tables are parsed, in a later milestone. |
| 4 | ACPI NVS | RAM, never used |
| 5 | bad RAM | RAM, never used |
| 2 or unknown | reserved | not RAM, never used |

### Reserved memory (`reserve.c`)

| Range | Source of the addresses |
|---|---|
| `0x00000000–0x00100000` (low 1 MiB) | **Deliberate 0.3 safety decision.** This area holds the real-mode interrupt table and BIOS data, page 0, the EBDA (extended BIOS data area), **VGA memory `0xA0000–0xBFFFF`** (including the text buffer at `0xB8000`) and the BIOS ROM. It costs 159 usable pages (636 KiB). |
| Kernel image: `.text` (including the Multiboot header), `.rodata`, `.data`, `.bss` | linker symbols `__kernel_start` / `__kernel_end` (page-aligned) |
| Boot stack | inside `.bss`. `stack_bottom` and `stack_top` are exported from `boot.asm`, and start-up checks that they lie inside `__bss_start–__bss_end`. Since 0.7 `.bss` also holds the stub's boot page tables, the guard pages and the IST1 stack. |
| Allocator bitmaps (256 KiB) | static arrays in `.bss`, so covered by the kernel range |
| Multiboot info block | the `ebx` pointer; length is the size of the full Multiboot 1 structure (116 bytes) |
| Memory map buffer | `mmap_addr`, `mmap_length` |
| Command line | `cmdline` address, string length + 1 (must be terminated within 4 KiB) |
| Boot modules | module table (16 bytes × count), each `[mod_start, mod_end)`, each module name |

Anything that isn't type 1 (firmware, ACPI, the interrupt controllers at `0xFEC00000` and `0xFEE00000`, ROM) is never usable, and neither is anything missing from the map entirely. Start-up also checks that the kernel lies inside a single type-1 region.

**Why the explicit Multiboot reservations matter:** QEMU's loader puts the command line and modules immediately after the kernel (at `0x14A000`), and GRUB under VirtualBox also used the two pages after the kernel (since 0.13 Limine puts its information block at `0x10000` and the modules right after the kernel). Both are ordinary usable RAM above 1 MiB, so reserving only the low 1 MiB and the kernel would not be enough.

### Page allocator (`pmm.c`)

A **bitmap** allocator with two 128 KiB bitmaps covering all 1,048,576 pages of the 32-bit space:

| Bitmap | 1 means |
|---|---|
| `allocatable` | the page may ever be handed out (usable and not reserved) |
| `used` | the page is allocated, or not allocatable |

A page is free when `allocatable = 1` and `used = 0`. The two maps let `free` tell a reserved page apart from a double free.

**Phased set-up. Reserved memory always wins, whatever order regions are discovered in:**

1. `pmm_begin()`: everything unavailable.
2. `pmm_add_usable()`: type-1 regions, rounded **inward** to whole pages and clipped at 4 GiB.
3. `pmm_reserve()`: every non-type-1 map region, then every reservation, rounded **outward**. After the first reservation, `pmm_add_usable()` is refused (`PMM_ERR_PHASE`).
4. `pmm_finish()`: page 0 removed, counts fixed, allocation enabled.

**Allocation and freeing:**

- **Allocate:** `pmm_alloc_page()` returns the **lowest** free page, so results are deterministic and easy to debug. Page 0 is never allocatable, so **0 means "out of memory"**. Exhaustion isn't an error: the caller decides what to do.
- **Free:** `pmm_free_page()` returns `PMM_ERR_UNALIGNED`, `PMM_ERR_RESERVED` or `PMM_ERR_DOUBLE_FREE` on misuse. The kernel wrapper `memory_free_page()` turns each of these into a crash screen that shows the address.
- **Speed:** a hint (the first bitmap word that might have a free page) makes allocation effectively constant-time.
- **No `libgcc`:** 64-bit values only use shifts, additions and comparisons, and bits are counted without `__builtin_popcount`.

**Why a bitmap rather than a free list:**

- Double frees are detected exactly.
- Nothing is written into free pages.
- The results are deterministic.
- The state is a plain array that's easy to dump.

A free list's only advantage is speed, which doesn't matter yet.

### Statistics (the boot screen's right column)

| Figure | Definition |
|---|---|
| Physical RAM detected | all RAM-type regions (types 1, 3, 4, 5), **including RAM above 4 GiB** |
| Usable RAM (<4 GiB) | usable pages × 4096 |
| RAM above 4 GiB | RAM the memory manager doesn't use yet (it manages the 32-bit physical space only). It's reported separately and never counted as usable. |
| Usable pages | whole type-1 pages below 4 GiB, minus pages touched by other map entries |
| Free pages | usable pages minus the reservations, counted from the bitmap after set-up |

MB values mean MiB (1,048,576 bytes), rounded to the nearest whole number. The serial log has the exact byte counts.

### Self-tests (`memtest.c`)

**Every boot**, before `Memory initialization: OK` is shown:

- allocate 3 pages, and check each is aligned, safe, marked used and in increasing order;
- write every word of the 3 pages and read them back;
- free the middle page, and check that reallocating returns the same page;
- free everything, and check the free count is restored;
- check that page 0, VGA, the first and last kernel pages, and the first and last page of every reservation are not allocatable.

"Safe" is decided by `memory_page_is_safe()`, which re-reads the map and the reservation list rather than trusting the allocator's own bitmaps. Any failure goes to the crash screen, so **`OK` means verified**.

**Diagnostics** (from the boot menu, or QEMU `-append`):

- `test=memexhaust`: allocate every free page, then check each is safe, strictly increasing and tagged. After that, allocation must keep returning 0. Each page's tag is verified, every page is freed, and the free count must be restored. Since 0.6 each page is reached through the physical-access window (mapped, used, unmapped). Pages already in use before the test (page tables, the top-level table (the page directory up to 0.6, the PML4 since 0.7), heap pages; at most 256) are recorded first and left alone; the kernel logs how many it expects, and the QEMU test requires the two counts to match exactly.
- `test=doublefree`: must end on the crash screen with `Double free of physical page 0x…`.
- `test=freereserved`: must end on the crash screen with `Attempt to free reserved page 0x00100000`.

### Fatal conditions

The following end on the crash screen with a specific message:

- no Multiboot info;
- no memory map, or a malformed one;
- a reservation that's invalid, or that overflows the reservation table (32 entries);
- a kernel outside usable RAM, or a boot stack outside `.bss`;
- no free pages;
- any self-test failure;
- any misuse of `memory_free_page`.

The memory subsystem is unchanged in 0.4. Its tests now also run with IRQ0 and IRQ1 live. In 0.6 only `memtest.c` changed (the window, and leaving pre-existing pages alone); `mmap.c`, `reserve.c`, `pmm.c` and `memory.c` are unchanged. In 0.7 none of these files changed; they are built as 64-bit code, and their unit tests run as 64-bit programs. In 0.8, `mmap.c`/`mmap.h` (the separate read view), `memory.c` (its call sites and the stale "(32-bit, no PAE)" serial text) and `memtest.c` (kernel symbols converted to physical) changed, each approved in the 0.8 plan; `reserve.c` and `pmm.c` are unchanged. In 0.9 only `memory.c` changed: `memory_alloc_page` and `memory_free_page` run with preemption off (a mechanical guard, approved in the 0.9 plan), so threads can allocate frames safely.

## Virtual memory and kernel heap [built: 0.6, 4-level since 0.7, higher half since 0.8]

| Module | Pure? | Responsibility |
|---|---|---|
| `kernel/memory/vm_layout.h` | – | Every virtual-layout constant; `phys_view(phys)` (address in the physical view) and `kernel_phys(virt)` (physical address of a kernel-image address) |
| `kernel/memory/pte.h` | yes | 4-level entry bits (present, write, user, NX), index splitting per level, canonical-address checks, alignment helpers, recursive-table addresses |
| `kernel/memory/vmm_core.c` | yes | Map / unmap / translate 4 KiB pages; creates PDPT, PD and PT on demand, all-or-nothing; refuses non-canonical addresses, page 0 and the recursive slot; accepts only the write and NX flags (never user pages); never replaces a mapping; flushes on unmap. Reaches the tables only through callbacks, so it is unit-tested on fake frames. |
| `kernel/memory/paging.c` | no | NX set-up, builds the tables (kernel image, physical view, nothing in the lower half), walk-checks them, loads CR3, self-test; `paging_map/unmap/translate`; the physical-access window |
| `kernel/memory/heap.c` | yes | First-fit allocator with boundary tags over one growable arena |
| `kernel/memory/kmalloc.c` | no | The kernel heap: `kmalloc`, `kcalloc`, `kfree`; grows by mapping new frames; self-test |
| `kernel/memory/vmtest.c` | no | Page-fault (including `pflow`), NX, stack-overflow and heap diagnostics |

**Layout (0.8: 4-level paging, higher-half kernel, empty lower half, 4 KiB pages only):**

| Virtual range | PML4 slot | Maps to | Access |
|---|---|---|---|
| `0x0000000000000000–0x00007FFFFFFFFFFF` (the whole lower half) | 0–255 | – | **unmapped in the kernel's tables** (0.8): PML4[0] is not present, so every address in 0–4 GiB faults: page 0 (NULL), the kernel's old address `0x100000`, VGA's physical address, free RAM. Since 0.10 each process has its own lower half (user pages only; see *User processes*) |
| `0xFFFF800000001000–0xFFFF8000000FFFFF` | 256 | physical `0x1000–0xFFFFF` (pages 1–255) | physical view: read/write, no-execute (VGA text buffer at `0xFFFF8000000B8000`, EBDA, ROM, the boot loader's data) |
| `0xFFFF800000000000` + each boot-data reservation | 256 | that reservation | physical view: read/write, no-execute (Multiboot info, memory map, command line, module table, modules, module names) |
| rest of slot 256 | 256 | – | unmapped: page 0 (`0xFFFF800000000000`), **free RAM** and the **kernel image** are deliberately not in the view |
| `0xFFFFFD0000000000` (+ the framebuffer's offset in its first page) (1.2) | 506 | the framebuffer | **only on boots with a usable framebuffer**: read/write, no-execute, mapped write-back (no PAT write-combining yet); up to 1 GiB, its own page directory. See *Display* |
| `0xFFFFFD0040000000` (1.2) | 506 | back-buffer frames (free RAM) | the back buffer, the framebuffer's size and format (3 MiB at 1024×768×32); read/write, no-execute; up to 1 GiB, its own page directory. Absent on every other boot (no PML4[506] entry); frozen with the kernel half when present |
| `0xFFFFFD0080000000` (1.3, `VM_DESKTOP_BASE`) | 506 | desktop frames (free RAM) | **only on desktop boots:** the background cache, then the Console window's surface, then the About window's, each in the framebuffer's format, planned once when the desktop starts under the quarter share (`FBPLAN_SHARE`); read/write, no-execute; up to 1 GiB; nothing freed while the desktop runs. See *Desktop* |
| `0xFFFFFD8000000000–0xFFFFFD80001FFFFF` (0.9) | 507 | thread stack frames | kernel thread stacks: 64 slots of 32 KiB; in each, a 16 KiB **unmapped guard**, then a 16 KiB stack (read/write, no-execute) mapped while its thread exists. Empty at boot; its page table is made at boot |
| `0xFFFFFE0000000000` | 508 | – | page used by the paging self-test |
| `0xFFFFFE0000001000` | 508 | any frame | physical-access window (one page) |
| `0xFFFFFE8000000000` → heap end | 509 | heap frames | read/write, no-execute; 64 KiB at start, at most 16 MiB; unmapped above the end |
| `0xFFFFFF0000000000–0xFFFFFF7FFFFFFFFF` | 510 | page tables | recursive mapping; `0xFFFFFF7FBFDFE000` is the PML4 |
| `0xFFFFFFFF80100000` = `__text_start` → `__rodata_start` | 511 | kernel code (physical `0x100000`…) | **read-only, executable**: kernel code, including the boot stub's page (CR0.WP makes read-only apply to the kernel too) |
| `__rodata_start–__data_start` | 511 | kernel rodata | read-only, no-execute |
| `__data_start–__kernel_end` | 511 | kernel data | read/write, no-execute: `.data`, `.bss`, allocator bitmaps, GDT, IDT, TSS, the kernel and IST1 stacks, **except the two guard pages, which are unmapped** |

Every kernel-image address is `0xFFFFFFFF80000000` + its physical address, and every physical-view address is `0xFFFF800000000000` + its physical address, so both translations are a single addition (`kernel_phys()`, `phys_view()`).

**The physical view (0.8)** exists because the kernel still has to read things the bootloader and the hardware put at fixed physical addresses (VGA, the Multiboot info, the memory map, the command line, modules), and the lower half is gone. It maps only those: the low 1 MiB without page 0, and every boot-data reservation. It deliberately leaves out:

- **page 0**, so `phys_view(0)` still faults like NULL;
- **free RAM**, so a stray pointer into the view can't silently corrupt memory the allocator hands out (free frames are reached one page at a time through the window, as since 0.6);
- **the kernel image**, so there is no second, writable alias of kernel code or read-only data. The walk-check and the self-test prove it (`kernel image not in the physical view … expected unmapped`), and a QEMU check requires both lines.

There is still no direct map of all physical memory.

**The empty lower half (0.8):** the kernel's tables never get a PML4[0] entry. Once CR3 is loaded, nothing below `0x0000800000000000` is mapped, which the walk-check and the self-test prove twice each: a fact line `lower half empty: PML4[0] not present`, and point translations of `0x0`, `0x100000`, `0xB8000`, `0xFFFFF000` and the Multiboot info's physical address, all expected unmapped. The `pflow` diagnostic shows what a stray low access looks like: reading `0x100000`, the kernel's old identity address, ends on the crash screen as a page fault (not present, read, CR2 `0x100000`).

**No-execute (NX), 0.7:** the CPU's NX support is read from CPUID `0x80000001` (EDX bit 20). If present, `paging_init` sets EFER.NXE (and reads it back; LMA must still be set), and every mapping except kernel code gets the NX bit. Callers take the bit from `paging_nx_flag()`, so on a CPU without NX the kernel runs the same way with no NX bits (the walk-check then expects none). Executing data ends on the crash screen with a page fault decoded as an **NX violation**.

**Loading the kernel's tables (`paging_init`):** the tables are built while the stub's temporary tables are still in use, reached through their physical addresses. Before anything is loaded, a **walk-check** translates everything the kernel is running on and compares it with what is expected, including the access (read-only or read/write, executable or no-execute):

- the current RIP and RSP; the interrupt entry stubs, `interrupt_dispatch`, `panic_exception` and `irq_dispatch` (all must stay executable);
- the kernel stack and the IST1 stack; **both guard pages must be unmapped**, and each must lie directly below its stack;
- the kernel's code, read-only data and writable parts, at their higher-half addresses (`expected kernel ro exec` and so on); VGA and the low 1 MiB in the physical view (`phys-view rw nx`);
- the GDT, IDT and TSS (found with `sgdt`, `sidt` and `str`), and that each lies inside the kernel's writable data;
- `.bss` (with the allocator bitmaps), and every reservation in the physical view;
- page 0, the table frames themselves, the heap area, the self-test page and the window must be unmapped; the window's page table must exist;
- 0.8: PML4[511] maps the kernel image and PML4[256] the physical view; the lower half is empty (PML4[0] not present, and the five low addresses above unmapped); the kernel image, page 0 and a free-RAM frame (the PML4's own frame and the page-table frames) are not in the physical view;
- 0.9: the kernel thread stack area (PML4[507]) is empty at boot and its page table exists;
- the recursive entry must point to the PML4 (read/write, no-execute);
- the table and page counts are recomputed independently.

On `MadireOS-Test` and in QEMU this is 76 items (79 with one boot module); it was 68 (71) in 0.8. The 8 new items are the two slot-507 facts above, plus "unmapped" and "not in the physical view" for each of the area's three new table frames.

Any mismatch frees the frames and leaves the temporary tables in place (`Paging & kernel heap: FAILED (paging)`, boot continues). Otherwise CR3 is loaded, and from then on the tables are reached only through the recursive mapping.

**Paging self-test** (a failure is fatal): CR0.PG and WP set, CR3 is the PML4, CR4.PAE and EFER.LMA set, the recursive entry reads back correctly, the kernel, stack, VGA and boot data still translate, page 0 and both guard pages don't; since 0.8 also, on the live tables, the lower half is empty, the low addresses are unmapped, and neither the kernel image nor page 0 is in the physical view (26 checks with a boot through the boot menu, GRUB or Limine, 27 with QEMU's `-kernel`). Then a test page is mapped to frame A, written and read back, unmapped; remapped A → B → A → B, each frame keeping its own pattern (a missing TLB flush would put B's data into A); the window is mapped to A, read and written, unmapped and must no longer translate; the free page count must return exactly to its start value.

**TLB flushes:** `invlpg` on every unmap (one flush point, in `vmm_core`, counted by the unit tests). A new mapping needs no flush: the CPU never caches "not mapped".

**Physical-access window:** `vmm_window_map(phys)` maps one frame at `0xFFFFFE0000001000`; `vmm_window_unmap()` clears the entry, flushes it and checks it no longer translates. The frame is never freed by the window. One user at a time, normal context only: mapping while mapped, or unmapping while not mapped, panics. The window's page table is made at boot, so it works even when physical memory is exhausted.

**Kernel heap:** blocks are `[16-byte header: magic | size | prev_size | check][payload]`, all sizes multiples of 16 (magic `0xA110C8ED` used, `0xF4EEB10C` free; check = magic ^ size ^ prev_size ^ `0x5A5A5A5A`).

- `kmalloc`: first free block that fits; a remainder of 32 bytes or more is split off. If nothing fits, the heap grows by whole pages (at least 16 KiB) mapped at its end, up to 16 MiB. Out of room or out of frames → `NULL`, never a panic. `kmalloc(0)` returns `NULL`; `kcalloc` zeroes and refuses `n × size` overflow.
- `kfree`: checks the pointer is in the arena and 16-byte aligned, then validates the **whole heap** before changing anything, then merges with free neighbours on both sides. A pointer not from the heap, a misaligned one, a double free (also after the block merged) or a corrupted header ends on the crash screen, e.g. `Heap: double free of 0xfffffe8000000010.`
- `heap_check` (every `mem` report, the self-test and the diagnostics): every header valid, `prev_size` links consistent, sizes adding up to the arena, no two free blocks adjacent.
- **Context rule:** `kmalloc`, `kcalloc` and `kfree` panic if interrupts are disabled. Every IRQ and exception enters through an interrupt gate, which clears IF, so a call from a handler is always caught. This also refuses calls from normal code inside an `irq_save()` section (intended: the heap has no locking). It can't catch a handler that re-enables interrupts itself; none does.
- **Self-test at boot:** 200 mixed allocations from a fixed pseudo-random sequence, each filled with a pattern and checked before it is freed (in a different order); the heap must then be one free block; a request larger than the arena must grow it; the free page count must drop by exactly the pages the heap grew by (plus any new page table).

**Diagnostics:**

| `test=` | Boot-menu entry | Result |
|---|---|---|
| `pfnull` | Page-fault test: read from NULL | address and CR2 `0x0000000000000000`, `not present, read, kernel mode` |
| `pfunmapped` | Page-fault test: read from unmapped address | address and CR2 `0x0000000040000000`, `not present, read, kernel mode` |
| `pfreadonly` | Page-fault test: write to read-only kernel code | address and CR2 `0xffffffff80100000` (0.8: kernel code is high; `0x0000000000100000` up to 0.7), `protection violation, write, kernel mode` |
| `pfnx` (0.7) | Page-fault test: execute from no-execute data (NX) | first calls kernel code (must run), then calls a data page holding a `ret`: error code `0x11`, `protection violation, read, kernel mode`, `Details: instruction fetch (NX violation)`, address = the page. On a CPU without NX the call runs, and the test reports **NOT APPLICABLE** (never a pass) |
| `pflow` (0.8) | Page-fault test: read the kernel's old low address | reads `0x100000`, where the kernel ran up to 0.7: error code `0x0`, `not present, read, kernel mode`, address and CR2 `0x0000000000100000`, halted. Proves the low identity mapping is gone |
| `stackoverflow` (0.7) | Crash test: kernel stack overflow | recursion with a 512-byte frame until the kernel stack reaches its guard page: `CPU exception 8: Double Fault (#DF)`, `Double fault: kernel stack overflow (RSP is in the stack guard page)`, no reset. Without paging there is no guard page, and the test reports NOT APPLICABLE |
| `heapdouble` | (QEMU only) | `Heap: double free of 0xfffffe80000…` |
| `heapinvalid` | (QEMU only) | `Heap: invalid free of 0x… (pointer not from the heap).` (a stack address) |
| `heapcorrupt` | (QEMU only) | `Heap: corrupted block at 0xfffffe80000… (freeing 0xfffffe80000…).` after overwriting a header |
| `heapexhaust` | (QEMU only) | allocate until `NULL` (the 16 MiB cap, or physical memory), check, free everything; the pages used must be exactly the heap's growth plus its page tables |

**Under preemption (0.9):** `paging_map`, `paging_unmap`, `paging_translate`, `kmalloc`, `kcalloc`, `kfree` and `kheap_stats` each run with preemption off. The window is held with preemption off from `vmm_window_map` to `vmm_window_unmap`, so no other thread can map it in between, and yielding while holding it panics. The heap is still not interrupt-safe; the context rule above is unchanged.

**Known limits:** no direct map (the physical view covers only the low 1 MiB and the boot data); 4 KiB pages only, also for the kernel image; one kernel half, shared and frozen at boot (0.10: no new kernel-half PML4 slot can ever be added); until `paging_init` loads the kernel's tables the boot tables still map 0–4 GiB at 0, and if the walk-check fails the kernel stays on them; the heap never shrinks and isn't interrupt-safe; `kfree` validates the whole heap, which costs O(number of blocks) per free.

## Boot modules [built: 0.3 reserved, 0.7 checked, 0.8 on screen]

The boot menu (Limine `module_path` lines since 0.13, GRUB `module` lines before) or QEMU (`-initrd`) can load modules. Their ranges are reserved since 0.3. Since 0.7, after paging and the heap are set up, `check_boot_modules()` looks at each one: a **test module** (`kernel/bootmod.h`: `MADIRETM`, payload length, FNV-1a of the payload, then the payload) must still be intact, which proves the reservations kept it safe through memory set-up, the self-tests and the switch of page tables. The result goes to the serial log, e.g. `Boot module 1: 0x0016f000-0x001726c0 (14016 bytes): test pattern intact (FNV-1a 0x2feffe68, expected 0x2feffe68)`; a changed byte is reported as `CORRUPTED`. `kernel/bootmod.c` is pure and unit-tested. The module table and the modules are read through the physical view (0.8).

**On screen (0.8):** for machines without a serial port, the result also goes to the boot screen's message line (row 23), e.g. `Boot module 1: test pattern intact (14016 bytes)` or `… test pattern CORRUPTED (14016 bytes)`. Only when a module was loaded: a normal boot's screen is unchanged. With several modules, each result replaces the previous one on that line, so only the last stays visible; the serial log has all of them.

## Timer [built: 0.4]

| Item | Design |
|---|---|
| Hardware | PIT channel 0 → IRQ0 (vector 32); `drivers/pit/pit.c` |
| Mode | Mode 2 (rate generator), low byte then high byte, binary: command `0x34` |
| Rate | **100 Hz**. Divisor `round(1193182 / 100)` = **11932** (`pit_divisor_for()`, unit-tested), giving 99.998 Hz. |
| Ticks | 64-bit counter, 8-byte aligned, incremented only in the IRQ0 handler. **Since 0.11** `timer_ticks()` reads it with one relaxed atomic load between compiler barriers (a single `mov`), with no `cli`/`sti`: an aligned 64-bit load is atomic on x86-64 (also with more CPUs later), so a reader sees the value before or after an increment. Up to 0.10 it was read with interrupts briefly off (needed on 32-bit x86 for two 32-bit loads), and in tight wait loops that `cli`/`sti` pattern let QEMU's TCG starve IRQ0 (see [PROGRESS.md](PROGRESS.md)). The counter can't wrap in practice (5.8 billion years). |
| Seconds | A separate 32-bit counter, advanced every 100 ticks inside the handler, so nothing needs 64-bit division |
| Order | Register the handler, program the PIT, unmask IRQ0, verify the mask (`timer_init`) |
| Self-test | Two latched counter reads prove the PIT is counting. A **bounded busy-wait** (no `hlt`, so a dead timer can't hang the boot) must then see 3 ticks. The failure message tells "PIT not counting" apart from "counting but no IRQ0". |
| Waiting | `timer_wait_ticks(n)` uses `hlt`, but refuses immediately if the timer isn't verified or interrupts are off, so it can never hang |
| Reference clock | `kernel/arch/x86/cmos.c`: **read-only** RTC seconds, used only by the timer diagnostic. It waits out update-in-progress (bounded), reads until two reads agree, and handles BCD. No RTC interrupts. Since 0.9.1 an additive `cmos_rtc_read()` reads the raw date and time registers (seconds to year, plus status B) the same way, until two complete reads agree, for `date`; the pure `kernel/rtc_time.c` decodes them. `cmos_rtc_seconds()` is unchanged. |

## Keyboard [built: 0.4]

| Item | Design |
|---|---|
| Hardware | i8042 controller (`0x60`/`0x64`), PS/2 port 1 → IRQ1 (vector 33); `drivers/keyboard/ps2kbd.c` |
| Set-up ("light touch") | ① Check the controller exists (status isn't `0xFF`). ② Empty the output buffer. ③ Config byte: IRQ1 on, **translation on (set 1)**, port 1 clock on, port 2 IRQ off; write it and verify by reading back. ④ Enable port 1. ⑤ **Echo** (`0xEE`) polled with IRQ1 masked, which proves a keyboard is present. ⑥ Register the IRQ1 handler, empty the buffer again, unmask IRQ1. No controller self-test, no keyboard reset, no LEDs. |
| Timeouts | Every controller wait is a bounded loop. Failures give a status (`no i8042 controller`, `controller timeout`, `configuration did not stick`, `no keyboard answered`, `IRQ1 could not be enabled`); the boot screen shows `FAILED` and boot continues. |
| IRQ handler | Checks the status port, then reads **one** byte. Port-2 bytes are ignored. Keyboard replies (`FA` ACK, `EE` echo, `FE` resend, `00`/`FF` errors) are recorded as responses, not keys. Everything else goes to the decoder, then the queue. |
| Decoder | `drivers/keyboard/scancode.c`, pure and unit-tested. Set 1 key presses and releases; `E0` extended keys; fake shifts (`E0 2A`/`E0 36` and their releases) ignored; the `E1` Pause sequence gives one event. Left and right Shift, Ctrl and Alt are tracked; Caps Lock toggles on the first press only (not on auto-repeat). Letters: Shift XOR Caps; symbols: Shift. US layout; keypad keys report their digit (Num Lock assumed on). |
| Queue | `kernel/input/keyqueue.c`, pure and unit-tested. 64 events; single producer (IRQ1) and single consumer (normal context, popping with interrupts off); free-running counters. **When full, the newest event is dropped and counted**, so queued events keep their order. |
| Self-test | ① Decoder: a known byte sequence (Shift+A, Up). ② Queue: a private instance filled, overflowed and drained in order. ③ **IRQ1 delivery:** `0xEE` is sent with IRQ1 unmasked, and the echo must come back *through the interrupt handler* (bounded wait). Only if all three pass does the screen show `Keyboard (PS/2): OK`. |

## Idle loop [built: 0.4, console added 0.5]

After "System ready.", `kernel.c` runs the idle loop on thread 0. It sleeps until any interrupt, then handles whatever the interrupt handlers queued or counted. Since 0.9 each pass ends with `thread_idle()` instead of a bare `hlt`: it frees exited detached threads, yields if another thread is ready, and otherwise halts until the next interrupt as before. The loop handles:

- **Key events** were logged to serial for every key from 0.4 to 0.9.1. Since 0.9.2 they are logged only when key logging is on: with the boot option `keylog` (matched as a whole word on the command line, so `nokeylog` doesn't count) or during `test=keyboard`/`test=kbdflood`. A line at boot says which: `Key events: not logged (boot option 'keylog' logs them; for tests only)`, `Key events: logged (boot option 'keylog')` or `Key events: logged (keyboard diagnostic)`. The keyboard diagnostics in the protected `devtest.c` still log the events they read themselves, by design.
  - While the boot screen shows, a pressed key updates "Last key" and **opens the console** (if it was offered). That key isn't typed.
  - Once the console is active, every key event goes to `console_handle_key()`.
- **Counters:** new drops and unexpected IRQs are reported to serial.
- **Uptime:** when the seconds counter changes, "Uptime" is redrawn while the boot screen shows, and every 5 s `uptime: N s` goes to serial (since 0.12 through `kserialf`, serial only: it is not in the kernel log, so it never fills `dmesg`).

All screen output happens here, on thread 0, and no output at all happens in interrupt context. The shell runs here too, one command at a time. A key arriving just before `hlt` waits at most one timer tick (10 ms).

## Console and shell [built: 0.5]

```
IRQ1 → 0.4 driver → decoder → key queue                          [unchanged]
idle loop → console_handle_key → line editor → (Enter) → parser → shell command
          → output sink → console text grid → vga_put_cell + hardware cursor
                                            → serial copy
```

| Module | Pure? | Responsibility |
|---|---|---|
| `kernel/console/textbuf.c` | yes | The console's own 80×25 grid (character plus colour per cell): writing, newline, wrap at column 80, scrolling, clear |
| `kernel/console/lineedit.c` | yes | Input line: insert at cursor, Backspace, Delete, Left/Right/Home/End, Enter. At most **71 characters** (8-character prompt + 71 = one row). Presses only; any key with Ctrl or Alt held is ignored; no history (since 0.9.1 the console handles Up/Down itself, so this module is unchanged). |
| `kernel/shell/parser.c` | yes | Splits the line in place: spaces and tabs separate, repeats collapse, leading/trailing ignored; at most **8 words** |
| `kernel/shell/shell.c` | yes | The seven commands (eight with `ps`, 0.9; fourteen with the 0.9.1 commands), reading values from a read-only `shell_context` and writing through a `shell_output` sink, so every output is unit-tested exactly |
| `kernel/console/history.c` (0.9.1) | yes | The last 16 submitted lines, numbered since boot, and the Up/Down browsing position |
| `kernel/logbuf.c` (0.9.1) | yes | A byte ring buffer for the kernel log: copy out a snapshot, find the last *n* lines, fit a line to 79 columns |
| `kernel/console/scrollback.c` (0.9.2) | yes | The last 1000 lines that left the screen, with their colours; the view while paging back (which line goes in each row), the indicator text, which keys page or return to the bottom |
| `kernel/rtc_time.c` (0.9.1) | yes | Decodes and checks the RTC's date and time registers (BCD or binary, 12- or 24-hour), formats `YYYY-MM-DD HH:MM:SS` |
| `kernel/shell/cpuinfo.c` | yes | Decodes raw CPUID values: vendor, family/model/stepping (extended-field rules), feature names, brand string, hypervisor vendor |
| `kernel/arch/x86/cpuid.c` | no | Checks CPUID exists by toggling EFLAGS bit 21, then runs only the leaves the CPU lists; reads CR0 |
| `kernel/console/console.c` | no | Owns the grid and draws it to VGA (`vga_put_cell`); moves the hardware cursor; copies submitted lines (`madire> …`) and output to serial (each line with preemption off, 0.9); builds the shell context, including a snapshot of the threads for `ps` (0.9) and, since 0.9.1, the extras (hostname, the RTC date, a snapshot of the kernel log, the history); handles Up/Down and the reboot confirmation (0.9.1); runs the start-up self-test |

- **Screen:** the console takes over the whole 80×25 screen when it starts. It shows a banner (`M A D I R E   O S`, `Madire OS v0.9.2`, a hint) and the `madire> ` prompt.
  - Colours use only VGA slots the logo doesn't reprogram: grey text, white input, cyan prompt, red errors.
  - Output scrolls up at the bottom. Since 0.9.2 the lines that scroll off are kept: see *Scrollback* below.
  - `clear` empties the console's own grid and redraws it; it doesn't use `vga_clear()`.
- **Cursor:** the VGA hardware cursor, a blinking underline, marks the edit position. The VGA driver gained two additive functions: `vga_cursor_show()` and `vga_cursor_move()`.
- **Commands:**

  | Command | Output |
  |---|---|
  | `help` | the command list (since 0.9 `ps` follows the seven commands, since 0.9.1 the six new ones follow `ps`); `help <command>` (0.9.1) prints `mem: Show memory information` and `Usage: mem`, or `No help for 'x': unknown command.` |
  | `clear` | clears the screen |
  | `version` | `Madire OS v0.9.2 (64-bit x86-64, Multiboot 1)` when EFER.LMA is set (since 0.7); a context without EFER (the host unit tests) keeps the old `(32-bit x86, Multiboot 1)` wording |
  | `uptime` | `Uptime: HH:MM:SS (N ticks at 100 Hz)`. Uses the 32-bit seconds counter with 32-bit division only. The tick count is shown only while it fits in 32 bits, and is never divided. |
  | `mem` | the 0.3 boot figures, plus the live `pmm_free_pages()`; since 0.6 also `Paging` (enabled/disabled), `Mapped pages` (the kernel's own mapping made at boot), `Page tables` (now), `Kernel heap` (KiB mapped, max), `Heap in use` (KiB, blocks), `Heap free` (KiB, largest block). The two 0.6 sections come from optional `shell_context` pointers; without them the output is exactly the 0.5 one. Since 0.7 the paging line is followed by an `NX:` row (`supported, enabled`, `supported, not enabled` or `not supported by this CPU`); since 0.8 it reads `enabled (4-level, 4 KiB, higher-half, NX on)` (or `NX off`; `identity-mapped` in 0.7), and a last row gives the stack's high-water mark, `Kernel stack: 1496 bytes at peak, of 16384` (only when the context has the stack fields; without them the output is unchanged). Every `mem` line fits in 79 columns (checked by a QEMU test and `test_shell_mem08`). |
  | `cpu` | CPUID information, plus the mode line: `64-bit long mode, paging on, 1 CPU in use` when EFER.LMA is set (0.7); otherwise the CR0-based wording. `cpu` and `version` use the same long-mode test. |
  | `echo <text>` | the words joined by single spaces |
  | `ps` (0.9) | one row per live thread: `TID`, `STATE` (`running`, `ready`, `blocked`, …), `TICKS` (timer ticks it has run; `large` once the count no longer fits in 32 bits), `STACK PEAK` (`used/size` in bytes) and `NAME`, then a count line, e.g. `  0  running      338     1496/16384   kernel` and `1 thread`. A snapshot taken when the command runs. It comes from an optional `shell_context` field: without it, `ps` is an unknown command and `help` is exactly the 0.8 output |
  | `history` (0.9.1) | the last 16 lines, numbered since boot, newest last, `   12  mem` (number right-aligned in 5 columns); the line is added before it runs, so `history` lists itself. **Up/Down** recall lines into the input line: Up starts at the newest and stops at the oldest, Down past the newest gives an empty line. Empty lines and the answer to `reboot` aren't kept |
  | `uname [-a]` (0.9.1) | `Madire OS`; with `-a`: `Madire OS madire 0.9.1 x86_64` (name, host, version, architecture; `x86` without long mode) |
  | `hostname` (0.9.1) | `madire` (a fixed name until settings can be stored) |
  | `date` (0.9.1) | `2026-10-06 09:59:27 (RTC; time zone not set)`, read from the CMOS real-time clock at each call (`cmos_rtc_read`, decoded by `rtc_time.c`); `Date: unavailable (RTC not responding)` if the RTC stays busy or gives an invalid value. Years are assumed 2000–2099 |
  | `dmesg [lines]` (0.9.1) | the last *n* lines of the kernel log (default 20, 1–9999), each cut to 79 columns with `...` if longer; `(the kernel log is empty)` when there is nothing. Once the log has wrapped, its oldest, cut line is left out |
  | `reboot` (0.9.1) | prints `Restart Madire OS now? Type 'yes' to confirm:` and the console switches to a `yes/no> ` prompt. Exactly `yes` (spaces around it allowed) prints `Restarting...` and restarts the machine; anything else prints `Restart cancelled.` |

  An unknown name gives `Unknown command: …`. Extra arguments give `Usage: …`, and more than 8 words gives `Too many arguments (max 8).`

  **0.9.1: help for every command, through `extras`.** The 0.9.1 commands, `help <command>` and `<command> --help` come from one optional `shell_context` field, `extras`. `<command> --help` (the option alone after a command name) prints the same two lines as `help <command>`, for every command; it never runs the command (so `reboot --help` doesn't ask, `echo --help` doesn't print `--help`). Without `extras` every 0.9 output, `help` and every usage error are exactly as before (`help x` → `Usage: help`), which `test_shell.c` and `test_shell_ps09.c` (unchanged) prove. An unknown name in `help <command>` is shown up to 40 characters (37 and `...` beyond), so the line fits 79 columns.
- **Self-test (`Console & shell` status line):** exercises the *pure* modules with known input: the line editor, the parser, `echo ok` through the shell, and scrolling in a private grid. It isn't a test of keyboard or VGA hardware; those are proven by the keyboard self-test and by the QEMU and VirtualBox console tests.
- **When the console is offered:** only if both the console self-test and the keyboard passed. Otherwise the bottom row says why, and the idle loop runs as in 0.4.
- **Unchanged in 0.5:** the keyboard driver, decoder, queue, IRQ layer, PIC, PIT, timer and memory manager. There's no dynamic allocation: every buffer is static (still true in 0.6; the console doesn't use the heap).

### Scrollback [built: 0.9.2]

- **What is kept:** the last **1000 lines** that left the 80×25 screen, each as 80 cells with their colours (about 156 KiB, static). Every character the console writes to its grid goes through one wrapper: before a character is written on the bottom row, the wrapper copies row 0, and if the grid's scroll counter went up, that row is kept (`textbuf.c` itself is unchanged). `clear` first keeps the screen's used rows, so clearing loses nothing.
- **Keys:** **Shift+PgUp** pages back 24 lines (the first press shows the 24 lines just above the screen), stopping at line 1; **Shift+PgDn** pages forward and returns to the live screen when it gets there. **While scrolled back**, any other key press returns to the live screen and is then handled as usual (so typing continues); key releases and modifier keys alone (Shift, Ctrl, Alt, GUI, the locks) don't. **Not scrolled back**, plain PgUp/PgDn still do nothing (the line editor ignores them). Only the grey PgUp/PgDn keys work: the keypad's ones decode as `9`/`3` (Num Lock is assumed on). The unchanged decoder delivers `E0 49`/`E0 51` with the Shift flag, also after a real keyboard's fake Shift release.
- **Screen while scrolled back:** rows 0–23 show the kept lines (and, near the bottom of the list, the top of the live screen); row 24 shows `-- scrolled back: line X of Y (Shift+PgUp/PgDn; any key returns) --` in reverse colours (attribute `0x70`, the whole row), where X is the first line shown and Y all lines (kept + the 25 screen rows, at most 1025); the hardware cursor is hidden.
- **Serial log:** `console: scrolled back: line X of Y, top 'TEXT'` (TEXT = the top row, up to 40 characters), `console: back at the bottom`, or `console: scrollback is empty`.
- Everything runs on thread 0, in `console_handle_key`, so the screen rule holds.

### Restart (`kernel/arch/x86/reset.c`) [built: 0.9.1]

`reset_machine()` runs with interrupts off and logs each step to serial first:

1. **Keyboard controller:** wait (bounded) until the i8042's input buffer is empty, send command `0xFE` to port `0x64` (pulse the CPU reset line), then wait about 100 ms (`io_wait` loops). The protected keyboard driver isn't changed or used: this one-way command needs nothing from it.
2. **Fallback, a triple fault:** if the machine is still running, load an empty interrupt table (limit 0) and execute `int3`. The CPU can't deliver it (#GP, then #DF, then shutdown), and a shutdown resets the machine. No crash screen appears, because no handler can run.
3. If even that returns, it halts.

`test=reboottriple` (QEMU only, no boot-menu entry) skips step 1 to test the fallback. In QEMU (`-no-reboot`) and VirtualBox the keyboard-controller reset works; the fallback is proven in QEMU.

## Kernel threads and scheduler [built: 0.9]

0.9 is the kernel side of processes: several flows of control inside the kernel, each with its own stack, switched by a preemptive scheduler. User mode, per-process address spaces and system calls came in 0.10 (see *User processes*): each process is one of these threads.

| Module | Pure? | Responsibility |
|---|---|---|
| `kernel/proc/sched_core.c` | yes | The bookkeeping: thread states, the run queue, slice accounting, sleep and join, exit and reaping, the stack-slot bitmap, the turn-order check used by the tests. No hardware, printing or panics, so it is unit-tested (`test_sched`, `test_kstack`) |
| `kernel/proc/thread.c` | no | Owns the stacks, does the switches, turns scheduler errors into panics; `thread_create`, `thread_yield`, `thread_sleep`, `thread_join`, `thread_exit`, the idle step, the tick and preemption hooks |
| `kernel/proc/switch.asm` | no | `switch_to` (the context switch) and `thread_trampoline` (a new thread's first instruction) |
| `kernel/proc/preempt.h` | – | The preemption-disable count |
| `kernel/proc/schedtest.c` | no | The boot self-test and the thread diagnostics |

### Threads

- **Thread 0** is `kernel_main`'s own flow: the boot sequence, then the console and idle loop. It exists from `thread_init()` on, runs on the boot stack, and **never blocks or exits**, so there is always a thread that can run. When it has to wait (joining, sleeping) it polls: it yields if another thread is ready, else halts until the next interrupt.
- **Other threads** (at most 63) are created with `thread_create(name, fn, arg, detached)` and run `fn(arg)`; its return value is the exit code. Threads exist only with paging on (their stacks need it).
- **States:** `FREE`, `NEW` (being set up), `READY` (on the run queue), `RUNNING` (exactly one), `BLOCKED` (sleeping until a tick, or waiting in a join), `ZOMBIE` (exited, exit code kept until it is reaped).
- **Joining and reaping:** a joinable thread is freed by the thread that joins it; a detached thread is freed by thread 0's idle step. A thread never frees its own stack. Joining yourself, joining a detached thread, two joiners, and blocking or exiting thread 0 are refused.
- **Sleeping:** `thread_sleep(n)` blocks until the first tick at or after now + n; a woken sleeper goes to the tail of the run queue and asks for a switch.

### Scheduling

- **Round robin, preemptive.** A thread runs at most `SCHED_SLICE_TICKS` = 5 ticks (50 ms at 100 Hz) while another thread is ready; then a switch is requested (`need_resched`). Yielding, sleeping, joining or exiting takes the thread off the CPU at once. No priorities.
- **One switch point for preemption:** at the end of an interrupt, in `interrupt_dispatch`, after `irq_dispatch` has returned. The EOI has already been sent, so the PIC can deliver the next IRQ0 to whichever thread runs next. IRQ0 first charges the tick (`thread_tick`: slice accounting, waking sleepers); then `thread_preempt_point` switches if a switch is due and preemption is enabled. `timer.c` and `irq.c` are unchanged, and exceptions never switch.
- **Scheduler state** (`struct sched`, the stack-slot bitmap) is changed only with interrupts off, because the tick updates it from IRQ context.

```
IRQ0 → isr.asm → interrupt_dispatch → irq_dispatch (handler + EOI)        [unchanged]
                                    → thread_tick (slice, wake sleepers)
                                    → thread_preempt_point: need_resched and count 0?
                                          → switch_to(current, next)
thread_create → stack slot + frames → paint → initial frame → READY
new thread: switch_to "returns" into thread_trampoline → sti → fn(arg) → thread_exit(code)
thread_exit → ZOMBIE → joiner woken (or thread 0 reaps it) → stack and frames freed
```

### The context switch (`switch_to`)

`switch_to(&old_rsp, new_rsp)` pushes **RFLAGS** and the callee-saved registers (`rbx`, `rbp`, `r12`–`r15`) on the current stack, saves RSP, loads the other thread's RSP, pops its registers and RFLAGS, and returns on its stack. The System V ABI lets a called function clobber every other general register, so nothing else needs saving (the kernel uses no SSE or x87 state).

- **RFLAGS is part of the switch (0.9 correction F4).** The `iretq` IF-state test found a flag leaking from one thread to the next when only the general registers were switched. Now no flag (DF, AC, …) crosses threads on any path.
- **The interrupt flag on every path:** every switch happens with interrupts off. A thread that yielded restores its own IF through `irq_restore`; a preempted thread returns through `isr_common`'s `iretq`, which restores its own RFLAGS; a new thread starts with RFLAGS `0x2` (every flag clear) and `thread_start` executes `sti`, so it always starts with IF=1. `test=ifstate` proves each path.
- A new thread's stack is built by `thread_create` so that the first `switch_to` "returns" into `thread_trampoline` with `r12` = the function and `r13` = its argument, RSP 16-byte aligned.

### Thread stacks (PML4 slot 507)

| Item | Value |
|---|---|
| Area | `0xFFFFFD8000000000`, PML4 slot 507, 2 MiB |
| Slots | 64 × 32 KiB; slot *i* at `0xFFFFFD8000000000 + i × 32 KiB` |
| In each slot | the lower 16 KiB are **never mapped** (the guard), the upper 16 KiB are the stack (4 frames, read/write, no-execute), growing down towards the guard |
| Page table | made at boot by `paging_init`, so creating a thread never needs a table frame (and thread churn returns every frame) and the slot exists before 0.10 copies the kernel half of the PML4; the walk-check proves the area empty and its table present |
| Life cycle | frames mapped when the thread is created (all or nothing), the stack painted for the high-water mark, frames unmapped and freed when the thread is reaped |

A thread that overflows its stack writes into its guard and faults; the CPU can't push the page-fault frame there, so the double fault runs on IST1. The crash screen recognises the guard of slot 507 and names the thread: `Double fault: kernel thread stack overflow (thread 1 'overflow')`, then RSP (or CR2) and the guard's range (`test=threadoverflow`). Each exiting thread logs its final stack peak: `Thread N 'name' exited: code C, stack peak P of 16384`.

### Preemption-disable count (`preempt.h`)

The kernel has **no locks**. Shared kernel state without locking is instead changed with preemption disabled: `preempt_disable()` raises a count, `preempt_enable()` lowers it, and while it is above zero the scheduler never switches. Interrupts keep running (it isn't `cli`): the timer, keyboard and uptime are unaffected. On one CPU this is enough, because no other thread can run inside the section and interrupt handlers never use these subsystems. The count nests, and an underflow panics.

Guarded: every heap operation (`kmalloc`, `kcalloc`, `kfree`, `kheap_stats`), the frame allocator (`memory_alloc_page`, `memory_free_page`), `paging_map`/`unmap`/`translate`, the window (held from map to unmap), every `kputc`/`kputs`/`kprintf`/`klogf` call, the console's serial copy of each line, and every boot-screen call made through `BOOTSCREEN_SAFE()`.

**Blocking with preemption disabled is a bug:** `thread_yield`, `thread_sleep`, `thread_join` and `thread_exit` panic at once if the count is above zero: `thread_yield: called with preemption disabled (count 1, thread 0 'kernel').` (`test=preemptyield`, `preemptjoin`, `preemptsleep`).

**Pending switch, policy (b) (0.11; an approved deviation from 0.9's policy (a)):** when a tick asks for a switch while the count is above zero, the request stays pending (`need_resched`, mirrored in `preempt_resched_pending`). The `preempt_enable()` that brings the count back to zero then switches at once (`preempt_resched()` in `thread.c`), provided interrupts are on, the scheduler is ready and no panic is in progress (the pure decision is `sched_switch_on_enable()`, `test_preemptb`). Interrupt handlers run with interrupts off, so they never switch there; anywhere else this applies, a timer interrupt could already have switched, so no new interleaving appears. The end of an IRQ stays a switch point (for a `preempt_enable()` that ran with interrupts off). The protected `memory.c` is unchanged, but its guard's `preempt_enable()` may now switch: the same as an interrupt arriving at that point. `test=preemptoff` holds the count for 20 ticks and proves that no switch happens meanwhile and that the switch comes inside the releasing `preempt_enable()`.

Under 0.9's **policy (a)** the switch waited for the next interrupt after the count was back at zero, so a thread living in guarded sections got turns far longer than the slice (up to 187 ticks measured, and one `framethreads` run starved a thread). Under policy (b) every turn stays within the slice plus the rest of one guarded section: `framethreads`, `heapthreads`, `test=preemptlong` and every user process measure at most 5 ticks (the A/B evidence is in [PROGRESS.md](PROGRESS.md)). The longest-turn record names its thread (TID, process ID, kernel thread or ring-3 thread).

**Every switch since 0.10** also sets the TSS's RSP0 to the next thread's kernel stack top (`test=rsp0` checks it after yields and preemptions), and loads the next thread's CR3 when it differs: a process's thread runs in its own address space, a kernel thread in the kernel's.

### Concurrency audit (summary)

Before the first switch was written, every mutable file-scope variable in `kernel/`, `drivers/` and `boot/` was listed with its protection under preemption (31 rows, in the stage-2 report). In summary:

| Protection | Structures |
|---|---|
| **Preemption off** for each operation | kernel heap; frame allocator; paging, `vmm` and the recursive mapping; the physical-access window (held from map to unmap); `kprintf`/`klogf` output (VGA cursor, serial port); the console's serial copy (F1); boot-screen calls through `BOOTSCREEN_SAFE()` (F2) |
| **Interrupts off** | the scheduler's queues and thread records (the tick changes them from IRQ context) |
| **Already IRQ-safe** (unchanged) | the key queue (popped with interrupts off, one consumer: thread 0); the timer counters (0.11: the 64-bit tick count is one aligned atomic load, no `cli`/`sti`; 32-bit reads atomic); the IRQ counters |
| **Thread 0 only** | the console (grid, line editor, shell), the boot screen, the logo, VGA writes outside `kprintf`; enforced by `kputc` (F3) and `BOOTSCREEN_SAFE()` |
| **Boot only**, read-only afterwards | memory map and reservations, page-table build and walk-check state, the self-test page, GDT/IDT/TSS, PIC masks, CPU information, the command line and Multiboot data, the existing diagnostics' state, the boot stack's paint data |
| **Single aligned reads** | the free-page count and paging figures read by `mem` (at most one operation stale) |
| Crash screen | `cli` first, then halts: no switch can happen during it |

### Who may write to the screen

- **Only thread 0** writes to the screen. `kputc` checks it and panics, naming the thread, if another thread writes (F3); other threads log to serial with `klogf`. The crash screen is exempt (`panic_active`).
- **The boot screen:** `bootscreen.c` is protected and unchanged, with no protection of its own. Every call that can happen while other threads exist (the idle loop's uptime and last-key updates, the diagnostics' result messages) goes through **one wrapper**, `BOOTSCREEN_SAFE(call)` in `kernel.c`: it panics unless the caller is thread 0, and runs the call with preemption off (F2). Direct calls are allowed only in the boot sequence (`kernel_main`, `start_devices`, `check_boot_modules`) and in `devtest.c`, whose diagnostics run at boot before any other thread exists. `scripts/check-bootscreen.sh` enforces this: the ISO build fails on any other call.

### Scheduler self-test (every boot)

Runs after the console self-test, with paging on (`NOT APPLICABLE` without paging, since there are no thread stacks). Serial only; a failure is fatal (`Scheduler self-test failed (details on the serial log).` on the crash screen). 9 checks:

1. two threads are created;
2. **cooperative ping-pong:** they alternate 100 times through `thread_yield`. The order check counts the preemptions during the ping-pong: with none (the normal case), the alternation must be strict (`100 yields, strictly alternating`); with any, each thread must still have its full number of turns and the order may differ only right after a preemption (option (A), because VirtualBox can deliver timer ticks in bursts). Anything else fails;
3. the number of preemptions during the ping-pong is logged;
4. both are joined with their exit codes (11 and 22);
5. IF was 1 in the threads at every check, and thread 0 keeps IF=1;
6. the context-switch count;
7. a thread that never yields is preempted (at least 3 times in 30 ticks);
8. `sleep(10)` wakes after 10 or 11 ticks;
9. everything returned: free pages, stack slots and live threads exactly as before.

It also logs the longest turn and the highest thread stack peak.

### Thread diagnostics (`test=…`)

Each logs its details on serial and its result on the boot screen's message line, and ends with "everything returned" (free pages, stack slots and threads as before) and its longest turn. Boot-menu entries exist for the two meant for real hardware; the rest run in QEMU.

| `test=` | Boot-menu entry | Proves |
|---|---|---|
| `threads` | – | 8 threads × 100 yields: strict round robin (or option (A) after a preemption); `rbx`, `rbp`, `r12`–`r15` and stack contents preserved across 800 switches; IF=1 after every switch |
| `join` | – | exact exit codes (0, 1, 255, `0x7fffffff`, −1, `INT32_MIN`); a thread other than 0 blocks in a join and is woken; a detached thread reaped by thread 0 |
| `ifstate` | – | the IF state on every path: a new thread starts with IF=1; yield with IF=1 and with IF=0 each resume with their own IF; a preempted thread resumes through `iretq` with its own flags (AC set in one thread never leaks into another) |
| `preempt` | **14: Thread test: preemption** | 3 threads that never yield, for 300 ticks: each gets 25–42 % of the CPU, about one preemption per slice (40–80), all make progress, the timer keeps ticking, keys typed meanwhile all arrive |
| `preemptoff` | – | the deferred switch: no switch while the count is held (20 ticks), the request stays pending, the other thread runs within one tick of the release |
| `sleep` | – | `sleep(1)`, `sleep(10)`, `sleep(100)` wake after n or n+1 ticks; a sleeping thread uses no CPU; thread 0 sleeps by polling |
| `heapthreads` | – | 4 threads using the heap under preemption: every tagged payload intact, `heap_check` OK, free pages exactly accounted for |
| `framethreads` | – | 4 threads allocating frames (through the window) under preemption: no frame handed out twice, free pages restored exactly |
| `threadleak` | – | 2000 threads created, run and freed (joined and detached): heap, free pages, stack slots and threads exactly as before; a deliberately deep thread reports a stack peak between 8 and 16 KiB |
| `pingpongpreempt` | – | forces one preemption in the middle of a ping-pong: accepted only through the relaxed branch, the order differing only right after it |
| `pingpongbad` | – | a skipped turn and a repeated turn without a preemption are both rejected (`out of order without a preemption`, `wrong number of turns`) |
| `threadoverflow` | **15: Crash test: kernel thread stack overflow** | a thread recurses into its guard: double fault on IST1, the thread named, RSP inside its guard, no reset |
| `preemptyield`, `preemptjoin`, `preemptsleep` | – | yield, join or sleep with preemption disabled panics, naming the call, the count and the thread |

**Known limits (0.9):** one CPU; no priorities; a fixed 50 ms slice; at most 64 threads with 16 KiB stacks; kernel threads only; thread 0 never blocks; longer turns inside guarded sections (policy (a)).

## User processes [built: 0.10]

0.10 runs programs in **ring 3** (user mode), each in **its own address space**, talking to the kernel only through **system calls**, and a program's mistakes end that program, never the kernel. 0.10's programs were **built in**: small test programs compiled with the kernel. 0.11 adds ELF programs delivered as boot modules, and the `run`, `kill` and `ps` commands (see *Programs and the console* below).

| Module | Pure? | Responsibility |
|---|---|---|
| `kernel/arch/x86/gdt_desc.h` | yes | The GDT layout, descriptor values and decoding, the STAR value (`test_gdt010`) |
| `kernel/arch/x86/cpuprot.c/.h` | no (decision in `cpuid.h` is pure) | SMEP, SMAP and CR0.EM at boot; the `clac` flag and counter (`test_cpuprot010`) |
| `kernel/memory/uvm_core.c/.h` | yes | A process's lower half: map, unmap, translate, tear down user pages through `vmm_ops` callbacks (`test_uvm`) |
| `kernel/memory/vmm_core.c` | yes | 0.10: the **freeze** (no new kernel-half PML4 entry after boot: `VMM_ERR_FROZEN`; `test_vmm010`) |
| `kernel/memory/uspace.c/.h` | no | Address spaces: create, enter/leave, map a filled page, destroy |
| `kernel/memory/usercopy_core.c`, `usercopy.c/.h` | core pure | `copy_from_user`, `user_readable`: every page present + user, AC set only around the copy (`test_usercopy`) |
| `kernel/proc/proc_core.c/.h` | yes | The process table: 63 slots, PIDs from 1, never reused within a boot; alive, zombie, reaped; kill requests (`test_proc`) |
| `kernel/proc/userimg.c/.h` | yes | The built-in image table and its checks (`test_userimg`) |
| `kernel/proc/userentry.h` | yes | The IRETQ frame for entering ring 3, built and checked (`test_userentry`) |
| `kernel/proc/faultop.h` | yes | The instruction bytes at a fault's RIP, compared with the expected opcode (`test_faultop`) |
| `kernel/proc/syscall_core.c/.h` | yes | System-call numbers, dispatch decision, argument rules, `write`'s line formatting, RFLAGS cleaning (`test_syscall`) |
| `kernel/proc/process.c/.h` | no | Load, start, kill, wait, return-to-user hook, fault containment |
| `kernel/proc/userenter.asm` | no | `enter_user`: the first `IRETQ` into ring 3 |
| `kernel/proc/syscall_entry.asm`, `syscall.c/.h` | no | The `SYSCALL` entry, the dispatcher and the calls |
| `kernel/proc/usertest.c/.h` | no | The user-mode boot self-test and diagnostics |
| `user/` | – | The built-in programs (see [development.md](development.md)) |

### CPU set-up for user mode

- **Segments:** user data `0x33` and user code `0x3B` (GDT entries 6 and 7, RPL 3); see *GDT and TSS*.
- **RSP0:** the TSS's RSP0 always holds the running thread's kernel stack top (set on every switch), so an interrupt, exception or system call from ring 3 lands on that thread's own stack.
- **IST2:** NMI and machine check get their own stack (a fault on the `SYSCALL` path, before the kernel stack is loaded, must not run on the program's stack).
- **SMEP and SMAP** (CR4 bits 20 and 21), when CPUID leaf 7 reports them: with SMEP the kernel can't execute a user page, with SMAP it can't read or write one unless RFLAGS.AC is set, which only `copy_from_user` does, around the copy itself. Every kernel entry (`isr_common`, `syscall_entry`) runs `clac` first when SMAP is on. Without them (QEMU's default CPU, and the VirtualBox VM) the log says `NOT APPLICABLE (not supported by this CPU)`. `test=smep` and `test=smap` prove that the CPU enforces them (see *Diagnostics* below).
- **CR0.EM = 1:** x87, MMX and SSE instructions raise #NM or #UD. The kernel uses none (`-mgeneral-regs-only`), and no FPU state is saved between threads yet, so a program may not use them either: a program that tries is ended.
- **The freeze:** once the kernel half is complete, `paging_freeze_kernel_half()` records the PML4 slots in use (256, 507, 508, 509, 510, 511) and from then on `vmm_core` refuses to create a new kernel-half PML4 entry; `paging_map` panics if asked to. Every process's PML4 holds a **copy** of entries 256–511, so a slot added later would be missing from the processes that already exist; the freeze makes that impossible instead of merely unlikely (`test=freezeviolation` proves the panic). New mappings inside the existing slots (heap growth, thread stacks) are fine: the tables below the PML4 are shared.

### Address spaces

- **One PML4 per process.** `uspace_create` takes a frame, copies entries 256–511 from the kernel's PML4 (every kernel mapping is shared) and points entry 510, the recursive slot, at the new PML4 itself, so the recursive mapping shows the process's own tables.
- **Built and torn down by the process's own thread, on its own CR3.** The lower half is edited only through the recursive mapping, while the address space is loaded: a switch away and back reloads it, so building needs no preemption guard. `uspace_destroy` gives back every user frame and lower-half table bottom-up, returns the thread to the kernel's PML4, then frees the PML4 frame. A process's address space is never edited by another thread.
- **Every frame is filled before it is mapped**, through the physical-access window (copied from the image, or zeroed): a frame never shows a previous owner's data.
- **Rules for the lower half (`uvm_core`):** user pages only in `[0x400000, 0x7FFFFFFFF000)`; 4 KiB pages; every lower-half entry, at every level, has PTE_USER (and nothing in the upper half does: the kernel's `vmm_core` refuses user pages); only PTE_WRITE and PTE_NX may be requested; with NX in use **a page is never both writable and executable** (W^X). Without NX every user page is executable (a documented limitation); code pages are still never writable.

**User layout** (`vm_layout.h`):

| Range | Contents | Access |
|---|---|---|
| `0x0`–`0x3FFFFF` | nothing (NULL and small offsets from it always fault) | – |
| `0x400000` (`VM_USER_TEXT`) | the program's code and read-only data | read + execute |
| `0x500000` (`VM_USER_DATA`) | its data, then zeroed bss | read + write, no-execute |
| `0x7FFFFFFF7000`–`0x7FFFFFFFEFFF` | the 32 KiB stack, ending at `VM_USER_TOP` = `0x7FFFFFFFF000`; nothing mapped below it | read + write, no-execute |
| `0x7FFFFFFFF000` | the last canonical page below the hole: never mapped | – |

### Entering ring 3

`process_start(name, arg)` takes a process-table slot and creates the process's thread. That thread creates the address space, enters it, loads the image (`process_load`: code, data + bss, stack) and calls `enter_user`, which builds an `IRETQ` frame (SS `0x33`, RSP = the stack top, RFLAGS with IF set and IOPL 0, CS `0x3B`, RIP = the image's entry point; checked by `userentry.h`) and executes `IRETQ` with RDI = `arg`. The program's `crt0` calls `main(arg)` and passes its return value to `exit`. **Since 1.0** a program starts with the System V layout instead (see *Program start-up* under *Filesystem*): RDI is 0, and `crt0` calls `main(argc, argv, envp)` from the initial stack.

### System calls

**Entry:** `SYSCALL` (enabled by EFER.SCE; LSTAR = `syscall_entry`; SFMASK clears TF, DF, IF, IOPL, NT and AC) arrives in ring 0 with RSP still the program's. `syscall_entry` saves it in one word (one CPU, interrupts off), loads the thread's kernel stack top from the TSS, and builds **the same frame as an interrupt from ring 3** (SS `0x33`, the user RSP, RFLAGS from R11, CS `0x3B`, RIP from RCX, error code 0, "vector" 256, then the general registers). `syscall_dispatch` enables interrupts, runs the call, sets RAX, cleans RFLAGS (the arithmetic flags, TF, DF, AC and ID kept; IOPL, NT, RF, VM, VIF and VIP cleared; IF set), sets RCX and R11 as `SYSRET` would leave them, and runs the same return-to-user hook as an interrupt. **The return is `IRETQ`, never `SYSRET`**: one return path for every kernel exit to ring 3, and none of `SYSRET`'s non-canonical-RIP pitfalls.

**ABI:** the Linux x86-64 conventions, for the subset below, so that Linux programs can be ported later. Number in RAX, arguments in RDI, RSI, RDX, R10, R8, R9, result in RAX, errors as `-errno`; RCX and R11 are not preserved, every other register is (`sysregs` checks it). Madire's own table: the numbers and meanings come from the documented Linux interface; no Linux header is used.

| Number | Call | Behaviour |
|---|---|---|
| 1 | `write(fd, buf, count)` | fd 1 or 2 (else `-EBADF`); at most 4096 bytes per call (a short count beyond); the whole buffer is checked before any of it is used (`-EFAULT`, nothing written); the text goes to the **serial log and `dmesg`** as lines `[pid N] …` (and, since 0.11, to the screen for the foreground program, see *Program output*), split at each `\n` and after 100 characters, with every byte outside `0x20`–`0x7E` shown as `?` (a program can't send control sequences or forge a kernel log line) |
| 24 | `sched_yield()` | gives up the CPU; 0 |
| 35 | `nanosleep(req, rem)` | rounded up to whole timer ticks (0 → a yield); `-EINVAL` for `tv_sec < 0` or `tv_nsec` > 999999999, `-EFAULT` for a bad `req`; `rem` is never written (there are no signals; since 0.11 a kill or Ctrl+C wakes the sleeper at once, and the process then ends on its way out) |
| 39 | `getpid()` | the process ID |
| 60 | `exit(status)` | ends the process; its status is `status & 0xFF` |
| 231 | `exit_group(status)` | the same (one thread per process) |
| anything else | – | `-ENOSYS` (38). The number is compared as the full 64-bit RAX: the x32 bit `0x40000000`, values of 2^32 and above, and −1 are all unknown. `0x10000000`–`0x1000FFFF` is reserved for Madire's own calls; none exists yet |

errno values: `EBADF` 9, `EFAULT` 14, `EINVAL` 22, `ENOSYS` 38.

**Since 1.0** there are 27 system calls: the six above and 21 new file calls, with `write` changed (`read` 0, `open` 2, `close` 3, `stat` 4, `fstat` 5, `lstat` 6, `lseek` 8, `dup` 32, `dup2` 33, `ftruncate` 77, `getcwd` 79, `chdir` 80, `rename` 82, `mkdir` 83, `rmdir` 84, `unlink` 87, `getdents64` 217, `openat` 257, `mkdirat` 258, `newfstatat` 262, `unlinkat` 263), listed with their errno cases in [plans/1.0.md](plans/1.0.md) (B1; its heading says 24, its table has 22 rows: the 21 new calls and `write`) and described under *Filesystem* below. `write` now goes through the descriptor table: fds 1 and 2 keep the console path above (at most 4096 bytes per call, a short count), regular files take the full count. Every other number still returns `-ENOSYS`.

### User memory (`copy_from_user`)

A pointer from a program is never dereferenced directly. `copy_from_user(dst, src, len)` first checks the whole range against the address space loaded in CR3 (every page present and user, inside the user range, no overflow) and copies only if it passes, with RFLAGS.AC set just around the copy when SMAP is on; `user_readable` does the check alone, so `write` can refuse a bad buffer before using any part of it. A range that fails is never touched, so the copy can't fault in the kernel. **Check, then copy:** this is safe in 0.10 because nothing can change a process's mapping between the two steps (one CPU, one thread per process, no system call that unmaps memory). A binding rule (in [AGENTS.md](../AGENTS.md)) requires that the first milestone adding memory-unmapping system calls or threads inside a process makes the check and the copy atomic, or copies through the physical-access window, with a test that changes the mapping between check and copy.

### Processes

- **A process is one thread** running one image in ring 3, in its own address space. The process table (`proc_core`) is static: 63 slots (thread slots 1–63; thread 0 is the kernel), PIDs counting up from 1, never reused within a boot. A slot is `ALIVE`, then `ZOMBIE` (only the result is kept), then reaped by `process_wait`, which joins the thread and returns the result: exited (code = status & 0xFF), killed (code 0), or ended by a fault (code = the vector).
- **A kill is only requested** (`process_kill`). The process ends itself at its next return to ring 3 (`process_return_to_user`, at the end of every interrupt or system call that came from ring 3), or before it first enters ring 3. So its address space is always torn down by its own thread, never while another thread might be using it. A program that never makes a system call is still killed within one timer tick of being scheduled.
- **Teardown** is exact: every user frame, lower-half table, the PML4, the thread's stack slot and the table slot come back; the diagnostics check free pages, page tables, stack slots, threads and table slots against their values before.

### Fault containment

An exception raised by a process's code in ring 3 ends **that process only** (`process_fault`): its result is "fault" with the vector as code, one line goes to the serial log and `dmesg` (`Process N 'name' ended by CPU exception 14 (#PF Page Fault) at RIP 0x…: address 0x…, not present, read, user mode; the kernel continues`), and its thread tears down its address space and exits as for a kill. The instruction bytes at RIP are read through `copy_from_user` and kept with the fault, so the tests can prove **which instruction** faulted (opcode evidence, see [testing.md](testing.md)). Not contained: NMI, double fault and machine check (not the program's doing), and every exception in ring 0, which still ends on the crash screen, also when it happens while a process's thread runs kernel code. Contained, among others: page faults (NULL, kernel addresses, writing code, executing data, running off the stack), #UD, #GP (privileged instructions, `int n` to any gate, `sti`, `cli`), #NM and #UD for x87, MMX and SSE.

### Built-in programs

The programs in `user/prog/` are linked with `user/crt0.asm` at fixed addresses (`user/link.ld`: `.text` at `0x400000`, `.data`/`.bss` at `0x500000`), turned into raw blobs and a table of images (`scripts/user-images.sh`, which also refuses any other loaded section, a wrong address, an entry point outside the code, or x87/MMX/SSE registers in any program but `fpu`) and linked into the kernel's read-only data. The kernel still checks every table entry (`userimg_check`) before using it, as it will check ELF files in 0.11. 19 programs: `badptr`, `enosys`, `exitcode`, `fpu`, `getpid`, `hello`, `int80`, `isolate`, `kread`, `kwrite`, `nullptr`, `privileged`, `sleep`, `spin`, `stackover`, `sysregs`, `ud2`, `wx`, `yield`.

### User-mode self-test (every boot)

After the scheduler self-test, with paging on: `hello` (one line through `write`, status 0), `exitcode` (`exit(42)`) and `nullptr` (reads address 0) run as processes 1–3, one after another. Each result must be exact (status 0, status 42, ended by #PF at address 0 with the instruction `48 8b 04 25`), and the three address spaces must be torn down with free pages, tables, stack slots, threads and table slots exactly restored. A failure is fatal (`User-mode self-test failed (details on the serial log).`). It is **deterministic**: it checks only results, never timing (no tick counts, no assumptions about preemption), so tick bursts in VirtualBox can't make it fail on a correct kernel.

### Diagnostics (`test=…`)

| `test=` | Boot-menu position | Proves |
|---|---|---|
| `rsp0` | – | after every yield and preemption, RSP0 is the running thread's own stack top (4 threads, 4 distinct values, 0 mismatches) |
| `clac` | – | with RFLAGS.AC set, interrupts are taken: with SMAP on every handler sees AC=0 and `clac` runs; without SMAP `clac` never runs (no #UD) |
| `gpflimit` | – | crash test: selector `0x40`, past the 8-entry GDT: #GP(0x40) |
| `freezeviolation` | – | crash test: a new kernel-half PML4 entry after the freeze panics, naming the address and slot |
| `uaspace` | – | heap growth under a process CR3 seen under the kernel's; 500 address spaces built, entered, checked through the recursive mapping and torn down by two threads switched in the middle of builds and teardowns; free pages exactly restored |
| `userspin` | 16 | the first program in ring 3: every timer interrupt taken there is checked (CS `0x3B`, SS `0x33`, RIP in the program, frame on RSP0); preempted from ring 3 and resumed there |
| `userkill` | 17 | 60 processes started and killed (40 after reaching ring 3, 20 before), another process running meanwhile; everything restored; longest turn at most 6 ticks |
| `userfault` | 18 | a read of address 0, `ud2`, running past the stack, writing its own code, executing its own data: each ends alone with its exception and the expected instruction bytes, while a spin process keeps running |
| `userpriv` | 19 | 9 privileged instructions (`cli`, `hlt`, `out`, `in`, `mov` from CR3, `lgdt`, `wrmsr`, `rdmsr`, `invlpg`: #GP), `int3`, `int 0x80` and `int 0x20` (#GP with the gate in the error code), x87 `fld1` (#NM), MMX `pxor` and SSE `xorps` (#UD) |
| `userkmem` | 20 | `sti`, `int 0x0e`, then reads and writes of kernel text, the heap and the PML4 (through the recursive slot): each a user-mode page fault at that address; a checksum of kernel text, read-only data, the kernel PML4 and the heap's first header unchanged |
| `usersys` | 21 | exit statuses (42, 43, 263 & 0xFF = 7, 44 from `main`), `getpid`, 100 yields, 1028 unknown numbers → `-ENOSYS`, registers and RFLAGS across a call; exact call counts |
| `userio` | 22 | `write` (a line; control characters and a fake kernel line shown as `?`; 5000 bytes, 4096 taken), `nanosleep` (100 ms = 10 ticks; argument errors), every bad pointer and descriptor refused with nothing written, two processes at the same virtual addresses isolated |
| `userpreempt` | 23 | five spin processes (pure loops, `getpid`, `sched_yield`, `nanosleep`) and a kernel thread allocating frames: each user process's longest turn at most 6 ticks |
| `userchurn` | 24 | 500 `hello` and 200 `nullptr` processes one after another, then 10 batches of 30 at once: 1000 address spaces, everything exactly restored |
| `smep` | 25 | crash test: the kernel calls a present, executable user page holding `ret`: with SMEP, #PF `0x11` at `0x400000` and `Cause: SMEP violation …`; without SMEP `NOT APPLICABLE (not supported by this CPU)` and a normal boot |
| `smap` | 26 | crash test: with AC clear the kernel reads a present user page: with SMAP, #PF `0x01` at `0x500000` and `Cause: SMAP violation …`; without SMAP `NOT APPLICABLE` and a normal boot |

`smep` and `smap` panic if the CPU ever allowed the access, so they can't pass by accident.

**Known limits (0.10):** built-in programs only (ELF programs, `run`, `kill` and `ps` with PIDs in 0.11); one thread per process; no signals, `fork` or `exec`; at most 63 processes; a fixed 32 KiB user stack and at most 64 KiB of code and 64 KiB of data per program; no x87/MMX/SSE in programs (no FPU state is saved); `write` reaches the serial log and `dmesg` only; without NX, user data is executable; check-then-copy is safe only while nothing can unmap user memory (binding rule above); the `SMEP`/`SMAP` crash path is proven in QEMU only, because the VirtualBox VM doesn't offer them. (0.11 removed the first and the `write` limit for the foreground program.)

## Programs and the console [built: 0.11]

0.11 runs **ELF programs delivered as boot modules**, started from the console with `run`, listed by `ps`, ended by `kill` or Ctrl+C, and shows a foreground program's output on the screen.

| Module | Pure? | Responsibility |
|---|---|---|
| `kernel/proc/elf_core.c/.h` | yes | The ELF64 checks and the program's segment plan (`test_elf`, 158 checks; `tests/elfcheck.c` runs the same checks on the host) |
| `kernel/proc/progmod_core.c/.h` | yes | Program-module names and the table of kept programs (at most 8) (`test_progmod`) |
| `kernel/proc/progmod.c/.h` | no | At boot: registers each boot module that isn't a test module, checks it, logs one line per decision |
| `kernel/proc/loadplan.c/.h` | yes | A load plan (pages, protections, bytes to copy, entry point) from a built-in image or a checked ELF file (`test_loadplan`) |
| `kernel/proc/process.c` | no | `process_load_plan` (the one loading path), `process_start_program`, the early wake on kill |
| `kernel/console/outq.c/.h` | yes | The 8 KiB output queue for the foreground program (`test_outq`) |
| `kernel/console/console.c`, `kernel/shell/shell.c` | glue / pure | `run`, `run -b`, `kill`, `ps` with processes, Ctrl+C, the drain (`test_shell_run011`, `test_shell_kill011`) |

### The ELF loader and its rules

A program is accepted only if every rule holds (`elf_check`); anything else is refused with a named reason ("not an ELF file", "segment is writable and executable", …):

- ELF64, little-endian, `ET_EXEC` (static; no dynamic linking, no PIE), machine x86-64, version 1, a consistent header; at most 16 program headers.
- Program-header types only from an allowlist: `PT_LOAD`, `PT_GNU_STACK` (not executable), `PT_NOTE`, `PT_GNU_PROPERTY`, `PT_NULL`.
- 1 to 4 `PT_LOAD` segments, in ascending order, inside `[0x400000, 0x40000000)`, page-aligned (`p_align` 0x1000, offset and address congruent), never two segments in one page, never writable and executable at once (W^X).
- The entry point inside the executable bytes of a segment's file data.
- At most 1 MiB of file and 1 MiB of memory.

The file is checked **at boot** (when the module is registered) and **again at load**, by the process's own thread: the boot check isn't trusted alone. A file refused at load ends its process with "load failed" before it has an address space. Malformed files are tested with 30 generated fixtures (`tests/elf-fixtures.py`).

### Program modules

The default boot entry loads the programs as Multiboot modules: since 0.13 `module_path: boot():/boot/prog/<name>.elf` with `module_string: <name>` (Limine passes only the string; GRUB's `module /boot/prog/<name>.elf <name>` before). A module's name is the second word of its string if there are two, otherwise its one word's last part without `.elf`; an empty string is refused; names are `[a-z0-9_]{1,15}`, duplicates are refused. At most 8 program modules are kept; each decision is one line on the serial log and in `dmesg`, never on the screen (`Program module 3 'hello': 5176 bytes, ELF checked: 2 segments, 3 pages, entry 0x400000`). The default entry loads 7: `hello`, `spin`, `exitcode`, `nullptr`, `sleep`, `getpid`, `lines`. Module memory is boot data (below 4 GiB, reserved, reached through the physical view); it is **never mapped into a process**. **Limit:** the protected `reserve.c` holds 32 ranges, and each module takes 2, so 13 modules fill it and a 14th stops the boot.

### One loading path

Built-in images and ELF files are both turned into a **load plan**, and `process_load_plan` is the only code that maps a program: every page is a **fresh frame**, filled through the physical-access window from the plan's bytes (never a page of the module), then mapped with the plan's protections; the stack is added as before. `test=elfrun` proves it: every module program runs, the built-in images still run, two copies of `isolate` see only their own data, and no frame inside a module is ever mapped (`in_modules` stays 0).

### `run`, `run -b`, `ps`, `kill` and Ctrl+C

- **`run <name> [n]`** starts a kept program module with RDI = `n` (0 to 4294967295) **in the foreground**: the console shows no prompt and ignores keys (except Ctrl+C) until it ends, then prints its end line: `[process 4 'hello' exited, status 0]`, `[process 5 'spin' killed]` or `[process 6 'nullptr' ended by #PF at 0x0000000000000000]` (the address is CR2 for a page fault, otherwise RIP). A foreground program is started with preemption off, so it is the foreground program before its first `write`.
- **`run -b <name> [n]`** starts it **in the background** (`[process 7 'spin' started in the background]`); its output and its end line go to the serial log and `dmesg` only, never the screen. Thread 0 collects ended background processes.
- **`ps`** shows the thread table exactly as before, then the processes: `PID  STATE    TID  NAME` (running or ended) and a count.
- **`kill <pid>`** asks first (`End process 6 'spin'? Type 'yes' to confirm:` at the `yes/no>` prompt); only exactly "yes" ends it (the console then waits for it and shows its end line), anything else prints `Kill cancelled.`. PID 0, unknown and already-ended processes are refused.
- **Ctrl+C** (Ctrl held, `c`) ends the foreground program; it is logged only as `console: Ctrl+C: kill requested for process N` (no key is logged; `lineedit.c` is unchanged).
- **Early wake (Q7):** a kill wakes a process asleep in `nanosleep` at once (`sched_wake`, pure, `test_wake011`); it then ends when its system call returns. Ctrl+C on a sleeping program brings the prompt back within 2 ticks (0 measured).

### Program output: the queue and thread 0's drain

`write` from the **foreground** program copies the bytes (at most 4096, through a buffer on the thread's kernel stack), shows every byte outside `0x20`–`0x7E` except newline as `?`, and appends them to an **8 KiB queue** (`outq`, every operation with preemption off). **Only thread 0 draws them**: `console_poll`, on every pass of the idle loop, drains the queue to the screen, wrapping at 79 columns; output that scrolls off goes into the scrollback like any other line. The serial log and `dmesg` keep exactly the `[pid N] …` lines they had before, so there is **no doubled serial copy**. Output from background programs never reaches the queue.

**Back-pressure (Q8):** when the queue is full the writer **yields** until thread 0 has drained some of it (one line `console: process N waiting for output queue` per process), and a pending kill ends the wait at once with a short write, so Ctrl+C always works on a program that floods the screen. The console stays responsive because thread 0 never waits for a program. The end line is printed only after the queue is empty. Proven by the flood test (`tests/user/flood.c`, a test-only program that writes 4 KiB blocks forever).

## Device diagnostics (`kernel/devtest.c`) [built: 0.4]

| `test=` | Boot-menu entry | Proves | Result |
|---|---|---|---|
| `timer` | Timer test: measure against RTC | IRQ0 rate matches an independent clock | Counts ticks across 3 RTC second boundaries (busy-polling the RTC for precise edges). `PASS` if 270–330 (±10 %); the exact count is shown. |
| `keyboard` | Keyboard test: show key codes | Decoding of every key, extended codes, modifiers | Shows each event (scancode, key, character, flags) in the panel area and on serial. Never returns; reboot to exit. |
| `kbdflood` | (QEMU only) | Overflow is safe and counted | Stops reading for 3 s. At the end of the window it takes the queue length and the drop count, then drains exactly that many. Events arriving later are handled by the idle loop. |
| `irqunexpected` | (QEMU only) | Unexpected IRQs are survived | `int 34` (IRQ2's vector, no handler) must be counted and acknowledged, and must not panic |

## Drivers [built: minimal]

| Driver | File | Status |
|---|---|---|
| VGA text mode (80×25) | `drivers/vga/vga_text.c` | blink off (all 16 background colours usable); direct cell writes; palette programming (attribute controller + DAC); hardware cursor off at start-up, switched on and moved by the console (0.5). Scrolling is done by the console's own grid, not the driver. Since 1.2 it keeps a shadow of the cell grid and, while the framebuffer console is active, forwards every change to it (`fbcon`) |
| Serial COM1 (38400 8N1, polled) | `drivers/serial/serial.c` | debug output and automated tests |
| PIT timer | `drivers/pit/pit.c` | channel 0, 100 Hz, IRQ0 (0.4) |
| i8042 controller (1.2) | `drivers/ps2/i8042.c` | polled access shared by the PS/2 drivers (pure, unit-tested on a fake bus); every wait bounded by 10 ticks once the timer is verified and interrupts are on, and always by 1,000,000 status reads; the aux-owner flag: until the mouse owns port 2, IRQ1 reads and drops its bytes, as before 1.2 |
| PS/2 keyboard | `drivers/keyboard/ps2kbd.c`, `scancode.c` | i8042 port 1, set 1, IRQ1, US layout (0.4); the lights through `ps2leds.c` (1.1); since 1.2 through the i8042 module, leaving port 2 bytes for IRQ12 |
| PS/2 mouse (1.2) | `drivers/mouse/ps2mouse.c`, the pure decoder `mouse_core.c` | i8042 port 2, the standard 3-byte packet, IRQ12 through the cascade IRQ2; only on framebuffer boots and `test=mouse`; IRQ12 reads one byte and queues it (bounded, a full queue counted), thread 0 decodes (see *Display*) |
| Framebuffer (1.2) | `kernel/display/` | the mode the boot loader set through the Multiboot 1 video request (see *Display*) |
| Storage, USB, network, audio | – | planned |
| EFI GOP display | – | planned (with UEFI and the Limine protocol) |

**Console:** `kernel/kprintf.c` has these output functions:

- `kputc`, `kputs`, `kprintf`: write to both drivers.
- `klogf`: writes to serial only, for diagnostics that shouldn't appear on screen.
- `ksnprintf`: formats into a buffer.

**Kernel log (0.9.1):** every character `kputc` and `klogf` send to the serial port is also copied into a 32 KiB ring buffer in `kprintf.c` (`klog_buffer()`, pure logic in `kernel/logbuf.c`), inside their existing preemption guard; `dmesg` shows it. Text sent to the serial port directly isn't in it: the boot screen's status lines (`bootscreen.c`, protected), the console's copy of each command's output and, since 0.12, the `uptime: N s` heartbeat (`kserialf`, serial only). Key events are in it only when key logging is on (since 0.9.2: the boot option `keylog` or a keyboard diagnostic), so a normal boot's log holds no typed keys. Because a boot-screen status line's newline goes to serial only, such a line can appear joined to the next one in the log (a documented gap; a fix through `kernel.c` and a log-only call in `kprintf.c` is proposed in [PROGRESS.md](PROGRESS.md)).

All of them share one formatter. `panicf` builds on it. Since 0.9 each `kputc`, `kputs`, `kprintf` and `klogf` call runs with preemption off, so lines from different threads never interleave (`ksnprintf` writes only to the caller's buffer and needs no guard). `kputc` also enforces the screen rule: if a thread other than 0 writes to the screen, it panics, naming the thread (the crash screen is exempt). Since 0.7 it also takes the `l` and `ll` length modifiers (`%llx`, `%lu`, …) for 64-bit values, and `%p` prints all 16 hex digits; it has its own unit test (`test_kprintf`).

## Display and branding [built: 0.2, layout updated 0.3, 0.4, 0.5 and 0.6; unchanged in 0.7, 0.8, 0.9 and 0.10]

The boot screen (`kernel/bootscreen.c`) is laid out in rows:

| Rows | Content |
|---|---|
| 0–11 | logo (unchanged since 0.2) |
| 12 | title and version on one row (0.6; still two lines on serial) |
| 13–22 | two columns. Left (columns 2–43): 10 start-up checks (GDT, IDT, interrupt controller, exception handling, memory, display, paging & kernel heap, timer, keyboard, console & shell). Right (from column 44): 6 memory figures, then **Uptime** and **Last key**, which the idle loop keeps up to date. |
| 23 | message line (Diagnostics results; since 0.8 also the boot-module result when a module was loaded) |
| 24 | "System ready." plus what happens next, e.g. "Press any key to open the console." |

The screen and the serial log are written separately. The screen shows only the status words, and text is clipped at the row end, never wrapped. The serial log gets one line per item, including the detail notes (`remapped, IRQs masked`, `int3 self-test`, the self-test details for memory, timer, keyboard and console), which is what the tests match against. The keyboard diagnostic reuses the panel rows as a 10-line event list, with `>` marking the newest line.

`Paging & kernel heap:` is one screen line for two checks: `OK`, or `FAILED (paging)` / `FAILED (heap)` naming the part that failed (paging first, since the heap needs it). The serial log keeps them as two lines, `Paging enabled:` and `Kernel heap:`, each with its own status and note.

Once the console starts it owns the whole screen (see *Console and shell*). The boot results stay in the serial log.

**The boot screen and threads (0.9):** `bootscreen.c` is unchanged and has no protection of its own. Once other threads can exist, every call goes through `BOOTSCREEN_SAFE()` in `kernel.c` (see *Kernel threads and scheduler*). The scheduler self-test adds no screen line: its result is on the serial log only, and a failure ends on the crash screen.

**Logo (`kernel/logo.c`):** a geometric M made of four rounded strokes. It's defined as geometry, not stored as an image:

1. Each stroke is a line segment plus a radius, in ⅛-pixel whole-number units.
2. For each of the 36×24 logo pixels, the pixel is lit if its centre lies within the radius of the segment. This uses whole-number maths only (64-bit multiplies, no division in the distance test, no FPU).
3. Strokes are drawn back to front. The up-strokes cover the down-strokes, which creates the folded-ribbon look.
4. Colour is one of six gradient steps, chosen by horizontal position within the stroke.
5. Output uses half-block cells: each character cell is `▀` (CP437 `0xDF`), with the foreground colour as the top pixel and the background colour as the bottom pixel. That gives 80×50 addressable pixels in text mode.
6. The six gradient colours are custom RGB values loaded into VGA palette slots 1, 5, 6, 8, 9 and 13, which the rest of the kernel doesn't use.

The same stroke data is drawn with smooth edges on the framebuffer since 1.2 (the splash, below; a copy of the strokes with an equality check, so `kernel/logo.c` is unchanged). `scripts/logo-preview.py` is the independent reference model used by the tests.

Since 1.2 the text boot screen above is what VGA text boots show (the Diagnostics entries, `-kernel` boots, any boot without a usable framebuffer), and what a framebuffer boot shows on Esc, with `verbose`, after a FAILED line or a panic.

## Display (framebuffer) [built: 1.2]

The design rules (colours, sizes in dp, scaling) are in the [Madire Design Guide](design/design-guide.md); the decisions are in [plans/1.2.md](plans/1.2.md).

| Module | Pure? | Responsibility |
|---|---|---|
| `kernel/display/mbfb.h`, `fbinfo_core.c` | yes | The Multiboot 1 framebuffer fields (flag bit 12; the colour fields at byte 112 of the information, as Limine 12.9.3 writes them, not at 110 as the specification's table gives) and the verdict: usable is type 1 (direct RGB) at 32 or 24 bpp with colours 16/8, 8/8, 0/8, from 800×600 to 4096×4096, a sane pitch and address; the slot plan |
| `kernel/display/display.c` | no | `display_probe` (the `Display:` line), the slot plan checked against usable RAM, slot 506 built by `paging_init`, `display_present`, the early crash screen's surface |
| `kernel/display/surface_core.c` | yes | Surfaces (the framebuffer, the back buffer, the kernel's buffers): fill and blit, every operation clipped, 4 or 3 bytes per pixel |
| `kernel/display/fbcon_core.c`, `fbcon.c`, `font.h` | core yes | The framebuffer console: the 80×25 cell grid drawn with Terminus (8×16, 10×20, 12×24 or 16×32, converted at build time by `scripts/make-font.py` from the pinned BDF files in `third_party/terminus/`), centred, black around it; the scale from the screen's height (below 900 → 100 %, below 1080 → 125 %, below 1440 → 150 %, otherwise 200 %, stepping down until the grid fits); the VGA palette's 6-bit DAC values widened to 8 bits; the cursor as VGA's underline |
| `kernel/display/wallpaper_core.c`, `splash.c` | core yes | The procedural wallpaper and the splash, integer fixed point (24.8) only, the same rules as `scripts/make-wallpaper.py`, which renders the boot menu's wallpaper and the tests' references |
| `kernel/display/pointer_core.c`, `pointer.c` | core yes | The pointer sprite (12×18 dp), its clamp to the screen and its save-under; thread 0's mouse polling |
| `drivers/mouse/mouse_core.c`, `ps2mouse.c` | core yes | The aux port's start and undo, the IRQ12 byte queue, the 3-byte packet decoder |

**The framebuffer.** The kernel's Multiboot header (flags `0x00010007`) asks for a linear framebuffer of 1024×768×32 (decision 2; VirtualBox's BIOS gives only 800×600×32 and 1024×768×32 exactly, QEMU every mode). Limine sets it for the default entry; `textmode: yes` keeps the Diagnostics entries in text mode, and QEMU's `-kernel` gives no framebuffer at all. `display_probe` reads the fields before `memory_init()` (they reach byte 117, past the 116 bytes `reserve.c` keeps) and logs one line, `Display: framebuffer 1024x768x32 at 0xe0000000, pitch 4096, RGB at bits 16/8/0`, or the reason the boot stays in VGA text. A usable framebuffer that overlaps usable RAM, or whose back buffer the free pages can't hold, is refused (one line, VGA text).

**Slot 506.** On a usable boot `paging_init` maps the framebuffer at `0xFFFFFD0000000000` and a **back buffer** of free-RAM frames, of the same size and format, at `0xFFFFFD0040000000`, each in its own page directory; a failed step undoes them all (`test=fbfail=N`). The slot exists only on those boots and is frozen with the kernel half (`Kernel half frozen: PML4 slots 256, 506, 507, …`); `tests/pagetables.py` models it. The framebuffer is mapped write-back; write-combining through the PAT is for real hardware later.

**Who draws.** Only thread 0 draws (decision 6), and the crash screen. Pictures are drawn on the back buffer and copied to the framebuffer: a whole screen (`display_present`) or the changed cells. A draw from another thread is refused and counted.

**The console on the framebuffer (`fbcon`).** `drivers/vga/vga_text.c` keeps its cell grid in a shadow; once `fbcon_start` has run it forwards every change (a cell, the whole grid, a palette slot, the cursor) to `fbcon`, which draws only the cells that changed. The shell, the scrollback and every console rule are unchanged; the grid is the same 80×25, so every check that reads cells reads the same text (`tests/qmp_screen.py --addr` reads the shadow from `madire.elf`'s symbol). **The crash screen** is drawn through the same grid; before `fbcon_start` (stage 10a, option A) `fbcon_crash_early` draws it straight on the framebuffer, through slot 506 or, before `paging_init`, the boot tables' view of a framebuffer below 4 GiB. Serial only: a panic before `display_probe` and `boot/boot.asm`'s halt message.

**The splash.** On a framebuffer boot without `verbose` and without a test option (other than the splash's own), `fbcon_start(true)` holds the console (the text boot screen is still written, to the shadow only) and the splash draws its first frame whole, a cut from the black hand-off screen: the wallpaper (a vertical gradient, a glow, three glowing curves), the logo's strokes, "MADIRE OS" and "Booting Madire OS" with three dots, one more per boot step and then every 400 ms. Its buffers are static (no heap). It closes on Esc (the text boot screen), on a FAILED status line or a panic; just before "System ready." it goes to its **ready state** ("Press any key to open the console"), and the key that closes it opens the console, as in text mode. Keys are handled by the idle loop, so they act from System ready on.

**The mouse.** Only on framebuffer boots and in `test=mouse` (decision 10). `mouse_init` runs after the keyboard's mask check, with IRQ1 masked: the aux port enabled and tested, the mouse's defaults, reporting on, the IRQ12 handler, port 2's ownership (from then on IRQ1 leaves port 2 bytes alone), the configuration with IRQ12 on (`0x45 -> 0x47` in VirtualBox), then IRQ12 and the cascade IRQ2 unmasked (`IRQ mask 0xeff8`, verified) and IRQ1 again. Any failure undoes the start (one line; the boot goes on without a mouse; `test=mousefail=N`). IRQ12 reads one byte and queues it; thread 0 decodes the packets in its idle loop and moves the pointer, which starts at the screen's centre, hidden until the first packet. **The pointer is drawn only with the test option `pointer` or in `test=mouse`** (the console has no use for it); it is drawn on the framebuffer only, over the console, with save-under, and hidden around every copy the console makes. With `mouselog` (off by default) or in `test=mouse` every packet and draw is logged on serial (never in `dmesg`).

**`display`** (MOCS v0.10) prints `Screen:  framebuffer 1024x768, 32 bits per pixel` and `Scale:   100 % (console: 80x25 cells of 8x16 pixels)`, or in text mode only `Screen:  VGA text 80x25`; read only.

**Not in 1.2:** the desktop (1.3, below), run-time mode changes, UEFI GOP, more than one screen, smooth fonts.

## Desktop [built: 1.3]

The design rules (window chrome, menus, the dialog, the taskbar, the contrast table) are in the [Madire Design Guide](design/design-guide.md) v0.2; the decisions are in [plans/1.3.md](plans/1.3.md). The desktop runs in the kernel, drawn by thread 0 (decision 1); the toolkit has no kernel dependency, so it can move to user space later.

| Module | Pure? | Responsibility |
|---|---|---|
| `kernel/display/tokens.h` | yes | Every colour token of the Design Guide's three tables (27), as `UI_*` defines; the 1.2 wallpaper and pointer constants take theirs from it |
| `kernel/display/coverage_core.c` | yes | Capsule coverage (the splash's rule), shared by the wallpaper, the icons and the logo |
| `kernel/display/ui_rect.c` | yes | Rectangles and the damage list (32 entries; full → its bounding rectangle); `ui_damage_merge_overlaps` joins two rectangles whose union is no larger than their sum (the drag damage, 7b) |
| `kernel/display/ui_draw.c`, `ui_font.c`, `ui_icon.c`, `icons.c` | yes | A canvas with a clip: fills, rounded rectangles and frames (integer quarter-circles), blending, a surface blitted through a rounded shape, text in Terminus regular and bold per scale, Madire's stroke icons drawn by coverage |
| `kernel/display/ui_widget.c` | yes | Label and button (normal, hover, pressed, focused with the focus ring) |
| `kernel/display/ui_window.c` | yes | The window frame (6 dp corners, the active or inactive edge, the 32 dp title bar, the close button) and the window manager: z-order, raise and focus on click, the drag by the title bar with capture (1:1, clamped above the taskbar), placement, close, key routing |
| `kernel/display/ui_about.c`, `ui_console.c` | yes | The About window's content; the Console window's client: the 80×25 grid at the screen's scale, clipped to the window's inner rounded shape |
| `kernel/display/ui_menu.c`, `ui_dialog.c`, `ui_menus.c` | yes | The M menu and the desktop menu (layout, placement, hit testing, the selected row's fill, bar and focus ring); the Restart dialog; what the pointer and the keys do to them before the window manager (the Super key toggles the M menu from anywhere and never reaches a window; an open dialog keeps every key) |
| `kernel/display/compositor.c` | yes | The damaged rectangles composed layer by layer from the bottom up (the background, the windows, the taskbar, the overlay), then one present step |
| `kernel/display/desktop_core.c`, `desktop.c` | core yes | The desktop: the plan of slot 506's third area under the quarter share (the cache, the Console surface, the About surface, each mapped only if it still fits), the taskbar with the M button and the clock, the windows and menus, the `desktoplog` lines, Restart through `kernel/arch/x86/reset.c` |
| `kernel/rtc_time.c` | yes | The clock's text (`HH:MM`, or `--:--`) from `cmos_rtc_read()` |
| `kernel/console/conskeys.c` | yes | The console keys Ctrl+L, Ctrl+A/E/K/U/W on the public `struct lineedit` (`lineedit.c` unchanged) |

**When the desktop shows (decision 6, D2).** On `test=desktop…` boots, and on the default path: a framebuffer boot with no `test=` option whose splash is still showing at the idle loop's first pass. There the keys queued by then decide (D1): a first key press that is Esc keeps 1.2's path (the splash closes, the full-screen console follows); any other key starts the desktop, which then opens the Console window with it. `verbose`, a FAILED status line, every other `test=` boot and every boot without a framebuffer keep 1.2's full-screen console and log no `Desktop:` line. **The handover:** `splash_handover()` ends the splash without the text boot screen, and the desktop's first frame replaces the splash's ready state in one copy, the M at the same place and size.

**Who owns the back buffer (decision 2).** From the desktop's start the compositor owns it and is the only code that copies to the framebuffer, one damaged rectangle at a time, through the pointer's hide and show hooks (the pointer stays a save-under overlay on the framebuffer). The splash owned it until then. A panic takes the screen back to 1.2's full-screen crash screen, drawn on the framebuffer whatever the compositor was doing.

**Surfaces and fallbacks (decision 4, A1).** The background (the wallpaper with the M alone) is cached; each window draws into its own surface (retained surfaces, decision 3). What does not fit the quarter share is drawn without a buffer, with the same pixels: the background per damaged rectangle (`Desktop: background not cached …`), a window by painting the damaged part straight into the back buffer during composition (`Desktop: window Console drawn on exposure …`), never onto the framebuffer. `desktopnocache` and `desktopnosurface` force each path for the tests. **Files' surface (1.6a R4-2, the owner's option (a)):** planned after the Console's and before About's, screen-wide where the share has room (at 128 MiB up to 1920×1080, where About then draws on exposure), else at Files' own default size (Files drawn on exposure while larger, maximised for example). Files is painted into it in the screen's coordinates (`surface_view_at`), since its paint keeps rectangles in them: whole when it opens or its look or size changes, else only where Files damaged it (kept relative to the window); a move alone paints nothing (every pixel painted is relative to the window); partly off the screen's left or top edge it is drawn on exposure, and painted whole again when it is back. A full composition with Files open: 149 ms → 110 ms in WSL.

**The theme (1.6a S4b, R-21 to R-23).** Every colour comes from one run-time table (`ui_theme.c`, since S4a): the Dark palette (`tokens.h`, the default) or the Light one (`tokens_light.h`), with the few mixing amounts that differ between them (`ui_mixv`; [the Design Guide](design/design-guide.md), section 19). A change is only asked for (`desktop_theme_set`, by the Console's `theme` command and, since S4c-2, by Settings) and is made by the thread that draws, in `desktop_poll`, between two compositions, so that no frame mixes two themes: the table is set, the background cache and its frosted copy are drawn again in their own pages (nothing is mapped or freed), every window's surface is marked to be painted whole (the closed and minimised windows' too; the Text Viewer has none), and the whole screen is damaged. The apps' tile colours, the Console's 16 colours, the pointer and the splash are the same in both themes; a colour icon on a slate tile keeps Dark's tints (`ui_theme_on_slate`). The test option `theme=light` (with `test=desktop` only) starts in Light and is never saved.

**Madire Settings (1.6a S4c-2, R-24 to R-27).** `kernel/display/ui_settings.c` is the Settings window's own state, layout, drawing and input with no kernel call in it (built by the kernel, `build/desktopdump` and a unit suite): Home, Colours, Background, Desktop and About. It changes nothing itself: a click or key gives an action, which `desktop.c` carries out. The look (theme, accent, background, glass strength) is one request taken in `desktop_poll` between two compositions, as the theme's change is: the colour table is set (an accent replaces seven of its colours in each theme), the background cache is drawn again (the wallpaper, or one plain colour that follows the theme) with its frosted copy, and every window is painted whole. The Desktop page calls the desktop menu's own View functions (`files_app_view_do`), so the two always agree. The look is saved by `files_app.c` in the same way as the icon places (a `.new` file, read back, renamed), waits while a file action or an undo runs, and is read before the first frame, so a start never shows the defaults first. `kernel/settings/settings_core.c` is the file's strict parser and writer ([filesystem.md](filesystem.md), *Settings files*). Settings' window surface is the last of the four the desktop plans: where the share of memory is full, the window is painted on exposure.

**The frosted copy (1.6a R4-2, R-11 and R-15).** Translucent windows are mixed over a frosted copy of the wallpaper (`ui_frost.c`), not over the wallpaper itself: built at the desktop's start from the background cache (and again, in the same pages, at each theme change), kept at one cell per 4 dp (the rounded mean of its pixels), blurred by three 11-wide box passes, saturated to 140 %, and expanded back to pixels by bilinear mixing only for the spans a window blends (`struct ui_backdrop`, one line buffer). It lives in VM_FX after the effects' masks and scratch (51 pages at 1024×768, 61 at 1920×1080; `VM_FX_PAGES` is 96). Without the background cache windows are opaque; where the copy does not fit (or with the test option `glass=nomem`) it is off (`Desktop: frosted copy off …`) and windows see the plain wallpaper. One strength for every translucent surface, logged as `Desktop: glass Medium (184/256)`: Subtle 220, Medium 184 (the default), Strong 160; the test options `glass=subtle|strong|off` (test=desktop boots only) choose another, or opaque windows. `tests/desktop_ref.py`'s `Frost` gives the same pixels.

**The floating taskbar (1.6a R4-2c, R-12 and R-13).** `kernel/display/dock_core.c` (pure, no allocation) lays out the dock: the M, a separator and the tiles in a bar 58 dp high, 14 dp above the bottom, centred and as wide as its items; `desktop_layout` holds it (`struct dock` in `l.dock`, the M's cell and the clock box following it), and `desktop_layout_slots` fits as many tiles as the screen holds with room for the Large step's growth (2 pixels kept for rounding). The window manager owns the tiles (`ui_wm_set_dock`: fixed pins, the user's pins, then the windows without one) and tells the desktop which tile the pointer is over (`desktop_dock_hot`, or `desktop_dock_hot_slot` for the keyboard focus); the dock eases toward its target sizes over 14 ticks (instant on test boots) and returns the damage, the union of the bar's extents before and after. The work area for windows is `H - 72 dp`. The bar is drawn over the frosted copy at the glass strength (`dcore_glass_round`), else over what lies below at 0.88. The clock has two lines (`desktop_layout_clock2`: the time in the bold face, the date in the small face, or the time's face when there is none). `tests/desktop_ref.py`'s `Dock` and `WM.dock` give the same layout and pixels.

**The M panel and the App grid (1.6a R4-3, R-7 and R-16).** The M panel (`ui_menu.c`) is laid out from two tables: its sizes (`ui_mpanel_size_def`: Small, Medium, Large) and its styles (`ui_mpanel_style_def`: each a list of parts stacked down the panel with their heights in dp, the grid taking what is left; `ui_menu_panel_part` finds a part's rectangle). R4-3 has one style, Grid (search, heading, grid, dots, footer); R5's styles and options are new rows, and the drawing, hit-testing and keys work from the parts, never from fixed offsets. The App grid (`ui_appgrid.c`, pure: layout, hit-testing, search, the keys' moves, drawing) is its own compositor layer between the windows and the taskbar (`desk_appgrid_layer`), drawn over the frosted copy; `ui_menus.c` routes the pointer, the wheel and the keys to it while it is open (before the windows, after the dialog). Search covers app names only (`ui_menu_name_matches`, shared by both); its two queries live in one page of R4's state pages (`desk_state_start`; `Desktop: search on …`), and without that page (or with the test option `search=nomem`) search is off: no field, one `desktop: search off (no memory)` line. The test option `mpanel=small|large` (test boots only) chooses the panel's size until R5's Settings page does. The perf probe's `appgrid-open` times the grid opened and composed through the desktop's own hook. `tests/desktop_ref.py`'s panel and `agrid_*` functions give the same pixels and events.

**Child menus and the desktop's icon settings (1.6a D2, R-18).** A menu row whose action has a child (`ui_menu_child`) opens it beside its menu (`ui_menu_place_child`): any menu but the M panel can have them, one level deep; a new one is a new kind, its rows and its line in `ui_menu_child`, with its greyed and ticked rows from the caller (`child_bits`). `ui_menus.c` holds the rules (the pointer resting 200 ms on the row, a click, Right or Enter open it; Left or Esc close it alone) and logs each opening and closing; `ui_menus_poll` gives it the time. View's settings (the icons' size, Auto arrange, Align icons to grid, Show desktop icons) are a line of the places file, which is version 2 since D2 (version 1 is read, and written as version 2 by the next save); `ui_desklayout.c` (pure) has the placement rules: the grid of each size, free places that never overlap, Auto arrange's order and the sorts. `tests/desktop_ref.py` models the menus; the icons' cells are the kernel's logged ones, checked against literal values in part 11.

**The Console window (decision 5, C2).** `fbcon` draws the console's grid into the Console window's surface (or the compositor paints it from `vga_shadow`) and reports damage instead of copying to the framebuffer; the grid stays 80×25 at the screen's scale and `vga_shadow` holds the same cells, so every check that reads the grid reads the same text. Closing the window hides it; the session goes on. Until 1.5, any key with no window focused opened it (decision 7); since 1.6a S2, Ctrl+Alt+T opens it from anywhere (`desk_console_key`) and the key isn't typed.

**The clock (decision 11).** The idle loop reads the CMOS clock once a second and redraws the clock's box when the minute changes; 24-hour `HH:MM`, no time zone; no date until 1.6a R4-2c, which adds it as a second line (`26 Dec`; the floating taskbar above). Its string is logged only with `desktoplog` (the frame markers likewise on the default path).

**Not in 1.3:** windows for user programs, minimise, maximise, resizing, taskbar window buttons, several consoles, desktop icons, Files, Settings, Shut Down, the Calculator (skipped), the scroll wheel, smooth fonts, a user-space compositor. (Minimise, maximise, resizing, the taskbar's window buttons, desktop icons, Files, Shut down and the scroll wheel came in 1.5, below.)

## The desktop in 1.5: windows, Files, the Trash and the desktop's folders [built: 1.5]

The decisions are in [plans/1.5.md](plans/1.5.md) (C4 to C8 and notes (6) to (20)); the look is the [Design Guide](design/design-guide.md)'s. Everything runs on thread 0 with the desktop, as in 1.3; the pure parts are unit-tested on the host and drawn the same way by `tests/desktop_ref.py`.

| Module | Pure? | Responsibility |
|---|---|---|
| `kernel/display/ui_window.c` (extended) | yes | Minimise, maximise and restore, resizing by the edges and corners (the grab band), snapping to the left and right halves and to the top (maximise), the taskbar's window buttons in most-recently-focused order, Alt+Tab's ring, middle click closes, `ui_wm_unfocus` and `ui_wm_desk_right` (a right press on the desktop takes the focus from the windows) |
| `kernel/display/deskkeys_core.c` | yes | The window shortcuts and the Super key's rules (released alone opens the M panel; Alt+F4, Super+Up/Down/D/M/Shift+M/Pause/E) |
| `kernel/display/ui_textfield.c` | yes | The text field (its own 255-byte buffer, the line editor's keys, a selection) and the name rules |
| `kernel/display/ui_list.c` | yes | The list and grid views and the scroll bar |
| `kernel/display/ui_cicon.c`, `cicons.c` | yes | Madire's own full-colour icons from data tables (filled shapes and 2 dp strokes on a 1/8 dp grid, a filled-polygon rasteriser with coverage), at 16 and 48 dp |
| `kernel/display/pointer_core.c` (extended) | yes | The pointer set: resize (four), move, I-beam, hand, busy (8 frames from the timer), drag move, drag copy, not allowed; the arrow unchanged |
| `kernel/files/files_core.c` | yes | The folder model (sorting, hidden files, at most 1000 items), the navigation history (64), the path bar's parts, the protected folders (`files_protected`), rule SL (links never followed) |
| `kernel/files/trash_core.c` | yes | The FreeDesktop Trash: `.trashinfo` written and read with strict checks, names in `files/`, Restore's targets |
| `kernel/files/files_ops.c` | yes | The actions' rules: Cut, Copy, Paste, Move to Trash, Delete permanently, Empty Trash, Restore, drops and their targets (" 2" on a clash, a folder never into itself, the menus' greyed rows) |
| `kernel/files/pins_core.c` | yes | The M panel's and the taskbar's pins files: parsing and checks |
| `kernel/display/ui_files.c`, `ui_viewer.c` | yes | The Files window's picture and hit testing (sidebar with the This PC tree, command bar, path bar, list and grid, status line, info panel, questions); the Text Viewer's lines |
| `kernel/display/ui_deskicons.c`, `ui_deskdraw.c` | yes | The desktop's icons (from `/home/user/Desktop`, the Trash icon), their grid and selection, the desktop's dialog |
| `kernel/display/ui_textclip.c` | yes | The text clipboard (4 KiB) and Copy as path's text rules |
| `kernel/display/files_app.c` | no | Files and the desktop's file side: its memory (set aside when the desktop starts), the file calls through the VFS, **the one job engine** (one action and one question at a time, note (20)), chunked copies with the busy pointer, the drag list (up to 64 names), the Trash in Live and Disk mode, the pins files |
| `kernel/display/ui_menu.c`, `ui_menus.c` (extended) | yes | Right-click menus everywhere (a working menu or none, note (17)(a)), the M panel (640 dp, pages of tiles, Power... at the bottom right), the taskbar's menus |

**Input routing.** `desktop.c` gives a key to the open menu or dialog first, then the desktop's shortcuts (`deskkeys_core`), then the focused window (Files, the Text Viewer, the Console window); the desktop's own keys act only when no window has the focus. The wheel goes to the M panel's pages, Files' views or the Console window's scrollback (`console_wheel`, 3 lines a notch).

**One action at a time (note (20)).** A drop, the start of a desktop drag, the desktop's actions and Files' Paste, Delete, Empty Trash and Restore are refused while an action runs or a question waits, with a message (never silently); closing Files cancels its own waiting question.

**Undo and redo (1.6a S3).** `kernel/files/undo_core.c` (pure) keeps one history for Files and the desktop, at most 32 undo records, in 16 pages of its own (`VM_UNDO_BASE`, in memory only): moves, renames, new items, Move to Trash and, since D1, moves of desktop icons. Each item carries its identity (its kind, filesystem, node number and, on ext2, the inode's generation), and an undo acts only on an item that is still the same one and whose old place is free; any other is skipped and named. `files_app.c` carries it out: moves as job-engine actions, the rest in one hold of the VFS lock. A move between filesystems, and its undo, copies under a hidden name, checks that nothing changed, and only then deletes the original ([plans/1.6.md](plans/1.6.md), C3).

**The desktop's saved files (1.6a D1, S4c-2 and S5-1).** `desktop-layout` and `settings` are saved by `files_app.c` in one way: written whole to `<name>.new`, read back, then renamed over the old file by `fa_replace`, which looks at both files once more in the same hold of the lock (still the file that was judged, closed in every program, the bytes Madire wrote). Saves wait while an action runs, and `files_app_end` makes them at Shut down and Restart within a fixed time. What is never written over, and the copies of a damaged file, are in [filesystem.md](filesystem.md), section 3.

**Not in 1.5 (undo, Settings and Light mode came in 1.6a):** windows for user programs, several Files windows, undo, a queue of actions, dragging out of the Trash, desktop shortcuts, Settings and Light mode (v1.6; [roadmap.md](roadmap.md#after-15-the-owners-order)).

## Power [built: 1.5]

`kernel/power/` (plan C3): the M panel's **Power...** dialog (Shut down, Restart, Cancel) and `poweroff` take one path (`power.c`): in Disk mode `/home` is saved first, then the ACPI tables are read only then (never at boot) through the physical-access window and checked by the pure `acpi_core.c` (RSDP, the RSDT or XSDT, the FADT, the DSDT's `_S5` package, with no AML interpreter); `acpi.c` writes SLP_TYP and SLP_EN to PM1a_CNT (and PM1b_CNT if present), after ACPI_ENABLE through SMI_CMD when SCI_EN is clear, using `outw`/`inw` (added to the protected `io.h`). When the tables are missing or odd, or the computer does not power off, the screen says `It is now safe to turn off the computer.` with the reason. Restart is 0.9.1's `reset.c`.

## Hardware Abstraction Layer [planned]

This will be the only layer that touches port I/O, MMIO and CPU-specific instructions. Today, `kernel/arch/x86/` plays that role for the CPU, and the drivers include `io.h` directly. Keeping CPU-specific code under `kernel/arch/` also leaves room for other CPU families later (phones, likely ARM64, come after computers and laptops).

## Security [planned]

Users, permissions, application permissions, and a secure boot/update chain: the planned Madire Security Platform (listed in [PROGRESS.md](PROGRESS.md)). These build on process isolation, which exists since 0.10. The kernel already protects itself in small ways: page 0 unmapped, code read-only, data no-execute (0.7), stack guard pages (0.7), an empty lower half and no writable alias of kernel code in the physical view (0.8), and an unmapped 16 KiB guard below every kernel thread's stack (0.9). Since 0.10: programs run in ring 3 in separate address spaces, never see a kernel page (no user bit in the upper half), can't run privileged instructions or call interrupt gates, get W^X user pages (with NX), reach the kernel only through six checked system calls, and end alone when they fault; the kernel can't execute user pages (SMEP) or touch them outside `copy_from_user` (SMAP) when the CPU supports it, and the kernel half of every address space is frozen at boot.

## Filesystem [built: 1.0]

1.0 adds a **virtual filesystem (VFS) layer** with one filesystem behind it, a **RAM filesystem**, mounted at `/`, and the **Live mode**: booted from the ISO, every file lives in memory and nothing is saved. Programs reach it through Linux x86-64 system calls; the console reaches it through the file commands (`pwd`, `cd`, `ls`, `mkdir`, `rmdir`, `touch`, `stat`, `cat`, `rm`, `cp`, `mv`, `df`, `du` and the redirections `>` and `>>`; see [commands.md](commands.md)). The design and its decisions are in [plans/1.0.md](plans/1.0.md); the changes made during the milestone are in [PROGRESS.md](PROGRESS.md).

| Module | Pure? | Responsibility |
|---|---|---|
| `kernel/fs/path_core.c/.h` | yes | Splitting paths, `.` and `..`, the limits (NAME_MAX 255, PATH_MAX 4096) (`test_path`) |
| `kernel/fs/vfs_core.c/.h` | yes | Nodes (`struct vnode`), lookup from a start folder, the operations and their errno decisions, behind an ops table per filesystem (`test_vfs`) |
| `kernel/fs/ramfs_core.c/.h` | yes | The RAM filesystem's nodes, folder entries and the page index of each file (`test_ramfs`) |
| `kernel/fs/fspage.c/.h` | no | File data in 4 KiB page-allocator frames, reached through the physical-access window; the data budget (`test_fspage` for its pure part) |
| `kernel/fs/vfs.c/.h` | no | The kernel glue, the clock for times, the Live log line and the boot self-test |
| `kernel/fs/fsys_core.c/.h`, `fsys.c/.h` | core pure | The file and folder system calls: argument rules, `struct stat` and `linux_dirent64` layouts, the `*at` forms (`test_syscall_fs`, `test_syscall_dir`) |
| `kernel/proc/fdtable_core.c/.h`, `fd.c/.h` | core pure | Descriptor tables, the open-file table, the busy marks, the chunk loop's arithmetic (`test_fdtable`) |
| `kernel/proc/klock_core.c/.h`, `klock.c/.h` | core pure | The VFS lock: a FIFO ticket lock and its self-checks (`test_klock`) |
| `kernel/memory/usercopy_core.c`, `usercopy.c/.h` | core pure | 1.0 adds `copy_to_user` and `user_writable` next to `copy_from_user` (`test_usercopy_out`) |
| `kernel/fs/fstest.c`, `fsiotest.c`, `dirtest.c`, `kernel/proc/fdtest.c`, `starttest.c` | no | The storage diagnostics (`test=fslimits`, `fsfill`, `klock`, `fdkill`, `fsunlink`, `dirops`, …), QEMU boot options only |

### Nodes, descriptors and paths

- **Nodes:** a file or a folder, with its node number, size, times, mode, link count, an open count and its parent. A node is freed when it has no name left **and** no open file refers to it (Linux's unlink-while-open): an unlinked file stays readable through its open descriptors until the last close.
- **Descriptors:** 16 per process (`EMFILE`), 256 open files system-wide (`ENFILE`). An open file (offset, flags, node, reference count) is shared by `dup` and `dup2`. Every process starts with fd 0 (console, read-only; reads return 0), 1 and 2 (console, write-only: today's `write` path). `open` and `dup` return the lowest free number. Teardown closes every descriptor, also after a fault or a kill.
- **Paths:** absolute from `/`, relative from the start folder (the process's current folder, or the `*at` call's `dirfd`). Repeated `/` count as one; a trailing `/` requires a folder; `..` of `/` is `/`. Names 1–255 bytes (any byte but `/` and NUL); paths at most 4096 bytes with the NUL (`ENAMETOOLONG`). Lookup is iterative, so depth has no fixed limit. The shell prints bytes outside `0x20`–`0x7E` as `?`.
- **Current folder:** one per process (a node reference); a program starts in the shell's current folder; the shell starts in `/home` (in Disk mode, since 1.4, in `/home/user`). A removed current folder answers `ENOENT` (`getcwd`, lookups through `..`); the shell goes back to `/` after removing its own.

### The RAM filesystem and its limits

| Limit | Value | When it is hit |
|---|---|---|
| Nodes (files and folders, `/` included) | 1024 | creating anything → `ENOSPC`; nothing half-created |
| File size | 2 MiB (one 4 KiB index page of 512 frame numbers) | a `write` crossing it writes up to the limit (short count); at the limit `EFBIG`; `ftruncate` beyond it `EFBIG` |
| Data budget | min(32 MiB, 75 % of the free pages at boot), index pages included | a `write` that runs out writes what fits (short count), with nothing written `ENOSPC` |
| Names and node records | kernel heap, exact size | heap exhaustion → `ENOMEM`, nothing half-created |

File data is **never in the heap**: each page is a page-allocator frame, taken when it is first written and returned to the allocator when it is freed; never-written pages read as zeros and cost nothing. At boot the filesystem holds `/`, `/home` and `/tmp` (3 node records, no data page); the budget is a ceiling, logged as `Filesystem: live RAM filesystem, 1024 nodes, 2 MiB per file, budget N pages`. 32 MiB of RAM is enough to boot (about 22 MiB of budget, 5,703 pages); 64 MiB gives the full 32 MiB budget (8192 pages). Freeing a large file, truncating it and removing a rename's victim are done in steps of at most 64 pages per hold of the lock (2 MiB = 9 holds).

### The VFS lock

One lock, `klock`, protects the whole VFS:

- **A FIFO ticket lock** (the stage 3 fix: plain try-and-yield let thread 0 starve the other threads). A waiter takes a ticket and **yields** until its ticket is served; no waiter ever blocks, so thread 0 (the console) never leaves the run queue.
- **Holders run with preemption disabled** from the take to the release (stage 7b, superseding the plan's "holders may be preempted"); a switch that falls due during a hold is taken at the release (policy (b)). Holders never yield, sleep, join or exit (an always-on self-check panics). On one CPU the kernel's own code therefore never finds the lock held; queues form only where a test diagnostic builds them on purpose, with a reserved turn that panics outside a `test=` diagnostic.
- **Bounded holds:** one chunk of at most 4096 bytes of file data, one path lookup, one folder read (at most 4096 bytes of `getdents64` records; 16 entries for the shell's `ls` and `du`), or one 64-page free step. Measured on Actions: a 4096-byte chunk at most 1.3 ms, a free step 0.13 ms, a folder read 0.3 ms; a deliberately adversarial lookup (a 4095-byte path of `..` steps through a 1000-entry folder) 18.6 ms, about 2 ticks.
- **Large `read`/`write`:** a call on a regular file loops inside the kernel, one chunk per hold, and returns the full count, as Linux does (a short count only at the end of the file, or after partial progress followed by `EFBIG`, `ENOSPC` or `EFAULT`; at most `0x7FFFF000` bytes per call).
- **Busy marks:** an open file is marked busy for the whole of a `read`, `write` or `lseek`, so two calls on the same open file (after `dup`) never interleave their offsets; a writer also marks the node, so two writes to one file are never interleaved chunk by chunk (`O_APPEND` claims the end at the start). Marks are waited on by yielding. They are still held with preemption on across a call, the remaining source of lag between processes (accepted for 1.0).
- **Lock order:** a `klock` is taken outermost, with the preemption count 0 and interrupts on; the heap, page-allocator, window and `klogf` guards nest inside a hold. Never from an interrupt handler.

### Program start-up (System V)

Since 1.0 (stage 7) a program starts with the System V x86-64 layout: on its initial stack `argc`, the `argv` pointers, a NULL, the `envp` pointers, a NULL, then the auxiliary vector (18 entries, `AT_NULL` included: `AT_PHDR`, `AT_PHENT`, `AT_PHNUM`, `AT_PAGESZ`, `AT_BASE`, `AT_FLAGS`, `AT_ENTRY`, `AT_UID`, `AT_EUID`, `AT_GID`, `AT_EGID`, `AT_PLATFORM`, `AT_HWCAP`, `AT_CLKTCK`, `AT_SECURE`, `AT_HWCAP2`, `AT_EXECFN`; no `AT_RANDOM` yet), with the strings and the platform string `x86_64` at the top. The whole block must fit in the top page (4096 bytes), or the start is refused with `E2BIG`. `argv` comes from `run <name> [args…]`, `envp` from the shell's exported variables. `crt0` calls `main(argc, argv, envp)`.

### Live mode

Booting the ISO gives the Live mode: the console's first lines say `Live mode: files are kept in memory only.` and `Nothing is saved: all files are lost when the computer restarts.`; `version` adds `Live mode (files in memory only)`; `df` shows the filesystem as `live (RAM)`. There is no disk driver in 1.0, so nothing on any disk is read or written. The program modules stay boot modules; `run <name>` is unchanged.

### Deviations from Linux (a closed list)

Each answer is one Linux could give, never an invented errno:

- No permissions are enforced (one user; `st_uid`/`st_gid` 0; `mode` stored and shown, never checked: no `EACCES`).
- No symbolic or hard links (`st_nlink` 1 for files, 2 + subfolders for folders).
- `lseek` with `SEEK_DATA`/`SEEK_HOLE` → `EINVAL`.
- `write` to the console (fds 1 and 2) takes at most 4096 bytes per call (a legal short count; files return the full count).
- Times come from the RTC at boot plus the uptime, with no time zone.
- fd 0 reads return 0 (no keyboard input for programs yet).
- `ftruncate` that grows a file never answers `ENOSPC`: running out of budget is reported when the data is written (holes cost nothing).
- During a truncate's free steps another file's writer may briefly see `ENOSPC`.
- `getcwd` with size 0 answers `ERANGE` (the raw system call's answer).
- Descriptor and count arguments are read as 64-bit values: a descriptor of 2^32 or more answers `EBADF`, and `getdents64`'s count is taken as a 32-bit value (Linux reads `unsigned int`).
- `getdents64` on a removed folder answers `ENOENT`.
- The shell's `>` and `>>` are operators only as separate words (no quoting yet; D11); `run` refuses a redirection.
- The start-up block holds at most 4096 bytes (`E2BIG`), and has no `AT_RANDOM`.

### Deferred to the Linux-compatibility (musl) milestone

These keep returning `-ENOSYS` in 1.0 (why each is needed is in [plans/1.0.md](plans/1.0.md), B1): `readv`/`writev`, `ioctl`, `fcntl`, `renameat`/`renameat2`, `pread64`/`pwrite64`, `preadv`/`pwritev`, `fsync`/`fdatasync`, `truncate`, `fchdir`, `access`/`faccessat`/`faccessat2`, `readlink`/`readlinkat`, `statx`, `dup3`, `pipe`/`pipe2`, `openat2`, `close_range`, `utimensat`, `chmod`/`fchmod`/`fchmodat`, `umask`, `link`/`symlink`/`linkat`/`symlinkat`, `mmap`/`munmap`/`brk`, `fadvise64`, `sendfile`, `copy_file_range`, `poll`/`select`/`ppoll`/`pselect6`, `flock`. With them: `AT_RANDOM` and a larger start-up block, a correct `AT_PHDR` for files whose headers are in a loaded segment, quoting in the shell, `run > file` and pipes.

**Next:** a disk driver and a writable disk filesystem behind the same ops table (the storage milestone); the RAM filesystem stays for Live mode. **Done in 1.4** (*Storage*, below).

## Storage [built: 1.4]

The design and its decisions are in [plans/1.4.md](plans/1.4.md); this is the summary. Pure cores (`*_core.c`, unit-tested on the host) hold the logic; thin glue files talk to the hardware and the kernel.

- **PCI** (`kernel/storage/pci*`): the configuration mechanism (`outl`/`inl`, added to `io.h` in 1.4), one scan at boot, one `PCI:` summary line.
- **AHCI** (`ahci*`): the controller's registers mapped uncached (`PTE_PCD|PTE_PWT`) in PML4 slot 508, its command structures and the cache in normal pages of the same slot (no new slot; nothing mapped without a controller). Every implemented port is stopped first; only disks (DET=3, not ATAPI) get a FIS page. **Polled, one command at a time** (slot 0, no NCQ, no interrupts), bounded by the timer (5 s a read or a write, 10 s a flush, 1 s a port reset) and by a read count. Commands: IDENTIFY DEVICE, READ DMA EXT, WRITE DMA EXT, FLUSH CACHE EXT. An error: logged once, one port reset at most, `EIO`; three errors: the disk has failed and `/home` becomes read-only.
- **The block layer** (`blk*`): a write-back cache (2 MiB or 1/16 of the free pages, the smaller); **the save** (`blk_core_save`) writes the changed blocks in six ordered classes with a FLUSH after each class that wrote (R1–R5: new blocks whole first; indirect blocks never changed in place; a removed name over three saves; a rename's new name on the disk before its old name goes); a freed block or inode is not reused until the save that removes its pointers has finished. Saves run in pieces of at most about 8 commands per VFS-lock hold.
- **Partitions** (`part*`): MBR and GPT read, never written.
- **The write guard** (`guard*`): a disk is writable only if (a) its model is a virtual disk's, (b) its first sector holds the Madire test marker (CRC-checked) and (c) its ext2 superblock has the magic and the label `madire-test`. The decision is made once per disk; every write command passes it. Any other disk is read only, and Madire stays in Live mode.
- **ext2** (`kernel/fs/ext2_*`), from its specification only: the read core (superblock, group descriptors, inodes, folders, block maps to triple indirect; the inode size from the superblock, 128 or 256), the write core (allocation, folders, renames, truncation, the pending frees; folders grow only between saves, `EXT2_EAGAIN`, at most 3 saves, then `ENOSPC`), the VFS adapter (a 1024-node table with eviction of the least recently used node nothing needs; `ENOMEM` when none can go) and the disk glue (the mount, the automatic save thread, the save before Restart). Feature policy: an unknown INCOMPAT feature refuses the disk; an unknown RO_COMPAT feature, an unknown COMPAT feature or the error state mounts read-only; a volume not cleanly unmounted is mounted read-write after recounting its free blocks and inodes.
- **The mount table** (`mount_core`, 4 entries): the RAM filesystem keeps `/`; **ext2 is mounted at `/home`** in Disk mode. `rename` between filesystems answers `EXDEV` (the shell's `mv` says to copy, then remove).
- **Disk mode** (a marked test disk, read-write): `/home/user` with Desktop, Documents, Downloads, Pictures, Music and Videos made at the first mount and, since 1.5 stage 15d, each missing one made again at every read-write mount (never on a `test=` boot); the Trash at `/home/user/.local/share/Trash` since 1.5 stage 13; the shell starts in `/home/user`; `sync` saves now, the automatic save runs every 5 s (off on `test=` boots), Restart saves first (a failed save restarts anyway and logs it), and so does Shut down (1.5). The About window's Mode row says `Disk (home is saved)` or `Disk (home read-only)`. Without a usable disk: **Live mode**, exactly as in 1.3.
- **Locking:** since 1.5 stage 4 **the per-disk I/O lock** (`kernel/proc/disklock*`, plan C1): it is taken before the VFS lock, its holders keep preemption on, its waiters yield, and no write or FLUSH command is ever sent while the VFS lock is held (rules L1-L6 with always-on self-checks; 1.4's tick rules are gone). In 1.4 a save held the VFS lock across its disk commands and FLUSHes.
- **Tests:** `test=diskread`, `diskro`, `diskwrite`, `disknodes`, `blkdebug` (injected disk errors), `diskcut=N` (a power cut after write N), `diskcheck`, `diskchurn`, `autosave`, `nohome`; every image Madire writes is checked by `e2fsck -fn` and `debugfs` on the test machines (never in the ISO).
- **Limits:** see [PROGRESS.md](PROGRESS.md), *Known limitations*, 1.4 (no journal; file times in the RTC's local time on VirtualBox) and 1.5. Since 1.5 stage 5 the write core's tables (about 139 KiB) are in pages of slot 508 allocated at the mount (read only if they can't be had), no longer in `.bss`.

## System services [planned]

User-mode services (init, logging, device manager). User mode and system calls exist since 0.10, ELF programs from boot modules since 0.11, and a filesystem (in memory) since 1.0.

## User interface [planned]

A text console with a small built-in command shell exists since 0.5 (see *Console and shell*); since 0.9 `ps` lists the kernel threads. Command history (0.9.1) and scrollback (0.9.2) exist; running programs from the console (`run`, `kill`, `ps` with process numbers) comes in 0.11, on top of the 0.10 user processes. Since 1.2 the console is drawn on a framebuffer, after a splash, and a PS/2 mouse driver moves a pointer (see *Display*). Since 1.3 the default boot shows a desktop with the console in a window (see *Desktop*); the Files app, window management and a window interface for programs come after storage; settings, the application runtime, the Madire Store and the update system much later.
