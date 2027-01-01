/* The Files app's wiring (1.5 stage 13, the owner's condition after the
 * first sharded run: files_app_setup did not copy env->menu, so no Files
 * menu ever opened). kernel/display/files_app.c itself is included and set
 * up as kernel/display/desktop.c sets it up: files_app_options, every
 * field of struct files_app_env, files_app_setup; its open hook calls the
 * window manager's ui_wm_open and its menu hook calls ui_menus_open_at,
 * as desk_files_open and desk_files_menu do. Under it the real VFS (vfs_core
 * over ramfs_core) holds /home/user and a Trash with one item; the kernel
 * calls Files makes beside those (the page allocator, the page tables, the
 * VFS lock, the disk, the log) are stubs here, and Files' memory area
 * (VM_FILES_BASE) is a static buffer. Checked: every hook of the
 * environment is the one passed in; a right press on an item opens the
 * Files item menu at the press, on empty space the Files space menu; the
 * Menu key opens the item menu at the focused item, by the keyboard; in the
 * Trash view a right press on its item opens the Trash item menu, on empty
 * space the Trash space menu; each time the menu is really open in the
 * desktop's menus (ui_menus) with the greyed rows Files asked for. And a
 * copy's writes (after run 44874459260): a short write then the rest; a
 * write that moves nothing (0 or ENOSPC) is "the disk is full" with the
 * partial file removed; a real I/O error is "a disk error occurred" (the
 * filesystem's write wrapped, fw_write). The toolkit's modules are
 * included directly; surface_core.c, wallpaper_core.c
 * and coverage_core.c are linked (the Makefile). */
#include <stdarg.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include "tests/unit/unit.h"
#include "kernel/display/tokens.h"
#include "kernel/display/ui_theme.c"         /* 1.6a stage 4a: the colour table */
#include "kernel/display/ui_rect.c"
#include "kernel/display/ui_draw.c"
#include "kernel/display/ui_font_aa.c"
#include "kernel/display/ui_fx.c"            /* 1.6a R1: the window's v0.3 frame */
#include "kernel/display/icons.c"
#include "kernel/display/ui_icon.c"
#include "kernel/display/cicons.c"
#include "kernel/display/ui_cicon.c"
#include "kernel/display/ui_about.c"
#include "kernel/display/ui_widget.c"
#include "kernel/display/ui_window.c"
#include "kernel/display/ui_menu.c"
#include "kernel/display/ui_dialog.c"
#include "kernel/display/ui_appgrid.c"      /* 1.6a R4-3: ui_menus.c's App grid */
#include "kernel/display/ui_menus.c"
#include "kernel/display/ui_textfield.c"
#include "kernel/display/ui_textclip.c"      /* 1.5 stage 15d: the text field's clipboard rules */
#include "kernel/display/ui_list.c"
#include "kernel/display/ui_files.c"
#include "kernel/display/ui_viewer.c"
#include "kernel/display/ui_deskicons.c"      /* 1.5 stage 15b: the desktop's icons */
#include "kernel/display/ui_deskdraw.c"
#include "kernel/display/ui_desklayout.c"   /* 1.6a D1: the desktop icons' places */
#include "kernel/files/files_core.c"
#include "kernel/files/trash_core.c"
#include "kernel/files/pins_core.c"         /* 1.5 stage 15e: the M panel's pins */
#include "kernel/files/undo_core.c"         /* 1.6 stage 3: undo and redo */
#include "kernel/settings/settings_core.c" /* 1.6a S4c-2: the saved settings */
#include "kernel/files/files_ops.c"
#include "kernel/fs/path_core.c"
#include "kernel/fs/mount_core.c"
#include "kernel/fs/ramfs_core.c"
#include "kernel/fs/vfs_core.c"
#include "kernel/memory/vm_layout.h"

/* Files' memory area: a static buffer in place of VM_FILES_BASE's pages
 * (the stubs below map nothing; Files zeroes and uses the buffer). */
static uint8_t fw_area[VM_FILES_PAGES * 4096u] __attribute__((aligned(4096)));
#undef VM_FILES_BASE
#define VM_FILES_BASE ((uint64_t)(uintptr_t)fw_area)
/* 1.5 stage 15b: the desktop icons' area (VM_DESKF_BASE), likewise. */
static uint8_t fw_darea[VM_DESKF_PAGES * 4096u] __attribute__((aligned(4096)));
#undef VM_DESKF_BASE
#define VM_DESKF_BASE ((uint64_t)(uintptr_t)fw_darea)
/* 1.6 stage 3: the undo history's area (VM_UNDO_BASE), likewise. */
static uint8_t fw_uarea[VM_UNDO_PAGES * 4096u] __attribute__((aligned(4096)));
#undef VM_UNDO_BASE
#define VM_UNDO_BASE ((uint64_t)(uintptr_t)fw_uarea)

#include "kernel/display/files_app.c"
#include "kernel/display/pointer_core.c"   /* 1.5 stage 14b: pointer_choose, as desktop.c weighs Files' kind */

/* ---- the kernel calls Files makes, as stubs ---- */

static struct ramfs fw_fs;
static struct vfs fw_vfs;
static struct paging_stats fw_pstats;
static uint32_t fw_frames;
static int fw_holds;
static bool fw_disk;                    /* Disk mode's wording ("the disk is full") */

struct vfs *vfs_root(void)
{
    return &fw_vfs;
}

struct ramfs *vfs_ramfs(void)
{
    return &fw_fs;
}

int64_t vfs_now(void)
{
    return 1795236000;
}

int vfs_live_home(uint32_t *made)
{
    *made = 0;
    return 0;
}

/* 1.6a S3 (F1, the owner's decision of 2026-12-17): run at the start of
 * every hold, before the kernel's code in it: another program's change
 * between two of the undo's holds (test_undo_xfs_foreign). */
static void (*fw_hold_hook)(void);

uint32_t fd_vfs_acquire(void)
{
    fw_holds++;
    if (fw_hold_hook)
        fw_hold_hook();
    return 0;
}

void fd_vfs_release(void)
{
    fw_holds--;
}

/* 1.6a S4c-2 (F3): the timer, fw_tick ticks on at each look at it. */
static uint64_t fw_ticks, fw_tick;
static uint32_t fw_looks;

uint64_t timer_ticks(void)
{
    fw_looks++;
    return fw_ticks += fw_tick;
}

bool ext2_disk_retry(int *r, uint32_t *tries)
{
    (void)r;
    (void)tries;
    return false;
}

/* As ext2_disk.c: a call answered -FS_EAGAIN is tried again after a save
 * (one takes fw_save_ticks), at most 3 times and never past deadline. */
static uint64_t fw_save_ticks;
static uint32_t fw_saves;
/* V4: a short write only waits for a save (ext2_disk_again), which then
 * makes the room: no limit on the writes any more. */
static bool fw_again;
static uint64_t fw_wmax;
static int fw_wleft = -1;

bool ext2_disk_again(void)
{
    return fw_again;
}

bool ext2_disk_retry_by(int *r, uint32_t *tries, uint64_t deadline)
{
    if (*r != -FS_EAGAIN || (deadline && fw_ticks >= deadline))
        return false;
    if (*tries >= 3u) {
        *r = -FS_ENOSPC;
        return false;
    }
    (*tries)++;
    fw_saves++;
    if (fw_again) {
        fw_again = false;
        fw_wmax = 0;
        fw_wleft = -1;
    }
    fw_ticks += fw_save_ticks;
    return !(deadline && fw_ticks >= deadline);
}

bool ext2_disk_mounted(void)
{
    return fw_disk;
}

static bool fw_disk_ro;                 /* 1.6 stage 3: Disk mode with /home read-only */

bool ext2_disk_rw(void)
{
    return fw_disk && !fw_disk_ro;
}

bool ext2_disk_df(struct ext2_disk_dfinfo *out)
{
    (void)out;
    return false;
}

/* 1.6 stage 3: ext2's operations (no node here has them: the RAM
 * filesystem's identity has generation 0) and its generation. */
const struct vfs_ops ext2_vfs_ops;
static uint32_t fw_gen_calls;

uint32_t ext2_vfs_generation(const struct vnode *n)
{
    (void)n;
    fw_gen_calls++;
    return 7u;
}

static bool fw_atapi;                   /* 1.5 stage 14b: This PC's CD drive */

bool ahci_has_atapi(void)
{
    return fw_atapi;
}

/* 1.6a S3: the log lines kept (the newest last, the oldest dropped when
 * full), so a test can check a reason the log gives. */
static char fw_klog[8192];
static size_t fw_klog_len;

void klogf(const char *fmt, ...)
{
    char line[512];
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(line, sizeof(line), fmt, ap);
    va_end(ap);
    if (n < 0)
        return;
    size_t k = strlen(line);
    if (fw_klog_len + k >= sizeof(fw_klog))
        fw_klog_len = 0;
    memcpy(fw_klog + fw_klog_len, line, k + 1);
    fw_klog_len += k;
}

/* The log since the last fw_klog_clear has a line containing text. */
static bool fw_klog_has(const char *text)
{
    return strstr(fw_klog, text) != NULL;
}

static void fw_klog_clear(void)
{
    fw_klog_len = 0;
    fw_klog[0] = '\0';
}

void kserialf(const char *fmt, ...)
{
    (void)fmt;
}

size_t ksnprintf(char *buf, size_t size, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    int n = vsnprintf(buf, size, fmt, ap);
    va_end(ap);
    if (size == 0 || n < 0)
        return 0;
    return (size_t)n < size ? (size_t)n : size - 1;
}

const struct paging_stats *paging_stats(void)
{
    return &fw_pstats;
}

uint32_t pmm_free_pages(void)
{
    return 4096u;
}

uint32_t memory_alloc_page(void)
{
    return 0x100000u + 0x1000u * ++fw_frames;
}

void memory_free_page(uint32_t addr)
{
    (void)addr;
}

enum vmm_result paging_map(uint64_t va, uint64_t phys, uint64_t flags)
{
    (void)va;
    (void)phys;
    (void)flags;
    return VMM_OK;
}

enum vmm_result paging_unmap(uint64_t va, uint64_t *phys_out)
{
    (void)va;
    if (phys_out)
        *phys_out = 0x101000u;
    return VMM_OK;
}

uint64_t paging_nx_flag(void)
{
    return 0;
}

/* ---- the RAM filesystem's memory and file pages ---- */

#define FW_POOL 128u                    /* 1.6a D1: 64 before; review E's file needs 10 more */
static unsigned char fw_pool[FW_POOL][RAMFS_PAGE] __attribute__((aligned(4096)));
static unsigned char fw_used[FW_POOL];

static uint64_t fw_palloc(void)
{
    for (unsigned i = 0; i < FW_POOL; i++) {
        if (!fw_used[i]) {
            fw_used[i] = 1;
            return (uint64_t)(i + 1) * RAMFS_PAGE;
        }
    }
    return 0;
}

static void fw_pfree(uint64_t frame)
{
    fw_used[frame / RAMFS_PAGE - 1] = 0;
}

static volatile void *fw_pmap(uint64_t frame)
{
    return fw_pool[frame / RAMFS_PAGE - 1];
}

static void fw_punmap(void)
{
}

static const struct ramfs_pages fw_source = { fw_palloc, fw_pfree, fw_pmap, fw_punmap };

static void *fw_halloc(size_t bytes)
{
    return malloc(bytes);
}

static void fw_hfree(void *p)
{
    free(p);
}

static const struct ramfs_mem fw_mem = { fw_halloc, fw_hfree };

static int64_t fw_clock(void)
{
    return 1795236000;
}

/* The filesystem's write as a disk can answer it (the copy cases): at most
 * fw_wmax bytes a write (a short write; 0 no limit); after fw_wleft
 * writes, nothing moves (0, or -FS_ENOSPC with fw_wnospc; -1 never);
 * -FS_EIO for every write with fw_weio. Otherwise the RAM filesystem's. */
static struct vfs_ops fw_ops;           /* fw_wmax, fw_wleft: above */
static bool fw_wnospc, fw_weio;
static int fw_writes;

/* 1.6a D1 (the owner's guard, 27 Dec 2026): with fw_wover, a write of the
 * desktop's layout file's first bytes writes a file of the same length
 * whose two places overlap instead (a writer's fault). */
static bool fw_wover;

/* 1.6a D1 (the third review): with fw_wdrop, such a write stores the
 * file without its last line but says it wrote every byte (a size the
 * guard's read back does not find). */
static bool fw_wdrop;

/* 1.6a S4c-2: with fw_wflip, a write holding "zz" (a damaged layout file's
 * copy) stores "zy" and says it wrote every byte. */
static bool fw_wflip;
/* ... and with fw_wset, a settings file with "accent=teal" stores "rose":
 * as good a file, with another choice in it. */
static bool fw_wset;
/* ... and the next fw_wagain writes ask for a save first (-FS_EAGAIN). */
static uint32_t fw_wagain;

static int64_t fw_write(void *fs, struct vnode *file, uint64_t off, const void *buf, uint64_t len)
{
    static char over[8192];
    for (uint64_t i = 0; fw_wset && len <= sizeof(over) && i + 11u < len; i++)
        if (memcmp((const char *)buf + i, "accent=teal", 11) == 0) {
            memcpy(over, buf, len);
            memcpy(over + i + 7u, "rose", 4);
            return ramfs_ops.write(fs, file, off, over, len);
        }
    for (uint64_t i = 0; fw_wflip && len <= sizeof(over) && i + 1u < len; i++)
        if (((const char *)buf)[i] == 'z' && ((const char *)buf)[i + 1u] == 'z') {
            memcpy(over, buf, len);
            over[i + 1u] = 'y';
            return ramfs_ops.write(fs, file, off, over, len);
        }
    /* 1.6a D2: version 2's head and settings line (was version 1's head). */
    static const char start[] = DESK_LAYOUT_HEAD2 "\nsize=medium auto=0 align=1 show=1\n20 22 /trash\n20 22 ";
    if (fw_wover && off == 0 && len > sizeof(start) && len <= sizeof(over) &&
        memcmp(buf, DESK_LAYOUT_HEAD2 "\n", sizeof(DESK_LAYOUT_HEAD2)) == 0) {
        memcpy(over, start, sizeof(start) - 1u);
        memset(over + sizeof(start) - 1u, 'x', len - sizeof(start));
        over[len - 1u] = '\n';
        buf = over;
    }
    if (fw_wdrop && off == 0 && len > sizeof(DESK_LAYOUT_HEAD2) &&
        memcmp(buf, DESK_LAYOUT_HEAD2 "\n", sizeof(DESK_LAYOUT_HEAD2)) == 0) {
        uint64_t cut = len - 1u;
        while (cut > 0 && ((const char *)buf)[cut - 1u] != '\n')
            cut--;
        int64_t w = ramfs_ops.write(fs, file, off, buf, cut);
        return w == (int64_t)cut ? (int64_t)len : w;
    }
    fw_writes++;
    if (fw_weio)
        return -FS_EIO;
    if (fw_wagain) {
        fw_wagain--;
        return -FS_EAGAIN;
    }
    if (fw_wleft == 0)
        return fw_wnospc ? -FS_ENOSPC : 0;
    if (fw_wleft > 0)
        fw_wleft--;
    if (fw_wmax && len > fw_wmax)
        len = fw_wmax;
    return ramfs_ops.write(fs, file, off, buf, len);
}

/* 1.6a D1 (review D): the filesystem's read with a fault: -FS_EIO with
 * fw_reio, nothing read (a short read) with fw_rzero; the third review: at
 * most fw_rmax bytes a read (0: no limit). */
static bool fw_reio, fw_rzero;
static uint64_t fw_rmax;
/* 1.6a S4c-2 (F1, F4): every read of one file (its node's number; 0:
 * none) fails; with fw_rback the two faults above are for the layout
 * file being written only (desktop-layout.new, read back before it
 * replaces the old one). */
static uint64_t fw_rino;
static bool fw_rback;
static int fw_reads;

static int64_t fw_read(void *fs, struct vnode *file, uint64_t off, void *buf, uint64_t len)
{
    struct vnode *back = NULL;
    fw_reads++;
    bool on = !fw_rback || (vfs_lookup(&fw_vfs, fw_vfs.root, DESK_LAYOUT_FILE_NEW, &back) == 0 && back == file);
    if ((fw_reio && on) || (fw_rino && file->ino == fw_rino))
        return -FS_EIO;
    if (fw_rzero && on)
        return 0;
    if (fw_rmax && len > fw_rmax)
        len = fw_rmax;
    return ramfs_ops.read(fs, file, off, buf, len);
}

static void fw_dir(const char *path)
{
    CHECK_EQ(vfs_create(&fw_vfs, fw_vfs.root, path, VNODE_DIR, 0755, NULL), 0);
}

static void fw_file(const char *path, const char *text)
{
    struct vnode *n = NULL;
    CHECK_EQ(vfs_create(&fw_vfs, fw_vfs.root, path, VNODE_FILE, 0644, &n), 0);
    if (n)
        CHECK_EQ(vfs_write(&fw_vfs, n, 0, text, strlen(text)), strlen(text));
}

/* ---- the desktop: its window manager and menus, at 100 % ---- */

static uint8_t fw_font_bits[2][256 * 16];
static struct font fw_font_store[2];
static struct ui_fonts fw_fonts;
static struct ui_damage fw_dmg;
static struct ui_wm fw_wm;
static struct ui_window fw_about, fw_console, fw_files_win, fw_viewer_win;
static struct ui_menus fw_mn;
static struct files_app_env fw_env;
/* 1.5 stage 15f: the taskbar's pins as Files last handed them over. */
static uint32_t fw_tb_n, fw_tb_calls;
static const char *fw_tb_key0;

static void fw_taskbar(uint32_t n, const struct ui_task_pin *pins)
{
    fw_tb_n = n;
    fw_tb_key0 = n ? pins[0].key : 0;
    fw_tb_calls++;
}
static uint64_t fw_now;

/* What files_app asked the menu hook for. */
static int fw_menu_calls;
static enum ui_menu_kind fw_kind;
static int32_t fw_x, fw_y;
static bool fw_by_key;
static uint16_t fw_greyed, fw_alt;     /* 1.5 stage 15e: 16 rows, and the rows shown as their alternative */

/* 1.5 stage 14b: the damage hook's calls and the last FW_DAMAGE_KEPT
 * rectangles it was given (the drag's badge must be one of them). */
#define FW_DAMAGE_KEPT 16
static int fw_damage_calls;
static struct rect fw_damage_rects[FW_DAMAGE_KEPT];

static void fw_damage(struct rect r)
{
    fw_damage_rects[fw_damage_calls % FW_DAMAGE_KEPT] = r;
    fw_damage_calls++;
}

/* r was given to the damage hook since fw_damage_calls was last cleared
 * (at most FW_DAMAGE_KEPT calls ago). */
static bool fw_damaged(struct rect r)
{
    for (int i = 0; i < fw_damage_calls && i < FW_DAMAGE_KEPT; i++) {
        struct rect d = fw_damage_rects[i];
        if (d.x == r.x && d.y == r.y && d.w == r.w && d.h == r.h)
            return true;
    }
    return false;
}

/* As desk_files_open: the window manager opens the window. */
static bool fw_open(struct ui_window *w)
{
    return ui_wm_open(&fw_wm, w);
}

/* As desk_files_menu: the desktop's menus open the Files menu. */
static void fw_menu(enum ui_menu_kind k, int32_t x, int32_t y, bool by_key, uint16_t greyed, uint16_t ticked,
                    uint16_t alt)
{
    fw_menu_calls++;
    fw_kind = k;
    fw_x = x;
    fw_y = y;
    fw_by_key = by_key;
    fw_greyed = greyed;
    fw_alt = alt;
    ui_menus_open_alt(&fw_mn, k, x, y, by_key, greyed, ticked, alt);
}

static void fw_clear(void)
{
    CHECK_EQ(fw_mn.lost_ev, 0);
    CHECK_EQ(fw_wm.lost_ev, 0);
    ui_menus_clear_events(&fw_mn);
    ui_wm_clear_events(&fw_wm);
    ui_damage_clear(&fw_dmg);
}

/* 1.6 stage 3: the undo history emptied (as files_app_start leaves it). */
static void fw_undo_empty(void)
{
    undo_init(&fa_u->hist, fa_u_arena, FA_UNDO_ARENA);
}

/* Every read or action Files started finished (one hold per pass). */
static void fw_settle(void)
{
    for (int k = 0; k < 4000 && (fa_reading || fa_job != FA_JOB_NONE); k++)
        files_app_poll(++fw_now);
    CHECK(!fa_reading && fa_job == FA_JOB_NONE);
    CHECK_EQ(fw_holds, 0);
}

static void fw_setup(void)
{
    for (int b = 0; b < 2; b++) {
        for (uint32_t k = 0; k < 256u * 16; k++)
            fw_font_bits[b][k] = (uint8_t)((k * (37u + 6u * b) + (k >> 3)) & (b ? 0xB5u : 0xA5u));
        fw_font_store[b] = (struct font){ 8, 16, 1, fw_font_bits[b] };
    }
    fw_fonts = (struct ui_fonts){ &fw_font_store[0], &fw_font_store[1], 0, 0, 0 };
    /* The filesystem: /home/user with a folder and a file, a hidden
     * .local holding the Trash with one item and its info file. */
    CHECK_EQ(ramfs_init(&fw_fs, &fw_mem, RAMFS_MAX_NODES), 0);
    ramfs_set_pages(&fw_fs, &fw_source, FW_POOL);
    fw_ops = ramfs_ops;
    fw_ops.write = fw_write;
    fw_ops.read = fw_read;              /* 1.6a D1 (review D) */
    vfs_mount(&fw_vfs, &fw_ops, &fw_fs, &fw_fs.root->vn, fw_clock);
    fw_dir("/home");
    fw_dir("/home/user");
    fw_dir("/home/user/Documents");
    fw_file("/home/user/a.txt", "alpha\n");
    fw_dir("/home/user/.local");
    fw_dir("/home/user/.local/share");
    fw_dir(TRASH_DIR);
    fw_dir(TRASH_DIR "/files");
    fw_dir(TRASH_DIR "/info");
    fw_file(TRASH_DIR "/files/old.txt", "old\n");
    fw_file(TRASH_DIR "/info/old.txt.trashinfo",
            "[Trash Info]\nPath=/home/user/old.txt\nDeletionDate=2026-11-20T10:00:00\n");
    /* The desktop (1024 x 768, the taskbar from 728). */
    ui_damage_init(&fw_dmg, 1024, 768);
    ui_wm_init(&fw_wm, 1024, 768, 728, 4, &fw_dmg);
    fw_about = (struct ui_window){ .name = "About", .title = "About", .icon = UI_ICON_ABOUT, .w = 352, .h = 377,
                                   .esc_closes = true };
    fw_console = (struct ui_window){ .name = "Console", .title = "Console", .icon = UI_ICON_CONSOLE, .w = 642,
                                     .h = 433 };
    ui_menus_init(&fw_mn, &fw_wm, &fw_about, &fw_console, (struct rect){ 0, 728, 40, 40 }, &fw_fonts);
    fw_mn.undo_acts = files_app_undo_acts;  /* 1.6 stage 3: as desktop.c connects it */
    fw_mn.child_bits = files_app_desk_child;        /* 1.6a D2: likewise */
    /* Files, field by field as desktop.c sets it up. */
    files_app_options(false, false, false);
    fw_env.files = &fw_files_win;
    fw_env.viewer = &fw_viewer_win;
    fw_env.scale = 4;
    fw_env.fonts = &fw_fonts;
    fw_env.area_w = 1024;
    fw_env.area_h = 728;
    fw_env.damage = fw_damage;
    fw_env.open = fw_open;
    fw_env.logging = false;
    fw_env.menu = fw_menu;
    fw_env.taskbar = fw_taskbar;        /* 1.5 stage 15f */
    files_app_setup(&fw_env);
    files_app_start();                  /* 1.5 stage 15b (D1): as desktop.c, once after the setup */
}

/* The Files window's layout now, its list placed in it (as files_app_right
 * places it). */
static struct ui_files_layout fw_layout(void)
{
    struct ui_files_layout lay;
    ui_files_layout(fw_files_win.r, 4, fw_fonts.regular, &fa_m->view, &lay);
    fa_m->list.r = lay.content;
    return lay;
}

/* A right press as desktop.c hands it on (no menu open before it); the
 * menu hook must have been called once. */
static void fw_right(int32_t x, int32_t y)
{
    CHECK(!fw_mn.menu_open);
    fw_menu_calls = 0;
    files_app_right(&fw_files_win, x, y);
    CHECK_EQ(fw_menu_calls, 1);
}

/* The menu opened is kind k, really open in the desktop's menus, by the
 * pointer or the keyboard, with the greyed rows Files asked for. */
static void fw_opened(enum ui_menu_kind k, bool by_key)
{
    CHECK_EQ(fw_kind, k);
    CHECK(fw_by_key == by_key);
    CHECK(fw_mn.menu_open);
    CHECK_EQ(fw_mn.menu.kind, k);
    CHECK_EQ(fw_mn.menu.greyed, fw_greyed);
    int opens = 0;
    for (uint32_t i = 0; i < fw_mn.n_ev; i++) {
        if (fw_mn.ev[i].kind != UI_MEV_MENU_OPEN)
            continue;
        opens++;
        CHECK_EQ(fw_mn.ev[i].menu, k);
        CHECK_EQ(fw_mn.ev[i].why, by_key ? UI_WHY_KEYBOARD : UI_WHY_MOUSE);
    }
    CHECK_EQ(opens, 1);
}

/* A click outside the menu closes it (the screen's top left corner). */
static void fw_close(void)
{
    ui_menus_pointer(&fw_mn, 2, 2, true, false, false);
    ui_menus_pointer(&fw_mn, 2, 2, false, true, false);
    CHECK(!fw_mn.menu_open);
    fw_clear();
}

static void test_env_copied(void)
{
    fw_setup();
    CHECK(fa_env.files == &fw_files_win);
    CHECK(fa_env.viewer == &fw_viewer_win);
    CHECK_EQ(fa_env.scale, 4);
    CHECK(fa_env.fonts == &fw_fonts);
    CHECK_EQ(fa_env.area_w, 1024);
    CHECK_EQ(fa_env.area_h, 728);
    CHECK(fa_env.damage == fw_damage);
    CHECK(fa_env.open == fw_open);
    CHECK(!fa_env.logging);
    CHECK(fa_env.menu == fw_menu);      /* the hook the first sharded run found missing */
}

static void test_files_menus(void)
{
    files_app_open();
    CHECK(fa_m != 0);
    CHECK(fw_files_win.open);
    fw_settle();
    CHECK(!fa_m->view.trash);
    CHECK_EQ(fa_m->folder.n, 2);        /* Documents, a.txt (.local hidden) */
    fw_clear();
    /* A right press on a.txt (item 1): it is selected and its menu opens
     * at the press. */
    struct ui_files_layout lay = fw_layout();
    struct rect ir = ui_list_item_rect(&fa_m->list, 1);
    int32_t x = ir.x + 40, y = ir.y + ir.h / 2;
    fw_right(x, y);
    fw_opened(UI_MENU_FILES_ITEM, false);
    CHECK(fw_x == x && fw_y == y);
    CHECK(fa_m->list.items[1].selected && fa_m->list.cursor == 1);
    fw_close();
    /* The Menu key: the item menu at the focused item, by the keyboard. */
    struct key_event e = { KEY_MENU, 0, KEY_PRESSED, 0 };
    fw_menu_calls = 0;
    CHECK(files_app_key(&fw_files_win, &e));
    CHECK_EQ(fw_menu_calls, 1);
    fw_opened(UI_MENU_FILES_ITEM, true);
    ir = ui_list_item_rect(&fa_m->list, 1);
    CHECK(fw_x == ir.x + ui_px(36, 4) && fw_y == ir.y + ir.h);
    fw_close();
    /* A right press on empty space: the selection cleared, the space
     * menu at the press. */
    x = lay.content.x + 30;
    y = lay.content.y + lay.content.h - 6;
    fw_right(x, y);
    fw_opened(UI_MENU_FILES_SPACE, false);
    CHECK(fw_x == x && fw_y == y);
    CHECK(!fa_m->list.items[0].selected && !fa_m->list.items[1].selected);
    fw_close();
}

static void test_trash_menus(void)
{
    /* The Trash place (the sidebar's eighth row) pressed: the Trash view
     * with its one item. */
    struct ui_files_layout lay = fw_layout();
    struct rect pr = ui_files_place_rect(&lay, 4, 7);
    files_app_pointer(&fw_files_win, pr.x + pr.w / 2, pr.y + pr.h / 2, true, false, 0, ++fw_now);
    files_app_pointer(&fw_files_win, pr.x + pr.w / 2, pr.y + pr.h / 2, false, true, 0, ++fw_now);
    fw_settle();
    CHECK(fa_m->view.trash);
    CHECK_EQ(fa_m->folder.n, 1);        /* old.txt */
    fw_clear();
    lay = fw_layout();
    struct rect ir = ui_list_item_rect(&fa_m->list, 0);
    int32_t x = ir.x + 40, y = ir.y + ir.h / 2;
    fw_right(x, y);
    fw_opened(UI_MENU_TRASH_ITEM, false);
    CHECK(fw_x == x && fw_y == y);
    fw_close();
    x = lay.content.x + 30;
    y = lay.content.y + lay.content.h - 6;
    fw_right(x, y);
    fw_opened(UI_MENU_TRASH_SPACE, false);
    CHECK(fw_x == x && fw_y == y);
    fw_close();
}

/* A left click (press and release) at (x, y) in Files. */
static void fw_click(int32_t x, int32_t y)
{
    files_app_pointer(&fw_files_win, x, y, true, false, 0, ++fw_now);
    files_app_pointer(&fw_files_win, x, y, false, true, 0, ++fw_now);
}

/* A sidebar place pressed (0 Home, 2 Documents), its folder read. */
static void fw_place(int32_t k)
{
    struct ui_files_layout lay = fw_layout();
    struct rect pr = ui_files_place_rect(&lay, 4, k);
    fw_click(pr.x + pr.w / 2, pr.y + pr.h / 2);
    fw_settle();
}

/* Ctrl and a letter, as the keyboard hands it on. */
static void fw_ctrl(char c)
{
    struct key_event e = { KEY_CHAR, c, KEY_PRESSED | KEY_CTRL, 0 };
    CHECK(files_app_key(&fw_files_win, &e));
}

/* 1.6a R3: Forward enabled only with forward history (Home read afresh:
 * none; after Alt+Left: some); Ctrl+X on a.txt marks it cut (drawn
 * dimmed), Documents not; the Trash view marks nothing, even an item whose
 * path the clipboard holds as a cut (the marks are a folder's only). */
static void test_cut_marks_forward(void)
{
    fw_place(0);
    CHECK(!files_history_can_forward(&fa_m->hist) && !fa_m->view.enabled[UF_FORWARD]);
    CHECK(fa_m->view.enabled[UF_BACK]);
    struct rect ir = ui_list_item_rect(&fa_m->list, 1);
    fw_click(ir.x + 40, ir.y + ir.h / 2);
    CHECK(fa_m->list.items[1].selected);
    fw_ctrl('x');
    CHECK(fa_m->clip.cut);
    CHECK_EQ(fa_cut_marks(), 1);                /* as files_app_paint marks them */
    CHECK(fa_m->items[1].cut);
    CHECK(!fa_m->items[0].cut);
    struct key_event e = { KEY_LEFT, 0, KEY_PRESSED | KEY_ALT, 0 };
    CHECK(files_app_key(&fw_files_win, &e));
    fw_settle();
    CHECK(fa_m->view.trash && fa_m->view.enabled[UF_FORWARD]);
    char p[FILES_PATH_MAX + 16];
    uint32_t pl = fa_len(fa_m->path);
    memcpy(p, fa_m->path, pl);
    memcpy(p + pl, "/old.txt", 9);
    files_clip_begin(&fa_m->clip, true);
    CHECK_EQ(files_clip_add(&fa_m->clip, p, pl + 8), FILES_CLIP_OK);
    CHECK(files_clip_has(&fa_m->clip, fa_m->path, pl, files_entry_name(&fa_m->folder, 0)));
    CHECK_EQ(fa_cut_marks(), 0);
    CHECK(!fa_m->items[0].cut);
    files_clip_clear(&fa_m->clip);              /* as before this case, for the cases after */
    /* 1.6a R4-2: a change of the clipboard damages the Files window (its
     * own surface painted again there: the cut marks come from the
     * clipboard), whoever changed it, through the damage hook */
    CHECK(fw_files_win.open);
    fw_damage_calls = 0;
    fa_clip_changed();                          /* (the Trash view, as test_trash_menus left it) */
    CHECK(fw_damaged(fw_files_win.r));
    fw_now += 1000;                             /* the next case's first click is no double click */
}

/* The bytes of file path (at most n - 1, NUL-terminated), or -1. */
static int64_t fw_cat(const char *path, char *out, uint64_t n)
{
    struct vnode *f = NULL;
    if (vfs_lookup(&fw_vfs, fw_vfs.root, path, &f) != 0)
        return -1;
    int64_t got = vfs_read(&fw_vfs, f, 0, out, n - 1);
    out[got > 0 ? got : 0] = '\0';
    return got;
}

/* A paste of the clipboard into the folder shown, with the writes as set
 * up; its job finished. */
static void fw_paste(void)
{
    fw_writes = 0;
    fw_ctrl('v');
    fw_settle();
}

/* 1.5 stage 13 (the owner's rule after run 44874459260): a copy's short
 * write is not an error (the rest is written); a write that moves nothing
 * (0 or ENOSPC) is "the disk is full" and the partial file is removed; a
 * real I/O error stays "a disk error occurred" (Disk mode's wording, the
 * folder under /home). */
static void test_copy_writes(void)
{
    char buf[64];
    struct vnode *n = NULL;
    fw_disk = true;
    fw_place(0);                                /* Home: Documents, a.txt */
    CHECK(!fa_m->view.trash);
    CHECK_EQ(fa_m->folder.n, 2);
    struct rect ir = ui_list_item_rect(&fa_m->list, 1);
    fw_click(ir.x + 40, ir.y + ir.h / 2);
    CHECK(fa_m->list.items[1].selected);
    fw_ctrl('c');                               /* a.txt ("alpha\n", 6 bytes) copied */
    fw_place(2);                                /* Documents, empty */
    CHECK_EQ(fa_m->folder.n, 0);
    /* Short writes of 2 bytes, then success: the whole file. */
    fw_wmax = 2;
    fw_paste();
    CHECK_EQ(fw_writes, 3);
    CHECK(!fa_m->view.status_error);
    CHECK_EQ(fw_cat("/home/user/Documents/a.txt", buf, sizeof buf), 6);
    CHECK(strcmp(buf, "alpha\n") == 0);
    CHECK_EQ(fa_m->folder.n, 1);
    /* A short write, then a write that moves nothing (0): the disk is full,
     * 'a 2.txt' removed. */
    fw_wleft = 1;
    fw_paste();
    CHECK_EQ(fw_writes, 2);
    CHECK(fa_m->view.status_error);
    CHECK(strcmp(fa_m->status, "Can't paste 'a.txt': the disk is full.") == 0);
    CHECK(vfs_lookup(&fw_vfs, fw_vfs.root, "/home/user/Documents/a 2.txt", &n) == -FS_ENOENT);
    CHECK_EQ(fa_m->folder.n, 1);
    /* The same with -FS_ENOSPC for the write that moves nothing. */
    fw_wleft = 1;
    fw_wnospc = true;
    fw_paste();
    CHECK_EQ(fw_writes, 2);
    CHECK(strcmp(fa_m->status, "Can't paste 'a.txt': the disk is full.") == 0);
    CHECK(vfs_lookup(&fw_vfs, fw_vfs.root, "/home/user/Documents/a 2.txt", &n) == -FS_ENOENT);
    CHECK_EQ(fa_m->folder.n, 1);
    /* A real I/O error: a disk error, nothing left. */
    fw_wleft = -1;
    fw_wnospc = false;
    fw_weio = true;
    fw_paste();
    CHECK(fa_m->view.status_error);
    CHECK(strcmp(fa_m->status, "Can't paste 'a.txt': a disk error occurred.") == 0);
    CHECK(vfs_lookup(&fw_vfs, fw_vfs.root, "/home/user/Documents/a 2.txt", &n) == -FS_ENOENT);
    CHECK_EQ(fa_m->folder.n, 1);
    fw_weio = false;
    fw_wmax = 0;
    fw_disk = false;
}

/* 1.5 stage 14b: the new hooks connected as desktop.c connects them: the
 * pointer it shows (fw_pointer_kind: its desk_pointer_kind, files_app_pointer_kind
 * weighed by pointer_choose with the real window manager and menus),
 * files_app_mods (Ctrl during a drag), the badge drawn through the damage
 * hook, Esc through files_app_key; a real drag and drop moved through the
 * Paste job (the clipboard untouched); the press-on-selected deferral; box
 * selection; This PC with and without an ATAPI device (ahci_has_atapi). */
static int fw_mods_now;

static void fw_press(int32_t x, int32_t y)
{
    fw_now += 100;                      /* never a double click with an earlier press */
    files_app_pointer(&fw_files_win, x, y, true, false, (uint8_t)fw_mods_now, ++fw_now);
}

static void fw_move(int32_t x, int32_t y)
{
    files_app_pointer(&fw_files_win, x, y, false, false, (uint8_t)fw_mods_now, ++fw_now);
}

static void fw_release(int32_t x, int32_t y)
{
    files_app_pointer(&fw_files_win, x, y, false, true, (uint8_t)fw_mods_now, ++fw_now);
}

static enum pointer_kind fw_pointer_kind(int32_t x, int32_t y)
{
    struct ui_window *top = 0;
    enum ui_hit h = ui_wm_hit(&fw_wm, x, y, &top);
    struct pointer_wants pw = { false, fw_wm.drag != 0, fw_wm.resize ? fw_wm.resize_edges : 0u,
                                fw_mn.menu_open || fw_mn.dlg_open, 0u, -1 };
    if (h == UI_HIT_RESIZE && top)
        pw.band = ui_window_edges(top, top->r, fw_wm.scale, x, y);
    pw.files = files_app_pointer_kind(h == UI_HIT_BODY ? top : 0, x, y, fw_now, &pw.files_drag);
    return pointer_choose(&pw);
}

static void test_drag_wired(void)
{
    struct vnode *n = NULL;
    fw_place(0);                                /* Home: Documents, a.txt */
    CHECK_EQ(fa_m->folder.n, 2);
    uint32_t clip_n = fa_m->clip.n;             /* the copy above: the clipboard holds a.txt */
    CHECK_EQ(clip_n, 1);
    struct rect r0 = ui_list_item_rect(&fa_m->list, 0), r1 = ui_list_item_rect(&fa_m->list, 1);
    int32_t x0 = r0.x + 40, y0 = r0.y + r0.h / 2, x1 = r1.x + 40, y1 = r1.y + r1.h / 2;
    fw_press(x1, y1);                           /* a.txt selected alone; not yet a drag */
    CHECK(fa_m->list.items[1].selected && !fa_drag);
    CHECK_EQ(fw_pointer_kind(x1, y1), POINTER_ARROW);
    fw_move(x1, y1 - 3);                        /* under d(4): still a press */
    CHECK(!fa_drag);
    fw_damage_calls = 0;
    fw_move(x0, y0);                            /* onto Documents: a drag, a move */
    CHECK(fa_drag && fa_drop == FILES_DROP_MOVE);
    CHECK_EQ(fa_m->list.drop, 0);
    CHECK_EQ(fw_pointer_kind(x0, y0), POINTER_DRAG_MOVE);
    CHECK(!ui_rect_empty(fa_badge_r));
    CHECK(fw_damage_calls <= FW_DAMAGE_KEPT);   /* every call of this move kept */
    CHECK(fw_damaged(fa_badge_r));              /* the badge's own rectangle, through the damage hook */
    CHECK(strcmp(fa_badge_text, "a.txt") == 0);
    files_app_mods(KEY_CTRL);                   /* Ctrl held: a copy */
    CHECK_EQ(fw_pointer_kind(x0, y0), POINTER_DRAG_COPY);
    files_app_mods(0);
    CHECK_EQ(fw_pointer_kind(x0, y0), POINTER_DRAG_MOVE);
    fw_move(x1, y1);                            /* onto a.txt itself, a file: not allowed */
    CHECK_EQ(fw_pointer_kind(x1, y1), POINTER_NO_DROP);
    CHECK_EQ(fa_drop_why, FILES_DW_HERE);       /* 1.5 stage 17, note (19)(b): the folder shown, its own */
    CHECK_EQ(fa_m->list.drop, -1);
    fw_move(x0, y0);
    fw_release(x0, y0);                         /* the drop: the Paste job over the selection */
    CHECK(!fa_drag && fa_job == FA_JOB_PASTE && fa_jdrag);
    CHECK(ui_rect_empty(fa_badge_r));
    CHECK_EQ(fw_pointer_kind(x0, y0), POINTER_BUSY);    /* while it runs */
    fw_settle();
    CHECK(vfs_lookup(&fw_vfs, fw_vfs.root, "/home/user/Documents/a 2.txt", &n) == 0);    /* a.txt was there */
    CHECK(vfs_lookup(&fw_vfs, fw_vfs.root, "/home/user/a.txt", &n) == -FS_ENOENT);
    CHECK_EQ(fa_m->folder.n, 1);
    CHECK_EQ(fa_m->clip.n, clip_n);             /* the clipboard untouched */
    CHECK_EQ(fw_pointer_kind(x0, y0), POINTER_ARROW);
    /* Documents onto the sidebar's Documents (itself): not allowed; Esc
     * ends the drag, the window stays, the release does nothing. */
    struct ui_files_layout lay = fw_layout();
    struct rect pd = ui_files_place_rect(&lay, 4, 2);
    int32_t px = pd.x + 60, py = pd.y + pd.h / 2;
    r0 = ui_list_item_rect(&fa_m->list, 0);
    fw_press(r0.x + 40, r0.y + r0.h / 2);
    fw_move(px, py);
    CHECK(fa_drag && fa_drop == FILES_DROP_NO && fa_drop_why == FILES_DW_ITSELF);
    CHECK(!fa_m->view.drop_on);
    CHECK_EQ(fw_pointer_kind(px, py), POINTER_NO_DROP);
    struct key_event esc = { KEY_ESC, 0, KEY_PRESSED, 0 };
    CHECK(files_app_key(&fw_files_win, &esc));
    CHECK(!fa_drag && fw_files_win.open);
    fw_release(px, py);
    CHECK_EQ(fa_job, FA_JOB_NONE);
    CHECK(vfs_lookup(&fw_vfs, fw_vfs.root, "/home/user/Documents", &n) == 0);
    /* The deferral: both items of Documents selected, a press on the first
     * keeps both, its release (no drag) selects it alone. */
    fw_place(2);                                /* Documents: a 2.txt, a.txt */
    CHECK_EQ(fa_m->folder.n, 2);
    fw_ctrl('a');
    CHECK_EQ(fa_nsel(), 2);
    r0 = ui_list_item_rect(&fa_m->list, 0);
    fw_press(r0.x + 40, r0.y + r0.h / 2);
    CHECK_EQ(fa_nsel(), 2);
    fw_release(r0.x + 40, r0.y + r0.h / 2);
    CHECK(fa_nsel() == 1 && fa_m->list.items[0].selected);
    /* Box selection from empty space up across both rows; Esc during a
     * second band puts the selection back. */
    lay = fw_layout();
    int32_t sx = lay.content.x + 30, sy = lay.content.y + lay.content.h - 6;
    fw_press(sx, sy);
    CHECK_EQ(fa_nsel(), 0);                     /* a plain press on empty space clears it */
    fw_move(sx + 170, r0.y + 3);
    CHECK(fa_band && fa_nsel() == 2);
    fw_release(sx + 170, r0.y + 3);
    CHECK(!fa_band && fa_nsel() == 2);
    fw_mods_now = KEY_CTRL;                     /* Ctrl: the band adds to the selection */
    fw_press(sx, sy);
    CHECK_EQ(fa_nsel(), 2);
    fw_move(sx + 170, sy - 20);
    CHECK(fa_band && fa_nsel() == 2);
    CHECK(files_app_key(&fw_files_win, &esc));  /* Esc: back to the two */
    CHECK(!fa_band && fa_nsel() == 2);
    fw_release(sx + 170, sy - 20);
    fw_mods_now = 0;
    /* This PC: the memory and "No disk in use"; with an ATAPI device the
     * CD drive too; Down and Enter open the memory's "/". */
    fw_place(8);
    CHECK(fa_m->view.thispc && fa_ncards == 2);
    CHECK(strcmp(fa_cards[0].name, "Memory (Live): /, /tmp") == 0 && fa_cards[0].bar);
    CHECK(strcmp(fa_cards[1].name, "No disk in use") == 0 && !fa_cards[1].bar);
    CHECK_EQ(fa_m->view.place, 8);
    fw_place(0);
    fw_atapi = true;
    fw_place(8);
    CHECK_EQ(fa_ncards, 3);
    CHECK(strcmp(fa_cards[2].name, "CD drive: not used") == 0 && fa_cards[2].icon == UI_ICON_CD);
    struct key_event down = { KEY_DOWN, 0, KEY_PRESSED, 0 }, enter = { KEY_ENTER, 0, KEY_PRESSED, 0 };
    CHECK(files_app_key(&fw_files_win, &down));
    CHECK_EQ(fa_m->view.card_sel, 0);
    CHECK(files_app_key(&fw_files_win, &enter));
    fw_settle();
    CHECK(!fa_m->view.thispc && fa_same(fa_m->path, "/"));
    fw_atapi = false;
}

/* 1.5 stage 15c (note (17)(b); the owner's decisions on the tree): a menu
 * row chosen as desktop.c chooses it (a click on row `row` of the open
 * menu, then files_app_menu with the action the menus left in done). */
static void fw_choose(int row)
{
    struct rect mr = ui_menu_row_rect(&fw_mn.menu, row);
    ui_menus_pointer(&fw_mn, mr.x + 50, mr.y + 10, true, false, false);
    ui_menus_pointer(&fw_mn, mr.x + 50, mr.y + 10, false, true, false);
    CHECK(!fw_mn.menu_open);
    files_app_menu(ui_menus_take_done(&fw_mn));
    fw_settle();
    fw_clear();
}

/* 1.5 stage 15c: the window 720 x 552 at (152, 88); the This PC tree
 * folded at first, unfolded by the chevron with every card as a row (Live:
 * Memory, No disk in use; Disk mode with a CD drive: Memory, the disk, CD
 * drive); a row whose card opens nothing has no menu and no click; a row
 * that opens has its card's menu, whose Properties shows This PC first,
 * then the card's panel (the memory's values; Esc closes it); This PC's
 * space: Refresh; the sidebar's menus (the Trash, This PC: Open alone, a
 * folder: Open, Properties); the path bar's (the folder shown: Properties
 * alone; Home: Open, Properties; none in This PC). */
static void test_s15c_wired(void)
{
    fw_settle();
    fw_clear();
    CHECK(fw_files_win.open && !fw_mn.menu_open && fa_m->view.mode == UI_FILES_LIST);
    CHECK(fw_files_win.r.x == 152 && fw_files_win.r.y == 88 && fw_files_win.r.w == 720 && fw_files_win.r.h == 552);
    CHECK(!fa_m->view.tree_open && !fa_tree_open);
    struct ui_files_layout lay = fw_layout();
    struct rect pc = ui_files_place_rect(&lay, 4, UI_FILES_PLACES - 1);
    fw_click(pc.x + pc.w - 10, pc.y + pc.h / 2);                 /* the chevron */
    CHECK(fa_m->view.tree_open && fa_m->view.tree_n == 2);
    CHECK(fa_m->view.tree_icon[0] == UI_ICON_MEMORY && strcmp(fa_m->view.tree_name[0], "Memory") == 0);
    CHECK(fa_m->view.tree_icon[1] == UI_ICON_DISK && strcmp(fa_m->view.tree_name[1], "No disk in use") == 0);
    CHECK(!fa_m->view.thispc && fa_same(fa_m->path, "/"));   /* the folder shown stays */
    /* No disk in use: no menu, no click. */
    struct rect r1 = ui_files_tree_rect(&lay, 4, 1), r0 = ui_files_tree_rect(&lay, 4, 0);
    fw_menu_calls = 0;
    files_app_right(&fw_files_win, r1.x + 60, r1.y + 12);
    CHECK_EQ(fw_menu_calls, 0);
    CHECK(!fw_mn.menu_open);
    fw_click(r1.x + 60, r1.y + 12);
    fw_settle();
    CHECK(!fa_m->view.thispc && fa_same(fa_m->path, "/"));
    /* Memory: its card's menu; Properties while / is shown: This PC, then the panel. */
    fw_right(r0.x + 60, r0.y + 12);
    fw_opened(UI_MENU_PC_CARD, false);
    fw_choose(2);                       /* 1.5 stage 15d (CHANGED): Properties is row 2 after Copy as path */
    CHECK(fa_m->view.thispc && fa_m->view.mode == UI_FILES_PANEL && fa_m->view.panel_card);
    CHECK(fa_cp_card == 0 && fa_m->view.panel_cardp == &fa_cards[0] && fa_m->view.panel_icon == UI_ICON_MEMORY);
    CHECK(strcmp(fa_cp_vals[0], "Memory (Live): /, /tmp") == 0);
    CHECK(strcmp(fa_cp_vals[1], "Memory (RAM filesystem)") == 0 && strcmp(fa_cp_vals[2], "/, /tmp, /home") == 0);
    CHECK(fa_m->view.tree_open);                                /* kept */
    struct key_event esc = { KEY_ESC, 0, KEY_PRESSED, 0 };
    CHECK(files_app_key(&fw_files_win, &esc));
    CHECK(fa_m->view.mode == UI_FILES_LIST && fa_m->view.thispc && !fa_m->view.panel_card);
    fw_clear();
    /* This PC's space: Refresh (the cards read again, This PC kept). */
    lay = fw_layout();
    fw_right(lay.content.x + 30, lay.content.y + lay.content.h - 6);
    fw_opened(UI_MENU_PC_SPACE, false);
    fw_choose(0);
    CHECK(fa_m->view.thispc && fa_m->view.mode == UI_FILES_LIST && fa_ncards == 2);
    /* The path bar in This PC: no menu. */
    fw_menu_calls = 0;
    files_app_right(&fw_files_win, lay.path.x + ui_px(32, 4) + 4, lay.path.y + lay.path.h / 2);
    CHECK_EQ(fw_menu_calls, 0);
    /* The sidebar's menus. */
    struct rect p7 = ui_files_place_rect(&lay, 4, 7), p8 = ui_files_place_rect(&lay, 4, 8);
    struct rect p2 = ui_files_place_rect(&lay, 4, 2);
    fw_right(p7.x + 40, p7.y + 16);
    fw_opened(UI_MENU_PLACE_TRASH, false);
    fw_close();
    fw_right(p8.x + 40, p8.y + 16);
    fw_opened(UI_MENU_LOC_OPEN, false);
    fw_close();
    fw_right(p2.x + 40, p2.y + 16);
    fw_opened(UI_MENU_LOC, false);
    fw_choose(0);                                               /* Open: Documents */
    CHECK(!fa_m->view.thispc && fa_same(fa_m->path, "/home/user/Documents"));
    /* The path bar: Home > Documents. */
    CHECK_EQ(fa_m->pb.n, 2);
    lay = fw_layout();
    int32_t tx = lay.path.x + ui_px(32, 4), ty = lay.path.y + lay.path.h / 2;
    fw_right(tx + (int32_t)fa_m->pb.part[1].x * 8 + 4, ty);
    fw_opened(UI_MENU_PATH_SHOWN, false);       /* 1.5 stage 15d (CHANGED): the path bar's own kinds */
    fw_close();
    fw_right(tx + (int32_t)fa_m->pb.part[0].x * 8 + 4, ty);
    fw_opened(UI_MENU_PATH_PART, false);
    fw_choose(0);                                               /* Open: Home */
    CHECK(!fa_m->view.thispc && fa_same(fa_m->path, "/home/user"));
    /* Disk mode with a CD drive: folded, then unfolded again (the cards read again). */
    fw_disk = true;
    fw_atapi = true;
    lay = fw_layout();
    fw_click(pc.x + pc.w - 10, pc.y + pc.h / 2);
    CHECK(!fa_m->view.tree_open && fa_m->view.tree_n == 0);
    fw_click(pc.x + pc.w - 10, pc.y + pc.h / 2);
    CHECK(fa_m->view.tree_open && fa_m->view.tree_n == 3);
    CHECK(strcmp(fa_m->view.tree_name[0], "Memory") == 0 && strcmp(fa_m->view.tree_name[1], "Disk 0") == 0);
    CHECK(fa_m->view.tree_icon[2] == UI_ICON_CD && strcmp(fa_m->view.tree_name[2], "CD drive") == 0);
    struct rect r2 = ui_files_tree_rect(&lay, 4, 2);
    fw_menu_calls = 0;
    files_app_right(&fw_files_win, r2.x + 60, r2.y + 12);       /* the CD drive: no menu */
    CHECK_EQ(fw_menu_calls, 0);
    fw_right(r1.x + 60, r1.y + 12);                             /* the disk: its card's menu */
    fw_opened(UI_MENU_PC_CARD, false);
    fw_close();
    /* As the next test expects: Live, folded, at Home. */
    fw_click(pc.x + pc.w - 10, pc.y + pc.h / 2);
    CHECK(!fa_tree_open);
    fw_disk = false;
    fw_atapi = false;
    fw_settle();
    fw_clear();
}

/* 1.5 stage 15b (the kernel-hook rule: every hook proven wired as the
 * kernel wires it): the desktop's icons as desktop.c drives them.
 * files_app_start mapped the shared memory before any window; the Desktop
 * folder is read in holds once the desktop gains the focus; a right press
 * on an icon opens a desktop icon's menu through the same env->menu hook
 * (really open in the desktop's menus), on the Trash icon the Trash
 * icon's menu; the Menu key with nothing selected opens the desktop menu
 * by the keyboard with files_app_desk_greyed's rows; Shift, Ctrl and Alt
 * alone are the desktop's; Ctrl+C on an icon, the Files window closed,
 * Ctrl+V on the desktop: the clipboard outlives the window and the paste
 * runs through the job engine with the window closed; Shift+Delete asks
 * in the desktop's dialog (Esc: nothing deleted; Tab, Enter: deleted). */
static void fw_desk_settle(void)
{
    /* 1.6a D1 (the third review): a places save that waited for an action, too
     * (S4c-2, R1: not one that waits for another program to close the file). */
#define FW_LAY_WAITS (fa_d && fa_d->lay_wait && !fa_d->lay_open)
    for (int k = 0; k < 4000 && (fa_reading || fa_job != FA_JOB_NONE || fa_dreading || fa_dwant || FW_LAY_WAITS); k++)
        files_app_poll(++fw_now);
    CHECK(!fa_reading && fa_job == FA_JOB_NONE && !fa_dreading && !fa_dwant && !FW_LAY_WAITS);
    CHECK_EQ(fw_holds, 0);
}

/* A click on icon i (press and release; far apart in time: never a double click). */
static void fw_desk_click(int32_t i)
{
    struct rect c = desk_icons_cell(&fa_di, (uint32_t)i);
    fw_now += 100;
    files_app_desk_over(true);
    files_app_desk_pointer(c.x + c.w / 2, c.y + 20, true, false, 0, fw_now);
    files_app_desk_pointer(c.x + c.w / 2, c.y + 20, false, true, 0, ++fw_now);
}

static bool fw_desk_key(uint8_t code, char ascii, uint8_t flags)
{
    struct key_event e = { code, ascii, (uint8_t)(flags | KEY_PRESSED), 0 };
    return files_app_desk_key(&e);
}

static int32_t fw_desk_icon(const char *name)
{
    for (uint32_t i = 1; i < fa_di.n; i++)
        if (strcmp(fa_d->ditems[i - 1].name, name) == 0)
            return (int32_t)i;
    return -1;
}

static void test_desktop_wired(void)
{
    struct vnode *n = NULL;
    CHECK(fa_m != 0 && fa_d != 0);              /* mapped by files_app_start, before any window */
    fw_dir("/home/user/Desktop");
    fw_dir("/home/user/Desktop/Work");
    fw_file("/home/user/Desktop/notes.txt", "notes\n");
    files_app_desk_focus();                     /* as desktop.c on "focus none" */
    fw_desk_settle();
    CHECK_EQ(fa_di.n, 3);                       /* the Trash, Work, notes.txt (folders first) */
    CHECK(strcmp(fa_d->ditems[0].name, "Work") == 0 && fa_d->ditems[0].icon == UI_ICON_FOLDER);
    CHECK(strcmp(fa_d->ditems[1].name, "notes.txt") == 0 && fa_d->ditems[1].icon == UI_ICON_TEXTFILE);
    CHECK(fa_dexists && fa_dwritable);
    fw_clear();
    /* A right press on Work: selected alone, its menu at the press. */
    struct rect c1 = desk_icons_cell(&fa_di, 1), c0 = desk_icons_cell(&fa_di, 0);
    files_app_desk_over(true);
    CHECK(files_app_desk_icon_at(c1.x + 40, c1.y + 30));
    fw_menu_calls = 0;
    CHECK(files_app_desk_right(c1.x + 40, c1.y + 30));
    CHECK_EQ(fw_menu_calls, 1);
    fw_opened(UI_MENU_DESK_ITEM, false);
    CHECK(fw_x == c1.x + 40 && fw_y == c1.y + 30);
    CHECK(fa_di.sel[1] && fa_di.cursor == 1 && desk_icons_nsel(&fa_di) == 1);
    CHECK_EQ(fw_greyed, 0);                     /* one folder selected, the folder can change, a clipboard */
    fw_close();
    /* The Trash icon's menu. */
    fw_menu_calls = 0;
    CHECK(files_app_desk_right(c0.x + 40, c0.y + 30));
    CHECK_EQ(fw_menu_calls, 1);
    fw_opened(UI_MENU_DESK_TRASH, false);
    fw_close();
    /* No icon there: not the icons' press. */
    CHECK(!files_app_desk_icon_at(600, 400));
    CHECK(!files_app_desk_right(600, 400));
    /* The Menu key with nothing selected: the desktop menu by the keyboard.
     * 1.6 stage 3: with an empty undo history (as at every start; the
     * tests before recorded renames and new items, and the menu with Undo
     * and Redo rows is test_undo_menu_row_desk's). */
    fw_undo_empty();
    files_app_desk_space();
    CHECK_EQ(desk_icons_nsel(&fa_di), 0);
    fw_menu_calls = 0;
    CHECK(fw_desk_key(KEY_MENU, 0, 0));
    CHECK_EQ(fw_menu_calls, 1);
    fw_opened(UI_MENU_DESKTOP, true);
    CHECK_EQ(fw_greyed, files_app_desk_greyed());
    fw_close();
    /* Shift, Ctrl and Alt alone are the desktop's; 1.6 stage 2: so is any
     * other key (q: type-to-select, no icon starts with q: nothing changes). */
    CHECK(fw_desk_key(KEY_LSHIFT, 0, 0) && fw_desk_key(KEY_LCTRL, 0, 0) && fw_desk_key(KEY_RALT, 0, 0));
    CHECK(fw_desk_key(KEY_CHAR, 'q', 0));
    CHECK_EQ(desk_icons_nsel(&fa_di), 0);
    /* Ctrl+C on notes.txt; the Files window closed; Ctrl+V on the desktop. */
    fw_desk_click(2);
    CHECK(fa_di.sel[2] && desk_icons_nsel(&fa_di) == 1);
    CHECK(fw_desk_key(KEY_CHAR, 'c', KEY_CTRL));
    CHECK_EQ(fa_m->clip.n, 1);
    CHECK(fw_files_win.open);
    fw_files_win.open = false;                  /* as desktop.c: the window manager closed it */
    files_app_closed(&fw_files_win);
    CHECK(fa_m != 0 && fa_m->clip.n == 1);      /* the memory and the clipboard stay */
    CHECK(fw_desk_key(KEY_CHAR, 'v', KEY_CTRL));
    CHECK(fa_job == FA_JOB_PASTE && fa_jdesk_dst);
    fw_desk_settle();
    CHECK(vfs_lookup(&fw_vfs, fw_vfs.root, "/home/user/Desktop/notes 2.txt", &n) == 0);
    CHECK_EQ(fa_di.n, 4);                       /* read again after the action */
    /* Shift+Delete: the desktop's dialog; Esc keeps the item; Tab and Enter delete it. */
    int32_t k = fw_desk_icon("notes 2.txt");
    CHECK(k > 0);
    fw_desk_click(k);
    CHECK(fw_desk_key(KEY_DELETE, 0, KEY_SHIFT));
    CHECK(files_app_dialog_open() && fa_dlg == FA_DLG_ASK && fa_dlgd.buttons == 2);
    CHECK(strcmp(fa_dlgd.label[1], "Delete") == 0 && fa_dlgd.focus == 0 && fa_dlgd.ring);
    CHECK(files_app_dialog_key(KEY_ESC, true));
    CHECK(!files_app_dialog_open() && fa_job == FA_JOB_NONE);
    CHECK(vfs_lookup(&fw_vfs, fw_vfs.root, "/home/user/Desktop/notes 2.txt", &n) == 0);
    CHECK(fw_desk_key(KEY_DELETE, 0, KEY_SHIFT));
    CHECK(files_app_dialog_key(KEY_TAB, true));
    CHECK_EQ(fa_dlgd.focus, 1);
    CHECK(files_app_dialog_key(KEY_ENTER, true));
    CHECK(!files_app_dialog_open() && fa_job == FA_JOB_DELETE && fa_jdesk);
    fw_desk_settle();
    CHECK(vfs_lookup(&fw_vfs, fw_vfs.root, "/home/user/Desktop/notes 2.txt", &n) == -FS_ENOENT);
    CHECK(vfs_lookup(&fw_vfs, fw_vfs.root, "/home/user/Desktop/notes.txt", &n) == 0);
    CHECK_EQ(fa_di.n, 3);
    /* 1.6a R3 (backlog 8.10): the desktop's cut marks, from the clipboard as
     * the keys leave it: Ctrl+X on Work marks it (drawn dimmed), Ctrl+C on
     * notes.txt (a copy) clears every mark; a cut kept across a reading. */
    CHECK(!fa_d->ditems[0].cut && !fa_d->ditems[1].cut);
    fw_desk_click(1);
    CHECK(fw_desk_key(KEY_CHAR, 'x', KEY_CTRL));
    CHECK(fa_m->clip.cut && fa_d->ditems[0].cut && !fa_d->ditems[1].cut);
    fw_desk_click(2);
    CHECK(fw_desk_key(KEY_CHAR, 'c', KEY_CTRL));
    CHECK(!fa_m->clip.cut && !fa_d->ditems[0].cut && !fa_d->ditems[1].cut);
    CHECK(fw_desk_key(KEY_CHAR, 'x', KEY_CTRL));
    CHECK(!fa_d->ditems[0].cut && fa_d->ditems[1].cut);
    files_app_desk_focus();                     /* read again: notes.txt still cut */
    fw_desk_settle();
    CHECK(strcmp(fa_d->ditems[1].name, "notes.txt") == 0 && fa_d->ditems[1].cut && !fa_d->ditems[0].cut);
    files_clip_clear(&fa_m->clip);              /* as before this case, for the cases after */
    fa_clip_changed();
    CHECK(!fa_d->ditems[1].cut);
}

/* 1.5 stage 15d (note (17)(c)): Files at Home (Documents, a.txt) wired as
 * desktop.c wires it: Documents, a protected folder, selected: its menu
 * greys Cut, Rename and Move to Trash (Open, Copy, Copy as path and
 * Properties live), the command bar's Cut, Rename and Delete too; Delete,
 * Shift+Delete, F2 and Ctrl+X refused with its message, nothing done;
 * Ctrl+Shift+C copies its path, both items' paths one a line; a.txt's
 * rename field: Shift+Right, Ctrl+C, Ctrl+X, Ctrl+V, Ctrl+A act on the
 * text clipboard and the field only (the items' clipboard untouched), the
 * Menu key opens the field's menu; Esc cancels. */
static void fw_key(uint8_t code, char ascii, uint8_t mods)
{
    struct key_event e = { code, ascii, (uint8_t)(KEY_PRESSED | mods), 0 };
    CHECK(files_app_key(&fw_files_win, &e));
}

/* The item named name in the folder shown, or -1. */
static int32_t fw_index(const char *name)
{
    for (uint32_t i = 0; i < fa_m->folder.n; i++)
        if (strcmp(files_entry_name(&fa_m->folder, i), name) == 0)
            return (int32_t)i;
    return -1;
}

/* A left click at (x, y) in Files with the modifiers mods held. */
static void fw_click_mods(int32_t x, int32_t y, uint8_t mods)
{
    files_app_pointer(&fw_files_win, x, y, true, false, mods, ++fw_now);
    files_app_pointer(&fw_files_win, x, y, false, true, mods, ++fw_now);
}

static void test_s15d_wired(void)
{
    fw_settle();
    fw_clear();
    CHECK(fa_same(fa_m->path, "/home/user"));
    /* Its own file (the tests before moved a.txt into Documents), read again by F5. */
    fw_file("/home/user/b.txt", "beta\n");
    fw_key(KEY_F5, 0, 0);
    fw_settle();
    int32_t di = fw_index("Documents"), bi = fw_index("b.txt");
    CHECK(di >= 0 && bi >= 0 && di < bi);                       /* folders first */
    if (di < 0 || bi < 0)
        return;
    struct rect ir = ui_list_item_rect(&fa_m->list, (uint32_t)di);
    fw_now += 100;                                              /* never a double click by chance */
    fw_click(ir.x + 40, ir.y + ir.h / 2);                       /* Documents alone */
    CHECK(fa_m->list.items[di].selected && fa_nsel() == 1);
    fw_right(ir.x + 40, ir.y + ir.h / 2);
    fw_opened(UI_MENU_FILES_ITEM, false);
    CHECK((fw_greyed & 0x62) == 0x62 && (fw_greyed & 0x8D) == 0);
    fw_close();
    fa_update_view();
    CHECK(!fa_m->view.enabled[UF_RENAME] && !fa_m->view.enabled[UF_TRASH] && !fa_m->view.enabled[UF_CUT] &&
          fa_m->view.enabled[UF_COPY]);
    fw_key(KEY_DELETE, 0, 0);
    CHECK(fa_job == FA_JOB_NONE && fa_m->view.status_error && fa_m->view.mode == UI_FILES_LIST);
    CHECK(strcmp(fa_m->status, "Documents is a system folder and can't be deleted.") == 0);
    fa_m->status[0] = '\0';
    fw_key(KEY_DELETE, 0, KEY_SHIFT);                           /* no question either */
    CHECK(fa_m->view.mode == UI_FILES_LIST && fa_job == FA_JOB_NONE);
    CHECK(strcmp(fa_m->status, "Documents is a system folder and can't be deleted.") == 0);
    fw_key(KEY_F2, 0, 0);
    CHECK(!fa_m->view.renaming && strcmp(fa_m->status, "Documents is a system folder and can't be renamed.") == 0);
    uint32_t clip_n = fa_m->clip.n;
    fw_ctrl('x');
    CHECK(fa_m->clip.n == clip_n && strcmp(fa_m->status, "Documents is a system folder and can't be moved.") == 0);
    struct vnode *n = NULL;
    CHECK(vfs_lookup(&fw_vfs, fw_vfs.root, "/home/user/Documents", &n) == 0);
    /* Copy as path: the text clipboard, never the items' clipboard. */
    fw_key(KEY_CHAR, 'C', KEY_CTRL | KEY_SHIFT);
    CHECK(fa_m->textclip.len == 20 && memcmp(fa_m->textclip.buf, "/home/user/Documents", 20) == 0);
    CHECK_EQ(fa_m->clip.n, clip_n);
    ir = ui_list_item_rect(&fa_m->list, (uint32_t)bi);
    fw_click_mods(ir.x + 40, ir.y + ir.h / 2, KEY_CTRL);        /* b.txt added: both selected */
    CHECK(fa_nsel() == 2 && fa_m->list.items[di].selected && fa_m->list.items[bi].selected);
    fw_key(KEY_CHAR, 3, KEY_CTRL | KEY_SHIFT);                  /* Ctrl+Shift+C as its control code */
    CHECK(fa_m->textclip.len == 37 && memcmp(fa_m->textclip.buf, "/home/user/Documents\n/home/user/b.txt", 37) == 0);
    /* b.txt's rename field: the Ctrl keys are the field's. */
    fw_now += 100;
    fw_click(ir.x + 40, ir.y + ir.h / 2);                       /* b.txt alone */
    CHECK(fa_nsel() == 1 && fa_m->list.items[bi].selected);
    fw_key(KEY_F2, 0, 0);
    CHECK(fa_m->view.renaming && fa_m->field.sel && strcmp(fa_m->field.buf, "b.txt") == 0);
    fw_key(KEY_HOME, 0, 0);
    fw_key(KEY_RIGHT, 0, KEY_SHIFT);                            /* "b" selected */
    CHECK(fa_m->field.sel && fa_m->field.anchor == 0 && fa_m->field.pos == 1);
    fw_ctrl('c');
    CHECK(fa_m->textclip.len == 1 && fa_m->textclip.buf[0] == 'b' && fa_m->clip.n == clip_n);
    fw_ctrl('x');
    CHECK(strcmp(fa_m->field.buf, ".txt") == 0 && fa_m->view.renaming && fa_m->clip.n == clip_n);
    fw_ctrl('v');
    CHECK(strcmp(fa_m->field.buf, "b.txt") == 0 && fa_m->field.pos == 1);
    fw_ctrl('a');
    CHECK(fa_m->field.sel && fa_m->field.anchor == 0 && fa_m->field.pos == 5 && fa_nsel() == 1);
    fw_menu_calls = 0;
    fw_key(KEY_MENU, 0, 0);
    CHECK_EQ(fw_menu_calls, 1);
    fw_opened(UI_MENU_FIELD, true);
    CHECK_EQ(fw_greyed, 0);                                     /* a selection, a clipboard, a text */
    fw_close();
    fw_key(KEY_ESC, 0, 0);
    CHECK(!fa_m->view.renaming);
    CHECK(vfs_lookup(&fw_vfs, fw_vfs.root, "/home/user/b.txt", &n) == 0);   /* nothing renamed */
    /* After run 47466547939: the rule Files, the desktop and the actions use protects /tmp and /home
     * themselves, never what is inside them. */
    CHECK(fa_protected_in("/", "tmp") && fa_protected_in("/", "home"));
    CHECK(!fa_protected_in("/tmp", "a.txt") && !fa_protected_in("/home", "x") && !fa_protected_in("/", "tmpx"));
    fw_settle();
    fw_clear();
}

/* 1.5 stage 15e (note (17)(d)): Pin to M panel from a desktop icon's
 * menu (row 8), the pins file written whole (pins.new renamed over it),
 * the row shown as Unpin from M panel once pinned, the panel's tiles (the
 * apps, then the pin's name and icon), a pin whose item is gone dropped
 * when the panel opens and the file saved again at once, a pins file
 * refused whole on a bad line. */
/* The filesystem read-only (vfs_ops' writable: 0 writable, else the error). */
static int fw_readonly(void *fs)
{
    (void)fs;
    return -FS_EROFS;
}

/* Pin to M panel on the desktop icon `name` alone (its menu's row 8). */
static void fw_pin_desk(const char *name)
{
    int32_t i = fw_desk_icon(name);
    CHECK(i > 0);
    if (i <= 0)
        return;
    files_app_desk_space();
    fw_clear();
    struct rect c = desk_icons_cell(&fa_di, i);
    fw_menu_calls = 0;
    CHECK(files_app_desk_right(c.x + 40, c.y + 30));
    fw_opened(UI_MENU_DESK_ITEM, false);
    CHECK_EQ(fw_greyed & 0x100, 0);
    fw_choose(8);
}

static void test_pins_wired(void)
{
    char buf[256];
    struct vnode *n = NULL;
    CHECK(fa_m != 0 && fa_d != 0);
    CHECK_EQ(fa_m->pins.n, 0);                  /* no pins file at the start: the apps alone */
    CHECK_EQ(files_app_panel_count(), 4);       /* 1.6a S4c-2 (CHANGED, here and below): Settings, a fourth app */
    fw_dir("/home/user/Desktop/Pinned");
    files_app_desk_focus();
    fw_desk_settle();
    files_app_desk_space();
    int32_t i = fw_desk_icon("Pinned");
    CHECK(i > 0);
    if (i <= 0)
        return;
    struct rect c = desk_icons_cell(&fa_di, i);
    fw_clear();
    fw_menu_calls = 0;
    CHECK(files_app_desk_right(c.x + 40, c.y + 30));
    fw_opened(UI_MENU_DESK_ITEM, false);
    CHECK_EQ(fw_greyed & 0x100, 0);             /* Pin to M panel: live */
    CHECK_EQ(fw_alt, 0);                        /* not pinned: shown as Pin */
    CHECK(strcmp(ui_menu_label_alt(UI_MENU_DESK_ITEM, 8, fw_alt), "Pin to M panel") == 0);
    fw_choose(8);
    CHECK_EQ(fa_m->pins.n, 1);
    CHECK_EQ(fw_cat(PINS_FILE, buf, sizeof(buf)), 26);
    CHECK(strcmp(buf, "/home/user/Desktop/Pinned\n") == 0);
    CHECK(vfs_lookup(&fw_vfs, fw_vfs.root, PINS_FILE_NEW, &n) != 0);    /* renamed over pins */
    /* Pinned: the row shows Unpin from M panel. */
    i = fw_desk_icon("Pinned");
    CHECK(i > 0);
    if (i <= 0)
        return;
    c = desk_icons_cell(&fa_di, i);
    fw_menu_calls = 0;
    CHECK(files_app_desk_right(c.x + 40, c.y + 30));
    fw_opened(UI_MENU_DESK_ITEM, false);
    CHECK((fw_greyed & 0x100) == 0 && (fw_alt & 0x100) != 0);
    CHECK(strcmp(ui_menu_label_alt(UI_MENU_DESK_ITEM, 8, fw_alt), "Unpin from M panel") == 0);
    fw_close();
    /* The panel's tiles: the apps, then the pin. */
    CHECK_EQ(files_app_panel_count(), 5);
    const struct ui_menu_tile *t = files_app_panel_tiles();
    CHECK(t != 0);
    if (!t)
        return;
    CHECK(strcmp(t[0].label, "Files") == 0 && strcmp(t[2].label, "About") == 0);
    CHECK(strcmp(t[3].label, "Settings") == 0 && t[3].icon == UI_ICON_SETTINGS && t[3].tile == UI_TILE_SETTINGS);
    CHECK(strcmp(t[4].label, "Pinned") == 0 && t[4].icon == UI_ICON_FOLDER);
    files_app_panel_action(UI_MENU_M_TILE, 7);  /* no such tile: nothing */
    CHECK_EQ(fa_m->pins.n, 1);
    /* Its item gone: dropped when the panel opens, the file saved again. */
    CHECK_EQ(vfs_rmdir(&fw_vfs, fw_vfs.root, "/home/user/Desktop/Pinned"), 0);
    CHECK_EQ(files_app_panel_count(), 4);
    CHECK_EQ(fa_m->pins.n, 0);
    CHECK_EQ(fw_cat(PINS_FILE, buf, sizeof(buf)), 0);
    files_app_desk_focus();
    fw_desk_settle();
    /* Read strictly: one bad line refuses the whole file. */
    CHECK_EQ(vfs_unlink(&fw_vfs, fw_vfs.root, PINS_FILE), 0);
    fw_file(PINS_FILE, "/home/user/Desktop\n/tmp/x\n");
    fa_pins_load();
    CHECK_EQ(fa_m->pins.n, 0);
    CHECK_EQ(vfs_unlink(&fw_vfs, fw_vfs.root, PINS_FILE), 0);
    fw_file(PINS_FILE, "/home/user/Desktop\n");
    fa_pins_load();
    CHECK_EQ(fa_m->pins.n, 1);
    CHECK_EQ(files_app_panel_count(), 5);
    CHECK(strcmp(t[4].label, "Desktop") == 0 && t[4].icon == UI_ICON_DESKTOP);     /* a home folder's emblem */
    pins_init(&fa_m->pins);
    fw_clear();
    /* The owner's decision (2026-12-07): pins that can't be saved (/home
     * read-only here) stay until the power-off; the message comes once a
     * boot, for two failed saves, in the desktop's dialog, its third line
     * making the dialog 192 dp tall with its OK 20 dp lower. */
    fw_dir("/home/user/Desktop/RoA");
    fw_dir("/home/user/Desktop/RoB");
    files_app_desk_focus();
    fw_desk_settle();
    fw_ops.writable = fw_readonly;
    CHECK(!fa_m->pins_said);
    fw_pin_desk("RoA");
    CHECK(fa_m->pins_said && files_app_dialog_open() && fa_dlg == FA_DLG_MESSAGE);
    CHECK(strcmp(fa_dlg_l1, "Pins can't be saved because /home is") == 0);
    CHECK(strcmp(fa_dlg_l2, "read-only. They'll last until you turn") == 0);
    CHECK(strcmp(fa_dlg_l3, "Madire off.") == 0);
    CHECK_EQ(fa_dlgd.w.r.h, ui_px(192, 4));
    struct rect ok = ui_desk_dialog_button(&fa_dlgd, 0);
    CHECK(ok.y - fa_dlgd.w.r.y == 136 && ok.h == 32);
    CHECK(files_app_dialog_key(KEY_ENTER, true));       /* OK */
    files_app_dialog_key(KEY_ENTER, false);
    CHECK(!files_app_dialog_open());
    CHECK_EQ(fa_m->pins.n, 1);                          /* kept until the power-off */
    fw_pin_desk("RoB");                                 /* a second failed save: no message */
    CHECK(!files_app_dialog_open());
    CHECK_EQ(fa_m->pins.n, 2);
    CHECK(vfs_lookup(&fw_vfs, fw_vfs.root, PINS_FILE, &n) == 0 && n->size == 19);  /* as last written */
    fw_ops.writable = 0;
    /* A message two lines hold keeps the 172 dp dialog, its third line empty. */
    char a1[FILES_OPS_LINE_MAX], a2[FILES_OPS_LINE_MAX], a3[FILES_OPS_LINE_MAX];
    ui_desk_wrap3(fa_env.fonts->regular, "The paths are too long to copy (4 KiB at most).", ui_px(312, 4), a1, a2, a3,
                  sizeof(a1));
    CHECK(strcmp(a1, "The paths are too long to copy (4 KiB") == 0 && strcmp(a2, "at most).") == 0 && a3[0] == '\0');
    fa_dlg_message("This item is no longer there: its pin was removed.");
    CHECK(fa_dlg_l3[0] == '\0' && fa_dlgd.w.r.h == ui_px(172, 4));
    CHECK(ui_desk_dialog_button(&fa_dlgd, 0).y - fa_dlgd.w.r.y == 116);
    CHECK(files_app_dialog_key(KEY_ENTER, true));
    files_app_dialog_key(KEY_ENTER, false);
    pins_init(&fa_m->pins);
    fw_clear();
}

/* 1.5 stage 15f (note (17)(e)): a desktop icon's Pin to taskbar (row 9)
 * pins its path: the taskbar-pins file written ("<path>\n"), the taskbar
 * handed the pins; the row then shows Unpin from taskbar, which unpins it;
 * an app by its name (a taskbar button's or a tile's menu); a pinned
 * tile's key; a pin whose item is gone dropped when laid out. */
static void test_tpins_wired(void)
{
    char buf[256];
    CHECK(fa_m != 0 && fa_d != 0);
    CHECK_EQ(fa_m->tpins.n, 0);                 /* no taskbar-pins file: no pins */
    CHECK(fw_tb_calls > 0 && fw_tb_n == 0);
    fw_dir("/home/user/Desktop/TPin");
    files_app_desk_focus();
    fw_desk_settle();
    files_app_desk_space();
    int32_t i = fw_desk_icon("TPin");
    CHECK(i > 0);
    if (i <= 0)
        return;
    struct rect c = desk_icons_cell(&fa_di, i);
    fw_clear();
    fw_menu_calls = 0;
    CHECK(files_app_desk_right(c.x + 40, c.y + 30));
    fw_opened(UI_MENU_DESK_ITEM, false);
    CHECK((fw_greyed & 0x200) == 0 && (fw_alt & 0x200) == 0);
    CHECK(strcmp(ui_menu_label_alt(UI_MENU_DESK_ITEM, 9, fw_alt), "Pin to taskbar") == 0);
    fw_choose(9);
    CHECK_EQ(fa_m->tpins.n, 1);
    CHECK_EQ(fa_m->pins.n, 0);                  /* the M panel's pins untouched */
    CHECK_EQ(fw_cat(TPINS_FILE, buf, sizeof(buf)), 24);
    CHECK(strcmp(buf, "/home/user/Desktop/TPin\n") == 0);
    CHECK(fw_tb_n == 1 && fw_tb_key0 != 0 && strcmp(fw_tb_key0, "/home/user/Desktop/TPin") == 0);
    if (files_app_dialog_open()) {              /* none expected; never left open */
        CHECK(false);
        files_app_dialog_key(KEY_ENTER, true);
        files_app_dialog_key(KEY_ENTER, false);
    }
    /* Pinned: Unpin from taskbar. */
    i = fw_desk_icon("TPin");
    CHECK(i > 0);
    if (i <= 0)
        return;
    c = desk_icons_cell(&fa_di, i);
    fw_menu_calls = 0;
    CHECK(files_app_desk_right(c.x + 40, c.y + 30));
    fw_opened(UI_MENU_DESK_ITEM, false);
    CHECK((fw_greyed & 0x200) == 0 && (fw_alt & 0x200) != 0 && (fw_alt & 0x100) == 0);
    fw_choose(9);
    CHECK_EQ(fa_m->tpins.n, 0);
    CHECK_EQ(fw_cat(TPINS_FILE, buf, sizeof(buf)), 0);
    CHECK_EQ(fw_tb_n, 0);
    /* An app by its name (1.6a D2, CHANGED: About; was Console, which has a
     * fixed tile and is refused now, as Files is). */
    files_app_tpin_key("About", false);
    CHECK_EQ(fa_m->tpins.n, 1);
    CHECK_EQ(fw_cat(TPINS_FILE, buf, sizeof(buf)), 6);
    CHECK(strcmp(buf, "About\n") == 0);
    CHECK(fw_tb_n == 1 && strcmp(fw_tb_key0, "About") == 0);
    files_app_tpin_key("About", false);         /* already pinned: nothing */
    CHECK_EQ(fa_m->tpins.n, 1);
    files_app_tpin_key("About", true);
    CHECK_EQ(fa_m->tpins.n, 0);
    static const char *const fixed[2] = { "Files", "Console" };
    for (int f = 0; f < 2; f++) {
        files_app_tpin_key(fixed[f], false);
        CHECK_EQ(fa_m->tpins.n, 0);
        CHECK_EQ(fw_cat(TPINS_FILE, buf, sizeof(buf)), 0);
        CHECK(files_app_dialog_open());         /* "Some items can't be pinned." */
        files_app_dialog_key(KEY_ENTER, true);
        files_app_dialog_key(KEY_ENTER, false);
        CHECK(!files_app_dialog_open());
    }
    /* A pinned tile's key: its path; none for an app tile or past the pins. */
    CHECK(files_app_tile_key(0) == 0 && files_app_tile_key(UI_MENU_APPS) == 0);
    /* A pin whose item is gone: dropped when laid out, the file saved again. */
    files_app_tpin_key("/home/user/Desktop/TPin", false);
    CHECK_EQ(fa_m->tpins.n, 1);
    CHECK_EQ(vfs_rmdir(&fw_vfs, fw_vfs.root, "/home/user/Desktop/TPin"), 0);
    files_app_taskbar_layout();
    CHECK_EQ(fa_m->tpins.n, 0);
    CHECK_EQ(fw_cat(TPINS_FILE, buf, sizeof(buf)), 0);
    CHECK_EQ(fw_tb_n, 0);
    files_app_desk_focus();
    fw_desk_settle();
    pins_init(&fa_m->tpins);
    pins_setup(&fa_m->tpins, TPINS_MAX, true);
    fw_clear();
}

/* 1.5 stage 17 (note (20)): one action at a time. A pointer event as
 * desktop.c hands it on over the desktop: Files' pointer (no window under
 * it), then the desktop's icons. */
static void fw_desk_ptr(int32_t x, int32_t y, bool down, bool up, uint8_t mods)
{
    ++fw_now;
    files_app_desk_over(true);
    files_app_pointer(0, x, y, down, up, mods, fw_now);
    files_app_desk_pointer(x, y, down, up, mods, fw_now);
}

/* Icon from dragged onto icon to (press, a move past d(4), the move onto
 * it, the release), mods held throughout. */
static void fw_desk_drag(int32_t from, int32_t to, uint8_t mods)
{
    struct rect a = desk_icons_cell(&fa_di, (uint32_t)from), b = desk_icons_cell(&fa_di, (uint32_t)to);
    int32_t ax = a.x + a.w / 2, ay = a.y + 20, bx = b.x + b.w / 2, by = b.y + 20;
    fw_now += 100;
    fw_desk_ptr(ax, ay, true, false, mods);
    fw_desk_ptr(ax + 12, ay + 12, false, false, mods);
    fw_desk_ptr(bx, by, false, false, mods);
    fw_desk_ptr(bx, by, false, true, mods);
}

/* The desktop's dialog shows the message text (its lines joined by spaces). */
static bool fw_dlg_says(const char *text)
{
    char all[3 * (FILES_OPS_LINE_MAX + 1) + 2];
    ksnprintf(all, sizeof(all), "%s%s%s%s%s", fa_dlg_l1, fa_dlg_l2[0] ? " " : "", fa_dlg_l2,
              fa_dlg_l3[0] ? " " : "", fa_dlg_l3);
    return fa_dlg == FA_DLG_MESSAGE && strcmp(all, text) == 0;
}

/* The size of the file at path, or -1. */
static int64_t fw_size(const char *path)
{
    static char big[32768];
    return fw_cat(path, big, sizeof(big));
}

#define FW_BIG 20480                    /* 5 chunks: the copy takes several passes */
#define FW_BUSY "Another action is still running. Try again when it ends."
#define FW_ASKING "Files is waiting for an answer. Answer its question first."
#define FW_YES_BUSY "Nothing was done: another action is still running. Try again when it ends."

/* D1: a desktop drop while the desktop's paste (a copy of 20,480 bytes)
 * runs is refused with its message; the copy goes on to the end and the
 * dropped file stays. D2: while Files' question ("Delete permanently?")
 * waits, a desktop drop is refused with its message and the question
 * still waits; its Delete then deletes the item it named, nothing on the
 * desktop. And Yes to Files' question while an action runs (an action
 * started under the question, as the drop did before this fix) is refused
 * with its message: the item kept, the action ends whole. */
static void test_one_action(void)
{
    static char bigtext[FW_BIG + 1];
    struct vnode *n = NULL;
    memset(bigtext, 'b', FW_BIG);
    if (fw_files_win.open) {
        fw_files_win.open = false;      /* as desktop.c: the window manager closed it */
        files_app_closed(&fw_files_win);
    }
    fw_dir("/home/user/Desktop/Box17");
    fw_file("/home/user/Desktop/big17.bin", bigtext);
    fw_file("/home/user/Desktop/c17.txt", "c17\n");
    files_app_desk_focus();
    fw_desk_settle();
    fw_clear();
    int32_t ib = fw_desk_icon("big17.bin"), ic = fw_desk_icon("c17.txt"), ix = fw_desk_icon("Box17");
    CHECK(ib > 0 && ic > 0 && ix > 0);
    if (ib <= 0 || ic <= 0 || ix <= 0)
        return;
    /* D1. */
    fw_desk_click(ib);
    CHECK(fw_desk_key(KEY_CHAR, 'c', KEY_CTRL));
    CHECK(fw_desk_key(KEY_CHAR, 'v', KEY_CTRL));
    CHECK(fa_job == FA_JOB_PASTE && fa_jdesk_dst && !fa_jdrag);
    files_app_poll(++fw_now);
    files_app_poll(++fw_now);
    CHECK(fa_job == FA_JOB_PASTE);              /* still copying */
    fw_desk_drag(ic, ix, 0);
    CHECK(fa_job == FA_JOB_PASTE && fa_jdesk_dst && !fa_jdrag);    /* the running copy kept */
    CHECK(fw_dlg_says(FW_BUSY));
    if (files_app_dialog_open())
        CHECK(files_app_dialog_key(KEY_ESC, true));
    fw_desk_settle();
    CHECK_EQ(fw_size("/home/user/Desktop/big17 2.bin"), FW_BIG);   /* the copy whole */
    CHECK(vfs_lookup(&fw_vfs, fw_vfs.root, "/home/user/Desktop/c17.txt", &n) == 0);
    CHECK(vfs_lookup(&fw_vfs, fw_vfs.root, "/home/user/Desktop/Box17/c17.txt", &n) == -FS_ENOENT);
    /* D2: Files at Home asks "Delete q17.txt permanently?". */
    fw_file("/home/user/q17.txt", "q\n");
    files_app_open();
    fw_settle();
    fw_place(0);
    int32_t qi = fw_index("q17.txt");
    CHECK(qi >= 0);
    if (qi < 0)
        return;
    struct rect qr = ui_list_item_rect(&fa_m->list, (uint32_t)qi);
    fw_click(qr.x + 40, qr.y + qr.h / 2);
    CHECK(fa_m->list.items[qi].selected && fa_nsel() == 1);
    fw_key(KEY_DELETE, 0, KEY_SHIFT);
    CHECK(fa_ask == FA_ASK_DELETE && !fa_ask_desk && fa_m->view.mode == UI_FILES_ASK);
    files_app_desk_focus();
    fw_desk_settle();
    ib = fw_desk_icon("big17.bin");
    ix = fw_desk_icon("Box17");
    CHECK(ib > 0 && ix > 0);
    if (ib <= 0 || ix <= 0)
        return;
    fw_desk_drag(ib, ix, KEY_CTRL);             /* a Ctrl drop: a copy into Box17 */
    CHECK_EQ(fa_job, FA_JOB_NONE);              /* nothing started */
    CHECK(fw_dlg_says(FW_ASKING));
    CHECK(fa_ask == FA_ASK_DELETE && fa_m->view.mode == UI_FILES_ASK);     /* the question still waits */
    if (files_app_dialog_open())
        CHECK(files_app_dialog_key(KEY_ESC, true));
    fw_key(KEY_TAB, 0, 0);                      /* Files' Delete */
    fw_key(KEY_ENTER, 0, 0);
    fw_desk_settle();
    CHECK(vfs_lookup(&fw_vfs, fw_vfs.root, "/home/user/q17.txt", &n) == -FS_ENOENT);       /* the item it named */
    CHECK_EQ(fw_size("/home/user/Desktop/big17.bin"), FW_BIG);                            /* not the desktop's */
    CHECK(vfs_lookup(&fw_vfs, fw_vfs.root, "/home/user/Desktop/Box17/big17.bin", &n) == -FS_ENOENT);
    /* Yes while an action runs: Files asks about q18.txt; an action of the
     * desktop's starts under the question (the old drop path); Yes is refused. */
    fw_file("/home/user/q18.txt", "q\n");
    fw_key(KEY_F5, 0, 0);                       /* Home read again */
    fw_settle();
    qi = fw_index("q18.txt");
    CHECK(qi >= 0);
    if (qi < 0)
        return;
    qr = ui_list_item_rect(&fa_m->list, (uint32_t)qi);
    fw_click(qr.x + 40, qr.y + qr.h / 2);
    fw_key(KEY_DELETE, 0, KEY_SHIFT);
    CHECK(fa_ask == FA_ASK_DELETE && !fa_ask_desk);
    files_app_desk_focus();
    fw_desk_settle();
    ib = fw_desk_icon("big17.bin");
    CHECK(ib > 0);
    if (ib <= 0)
        return;
    files_app_desk_space();
    desk_icons_click(&fa_di, ib, 0);
    fa_copy(fa_m->jdir, sizeof(fa_m->jdir), "/home/user/Desktop/Box17");
    fa_jmove = false;
    fa_src_desk();
    fa_job_begin(FA_JOB_PASTE, false);
    files_app_poll(++fw_now);
    CHECK(fa_job == FA_JOB_PASTE && fa_jdesk);
    fw_key(KEY_TAB, 0, 0);
    fw_key(KEY_ENTER, 0, 0);
    CHECK(fa_job == FA_JOB_PASTE && fa_jdesk);  /* the action kept */
    CHECK(fa_ask == FA_ASK_NONE && fa_m->view.mode == UI_FILES_LIST);
    CHECK(fa_m->view.status_error && strcmp(fa_m->status, FW_YES_BUSY) == 0);
    fw_desk_settle();
    CHECK(vfs_lookup(&fw_vfs, fw_vfs.root, "/home/user/q18.txt", &n) == 0);               /* kept */
    CHECK_EQ(fw_size("/home/user/Desktop/big17.bin"), FW_BIG);
    CHECK_EQ(fw_size("/home/user/Desktop/Box17/big17.bin"), FW_BIG);                      /* the copy whole */
    fw_clear();
}

/* 1.5 stage 17 (note (20) (f), the fresh-eyes review's finding): Files'
 * own question ("Delete permanently?") waits and no action runs; the
 * Files window closed unanswered cancels the question (as Windows treats
 * closing a dialog's window): the item kept, and the desktop's New Folder
 * then works (before the fix every action stayed refused, "Files is
 * waiting for an answer", until a restart). */
static void test_close_cancels(void)
{
    struct vnode *n = NULL;
    fw_file("/home/user/q19.txt", "q\n");
    files_app_open();
    fw_settle();
    fw_place(0);
    int32_t qi = fw_index("q19.txt");
    CHECK(qi >= 0);
    if (qi < 0)
        return;
    struct rect qr = ui_list_item_rect(&fa_m->list, (uint32_t)qi);
    fw_click(qr.x + 40, qr.y + qr.h / 2);
    fw_key(KEY_DELETE, 0, KEY_SHIFT);
    CHECK(fa_ask == FA_ASK_DELETE && !fa_ask_desk && fa_job == FA_JOB_NONE);
    CHECK(fa_m->view.mode == UI_FILES_ASK);     /* the question panel shows */
    fw_files_win.open = false;                  /* as desktop.c: the window manager closed it */
    files_app_closed(&fw_files_win);
    CHECK_EQ(fa_ask, FA_ASK_NONE);              /* the question cancelled */
    /* 1.5 stage 18a (the second review's LOW 3): the view is put back to
     * the list by the close itself (files_app_open would set it again, so
     * this is read before the window opens) ... */
    CHECK(fa_m->view.mode == UI_FILES_LIST);
    CHECK(vfs_lookup(&fw_vfs, fw_vfs.root, "/home/user/q19.txt", &n) == 0);  /* the item kept */
    /* ... and Files opened again shows its list with the item, no question */
    files_app_open();
    fw_settle();
    CHECK(fw_files_win.open && fa_m->view.mode == UI_FILES_LIST && fa_ask == FA_ASK_NONE);
    CHECK(fw_index("q19.txt") >= 0);
    fw_files_win.open = false;
    files_app_closed(&fw_files_win);
    files_app_desk_focus();
    fw_desk_settle();
    if (files_app_dialog_open())
        CHECK(files_app_dialog_key(KEY_ESC, true));
    fa_desk_menu(UI_MENU_F_NEW_FOLDER);         /* the desktop menu's New Folder */
    CHECK(fa_dlg != FA_DLG_MESSAGE);            /* no refusal */
    CHECK(vfs_lookup(&fw_vfs, fw_vfs.root, "/home/user/Desktop/New Folder", &n) == 0);
    fw_desk_settle();                           /* read again: its rename field opens */
    CHECK(fa_drenaming && fw_desk_key(KEY_ESC, 0, 0) && !fa_drenaming);    /* its name kept */
    fw_clear();
}

/* The desktop's dialog says msg; OK (Esc) closes it. */
static void fw_refused(const char *msg)
{
    CHECK(fw_dlg_says(msg));
    if (files_app_dialog_open())
        CHECK(files_app_dialog_key(KEY_ESC, true));
}

/* 1.5 stage 17 (note (20) (f), the fresh-eyes review's coverage): with
 * Files focused, a right press on the empty desktop takes the focus
 * (ui_wm_desk_right, desktop.c's rule; not while the left button is held
 * or a menu holds it, nor off the desktop), and the name typed after the
 * desktop menu's New Folder reaches the desktop's field. A desktop drag
 * started BEFORE an action (Files' Ctrl+V, a copy of 20,480 bytes): the
 * drop is refused at fa_drop_go with its message, nothing moved, the copy
 * whole. During an action: the desktop's menu rows (New Folder, and Open
 * among the other rows) and F2 show the exact message; Files' F2, Delete
 * and Ctrl+X show it on the status line. A desktop rename field opened
 * before an action: Enter refused (the field kept, the name unchanged),
 * after the action Enter renames. While Files' question waits: the
 * desktop's keys (F2, Delete, Shift+Delete, Ctrl+X, Ctrl+C, Ctrl+V) and
 * menu rows (New Folder, New File, Rename, Cut, Copy, Paste, Move to
 * Trash, Empty Trash) each refused with its message, nothing changed;
 * Cancel then keeps the item. */
static void test_one_action_more(void)
{
    static char bigtext[FW_BIG + 1];
    struct vnode *n = NULL;
    memset(bigtext, 'b', FW_BIG);
    fw_file("/home/user/big20.bin", bigtext);
    fw_file("/home/user/q21.txt", "q\n");
    fw_dir("/home/user/Desktop/Box20");
    fw_file("/home/user/Desktop/c20.txt", "c20\n");
    fw_file("/home/user/Desktop/t20.txt", "t20\n");
    files_app_open();
    fw_settle();
    fw_place(0);
    int32_t bi = fw_index("big20.bin");
    CHECK(bi >= 0);
    if (bi < 0)
        return;
    struct rect br = ui_list_item_rect(&fa_m->list, (uint32_t)bi);
    fw_click(br.x + 40, br.y + br.h / 2);
    fw_key(KEY_CHAR, 'c', KEY_CTRL);            /* Files' clipboard: big20.bin */
    CHECK_EQ(fa_m->clip.n, 1);
    /* A right press on the empty desktop with Files focused. */
    struct ui_window *under = 0;
    CHECK(fw_wm.focus == &fw_files_win);
    CHECK(ui_wm_hit(&fw_wm, 1010, 20, &under) == UI_HIT_DESKTOP);
    fw_wm.left = true;
    CHECK(!ui_wm_desk_right(&fw_wm, true, false) && fw_wm.focus == &fw_files_win);
    fw_wm.left = false;
    CHECK(!ui_wm_desk_right(&fw_wm, true, true) && fw_wm.focus == &fw_files_win);
    CHECK(!ui_wm_desk_right(&fw_wm, false, false) && fw_wm.focus == &fw_files_win);
    CHECK(ui_wm_desk_right(&fw_wm, true, false) && fw_wm.focus == 0);
    files_app_desk_focus();
    fw_desk_settle();
    fa_desk_menu(UI_MENU_F_NEW_FOLDER);
    fw_desk_settle();                           /* read again: its rename field opens */
    CHECK(fa_drenaming);
    CHECK(fw_desk_key(KEY_CHAR, 'F', 0) && fw_desk_key(KEY_CHAR, '2', 0) && fw_desk_key(KEY_CHAR, '0', 0));
    CHECK(fw_desk_key(KEY_ENTER, 0, 0));
    fw_desk_settle();
    CHECK(vfs_lookup(&fw_vfs, fw_vfs.root, "/home/user/Desktop/F20", &n) == 0);
    /* t20.txt to the Trash (Empty Trash below needs a full Trash). */
    int32_t it = fw_desk_icon("t20.txt");
    CHECK(it > 0);
    if (it <= 0)
        return;
    fw_desk_click(it);
    CHECK(fw_desk_key(KEY_DELETE, 0, 0));
    fw_desk_settle();
    CHECK(fa_trash_n > 0);
    /* A desktop drag of c20.txt starts, then Files' Ctrl+V starts a copy;
     * the drop onto Box20 is refused at fa_drop_go. */
    int32_t ic = fw_desk_icon("c20.txt"), ix = fw_desk_icon("Box20");
    CHECK(ic > 0 && ix > 0);
    if (ic <= 0 || ix <= 0)
        return;
    struct rect a = desk_icons_cell(&fa_di, (uint32_t)ic), b = desk_icons_cell(&fa_di, (uint32_t)ix);
    int32_t ax = a.x + a.w / 2, ay = a.y + 20, bx = b.x + b.w / 2, by = b.y + 20;
    fw_now += 100;
    fw_desk_ptr(ax, ay, true, false, 0);
    fw_desk_ptr(ax + 12, ay + 12, false, false, 0);
    CHECK(fa_drag && fa_drag_desk && fa_job == FA_JOB_NONE);       /* the drag started first */
    /* No input starts an action during a drag (the keys wait, the menus
     * can't open): the action is started directly, as Files' Paste. */
    fa_paste(-1);
    CHECK(fa_job == FA_JOB_PASTE && !fa_jdesk);
    fw_desk_ptr(bx, by, false, false, 0);
    fw_desk_ptr(bx, by, false, true, 0);
    CHECK(fa_job == FA_JOB_PASTE && !fa_jdrag);                    /* the running copy kept */
    fw_refused(FW_BUSY);
    CHECK(vfs_lookup(&fw_vfs, fw_vfs.root, "/home/user/Desktop/c20.txt", &n) == 0);
    CHECK(vfs_lookup(&fw_vfs, fw_vfs.root, "/home/user/Desktop/Box20/c20.txt", &n) == -FS_ENOENT);
    /* During the action: the desktop's rows and F2; Files' keys. */
    fa_desk_menu(UI_MENU_F_NEW_FOLDER);
    fw_refused(FW_BUSY);
    fa_desk_menu(UI_MENU_F_OPEN);
    fw_refused(FW_BUSY);
    CHECK(fw_desk_key(KEY_F2, 0, 0));
    fw_refused(FW_BUSY);
    CHECK(!fa_drenaming);
    fa_m->status[0] = '\0';
    fw_key(KEY_F2, 0, 0);
    CHECK(fa_m->view.status_error && strcmp(fa_m->status, FW_BUSY) == 0);
    fa_m->status[0] = '\0';
    fw_key(KEY_DELETE, 0, KEY_SHIFT);
    CHECK(strcmp(fa_m->status, FW_BUSY) == 0 && fa_ask == FA_ASK_NONE);
    fa_m->status[0] = '\0';
    fw_key(KEY_CHAR, 'x', KEY_CTRL);
    CHECK(strcmp(fa_m->status, FW_BUSY) == 0);
    CHECK(fa_job == FA_JOB_PASTE);
    fw_desk_settle();
    CHECK_EQ(fw_size("/home/user/big20 2.bin"), FW_BIG);          /* the copy whole */
    /* A desktop rename field opened before an action. */
    ic = fw_desk_icon("c20.txt");
    CHECK(ic > 0);
    if (ic <= 0)
        return;
    fw_desk_click(ic);
    CHECK(fw_desk_key(KEY_F2, 0, 0) && fa_drenaming);
    const char *typed = "z20.txt";
    for (const char *p = typed; *p; p++)
        CHECK(fw_desk_key(KEY_CHAR, *p, 0));
    fw_key(KEY_CHAR, 'v', KEY_CTRL);            /* Files: a second copy */
    CHECK(fa_job == FA_JOB_PASTE);
    CHECK(fw_desk_key(KEY_ENTER, 0, 0));
    fw_refused(FW_BUSY);
    CHECK(fa_drenaming);                        /* the field kept */
    if (!fa_drenaming)
        return;                                 /* (else Enter below would open the icon) */
    CHECK(vfs_lookup(&fw_vfs, fw_vfs.root, "/home/user/Desktop/c20.txt", &n) == 0);
    fw_settle();                                /* the copy ends (the desktop reads after the field) */
    CHECK(fw_desk_key(KEY_ENTER, 0, 0));
    CHECK(!fa_drenaming);
    fw_desk_settle();
    CHECK(vfs_lookup(&fw_vfs, fw_vfs.root, "/home/user/Desktop/z20.txt", &n) == 0);
    /* While Files' question waits. */
    fw_key(KEY_F5, 0, 0);
    fw_settle();
    int32_t qi = fw_index("q21.txt");
    CHECK(qi >= 0);
    if (qi < 0)
        return;
    struct rect qr = ui_list_item_rect(&fa_m->list, (uint32_t)qi);
    fw_click(qr.x + 40, qr.y + qr.h / 2);
    fw_key(KEY_DELETE, 0, KEY_SHIFT);
    CHECK(fa_ask == FA_ASK_DELETE && !fa_ask_desk);
    files_app_desk_focus();
    fw_desk_settle();
    int32_t iz = fw_desk_icon("z20.txt");
    CHECK(iz > 0);
    if (iz <= 0)
        return;
    fw_desk_click(iz);
    uint32_t before = fa_di.n;
    CHECK(fw_desk_key(KEY_F2, 0, 0));
    fw_refused(FW_ASKING);
    CHECK(!fa_drenaming);
    CHECK(fw_desk_key(KEY_DELETE, 0, 0));
    fw_refused(FW_ASKING);
    CHECK(fw_desk_key(KEY_DELETE, 0, KEY_SHIFT));
    fw_refused(FW_ASKING);
    CHECK(fw_desk_key(KEY_CHAR, 'x', KEY_CTRL));
    fw_refused(FW_ASKING);
    CHECK(fw_desk_key(KEY_CHAR, 'c', KEY_CTRL));
    fw_refused(FW_ASKING);
    CHECK(fw_desk_key(KEY_CHAR, 'v', KEY_CTRL));
    fw_refused(FW_ASKING);
    static const enum ui_menu_action rows[] = { UI_MENU_F_NEW_FOLDER, UI_MENU_F_NEW_FILE, UI_MENU_F_RENAME,
                                                UI_MENU_F_CUT, UI_MENU_F_COPY, UI_MENU_F_PASTE,
                                                UI_MENU_F_TRASH, UI_MENU_F_EMPTY };
    for (uint32_t k = 0; k < sizeof(rows) / sizeof(rows[0]); k++) {
        fa_desk_menu(rows[k]);
        fw_refused(FW_ASKING);
    }
    CHECK(!fa_drenaming && fa_job == FA_JOB_NONE);
    CHECK(fa_ask == FA_ASK_DELETE && !fa_ask_desk);   /* the question still waits */
    fw_desk_settle();
    CHECK_EQ(fa_di.n, before);                  /* nothing made, moved or deleted */
    CHECK(vfs_lookup(&fw_vfs, fw_vfs.root, "/home/user/Desktop/z20.txt", &n) == 0);
    CHECK(fa_trash_n > 0);                      /* the Trash not emptied */
    fw_key(KEY_ENTER, 0, 0);                    /* Cancel (focused) */
    CHECK_EQ(fa_ask, FA_ASK_NONE);
    CHECK(vfs_lookup(&fw_vfs, fw_vfs.root, "/home/user/q21.txt", &n) == 0);
    fw_settle();
    fw_clear();
}

/* 1.6 stage 2 (docs/plans/1.6.md, C2 items 1 and 2; audit items 5 and
 * 14): the desktop's keys wired as desktop.c calls them with no window
 * focused. Self-contained: it reads the Desktop folder again and works
 * from the names it finds there. */
static void fw_desk_fresh(void)
{
    files_app_desk_focus();
    fw_desk_settle();
    files_app_desk_space();                     /* nothing selected */
    fa_di.cursor = -1;                          /* no icon focused */
    fa_di.ring = false;
}

/* The icons whose shown name starts with c (either case), in icon order. */
static uint32_t fw_desk_starting(char c, int32_t *out, uint32_t max)
{
    uint32_t n = 0;
    char lc = c >= 'A' && c <= 'Z' ? (char)(c - 'A' + 'a') : c;
    for (uint32_t i = 0; i < fa_di.n && n < max; i++) {
        const char *nm = i == 0 ? "Trash" : fa_d->ditems[i - 1].name;
        char f = nm[0] >= 'A' && nm[0] <= 'Z' ? (char)(nm[0] - 'A' + 'a') : nm[0];
        if (f == lc)
            out[n++] = (int32_t)i;
    }
    return n;
}

/* Exactly icon i selected, focused, with the ring. */
static bool fw_desk_only(int32_t i)
{
    return i >= 0 && fa_di.cursor == i && fa_di.sel[i] && desk_icons_nsel(&fa_di) == 1 && fa_di.ring;
}

/* Enter with nothing selected is taken and opens nothing (today it was
 * not taken, so the Console window opened); so are Space, Esc, Tab, F1,
 * punctuation, Ctrl+B and Alt+A: the window manager is never reached. */
static void test_desk_enter_nothing(void)
{
    fw_desk_fresh();
    bool files_open = fw_files_win.open;
    CHECK(fw_desk_key(KEY_ENTER, 0, 0));
    CHECK(fw_desk_key(KEY_KP_ENTER, 0, 0));
    CHECK_EQ(desk_icons_nsel(&fa_di), 0);
    CHECK_EQ(fw_files_win.open, files_open);    /* nothing opened */
    CHECK(fw_desk_key(KEY_SPACE, ' ', 0));
    CHECK(fw_desk_key(KEY_ESC, 0, 0));
    CHECK(fw_desk_key(KEY_TAB, '\t', 0));
    CHECK(fw_desk_key(KEY_F1, 0, 0));
    CHECK(fw_desk_key(KEY_CHAR, ';', 0));
    CHECK(fw_desk_key(KEY_CHAR, 'b', KEY_CTRL));
    CHECK(fw_desk_key(KEY_CHAR, 'a', KEY_ALT));
    CHECK_EQ(desk_icons_nsel(&fa_di), 0);
    CHECK_EQ(fa_di.cursor, -1);
    CHECK_EQ(fw_files_win.open, files_open);
}

/* A letter with no window focused selects the first icon whose name
 * starts with it, in icon order from the one after the focused icon; the
 * same letter again the next, wrapping round; Shift and Caps change
 * nothing; a key with no match changes nothing; Ctrl+letter and
 * Alt+letter select nothing by name; a rename field keeps its letters. */
static void test_desk_letter_selects(void)
{
    struct vnode *n = NULL;
    if (vfs_lookup(&fw_vfs, fw_vfs.root, "/home/user/Desktop/Alpha", &n) != 0)
        fw_dir("/home/user/Desktop/Alpha");
    if (vfs_lookup(&fw_vfs, fw_vfs.root, "/home/user/Desktop/apple", &n) != 0)
        fw_dir("/home/user/Desktop/apple");
    fw_desk_fresh();
    int32_t a[DESK_ICONS_MAX];
    uint32_t na = fw_desk_starting('a', a, DESK_ICONS_MAX);
    CHECK(na >= 2);
    if (na < 2)
        return;
    CHECK(fw_desk_key(KEY_CHAR, 'a', 0));
    CHECK(fw_desk_only(a[0]));
    CHECK(fw_desk_key(KEY_CHAR, 'a', 0));
    CHECK(fw_desk_only(a[1]));
    for (uint32_t k = 2; k < na; k++)
        CHECK(fw_desk_key(KEY_CHAR, 'a', 0));
    CHECK(fw_desk_key(KEY_CHAR, 'A', KEY_SHIFT));   /* wraps round; Shift: the same letter */
    CHECK(fw_desk_only(a[0]));
    CHECK_EQ(fa_di.anchor, a[0]);
    /* No match: nothing changes. */
    int32_t none[DESK_ICONS_MAX];
    CHECK_EQ(fw_desk_starting('7', none, DESK_ICONS_MAX), 0);
    CHECK(fw_desk_key(KEY_CHAR, '7', 0));
    CHECK(fw_desk_only(a[0]));
    /* 't' with no icon focused: the Trash (icon 0) first, then each t in turn. */
    int32_t t[DESK_ICONS_MAX];
    uint32_t nt = fw_desk_starting('t', t, DESK_ICONS_MAX);
    CHECK(nt >= 1 && t[0] == 0);
    fa_di.cursor = -1;
    CHECK(fw_desk_key(KEY_CHAR, 't', 0));
    CHECK(fw_desk_only(0));
    fa_di.cursor = -1;
    for (uint32_t k = 0; k < nt; k++)
        CHECK(fw_desk_key(KEY_CHAR, 't', 0));
    CHECK(fw_desk_only(t[nt - 1]));
    /* Alt+letter and punctuation select nothing by name. */
    CHECK(fw_desk_key(KEY_CHAR, 'a', KEY_ALT));
    CHECK(fw_desk_key(KEY_CHAR, '.', 0));
    CHECK(fw_desk_only(t[nt - 1]));
    /* The next a after the Trash. */
    CHECK(fw_desk_key(KEY_CHAR, 'a', 0));
    int32_t sel = fa_di.cursor;
    CHECK(fw_desk_only(sel));
    /* A rename field open: the letters go into the field, not to type-to-select. */
    CHECK(fw_desk_key(KEY_F2, 0, 0));
    CHECK(fa_drenaming);
    if (!fa_drenaming)
        return;
    CHECK(fw_desk_key(KEY_CHAR, 'q', 0));
    CHECK(strcmp(fa_d->field.buf, "q") == 0);   /* the whole name was selected: replaced */
    CHECK_EQ(fa_di.cursor, sel);
    CHECK(fw_desk_key(KEY_ESC, 0, 0));
    CHECK(!fa_drenaming);
    fw_desk_settle();
}

/* ---- 1.6 stage 3: undo and redo (docs/plans/1.6.md C3; the S3 pre-code
 * report, section 1: these five cases were written first and run on the
 * kernel before S3's code, where they fail) ---- */

static bool fw_exists(const char *path)
{
    struct vnode *n = NULL;
    return vfs_lookup(&fw_vfs, fw_vfs.root, path, &n) == 0;
}

/* Files open at Home, read again (F5), settled. */
static void fw_files_home(void)
{
    if (!fw_files_win.open)
        files_app_open();
    fw_settle();
    fw_place(0);
    fw_key(KEY_F5, 0, 0);
    fw_settle();
}

/* Files' item `name` selected alone (a click on it). */
static bool fw_select(const char *name)
{
    int32_t i = fw_index(name);
    if (i < 0)
        return false;
    struct rect ir = ui_list_item_rect(&fa_m->list, (uint32_t)i);
    fw_now += 100;
    fw_click(ir.x + 40, ir.y + ir.h / 2);
    return fa_m->list.items[i].selected && fa_nsel() == 1;
}

/* F2 in Files, the name typed over the whole name, Enter. */
static void fw_rename_files(const char *name)
{
    fw_key(KEY_F2, 0, 0);
    CHECK(fa_m->view.renaming);
    for (const char *p = name; *p; p++)
        fw_key(KEY_CHAR, *p, 0);
    fw_key(KEY_ENTER, 0, 0);
    fw_settle();
}

/* Ctrl+Z in Files (focused): the rename undone. */
static void test_undo_rename_files_ctrl_z(void)
{
    fw_file("/home/user/u1.txt", "");
    fw_files_home();
    CHECK(fw_select("u1.txt"));
    fw_rename_files("u2.txt");
    CHECK(fw_exists("/home/user/u2.txt") && !fw_exists("/home/user/u1.txt"));
    fw_ctrl('z');
    fw_settle();
    CHECK(fw_exists("/home/user/u1.txt") && !fw_exists("/home/user/u2.txt"));
}

/* Ctrl+Y in Files: the rename made again (after the undo above). */
static void test_redo_ctrl_y(void)
{
    CHECK(fw_exists("/home/user/u1.txt") && !fw_exists("/home/user/u2.txt"));
    fw_ctrl('y');
    fw_settle();
    CHECK(fw_exists("/home/user/u2.txt") && !fw_exists("/home/user/u1.txt"));
}

/* Files' empty-space menu after a recorded action: an Undo row at the top. */
static void test_undo_menu_row_files(void)
{
    fw_files_home();
    struct ui_files_layout lay = fw_layout();
    fw_now += 100;
    fw_click(lay.content.x + 60, lay.content.y + lay.content.h - 12);  /* the empty space: nothing selected */
    CHECK_EQ(fa_nsel(), 0);
    fw_clear();
    fw_menu_calls = 0;
    fw_key(KEY_MENU, 0, 0);
    CHECK_EQ(fw_menu_calls, 1);
    CHECK(fw_mn.menu_open);
    CHECK(ui_menu_count(&fw_mn.menu) > ui_menu_rows(UI_MENU_FILES_SPACE));
    CHECK(ui_menu_row_action(&fw_mn.menu, 0) != UI_MENU_F_NEW_FOLDER);
    if (fw_mn.menu_open)
        fw_close();
}

/* Ctrl+Z on the desktop (no window focused): the desktop's rename undone. */
static void test_undo_rename_desk_ctrl_z(void)
{
    fw_file("/home/user/Desktop/d1.txt", "");
    fa_desk_refresh();
    fw_desk_fresh();
    int32_t i = fw_desk_icon("d1.txt");
    CHECK(i > 0);
    if (i <= 0)
        return;
    fw_desk_click(i);
    CHECK(fw_desk_key(KEY_F2, 0, 0) && fa_drenaming);
    CHECK(fw_desk_key(KEY_CHAR, 'd', 0) && fw_desk_key(KEY_CHAR, '2', 0));
    CHECK(fw_desk_key(KEY_ENTER, 0, 0));
    fw_desk_settle();
    CHECK(fw_exists("/home/user/Desktop/d2") && !fw_exists("/home/user/Desktop/d1.txt"));
    CHECK(fw_desk_key(KEY_CHAR, 'z', KEY_CTRL));
    fw_desk_settle();
    CHECK(fw_exists("/home/user/Desktop/d1.txt") && !fw_exists("/home/user/Desktop/d2"));
}

/* The owner's must-fix (2026-12-14, decision 13): the desktop's partial
 * undo message says where the full list is, whole in its dialog's three
 * lines: an item renamed on the desktop, removed, then Ctrl+Z there; and
 * twelve long names: fewer shown ("and N more"), the end never cut. */
static void test_undo_desk_full_list(void)
{
    fw_file("/home/user/Desktop/d3.txt", "");
    fa_desk_refresh();
    fw_desk_fresh();
    int32_t i = fw_desk_icon("d3.txt");
    CHECK(i > 0);
    if (i <= 0)
        return;
    fw_desk_click(i);
    CHECK(fw_desk_key(KEY_F2, 0, 0) && fa_drenaming);
    CHECK(fw_desk_key(KEY_CHAR, 'd', 0) && fw_desk_key(KEY_CHAR, '4', 0));
    CHECK(fw_desk_key(KEY_ENTER, 0, 0));
    fw_desk_settle();
    CHECK(fw_exists("/home/user/Desktop/d4"));
    CHECK_EQ(vfs_unlink(&fw_vfs, fw_vfs.root, "/home/user/Desktop/d4"), 0);
    fa_desk_refresh();
    fw_desk_fresh();
    CHECK(fw_desk_key(KEY_CHAR, 'z', KEY_CTRL));
    for (int k = 0; k < 4000 && fa_job != FA_JOB_NONE; k++)
        files_app_poll(++fw_now);
    CHECK(fw_dlg_says("Can't undo Rename. Left as they are: 'd4'. Full list: dmesg in the Console."));
    CHECK(strcmp(fa_dlg_l1, "Can't undo Rename. Left as they are:") == 0);
    CHECK(strcmp(fa_dlg_l2, "'d4'. Full list: dmesg in the Console.") == 0);
    CHECK(fa_dlg_l3[0] == '\0');
    CHECK(files_app_dialog_key(KEY_ESC, true));
    CHECK(fa_dlg == FA_DLG_NONE);
    fw_desk_settle();
    CHECK(!fw_exists("/home/user/Desktop/d3.txt"));

    static char big[12][31];
    const char *bn[12];
    uint32_t bl[12];
    for (int k = 0; k < 12; k++) {
        memset(big[k], (char)('a' + k), 6);
        big[k][6] = '\0';
        bn[k] = big[k];
        bl[k] = 6;
    }
    char out[3 * FILES_OPS_LINE_MAX];
    int32_t max = ui_px(312, fa_env.scale);
    fa_undo_desk_text(out, sizeof(out), bn, bl, 12, 12, 3, 15, false, "Move");
    CHECK(strcmp(out, "Undid Move: 3 of 15 items. Left as they are: 'aaaaaa', 'bbbbbb' and 10 more. "
                      "Full list: dmesg in the Console.") == 0);   /* a third name would not fit */
    CHECK(ui_desk_fits3(fa_env.fonts->regular, out, max, FILES_OPS_LINE_MAX));
    fa_dlg_message(out);
    CHECK(fw_dlg_says(out));            /* shown whole: nothing cut */
    files_app_dialog_key(KEY_ESC, true);
    for (int k = 0; k < 12; k++) {      /* 20 characters each: one fits */
        memset(big[k], (char)('a' + k), 20);
        big[k][20] = '\0';
        bl[k] = 20;
    }
    fa_undo_desk_text(out, sizeof(out), bn, bl, 12, 12, 0, 12, false, "Move");
    CHECK(strcmp(out, "Can't undo Move. Left as they are: 'aaaaaaaaaaaaaaaaaaaa' and 11 more. "
                      "Full list: dmesg in the Console.") == 0);
    CHECK(ui_desk_fits3(fa_env.fonts->regular, out, max, FILES_OPS_LINE_MAX));
    fa_dlg_message(out);
    CHECK(fw_dlg_says(out));
    files_app_dialog_key(KEY_ESC, true);
    for (int k = 0; k < 12; k++) {      /* 30 characters each: none fits ("<k> items.") */
        memset(big[k], (char)('a' + k), 30);
        big[k][30] = '\0';
        bl[k] = 30;
    }
    fa_undo_desk_text(out, sizeof(out), bn, bl, 12, 12, 0, 12, false, "Move");
    CHECK(strcmp(out, "Can't undo Move. Left as they are: 12 items. Full list: dmesg in the Console.") == 0);
    CHECK(ui_desk_fits3(fa_env.fonts->regular, out, max, FILES_OPS_LINE_MAX));
    /* More names than the dialog holds even alone: "<k> items." */
    static char huge[12][121];
    for (int k = 0; k < 12; k++) {
        memset(huge[k], 'h', 120);
        huge[k][120] = '\0';
        bn[k] = huge[k];
        bl[k] = 120;
    }
    fa_undo_desk_text(out, sizeof(out), bn, bl, 12, 14, 2, 16, true, "Move to Trash");
    CHECK(strcmp(out, "Redid Move to Trash: 2 of 16 items. Left as they are: 14 items. Full list: dmesg in the Console.") ==
          0);
    CHECK(ui_desk_fits3(fa_env.fonts->regular, out, max, FILES_OPS_LINE_MAX));
    fa_undo_desk_text(out, sizeof(out), bn, bl, 12, 14, 0, 14, false, "Move to Trash");
    CHECK(strcmp(out, "Can't undo Move to Trash. Left as they are: 14 items. Full list: dmesg in the Console.") == 0);
    CHECK(ui_desk_fits3(fa_env.fonts->regular, out, max, FILES_OPS_LINE_MAX));
    /* A dialog too narrow for even "<k> items.": the names line left out. */
    uint32_t scale0 = fa_env.scale;
    fa_env.scale = 1;                   /* 78 px a line: 9 characters */
    fa_undo_desk_text(out, sizeof(out), bn, bl, 12, 14, 0, 14, false, "Move");
    CHECK(strcmp(out, "Can't undo Move. Full list: dmesg in the Console.") == 0);
    fa_env.scale = scale0;
    /* ui_desk_fits3 says no when the third line would be cut. */
    memset(huge[0], 'w', 120);
    CHECK(!ui_desk_fits3(fa_env.fonts->regular, huge[0], max / 4, FILES_OPS_LINE_MAX));
}

/* The desktop's menu (the Menu key, nothing selected) after a recorded
 * action: an Undo or Redo row at the top. */
static void test_undo_menu_row_desk(void)
{
    fw_desk_fresh();
    fw_clear();
    fw_menu_calls = 0;
    CHECK(fw_desk_key(KEY_MENU, 0, 0));
    CHECK_EQ(fw_menu_calls, 1);
    CHECK(fw_mn.menu_open);
    CHECK(ui_menu_count(&fw_mn.menu) > ui_menu_rows(UI_MENU_DESKTOP));
    CHECK(ui_menu_row_action(&fw_mn.menu, 0) != UI_MENU_F_NEW_FOLDER);
    if (fw_mn.menu_open)
        fw_close();
}

/* ---- 1.6 stage 3: the guards' cases (the S3 pre-code report, section 8:
 * each names the mutation check whose removed guard it catches) ---- */

/* Two more RAM filesystems with pages of their own (the first one's pool
 * is nearly full by now), mounted on /home/user/x1 and /home/user/x2:
 * moves across filesystems, as Disk mode's /tmp and /home. */
#define FW_POOL2 48u
static unsigned char fw_pool2[FW_POOL2][RAMFS_PAGE] __attribute__((aligned(4096)));
static unsigned char fw_used2[FW_POOL2];

static uint64_t fw_palloc2(void)
{
    for (unsigned i = 0; i < FW_POOL2; i++) {
        if (!fw_used2[i]) {
            fw_used2[i] = 1;
            return (uint64_t)(i + 1) * RAMFS_PAGE;
        }
    }
    return 0;
}

static void fw_pfree2(uint64_t frame)
{
    fw_used2[frame / RAMFS_PAGE - 1] = 0;
}

static volatile void *fw_pmap2(uint64_t frame)
{
    return fw_pool2[frame / RAMFS_PAGE - 1];
}

static const struct ramfs_pages fw_source2 = { fw_palloc2, fw_pfree2, fw_pmap2, fw_punmap };
static struct ramfs fw_xfs[2];
static bool fw_xfs_on;

static void fw_xfs_mount(void)
{
    static const char *const at[2] = { "/home/user/x1", "/home/user/x2" };
    if (fw_xfs_on)
        return;
    fw_xfs_on = true;
    for (int k = 0; k < 2; k++) {
        struct vnode *on = NULL;
        fw_dir(at[k]);
        CHECK_EQ(vfs_lookup(&fw_vfs, fw_vfs.root, at[k], &on), 0);
        CHECK_EQ(ramfs_init(&fw_xfs[k], &fw_mem, RAMFS_MAX_NODES), 0);
        ramfs_set_pages(&fw_xfs[k], &fw_source2, FW_POOL2);
        CHECK_EQ(mount_add(&fw_vfs.mounts, &fw_ops, &fw_xfs[k], &fw_xfs[k].root->vn, on), k + 1);
    }
}

/* A file of n bytes ('b'). */
static void fw_bigfile(const char *path, uint32_t n)
{
    static char text[16384];
    CHECK(n < sizeof(text));
    memset(text, 'b', n);
    text[n] = '\0';
    fw_file(path, text);
}

/* Files shows folder path (read, settled). */
static void fw_go(const char *path)
{
    fa_go(FILES_VIEW_FOLDER, path);
    fw_settle();
}

/* Files open (placed, settled) showing /home/user: fw_files_home only
 * reads its current folder again (F5). */
static void fw_home(void)
{
    fw_files_home();
    fw_go("/home/user");
}

/* The items of /home/user/x1 selected (all), cut, pasted into x2: a move
 * across filesystems (its undo record: from x1 to x2). */
static void fw_xmove_all(void)
{
    fw_go("/home/user/x1");
    fw_ctrl('a');
    fw_ctrl('x');
    fw_go("/home/user/x2");
    fw_paste();
}

/* Polls (one step each) until the copy back has bytes in it (at most k passes). */
static bool fw_poll_copying(int k)
{
    for (int i = 0; i < k; i++) {
        if (fa_job == FA_JOB_UNDO && fa_step == FA_ST_UCOPY && fa_m->walk.offset > 0)
            return true;
        files_app_poll(++fw_now);
    }
    return fa_job == FA_JOB_UNDO && fa_step == FA_ST_UCOPY && fa_m->walk.offset > 0;
}

/* S3-m18: the identity hook is connected as the kernel connects it
 * (fa_fs.ident, the RAM filesystem's node number, no generation asked;
 * a mounted filesystem's number), and the records use it. */
static void test_undo_ident_hook(void)
{
    struct undo_ident id;
    struct vnode *n = NULL;
    fw_xfs_mount();
    fw_undo_empty();
    CHECK(fa_fs.ident == fa_fs_ident);
    fw_file("/home/user/id18.txt", "");
    CHECK_EQ(vfs_lookup(&fw_vfs, fw_vfs.root, "/home/user/id18.txt", &n), 0);
    uint32_t g = fw_gen_calls;
    fa_fs.ident(0, "/home/user/id18.txt", &id);
    CHECK(n && id.kind == FILES_K_FILE && id.ino == n->ino && id.fs_id == 0 && id.gen == 0 && id.size == 0);
    CHECK_EQ(fw_gen_calls, g);          /* the RAM filesystem: no ext2 generation */
    fa_fs.ident(0, "/home/user/none18", &id);
    CHECK_EQ(id.kind, FILES_K_NONE);
    fw_file("/home/user/x1/id18x.txt", "");
    fa_fs.ident(0, "/home/user/x1/id18x.txt", &id);
    CHECK(id.kind == FILES_K_FILE && id.fs_id == 1);
    CHECK_EQ(vfs_unlink(&fw_vfs, fw_vfs.root, "/home/user/x1/id18x.txt"), 0);
    /* A rename's record holds the item's identity where it is now. */
    fw_home();
    CHECK(fw_select("id18.txt"));
    fw_rename_files("id18b.txt");
    const struct undo_rec *r = undo_rec_at(&fa_u->hist, undo_top(&fa_u->hist, UNDO_L_UNDO));
    CHECK(r && r->action == UNDO_A_RENAME && r->n == 1);
    CHECK_EQ(vfs_lookup(&fw_vfs, fw_vfs.root, "/home/user/id18b.txt", &n), 0);
    if (r && n)
        CHECK(undo_item_at(r, 0)->id.ino == n->ino && undo_item_at(r, 0)->id.kind == FILES_K_FILE);
    CHECK_EQ(vfs_unlink(&fw_vfs, fw_vfs.root, "/home/user/id18b.txt"), 0);
}

/* S3-m6: one action at a time: Ctrl+Z on the desktop while Files' question
 * waits, and while a copy runs (desktop and Files): refused, the reason
 * said, nothing undone, the lists unchanged; after the copy Ctrl+Z
 * undoes the action before it (a copy is not recorded). */
static void test_undo_busy(void)
{
    fw_undo_empty();
    fw_files_home();
    fw_file("/home/user/b6.txt", "");
    fw_home();
    CHECK(fw_select("b6.txt"));
    fw_rename_files("b6b.txt");
    CHECK_EQ(undo_count(&fa_u->hist, UNDO_L_UNDO), 1);
    CHECK(fw_select("b6b.txt"));
    fw_key(KEY_DELETE, 0, KEY_SHIFT);
    CHECK(fa_ask == FA_ASK_DELETE);
    CHECK(fw_desk_key(KEY_CHAR, 'z', KEY_CTRL));
    fw_refused(FW_ASKING);
    CHECK(fw_exists("/home/user/b6b.txt") && !fw_exists("/home/user/b6.txt"));
    CHECK_EQ(undo_count(&fa_u->hist, UNDO_L_UNDO), 1);
    fw_key(KEY_ENTER, 0, 0);            /* Cancel (focused) */
    CHECK(fa_ask == FA_ASK_NONE);
    fw_xfs_mount();
    fw_bigfile("/home/user/x1/c6.txt", 9000);
    fw_go("/home/user/x1");
    CHECK(fw_select("c6.txt"));
    fw_ctrl('c');
    fw_go("/home/user/x2");
    fw_ctrl('v');
    CHECK(fa_job == FA_JOB_PASTE);
    CHECK(fw_desk_key(KEY_CHAR, 'z', KEY_CTRL));
    fw_refused(FW_BUSY);
    fw_ctrl('z');
    CHECK(strcmp(fa_m->status, FW_BUSY) == 0);
    CHECK(fw_exists("/home/user/b6b.txt") && !fw_exists("/home/user/b6.txt"));
    CHECK_EQ(undo_count(&fa_u->hist, UNDO_L_UNDO), 1);
    fw_settle();
    CHECK(fw_exists("/home/user/x2/c6.txt") && fw_exists("/home/user/x1/c6.txt"));
    fw_ctrl('z');
    fw_settle();
    CHECK(fw_exists("/home/user/b6.txt") && !fw_exists("/home/user/b6b.txt"));
    CHECK(fw_exists("/home/user/x2/c6.txt"));   /* the copy stays */
    CHECK_EQ(vfs_unlink(&fw_vfs, fw_vfs.root, "/home/user/x1/c6.txt"), 0);
    CHECK_EQ(vfs_unlink(&fw_vfs, fw_vfs.root, "/home/user/x2/c6.txt"), 0);
    CHECK_EQ(vfs_unlink(&fw_vfs, fw_vfs.root, "/home/user/b6.txt"), 0);
}

/* S3-m7: /home read-only (Disk mode): the undo refused whole, said, the
 * lists unchanged (Files and the desktop). */
static void test_undo_readonly(void)
{
    fw_undo_empty();
    fw_dir("/home/user/w7");
    fw_file("/home/user/w7/r7.txt", "");
    fw_home();
    fw_go("/home/user/w7");
    CHECK(fw_select("r7.txt"));
    fw_rename_files("r7b.txt");
    fw_disk = fw_disk_ro = true;
    fw_ctrl('z');
    fw_settle();
    CHECK(fw_exists("/home/user/w7/r7b.txt") && !fw_exists("/home/user/w7/r7.txt"));
    CHECK(strcmp(fa_m->status, "Can't undo Rename: /home is read-only.") == 0 && fa_m->view.status_error);
    CHECK(fa_job == FA_JOB_NONE);
    CHECK(fw_desk_key(KEY_CHAR, 'z', KEY_CTRL));
    fw_refused("Can't undo Rename: /home is read-only.");
    CHECK_EQ(undo_count(&fa_u->hist, UNDO_L_UNDO), 1);
    CHECK_EQ(undo_count(&fa_u->hist, UNDO_L_REDO), 0);
    fw_disk = fw_disk_ro = false;
    fw_go("/home/user");
    CHECK_EQ(vfs_unlink(&fw_vfs, fw_vfs.root, "/home/user/w7/r7b.txt"), 0);
    CHECK_EQ(vfs_rmdir(&fw_vfs, fw_vfs.root, "/home/user/w7"), 0);
}

/* S3-m9: a rename field keeps Ctrl+Z and Ctrl+Y (nothing happens to any
 * file), Files' and the desktop's; Ctrl+Shift+Z does nothing. */
static void test_undo_in_field(void)
{
    fw_undo_empty();
    fw_dir("/home/user/w9");
    fw_file("/home/user/w9/f9.txt", "");
    fw_home();
    fw_go("/home/user/w9");
    CHECK(fw_select("f9.txt"));
    fw_rename_files("f9b.txt");
    CHECK(fw_select("f9b.txt"));
    fw_key(KEY_F2, 0, 0);
    CHECK(fa_m->view.renaming);
    fw_ctrl('z');
    fw_ctrl('y');
    CHECK(fa_m->view.renaming);
    CHECK(fw_exists("/home/user/w9/f9b.txt") && !fw_exists("/home/user/w9/f9.txt"));
    fw_key(KEY_ESC, 0, 0);
    CHECK(!fa_m->view.renaming);
    fw_key(KEY_CHAR, 'z', KEY_CTRL | KEY_SHIFT);
    fw_settle();
    CHECK(fw_exists("/home/user/w9/f9b.txt") && !fw_exists("/home/user/w9/f9.txt"));
    CHECK_EQ(undo_count(&fa_u->hist, UNDO_L_UNDO), 1);
    fw_file("/home/user/Desktop/f9d.txt", "");
    fa_desk_refresh();
    fw_desk_fresh();
    int32_t i = fw_desk_icon("f9d.txt");
    CHECK(i > 0);
    if (i <= 0)
        return;
    fw_desk_click(i);
    CHECK(fw_desk_key(KEY_F2, 0, 0) && fa_drenaming);
    CHECK(fw_desk_key(KEY_CHAR, 'z', KEY_CTRL) && fw_desk_key(KEY_CHAR, 'y', KEY_CTRL));
    CHECK(fa_drenaming);
    CHECK(fw_desk_key(KEY_ESC, 0, 0) && !fa_drenaming);
    fw_desk_settle();
    CHECK(fw_exists("/home/user/w9/f9b.txt") && !fw_exists("/home/user/w9/f9.txt"));
    CHECK_EQ(undo_count(&fa_u->hist, UNDO_L_UNDO), 1);
    CHECK_EQ(undo_count(&fa_u->hist, UNDO_L_REDO), 0);
    fw_go("/home/user");
    CHECK_EQ(vfs_unlink(&fw_vfs, fw_vfs.root, "/home/user/w9/f9b.txt"), 0);
    CHECK_EQ(vfs_rmdir(&fw_vfs, fw_vfs.root, "/home/user/w9"), 0);
    CHECK_EQ(vfs_unlink(&fw_vfs, fw_vfs.root, "/home/user/Desktop/f9d.txt"), 0);
    fa_desk_refresh();
    fw_desk_settle();
}

/* S3-m14: the copy back across filesystems fails (every write an I/O
 * error): the moved item untouched, no file under its name, no temporary
 * copy, the action still to undo, the stop said. */
static void test_undo_xfs_copy_fails(void)
{
    char buf[32];
    fw_xfs_mount();
    fw_undo_empty();
    fw_files_home();
    fw_file("/home/user/x1/m14.txt", "fourteen\n");
    fw_xmove_all();
    CHECK(fw_exists("/home/user/x2/m14.txt") && !fw_exists("/home/user/x1/m14.txt"));
    CHECK_EQ(undo_count(&fa_u->hist, UNDO_L_UNDO), 1);
    fw_weio = true;
    fw_ctrl('z');
    fw_settle();
    fw_weio = false;
    CHECK(fw_cat("/home/user/x2/m14.txt", buf, sizeof(buf)) == 9 && strcmp(buf, "fourteen\n") == 0);
    CHECK(!fw_exists("/home/user/x1/m14.txt") && !fw_exists("/home/user/x1/.madire-undo-1"));
    CHECK_EQ(undo_count(&fa_u->hist, UNDO_L_UNDO), 1);
    CHECK(fa_ask == FA_ASK_MESSAGE && strncmp(fa_m->ask1, "Undo stopped after 0 of 1 items: ", 33) == 0);
    CHECK(strcmp(fa_m->ask2, "The other items were not touched; Ctrl+Z tries them again.") == 0);
    if (fa_ask == FA_ASK_MESSAGE)       /* Enter only on the message (else it would open the selection) */
        fw_key(KEY_ENTER, 0, 0);
    CHECK(fa_ask == FA_ASK_NONE && fa_m->view.mode == UI_FILES_LIST);
    /* Writes work again: Ctrl+Z moves it back. */
    fw_ctrl('z');
    fw_settle();
    CHECK(fw_cat("/home/user/x1/m14.txt", buf, sizeof(buf)) == 9 && !fw_exists("/home/user/x2/m14.txt"));
    CHECK(!fw_exists("/home/user/x1/.madire-undo-1"));
    CHECK_EQ(undo_count(&fa_u->hist, UNDO_L_REDO), 1);
    CHECK(vfs_unlink(&fw_vfs, fw_vfs.root, "/home/user/x1/m14.txt") == 0);
}

/* S3-m15: the moved item is replaced while it is copied back (another
 * file of the same size under its name: the copy's size matches, only
 * the item's identity tells): the copy back removed, the new file left
 * as it is, skipped; W4. */
static void test_undo_xfs_changed(void)
{
    static char other[9001];
    char head[4];
    fw_undo_empty();
    fw_files_home();
    fw_bigfile("/home/user/x1/m15.txt", 9000);
    fw_xmove_all();
    CHECK(fw_exists("/home/user/x2/m15.txt"));
    fw_ctrl('z');
    CHECK(fw_poll_copying(40));
    CHECK_EQ(vfs_unlink(&fw_vfs, fw_vfs.root, "/home/user/x2/m15.txt"), 0);
    memset(other, 'c', 9000);
    other[9000] = '\0';
    fw_file("/home/user/x2/m15.txt", other);
    fw_settle();
    CHECK_EQ(fw_size("/home/user/x2/m15.txt"), 9000);
    CHECK(fw_cat("/home/user/x2/m15.txt", head, sizeof(head)) == 3 && head[0] == 'c');
    CHECK(!fw_exists("/home/user/x1/m15.txt") && !fw_exists("/home/user/x1/.madire-undo-1"));
    CHECK_EQ(undo_count(&fa_u->hist, UNDO_L_UNDO), 0);  /* its one item skipped: the record gone */
    CHECK(fa_ask == FA_ASK_MESSAGE && strcmp(fa_m->ask1, "Can't undo Move: every item was changed or removed since.") == 0);
    CHECK(strcmp(fa_m->ask2, "Left as they are (changed or removed since): 'm15.txt'.") == 0);
    CHECK(strcmp(fa_m->ask3, "The full list is in the system log: type dmesg in the Console.") == 0);
    fw_key(KEY_ESC, 0, 0);
    CHECK(fa_ask == FA_ASK_NONE);
    CHECK(vfs_unlink(&fw_vfs, fw_vfs.root, "/home/user/x2/m15.txt") == 0);
}

/* Writes len bytes of c over the start of the file at path, in place
 * (same node, same size, the same second: fw_clock never moves). */
static void fw_overwrite(const char *path, char c, uint32_t len)
{
    static char buf[16384];
    struct vnode *n = NULL;
    CHECK(len <= sizeof(buf));
    memset(buf, c, len);
    CHECK_EQ(vfs_lookup(&fw_vfs, fw_vfs.root, path, &n), 0);
    CHECK(n != NULL);
    if (n)
        CHECK_EQ(vfs_write(&fw_vfs, n, 0, buf, len), (int64_t)len);
}

/* S3-m21 (the owner's must-fix, 2026-12-14): during the copy back across
 * filesystems the moved item is written in place, the same size within
 * the same second (its identity unchanged): the item is skipped, its
 * temporary copy removed, the moved item untouched (its new bytes kept),
 * the log's reason "changed during the undo". Then the same for a file
 * inside a moved folder. */
static void test_undo_xfs_same_size(void)
{
    char head[4];
    fw_undo_empty();
    fw_files_home();
    fw_bigfile("/home/user/x1/m21.txt", 9000);
    fw_xmove_all();
    CHECK(fw_exists("/home/user/x2/m21.txt"));
    fw_klog_clear();
    fw_ctrl('z');
    CHECK(fw_poll_copying(40));
    fw_overwrite("/home/user/x2/m21.txt", 'c', 9000);
    fw_settle();
    CHECK_EQ(fw_size("/home/user/x2/m21.txt"), 9000);
    CHECK(fw_cat("/home/user/x2/m21.txt", head, sizeof(head)) == 3 && head[0] == 'c' && head[2] == 'c');
    CHECK(!fw_exists("/home/user/x1/m21.txt") && !fw_exists("/home/user/x1/.madire-undo-1"));
    CHECK(fw_klog_has("changed during the undo"));
    CHECK_EQ(undo_count(&fa_u->hist, UNDO_L_UNDO), 0);
    CHECK(fa_ask == FA_ASK_MESSAGE);
    if (fa_ask == FA_ASK_MESSAGE)
        fw_key(KEY_ESC, 0, 0);
    CHECK(vfs_unlink(&fw_vfs, fw_vfs.root, "/home/user/x2/m21.txt") == 0);

    /* A folder: a file in it written in place while the folder is copied. */
    fw_undo_empty();
    fw_dir("/home/user/x1/Box21");
    fw_bigfile("/home/user/x1/Box21/in.txt", 9000);
    fw_xmove_all();
    CHECK(fw_exists("/home/user/x2/Box21/in.txt"));
    fw_klog_clear();
    fw_ctrl('z');
    CHECK(fw_poll_copying(40));
    fw_overwrite("/home/user/x2/Box21/in.txt", 'd', 9000);
    fw_settle();
    CHECK_EQ(fw_size("/home/user/x2/Box21/in.txt"), 9000);
    CHECK(fw_cat("/home/user/x2/Box21/in.txt", head, sizeof(head)) == 3 && head[0] == 'd');
    CHECK(!fw_exists("/home/user/x1/Box21") && !fw_exists("/home/user/x1/.madire-undo-1"));
    CHECK(fw_klog_has("changed during the undo"));
    if (fa_ask == FA_ASK_MESSAGE)
        fw_key(KEY_ESC, 0, 0);
    CHECK(vfs_unlink(&fw_vfs, fw_vfs.root, "/home/user/x2/Box21/in.txt") == 0);
    CHECK(vfs_rmdir(&fw_vfs, fw_vfs.root, "/home/user/x2/Box21") == 0);
}

/* S3-m12 and S3-m19: Files closed while its undo copies the second item
 * back: the first stays undone (in the redo list), the second stays to
 * undo (Q3); NOTHING under the second's name (never written there before
 * its copy is checked), the moved item intact, no temporary copy; Ctrl+Z
 * then moves it back. */
static void test_undo_xfs_stopped(void)
{
    fw_undo_empty();
    fw_files_home();
    fw_file("/home/user/x1/s1.txt", "one\n");
    fw_bigfile("/home/user/x1/s2.txt", 9000);
    fw_xmove_all();
    CHECK(fw_exists("/home/user/x2/s1.txt") && fw_exists("/home/user/x2/s2.txt"));
    const struct undo_rec *r = undo_rec_at(&fa_u->hist, undo_top(&fa_u->hist, UNDO_L_UNDO));
    CHECK(r && r->n == 2);
    fw_ctrl('z');
    bool second = false;
    for (int i = 0; i < 80 && !second; i++) {
        files_app_poll(++fw_now);
        second = fa_job == FA_JOB_UNDO && fa_step == FA_ST_UCOPY && fa_m->walk.offset > 0 && fa_jnext == 1;
    }
    CHECK(second);
    fw_files_win.open = false;          /* as desktop.c: the window manager closed it */
    files_app_closed(&fw_files_win);
    CHECK(fa_job == FA_JOB_NONE);
    CHECK(fw_exists("/home/user/x1/s1.txt") && !fw_exists("/home/user/x2/s1.txt"));
    CHECK(!fw_exists("/home/user/x1/s2.txt"));  /* S3-m19 */
    CHECK_EQ(fw_size("/home/user/x2/s2.txt"), 9000);
    CHECK(!fw_exists("/home/user/x1/.madire-undo-1"));
    CHECK_EQ(undo_count(&fa_u->hist, UNDO_L_UNDO), 1);
    CHECK_EQ(undo_count(&fa_u->hist, UNDO_L_REDO), 1);
    r = undo_rec_at(&fa_u->hist, undo_top(&fa_u->hist, UNDO_L_UNDO));
    CHECK(r && r->n == 1);
    const struct undo_rec *rd = undo_rec_at(&fa_u->hist, undo_top(&fa_u->hist, UNDO_L_REDO));
    CHECK(rd && rd->n == 1);
    files_app_open();
    fw_settle();
    fw_ctrl('z');
    fw_settle();
    CHECK(fw_size("/home/user/x1/s2.txt") == 9000 && !fw_exists("/home/user/x2/s2.txt"));
    CHECK(vfs_unlink(&fw_vfs, fw_vfs.root, "/home/user/x1/s1.txt") == 0);
    CHECK(vfs_unlink(&fw_vfs, fw_vfs.root, "/home/user/x1/s2.txt") == 0);
}

/* S3-m17: Move to Trash undone after its folder was removed: skipped, the
 * folder never made again (Restore makes parents; undo never), the item
 * left in the Trash. */
static void test_undo_trash_no_parents(void)
{
    /* The first filesystem's 64 pages (128 since 1.6a D1) were all in use
     * by now (the earlier cases' 20,480-byte copies): two of those copies
     * removed. */
    static const char *const big[] = { "/home/user/Desktop/big17 2.bin", "/home/user/Desktop/Box17/big17.bin" };
    for (int k = 0; k < 2; k++)
        if (fw_exists(big[k]))
            CHECK_EQ(vfs_unlink(&fw_vfs, fw_vfs.root, big[k]), 0);
    CHECK(fw_fs.data_pages + 8 <= FW_POOL);
    fa_desk_refresh();
    fw_desk_settle();
    fw_undo_empty();
    fw_dir("/home/user/tp17");
    fw_file("/home/user/tp17/t17.txt", "");
    fw_files_home();
    fw_go("/home/user/tp17");
    CHECK(fw_select("t17.txt"));
    fw_key(KEY_DELETE, 0, 0);
    fw_settle();
    CHECK(!fw_exists("/home/user/tp17/t17.txt") && fw_exists(TRASH_DIR "/files/t17.txt"));
    CHECK_EQ(undo_count(&fa_u->hist, UNDO_L_UNDO), 1);
    fw_go("/home/user");
    CHECK_EQ(vfs_rmdir(&fw_vfs, fw_vfs.root, "/home/user/tp17"), 0);
    fw_ctrl('z');
    fw_settle();
    CHECK(!fw_exists("/home/user/tp17"));
    CHECK(fw_exists(TRASH_DIR "/files/t17.txt") && fw_exists(TRASH_DIR "/info/t17.txt.trashinfo"));
    CHECK(fa_ask == FA_ASK_MESSAGE &&
          strcmp(fa_m->ask1, "Can't undo Move to Trash: every item was changed or removed since.") == 0);
    if (fa_ask == FA_ASK_MESSAGE)
        fw_key(KEY_ENTER, 0, 0);
    CHECK_EQ(undo_count(&fa_u->hist, UNDO_L_UNDO), 0);
}

/* S3-m16 (Files' side): Move to Trash's undo reads the item's info file
 * and needs its Path= to be the original place: two items trashed as one
 * action, one info file's Path= changed (to a path of the same length):
 * that item left in the Trash, the other back. */
static void test_undo_trash_path(void)
{
    char buf[16];
    fw_undo_empty();
    fw_dir("/home/user/tq16");
    fw_file("/home/user/tq16/p16a.txt", "a");
    fw_file("/home/user/tq16/p16b.txt", "b");
    fw_home();
    fw_go("/home/user/tq16");
    fw_ctrl('a');
    CHECK_EQ(fa_nsel(), 2);
    fw_key(KEY_DELETE, 0, 0);
    fw_settle();
    CHECK(fw_exists(TRASH_DIR "/files/p16a.txt") && fw_exists(TRASH_DIR "/files/p16b.txt"));
    const struct undo_rec *r = undo_rec_at(&fa_u->hist, undo_top(&fa_u->hist, UNDO_L_UNDO));
    CHECK(r && r->action == UNDO_A_TRASH && r->n == 2);
    CHECK_EQ(vfs_unlink(&fw_vfs, fw_vfs.root, TRASH_DIR "/info/p16a.txt.trashinfo"), 0);
    fw_file(TRASH_DIR "/info/p16a.txt.trashinfo",
            "[Trash Info]\nPath=/home/user/tq16/zz16.txt\nDeletionDate=2026-12-13T10:00:00\n");
    fw_ctrl('z');
    fw_settle();
    CHECK(fw_cat("/home/user/tq16/p16b.txt", buf, sizeof(buf)) == 1 && !fw_exists(TRASH_DIR "/files/p16b.txt"));
    CHECK(!fw_exists(TRASH_DIR "/info/p16b.txt.trashinfo"));
    CHECK(!fw_exists("/home/user/tq16/p16a.txt") && !fw_exists("/home/user/tq16/zz16.txt"));
    CHECK(fw_exists(TRASH_DIR "/files/p16a.txt") && fw_exists(TRASH_DIR "/info/p16a.txt.trashinfo"));
    CHECK(fa_ask == FA_ASK_MESSAGE && strstr(fa_m->ask2, "'p16a.txt'") != 0);
    if (fa_ask == FA_ASK_MESSAGE)
        fw_key(KEY_ENTER, 0, 0);
    CHECK(fa_ask == FA_ASK_NONE);
    CHECK_EQ(undo_count(&fa_u->hist, UNDO_L_UNDO), 0);
    CHECK_EQ(undo_count(&fa_u->hist, UNDO_L_REDO), 1);
}

/* Polls (one step each) until the paste's walk is copying a file whose
 * first chunk is not done yet (the name not made yet); false if not seen. */
static bool fw_poll_copy_unmade(int k)
{
    for (int i = 0; i < k; i++) {
        if (fa_job == FA_JOB_PASTE && fa_step == FA_ST_WALK && fa_m->walk.copying && !fa_m->walk.made)
            return true;
        files_app_poll(++fw_now);
    }
    return false;
}

/* The owner's decision A (S3-m20, Files' side): another program makes the
 * name a paste's copy is about to make (after the name was chosen, before
 * the copy's first chunk): that file is left as it is, the item skipped
 * and said, the next item copied; and Files closed at that moment removes
 * nothing that is not its own (fa_job_clean). */
static void test_paste_name_taken_meanwhile(void)
{
    char buf[16];
    fw_xfs_mount();
    fw_undo_empty();
    fw_file("/home/user/x1/q1.txt", "one\n");
    fw_file("/home/user/x1/q2.txt", "two\n");
    fw_home();
    fw_go("/home/user/x1");
    fw_ctrl('a');
    CHECK_EQ(fa_nsel(), 2);
    fw_ctrl('c');
    fw_go("/home/user/x2");
    fw_ctrl('v');
    CHECK(fw_poll_copy_unmade(20));
    CHECK(strcmp(fa_m->walk.dst, "/home/user/x2/q1.txt") == 0);
    fw_file("/home/user/x2/q1.txt", "other\n");             /* the other program's file */
    fw_settle();
    CHECK(fw_cat("/home/user/x2/q1.txt", buf, sizeof(buf)) == 6 && strcmp(buf, "other\n") == 0);
    CHECK(fw_cat("/home/user/x2/q2.txt", buf, sizeof(buf)) == 4 && strcmp(buf, "two\n") == 0);
    CHECK(fw_exists("/home/user/x1/q1.txt") && fw_exists("/home/user/x1/q2.txt"));
    CHECK(strcmp(fa_m->status, "1 item skipped: an item with the same name appeared during the copy.") == 0);
    CHECK(fa_m->view.status_error);
    CHECK_EQ(vfs_unlink(&fw_vfs, fw_vfs.root, "/home/user/x2/q1.txt"), 0);
    CHECK_EQ(vfs_unlink(&fw_vfs, fw_vfs.root, "/home/user/x2/q2.txt"), 0);
    /* Files closed while the walk is about to make q1.txt, which another
     * program has just made: it stays. */
    fw_go("/home/user/x1");
    CHECK(fw_select("q1.txt"));
    fw_ctrl('c');
    fw_go("/home/user/x2");
    fw_ctrl('v');
    CHECK(fw_poll_copy_unmade(20));
    fw_file("/home/user/x2/q1.txt", "other\n");
    fw_files_win.open = false;
    files_app_closed(&fw_files_win);
    CHECK(fa_job == FA_JOB_NONE);
    CHECK(fw_cat("/home/user/x2/q1.txt", buf, sizeof(buf)) == 6 && strcmp(buf, "other\n") == 0);
    files_app_open();
    fw_settle();
    CHECK_EQ(vfs_unlink(&fw_vfs, fw_vfs.root, "/home/user/x2/q1.txt"), 0);
    CHECK_EQ(vfs_unlink(&fw_vfs, fw_vfs.root, "/home/user/x1/q1.txt"), 0);
    CHECK_EQ(vfs_unlink(&fw_vfs, fw_vfs.root, "/home/user/x1/q2.txt"), 0);
}

/* The owner's decision A in the copy back: another program makes the
 * temporary name just before the copy's first chunk: that file left as it
 * is, nothing under the original name, the moved item intact, the item
 * skipped (W4), its record dropped. */
static void test_undo_xfs_tmp_taken(void)
{
    char buf[16];
    fw_undo_empty();
    fw_file("/home/user/x1/t20.txt", "twenty\n");
    fw_home();
    fw_xmove_all();
    CHECK(fw_exists("/home/user/x2/t20.txt") && !fw_exists("/home/user/x1/t20.txt"));
    fw_ctrl('z');
    bool seen = false;
    for (int i = 0; i < 20 && !seen; i++) {
        seen = fa_job == FA_JOB_UNDO && fa_step == FA_ST_UCOPY && fa_m->walk.copying && !fa_m->walk.made;
        if (!seen)
            files_app_poll(++fw_now);
    }
    CHECK(seen);
    CHECK(strcmp(fa_u->tmp, "/home/user/x1/.madire-undo-1") == 0);
    fw_file("/home/user/x1/.madire-undo-1", "other\n");
    fw_settle();
    CHECK(fw_cat("/home/user/x1/.madire-undo-1", buf, sizeof(buf)) == 6 && strcmp(buf, "other\n") == 0);
    CHECK(!fw_exists("/home/user/x1/t20.txt"));
    CHECK(fw_cat("/home/user/x2/t20.txt", buf, sizeof(buf)) == 7 && strcmp(buf, "twenty\n") == 0);
    CHECK(fa_ask == FA_ASK_MESSAGE && strcmp(fa_m->ask1, "Can't undo Move: every item was changed or removed since.") == 0);
    if (fa_ask == FA_ASK_MESSAGE)
        fw_key(KEY_ENTER, 0, 0);
    CHECK_EQ(undo_count(&fa_u->hist, UNDO_L_UNDO), 0);
    CHECK_EQ(vfs_unlink(&fw_vfs, fw_vfs.root, "/home/user/x1/.madire-undo-1"), 0);
    CHECK_EQ(vfs_unlink(&fw_vfs, fw_vfs.root, "/home/user/x2/t20.txt"), 0);
}

/* The filesystem number of the node at path (UINT16_MAX if none). */
static uint16_t fw_fs_of(const char *path)
{
    struct vnode *n = NULL;
    if (vfs_lookup(&fw_vfs, fw_vfs.root, path, &n) != 0 || !n)
        return UINT16_MAX;
    return n->fs_id;
}

/* The owner's decision 2 (17 Dec 2026): the copy back's own steps never
 * change the count it compares. A folder with a subfolder, a 9,000-byte
 * file (several chunks) and a small one, moved from x1 to x2, then undone
 * and redone with no other writer: at every step of each copy back the
 * moved item's filesystem keeps the count read when the copy began, while
 * the filesystem the copy writes counts its writes (the counter is live);
 * both succeed (nothing skipped, "changed during the undo" never logged). */
static void test_undo_xfs_quiet(void)
{
    static const char *const box[2] = { "/home/user/x1/Quiet Box", "/home/user/x2/Quiet Box" };
    char head[4];
    fw_undo_empty();
    fw_files_home();
    fw_dir(box[0]);
    fw_dir("/home/user/x1/Quiet Box/In Side");
    fw_bigfile("/home/user/x1/Quiet Box/In Side/q.txt", 9000);
    fw_file("/home/user/x1/Quiet Box/top.txt", "top\n");
    fw_xmove_all();
    CHECK(fw_exists("/home/user/x2/Quiet Box/In Side/q.txt") && !fw_exists(box[0]));
    CHECK(fw_fs_of("/home/user/x1") != fw_fs_of(box[1]) && fw_fs_of(box[1]) != UINT16_MAX);
    for (int pass = 0; pass < 2; pass++) {
        bool redo = pass == 1;
        uint16_t item_fs = fw_fs_of(box[redo ? 0 : 1]);
        uint16_t copy_fs = fw_fs_of(redo ? "/home/user/x2" : "/home/user/x1");
        CHECK(item_fs != UINT16_MAX && copy_fs != UINT16_MAX && item_fs != copy_fs);
        uint64_t copy0 = vfs_changes(&fw_vfs, copy_fs), item0 = 0;
        uint32_t steps = 0;
        bool began = false, quiet = true, udel = false;
        fw_klog_clear();
        fw_ctrl(redo ? 'y' : 'z');
        for (int i = 0; i < 2000 && fa_job == FA_JOB_UNDO; i++) {
            if (fa_step == FA_ST_UDEL && !udel) {
                /* F1 (S3-m23): the moved item deleted under a hidden name only. */
                udel = true;
                CHECK(!fw_exists(box[redo ? 0 : 1]));
                CHECK(fw_exists(redo ? "/home/user/x1/.madire-undo-del-1" : "/home/user/x2/.madire-undo-del-1"));
            }
            if (fa_step == FA_ST_UCOPY) {
                if (!began) {
                    began = true;
                    item0 = vfs_changes(&fw_vfs, item_fs);
                    CHECK(fa_u->changes == item0);      /* the count read when the copy began */
                }
                quiet = quiet && vfs_changes(&fw_vfs, item_fs) == item0;
                steps++;
            }
            files_app_poll(++fw_now);
        }
        CHECK(fa_job == FA_JOB_NONE);
        fw_settle();                    /* Files reads its folder again (keys wait for it) */
        CHECK(began && quiet && steps > 3 && udel);
        CHECK(vfs_changes(&fw_vfs, copy_fs) > copy0);   /* the copy's own writes: on the other filesystem */
        CHECK(fw_klog_has(redo ? "Files: redo: Move of 1 items: 1 redone, 0 skipped"
                               : "Files: undo: Move of 1 items: 1 undone, 0 skipped"));
        CHECK(!fw_klog_has("changed during the undo"));
        CHECK(!fw_klog_has("stopped deleting") && !fw_klog_has("kept as"));    /* F1 (a): its own deletes never stop it */
        CHECK(fa_ask == FA_ASK_NONE);
        const char *at = box[redo ? 1 : 0], *gone = box[redo ? 0 : 1];
        char in[64], top[64];
        snprintf(in, sizeof(in), "%s/In Side/q.txt", at);
        snprintf(top, sizeof(top), "%s/top.txt", at);
        CHECK_EQ(fw_size(in), 9000);
        CHECK(fw_cat(in, head, sizeof(head)) == 3 && head[0] == 'b');
        CHECK(fw_cat(top, head, sizeof(head)) == 3 && head[0] == 't');
        CHECK(!fw_exists(gone));
        CHECK(!fw_exists("/home/user/x1/.madire-undo-1") && !fw_exists("/home/user/x2/.madire-undo-1"));
        CHECK(!fw_exists("/home/user/x1/.madire-undo-del-1") && !fw_exists("/home/user/x2/.madire-undo-del-1"));
    }
    CHECK_EQ(vfs_unlink(&fw_vfs, fw_vfs.root, "/home/user/x2/Quiet Box/In Side/q.txt"), 0);
    CHECK_EQ(vfs_rmdir(&fw_vfs, fw_vfs.root, "/home/user/x2/Quiet Box/In Side"), 0);
    CHECK_EQ(vfs_unlink(&fw_vfs, fw_vfs.root, "/home/user/x2/Quiet Box/top.txt"), 0);
    CHECK_EQ(vfs_rmdir(&fw_vfs, fw_vfs.root, box[1]), 0);
}

/* ---- F1 and F2 (the owner's decisions of 2026-12-17, written first and
 * run on the kernel before the fix, where they lose the new bytes) ---- */

static int fw_fk_at, fw_fk_n;           /* the hold the write comes at; holds counted */
static bool fw_fk_wrote, fw_fk_udel;    /* written; count the delete's holds only */
static int fw_fk_writes, fw_fk_stops;   /* R6: the cases where the write came, where the delete stopped */
static const char *fw_fk_top, *fw_fk_rest;  /* the moved item's name in x2; the file below it ("" itself) */

/* The holds after the copy back ended: the end's checks and renames, then
 * the moved item's delete (fw_fk_udel: the delete's only). */
static bool fw_fk_armed(void)
{
    if (!fa_m || fa_job != FA_JOB_UNDO)
        return false;
    if (fa_step == FA_ST_UDEL)
        return true;
    return !fw_fk_udel && fa_step == FA_ST_UCOPY && fa_m->walk.finished && fa_m->walk.op == FILES_WALK_COPY;
}

/* Another program (the Console, its file open) writes 'c' over the start
 * of the moved item's file at the fw_fk_at-th hold: by the file itself,
 * wherever its name is now (its own, or the undo's hidden one). */
static void fw_fk_hook(void)
{
    static char cs[64];
    char p[320];
    if (!fw_fk_armed() || fw_fk_wrote || ++fw_fk_n != fw_fk_at)
        return;
    memset(cs, 'c', sizeof(cs));
    for (int i = 0; i < 2 && !fw_fk_wrote; i++) {
        struct vnode *n = NULL;
        snprintf(p, sizeof(p), "/home/user/x2/%s%s", i ? ".madire-undo-del-1" : fw_fk_top, fw_fk_rest);
        if (vfs_lookup(&fw_vfs, fw_vfs.root, p, &n) == 0 && n && n->type == VNODE_FILE)
            fw_fk_wrote = vfs_write(&fw_vfs, n, 0, cs, sizeof(cs)) == (int64_t)sizeof(cs);
    }
}

/* The file at x2/<top><rest> or x2/<top> (kept by undo[ k])<rest> starts
 * with 'c' (the new bytes kept). */
static bool fw_fk_kept(const char *kept)
{
    char p[640], head[4];
    snprintf(p, sizeof(p), "/home/user/x2/%s%s", fw_fk_top, fw_fk_rest);
    if (fw_cat(p, head, sizeof(head)) == 3 && head[0] == 'c')
        return true;
    snprintf(p, sizeof(p), "/home/user/x2/%s%s", kept, fw_fk_rest);
    return fw_cat(p, head, sizeof(head)) == 3 && head[0] == 'c';
}

/* Removes what a case may leave below root (a file, or the box). */
static void fw_fk_rm(const char *root, bool box)
{
    char p[320];
    if (!box) {
        (void)vfs_unlink(&fw_vfs, fw_vfs.root, root);
        return;
    }
    snprintf(p, sizeof(p), "%s/In/q.txt", root);
    (void)vfs_unlink(&fw_vfs, fw_vfs.root, p);
    snprintf(p, sizeof(p), "%s/In", root);
    (void)vfs_rmdir(&fw_vfs, fw_vfs.root, p);
    snprintf(p, sizeof(p), "%s/top.txt", root);
    (void)vfs_unlink(&fw_vfs, fw_vfs.root, p);
    (void)vfs_rmdir(&fw_vfs, fw_vfs.root, root);
}

static void fw_fk_clean(bool box)
{
    char p[320];
    static const char *const rel[5] = { "", " (kept by undo)", " (kept by undo 2)", " (partial copy by undo)",
                                        " (partial copy by undo 2)" };
    for (int i = 0; i < 5; i++) {
        snprintf(p, sizeof(p), "/home/user/x1/%s%s", fw_fk_top, rel[i]);
        fw_fk_rm(p, box);
        snprintf(p, sizeof(p), "/home/user/x2/%s%s", fw_fk_top, rel[i]);
        fw_fk_rm(p, box);
    }
    fw_fk_rm("/home/user/x2/.madire-undo-del-1", box);
    fw_fk_rm("/home/user/x1/.madire-undo-1", box);
}

/* One case: the item made in x1, moved to x2, undone with the write at
 * hold `at`; true if the write came and its bytes were lost. */
static bool fw_fk_case(bool box, int at, bool udel)
{
    char p[320];
    fw_undo_empty();
    fw_files_home();
    snprintf(p, sizeof(p), "/home/user/x1/%s", fw_fk_top);
    if (box) {
        fw_dir(p);
        snprintf(p, sizeof(p), "/home/user/x1/%s/In", fw_fk_top);
        fw_dir(p);
        snprintf(p, sizeof(p), "/home/user/x1/%s/In/q.txt", fw_fk_top);
        fw_bigfile(p, 9000);
        snprintf(p, sizeof(p), "/home/user/x1/%s/top.txt", fw_fk_top);
        fw_file(p, "top");
    } else {
        fw_bigfile(p, 9000);
    }
    fw_xmove_all();
    fw_klog_clear();
    fw_fk_at = at;
    fw_fk_n = 0;
    fw_fk_wrote = false;
    fw_fk_udel = udel;
    fw_hold_hook = fw_fk_hook;
    fw_ctrl('z');
    for (int i = 0; i < 4000 && fa_job == FA_JOB_UNDO; i++)
        files_app_poll(++fw_now);
    fw_hold_hook = NULL;
    CHECK(fa_job == FA_JOB_NONE);
    fw_settle();
    snprintf(p, sizeof(p), "%s (partial copy by undo)", fw_fk_top);
    bool lost = fw_fk_wrote && !fw_fk_kept(p);
    fw_fk_writes += fw_fk_wrote;
    CHECK(!fw_exists("/home/user/x2/.madire-undo-del-1") && !fw_exists("/home/user/x1/.madire-undo-1"));
    if (fw_fk_wrote && !fw_exists("/home/user/x2/w.txt") && !fw_exists("/home/user/x2/Wbox")) {
        /* Stopped deleting: L13 names the copy kept (a changed copy: "partial
         * copy by undo"); the message says where and which kind. */
        fw_fk_stops++;
        snprintf(p, sizeof(p), "Files: undo: stopped deleting '%s': it changed (", fw_fk_top);
        CHECK(fw_klog_has(p));
        snprintf(p, sizeof(p), "the old copy is kept as '/home/user/x2/%s (partial copy by undo)'", fw_fk_top);
        CHECK(fw_klog_has(p));
        CHECK(fa_ask == FA_ASK_MESSAGE);
        snprintf(p, sizeof(p), "Undid Move: '%s', but a partial copy was kept.", fw_fk_top);
        CHECK(fa_ask == FA_ASK_MESSAGE && strcmp(fa_m->ask1, p) == 0);
        snprintf(p, sizeof(p), "A partial copy is kept as '%s (partial copy by undo)' in /home/user/x2.", fw_fk_top);
        CHECK(fa_ask == FA_ASK_MESSAGE && strcmp(fa_m->ask2, p) == 0);
        CHECK(fa_ask == FA_ASK_MESSAGE && strcmp(fa_m->ask3, "It changed during the undo, so it was not deleted.") == 0);
    }
    if (fa_ask == FA_ASK_MESSAGE)
        fw_key(KEY_ESC, 0, 0);
    if (lost)
        printf("  F1: %s: the write at hold %d was lost\n", fw_fk_top, at);
    fw_fk_clean(box);
    return lost;
}

/* F1 (S3-m22, S3-m24): another program writes into the moved item at each
 * hold in turn after its copy back ended (between the end's check and the
 * rename, and during the moved item's delete): its new bytes are never
 * lost (left in place before the check; else the delete stops and the old
 * copy is kept under a visible name). A file, then a folder. */
static void test_undo_xfs_foreign(void)
{
    int lost = 0;
    fw_fk_top = "w.txt";
    fw_fk_rest = "";
    fw_fk_writes = fw_fk_stops = 0;
    for (int at = 1; at <= 12; at++)
        lost += fw_fk_case(false, at, false);
    CHECK(fw_fk_writes >= 3 && fw_fk_stops >= 1);   /* R6: not vacuous */
    fw_fk_top = "Wbox";
    fw_fk_rest = "/In/q.txt";
    fw_fk_writes = fw_fk_stops = 0;
    for (int at = 1; at <= 24; at++)
        lost += fw_fk_case(true, at, false);
    CHECK(fw_fk_writes >= 6 && fw_fk_stops >= 3);
    CHECK_EQ(lost, 0);
}

/* F1 (S3-m25): the visible name is never over another item: with
 * "w.txt (partial copy by undo)" taken, the changed old copy is kept as
 * "w.txt (partial copy by undo 2)", the other left as it is. */
static void test_undo_xfs_kept_taken(void)
{
    char head[8];
    fw_fk_top = "w.txt";
    fw_fk_rest = "";
    fw_file("/home/user/x2/w.txt (partial copy by undo)", "old");
    fw_undo_empty();
    fw_files_home();
    fw_bigfile("/home/user/x1/w.txt", 9000);
    fw_xmove_all();
    CHECK(fw_exists("/home/user/x2/w.txt"));
    fw_klog_clear();
    fw_fk_at = 2;                       /* the delete's second hold: after it began */
    fw_fk_n = 0;
    fw_fk_wrote = false;
    fw_fk_udel = true;
    fw_hold_hook = fw_fk_hook;
    fw_ctrl('z');
    for (int i = 0; i < 4000 && fa_job == FA_JOB_UNDO; i++)
        files_app_poll(++fw_now);
    fw_hold_hook = NULL;
    fw_settle();
    CHECK(fw_fk_wrote);
    CHECK(fw_cat("/home/user/x2/w.txt (partial copy by undo)", head, sizeof(head)) == 3 && strcmp(head, "old") == 0);
    CHECK(fw_cat("/home/user/x2/w.txt (partial copy by undo 2)", head, 4) == 3 && head[0] == 'c');
    CHECK(fw_cat("/home/user/x1/w.txt", head, 4) == 3 && head[0] == 'b');     /* the item is back */
    CHECK(fw_klog_has("the old copy is kept as '/home/user/x2/w.txt (partial copy by undo 2)'"));
    CHECK(fa_ask == FA_ASK_MESSAGE && strstr(fa_m->ask2, "w.txt (partial copy by undo 2)") != NULL);
    if (fa_ask == FA_ASK_MESSAGE)
        fw_key(KEY_ESC, 0, 0);
    CHECK(vfs_unlink(&fw_vfs, fw_vfs.root, "/home/user/x2/w.txt (partial copy by undo)") == 0);
    fw_fk_clean(false);
}

/* F2 (S3-m27): another program puts a file into the undo's temporary copy
 * while it is made, then the item changes (the undo skips it): the
 * temporary copy is not deleted (the other file in it kept), but given a
 * visible name, "(partial copy by undo)" (R3), and the message says where. */
static void test_undo_xfs_tmp_foreign(void)
{
    char head[8];
    fw_undo_empty();
    fw_files_home();
    fw_dir("/home/user/x1/Fbox");
    fw_bigfile("/home/user/x1/Fbox/in.txt", 9000);
    fw_xmove_all();
    CHECK(fw_exists("/home/user/x2/Fbox/in.txt"));
    fw_klog_clear();
    fw_ctrl('z');
    CHECK(fw_poll_copying(40));
    CHECK(fw_exists("/home/user/x1/.madire-undo-1"));
    fw_file("/home/user/x1/.madire-undo-1/mine.txt", "mine");
    fw_overwrite("/home/user/x2/Fbox/in.txt", 'c', 9000);     /* the item changes: skipped */
    fw_settle();
    CHECK(fw_klog_has("changed during the undo"));
    bool kept = fw_cat("/home/user/x1/Fbox (partial copy by undo)/mine.txt", head, sizeof(head)) == 4;
    CHECK(kept && strcmp(head, "mine") == 0);
    CHECK(!fw_exists("/home/user/x1/.madire-undo-1"));
    CHECK(fw_klog_has("the temporary copy is kept as '/home/user/x1/Fbox (partial copy by undo)'"));
    CHECK(fw_cat("/home/user/x2/Fbox/in.txt", head, 4) == 3 && head[0] == 'c');  /* the item untouched */
    CHECK(fa_ask == FA_ASK_MESSAGE &&
          strcmp(fa_m->ask2, "A partial copy is kept as 'Fbox (partial copy by undo)' in /home/user/x1.") == 0);  /* R2, R3 */
    if (fa_ask == FA_ASK_MESSAGE)
        fw_key(KEY_ESC, 0, 0);
    if (!kept)
        printf("  F2: the other program's file in the temporary copy was lost\n");
    (void)vfs_unlink(&fw_vfs, fw_vfs.root, "/home/user/x1/Fbox (partial copy by undo)/mine.txt");
    (void)vfs_unlink(&fw_vfs, fw_vfs.root, "/home/user/x1/Fbox (partial copy by undo)/in.txt");
    (void)vfs_rmdir(&fw_vfs, fw_vfs.root, "/home/user/x1/Fbox (partial copy by undo)");
    (void)vfs_unlink(&fw_vfs, fw_vfs.root, "/home/user/x1/.madire-undo-1/mine.txt");
    (void)vfs_unlink(&fw_vfs, fw_vfs.root, "/home/user/x1/.madire-undo-1/in.txt");
    (void)vfs_rmdir(&fw_vfs, fw_vfs.root, "/home/user/x1/.madire-undo-1");
    (void)vfs_unlink(&fw_vfs, fw_vfs.root, "/home/user/x2/Fbox/in.txt");
    (void)vfs_rmdir(&fw_vfs, fw_vfs.root, "/home/user/x2/Fbox");
}

/* The second review's R1 (S3-m30; written first, it failed before the
 * fix): another program removes a file inside the finished temporary copy
 * before the end's hold: the item is skipped ("changed during the undo"),
 * the moved folder stays whole where it was moved, the temporary copy is
 * kept as "Wbox (partial copy by undo)". */
static void fw_r1_hook(void)
{
    if (!fw_fk_armed() || fw_fk_wrote)
        return;
    fw_fk_wrote = vfs_unlink(&fw_vfs, fw_vfs.root, "/home/user/x1/.madire-undo-1/In/q.txt") == 0;
}

static void test_undo_xfs_tmp_changed(void)
{
    char head[4];
    fw_fk_top = "Wbox";
    fw_undo_empty();
    fw_files_home();
    fw_dir("/home/user/x1/Wbox");
    fw_dir("/home/user/x1/Wbox/In");
    fw_bigfile("/home/user/x1/Wbox/In/q.txt", 9000);
    fw_file("/home/user/x1/Wbox/top.txt", "top");
    fw_xmove_all();
    fw_fk_wrote = false;
    fw_fk_udel = false;
    fw_hold_hook = fw_r1_hook;
    fw_ctrl('z');
    for (int i = 0; i < 4000 && fa_job == FA_JOB_UNDO; i++)
        files_app_poll(++fw_now);
    fw_hold_hook = NULL;
    fw_settle();
    CHECK(fw_fk_wrote);
    bool kept = fw_cat("/home/user/x2/Wbox/In/q.txt", head, sizeof(head)) == 3 ||
                fw_cat("/home/user/x2/Wbox (kept by undo)/In/q.txt", head, sizeof(head)) == 3;
    CHECK(kept);
    if (!kept)
        printf("  R1: q.txt removed from the temporary copy: the moved Wbox deleted, q.txt lost\n");
    CHECK(fw_cat("/home/user/x2/Wbox/In/q.txt", head, sizeof(head)) == 3 && head[0] == 'b');
    CHECK(fw_exists("/home/user/x1/Wbox (partial copy by undo)/top.txt"));
    CHECK(!fw_exists("/home/user/x1/Wbox") && !fw_exists("/home/user/x1/.madire-undo-1"));
    CHECK(fw_klog_has("changed during the undo"));
    if (fa_ask == FA_ASK_MESSAGE)
        fw_key(KEY_ESC, 0, 0);
    fw_fk_clean(true);
}

/* The owner's naming decision (2026-12-17): Files closed when the moved
 * item has been renamed aside but nothing of it deleted yet: the old copy
 * is whole and unchanged, kept as "w.txt (kept by undo)" (L12 names it);
 * the item is back. */
static void test_undo_xfs_kept_whole(void)
{
    char head[4];
    fw_fk_top = "w.txt";
    fw_undo_empty();
    fw_files_home();
    fw_bigfile("/home/user/x1/w.txt", 9000);
    fw_xmove_all();
    fw_klog_clear();
    fw_ctrl('z');
    for (int i = 0; i < 400 && !(fa_job == FA_JOB_UNDO && fa_step == FA_ST_UDEL); i++)
        files_app_poll(++fw_now);
    CHECK(fa_job == FA_JOB_UNDO && fa_step == FA_ST_UDEL && fa_m->walk.done == 0);
    fw_files_win.open = false;          /* as desktop.c: the window manager closed it */
    files_app_closed(&fw_files_win);
    CHECK(fa_job == FA_JOB_NONE);
    CHECK(fw_cat("/home/user/x1/w.txt", head, sizeof(head)) == 3 && head[0] == 'b');
    CHECK(fw_cat("/home/user/x2/w.txt (kept by undo)", head, sizeof(head)) == 3 && head[0] == 'b');
    CHECK(!fw_exists("/home/user/x2/w.txt") && !fw_exists("/home/user/x2/.madire-undo-del-1"));
    CHECK(fw_klog_has("it is kept as '/home/user/x2/w.txt (kept by undo)'"));
    files_app_open();
    fw_settle();
    fw_fk_clean(false);
}

/* ---- 1.6a S3b: the forward move across filesystems and F3 (written
 * first and run on a60b173's kernel, where they lose or damage data) ---- */

/* Files' window taken out of the window manager's lists, every entry of
 * it (as ui_window.c's close_window takes one out; the earlier cases that
 * close Files by its flag alone leave theirs, so the lists fill up). */
static void fw_wm_forget_files(void)
{
    struct ui_window **l[3] = { fw_wm.z, fw_wm.order, fw_wm.mru };
    uint32_t n = 0;
    for (int k = 0; k < 3; k++) {
        n = 0;
        for (uint32_t i = 0; i < fw_wm.n; i++)
            if (l[k][i] != &fw_files_win)
                l[k][n++] = l[k][i];
    }
    fw_wm.n = n;
    fw_wm.changes++;
}

/* Files closed by the window manager (while its action runs, say). */
static void fw_files_close(void)
{
    fw_wm_forget_files();
    fw_files_win.open = false;
    files_app_closed(&fw_files_win);
}

/* Files opened again at Home (fw_files_home), with room in the lists. */
static void fw_files_fresh(void)
{
    if (fw_files_win.open)
        fw_files_close();
    else
        fw_wm_forget_files();
    fw_files_home();
    CHECK(fw_files_win.open);
}

/* Every item of x1 selected, cut, and Paste into x2 begun (not settled). */
static void fw_xmove_begin(void)
{
    fw_go("/home/user/x1");
    fw_ctrl('a');
    fw_ctrl('x');
    fw_go("/home/user/x2");
    fw_ctrl('v');
}

/* Polls (one step each) until Paste's copy has bytes in a file (at most k passes). */
static bool fw_poll_paste_copying(int k)
{
    for (int i = 0; i <= k; i++) {
        if (fa_job == FA_JOB_PASTE && (fa_step == FA_ST_WALK || fa_step == FA_ST_MCOPY) &&
            fa_m->walk.op == FILES_WALK_COPY && fa_m->walk.copying && fa_m->walk.offset > 0)
            return true;
        files_app_poll(++fw_now);
    }
    return false;
}

/* 1.6a S3c: the clipboard holds a cut of exactly these paths (b may be
 * NULL), in order. */
static void fw_clip_is(const char *a, const char *b)
{
    uint32_t len = 0;
    const char *p0 = files_clip_path(&fa_m->clip, 0, &len);
    bool ok = fa_m->clip.cut && fa_m->clip.n == (b ? 2u : 1u) && p0 && len == strlen(a) && memcmp(p0, a, len) == 0;
    if (ok && b) {
        const char *p1 = files_clip_path(&fa_m->clip, 1, &len);
        ok = p1 && len == strlen(b) && memcmp(p1, b, len) == 0;
    }
    CHECK(ok);
    if (!ok)
        printf("  S3c: the clipboard: cut %d, %u paths (wanted %s%s%s)\n", (int)fa_m->clip.cut, fa_m->clip.n, a,
               b ? ", " : "", b ? b : "");
}

/* 1.6a S3c: each line of Files' message panel is whole in its room (the
 * window's size as the desktop opens it; ui_files.c's files_ask). */
static void fw_ask_fits(void)
{
    struct ui_files_layout lay = fw_layout();
    int32_t room = lay.content.w - ui_px(48, 4);
    const char *l[3] = { fa_m->ask1, fa_m->ask2, fa_m->ask3 };
    for (int i = 0; i < 3; i++) {
        bool fits = ui_text_width(fw_fonts.regular, l[i]) <= room;
        CHECK(fits);
        if (!fits)
            printf("  S3c: message line %d is cut in the panel (%d px of %d): %s\n", i + 1,
                   (int)ui_text_width(fw_fonts.regular, l[i]), (int)room, l[i]);
    }
}

/* S3b (written first): another program (the Console) writes into the item while its
 * move into another filesystem copies it: the item is skipped and stays
 * where it was with the new bytes, nothing under its name in x2, no
 * temporary copy left; the message and the log say so; nothing recorded.
 * Then the same for a file inside a moved folder. */
static void test_move_xfs_changed_copy(void)
{
    char head[4];
    fw_xfs_mount();
    fw_undo_empty();
    fw_files_fresh();
    fw_bigfile("/home/user/x1/mc.txt", 9000);
    fw_klog_clear();
    fw_xmove_begin();
    CHECK(fw_poll_paste_copying(40));
    fw_overwrite("/home/user/x1/mc.txt", 'c', 9000);
    fw_settle();
    bool kept = fw_cat("/home/user/x1/mc.txt", head, sizeof(head)) == 3 && head[0] == 'c';
    CHECK(kept);
    if (!kept)
        printf("  S3b: mc.txt: the write made during its move's copy was lost\n");
    CHECK_EQ(fw_size("/home/user/x1/mc.txt"), 9000);
    CHECK(!fw_exists("/home/user/x2/mc.txt") && !fw_exists("/home/user/x2/.madire-move-1"));
    CHECK(fw_klog_has("Files: move: 'mc.txt' skipped: it changed during the copy; it stays where it was"));
    CHECK(fa_ask == FA_ASK_MESSAGE && strcmp(fa_m->ask1, "'mc.txt' was not moved: it changed during the move.") == 0);
    CHECK(fa_ask == FA_ASK_MESSAGE && strcmp(fa_m->ask2, "It stays where it was; nothing was deleted.") == 0);
    /* 1.6a S3c (the owner's decisions 2 and 2b): the cut kept, said on
     * line 3 (it was "The full list is in the system log: type dmesg in
     * the Console."), whole in the panel's room. */
    CHECK(fa_ask == FA_ASK_MESSAGE && strcmp(fa_m->ask3, "Paste again to try again (the full list: dmesg).") == 0);
    fw_ask_fits();
    /* 1.6a S3c (finding 11, written first): nothing moved: the cut kept whole. */
    fw_clip_is("/home/user/x1/mc.txt", NULL);
    CHECK(fw_klog_has("Files: the cut is kept: 1 items were not moved (paste again to retry them)"));
    CHECK_EQ(undo_count(&fa_u->hist, UNDO_L_UNDO), 0);     /* nothing moved: nothing recorded */
    if (fa_ask == FA_ASK_MESSAGE)
        fw_key(KEY_ESC, 0, 0);
    (void)vfs_unlink(&fw_vfs, fw_vfs.root, "/home/user/x1/mc.txt");
    (void)vfs_unlink(&fw_vfs, fw_vfs.root, "/home/user/x2/mc.txt");

    /* A folder: a file inside it written while the folder is copied. */
    fw_undo_empty();
    fw_dir("/home/user/x1/Mbox");
    fw_dir("/home/user/x1/Mbox/In");
    fw_bigfile("/home/user/x1/Mbox/In/q.txt", 9000);
    fw_file("/home/user/x1/Mbox/top.txt", "top");
    fw_klog_clear();
    fw_xmove_begin();
    CHECK(fw_poll_paste_copying(40));
    fw_overwrite("/home/user/x1/Mbox/In/q.txt", 'd', 9000);
    fw_settle();
    kept = fw_cat("/home/user/x1/Mbox/In/q.txt", head, sizeof(head)) == 3 && head[0] == 'd';
    CHECK(kept);
    if (!kept)
        printf("  S3b: Mbox/In/q.txt: the write made during its folder's move was lost\n");
    CHECK(fw_exists("/home/user/x1/Mbox/top.txt"));
    CHECK(!fw_exists("/home/user/x2/Mbox") && !fw_exists("/home/user/x2/.madire-move-1"));
    CHECK(fw_klog_has("Files: move: 'Mbox' skipped: it changed during the copy"));
    if (fa_ask == FA_ASK_MESSAGE)
        fw_key(KEY_ESC, 0, 0);
    (void)vfs_unlink(&fw_vfs, fw_vfs.root, "/home/user/x1/Mbox/In/q.txt");
    (void)vfs_rmdir(&fw_vfs, fw_vfs.root, "/home/user/x1/Mbox/In");
    (void)vfs_unlink(&fw_vfs, fw_vfs.root, "/home/user/x1/Mbox/top.txt");
    (void)vfs_rmdir(&fw_vfs, fw_vfs.root, "/home/user/x1/Mbox");
    fw_fk_top = "Mbox";
    fw_fk_rm("/home/user/x2/Mbox", true);
}

/* 1.6a S3c: polls (one step each, at most k) until the move's copy of src
 * has bytes in its file (made) or has not made its file yet (!made). */
static bool fw_poll_mcopy(const char *src, bool made, int k)
{
    for (int i = 0; i <= k; i++) {
        if (fa_job == FA_JOB_PASTE && fa_step == FA_ST_MCOPY && strcmp(fa_m->jsrc, src) == 0 &&
            fa_m->walk.op == FILES_WALK_COPY && fa_m->walk.copying &&
            (made ? fa_m->walk.offset > 0 : !fa_m->walk.made))
            return true;
        files_app_poll(++fw_now);
    }
    return false;
}

/* 1.6a S3c (finding 11 with the owner's mixed case, written first): three
 * items cut in x1, pasted into x2 (another filesystem): a.txt moved,
 * b.txt changed during its copy (skipped), c.txt's temporary name made by
 * another program first (skipped: taken): the cut keeps exactly b.txt and
 * c.txt, in order; the panel says to paste again; Paste again moves both
 * and clears the cut (all moved). Files focused. */
static void test_move_cut_kept_mixed(void)
{
    char head[4];
    fw_xfs_mount();
    fw_undo_empty();
    fw_files_fresh();
    fw_file("/home/user/x1/a.txt", "one\n");
    fw_bigfile("/home/user/x1/b.txt", 9000);
    fw_bigfile("/home/user/x1/c.txt", 9000);
    fw_klog_clear();
    fw_xmove_begin();
    CHECK(fw_poll_mcopy("/home/user/x1/b.txt", true, 200));
    fw_overwrite("/home/user/x1/b.txt", 'c', 9000);
    CHECK(fw_poll_mcopy("/home/user/x1/c.txt", false, 200));
    fw_file("/home/user/x2/.madire-move-1", "other\n");    /* another program's, under the hidden name */
    fw_settle();
    CHECK(fw_exists("/home/user/x2/a.txt") && !fw_exists("/home/user/x1/a.txt"));
    CHECK(fw_cat("/home/user/x1/b.txt", head, sizeof(head)) == 3 && head[0] == 'c');
    CHECK_EQ(fw_size("/home/user/x1/c.txt"), 9000);
    CHECK(!fw_exists("/home/user/x2/b.txt") && !fw_exists("/home/user/x2/c.txt"));
    CHECK(fw_klog_has("Files: move: 'b.txt' skipped: it changed during the copy"));
    CHECK(fw_klog_has("Files: paste: 'c.txt' skipped: an item with its name appeared during the copy"));
    CHECK(fw_klog_has("Files: pasted 1 items into /home/user/x2 (move)"));
    fw_clip_is("/home/user/x1/b.txt", "/home/user/x1/c.txt");
    CHECK(fw_klog_has("Files: the cut is kept: 2 items were not moved (paste again to retry them)"));
    CHECK(fa_ask == FA_ASK_MESSAGE && strcmp(fa_m->ask1, "'b.txt' was not moved: it changed during the move.") == 0);
    CHECK(fa_ask == FA_ASK_MESSAGE && strcmp(fa_m->ask3, "Paste again to try again (the full list: dmesg).") == 0);
    fw_ask_fits();
    CHECK(!files_clip_empty(&fa_m->clip));  /* Paste stays on (files_ops_state): the cut is there */
    if (fa_ask == FA_ASK_MESSAGE)
        fw_key(KEY_ESC, 0, 0);
    /* Paste again (the other program's file gone): both moved, the cut cleared. */
    CHECK_EQ(vfs_unlink(&fw_vfs, fw_vfs.root, "/home/user/x2/.madire-move-1"), 0);
    fw_klog_clear();
    fw_ctrl('v');
    fw_settle();
    CHECK(fw_exists("/home/user/x2/b.txt") && fw_exists("/home/user/x2/c.txt"));
    CHECK(!fw_exists("/home/user/x1/b.txt") && !fw_exists("/home/user/x1/c.txt"));
    CHECK(fw_klog_has("Files: pasted 2 items into /home/user/x2 (move)"));
    CHECK(files_clip_empty(&fa_m->clip) && !fa_m->clip.cut);
    CHECK(!fw_klog_has("Files: the cut is kept"));
    CHECK(fa_ask != FA_ASK_MESSAGE);
    (void)vfs_unlink(&fw_vfs, fw_vfs.root, "/home/user/x2/a.txt");
    (void)vfs_unlink(&fw_vfs, fw_vfs.root, "/home/user/x2/b.txt");
    (void)vfs_unlink(&fw_vfs, fw_vfs.root, "/home/user/x2/c.txt");
}

/* 1.6a S3c (finding 8, written first): test=move-hold. The first move of
 * the boot holds after its start: nothing copied, a change on the
 * destination's filesystem does not release it; the source's write does,
 * and the move then skips the item (the cut kept). A second move is not
 * held (one-shot). The option off: never held. Files closed during the
 * hold: nothing made in x2, the source whole. */
static int fw_count(const char *text)
{
    int n = 0;
    for (const char *p = strstr(fw_klog, text); p; p = strstr(p + 1, text))
        n++;
    return n;
}

static void test_move_hold(void)
{
    static const char held[] = "Files: move: held after its start (test=move-hold); waiting for a change on the "
                               "source's filesystem";
    static const char released[] = "Files: move: released (test=move-hold): the source's filesystem changed";
    char head[4];
    fw_xfs_mount();
    fw_undo_empty();
    fw_files_fresh();
    files_app_options(false, false, true);
    fa_u->mhold_used = false;           /* a new boot's first move */
    fw_bigfile("/home/user/x1/h1.txt", 9000);
    fw_klog_clear();
    fw_xmove_begin();
    for (int i = 0; i < 300; i++)
        files_app_poll(++fw_now);
    CHECK(fa_job == FA_JOB_PASTE && fa_step == FA_ST_MCOPY);
    CHECK(fw_count(held) == 1 && fw_count(released) == 0);
    CHECK(fa_m->walk.offset == 0 && !fa_m->walk.made && !fw_exists("/home/user/x2/.madire-move-1"));
    fw_file("/home/user/x2/other.txt", "o");    /* the destination's filesystem: still held */
    for (int i = 0; i < 100; i++)
        files_app_poll(++fw_now);
    CHECK(fa_job == FA_JOB_PASTE && fw_count(released) == 0 && !fw_exists("/home/user/x2/.madire-move-1"));
    fw_overwrite("/home/user/x1/h1.txt", 'h', 9000);   /* the source's: released */
    fw_settle();
    const char *ph = strstr(fw_klog, held), *pr = strstr(fw_klog, released);
    const char *ps = strstr(fw_klog, "Files: move: 'h1.txt' skipped: it changed during the copy");
    CHECK(ph && pr && ps && ph < pr && pr < ps);
    CHECK(fw_cat("/home/user/x1/h1.txt", head, sizeof(head)) == 3 && head[0] == 'h');
    CHECK(!fw_exists("/home/user/x2/h1.txt") && !fw_exists("/home/user/x2/.madire-move-1"));
    fw_clip_is("/home/user/x1/h1.txt", NULL);
    if (fa_ask == FA_ASK_MESSAGE)
        fw_key(KEY_ESC, 0, 0);
    (void)vfs_unlink(&fw_vfs, fw_vfs.root, "/home/user/x2/other.txt");
    /* The second move (Paste again): not held; moved; the cut cleared. */
    fw_klog_clear();
    fw_ctrl('v');
    fw_settle();
    CHECK(fw_count(held) == 0 && fw_count(released) == 0);
    CHECK(fw_exists("/home/user/x2/h1.txt") && !fw_exists("/home/user/x1/h1.txt"));
    CHECK(files_clip_empty(&fa_m->clip));
    /* The option off, a new boot: never held (moved back into x1). */
    files_app_options(false, false, false);
    fa_u->mhold_used = false;
    fw_klog_clear();
    fw_go("/home/user/x2");
    CHECK(fw_select("h1.txt"));
    fw_ctrl('x');
    fw_go("/home/user/x1");
    fw_ctrl('v');
    fw_settle();
    CHECK(fw_count(held) == 0 && fw_exists("/home/user/x1/h1.txt") && !fw_exists("/home/user/x2/h1.txt"));
    /* Files closed during the hold: the job ends, nothing made in x2. */
    files_app_options(false, false, true);
    fa_u->mhold_used = false;
    fw_klog_clear();
    fw_xmove_begin();
    for (int i = 0; i < 300; i++)
        files_app_poll(++fw_now);
    CHECK(fw_count(held) == 1 && fa_job == FA_JOB_PASTE);
    fw_files_close();
    CHECK(fa_job == FA_JOB_NONE);
    CHECK_EQ(fw_size("/home/user/x1/h1.txt"), 9000);
    CHECK(!fw_exists("/home/user/x2/h1.txt") && !fw_exists("/home/user/x2/.madire-move-1"));
    files_app_options(false, false, false);
    fa_u->mhold_used = false;
    files_app_open();
    fw_settle();
    (void)vfs_unlink(&fw_vfs, fw_vfs.root, "/home/user/x1/h1.txt");
}

/* S3b (written first): another program writes into the moved item at each hold in
 * turn after its copy ended (before the end's check, between the check and
 * the renames, and during the source's delete): its new bytes are never
 * lost (left in place before the check; else the delete stops and what is
 * left of the source is kept as "<name> (partial copy by move)": it may
 * hold the change; the owner's decision 1, 18 Dec 2026). A file, then a
 * folder. */
static int fw_mk_at, fw_mk_n, fw_mk_writes, fw_mk_stops;
static bool fw_mk_wrote, fw_mk_began;
static const char *fw_mk_top, *fw_mk_rest;

/* The holds after this paste's copy walk ended (fw_mk_began: it began). */
static bool fw_mk_armed(void)
{
    if (!fa_m || fa_job != FA_JOB_PASTE || !fa_jmove)
        return false;
    if (fa_m->walk.op == FILES_WALK_COPY && fa_m->walk.started && !fa_m->walk.finished)
        fw_mk_began = true;
    return fw_mk_began &&
           ((fa_m->walk.op == FILES_WALK_COPY && fa_m->walk.finished) || fa_m->walk.op == FILES_WALK_DELETE);
}

/* 'c' over the start of the source's file, by its name or the move's hidden one. */
static void fw_mk_hook(void)
{
    static char cs[64];
    char p[320];
    if (!fw_mk_armed() || fw_mk_wrote || ++fw_mk_n != fw_mk_at)
        return;
    memset(cs, 'c', sizeof(cs));
    for (int i = 0; i < 2 && !fw_mk_wrote; i++) {
        struct vnode *n = NULL;
        snprintf(p, sizeof(p), "/home/user/x1/%s%s", i ? ".madire-move-del-1" : fw_mk_top, fw_mk_rest);
        if (vfs_lookup(&fw_vfs, fw_vfs.root, p, &n) == 0 && n && n->type == VNODE_FILE)
            fw_mk_wrote = vfs_write(&fw_vfs, n, 0, cs, sizeof(cs)) == (int64_t)sizeof(cs);
    }
}

/* The new bytes are somewhere: x1's item, what is kept of it, or x2's copy. */
static bool fw_mk_kept(void)
{
    static const char *const at[4] = { "/home/user/x1/%s%s", "/home/user/x1/%s (partial copy by move)%s",
                                       "/home/user/x1/%s (partial copy by move 2)%s", "/home/user/x2/%s%s" };
    char p[640], head[4];
    for (int i = 0; i < 4; i++) {
        snprintf(p, sizeof(p), at[i], fw_mk_top, fw_mk_rest);
        if (fw_cat(p, head, sizeof(head)) == 3 && head[0] == 'c')
            return true;
    }
    return false;
}

static void fw_mk_clean(bool box)
{
    static const char *const rel[5] = { "", " (kept by move)", " (partial copy by move 2)", " (partial copy by move)",
                                        " (kept by move 2)" };
    char p[320];
    fw_fk_top = fw_mk_top;
    for (int i = 0; i < 5; i++) {
        snprintf(p, sizeof(p), "/home/user/x1/%s%s", fw_mk_top, rel[i]);
        fw_fk_rm(p, box);
        snprintf(p, sizeof(p), "/home/user/x2/%s%s", fw_mk_top, rel[i]);
        fw_fk_rm(p, box);
    }
    fw_fk_rm("/home/user/x1/.madire-move-del-1", box);
    fw_fk_rm("/home/user/x2/.madire-move-1", box);
}

static bool fw_mk_case(bool box, int at)
{
    char p[320];
    fw_undo_empty();
    fw_files_fresh();
    snprintf(p, sizeof(p), "/home/user/x1/%s", fw_mk_top);
    if (box) {
        fw_dir(p);
        snprintf(p, sizeof(p), "/home/user/x1/%s/In", fw_mk_top);
        fw_dir(p);
        snprintf(p, sizeof(p), "/home/user/x1/%s/In/q.txt", fw_mk_top);
        fw_bigfile(p, 9000);
        snprintf(p, sizeof(p), "/home/user/x1/%s/top.txt", fw_mk_top);
        fw_file(p, "top");
    } else {
        fw_bigfile(p, 9000);
    }
    fw_klog_clear();
    fw_mk_at = at;
    fw_mk_n = 0;
    fw_mk_wrote = fw_mk_began = false;
    fw_hold_hook = fw_mk_hook;
    fw_xmove_begin();
    for (int i = 0; i < 4000 && fa_job == FA_JOB_PASTE; i++)
        files_app_poll(++fw_now);
    fw_hold_hook = NULL;
    CHECK(fa_job == FA_JOB_NONE);
    fw_settle();
    bool lost = fw_mk_wrote && !fw_mk_kept();
    fw_mk_writes += fw_mk_wrote;
    CHECK(!fw_exists("/home/user/x1/.madire-move-del-1") && !fw_exists("/home/user/x2/.madire-move-1"));
    snprintf(p, sizeof(p), "/home/user/x1/%s (kept by move)", fw_mk_top);
    CHECK(!fw_exists(p));               /* a stop at a change: never "kept" (whole and unchanged) */
    snprintf(p, sizeof(p), "/home/user/x1/%s (partial copy by move)", fw_mk_top);
    if (fw_mk_wrote && fw_exists(p)) {
        /* Stopped deleting: the log names what is kept; the message says
         * where; the item counts as moved (its copy whole in x2). */
        fw_mk_stops++;
        snprintf(p, sizeof(p), "Files: move: stopped deleting '%s': it changed (", fw_mk_top);
        CHECK(fw_klog_has(p));
        snprintf(p, sizeof(p), "kept '/home/user/x1/%s (partial copy by move)': it may hold changes made during "
                 "the move. Check it before deleting it.", fw_mk_top);
        CHECK(fw_klog_has(p));
        snprintf(p, sizeof(p), "Moved '%s', but its old copy was kept.", fw_mk_top);
        CHECK(fa_ask == FA_ASK_MESSAGE && strcmp(fa_m->ask1, p) == 0);
        snprintf(p, sizeof(p), "Kept '%s (partial copy by move)' in /home/user/x1: it may hold changes made during "
                 "the move. Check it before deleting it.", fw_mk_top);
        CHECK(fa_ask == FA_ASK_MESSAGE && strcmp(fa_m->ask2, p) == 0);
        CHECK(fa_ask == FA_ASK_MESSAGE && strcmp(fa_m->ask3, "It changed during the move, so it was not deleted.") == 0);
        snprintf(p, sizeof(p), "/home/user/x2/%s", fw_mk_top);
        CHECK(fw_exists(p));
        CHECK_EQ(undo_count(&fa_u->hist, UNDO_L_UNDO), 1);
    }
    if (fa_ask == FA_ASK_MESSAGE)
        fw_key(KEY_ESC, 0, 0);
    if (lost)
        printf("  S3b: %s: the write at hold %d after the move's copy was lost\n", fw_mk_top, at);
    fw_mk_clean(box);
    return lost;
}

static void test_move_xfs_changed_end(void)
{
    int lost = 0;
    fw_xfs_mount();
    fw_mk_top = "mw.txt";
    fw_mk_rest = "";
    fw_mk_writes = fw_mk_stops = 0;
    for (int at = 1; at <= 12; at++)
        lost += fw_mk_case(false, at);
    CHECK(fw_mk_writes >= 2 && fw_mk_stops >= 1);   /* not vacuous */
    fw_mk_top = "MWbox";
    fw_mk_rest = "/In/q.txt";
    fw_mk_writes = fw_mk_stops = 0;
    for (int at = 1; at <= 24; at++)
        lost += fw_mk_case(true, at);
    CHECK(fw_mk_writes >= 6 && fw_mk_stops >= 3);
    CHECK_EQ(lost, 0);
}

/* Polls (one step each) until the move deletes its source (at most k passes). */
static bool fw_poll_move_del(int k)
{
    for (int i = 0; i <= k; i++) {
        if (fa_job == FA_JOB_PASTE && fa_step == FA_ST_MDEL)
            return true;
        files_app_poll(++fw_now);
    }
    return false;
}

/* The name-taken hold: another program makes x2/nt.txt at the hold of the
 * move's end check; fw_nt_blind: the copy's filesystem count is then set
 * as if the guard had not seen it (only the final rename's own free-name
 * rule is left to protect it). */
static bool fw_nt_done, fw_nt_blind, fw_nt_short;
static void fw_nt_hook(void)
{
    if (fw_nt_done || fa_job != FA_JOB_PASTE || fa_step != FA_ST_MCOPY || !fa_m->walk.finished)
        return;
    fw_nt_done = true;
    struct vnode *n = NULL;
    /* fw_nt_short: the temporary copy replaced by a short file instead. */
    const char *at = fw_nt_short ? "/home/user/x2/.madire-move-1" : "/home/user/x2/nt.txt";
    if (fw_nt_short)
        (void)vfs_unlink(&fw_vfs, fw_vfs.root, at);
    if (vfs_create(&fw_vfs, fw_vfs.root, at, VNODE_FILE, 0644, &n) == 0 && n)
        (void)vfs_write(&fw_vfs, n, 0, "mine", 4);
    if (fw_nt_blind)
        fa_u->gexp = vfs_changes(&fw_vfs, fa_u->gfs);
}

/* The source-grown hold: another program appends to x1/sg.txt at the hold
 * of the move's end check, and the source filesystem's count is set as if
 * it had not changed (only the item's own identity is left to see it). */
static bool fw_sg_done;
static void fw_sg_hook(void)
{
    if (fw_sg_done || fa_job != FA_JOB_PASTE || fa_step != FA_ST_MCOPY || !fa_m->walk.finished)
        return;
    fw_sg_done = true;
    struct vnode *n = NULL;
    if (vfs_lookup(&fw_vfs, fw_vfs.root, "/home/user/x1/sg.txt", &n) == 0 && n)
        (void)vfs_write(&fw_vfs, n, n->size, "more", 4);
    fa_u->changes = vfs_changes(&fw_vfs, fa_u->before.fs_id);
}

/* S3b: the move's other paths.
 *  - a quiet move (a file and a folder): moved, nothing left behind, one
 *    record; while its source is deleted, the source is under its hidden
 *    name only (the move's own deletes never count as another program's:
 *    the own-op exclusion, else the delete would stop at its first step);
 *  - another program writes into the temporary copy: skipped, the source
 *    untouched, the temporary copy kept as "<name> (partial copy by move)";
 *  - another program takes the item's name in the target folder just before
 *    the end's check: its file is never touched (seen as a change: the copy
 *    kept); with the guard blinded, the final rename's own rule (only if the
 *    name is free) still never renames over it;
 *  - Files closed during the copy: the temporary copy removed, the source
 *    untouched; closed during the source's delete: the source kept whole as
 *    "<name> (kept by move)", the log says where. */
static void test_move_xfs_paths(void)
{
    char head[8];
    fw_xfs_mount();
    /* The quiet move. */
    fw_undo_empty();
    fw_files_fresh();
    fw_bigfile("/home/user/x1/cf.txt", 9000);
    fw_dir("/home/user/x1/CF");
    fw_dir("/home/user/x1/CF/In");
    fw_file("/home/user/x1/CF/In/a.txt", "aaa");
    fw_file("/home/user/x1/CF/b.txt", "bb");
    fw_klog_clear();
    fw_xmove_begin();
    CHECK(fw_poll_move_del(200));
    const char *first = strstr(fa_m->jsrc, "/CF") ? "CF" : "cf.txt";
    char p[320];
    snprintf(p, sizeof(p), "/home/user/x1/%s", first);
    CHECK(!fw_exists(p) && fw_exists("/home/user/x1/.madire-move-del-1"));
    snprintf(p, sizeof(p), "/home/user/x2/%s", first);
    CHECK(fw_exists(p) && !fw_exists("/home/user/x2/.madire-move-1"));
    fw_settle();
    CHECK(fa_ask != FA_ASK_MESSAGE);
    CHECK(!fw_exists("/home/user/x1/cf.txt") && !fw_exists("/home/user/x1/CF"));
    CHECK_EQ(fw_size("/home/user/x2/cf.txt"), 9000);
    CHECK(fw_cat("/home/user/x2/CF/In/a.txt", head, sizeof(head)) == 3 && strcmp(head, "aaa") == 0);
    CHECK(fw_cat("/home/user/x2/CF/b.txt", head, sizeof(head)) == 2 && strcmp(head, "bb") == 0);
    CHECK(!fw_exists("/home/user/x1/.madire-move-del-1") && !fw_exists("/home/user/x2/.madire-move-1"));
    CHECK(fw_klog_has("Files: move: copied 'cf.txt' under a temporary name, then renamed"));
    CHECK(fw_klog_has("Files: move: copied 'CF' under a temporary name, then renamed"));
    CHECK(!fw_klog_has("stopped deleting"));
    CHECK_EQ(undo_count(&fa_u->hist, UNDO_L_UNDO), 1);
    struct undo_rec *r = undo_rec_at(&fa_u->hist, undo_top(&fa_u->hist, UNDO_L_UNDO));
    CHECK(r && r->action == UNDO_A_MOVE && r->n == 2);
    (void)vfs_unlink(&fw_vfs, fw_vfs.root, "/home/user/x2/cf.txt");
    (void)vfs_unlink(&fw_vfs, fw_vfs.root, "/home/user/x2/CF/In/a.txt");
    (void)vfs_rmdir(&fw_vfs, fw_vfs.root, "/home/user/x2/CF/In");
    (void)vfs_unlink(&fw_vfs, fw_vfs.root, "/home/user/x2/CF/b.txt");
    (void)vfs_rmdir(&fw_vfs, fw_vfs.root, "/home/user/x2/CF");

    /* Another program writes into the temporary copy. */
    fw_undo_empty();
    fw_files_fresh();
    fw_bigfile("/home/user/x1/tc.txt", 9000);
    fw_klog_clear();
    fw_xmove_begin();
    CHECK(fw_poll_paste_copying(40));
    fw_overwrite("/home/user/x2/.madire-move-1", 'z', 4);
    fw_settle();
    CHECK(fw_cat("/home/user/x1/tc.txt", head, sizeof(head)) == 7 && head[0] == 'b');
    CHECK_EQ(fw_size("/home/user/x1/tc.txt"), 9000);
    CHECK(!fw_exists("/home/user/x2/tc.txt") && !fw_exists("/home/user/x2/.madire-move-1"));
    CHECK(fw_cat("/home/user/x2/tc.txt (partial copy by move)", head, sizeof(head)) >= 4 && head[0] == 'z');
    CHECK(fw_klog_has("Files: move: 'tc.txt' skipped: it changed during the copy"));
    CHECK(fa_ask == FA_ASK_MESSAGE && strcmp(fa_m->ask1, "'tc.txt' was not moved: it changed during the move.") == 0);
    CHECK(fa_ask == FA_ASK_MESSAGE &&
          strcmp(fa_m->ask2, "Kept 'tc.txt (partial copy by move)' in /home/user/x2: it may hold changes made "
                             "during the move. Check it before deleting it.") == 0);
    CHECK_EQ(undo_count(&fa_u->hist, UNDO_L_UNDO), 0);
    if (fa_ask == FA_ASK_MESSAGE)
        fw_key(KEY_ESC, 0, 0);
    (void)vfs_unlink(&fw_vfs, fw_vfs.root, "/home/user/x1/tc.txt");
    (void)vfs_unlink(&fw_vfs, fw_vfs.root, "/home/user/x2/tc.txt (partial copy by move)");

    /* The name taken just before the end's check: seen, then blinded. */
    for (int blind = 0; blind < 2; blind++) {
        fw_undo_empty();
        fw_files_fresh();
        fw_bigfile("/home/user/x1/nt.txt", 9000);
        fw_klog_clear();
        fw_nt_done = false;
        fw_nt_blind = blind != 0;
        fw_hold_hook = fw_nt_hook;
        fw_xmove_begin();
        fw_settle();
        fw_hold_hook = NULL;
        CHECK(fw_nt_done);
        bool mine = fw_cat("/home/user/x2/nt.txt", head, sizeof(head)) == 4 && strcmp(head, "mine") == 0;
        CHECK(mine);
        if (!mine)
            printf("  S3b: the other program's nt.txt was replaced by the move (blind %d)\n", blind);
        CHECK_EQ(fw_size("/home/user/x1/nt.txt"), 9000);
        CHECK(!fw_exists("/home/user/x2/.madire-move-1") && !fw_exists("/home/user/x1/.madire-move-del-1"));
        CHECK_EQ(undo_count(&fa_u->hist, UNDO_L_UNDO), 0);
        if (blind) {
            /* Only the free-name rule saw it: an item with its name appeared;
             * the copy removed (its filesystem's count is the copy's own). */
            CHECK(fw_klog_has("Files: paste: 'nt.txt' skipped: an item with its name appeared during the copy"));
            CHECK(!fw_exists("/home/user/x2/nt.txt (partial copy by move)"));
            /* 1.6a S3c (the review's finding 3): this skip (the final
             * rename's free-name rule) keeps the item in the cut too. */
            fw_clip_is("/home/user/x1/nt.txt", NULL);
            CHECK(fw_klog_has("Files: the cut is kept: 1 items were not moved (paste again to retry them)"));
        } else {
            CHECK(fw_klog_has("Files: move: 'nt.txt' skipped: it changed during the copy"));
            CHECK(fw_exists("/home/user/x2/nt.txt (partial copy by move)"));
        }
        if (fa_ask == FA_ASK_MESSAGE)
            fw_key(KEY_ESC, 0, 0);
        fw_settle();
        (void)vfs_unlink(&fw_vfs, fw_vfs.root, "/home/user/x1/nt.txt");
        (void)vfs_unlink(&fw_vfs, fw_vfs.root, "/home/user/x2/nt.txt");
        (void)vfs_unlink(&fw_vfs, fw_vfs.root, "/home/user/x2/nt.txt (partial copy by move)");
    }

    /* The temporary copy replaced by a short file just before the end's
     * check, the guard blinded: the copy's own check (a file of the item's
     * size) still skips it; the source untouched, nothing under its name. */
    fw_undo_empty();
    fw_files_fresh();
    fw_bigfile("/home/user/x1/sh.txt", 9000);
    fw_klog_clear();
    fw_nt_done = false;
    fw_nt_blind = fw_nt_short = true;
    fw_hold_hook = fw_nt_hook;
    fw_xmove_begin();
    fw_settle();
    fw_hold_hook = NULL;
    fw_nt_short = false;
    CHECK(fw_nt_done);
    CHECK_EQ(fw_size("/home/user/x1/sh.txt"), 9000);
    CHECK(!fw_exists("/home/user/x2/sh.txt") && !fw_exists("/home/user/x1/.madire-move-del-1"));
    CHECK(fw_klog_has("Files: move: 'sh.txt' skipped: it changed during the copy"));
    CHECK_EQ(undo_count(&fa_u->hist, UNDO_L_UNDO), 0);
    if (fa_ask == FA_ASK_MESSAGE)
        fw_key(KEY_ESC, 0, 0);
    (void)vfs_unlink(&fw_vfs, fw_vfs.root, "/home/user/x1/sh.txt");
    (void)vfs_unlink(&fw_vfs, fw_vfs.root, "/home/user/x2/sh.txt");
    (void)vfs_unlink(&fw_vfs, fw_vfs.root, "/home/user/x2/.madire-move-1");

    /* The source grown just before the end's check, its filesystem's count
     * blinded: its identity (its size) still skips it; nothing lost. */
    fw_undo_empty();
    fw_files_fresh();
    fw_bigfile("/home/user/x1/sg.txt", 9000);
    fw_klog_clear();
    fw_sg_done = false;
    fw_hold_hook = fw_sg_hook;
    fw_xmove_begin();
    fw_settle();
    fw_hold_hook = NULL;
    CHECK(fw_sg_done);
    CHECK_EQ(fw_size("/home/user/x1/sg.txt"), 9004);
    CHECK(!fw_exists("/home/user/x2/sg.txt") && !fw_exists("/home/user/x1/.madire-move-del-1"));
    CHECK(!fw_exists("/home/user/x2/.madire-move-1"));
    CHECK(fw_klog_has("Files: move: 'sg.txt' skipped: it changed during the copy"));
    if (fa_ask == FA_ASK_MESSAGE)
        fw_key(KEY_ESC, 0, 0);
    (void)vfs_unlink(&fw_vfs, fw_vfs.root, "/home/user/x1/sg.txt");
    (void)vfs_unlink(&fw_vfs, fw_vfs.root, "/home/user/x2/sg.txt");

    /* Another program puts its own file at the temporary copy's name
     * between two chunks (F3 in a move): the copy stops there; the item is
     * skipped, not the action failed; the source untouched, the other file
     * never written into and never removed (kept as it is or under a
     * visible name: F2's rule). */
    fw_undo_empty();
    fw_files_fresh();
    fw_bigfile("/home/user/x1/sw.txt", 9000);
    fw_klog_clear();
    fw_xmove_begin();
    CHECK(fw_poll_paste_copying(40));
    CHECK_EQ(vfs_unlink(&fw_vfs, fw_vfs.root, "/home/user/x2/.madire-move-1"), 0);
    fw_file("/home/user/x2/.madire-move-1", "mine");
    fw_settle();
    CHECK_EQ(fw_size("/home/user/x1/sw.txt"), 9000);
    CHECK(!fw_exists("/home/user/x2/sw.txt") && !fw_exists("/home/user/x1/.madire-move-del-1"));
    /* The review's finding 1: the other program's file is left exactly as
     * it is, never renamed or called a partial copy. */
    bool other = fw_cat("/home/user/x2/.madire-move-1", head, sizeof(head)) == 4 && strcmp(head, "mine") == 0;
    CHECK(other);
    CHECK(!fw_exists("/home/user/x2/sw.txt (partial copy by move)"));
    CHECK(fw_klog_has("Files: move: the temporary name /home/user/x2/.madire-move-1 holds an item this move did "
                      "not make; left as it is"));
    CHECK(fw_klog_has("Files: move: 'sw.txt' skipped: it changed during the copy"));
    if (fa_ask == FA_ASK_MESSAGE)
        fw_key(KEY_ESC, 0, 0);
    (void)vfs_unlink(&fw_vfs, fw_vfs.root, "/home/user/x1/sw.txt");
    (void)vfs_unlink(&fw_vfs, fw_vfs.root, "/home/user/x2/.madire-move-1");
    (void)vfs_unlink(&fw_vfs, fw_vfs.root, "/home/user/x2/sw.txt (partial copy by move)");

    /* The copy fails for its own reason (no room left: x2 filled up, then
     * one 4 KiB file removed, two or three pages free; a 9000-byte file
     * needs four, its index page and three): the action stops with that
     * reason (said before the temporary copy's removal reuses the walk);
     * the source untouched; no temporary copy left: a file's failed copy
     * is removed by the walk itself (nothing else said), a folder's
     * temporary copy by the move. A file, then a folder holding it. */
    static char page[4096];
    memset(page, 'f', sizeof(page));
    for (int nbox = 0; nbox < 2; nbox++) {
        const char *item = nbox ? "NSbox" : "ns.txt";
        fw_undo_empty();
        fw_files_fresh();
        if (nbox) {
            fw_dir("/home/user/x1/NSbox");
            fw_bigfile("/home/user/x1/NSbox/ns.txt", 9000);
        } else {
            fw_bigfile("/home/user/x1/ns.txt", 9000);
        }
        uint32_t nfill = 0;
        for (bool room = true; room && nfill < 4 * FW_POOL2; nfill++) {
            struct vnode *fn = NULL;
            snprintf(p, sizeof(p), "/home/user/x2/fill%u", nfill);
            room = vfs_create(&fw_vfs, fw_vfs.root, p, VNODE_FILE, 0644, &fn) == 0 && fn &&
                   vfs_write(&fw_vfs, fn, 0, page, sizeof(page)) == (int64_t)sizeof(page);
        }
        for (uint32_t k = 1; k <= 2 && k <= nfill; k++) {   /* the failed one, and one file back: 2 pages */
            snprintf(p, sizeof(p), "/home/user/x2/fill%u", nfill - k);
            CHECK_EQ(vfs_unlink(&fw_vfs, fw_vfs.root, p), 0);
        }
        nfill = nfill >= 2 ? nfill - 2 : 0;
        fw_klog_clear();
        fw_xmove_begin();
        fw_settle();
        snprintf(p, sizeof(p), "Can't paste '%s': there is no room left in memory.", item);
        CHECK(strcmp(fa_m->status, p) == 0);
        CHECK_EQ(fw_size(nbox ? "/home/user/x1/NSbox/ns.txt" : "/home/user/x1/ns.txt"), 9000);
        snprintf(p, sizeof(p), "/home/user/x2/%s", item);
        CHECK(!fw_exists(p) && !fw_exists("/home/user/x2/.madire-move-1"));
        CHECK(!fw_exists("/home/user/x1/.madire-move-del-1"));
        CHECK(!fw_klog_has("could not be removed") && !fw_klog_has("skipped"));
        CHECK_EQ(undo_count(&fa_u->hist, UNDO_L_UNDO), 0);
        for (uint32_t i = 0; i < nfill; i++) {
            snprintf(p, sizeof(p), "/home/user/x2/fill%u", i);
            (void)vfs_unlink(&fw_vfs, fw_vfs.root, p);
        }
        (void)vfs_unlink(&fw_vfs, fw_vfs.root, "/home/user/x1/ns.txt");
        (void)vfs_unlink(&fw_vfs, fw_vfs.root, "/home/user/x1/NSbox/ns.txt");
        (void)vfs_rmdir(&fw_vfs, fw_vfs.root, "/home/user/x1/NSbox");
    }

    /* One move, one record from one folder: a clipboard holding items of
     * two folders (built by hand; Files' own cut takes one folder's): both
     * moved, only the first folder's recorded. */
    fw_undo_empty();
    fw_files_fresh();
    fw_file("/home/user/x1/o1.txt", "o1");
    fw_dir("/home/user/x1/OSub");
    fw_file("/home/user/x1/OSub/o2.txt", "o2");
    fw_go("/home/user/x2");
    files_clip_begin(&fa_m->clip, true);
    CHECK_EQ(files_clip_add(&fa_m->clip, "/home/user/x1/o1.txt", 20), FILES_CLIP_OK);
    CHECK_EQ(files_clip_add(&fa_m->clip, "/home/user/x1/OSub/o2.txt", 25), FILES_CLIP_OK);
    fw_ctrl('v');
    fw_settle();
    CHECK(fw_exists("/home/user/x2/o1.txt") && fw_exists("/home/user/x2/o2.txt"));
    CHECK(!fw_exists("/home/user/x1/o1.txt") && !fw_exists("/home/user/x1/OSub/o2.txt"));
    r = undo_rec_at(&fa_u->hist, undo_top(&fa_u->hist, UNDO_L_UNDO));
    CHECK(r && r->action == UNDO_A_MOVE && r->n == 1);
    (void)vfs_unlink(&fw_vfs, fw_vfs.root, "/home/user/x2/o1.txt");
    (void)vfs_unlink(&fw_vfs, fw_vfs.root, "/home/user/x2/o2.txt");
    (void)vfs_rmdir(&fw_vfs, fw_vfs.root, "/home/user/x1/OSub");

    /* A folder with a link inside (rule SL): copied without the link,
     * renamed to its name, its source never deleted (the link kept). */
    fw_undo_empty();
    fw_files_fresh();
    fw_dir("/home/user/x1/LK");
    fw_file("/home/user/x1/LK/f.txt", "fff");
    fw_file("/home/user/x1/LK/l", "/x");
    struct vnode *ln = NULL;
    CHECK_EQ(vfs_lookup(&fw_vfs, fw_vfs.root, "/home/user/x1/LK/l", &ln), 0);
    if (ln)
        ln->mode |= VNODE_MODE_LINK;
    fw_xmove_begin();
    fw_settle();
    CHECK(fw_cat("/home/user/x2/LK/f.txt", head, sizeof(head)) == 3 && !fw_exists("/home/user/x2/LK/l"));
    CHECK(fw_exists("/home/user/x1/LK/l") && fw_exists("/home/user/x1/LK/f.txt"));
    CHECK(!fw_exists("/home/user/x2/.madire-move-1") && !fw_exists("/home/user/x1/.madire-move-del-1"));
    CHECK(strcmp(fa_m->status, "Can't copy 'l': it is a link, and links can't be copied yet.") == 0);
    (void)vfs_unlink(&fw_vfs, fw_vfs.root, "/home/user/x1/LK/l");
    (void)vfs_unlink(&fw_vfs, fw_vfs.root, "/home/user/x1/LK/f.txt");
    (void)vfs_rmdir(&fw_vfs, fw_vfs.root, "/home/user/x1/LK");
    (void)vfs_unlink(&fw_vfs, fw_vfs.root, "/home/user/x2/LK/f.txt");
    (void)vfs_rmdir(&fw_vfs, fw_vfs.root, "/home/user/x2/LK");

    /* Files closed during the copy. */
    fw_undo_empty();
    fw_files_fresh();
    fw_bigfile("/home/user/x1/sc.txt", 9000);
    fw_xmove_begin();
    CHECK(fw_poll_paste_copying(40));
    fw_files_close();
    CHECK(fa_job == FA_JOB_NONE);
    CHECK_EQ(fw_size("/home/user/x1/sc.txt"), 9000);
    CHECK(!fw_exists("/home/user/x2/sc.txt") && !fw_exists("/home/user/x2/.madire-move-1"));
    CHECK(!fw_exists("/home/user/x2/sc.txt (partial copy by move)"));
    files_app_open();
    fw_settle();
    (void)vfs_unlink(&fw_vfs, fw_vfs.root, "/home/user/x1/sc.txt");

    /* Files closed during the source's delete, before any of it went. */
    fw_undo_empty();
    fw_files_fresh();
    fw_dir("/home/user/x1/SD");
    fw_dir("/home/user/x1/SD/In");
    fw_file("/home/user/x1/SD/In/q.txt", "qqq");
    fw_file("/home/user/x1/SD/top.txt", "top");
    fw_klog_clear();
    fw_xmove_begin();
    CHECK(fw_poll_move_del(200) && fa_m->walk.done == 0);
    fw_files_close();
    CHECK(fa_job == FA_JOB_NONE);
    CHECK(fw_cat("/home/user/x1/SD (kept by move)/In/q.txt", head, sizeof(head)) == 3 && strcmp(head, "qqq") == 0);
    CHECK(fw_cat("/home/user/x1/SD (kept by move)/top.txt", head, sizeof(head)) == 3);
    CHECK(fw_cat("/home/user/x2/SD/In/q.txt", head, sizeof(head)) == 3 && strcmp(head, "qqq") == 0);
    CHECK(!fw_exists("/home/user/x1/SD") && !fw_exists("/home/user/x1/.madire-move-del-1"));
    CHECK(fw_klog_has("Files: move: 'SD' is moved, but its old copy could not be removed ("));
    CHECK(fw_klog_has("it is kept as '/home/user/x1/SD (kept by move)'"));
    files_app_open();
    fw_settle();
    fw_fk_top = "SD";
    fw_mk_top = "SD";
    fw_fk_rm("/home/user/x1/SD (kept by move)", true);
    fw_fk_rm("/home/user/x2/SD", true);

    /* Another program puts its own file under the source's hidden name
     * during the delete, then Files is closed: that file is never renamed
     * to a visible "kept" name (it is not the move's source; finding 1). */
    fw_undo_empty();
    fw_files_fresh();
    fw_file("/home/user/x1/sa.txt", "sa");
    fw_klog_clear();
    fw_xmove_begin();
    CHECK(fw_poll_move_del(200) && fa_m->walk.done == 0);
    CHECK_EQ(vfs_unlink(&fw_vfs, fw_vfs.root, "/home/user/x1/.madire-move-del-1"), 0);
    fw_file("/home/user/x1/.madire-move-del-1", "mine");
    fw_files_close();
    CHECK(fa_job == FA_JOB_NONE);
    CHECK(fw_cat("/home/user/x1/.madire-move-del-1", head, sizeof(head)) == 4 && strcmp(head, "mine") == 0);
    CHECK(!fw_exists("/home/user/x1/sa.txt (kept by move)") && !fw_exists("/home/user/x1/sa.txt (partial copy by move)"));
    CHECK(fw_cat("/home/user/x2/sa.txt", head, sizeof(head)) == 2);
    files_app_open();
    fw_settle();
    (void)vfs_unlink(&fw_vfs, fw_vfs.root, "/home/user/x1/.madire-move-del-1");
    (void)vfs_unlink(&fw_vfs, fw_vfs.root, "/home/user/x2/sa.txt");

    /* Closed after part of the source was deleted: what is left is partial
     * (the owner's decision 1): "(partial copy by move)", the log says to
     * check it before deleting it. */
    fw_undo_empty();
    fw_files_fresh();
    fw_dir("/home/user/x1/SP");
    fw_dir("/home/user/x1/SP/In");
    fw_file("/home/user/x1/SP/In/q.txt", "qqq");
    fw_file("/home/user/x1/SP/top.txt", "top");
    fw_klog_clear();
    fw_xmove_begin();
    CHECK(fw_poll_move_del(200));
    for (int i = 0; i < 50 && fa_job == FA_JOB_PASTE && fa_step == FA_ST_MDEL && fa_m->walk.done == 0; i++)
        files_app_poll(++fw_now);
    CHECK(fa_job == FA_JOB_PASTE && fa_step == FA_ST_MDEL && fa_m->walk.done > 0);
    fw_files_close();
    CHECK(fa_job == FA_JOB_NONE);
    CHECK(fw_exists("/home/user/x1/SP (partial copy by move)") && !fw_exists("/home/user/x1/SP (kept by move)"));
    CHECK(fw_cat("/home/user/x2/SP/In/q.txt", head, sizeof(head)) == 3 && fw_exists("/home/user/x2/SP/top.txt"));
    CHECK(!fw_exists("/home/user/x1/SP") && !fw_exists("/home/user/x1/.madire-move-del-1"));
    CHECK(fw_klog_has("Files: move: 'SP' is moved, but its old copy could not be removed ("));
    CHECK(fw_klog_has("kept '/home/user/x1/SP (partial copy by move)': it may hold changes made during the move. "
                      "Check it before deleting it."));
    files_app_open();
    fw_settle();
    fw_fk_top = "SP";
    fw_mk_top = "SP";
    fw_fk_rm("/home/user/x1/SP (partial copy by move)", true);
    fw_fk_rm("/home/user/x2/SP", true);
}

/* S3b, no window open: a Files item cut, Files closed, Ctrl+V on the
 * desktop (a move from x1 into the Desktop folder, another filesystem);
 * another program writes into the item during the copy: skipped, the item
 * untouched, the desktop's dialog says so. */
static void test_move_xfs_desk(void)
{
    char head[4];
    fw_xfs_mount();
    fw_undo_empty();
    fw_files_fresh();
    fw_bigfile("/home/user/x1/dk.txt", 9000);
    fw_go("/home/user/x1");
    CHECK(fw_select("dk.txt"));
    fw_ctrl('x');
    fw_files_close();
    files_app_desk_focus();
    fw_desk_settle();
    fw_klog_clear();
    CHECK(fw_desk_key(KEY_CHAR, 'v', KEY_CTRL));
    CHECK(fa_job == FA_JOB_PASTE && fa_jdesk_dst);
    CHECK(fw_poll_paste_copying(40));
    fw_overwrite("/home/user/x1/dk.txt", 'c', 9000);
    for (int k = 0; k < 4000 && fa_job != FA_JOB_NONE; k++)
        files_app_poll(++fw_now);
    CHECK(fa_job == FA_JOB_NONE);
    CHECK(fw_cat("/home/user/x1/dk.txt", head, sizeof(head)) == 3 && head[0] == 'c');
    CHECK(!fw_exists("/home/user/Desktop/dk.txt") && !fw_exists("/home/user/Desktop/.madire-move-1"));
    CHECK(fw_klog_has("Files: move: 'dk.txt' skipped: it changed during the copy"));
    /* The dialog's three lines hold the item and its fate (the log line is
     * cut there, as undo's: a backlog row). */
    CHECK(files_app_dialog_open() && fa_dlg == FA_DLG_MESSAGE &&
          strcmp(fa_dlg_l1, "'dk.txt' was not moved: it changed") == 0 &&
          strcmp(fa_dlg_l2, "during the move. It stays where it") == 0 &&
          strncmp(fa_dlg_l3, "was; nothing was deleted.", 25) == 0);
    /* 1.6a S3c (written first): the cut kept on the desktop too; the
     * dialog's text unchanged (the sentence is Files' panel's alone). */
    fw_clip_is("/home/user/x1/dk.txt", NULL);
    CHECK(strcmp(fa_dlg_l3, "was; nothing was deleted. The full l...") == 0);   /* S3c-m9: not "Paste agai..." */
    if (files_app_dialog_open()) {
        CHECK(files_app_dialog_key(KEY_ENTER, true));
        files_app_dialog_key(KEY_ENTER, false);
    }
    CHECK(!files_app_dialog_open());
    fw_desk_settle();
    /* 1.6a S3c (the owner's mixed case, no window open): dk.txt changed
     * during its copy, then z0.txt moved: the cut keeps dk.txt alone. */
    files_app_open();
    fw_settle();
    fw_file("/home/user/x1/z0.txt", "zero\n");
    (void)vfs_unlink(&fw_vfs, fw_vfs.root, "/home/user/x1/dk.txt");
    fw_bigfile("/home/user/x1/dk.txt", 5000);  /* two chunks (the Desktop's filesystem is small here) */
    fw_go("/home/user/x1");
    fw_ctrl('a');
    CHECK_EQ(fa_nsel(), 2);
    fw_ctrl('x');
    fw_files_close();
    files_app_desk_focus();
    fw_desk_settle();
    fw_klog_clear();
    CHECK(fw_desk_key(KEY_CHAR, 'v', KEY_CTRL));
    CHECK(fw_poll_mcopy("/home/user/x1/dk.txt", true, 200));
    fw_overwrite("/home/user/x1/dk.txt", 'e', 5000);
    for (int k = 0; k < 4000 && fa_job != FA_JOB_NONE; k++)
        files_app_poll(++fw_now);
    CHECK(fa_job == FA_JOB_NONE);
    CHECK(fw_exists("/home/user/Desktop/z0.txt") && !fw_exists("/home/user/x1/z0.txt"));
    CHECK(fw_cat("/home/user/x1/dk.txt", head, sizeof(head)) == 3 && head[0] == 'e');
    CHECK(!fw_exists("/home/user/Desktop/dk.txt"));
    fw_clip_is("/home/user/x1/dk.txt", NULL);
    CHECK(fw_klog_has("Files: the cut is kept: 1 items were not moved (paste again to retry them)"));
    if (files_app_dialog_open()) {
        CHECK(files_app_dialog_key(KEY_ENTER, true));
        files_app_dialog_key(KEY_ENTER, false);
    }
    CHECK(!files_app_dialog_open());
    fw_desk_settle();
    (void)vfs_unlink(&fw_vfs, fw_vfs.root, "/home/user/Desktop/z0.txt");
    (void)vfs_unlink(&fw_vfs, fw_vfs.root, "/home/user/x1/dk.txt");
    files_app_open();
    fw_settle();
}

/* F3 (written first): a plain copy into x2;
 * between two of its chunks another program puts its own file under the
 * copy's name: the copy never writes into that file and never removes it
 * (the copy stops, said); then the same swap followed by Files closed (the
 * partial copy's removal): the other file stays. */
static void test_copy_swapped_file(void)
{
    char buf[16];
    fw_xfs_mount();
    fw_undo_empty();
    fw_files_fresh();
    fw_bigfile("/home/user/x1/f3.txt", 9000);
    fw_go("/home/user/x1");
    CHECK(fw_select("f3.txt"));
    fw_ctrl('c');
    fw_go("/home/user/x2");
    fw_ctrl('v');
    CHECK(fw_poll_paste_copying(40));
    CHECK(strcmp(fa_m->walk.dst, "/home/user/x2/f3.txt") == 0);
    CHECK_EQ(vfs_unlink(&fw_vfs, fw_vfs.root, "/home/user/x2/f3.txt"), 0);
    fw_file("/home/user/x2/f3.txt", "mine");
    fw_settle();
    bool same = fw_cat("/home/user/x2/f3.txt", buf, sizeof(buf)) == 4 && strcmp(buf, "mine") == 0;
    CHECK(same);
    if (!same)
        printf("  F3: the other program's f3.txt was written into or removed by the copy (size %lld)\n",
               (long long)fw_size("/home/user/x2/f3.txt"));
    CHECK(strcmp(fa_m->status, "Can't paste 'f3.txt': another program changed it.") == 0);
    CHECK_EQ(fw_size("/home/user/x1/f3.txt"), 9000);
    (void)vfs_unlink(&fw_vfs, fw_vfs.root, "/home/user/x2/f3.txt");
    /* Files closed right after the swap. */
    fw_go("/home/user/x1");
    CHECK(fw_select("f3.txt"));
    fw_ctrl('c');
    fw_go("/home/user/x2");
    fw_ctrl('v');
    CHECK(fw_poll_paste_copying(40));
    CHECK_EQ(vfs_unlink(&fw_vfs, fw_vfs.root, "/home/user/x2/f3.txt"), 0);
    fw_file("/home/user/x2/f3.txt", "mine");
    fw_files_close();                   /* the window manager closed it */
    CHECK(fa_job == FA_JOB_NONE);
    same = fw_cat("/home/user/x2/f3.txt", buf, sizeof(buf)) == 4 && strcmp(buf, "mine") == 0;
    CHECK(same);
    if (!same)
        printf("  F3: Files closed: the other program's f3.txt was removed as the partial copy\n");
    files_app_open();
    fw_settle();
    (void)vfs_unlink(&fw_vfs, fw_vfs.root, "/home/user/x2/f3.txt");
    (void)vfs_unlink(&fw_vfs, fw_vfs.root, "/home/user/x1/f3.txt");
}

/* 1.6a D1, review F1 (the owner's decision of 27 Dec 2026, data safety):
 * readings of the Desktop folder that fail (the folder renamed away: not
 * found; a file in its place: not a folder) leave the icons' places alone:
 * the cells, the places and the layout file stay as they were, nothing is
 * saved or moved meanwhile, and the first reading that succeeds takes the
 * places from the file again. Review F3 (option (a)): a later version's
 * file is refused, moves are not saved, the file is never touched. */
static void test_desk_places_kept(void)
{
    static char was[4096], now[4096];
    uint16_t cells[DESK_ICONS_MAX];
    fw_desk_fresh();
    uint32_t n0 = fa_di.n, cols = fa_di.cols, rows = fa_di.rows;
    CHECK(n0 >= 3 && cols > 1 && rows > 1);
    /* Places in use: the Trash at the bottom right, saved. */
    fa_d->lay_on = true;
    fa_d->lay_want[0] = desk_layout_cell_place(fa_di.size, cols - 1u, rows - 1u);
    fa_lay_arrange();
    CHECK_EQ(fa_d->lay_cell[0], (cols - 1u) * rows + rows - 1u);
    fw_klog_clear();
    CHECK_EQ(fa_lay_save("a test"), 0);
    CHECK(fw_klog_has("Files: desktop: the icon places saved (a test): "));
    int64_t lw = fw_cat(DESK_LAYOUT_FILE, was, sizeof(was));
    CHECK(lw > 24 && strncmp(was, DESK_LAYOUT_HEAD2 "\n", 24) == 0);       /* 1.6a D2: version 2 (was 1) */
    for (uint32_t i = 0; i < DESK_ICONS_MAX; i++)
        cells[i] = fa_d->lay_cell[i];
    /* The folder renamed away (here through the filesystem; the Console
     * cannot move it, a system folder): the reading fails. */
    CHECK_EQ(vfs_rename(&fw_vfs, fw_vfs.root, "/home/user/Desktop", fw_vfs.root, "/home/user/D2"), 0);
    fw_klog_clear();
    files_app_desk_focus();
    fw_desk_settle();
    CHECK_EQ(fa_di.n, 1);
    CHECK(!fa_d->lay_read && fa_d->lay_on);
    CHECK(fw_klog_has("Files: desktop: the Desktop folder could not be read: the icon places kept"));
    CHECK(!fw_klog_has("the icon places saved"));
    CHECK_EQ(fa_d->lay_cell[0], cells[0]);
    CHECK_EQ(fw_cat(DESK_LAYOUT_FILE, now, sizeof(now)), lw);
    CHECK(strcmp(now, was) == 0);
    /* Meanwhile: a save writes nothing, a move of the Trash moves nothing. */
    fw_klog_clear();
    CHECK_EQ(fa_lay_save("a test"), 0);
    CHECK(fw_klog_has("Files: desktop: the icon places not saved (a test): the Desktop folder could not be read"));
    fa_di.sel[0] = 1;
    fa_d->lay_held = 0;
    fa_d->lay_grab_x = fa_d->lay_grab_y = 0;
    fa_lay_move(fa_di.area.x + 30, fa_di.area.y + 30);
    CHECK(fw_klog_has("Files: desktop: the Desktop folder could not be read: nothing moved"));
    CHECK(fw_dlg_says("Icons not moved: the Desktop folder can't be read."));      /* 1.6a D2 (item K) */
    CHECK(files_app_dialog_open() && files_app_dialog_key(KEY_ESC, true));
    CHECK_EQ(fa_d->lay_cell[0], cells[0]);
    fa_di.sel[0] = 0;
    fa_d->lay_held = -1;
    /* A file in its place: not a folder, the same. */
    fw_file("/home/user/Desktop", "x\n");
    files_app_desk_focus();
    fw_desk_settle();
    CHECK_EQ(fa_di.n, 1);
    CHECK(!fa_d->lay_read);
    CHECK_EQ(fa_d->lay_cell[0], cells[0]);
    CHECK_EQ(fw_cat(DESK_LAYOUT_FILE, now, sizeof(now)), lw);
    CHECK(strcmp(now, was) == 0);
    /* The folder back: its places read from the file again, as before. */
    CHECK_EQ(vfs_unlink(&fw_vfs, fw_vfs.root, "/home/user/Desktop"), 0);
    CHECK_EQ(vfs_rename(&fw_vfs, fw_vfs.root, "/home/user/D2", fw_vfs.root, "/home/user/Desktop"), 0);
    fw_klog_clear();
    files_app_desk_focus();
    fw_desk_settle();
    CHECK(fa_d->lay_read && fa_d->lay_on);
    CHECK(fw_klog_has("Files: desktop: icon places read from " DESK_LAYOUT_FILE));
    CHECK(!fw_klog_has("the icon places saved"));
    CHECK_EQ(fa_di.n, n0);
    for (uint32_t i = 0; i < n0; i++)
        CHECK_EQ(fa_d->lay_cell[i], cells[i]);
    CHECK_EQ(fw_cat(DESK_LAYOUT_FILE, now, sizeof(now)), lw);
    CHECK(strcmp(now, was) == 0);
    /* The test option deskfail (files_app.h; desktop.c passes kernel.c's
     * boot word on, part 10's P1 boots with it): off,
     * FA_DESKFAIL_FILE changes nothing; on, each reading fails while it
     * exists (an I/O error), the places kept; removed, read back again. */
    if (!fw_exists("/tmp"))
        fw_dir("/tmp");
    fw_file(FA_DESKFAIL_FILE, "x\n");
    fw_klog_clear();
    files_app_desk_focus();
    fw_desk_settle();
    CHECK(fa_d->lay_read && fa_di.n == n0);
    CHECK(!fw_klog_has("test option deskfail"));
    files_app_deskfail_option(true);
    fw_klog_clear();
    files_app_desk_focus();
    fw_desk_settle();
    CHECK(fw_klog_has("Files: desktop: test option deskfail: the reading fails (" FA_DESKFAIL_FILE " exists)"));
    CHECK(fw_klog_has("Files: desktop: the Desktop folder could not be read: the icon places kept"));
    CHECK(!fw_klog_has("the icon places saved"));
    CHECK(!fa_d->lay_read && fa_di.n == 1 && fa_d->lay_cell[0] == cells[0]);
    CHECK_EQ(vfs_unlink(&fw_vfs, fw_vfs.root, FA_DESKFAIL_FILE), 0);
    fw_klog_clear();
    files_app_desk_focus();
    fw_desk_settle();
    CHECK(fa_d->lay_read && fa_d->lay_on && fa_di.n == n0);
    CHECK(!fw_klog_has("test option deskfail"));
    for (uint32_t i = 0; i < n0; i++)
        CHECK_EQ(fa_d->lay_cell[i], cells[i]);
    CHECK_EQ(fw_cat(DESK_LAYOUT_FILE, now, sizeof(now)), lw);
    CHECK(strcmp(now, was) == 0);
    /* F1: the Trash moved, then Ctrl+Z while a reading fails: nothing
     * moves, the Move stays the newest record; after a good reading the
     * undo puts the Trash back. */
    struct desk_place to = desk_layout_cell_place(fa_di.size, cols - 2u, rows - 1u);
    fa_di.sel[0] = 1;
    fa_d->lay_held = 0;
    fa_d->lay_grab_x = fa_d->lay_grab_y = 0;
    fw_klog_clear();
    fa_lay_move(fa_di.area.x + to.x, fa_di.area.y + to.y);
    CHECK(fw_klog_has("Files: desktop: 1 icon moved ('Trash' to column "));
    uint16_t moved_cell = fa_d->lay_cell[0];
    CHECK(moved_cell != cells[0]);
    fa_di.sel[0] = 0;
    fa_d->lay_held = -1;
    int32_t top = undo_top(&fa_u->hist, UNDO_L_UNDO);
    CHECK(top >= 0);
    fw_file(FA_DESKFAIL_FILE, "x\n");
    files_app_desk_focus();
    fw_desk_settle();
    CHECK(!fa_d->lay_read);
    fw_klog_clear();
    fa_undo_start(false, true);
    CHECK(fw_klog_has("Files: undo: the Desktop folder could not be read: nothing moved (the Move kept)"));
    CHECK(fw_dlg_says("Icons not moved: the Desktop folder can't be read."));      /* 1.6a D2 (item K) */
    CHECK(files_app_dialog_open() && files_app_dialog_key(KEY_ESC, true));
    CHECK_EQ(undo_top(&fa_u->hist, UNDO_L_UNDO), top);
    CHECK_EQ(fa_d->lay_cell[0], moved_cell);
    CHECK_EQ(vfs_unlink(&fw_vfs, fw_vfs.root, FA_DESKFAIL_FILE), 0);
    files_app_desk_focus();
    fw_desk_settle();
    CHECK(fa_d->lay_read && fa_d->lay_cell[0] == moved_cell);
    fw_klog_clear();
    fa_undo_start(false, true);
    CHECK(fw_klog_has("Files: undo: Move of icons: 1 put back, 0 left out; no file touched"));
    CHECK_EQ(fa_d->lay_cell[0], cells[0]);
    files_app_deskfail_option(false);
    /* Review F7: the Trash and another icon dragged onto a file's icon: the
     * drop is refused (not a folder), so "the Trash icon stays" is not said. */
    int32_t file_i = -1, other_i = -1;
    for (uint32_t i = 1; i < fa_di.n; i++) {
        if (file_i < 0 && fa_d->ditems[i - 1].icon == UI_ICON_TEXTFILE)
            file_i = (int32_t)i;
        else if (other_i < 0)
            other_i = (int32_t)i;
    }
    CHECK(file_i > 0 && other_i > 0);
    if (file_i > 0 && other_i > 0) {
        files_app_desk_space();
        fa_di.sel[0] = fa_di.sel[other_i] = 1;
        fw_klog_clear();
        fw_desk_drag(other_i, file_i, 0);
        fw_desk_settle();
        CHECK(fw_klog_has("Files: drop refused (not a folder): nothing changed"));
        CHECK(!fw_klog_has("the Trash icon stays"));
        files_app_desk_space();
    }
    /* Review F6: a place kept off the grid (here off this screen, so
     * never frozen to a cell) is written snapped to its cell's top left. */
    struct desk_place keep0 = fa_d->lay_want[0];
    fa_d->lay_want[0] = (struct desk_place){ 16000, 16001 };
    fw_klog_clear();
    CHECK_EQ(fa_lay_save("a test"), 0);
    CHECK(fw_cat(DESK_LAYOUT_FILE, now, sizeof(now)) > 0);
    CHECK(strstr(now, "\n16034 16030 /trash\n") != NULL);
    fa_d->lay_want[0] = keep0;
    /* The owner's guard (27 Dec 2026): the new file read back before it
     * replaces the old one; a writer's fault (fw_wover: two places in one
     * cell) never replaces it: the old file kept, no .new left. */
    CHECK_EQ(fa_lay_save("a test"), 0);
    int64_t lg = fw_cat(DESK_LAYOUT_FILE, was, sizeof(was));
    CHECK(lg > 24);
    fw_wover = true;
    fw_klog_clear();
    CHECK(fa_lay_save("a test") != 0);
    fw_wover = false;
    if (files_app_dialog_open())                /* the third review: the usual message */
        CHECK(files_app_dialog_key(KEY_ESC, true));
    CHECK(fw_klog_has("Files: desktop: layout not saved: the new file failed its check (two icons in one place)"));
    CHECK(!fw_klog_has("the icon places saved"));
    CHECK_EQ(fw_cat(DESK_LAYOUT_FILE, now, sizeof(now)), lg);
    CHECK(strcmp(now, was) == 0);
    CHECK(!fw_exists(DESK_LAYOUT_FILE_NEW));
    /* Review B: places in use, the file removed, a failed reading, then a
     * good one: no file, so no place of before is kept: packed again. */
    CHECK(fa_d->lay_on && fa_d->lay_cell[0] == cells[0] && cells[0] != 0);
    CHECK_EQ(vfs_unlink(&fw_vfs, fw_vfs.root, DESK_LAYOUT_FILE), 0);
    files_app_deskfail_option(true);
    fw_file(FA_DESKFAIL_FILE, "x\n");
    files_app_desk_focus();
    fw_desk_settle();
    CHECK(!fa_d->lay_read);
    CHECK_EQ(vfs_unlink(&fw_vfs, fw_vfs.root, FA_DESKFAIL_FILE), 0);
    files_app_desk_focus();
    fw_desk_settle();
    CHECK(fa_d->lay_read && !fa_d->lay_on && fa_di.n == n0);
    for (uint32_t i = 0; i < n0; i++)
        CHECK_EQ(fa_d->lay_cell[i], i);
    /* Review C: a drop of Files' items pending, a failed reading, a good
     * one, then a new item: packed, never at the old drop's place. */
    fa_d->lay_drop = true;
    fa_d->lay_drop_end = fa_d->lay_drop_last = false;
    fa_d->lay_drop_at = desk_layout_cell_place(fa_di.size, cols - 1u, 0);
    fw_file(FA_DESKFAIL_FILE, "x\n");
    files_app_desk_focus();
    fw_desk_settle();
    CHECK(!fa_d->lay_read && !fa_d->lay_drop);
    fa_d->lay_drop = true;                      /* as if the drop came during the failure */
    CHECK_EQ(vfs_unlink(&fw_vfs, fw_vfs.root, FA_DESKFAIL_FILE), 0);
    files_app_desk_focus();
    fw_desk_settle();
    CHECK(fa_d->lay_read && !fa_d->lay_drop && !fa_d->lay_on);
    fw_file("/home/user/Desktop/zz-c.txt", "c\n");
    fw_klog_clear();
    files_app_desk_focus();
    fw_desk_settle();
    CHECK(!fa_d->lay_on && fa_di.n == n0 + 1u);
    CHECK(!fw_klog_has("items dropped on the desktop"));
    for (uint32_t i = 0; i < fa_di.n; i++)
        CHECK_EQ(fa_d->lay_cell[i], i);
    CHECK_EQ(vfs_unlink(&fw_vfs, fw_vfs.root, "/home/user/Desktop/zz-c.txt"), 0);
    files_app_desk_focus();
    fw_desk_settle();
    files_app_deskfail_option(false);
    /* Review D: a file that cannot be read whole (an I/O error; a short
     * read) is refused for this boot and never written over. */
    static const char d_file[] = DESK_LAYOUT_HEAD "\n20 22 /trash\n";
    for (int k = 0; k < 2; k++) {
        fw_file(DESK_LAYOUT_FILE, d_file);
        fa_d->lay_read = false;
        fw_reio = k == 0;
        fw_rzero = k == 1;
        fw_klog_clear();
        files_app_desk_focus();
        fw_desk_settle();
        fw_reio = fw_rzero = false;
        CHECK(fa_d->lay_read && !fa_d->lay_on && fa_d->lay_keep == FA_KEEP_UNREAD);
        CHECK(fw_klog_has(k == 0 ? "Files: desktop: the icon places file was refused (a disk error occurred): the "
                                   "icons arranged"
                                 : "Files: desktop: the icon places file was refused (read 0 of 37 bytes): the "
                                   "icons arranged"));
        fa_d->lay_on = true;                    /* as after a move */
        fw_klog_clear();
        CHECK_EQ(fa_lay_save("a move"), 0);
        CHECK(fw_klog_has("Files: desktop: the icon places not saved (a move): the file could not be read whole, "
                          "it is kept"));
        /* 1.6a S4c-2 (F4, the owner's decision): said too (it was only logged) */
        CHECK(fw_dlg_says("Icon places are not being saved. Can't read: " DESK_LAYOUT_FILE
                          " Move it to the Trash or a folder to save again."));
        CHECK(files_app_dialog_key(KEY_ESC, true));
        fa_d->lay_said = 0;
        CHECK(fw_cat(DESK_LAYOUT_FILE, now, sizeof(now)) > 0);
        CHECK(strcmp(now, d_file) == 0);
        fa_d->lay_on = false;
        CHECK_EQ(vfs_unlink(&fw_vfs, fw_vfs.root, DESK_LAYOUT_FILE), 0);
    }
    /* Review E: a later version's file too big to read is kept too. 1.6a
     * S4c-2 (R-26): one of this version too big is kept as well (it was
     * replaced by the next save), and the message says what to do. */
    static char e_file[40000];
    for (int k = 0; k < 2; k++) {
        memset(e_file, 'x', sizeof(e_file) - 1u);
        e_file[sizeof(e_file) - 1u] = '\0';
        memcpy(e_file, k == 0 ? "madire-desktop-layout 3\n" : DESK_LAYOUT_HEAD "\n", 24);       /* 1.6a D2: 3 (was 2) */
        struct vnode *en = NULL;                /* written in pieces: one write takes 12 KiB at most */
        CHECK_EQ(vfs_create(&fw_vfs, fw_vfs.root, DESK_LAYOUT_FILE, VNODE_FILE, 0644, &en), 0);
        for (uint64_t o = 0; en && o < sizeof(e_file) - 1u; o += 4096u) {
            uint64_t m = sizeof(e_file) - 1u - o < 4096u ? sizeof(e_file) - 1u - o : 4096u;
            CHECK_EQ(vfs_write(&fw_vfs, en, o, e_file + o, m), (int64_t)m);
        }
        fa_d->lay_read = false;
        fw_klog_clear();
        files_app_desk_focus();
        fw_desk_settle();
        CHECK(fw_klog_has("Files: desktop: the icon places file was refused (too big): the icons arranged"));
        CHECK(fa_d->lay_read && !fa_d->lay_on && fa_d->lay_keep == (k == 0 ? FA_KEEP_LATER : FA_KEEP_BIG));
        fa_d->lay_on = true;
        fw_klog_clear();
        CHECK_EQ(fa_lay_save("a move"), 0);
        CHECK(fw_klog_has(k == 0 ? "Files: desktop: the icon places not saved (a move): a later version's file is kept"
                                 : "Files: desktop: the icon places not saved (a move): the damaged file is too big to "
                                   "copy, it is kept"));
        struct vnode *ev = NULL;
        CHECK_EQ(vfs_lookup(&fw_vfs, fw_vfs.root, DESK_LAYOUT_FILE, &ev), 0);
        if (ev)
            CHECK_EQ(ev->size, sizeof(e_file) - 1u);    /* kept whole */
        CHECK(!fw_exists(DESK_LAYOUT_DAMAGED));
        CHECK(files_app_dialog_open() == (k == 1));
        if (k == 1)
            CHECK(files_app_dialog_key(KEY_ESC, true));
        fa_d->lay_said = false;
        fa_d->lay_on = false;
        CHECK_EQ(vfs_unlink(&fw_vfs, fw_vfs.root, DESK_LAYOUT_FILE), 0);
    }
    /* F3: a later version's file, read at the next first reading: refused,
     * kept; a save then touches nothing. */
    CHECK(!fw_exists(DESK_LAYOUT_FILE));        /* removed by review E's case */
    fw_file(DESK_LAYOUT_FILE, "madire-desktop-layout 3\nanything at all\n");
    fa_d->lay_read = false;
    fw_klog_clear();
    files_app_desk_focus();
    fw_desk_settle();
    CHECK(fa_d->lay_read && !fa_d->lay_on && fa_d->lay_keep == FA_KEEP_LATER);
    CHECK(fw_klog_has("Files: desktop: the icon places file was refused (a later version): the icons arranged"));
    fa_d->lay_on = true;                        /* as after a move */
    fw_klog_clear();
    CHECK_EQ(fa_lay_save("a move"), 0);
    CHECK(fw_klog_has("Files: desktop: the icon places not saved (a move): a later version's file is kept"));
    CHECK(fw_cat(DESK_LAYOUT_FILE, now, sizeof(now)) > 0);
    CHECK(strcmp(now, "madire-desktop-layout 3\nanything at all\n") == 0);
    CHECK(!fw_exists(DESK_LAYOUT_FILE_NEW));
    /* The places as the earlier cases found them: none, no file. */
    CHECK_EQ(vfs_unlink(&fw_vfs, fw_vfs.root, DESK_LAYOUT_FILE), 0);
    fa_d->lay_on = false;
    fa_d->lay_keep = FA_KEEP_NONE;
    for (uint32_t i = 0; i < DESK_ICONS_MAX; i++)
        fa_d->lay_want[i] = (struct desk_place){ -1, -1 };
    fa_lay_arrange();
}

/* 1.6a D1, the second review's A and G (the owner's decisions of 27 Dec
 * 2026): a desktop with more items than cells. A: zzz.txt moved (places in
 * use), then pushed off the screen by items that sort before it, its place
 * now under a shown icon: the save writes the icons shown first and leaves
 * zzz.txt's place out ("on another icon's place"), so the file reads back
 * whole. G: Ctrl+Z of zzz.txt's move puts its place back though it is not
 * shown ("1 put back", never "removed since"). */
static void test_desk_full(void)
{
    static char text[8192];
    static struct desk_layout_parse tp;
    char nm[96];
    fw_file("/home/user/Desktop/zzz.txt", "");
    fw_desk_fresh();
    uint32_t cols = fa_di.cols, rows = fa_di.rows, cells = cols * rows;
    int32_t z = fw_desk_icon("zzz.txt");
    CHECK(z > 0 && !fa_d->lay_on && fa_di.n < cells);
    if (z <= 0)
        return;
    struct desk_place before = desk_layout_cell_place(fa_di.size, fa_d->lay_cell[z] / rows, fa_d->lay_cell[z] % rows);
    struct desk_place to = desk_layout_cell_place(fa_di.size, cols - 1u, 0);
    fa_di.sel[z] = 1;
    fa_d->lay_held = z;
    fa_d->lay_grab_x = fa_d->lay_grab_y = 0;
    fw_klog_clear();
    fa_lay_move(fa_di.area.x + to.x, fa_di.area.y + to.y);
    CHECK(fw_klog_has("Files: desktop: 1 icon moved ('zzz.txt' to column "));
    fa_di.sel[z] = 0;
    fa_d->lay_held = -1;
    for (uint32_t i = 0; i < cells; i++) {
        ksnprintf(nm, sizeof(nm), "/home/user/Desktop/f%03u.txt", i);
        fw_file(nm, "");
    }
    fw_klog_clear();
    files_app_desk_focus();
    fw_desk_settle();
    CHECK_EQ(fa_di.n, cells);
    int32_t zi = fa_lay_find(fa_dfolder(), "zzz.txt", 7);
    CHECK(zi >= (int32_t)fa_di.n);
    /* Every icon got a place at the move, and every cell is in use now:
     * each one not shown that has a place (zzz.txt among them; the new
     * files not shown have none) is left out. */
    uint32_t hidden = 0;
    CHECK(fa_dfolder()->n + 1u <= DESK_ICONS_MAX);
    for (uint32_t i = fa_di.n; i <= fa_dfolder()->n && i < DESK_ICONS_MAX; i++)
        hidden += fa_d->lay_want[i].x >= 0;
    CHECK(hidden >= 1u && fa_d->lay_want[zi].x == to.x && fa_d->lay_want[zi].y == to.y);
    ksnprintf(nm, sizeof(nm), "Files: desktop: %u icon place%s not saved (on another icon's place)", hidden,
              hidden == 1u ? "" : "s");
    CHECK(fw_klog_has(nm));
    CHECK(fw_klog_has("Files: desktop: the icon places saved (the Desktop folder changed): "));
    CHECK(!fw_klog_has("layout not saved"));
    int64_t tl = fw_cat(DESK_LAYOUT_FILE, text, sizeof(text));
    CHECK(tl > 24);
    desk_layout_parse_init(&tp);
    CHECK_EQ(desk_layout_parse_feed(&tp, text, tl > 0 ? (uint32_t)tl : 0u, 0, 0), DESK_LAYOUT_OK);
    CHECK_EQ(desk_layout_parse_end(&tp, 0, 0), DESK_LAYOUT_OK);
    CHECK(strstr(text, " zzz.txt\n") == NULL);
    /* G. */
    fw_klog_clear();
    fa_undo_start(false, true);
    CHECK(fw_klog_has("Files: undo: Move of icons: 1 put back, 0 left out; no file touched"));
    CHECK(!fw_klog_has("removed since"));
    zi = fa_lay_find(fa_dfolder(), "zzz.txt", 7);
    CHECK(zi >= 0 && fa_d->lay_want[zi].x == before.x && fa_d->lay_want[zi].y == before.y);
    /* As the earlier cases found it: no places, no file. */
    for (uint32_t i = 0; i < cells; i++) {
        ksnprintf(nm, sizeof(nm), "/home/user/Desktop/f%03u.txt", i);
        CHECK_EQ(vfs_unlink(&fw_vfs, fw_vfs.root, nm), 0);
    }
    CHECK_EQ(vfs_unlink(&fw_vfs, fw_vfs.root, "/home/user/Desktop/zzz.txt"), 0);
    CHECK_EQ(vfs_unlink(&fw_vfs, fw_vfs.root, DESK_LAYOUT_FILE), 0);
    fa_d->lay_on = false;
    for (uint32_t i = 0; i < DESK_ICONS_MAX; i++)
        fa_d->lay_want[i] = (struct desk_place){ -1, -1 };
    files_app_desk_focus();
    fw_desk_settle();
}

/* A later version's (or any) layout file of n bytes (s, any length),
 * written in pieces: one write takes 12 KiB at most. */
static void fw_lay_file(const char *s, uint64_t n)
{
    struct vnode *en = NULL;
    CHECK_EQ(vfs_create(&fw_vfs, fw_vfs.root, DESK_LAYOUT_FILE, VNODE_FILE, 0644, &en), 0);
    for (uint64_t o = 0; en && o < n; o += 4096u) {
        uint64_t m = n - o < 4096u ? n - o : 4096u;
        CHECK_EQ(vfs_write(&fw_vfs, en, o, s + o, m), (int64_t)m);
    }
}

/* 1.6a D1, the third review (the owner's decisions of 27 Dec 2026): the
 * guard's every condition through the usual error path (its message and
 * logs); a name over 255 bytes said in its own words; the save waits
 * while an action runs and is made when it ends; a too-big later version's
 * file whose first chunk comes back short is kept; review E beyond a file
 * too big, and the version rule (a version-1 line with a carriage return
 * or a space is damaged, replaced). */
static void test_desk_third(void)
{
    static char was[8192], now[8192], big[40000], msg[160];
    fw_desk_fresh();
    uint32_t cols = fa_di.cols, rows = fa_di.rows;
    CHECK(fa_d->lay_read && !fa_d->lay_on && !fw_exists(DESK_LAYOUT_FILE) && fa_di.n >= 2);
    struct desk_place to = desk_layout_cell_place(fa_di.size, cols - 1u, rows - 1u);
    fa_di.sel[0] = 1;
    fa_d->lay_held = 0;
    fa_d->lay_grab_x = fa_d->lay_grab_y = 0;
    fw_klog_clear();
    fa_lay_move(fa_di.area.x + to.x, fa_di.area.y + to.y);
    fa_di.sel[0] = 0;
    fa_d->lay_held = -1;
    CHECK(fa_d->lay_on && fw_klog_has("Files: desktop: the icon places saved (a move): "));
    int64_t lg = fw_cat(DESK_LAYOUT_FILE, was, sizeof(was));
    CHECK(lg > 24);
    /* The guard: a writer's fault, a read fault, a short read back, a size
     * not as written: each its own reason; the old file kept, no .new; the
     * usual message and log. */
    static const char *const bad[] = { "two icons in one place", "a disk error occurred", "not read whole",
                                       "not the size written" };
    for (int k = 0; k < 4; k++) {
        fa_d->lay_said = false;
        fw_wover = k == 0;
        fw_reio = k == 1;
        fw_rzero = k == 2;
        fw_rback = true;        /* 1.6a S4c-2 (F1): the new file's reading fails, not the old one's (then kept, F4) */
        fw_wdrop = k == 3;
        fw_klog_clear();
        int sr = fa_lay_save("a test");
        fw_wover = fw_reio = fw_rzero = fw_rback = fw_wdrop = false;
        CHECK(sr != 0);
        ksnprintf(msg, sizeof(msg), "Files: desktop: layout not saved: the new file failed its check (%s)", bad[k]);
        CHECK(fw_klog_has(msg));
        CHECK(fw_klog_has("Files: desktop: the icon places not saved (a test): the new file failed its check: kept "
                          "until the power-off"));
        CHECK(fw_dlg_says("Icon places not saved: the new file failed its check."));
        CHECK(files_app_dialog_open());         /* 1.6a D2: checked (was closed only if open) */
        CHECK(files_app_dialog_key(KEY_ESC, true));
        CHECK_EQ(fw_cat(DESK_LAYOUT_FILE, now, sizeof(now)), lg);
        CHECK(strcmp(now, was) == 0);
        CHECK(!fw_exists(DESK_LAYOUT_FILE_NEW));
    }
    /* A name over 255 bytes (no filesystem makes one: the first item's
     * length set for the case): its place not saved, in its own words. */
    struct files_folder *df = fa_dfolder();
    uint16_t keep_len = df->e[0].name_len;
    df->e[0].name_len = 300;
    fw_klog_clear();
    CHECK_EQ(fa_lay_save("a test"), 0);
    df->e[0].name_len = keep_len;
    CHECK(fw_klog_has("Files: desktop: 1 icon place not saved (a name too long): kept until the power-off"));
    CHECK(!fw_klog_has("a control byte in the name"));
    CHECK_EQ(fa_lay_save("a test"), 0);
    /* The save waits while an action runs (a copy on the desktop): the
     * Trash moved meanwhile, nothing written until the copy ends, the copy
     * whole (its guard saw no change of the layout file's). */
    static char bigtext[FW_BIG + 1];
    memset(bigtext, 'w', FW_BIG);
    fw_file("/home/user/Desktop/wbig.bin", bigtext);
    files_app_desk_focus();
    fw_desk_settle();
    int32_t ib = fw_desk_icon("wbig.bin");
    CHECK(ib > 0);
    if (ib > 0) {
        fw_desk_click(ib);
        CHECK(fw_desk_key(KEY_CHAR, 'c', KEY_CTRL));
        CHECK(fw_desk_key(KEY_CHAR, 'v', KEY_CTRL));
        CHECK(fa_job == FA_JOB_PASTE);
        files_app_poll(++fw_now);
        files_app_poll(++fw_now);
        CHECK(fa_job == FA_JOB_PASTE && fa_lay_busy());
        CHECK_EQ(fw_cat(DESK_LAYOUT_FILE, was, sizeof(was)), fw_cat(DESK_LAYOUT_FILE, now, sizeof(now)));
        for (uint32_t i = 0; i < fa_di.n; i++)
            fa_di.sel[i] = 0;
        to = desk_layout_cell_place(fa_di.size, cols - 2u, rows - 1u);
        fa_di.sel[0] = 1;
        fa_d->lay_held = 0;
        fw_klog_clear();
        fa_lay_move(fa_di.area.x + to.x, fa_di.area.y + to.y);
        fa_di.sel[0] = 0;
        fa_d->lay_held = -1;
        CHECK(fw_klog_has("Files: desktop: 1 icon moved ('Trash' to column "));
        CHECK(fw_klog_has("Files: desktop: the icon places wait for the action to end (a move)"));
        CHECK(!fw_klog_has("the icon places saved"));
        CHECK(fa_d->lay_wait && fa_job == FA_JOB_PASTE);
        CHECK(fw_cat(DESK_LAYOUT_FILE, now, sizeof(now)) > 0 && strcmp(now, was) == 0);
        fw_desk_settle();
        CHECK(!fa_d->lay_wait);
        CHECK_EQ(fw_size("/home/user/Desktop/wbig 2.bin"), FW_BIG);    /* the copy whole */
        CHECK(!fw_klog_has("action stopped"));
        CHECK(fw_klog_has("Files: desktop: the icon places saved ("));
        CHECK(fw_cat(DESK_LAYOUT_FILE, now, sizeof(now)) > 0 && strcmp(now, was) != 0);
        CHECK_EQ(vfs_unlink(&fw_vfs, fw_vfs.root, "/home/user/Desktop/wbig 2.bin"), 0);
    }
    CHECK_EQ(vfs_unlink(&fw_vfs, fw_vfs.root, "/home/user/Desktop/wbig.bin"), 0);
    files_app_desk_focus();
    fw_desk_settle();
    /* A save that waited, made by the poll once nothing runs. */
    fa_d->lay_wait = true;
    fw_klog_clear();
    files_app_poll(++fw_now);
    CHECK(!fa_d->lay_wait);
    CHECK(fw_klog_has("Files: desktop: the icon places saved (a move): "));     /* 1.6a D2: its first reason */
    /* A later version's file too big, its first chunk short (10 bytes, no
     * whole version line): refused as not read whole, kept. */
    CHECK_EQ(vfs_unlink(&fw_vfs, fw_vfs.root, DESK_LAYOUT_FILE), 0);
    memset(big, 'x', sizeof(big) - 1u);
    big[sizeof(big) - 1u] = '\0';
    memcpy(big, "madire-desktop-layout 3\n", 24);       /* 1.6a D2: 3 (was 2) */
    fw_lay_file(big, sizeof(big) - 1u);
    fa_d->lay_read = false;
    fw_rmax = 10;
    fw_klog_clear();
    files_app_desk_focus();
    fw_desk_settle();
    fw_rmax = 0;
    CHECK(fa_d->lay_read && !fa_d->lay_on && fa_d->lay_keep == FA_KEEP_UNREAD);
    CHECK(fw_klog_has("Files: desktop: the icon places file was refused (read 10 of 39999 bytes): the icons arranged"));
    fa_d->lay_on = true;
    fw_klog_clear();
    CHECK_EQ(fa_lay_save("a move"), 0);
    CHECK(fw_klog_has("Files: desktop: the icon places not saved (a move): the file could not be read whole, it is kept"));
    CHECK(files_app_dialog_open() && files_app_dialog_key(KEY_ESC, true));  /* 1.6a S4c-2: F4's message */
    fa_d->lay_said = 0;
    struct vnode *bv = NULL;
    CHECK_EQ(vfs_lookup(&fw_vfs, fw_vfs.root, DESK_LAYOUT_FILE, &bv), 0);
    if (bv)
        CHECK_EQ(bv->size, sizeof(big) - 1u);   /* kept whole */
    fa_d->lay_on = false;
    CHECK_EQ(vfs_unlink(&fw_vfs, fw_vfs.root, DESK_LAYOUT_FILE), 0);
    /* Review E beyond a file too big (a later version's first line too
     * long; a later version with a carriage return), and the version rule:
     * version 1 with a carriage return or a space is damaged, replaced. */
    static const struct {
        const char *head, *reason;
        uint8_t keep;
    } vc[] = {
        { "madire-desktop-layout 3", "not a layout file", FA_KEEP_LATER },   /* followed by 300 bytes; 1.6a D2: 3 (was 2) */
        { "madire-desktop-layout 3\r", "a later version", FA_KEEP_LATER },
        /* 1.6a S4c-2: FA_KEEP_DAMAGED (was FA_KEEP_NONE): copied, then replaced */
        { "madire-desktop-layout 2\r", "not a layout file", FA_KEEP_DAMAGED },  /* 1.6a D2: ours, damaged */
        { "madire-desktop-layout 2", "a bad line", FA_KEEP_DAMAGED },   /* 1.6a D2: no settings line */
        { "madire-desktop-layout 1\r", "not a layout file", FA_KEEP_DAMAGED },
        { "madire-desktop-layout 1 ", "not a layout file", FA_KEEP_DAMAGED },
    };
    for (uint32_t k = 0; k < sizeof(vc) / sizeof(vc[0]); k++) {
        uint64_t n = 0;
        for (const char *h = vc[k].head; *h; h++)
            big[n++] = *h;
        if (k == 0)
            for (uint32_t i = 0; i < 300u; i++)
                big[n++] = 'y';
        for (const char *t = "\n20 22 /trash\n"; *t; t++)
            big[n++] = *t;
        fw_lay_file(big, n);
        fa_d->lay_read = false;
        fw_klog_clear();
        files_app_desk_focus();
        fw_desk_settle();
        CHECK(fa_d->lay_read && !fa_d->lay_on && fa_d->lay_keep == vc[k].keep);
        ksnprintf(msg, sizeof(msg), "Files: desktop: the icon places file was refused (%s): the icons arranged",
                  vc[k].reason);
        CHECK(fw_klog_has(msg));
        fa_d->lay_on = true;
        fw_klog_clear();
        CHECK_EQ(fa_lay_save("a move"), 0);
        int64_t got = fw_cat(DESK_LAYOUT_FILE, now, sizeof(now));
        if (vc[k].keep == FA_KEEP_LATER) {
            CHECK(fw_klog_has("Files: desktop: the icon places not saved (a move): a later version's file is kept"));
            CHECK(got == (int64_t)n && memcmp(now, big, n) == 0);
        } else {
            CHECK(fw_klog_has("Files: desktop: the icon places saved (a move): "));
            CHECK(got >= 24 && memcmp(now, DESK_LAYOUT_HEAD2 "\n", 24) == 0);  /* replaced (no place in use) */
            CHECK(got != (int64_t)n || memcmp(now, big, n) != 0);
            /* 1.6a S4c-2 (R-26): what it held is kept in the copy */
            got = fw_cat(DESK_LAYOUT_DAMAGED, now, sizeof(now));
            CHECK(got == (int64_t)n && memcmp(now, big, n) == 0);
            CHECK_EQ(vfs_unlink(&fw_vfs, fw_vfs.root, DESK_LAYOUT_DAMAGED), 0);
        }
        fa_d->lay_on = false;
        CHECK_EQ(vfs_unlink(&fw_vfs, fw_vfs.root, DESK_LAYOUT_FILE), 0);
    }
    /* As the earlier cases found it: no places, no file. */
    fa_d->lay_keep = FA_KEEP_NONE;
    fa_d->lay_said = false;
    for (uint32_t i = 0; i < DESK_ICONS_MAX; i++)
        fa_d->lay_want[i] = (struct desk_place){ -1, -1 };
    files_app_desk_focus();
    fw_desk_settle();
}

/* ---- 1.6a D2 (docs/plans/1.6.md R-18): View, Sort by and the D1 rows, on
 * the real functions behind the desktop's menus and keys ---- */

/* The desktop as a first boot leaves it (no layout file, no places, the
 * settings the defaults) with four items of known sizes: the folder
 * d2-dir, d2-a.txt (2 bytes), d2-b.bin (40), d2-c.txt (9). */
static const char *const fw_d2_items[4] = { "d2-dir", "d2-a.txt", "d2-b.bin", "d2-c.txt" };

static void fw_d2_clean(void)
{
    if (files_app_dialog_open())
        (void)files_app_dialog_key(KEY_ESC, true);
    if (fw_exists(DESK_LAYOUT_FILE))
        CHECK_EQ(vfs_unlink(&fw_vfs, fw_vfs.root, DESK_LAYOUT_FILE), 0);
    fa_d->lay_on = fa_d->lay_set_on = false;
    fa_d->lay_said = 0;
    fa_d->lay_keep = FA_KEEP_NONE;
    desk_settings_default(&fa_d->lay_set);
    for (uint32_t i = 0; i < DESK_ICONS_MAX; i++)
        fa_d->lay_want[i] = (struct desk_place){ -1, -1 };
    fa_di.size = DESK_SIZE_MEDIUM;
    fa_di.hidden = false;
    desk_icons_resize(&fa_di, fa_di.items);
    fa_lay_arrange();
    fw_undo_empty();
}

static void fw_d2_begin(void)
{
    /* The earlier cases (1.6 stage 3 on) leave the event lists full. */
    fw_mn.lost_ev = fw_wm.lost_ev = 0;
    fw_clear();
    fw_dir("/home/user/Desktop/d2-dir");
    fw_file("/home/user/Desktop/d2-a.txt", "a\n");
    fw_file("/home/user/Desktop/d2-b.bin", "bbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbbb\n");
    fw_file("/home/user/Desktop/d2-c.txt", "cccccccc\n");
    fw_desk_fresh();
    fw_d2_clean();
    fw_desk_fresh();
    CHECK(fa_d->lay_read && !fa_d->lay_on && !fa_d->lay_set_on && fa_di.at == 0);
    CHECK_EQ(fa_di.rows, 7);
    CHECK_EQ(fa_di.cols, 9);
    for (int k = 0; k < 4; k++)
        CHECK(fw_desk_icon(fw_d2_items[k]) > 0);
}

static void fw_d2_end(void)
{
    for (int k = 0; k < 4; k++) {
        char p[64];
        ksnprintf(p, sizeof(p), "/home/user/Desktop/%s", fw_d2_items[k]);
        if (fw_exists(p))
            CHECK_EQ(k ? vfs_unlink(&fw_vfs, fw_vfs.root, p) : vfs_rmdir(&fw_vfs, fw_vfs.root, p), 0);
    }
    fw_d2_clean();
    fw_desk_fresh();
}

/* The row of the open menu that holds action a, clicked. */
static void fw_row_click(enum ui_menu_action a)
{
    int row = -1;
    for (int i = 0; i < ui_menu_count(&fw_mn.menu); i++)
        if (ui_menu_row_action(&fw_mn.menu, i) == a)
            row = i;
    CHECK(row >= 0);
    struct rect r = ui_menu_row_rect(&fw_mn.menu, row);
    ui_menus_pointer(&fw_mn, r.x + 50, r.y + 10, true, false, false);
    ui_menus_pointer(&fw_mn, r.x + 50, r.y + 10, false, true, false);
}

/* The desktop's menu (the Menu key, no icon selected), its row `parent`,
 * then row a of the child, chosen as desktop.c chooses it. */
static void fw_desk_sub(enum ui_menu_action parent, enum ui_menu_action a)
{
    files_app_desk_space();
    fa_di.cursor = -1;
    fw_clear();
    CHECK(fw_desk_key(KEY_MENU, 0, 0));
    CHECK(fw_mn.menu_open && !fw_mn.sub_open);
    fw_row_click(parent);
    CHECK(fw_mn.menu_open && fw_mn.sub_open);
    fw_row_click(a);
    CHECK(!fw_mn.menu_open && !fw_mn.sub_open);
    files_app_menu(ui_menus_take_done(&fw_mn));
    fw_desk_settle();
    fw_clear();
}

/* Icon i dragged so that its cell's top left comes to (x, y), in dp from
 * the area's (100 %: pixels); the pointer at its middle, 20 down. */
static void fw_desk_drop(int32_t i, int32_t x, int32_t y)
{
    struct rect a = desk_icons_cell(&fa_di, (uint32_t)i);
    int32_t gx = a.w / 2, gy = 20;
    files_app_desk_space();
    fw_now += 100;
    fw_desk_ptr(a.x + gx, a.y + gy, true, false, 0);
    fw_desk_ptr(a.x + gx + 12, a.y + gy + 12, false, false, 0);
    fw_desk_ptr(fa_di.area.x + x + gx, fa_di.area.y + y + gy, false, false, 0);
    fw_desk_ptr(fa_di.area.x + x + gx, fa_di.area.y + y + gy, false, true, 0);
    fw_desk_settle();
    files_app_desk_space();
}

/* The layout file read again as at a boot (the settings forgotten first). */
static void fw_lay_again(void)
{
    desk_settings_default(&fa_d->lay_set);
    fa_d->lay_on = fa_d->lay_set_on = false;
    fa_di.size = DESK_SIZE_MEDIUM;
    fa_di.hidden = false;
    for (uint32_t i = 0; i < DESK_ICONS_MAX; i++)
        fa_d->lay_want[i] = (struct desk_place){ -1, -1 };
    fa_d->lay_read = false;
    fw_desk_fresh();
    CHECK(fa_d->lay_read);
}

static bool fw_at(int32_t i, int32_t x, int32_t y)
{
    return i >= 0 && fa_lay_here((uint32_t)i).x == x && fa_lay_here((uint32_t)i).y == y;
}

static bool fw_in_cell(int32_t i, uint32_t col, uint32_t row)
{
    return i >= 0 && !fa_di.at && fa_d->lay_cell[i] == col * fa_di.rows + row;
}

static void fw_ctrl_desk(char c)
{
    files_app_desk_space();
    CHECK(fw_desk_key(KEY_CHAR, c, KEY_CTRL));
    fw_desk_settle();
}

/* View: the child menus' bits; a size through the real menus and by the
 * keys, saved with no place in use and read back; every place the same
 * cell at every size, one that does not fit kept for a size that does. */
static void test_d2_sizes(void)
{
    static char now[8192];
    uint16_t t = 0xFFFF;
    fw_d2_begin();
    CHECK(files_app_desk_child(UI_MENU_SUB_VIEW, &t) == 0 && t == 0x32);
    CHECK(files_app_desk_child(UI_MENU_SUB_SORT, &t) == 0 && t == 0);
    CHECK(files_app_desk_child(UI_MENU_SUB_NEW, &t) == 0 && t == 0);
    fw_klog_clear();
    fw_desk_sub(UI_MENU_S_VIEW, UI_MENU_D_SMALL);
    CHECK(fw_klog_has("Files: desktop: the icons' size: Small icons, Auto arrange off, Align to grid on, icons shown"));
    CHECK(files_app_desk_child(UI_MENU_SUB_VIEW, &t) == 0 && t == 0x34);
    CHECK(fa_di.size == DESK_SIZE_SMALL && fa_di.rows == 9 && fa_di.cols == 11 && !fa_d->lay_on);
    CHECK(desk_icons_cell(&fa_di, 0).w == 74 && desk_icons_cell(&fa_di, 0).h == 66);
    CHECK(fw_cat(DESK_LAYOUT_FILE, now, sizeof(now)) > 0);
    CHECK(strcmp(now, "madire-desktop-layout 2\nsize=small auto=0 align=1 show=1\n") == 0);
    fw_lay_again();
    CHECK(fa_di.size == DESK_SIZE_SMALL && fa_d->lay_set_on && !fa_d->lay_on);     /* still packed */
    CHECK_EQ(fa_d->lay_cell[1], 1);
    /* The keys: Ctrl+Shift+2, 3, 4, the shifted character or the digit. */
    CHECK(fw_desk_key(KEY_CHAR, '@', KEY_CTRL | KEY_SHIFT) && fa_di.size == DESK_SIZE_LARGE);
    CHECK(files_app_desk_child(UI_MENU_SUB_VIEW, &t) == 0 && t == 0x31);
    CHECK(fw_desk_key(KEY_CHAR, '4', KEY_CTRL | KEY_SHIFT) && fa_di.size == DESK_SIZE_SMALL);
    CHECK(fw_desk_key(KEY_CHAR, '#', KEY_CTRL | KEY_SHIFT) && fa_di.size == DESK_SIZE_MEDIUM);
    CHECK(fw_desk_key(KEY_CHAR, '2', KEY_CTRL | KEY_SHIFT) && fa_di.size == DESK_SIZE_LARGE);
    CHECK(fw_desk_key(KEY_CHAR, '3', KEY_CTRL | KEY_SHIFT) && fa_di.size == DESK_SIZE_MEDIUM);
    fw_desk_settle();
    /* The size already there: nothing written. */
    int w0 = fw_writes;
    fw_desk_sub(UI_MENU_S_VIEW, UI_MENU_D_MEDIUM);
    CHECK_EQ(fw_writes, w0);
    /* Places: the Trash in the last cell (8, 6), d2-c.txt in (5, 5). */
    fw_desk_drop(0, 20 + 8 * 102, 22 + 6 * 92);
    int32_t c = fw_desk_icon("d2-c.txt");
    fw_desk_drop(c, 20 + 5 * 102, 22 + 5 * 92);
    CHECK(fw_in_cell(0, 8, 6) && fw_in_cell(c, 5, 5));
    fw_desk_sub(UI_MENU_S_VIEW, UI_MENU_D_SMALL);
    CHECK(fw_in_cell(0, 8, 6) && fw_in_cell(c, 5, 5));
    CHECK(fw_at(0, 20 + 8 * 84, 22 + 6 * 76));
    CHECK(fw_cat(DESK_LAYOUT_FILE, now, sizeof(now)) > 0 && strstr(now, "\n692 478 /trash\n"));
    CHECK(strstr(now, "\n440 402 d2-c.txt\n") != NULL);
    fw_desk_sub(UI_MENU_S_VIEW, UI_MENU_D_LARGE);           /* 7 x 6: the Trash's cell is off it */
    CHECK(fa_di.cols == 7 && fa_di.rows == 6 && fw_in_cell(c, 5, 5));
    CHECK(fa_d->lay_cell[0] != 0xFFFFu && !fw_in_cell(0, 8, 6));
    fw_lay_again();                                         /* kept in the file too */
    CHECK_EQ(fa_di.size, DESK_SIZE_LARGE);
    fw_desk_sub(UI_MENU_S_VIEW, UI_MENU_D_MEDIUM);
    c = fw_desk_icon("d2-c.txt");
    CHECK(fw_in_cell(0, 8, 6) && fw_in_cell(c, 5, 5));
    /* An undo after a change of size: the same cell of the new grid. */
    fw_desk_drop(c, 20 + 6 * 102, 22 + 2 * 92);
    CHECK(fw_in_cell(c, 6, 2));
    fw_desk_sub(UI_MENU_S_VIEW, UI_MENU_D_SMALL);
    CHECK(fw_in_cell(c, 6, 2));
    fw_ctrl_desk('z');
    CHECK(fw_in_cell(c, 5, 5) && fw_in_cell(0, 8, 6));
    fw_d2_end();
}

/* Align icons to grid off: icons stay exactly where dropped, never one
 * over another, saved and read back, undone; a new item takes a spot of
 * its own; Align on again: the nearest cells. */
static void test_d2_free(void)
{
    static char now[8192];
    uint16_t t = 0;
    fw_d2_begin();
    fw_klog_clear();
    fw_desk_sub(UI_MENU_S_VIEW, UI_MENU_D_ALIGN);
    CHECK(fw_klog_has("Files: desktop: Align to grid: Medium icons, Auto arrange off, Align to grid off, icons shown"));
    CHECK(files_app_desk_child(UI_MENU_SUB_VIEW, &t) == 0 && t == 0x22);
    CHECK(fa_di.at == fa_d->lay_at && fw_at(0, 20, 22) && fw_at(1, 20, 114));      /* where they were */
    int32_t a = fw_desk_icon("d2-a.txt"), b = fw_desk_icon("d2-b.bin");
    struct desk_place b0 = fa_lay_here((uint32_t)b), a0 = fa_lay_here((uint32_t)a);
    fw_klog_clear();
    fw_desk_drop(a, 503, 333);
    CHECK(fw_at(a, 503, 333) && fw_at(b, b0.x, b0.y) && fw_at(0, 20, 22));
    CHECK(fw_klog_has("Files: desktop: 1 icon moved ('d2-a.txt' to 503, 333); no file touched"));
    CHECK(desk_icons_at(&fa_di, fa_di.area.x + 503 + 40, fa_di.area.y + 333 + 20) == a);
    CHECK(fw_cat(DESK_LAYOUT_FILE, now, sizeof(now)) > 0);
    CHECK(strstr(now, "\nsize=medium auto=0 align=0 show=1\n") && strstr(now, "\n503 333 d2-a.txt\n"));
    /* Dropped so that it would lie over a's right part: beside it. */
    fw_desk_drop(0, 503 + 60, 333 + 30);
    CHECK(!fw_at(0, 20, 22) && !fw_at(0, 563, 363));
    CHECK(!desk_layout_overlap(fa_di.size, fa_lay_here(0), fa_lay_here((uint32_t)a)));
    CHECK(fw_at(a, 503, 333));
    /* Read back as at a boot: the same places to the pixel. */
    struct desk_place t0 = fa_lay_here(0);
    fw_lay_again();
    CHECK(fa_di.at && fw_at(0, t0.x, t0.y) && fw_at(a, 503, 333) && fw_at(b, b0.x, b0.y));
    /* One undo a move; a redo. */
    fw_ctrl_desk('z');
    CHECK(fw_at(0, 20, 22) && fw_at(a, 503, 333));
    fw_ctrl_desk('z');
    CHECK(fw_at(a, a0.x, a0.y));
    fw_ctrl_desk('y');
    CHECK(fw_at(a, 503, 333));
    /* A new item: a spot of its own, no other icon moved. */
    fw_file("/home/user/Desktop/d2-n.txt", "n\n");
    fw_desk_fresh();
    a = fw_desk_icon("d2-a.txt");
    int32_t n = fw_desk_icon("d2-n.txt");
    CHECK(n > 0 && fw_at(a, 503, 333) && fw_at(0, 20, 22));
    for (int32_t i = 0; n > 0 && i < (int32_t)fa_di.n; i++)
        CHECK(i == n || !desk_layout_overlap(fa_di.size, fa_lay_here((uint32_t)i), fa_lay_here((uint32_t)n)));
    CHECK_EQ(vfs_unlink(&fw_vfs, fw_vfs.root, "/home/user/Desktop/d2-n.txt"), 0);
    fw_desk_fresh();
    /* Off the right and bottom edges: moved inside (1024 x 728, 92 x 82). */
    a = fw_desk_icon("d2-a.txt");
    fw_desk_drop(a, 970, 690);
    CHECK(fw_at(a, 1024 - 92, 728 - 82));
    fw_ctrl_desk('z');
    CHECK(fw_at(a, 503, 333));
    /* The pointer on a file's icon: it takes no drop, so b goes to the free
     * spot beside it (with Align on, as D1: nothing moves). */
    b = fw_desk_icon("d2-b.bin");
    fw_desk_drop(b, 503 + 5, 333 + 4);
    CHECK(!fw_at(b, b0.x, b0.y) && fw_at(a, 503, 333));
    CHECK(!desk_layout_overlap(fa_di.size, fa_lay_here((uint32_t)a), fa_lay_here((uint32_t)b)));
    fw_ctrl_desk('z');
    CHECK(fw_at(b, b0.x, b0.y));
    /* On again: (503, 333) is nearest column 5 (530), row 3 (298). */
    fw_desk_sub(UI_MENU_S_VIEW, UI_MENU_D_ALIGN);
    CHECK(fa_di.at == 0 && fw_in_cell(a, 5, 3));
    CHECK(fw_cat(DESK_LAYOUT_FILE, now, sizeof(now)) > 0 && strstr(now, "\n530 298 d2-a.txt\n"));
    fw_d2_end();
}

/* The cells of the n icons shown are the first n, one each. */
static bool fw_no_holes(void)
{
    uint8_t used[DESK_ICONS_MAX] = { 0 };
    for (uint32_t i = 0; i < fa_di.n; i++) {
        if (fa_d->lay_cell[i] >= fa_di.n || used[fa_d->lay_cell[i]])
            return false;
        used[fa_d->lay_cell[i]] = 1;
    }
    return true;
}

/* Auto arrange: no holes, a drag changes the order only, Align greyed and
 * its row without effect, an item gone leaves no hole; off: they stay. */
static void test_d2_auto(void)
{
    static char now[8192];
    uint16_t t = 0;
    fw_d2_begin();
    int32_t c = fw_desk_icon("d2-c.txt");
    fw_desk_drop(c, 20 + 6 * 102, 22 + 3 * 92);
    CHECK(fw_in_cell(c, 6, 3) && !fw_no_holes());
    fw_desk_sub(UI_MENU_S_VIEW, UI_MENU_D_AUTO);
    CHECK(fw_no_holes() && fa_d->lay_cell[c] == fa_di.n - 1u);      /* the last place, so the last cell */
    CHECK(files_app_desk_child(UI_MENU_SUB_VIEW, &t) == 0x10 && t == 0x3A);
    files_app_menu(UI_MENU_D_ALIGN);
    CHECK(fa_d->lay_set.align && fa_d->lay_set.automatic);
    /* The Trash dropped far away: the last, the others one up, in order. */
    uint16_t was[DESK_ICONS_MAX];
    for (uint32_t i = 0; i < fa_di.n; i++)
        was[i] = fa_d->lay_cell[i];
    fw_desk_drop(0, 20 + 7 * 102, 22 + 5 * 92);
    CHECK(fw_no_holes() && fa_d->lay_cell[0] == fa_di.n - 1u);
    for (uint32_t i = 1; i < fa_di.n; i++)
        CHECK_EQ(fa_d->lay_cell[i], was[i] - 1u);
    CHECK(fw_cat(DESK_LAYOUT_FILE, now, sizeof(now)) > 0 && strstr(now, "\nsize=medium auto=1 align=1 show=1\n"));
    fw_lay_again();
    CHECK(fw_no_holes() && fa_d->lay_cell[0] == fa_di.n - 1u);
    fw_ctrl_desk('z');
    for (uint32_t i = 0; i < fa_di.n; i++)
        CHECK_EQ(fa_d->lay_cell[i], was[i]);
    /* Dropped on a file's icon (every cell is taken): it takes that cell,
     * those from there on one down; a folder's icon still takes the drop. */
    int32_t b = fw_desk_icon("d2-b.bin");
    CHECK(was[b] < was[c]);
    fw_desk_drop(c, fa_lay_here((uint32_t)b).x, fa_lay_here((uint32_t)b).y);
    CHECK(fw_no_holes() && fa_d->lay_cell[c] == was[b]);
    for (int32_t i = 0; i < (int32_t)fa_di.n; i++)
        CHECK(i == c || fa_d->lay_cell[i] == was[i] + (was[i] >= was[b] && was[i] < was[c] ? 1u : 0u));
    fw_ctrl_desk('z');
    CHECK_EQ(fa_d->lay_cell[c], was[c]);
    int32_t dir = fw_desk_icon("d2-dir");
    fw_desk_drop(fw_desk_icon("d2-a.txt"), fa_lay_here((uint32_t)dir).x, fa_lay_here((uint32_t)dir).y);
    CHECK(fw_exists("/home/user/Desktop/d2-dir/d2-a.txt") && !fw_exists("/home/user/Desktop/d2-a.txt"));
    fw_desk_fresh();
    CHECK(fw_no_holes());
    fw_ctrl_desk('z');                          /* the file's move undone */
    CHECK(!fw_exists("/home/user/Desktop/d2-dir/d2-a.txt"));
    CHECK_EQ(vfs_unlink(&fw_vfs, fw_vfs.root, "/home/user/Desktop/d2-a.txt"), 0);
    fw_desk_fresh();
    CHECK(fw_no_holes());
    fw_desk_sub(UI_MENU_S_VIEW, UI_MENU_D_AUTO);
    CHECK(fw_no_holes() && !fa_d->lay_set.automatic);
    CHECK(files_app_desk_child(UI_MENU_SUB_VIEW, &t) == 0 && t == 0x32);
    c = fw_desk_icon("d2-c.txt");
    fw_desk_drop(c, 20 + 6 * 102, 22 + 3 * 92);     /* and it may leave holes again */
    CHECK(fw_in_cell(c, 6, 3));
    fw_d2_end();
}

/* The icons in the order of their cells: the Trash, the folders, then the
 * files, two files a and b in order by `by`; no hole. */
static void fw_sorted(enum desk_sort by)
{
    const struct files_folder *f = fa_dfolder();
    int32_t at[DESK_ICONS_MAX];
    for (uint32_t i = 0; i < DESK_ICONS_MAX; i++)
        at[i] = 1;
    CHECK(fw_no_holes());
    for (uint32_t i = 0; i < fa_di.n; i++)
        at[fa_d->lay_cell[i] < DESK_ICONS_MAX ? fa_d->lay_cell[i] : 0] = (int32_t)i;
    CHECK_EQ(at[0], 0);
    for (uint32_t k = 2; k < fa_di.n; k++) {
        const struct files_entry *p = &f->e[at[k - 1] - 1], *q = &f->e[at[k] - 1];
        bool pd = p->kind == FILES_K_DIR, qd = q->kind == FILES_K_DIR;
        CHECK(pd || !qd);
        if (by == DESK_SORT_SIZE && !pd && !qd)
            CHECK(p->size >= q->size);
        if (by == DESK_SORT_DATE && pd == qd)
            CHECK(p->mtime >= q->mtime);
        if (by == DESK_SORT_NAME && pd == qd)
            CHECK(at[k - 1] < at[k]);           /* Files' order */
    }
}

/* Sort by: once, in place of the places there were; one Ctrl+Z puts them
 * all back (the owner's Q1 A); the settings stay. */
static void test_d2_sort(void)
{
    fw_d2_begin();
    int32_t a = fw_desk_icon("d2-a.txt"), b = fw_desk_icon("d2-b.bin"), c = fw_desk_icon("d2-c.txt");
    fw_desk_drop(0, 20 + 8 * 102, 22 + 6 * 92);
    fw_desk_drop(c, 20 + 5 * 102, 22 + 5 * 92);
    struct desk_place was[DESK_ICONS_MAX];
    for (uint32_t i = 0; i < fa_di.n; i++)
        was[i] = fa_lay_here(i);
    int32_t top = undo_top(&fa_u->hist, UNDO_L_UNDO);
    fw_klog_clear();
    fw_desk_sub(UI_MENU_S_SORT, UI_MENU_D_SORT_SIZE);
    CHECK(fw_klog_has("Files: desktop: icons sorted by size: "));
    CHECK(fw_klog_has("Files: desktop: the icon places saved (a sort): "));
    fw_sorted(DESK_SORT_SIZE);
    CHECK(fa_d->lay_cell[b] < fa_d->lay_cell[c] && fa_d->lay_cell[c] < fa_d->lay_cell[a]);
    CHECK(fa_d->lay_set.align && !fa_d->lay_set.automatic);
    CHECK(undo_top(&fa_u->hist, UNDO_L_UNDO) != top);
    fw_ctrl_desk('z');                          /* one undo: all of them */
    for (uint32_t i = 0; i < fa_di.n; i++)
        CHECK(fw_at((int32_t)i, was[i].x, was[i].y));
    CHECK_EQ(undo_top(&fa_u->hist, UNDO_L_UNDO), top);
    fw_ctrl_desk('y');
    fw_sorted(DESK_SORT_SIZE);
    fw_desk_sub(UI_MENU_S_SORT, UI_MENU_D_SORT_NAME);
    fw_sorted(DESK_SORT_NAME);
    /* The type: .bin before .txt; a and c by name. */
    fw_desk_sub(UI_MENU_S_SORT, UI_MENU_D_SORT_TYPE);
    fw_sorted(DESK_SORT_TYPE);
    CHECK(fa_d->lay_cell[b] < fa_d->lay_cell[a] && fa_d->lay_cell[a] < fa_d->lay_cell[c]);
    fw_desk_sub(UI_MENU_S_SORT, UI_MENU_D_SORT_DATE);
    fw_sorted(DESK_SORT_DATE);
    /* Sorted as they are: nothing recorded or written. */
    top = undo_top(&fa_u->hist, UNDO_L_UNDO);
    int w0 = fw_writes;
    fw_desk_sub(UI_MENU_S_SORT, UI_MENU_D_SORT_DATE);
    CHECK(fw_writes == w0 && undo_top(&fa_u->hist, UNDO_L_UNDO) == top);
    /* With Align off: the first cells' places, then free as before. */
    fw_desk_sub(UI_MENU_S_VIEW, UI_MENU_D_ALIGN);
    fw_desk_drop(a, 503, 333);
    fw_desk_sub(UI_MENU_S_SORT, UI_MENU_D_SORT_NAME);
    CHECK(fa_di.at && fw_at(0, 20, 22) && fw_at(1, 20, 114) && fw_at(2, 20, 206));
    fw_ctrl_desk('z');
    CHECK(fw_at(a, 503, 333));
    /* While the Desktop folder cannot be read: said, nothing moved. */
    fa_d->lay_read = false;
    files_app_menu(UI_MENU_D_SORT_NAME);
    CHECK(fw_dlg_says("Icons not moved: the Desktop folder can't be read."));
    CHECK(files_app_dialog_key(KEY_ESC, true) && fw_at(a, 503, 333));
    fa_d->lay_read = true;
    fw_d2_end();
}

/* Show desktop icons off: no icon, no key acts on one (the owner's Q6; the
 * selection of before never reaches Delete), the desktop's menu and the
 * other keys work, a new folder is made with no field; on again: every
 * icon where it was. */
static void test_d2_hidden(void)
{
    static char now[8192];
    uint16_t t = 0;
    fw_d2_begin();
    int32_t a = fw_desk_icon("d2-a.txt");
    fw_desk_drop(a, 20 + 5 * 102, 22 + 5 * 92);
    fw_desk_click(a);
    CHECK(fa_di.sel[a] && fa_di.cursor == a);
    files_app_menu(UI_MENU_D_SHOW);             /* with a selection */
    CHECK(fa_di.n == 0 && fa_di.hidden && desk_icons_nsel(&fa_di) == 0);
    CHECK(desk_icons_at(&fa_di, fa_di.area.x + 20 + 5 * 102 + 40, fa_di.area.y + 22 + 5 * 92 + 20) == -1);
    CHECK(fw_cat(DESK_LAYOUT_FILE, now, sizeof(now)) > 0 && strstr(now, "\nsize=medium auto=0 align=1 show=0\n"));
    CHECK(strstr(now, "\n530 482 d2-a.txt\n") != NULL);
    static const uint8_t keys[] = { KEY_DELETE, KEY_ENTER, KEY_KP_ENTER, KEY_F2, KEY_UP, KEY_DOWN, KEY_LEFT,
                                    KEY_RIGHT, KEY_HOME, KEY_END };
    fw_clear();
    for (uint32_t k = 0; k < sizeof(keys); k++) {
        CHECK(fw_desk_key(keys[k], 0, 0));
        CHECK(fa_job == FA_JOB_NONE && !fa_drenaming && !files_app_dialog_open() && fa_di.cursor <= 0);
    }
    CHECK(fw_desk_key(KEY_DELETE, 0, KEY_SHIFT));       /* Delete permanently: no question */
    CHECK(!files_app_dialog_open() && fa_job == FA_JOB_NONE);
    CHECK(fw_desk_key(KEY_CHAR, 'a', KEY_CTRL) && fw_desk_key(KEY_CHAR, 'x', KEY_CTRL));
    CHECK(fw_desk_key(KEY_CHAR, 'd', 0) && fa_di.cursor <= 0);
    fw_desk_settle();
    CHECK(fw_exists("/home/user/Desktop/d2-a.txt"));
    /* The guards apart: the keys are icons' keys; Ctrl+V and F5 are not. */
    struct key_event e = { KEY_DELETE, 0, KEY_PRESSED, 0 };
    CHECK(fa_desk_icon_key(&e));
    e = (struct key_event){ KEY_CHAR, 'v', KEY_PRESSED | KEY_CTRL, 0 };
    CHECK(!fa_desk_icon_key(&e));
    e = (struct key_event){ KEY_F5, 0, KEY_PRESSED, 0 };
    CHECK(!fa_desk_icon_key(&e));
    /* Sort by has nothing to sort: greyed whole; View and New live. */
    CHECK_EQ(files_app_desk_child(UI_MENU_SUB_SORT, &t), 0xF);
    CHECK(files_app_desk_child(UI_MENU_SUB_VIEW, &t) == 0 && t == 0x12);
    fw_klog_clear();
    fw_desk_sub(UI_MENU_S_NEW, UI_MENU_F_NEW_FOLDER);
    CHECK(fw_exists("/home/user/Desktop/New Folder"));
    CHECK(!fa_drenaming && !fa_drename_after && fa_di.n == 0);
    CHECK(fw_klog_has(" items (0 shown), the Trash "));
    /* A boot with the icons hidden, then shown: a where it was. */
    fw_lay_again();
    CHECK(fa_di.hidden && fa_di.n == 0);
    fw_desk_sub(UI_MENU_S_VIEW, UI_MENU_D_SHOW);
    a = fw_desk_icon("d2-a.txt");
    CHECK(!fa_di.hidden && fa_di.n > 4 && fw_in_cell(a, 5, 5) && !fa_drenaming);
    CHECK_EQ(vfs_rmdir(&fw_vfs, fw_vfs.root, "/home/user/Desktop/New Folder"), 0);
    fw_d2_end();
}

/* D2's fresh-eyes review (1 Jan 2027). MEDIUM 1: a rename open on an icon
 * that the new size has no cell for ends (its keys would go on into a
 * field nobody sees); on one still shown it stays. LOW 4: a View row while
 * the Desktop folder cannot be read is refused and said, nothing changed.
 * LOW 5: Auto arrange off with more icons than cells: they stay where they
 * are. MEDIUM 2: with Align off and no room for one more icon, the places
 * are kept in memory and in the file, and shown again when there is room. */
static void fw_view(enum ui_menu_action a)      /* a row of the desktop menu's View, by the pointer: the icons as they are */
{
    fa_menu_src = FA_MSRC_DESKTOP;
    files_app_menu(a);
}

/* "r" typed over a selected name, then Enter: what a field nobody sees
 * would take as the new name "r". */
static void fw_type_r_enter(void)
{
    (void)fw_desk_key(KEY_CHAR, 'r', 0);
    (void)fw_desk_key(KEY_ENTER, 0, 0);
    fw_desk_settle();
    CHECK(!fw_exists("/home/user/Desktop/r") && !fw_exists("/home/user/Desktop/r.txt"));
}

static void test_d2_review(void)
{
    static char now[8192], was[8192];
    char p[64];
    fw_d2_begin();
    for (uint32_t i = 0; i < 60; i++) {
        ksnprintf(p, sizeof(p), "/home/user/Desktop/e%02u.txt", i);
        fw_file(p, "");
    }
    fw_desk_fresh();
    CHECK(fa_di.n == fa_di.rows * fa_di.cols && fa_di.items + 1u > fa_di.n);
    int32_t last = (int32_t)fa_di.n - 1, a = fw_desk_icon("d2-a.txt");
    fw_desk_click(last);
    CHECK(fw_desk_key(KEY_F2, 0, 0) && fa_drenaming && fa_di.cursor == last);
    fw_view(UI_MENU_D_LARGE);
    CHECK((int32_t)fa_di.n <= last && fa_di.cursor == -1 && !fa_drenaming);
    fw_type_r_enter();                          /* typed unseen: no file renamed */
    for (uint32_t i = 0; i < 60; i++) {
        ksnprintf(p, sizeof(p), "/home/user/Desktop/e%02u.txt", i);
        CHECK(fw_exists(p));
    }
    fw_desk_settle();
    fw_desk_click(a);
    CHECK(fw_desk_key(KEY_F2, 0, 0) && fa_drenaming);
    fw_view(UI_MENU_D_MEDIUM);
    CHECK(fa_di.size == DESK_SIZE_MEDIUM && fa_drenaming && fa_di.cursor == a);
    CHECK(fw_desk_key(KEY_ESC, 0, 0) && !fa_drenaming);
    /* The same with the icons hidden while the field is open. */
    fw_desk_settle();
    fw_desk_click(a);
    CHECK(fw_desk_key(KEY_F2, 0, 0) && fa_drenaming);
    fw_view(UI_MENU_D_SHOW);
    CHECK(fa_di.hidden && !fa_drenaming);
    fw_type_r_enter();
    CHECK(fw_exists("/home/user/Desktop/d2-a.txt"));
    fw_view(UI_MENU_D_SHOW);
    CHECK(!fa_di.hidden);
    /* LOW 4. */
    fw_desk_settle();
    struct desk_settings st = fa_d->lay_set;
    CHECK(fw_cat(DESK_LAYOUT_FILE, was, sizeof(was)) > 0);
    fa_d->lay_read = false;                     /* as after a failed reading */
    static const enum ui_menu_action rows[] = { UI_MENU_D_LARGE, UI_MENU_D_AUTO, UI_MENU_D_ALIGN, UI_MENU_D_SHOW };
    for (uint32_t k = 0; k < 4; k++) {
        fw_view(rows[k]);
        CHECK(fw_dlg_says("View not changed: the Desktop folder can't be read."));
        CHECK(files_app_dialog_open() && files_app_dialog_key(KEY_ESC, true));
        CHECK(fa_d->lay_set.size == st.size && fa_d->lay_set.automatic == st.automatic && fa_d->lay_set.align == st.align &&
              fa_d->lay_set.show == st.show && fa_di.size == st.size && !fa_di.hidden);
    }
    fa_d->lay_read = true;
    /* LOW 5: a in the last cell, then Auto arrange on and off. */
    a = fw_desk_icon("d2-a.txt");
    uint32_t rows5 = fa_di.rows;
    fw_desk_drop(a, 20 + 102 * (int32_t)(fa_di.cols - 1u), 22 + 92 * (int32_t)(rows5 - 1u));
    fw_desk_sub(UI_MENU_S_VIEW, UI_MENU_D_AUTO);
    CHECK(fa_d->lay_set.automatic && fw_no_holes());
    struct desk_place at[DESK_ICONS_MAX];
    for (uint32_t i = 0; i < fa_di.n; i++)
        at[i] = fa_lay_here(i);
    fa_d->lay_want[a] = (struct desk_place){ 20, 22 + 92 };     /* a place kept from before */
    fw_desk_sub(UI_MENU_S_VIEW, UI_MENU_D_AUTO);
    CHECK(!fa_d->lay_set.automatic);
    for (uint32_t i = 0; i < fa_di.n; i++)
        CHECK(fw_at((int32_t)i, at[i].x, at[i].y));
    for (uint32_t i = 0; i < 60; i++) {
        ksnprintf(p, sizeof(p), "/home/user/Desktop/e%02u.txt", i);
        CHECK_EQ(vfs_unlink(&fw_vfs, fw_vfs.root, p), 0);
    }
    fw_desk_fresh();
    /* MEDIUM 2: an area of two cells' width and one's height, one icon in
     * its middle; the second icon's place is off, so it finds no gap. */
    fw_desk_sub(UI_MENU_S_VIEW, UI_MENU_D_ALIGN);
    CHECK(fa_di.at != 0);
    struct rect area = fa_di.area;
    uint32_t items = fa_di.items;
    fa_di.area.w = 20 + 102 + 92 + 20;
    fa_di.area.h = 22 + 82 + 22;
    desk_icons_resize(&fa_di, 1);
    CHECK(fa_di.n == 2 && fa_lay_n() == 2);
    fa_d->lay_want[0] = (struct desk_place){ 70, 11 };
    fa_d->lay_want[1] = (struct desk_place){ 65, 15 };
    fa_lay_arrange();
    CHECK(fw_at(0, 20, 22) && fw_at(1, 122, 22));               /* shown on the grid, */
    CHECK(fa_d->lay_want[0].x == 70 && fa_d->lay_want[0].y == 11);      /* the places kept */
    CHECK(fa_d->lay_want[1].x == 65 && fa_d->lay_want[1].y == 15);
    CHECK_EQ(fa_lay_save("a test"), 0);         /* and saved as they are, not the grid's */
    CHECK(fw_cat(DESK_LAYOUT_FILE, now, sizeof(now)) > 0 && strstr(now, "\n70 11 /trash\n"));
    desk_icons_resize(&fa_di, 0);
    fa_lay_arrange();
    CHECK(fw_at(0, 70, 11));                                    /* room again */
    fa_di.area = area;
    desk_icons_resize(&fa_di, items);
    fa_lay_arrange();
    /* MEDIUM 2 through a real reading: the first 20 icons spread so that
     * every cell of the 9 x 7 grid touches one (the earlier cases' other
     * icons in the gaps between); a new file on the desktop: no other icon
     * moves, in memory or in the file, and it lies on none of them. */
    fw_file("/home/user/Desktop/d2-e.txt", ""); /* the 20th */
    fw_desk_fresh();
    int32_t n = (int32_t)fa_di.n;
    CHECK(n >= 20 && n <= 36);
    for (int32_t i = 0; i < n; i++) {
        at[i] = (struct desk_place){ (int16_t)((i < 20 ? 71 : 173 - 5 * 204) + 204 * (i / 4)),
                                     (int16_t)(68 + 184 * (i % 4)) };
        fa_d->lay_want[i] = at[i];
    }
    fa_lay_arrange();
    for (int32_t i = 0; i < n; i++)
        CHECK(fw_at(i, at[i].x, at[i].y));
    CHECK_EQ(fa_lay_save("a test"), 0);
    ksnprintf(p, sizeof(p), "\n887 620 %s\n", fa_d->ditems[19 - 1].name);
    fw_file("/home/user/Desktop/zz-new.txt", "");
    fw_desk_fresh();
    int32_t z = fw_desk_icon("zz-new.txt");
    CHECK((int32_t)fa_di.n == n + 1 && z > 0);
    for (int32_t i = 0; i < n; i++) {
        int32_t k = i < z ? i : i + 1;          /* past the new one: one further */
        CHECK(fw_at(k, at[i].x, at[i].y));
        CHECK(!desk_layout_overlap(fa_di.size, fa_lay_here((uint32_t)k), fa_lay_here((uint32_t)z)));
    }
    CHECK_EQ(fa_lay_save("a test"), 0);
    CHECK(fw_cat(DESK_LAYOUT_FILE, now, sizeof(now)) > 0);
    CHECK(strstr(now, "\n71 68 /trash\n") && strstr(now, p) && strstr(now, " zz-new.txt\n"));
    CHECK_EQ(vfs_unlink(&fw_vfs, fw_vfs.root, "/home/user/Desktop/zz-new.txt"), 0);
    CHECK_EQ(vfs_unlink(&fw_vfs, fw_vfs.root, "/home/user/Desktop/d2-e.txt"), 0);
    fw_d2_end();
}

/* Every icon's place as a layout file's lines (icon order, the Trash first). */
static uint32_t fw_lay_lines(char *out, uint32_t size, const struct desk_place *at)
{
    uint32_t used = 0;
    for (uint32_t i = 0; i < fa_di.n && used < size; i++)
        used += (uint32_t)ksnprintf(out + used, size - used, "%d %d %s\n", at[i].x, at[i].y,
                                    i == 0 ? "/trash" : fa_d->ditems[i - 1].name);
    return used;
}

/* The owner's condition (1 Jan 2027): a layout file of version 1 (D1's) is
 * read and upgraded: every icon at its place, the file not written by the
 * reading alone; a new file that fails its check never replaces it; the
 * next save writes version 2 with the same places, read back the same. */
static void test_d2_upgrade(void)
{
    static char v1[8192], v2[8192], now[8192];
    static struct desk_place at[DESK_ICONS_MAX];
    fw_d2_begin();
    uint32_t n = fa_di.n, cells = fa_di.rows * fa_di.cols;
    CHECK(cells == 63 && n >= 5 && n < cells);
    for (uint32_t i = 0; i < n; i++) {          /* scattered: no two in one cell (5 and 63 share no factor) */
        uint32_t c = (i * 5u + 3u) % cells;
        at[i] = desk_layout_cell_place(DESK_SIZE_MEDIUM, c / fa_di.rows, c % fa_di.rows);
    }
    uint32_t h1 = (uint32_t)ksnprintf(v1, sizeof(v1), "madire-desktop-layout 1\n");
    uint32_t h2 = (uint32_t)ksnprintf(v2, sizeof(v2), "madire-desktop-layout 2\nsize=medium auto=0 align=1 show=1\n");
    CHECK(h1 == 24 && h2 == 58);
    CHECK(fw_lay_lines(v1 + h1, sizeof(v1) - h1, at) == fw_lay_lines(v2 + h2, sizeof(v2) - h2, at));
    /* Read as at a boot: neither refused nor kept as a later version's. */
    fw_file(DESK_LAYOUT_FILE, v1);
    fw_klog_clear();
    fw_lay_again();
    CHECK(fw_klog_has("Files: desktop: icon places read from "));
    CHECK(!fw_klog_has("the icon places file was refused"));
    CHECK(fa_d->lay_on && fa_d->lay_keep == FA_KEEP_NONE && fa_di.n == n);
    CHECK(fa_d->lay_set.size == DESK_SIZE_MEDIUM && !fa_d->lay_set.automatic && fa_d->lay_set.align && fa_d->lay_set.show);
    for (uint32_t i = 0; i < n; i++)
        CHECK(fw_at((int32_t)i, at[i].x, at[i].y));
    CHECK(fw_cat(DESK_LAYOUT_FILE, now, sizeof(now)) > 0 && strcmp(now, v1) == 0);
    /* The check before the replace: each fault leaves the version 1 file. */
    for (int k = 0; k < 4; k++) {
        fa_d->lay_said = false;
        fw_wover = k == 0;
        fw_reio = k == 1;
        fw_rzero = k == 2;
        fw_rback = true;        /* 1.6a S4c-2 (F1): the new file's reading fails, not the old one's */
        fw_wdrop = k == 3;
        int r = fa_lay_save("a test");
        fw_wover = fw_reio = fw_rzero = fw_rback = fw_wdrop = false;
        CHECK(r != 0 && fw_dlg_says("Icon places not saved: the new file failed its check."));
        CHECK(files_app_dialog_open() && files_app_dialog_key(KEY_ESC, true));
        CHECK(fw_cat(DESK_LAYOUT_FILE, now, sizeof(now)) > 0 && strcmp(now, v1) == 0);
        CHECK(!fw_exists(DESK_LAYOUT_FILE_NEW));
    }
    /* Saved: version 2, every place's line the same; read back the same. */
    CHECK_EQ(fa_lay_save("a test"), 0);
    CHECK(fw_cat(DESK_LAYOUT_FILE, now, sizeof(now)) > 0 && strcmp(now, v2) == 0);
    CHECK(!fw_exists(DESK_LAYOUT_FILE_NEW));
    fw_lay_again();
    CHECK(fa_d->lay_on && fa_d->lay_set_on && fa_d->lay_keep == FA_KEEP_NONE && fa_di.n == n);
    for (uint32_t i = 0; i < n; i++)
        CHECK(fw_at((int32_t)i, at[i].x, at[i].y));
    /* The upgrade a user makes: the version 1 file again, one icon dragged
     * to a free cell; its line alone differs. */
    CHECK_EQ(vfs_unlink(&fw_vfs, fw_vfs.root, DESK_LAYOUT_FILE), 0);
    fw_file(DESK_LAYOUT_FILE, v1);
    fw_lay_again();
    int32_t a = fw_desk_icon("d2-a.txt");
    uint32_t c = (n * 5u + 3u) % cells;
    at[a] = desk_layout_cell_place(DESK_SIZE_MEDIUM, c / fa_di.rows, c % fa_di.rows);
    fw_desk_drop(a, at[a].x, at[a].y);
    (void)fw_lay_lines(v2 + h2, sizeof(v2) - h2, at);
    for (uint32_t i = 0; i < n; i++)
        CHECK(fw_at((int32_t)i, at[i].x, at[i].y));
    CHECK(fw_cat(DESK_LAYOUT_FILE, now, sizeof(now)) > 0 && strcmp(now, v2) == 0);
    fw_d2_end();
}

static bool fw_kept_at(const char *name, uint32_t col, uint32_t row)
{
    return fw_in_cell(fw_desk_icon(name), col, row);
}

/* A placed icon keeps its place when it is renamed anywhere (backlog, the
 * owner, 27 Dec 2026): through the filesystem (the Console's mv), in
 * Files, and by the rename's undo and redo; not another file of the same
 * inode number (another generation or kind), nor one whose old name is
 * still there (a copy, a hard link). */
static void test_d2_renamed(void)
{
    fw_d2_begin();
    fw_desk_drop(fw_desk_icon("d2-a.txt"), 20 + 5 * 102, 22 + 4 * 92);
    CHECK(fw_kept_at("d2-a.txt", 5, 4));
    CHECK_EQ(vfs_rename(&fw_vfs, fw_vfs.root, "/home/user/Desktop/d2-a.txt", fw_vfs.root,
                        "/home/user/Desktop/zz-moved.txt"), 0);
    fw_desk_fresh();
    CHECK(fw_kept_at("zz-moved.txt", 5, 4));
    CHECK(fw_kept_at("d2-b.bin", 0, (uint32_t)fw_desk_icon("d2-b.bin") + 1u));     /* no other moved */
    static char now[8192];
    CHECK(fw_cat(DESK_LAYOUT_FILE, now, sizeof(now)) > 0 && strstr(now, "\n530 390 zz-moved.txt\n"));
    CHECK(strstr(now, "d2-a.txt") == NULL);
    /* In Files, then Ctrl+Z and Ctrl+Y there. */
    fw_files_home();
    fw_go("/home/user/Desktop");
    fw_key(KEY_END, 0, 0);                      /* the last item in view */
    CHECK(fw_select("zz-moved.txt"));
    fw_rename_files("d2-a.txt");
    fw_desk_settle();
    CHECK(fw_exists("/home/user/Desktop/d2-a.txt"));
    CHECK(fw_kept_at("d2-a.txt", 5, 4));
    fw_ctrl('z');
    fw_desk_settle();
    CHECK(fw_kept_at("zz-moved.txt", 5, 4));
    fw_ctrl('y');
    fw_desk_settle();
    CHECK(fw_kept_at("d2-a.txt", 5, 4));
    fw_go("/home/user");
    /* The folder likewise. */
    fw_desk_drop(fw_desk_icon("d2-dir"), 20 + 7 * 102, 22 + 1 * 92);
    CHECK_EQ(vfs_rename(&fw_vfs, fw_vfs.root, "/home/user/Desktop/d2-dir", fw_vfs.root,
                        "/home/user/Desktop/a-dir"), 0);
    fw_desk_fresh();
    CHECK(fw_kept_at("a-dir", 7, 1));
    CHECK_EQ(vfs_rename(&fw_vfs, fw_vfs.root, "/home/user/Desktop/a-dir", fw_vfs.root,
                        "/home/user/Desktop/d2-dir"), 0);
    fw_desk_fresh();
    CHECK(fw_kept_at("d2-dir", 7, 1));
    /* The same inode number with another generation, kind or filesystem (as
     * a file made after another was deleted): not that item. */
    for (int k = 0; k < 4; k++) {
        const char *from = k & 1 ? "/home/user/Desktop/zz-moved.txt" : "/home/user/Desktop/d2-a.txt";
        const char *to = k & 1 ? "/home/user/Desktop/d2-a.txt" : "/home/user/Desktop/zz-moved.txt";
        fw_desk_drop(fw_desk_icon(from + 19), 20 + 5 * 102, 22 + 4 * 92);
        CHECK(fw_kept_at(from + 19, 5, 4));
        struct files_folder *f = fa_dfolder();
        struct fa_lay_id *id = fa_d->lay_id[f == &fa_d->folder[1] ? 1 : 0];
        int32_t at = -1;
        for (uint32_t i = 0; i < f->n; i++)
            if (id[i].name_off == f->e[fw_desk_icon(from + 19) - 1].name_off)
                at = (int32_t)i;
        CHECK(at >= 0);
        if (at < 0)
            break;
        if (k == 0)
            id[at].gen ^= 1u;
        else if (k == 1)
            id[at].kind = FILES_K_DIR;
        else if (k == 2)
            id[at].fs_id ^= 1u;
        else
            id[at].ino ^= 0x10000u;
        CHECK_EQ(vfs_rename(&fw_vfs, fw_vfs.root, from, fw_vfs.root, to), 0);
        fw_desk_fresh();
        CHECK(fw_desk_icon(to + 19) > 0 && !fw_kept_at(to + 19, 5, 4));
    }
    /* Two items' names exchanged between two readings: each name's own
     * place stays with the name (the layout file goes by names). */
    fw_desk_drop(fw_desk_icon("d2-a.txt"), 20 + 5 * 102, 22 + 4 * 92);
    CHECK_EQ(vfs_rename(&fw_vfs, fw_vfs.root, "/home/user/Desktop/d2-a.txt", fw_vfs.root, "/home/user/d2-x"), 0);
    CHECK_EQ(vfs_rename(&fw_vfs, fw_vfs.root, "/home/user/Desktop/d2-c.txt", fw_vfs.root,
                        "/home/user/Desktop/d2-a.txt"), 0);
    CHECK_EQ(vfs_rename(&fw_vfs, fw_vfs.root, "/home/user/d2-x", fw_vfs.root, "/home/user/Desktop/d2-c.txt"), 0);
    fw_desk_fresh();
    CHECK(fw_kept_at("d2-a.txt", 5, 4));
    fw_d2_end();
}

/* The saves that wait (backlog, the owner, 27 Dec 2026): a pin added while
 * a copy runs is saved at its end, the copy whole; View works then, Sort
 * by is refused; a waiting places save is not made while a reading is
 * wanted, nor under an open dialog. */
static void test_d2_waits(void)
{
    static char big[FW_BIG + 1], was[8192], now[8192];
    char buf[256];
    fw_d2_begin();
    memset(big, 'p', FW_BIG);
    fw_file("/home/user/Desktop/d2-big.bin", big);
    fw_desk_fresh();
    fw_desk_drop(fw_desk_icon("d2-c.txt"), 20 + 5 * 102, 22 + 5 * 92);
    CHECK_EQ(fa_m->tpins.n, 0);
    CHECK_EQ(fa_m->pins.n, 0);
    fw_desk_click(fw_desk_icon("d2-big.bin"));
    CHECK(fw_desk_key(KEY_CHAR, 'c', KEY_CTRL) && fw_desk_key(KEY_CHAR, 'v', KEY_CTRL));
    files_app_poll(++fw_now);
    files_app_poll(++fw_now);
    CHECK(fa_job == FA_JOB_PASTE);
    fw_klog_clear();
    files_app_tpin_key("/home/user/Desktop/d2-c.txt", false);
    files_app_tpin_key("/home/user/Desktop/d2-dir", false);
    CHECK(fa_m->tpins.n == 2 && fw_tb_n == 2);          /* shown at once */
    CHECK_EQ(fw_cat(TPINS_FILE, buf, sizeof(buf)), 0);
    CHECK(fw_klog_has("Taskbar: the pins wait for the action to end (pinned)"));
    CHECK_EQ(pins_add(&fa_m->pins, "/home/user/Desktop/d2-a.txt", 27), PINS_OK);
    CHECK_EQ(fa_pins_save("pinned"), 0);
    CHECK(fw_klog_has("M panel: the pins wait for the action to end (pinned)"));
    /* View while it runs: at once, its save after; Sort by: refused. */
    CHECK(fw_cat(DESK_LAYOUT_FILE, was, sizeof(was)) > 0);
    files_app_menu(UI_MENU_D_SMALL);
    CHECK(fa_di.size == DESK_SIZE_SMALL && fa_d->lay_wait && fa_job == FA_JOB_PASTE);
    CHECK(fw_cat(DESK_LAYOUT_FILE, now, sizeof(now)) > 0 && strcmp(now, was) == 0);
    uint16_t cell0 = fa_d->lay_cell[0];
    files_app_menu(UI_MENU_D_SORT_SIZE);
    CHECK(fa_d->lay_cell[0] == cell0 && !fw_klog_has("icons sorted"));
    if (files_app_dialog_open())
        CHECK(fw_dlg_says(FW_BUSY) && files_app_dialog_key(KEY_ESC, true));
    fw_desk_settle();
    CHECK_EQ(fw_size("/home/user/Desktop/d2-big 2.bin"), FW_BIG);       /* the copy whole */
    CHECK(!fw_klog_has("action stopped"));
    CHECK(!fa_d->pins_why[0] && !fa_d->pins_why[1]);
    CHECK(fw_cat(TPINS_FILE, buf, sizeof(buf)) > 0);
    CHECK(strcmp(buf, "/home/user/Desktop/d2-c.txt\n/home/user/Desktop/d2-dir\n") == 0);
    CHECK(fw_cat(PINS_FILE, buf, sizeof(buf)) > 0 && strcmp(buf, "/home/user/Desktop/d2-a.txt\n") == 0);
    CHECK(fw_cat(DESK_LAYOUT_FILE, now, sizeof(now)) > 0 && strstr(now, "\nsize=small auto=0 align=1 show=1\n"));
    CHECK(fw_klog_has("Files: desktop: the icon places wait for the action to end (the icons' size)"));
    CHECK(fw_klog_has("Files: desktop: the icon places saved ("));      /* by the copy's reading, or by the poll */
    files_app_tpin_key("/home/user/Desktop/d2-c.txt", true);
    files_app_tpin_key("/home/user/Desktop/d2-dir", true);
    CHECK(pins_remove(&fa_m->pins, 0) && fa_pins_save("unpinned") == 0);
    CHECK_EQ(vfs_unlink(&fw_vfs, fw_vfs.root, "/home/user/Desktop/d2-big.bin"), 0);
    CHECK_EQ(vfs_unlink(&fw_vfs, fw_vfs.root, "/home/user/Desktop/d2-big 2.bin"), 0);
    fw_desk_fresh();
    /* A save waiting while a reading is wanted: not in that pass. */
    fa_d->lay_wait = true;
    fa_dwant = true;
    fw_klog_clear();
    files_app_poll(++fw_now);
    CHECK(fa_d->lay_wait && !fw_klog_has("the icon places saved"));
    fw_desk_settle();
    CHECK(!fa_d->lay_wait && fw_klog_has("the icon places saved"));
    /* Under an open dialog: after it is closed; the pins' likewise. */
    fa_dlg_message("A test message.");
    fa_d->lay_wait = true;
    fa_d->pins_why[1] = "pinned";
    fw_klog_clear();
    files_app_poll(++fw_now);
    files_app_poll(++fw_now);
    CHECK(fa_d->lay_wait && fa_d->pins_why[1] && !fw_klog_has("saved"));
    CHECK(fw_dlg_says("A test message."));
    CHECK(files_app_dialog_key(KEY_ESC, true));
    fw_desk_settle();
    CHECK(!fa_d->lay_wait && !fa_d->pins_why[1] && fw_klog_has("the icon places saved"));
    /* A file named as an app is pinned (its path), the app is not. */
    fw_file("/home/user/Desktop/Console", "x\n");
    files_app_tpin_key("/home/user/Desktop/Console", false);
    CHECK_EQ(fa_m->tpins.n, 1);
    CHECK(fw_cat(TPINS_FILE, buf, sizeof(buf)) > 0 && strcmp(buf, "/home/user/Desktop/Console\n") == 0);
    files_app_tpin_key("/home/user/Desktop/Console", true);
    CHECK_EQ(fa_m->tpins.n, 0);
    CHECK_EQ(vfs_unlink(&fw_vfs, fw_vfs.root, "/home/user/Desktop/Console"), 0);
    fw_d2_end();
}

/* ---- 1.6a S4c-2 (docs/plans/1.6.md R-26): a damaged layout file is copied
 * before it is replaced, and there is no dead end ---- */

#define FW_DAMAGED     DESK_LAYOUT_FILE ".damaged"
#define FW_DAMAGED_NEW DESK_LAYOUT_FILE ".damaged.new"
#define FW_DEAD_END "Icon places are not being saved. Damaged file: " DESK_LAYOUT_FILE \
                    " Move it to the Trash or a folder to save again."
/* This version's file with two good places, then a line no reader takes. */
#define FW_BROKEN "madire-desktop-layout 2\nsize=medium auto=0 align=1 show=1\n20 22 /trash\n326 298 d2-a.txt\n" \
                  "zz-broken line\n"

#define FW_DAMAGED_2   FW_DAMAGED "-2"

/* 1.6a S5-1 (R-28): the damaged copies' names: k 1 desktop-layout.damaged, 2 to 9 with "-<k>" after it. */
static const char *fw_copy_name(int k)
{
    static char p[80];
    if (k == 1)
        return FW_DAMAGED;
    ksnprintf(p, sizeof(p), FW_DAMAGED "-%u", (unsigned)k);
    return p;
}

/* path removed if it is there; FW_DAMAGED: every damaged copy (R-28). */
static void fw_gone(const char *path)
{
    bool copies = strcmp(path, FW_DAMAGED) == 0;
    for (int k = 1; k <= (copies ? 9 : 1); k++) {
        const char *p = copies ? fw_copy_name(k) : path;
        if (fw_exists(p))
            CHECK_EQ(vfs_unlink(&fw_vfs, fw_vfs.root, p), 0);
    }
}

static bool fw_same_file(const char *path, const char *want, uint64_t n)
{
    static char got[40960];
    int64_t r = fw_cat(path, got, sizeof(got));
    return r == (int64_t)n && memcmp(got, want, n) == 0;
}

/* How many damaged copies there are, and how many hold exactly these bytes. */
static int fw_copies(void)
{
    int n = 0;
    for (int k = 1; k <= 9; k++)
        n += fw_exists(fw_copy_name(k));
    return n;
}

static int fw_copied(const char *want, uint64_t n)
{
    int c = 0;
    for (int k = 1; k <= 9; k++)
        c += fw_exists(fw_copy_name(k)) && fw_same_file(fw_copy_name(k), want, n);
    return c;
}

/* The layout file moved to /home/user/kept-layout, as a user would in Files. */
static void fw_lay_away(void)
{
    CHECK_EQ(vfs_rename(&fw_vfs, fw_vfs.root, DESK_LAYOUT_FILE, fw_vfs.root, "/home/user/kept-layout"), 0);
}

/* The layout file as given (n bytes), then the boot's reading of it. */
static void fw_lay_boot(const char *text, uint64_t n)
{
    fw_gone(DESK_LAYOUT_FILE);
    fw_lay_file(text, n);
    fa_d->lay_said = false;
    fa_d->lay_keep = FA_KEEP_NONE;
    fw_klog_clear();
    fw_lay_again();
}

static void fw_drag_a(uint32_t col, uint32_t row)
{
    fw_desk_drop(fw_desk_icon("d2-a.txt"), 20 + (int32_t)col * 102, 22 + (int32_t)row * 92);
}

/* Written first (reproduced on S4c-1's code, 1 Jan 2027: the readable
 * places were lost at the first icon move). */
static void test_s4c_damaged(void)
{
    static char now[8192];
    uint64_t n = strlen(FW_BROKEN);
    fw_d2_begin();
    fw_lay_boot(FW_BROKEN, n);
    CHECK(fw_klog_has("Files: desktop: the icon places file was refused (a bad line): the icons arranged"));
    CHECK(fw_same_file(DESK_LAYOUT_FILE, FW_BROKEN, n) && !fw_exists(FW_DAMAGED));     /* reading alone changes nothing */
    fw_drag_a(5, 5);
    CHECK(fw_in_cell(fw_desk_icon("d2-a.txt"), 5, 5));
    CHECK(fw_same_file(FW_DAMAGED, FW_BROKEN, n));                  /* the damaged file, byte for byte */
    CHECK(!fw_exists(FW_DAMAGED_NEW));
    CHECK(fw_cat(DESK_LAYOUT_FILE, now, sizeof(now)) > 0 && strstr(now, "\n530 482 d2-a.txt\n") && !strstr(now, "zz"));
    CHECK(!files_app_dialog_open());
    /* The next moves copy nothing more: the copy is the damaged file still. */
    fw_drag_a(6, 5);
    CHECK(fw_same_file(FW_DAMAGED, FW_BROKEN, n));
    fw_lay_again();
    CHECK(fw_in_cell(fw_desk_icon("d2-a.txt"), 6, 5));          /* and it comes back */
    fw_gone(FW_DAMAGED);
    fw_d2_end();
}

/* The copy fails (a write error, a full disk, a write that stores other
 * bytes than it says, a folder in the place of the copy's .new, R-28: all
 * nine names taken, one by a folder): the damaged file and the earlier
 * copies stay as they were, and the message names the file, says the
 * places are not being saved, and what to do; once a boot. */
static void test_s4c_copy_fails(void)
{
    uint64_t n = strlen(FW_BROKEN);
    fw_d2_begin();
    fw_gone(FW_DAMAGED);
    fw_file(FW_DAMAGED, "an earlier copy\n");
    for (int k = 0; k < 5; k++) {
        fw_lay_boot(FW_BROKEN, n);
        if (k == 3) {
            fw_dir(FW_DAMAGED_NEW);
            fw_dir(FW_DAMAGED_NEW "/in");
        }
        if (k == 4) {
            CHECK_EQ(vfs_rmdir(&fw_vfs, fw_vfs.root, FW_DAMAGED_NEW "/in"), 0);
            CHECK_EQ(vfs_rmdir(&fw_vfs, fw_vfs.root, FW_DAMAGED_NEW), 0);
            fw_dir(FW_DAMAGED_2);
            for (int i = 3; i <= 9; i++)
                fw_file(fw_copy_name(i), "an earlier copy\n");
        }
        fw_weio = k == 0;
        fw_wleft = k == 1 ? 0 : -1;
        fw_wnospc = fw_disk = k == 1;
        fw_wflip = k == 2;
        fw_writes = 0;
        fw_drag_a(5, 5);
        CHECK(k != 4 || fw_writes == 0);        /* no free name: nothing is written for it */
        fw_weio = fw_wnospc = fw_wflip = fw_disk = false;
        fw_wleft = -1;
        /* F5: on a full disk (k 1) moving the file frees nothing: its own words */
        CHECK(fw_dlg_says(k == 1 ? "Icon places are not being saved: the disk is full. Delete some files, then move an icon."
                                 : FW_DEAD_END));
        CHECK(fw_klog_has("Files: desktop: the damaged icon places file could not be copied to " FW_DAMAGED " ("));
        CHECK(fw_same_file(DESK_LAYOUT_FILE, FW_BROKEN, n));
        CHECK(fw_exists(FW_DAMAGED_NEW) == (k == 3) && !fw_exists(DESK_LAYOUT_FILE_NEW));
        CHECK_EQ(fw_copied("an earlier copy\n", 16), k == 4 ? 8 : 1);
        CHECK_EQ(fw_copies(), k == 4 ? 9 : 1);
        CHECK(k < 4 || fw_klog_has("(all nine names are taken)"));
        CHECK(fw_in_cell(fw_desk_icon("d2-a.txt"), 5, 5));      /* the change stays on the screen */
        CHECK(files_app_dialog_key(KEY_ESC, true));
        /* Once a boot; the next change tries the copy again. */
        fw_drag_a(4, 5);
        CHECK(!files_app_dialog_open());
        if (k < 3) {
            CHECK(fw_same_file(FW_DAMAGED_2, FW_BROKEN, n) && !fw_same_file(DESK_LAYOUT_FILE, FW_BROKEN, n));
            CHECK(fw_same_file(FW_DAMAGED, "an earlier copy\n", 16));       /* R-28: never replaced */
            fw_gone(FW_DAMAGED);
            fw_file(FW_DAMAGED, "an earlier copy\n");
        } else {
            CHECK(fw_same_file(DESK_LAYOUT_FILE, FW_BROKEN, n));
        }
    }
    /* No dead end: the file moved to the Trash's or another folder, and
     * saving works again without a restart. */
    fw_lay_away();
    fw_klog_clear();
    fw_drag_a(6, 5);
    CHECK(!files_app_dialog_open() && fw_klog_has("Files: desktop: the icon places saved ("));
    fw_lay_again();
    CHECK(fw_in_cell(fw_desk_icon("d2-a.txt"), 6, 5));
    CHECK(fw_same_file("/home/user/kept-layout", FW_BROKEN, n));
    fw_gone("/home/user/kept-layout");
    CHECK_EQ(vfs_rmdir(&fw_vfs, fw_vfs.root, FW_DAMAGED_2), 0);
    fw_gone(FW_DAMAGED);
    fw_d2_end();
}

/* 1.6a S5-1 (B1, R-28; written first): no earlier copy is ever replaced:
 * each damaged file, a different one at every boot, takes the next free
 * name, a freed one too; the same bytes again make no new copy (a power cut
 * between the copy and the save), but never by a copy a program has open. */
static void fw_held_open(const char *path);     /* below */
static void fw_held_close(void);

static void test_s5_copies(void)
{
    static char text[10][200];
    fw_d2_begin();
    fw_gone(FW_DAMAGED);
    for (int k = 1; k <= 9; k++) {
        ksnprintf(text[k], sizeof(text[k]), "%snumber %u\n", FW_BROKEN, (unsigned)k);
        fw_lay_boot(text[k], strlen(text[k]));
        fw_drag_a(5, k % 2 ? 5 : 4);
        CHECK(!files_app_dialog_open() && fw_klog_has("Files: desktop: the icon places saved ("));
        CHECK_EQ(fw_copies(), k);
        for (int i = 1; i <= k; i++)
            CHECK(fw_same_file(fw_copy_name(i), text[i], strlen(text[i])));
    }
    /* The fifth again: nothing new, the places saved. */
    fw_lay_boot(text[5], strlen(text[5]));
    fw_drag_a(6, 5);
    CHECK_EQ(fw_copies(), 9);
    CHECK(fw_klog_has("Files: desktop: the damaged icon places file is kept already as " FW_DAMAGED "-5: "));
    CHECK(!fw_klog_has("file copied to") && fw_klog_has("Files: desktop: the icon places saved ("));
    CHECK(!fw_same_file(DESK_LAYOUT_FILE, text[5], strlen(text[5])) && !fw_exists(FW_DAMAGED_NEW));
    /* A freed name is taken; as long as an earlier copy, other bytes. */
    CHECK_EQ(vfs_unlink(&fw_vfs, fw_vfs.root, FW_DAMAGED "-3"), 0);
    text[0][0] = '\0';
    ksnprintf(text[0], sizeof(text[0]), "%snumber %u\n", FW_BROKEN, 0u);
    fw_lay_boot(text[0], strlen(text[0]));
    fw_drag_a(5, 5);
    CHECK(fw_same_file(FW_DAMAGED "-3", text[0], strlen(text[0])) && fw_copies() == 9);
    CHECK(fw_klog_has("Files: desktop: the damaged icon places file copied to " FW_DAMAGED "-3: "));
    /* A copy with these bytes, open in a program, may still change: copied again. */
    fw_gone(FW_DAMAGED);
    fw_file(FW_DAMAGED, text[1]);
    fw_lay_boot(text[1], strlen(text[1]));
    fw_held_open(FW_DAMAGED);
    fw_drag_a(6, 5);
    CHECK_EQ(fw_copied(text[1], strlen(text[1])), 2);
    fw_held_close();
    fw_gone(FW_DAMAGED);
    fw_d2_end();
}

/* A file over the limit is never copied and never written over; moved
 * away, an icon move is saved and comes back, with no message. A file of
 * exactly the limit is copied whole. */
static void test_s4c_oversize(void)
{
    static char big[DESK_LAYOUT_FILE_MAX + 1u];
    memset(big, 'q', sizeof(big));
    memcpy(big, "madire-desktop-layout 2\n", 24);
    fw_d2_begin();
    fw_gone(FW_DAMAGED);
    fw_lay_boot(big, sizeof(big));
    CHECK(fw_klog_has("Files: desktop: the icon places file was refused (too big): the icons arranged"));
    fw_drag_a(5, 5);
    CHECK(fw_dlg_says(FW_DEAD_END));
    CHECK(files_app_dialog_key(KEY_ESC, true));
    CHECK(fw_same_file(DESK_LAYOUT_FILE, big, sizeof(big)) && !fw_exists(FW_DAMAGED) && !fw_exists(FW_DAMAGED_NEW));
    fw_drag_a(4, 5);
    CHECK(!files_app_dialog_open() && fw_same_file(DESK_LAYOUT_FILE, big, sizeof(big)));
    fw_lay_away();
    fw_drag_a(6, 5);
    fa_d->lay_said = false;
    fw_lay_again();
    CHECK(fw_in_cell(fw_desk_icon("d2-a.txt"), 6, 5) && !files_app_dialog_open());
    CHECK(fw_same_file("/home/user/kept-layout", big, sizeof(big)) && !fw_exists(FW_DAMAGED));
    fw_gone("/home/user/kept-layout");
    /* The limit itself. */
    fw_d2_clean();
    fw_lay_boot(big, sizeof(big) - 1u);
    fw_drag_a(5, 5);
    CHECK(!files_app_dialog_open() && fw_same_file(FW_DAMAGED, big, sizeof(big) - 1u));
    CHECK(!fw_same_file(DESK_LAYOUT_FILE, big, sizeof(big) - 1u));
    fw_gone(FW_DAMAGED);
    fw_d2_end();
}

/* The file refused at the start is another one by the save: a good one, a
 * later version's: neither is copied or written over. */
static void test_s4c_changed_since(void)
{
    static const char good[] = "madire-desktop-layout 2\nsize=small auto=0 align=1 show=1\n";
    static const char later[] = "madire-desktop-layout 3\nwhatever\n";
    const char *const put[2] = { good, later };
    fw_d2_begin();
    fw_gone(FW_DAMAGED);
    for (int k = 0; k < 2; k++) {
        fw_lay_boot(FW_BROKEN, strlen(FW_BROKEN));
        fw_gone(DESK_LAYOUT_FILE);
        fw_file(DESK_LAYOUT_FILE, put[k]);
        fw_drag_a(5, 5);
        CHECK(fw_same_file(DESK_LAYOUT_FILE, put[k], strlen(put[k])) && !fw_exists(FW_DAMAGED));
        if (k == 0) {
            CHECK(fw_dlg_says("Icon places not saved: the file changed since the start. Restart to use it."));
            CHECK(files_app_dialog_key(KEY_ESC, true));
        } else {
            CHECK(!files_app_dialog_open());    /* F4's decision: a later version's stays silent, only logged */
            CHECK(fw_klog_has("Files: desktop: the icon places not saved (a move): a later version's file is kept"));
        }
    }
    fw_d2_end();
}

/* ---- 1.6a S4c-2 (docs/plans/1.6.md, C4): the saved settings' file ---- */

#define FW_SET_TEXT(m, a, b, g) "madire-settings 1\nmode=" m "\naccent=" a "\nbackground=" b "\nglass=" g "\n"

static const struct settings fw_set_default = { false, SETTINGS_BLUE, SETTINGS_WALLPAPER, SETTINGS_MEDIUM };

static bool fw_set_is(const struct settings *s, bool light, int accent, int background, int glass)
{
    return s->light == light && s->accent == accent && s->background == background && s->glass == glass;
}

/* The file as given (null: none), then a start's reading of it. */
static struct settings fw_set_boot(const char *text)
{
    struct settings s = { true, 99, 99, 99 };
    fw_gone(SETTINGS_FILE);
    if (text)
        fw_file(SETTINGS_FILE, text);
    fw_klog_clear();
    files_app_settings_load(&s);
    return s;
}

static void test_s4c_set_load(void)
{
    static const struct {
        const char *text, *why;
    } bad[] = {
        { "", "not a settings file" },
        { "madire-settings 2\n", "a later version" },
        { FW_SET_TEXT("light", "teal", "pink", "strong"), "a wrong value" },
        { "madire-settings 1\nmode=light\n", "a line missing" },
    };
    fw_d2_begin();
    fw_disk = true;
    struct settings s = fw_set_boot(0);
    CHECK(settings_same(&s, &fw_set_default));
    CHECK(fw_klog_has("settings: no settings file; the defaults used"));
    s = fw_set_boot(FW_SET_TEXT("light", "teal", "ocean", "strong"));
    CHECK(fw_set_is(&s, true, SETTINGS_TEAL, SETTINGS_OCEAN, SETTINGS_STRONG));
    CHECK(fw_klog_has("settings: read from /home/user/.config/madire/settings: Light, Teal, Ocean, Strong"));
    files_app_settings_next(&s);
    CHECK(fw_set_is(&s, true, SETTINGS_TEAL, SETTINGS_OCEAN, SETTINGS_STRONG));
    for (uint32_t k = 0; k < sizeof(bad) / sizeof(bad[0]); k++) {
        s = fw_set_boot(bad[k].text);
        CHECK(settings_same(&s, &fw_set_default));
        char line[120];
        ksnprintf(line, sizeof(line), "settings: /home/user/.config/madire/settings ignored (%s); the defaults used",
                  bad[k].why);
        CHECK(fw_klog_has(line));
        CHECK(fw_same_file(SETTINGS_FILE, bad[k].text, strlen(bad[k].text)));      /* reading changes nothing */
    }
    /* Not read: an I/O error, a short read, a folder in its place. */
    for (int k = 0; k < 3; k++) {
        fw_gone(SETTINGS_FILE);
        if (k == 2)
            fw_dir(SETTINGS_FILE);
        else
            fw_file(SETTINGS_FILE, FW_SET_TEXT("light", "teal", "ocean", "strong"));
        fw_reio = k == 0;
        fw_rzero = k == 1;
        fw_klog_clear();
        s.light = true;
        files_app_settings_load(&s);
        fw_reio = fw_rzero = false;
        CHECK(settings_same(&s, &fw_set_default));
        CHECK(fw_klog_has(k == 2 ? "settings ignored (not a regular file); the defaults used"
                                 : "settings ignored (a disk error occurred); the defaults used"));
    }
    CHECK_EQ(vfs_rmdir(&fw_vfs, fw_vfs.root, SETTINGS_FILE), 0);
    /* A read that gives a few bytes at a time is read whole. */
    fw_file(SETTINGS_FILE, FW_SET_TEXT("light", "slate", "graphite", "subtle"));
    fw_rmax = 7;
    files_app_settings_load(&s);
    fw_rmax = 0;
    CHECK(fw_set_is(&s, true, SETTINGS_SLATE, SETTINGS_GRAPHITE, SETTINGS_SUBTLE));
    fw_gone(SETTINGS_FILE);
    fw_disk = false;
    fw_d2_end();
}

static void test_s4c_set_save(void)
{
    const char *want = FW_SET_TEXT("light", "teal", "wallpaper", "medium");
    struct settings s, teal = { true, SETTINGS_TEAL, SETTINGS_WALLPAPER, SETTINGS_MEDIUM };
    fw_d2_begin();
    fw_disk = true;
    (void)fw_set_boot(0);
    /* Nothing new: nothing written. */
    files_app_settings_save(&fw_set_default, "the mode");
    CHECK(!fw_exists(SETTINGS_FILE));
    /* A change: the file whole, no settings.new left, one left before removed and never read. */
    fw_file(SETTINGS_FILE_NEW, FW_SET_TEXT("dark", "rose", "sand", "subtle") "left");
    fa_d->lay_on = true;            /* icon places there are, which a save of theirs would write */
    files_app_settings_save(&teal, "the accent");
    fa_d->lay_on = false;
    CHECK(fw_same_file(SETTINGS_FILE, want, strlen(want)) && !fw_exists(SETTINGS_FILE_NEW));
    CHECK(fw_klog_has("settings: saved: the accent: Light, Teal, Wallpaper, Medium"));
    files_app_settings_load(&s);
    CHECK(settings_same(&s, &teal));
    /* m11: the layout file is never touched by it. */
    CHECK(!fw_exists(DESK_LAYOUT_FILE) && !fw_exists(DESK_LAYOUT_FILE_NEW));
    /* A damaged file is replaced by a change, and only then. */
    s = fw_set_boot("madire-settings 1\nnonsense\n");
    files_app_settings_save(&s, "the mode");
    CHECK(fw_same_file(SETTINGS_FILE, "madire-settings 1\nnonsense\n", 27));
    files_app_settings_save(&teal, "the accent");
    CHECK(fw_same_file(SETTINGS_FILE, want, strlen(want)) && !files_app_dialog_open());
    /* Live mode: nothing written, and the next start has the defaults. */
    fw_gone(SETTINGS_FILE);
    (void)fw_set_boot(0);
    fw_disk = false;
    files_app_settings_save(&teal, "the accent");
    CHECK(!fw_exists(SETTINGS_FILE) && !files_app_dialog_open());
    CHECK(fw_klog_has("settings: not saved (the accent): Live mode: kept until the power-off"));
    files_app_settings_next(&s);
    CHECK(settings_same(&s, &fw_set_default));
    fw_d2_end();
}

/* A save that fails leaves the old file, and is said once a boot. */
static void test_s4c_set_fails(void)
{
    static const char *const said[5] = { "a disk error occurred", "the disk is full", "a disk error occurred",
                                         "/home is read-only", "the disk is full" };
    const char *old = FW_SET_TEXT("dark", "blue", "night", "medium");
    struct settings s, teal = { false, SETTINGS_TEAL, SETTINGS_NIGHT, SETTINGS_MEDIUM };
    char msg[200];
    fw_d2_begin();
    fw_disk = true;
    for (int k = 0; k < 5; k++) {
        (void)fw_set_boot(old);
        int (*rw)(void *) = fw_ops.writable;
        fw_weio = k == 0;
        fw_wleft = k == 1 ? 0 : -1;
        fw_wnospc = k == 1;
        fw_wset = k == 2;                           /* a good file, but not what was chosen */
        if (k == 3)
            fw_ops.writable = fw_readonly;
        fw_wmax = k == 4 ? 20 : 0;                  /* a short write, then nothing more: full (V4) */
        fw_wleft = k == 4 ? 1 : fw_wleft;
        files_app_settings_save(&teal, "the accent");
        ksnprintf(msg, sizeof(msg), "Settings can't be saved because %s. They'll last until you turn Madire off.", said[k]);
        CHECK(fw_dlg_says(msg));
        CHECK(files_app_dialog_key(KEY_ESC, true));
        CHECK(fw_klog_has("settings: not saved (the accent): "));
        files_app_settings_save(&teal, "the accent");
        CHECK(!files_app_dialog_open());            /* once a boot */
        fw_weio = fw_wnospc = fw_wset = false;
        fw_wleft = -1;
        fw_wmax = 0;
        fw_ops.writable = rw;
        CHECK(fw_same_file(SETTINGS_FILE, old, strlen(old)) && !fw_exists(SETTINGS_FILE_NEW));
        files_app_settings_next(&s);
        CHECK(fw_set_is(&s, false, SETTINGS_BLUE, SETTINGS_NIGHT, SETTINGS_MEDIUM));
        files_app_settings_save(&teal, "the accent");       /* the next change is saved again */
        CHECK(!fw_same_file(SETTINGS_FILE, old, strlen(old)));
    }
    fw_gone(SETTINGS_FILE);
    fw_disk = false;
    fw_d2_end();
}

/* A later version's file, one not read at the start and a folder in its
 * place are never written over; moved away, saving works again. */
static void test_s4c_set_kept(void)
{
    static const char later[] = "madire-settings 2\nmode=light\nfont=large\n";
    const char *good = FW_SET_TEXT("light", "rose", "sand", "strong");
    struct settings s, teal = { false, SETTINGS_TEAL, SETTINGS_WALLPAPER, SETTINGS_MEDIUM };
    fw_d2_begin();
    fw_disk = true;
    for (int k = 0; k < 2; k++) {
        const char *there = k ? good : later;
        fw_gone(SETTINGS_FILE);
        fw_file(SETTINGS_FILE, there);
        fw_reio = k == 1;
        files_app_settings_load(&s);
        fw_reio = false;
        files_app_settings_save(&teal, "the accent");
        CHECK(fw_same_file(SETTINGS_FILE, there, strlen(there)) && !fw_exists(SETTINGS_FILE_NEW));
        CHECK(fw_dlg_says(k ? "Settings can't be saved because the settings file can't be read. They'll last until you "
                              "turn Madire off."
                            : "Settings can't be saved because a later version's file is there. They'll last until you "
                              "turn Madire off."));      /* whole: the dialog's three lines hold it */
        CHECK(files_app_dialog_key(KEY_ESC, true));
        files_app_settings_next(&s);
        CHECK(settings_same(&s, &fw_set_default));
        fw_gone(SETTINGS_FILE);
        files_app_settings_save(&teal, "the accent");
        files_app_settings_next(&s);
        CHECK(settings_same(&s, &teal) && fw_exists(SETTINGS_FILE) && !files_app_dialog_open());
    }
    /* A later version's file put there after the start. */
    (void)fw_set_boot(0);
    fw_file(SETTINGS_FILE, later);
    files_app_settings_save(&teal, "the accent");
    CHECK(fw_same_file(SETTINGS_FILE, later, strlen(later)) && files_app_dialog_open());
    CHECK(files_app_dialog_key(KEY_ESC, true));
    fw_gone(SETTINGS_FILE);
    fw_dir(SETTINGS_FILE);
    files_app_settings_load(&s);
    files_app_settings_save(&teal, "the accent");
    CHECK(fw_dlg_says("Settings can't be saved because its settings file is not a regular file. They'll last until you "
                      "turn Madire off."));
    CHECK(files_app_dialog_key(KEY_ESC, true));
    CHECK_EQ(vfs_rmdir(&fw_vfs, fw_vfs.root, SETTINGS_FILE), 0);
    fw_disk = false;
    fw_d2_end();
}

/* Shut down, Restart, the Console's poweroff and reboot, as desktop.c and
 * console.c make it: the action stopped, then the waiting saves (F3, R2). */
static void fw_shutdown(void)
{
    files_app_end("shutting down");
}

/* A save waits while an action runs (its guard sees no foreign change) and
 * under the desktop's dialog; the newest choice is the one saved; a choice
 * taken back while it waits needs no save. View from Settings. */
static void test_s4c_set_waits(void)
{
    static char big[FW_BIG + 1];
    const char *want = FW_SET_TEXT("light", "teal", "wallpaper", "medium");
    struct settings s, teal = { true, SETTINGS_TEAL, SETTINGS_WALLPAPER, SETTINGS_MEDIUM };
    struct settings rose = { true, SETTINGS_ROSE, SETTINGS_WALLPAPER, SETTINGS_MEDIUM };
    fw_d2_begin();
    fw_disk = true;
    memset(big, 'p', FW_BIG);
    fw_file("/home/user/Desktop/d2-big.bin", big);
    fw_desk_fresh();
    for (int k = 0; k < 3; k++) {
        (void)fw_set_boot(0);
        fw_desk_click(fw_desk_icon("d2-big.bin"));
        CHECK(fw_desk_key(KEY_CHAR, 'c', KEY_CTRL) && fw_desk_key(KEY_CHAR, 'v', KEY_CTRL));
        files_app_poll(++fw_now);
        files_app_poll(++fw_now);
        CHECK(fa_job == FA_JOB_PASTE);
        files_app_settings_save(&rose, "the accent");
        files_app_settings_save(&teal, "the mode");
        CHECK(!fw_exists(SETTINGS_FILE) && fw_klog_has("settings: the save waits for the action to end (the accent)"));
        files_app_settings_next(&s);
        CHECK(settings_same(&s, &teal));            /* the next start's, once saved */
        if (k == 1)
            files_app_settings_save(&fw_set_default, "the accent");    /* back as it was */
        if (k == 2) {
            fw_shutdown();                          /* Shut down while it runs: saved then */
            CHECK(fw_same_file(SETTINGS_FILE, want, strlen(want)));     /* by the flush, no pass after it */
        } else
            fw_desk_settle();
        files_app_poll(++fw_now);
        CHECK(!files_app_dialog_open() && fa_job == FA_JOB_NONE);
        if (k == 1)
            CHECK(!fw_exists(SETTINGS_FILE));
        else
            CHECK(fw_same_file(SETTINGS_FILE, want, strlen(want)) && fw_klog_has("settings: saved: the accent: Light, Teal,"));
        fw_desk_settle();
        fw_gone("/home/user/Desktop/d2-big 2.bin");
        fw_desk_fresh();
    }
    fw_gone("/home/user/Desktop/d2-big.bin");
    fw_desk_fresh();
    (void)fw_set_boot(0);
    fa_dlg_message("A question.");
    files_app_settings_save(&teal, "the mode");
    CHECK(fw_dlg_says("A question.") && !fw_exists(SETTINGS_FILE));
    files_app_poll(++fw_now);
    CHECK(!fw_exists(SETTINGS_FILE));
    CHECK(files_app_dialog_key(KEY_ESC, true));
    files_app_poll(++fw_now);
    CHECK(fw_same_file(SETTINGS_FILE, want, strlen(want)));
    fw_gone(SETTINGS_FILE);
    /* The View choices, as the desktop menu's rows; any other action: nothing. */
    uint16_t t = 0;
    fw_damage_calls = 0;
    struct rect was = ui_desk_bounds(&fa_di, fa_di.n);
    files_app_view_do(UI_MENU_D_LARGE);
    CHECK(fw_damaged(was) && fw_damaged(ui_desk_bounds(&fa_di, fa_di.n)));  /* painted again at once: before and now */
    files_app_view_do(UI_MENU_D_AUTO);
    CHECK_EQ(files_app_desk_child(UI_MENU_SUB_VIEW, &t), 1u << 4);
    CHECK_EQ(t, 1u | 1u << 3 | 1u << 4 | 1u << 5);
    files_app_view_do(UI_MENU_D_ALIGN);             /* greyed by Auto arrange */
    files_app_view_do(UI_MENU_D_SORT_NAME);
    files_app_view_do(UI_MENU_F_TRASH);
    (void)files_app_desk_child(UI_MENU_SUB_VIEW, &t);
    CHECK_EQ(t, 1u | 1u << 3 | 1u << 4 | 1u << 5);
    CHECK(fw_exists(DESK_LAYOUT_FILE) && !fw_exists(SETTINGS_FILE));    /* its own file, never the settings' */
    fw_disk = false;
    fw_d2_end();
}

/* 1.6a S4c-2 (docs/plans/1.6.md, section H2: S4c-m4 and S4c-m25): a stop
 * after EVERY file operation of a save (a name made, taken out or moved,
 * half a write, a write). The stress part cuts between disk
 * writes, but Madire sends a whole save to the disk at once, so a cut
 * inside a save is judged here: the settings file is the old or the new
 * one; the damaged icon places file is whole under its name or in the
 * copy; the earlier copy is never touched, the new one whole from its first
 * moment (1.6a S5-1, R-28); the icon places file is the damaged one or the
 * new one: each whole, never missing. */
static bool fw_cut_on;
static uint32_t fw_cut_n, fw_cut_bad[4];
static char fw_cut_lay[8192], fw_cut_set[512];

static void fw_cut(void)
{
    if (!fw_cut_on)
        return;
    bool broken = fw_same_file(DESK_LAYOUT_FILE, FW_BROKEN, strlen(FW_BROKEN));
    bool copied = fw_same_file(FW_DAMAGED_2, FW_BROKEN, strlen(FW_BROKEN));
    fw_cut_n++;
    fw_cut_bad[0] += !fw_same_file(SETTINGS_FILE, FW_SET_TEXT("dark", "blue", "wallpaper", "medium"),
                                   strlen(FW_SET_TEXT("dark", "blue", "wallpaper", "medium"))) &&
                     !fw_same_file(SETTINGS_FILE, fw_cut_set, strlen(fw_cut_set));
    fw_cut_bad[1] += !broken && !copied;
    fw_cut_bad[2] += !fw_same_file(FW_DAMAGED, "an earlier copy\n", 16) || (!copied && fw_copies() != 1);
    fw_cut_bad[3] += !broken && !fw_same_file(DESK_LAYOUT_FILE, fw_cut_lay, strlen(fw_cut_lay));
}

static int fw_cut_create(void *fs, struct vnode *dir, const char *name, size_t len, enum vnode_type type, uint32_t mode,
                         struct vnode **out)
{
    int r = ramfs_ops.create(fs, dir, name, len, type, mode, out);
    fw_cut();
    return r;
}

static void fw_cut_detach(void *fs, struct vnode *node)
{
    ramfs_ops.detach(fs, node);
    fw_cut();
}

static int fw_cut_move(void *fs, struct vnode *node, struct vnode *dir, const char *name, size_t len,
                       struct vnode *victim)
{
    int r = ramfs_ops.move(fs, node, dir, name, len, victim);
    fw_cut();
    return r;
}

static int64_t fw_cut_write(void *fs, struct vnode *file, uint64_t off, const void *buf, uint64_t len)
{
    uint64_t half = len / 2u;
    int64_t r = fw_write(fs, file, off, buf, half);
    fw_cut();
    if (r == (int64_t)half)
        r = fw_write(fs, file, off + half, (const char *)buf + half, len - half);
    fw_cut();
    return r == (int64_t)(len - half) ? (int64_t)len : r;
}

static void test_s4c_cut(void)
{
    const struct settings teal = { true, SETTINGS_TEAL, SETTINGS_WALLPAPER, SETTINGS_MEDIUM };
    const struct vfs_ops was = fw_ops;
    fw_d2_begin();
    fw_disk = true;
    for (int k = 0; k < 2; k++) {       /* 0: what the saves leave; 1: the same, judged after each operation */
        fw_gone(FW_DAMAGED);
        fw_file(FW_DAMAGED, "an earlier copy\n");
        fw_lay_boot(FW_BROKEN, strlen(FW_BROKEN));
        (void)fw_set_boot(FW_SET_TEXT("dark", "blue", "wallpaper", "medium"));
        fw_ops.create = fw_cut_create;
        fw_ops.detach = fw_cut_detach;
        fw_ops.move = fw_cut_move;
        fw_ops.write = fw_cut_write;
        fw_cut_on = k == 1;
        files_app_settings_save(&teal, "the accent");
        fw_drag_a(5, 5);
        fw_cut_on = false;
        fw_ops = was;
        CHECK(!files_app_dialog_open() && fw_same_file(FW_DAMAGED_2, FW_BROKEN, strlen(FW_BROKEN)));
        if (k == 0) {
            CHECK(fw_cat(SETTINGS_FILE, fw_cut_set, sizeof(fw_cut_set)) > 0);
            CHECK(fw_cat(DESK_LAYOUT_FILE, fw_cut_lay, sizeof(fw_cut_lay)) > 0 && strstr(fw_cut_lay, "530 482 d2-a.txt\n"));
        }
    }
    CHECK(strstr(fw_cut_set, "accent=teal\n") && fw_cut_n >= 12);   /* T2: the operations were seen */
    for (int i = 0; i < 4; i++)
        CHECK_EQ(fw_cut_bad[i], 0);
    fw_gone(FW_DAMAGED);
    fw_gone(SETTINGS_FILE);
    fw_disk = false;
    fw_d2_end();
}

/* ---- 1.6a S4c-2: the fresh-eyes review's F1 to F7 (the owner's decision
 * of 1 Jan 2027): written first, each shown to fail on the code before ---- */

#define FW_CHANGED "Icon places not saved: the file changed since the start. Restart to use it."
#define FW_CANT_READ "Icon places are not being saved. Can't read: " DESK_LAYOUT_FILE \
                     " Move it to the Trash or a folder to save again."
#define FW_FULL "Icon places are not being saved: the disk is full. Delete some files, then move an icon."
/* This version's file, whole: d2-a.txt in column 4, row 4. */
#define FW_GOOD "madire-desktop-layout 2\nsize=medium auto=0 align=1 show=1\n20 22 /trash\n428 390 d2-a.txt\n"
#define FW_LATER "madire-desktop-layout 3\nwhatever\n"

static uint64_t fw_ino(const char *path)
{
    struct vnode *n = NULL;
    return vfs_lookup(&fw_vfs, fw_vfs.root, path, &n) == 0 ? n->ino : 0;
}

/* As fw_same_file, the reading fault of fw_rino left out. */
static bool fw_holds_text(const char *path, const char *want, uint64_t n)
{
    uint64_t was = fw_rino;
    fw_rino = 0;
    bool same = fw_same_file(path, want, n);
    fw_rino = was;
    return same;
}

static void fw_dlg_shut(void)
{
    if (files_app_dialog_open())
        CHECK(files_app_dialog_key(KEY_ESC, true));
}

/* F1 and F1b: the file there now is judged before every save. Put in
 * place: a later version's file, one too big, a damaged one, one that
 * can't be read, a good one; 0: it was there at the start, moved away, a
 * save failed, put back; 1: the same, the save between succeeded; 2: put
 * in the place of Madire's own. Never written over (the damaged one is
 * copied first); only Madire's own last file is (the good one it read at
 * the start, put back before any save). */
static void test_s4c_put_back(void)
{
    static char big[DESK_LAYOUT_FILE_MAX + 1u];
    const struct {
        const char *text, *says;
        uint64_t n;
    } f[5] = {
        { FW_LATER, 0, sizeof(FW_LATER) - 1u },
        { big, FW_DEAD_END, sizeof(big) },
        { FW_BROKEN, 0, sizeof(FW_BROKEN) - 1u },
        { FW_GOOD, FW_CANT_READ, sizeof(FW_GOOD) - 1u },
        { FW_GOOD, FW_CHANGED, sizeof(FW_GOOD) - 1u },
    };
    memset(big, 'q', sizeof(big));
    memcpy(big, "madire-desktop-layout 2\n", 24);
    fw_d2_begin();
    for (int s = 0; s < 3; s++)
        for (int k = 0; k < 5; k++) {
            bool ours = s == 0 && k == 4;
            fw_gone(FW_DAMAGED);
            fw_gone(DESK_LAYOUT_FILE);
            fa_d->lay_said = false;
            if (s < 2) {
                fw_lay_file(f[k].text, f[k].n);
                fw_rino = k == 3 ? fw_ino(DESK_LAYOUT_FILE) : 0;
                fw_lay_again();
                fw_lay_away();
                fw_weio = s == 0;
                fw_drag_a(4, 5);
                fw_weio = false;
                CHECK(files_app_dialog_open() == (s == 0) && fw_exists(DESK_LAYOUT_FILE) == (s == 1));
                fw_dlg_shut();
                fw_gone(DESK_LAYOUT_FILE);
                CHECK_EQ(vfs_rename(&fw_vfs, fw_vfs.root, "/home/user/kept-layout", fw_vfs.root, DESK_LAYOUT_FILE), 0);
            } else {
                fw_lay_again();
                fw_drag_a(4, 5);
                CHECK(!files_app_dialog_open() && fw_exists(DESK_LAYOUT_FILE));
                fw_gone(DESK_LAYOUT_FILE);
                fw_lay_file(f[k].text, f[k].n);
                fw_rino = k == 3 ? fw_ino(DESK_LAYOUT_FILE) : 0;
            }
            fw_drag_a(6, 5);
            CHECK(fw_holds_text(DESK_LAYOUT_FILE, f[k].text, f[k].n) == (k != 2 && !ours));
            CHECK(k == 2 ? fw_same_file(FW_DAMAGED, f[k].text, f[k].n) : !fw_exists(FW_DAMAGED));
            CHECK(f[k].says && !ours ? fw_dlg_says(f[k].says) : !files_app_dialog_open());
            CHECK(fw_in_cell(fw_desk_icon("d2-a.txt"), 6, 5));      /* shown, if not saved */
            fw_dlg_shut();
            fw_drag_a(3, 5);                    /* again: as before, said once */
            CHECK(fw_holds_text(DESK_LAYOUT_FILE, f[k].text, f[k].n) == (k != 2 && !ours) && !files_app_dialog_open());
            fw_rino = 0;
            if (k == 4 && !ours) {              /* the restart uses it, and saves again */
                fw_lay_again();
                CHECK(fw_in_cell(fw_desk_icon("d2-a.txt"), 4, 4));
                fw_drag_a(6, 5);
                CHECK(!fw_same_file(DESK_LAYOUT_FILE, FW_GOOD, f[k].n) && !files_app_dialog_open());
            }
        }
    /* Edited where it lies: longer; then as long, in the same second. */
    for (int k = 0; k < 2; k++) {
        static char now[8192];
        struct vnode *n = NULL;
        fw_gone(DESK_LAYOUT_FILE);
        fa_d->lay_said = false;
        fw_lay_again();
        fw_drag_a(4, 5);
        CHECK_EQ(vfs_lookup(&fw_vfs, fw_vfs.root, DESK_LAYOUT_FILE, &n), 0);
        const char *add = k ? "madire-desktop-layout 2\nsize=medium auto=1" : "836 574 mine.txt\n";
        CHECK(n && vfs_write(&fw_vfs, n, k ? 0 : n->size, add, strlen(add)) == (int64_t)strlen(add));
        int64_t len = fw_cat(DESK_LAYOUT_FILE, now, sizeof(now));
        CHECK(len > 0);
        fw_drag_a(6, 5);
        CHECK(fw_same_file(DESK_LAYOUT_FILE, now, (uint64_t)len) && fw_dlg_says(FW_CHANGED));
        fw_dlg_shut();
    }
    /* Left alone, Madire's own file is saved over, move after move. */
    fw_gone(DESK_LAYOUT_FILE);
    fw_lay_again();
    for (uint32_t c = 3; c < 7; c++) {
        fw_klog_clear();
        fw_drag_a(c, 5);
        CHECK(fw_klog_has("Files: desktop: the icon places saved (a move): ") && !files_app_dialog_open());
    }
    fw_gone(FW_DAMAGED);
    fw_d2_end();
}

/* F2: another program puts a later version's file there at the start of
 * any hold of the file lock during a save: it is never lost. 0: Madire's
 * own file, 1: a damaged one, 2: the settings file (the same helper). */
static uint32_t fw_sw_n, fw_sw_at;
static const char *fw_sw_path, *fw_sw_text;

static void fw_sw_hook(void)
{
    if (++fw_sw_n != fw_sw_at)
        return;
    fw_gone(fw_sw_path);
    fw_file(fw_sw_path, fw_sw_text);
}

static void test_s4c_swap(void)
{
    static const char later_set[] = "madire-settings 2\nmode=sepia\n";
    struct settings teal = { false, SETTINGS_TEAL, SETTINGS_WALLPAPER, SETTINGS_MEDIUM };
    fw_d2_begin();
    fw_disk = true;
    for (int p = 0; p < 4; p++) {       /* 3: a settings file of this version, judged again and replaced (C4) */
        uint32_t lost = 0, at = 0;
        fw_sw_path = p < 2 ? DESK_LAYOUT_FILE : SETTINGS_FILE;
        fw_sw_text = p < 2 ? FW_LATER : p == 2 ? later_set : FW_SET_TEXT("light", "rose", "ocean", "strong");
        do {
            at++;
            fw_gone(FW_DAMAGED);
            if (p < 2)
                fw_lay_boot(p ? FW_BROKEN : FW_GOOD, strlen(p ? FW_BROKEN : FW_GOOD));
            else
                (void)fw_set_boot(FW_SET_TEXT("light", "rose", "sand", "strong"));
            fa_d->lay_on = true;
            fw_sw_n = 0;
            fw_sw_at = at;
            fw_klog_clear();
            fw_hold_hook = fw_sw_hook;
            if (p < 2)
                CHECK_EQ(fa_lay_save("a test"), 0);
            else
                files_app_settings_save(&teal, "a test");
            fw_hold_hook = NULL;
            if (p == 3 ? !fw_klog_has("settings: saved: a test: ") || fw_klog_has("settings: not saved")
                       : fw_sw_n >= at && !fw_same_file(fw_sw_path, fw_sw_text, strlen(fw_sw_text)))
                lost++;
            fw_dlg_shut();
        } while (fw_sw_n >= at && at < 200);
        CHECK_EQ(lost, 0);
        CHECK(at > 8 && at < 200);              /* T2: the holds were seen */
        if (lost)
            printf("  S4c: F2: case %d: the other program's file lost at %u of %u holds\n", p, lost, at - 1u);
    }
    fw_gone(FW_DAMAGED);
    fw_gone(DESK_LAYOUT_FILE_NEW);
    fw_gone(SETTINGS_FILE);
    fw_gone(SETTINGS_FILE_NEW);
    fw_disk = false;
    fw_d2_end();
}

/* F4: a layout file that can't be read at the start (a disk error; a
 * folder of its name): nothing at the start; the first change that would
 * be saved says so, once, in words that fit; moved away, saving works. */
static void test_s4c_unread_says(void)
{
    fw_d2_begin();
    for (int k = 0; k < 3; k++) {       /* 2: a View choice, not a move */
        fw_gone(DESK_LAYOUT_FILE);
        fa_d->lay_said = false;
        if (k == 1) {
            fw_dir(DESK_LAYOUT_FILE);
        } else {
            fw_lay_file(FW_GOOD, sizeof(FW_GOOD) - 1u);
            fw_rino = fw_ino(DESK_LAYOUT_FILE);
        }
        fw_lay_again();
        CHECK(!files_app_dialog_open());
        if (k == 2)
            files_app_view_do(UI_MENU_D_SMALL);
        else
            fw_drag_a(5, 5);
        CHECK(fw_dlg_says(FW_CANT_READ));       /* that the lines fit: test_ui_desktop, with the real font */
        CHECK(strcmp(fa_dlg_l1, "Icon places are not being saved. Can't read:") == 0 &&
              strcmp(fa_dlg_l2, DESK_LAYOUT_FILE) == 0);
        fw_dlg_shut();
        fw_drag_a(4, 5);
        CHECK(!files_app_dialog_open());
        CHECK(k == 1 || fw_holds_text(DESK_LAYOUT_FILE, FW_GOOD, sizeof(FW_GOOD) - 1u));
        fw_lay_away();
        fw_klog_clear();
        fw_drag_a(6, 5);
        CHECK(!files_app_dialog_open() && fw_klog_has("Files: desktop: the icon places saved (a move): "));
        fw_rino = 0;
        if (k == 1)
            CHECK_EQ(vfs_rmdir(&fw_vfs, fw_vfs.root, "/home/user/kept-layout"), 0);
        else
            fw_gone("/home/user/kept-layout");
    }
    /* /home read-only: moving the file can't work, so its own words. */
    fw_lay_boot(FW_GOOD, sizeof(FW_GOOD) - 1u);
    fw_rino = fw_ino(DESK_LAYOUT_FILE);
    fw_lay_again();
    fw_disk = fw_disk_ro = true;
    fw_drag_a(5, 5);
    fw_disk = fw_disk_ro = false;
    CHECK(fw_dlg_says("Icon places not saved: /home is read-only."));
    fw_dlg_shut();
    fw_rino = 0;
    fw_d2_end();
}

/* F5: another save error said first never hides the dead end's message;
 * each is said once. (The full disk's words: test_s4c_copy_fails.) */
static void test_s4c_dead_mark(void)
{
    static char big[DESK_LAYOUT_FILE_MAX + 1u];
    memset(big, 'q', sizeof(big));
    memcpy(big, "madire-desktop-layout 2\n", 24);
    fw_d2_begin();
    fw_lay_boot(big, sizeof(big));
    fw_lay_away();
    fw_weio = true;
    fw_drag_a(5, 5);
    fw_weio = false;
    CHECK(fw_dlg_says("Icon places not saved: a disk error occurred."));
    fw_dlg_shut();
    fw_gone(DESK_LAYOUT_FILE);
    CHECK_EQ(vfs_rename(&fw_vfs, fw_vfs.root, "/home/user/kept-layout", fw_vfs.root, DESK_LAYOUT_FILE), 0);
    fw_drag_a(4, 5);
    CHECK(fw_dlg_says(FW_DEAD_END));
    fw_dlg_shut();
    fw_drag_a(6, 5);
    CHECK(!files_app_dialog_open());
    fw_d2_end();
}

/* The owner's condition on F3: a flush has 2 s. Time up after any number
 * of looks at the clock: each file is its old one or its new one, whole,
 * and nothing is renamed any more; a disk that wants saves first gets them
 * only while there is time; then it returns. */
static void test_s4c_flush_late(void)
{
    const char *old = FW_SET_TEXT("dark", "rose", "sand", "medium"), *want = FW_SET_TEXT("light", "teal", "wallpaper", "medium");
    struct settings teal = { true, SETTINGS_TEAL, SETTINGS_WALLPAPER, SETTINGS_MEDIUM };
    uint32_t both = 0, one = 0, none = 0, looks = 0;
    fw_d2_begin();
    fw_disk = true;
    CHECK_EQ(FILES_APP_FLUSH_TICKS, 200);
    for (uint32_t at = 0; at < 40; at++) {      /* the at-th look is the first past the limit */
        fw_lay_boot(FW_GOOD, sizeof(FW_GOOD) - 1u);
        (void)fw_set_boot(old);
        fa_dlg_message("A question.");
        files_app_settings_save(&teal, "the mode");
        fa_d->lay_wait = true;
        fa_d->lay_why = "a move";
        fw_klog_clear();
        fw_ticks = 1000;
        fw_tick = 1;
        fw_looks = 0;
        fa_flush_saves(1000u + at);
        looks = fw_looks > looks ? fw_looks : looks;
        fw_tick = 0;
        bool sn = fw_same_file(SETTINGS_FILE, want, strlen(want)), so = fw_same_file(SETTINGS_FILE, old, strlen(old));
        bool lo = fw_same_file(DESK_LAYOUT_FILE, FW_GOOD, sizeof(FW_GOOD) - 1u);
        bool ln = !lo && fw_klog_has("Files: desktop: the icon places saved (a move): ");
        CHECK((sn || so) && (ln || lo));
        CHECK(sn || fw_klog_has("settings: not saved (the mode): no time was left: kept until the power-off"));
        CHECK(ln || fw_klog_has("Files: desktop: the icon places not saved (a move): "));
        CHECK(fw_dlg_says("A question.") && fa_end_at == 0);
        both += sn && ln;
        one += sn != ln;
        none += !sn && !ln;
        fw_dlg_shut();
        fa_d->lay_wait = false;
        fw_gone(DESK_LAYOUT_FILE_NEW);
    }
    CHECK(both > 0 && one > 0 && none > 0 && looks > 3 && looks < 40);  /* T2: every kind was seen */
    /* Three saves of 90 ticks asked for: two fit in the time. */
    for (int k = 0; k < 2; k++) {
        (void)fw_set_boot(old);
        fa_dlg_message("A question.");
        files_app_settings_save(&teal, "the mode");
        fw_ticks = 1000;
        fw_saves = 0;
        fw_save_ticks = k ? 90 : 10;
        fw_wagain = 3;
        fa_flush_saves(1000u + FILES_APP_FLUSH_TICKS);
        fw_wagain = 0;
        fw_save_ticks = 0;
        CHECK_EQ(fw_saves, 3);
        CHECK(fw_same_file(SETTINGS_FILE, k ? old : want, strlen(k ? old : want)));
        CHECK(fw_ticks < 1000u + FILES_APP_FLUSH_TICKS + 90u);          /* at most one save over */
        fw_dlg_shut();
    }
    /* Nothing waits: nothing done. */
    fw_klog_clear();
    fw_looks = 0;
    fa_flush_saves(1);
    CHECK(fw_looks == 0 && !fw_klog_has("Files: the saves that wait"));
    (void)fw_set_boot(0);
    fw_disk = false;
    fw_d2_end();
}

/* F3: a settings change and an icon move that wait (under a message, 0;
 * while a copy runs, 1) are saved by the shutdown itself, with no pass of
 * the desktop after it; a save that fails then (the owner's condition)
 * leaves both files as they were, opens no dialog and returns. */
static void test_s4c_flush(void)
{
    static char big[FW_BIG + 1];
    const char *old = FW_SET_TEXT("dark", "rose", "sand", "medium"), *want = FW_SET_TEXT("light", "teal", "wallpaper", "medium");
    struct settings teal = { true, SETTINGS_TEAL, SETTINGS_WALLPAPER, SETTINGS_MEDIUM };
    fw_d2_begin();
    fw_disk = true;
    memset(big, 'p', FW_BIG);
    fw_file("/home/user/Desktop/d2-big.bin", big);
    fw_desk_fresh();
    for (int fail = 0; fail < 2; fail++)
        for (int k = 0; k < 2; k++) {
            char was[8192], now[8192];
            fw_lay_boot(FW_GOOD, sizeof(FW_GOOD) - 1u);
            (void)fw_set_boot(old);
            if (k == 0) {
                fa_dlg_message("A question.");
                fa_d->lay_wait = true;
                fa_d->lay_why = "a move";
            } else {
                fw_desk_click(fw_desk_icon("d2-big.bin"));
                CHECK(fw_desk_key(KEY_CHAR, 'c', KEY_CTRL) && fw_desk_key(KEY_CHAR, 'v', KEY_CTRL));
                files_app_poll(++fw_now);
                files_app_poll(++fw_now);
                CHECK(fa_job == FA_JOB_PASTE);
                files_app_menu(UI_MENU_D_SMALL);
            }
            files_app_settings_save(&teal, "the mode");
            CHECK(fa_d->lay_wait && fw_same_file(SETTINGS_FILE, old, strlen(old)));
            CHECK(fw_cat(DESK_LAYOUT_FILE, was, sizeof(was)) == (int64_t)(sizeof(FW_GOOD) - 1u));
            fw_klog_clear();
            fw_weio = fail;
            fw_shutdown();
            fw_weio = false;
            CHECK(fa_job == FA_JOB_NONE);
            CHECK(fw_same_file(SETTINGS_FILE, fail ? old : want, strlen(fail ? old : want)));
            CHECK(fw_cat(DESK_LAYOUT_FILE, now, sizeof(now)) > 0 && (strcmp(was, now) == 0) == fail &&
                  fw_klog_has("Files: desktop: the icon places saved (") == !fail);
            CHECK(!fail || (fw_klog_has("settings: not saved (the mode): a disk error occurred") &&
                            fw_klog_has("Files: desktop: the icon places not saved (")));
            CHECK(k == 0 ? fw_dlg_says("A question.") : !files_app_dialog_open());   /* nothing said: no one reads it */
            fw_dlg_shut();
            fa_d->lay_wait = false;
            files_app_poll(++fw_now);
            fw_desk_settle();
            fw_gone("/home/user/Desktop/d2-big 2.bin");
            fw_desk_fresh();
        }
    fw_gone("/home/user/Desktop/d2-big.bin");
    fw_desk_fresh();
    /* An action still marked as running: the last saves never wait for it. */
    fw_lay_boot(FW_GOOD, sizeof(FW_GOOD) - 1u);
    fa_job = FA_JOB_PASTE;
    (void)fa_lay_save("a move");
    CHECK(fa_d->lay_wait);
    fw_klog_clear();
    fa_flush_saves(fw_ticks + FILES_APP_FLUSH_TICKS);
    fa_job = FA_JOB_NONE;
    CHECK(!fa_d->lay_wait && fw_klog_has("Files: desktop: the icon places saved (a move): "));
    (void)fw_set_boot(0);
    fw_disk = false;
    fw_d2_end();
}

/* F7: what the message says to do, done in Files: hidden items shown, the
 * file moved to the Trash; an icon move is saved; then Restore brings it
 * back in place of nothing (the new file removed first): never written
 * over by the next move. */
static void test_s4c_files_trash(void)
{
    static char big[DESK_LAYOUT_FILE_MAX + 1u];
    memset(big, 'q', sizeof(big));
    memcpy(big, "madire-desktop-layout 2\n", 24);
    fw_d2_begin();
    fw_lay_boot(big, sizeof(big));
    fw_drag_a(5, 5);
    CHECK(fw_dlg_says(FW_DEAD_END));
    fw_dlg_shut();
    fw_home();
    CHECK(fw_index(".config") < 0);
    fa_button(UF_HIDDEN);
    fw_settle();
    CHECK(fw_index(".config") >= 0);
    fw_go("/home/user/.config/madire");
    CHECK(fw_select("desktop-layout"));
    fw_key(KEY_DELETE, 0, 0);
    fw_settle();
    CHECK(!fw_exists(DESK_LAYOUT_FILE) && fw_same_file(TRASH_DIR "/files/desktop-layout", big, sizeof(big)));
    fw_klog_clear();
    fw_drag_a(6, 5);
    CHECK(fw_klog_has("Files: desktop: the icon places saved (a move): ") && !files_app_dialog_open());
    fw_lay_again();
    CHECK(fw_in_cell(fw_desk_icon("d2-a.txt"), 6, 5));
    /* Restore: the new file's name freed first (else Restore keeps both). */
    fw_gone(DESK_LAYOUT_FILE);
    fa_go(FILES_VIEW_TRASH, FA_TFILES);
    fw_settle();
    CHECK(fw_select("desktop-layout"));
    fa_button(UF_RESTORE);
    fw_settle();
    CHECK(fw_same_file(DESK_LAYOUT_FILE, big, sizeof(big)) && !fw_exists(TRASH_DIR "/files/desktop-layout"));
    fw_drag_a(4, 5);
    CHECK(fw_same_file(DESK_LAYOUT_FILE, big, sizeof(big)));
    fw_dlg_shut();
    fw_home();
    fa_button(UF_HIDDEN);
    fw_settle();
    fw_d2_end();
}

/* ---- 1.6a S4c-2: the second review's R1 to R5 (the owner's decision of
 * 1 Jan 2027): written first, each shown to fail on the code before ---- */

#define FW_EARLIER "an earlier copy\n"
/* As FW_GOOD, with d2-a.txt in column 5, row 1 (never Madire's own). */
#define FW_GOOD2 "madire-desktop-layout 2\nsize=medium auto=0 align=1 show=1\n20 22 /trash\n530 114 d2-a.txt\n"
#define FW_LATER_SET "madire-settings 2\nmode=sepia\nfont=large\n"

static struct vnode *fw_held;           /* the file another program has open */

static void fw_held_open(const char *path)
{
    fw_held = NULL;
    if (vfs_lookup(&fw_vfs, fw_vfs.root, path, &fw_held) == 0 && fw_held)
        vfs_hold(fw_held);
}

static void fw_held_close(void)
{
    if (fw_held)
        vfs_drop(&fw_vfs, fw_held);
    fw_held = NULL;
}

static void fw_polls(int n)
{
    while (n-- > 0)
        files_app_poll(++fw_now);
}

/* R1: another program (cp, a program's output) has the layout file (set 0)
 * or the settings file (1) open and has emptied it (part 0), written half
 * of it (1) or only reads it (2) when a change is to be saved: the change
 * stays in memory, the file and an earlier copy are left as they are. Then
 * it finishes (end 0: a good file; 1: a later version's) or ends half way
 * (2): the save is made then, by the rules of every save; or the computer
 * is shut down while it is open (3): not saved, logged, the file intact. */
static void test_s4c_held(void)
{
    struct settings s, teal = { true, SETTINGS_TEAL, SETTINGS_WALLPAPER, SETTINGS_MEDIUM };
    const char *old = FW_SET_TEXT("dark", "rose", "sand", "medium"), *want = FW_SET_TEXT("light", "teal", "wallpaper", "medium");
    fw_d2_begin();
    fw_disk = true;
    for (int i = 0; i < 2 * 3 * 4; i++) {
        int set = i / 12, part = i / 4 % 3, end = i % 4;
        const char *path = set ? SETTINGS_FILE : DESK_LAYOUT_FILE;
        const char *text = part == 2 ? (set ? old : FW_GOOD)
                           : end == 1 ? (set ? FW_LATER_SET : FW_LATER)
                                      : set ? FW_SET_TEXT("light", "rose", "ocean", "strong") : FW_GOOD2;
        size_t all = strlen(text), n = part == 2 ? all : part ? all / 2u : 0;
        fw_gone(FW_DAMAGED);
        fw_file(FW_DAMAGED, FW_EARLIER);
        fw_lay_boot(FW_GOOD, sizeof(FW_GOOD) - 1u);
        (void)fw_set_boot(old);
        fw_held_open(path);
        CHECK(fw_held != NULL);
        if (!fw_held)
            return;
        if (part < 2) {
            while (vfs_truncate_step(&fw_vfs, fw_held, 0, 16) > 0) {
            }
            CHECK_EQ(vfs_write(&fw_vfs, fw_held, 0, text, n), (int64_t)n);
        }
        fw_klog_clear();
        if (set)
            files_app_settings_save(&teal, "the mode");
        else
            fw_drag_a(6, 5);
        fw_polls(5);
        CHECK(fw_held->nlink == 1 && fw_same_file(path, text, n));
        CHECK(fw_same_file(FW_DAMAGED, FW_EARLIER, sizeof(FW_EARLIER) - 1u) && !fw_exists(FW_DAMAGED_NEW));
        CHECK(!files_app_dialog_open() && !fw_exists(DESK_LAYOUT_FILE_NEW) && !fw_exists(SETTINGS_FILE_NEW));
        CHECK_EQ(fw_count(set ? "settings: the save waits for another program to close the file (the mode)"
                              : "Files: desktop: the icon places wait for another program to close the file (a move)"), 1);
        files_app_settings_next(&s);
        CHECK(set ? settings_same(&s, &teal) : fw_in_cell(fw_desk_icon("d2-a.txt"), 6, 5));     /* kept in memory */
        if (end == 3) {
            fw_shutdown();
            CHECK(fw_held->nlink == 1 && fw_same_file(path, text, n) && !files_app_dialog_open());
            CHECK(fw_klog_has(set ? "settings: not saved (the mode): another program has the file open: kept until the "
                                    "power-off"
                                  : "Files: desktop: the icon places not saved (a move): another program has the file "
                                    "open, it is kept"));
            CHECK(fw_same_file(FW_DAMAGED, FW_EARLIER, sizeof(FW_EARLIER) - 1u));
            fw_held_close();
            CHECK(!fa_set_wait && !fa_d->lay_wait);
            continue;
        }
        if (end < 2 && part < 2)
            CHECK_EQ(vfs_write(&fw_vfs, fw_held, n, text + n, all - n), (int64_t)(all - n));
        else
            all = n;
        fw_held_close();
        fw_polls(3);
        if (part == 2 || (set && end != 1)) {       /* its own, or C4's: replaced */
            CHECK(set ? fw_same_file(path, want, strlen(want))
                      : fw_klog_has("Files: desktop: the icon places saved (a move): "));
            CHECK(!files_app_dialog_open());
        } else if (set || end < 2) {                /* a later version's, or a good one put there */
            CHECK(fw_same_file(path, text, all));
            CHECK(set ? files_app_dialog_open() : end ? !files_app_dialog_open() : fw_dlg_says(FW_CHANGED));
        } else {                                    /* half a file: damaged, copied first */
            CHECK(fw_same_file(FW_DAMAGED_2, text, all));
            CHECK(fw_same_file(FW_DAMAGED, FW_EARLIER, sizeof(FW_EARLIER) - 1u));
            CHECK(fw_klog_has("Files: desktop: the icon places saved (a move): ") && !files_app_dialog_open());
        }
        CHECK(!fa_set_wait && !fa_d->lay_wait);
        fw_dlg_shut();
    }
    fw_gone(FW_DAMAGED);
    (void)fw_set_boot(0);
    fw_disk = false;
    fw_d2_end();
}

/* R1: the file opened at the start of any hold of the file lock during a
 * save (0: Madire's own, 1: a damaged one, 2: the settings): never
 * replaced while it is open; closed, the save is made. 3: a later
 * version's file put in the place of the damaged one while it is copied.
 * 1.6a S5-1 (R-28): an earlier copy is never replaced, in any case. */
static void fw_open_hook(void)
{
    if (++fw_sw_n != fw_sw_at)
        return;
    if (fw_sw_text) {
        fw_gone(fw_sw_path);
        fw_file(fw_sw_path, fw_sw_text);
    } else {
        fw_held_open(fw_sw_path);
    }
}

static void test_s4c_held_late(void)
{
    struct settings teal = { true, SETTINGS_TEAL, SETTINGS_WALLPAPER, SETTINGS_MEDIUM };
    fw_d2_begin();
    fw_disk = true;
    for (int p = 0; p < 4; p++) {
        uint32_t lost = 0, at = 0, waits = 0;
        const char *text = p == 0 ? FW_GOOD : FW_BROKEN;
        fw_sw_path = p == 2 ? SETTINGS_FILE : DESK_LAYOUT_FILE;
        fw_sw_text = p == 3 ? FW_LATER : NULL;
        do {
            at++;
            fw_gone(FW_DAMAGED);
            fw_file(FW_DAMAGED, FW_EARLIER);
            fw_lay_boot(text, strlen(text));
            (void)fw_set_boot(FW_SET_TEXT("light", "rose", "sand", "strong"));
            fa_d->lay_on = true;
            fa_d->lay_wait = false;
            fw_held = NULL;
            fw_sw_n = 0;
            fw_sw_at = at;
            fw_hold_hook = fw_open_hook;
            if (p == 2)
                files_app_settings_save(&teal, "a test");
            else
                CHECK_EQ(fa_lay_save("a test"), 0);
            fw_hold_hook = NULL;
            lost += !fw_same_file(FW_DAMAGED, FW_EARLIER, sizeof(FW_EARLIER) - 1u);
            lost += fw_copies() > 2 || (fw_copies() == 2 && !fw_same_file(FW_DAMAGED_2, FW_BROKEN, sizeof(FW_BROKEN) - 1u));
            if (p == 3) {
                fw_dlg_shut();
                continue;
            }
            lost += fw_held && fw_held->nlink != 1;
            waits += p == 2 ? fa_set_wait : fa_d->lay_wait;
            fw_held_close();
            fw_polls(3);
            CHECK(!fa_set_wait && !fa_d->lay_wait && !files_app_dialog_open());
            CHECK(fw_klog_has(p == 2 ? "settings: saved: a test: " : "Files: desktop: the icon places saved (a test): "));
            CHECK(!fw_exists(DESK_LAYOUT_FILE_NEW) && !fw_exists(SETTINGS_FILE_NEW) && !fw_exists(FW_DAMAGED_NEW));
        } while (fw_sw_n >= at && at < 200);
        CHECK_EQ(lost, 0);
        CHECK(at > 8 && at < 200 && (p == 3 || waits > 4));     /* T2: the holds were seen */
    }
    fw_gone(FW_DAMAGED);
    (void)fw_set_boot(0);
    fw_disk = false;
    fw_d2_end();
}

/* R4: a full disk's words, whatever folder Files shows. R5: a save that
 * fails removes the .new it wrote, and only that one: another program's
 * file put in its place meanwhile (at any hold) stays. */
static bool fw_swap_made;

static void fw_new_hook(void)
{
    if (++fw_sw_n < fw_sw_at || fw_swap_made || !fw_exists(fw_sw_path))
        return;
    bool weio = fw_weio;
    fw_weio = false;                    /* only Madire's own writes fail */
    fw_gone(fw_sw_path);
    fw_file(fw_sw_path, "another program's\n");
    fw_weio = weio;
    fw_swap_made = true;
}

/* A removal a disk answers with "a save first", always. */
static int fw_busy_remove(void *fs, struct vnode *dir, struct vnode *node)
{
    (void)fs;
    (void)dir;
    (void)node;
    return -FS_EAGAIN;
}

static void test_s4c_new_left(void)
{
    struct settings teal = { true, SETTINGS_TEAL, SETTINGS_WALLPAPER, SETTINGS_MEDIUM };
    fw_d2_begin();
    fw_files_fresh();
    fw_go("/");
    fw_disk = fw_wnospc = true;
    fw_lay_boot(FW_GOOD, sizeof(FW_GOOD) - 1u);
    fw_wleft = 0;
    fw_drag_a(5, 5);
    CHECK(fw_dlg_says("Icon places not saved: the disk is full."));
    CHECK(!fw_exists(DESK_LAYOUT_FILE_NEW));
    fw_dlg_shut();
    fw_wnospc = false;
    fw_wleft = -1;
    for (int set = 0; set < 2; set++) {
        uint32_t at = 0, seen = 0;
        const char *path = set ? SETTINGS_FILE_NEW : DESK_LAYOUT_FILE_NEW;
        do {
            struct vnode *n = NULL;
            at++;
            fw_gone(path);
            fw_lay_boot(FW_GOOD, sizeof(FW_GOOD) - 1u);
            (void)fw_set_boot(FW_SET_TEXT("light", "rose", "sand", "strong"));
            fa_d->lay_on = true;
            fw_sw_path = path;
            fw_sw_n = 0;
            fw_sw_at = at;
            fw_swap_made = false;
            fw_hold_hook = fw_new_hook;
            fw_weio = true;
            if (set)
                files_app_settings_save(&teal, "a test");
            else
                CHECK(fa_lay_save("a test") < 0);
            fw_weio = false;
            fw_hold_hook = NULL;
            CHECK_EQ(vfs_lookup(&fw_vfs, fw_vfs.root, path, &n) == 0, fw_swap_made);
            seen += fw_swap_made;
            fw_dlg_shut();
        } while (fw_sw_n >= at && at < 200);
        CHECK(at > 6 && at < 200 && seen > 0);
        fw_gone(path);
    }
    (void)fw_set_boot(0);
    fw_disk = false;
    fw_files_close();
    fw_d2_end();
}

/* R2 (the owner's condition): stopping the action has its own limit, then
 * the saves that wait have theirs. A move to another filesystem is
 * stopped with its copy half made: 0, the clock stands: the copy is
 * removed whole; 1, each look at the clock takes 0.6 s: time runs out, the
 * rest of the copy is left and logged; 2, the test option stophold: a
 * removal that never ends. Each time it returns within both limits, and
 * the source is whole; the settings and the icon places are saved (1:
 * or logged, their time as short). */
static void test_s4c_stop_limit(void)
{
    struct settings teal = { true, SETTINGS_TEAL, SETTINGS_WALLPAPER, SETTINGS_MEDIUM };
    const char *want = FW_SET_TEXT("light", "teal", "wallpaper", "medium"), *tmp = "/home/user/x2/.madire-move-1";
    char p[96];
    fw_xfs_mount();
    fw_d2_begin();
    fw_undo_empty();
    fw_gone("/home/user/x2/h1.txt (partial copy by move)");     /* an earlier test's: it fills the small disk */
    CHECK_EQ(FILES_APP_STOP_TICKS, 300);
    for (int k = 0; k < 3; k++) {
        fw_disk = true;
        fw_lay_boot(FW_GOOD, sizeof(FW_GOOD) - 1u);
        (void)fw_set_boot(FW_SET_TEXT("dark", "rose", "sand", "medium"));
        fw_files_fresh();
        fw_dir("/home/user/x1/Big");
        for (int i = 0; i < 10; i++) {
            ksnprintf(p, sizeof(p), "/home/user/x1/Big/f%u", (unsigned)i);
            fw_file(p, "source\n");
        }
        files_app_stophold_option(k == 2);
        fw_xmove_begin();
        ksnprintf(p, sizeof(p), "%s%s", tmp, k == 2 ? "" : "/f8");
        for (int i = 0; i < 5000 && !fw_exists(p); i++)
            files_app_poll(++fw_now);
        fw_polls(k == 2 ? 50 : 0);
        CHECK(fw_exists(p) && fa_job == FA_JOB_PASTE && fa_step == FA_ST_MCOPY);
        files_app_settings_save(&teal, "the mode");
        fa_d->lay_wait = true;
        fa_d->lay_why = "a move";
        fw_klog_clear();
        fw_ticks = 1000;
        fw_tick = k == 1 ? 60 : k == 2 ? 1 : 0;
        files_app_end("shutting down");
        fw_tick = 0;
        files_app_stophold_option(false);
        CHECK(fw_ticks <= 1000u + FILES_APP_STOP_TICKS + FILES_APP_FLUSH_TICKS + (k == 1 ? 480u : 40u));
        CHECK(fa_job == FA_JOB_NONE && fa_end_at == 0);
        CHECK_EQ(fw_exists(tmp), k != 0);
        CHECK_EQ(fw_klog_has("Files: move: no time was left to remove the temporary copy /home/user/x2/.madire-move-1 "
                             "(shutting down): left as it is"), k != 0);
        CHECK(fw_klog_has("Files: action stopped (shutting down)"));
        bool sn = fw_same_file(SETTINGS_FILE, want, strlen(want));
        bool ln = fw_klog_has("Files: desktop: the icon places saved (a move): ");
        CHECK(k == 1 || (sn && ln));
        CHECK(sn || fw_klog_has("settings: not saved (the mode): no time was left: kept until the power-off"));
        CHECK(ln || fw_klog_has("Files: desktop: the icon places not saved (a move): "));
        for (int i = 0; i < 10; i++) {
            ksnprintf(p, sizeof(p), "/home/user/x1/Big/f%u", (unsigned)i);
            CHECK(fw_same_file(p, "source\n", 7));
            fw_gone(p);
            ksnprintf(p, sizeof(p), "%s/f%u", tmp, (unsigned)i);
            fw_gone(p);
        }
        CHECK_EQ(vfs_rmdir(&fw_vfs, fw_vfs.root, "/home/user/x1/Big"), 0);
        if (fw_exists(tmp))
            CHECK_EQ(vfs_rmdir(&fw_vfs, fw_vfs.root, tmp), 0);
        fw_disk = false;
        fw_dlg_shut();
        fw_files_close();
    }
    /* A copy's half-made file on a disk that wants a save at every try: the
     * tries end with the time; the file is left, and the log says so. */
    fw_files_fresh();
    fw_disk = true;
    fw_bigfile("/home/user/x1/h1.txt", 16000);
    fw_go("/home/user/x1");
    fw_ctrl('a');
    fw_ctrl('c');
    fw_go("/home/user/x2");
    fw_ctrl('v');
    for (int i = 0; i < 500 && !fw_exists("/home/user/x2/h1.txt"); i++)
        files_app_poll(++fw_now);
    CHECK(fa_job == FA_JOB_PASTE && fw_exists("/home/user/x2/h1.txt"));
    fw_klog_clear();
    fw_ticks = 1000;
    fw_save_ticks = 160;
    fw_ops.remove = fw_busy_remove;
    files_app_end("restarting");
    fw_ops.remove = NULL;
    fw_save_ticks = 0;
    CHECK(fw_ticks <= 1000u + FILES_APP_STOP_TICKS + 160u && fa_job == FA_JOB_NONE);
    CHECK(fw_exists("/home/user/x2/h1.txt") && fw_size("/home/user/x1/h1.txt") == 16000);
    CHECK(fw_klog_has("Files: the partial copy /home/user/x2/h1.txt could not be removed (no time was left): left as it is"));
    CHECK(fw_klog_has("Files: action stopped (restarting)") && !fw_klog_has("the partial copy removed"));
    fw_gone("/home/user/x2/h1.txt");
    fw_gone("/home/user/x1/h1.txt");
    fw_gone(SETTINGS_FILE);
    fw_disk = false;
    fw_files_close();
    fw_d2_end();
}

/* ---- 1.6a S4c-2: the third review's V1 to V8 (the owner's decision of
 * 1 Jan 2027): written first, each shown to fail on the code before ---- */

/* V1: Files' own copy of a file named as the icon places' (set 0) or the
 * settings' file (1), half made when it ends, its removal failing: at Shut
 * down (way 0), or Files' window closed (1) and a change after it. What is
 * left is never taken for a damaged file: an earlier copy of one is kept,
 * nothing written over it; removed by the user, the next save is made. */
static void test_s4c_half_left(void)
{
    struct settings teal = { true, SETTINGS_TEAL, SETTINGS_WALLPAPER, SETTINGS_MEDIUM };
    fw_d2_begin();
    fw_disk = true;
    fw_dir("/home/user/hl");
    for (int i = 0; i < 4; i++) {
        int set = i / 2, way = i % 2;
        const char *at = set ? SETTINGS_FILE : DESK_LAYOUT_FILE, *src = set ? "/home/user/hl/settings" : "/home/user/hl/desktop-layout";
        fw_gone(FW_DAMAGED);
        fw_file(FW_DAMAGED, FW_EARLIER);
        fw_lay_boot(FW_GOOD, sizeof(FW_GOOD) - 1u);
        (void)fw_set_boot(FW_SET_TEXT("dark", "rose", "sand", "medium"));
        fw_files_fresh();
        fw_bigfile(src, 16000);
        fw_gone(at);
        fw_go("/home/user/hl");
        fw_ctrl('a');
        fw_ctrl('c');
        fw_go("/home/user/.config/madire");
        fw_ctrl('v');
        CHECK(fw_poll_paste_copying(60) && fw_exists(at));
        int64_t half = fw_size(at);
        CHECK(half > 0 && half < 16000);
        if (way == 0) {
            files_app_settings_save(&teal, "the mode");
            fa_d->lay_on = fa_d->lay_wait = true;
            fa_d->lay_why = "a move";
        }
        fw_klog_clear();
        fw_ops.remove = fw_busy_remove;
        if (way == 0)
            fw_shutdown();
        else
            fw_files_close();
        fw_ops.remove = NULL;
        CHECK(fa_job == FA_JOB_NONE && fw_size(src) == 16000);
        CHECK(fw_klog_has("Files: the partial copy ") && fw_klog_has(" could not be removed ("));
        if (way == 1) {
            fw_desk_settle();
            if (set)
                files_app_settings_save(&teal, "the mode");
            else
                fw_drag_a(6, 5);
            CHECK(set ? fw_dlg_says("Settings can't be saved because a half-made copy is there. They'll last until you "
                                    "turn Madire off.") : fw_dlg_says(FW_DEAD_END));
            fw_dlg_shut();
        }
        CHECK(fw_size(at) == half);
        CHECK(fw_same_file(FW_DAMAGED, FW_EARLIER, sizeof(FW_EARLIER) - 1u) && !fw_exists(FW_DAMAGED_NEW));
        CHECK(fw_klog_has(set ? "settings: not saved (the mode): a half-made copy is there"
                              : "Files: desktop: the icon places not saved (a move): a half-made copy is there, it is kept"));
        if (way == 1) {
            fw_gone(at);
            fw_klog_clear();
            if (set)
                files_app_settings_save(&teal, "the mode");
            else
                fw_drag_a(5, 5);
            CHECK(fw_klog_has(set ? "settings: saved: the mode: " : "Files: desktop: the icon places saved (a move): "));
            CHECK(!files_app_dialog_open());
        }
        fw_gone(src);
        fw_dlg_shut();
    }
    CHECK_EQ(vfs_rmdir(&fw_vfs, fw_vfs.root, "/home/user/hl"), 0);
    fw_gone(FW_DAMAGED);
    (void)fw_set_boot(0);
    fw_disk = false;
    fw_files_close();
    fw_d2_end();
}

/* V2: the file rewritten where it lies, as long and in the same second, at
 * the start of any hold during a save: its new text is never lost (at its
 * path still, or for a damaged one in the copy). 0: Madire's own, 1: a
 * damaged one, 2: the settings (rewritten to a later version's), 3: a
 * damaged one of three reads, another only after the part judged, 4: a
 * damaged one made good again: that one stays at its path. */
static void fw_rw_hook(void)
{
    struct vnode *n = NULL;
    if (++fw_sw_n != fw_sw_at || vfs_lookup(&fw_vfs, fw_vfs.root, fw_sw_path, &n) != 0)
        return;
    CHECK_EQ(vfs_write(&fw_vfs, n, 0, fw_sw_text, strlen(fw_sw_text)), (int64_t)strlen(fw_sw_text));
}

static bool fw_begins(const char *path, const char *text)
{
    static char got[40960];
    int64_t r = fw_cat(path, got, sizeof(got));
    return r >= (int64_t)strlen(text) && memcmp(got, text, strlen(text)) == 0;
}

static void test_s4c_same_second(void)
{
    static char other[sizeof(FW_BROKEN)], late[200], bad[sizeof(FW_GOOD)], rest[2][9001];
    const char *set_was = FW_SET_TEXT("light", "rose", "sand", "strong");
    struct settings teal = { true, SETTINGS_TEAL, SETTINGS_WALLPAPER, SETTINGS_MEDIUM };
    memcpy(other, FW_BROKEN, sizeof(FW_BROKEN));
    memcpy(strstr(other, "broken"), "BROKEN", 6);
    memcpy(late, set_was, strlen(set_was) + 1u);
    late[16] = '2';
    memcpy(bad, FW_GOOD, sizeof(FW_GOOD));
    memcpy(strstr(bad, "size="), "sise=", 5);
    for (int i = 0; i < 2; i++) {
        memset(rest[i], 'r', 9000);
        memcpy(rest[i], FW_BROKEN, sizeof(FW_BROKEN) - 1u);
        rest[i][8990] = (char)('0' + i);
    }
    const char *const was[5] = { FW_GOOD, FW_BROKEN, FW_GOOD, rest[0], bad };
    const char *const then[5] = { FW_GOOD2, other, late, rest[1], FW_GOOD };
    CHECK(strlen(FW_GOOD) == strlen(FW_GOOD2) && strncmp(late, "madire-settings 2\n", 18) == 0);
    fw_d2_begin();
    fw_disk = true;
    for (int p = 0; p < 5; p++) {
        uint32_t lost = 0, at = 0;
        fw_sw_path = p == 2 ? SETTINGS_FILE : DESK_LAYOUT_FILE;
        fw_sw_text = then[p];
        do {
            at++;
            fw_gone(FW_DAMAGED);
            fw_lay_boot(was[p], strlen(was[p]));
            (void)fw_set_boot(set_was);
            fa_d->lay_on = true;
            fw_sw_n = 0;
            fw_sw_at = at;
            fw_hold_hook = fw_rw_hook;
            if (p != 2)
                CHECK_EQ(fa_lay_save("a test"), 0);
            else
                files_app_settings_save(&teal, "a test");
            fw_hold_hook = NULL;
            if (fw_sw_n >= at && !fw_begins(fw_sw_path, fw_sw_text) &&
                !((p == 1 || p == 3) && (fw_begins(FW_DAMAGED, fw_sw_text) || fw_begins(FW_DAMAGED_2, fw_sw_text))))
                lost++;
            fw_dlg_shut();
        } while (fw_sw_n >= at && at < 200);
        CHECK_EQ(lost, 0);
        CHECK(at > 8 && at < 200);
        if (lost)
            printf("  S4c: V2: case %d: the rewritten file lost at %u of %u holds\n", p, lost, at - 1u);
    }
    fw_gone(FW_DAMAGED);
    (void)fw_set_boot(0);
    fw_disk = false;
    fw_d2_end();
}

/* V4: a write the disk takes a part of is gone on with: 0, the layout; 1,
 * a damaged one's copy and then the layout; 2, the settings. how 0: every
 * write 30 bytes at most: saved whole. 1: after one short write nothing
 * more fits: "the disk is full", the old files as they were. 2: the same,
 * but a save of the disk makes room: one save, then the rest. */
static void test_s4c_short_writes(void)
{
    struct settings teal = { true, SETTINGS_TEAL, SETTINGS_WALLPAPER, SETTINGS_MEDIUM };
    const char *old = FW_SET_TEXT("dark", "rose", "sand", "medium"), *want = FW_SET_TEXT("light", "teal", "wallpaper", "medium");
    fw_d2_begin();
    fw_disk = true;
    for (int i = 0; i < 9; i++) {
        int what = i / 3, how = i % 3;
        const char *text = what == 1 ? FW_BROKEN : FW_GOOD;
        fw_gone(FW_DAMAGED);
        fw_lay_boot(text, strlen(text));
        (void)fw_set_boot(old);
        fa_set_said = false;
        fa_d->lay_on = true;
        fw_klog_clear();
        fw_saves = 0;
        fw_wmax = 30;
        fw_wleft = how ? 1 : -1;
        fw_again = how == 2;
        if (what == 2)
            files_app_settings_save(&teal, "a test");
        else
            (void)fa_lay_save("a test");
        fw_wmax = 0;
        fw_wleft = -1;
        fw_again = false;
        CHECK_EQ(fw_saves, how == 2);
        CHECK(!fw_exists(DESK_LAYOUT_FILE_NEW) && !fw_exists(FW_DAMAGED_NEW) && !fw_exists(SETTINGS_FILE_NEW));
        if (how == 1) {
            CHECK(what == 2 ? fw_same_file(SETTINGS_FILE, old, strlen(old))
                            : fw_same_file(DESK_LAYOUT_FILE, text, strlen(text)) && !fw_exists(FW_DAMAGED));
            CHECK(fw_dlg_says(what == 0 ? "Icon places not saved: the disk is full." : what == 1 ? FW_FULL :
                              "Settings can't be saved because the disk is full. They'll last until you turn Madire off."));
        } else {
            CHECK(what == 2 ? fw_same_file(SETTINGS_FILE, want, strlen(want))
                            : fw_klog_has("Files: desktop: the icon places saved (a test): "));
            CHECK(what != 1 || fw_same_file(FW_DAMAGED, FW_BROKEN, sizeof(FW_BROKEN) - 1u));
            CHECK(!files_app_dialog_open());
        }
        fw_dlg_shut();
    }
    fw_gone(FW_DAMAGED);
    (void)fw_set_boot(0);
    fw_disk = false;
    fw_d2_end();
}

/* V6 and V8: another program has one of the files a save removes first or
 * renames over open: 0, desktop-layout.new; 1, desktop-layout.damaged.new;
 * 2, desktop-layout.damaged; 3, settings.new; 4, desktop-layout.new with a
 * damaged file to copy first: the save waits for it, with nothing written
 * meanwhile (nor the old file even read: 0, 3, 4), and the open file is
 * never removed or replaced; then it closes the file: saved; or Shut down
 * comes first (end 1): not saved, the old file as it was. 1.6a S5-1 (R-28):
 * for an earlier copy (2) nothing waits: the new one takes the next name. */
static void test_s4c_new_open(void)
{
    static const char *const path[5] = { DESK_LAYOUT_FILE_NEW, FW_DAMAGED_NEW, FW_DAMAGED, SETTINGS_FILE_NEW,
                                        DESK_LAYOUT_FILE_NEW };
    const char *old = FW_SET_TEXT("dark", "rose", "sand", "medium"), *want = FW_SET_TEXT("light", "teal", "wallpaper", "medium");
    struct settings teal = { true, SETTINGS_TEAL, SETTINGS_WALLPAPER, SETTINGS_MEDIUM };
    fw_d2_begin();
    fw_disk = true;
    for (int i = 0; i < 10; i++) {
        int k = i / 2, end = i % 2;
        const char *text = k != 0 && k != 3 ? FW_BROKEN : FW_GOOD;
        fw_lay_boot(text, strlen(text));
        (void)fw_set_boot(old);
        fa_d->lay_on = true;
        fw_gone(path[k]);
        fw_file(path[k], "another program's\n");
        fw_held_open(path[k]);
        CHECK(fw_held != NULL);
        if (!fw_held)
            return;
        fw_klog_clear();
        fw_writes = fw_reads = 0;
        if (k == 3)
            files_app_settings_save(&teal, "a test");
        else
            (void)fa_lay_save("a test");
        if (k == 2) {
            CHECK(fw_held->nlink == 1 && fw_same_file(path[k], "another program's\n", 18));
            CHECK(fw_same_file(FW_DAMAGED_2, text, strlen(text)) && !fa_d->lay_wait && !files_app_dialog_open());
            CHECK(fw_klog_has("Files: desktop: the icon places saved (a test): "));
            fw_held_close();
            fw_gone(FW_DAMAGED);
            continue;
        }
        fw_polls(5);
        CHECK_EQ(fw_writes, 0);
        CHECK(k == 1 || fw_reads == 0);
        CHECK(fw_held->nlink == 1 && fw_same_file(path[k], "another program's\n", 18));
        CHECK(fw_same_file(DESK_LAYOUT_FILE, text, strlen(text)) && fw_same_file(SETTINGS_FILE, old, strlen(old)));
        CHECK(k == 3 ? fa_set_wait : fa_d->lay_wait);
        CHECK(!files_app_dialog_open());
        CHECK_EQ(fw_count(k == 3 ? "settings: the save waits for another program to close the file (a test)"
                                 : "Files: desktop: the icon places wait for another program to close the file (a test)"), 1);
        if (end) {
            fw_shutdown();
            CHECK(fw_held->nlink == 1 && fw_same_file(path[k], "another program's\n", 18) && fw_writes == 0);
            CHECK(fw_same_file(DESK_LAYOUT_FILE, text, strlen(text)) && fw_same_file(SETTINGS_FILE, old, strlen(old)));
            CHECK(fw_klog_has(k == 3 ? "settings: not saved (a test): another program has the file open"
                                     : "Files: desktop: the icon places not saved (a test): another program has the file open"));
            fw_held_close();
        } else {
            fw_held_close();
            fw_polls(3);
            CHECK(k == 3 ? fw_same_file(SETTINGS_FILE, want, strlen(want))
                         : fw_klog_has("Files: desktop: the icon places saved (a test): "));
            CHECK(k == 0 || k == 3 || fw_same_file(FW_DAMAGED, FW_BROKEN, sizeof(FW_BROKEN) - 1u));
            CHECK(!fw_exists(DESK_LAYOUT_FILE_NEW) && !fw_exists(FW_DAMAGED_NEW) && !fw_exists(SETTINGS_FILE_NEW));
        }
        CHECK(!fa_set_wait && !fa_d->lay_wait && !files_app_dialog_open());
        fw_gone(path[k]);
        fw_gone(FW_DAMAGED);
    }
    /* A failed save whose own .new can't be removed either: logged. */
    for (int k = 0; k < 3; k++) {
        fw_gone(FW_DAMAGED);
        fw_lay_boot(k == 1 ? FW_BROKEN : FW_GOOD, strlen(k == 1 ? FW_BROKEN : FW_GOOD));
        (void)fw_set_boot(old);
        fa_d->lay_on = true;
        fw_klog_clear();
        fw_weio = true;
        fw_ops.remove = fw_busy_remove;
        if (k == 2)
            files_app_settings_save(&teal, "a test");
        else
            (void)fa_lay_save("a test");
        fw_weio = false;
        fw_ops.remove = NULL;
        CHECK_EQ(fw_count("could not be removed ("), 1);
        CHECK(fw_klog_has(k == 0 ? "Files: the file " DESK_LAYOUT_FILE_NEW " of a save could not be removed ("
                          : k == 1 ? "Files: the file " FW_DAMAGED_NEW " of a save could not be removed ("
                                   : "Files: the file " SETTINGS_FILE_NEW " of a save could not be removed ("));
        fw_dlg_shut();
        fw_gone(DESK_LAYOUT_FILE_NEW);
        fw_gone(FW_DAMAGED_NEW);
        fw_gone(SETTINGS_FILE_NEW);
    }
    fw_gone(FW_DAMAGED);
    (void)fw_set_boot(0);
    fw_disk = false;
    fw_d2_end();
}

/* R5 (the mutations of the third review's round): another program's file
 * takes the place of a save's .new at any hold (0, desktop-layout.new; 1,
 * desktop-layout.damaged.new; 2, settings.new): it is never written into,
 * renamed or removed, and the old files stay. */
static void test_s4c_new_taken(void)
{
    static const char *const path[3] = { DESK_LAYOUT_FILE_NEW, FW_DAMAGED_NEW, SETTINGS_FILE_NEW };
    const char *old = FW_SET_TEXT("dark", "rose", "sand", "medium");
    struct settings teal = { true, SETTINGS_TEAL, SETTINGS_WALLPAPER, SETTINGS_MEDIUM };
    fw_d2_begin();
    fw_disk = true;
    for (int k = 0; k < 3; k++) {
        const char *text = k == 1 ? FW_BROKEN : FW_GOOD;
        uint32_t at = 0, seen = 0, lost = 0;
        do {
            at++;
            fw_gone(path[k]);
            fw_gone(FW_DAMAGED);
            fw_file(FW_DAMAGED, FW_EARLIER);
            fw_lay_boot(text, strlen(text));
            (void)fw_set_boot(old);
            fa_d->lay_on = true;
            fw_sw_path = path[k];
            fw_sw_n = 0;
            fw_sw_at = at;
            fw_swap_made = false;
            fw_hold_hook = fw_new_hook;
            if (k == 2)
                files_app_settings_save(&teal, "a test");
            else
                (void)fa_lay_save("a test");
            fw_hold_hook = NULL;
            seen += fw_swap_made;
            lost += fw_swap_made && !fw_same_file(path[k], "another program's\n", 18);
            lost += fw_swap_made && !(k == 2 ? fw_same_file(SETTINGS_FILE, old, strlen(old))
                                             : fw_same_file(DESK_LAYOUT_FILE, text, strlen(text)));
            lost += fw_swap_made && !fw_same_file(FW_DAMAGED, FW_EARLIER, sizeof(FW_EARLIER) - 1u);
            fw_dlg_shut();
        } while (fw_sw_n >= at && at < 200);
        CHECK(at > 6 && at < 200 && seen > 2);
        CHECK_EQ(lost, 0);
        fw_gone(path[k]);
    }
    fw_gone(FW_DAMAGED);
    (void)fw_set_boot(0);
    fw_disk = false;
    fw_d2_end();
}

/* 1.6a S5-1 (B3; written first): at the start of any hold of a save another
 * program writes into the save's own .new file (the same file: 0,
 * desktop-layout.new; 1, desktop-layout.damaged.new; 2, settings.new),
 * closed again (how 0), one that leaves it open (1) or only opens it (2),
 * or one that only adds to its end and closes it (3):
 * what it wrote never becomes Madire's file or a copy, no old file is lost,
 * and the save is made in the end, with Madire's own bytes. */
static int fw_sp_how;
static bool fw_sp_done;

static void fw_spoil_hook(void)
{
    struct vnode *n = NULL;
    if (++fw_sw_n != fw_sw_at || vfs_lookup(&fw_vfs, fw_vfs.root, fw_sw_path, &n) != 0)
        return;
    fw_sp_done = true;
    if (fw_sp_how != 2)
        CHECK_EQ(vfs_write(&fw_vfs, n, fw_sp_how == 3 ? n->size : n->size > 9u ? n->size - 9u : 0, "spoiled!\n", 9), 9);
    if (fw_sp_how == 1 || fw_sp_how == 2)
        fw_held_open(fw_sw_path);
}

static bool fw_spoiled(const char *path)
{
    static char got[40960];
    int64_t r = fw_cat(path, got, sizeof(got) - 1u);
    got[r > 0 ? r : 0] = '\0';
    return strstr(got, "spoil") != NULL;
}

static void test_s5_new_spoiled(void)
{
    static const char *const path[3] = { DESK_LAYOUT_FILE_NEW, FW_DAMAGED_NEW, SETTINGS_FILE_NEW };
    const char *old = FW_SET_TEXT("dark", "rose", "sand", "medium"), *want = FW_SET_TEXT("light", "teal", "wallpaper", "medium");
    struct settings teal = { true, SETTINGS_TEAL, SETTINGS_WALLPAPER, SETTINGS_MEDIUM };
    fw_d2_begin();
    fw_disk = true;
    for (int i = 0; i < 12; i++) {
        int k = i / 4;
        const char *text = k == 1 ? FW_BROKEN : FW_GOOD;
        uint32_t at = 0, seen = 0, lost = 0, unsaved = 0;
        fw_sp_how = i % 4;
        do {
            at++;
            fw_gone(path[k]);
            fw_gone(FW_DAMAGED);
            fw_lay_boot(text, strlen(text));
            (void)fw_set_boot(old);
            fa_set_said = false;
            fa_d->lay_on = true;
            fw_held = NULL;
            fw_sw_path = path[k];
            fw_sw_n = 0;
            fw_sw_at = at;
            fw_sp_done = false;
            fw_hold_hook = fw_spoil_hook;
            if (k == 2)
                files_app_settings_save(&teal, "a test");
            else
                (void)fa_lay_save("a test");
            fw_hold_hook = NULL;
            seen += fw_sp_done;
            lost += fw_spoiled(DESK_LAYOUT_FILE) || fw_spoiled(SETTINGS_FILE) || (fw_copies() && fw_spoiled(FW_DAMAGED));
            lost += k == 1 && !fw_same_file(DESK_LAYOUT_FILE, text, strlen(text)) && !fw_same_file(FW_DAMAGED, text, strlen(text));
            /* a program that has it open: never Madire's file while it may still write */
            lost += fw_held && fw_held->nlink != 0 && !fw_same_file(path[k], "", 0) && !fw_exists(path[k]);
            fw_held_close();
            fw_dlg_shut();
            fw_polls(3);
            if (k == 2)
                files_app_settings_save(&teal, "a test");
            else
                (void)fa_lay_save("a test");
            unsaved += k == 2 ? !fw_same_file(SETTINGS_FILE, want, strlen(want))
                              : !fw_klog_has("Files: desktop: the icon places saved (a test): ");
            unsaved += k == 1 && !fw_same_file(FW_DAMAGED, text, strlen(text));
            unsaved += files_app_dialog_open();
            fw_dlg_shut();
        } while (fw_sw_n >= at && at < 200);
        CHECK_EQ(lost, 0);
        CHECK_EQ(unsaved, 0);
        CHECK(at > 6 && at < 200 && seen >= 3);         /* T2: the holds with the file there were seen: written, read back, renamed */
        if (lost || unsaved)
            printf("  S5: B3: case %d: lost %u, unsaved %u, of %u holds\n", i, lost, unsaved, at - 1u);
        fw_gone(path[k]);
    }
    fw_gone(FW_DAMAGED);
    (void)fw_set_boot(0);
    fw_disk = false;
    fw_d2_end();
}

/* 1.6a S5-1 (B2; written first): a copy of a file named as the icon places'
 * (k 0, 1) or the settings' file (2, 3) fails by itself, in a later piece (k
 * 0, 2) or in its first one (1, 3), and its half-made file can't be removed
 * either: logged, and that file is kept as Files' own half-made one, never
 * judged damaged nor written over. B1: then a restart, after which it can
 * only look damaged: the next save copies it, and the earlier copy, which
 * it would have replaced, is still whole. */
static void test_s5_copy_fails_left(void)
{
    struct settings teal = { true, SETTINGS_TEAL, SETTINGS_WALLPAPER, SETTINGS_MEDIUM };
    fw_d2_begin();
    fw_disk = true;
    fw_dir("/home/user/hl");
    for (int k = 0; k < 4; k++) {
        int set = k / 2, first = k % 2;
        const char *at = set ? SETTINGS_FILE : DESK_LAYOUT_FILE, *src = set ? "/home/user/hl/settings" : "/home/user/hl/desktop-layout";
        memset(fa_left, 0, sizeof(fa_left));
        fw_gone(FW_DAMAGED);
        fw_file(FW_DAMAGED, FW_EARLIER);
        fw_lay_boot(FW_GOOD, sizeof(FW_GOOD) - 1u);
        (void)fw_set_boot(FW_SET_TEXT("dark", "rose", "sand", "medium"));
        fa_set_said = false;
        fw_files_fresh();
        fw_bigfile(src, 16000);
        fw_gone(at);
        fw_go("/home/user/hl");
        fw_ctrl('a');
        fw_ctrl('c');
        fw_go("/home/user/.config/madire");
        fw_klog_clear();
        fw_weio = first != 0;
        fw_ops.remove = fw_busy_remove;
        fw_ctrl('v');
        if (!first) {
            CHECK(fw_poll_paste_copying(60) && fw_exists(at));
            fw_weio = true;
        }
        for (int i = 0; i < 200 && fa_job != FA_JOB_NONE; i++)
            files_app_poll(++fw_now);
        fw_weio = false;
        fw_ops.remove = NULL;
        CHECK(fa_job == FA_JOB_NONE && fw_exists(at) && fw_size(at) < 16000);
        int64_t half = fw_size(at);
        CHECK_EQ(fw_count("Files: the partial copy "), 1);
        CHECK(fw_klog_has(" could not be removed (") && fa_left[set].kind == FILES_K_FILE);
        fw_dlg_shut();
        fw_files_close();
        fw_desk_settle();
        fw_klog_clear();
        if (set)
            files_app_settings_save(&teal, "the mode");
        else
            fw_drag_a(6, 5);
        CHECK(fw_klog_has("a half-made copy is there") && fw_size(at) == half && fw_copies() == 1);
        CHECK(fw_same_file(FW_DAMAGED, FW_EARLIER, sizeof(FW_EARLIER) - 1u));
        fw_dlg_shut();
        if (!set) {                                 /* B1: the restart, then a move */
            static char was[16384];
            CHECK_EQ(fw_cat(at, was, sizeof(was)), half);
            memset(fa_left, 0, sizeof(fa_left));
            fa_d->lay_said = 0;
            fa_d->lay_keep = FA_KEEP_NONE;
            fw_klog_clear();
            fw_lay_again();
            fw_drag_a(5, 5);
            CHECK(fw_klog_has("Files: desktop: the icon places saved (a move): "));
            CHECK(fw_same_file(FW_DAMAGED, FW_EARLIER, sizeof(FW_EARLIER) - 1u));
            CHECK(fw_same_file(FW_DAMAGED_2, was, (uint64_t)half) && fw_copies() == 2);
        }
        fw_gone(at);
        fw_gone(src);
        fw_dlg_shut();
    }
    CHECK_EQ(vfs_rmdir(&fw_vfs, fw_vfs.root, "/home/user/hl"), 0);
    memset(fa_left, 0, sizeof(fa_left));
    fw_gone(FW_DAMAGED);
    (void)fw_set_boot(0);
    fw_disk = false;
    fw_d2_end();
}

/* V7: a damaged file is another damaged one at the start of any hold of a
 * save: judged again in the same save: its text is at its path or in the
 * copy, the places are saved and nothing is said. Another one at every
 * hold: given up after three times, in the changed file's words. */
static uint32_t fw_an;

static void fw_always_hook(void)
{
    char text[200];
    ksnprintf(text, sizeof(text), "%sagain %u\n", FW_BROKEN, 1000u + ++fw_an);
    fw_gone(DESK_LAYOUT_FILE);
    fw_file(DESK_LAYOUT_FILE, text);
}

static void test_s4c_judged_again(void)
{
    static const char other[] = FW_BROKEN "another damaged one\n";
    uint32_t at = 0, lost = 0, unsaved = 0, copied = 0;
    fw_d2_begin();
    fw_sw_path = DESK_LAYOUT_FILE;
    fw_sw_text = other;
    do {
        at++;
        fw_gone(FW_DAMAGED);
        fw_lay_boot(FW_BROKEN, sizeof(FW_BROKEN) - 1u);
        fa_d->lay_on = true;
        fw_sw_n = 0;
        fw_sw_at = at;
        fw_klog_clear();
        fw_hold_hook = fw_sw_hook;
        CHECK_EQ(fa_lay_save("a test"), 0);
        fw_hold_hook = NULL;
        bool here = fw_same_file(DESK_LAYOUT_FILE, other, sizeof(other) - 1u);
        bool copy = fw_copied(other, sizeof(other) - 1u) == 1;
        lost += fw_sw_n >= at && !here && !copy;
        copied += copy;
        unsaved += !fw_klog_has("Files: desktop: the icon places saved (a test): ") || files_app_dialog_open();
        fw_dlg_shut();
    } while (fw_sw_n >= at && at < 200);
    CHECK_EQ(lost, 0);
    CHECK_EQ(unsaved, 0);
    CHECK(at > 8 && at < 200 && copied > 4);
    fw_gone(FW_DAMAGED);
    fw_file(FW_DAMAGED, FW_EARLIER);
    fw_lay_boot(FW_BROKEN, sizeof(FW_BROKEN) - 1u);
    fa_d->lay_on = true;
    fw_an = 0;
    fw_hold_hook = fw_always_hook;
    CHECK_EQ(fa_lay_save("a test"), 0);
    fw_hold_hook = NULL;
    CHECK(fw_dlg_says(FW_CHANGED) && fw_an > 3 && fw_an < 200);
    CHECK(fw_begins(DESK_LAYOUT_FILE, FW_BROKEN "again 1"));
    CHECK(fw_same_file(FW_DAMAGED, FW_EARLIER, sizeof(FW_EARLIER) - 1u) && !fw_exists(FW_DAMAGED_NEW));
    fw_dlg_shut();
    fw_gone(FW_DAMAGED);
    fw_d2_end();
}

/* 1.6a S5-1 (the fresh-eyes review; written first): another program removes
 * the damaged layout file (only that) at the start of any hold of a save,
 * with an earlier copy there (1; also compared with) or none (0): judged
 * again at once, as V7: the places are saved and nothing is said of a file
 * that is gone; the earlier copy stays. */
static void fw_rm_hook(void)
{
    if (++fw_sw_n == fw_sw_at)
        fw_gone(DESK_LAYOUT_FILE);
}

static void test_s5_removed(void)
{
    fw_d2_begin();
    for (int k = 0; k < 2; k++) {
        uint32_t at = 0, lost = 0, unsaved = 0, again = 0;
        do {
            at++;
            fw_gone(FW_DAMAGED);
            if (k)
                fw_file(FW_DAMAGED, FW_EARLIER);
            fw_lay_boot(FW_BROKEN, sizeof(FW_BROKEN) - 1u);
            fa_d->lay_on = true;
            fw_sw_n = 0;
            fw_sw_at = at;
            fw_klog_clear();
            fw_hold_hook = fw_rm_hook;
            int r = fa_lay_save("a test");
            fw_hold_hook = NULL;
            lost += k && !fw_same_file(FW_DAMAGED, FW_EARLIER, sizeof(FW_EARLIER) - 1u);
            unsaved += r != 0 || !fw_klog_has("Files: desktop: the icon places saved (a test): ") || files_app_dialog_open();
            again += fw_copies() == k;      /* gone before a copy was made */
            fw_dlg_shut();
        } while (fw_sw_n >= at && at < 200);
        CHECK_EQ(lost, 0);
        CHECK_EQ(unsaved, 0);
        CHECK(at > 8 && at < 200 && again > 4);
    }
    fw_gone(FW_DAMAGED);
    fw_d2_end();
}

/* R1's second looks (V8): another program opens the file at the start of
 * any hold of a save and begins to write (k, the part it has written: 0,
 * none; 1, a later version's first line; 2, half a file): while it is open
 * nothing is said and nothing of it is taken, and a file open at the first
 * look is not even read; it writes the rest and closes: the save is made
 * or refused then. 0 to 1: a good and a damaged layout file; 2: settings. */
static const char *fw_ow_part;

static void fw_openwrite_hook(void)
{
    if (++fw_sw_n != fw_sw_at)
        return;
    fw_held_open(fw_sw_path);
    if (!fw_held)
        return;
    while (vfs_truncate_step(&fw_vfs, fw_held, 0, 16) > 0) {
    }
    CHECK_EQ(vfs_write(&fw_vfs, fw_held, 0, fw_ow_part, strlen(fw_ow_part)), (int64_t)strlen(fw_ow_part));
}

static void test_s4c_opened_written(void)
{
    static const char *const part[2][3] = { { "", "madire-desktop-layout 3\n", "madire-desktop-layout 2\nsize=med" },
                                            { "", "madire-settings 2\n", "madire-settings 1\nmode=li" } };
    struct settings teal = { true, SETTINGS_TEAL, SETTINGS_WALLPAPER, SETTINGS_MEDIUM };
    fw_d2_begin();
    fw_disk = true;
    for (int i = 0; i < 9; i++) {
        int p = i / 3;
        uint32_t at = 0, held = 0, said = 0, lost = 0;
        const char *text = p == 1 ? FW_BROKEN : FW_GOOD;
        fw_sw_path = p == 2 ? SETTINGS_FILE : DESK_LAYOUT_FILE;
        fw_ow_part = part[p == 2][i % 3];
        do {
            at++;
            fw_gone(FW_DAMAGED);
            fw_file(FW_DAMAGED, FW_EARLIER);
            fw_lay_boot(text, strlen(text));
            (void)fw_set_boot(FW_SET_TEXT("dark", "rose", "sand", "strong"));
            fa_set_said = false;
            fa_d->lay_on = true;
            fa_d->lay_wait = false;
            fw_held = NULL;
            fw_sw_n = 0;
            fw_sw_at = at;
            fw_hold_hook = fw_openwrite_hook;
            if (p == 2)
                files_app_settings_save(&teal, "a test");
            else
                CHECK_EQ(fa_lay_save("a test"), 0);
            fw_hold_hook = NULL;
            bool waits = p == 2 ? fa_set_wait : fa_d->lay_wait;
            lost += fw_held && fw_held->nlink != 1;
            lost += !fw_same_file(FW_DAMAGED, FW_EARLIER, sizeof(FW_EARLIER) - 1u);             /* R-28 */
            lost += fw_copies() == 2 && !fw_same_file(FW_DAMAGED_2, FW_BROKEN, sizeof(FW_BROKEN) - 1u); /* never half a file */
            /* open and not replaced before: the change is not given up, it waits */
            lost += fw_held && !waits && !fw_klog_has(p == 2 ? "settings: saved: a test: "
                                                             : "Files: desktop: the icon places saved (a test): ");
            if (fw_held && waits) {
                held++;
                fw_reads = fw_writes = 0;
                fw_polls(3);
                said += files_app_dialog_open() || fw_reads != 0 || fw_writes != 0;
                CHECK(fw_same_file(fw_sw_path, fw_ow_part, strlen(fw_ow_part)));
            }
            said += files_app_dialog_open();
            fw_held_close();
            fw_gone(fw_sw_path);                /* and it is done: its file moved away */
            fw_polls(3);
            CHECK(!fa_set_wait && !fa_d->lay_wait && !files_app_dialog_open());
            fw_dlg_shut();
        } while (fw_sw_n >= at && at < 200);
        CHECK(at > 8 && at < 200 && held > 4);
        CHECK_EQ(lost, 0);
        CHECK_EQ(said, 0);
        if (said || lost)
            printf("  S4c: V8: case %d: said or read %u, lost %u times of %u holds\n", i, said, lost, at - 1u);
    }
    /* Opened at any hold of a copy that fails (the disk is full): it waits
     * for the program first, nothing said yet; closed, the disk's words. */
    uint32_t at = 0;
    fw_sw_path = DESK_LAYOUT_FILE;
    fw_sw_text = NULL;
    do {
        at++;
        fw_gone(FW_DAMAGED);
        fw_lay_boot(FW_BROKEN, sizeof(FW_BROKEN) - 1u);
        fa_d->lay_on = true;
        fw_held = NULL;
        fw_sw_n = 0;
        fw_sw_at = at;
        fw_wleft = 0;
        fw_wnospc = true;
        fw_hold_hook = fw_open_hook;
        CHECK_EQ(fa_lay_save("a test"), 0);
        fw_hold_hook = NULL;
        CHECK(fw_held ? fa_d->lay_wait && !files_app_dialog_open() : fw_dlg_says(FW_FULL));
        fw_held_close();
        fw_polls(3);
        CHECK(fw_dlg_says(FW_FULL) && !fa_d->lay_wait);
        fw_wnospc = false;
        fw_wleft = -1;
        CHECK(fw_same_file(DESK_LAYOUT_FILE, FW_BROKEN, sizeof(FW_BROKEN) - 1u));
        fw_dlg_shut();
    } while (fw_sw_n >= at && at < 200);
    CHECK(at > 6 && at < 200);
    fw_gone(FW_DAMAGED);
    (void)fw_set_boot(0);
    fw_disk = false;
    fw_d2_end();
}

/* V8: the stop's limit for the other actions, each at Shut down with the
 * time running out: 0, an undo's copy back to the other filesystem, its
 * removal failing; 1, a move at the delete of its original: the whole
 * original keeps its hidden name; 2, the same move's copy changed by
 * another program: left under its own name, not renamed any more; 3, Move
 * to Trash at its info file. It returns, and no item is lost. */
static void test_s4c_stop_others(void)
{
    char head[4];
    fw_xfs_mount();
    fw_d2_begin();
    for (int k = 0; k < 4; k++) {
        fw_undo_empty();
        fw_files_fresh();
        fw_disk = true;
        fw_bigfile("/home/user/x1/so.txt", 9000);
        fw_ticks = 1000;
        if (k == 0) {
            fw_xmove_all();
            fw_ctrl('z');
            CHECK(fw_poll_copying(40));
        } else if (k == 1) {
            fw_xmove_begin();
            CHECK(fw_poll_move_del(200));
        } else if (k == 2) {
            fw_xmove_begin();
            CHECK(fw_poll_paste_copying(40));
            fw_overwrite("/home/user/x2/.madire-move-1", 'z', 4);
        } else {
            fw_go("/home/user/x1");
            fw_ctrl('a');
            fw_key(KEY_DELETE, 0, 0);
            for (int i = 0; i < 50 && !fa_jinfo_made; i++)
                files_app_poll(++fw_now);
            CHECK(fa_jinfo_made);
        }
        fw_klog_clear();
        fw_ticks = 1000;
        fw_save_ticks = 160;
        fw_tick = k == 1 ? FILES_APP_STOP_TICKS : k == 2 ? 160 : 0;     /* 2: late after the removal's first step */
        if (k == 0 || k == 3)
            fw_ops.remove = fw_busy_remove;
        uint32_t looks = fw_looks;
        fw_shutdown();
        looks = fw_looks - looks;
        fw_tick = 0;
        fw_ops.remove = NULL;
        fw_save_ticks = 0;
        CHECK(fa_job == FA_JOB_NONE && fa_end_at == 0 && fw_holds == 0);
        CHECK(looks < 40 && (k == 1 || k == 2 || fw_ticks <= 1000u + FILES_APP_STOP_TICKS + 160u));
        CHECK(fw_klog_has("Files: action stopped (shutting down)"));
        if (k == 0) {
            CHECK(fw_size("/home/user/x2/so.txt") == 9000 && !fw_exists("/home/user/x1/so.txt"));
            CHECK(fw_exists("/home/user/x1/.madire-undo-1"));
            CHECK(fw_klog_has("Files: undo: no time was left to remove the temporary copy /home/user/x1/.madire-undo-1 "
                              "(shutting down): left as it is"));
        } else if (k == 1) {
            CHECK(fw_size("/home/user/x2/so.txt") == 9000 && fw_size("/home/user/x1/.madire-move-del-1") == 9000);
            CHECK(!fw_exists("/home/user/x1/so.txt (kept by move)"));
            CHECK(fw_klog_has("it is kept as '/home/user/x1/.madire-move-del-1'"));
        } else if (k == 2) {
            CHECK(fw_size("/home/user/x1/so.txt") == 9000);
            CHECK(fw_cat("/home/user/x2/.madire-move-1", head, sizeof(head)) >= 3 && head[0] == 'z');
            CHECK(!fw_exists("/home/user/x2/so.txt (partial copy by move)"));
            CHECK(fw_klog_has("Files: move: the temporary copy /home/user/x2/.madire-move-1 is left as it is"));
        } else {
            CHECK(fw_size("/home/user/x1/so.txt") == 9000 && !fw_exists(TRASH_DIR "/files/so.txt"));
            CHECK(fw_exists(TRASH_DIR "/info/so.txt.trashinfo"));
            CHECK(fw_klog_has("Files: the info file " TRASH_DIR "/info/so.txt.trashinfo could not be removed (no time was "
                              "left): left as it is"));
        }
        fw_gone("/home/user/x1/so.txt");
        fw_gone("/home/user/x2/so.txt");
        fw_gone("/home/user/x1/.madire-undo-1");
        fw_gone("/home/user/x1/.madire-move-del-1");
        fw_gone("/home/user/x2/.madire-move-1");
        fw_gone(TRASH_DIR "/info/so.txt.trashinfo");
        fw_gone("/home/user/x1/so.txt (kept by move)");
        fw_gone("/home/user/x2/so.txt (partial copy by move)");
        fw_disk = false;
        fw_dlg_shut();
        fw_files_close();
    }
    fw_d2_end();
}

/* V3 (the worst case): a stop that never ends (the test option stophold),
 * then saves that never end (savehold): each ends at its own limit, the
 * old files and the source whole, and files_app_end returns. */
static void test_s4c_worst(void)
{
    struct settings teal = { true, SETTINGS_TEAL, SETTINGS_WALLPAPER, SETTINGS_MEDIUM };
    const char *old = FW_SET_TEXT("dark", "rose", "sand", "medium");
    fw_xfs_mount();
    fw_d2_begin();
    fw_undo_empty();
    fw_disk = true;
    fw_lay_boot(FW_GOOD, sizeof(FW_GOOD) - 1u);
    (void)fw_set_boot(old);
    fw_files_fresh();
    fw_dir("/home/user/x1/Big");
    fw_file("/home/user/x1/Big/f0", "source\n");
    files_app_stophold_option(true);
    files_app_savehold_option(true);
    fw_xmove_begin();
    for (int i = 0; i < 5000 && !fw_exists("/home/user/x2/.madire-move-1"); i++)
        files_app_poll(++fw_now);
    fw_polls(20);
    CHECK(fa_job == FA_JOB_PASTE);
    files_app_settings_save(&teal, "the mode");
    fa_d->lay_wait = true;
    fa_d->lay_why = "a move";
    fw_klog_clear();
    fw_ticks = 1000;
    fw_tick = 1;
    files_app_end("shutting down");
    fw_tick = 0;
    files_app_stophold_option(false);
    files_app_savehold_option(false);
    CHECK(fw_ticks >= 1000u + FILES_APP_STOP_TICKS + FILES_APP_FLUSH_TICKS &&
          fw_ticks <= 1000u + FILES_APP_STOP_TICKS + FILES_APP_FLUSH_TICKS + 40u);
    CHECK(fw_klog_has("Files: the saves that wait are held (the test option savehold)"));
    CHECK(fw_klog_has("settings: not saved (the mode): no time was left") &&
          fw_klog_has("Files: desktop: the icon places not saved (a move): no time was left"));
    CHECK(fw_same_file(SETTINGS_FILE, old, strlen(old)) && fw_same_file(DESK_LAYOUT_FILE, FW_GOOD, sizeof(FW_GOOD) - 1u));
    CHECK(fw_same_file("/home/user/x1/Big/f0", "source\n", 7) && fa_job == FA_JOB_NONE && fa_end_at == 0);
    fw_gone("/home/user/x1/Big/f0");
    fw_gone("/home/user/x2/.madire-move-1/f0");
    CHECK_EQ(vfs_rmdir(&fw_vfs, fw_vfs.root, "/home/user/x1/Big"), 0);
    CHECK_EQ(vfs_rmdir(&fw_vfs, fw_vfs.root, "/home/user/x2/.madire-move-1"), 0);
    (void)fw_set_boot(0);
    fw_disk = false;
    fw_dlg_shut();
    fw_files_close();
    fw_d2_end();
}

/* 1.6a S4c-2 (backlog 192): the part of the header that moves the window,
 * right before the next paint after a change of width; none left: -1. */
static void test_s4c_grip(void)
{
    struct rect r = fa_env.files->r, g = fa_env.files->grip;
    bool open = fa_env.files->open;
    fa_env.files->open = true;
    fa_grip_w = 0;
    files_app_grip();
    g = fa_env.files->grip;
    CHECK(g.w > 0 && g.h == 48);
    fa_env.files->r.w = r.w + 200;
    files_app_grip();
    CHECK(fa_env.files->grip.x != g.x || fa_env.files->grip.w != g.w);
    fa_env.files->r.x += 7;                     /* a move alone: the same grip, relative to the window */
    g = fa_env.files->grip;
    files_app_grip();
    CHECK(fa_env.files->grip.x == g.x && fa_env.files->grip.w == g.w);
    fa_env.files->r.w = 200;                    /* narrower than any window gets */
    files_app_grip();
    CHECK_EQ(fa_env.files->grip.w, -1);
    fa_env.files->r = r;
    files_app_grip();
    fa_env.files->open = open;
}

int main(void)
{
    printf("test_ui_fileswire\n");
    RUN(test_env_copied);
    RUN(test_files_menus);
    RUN(test_trash_menus);
    RUN(test_cut_marks_forward);        /* 1.6a R3 */
    RUN(test_copy_writes);
    RUN(test_drag_wired);               /* 1.5 stage 14b */
    RUN(test_s15c_wired);               /* 1.5 stage 15c */
    RUN(test_s15d_wired);               /* 1.5 stage 15d */
    RUN(test_desktop_wired);            /* 1.5 stage 15b */
    RUN(test_pins_wired);               /* 1.5 stage 15e */
    RUN(test_tpins_wired);              /* 1.5 stage 15f */
    RUN(test_one_action);               /* 1.5 stage 17 (note (20)): D1, D2 */
    RUN(test_close_cancels);            /* 1.5 stage 17 (note (20) (f)) */
    RUN(test_one_action_more);          /* 1.5 stage 17 (note (20) (f)) */
    RUN(test_desk_enter_nothing);       /* 1.6 stage 2 */
    RUN(test_desk_letter_selects);      /* 1.6 stage 2 */
    RUN(test_undo_rename_files_ctrl_z); /* 1.6 stage 3 (written first) */
    RUN(test_redo_ctrl_y);
    RUN(test_undo_menu_row_files);
    RUN(test_undo_rename_desk_ctrl_z);
    RUN(test_undo_menu_row_desk);
    RUN(test_undo_desk_full_list);
    RUN(test_undo_ident_hook);          /* 1.6 stage 3: the guards' cases (S3-m6 ... S3-m19) */
    RUN(test_undo_busy);
    RUN(test_undo_readonly);
    RUN(test_undo_in_field);
    RUN(test_undo_xfs_copy_fails);
    RUN(test_undo_xfs_changed);
    RUN(test_undo_xfs_same_size);
    RUN(test_undo_xfs_stopped);
    RUN(test_undo_trash_no_parents);
    RUN(test_undo_trash_path);
    RUN(test_paste_name_taken_meanwhile);   /* the owner's decision A (S3-m20) */
    RUN(test_undo_xfs_tmp_taken);
    RUN(test_undo_xfs_quiet);           /* the owner's decision 2, 2026-12-17 */
    RUN(test_undo_xfs_foreign);         /* F1, the owner's decision of 2026-12-17 (written first) */
    RUN(test_undo_xfs_kept_taken);      /* F1 (b) (written first) */
    RUN(test_undo_xfs_tmp_foreign);     /* F2 (written first) */
    RUN(test_undo_xfs_tmp_changed);     /* the second review's R1 (written first) */
    RUN(test_undo_xfs_kept_whole);      /* the owner's naming decision, 2026-12-17 */
    RUN(test_move_xfs_changed_copy);    /* 1.6a S3b (written first) */
    RUN(test_move_xfs_changed_end);     /* 1.6a S3b (written first) */
    RUN(test_copy_swapped_file);        /* 1.6a S3b: F3 (written first) */
    RUN(test_move_xfs_paths);           /* 1.6a S3b */
    RUN(test_move_xfs_desk);            /* 1.6a S3b: no window open */
    RUN(test_move_cut_kept_mixed);      /* 1.6a S3c (written first) */
    RUN(test_move_hold);                /* 1.6a S3c (written first) */
    RUN(test_desk_places_kept);         /* 1.6a D1: review F1 and F3 */
    RUN(test_desk_full);                /* 1.6a D1: the second review's A and G */
    RUN(test_desk_third);               /* 1.6a D1: the third review's fixes */
    RUN(test_d2_sizes);                 /* 1.6a D2: View, Sort by, and the D1 rows */
    RUN(test_d2_free);
    RUN(test_d2_auto);
    RUN(test_d2_sort);
    RUN(test_d2_hidden);
    RUN(test_d2_review);
    RUN(test_d2_upgrade);
    RUN(test_d2_renamed);
    RUN(test_d2_waits);
    RUN(test_s4c_damaged);              /* 1.6a S4c-2: R-26 (written first) */
    RUN(test_s4c_copy_fails);
    RUN(test_s4c_oversize);
    RUN(test_s4c_changed_since);
    RUN(test_s4c_set_load);             /* 1.6a S4c-2: C4's saved settings */
    RUN(test_s4c_set_save);
    RUN(test_s4c_set_fails);
    RUN(test_s4c_set_kept);
    RUN(test_s4c_set_waits);
    RUN(test_s4c_cut);
    RUN(test_s4c_put_back);             /* 1.6a S4c-2: the review's F1 to F7 (written first) */
    RUN(test_s4c_swap);
    RUN(test_s4c_unread_says);
    RUN(test_s4c_dead_mark);
    RUN(test_s4c_flush);
    RUN(test_s4c_flush_late);
    RUN(test_s4c_files_trash);
    RUN(test_s4c_held);                 /* 1.6a S4c-2: the second review's R1 to R5 (written first) */
    RUN(test_s4c_held_late);
    RUN(test_s4c_new_left);
    RUN(test_s4c_stop_limit);
    RUN(test_s4c_half_left);
    RUN(test_s4c_same_second);
    RUN(test_s4c_short_writes);
    RUN(test_s4c_new_open);
    RUN(test_s4c_new_taken);
    RUN(test_s4c_judged_again);
    RUN(test_s5_copies);
    RUN(test_s5_new_spoiled);
    RUN(test_s5_copy_fails_left);
    RUN(test_s5_removed);
    RUN(test_s4c_opened_written);
    RUN(test_s4c_stop_others);
    RUN(test_s4c_worst);
    RUN(test_s4c_grip);
    return unit_report("test_ui_fileswire");
}
