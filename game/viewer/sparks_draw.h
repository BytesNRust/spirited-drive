/* port (sparks): the particles of race/sparks.h drawn as short streaks of one to a few pixels, white yellow when new through orange to a dark orange, in the frame's own palette. Drawn by road row, as the spray, so the
 * hills and the cars in front hide them. */
#ifndef TNFS_SPARKS_DRAW_H
#define TNFS_SPARKS_DRAW_H

#include "game/gfx/quad.h"
#include "game/race/sparks.h"

typedef struct {
    const QuadTarget *target;
    const uint8_t *palette;   /* 768 bytes */
    int (*world_screen)(const int32_t place[3], int32_t camera[3], int32_t screen[2]);
    int height;               /* the target's: a streak's thickness */
} SparksHost;

/* Starts a frame: the three colours found in the palette, the tick the sparks are seen at. */
void sparks_draw_frame(const SparksHost *host, const Sparks *sparks, uint32_t tick);

/* The sparks born on a road row. */
void sparks_draw_row(int32_t node);

#endif
