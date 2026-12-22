/* SPDX-License-Identifier: GPL-3.0-or-later */
/* port: the dashboard of an Over Drivin' PS1 car (ZD<CODE>.PSH on the player's own disc) put back together: the 32x32 pieces sh01.. at the places
 * their headers give, and the steering wheel, of which the disc keeps the left half ('ster'), completed with its mirror. */
#ifndef TNFS_OD1_DASH_H
#define TNFS_OD1_DASH_H

#include "formats/exchange.h"

#include <stddef.h>
#include <stdint.h>

enum { OD1_BOARD_W = 352, OD1_BOARD_H = 128, OD1_WHEEL_MOST = 192, OD1_PART_MOST = 128 * 128 };

/* a piece placed on the PS1's 320 x 240 screen; w 0 when the bank has none */
typedef struct {
    int w, h, x, y;
    uint16_t pixels[OD1_PART_MOST];                    /* rows of w */
} Od1Part;

/* pixels are BGR555 with bit 15 set; 0 is see-through */
typedef struct {
    uint16_t board[OD1_BOARD_W * OD1_BOARD_H];
    uint16_t wheel[OD1_WHEEL_MOST * OD1_WHEEL_MOST];   /* wheel_w x wheel_h, rows of wheel_w */
    int wheel_w, wheel_h;
    Od1Part pillar, roof, mirror;                      /* 'pila', 'topp' (a tile, repeated across) and 'mirr' (its frame) */
} Od1Dash;

/* 0 with `err` when the bytes are not a dashboard's bank */
int od1_dash_compose(const uint8_t *psh, size_t size, Od1Dash *out, ExchangeError *err);

/* The piece (sw x sh) drawn `scale` times its size with its top left corner at (x, y) of an RGBA picture (w x h); see-through pixels leave what is
 * under them, and what falls outside is dropped. */
void od1_dash_draw(uint8_t *rgba, int w, int h, const uint16_t *src, int sw, int sh, int scale, int x, int y);
/* As od1_dash_draw, with its centre at (cx, cy) and turned `degrees` to the right (clockwise on screen). */
void od1_dash_draw_turned(uint8_t *rgba, int w, int h, const uint16_t *src, int sw, int sh, double scale, int cx, int cy, int degrees);

#endif
