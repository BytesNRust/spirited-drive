/* port (pursuit): the spike strips (pursuit.h) and the flat tyres they leave. A strip lies in one lane, blinks before it bites, and is gone
 * once a racer has driven over it or its patrol is far. The wheels of a side go flat together: both axles cross it. */
#ifndef TNFS_SPIKES_H
#define TNFS_SPIKES_H

#include "game/race/race_state.h"

enum {
    SPIKES_ARMING = 60,        /* two seconds */
    SPIKES_AWAY_NODES = 40,    /* the patrol this far from it: taken up */
    SPIKES_FLAT_STEPS = 900,   /* flat for half a minute */
    SPIKES_LEFT = 1, SPIKES_RIGHT = 2
};

/* The patrol in slot leaves a strip `width` long where it is. */
void spikes_lay(RaceState *race, int32_t slot, int32_t width);
/* One step: the strips blink, bite and are taken up; the flat tyres' time runs down. */
void spikes_step(RaceState *race);
int spikes_armed(const SpikeStrip *strip);
/* The car's sides with flat tyres, 0 for none. */
int spikes_flat(const RaceState *race, int32_t slot);

/* What flat tyres do to a car the physics drive: the axles' load that grips, a pull against the way it goes (m/s2, 16.16), and
 * the turn a second towards the flat side (24-bit angle); as given, 0 and 0 on whole tyres. */
int32_t spikes_grip(const RaceState *race, const Car *car, int32_t load);
int32_t spikes_drag(const RaceState *race, const Car *car);
int32_t spikes_drift(const RaceState *race, const Car *car);
/* and to a computer's: the speed it aims at. */
int32_t spikes_speed(const RaceState *race, const Car *car, int32_t speed);

/* The world place of the strip's left (0) or right end. */
void spikes_end(const RaceState *race, const SpikeStrip *strip, int right, int32_t place[3]);

#endif
