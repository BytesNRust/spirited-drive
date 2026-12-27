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

/* As nfs3_objects, for a High Stakes track's objects: they have no table of pictures (`frd`'s is not read), a polygon's texture is its picture, one of
 * `pictures`, times four plus the vertex its picture's top starts at. A shape's polygons wear the picture's own number. */
int nfs3_objects_numbered(const Nfs3Frd *frd, int pictures, Nfs2Objects *out, ExchangeError *err);

/* Appends to *io the faces of the ground's chunks that the dressing of the ground does not show: the roofs over the road, and the low rows (a
 * cornfield, a hedge) standing beyond its verges. `taken` (one per quad, not 0 for those the dressing took), `road` the road's points (the .COL's
 * metres). Neighbouring faces make one shape. 0 with err, and *io freed. */
int nfs3_objects_faces(const Nfs3Frd *frd, const uint8_t *taken, const double (*road)[3], int road_count, Nfs2Objects *io, ExchangeError *err);

/* As nfs3_objects_faces, for a High Stakes track: only the faces seen from below (an overhang's lamps), its ground having the rest. Its quads have no
 * table of pictures: a quad's texture is one of `pictures`, its corners in the picture's order. */
int nfs3_objects_ceilings(const Nfs3Frd *frd, int pictures, const double (*road)[3], int road_count, Nfs2Objects *io, ExchangeError *err);

#endif
