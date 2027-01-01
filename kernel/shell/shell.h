#ifndef MADIRE_SHELL_SHELL_H
#define MADIRE_SHELL_SHELL_H

/*
 * Command shell core: parses a line and runs one of the built-in commands
 * (help, clear, version, uptime, mem, cpu, echo; ps when the context has
 * threads, 0.9; history, uname, hostname, date, dmesg, reboot, "help
 * <command>" and "<command> --help" when it has extras, 0.9.1; run, and
 * the processes in "ps", when it has procs, 0.11; prompt, alias, unalias,
 * help sections and "Did you mean" suggestions when it has state, 0.12;
 * set, unset, export, env, sleep, presskey, time and "kill -y" when it also
 * has a session, 0.12 stage 2; pwd, cd, ls, mkdir, rmdir, touch, stat and
 * cat, the help section "files" and the Live line of "version" when it has
 * files, 1.0 stage 8; rm, cp, mv, df, du and "> file" / ">> file" when it
 * also has storage, 1.0 stage 9).
 *
 * Pure module: every value it prints comes from a read-only shell_context
 * filled in by the caller, and all output goes through a shell_output
 * sink, so every command's exact output is unit-tested on the host
 * (tests/unit/test_shell.c). It never touches the screen or hardware.
 */

#include <stdbool.h>
#include <stdint.h>
#include "kernel/memory/heap.h"
#include "kernel/memory/memory.h"
#include "kernel/memory/paging.h"
#include "kernel/console/history.h"
#include "kernel/shell/cpuinfo.h"

/* 0.9.1: what the extra commands read (see shell_context.extras). */
struct shell_extras {
    const char *hostname;                   /* "hostname", "uname -a" */
    bool rtc_ok;                            /* "date": the RTC was read and valid */
    char date_text[20];                     /* "YYYY-MM-DD HH:MM:SS" (rtc_format) */
    const char *log;                        /* "dmesg": a snapshot of the kernel */
    uint32_t log_len;                       /*   log, oldest first (logbuf_copy) */
    bool log_wrapped;                       /*   older text was overwritten */
    const struct history *history;          /* "history" */
};

/* 0.9: one row of "ps" (a kernel thread). */
struct shell_thread {
    int32_t tid;
    const char *state;                      /* "running", "ready", "blocked", ... */
    uint64_t ticks;                         /* timer ticks it has run */
    uint32_t stack_peak;                    /* bytes, high-water mark */
    uint32_t stack_size;
    const char *name;
};

/* 0.11: one row of the process part of "ps". */
struct shell_process {
    int32_t pid;
    const char *state;                      /* "running" or "ended" */
    int32_t tid;
    const char *name;
};

/* 0.11: what "start" returns when it did not start a process. */
#define SHELL_RUN_NO_PROGRAM (-1)           /* no program module of that name */
#define SHELL_RUN_FAILED     (-2)           /* no free process slot or thread */
#define SHELL_RUN_TOO_BIG    (-3)           /* 1.0 stage 7: the start block would not fit (E2BIG) */

/* 0.11: user programs (see shell_context.procs). */
struct shell_procs {
    const struct shell_process *rows;       /* for "ps", after the threads */
    uint32_t count;
    /* Starts program module argv[0] with its arguments argv[0..argc-1]
     * and (1.0 stage 7) the environment env_names[i] '=' env_values[i];
     * returns the process ID (> 0) or one of SHELL_RUN_*. For a foreground
     * run the caller waits for the process after shell_execute returns
     * SHELL_RUN. */
    int32_t (*start)(void *ctx, int argc, char **argv, uint32_t envc,
                     const char *const *env_names, const char *const *env_values,
                     bool background);
    /* 0.11 stage 4b: "kill <pid>" asks first. The shell hands over the
     * process to end; the caller ends it only if the answer is "yes". */
    void (*ask_kill)(void *ctx, int32_t pid);
    void *ctx;
};

/* 0.12: the shell's own changeable state (see shell_context.state). */
#define SHELL_PROMPT_WIDTH      8           /* the prompt fills 8 columns */
#define SHELL_PROMPT_DEFAULT    "madire> "
#define SHELL_ALIAS_MAX         16          /* aliases at most */
#define SHELL_ALIAS_NAME_MAX    15          /* [a-z0-9_]{1,15} */
#define SHELL_ALIAS_VALUE_MAX   63          /* characters */

struct shell_alias {
    char name[SHELL_ALIAS_NAME_MAX + 1];
    char value[SHELL_ALIAS_VALUE_MAX + 1];
};

struct shell_state {
    char prompt[SHELL_PROMPT_WIDTH + 1];    /* always 8 characters, padded */
    struct shell_alias aliases[SHELL_ALIAS_MAX];    /* sorted by name */
    uint32_t alias_count;
};

/* The default prompt and no aliases. */
void shell_state_init(struct shell_state *s);

/* 0.12 stage 2: shell variables and the console's waits (see
 * shell_context.session). */
#define SHELL_VAR_MAX           32          /* variables at most */
#define SHELL_VAR_NAME_MAX      16          /* [A-Za-z_][A-Za-z0-9_]{0,15} */
#define SHELL_VAR_VALUE_MAX     63          /* characters */
#define SHELL_SLEEP_MAX         3600        /* seconds; "sleep" takes 1-3600 */

struct shell_var {
    char name[SHELL_VAR_NAME_MAX + 1];
    char value[SHELL_VAR_VALUE_MAX + 1];
    bool exported;                          /* "export": listed by "env" */
};

struct shell_session {
    struct shell_var vars[SHELL_VAR_MAX];   /* sorted by name, byte order */
    uint32_t var_count;
    /* Set by every shell_execute, for the console: */
    uint32_t sleep_seconds;                 /* SHELL_SLEEP: how long */
    bool timed;                             /* "time": the console prints the
                                             * time line (shell_time_line) once
                                             * the command is done, before the
                                             * next prompt */
};

/* No variables, nothing pending. */
void shell_session_init(struct shell_session *s);

/* 0.12 stage 2: "time: 250 ticks (2.50 s)" (hz 0: the ticks only). `out`
 * holds at least SHELL_TIME_LINE_MAX bytes; no newline. */
#define SHELL_TIME_LINE_MAX 64
void shell_time_line(char *out, uint64_t ticks, uint32_t hz);

/* 0.12 stage 2: what the console prints when a wait ends early. */
#define SHELL_PRESSKEY_TEXT         "Press any key to continue..."
#define SHELL_SLEEP_CANCELLED       "sleep: cancelled."
#define SHELL_PRESSKEY_CANCELLED    "presskey: cancelled."

/*
 * 1.0 stage 8: the file commands (see shell_context.files): pwd, cd, ls,
 * mkdir, rmdir, touch, stat and cat, in the help section "files". The
 * console reaches the filesystem through these calls, each one bounded
 * piece of work under the VFS lock (kernel/console/console.c); the shell
 * only words the results. Each returns 0 (or a count) or -FS_E...
 * (kernel/fs/fs_errno.h). Paths are the typed words: relative ones start
 * at the shell's own current folder.
 */
#define SHELL_FT_FILE   1
#define SHELL_FT_DIR    2
#define SHELL_NAME_MAX  255                 /* a name's bytes (NAME_MAX) */
#define SHELL_LS_BATCH  16                  /* entries per list_next call */
#define SHELL_PATH_MAX  4096                /* PATH_MAX, the NUL included */

struct shell_finfo {
    uint32_t type;                          /* SHELL_FT_* */
    uint32_t pages;                         /* files: the index page included */
    uint32_t nlink;                         /* 1 for a file, 2 + subfolders for a folder; 0 once removed */
    uint32_t mode;                          /* the permission bits stored */
    uint64_t size, ino;
    int64_t atime, mtime, ctime;            /* seconds since 1970 (no time zone) */
    char name[SHELL_NAME_MAX + 1];          /* list_next only: the entry's name */
};

struct shell_files {
    /* The current folder's path with its NUL into buf: its length with the
     * NUL, -FS_ENOENT (removed) or -FS_ENAMETOOLONG. */
    int64_t (*cwd_path)(void *ctx, char *buf, uint32_t size);
    bool (*cwd_removed)(void *ctx);         /* the current folder has no name left */
    int (*chdir)(void *ctx, const char *path);
    int (*stat)(void *ctx, const char *path, struct shell_finfo *out);
    int (*mkdir)(void *ctx, const char *path);
    int (*rmdir)(void *ctx, const char *path);
    int (*touch)(void *ctx, const char *path);  /* creates an empty file or sets its times */
    /* ls: list_open holds the folder at path (-FS_ENOTDIR for a file);
     * list_next copies up to max entries from *cursor on (creation order)
     * and moves *cursor past them: the count (0 at the end) or -FS_ENOENT
     * (the folder was removed); list_close gives the folder back. */
    int (*list_open)(void *ctx, const char *path);
    int (*list_next)(void *ctx, uint64_t *cursor, struct shell_finfo *rows, uint32_t max);
    void (*list_close)(void *ctx);
    /* cat: holds the file at path for the console's chunk loop (-FS_EISDIR
     * for a folder); the console reads and prints it after SHELL_CAT. */
    int (*cat_open)(void *ctx, const char *path);
    void *ctx;
    /* 1.5 stage 15d (the owner's bug report; files_core.h's protected
     * folders): path names a protected folder (a mount point, /home/user
     * and its standard folders, the Trash's storage and its parents; "/"
     * keeps the commands' own refusals): rm and rmdir refuse it ("<cmd>:
     * '<path>' is a system folder and can't be deleted."), mv refuses to
     * move it ("... moved.") or to put a folder in its place ("...
     * replaced."). May be null (none). */
    bool (*is_protected)(void *ctx, const char *path);
};

/* "cat"'s text, one chunk at a time: bytes outside 0x20-0x7E but '\n' are
 * shown as '?', and lines are cut at 79 characters. shell_cat_end prints a
 * last line that had no newline. */
#define SHELL_CAT_WIDTH 79
struct shell_output;
struct shell_cat {
    char line[SHELL_CAT_WIDTH + 2];
    uint32_t n;
};
void shell_cat_init(struct shell_cat *s);
void shell_cat_put(struct shell_cat *s, const uint8_t *bytes, uint32_t len,
                   const struct shell_output *o);
void shell_cat_end(struct shell_cat *s, const struct shell_output *o);
/* 1.4 stage 8: a read that failed during cat (err < 0, e.g. -FS_EIO from
 * the disk): "cat: '<path>': I/O error." as an error line, after the text
 * printed so far (shell_cat_end first). */
void shell_cat_error(const char *path, int err, const struct shell_output *o);

#define SHELL_CAT_CANCELLED     "cat: cancelled."

/* "YYYY-MM-DD HH:MM:SS" (19 characters and a NUL) for seconds since 1970
 * (no time zone; a negative time is shown as 1970-01-01 00:00:00). */
void shell_date(int64_t seconds, char out[20]);

/* The Live label (D6): the console's lines, and version's second line. */
#define SHELL_LIVE_LINE1    "Live mode: files are kept in memory only."
#define SHELL_LIVE_LINE2    "Nothing is saved: all files are lost when the computer restarts."
#define SHELL_LIVE_VERSION  "Live mode (files in memory only)"

/* 1.4 stage 12: the Disk-mode labels (docs/plans/1.4.md, C10, for /home):
 * the console's two lines and version's second line, read-write and
 * read-only; the shell's start folder and "cd" alone in Disk mode (C11). */
#define SHELL_DISK_LINE1      "Disk mode: files in /home are saved on the disk."
#define SHELL_DISK_LINE2      "Files elsewhere (such as /tmp) are lost when the computer restarts."
#define SHELL_DISK_VERSION    "Disk mode (/home is saved on the disk)"
#define SHELL_DISKRO_LINE1    "Disk mode: /home is on the disk, read-only."
#define SHELL_DISKRO_LINE2    "Nothing is saved: changes are lost when the computer restarts."
#define SHELL_DISKRO_VERSION  "Disk mode (/home is read-only)"
#define SHELL_HOME_DISK       "/home/user"
#define SHELL_MV_EXDEV        "mv: cannot move between filesystems (copy, then remove)."

/*
 * 1.0 stage 9: rm, cp, mv, df, du and output redirection (see
 * shell_context.storage, which needs files too). As in stage 8, every call
 * is bounded work under the VFS lock in the console (kernel/console/
 * console.c); the shell only words the results. Each returns 0 (or a
 * count) or -FS_E... (kernel/fs/fs_errno.h).
 */
struct shell_dfinfo {
    uint32_t nodes, max_nodes;              /* nodes in use (the root included), the limit */
    uint32_t pages, budget;                 /* file pages in use (index pages included), the budget */
};

struct shell_du {
    uint64_t pages, files, folders;         /* under the path (a folder itself not counted) */
    /* 1.4 stage 12: the KiB the files and folders on the disk really use
     * (ext2's blocks); their pages are not in `pages`. disk: something on
     * the disk was counted. */
    uint64_t kib;
    bool disk;
};

struct shell_storage {
    int (*unlink)(void *ctx, const char *path);         /* a file's name removed */
    int (*rename)(void *ctx, const char *from, const char *to);
    /* cp: holds the file at from, creates the file at to (mode 0644) or
     * empties it, and holds its write mark; *size: from's size. The
     * console copies it, a chunk at a time, after SHELL_COPY. */
    int (*copy_open)(void *ctx, const char *from, const char *to, uint64_t *size);
    void (*df)(void *ctx, struct shell_dfinfo *out);    /* one hold */
    /* du: du_open counts a file at once, or holds a folder; du_next counts
     * at most 16 more entries: 1 while some are left, 0 at the end, or
     * -FS_ENOENT (a folder was removed meanwhile); du_close gives it back. */
    int (*du_open)(void *ctx, const char *path, struct shell_du *t);
    int (*du_next)(void *ctx, struct shell_du *t);
    void (*du_close)(void *ctx);
    /* Output redirection: out_open creates the file at path (mode 0644),
     * or empties it (append false) or keeps it (append true), and holds
     * its write mark; out_write writes at most 4096 bytes in one hold, at
     * the end of what it wrote before (the file's end for append): the
     * count (a short one at a limit) or the error with nothing written;
     * out_close gives the file back; out_is: path names the open file. */
    int (*out_open)(void *ctx, const char *path, bool append);
    int64_t (*out_write)(void *ctx, const uint8_t *buf, uint32_t len);
    void (*out_close)(void *ctx);
    bool (*out_is)(void *ctx, const char *path);
    void *ctx;
};

/* How a copy ended: nothing when it was whole; else the reason (err, or
 * cancelled: "cp: cancelled.") and what the target holds. */
void shell_copy_end(const char *to, uint64_t done, uint64_t size, int err, bool cancelled,
                    const struct shell_output *o);

/* "cat" with its output in a file: after SHELL_CAT the console writes the
 * file's bytes as they are (shell_redirect_raw: false once writing has
 * stopped at a limit) and ends it with shell_redirect_end (the file given
 * back, any limit reported). */
bool shell_redirect_active(void);
bool shell_redirect_raw(const uint8_t *bytes, uint32_t len);
void shell_redirect_end(void);

#define SHELL_CP_CANCELLED  "cp: cancelled."

/* 1.2 stage 10b: what "display" shows (read only; decision 16). */
struct shell_display {
    bool framebuffer;           /* the console is on a framebuffer; else VGA text */
    uint32_t width, height, bpp;
    uint32_t scale;             /* percent: 100, 125, 150 or 200 */
    uint32_t cell_w, cell_h;    /* the console font's cell, in pixels */
};

/* 1.6a S4b: "theme": the desktop's colours, Dark or Light. */
struct shell_theme {
    bool (*light)(void);        /* Light in use (or asked for)? */
    bool (*set)(bool light);    /* false: no desktop on the screen, nothing changed */
    bool (*kept)(void);         /* 1.6a S4c-2: the theme in use is saved: the next start shows it too */
};

/* 1.4 stage 10: "sync" (docs/plans/1.4.md, C12, D19): a full save of the
 * disk's changed files. sync returns one of these, with *blocks the
 * filesystem blocks written. */
enum shell_sync_end {
    SHELL_SYNC_SAVED,
    SHELL_SYNC_NO_DISK,         /* Live mode */
    SHELL_SYNC_READONLY,        /* /home is read-only: nothing to save */
    SHELL_SYNC_FAILED,          /* a disk write failed: /home is read-only now */
};

/* 1.4 stage 12: what "disk", "df", "version", "cd" and the start folder
 * need to know (docs/plans/1.4.md, C10-C12). */
enum shell_disk_mode {
    SHELL_DISK_LIVE,            /* nothing mounted on /home */
    SHELL_DISK_RW,              /* Disk mode */
    SHELL_DISK_RO,              /* Disk mode, read-only */
};

struct shell_disk_info {
    enum shell_disk_mode mode;
    /* df's second block (mode not LIVE): the volume on /home */
    char label[17];
    uint32_t disk, partition, block_size;
    uint64_t blocks, blocks_free, inodes, inodes_free;
    /* "disk": the boot's findings (the Storage: line). controller false:
     * no AHCI controller. has_disk false: summary says why no disk is used
     * ("AHCI 00:05.0, no disk (Live mode)"). has_disk: the rows; use is the
     * Storage: line's end when nothing is mounted ("read only, not mounted:
     * ...") */
    bool controller, has_disk, more_disks;
    const char *summary, *where, *model, *size, *table, *guard, *use;
    uint32_t port;
};

struct shell_disk {
    enum shell_sync_end (*sync)(void *ctx, uint64_t *blocks);
    void *ctx;
    /* 1.4 stage 12, optional: when set, "sync" and "disk" are in the help
     * lists (section files, after "du"), "disk" exists, "version" and the
     * Disk-mode texts follow info's mode, "cd" alone goes to /home/user in
     * Disk mode, "df" adds the disk's block and "du" its KiB. NULL leaves
     * every output exactly as in stage 10. */
    void (*info)(void *ctx, struct shell_disk_info *out);
    /* Optional (with info): true when path (from the current folder) is on
     * the disk, so a full disk or a file at its size limit gets the disk's
     * words, not the RAM budget's. */
    bool (*on_disk)(void *ctx, const char *path);
};

struct shell_context {
    const char *version;                    /* e.g. "0.5" */
    bool timer_ok;                          /* timer verified at boot */
    uint32_t timer_hz;
    uint32_t uptime_seconds;
    uint64_t ticks;
    const struct memory_stats *mem;         /* figures from boot (0.3) */
    uint32_t free_pages_now;
    uint32_t page_size;
    const struct cpu_info *cpu;
    uint32_t cr0;
    uint64_t efer;                          /* 0.7: EFER MSR (0 = not read); LMA
                                             * picks the 64-bit wording of "cpu"
                                             * and "version" */
    /* 0.6, optional: when set, "mem" adds a paging and a kernel-heap
     * section; NULL leaves the 0.5 output exactly as it was. */
    const struct paging_stats *paging;
    const struct heap_stats *heap;          /* arena_bytes == 0: heap disabled */
    /* 0.8, optional: when stack_size is set, "mem" adds the kernel stack's
     * high-water mark (bytes used at the deepest point so far). */
    uint32_t stack_size;
    uint32_t stack_peak;
    /* 0.9, optional: when `threads` is set, "help" also lists "ps", which
     * shows these threads. NULL leaves every command's output (and "help")
     * exactly as before, and "ps" is then an unknown command. */
    const struct shell_thread *threads;
    uint32_t thread_count;
    /* 0.9.1, optional: when set, the commands history, uname, hostname,
     * date, dmesg and reboot exist and "help" lists them after the others;
     * "help <command>" and "<command> --help" show one command's purpose
     * and usage. NULL leaves every output exactly as before ("help x" is a
     * usage error, the new names are unknown commands). */
    const struct shell_extras *extras;
    /* 0.11, optional: when set, "run" and "kill" exist ("help" lists them
     * last), "ps"
     * adds the processes after the thread table (which stays exactly as
     * before) and its help says "Show threads and processes". NULL leaves
     * every output exactly as before. */
    const struct shell_procs *procs;
    /* 0.12, optional (the full shell): when set, "prompt", "alias" and
     * "unalias" exist ("help" lists them last, then the section names),
     * "help <section>" shows one section, an alias's name is replaced by
     * its value (the first word only, one level), and an unknown command or
     * help name adds "Did you mean: ...?". NULL leaves every output exactly
     * as before. The commands change this state; nothing else does. */
    struct shell_state *state;
    /* 0.12 stage 2, optional (the full shell, with state): when set, "set",
     * "unset", "export", "env", "sleep", "presskey" and "time" exist
     * ("help" lists them after "unalias", all in the shell section), and
     * "kill" also takes -y (no question; its usage becomes "kill [-y]
     * <pid>"). NULL leaves every output exactly as before. */
    struct shell_session *session;
    /* 1.0 stage 8, optional (the filesystem booted): when set, "pwd",
     * "cd", "ls", "mkdir", "rmdir", "touch", "stat" and "cat" exist ("help"
     * lists them after "time", in the section "files") and "version" adds
     * the Live mode line. NULL leaves every output exactly as before. */
    const struct shell_files *files;
    /* 1.0 stage 9, optional (with files): when set, "rm", "cp", "mv", "df"
     * and "du" exist ("help" lists them after "cat", in the section
     * "files"), and a line may send a command's output to a file with ">"
     * or ">>" as separate words. NULL leaves every output exactly as before
     * (">" is then an ordinary word). */
    const struct shell_storage *storage;
    /* 1.2 stage 10b, optional: when set, "display" exists ("help" lists it
     * after "reboot", in the section "system") and shows the screen's mode
     * and scale, or VGA text. NULL leaves every output exactly as before. */
    const struct shell_display *display;
    /* 1.4 stage 10, optional: when set, "sync" exists (SYSTEM: "Save
     * changed files to the disk"; "sync --help" and "help sync" work). It
     * is NOT in the help lists until 1.4 stage 12 adds it there with
     * "disk" (the owner's decision; docs/plans/1.4.md, G2), so every
     * "help" output is unchanged. Its lines: "sync: N blocks saved.",
     * "sync: nothing to save.", "sync: no disk in use (Live mode).",
     * "sync: /home is read-only; nothing to save." and "sync: the disk
     * could not be written; /home is read-only now.". NULL leaves every
     * output exactly as before ("sync" is an unknown command). 1.4 stage
     * 12: with disk->info, see struct shell_disk. */
    const struct shell_disk *disk;
    /* 1.5 stage 6, optional: when set, "poweroff" exists (SYSTEM: "Power
     * off the computer (asks first)"; usage "poweroff [-y]"; "help" lists
     * it after "reboot", in the section "system"). It prints "Power off
     * now? Type 'yes' to confirm:" and answers SHELL_POWEROFF, or with -y
     * answers SHELL_POWEROFF_NOW; the console does the rest. false leaves
     * every output exactly as before ("poweroff" is an unknown command). */
    bool power;
    /* 1.6a S4b, optional: when set, "theme" exists (SYSTEM: "Show or change
     * the theme: theme [light|dark]"; "help" lists it after "display", in
     * the section "system"). Its lines: "Theme: Dark." or "Theme: Light.",
     * after a change the same, with " (until the computer restarts)" when
     * it is not saved (1.6a S4c-2: kept; Live mode, a save that failed),
     * and "theme: the
     * desktop is not shown; nothing changed.". NULL leaves every output
     * exactly as before ("theme" is an unknown command). */
    const struct shell_theme *theme;
};

enum shell_text {
    SHELL_TEXT,
    SHELL_ERROR,
    SHELL_NOTE,         /* 1.0 stage 9: "Did you mean": shown as text, but never
                         * sent to a file */
};

struct shell_output {
    /* Called once per output line; text ends with '\n'. */
    void (*write)(void *ctx, const char *text, enum shell_text kind);
    void *ctx;
};

enum shell_result {
    SHELL_OK,
    SHELL_EMPTY,        /* blank line: nothing to do */
    SHELL_UNKNOWN,      /* no such command */
    SHELL_BAD_ARGS,     /* wrong number of arguments: usage printed */
    SHELL_TOO_MANY,     /* more than 8 words */
    SHELL_CLEAR,        /* "clear": the console must clear the screen */
    SHELL_REBOOT,       /* "reboot": the question was printed; the console
                         * restarts only if the next line is "yes" (0.9.1) */
    SHELL_RUN,          /* 0.11: "run" started a program in the foreground:
                         * no prompt until it ends (shell_end_line) */
    SHELL_KILL,         /* 0.11: "kill": the question was printed and the
                         * process handed to ask_kill; the console ends it
                         * only if the next line is "yes" */
    SHELL_KILL_NOW,     /* 0.12: "kill -y": the process was handed to ask_kill;
                         * the console ends it without asking */
    SHELL_SLEEP,        /* 0.12: "sleep": the console waits session->sleep_seconds
                         * (Ctrl+C cancels); no prompt until then */
    SHELL_PRESSKEY,     /* 0.12: "presskey": the text was printed; the console
                         * waits for one key press (Ctrl+C cancels) */
    SHELL_CAT,          /* 1.0 stage 8: "cat": the file is held (cat_open); the
                         * console prints it a chunk at a time (Ctrl+C
                         * cancels); no prompt until then */
    SHELL_ASK,          /* 1.0 stage 9: rm, cp or mv asked; the next line
                         * answers (shell_answer) */
    SHELL_COPY,         /* 1.0 stage 9: "cp" opened both files (copy_open); the
                         * console copies a chunk at a time (Ctrl+C cancels);
                         * no prompt until then */
    SHELL_POWEROFF,     /* 1.5 stage 6: "poweroff": the question was printed; the
                         * console powers off only if the next line is "yes"
                         * (shell_reboot_confirmed's rule) */
    SHELL_POWEROFF_NOW, /* 1.5 stage 6: "poweroff -y": the console powers off
                         * without asking */
};

/* 0.11: what the console prints after the kill question. */
#define SHELL_KILL_CANCELLED    "Kill cancelled."

/* 1.0 stage 9: the answer to rm's, cp's or mv's question (SHELL_ASK), the
 * line after it: exactly "yes" (as for reboot) does it (SHELL_COPY for cp:
 * the copy starts); anything else prints "Remove cancelled." ("Copy
 * cancelled.", "Move cancelled."). */
enum shell_result shell_answer(const char *answer, const struct shell_context *c,
                               const struct shell_output *o);

/* 0.11: how a program run from the console ended (proc_core.h's
 * enum proc_end, as an int so this header stays independent of it). */
enum shell_end {
    SHELL_END_EXIT = 0,         /* code: the status */
    SHELL_END_FAULT = 1,        /* code: the vector, or < 0: it could not be loaded */
    SHELL_END_KILLED = 2,
    SHELL_END_LOAD_FAILED = 3,
};

/* 0.11: the line shown when a program ends, at most 79 characters:
 *   [process 3 'hello' exited, status 0]
 *   [process 4 'spin' killed]
 *   [process 5 'nullptr' ended by #PF at 0x0000000000000000]
 * `mnemonic` names the exception ("#PF"); `address` is CR2 for a page
 * fault, otherwise RIP. `out` holds at least SHELL_END_LINE_MAX bytes. */
#define SHELL_END_LINE_MAX 96
void shell_end_line(char *out, int32_t pid, const char *name, enum shell_end end, int32_t code,
                    const char *mnemonic, uint64_t address);

/* 0.9.1: the reboot confirmation (the console prints these). */
#define SHELL_REBOOT_QUESTION   "Restart Madire OS now? Type 'yes' to confirm:"
#define SHELL_REBOOT_STARTING   "Restarting..."
#define SHELL_REBOOT_CANCELLED  "Restart cancelled."

/* 1.5 stage 6: the poweroff confirmation (docs/plans/1.5.md, C6b; the
 * console prints these, and "Saving files... done." in Disk mode). */
#define SHELL_POWEROFF_QUESTION  "Power off now? Type 'yes' to confirm:"
#define SHELL_POWEROFF_CANCELLED "Power off cancelled."

/* 0.9.1: true if `answer` confirms the reboot: exactly "yes", ignoring
 * spaces and tabs around it. 1.5 stage 6: the same rule for poweroff. */
bool shell_reboot_confirmed(const char *answer);

/* Runs one command line. The line is modified (split in place). */
enum shell_result shell_execute(char *line, const struct shell_context *c,
                                const struct shell_output *o);

/*
 * 1.1: Tab completion of command names (the console's Tab key). The names
 * are the built-in commands the context offers, from the same tables and
 * conditions as the command lookup (the file commands only with files);
 * aliases are not completed.
 */
#define SHELL_COMPLETE_ADD_MAX  16          /* characters one Tab may type */
#define SHELL_COMPLETE_WIDTH    79          /* a line of the match list fills 79 columns */

struct shell_completion {
    uint32_t count;                         /* the names that start with the prefix */
    bool no_room;                           /* something to add, but it does not fit */
    char add[SHELL_COMPLETE_ADD_MAX + 1];   /* what Tab types; "" for nothing */
};

/* The completion of `prefix` over names[0..n-1] (any order, no duplicates),
 * with room for `room` more characters on the line: one match -> the rest
 * of its name and a space; several -> what they all share past the prefix
 * (the longest common prefix). add is "" when there is no match, nothing to
 * add, or it does not fit in `room` (no_room; nothing is typed then). When
 * `list` is set and there are several matches, they are written to it in
 * byte order, two spaces apart, a line filling while the next name still
 * fits in SHELL_COMPLETE_WIDTH columns. Pure: for the unit tests. */
void shell_complete_names(const char *const *names, uint32_t n, const char *prefix, uint32_t room,
                          struct shell_completion *out, const struct shell_output *list);

/* The same over the commands the context offers. Its name list is static:
 * one caller at a time (the console, thread 0). */
void shell_complete(const struct shell_context *c, const char *prefix, uint32_t room,
                    struct shell_completion *out, const struct shell_output *list);

#endif
