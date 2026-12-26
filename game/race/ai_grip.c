/* port (ai_grip.h) */
#include "game/race/ai_grip.h"

#include "game/race/ai_lanes.h"
#include "game/race/rally_gravel.h"

enum {
    ONE = 0x10000,
    BEND_FULL = 0x20000         /* ai.bend (of 0x1000000 a turn) from which a bend takes the whole cut */
};

int32_t ai_grip_share(const RaceState *race, const Car *car)
{
    if (!race->port_rival_grip || !(car->flags_174 & AI_RACER) || (car->flags_174 & AI_COP)) return ONE;
    if (race->port_rally_gravel == RALLY_GRAVEL_SNOW) return AI_GRIP_SNOW;
    if (car->surface < 0 || car->surface >= RACE_SURFACES) return ONE;
    const int32_t dry = race->port_grip_dry[car->surface], grip = race_car_grip(race, car);
    return dry <= 0 || grip >= dry ? ONE : (int32_t)(((int64_t)grip << 16) / dry);
}

static int32_t root(int32_t v)   /* the square root of a 16.16 in 0..1 */
{
    int64_t r = ONE;
    const int64_t square = (int64_t)v << 16;
    for (int i = 0; i < 20 && r > 0; i++) r = (r + square / r) / 2;
    return (int32_t)r;
}

int32_t ai_grip_pace(const RaceState *race, const Car *car)
{
    const int32_t share = ai_grip_share(race, car);
    if (share == ONE) return ONE;
    int32_t bend = race->ai.bend > 0x800000 ? 0x1000000 - race->ai.bend : race->ai.bend;
    if (bend > BEND_FULL) bend = BEND_FULL;
    return ONE - (int32_t)((int64_t)(ONE - root(share)) * bend / BEND_FULL);
}
