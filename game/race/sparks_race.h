/* The race's cars to the sparks (race/sparks.h): run after every simulation tick. Only reads the race. */
#ifndef TNFS_SPARKS_RACE_H
#define TNFS_SPARKS_RACE_H

#include "game/race/race_state.h"
#include "game/race/sparks.h"

void sparks_race_tick(Sparks *s, const RaceState *race);

#endif
