/* A new scenery object for a track's art file (formats/fam_build.h, child 3): an OBJ and its pictures made into the "wwww" pair of an
 * ORIP mesh and its SHPI bank, laid out as the CD's objects are. The OBJ is in metres with y up and -z forward (Blender's defaults); its
 * origin is the point of the ground the object stands on. Every face has texture coordinates and a material with a picture; a face of
 * more than four corners is fanned into triangles, and each is seen from one side (its counter-clockwise one). The bank holds one
 * palette quantised from the pictures, and a picture with see-through pixels makes its faces colour keyed. */
#ifndef TNFS_TRACK_OBJECT_H
#define TNFS_TRACK_OBJECT_H

#include "formats/exchange.h"
#include "formats/fam_image.h"
#include "formats/obj_read.h"

#include <stddef.h>
#include <stdint.h>

enum {
    TRACK_OBJECT_UNITS_PER_METRE = 16,
    TRACK_OBJECT_MAX_REACH = 200,        /* metres from its origin, on each axis */
    TRACK_OBJECT_MAX_POLYGONS = 1000,    /* what the race sorts (core/raster/object3d.c) */
    TRACK_OBJECT_MAX_SIDE = 256          /* a picture's */
};

/* `obj` with `pictures[i]` the picture of its material i (rgba NULL: it has none; only the materials a face uses are asked for) into
 * *pair (malloc'd). 0 with why in `err`, and *pair NULL: no face, a face without texture coordinates or picture, a picture over
 * TRACK_OBJECT_MAX_SIDE, a vertex past TRACK_OBJECT_MAX_REACH, more than TRACK_OBJECT_MAX_POLYGONS or 256 pictures. */
int track_object_build(const ObjModel *obj, const FamPicture *pictures, uint8_t **pair, size_t *len, ExchangeError *err);

#endif
