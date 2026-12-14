/* A pinned stretch of a TRI's road reshaped: the nodes `first` and `last` keep their place and heading, the node `at` moves by (dx, dz) metres and the
 * nodes between follow it smoothly. The node count does not change, and every byte outside the stretch is the input's.
 *
 * A track kit keeps its list of such edits (stage<n>/reshape.tsv, KIT_RESHAPE_FILE) over its base road; the build applies it last. An edit names
 * nodes by their base index. A node's scenery, terrain row and light follow it: scenery and rows are turned with the road's heading (they are
 * stored in world axes), light and places are keyed by node index, which road_reshape_built_index keeps.
 *
 * Refused (the input untouched) when a moved part of the road is worse than the input's and past a limit: nodes 4 to 10 m apart, a turn of at most
 * 16.5 degrees a node, a radius of at least 20.9 m, the road's edge and shoulder within half the radius. On the inside of a curve the terrain past
 * the shoulder is held within 0.4 of the radius (more where the input's row already reached further for its radius), so it does not fold. */
#ifndef TNFS_ROAD_RESHAPE_H
#define TNFS_ROAD_RESHAPE_H

#include "formats/exchange.h"

#include <stddef.h>
#include <stdint.h>

#define KIT_RESHAPE_FILE "reshape.tsv"
enum { ROAD_RESHAPE_MAX = 64 };

typedef struct {
    int first, at, last;   /* base node indices, first < at < last, at least 2 apart */
    double dx, dz;         /* metres, the world's x and z at node `at` */
} RoadReshape;

typedef struct {
    int count;
    RoadReshape edit[ROAD_RESHAPE_MAX];
} RoadReshapeList;

typedef struct {
    int moved;            /* nodes whose place changed */
    int tighter_node;     /* the first node on a curve now tighter than the input's, -1 none */
    int slowed;           /* segments whose computer drivers' speed was lowered for such a curve */
    int kept_node;        /* the first node of such a segment whose speed was set by hand and so stays, -1 none */
} RoadReshapeReport;

/* The text of reshape.tsv: a "first at last dx dz" header line and a line of five numbers an edit, tab separated; empty lines and lines that start
 * with # are skipped. 0 with err naming the line otherwise. */
int road_reshape_parse(const char *text, size_t len, RoadReshapeList *list, ExchangeError *err);
/* The text of `list` in out (at most cap bytes with the terminator); its length, 0 when it does not fit. */
size_t road_reshape_format(const RoadReshapeList *list, char *out, size_t cap);

/* How far node `node` follows the edit's move: 1 at `at`, 0 from the stretch's ends outward, flat at all three. */
double road_reshape_weight(const RoadReshape *edit, int node);

/* The list applied to the TRI in place. A segment on a curve the list closed gets its computer drivers' speed (the first byte of its three at
 * 0x15b0c) lowered to the pace the CD's tracks give a curve of that radius, unless it differs from base_speeds, the base road's table at TRI_SPEEDS_OFFSET (3 bytes a
 * segment): a speed set by hand stays. NULL: none is. 1; 0 with err naming the edit or the node, tri untouched. */
int road_reshape_apply(uint8_t *tri, size_t size, const RoadReshapeList *list, const uint8_t *base_speeds, RoadReshapeReport *report, ExchangeError *err);

/* The index in the built road of the base node `node`: itself, while every edit keeps the node count. */
int road_reshape_built_index(const RoadReshapeList *list, int node);

#endif
