#include "game/race/pursuit.h"

#include "game/race/ai_police.h"
#include "game/race/car_held.h"
#include "game/race/car_registry.h"
#include "game/sys/port_log.h"

#include <stdlib.h>

enum {
    CHASE = 4,                  /* flags_175 */
    ONCOMING = 0x10,
    WAITING = 2,                /* flags_176[0] */
    SIREN = 8,                  /* the same byte: the original's police car behind the player has it on (ai_police.c LOST) */
    SEEN_NODES = 26,            /* a speeding racer this near is noticed */
    NEAR_NODES = 13,
    ESCAPE_NODES = 78,
    SPEED_GRACE = 0x20000,      /* 2 m/s over the limit is let go */
    FAR_MARGIN = 0xa0000,       /* far: 10 m/s over the racer's speed or the limit */
    GAP_MARGIN = 0x8000,        /* near: half a m/s more for each node behind */
    BLOCK_SPEED = 0xc0000,      /* ahead of the racer: 12 m/s */
    BESIDE_NODES = 2,           /* a node is some 6 m; a racer that all but stopped this near is within the stop's reach */
    BACK_SPEED = 0x9cccd,       /* past it: 9.8 m/s backwards ... */
    CLOSE_SPEED = 0x80000,      /* ... and behind it: at least 8 m/s more than the racer */
    CRUISE_PERCENT = 119,       /* on patrol, of the limit */
    ESCAPE_SCORE = 3,
    HUMAN_SCORE = 10,
    STOP_METRES = 20,           /* a patrol this near ... */
    STOP_SPEED = 0xb2e14,       /* ... a racer under 40 km/h (11.18 m/s) ... */
    STOP_TICKS = 90,            /* ... for three seconds stops them; off the throttle a player's wait is half */
    HELD_TICKS = 180,           /* six seconds stopped */
    ALONE_TICKS = 420,          /* and fourteen more before they can be chased again */
    ARRESTED = UINT16_MAX,
    ROLLED_TICKS = 180,         /* a patrol tumbling this long is set on the road */
    HELD_PHYSICS = 1,
    END_ARRESTED = 4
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

int pursuit_ignores(const RaceState *race, int32_t racer)
{
    return racer >= 0 && racer < race->humans && racer < RACE_PLAYERS && car_registry_police(race->entries[racer].car);
}

int pursuit_pick(const RaceState *race, const Car *cop)
{
    int best = -1, best_score = 0;
    for (int32_t i = 0; i < race->racers && i < RACE_CARS; i++) {
        if (!chaseable(race, i) || race->pursuit.stopped[i] != 0 || pursuit_ignores(race, i)) continue;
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

int pursuit_held(const RaceState *race, int32_t racer)
{
    return racer >= 0 && racer < RACE_CARS && race->pursuit.stopped[racer] > ALONE_TICKS;
}

int pursuit_rolled(RaceState *race, int32_t slot)
{
    if (slot < 0 || slot >= RACE_CARS || ++race->pursuit.rolled[slot] < ROLLED_TICKS) return 0;  /* port guard */
    race->pursuit.rolled[slot] = 0;
    return 1;
}

static void let_go(RaceState *race, int32_t slot)
{
    race->pursuit.target[slot] = 0;
    if (race->cars[slot] == NULL) return;
    race->cars[slot]->flags_175 &= (uint8_t)~CHASE;
    race->cars[slot]->flags_176[0] &= (uint8_t)~SIREN;
}

/* The nearest patrol after the racer within the stop's reach, -1 for none. */
static int32_t patrol_at(const RaceState *race, int32_t racer)
{
    const Car *car = race->cars[racer];
    int32_t best = -1;
    int64_t best_square = (int64_t)STOP_METRES * STOP_METRES;
    for (int32_t i = 0; i < RACE_CARS; i++) {
        const Car *cop = race->cars[i];
        if (race->pursuit.target[i] != racer + 1 || cop == NULL) continue;
        const int64_t dx = (car->x - cop->x) >> 16, dz = (car->z - cop->z) >> 16;
        if (dx * dx + dz * dz < best_square) best = i, best_square = dx * dx + dz * dz;
    }
    return best;
}

/* The ticket: the nearest patrol stays and the rest go back on patrol; past the laps' count it is the arrest. */
static void stop_racer(RaceState *race, int32_t racer, int32_t stayer)
{
    for (int32_t i = 0; i < RACE_CARS; i++)
        if (i != stayer && race->pursuit.target[i] == racer + 1) let_go(race, i);
    race->cars[stayer]->flags_176[0] &= (uint8_t)~SIREN;   /* its lights stay on, as the original's */
    if (race->pursuit.tickets[racer] < UINT8_MAX) race->pursuit.tickets[racer]++;
    const int arrest = race->pursuit.tickets[racer] > race->laps_setting;
    race->pursuit.stopped[racer] = arrest ? ARRESTED : HELD_TICKS + ALONE_TICKS;
    port_log("pursuit: car %d %s, ticket %d\n", racer, arrest ? "arrested" : "stopped", race->pursuit.tickets[racer]);
    if (racer >= race->humans) return;   /* a computer car is held by its speed (ai_manager.c) */
    PlayerRecord *record = &race->players[racer];
    Car *car = race->cars[racer];
    if (race->phase == 1) record->police_stops[0]++;
    race_stop_notice_first(race);
    car->unknown_148 = HELD_TICKS;
    car->physics = HELD_PHYSICS;
    car_beside_road(car, race, 1);
    if (arrest && race->phase == 1) {
        race->end_request = END_ARRESTED;
        race->end_state = END_ARRESTED;
        record->finish = 0;
        record->unknown_1c8 = 0;
    }
}

void pursuit_step(RaceState *race)
{
    for (int32_t r = 0; r <= RACE_PLAYERS; r++) {
        uint16_t *const stopped = &race->pursuit.stopped[r];
        if (*stopped != 0) {
            if (*stopped != ARRESTED && --*stopped == ALONE_TICKS)
                for (int32_t i = 0; i < RACE_CARS; i++)
                    if (race->pursuit.target[i] == r + 1) let_go(race, i);
            continue;
        }
        const int32_t stayer = chaseable(race, r) ? patrol_at(race, r) : -1;
        if (stayer < 0 || abs(race->cars[r]->speed) >= STOP_SPEED) {
            race->pursuit.near_ticks[r] = 0;
            continue;
        }
        race->pursuit.near_ticks[r] += r < race->humans && race->cars[r]->throttle == 0 ? 2 : 1;
        if (race->pursuit.near_ticks[r] < STOP_TICKS) continue;
        race->pursuit.near_ticks[r] = 0;
        stop_racer(race, r, stayer);
    }
}

void pursuit_tick(RaceState *race, Car *cop, int32_t slot)
{
    if (slot < 0 || slot >= RACE_CARS) return;  /* port guard */
    const int8_t target = race->pursuit.target[slot];
    if (target != 0) {
        const int32_t racer = target - 1;
        if (!(cop->flags_175 & CHASE)) {           /* called off (ai_release_cops) */
            let_go(race, slot);
        } else if (!chaseable(race, racer) || abs(nodes_ahead(race, cop, race->cars[racer])) > ESCAPE_NODES) {
            let_go(race, slot);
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
    cop->flags_176[0] = (uint8_t)((cop->flags_176[0] & ~WAITING) | SIREN);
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
    if (pursuit_held(race, target - 1)) return 0;   /* stays by the car it stopped */
    const int32_t gap = nodes_ahead(race, cop, car);
    const int slow = abs(car->speed) < STOP_SPEED;
    if (gap < 0) return !slow ? BLOCK_SPEED : gap < -BESIDE_NODES ? -BACK_SPEED : 0;
    if (slow && gap > BESIDE_NODES) return car->ai_speed + (gap * GAP_MARGIN > CLOSE_SPEED ? gap * GAP_MARGIN : CLOSE_SPEED);
    if (gap <= NEAR_NODES) return car->ai_speed + gap * GAP_MARGIN;
    const int32_t limit = ai_police_limit(race, (uint32_t)cop->node);
    return (car->ai_speed > limit ? car->ai_speed : limit) + FAR_MARGIN;
}
