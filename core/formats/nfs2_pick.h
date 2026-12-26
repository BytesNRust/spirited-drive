/* Which of a Need for Speed II track's objects (formats/nfs2_objects.h) a stage shows: a stage's art holds few models and pictures, so shapes that are one
 * shape turned become one kind, the kinds are ranked by how much they are seen (size over distance to the road, summed over their objects) and only the
 * first of each sort are kept, and no more kinds in all than the road's file has descriptors.
 * What stands over the road, and beside that, is a landmark and ranks before the rest. One upright quadrilateral is a billboard; anything else a model. */
#ifndef TNFS_NFS2_PICK_H
#define TNFS_NFS2_PICK_H

#include "formats/nfs2_objects.h"

typedef struct {
    int shape;       /* the one that stands for the kind, into Nfs2Objects.shapes */
    int billboard;
    double weight;
} Nfs2Kind;

typedef struct {
    int placement;   /* into Nfs2Objects.placements */
    int kind;        /* into Nfs2Pick.kinds */
    int node;        /* the road point at or just behind it */
    int turn;        /* 1/256 of a turn about y from the kind's shape to this one's: x' = x cos + z sin, z' = z cos - x sin */
} Nfs2Chosen;

typedef struct {
    Nfs2Kind *kinds;       /* the kept ones, the most seen first */
    Nfs2Chosen *chosen;    /* every object of a kept kind */
    int kind_count, chosen_count;
    int left_out;          /* the objects of the kinds past the limits */
} Nfs2Pick;

/* For a tree as Need for Speed III makes one, three upright planes standing out from one vertical edge, each showing half of it: a vertex of that edge, the
 * trunk. -1 for any other shape. */
int nfs2_trunk(const Nfs2Shape *shape);

/* 1 when the shape is drawn as a flat picture facing the road: one upright quadrilateral, a tree with a trunk (nfs2_trunk), or two or three upright planes of
 * one picture that cross at their middles. */
int nfs2_is_billboard(const Nfs2Shape *shape);

/* A building of the disc is often several pieces, each a shape placed once, and a stage has few models: neighbouring pieces become one shape, at the
 * first one's place, within what one model holds (formats/track_object.h). Shapes placed more than once, billboards and wires stay. 0 with err. */
int nfs2_join(Nfs2Objects *objects, ExchangeError *err);

/* A fence or a guardrail (a low run of upright quadrilaterals in one picture) longer than one piece is cut into pieces that each stand at their own place. 0 with
 * err. */
int nfs2_split_fences(Nfs2Objects *objects, ExchangeError *err);

/* The race drops a whole model once its own place is behind the car, and paints it with one node: a shape beside the road is cut into stretches of a few
 * nodes (by where each polygon
 * starts), each a shape of its own placed at its far end (`anchor`), its polygons where they stood. Flat pictures and what stands away from the road
 * stay. 0 with err. */
int nfs2_stretch(Nfs2Objects *objects, const double (*road)[3], int road_count, ExchangeError *err);

/* 1 and *out (free with nfs2_pick_free) over the `road_count` points of the road (metres, the objects' coordinates); a picture's
 * kind past `max_billboards` is picked as a model (billboard 0). 0 with err, and *out empty, otherwise. */
int nfs2_pick(const Nfs2Objects *objects, const double (*road)[3], int road_count, int max_models, int max_billboards, Nfs2Pick *out, ExchangeError *err);
void nfs2_pick_free(Nfs2Pick *p);

#endif
