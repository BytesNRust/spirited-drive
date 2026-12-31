/* A stretch of a TRI's road drawn anew (BYTES-732, a clone's Layout): between two nodes that keep their place and heading, the road is made again
 * through the points given (formats/road_path.h), longer or shorter by whole segments. Road and terrain of the stretch are generated, as a track
 * drawn from nothing's (formats/track_gen.h), with the TRI itself as the template; its objects are gone. Every node, terrain row, speed and
 * object outside the stretch is the input's, those after it at their new index. Not for a circuit. Pure C. */
#ifndef TNFS_ROAD_REDRAW_H
#define TNFS_ROAD_REDRAW_H

#include "formats/road_path.h"
#include "formats/road_reshape.h"

#include <stddef.h>
#include <stdint.h>

enum { ROAD_REDRAW_POINTS_MAX = 16, ROAD_REDRAW_MIN_SEGMENTS = 8 };
/* A stretch mirrored instead of drawn: its own bends turned the other way (left/right), taken in the opposite order (front/back), or both. It keeps
 * its length, heights and first node; the road after it goes with its end as one rigid piece. */
enum { ROAD_MIRROR_LEFT_RIGHT = 1, ROAD_MIRROR_FRONT_BACK = 2 };

typedef struct {
    int first, last;   /* node indices, both a segment's first node (multiples of 4), ROAD_REDRAW_MIN_SEGMENTS segments apart at least */
    int count;
    RoadPathPoint through[ROAD_REDRAW_POINTS_MAX];   /* metres, the world's x and z */
    int mirror;        /* ROAD_MIRROR_*, 0 drawn through the points; a mirrored stretch has none */
} RoadRedraw;

/* The new TRI in *out (malloc'd, *out_size bytes). 0 with `err` and *out NULL: the stretch, the line's limits (road_path.h), or a TRI that cannot
 * take it. */
int road_redraw(const uint8_t *tri, size_t size, const RoadRedraw *by, uint8_t **out, size_t *out_size, ExchangeError *err);

/* The stretches a track kit draws anew (stage<n>/redraw.tsv): "redraw FIRST LAST [X Z ...]" or "mirror FIRST LAST [lr] [fb]" a line, '#' a comment. Nodes are the road's before any of them
 * (its tables'), so they do not overlap; two may share an end. */
enum { ROAD_REDRAWS_MAX = 8 };
#define KIT_REDRAW_FILE "redraw.tsv"

typedef struct {
    int count;
    RoadRedraw redraw[ROAD_REDRAWS_MAX];
} RoadRedrawList;

int road_redraw_parse(const char *text, size_t len, RoadRedrawList *list, ExchangeError *err);
size_t road_redraw_format(const RoadRedrawList *list, char *out, size_t cap);   /* 0 when it does not fit */

/* The whole list on the road in *tri (malloc'd, replaced), from the last stretch back. added[i]: the nodes stretch i gained (or lost), for the light and places
 * lines (road_reshape_renumber, the last stretch first). The cuts and repeats of `splices` (same numbering; may be NULL) move with the road; one that touches a
 * stretch is refused. 0 with `err` and everything untouched. */
int road_redraw_apply(uint8_t **tri, size_t *size, const RoadRedrawList *list, RoadReshapeList *splices, int *added, ExchangeError *err);

#endif
