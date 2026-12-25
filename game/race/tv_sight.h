/* port (tv_cameras): what a camera sees over the track's terrain (track_geometry.h): whether the ground stands between
 * two places, and how high it is under one. Places are in metres. Only the terrain: not the trees or the buildings. */
#ifndef TNFS_TV_SIGHT_H
#define TNFS_TV_SIGHT_H

#include "game/race/track_geometry.h"

#include <stdint.h>

typedef struct {
    int (*segment)(const void *ctx, int32_t index, TrackSegment *out);   /* index: any value, wrapped by the road; 0 none */
    const void *ctx;
} TvGround;

/* 1 when no ground stands between `eye`, by road node `eye_node`, and `at`, by `at_node` */
int tv_sight_clear(const TvGround *g, const double eye[3], int32_t eye_node, const double at[3], int32_t at_node);
/* the highest ground at x, z near road node `node`; -HUGE_VAL where there is none */
double tv_sight_ground(const TvGround *g, double x, double z, int32_t node);

#endif
