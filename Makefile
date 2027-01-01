# Madire OS build (runs on Linux: Codespace, WSL, or CI).
#
#   make        build the kernel (build/madire.elf with symbols, and the
#               bootable flat image build/madire.kernel)
#   make iso    build the bootable ISO (build/madire-os.iso, booted by Limine since 0.13)
#   make unit   host unit tests for the pure kernel modules (tests/unit/)
#   make test   unit tests, then tests/qemu-tests.sh: Multiboot header,
#               normal boot, logo, memory and crash-screen tests in QEMU
#   make test-shard SHARD=<part>   one part of the QEMU tests (0.12)
#   make run    boot the ISO in QEMU with a window (on Windows use
#               scripts/run.ps1 to boot in VirtualBox instead)
#   make clean  remove build output

# x86-64 kernel, built with the host GCC in freestanding mode (0.7).
#   -mno-red-zone        interrupts push onto the stack below RSP, so the
#                        128-byte red zone would be overwritten
#   -mgeneral-regs-only  no SSE/MMX/x87/AVX in kernel code (checked below;
#                        CR4.OSFXSR also stays clear, so any SSE faults)
#   -mcmodel=kernel      the kernel is linked in the top 2 GiB (0.8: higher
#                        half, 0xFFFFFFFF80000000 + physical)
# libgcc is not linked: 64-bit division is a native instruction here, and
# 128-bit arithmetic is not used.
CC := gcc
LD := ld -m elf_x86_64
AS := nasm

CFLAGS  := -std=gnu11 -m64 -ffreestanding -fno-pic -fno-pie -mno-red-zone -mgeneral-regs-only \
           -mcmodel=kernel -fno-stack-protector -fno-asynchronous-unwind-tables \
           -fno-tree-loop-distribute-patterns -O2 -Wall -Wextra -Werror -I.
ASFLAGS := -f elf64
LDFLAGS := -T linker/linker.ld -nostdlib -z noexecstack -z max-page-size=0x1000

BUILD  := build
ELF    := $(BUILD)/madire.elf
KERNEL := $(BUILD)/madire.kernel
ISO    := $(BUILD)/madire-os.iso

# Every .c/.asm under these directories is part of the kernel. boot.o goes
# first only for readability; the linker script places the Multiboot header.
# The lists are sorted (0.8): the link order, and so the binary, must not
# depend on the order in which the file system happens to list the files.
# 1.3 stage 2: except the desktop toolkit (TOOLKIT_SRCS), pure code that is
# not linked into the kernel yet; it is compiled with the kernel's flags
# (make toolkit) and checked, and built into the host tools. 1.3 stage 3:
# coverage_core.c is linked (the splash uses it), so it is no longer here.
# 1.3 stage 3b: the whole toolkit is linked (the desktop draws with it);
# TOOLKIT_SRCS still names it for the host tools and part static's checks.
# 1.5 stage 12: and cicons.c, the colour icons' tables.
TOOLKIT_SRCS := $(sort $(wildcard kernel/display/ui_*.c)) kernel/display/icons.c kernel/display/cicons.c
# 1.4 stage 6: the ext2 read core (kernel/fs/ext2_core.c) is pure code,
# compiled with the kernel's flags (make ext2core) for part static's checks,
# and built into the host tool tests/ext2dump.c and its unit suite. 1.4
# stage 8: it is linked into the kernel (ext2 mounted read-only at /home),
# with ext2_vfs.c (the VFS adapter) and ext2_disk.c (the mount at boot);
# EXT2_SRCS names the core alone, for the host tool and those checks.
EXT2_SRCS := kernel/fs/ext2_core.c
EXT2_OBJS := $(EXT2_SRCS:%.c=$(BUILD)/%.o)
# 1.4 stage 9: the ext2 write core and the block layer's save order are pure
# code, compiled with the kernel's flags (make ext2core) for part static's
# checks, and built into the host tool tests/ext2write.c and the unit
# suites. 1.4 stage 10: linked into the kernel too (behind the write guard),
# as every other file under kernel/.
EXT2_WRITE_SRCS := kernel/fs/ext2_write.c kernel/storage/blk_core_save.c
EXT2_WRITE_OBJS := $(EXT2_WRITE_SRCS:%.c=$(BUILD)/%.o)
ASM_SRCS := boot/boot.asm $(sort $(shell find kernel drivers -name '*.asm'))
C_SRCS   := $(sort $(shell find kernel drivers -name '*.c'))
OBJS     := $(ASM_SRCS:%.asm=$(BUILD)/%.o) $(C_SRCS:%.c=$(BUILD)/%.o)

# 1.2 stage 6: the console fonts, converted at build time from the pinned
# BDF files in third_party/terminus/ (decision 8) by scripts/make-font.py
# (Madire's own; it refuses a file whose SHA-256 is not the one SHA256SUMS
# pins). Every size is generated in both weights (part static regenerates
# and compares them); only the regular ones are linked so far (font.h).
FONT_SIZES  := 8x16 10x20 12x24 16x32
FONT_C      := $(foreach s,$(FONT_SIZES),$(BUILD)/font/font_$(s).c $(BUILD)/font/font_$(s)_bold.c)
FONT_OBJS   := $(FONT_SIZES:%=$(BUILD)/font/font_%.o)
# 1.3 stage 3b: the bold fonts too (the toolkit, now linked, uses them).
FONT_OBJS   += $(FONT_SIZES:%=$(BUILD)/font/font_%_bold.o)
FONT_SUMS   := third_party/terminus/SHA256SUMS
OBJS        += $(FONT_OBJS)
define font_rule
$(BUILD)/font/font_$(1).c: third_party/terminus/ter-u$(2)n.bdf $(FONT_SUMS) scripts/make-font.py
	@mkdir -p $$(dir $$@)
	PYTHONDONTWRITEBYTECODE=1 python3 scripts/make-font.py $$< $$@ font_$(1) --sums $(FONT_SUMS)
$(BUILD)/font/font_$(1)_bold.c: third_party/terminus/ter-u$(2)b.bdf $(FONT_SUMS) scripts/make-font.py
	@mkdir -p $$(dir $$@)
	PYTHONDONTWRITEBYTECODE=1 python3 scripts/make-font.py $$< $$@ font_$(1)_bold --sums $(FONT_SUMS)
endef
$(eval $(call font_rule,8x16,16))
$(eval $(call font_rule,10x20,20))
$(eval $(call font_rule,12x24,24))
$(eval $(call font_rule,16x32,32))

# 1.2 stage 8: the splash's generated data (kernel/logo.c's strokes and the
# wordmark's polylines, in the kernel's fixed point) from
# scripts/make-wallpaper.py, the one reference algorithm (never committed;
# part static regenerates and compares it). Only wallpaper_core.c and the
# host tools that include it read build/gen/.
GEN := $(BUILD)/gen
$(GEN)/splash_data.h: scripts/make-wallpaper.py
	@mkdir -p $(dir $@)
	PYTHONDONTWRITEBYTECODE=1 python3 scripts/make-wallpaper.py --emit-c $@
$(BUILD)/kernel/display/wallpaper_core.o: $(GEN)/splash_data.h
$(BUILD)/kernel/display/wallpaper_core.o: CFLAGS += -I$(GEN)
$(BUILD)/kernel/display/ui_icon.o: $(GEN)/splash_data.h
$(BUILD)/kernel/display/ui_icon.o: CFLAGS += -I$(GEN)
# 1.6a R1: the shadows' Gaussian profile (scripts/make-shadow.py, integers
# only; never committed), read by ui_fx.c.
$(GEN)/shadow_profile.h: scripts/make-shadow.py
	@mkdir -p $(dir $@)
	PYTHONDONTWRITEBYTECODE=1 python3 scripts/make-shadow.py --emit-c $@
$(BUILD)/kernel/display/ui_fx.o: $(GEN)/shadow_profile.h
$(BUILD)/kernel/display/ui_fx.o: CFLAGS += -I$(GEN)

# 1.6a R2: the interface font module (kernel/display/ui_font_aa.h's format),
# built by Madire's own host tool scripts/make-uifont.c around stb_truetype
# (third_party/stb_truetype/, a build tool only, never in the kernel) from
# the pinned Inter TTFs (the tool refuses a file whose SHA-256 is not the
# one third_party/inter/SHA256SUMS pins). Never committed; its own SHA-256
# is pinned in third_party/inter/madire-ui.font.sha256 and checked on every
# build (a different module stops the build). Limine loads it as the module
# "madire-ui.font" (limine.conf); the kernel reads it in place.
UIFONT      := $(BUILD)/madire-ui.font
UIFONT_TOOL := $(BUILD)/uifont/make-uifont
UIFONT_TTF  := third_party/inter/Inter-Light.ttf third_party/inter/Inter-Regular.ttf \
               third_party/inter/Inter-Medium.ttf third_party/inter/Inter-SemiBold.ttf
UIFONT_PIN  := third_party/inter/madire-ui.font.sha256
$(UIFONT_TOOL): scripts/make-uifont.c third_party/stb_truetype/stb_truetype.h
	@mkdir -p $(dir $@)
	gcc -std=gnu11 -O2 -ffp-contract=off -fno-fast-math -Wall -Wextra -Werror -Wno-unused-function \
	    -Ithird_party/stb_truetype $< -o $@ -lm
$(UIFONT): $(UIFONT_TOOL) $(UIFONT_TTF) third_party/inter/SHA256SUMS $(UIFONT_PIN)
	$(UIFONT_TOOL) third_party/inter $@.tmp
	@got=$$(sha256sum < $@.tmp | cut -d' ' -f1); want=$$(cut -d' ' -f1 $(UIFONT_PIN)); \
	if [ "$$got" != "$$want" ]; then rm -f $@.tmp; \
	    echo "madire-ui.font: SHA-256 $$got, $(UIFONT_PIN) pins $$want"; exit 1; fi
	mv $@.tmp $@

# 1.3 stage 2: the toolkit's objects, compiled with the kernel's own flags
# but not linked (OBJS leaves them out; since 1.3 stage 3b they are), and the bold fonts they use; part
# static checks their undefined symbols against madire.elf's and the bold
# fonts', and that they use no libgcc/libc helper and no SSE/x87 register.
TOOLKIT_OBJS := $(TOOLKIT_SRCS:%.c=$(BUILD)/%.o) $(FONT_SIZES:%=$(BUILD)/font/font_%_bold.o)

# 1.0 stage 1 (D1): a test-only kernel padded past 2 MiB. KERNEL_PAD=<n>[K|M]
# links one more object, a .bss pad of that size, so the image ends that
# much higher. It is never the shipped kernel: it builds only into its own
# BUILD directory (make padkernel: build/pad), never into build/, so the
# ISO and make repro (which build without KERNEL_PAD) never see it.
ifneq ($(KERNEL_PAD),)
ifeq ($(BUILD),build)
$(error KERNEL_PAD builds a test-only kernel: give it its own BUILD directory (make padkernel builds build/pad))
endif
KPAD_BYTES := $(shell printf '%s' '$(KERNEL_PAD)' | sed 's/[Mm]$$/*1048576/; s/[Kk]$$/*1024/')
OBJS += $(BUILD)/kpad.o
.DEFAULT_GOAL := all
$(BUILD)/kpad.o:
	@mkdir -p $(dir $@)
	printf 'section .bss\nalign 4096\nkernel_test_pad: resb %s\n' '$(KPAD_BYTES)' > $(BUILD)/kpad.asm
	$(AS) $(ASFLAGS) $(BUILD)/kpad.asm -o $@
endif

# Host unit tests: kernel modules with no hardware access, built as ordinary
# 64-bit Linux programs (0.7: the kernel's integer and pointer sizes).
# Non-PIE and linked at 256 MiB: the memory tests pass the addresses of their
# static test data as 32-bit physical addresses, so that data must lie below
# 4 GiB; test_reserve also expects it above its fake 32 MiB machine.
UNIT_CC      := gcc -m64 -no-pie -Wl,-Ttext-segment=0x10000000
UNIT_CFLAGS  := -std=gnu11 -O2 -Wall -Wextra -Werror -fno-pie -I.
UNIT_MODULES := $(wildcard kernel/memory/mmap.c kernel/memory/pmm.c kernel/memory/reserve.c \
                            drivers/keyboard/scancode.c drivers/keyboard/ps2leds.c drivers/ps2/i8042.c kernel/input/keyqueue.c \
                            kernel/console/textbuf.c kernel/console/lineedit.c kernel/console/outq.c \
                            kernel/shell/parser.c kernel/shell/shell.c kernel/shell/cpuinfo.c \
                            kernel/memory/vmm_core.c kernel/memory/heap.c kernel/bootmod.c \
                            kernel/stackpeak.c kernel/proc/sched_core.c \
                            kernel/console/history.c kernel/rtc_time.c kernel/logbuf.c \
                            kernel/console/scrollback.c kernel/memory/uvm_core.c                             kernel/memory/usercopy_core.c kernel/proc/syscall_core.c                             kernel/proc/proc_core.c kernel/proc/userimg.c \
                            kernel/proc/elf_core.c kernel/proc/progmod_core.c \
                            kernel/proc/loadplan.c kernel/proc/diagwait_core.c \
                            kernel/fs/path_core.c kernel/fs/vfs_core.c kernel/fs/ramfs_core.c \
                            kernel/proc/klock_core.c kernel/proc/fdtable_core.c \
                            kernel/fs/fsys_core.c kernel/fs/mount_core.c)
UNIT_TESTS   := $(patsubst tests/unit/%.c,$(BUILD)/unit/%,$(wildcard tests/unit/test_*.c))

.PHONY: all iso run test test-shard unit user elfcheck splashdump desktopdump pointerdump toolkit ext2core filesdump repro isorepro padkernel clean

all: $(KERNEL) $(UIFONT)

$(BUILD)/%.o: %.asm
	@mkdir -p $(dir $@)
	$(AS) $(ASFLAGS) $< -o $@

$(BUILD)/%.o: %.c
	@mkdir -p $(dir $@)
	$(CC) $(CFLAGS) -MMD -MP -c $< -o $@

$(BUILD)/font/%.o: $(BUILD)/font/%.c kernel/display/font.h
	$(CC) $(CFLAGS) -c $< -o $@

# 0.10 stage 4: the built-in user programs (build/user/images.o, below)
# are linked into the kernel, after its own objects.
USER_IMAGES := $(BUILD)/user/images.o

$(ELF): $(OBJS) $(USER_IMAGES) linker/linker.ld | $(FONT_C)
	$(LD) $(LDFLAGS) -o $@ $(OBJS) $(USER_IMAGES)

# The bootable image: the ELF's loaded sections as one flat binary starting
# at 1 MiB. boot/boot.asm's Multiboot header gives the loader its addresses
# (a.out kludge); Limine and QEMU's -kernel both accept it. The build fails if
# the compiler used any SSE/x87 register.
$(KERNEL): $(ELF)
	@if objdump -d $(ELF) | grep -qE '%(xmm|ymm|zmm|st)'; then \
	    echo "error: SSE/x87 registers used in $(ELF)"; exit 1; fi
	objcopy -O binary $(ELF) $@

iso: $(ISO)

# Built-in user programs (0.10). Each program in user/prog/ is linked with
# user/crt0.asm at fixed addresses (user/link.ld) and turned into raw blobs;
# scripts/user-images.sh checks every program and writes the table of
# images (build/user/images.asm, struct userimg), which the kernel links
# (since 0.10 stage 4).
#   -mgeneral-regs-only  no x87/MMX/SSE: CR0.EM is set and no FPU state is
#                        saved between processes (checked by the script)
USER_CFLAGS := -std=gnu11 -m64 -ffreestanding -fno-builtin -nostdlib -fno-pic -fno-pie                -mgeneral-regs-only -fno-stack-protector -fno-asynchronous-unwind-tables                -fno-tree-loop-distribute-patterns -O2 -Wall -Wextra -Werror -I.
USER_LDFLAGS := -T user/link.ld -nostdlib -z noexecstack -z max-page-size=0x1000 --build-id=none
USER_PROGS  := $(sort $(basename $(notdir $(wildcard user/prog/*.c))))
USER_ELFS   := $(USER_PROGS:%=$(BUILD)/user/%.elf)

$(BUILD)/user/crt0.o: user/crt0.asm
	@mkdir -p $(dir $@)
	$(AS) $(ASFLAGS) $< -o $@

$(BUILD)/user/%.o: user/prog/%.c user/syscall.h user/ulib.h
	@mkdir -p $(dir $@)
	$(CC) $(USER_CFLAGS) -c $< -o $@

$(BUILD)/user/%.elf: $(BUILD)/user/crt0.o $(BUILD)/user/%.o user/link.ld
	$(LD) $(USER_LDFLAGS) -o $@ $(BUILD)/user/crt0.o $(BUILD)/user/$*.o

# 1.0 stage 7: args enters at its own stub (args_entry, user/prog/args.c),
# which records the registers at entry and jumps to crt0's _start.
$(BUILD)/user/args.elf: $(BUILD)/user/crt0.o $(BUILD)/user/args.o user/link.ld
	$(LD) $(USER_LDFLAGS) -e args_entry -o $@ $(BUILD)/user/crt0.o $(BUILD)/user/args.o

$(BUILD)/user/images.asm: $(USER_ELFS) scripts/user-images.sh
	sh scripts/user-images.sh $(BUILD)/user $(USER_PROGS) > $@.tmp
	mv $@.tmp $@

$(BUILD)/user/images.o: $(BUILD)/user/images.asm
	$(AS) $(ASFLAGS) $< -o $@

user: $(BUILD)/user/images.o $(BUILD)/test-user/flood.elf

# Test-only ELF for the stage 5 queue back-pressure test. It stays outside
# build/user so it cannot change the built-in image or ISO module lists.
$(BUILD)/test-user/flood.o: tests/user/flood.c user/syscall.h user/ulib.h
	@mkdir -p $(dir $@)
	$(CC) $(USER_CFLAGS) -c $< -o $@

$(BUILD)/test-user/flood.elf: $(BUILD)/user/crt0.o $(BUILD)/test-user/flood.o user/link.ld
	$(LD) $(USER_LDFLAGS) -o $@ $(BUILD)/user/crt0.o $(BUILD)/test-user/flood.o

# Keep the programs' objects (make would delete them as intermediates).
.SECONDARY: $(BUILD)/user/crt0.o $(USER_PROGS:%=$(BUILD)/user/%.o)

# The ISO build also runs the source checks (0.9: boot screen usage).
# 0.13: the ISO boots through Limine (the separate boot tool, AGENTS.md
# section 11, item 5). The programs the default entry loads as modules are
# the ELF files named in limine.conf's "module_path: boot():/boot/prog/<name>.elf"
# lines (one list only).
ISO_PROGS := $(sort $(patsubst boot():/boot/prog/%.elf,%,$(shell if test -f iso/boot/limine/limine.conf; then grep -o 'boot():/boot/prog/[a-z0-9_]*\.elf' iso/boot/limine/limine.conf; fi)))
# 0.12: one version source. The build fills in @MADIRE_OS_VERSION@ in
# limine.conf from kernel/kernel.h, and the ISO and the tests use the
# generated file. 1.1: the default entry's title no longer carries the
# version; the boot menu's wallpaper shows it (scripts/make-wallpaper.py,
# given the same version).
MADIRE_VERSION := $(shell sed -n 's/^#define MADIRE_OS_VERSION "\([0-9.]*\)"$$/\1/p' kernel/kernel.h)
$(BUILD)/limine.conf: iso/boot/limine/limine.conf kernel/kernel.h
	@mkdir -p $(BUILD)
	@test -n "$(MADIRE_VERSION)" || { echo "cannot read MADIRE_OS_VERSION from kernel/kernel.h"; exit 1; }
	sed 's/@MADIRE_OS_VERSION@/$(MADIRE_VERSION)/g' iso/boot/limine/limine.conf > $@
	@! grep -q '@MADIRE_OS_VERSION@' $@

# 1.1: the boot menu's wallpaper (1024x768 PNG, Python standard library
# only), with the M of kernel/logo.c and the version from kernel/kernel.h.
# 1.2 stage 5b: no __pycache__/ in scripts/ (part of the files under test).
$(BUILD)/wallpaper.png: scripts/make-wallpaper.py kernel/kernel.h kernel/logo.c
	@mkdir -p $(BUILD)
	@test -n "$(MADIRE_VERSION)" || { echo "cannot read MADIRE_OS_VERSION from kernel/kernel.h"; exit 1; }
	PYTHONDONTWRITEBYTECODE=1 python3 scripts/make-wallpaper.py $@ --version $(MADIRE_VERSION)

# 0.13: LIMINE_DIR holds the pinned package's BIOS files and notices, LIMINE
# is its host tool (scripts/install-deps.sh installs both). "limine
# bios-install" (which also makes the image bootable as a disk) needs an MBR
# whose partition starts at sector 63 or later: --protective-msdos-label with
# -partition_offset 16 gives one starting at sector 64. SOURCE_DATE_EPOCH
# (fixed, 2026-10-12 00:00 UTC) was the 0.13 attempt (D5) at a reproducible
# ISO; the ISO still differed between builds (a watch item, docs/PROGRESS.md):
# SOURCE_DATE_EPOCH makes xorriso take each file's dates from its
# modification time (its manual page: -volume_date "all_file_dates"
# "set_to_mtime"), and the staged files carried the build time. 1.5 stage 1
# (plan C9): every staged file and folder gets the modification time
# ISO_EPOCH before xorriso runs; make isorepro builds the ISO a second time
# for part static's comparison.
# 1.0 (stage 0a): Madire's own LICENSE, NOTICE and THIRD_PARTY_NOTICES go to
# the ISO root (Apache 2.0, section 4); Limine's stay in /boot/limine/.
# 1.1: the boot menu's wallpaper goes to /boot/limine/wallpaper.png.
# 1.2 stage 6: the kernel carries the console font (decision 8), so its
# notices go to the ISO too: /THIRD_PARTY_ASSETS.md and the font's licence,
# /third_party/terminus/OFL.txt (the repository's paths).
LIMINE_DIR ?= /usr/local/share/limine
LIMINE ?= limine
ISO_EPOCH := 1791763200
$(ISO): $(KERNEL) $(BUILD)/limine.conf $(BUILD)/wallpaper.png $(ISO_PROGS:%=$(BUILD)/user/%.elf) LICENSE NOTICE THIRD_PARTY_NOTICES \
        THIRD_PARTY_ASSETS.md third_party/terminus/OFL.txt $(UIFONT) third_party/inter/OFL.txt
	sh scripts/check-bootscreen.sh
	rm -rf $(BUILD)/isodir
	mkdir -p $(BUILD)/isodir/boot/limine $(BUILD)/isodir/boot/prog $(BUILD)/isodir/third_party/terminus \
	    $(BUILD)/isodir/third_party/inter
	cp LICENSE NOTICE THIRD_PARTY_NOTICES THIRD_PARTY_ASSETS.md $(BUILD)/isodir/
	cp third_party/terminus/OFL.txt $(BUILD)/isodir/third_party/terminus/OFL.txt
	cp third_party/inter/OFL.txt $(BUILD)/isodir/third_party/inter/OFL.txt
	cp $(UIFONT) $(BUILD)/isodir/boot/madire-ui.font
	cp $(KERNEL) $(BUILD)/isodir/boot/madire.kernel
	cp $(BUILD)/limine.conf $(BUILD)/isodir/boot/limine/limine.conf
	cp $(BUILD)/wallpaper.png $(BUILD)/isodir/boot/limine/wallpaper.png
	cp $(LIMINE_DIR)/limine-bios.sys $(LIMINE_DIR)/limine-bios-cd.bin $(LIMINE_DIR)/LICENSE \
	    $(LIMINE_DIR)/3RDPARTY.md $(BUILD)/isodir/boot/limine/
	for p in $(ISO_PROGS); do cp $(BUILD)/user/$$p.elf $(BUILD)/isodir/boot/prog/$$p.elf || exit 1; done
	find $(BUILD)/isodir -exec touch -h -d @$(ISO_EPOCH) {} +
	SOURCE_DATE_EPOCH=$(ISO_EPOCH) xorriso -as mkisofs -R -r -J -b boot/limine/limine-bios-cd.bin \
	    -no-emul-boot -boot-load-size 4 -boot-info-table --protective-msdos-label -partition_offset 16 \
	    -o $@ $(BUILD)/isodir 2>/dev/null
	$(LIMINE) bios-install $@
	@echo "ISO ready: $@"

$(BUILD)/unit/%: tests/unit/%.c tests/unit/unit.h $(UNIT_MODULES) $(wildcard kernel/memory/*.h) kernel/multiboot.h \
                 kernel/bootmod.h kernel/stackpeak.h kernel/rtc_time.h kernel/logbuf.h kernel/kprintf.c kernel/kprintf.h $(wildcard kernel/arch/x86/*.h) \
                 $(wildcard drivers/keyboard/*.h drivers/ps2/*.h drivers/pit/*.h kernel/input/*.h kernel/console/*.h kernel/shell/*.h) \
                 $(wildcard drivers/mouse/*.h drivers/mouse/*_core.c) \
                 $(wildcard kernel/proc/*.h kernel/fs/*.h kernel/display/*.h kernel/display/*_core.c) \
                 $(wildcard kernel/storage/*.h kernel/storage/*_core.c) \
                 $(TOOLKIT_SRCS) kernel/display/compositor.c $(GEN)/splash_data.h $(GEN)/shadow_profile.h \
                 $(GEN)/logo_ref.h
	@mkdir -p $(dir $@)
	$(UNIT_CC) $(UNIT_CFLAGS) -I$(GEN) $< $(UNIT_MODULES) -o $@

# 1.3 stage 2: the toolkit's suites include the toolkit's modules but link
# wallpaper_core.c and surface_core.c as separate files (their statics
# would clash with the toolkit's). 1.3 stage 3: and coverage_core.c, which
# wallpaper_core.c now calls.
$(BUILD)/unit/test_ui_%: tests/unit/test_ui_%.c tests/unit/unit.h tests/unit/ui_fx_r1.h $(TOOLKIT_SRCS) $(wildcard kernel/display/*.h) \
                         kernel/display/wallpaper_core.c kernel/display/surface_core.c kernel/display/coverage_core.c \
                         kernel/display/desktop_core.c kernel/display/dock_core.c $(GEN)/splash_data.h \
                         $(GEN)/shadow_profile.h
	@mkdir -p $(dir $@)
	$(UNIT_CC) $(UNIT_CFLAGS) -I$(GEN) $< kernel/display/wallpaper_core.c kernel/display/surface_core.c \
	    kernel/display/coverage_core.c -o $@

# 1.6a R1: three suites that include parts of the toolkit (and, for the
# probe, perf_probe.c, and for the logo, the unmodified kernel/logo.c, their
# kernel calls stubbed) link the cores as the toolkit's suites do.
# test_logo_scale reads make-wallpaper.py's rendering of the logo at six
# sizes (generated, never committed).
$(GEN)/logo_ref.h: scripts/make-wallpaper.py kernel/logo.c
	@mkdir -p $(dir $@)
	PYTHONDONTWRITEBYTECODE=1 python3 scripts/make-wallpaper.py --logo-ref $@
R1_UNITS := $(BUILD)/unit/test_perf_probe $(BUILD)/unit/test_shadow $(BUILD)/unit/test_logo_scale
$(R1_UNITS): $(BUILD)/unit/%: tests/unit/%.c tests/unit/unit.h $(TOOLKIT_SRCS) kernel/display/perf_probe.c \
                              kernel/logo.c kernel/logo.h $(wildcard kernel/display/*.h) \
                              kernel/display/wallpaper_core.c kernel/display/surface_core.c \
                              kernel/display/coverage_core.c $(GEN)/splash_data.h $(GEN)/shadow_profile.h \
                              $(GEN)/logo_ref.h
	@mkdir -p $(dir $@)
	$(UNIT_CC) $(UNIT_CFLAGS) -I$(GEN) $< kernel/display/wallpaper_core.c kernel/display/surface_core.c \
	    kernel/display/coverage_core.c -o $@

# 1.6a R3-1c: test_ui_desktop's clock case reads the built module too (the
# pattern rule above builds it; this only adds the module to its inputs).
$(BUILD)/unit/test_ui_desktop: $(UIFONT)

# 1.6a R2: test_uifont includes ui_font_aa.c, links the surface core as the
# toolkit's suites do, and reads the built module (build/madire-ui.font).
$(BUILD)/unit/test_uifont: tests/unit/test_uifont.c tests/unit/unit.h kernel/display/ui_font_aa.c \
                           $(wildcard kernel/display/*.h) kernel/display/surface_core.c $(UIFONT)
	@mkdir -p $(dir $@)
	$(UNIT_CC) $(UNIT_CFLAGS) -I$(GEN) $< kernel/display/surface_core.c -o $@

# 1.3 stage 3: test_coverage checks coverage_core.c against a table of
# tests/desktop_ref.py's capsule coverage (generated, never committed).
$(GEN)/coverage_ref.h: tests/desktop_ref.py scripts/make-wallpaper.py tests/fbcon_ref.py
	@mkdir -p $(dir $@)
	PYTHONDONTWRITEBYTECODE=1 python3 tests/desktop_ref.py --coverage-table $@
$(BUILD)/unit/test_coverage: $(GEN)/coverage_ref.h

# 1.6a R3: test_blit_fast includes surface_core.c and its oracle (R2's code).
$(BUILD)/unit/test_blit_fast: kernel/display/surface_core.c tests/unit/surface_blit_r2.h
# 1.6a R3-2: test_ui_see_fast compares the fast translucency pass with its
# oracle (R3-2's first, per-pixel loop).
$(BUILD)/unit/test_ui_see_fast: tests/unit/see_through_r3.h
# 1.6a R4: test_ui_see_copy compares the blend while copying with R3-2's
# compose and see-through (its oracles).
$(BUILD)/unit/test_ui_see_copy: tests/unit/see_through_r3.h tests/unit/see_compose_r32.h
# 1.6a R4-2: test_ui_screen_paint draws the Files picture (files_core.c
# included, as test_ui_files does).
$(BUILD)/unit/test_ui_screen_paint: kernel/files/files_core.c kernel/files/files_core.h
# 1.6a R4-2: test_frost (the frosted copy, ui_frost.c) is built as the
# toolkit's suites are (it includes the toolkit and links its cores).
$(BUILD)/unit/test_frost: tests/unit/test_frost.c tests/unit/unit.h $(TOOLKIT_SRCS) $(wildcard kernel/display/*.h) \
                          kernel/display/wallpaper_core.c kernel/display/surface_core.c kernel/display/coverage_core.c \
                          $(GEN)/splash_data.h $(GEN)/shadow_profile.h
	@mkdir -p $(dir $@)
	$(UNIT_CC) $(UNIT_CFLAGS) -I$(GEN) $< kernel/display/wallpaper_core.c kernel/display/surface_core.c \
	    kernel/display/coverage_core.c -o $@

# 1.5 stage 16a: every suite is built (-k: one that does not compile does
# not stop the others) and run; each failed or unbuilt suite is named, and
# the target fails at the end if any did (the f859f8c trial stopped at the
# first failure, hiding 19 suites). The suites' "-> PASS" lines are as before.
unit:
	@built=yes; $(MAKE) --no-print-directory -k $(UNIT_TESTS) || built=no; \
	bad=0; \
	for t in $(UNIT_TESTS); do \
	    if [ ! -x $$t ]; then \
	        echo "UNIT SUITE NOT BUILT: $$t"; bad=$$((bad + 1)); \
	    elif ! $$t; then \
	        echo "UNIT SUITE FAILED: $$t"; bad=$$((bad + 1)); \
	    fi; \
	done; \
	if [ $$built = no ]; then echo "make unit: a suite or a tool it needs did not build (see the errors above)"; fi; \
	if [ $$bad -ne 0 ] || [ $$built = no ]; then \
	    echo "make unit: $$bad of $(words $(UNIT_TESTS)) suites failed or not built"; exit 1; \
	fi

# 0.11: the kernel's ELF checks (kernel/proc/elf_core.c) as a host tool, for
# the built programs and the malformed fixtures (tests/elf-fixtures.py);
# tests/qemu-tests.sh runs it.
ELFCHECK := $(BUILD)/elfcheck
$(ELFCHECK): tests/elfcheck.c kernel/proc/elf_core.c kernel/proc/elf_core.h
	@mkdir -p $(dir $@)
	$(UNIT_CC) $(UNIT_CFLAGS) tests/elfcheck.c kernel/proc/elf_core.c -o $@

elfcheck: $(ELFCHECK)

# 1.2 stage 8: the kernel's wallpaper and splash code (wallpaper_core.c,
# with the console fonts) as a host tool that writes a splash as a PPM;
# part static compares it with scripts/make-wallpaper.py's rendering.
SPLASHDUMP := $(BUILD)/splashdump
$(SPLASHDUMP): tests/splashdump.c kernel/display/wallpaper_core.c kernel/display/wallpaper_core.h \
               kernel/display/surface_core.c kernel/display/fbcon_core.c kernel/display/coverage_core.c \
               $(wildcard kernel/display/*.h) $(GEN)/splash_data.h \
               $(FONT_SIZES:%=$(BUILD)/font/font_%.c)
	@mkdir -p $(dir $@)
	$(UNIT_CC) $(UNIT_CFLAGS) -I$(GEN) tests/splashdump.c $(FONT_SIZES:%=$(BUILD)/font/font_%.c) -o $@

splashdump: $(SPLASHDUMP)

# 1.3 stage 2: the desktop toolkit (kernel/display/ui_*, icons.c and
# coverage_core.c, with the fonts) as a host tool that draws the stage's
# scenes as a PPM; part static compares them with tests/desktop_ref.py.
# 1.3 stage 3b: with the desktop's pictures (desktop_core.c). 1.3 stage 4a:
# built with -DUI_TRACE, so it records the colour pairs it draws
# (kernel/display/ui_trace.h) for part static's contrast check.
DESKTOPDUMP := $(BUILD)/desktopdump
$(DESKTOPDUMP): tests/desktopdump.c $(TOOLKIT_SRCS) $(wildcard kernel/display/*.h) kernel/display/wallpaper_core.c \
                kernel/display/surface_core.c kernel/display/fbcon_core.c kernel/display/coverage_core.c \
                kernel/display/desktop_core.c kernel/display/dock_core.c kernel/files/files_core.c \
                kernel/files/files_core.h kernel/settings/settings_core.c kernel/settings/settings_core.h $(GEN)/splash_data.h $(GEN)/shadow_profile.h $(FONT_C)
	@mkdir -p $(dir $@)
	$(UNIT_CC) $(UNIT_CFLAGS) -DUI_TRACE -I$(GEN) tests/desktopdump.c $(TOOLKIT_SRCS) kernel/display/wallpaper_core.c \
	    kernel/display/surface_core.c kernel/display/fbcon_core.c kernel/display/coverage_core.c \
	    kernel/display/desktop_core.c kernel/display/dock_core.c kernel/files/files_core.c kernel/settings/settings_core.c \
	    $(FONT_C) -o $@

desktopdump: $(DESKTOPDUMP)

# 1.5 stage 14b: the v1.5 pointer set (kernel/display/pointer_core.c, with
# surface_core.c) as a host tool that prints every kind's sprite at every
# scale; part static compares it with tests/pointer_ref.py.
POINTERDUMP := $(BUILD)/pointerdump
$(POINTERDUMP): tests/pointerdump.c kernel/display/pointer_core.c kernel/display/pointer_core.h \
                kernel/display/surface_core.c kernel/display/surface_core.h kernel/display/tokens.h
	@mkdir -p $(dir $@)
	$(UNIT_CC) $(UNIT_CFLAGS) tests/pointerdump.c kernel/display/pointer_core.c kernel/display/surface_core.c -o $@

pointerdump: $(POINTERDUMP)

# 1.4 stage 6: the ext2 read core as a host tool (tests/ext2dump.c, built
# from kernel/fs/ext2_core.c itself); part static compares it with debugfs
# and builds it a second time with the sanitizers. make ext2core also
# compiles the core with the kernel's own flags (not linked).
EXT2DUMP := $(BUILD)/ext2dump
$(EXT2DUMP): tests/ext2dump.c $(EXT2_SRCS) $(wildcard kernel/fs/ext2_*.h)
	@mkdir -p $(dir $@)
	$(UNIT_CC) $(UNIT_CFLAGS) tests/ext2dump.c $(EXT2_SRCS) -o $@

# 1.4 stage 9: the write core as a host tool (tests/ext2write.c, built from
# the write core, the read core and the block layer's save order); part
# static runs its sequences and the cut sweep (tests/ext2_cut.py), and builds
# it a second time with the sanitizers.
EXT2WRITE := $(BUILD)/ext2write
$(EXT2WRITE): tests/ext2write.c $(EXT2_SRCS) $(EXT2_WRITE_SRCS) $(wildcard kernel/fs/ext2_*.h) kernel/storage/blk_core.h \
              kernel/storage/blk_core_save.h
	@mkdir -p $(dir $@)
	$(UNIT_CC) $(UNIT_CFLAGS) tests/ext2write.c $(EXT2_SRCS) $(EXT2_WRITE_SRCS) -o $@

ext2core: $(EXT2_OBJS) $(EXT2DUMP) $(EXT2_WRITE_OBJS) $(EXT2WRITE)

$(BUILD)/unit/test_ext2_core: $(EXT2_SRCS)
# 1.4 stage 8: the VFS adapter's suite includes it and the core.
$(BUILD)/unit/test_ext2_vfs: $(EXT2_SRCS) kernel/fs/ext2_vfs.c
# 1.4 stage 9: the write core's and the save order's suites include them.
$(BUILD)/unit/test_ext2_write: $(EXT2_SRCS) $(EXT2_WRITE_SRCS)
$(BUILD)/unit/test_blk_core_save: kernel/storage/blk_core_save.c
# 1.4 stage 10: the read-write VFS adapter's suite includes the adapter, its
# writer, the write core and the save order.
$(BUILD)/unit/test_ext2_vfs_rw: $(EXT2_SRCS) $(EXT2_WRITE_SRCS) kernel/fs/ext2_vfs.c kernel/fs/ext2_vfs_rw.c
# 1.5 stage 6: the ACPI tables' suite includes their pure core.
$(BUILD)/unit/test_acpi_core: kernel/power/acpi_core.c kernel/power/acpi_core.h
# 1.5 stage 11: the Files and Trash cores' suites include their pure cores
# (and the fake filesystem, tests/files_fakefs.h). The host tool filesdump
# runs the same cores for tests/files_ref.py (part static), built plainly and
# with AddressSanitizer and UndefinedBehaviorSanitizer; test_files_core needs
# both, so make unit (and the Kali trial) compiles them too.
FILES_SRCS := kernel/files/files_core.c kernel/files/trash_core.c
FILES_DEPS := $(FILES_SRCS) kernel/files/files_core.h kernel/files/trash_core.h tests/files_fakefs.h \
              kernel/files/undo_core.h
FILESDUMP := $(BUILD)/filesdump
FILESDUMP_ASAN := $(BUILD)/filesdump-asan
$(FILESDUMP): tests/filesdump.c $(FILES_DEPS)
	@mkdir -p $(dir $@)
	$(UNIT_CC) $(UNIT_CFLAGS) tests/filesdump.c $(FILES_SRCS) -o $@
$(FILESDUMP_ASAN): tests/filesdump.c $(FILES_DEPS)
	@mkdir -p $(dir $@)
	gcc -m64 -std=gnu11 -O1 -g -fno-omit-frame-pointer -fsanitize=address,undefined -fno-sanitize-recover=all \
	    -Wall -Wextra -I. tests/filesdump.c $(FILES_SRCS) -o $@
filesdump: $(FILESDUMP) $(FILESDUMP_ASAN)
$(BUILD)/unit/test_files_core: $(FILES_DEPS) | $(FILESDUMP) $(FILESDUMP_ASAN)
$(BUILD)/unit/test_trash_core: kernel/files/trash_core.c kernel/files/trash_core.h
# 1.5 stage 15e: the M panel's pins (the suite includes their pure core).
$(BUILD)/unit/test_pins_core: kernel/files/pins_core.c kernel/files/pins_core.h
# 1.6a S4c-2: the saved settings (the suite includes their pure core).
$(BUILD)/unit/test_settings_core: kernel/settings/settings_core.c kernel/settings/settings_core.h
# ... and the Settings window's suite, with their names.
$(BUILD)/unit/test_ui_settings: kernel/settings/settings_core.c kernel/settings/settings_core.h
# 1.5 stage 12: the Files window's suite includes the Files core (the path bar).
$(BUILD)/unit/test_ui_files: kernel/files/files_core.c kernel/files/files_core.h
# 1.5 stage 13: the Files actions' suite includes their pure core and the
# Files and Trash cores it calls.
$(BUILD)/unit/test_files_ops: kernel/files/files_ops.c kernel/files/files_ops.h $(FILES_SRCS) \
                              kernel/files/files_core.h kernel/files/trash_core.h
# 1.5 stage 13: the Files app's wiring suite includes files_app.c itself, the
# cores it calls and the VFS under it (vfs_core over ramfs_core).
$(BUILD)/unit/test_ui_fileswire: kernel/display/files_app.c kernel/files/files_ops.c kernel/files/files_ops.h \
                                 $(FILES_SRCS) kernel/files/files_core.h kernel/files/trash_core.h \
                                 kernel/files/pins_core.c kernel/files/pins_core.h \
                                 kernel/files/undo_core.c kernel/files/undo_core.h \
                                 kernel/settings/settings_core.c kernel/settings/settings_core.h \
                                 kernel/fs/path_core.c kernel/fs/mount_core.c kernel/fs/ramfs_core.c kernel/fs/vfs_core.c
# 1.6 stage 3: undo and redo's pure core (its suite includes it).
$(BUILD)/unit/test_undo_core: kernel/files/undo_core.c kernel/files/undo_core.h

toolkit: $(TOOLKIT_OBJS)

# Reproducible build (0.8): copy the sources into two fresh trees and build
# each from clean. Tree b is built with a `find` that lists files in reverse
# order, so a link order that followed the file system would show up as a
# different binary. madire.elf and madire.kernel must be byte-identical in
# both trees, and to the kernel of this build (the one the QEMU tests boot).
# The ISO is not covered: it is not reproducible (see the watch items in
# docs/PROGRESS.md).
# tests/qemu-tests.sh reports the result.
REPRO := $(BUILD)/repro
repro: $(KERNEL) $(UIFONT)
	rm -rf $(REPRO) && mkdir -p $(REPRO)/a $(REPRO)/b $(REPRO)/bin
	find Makefile boot kernel drivers linker user scripts/user-images.sh scripts/make-font.py \
	    scripts/make-wallpaper.py scripts/make-shadow.py third_party/terminus \
	    scripts/make-uifont.c third_party/inter third_party/stb_truetype \
	    -type f | LC_ALL=C sort > $(REPRO)/files
	tar -cf - -T $(REPRO)/files | tar -xf - -C $(REPRO)/a
	tar -cf - -T $(REPRO)/files | tar -xf - -C $(REPRO)/b
	printf '#!/bin/sh\n%s "$$@" | LC_ALL=C sort -r\n' "$$(command -v find)" > $(REPRO)/bin/find
	chmod +x $(REPRO)/bin/find
	$(MAKE) -s -C $(REPRO)/a all >/dev/null
	PATH="$(abspath $(REPRO)/bin):$$PATH" $(MAKE) -s -C $(REPRO)/b all >/dev/null
	cd $(REPRO) && sha256sum a/build/madire.elf b/build/madire.elf a/build/madire.kernel \
	    b/build/madire.kernel ../madire.kernel a/build/madire-ui.font b/build/madire-ui.font \
	    ../madire-ui.font > sha256.txt
	cmp $(REPRO)/a/build/madire.elf $(REPRO)/b/build/madire.elf && \
	cmp $(REPRO)/a/build/madire.kernel $(REPRO)/b/build/madire.kernel && \
	cmp $(REPRO)/a/build/madire.kernel $(KERNEL) && \
	cmp $(REPRO)/a/build/madire-ui.font $(REPRO)/b/build/madire-ui.font && \
	cmp $(REPRO)/a/build/madire-ui.font $(UIFONT) && \
	echo "identical" > $(REPRO)/result || echo "different" > $(REPRO)/result
	@echo "Reproducible build: $$(cat $(REPRO)/result)"

# 1.5 stage 1 (plan C9): the ISO built a second time from the same files, at
# least 2 s after the first, into build/isorepro (the staging folder
# build/isodir is made again); part static compares the two ISOs. The second
# build's output goes to build/isorepro/build.log; a failed second build
# leaves no ISO there (the log's last 20 lines are printed), and the check
# fails.
ISOREPRO := $(BUILD)/isorepro
isorepro: $(ISO)
	rm -rf $(ISOREPRO) && mkdir -p $(ISOREPRO)
	sleep 2
	$(MAKE) -s ISO=$(ISOREPRO)/madire-os.iso $(ISOREPRO)/madire-os.iso > $(ISOREPRO)/build.log 2>&1 || rm -f $(ISOREPRO)/madire-os.iso
	@test -f $(ISOREPRO)/madire-os.iso || { echo "ISO built again: FAILED; the last 20 lines of $(ISOREPRO)/build.log:"; tail -n 20 $(ISOREPRO)/build.log; }
	@echo "ISO built again: $$(sha256sum < $(ISO) | cut -d' ' -f1) and $$(sha256sum < $(ISOREPRO)/madire-os.iso 2>/dev/null | cut -d' ' -f1)"

# 1.0 stage 1 (D1): the padded test kernel (2 MiB of .bss more since stage 5:
# the kernel itself is past 2 MiB, so the pad takes it past 4 MiB) in build/pad,
# for the [1.0] checks in tests/qemu-part-4.sh. A failed build is reported
# and leaves no kernel there, so those checks fail without stopping the run.
PAD_BUILD := $(BUILD)/pad
padkernel:
	@echo "KERNEL_PAD_REFUSAL (make -n KERNEL_PAD=1, the default BUILD; a dry run): $$($(MAKE) -n KERNEL_PAD=1 BUILD=build all 2>&1 | grep -m1 'KERNEL_PAD' || echo 'NOT REFUSED')"
	@rm -rf $(PAD_BUILD)
	@start=$$(date +%s); \
	if $(MAKE) -s BUILD=$(PAD_BUILD) KERNEL_PAD=2M all > $(BUILD)/padkernel.log 2>&1; \
	then echo "PADKERNEL_BUILD_SECONDS=$$(( $$(date +%s) - start ))"; \
	else echo "PADKERNEL_BUILD=FAILED (see $(BUILD)/padkernel.log)"; rm -f $(PAD_BUILD)/madire.kernel; fi

test: unit user elfcheck splashdump desktopdump pointerdump toolkit ext2core $(ISO) $(BUILD)/limine.conf $(BUILD)/wallpaper.png repro isorepro padkernel
	bash tests/qemu-tests.sh $(KERNEL) $(ISO)

# 0.12 (stage 0c): one part of the QEMU tests (make test-shard SHARD=<part>;
# the parts: bash tests/qemu-tests.sh --list-parts), for the parallel jobs
# of .github/workflows/regression.yml. The unit tests and make repro run
# only in one part each (see below), so a sharded run runs them once; the padded test
# kernel (1.0) is built only for part 4, which boots it. 1.4 stage 11: the
# stress part's power cuts need the host tool ext2write (their model).
# 1.5 stage 15a: part 7 holds the 1.4 storage sections moved from part
# static, so it needs the ext2 host tools (ext2core) too. 1.6a R3: part 10
# compares R3's scenes with the model, as part 8 does (splashdump desktopdump);
# 1.6a D2: part 11 D2's.
# 1.6a R4-4 (the owner's decision on R4-3c's runs, 27 Dec 2026): the unit
# tests run only with SHARD=unit, a job of their own (part unit holds no
# check); make repro stays with SHARD=static, which now builds filesdump
# itself (tests/files_ref.py's host tools; make unit built them before).
SHARD ?= static
test-shard: user elfcheck $(ISO) $(BUILD)/limine.conf $(BUILD)/wallpaper.png $(if $(filter static,$(SHARD)),repro isorepro splashdump desktopdump pointerdump toolkit ext2core filesdump) $(if $(filter unit,$(SHARD)),unit) \
            $(if $(filter 4,$(SHARD)),padkernel) $(if $(filter 7,$(SHARD)),ext2core) $(if $(filter 8,$(SHARD)),splashdump desktopdump) $(if $(filter 10 11,$(SHARD)),splashdump desktopdump) $(if $(filter stress,$(SHARD)),$(EXT2WRITE))
	bash tests/qemu-tests.sh $(KERNEL) $(ISO) --shard $(SHARD)

run: $(ISO)
	qemu-system-x86_64 -cdrom $(ISO) -serial stdio

clean:
	rm -rf $(BUILD)

-include $(OBJS:.o=.d) $(TOOLKIT_SRCS:%.c=$(BUILD)/%.d) $(EXT2_OBJS:.o=.d) $(EXT2_WRITE_OBJS:.o=.d)
