/*
 * The M panel's pins (1.5 stage 15e); see pins_core.h.
 */
#include "kernel/files/pins_core.h"

#define PINS_HOME_LEN 11u               /* "/home/user/" */

void pins_init(struct pins *p)
{
    p->n = 0;
    p->used = 0;
}

void pins_setup(struct pins *p, uint32_t max, bool apps)
{
    pins_init(p);
    p->max = max;
    p->apps = apps;
}

static bool pins_eq(const char *a, const char *b, uint32_t n)
{
    for (uint32_t i = 0; i < n; i++)
        if (a[i] != b[i])
            return false;
    return true;
}

enum pins_result pins_check(const char *path, uint32_t len)
{
    if (len > PINS_LINE_MAX)
        return PINS_E_LONG;
    for (uint32_t i = 0; i < len; i++) {
        uint8_t c = (uint8_t)path[i];
        if (c < 0x20u || c == 0x7Fu)
            return PINS_E_CTRL;
    }
    if (len == 0)
        return PINS_E_EMPTY;
    if (len <= PINS_HOME_LEN || !pins_eq(path, PINS_HOME, PINS_HOME_LEN))
        return PINS_E_PLACE;
    /* Each part after "/home/user/": not empty, not "." or "..". */
    uint32_t start = PINS_HOME_LEN;
    for (uint32_t i = PINS_HOME_LEN; i <= len; i++) {
        if (i < len && path[i] != '/')
            continue;
        uint32_t n = i - start;
        if (n == 0)
            return PINS_E_EMPTY;
        if ((n == 1 && path[start] == '.') || (n == 2 && path[start] == '.' && path[start + 1] == '.'))
            return PINS_E_DOT;
        start = i + 1;
    }
    return PINS_OK;
}

static const char *const pins_app_names[PINS_APPS] = { "Files", "Console", "About", "Settings" };

int pins_app(const char *path, uint32_t len)
{
    for (int i = 0; i < PINS_APPS; i++) {
        const char *n = pins_app_names[i];
        uint32_t k = 0;
        while (n[k])
            k++;
        if (k == len && pins_eq(path, n, len))
            return i;
    }
    return -1;
}

enum pins_result pins_check_in(const struct pins *p, const char *path, uint32_t len)
{
    if (p->apps && pins_app(path, len) >= 0)
        return PINS_OK;
    return pins_check(path, len);
}

int32_t pins_find(const struct pins *p, const char *path, uint32_t len)
{
    for (uint32_t i = 0; i < p->n; i++)
        if (p->len[i] == len && pins_eq(p->buf + p->off[i], path, len))
            return (int32_t)i;
    return -1;
}

enum pins_result pins_add(struct pins *p, const char *path, uint32_t len)
{
    enum pins_result r = pins_check_in(p, path, len);
    if (r != PINS_OK)
        return r;
    if (pins_find(p, path, len) >= 0)
        return PINS_E_DUP;
    if (p->n >= (p->max && p->max < PINS_MAX ? p->max : PINS_MAX))
        return PINS_E_MANY;
    if (p->used + len + 1u > PINS_FILE_MAX)
        return PINS_E_BIG;
    uint32_t at = p->used;              /* the paths are packed in order: the next one at `used` */
    for (uint32_t i = 0; i < len; i++)
        p->buf[at + i] = path[i];
    p->buf[at + len] = '\0';
    p->off[p->n] = (uint16_t)at;
    p->len[p->n] = (uint16_t)len;
    p->n++;
    p->used += len + 1u;
    return PINS_OK;
}

enum pins_result pins_parse(struct pins *p, const char *data, uint32_t len)
{
    pins_init(p);
    if (len > PINS_FILE_MAX)
        return PINS_E_BIG;
    uint32_t start = 0;
    while (start < len) {
        uint32_t end = start;
        while (end < len && data[end] != '\n')
            end++;
        enum pins_result r = pins_add(p, data + start, end - start);   /* 1.5 stage 15f: PINS_E_MANY there */
        if (r != PINS_OK) {
            pins_init(p);
            return r;
        }
        start = end + 1;                /* past the line feed (or the end) */
    }
    return PINS_OK;
}

bool pins_remove(struct pins *p, uint32_t i)
{
    if (i >= p->n)
        return false;
    uint32_t from = p->off[i] + p->len[i] + 1u, to = p->off[i], gone = from - to;
    for (uint32_t k = from; k < p->used; k++)
        p->buf[k - gone] = p->buf[k];
    for (uint32_t k = i; k + 1 < p->n; k++) {
        p->off[k] = (uint16_t)(p->off[k + 1] - gone);
        p->len[k] = p->len[k + 1];
    }
    p->n--;
    p->used -= gone;
    return true;
}

const char *pins_path(const struct pins *p, uint32_t i, uint32_t *len)
{
    if (i >= p->n)
        return 0;
    if (len)
        *len = p->len[i];
    return p->buf + p->off[i];
}

const char *pins_name(const char *path, uint32_t len, uint32_t *name_len)
{
    uint32_t s = len;
    while (s > 0 && path[s - 1] != '/')
        s--;
    if (name_len)
        *name_len = len - s;
    return path + s;
}

uint32_t pins_format(const struct pins *p, char *out, uint32_t size)
{
    if (p->used == 0 || p->used > size)
        return 0;
    uint32_t at = 0;
    for (uint32_t i = 0; i < p->n; i++) {
        for (uint32_t k = 0; k < p->len[i]; k++)
            out[at++] = p->buf[p->off[i] + k];
        out[at++] = '\n';
    }
    return at;
}

const char *pins_reason(enum pins_result r)
{
    switch (r) {
    case PINS_OK:
        return "ok";
    case PINS_E_BIG:
        return "the file is too big";
    case PINS_E_MANY:
        return "too many pins";
    case PINS_E_LONG:
        return "a line is too long";
    case PINS_E_CTRL:
        return "a control byte";
    case PINS_E_PLACE:
        return "a path outside /home/user";
    case PINS_E_DOT:
        return "a '.' or '..' part";
    case PINS_E_EMPTY:
        return "an empty line or part";
    case PINS_E_DUP:
        return "a path listed twice";
    }
    return "?";
}
