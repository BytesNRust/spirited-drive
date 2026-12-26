/* The points of a whole track's road, as the Layout step shows them: handles on nodes of the base road, one every 16 and one on the last until points are
 * inserted or removed, then as stage<n>/points.tsv lists them. A point moved reshapes the road between its neighbours (kit_reshape.h); inserting and
 * removing points does not change the road. Each change is a step of the road's history (kit_road.h). Pure C. */
#ifndef TNFS_EDITOR_KIT_POINTS_H
#define TNFS_EDITOR_KIT_POINTS_H

#include "kit_road.h"

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

#define KIT_POINTS_FILE "points.tsv"
enum { KIT_POINTS_SPACING = 16, KIT_POINTS_MAX = 512 };

typedef struct {
    int count;
    int node[KIT_POINTS_MAX];   /* base node indices, rising, 2 apart at least */
} KitPoints;

/* 1; 0 with `why`: the stage's road or its points file does not read. */
int kit_points_load(const char *kit, int stage, KitPoints *points, char *why, size_t cap);
/* 1 when point `i` can move: the road's first and last nodes stay (a circuit's: the start). */
int kit_points_movable(const KitPoints *points, int i);
/* Point `i` moved by (dx, dz) metres. 1 done, 0 with `why`. */
int kit_points_move(const char *kit, int stage, int i, double dx, double dz, KitRoadHistory *history, char *why, size_t cap);
/* Point `i` raised by dy metres, banked by `bank` degrees more and widened by `width` metres. 1 done, 0 with `why`. */
int kit_points_shape(const char *kit, int stage, int i, double dy, double bank, double width, KitRoadHistory *history, char *why, size_t cap);
/* A point put halfway between points `i` and `i + 1`, or point `i` taken away (not the first or the last). 1 done, 0 with `why`. */
int kit_points_insert(const char *kit, int stage, int i, KitRoadHistory *history, char *why, size_t cap);
int kit_points_remove(const char *kit, int stage, int i, KitRoadHistory *history, char *why, size_t cap);

/* How near the road through three neighbouring nodes is to what a reshape refuses (road_reshape.h): LIMIT at about the tightest curve or the node
 * spacing's ends, TIGHT on a curve under 43 m of radius. */
enum { KIT_ROAD_EASY, KIT_ROAD_TIGHT, KIT_ROAD_LIMIT };
int kit_road_limit(double ax, double az, double bx, double bz, double cx, double cz);

#ifdef __cplusplus
}
#endif

#endif
