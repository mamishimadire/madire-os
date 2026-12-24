/*
 * The compositor (1.3 stage 3); see compositor.h.
 */
#include "kernel/display/compositor.h"

void comp_init(struct compositor *c, struct surface *back, void (*present)(void *ctx, struct rect r),
               void *ctx)
{
    c->back = back;
    ui_damage_init(&c->damage, back->width, back->height);
    c->n_layers = 0;
    c->present = present;
    c->present_ctx = ctx;
    c->passes = 0;
    c->rects = 0;
    c->occ = (struct rect){ 0, 0, 0, 0 };
    c->occ_layer = 0;
    c->occ_skips = 0;
}

void comp_occlude(struct compositor *c, uint32_t layer, struct rect occ)
{
    if (layer >= c->n_layers || ui_rect_empty(occ))
        occ = (struct rect){ 0, 0, 0, 0 };
    c->occ = occ;
    c->occ_layer = layer;
}

bool comp_add_layer(struct compositor *c, void (*draw)(void *ctx, struct surface *back, struct rect clip),
                    void *ctx)
{
    if (c->n_layers >= COMP_LAYERS)
        return false;
    c->layers[c->n_layers++] = (struct comp_layer){ draw, ctx };
    return true;
}

void comp_damage(struct compositor *c, struct rect r)
{
    ui_damage_add(&c->damage, r);
}

bool comp_pending(const struct compositor *c)
{
    return c->damage.n > 0;
}

uint32_t comp_compose(struct compositor *c)
{
    /* Taken first, so damage added while composing (none in stage 3)
     * waits for the next pass. */
    struct ui_damage d = c->damage;
    ui_damage_clear(&c->damage);
    struct rect occ = c->occ;
    uint32_t below = ui_rect_empty(occ) ? 0 : c->occ_layer;
    c->occ = (struct rect){ 0, 0, 0, 0 };   /* 1.6a R3: one pass only */
    for (uint32_t i = 0; i < d.n; i++) {
        struct rect piece[4];
        uint32_t np = 1, k = 0;
        piece[0] = d.r[i];
        if (below && !ui_rect_empty(ui_rect_intersect(d.r[i], occ))) {
            np = ui_rect_subtract(d.r[i], occ, piece);      /* the layers under occ: around it */
            c->occ_skips++;
        }
        for (; k < below; k++)
            for (uint32_t j = 0; j < np; j++)
                c->layers[k].draw(c->layers[k].ctx, c->back, piece[j]);
        for (; k < c->n_layers; k++)
            c->layers[k].draw(c->layers[k].ctx, c->back, d.r[i]);
        c->present(c->present_ctx, d.r[i]);
    }
    if (d.n) {
        c->passes++;
        c->rects += d.n;
    }
    return d.n;
}
