/* Objects placed by an own track beside its road: pictures of the stage art's scenery textures, standing up (bitmap descriptors). */
#ifndef TNFS_TRACK_SCENERY_H
#define TNFS_TRACK_SCENERY_H

#include <stddef.h>
#include <stdint.h>

#include "formats/exchange.h"

enum {
    TRACK_SCENERY_PX_PER_M = 16,   /* a picture's size in the world: a 64 x 128 px tree is 4 x 8 m */
    TRACK_SCENERY_SIDE_MAX_M = 100,
    TRACK_SCENERY_HEIGHT_MAX_M = 50,
    TRACK_SCENERY_PICTURES_MAX = 64   /* the road file's descriptors */
};

typedef struct {
    int node;          /* the road node it stands at, 0..the road's nodes - 1 */
    double side_m;     /* from the node, + to the right of the road */
    double height_m;   /* above the road */
    double turn_deg;   /* 0 faces the drivers */
    int picture;       /* into the pictures given: the stage art's scenery texture, or an object of it */
    double along_m;    /* ahead of the node */
} TrackSceneryItem;

typedef struct {
    int width_px, height_px;
    int model;   /* 0: a flat picture of that size; n: the art's object n - 1 */
} TrackSceneryPicture;

/* The sizes of a stage art's (FAM's) scenery pictures into `out` (`cap` of them at most), 0 x 0 for one it lacks: how many there are, 0 for none. */
int track_scenery_pictures(const uint8_t *fam, size_t size, TrackSceneryPicture *out, int cap);

/* Writes `count` items into a TRI that has no placements (the generator's): descriptor i is picture i (the flat pictures come first). 0 with `err` and the TRI untouched when an item
 * or the pictures do not fit. */
int track_scenery_place(uint8_t *tri, size_t size, const TrackSceneryItem *items, int count, const TrackSceneryPicture *pictures, int picture_count,
                        ExchangeError *err);

#endif
