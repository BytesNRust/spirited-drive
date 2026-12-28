/* The objects of a Need for Speed II track (formats/nfs2_objects.h) made ready for a stage: a shape as the pair of a scenery object (formats/track_object.h),
 * and whether a placement would stand on the road. */
#ifndef TNFS_NFS2_PLACE_H
#define TNFS_NFS2_PLACE_H

#include "formats/exchange.h"
#include "formats/fam_image.h"
#include "formats/nfs2_objects.h"

#include <stddef.h>
#include <stdint.h>

enum { NFS2_OBJECT_PICTURE_SIDE = 64 };   /* a model's picture is halved until neither side is longer: 30 of them share what the stage's art leaves */

/* 1 and the picture of texture `index` in *out (the caller's, valid while it is); 0 when the disc has none */
typedef int (*Nfs2Texture)(void *context, unsigned index, FamPicture *out);

/* `p` halved until neither side is over `side`; a halved one's pixels are in *owned (free() it, NULL to start). 0: out of memory. */
int nfs2_shrink(FamPicture *p, uint32_t side, uint8_t **owned);

/* `p` twice as wide: itself beside its mirror image, meeting at its right edge when `right`, else at its left. The old *owned is freed. 0 when memory ran out. */
int nfs2_twin(FamPicture *p, int right, uint8_t **owned);

/* 1 when the ground picture (RGBA) is a kerb: red and pale stripes that follow one another down it, along the road */
int nfs2_is_kerb(const uint8_t *rgba, uint32_t width, uint32_t height);

/* A road node: its place, its right direction (x, z) and the road's half width each side, metres. */
typedef struct {
    double at[3];
    double right[2];
    double left_m, right_m;
} Nfs2Node;

/* 1 and the shape as a scenery object's pair (malloc'd) whose origin is the placement's: a face for every polygon with a picture, and one seen from behind
 * for one with a back. 0 with err, and *pair NULL, when no face is left or the object does not fit the game's limits. */
int nfs2_object_pair(const Nfs2Shape *shape, Nfs2Texture texture, void *context, uint8_t **pair, size_t *len, ExchangeError *err);

/* two faces of a shape on the same places, turned against each other, are one board's two sides: they are made to share their vertices, so the game reads a
 * closed board and draws each side from its own side only (High Stakes') */
void nfs2_one_sided_twins(Nfs2Objects *objects);
/* the shape turned `degrees` about y, the way a placement's turn goes: x' = x cos + z sin, z' = z cos - x sin */
void nfs2_shape_turn(Nfs2Shape *shape, double degrees);
/* every node's edges `by_m` nearer its middle, for what may stand just inside them */
void nfs2_narrow(Nfs2Node *road, int count, double by_m);
#define NFS2_UNDER_M 4.5       /* what a car passes under: lower than this over the road is in the way */
#define NFS2_HS_UNDER_M 3.2    /* High Stakes' bridges and covered bridges hang from about 3.7 m: cars pass */
#define NFS2_HS_MEDIAN_M 5.0   /* High Stakes' columns and signs on a median reach this far from the middle of our road, which has none */

/* 1 when a part of the shape at `position`, lower than `under_m`, is over the road */
int nfs2_on_road(const Nfs2Shape *shape, const double *position, const Nfs2Node *road, int count, double under_m);
/* 1 when the disc's object stays: clear of the road, or placed over it on purpose (`anchor`, or within `median_m` of the middle). With `cliffs`
 * (High Stakes, whose cliffs are many faces in one shape) a shape also stays when a quarter of its faces at most are over the road: a cliff's foot. */
int nfs2_stays(const Nfs2Shape *shape, int anchor, const double *position, const Nfs2Node *road, int count, double median_m, double under_m, int cliffs);
/* 1 when the whole shape stands on the ground within `half_m` of the road's middle: what a median carries */
int nfs2_on_median(const Nfs2Shape *shape, const double *position, const Nfs2Node *road, int count, double half_m);

/* a pillar of a median: the road node it stands at and how far it reaches from the middle, metres, right positive */
typedef struct {
    int node;
    double low, high;
} Nfs2Pillar;
/* 1 and *out when the shape is a pillar standing on a median: on it (nfs2_on_median), tall and thick enough to stop a car */
int nfs2_pillar(const Nfs2Shape *shape, const double *position, const Nfs2Node *road, int count, double half_m, Nfs2Pillar *out);
/* Fills `strip` (`count` nodes of a road that may close on itself, zeroed) with the solid median the pillars make, a node's low byte the eighths of a metre it
 * reaches left of the middle and its high byte right (tri_median_left): pillars near one another are one stretch, as wide as its widest on each side, and a node more at each end.
 * `pillars` is reordered. */
void nfs2_median_strip(Nfs2Pillar *pillars, int n, uint16_t *strip, int count);

#endif
