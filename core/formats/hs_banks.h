/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The cliffs and banks of a High Stakes track, which the generated ground cannot take the shape of (five points a side): taken out of the ground's quads
 * and made objects (formats/nfs3_frd.h), so they are shown with the disc's own shape. */
#ifndef TNFS_HS_BANKS_H
#define TNFS_HS_BANKS_H

#include "formats/nfs3_frd.h"

/* the quads of frd that rise beside or over the road (`road_count` places along it) moved out of its quads into objects, one for a stretch and side of the
 * road. `feet`, when not NULL, takes for each road place how near a standing one's foot comes, left and right (INFINITY: none). Only faces whose picture `solid` says has no gaps: a forest's wall is not one. 1, or 0 when out of memory (frd is then as good as freed: nfs3_frd_free it). */
int hs_banks(Nfs3Frd *frd, const double (*road)[3], int road_count, int (*solid)(void *context, unsigned texture), void *context, double (*feet)[2]);

/* 1 for a board along a wall: low and leaning back past what a wall does. hs_banks leaves it, the ground's walls must too, and hs_rails draws it. */
int hs_board(const Nfs3Quad *q);

/* The guard rails and low fences beside the road (`road_count` places along it) among quads' quads that `shown`, one a quad, does not say the ground's
 * dressing made a fence or a wall of: appended to out's objects, one for a stretch and side of the road; a stretch and side with a shown quad of the same
 * picture is left to the dressing, boards apart. quads is left as it is. 1, or 0 when out of memory. */
int hs_rails(Nfs3Frd *out, const Nfs3Frd *quads, const uint8_t *shown, const double (*road)[3], int road_count);

#endif
