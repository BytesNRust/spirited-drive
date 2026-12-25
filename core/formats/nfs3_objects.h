/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A Need for Speed III track's objects (formats/nfs3_frd.h) as the shapes and placements the stage's dressing takes (formats/nfs2_objects.h): a shape and a
 * placement for each, a polygon's texture the first of the .FRD's that shows the
 * same picture, on both its sides unless the object is wider than 30 m (far scenery). */
#ifndef TNFS_NFS3_OBJECTS_H
#define TNFS_NFS3_OBJECTS_H

#include "formats/nfs2_objects.h"
#include "formats/nfs3_frd.h"

/* 1 and *out (free with nfs2_objects_free); 0 with err, and *out empty, otherwise. */
int nfs3_objects(const Nfs3Frd *frd, Nfs2Objects *out, ExchangeError *err);

#endif
