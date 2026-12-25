/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The glass of an imported car, baked into one picture as the 1996 cars' windows are painted: each window (the faces that share an edge) flattened onto
 * its own piece, dark grey with a soft gradient and a black frame along its outline. Positions are in the car's own units, y up. */
#ifndef TNFS_GLASS_BAKE_H
#define TNFS_GLASS_BAKE_H

#include <stdint.h>

enum { GLASS_BAKE_SIDE = 128 };

typedef struct {
    int corners;        /* 3 or 4 */
    float pos[4][3];
    float uv[4][2];     /* out: texels of the picture, x to the right and y down */
} GlassFace;

/* the picture (RGB) into `rgb` and each face's corners into it. `others`, a coarser model of the same glass, take no piece of their own: each goes into
 * the window of `faces` nearest to it. 0 out of memory */
int glass_bake(GlassFace *faces, int count, GlassFace *others, int n_others, uint8_t rgb[GLASS_BAKE_SIDE * GLASS_BAKE_SIDE * 3]);

#endif
