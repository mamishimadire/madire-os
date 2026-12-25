/*
 * The toolkit's fonts (1.3 stage 2); see ui_font.h.
 */
#include "kernel/display/ui_font.h"

/* 1.6a R2: the interface font named for one scale step (0: none). */
static uint32_t ufn_aa_step UIFONT_DATA;
static const struct font *ufn_aa_regular UIFONT_DATA, *ufn_aa_bold UIFONT_DATA;
/* 1.6a R3: the small, label and heading faces (0: regular). */
static const struct font *ufn_aa_more[3] UIFONT_DATA;

void ui_fonts_use_aa(uint32_t s, const struct font *regular, const struct font *bold)
{
    bool any = regular && bold;
    ufn_aa_step = any ? s : 0;
    ufn_aa_regular = any ? regular : 0;
    ufn_aa_bold = any ? bold : 0;
    ufn_aa_more[0] = ufn_aa_more[1] = ufn_aa_more[2] = 0;
}

void ui_fonts_use_aa_more(const struct font *small, const struct font *label, const struct font *heading)
{
    ufn_aa_more[0] = small;
    ufn_aa_more[1] = label;
    ufn_aa_more[2] = heading;
}

bool ui_fonts_for_scale(uint32_t s, struct ui_fonts *out)
{
    switch (s) {
    case 4:
        *out = (struct ui_fonts){ &font_8x16, &font_8x16_bold, 0, 0, 0 };
        break;
    case 5:
        *out = (struct ui_fonts){ &font_10x20, &font_10x20_bold, 0, 0, 0 };
        break;
    case 6:
        *out = (struct ui_fonts){ &font_12x24, &font_12x24_bold, 0, 0, 0 };
        break;
    case 8:
        *out = (struct ui_fonts){ &font_16x32, &font_16x32_bold, 0, 0, 0 };
        break;
    default:
        return false;
    }
    if (ufn_aa_step && s == ufn_aa_step) {
        out->regular = ufn_aa_regular;
        out->bold = ufn_aa_bold;
        out->small = ufn_aa_more[0];
        out->label = ufn_aa_more[1];
        out->heading = ufn_aa_more[2];
    }
    return true;
}
