/* Unit tests for 1.6a S4b of kernel/shell/shell.c: "theme" (docs/plans/
 * 1.6.md; the Design Guide, section 19). With the context's theme set,
 * "theme" shows the theme in use, "theme light" and "theme dark" ask for
 * one; any other word is a usage error and asks for nothing; while no
 * desktop shows, nothing changes and it says so; it has its help, is
 * listed in the section "system" after "display", completes with Tab and
 * is a built-in name for "alias". Without the theme, everything is exactly
 * as before (the other suites, whose contexts have none, prove that too). */
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include "kernel/shell/shell.h"
#include "tests/unit/unit.h"

static char out[8192];
static int errors;
static struct memory_stats mem;
static struct cpu_info cpu;
static struct shell_context ctx;
static struct shell_extras extras;
static struct shell_state st;
static struct shell_session ss;
static struct shell_display disp;
static struct history hist;

/* The desktop, as the kernel connects it: the theme asked for, whether it
 * shows, and the requests it got. */
static bool th_light, th_shown;
static int th_sets;

static bool fake_light(void)
{
    return th_light;
}

static bool fake_set(bool light)
{
    th_sets++;
    if (!th_shown)
        return false;
    th_light = light;
    return true;
}

/* 1.6a S4c-2: whether the change was saved (false: as in Live mode, all S4b had). */
static bool th_kept;

static bool fake_kept(void)
{
    return th_kept;
}

static const struct shell_theme theme_ops = { fake_light, fake_set, fake_kept };

static void capture(void *c, const char *text, enum shell_text kind)
{
    (void)c;
    if (kind == SHELL_ERROR)
        errors++;
    strncat(out, text, sizeof(out) - strlen(out) - 1);
}

static const struct shell_output sink = { capture, NULL };

static enum shell_result run(const char *cmd)
{
    static char line[512];
    strncpy(line, cmd, sizeof(line) - 1);
    line[sizeof(line) - 1] = '\0';
    out[0] = '\0';
    errors = 0;
    return shell_execute(line, &ctx, &sink);
}

static void reset(bool with_theme, bool shown)
{
    memset(&mem, 0, sizeof(mem));
    memset(&cpu, 0, sizeof(cpu));
    memset(&ctx, 0, sizeof(ctx));
    memset(&extras, 0, sizeof(extras));
    memset(&disp, 0, sizeof(disp));
    history_init(&hist);
    ctx.version = "1.6";
    ctx.mem = &mem;
    ctx.cpu = &cpu;
    ctx.page_size = 4096;
    extras.hostname = "madire";
    extras.history = &hist;
    ctx.extras = &extras;
    shell_state_init(&st);
    ctx.state = &st;
    shell_session_init(&ss);
    ctx.session = &ss;
    ctx.display = &disp;
    ctx.power = true;
    if (with_theme)
        ctx.theme = &theme_ops;
    th_light = false;
    th_shown = shown;
    th_sets = 0;
}

static void test_without_theme(void)
{
    reset(false, true);
    CHECK_EQ(run("theme"), SHELL_UNKNOWN);
    CHECK(strncmp(out, "Unknown command: theme. ", 24) == 0);
    CHECK_EQ(run("theme light"), SHELL_UNKNOWN);
    CHECK_EQ(run("help theme"), SHELL_UNKNOWN);
    CHECK_EQ(run("help"), SHELL_OK);
    CHECK(strstr(out, "theme") == NULL);
    CHECK_EQ(run("help system"), SHELL_OK);
    CHECK(strstr(out, "theme") == NULL);
    CHECK_EQ(run("alias theme echo x"), SHELL_OK);      /* no built-in of that name */
    CHECK_EQ(th_sets, 0);
}

static void test_show_and_change(void)
{
    reset(true, true);
    CHECK_EQ(run("theme"), SHELL_OK);
    CHECK(strcmp(out, "Theme: Dark.\n") == 0);
    CHECK_EQ(th_sets, 0);                               /* showing asks for nothing */
    CHECK_EQ(run("theme light"), SHELL_OK);
    CHECK(strcmp(out, "Theme: Light (until the computer restarts).\n") == 0);
    CHECK_EQ(th_sets, 1);
    CHECK(th_light);
    CHECK_EQ(run("theme"), SHELL_OK);
    CHECK(strcmp(out, "Theme: Light.\n") == 0);
    CHECK_EQ(run("theme light"), SHELL_OK);             /* the same again: the same answer */
    CHECK(th_light);
    CHECK_EQ(run("theme dark"), SHELL_OK);
    /* 1.6a S4c-2 (CHANGED, was "Theme: Dark."): a saved Light comes back
     * at the next start, so Dark that is not saved says so too. */
    CHECK(strcmp(out, "Theme: Dark (until the computer restarts).\n") == 0);
    CHECK(!th_light);
    CHECK_EQ(errors, 0);
}

/* 1.6a S4c-2: saved: the answer alone. */
static void test_kept(void)
{
    reset(true, true);
    th_kept = true;
    CHECK_EQ(run("theme light"), SHELL_OK);
    CHECK(strcmp(out, "Theme: Light.\n") == 0 && th_light);
    CHECK_EQ(run("theme dark"), SHELL_OK);
    CHECK(strcmp(out, "Theme: Dark.\n") == 0 && !th_light);
    CHECK_EQ(th_sets, 2);
    CHECK_EQ(errors, 0);
    th_kept = false;
}

/* Any other word, in any other case, or a second word: refused, and the
 * desktop is asked for nothing. */
static void test_refused(void)
{
    static const char *const bad[] = { "theme blue", "theme Light", "theme DARK", "theme ligh", "theme lights",
                                       "theme \"\"", "theme light dark", "theme light now" };
    reset(true, true);
    for (size_t i = 0; i < sizeof(bad) / sizeof(bad[0]); i++) {
        CHECK_EQ(run(bad[i]), SHELL_BAD_ARGS);
        CHECK(strcmp(out, "Usage: theme [light|dark]\n") == 0);
        CHECK_EQ(errors, 1);
    }
    CHECK_EQ(th_sets, 0);
    CHECK(!th_light);
}

static void test_no_desktop(void)
{
    reset(true, false);
    CHECK_EQ(run("theme light"), SHELL_OK);
    CHECK(strcmp(out, "theme: the desktop is not shown; nothing changed.\n") == 0);
    CHECK_EQ(errors, 1);
    CHECK_EQ(run("theme"), SHELL_OK);
    CHECK(strcmp(out, "Theme: Dark.\n") == 0);
}

static void test_help(void)
{
    static const char want[] = "theme: Show or change the theme: theme [light|dark]\nUsage: theme [light|dark]\n";
    reset(true, true);
    CHECK_EQ(run("help theme"), SHELL_OK);
    CHECK(strcmp(out, want) == 0);
    CHECK_EQ(run("theme --help"), SHELL_OK);
    CHECK(strcmp(out, want) == 0);
    CHECK_EQ(th_sets, 0);
    CHECK_EQ(run("help"), SHELL_OK);
    CHECK(strstr(out, "  display  theme\n") != NULL);
    CHECK_EQ(run("help system"), SHELL_OK);
    CHECK(strstr(out, "  display  Show the screen's mode and scale\n"
                      "  theme    Show or change the theme: theme [light|dark]\n") != NULL);
    const char *last = strstr(out, "  theme    ");
    CHECK(last != NULL && strchr(last, '\n') == out + strlen(out) - 1);
}

static void test_complete_alias(void)
{
    struct shell_completion c;
    reset(true, true);
    out[0] = '\0';
    shell_complete(&ctx, "th", 69, &c, &sink);
    CHECK_EQ(c.count, 1);
    CHECK(strcmp(c.add, "eme ") == 0);
    CHECK_EQ(run("alias theme echo x"), SHELL_BAD_ARGS);
    CHECK(strcmp(out, "alias: 'theme' is a built-in command.\n") == 0);
    CHECK_EQ(run("alias day theme light"), SHELL_OK);
    CHECK_EQ(run("day"), SHELL_OK);
    CHECK(th_light);
}

int main(void)
{
    printf("test_shell_theme16\n");
    RUN(test_without_theme);
    RUN(test_show_and_change);
    RUN(test_kept);
    RUN(test_refused);
    RUN(test_no_desktop);
    RUN(test_help);
    RUN(test_complete_alias);
    return unit_report("shell_theme16");
}
