/* port (pursuit): the chase with several police cars, after High Stakes' rules in our own words and figures. One
 * police car or none keeps the original's chase (ai_police.c). */
#ifndef GAME_RACE_PURSUIT_H
#define GAME_RACE_PURSUIT_H

#include "game/race/race_state.h"

enum { PURSUIT_QUIET_TICKS = 600 };   /* nobody is chased in the race's first ten seconds */

/* The racer's slot the patrol would go after, -1 for none. */
int pursuit_pick(const RaceState *race, const Car *cop);
/* The patrol in slot takes a racer up, or loses the one it follows. */
void pursuit_tick(RaceState *race, Car *cop, int32_t slot);
/* The speed the patrol in slot aims at. */
int32_t pursuit_speed(const RaceState *race, const Car *cop, int32_t slot);

#endif
