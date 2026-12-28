/* Objects placed by an own track beside its road: pictures of the stage art's scenery textures, standing up (bitmap descriptors). */
#ifndef TNFS_TRACK_SCENERY_H
#define TNFS_TRACK_SCENERY_H

#include <stddef.h>
#include <stdint.h>

#include "formats/exchange.h"
#include "formats/tri.h"

enum {
    TRACK_SCENERY_PX_PER_M = 16,   /* a picture's size in the world: a 64 x 128 px tree is 4 x 8 m */
    TRACK_SCENERY_SIDE_MAX_M = 100,
    TRACK_SCENERY_HEIGHT_MAX_M = 50,
    TRACK_SCENERY_PICTURES_MAX = 2048,  /* the road file's descriptors (TRI_KINDS_MAX): the CD's declare 64, the engine holds these */
    TRACK_SCENERY_BITMAPS_MAX = 64,     /* flat pictures: a descriptor names one by a quarter of a byte */
    TRACK_SCENERY_MODELS_MAX = 64,      /* a from-scratch track's own models: pictures from TRACK_SCENERY_BITMAPS_MAX up */
    TRACK_SCENERY_OWN_MAX = TRACK_SCENERY_BITMAPS_MAX + TRACK_SCENERY_MODELS_MAX   /* the pictures an own track names */
};

typedef struct {
    int node;          /* the road node it stands at, 0..the road's nodes - 1 */
    double side_m;     /* from the node, + to the right of the road */
    double height_m;   /* above the road */
    double turn_deg;   /* 0 faces the drivers */
    int picture;       /* into the pictures given: the stage art's scenery texture, or an object of it */
    double along_m;    /* ahead of the node */
    int far_reach;     /* a disc's object: held only to what a record holds (track_scenery_holds), not to the two maxima above */
    int with_row;      /* drawn after its row's ground: a low mesh, which the ground would paint over (track_scenery_refile) */
} TrackSceneryItem;

typedef struct {
    int width_px, height_px;
    int model;   /* 0: a flat picture of that size; n: the art's object n - 1 */
} TrackSceneryPicture;

/* The sizes of a stage art's (FAM's) scenery pictures into `out` (`cap` of them at most), 0 x 0 for one it lacks: how many there are, 0 for none. */
int track_scenery_pictures(const uint8_t *fam, size_t size, TrackSceneryPicture *out, int cap);

/* A road file (TRI) with room for `pictures` descriptors and `objects` placements: one that has as many of both is untouched; else *tri (malloc'd) is replaced by a wider one. 0 with `err`
 * and *tri untouched past TRACK_SCENERY_PICTURES_MAX or TRI_SCENERY_MAX. */
int track_scenery_room(uint8_t **tri, size_t *size, int pictures, int objects, ExchangeError *err);

/* Whether a record of `t` holds where `item` stands: each axis from its node within 16 bits of 1/256 m, about 128 m. */
int track_scenery_holds(const Tri *t, const TrackSceneryItem *item);
/* the degrees of `turn_deg` a record does not keep: it holds a turn in 256ths, so what a long model needs more than that goes into its mesh */
double track_scenery_turn_lost(double turn_deg);

/* Writes `count` items into a TRI that has no placements (the generator's): descriptor i is picture i (the flat pictures come first). 0 with `err` and the TRI untouched when an item
 * or the pictures do not fit. */
int track_scenery_place(uint8_t *tri, size_t size, const TrackSceneryItem *items, int count, const TrackSceneryPicture *pictures, int picture_count,
                        ExchangeError *err);

/* Orders `items` so that track_scenery_place writes the ones of a node with the farther from the road later, which the race paints first: a model is
 * painted whole, so what stands behind must not come after what is in front of it. aside[i] is item i's distance from the road (HUGE_VAL: a
 * backdrop, behind everything on its node); both are reordered. */
void track_scenery_farther_first(TrackSceneryItem *items, double *aside, int count);

/* Files `item` under `node` or one before it: the last behind the whole of it, where it stands and faces unchanged. `corners` are its mesh's, metres from
 * the node it is given at, in the road file's axes. The race draws a node's objects before the ground nearer than the node, which would paint over
 * what reaches behind it.
 * A low mesh is also marked to be drawn after its row's ground (with_row): that row's own ground would paint over it too.
 * A tall mesh (2.5 m or more) stays where it is given: the ground hides no more than its foot, and the race drops a whole model once its row is
 * behind the camera. An item already marked with_row (a low barrier) is filed and drawn so however much its mesh spans: the road's climb makes it
 * tall end to end. */
void track_scenery_refile(const Tri *t, TrackSceneryItem *item, const double (*corners)[3], int count);

#endif
