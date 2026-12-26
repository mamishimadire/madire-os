#ifndef MADIRE_MEMORY_VM_LAYOUT_H
#define MADIRE_MEMORY_VM_LAYOUT_H

/*
 * Madire OS virtual memory layout (x86-64, 4-level paging, higher-half
 * kernel since 0.8). Every layout constant lives here.
 *
 * Lower half: nothing is mapped (PML4 slot 0 is empty). Every address in
 * 0-4 GiB faults, including page 0 (NULL, the real-mode IVT and the BIOS
 * data area). The boot stub's temporary tables DO map 0-4 GiB here, until
 * paging_init() loads the kernel's own tables. Free RAM is mapped nowhere.
 *
 * Upper half, one PML4 slot per area:
 *   slot 256  (0.8) the physical view: VM_PHYS_VIEW_BASE + physical address
 *             for the low 1 MiB and the boot data only (never free RAM,
 *             page 0 or the kernel image); phys_view() below
 *   slot 506  (1.2) the display, only on boots with a usable framebuffer
 *             (kernel/display/display.h): the framebuffer at VM_FB_BASE
 *             (plus its offset in its first page) and the back buffer,
 *             frames of free RAM, at VM_BACKBUF_BASE; each area up to
 *             1 GiB, so each has its own page directory. 1.3 stage 3: a
 *             third area at VM_DESKTOP_BASE, the desktop's (the
 *             background cache, frames of free RAM), mapped when the
 *             desktop starts (kernel/display/desktop.h), never unmapped;
 *             1.5 stage 12: a fourth area at VM_FILES_BASE, the Files
 *             window's memory (frames of free RAM, zeroed when mapped)
 *             while it is open, and the Text Viewer's at VM_VIEWER_BASE
 *             while it is open; every page unmapped (its TLB entry
 *             invalidated) before its frame is given back at the close
 *             (kernel/display/files_app.c); since 1.5 stage 15b Files'
 *             area and the desktop icons' (VM_DESKF_BASE) are mapped
 *             once when the desktop starts and never unmapped
 *   slot 507  (0.9) kernel thread stacks: VM_KSTACK_BASE, one 32 KiB slot
 *             per thread (16 KiB unmapped guard, then the 16 KiB stack);
 *             kernel/proc/sched_core.h
 *   slot 508  VM_TEST_PAGE (paging self-test), VM_WINDOW (physical access);
 *             1.4 stage 4, only on boots that find an AHCI controller
 *             (docs/plans/1.4.md, D4, C3): its registers at VM_DEVREG_BASE
 *             (uncached, PTE_PCD|PTE_PWT), and the storage area at
 *             VM_STORAGE_BASE: the controller's DMA structures, then the
 *             block cache's pages from VM_BLK_CACHE_BASE (frames of free
 *             RAM, write-back), and (1.4 stage 10, a read-write mount only)
 *             the store of unsaved changes from VM_SV_BASE and one write
 *             command's pages at VM_SV_RUN_BASE; 1.5 stage 5, while a
 *             volume is mounted: the ext2 read core's buffers at
 *             VM_EXT2_CORE_BASE and (read-write) the write core's tables
 *             at VM_EXT2_WT_BASE; each area in its own 1 GiB (its own page
 *             directory), mapped after the freeze (slot 508's PDPT exists
 *             from paging_init(), so no PML4 entry is added)
 *   slot 509  VM_HEAP_BASE: kernel heap, grows up to VM_HEAP_MAX
 *   slot 510  the recursive mapping: every page table, and the PML4 itself
 *             at VM_PML4
 *   slot 511  (0.8) the higher-half kernel image: VM_KERNEL_VIRT_OFFSET +
 *             physical address; kernel_phys() below
 *             (code read-only + executable, rodata read-only, the rest
 *             read/write, the two stack guard pages unmapped)
 */

#include <stdint.h>

#define VM_NULL_GUARD_END     0x0000000000001000ull
#define VM_LOW_MAP_START      0x0000000000001000ull
#define VM_LOW_MAP_END        0x0000000000100000ull

#define VM_DISPLAY_INDEX      506u
#define VM_FB_BASE            0xFFFFFD0000000000ull
#define VM_BACKBUF_BASE       0xFFFFFD0040000000ull /* VM_FB_BASE + 1 GiB */
#define VM_DESKTOP_BASE       0xFFFFFD0080000000ull /* VM_FB_BASE + 2 GiB (1.3) */
#define VM_DISPLAY_AREA       0x0000000040000000ull /* each area's size */
/* 1.5 stage 12 (docs/plans/1.5.md, C5, the S12 approvals): one Files
 * window and one Text Viewer at once, each its own pages, both in one page
 * table (the first 2 MiB of the area), each with unmapped pages after it.
 * 1.5 stage 13 (Q3): the Files window's area grows to 256 pages (the
 * clipboard, the Trash's columns and buffers), up to VM_VIEWER_BASE; it
 * uses fewer, so unmapped pages still follow it. */
#define VM_FILES_BASE         0xFFFFFD00C0000000ull /* VM_FB_BASE + 3 GiB */
#define VM_FILES_PAGES        256u                  /* 1 MiB at most (1.5 stage 13: was 160) */
#define VM_VIEWER_BASE        0xFFFFFD00C0100000ull /* VM_FILES_BASE + 1 MiB */
#define VM_VIEWER_PAGES       32u                   /* 128 KiB at most */
/* 1.5 stage 15b (docs/plans/1.5.md, note (16), the owner's decision D1 on
 * the S15b report): Files' area is mapped and zeroed once when the desktop
 * starts and kept until the power-off (the Files window only shows it: one
 * clipboard and one job engine for Files and the desktop); the desktop's
 * icons (the Desktop folder's items, their names and the rename field) in
 * their own area here, mapped and zeroed with it, in the same page table,
 * with unmapped pages before it (after the Text Viewer's) and after it. */
#define VM_DESKF_BASE         0xFFFFFD00C0140000ull /* VM_FILES_BASE + 1.25 MiB */
#define VM_DESKF_PAGES        32u                   /* 128 KiB at most */
/* 1.6 stage 3 (docs/plans/1.6.md C3; the S3 pre-code report's Q1, the
 * owner's approval of 13 Dec 2026): undo and redo's history (one for Files
 * and the desktop) in its own area, mapped and zeroed with Files' areas
 * when the desktop starts (all three or none), kept until the power-off,
 * in the same page table, with unmapped pages before it (after the
 * desktop icons') and after it. Never written to a disk: empty at every
 * start. */
#define VM_UNDO_BASE          0xFFFFFD00C0180000ull /* VM_FILES_BASE + 1.5 MiB */
#define VM_UNDO_PAGES         16u                   /* 64 KiB */
/* 1.6a R1 (docs/plans/1.6.md C7.6): the graphics effects' memory
 * (kernel/display/ui_fx.h: the smooth corners' masks and a window's corner
 * scratch), in the same page table after the undo history, with unmapped
 * pages between. VM_FX_PAGES is the most the plan counts (with R4's blur);
 * each stage maps only what it uses (R1: desktop.c's DESK_FX_PAGES).
 * 1.6a R4-2 (R-15, the owner's approved deviation): 96 pages, for the
 * wallpaper's frosted copy (up to 73 pages at the plan's modes: 1680x1050
 * at 125 %; desktop.c keeps the copy off above 85), the
 * most that still ends inside the Files areas' page table (checked
 * below). */
#define VM_FX_BASE            0xFFFFFD00C01A0000ull /* VM_FILES_BASE + 1.625 MiB */
#define VM_FX_PAGES           96u
/* The owner's build-time check (Q1): the display areas in slot 506's 4th
 * GiB do not overlap, and the four Files areas share the first 2 MiB (one
 * page table). */
#define VM_AREA_END(base, pages) ((base) + (uint64_t)(pages) * 0x1000ull)
_Static_assert(VM_AREA_END(VM_FILES_BASE, VM_FILES_PAGES) <= VM_VIEWER_BASE, "Files' area ends before the Viewer's");
_Static_assert(VM_AREA_END(VM_VIEWER_BASE, VM_VIEWER_PAGES) <= VM_DESKF_BASE,
               "the Viewer's area ends before the desktop icons'");
_Static_assert(VM_AREA_END(VM_DESKF_BASE, VM_DESKF_PAGES) <= VM_UNDO_BASE,
               "the desktop icons' area ends before the undo history's");
_Static_assert(VM_AREA_END(VM_UNDO_BASE, VM_UNDO_PAGES) <= VM_FX_BASE,
               "the undo history ends before the effects' area");
_Static_assert(VM_AREA_END(VM_FX_BASE, VM_FX_PAGES) <= VM_FILES_BASE + 0x200000ull,
               "the effects' area ends inside the Files areas' page table (2 MiB)");
_Static_assert(VM_DESKTOP_BASE + VM_DISPLAY_AREA <= VM_FILES_BASE, "the desktop's area ends before Files'");
_Static_assert(VM_FILES_BASE + 0x200000ull <= VM_FB_BASE + 4u * VM_DISPLAY_AREA, "Files' page table in slot 506");

#define VM_KSTACK_INDEX       507u
#define VM_KSTACK_BASE        0xFFFFFD8000000000ull

#define VM_TEST_PAGE          0xFFFFFE0000000000ull
#define VM_WINDOW             0xFFFFFE0000001000ull
#define VM_STORAGE_INDEX      508u                   /* 1.4 stage 4: slot 508's new areas */
#define VM_DEVREG_BASE        0xFFFFFE0040000000ull  /* VM_TEST_PAGE + 1 GiB */
#define VM_DEVREG_PAGES       4u                     /* the registers' pages, at most */
#define VM_STORAGE_BASE       0xFFFFFE0080000000ull  /* VM_TEST_PAGE + 2 GiB */
#define VM_STORAGE_DMA_PAGES  64u                    /* 2 per port, 32 ports */
#define VM_BLK_CACHE_BASE     0xFFFFFE0080200000ull  /* VM_STORAGE_BASE + 2 MiB */
#define VM_BLK_CACHE_PAGES    512u                   /* 2 MiB, the cache's most */
/* 1.4 stage 10, only on a read-write mount (kernel/fs/ext2_disk.c): the
 * changes not yet saved (blk_core_save.h's 1 KiB chunks), as many pages as
 * the cache may have, then the 4 pages of one write command's bytes. */
#define VM_SV_BASE            0xFFFFFE0080400000ull  /* VM_STORAGE_BASE + 4 MiB */
#define VM_SV_PAGES           512u                   /* 2 MiB at most */
#define VM_SV_RUN_BASE        0xFFFFFE0080600000ull  /* VM_SV_BASE + 2 MiB */
#define VM_SV_RUN_PAGES       4u                     /* 16 KiB: BLK_SV_RUN_MAX chunks */
/* 1.5 stage 5 (docs/plans/1.5.md, C2), only while a disk's volume is
 * mounted (kernel/fs/ext2_disk.c): the read core's buffers (struct
 * ext2_bufs), mapped first, then the write core's tables (struct
 * ext2_wbufs and the store's entries), only for a read-write mount; frames
 * of free RAM, write-back, zeroed when mapped. Both in the page table of
 * VM_SV_RUN_BASE's 2 MiB, each area with unmapped pages after it. */
#define VM_EXT2_CORE_BASE     0xFFFFFE0080640000ull  /* VM_SV_RUN_BASE + 256 KiB */
#define VM_EXT2_CORE_PAGES    8u                     /* 32 KiB at most (7 used) */
#define VM_EXT2_WT_BASE       0xFFFFFE0080680000ull  /* VM_SV_RUN_BASE + 512 KiB */
#define VM_EXT2_WT_PAGES      32u                    /* 128 KiB at most (28 used) */

#define VM_HEAP_BASE          0xFFFFFE8000000000ull
#define VM_HEAP_INITIAL       (64u * 1024)
#define VM_HEAP_MAX           (16u * 1024 * 1024)
#define VM_HEAP_GROW_MIN      (16u * 1024)

#define VM_RECURSIVE_INDEX    510u
#define VM_RECURSIVE_BASE     0xFFFFFF0000000000ull
#define VM_PML4               0xFFFFFF7FBFDFE000ull

#define VM_KERNEL_HIGH_INDEX  511u
#define VM_KERNEL_VIRT_OFFSET 0xFFFFFFFF80000000ull /* virtual = this + physical */

#define VM_PHYS_VIEW_INDEX    256u
#define VM_PHYS_VIEW_BASE     0xFFFF800000000000ull /* virtual = this + physical */

/*
 * 0.10: a process's lower half (its own tables; the upper half is the
 * kernel's, shared). User pages lie in [VM_USER_MIN, VM_USER_TOP): nothing
 * below 4 MiB (NULL and small offsets from it always fault), and the last
 * canonical page below the hole is never mapped. A program's code and
 * read-only data are at VM_USER_TEXT (read + execute), its data and bss at
 * VM_USER_DATA (read + write, no-execute), and its stack ends at
 * VM_USER_STACK_TOP, with nothing mapped below it.
 */
#define VM_USER_MIN           0x0000000000400000ull
#define VM_USER_TOP           0x00007FFFFFFFF000ull /* exclusive */
#define VM_USER_TEXT          0x0000000000400000ull
#define VM_USER_DATA          0x0000000000500000ull
#define VM_USER_STACK_TOP     VM_USER_TOP
#define VM_USER_STACK_SIZE    (32u * 1024)

/* Where the kernel reads a physical address that lies in the physical view
 * (low 1 MiB, boot data). Anything else is not mapped there. */
static inline void *phys_view(uint64_t phys)
{
    return (void *)(uintptr_t)(VM_PHYS_VIEW_BASE + phys);
}

/* The physical address of a kernel-image virtual address (slot 511). */
static inline uint64_t kernel_phys(uint64_t virt)
{
    return virt - VM_KERNEL_VIRT_OFFSET;
}

#endif
