/*
 * The Files app and the Text Viewer, the kernel side (1.5 stage 12); see
 * files_app.h.
 */
#include "kernel/display/files_app.h"
#include <stddef.h>                         /* 1.5 stage 15b: offsetof (the window's part of the memory) */
#include "kernel/display/ui_deskdraw.h"   /* 1.5 stage 15b: the desktop's icons and dialog, drawn */
#include "kernel/display/ui_deskicons.h"  /* 1.5 stage 15b: the desktop's icons */
#include "kernel/display/ui_desklayout.h" /* 1.6a D1: the icons' places */
#include "kernel/display/pointer_core.h"   /* 1.5 stage 14b: the pointer Files asks for */
#include "kernel/display/tokens.h"         /* 1.5 stage 15b: the desktop's icons and dialog */
#include "kernel/display/ui_files.h"
#include "kernel/display/ui_icon.h"
#include "kernel/display/ui_list.h"
#include "kernel/display/ui_textfield.h"
#include "kernel/display/ui_viewer.h"
#include "kernel/files/files_core.h"
#include "kernel/files/files_ops.h"
#include "kernel/files/pins_core.h"         /* 1.5 stage 15e: the M panel's pins */
#include "kernel/files/trash_core.h"
#include "kernel/files/undo_core.h"         /* 1.6 stage 3: undo and redo */
#include "kernel/fs/ext2_disk.h"
#include "kernel/fs/ext2_vfs.h"             /* 1.6 stage 3: the inode generation (undo's identity) */
#include "kernel/fs/mount_core.h"
#include "kernel/fs/fs_errno.h"
#include "kernel/fs/ramfs_core.h"
#include "kernel/fs/vfs.h"
#include "kernel/fs/vfs_core.h"
#include "kernel/kprintf.h"
#include "kernel/memory/memory.h"
#include "kernel/memory/paging.h"
#include "kernel/memory/pmm.h"
#include "kernel/memory/pte.h"
#include "kernel/memory/vm_layout.h"
#include "kernel/proc/fd.h"
#include "kernel/settings/settings_core.h"  /* 1.6a S4c-2: the saved settings */
#include "kernel/storage/ahci.h"            /* 1.5 stage 14b: This PC's CD drive */
#include "kernel/timer.h"                   /* 1.6a S4c-2: the last saves' time limit */

typedef unsigned long long ull;

#define FA_STATUS_MAX 320u
/* 1.6a S3b: -FS_EBUSY's reason: in Files it comes only from its own guards
 * (a copy's file replaced by another program, F3; a change count that
 * moved under a guarded delete). */
#define FA_WHY_CHANGED "another program changed it"
#define FA_HOLD_ENTRIES 16u
#define FA_CHUNK 4096u
#define FA_LOC_MAX 48u                  /* 1.5 stage 13: an Original location text and its NUL */
#define FA_TFILES TRASH_DIR "/files"
#define FA_TINFO  TRASH_DIR "/info"

/* Files' memory (at VM_FILES_BASE; 1.5 stage 15b: mapped and zeroed once
 * when the desktop starts, kept until the power-off, D1). The window's
 * part comes first and is zeroed again each time the window opens (as the
 * whole area was zeroed at each open before), up to `scratch`; from
 * `scratch` on the part the desktop shares (the clipboard, which now
 * outlives the window, and the action's paths, walk and buffers) is never
 * zeroed again. */
struct fa_mem {
    struct files_entry entries[FILES_MAX_ENTRIES];
    char names[FILES_MAX_ENTRIES * (FILES_NAME_MAX + 1)];
    struct ui_list_item items[FILES_MAX_ENTRIES + 1];       /* the last: the limit's note */
    char sizes[FILES_MAX_ENTRIES][FILES_SIZE_TEXT];
    char dates[FILES_MAX_ENTRIES][FILES_DATE_TEXT];
    char hist_store[FILES_HISTORY_BYTES];
    char path[FILES_PATH_MAX + 1];          /* the folder shown */
    char rpath[FILES_PATH_MAX + 1];         /* the folder being read */
    char status[FA_STATUS_MAX];
    char select_name[FILES_NAME_MAX + 1];   /* the item to select when the reading ends */
    char panel_size[FILES_SIZE_TEXT], panel_date[FILES_DATE_TEXT];
    struct files_folder folder;
    struct files_history hist;
    struct files_pathbar pb;
    struct ui_list list;
    struct ui_textfield field;
    struct ui_list_clicks clicks;
    struct ui_files_view view;
    /* 1.5 stage 13: the Trash view's columns; 1.5 stage 14b: box
     * selection's starting selection (one flag per item). */
    char locs[FILES_MAX_ENTRIES][FA_LOC_MAX];
    uint8_t restorable[FILES_MAX_ENTRIES];
    uint8_t band_base[FILES_MAX_ENTRIES + 1];
    /* ---- 1.5 stage 15b: from here on the part the desktop shares ---- */
    char scratch[FILES_PATH_MAX + 1];
    char scratch2[FILES_PATH_MAX + 1];
    /* 1.5 stage 13: the clipboard (since 1.5 stage 15b one for Files and
     * the desktop, kept when the window closes), the walk (copy, delete), a
     * file chunk, a .trashinfo file and its parse, the action's paths, the
     * question's texts; 1.5 stage 14b: a drag's target folder. */
    char clip_store[FILES_CLIP_BYTES];
    struct files_clip clip;
    struct files_walk walk;
    uint8_t chunk[FA_CHUNK];
    uint8_t info_buf[TRASH_INFO_MAX];
    struct trash_info info;
    char jsrc[FILES_PATH_MAX + 1];          /* the action's item */
    char jdst[FILES_PATH_MAX + 1];          /* where it goes */
    char jdir[FILES_PATH_MAX + 1];          /* Paste's target folder */
    char jinfo[FILES_PATH_MAX + 1];         /* the item's info file (the Trash) */
    char slot[TRASH_NAME_MAX + 1];
    char ask1[FILES_OPS_LINE_MAX], ask2[FILES_OPS_LINE_MAX], ask_label[FILES_OPS_LABEL_MAX];
    char ask3[FILES_OPS_LINE_MAX];          /* 1.6 stage 3: a message's third line (empty for a question) */
    char drop_path[FILES_PATH_MAX + 1];
    /* 1.5 stage 15c (after run 47380325769: the owner's decision, out of
     * .bss): a location menu's path, a location's parent and name for its
     * Properties, the tree's short names, a card's panel values; through
     * the names below (fa_msrc_path ...), used only while fa_m is mapped. */
    char msrc_path[FILES_PATH_MAX + 1];
    char loc_parent[FILES_PATH_MAX + 1];
    char loc_name[FILES_NAME_MAX + 1];
    char card_short[UI_FILES_CARDS][32];
    char cp_vals[6][64];
    /* 1.5 stage 15d (note (17)(c); the owner: no new big statics, .bss
     * unchanged): the text clipboard (4 KiB, separate from `clip`), the
     * Console window's selection, the rename fields' double click, the
     * text drag held (FA_TDRAG_*), whether the items dragged hold a
     * protected folder, the path the protected-folder rule looks at. Copy
     * as path builds its text in scratch2. */
    struct ui_textclip textclip;
    char ppath[FILES_PATH_MAX + 1];
    struct files_app_csel csel;
    struct ui_list_clicks fclicks;
    uint8_t tdrag;
    bool drag_prot;
    /* 1.5 stage 15e (note (17)(d)): the M panel's pins, its tiles (the
     * apps, then the pins: labels into pins.buf, built again when the
     * panel opens), each pin's kind, the path the Pin row looks at. */
    struct pins pins;
    struct ui_menu_tile tiles[UI_MENU_TILES_MAX];
    uint8_t pin_kind[UI_MENU_PINS_MAX];
    char pin_path[FILES_PATH_MAX + 1];
    bool pins_said;                     /* the pins' "can't be saved" message shown (once a boot) */
    /* 1.5 stage 15f (note (17)(e)): the taskbar's pins, each one's kind
     * (FILES_K_*, or FA_TPIN_APP for an app name) and its button as the
     * desktop shows it (the strings in tpins.buf). */
    struct pins tpins;
    uint8_t tpin_kind[TPINS_MAX];
    struct ui_task_pin task[TPINS_MAX];
};
_Static_assert(PINS_MAX == UI_MENU_PINS_MAX, "the M panel shows every pin");
_Static_assert(TPINS_MAX == UI_TASK_PINS_MAX, "the taskbar shows every pin");     /* 1.5 stage 15f */
#define FA_TPIN_APP 0xFFu                /* 1.5 stage 15f: an app name's kind */
_Static_assert(FA_CHUNK >= PINS_FILE_MAX, "the pins file fits the chunk");

enum { FA_TDRAG_NONE, FA_TDRAG_FIELD, FA_TDRAG_DFIELD, FA_TDRAG_VIEWER };
_Static_assert(FILES_PATH_MAX + 1u >= UI_TEXTCLIP_MAX, "Copy as path's text fits scratch2");

#define FA_WINDOW_BYTES ((uint32_t)offsetof(struct fa_mem, scratch))

/* 1.5 stage 15b (C7): the desktop's icons: the Desktop folder's items
 * (Files' order; at most DESK_ICONS_MAX - 1, the Trash being icon 0), in
 * two folders: the one shown and the one being read (swapped when the
 * reading ends, so the icons never show a reading half done); their list
 * items (name, icon, selected: the actions' source, as Files' list items
 * are) and drawn items; the desktop's rename field; at VM_DESKF_BASE. */
#define FA_DESK_ITEMS (DESK_ICONS_MAX - 1u)
#define FA_DESK_NAMES 32768u                /* every name of FA_DESK_ITEMS items fits */
#define FA_DESKTOP FILES_HOME "/Desktop"
/* 1.6a D1: why the layout file seen last was refused (lay_keep). Since
 * S4c-2 (F1) every save judges the file that is there then (fa_lay_settle). */
#define FA_KEEP_NONE   0u
#define FA_KEEP_LATER  1u                   /* a later version's file (review F3, E) */
#define FA_KEEP_UNREAD 2u                   /* a file not read whole (review D) */
#define FA_KEEP_DAMAGED 3u                  /* 1.6a S4c-2 (R-26): damaged: never written over before it is copied */
#define FA_KEEP_BIG    4u                   /* 1.6a S4c-2: damaged and over the limit: not copied, so never written over */
/* 1.6a S4c-2 (F5): the "not saved" messages already said this boot (lay_said). */
#define FA_SAID_FAILED  1u                  /* a save that failed (D1's) */
#define FA_SAID_DEAD    2u                  /* R-26: a damaged file that can't be copied */
#define FA_SAID_FULL    4u                  /* the same, on a full disk */
#define FA_SAID_UNREAD  8u                  /* F4: a file that can't be read */
#define FA_SAID_CHANGED 16u                 /* F1b: a good file that isn't Madire's own last one */
struct fa_dmem {
    struct files_entry entries[2][FA_DESK_ITEMS];
    char names[2][FA_DESK_NAMES];
    struct files_folder folder[2];
    struct ui_list_item items[FA_DESK_ITEMS];
    struct ui_desk_item ditems[FA_DESK_ITEMS];
    struct ui_textfield field;
    char rname[FILES_NAME_MAX + 1];         /* the item being renamed */
    char select_name[FILES_NAME_MAX + 1];   /* the item to select when the reading ends */
    /* 1.6a D1 (R-18): the icons' places (ui_desklayout.h), all here so
     * that .bss stays as it is: each icon's place (0 the Trash; x < 0:
     * none), its cell (fa_di.cells), the places being read or remapped. */
    struct desk_place lay_want[DESK_ICONS_MAX];
    uint16_t lay_cell[DESK_ICONS_MAX];
    struct desk_place lay_new[DESK_ICONS_MAX];
    uint16_t lay_out[DESK_ICONS_MAX];
    struct desk_layout_parse lay_parse;
    bool lay_on;                            /* places in use (else packed, as before D1) */
    bool lay_read;                          /* the layout file read (at the first reading) */
    uint8_t lay_said;                       /* FA_SAID_*: the messages said, each once a boot (F5) */
    bool lay_wait;                          /* a save waits for the action running to end (the third review) */
    bool lay_open;                          /* or for another program to close the file (S4c-2, R1): logged */
    uint8_t lay_keep;                       /* FA_KEEP_*: why the file seen last was refused */
    struct undo_ident lay_seen;             /* the layout file last read at a start, or written (F1b: Madire's own) */
    uint32_t lay_seen_sum, lay_sum;         /* its bytes' checksum (an edit as long, in the same second); fa_lay_read's last */
    bool lay_drop, lay_drop_end;            /* Files' items dropped on the desktop: where, until the job's reading */
    bool lay_drop_last;                     /* the reading started after the job's end */
    struct desk_place lay_drop_at;
    bool lay_carry;                         /* a rename: the new name takes the old one's place */
    struct desk_place lay_carry_at;
    char lay_carry_name[FILES_NAME_MAX + 1];
    int32_t lay_grab_x, lay_grab_y;         /* a drag: the pointer's offset in the held icon's cell */
    int32_t lay_held;                       /* the icon pressed (-1: none) */
    /* 1.6a D2 (R-18): the desktop's View settings, whether they are saved
     * even with no place in use (a setting changed, or a version 2 file
     * read), the icons' places as drawn while Align is off (fa_di.at), a
     * waited save's reason, and each item's identity (by its name's offset
     * in the folder's names: the sort moves the entries), so an item
     * renamed anywhere keeps its place. */
    struct desk_settings lay_set;
    bool lay_set_on;
    struct desk_place lay_at[DESK_ICONS_MAX];
    const char *lay_why;
    const char *pins_why[2];                /* the pins' saves that wait (0 the M panel's, 1 the taskbar's): why, or null */
    struct fa_lay_id {
        uint64_t ino;
        uint32_t gen, name_off;
        uint16_t fs_id;
        uint8_t kind;                       /* enum files_kind; 0: none */
    } lay_id[2][FA_DESK_ITEMS];
};

/* The Text Viewer's memory (at VM_VIEWER_BASE while it is open). */
struct fa_vmem {
    uint8_t buf[UI_VIEWER_MAX];
    char title[FILES_NAME_MAX + 1];
    char path[FILES_PATH_MAX + 1];
    struct ui_viewer v;
};

/* 1.6 stage 3 (Q1, Q9): the undo history, one for Files and the desktop,
 * at VM_UNDO_BASE (16 pages, mapped and zeroed once with Files' areas when
 * the desktop starts: all three or none; in memory only, empty at every
 * start): the history and its arena, and the undo or redo running (the
 * record, its direction, who started it, its counts, the item's names and
 * identity, the cross-filesystem copy's temporary name). Reached through
 * fa_u while fa_m is set (no static of its own). */
#define FA_UNDO_NAMES 12u                   /* names a skip message can show (decision 13) */
struct fa_ustate {
    struct undo_hist hist;
    uint8_t rec_action;                     /* the record being built: its action (L5's) */
    bool redo, desk, stopped, xfs, tmp_made, ignore;
    int32_t k;                              /* the record undone or redone */
    uint8_t action;
    uint32_t n, done, skipped;
    struct undo_ident before;               /* cross-filesystem: the item when its copy began (exact) */
    uint64_t changes;                       /* cross-filesystem: its filesystem's change count then */
    struct undo_ident want;                 /* the folder it goes into, as recorded */
    char nb[UNDO_NAME_MAX + 1], na[UNDO_NAME_MAX + 1];  /* the item's names before and after */
    char tmp[FILES_PATH_MAX + 1];           /* cross-filesystem: the hidden temporary name (the copy's, then the moved item's) */
    char why[64];                           /* a stop's reason */
    /* F1 and F2 (the owner's decisions of 2026-12-17): the guard on one
     * filesystem's change count (fa_ug_may_locked), the moved item renamed
     * aside, the old copies kept (their count, the first one's line and
     * whether it changed, for the message). */
    bool gon, gstrict, gforeign, aside, kept_changed, kept_partial;
    uint16_t gfs;
    uint32_t kept_n;
    uint64_t gexp;
    char kept_line[FILES_OPS_LINE_MAX];
    /* 1.6a S3b: F3, the file a copy made (its identity, taken in the hold
     * that made it): every chunk is written only into it, and a partial
     * copy is removed only if it is still it (con: one is being copied);
     * the forward move across filesystems (the same machinery as undo's
     * copy back, these fields reused): its items skipped because they
     * changed during the copy (the first one's name in nb). */
    struct undo_ident cfile;
    bool con;
    uint32_t mchanged;
    /* 1.6a S3b (the fresh-eyes review's finding 1): the temporary copy's
     * top item (fa_u->tmp), its identity taken in the hold that made it
     * (ctop_on: made): fa_undo_rm_tmp deletes or keeps only that item,
     * never another program's put under the temporary name. mkept: old
     * copies a move kept (fa_move_kept), for fa_move_finish's wording. */
    struct undo_ident ctop;
    bool ctop_on;
    uint32_t mkept;
    /* 1.6a S3c: a cut's paste: its clipboard items skipped (bit i: path i;
     * FILES_CLIP_MAX <= 64, files_core.c), kept in the cut at its end
     * (files_clip_keep). test=move-hold: the first move's copy held after
     * its start (mheld) until the source's filesystem changes; once per
     * desktop start (mhold_used; the undo area is zeroed then). */
    uint64_t mskip;
    bool mheld, mhold_used;
};
#define FA_UNDO_ARENA ((uint32_t)(VM_UNDO_PAGES * VM_PAGE_SIZE - ((sizeof(struct fa_ustate) + 63u) & ~63u)))
struct fa_umem {
    struct fa_ustate st;
    uint8_t arena[FA_UNDO_ARENA] __attribute__((aligned(64)));
};
_Static_assert(sizeof(struct fa_umem) <= (uint64_t)VM_UNDO_PAGES * VM_PAGE_SIZE, "undo fits VM_UNDO_BASE's area");
_Static_assert(FA_UNDO_ARENA >= 56u * 1024u, "the undo arena keeps most of its 64 KiB");
#define fa_u (&((struct fa_umem *)(uintptr_t)VM_UNDO_BASE)->st)
#define fa_u_arena (((struct fa_umem *)(uintptr_t)VM_UNDO_BASE)->arena)
#define FA_UPAGES ((uint32_t)((sizeof(struct fa_umem) + VM_PAGE_SIZE - 1) / VM_PAGE_SIZE))

#define FA_PAGES  ((uint32_t)((sizeof(struct fa_mem) + VM_PAGE_SIZE - 1) / VM_PAGE_SIZE))
#define FA_VPAGES ((uint32_t)((sizeof(struct fa_vmem) + VM_PAGE_SIZE - 1) / VM_PAGE_SIZE))
#define FA_DPAGES ((uint32_t)((sizeof(struct fa_dmem) + VM_PAGE_SIZE - 1) / VM_PAGE_SIZE))
_Static_assert(sizeof(struct fa_mem) <= (uint64_t)VM_FILES_PAGES * VM_PAGE_SIZE, "Files fits VM_FILES_BASE's area");
_Static_assert(sizeof(struct fa_dmem) <= (uint64_t)VM_DESKF_PAGES * VM_PAGE_SIZE,
               "the desktop's icons fit VM_DESKF_BASE's area");
_Static_assert(FA_DESK_ITEMS * (FILES_NAME_MAX + 1u) <= FA_DESK_NAMES, "every Desktop name fits");
_Static_assert(sizeof(struct fa_vmem) <= (uint64_t)VM_VIEWER_PAGES * VM_PAGE_SIZE,
               "the Text Viewer fits VM_VIEWER_BASE's area");

static struct files_app_env fa_env;
static const struct ui_files_view fa_nomem = { .mode = UI_FILES_NOMEM };
static bool fa_opt_nomem, fa_opt_fill, fa_opt_movehold;
static bool fa_opt_deskfail;            /* 1.6a D1 (review F1): files_app.h */
static bool fa_opt_stophold, fa_stophold_said;      /* 1.6a S4c-2 (R2): files_app.h */
static bool fa_opt_savehold;            /* 1.6a S4c-2 (V3): files_app.h */
static struct fa_mem *fa_m;             /* 0 while closed (or without memory) */
static struct fa_vmem *fa_v;
static bool fa_nomem_view;              /* the window shows only the message */
static uint32_t fa_pages_mapped, fa_vpages_mapped;
/* The folder being read (files_app_poll): its next entry, the entries
 * seen, the holds. */
static bool fa_reading, fa_rename_after;
static bool fa_panel_after;             /* 1.5 stage 15b: the info panel of select_name when the reading ends */
static void fa_properties(uint32_t i);
static uint64_t fa_cookie;
static uint32_t fa_seen, fa_holds;
static bool fa_writable;                /* the folder shown may change */
static uint64_t fa_free_bytes;
/* The pointer: the part pressed (a button or a path part), the scroll bar
 * dragged, the tooltip's part and since when the pointer rests. */
static int32_t fa_press_path = -1;
static bool fa_sb_drag;
static enum ui_files_part fa_tip_part = UF_NONE;
static uint64_t fa_tip_since;
static int32_t fa_px = -1, fa_py = -1;
/* The Text Viewer's reading: its offset, holds, the file's size. */
static bool fa_vreading, fa_vsb_drag;
static uint64_t fa_voff, fa_vsize;
static uint32_t fa_vholds;
/* 1.5 stage 13: the action running (one step per pass), the question, the
 * Trash view's info files being read. */
enum fa_job { FA_JOB_NONE, FA_JOB_TRASH, FA_JOB_DELETE, FA_JOB_PASTE, FA_JOB_RESTORE, FA_JOB_EMPTY,
              FA_JOB_UNDO };            /* 1.6 stage 3: an undo or a redo (fa_u->redo) */
enum fa_step { FA_ST_ITEM, FA_ST_DIRS, FA_ST_SLOT, FA_ST_WRITE, FA_ST_MOVE, FA_ST_WALK, FA_ST_WALK2, FA_ST_RENAME, FA_ST_INFO, FA_ST_CHECK,
               FA_ST_PARENTS, FA_ST_RESTORE, FA_ST_UNINFO, FA_ST_ASKING, FA_ST_EFILES, FA_ST_EINFO,
               /* 1.6 stage 3: an undo's item: its Trash info file read, its copy back across
                * filesystems under the temporary name, the moved item deleted after it, the
                * temporary copy removed after a skip or a failure */
               FA_ST_UINFO, FA_ST_UCOPY, FA_ST_UDEL, FA_ST_UCLEAN,
               /* 1.6a S3b: a move across filesystems: its copy under a hidden temporary name in
                * the target folder, then its source deleted under a hidden name of its own */
               FA_ST_MCOPY, FA_ST_MDEL };
enum fa_ask { FA_ASK_NONE, FA_ASK_DELETE, FA_ASK_NOTRASH, FA_ASK_EMPTY, FA_ASK_EXISTS,
              FA_ASK_MESSAGE };         /* 1.6 stage 3: a message (OK alone), until OK, Enter or Esc */
static enum fa_job fa_job;
static enum fa_step fa_step;
static uint32_t fa_jnext, fa_jitem;     /* the next item to look at; the item being worked on */
static uint32_t fa_jtaken;              /* 1.6 stage 3: a paste's items skipped, their name taken meanwhile */
static uint32_t fa_jdone, fa_junknown, fa_jk, fa_jdirs_made;
static uint64_t fa_joff;
static bool fa_jmove, fa_jall, fa_jinfo_made, fa_keep_status;
static enum fa_ask fa_ask;
static enum ui_files_part fa_ask_press = UF_NONE;
static bool fa_tinfo_on;                /* the Trash view's info files are being read */
static uint32_t fa_tinfo;
static int32_t fa_menu_item = -1;       /* the folder item a menu's Paste goes into, or -1 */
/* 1.5 stage 14b (notes (14), (15)): This PC's cards; a left press in the
 * content that is not yet a drag or a band (a press on an item already
 * selected leaves the selection until the release); box selection (its
 * anchor and point in content pixels); drag and drop (what a release
 * would do, the badge's place); the time of the last automatic scroll and
 * of the readings' starts (the busy pointer); a drop runs the Paste job
 * over the selection (fa_jdrag). */
#define FA_BUSY_TICKS 20u               /* a reading shows the busy pointer after 200 ms */
#define FA_AUTO_TICKS 10u               /* the band or a drag scrolls a line every 100 ms at an edge */
static struct ui_files_card fa_cards[UI_FILES_CARDS];
static char fa_card_names[UI_FILES_CARDS][64];
static char fa_card_figs[UI_FILES_CARDS][FILES_USAGE_TEXT];
static const char *fa_card_open[UI_FILES_CARDS];
static uint32_t fa_ncards;
/* 1.5 stage 15c: the tree's names ("Memory", the disk's label): in Files' memory (struct fa_mem). */
#define fa_card_short (fa_m->card_short)
enum fa_press { FA_PRESS_NONE, FA_PRESS_ITEM, FA_PRESS_SPACE };
static enum fa_press fa_press;
static int32_t fa_press_x, fa_press_y, fa_press_i;
static int64_t fa_press_cy;
static uint8_t fa_press_mods;
static bool fa_press_defer;
static bool fa_band, fa_band_add;
static int32_t fa_band_ax, fa_band_bx;
static int64_t fa_band_ay, fa_band_by;
static bool fa_drag, fa_drag_ctrl, fa_jdrag;
static uint32_t fa_drag_n;
static enum files_drop fa_drop;
static enum files_drop_why fa_drop_why;
static enum files_drop_target fa_drop_kind;
static int32_t fa_drop_item = -1, fa_drop_place = -1;
static bool fa_drop_same, fa_drop_writable;
static struct rect fa_badge_r;
static char fa_badge_text[FILES_NAME_MAX + 1];
static int fa_badge_icon = UI_ICON_NONE;
static uint64_t fa_now, fa_auto_at, fa_read_t0, fa_vread_t0;

/* 1.5 stage 15b (D1): the memory mapped when the desktop started (fa_m and
 * fa_d point there for good; both 0 if it could not be mapped, and then
 * fa_nomem_why says why). The Files window is open when fa_env.files->open,
 * no longer when fa_m is set. */
static struct fa_dmem *fa_d;
static const char *fa_nomem_why;
/* 1.5 stage 15b (D2): the items an action takes and where they are: Files'
 * folder shown and its list items, or the desktop's (fa_jdesk); in the
 * Trash view (fa_jtrash) its items are the Trash's. */
static struct files_folder *fa_jf;
static struct ui_list_item *fa_ji;
static uint32_t fa_jn;
static const char *fa_jp = "";
static bool fa_jdesk, fa_jtrash;
/* 1.5 stage 15b (C7): the desktop's icons and their reading (one hold of
 * at most FA_HOLD_ENTRIES entries per pass, as Files'), whether the
 * Desktop folder exists and can change, whether the Trash holds anything,
 * a reading asked for (F5, Refresh, the desktop focused, an action's end),
 * the desktop's rename, its gestures (a press, a band; a drag is Files'
 * drag with fa_drag_desk), the menu's source and the desktop's dialog. */
static struct desk_icons fa_di;
static bool fa_dreading, fa_dwant, fa_dexists, fa_dwritable, fa_trash_full, fa_drenaming;
static uint64_t fa_dcookie;
static uint32_t fa_dseen, fa_dholds, fa_dreads;
static enum fa_press fa_dpress;
static int32_t fa_dpress_x, fa_dpress_y, fa_dpress_i;
static uint8_t fa_dpress_mods;
static bool fa_dpress_defer, fa_dband, fa_dband_add, fa_drag_desk;
static int32_t fa_dband_ax, fa_dband_ay, fa_dband_bx, fa_dband_by;
static uint8_t fa_dband_base[DESK_ICONS_MAX];
static struct ui_list_clicks fa_dclicks;
enum fa_msrc { FA_MSRC_FILES, FA_MSRC_DESKTOP,
               FA_MSRC_PC_CARD, FA_MSRC_PC_SPACE, FA_MSRC_LOC,     /* 1.5 stage 15c: This PC's, a location's */
               FA_MSRC_FIELD, FA_MSRC_DFIELD, FA_MSRC_VIEWER,      /* 1.5 stage 15d: the text menus' */
               FA_MSRC_MORE };                                     /* 1.6a R3: the header's "..." */
static enum fa_msrc fa_menu_src;
/* 1.5 stage 15c (note (17)): a This PC card's menu (its card); a location's
 * (a sidebar place or a path bar part: its view and path, the parent and
 * the name its Properties select); the This PC tree (unfolded, its rows:
 * every card, note (17)(b); folded at the start, kept to the power-off);
 * a card's info panel (its card, its values). */
static int32_t fa_msrc_card = -1;
static enum files_view fa_msrc_view;
#define fa_msrc_path (fa_m->msrc_path)  /* in Files' memory (struct fa_mem), as the four below */
#define fa_loc_parent (fa_m->loc_parent)
#define fa_loc_name (fa_m->loc_name)
static bool fa_tree_open;
static uint32_t fa_tree_n;
static int32_t fa_tree_card[UI_FILES_CARDS];
static int32_t fa_cp_card = -1;
#define fa_cp_vals (fa_m->cp_vals)
static bool fa_home_writable;           /* the desktop's (1.5 stage 15b), declared again here for the Trash place */
static int32_t fa_dmenu_icon = -1;      /* the icon a desktop menu was opened on, or -1 */
/* The desktop's dialog (D3; ui_deskdraw.h): a question of the actions
 * (Cancel and the action's label) or a message (OK), modal while open; a
 * left press held on a button (2: the close button; -1 none); its lines. */
enum fa_dlg { FA_DLG_NONE, FA_DLG_ASK, FA_DLG_MESSAGE };
static enum fa_dlg fa_dlg;
static struct ui_desk_dialog fa_dlgd;
static int fa_dlg_press = -1;
static char fa_dlg_l1[FILES_OPS_LINE_MAX], fa_dlg_l2[FILES_OPS_LINE_MAX];
static char fa_dlg_l3[FILES_OPS_LINE_MAX];  /* 1.5 stage 15e: a message's third line (empty: none) */
static uint32_t fa_dcur;                /* the folder shown (0 or 1) */

static const char *const fa_place_paths[7] = {
    FILES_HOME, FILES_HOME "/Desktop", FILES_HOME "/Documents", FILES_HOME "/Downloads", FILES_HOME "/Pictures",
    FILES_HOME "/Music", FILES_HOME "/Videos",
};

/* ---- small helpers ---- */

static uint32_t fa_len(const char *s)
{
    uint32_t n = 0;
    while (s[n])
        n++;
    return n;
}

static bool fa_same(const char *a, const char *b)
{
    while (*a && *a == *b) {
        a++;
        b++;
    }
    return *a == *b;
}

/* dst (size bytes) = src, cut to fit; false if cut. */
static bool fa_copy(char *dst, uint32_t size, const char *src)
{
    uint32_t i = 0;
    if (size == 0)
        return false;
    for (; src[i] && i + 1 < size; i++)
        dst[i] = src[i];
    dst[i] = '\0';
    return src[i] == '\0';
}

/* out = dir "/" name (dir "/" gives "/name"); false if over FILES_PATH_MAX. */
static bool fa_join(char *out, const char *dir, const char *name)
{
    uint32_t dl = fa_len(dir), nl = fa_len(name), k = 0;
    bool root = dl == 1 && dir[0] == '/';
    if ((uint64_t)dl + (root ? 0u : 1u) + nl > FILES_PATH_MAX)
        return false;
    for (uint32_t i = 0; i < dl; i++)
        out[k++] = dir[i];
    if (!root)
        out[k++] = '/';
    for (uint32_t i = 0; i < nl; i++)
        out[k++] = name[i];
    out[k] = '\0';
    return true;
}

static void fa_damage(struct ui_window *w)
{
    if (w && w->open && fa_env.damage)
        fa_env.damage(w->r);
}

/* ---- memory (the owner's rule) ---- */

/* `pages` frames mapped from base, each zeroed through its mapping; on a
 * failure every page mapped is given back (unmapped first). fail_last:
 * filesnomem. *tables: the page tables added. */
static bool fa_area(uint64_t base, uint32_t pages, bool fail_last, uint32_t *tables, const char **why)
{
    uint32_t before = paging_stats()->page_tables, i = 0;
    *why = 0;
    if (pmm_free_pages() < pages + FILES_APP_SPARE_PAGES) {
        *why = "too few free pages";
    } else {
        for (; i < pages; i++) {
            uint32_t frame = (fail_last && i + 1u == pages) ? 0u : memory_alloc_page();
            if (!frame) {
                *why = fail_last && i + 1u == pages ? "test option filesnomem" : "no free page";
                break;
            }
            if (paging_map(base + (uint64_t)i * VM_PAGE_SIZE, frame, PTE_WRITE | paging_nx_flag()) != VMM_OK) {
                memory_free_page(frame);
                *why = "a page could not be mapped";
                break;
            }
            uint64_t *p = (uint64_t *)(uintptr_t)(base + (uint64_t)i * VM_PAGE_SIZE);
            for (uint32_t k = 0; k < VM_PAGE_SIZE / 8u; k++)
                p[k] = 0;
        }
    }
    *tables = paging_stats()->page_tables - before;
    if (!*why)
        return true;
    for (uint32_t k = 0; k < i; k++) {
        uint64_t phys = 0;
        if (paging_unmap(base + (uint64_t)k * VM_PAGE_SIZE, &phys) == VMM_OK)
            memory_free_page((uint32_t)phys);
    }
    return false;
}

/* Every page unmapped (its TLB entry invalidated by paging_unmap) before
 * its frame is given back; the pages unmapped. */
static uint32_t fa_unarea(uint64_t base, uint32_t pages)
{
    uint32_t n = 0;
    for (uint32_t k = 0; k < pages; k++) {
        uint64_t phys = 0;
        if (paging_unmap(base + (uint64_t)k * VM_PAGE_SIZE, &phys) == VMM_OK) {
            memory_free_page((uint32_t)phys);
            n++;
        }
    }
    return n;
}

/* ---- file calls (each one hold of the VFS lock) ---- */

/* The node at path (followed into a mount), or an error; the lock held. */
static int fa_lookup_locked(const char *path, struct vnode **out)
{
    struct vfs *v = vfs_root();
    struct vnode *n = 0;
    int r = vfs_lookup(v, v->root, path, &n);
    if (r == 0)
        *out = vfs_enter(v, n);
    return r;
}

/* files_exists_fn: path is a folder (a link is not one). */
static bool fa_is_folder(void *ctx, const char *path)
{
    (void)ctx;
    struct vnode *n = 0;
    fd_vfs_acquire();
    bool ok = fa_lookup_locked(path, &n) == 0 && n->type == VNODE_DIR;
    fd_vfs_release();
    return ok;
}

/* ui_name_exists_fn: the name is taken in the folder shown. */
static bool fa_name_taken(void *ctx, const char *name)
{
    (void)ctx;
    if (!fa_m || !fa_join(fa_m->scratch2, fa_m->path, name))
        return false;
    struct vnode *n = 0;
    fd_vfs_acquire();
    bool taken = fa_lookup_locked(fa_m->scratch2, &n) == 0;
    fd_vfs_release();
    return taken;
}

/* 1.6a S4c-2 (F3, R2): while files_app_end stops the action and makes the
 * last saves before the power-off or the restart: the timer tick after
 * which nothing more is removed, written or renamed (first the stop's,
 * then the saves'); 0: no end coming. fa_end_why: the end's reason;
 * fa_flushing: the last saves are being made. */
static uint64_t fa_end_at;
static const char *fa_end_why;
static bool fa_flushing;

static bool fa_late(void)
{
    return fa_end_at && timer_ticks() >= fa_end_at;
}

/* 1.6a S4c-2 (R1): path is a file some program has open (the lock held;
 * vfs_core.h's opens: nothing of the desktop's holds one). */
static bool fa_open_locked(const char *path)
{
    struct vnode *n = 0;
    return fa_lookup_locked(path, &n) == 0 && n->type == VNODE_FILE && !vnode_is_link(n) && n->opens != 0;
}

static bool fa_is_open(const char *path)
{
    fd_vfs_acquire();
    bool open = fa_open_locked(path);
    fd_vfs_release();
    return open;
}

/* No error of a file call: a program has the file open, the save waits. */
#define FA_HELD (-1000)

static int fa_create(const char *path, bool folder)
{
    uint32_t tries = 0;
    int r;
    do {
        fd_vfs_acquire();
        struct vfs *v = vfs_root();
        r = vfs_create(v, v->root, path, folder ? VNODE_DIR : VNODE_FILE, folder ? 0755u : 0644u, 0);
        fd_vfs_release();
    } while (ext2_disk_retry_by(&r, &tries, fa_end_at));
    return r;
}

static int fa_rename(const char *from, const char *to)
{
    uint32_t tries = 0;
    int r;
    do {
        fd_vfs_acquire();
        struct vfs *v = vfs_root();
        r = vfs_rename(v, v->root, from, v->root, to);
        fd_vfs_release();
    } while (ext2_disk_retry_by(&r, &tries, fa_end_at));
    return r;
}

/* ---- 1.5 stage 13: the file calls of the actions (struct files_fs and
 * the Trash's lstat; each call one hold, a change tried again after a save,
 * ext2_disk_retry) ---- */

/* The kind of path itself (a link is a link, never its target); the lock held. */
static enum files_kind fa_kind_locked(const char *path)
{
    struct vnode *n = 0;
    int r = fa_lookup_locked(path, &n);
    if (r == -FS_ENOENT)
        return FILES_K_NONE;
    if (r < 0)
        return FILES_K_ERROR;
    return vnode_is_link(n) ? FILES_K_LINK : n->type == VNODE_DIR ? FILES_K_DIR : FILES_K_FILE;
}

static enum files_kind fa_fs_lstat(void *ctx, const char *path)
{
    (void)ctx;
    fd_vfs_acquire();
    enum files_kind k = fa_kind_locked(path);
    fd_vfs_release();
    return k;
}

static enum trash_kind fa_trash_lstat(void *ctx, const char *path)
{
    switch (fa_fs_lstat(ctx, path)) {
    case FILES_K_NONE:
        return TRASH_K_NONE;
    case FILES_K_DIR:
        return TRASH_K_DIR;
    case FILES_K_FILE:
        return TRASH_K_FILE;
    case FILES_K_LINK:
        return TRASH_K_LINK;
    default:
        return TRASH_K_ERROR;
    }
}

/* The next entry of folder path from *cookie (never "." or ".."). */
static int fa_fs_read_dir(void *ctx, const char *path, uint64_t *cookie, char *name)
{
    (void)ctx;
    struct vfs *v = vfs_root();
    struct vnode *dir = 0;
    int out = 0;
    fd_vfs_acquire();
    int r = fa_lookup_locked(path, &dir);
    if (r == 0 && dir->type != VNODE_DIR)
        r = -FS_ENOTDIR;
    if (r < 0) {
        out = r;
    } else {
        struct vnode *e = vfs_entry_from(v, dir, *cookie);
        while (e) {
            size_t len = 0;
            const char *nm = vfs_entry_name(v, e, &len);
            *cookie = vfs_entry_pos(v, e) + 1;
            bool dots = (len == 1 && nm[0] == '.') || (len == 2 && nm[0] == '.' && nm[1] == '.');
            if (!dots && len >= 1 && len <= FILES_NAME_MAX) {
                for (size_t i = 0; i < len; i++)
                    name[i] = nm[i];
                name[len] = '\0';
                out = 1;
                break;
            }
            e = vfs_entry_next(v, dir, e);
        }
        if (!e) {
            int err = vfs_lookup_error(v, dir);
            out = err ? err : 0;
        }
    }
    fd_vfs_release();
    return out;
}

/* 1.6a S3, F1 and F2 (the owner's decisions of 2026-12-17): while an
 * undo's copy back is made (counting) or a copy of the undo's own is
 * deleted (refusing: fa_u->gstrict), each change the walk makes on that
 * filesystem (fa_u->gfs), in the hold that makes it, first compares the
 * filesystem's change count with the one the walk's own last change left
 * (fa_u->gexp): another program's change in between is seen (gforeign)
 * and, when refusing, the change is not made (-FS_EBUSY: the walk stops);
 * then takes the count its own change leaves, so the undo's own changes
 * never count as another's. The lock held; no guard: always true. */
static bool fa_ug_may_locked(void)
{
    if (!fa_m || !fa_u->gon)
        return true;
    if (vfs_changes(vfs_root(), fa_u->gfs) != fa_u->gexp) {
        fa_u->gforeign = true;
        if (fa_u->gstrict)
            return false;
    }
    return true;
}

static void fa_ug_did_locked(void)
{
    if (fa_m && fa_u->gon)
        fa_u->gexp = vfs_changes(vfs_root(), fa_u->gfs);
}

/* The guard on filesystem fs_id from its count now (the lock held). */
static void fa_ug_on_locked(uint16_t fs_id, bool strict)
{
    fa_u->gon = true;
    fa_u->gstrict = strict;
    fa_u->gforeign = false;
    fa_u->gfs = fs_id;
    fa_u->gexp = vfs_changes(vfs_root(), fs_id);
}

static void fa_ident_locked(const char *path, struct undo_ident *out);

/* The walks' mkdir and a copied file's making (fa_create), guarded; made:
 * if not null, what was made, its identity taken in the same hold (F3). */
static int fa_ug_create(const char *path, bool folder, struct undo_ident *made)
{
    uint32_t tries = 0;
    int r;
    do {
        fd_vfs_acquire();
        struct vfs *v = vfs_root();
        if (!fa_ug_may_locked()) {
            r = -FS_EBUSY;
        } else {
            r = vfs_create(v, v->root, path, folder ? VNODE_DIR : VNODE_FILE, folder ? 0755u : 0644u, 0);
            if (r == 0 && made)
                fa_ident_locked(path, made);
            if (r == 0 && fa_m && fa_same(path, fa_u->tmp)) {
                fa_ident_locked(path, &fa_u->ctop);     /* the temporary copy's top (finding 1) */
                fa_u->ctop_on = true;
            }
            fa_ug_did_locked();
        }
        fd_vfs_release();
    } while (ext2_disk_retry(&r, &tries));
    return r;
}

static int fa_fs_mkdir(void *ctx, const char *path)
{
    (void)ctx;
    return fa_ug_create(path, true, 0);
}

/* 1.6a S3b, F3 (S3's fresh-eyes review; from 1.5): the path is the file a
 * copy is making: the walk's own buffer (walk.dst: its partial copy
 * removed by the walk, by copy_chunk at its first chunk, or by
 * fa_job_clean). Such a removal is made only if the file there is still
 * the one the copy made (fa_u->cfile, in the same hold): never a file
 * another program put under that name meanwhile. */
static bool fa_is_copy_file(const char *path)
{
    return fa_m && path == fa_m->walk.dst;
}

static void fa_left_note(const char *path, int r, const char *what);    /* below */

/* 1.6a S5-1 (B2): a half-made copy that can't be removed is logged and
 * remembered here, for every caller: the walk and copy_chunk ignore the
 * result. */
static int fa_fs_unlink(void *ctx, const char *path)
{
    (void)ctx;
    bool copy = fa_is_copy_file(path), other = false;
    uint32_t tries = 0;
    int r;
    do {
        fd_vfs_acquire();
        struct vfs *v = vfs_root();
        struct undo_ident at;
        if (copy)
            fa_ident_locked(path, &at);
        other = copy && (!fa_u->con || !undo_same(&at, &fa_u->cfile));
        if (other) {
            r = -FS_EBUSY;              /* not the copy's own file: left as it is */
        } else if (!fa_ug_may_locked()) {
            r = -FS_EBUSY;
        } else {
            r = vfs_unlink(v, v->root, path);
            fa_ug_did_locked();
        }
        fd_vfs_release();
    } while (ext2_disk_retry_by(&r, &tries, fa_end_at));
    if (copy) {
        if (other && fa_u->con)
            klogf("Files: the partial copy %s is not removed: another program put a file under its name\n", path);
        if (!other && r < 0 && r != -FS_ENOENT)
            fa_left_note(path, r, "partial copy");
        fa_u->con = false;
    }
    return r;
}

static int fa_fs_rmdir(void *ctx, const char *path)
{
    (void)ctx;
    uint32_t tries = 0;
    int r;
    do {
        fd_vfs_acquire();
        struct vfs *v = vfs_root();
        if (!fa_ug_may_locked()) {
            r = -FS_EBUSY;
        } else {
            r = vfs_rmdir(v, v->root, path);
            fa_ug_did_locked();
        }
        fd_vfs_release();
    } while (ext2_disk_retry_by(&r, &tries, fa_end_at));
    return r;
}

/* One chunk of file src at offset into dst (made, empty and exclusively,
 * at offset 0): the bytes copied, 0 at src's end, or an error. A short
 * write is not an error: its count is returned and the walk asks for the
 * rest at the next offset; a write that moves nothing is a full disk
 * (-FS_ENOSPC, as ext2_disk_retry's last answer), every other failure
 * keeps its own error (1.5 stage 13, the owner's rule after run
 * 44874459260). */
static int64_t fa_fs_copy_chunk(void *ctx, const char *src, const char *dst, uint64_t offset)
{
    (void)ctx;
    if (!fa_m)
        return -FS_EINVAL;
    if (offset == 0) {
        fa_u->con = false;
        int c = fa_ug_create(dst, false, &fa_u->cfile);
        if (c < 0)
            return c;
        fa_u->con = true;               /* F3: the file this copy made */
    }
    uint32_t tries = 0;
    int r;
    int64_t got = 0;
    do {
        struct vfs *v = vfs_root();
        struct vnode *s = 0, *d = 0;
        struct undo_ident at;
        fd_vfs_acquire();
        r = fa_lookup_locked(src, &s);
        if (r == 0 && (s->type != VNODE_FILE || vnode_is_link(s)))
            r = -FS_EINVAL;             /* never a folder, never a link (rule SL) */
        if (r == 0)
            r = fa_lookup_locked(dst, &d);
        if (r == 0 && (d->type != VNODE_FILE || vnode_is_link(d)))
            r = -FS_EINVAL;
        /* 1.6a S3b, F3: written only into the file this copy made (another
         * program may have put its own file under the name since the last
         * chunk: it is never written into; the copy stops). */
        if (r == 0) {
            fa_ident_locked(dst, &at);
            if (!fa_u->con || !undo_same(&at, &fa_u->cfile))
                r = -FS_EBUSY;
        }
        if (r == 0 && !fa_ug_may_locked())
            r = -FS_EBUSY;              /* never while counting (F2: only seen) */
        if (r == 0) {
            got = vfs_read(v, s, offset, fa_m->chunk, FA_CHUNK);
            if (got < 0) {
                r = (int)got;
            } else if (got > 0) {
                int64_t put = vfs_write(v, d, offset, fa_m->chunk, (uint64_t)got);
                if (put < 0)
                    r = (int)put;
                else if (put == 0)
                    r = -FS_ENOSPC;     /* no progress: full */
                else if (put > got)
                    r = -FS_EIO;
                else
                    got = put;          /* a short write: the rest from offset + put */
            }
            fa_ug_did_locked();
        }
        fd_vfs_release();
    } while (ext2_disk_retry(&r, &tries));
    /* 1.5 stage 17 (note (20)), a log line only: a file's first chunk
     * copied proves the copy runs (part 6's boot O waits on it). */
    if (offset == 0 && r >= 0 && got > 0 && fa_env.logging)
        kserialf("files: copy started %s\n", dst);
    /* 1.6 stage 3 (files_core.h's copy_chunk): the file this call made
     * removed again when its first chunk fails (the walk removes only a
     * file whose first chunk was copied; an existing name returned
     * -FS_EEXIST above and is never removed). */
    if (offset == 0 && r < 0)
        fa_fs_unlink(0, dst);           /* F3: only the file it made (fa_is_copy_file) */
    return r < 0 ? r : got;
}

/* 1.6 stage 3: path itself (a link never followed): its identity for
 * undo (undo_core.h), the lock held; the inode's generation on ext2 (its
 * node's mount has ext2's operations), 0 on the RAM filesystem. */
static void fa_ident_locked(const char *path, struct undo_ident *out)
{
    out->ino = out->size = 0;
    out->mtime = 0;
    out->gen = 0;
    out->fs_id = 0;
    out->kind = FILES_K_NONE;
    out->pad = 0;
    struct vnode *n = 0;
    int r = fa_lookup_locked(path, &n);
    if (r < 0) {
        out->kind = r == -FS_ENOENT ? FILES_K_NONE : FILES_K_ERROR;
        return;
    }
    out->kind = vnode_is_link(n) ? FILES_K_LINK : n->type == VNODE_DIR ? FILES_K_DIR : FILES_K_FILE;
    out->ino = n->ino;
    out->size = n->size;
    out->mtime = n->mtime;
    out->fs_id = n->fs_id;
    const struct mount *m = mount_of(&vfs_root()->mounts, n);
    out->gen = m && m->ops == &ext2_vfs_ops ? ext2_vfs_generation(n) : 0u;
}

/* files_fs's ident (1.6 stage 3): one hold. */
static void fa_fs_ident(void *ctx, const char *path, struct undo_ident *out)
{
    (void)ctx;
    fd_vfs_acquire();
    fa_ident_locked(path, out);
    fd_vfs_release();
}

/* 1.6a S4c-2 (R5): a file a save writes before it replaces the real one
 * (".new") made, with its identity (*made) taken in the same hold. */
static int fa_new_make(const char *path, struct undo_ident *made)
{
    uint32_t tries = 0;
    int r;
    do {
        fd_vfs_acquire();
        struct vfs *v = vfs_root();
        r = vfs_create(v, v->root, path, VNODE_FILE, 0644u, 0);
        if (r == 0)
            fa_ident_locked(path, made);
        fd_vfs_release();
    } while (ext2_disk_retry_by(&r, &tries, fa_end_at));
    return r;
}

static const char *fa_reason(int r, char *buf, uint32_t size);      /* below */

/* One left by a save cut short removed before the next is made; V6: never
 * while a program has it open: FA_HELD. 0 (none is there now), or the error. */
static int fa_new_clear(const char *path)
{
    uint32_t tries = 0;
    int r;
    do {
        fd_vfs_acquire();
        struct vfs *v = vfs_root();
        r = fa_open_locked(path) ? FA_HELD : vfs_unlink(v, v->root, path);
        fd_vfs_release();
    } while (ext2_disk_retry_by(&r, &tries, fa_end_at));
    return r == -FS_ENOENT ? 0 : r;
}

/* R5: that file removed after a failure: only the one this save made
 * (its kind FILES_K_NONE: none was), never another put there meanwhile;
 * one that can't be removed is logged (V6). */
static void fa_new_drop(const char *path, const struct undo_ident *made)
{
    char rb[24];
    uint32_t tries = 0;
    int r;
    if (made->kind == FILES_K_NONE)
        return;
    do {
        struct undo_ident at;
        fd_vfs_acquire();
        struct vfs *v = vfs_root();
        fa_ident_locked(path, &at);
        r = undo_same(&at, made) ? vfs_unlink(v, v->root, path) : 0;
        fd_vfs_release();
    } while (ext2_disk_retry_by(&r, &tries, fa_end_at));
    if (r < 0)
        klogf("Files: the file %s of a save could not be removed (%s): left as it is\n", path,
              fa_reason(r, rb, sizeof(rb)));
}

/* 1.6a S4c-2 (V2): a file as it was judged: its identity (kind
 * FILES_K_NONE: none there) and the checksum (FNV-1a) of its first n bytes,
 * the ones read: a file rewritten as long in the same second has the same
 * identity (its time is in whole seconds). */
#define FA_SUM_START 2166136261u
#define FA_SUM(s, b) (((s) ^ (b)) * 16777619u)
struct fa_judged {
    struct undo_ident id;
    uint32_t sum, n;
};

/* The first was->n bytes of the file at path are the ones of the checksum
 * (the lock held): 0, -FS_EBUSY (others), or the reading's error. */
static int fa_sum_locked(const char *path, const struct fa_judged *was)
{
    uint8_t part[256];
    struct vnode *vn = 0;
    uint32_t sum = FA_SUM_START, off = 0;
    int r = fa_lookup_locked(path, &vn);
    while (r == 0 && off < was->n) {
        uint32_t want = was->n - off < sizeof(part) ? was->n - off : (uint32_t)sizeof(part);
        int64_t got = vfs_read(vfs_root(), vn, off, part, want);
        if (got <= 0)
            return got < 0 ? (int)got : -FS_EIO;
        for (int64_t i = 0; i < got; i++)
            sum = FA_SUM(sum, part[i]);
        off += (uint32_t)got;
    }
    return r < 0 ? r : sum == was->sum ? 0 : -FS_EBUSY;
}

/* The file at path is still the one judged (the lock held): 0, -FS_EBUSY
 * (changed), or the reading's error. */
static int fa_judged_locked(const char *path, const struct fa_judged *was)
{
    struct undo_ident at;
    fa_ident_locked(path, &at);
    if (was->id.kind == FILES_K_NONE)
        return at.kind == FILES_K_NONE ? 0 : -FS_EBUSY;
    return undo_same_exact(&at, &was->id) ? fa_sum_locked(path, was) : -FS_EBUSY;
}

/* fa_replace: the name `to` is taken (1.6a S5-1, R-28). */
#define FA_TAKEN (-1001)

/* 1.6a S4c-2 (F2): from (mine: the file this save wrote, its identity and
 * all its bytes' checksum) renamed over to only if the file judged (path
 * judged: to itself, or the damaged file a copy is made of) is still `was`,
 * its bytes too (V2: fa_judged_locked), and no program has it open (R1),
 * looked at in the same hold of the lock, so that no other program's
 * change comes between; now: to's identity then. 1.6a S5-1: in that hold
 * too, no program has from open and its bytes are the ones this save wrote
 * (B3); and a damaged file's copy (to is not the file judged) never
 * replaces anything (R-28). 0; FA_HELD: open; FA_TAKEN: something is at
 * to; -FS_EBUSY: changed (from's bytes too: written again by the next try);
 * -FS_EEXIST: from is another program's file; -FS_EAGAIN: no time left
 * (nothing done in these); or the reading's or the rename's error. */
static int fa_replace(const char *from, const struct fa_judged *mine, const char *to, const char *judged,
                      const struct fa_judged *was, struct undo_ident *now)
{
    bool copy = !fa_same(judged, to);
    uint32_t tries = 0;
    int r;
    do {
        struct undo_ident at, there;
        fd_vfs_acquire();
        fa_ident_locked(from, &at);
        fa_ident_locked(to, &there);
        if (fa_late()) {
            r = -FS_EAGAIN;
        } else if (fa_open_locked(judged)) {
            r = FA_HELD;
        } else if ((r = fa_judged_locked(judged, was)) != 0) {
            /* changed, or not read: nothing renamed */
        } else if (!undo_same(&at, &mine->id)) {
            r = -FS_EEXIST;
        } else if (fa_open_locked(from)) {
            r = FA_HELD;
        } else if ((r = at.size == mine->n ? fa_sum_locked(from, mine) : -FS_EBUSY) != 0) {
            /* not the bytes this save wrote, or not read: nothing renamed */
        } else if (copy && there.kind != FILES_K_NONE) {
            r = FA_TAKEN;
        } else {
            struct vfs *v = vfs_root();
            r = vfs_rename(v, v->root, from, v->root, to);
            if (r == 0)
                fa_ident_locked(to, now);
        }
        fd_vfs_release();
    } while (ext2_disk_retry_by(&r, &tries, fa_end_at));
    return r;
}

/* 1.6a S3 (the owner's must-fix, 2026-12-14): filesystem fs_id's change
 * count (vfs_core.h): unchanged means nothing on it was created, removed,
 * renamed or written meanwhile, even within the same second. */
static uint64_t fa_fs_changes(uint16_t fs_id)
{
    fd_vfs_acquire();
    uint64_t c = vfs_changes(vfs_root(), fs_id);
    fd_vfs_release();
    return c;
}

static const struct files_fs fa_fs = {
    0, fa_fs_lstat, fa_fs_read_dir, fa_fs_mkdir, fa_fs_unlink, fa_fs_rmdir, fa_fs_copy_chunk,
    fa_fs_ident,                        /* 1.6 stage 3 */
};

/* files_exists_fn for files_unique_name: the name is taken (any kind). */
static bool fa_exists(void *ctx, const char *path)
{
    return fa_fs_lstat(ctx, path) != FILES_K_NONE;
}

/* ---- 1.6 stage 3: recording for undo (undo_core.h; one history, fa_u) ---- */

/* An action's short name on the serial line (desktoplog): one word. */
static const char *fa_undo_token(uint8_t a)
{
    static const char *const t[7] = { "none", "move", "rename", "newfolder", "newfile", "trash", "place" };
    return t[a <= UNDO_A_PLACE ? a : 0];
}

/* A record's path or name (len bytes, not NUL-terminated) into out
 * (FILES_PATH_MAX + 1 bytes), NUL-terminated. */
static void fa_undo_path(char *out, const char *p, uint32_t len)
{
    uint32_t i = 0;
    for (; i < len && i < FILES_PATH_MAX; i++)
        out[i] = p[i];
    out[i] = '\0';
}

/* L4: the oldest actions dropped to make room. */
static void fa_undo_dropped(const struct undo_dropped *d)
{
    for (uint32_t i = 0; i < d->count; i++)
        klogf("Files: undo: history full: the oldest action dropped (%s of %u items)\n",
              undo_action_name((enum undo_action)d->action), (uint32_t)d->n);
}

/* A record of action a from folder src to folder dst begins (each
 * folder's identity now); nothing without the undo area. */
static void fa_undo_begin(enum undo_action a, const char *src, const char *dst)
{
    if (!fa_m)
        return;
    struct undo_ident si, di;
    struct undo_dropped d = { 0, 0, 0 };
    fa_fs_ident(0, src, &si);
    fa_fs_ident(0, dst, &di);
    fa_u->rec_action = (uint8_t)a;
    undo_begin(&fa_u->hist, a, src, fa_len(src), &si, dst, fa_len(dst), &di, &d);
    fa_undo_dropped(&d);
}

/* One item of the record being built: its names before and after, its
 * identity where it is now (path `at`). */
static void fa_undo_add(const char *before, const char *after, const char *at)
{
    if (!fa_m || !fa_u->hist.building)
        return;
    struct undo_ident id;
    struct undo_dropped d = { 0, 0, 0 };
    fa_fs_ident(0, at, &id);
    (void)undo_add(&fa_u->hist, before, fa_len(before), after, fa_len(after), &id, &d);
    fa_undo_dropped(&d);
}

/* The record being built ends (an action's end, also a partial one, or a
 * stop): L1, L5, L7; UNDO_C_TOO_LARGE asks the caller for W7. Nothing
 * being built: UNDO_C_EMPTY. */
#define FA_MSG_TOO_LARGE "Done. This action can't be undone: too many items to remember."
static enum undo_commit fa_undo_commit(void)
{
    if (!fa_m || !fa_u->hist.building)
        return UNDO_C_EMPTY;
    uint32_t cleared = 0, bytes = 0, n = fa_u->hist.b_items;
    struct undo_dropped d = { 0, 0, 0 };
    enum undo_commit c = undo_commit(&fa_u->hist, &cleared, &bytes, &d);
    fa_undo_dropped(&d);
    const char *an = undo_action_name((enum undo_action)fa_u->rec_action);
    if (c == UNDO_C_RECORDED) {
        const struct undo_rec *r = undo_rec_at(&fa_u->hist, undo_top(&fa_u->hist, UNDO_L_UNDO));
        if (r) {
            bool one = r->action != UNDO_A_MOVE && r->action != UNDO_A_TRASH;
            fa_undo_path(fa_u->tmp, undo_rec_src(r), r->src_len);
            fa_undo_path(fa_m->scratch2, undo_rec_dst(r), r->dst_len);
            klogf("Files: undo: recorded %s of %u items %s %s%s%s (%u in the history, %u bytes)\n", an, (uint32_t)r->n,
                  one ? "in" : "from", fa_u->tmp, one ? "" : " to ", one ? "" : fa_m->scratch2,
                  undo_count(&fa_u->hist, UNDO_L_UNDO), bytes);
            if (fa_env.logging)
                kserialf("files: undo recorded %s n=%u\n", fa_undo_token(r->action), (uint32_t)r->n);
        }
    } else if (c == UNDO_C_TOO_LARGE) {
        klogf("Files: undo: not recorded: %s of %u items is too large (%u bytes)\n", an, n, bytes);
        if (fa_env.logging)
            kserialf("files: undo too large %s n=%u\n", fa_undo_token(fa_u->rec_action), n);
    }
    if (cleared)
        klogf("Files: redo: %u actions to redo cleared by a new action\n", cleared);
    return c;
}

/* A one-item action (a rename, a new item; not jobs, P12) recorded at
 * once: in folder dir, the item's name before ("" for a new item) and
 * after. Never while an action's record is being built (the one action
 * at a time rule keeps them apart; if it ever did not, this one is not
 * recorded and the action's record is kept). Too large: W7 in Files'
 * status line or the desktop's dialog (desk). */
static void fa_dlg_message(const char *text);
static void fa_status(const char *text, bool error);
static void fa_undo_record1(enum undo_action a, const char *dir, const char *before, const char *after, bool desk)
{
    if (!fa_m || fa_u->hist.building)
        return;
    if (!fa_join(fa_m->scratch, dir, after))
        return;
    fa_undo_begin(a, dir, dir);
    fa_undo_add(before, after, fa_m->scratch);
    if (fa_undo_commit() == UNDO_C_TOO_LARGE) {
        if (desk)
            fa_dlg_message(FA_MSG_TOO_LARGE);
        else
            fa_status(FA_MSG_TOO_LARGE, false);
    }
}

/* 1.6 stage 3: the newest undo and redo actions (0 for an empty list), for
 * the Undo and Redo rows (ui_menus.h's undo_acts; desktop.c connects it). */
void files_app_undo_acts(uint8_t *undo, uint8_t *redo)
{
    *undo = *redo = 0;
    if (!fa_m)
        return;
    const struct undo_rec *u = undo_rec_at(&fa_u->hist, undo_top(&fa_u->hist, UNDO_L_UNDO));
    const struct undo_rec *r = undo_rec_at(&fa_u->hist, undo_top(&fa_u->hist, UNDO_L_REDO));
    *undo = u ? u->action : 0;
    *redo = r ? r->action : 0;
}

/* ---- 1.5 stage 15d: the protected folders (files_core.h's rule) and the
 * text clipboard (files_app.h) ---- */

/* files_mount_fn: path is "/" or a mount point. */
static bool fa_is_mount(void *ctx, const char *path)
{
    (void)ctx;
    fd_vfs_acquire();
    bool m = vfs_is_mount_path(vfs_root(), path);
    fd_vfs_release();
    return m;
}

/* dir/name is a protected folder (its path in fa_m->ppath). */
static bool fa_protected_in(const char *dir, const char *name)
{
    if (!fa_m || !fa_join(fa_m->ppath, dir, name))
        return false;
    return files_protected(fa_m->ppath, fa_len(fa_m->ppath), fa_is_mount, 0);
}

/* The message for refusing action a on the protected item `name`, in
 * Files' status line or the desktop's dialog (desk). */
static void fa_status(const char *text, bool error);
static void fa_dlg_message(const char *text);   /* 1.5 stage 15b: the desktop's dialog, below */
/* 1.5 stage 15e: the M panel's pins, at the end */
static void fa_pin_bits(bool desk, uint16_t *greyed, uint16_t *alt);
static void fa_pin_do(bool unpin, bool desk);
static void fa_pins_load(void);
static void fa_pins_read(struct pins *pp, const char *file, const char *who, const char *alone);
static void fa_tpin_bits(bool desk, uint16_t *greyed, uint16_t *alt);     /* 1.5 stage 15f */
static void fa_tpin_do(bool unpin, bool desk);
static void fa_protected_say(const char *name, enum files_prot_act a, bool desk)
{
    char msg[FILES_OPS_LINE_MAX];
    files_protected_msg(msg, sizeof(msg), name, fa_len(name), a);
    klogf("Files: %s\n", msg);
    if (desk)
        fa_dlg_message(msg);
    else
        fa_status(msg, true);
}

struct ui_textclip *files_app_textclip(void)
{
    return fa_m ? &fa_m->textclip : 0;
}

struct files_app_csel *files_app_console_sel(void)
{
    return fa_m ? &fa_m->csel : 0;
}

bool files_app_text_copied(const char *text, uint32_t n, const char *from)
{
    if (!fa_m) {
        klogf("Desktop: no text clipboard (no memory for Files): nothing copied (%s)\n", from);
        return false;
    }
    if (!ui_textclip_set(&fa_m->textclip, text, n)) {
        klogf("Desktop: text not copied: %u bytes, more than 4 KiB (%s): the text clipboard unchanged\n", n, from);
        return false;
    }
    klogf("Desktop: text copied: %u bytes (%s)\n", n, from);
    return true;
}

uint32_t files_app_text_line(char *out, uint32_t max)
{
    return fa_m ? ui_textclip_first_line(fa_m->textclip.buf, fa_m->textclip.len, out, max) : 0u;
}

/* Renames from to `to` only if `to` is free, both in one hold (nothing can
 * take the name between): -FS_EEXIST if it is taken. */
static int fa_rename_free(const char *from, const char *to)
{
    uint32_t tries = 0;
    int r;
    do {
        fd_vfs_acquire();
        struct vfs *v = vfs_root();
        struct vnode *n = 0;
        r = fa_lookup_locked(to, &n);
        if (r == 0)
            r = -FS_EEXIST;
        else if (r == -FS_ENOENT)
            r = vfs_rename(v, v->root, from, v->root, to);
        fd_vfs_release();
    } while (ext2_disk_retry_by(&r, &tries, fa_end_at));
    return r;
}

/* 1.6a S3b (finding 1): fa_rename_free, and only if from is still the item
 * want names (undo_same, in the same hold; want null: any). */
static int fa_rename_free_same(const char *from, const char *to, const struct undo_ident *want)
{
    uint32_t tries = 0;
    int r;
    do {
        fd_vfs_acquire();
        struct vfs *v = vfs_root();
        struct vnode *n = 0;
        struct undo_ident at;
        fa_ident_locked(from, &at);
        if (want && !undo_same(&at, want)) {
            r = -FS_EBUSY;              /* not the item it was: left as it is */
        } else {
            r = fa_lookup_locked(to, &n);
            if (r == 0)
                r = -FS_EEXIST;
            else if (r == -FS_ENOENT)
                r = vfs_rename(v, v->root, from, v->root, to);
        }
        fd_vfs_release();
    } while (ext2_disk_retry_by(&r, &tries, fa_end_at));
    return r;
}

/* The filesystem numbers of a and b's folders are the same (both found). */
static bool fa_same_fs(const char *a, const char *b)
{
    struct vnode *x = 0, *y = 0;
    fd_vfs_acquire();
    bool same = fa_lookup_locked(a, &x) == 0 && fa_lookup_locked(b, &y) == 0 && x->fs_id == y->fs_id;
    fd_vfs_release();
    return same;
}

/* 1.6a R3: the mount point of the folder whose free space fa_free_locked
 * measured last (the status line's "free on <mount>"). */
static const char *fa_free_mount = "/";

/* The free bytes where path lies (the lock held): the disk's under /home in
 * Disk mode, else the RAM filesystem's budget. */
static uint64_t fa_free_locked(const char *path)
{
    bool home = path[0] == '/' && path[1] == 'h' && path[2] == 'o' && path[3] == 'm' && path[4] == 'e' &&
                (path[5] == '\0' || path[5] == '/');
    fa_free_mount = home && ext2_disk_mounted() ? "/home" : "/";
    if (home && ext2_disk_mounted()) {
        struct ext2_disk_dfinfo f;
        if (ext2_disk_df(&f))
            return f.blocks_free * f.block_size;
        return 0;
    }
    const struct ramfs *fs = vfs_ramfs();
    uint32_t left = fs->budget_pages > fs->data_pages ? fs->budget_pages - fs->data_pages : 0;
    return (uint64_t)left * VM_PAGE_SIZE;
}

/* ---- the view ---- */

/* 1.5 stage 15b: the folder an error message is about, for its "the disk
 * is full" or "no room left in memory" (Q6): Files' folder shown, as
 * before; for an action of the desktop's, or a paste or drop into the
 * Desktop folder, the folder it writes into. */
static bool fa_jdesk_dst;
static const char *fa_where(void)
{
    if (fa_job == FA_JOB_PASTE && (fa_jdesk || fa_jdesk_dst))
        return fa_m->jdir;
    return fa_jdesk ? FA_DESKTOP : fa_m->path;
}

static void fa_status(const char *text, bool error)
{
    if (!fa_m)
        return;
    fa_copy(fa_m->status, FA_STATUS_MAX, text);
    fa_m->view.status_error = error;
}

/* The message for a failed call ("<what> '<name>': <reason>."), or the
 * plan's own text for ENOMEM and ENAMETOOLONG. */
static void fa_error_text(char *out, uint32_t size, const char *what, const char *name, int r);

static void fa_error(const char *what, const char *name, int r)
{
    if (!fa_m)
        return;
    fa_error_text(fa_m->status, FA_STATUS_MAX, what, name, r);
    fa_m->view.status_error = true;
}

/* 1.5 stage 15b: fa_error's message into out (the desktop's dialog uses it too). */
static void fa_error_text(char *out, uint32_t size, const char *what, const char *name, int r)
{
    if (r == -FS_ENOMEM) {
        fa_copy(out, size, "Too many files are in use: close some windows and try again.");
        return;
    }
    if (r == -FS_ENAMETOOLONG) {
        fa_copy(out, size, "This path is too long.");
        return;
    }
    char reason[24];
    const char *why;
    if (r == -FS_ENOSPC) {
        /* 1.5 stage 13 (Q6): a folder in memory (Live mode, or outside
         * /home in Disk mode) is full of memory, not of disk. */
        const char *p = fa_where();
        bool home = p[0] == '/' && p[1] == 'h' && p[2] == 'o' && p[3] == 'm' && p[4] == 'e' &&
                    (p[5] == '\0' || p[5] == '/');
        why = ext2_disk_mounted() && home ? "the disk is full" : "there is no room left in memory";
    } else if (r == -FS_EROFS) {
        why = "/home is read-only";
    } else if (r == -FS_EIO) {
        why = "a disk error occurred";
    } else if (r == -FS_EBUSY) {
        why = FA_WHY_CHANGED;           /* 1.6a S3b: Files' own guards only (F3, the change counts) */
    } else {
        ksnprintf(reason, sizeof(reason), "error %d", r < 0 ? -r : r);
        why = reason;
    }
    char shown[FILES_NAME_MAX + 1];
    if (name) {
        ui_name_shown(name, shown, sizeof(shown));
        ksnprintf(out, size, "%s '%s': %s.", what, shown, why);
    } else {
        ksnprintf(out, size, "%s: %s.", what, why);
    }
}

static void fa_count_status(void)
{
    char free_text[FILES_SIZE_TEXT];
    files_size_text(fa_free_bytes, free_text);
    ui_files_count_text(fa_m->folder.n, free_text, fa_free_mount, fa_m->status, FA_STATUS_MAX);
    fa_m->view.status_error = false;
}

/* The selected item the actions act on: the focused one, if selected and
 * a real entry (not the limit's note); -1 if none. */
static int32_t fa_target(void)
{
    struct ui_list *l = &fa_m->list;
    if (fa_m->view.mode != UI_FILES_LIST || l->cursor >= fa_m->folder.n || !l->items[l->cursor].selected)
        return -1;
    return (int32_t)l->cursor;
}

/* 1.5 stage 13: the real items selected (never the limit's note). */
static uint32_t fa_nsel(void)
{
    uint32_t n = 0;
    for (uint32_t i = 0; i < fa_m->folder.n && i < fa_m->list.n; i++)
        n += fa_m->items[i].selected;
    return n;
}

/* 1.5 stage 13: the restorable items selected (the Trash view). */
static uint32_t fa_nrestorable(void)
{
    uint32_t n = 0;
    for (uint32_t i = 0; i < fa_m->folder.n && i < fa_m->list.n; i++)
        n += fa_m->items[i].selected && fa_m->restorable[i];
    return n;
}

/* 1.5 stage 15d: the first protected folder selected (its index), or -1;
 * the Trash view's items never are (they are the Trash's own). */
static int32_t fa_first_protected(void)
{
    if (fa_m->view.trash)
        return -1;
    for (uint32_t i = 0; i < fa_m->folder.n && i < fa_m->list.n; i++)
        if (fa_m->items[i].selected && fa_m->folder.e[i].kind == FILES_K_DIR &&
            fa_protected_in(fa_m->path, files_entry_name(&fa_m->folder, i)))
            return (int32_t)i;
    return -1;
}

/* 1.5 stage 13: what the menus and the buttons see (files_ops.h). */
static struct files_ops_state fa_ops_state(void)
{
    struct files_ops_state st = { fa_nsel(), 0, 0, fa_writable, !files_clip_empty(&fa_m->clip), fa_writable, 0 };
    st.protected_sel = fa_first_protected() >= 0 ? 1u : 0u;     /* 1.5 stage 15d: any (the rows only ask that) */
    if (fa_m->view.trash) {
        st.restorable = fa_nrestorable();
        st.in_trash = fa_m->folder.n;
    }
    if (fa_menu_item >= 0)
        st.paste_writable = fa_writable;        /* a folder of this folder: the same filesystem */
    return st;
}

/* 1.6a R3: the window's grip (relative to its rectangle r) from the
 * layout: the window moves by the header's free part only. 1.6a S4c-2:
 * with no free part, by nothing (-1; an empty grip would be the whole
 * header, Back, Forward and Up included). fa_grip_w: the width it is for. */
static int32_t fa_grip_w;

static void fa_grip_set(struct rect r, const struct ui_files_layout *lay)
{
    struct rect g = lay->grip;
    fa_grip_w = r.w;
    fa_env.files->grip = (struct rect){ g.x - r.x, g.y - r.y, g.w > 0 ? g.w : -1, g.h };
}

/* 1.6a S4c-2 (backlog 192): the window resized, maximised, restored or
 * snapped since the grip was set, and not painted since: set again. */
void files_app_grip(void)
{
    struct ui_files_layout lay;
    if (!fa_m || !fa_env.files->open || fa_nomem_view || fa_env.files->r.w == fa_grip_w)
        return;
    ui_files_layout(fa_env.files->r, fa_env.scale, fa_env.fonts->regular, &fa_m->view, &lay);
    fa_grip_set(fa_env.files->r, &lay);
}

static void fa_update_view(void)
{
    struct ui_files_view *v = &fa_m->view;
    enum files_view hv = FILES_VIEW_FOLDER;
    const char *p = 0;
    uint32_t pl = 0;
    if (!files_history_current(&fa_m->hist, &hv, &p, &pl)) {
        p = fa_m->path;
        pl = fa_len(p);
    }
    bool idle = !fa_reading && !v->renaming && v->mode == UI_FILES_LIST && fa_job == FA_JOB_NONE;
    v->trash = hv == FILES_VIEW_TRASH;
    v->thispc = hv == FILES_VIEW_THISPC;    /* 1.5 stage 14b */
    v->enabled[UF_BACK] = idle && files_history_can_back(&fa_m->hist);
    v->enabled[UF_FORWARD] = idle && files_history_can_forward(&fa_m->hist);
    v->enabled[UF_UP] = idle && files_history_can_up(&fa_m->hist);
    v->enabled[UF_LIST] = v->enabled[UF_GRID] = v->enabled[UF_HIDDEN] = idle;
    v->enabled[UF_NEWFOLDER] = v->enabled[UF_NEWFILE] = idle && fa_writable && !v->trash;
    v->enabled[UF_OPEN] = idle && fa_target() >= 0 && !v->trash;
    v->enabled[UF_CLOSE] = v->mode == UI_FILES_PANEL;
    /* 1.5 stage 13: the menus' rules (files_ops_greyed) for the buttons too. */
    struct files_ops_state st = fa_ops_state();
    v->enabled[UF_RENAME] = idle && fa_writable && fa_target() >= 0 && !v->trash &&
                            !st.protected_sel;      /* 1.5 stage 15d: never a protected folder */
    uint8_t gi = files_ops_greyed(FILES_OPS_MENU_ITEM, &st), gs = files_ops_greyed(FILES_OPS_MENU_SPACE, &st);
    uint8_t gt = files_ops_greyed(FILES_OPS_MENU_TRASH_ITEM, &st);
    uint8_t gts = files_ops_greyed(FILES_OPS_MENU_TRASH_SPACE, &st);
    v->enabled[UF_CUT] = idle && !v->trash && !(gi & (1u << 1));
    v->enabled[UF_COPY] = idle && !v->trash && !(gi & (1u << 2));
    v->enabled[UF_PASTE] = idle && !v->trash && !(gs & (1u << 2));
    v->enabled[UF_TRASH] = idle && !v->trash && !(gi & (1u << 6));     /* 1.5 stage 15d: row 6 */
    v->enabled[UF_RESTORE] = idle && v->trash && !(gt & (1u << 0));
    v->enabled[UF_TDELETE] = idle && v->trash && !(gt & (1u << 1));
    v->enabled[UF_RESTORE_ALL] = idle && v->trash && !(gts & (1u << 0));
    v->enabled[UF_EMPTY] = idle && v->trash && !(gts & (1u << 1));
    v->enabled[UF_ASK_CANCEL] = v->enabled[UF_ASK_OK] = v->mode == UI_FILES_ASK;
    v->enabled[UF_VIEW] = v->enabled[UF_MORE] = idle;       /* 1.6a R3: the header's View and "..." */
    v->chosen[UF_LIST] = fa_m->list.view == UI_LIST_DETAILS;
    v->chosen[UF_GRID] = fa_m->list.view == UI_LIST_GRID;
    v->chosen[UF_HIDDEN] = fa_m->folder.show_hidden;
    v->place = -1;
    for (int32_t k = 0; k < 7 && !v->trash; k++)
        if (fa_same(fa_m->path, fa_place_paths[k]))
            v->place = k;
    if (v->trash)
        v->place = 7;                   /* the sidebar's Trash */
    if (v->thispc) {                    /* 1.5 stage 14b: This PC: Open a card that opens */
        v->place = 8;
        v->enabled[UF_OPEN] = idle && v->card_sel >= 0 && v->card_sel < (int32_t)fa_ncards &&
                              fa_card_open[v->card_sel] != 0;
        v->enabled[UF_LIST] = v->enabled[UF_GRID] = false;
    }
    v->cards = fa_cards;
    v->ncards = fa_ncards;
    v->tree_open = fa_tree_open;        /* 1.5 stage 15c: the This PC tree */
    v->tree_n = fa_tree_open ? fa_tree_n : 0;
    for (uint32_t j = 0; j < fa_tree_n && j < UI_FILES_CARDS; j++) {
        v->tree_icon[j] = fa_cards[fa_tree_card[j]].icon;
        v->tree_name[j] = fa_card_short[fa_tree_card[j]];
    }
    v->panel_card = v->mode == UI_FILES_PANEL && v->thispc && fa_cp_card >= 0 && fa_cp_card < (int32_t)fa_ncards;
    v->panel_cardp = v->panel_card ? &fa_cards[fa_cp_card] : 0;
    for (int k = 0; k < 6; k++)
        v->panel_card_values[k] = fa_cp_vals[k];
    if (v->panel_card)
        v->panel_icon = fa_cards[fa_cp_card].icon;
    v->drop_on = fa_drag && fa_drop != FILES_DROP_NO && fa_drop_place >= 0;
    v->drop_place = fa_drop_place;
    fa_m->list.drop = fa_drag && (fa_drop == FILES_DROP_MOVE || fa_drop == FILES_DROP_COPY) ? fa_drop_item : -1;
    v->ask_line1 = fa_m->ask1;
    v->ask_line2 = fa_m->ask2;
    v->ask_label = fa_m->ask_label;
    v->ask_line3 = fa_m->ask3;          /* 1.6 stage 3: a message's third line, OK alone */
    v->ask_ok_only = fa_ask == FA_ASK_MESSAGE;
    for (int k = 0; k < 2; k++) {       /* the question's buttons: pressed, on hover, or normal */
        enum ui_files_part bp = k ? UF_ASK_OK : UF_ASK_CANCEL;
        v->ask_state[k] = v->mode != UI_FILES_ASK ? UI_BUTTON_NORMAL : v->pressed == bp ? UI_BUTTON_PRESSED
                          : v->hover == bp ? UI_BUTTON_HOVER : UI_BUTTON_NORMAL;
    }
    struct ui_files_layout lay;
    ui_files_layout(fa_env.files->r, fa_env.scale, fa_env.fonts->regular, v, &lay);
    fa_grip_set(fa_env.files->r, &lay);
    ui_files_pathbar(&lay, fa_env.scale, fa_env.fonts->regular, hv, p, pl, &fa_m->pb);     /* 1.6a R2 */
    v->pb = &fa_m->pb;
    v->list = &fa_m->list;
    v->field = &fa_m->field;
    v->status = fa_m->status;
    /* The list's rectangle follows the window (moved, resized, maximised). */
    fa_m->list.r = lay.content;
    v->band_on = fa_band;               /* 1.5 stage 14b: the band, in the list placed above */
    if (fa_band)
        v->band = ui_list_band_rect(&fa_m->list, fa_band_ax, fa_band_ay, fa_band_bx, fa_band_by);
}

/* 1.5 stage 15d: a field's selection for its desktoplog line: "0" none,
 * "1" the whole text (stage 13's: the anchor at 0, the cursor at the end),
 * else "s<anchor>" (the cursor is the line's first number). */
static void fa_field_sel_token(const struct ui_textfield *t, char out[8])
{
    uint16_t a, b;
    if (!ui_textfield_selection(t, &a, &b)) {
        out[0] = '0';
        out[1] = '\0';
    } else if (t->anchor == 0 && t->pos == t->len) {
        out[0] = '1';
        out[1] = '\0';
    } else {
        ksnprintf(out, 8, "s%u", (uint32_t)t->anchor);
    }
}

static const char *fa_part_name(enum ui_files_part p)
{
    return p > UF_NONE && p < UF_BUTTONS ? ui_files_button_labels[p] : "-";
}

/* 1.6a R3: the items in a cut, marked from the clipboard as it is now (no
 * state of their own; the paint and the log below): only in a folder
 * read, never the limit's note. */
static uint32_t fa_cut_marks(void)
{
    bool folder = !fa_m->view.trash && !fa_m->view.thispc && !fa_reading;
    uint32_t plen = fa_len(fa_m->path), n = 0;
    for (uint32_t i = 0; i < fa_m->list.n; i++) {
        fa_m->items[i].cut = folder && i < fa_m->folder.n &&
                             files_clip_has(&fa_m->clip, fa_m->path, plen, files_entry_name(&fa_m->folder, i));
        n += fa_m->items[i].cut;
    }
    return n;
}

/* desktoplog: the view as drawn, for tests/qmp_desktop.py (its rendering
 * of the window from these lines). */
static void fa_log_state(void)
{
    if (!fa_env.logging || !fa_env.files->open)
        return;
    if (fa_nomem_view || !fa_m) {
        kserialf("files: state mode=nomem\n");
        return;
    }
    struct ui_files_view *v = &fa_m->view;
    struct ui_list *l = &fa_m->list;
    char en[UF_BUTTONS + 1], ch[UF_BUTTONS + 1];
    for (int i = 0; i < UF_BUTTONS; i++) {
        en[i] = v->enabled[i] ? '1' : '0';
        ch[i] = v->chosen[i] ? '1' : '0';
    }
    en[UF_BUTTONS] = ch[UF_BUTTONS] = '\0';
    enum files_view hv = FILES_VIEW_FOLDER;
    const char *p = fa_m->path;
    uint32_t pl = 0;
    if (!files_history_current(&fa_m->hist, &hv, &p, &pl))
        p = fa_m->path;
    kserialf("files: path %u %s\n", (uint32_t)hv, p);
    if (v->renaming) {      /* 1.5 stage 13: and whether the whole name is selected (15d: or a part) */
        char st[8];
        fa_field_sel_token(&fa_m->field, st);
        kserialf("files: field %u %u %s %s\n", (uint32_t)fa_m->field.pos, (uint32_t)fa_m->field.first, st,
                 fa_m->field.buf);
    }
    if (v->mode == UI_FILES_ASK) {          /* 1.5 stage 13: the question panel */
        kserialf("files: ask %s\n", fa_m->ask1);
        kserialf("files: ask2 %s\n", fa_m->ask2);
        kserialf("files: asklabel %s\n", fa_m->ask_label);
    }
    kserialf("files: status %u %s\n", v->status_error ? 1u : 0u, fa_m->status);
    if (v->mode == UI_FILES_PANEL && l->cursor < fa_m->folder.n) {
        const struct files_entry *e = &fa_m->folder.e[l->cursor];
        kserialf("files: panel %c %llu %lld %s\n", e->kind == FILES_K_DIR ? 'D' : e->kind == FILES_K_LINK ? 'L' : 'F',
                 (ull)e->size, (long long)e->mtime, files_entry_name(&fa_m->folder, l->cursor));
    }
    /* 1.5 stage 14b: This PC's cards, the band and the drop target, only
     * while they are shown. */
    if (v->thispc) {
        kserialf("files: pc %u %d %d\n", fa_ncards, v->card_sel, v->card_hover);
        for (uint32_t c = 0; c < fa_ncards && c < UI_FILES_CARDS; c++) {
            const struct ui_files_card *cd = &fa_cards[c];
            kserialf("files: card %u %s bar=%u ro=%u used=%llu total=%llu %s\n", c,
                     cd->icon == UI_ICON_MEMORY ? "memory" : cd->icon == UI_ICON_CD ? "cd" : "disk",
                     cd->bar ? 1u : 0u, cd->ro ? 1u : 0u, (ull)cd->used, (ull)cd->total, cd->name);
        }
    }
    if (v->tree_open) {                 /* 1.5 stage 15c: one line (no other line inside it) */
        char tl[160];
        uint32_t tk = (uint32_t)ksnprintf(tl, sizeof(tl), "files: tree %u", v->tree_n);
        for (uint32_t j = 0; j < v->tree_n && j < UI_FILES_CARDS && tk < sizeof(tl); j++)
            tk += (uint32_t)ksnprintf(tl + tk, sizeof(tl) - tk, " %s|%s",
                                      v->tree_icon[j] == UI_ICON_MEMORY ? "memory"
                                      : v->tree_icon[j] == UI_ICON_CD   ? "cd"
                                                                        : "disk",
                                      v->tree_name[j]);
        kserialf("%s\n", tl);
    }
    if (v->panel_card)
        kserialf("files: cardpanel %d %s|%s|%s|%s|%s|%s\n", fa_cp_card, fa_cp_vals[0], fa_cp_vals[1], fa_cp_vals[2],
                 fa_cp_vals[3], fa_cp_vals[4], fa_cp_vals[5]);
    if (v->band_on)
        kserialf("files: band %d %d %d %d\n", v->band.x, v->band.y, v->band.w, v->band.h);
    if (l->drop >= 0 || v->drop_on)
        kserialf("files: drop %d %d\n", l->drop, v->drop_on ? v->drop_place : -1);
    char sel[96];
    uint32_t k = 0, nsel = 0;
    for (uint32_t i = 0; i < l->n; i++)
        if (l->items[i].selected) {
            nsel++;
            if (k + 12 < sizeof(sel))
                k += (uint32_t)ksnprintf(sel + k, sizeof(sel) - k, "%s%u", k ? "," : "", i);
        }
    if (!nsel)
        fa_copy(sel, sizeof(sel), "-");
    if (fa_cut_marks()) {               /* 1.6a R3: the items drawn cut, only while any is */
        char cut[96];
        uint32_t ck = 0;
        for (uint32_t i = 0; i < l->n; i++)
            if (l->items[i].cut && ck + 12 < sizeof(cut))
                ck += (uint32_t)ksnprintf(cut + ck, sizeof(cut) - ck, "%s%u", ck ? "," : "", i);
        kserialf("files: cut %s\n", cut);
    }
    /* 1.5 stage 13: trash, app (the panel's has_app), job, askfocus,
     * askring and askst (Cancel's and the action's states) at the end. */
    kserialf("files: state mode=%s view=%s bar=%s place=%d en=%s chosen=%s hover=%s pressed=%s tip=%s top=%u "
             "cursor=%u ring=%u sb=%u rename=%u reading=%u sel=%s trash=%u app=%u job=%u askfocus=%d askring=%u "
             "askst=%u%u\n",
             v->mode == UI_FILES_PANEL ? "panel" : v->mode == UI_FILES_ASK ? "ask" : "list",
             l->view == UI_LIST_GRID ? "grid" : "list",
             v->bar == UI_FILES_BAR_LIVE ? "live" : v->bar == UI_FILES_BAR_RO ? "ro" : "none", v->place, en, ch,
             fa_part_name(v->hover), fa_part_name(v->pressed), fa_part_name(v->tip), l->top, l->cursor,
             l->ring ? 1u : 0u, (uint32_t)l->sb, v->renaming ? 1u : 0u, fa_reading ? 1u : 0u, sel, v->trash ? 1u : 0u,
             v->panel_has_app ? 1u : 0u, (uint32_t)fa_job, v->ask_focus, v->ask_ring ? 1u : 0u,
             (uint32_t)v->ask_state[0], (uint32_t)v->ask_state[1]);
}

static void fa_changed(void)
{
    if (!fa_m || !fa_env.files->open)   /* 1.5 stage 15b: the memory outlives the window */
        return;
    fa_update_view();
    fa_damage(fa_env.files);
    fa_log_state();
}

/* ---- reading a folder ---- */

static void fa_read(const char *path)
{
    fa_copy(fa_m->rpath, sizeof(fa_m->rpath), path);
    files_folder_init(&fa_m->folder, fa_m->entries, FILES_MAX_ENTRIES, fa_m->names, sizeof(fa_m->names),
                      fa_m->folder.show_hidden);
    fa_m->list.n = 0;
    fa_m->list.top = fa_m->list.cursor = fa_m->list.anchor = 0;
    fa_m->view.mode = UI_FILES_LIST;
    fa_m->view.renaming = false;
    fa_reading = true;
    fa_read_t0 = fa_now;                /* 1.5 stage 14b: the busy pointer after FA_BUSY_TICKS */
    fa_press = FA_PRESS_NONE;
    fa_band = false;
    fa_cookie = 0;
    fa_seen = fa_holds = 0;
    fa_tinfo_on = false;                /* 1.5 stage 13: the Trash view follows the history */
    enum files_view hv = FILES_VIEW_FOLDER;
    const char *hp = 0;
    uint32_t hl = 0;
    fa_m->view.trash = files_history_current(&fa_m->hist, &hv, &hp, &hl) && hv == FILES_VIEW_TRASH;
}

static int fa_icon_for(uint32_t i)
{
    const struct files_entry *e = &fa_m->folder.e[i];
    const char *name = files_entry_name(&fa_m->folder, i);
    if (e->kind == FILES_K_DIR) {
        /* The home folders, in the Home folder, have their emblems. */
        static const int fa_home_icons[7] = {
            UI_ICON_HOME, UI_ICON_DESKTOP, UI_ICON_DOCUMENTS, UI_ICON_DOWNLOADS, UI_ICON_PICTURES, UI_ICON_MUSIC,
            UI_ICON_VIDEOS,
        };
        if (fa_same(fa_m->path, FILES_HOME))
            for (int k = 1; k < 7; k++)
                if (fa_same(name, ui_files_place_names[k]))
                    return fa_home_icons[k];
        return UI_ICON_FOLDER;
    }
    if (e->kind == FILES_K_LINK)
        return UI_ICON_LINK;
    return fa_same(files_type_text(FILES_K_FILE, name, e->name_len), "Text file") ? UI_ICON_TEXTFILE : UI_ICON_FILE;
}

static void fa_read_finish(void);

static void fa_read_done(void)
{
    struct files_folder *f = &fa_m->folder;
    files_folder_sort(f);
    fa_copy(fa_m->path, sizeof(fa_m->path), fa_m->rpath);
    for (uint32_t i = 0; i < f->n && i < FILES_MAX_ENTRIES; i++) {
        struct ui_list_item *it = &fa_m->items[i];
        const struct files_entry *e = &f->e[i];
        const char *name = files_entry_name(f, i);
        files_size_text(e->size, fa_m->sizes[i]);
        files_date_text(e->mtime, fa_m->dates[i]);
        it->name = name;
        it->size = e->kind == FILES_K_DIR ? 0 : fa_m->sizes[i];
        it->type = files_type_text((enum files_kind)e->kind, name, e->name_len);
        it->modified = fa_m->dates[i];
        it->icon = fa_icon_for(i);
        it->selected = false;
    }
    uint32_t n = f->n < FILES_MAX_ENTRIES ? f->n : FILES_MAX_ENTRIES;
    if (f->truncated) {
        struct ui_list_item *note = &fa_m->items[n];
        note->name = "Showing the first 1000 items of this folder.";
        note->size = note->type = note->modified = 0;
        note->icon = UI_ICON_NONE;
        note->selected = false;
        n++;
    }
    enum ui_list_view lv = fa_m->list.view;
    struct ui_files_layout lay;
    ui_files_layout(fa_env.files->r, fa_env.scale, fa_env.fonts->regular, &fa_m->view, &lay);
    ui_list_init(&fa_m->list, lv, fa_m->items, n, ui_files_panel_labels, lay.content, fa_env.scale);
    if (fa_m->view.trash) {
        /* 1.5 stage 13 (Q4): the Trash view's three columns, filled from
         * each item's info file (fa_tinfo_step) before the reading ends. */
        static const char *const fa_trash_titles[4] = { "Name", "", "Original location", "Deleted" };
        fa_m->list.wide = true;
        fa_m->list.titles = fa_trash_titles;
        for (uint32_t i = 0; i < f->n && i < FILES_MAX_ENTRIES; i++) {
            fa_m->locs[i][0] = '\0';
            fa_m->dates[i][0] = '\0';
            fa_m->restorable[i] = 0;
            fa_m->items[i].type = fa_m->locs[i];
            fa_m->items[i].modified = fa_m->dates[i];
        }
        fa_tinfo = 0;
        fa_tinfo_on = true;
        return;                         /* still reading */
    }
    fa_read_finish();
}

/* The reading's end: the status line, the item to select, the logs. */
static void fa_read_finish(void)
{
    struct files_folder *f = &fa_m->folder;
    if (fa_keep_status)
        fa_keep_status = false;         /* 1.5 stage 13: an action's message stays */
    else
        fa_count_status();
    if (fa_m->select_name[0]) {
        for (uint32_t i = 0; i < f->n; i++)
            if (fa_same(files_entry_name(f, i), fa_m->select_name)) {
                fa_m->list.cursor = fa_m->list.anchor = i;
                fa_m->items[i].selected = true;
                ui_list_reveal(&fa_m->list);
                if (fa_rename_after) {
                    ui_textfield_set(&fa_m->field, fa_m->select_name);
                    ui_textfield_select_all(&fa_m->field);     /* 1.5 stage 13 (D1) */
                    fa_m->view.renaming = true;
                }
                if (fa_panel_after)
                    fa_properties(i);   /* 1.5 stage 15b (D4): a desktop icon's Properties */
                break;
            }
        fa_m->select_name[0] = '\0';
    }
    fa_rename_after = fa_panel_after = false;
    fa_reading = false;
    klogf("Files: read %s: %u entries in %u holds of at most %u, %u shown\n", fa_m->path, fa_seen, fa_holds,
          FA_HOLD_ENTRIES, f->n);
    if (fa_env.logging) {
        kserialf("files: items %u %u\n", f->n, f->truncated ? 1u : 0u);
        for (uint32_t i = 0; i < f->n; i++) {
            const struct files_entry *e = &f->e[i];
            kserialf("files: item %u %c %llu %lld %s\n", i,
                     e->kind == FILES_K_DIR ? 'D' : e->kind == FILES_K_LINK ? 'L' : 'F', (ull)e->size,
                     (long long)e->mtime, files_entry_name(f, i));
        }
        for (uint32_t i = 0; fa_m->list.wide && i < f->n; i++) {    /* 1.5 stage 13: the Trash's columns */
            kserialf("files: tloc %u %s\n", i, fa_m->locs[i]);
            kserialf("files: tdate %u %u %s\n", i, (uint32_t)fa_m->restorable[i], fa_m->dates[i]);
        }
    }
}

/* 1.5 stage 13: one hold of the Trash view's info files: at most FA_CHUNK
 * bytes of item fa_tinfo's info/<name>.trashinfo (refused unread over
 * TRASH_INFO_MAX), parsed by trash_info_parse when it is whole. */
static uint64_t fa_toff;

static void fa_tinfo_step(void)
{
    struct files_folder *f = &fa_m->folder;
    uint32_t i = fa_tinfo;
    if (i >= f->n || i >= FILES_MAX_ENTRIES) {
        uint32_t unknown = 0;
        for (uint32_t k = 0; k < f->n && k < FILES_MAX_ENTRIES; k++)
            unknown += !fa_m->restorable[k];
        fa_tinfo_on = false;
        fa_toff = 0;
        klogf("Files: the Trash's info files read: %u items, %u without a known original location\n", f->n,
              unknown);
        fa_read_finish();
        return;
    }
    const char *name = files_entry_name(f, i);
    bool named = f->e[i].name_len + (uint32_t)(sizeof(TRASH_INFO_EXT) - 1u) <= TRASH_NAME_MAX &&
                 fa_join(fa_m->jinfo, FA_TINFO, name);
    uint32_t nl = fa_len(fa_m->jinfo);
    if (named && nl + (uint32_t)(sizeof(TRASH_INFO_EXT) - 1u) <= FILES_PATH_MAX) {
        for (uint32_t k = 0; TRASH_INFO_EXT[k]; k++)
            fa_m->jinfo[nl + k] = TRASH_INFO_EXT[k];
        fa_m->jinfo[nl + sizeof(TRASH_INFO_EXT) - 1u] = '\0';
    } else {
        named = false;
    }
    int r = -FS_ENOENT;
    uint64_t size = 0;
    int64_t got = 0;
    if (named) {
        struct vfs *v = vfs_root();
        struct vnode *n = 0;
        fd_vfs_acquire();
        r = fa_lookup_locked(fa_m->jinfo, &n);
        if (r == 0 && (n->type != VNODE_FILE || vnode_is_link(n)))
            r = -FS_EINVAL;             /* a folder or a link is no info file (rule SL) */
        if (r == 0) {
            size = n->size;
            if (size <= TRASH_INFO_MAX && fa_toff < size) {
                uint64_t want = size - fa_toff;
                if (want > FA_CHUNK)
                    want = FA_CHUNK;
                got = vfs_read(v, n, fa_toff, fa_m->info_buf + fa_toff, want);
                if (got < 0)
                    r = (int)got;
            }
        }
        fd_vfs_release();
    }
    if (r == 0 && size <= TRASH_INFO_MAX && got > 0 && fa_toff + (uint64_t)got < size) {
        fa_toff += (uint64_t)got;       /* the rest in the next hold */
        return;
    }
    uint64_t have = fa_toff + (uint64_t)(got > 0 ? got : 0);
    fa_toff = 0;
    fa_m->info.date_ok = false;
    enum trash_info_result pr = TI_NO_PATH;
    if (r == 0)
        pr = size > TRASH_INFO_MAX ? TI_FILE_TOO_LARGE
                                   : trash_info_parse(fa_m->info_buf, (uint32_t)have, &fa_m->info);
    fa_m->restorable[i] = pr == TI_OK;
    if (pr == TI_OK) {
        uint32_t cells = 0;
        int32_t room = ui_px(192, fa_env.scale) - ui_px(16, fa_env.scale);
        if (fa_env.fonts->regular->width > 0 && room > 0)
            cells = (uint32_t)room / fa_env.fonts->regular->width;
        if (cells > FA_LOC_MAX - 1u)
            cells = FA_LOC_MAX - 1u;
        uint32_t pl = files_ops_parent_len(fa_m->info.path, fa_m->info.path_len);
        files_ops_location(fa_m->info.path, pl, cells, fa_m->locs[i], FA_LOC_MAX);
        /* 1.6a R2: in the interface font, the most cells whose text fits
         * the room in pixels (proportional: no fixed cell). */
        if (uifont_face_of(fa_env.fonts->regular)) {
            cells = FA_LOC_MAX - 1u;
            files_ops_location(fa_m->info.path, pl, cells, fa_m->locs[i], FA_LOC_MAX);
            while (cells > 0 && ui_text_width(fa_env.fonts->regular, fa_m->locs[i]) > room) {
                cells--;
                files_ops_location(fa_m->info.path, pl, cells, fa_m->locs[i], FA_LOC_MAX);
            }
        }
    } else {
        fa_copy(fa_m->locs[i], FA_LOC_MAX, "(unknown original location)");
        if (r == 0 || named) {
            char shown[FILES_NAME_MAX + 1];
            ui_name_shown(name, shown, sizeof(shown));
            klogf("Files: Trash item '%s': its info file %s (%s): it can't be restored\n", shown,
                  r == 0 ? "was refused" : "is missing", r == 0 ? trash_info_reason(pr) : "not found");
        }
    }
    if (fa_m->info.date_ok)
        ksnprintf(fa_m->dates[i], FILES_DATE_TEXT, "%04u-%02u-%02u %02u:%02u", (uint32_t)fa_m->info.date.year,
                  (uint32_t)fa_m->info.date.month, (uint32_t)fa_m->info.date.day, (uint32_t)fa_m->info.date.hour,
                  (uint32_t)fa_m->info.date.minute);
    else
        fa_copy(fa_m->dates[i], FILES_DATE_TEXT, "(unknown date)");
    fa_tinfo++;
}

static void fa_read_failed(int r)
{
    fa_reading = false;
    fa_rename_after = false;
    fa_m->select_name[0] = '\0';
    fa_copy(fa_m->path, sizeof(fa_m->path), fa_m->rpath);
    if (r == -FS_ENOENT || r == -FS_ENOTDIR)
        fa_status("That folder no longer exists.", true);
    else
        fa_error("Can't read this folder", 0, r);
    klogf("Files: read %s: stopped (error %d) after %u entries in %u holds\n", fa_m->rpath, r < 0 ? -r : r,
          fa_seen, fa_holds);
}

/* One hold: at most FA_HOLD_ENTRIES entries. */
static void fa_read_hold(void)
{
    struct vfs *v = vfs_root();
    struct vnode *dir = 0;
    bool done = false;
    fd_vfs_acquire();
    int r = fa_lookup_locked(fa_m->rpath, &dir);
    if (r == 0 && dir->type != VNODE_DIR)
        r = -FS_ENOTDIR;
    if (r == -FS_ENOENT && fa_m->view.trash) {
        /* 1.5 stage 13: no Trash folder yet (made when first needed): the
         * Trash is empty; /home/user decides whether it can change. */
        struct vnode *home = 0;
        fa_writable = fa_lookup_locked(FILES_HOME, &home) == 0 && vfs_writable(v, home) == 0;
        fa_free_bytes = fa_free_locked(FILES_HOME);
        r = 0;
        done = true;
    } else if (r == 0) {
        uint32_t count = 0;
        struct vnode *e = vfs_entry_from(v, dir, fa_cookie);
        while (e && count < FA_HOLD_ENTRIES) {
            size_t len = 0;
            const char *name = vfs_entry_name(v, e, &len);
            struct vnode *in = vfs_enter(v, e);
            enum files_kind kind = vnode_is_link(e) ? FILES_K_LINK : in->type == VNODE_DIR ? FILES_K_DIR
                                                                                           : FILES_K_FILE;
            enum files_add a = files_folder_add(&fa_m->folder, name, (uint32_t)len, kind,
                                                kind == FILES_K_DIR ? 0 : in->size, in->mtime);
            fa_cookie = vfs_entry_pos(v, e) + 1;
            fa_seen++;
            count++;
            if (a == FILES_ADD_FULL) {
                done = true;
                break;
            }
            e = vfs_entry_next(v, dir, e);
        }
        if (!e && !done) {
            int err = vfs_lookup_error(v, dir);
            if (err)
                r = err;
            else
                done = true;
        }
        if (done) {
            fa_writable = vfs_writable(v, dir) == 0;
            fa_free_bytes = fa_free_locked(fa_m->rpath);
        }
    }
    fd_vfs_release();
    fa_holds++;
    if (r < 0)
        fa_read_failed(r);
    else if (done)
        fa_read_done();
}

/* ---- 1.5 stage 14b: This PC (plan C5, note (15), Q2-Q4) ---- */

/* Card k, field by field (no struct copy: the kernel has no memcpy). */
static void fa_card_set(uint32_t k, int icon, bool bar, bool ro, uint64_t used, uint64_t total)
{
    struct ui_files_card *c = &fa_cards[k];
    c->name = fa_card_names[k];
    c->figures = fa_card_figs[k];
    c->icon = icon;
    c->bar = bar;
    c->ro = ro;
    c->used = used;
    c->total = total;
}

/* The cards from the filesystems' figures (one hold): the memory (the RAM
 * filesystem's budget: /, /tmp, and in Live mode /home), the disk on
 * /home (or "No disk in use" in Live mode), the CD drive only when the
 * AHCI scan found an ATAPI device. */
static void fa_pc_read(void)
{
    if (!fa_m)                          /* 1.5 stage 15c: the short names are in Files' memory */
        return;
    fd_vfs_acquire();
    const struct ramfs *fs = vfs_ramfs();
    uint64_t budget = (uint64_t)fs->budget_pages * VM_PAGE_SIZE;
    uint64_t ram_used = (uint64_t)(fs->data_pages < fs->budget_pages ? fs->data_pages : fs->budget_pages) *
                        VM_PAGE_SIZE;
    bool disk = ext2_disk_mounted(), rw = ext2_disk_rw();
    struct ext2_disk_dfinfo df;
    bool dfok = disk && ext2_disk_df(&df);
    fd_vfs_release();
    uint32_t n = 0;
    fa_copy(fa_card_names[n], sizeof(fa_card_names[n]), disk ? "Memory: /, /tmp" : "Memory (Live): /, /tmp");
    files_usage_text(ram_used, budget, fa_card_figs[n]);
    fa_card_set(n, UI_ICON_MEMORY, true, false, ram_used, budget);
    fa_copy(fa_card_short[n], sizeof(fa_card_short[n]), "Memory");
    fa_card_open[n++] = "/";
    if (disk) {
        ksnprintf(fa_card_names[n], sizeof(fa_card_names[n]), "Disk %u '%s': /home%s", dfok ? df.port : 0u,
                  dfok ? df.label : "", rw ? "" : " (read-only)");
        uint64_t total = dfok ? df.blocks * df.block_size : 0;
        uint64_t used = dfok && df.blocks >= df.blocks_free ? (df.blocks - df.blocks_free) * df.block_size : 0;
        files_usage_text(used, total, fa_card_figs[n]);
        fa_card_set(n, UI_ICON_DISK, dfok, !rw, used, total);
        if (dfok && df.label[0])
            fa_copy(fa_card_short[n], sizeof(fa_card_short[n]), df.label);
        else
            ksnprintf(fa_card_short[n], sizeof(fa_card_short[n]), "Disk %u", dfok ? df.port : 0u);
        fa_card_open[n++] = "/home";
    } else {
        fa_copy(fa_card_names[n], sizeof(fa_card_names[n]), "No disk in use");
        fa_card_figs[n][0] = '\0';
        fa_card_set(n, UI_ICON_DISK, false, false, 0, 0);
        fa_copy(fa_card_short[n], sizeof(fa_card_short[n]), "No disk in use");
        fa_card_open[n++] = 0;
    }
    if (ahci_has_atapi()) {
        fa_copy(fa_card_names[n], sizeof(fa_card_names[n]), "CD drive: not used");
        fa_card_figs[n][0] = '\0';
        fa_card_set(n, UI_ICON_CD, false, false, 0, 0);
        fa_copy(fa_card_short[n], sizeof(fa_card_short[n]), "CD drive");
        fa_card_open[n++] = 0;
    }
    fa_ncards = n;
    /* 1.5 stage 15c (note (17)(b)): the tree's rows, every card (the
     * memory, the disk or "No disk in use", the CD drive); a row whose
     * card opens nothing has no click and no menu, as its card. */
    fa_tree_n = 0;
    for (uint32_t k = 0; k < n && k < UI_FILES_CARDS; k++)
        fa_tree_card[fa_tree_n++] = (int32_t)k;
}

/* The This PC view (the history's current entry): its cards read, no
 * folder, nothing writable, no card selected. */
static void fa_pc_show(void)
{
    struct ui_files_view *v = &fa_m->view;
    fa_reading = false;
    fa_tinfo_on = false;
    fa_press = FA_PRESS_NONE;
    fa_band = false;
    files_folder_init(&fa_m->folder, fa_m->entries, FILES_MAX_ENTRIES, fa_m->names, sizeof(fa_m->names),
                      fa_m->folder.show_hidden);
    ui_list_init(&fa_m->list, fa_m->list.view, fa_m->items, 0, ui_files_panel_labels, fa_m->list.r, fa_env.scale);
    v->mode = UI_FILES_LIST;
    v->renaming = false;
    v->trash = false;
    v->thispc = true;
    v->card_sel = v->card_hover = -1;
    fa_writable = false;
    fa_m->path[0] = '\0';
    fa_m->status[0] = '\0';
    v->status_error = false;
    fa_pc_read();
    klogf("Files: This PC: %u storage areas\n", fa_ncards);
}

/* Opens card k's root (the memory "/", the disk "/home"); nothing for a
 * card without one. */
static void fa_go(enum files_view view, const char *path);

static void fa_pc_open(int32_t k)
{
    if (k < 0 || k >= (int32_t)fa_ncards || !fa_card_open[k])
        return;
    klogf("Files: This PC: '%s' opened at %s\n", fa_cards[k].name, fa_card_open[k]);
    fa_count_status();
    fa_go(FILES_VIEW_FOLDER, fa_card_open[k]);
}

/* ---- actions ---- */

static void fa_go(enum files_view view, const char *path)
{
    if (!files_history_go(&fa_m->hist, view, path, fa_len(path))) {
        fa_status("This path is too long.", true);
        return;
    }
    if (view == FILES_VIEW_THISPC)      /* 1.5 stage 14b */
        fa_pc_show();
    else
        fa_read(path);
}

/* The current history entry read again (after Back, Forward or Up). */
static void fa_read_current(void)
{
    enum files_view hv;
    const char *p;
    uint32_t pl;
    if (!files_history_current(&fa_m->hist, &hv, &p, &pl) || pl > FILES_PATH_MAX)
        return;
    if (hv == FILES_VIEW_TRASH) {       /* 1.5 stage 13: the Trash view */
        fa_read(FA_TFILES);
        return;
    }
    if (hv == FILES_VIEW_THISPC) {      /* 1.5 stage 14b: This PC */
        fa_pc_show();
        return;
    }
    for (uint32_t i = 0; i < pl; i++)
        fa_m->scratch[i] = p[i];
    fa_m->scratch[pl] = '\0';
    fa_read(fa_m->scratch);
}

/* 1.5 stage 15b (docs/backlog.md's S15 rows): Refresh and F5: the view
 * shown read again (as after Back or Forward; nothing is written); the
 * desktop reads its folder again too. */
static void fa_refresh(void)
{
    klogf("Files: Refresh: %s read again\n", fa_m->view.thispc ? "This PC" : fa_m->path);    /* 1.5 stage 15c */
    fa_read_current();
    fa_dwant = true;
}

static void fa_nav(enum ui_files_part part)
{
    uint32_t removed = 0;
    bool moved = false;
    if (part == UF_BACK)
        moved = files_history_back(&fa_m->hist, fa_is_folder, 0, &removed);
    else if (part == UF_FORWARD)
        moved = files_history_forward(&fa_m->hist, fa_is_folder, 0, &removed);
    else if (part == UF_UP)
        moved = files_history_up(&fa_m->hist);
    if (moved)
        fa_read_current();
    if (removed) {
        klogf("Files: %u folder%s no longer there: removed from the history\n", removed, removed == 1 ? "" : "s");
        fa_status("That folder no longer exists.", true);
    }
}

static void fa_open_viewer(const char *path, const char *name, uint64_t size);

static void fa_open_item(uint32_t i)
{
    if (i >= fa_m->folder.n)
        return;
    const struct files_entry *e = &fa_m->folder.e[i];
    const char *name = files_entry_name(&fa_m->folder, i);
    if (e->kind == FILES_K_DIR) {
        if (!fa_join(fa_m->scratch, fa_m->path, name)) {
            fa_status("This path is too long.", true);
            return;
        }
        fa_go(FILES_VIEW_FOLDER, fa_m->scratch);
        return;
    }
    bool text = e->kind == FILES_K_FILE && fa_same(files_type_text(FILES_K_FILE, name, e->name_len), "Text file");
    if (text) {
        if (!fa_join(fa_m->scratch, fa_m->path, name)) {
            fa_status("This path is too long.", true);
            return;
        }
        fa_open_viewer(fa_m->scratch, name, e->size);
        return;
    }
    if (e->kind == FILES_K_LINK) {
        char shown[FILES_NAME_MAX + 1];
        ui_name_shown(name, shown, sizeof(shown));
        klogf("Files: '%s' is a link: shown in the info panel (never followed)\n", shown);
    }
    files_size_text(e->size, fa_m->panel_size);
    files_date_text(e->mtime, fa_m->panel_date);
    fa_m->view.panel_icon = fa_m->items[i].icon;
    fa_m->view.panel_values[0] = name;
    fa_m->view.panel_values[1] = fa_m->panel_size;
    fa_m->view.panel_values[2] = files_type_text((enum files_kind)e->kind, name, e->name_len);
    fa_m->view.panel_values[3] = fa_m->panel_date;
    fa_m->view.panel_has_app = false;  /* 1.5 stage 13: no app: the S12 line shown */
    fa_m->view.mode = UI_FILES_PANEL;
}

static void fa_new(bool folder)
{
    char name[32];
    if (!ui_name_default(folder, fa_name_taken, 0, name, sizeof(name))) {
        fa_status("That name is already used here.", true);
        return;
    }
    if (!fa_join(fa_m->scratch, fa_m->path, name)) {
        fa_status("This path is too long.", true);
        return;
    }
    int r = fa_create(fa_m->scratch, folder);
    if (r < 0) {
        fa_error("Can't create", name, r);
        return;
    }
    klogf("Files: %s '%s' made in %s\n", folder ? "folder" : "file", name, fa_m->path);
    fa_undo_record1(folder ? UNDO_A_NEW_FOLDER : UNDO_A_NEW_FILE, fa_m->path, "", name, false);    /* 1.6 stage 3 */
    fa_copy(fa_m->select_name, sizeof(fa_m->select_name), name);
    fa_rename_after = true;
    fa_copy(fa_m->scratch2, sizeof(fa_m->scratch2), fa_m->path);
    fa_read(fa_m->scratch2);
}

/* 1.5 stage 15d: a protected folder among the selection: the message
 * (refusing action a), true; else false. */
static bool fa_refuse_protected(enum files_prot_act a)
{
    int32_t i = fa_first_protected();
    if (i < 0)
        return false;
    fa_protected_say(files_entry_name(&fa_m->folder, (uint32_t)i), a, false);
    return true;
}

static void fa_rename_start(void)
{
    int32_t i = fa_target();
    if (i < 0 || !fa_writable)
        return;
    if (fa_refuse_protected(FILES_PROT_RENAME))     /* 1.5 stage 15d */
        return;
    ui_textfield_set(&fa_m->field, files_entry_name(&fa_m->folder, (uint32_t)i));
    ui_textfield_select_all(&fa_m->field);      /* 1.5 stage 13 (D1): the whole name selected */
    fa_m->view.renaming = true;
}

static bool fa_one_action_refused(bool desk);   /* 1.5 stage 17: below */

/* Enter in the rename field: the name checked, then the rename. */
static void fa_rename_submit(void)
{
    struct ui_list *l = &fa_m->list;
    if (l->cursor >= fa_m->folder.n) {
        fa_m->view.renaming = false;
        return;
    }
    const char *old = files_entry_name(&fa_m->folder, l->cursor);
    const char *name = fa_m->field.buf;
    if (fa_same(old, name)) {
        fa_m->view.renaming = false;
        return;
    }
    /* 1.6 stage 3: a field opened before an action (the desktop's) keeps
     * its rename until the action ends, as the desktop's field does: the
     * action's undo record is still being built. */
    if (fa_one_action_refused(false))
        return;
    enum ui_name_check c = ui_name_check(name, fa_name_taken, 0);
    if (c == UI_NAME_EMPTY)
        return;
    if (c != UI_NAME_OK) {
        fa_status(ui_name_message(c), true);
        return;
    }
    if (!fa_join(fa_m->scratch, fa_m->path, old) || !fa_join(fa_m->scratch2, fa_m->path, name)) {
        fa_status("This path is too long.", true);
        return;
    }
    int r = fa_rename(fa_m->scratch, fa_m->scratch2);
    if (r < 0) {
        fa_error("Can't rename", old, r);
        return;
    }
    klogf("Files: '%s' renamed to '%s' in %s\n", old, name, fa_m->path);
    fa_undo_record1(UNDO_A_RENAME, fa_m->path, old, name, false);  /* 1.6 stage 3 */
    fa_copy(fa_m->select_name, sizeof(fa_m->select_name), name);
    fa_copy(fa_m->scratch2, sizeof(fa_m->scratch2), fa_m->path);
    fa_read(fa_m->scratch2);
}

/* 1.5 stage 13: the actions (below). */
static void fa_clip_set(bool cut);
static void fa_clip_changed(void);
static void fa_paste(int32_t into);
static void fa_delete(bool permanently, bool by_key);
static void fa_restore(bool all);
static void fa_empty(bool by_key);
static void fa_ask_answer(bool yes);

static void fa_more_open(bool by_key);     /* 1.6a R3: the header's "..." menu, with the menus below */

static void fa_button(enum ui_files_part part)
{
    if (part <= UF_NONE || part >= UF_BUTTONS || !fa_m->view.enabled[part])
        return;
    if (part != UF_CLOSE)
        fa_count_status();
    switch (part) {
    case UF_BACK:
    case UF_FORWARD:
    case UF_UP:
        fa_nav(part);
        break;
    case UF_LIST:
    case UF_GRID:
    case UF_VIEW:                       /* 1.6a R3: View switches to the other view */
        if (part == UF_VIEW)
            part = fa_m->list.view == UI_LIST_GRID ? UF_LIST : UF_GRID;
        fa_m->list.view = part == UF_GRID ? UI_LIST_GRID : UI_LIST_DETAILS;
        fa_m->list.top = 0;
        ui_list_reveal(&fa_m->list);
        break;
    case UF_HIDDEN:
        fa_m->folder.show_hidden = !fa_m->folder.show_hidden;
        fa_copy(fa_m->scratch2, sizeof(fa_m->scratch2), fa_m->path);
        fa_read(fa_m->scratch2);
        break;
    case UF_NEWFOLDER:
    case UF_NEWFILE:
        fa_new(part == UF_NEWFOLDER);
        break;
    case UF_OPEN:
        if (fa_m->view.thispc)          /* 1.5 stage 14b: the card selected */
            fa_pc_open(fa_m->view.card_sel);
        else if (fa_target() >= 0)
            fa_open_item((uint32_t)fa_target());
        break;
    case UF_RENAME:
        fa_rename_start();
        break;
    case UF_CLOSE:
        fa_m->view.mode = UI_FILES_LIST;
        break;
    /* 1.5 stage 13 (the mouse: no focus ring on a question) */
    case UF_CUT:
    case UF_COPY:
        fa_clip_set(part == UF_CUT);
        break;
    case UF_PASTE:
        fa_paste(-1);
        break;
    case UF_TRASH:
    case UF_TDELETE:
        fa_delete(false, false);
        break;
    case UF_RESTORE:
    case UF_RESTORE_ALL:
        fa_restore(part == UF_RESTORE_ALL);
        break;
    case UF_EMPTY:
        fa_empty(false);
        break;
    case UF_ASK_CANCEL:
    case UF_ASK_OK:
        fa_ask_answer(part == UF_ASK_OK);
        break;
    case UF_MORE:                       /* 1.6a R3 */
        fa_more_open(false);
        break;
    default:
        break;
    }
}

/* ---- 1.5 stage 13: the actions (one bounded step per pass) ---- */

static void fa_working(void)
{
    ksnprintf(fa_m->status, FA_STATUS_MAX, "Working... %u items done", fa_jdone);
    fa_m->view.status_error = false;
}

/* A message about item name: "<head> '<name>'<tail>". */
static void fa_name_msg(const char *head, const char *name, const char *tail)
{
    char shown[FILES_NAME_MAX + 1];
    ui_name_shown(name, shown, sizeof(shown));
    ksnprintf(fa_m->status, FA_STATUS_MAX, "%s '%s'%s", head, shown, tail);
    fa_m->view.status_error = true;
}

/* The reason a failed call gives (as fa_error's), into buf. */
static const char *fa_reason(int r, char *buf, uint32_t size)
{
    if (r == -FS_ENOSPC) {
        const char *p = fa_where();
        bool home = p[0] == '/' && p[1] == 'h' && p[2] == 'o' && p[3] == 'm' && p[4] == 'e' &&
                    (p[5] == '\0' || p[5] == '/');
        return ext2_disk_mounted() && home ? "the disk is full" : "there is no room left in memory";
    }
    if (r == -FS_EROFS)
        return "/home is read-only";
    if (r == -FS_EIO)
        return "a disk error occurred";
    if (r == -FS_EBUSY)
        return FA_WHY_CHANGED;          /* 1.6a S3b: Files' own guards only (F3, the change counts) */
    if (r == -FS_EAGAIN)
        return "no time was left";      /* 1.6a S4c-2: a flush only (ext2_disk_retry never leaves it) */
    ksnprintf(buf, size, "error %d", r < 0 ? -r : r);
    return buf;
}

/* 1.6a S4c-2 (R4): fa_reason for the desktop's own files, always under
 * /home: a full disk's words whatever folder Files shows. */
static const char *fa_home_reason(int r, char *buf, uint32_t size)
{
    if (r == -FS_ENOSPC)
        return ext2_disk_mounted() ? "the disk is full" : "there is no room left in memory";
    return fa_reason(r, buf, size);
}

/* path (NUL-terminated) and ".trashinfo" into out; false if too long. */
static bool fa_info_path(char *out, const char *slot)
{
    if (!fa_join(out, FA_TINFO, slot))
        return false;
    uint32_t n = fa_len(out), e = (uint32_t)sizeof(TRASH_INFO_EXT) - 1u;
    if (n + e > FILES_PATH_MAX)
        return false;
    for (uint32_t k = 0; k < e; k++)
        out[n + k] = TRASH_INFO_EXT[k];
    out[n + e] = '\0';
    return true;
}

/* 1.5 stage 17 (note (20)): one action at a time. While an action runs or
 * a question waits for its answer, nothing else starts: true, and the
 * reason shown (the desktop's dialog for the desktop's, Files' status line
 * for Files'), nothing else changed. A drop, the start of a desktop drag
 * and every action ask here before they set the action's items. */
#define FA_MSG_BUSY "Another action is still running. Try again when it ends."
#define FA_MSG_ASKING "Files is waiting for an answer. Answer its question first."
#define FA_MSG_YES_BUSY "Nothing was done: another action is still running. Try again when it ends."

static bool fa_one_action_refused(bool desk)
{
    bool busy = fa_job != FA_JOB_NONE;
    if (!busy && fa_ask == FA_ASK_NONE)
        return false;
    klogf("Files: refused: %s (one action at a time)\n", busy ? "an action is running" : "a question waits for its answer");
    if (fa_env.logging)
        kserialf("files: refused %s\n", busy ? "busy" : "asking");
    if (desk)
        fa_dlg_message(busy ? FA_MSG_BUSY : FA_MSG_ASKING);
    else
        fa_status(busy ? FA_MSG_BUSY : FA_MSG_ASKING, true);
    return true;
}

/* 1.5 stage 17 (note (20) (f)): Files' keys that start an action or change
 * the items: F2, Delete (with or without Shift), Ctrl+X, Ctrl+C, Ctrl+V. */
static bool fa_action_key(const struct key_event *e)
{
    if (e->flags & KEY_ALT)
        return false;
    if (!(e->flags & KEY_CTRL))
        return e->keycode == KEY_F2 || e->keycode == KEY_DELETE;
    if (e->keycode != KEY_CHAR || (e->flags & KEY_SHIFT))
        return false;
    char c = e->ascii;
    if (c >= 1 && c <= 26)
        c = (char)(c + 'a' - 1);        /* a control code, as conskeys.c reads it */
    if (c >= 'A' && c <= 'Z')
        c = (char)(c + 'a' - 'A');
    return c == 'x' || c == 'c' || c == 'v' || c == 'z' || c == 'y';    /* 1.6 stage 3: Ctrl+Z, Ctrl+Y */
}

static void fa_job_begin(enum fa_job j, bool all)
{
    fa_job = j;
    fa_step = FA_ST_ITEM;
    fa_jnext = fa_jitem = 0;
    fa_jdone = fa_junknown = fa_jk = fa_jdirs_made = 0;
    fa_jtaken = 0;
    fa_joff = 0;
    fa_jall = all;
    fa_jinfo_made = false;
    fa_jdrag = false;                   /* 1.5 stage 14b: a drop sets it after this */
    if (j == FA_JOB_PASTE && fa_m) {    /* 1.6a S3b: a move's guard and counts start clear */
        fa_u->mchanged = fa_u->kept_n = fa_u->mkept = 0;
        fa_u->na[0] = '\0';           /* finding 2: no name from an earlier action */
        fa_u->kept_changed = fa_u->kept_partial = false;
        fa_u->gon = fa_u->gstrict = fa_u->gforeign = fa_u->aside = fa_u->tmp_made = false;
        fa_u->mskip = 0;                /* 1.6a S3c */
        fa_u->mheld = false;
    }
    fa_working();
}

/* 1.6a S3c: the paste's current clipboard item skipped (changed, or its
 * name taken): kept in the cut at the end (a drop's items are not the
 * clipboard's). */
static void fa_skip_mark(void)
{
    if (!fa_jdrag && fa_jnext >= 1 && fa_jnext <= FILES_CLIP_MAX)
        fa_u->mskip |= (uint64_t)1 << (fa_jnext - 1);
}

static void fa_dlg_message(const char *text);   /* 1.5 stage 15b: the desktop's dialog, below */

/* The action's end: the folder read again (an action's message kept).
 * 1.5 stage 15b: the desktop reads its folder again after every action
 * (C7: "a Files action ends"); an action of the desktop's (or into the
 * Desktop folder from it) shows its message in the desktop's dialog;
 * Files reads its folder again only while its window is open. */
static void fa_job_end(bool keep)
{
    bool desk = fa_jdesk || fa_jdesk_dst;
    /* 1.6 stage 3: the action's undo record ends (also a partial one); one
     * too large to remember says so (Q2), unless an error is shown. */
    if (fa_undo_commit() == UNDO_C_TOO_LARGE && !fa_m->view.status_error) {
        fa_status(FA_MSG_TOO_LARGE, true);
        keep = true;
    }
    fa_job = FA_JOB_NONE;
    fa_step = FA_ST_ITEM;
    fa_jdrag = false;                   /* 1.5 stage 14b */
    fa_jdesk = fa_jdesk_dst = false;
    fa_dwant = true;
    if (fa_d && fa_d->lay_drop)
        fa_d->lay_drop_end = true;      /* 1.6a D1: the drop's places until the next reading ends */
    if (desk && keep && fa_m->view.status_error) {
        fa_dlg_message(fa_m->status);
        keep = false;
    }
    fa_keep_status = keep;
    if (!fa_env.files->open) {
        fa_keep_status = false;
        return;
    }
    fa_copy(fa_m->scratch2, sizeof(fa_m->scratch2), fa_m->path);
    fa_read(fa_m->scratch2);
}

/* V1 (data safety): Files' own half-made copy that could not be removed,
 * when it is the icon places' file (0) or the settings' (1): as it was
 * left; while the file there is still exactly that, a save neither judges,
 * copies nor replaces it (it is not the user's damaged file, and would use
 * up one of the copies' nine names, R-28). */
static struct undo_ident fa_left[2];

static bool fa_is_left(uint32_t k, const struct undo_ident *at)
{
    return fa_left[k].kind != FILES_K_NONE && undo_same_exact(at, &fa_left[k]);
}

/* Files' own file at path (what: for the log) could not be removed (r):
 * left, logged, and remembered when it is one of the two. */
static void fa_left_note(const char *path, int r, const char *what)
{
    static const char *const own[2] = { DESK_LAYOUT_FILE, SETTINGS_FILE };
    char rb[24];
    klogf("Files: the %s %s could not be removed (%s): left as it is\n", what, path, fa_reason(r, rb, sizeof(rb)));
    for (uint32_t k = 0; k < 2; k++) {
        struct undo_ident at, mine;
        fa_fs_ident(0, path, &mine);
        fa_fs_ident(0, own[k], &at);
        if (undo_same(&at, &mine))
            fa_left[k] = at;
    }
}

/* One of fa_job_clean's files removed; if it can't be (no time left
 * before the power-off, R2; an error): left and logged (1.6a S5-1: a
 * partial copy by fa_fs_unlink itself). */
static bool fa_clean_one(const char *path, const char *what)
{
    int r = fa_fs_unlink(0, path);
    if (!fa_is_copy_file(path) && r < 0 && r != -FS_ENOENT && r != -FS_EBUSY)
        fa_left_note(path, r, what);
    return r == 0;
}

/* A partial copy and an info file not yet followed by its item removed
 * (a failure, the window closed, Shut down); true if one was. */
static bool fa_job_clean(void)
{
    bool any = false;
    /* 1.6 stage 3 (S3-m20): only a file this walk made (walk.made: its
     * first chunk copied), never a name another program made meanwhile. */
    if ((fa_step == FA_ST_WALK || fa_step == FA_ST_WALK2) && fa_m->walk.copying && fa_m->walk.made) {
        any = fa_clean_one(fa_m->walk.dst, "partial copy");
        fa_m->walk.copying = fa_m->walk.made = false;
    }
    if (fa_jinfo_made) {
        any = fa_clean_one(fa_m->jinfo, "info file") || any;
        fa_jinfo_made = false;
    }
    return any;
}

static void fa_job_fail(void)
{
    fa_job_clean();
    fa_job_end(true);
}

/* 1.5 stage 15b (D2): the action's source: Files' folder shown (its list
 * items, the Trash view's if it shows), or the desktop's items (each
 * icon's selection copied to its item first; the Trash icon is no item). */
static void fa_src_files(void)
{
    fa_jf = &fa_m->folder;
    fa_ji = fa_m->items;
    fa_jn = fa_m->list.n;
    fa_jp = fa_m->path;
    fa_jdesk = false;
    fa_jtrash = fa_m->view.trash;
}

static void fa_src_desk(void)
{
    struct files_folder *f = &fa_d->folder[fa_dcur];
    for (uint32_t i = 0; i < f->n && i < FA_DESK_ITEMS; i++)
        fa_d->items[i].selected = i + 1u < fa_di.n && fa_di.sel[i + 1u];
    fa_jf = f;
    fa_ji = fa_d->items;
    fa_jn = f->n;
    fa_jp = FA_DESKTOP;
    fa_jdesk = true;
    fa_jtrash = false;
}

/* The next item: selected (or every one with fa_jall), never the note. */
static bool fa_job_next(void)
{
    for (uint32_t i = fa_jnext; i < fa_jf->n && i < fa_jn; i++)
        if (fa_jall || fa_ji[i].selected) {
            fa_jitem = i;
            fa_jnext = i + 1;
            return true;
        }
    return false;
}

/* A walk that ended without finishing: its message. */
static void fa_walk_failed(enum files_walk_result w, const char *what, const char *name)
{
    if (w == FILES_WALK_DEEP) {
        char deep[FILES_OPS_LINE_MAX];
        files_ops_deep_text(fa_m->walk.done, deep);     /* plan C5: how many items were done */
        fa_status(deep, true);
        klogf("Files: stopped: nested too deeply (more than 64 levels) after %u items\n", fa_m->walk.done);
    } else if (w == FILES_WALK_TOO_LONG) {
        fa_status("This path is too long.", true);
    } else if (w == FILES_WALK_LINK) {
        fa_name_msg("Can't copy", name, ": it is a link, and links can't be copied yet.");
    } else {
        fa_error(what, name, (int)fa_m->walk.err);
    }
}

/* One step of the walk running; true when it has finished (its result in
 * *res). */
static bool fa_walk_step(enum files_walk_result *res)
{
    *res = files_walk_step(&fa_m->walk);
    return *res != FILES_WALK_MORE;
}

/* ---- Move to Trash (C6) ---- */

static const char *const fa_trash_dirs[5] = { FILES_HOME "/.local", FILES_HOME "/.local/share", TRASH_DIR, FA_TFILES,
                                              FA_TINFO };

/* 1.5 stage 15d: the action's item fa_m->jsrc is a protected folder: its
 * message, the action stopped (what was done stays done); true. */
static bool fa_job_protected(const char *name, enum files_prot_act a)
{
    if (!files_protected(fa_m->jsrc, fa_len(fa_m->jsrc), fa_is_mount, 0))
        return false;
    char msg[FILES_OPS_LINE_MAX];
    files_protected_msg(msg, sizeof(msg), name, fa_len(name), a);
    klogf("Files: %s\n", msg);
    fa_status(msg, true);
    fa_job_fail();
    return true;
}

static void fa_step_trash(void)
{
    const char *name = files_entry_name(fa_jf, fa_jitem);
    char rb[24];
    int r;
    switch (fa_step) {
    case FA_ST_ITEM:
        if (!fa_job_next()) {
            klogf("Files: %u items moved to the Trash\n", fa_jdone);
            fa_job_end(false);
            return;
        }
        if (!fa_join(fa_m->jsrc, fa_jp, files_entry_name(fa_jf, fa_jitem))) {
            fa_status("This path is too long.", true);
            fa_job_fail();
            return;
        }
        if (fa_job_protected(files_entry_name(fa_jf, fa_jitem), FILES_PROT_DELETE))
            return;                     /* 1.5 stage 15d: never a protected folder (the menus grey it first) */
        fa_jk = 1;
        fa_step = fa_jdirs_made >= 5 ? FA_ST_SLOT : FA_ST_DIRS;
        return;
    case FA_ST_DIRS:                       /* the Trash's folders, made when first needed (D3) */
        r = fa_create(fa_trash_dirs[fa_jdirs_made], true);
        if (r == -FS_EEXIST && !fa_is_folder(0, fa_trash_dirs[fa_jdirs_made]))
            r = -FS_ENOTDIR;            /* something else has the name: never followed (rule SL) */
        if (r < 0 && r != -FS_EEXIST) {
            fa_name_msg("Can't move", name, "");
            ksnprintf(fa_m->status + fa_len(fa_m->status), FA_STATUS_MAX - fa_len(fa_m->status),
                      " to the Trash: %s.", fa_reason(r, rb, sizeof(rb)));
            fa_job_fail();
            return;
        }
        if (r == 0 && fa_jdirs_made == 4)
            klogf("Files: the Trash folders made in " TRASH_DIR "\n");
        if (++fa_jdirs_made >= 5)
            fa_step = FA_ST_SLOT;
        return;
    case FA_ST_SLOT: {                     /* a free slot: no info file and no item of that name */
        uint32_t nl = fa_jf->e[fa_jitem].name_len;
        if (fa_jk > TRASH_SLOT_MAX) {
            fa_name_msg("Can't move", name, " to the Trash: too many items with this name.");
            fa_job_fail();
            return;
        }
        if (!trash_slot_name(name, nl, fa_jk, fa_m->slot) || !fa_join(fa_m->jdst, FA_TFILES, fa_m->slot) ||
            !fa_info_path(fa_m->jinfo, fa_m->slot)) {
            fa_status("This path is too long.", true);
            fa_job_fail();
            return;
        }
        uint32_t tries = 0;
        do {
            struct vfs *v = vfs_root();
            struct vnode *n = 0;
            fd_vfs_acquire();
            r = fa_lookup_locked(fa_m->jdst, &n);
            if (r == 0)
                r = -FS_EEXIST;
            else if (r == -FS_ENOENT)
                r = vfs_create(v, v->root, fa_m->jinfo, VNODE_FILE, 0600u, 0);    /* exclusively */
            fd_vfs_release();
        } while (ext2_disk_retry(&r, &tries));
        if (r == -FS_EEXIST) {
            fa_jk++;
            return;
        }
        if (r < 0) {
            fa_name_msg("Can't move", name, "");
            ksnprintf(fa_m->status + fa_len(fa_m->status), FA_STATUS_MAX - fa_len(fa_m->status),
                      " to the Trash: %s.", fa_reason(r, rb, sizeof(rb)));
            fa_job_fail();
            return;
        }
        fa_jinfo_made = true;
        fa_step = FA_ST_WRITE;
        return;
    }
    case FA_ST_WRITE: {                    /* [Trash Info], Path=, DeletionDate= (trash_info_build) */
        struct trash_date d;
        files_ops_date(vfs_now(), &d);
        uint32_t len = trash_info_build(fa_m->jsrc, fa_len(fa_m->jsrc), &d, (char *)fa_m->info_buf, TRASH_INFO_MAX);
        uint32_t tries = 0;
        r = -FS_EINVAL;
        if (len) {
            do {
                struct vfs *v = vfs_root();
                struct vnode *n = 0;
                fd_vfs_acquire();
                r = fa_lookup_locked(fa_m->jinfo, &n);
                int64_t put = 0;
                if (r == 0)
                    put = vfs_write(v, n, 0, fa_m->info_buf, len);
                fd_vfs_release();
                if (r == 0 && put != (int64_t)len)
                    r = put < 0 ? (int)put : -FS_EIO;
            } while (ext2_disk_retry(&r, &tries));
        }
        if (r < 0) {
            fa_name_msg("Can't move", name, "");
            ksnprintf(fa_m->status + fa_len(fa_m->status), FA_STATUS_MAX - fa_len(fa_m->status),
                      " to the Trash: %s.", fa_reason(r, rb, sizeof(rb)));
            fa_job_fail();
            return;
        }
        fa_step = FA_ST_MOVE;
        return;
    }
    case FA_ST_MOVE:                       /* the item into files/ (its name never replaced) */
        r = fa_rename_free(fa_m->jsrc, fa_m->jdst);
        if (r < 0) {
            fa_name_msg("Can't move", name, "");
            ksnprintf(fa_m->status + fa_len(fa_m->status), FA_STATUS_MAX - fa_len(fa_m->status),
                      " to the Trash: %s.", fa_reason(r, rb, sizeof(rb)));
            fa_job_fail();              /* the info file removed */
            return;
        }
        fa_jinfo_made = false;
        fa_jdone++;
        if (!fa_u->hist.building)          /* 1.6 stage 3: recorded, from the folder to the Trash's files */
            fa_undo_begin(UNDO_A_TRASH, fa_jp, FA_TFILES);
        fa_undo_add(name, fa_m->slot, fa_m->jdst);
        {
            char shown[FILES_NAME_MAX + 1], slot[FILES_NAME_MAX + 1];
            ui_name_shown(name, shown, sizeof(shown));
            ui_name_shown(fa_m->slot, slot, sizeof(slot));
            klogf("Files: '%s' moved to the Trash as '%s' (info file first)\n", shown, slot);
        }
        fa_working();
        fa_step = FA_ST_ITEM;
        return;
    default:
        fa_job_fail();
        return;
    }
}

/* ---- Delete permanently (in a folder or the Trash) ---- */

static void fa_step_delete(void)
{
    const char *name = files_entry_name(fa_jf, fa_jitem);
    enum files_walk_result w;
    switch (fa_step) {
    case FA_ST_ITEM:
        if (!fa_job_next()) {
            klogf("Files: %u items deleted permanently\n", fa_jdone);
            fa_job_end(false);
            return;
        }
        name = files_entry_name(fa_jf, fa_jitem);
        if (!fa_join(fa_m->jsrc, fa_jtrash ? FA_TFILES : fa_jp, name) ||
            (fa_jtrash && !fa_info_path(fa_m->jinfo, name)) ||
            !files_walk_start(&fa_m->walk, &fa_fs, FILES_WALK_DELETE, fa_m->jsrc, fa_m->jsrc)) {
            fa_status("This path is too long.", true);
            fa_job_fail();
            return;
        }
        if (!fa_jtrash && fa_job_protected(name, FILES_PROT_DELETE))
            return;                     /* 1.5 stage 15d */
        fa_step = FA_ST_WALK;
        return;
    case FA_ST_WALK:                       /* a link removed as an entry, never followed */
        if (!fa_walk_step(&w))
            return;
        if (w != FILES_WALK_DONE) {
            fa_walk_failed(w, "Can't delete", name);
            fa_job_fail();
            return;
        }
        fa_step = fa_jtrash ? FA_ST_UNINFO : FA_ST_ITEM;
        if (!fa_jtrash)
            goto deleted;
        return;
    case FA_ST_UNINFO:
        fa_fs_unlink(0, fa_m->jinfo);   /* none there: nothing to remove */
        fa_step = FA_ST_ITEM;
        goto deleted;
    default:
        fa_job_fail();
        return;
    }
deleted:
    fa_jdone++;
    {
        char shown[FILES_NAME_MAX + 1];
        ui_name_shown(name, shown, sizeof(shown));
        klogf("Files: '%s' deleted permanently\n", shown);
    }
    fa_working();
}

/* ---- Paste (copy, or move: a rename on one filesystem, else a copy and
 * a delete; C5, rule SL) ---- */

/* files_unique_name's test: the name is taken in Paste's target folder (or
 * the folder ctx names). */
static bool fa_taken_in(void *ctx, const char *name)
{
    const char *dir = ctx ? (const char *)ctx : fa_m->jdir;
    if (!fa_join(fa_m->scratch, dir, name))
        return true;
    return fa_exists(0, fa_m->scratch);
}

/* 1.6 stage 3: a move's item done (jsrc moved to jdst, named fa_m->slot):
 * recorded; the record begun at the first item, from the item's folder
 * to Paste's target (every item of one move comes from one folder; one
 * that does not is not recorded). 1.6a S3b: the record's own source
 * folder is compared (undo_building_src; fa_u->tmp is the move's
 * temporary name now); a record too large to keep compares nothing (it
 * is not recorded). */
static void fa_undo_moved(void)
{
    uint32_t sl = fa_len(fa_m->jsrc), parl = files_ops_parent_len(fa_m->jsrc, sl);
    uint32_t off = files_ops_name_off(fa_m->jsrc, sl);
    char saved = fa_m->jsrc[parl];
    fa_m->jsrc[parl] = '\0';
    const char *s = parl ? fa_m->jsrc : "/";
    bool ok = true;
    if (!fa_u->hist.building) {
        fa_undo_begin(UNDO_A_MOVE, s, fa_m->jdir);
    } else {
        uint32_t bl = 0, l = fa_len(s);
        const char *b = undo_building_src(&fa_u->hist, &bl);
        ok = !b || bl == l;             /* no record (too large to keep): nothing is kept anyway */
        for (uint32_t i = 0; b && ok && i < l; i++)
            ok = b[i] == s[i];
    }
    fa_m->jsrc[parl] = saved;
    if (ok)
        fa_undo_add(fa_m->jsrc + off, fa_m->slot, fa_m->jdst);
}

/* 1.6a S3b: a move across filesystems (below, with undo's machinery). */
static void fa_move_start(const char *name);
static void fa_move_copy(const char *name);
static void fa_move_del(const char *name);
static void fa_move_finish(void);

static void fa_step_paste(void)
{
    uint32_t sl = fa_len(fa_m->jsrc), off = files_ops_name_off(fa_m->jsrc, sl);
    const char *name = fa_m->jsrc + off;
    enum files_walk_result w;
    switch (fa_step) {
    case FA_ST_ITEM: {
        /* 1.5 stage 14b: a drop takes the selected items of the folder
         * shown (fa_job_next), a paste the clipboard's paths. */
        if (fa_jdrag ? !fa_job_next() : fa_jnext >= fa_m->clip.n) {
            klogf("Files: %s %u items into %s (%s)\n", fa_jdrag ? "dropped" : "pasted", fa_jdone, fa_m->jdir,
                  fa_jmove ? "move" : "copy");
            if (fa_jmove && !fa_jdrag) {
                /* A cut is pasted once; 1.6a S3c (finding 11): the items
                 * skipped (changed, or their name taken) stay in it, only
                 * those; none skipped: it is cleared. */
                uint32_t kept = files_clip_keep(&fa_m->clip, fa_u->mskip);
                fa_clip_changed();      /* 1.6a R3 */
                if (kept)
                    klogf("Files: the cut is kept: %u items were not moved (paste again to retry them)\n", kept);
            }
            if (fa_u->mchanged || fa_u->kept_n) {
                fa_move_finish();       /* 1.6a S3b: items skipped or copies kept: a message until OK */
                return;
            }
            if (fa_jtaken) {            /* 1.6 stage 3 (the owner's decision A): said when the action ends */
                char msg[FILES_OPS_LINE_MAX];
                ksnprintf(msg, sizeof(msg), "%u %s skipped: an item with the same name appeared during the copy.",
                          fa_jtaken, fa_jtaken == 1 ? "item" : "items");
                fa_status(msg, true);
                fa_keep_status = true;
            }
            fa_job_end(fa_keep_status);
            return;
        }
        uint32_t pl = 0;
        if (fa_jdrag) {
            if (!fa_join(fa_m->jsrc, fa_jp, files_entry_name(fa_jf, fa_jitem))) {
                fa_status("This path is too long.", true);
                fa_job_fail();
                return;
            }
            pl = fa_len(fa_m->jsrc);
        } else {
            const char *p = files_clip_path(&fa_m->clip, fa_jnext++, &pl);
            if (!p || pl == 0 || pl > FILES_PATH_MAX)
                return;
            for (uint32_t i = 0; i < pl; i++)
                fa_m->jsrc[i] = p[i];
            fa_m->jsrc[pl] = '\0';
        }
        off = files_ops_name_off(fa_m->jsrc, pl);
        name = fa_m->jsrc + off;
        if (fa_jmove && fa_job_protected(name, FILES_PROT_MOVE))
            return;                     /* 1.5 stage 15d: a protected folder is copied, never moved */
        uint32_t dl = fa_len(fa_m->jdir);
        if (files_ops_into_itself(fa_m->jsrc, pl, fa_m->jdir, dl)) {
            fa_name_msg("Can't paste", name, " into itself.");
            fa_job_fail();
            return;
        }
        uint32_t parl = files_ops_parent_len(fa_m->jsrc, pl);
        bool here = parl == dl;
        for (uint32_t i = 0; here && i < dl; i++)
            here = fa_m->jsrc[i] == fa_m->jdir[i];
        if (here && fa_jmove)
            return;                     /* cut and pasted where it is: nothing to do */
        enum files_kind k = fa_fs_lstat(0, fa_m->jsrc);
        if (k == FILES_K_NONE || k == FILES_K_ERROR) {
            fa_error("Can't paste", name, k == FILES_K_NONE ? -FS_ENOENT : -FS_EIO);
            fa_job_fail();
            return;
        }
        char saved = fa_m->jsrc[parl];
        fa_m->jsrc[parl] = '\0';
        bool same = fa_same_fs(parl ? fa_m->jsrc : "/", fa_m->jdir);
        fa_m->jsrc[parl] = saved;
        if (fa_jmove && same) {
            fa_jk = 1;                  /* a rename (a link moved as a link) */
            fa_step = FA_ST_RENAME;
            return;
        }
        if (k == FILES_K_LINK) {
            fa_name_msg("Can't copy", name, ": it is a link, and links can't be copied yet.");
            fa_job_fail();
            return;
        }
        uint32_t nl = fa_len(name);
        if (!files_unique_name(name, nl, k == FILES_K_DIR, FILES_VARIANT_NUMBER, fa_taken_in, 0, fa_m->slot)) {
            fa_name_msg("Can't paste", name, ": too many items with this name.");
            fa_job_fail();
            return;
        }
        if (!fa_join(fa_m->jdst, fa_m->jdir, fa_m->slot)) {
            fa_status("This path is too long.", true);
            fa_job_fail();
            return;
        }
        if (fa_jmove) {
            fa_move_start(name);        /* 1.6a S3b: copied under a hidden name, checked, then the source */
            return;
        }
        if (!files_walk_start(&fa_m->walk, &fa_fs, FILES_WALK_COPY, fa_m->jsrc, fa_m->jdst)) {
            fa_status("This path is too long.", true);
            fa_job_fail();
            return;
        }
        fa_step = FA_ST_WALK;
        return;
    }
    case FA_ST_RENAME: {
        int r = -FS_EEXIST;
        if (fa_jk <= FILES_VARIANT_MAX) {
            bool folder = fa_fs_lstat(0, fa_m->jsrc) == FILES_K_DIR;
            uint32_t vl = files_name_variant(name, fa_len(name), folder, FILES_VARIANT_NUMBER, fa_jk, fa_m->slot);
            if (vl && fa_join(fa_m->jdst, fa_m->jdir, fa_m->slot))
                r = fa_rename_free(fa_m->jsrc, fa_m->jdst);
        }
        if (r == -FS_EEXIST && fa_jk < FILES_VARIANT_MAX) {
            fa_jk++;
            return;
        }
        if (r < 0) {
            if (r == -FS_EEXIST)
                fa_name_msg("Can't paste", name, ": too many items with this name.");
            else
                fa_error("Can't paste", name, r);
            fa_job_fail();
            return;
        }
        fa_jdone++;
        fa_undo_moved();                /* 1.6 stage 3 */
        fa_working();
        fa_step = FA_ST_ITEM;
        return;
    }
    case FA_ST_WALK:
        if (!fa_walk_step(&w))
            return;
        if (w == FILES_WALK_ERROR && fa_m->walk.err == -FS_EEXIST) {
            /* 1.6 stage 3 (the owner's decision A): a name the copy was to
             * make appeared meanwhile (another program made it): that item
             * left as it is, never removed; this item skipped (a move keeps
             * its source), the next one goes on. */
            char shown[FILES_NAME_MAX + 1];
            ui_name_shown(name, shown, sizeof(shown));
            klogf("Files: paste: '%s' skipped: an item with its name appeared during the copy; left as it is\n", shown);
            fa_jtaken++;
            fa_skip_mark();             /* 1.6a S3c (a copy's clipboard is never changed) */
            fa_step = FA_ST_ITEM;
            return;
        }
        if (w != FILES_WALK_DONE) {
            fa_walk_failed(w, "Can't paste", name);
            fa_job_fail();
            return;
        }
        if (fa_m->walk.links_skipped) {
            /* Links inside were left (rule SL). */
            fa_name_msg("Can't copy", fa_m->walk.link_name, ": it is a link, and links can't be copied yet.");
            fa_keep_status = true;
            fa_jdone++;
            fa_step = FA_ST_ITEM;
            return;
        }
        fa_jdone++;                     /* a copy (1.6a S3b: a move across filesystems is FA_ST_MCOPY's) */
        fa_working();
        fa_step = FA_ST_ITEM;
        return;
    case FA_ST_MCOPY:                      /* 1.6a S3b: the move's copy under its hidden name */
        fa_move_copy(name);
        return;
    case FA_ST_MDEL:                       /* 1.6a S3b: its source, under its hidden name, after the checked copy */
        fa_move_del(name);
        return;
    default:
        fa_job_fail();
        return;
    }
}

/* ---- Restore (C6, rule SL) ---- */

static void fa_ask_open(enum fa_ask kind, enum files_question q, const char *name, uint32_t n, const char *folder,
                        bool by_key);

static void fa_step_restore(void)
{
    const char *name = files_entry_name(&fa_m->folder, fa_jitem);
    int r;
    switch (fa_step) {
    case FA_ST_ITEM:
        if (!fa_job_next()) {
            klogf("Files: %u items restored, %u without a known original location\n", fa_jdone, fa_junknown);
            if (fa_junknown) {
                ksnprintf(fa_m->status, FA_STATUS_MAX,
                          "%u items can't be restored: their original location is unknown.", fa_junknown);
                fa_m->view.status_error = true;
            }
            fa_job_end(fa_junknown > 0);
            return;
        }
        if (!fa_m->restorable[fa_jitem]) {
            fa_junknown++;
            return;
        }
        name = files_entry_name(&fa_m->folder, fa_jitem);
        if (!fa_join(fa_m->jsrc, FA_TFILES, name) || !fa_info_path(fa_m->jinfo, name)) {
            fa_junknown++;
            return;
        }
        fa_joff = 0;
        fa_step = FA_ST_INFO;
        return;
    case FA_ST_INFO: {                     /* the info file again, through the parser only */
        struct vfs *v = vfs_root();
        struct vnode *n = 0;
        uint64_t size = 0;
        int64_t got = 0;
        fd_vfs_acquire();
        r = fa_lookup_locked(fa_m->jinfo, &n);
        if (r == 0 && (n->type != VNODE_FILE || vnode_is_link(n)))
            r = -FS_EINVAL;
        if (r == 0) {
            size = n->size;
            if (size <= TRASH_INFO_MAX && fa_joff < size) {
                uint64_t want = size - fa_joff;
                if (want > FA_CHUNK)
                    want = FA_CHUNK;
                got = vfs_read(v, n, fa_joff, fa_m->info_buf + fa_joff, want);
                if (got < 0)
                    r = (int)got;
            }
        }
        fd_vfs_release();
        if (r == 0 && size <= TRASH_INFO_MAX && got > 0 && fa_joff + (uint64_t)got < size) {
            fa_joff += (uint64_t)got;
            return;
        }
        uint64_t have = fa_joff + (uint64_t)(got > 0 ? got : 0);
        if (r < 0 || size > TRASH_INFO_MAX ||
            trash_info_parse(fa_m->info_buf, (uint32_t)have, &fa_m->info) != TI_OK) {
            fa_junknown++;
            fa_step = FA_ST_ITEM;
            return;
        }
        fa_step = FA_ST_CHECK;
        return;
    }
    case FA_ST_CHECK: {                    /* every folder there a real folder, never a link */
        uint32_t at = 0;
        enum trash_restore tr = trash_restore_check(fa_m->info.path, fa_m->info.path_len, fa_trash_lstat, 0,
                                                    fa_m->scratch, &at);
        if (tr == TR_OK) {
            fa_copy(fa_m->jdst, sizeof(fa_m->jdst), fa_m->info.path);
            fa_step = FA_ST_RESTORE;
        } else if (tr == TR_MAKE_PARENTS) {
            fa_jk = at;
            fa_step = FA_ST_PARENTS;
        } else if (tr == TR_EXISTS) {
            uint32_t pl = files_ops_parent_len(fa_m->info.path, fa_m->info.path_len);
            char where[FA_LOC_MAX];
            files_ops_location(fa_m->info.path, pl, FA_LOC_MAX - 1u, where, sizeof(where));
            fa_step = FA_ST_ASKING;
            fa_ask_open(FA_ASK_EXISTS, FILES_Q_EXISTS,
                        fa_m->info.path + files_ops_name_off(fa_m->info.path, fa_m->info.path_len), 0, where, false);
        } else if (tr == TR_PARENT_NOT_FOLDER && at <= fa_m->info.path_len) {
            char folder[FILES_PATH_MAX + 1], shown[96];
            for (uint32_t i = 0; i < at; i++)
                folder[i] = fa_m->info.path[i];
            folder[at] = '\0';
            ui_name_shown(folder, shown, sizeof(shown));
            fa_name_msg("Can't restore", name, "");
            ksnprintf(fa_m->status + fa_len(fa_m->status), FA_STATUS_MAX - fa_len(fa_m->status),
                      ": %s is not a folder.", shown);
            fa_job_fail();
        } else {
            fa_error("Can't restore", name, -FS_EIO);
            fa_job_fail();
        }
        return;
    }
    case FA_ST_PARENTS: {                  /* the next missing folder made again: path[0, fa_jk) */
        uint32_t pl = files_ops_parent_len(fa_m->info.path, fa_m->info.path_len), j = fa_jk < pl ? fa_jk : pl;
        char saved = fa_m->info.path[j];
        fa_m->info.path[j] = '\0';
        r = fa_create(fa_m->info.path, true);
        fa_m->info.path[j] = saved;
        if (r < 0 && r != -FS_EEXIST) {
            fa_error("Can't restore", name, r);
            fa_job_fail();
            return;
        }
        if (j >= pl) {
            fa_step = FA_ST_CHECK;         /* checked again (rule SL), then renamed */
            return;
        }
        j++;                            /* the next folder's end */
        while (j < pl && fa_m->info.path[j] != '/')
            j++;
        fa_jk = j;
        return;
    }
    case FA_ST_RESTORE:
        r = fa_rename_free(fa_m->jsrc, fa_m->jdst);
        if (r < 0) {
            fa_error("Can't restore", name, r);
            fa_job_fail();
            return;
        }
        fa_step = FA_ST_UNINFO;
        return;
    case FA_ST_UNINFO: {
        fa_fs_unlink(0, fa_m->jinfo);
        fa_jdone++;
        char shown[FILES_NAME_MAX + 1], where[96];
        uint32_t dl = fa_len(fa_m->jdst), pl = files_ops_parent_len(fa_m->jdst, dl);
        ui_name_shown(fa_m->jdst + files_ops_name_off(fa_m->jdst, dl), shown, sizeof(shown));     /* as restored */
        fa_m->jdst[pl] = '\0';
        ui_name_shown(pl ? fa_m->jdst : "/", where, sizeof(where));
        klogf("Files: '%s' restored to %s\n", shown, where);
        fa_working();
        fa_step = FA_ST_ITEM;
        return;
    }
    default:
        return;                         /* FA_ST_ASKING: the question's answer goes on */
    }
}

/* ---- Empty Trash: every item, then every info file ---- */

static void fa_step_empty(void)
{
    enum files_walk_result w;
    uint64_t cookie = 0;
    int r;
    switch (fa_step) {
    case FA_ST_ITEM:
    case FA_ST_EFILES:
    case FA_ST_EINFO: {
        bool info = fa_step == FA_ST_EINFO;
        const char *dir = info ? FA_TINFO : FA_TFILES;
        r = fa_fs_read_dir(0, dir, &cookie, fa_m->slot);
        if (r == -FS_ENOENT)
            r = 0;                      /* no such folder: nothing in it */
        if (r < 0) {
            fa_error("Can't empty the Trash", 0, r);
            fa_job_fail();
            return;
        }
        if (r == 0) {
            if (info) {
                klogf("Files: the Trash emptied: %u items deleted\n", fa_jdone);
                fa_job_end(false);
            } else {
                fa_step = FA_ST_EINFO;
            }
            return;
        }
        if (!fa_join(fa_m->jsrc, dir, fa_m->slot) ||
            !files_walk_start(&fa_m->walk, &fa_fs, FILES_WALK_DELETE, fa_m->jsrc, fa_m->jsrc)) {
            fa_status("This path is too long.", true);
            fa_job_fail();
            return;
        }
        fa_step = info ? FA_ST_WALK2 : FA_ST_WALK;
        return;
    }
    case FA_ST_WALK:
    case FA_ST_WALK2: {
        bool info = fa_step == FA_ST_WALK2;
        if (!fa_walk_step(&w))
            return;
        if (w != FILES_WALK_DONE) {
            fa_walk_failed(w, "Can't delete", fa_m->slot);
            fa_job_fail();
            return;
        }
        if (!info) {
            fa_jdone++;
            fa_working();
        }
        fa_step = info ? FA_ST_EINFO : FA_ST_EFILES;
        return;
    }
    default:
        fa_job_fail();
        return;
    }
}

/* ---- 1.6 stage 3: undo and redo (FA_JOB_UNDO, both directions; the
 * rules in undo_core.h and docs/plans/1.6.md C3 with P11-P13) ----
 *
 * The record undone or redone is fa_u->k; its items one after the other
 * (fa_jnext). Per item: the paths (fa_m->jsrc where the item is now,
 * fa_m->jdst where it goes, fa_m->jdir the folder it goes into), then in
 * ONE hold of the VFS lock what is there is seen, undo_check decides, and
 * on GO the rename, the removal or the new item is made in the same hold
 * (nothing can change between the check and the change). A Move whose
 * item lies on another filesystem than its folder (Disk mode only, P13)
 * is copied back under a hidden temporary name in that folder, checked,
 * renamed to its name only if that name is still free, and only then is
 * the moved item deleted (the owner's rule for Q4: never a delete before
 * a checked copy under the name; a failed delete leaves two copies). */

#define FA_UNDO_TMP ".madire-undo-"
#define FA_UNDO_DEL ".madire-undo-del-"     /* F1: the moved item, renamed aside for its delete */
/* 1.6a S3b: a forward move across filesystems uses the same machinery,
 * with names of its own: its copy under ".madire-move-<k>" in the target
 * folder, its source renamed aside to ".madire-move-del-<k>" in its own. */
#define FA_MOVE_TMP ".madire-move-"
#define FA_MOVE_DEL ".madire-move-del-"
/* The owner's decision 1 (18 Dec 2026): what a move's partial copy may hold. */
#define FA_MOVE_CHECK "it may hold changes made during the move. Check it before deleting it."
enum fa_uop { FA_UOP_RENAME, FA_UOP_REMOVE, FA_UOP_MAKE };

/* 1.6a S3b: the machinery's word in the log: "move" (a Paste that moves),
 * "undo" or "redo". */
static const char *fa_x_verb(void)
{
    if (fa_job == FA_JOB_PASTE)
        return "move";
    return fa_u->redo ? "redo" : "undo";
}

/* The words of a kept copy's visible name: a temporary copy's (partial),
 * else an old copy's ("kept by undo" for undo and redo; "kept by move"
 * for what is left of a move's source, the owner's S3b brief). */
static const char *fa_x_words(bool partial)
{
    if (fa_job == FA_JOB_PASTE)
        return partial ? "partial copy by move" : "kept by move";
    return partial ? "partial copy by undo" : "kept by undo";
}

/* path is /home or under it. */
static bool fa_in_home(const char *p)
{
    return p[0] == '/' && p[1] == 'h' && p[2] == 'o' && p[3] == 'm' && p[4] == 'e' && (p[5] == '\0' || p[5] == '/');
}

/* A record's name (len bytes) into out (UNDO_NAME_MAX + 1 bytes). */
static void fa_undo_name(char *out, const char *p, uint32_t len)
{
    uint32_t i = 0;
    for (; i < len && i < UNDO_NAME_MAX; i++)
        out[i] = p[i];
    out[i] = '\0';
}

/* dst = src, field by field (no struct copy the compiler could turn into a library call). */
static void fa_ident_copy(struct undo_ident *dst, const struct undo_ident *src)
{
    dst->ino = src->ino;
    dst->size = src->size;
    dst->mtime = src->mtime;
    dst->gen = src->gen;
    dst->fs_id = src->fs_id;
    dst->kind = src->kind;
    dst->pad = 0;
}

static void fa_ident_none(struct undo_ident *id)
{
    id->ino = id->size = 0;
    id->mtime = 0;
    id->gen = 0;
    id->fs_id = 0;
    id->kind = FILES_K_NONE;
    id->pad = 0;
}

/* The folder at path (the lock held) holds an entry other than "." and "..". */
static uint32_t fa_entries_locked(const char *path)
{
    struct vfs *v = vfs_root();
    struct vnode *dir = 0;
    if (fa_lookup_locked(path, &dir) != 0 || dir->type != VNODE_DIR)
        return 0;
    for (struct vnode *e = vfs_entry_from(v, dir, 0); e; e = vfs_entry_next(v, dir, e)) {
        size_t len = 0;
        const char *nm = vfs_entry_name(v, e, &len);
        bool dots = (len == 1 && nm[0] == '.') || (len == 2 && nm[0] == '.' && nm[1] == '.');
        if (!dots)
            return 1;
    }
    return 0;
}

/* The item's name as the user knows it (the log's L3, the messages):
 * Move to Trash's original name, a new item's name, else its name where
 * it is now. */
static const char *fa_undo_shown(void)
{
    if (fa_u->action == UNDO_A_TRASH)
        return fa_u->nb;
    if (fa_u->action == UNDO_A_NEW_FOLDER || fa_u->action == UNDO_A_NEW_FILE)
        return fa_u->na;
    return fa_u->redo ? fa_u->nb : fa_u->na;
}

/* A failed call's reason, the disk's or memory's by where the item goes. */
static const char *fa_undo_reason(int r, char *buf, uint32_t size)
{
    if (r == -FS_ENOSPC)
        return ext2_disk_mounted() && fa_in_home(fa_m->jdir) ? "the disk is full" : "there is no room left in memory";
    return fa_reason(r, buf, size);
}

/*
 * ONE hold: what is at the item's place (jsrc; for a new item made again,
 * jdst), the folder it goes into (jdir) and, for a rename, whether jdst is
 * taken; undo_check's verdict; on GO the change itself, in the same hold:
 * the rename jsrc -> jdst (not made when the item and the folder are on
 * two filesystems: fa_u->xfs), the removal of jsrc (a new item's undo) or
 * the new item jdst (its redo). *item: what was seen at the place; *now:
 * the item's identity after the change (none after a removal); *res: the
 * change's result (0 if none was made).
 */
static enum undo_skip fa_undo_hold(enum fa_uop op, const struct undo_item *it, bool info_ok, bool prot,
                                   struct undo_ident *item, struct undo_ident *now, int *res)
{
    uint32_t tries = 0;
    int r;
    enum undo_skip v;
    fa_ident_none(now);
    do {
        struct undo_seen s;
        struct vnode *n = 0;
        struct vfs *vf = vfs_root();
        r = 0;
        s.taken = false;
        s.entries = 0;
        s.protected_item = prot;
        s.trash_info_ok = info_ok;
        fd_vfs_acquire();
        fa_ident_locked(op == FA_UOP_MAKE ? fa_m->jdst : fa_m->jsrc, &s.item);
        fa_ident_locked(fa_m->jdir, &s.folder);
        if (op == FA_UOP_RENAME)
            s.taken = fa_lookup_locked(fa_m->jdst, &n) != -FS_ENOENT;  /* an error counts as taken */
        if (op == FA_UOP_REMOVE && s.item.kind == FILES_K_DIR)
            s.entries = fa_entries_locked(fa_m->jsrc);
        v = undo_check((enum undo_action)fa_u->action, fa_u->redo, it, &fa_u->want, &s);
        fa_ident_copy(item, &s.item);
        fa_u->xfs = v == UNDO_GO && op == FA_UOP_RENAME && s.item.fs_id != s.folder.fs_id;
        if (v == UNDO_GO && !fa_u->xfs) {
            bool folder = fa_u->action == UNDO_A_NEW_FOLDER;
            if (op == FA_UOP_RENAME)
                r = vfs_rename(vf, vf->root, fa_m->jsrc, vf->root, fa_m->jdst);
            else if (op == FA_UOP_REMOVE)
                r = s.item.kind == FILES_K_DIR ? vfs_rmdir(vf, vf->root, fa_m->jsrc)
                                               : vfs_unlink(vf, vf->root, fa_m->jsrc);
            else
                r = vfs_create(vf, vf->root, fa_m->jdst, folder ? VNODE_DIR : VNODE_FILE, folder ? 0755u : 0644u, 0);
            if (r == 0 && op != FA_UOP_REMOVE)
                fa_ident_locked(fa_m->jdst, now);
        }
        fd_vfs_release();
    } while (ext2_disk_retry(&r, &tries));
    *res = r;
    return v;
}

static void fa_undo_finish(bool from_stop);

/* The item skipped (L3), the next one. */
static void fa_undo_skip(enum undo_skip v)
{
    char shown[FILES_NAME_MAX + 1];
    undo_mark(&fa_u->hist, fa_u->k, fa_jnext, false, 0);
    fa_u->skipped++;
    ui_name_shown(fa_undo_shown(), shown, sizeof(shown));
    klogf("Files: %s: skipped '%s' (%s)\n", fa_u->redo ? "redo" : "undo", shown, undo_skip_text(v));
    fa_jnext++;
    fa_step = FA_ST_ITEM;
}

/* The item done (its identity now `now`), the next one. */
static void fa_undo_done(const struct undo_ident *now)
{
    undo_mark(&fa_u->hist, fa_u->k, fa_jnext, true, now);
    fa_u->done++;
    fa_jdone++;
    fa_jnext++;
    fa_working();
    fa_step = FA_ST_ITEM;
}

/* The undo stops at the item (a call failed: disk full, read-only, an I/O
 * error): the items done stay done, the others stay to undo (Q3). */
static void fa_undo_stop(const char *why)
{
    fa_copy(fa_u->why, sizeof(fa_u->why), why);
    fa_u->stopped = true;
    fa_undo_finish(false);
}

static void fa_undo_stop_err(int r)
{
    char rb[24];
    fa_undo_stop(fa_undo_reason(r, rb, sizeof(rb)));
}

/* A hold's outcome for the item. */
static void fa_undo_outcome(enum undo_skip v, int r, const struct undo_ident *now)
{
    if (v != UNDO_GO)
        fa_undo_skip(v);
    else if (r < 0)
        fa_undo_stop_err(r);
    else
        fa_undo_done(now);
}

/* F1 (b), the owner's decision of 2026-12-17: from renamed to
 * "<name> (kept by undo)" in folder dir (its own folder), else
 * "<name> (kept by undo 2)", "(kept by undo 3)"...: the first name free,
 * never over anything (fa_rename_free); a name too long for the words is
 * cut first (whole characters). True: dir is now the path it is kept as;
 * false: from keeps its name, dir as it was. Never deleted later. words:
 * "kept by undo", or "partial copy by undo" (R3: a temporary copy). */
static bool fa_undo_keep(const char *from, char *dir, const char *name, const char *words,
                         const struct undo_ident *want)
{
    uint32_t dl = fa_len(dir), nl = fa_len(name);
    for (uint32_t k = 1; k <= FILES_VARIANT_MAX && !fa_late(); k++) {       /* 1.6a S4c-2 (R2): the stop's limit */
        char sfx[40];
        if (k == 1)
            ksnprintf(sfx, sizeof(sfx), " (%s)", words);
        else
            ksnprintf(sfx, sizeof(sfx), " (%s %u)", words, k);
        uint32_t sl = fa_len(sfx), cut = nl;
        if (cut + sl > FILES_NAME_MAX) {
            cut = FILES_NAME_MAX - sl;
            while (cut && ((uint8_t)name[cut] & 0xC0u) == 0x80u)
                cut--;                  /* never inside a character */
        }
        if (dl + 1u + cut + sl > FILES_PATH_MAX)
            return false;
        dir[dl] = '/';
        for (uint32_t i = 0; i < cut; i++)
            dir[dl + 1u + i] = name[i];
        for (uint32_t i = 0; i <= sl; i++)
            dir[dl + 1u + cut + i] = sfx[i];
        int r = fa_rename_free_same(from, dir, want);   /* 1.6a S3b: only the item it was */
        if (r == 0)
            return true;
        dir[dl] = '\0';
        if (r != -FS_EEXIST)
            return false;
    }
    return false;
}

/* R2, R3, R5 (the owner's decision of 2026-12-17): a copy kept (an old
 * copy, or a partial temporary copy) counted for the message; the first
 * one's line: its name and folder, or, when that line would be cut, its
 * name and where the full path is. */
static void fa_undo_kept_note(const char *path, bool partial, bool changed)
{
    if (fa_u->kept_n++)
        return;
    fa_u->kept_changed = changed;
    fa_u->kept_partial = partial;
    uint32_t len = fa_len(path), no = files_ops_name_off(path, len), fl = files_ops_parent_len(path, len);
    const char *what = partial ? "A partial copy" : "The old copy";
    char shown[FILES_NAME_MAX + 1], fold[FILES_OPS_LINE_MAX];
    ui_name_shown(path + no, shown, sizeof(shown));
    if (partial && fa_job == FA_JOB_PASTE) {
        /* 1.6a S3b (the owner's decision 1, 18 Dec 2026): a move's partial
         * copy may hold another program's change: check it before deleting. */
        uint32_t mneed = fa_len("Kept '' in : " FA_MOVE_CHECK) + fa_len(shown) + fl;
        if (fl && mneed < sizeof(fa_u->kept_line)) {
            for (uint32_t i = 0; i < fl; i++)
                fold[i] = path[i];
            fold[fl] = '\0';
            ksnprintf(fa_u->kept_line, sizeof(fa_u->kept_line), "Kept '%s' in %s: " FA_MOVE_CHECK, shown, fold);
        } else {
            ksnprintf(fa_u->kept_line, sizeof(fa_u->kept_line), "Kept '%s': " FA_MOVE_CHECK, shown);
        }
        return;
    }
    uint32_t need = fa_len(what) + fa_len(" is kept as '' in .") + fa_len(shown) + fl;
    if (fl && need < sizeof(fa_u->kept_line)) {
        for (uint32_t i = 0; i < fl; i++)
            fold[i] = path[i];
        fold[fl] = '\0';
        ksnprintf(fa_u->kept_line, sizeof(fa_u->kept_line), "%s is kept as '%s' in %s.", what, shown, fold);
    } else {
        ksnprintf(fa_u->kept_line, sizeof(fa_u->kept_line), "%s is kept as '%s' (full path: dmesg).", what, shown);
    }
}

/* The temporary copy back removed (a skip, a failure, a stop): it is the
 * undo's own (made exclusively under a free hidden name; fa_u->tmp_made
 * only once the walk made it). F2 (the owner's decision of 2026-12-17):
 * deleted only if nothing else changed its filesystem since the copy
 * began (the guard counted the copy's own changes; the delete refuses at
 * the first other change): else it is kept whole, under a visible name in
 * its folder, "<name> (partial copy by undo)" (R3: it may not be whole;
 * fa_undo_keep), counted for the message, never deleted with another
 * program's items. 1.6a S4c-2 (R2, the owner's condition): before the
 * power-off or the restart only until the stop's limit (fa_end_at): the
 * rest of the copy is left then, and logged. */
static void fa_undo_rm_tmp(void)
{
    if (!fa_m || !fa_u->tmp_made)
        return;
    fa_u->tmp_made = false;
    /* 1.6a S3b: already gone (a file's failed copy removes itself): nothing
     * to do; not the item the copy made (finding 1: another program put
     * its own under the temporary name): left as it is, never deleted,
     * renamed or called a partial copy. */
    struct undo_ident at;
    fd_vfs_acquire();
    fa_ident_locked(fa_u->tmp, &at);
    fd_vfs_release();
    if (at.kind == FILES_K_NONE || !fa_u->ctop_on || !undo_same(&at, &fa_u->ctop)) {
        fa_u->gon = false;
        if (at.kind != FILES_K_NONE)
            klogf("Files: %s: the temporary name %s holds an item this %s did not make; left as it is\n", fa_x_verb(),
                  fa_u->tmp, fa_x_verb());
        return;
    }
    enum files_walk_result w = FILES_WALK_ERROR;
    if (!fa_u->gforeign) {
        fa_u->gstrict = true;
        if (files_walk_start(&fa_m->walk, &fa_fs, FILES_WALK_DELETE, fa_u->tmp, fa_u->tmp))
            w = FILES_WALK_MORE;
        while (w == FILES_WALK_MORE && !fa_late())
            if (!fa_opt_stophold || !fa_end_at)     /* the test option: a removal that never ends */
                w = files_walk_step(&fa_m->walk);
    }
    bool foreign = fa_u->gforeign;
    fa_u->gon = false;
    if (w == FILES_WALK_DONE)
        return;
    const char *verb = fa_x_verb();
    if (foreign) {
        /* 1.6a S3b: the kept name built in scratch (a move's jdir, its
         * target folder, is needed for its next items). */
        uint32_t dl = fa_len(fa_m->jdst), no = files_ops_name_off(fa_m->jdst, dl);
        fa_copy(fa_m->scratch, sizeof(fa_m->scratch), fa_m->jdir);
        if (fa_undo_keep(fa_u->tmp, fa_m->scratch, fa_m->jdst + no, fa_x_words(true), &fa_u->ctop)) {
            if (fa_job == FA_JOB_PASTE)     /* the owner's decision 1: the move's wording */
                klogf("Files: move: the temporary copy is kept as '%s' (its filesystem changed meanwhile): %s\n",
                      fa_m->scratch, FA_MOVE_CHECK);
            else
                klogf("Files: %s: the temporary copy is kept as '%s' (its filesystem changed meanwhile)\n", verb,
                      fa_m->scratch);
            fa_undo_kept_note(fa_m->scratch, true, true);
            return;
        }
        klogf("Files: %s: the temporary copy %s is left as it is (its filesystem changed meanwhile)\n", verb,
              fa_u->tmp);
        fa_undo_kept_note(fa_u->tmp, true, true);
        return;
    }
    if (fa_late()) {                    /* 1.6a S4c-2 (R2) */
        klogf("Files: %s: no time was left to remove the temporary copy %s (%s): left as it is\n", verb, fa_u->tmp,
              fa_end_why);
        return;
    }
    klogf("Files: %s: the temporary copy %s could not be removed (error %d)\n", verb, fa_u->tmp,
          (int)(fa_m->walk.err < 0 ? -fa_m->walk.err : fa_m->walk.err));
}

/* Move to Trash's redo: the info file first (exclusively, as Move to
 * Trash makes it), then the item into the Trash's slot in one hold; the
 * info file removed again if the item does not go. */
static void fa_undo_trash_redo(const struct undo_item *it, bool prot)
{
    uint32_t tries = 0;
    int r;
    do {
        struct vfs *v = vfs_root();
        fd_vfs_acquire();
        r = vfs_create(v, v->root, fa_m->jinfo, VNODE_FILE, 0600u, 0);     /* exclusively */
        fd_vfs_release();
    } while (ext2_disk_retry(&r, &tries));
    if (r == -FS_EEXIST) {
        fa_undo_skip(UNDO_SKIP_TAKEN);
        return;
    }
    if (r < 0) {
        fa_undo_stop_err(r);
        return;
    }
    struct trash_date d;
    files_ops_date(vfs_now(), &d);
    uint32_t len = trash_info_build(fa_m->jsrc, fa_len(fa_m->jsrc), &d, (char *)fa_m->info_buf, TRASH_INFO_MAX);
    r = -FS_EINVAL;
    tries = 0;
    if (len) {
        do {
            struct vfs *v = vfs_root();
            struct vnode *n = 0;
            fd_vfs_acquire();
            r = fa_lookup_locked(fa_m->jinfo, &n);
            int64_t put = 0;
            if (r == 0)
                put = vfs_write(v, n, 0, fa_m->info_buf, len);
            fd_vfs_release();
            if (r == 0 && put != (int64_t)len)
                r = put < 0 ? (int)put : -FS_EIO;
        } while (ext2_disk_retry(&r, &tries));
    }
    if (r < 0) {
        fa_fs_unlink(0, fa_m->jinfo);
        fa_undo_stop_err(r);
        return;
    }
    struct undo_ident item, now;
    enum undo_skip v = fa_undo_hold(FA_UOP_RENAME, it, true, prot, &item, &now, &r);
    if (v != UNDO_GO || r < 0 || fa_u->xfs) {
        fa_fs_unlink(0, fa_m->jinfo);
        if (v == UNDO_GO && fa_u->xfs)
            v = UNDO_SKIP_CHANGED;      /* the Trash on another filesystem: never copied */
    }
    fa_undo_outcome(v, r, &now);
}

/* A Move's item on another filesystem than its folder: the copy back
 * begins, under the first free hidden name ".madire-undo-<k>" there. */
static void fa_undo_xfs_start(const struct undo_ident *item)
{
    fa_ident_copy(&fa_u->before, item);
    fa_u->changes = fa_fs_changes(item->fs_id);
    bool found = false;
    for (uint32_t k = 1; k <= TRASH_SLOT_MAX && !found; k++) {
        ksnprintf(fa_m->slot, sizeof(fa_m->slot), FA_UNDO_TMP "%u", k);
        found = fa_join(fa_u->tmp, fa_m->jdir, fa_m->slot) && !fa_exists(0, fa_u->tmp);
    }
    fa_u->tmp_made = fa_u->ctop_on = false;
    if (!found || !files_walk_start(&fa_m->walk, &fa_fs, FILES_WALK_COPY, fa_m->jsrc, fa_u->tmp)) {
        fa_undo_stop(found ? "the path is too long" : "no temporary name is free");
        return;
    }
    /* F2: the copy's own changes counted on its filesystem (fa_undo_rm_tmp). */
    struct undo_ident at;
    fa_fs_ident(0, fa_m->jdir, &at);
    fd_vfs_acquire();
    fa_ug_on_locked(at.fs_id, false);
    fd_vfs_release();
    fa_step = FA_ST_UCOPY;
}

static void fa_undo_xfs_kept(const char *why, bool changed);

/* F1: the moved item fa_m->jsrc renamed aside, to the first free hidden
 * name ".madire-undo-del-<k>" in its folder (the same filesystem), its
 * path in fa_u->tmp; the lock held; 0, or why not (it keeps its name; R4):
 * -FS_EEXIST: no hidden name free; -FS_ENAMETOOLONG; the error. */
static int fa_undo_aside_locked(void)
{
    uint32_t sl = fa_len(fa_m->jsrc), pl = files_ops_parent_len(fa_m->jsrc, sl);
    const char *pre = fa_job == FA_JOB_PASTE ? FA_MOVE_DEL : FA_UNDO_DEL;   /* 1.6a S3b: a move's own name */
    if (pl == 0 || pl + 1u + fa_len(pre) + 1u + 4u > FILES_PATH_MAX)
        return -FS_ENAMETOOLONG;
    for (uint32_t i = 0; i < pl; i++)
        fa_u->tmp[i] = fa_m->jsrc[i];
    struct vfs *v = vfs_root();
    for (uint32_t k = 1; k <= TRASH_SLOT_MAX; k++) {
        ksnprintf(fa_u->tmp + pl, FILES_PATH_MAX + 1u - pl, "/%s%u", pre, k);
        struct vnode *n = 0;
        int r = fa_lookup_locked(fa_u->tmp, &n);
        if (r == -FS_ENOENT)
            return vfs_rename(v, v->root, fa_m->jsrc, v->root, fa_u->tmp);
        if (r < 0)
            return r;
    }
    return -FS_EEXIST;
}

/* One step of the copy back. */
static void fa_undo_xfs_copy(void)
{
    enum files_walk_result w;
    bool end = fa_walk_step(&w);
    /* The copy is the undo's own once the walk made its top item: a
     * folder at its first step, a file once it has bytes or ends. */
    if (fa_m->walk.depth > 0 || fa_m->walk.made || (end && w == FILES_WALK_DONE))
        fa_u->tmp_made = true;
    if (!end)
        return;
    char rb[24];
    if (w == FILES_WALK_ERROR && fa_m->walk.err == -FS_EEXIST) {
        /* The owner's decision A: a name the copy was to make exists (made
         * by another program meanwhile): nothing removed, not even the
         * undo's own temporary folder around it; the item skipped. */
        if (fa_u->tmp_made)
            klogf("Files: %s: the temporary copy %s is left as it is (another program made an item in it)\n",
                  fa_u->redo ? "redo" : "undo", fa_u->tmp);
        fa_u->tmp_made = false;
        fa_undo_skip(UNDO_SKIP_TAKEN);
        return;
    }
    if (w != FILES_WALK_DONE) {
        const char *why = w == FILES_WALK_DEEP ? "nested too deeply" : w == FILES_WALK_TOO_LONG ? "the path is too long"
                          : w == FILES_WALK_LINK ? "a link can't be copied"
                                                 : fa_undo_reason((int)fa_m->walk.err, rb, sizeof(rb));
        fa_undo_rm_tmp();
        fa_undo_stop(why);
        return;
    }
    /* Checked: every entry copied (no link left out), the copy's top of
     * the item's kind (a file of its size), the item itself unchanged
     * since the copy began (kind, node, generation, size, time), and
     * nothing on its filesystem changed meanwhile (the owner's must-fix:
     * a same-size write within the same second, or any change inside a
     * moved folder, leaves the identity as it was; the copy only reads
     * there, so any change is another program's). */
    /* F1 (the owner's decision of 2026-12-17): the check, the copy renamed
     * to the item's name (only if still free) and the moved item renamed
     * aside to a hidden name, in ONE hold: nothing can change between the
     * check and the renames. From there the guard refuses on the moved
     * item's filesystem: its delete stops at the first change not its own
     * (fa_ug_may_locked). */
    bool links = fa_m->walk.links_skipped != 0, same_copy = false, still = false, copy_ok = false;
    uint32_t tries = 0;
    int r, ra = -FS_EINVAL;
    do {
        struct vfs *v = vfs_root();
        struct undo_ident at, copy;
        struct vnode *n = 0;
        fd_vfs_acquire();
        fa_ident_locked(fa_m->jsrc, &at);
        fa_ident_locked(fa_u->tmp, &copy);
        same_copy = copy.kind == fa_u->before.kind && (copy.kind != FILES_K_FILE || copy.size == fa_u->before.size);
        still = undo_same_exact(&at, &fa_u->before) && vfs_changes(v, fa_u->before.fs_id) == fa_u->changes;
        /* R1 (the owner's decision of 2026-12-17): the temporary copy
         * itself untouched: its filesystem's count is the one the copy's
         * own last change left (its start plus its own changes, the guard's
         * count); else skipped, the copy kept (fa_undo_rm_tmp). */
        copy_ok = fa_u->gon && !fa_u->gforeign && vfs_changes(v, fa_u->gfs) == fa_u->gexp;
        if (!copy_ok)
            fa_u->gforeign = true;
        r = 0;
        if (!links && same_copy && still && copy_ok) {
            r = fa_lookup_locked(fa_m->jdst, &n);
            if (r == 0)
                r = -FS_EEXIST;
            else if (r == -FS_ENOENT)
                r = vfs_rename(v, v->root, fa_u->tmp, v->root, fa_m->jdst);
            if (r == 0) {
                ra = fa_undo_aside_locked();
                fa_ug_on_locked(fa_u->before.fs_id, true);
            }
        }
        fd_vfs_release();
    } while (ext2_disk_retry(&r, &tries));
    if (links || !same_copy || !still || !copy_ok) {
        fa_undo_rm_tmp();
        fa_undo_skip(links ? UNDO_SKIP_CHANGED : UNDO_SKIP_CHANGED_DURING);
        return;
    }
    if (r == -FS_EEXIST) {
        fa_undo_rm_tmp();
        fa_undo_skip(UNDO_SKIP_TAKEN);
        return;
    }
    if (r < 0) {
        fa_undo_rm_tmp();
        fa_undo_stop_err(r);
        return;
    }
    fa_u->tmp_made = false;
    char shown[FILES_NAME_MAX + 1];
    ui_name_shown(fa_undo_shown(), shown, sizeof(shown));
    klogf("Files: %s: copied back '%s' under a temporary name, then renamed\n", fa_u->redo ? "redo" : "undo", shown);
    if (ra < 0) {
        char rb[24];
        fa_undo_xfs_kept(ra == -FS_EEXIST           ? "no temporary name is free"
                         : ra == -FS_ENAMETOOLONG ? "the path is too long"
                                                  : fa_undo_reason(ra, rb, sizeof(rb)),
                         false);
        return;
    }
    /* Only now the moved item is deleted: its hidden name only, each step
     * guarded (F1). */
    fa_u->aside = true;
    if (!files_walk_start(&fa_m->walk, &fa_fs, FILES_WALK_DELETE, fa_u->tmp, fa_u->tmp)) {
        fa_undo_xfs_kept("the path is too long", false);
        return;
    }
    fa_step = FA_ST_UDEL;
}

/* The item is back under its name, but the moved item could not be
 * removed, all or part of it: two copies, nothing lost; the item counts
 * as done. F1 (the owner's decision of 2026-12-17): renamed aside for its
 * delete, what is left of it gets a visible name in its folder (one
 * scheme, the owner's decision of 2026-12-17): "<name> (kept by undo)"
 * if it is whole and unchanged (nothing of it deleted yet), else
 * "<name> (partial copy by undo)" (fa_undo_keep; never deleted later;
 * the hidden name only if no visible one could be given). changed: its
 * delete stopped at another program's change (L13), else it failed (L12);
 * the message says where it is kept and which kind (fa_undo_finish). */
static void fa_undo_xfs_kept(const char *why, bool changed)
{
    const char *verb = fa_u->redo ? "redo" : "undo";
    uint32_t sl = fa_len(fa_m->jsrc), pl = files_ops_parent_len(fa_m->jsrc, sl);
    const char *name = fa_m->jsrc + files_ops_name_off(fa_m->jsrc, sl);
    const char *kept = fa_m->jsrc;          /* never renamed aside: under its own name */
    bool partial = changed;
    fa_u->gon = false;
    if (fa_u->aside) {
        partial = partial || (fa_m->walk.op == FILES_WALK_DELETE && fa_m->walk.done > 0);
        fa_u->aside = false;
        kept = fa_u->tmp;                   /* no visible name given: the hidden one */
        for (uint32_t i = 0; i < pl; i++)
            fa_m->jdir[i] = fa_m->jsrc[i];  /* the copy's folder is no longer needed */
        fa_m->jdir[pl] = '\0';
        if (pl && fa_undo_keep(fa_u->tmp, fa_m->jdir, name, partial ? "partial copy by undo" : "kept by undo",
                               &fa_u->before))
            kept = fa_m->jdir;
    }
    char shown[FILES_NAME_MAX + 1];
    if (changed) {
        ui_name_shown(name, shown, sizeof(shown));
        klogf("Files: %s: stopped deleting '%s': it changed (%s); the old copy is kept as '%s'\n", verb, shown, why,
              kept);
    } else {
        ui_name_shown(fa_undo_shown(), shown, sizeof(shown));
        klogf("Files: %s: '%s' is back, but the moved copy could not be removed (%s); it is kept as '%s'\n", verb,
              shown, why, kept);
    }
    fa_undo_kept_note(kept, partial, changed);
    struct undo_ident now;
    fa_fs_ident(0, fa_m->jdst, &now);
    fa_undo_done(&now);
}

/* ---- 1.6a S3b: the forward move across filesystems (a Paste of a cut
 * item, or a drop that moves, into another filesystem; Disk mode's /tmp
 * and /home), with the machinery of undo's copy back (the owner's S3b
 * brief; F1, F2 and R1 of S3):
 *  1. the item (fa_m->jsrc) is copied under a hidden temporary name in the
 *     target folder, ".madire-move-<k>" (fa_u->tmp), the copy's own
 *     filesystem guarded (counting: another program's change there is
 *     seen, fa_ug_may_locked); its identity and its filesystem's change
 *     count are taken in one hold before the copy begins;
 *  2. then in ONE hold: the item unchanged since (its identity exact, and
 *     its filesystem's count the same: the copy only reads there, so the
 *     move's own steps never move it), the copy of the item's kind (a
 *     file of its size) and untouched (its filesystem's count the one the
 *     copy's own last change left), the copy renamed to the item's name
 *     (fa_m->jdst) only if that name is still free (never over another
 *     item: the owner's EEXIST rule), and the item renamed aside to a
 *     hidden name in its own folder, ".madire-move-del-<k>";
 *  3. only then the item is deleted, under that hidden name only, each
 *     step guarded (refusing at the first change not its own: the move's
 *     own unlinks and rmdirs never count, fa_ug_did_locked).
 * A change by another program during the copy: the item skipped (it stays
 * where it was, untouched), its temporary copy removed (or kept as "<name>
 * (partial copy by move)" when its filesystem changed meanwhile: F2's
 * rule); a delete stopped: what is left of the item kept as "<name> (kept
 * by move)" if whole and unchanged, else "<name> (partial copy by move)"
 * (numbered "... 2" when taken, never over anything), the item counts
 * as moved (its copy is whole under its name); the message and the log
 * say where. ---- */

/* The next item; working: the status line says how many are done (not
 * when a message there must stay). */
static void fa_move_next(bool working)
{
    if (working)
        fa_working();
    fa_step = FA_ST_ITEM;
}

/* The item skipped: it (or its copy) changed during the copy; the source
 * untouched (its temporary copy already removed or kept). */
static void fa_move_skip_changed(const char *name)
{
    char shown[FILES_NAME_MAX + 1];
    if (!fa_u->mchanged++)
        fa_copy(fa_u->nb, sizeof(fa_u->nb), name);
    fa_skip_mark();                     /* 1.6a S3c: kept in the cut */
    ui_name_shown(name, shown, sizeof(shown));
    klogf("Files: move: '%s' skipped: it changed during the copy; it stays where it was (nothing deleted)\n", shown);
    fa_move_next(true);
}

/* The item's copy is under its name, but what is left of the item could
 * not be deleted (changed: its delete stopped at another program's
 * change, else it failed for why): kept under a visible name in its own
 * folder, "<name> (kept by move)" or "<name> (partial copy by move)"
 * (never over anything; the hidden name
 * only if none could be given), or under its own name if it was never
 * renamed aside. Two copies, nothing lost; the item counts as moved. */
static void fa_move_kept(const char *name, const char *why, bool changed)
{
    uint32_t sl = fa_len(fa_m->jsrc), pl = files_ops_parent_len(fa_m->jsrc, sl);
    const char *kept = fa_m->jsrc;          /* never renamed aside: under its own name */
    /* The owner's decision 1 (18 Dec 2026), undo's scheme: whole and
     * unchanged (nothing of it deleted yet) "(kept by move)", else
     * "(partial copy by move)" (it may hold another program's change). */
    bool partial = changed;
    fa_u->gon = false;
    if (fa_u->aside) {
        partial = partial || (fa_m->walk.op == FILES_WALK_DELETE && fa_m->walk.done > 0);
        fa_u->aside = false;
        kept = fa_u->tmp;                   /* no visible name given: the hidden one */
        for (uint32_t i = 0; i < pl; i++)
            fa_m->scratch[i] = fa_m->jsrc[i];
        fa_m->scratch[pl] = '\0';
        if (pl && fa_undo_keep(fa_u->tmp, fa_m->scratch, name, fa_x_words(partial), &fa_u->before))
            kept = fa_m->scratch;
    }
    char shown[FILES_NAME_MAX + 1];
    ui_name_shown(name, shown, sizeof(shown));
    if (changed)
        klogf("Files: move: stopped deleting '%s': it changed (%s); kept '%s': %s\n", shown, why, kept, FA_MOVE_CHECK);
    else if (partial)
        klogf("Files: move: '%s' is moved, but its old copy could not be removed (%s); kept '%s': %s\n", shown, why,
              kept, FA_MOVE_CHECK);
    else
        klogf("Files: move: '%s' is moved, but its old copy could not be removed (%s); it is kept as '%s'\n", shown,
              why, kept);
    if (!fa_u->mkept++)
        fa_copy(fa_u->na, sizeof(fa_u->na), name);
    fa_undo_kept_note(kept, partial, changed);
    fa_jdone++;
    fa_undo_moved();
    fa_move_next(true);
}

/* Step 1: the copy begins under the first free hidden name in the target
 * folder (fa_m->slot keeps the item's name there). */
static void fa_move_start(const char *name)
{
    fd_vfs_acquire();
    fa_ident_locked(fa_m->jsrc, &fa_u->before);
    fa_u->changes = vfs_changes(vfs_root(), fa_u->before.fs_id);
    fd_vfs_release();
    bool found = false;
    for (uint32_t k = 1; k <= TRASH_SLOT_MAX && !found; k++) {
        char tn[32];
        ksnprintf(tn, sizeof(tn), FA_MOVE_TMP "%u", k);
        found = fa_join(fa_u->tmp, fa_m->jdir, tn) && !fa_exists(0, fa_u->tmp);
    }
    fa_u->tmp_made = fa_u->aside = fa_u->ctop_on = false;
    if (!found) {
        fa_name_msg("Can't move", name, ": no temporary name is free in the target folder.");
        fa_job_fail();
        return;
    }
    if (!files_walk_start(&fa_m->walk, &fa_fs, FILES_WALK_COPY, fa_m->jsrc, fa_u->tmp)) {
        fa_status("This path is too long.", true);
        fa_job_fail();
        return;
    }
    struct undo_ident at;
    fa_fs_ident(0, fa_m->jdir, &at);
    fd_vfs_acquire();
    fa_ug_on_locked(at.fs_id, false);       /* the copy's own changes counted (F2, R1) */
    fd_vfs_release();
    fa_step = FA_ST_MCOPY;
    if (fa_opt_movehold && !fa_u->mhold_used) {
        /* 1.6a S3c (finding 8): test boots only, the first move after the
         * desktop starts: no byte copied until another program changes
         * the source's filesystem (fa_move_copy), so a test's write lands
         * in the copy for certain. */
        fa_u->mhold_used = fa_u->mheld = true;
        klogf("Files: move: held after its start (test=move-hold); waiting for a change on the source's filesystem\n");
    }
}

/* Step 1 goes on; at its end, step 2. */
static void fa_move_copy(const char *name)
{
    enum files_walk_result w;
    if (fa_u->mheld) {                      /* 1.6a S3c: test=move-hold (fa_move_start) */
        fd_vfs_acquire();
        bool changed = vfs_changes(vfs_root(), fa_u->before.fs_id) != fa_u->changes;
        fd_vfs_release();
        if (!changed)
            return;
        fa_u->mheld = false;
        klogf("Files: move: released (test=move-hold): the source's filesystem changed\n");
    }
    if (fa_opt_stophold && fa_u->tmp_made) {    /* 1.6a S4c-2 (R2): the test option stophold */
        if (!fa_stophold_said)
            klogf("Files: move: held, its copy begun (the test option stophold)\n");
        fa_stophold_said = true;
        return;
    }
    bool end = fa_walk_step(&w);
    /* The copy is the move's own once the walk made its top item: a
     * folder at its first step, a file once it has bytes or ends. */
    if (fa_m->walk.depth > 0 || fa_m->walk.made || (end && w == FILES_WALK_DONE))
        fa_u->tmp_made = true;
    if (!end)
        return;
    char shown[FILES_NAME_MAX + 1];
    ui_name_shown(name, shown, sizeof(shown));
    if (w == FILES_WALK_ERROR && fa_m->walk.err == -FS_EEXIST) {
        /* The owner's decision A: a name the copy was to make exists (made
         * by another program meanwhile): nothing removed, not even the
         * move's own temporary folder around it; the item skipped, kept. */
        if (fa_u->tmp_made)
            klogf("Files: move: the temporary copy %s is left as it is (another program made an item in it)\n",
                  fa_u->tmp);
        klogf("Files: paste: '%s' skipped: an item with its name appeared during the copy; left as it is\n", shown);
        fa_u->tmp_made = fa_u->gon = false;
        fa_jtaken++;
        fa_skip_mark();                 /* 1.6a S3c: kept in the cut */
        fa_move_next(true);
        return;
    }
    if (w != FILES_WALK_DONE) {
        /* F3's refusal (the copy's file replaced) or another program's
         * change seen: skipped; any other failure stops the action, as a
         * copy's does. Never the source deleted. */
        bool changed = fa_u->gforeign || (w == FILES_WALK_ERROR && fa_m->walk.err == -FS_EBUSY);
        if (!changed)
            fa_walk_failed(w, "Can't paste", name);     /* said before fa_undo_rm_tmp reuses the walk */
        fa_undo_rm_tmp();
        fa_u->gon = false;
        if (changed) {
            fa_move_skip_changed(name);
            return;
        }
        fa_job_end(true);
        return;
    }
    bool links = fa_m->walk.links_skipped != 0, same_copy = false, still = false, copy_ok = false;
    uint32_t tries = 0;
    int r, ra = -FS_EINVAL;
    do {
        struct vfs *v = vfs_root();
        struct undo_ident at, copy;
        struct vnode *n = 0;
        fd_vfs_acquire();
        fa_ident_locked(fa_m->jsrc, &at);
        fa_ident_locked(fa_u->tmp, &copy);
        same_copy = copy.kind == fa_u->before.kind && (copy.kind != FILES_K_FILE || copy.size == fa_u->before.size);
        still = undo_same_exact(&at, &fa_u->before) && vfs_changes(v, fa_u->before.fs_id) == fa_u->changes;
        copy_ok = fa_u->gon && !fa_u->gforeign && vfs_changes(v, fa_u->gfs) == fa_u->gexp;
        if (!copy_ok)
            fa_u->gforeign = true;
        r = 0;
        /* Links left out (rule SL): the copy is a copy, the source is
         * never deleted, so it only needs a free name. */
        if (links || (same_copy && still && copy_ok)) {
            r = fa_lookup_locked(fa_m->jdst, &n);
            if (r == 0)
                r = -FS_EEXIST;
            else if (r == -FS_ENOENT)
                r = vfs_rename(v, v->root, fa_u->tmp, v->root, fa_m->jdst);
            if (r == 0 && !links) {
                ra = fa_undo_aside_locked();
                fa_ug_on_locked(fa_u->before.fs_id, true);  /* from here: the source's, refusing */
            }
        }
        fd_vfs_release();
    } while (ext2_disk_retry(&r, &tries));
    if (!links && (!same_copy || !still || !copy_ok)) {
        fa_undo_rm_tmp();
        fa_move_skip_changed(name);
        return;
    }
    if (r == -FS_EEXIST) {
        fa_undo_rm_tmp();
        klogf("Files: paste: '%s' skipped: an item with its name appeared during the copy; left as it is\n", shown);
        fa_jtaken++;
        fa_skip_mark();                 /* 1.6a S3c: kept in the cut */
        fa_move_next(true);
        return;
    }
    if (r < 0) {
        fa_undo_rm_tmp();
        fa_error("Can't paste", name, r);
        fa_job_end(true);
        return;
    }
    fa_u->tmp_made = false;
    if (links) {
        fa_u->gon = false;
        fa_name_msg("Can't copy", fa_m->walk.link_name, ": it is a link, and links can't be copied yet.");
        fa_keep_status = true;
        fa_jdone++;
        fa_move_next(false);
        return;
    }
    klogf("Files: move: copied '%s' under a temporary name, then renamed\n", shown);
    if (ra < 0) {
        char rb[24];
        fa_move_kept(name, ra == -FS_EEXIST           ? "no temporary name is free"
                           : ra == -FS_ENAMETOOLONG ? "the path is too long"
                                                    : fa_undo_reason(ra, rb, sizeof(rb)),
                     false);
        return;
    }
    /* Step 3: only now the source is deleted, under its hidden name only. */
    fa_u->aside = true;
    if (!files_walk_start(&fa_m->walk, &fa_fs, FILES_WALK_DELETE, fa_u->tmp, fa_u->tmp)) {
        fa_move_kept(name, "the path is too long", false);
        return;
    }
    fa_step = FA_ST_MDEL;
}

/* Step 3 goes on: the source's delete, each step guarded. */
static void fa_move_del(const char *name)
{
    enum files_walk_result w;
    if (!fa_walk_step(&w))
        return;
    if (w != FILES_WALK_DONE) {
        char rb[24];
        if (fa_u->gforeign)             /* refused at another program's change */
            fa_move_kept(name, "its filesystem changed meanwhile", true);
        else
            fa_move_kept(name, w == FILES_WALK_ERROR ? fa_undo_reason((int)fa_m->walk.err, rb, sizeof(rb))
                                                     : "it could not be walked",
                         false);
        return;
    }
    fa_u->gon = fa_u->aside = false;
    fa_jdone++;
    fa_undo_moved();                    /* the copy checked and under its name, its source deleted */
    fa_move_next(true);
}

/* Files' window closed during its own move, or Shut down (files_app_stop):
 * a temporary copy removed (or kept, F2's rule); a source renamed aside
 * for its delete kept under a visible name, the item done (its copy is
 * under its name already). */
static void fa_move_stopped(const char *why)
{
    if (fa_step == FA_ST_MCOPY) {
        fa_undo_rm_tmp();
    } else if (fa_step == FA_ST_MDEL) {
        uint32_t sl = fa_len(fa_m->jsrc);
        fa_move_kept(fa_m->jsrc + files_ops_name_off(fa_m->jsrc, sl), why, false);
    }
    fa_u->gon = fa_u->aside = false;
}

static void fa_undo_say(const char *l1, const char *l2, const char *l3);

/* The move's end with items skipped (they changed during the copy) or
 * copies kept: Files' message with OK, or the desktop's dialog (as undo's
 * messages: fa_undo_say); the log names each. */
static void fa_move_finish(void)
{
    char l1[FILES_OPS_LINE_MAX], l2[FILES_OPS_LINE_MAX], l3[FILES_OPS_LINE_MAX], shown[FILES_NAME_MAX + 1];
    l2[0] = l3[0] = '\0';
    if (fa_u->mchanged) {
        ui_name_shown(fa_u->nb, shown, sizeof(shown));
        if (fa_u->mchanged == 1)
            ksnprintf(l1, sizeof(l1), "'%s' was not moved: it changed during the move.", shown);
        else
            ksnprintf(l1, sizeof(l1), "%u items were not moved: they changed during the move.", fa_u->mchanged);
        if (fa_u->kept_n)
            fa_copy(l2, sizeof(l2), fa_u->kept_line);     /* where a copy is kept */
        else
            fa_copy(l2, sizeof(l2), fa_u->mchanged == 1 ? "It stays where it was; nothing was deleted."
                                                        : "They stay where they were; nothing was deleted.");
        fa_copy(l3, sizeof(l3), "The full list is in the system log: type dmesg in the Console.");
    } else if (fa_u->mkept == 0) {
        /* No old copy kept, a temporary copy kept (its name taken
         * meanwhile, and its filesystem changed): the item stays where it
         * was (finding 2: never "Moved ..., but its old copy was kept"). */
        ksnprintf(l1, sizeof(l1), "%u %s skipped: an item with the same name appeared during the copy.", fa_jtaken,
                  fa_jtaken == 1 ? "item" : "items");
        fa_copy(l2, sizeof(l2), fa_u->kept_line);
    } else {
        ui_name_shown(fa_u->na, shown, sizeof(shown));
        if (fa_jdone == 1)
            ksnprintf(l1, sizeof(l1), "Moved '%s', but its old copy was kept.", shown);
        else
            ksnprintf(l1, sizeof(l1), "Moved %u items, but an old copy was kept.", fa_jdone);
        fa_copy(l2, sizeof(l2), fa_u->kept_line);
        if (fa_u->kept_n > 1)
            ksnprintf(l3, sizeof(l3), "%u copies were kept: each is named in the system log (dmesg).", fa_u->kept_n);
        else
            fa_copy(l3, sizeof(l3), fa_u->kept_changed ? "It changed during the move, so it was not deleted."
                                                        : "It could not be removed.");
    }
    fa_u->desk = fa_jdesk || fa_jdesk_dst;
    if (fa_jmove && !fa_jdrag && fa_u->mskip && !fa_u->desk) {
        /* 1.6a S3c (the owner's decisions 2 and 2b): the cut kept with the
         * skipped items; said in Files' panel only (the desktop's dialog
         * holds three lines); line 3 short enough for the panel's 720-px
         * window (the dmesg pointer shortened only then). A third line
         * about a kept old copy stays (the log says the cut is kept). */
        if (!l3[0])
            fa_copy(l3, sizeof(l3), "Paste again to try again.");
        else if (fa_u->mchanged)
            fa_copy(l3, sizeof(l3), "Paste again to try again (the full list: dmesg).");
    }
    fa_job_end(false);
    fa_undo_say(l1, l2, l3);
}

/* The next item: its names and paths, then by its action: one hold
 * (rename, the removal of a new item, a new item made again), Move to
 * Trash's info file read first (its undo) or made first (its redo), a
 * copy back across filesystems. */
static void fa_undo_item(void)
{
    struct undo_rec *r = undo_rec_at(&fa_u->hist, fa_u->k);
    if (!r || fa_jnext >= r->n) {
        fa_undo_finish(false);
        return;
    }
    struct undo_item *it = undo_item_at(r, fa_jnext);
    bool redo = fa_u->redo, ok = true;
    fa_undo_name(fa_u->nb, undo_item_before(it), it->before_len);
    fa_undo_name(fa_u->na, undo_item_after(it), it->after_len);
    fa_undo_path(fa_m->scratch2, undo_rec_src(r), r->src_len);     /* S */
    fa_undo_path(fa_u->tmp, undo_rec_dst(r), r->dst_len);          /* D */
    const char *s = fa_m->scratch2, *d = fa_u->tmp;
    fa_m->jsrc[0] = fa_m->jdst[0] = fa_m->jinfo[0] = '\0';
    if (fa_u->action == UNDO_A_NEW_FOLDER || fa_u->action == UNDO_A_NEW_FILE) {
        ok = fa_join(redo ? fa_m->jdst : fa_m->jsrc, s, fa_u->na);
        fa_copy(fa_m->jdir, sizeof(fa_m->jdir), s);
        fa_ident_copy(&fa_u->want, &r->src_id);
    } else {
        /* undo: D/after -> S/before; redo: S/before -> D/after (a rename: S = D) */
        ok = fa_join(fa_m->jsrc, redo ? s : d, redo ? fa_u->nb : fa_u->na) &&
             fa_join(fa_m->jdst, redo ? d : s, redo ? fa_u->na : fa_u->nb);
        fa_copy(fa_m->jdir, sizeof(fa_m->jdir), redo ? d : s);
        fa_ident_copy(&fa_u->want, redo ? &r->dst_id : &r->src_id);
        if (fa_u->action == UNDO_A_TRASH)
            ok = ok && fa_info_path(fa_m->jinfo, fa_u->na);
    }
    if (!ok) {
        fa_undo_skip(UNDO_SKIP_CHANGED);    /* a path too long now: never acted on */
        return;
    }
    /* Never a protected folder moved or removed (files_core.h's rule; the
     * lock is not held here, as files_protected takes it). */
    bool prot = (fa_m->jsrc[0] && files_protected(fa_m->jsrc, fa_len(fa_m->jsrc), fa_is_mount, 0)) ||
                (fa_m->jdst[0] && files_protected(fa_m->jdst, fa_len(fa_m->jdst), fa_is_mount, 0));
    fa_u->ignore = prot;
    struct undo_ident item, now;
    enum undo_skip v;
    int res = 0;
    switch (fa_u->action) {
    case UNDO_A_TRASH:
        if (redo) {
            fa_undo_trash_redo(it, prot);
        } else {
            fa_joff = 0;
            fa_step = FA_ST_UINFO;          /* the info file read (the parser only), then one hold */
        }
        return;
    case UNDO_A_NEW_FOLDER:
    case UNDO_A_NEW_FILE:
        v = fa_undo_hold(redo ? FA_UOP_MAKE : FA_UOP_REMOVE, it, false, prot, &item, &now, &res);
        if (v == UNDO_GO && res == -FS_ENOTEMPTY)
            v = UNDO_SKIP_NOT_EMPTY;        /* filled between the look and rmdir: never removed */
        fa_undo_outcome(v, res, &now);
        return;
    default:
        v = fa_undo_hold(FA_UOP_RENAME, it, false, prot, &item, &now, &res);
        if (v == UNDO_GO && fa_u->xfs) {
            if (fa_u->action == UNDO_A_MOVE)
                fa_undo_xfs_start(&item);
            else
                fa_undo_skip(UNDO_SKIP_CHANGED);    /* a rename never crosses filesystems */
            return;
        }
        fa_undo_outcome(v, res, &now);
        return;
    }
}

/* Move to Trash's undo: its info file read again (in chunks, through the
 * parser only, as Restore reads it); its Path= must be the original
 * place (S/before); then one hold, then the info file removed. */
static void fa_undo_trash_info(void)
{
    struct vfs *v = vfs_root();
    struct vnode *n = 0;
    uint64_t size = 0;
    int64_t got = 0;
    fd_vfs_acquire();
    int r = fa_lookup_locked(fa_m->jinfo, &n);
    if (r == 0 && (n->type != VNODE_FILE || vnode_is_link(n)))
        r = -FS_EINVAL;
    if (r == 0) {
        size = n->size;
        if (size <= TRASH_INFO_MAX && fa_joff < size) {
            uint64_t want = size - fa_joff;
            if (want > FA_CHUNK)
                want = FA_CHUNK;
            got = vfs_read(v, n, fa_joff, fa_m->info_buf + fa_joff, want);
            if (got < 0)
                r = (int)got;
        }
    }
    fd_vfs_release();
    if (r == 0 && size <= TRASH_INFO_MAX && got > 0 && fa_joff + (uint64_t)got < size) {
        fa_joff += (uint64_t)got;
        return;
    }
    uint64_t have = fa_joff + (uint64_t)(got > 0 ? got : 0);
    bool ok = r == 0 && size <= TRASH_INFO_MAX &&
              trash_info_parse(fa_m->info_buf, (uint32_t)have, &fa_m->info) == TI_OK &&
              fa_m->info.path_len == fa_len(fa_m->jdst);
    for (uint32_t i = 0; ok && i < fa_m->info.path_len; i++)
        ok = fa_m->info.path[i] == fa_m->jdst[i];
    struct undo_rec *rec = undo_rec_at(&fa_u->hist, fa_u->k);
    struct undo_item *it = rec ? undo_item_at(rec, fa_jnext) : 0;
    if (!it) {
        fa_undo_finish(false);
        return;
    }
    struct undo_ident item, now;
    int res = 0;
    enum undo_skip vd = fa_undo_hold(FA_UOP_RENAME, it, ok, fa_u->ignore, &item, &now, &res);
    if (vd == UNDO_GO && fa_u->xfs)
        vd = UNDO_SKIP_CHANGED;         /* the Trash on another filesystem: never copied */
    if (vd == UNDO_GO && res == 0)
        fa_fs_unlink(0, fa_m->jinfo);   /* after the item, as Restore */
    fa_undo_outcome(vd, res, &now);
}

static void fa_step_undo(void)
{
    enum files_walk_result w;
    switch (fa_step) {
    case FA_ST_ITEM:
        fa_undo_item();
        return;
    case FA_ST_UINFO:
        fa_undo_trash_info();
        return;
    case FA_ST_UCOPY:
        fa_undo_xfs_copy();
        return;
    case FA_ST_UDEL:                       /* the moved item, after its checked copy is under its name */
        if (!fa_walk_step(&w))
            return;
        if (w != FILES_WALK_DONE) {
            char rb[24];
            if (fa_u->gforeign)         /* F1: refused at another program's change */
                fa_undo_xfs_kept("its filesystem changed meanwhile", true);
            else
                fa_undo_xfs_kept(w == FILES_WALK_ERROR ? fa_undo_reason((int)fa_m->walk.err, rb, sizeof(rb))
                                                       : "it could not be walked",
                                 false);
            return;
        }
        fa_u->gon = fa_u->aside = false;
        {
            struct undo_ident now;
            fa_fs_ident(0, fa_m->jdst, &now);
            fa_undo_done(&now);
        }
        return;
    default:
        fa_undo_stop("an unknown step");
        return;
    }
}

/* The partial message's first line (W2, W3). */
static void fa_undo_l1_partial(char *l1, uint32_t size, bool redo, const char *an, uint32_t done, uint32_t n)
{
    if (done > 0)
        ksnprintf(l1, size, "%s %s: %u of %u items.", redo ? "Redid" : "Undid", an, done, n);
    else
        ksnprintf(l1, size, "Can't %s %s: every item was changed or removed since.", redo ? "redo" : "undo", an);
}

#define FA_UNDO_FULL_LIST "Full list: dmesg in the Console."

/* The owner's must-fix (2026-12-14, decision 13): the desktop's partial
 * message, which its dialog shows whole (three lines of 39 characters):
 * a shorter first line when nothing was done ("Can't undo Move."), the
 * shorter names line with as many of the given names
 * as fit (fewer until the dialog holds it; none: "<k> items."), and
 * where the full list is, never cut (the names line left out if even
 * "<k> items." does not fit). */
static void fa_undo_desk_text(char *out, uint32_t size, const char *const *names, const uint32_t *len,
                              uint32_t given, uint32_t k, uint32_t done, uint32_t n, bool redo, const char *an)
{
    char l1[FILES_OPS_LINE_MAX], l2[FILES_OPS_LINE_MAX];
    if (done > 0)
        fa_undo_l1_partial(l1, sizeof(l1), redo, an, done, n);
    else
        ksnprintf(l1, sizeof(l1), "Can't %s %s.", redo ? "redo" : "undo", an);
    const struct font *f = fa_env.fonts->regular;
    int32_t max = ui_px(312, fa_env.scale);
    for (uint32_t shown = given < k ? given : k;; shown--) {
        bool ok = undo_names_brief(names, len, k, shown, l2, sizeof(l2));
        ksnprintf(out, size, "%s %s " FA_UNDO_FULL_LIST, l1, l2);
        if (ok && ui_desk_fits3(f, out, max, FILES_OPS_LINE_MAX))
            return;
        if (shown == 0)
            break;
    }
    ksnprintf(out, size, "%s " FA_UNDO_FULL_LIST, l1);
}

/* The partial and stopped messages: Files' question panel with OK alone
 * (FA_ASK_MESSAGE: no other action until OK, Enter or Esc), or the
 * desktop's dialog (its lines wrapped in three; a partial message there
 * is fa_undo_desk_text's). */
static void fa_undo_say(const char *l1, const char *l2, const char *l3)
{
    if (fa_u->desk) {
        char text[3 * FILES_OPS_LINE_MAX];
        ksnprintf(text, sizeof(text), "%s %s%s%s", l1, l2, l3[0] ? " " : "", l3);   /* R5: l3 too */
        fa_dlg_message(text);
        return;
    }
    if (!fa_env.files || !fa_env.files->open)
        return;
    struct ui_files_view *v = &fa_m->view;
    fa_copy(fa_m->ask1, sizeof(fa_m->ask1), l1);
    fa_copy(fa_m->ask2, sizeof(fa_m->ask2), l2);
    fa_copy(fa_m->ask3, sizeof(fa_m->ask3), l3);
    fa_copy(fa_m->ask_label, sizeof(fa_m->ask_label), "OK");
    fa_ask = FA_ASK_MESSAGE;
    v->mode = UI_FILES_ASK;
    v->ask_focus = 1;                   /* OK focused */
    v->ask_ring = false;
    v->hover = v->pressed = UF_NONE;
    fa_ask_press = UF_NONE;
    klogf("Files: message '%s %s%s%s' (OK)\n", l1, l2, l3[0] ? " " : "", l3);
}

/* The undo or redo ends (every item looked at, or stopped): the items done
 * to the other list, the rest kept (Q3), the skipped dropped (undo_finish);
 * L2, L9; the message (W1-W4, W6). from_stop: the window closed or Shut
 * down (files_app_stop ends the action; no message). */
static void fa_undo_finish(bool from_stop)
{
    struct undo_rec *r = undo_rec_at(&fa_u->hist, fa_u->k);
    bool redo = fa_u->redo;
    fa_u->gon = false;                  /* F1, F2: no guard outlives its undo */
    bool newitem = fa_u->action == UNDO_A_NEW_FOLDER || fa_u->action == UNDO_A_NEW_FILE;
    const char *an = undo_action_name((enum undo_action)fa_u->action);
    uint32_t n = r ? r->n : 0;
    /* The names of the items skipped (as the user knows them: where they
     * are now), before undo_finish drops them; the first item done's name
     * as it is after the undo (W1). */
    const char *names[FA_UNDO_NAMES];
    uint32_t len[FA_UNDO_NAMES], given = 0, nskip = 0, ndone = 0;   /* ndone: as undo_finish counts */
    char one[UNDO_NAME_MAX + 1];
    one[0] = '\0';
    bool now_before = fa_u->action == UNDO_A_TRASH || (redo && !newitem);
    bool after_before = fa_u->action == UNDO_A_TRASH || (!redo && !newitem);
    for (uint32_t i = 0; r && i < r->n; i++) {
        const struct undo_item *it = undo_item_at(r, i);
        if (it->state == UNDO_S_DONE)
            ndone++;
        if (it->state == UNDO_S_SKIPPED) {
            if (given < FA_UNDO_NAMES) {
                names[given] = now_before ? undo_item_before(it) : undo_item_after(it);
                len[given++] = now_before ? it->before_len : it->after_len;
            }
            nskip++;
        } else if (it->state == UNDO_S_DONE && !one[0]) {
            fa_undo_name(one, after_before ? undo_item_before(it) : undo_item_after(it),
                         after_before ? it->before_len : it->after_len);
        }
    }
    char l2[FILES_OPS_LINE_MAX];
    l2[0] = '\0';
    if (nskip)
        undo_names_line(names, len, given, nskip, l2, (uint32_t)sizeof(l2));
    char dtext[3 * FILES_OPS_LINE_MAX];
    dtext[0] = '\0';
    if (nskip && fa_u->desk && !fa_u->stopped)
        fa_undo_desk_text(dtext, sizeof(dtext), names, len, given, nskip, ndone, n, redo, an);
    uint32_t done = 0, skipped = 0, left = 0;
    bool kept = false;
    struct undo_dropped d = { 0, 0, 0 };
    if (r)
        undo_finish(&fa_u->hist, fa_u->k, &done, &skipped, &left, &kept, &d);
    fa_undo_dropped(&d);
    const char *verb = redo ? "redo" : "undo";
    klogf("Files: %s: %s of %u items: %u %s, %u skipped\n", verb, an, n, done, redo ? "redone" : "undone", skipped);
    if (fa_env.logging)
        kserialf("files: %s %s n=%u done=%u skipped=%u\n", verb, fa_undo_token(fa_u->action), n, done, skipped);
    if (fa_u->stopped)
        klogf("Files: %s: stopped (%s) after %u of %u items; %u left to %s\n", verb, fa_u->why, done, n, left, verb);
    if (from_stop)
        return;
    char l1[FILES_OPS_LINE_MAX], l3[FILES_OPS_LINE_MAX];
    l3[0] = '\0';
    char shown[FILES_NAME_MAX + 1];
    ui_name_shown(one, shown, sizeof(shown));
    bool desk = fa_u->desk;
    if (fa_u->stopped) {
        ksnprintf(l1, sizeof(l1), "%s stopped after %u of %u items: %s.", redo ? "Redo" : "Undo", done, n, fa_u->why);
        ksnprintf(l2, sizeof(l2), "The other items were not touched; %s tries them again.", redo ? "Ctrl+Y" : "Ctrl+Z");
        if (fa_u->kept_n)
            fa_copy(l3, sizeof(l3), fa_u->kept_line);   /* R2: where a copy is kept */
        fa_job_end(false);
        fa_undo_say(l1, l2, l3);
    } else if (skipped == 0 && fa_u->kept_n) {
        /* F1 (b): an old copy kept: where it is (the log names each). */
        const char *kind = fa_u->kept_partial ? "a partial copy" : "its old copy";
        if (done == 1)
            ksnprintf(l1, sizeof(l1), "%s %s: '%s', but %s was kept.", redo ? "Redid" : "Undid", an, shown, kind);
        else
            ksnprintf(l1, sizeof(l1), "%s %s: %u items, but %s was kept.", redo ? "Redid" : "Undid", an, done,
                      fa_u->kept_partial ? "a partial copy" : "an old copy");
        if (fa_u->kept_n > 1)
            ksnprintf(l3, sizeof(l3), "%u copies were kept: each is named in the system log (dmesg).",
                      fa_u->kept_n);
        else
            fa_copy(l3, sizeof(l3), fa_u->kept_changed ? "It changed during the undo, so it was not deleted."
                                                        : "It could not be removed.");
        fa_job_end(false);
        fa_undo_say(l1, fa_u->kept_line, l3);
    } else if (skipped == 0) {
        if (done == 1)
            ksnprintf(l1, sizeof(l1), "%s %s: '%s'.", redo ? "Redid" : "Undid", an, shown);
        else
            ksnprintf(l1, sizeof(l1), "%s %s: %u items.", redo ? "Redid" : "Undid", an, done);
        klogf("Files: %s\n", l1);
        if (!desk)
            fa_status(l1, false);
        fa_job_end(!desk);              /* the desktop: no dialog for a full success (the log only) */
    } else {
        fa_undo_l1_partial(l1, sizeof(l1), redo, an, done, n);
        fa_copy(l3, sizeof(l3), "The full list is in the system log: type dmesg in the Console.");
        fa_job_end(false);
        if (fa_u->kept_n)
            fa_undo_say(l1, fa_u->kept_line, l3);     /* R2: where a copy is kept (the names: dmesg) */
        else if (dtext[0])
            fa_dlg_message(dtext);      /* the desktop's (decision 13: where the full list is) */
        else
            fa_undo_say(l1, l2, l3);
    }
}

/* Files' window closed during its own undo, or Shut down (files_app_stop):
 * the temporary copy removed; an item whose copy was already under its
 * name is done (the moved copy kept under a visible name: L12); the items done stay done, the
 * others stay to undo (Q3); L9. */
static void fa_undo_stopped(const char *why)
{
    fa_undo_rm_tmp();
    if (fa_step == FA_ST_UDEL)
        fa_undo_xfs_kept(why, false);
    fa_u->gon = false;
    fa_copy(fa_u->why, sizeof(fa_u->why), why);
    fa_u->stopped = true;
    fa_undo_finish(true);
}

/* Ctrl+Z (Ctrl+Y: redo), or the Undo (Redo) row: the newest record of the
 * list, as one action (one action at a time); refused whole while /home
 * is read-only and the record touches it (W5, L8); nothing to undo: the
 * log only (L6). desk: started on the desktop (its messages there). */
static void fa_lay_undo(int32_t k, bool redo);     /* 1.6a D1, below */

static void fa_undo_start(bool redo, bool desk)
{
    if (!fa_m)
        return;
    const char *verb = redo ? "redo" : "undo";
    int32_t k = undo_top(&fa_u->hist, redo ? UNDO_L_REDO : UNDO_L_UNDO);
    if (k < 0) {
        klogf("Files: %s: nothing to %s\n", verb, verb);
        if (fa_env.logging)
            kserialf("files: %s nothing\n", verb);
        return;
    }
    if (fa_one_action_refused(desk))
        return;
    struct undo_rec *r = undo_rec_at(&fa_u->hist, k);
    if (r->action == UNDO_A_PLACE) {    /* 1.6a D1: a move of places: at once, no job, no file */
        if (fa_d)
            fa_lay_undo(k, redo);
        return;
    }
    const char *an = undo_action_name((enum undo_action)r->action);
    fa_undo_path(fa_m->scratch2, undo_rec_src(r), r->src_len);
    fa_undo_path(fa_u->tmp, undo_rec_dst(r), r->dst_len);
    if (ext2_disk_mounted() && !ext2_disk_rw() && (fa_in_home(fa_m->scratch2) || fa_in_home(fa_u->tmp))) {
        char msg[FILES_OPS_LINE_MAX];
        klogf("Files: %s: refused: /home is read-only\n", verb);
        ksnprintf(msg, sizeof(msg), "Can't %s %s: /home is read-only.", verb, an);
        if (desk)
            fa_dlg_message(msg);
        else
            fa_status(msg, true);
        return;
    }
    undo_unmark(&fa_u->hist, k);
    fa_u->k = k;
    fa_u->redo = redo;
    fa_u->desk = desk;
    fa_u->action = r->action;
    fa_u->n = r->n;
    fa_u->done = fa_u->skipped = 0;
    fa_u->stopped = fa_u->tmp_made = fa_u->xfs = fa_u->ignore = false;
    fa_u->gon = fa_u->gstrict = fa_u->gforeign = fa_u->aside = fa_u->kept_changed = fa_u->kept_partial = false;
    fa_u->kept_n = 0;
    fa_u->why[0] = '\0';
    fa_keep_status = false;
    if (desk)
        fa_jdesk = true;                /* its messages in the desktop's dialog; Files' closing leaves it */
    else
        fa_src_files();
    fa_job_begin(FA_JOB_UNDO, false);
    fa_jnext = 0;
}

static void fa_job_step(void)
{
    uint32_t before = fa_jdone;
    enum fa_job j = fa_job;
    switch (fa_job) {
    case FA_JOB_TRASH:
        fa_step_trash();
        break;
    case FA_JOB_DELETE:
        fa_step_delete();
        break;
    case FA_JOB_PASTE:
        fa_step_paste();
        break;
    case FA_JOB_RESTORE:
        fa_step_restore();
        break;
    case FA_JOB_EMPTY:
        fa_step_empty();
        break;
    case FA_JOB_UNDO:                   /* 1.6 stage 3 */
        fa_step_undo();
        break;
    default:
        return;
    }
    if (fa_job == j && fa_jdone != before)
        fa_changed();                   /* "Working... <n> items done" */
}

/* ---- the question panel (Q2) ---- */

/* 1.5 stage 15b (D3): the question is the desktop's (asked in its dialog). */
static bool fa_ask_desk;
static void fa_dlg_ask(bool by_key);

static void fa_ask_open(enum fa_ask kind, enum files_question q, const char *name, uint32_t n, const char *folder,
                        bool by_key)
{
    struct ui_files_view *v = &fa_m->view;
    files_ops_question(q, name, n, folder, fa_m->ask1, fa_m->ask2, fa_m->ask_label);
    fa_m->ask3[0] = '\0';               /* 1.6 stage 3: a question has two lines */
    fa_ask = kind;
    if (fa_ask_desk) {
        klogf("Files: the desktop asks '%s%s%s' (%s, Cancel)\n", fa_m->ask1, fa_m->ask2[0] ? " " : "", fa_m->ask2,
              fa_m->ask_label);
        fa_dlg_ask(by_key);
        return;
    }
    v->mode = UI_FILES_ASK;
    v->ask_focus = 0;                   /* Cancel focused */
    v->ask_ring = by_key;
    v->hover = v->pressed = UF_NONE;
    fa_ask_press = UF_NONE;
    klogf("Files: asks '%s%s%s' (%s, Cancel)\n", fa_m->ask1, fa_m->ask2[0] ? " " : "", fa_m->ask2, fa_m->ask_label);
}

static void fa_ask_answer(bool yes)
{
    struct ui_files_view *v = &fa_m->view;
    enum fa_ask k = fa_ask;
    bool desk = fa_ask_desk;            /* 1.5 stage 15b: the desktop's question leaves Files' view alone */
    fa_ask = FA_ASK_NONE;
    fa_ask_desk = false;
    if (!desk) {
        v->mode = UI_FILES_LIST;
        v->hover = v->pressed = UF_NONE;
    }
    if (k == FA_ASK_MESSAGE) {          /* 1.6 stage 3: a message closed (OK, Enter or Esc) */
        fa_m->ask3[0] = '\0';
        klogf("Files: message closed\n");
        if (!desk)
            fa_count_status();
        return;
    }
    if (yes && k != FA_ASK_EXISTS && fa_job != FA_JOB_NONE) {
        /* 1.5 stage 17 (note (20)): Yes while an action runs is refused
         * (Restore's Keep both is that action's own question). */
        klogf("Files: the question's %s refused: an action is running (one action at a time)\n", fa_m->ask_label);
        if (fa_env.logging)
            kserialf("files: refused yes busy\n");
        if (desk)
            fa_dlg_message(FA_MSG_YES_BUSY);
        else
            fa_status(FA_MSG_YES_BUSY, true);
        return;
    }
    klogf("Files: the question answered: %s\n", yes ? fa_m->ask_label : "Cancel");
    switch (k) {
    case FA_ASK_DELETE:
    case FA_ASK_NOTRASH:
        if (yes)
            fa_job_begin(FA_JOB_DELETE, false);
        else if (!desk)
            fa_count_status();
        break;
    case FA_ASK_EMPTY:
        if (yes)
            fa_job_begin(FA_JOB_EMPTY, false);
        else if (!desk)
            fa_count_status();
        break;
    case FA_ASK_EXISTS:                 /* Restore: Keep both, or Cancel stops (Q5) */
        if (yes) {
            uint32_t pl = files_ops_parent_len(fa_m->info.path, fa_m->info.path_len);
            uint32_t off = files_ops_name_off(fa_m->info.path, fa_m->info.path_len);
            const char *nm = fa_m->info.path + off;
            bool folder = fa_fs_lstat(0, fa_m->jsrc) == FILES_K_DIR;
            fa_copy(fa_m->jdir, sizeof(fa_m->jdir), fa_m->info.path);
            fa_m->jdir[pl] = '\0';
            if (pl == 0)
                fa_copy(fa_m->jdir, sizeof(fa_m->jdir), "/");
            if (!files_unique_name(nm, fa_m->info.path_len - off, folder, FILES_VARIANT_RESTORED, fa_taken_in, 0,
                                   fa_m->slot) || !fa_join(fa_m->jdst, fa_m->jdir, fa_m->slot)) {
                fa_name_msg("Can't restore", files_entry_name(&fa_m->folder, fa_jitem),
                            ": too many items with this name.");
                fa_job_fail();
                break;
            }
            fa_step = FA_ST_RESTORE;
        } else {
            klogf("Files: Restore stopped: %u items restored\n", fa_jdone);
            fa_job_end(false);
        }
        break;
    default:
        break;
    }
}

/* ---- starting the actions ---- */

/* ---- 1.5 stage 15d: Copy as path (note (17)(c)) ---- */

/* The path text in scratch2 (len bytes, n paths) into the text clipboard;
 * the log never holds the paths. */
static void fa_paths_copied(uint32_t n, uint32_t len)
{
    if (ui_textclip_set(&fa_m->textclip, fa_m->scratch2, len))
        klogf("Files: Copy as path: %u path%s, %u bytes in the text clipboard\n", n, n == 1 ? "" : "s", len);
}

/* More than 4 KiB: nothing copied, the clipboard unchanged, the message. */
static void fa_paths_too_long(bool desk)
{
    klogf("Files: Copy as path refused: the paths are more than 4 KiB: the text clipboard unchanged\n");
    if (desk)
        fa_dlg_message("The paths are too long to copy (4 KiB at most).");
    else
        fa_status("The paths are too long to copy (4 KiB at most).", true);
}

/* One path (a card's mount point, a place, a path bar part). */
static void fa_copy_one_path(const char *path)
{
    uint32_t len = 0;
    if (!fa_m)
        return;
    if (!ui_textclip_path_add(fa_m->scratch2, UI_TEXTCLIP_MAX, &len, path, fa_len(path))) {
        fa_paths_too_long(false);
        return;
    }
    fa_paths_copied(1, len);
}

/* Files' selected items (the order shown), one path a line. */
static void fa_copy_path(void)
{
    uint32_t n = 0, len = 0;
    if (!fa_m || fa_m->view.trash)
        return;
    for (uint32_t i = 0; i < fa_m->folder.n && i < fa_m->list.n; i++) {
        if (!fa_m->items[i].selected)
            continue;
        if (!fa_join(fa_m->scratch, fa_m->path, files_entry_name(&fa_m->folder, i)) ||
            !ui_textclip_path_add(fa_m->scratch2, UI_TEXTCLIP_MAX, &len, fa_m->scratch, fa_len(fa_m->scratch))) {
            fa_paths_too_long(false);
            return;
        }
        n++;
    }
    if (n == 0) {
        klogf("Files: Copy as path: nothing selected: nothing copied\n");
        return;
    }
    fa_paths_copied(n, len);
}

/* Cut or Copy: every selected item (at most 64, Q-multi-select). */
static void fa_clip_set(bool cut)
{
    uint32_t n = fa_nsel();
    if (n == 0 || fa_m->view.trash || (cut && !fa_writable))
        return;
    if (cut && fa_refuse_protected(FILES_PROT_MOVE))    /* 1.5 stage 15d: a protected folder is never cut */
        return;
    if (n > FILES_CLIP_MAX) {
        fa_status("Only 64 items can be cut or copied at once.", true);
        return;
    }
    files_clip_begin(&fa_m->clip, cut);
    for (uint32_t i = 0; i < fa_m->folder.n && i < fa_m->list.n; i++)
        if (fa_m->items[i].selected) {
            if (!fa_join(fa_m->scratch, fa_m->path, files_entry_name(&fa_m->folder, i)) ||
                files_clip_add(&fa_m->clip, fa_m->scratch, fa_len(fa_m->scratch)) != FILES_CLIP_OK) {
                files_clip_clear(&fa_m->clip);
                fa_clip_changed();
                fa_status("This path is too long.", true);
                return;
            }
        }
    fa_count_status();
    klogf("Files: %u items %s from %s\n", n, cut ? "cut" : "copied", fa_m->path);
    fa_changed();                       /* 1.6a R3: the cut items' icons dimmed (or no longer) */
    fa_clip_changed();                  /* and the desktop's, when Files shows its folder */
}

/* Paste's (and since 1.5 stage 14b a drop's) target folder fa_m->jdir
 * checked by rule SL: every part a real folder; else the message. */
static bool fa_jdir_ok(void)
{
    uint32_t at = 0;
    enum files_target t = files_check_target(&fa_fs, fa_m->jdir, fa_m->scratch, &at);
    if (t == FILES_TARGET_OK)
        return true;
    char folder[FILES_PATH_MAX + 1], shown[96];
    uint32_t k = at <= fa_len(fa_m->jdir) ? at : 0;
    for (uint32_t i = 0; i < k; i++)
        folder[i] = fa_m->jdir[i];
    folder[k] = '\0';
    ui_name_shown(folder, shown, sizeof(shown));
    ksnprintf(fa_m->status, FA_STATUS_MAX, "Can't paste here: %s is not a folder.", shown);
    fa_m->view.status_error = true;
    return false;
}

/* Paste into the folder shown, or into folder item `into` (a menu's). */
static void fa_paste(int32_t into)
{
    if (files_clip_empty(&fa_m->clip) || fa_m->view.trash || !fa_writable)
        return;
    if (fa_one_action_refused(false))       /* 1.5 stage 17 (note (20)) */
        return;
    const char *dir = fa_m->path;
    if (into >= 0 && (uint32_t)into < fa_m->folder.n && fa_m->folder.e[into].kind == FILES_K_DIR) {
        if (!fa_join(fa_m->scratch2, fa_m->path, files_entry_name(&fa_m->folder, (uint32_t)into))) {
            fa_status("This path is too long.", true);
            return;
        }
        dir = fa_m->scratch2;
    }
    fa_copy(fa_m->jdir, sizeof(fa_m->jdir), dir);
    if (!fa_jdir_ok())
        return;
    fa_jmove = fa_m->clip.cut;
    fa_keep_status = false;
    fa_src_files();                     /* 1.5 stage 15b: Files' action */
    fa_job_begin(FA_JOB_PASTE, false);
}

/* Delete (Move to Trash; in the Trash, Delete permanently) and Shift+Delete. */
static void fa_delete(bool permanently, bool by_key)
{
    uint32_t n = fa_nsel();
    if (n == 0 || !fa_writable)
        return;
    if (fa_one_action_refused(false))       /* 1.5 stage 17 (note (20)) */
        return;
    if (fa_refuse_protected(FILES_PROT_DELETE))     /* 1.5 stage 15d: the whole action refused */
        return;
    fa_src_files();                     /* 1.5 stage 15b: Files' action (or question) */
    int32_t first = -1;
    bool all_trashable = true;
    for (uint32_t i = 0; i < fa_m->folder.n && i < fa_m->list.n; i++)
        if (fa_m->items[i].selected) {
            if (first < 0)
                first = (int32_t)i;
            if (!fa_join(fa_m->scratch, fa_m->path, files_entry_name(&fa_m->folder, i)) ||
                !files_ops_trashable(fa_m->scratch, fa_len(fa_m->scratch)))
                all_trashable = false;
        }
    const char *name = files_entry_name(&fa_m->folder, (uint32_t)first);
    if (fa_m->view.trash || permanently)
        fa_ask_open(FA_ASK_DELETE, n == 1 ? FILES_Q_DELETE_ONE : FILES_Q_DELETE_MANY, name, n, 0, by_key);
    else if (!all_trashable)            /* Q7: only items under /home/user go to the Trash */
        fa_ask_open(FA_ASK_NOTRASH, n == 1 ? FILES_Q_NOTRASH_ONE : FILES_Q_NOTRASH_MANY, name, n, 0, by_key);
    else
        fa_job_begin(FA_JOB_TRASH, false);
}

static void fa_empty(bool by_key)
{
    if (!fa_m->view.trash || !fa_writable || fa_m->folder.n == 0)
        return;
    if (fa_one_action_refused(false))       /* 1.5 stage 17 (note (20)) */
        return;
    fa_src_files();                     /* 1.5 stage 15b */
    fa_ask_open(FA_ASK_EMPTY, FILES_Q_EMPTY, 0, fa_m->folder.n, 0, by_key);
}

static void fa_restore(bool all)
{
    if (!fa_m->view.trash || !fa_writable || (!all && fa_nrestorable() == 0) || fa_m->folder.n == 0)
        return;
    if (fa_one_action_refused(false))       /* 1.5 stage 17 (note (20)) */
        return;
    fa_src_files();                     /* 1.5 stage 15b */
    fa_job_begin(FA_JOB_RESTORE, all);
}

/* Properties (D5): the info panel for item i, whatever it is. */
static void fa_properties(uint32_t i)
{
    if (i >= fa_m->folder.n)
        return;
    const struct files_entry *e = &fa_m->folder.e[i];
    const char *name = files_entry_name(&fa_m->folder, i);
    files_size_text(e->size, fa_m->panel_size);
    files_date_text(e->mtime, fa_m->panel_date);
    fa_m->view.panel_icon = fa_m->items[i].icon;
    fa_m->view.panel_values[0] = name;
    fa_m->view.panel_values[1] = fa_m->panel_size;
    fa_m->view.panel_values[2] = files_type_text((enum files_kind)e->kind, name, e->name_len);
    fa_m->view.panel_values[3] = fa_m->panel_date;
    fa_m->view.panel_has_app = !fa_m->view.trash && (e->kind == FILES_K_DIR ||
                               (e->kind == FILES_K_FILE &&
                                fa_same(files_type_text(FILES_K_FILE, name, e->name_len), "Text file")));
    fa_m->view.mode = UI_FILES_PANEL;
    fa_m->list.cursor = i;
}

/* Ctrl+A: every real item selected (never the limit's note). */
static void fa_select_all(void)
{
    ui_list_select_all(&fa_m->list);
    for (uint32_t i = fa_m->folder.n; i < fa_m->list.n; i++)
        fa_m->items[i].selected = false;
}

/* ---- 1.5 stage 15d: the text fields' and the Text Viewer's menus and
 * keys (note (17)(c)) ---- */

/* A rename field's menu at (x, y): Cut, Copy and Delete greyed with
 * nothing selected, Paste with no first line in the clipboard, Select all
 * in an empty field. */
static void fa_field_menu(const struct ui_textfield *t, enum fa_msrc src, int32_t x, int32_t y, bool by_key)
{
    uint16_t a, b;
    char one;
    uint8_t g = 0;
    if (!ui_textfield_selection(t, &a, &b))
        g |= (1u << 0) | (1u << 1) | (1u << 3);
    if (!fa_m || ui_textclip_first_line(fa_m->textclip.buf, fa_m->textclip.len, &one, 1) == 0)
        g |= 1u << 2;
    if (t->len == 0)
        g |= 1u << 4;
    fa_menu_src = src;
    if (fa_env.menu)
        fa_env.menu(UI_MENU_FIELD, x, y, by_key, g, 0, 0);
}

/* The Text Viewer's menu at (x, y): Copy greyed with nothing selected or
 * more than 4 KiB selected, Select all with nothing to select. */
static void fa_viewer_menu(int32_t x, int32_t y, bool by_key)
{
    if (!fa_v)
        return;
    uint32_t a, b;
    uint8_t g = 0;
    if (!ui_viewer_selection(&fa_v->v, &a, &b) || b - a > UI_TEXTCLIP_MAX || !fa_m)
        g |= 1u << 0;
    if (fa_vreading || fa_v->v.len == 0)
        g |= 1u << 1;
    fa_menu_src = FA_MSRC_VIEWER;
    if (fa_env.menu)
        fa_env.menu(UI_MENU_VIEWER, x, y, by_key, g, 0, 0);
}

/* Ctrl+X, Ctrl+C, Ctrl+V and Ctrl+A (no Shift, no Alt) pressed: the field's
 * row; else UI_MENU_NONE. */
static enum ui_menu_action fa_field_ctrl(const struct key_event *e)
{
    if (!(e->flags & KEY_PRESSED) || !(e->flags & KEY_CTRL) || (e->flags & (KEY_ALT | KEY_SHIFT)) ||
        e->keycode != KEY_CHAR)
        return UI_MENU_NONE;
    char c = e->ascii;
    if (c >= 1 && c <= 26)
        c = (char)(c + 'a' - 1);        /* a control code, as conskeys.c reads it */
    if (c >= 'A' && c <= 'Z')
        c = (char)(c + 'a' - 'A');
    return c == 'x' ? UI_MENU_E_CUT : c == 'c' ? UI_MENU_E_COPY : c == 'v' ? UI_MENU_E_PASTE
         : c == 'a' ? UI_MENU_E_SELECT_ALL : UI_MENU_NONE;
}

/* The Menu key or Shift+F10 (no Ctrl, no Alt) pressed. */
static bool fa_menu_key(const struct key_event *e)
{
    if (!(e->flags & KEY_PRESSED) || (e->flags & (KEY_CTRL | KEY_ALT)))
        return false;
    return e->keycode == KEY_MENU || (e->keycode == KEY_F10 && (e->flags & KEY_SHIFT));
}

/* A field's row a (a key or its menu) on field t: the result for the
 * caller (redraw on UI_TF_CHANGED or UI_TF_REFUSED); logged by its bytes,
 * never its text (the field's own state line shows the field). */
static enum ui_tf_result fa_field_do(struct ui_textfield *t, enum ui_menu_action a)
{
    uint16_t sa, sb;
    bool any = ui_textfield_selection(t, &sa, &sb);
    uint16_t before = t->len;
    enum ui_tf_result r = UI_TF_NONE;
    switch (a) {
    case UI_MENU_E_CUT:
        if (!any || !fa_m)
            break;
        r = ui_textfield_cut(t, &fa_m->textclip);
        if (r == UI_TF_CHANGED)
            klogf("Desktop: text cut: %u bytes (a rename field)\n", (uint32_t)(sb - sa));
        break;
    case UI_MENU_E_COPY:
        if (any)
            (void)files_app_text_copied(t->buf + sa, (uint32_t)(sb - sa), "a rename field");
        break;
    case UI_MENU_E_PASTE:
        if (!fa_m)
            break;
        r = ui_textfield_paste(t, &fa_m->textclip);
        if (r != UI_TF_NONE)
            klogf("Desktop: text pasted: %u bytes now in a rename field of %u%s\n", (uint32_t)t->len, (uint32_t)before,
                  r == UI_TF_REFUSED ? " (the field is full: the rest left out)" : "");
        break;
    case UI_MENU_E_DELETE:
        r = ui_textfield_delete(t);
        break;
    case UI_MENU_E_SELECT_ALL:
        ui_textfield_select_all(t);
        r = UI_TF_CHANGED;
        break;
    default:
        break;
    }
    return r;
}

/* A Files menu opened (D5): the item's or the empty space's. */
static void fa_open_menu(bool item, int32_t x, int32_t y, bool by_key)
{
    struct files_ops_state st = fa_ops_state();
    bool trash = fa_m->view.trash;
    enum ui_menu_kind k = trash ? (item ? UI_MENU_TRASH_ITEM : UI_MENU_TRASH_SPACE)
                                : (item ? UI_MENU_FILES_ITEM : UI_MENU_FILES_SPACE);
    enum files_ops_menu om = trash ? (item ? FILES_OPS_MENU_TRASH_ITEM : FILES_OPS_MENU_TRASH_SPACE)
                                   : (item ? FILES_OPS_MENU_ITEM : FILES_OPS_MENU_SPACE);
    uint8_t ticked = 0;
    if (!item && fa_m->folder.show_hidden)
        ticked = (uint8_t)(1u << (trash ? 2 : 4));      /* Show hidden files (1.5 stage 15b: row 4, after Refresh) */
    uint16_t g = files_ops_greyed(om, &st), alt = 0;
    if (k == UI_MENU_FILES_ITEM)
        fa_pin_bits(false, &g, &alt);   /* 1.5 stage 15e: Pin to M panel (row 8) */
    if (k == UI_MENU_FILES_ITEM)
        fa_tpin_bits(false, &g, &alt);  /* 1.5 stage 15f: Pin to taskbar (row 9) */
    fa_menu_src = FA_MSRC_FILES;        /* 1.5 stage 15b: its rows are Files' */
    fa_changed();
    if (fa_env.menu)
        fa_env.menu(k, x, y, by_key, g, ticked, alt);
}

/* 1.6a R3: the header's "..." menu (UI_MENU_FILES_MORE). Its rows: the
 * view's header buttons that did not fit (lay.fold, from the left), each
 * doing what its button does and greyed when the button would be; then
 * the view's own rows: a folder New File, Open (Enter), Rename (F2), a
 * divider and Show hidden files (ticked while shown); the Trash a divider
 * and Show hidden files; This PC Refresh (F5). Opened below the "..."
 * button, its right edge at the button's. */
static enum ui_files_part fa_more_parts[UI_MENU_ROWS_MAX];  /* each row's header button, or UF_NONE */
/* Every folded button and a folder view's 4 own rows fit in the menu (the review, R3-2). */
_Static_assert(UI_FILES_FOLD_MAX + 4 <= UI_MENU_ROWS_MAX, "the \"...\" menu's rows do not fit");

static enum ui_menu_action fa_more_act(enum ui_files_part p)
{
    switch (p) {
    case UF_NEWFOLDER:   return UI_MENU_F_NEW_FOLDER;
    case UF_NEWFILE:     return UI_MENU_F_NEW_FILE;
    case UF_CUT:         return UI_MENU_F_CUT;
    case UF_COPY:        return UI_MENU_F_COPY;
    case UF_PASTE:       return UI_MENU_F_PASTE;
    case UF_TRASH:       return UI_MENU_F_TRASH;
    case UF_TDELETE:     return UI_MENU_F_DELETE;
    case UF_RESTORE:     return UI_MENU_F_RESTORE;
    case UF_RESTORE_ALL: return UI_MENU_F_RESTORE_ALL;
    case UF_EMPTY:       return UI_MENU_F_EMPTY;
    case UF_OPEN:        return UI_MENU_F_OPEN;
    case UF_RENAME:      return UI_MENU_F_RENAME;
    case UF_HIDDEN:      return UI_MENU_F_HIDDEN;
    case UF_VIEW:        return UI_MENU_F_VIEW;
    default:             return UI_MENU_NONE;
    }
}

static void fa_more_open(bool by_key)
{
    struct ui_files_view *v = &fa_m->view;
    struct ui_files_layout lay;
    struct ui_menu_more_row rows[UI_MENU_ROWS_MAX];
    uint16_t g = 0, ticked = 0;
    int n = 0;
    fa_update_view();
    ui_files_layout(fa_env.files->r, fa_env.scale, fa_env.fonts->regular, v, &lay);
    /* The view's own rows after the folded buttons (a divider before Show hidden files). */
    static const enum ui_files_part fa_more_folder[] = { UF_NEWFILE, UF_OPEN, UF_RENAME, UF_HIDDEN };
    static const enum ui_files_part fa_more_trash[] = { UF_HIDDEN };
    const enum ui_files_part *own = v->trash ? fa_more_trash : fa_more_folder;
    int nown = v->thispc ? 0 : v->trash ? 1 : 4;
    for (int i = 0; i < lay.nfold + nown + (v->thispc ? 1 : 0) && n < UI_MENU_ROWS_MAX; i++) {
        enum ui_files_part p = i < lay.nfold ? (enum ui_files_part)lay.fold[i]
                             : i - lay.nfold < nown ? own[i - lay.nfold] : UF_NONE;
        struct ui_menu_more_row *r = &rows[n];
        r->divider = p == UF_HIDDEN;
        r->hint = 0;
        if (p == UF_NONE) {             /* This PC: Refresh */
            r->label = "Refresh";
            r->icon = UI_ICON_NONE;
            r->act = UI_MENU_F_REFRESH;
            r->hint = "F5";
        } else {
            r->label = p == UF_VIEW ? (fa_m->list.view == UI_LIST_GRID ? "List view" : "Grid view")
                                    : ui_files_button_labels[p];
            r->icon = p == UF_VIEW ? (fa_m->list.view == UI_LIST_GRID ? UI_ICON_LIST : UI_ICON_GRID)
                                   : ui_files_button_icons[p];
            r->act = fa_more_act(p);
            r->hint = p == UF_OPEN ? "Enter" : p == UF_RENAME ? "F2" : 0;
            if (!v->enabled[p])
                g |= (uint16_t)(1u << n);
            if (p == UF_HIDDEN && fa_m->folder.show_hidden)
                ticked |= (uint16_t)(1u << n);
        }
        fa_more_parts[n] = p;
        n++;
    }
    for (int i = n; i < UI_MENU_ROWS_MAX; i++)
        fa_more_parts[i] = UF_NONE;
    ui_menu_more_set(rows, n);
    struct rect b = lay.button[UF_MORE];
    int32_t x = b.x + b.w - ui_px(264, fa_env.scale), y = b.y + b.h + ui_px(4, fa_env.scale);
    if (x < fa_env.files->r.x)
        x = fa_env.files->r.x;
    klogf("Files: the \"...\" menu: %d rows (%d folded buttons)\n", n, (int)lay.nfold);
    fa_menu_src = FA_MSRC_MORE;
    fa_changed();
    if (fa_env.menu)
        fa_env.menu(UI_MENU_FILES_MORE, x, y, by_key, g, ticked, 0);
}

/* 1.6a R3: a "..." row chosen: its button's action (fa_button checks it is
 * still enabled), This PC's Refresh. */
static void fa_more_do(enum ui_menu_action a)
{
    if (a == UI_MENU_F_REFRESH) {
        fa_refresh();
        return;
    }
    for (int i = 0; i < UI_MENU_ROWS_MAX; i++)
        if (fa_more_parts[i] != UF_NONE && fa_more_act(fa_more_parts[i]) == a) {
            fa_button(fa_more_parts[i]);
            return;
        }
}

/* ---- the Text Viewer ---- */

static void fa_vlog(void)
{
    uint32_t a, b;
    bool sel = fa_v && ui_viewer_selection(&fa_v->v, &a, &b);
    /* 1.5 stage 15d: " sel=<a>,<b>" (the bytes [a, b)) only while a selection exists */
    if (!fa_env.logging || !fa_v || !fa_env.viewer->open)
        return;
    if (sel)
        kserialf("viewer: state top=%u cut=%u sb=%u len=%u reading=%u sel=%u,%u\n", fa_v->v.top,
                 fa_v->v.cut ? 1u : 0u, (uint32_t)fa_v->v.sb, fa_v->v.len, fa_vreading ? 1u : 0u, a, b);
    else
        kserialf("viewer: state top=%u cut=%u sb=%u len=%u reading=%u\n", fa_v->v.top, fa_v->v.cut ? 1u : 0u,
                 (uint32_t)fa_v->v.sb, fa_v->v.len, fa_vreading ? 1u : 0u);
}

static void fa_vchanged(void)
{
    fa_damage(fa_env.viewer);
    fa_vlog();
}

static void fa_open_viewer(const char *path, const char *name, uint64_t size)
{
    struct ui_window *w = fa_env.viewer;
    if (!fa_v) {
        uint32_t tables = 0;
        const char *why = 0;
        uint32_t before = pmm_free_pages();
        if (!fa_area(VM_VIEWER_BASE, FA_VPAGES, false, &tables, &why)) {
            klogf("Text Viewer: not enough memory (%s): not opened\n", why);
            fa_status("Not enough memory to open this file.", true);
            return;
        }
        fa_vpages_mapped = FA_VPAGES;
        fa_v = (struct fa_vmem *)(uintptr_t)VM_VIEWER_BASE;
        klogf("Text Viewer: opened at %s: %u pages of free RAM at 0x%016llx, zeroed; %u page tables added (free "
              "pages %u -> %u)\n", path, FA_VPAGES, (ull)VM_VIEWER_BASE, tables, before, pmm_free_pages());
    }
    fa_copy(fa_v->path, sizeof(fa_v->path), path);
    ui_name_shown(name, fa_v->title, sizeof(fa_v->title));
    fa_v->v.buf = fa_v->buf;
    fa_v->v.len = 0;
    fa_v->v.top = 0;
    fa_v->v.sb = UI_SB_NORMAL;
    fa_v->v.sel = false;                /* 1.5 stage 15d: nothing selected */
    fa_v->v.sel_anchor = fa_v->v.sel_end = 0;
    fa_v->v.cut = size > UI_VIEWER_MAX;
    fa_vreading = true;
    fa_vread_t0 = fa_now;               /* 1.5 stage 14b: the busy pointer after FA_BUSY_TICKS */
    fa_voff = 0;
    fa_vsize = size;
    fa_vholds = 0;
    w->name = "Text Viewer";
    w->title = fa_v->title;
    /* 1.5 stage 15f: its file's pin, if the file can be pinned */
    w->pin_key = pins_check(fa_v->path, fa_len(fa_v->path)) == PINS_OK ? fa_v->path : 0;
    if (w->open) {
        fa_vchanged();
        return;
    }
    int32_t s = (int32_t)fa_env.scale;
    w->w = ui_px(UI_VIEWER_W_DP, (uint32_t)s);
    w->h = ui_px(UI_VIEWER_H_DP, (uint32_t)s);
    if (w->w > fa_env.area_w)
        w->w = fa_env.area_w;
    if (w->h > fa_env.area_h)
        w->h = fa_env.area_h;
    w->min_w = ui_px(UI_VIEWER_MIN_W_DP, (uint32_t)s);
    w->min_h = ui_px(UI_VIEWER_MIN_H_DP, (uint32_t)s);
    if (w->min_w > w->w)
        w->min_w = w->w;
    if (w->min_h > w->h)
        w->min_h = w->h;
    if (!fa_env.open(w)) {
        files_app_closed(w);
        fa_status("Not enough memory to open this file.", true);
        return;
    }
    fa_vlog();
}

/* One hold of the Text Viewer's reading: at most FA_CHUNK bytes. */
static void fa_vread_hold(void)
{
    struct vfs *v = vfs_root();
    struct vnode *n = 0;
    fd_vfs_acquire();
    int r = fa_lookup_locked(fa_v->path, &n);
    int64_t got = 0;
    if (r == 0 && (n->type != VNODE_FILE || vnode_is_link(n)))
        r = -FS_EINVAL;                     /* never a folder, never a link (rule SL) */
    if (r == 0) {
        uint64_t want = UI_VIEWER_MAX - fa_voff;
        if (want > FA_CHUNK)
            want = FA_CHUNK;
        got = want ? vfs_read(v, n, fa_voff, fa_v->buf + fa_voff, want) : 0;
        if (fa_voff == 0)
            fa_vsize = n->size;
    }
    fd_vfs_release();
    fa_vholds++;
    if (r < 0 || got < 0) {
        fa_vreading = false;
        klogf("Text Viewer: read %s: stopped (error %d) after %llu bytes\n", fa_v->path,
              r < 0 ? -r : (int)-got, (ull)fa_voff);
    } else {
        fa_voff += (uint64_t)got;
        fa_v->v.len = (uint32_t)fa_voff;
        if (got == 0 || fa_voff >= UI_VIEWER_MAX) {
            fa_vreading = false;
            fa_v->v.cut = fa_vsize > UI_VIEWER_MAX;
            klogf("Text Viewer: read %s: %llu bytes in %u holds of at most %u%s\n", fa_v->path, (ull)fa_voff,
                  fa_vholds, FA_CHUNK, fa_v->v.cut ? " (only the first 64 KiB)" : "");
        }
    }
    fa_vchanged();
}

/* ---- the desktop's calls ---- */

void files_app_options(bool nomem, bool fill, bool movehold)
{
    fa_opt_nomem = nomem;
    fa_opt_fill = fill;
    fa_opt_movehold = movehold;         /* 1.6a S3c */
}

void files_app_stophold_option(bool on)
{
    fa_opt_stophold = on;
    fa_stophold_said = false;
}

void files_app_savehold_option(bool on)
{
    fa_opt_savehold = on;
}

void files_app_deskfail_option(bool on)
{
    fa_opt_deskfail = on;
}

void files_app_setup(const struct files_app_env *env)
{
    /* Field by field: no struct copy the compiler could turn into a
     * library call (the kernel has no memcpy). */
    fa_env.files = env->files;
    fa_env.viewer = env->viewer;
    fa_env.scale = env->scale;
    fa_env.fonts = env->fonts;
    fa_env.area_w = env->area_w;
    fa_env.area_h = env->area_h;
    fa_env.damage = env->damage;
    fa_env.open = env->open;
    fa_env.logging = env->logging;
    fa_env.menu = env->menu;            /* 1.5 stage 13: the Files menus (D5) */
    fa_env.taskbar = env->taskbar;      /* 1.5 stage 15f: the taskbar's pins */
    struct ui_window *w = fa_env.files;
    w->name = "Files";
    w->title = "Files";
    w->icon = UI_ICON_FOLDER;
    w->pin_key = "Files";               /* 1.5 stage 15f: the Files app's pin */
    w->tile = UI_TILE_FILES;            /* 1.6a R4-2c: its taskbar tile */
    w->paint = files_app_paint;
    w->grows = true;
    w->fx = true;                       /* 1.6a R3: the v0.3 frame on every window */
    w->header = true;                   /* 1.6a R3: the 48 dp integrated header (its grip: fa_grip_set) */
    struct ui_window *t = fa_env.viewer;
    t->name = "Text Viewer";
    t->title = "Text Viewer";
    t->icon = UI_ICON_TEXTFILE;
    t->paint = files_app_viewer_paint;
    t->esc_closes = true;
    t->buttons = UI_WIN_MINIMISE | UI_WIN_MAXIMISE;
    t->resizable = true;
    t->grows = true;
    t->fx = true;                       /* 1.6a R3 */
}

void files_app_live_home(void)
{
    uint32_t made = 0;
    fd_vfs_acquire();
    int r = vfs_live_home(&made);
    fd_vfs_release();
    if (r < 0) {
        klogf("home: Live mode: the home folders not made (error %d)\n", -r);
        return;
    }
    klogf("home: Live mode: /home/user and its 6 folders made in memory (Desktop, Documents, Downloads, Pictures, "
          "Music, Videos)\n");
    (void)made;
    if (!fa_opt_fill)
        return;
    int fr = fa_create(FILES_HOME "/Many", true);
    uint32_t files = 0;
    char path[48];
    for (uint32_t i = 1; fr == 0 && i <= 1005; i++) {
        ksnprintf(path, sizeof(path), FILES_HOME "/Many/item-%04u.txt", i);
        fr = fa_create(path, false);
        if (fr == 0)
            files++;
    }
    klogf("Files fill test: /home/user/Many with %u empty files (test option filesfill)%s\n", files,
          fr == 0 ? "" : ": stopped by an error");
}

static void fa_desk_read_start(void);  /* 1.5 stage 15b: the desktop's icons, below */
static void fa_desk_changed(void);
static void fa_desk_log(void);

/* 1.5 stage 15b (D1): Files' memory and the desktop icons' mapped and
 * zeroed once (fa_area zeroes every page through its new mapping), kept
 * until the power-off; on a failure (filesnomem: the last page of Files'
 * area refused) every page is given back and the desktop shows only the
 * Trash icon. The clipboard is set up here, once. */
void files_app_start(void)
{
    uint32_t tables = 0, dtables = 0, before = pmm_free_pages();
    const char *why = 0;
    desk_icons_init(&fa_di, (struct rect){ 0, 0, fa_env.area_w, fa_env.area_h }, fa_env.scale, 0);
    if (!fa_area(VM_FILES_BASE, FA_PAGES, fa_opt_nomem, &tables, &why)) {
        fa_nomem_why = why;
        klogf("Files: not enough memory for Files and the desktop's icons (%s): only the Trash icon on the desktop, "
              "the Files window shows only its message\n", why);
        fa_desk_changed();
        return;
    }
    if (!fa_area(VM_DESKF_BASE, FA_DPAGES, false, &dtables, &why)) {
        fa_unarea(VM_FILES_BASE, FA_PAGES);
        fa_nomem_why = why;
        klogf("Files: not enough memory for Files and the desktop's icons (%s): only the Trash icon on the desktop, "
              "the Files window shows only its message\n", why);
        fa_desk_changed();
        return;
    }
    /* 1.6 stage 3 (Q1): the undo history's own area, with the two above
     * (all three or none; the free pages of the line below are those
     * after Files' and the desktop's areas, as before). */
    uint32_t mid = pmm_free_pages(), utables = 0;
    if (!fa_area(VM_UNDO_BASE, FA_UPAGES, false, &utables, &why)) {
        fa_unarea(VM_DESKF_BASE, FA_DPAGES);
        fa_unarea(VM_FILES_BASE, FA_PAGES);
        fa_nomem_why = why;
        klogf("Files: not enough memory for Files and the desktop's icons (%s): only the Trash icon on the desktop, "
              "the Files window shows only its message\n", why);
        fa_desk_changed();
        return;
    }
    fa_pages_mapped = FA_PAGES;
    fa_m = (struct fa_mem *)(uintptr_t)VM_FILES_BASE;
    fa_d = (struct fa_dmem *)(uintptr_t)VM_DESKF_BASE;
    files_clip_init(&fa_m->clip, fa_m->clip_store);     /* 1.5 stage 13 (Q8); 1.5 stage 15b: once, shared */
    for (uint32_t k = 0; k < 2; k++)
        files_folder_init(&fa_d->folder[k], fa_d->entries[k], FA_DESK_ITEMS, fa_d->names[k], FA_DESK_NAMES, false);
    for (uint32_t i = 0; i < DESK_ICONS_MAX; i++) {     /* 1.6a D1: no place yet: packed */
        fa_d->lay_want[i] = (struct desk_place){ -1, -1 };
        fa_d->lay_cell[i] = (uint16_t)i;
        fa_d->lay_at[i] = (struct desk_place){ -1, -1 };
    }
    desk_settings_default(&fa_d->lay_set);              /* 1.6a D2 */
    fa_d->lay_held = -1;
    fa_di.cells = fa_d->lay_cell;
    fa_dcur = 0;
    fa_job = FA_JOB_NONE;
    fa_step = FA_ST_ITEM;
    fa_ask = FA_ASK_NONE;
    fa_jinfo_made = false;
    fa_src_files();
    klogf("Files: memory for Files and the desktop's icons mapped when the desktop starts: %u pages of free RAM at "
          "0x%016llx and %u at 0x%016llx, zeroed once; %u page tables added (free pages %u -> %u)\n", FA_PAGES,
          (ull)VM_FILES_BASE, FA_DPAGES, (ull)VM_DESKF_BASE, tables + dtables, before, mid);
    undo_init(&fa_u->hist, fa_u_arena, FA_UNDO_ARENA);     /* 1.6 stage 3: empty at every start */
    klogf("Files: undo history: %u pages of free RAM at 0x%016llx, zeroed once; in memory only, empty at every "
          "start\n", FA_UPAGES, (ull)VM_UNDO_BASE);
    (void)utables;                      /* inside Files' page table (vm_layout.h): none added */
    fa_pins_load();                     /* 1.5 stage 15e: the M panel's pins (Live mode: none yet) */
    fa_desk_read_start();
}

/* 1.5 stage 15b: where the next open starts (a desktop icon's Open or
 * Properties), else Home. */
static const char *fa_open_path;
static enum files_view fa_open_view;

void files_app_open(void)
{
    struct ui_window *w = fa_env.files;
    uint32_t s = fa_env.scale;
    /* 1.5 stage 15b (D1): no memory is mapped here; Files' memory was
     * mapped when the desktop started (or could not be). */
    fa_nomem_view = !fa_m;
    if (fa_nomem_view) {
        klogf("Files: not enough memory (%s): only the message shown\n", fa_nomem_why ? fa_nomem_why : "none mapped");
        w->w = ui_px(480, s);
        w->h = ui_px(120, s);
        w->buttons = 0;
        w->resizable = false;
        w->esc_closes = false;
    } else {
        /* 1.5 stage 15b (D1): the window's part zeroed again (as the
         * whole area was at each open before); the shared part (the
         * clipboard, an action of the desktop's) stays. */
        uint8_t *wp = (uint8_t *)fa_m;
        for (uint32_t k = 0; k < FA_WINDOW_BYTES; k++)
            wp[k] = 0;
        w->w = ui_px(UI_FILES_W_DP, s);
        w->h = ui_px(UI_FILES_H_DP, s);
        if (w->w > fa_env.area_w)
            w->w = fa_env.area_w;
        if (w->h > fa_env.area_h)
            w->h = fa_env.area_h;
        w->min_w = ui_px(UI_FILES_MIN_W_DP, s);
        w->min_h = ui_px(UI_FILES_MIN_H_DP, s);
        if (w->min_w > w->w)
            w->min_w = w->w;
        if (w->min_h > w->h)
            w->min_h = w->h;
        w->buttons = UI_WIN_MINIMISE | UI_WIN_MAXIMISE;
        w->resizable = true;
        w->esc_closes = false;
        files_history_init(&fa_m->hist, fa_m->hist_store);
        /* 1.5 stage 15b: the clipboard and an action of the desktop's
         * (with its question) are kept (files_app_start set them up). */
        fa_tinfo_on = fa_keep_status = false;
        fa_menu_item = -1;
        files_folder_init(&fa_m->folder, fa_m->entries, FILES_MAX_ENTRIES, fa_m->names, sizeof(fa_m->names), false);
        ui_list_init(&fa_m->list, UI_LIST_DETAILS, fa_m->items, 0, ui_files_panel_labels, (struct rect){ 0, 0, 0, 0 },
                     s);
        fa_m->view.mode = UI_FILES_LIST;
        fa_m->view.bar = !ext2_disk_mounted() ? UI_FILES_BAR_LIVE : ext2_disk_rw() ? UI_FILES_BAR_NONE
                                                                                    : UI_FILES_BAR_RO;
        fa_m->view.hover = fa_m->view.pressed = fa_m->view.tip = UF_NONE;
        fa_m->view.panel_icon = UI_ICON_NONE;
        fa_m->status[0] = '\0';
        fa_reading = fa_rename_after = false;
        fa_press_path = -1;
        fa_sb_drag = false;
        fa_tip_part = UF_NONE;
        fa_press = FA_PRESS_NONE;       /* 1.5 stage 14b: no press, band or drag yet */
        fa_band = false;
        /* 1.5 stage 15b: a drag of the desktop's and an action of the
         * desktop's (a drop's Paste) go on. */
        if (!fa_drag_desk) {
            fa_drag = false;
            fa_badge_r = (struct rect){ 0, 0, 0, 0 };
            fa_drop_item = fa_drop_place = -1;
        }
        if (fa_job == FA_JOB_NONE)
            fa_jdrag = false;
        fa_m->view.card_sel = fa_m->view.card_hover = -1;
        /* 1.5 stage 15b: or where a desktop icon asked (fa_files_show). */
        const char *start = fa_open_path ? fa_open_path : fa_is_folder(0, FILES_HOME) ? FILES_HOME : "/home";
        enum files_view sv = fa_open_path ? fa_open_view : FILES_VIEW_FOLDER;
        fa_open_path = 0;
        klogf("Files: opened at %s: its window's part of the memory at 0x%016llx zeroed (%u bytes; mapped since the "
              "desktop started)\n", start, (ull)VM_FILES_BASE, FA_WINDOW_BYTES);
        fa_go(sv, start);
    }
    if (!fa_env.open(w)) {
        klogf("Files: not opened (%u windows are open already)\n", (uint32_t)UI_WINDOWS_MAX);
        files_app_closed(w);
        return;
    }
    fa_changed();
    if (fa_nomem_view)
        fa_log_state();
}

static bool fa_gesture_cancel(const char *why);    /* 1.5 stage 14b: defined with the gestures below */

void files_app_closed(struct ui_window *w)
{
    if (w == fa_env.files) {
        /* 1.5 stage 13 (Q9): Files' own action stops; 1.5 stage 15b: an
         * action of the desktop's (or into the Desktop folder from it)
         * goes on. */
        if (!fa_jdesk && !fa_jdesk_dst && !fa_ask_desk)
            files_app_stop("the window was closed");
        /* 1.5 stage 17 (note (20) (f), the fresh-eyes review): Files' own
         * question with no action running is cancelled with its window,
         * as Windows treats closing a dialog's window (left waiting, it
         * refused every action until a restart). */
        if (fa_m && fa_job == FA_JOB_NONE && fa_ask != FA_ASK_NONE && !fa_ask_desk) {
            fa_ask = FA_ASK_NONE;
            fa_m->view.mode = UI_FILES_LIST;
            klogf("Files: question cancelled (the window was closed)\n");
            if (fa_env.logging)
                kserialf("files: question cancelled\n");
        }
        if (fa_m && !fa_drag_desk)
            fa_gesture_cancel("the window was closed");     /* 1.5 stage 14b */
        fa_press = FA_PRESS_NONE;
        fa_band = false;
        if (!fa_drag_desk) {
            fa_drag = false;
            fa_badge_r = (struct rect){ 0, 0, 0, 0 };
        }
        bool had = fa_m != 0;
        fa_reading = false;
        fa_nomem_view = false;
        /* 1.5 stage 15b (D1): the memory stays mapped for the desktop and
         * the clipboard (no page is unmapped or returned here). */
        if (had)
            klogf("Files: closed: its memory stays mapped for the desktop and the clipboard (%u pages at 0x%016llx)\n",
                  fa_pages_mapped, (ull)VM_FILES_BASE);
        else
            klogf("Files: closed (no memory was mapped)\n");
    } else if (w == fa_env.viewer) {
        uint32_t before = pmm_free_pages(), n = 0;
        bool had = fa_v != 0;
        w->pin_key = 0;                 /* 1.5 stage 15f: its path's memory goes */
        fa_v = 0;
        fa_vreading = false;
        w->title = "Text Viewer";
        if (had)
            n = fa_unarea(VM_VIEWER_BASE, fa_vpages_mapped);
        fa_vpages_mapped = 0;
        if (had)
            klogf("Text Viewer: closed: %u pages unmapped (TLB invalidated) and returned; free pages %u -> %u\n", n,
                  before, pmm_free_pages());
    }
}

static void fa_set_waited(void);        /* 1.6a S4c-2, at the end */

void files_app_stop(const char *why)
{
    if (!fa_m || fa_job == FA_JOB_NONE)
        return;
    bool undoing = fa_job == FA_JOB_UNDO;
    if (fa_job == FA_JOB_PASTE)
        fa_move_stopped(why);           /* 1.6a S3b: a move across filesystems: its own copies */
    bool partial = fa_job_clean();
    if (partial)
        klogf("Files: action stopped (%s): the partial copy removed\n", why);
    else
        klogf("Files: action stopped (%s)\n", why);
    if (undoing)
        fa_undo_stopped(why);           /* 1.6 stage 3: the items done stay done (Q3), L9 */
    else
        (void)fa_undo_commit();         /* 1.6 stage 3: the items done are recorded */
    fa_job = FA_JOB_NONE;
    fa_step = FA_ST_ITEM;
    fa_ask = FA_ASK_NONE;
    fa_jdrag = false;                   /* 1.5 stage 14b */
    fa_jdesk = fa_jdesk_dst = fa_ask_desk = false;  /* 1.5 stage 15b */
    if (fa_m->view.mode == UI_FILES_ASK)
        fa_m->view.mode = UI_FILES_LIST;
}

/* 1.5 stage 15c (note (17)): This PC's menus: card k's (Open, Properties)
 * or, with k < 0, the empty space's (Refresh). */
static void fa_pc_menu(int32_t k, int32_t x, int32_t y, bool by_key)
{
    fa_menu_src = k >= 0 ? FA_MSRC_PC_CARD : FA_MSRC_PC_SPACE;
    fa_msrc_card = k;
    fa_changed();
    if (fa_env.menu)
        fa_env.menu(k >= 0 ? UI_MENU_PC_CARD : UI_MENU_PC_SPACE, x, y, by_key, 0, 0, 0);
}

static struct files_ops_state fa_desk_state(void);  /* 1.5 stage 15b's, below */

/* path's parent and name for a location's Properties (fa_loc_parent,
 * fa_loc_name); false for "/" (no parent). */
static bool fa_loc_split(const char *path)
{
    if (!fa_m)                          /* 1.5 stage 15c: fa_loc_parent and fa_loc_name are in Files' memory */
        return false;
    uint32_t pl = fa_len(path), off = files_ops_name_off(path, pl), par = files_ops_parent_len(path, pl);
    if (pl <= 1 || off >= pl || par > FILES_PATH_MAX || pl - off > FILES_NAME_MAX)
        return false;
    for (uint32_t i = 0; i < par; i++)
        fa_loc_parent[i] = path[i];
    fa_loc_parent[par ? par : 1] = '\0';
    if (!par)
        fa_loc_parent[0] = '/';
    for (uint32_t i = off; i < pl; i++)
        fa_loc_name[i - off] = path[i];
    fa_loc_name[pl - off] = '\0';
    return true;
}

/* A location's menu: sidebar place k (the Trash's: Open, Empty Trash; This
 * PC's: Open; a folder's: Open, Properties), a tree row (its card's menu)
 * or path bar part k (Open where it jumps, Properties if it has a parent;
 * the folder shown: Properties only); nothing where no row could work. */
static void fa_loc_menu(enum ui_files_part part, int32_t k, int32_t x, int32_t y)
{
    if (!fa_m)                          /* fa_msrc_path is in Files' memory */
        return;
    struct ui_files_view *v = &fa_m->view;
    enum ui_menu_kind mk;
    uint8_t greyed = 0;
    if (part == UF_PLACE && k >= UI_FILES_PLACES) {             /* a tree row: its card */
        int32_t j = k - UI_FILES_PLACES;
        if (!fa_tree_open || j < 0 || (uint32_t)j >= fa_tree_n || !fa_card_open[fa_tree_card[j]])
            return;                     /* a row whose card opens nothing: no menu */
        fa_pc_menu(fa_tree_card[j], x, y, false);
        return;
    }
    if (part == UF_PLACE) {
        if (k < 0 || k >= UI_FILES_PLACES)
            return;
        fa_msrc_view = k == 7 ? FILES_VIEW_TRASH : k == 8 ? FILES_VIEW_THISPC : FILES_VIEW_FOLDER;
        fa_copy(fa_msrc_path, sizeof(fa_msrc_path), k == 7 ? FA_TFILES : k == 8 ? "/" : fa_place_paths[k]);
        if (k == 7) {
            struct files_ops_state st = fa_desk_state();
            st.writable = fa_home_writable;
            mk = UI_MENU_PLACE_TRASH;
            greyed = files_ops_greyed(FILES_OPS_MENU_DESK_TRASH, &st);
        } else {
            mk = k == 8 ? UI_MENU_LOC_OPEN : UI_MENU_LOC;
        }
    } else {
        enum files_view hv;
        const char *p;
        uint32_t pl;
        if (k < 0 || k >= (int32_t)fa_m->pb.n || k >= (int32_t)FILES_PB_MAX ||
            !files_history_current(&fa_m->hist, &hv, &p, &pl) || hv != FILES_VIEW_FOLDER || v->thispc || v->trash)
            return;
        uint32_t t = fa_m->pb.part[k].target;
        bool shown = t == 0 || t >= pl;             /* the folder shown */
        uint32_t len = shown ? pl : t;
        if (len > FILES_PATH_MAX)
            return;
        for (uint32_t i = 0; i < len; i++)
            fa_msrc_path[i] = p[i];
        fa_msrc_path[len] = '\0';
        fa_msrc_view = FILES_VIEW_FOLDER;
        bool root = len == 1 && fa_msrc_path[0] == '/';
        if (shown && root)
            return;                     /* "/" shown: neither row could work */
        /* 1.5 stage 15d: the path bar's own kinds, with Copy address (the part pressed) */
        mk = shown ? UI_MENU_PATH_SHOWN : root ? UI_MENU_LOC_OPEN : UI_MENU_PATH_PART;
    }
    fa_menu_src = FA_MSRC_LOC;
    fa_changed();
    if (fa_env.menu)
        fa_env.menu(mk, x, y, false, greyed, 0, 0);
}

/* 1.5 stage 15c: card k's info panel (Properties): its name, type, mount
 * points and figures. */
static void fa_pc_props(int32_t k)
{
    if (!fa_m)                          /* fa_cp_vals is in Files' memory */
        return;
    if (k < 0 || k >= (int32_t)fa_ncards || !fa_card_open[k])
        return;
    if (!fa_m->view.thispc) {           /* from a tree row while a folder is shown: This PC first */
        fa_go(FILES_VIEW_THISPC, "/");
        if (k >= (int32_t)fa_ncards || !fa_card_open[k])
            return;
    }
    const struct ui_files_card *cd = &fa_cards[k];
    bool memory = cd->icon == UI_ICON_MEMORY, disk = ext2_disk_mounted();
    fa_copy(fa_cp_vals[0], sizeof(fa_cp_vals[0]), cd->name);
    fa_copy(fa_cp_vals[1], sizeof(fa_cp_vals[1]), memory ? "Memory (RAM filesystem)"
                                                           : cd->ro ? "ext2 (read-only)" : "ext2");
    fa_copy(fa_cp_vals[2], sizeof(fa_cp_vals[2]), memory ? (disk ? "/, /tmp" : "/, /tmp, /home") : "/home");
    char t[FILES_SIZE_TEXT];
    files_size_text(cd->used, t);
    fa_copy(fa_cp_vals[3], sizeof(fa_cp_vals[3]), t);
    files_size_text(cd->total >= cd->used ? cd->total - cd->used : 0, t);
    fa_copy(fa_cp_vals[4], sizeof(fa_cp_vals[4]), t);
    files_size_text(cd->total, t);
    fa_copy(fa_cp_vals[5], sizeof(fa_cp_vals[5]), t);
    fa_cp_card = k;
    fa_m->view.card_sel = k;
    fa_m->view.mode = UI_FILES_PANEL;
    klogf("Files: This PC: Properties of '%s'\n", cd->name);
}

/* 1.5 stage 15c: the This PC tree folded or unfolded (unfolded: the
 * storage areas read again). */
static void fa_tree_toggle(void)
{
    fa_tree_open = !fa_tree_open;
    if (fa_tree_open)
        fa_pc_read();
    klogf("Files: This PC tree %s (%u storage areas)\n", fa_tree_open ? "unfolded" : "folded",
          fa_tree_open ? fa_tree_n : 0u);
}

void files_app_right(struct ui_window *top, int32_t x, int32_t y)
{
    /* 1.5 stage 15d: the Text Viewer's text: its menu. */
    if (fa_v && top == fa_env.viewer && !fa_env.viewer->minimised) {
        if (ui_rect_contains(ui_viewer_area(&fa_v->v, fa_env.viewer->r, fa_env.scale), x, y))
            fa_viewer_menu(x, y, false);
        return;
    }
    if (!fa_m || top != fa_env.files || fa_env.files->minimised)
        return;
    struct ui_files_view *v = &fa_m->view;
    /* 1.5 stage 15d: the rename field: its menu (the field stays open). */
    if (v->renaming && v->mode == UI_FILES_LIST && fa_m->list.cursor < fa_m->list.n &&
        ui_rect_contains(ui_files_field_rect(&fa_m->list, fa_m->list.cursor), x, y)) {
        fa_field_menu(&fa_m->field, FA_MSRC_FIELD, x, y, false);
        return;
    }
    if (v->mode != UI_FILES_LIST || v->renaming || fa_reading || fa_job != FA_JOB_NONE)
        return;
    if (fa_drag || fa_band)                 /* 1.5 stage 14b: no menu during a drag */
        return;
    struct ui_files_layout lay;
    int32_t index = -1;
    ui_files_layout(fa_env.files->r, fa_env.scale, fa_env.fonts->regular, v, &lay);
    fa_m->list.r = lay.content;
    enum ui_files_part part = ui_files_hit(&lay, v, fa_env.scale, fa_env.fonts->regular, x, y, &index);
    /* 1.5 stage 15c (note (17)): a sidebar place, a tree row, a path bar
     * part, This PC's cards and space. */
    if (part == UF_PLACE || part == UF_PATH) {
        fa_loc_menu(part, index, x, y);
        return;
    }
    if (part != UF_CONTENT)
        return;
    if (v->thispc) {
        if (index >= 0 && index < (int32_t)fa_ncards && !fa_card_open[index])
            return;                     /* a card that opens nothing: no menu */
        if (index >= 0)
            v->card_sel = index;
        fa_pc_menu(index, x, y, false);
        return;
    }
    struct ui_list *l = &fa_m->list;
    int32_t i = ui_list_item_at(l, x, y);
    if (i >= (int32_t)fa_m->folder.n)
        i = -1;                         /* the limit's note: as empty space */
    if (ui_scrollbar_hit(ui_list_sb_rect(l), ui_list_lines(l), ui_list_page(l), l->top, fa_env.scale, x, y) !=
        UI_SB_HIT_NONE)
        return;
    if (i >= 0) {
        if (!l->items[i].selected)
            ui_list_click(l, i, 0);     /* selected alone, unless part of the selection */
        l->cursor = (uint32_t)i;
        fa_menu_item = fa_m->folder.e[i].kind == FILES_K_DIR && fa_nsel() == 1 ? i : -1;
    } else {
        ui_list_click(l, -1, 0);        /* the selection cleared */
        fa_menu_item = -1;
    }
    fa_count_status();
    fa_open_menu(i >= 0, x, y, false);
}

static void fa_desk_menu(enum ui_menu_action a);  /* 1.5 stage 15b: the desktop's menus' rows, below */
static void fa_files_show(enum files_view view, const char *path, const char *select, bool panel);
static void fa_desk_empty(bool by_key);

static void fa_viewer_copy(void);           /* 1.5 stage 15d: with the Text Viewer's pointer, below */
static void fa_viewer_select_all(void);

void files_app_menu(enum ui_menu_action a)
{
    if (fa_menu_src == FA_MSRC_DESKTOP) {
        fa_menu_src = FA_MSRC_FILES;
        fa_desk_menu(a);
        return;
    }
    /* 1.5 stage 15d: a rename field's rows (Files' or the desktop's), the
     * Text Viewer's. */
    if (fa_menu_src == FA_MSRC_FIELD || fa_menu_src == FA_MSRC_DFIELD) {
        bool desk = fa_menu_src == FA_MSRC_DFIELD;
        fa_menu_src = FA_MSRC_FILES;
        if (desk ? !(fa_d && fa_drenaming) : !(fa_m && fa_m->view.renaming))
            return;                     /* the field closed meanwhile */
        struct ui_textfield *tf = desk ? &fa_d->field : &fa_m->field;
        struct rect fr = desk ? ui_desk_field_rect(&fa_di, (uint32_t)fa_di.cursor)
                              : ui_files_field_rect(&fa_m->list, fa_m->list.cursor);
        if (fa_field_do(tf, a) != UI_TF_NONE)
            ui_textfield_fit_font(tf, fr, fa_env.scale, fa_env.fonts->regular);
        if (desk)
            fa_desk_changed();
        else
            fa_changed();
        return;
    }
    if (fa_menu_src == FA_MSRC_VIEWER) {
        fa_menu_src = FA_MSRC_FILES;
        if (a == UI_MENU_E_COPY)
            fa_viewer_copy();
        else if (a == UI_MENU_E_SELECT_ALL)
            fa_viewer_select_all();
        return;
    }
    if (!fa_m || fa_m->view.mode != UI_FILES_LIST || fa_reading || fa_job != FA_JOB_NONE)
        return;
    if (fa_menu_src == FA_MSRC_MORE) {  /* 1.6a R3: the header's "..." menu */
        fa_menu_src = FA_MSRC_FILES;
        fa_update_view();
        fa_count_status();
        fa_more_do(a);
        fa_changed();
        return;
    }
    /* 1.5 stage 15c (note (17)): This PC's and the locations' rows. */
    if (fa_menu_src != FA_MSRC_FILES) {
        enum fa_msrc src = fa_menu_src;
        fa_menu_src = FA_MSRC_FILES;
        fa_count_status();
        if (src == FA_MSRC_PC_CARD && a == UI_MENU_F_OPEN)
            fa_pc_open(fa_msrc_card);
        else if (src == FA_MSRC_PC_CARD && a == UI_MENU_F_PROPERTIES)
            fa_pc_props(fa_msrc_card);
        else if (src == FA_MSRC_PC_CARD && a == UI_MENU_F_COPY_PATH && fa_msrc_card >= 0 &&
                 fa_msrc_card < (int32_t)fa_ncards && fa_card_open[fa_msrc_card])
            fa_copy_one_path(fa_card_open[fa_msrc_card]);   /* 1.5 stage 15d: the mount point Open goes to */
        else if (src == FA_MSRC_LOC && a == UI_MENU_F_COPY_PATH)
            fa_copy_one_path(fa_msrc_path);     /* 1.5 stage 15d: a place's path, a path bar part's address */
        else if (src == FA_MSRC_PC_SPACE && a == UI_MENU_F_REFRESH)
            fa_refresh();
        else if (src == FA_MSRC_LOC && a == UI_MENU_F_OPEN)
            fa_go(fa_msrc_view, fa_msrc_path);
        else if (src == FA_MSRC_LOC && a == UI_MENU_F_PROPERTIES && fa_loc_split(fa_msrc_path))
            fa_files_show(FILES_VIEW_FOLDER, fa_loc_parent, fa_loc_name, true);
        else if (src == FA_MSRC_LOC && a == UI_MENU_F_EMPTY)
            fa_desk_empty(false);
        fa_changed();
        return;
    }
    fa_update_view();
    fa_count_status();
    switch (a) {
    case UI_MENU_F_OPEN:
        if (fa_target() >= 0)
            fa_open_item((uint32_t)fa_target());
        break;
    case UI_MENU_F_CUT:
    case UI_MENU_F_COPY:
        fa_clip_set(a == UI_MENU_F_CUT);
        break;
    case UI_MENU_F_COPY_PATH:           /* 1.5 stage 15d */
        fa_copy_path();
        break;
    case UI_MENU_F_PASTE:
        fa_paste(fa_menu_item);
        break;
    case UI_MENU_F_RENAME:
        fa_rename_start();
        break;
    case UI_MENU_F_TRASH:
    case UI_MENU_F_DELETE:
        fa_delete(false, false);
        break;
    case UI_MENU_F_PROPERTIES:
        if (fa_target() >= 0)
            fa_properties((uint32_t)fa_target());
        break;
    case UI_MENU_F_NEW_FOLDER:
    case UI_MENU_F_NEW_FILE:
        fa_new(a == UI_MENU_F_NEW_FOLDER);
        break;
    case UI_MENU_F_HIDDEN:
        fa_button(UF_HIDDEN);
        break;
    case UI_MENU_F_REFRESH:             /* 1.5 stage 15b: the folder read again (no disk writes) */
        fa_refresh();
        break;
    case UI_MENU_F_UNDO:                /* 1.6 stage 3: the Files space menu's top rows */
    case UI_MENU_F_REDO:
        fa_undo_start(a == UI_MENU_F_REDO, false);
        break;
    case UI_MENU_F_RESTORE:
    case UI_MENU_F_RESTORE_ALL:
        fa_restore(a == UI_MENU_F_RESTORE_ALL);
        break;
    case UI_MENU_F_EMPTY:
        fa_empty(false);
        break;
    case UI_MENU_PIN:                   /* 1.5 stage 15e */
    case UI_MENU_UNPIN:
        fa_pin_do(a == UI_MENU_UNPIN, false);
        break;
    case UI_MENU_TPIN:                  /* 1.5 stage 15f */
    case UI_MENU_TUNPIN:
        fa_tpin_do(a == UI_MENU_TUNPIN, false);
        break;
    default:
        break;
    }
    fa_menu_item = -1;
    fa_changed();
}

static void fa_auto_scroll(uint64_t now);  /* 1.5 stage 14b: defined with the gestures below */
static void fa_desk_poll(void);             /* 1.5 stage 15b: the desktop's icons, at the end */

static bool fa_lay_busy(void);          /* 1.6a D1: the places, below */
static int fa_lay_save(const char *why);
static void fa_pins_waited(void);       /* 1.6a D2: the pins' saves that waited, below */

void files_app_poll(uint64_t now)
{
    fa_now = now;                       /* 1.5 stage 14b: the readings' start times */
    fa_auto_scroll(now);                /* 1.5 stage 14b: the band or a drag at an edge */
    if (fa_m && fa_reading) {
        if (fa_tinfo_on)
            fa_tinfo_step();            /* 1.5 stage 13: the Trash's info files */
        else
            fa_read_hold();
        if (!fa_reading)
            fa_changed();
    } else if (fa_m && fa_job != FA_JOB_NONE && fa_step != FA_ST_ASKING) {
        fa_job_step();                  /* 1.5 stage 13: one step of an action */
        if (fa_m->view.mode == UI_FILES_ASK || fa_reading)
            fa_changed();
    } else {
        /* 1.6a D1, the third review: the save that waited; 1.6a D2: not
         * under an open dialog (its message would replace it), with its
         * first reason; the pins' saves likewise. */
        if (fa_d && fa_d->lay_wait && !fa_lay_busy() && !fa_dreading && !fa_dwant && fa_dlg == FA_DLG_NONE)
            (void)fa_lay_save(fa_d->lay_why);
        fa_pins_waited();
        fa_set_waited();                /* 1.6a S4c-2: the settings' save that waited */
        fa_desk_poll();                 /* 1.5 stage 15b: a hold of the desktop's reading (one hold a pass) */
    }
    if (fa_v && fa_vreading)
        fa_vread_hold();
    if (fa_m && fa_tip_part != UF_NONE && fa_m->view.tip == UF_NONE && now - fa_tip_since >= UI_FILES_TIP_TICKS &&
        fa_m->view.hover == fa_tip_part && fa_m->view.enabled[fa_tip_part]) {
        fa_m->view.tip = fa_tip_part;
        fa_changed();
    }
}

/* ---- 1.5 stage 14b: box selection, drag and drop (notes (14), (15)) ---- */

static uint8_t fa_mods;                 /* Shift and Ctrl now (the pointer's packets and the keys) */
static bool fa_drag_on;                 /* the pointer over the Files window at the last move */

/* 1.5 stage 15b: the pointer is over the desktop itself (no window there,
 * above the taskbar): desktop.c tells it before each packet. */
static bool fa_over_desk;

/* The i-th selected item's name (files_ops_drop's names). 1.5 stage 15b:
 * the desktop's selected items when the drag is the desktop's. */
static const char *fa_drag_name(void *ctx, uint32_t i, uint32_t *len)
{
    (void)ctx;
    uint32_t k = 0;
    if (fa_drag_desk) {
        struct files_folder *f = &fa_d->folder[fa_dcur];
        for (uint32_t j = 0; j < f->n && j + 1u < fa_di.n; j++)
            if (fa_di.sel[j + 1u] && k++ == i) {
                *len = f->e[j].name_len;
                return files_entry_name(f, j);
            }
        *len = 0;
        return 0;
    }
    for (uint32_t j = 0; j < fa_m->folder.n && j < fa_m->list.n; j++)
        if (fa_m->items[j].selected && k++ == i) {
            *len = fa_m->folder.e[j].name_len;
            return files_entry_name(&fa_m->folder, j);
        }
    *len = 0;
    return 0;
}

/* 1.5 stage 15b: the folder the dragged items are in. */
static const char *fa_drag_dir(void)
{
    return fa_drag_desk ? FA_DESKTOP : fa_m->path;
}

/* The drag's target folder (fa_m->drop_path), in one hold: a real folder
 * (rule SL: a link is not one), on the items' folder's filesystem or not,
 * able to change or not. False if it is not a folder (no target). */
static bool fa_drop_fs(void)
{
    struct vnode *a = 0, *b = 0;
    fd_vfs_acquire();
    bool ok = fa_lookup_locked(fa_drag_dir(), &a) == 0 && fa_lookup_locked(fa_m->drop_path, &b) == 0 &&
              b->type == VNODE_DIR && !vnode_is_link(b);
    if (ok) {
        fa_drop_same = a->fs_id == b->fs_id;
        fa_drop_writable = vfs_writable(vfs_root(), b) == 0;
    }
    fd_vfs_release();
    return ok;
}

/* What a release at (x, y) would do (files_ops_drop); logged when it
 * changes; true if it changed. `on`: the pointer is over the Files window. */
static void fa_desk_damage_icon(int32_t i);    /* 1.5 stage 15b, below */

static bool fa_drag_target(bool on, int32_t x, int32_t y)
{
    struct ui_files_view *v = &fa_m->view;
    enum files_drop_target t = FILES_DT_NONE;
    int32_t item = -1, place = -1, dicon = -1;
    bool path = false;
    on = on && fa_env.files->open;      /* 1.5 stage 15b: a desktop drag with the window closed */
    fa_drag_on = on;
    if (!on && fa_over_desk && fa_d) {
        /* 1.5 stage 15b (note (14)): the desktop: the Trash icon, a folder
         * icon, a file icon (no target), or the Desktop folder itself. */
        int32_t i = desk_icons_at(&fa_di, x, y);
        struct files_folder *df = &fa_d->folder[fa_dcur];
        if (i == 0) {
            t = FILES_DT_TRASH;
            dicon = 0;
        } else if (i > 0 && (uint32_t)i - 1u < df->n) {
            dicon = i;
            path = df->e[i - 1].kind == FILES_K_DIR &&
                   fa_join(fa_m->drop_path, FA_DESKTOP, files_entry_name(df, (uint32_t)i - 1u));
            t = path ? FILES_DT_FOLDER : FILES_DT_FILE;
        } else if (fa_dexists) {
            path = fa_copy(fa_m->drop_path, sizeof(fa_m->drop_path), FA_DESKTOP);
            t = path ? FILES_DT_FOLDER : FILES_DT_NONE;
        }
        item = -2 - dicon;              /* a desktop target: never one of Files' items */
    }
    if (on) {
        struct ui_files_layout lay;
        int32_t index = -1;
        ui_files_layout(fa_env.files->r, fa_env.scale, fa_env.fonts->regular, v, &lay);
        fa_m->list.r = lay.content;
        enum ui_files_part part = ui_files_hit(&lay, v, fa_env.scale, fa_env.fonts->regular, x, y, &index);
        if (part == UF_CONTENT && v->mode == UI_FILES_LIST) {
            /* 1.5 stage 17 (note (19)(b)): a folder's row is that folder; a
             * file's row or the empty space the folder shown; the Trash
             * view the Trash; This PC nothing. */
            int32_t i = v->thispc ? -1 : ui_list_item_at(&fa_m->list, x, y);
            bool on_item = i >= 0 && i < (int32_t)fa_m->folder.n;
            switch (files_ops_list_target(v->thispc, v->trash, on_item,
                                          on_item && fa_m->folder.e[i].kind == FILES_K_DIR)) {
            case FILES_LT_ITEM:
                item = i;                       /* the row marked (list.drop); never a file's row */
                path = fa_join(fa_m->drop_path, fa_m->path, files_entry_name(&fa_m->folder, (uint32_t)i));
                t = path ? FILES_DT_FOLDER : FILES_DT_FILE;
                break;
            case FILES_LT_SHOWN:
                path = fa_copy(fa_m->drop_path, sizeof(fa_m->drop_path), fa_m->path);
                t = path ? FILES_DT_FOLDER : FILES_DT_NONE;
                break;
            case FILES_LT_TRASH:
                t = FILES_DT_TRASH;
                break;
            case FILES_LT_NONE:
                break;
            }
        } else if (part == UF_PLACE && index >= 0 && index < UI_FILES_PLACES) {
            place = index;
            if (index < 7) {
                path = fa_copy(fa_m->drop_path, sizeof(fa_m->drop_path), fa_place_paths[index]);
                t = path ? FILES_DT_FOLDER : FILES_DT_NONE;
            } else if (index == 7) {
                t = FILES_DT_TRASH;
            }
        }
    }
    bool moved = t != fa_drop_kind || item != fa_drop_item || place != fa_drop_place;
    if (moved) {
        fa_drop_kind = t;
        fa_drop_item = item;
        fa_drop_place = place;
        if (path && !fa_drop_fs())
            fa_drop_kind = FILES_DT_NONE;   /* not a real folder: no target */
    }
    /* 1.5 stage 15b: the items' folder and its state are the drag's
     * source's (Files' folder shown, or the Desktop folder). */
    const char *dir = fa_drag_dir();
    struct files_drop_in in = { fa_drop_kind, dir, fa_len(dir), fa_m->drop_path, fa_len(fa_m->drop_path), fa_drag_n,
                                fa_drag_name, 0, fa_drag_ctrl, fa_drop_same,
                                fa_drag_desk ? fa_dwritable : fa_writable, fa_drop_writable,
                                !fa_drag_desk && v->trash, fa_m->drag_prot };
    enum files_drop_why why = FILES_DW_OK;
    enum files_drop d = files_ops_drop(&in, &why);
    if (fa_drag_desk && fa_drag_n == 0) {      /* 1.6a D1: the Trash alone: no target, only a place */
        d = FILES_DROP_NO;
        why = FILES_DW_NOWHERE;
    }
    /* 1.5 stage 15b: the desktop's target icon marked while a drop there would do something. */
    int32_t mark = dicon >= 0 && d != FILES_DROP_NO ? dicon : -1;
    if (mark != fa_di.drop) {
        fa_desk_damage_icon(fa_di.drop);
        fa_di.drop = mark;
        fa_desk_damage_icon(mark);
        fa_desk_log();                  /* desktoplog: the mark as drawn */
    }
    if (!moved && d == fa_drop && why == fa_drop_why)
        return false;
    fa_drop = d;
    fa_drop_why = why;
    if (fa_env.logging) {
        const char *what = fa_drop_kind == FILES_DT_FOLDER ? fa_m->drop_path : fa_drop_kind == FILES_DT_TRASH ? "Trash"
                           : fa_drop_kind != FILES_DT_FILE ? "-"
                           : dicon > 0 ? files_entry_name(&fa_d->folder[fa_dcur], (uint32_t)dicon - 1u)
                                       : files_entry_name(&fa_m->folder, (uint32_t)item);
        kserialf("files: drag over %s %s%s%s%s\n", what, files_ops_drop_word(d), why != FILES_DW_OK ? " (" : "",
                 why != FILES_DW_OK ? files_ops_drop_why_word(why) : "", why != FILES_DW_OK ? ")" : "");
    }
    return true;
}

/* The badge (the item's icon and name, or "<n> items") below and right of
 * the pointer; its rectangle, empty without a drag. */
static struct rect fa_badge_rect(void)
{
    if (!fa_m || !fa_drag || fa_px < 0)
        return (struct rect){ 0, 0, 0, 0 };
    return ui_files_badge_rect(fa_px, fa_py, fa_env.scale, fa_env.fonts->regular, fa_badge_text);
}

/* The badge follows the pointer: the old place and the new one redrawn. */
static void fa_badge_move(void)
{
    struct rect n = fa_badge_rect();
    if (n.x == fa_badge_r.x && n.y == fa_badge_r.y && n.w == fa_badge_r.w && n.h == fa_badge_r.h)
        return;
    if (!ui_rect_empty(fa_badge_r))
        fa_env.damage(fa_badge_r);
    fa_badge_r = n;
    if (!ui_rect_empty(n))
        fa_env.damage(n);
}

void files_app_badge_paint(const struct ui_canvas *c)
{
    if (!fa_m || !fa_drag || ui_rect_empty(fa_badge_r))
        return;
    ui_files_badge_draw(c, fa_badge_r, fa_env.scale, fa_env.fonts->regular, fa_badge_icon, fa_badge_text);
}

static void fa_drag_stop(void)
{
    fa_drag = false;
    if (!ui_rect_empty(fa_badge_r))
        fa_env.damage(fa_badge_r);
    fa_badge_r = (struct rect){ 0, 0, 0, 0 };
    fa_drop = FILES_DROP_NO;
    fa_drop_why = FILES_DW_NOWHERE;
    fa_drop_kind = FILES_DT_NONE;
    fa_drop_item = fa_drop_place = -1;
    if (fa_di.drop >= 0) {              /* 1.5 stage 15b: the desktop's target icon unmarked */
        fa_desk_damage_icon(fa_di.drop);
        fa_di.drop = -1;
        fa_desk_log();                  /* desktoplog: unmarked */
    }
}

/* A press on an item moved past the threshold: the selection is dragged
 * (at most FILES_DRAG_MAX items). */
static void fa_drag_start(bool on, int32_t x, int32_t y)
{
    uint32_t n = fa_nsel();
    if (n == 0)
        return;
    if (n > FILES_DRAG_MAX) {
        fa_status("Only 64 items can be dragged at once.", true);
        klogf("Files: drag refused: %u items selected (at most %u)\n", n, FILES_DRAG_MAX);
        if (fa_env.logging)
            kserialf("files: drag refused %u\n", n);
        return;
    }
    fa_drag = true;
    fa_drag_desk = false;               /* 1.5 stage 15b: Files' items */
    fa_drag_n = n;
    fa_m->drag_prot = fa_first_protected() >= 0;    /* 1.5 stage 15d: copied, never moved */
    fa_drag_ctrl = (fa_mods & KEY_CTRL) != 0;
    fa_drop = FILES_DROP_NO;
    fa_drop_why = FILES_DW_NOWHERE;
    fa_drop_kind = FILES_DT_NONE;
    fa_drop_item = fa_drop_place = -2;  /* the first target always computed */
    int32_t first = -1;
    for (uint32_t i = 0; i < fa_m->folder.n && i < fa_m->list.n && first < 0; i++)
        if (fa_m->items[i].selected)
            first = (int32_t)i;
    fa_badge_icon = fa_m->items[first].icon;
    if (n == 1)
        fa_copy(fa_badge_text, sizeof(fa_badge_text), files_entry_name(&fa_m->folder, (uint32_t)first));
    else
        ksnprintf(fa_badge_text, sizeof(fa_badge_text), "%u items", n);
    klogf("Files: dragging %u item%s from %s\n", n, n == 1 ? "" : "s", fa_m->path);
    if (fa_env.logging)
        kserialf("files: drag start %u %s\n", n, fa_badge_text);
    fa_drag_target(on, x, y);
    fa_badge_move();
}

/* The release: the drop (the Paste job over the selection, or the Delete
 * key's Move to Trash), or nothing (logged with why). */
static void fa_desk_delete(bool permanently, bool by_key);     /* 1.5 stage 15b, below */
static void fa_desk_show_msg(void);

static const char *fa_desk_protected(bool say, enum files_prot_act a);     /* 1.5 stage 15d, below */

/* 1.6a D1 (R-18): a release now would move the desktop's dragged icons to
 * another place: a desktop drag over the desktop itself (no window), on
 * no icon or on one of the dragged ones. 1.6a D2: with Auto arrange on (no
 * cell is free, so the order could not be changed) or Align icons to grid
 * off (the free spot beside it), on a file's icon too: it takes no drop. A
 * folder's and the Trash's still do. */
static bool fa_lay_place_drop(int32_t x, int32_t y)
{
    if (!fa_d || !fa_drag || !fa_drag_desk || !fa_over_desk || fa_drag_on)
        return false;
    int32_t i = desk_icons_at(&fa_di, x, y);
    if (i < 0 || fa_di.sel[i])
        return true;
    const struct files_folder *f = &fa_d->folder[fa_dcur];
    return (fa_d->lay_set.automatic || !fa_d->lay_set.align) && i > 0 && (uint32_t)i - 1u < f->n &&
           f->e[i - 1].kind != FILES_K_DIR;
}

static void fa_lay_move(int32_t x, int32_t y);
static struct desk_place fa_lay_drop_place(int32_t x, int32_t y);

static void fa_drop_go(void)
{
    if (fa_lay_place_drop(fa_px, fa_py)) {     /* 1.6a D1: checked first: only places change */
        int32_t x = fa_px, y = fa_py;
        if (fa_env.logging)
            kserialf("files: drop place %u\n", fa_drag_n);     /* the drag's end (tests/qmp_desktop.py) */
        fa_drag_stop();
        fa_lay_move(x, y);
        return;
    }
    bool trash_stays = fa_drag_desk && fa_d && fa_di.n > 0 && fa_di.sel[0];     /* 1.6a D1 (the owner's Q1) */
    enum files_drop d = fa_drop;
    enum files_drop_why why = fa_drop_why;
    uint32_t n = fa_drag_n;
    bool desk = fa_drag_desk;           /* 1.5 stage 15b: the desktop's items */
    bool to_desk = fa_over_desk && !fa_drag_on;     /* dropped on the desktop itself */
    fa_drag_stop();
    if (d != FILES_DROP_NO && fa_one_action_refused(desk || to_desk))    /* 1.5 stage 17 (note (20)) */
        return;
    if (d == FILES_DROP_NO) {
        klogf("Files: drop refused (%s): nothing changed\n", files_ops_drop_why_word(why));
        if (fa_env.logging)
            kserialf("files: drop no (%s)\n", files_ops_drop_why_word(why));
        if (why == FILES_DW_PROTECTED) {        /* 1.5 stage 15d: the message names the folder */
            if (desk)
                (void)fa_desk_protected(true, FILES_PROT_MOVE);
            else
                (void)fa_refuse_protected(FILES_PROT_MOVE);
        }
        return;
    }
    if (d == FILES_DROP_TRASH) {
        klogf("Files: %u item%s dropped on the Trash\n", n, n == 1 ? "" : "s");
        if (fa_env.logging)
            kserialf("files: drop trash %u\n", n);
        if (desk) {
            fa_desk_delete(false, false);
        } else {
            fa_count_status();
            fa_delete(false, false);
        }
        return;
    }
    fa_copy(fa_m->jdir, sizeof(fa_m->jdir), fa_m->drop_path);
    if (!fa_jdir_ok()) {
        if (desk || to_desk)
            fa_desk_show_msg();         /* the message in the desktop's dialog */
        return;
    }
    if (trash_stays) {                  /* review F7: said only when the drop goes ahead */
        klogf("Files: desktop: the Trash icon stays in its place\n");
        if (fa_env.logging)
            kserialf("files: desk trash stays\n");
    }
    klogf("Files: %u item%s dropped into %s (%s)\n", n, n == 1 ? "" : "s", fa_m->jdir, files_ops_drop_word(d));
    if (fa_env.logging)
        kserialf("files: drop %s %u %s\n", files_ops_drop_word(d), n, fa_m->jdir);
    fa_jmove = d == FILES_DROP_MOVE;
    fa_keep_status = false;
    if (desk)
        fa_src_desk();
    else
        fa_src_files();
    if (to_desk && !desk && fa_d && fa_same(fa_m->jdir, FA_DESKTOP)) {
        /* 1.6a D1: Files' items dropped on the desktop land in the free
         * cells nearest the drop point (their reading's places). */
        fa_d->lay_drop_at = fa_lay_drop_place(fa_px, fa_py);
        fa_d->lay_drop = true;
        fa_d->lay_drop_end = false;
    }
    fa_job_begin(FA_JOB_PASTE, false);
    fa_jdrag = true;
    fa_jdesk_dst = to_desk;
}

/* Box selection: the band applied to the list (never the limit's note). */
static void fa_band_apply(void)
{
    struct ui_list *l = &fa_m->list;
    ui_list_band(l, fa_band_ax, fa_band_ay, fa_band_bx, fa_band_by, fa_m->band_base, fa_band_add);
    if (fa_m->folder.n < l->n)
        l->items[fa_m->folder.n].selected = false;
}

static void fa_band_end(bool cancel)
{
    struct ui_list *l = &fa_m->list;
    fa_band = false;
    if (cancel)
        for (uint32_t i = 0; i < l->n && i <= FILES_MAX_ENTRIES; i++)
            l->items[i].selected = fa_m->band_base[i] != 0;
    uint32_t n = fa_nsel();
    for (uint32_t i = 0; i < fa_m->folder.n && i < l->n; i++)
        if (l->items[i].selected) {
            l->cursor = l->anchor = i;  /* the focus on the first item selected */
            break;
        }
    klogf("Files: box selection %s: %u items selected\n", cancel ? "cancelled" : "done", n);
    if (fa_env.logging)
        kserialf("files: band %s %u\n", cancel ? "cancelled" : "done", n);
}

/* A left press in the content that may become a drag (on an item) or a
 * band (on empty space); the band keeps the selection it started from. */
static void fa_press_start(enum fa_press kind, int32_t i, int32_t x, int32_t y, uint8_t mods, bool defer)
{
    struct ui_list *l = &fa_m->list;
    fa_press = kind;
    fa_press_i = i;
    fa_press_x = x;
    fa_press_y = y;
    fa_press_mods = mods;
    fa_press_defer = defer;
    fa_press_cy = ui_list_content_y(l, y);
    for (uint32_t k = 0; k < l->n && k <= FILES_MAX_ENTRIES; k++)
        fa_m->band_base[k] = l->items[k].selected ? 1u : 0u;
}

/* The pointer moved with the button held since the press: past d(4) the
 * press becomes a drag or a band; true if it did. */
static bool fa_press_move(bool on, int32_t x, int32_t y)
{
    int32_t th = ui_px(4, fa_env.scale), dx = x - fa_press_x, dy = y - fa_press_y;
    if (dx < th && dx > -th && dy < th && dy > -th)
        return false;
    enum fa_press kind = fa_press;
    fa_press = FA_PRESS_NONE;
    if (kind == FA_PRESS_ITEM) {
        fa_drag_start(on, x, y);
        return true;
    }
    fa_band = true;
    fa_band_add = (fa_press_mods & KEY_CTRL) != 0;
    fa_band_ax = fa_press_x;
    fa_band_ay = fa_press_cy;
    fa_band_bx = x;
    fa_band_by = ui_list_content_y(&fa_m->list, y);
    fa_band_apply();
    return true;
}

/* Esc, the window closed: a press, a band or a drag ends, nothing done
 * (the band's selection put back); true if one was running. */
static bool fa_gesture_cancel(const char *why)
{
    bool any = fa_drag || fa_band || fa_press != FA_PRESS_NONE;
    if (fa_drag) {
        fa_drag_stop();
        klogf("Files: drag cancelled (%s): nothing changed\n", why);
        if (fa_env.logging)
            kserialf("files: drag cancelled (%s)\n", why);
    }
    if (fa_band)
        fa_band_end(true);
    fa_press = FA_PRESS_NONE;
    return any;
}

/* The band or a drag at the list's top or bottom edge: a line every
 * FA_AUTO_TICKS (a drag only with the pointer across the list's body). */
static void fa_auto_scroll(uint64_t now)
{
    if (!fa_m || !fa_env.files->open || !(fa_band || fa_drag) || now - fa_auto_at < FA_AUTO_TICKS || fa_px < 0)
        return;
    struct ui_list *l = &fa_m->list;
    struct rect b = ui_list_body(l);
    if (fa_drag && (!fa_drag_on || fa_px < b.x || fa_px >= (int64_t)b.x + b.w))
        return;
    int32_t dir = fa_py < b.y ? -1 : fa_py >= (int64_t)b.y + b.h ? 1 : 0;
    uint32_t t0 = l->top;
    if (!dir)
        return;
    ui_list_scroll(l, dir);
    if (l->top == t0)
        return;
    fa_auto_at = now;
    if (fa_band) {
        fa_band_by = ui_list_content_y(l, fa_py);
        fa_band_apply();
    }
    if (fa_drag)
        fa_drag_target(fa_drag_on, fa_px, fa_py);
    fa_changed();
}

/* This PC: a press on card k (-1: none): selected; a double click opens it. */
static void fa_pc_press(int32_t k, int32_t x, int32_t y, uint64_t now)
{
    fa_m->view.card_sel = k;
    if (ui_list_double(&fa_m->clicks, now * 10u, x, y, k, fa_env.scale) && k >= 0)
        fa_pc_open(k);
}

static void fa_files_pointer(bool on, int32_t x, int32_t y, bool down, bool up, uint8_t mods, uint64_t now)
{
    struct ui_files_view *v = &fa_m->view;
    struct ui_files_layout lay;
    uint32_t s = fa_env.scale;
    const struct font *f = fa_env.fonts->regular;
    ui_files_layout(fa_env.files->r, s, f, v, &lay);
    fa_m->list.r = lay.content;
    int32_t index = -1;
    enum ui_files_part part = on ? ui_files_hit(&lay, v, s, f, x, y, &index) : UF_NONE;
    bool changed = false;
    fa_mods = mods;                     /* 1.5 stage 14b: Ctrl copies a drop */
    /* The scroll bar's drag goes on wherever the pointer is. */
    if (fa_sb_drag) {
        uint32_t t = ui_scrollbar_drag(ui_list_sb_rect(&fa_m->list), ui_list_lines(&fa_m->list),
                                       ui_list_page(&fa_m->list), s, y);
        if (t != fa_m->list.top) {
            fa_m->list.top = t;
            changed = true;
        }
        if (up) {
            fa_sb_drag = false;
            fa_m->list.sb = UI_SB_NORMAL;
            changed = true;
        }
        if (changed)
            fa_changed();
        return;
    }
    /* 1.5 stage 14b: no button hover while dragging or drawing a band. */
    enum ui_files_part hover = part > UF_NONE && part < UF_BUTTONS && !fa_drag && !fa_band ? part : UF_NONE;
    if (hover != v->hover) {
        v->hover = hover;
        changed = true;
    }
    if (v->thispc) {                    /* 1.5 stage 14b: the card under the pointer */
        int32_t ch = part == UF_CONTENT ? index : -1;
        if (ch != v->card_hover) {
            v->card_hover = ch;
            changed = true;
        }
    }
    if (x != fa_px || y != fa_py) {         /* the tooltip waits for the pointer to rest */
        fa_px = x;
        fa_py = y;
        fa_tip_part = ui_files_square(hover) ? hover : UF_NONE;    /* 1.5 stage 13: every square */
        fa_tip_since = now;
        if (v->tip != UF_NONE) {
            v->tip = UF_NONE;
            changed = true;
        }
    }
    if (down) {
        if (v->tip != UF_NONE) {
            v->tip = UF_NONE;
            changed = true;
        }
        fa_tip_part = UF_NONE;
        if (v->renaming && part != UF_CONTENT) {
            fa_rename_submit();
            changed = true;
        }
        if (part > UF_NONE && part < UF_BUTTONS) {
            if (v->enabled[part]) {
                v->pressed = part;
                changed = true;
            }
        } else if (part == UF_PATH && !fa_reading && !v->renaming && v->mode == UI_FILES_LIST && fa_job == FA_JOB_NONE) {
            fa_press_path = index;
        } else if (part == UF_TREE && !fa_reading && !v->renaming && v->mode != UI_FILES_ASK &&
                   fa_job == FA_JOB_NONE) {
            fa_tree_toggle();           /* 1.5 stage 15c: the This PC tree */
            changed = true;
        } else if (part == UF_PLACE && index >= UI_FILES_PLACES && !fa_reading && !v->renaming &&
                   v->mode != UI_FILES_ASK && fa_job == FA_JOB_NONE) {
            int32_t j = index - UI_FILES_PLACES;        /* a tree row: its card's root */
            if (fa_tree_open && (uint32_t)j < fa_tree_n && fa_card_open[fa_tree_card[j]]) {
                fa_count_status();      /* a row whose card opens nothing: no click */
                fa_pc_open(fa_tree_card[j]);
            }
            changed = true;
        } else if (part == UF_PLACE && index >= 0 && index < UI_FILES_PLACES && !fa_reading && !v->renaming &&
                   v->mode != UI_FILES_ASK && fa_job == FA_JOB_NONE) {
            fa_count_status();
            if (index == 8) {           /* 1.5 stage 14b: This PC */
                if (!v->thispc || v->mode != UI_FILES_LIST)
                    fa_go(FILES_VIEW_THISPC, "/");
            } else if (index == 7) {    /* 1.5 stage 13: the Trash view */
                if (!v->trash || v->mode != UI_FILES_LIST)
                    fa_go(FILES_VIEW_TRASH, FA_TFILES);
            } else if (!fa_same(fa_m->path, fa_place_paths[index]) || v->mode != UI_FILES_LIST || v->trash ||
                       v->thispc) {
                fa_go(FILES_VIEW_FOLDER, fa_place_paths[index]);
            }
            changed = true;
        } else if (part == UF_CONTENT && v->mode == UI_FILES_LIST && !fa_reading && fa_job == FA_JOB_NONE) {
            struct ui_list *l = &fa_m->list;
            enum ui_sb_hit sh = ui_scrollbar_hit(ui_list_sb_rect(l), ui_list_lines(l), ui_list_page(l), l->top, s, x, y);
            if (sh == UI_SB_HIT_THUMB) {
                fa_sb_drag = true;
                l->sb = UI_SB_DRAG;
            } else if (sh == UI_SB_HIT_ABOVE || sh == UI_SB_HIT_BELOW) {
                ui_list_scroll(l, sh == UI_SB_HIT_ABOVE ? -(int32_t)ui_list_page(l) : (int32_t)ui_list_page(l));
            } else if (!v->renaming || !ui_rect_contains(ui_files_field_rect(l, l->cursor), x, y)) {
                if (v->renaming) {
                    fa_rename_submit();
                } else if (v->thispc) {         /* 1.5 stage 14b: This PC's cards */
                    fa_pc_press(index, x, y, now);
                } else {
                    int32_t i = ui_list_item_at(l, x, y);
                    if (i >= (int32_t)fa_m->folder.n)
                        i = -1;
                    /* 1.5 stage 14b: a press on an item already selected
                     * (no Shift) leaves the selection until the release,
                     * so the selection can be dragged; the click is made
                     * then if no drag started. */
                    bool defer = i >= 0 && l->items[i].selected && !(mods & KEY_SHIFT);
                    if (!defer)
                        ui_list_click(l, i, mods);
                    if (ui_list_double(&fa_m->clicks, now * 10u, x, y, i, s) && i >= 0 && !v->trash) {
                        fa_count_status();
                        fa_open_item((uint32_t)i);
                    } else {
                        fa_press_start(i >= 0 ? FA_PRESS_ITEM : FA_PRESS_SPACE, i, x, y, mods, defer);
                    }
                }
            } else {
                /* 1.5 stage 15d: a double click selects a word; a press
                 * places the cursor and starts a drag selection. */
                struct rect fr = ui_files_field_rect(l, l->cursor);
                if (ui_list_double(&fa_m->fclicks, now * 10u, x, y, 0, s)) {
                    ui_textfield_word(&fa_m->field, fr, s, f, x);
                } else {
                    ui_textfield_click(&fa_m->field, fr, s, f, x);
                    fa_m->tdrag = FA_TDRAG_FIELD;
                }
            }
            changed = true;
        }
    }
    /* 1.5 stage 15d: a drag in the rename field selects (the cursor
     * follows the pointer while the button is held). */
    if (!down && fa_m->tdrag == FA_TDRAG_FIELD) {
        if (v->renaming) {
            struct rect fr = ui_files_field_rect(&fa_m->list, fa_m->list.cursor);
            uint16_t pos = fa_m->field.pos;
            ui_textfield_drag(&fa_m->field, fr, s, f, x);
            ui_textfield_fit_font(&fa_m->field, fr, s, f);
            if (fa_m->field.pos != pos)
                changed = true;
        }
        if (up || !v->renaming)
            fa_m->tdrag = FA_TDRAG_NONE;
    }
    /* 1.5 stage 14b: with the button held, a press becomes a drag or a
     * band past d(4); a drag follows the pointer (its target, the badge);
     * a band follows it (the selection). */
    if (!down) {
        if (fa_press != FA_PRESS_NONE) {
            if (fa_press_move(on, x, y))
                changed = true;
        } else if (fa_drag) {
            if (fa_drag_target(on, x, y))
                changed = true;
            fa_badge_move();
        } else if (fa_band) {
            int64_t by = ui_list_content_y(&fa_m->list, y);
            if (x != fa_band_bx || by != fa_band_by) {
                fa_band_bx = x;
                fa_band_by = by;
                fa_band_apply();
                changed = true;
            }
        }
    }
    if (up) {
        if (fa_drag) {                  /* 1.5 stage 14b: the drop */
            fa_drop_go();
            changed = true;
        } else if (fa_band) {
            fa_band_end(false);
            changed = true;
        } else if (fa_press == FA_PRESS_ITEM && fa_press_defer && fa_press_i >= 0 &&
                   (uint32_t)fa_press_i < fa_m->list.n) {
            ui_list_click(&fa_m->list, fa_press_i, fa_press_mods);     /* the click left at the press */
            changed = true;
        }
        fa_press = FA_PRESS_NONE;
        if (v->pressed != UF_NONE) {
            enum ui_files_part p = v->pressed;
            v->pressed = UF_NONE;
            if (part == p)
                fa_button(p);
            changed = true;
        }
        if (fa_press_path >= 0) {
            int32_t k = fa_press_path;
            fa_press_path = -1;
            if (part == UF_PATH && index == k && k < (int32_t)fa_m->pb.n && k < (int32_t)FILES_PB_MAX &&
                fa_m->pb.part[k].target > 0) {
                uint32_t t = fa_m->pb.part[k].target;
                enum files_view hv;
                const char *p;
                uint32_t pl;
                if (files_history_current(&fa_m->hist, &hv, &p, &pl) && t <= pl && t <= FILES_PATH_MAX) {
                    for (uint32_t i = 0; i < t; i++)
                        fa_m->scratch[i] = p[i];
                    fa_m->scratch[t] = '\0';
                    fa_count_status();
                    if (!fa_same(fa_m->scratch, fa_m->path))
                        fa_go(FILES_VIEW_FOLDER, fa_m->scratch);
                    changed = true;
                }
            }
        }
    }
    if (changed)
        fa_changed();
}

static void fa_viewer_pointer(bool on, int32_t x, int32_t y, bool down, bool up)
{
    struct ui_viewer *vv = &fa_v->v;
    struct rect r = fa_env.viewer->r;
    uint32_t s = fa_env.scale;
    const struct font *f = ui_fonts_mono(fa_env.fonts);    /* 1.6a R2: the body's (Q7) */
    uint32_t lines = ui_viewer_lines(vv->buf, vv->len, ui_viewer_cols(vv, r, s, f)), page = ui_viewer_page(vv, r, s, f);
    struct rect sb = ui_viewer_sb(vv, r, s);
    if (fa_vsb_drag) {
        uint32_t t = ui_scrollbar_drag(sb, lines, page, s, y);
        bool changed = t != vv->top;
        vv->top = t;
        if (up) {
            fa_vsb_drag = false;
            vv->sb = UI_SB_NORMAL;
            changed = true;
        }
        if (changed)
            fa_vchanged();
        return;
    }
    /* 1.5 stage 15d: a drag in the text selects (the end follows the
     * pointer while the button is held). */
    if (fa_m && fa_m->tdrag == FA_TDRAG_VIEWER && !down) {
        uint32_t e = ui_viewer_offset_at(vv, r, s, f, x, y);
        bool changed = e != vv->sel_end;
        vv->sel_end = e;
        vv->sel = vv->sel_end != vv->sel_anchor;
        if (up) {
            fa_m->tdrag = FA_TDRAG_NONE;
            uint32_t a, b;
            if (ui_viewer_selection(vv, &a, &b))
                klogf("Text Viewer: %u bytes selected (from %u)\n", b - a, a);
        }
        if (changed)
            fa_vchanged();
        return;
    }
    if (!down || !on)
        return;
    enum ui_sb_hit h = ui_scrollbar_hit(sb, lines, page, vv->top, s, x, y);
    if (h == UI_SB_HIT_THUMB) {
        fa_vsb_drag = true;
        vv->sb = UI_SB_DRAG;
    } else if (h == UI_SB_HIT_ABOVE || h == UI_SB_HIT_BELOW) {
        ui_viewer_scroll(vv, r, s, f, h == UI_SB_HIT_ABOVE ? -(int32_t)page : (int32_t)page);
    } else if (ui_rect_contains(ui_viewer_area(vv, r, s), x, y) && !fa_vreading) {
        /* 1.5 stage 15d: a press in the text: the selection cleared, a drag starts here */
        vv->sel_anchor = vv->sel_end = ui_viewer_offset_at(vv, r, s, f, x, y);
        vv->sel = false;
        if (fa_m)
            fa_m->tdrag = FA_TDRAG_VIEWER;
    } else {
        return;
    }
    fa_vchanged();
}

/* 1.5 stage 15d: the Text Viewer's Copy (the selection as shown; more than
 * 4 KiB: nothing copied) and Select all. */
static void fa_viewer_copy(void)
{
    if (!fa_v || !fa_m)
        return;
    uint32_t n = ui_viewer_copy_text(&fa_v->v, fa_m->scratch2, UI_TEXTCLIP_MAX);
    if (n == 0) {
        klogf("Text Viewer: Copy: nothing selected\n");
        return;
    }
    if (n > UI_TEXTCLIP_MAX) {
        uint32_t a, b;
        (void)ui_viewer_selection(&fa_v->v, &a, &b);
        klogf("Desktop: text not copied: %u bytes, more than 4 KiB (the Text Viewer): the text clipboard unchanged\n",
              b - a);
        return;
    }
    (void)files_app_text_copied(fa_m->scratch2, n, "the Text Viewer");
}

static void fa_viewer_select_all(void)
{
    if (!fa_v || fa_vreading || fa_v->v.len == 0)
        return;
    fa_v->v.sel_anchor = 0;
    fa_v->v.sel_end = fa_v->v.len;
    fa_v->v.sel = true;
    klogf("Text Viewer: all %u bytes selected\n", fa_v->v.len);
    fa_vchanged();
}

int files_app_pointer_kind(struct ui_window *top, int32_t x, int32_t y, uint64_t now, bool *dragging)
{
    *dragging = false;
    if (fa_m && fa_drag) {
        *dragging = true;
        if (!top && fa_lay_place_drop(x, y))
            return POINTER_DRAG_MOVE;   /* 1.6a D1: icons moved to another place */
        return fa_drop == FILES_DROP_COPY ? POINTER_DRAG_COPY : fa_drop == FILES_DROP_NO ? POINTER_NO_DROP
                                                                                          : POINTER_DRAG_MOVE;
    }
    if (top && top == fa_env.viewer && fa_v && fa_vreading && now - fa_vread_t0 >= FA_BUSY_TICKS)
        return POINTER_BUSY;
    /* 1.5 stage 15b: the I-beam over the desktop's rename field too. */
    if (!top && fa_over_desk && fa_drenaming && fa_d && fa_di.cursor > 0 &&
        ui_rect_contains(ui_desk_field_rect(&fa_di, (uint32_t)fa_di.cursor), x, y))
        return POINTER_IBEAM;
    if (!top || top != fa_env.files || !fa_m || fa_env.files->minimised)
        return -1;
    if ((fa_job != FA_JOB_NONE && fa_step != FA_ST_ASKING) || (fa_reading && now - fa_read_t0 >= FA_BUSY_TICKS))
        return POINTER_BUSY;
    struct ui_files_view *v = &fa_m->view;
    if (v->mode != UI_FILES_LIST || fa_reading)
        return -1;
    struct ui_files_layout lay;
    int32_t index = -1;
    uint32_t s = fa_env.scale;
    const struct font *f = fa_env.fonts->regular;
    ui_files_layout(fa_env.files->r, s, f, v, &lay);
    fa_m->list.r = lay.content;
    enum ui_files_part part = ui_files_hit(&lay, v, s, f, x, y, &index);
    struct ui_list *l = &fa_m->list;
    if (v->renaming && part == UF_CONTENT && l->cursor < l->n &&
        ui_rect_contains(ui_rect_intersect(ui_files_field_rect(l, l->cursor), ui_list_body(l)), x, y))
        return POINTER_IBEAM;
    if (part == UF_PATH && index >= 0 && index < (int32_t)fa_m->pb.n && index < (int32_t)FILES_PB_MAX &&
        fa_m->pb.part[index].target > 0 && !v->renaming && fa_job == FA_JOB_NONE)
        return POINTER_HAND;
    return -1;
}

void files_app_mods(uint8_t mods)
{
    fa_mods = mods;
    if (!fa_m || !fa_drag || fa_drag_ctrl == ((mods & KEY_CTRL) != 0))
        return;
    fa_drag_ctrl = (mods & KEY_CTRL) != 0;  /* Ctrl pressed or released during a drag */
    if (fa_drag_target(fa_drag_on, fa_px, fa_py))
        fa_changed();
}

void files_app_pointer(struct ui_window *top, int32_t x, int32_t y, bool down, bool up, uint8_t mods,
                       uint64_t now)
{
    fa_now = now;                       /* 1.5 stage 14b */
    if (fa_m && fa_env.files->open && !fa_env.files->minimised)
        fa_files_pointer(top == fa_env.files, x, y, down && top == fa_env.files, up, mods, now);
    if (fa_v && fa_env.viewer->open && !fa_env.viewer->minimised)
        fa_viewer_pointer(top == fa_env.viewer, x, y, down && top == fa_env.viewer, up);
}

static bool fa_files_key(const struct key_event *e)
{
    struct ui_files_view *v = &fa_m->view;
    bool pressed = (e->flags & KEY_PRESSED) != 0, alt = (e->flags & KEY_ALT) && !(e->flags & KEY_CTRL);
    /* 1.5 stage 14b: Esc ends a drag or a band with nothing done; other
     * keys wait until it ends. */
    if (fa_drag || fa_band || fa_press != FA_PRESS_NONE) {
        if (pressed && e->keycode == KEY_ESC) {
            fa_gesture_cancel("Esc");
            fa_changed();
        }
        return true;
    }
    /* Esc (the owner's condition, S12; ui_files_esc): the rename field
     * cancels the rename, else the info panel closes, else the window
     * closes (false: desktop.c closes it). */
    if (pressed && e->keycode == KEY_ESC) {
        switch (ui_files_esc(v)) {
        case UF_ESC_CANCEL_RENAME:
            v->renaming = false;
            fa_count_status();
            fa_changed();
            return true;
        case UF_ESC_CLOSE_PANEL:
            v->mode = UI_FILES_LIST;
            fa_changed();
            return true;
        case UF_ESC_CANCEL_ASK:         /* 1.5 stage 13: the question's Cancel */
            fa_ask_answer(false);
            fa_changed();
            return true;
        default:
            return false;
        }
    }
    if (v->mode == UI_FILES_ASK) {      /* 1.5 stage 13: Tab moves the focus, Enter presses it */
        if (fa_ask == FA_ASK_MESSAGE) { /* 1.6 stage 3: a message: OK alone, Enter or Esc closes it */
            if (pressed && (e->keycode == KEY_ENTER || e->keycode == KEY_KP_ENTER || e->keycode == KEY_ESC)) {
                fa_ask_answer(true);
                fa_changed();
            }
            return true;
        }
        if (pressed && e->keycode == KEY_TAB) {
            v->ask_focus ^= 1;
            v->ask_ring = true;
            fa_changed();
        } else if (pressed && (e->keycode == KEY_ENTER || e->keycode == KEY_KP_ENTER)) {
            fa_ask_answer(v->ask_focus == 1);
            fa_changed();
        }
        return true;
    }
    if (v->renaming) {
        /* 1.5 stage 15d: Ctrl+X, C, V and A are the field's (the text
         * clipboard; never the items'); the Menu key and Shift+F10 open its
         * menu below the field's left end. */
        if (fa_menu_key(e)) {
            struct rect fr = ui_files_field_rect(&fa_m->list, fa_m->list.cursor);
            fa_field_menu(&fa_m->field, FA_MSRC_FIELD, fr.x, fr.y + fr.h, true);
            return true;
        }
        enum ui_menu_action fop = fa_field_ctrl(e);
        enum ui_tf_result r = fop != UI_MENU_NONE ? fa_field_do(&fa_m->field, fop) : ui_textfield_key(&fa_m->field, e);
        if (r == UI_TF_SUBMIT)
            fa_rename_submit();
        else if (r == UI_TF_CANCEL)
            v->renaming = false;
        if (r != UI_TF_NONE && r != UI_TF_PASS) {
            if (r != UI_TF_SUBMIT && r != UI_TF_REFUSED && !v->status_error)
                fa_count_status();
            struct rect fr = ui_files_field_rect(&fa_m->list, fa_m->list.cursor);
            ui_textfield_fit_font(&fa_m->field, fr, fa_env.scale, fa_env.fonts->regular);
            fa_changed();
        }
        return true;
    }
    if (!pressed)
        return true;
    if (v->mode == UI_FILES_PANEL) {
        if (e->keycode == KEY_ESC) {
            v->mode = UI_FILES_LIST;
            fa_changed();
            return true;
        }
        if (!(alt && (e->keycode == KEY_LEFT || e->keycode == KEY_RIGHT || e->keycode == KEY_UP)) &&
            e->keycode != KEY_BACKSPACE)
            return true;
        v->mode = UI_FILES_LIST;
    }
    if (fa_reading || fa_job != FA_JOB_NONE) {  /* 1.5 stage 13: and while an action runs */
        /* 1.5 stage 17 (note (20) (f)): an action's key (F2, Delete,
         * Ctrl+X, Ctrl+C, Ctrl+V) while an action runs says why nothing
         * happens, never silently. */
        if (fa_job != FA_JOB_NONE && fa_action_key(e)) {
            (void)fa_one_action_refused(false);
            fa_changed();
        }
        return e->keycode != KEY_ESC;
    }
    if (v->thispc) {                    /* 1.5 stage 15c: the menus and Properties by the keyboard */
        bool menu_key = (e->keycode == KEY_MENU && !(e->flags & (KEY_CTRL | KEY_ALT))) ||
                        (e->keycode == KEY_F10 && (e->flags & KEY_SHIFT) && !(e->flags & (KEY_CTRL | KEY_ALT)));
        int32_t c = v->card_sel;
        bool opens = c >= 0 && c < (int32_t)fa_ncards && fa_card_open[c];
        if (menu_key) {
            struct ui_files_layout lay;
            ui_files_layout(fa_env.files->r, fa_env.scale, fa_env.fonts->regular, v, &lay);
            if (opens) {                /* below the card's name */
                struct rect cr = ui_files_card_rect(&lay, fa_env.scale, c);
                fa_pc_menu(c, cr.x + ui_px(68, fa_env.scale), cr.y + cr.h, true);
            } else if (c < 0) {         /* the content's top left */
                fa_pc_menu(-1, lay.content.x + ui_px(8, fa_env.scale), lay.content.y + ui_px(8, fa_env.scale), true);
            }
            return true;
        }
        if (alt && (e->keycode == KEY_ENTER || e->keycode == KEY_KP_ENTER)) {
            if (opens)
                fa_pc_props(c);
            fa_changed();
            return true;
        }
    }
    if (v->thispc && !alt && e->keycode != KEY_BACKSPACE && e->keycode != KEY_ESC) {
        /* 1.5 stage 14b: This PC: Up, Down, Home and End choose a card,
         * Enter opens it; nothing else. */
        int32_t n = (int32_t)fa_ncards, k = v->card_sel;
        if (e->flags & (KEY_CTRL | KEY_ALT) || n == 0)
            return true;
        if (e->keycode == KEY_DOWN)
            k = k < 0 ? 0 : k + 1 < n ? k + 1 : k;
        else if (e->keycode == KEY_UP)
            k = k <= 0 ? 0 : k - 1;
        else if (e->keycode == KEY_HOME)
            k = 0;
        else if (e->keycode == KEY_END)
            k = n - 1;
        else if (e->keycode == KEY_ENTER || e->keycode == KEY_KP_ENTER) {
            fa_pc_open(k);
            fa_changed();
            return true;
        } else {
            return true;
        }
        v->card_sel = k;
        fa_changed();
        return true;
    }
    if (alt && (e->keycode == KEY_LEFT || e->keycode == KEY_RIGHT || e->keycode == KEY_UP)) {
        enum ui_files_part p = e->keycode == KEY_LEFT ? UF_BACK : e->keycode == KEY_RIGHT ? UF_FORWARD : UF_UP;
        fa_update_view();
        if (v->enabled[p])
            fa_button(p);
        fa_changed();
        return true;
    }
    if (e->keycode == KEY_BACKSPACE && !(e->flags & (KEY_CTRL | KEY_ALT))) {
        fa_update_view();
        if (v->enabled[UF_UP])
            fa_button(UF_UP);
        fa_changed();
        return true;
    }
    if (e->keycode == KEY_F2 && !(e->flags & (KEY_CTRL | KEY_ALT))) {
        fa_update_view();
        if (v->enabled[UF_RENAME])
            fa_button(UF_RENAME);
        else if (!v->trash && fa_writable && fa_target() >= 0)
            (void)fa_refuse_protected(FILES_PROT_RENAME);   /* 1.5 stage 15d: greyed by a protected folder */
        fa_changed();
        return true;
    }
    if (e->keycode == KEY_F5 && !(e->flags & (KEY_CTRL | KEY_ALT))) {     /* 1.5 stage 15b: Refresh */
        fa_count_status();
        fa_refresh();
        fa_changed();
        return true;
    }
    /* 1.5 stage 13: Ctrl+X, Ctrl+C, Ctrl+V, Ctrl+A (item (6)); Delete and
     * Shift+Delete; Alt+Enter (Properties); the Menu key and Shift+F10. */
    bool ctrl = (e->flags & KEY_CTRL) && !(e->flags & KEY_ALT), shift = (e->flags & KEY_SHIFT) != 0;
    if (ctrl && e->keycode == KEY_CHAR) {
        char c = e->ascii;
        if (c >= 1 && c <= 26)
            c = (char)(c + 'a' - 1);    /* a control code, as conskeys.c reads it */
        if (c >= 'A' && c <= 'Z')
            c = (char)(c + 'a' - 'A');
        fa_update_view();
        if (c == 'c' && shift) {
            if (!v->trash)
                fa_copy_path();         /* 1.5 stage 15d: Ctrl+Shift+C, Copy as path */
        } else if (c == 'x' && v->enabled[UF_CUT])
            fa_clip_set(true);
        else if (c == 'x' && !v->trash && fa_writable && fa_nsel())
            (void)fa_refuse_protected(FILES_PROT_MOVE);     /* 1.5 stage 15d: greyed by a protected folder */
        else if (c == 'c' && v->enabled[UF_COPY])
            fa_clip_set(false);
        else if (c == 'v' && v->enabled[UF_PASTE])
            fa_paste(-1);
        else if (c == 'a')
            fa_select_all();
        else if ((c == 'z' || c == 'y') && !shift)
            fa_undo_start(c == 'y', false);     /* 1.6 stage 3: undo, redo (Ctrl+Shift+Z: nothing) */
        fa_changed();
        return true;
    }
    if (e->keycode == KEY_DELETE && !(e->flags & (KEY_CTRL | KEY_ALT))) {
        fa_update_view();
        if (v->trash ? v->enabled[UF_TDELETE] : (v->enabled[UF_TRASH] || (shift && fa_nsel() && fa_writable)))
            fa_delete(shift, true);
        else if (!v->trash && fa_nsel() && fa_writable)
            (void)fa_refuse_protected(FILES_PROT_DELETE);   /* 1.5 stage 15d: greyed by a protected folder */
        fa_changed();
        return true;
    }
    if (alt && (e->keycode == KEY_ENTER || e->keycode == KEY_KP_ENTER)) {
        if (fa_target() >= 0)
            fa_properties((uint32_t)fa_target());
        fa_changed();
        return true;
    }
    if ((e->keycode == KEY_MENU && !(e->flags & (KEY_CTRL | KEY_ALT))) ||
        (e->keycode == KEY_F10 && shift && !(e->flags & (KEY_CTRL | KEY_ALT)))) {
        struct ui_list *l = &fa_m->list;
        bool item = fa_target() >= 0;
        int32_t mx, my;
        if (item) {                     /* at the focused item: its name's left, the row's bottom */
            struct rect ir = ui_list_item_rect(l, l->cursor);
            mx = l->view == UI_LIST_GRID ? ir.x + ir.w / 2 : ir.x + ui_px(36, fa_env.scale);
            my = ir.y + ir.h;
            fa_menu_item = fa_m->folder.e[l->cursor].kind == FILES_K_DIR && fa_nsel() == 1 ? (int32_t)l->cursor : -1;
        } else {                        /* the content's top left */
            mx = l->r.x + ui_px(8, fa_env.scale);
            my = l->r.y + ui_px(8, fa_env.scale);
            fa_menu_item = -1;
        }
        fa_open_menu(item, mx, my, true);
        return true;
    }
    if (e->keycode == KEY_ESC)
        return false;
    enum ui_list_result r = ui_list_key(&fa_m->list, e);
    if (r == UI_LIST_OPEN) {
        if (fa_m->list.cursor < fa_m->folder.n && !v->trash) {     /* 1.5 stage 13: nothing opens in the Trash */
            fa_count_status();
            fa_open_item(fa_m->list.cursor);
        }
        fa_changed();
    } else if (r == UI_LIST_MOVED) {
        if (fa_m->list.cursor >= fa_m->folder.n && fa_m->folder.n > 0) {
            fa_m->items[fa_m->list.cursor].selected = false;        /* never the limit's note */
            fa_m->list.cursor = fa_m->folder.n - 1u;
            fa_m->items[fa_m->list.cursor].selected = true;
        }
        fa_changed();
    }
    return true;
}

static bool fa_viewer_key(const struct key_event *e)
{
    if (!(e->flags & KEY_PRESSED))
        return true;
    /* 1.5 stage 15d: Ctrl+C copies the selection, Ctrl+A selects all; the
     * Menu key and Shift+F10 open its menu at the text's top left. */
    if ((e->flags & KEY_CTRL) && !(e->flags & (KEY_ALT | KEY_SHIFT)) && e->keycode == KEY_CHAR) {
        char c = e->ascii;
        if (c >= 1 && c <= 26)
            c = (char)(c + 'a' - 1);
        if (c >= 'A' && c <= 'Z')
            c = (char)(c + 'a' - 'A');
        if (c == 'c')
            fa_viewer_copy();
        else if (c == 'a')
            fa_viewer_select_all();
        return true;
    }
    if ((e->keycode == KEY_MENU && !(e->flags & (KEY_CTRL | KEY_ALT))) ||
        (e->keycode == KEY_F10 && (e->flags & KEY_SHIFT) && !(e->flags & (KEY_CTRL | KEY_ALT)))) {
        struct rect a = ui_viewer_area(&fa_v->v, fa_env.viewer->r, fa_env.scale);
        fa_viewer_menu(a.x + ui_px(8, fa_env.scale), a.y + ui_px(8, fa_env.scale), true);
        return true;
    }
    struct ui_viewer *vv = &fa_v->v;
    struct rect r = fa_env.viewer->r;
    uint32_t s = fa_env.scale;
    const struct font *f = ui_fonts_mono(fa_env.fonts);    /* 1.6a R2: the body's (Q7) */
    int32_t page = (int32_t)ui_viewer_page(vv, r, s, f), step = 0;
    switch (e->keycode) {
    case KEY_UP:
        step = -1;
        break;
    case KEY_DOWN:
        step = 1;
        break;
    case KEY_PGUP:
        step = -page;
        break;
    case KEY_PGDN:
        step = page;
        break;
    case KEY_HOME:
        step = -(int32_t)UI_VIEWER_MAX;
        break;
    case KEY_END:
        step = (int32_t)UI_VIEWER_MAX;
        break;
    case KEY_ESC:
        return false;
    default:
        return true;
    }
    uint32_t before = vv->top;
    ui_viewer_scroll(vv, r, s, f, step);
    if (vv->top != before)
        fa_vchanged();
    return true;
}

bool files_app_key(struct ui_window *w, const struct key_event *e)
{
    if (w == fa_env.files)
        return fa_m ? fa_files_key(e) : e->keycode != KEY_ESC;
    if (w == fa_env.viewer)
        return fa_v ? fa_viewer_key(e) : e->keycode != KEY_ESC;
    return true;
}

void files_app_wheel(struct ui_window *w, int32_t x, int32_t y, int32_t notches)
{
    (void)x;
    (void)y;
    if (w == fa_env.files && fa_m && fa_m->view.mode == UI_FILES_LIST && !fa_reading) {
        uint32_t before = fa_m->list.top;
        ui_list_wheel(&fa_m->list, notches);
        if (fa_m->list.top != before)
            fa_changed();
    } else if (w == fa_env.viewer && fa_v) {
        uint32_t before = fa_v->v.top;
        ui_viewer_scroll(&fa_v->v, fa_env.viewer->r, fa_env.scale, ui_fonts_mono(fa_env.fonts), 3 * notches);
        if (fa_v->v.top != before)
            fa_vchanged();
    }
}

void files_app_paint(const struct ui_canvas *c, struct rect r, void *ctx)
{
    (void)ctx;
    if (fa_nomem_view || !fa_m) {
        ui_files_draw(c, r, fa_env.scale, fa_env.fonts, &fa_nomem);
        return;
    }
    struct ui_files_layout lay;
    ui_files_layout(r, fa_env.scale, fa_env.fonts->regular, &fa_m->view, &lay);
    fa_grip_set(r, &lay);
    fa_m->list.r = lay.content;
    if (!fa_reading && fa_m->list.top > ui_list_max_top(&fa_m->list))
        fa_m->list.top = ui_list_max_top(&fa_m->list);
    /* The path bar for the window's present width (moved, resized,
     * maximised since the last change). */
    enum files_view hv = FILES_VIEW_FOLDER;
    const char *p = 0;
    uint32_t pl = 0;
    if (files_history_current(&fa_m->hist, &hv, &p, &pl))
        ui_files_pathbar(&lay, fa_env.scale, fa_env.fonts->regular, hv, p, pl, &fa_m->pb);     /* 1.6a R2 */
    /* 1.6a R3: the items in a cut, from the clipboard as it is now (no
     * state of their own): only in a folder, never the limit's note. */
    fa_cut_marks();
    ui_files_draw(c, r, fa_env.scale, fa_env.fonts, &fa_m->view);
}

void files_app_viewer_paint(const struct ui_canvas *c, struct rect r, void *ctx)
{
    (void)ctx;
    if (!fa_v)
        return;
    ui_viewer_draw(c, &fa_v->v, r, fa_env.scale, fa_env.fonts);
}

/* ==== 1.5 stage 15b: the desktop's icons (docs/plans/1.5.md, C6b, C7,
 * notes (14), (16); the S15b decisions D2-D8). The icons are
 * ui_deskicons.h's (the layout, the selection, the keys) drawn by
 * ui_deskdraw.h; here: reading /home/user/Desktop (one hold of at most
 * FA_HOLD_ENTRIES entries per pass, into the folder not shown, swapped in
 * when the reading ends, the selection kept by name), the actions through
 * Files' job engine (fa_src_desk), the menus, the keys, the pointer, the
 * desktop's dialog and the desktoplog lines ("files: desk ...") that
 * tests/qmp_desktop.py draws the icons from. ==== */

static bool fa_drename_after, fa_home_writable;
static uint32_t fa_trash_n;             /* the items in the Trash (the Empty Trash question) */
static struct rect fa_dlast;            /* the icons' cells as last drawn */
static struct rect fa_dband_last;       /* the band as last drawn */
static char fa_dmenu_name[FILES_NAME_MAX + 1];  /* the icon a desktop menu was opened on, by name */
static bool fa_dmenu_folder_on;         /* its Paste goes into that folder icon */

static struct files_folder *fa_dfolder(void)
{
    return &fa_d->folder[fa_dcur];
}

static void fa_desk_damage(struct rect r)
{
    if (!ui_rect_empty(r) && fa_env.damage)
        fa_env.damage(r);
}

static void fa_desk_damage_icon(int32_t i)
{
    if (i >= 0)
        fa_desk_damage(desk_icons_cell(&fa_di, (uint32_t)i));
}

static struct rect fa_desk_band_rect(void)
{
    if (!fa_dband)
        return (struct rect){ 0, 0, 0, 0 };
    return desk_icons_band_rect(fa_dband_ax, fa_dband_ay, fa_dband_bx, fa_dband_by);
}

/* desktoplog: the icons' state as drawn, for tests/qmp_desktop.py. */
static void fa_desk_log(void)
{
    if (!fa_env.logging)
        return;
    char sel[96];
    uint32_t k = 0, nsel = 0;
    for (uint32_t i = 0; i < fa_di.n; i++)
        if (fa_di.sel[i]) {
            nsel++;
            if (k + 12 < sizeof(sel))
                k += (uint32_t)ksnprintf(sel + k, sizeof(sel) - k, "%s%u", k ? "," : "", i);
        }
    if (!nsel)
        fa_copy(sel, sizeof(sel), "-");
    if (fa_d) {                         /* 1.6a R3: the icons drawn cut (icon numbers), only while any is */
        char cut[96];
        uint32_t ck = 0;
        for (uint32_t i = 1; i < fa_di.n && i - 1u < FA_DESK_ITEMS; i++)
            if (fa_d->ditems[i - 1u].cut && ck + 12 < sizeof(cut))
                ck += (uint32_t)ksnprintf(cut + ck, sizeof(cut) - ck, "%s%u", ck ? "," : "", i);
        if (ck)
            kserialf("files: desk cut %s\n", cut);
    }
    struct rect b = fa_desk_band_rect();
    kserialf("files: desk state n=%u sel=%s cursor=%d ring=%u drop=%d rename=%u trash=%u band=%d,%d,%d,%d\n", fa_di.n,
             sel, fa_di.cursor, fa_di.ring ? 1u : 0u, fa_di.drop, fa_drenaming ? 1u : 0u, fa_trash_full ? 1u : 0u,
             b.x, b.y, b.w, b.h);
    if (fa_drenaming && fa_d) {
        char st[8];
        fa_field_sel_token(&fa_d->field, st);
        kserialf("files: desk field %u %u %s %s\n", (uint32_t)fa_d->field.pos, (uint32_t)fa_d->field.first, st,
                 fa_d->field.buf);
    }
    if (fa_d && fa_d->lay_on) {         /* 1.6a D1: each icon's cell, 32 a line, while places are in use */
        for (uint32_t s0 = 0; s0 < fa_di.n; s0 += 32u) {
            char cl[200];
            uint32_t ck = 0;
            for (uint32_t i = s0; i < fa_di.n && i < s0 + 32u && ck + 8 < sizeof(cl); i++)
                ck += (uint32_t)ksnprintf(cl + ck, sizeof(cl) - ck, "%s%u", ck ? "," : "",
                                          (uint32_t)fa_d->lay_cell[i]);
            kserialf("files: desk cells %u %s\n", s0, cl);
        }
    }
    if (fa_d && (fa_d->lay_set_on || fa_di.at)) {
        /* 1.6a D2: the View settings, then with Align off in effect each
         * icon's place ("-": not shown), 8 a line. */
        const struct desk_settings *st = &fa_d->lay_set;
        kserialf("files: desk view size=%u auto=%u align=%u show=%u free=%u\n", (uint32_t)st->size,
                 st->automatic ? 1u : 0u, st->align ? 1u : 0u, st->show ? 1u : 0u, fa_di.at ? 1u : 0u);
        for (uint32_t s0 = 0; fa_di.at && s0 < fa_di.n; s0 += 8u) {
            char cl[128];
            uint32_t ck = 0;
            for (uint32_t i = s0; i < fa_di.n && i < s0 + 8u; i++)
                ck += fa_di.at[i].x < 0 ? (uint32_t)ksnprintf(cl + ck, sizeof(cl) - ck, "%s-", ck ? " " : "")
                                        : (uint32_t)ksnprintf(cl + ck, sizeof(cl) - ck, "%s%d,%d", ck ? " " : "",
                                                              (int)fa_di.at[i].x, (int)fa_di.at[i].y);
            kserialf("files: desk at %u %s\n", s0, cl);
        }
    }
}

/* The icons changed: their cells (now and as last drawn) and the band redrawn, logged. */
static void fa_desk_changed(void)
{
    struct rect now = ui_desk_bounds(&fa_di, fa_di.n), band = fa_desk_band_rect();
    fa_desk_damage(fa_dlast);
    fa_desk_damage(now);
    fa_desk_damage(fa_dband_last);
    fa_desk_damage(band);
    fa_dlast = now;
    fa_dband_last = band;
    fa_desk_log();
}

/* 1.6a R3 (backlog 8.10): the desktop's items marked cut from the clipboard
 * as it is now; true if a mark changed. */
static bool fa_desk_cut_marks(void)
{
    bool changed = false;
    if (!fa_d)
        return false;
    uint32_t dl = fa_len(FA_DESKTOP);
    struct files_folder *f = fa_dfolder();
    for (uint32_t j = 0; j < FA_DESK_ITEMS; j++) {
        bool cut = f && j < f->n && j + 1u < fa_di.n &&
                   files_clip_has(&fa_m->clip, FA_DESKTOP, dl, files_entry_name(f, j));
        changed |= fa_d->ditems[j].cut != cut;
        fa_d->ditems[j].cut = cut;
    }
    return changed;
}

/* The clipboard changed: the desktop's marks again, redrawn if one changed. */
static void fa_clip_changed(void)
{
    if (fa_desk_cut_marks())
        fa_desk_changed();
    /* 1.6a R4-2: Files' cut marks come from the clipboard when it is
     * painted (fa_cut_marks); with its own surface (desktop.c) it is
     * painted again only where damaged, so the window is damaged here,
     * whoever changed the clipboard (Files or the desktop). */
    fa_damage(fa_env.files);
}

static int fa_desk_icon_for(const struct files_entry *e, const char *name)
{
    if (e->kind == FILES_K_DIR)
        return UI_ICON_FOLDER;
    if (e->kind == FILES_K_LINK)
        return UI_ICON_LINK;
    return fa_same(files_type_text(FILES_K_FILE, name, e->name_len), "Text file") ? UI_ICON_TEXTFILE : UI_ICON_FILE;
}

/* A gesture, the rename, the dialog or an action of the desktop's is going
 * on: the icons must not change under it (a reading waits). */
static bool fa_desk_busy(void)
{
    return fa_drenaming || fa_dpress != FA_PRESS_NONE || fa_dband || (fa_drag && fa_drag_desk) ||
           (fa_job != FA_JOB_NONE && fa_jdesk) || fa_ask_desk || fa_dlg != FA_DLG_NONE;
}

static void fa_desk_read_start(void)
{
    if (!fa_d)
        return;
    if (fa_dreading || fa_desk_busy()) {
        fa_dwant = true;
        return;
    }
    uint32_t k = fa_dcur ^ 1u;
    files_folder_init(&fa_d->folder[k], fa_d->entries[k], FA_DESK_ITEMS, fa_d->names[k], FA_DESK_NAMES, false);
    fa_dreading = true;
    fa_dwant = false;
    if (fa_d->lay_drop_end)
        fa_d->lay_drop_last = true;     /* 1.6a D1: this reading sees the whole drop */
    fa_dcookie = 0;
    fa_dseen = fa_dholds = 0;
}

static void fa_desk_rename_begin(void);

/* ---- 1.6a D1 (R-18): the icons' places (ui_desklayout.h) ---- */

/* Icon i's name in folder f (the Trash: DESK_LAYOUT_TRASH) and its length. */
static const char *fa_lay_name(const struct files_folder *f, uint32_t i, uint32_t *len)
{
    if (i == 0) {
        *len = sizeof(DESK_LAYOUT_TRASH) - 1u;
        return DESK_LAYOUT_TRASH;
    }
    *len = f->e[i - 1u].name_len;
    return files_entry_name(f, i - 1u);
}

/* The icon of folder f named name (len bytes, not NUL-terminated), or -1. */
static int32_t fa_lay_find(const struct files_folder *f, const char *name, uint32_t len)
{
    for (uint32_t i = 0; i <= f->n && i < DESK_ICONS_MAX; i++) {
        uint32_t l = 0;
        const char *s = fa_lay_name(f, i, &l);
        if (l != len)
            continue;
        uint32_t k = 0;
        while (k < len && s[k] == name[k])
            k++;
        if (k == len)
            return (int32_t)i;
    }
    return -1;
}

/* A line of the layout file read and checked: kept aside (lay_new) for its
 * icon if the Desktop folder has it (other names are left out). */
static void fa_lay_each(void *ctx, const char *name, uint32_t len, struct desk_place p)
{
    int32_t i = fa_lay_find((const struct files_folder *)ctx, name, len);
    if (i >= 0)
        fa_d->lay_new[i] = p;
}

/* The layout file at path read chunk by chunk with the reader's checks
 * (each(ctx, ...) for every line read and checked), for the first reading
 * and for the check of a new file before it replaces the old one: the
 * reader's verdict once the file is read whole. *err: 0, or the file's
 * error (-FS_ENOENT or -FS_ENOTDIR: no file; -FS_EINVAL: a folder or a
 * link, no layout file (rule SL); another: a read error), the verdict
 * then unused; with no error but *have below *size the file was not read
 * whole (a short read). A file too big: its first chunk only, for *later
 * (desk_layout_is_later, review E), *have its bytes read (fewer than a
 * whole chunk: a short read, the third review), and DESK_LAYOUT_E_BIG. */
static enum desk_layout_result fa_lay_read(const char *path, desk_layout_each each, void *ctx, int *err, bool *later,
                                           uint64_t *size_out, uint64_t *have_out)
{
    uint64_t size = 0, have = 0;
    int r = 0;
    bool big = false;
    enum desk_layout_result lr = DESK_LAYOUT_OK;
    *later = false;
    fa_d->lay_sum = FA_SUM_START;       /* 1.6a S4c-2: FNV-1a (fa_lay_settle) */
    desk_layout_parse_init(&fa_d->lay_parse);
    do {
        uint32_t want = FA_CHUNK;
        int64_t got = 0;
        fd_vfs_acquire();
        {
            struct vfs *v = vfs_root();
            struct vnode *n = 0;
            r = fa_lookup_locked(path, &n);
            if (r == 0 && (n->type != VNODE_FILE || vnode_is_link(n)))
                r = -FS_EINVAL;
            if (r == 0 && have == 0)
                size = n->size;
            big = desk_layout_size(size) != DESK_LAYOUT_OK;
            if (r == 0 && have < size && (!big || have == 0)) {
                if (want > size - have)
                    want = (uint32_t)(size - have);
                got = vfs_read(v, n, have, fa_m->chunk, want);
                if (got < 0)
                    r = (int)got;
            }
        }
        fd_vfs_release();
        if (r == 0 && have == 0 && got > 0)
            *later = desk_layout_is_later((const char *)fa_m->chunk, (uint32_t)got);
        if (r == 0 && big && got > 0)
            have = (uint64_t)got;       /* the third review: the first chunk's bytes, for the short-read rule */
        if (r < 0 || big || got <= 0)
            break;
        have += (uint64_t)got;
        for (int64_t i = 0; i < got; i++)
            fa_d->lay_sum = FA_SUM(fa_d->lay_sum, fa_m->chunk[i]);
        lr = desk_layout_parse_feed(&fa_d->lay_parse, (const char *)fa_m->chunk, (uint32_t)got, each, ctx);
    } while (lr == DESK_LAYOUT_OK && have < size);
    *err = r;
    *size_out = size;
    *have_out = have;
    if (r < 0)
        return DESK_LAYOUT_OK;
    if (big)
        return DESK_LAYOUT_E_BIG;
    if (lr == DESK_LAYOUT_OK && have == size)
        lr = desk_layout_parse_end(&fa_d->lay_parse, each, ctx);
    return lr;
}

/* The layout file read for folder f at the first reading (Q3: refused
 * whole on a fault, the icons then packed): true if its places were
 * taken (lay_want). No file: false, quietly. A file not read whole (a
 * read error, a short read, not a regular file) is refused and never
 * written over (review D); so is a later version's, however it is refused
 * (F3, E); a damaged file of this version is replaced by the next save.
 * 1.6a S4c-2 (R-26): once it is copied (fa_lay_settle, which judges the
 * file there at each save); one over the limit never. */
static bool fa_lay_load(const struct files_folder *f)
{
    char rb[24];
    uint64_t size = 0, have = 0;
    int r = 0;
    bool later = false;
    fa_d->lay_keep = FA_KEEP_NONE;
    fa_fs_ident(0, DESK_LAYOUT_FILE, &fa_d->lay_seen);  /* 1.6a S4c-2 (F1b): the file this reading is of */
    for (uint32_t i = 0; i < DESK_ICONS_MAX; i++)
        fa_d->lay_new[i] = (struct desk_place){ -1, -1 };
    enum desk_layout_result lr = fa_lay_read(DESK_LAYOUT_FILE, fa_lay_each, (void *)f, &r, &later, &size, &have);
    fa_d->lay_seen_sum = fa_d->lay_sum;
    if (r == -FS_ENOENT || r == -FS_ENOTDIR)
        return false;
    if (r < 0 || (lr == DESK_LAYOUT_OK && have != size) || (lr == DESK_LAYOUT_E_BIG && have < FA_CHUNK)) {
        fa_d->lay_keep = FA_KEEP_UNREAD;        /* review D; the third review: a too-big file's first chunk short */
        if (r == -FS_EINVAL)
            klogf("Files: desktop: the icon places file was refused (not a regular file): the icons arranged\n");
        else if (r < 0)
            klogf("Files: desktop: the icon places file was refused (%s): the icons arranged\n",
                  fa_reason(r, rb, sizeof(rb)));
        else
            klogf("Files: desktop: the icon places file was refused (read %llu of %llu bytes): the icons arranged\n",
                  (ull)have, (ull)size);
        if (fa_env.logging)
            kserialf("files: desk layout refused unread\n");
        return false;
    }
    if (lr != DESK_LAYOUT_OK) {
        klogf("Files: desktop: the icon places file was refused (%s): the icons arranged\n", desk_layout_reason(lr));
        if (fa_env.logging)
            kserialf("files: desk layout refused %s\n", desk_layout_reason(lr));
        if (desk_layout_may_save(lr, later))
            fa_d->lay_keep = FA_KEEP_DAMAGED;   /* 1.6a S4c-2: copied before the next save replaces it */
        else if (lr == DESK_LAYOUT_E_BIG && !later)
            fa_d->lay_keep = FA_KEEP_BIG;
        else
            fa_d->lay_keep = FA_KEEP_LATER;     /* review F3 and E: a later version's file kept */
        return false;                   /* nothing of it kept: lay_new is never used */
    }
    for (uint32_t i = 0; i < DESK_ICONS_MAX; i++)
        fa_d->lay_want[i] = fa_d->lay_new[i];
    /* 1.6a D2: the file's settings (a version 1 file's: the defaults); a
     * version 2 file with no icon line may leave the icons packed. */
    struct desk_settings *st = &fa_d->lay_set;
    st->size = fa_d->lay_parse.set.size;
    st->automatic = fa_d->lay_parse.set.automatic;
    st->align = fa_d->lay_parse.set.align;
    st->show = fa_d->lay_parse.set.show;
    fa_d->lay_set_on = fa_d->lay_parse.version == 2;
    fa_di.size = st->size;
    fa_di.hidden = !st->show;
    klogf("Files: desktop: icon places read from " DESK_LAYOUT_FILE ": %u lines\n", fa_d->lay_parse.lines);
    if (fa_env.logging)
        kserialf("files: desk layout read %u\n", fa_d->lay_parse.lines);
    return fa_d->lay_parse.version == 1 || fa_d->lay_parse.lines > 0 || st->automatic || !st->align;
}

/* 1.6a D2: the icons that have a cell: those shown, and while the icons
 * are hidden (Show desktop icons off) those that would be. */
static uint32_t fa_lay_n(void)
{
    uint64_t fit = (uint64_t)fa_di.rows * fa_di.cols, n = (uint64_t)fa_di.items + 1u;
    n = n < fit ? n : fit;
    return n < DESK_ICONS_MAX ? (uint32_t)n : DESK_ICONS_MAX;
}

/* 1.6a D2: Align icons to grid off, and in effect. */
static bool fa_lay_free(void)
{
    return fa_d->lay_on && !fa_d->lay_set.align && !fa_d->lay_set.automatic;
}

/* 1.6a D2: where icon i is now (its cell's place, or its free one). */
static struct desk_place fa_lay_here(uint32_t i)
{
    uint32_t rows = fa_di.rows ? fa_di.rows : 1u, c = fa_d->lay_cell[i];
    if (fa_di.at)
        return fa_d->lay_at[i];
    return c == 0xFFFFu ? (struct desk_place){ -1, -1 } : desk_layout_cell_place(fa_di.size, c / rows, c % rows);
}

/* 1.6a D2: the largest free place on this screen. */
static struct desk_place fa_lay_max(void)
{
    return (struct desk_place){ (int16_t)desk_icons_max(fa_di.size, fa_di.scale, false, fa_di.area.w),
                                (int16_t)desk_icons_max(fa_di.size, fa_di.scale, true, fa_di.area.h) };
}

/* Every icon's cell from the places (packed when none is used); with
 * places in use (lay_on) every icon shown then holds its cell as its place,
 * but one whose place lies off this screen (kept for a larger one).
 * 1.6a D2: with Align off, its place as it is (lay_at); with Auto arrange,
 * the cells in the places' order, with no holes (while some icons do not
 * fit, their places are kept, so a smaller size shows them in order). */
static void fa_lay_arrange(void)
{
    struct desk_place *w = fa_d->lay_want;
    uint32_t rows = fa_di.rows ? fa_di.rows : 1u, n = fa_lay_n(), z = fa_di.size;
    bool automatic = fa_d->lay_on && fa_d->lay_set.automatic;
    fa_di.at = 0;
    if (fa_lay_free()) {
        struct desk_place m = fa_lay_max();
        bool room = desk_layout_free(z, w, n, m.x, m.y, fa_di.cols, fa_di.rows, fa_d->lay_at);
        fa_di.at = fa_d->lay_at;
        for (uint32_t i = 0; i < n && room; i++)        /* no room for one: shown on the grid, the places kept */
            if (fa_d->lay_at[i].x >= 0 && w[i].x <= m.x && (w[i].x < 0 || w[i].y <= m.y))
                w[i] = fa_d->lay_at[i];
        return;
    }
    if (automatic)
        desk_layout_auto(z, w, n, fa_di.cols, fa_di.rows, fa_d->lay_cell);
    else
        desk_layout_arrange(z, w, n, fa_di.cols, fa_di.rows, fa_d->lay_cell);
    if (!fa_d->lay_on || (automatic && n < fa_di.items + 1u))
        return;
    for (uint32_t i = 0; i < n; i++) {
        uint16_t c = fa_d->lay_cell[i];
        if (c == 0xFFFFu)
            continue;
        if (w[i].x >= 0 && !automatic) {
            uint32_t uc, ur;            /* unclamped: on this screen? */
            desk_layout_snap(z, w[i], DESK_LAYOUT_CELLS, DESK_LAYOUT_CELLS, &uc, &ur);
            if (uc >= fa_di.cols || ur >= fa_di.rows)
                continue;
        }
        w[i] = desk_layout_cell_place(z, c / rows, c % rows);
    }
}

/* n bytes at offset off of the file being written (path; mine: the one
 * this save made, R5: never another program's put there meanwhile; 1.6a
 * S5-1, B3: and the checksum of all it wrote, for fa_replace), with the
 * disk's retries; 0 or the error. V4: a short write is gone on with (as
 * the Console's cp); one that moves nothing is a full disk, unless the
 * filesystem only needs a save first (ext2_disk_again). */
static int fa_lay_put(const char *path, struct fa_judged *mine, uint64_t off, const uint8_t *buf, uint32_t n)
{
    int r = 0;
    uint32_t tries = 0, done = 0;
    for (uint32_t i = 0; i < n; i++)
        mine->sum = FA_SUM(mine->sum, buf[i]);
    mine->n += n;
    do {
        struct vfs *v = vfs_root();
        struct vnode *vn = 0;
        int64_t put = 0;
        bool again = false;
        struct undo_ident at;
        if (fa_opt_savehold && fa_end_at && !fa_late()) {   /* the test option savehold (V3): a save that never ends */
            klogf("Files: the saves that wait are held (the test option savehold)\n");
            while (!fa_late()) {
            }
        }
        if (fa_late())
            return -FS_EAGAIN;          /* 1.6a S4c-2 (F3): the time limit */
        fd_vfs_acquire();
        r = fa_lookup_locked(path, &vn);
        fa_ident_locked(path, &at);
        if (r == 0 && !undo_same(&at, &mine->id))
            r = -FS_EEXIST;
        if (r == 0) {
            put = vfs_write(v, vn, off + done, buf + done, n - done);
            again = put >= 0 && put < (int64_t)(n - done) && ext2_disk_again();
        }
        fd_vfs_release();
        if (r == 0 && put < 0)
            r = (int)put;
        if (r == 0 && put > 0) {
            done += (uint32_t)put;
            tries = 0;
        }
        if (r == 0 && done < n && (again || put == 0))
            r = again ? -FS_EAGAIN : -FS_ENOSPC;
    } while ((r == 0 && done < n) || ext2_disk_retry_by(&r, &tries, fa_end_at));
    return r;
}

/* The places saved after a change (why: for the log), as the pins are
 * (fa_pins_save_to): the folders made if missing, a left-over
 * desktop-layout.new removed, desktop-layout.new written whole (chunk by
 * chunk), read back with the reader's own checks (the owner's guard of 27
 * Dec 2026: a file it would refuse never replaces the old one: removed,
 * the old file kept), then renamed over desktop-layout: a power cut leaves
 * the old file or the new one. The icons shown first, then those not
 * shown; a place on another place already written is never written
 * (review A: the reader would refuse the file). Nothing while places are
 * not in use (never at a boot). While an action runs (a job, or its undo
 * guard on) the save waits (lay_wait) and is made when it ends
 * (files_app_poll; the third review: the action's guard never sees the
 * layout file change). 1.6a D2: version 2, the View settings first, saved
 * with no place in use too once a setting is (lay_set_on); the places as
 * they are while Align is off. The error (logged; said once a boot) or 0. */
static bool fa_lay_busy(void)
{
    return fa_m && (fa_job != FA_JOB_NONE || fa_u->gon);
}

/* 1.6a S4c-2 (docs/plans/1.6.md R-26): up to n bytes at offset off of the
 * regular file path, and the file's size: the bytes read, or the error. */
static int64_t fa_lay_get(const char *path, uint64_t off, uint8_t *buf, uint32_t n, uint64_t *size)
{
    struct vnode *vn = 0;
    int64_t got;
    fd_vfs_acquire();
    int r = fa_lookup_locked(path, &vn);
    if (r == 0 && (vn->type != VNODE_FILE || vnode_is_link(vn)))
        r = -FS_EINVAL;
    if (r == 0)
        *size = vn->size;
    got = r < 0 ? r : vfs_read(vfs_root(), vn, off, buf, n);
    fd_vfs_release();
    return got;
}

/* 1.6a S5-1 (R-28): the damaged copies' names: k 1 DESK_LAYOUT_DAMAGED
 * itself, 2 to DESK_LAYOUT_DAMAGED_MAX with "-<k>" after it. */
#define FA_DAMAGED_NAME (sizeof(DESK_LAYOUT_DAMAGED) + 2u)

static void fa_lay_damaged_name(char *out, uint32_t k)
{
    if (k == 1)
        fa_copy(out, FA_DAMAGED_NAME, DESK_LAYOUT_DAMAGED);
    else
        ksnprintf(out, FA_DAMAGED_NAME, DESK_LAYOUT_DAMAGED "-%u", k);
}

/* The layout file and the one at path, byte for byte: 0 the same (*sum and
 * *n: the checksum and number of all their bytes), 1 not (or path not read),
 * -FS_EBUSY (the layout file's bytes are not the ones judged, was: V2), or
 * the layout file's reading error. */
static int fa_lay_compare(const char *path, const struct fa_judged *was, uint32_t *sum, uint32_t *n)
{
    const uint32_t half = FA_CHUNK / 2u;
    uint8_t *a = fa_m->chunk, *b = fa_m->chunk + half;
    uint64_t size = 0, size2 = 0, at = 0;
    *sum = FA_SUM_START;
    do {
        int64_t g1 = fa_lay_get(DESK_LAYOUT_FILE, at, a, half, &size);
        int64_t g2 = fa_lay_get(path, at, b, half, &size2);
        int64_t g = g1 < g2 ? g1 : g2;
        if (g1 < 0)
            return (int)g1;
        if (g2 < 0 || size != size2 || (g == 0 && at < size))
            return 1;
        for (int64_t i = 0; i < g; i++) {
            if (a[i] != b[i])
                return 1;
            *sum = FA_SUM(*sum, a[i]);
            if (at + (uint64_t)i + 1u == was->n && *sum != was->sum)
                return -FS_EBUSY;
        }
        at += (uint64_t)g;
    } while (at < size);
    *n = (uint32_t)at;
    return 0;
}

/* The damaged layout file (at most DESK_LAYOUT_FILE_MAX bytes) copied as
 * every save is made: written whole as desktop-layout.damaged.new, read
 * back and compared with the file byte for byte, then renamed, only while
 * the file is still the one judged, was, and no program has it open (R1:
 * fa_replace): 0, FA_HELD, FA_TAKEN, -FS_EBUSY (the file is another one
 * since: V7), or the error, the file as it was. was: judged as far as its
 * first bad line; its checksum is the whole file's then. 1.6a S5-1 (R-28):
 * an earlier copy is never replaced: the first of the nine names that is
 * free is taken (FA_TAKEN: none is); a copy that holds these very bytes, and
 * that no program has open, is enough (*kept). name: the copy's path. */
static int fa_lay_copy_damaged(struct fa_judged *was, char *name, bool *kept)
{
    uint64_t size = 0, off = 0;
    uint32_t sum = 0, n = 0, room = 0;
    struct fa_judged mine = { .sum = FA_SUM_START };
    struct undo_ident now;
    *kept = false;
    int r = fa_new_clear(DESK_LAYOUT_DAMAGED_NEW);          /* left by a copy cut short */
    for (uint32_t k = 1; r == 0 && k <= DESK_LAYOUT_DAMAGED_MAX; k++) {
        struct undo_ident there;
        fa_lay_damaged_name(name, k);
        fa_fs_ident(0, name, &there);
        if (there.kind == FILES_K_NONE)
            room++;
        if (there.kind != FILES_K_FILE || fa_is_open(name))
            continue;
        r = fa_lay_compare(name, was, &sum, &n);
        if (r == 0) {
            was->sum = sum;
            was->n = n;
            *kept = true;
            return 0;
        }
        r = r == 1 ? 0 : r;
    }
    if (r == 0)
        r = room ? fa_new_make(DESK_LAYOUT_DAMAGED_NEW, &mine.id) : FA_TAKEN;
    while (r == 0) {
        int64_t got = fa_lay_get(DESK_LAYOUT_FILE, off, fa_m->chunk, FA_CHUNK, &size);
        if (got <= 0) {
            r = (int)got;
            break;
        }
        r = off + (uint64_t)got > DESK_LAYOUT_FILE_MAX
                ? -FS_EIO : fa_lay_put(DESK_LAYOUT_DAMAGED_NEW, &mine, off, fa_m->chunk, (uint32_t)got);
        off += (uint64_t)got;
    }
    if (r == 0 && off != size)
        r = -FS_EIO;                    /* not read whole */
    if (r == 0) {
        r = fa_lay_compare(DESK_LAYOUT_DAMAGED_NEW, was, &sum, &n);
        if (r == 1 || (r == 0 && n != off))
            r = -FS_EIO;
    }
    if (r == 0) {
        was->sum = sum;
        was->n = n;
        r = FA_TAKEN;
        for (uint32_t k = 1; r == FA_TAKEN && k <= DESK_LAYOUT_DAMAGED_MAX; k++) {
            fa_lay_damaged_name(name, k);
            r = fa_replace(DESK_LAYOUT_DAMAGED_NEW, &mine, name, DESK_LAYOUT_FILE, was, &now);
        }
    } else if (r != FA_HELD && !fa_late()) {
        fd_vfs_acquire();               /* V7: failed since the file changed meanwhile? */
        if (fa_judged_locked(DESK_LAYOUT_FILE, was) == -FS_EBUSY)
            r = -FS_EBUSY;
        fd_vfs_release();
    }
    if (r < 0)
        fa_new_drop(DESK_LAYOUT_DAMAGED_NEW, &mine.id);
    return r;
}

static void fa_dlg_open_with(enum fa_dlg kind, const char *action, bool by_key);    /* below */

/* 1.6a S4c-2 (F5): whether the message `said` (FA_SAID_*) is to be shown:
 * each once a boot, whatever else was said; none during the last saves
 * before the power-off (F3: no one reads it). */
static bool fa_lay_say(uint8_t said)
{
    if (fa_flushing || (fa_d->lay_said & said))
        return false;
    fa_d->lay_said |= said;
    return true;
}

/* A save failed or is refused for the reason what: D1's message. */
static void fa_lay_say_failed(const char *what)
{
    char msg[FA_STATUS_MAX];
    if (!fa_lay_say(FA_SAID_FAILED))
        return;
    ksnprintf(msg, sizeof(msg), "Icon places not saved: %s.", what);
    fa_dlg_message(msg);
}

/* R-26's message (no dead end; FA_SAID_DEAD), F4's (FA_SAID_UNREAD) and
 * the full disk's (FA_SAID_FULL: moving the file would free nothing):
 * which file, that the places are not being saved, and what to do; the
 * lines of the desktop's dialog, each within its width. */
static void fa_lay_dead_end(uint8_t said)
{
    if (!fa_lay_say(said))
        return;
    bool full = said == FA_SAID_FULL;
    fa_copy(fa_dlg_l1, sizeof(fa_dlg_l1),
            full ? FILES_APP_LAY_FULL : said == FA_SAID_UNREAD ? FILES_APP_LAY_UNREAD : FILES_APP_LAY_DAMAGED);
    fa_copy(fa_dlg_l2, sizeof(fa_dlg_l2), full ? FILES_APP_LAY_FREE : DESK_LAYOUT_FILE);
    fa_copy(fa_dlg_l3, sizeof(fa_dlg_l3), full ? "" : FILES_APP_LAY_MOVE);
    fa_dlg_open_with(FA_DLG_MESSAGE, 0, false);
}

/* The file is another one than Madire's own last (F1b, F2): logged, said once. */
static void fa_lay_changed(const char *why)
{
    klogf("Files: desktop: the icon places not saved (%s): the file changed since the start, it is kept\n", why);
    if (fa_env.logging)
        kserialf("files: desk layout not saved changed\n");
    if (fa_lay_say(FA_SAID_CHANGED))
        fa_dlg_message("Icon places not saved: the file changed since the start. Restart to use it.");
}

/* Before every save (1.6a S4c-2, F1: the file there now is judged, not
 * only the one found at the start): whether it may go on, *at the identity
 * and checksum of the file judged (kind FILES_K_NONE: none), which
 * fa_replace looks at again (F2, V2). No file: yes. Madire's own last one (the one read at the
 * start or written since: number, size, time and bytes; F1b): yes. A damaged one
 * of this version, within the limit: once it is copied. Never written
 * over: a later version's (only logged, D1), one not read whole (F4's
 * message), one over the limit (R-26's), a good one that isn't Madire's
 * own, Files' own half-made copy it could not remove (V1). R1 (data
 * safety): one a program has open is not judged at all (it may be half
 * written), nor is one it opened while it was judged; nor is anything
 * begun while it has the desktop-layout.new of a save open (V6). 0: go on;
 * FA_HELD: open; -FS_EBUSY: another file there since (V7: judge it again);
 * -1: kept. */
static int fa_lay_settle(const char *why, struct fa_judged *at)
{
    char rb[24];
    const char *log = 0, *serial = 0;
    uint64_t size = 0, have = 0;
    bool later = false;
    uint8_t said = 0;
    int r = 0;
    if (fa_is_open(DESK_LAYOUT_FILE) || fa_is_open(DESK_LAYOUT_FILE_NEW))
        return FA_HELD;
    fa_fs_ident(0, DESK_LAYOUT_FILE, &at->id);
    bool own = undo_same_exact(&at->id, &fa_d->lay_seen);
    enum desk_layout_result lr = fa_lay_read(DESK_LAYOUT_FILE, 0, 0, &r, &later, &size, &have);
    at->sum = fa_d->lay_sum;
    at->n = (uint32_t)have;
    if (r == -FS_ENOENT || r == -FS_ENOTDIR) {
        fa_d->lay_keep = FA_KEEP_NONE;
        at->id.kind = FILES_K_NONE;
        return 0;
    }
    if (fa_is_open(DESK_LAYOUT_FILE))
        return FA_HELD;
    if (fa_is_left(0, &at->id)) {
        log = "a half-made copy is there, it is kept";
        serial = "halfmade";
        said = FA_SAID_DEAD;
    } else if (r < 0 || (lr == DESK_LAYOUT_OK && have != size) || (lr == DESK_LAYOUT_E_BIG && have < FA_CHUNK) ||
        (own && fa_d->lay_keep == FA_KEEP_UNREAD)) {
        log = "the file could not be read whole, it is kept";
        serial = "unreadfile";
        said = FA_SAID_UNREAD;
    } else if (later || lr == DESK_LAYOUT_E_VERSION) {
        log = "a later version's file is kept";
        serial = "later";
    } else if (lr == DESK_LAYOUT_E_BIG) {
        log = "the damaged file is too big to copy, it is kept";
        serial = "toobig";
        said = FA_SAID_DEAD;
    } else if (lr == DESK_LAYOUT_OK) {
        if (own && fa_d->lay_sum == fa_d->lay_seen_sum && fa_d->lay_keep == FA_KEEP_NONE)
            return 0;
        fa_lay_changed(why);
        return -1;
    } else {
        char name[FA_DAMAGED_NAME];
        bool kept = false;
        r = fa_lay_copy_damaged(at, name, &kept);
        if (r == FA_HELD || (r < 0 && fa_is_open(DESK_LAYOUT_FILE)))
            return FA_HELD;
        if (r == -FS_EBUSY)
            return r;
        if (r == 0) {
            klogf("Files: desktop: the damaged icon places file %s %s: %llu bytes\n",
                  kept ? "is kept already as" : "copied to", name, (ull)size);
            if (fa_env.logging)
                kserialf("files: desk layout damaged %s %llu\n", kept ? "kept" : "copied", (ull)size);
            return 0;
        }
        klogf("Files: desktop: the damaged icon places file could not be copied to " DESK_LAYOUT_DAMAGED " (%s)\n",
              r == FA_TAKEN ? "all nine names are taken" : fa_home_reason(r, rb, sizeof(rb)));
        log = "the damaged file could not be copied, it is kept";
        serial = "nocopy";
        said = r == -FS_ENOSPC ? FA_SAID_FULL : FA_SAID_DEAD;
    }
    klogf("Files: desktop: the icon places not saved (%s): %s\n", why, log);
    if (fa_env.logging)
        kserialf("files: desk layout not saved %s\n", serial);
    /* /home read-only: moving the file would not help (nor work); Live
     * mode out of memory: it is no disk that is full. */
    if (said && (r == -FS_EROFS || (ext2_disk_mounted() && !ext2_disk_rw())))
        fa_lay_say_failed(fa_reason(-FS_EROFS, rb, sizeof(rb)));
    else if (said == FA_SAID_FULL && !ext2_disk_mounted())
        fa_lay_say_failed("there is no room left in memory");
    else if (said)
        fa_lay_dead_end(said);
    return -1;
}

/* R1 (the owner's condition): a program has the layout file (or one of the
 * save's own .new files) open: the places stay in memory and the save waits for it
 * to be closed (files_app_poll; logged once); in the last saves before the
 * power-off it is skipped, the file as it is. */
static int fa_lay_hold(const char *why, bool waited, bool said)
{
    if (fa_flushing) {
        klogf("Files: desktop: the icon places not saved (%s): another program has the file open, it is kept\n", why);
        if (fa_env.logging)
            kserialf("files: desk layout not saved open\n");
        return 0;
    }
    if (!said) {
        klogf("Files: desktop: the icon places wait for another program to close the file (%s)\n", why);
        if (fa_env.logging)
            kserialf("files: desk layout wait open\n");
    }
    if (!waited)
        fa_d->lay_why = why;
    fa_d->lay_wait = fa_d->lay_open = true;
    return 0;
}

/* One try of fa_lay_save (waited, open: whether the save waited already,
 * and for a program to close the file); -FS_EBUSY: the file there changed
 * since it was judged, nothing of it touched. */
static int fa_lay_save_try(const char *why, bool waited, bool open)
{
    char rb[24];
    if (!fa_m || !fa_d || (!fa_d->lay_on && !fa_d->lay_set_on))
        return 0;
    if (fa_lay_busy() && !fa_flushing) {
        if (!waited)
            fa_d->lay_why = why;       /* 1.6a D2: the first reason, for the save's own log line */
        if (!waited)
            klogf("Files: desktop: the icon places wait for the action to end (%s)\n", why);
        if (fa_env.logging && !waited)
            kserialf("files: desk layout wait\n");
        fa_d->lay_wait = true;
        return 0;
    }
    /* Review F3 and E (the owner's option (a)): a later version's file is
     * never touched; review D: nor one not read whole; 1.6a S4c-2: nor a
     * damaged one that is not copied, nor any that isn't Madire's own
     * (fa_lay_settle, at every save); review F1: nothing written while the
     * Desktop folder cannot be read (its places come from the file again). */
    struct fa_judged at;
    if (fa_d->lay_keep == FA_KEEP_NONE && !fa_d->lay_read) {
        klogf("Files: desktop: the icon places not saved (%s): the Desktop folder could not be read\n", why);
        if (fa_env.logging)
            kserialf("files: desk layout not saved unread\n");
        return 0;
    }
    int go = fa_lay_settle(why, &at);
    if (go == FA_HELD)
        return fa_lay_hold(why, waited, open);
    if (go < 0)
        return go == -FS_EBUSY ? go : 0;
    if (!fa_d->lay_read)
        return 0;                       /* the kept file is gone, but the Desktop folder is still unread */
    const struct files_folder *f = fa_dfolder();
    struct desk_place *done = fa_d->lay_new;     /* the places written (lay_new is free here) */
    uint32_t used = 0, places = 0, skipped = 0, longer = 0, crowded = 0;
    uint64_t off = 0;
    struct fa_judged mine = { .sum = FA_SUM_START };    /* R5: the desktop-layout.new this save makes */
    int r = fa_create(DESK_LAYOUT_DIR1, true);
    if (r == -FS_EEXIST)
        r = 0;
    if (r == 0) {
        r = fa_create(DESK_LAYOUT_DIR2, true);
        if (r == -FS_EEXIST)
            r = 0;
    }
    if (r == 0)
        r = fa_new_clear(DESK_LAYOUT_FILE_NEW);        /* left by a save cut short */
    if (r == 0)
        r = fa_new_make(DESK_LAYOUT_FILE_NEW, &mine.id);
    if (r == 0) {
        const char *h = DESK_LAYOUT_HEAD2 "\n";
        for (; *h; h++)
            fa_m->chunk[used++] = (uint8_t)*h;
        used += desk_layout_settings_line((char *)fa_m->chunk + used, FA_CHUNK - used, &fa_d->lay_set);
    }
    /* Every item's place, the hidden ones too (review F2), each snapped
     * to its cell's top left (review F6), in icon order: the icons shown
     * (0 to fa_di.n - 1) come first, so a place on one already written is
     * one not shown (review A: left out, the reader's own overlap test). */
    for (uint32_t i = 0; r == 0 && i < DESK_ICONS_MAX && i <= f->n; i++) {
        struct desk_place p = fa_lay_free() ? fa_d->lay_want[i] : desk_layout_snap_place(fa_di.size, fa_d->lay_want[i]);
        uint32_t len = 0;
        const char *nm = fa_lay_name(f, i, &len);
        if (p.x < 0)
            continue;
        if (i > 0 && !desk_layout_name_ok(nm, len)) {
            if (len > DESK_LAYOUT_NAME_MAX)
                longer++;               /* the third review: its own words */
            else
                skipped++;              /* the owner's Q4: never written */
            continue;
        }
        bool on = false;
        for (uint32_t k = 0; k < places && !on; k++)
            on = desk_layout_overlap(fa_di.size, done[k], p);
        if (on) {
            crowded++;                  /* review A: the reader's own overlap test */
            continue;
        }
        uint32_t k = desk_layout_line((char *)fa_m->chunk + used, FA_CHUNK - used, p, nm, len);
        if (k == 0) {                   /* the chunk full: written, then the line again */
            r = fa_lay_put(DESK_LAYOUT_FILE_NEW, &mine, off, fa_m->chunk, used);
            off += used;
            used = 0;
            if (r == 0)
                k = desk_layout_line((char *)fa_m->chunk, FA_CHUNK, p, nm, len);
        }
        used += k;
        if (k)
            done[places++] = p;
    }
    if (r == 0 && used)
        r = fa_lay_put(DESK_LAYOUT_FILE_NEW, &mine, off, fa_m->chunk, used);
    off += used;
    const char *bad = 0;                /* the owner's guard: why the new file failed its check */
    if (r == 0) {
        /* The owner's guard: the new file read back as the first reading
         * reads it; refused, it never replaces the old one (removed; the
         * third review: then the usual error path, its message and logs). */
        int cr = 0;
        bool later = false;
        uint64_t sz = 0, hv = 0;
        enum desk_layout_result lr = fa_lay_read(DESK_LAYOUT_FILE_NEW, 0, 0, &cr, &later, &sz, &hv);
        if (cr != 0)
            bad = fa_home_reason(cr, rb, sizeof(rb));
        else if (lr != DESK_LAYOUT_OK)
            bad = desk_layout_reason(lr);
        else if (hv != sz)
            bad = "not read whole";
        else if (sz != off)
            bad = "not the size written";
        if (bad) {
            klogf("Files: desktop: layout not saved: the new file failed its check (%s)\n", bad);
            if (fa_env.logging)
                kserialf("files: desk layout not saved check\n");
            r = -FS_EIO;
        } else {
            r = fa_replace(DESK_LAYOUT_FILE_NEW, &mine, DESK_LAYOUT_FILE, DESK_LAYOUT_FILE, &at, &fa_d->lay_seen);
            if (r == 0)
                fa_d->lay_seen_sum = mine.sum;          /* of the new file, just looked at again */
        }
    }
    if (r < 0)
        fa_new_drop(DESK_LAYOUT_FILE_NEW, &mine.id);      /* R5: nothing of a failed save is left */
    if (r == FA_HELD)
        return fa_lay_hold(why, waited, open);
    if (r == -FS_EBUSY)                 /* F2: another program's file is there now */
        return r;
    if (skipped)
        klogf("Files: desktop: %u icon place%s not saved (a control byte in the name): kept until the power-off\n",
              skipped, skipped == 1 ? "" : "s");
    if (longer)
        klogf("Files: desktop: %u icon place%s not saved (a name too long): kept until the power-off\n", longer,
              longer == 1 ? "" : "s");
    if (crowded)
        klogf("Files: desktop: %u icon place%s not saved (on another icon's place)\n", crowded,
              crowded == 1 ? "" : "s");
    if (r < 0) {
        char rw[24];
        const char *what = bad ? "the new file failed its check" : fa_home_reason(r, rw, sizeof(rw));
        klogf("Files: desktop: the icon places not saved (%s): %s: kept until the power-off\n", why, what);
        if (fa_env.logging)
            kserialf("files: desk layout not saved\n");
        fa_lay_say_failed(what);
        return r;
    }
    fa_d->lay_keep = FA_KEEP_NONE;      /* 1.6a S4c-2: the damaged file (copied) is replaced */
    klogf("Files: desktop: the icon places saved (%s): %u places, %llu bytes\n", why, places, (ull)off);
    if (fa_env.logging)
        kserialf("files: desk layout saved %u %llu\n", places, (ull)off);
    return 0;
}

/* V7: a file another program puts there while the places are being saved
 * is judged in its turn, three times at most (as the settings' save does). */
static int fa_lay_save(const char *why)
{
    bool waited = fa_d && fa_d->lay_wait, open = fa_d && fa_d->lay_open;
    int r = -FS_EBUSY;
    if (fa_d)
        fa_d->lay_wait = fa_d->lay_open = false;
    for (uint32_t n = 0; r == -FS_EBUSY && n < 3u; n++)
        r = fa_lay_save_try(why, waited, open);
    if (r != -FS_EBUSY)
        return r;
    fa_lay_changed(why);
    return 0;
}

/* The places after a reading of the Desktop folder (of: the folder shown
 * before, nf: the new one): the first reading takes the layout file's;
 * later ones keep each icon's place by name (the Trash's as it was), a
 * renamed item's to its new name, and give Files' items dropped on the
 * desktop the place they were dropped at. 1.6a D2: a new name whose
 * identity (filesystem, inode, generation, kind) is that of an item whose
 * name is gone is that item, renamed anywhere (Files, `mv`, an undo or
 * redo): it keeps its place. */
static void fa_lay_pending_clear(void)
{
    fa_d->lay_carry = false;            /* review C: no rename or drop outlives a failed reading */
    fa_d->lay_drop = fa_d->lay_drop_end = fa_d->lay_drop_last = false;
}

/* 1.6a D2: the identity of entry j of folder f (of the two in fa_d), or null. */
static const struct fa_lay_id *fa_lay_ident(const struct files_folder *f, uint32_t j)
{
    const struct fa_lay_id *id = fa_d->lay_id[f == &fa_d->folder[1] ? 1 : 0];
    for (uint32_t i = 0; i < f->n && i < FA_DESK_ITEMS; i++)
        if (id[i].kind != FILES_K_NONE && id[i].name_off == f->e[j].name_off)
            return &id[i];
    return 0;
}

/* 1.6a D2: the old folder's entry that new entry j is, renamed: its name
 * gone from the new folder, its identity the same; or -1. */
static int32_t fa_lay_renamed(const struct files_folder *of, const struct files_folder *nf, uint32_t j)
{
    const struct fa_lay_id *a = fa_lay_ident(nf, j);
    for (uint32_t i = 0; a && i < of->n && i + 1u < DESK_ICONS_MAX; i++) {
        const struct fa_lay_id *b = fa_lay_ident(of, i);
        if (!b || a->ino != b->ino || a->gen != b->gen || a->fs_id != b->fs_id || a->kind != b->kind)
            continue;
        if (fa_lay_find(nf, files_entry_name(of, i), of->e[i].name_len) < 0)
            return (int32_t)i;
    }
    return -1;
}

static void fa_lay_remap(const struct files_folder *of, const struct files_folder *nf)
{
    struct desk_place *nw = fa_d->lay_new;
    if (!fa_d->lay_read) {
        /* Review B: no place of before (indexed by an older folder) kept
         * when the file gives none; review C: nothing pending. */
        for (uint32_t i = 0; i < DESK_ICONS_MAX; i++)
            fa_d->lay_want[i] = (struct desk_place){ -1, -1 };
        fa_lay_pending_clear();
        fa_d->lay_read = true;
        fa_d->lay_on = fa_lay_load(nf);
        if (fa_d->lay_set.automatic || !fa_d->lay_set.align)
            fa_d->lay_on = true;        /* 1.6a D2: a setting of before, no file */
        return;
    }
    uint16_t *from = fa_d->lay_out;     /* each new icon's old icon (0xFFFF: none); lay_out is free here */
    bool was_on = fa_d->lay_on;
    uint32_t shown = fa_lay_n();        /* 1.6a D2: of the folder before, hidden or not */
    uint8_t dropped[DESK_ICONS_MAX];
    dropped[0] = 0;
    nw[0] = fa_d->lay_want[0];
    from[0] = 0;
    for (uint32_t j = 0; j + 1u < DESK_ICONS_MAX; j++) {
        nw[j + 1u] = (struct desk_place){ -1, -1 };
        from[j + 1u] = 0xFFFFu;
        dropped[j + 1u] = 0;
        if (j >= nf->n)
            continue;
        const char *nm = files_entry_name(nf, j);
        bool found = false;
        for (uint32_t i = 0; i < of->n && i + 1u < DESK_ICONS_MAX && !found; i++)
            if (fa_same(files_entry_name(of, i), nm)) {
                nw[j + 1u] = fa_d->lay_want[i + 1u];
                from[j + 1u] = (uint16_t)(i + 1u);
                found = true;
            }
        if (found)
            continue;
        int32_t old = fa_lay_renamed(of, nf, j);        /* 1.6a D2 */
        if (old >= 0) {
            nw[j + 1u] = fa_d->lay_want[old + 1];
            from[j + 1u] = (uint16_t)(old + 1);
            if (fa_env.logging && was_on)
                kserialf("files: desk place kept %u\n", j + 1u);
        } else if (fa_d->lay_carry && fa_same(fa_d->lay_carry_name, nm)) {
            nw[j + 1u] = fa_d->lay_carry_at;
        } else if (fa_d->lay_drop) {
            nw[j + 1u] = fa_d->lay_drop_at;     /* each to the free cell nearest it */
            dropped[j + 1u] = 1;
            fa_d->lay_on = true;
        }
    }
    if (fa_d->lay_on && !was_on) {
        /* Review F4: the first places come from a drop: every other icon
         * shown keeps the cell it has now as its place (not packed again
         * around the dropped items). */
        for (uint32_t j = 0; j < DESK_ICONS_MAX; j++)
            if (from[j] != 0xFFFFu && from[j] < shown && fa_lay_here(from[j]).x >= 0)
                nw[j] = fa_lay_here(from[j]);
    }
    if (fa_lay_free()) {
        /* 1.6a D2: Align off: the items there stay exactly where they are:
         * each dropped one goes to the free spot nearest the drop point. */
        struct desk_place m = fa_lay_max();
        uint32_t n = nf->n + 1u < DESK_ICONS_MAX ? nf->n + 1u : DESK_ICONS_MAX;
        for (uint32_t j = 0; j < n; j++)
            if (dropped[j])
                nw[j].x = -1;
        for (uint32_t j = 0; j < n; j++)
            if (dropped[j])
                nw[j] = desk_layout_spot(fa_di.size, nw, n, fa_d->lay_drop_at, m, fa_di.cols, fa_di.rows);
    }
    for (uint32_t i = 0; i < DESK_ICONS_MAX; i++)
        fa_d->lay_want[i] = nw[i];
    fa_d->lay_carry = false;
    if (fa_d->lay_drop_last)
        fa_d->lay_drop = fa_d->lay_drop_end = fa_d->lay_drop_last = false;
}

/* The cell (col, row) nearest a cell's top left at screen point (x, y)
 * (either may lie off the grid; floor). 1.6a D2: at the icons' size. */
static void fa_lay_cell_at(int32_t x, int32_t y, int32_t *col, int32_t *row)
{
    uint32_t s = fa_env.scale;
    const struct desk_size_def *z = desk_size_def(fa_di.size);
    int32_t px = ui_px(z->cell_w, s) + ui_px(DESK_GAP_DP, s), py = ui_px(z->cell_h, s) + ui_px(DESK_GAP_DP, s);
    int32_t ox = x - fa_di.area.x - ui_px(DESK_MARGIN_X_DP, s) + px / 2;
    int32_t oy = y - fa_di.area.y - ui_px(DESK_MARGIN_Y_DP, s) + py / 2;
    *col = ox >= 0 ? ox / px : -((px - 1 - ox) / px);
    *row = oy >= 0 ? oy / py : -((py - 1 - oy) / py);
}

/* 1.6a D2: the free place of a cell whose top left is at screen point
 * (x, y), moved inside the area. */
static struct desk_place fa_lay_free_at(int32_t x, int32_t y)
{
    struct desk_place m = fa_lay_max();
    int32_t px = desk_icons_dp(fa_di.size, fa_di.scale, false, x - fa_di.area.x);
    int32_t py = desk_icons_dp(fa_di.size, fa_di.scale, true, y - fa_di.area.y);
    return (struct desk_place){ (int16_t)(px < 0 ? 0 : px > m.x ? m.x : px), (int16_t)(py < 0 ? 0 : py > m.y ? m.y : py) };
}

/* The place of Files' items dropped on the desktop at (x, y): the cell
 * nearest one centred there (1.6a D2: Align off: that place itself). */
static struct desk_place fa_lay_drop_place(int32_t x, int32_t y)
{
    const struct desk_size_def *z = desk_size_def(fa_di.size);
    int32_t c, r;
    x -= ui_px(z->cell_w, fa_env.scale) / 2;
    y -= ui_px(z->cell_h, fa_env.scale) / 2;
    if (!fa_d->lay_set.align && !fa_d->lay_set.automatic)
        return fa_lay_free_at(x, y);
    fa_lay_cell_at(x, y, &c, &r);
    return desk_layout_cell_place(fa_di.size, c < 0 ? 0u : (uint32_t)c, r < 0 ? 0u : (uint32_t)r);
}

/* A place's 4 bytes (x, y, low byte first) into p. 1.6a D2: the icons'
 * size now in their top bits (dp never reach them; Medium 0, as D1's), so
 * an undo after a change of size puts the icon at the same cell; no place:
 * all ones. */
static void fa_lay_bytes(char *p, struct desk_place a)
{
    uint32_t x = 0xFFFFu, y = 0xFFFFu;
    if (a.x >= 0) {
        x = (uint32_t)a.x | ((uint32_t)fa_di.size & 1u) << 15;
        y = (uint32_t)a.y | ((uint32_t)fa_di.size >> 1 & 1u) << 15;
    }
    p[0] = (char)(x & 0xFF);
    p[1] = (char)(x >> 8);
    p[2] = (char)(y & 0xFF);
    p[3] = (char)(y >> 8);
}

static struct desk_place fa_lay_unbytes(const char *p)
{
    uint32_t x = (uint8_t)p[0] | ((uint32_t)(uint8_t)p[1] << 8), y = (uint8_t)p[2] | ((uint32_t)(uint8_t)p[3] << 8);
    if (x == 0xFFFFu && y == 0xFFFFu)
        return (struct desk_place){ -1, -1 };
    return desk_layout_convert((struct desk_place){ (int16_t)(x & 0x7FFFu), (int16_t)(y & 0x7FFFu) },
                               x >> 15 | (y >> 15) << 1, fa_di.size);
}

/* 1.6a D2: the first m icons' new places (lay_new) taken: those that change
 * recorded for undo as one Move (UNDO_A_PLACE); how many changed. */
static uint32_t fa_lay_take(uint32_t m)
{
    const struct files_folder *f = fa_dfolder();
    struct desk_place *w = fa_d->lay_want, *nw = fa_d->lay_new;
    uint32_t changed = 0;
    for (uint32_t i = 0; i < m; i++)
        changed += nw[i].x != w[i].x || nw[i].y != w[i].y;
    if (changed && fa_m && !fa_u->hist.building) {
        fa_undo_begin(UNDO_A_PLACE, FA_DESKTOP, FA_DESKTOP);
        for (uint32_t i = 0; i < m; i++) {
            if (nw[i].x == w[i].x && nw[i].y == w[i].y)
                continue;
            char b[UNDO_PLACE_BYTES];
            uint32_t len = 0;
            const char *nm = fa_lay_name(f, i, &len);
            struct undo_ident none = { 0, 0, 0, 0, 0, 0, 0 };
            struct undo_dropped d = { 0, 0, 0 };
            fa_lay_bytes(b, w[i]);
            fa_lay_bytes(b + 4, nw[i]);
            (void)undo_add(&fa_u->hist, nm, len, b, UNDO_PLACE_BYTES, &none, &d);
            fa_undo_dropped(&d);
        }
        if (fa_undo_commit() == UNDO_C_TOO_LARGE)
            fa_dlg_message(FA_MSG_TOO_LARGE);
    }
    for (uint32_t i = 0; i < m; i++)
        w[i] = nw[i];
    return changed;
}

/* 1.6a D2: places in use from now on: every icon keeps where it is now as
 * its place. */
static void fa_lay_use(void)
{
    if (fa_d->lay_on)
        return;
    uint32_t n = fa_lay_n();
    for (uint32_t i = 0; i < n; i++)
        fa_d->lay_want[i] = fa_lay_here(i);
    fa_d->lay_on = true;
    fa_lay_arrange();
}

/* 1.6a D2 (D1's second review, item K): a move of icons, or its undo or
 * redo, refused while the Desktop folder cannot be read: said in the
 * dialog too. */
static bool fa_lay_unread(const char *what, const char *tail)
{
    if (fa_d->lay_read)
        return false;
    klogf("Files: %s: the Desktop folder could not be read: nothing moved%s\n", what, tail);
    fa_dlg_message("Icons not moved: the Desktop folder can't be read.");
    return true;
}

/* The desktop's selected icons dropped on empty desktop space (or on one
 * of themselves) at (x, y): their places moved (desk_layout_move: the
 * group keeps its shape, never two in a cell), recorded for undo as one
 * Move (UNDO_A_PLACE), saved. No file is touched (the owner's decision of
 * 26 Dec 2026). 1.6a D2: with Align off they stay exactly where they are
 * dropped (desk_layout_free_move); with Auto arrange they go into the row
 * of icons there (desk_layout_auto_move). */
static void fa_lay_move(int32_t x, int32_t y)
{
    int32_t held = fa_d->lay_held;
    const struct files_folder *f = fa_dfolder();
    uint32_t rows = fa_di.rows ? fa_di.rows : 1u, moved = 0;
    if (held < 0 || (uint32_t)held >= fa_di.n || !fa_di.sel[held])
        return;
    if (fa_lay_unread("desktop", ""))   /* review F1: the places wait for a reading that succeeds */
        return;
    int32_t tc, tr;
    bool free = fa_lay_free(), automatic = fa_d->lay_set.automatic;
    x -= fa_d->lay_grab_x;
    y -= fa_d->lay_grab_y;
    if (free) {                         /* 1.6a D2 */
        struct desk_place t = fa_lay_free_at(x, y), m = fa_lay_max();
        if (!desk_layout_free_move(fa_di.size, fa_d->lay_at, fa_di.n, fa_di.sel, (uint32_t)held, t.x, t.y, m.x, m.y,
                                   fa_di.cols, fa_di.rows, fa_d->lay_new))
            klogf("Files: desktop: no free spot for the icons there\n");
        for (uint32_t i = 0; i < fa_di.n; i++)
            moved += fa_d->lay_new[i].x != fa_d->lay_at[i].x || fa_d->lay_new[i].y != fa_d->lay_at[i].y;
    } else {
        fa_lay_cell_at(x, y, &tc, &tr);
        if (automatic)
            desk_layout_auto_move(fa_d->lay_cell, fa_di.n, fa_di.sel, (uint32_t)held, tc, tr, fa_di.cols, fa_di.rows,
                                  fa_d->lay_out);
        else
            desk_layout_move(fa_di.size, fa_d->lay_cell, fa_di.n, fa_di.sel, (uint32_t)held, tc, tr, fa_di.cols,
                             fa_di.rows, fa_d->lay_out);
        for (uint32_t i = 0; i < fa_di.n; i++)
            moved += fa_d->lay_out[i] != fa_d->lay_cell[i];
    }
    if (moved == 0) {
        klogf("Files: desktop: icons dropped where they were: nothing moved\n");
        if (fa_env.logging)
            kserialf("files: desk place none\n");
        return;
    }
    fa_lay_use();                       /* the first move: every icon keeps its cell as its place */
    for (uint32_t i = 0; i < fa_di.n; i++) {
        /* The new places (lay_new): an icon not moved keeps its own (one off
         * this screen its place there); with Auto arrange every icon's cell
         * is its place, so their order is the one shown. */
        uint32_t c = fa_d->lay_out[i];
        bool stays = free ? fa_d->lay_new[i].x == fa_d->lay_at[i].x && fa_d->lay_new[i].y == fa_d->lay_at[i].y
                          : c == fa_d->lay_cell[i];
        if (fa_env.logging && !stays && free)
            kserialf("files: desk place %u at %d %d\n", i, (int)fa_d->lay_new[i].x, (int)fa_d->lay_new[i].y);
        if (fa_env.logging && !stays && !free)
            kserialf("files: desk place %u %u %u\n", i, c / rows, c % rows);
        if (!free)
            fa_d->lay_new[i] = desk_layout_cell_place(fa_di.size, c / rows, c % rows);
        /* With Align off an icon on this screen keeps the place it is shown
         * at (its own, unless there was no room for all: fa_lay_arrange). */
        struct desk_place w = fa_d->lay_want[i], m = fa_lay_max();
        if (stays && !(automatic && c != 0xFFFFu) && (!free || w.x > m.x || w.y > m.y))
            fa_d->lay_new[i] = w;
    }
    (void)fa_lay_take(fa_di.n);
    fa_lay_arrange();
    {
        uint32_t len = 0, c = fa_d->lay_cell[held];
        const char *nm = held == 0 ? "Trash" : fa_lay_name(f, (uint32_t)held, &len);
        if (free)
            klogf("Files: desktop: %u icon%s moved ('%s' to %d, %d); no file touched\n", moved, moved == 1 ? "" : "s", nm,
                  (int)fa_d->lay_at[held].x, (int)fa_d->lay_at[held].y);
        else
            klogf("Files: desktop: %u icon%s moved ('%s' to column %u, row %u); no file touched\n", moved,
                  moved == 1 ? "" : "s", nm, c / rows, c % rows);
    }
    (void)fa_lay_save("a move");
    fa_desk_changed();
}

/* Undo or redo (redo) of a move of places, record k, at once (no job):
 * each icon still on the desktop goes back to its place before (redo: to
 * its place after; a taken cell: the free cell nearest it); one no longer
 * there is skipped ("removed since"); the record goes to the other list
 * (undo_finish). No file is touched but the layout file. */
static void fa_lay_undo(int32_t k, bool redo)
{
    const char *verb = redo ? "redo" : "undo";
    struct undo_rec *r = undo_rec_at(&fa_u->hist, k);
    const struct files_folder *f = fa_dfolder();
    uint32_t done = 0, skipped = 0, left = 0;
    bool kept = false;
    struct undo_dropped d = { 0, 0, 0 };
    if (fa_lay_unread(verb, " (the Move kept)"))       /* review F1: the places wait for a reading that succeeds */
        return;
    undo_unmark(&fa_u->hist, k);
    fa_lay_use();
    for (uint32_t i = 0; r && i < r->n; i++) {
        const struct undo_item *it = undo_item_at(r, i);
        int32_t ic = it->after_len == UNDO_PLACE_BYTES ? fa_lay_find(f, undo_item_before(it), it->before_len) : -1;
        if (ic < 0) {                   /* review G: one not shown is put back too */
            klogf("Files: %s: an icon left out (removed since)\n", verb);
            undo_mark(&fa_u->hist, k, i, false, 0);
            continue;
        }
        fa_d->lay_want[ic] = fa_lay_unbytes(undo_item_after(it) + (redo ? 4 : 0));
        undo_mark(&fa_u->hist, k, i, true, 0);
    }
    undo_finish(&fa_u->hist, k, &done, &skipped, &left, &kept, &d);
    fa_undo_dropped(&d);
    fa_lay_arrange();
    klogf("Files: %s: Move of icons: %u put %s, %u left out; no file touched\n", verb, done,
          redo ? "again" : "back", skipped);
    if (fa_env.logging)
        kserialf("files: %s place done=%u skipped=%u\n", verb, done, skipped);
    (void)fa_lay_save(redo ? "a redo" : "an undo");
    fa_desk_changed();
}

/* ---- 1.6a D2 (R-18): the desktop menu's View and Sort by ---- */

/* The View settings changed (why: for the log): the icons laid out again
 * and saved. */
static void fa_view_apply(const char *why)
{
    fa_di.size = fa_d->lay_set.size;
    fa_di.hidden = !fa_d->lay_set.show;
    desk_icons_resize(&fa_di, fa_di.items);
    fa_lay_arrange();
    fa_d->lay_set_on = true;
    if (fa_di.cursor < 1)
        fa_drenaming = false;           /* no field on an icon not shown (hidden, or off this size's cells) */
    else if (fa_drenaming)
        ui_textfield_fit_font(&fa_d->field, ui_desk_field_rect(&fa_di, (uint32_t)fa_di.cursor), fa_env.scale,
                              fa_env.fonts->regular);
    klogf("Files: desktop: %s: %s icons, Auto arrange %s, Align to grid %s, icons %s\n", why,
          fa_di.size == DESK_SIZE_LARGE ? "Large" : fa_di.size == DESK_SIZE_SMALL ? "Small" : "Medium",
          fa_d->lay_set.automatic ? "on" : "off", fa_d->lay_set.align ? "on" : "off",
          fa_d->lay_set.show ? "shown" : "hidden");
    (void)fa_lay_save(why);
}

/* A size chosen: every place the same cell (or the same way between two)
 * of the new grid. */
static void fa_view_size(uint32_t z)
{
    uint32_t was = fa_di.size;
    if (z == was)
        return;
    for (uint32_t i = 0; i < DESK_ICONS_MAX; i++)
        fa_d->lay_want[i] = desk_layout_convert(fa_d->lay_want[i], was, z);
    fa_d->lay_carry_at = desk_layout_convert(fa_d->lay_carry_at, was, z);
    fa_d->lay_drop_at = desk_layout_convert(fa_d->lay_drop_at, was, z);
    fa_d->lay_set.size = (uint8_t)z;
    fa_view_apply("the icons' size");
}

/* A View row: a size, or a switch turned over. Refused, and said, while the
 * Desktop folder cannot be read (D2's review): the next reading takes the
 * settings from the places file again, so a change would be lost. */
static void fa_view_do(enum ui_menu_action a)
{
    struct desk_settings *st = &fa_d->lay_set;
    if (!fa_d->lay_read) {
        klogf("Files: desktop: the Desktop folder could not be read: the View settings unchanged\n");
        fa_dlg_message("View not changed: the Desktop folder can't be read.");
        return;
    }
    switch (a) {
    case UI_MENU_D_LARGE:
        fa_view_size(DESK_SIZE_LARGE);
        break;
    case UI_MENU_D_MEDIUM:
        fa_view_size(DESK_SIZE_MEDIUM);
        break;
    case UI_MENU_D_SMALL:
        fa_view_size(DESK_SIZE_SMALL);
        break;
    case UI_MENU_D_AUTO:
        fa_lay_use();
        /* Off: the icons stay where they are (the places of before Auto
         * arrange were kept if some icons did not fit). */
        for (uint32_t i = 0; st->automatic && i < fa_lay_n(); i++)
            fa_d->lay_want[i] = fa_lay_here(i);
        st->automatic = !st->automatic;
        fa_view_apply("Auto arrange");
        break;
    case UI_MENU_D_ALIGN:
        if (st->automatic)              /* greyed: Auto arrange keeps the grid */
            break;
        fa_lay_use();
        st->align = !st->align;
        fa_view_apply("Align to grid");
        break;
    case UI_MENU_D_SHOW:
        st->show = !st->show;
        fa_view_apply("Show desktop icons");
        break;
    default:
        break;
    }
}

/* desk_layout_sort's item: icon i's entry of the folder shown. */
static void fa_sort_item(void *ctx, uint32_t i, struct desk_sort_item *it)
{
    const struct files_folder *f = ctx;
    const struct files_entry *e = &f->e[i - 1u];
    it->name = files_entry_name(f, i - 1u);
    it->len = e->name_len;
    it->folder = e->kind == FILES_K_DIR;
    it->size = e->size;
    it->mtime = e->mtime;
}

/* Sort by, once (the owner's Q1 A of 31 Dec 2026): the icons shown put in
 * the first cells in that order (the Trash, folders, files), in place of
 * the places they had; one undoable Move. */
static void fa_view_sort(enum desk_sort by)
{
    static const char *const names[] = { "name", "size", "type", "date" };
    struct files_folder *f = fa_dfolder();
    uint32_t n = f->n + 1u < DESK_ICONS_MAX ? f->n + 1u : DESK_ICONS_MAX;
    uint32_t shown = fa_lay_n(), rows = fa_di.rows ? fa_di.rows : 1u, at = 0, moved = 0;
    uint8_t order[DESK_ICONS_MAX];
    if (fa_lay_unread("desktop", ""))
        return;
    desk_layout_sort(by, n, fa_sort_item, f, order);
    for (uint32_t k = 0; k < n; k++) {
        uint32_t i = order[k];
        struct desk_place p = { -1, -1 }, now = fa_d->lay_on ? fa_d->lay_want[i] : fa_lay_here(i);
        if (i < shown) {
            p = desk_layout_cell_place(fa_di.size, at / rows, at % rows);
            at++;
        } else if (!fa_d->lay_on) {
            now = p;                    /* packed: it has no place */
        }
        fa_d->lay_new[i] = p;
        moved += p.x != now.x || p.y != now.y;
    }
    klogf("Files: desktop: icons sorted by %s: %u moved; no file touched\n", names[by], moved);
    if (fa_env.logging)
        kserialf("files: desk sort %s %u\n", names[by], moved);
    if (moved == 0)
        return;
    /* fa_lay_use keeps lay_new: it only sets the places and arranges. */
    fa_lay_use();
    (void)fa_lay_take(n);
    fa_lay_arrange();
    (void)fa_lay_save("a sort");
}

/* The reading's end: the new folder shown, the selection, the cursor and
 * the anchor kept by name (the Trash's as they were), a new item selected
 * (and renamed after New Folder or New File); logged when anything
 * changed. */
static void fa_desk_read_done(int r)
{
    uint32_t k = fa_dcur ^ 1u;
    struct files_folder *nf = &fa_d->folder[k], *of = &fa_d->folder[fa_dcur];
    bool full = fa_trash_n > 0;
    if (r == 0)
        files_folder_sort(nf);
    else
        nf->n = 0;
    fa_dreading = false;
    fa_dreads++;
    bool changed = nf->n != of->n || full != fa_trash_full || fa_dreads == 1u;
    uint8_t nsel[DESK_ICONS_MAX];
    int32_t ncur = fa_di.cursor == 0 ? 0 : -1, nanc = fa_di.anchor == 0 ? 0 : -1;
    for (uint32_t i = 0; i < DESK_ICONS_MAX; i++)
        nsel[i] = 0;
    nsel[0] = fa_di.sel[0];
    for (uint32_t j = 0; j < nf->n && j + 1u < DESK_ICONS_MAX; j++) {
        const char *nm = files_entry_name(nf, j);
        nsel[j + 1u] = 0;
        bool found = false;
        for (uint32_t i = 0; i < of->n && !found; i++) {
            if (!fa_same(files_entry_name(of, i), nm))
                continue;
            found = true;
            if (of->e[i].kind != nf->e[j].kind || i != j)
                changed = true;
            if (i + 1u < fa_di.n && fa_di.sel[i + 1u])
                nsel[j + 1u] = 1;
            if (fa_di.cursor == (int32_t)(i + 1u))
                ncur = (int32_t)(j + 1u);
            if (fa_di.anchor == (int32_t)(i + 1u))
                nanc = (int32_t)(j + 1u);
        }
        if (!found)
            changed = true;
    }
    fa_dcur = k;
    for (uint32_t j = 0; j < nf->n && j < FA_DESK_ITEMS; j++) {
        const char *nm = files_entry_name(nf, j);
        int icon = fa_desk_icon_for(&nf->e[j], nm);
        fa_d->items[j].name = nm;
        fa_d->items[j].icon = icon;
        fa_d->items[j].selected = false;
        fa_d->ditems[j].name = nm;
        fa_d->ditems[j].icon = icon;
    }
    fa_trash_full = full;
    bool first = !fa_d->lay_read, was_on = fa_d->lay_on;
    if (first && r == 0) {
        /* 1.6a D1: the icons as drawn before the first reading (the Trash
         * in cell 0) repainted too: the places may move them elsewhere. */
        struct rect was = ui_desk_bounds(&fa_di, fa_di.n);
        fa_dlast = ui_rect_empty(fa_dlast) ? was : ui_rect_union(fa_dlast, was);
    }
    if (r != 0 && fa_d->lay_read) {
        /* 1.6a D1 (review F1, the owner's decision of 27 Dec 2026): a
         * failed reading leaves the places alone (no mapping, no
         * arranging, no save); the next reading that succeeds takes them
         * from the layout file again, which nothing wrote meanwhile. */
        fa_d->lay_read = false;
        fa_lay_pending_clear();
        klogf("Files: desktop: the Desktop folder could not be read: the icon places kept (read again from the "
              "file when it can be read)\n");
        if (fa_env.logging)
            kserialf("files: desk layout kept\n");
    }
    if (r == 0)
        fa_lay_remap(of, nf);           /* 1.6a D1: the places follow the names */
    desk_icons_resize(&fa_di, nf->n);
    if (r == 0) {
        struct desk_place before[DESK_ICONS_MAX];       /* 1.6a D2: cells or free places */
        for (uint32_t i = 0; i < DESK_ICONS_MAX; i++)
            before[i] = fa_lay_here(i);
        fa_lay_arrange();
        for (uint32_t i = 0; i < fa_di.n; i++) {
            struct desk_place now = fa_lay_here(i);
            if (before[i].x != now.x || before[i].y != now.y)
                changed = true;
        }
        if (fa_d->lay_on && !first && (changed || !was_on))
            (void)fa_lay_save(was_on ? "the Desktop folder changed" : "items dropped on the desktop");
    }
    if (fa_desk_cut_marks())            /* 1.6a R3: the folder read again, its cut items marked again */
        changed = true;
    for (uint32_t i = 0; i < fa_di.n; i++)
        fa_di.sel[i] = i <= nf->n ? nsel[i] : 0u;
    fa_di.cursor = ncur < (int32_t)fa_di.n ? ncur : -1;
    fa_di.anchor = nanc < (int32_t)fa_di.n ? nanc : -1;
    if (fa_di.cursor < 0)
        fa_di.ring = false;
    if (fa_d->select_name[0]) {
        for (uint32_t j = 0; j < nf->n && j + 1u < fa_di.n; j++)
            if (fa_same(files_entry_name(nf, j), fa_d->select_name)) {
                for (uint32_t i = 0; i < fa_di.n; i++)
                    fa_di.sel[i] = 0;
                fa_di.sel[j + 1u] = 1;
                fa_di.cursor = fa_di.anchor = (int32_t)(j + 1u);
                if (fa_drename_after)
                    fa_desk_rename_begin();
                changed = true;
                break;
            }
        fa_d->select_name[0] = '\0';
    }
    fa_drename_after = false;
    if (!changed)
        return;
    uint32_t shown = fa_di.n ? fa_di.n - 1u : 0u;       /* without the Trash; 1.6a D2: none while hidden */
    klogf("Files: desktop: " FA_DESKTOP " %s: %u items (%u shown), the Trash %s\n",
          r == 0 ? "read" : "not there", nf->n, shown, fa_trash_full ? "full" : "empty");
    if (fa_env.logging) {
        kserialf("files: desk items %u %u exists=%u writable=%u trash=%u\n", nf->n, shown, fa_dexists ? 1u : 0u,
                 fa_dwritable ? 1u : 0u, fa_trash_full ? 1u : 0u);
        for (uint32_t j = 0; j < nf->n; j++)
            kserialf("files: desk item %u %c %s\n", j + 1u, nf->e[j].kind == FILES_K_DIR ? 'D'
                     : nf->e[j].kind == FILES_K_LINK ? 'L' : 'F', files_entry_name(nf, j));
    }
    fa_desk_changed();
}

/* One hold: at most FA_HOLD_ENTRIES entries of the Desktop folder; at its
 * end (or with no such folder) whether it exists and can change, the
 * Trash's items counted and whether /home/user can change. */
static void fa_desk_read_hold(void)
{
    uint32_t k = fa_dcur ^ 1u;
    struct files_folder *f = &fa_d->folder[k];
    struct vfs *v = vfs_root();
    struct vnode *dir = 0;
    bool done = false;
    fd_vfs_acquire();
    int r = fa_lookup_locked(FA_DESKTOP, &dir);
    if (r == 0 && dir->type != VNODE_DIR)
        r = -FS_ENOTDIR;
    if (r == 0 && fa_opt_deskfail) {    /* 1.6a D1 (review F1): the test option deskfail */
        struct vnode *t = 0;
        if (fa_lookup_locked(FA_DESKFAIL_FILE, &t) == 0) {
            r = -FS_EIO;
            klogf("Files: desktop: test option deskfail: the reading fails (" FA_DESKFAIL_FILE " exists)\n");
        }
    }
    if (r == 0) {
        uint32_t count = 0;
        struct vnode *e = vfs_entry_from(v, dir, fa_dcookie);
        while (e && count < FA_HOLD_ENTRIES) {
            size_t len = 0;
            const char *name = vfs_entry_name(v, e, &len);
            struct vnode *in = vfs_enter(v, e);
            enum files_kind kind = vnode_is_link(e) ? FILES_K_LINK : in->type == VNODE_DIR ? FILES_K_DIR
                                                                                           : FILES_K_FILE;
            uint32_t before = f->n;
            enum files_add a = files_folder_add(f, name, (uint32_t)len, kind, kind == FILES_K_DIR ? 0 : in->size,
                                                in->mtime);
            if (f->n > before) {        /* 1.6a D2: its identity (fa_lay_renamed), as fa_ident_locked's */
                struct fa_lay_id *id = &fa_d->lay_id[k][before];
                const struct mount *m = mount_of(&v->mounts, in);
                id->ino = in->ino;
                id->gen = m && m->ops == &ext2_vfs_ops ? ext2_vfs_generation(in) : 0u;
                id->fs_id = in->fs_id;
                id->kind = (uint8_t)kind;
                id->name_off = f->e[before].name_off;
            }
            fa_dcookie = vfs_entry_pos(v, e) + 1;
            fa_dseen++;
            count++;
            if (a == FILES_ADD_FULL) {
                done = true;
                break;
            }
            e = vfs_entry_next(v, dir, e);
        }
        if (!e && !done) {
            int err = vfs_lookup_error(v, dir);
            if (err)
                r = err;
            else
                done = true;
        }
    }
    if (r < 0 || done) {
        fa_dexists = r == 0;
        fa_dwritable = r == 0 && vfs_writable(v, dir) == 0;
        struct vnode *t = 0, *home = 0;
        fa_trash_n = 0;
        if (fa_lookup_locked(FA_TFILES, &t) == 0 && t->type == VNODE_DIR) {
            for (struct vnode *e = vfs_entry_from(v, t, 0); e && fa_trash_n < FILES_MAX_ENTRIES;
                 e = vfs_entry_next(v, t, e)) {
                size_t len = 0;
                const char *nm = vfs_entry_name(v, e, &len);
                bool dots = (len == 1 && nm[0] == '.') || (len == 2 && nm[0] == '.' && nm[1] == '.');
                if (!dots)
                    fa_trash_n++;
            }
        }
        fa_home_writable = fa_lookup_locked(FILES_HOME, &home) == 0 && vfs_writable(v, home) == 0;
    }
    fd_vfs_release();
    fa_dholds++;
    if (r < 0 || done)
        fa_desk_read_done(r);
}

/* ---- the desktop's dialog (D3) ---- */

/* desktoplog: the dialog as drawn, for tests/qmp_desktop.py (its lines,
 * its buttons' labels, then its state; or that it is closed). */
static void fa_dlg_log(void)
{
    if (!fa_env.logging)
        return;
    if (fa_dlg == FA_DLG_NONE) {
        kserialf("files: dialog closed\n");
        return;
    }
    kserialf("files: dialog text %s\n", fa_dlg_l1);
    kserialf("files: dialog text2 %s\n", fa_dlg_l2);
    if (fa_dlg_l3[0])
        kserialf("files: dialog text3 %s\n", fa_dlg_l3);      /* 1.5 stage 15e: only with a third line */
    kserialf("files: dialog buttons %s|%s\n", fa_dlgd.label[0], fa_dlgd.buttons == 2 ? fa_dlgd.label[1] : "");
    kserialf("files: dialog state at=%d,%d,%d,%d focus=%d ring=%u st=%u%u close=%u\n", fa_dlgd.w.r.x, fa_dlgd.w.r.y,
             fa_dlgd.w.r.w, fa_dlgd.w.r.h, fa_dlgd.focus, fa_dlgd.ring ? 1u : 0u, (uint32_t)fa_dlgd.st[0],
             (uint32_t)fa_dlgd.st[1], (uint32_t)fa_dlgd.w.close);
}

static void fa_dlg_open_with(enum fa_dlg kind, const char *action, bool by_key)
{
    /* 1.6a R3: the v0.3 frame's shadow is damaged with the dialog */
    if (fa_dlg != FA_DLG_NONE)
        fa_desk_damage(ui_window_extent(&fa_dlgd.w, fa_dlgd.w.r, fa_env.scale));
    ui_desk_dialog_init3(&fa_dlgd, fa_env.scale, fa_env.fonts, fa_env.area_w, fa_env.area_h, fa_dlg_l1, fa_dlg_l2,
                         fa_dlg_l3, action, by_key);   /* 1.5 stage 15e: a third line makes it 192 dp */
    fa_dlg = kind;
    fa_dlg_press = -1;
    fa_desk_damage(ui_window_extent(&fa_dlgd.w, fa_dlgd.w.r, fa_env.scale));
    klogf("Desktop: dialog: '%s%s%s%s%s' (%s%s%s)\n", fa_dlg_l1, fa_dlg_l2[0] ? " " : "", fa_dlg_l2,
          fa_dlg_l3[0] ? " " : "", fa_dlg_l3, fa_dlgd.label[0], fa_dlgd.buttons == 2 ? ", " : "",
          fa_dlgd.buttons == 2 ? fa_dlgd.label[1] : "");
    fa_dlg_log();
}

static void fa_dlg_message(const char *text)
{
    /* 1.5 stage 15e: a third line when two do not hold the text */
    ui_desk_wrap3(fa_env.fonts->regular, text, ui_px(312, fa_env.scale), fa_dlg_l1, fa_dlg_l2, fa_dlg_l3,
                  FILES_OPS_LINE_MAX);
    fa_dlg_open_with(FA_DLG_MESSAGE, 0, false);
}

static void fa_dlg_ask(bool by_key)
{
    fa_copy(fa_dlg_l1, sizeof(fa_dlg_l1), fa_m->ask1);
    fa_copy(fa_dlg_l2, sizeof(fa_dlg_l2), fa_m->ask2);
    fa_dlg_l3[0] = '\0';               /* 1.5 stage 15e: a question has two lines */
    fa_dlg_open_with(FA_DLG_ASK, fa_m->ask_label, by_key);
}

/* Files' status message (an error an action of the desktop's left) shown in the dialog. */
static void fa_desk_show_msg(void)
{
    fa_dlg_message(fa_m->status);
}

static void fa_dlg_close(const char *why)
{
    fa_desk_damage(ui_window_extent(&fa_dlgd.w, fa_dlgd.w.r, fa_env.scale));    /* 1.6a R3: its shadow */
    fa_dlg = FA_DLG_NONE;
    fa_dlg_press = -1;
    klogf("Desktop: dialog closed (%s)\n", why);
    fa_dlg_log();
}

/* Button b (0 the first, 1 the second) chosen; the close button and Esc
 * choose the first (Cancel, or a message's OK). */
static void fa_dlg_choose(int b)
{
    enum fa_dlg kind = fa_dlg;
    bool yes = kind == FA_DLG_ASK && b == 1;
    fa_dlg_close(b == 1 ? fa_dlgd.label[1] : fa_dlgd.label[0]);
    if (kind == FA_DLG_ASK)
        fa_ask_answer(yes);
    fa_desk_changed();
}

/* The buttons' and the close button's states for the pointer at (x, y)
 * (as the power dialog's: pressed while the press on it is held and the
 * pointer is over it, hover with no press held, else normal). */
static void fa_dlg_states(int32_t x, int32_t y, bool left)
{
    bool changed = false;
    for (int b = 0; b < 3; b++) {
        bool over = b < 2 ? b < fa_dlgd.buttons && ui_rect_contains(ui_desk_dialog_button(&fa_dlgd, b), x, y)
                          : ui_rect_contains(ui_window_close_rect(fa_dlgd.w.r, fa_dlgd.scale), x, y);
        enum ui_button_state st = left && fa_dlg_press == b ? (over ? UI_BUTTON_PRESSED : UI_BUTTON_NORMAL)
                                  : over && !left ? UI_BUTTON_HOVER : UI_BUTTON_NORMAL;
        enum ui_button_state *now = b < 2 ? &fa_dlgd.st[b] : &fa_dlgd.w.close;
        if (st == *now)
            continue;
        *now = st;
        changed = true;
    }
    if (changed) {
        fa_desk_damage(fa_dlgd.w.r);
        fa_dlg_log();
    }
}

static bool fa_dlg_left;                /* a left press the dialog keeps is held */

bool files_app_dialog_open(void)
{
    return fa_dlg != FA_DLG_NONE;
}

void files_app_dialog_pointer(int32_t x, int32_t y, bool down, bool up)
{
    if (fa_dlg == FA_DLG_NONE)
        return;
    int at = -1;
    for (int b = 0; b < fa_dlgd.buttons && b < 2; b++)
        if (ui_rect_contains(ui_desk_dialog_button(&fa_dlgd, b), x, y))
            at = b;
    if (ui_rect_contains(ui_window_close_rect(fa_dlgd.w.r, fa_dlgd.scale), x, y))
        at = 2;
    if (down && !fa_dlg_left) {
        fa_dlg_left = true;
        fa_dlg_press = at;
    }
    if (up && fa_dlg_left) {
        int p = fa_dlg_press;
        fa_dlg_left = false;
        fa_dlg_press = -1;
        if (p >= 0 && p == at) {
            fa_dlg_choose(p == 2 ? 0 : p);
            return;
        }
    }
    fa_dlg_states(x, y, fa_dlg_left);
}

bool files_app_dialog_key(uint8_t keycode, bool pressed)
{
    if (fa_dlg == FA_DLG_NONE)
        return false;
    if (!pressed)
        return true;
    if (keycode == KEY_TAB && fa_dlgd.buttons == 2) {
        fa_dlgd.focus ^= 1;
        fa_dlgd.ring = true;
        fa_desk_damage(fa_dlgd.w.r);
        fa_dlg_log();
    } else if (keycode == KEY_ENTER || keycode == KEY_KP_ENTER) {
        fa_dlg_choose(fa_dlgd.focus);
    } else if (keycode == KEY_ESC) {
        fa_dlg_choose(0);
    }
    return true;
}

void files_app_dialog_paint(const struct ui_canvas *c)
{
    if (fa_dlg != FA_DLG_NONE)
        ui_desk_dialog_draw(c, &fa_dlgd);
}

/* ---- the desktop's actions ---- */

/* ui_name_exists_fn: the name is taken in the Desktop folder. */
static bool fa_desk_taken(void *ctx, const char *name)
{
    (void)ctx;
    if (!fa_m || !fa_join(fa_m->scratch2, FA_DESKTOP, name))
        return false;
    struct vnode *n = 0;
    fd_vfs_acquire();
    bool taken = fa_lookup_locked(fa_m->scratch2, &n) == 0;
    fd_vfs_release();
    return taken;
}

/* The one item selected (its icon), or -1 (none, several, or the Trash). */
static int32_t fa_desk_one(void)
{
    int32_t c = fa_di.cursor;
    if (c < 1 || (uint32_t)c >= fa_di.n || !fa_di.sel[c] || desk_icons_nsel(&fa_di) != 1)
        return -1;
    return c;
}

/* Files shows view at path (opened there, or moved there if it is open
 * and idle; raised and focused); with `select` that item selected when
 * the reading ends, and its info panel with `panel`. */
static void fa_files_show(enum files_view view, const char *path, const char *select, bool panel)
{
    if (!fa_m) {
        files_app_open();               /* only the message (no memory) */
        return;
    }
    if (fa_env.files->open) {
        if (fa_job == FA_JOB_NONE && fa_m->view.mode != UI_FILES_ASK) {
            fa_count_status();
            fa_go(view, path);
        }
        fa_env.open(fa_env.files);
    } else {
        fa_open_path = path;
        fa_open_view = view;
        files_app_open();
    }
    if (select && fa_env.files->open) {
        fa_copy(fa_m->select_name, sizeof(fa_m->select_name), select);
        fa_panel_after = panel;
    }
    fa_changed();
}

/* Icon i opened (Enter, a double click, Open): the Trash in Files' Trash
 * view; a folder in Files; a text file in the Text Viewer; anything else
 * as Files' info panel in the Desktop folder (as Files opens it). */
static void fa_desk_open(int32_t i)
{
    if (i < 0 || (uint32_t)i >= fa_di.n)
        return;
    if (i == 0) {
        klogf("Files: desktop: the Trash opened\n");
        fa_files_show(FILES_VIEW_TRASH, FA_TFILES, 0, false);
        return;
    }
    if (!fa_d || !fa_m)
        return;
    struct files_folder *f = fa_dfolder();
    const struct files_entry *e = &f->e[i - 1];
    const char *name = files_entry_name(f, (uint32_t)i - 1u);
    if (!fa_join(fa_m->scratch, FA_DESKTOP, name)) {
        fa_dlg_message("This path is too long.");
        return;
    }
    klogf("Files: desktop: '%s' opened\n", name);
    if (e->kind == FILES_K_DIR)
        fa_files_show(FILES_VIEW_FOLDER, fa_m->scratch, 0, false);
    else if (e->kind == FILES_K_FILE && fa_same(files_type_text(FILES_K_FILE, name, e->name_len), "Text file"))
        fa_open_viewer(fa_m->scratch, name, e->size);
    else
        fa_files_show(FILES_VIEW_FOLDER, FA_DESKTOP, name, true);
}

/* Properties (D4): Files at the Desktop folder with the item's info panel. */
static void fa_desk_properties(int32_t i)
{
    if (i < 1 || !fa_d || (uint32_t)i - 1u >= fa_dfolder()->n)
        return;
    const char *name = files_entry_name(fa_dfolder(), (uint32_t)i - 1u);
    klogf("Files: desktop: Properties of '%s'\n", name);
    fa_files_show(FILES_VIEW_FOLDER, FA_DESKTOP, name, true);
}

static void fa_desk_refresh(void)
{
    klogf("Files: desktop: Refresh: " FA_DESKTOP " read again\n");
    fa_dwant = true;
    fa_desk_read_start();
}

static void fa_desk_new(bool folder)
{
    char name[32];
    if (!fa_d || !fa_dwritable)
        return;
    if (fa_one_action_refused(true))        /* 1.5 stage 17 (note (20)) */
        return;
    if (!ui_name_default(folder, fa_desk_taken, 0, name, sizeof(name))) {
        fa_dlg_message("That name is already used here.");
        return;
    }
    if (!fa_join(fa_m->scratch, FA_DESKTOP, name)) {
        fa_dlg_message("This path is too long.");
        return;
    }
    int r = fa_create(fa_m->scratch, folder);
    if (r < 0) {
        char msg[FA_STATUS_MAX];
        fa_error_text(msg, sizeof(msg), "Can't create", name, r);
        fa_dlg_message(msg);
        return;
    }
    klogf("Files: desktop: %s '%s' made in " FA_DESKTOP "\n", folder ? "folder" : "file", name);
    fa_undo_record1(folder ? UNDO_A_NEW_FOLDER : UNDO_A_NEW_FILE, FA_DESKTOP, "", name, true);    /* 1.6 stage 3 */
    fa_copy(fa_d->select_name, sizeof(fa_d->select_name), name);
    fa_drename_after = true;
    fa_desk_refresh();
}

/* The rename field on the one item selected, its whole name selected (D8). */
static void fa_desk_rename_begin(void)
{
    int32_t c = fa_desk_one();
    if (c < 0 || !fa_dwritable)
        return;
    const char *name = files_entry_name(fa_dfolder(), (uint32_t)c - 1u);
    fa_copy(fa_d->rname, sizeof(fa_d->rname), name);
    ui_textfield_set(&fa_d->field, name);
    ui_textfield_select_all(&fa_d->field);
    ui_textfield_fit_font(&fa_d->field, ui_desk_field_rect(&fa_di, (uint32_t)c), fa_env.scale, fa_env.fonts->regular);
    fa_drenaming = true;
}

/* 1.5 stage 15d: the first protected folder among the desktop's
 * selection (its name), or null; with `a`, its message in the dialog. */
static const char *fa_desk_protected(bool say, enum files_prot_act a)
{
    if (!fa_d)
        return 0;
    struct files_folder *f = fa_dfolder();
    for (uint32_t j = 0; j < f->n && j + 1u < fa_di.n; j++)
        if (fa_di.sel[j + 1u] && f->e[j].kind == FILES_K_DIR && fa_protected_in(FA_DESKTOP, files_entry_name(f, j))) {
            if (say)
                fa_protected_say(files_entry_name(f, j), a, true);
            return files_entry_name(f, j);
        }
    return 0;
}

static void fa_desk_rename_start(void)
{
    if (!fa_d || fa_drenaming)
        return;
    if (fa_one_action_refused(true))        /* 1.5 stage 17 (note (20)) */
        return;
    if (fa_di.cursor > 0 && fa_di.sel[fa_di.cursor] && fa_desk_protected(true, FILES_PROT_RENAME))
        return;                         /* 1.5 stage 15d */
    fa_desk_rename_begin();
}

/* 1.5 stage 15d: Copy as path of the desktop's selected items (the Trash
 * icon is no item), one path a line. */
static void fa_desk_copy_path(void)
{
    uint32_t n = 0, len = 0;
    if (!fa_d || !fa_m)
        return;
    struct files_folder *f = fa_dfolder();
    for (uint32_t j = 0; j < f->n && j + 1u < fa_di.n; j++) {
        if (!fa_di.sel[j + 1u])
            continue;
        if (!fa_join(fa_m->scratch, FA_DESKTOP, files_entry_name(f, j)) ||
            !ui_textclip_path_add(fa_m->scratch2, UI_TEXTCLIP_MAX, &len, fa_m->scratch, fa_len(fa_m->scratch))) {
            fa_paths_too_long(true);
            return;
        }
        n++;
    }
    if (n == 0) {
        klogf("Files: desktop: Copy as path: nothing selected: nothing copied\n");
        return;
    }
    fa_paths_copied(n, len);
}

/* Enter in the rename field (or a click elsewhere): the name checked
 * (ui_name_check: a refused name keeps the field, the message in the
 * dialog), then the rename. */
static void fa_desk_rename_submit(void)
{
    const char *old = fa_d->rname, *name = fa_d->field.buf;
    if (fa_same(old, name)) {
        fa_drenaming = false;
        return;
    }
    /* 1.5 stage 17 (note (20) (f)): a field opened before an action or a
     * question stays open; its rename waits until they end. */
    if (fa_one_action_refused(true))
        return;
    enum ui_name_check c = ui_name_check(name, fa_desk_taken, 0);
    if (c == UI_NAME_EMPTY)
        return;
    if (c != UI_NAME_OK) {
        fa_dlg_message(ui_name_message(c));
        return;
    }
    fa_drenaming = false;
    if (!fa_join(fa_m->scratch, FA_DESKTOP, old) || !fa_join(fa_m->scratch2, FA_DESKTOP, name)) {
        fa_dlg_message("This path is too long.");
        return;
    }
    int r = fa_rename(fa_m->scratch, fa_m->scratch2);
    if (r < 0) {
        char msg[FA_STATUS_MAX];
        fa_error_text(msg, sizeof(msg), "Can't rename", old, r);
        fa_dlg_message(msg);
        return;
    }
    klogf("Files: desktop: '%s' renamed to '%s'\n", old, name);
    {                                   /* 1.6a D1: the new name keeps the item's place */
        int32_t i = fa_lay_find(fa_dfolder(), old, fa_len(old));
        if (i > 0 && fa_d->lay_on && fa_d->lay_want[i].x >= 0) {
            fa_d->lay_carry = true;
            fa_d->lay_carry_at = fa_d->lay_want[i];
            fa_copy(fa_d->lay_carry_name, sizeof(fa_d->lay_carry_name), name);
        }
    }
    fa_undo_record1(UNDO_A_RENAME, FA_DESKTOP, old, name, true);   /* 1.6 stage 3 */
    fa_copy(fa_d->select_name, sizeof(fa_d->select_name), name);
    fa_desk_refresh();
}

/* Cut or Copy: the items selected (the Trash is no item), at most 64. */
static void fa_desk_clip(bool cut)
{
    uint32_t n = desk_icons_nitems(&fa_di);
    if (!fa_d || n == 0 || (cut && !fa_dwritable))
        return;
    if (fa_one_action_refused(true))        /* 1.5 stage 17 (note (20)) */
        return;
    if (cut && fa_desk_protected(true, FILES_PROT_MOVE))     /* 1.5 stage 15d */
        return;
    if (n > FILES_CLIP_MAX) {
        fa_dlg_message("Only 64 items can be cut or copied at once.");
        return;
    }
    struct files_folder *f = fa_dfolder();
    files_clip_begin(&fa_m->clip, cut);
    for (uint32_t j = 0; j < f->n && j + 1u < fa_di.n; j++) {
        if (!fa_di.sel[j + 1u])
            continue;
        if (!fa_join(fa_m->scratch, FA_DESKTOP, files_entry_name(f, j)) ||
            files_clip_add(&fa_m->clip, fa_m->scratch, fa_len(fa_m->scratch)) != FILES_CLIP_OK) {
            files_clip_clear(&fa_m->clip);
            fa_clip_changed();
            fa_dlg_message("This path is too long.");
            return;
        }
    }
    klogf("Files: desktop: %u items %s from " FA_DESKTOP "\n", n, cut ? "cut" : "copied");
    fa_changed();                       /* Files' Paste may be live now */
    fa_clip_changed();                  /* 1.6a R3: the cut icons dimmed (or no longer) */
}

/* Paste into the Desktop folder, or into folder icon `into` (a menu's). */
static void fa_desk_paste(int32_t into)
{
    if (!fa_d || files_clip_empty(&fa_m->clip) || !fa_dwritable)
        return;
    if (fa_one_action_refused(true))        /* 1.5 stage 17 (note (20)) */
        return;
    const char *dir = FA_DESKTOP;
    struct files_folder *f = fa_dfolder();
    if (into > 0 && (uint32_t)into - 1u < f->n && f->e[into - 1].kind == FILES_K_DIR) {
        if (!fa_join(fa_m->scratch2, FA_DESKTOP, files_entry_name(f, (uint32_t)into - 1u))) {
            fa_dlg_message("This path is too long.");
            return;
        }
        dir = fa_m->scratch2;
    }
    fa_copy(fa_m->jdir, sizeof(fa_m->jdir), dir);
    if (!fa_jdir_ok()) {
        fa_desk_show_msg();
        return;
    }
    fa_jmove = fa_m->clip.cut;
    fa_keep_status = false;
    fa_src_files();                     /* a paste takes the clipboard's paths */
    fa_job_begin(FA_JOB_PASTE, false);
    fa_jdesk_dst = true;
}

/* Delete (Move to Trash) and Shift+Delete on the items selected, as Files' Delete. */
static void fa_desk_delete(bool permanently, bool by_key)
{
    uint32_t n = desk_icons_nitems(&fa_di);
    if (!fa_d || n == 0 || !fa_dwritable)
        return;
    if (fa_one_action_refused(true))        /* 1.5 stage 17 (note (20)) */
        return;
    if (fa_desk_protected(true, FILES_PROT_DELETE))     /* 1.5 stage 15d: the whole action refused */
        return;
    fa_src_desk();
    struct files_folder *f = fa_dfolder();
    const char *name = 0;
    bool all_trashable = true;
    for (uint32_t j = 0; j < f->n && j + 1u < fa_di.n; j++) {
        if (!fa_di.sel[j + 1u])
            continue;
        if (!name)
            name = files_entry_name(f, j);
        if (!fa_join(fa_m->scratch, FA_DESKTOP, files_entry_name(f, j)) ||
            !files_ops_trashable(fa_m->scratch, fa_len(fa_m->scratch)))
            all_trashable = false;
    }
    if (permanently) {
        fa_ask_desk = true;
        fa_ask_open(FA_ASK_DELETE, n == 1 ? FILES_Q_DELETE_ONE : FILES_Q_DELETE_MANY, name, n, 0, by_key);
    } else if (!all_trashable) {
        fa_ask_desk = true;
        fa_ask_open(FA_ASK_NOTRASH, n == 1 ? FILES_Q_NOTRASH_ONE : FILES_Q_NOTRASH_MANY, name, n, 0, by_key);
    } else {
        fa_job_begin(FA_JOB_TRASH, false);
    }
}

/* The Trash icon's Empty Trash, after its question (as Files'). */
static void fa_desk_empty(bool by_key)
{
    if (!fa_d || fa_trash_n == 0 || !fa_home_writable)
        return;
    if (fa_one_action_refused(true))        /* 1.5 stage 17 (note (20)) */
        return;
    fa_src_desk();
    fa_ask_desk = true;
    fa_ask_open(FA_ASK_EMPTY, FILES_Q_EMPTY, 0, fa_trash_n, 0, by_key);
}

/* ---- the desktop's menus ---- */

static struct files_ops_state fa_desk_state(void)
{
    bool w = fa_d && fa_dwritable;
    struct files_ops_state st = { desk_icons_nitems(&fa_di), 0, fa_trash_n, w,
                                  fa_m && !files_clip_empty(&fa_m->clip), w, 0 };
    st.protected_sel = fa_desk_protected(false, FILES_PROT_DELETE) ? 1u : 0u;     /* 1.5 stage 15d */
    return st;
}

uint8_t files_app_desk_greyed(void)
{
    struct files_ops_state st = fa_desk_state();
    uint8_t g = files_ops_greyed(FILES_OPS_MENU_DESKTOP, &st);
    if (!fa_d)
        g = (uint8_t)(g | (1u << 2));   /* no memory: nothing to read again (Refresh, 1.6a D2: row 2) */
    return g;
}

uint16_t files_app_desk_child(enum ui_menu_kind k, uint16_t *ticked)
{
    *ticked = 0;
    if (k == UI_MENU_SUB_NEW) {
        struct files_ops_state st = fa_desk_state();
        return files_ops_greyed(FILES_OPS_MENU_DESK_NEW, &st);
    }
    if (k == UI_MENU_SUB_SORT)
        return !fa_d || fa_di.hidden ? 0xFu : 0u;       /* no icon shown: nothing to sort */
    if (k != UI_MENU_SUB_VIEW)
        return 0;
    if (!fa_d)
        return 0x3Fu;
    const struct desk_settings *st = &fa_d->lay_set;
    *ticked = (uint16_t)((st->size == DESK_SIZE_LARGE ? 1u : st->size == DESK_SIZE_SMALL ? 4u : 2u) |
                         (st->automatic ? 1u << 3 : 0u) | (st->align ? 1u << 4 : 0u) | (st->show ? 1u << 5 : 0u));
    return st->automatic ? 1u << 4 : 0u;        /* Auto arrange keeps the grid: Align greyed */
}

/* Icon i's menu at (x, y): the Trash icon's, or a desktop icon's (on the
 * selection; the icon selected first if it was not). */
static void fa_desk_menu_at(int32_t i, int32_t x, int32_t y, bool by_key)
{
    struct files_ops_state st = fa_desk_state();
    fa_menu_src = FA_MSRC_DESKTOP;
    fa_dmenu_icon = i;
    fa_dmenu_folder_on = false;
    fa_dmenu_name[0] = '\0';
    if (i > 0 && fa_d && (uint32_t)i - 1u < fa_dfolder()->n) {
        fa_copy(fa_dmenu_name, sizeof(fa_dmenu_name), files_entry_name(fa_dfolder(), (uint32_t)i - 1u));
        fa_dmenu_folder_on = fa_dfolder()->e[i - 1].kind == FILES_K_DIR && desk_icons_nitems(&fa_di) == 1;
    }
    enum ui_menu_kind k = i == 0 ? UI_MENU_DESK_TRASH : UI_MENU_DESK_ITEM;
    uint16_t g, alt = 0;
    if (i == 0) {
        st.writable = fa_home_writable;
        g = files_ops_greyed(FILES_OPS_MENU_DESK_TRASH, &st);
    } else {
        g = files_ops_greyed(FILES_OPS_MENU_ITEM, &st);
        fa_pin_bits(true, &g, &alt);    /* 1.5 stage 15e: Pin to M panel (row 8) */
        fa_tpin_bits(true, &g, &alt);   /* 1.5 stage 15f: Pin to taskbar (row 9) */
    }
    fa_desk_changed();
    if (fa_env.menu)
        fa_env.menu(k, x, y, by_key, g, 0, alt);
}

/* The icon a menu was opened on, found again by its name (a reading may
 * have moved it), or -1. */
static int32_t fa_desk_menu_icon(void)
{
    if (fa_dmenu_icon == 0)
        return 0;
    if (!fa_d || !fa_dmenu_name[0])
        return -1;
    struct files_folder *f = fa_dfolder();
    for (uint32_t j = 0; j < f->n && j + 1u < fa_di.n; j++)
        if (fa_same(files_entry_name(f, j), fa_dmenu_name))
            return (int32_t)(j + 1u);
    return -1;
}

static void fa_desk_menu(enum ui_menu_action a)
{
    int32_t icon = fa_desk_menu_icon();
    if (a >= UI_MENU_D_LARGE && a <= UI_MENU_D_SHOW) {
        if (fa_d)                       /* 1.6a D2: View: no file touched, so also while an action runs */
            fa_view_do(a);
    } else if (fa_job == FA_JOB_NONE || a == UI_MENU_F_REFRESH) {
        switch (a) {
        case UI_MENU_F_OPEN:
            fa_desk_open(icon);
            break;
        case UI_MENU_F_CUT:
        case UI_MENU_F_COPY:
            fa_desk_clip(a == UI_MENU_F_CUT);
            break;
        case UI_MENU_F_COPY_PATH:       /* 1.5 stage 15d */
            fa_desk_copy_path();
            break;
        case UI_MENU_F_PASTE:
            fa_desk_paste(fa_dmenu_folder_on ? icon : -1);
            break;
        case UI_MENU_F_RENAME:
            fa_desk_rename_start();
            break;
        case UI_MENU_F_TRASH:
            fa_desk_delete(false, false);
            break;
        case UI_MENU_F_PROPERTIES:
            fa_desk_properties(icon);
            break;
        case UI_MENU_F_NEW_FOLDER:
        case UI_MENU_F_NEW_FILE:
            fa_desk_new(a == UI_MENU_F_NEW_FOLDER);
            break;
        case UI_MENU_F_REFRESH:
            fa_desk_refresh();
            break;
        case UI_MENU_F_UNDO:            /* 1.6 stage 3: the desktop menu's top rows */
        case UI_MENU_F_REDO:
            fa_undo_start(a == UI_MENU_F_REDO, true);
            break;
        case UI_MENU_F_EMPTY:
            fa_desk_empty(false);
            break;
        case UI_MENU_PIN:               /* 1.5 stage 15e */
        case UI_MENU_UNPIN:
            fa_pin_do(a == UI_MENU_UNPIN, true);
            break;
        case UI_MENU_TPIN:              /* 1.5 stage 15f */
        case UI_MENU_TUNPIN:
            fa_tpin_do(a == UI_MENU_TUNPIN, true);
            break;
        case UI_MENU_D_SORT_NAME:       /* 1.6a D2 */
        case UI_MENU_D_SORT_SIZE:
        case UI_MENU_D_SORT_TYPE:
        case UI_MENU_D_SORT_DATE:
            if (fa_d)
                fa_view_sort(a == UI_MENU_D_SORT_NAME   ? DESK_SORT_NAME
                             : a == UI_MENU_D_SORT_SIZE ? DESK_SORT_SIZE
                             : a == UI_MENU_D_SORT_TYPE ? DESK_SORT_TYPE
                                                        : DESK_SORT_DATE);
            break;
        default:
            break;
        }
    } else {
        (void)fa_one_action_refused(true);     /* 1.5 stage 17 (note (20)): never silently */
    }
    fa_dmenu_icon = -1;
    fa_dmenu_folder_on = false;
    fa_desk_changed();
}

bool files_app_desk_right(int32_t x, int32_t y)
{
    /* 1.5 stage 15d: the desktop's rename field: its menu. */
    if (fa_drenaming && fa_d && fa_di.cursor > 0 &&
        ui_rect_contains(ui_desk_field_rect(&fa_di, (uint32_t)fa_di.cursor), x, y)) {
        fa_field_menu(&fa_d->field, FA_MSRC_DFIELD, x, y, false);
        return true;
    }
    int32_t i = desk_icons_at(&fa_di, x, y);
    if (i < 0 || fa_drenaming)
        return false;
    if (!fa_di.sel[i])
        desk_icons_click(&fa_di, i, 0);
    fa_di.cursor = i;
    fa_desk_menu_at(i, x, y, false);
    return true;
}

void files_app_desk_space(void)
{
    desk_icons_click(&fa_di, -1, 0);
    fa_menu_src = FA_MSRC_DESKTOP;
    fa_dmenu_icon = -1;
    fa_dmenu_folder_on = false;
    fa_desk_changed();
}

bool files_app_desk_icon_at(int32_t x, int32_t y)
{
    /* 1.5 stage 15d: the rename field counts as its icon (its menu, not the desktop's). */
    if (fa_drenaming && fa_d && fa_di.cursor > 0 &&
        ui_rect_contains(ui_desk_field_rect(&fa_di, (uint32_t)fa_di.cursor), x, y))
        return true;
    return desk_icons_at(&fa_di, x, y) >= 0;
}

/* ---- the desktop's keys (D6) ---- */

static bool fa_desk_gesture_cancel(const char *why)
{
    bool any = fa_dpress != FA_PRESS_NONE || fa_dband || (fa_drag && fa_drag_desk);
    if (fa_drag && fa_drag_desk) {
        fa_drag_stop();
        klogf("Files: drag cancelled (%s): nothing changed\n", why);
        if (fa_env.logging)
            kserialf("files: drag cancelled (%s)\n", why);
    }
    if (fa_dband) {
        for (uint32_t i = 0; i < fa_di.n; i++)
            fa_di.sel[i] = fa_dband_base[i];
        fa_dband = false;
        klogf("Files: desktop: box selection cancelled: %u icons selected\n", desk_icons_nsel(&fa_di));
    }
    fa_dpress = FA_PRESS_NONE;
    return any;
}

/* 1.6 stage 2: icon i's shown name for type-to-select (icon 0 the Trash). */
static const char *fa_desk_name(void *ctx, uint32_t i)
{
    (void)ctx;
    if (i == 0)
        return "Trash";
    if (!fa_d || i > FA_DESK_ITEMS || i > fa_di.items)
        return 0;
    return fa_d->ditems[i - 1u].name;
}

/* 1.6a D2: a key that acts on the desktop's icons (those that do nothing
 * while the icons are hidden): the arrows, Home, End, Enter, F2, Delete,
 * Ctrl+C, X and A, Copy as path, a letter or a digit. */
static bool fa_desk_icon_key(const struct key_event *e)
{
    uint8_t k = e->keycode;
    char c = e->ascii;
    if (k == KEY_UP || k == KEY_DOWN || k == KEY_LEFT || k == KEY_RIGHT || k == KEY_HOME || k == KEY_END ||
        k == KEY_ENTER || k == KEY_KP_ENTER || k == KEY_F2 || k == KEY_DELETE)
        return true;
    if (k != KEY_CHAR || (e->flags & KEY_ALT))
        return false;
    if (!(e->flags & KEY_CTRL))
        return desk_icons_type_key(k, c, e->flags) != 0;
    if (c >= 1 && c <= 26)
        c = (char)(c + 'a' - 1);
    if (c >= 'A' && c <= 'Z')
        c = (char)(c + 'a' - 'A');
    return c == 'c' || c == 'x' || c == 'a';
}

bool files_app_desk_key(const struct key_event *e)
{
    uint8_t k = e->keycode;
    bool pressed = (e->flags & KEY_PRESSED) != 0, shift = (e->flags & KEY_SHIFT) != 0;
    bool ctrl = (e->flags & KEY_CTRL) && !(e->flags & KEY_ALT), alt = (e->flags & KEY_ALT) && !(e->flags & KEY_CTRL);
    bool plain = !(e->flags & (KEY_CTRL | KEY_ALT));
    /* D6: a modifier alone (pressed or released) never opens the Console window. */
    if (k == KEY_LSHIFT || k == KEY_RSHIFT || k == KEY_LCTRL || k == KEY_RCTRL || k == KEY_LALT || k == KEY_RALT)
        return true;
    if (fa_dpress != FA_PRESS_NONE || fa_dband || (fa_drag && fa_drag_desk)) {
        if (pressed && k == KEY_ESC && fa_desk_gesture_cancel("Esc"))
            fa_desk_changed();
        return true;
    }
    if (fa_drenaming) {
        /* 1.5 stage 15d: the field's Ctrl keys and menu, as Files' field. */
        if (fa_menu_key(e)) {
            struct rect fr = ui_desk_field_rect(&fa_di, (uint32_t)fa_di.cursor);
            fa_field_menu(&fa_d->field, FA_MSRC_DFIELD, fr.x, fr.y + fr.h, true);
            return true;
        }
        enum ui_menu_action fop = fa_field_ctrl(e);
        enum ui_tf_result r = fop != UI_MENU_NONE ? fa_field_do(&fa_d->field, fop) : ui_textfield_key(&fa_d->field, e);
        if (r == UI_TF_SUBMIT)
            fa_desk_rename_submit();
        else if (r == UI_TF_CANCEL)
            fa_drenaming = false;
        if (r != UI_TF_NONE && r != UI_TF_PASS) {
            if (fa_drenaming)
                ui_textfield_fit_font(&fa_d->field, ui_desk_field_rect(&fa_di, (uint32_t)fa_di.cursor), fa_env.scale,
                                      fa_env.fonts->regular);
            fa_desk_changed();
        }
        return true;
    }
    if (!pressed)
        return false;
    /* 1.6a D2: Ctrl+Shift+2, 3, 4: View's Large, Medium, Small icons (the
     * key's character with Shift, or the digit). */
    if (ctrl && shift && k == KEY_CHAR && fa_d) {
        char c = e->ascii;
        enum ui_menu_action a = c == '2' || c == '@' ? UI_MENU_D_LARGE : c == '3' || c == '#' ? UI_MENU_D_MEDIUM
                                : c == '4' || c == '$' ? UI_MENU_D_SMALL : UI_MENU_NONE;
        if (a != UI_MENU_NONE) {
            fa_view_do(a);
            fa_desk_changed();
            return true;
        }
    }
    if (fa_di.hidden && fa_desk_icon_key(e))
        return true;                    /* 1.6a D2 (the owner's Q6): no icon shown: the icons' keys do nothing */
    /* 1.6 stage 2 (C2 item 1): type-to-select, a letter or a digit with no
     * Ctrl and no Alt (after the gesture and the rename field above). */
    char tc = desk_icons_type_key(k, e->ascii, e->flags);
    if (tc) {
        if (fa_d && desk_icons_type(&fa_di, tc, fa_desk_name, 0))
            fa_desk_changed();
        return true;                    /* no match: nothing changes */
    }
    if (k == KEY_F5 && plain) {
        fa_desk_refresh();
        return true;
    }
    if ((k == KEY_UP || k == KEY_DOWN || k == KEY_LEFT || k == KEY_RIGHT || k == KEY_HOME || k == KEY_END) && plain) {
        if (desk_icons_key(&fa_di, k, e->flags) == DESK_KEY_MOVED)
            fa_desk_changed();
        return true;
    }
    if ((k == KEY_ENTER || k == KEY_KP_ENTER) && alt) {
        fa_desk_properties(fa_desk_one());
        return true;
    }
    if ((k == KEY_ENTER || k == KEY_KP_ENTER) && plain) {
        if (desk_icons_key(&fa_di, k, e->flags) != DESK_KEY_OPEN)
            return true;                /* 1.6 stage 2 (audit item 14): nothing selected: nothing opens */
        fa_desk_open(fa_di.cursor);
        return true;
    }
    if (k == KEY_F2 && plain) {
        fa_desk_rename_start();
        fa_desk_changed();
        return true;
    }
    if (k == KEY_DELETE && plain) {
        fa_desk_delete(shift, true);
        fa_desk_changed();
        return true;
    }
    if (ctrl && k == KEY_CHAR) {
        char c = e->ascii;
        if (c >= 1 && c <= 26)
            c = (char)(c + 'a' - 1);    /* a control code, as conskeys.c reads it */
        if (c >= 'A' && c <= 'Z')
            c = (char)(c + 'a' - 'A');
        if (c == 'c' && shift)
            fa_desk_copy_path();        /* 1.5 stage 15d: Ctrl+Shift+C, Copy as path */
        else if (c == 'x' || c == 'c')
            fa_desk_clip(c == 'x');
        else if (c == 'v')
            fa_desk_paste(-1);
        else if (c == 'a')
            desk_icons_select_all(&fa_di);
        else if ((c == 'z' || c == 'y') && !shift)
            fa_undo_start(c == 'y', true);  /* 1.6 stage 3: undo, redo (one history with Files') */
        else
            return true;                /* 1.6 stage 2: another Ctrl+letter: nothing */
        fa_desk_changed();
        return true;
    }
    if ((k == KEY_MENU && plain) || (k == KEY_F10 && shift && plain)) {
        int32_t c = fa_di.cursor;
        uint32_t s = fa_env.scale;
        if (c >= 0 && (uint32_t)c < fa_di.n && fa_di.sel[c]) {
            struct rect cell = desk_icons_cell(&fa_di, (uint32_t)c);
            fa_desk_menu_at(c, cell.x + cell.w / 2, cell.y + cell.h, true);
        } else {
            files_app_desk_space();
            if (fa_env.menu)
                fa_env.menu(UI_MENU_DESKTOP, ui_px(8, s), ui_px(8, s), true, files_app_desk_greyed(), 0, 0);
        }
        return true;
    }
    return true;                        /* 1.6 stage 2 (audit item 5): every other key: nothing */
}

bool files_app_gesture(void)
{
    return fa_drag || fa_band || fa_press != FA_PRESS_NONE || fa_dpress != FA_PRESS_NONE || fa_dband;
}

/* ---- the desktop's pointer (D6, note (14)) ---- */

void files_app_desk_over(bool over)
{
    fa_over_desk = over;
}

/* A press on an icon moved past the threshold: the desktop's selected
 * items are dragged (at most FILES_DRAG_MAX; the Trash is no item). */
static void fa_desk_drag_start(int32_t x, int32_t y)
{
    uint32_t n = desk_icons_nitems(&fa_di);
    bool trash = fa_di.n > 0 && fa_di.sel[0];  /* 1.6a D1: the Trash can be moved (to another place only) */
    if (!fa_d || !fa_m || (n == 0 && !trash))
        return;
    if (fa_one_action_refused(true))        /* 1.5 stage 17 (note (20)) */
        return;
    if (n > FILES_DRAG_MAX) {
        klogf("Files: drag refused: %u items selected (at most %u)\n", n, FILES_DRAG_MAX);
        if (fa_env.logging)
            kserialf("files: drag refused %u\n", n);
        fa_dlg_message("Only 64 items can be dragged at once.");
        return;
    }
    struct files_folder *f = fa_dfolder();
    int32_t first = -1;
    for (uint32_t j = 0; j < f->n && j + 1u < fa_di.n && first < 0; j++)
        if (fa_di.sel[j + 1u])
            first = (int32_t)j;
    if (first < 0 && !trash)
        return;
    /* 1.6a D1: the icon pressed is held; where in its cell (its new place
     * follows the pointer by that offset). */
    {
        int32_t held = fa_dpress_i >= 0 && (uint32_t)fa_dpress_i < fa_di.n && fa_di.sel[fa_dpress_i] ? fa_dpress_i
                       : first >= 0 ? first + 1 : 0;
        struct rect hc = desk_icons_cell(&fa_di, (uint32_t)held);
        fa_d->lay_held = held;
        fa_d->lay_grab_x = fa_dpress_x - hc.x;
        fa_d->lay_grab_y = fa_dpress_y - hc.y;
    }
    fa_drag = true;
    fa_drag_desk = true;
    fa_drag_n = n;                      /* 1.6a D1: 0 with the Trash alone (a move of its place only) */
    fa_m->drag_prot = fa_desk_protected(false, FILES_PROT_MOVE) != 0;     /* 1.5 stage 15d */
    fa_drag_ctrl = (fa_mods & KEY_CTRL) != 0;
    fa_drop = FILES_DROP_NO;
    fa_drop_why = FILES_DW_NOWHERE;
    fa_drop_kind = FILES_DT_NONE;
    fa_drop_item = fa_drop_place = -2;  /* the first target always computed */
    if (first < 0) {                    /* 1.6a D1: the Trash alone */
        fa_badge_icon = fa_trash_full ? UI_ICON_TRASH_FULL : UI_ICON_TRASH;
        fa_copy(fa_badge_text, sizeof(fa_badge_text), "Trash");
        klogf("Files: dragging the Trash icon (to another place only)\n");
    } else {
        fa_badge_icon = fa_d->items[first].icon;
        if (n == 1)
            fa_copy(fa_badge_text, sizeof(fa_badge_text), files_entry_name(f, (uint32_t)first));
        else
            ksnprintf(fa_badge_text, sizeof(fa_badge_text), "%u items", n);
        klogf("Files: dragging %u item%s from " FA_DESKTOP "\n", n, n == 1 ? "" : "s");
    }
    if (fa_env.logging)
        kserialf("files: drag start %u %s\n", n, fa_badge_text);
    fa_px = x;
    fa_py = y;
    fa_drag_target(false, x, y);
    fa_badge_move();
}

void files_app_desk_pointer(int32_t x, int32_t y, bool down, bool up, uint8_t mods, uint64_t now)
{
    /* Files' pointer (its window open and not minimised) moves and drops a
     * drag; otherwise this does. */
    bool files_drags = fa_m && fa_env.files->open && !fa_env.files->minimised;
    bool changed = false;
    uint32_t s = fa_env.scale;
    fa_mods = mods;
    if (!files_drags) {
        fa_px = x;
        fa_py = y;
    }
    if (down && fa_over_desk) {
        if (fa_drenaming && ui_rect_contains(ui_desk_field_rect(&fa_di, (uint32_t)fa_di.cursor), x, y)) {
            /* 1.5 stage 15d: a double click selects a word; a press starts a drag selection. */
            struct rect fr = ui_desk_field_rect(&fa_di, (uint32_t)fa_di.cursor);
            if (fa_m && ui_list_double(&fa_m->fclicks, now * 10u, x, y, 1, s)) {
                ui_textfield_word(&fa_d->field, fr, s, fa_env.fonts->regular, x);
            } else {
                ui_textfield_click(&fa_d->field, fr, s, fa_env.fonts->regular, x);
                if (fa_m)
                    fa_m->tdrag = FA_TDRAG_DFIELD;
            }
            fa_desk_changed();
            return;
        }
        if (fa_drenaming)
            fa_desk_rename_submit();
        if (!fa_drenaming && fa_dlg == FA_DLG_NONE) {
            int32_t i = desk_icons_at(&fa_di, x, y);
            bool defer = i >= 0 && fa_di.sel[i] && !(mods & KEY_SHIFT);
            if (!defer)
                desk_icons_click(&fa_di, i, mods);
            if (ui_list_double(&fa_dclicks, now * 10u, x, y, i, s) && i >= 0) {
                fa_desk_open(i);
            } else {
                fa_dpress = i >= 0 ? FA_PRESS_ITEM : FA_PRESS_SPACE;
                fa_dpress_x = x;
                fa_dpress_y = y;
                fa_dpress_i = i;
                fa_dpress_mods = mods;
                fa_dpress_defer = defer;
                for (uint32_t k = 0; k < fa_di.n; k++)
                    fa_dband_base[k] = fa_di.sel[k];
            }
        }
        changed = true;
    }
    if (!down && fa_m && fa_m->tdrag == FA_TDRAG_DFIELD) {     /* 1.5 stage 15d: the field's drag */
        if (fa_drenaming && fa_d) {
            struct rect fr = ui_desk_field_rect(&fa_di, (uint32_t)fa_di.cursor);
            uint16_t pos = fa_d->field.pos;
            ui_textfield_drag(&fa_d->field, fr, s, fa_env.fonts->regular, x);
            ui_textfield_fit_font(&fa_d->field, fr, s, fa_env.fonts->regular);
            if (fa_d->field.pos != pos)
                changed = true;
        }
        if (up || !fa_drenaming)
            fa_m->tdrag = FA_TDRAG_NONE;
    }
    if (!down) {
        if (fa_dpress != FA_PRESS_NONE) {
            int32_t th = ui_px(4, s), dx = x - fa_dpress_x, dy = y - fa_dpress_y;
            if (dx >= th || dx <= -th || dy >= th || dy <= -th) {
                enum fa_press kind = fa_dpress;
                fa_dpress = FA_PRESS_NONE;
                if (kind == FA_PRESS_ITEM) {
                    fa_desk_drag_start(x, y);
                } else {
                    fa_dband = true;
                    fa_dband_add = (fa_dpress_mods & KEY_CTRL) != 0;
                    fa_dband_ax = fa_dpress_x;
                    fa_dband_ay = fa_dpress_y;
                    fa_dband_bx = x;
                    fa_dband_by = y;
                    desk_icons_band(&fa_di, fa_dband_ax, fa_dband_ay, x, y, fa_dband_base, fa_dband_add);
                }
                changed = true;
            }
        } else if (fa_drag && !files_drags) {
            if (fa_drag_target(false, x, y))
                changed = true;
            fa_badge_move();
        } else if (fa_dband && (x != fa_dband_bx || y != fa_dband_by)) {
            fa_dband_bx = x;
            fa_dband_by = y;
            desk_icons_band(&fa_di, fa_dband_ax, fa_dband_ay, x, y, fa_dband_base, fa_dband_add);
            changed = true;
        }
    }
    if (up) {
        if (fa_drag && !files_drags) {
            fa_drop_go();
            changed = true;
        } else if (fa_dband) {
            fa_dband = false;
            for (uint32_t i = 0; i < fa_di.n; i++)
                if (fa_di.sel[i]) {
                    fa_di.cursor = fa_di.anchor = (int32_t)i;
                    break;
                }
            klogf("Files: desktop: box selection done: %u icons selected\n", desk_icons_nsel(&fa_di));
            if (fa_env.logging)
                kserialf("files: desk band done %u\n", desk_icons_nsel(&fa_di));
            changed = true;
        } else if (fa_dpress == FA_PRESS_ITEM && fa_dpress_defer && fa_dpress_i >= 0) {
            desk_icons_click(&fa_di, fa_dpress_i, fa_dpress_mods);
            changed = true;
        }
        fa_dpress = FA_PRESS_NONE;
    }
    if (changed)
        fa_desk_changed();
}

void files_app_desk_focus(void)
{
    fa_dwant = true;                    /* C7: the desktop gained the focus: its folder read again */
}

void files_app_desk_paint(const struct ui_canvas *c)
{
    struct ui_desk_view v = { &fa_di, fa_d ? fa_d->ditems : 0, fa_trash_full,
                              fa_drenaming && fa_di.cursor > 0 ? fa_di.cursor : -1, fa_d ? &fa_d->field : 0, fa_dband,
                              fa_desk_band_rect() };
    ui_desk_draw(c, &v, fa_env.fonts);
}

/* One pass of the desktop's loop for the icons: a hold of the reading, or
 * the reading asked for; nothing while the icons must not change. */
static void fa_desk_poll(void)
{
    if (!fa_d || fa_desk_busy())
        return;
    if (fa_dreading)
        fa_desk_read_hold();
    else if (fa_dwant)
        fa_desk_read_start();
}

/* ---- 1.5 stage 15e (docs/plans/1.5.md, note (17)(d)): the M panel's
 * pins (pins_core.h; files_app.h) ---- */

/* path's kind (links never followed) and a file's size; FILES_K_NONE if
 * it is gone (no such name, or a part of the path is no folder now). */
static enum files_kind fa_pin_stat(const char *path, uint64_t *size)
{
    struct vnode *n = 0;
    enum files_kind k;
    *size = 0;
    fd_vfs_acquire();
    int r = fa_lookup_locked(path, &n);
    if (r == -FS_ENOENT || r == -FS_ENOTDIR)
        k = FILES_K_NONE;
    else if (r < 0)
        k = FILES_K_ERROR;
    else
        k = vnode_is_link(n) ? FILES_K_LINK : n->type == VNODE_DIR ? FILES_K_DIR : FILES_K_FILE;
    if (k == FILES_K_FILE)
        *size = n->size;
    fd_vfs_release();
    return k;
}

/* For the tests (desktoplog): the pins as the panel will show them, after
 * every change and when the panel opens: "files: pins <n>", then
 * "files: pin <i> <kind> <path>" each (D a folder, F a file, L a link, E
 * an error, N gone). */
static void fa_pins_log(void)
{
    if (!fa_env.logging)
        return;
    kserialf("files: pins %u\n", fa_m->pins.n);
    for (uint32_t i = 0; i < fa_m->pins.n; i++) {
        uint64_t size = 0;
        const char *p = pins_path(&fa_m->pins, i, 0);
        enum files_kind k = fa_pin_stat(p, &size);
        kserialf("files: pin %u %c %s\n", i, k == FILES_K_DIR ? 'D' : k == FILES_K_FILE ? 'F' : k == FILES_K_LINK ? 'L'
                 : k == FILES_K_NONE ? 'N' : 'E', p);
    }
}

/* Read once when the desktop starts: PINS_FILE through the chunk, refused
 * whole (logged) if it is no regular file, over 4 KiB or has any fault. */
static void fa_pins_load(void)
{
    fa_pins_read(&fa_m->pins, PINS_FILE, "M panel", "the apps alone");
    fa_pins_log();                      /* 1.5 stage 15e: for the tests */
    pins_setup(&fa_m->tpins, TPINS_MAX, true);      /* 1.5 stage 15f: the taskbar's */
    fa_pins_read(&fa_m->tpins, TPINS_FILE, "Taskbar", "no pins");
    /* 1.6a R4-2c (the owner's decision, 26 Dec 2026): Files and Console are
     * fixed tiles, so a pin of either (made in v1.5) is left out as it is
     * read: it holds none of the 9 places. The file is not written for it;
     * it loses the line at its next save (a pin added or removed). */
    for (uint32_t i = 0; i < fa_m->tpins.n;) {
        uint32_t len = 0;
        const char *p = pins_path(&fa_m->tpins, i, &len);
        int app = pins_app(p, len);
        if (app == 0 || app == 1) {     /* pins_core.c's Files and Console */
            klogf("Taskbar: the pin '%s' left out (a fixed tile)\n", p);
            pins_remove(&fa_m->tpins, i);
            continue;
        }
        i++;
    }
    files_app_taskbar_layout();
}

/* 1.5 stage 15f: the M panel's (who "M panel") or the taskbar's pins file. */
static void fa_pins_read(struct pins *pp, const char *file, const char *who, const char *alone)
{
    char rb[24];
    uint64_t size = 0, have = 0;
    int r;
    pins_init(pp);
    fd_vfs_acquire();
    {
        struct vfs *v = vfs_root();
        struct vnode *n = 0;
        r = fa_lookup_locked(file, &n);
        if (r == 0 && (n->type != VNODE_FILE || vnode_is_link(n)))
            r = -FS_EINVAL;             /* a folder or a link is no pins file (rule SL) */
        if (r == 0) {
            size = n->size;
            while (size <= PINS_FILE_MAX && have < size) {
                int64_t got = vfs_read(v, n, have, fa_m->chunk + have, size - have);
                if (got < 0)
                    r = (int)got;
                if (got <= 0)
                    break;
                have += (uint64_t)got;
            }
        }
    }
    fd_vfs_release();
    if (r == -FS_ENOENT || r == -FS_ENOTDIR) {
        klogf("%s: no pins file (%s)\n", who, alone);
        return;
    }
    if (r == -FS_EINVAL) {
        klogf("%s: the pins file was refused (not a regular file): %s\n", who, alone);
        return;
    }
    if (r < 0) {
        klogf("%s: the pins file was refused (%s): %s\n", who, fa_reason(r, rb, sizeof(rb)), alone);
        return;
    }
    if (size > PINS_FILE_MAX) {
        klogf("%s: the pins file was refused (%s): %s\n", who, pins_reason(PINS_E_BIG), alone);
        return;
    }
    if (have != size) {
        klogf("%s: the pins file was refused (read %llu of %llu bytes): %s\n", who, (ull)have, (ull)size, alone);
        return;
    }
    enum pins_result pr = pins_parse(pp, (const char *)fa_m->chunk, (uint32_t)size);
    if (pr != PINS_OK) {
        klogf("%s: the pins file was refused (%s): %s\n", who, pins_reason(pr), alone);
        return;
    }
    klogf("%s: %u pins read from %s\n", who, pp->n, file);
}

/* Saved after every change (why: for the log): the folders made if
 * missing, pins.new written whole, renamed over pins. The error (logged)
 * if it failed, else 0: the pins are kept until the power-off. */
static int fa_pins_save_to(const struct pins *pp, const char *file, const char *file_new, const char *who,
                           const char *why);

static int fa_pins_save(const char *why)
{
    return fa_pins_save_to(&fa_m->pins, PINS_FILE, PINS_FILE_NEW, "M panel", why);
}

/* 1.5 stage 15f: the M panel's or the taskbar's (who) pins saved to file.
 * 1.6a D2: while an action runs (fa_lay_busy) the save waits, as the icon
 * places' does (fa_pins_waited, when it ends): the action's guard never
 * sees the pins file change. */
static int fa_pins_save_to(const struct pins *pp, const char *file, const char *file_new, const char *who,
                           const char *why)
{
    char rb[24];
    if (fa_d && fa_lay_busy()) {
        const char **w = &fa_d->pins_why[pp == &fa_m->tpins];
        if (!*w) {
            *w = why;                   /* the first reason */
            klogf("%s: the pins wait for the action to end (%s)\n", who, why);
        }
        return 0;
    }
    uint32_t len = pins_format(pp, (char *)fa_m->chunk, FA_CHUNK);
    int r = fa_create(PINS_DIR1, true);
    if (r == -FS_EEXIST)
        r = 0;
    if (r == 0) {
        r = fa_create(PINS_DIR2, true);
        if (r == -FS_EEXIST)
            r = 0;
    }
    if (r == 0) {
        r = fa_fs_unlink(0, file_new);  /* a pins.new left by a save cut short */
        if (r == -FS_ENOENT)
            r = 0;
    }
    if (r == 0)
        r = fa_create(file_new, false);
    if (r == 0 && len) {
        uint32_t tries = 0;
        do {
            struct vfs *v = vfs_root();
            struct vnode *n = 0;
            int64_t put = 0;
            fd_vfs_acquire();
            r = fa_lookup_locked(file_new, &n);
            if (r == 0)
                put = vfs_write(v, n, 0, fa_m->chunk, len);
            fd_vfs_release();
            if (r == 0 && put != (int64_t)len)
                r = put < 0 ? (int)put : -FS_EIO;
        } while (ext2_disk_retry(&r, &tries));
    }
    if (r == 0)
        r = fa_rename(file_new, file);
    if (r < 0) {
        klogf("%s: the pins file not saved (%s): %s: the pins kept until the power-off\n", who, why,
              fa_reason(r, rb, sizeof(rb)));
        return r;
    }
    klogf("%s: the pins file saved (%s): %u pins, %u bytes\n", who, why, pp->n, len);
    return 0;
}

/* The pins not saved (error r): said once a boot (the owner's decision,
 * 2026-12-07), in Files' status line or the desktop's dialog (desk), and
 * logged; after that only the save's own log line. */
static void fa_pins_unsaved_who(int r, bool desk, const char *who);

static void fa_pins_unsaved_say(int r, bool desk)
{
    fa_pins_unsaved_who(r, desk, "M panel");
}

/* 1.5 stage 15f: the M panel's and the taskbar's (who) pins share the once-a-boot message. */
static void fa_pins_unsaved_who(int r, bool desk, const char *who)
{
    char rb[24], msg[160];
    if (fa_m->pins_said) {
        klogf("%s: the pins not saved again: the message was shown once already\n", who);
        return;
    }
    fa_m->pins_said = true;
    ksnprintf(msg, sizeof(msg), "Pins can't be saved because %s. They'll last until you turn Madire off.",
              fa_reason(r, rb, sizeof(rb)));
    klogf("%s: said once this boot: %s\n", who, msg);
    if (desk)
        fa_dlg_message(msg);
    else
        fa_status(msg, true);
}

/* Pin i's icon: a home folder's emblem (the six folders directly in
 * /home/user), a folder, a link, a text file or a file. */
static int fa_path_icon(const char *p, uint32_t len, enum files_kind k);

static int fa_pin_icon(uint32_t i)
{
    uint32_t len = 0;
    const char *p = pins_path(&fa_m->pins, i, &len);
    return fa_path_icon(p, len, (enum files_kind)fa_m->pin_kind[i]);
}

/* 1.5 stage 15f: a pinned path's icon (its kind k), the M panel's and the taskbar's. */
static int fa_path_icon(const char *p, uint32_t len, enum files_kind k)
{
    static const int fa_pin_home_icons[7] = {
        UI_ICON_HOME, UI_ICON_DESKTOP, UI_ICON_DOCUMENTS, UI_ICON_DOWNLOADS, UI_ICON_PICTURES, UI_ICON_MUSIC,
        UI_ICON_VIDEOS,
    };
    uint32_t nl = 0;
    const char *name = pins_name(p, len, &nl);
    if (k == FILES_K_DIR) {
        if (name >= p && (size_t)(name - p) == sizeof(PINS_HOME) - 1u)   /* directly in /home/user */
            for (int h = 1; h < 7; h++)
                if (fa_same(name, ui_files_place_names[h]))
                    return fa_pin_home_icons[h];
        return UI_ICON_FOLDER;
    }
    if (k == FILES_K_LINK)
        return UI_ICON_LINK;
    if (k == FILES_K_FILE && fa_same(files_type_text(FILES_K_FILE, name, nl), "Text file"))
        return UI_ICON_TEXTFILE;
    return UI_ICON_FILE;
}

const struct ui_menu_tile *files_app_panel_tiles(void)
{
    return fa_m ? fa_m->tiles : 0;
}

uint32_t files_app_panel_count(void)
{
    if (!fa_m)
        return UI_MENU_APPS;
    uint32_t dropped = 0;
    for (uint32_t i = 0; i < fa_m->pins.n;) {
        uint64_t size = 0;
        const char *p = pins_path(&fa_m->pins, i, 0);
        enum files_kind k = fa_pin_stat(p, &size);
        if (k == FILES_K_NONE) {
            klogf("M panel: a pin's item is gone: '%s' dropped\n", p);
            pins_remove(&fa_m->pins, i);
            dropped++;
            continue;
        }
        fa_m->pin_kind[i] = (uint8_t)k;
        i++;
    }
    if (dropped)
        fa_pins_save("pins whose item is gone dropped");
    for (int k = 0; k < UI_MENU_APPS; k++)
        fa_m->tiles[k] = ui_menu_app_tile(k);
    for (uint32_t i = 0; i < fa_m->pins.n; i++) {
        uint32_t len = 0, nl = 0;
        const char *p = pins_path(&fa_m->pins, i, &len);
        fa_m->tiles[UI_MENU_APPS + i].label = pins_name(p, len, &nl);     /* the name ends the path */
        fa_m->tiles[UI_MENU_APPS + i].icon = fa_pin_icon(i);
        fa_m->tiles[UI_MENU_APPS + i].tile = 0;      /* 1.6a R4-3: a pin's tile is slate */
    }
    fa_pins_log();
    return UI_MENU_APPS + fa_m->pins.n;
}

/* The next selected item's name from *j on (Files' or the desktop's), or
 * null. */
static const char *fa_pin_next(bool desk, uint32_t *j)
{
    if (desk) {
        struct files_folder *f = fa_dfolder();
        for (; *j < f->n && *j + 1u < fa_di.n; (*j)++)
            if (fa_di.sel[*j + 1u])
                return files_entry_name(f, (*j)++);
        return 0;
    }
    for (; *j < fa_m->folder.n && *j < fa_m->list.n; (*j)++)
        if (fa_m->items[*j].selected)
            return files_entry_name(&fa_m->folder, (*j)++);
    return 0;
}

/* Item `name` in dir, its path in pin_path: 0 it cannot be pinned, 1 it
 * can, 2 it is pinned. */
static int fa_pin_item(const char *dir, const char *name)
{
    if (!fa_join(fa_m->pin_path, dir, name))
        return 0;
    uint32_t l = fa_len(fa_m->pin_path);
    if (pins_check(fa_m->pin_path, l) != PINS_OK)
        return 0;
    return pins_find(&fa_m->pins, fa_m->pin_path, l) >= 0 ? 2 : 1;
}

static void fa_pin_bits(bool desk, uint16_t *greyed, uint16_t *alt)
{
    uint32_t n = 0, can = 0, pinned = 0, j = 0;
    const char *name;
    if (fa_m && (!desk || fa_d)) {
        const char *dir = desk ? FA_DESKTOP : fa_m->path;
        while ((name = fa_pin_next(desk, &j)) != 0) {
            int s = fa_pin_item(dir, name);
            n++;
            can += s > 0;
            pinned += s == 2;
        }
    }
    if (n == 0 || can != n)
        *greyed = (uint16_t)(*greyed | (1u << 8));
    else if (pinned == n)
        *alt = (uint16_t)(*alt | (1u << 8));
}

/* Pin to M panel (or Unpin from M panel) on every selected item. */
static void fa_pin_do(bool unpin, bool desk)
{
    uint32_t n = 0, done = 0, j = 0;
    enum pins_result bad = PINS_OK;
    const char *name;
    if (!fa_m || (desk && !fa_d))
        return;
    const char *dir = desk ? FA_DESKTOP : fa_m->path;
    while ((name = fa_pin_next(desk, &j)) != 0) {
        int s = fa_pin_item(dir, name);
        uint32_t l = fa_len(fa_m->pin_path);
        n++;
        if (unpin) {
            int32_t i = s == 2 ? pins_find(&fa_m->pins, fa_m->pin_path, l) : -1;
            if (i >= 0 && pins_remove(&fa_m->pins, (uint32_t)i))
                done++;
        } else if (s == 1) {
            enum pins_result r = pins_add(&fa_m->pins, fa_m->pin_path, l);
            if (r == PINS_OK)
                done++;
            else if (bad == PINS_OK)
                bad = r;
        } else if (s == 0 && bad == PINS_OK) {
            bad = PINS_E_PLACE;
        }
    }
    klogf("M panel: %s: %u of %u items %s (%s), %u pins now\n", unpin ? "Unpin from M panel" : "Pin to M panel",
          done, n, unpin ? "unpinned" : "pinned", desk ? "the desktop" : "Files", fa_m->pins.n);
    const char *msg = 0;
    if (bad == PINS_E_MANY)
        msg = "The M panel is full (32 pins at most).";
    else if (bad == PINS_E_BIG)
        msg = "The M panel has no room for more pins (4 KiB of paths at most).";
    else if (bad != PINS_OK)
        msg = "Some items can't be pinned.";
    int sr = done ? fa_pins_save(unpin ? "unpinned" : "pinned") : 0;
    if (done)
        fa_pins_log();
    if (sr < 0 && !msg) {
        fa_pins_unsaved_say(sr, desk);  /* once a boot */
        return;
    }
    if (msg) {
        if (bad != PINS_OK)
            klogf("M panel: Pin to M panel: %s\n", pins_reason(bad));
        if (desk)
            fa_dlg_message(msg);
        else
            fa_status(msg, true);
    } else if (!desk && done) {
        fa_status(unpin ? "Unpinned from the M panel." : "Pinned to the M panel.", false);
    }
}

void files_app_panel_action(enum ui_menu_action a, int tile)
{
    if (a == UI_MENU_TPIN || a == UI_MENU_TUNPIN) {     /* 1.5 stage 15f: a tile's Pin to taskbar */
        const char *key = tile >= 0 && tile < UI_MENU_APPS ? ui_menu_app_tile(tile).label
                                                           : files_app_tile_key(tile);
        if (key)
            files_app_tpin_key(key, a == UI_MENU_TUNPIN);
        return;
    }
    int32_t i = (int32_t)tile - UI_MENU_APPS;
    if (!fa_m || i < 0 || (uint32_t)i >= fa_m->pins.n)
        return;
    uint32_t len = 0, nl = 0;
    const char *p = pins_path(&fa_m->pins, (uint32_t)i, &len);
    if (a == UI_MENU_F_COPY_PATH) {
        fa_copy_one_path(p);
        return;
    }
    if (a == UI_MENU_UNPIN) {
        klogf("M panel: '%s' unpinned (its tile's menu)\n", p);
        pins_remove(&fa_m->pins, (uint32_t)i);
        int sr = fa_pins_save("unpinned");
        fa_pins_log();
        if (sr < 0)
            fa_pins_unsaved_say(sr, true);      /* once a boot */
        return;
    }
    if (a != UI_MENU_M_TILE)
        return;
    uint64_t size = 0;
    enum files_kind k = fa_pin_stat(p, &size);
    if (k == FILES_K_NONE) {
        klogf("M panel: '%s' is gone: its pin dropped\n", p);
        pins_remove(&fa_m->pins, (uint32_t)i);
        fa_pins_save("a pin whose item is gone dropped");
        fa_pins_log();
        fa_dlg_message("This item is no longer there: its pin was removed.");
        return;
    }
    /* Its path out of the pins (a later change moves them), its name after. */
    if (!fa_copy(fa_m->scratch, sizeof(fa_m->scratch), p))
        return;
    const char *name = pins_name(fa_m->scratch, len, &nl);
    klogf("M panel: '%s' opened\n", fa_m->scratch);
    if (k == FILES_K_DIR)
        fa_files_show(FILES_VIEW_FOLDER, fa_m->scratch, 0, false);
    else if (k == FILES_K_FILE && fa_same(files_type_text(FILES_K_FILE, name, nl), "Text file"))
        fa_open_viewer(fa_m->scratch, name, size);
    else if (fa_loc_split(fa_m->scratch))  /* never run: its info panel in its folder */
        fa_files_show(FILES_VIEW_FOLDER, fa_loc_parent, fa_loc_name, true);
}

/* ---- 1.5 stage 15f (docs/plans/1.5.md, note (17)(e)): the taskbar's
 * pins (pins_core.h; files_app.h) ---- */

static const int fa_tpin_app_icons[PINS_APPS] = { UI_ICON_FOLDER, UI_ICON_CONSOLE, UI_ICON_ABOUT, UI_ICON_SETTINGS };
static const uint32_t fa_tpin_app_tiles[PINS_APPS] = { UI_TILE_FILES, UI_TILE_CONSOLE, UI_TILE_ABOUT,
                                                       UI_TILE_SETTINGS };     /* 1.6a R4-2c, S4c-2 */

/* For the tests (desktoplog): "files: tpins <n>", then "files: tpin <i>
 * <kind> <key>" each (A an app, D, F, L, E, N as the M panel's). */
static void fa_tpins_log(void)
{
    if (!fa_env.logging)
        return;
    kserialf("files: tpins %u\n", fa_m->tpins.n);
    for (uint32_t i = 0; i < fa_m->tpins.n; i++) {
        uint32_t k = fa_m->tpin_kind[i];
        char c = k == FA_TPIN_APP ? 'A' : k == FILES_K_DIR ? 'D' : k == FILES_K_FILE ? 'F' : k == FILES_K_LINK ? 'L'
                 : k == FILES_K_NONE ? 'N' : 'E';
        kserialf("files: tpin %u %c %s\n", i, c, pins_path(&fa_m->tpins, i, 0));
    }
}

static int fa_tpins_save(const char *why)
{
    return fa_pins_save_to(&fa_m->tpins, TPINS_FILE, TPINS_FILE_NEW, "Taskbar", why);
}

/* 1.6a D2: the pins' saves that waited for an action, once it has ended
 * and no dialog is open (files_app_poll). */
static void fa_pins_waited(void)
{
    if (!fa_d || fa_lay_busy() || fa_dlg != FA_DLG_NONE)
        return;
    for (uint32_t k = 0; k < 2u; k++) {
        const char *why = fa_d->pins_why[k];
        if (!why)
            continue;
        fa_d->pins_why[k] = 0;
        int r = k ? fa_tpins_save(why) : fa_pins_save(why);
        if (r < 0)
            fa_pins_unsaved_who(r, true, k ? "Taskbar" : "M panel");
    }
}

void files_app_taskbar_layout(void)
{
    if (!fa_m) {
        if (fa_env.taskbar)
            fa_env.taskbar(0, 0);
        return;
    }
    uint32_t dropped = 0;
    for (uint32_t i = 0; i < fa_m->tpins.n;) {
        uint32_t len = 0;
        uint64_t size = 0;
        const char *p = pins_path(&fa_m->tpins, i, &len);
        enum files_kind k = pins_app(p, len) >= 0 ? FILES_K_NONE : fa_pin_stat(p, &size);
        if (pins_app(p, len) < 0 && k == FILES_K_NONE) {
            klogf("Taskbar: a pin's item is gone: '%s' dropped\n", p);
            pins_remove(&fa_m->tpins, i);
            dropped++;
            continue;
        }
        fa_m->tpin_kind[i] = pins_app(p, len) >= 0 ? (uint8_t)FA_TPIN_APP : (uint8_t)k;
        i++;
    }
    if (dropped)
        fa_tpins_save("pins whose item is gone dropped");
    for (uint32_t i = 0; i < fa_m->tpins.n; i++) {
        uint32_t len = 0, nl = 0;
        const char *p = pins_path(&fa_m->tpins, i, &len);
        int app = pins_app(p, len);
        fa_m->task[i].key = p;
        fa_m->task[i].title = app >= 0 ? p : pins_name(p, len, &nl);
        fa_m->task[i].icon = app >= 0 ? fa_tpin_app_icons[app]
                                      : fa_path_icon(p, len, (enum files_kind)fa_m->tpin_kind[i]);
        fa_m->task[i].st = UI_BUTTON_NORMAL;
        fa_m->task[i].tile = app >= 0 ? fa_tpin_app_tiles[app] : 0;     /* 1.6a R4-2c */
    }
    fa_tpins_log();
    if (fa_env.taskbar)
        fa_env.taskbar(fa_m->tpins.n, fa_m->task);
}

/* After a change (done of them): saved, laid out, said. */
static void fa_tpins_changed(uint32_t done, bool unpin, bool desk, enum pins_result bad)
{
    const char *msg = 0;
    if (bad == PINS_E_MANY)
        msg = "The taskbar is full (9 pins at most).";
    else if (bad == PINS_E_BIG)
        msg = "The taskbar has no room for more pins (4 KiB of paths at most).";
    else if (bad != PINS_OK)
        msg = "Some items can't be pinned.";
    int sr = done ? fa_tpins_save(unpin ? "unpinned" : "pinned") : 0;
    if (done)
        files_app_taskbar_layout();
    if (sr < 0 && !msg) {
        fa_pins_unsaved_who(sr, desk, "Taskbar");      /* once a boot, as the M panel's */
        return;
    }
    if (msg) {
        klogf("Taskbar: Pin to taskbar: %s\n", pins_reason(bad));
        if (desk)
            fa_dlg_message(msg);
        else
            fa_status(msg, true);
    } else if (!desk && done) {
        fa_status(unpin ? "Unpinned from the taskbar." : "Pinned to the taskbar.", false);
    }
}

/* Item `name` in dir, its path in pin_path: 0 it cannot be pinned, 1 it
 * can, 2 it is pinned to the taskbar. */
static int fa_tpin_item(const char *dir, const char *name)
{
    if (!fa_join(fa_m->pin_path, dir, name))
        return 0;
    uint32_t l = fa_len(fa_m->pin_path);
    if (pins_check(fa_m->pin_path, l) != PINS_OK)
        return 0;
    return pins_find(&fa_m->tpins, fa_m->pin_path, l) >= 0 ? 2 : 1;
}

static void fa_tpin_bits(bool desk, uint16_t *greyed, uint16_t *alt)
{
    uint32_t n = 0, can = 0, pinned = 0, j = 0;
    const char *name;
    if (fa_m && (!desk || fa_d)) {
        const char *dir = desk ? FA_DESKTOP : fa_m->path;
        while ((name = fa_pin_next(desk, &j)) != 0) {
            int s = fa_tpin_item(dir, name);
            n++;
            can += s > 0;
            pinned += s == 2;
        }
    }
    if (n == 0 || can != n || (pinned != n && fa_m->tpins.n >= TPINS_MAX))
        *greyed = (uint16_t)(*greyed | (1u << 9));
    else if (pinned == n)
        *alt = (uint16_t)(*alt | (1u << 9));
}

/* Pin to taskbar (or Unpin from taskbar) on every selected item. */
static void fa_tpin_do(bool unpin, bool desk)
{
    uint32_t n = 0, done = 0, j = 0;
    enum pins_result bad = PINS_OK;
    const char *name;
    if (!fa_m || (desk && !fa_d))
        return;
    const char *dir = desk ? FA_DESKTOP : fa_m->path;
    while ((name = fa_pin_next(desk, &j)) != 0) {
        int s = fa_tpin_item(dir, name);
        uint32_t l = fa_len(fa_m->pin_path);
        n++;
        if (unpin) {
            int32_t i = s == 2 ? pins_find(&fa_m->tpins, fa_m->pin_path, l) : -1;
            if (i >= 0 && pins_remove(&fa_m->tpins, (uint32_t)i))
                done++;
        } else if (s == 1) {
            enum pins_result r = pins_add(&fa_m->tpins, fa_m->pin_path, l);
            if (r == PINS_OK)
                done++;
            else if (bad == PINS_OK)
                bad = r;
        } else if (s == 0 && bad == PINS_OK) {
            bad = PINS_E_PLACE;
        }
    }
    klogf("Taskbar: %s: %u of %u items %s (%s), %u pins now\n", unpin ? "Unpin from taskbar" : "Pin to taskbar",
          done, n, unpin ? "unpinned" : "pinned", desk ? "the desktop" : "Files", fa_m->tpins.n);
    fa_tpins_changed(done, unpin, desk, bad);
}

void files_app_tpin_key(const char *key, bool unpin)
{
    if (!fa_m || !key || !fa_copy(fa_m->pin_path, sizeof(fa_m->pin_path), key))
        return;
    uint32_t l = fa_len(fa_m->pin_path);
    int32_t i = pins_find(&fa_m->tpins, fa_m->pin_path, l);
    uint32_t done = 0;
    enum pins_result bad = PINS_OK;
    if (unpin) {
        if (i >= 0 && pins_remove(&fa_m->tpins, (uint32_t)i))
            done++;
    } else if (i < 0) {
        /* 1.6a D2: Files and Console have fixed tiles (1.6a R4-2c): never
         * pinned (their names alone; a file so named is a path). */
        int app = pins_app(fa_m->pin_path, l);
        bad = app == 0 || app == 1 ? PINS_E_PLACE : pins_add(&fa_m->tpins, fa_m->pin_path, l);
        if (bad == PINS_OK)
            done++;
    }
    klogf("Taskbar: '%s' %s (a menu), %u pins now\n", fa_m->pin_path,
          done ? (unpin ? "unpinned" : "pinned") : (unpin ? "not unpinned" : "not pinned"), fa_m->tpins.n);
    fa_tpins_changed(done, unpin, true, bad);
}

const char *files_app_tile_key(int tile)
{
    int32_t i = (int32_t)tile - UI_MENU_APPS;
    if (!fa_m || i < 0 || (uint32_t)i >= fa_m->pins.n)
        return 0;
    return pins_path(&fa_m->pins, (uint32_t)i, 0);
}

void files_app_tpin_remove(int i)
{
    if (!fa_m || i < 0 || (uint32_t)i >= fa_m->tpins.n)
        return;
    klogf("Taskbar: '%s' unpinned (its button's menu)\n", pins_path(&fa_m->tpins, (uint32_t)i, 0));
    pins_remove(&fa_m->tpins, (uint32_t)i);
    fa_tpins_changed(1, true, true, PINS_OK);
}

int files_app_tpin_open(int i)
{
    if (!fa_m || i < 0 || (uint32_t)i >= fa_m->tpins.n)
        return -1;
    uint32_t len = 0, nl = 0;
    const char *p = pins_path(&fa_m->tpins, (uint32_t)i, &len);
    int app = pins_app(p, len);
    if (app >= 0) {
        klogf("Taskbar: '%s' opened\n", p);
        return app;
    }
    uint64_t size = 0;
    enum files_kind k = fa_pin_stat(p, &size);
    if (k == FILES_K_NONE) {
        klogf("Taskbar: '%s' is gone: its pin dropped\n", p);
        pins_remove(&fa_m->tpins, (uint32_t)i);
        fa_tpins_save("a pin whose item is gone dropped");
        files_app_taskbar_layout();
        fa_dlg_message("This item is no longer there: its pin was removed.");
        return -1;
    }
    /* Its path out of the pins (a later change moves them), its name after. */
    if (!fa_copy(fa_m->scratch, sizeof(fa_m->scratch), p))
        return -1;
    const char *name = pins_name(fa_m->scratch, len, &nl);
    klogf("Taskbar: '%s' opened\n", fa_m->scratch);
    if (k == FILES_K_DIR)
        fa_files_show(FILES_VIEW_FOLDER, fa_m->scratch, 0, false);
    else if (k == FILES_K_FILE && fa_same(files_type_text(FILES_K_FILE, name, nl), "Text file"))
        fa_open_viewer(fa_m->scratch, name, size);
    else if (fa_loc_split(fa_m->scratch))  /* never run: its info panel in its folder */
        fa_files_show(FILES_VIEW_FOLDER, fa_loc_parent, fa_loc_name, true);
    return -1;
}

/* ---- 1.6a S4c-2 (docs/plans/1.6.md, C4 and R-26): the saved settings
 * (settings_core.h; files_app.h) ---- */

static struct settings fa_set_file;     /* what the file holds (no file, or an ignored one: the defaults) */
static struct settings fa_set_want;     /* those of the save that waits */
static const char *fa_set_why;
static bool fa_set_wait, fa_set_said;
static bool fa_set_open;                /* it waits for another program to close the file (R1): logged */
static bool fa_set_unread;              /* the file could not be read at the start: kept while it is there */

static void fa_set_copy(struct settings *to, const struct settings *from)
{
    to->light = from->light;
    to->accent = from->accent;
    to->background = from->background;
    to->glass = from->glass;
}

/* The settings file at path read with a small buffer and parsed into *s:
 * *err 0, or the file's error (-FS_ENOENT or -FS_ENOTDIR: no file;
 * -FS_EINVAL: a folder or a link; -FS_EIO: not read whole too), the result
 * then unused. j (or 0): the bytes' checksum and number (V2). */
static enum settings_result fa_set_read(const char *path, struct settings *s, int *err, struct fa_judged *j)
{
    char buf[SETTINGS_FILE_MAX];
    uint64_t size = 0;
    uint32_t have = 0;
    int64_t got;
    do {
        got = fa_lay_get(path, have, (uint8_t *)buf + have, SETTINGS_FILE_MAX - have, &size);
        if (got > 0)
            have += (uint32_t)got;
    } while (got > 0 && have < SETTINGS_FILE_MAX && have < size);
    *err = got < 0 ? (int)got : have < SETTINGS_FILE_MAX && have != size ? -FS_EIO : 0;
    if (j) {
        j->sum = FA_SUM_START;
        j->n = have;
        for (uint32_t i = 0; i < have; i++)
            j->sum = FA_SUM(j->sum, (uint8_t)buf[i]);
    }
    return *err ? SETTINGS_OK : settings_parse(buf, have, size, s);
}

static const char *fa_set_reason(int r, enum settings_result sr, char *buf, uint32_t size)
{
    return r == -FS_EINVAL ? "not a regular file" : r < 0 ? fa_reason(r, buf, size) : settings_reason(sr);
}

static void fa_set_log(const char *what, const char *tail, const struct settings *s)
{
    klogf("settings: %s%s: %s, %s, %s, %s\n", what, tail, s->light ? "Light" : "Dark",
          settings_accent_names[s->accent], settings_background_names[s->background], settings_glass_names[s->glass]);
}

void files_app_settings_load(struct settings *s)
{
    char rb[24];
    int r = 0;
    settings_default(s);
    enum settings_result sr = fa_set_read(SETTINGS_FILE, s, &r, 0);
    if (r == -FS_ENOENT || r == -FS_ENOTDIR)
        klogf("settings: no settings file; the defaults used\n");
    else if (r < 0 || sr != SETTINGS_OK)
        klogf("settings: " SETTINGS_FILE " ignored (%s); the defaults used\n", fa_set_reason(r, sr, rb, sizeof(rb)));
    else
        fa_set_log("read from ", SETTINGS_FILE, s);
    fa_set_unread = r < 0 && r != -FS_ENOENT && r != -FS_ENOTDIR;
    fa_set_wait = fa_set_said = fa_set_open = false;
    fa_set_copy(&fa_set_file, s);
}

/* s written as SETTINGS_FILE_NEW, read back with the reader the start uses
 * and renamed over SETTINGS_FILE, so that a power cut leaves the old file
 * or the new one: 0, or the error, the old file as it was. F2: only over
 * the file judged (was), else -FS_EBUSY (fa_replace); R1: FA_HELD while a
 * program has it open. */
static int fa_set_write(const struct settings *s, const struct fa_judged *was)
{
    char buf[SETTINGS_FILE_MAX];
    struct settings back;
    struct undo_ident now;
    struct fa_judged mine = { .sum = FA_SUM_START };
    uint32_t n = settings_format(s, buf, sizeof(buf));
    int r = n ? fa_create(DESK_LAYOUT_DIR1, true) : -FS_EINVAL, rr = 0;
    if (r == -FS_EEXIST)
        r = 0;
    if (r == 0) {
        r = fa_create(DESK_LAYOUT_DIR2, true);
        if (r == -FS_EEXIST)
            r = 0;
    }
    if (r == 0)
        r = fa_new_clear(SETTINGS_FILE_NEW);           /* left by a save cut short: never read */
    if (r == 0)
        r = fa_new_make(SETTINGS_FILE_NEW, &mine.id);
    if (r < 0)
        return r;
    r = fa_lay_put(SETTINGS_FILE_NEW, &mine, 0, (const uint8_t *)buf, n);
    if (r == 0 && (fa_set_read(SETTINGS_FILE_NEW, &back, &rr, 0) != SETTINGS_OK || rr != 0 || !settings_same(&back, s)))
        r = rr < 0 ? rr : -FS_EIO;
    if (r == 0)
        r = fa_replace(SETTINGS_FILE_NEW, &mine, SETTINGS_FILE, SETTINGS_FILE, was, &now);
    if (r < 0)
        fa_new_drop(SETTINGS_FILE_NEW, &mine.id);
    return r;
}

/* Why the file there now is never written over, or null; *at: that file as
 * it was judged (kind FILES_K_NONE: none), for fa_set_write. */
static const char *fa_set_kept(struct fa_judged *at)
{
    struct settings now;
    int r = 0;
    fa_fs_ident(0, SETTINGS_FILE, &at->id);
    enum settings_result sr = fa_set_read(SETTINGS_FILE, &now, &r, at);
    if (r == -FS_ENOENT || r == -FS_ENOTDIR) {
        at->id.kind = FILES_K_NONE;
        fa_set_unread = false;          /* moved away: the next file is ours */
        return 0;
    }
    if (fa_is_left(1, &at->id))
        return "a half-made copy is there";     /* V1: Files' own, not removed */
    if (r == -FS_EINVAL)
        return "its settings file is not a regular file";
    if (r < 0 || fa_set_unread)
        return "the settings file can't be read";
    return settings_may_save(sr) ? 0 : "a later version's file is there";
}

void files_app_settings_save(const struct settings *s, const char *why)
{
    char rb[24], msg[160];
    bool waited = fa_set_wait, open = fa_set_open;
    fa_set_wait = fa_set_open = false;
    if (settings_same(s, &fa_set_file))
        return;
    if (!ext2_disk_mounted()) {
        klogf("settings: not saved (%s): Live mode: kept until the power-off\n", why);
        return;
    }
    /* as the icon places' save: made when the action ends, or by the flush (F3) */
    if (!fa_flushing && (fa_lay_busy() || fa_dlg != FA_DLG_NONE)) {
        if (!waited) {
            fa_set_why = why;
            klogf("settings: the save waits for the action to end (%s)\n", why);
        }
        fa_set_copy(&fa_set_want, s);
        fa_set_wait = true;
        return;
    }
    /* F2: a file another program puts there while this one is written is
     * judged in its turn (C4's rules), three times at most. R1 (data
     * safety): one a program has open is never judged nor replaced (it may
     * be half written): the settings stay in memory and the save waits for
     * it to be closed (logged once); in the last saves before the
     * power-off it is skipped, the file as it is. V6: nor is anything
     * begun while a program has a save's settings.new open. */
    const char *kept = 0;
    int r = fa_is_open(SETTINGS_FILE) || fa_is_open(SETTINGS_FILE_NEW) ? FA_HELD : -FS_EBUSY;
    for (uint32_t n = 0; r == -FS_EBUSY && n < 3u; n++) {
        struct fa_judged at;
        kept = fa_set_kept(&at);
        r = kept ? 0 : fa_set_write(s, &at);
    }
    if ((kept || r < 0) && fa_is_open(SETTINGS_FILE))
        r = FA_HELD;
    if (r == FA_HELD && !fa_flushing) {
        if (!open)
            klogf("settings: the save waits for another program to close the file (%s)\n", why);
        if (!waited)
            fa_set_why = why;
        fa_set_copy(&fa_set_want, s);
        fa_set_wait = fa_set_open = true;
        return;
    }
    if (r == FA_HELD)
        kept = "another program has the file open";
    if (!kept && r == 0) {
        fa_set_copy(&fa_set_file, s);
        fa_set_log("saved: ", why, s);
        return;
    }
    if (!kept)
        kept = fa_home_reason(r, rb, sizeof(rb));
    klogf("settings: not saved (%s): %s: kept until the power-off\n", why, kept);
    if (fa_set_said || fa_flushing)
        return;
    fa_set_said = true;
    ksnprintf(msg, sizeof(msg), "Settings can't be saved because %s. They'll last until you turn Madire off.", kept);
    fa_dlg_message(msg);
}

static void fa_set_waited(void)
{
    if (fa_set_wait && !fa_lay_busy() && fa_dlg == FA_DLG_NONE)
        files_app_settings_save(&fa_set_want, fa_set_why);
}

/* F3: the settings' and the icon places' saves that wait, made at once,
 * until the timer tick deadline. */
static void fa_flush_saves(uint64_t deadline)
{
    bool set = fa_set_wait, lay = fa_d && fa_d->lay_wait;
    if (!set && !lay)
        return;
    klogf("Files: the saves that wait are made now: %s%s%s\n", set ? "settings" : "", set && lay ? ", " : "",
          lay ? "icon places" : "");
    fa_end_at = deadline ? deadline : 1u;
    fa_flushing = true;
    if (set)
        files_app_settings_save(&fa_set_want, fa_set_why);
    if (lay)
        (void)fa_lay_save(fa_d->lay_why);
    fa_flushing = false;
    fa_end_at = 0;
}

void files_app_end(const char *why)
{
    bool work = (fa_m && fa_job != FA_JOB_NONE) || fa_set_wait || (fa_d && fa_d->lay_wait);
    uint64_t t0 = timer_ticks();
    fa_end_at = t0 + FILES_APP_STOP_TICKS;
    fa_end_why = why;
    files_app_stop(why);
    fa_end_at = 0;
    uint64_t t1 = timer_ticks();
    fa_flush_saves(t1 + FILES_APP_FLUSH_TICKS);
    if (work)                           /* what part 11 holds against the two limits */
        klogf("Files: before %s: the action stopped in %llu ms, the saves that wait took %llu ms\n", why,
              (ull)((t1 - t0) * 1000u / TIMER_HZ), (ull)((timer_ticks() - t1) * 1000u / TIMER_HZ));
}

void files_app_settings_next(struct settings *s)
{
    fa_set_copy(s, fa_set_wait ? &fa_set_want : &fa_set_file);
}

void files_app_view_do(enum ui_menu_action a)
{
    if (!fa_d || a < UI_MENU_D_LARGE || a > UI_MENU_D_SHOW)
        return;
    fa_view_do(a);
    fa_desk_changed();                  /* as the menu's rows: the icons painted again, the state logged */
}
