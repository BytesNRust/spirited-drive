/* port (pad-only play): where the on-screen pad keyboard's parts go on the 640 x 480 screen and the calls that draw them. The geometry is pure (tested);
 * the drawing goes through PadKbDraw, whose three calls the screen's glue gives (its own text styles and shade), so this file knows no picture or font. */
#ifndef TNFS_PAD_KEYBOARD_DRAW_H
#define TNFS_PAD_KEYBOARD_DRAW_H

#include "game/frontend/pad_keyboard.h"

enum {
    PADKB_SCREEN_W = 640, PADKB_SCREEN_H = 480,
    PADKB_CELL_W = 46, PADKB_CELL_H = 24,   /* the action row under the four rows of keys has the cells' height */
    PADKB_PANEL_PAD = 10,        /* the panel's blank border around the grid */
    PADKB_FOOT_GAP = 10,         /* the blank between the last row of keys and the footer line */
    PADKB_FOOT_H = 24,           /* the footer line under the grid */
    PADKB_FOOT_MIN_W = 460,      /* the panel is never narrower than its footer's text (the address grid is only 3 columns) */
    PADKB_TOP = 296,             /* the panel's top: under the name box (190..290) and the join form's fields */
    PADKB_BOTTOM_MARGIN = 10
};

typedef struct {
    int panel_x, panel_y, panel_w, panel_h;
    int grid_x, grid_y;   /* the top left of cell (0, 0) */
    int foot_cx, foot_y;  /* the footer's centre column and its line's top */
} PadKbGeom;

PadKbGeom padkb_geom(const PadKb *k);
/* the top left of a cell */
void padkb_cell_pos(const PadKbGeom *g, int col, int row, int *x, int *y);
/* where a text's pen goes along one axis of a cell `room` pixels long so the text's ink (its first and last pixel from the pen) and its
 * `shadow` pixels beyond the last stand in the middle of it; the pen's offset from the cell's start */
int padkb_ink_pen(int room, int ink_first, int ink_last, int shadow);
/* the footer's line: the buttons and what they do, by mode */
const char *padkb_footer(PadKbMode mode);

typedef struct {
    void *ctx;
    void (*panel)(void *ctx, int x, int y, int w, int h);                                          /* the shaded, framed ground */
    void (*cell)(void *ctx, int x, int y, int w, int h, const char *glyph, int selected);          /* one cell, its glyph centred */
    void (*footer)(void *ctx, const char *text, int cx, int y);                                    /* a line centred on cx */
    const char *legend;   /* the footer line when the player's bindings name other buttons than the default (padkb_legend); NULL: padkb_footer's */
} PadKbDraw;

/* The whole keyboard: the panel, every cell that has a character (the one under the cursor selected), the footer. */
void padkb_draw(const PadKb *k, const PadKbDraw *d);

#endif
