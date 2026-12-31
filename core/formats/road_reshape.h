/* A pinned stretch of a TRI's road reshaped: the nodes `first` and `last` keep their place and heading, the node `at` moves by (dx, dz) metres - and,
 * if the edit says so, rises, banks and widens - and the nodes between follow it smoothly. The node count does not change, and every byte outside the stretch is the input's.
 *
 * A track kit keeps its list of such edits (stage<n>/reshape.tsv, KIT_RESHAPE_FILE) over its base road; the build applies it last. An edit names
 * nodes by their base index. A node's scenery, terrain row and light follow it: scenery and rows are turned with the road's heading (they are
 * stored in world axes), light and places are keyed by node index. A node that rises takes its rows and objects with it; a bank tilts them; a
 * width moves the road's edge (rows, verge and barrier bytes) and the objects past it.
 *
 * The same list may cut or repeat whole segments (RoadSplice, road_reshape_splice), which changes the node count: road_reshape_built_index says
 * where a base node went and road_reshape_remap moves the light and places lines with it.
 *
 * Refused (the input untouched) when a moved part of the road is worse than the input's and past a limit: nodes 4 to 10 m apart, a turn of at most
 * 16.5 degrees a node, a radius of at least 20.9 m, the road's edge and shoulder within half the radius, the generator's steepest grade and most bank, a width of 2 to 30 m. On the inside of a curve the terrain past
 * the shoulder is held within 0.4 of the radius (more where the input's row already reached further for its radius), so it does not fold. */
#ifndef TNFS_ROAD_RESHAPE_H
#define TNFS_ROAD_RESHAPE_H

#include "formats/exchange.h"

#include <stddef.h>
#include <stdint.h>

#define KIT_RESHAPE_FILE "reshape.tsv"
enum { ROAD_RESHAPE_MAX = 64, ROAD_SPLICE_MAX = 32, ROAD_WIDTH_MAX = 32, ROAD_WIDTH_RAMP = 8 };

typedef struct {
    int first, at, last;   /* base node indices, first < at < last, at least 2 apart */
    double dx, dz;         /* metres, the world's x and z at node `at` */
    double dy, bank, width;   /* and there: metres up, degrees more bank (positive: the right side down), metres more road (half a side) */
} RoadReshape;

/* Whole segments inserted or cut, in base node indices: nodes > 0, a copy of the `nodes` nodes before `at` goes in before `at` (the stretch is
 * repeated); nodes < 0, the -nodes nodes from `at` are cut. The road after it moves as one rigid piece onto the join. */
typedef struct {
    int at, nodes;
} RoadSplice;

/* The road's width set: the nodes `first` to `last` are `metres` wide (tarmac edge to edge), and ROAD_WIDTH_RAMP nodes on each side ease into it. A
 * later line wins over an earlier one; the edits' widenings are added on top. */
typedef struct {
    int first, last;
    double metres;
} RoadWidth;

typedef struct {
    int count;
    RoadReshape edit[ROAD_RESHAPE_MAX];
    int splice_count;
    RoadSplice splice[ROAD_SPLICE_MAX];
    int width_count;
    RoadWidth width[ROAD_WIDTH_MAX];
} RoadReshapeList;

typedef struct {
    int moved;            /* nodes whose place changed */
    int tighter_node;     /* the first node on a curve now tighter than the input's, -1 none */
    int slowed;           /* segments whose computer drivers' speed was lowered for such a curve */
    int kept_node;        /* the first node of such a segment whose speed was set by hand and so stays, -1 none */
    int refused_node;     /* when refused for a limit of the road: the node, -1 otherwise */
    const char *refused;  /* and why in plain words, NULL otherwise */
} RoadReshapeReport;

/* The text of reshape.tsv: a "first at last dx dz" header line and a line of five numbers an edit, tab separated; empty lines and lines that start
 * with # are skipped, and a "width first last metres" line sets a stretch's width. 0 with err naming the line otherwise. */
int road_reshape_parse(const char *text, size_t len, RoadReshapeList *list, ExchangeError *err);
/* The text of `list` in out (at most cap bytes with the terminator); its length, 0 when it does not fit. */
size_t road_reshape_format(const RoadReshapeList *list, char *out, size_t cap);

/* How far node `node` follows the edit's move: 1 at `at`, 0 from the stretch's ends outward, flat at all three. */
double road_reshape_weight(const RoadReshape *edit, int node);

/* The list's splices made on a TRI (after road_reshape_apply, which keeps the node count): a new TRI in *out (malloc'd, *out_size bytes); the
 * input's bytes when there is none. Nodes, terrain, speeds and scenery follow their base node (cut scenery is dropped, a repeated node's objects stand in
 * the copy too, as far as the table's TRI_SCENERY_MAX records go: road_reshape_scenery_left). Refused: a
 * circuit (its ring is a power of two), parts of segments, a cut of the first segment or past the end, a copy of nodes before the start, stretches
 * that overlap, a road left under 8 or over 599 segments. 1; 0 with err naming the splice, *out NULL. */
int road_reshape_splice(const uint8_t *tri, size_t size, const RoadReshapeList *list, uint8_t **out, size_t *out_size, ExchangeError *err);

/* The list applied to the TRI in place. A segment on a curve the list closed gets its computer drivers' speed (the first byte of its three at
 * 0x15b0c) lowered to the pace the CD's tracks give a curve of that radius, unless it differs from base_speeds, the base road's table at TRI_SPEEDS_OFFSET (3 bytes a
 * segment): a speed set by hand stays. NULL: none is. 1; 0 with err naming the edit or the node, tri untouched. */
int road_reshape_apply(uint8_t *tri, size_t size, const RoadReshapeList *list, const uint8_t *base_speeds, RoadReshapeReport *report, ExchangeError *err);

/* How many objects of the repeated stretches do not fit in the TRI's table (the CD's roads hold up to 998 of its 1000); 0 when the TRI cannot be read */
int road_reshape_scenery_left(const uint8_t *tri, size_t size, const RoadReshapeList *list);

/* The road from node `from` on (`count` nodes and the closing one) carried as one rigid piece: turned by `turn` (14-bit, positive to the right) about
 * node `from`, which lands on `to` (x y z, 16.16). Its terrain rows and the objects of its nodes turn with it. */
void road_reshape_carry(uint8_t *header, uint8_t *terrain, uint8_t *scenery, uint32_t records, int from, int count, int turn, const int32_t to[3]);

/* A built light or places file's node numbers moved to the spliced road's: a range (tunnel, canyon, car_dim, brightness, tone, rows, a ranged
 * tunnel_look) keeps the nodes left of it, a range, a lamp or a paint line all cut goes; what lights a repeated node lights the copy too (a range
 * as more lines where it cannot be one; no range is copied where the game's 64 lines of a kind would not hold them); every other byte stays. The text is malloc'd, *out_len bytes; NULL out of memory. */
char *road_reshape_remap(const RoadReshapeList *list, const char *text, size_t len, size_t *out_len);

/* The speed the CD's tracks give a curve of `radius` metres, m/s: between the medians of their segments' first byte by radius; INFINITY on one so gentle
 * (500 m or more) that it is taken flat out. */
double road_curve_pace(double radius);

/* The same for a stretch drawn anew (formats/road_redraw.h): nodes [first, last) are gone and those from `last` on are `delta` further. A lamp or a paint
 * line of a gone node goes; a range keeps what it has outside, and one that reaches across the stretch covers the new nodes too. */
char *road_reshape_renumber(const char *text, size_t len, int first, int last, int delta, size_t *out_len);

/* The index in the built road of the base node `node`: moved by the splices before it, -1 when it is cut (the pinned edits keep it). */
int road_reshape_built_index(const RoadReshapeList *list, int node);

#endif
