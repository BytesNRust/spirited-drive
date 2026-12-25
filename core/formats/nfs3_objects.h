/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A Need for Speed III track's objects (formats/nfs3_frd.h) as the shapes and placements the stage's dressing takes (formats/nfs2_objects.h): a shape and a
 * placement for each, a polygon's texture the first of the .FRD's that shows the
 * same picture, on both its sides. */
#ifndef TNFS_NFS3_OBJECTS_H
#define TNFS_NFS3_OBJECTS_H

#include "formats/nfs2_objects.h"
#include "formats/nfs3_frd.h"

/* 1 and *out (free with nfs2_objects_free); 0 with err, and *out empty, otherwise. */
int nfs3_objects(const Nfs3Frd *frd, Nfs2Objects *out, ExchangeError *err);

/* Appends to *io the faces of the ground's chunks that the dressing of the ground does not show: the roofs over the road, and the low rows (a
 * cornfield, a hedge) standing beyond its verges. `taken` (one per quad, not 0 for those the dressing took), `road` the road's points (the .COL's
 * metres). Neighbouring faces make one shape. 0 with err, and *io freed. */
int nfs3_objects_faces(const Nfs3Frd *frd, const uint8_t *taken, const double (*road)[3], int road_count, Nfs2Objects *io, ExchangeError *err);

#endif
