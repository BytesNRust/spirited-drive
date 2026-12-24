/* port (pursuit): the three cones and the three flares before a roadblock (pursuit.h). They stop nobody: a cone a car drives over falls. */
#ifndef TNFS_ROADBLOCK_H
#define TNFS_ROADBLOCK_H

#include "game/race/race_state.h"

enum {
    ROADBLOCK_CONE_NODES = 2,    /* before the first patrol */
    ROADBLOCK_FLARE_NODES = 5
};

typedef enum { ROADBLOCK_CONE, ROADBLOCK_FLARE } RoadblockKind;

/* 1 when one more may be set up. */
int roadblock_room(const RaceState *race);

/* The pieces before a patrol at the node, about `middle` across the road; how long they outlast it is the race's random. */
void roadblock_lay(RaceState *race, int32_t node, int32_t middle, int32_t apart);

/* One step: the cones cars drive over fall; the roadblocks whose bit is not in `held` burn down. */
void roadblock_step(RaceState *race, uint32_t held);

/* Where piece `i` is across the road. */
int32_t roadblock_lateral(const Roadblock *site, int i);

/* The road node of the pieces of a kind, and the world place of piece `i`; 0 when the roadblock is gone. */
int32_t roadblock_node(const Roadblock *site, RoadblockKind kind);
int roadblock_piece(const RaceState *race, const Roadblock *site, RoadblockKind kind, int i, int32_t place[3]);

#endif
