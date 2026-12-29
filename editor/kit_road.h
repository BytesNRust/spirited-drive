/* Edits of a whole track's road along a stretch of nodes (a track kit, formats/track_kit_paths.h): they are written into the stage's road tables
 * (stage<n>/road/nodes.tsv, segments.tsv, brightness.tsv), so the build, Drive and the zip take them with no step of their own. Only the edited bytes of the TRI change. Undo and Redo keep
 * the table's text as it was and as it became. Pure C. */
#ifndef TNFS_EDITOR_KIT_ROAD_H
#define TNFS_EDITOR_KIT_ROAD_H

#include "formats/tri.h"

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* the walls and shoulders are distances (KIT_ROAD_UNIT); lanes, the wall's kind and the ground past the shoulder are 0..15, a half of a byte for each side;
 * the road property is a byte. The fence (1 bits, its picture 0..31) and the computer drivers' speeds (bytes, m/s) are of a segment: TRI_NODES_PER_SEGMENT
 * nodes have one value. So do the pictures of its terrain strips (0..4 right of the centre outward, 5..9 left): a picture's group (0..47, the kit's c<n>
 * folders) and letter (A..C), as 3 x group + letter */
typedef enum {
    KIT_ROAD_LEFT_WALL, KIT_ROAD_RIGHT_WALL, KIT_ROAD_LEFT_SHOULDER, KIT_ROAD_RIGHT_SHOULDER,
    KIT_ROAD_LEFT_LANES, KIT_ROAD_RIGHT_LANES, KIT_ROAD_LEFT_WALL_KIND, KIT_ROAD_RIGHT_WALL_KIND,
    KIT_ROAD_LEFT_GROUND, KIT_ROAD_RIGHT_GROUND, KIT_ROAD_PROPERTY,
    KIT_ROAD_LEFT_FENCE, KIT_ROAD_RIGHT_FENCE, KIT_ROAD_LOW_FENCE, KIT_ROAD_FENCE_PICTURE, KIT_ROAD_SPEED_LIMIT, KIT_ROAD_CHASE_SPEED, KIT_ROAD_SPEED_CAP,
    KIT_ROAD_TEXTURE,                      /* strip 0's; KIT_ROAD_STRIPS of them */
    KIT_ROAD_FIELDS = KIT_ROAD_TEXTURE + 10
} KitRoadField;

enum { KIT_ROAD_STRIPS = KIT_ROAD_FIELDS - KIT_ROAD_TEXTURE };

#define KIT_ROAD_UNIT 0.125   /* metres in one step of a wall's or a shoulder's distance from the centre */

enum { KIT_ROAD_STEPS = 64 };   /* the edits kept to take back */

typedef struct {
    char *path;
    uint8_t *before, *after;
    size_t before_size, after_size;
} KitRoadStep;

typedef struct {
    KitRoadStep step[KIT_ROAD_STEPS];
    int count, at;   /* the steps kept, and how many of them are done (the rest wait for Redo) */
    int taken_out;   /* a model was taken out (kit_scenery.h): an Undo can show its file again, so a new one does not take its place */
} KitRoadHistory;

int kit_road_max(KitRoadField field);                               /* the highest value the field holds */
int kit_road_span(KitRoadField field);                              /* the nodes that share one value: 1, or TRI_NODES_PER_SEGMENT */
int kit_road_value(const Tri *tri, int node, KitRoadField field);
void kit_road_texture_name(int value, char *out, size_t cap);        /* "37B" */
int kit_road_texture_value(const char *name);                        /* -1 when it names no picture */

/* Sets `field` of nodes first..last of stage `stage` to `value` (0..kit_road_max). 1 done (a value they all have already makes no step), 0 with `why`. */
int kit_road_set(const char *kit, int stage, KitRoadField field, int first, int last, int value, KitRoadHistory *history, char *why, size_t cap);
/* The terrain's row at a node: the road's middle and 5 points to each side, the game's own order (0 middle, 1..5 right, 6..10 left, outward). Metres:
 * `side` from the middle (left negative), `height` over the node. */
enum { KIT_ROAD_POINTS = 11 };
#define KIT_ROAD_HEIGHT_UNIT (1.0 / 128.0)   /* metres in one step of a row's height */

typedef struct {
    double side, height;
} KitRoadPoint;

void kit_road_profile(const Tri *tri, int node, KitRoadPoint out[KIT_ROAD_POINTS]);
/* The height (the TRI's y, metres) of the terrain at (x, z) on the plan, near node `node`: of the strip that covers the point, else of the nearest
 * row's edge. */
double kit_road_ground(const Tri *tri, int node, double x, double z);
/* Raises (negative: lowers) point 1..10 of the rows of nodes first..last by `steps` of KIT_ROAD_HEIGHT_UNIT; the other points stay. 1 done, 0 with `why`. */
int kit_road_raise(const char *kit, int stage, int point, int first, int last, int steps, KitRoadHistory *history, char *why, size_t cap);

/* Evens point 1..10 out over nodes first..last (3 or more): each between the ends takes the mean height of itself and its two neighbours, as they were. */
int kit_road_smooth(const char *kit, int stage, int point, int first, int last, KitRoadHistory *history, char *why, size_t cap);

int kit_road_can(const KitRoadHistory *history, int redo);
/* Takes the last edit back (redo: makes it again). 0 with `why` when there is none, or the table was changed outside since. */
int kit_road_step(KitRoadHistory *history, int redo, char *why, size_t cap);
/* A step made by another editor of the kit's tables (kit_scenery.h): the history takes its path and texts. */
void kit_road_remember(KitRoadHistory *history, KitRoadStep step);
void kit_road_history_free(KitRoadHistory *history);

#ifdef __cplusplus
}
#endif

#endif
