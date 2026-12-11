#include "game/frontend/pad_keyboard_draw.h"

PadKbGeom padkb_geom(const PadKb *k)
{
    PadKbGeom g;
    const int grid_w = padkb_cols(k) * PADKB_CELL_W, grid_h = (padkb_rows(k) + 1) * PADKB_CELL_H;   /* the keys' rows and the action row */
    const int inner_w = grid_w > PADKB_FOOT_MIN_W ? grid_w : PADKB_FOOT_MIN_W;
    g.panel_w = inner_w + 2 * PADKB_PANEL_PAD;
    g.panel_h = grid_h + PADKB_FOOT_GAP + PADKB_FOOT_H + 2 * PADKB_PANEL_PAD;
    g.panel_x = (PADKB_SCREEN_W - g.panel_w) / 2;
    g.panel_y = PADKB_TOP;
    g.grid_x = (PADKB_SCREEN_W - grid_w) / 2;
    g.grid_y = g.panel_y + PADKB_PANEL_PAD;
    g.foot_cx = PADKB_SCREEN_W / 2;
    g.foot_y = g.grid_y + grid_h + PADKB_FOOT_GAP;
    return g;
}

void padkb_cell_pos(const PadKbGeom *g, int col, int row, int *x, int *y)
{
    *x = g->grid_x + col * PADKB_CELL_W;
    *y = g->grid_y + row * PADKB_CELL_H;
}

int padkb_ink_pen(int room, int ink_first, int ink_last, int shadow)
{
    return (room - (ink_last - ink_first + 1 + shadow)) / 2 - ink_first;
}

const char *padkb_footer(PadKbMode mode)
{
    (void)mode;
    return "A Type   X Delete";   /* the rest (Space, Shift, OK, Cancel) are cells; the pad's other buttons still do their work */
}

void padkb_draw(const PadKb *k, const PadKbDraw *d)
{
    const PadKbGeom g = padkb_geom(k);
    d->panel(d->ctx, g.panel_x, g.panel_y, g.panel_w, g.panel_h);
    for (int row = 0; row < padkb_rows(k); row++)
        for (int col = 0; col < padkb_cols(k); col++) {
            const int c = padkb_cell(k, col, row);
            if (c == 0) continue;
            const char glyph[2] = { (char)c, 0 };
            int x, y;
            padkb_cell_pos(&g, col, row, &x, &y);
            d->cell(d->ctx, x, y, PADKB_CELL_W, PADKB_CELL_H, glyph, col == k->col && row == k->row);
        }
    const int n = padkb_actions(k), grid_w = padkb_cols(k) * PADKB_CELL_W;
    for (int i = 0; i < n; i++) {
        const int x0 = g.grid_x + i * grid_w / n, x1 = g.grid_x + (i + 1) * grid_w / n;   /* the actions share the grid's width */
        d->cell(d->ctx, x0, g.grid_y + padkb_rows(k) * PADKB_CELL_H, x1 - x0, PADKB_CELL_H, padkb_action_label(k, i),
                k->row == PADKB_ACTION_ROW && k->col == i);
    }
    d->footer(d->ctx, d->legend ? d->legend : padkb_footer(k->mode), g.foot_cx, g.foot_y);
}
