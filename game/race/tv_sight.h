/* port (tv_cameras): what a camera sees over the track: whether the terrain (track_geometry.h) or the scenery's
 * billboards (track_objects.h: trees, signs, the fronts of houses) stand between two places, and how high the ground is
 * under one. Places are in metres. The scenery's 3D models do not count. */
#ifndef TNFS_TV_SIGHT_H
#define TNFS_TV_SIGHT_H

#include "game/race/track_geometry.h"
#include "game/race/track_objects.h"

#include <stdint.h>

typedef struct {
    int (*segment)(const void *ctx, int32_t index, TrackSegment *out);   /* index: any value, wrapped by the road; 0 none */
    const void *ctx;
    /* the scenery standing by the road, from index 0 up; 0 past the last. NULL: none */
    int (*object)(const void *ctx, uint32_t index, TrackObject *out);
    int still;   /* 1: the road and its scenery do not change: read once and kept until tv_sight_forget */
} TvGround;

/* 1 when neither ground nor scenery stands between `eye`, by road node `eye_node`, and `at`, by `at_node` */
int tv_sight_clear(const TvGround *g, const double eye[3], int32_t eye_node, const double at[3], int32_t at_node);
/* drops what was kept of a `still` ground: another road */
void tv_sight_forget(void);
/* the highest ground at x, z near road node `node`; -HUGE_VAL where there is none */
double tv_sight_ground(const TvGround *g, double x, double z, int32_t node);

#endif
