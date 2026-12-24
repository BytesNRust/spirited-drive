/* port (pursuit): the chase with several police cars, after High Stakes' rules in our own words and figures. One
 * police car or none keeps the original's chase (ai_police.c). */
#ifndef GAME_RACE_PURSUIT_H
#define GAME_RACE_PURSUIT_H

#include "game/race/race_state.h"

enum { PURSUIT_QUIET_TICKS = 600 };   /* nobody is chased in the race's first ten seconds */

/* 1 for a player in a police car (mod.ini police=yes): the police, one car or several, never go after them. */
int pursuit_ignores(const RaceState *race, int32_t racer);
/* The racer's slot the patrol would go after, -1 for none. */
int pursuit_pick(const RaceState *race, const Car *cop);
/* The patrol in slot takes a racer up, or loses the one it follows. */
void pursuit_tick(RaceState *race, Car *cop, int32_t slot);
/* Once a simulation step, thirty a second: who is slow next to its patrol gets stopped and ticketed, the holds run down, the ticket past the laps' count arrests. */
void pursuit_step(RaceState *race);
/* 1 while the racer is stopped by a patrol, or arrested. */
int pursuit_held(const RaceState *race, int32_t racer);
/* Counts a tick of the patrol in slot tumbling; 1 when it has been at it long enough to be set on the road. */
int pursuit_rolled(RaceState *race, int32_t slot);
/* The speed the patrol in slot aims at. */
int32_t pursuit_speed(const RaceState *race, const Car *cop, int32_t slot);

#endif
