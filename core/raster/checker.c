/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "raster/checker.h"

#include <stddef.h>

void checker_compose(const QuadTarget *dst, const uint8_t *src, int cell)
{
    if (cell < 1) cell = 1;
    for (int y = dst->clip_top; y < dst->clip_bottom; y++) {
        uint8_t *const row = dst->pixels + (ptrdiff_t)y * dst->pitch;
        const uint8_t *const from = src + (ptrdiff_t)y * dst->pitch;
        for (int x = dst->clip_left; x < dst->clip_right; x++)
            if (((x / cell + y / cell) & 1) == 0) row[x] = from[x];
    }
}
