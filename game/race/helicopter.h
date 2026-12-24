/* port (pursuit): the police helicopter: it comes with a chase's first reinforcement and flies over the first of the chased racers. Picture and sound only:
 * it reads the race and nothing in the race reads it, and it draws no random number. */
#ifndef TNFS_HELICOPTER_H
#define TNFS_HELICOPTER_H

#include "game/race/race_state.h"

enum {
    HELICOPTER_SEES_NODES = 50,   /* it follows a racer this near ... */
    HELICOPTER_AHEAD_NODES = 15,  /* ... towards a point this far ahead of them */
    HELICOPTER_ALONE_STEPS = 300  /* with nobody to follow it leaves after ten seconds */
};

/* A patrol was called to the racer: the helicopter sets off behind them, when it is not flying yet. */
void helicopter_call(RaceState *race, int32_t racer);
/* Once a simulation step, thirty a second. */
void helicopter_step(RaceState *race);

#endif
