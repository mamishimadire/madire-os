/* Unit tests for the Files actions' pure part, kernel/files/files_ops.c
 * (1.5 stage 13; docs/plans/1.5.md, C5, C6, C6b, C6c, note (13) and the S13
 * decisions D1-D5 and Q1-Q9): which items may go to the Trash (Q7), Paste
 * into itself, a path's folder and name, the Trash view's Original
 * location (the path bar's words, clipped at the start), the DeletionDate
 * of a time, the question panel's texts word for word, and each Files
 * menu's greyed rows. Each literal was worked out by hand (T4). */
#include <stdint.h>
#include <string.h>
#include "kernel/files/files_core.c"
#include "kernel/files/trash_core.c"
#include "kernel/files/files_ops.c"
#include "tests/unit/unit.h"

static bool trashable(const char *p)
{
    return files_ops_trashable(p, (uint32_t)strlen(p));
}

static bool inside(const char *src, const char *dst)
{
    return files_ops_into_itself(src, (uint32_t)strlen(src), dst, (uint32_t)strlen(dst));
}

static void fo_trashable(void)
{
    CHECK(trashable("/home/user/a.txt"));
    CHECK(trashable("/home/user/Documents/Work"));
    CHECK(!trashable("/home/user"));
    CHECK(!trashable("/home/user/"));
    CHECK(!trashable("/home/users/x"));
    CHECK(!trashable("/home"));
    CHECK(!trashable("/tmp/x"));
    CHECK(!trashable("/"));
    CHECK(!trashable(TRASH_DIR));
    CHECK(!trashable(TRASH_DIR "/files"));
    CHECK(!trashable(TRASH_DIR "/files/a.txt"));
    CHECK(!trashable(TRASH_DIR "/info/a.txt.trashinfo"));
    CHECK(!trashable("/home/user/.local"));             /* it holds the Trash */
    CHECK(!trashable("/home/user/.local/share"));
    CHECK(trashable("/home/user/.localx"));
    CHECK(trashable("/home/user/.local/sharex"));
    CHECK(trashable("/home/user/.local/share/Trashy"));
    CHECK(trashable("/home/user/.local/other"));
}

static void fo_into_itself(void)
{
    CHECK(inside("/a", "/a"));
    CHECK(inside("/a", "/a/b"));
    CHECK(inside("/a", "/a/b/c"));
    CHECK(!inside("/a", "/ab"));
    CHECK(!inside("/a/b", "/a"));
    CHECK(!inside("/home/user/Docs", "/home/user/Documents"));
    CHECK(inside("/", "/x"));
    CHECK(!inside("", "/x"));
}

static void fo_parent_and_name(void)
{
    CHECK_EQ(files_ops_parent_len("/a/b", 4), 2);
    CHECK_EQ(files_ops_parent_len("/a", 2), 1);
    CHECK_EQ(files_ops_parent_len("/", 1), 0);
    CHECK_EQ(files_ops_parent_len("", 0), 0);
    CHECK_EQ(files_ops_parent_len("/home/user/x.txt", 16), 10);
    CHECK_EQ(files_ops_name_off("/a/b", 4), 3);
    CHECK_EQ(files_ops_name_off("/a", 2), 1);
    CHECK_EQ(files_ops_name_off("/home/user/x.txt", 16), 11);
}

static void fo_location(void)
{
    char out[48];
    CHECK_EQ(files_ops_location("/home/user/Documents", 20, 22, out, sizeof(out)), 16);
    CHECK(strcmp(out, "Home > Documents") == 0);
    CHECK_EQ(files_ops_location("/home/user", 10, 22, out, sizeof(out)), 4);
    CHECK(strcmp(out, "Home") == 0);
    CHECK_EQ(files_ops_location("/tmp", 4, 22, out, sizeof(out)), 7);
    CHECK(strcmp(out, "/ > tmp") == 0);
    /* "Home > Documents > Work > Projects > 2026" is 41 cells: clipped at
     * the start to the last parts that fit 22 cells. */
    CHECK_EQ(files_ops_location("/home/user/Documents/Work/Projects/2026", 39, 22, out, sizeof(out)), 21);
    CHECK(strcmp(out, "... > Projects > 2026") == 0);
    CHECK_EQ(files_ops_location("/home/user/caf\xe9", 15, 22, out, sizeof(out)), 11);
    CHECK(strcmp(out, "Home > caf?") == 0);
    /* The output's size bounds the cells too. */
    char small[8];
    CHECK(files_ops_location("/home/user/Documents", 20, 22, small, sizeof(small)) <= 7);
    CHECK(strlen(small) <= 7);
}

static void fo_date(void)
{
    struct trash_date d;
    files_ops_date(0, &d);
    CHECK(d.year == 1970 && d.month == 1 && d.day == 1 && d.hour == 0 && d.minute == 0 && d.second == 0);
    files_ops_date(-5, &d);
    CHECK(d.year == 1970 && d.month == 1 && d.day == 1 && d.hour == 0 && d.minute == 0 && d.second == 0);
    files_ops_date(86399, &d);
    CHECK(d.year == 1970 && d.month == 1 && d.day == 1 && d.hour == 23 && d.minute == 59 && d.second == 59);
    files_ops_date(951782400, &d);                      /* 2000-02-29 00:00:00 */
    CHECK(d.year == 2000 && d.month == 2 && d.day == 29 && d.hour == 0 && d.minute == 0 && d.second == 0);
    files_ops_date(1709251199, &d);                     /* 2024-02-29 23:59:59 */
    CHECK(d.year == 2024 && d.month == 2 && d.day == 29 && d.hour == 23 && d.minute == 59 && d.second == 59);
    files_ops_date(1795196847, &d);                     /* 2026-11-20 17:47:27 */
    CHECK(d.year == 2026 && d.month == 11 && d.day == 20 && d.hour == 17 && d.minute == 47 && d.second == 27);
    CHECK(trash_date_valid(&d));
    files_ops_date(FILES_DATE_MAX, &d);
    CHECK(d.year == 9999 && d.month == 12 && d.day == 31 && d.hour == 23 && d.minute == 59 && d.second == 59);
    files_ops_date(1000000000000000ll, &d);
    CHECK(d.year == 9999 && d.month == 12 && d.day == 31 && d.hour == 23 && d.minute == 59 && d.second == 59);
}

static void fo_questions(void)
{
    char a[FILES_OPS_LINE_MAX], b[FILES_OPS_LINE_MAX], l[FILES_OPS_LABEL_MAX];
    files_ops_question(FILES_Q_DELETE_ONE, "a.txt", 1, 0, a, b, l);
    CHECK(strcmp(a, "Delete 'a.txt' permanently?") == 0 && b[0] == 0 && strcmp(l, "Delete") == 0);
    files_ops_question(FILES_Q_NOTRASH_ONE, "t.txt", 1, 0, a, b, l);
    CHECK(strcmp(a, "Delete 't.txt' permanently?") == 0);
    CHECK(strcmp(b, "It can't go to the Trash.") == 0 && strcmp(l, "Delete") == 0);
    files_ops_question(FILES_Q_DELETE_MANY, "x", 3, 0, a, b, l);
    CHECK(strcmp(a, "Delete 3 items permanently?") == 0 && b[0] == 0);
    files_ops_question(FILES_Q_NOTRASH_MANY, "x", 12, 0, a, b, l);
    CHECK(strcmp(a, "Delete 12 items permanently?") == 0 && strcmp(b, "They can't go to the Trash.") == 0);
    files_ops_question(FILES_Q_EMPTY, 0, 1, 0, a, b, l);
    CHECK(strcmp(a, "Empty the Trash?") == 0 && strcmp(b, "1 item will be deleted permanently.") == 0);
    CHECK(strcmp(l, "Empty Trash") == 0);
    files_ops_question(FILES_Q_EMPTY, 0, 5, 0, a, b, l);
    CHECK(strcmp(b, "5 items will be deleted permanently.") == 0);
    files_ops_question(FILES_Q_EXISTS, "a.txt", 0, "Home > Documents", a, b, l);
    CHECK(strcmp(a, "'a.txt' already exists in Home > Documents.") == 0 && b[0] == 0);
    CHECK(strcmp(l, "Keep both") == 0);
    /* A long name: its first 37 bytes and "..."; odd bytes as '?'. */
    char longname[64];
    memset(longname, 'x', 50);
    longname[50] = 0;
    files_ops_question(FILES_Q_DELETE_ONE, longname, 1, 0, a, b, l);
    CHECK(strcmp(a, "Delete 'xxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxxx...' permanently?") == 0);
    files_ops_question(FILES_Q_DELETE_ONE, "caf\xe9\x01", 1, 0, a, b, l);
    CHECK(strcmp(a, "Delete 'caf?" "?' permanently?") == 0);     /* split: no trigraph sequence */
}

static void fo_deep_text(void)
{
    char t[FILES_OPS_LINE_MAX];
    files_ops_deep_text(0, t);
    CHECK(strcmp(t, "This folder is nested too deeply (more than 64 levels) (0 items done).") == 0);
    files_ops_deep_text(1, t);
    CHECK(strcmp(t, "This folder is nested too deeply (more than 64 levels) (1 item done).") == 0);
    files_ops_deep_text(65, t);
    CHECK(strcmp(t, "This folder is nested too deeply (more than 64 levels) (65 items done).") == 0);
    files_ops_deep_text(4294967295u, t);                /* the longest: it fits the line */
    CHECK(strcmp(t, "This folder is nested too deeply (more than 64 levels) (4294967295 items done).") == 0);
}

static void fo_greyed(void)
{
    struct files_ops_state st = { 1, 0, 0, true, true, true, 0 };
    CHECK_EQ(files_ops_greyed(FILES_OPS_MENU_ITEM, &st), 0);
    /* 1.5 stage 15d (CHANGED: Copy as path is row 3, Paste 4, Rename 5,
     * Move to Trash 6, Properties 7; S13's 0x77, 0x51, 0x3A, 0x08) */
    st.selected = 0;            /* Open, Cut, Copy, Copy as path, Rename, Move to Trash, Properties */
    CHECK_EQ(files_ops_greyed(FILES_OPS_MENU_ITEM, &st), 0xEF);
    st.selected = 2;            /* Open, Rename, Properties */
    CHECK_EQ(files_ops_greyed(FILES_OPS_MENU_ITEM, &st), 0xA1);
    st = (struct files_ops_state){ 1, 0, 0, false, true, false, 0 };   /* read-only: Cut, Paste, Rename, Trash */
    CHECK_EQ(files_ops_greyed(FILES_OPS_MENU_ITEM, &st), 0x72);
    st = (struct files_ops_state){ 1, 0, 0, true, false, true, 0 };    /* no clipboard: Paste */
    CHECK_EQ(files_ops_greyed(FILES_OPS_MENU_ITEM, &st), 0x10);
    st = (struct files_ops_state){ 1, 0, 0, true, true, true, 1 };     /* 1.5 stage 15d: a protected folder: */
    CHECK_EQ(files_ops_greyed(FILES_OPS_MENU_ITEM, &st), 0x62);        /* Cut, Rename, Move to Trash */
    st = (struct files_ops_state){ 0, 0, 0, true, true, true, 0 };
    CHECK_EQ(files_ops_greyed(FILES_OPS_MENU_SPACE, &st), 0);
    st.writable = false;        /* New Folder, New File, Paste; never Show hidden files */
    CHECK_EQ(files_ops_greyed(FILES_OPS_MENU_SPACE, &st), 0x07);
    st = (struct files_ops_state){ 0, 0, 0, true, false, true, 0 };
    CHECK_EQ(files_ops_greyed(FILES_OPS_MENU_SPACE, &st), 0x04);
    st = (struct files_ops_state){ 1, 1, 3, true, false, true, 0 };
    CHECK_EQ(files_ops_greyed(FILES_OPS_MENU_TRASH_ITEM, &st), 0);
    st.restorable = 0;          /* an unknown original location: Restore */
    CHECK_EQ(files_ops_greyed(FILES_OPS_MENU_TRASH_ITEM, &st), 0x01);
    st.writable = false;        /* /home read-only: Restore, Delete permanently */
    CHECK_EQ(files_ops_greyed(FILES_OPS_MENU_TRASH_ITEM, &st), 0x03);
    st = (struct files_ops_state){ 2, 2, 3, true, false, true, 0 };     /* two: Properties */
    CHECK_EQ(files_ops_greyed(FILES_OPS_MENU_TRASH_ITEM, &st), 0x04);
    st = (struct files_ops_state){ 0, 0, 3, true, false, true, 0 };
    CHECK_EQ(files_ops_greyed(FILES_OPS_MENU_TRASH_SPACE, &st), 0);
    st.in_trash = 0;            /* an empty Trash: Restore all, Empty Trash */
    CHECK_EQ(files_ops_greyed(FILES_OPS_MENU_TRASH_SPACE, &st), 0x03);
    st = (struct files_ops_state){ 0, 0, 3, false, false, true, 0 };
    CHECK_EQ(files_ops_greyed(FILES_OPS_MENU_TRASH_SPACE, &st), 0x03);
    /* 1.5 stage 15b: Files space's Refresh (row 3) never greyed; the Trash
     * icon's Empty Trash. 1.6a D2 (CHANGED): the desktop menu (View, Sort
     * by, Refresh, Paste, New, Open Console, About Madire OS): Paste alone;
     * its New child menu (Folder, File). */
    st = (struct files_ops_state){ 0, 0, 0, false, false, false, 0 };
    CHECK_EQ(files_ops_greyed(FILES_OPS_MENU_SPACE, &st) & 0x18, 0);
    CHECK_EQ(files_ops_greyed(FILES_OPS_MENU_DESKTOP, &st), 0x08);
    CHECK_EQ(files_ops_greyed(FILES_OPS_MENU_DESK_NEW, &st), 0x03);
    st = (struct files_ops_state){ 0, 0, 0, false, true, true, 0 };     /* a read-only Desktop folder: no Paste */
    CHECK_EQ(files_ops_greyed(FILES_OPS_MENU_DESKTOP, &st), 0x08);
    st = (struct files_ops_state){ 0, 0, 0, true, true, true, 0 };
    CHECK_EQ(files_ops_greyed(FILES_OPS_MENU_DESKTOP, &st), 0);
    CHECK_EQ(files_ops_greyed(FILES_OPS_MENU_DESK_NEW, &st), 0);
    st.clip = false;            /* no clipboard: Paste */
    CHECK_EQ(files_ops_greyed(FILES_OPS_MENU_DESKTOP, &st), 0x08);
    st = (struct files_ops_state){ 3, 0, 2, true, false, true, 0 };
    CHECK_EQ(files_ops_greyed(FILES_OPS_MENU_DESK_TRASH, &st), 0);
    st.in_trash = 0;            /* an empty Trash: Empty Trash; Open never */
    CHECK_EQ(files_ops_greyed(FILES_OPS_MENU_DESK_TRASH, &st), 0x02);
    st = (struct files_ops_state){ 0, 0, 2, false, false, false, 0 };     /* /home read-only */
    CHECK_EQ(files_ops_greyed(FILES_OPS_MENU_DESK_TRASH, &st), 0x02);
}

/* 1.5 stage 14b: drag and drop's rules (notes (14), (15)): every refusal,
 * in its order, and what a drop does. The items: "a.txt" and the folder
 * "Work" of /home/user. */
static const char *const fo_drag_names[2] = { "a.txt", "Work" };

static const char *fo_drag_name(void *ctx, uint32_t i, uint32_t *len)
{
    (void)ctx;
    *len = (uint32_t)strlen(fo_drag_names[i]);
    return fo_drag_names[i];
}

static enum files_drop fo_drop(enum files_drop_target t, const char *to, uint32_t n, bool ctrl, bool same, bool src_w,
                               bool dst_w, bool trash, enum files_drop_why *why)
{
    struct files_drop_in in = { t, "/home/user", 10, to, to ? (uint32_t)strlen(to) : 0, n, fo_drag_name, 0, ctrl, same,
                                src_w, dst_w, trash, false };
    return files_ops_drop(&in, why);
}

static void fo_drop_rules(void)
{
    enum files_drop_why w;
    /* a move, a copy (Ctrl, another filesystem), the Trash */
    CHECK_EQ(fo_drop(FILES_DT_FOLDER, "/home/user/Documents", 2, false, true, true, true, false, &w), FILES_DROP_MOVE);
    CHECK_EQ(w, FILES_DW_OK);
    CHECK_EQ(fo_drop(FILES_DT_FOLDER, "/home/user/Documents", 2, true, true, true, true, false, &w), FILES_DROP_COPY);
    CHECK_EQ(fo_drop(FILES_DT_FOLDER, "/tmp", 2, false, false, true, true, false, &w), FILES_DROP_COPY);
    CHECK_EQ(fo_drop(FILES_DT_TRASH, 0, 2, false, true, true, true, false, &w), FILES_DROP_TRASH);
    CHECK_EQ(fo_drop(FILES_DT_TRASH, 0, 2, true, true, true, true, false, &w), FILES_DROP_TRASH);  /* Ctrl ignored */
    /* the refusals */
    CHECK_EQ(fo_drop(FILES_DT_FOLDER, "/home/user/Work", 2, false, true, true, true, false, &w), FILES_DROP_NO);
    CHECK_EQ(w, FILES_DW_ITSELF);           /* onto itself */
    CHECK_EQ(fo_drop(FILES_DT_FOLDER, "/home/user/Work/Old/2026", 2, true, true, true, true, false, &w), FILES_DROP_NO);
    CHECK_EQ(w, FILES_DW_ITSELF);           /* into its own subfolder, even as a copy */
    CHECK_EQ(fo_drop(FILES_DT_FOLDER, "/home/user/Workshop", 2, false, true, true, true, false, &w), FILES_DROP_MOVE);
    CHECK_EQ(w, FILES_DW_OK);               /* a name that only starts like the item's */
    CHECK_EQ(fo_drop(FILES_DT_FOLDER, "/home/user", 2, false, true, true, true, false, &w), FILES_DROP_NO);
    CHECK_EQ(w, FILES_DW_HERE);             /* the items' own folder */
    CHECK_EQ(fo_drop(FILES_DT_FILE, 0, 2, false, true, true, true, false, &w), FILES_DROP_NO);
    CHECK_EQ(w, FILES_DW_NOT_FOLDER);       /* onto a file (or a link) */
    CHECK_EQ(fo_drop(FILES_DT_NONE, 0, 2, false, true, true, true, false, &w), FILES_DROP_NO);
    CHECK_EQ(w, FILES_DW_NOWHERE);          /* empty space, This PC, outside the window */
    CHECK_EQ(fo_drop(FILES_DT_FOLDER, "/home/user/Documents", 2, false, true, true, false, false, &w), FILES_DROP_NO);
    CHECK_EQ(w, FILES_DW_READONLY);         /* a read-only place */
    CHECK_EQ(fo_drop(FILES_DT_FOLDER, "/home/user/Documents", 2, true, true, true, false, false, &w), FILES_DROP_NO);
    CHECK_EQ(w, FILES_DW_READONLY);         /* ... even as a copy */
    CHECK_EQ(fo_drop(FILES_DT_TRASH, 0, 2, false, true, false, false, false, &w), FILES_DROP_NO);
    CHECK_EQ(w, FILES_DW_READONLY);         /* the Trash from a read-only folder */
    CHECK_EQ(fo_drop(FILES_DT_FOLDER, "/home/user/Documents", 2, false, true, false, true, false, &w), FILES_DROP_NO);
    CHECK_EQ(w, FILES_DW_SOURCE_RO);        /* a move out of a read-only folder */
    CHECK_EQ(fo_drop(FILES_DT_FOLDER, "/tmp", 2, false, false, false, true, false, &w), FILES_DROP_COPY);
    CHECK_EQ(w, FILES_DW_OK);               /* ... but a copy elsewhere is fine */
    CHECK_EQ(fo_drop(FILES_DT_FOLDER, "/home/user/Documents", 2, false, true, true, true, true, &w), FILES_DROP_NO);
    CHECK_EQ(w, FILES_DW_FROM_TRASH);       /* out of the Trash */
    CHECK_EQ(fo_drop(FILES_DT_TRASH, 0, 2, false, true, true, true, true, &w), FILES_DROP_NO);
    CHECK_EQ(w, FILES_DW_FROM_TRASH);
    CHECK_EQ(fo_drop(FILES_DT_FOLDER, "/home/user/Documents", 0, false, true, true, true, false, &w), FILES_DROP_NO);
    CHECK_EQ(w, FILES_DW_NOWHERE);          /* nothing dragged */
    /* the folder "/" as the items' folder joins without a second '/' */
    struct files_drop_in root = { FILES_DT_FOLDER, "/", 1, "/Work/x", 7, 2, fo_drag_name, 0, false, true, true, true,
                                  false, false };
    CHECK_EQ(files_ops_drop(&root, &w), FILES_DROP_NO);
    CHECK_EQ(w, FILES_DW_ITSELF);
    CHECK(strcmp(files_ops_drop_word(FILES_DROP_COPY), "copy") == 0);
    CHECK(strcmp(files_ops_drop_why_word(FILES_DW_ITSELF), "into itself") == 0);
    CHECK(strcmp(files_ops_drop_why_word(FILES_DW_FROM_TRASH), "from the Trash") == 0);
}

/* 1.5 stage 14b: at most 64 items a drag; 65 are refused before anything
 * else (Files shows "Only 64 items can be dragged at once."). */
static void fo_drag_limit(void)
{
    enum files_drop_why w;
    CHECK_EQ(FILES_DRAG_MAX, 64u);
    struct files_drop_in in = { FILES_DT_FOLDER, "/home/user", 10, "/home/user/Documents", 20, 64, 0, 0, false, true,
                                true, true, false, false };
    CHECK_EQ(files_ops_drop(&in, &w), FILES_DROP_MOVE);     /* no names: nothing is inside itself */
    in.n = 65;
    CHECK_EQ(files_ops_drop(&in, &w), FILES_DROP_NO);
    CHECK_EQ(w, FILES_DW_TOO_MANY);
    in.from_trash = true;
    CHECK_EQ(files_ops_drop(&in, &w), FILES_DROP_NO);
    CHECK_EQ(w, FILES_DW_TOO_MANY);         /* the limit before everything */
}

/* 1.5 stage 15d (the owner's bug report): a drag holding a protected
 * folder copies (Ctrl, another filesystem) but never moves or goes to the
 * Trash; the checks before it (here, into itself, read-only) come first. */
static void fo_drop_protected(void)
{
    enum files_drop_why w;
    struct files_drop_in in = { FILES_DT_FOLDER, "/home/user", 10, "/home/user/Desktop", 18, 1, 0, 0, false, true,
                                true, true, false, true };
    CHECK_EQ(files_ops_drop(&in, &w), FILES_DROP_NO);       /* a move: refused */
    CHECK_EQ(w, FILES_DW_PROTECTED);
    CHECK(strcmp(files_ops_drop_why_word(FILES_DW_PROTECTED), "protected") == 0);
    in.ctrl = true;                                         /* Ctrl: a copy */
    CHECK_EQ(files_ops_drop(&in, &w), FILES_DROP_COPY);
    CHECK_EQ(w, FILES_DW_OK);
    in.ctrl = false;
    in.same_fs = false;                                     /* another filesystem: a copy */
    CHECK_EQ(files_ops_drop(&in, &w), FILES_DROP_COPY);
    in.same_fs = true;
    in.target = FILES_DT_TRASH;                             /* the Trash: refused */
    CHECK_EQ(files_ops_drop(&in, &w), FILES_DROP_NO);
    CHECK_EQ(w, FILES_DW_PROTECTED);
    in.target = FILES_DT_FOLDER;
    in.dst_writable = false;                                /* a read-only target says so first */
    CHECK_EQ(files_ops_drop(&in, &w), FILES_DROP_NO);
    CHECK_EQ(w, FILES_DW_READONLY);
    in.dst_writable = true;
    in.to = "/home/user";                                   /* its own folder: here, first */
    in.to_len = 10;
    CHECK_EQ(files_ops_drop(&in, &w), FILES_DROP_NO);
    CHECK_EQ(w, FILES_DW_HERE);
    in.protected_src = false;                               /* the same drag without one: a move */
    in.to = "/home/user/Desktop";
    in.to_len = 18;
    CHECK_EQ(files_ops_drop(&in, &w), FILES_DROP_MOVE);
}

/* 1.5 stage 17 (note (19)(b)): a drop's target in Files' list or grid. */
static void fo_list_target(void)
{
    CHECK_EQ(files_ops_list_target(false, false, true, true), FILES_LT_ITEM);      /* a folder's row */
    CHECK_EQ(files_ops_list_target(false, false, true, false), FILES_LT_SHOWN);    /* a file's row */
    CHECK_EQ(files_ops_list_target(false, false, false, false), FILES_LT_SHOWN);   /* the empty space */
    CHECK_EQ(files_ops_list_target(false, true, true, true), FILES_LT_TRASH);      /* the Trash view, any row */
    CHECK_EQ(files_ops_list_target(false, true, false, false), FILES_LT_TRASH);
    CHECK_EQ(files_ops_list_target(true, false, false, false), FILES_LT_NONE);     /* This PC */
    CHECK_EQ(files_ops_list_target(true, true, true, true), FILES_LT_NONE);
    /* the folder shown, reached from another folder: a move; from itself: here */
    enum files_drop_why w = FILES_DW_OK;
    CHECK_EQ(fo_drop(FILES_DT_FOLDER, "/home/user/Pictures", 2, false, true, true, true, false, &w), FILES_DROP_MOVE);
    CHECK_EQ(w, FILES_DW_OK);
    CHECK_EQ(fo_drop(FILES_DT_FOLDER, "/home/user", 2, false, true, true, true, false, &w), FILES_DROP_NO);
    CHECK_EQ(w, FILES_DW_HERE);
}

int main(void)
{
    printf("files_ops unit tests\n");
    RUN(fo_drop_rules);
    RUN(fo_drag_limit);
    RUN(fo_drop_protected);         /* 1.5 stage 15d */
    RUN(fo_list_target);            /* 1.5 stage 17 */
    RUN(fo_trashable);
    RUN(fo_into_itself);
    RUN(fo_parent_and_name);
    RUN(fo_location);
    RUN(fo_date);
    RUN(fo_questions);
    RUN(fo_deep_text);
    RUN(fo_greyed);
    return unit_report("files_ops");
}
