/* Unit tests for kernel/settings/settings_core.c (1.6a S4c-2; docs/plans/
 * 1.6.md, C4 and R-26): the saved settings' file.
 *   - The defaults; every one of the 2 x 8 x 9 x 3 settings written and read
 *     back the same, in at most SETTINGS_FILE_MAX bytes; the file's text,
 *     byte for byte.
 *   - Every fault refused, with its own reason, and the settings given left
 *     as they were: too big, a zero byte, no last line feed, a line too
 *     long, a wrong first line, an unknown line, a line twice, a value that
 *     is not in its list (another case, a space, nothing), a line missing,
 *     the lines out of order; every cut of a good file refused.
 *   - A later version's file is known by its first line whatever follows
 *     it, and is the only one that may not be written over. */
#include <stdint.h>
#include <string.h>
#include "tests/unit/unit.h"
#include "kernel/settings/settings_core.c"

static const char good[] =
    "madire-settings 1\nmode=light\naccent=purple\nbackground=graphite\nglass=strong\n";

static struct settings got;

static enum settings_result parse(const char *t)
{
    settings_default(&got);
    got.accent = 77;                    /* no fault may change it */
    return settings_parse(t, (uint32_t)strlen(t), strlen(t), &got);
}

static void refused(const char *t, enum settings_result want)
{
    CHECK_EQ(parse(t), want);
    CHECK(got.accent == 77 && !got.light && got.background == 0 && got.glass == SETTINGS_MEDIUM);
    CHECK(settings_may_save(want) == (want != SETTINGS_E_LATER));
}

static void test_default(void)
{
    struct settings s, t;
    char buf[SETTINGS_FILE_MAX];
    settings_default(&s);
    CHECK(!s.light);
    CHECK_EQ(s.accent, SETTINGS_BLUE);
    CHECK_EQ(s.background, SETTINGS_WALLPAPER);
    CHECK_EQ(s.glass, SETTINGS_MEDIUM);
    uint32_t n = settings_format(&s, buf, sizeof(buf));
    static const char want[] = "madire-settings 1\nmode=dark\naccent=blue\nbackground=wallpaper\nglass=medium\n";
    CHECK_EQ(n, sizeof(want) - 1);
    CHECK(memcmp(buf, want, n) == 0);
    t = s;
    CHECK(settings_same(&s, &t));
    t.light = true;
    CHECK(!settings_same(&s, &t));
    t = s;
    t.accent = 1;
    CHECK(!settings_same(&s, &t));
    t = s;
    t.background = 1;
    CHECK(!settings_same(&s, &t));
    t = s;
    t.glass = 0;
    CHECK(!settings_same(&s, &t));
}

static void test_round_trip(void)
{
    char buf[SETTINGS_FILE_MAX];
    int bad = 0, all = 0;
    for (uint32_t i = 0; i < 2u * SETTINGS_ACCENTS * SETTINGS_BACKGROUNDS * SETTINGS_GLASSES; i++) {
        struct settings s = { i % 2u != 0, (uint8_t)(i / 2u % SETTINGS_ACCENTS),
                              (uint8_t)(i / 2u / SETTINGS_ACCENTS % SETTINGS_BACKGROUNDS),
                              (uint8_t)(i / 2u / SETTINGS_ACCENTS / SETTINGS_BACKGROUNDS) }, r;
        uint32_t n = settings_format(&s, buf, sizeof(buf));
        settings_default(&r);
        bad += !n || n > SETTINGS_FILE_MAX || settings_parse(buf, n, n, &r) != SETTINGS_OK || !settings_same(&s, &r);
        bad += settings_format(&s, buf, n) != n || settings_format(&s, buf, n - 1u) != 0;   /* room for it exactly */
        all++;
    }
    CHECK_EQ(bad, 0);
    CHECK_EQ(all, 432);
    CHECK_EQ(parse(good), SETTINGS_OK);
    CHECK(got.light);
    CHECK_EQ(got.accent, SETTINGS_PURPLE);
    CHECK_EQ(got.background, SETTINGS_GRAPHITE);
    CHECK_EQ(got.glass, SETTINGS_STRONG);
}

static void test_format_refused(void)
{
    char buf[SETTINGS_FILE_MAX];
    struct settings s;
    settings_default(&s);
    s.accent = SETTINGS_ACCENTS;
    CHECK_EQ(settings_format(&s, buf, sizeof(buf)), 0);
    settings_default(&s);
    s.background = SETTINGS_BACKGROUNDS;
    CHECK_EQ(settings_format(&s, buf, sizeof(buf)), 0);
    settings_default(&s);
    s.glass = SETTINGS_GLASSES;
    CHECK_EQ(settings_format(&s, buf, sizeof(buf)), 0);
    settings_default(&s);
    CHECK_EQ(settings_format(&s, buf, 0), 0);
}

static void test_size(void)
{
    static char big[2000];
    memset(big, 'a', sizeof(big));
    memcpy(big, good, sizeof(good) - 1);
    settings_default(&got);
    CHECK_EQ(settings_parse(big, SETTINGS_FILE_MAX, sizeof(big), &got), SETTINGS_E_BIG);
    CHECK_EQ(settings_parse(good, sizeof(good) - 1, SETTINGS_FILE_MAX + 1u, &got), SETTINGS_E_BIG);
    CHECK_EQ(settings_parse(good, sizeof(good) - 1, 0x100000000ull, &got), SETTINGS_E_BIG);
    CHECK(!got.light);
    /* Exactly the limit is read (and refused for what it holds). */
    CHECK_EQ(settings_parse(big, SETTINGS_FILE_MAX, SETTINGS_FILE_MAX, &got), SETTINGS_E_LONG);
    CHECK_EQ(settings_parse(good, sizeof(good) - 1, sizeof(good) - 1, &got), SETTINGS_OK);
}

static void test_faults(void)
{
    static const char zero[] = "madire-settings 1\nmode=da\0k\naccent=blue\nbackground=night\nglass=medium\n";
    settings_default(&got);
    CHECK_EQ(settings_parse(zero, sizeof(zero) - 1, sizeof(zero) - 1, &got), SETTINGS_E_NUL);
    refused("", SETTINGS_E_HEAD);
    refused("\n", SETTINGS_E_HEAD);
    refused("madire-settings\nmode=dark\n", SETTINGS_E_HEAD);
    refused("madire-settings \n", SETTINGS_E_HEAD);
    refused("madire-settings 1 \n", SETTINGS_E_HEAD);
    refused("madire-settings 1\r\n", SETTINGS_E_HEAD);
    refused("madire-settings x\n", SETTINGS_E_HEAD);
    refused("Madire-settings 1\n", SETTINGS_E_HEAD);
    refused("madire-desktop-layout 1\n", SETTINGS_E_HEAD);
    refused("mode=dark\naccent=blue\nbackground=night\nglass=medium\n", SETTINGS_E_HEAD);
#define H "madire-settings 1\n"
    refused(H "mode=dark\naccent=blue\nbackground=night\nglass=medium", SETTINGS_E_END);
    refused(H "mode=dark\naccent=blue\nbackground=night\nglass=medium\n\n", SETTINGS_E_KEY);
    refused(H "mode=dark\naccent=blue\nbackground=night\nglass=medium\nanimations=on\n", SETTINGS_E_KEY);
    refused(H "Mode=dark\n", SETTINGS_E_KEY);
    refused(H "mode\n", SETTINGS_E_KEY);
    refused(H " mode=dark\n", SETTINGS_E_KEY);
    refused(H "mode=dark\nmode=dark\n", SETTINGS_E_TWICE);
    refused(H "mode=dark\naccent=blue\nbackground=night\nglass=medium\nglass=medium\n", SETTINGS_E_TWICE);
    refused(H "mode=\n", SETTINGS_E_VALUE);
    refused(H "mode=Dark\n", SETTINGS_E_VALUE);
    refused(H "mode=dark \n", SETTINGS_E_VALUE);
    refused(H "mode=dar\n", SETTINGS_E_VALUE);
    refused(H "mode=dark\r\n", SETTINGS_E_VALUE);
    refused(H "mode=dark\naccent=red\n", SETTINGS_E_VALUE);
    refused(H "mode=dark\naccent=0\n", SETTINGS_E_VALUE);
    refused(H "mode=dark\naccent=blue\nbackground=black\n", SETTINGS_E_VALUE);
    refused(H "mode=dark\naccent=blue\nbackground=night\nglass=off\n", SETTINGS_E_VALUE);
    refused(H "mode=dark\naccent=blue\nbackground=night\n", SETTINGS_E_MISSING);
    refused(H, SETTINGS_E_MISSING);
    refused(H "accent=blue\nmode=dark\nbackground=night\nglass=medium\n", SETTINGS_E_ORDER);
    refused(H "mode=dark\naccent=blue\nglass=medium\nbackground=night\n", SETTINGS_E_ORDER);
    /* A line of SETTINGS_LINE_MAX bytes is read, one more is not. */
    char t[200] = H;
    memset(t + strlen(t), 'x', SETTINGS_LINE_MAX);
    strcat(t, "\n");
    refused(t, SETTINGS_E_KEY);
    strcpy(t, H);
    memset(t + sizeof(H) - 1, 'x', SETTINGS_LINE_MAX + 1);
    strcpy(t + sizeof(H) - 1 + SETTINGS_LINE_MAX + 1, "\n");
    refused(t, SETTINGS_E_LONG);
#undef H
}

/* Every cut of a good file is refused, and so is every one of its bytes
 * changed to a '#', as a power cut or a damaged block could leave it. */
static void test_cuts(void)
{
    int ok = 0;
    uint32_t n = sizeof(good) - 1;
    for (uint32_t i = 0; i < n; i++)
        ok += settings_parse(good, i, i, &got) == SETTINGS_OK;
    CHECK_EQ(ok, 0);
    for (uint32_t i = 0; i < n; i++) {
        char t[sizeof(good)];
        memcpy(t, good, sizeof(good));
        t[i] = '#';
        ok += settings_parse(t, n, n, &got) == SETTINGS_OK;
    }
    CHECK_EQ(ok, 0);
}

static void test_later(void)
{
    static char big[SETTINGS_FILE_MAX];
    refused("madire-settings 2\n", SETTINGS_E_LATER);
    refused("madire-settings 2", SETTINGS_E_LATER);
    refused("madire-settings 10\nmode=dark\n", SETTINGS_E_LATER);
    refused("madire-settings 1.1\n", SETTINGS_E_LATER);
    refused("madire-settings 2 beta\nwhatever\n", SETTINGS_E_LATER);
    memset(big, 0, sizeof(big));
    memcpy(big, "madire-settings 3\n", 18);
    CHECK_EQ(settings_parse(big, sizeof(big), 100000, &got), SETTINGS_E_LATER);
    for (int r = 0; r < SETTINGS_RESULTS; r++)
        CHECK(settings_may_save((enum settings_result)r) == (r != SETTINGS_E_LATER));
}

static void test_reasons(void)
{
    for (int r = 0; r < SETTINGS_RESULTS; r++) {
        CHECK(settings_reason((enum settings_result)r)[0] != '\0');
        for (int q = 0; q < r; q++)
            CHECK(strcmp(settings_reason((enum settings_result)r), settings_reason((enum settings_result)q)) != 0);
    }
    CHECK(strcmp(settings_reason(SETTINGS_E_VALUE), "a wrong value") == 0);
    CHECK(strcmp(settings_reason(SETTINGS_E_LATER), "a later version") == 0);
    CHECK(strcmp(settings_reason(SETTINGS_RESULTS), "?") == 0);
}

int main(void)
{
    printf("test_settings_core\n");
    RUN(test_default);
    RUN(test_round_trip);
    RUN(test_format_refused);
    RUN(test_size);
    RUN(test_faults);
    RUN(test_cuts);
    RUN(test_later);
    RUN(test_reasons);
    return unit_report("settings_core");
}
