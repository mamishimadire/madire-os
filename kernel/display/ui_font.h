#ifndef MADIRE_DISPLAY_UI_FONT_H
#define MADIRE_DISPLAY_UI_FONT_H

/*
 * The toolkit's fonts (1.3 stage 2): Terminus regular and bold, one size
 * per scale step (Design Guide, section 3): 8x16 at 4 (100 %), 10x20 at 5,
 * 12x24 at 6, 16x32 at 8 (200 %). Kept apart from ui_draw.c, which takes
 * any font, so the host unit tests can draw with fonts of their own.
 */

#include <stdbool.h>
#include <stdint.h>
#include "kernel/display/font.h"
#include "kernel/display/ui_font_aa.h"

/* 1.6a R2: regular and bold are the interface font's 13/400 and 13/600
 * (ui_font_aa.h; the owner's decision Q9) once ui_fonts_use_aa named them
 * for the scale step, Terminus's otherwise (the fallback, 1.6's picture). */
/* 1.6a R3: three more faces of the module (the Design Guide, section 3):
 * small 12/400 (the grid's labels), label 12/500 (the desktop icons'
 * names) and heading 11/600 with its +0.4 dp tracking (Files' sidebar
 * headings); null (Terminus, or a module without them): regular. Read
 * them through ui_fonts_small, ui_fonts_label and ui_fonts_heading. */
struct ui_fonts {
    const struct font *regular;
    const struct font *bold;
    const struct font *small, *label, *heading;
};

/* The fonts of scale step s; false (and *out unchanged) for any s but 4, 5, 6 or 8. */
bool ui_fonts_for_scale(uint32_t s, struct ui_fonts *out);

/* The interface font's regular and bold for scale step s from now on (both
 * non-zero; they must outlive their use); with either 0, none (Terminus
 * at every step again). 1.6a R3: the three faces above with it (each may
 * be 0: regular then); ui_fonts_use_aa sets them to 0. */
void ui_fonts_use_aa(uint32_t s, const struct font *regular, const struct font *bold);
void ui_fonts_use_aa_more(const struct font *small, const struct font *label, const struct font *heading);

static inline const struct font *ui_fonts_small(const struct ui_fonts *f)
{
    return f->small ? f->small : f->regular;
}

static inline const struct font *ui_fonts_label(const struct ui_fonts *f)
{
    return f->label ? f->label : f->regular;
}

static inline const struct font *ui_fonts_heading(const struct ui_fonts *f)
{
    return f->heading ? f->heading : f->regular;
}

/* The monospace font for f's text: Terminus regular of the same step (the
 * Console window, the Text Viewer's body and About's footer; Design Guide,
 * section 3): the interface font's partner (ui_font_aa.h's uifont_mono),
 * or f->regular itself when it is a bitmap font. */
static inline const struct font *ui_fonts_mono(const struct ui_fonts *f)
{
    return uifont_mono(f->regular);
}

#endif
