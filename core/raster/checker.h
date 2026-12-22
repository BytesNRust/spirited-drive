/* SPDX-License-Identifier: GPL-3.0-or-later */
/* port (time-trial ghost): the see-through of the 90s games, one cell of pixels yes and the next no, as the squares of a board. */
#ifndef TNFS_RASTER_CHECKER_H
#define TNFS_RASTER_CHECKER_H

#include "raster/quad.h"

#include <stdint.h>

/* Copies into `dst`, inside its clip, the pixels of `src` (same pitch and rows as dst->pixels) that fall on the board's even squares, each `cell`
 * pixels a side (below 1: 1). `src` being a copy of the picture with something drawn on it, the picture gets that through a checkerboard. */
void checker_compose(const QuadTarget *dst, const uint8_t *src, int cell);

#endif
