/* The objects beside an own track's road on the editor's plan (M9): a point of the plan as a node and a side of it, and the list's edits. Pure C. */
#ifndef TNFS_EDITOR_SCENERY_OPS_H
#define TNFS_EDITOR_SCENERY_OPS_H

#include "formats/track_gen.h"
#include "project.h"

enum { SCENERY_COPY_NODES = 4 };   /* how far on a copy stands */

/* The road node nearest (x, z) metres and how far right of it (to the half metre) the point is; 0 with no road or past TRACK_SCENERY_SIDE_MAX_M. */
int scenery_place_at(const TrackGenNode *nodes, int count, double x, double z, int *node, double *side_m);
/* Where the object stands on the plan; a node past the road is its last. */
void scenery_position(const TrackGenNode *nodes, int count, const TrackSceneryItem *item, double *x, double *z);

int scenery_add(Trace *t, const TrackSceneryItem *item);   /* 0 when the track holds no more */
void scenery_remove(Trace *t, int index);
int scenery_copy(Trace *t, int index, int node_count);     /* the new object's index, or -1 */

#endif
