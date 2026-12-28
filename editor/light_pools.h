/* Which segments of the road have a lamp texture, so a tunnel or hall with lamp pools: the game hangs them there (game/race/tunnel_lamps.h), from the look's own list and from the
 * yellow marks of the track's masks (game/race/track_mask.h). The Tunnels table shades the values that act on pools only where there are none. Pure C, no window. */
#ifndef TNFS_EDITOR_LIGHT_POOLS_H
#define TNFS_EDITOR_LIGHT_POOLS_H

#include <stdint.h>

#include "formats/tri.h"

enum { LIGHT_POOL_SEGMENTS = 600 };   /* the TRI's capacity (core/formats/tri.h) */

typedef struct {
    int known;                              /* 0: the road was not read, so nothing is shaded */
    unsigned segments;
    uint8_t lamp[LIGHT_POOL_SEGMENTS];      /* 1: a texture of the segment is a lamp's */
} LightPools;

/* `tri_path`'s road seen with the look `look` ("AL1".."TR7", "CY2"; "" for none). `mask_dirs`: folders that hold slot_NN.png; "" or a missing one adds nothing. */
void light_pools_read(LightPools *out, const char *tri_path, const char *look, const char *const *mask_dirs, int dirs);
/* 1 when a segment of the nodes from..to has a lamp texture, or the road is not known */
int light_pools_in(const LightPools *pools, unsigned from, unsigned to);

#endif
