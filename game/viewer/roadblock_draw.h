/* port (pursuit): the cones and flares of race/roadblock.h drawn with the game's own scaled sprite, in the frame's own palette. Drawn by road row, as the sparks, so the hills and the cars in front hide them. */
#ifndef TNFS_ROADBLOCK_DRAW_H
#define TNFS_ROADBLOCK_DRAW_H

#include "game/gfx/quad.h"

typedef struct {
    const QuadTarget *target;
    const uint8_t *palette;   /* 768 bytes */
    int (*world_screen)(const int32_t place[3], int32_t camera[3], int32_t screen[2]);
} RoadblockHost;

/* Starts a frame: the colours found in the palette. */
void roadblock_draw_frame(const RoadblockHost *host);

/* A cone at a place on the road, standing or lying. */
void roadblock_draw_cone(const int32_t place[3], int standing);

/* A burning flare; the tick makes it flicker. */
void roadblock_draw_flare(const int32_t place[3], uint32_t tick);

/* A spike strip between its two ends. */
void roadblock_draw_spikes(const int32_t left[3], const int32_t right[3]);

#endif
