#include "game/race/pursuit.h"

#include "game/race/ai_police.h"
#include "game/sys/port_log.h"

#include <stdlib.h>

enum {
    CHASE = 4,                  /* flags_175 */
    ONCOMING = 0x10,
    WAITING = 2,                /* flags_176[0] */
    SEEN_NODES = 26,            /* a speeding racer this near is noticed */
    NEAR_NODES = 13,
    ESCAPE_NODES = 78,
    SPEED_GRACE = 0x20000,      /* 2 m/s over the limit is let go */
    FAR_MARGIN = 0xa0000,       /* far: 10 m/s over the racer's speed or the limit */
    GAP_MARGIN = 0x8000,        /* near: half a m/s more for each node behind */
    BLOCK_SPEED = 0xc0000,      /* ahead of the racer: 12 m/s */
    CRUISE_PERCENT = 119,       /* on patrol, of the limit */
    ESCAPE_SCORE = 3,
    HUMAN_SCORE = 10
};

/* Nodes from the patrol to the car, forward positive; on a circuit, the shorter way round. */
static int32_t nodes_ahead(const RaceState *race, const Car *cop, const Car *car)
{
    int32_t gap = car->node - cop->node;
    const int32_t lap = race->loop_nodes;
    if (race->laps_setting > 1 && lap > 0) {
        if (gap > lap / 2) gap -= lap;
        else if (gap < -lap / 2) gap += lap;
    }
    return gap;
}

static int chaseable(const RaceState *race, int32_t slot)
{
    return race->cars[slot] != NULL && slot <= RACE_PLAYERS && race->players[slot].finish == 0;
}

int pursuit_pick(const RaceState *race, const Car *cop)
{
    int best = -1, best_score = 0;
    for (int32_t i = 0; i < race->racers && i < RACE_CARS; i++) {
        if (!chaseable(race, i)) continue;
        const Car *car = race->cars[i];
        if (abs(nodes_ahead(race, cop, car)) >= SEEN_NODES) continue;
        const int32_t excess = car->ai_speed - ai_police_limit(race, (uint32_t)car->node);
        if (excess <= SPEED_GRACE) continue;
        const int score = (excess >> 16) + ESCAPE_SCORE * race->pursuit.escapes[i] + (i < race->humans ? HUMAN_SCORE : 0);
        if (best < 0 || score > best_score) best = i, best_score = score;
    }
    return best;
}

static int followed(const RaceState *race, int8_t target)
{
    for (int32_t i = 0; i < RACE_CARS; i++)
        if (race->pursuit.target[i] == target) return 1;
    return 0;
}

void pursuit_tick(RaceState *race, Car *cop, int32_t slot)
{
    if (slot < 0 || slot >= RACE_CARS) return;  /* port guard */
    const int8_t target = race->pursuit.target[slot];
    if (target != 0) {
        const int32_t racer = target - 1;
        if (!(cop->flags_175 & CHASE)) {           /* called off (ai_release_cops) */
            race->pursuit.target[slot] = 0;
        } else if (!chaseable(race, racer) || abs(nodes_ahead(race, cop, race->cars[racer])) > ESCAPE_NODES) {
            race->pursuit.target[slot] = 0;
            cop->flags_175 &= (uint8_t)~CHASE;
            if (!followed(race, target)) {
                if (race->pursuit.escapes[racer] < UINT8_MAX) race->pursuit.escapes[racer]++;
                port_log("pursuit: car %d escaped\n", racer);
            }
        }
        return;
    }
    if (race->tick < PURSUIT_QUIET_TICKS) return;
    const int racer = pursuit_pick(race, cop);
    if (racer < 0) return;
    race->pursuit.target[slot] = (int8_t)(racer + 1);
    cop->flags_175 = (uint8_t)((cop->flags_175 & ~ONCOMING) | CHASE);
    cop->flags_176[0] &= (uint8_t)~WAITING;
    port_log("pursuit: slot %d chases car %d\n", slot, racer);
}

int32_t pursuit_speed(const RaceState *race, const Car *cop, int32_t slot)
{
    const int32_t target = slot >= 0 && slot < RACE_CARS ? race->pursuit.target[slot] : 0;
    const Car *car = target != 0 ? race->cars[target - 1] : NULL;
    if (car == NULL) {   /* on patrol, either way: a chase turns the patrol the race's way (pursuit_tick) */
        const int32_t cruise = ai_police_limit(race, (uint32_t)cop->node) / 100 * CRUISE_PERCENT;
        return cop->flags_175 & ONCOMING ? -cruise : cruise;
    }
    const int32_t gap = nodes_ahead(race, cop, car);
    if (gap < 0) return BLOCK_SPEED;
    if (gap <= NEAR_NODES) return car->ai_speed + gap * GAP_MARGIN;
    const int32_t limit = ai_police_limit(race, (uint32_t)cop->node);
    return (car->ai_speed > limit ? car->ai_speed : limit) + FAR_MARGIN;
}
