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
#include "kernel/display/ui_rect.c"
#include "kernel/display/ui_draw.c"
#include "kernel/display/icons.c"
#include "kernel/display/ui_icon.c"
#include "kernel/display/cicons.c"
#include "kernel/display/ui_cicon.c"
#include "kernel/display/ui_about.c"
#include "kernel/display/ui_widget.c"
#include "kernel/display/ui_window.c"
#include "kernel/display/ui_menu.c"
#include "kernel/display/ui_dialog.c"
#include "kernel/display/ui_menus.c"
#include "kernel/display/ui_textfield.c"
#include "kernel/display/ui_textclip.c"      /* 1.5 stage 15d: the text field's clipboard rules */
#include "kernel/display/ui_list.c"
#include "kernel/display/ui_files.c"
#include "kernel/display/ui_viewer.c"
#include "kernel/display/ui_deskicons.c"      /* 1.5 stage 15b: the desktop's icons */
#include "kernel/display/ui_deskdraw.c"
#include "kernel/files/files_core.c"
#include "kernel/files/trash_core.c"
#include "kernel/files/pins_core.c"         /* 1.5 stage 15e: the M panel's pins */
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

uint32_t fd_vfs_acquire(void)
{
    fw_holds++;
    return 0;
}

void fd_vfs_release(void)
{
    fw_holds--;
}

bool ext2_disk_retry(int *r, uint32_t *tries)
{
    (void)r;
    (void)tries;
    return false;
}

bool ext2_disk_mounted(void)
{
    return fw_disk;
}

bool ext2_disk_rw(void)
{
    return fw_disk;
}

bool ext2_disk_df(struct ext2_disk_dfinfo *out)
{
    (void)out;
    return false;
}

static bool fw_atapi;                   /* 1.5 stage 14b: This PC's CD drive */

bool ahci_has_atapi(void)
{
    return fw_atapi;
}

void klogf(const char *fmt, ...)
{
    (void)fmt;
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

#define FW_POOL 64u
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
static struct vfs_ops fw_ops;
static uint64_t fw_wmax;
static int fw_wleft = -1;
static bool fw_wnospc, fw_weio;
static int fw_writes;

static int64_t fw_write(void *fs, struct vnode *file, uint64_t off, const void *buf, uint64_t len)
{
    fw_writes++;
    if (fw_weio)
        return -FS_EIO;
    if (fw_wleft == 0)
        return fw_wnospc ? -FS_ENOSPC : 0;
    if (fw_wleft > 0)
        fw_wleft--;
    if (fw_wmax && len > fw_wmax)
        len = fw_wmax;
    return ramfs_ops.write(fs, file, off, buf, len);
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
    fw_fonts = (struct ui_fonts){ &fw_font_store[0], &fw_font_store[1] };
    /* The filesystem: /home/user with a folder and a file, a hidden
     * .local holding the Trash with one item and its info file. */
    CHECK_EQ(ramfs_init(&fw_fs, &fw_mem, RAMFS_MAX_NODES), 0);
    ramfs_set_pages(&fw_fs, &fw_source, FW_POOL);
    fw_ops = ramfs_ops;
    fw_ops.write = fw_write;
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
    /* Files, field by field as desktop.c sets it up. */
    files_app_options(false, false);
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
    ui_files_layout(fw_files_win.r, 4, fw_fonts.regular, fa_m->view.bar != UI_FILES_BAR_NONE, &lay);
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
    for (int k = 0; k < 4000 && (fa_reading || fa_job != FA_JOB_NONE || fa_dreading || fa_dwant); k++)
        files_app_poll(++fw_now);
    CHECK(!fa_reading && fa_job == FA_JOB_NONE && !fa_dreading && !fa_dwant);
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
    /* The Menu key with nothing selected: the desktop menu by the keyboard. */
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
    CHECK_EQ(files_app_panel_count(), 3);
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
    CHECK_EQ(files_app_panel_count(), 4);
    const struct ui_menu_tile *t = files_app_panel_tiles();
    CHECK(t != 0);
    if (!t)
        return;
    CHECK(strcmp(t[0].label, "Files") == 0 && strcmp(t[2].label, "About") == 0);
    CHECK(strcmp(t[3].label, "Pinned") == 0 && t[3].icon == UI_ICON_FOLDER);
    files_app_panel_action(UI_MENU_M_TILE, 7);  /* no such tile: nothing */
    CHECK_EQ(fa_m->pins.n, 1);
    /* Its item gone: dropped when the panel opens, the file saved again. */
    CHECK_EQ(vfs_rmdir(&fw_vfs, fw_vfs.root, "/home/user/Desktop/Pinned"), 0);
    CHECK_EQ(files_app_panel_count(), 3);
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
    CHECK_EQ(files_app_panel_count(), 4);
    CHECK(strcmp(t[3].label, "Desktop") == 0 && t[3].icon == UI_ICON_DESKTOP);     /* a home folder's emblem */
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
    /* An app by its name. */
    files_app_tpin_key("Console", false);
    CHECK_EQ(fa_m->tpins.n, 1);
    CHECK_EQ(fw_cat(TPINS_FILE, buf, sizeof(buf)), 8);
    CHECK(strcmp(buf, "Console\n") == 0);
    CHECK(fw_tb_n == 1 && strcmp(fw_tb_key0, "Console") == 0);
    files_app_tpin_key("Console", false);       /* already pinned: nothing */
    CHECK_EQ(fa_m->tpins.n, 1);
    files_app_tpin_key("Console", true);
    CHECK_EQ(fa_m->tpins.n, 0);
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

int main(void)
{
    printf("test_ui_fileswire\n");
    RUN(test_env_copied);
    RUN(test_files_menus);
    RUN(test_trash_menus);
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
    return unit_report("test_ui_fileswire");
}
