/* Which stopped car breathes vapour (spray v4's exhaust kind), and where: a racer standing within sight of the followed car. Only reads the race. */
#ifndef TNFS_VAPOUR_CAR_H
#define TNFS_VAPOUR_CAR_H

#include "game/race/car_specs.h"
#include "game/race/race_state.h"
#include "game/race/spray_v4.h"

/* Sets e->vapour (0 when this car has none) e->pipe and e->rev, from e's wheels, forward and speed. `followed`: the followed car's slot; `amount`: 1 dry, 2 wet, 3 snow. */
void vapour_car(const RaceState *race, int slot, int followed, int amount, const CarPipes *pipes, const CarSpecs *specs, SprayV4Emit *e);   /* `pipes` NULL: car_pipes_default; `specs` the slot's, NULL: no revving */

#endif
