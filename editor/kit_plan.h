/* The plan view of a whole track's stage (a track kit, formats/track_kit_paths.h): read only, from the TRI the stage's road tables build, so what is
 * drawn is what Drive races. World metres, x and z as the editor's trace has them. Pure C. */
#ifndef TNFS_EDITOR_KIT_PLAN_H
#define TNFS_EDITOR_KIT_PLAN_H

#include "formats/tri.h"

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
} KitPlan;

/* Stage `stage` of the kit at `kit` into `out`. 0 with `why`, and `out` empty, when it does not build. */
int kit_plan_load(const char *kit, int stage, KitPlan *out, char *why, size_t cap);
void kit_plan_free(KitPlan *plan);

#ifdef __cplusplus
}
#endif

#endif
