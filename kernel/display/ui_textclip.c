/*
 * The text clipboard (1.5 stage 15d); see ui_textclip.h.
 */
#include "kernel/display/ui_textclip.h"

void ui_textclip_init(struct ui_textclip *c)
{
    c->len = 0;
}

bool ui_textclip_set(struct ui_textclip *c, const char *text, uint32_t n)
{
    if (n > UI_TEXTCLIP_MAX)
        return false;
    for (uint32_t i = 0; i < n; i++)
        c->buf[i] = text[i];
    c->len = n;
    return true;
}

bool ui_textclip_path_add(char *out, uint32_t cap, uint32_t *len, const char *path, uint32_t pl)
{
    bool space = false;
    for (uint32_t i = 0; i < pl; i++)
        if (path[i] == ' ')
            space = true;
    uint64_t need = (uint64_t)*len + (*len > 0 ? 1u : 0u) + pl + (space ? 2u : 0u);
    if (need > cap)
        return false;
    uint32_t k = *len;
    if (k > 0)
        out[k++] = '\n';
    if (space)
        out[k++] = '"';
    for (uint32_t i = 0; i < pl; i++)
        out[k++] = path[i];
    if (space)
        out[k++] = '"';
    *len = k;
    return true;
}

uint32_t ui_textclip_first_line(const char *text, uint32_t n, char *out, uint32_t max)
{
    uint32_t k = 0;
    for (uint32_t i = 0; i < n && k < max; i++) {
        char ch = text[i];
        if (ch == '\n' || ch == '\r')
            break;
        if (ch >= 0x20 && ch <= 0x7E)
            out[k++] = ch;
    }
    return k;
}

/* 0 a space, 1 a letter, digit or '_', 2 any other byte (each its own word). */
static int tc_class(char ch)
{
    if (ch == ' ')
        return 0;
    if ((ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z') || (ch >= '0' && ch <= '9') || ch == '_')
        return 1;
    return 2;
}

void ui_textclip_word(const char *s, uint32_t len, uint32_t at, uint32_t *a, uint32_t *b)
{
    if (at >= len) {
        *a = len;
        *b = len;
        return;
    }
    int k = tc_class(s[at]);
    uint32_t lo = at, hi = at + 1;
    if (k != 2) {
        while (lo > 0 && tc_class(s[lo - 1]) == k)
            lo--;
        while (hi < len && tc_class(s[hi]) == k)
            hi++;
    }
    *a = lo;
    *b = hi;
}
