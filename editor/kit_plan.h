/* The plan view of a whole track's stage (a track kit, formats/track_kit_paths.h): read only, from the TRI the stage's road tables build, so what is
 * drawn is what Drive races. World metres, x and z as the editor's trace has them. Pure C. */
#ifndef TNFS_EDITOR_KIT_PLAN_H
#define TNFS_EDITOR_KIT_PLAN_H

#include "kit_reshape.h"
#include "formats/tri.h"
#include "kit_road.h"
#include "view.h"

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct {
    double x, z;
} KitPlanPoint;

typedef struct {
    int stage;   /* 1.., the stage that was asked for */
    int nodes;   /* 0 when nothing is loaded */
    int circuit;
    int marks;
    KitPlanPoint centre[TRI_NODE_CAPACITY];
    KitPlanPoint left[TRI_NODE_CAPACITY], right[TRI_NODE_CAPACITY];   /* the terrain rows' outermost points */
    KitPlanPoint mark[TRI_SCENERY_MAX];                              /* the scenery objects */
    float height[TRI_NODE_CAPACITY], bank[TRI_NODE_CAPACITY], width[TRI_NODE_CAPACITY];   /* the road itself: metres up, degrees (positive: the right side down), metres wide */
    uint8_t field[KIT_ROAD_FIELDS][TRI_NODE_CAPACITY];               /* each field's value (kit_road.h) */
    KitRoadPoint profile[TRI_NODE_CAPACITY][KIT_ROAD_POINTS];        /* the terrain's rows */
    uint8_t changed[TRI_NODE_CAPACITY];                              /* 1: a field or the row is not the base's */
    int reshaped;                                                    /* 1: the road is moved by the stage's reshape.tsv (kit_reshape.h) */
    KitPlanPoint base[TRI_NODE_CAPACITY];                            /* reshaped: where each node is before the list moves it */
    double turn[TRI_NODE_CAPACITY];                                  /* and how far the list turns it, radians */
    int splices;                                                     /* the list's cuts and repeats (in base nodes, as everything above is) */
    RoadSplice splice[ROAD_SPLICE_MAX];
    int redraws;                                                     /* the stretches drawn anew (stage<n>/redraw.tsv) */
    KitRedrawn redraw[ROAD_REDRAWS_MAX];
    int built_nodes;                                                 /* the node count they make */
    int scenery_left;                                                /* objects of the repeated stretches that did not fit the road's table */
    KitPlanPoint built[TRI_NODE_CAPACITY];                           /* splices or redraws: the road they make */
    uint8_t light[TRI_NODE_CAPACITY];                                /* KIT_PLAN_TUNNEL, KIT_PLAN_LAMP: what light.txt and places.txt put on the node; KIT_PLAN_ROOF: the road property's own roof */
} KitPlan;

enum { KIT_PLAN_TUNNEL = 1, KIT_PLAN_LAMP = 2, KIT_PLAN_ROOF = 4 };

/* Stage `stage` of the kit at `kit` into `out`. 0 with `why`, and `out` empty, when it does not build. */
int kit_plan_load(const char *kit, int stage, KitPlan *out, char *why, size_t cap);
void kit_plan_free(KitPlan *plan);

/* A place on the plan's road as a place of the road before it was reshaped, where the kit's tables (kit_scenery.h) put it. */
void kit_plan_to_base(const KitPlan *plan, double *x, double *z);

#define KIT_PLAN_SCALE_MIN 0.005   /* pixels a metre: a stage of the CD is over 11 km, far past what the editor's own tracks need (VIEW_SCALE_MIN) */

/* `v` over the whole plan in a window of width x height pixels */
void kit_plan_fit(const KitPlan *plan, View *v, int width, int height);

#ifdef __cplusplus
}
#endif

#endif
