/* port (pursuit): the chase with several police cars, after High Stakes' rules in our own words and figures. One
 * police car or none keeps the original's chase (ai_police.c). */
#ifndef GAME_RACE_PURSUIT_H
#define GAME_RACE_PURSUIT_H

#include "game/race/race_state.h"

enum { BLOCK_UNDRAWN, BLOCK_NOT, BLOCK_ACROSS };   /* pursuit.block, of a called patrol */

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
/* What the patrol's car gains in speed, `accel` by its table: more while it is behind the racer it goes after. */
int32_t pursuit_accel(const RaceState *race, const Car *cop, int32_t accel);
/* The racer the car goes after, NULL for none (and for a patrol that still has to turn round). */
const Car *pursuit_chased(const RaceState *race, const Car *cop);
/* Adds the chase to the wish over the patrol's lane slot and the two beside it: the racer is in `racers`; the road's shoulders are the slots inner and outer. */
void pursuit_lanes(const RaceState *race, const Car *cop, int32_t slot, int32_t racers, int32_t inner, int32_t outer, int32_t wish[3]);
/* How far the car still is from the way it turns to, a 24-bit angle; 0 when it is not turning round. */
int32_t pursuit_swing(const RaceState *race, const Car *cop);
/* The nodes from one car to another, the short way round a loop; below 0 behind it. */
int32_t pursuit_nodes_ahead(const RaceState *race, const Car *from, const Car *to);

#endif
