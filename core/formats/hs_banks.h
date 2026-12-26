/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The cliffs and banks of a High Stakes track, which the generated ground cannot take the shape of (five points a side): taken out of the ground's quads
 * and made objects (formats/nfs3_frd.h), so they are shown with the disc's own shape. */
#ifndef TNFS_HS_BANKS_H
#define TNFS_HS_BANKS_H

#include "formats/nfs3_frd.h"

/* the quads of frd that rise beside or over the road (`road_count` places along it) moved out of its quads into objects, one for a stretch and side of the
 * road. `feet`, when not NULL, takes for each road place how near a standing one's foot comes, left and right (INFINITY: none). Only faces whose picture `solid` says has no gaps: a forest's wall is not one. 1, or 0 when out of memory (frd is then as good as freed: nfs3_frd_free it). */
int hs_banks(Nfs3Frd *frd, const double (*road)[3], int road_count, int (*solid)(void *context, unsigned texture), void *context, double (*feet)[2]);

#endif
