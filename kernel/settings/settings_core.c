/*
 * The saved settings, the pure part (1.6a S4c-2); see settings_core.h.
 */
#include "kernel/settings/settings_core.h"

const char *const settings_accent_names[SETTINGS_ACCENTS] = {
    "Blue", "Teal", "Green", "Amber", "Orange", "Rose", "Purple", "Slate",
};
const char *const settings_background_names[SETTINGS_BACKGROUNDS] = {
    "Wallpaper", "Night", "Ocean", "Pine", "Sand", "Clay", "Rose", "Plum", "Graphite",
};
const char *const settings_glass_names[SETTINGS_GLASSES] = { "Subtle", "Medium", "Strong" };
static const char *const settings_mode_names[2] = { "Dark", "Light" };

/* The four lines after the first, in their order. */
#define SETTINGS_KEYS 4
static const struct settings_key {
    const char *key;
    const char *const *names;
    uint32_t n;
} settings_keys[SETTINGS_KEYS] = {
    { "mode=", settings_mode_names, 2 },
    { "accent=", settings_accent_names, SETTINGS_ACCENTS },
    { "background=", settings_background_names, SETTINGS_BACKGROUNDS },
    { "glass=", settings_glass_names, SETTINGS_GLASSES },
};

void settings_default(struct settings *s)
{
    s->light = false;
    s->accent = SETTINGS_BLUE;
    s->background = SETTINGS_WALLPAPER;
    s->glass = SETTINGS_MEDIUM;
}

bool settings_same(const struct settings *a, const struct settings *b)
{
    return a->light == b->light && a->accent == b->accent && a->background == b->background && a->glass == b->glass;
}

static char settings_lower(char c)
{
    return c >= 'A' && c <= 'Z' ? (char)(c + ('a' - 'A')) : c;
}

/* The bytes of `text` that the first n of s start with, or 0 if they do not. */
static uint32_t settings_starts(const char *s, uint32_t n, const char *text)
{
    uint32_t i = 0;
    for (; text[i]; i++)
        if (i >= n || s[i] != text[i])
            return 0;
    return i;
}

/* s[0..n) is `name` in lower case, whole. */
static bool settings_is(const char *s, uint32_t n, const char *name)
{
    uint32_t i = 0;
    for (; i < n && name[i]; i++)
        if (s[i] != settings_lower(name[i]))
            return false;
    return i == n && !name[i];
}

/* The first line names a later version (settings_core.h's rule). */
static bool settings_is_later(const char *buf, uint32_t have)
{
    uint32_t stem = settings_starts(buf, have, "madire-settings "), n = 0;
    if (!stem)
        return false;
    const char *v = buf + stem;
    while (stem + n < have && v[n] != ' ' && v[n] != '\t' && v[n] != '\r' && v[n] != '\n')
        n++;
    return n > 0 && v[0] >= '0' && v[0] <= '9' && !(n == 1 && v[0] == '1');
}

enum settings_result settings_parse(const char *buf, uint32_t have, uint64_t size, struct settings *out)
{
    if (settings_is_later(buf, have))
        return SETTINGS_E_LATER;
    if (size > SETTINGS_FILE_MAX)
        return SETTINGS_E_BIG;
    for (uint32_t i = 0; i < have; i++)
        if (!buf[i])
            return SETTINGS_E_NUL;
    if (have == 0)
        return SETTINGS_E_HEAD;
    uint32_t got[SETTINGS_KEYS] = { 0, 0, 0, 0 }, seen = 0, lines = 0;
    bool order = true;
    for (uint32_t at = 0; at < have; lines++) {
        const char *s = buf + at;
        uint32_t n = 0;
        while (at + n < have && s[n] != '\n')
            n++;
        if (n > SETTINGS_LINE_MAX)
            return SETTINGS_E_LONG;
        if (at + n == have)
            return SETTINGS_E_END;
        at += n + 1;
        if (lines == 0) {
            if (n != sizeof(SETTINGS_HEAD) - 1u || settings_starts(s, n, SETTINGS_HEAD) != n)
                return SETTINGS_E_HEAD;
            continue;
        }
        uint32_t k = 0, kl = 0, v = 0;
        while (k < SETTINGS_KEYS && !(kl = settings_starts(s, n, settings_keys[k].key)))
            k++;
        if (k == SETTINGS_KEYS)
            return SETTINGS_E_KEY;
        if (seen & (1u << k))
            return SETTINGS_E_TWICE;
        while (v < settings_keys[k].n && !settings_is(s + kl, n - kl, settings_keys[k].names[v]))
            v++;
        if (v == settings_keys[k].n)
            return SETTINGS_E_VALUE;
        if (k + 1 != lines)
            order = false;
        seen |= 1u << k;
        got[k] = v;
    }
    if (seen != (1u << SETTINGS_KEYS) - 1u)
        return SETTINGS_E_MISSING;
    if (!order)
        return SETTINGS_E_ORDER;
    out->light = got[0] == 1;
    out->accent = (uint8_t)got[1];
    out->background = (uint8_t)got[2];
    out->glass = (uint8_t)got[3];
    return SETTINGS_OK;
}

uint32_t settings_format(const struct settings *s, char *out, uint32_t size)
{
    const uint32_t v[SETTINGS_KEYS] = { s->light ? 1u : 0u, s->accent, s->background, s->glass };
    uint32_t n = 0;
    for (const char *h = SETTINGS_HEAD "\n"; *h; h++) {
        if (n >= size)
            return 0;
        out[n++] = *h;
    }
    for (uint32_t k = 0; k < SETTINGS_KEYS; k++) {
        if (v[k] >= settings_keys[k].n)
            return 0;
        const char *parts[3] = { settings_keys[k].key, settings_keys[k].names[v[k]], "\n" };
        for (int p = 0; p < 3; p++)
            for (const char *c = parts[p]; *c; c++) {
                if (n >= size)
                    return 0;
                out[n++] = settings_lower(*c);
            }
    }
    return n;
}

bool settings_may_save(enum settings_result r)
{
    return r != SETTINGS_E_LATER;
}

const char *settings_reason(enum settings_result r)
{
    static const char *const words[SETTINGS_RESULTS] = {
        "no fault", "a later version", "too big", "a zero byte", "no last line feed", "a line too long",
        "not a settings file", "an unknown line", "a line twice", "a wrong value", "a line missing",
        "the lines out of order",
    };
    return (uint32_t)r < SETTINGS_RESULTS ? words[r] : "?";
}
