/* The line of a stretch of road drawn anew between two nodes that stay (BYTES-732, a clone's Layout): from one end's place and heading, through the
 * points given, to the other's, resampled into whole segments of 4 nodes, evenly spaced. Pure C; no TRI is read or written here.
 *
 * Headings are radians, 0 along +z, positive to the right (towards +x). Distances are metres. */
#ifndef TNFS_ROAD_PATH_H
#define TNFS_ROAD_PATH_H

#include "formats/exchange.h"

typedef struct {
    double x, z, heading;
} RoadPathNode;

typedef struct {
    double x, z;
} RoadPathPoint;

/* The nodes in out[0..*count-1], the first `from` and the last `to`: *count is 4k + 1, k the whole segments whose node spacing comes nearest
 * `spacing`. 0 with `err` and nothing to use when the line breaks the road's limits (road_reshape.h: nodes 4 to 10 m apart, at most 16.5 degrees
 * a node, a radius of at least 20.9 m) or does not fit in `cap` nodes. */
int road_path_fit(const RoadPathNode *from, const RoadPathNode *to, const RoadPathPoint *through, int through_count, double spacing,
                  RoadPathNode *out, int cap, int *count, ExchangeError *err);

#endif
