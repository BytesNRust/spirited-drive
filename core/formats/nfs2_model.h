/* SPDX-License-Identifier: GPL-3.0-or-later */
/* port: a Need for Speed II SE car (formats/nfs2_geo.h and its <CODE>.QFS) as what `car import` takes, by way of formats/nfs3_model.h: the same
 * OBJs, picture, paint ramp and wheel, from the same kind of car.
 *  - the QFS is an SHPI whose entry "0000" is a palette of 256 BGRA colours (type 0x2A) and the others are its bitmaps (0x7B), named as the
 *    polygons name them;
 *  - the near body is parts 0 to 11, the far one part 21, the wheels parts 12 to 19 by where they stand (+z front, -x left);
 *  - a polygon's four corners take the texture's top left, top right, bottom right and bottom left; flag 1 is a triangle; flag 4 is a
 *    polygon listed the other way round (the mirrored side);
 *  - the palette's strong greens are the paint, its alpha 0 clear. The disc's colour choices are not read: the car offers a list of ours. */
#ifndef TNFS_NFS2_MODEL_H
#define TNFS_NFS2_MODEL_H

#include "formats/nfs2_geo.h"
#include "formats/nfs3_model.h"

/* `qfs` is the unpacked <CODE>.QFS. 0 with a reason in `err` when it is not such a bank, a polygon names a texture it lacks, or the car has
 * no body or not the four wheels; `out` is then empty. Free with nfs3_model_free. */
int nfs2_model_make(const Nfs2Geo *geo, const uint8_t *qfs, size_t qfs_len, Nfs3Model *out, ExchangeError *err);

#endif
