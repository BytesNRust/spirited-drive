/* port (sparks): the sparks a car throws when its underside hits the road: coming down from a long jump. Particles born at the simulation's tick, their flight a pure function of their age, their randomness their own
 * (never the race's: a replay and the other end of a link are the same with or without them). Pure: no drawing here (viewer/sparks_draw.h). Metres, seconds and race ticks (60 a second, two a simulation step). */
#ifndef TNFS_SPARKS_H
#define TNFS_SPARKS_H

#include <stdint.h>

#include "game/race/tick_rate.h"

enum { SPARKS_MAX = 512, SPARKS_CARS = 16, SPARKS_TICKS_A_SECOND = RACE_TICKS_A_SECOND };

typedef struct {
    float x, y, z;      /* where it was born (metres); y is the road there */
    float vx, vy, vz;   /* metres a second at birth */
    uint32_t born;      /* the tick */
    int32_t node;       /* the road node of its car then */
    uint8_t live, life; /* life in ticks */
} Spark;

typedef struct {
    Spark p[SPARKS_MAX];
    int next;
    uint32_t last_tick[SPARKS_CARS];
    int has_tick[SPARKS_CARS];
} Sparks;

/* What a car gives for a tick. `landed`: this is the tick it came down from a long jump onto asphalt. */
typedef struct {
    int car;
    uint32_t tick;
    int32_t node;
    int landed;
    float speed;        /* metres a second, along `forward` */
    float at[3];        /* the road under the car's middle */
    float forward[2], right[2];   /* unit, x and z */
    int scrape;         /* -1 the left side rubs a hard wall, 1 the right, 0 none; heights and offsets are from `at` */
    float half_width;   /* of the car's body (metres): a scrape's sparks are born just past it */
} SparksEmit;

typedef struct {
    float head[3], tail[3];   /* metres: the streak's ends */
    float heat;               /* 1 new (white yellow) to 0 spent (dark orange) */
} SparkLook;

void sparks_clear(Sparks *s);

/* One tick of one car; once for each tick (the same tick again does nothing, a tick that goes back clears them all). Returns how many it made. */
int sparks_emit(Sparks *s, const SparksEmit *e);

/* How a spark looks at `tick`; 0 when it is not alive (not born, past its life, or back on the road). */
int sparks_look(const Spark *p, uint32_t tick, SparkLook *out);

#endif
