/* port (sparks): the race's sparks in the view. Stepped on the sim's tick (view_spray.c's hook), drawn by road row. */
#ifndef TNFS_VIEW_SPARKS_H
#define TNFS_VIEW_SPARKS_H

#include "game/race/race_state.h"

void view_sparks_tick(const RaceState *race);
void view_sparks_frame(void);
void view_sparks_row(int32_t node);

#endif
