/* port: how long the road is. The exe counts every node 4.8 m (0x30 decimetres), the CD's own spacing; an added track's nodes may stand closer or
 * further apart, so its length is its nodes' own units / 1.25 m. */
#ifndef GAME_RACE_RACE_LENGTH_H
#define GAME_RACE_RACE_LENGTH_H

#include "formats/tri.h"
#include "game/race/race_state.h"

/* Call once the race's track is known: keeps the added track's mean node spacing, none for one of the CD's. */
void race_length_set(RaceState *race, const Tri *tri);

/* The length of `nodes` nodes of the race's road, in decimetres. */
int64_t race_length_dm(const RaceState *race, int32_t nodes);

#endif
