/* Undo and redo's pure core (1.6 stage 3; kernel/files/undo_core.h):
 * records built in an arena of the test's own, the oldest dropped for room
 * and past the undo list's limit, a record larger than the arena not
 * recorded (Q2), a new action clearing the redo list, an undo's items done
 * going to the redo list and its items not reached staying (Q3), and every
 * skip rule of undo_check, with the identity that tells a reused ext2 inode
 * number from the same item (its generation). */
#include <stdint.h>
#include <string.h>
#include "kernel/files/undo_core.c"
#include "tests/unit/unit.h"

static uint8_t uc_arena[65536] __attribute__((aligned(8)));
static struct undo_hist uc_h;

static struct undo_ident uc_id(uint8_t kind, uint16_t fs, uint64_t ino, uint32_t gen)
{
    struct undo_ident d;
    memset(&d, 0, sizeof(d));
    d.kind = kind;
    d.fs_id = fs;
    d.ino = ino;
    d.gen = gen;
    return d;
}

/* A recorded action of kind a from /S to /D with items named in names. */
static enum undo_commit uc_record(enum undo_action a, uint32_t n, const char *before_base, uint64_t ino0,
                                  uint32_t *cleared)
{
    struct undo_ident s = uc_id(1, 0, 10, 0), d = uc_id(1, 0, 11, 0);
    struct undo_dropped dr = { 0, 0, 0 };
    uint32_t bytes = 0;
    undo_begin(&uc_h, a, "/S", 2, &s, "/D", 2, &d, &dr);
    for (uint32_t i = 0; i < n; i++) {
        char nm[32];
        int l = snprintf(nm, sizeof(nm), "%s%u", before_base, i);
        struct undo_ident id = uc_id(2, 0, ino0 + i, 0);
        CHECK(undo_add(&uc_h, nm, (uint32_t)l, nm, (uint32_t)l, &id, &dr));
    }
    return undo_commit(&uc_h, cleared, &bytes, &dr);
}

static void test_record_and_top(void)
{
    uint32_t cleared = 9;
    undo_init(&uc_h, uc_arena, sizeof(uc_arena));
    CHECK_EQ(undo_top(&uc_h, UNDO_L_UNDO), -1);
    CHECK_EQ(uc_record(UNDO_A_MOVE, 3, "f", 100, &cleared), UNDO_C_RECORDED);
    CHECK_EQ(cleared, 0);
    int32_t k = undo_top(&uc_h, UNDO_L_UNDO);
    CHECK_EQ(k, 0);
    struct undo_rec *r = undo_rec_at(&uc_h, k);
    CHECK(r && r->action == UNDO_A_MOVE && r->n == 3 && r->list == UNDO_L_UNDO);
    CHECK(memcmp(undo_rec_src(r), "/S", 2) == 0 && memcmp(undo_rec_dst(r), "/D", 2) == 0);
    struct undo_item *it = undo_item_at(r, 2);
    CHECK(it && it->before_len == 2 && memcmp(undo_item_before(it), "f2", 2) == 0 && it->id.ino == 102);
    CHECK(undo_item_at(r, 3) == 0);
    CHECK_EQ(r->bytes % 8, 0);
    /* No item: nothing recorded, nothing cleared. */
    CHECK_EQ(uc_record(UNDO_A_RENAME, 0, "x", 1, &cleared), UNDO_C_EMPTY);
    CHECK_EQ(undo_count(&uc_h, UNDO_L_UNDO), 1);
}

/* S3-m10: a new recorded action clears the redo list; an empty one does not. */
static void test_redo_cleared(void)
{
    uint32_t cleared = 0, done, skipped, left;
    bool kept;
    struct undo_dropped dr = { 0, 0, 0 };
    undo_init(&uc_h, uc_arena, sizeof(uc_arena));
    uc_record(UNDO_A_RENAME, 1, "a", 1, &cleared);
    uc_record(UNDO_A_RENAME, 1, "b", 2, &cleared);
    int32_t k = undo_top(&uc_h, UNDO_L_UNDO);
    undo_unmark(&uc_h, k);
    struct undo_ident now = uc_id(2, 0, 2, 0);
    undo_mark(&uc_h, k, 0, true, &now);
    undo_finish(&uc_h, k, &done, &skipped, &left, &kept, &dr);
    CHECK(done == 1 && skipped == 0 && left == 0 && kept);
    CHECK_EQ(undo_count(&uc_h, UNDO_L_REDO), 1);
    CHECK_EQ(undo_count(&uc_h, UNDO_L_UNDO), 1);
    CHECK_EQ(uc_record(UNDO_A_NEW_FILE, 0, "e", 3, &cleared), UNDO_C_EMPTY);
    CHECK_EQ(cleared, 0);
    CHECK_EQ(undo_count(&uc_h, UNDO_L_REDO), 1);   /* an empty action clears nothing */
    CHECK_EQ(uc_record(UNDO_A_NEW_FILE, 1, "c", 3, &cleared), UNDO_C_RECORDED);
    CHECK_EQ(cleared, 1);
    CHECK_EQ(undo_count(&uc_h, UNDO_L_REDO), 0);
    CHECK_EQ(undo_count(&uc_h, UNDO_L_UNDO), 2);
}

/* S3-m11: the arena's bound: the oldest records dropped for room (counted,
 * the last one's action named), never past the arena; the undo list holds
 * at most 32; a record larger than the arena not recorded (Q2), the redo
 * list still cleared. */
static void test_arena_full(void)
{
    uint32_t cleared = 0;
    undo_init(&uc_h, uc_arena, 1024);
    for (uint32_t k = 0; k < 20; k++)
        CHECK_EQ(uc_record(UNDO_A_MOVE, 2, "g", 100 + 10 * k, &cleared), UNDO_C_RECORDED);
    CHECK(uc_h.used <= 1024);
    CHECK(undo_count(&uc_h, UNDO_L_UNDO) < 20);
    /* The newest is the last recorded. */
    struct undo_rec *r = undo_rec_at(&uc_h, undo_top(&uc_h, UNDO_L_UNDO));
    CHECK(r && undo_item_at(r, 0)->id.ino == 100 + 10 * 19);
    for (uint32_t j = 0; j < uc_h.n; j++)
        CHECK(uc_h.off[j] + undo_rec_at(&uc_h, (int32_t)j)->bytes <= uc_h.used);
    /* Dropping is counted and named. */
    struct undo_ident s = uc_id(1, 0, 10, 0);
    struct undo_dropped dr = { 0, 0, 0 };
    uint32_t bytes = 0;
    undo_begin(&uc_h, UNDO_A_TRASH, "/S", 2, &s, "/D", 2, &s, &dr);
    for (uint32_t i = 0; i < 8; i++) {
        struct undo_ident id = uc_id(2, 0, 900 + i, 0);
        undo_add(&uc_h, "name-of-some-length", 19, "name-of-some-length", 19, &id, &dr);
    }
    CHECK_EQ(undo_commit(&uc_h, &cleared, &bytes, &dr), UNDO_C_RECORDED);
    CHECK(dr.count > 0 && dr.action == UNDO_A_MOVE && dr.n == 2);
    CHECK(uc_h.used <= 1024);
    /* Larger than the arena: not recorded, the earlier records gone for room. */
    undo_begin(&uc_h, UNDO_A_TRASH, "/S", 2, &s, "/D", 2, &s, &dr);
    for (uint32_t i = 0; i < 40; i++) {
        struct undo_ident id = uc_id(2, 0, 2000 + i, 0);
        CHECK(undo_add(&uc_h, "a-long-name-here", 16, "a-long-name-here", 16, &id, &dr));
    }
    CHECK_EQ(undo_commit(&uc_h, &cleared, &bytes, &dr), UNDO_C_TOO_LARGE);
    CHECK(bytes > 1024);
    CHECK_EQ(undo_count(&uc_h, UNDO_L_UNDO), 0);
    CHECK(uc_h.used <= 1024);
    /* The undo list's limit: 32. */
    undo_init(&uc_h, uc_arena, sizeof(uc_arena));
    for (uint32_t k = 0; k < 40; k++)
        uc_record(UNDO_A_RENAME, 1, "r", 1000 + k, &cleared);
    CHECK_EQ(undo_count(&uc_h, UNDO_L_UNDO), UNDO_UNDO_MAX);
    r = undo_rec_at(&uc_h, 0);
    CHECK(r && undo_item_at(r, 0)->id.ino == 1000 + 8);    /* the 8 oldest dropped */
}

/* Q3: a stopped undo: the items done go to the redo list, the items not
 * reached stay undoable in their record, the skipped ones are dropped. */
static void test_finish_stopped(void)
{
    uint32_t cleared = 0, done, skipped, left;
    bool kept;
    struct undo_dropped dr = { 0, 0, 0 };
    undo_init(&uc_h, uc_arena, sizeof(uc_arena));
    uc_record(UNDO_A_MOVE, 5, "m", 50, &cleared);
    int32_t k = undo_top(&uc_h, UNDO_L_UNDO);
    undo_unmark(&uc_h, k);
    struct undo_ident back = uc_id(2, 0, 777, 0);
    undo_mark(&uc_h, k, 0, true, &back);
    undo_mark(&uc_h, k, 1, false, 0);
    undo_mark(&uc_h, k, 2, true, 0);
    undo_finish(&uc_h, k, &done, &skipped, &left, &kept, &dr);
    CHECK(done == 2 && skipped == 1 && left == 2 && kept);
    k = undo_top(&uc_h, UNDO_L_UNDO);
    struct undo_rec *r = undo_rec_at(&uc_h, k);
    CHECK(r && r->n == 2 && memcmp(undo_item_before(undo_item_at(r, 0)), "m3", 2) == 0 &&
          memcmp(undo_item_before(undo_item_at(r, 1)), "m4", 2) == 0);
    r = undo_rec_at(&uc_h, undo_top(&uc_h, UNDO_L_REDO));
    CHECK(r && r->n == 2 && undo_item_at(r, 0)->id.ino == 777 && undo_item_at(r, 1)->id.ino == 52);
    CHECK(r && undo_item_at(r, 0)->state == UNDO_S_NONE);
    /* Nothing done: no redo record, the record dropped when nothing is left. */
    k = undo_top(&uc_h, UNDO_L_UNDO);
    undo_unmark(&uc_h, k);
    undo_mark(&uc_h, k, 0, false, 0);
    undo_mark(&uc_h, k, 1, false, 0);
    undo_finish(&uc_h, k, &done, &skipped, &left, &kept, &dr);
    CHECK(done == 0 && skipped == 2 && left == 0 && !kept);
    CHECK_EQ(undo_count(&uc_h, UNDO_L_UNDO), 0);
    CHECK_EQ(undo_count(&uc_h, UNDO_L_REDO), 1);
    /* A redo goes back to the undo list and leaves the redo list as it is. */
    k = undo_top(&uc_h, UNDO_L_REDO);
    undo_unmark(&uc_h, k);
    undo_mark(&uc_h, k, 0, true, 0);
    undo_mark(&uc_h, k, 1, true, 0);
    undo_finish(&uc_h, k, &done, &skipped, &left, &kept, &dr);
    CHECK(done == 2 && kept);
    CHECK_EQ(undo_count(&uc_h, UNDO_L_UNDO), 1);
    CHECK_EQ(undo_count(&uc_h, UNDO_L_REDO), 0);
}

/* The skip rules (undo_check), each against a passing case. */
static struct undo_item uc_item;

static struct undo_seen uc_seen_ok(void)
{
    struct undo_seen s;
    memset(&s, 0, sizeof(s));
    s.item = uc_id(2, 0, 5, 7);
    s.folder = uc_id(1, 0, 10, 0);
    s.trash_info_ok = true;
    return s;
}

/* S3-m1: ext2 gives a removed inode's number to a new file (rm + touch):
 * the generation tells them apart; the same item renamed is the same. */
static void test_identity_reused_ino(void)
{
    struct undo_ident a = uc_id(2, 1, 12, 41), b = uc_id(2, 1, 12, 42), c = uc_id(2, 1, 12, 41);
    CHECK(!undo_same(&a, &b));
    CHECK(undo_same(&a, &c));
    c.size = 9;
    CHECK(undo_same(&a, &c) && !undo_same_exact(&a, &c));
    struct undo_ident none = uc_id(0, 0, 0, 0);
    CHECK(!undo_same(&none, &none));
    struct undo_ident other_fs = uc_id(2, 0, 12, 41);
    CHECK(!undo_same(&a, &other_fs));
    memset(&uc_item, 0, sizeof(uc_item));
    uc_item.id = uc_id(2, 0, 5, 7);
    struct undo_ident want = uc_id(1, 0, 10, 0);
    struct undo_seen s = uc_seen_ok();
    CHECK_EQ(undo_check(UNDO_A_MOVE, false, &uc_item, &want, &s), UNDO_GO);
    s.item.gen = 8;                     /* the number reused by a new file */
    CHECK_EQ(undo_check(UNDO_A_MOVE, false, &uc_item, &want, &s), UNDO_SKIP_CHANGED);
    s = uc_seen_ok();
    s.item.kind = 0;
    CHECK_EQ(undo_check(UNDO_A_MOVE, false, &uc_item, &want, &s), UNDO_SKIP_GONE);
}

/* S3-m2: the place is taken: skipped (never overwritten, never " 2"). */
static void test_taken(void)
{
    struct undo_ident want = uc_id(1, 0, 10, 0);
    struct undo_seen s = uc_seen_ok();
    s.taken = true;
    CHECK_EQ(undo_check(UNDO_A_MOVE, false, &uc_item, &want, &s), UNDO_SKIP_TAKEN);
    CHECK_EQ(undo_check(UNDO_A_RENAME, false, &uc_item, &want, &s), UNDO_SKIP_TAKEN);
    CHECK_EQ(undo_check(UNDO_A_MOVE, true, &uc_item, &want, &s), UNDO_SKIP_TAKEN);
    s = uc_seen_ok();
    s.item.kind = 1;                    /* redo of New Folder: something has its name now */
    CHECK_EQ(undo_check(UNDO_A_NEW_FOLDER, true, &uc_item, &want, &s), UNDO_SKIP_TAKEN);
    s.item.kind = 0;
    CHECK_EQ(undo_check(UNDO_A_NEW_FOLDER, true, &uc_item, &want, &s), UNDO_GO);
}

/* S3-m3: the original folder is gone: skipped, never made again. */
static void test_folder_gone(void)
{
    struct undo_ident want = uc_id(1, 0, 10, 0);
    struct undo_seen s = uc_seen_ok();
    s.folder.kind = 0;
    CHECK_EQ(undo_check(UNDO_A_MOVE, false, &uc_item, &want, &s), UNDO_SKIP_FOLDER_GONE);
    CHECK_EQ(undo_check(UNDO_A_NEW_FILE, true, &uc_item, &want, &s), UNDO_SKIP_FOLDER_GONE);
    s = uc_seen_ok();
    s.folder.kind = 2;                  /* a file with the folder's name */
    CHECK_EQ(undo_check(UNDO_A_RENAME, false, &uc_item, &want, &s), UNDO_SKIP_FOLDER_GONE);
}

/* S3-m13: a folder made again under the original folder's name is not it. */
static void test_folder_replaced(void)
{
    struct undo_ident want = uc_id(1, 0, 10, 0);
    struct undo_seen s = uc_seen_ok();
    s.folder.ino = 11;
    CHECK_EQ(undo_check(UNDO_A_MOVE, false, &uc_item, &want, &s), UNDO_SKIP_FOLDER_GONE);
    s = uc_seen_ok();
    s.folder.gen = 3;
    CHECK_EQ(undo_check(UNDO_A_TRASH, false, &uc_item, &want, &s), UNDO_SKIP_FOLDER_GONE);
}

/* S3-m4: a new item no longer empty is never removed. */
static void test_not_empty(void)
{
    struct undo_ident want = uc_id(1, 0, 10, 0);
    struct undo_seen s = uc_seen_ok();
    s.item.kind = 1;
    uc_item.id.kind = 1;
    s.entries = 1;
    CHECK_EQ(undo_check(UNDO_A_NEW_FOLDER, false, &uc_item, &want, &s), UNDO_SKIP_NOT_EMPTY);
    s.entries = 0;
    CHECK_EQ(undo_check(UNDO_A_NEW_FOLDER, false, &uc_item, &want, &s), UNDO_GO);
    uc_item.id.kind = 2;
    s = uc_seen_ok();
    s.item.size = 2;
    CHECK_EQ(undo_check(UNDO_A_NEW_FILE, false, &uc_item, &want, &s), UNDO_SKIP_NOT_EMPTY);
    s.item.size = 0;
    CHECK_EQ(undo_check(UNDO_A_NEW_FILE, false, &uc_item, &want, &s), UNDO_GO);
}

/* S3-m5: an item no longer in the Trash (emptied, restored, deleted, or
 * another item in its slot) is skipped. */
static void test_trash_gone(void)
{
    struct undo_ident want = uc_id(1, 0, 10, 0);
    struct undo_seen s = uc_seen_ok();
    s.item.kind = 0;
    CHECK_EQ(undo_check(UNDO_A_TRASH, false, &uc_item, &want, &s), UNDO_SKIP_NOT_IN_TRASH);
    s = uc_seen_ok();
    s.item.ino = 6;
    CHECK_EQ(undo_check(UNDO_A_TRASH, false, &uc_item, &want, &s), UNDO_SKIP_NOT_IN_TRASH);
    s = uc_seen_ok();
    CHECK_EQ(undo_check(UNDO_A_TRASH, false, &uc_item, &want, &s), UNDO_GO);
}

/* S3-m16: Move to Trash's undo needs its info file read with Path= the
 * original place. */
static void test_trash_path(void)
{
    struct undo_ident want = uc_id(1, 0, 10, 0);
    struct undo_seen s = uc_seen_ok();
    s.trash_info_ok = false;
    CHECK_EQ(undo_check(UNDO_A_TRASH, false, &uc_item, &want, &s), UNDO_SKIP_NOT_IN_TRASH);
    CHECK_EQ(undo_check(UNDO_A_MOVE, false, &uc_item, &want, &s), UNDO_GO);     /* only the Trash asks */
}

/* S3-m8: a protected folder is never moved or removed by an undo. */
static void test_protected(void)
{
    struct undo_ident want = uc_id(1, 0, 10, 0);
    struct undo_seen s = uc_seen_ok();
    s.protected_item = true;
    CHECK_EQ(undo_check(UNDO_A_MOVE, false, &uc_item, &want, &s), UNDO_SKIP_PROTECTED);
    CHECK_EQ(undo_check(UNDO_A_NEW_FOLDER, false, &uc_item, &want, &s), UNDO_SKIP_PROTECTED);
    CHECK_EQ(undo_check(UNDO_A_NEW_FOLDER, true, &uc_item, &want, &s), UNDO_SKIP_PROTECTED);
}

/* The texts: the rows' labels, the reasons, and the names line with "and
 * N more" (decision 13). */
static void test_texts(void)
{
    char out[128];
    CHECK_EQ(undo_row_label(UNDO_A_TRASH, false, out, sizeof(out)), 18);
    CHECK(strcmp(out, "Undo Move to Trash") == 0);
    undo_row_label(UNDO_A_NEW_FOLDER, true, out, sizeof(out));
    CHECK(strcmp(out, "Redo New Folder") == 0);
    CHECK(strcmp(undo_skip_text(UNDO_SKIP_TAKEN), "its place is taken") == 0);
    CHECK(undo_skip_text(UNDO_GO) == 0);
    const char *names[3] = { "b.txt", "Notes", "c" };
    uint32_t len[3] = { 5, 5, 1 };
    undo_names_line(names, len, 2, 2, out, sizeof(out));
    CHECK(strcmp(out, "Left as they are (changed or removed since): 'b.txt' and 'Notes'.") == 0);
    undo_names_line(names, len, 3, 3, out, sizeof(out));
    CHECK(strcmp(out, "Left as they are (changed or removed since): 'b.txt', 'Notes' and 'c'.") == 0);
    undo_names_line(names, len, 1, 1, out, sizeof(out));
    CHECK(strcmp(out, "Left as they are (changed or removed since): 'b.txt'.") == 0);
    /* Fewer names given than items: the rest counted ("and N more"). */
    undo_names_line(names, len, 2, 14, out, sizeof(out));
    CHECK(strcmp(out, "Left as they are (changed or removed since): 'b.txt', 'Notes' and 12 more.") == 0);
    /* Too long for the line: as many as fit, then "and N more". */
    char big[200];
    memset(big, 'x', 60);
    big[60] = '\0';
    const char *bn[12];
    uint32_t bl[12];
    for (int i = 0; i < 12; i++) {
        bn[i] = big;
        bl[i] = 30;
    }
    uint32_t n = undo_names_line(bn, bl, 12, 12, out, 128);
    CHECK(n < 128 && strstr(out, " and 10 more.") != 0);
    n = undo_names_line(bn, bl, 12, 12, out, 64);
    CHECK(n < 64 && strcmp(out, "Left as they are (changed or removed since): 12 items.") == 0);
    /* The owner's must-fix (2026-12-14): the desktop's shorter line, with
     * exactly `shown` names. */
    CHECK(undo_names_brief(names, len, 3, 3, out, sizeof(out)));
    CHECK(strcmp(out, "Left as they are: 'b.txt', 'Notes' and 'c'.") == 0);
    CHECK(undo_names_brief(names, len, 5, 2, out, sizeof(out)));
    CHECK(strcmp(out, "Left as they are: 'b.txt', 'Notes' and 3 more.") == 0);
    CHECK(undo_names_brief(names, len, 1, 1, out, sizeof(out)));
    CHECK(strcmp(out, "Left as they are: 'b.txt'.") == 0);
    CHECK(undo_names_brief(names, len, 14, 0, out, sizeof(out)));
    CHECK(strcmp(out, "Left as they are: 14 items.") == 0);
    CHECK(undo_names_brief(names, len, 1, 0, out, sizeof(out)));
    CHECK(strcmp(out, "Left as they are: 1 item.") == 0);
    CHECK(undo_names_brief(names, len, 2, 9, out, sizeof(out)));     /* shown at most k */
    CHECK(strcmp(out, "Left as they are: 'b.txt' and 'Notes'.") == 0);
    CHECK(!undo_names_brief(names, len, 3, 3, out, 20));                /* cut: false */
    CHECK(strlen(out) < 20);
}

/* F4 (the owner's decision of 2026-12-17): all UNDO_SLOTS (64) records in
 * use: 32 undo records of 3 items, each undone in part (its first item
 * done, two left), so each stays on the undo list and adds a redo record. */
static void uc_fill_slots(void)
{
    uint32_t cleared = 0, done, skipped, left;
    bool kept;
    struct undo_dropped dr = { 0, 0, 0 };
    undo_init(&uc_h, uc_arena, sizeof(uc_arena));
    for (uint32_t j = 0; j < UNDO_UNDO_MAX; j++)
        CHECK_EQ(uc_record(UNDO_A_MOVE, 3, "s", 1000 + 10 * j, &cleared), UNDO_C_RECORDED);
    for (int32_t j = 0; j < (int32_t)UNDO_UNDO_MAX; j++) {
        undo_unmark(&uc_h, j);
        undo_mark(&uc_h, j, 0, true, 0);
        undo_finish(&uc_h, j, &done, &skipped, &left, &kept, &dr);
        CHECK(done == 1 && left == 2 && kept);
    }
    CHECK_EQ(uc_h.n, UNDO_SLOTS);
    CHECK_EQ(undo_count(&uc_h, UNDO_L_UNDO), UNDO_UNDO_MAX);
    CHECK_EQ(undo_count(&uc_h, UNDO_L_REDO), UNDO_UNDO_MAX);
    CHECK_EQ(dr.count, 0);
}

/* The record whose first item has node number ino, or -1. */
static int32_t uc_find(uint64_t ino)
{
    for (uint32_t j = 0; j < uc_h.n; j++) {
        struct undo_rec *r = undo_rec_at(&uc_h, (int32_t)j);
        if (r && r->n && undo_item_at(r, 0)->id.ino == ino)
            return (int32_t)j;
    }
    return -1;
}

/* 1.6a D1: a move of places: its items' places kept byte for byte (zero
 * bytes included), undone at once item by item (one done, one gone), the
 * done one on the redo list with the same bytes; the rows' labels. */
static void test_place(void)
{
    struct undo_ident s = uc_id(1, 0, 10, 0), none = uc_id(0, 0, 0, 0);
    struct undo_dropped dr = { 0, 0, 0 };
    uint32_t cleared = 0, bytes = 0, done, skipped, left;
    bool kept;
    char out[64];
    const char pa[UNDO_PLACE_BYTES] = { 20, 0, 22, 0, 0x44, 0x03, 0x3e, 0x02 };    /* (20, 22) -> (836, 574) */
    const char pb[UNDO_PLACE_BYTES] = { 0, 0, 0, 0, 122, 0, 22, 0 };
    undo_init(&uc_h, uc_arena, sizeof(uc_arena));
    undo_begin(&uc_h, UNDO_A_PLACE, "/home/user/Desktop", 18, &s, "/home/user/Desktop", 18, &s, &dr);
    CHECK(undo_add(&uc_h, "/trash", 6, pa, UNDO_PLACE_BYTES, &none, &dr));
    CHECK(undo_add(&uc_h, "b.txt", 5, pb, UNDO_PLACE_BYTES, &none, &dr));
    CHECK_EQ(undo_commit(&uc_h, &cleared, &bytes, &dr), UNDO_C_RECORDED);
    int32_t k = undo_top(&uc_h, UNDO_L_UNDO);
    struct undo_rec *r = undo_rec_at(&uc_h, k);
    CHECK(r && r->action == UNDO_A_PLACE && r->n == 2);
    struct undo_item *it = undo_item_at(r, 1);
    CHECK(it && it->after_len == UNDO_PLACE_BYTES && memcmp(undo_item_after(it), pb, UNDO_PLACE_BYTES) == 0);
    CHECK(memcmp(undo_item_before(it), "b.txt", 5) == 0);
    undo_mark(&uc_h, k, 0, true, 0);
    undo_mark(&uc_h, k, 1, false, 0);
    undo_finish(&uc_h, k, &done, &skipped, &left, &kept, &dr);
    CHECK(done == 1 && skipped == 1 && left == 0 && kept);
    CHECK_EQ(undo_top(&uc_h, UNDO_L_UNDO), -1);
    k = undo_top(&uc_h, UNDO_L_REDO);
    r = undo_rec_at(&uc_h, k);
    CHECK(r && r->action == UNDO_A_PLACE && r->n == 1 && r->list == UNDO_L_REDO);
    it = undo_item_at(r, 0);
    CHECK(it && memcmp(undo_item_before(it), "/trash", 6) == 0 &&
          memcmp(undo_item_after(it), pa, UNDO_PLACE_BYTES) == 0);
    CHECK_EQ(undo_row_label(UNDO_A_PLACE, false, out, sizeof(out)), 9);
    CHECK(strcmp(out, "Undo Move") == 0);
    undo_row_label(UNDO_A_PLACE, true, out, sizeof(out));
    CHECK(strcmp(out, "Redo Move") == 0);
}

/* F4 (S3-m29): an undo when every slot is in use: the oldest record is
 * dropped first (never the one being undone, its index followed), then
 * its items done go to the redo list; the slots never overflow. Record 5,
 * then record 0 (the oldest itself: the next oldest dropped instead). */
static void test_slots_full_finish(void)
{
    uint32_t done, skipped, left;
    bool kept;
    struct undo_dropped dr = { 0, 0, 0 };
    uc_fill_slots();
    int32_t k = uc_find(1000 + 10 * 5 + 1);        /* record 5: items 1 and 2 left */
    CHECK_EQ(k, 5);
    undo_unmark(&uc_h, k);
    undo_mark(&uc_h, k, 0, true, 0);
    undo_finish(&uc_h, k, &done, &skipped, &left, &kept, &dr);
    CHECK(done == 1 && left == 1 && kept);
    CHECK(dr.count == 1 && dr.action == UNDO_A_MOVE && dr.n == 2);  /* the oldest: record 0, 2 items left */
    CHECK_EQ(uc_find(1000 + 1), -1);                /* record 0 gone */
    CHECK_EQ(uc_find(1000 + 10 * 5 + 2), 4);        /* record 5 kept (now index 4), its last item left */
    struct undo_rec *r = undo_rec_at(&uc_h, undo_top(&uc_h, UNDO_L_REDO));
    CHECK(r && r->n == 1 && undo_item_at(r, 0)->id.ino == 1000 + 10 * 5 + 1);
    CHECK_EQ(uc_h.n, UNDO_SLOTS);
    CHECK(uc_h.used <= sizeof(uc_arena));
    for (uint32_t j = 0; j < uc_h.n; j++)
        CHECK(uc_h.off[j] + undo_rec_at(&uc_h, (int32_t)j)->bytes <= uc_h.used);
    /* The oldest record itself undone: the next oldest dropped. */
    uc_fill_slots();
    dr.count = 0;
    undo_unmark(&uc_h, 0);
    undo_mark(&uc_h, 0, 0, true, 0);
    undo_finish(&uc_h, 0, &done, &skipped, &left, &kept, &dr);
    CHECK(done == 1 && left == 1 && kept && dr.count == 1);
    CHECK_EQ(uc_find(1000 + 10 + 1), -1);           /* record 1 dropped */
    CHECK_EQ(uc_find(1000 + 2), 0);                 /* record 0 kept, its last item left */
    r = undo_rec_at(&uc_h, undo_top(&uc_h, UNDO_L_REDO));
    CHECK(r && r->n == 1 && undo_item_at(r, 0)->id.ino == 1000 + 1);
    CHECK_EQ(uc_h.n, UNDO_SLOTS);
}

/* F4: a new action when every slot is in use: the redo list
 * cleared (32), the undo list held to 32 (the oldest dropped), the new
 * record the newest. (undo_commit's own full-slots drop is never reached:
 * the redo list is cleared first and the undo list holds at most 32;
 * test_slots_full_commit_direct drives it in the core.) */
static void test_slots_full_commit(void)
{
    uint32_t cleared = 0;
    uc_fill_slots();
    CHECK_EQ(uc_record(UNDO_A_RENAME, 1, "n", 5000, &cleared), UNDO_C_RECORDED);
    CHECK_EQ(cleared, UNDO_UNDO_MAX);
    CHECK_EQ(undo_count(&uc_h, UNDO_L_REDO), 0);
    CHECK_EQ(undo_count(&uc_h, UNDO_L_UNDO), UNDO_UNDO_MAX);
    CHECK_EQ(uc_find(1000 + 1), -1);                /* the oldest dropped */
    CHECK_EQ(uc_find(1000 + 10 + 1), 0);
    struct undo_rec *r = undo_rec_at(&uc_h, undo_top(&uc_h, UNDO_L_UNDO));
    CHECK(r && r->action == UNDO_A_RENAME && undo_item_at(r, 0)->id.ino == 5000);
    CHECK_EQ(uc_h.n, UNDO_UNDO_MAX);
}

/* F4 (S3-m28, the owner's decision of 2026-12-17): undo_commit's own
 * full-slots drop, driven in the core directly. Through the API the redo
 * list is cleared first and the undo list holds at most 32, so that drop
 * is never reached; here the 64 records in use are all made undo records
 * by hand, then a new record is committed: the oldest is dropped first
 * (off[] never overflows), then the undo list is held to 32. */
static void test_slots_full_commit_direct(void)
{
    uint32_t cleared = 9;
    struct undo_dropped dr = { 0, 0, 0 };
    uc_fill_slots();
    for (uint32_t j = 0; j < uc_h.n; j++)
        undo_rec_at(&uc_h, (int32_t)j)->list = UNDO_L_UNDO;
    CHECK_EQ(undo_count(&uc_h, UNDO_L_UNDO), UNDO_SLOTS);
    struct undo_ident s = uc_id(1, 0, 10, 0), id = uc_id(2, 0, 7000, 0);
    uint32_t bytes = 0;
    undo_begin(&uc_h, UNDO_A_RENAME, "/S", 2, &s, "/D", 2, &s, &dr);
    CHECK(undo_add(&uc_h, "z0", 2, "z1", 2, &id, &dr));
    CHECK_EQ(undo_commit(&uc_h, &cleared, &bytes, &dr), UNDO_C_RECORDED);
    CHECK_EQ(cleared, 0);
    CHECK_EQ(dr.count, 1 + UNDO_UNDO_MAX);          /* the full-slots drop, then 32 to the limit */
    CHECK_EQ(uc_h.n, UNDO_UNDO_MAX);
    CHECK_EQ(undo_count(&uc_h, UNDO_L_UNDO), UNDO_UNDO_MAX);
    struct undo_rec *r = undo_rec_at(&uc_h, undo_top(&uc_h, UNDO_L_UNDO));
    CHECK(r && r->action == UNDO_A_RENAME && undo_item_at(r, 0)->id.ino == 7000);
    CHECK(uc_h.used <= sizeof(uc_arena));
    for (uint32_t j = 0; j < uc_h.n; j++)
        CHECK(uc_h.off[j] + undo_rec_at(&uc_h, (int32_t)j)->bytes <= uc_h.used);
}

/* 1.6a S3b: undo_building_src names the record being built (the move's
 * source folder, which the cross-filesystem move compares instead of a copy
 * of its own in the undo area): its folder while building, still right after
 * older records are dropped for room (the record moves down the arena); no
 * folder when nothing is built, once the record is larger than the arena,
 * and after the commit. */
static void test_building_src(void)
{
    struct undo_ident s = uc_id(1, 0, 10, 0);
    struct undo_dropped dr = { 0, 0, 0 };
    uint32_t cleared = 0, bytes = 0, len = 9;
    undo_init(&uc_h, uc_arena, 1024);
    CHECK(undo_building_src(&uc_h, &len) == 0 && len == 0);
    for (uint32_t k = 0; k < 6; k++)
        CHECK_EQ(uc_record(UNDO_A_MOVE, 2, "g", 100 + 10 * k, &cleared), UNDO_C_RECORDED);
    undo_begin(&uc_h, UNDO_A_MOVE, "/Src-folder", 11, &s, "/D", 2, &s, &dr);
    len = 0;
    const char *p = undo_building_src(&uc_h, &len);
    CHECK(p && len == 11 && memcmp(p, "/Src-folder", 11) == 0);
    for (uint32_t i = 0; i < 6; i++) {
        struct undo_ident id = uc_id(2, 0, 700 + i, 0);
        CHECK(undo_add(&uc_h, "name-of-some-length", 19, "name-of-some-length", 19, &id, &dr));
    }
    CHECK(dr.count > 0);                /* older records dropped: the record moved */
    len = 0;
    p = undo_building_src(&uc_h, &len);
    CHECK(p && len == 11 && memcmp(p, "/Src-folder", 11) == 0);
    CHECK_EQ(undo_commit(&uc_h, &cleared, &bytes, &dr), UNDO_C_RECORDED);
    len = 9;
    CHECK(undo_building_src(&uc_h, &len) == 0 && len == 0);
    /* Larger than the arena: no folder. */
    undo_begin(&uc_h, UNDO_A_MOVE, "/Src-folder", 11, &s, "/D", 2, &s, &dr);
    for (uint32_t i = 0; i < 40; i++) {
        struct undo_ident id = uc_id(2, 0, 2000 + i, 0);
        CHECK(undo_add(&uc_h, "a-long-name-here", 16, "a-long-name-here", 16, &id, &dr));
    }
    len = 9;
    CHECK(undo_building_src(&uc_h, &len) == 0 && len == 0);
    CHECK_EQ(undo_commit(&uc_h, &cleared, &bytes, &dr), UNDO_C_TOO_LARGE);
}

int main(void)
{
    printf("undo_core tests\n");
    RUN(test_record_and_top);
    RUN(test_redo_cleared);
    RUN(test_arena_full);
    RUN(test_finish_stopped);
    RUN(test_identity_reused_ino);
    RUN(test_taken);
    RUN(test_folder_gone);
    RUN(test_folder_replaced);
    RUN(test_not_empty);
    RUN(test_trash_gone);
    RUN(test_trash_path);
    RUN(test_protected);
    RUN(test_texts);
    RUN(test_slots_full_finish);        /* F4, the owner's decision of 2026-12-17 */
    RUN(test_slots_full_commit);        /* F4 */
    RUN(test_slots_full_commit_direct); /* F4, S3-m28 */
    RUN(test_building_src);             /* 1.6a S3b */
    RUN(test_place);                    /* 1.6a D1 */
    return unit_report("undo_core");
}
