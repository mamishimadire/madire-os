#ifndef MADIRE_FILES_UNDO_CORE_H
#define MADIRE_FILES_UNDO_CORE_H

/*
 * Undo and redo of Files' and the desktop's actions, the pure part (1.6
 * stage 3; docs/plans/1.6.md C3 and its approved corrections P11-P13, the
 * S3 pre-code report as the owner approved it on 13 Dec 2026). PURE: no
 * file access, allocation, printing, .data or .bss. Every buffer is the
 * caller's: files_app.c keeps one history (struct undo_hist) and its arena
 * in its own area (VM_UNDO_BASE, 16 pages, mapped and zeroed once when the
 * desktop starts); the host unit suite (tests/unit/test_undo_core.c) gives
 * its own.
 *
 * ONE history for Files and the desktop (Q9). Recorded: a move (a cut and
 * paste, a drag or a drop that moves, across filesystems too), a rename,
 * a new folder or file, Move to Trash. Not recorded: copies, Restore,
 * Empty Trash, Delete permanently, anything typed in the Console.
 *
 * A record: its action, the source folder S and the destination folder D
 * (both paths, each with its identity when the action ended), then per
 * item its name before (in S) and after (in D; the Trash's slot name for
 * Move to Trash; empty before for a new item; S = D for a rename and a new
 * item) and its identity where it is now: for a record in the undo list
 * the item at D/<after>, in the redo list the item at S/<before>.
 *
 * The identity (struct undo_ident) is the kind, the filesystem's number,
 * the node's number and, on ext2, the inode's generation (ext2 gives a
 * removed inode's number to a new file; the RAM filesystem never reuses
 * one), so "the same item" survives a rename by name but not rm + touch.
 * Size and modification time are compared only where a rule says so
 * (undo_same_exact: an item copied back across filesystems must not change
 * while it is copied).
 *
 * The arena: records one after the other in age order (oldest first),
 * each 8-byte aligned, an index of their offsets; the undo list is the
 * records tagged UNDO_L_UNDO (the newest on top), the redo list those
 * tagged UNDO_L_REDO. A record is built at the arena's end (undo_begin,
 * undo_add, undo_commit). When the next part does not fit, the oldest
 * record (either list) is dropped and the arena moved down (*dropped
 * counts them, the last one's action and items kept for the log line);
 * a record larger than the whole arena is not recorded at all (Q2: the
 * action is still done, its message says so; the redo list is still
 * cleared). At most UNDO_UNDO_MAX records in the undo list: the oldest
 * dropped. A recorded action with at least one item clears the redo list;
 * an action with no item records nothing and clears nothing.
 *
 * Undo and redo of the top record (undo_top): the caller looks at each
 * item, decides with undo_check (every skip rule here, pure), acts, and
 * marks it (undo_mark: done with its new identity, or skipped). Then
 * undo_finish: the items done go to a new record on the other list
 * (newest), holding only them; the items not reached (a stopped undo, Q3)
 * stay in the record, which keeps its place; the items skipped are
 * dropped; a record left with no item is removed. If the new record does
 * not fit even after dropping older records, it is not kept (nothing on
 * the other list; the files are already where the undo put them).
 */

#include <stdbool.h>
#include <stdint.h>

#define UNDO_UNDO_MAX     32u       /* records in the undo list */
#define UNDO_SLOTS        64u       /* records in both lists */
#define UNDO_NAME_MAX     255u
#define UNDO_PATH_MAX     4096u

/* 1.6a D1: UNDO_A_PLACE, desktop icons moved to other places (no file
 * touched): src and dst the Desktop folder, each item's name before (the
 * Trash: "/trash") and as `after` UNDO_PLACE_BYTES bytes, its place before
 * and after (x, y, x, y in dp, 16 bits each, low byte first); files_app.c
 * undoes and redoes it at once, never through undo_check. */
enum undo_action { UNDO_A_NONE, UNDO_A_MOVE, UNDO_A_RENAME, UNDO_A_NEW_FOLDER, UNDO_A_NEW_FILE, UNDO_A_TRASH,
                   UNDO_A_PLACE };
#define UNDO_PLACE_BYTES 8u
enum undo_list { UNDO_L_UNDO, UNDO_L_REDO };

/* files_core.h's enum files_kind values: 0 none (gone), 1 folder, 2 file,
 * 3 link, 4 error. */
struct undo_ident {
    uint64_t ino;
    uint64_t size;
    int64_t mtime;
    uint32_t gen;                   /* ext2's inode generation; 0 on the RAM filesystem */
    uint16_t fs_id;
    uint8_t kind;
    uint8_t pad;
};

/* A record's header in the arena; its paths and items follow it. */
struct undo_rec {
    uint32_t bytes;                 /* the whole record, a multiple of 8 */
    uint8_t action;                 /* enum undo_action */
    uint8_t list;                   /* enum undo_list */
    uint16_t n;                     /* items */
    uint16_t src_len, dst_len;
    uint32_t pad;
    struct undo_ident src_id, dst_id;
};

enum undo_state { UNDO_S_NONE, UNDO_S_DONE, UNDO_S_SKIPPED };

/* An item; its name before (before_len bytes) and after (after_len bytes)
 * follow it, then padding to 8. */
struct undo_item {
    struct undo_ident id;
    uint16_t before_len, after_len;
    uint8_t state;                  /* enum undo_state, during an undo or a redo */
    uint8_t pad[3];
};

struct undo_hist {
    uint8_t *arena;
    uint32_t size, used;            /* the arena's bytes; those its records take */
    uint32_t off[UNDO_SLOTS];       /* each record's offset, oldest first */
    uint32_t n;
    /* The record being built (undo_begin ... undo_commit). */
    bool building, too_large;
    uint32_t b_off, b_items;        /* its offset (at the end, past every record); its items */
    uint32_t b_bytes;               /* the bytes the whole record would need (counted on when too large) */
};

/* What a call dropped to make room (or the undo list's limit): how many
 * records, and the last one's action and items (the log line L4). */
struct undo_dropped {
    uint32_t count;
    uint8_t action;
    uint16_t n;
};

enum undo_commit {
    UNDO_C_RECORDED,                /* in the undo list, the redo list cleared */
    UNDO_C_EMPTY,                   /* no item: nothing recorded, nothing cleared */
    UNDO_C_TOO_LARGE                /* not recorded (Q2), the redo list cleared */
};

/* The verdict on one item (undo_check). */
enum undo_skip {
    UNDO_GO,
    UNDO_SKIP_CHANGED,              /* the item there is another one (replaced, or changed while copied back) */
    UNDO_SKIP_GONE,                 /* nothing at its recorded place */
    UNDO_SKIP_TAKEN,                /* the name to put it back under is taken */
    UNDO_SKIP_FOLDER_GONE,          /* the folder to put it back into is gone, renamed or replaced */
    UNDO_SKIP_NOT_EMPTY,            /* a new item that is no longer empty */
    UNDO_SKIP_NOT_IN_TRASH,         /* a trashed item no longer in the Trash (or its info file says otherwise) */
    UNDO_SKIP_PROTECTED,            /* a protected folder (files_core.h's rule) */
    UNDO_SKIP_CHANGED_DURING        /* changed while it was copied back (cross-filesystem) */
};

/* What the caller saw, for one item (undo_check). */
struct undo_seen {
    struct undo_ident item;         /* at the item's place now (kind 0: nothing there) */
    struct undo_ident folder;       /* the folder it goes into (kind 0: gone) */
    bool taken;                     /* the name it goes back under is taken there */
    bool protected_item;            /* the item, or where it goes, is a protected folder */
    uint32_t entries;               /* a new folder's entries (undo of New Folder) */
    bool trash_info_ok;             /* Move to Trash's undo: the info file read and its Path= the original */
};

void undo_init(struct undo_hist *h, uint8_t *arena, uint32_t size);

/* The same item: kind, filesystem, node and generation (kind 0, gone,
 * matches nothing). undo_same_exact: also its size and modification time. */
bool undo_same(const struct undo_ident *a, const struct undo_ident *b);
bool undo_same_exact(const struct undo_ident *a, const struct undo_ident *b);

/* A new record of action a, from folder src to folder dst (each 1 to
 * UNDO_PATH_MAX bytes) with their identities. A record being built is
 * thrown away first. */
void undo_begin(struct undo_hist *h, enum undo_action a, const char *src, uint32_t src_len,
                const struct undo_ident *src_id, const char *dst, uint32_t dst_len, const struct undo_ident *dst_id,
                struct undo_dropped *dropped);
/* One item of the record being built: false (nothing else done) if no
 * record is being built or a name is longer than UNDO_NAME_MAX bytes;
 * a record that has grown past the arena is marked too large and its
 * bytes counted on. */
bool undo_add(struct undo_hist *h, const char *before, uint32_t before_len, const char *after, uint32_t after_len,
              const struct undo_ident *id, struct undo_dropped *dropped);
/* The record built ends: the result above; *cleared: the redo records
 * removed (L7); *bytes: the record's bytes (or those it would have needed). */
enum undo_commit undo_commit(struct undo_hist *h, uint32_t *cleared, uint32_t *bytes, struct undo_dropped *dropped);
/* The record being built thrown away (nothing recorded, nothing cleared). */
void undo_abandon(struct undo_hist *h);
/* 1.6a S3b: the record being built: its source folder (*len bytes, not
 * NUL-terminated), or null (none is being built, or it is too large to be
 * kept, so its paths are not in the arena). */
const char *undo_building_src(const struct undo_hist *h, uint32_t *len);

/* The records in list l. */
uint32_t undo_count(const struct undo_hist *h, enum undo_list l);
/* List l's newest record (its index), or -1. */
int32_t undo_top(const struct undo_hist *h, enum undo_list l);
/* The record at index k (0 .. n - 1), or null. */
struct undo_rec *undo_rec_at(const struct undo_hist *h, int32_t k);
const char *undo_rec_src(const struct undo_rec *r);
const char *undo_rec_dst(const struct undo_rec *r);
/* Item i (0 .. n - 1), or null; its names (not NUL-terminated). */
struct undo_item *undo_item_at(const struct undo_rec *r, uint32_t i);
const char *undo_item_before(const struct undo_item *it);
const char *undo_item_after(const struct undo_item *it);

/* Every item of record k unmarked (UNDO_S_NONE), before an undo or redo. */
void undo_unmark(struct undo_hist *h, int32_t k);
/* Item i of record k done (its identity now id: where the undo or redo
 * left it) or skipped (id null). */
void undo_mark(struct undo_hist *h, int32_t k, uint32_t i, bool done, const struct undo_ident *id);
/* Record k (list l) after its undo (l UNDO_L_UNDO) or redo: the items
 * done to a new record in the other list, the items not reached kept in
 * k, the skipped dropped (the rules above). The counts: *done, *skipped,
 * *left; *kept: the new record kept (false if there was no room, or no
 * item was done). */
void undo_finish(struct undo_hist *h, int32_t k, uint32_t *done, uint32_t *skipped, uint32_t *left, bool *kept,
                 struct undo_dropped *dropped);

/*
 * The skip rules, for item it of a record of action a, undone (redo
 * false) or redone (redo true), with the folder it goes into recorded as
 * want_folder and what the caller saw in s; checked in this order:
 *   1. the item (or where it goes) is a protected folder: PROTECTED;
 *   2. nothing at its place: GONE (a redo of New Folder or New File:
 *      the item is made again, so nothing must be there: TAKEN if
 *      something is);
 *   3. another item at its place (undo_same false): CHANGED (Move to
 *      Trash's undo: NOT_IN_TRASH, the Trash's slot holds another item);
 *   4. the folder it goes into gone or another folder (undo_same false
 *      against want_folder, or not a folder): FOLDER_GONE;
 *   5. Move to Trash's undo with its info file unread or another Path=:
 *      NOT_IN_TRASH;
 *   6. a new item's undo: a folder with entries or a file with bytes:
 *      NOT_EMPTY (a rename or a move never asks);
 *   7. the name it goes under taken: TAKEN;
 *   8. GO.
 * For a redo of New Folder or New File, s->item is what is at its name
 * now (it must be nothing: TAKEN otherwise) and rules 3, 5 and 6 do not
 * apply.
 */
enum undo_skip undo_check(enum undo_action a, bool redo, const struct undo_item *it,
                          const struct undo_ident *want_folder, const struct undo_seen *s);

/* "Move", "Rename", "New Folder", "New File", "Move to Trash", and "Move"
 * for UNDO_A_PLACE (1.6a D1) ("" for none). */
const char *undo_action_name(enum undo_action a);
/* A skip's reason for the log (L3): "changed or replaced since", "removed
 * since", "its place is taken", "its folder is gone", "not empty", "no
 * longer in the Trash", "protected", "changed during the undo" (null for GO). */
const char *undo_skip_text(enum undo_skip s);

/* The menu row's label: "Undo <action>" or "Redo <action>" into out (size
 * bytes, NUL-terminated); its length. */
uint32_t undo_row_label(enum undo_action a, bool redo, char *out, uint32_t size);

/*
 * The partial message's names line (decision 13): "Left as they are
 * (changed or removed since): '<a>', '<b>' and <N> more." for k items,
 * with as many of the first `given` names (names[i], len[i] bytes, shown
 * as given; given may be less than k) as fit in size - 1 bytes, then
 * " and <N> more" for the rest; with every name shown the last two joined
 * by " and "; with none fitting "<k> items.". Its length.
 */
uint32_t undo_names_line(const char *const *names, const uint32_t *len, uint32_t given, uint32_t k, char *out,
                         uint32_t size);

/*
 * The owner's must-fix (2026-12-14): the desktop's shorter names line,
 * "Left as they are: '<a>', '<b>' and <N> more." with exactly the first
 * `shown` of the k names (shown at most k; 0: "Left as they are: <k>
 * items."); the desktop tries fewer until its dialog holds the message.
 * False (out cut) when it does not fit in size - 1 bytes.
 */
bool undo_names_brief(const char *const *names, const uint32_t *len, uint32_t k, uint32_t shown, char *out,
                      uint32_t size);

#endif
