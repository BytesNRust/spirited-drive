#include "game/race/pursuit.h"

#include "game/race/ai_lanes.h"
#include "game/race/ai_police.h"
#include "game/race/car_held.h"
#include "game/race/car_registry.h"
#include "game/race/helicopter.h"
#include "game/race/roadblock.h"
#include "game/race/spikes.h"
#include "game/sys/port_log.h"

#include <stdlib.h>

enum {
    CHASE = 4,                  /* flags_175 */
    ONCOMING = 0x10,
    ACTIVE = 4,                 /* flags_51a */
    WAITING = 2,                /* flags_176[0] */
    SIREN = 8,                  /* the same byte: the original's police car behind the player has it on (ai_police.c LOST) */
    SEEN_NODES = 26,            /* a speeding racer this near is noticed */
    NEAR_NODES = 13,
    ESCAPE_NODES = 78,
    SPEED_GRACE = 0x20000,      /* 2 m/s over the limit is let go */
    FAR_MARGIN = 0xa0000,       /* far: 10 m/s over the racer's speed or the limit */
    NEAR_MARGIN = 0x20000,      /* near: 2 m/s over the racer's, and a share of the rest up to the far speed by the nodes behind */
    FALL_BACK_SPEED = 0xc0000,  /* ahead of the racer: 12 m/s ... */
    BLOCK_FIFTHS = 4,           /* ... but the nearest one holds it up, at four fifths of its speed */
    BESIDE_LANE_NODES = 7,      /* this near behind the racer, the patrol goes for the lane beside it */
    LANE_PULL = 0x140000,       /* in a lane's wish: as 20 m/s of a slower car ahead, less than a shoulder keeps off (ai_manager_tick.c) */
    TURN_SPEED = 0x20000,       /* coming the other way it turns round under 2 m/s ... */
    CLEAR_NODES = 8,            /* ... with no car this near ... */
    TURN_WAIT = 30,             /* ... or after four seconds of waiting, in the manager's ticks */
    SWING_STEPS = 45,           /* the half turn takes a second and a half */
    HALF_TURN = 0x800000,       /* 24-bit angles */
    SLOW_MARGIN = 0x8000,       /* beside one that all but stopped: half a m/s for each node behind */
    BESIDE_NODES = 2,           /* a node is some 6 m; a racer that all but stopped this near is within the stop's reach */
    BACK_SPEED = 0x9cccd,       /* past it: 9.8 m/s backwards ... */
    CLOSE_SPEED = 0x80000,      /* ... and behind it: at least 8 m/s more than the racer */
    CHASE_ACCEL = 2,            /* behind the racer it picks up speed this many times as fast as the car's table says */
    PLACE_NODES = 3,            /* the third patrol behind a racer keeps this far off, the fourth twice */
    FIRST_CALL = 300,           /* one patrol after a racer calls another in ten seconds ... */
    NEXT_CALL = 600,            /* ... and more than one in twenty */
    READY_NODES = 60,           /* a called patrol ahead gets up to speed when the racer is this near */
    COME_NODES = 150,           /* called from further ahead than this it comes towards the racer ... */
    FACE_NODES = 120,           /* ... and turns the race's way this near: some 700 m, where nobody sees it done at once */
    BLOCK_SECONDS = 30,         /* a called patrol may set a roadblock up when the racer is this far off ... */
    NODE_METRES = 6,
    BLOCK_LANES = 4,            /* ... on a road of fewer lanes */
    BLOCK_APART = 4,            /* the nodes between its two cars */
    BLOCK_STEPS = 17,           /* how far across they stand, in the half turn's steps: 64 degrees and up to seven steps more */
    BLOCK_SPREAD = 8,
    BLOCK_PASSED = 2,           /* past it by this many nodes the racer is chased by both */
    SPIKES_SECONDS = 10,        /* with no roadblock it may leave spikes when the racer is this far off, one time in three */
    SPIKES_CHANCE = 3,
    PHYSICS_CRASHED = 4,
    PHYSICS_CRASHED_B = 5,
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

enum { BLOCK_UNDRAWN, BLOCK_NOT, BLOCK_ACROSS };   /* pursuit.block, of a called patrol */

/* Nodes from the patrol to the car, forward positive; on a circuit, the shorter way round. */
static int32_t nodes_ahead(const RaceState *race, const Car *cop, const Car *car)
{
    int32_t gap = car->node - cop->node;
    const int32_t lap = race->loop_nodes;
    if ((race->circuit != 0 || race->laps_setting > 1) && lap > 0) {
        if (gap > lap / 2) gap -= lap;
        else if (gap < -lap / 2) gap += lap;
    }
    return gap;
}

int32_t pursuit_nodes_ahead(const RaceState *race, const Car *from, const Car *to)
{
    return nodes_ahead(race, from, to);
}

static int chaseable(const RaceState *race, int32_t slot)
{
    return race->cars[slot] != NULL && slot <= RACE_PLAYERS && race->players[slot].finish == 0;
}

int pursuit_ignores(const RaceState *race, int32_t racer)
{
    return racer >= 0 && racer < race->humans && racer < RACE_PLAYERS && car_registry_police(race->entries[racer].car);
}

/* How much the car is over the limit where it is. */
static int32_t excess_of(const RaceState *race, const Car *car)
{
    return car->ai_speed - ai_police_limit(race, (uint32_t)car->node);
}

int pursuit_pick(const RaceState *race, const Car *cop)
{
    int best = -1, best_score = 0;
    for (int32_t i = 0; i < race->racers && i < RACE_CARS; i++) {
        if (!chaseable(race, i) || race->pursuit.stopped[i] != 0 || pursuit_ignores(race, i)) continue;
        const Car *car = race->cars[i];
        if (abs(nodes_ahead(race, cop, car)) >= SEEN_NODES) continue;
        const int32_t excess = excess_of(race, car);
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

/* Whether the patrol in slot has yet to face the race's way. */
static int turns(const RaceState *race, int32_t slot)
{
    return race->pursuit.turning[slot] != 0 || race->pursuit.swing[slot] > 1;
}

/* The patrol that holds up the racer `target` - 1: the nearest one ahead of it, the lower slot of two; -1 for none. */
static int32_t blocker(const RaceState *race, int32_t target)
{
    int32_t best = -1, best_ahead = 0;
    for (int32_t i = 0; i < RACE_CARS; i++) {
        if (race->pursuit.target[i] != target || race->cars[i] == NULL || turns(race, i)) continue;
        const int32_t ahead = -nodes_ahead(race, race->cars[i], race->cars[target - 1]);
        if (ahead > 0 && (best < 0 || ahead < best_ahead)) best = i, best_ahead = ahead;
    }
    return best;
}

/* The patrol's place in the line behind its racer: 0 for the nearest, the lower slot of two first; -1 when it is ahead. */
static int32_t place_behind(const RaceState *race, int32_t slot)
{
    const int8_t target = race->pursuit.target[slot];
    const int32_t gap = nodes_ahead(race, race->cars[slot], race->cars[target - 1]);
    if (gap < 0) return -1;
    int32_t place = 0;
    for (int32_t i = 0; i < RACE_CARS; i++) {
        if (i == slot || race->pursuit.target[i] != target || race->cars[i] == NULL || turns(race, i)) continue;
        const int32_t other = nodes_ahead(race, race->cars[i], race->cars[target - 1]);
        if (other >= 0 && (other < gap || (other == gap && i < slot))) place++;
    }
    return place;
}

static int road_clear(const RaceState *race, const Car *cop)
{
    for (int32_t i = 0; i < RACE_CARS; i++) {
        const Car *car = race->cars[i];
        if (car != NULL && car != cop && (car->flags_51a & ACTIVE) && abs(nodes_ahead(race, cop, car)) < CLEAR_NODES) return 0;
    }
    return 1;
}

/* A patrol that came the other way: slow enough and the road clear, it turns round. */
static void turn_round(RaceState *race, Car *cop, int32_t slot)
{
    if (race->pursuit.turning[slot] == 0 || abs(cop->ai_speed) >= TURN_SPEED) return;
    if (!road_clear(race, cop) && ++race->pursuit.turning[slot] <= TURN_WAIT) return;
    race->pursuit.turning[slot] = 0;
    race->pursuit.swing[slot] = SWING_STEPS + 1;   /* the last one shows it straight */
    cop->flags_175 &= (uint8_t)~ONCOMING;
}

static void let_go(RaceState *race, int32_t slot)
{
    race->pursuit.target[slot] = 0;
    race->pursuit.turning[slot] = 0;
    if (race->cars[slot] == NULL) return;
    race->cars[slot]->flags_175 &= (uint8_t)~CHASE;
    race->cars[slot]->flags_176[0] &= (uint8_t)~SIREN;
}

static void take_up(RaceState *race, Car *cop, int32_t slot, int32_t racer)
{
    race->pursuit.sent[slot] = 0;
    race->pursuit.target[slot] = (int8_t)(racer + 1);
    race->pursuit.turning[slot] = (cop->flags_175 & ONCOMING) != 0;
    cop->flags_175 |= CHASE;
    cop->flags_176[0] = (uint8_t)((cop->flags_176[0] & ~WAITING) | SIREN);
    port_log("pursuit: slot %d chases car %d\n", slot, racer);
}

/* The free patrol to call to a racer: the nearest one ahead, else the nearest behind that has not lost it; -1 for none. */
static int32_t free_patrol(const RaceState *race, const Car *car)
{
    int32_t best = -1, best_ahead = 0;
    for (int32_t i = 0; i < RACE_CARS; i++) {
        const Car *cop = race->cars[i];
        if (cop == NULL || !race_is_police(race, i) || !(cop->flags_51a & ACTIVE)) continue;
        if (race->pursuit.target[i] != 0 || race->pursuit.sent[i] != 0 || race->pursuit.swing[i] != 0) continue;
        const int32_t ahead = -nodes_ahead(race, cop, car);
        if (ahead <= 0 && ((cop->flags_175 & ONCOMING) || ahead < -ESCAPE_NODES)) continue;
        const int better = best < 0 || (ahead > 0 ? best_ahead <= 0 || ahead < best_ahead : best_ahead <= 0 && ahead > best_ahead);
        if (better) best = i, best_ahead = ahead;
    }
    return best;
}

/* The chase's clock of a racer: at speed with patrols after it, another is called now and then. */
static void call_patrols(RaceState *race, int32_t racer)
{
    int32_t after = 0, coming = 0;
    for (int32_t i = 0; i < RACE_CARS; i++) {
        after += race->pursuit.target[i] == racer + 1;
        coming += race->pursuit.sent[i] == racer + 1;
    }
    uint16_t *const called = &race->pursuit.called[racer];
    if (after == 0) *called = 0;
    if (after == 0 || excess_of(race, race->cars[racer]) <= SPEED_GRACE) return;
    if (++*called < (after + coming == 1 ? FIRST_CALL : NEXT_CALL)) return;
    *called = 0;
    const int32_t slot = free_patrol(race, race->cars[racer]);
    if (slot < 0) return;
    race->pursuit.sent[slot] = (int8_t)(racer + 1);
    race->pursuit.block[slot] = BLOCK_UNDRAWN;
    race->pursuit.spiked[slot] = 0;
    race->cars[slot]->flags_176[0] &= (uint8_t)~WAITING;
    helicopter_call(race, racer);
    port_log("pursuit: slot %d called to car %d\n", slot, racer);
}

/* A called patrol that stands across the road in a roadblock. */
static int blocks(const RaceState *race, int32_t slot)
{
    return race->pursuit.sent[slot] != 0 && race->pursuit.block[slot] == BLOCK_ACROSS;
}

static int players_far(const RaceState *race, const Car *cop)
{
    for (int32_t i = 0; i < race->humans && i < RACE_CARS; i++)
        if (race->cars[i] != NULL && abs(nodes_ahead(race, cop, race->cars[i])) < ESCAPE_NODES) return 0;
    return 1;
}

/* Half the width of the road's lanes at the node. */
static int32_t half_road(const RaceState *race, int32_t node)
{
    const TriNode at = race_node(race, node);
    const int32_t right = at.flags[0] & 0xf;
    return ((at.flags[0] >> 4) + right) * (ai_lane_width(race, right, at.right_verge) << 8) / 2;
}

/* The roadblocks' pieces: lit while a patrol of theirs stands there. */
static void step_pieces(RaceState *race)
{
    uint32_t held = 0;
    for (int k = 0; k < ROADBLOCKS; k++)
        for (int32_t i = 0; i < RACE_CARS; i++)
            if (blocks(race, i) && race->cars[i] != NULL && abs(race->cars[i]->node - race->pursuit.sites[k].node) <= BLOCK_APART) held |= 1u << k;
    roadblock_step(race, held);
}

/* A patrol put across the road at the node, `quarters` of its width from the left edge, where no player sees it done. */
static void stand_across(RaceState *race, int32_t slot, int32_t node, int32_t quarters)
{
    Car *cop = race->cars[slot];
    const TriNode at = race_node(race, node);
    const int32_t left = at.flags[0] >> 4, right = at.flags[0] & 0xf;
    const int32_t width = ai_lane_width(race, right, at.right_verge) << 8;
    ai_respawn(cop, race, node, 1, (left + right) * width / 4 * quarters - left * width, 0);
    cop->flags_51a |= ACTIVE;
    cop->flags_176[0] &= (uint8_t)~WAITING;
    cop->ai_speed = cop->ai_target_speed = 0;
    race->pursuit.block[slot] = BLOCK_ACROSS;
    race->pursuit.swing[slot] = (uint8_t)(BLOCK_STEPS + race_random(race) % BLOCK_SPREAD);
}

static int narrow(const RaceState *race, int32_t node)
{
    const TriNode at = race_node(race, node);
    const int32_t lanes = (at.flags[0] >> 4) + (at.flags[0] & 0xf);
    return lanes > 1 && lanes < BLOCK_LANES;
}

static int within_seconds(const Car *car, int32_t nodes, int32_t seconds)
{
    return (int64_t)nodes * NODE_METRES <= (int64_t)(car->ai_speed >> 16) * seconds;
}

/* Half a minute before the racer comes, a patrol called ahead of it sets a roadblock up one time in two, with the free one it fetches; 1 when it does. */
static int set_block(RaceState *race, Car *cop, int32_t slot, int32_t racer, int32_t ahead)
{
    const Car *car = race->cars[racer];
    if (race->pursuit.block[slot] != BLOCK_UNDRAWN || ahead <= 0 || !roadblock_room(race)) return 0;
    if (!within_seconds(car, ahead, BLOCK_SECONDS)) return 0;
    const int32_t node = cop->node, second = node + BLOCK_APART;
    if (!players_far(race, cop) || !narrow(race, node) || !narrow(race, second) || second >= race->loop_nodes) return 0;
    const int32_t other = free_patrol(race, car);
    if (other < 0 || !players_far(race, race->cars[other])) return 0;
    race->pursuit.block[slot] = BLOCK_NOT;
    if (race_random(race) & 0x80) return 0;   /* the word's top bits stay 0 with a small seed */
    race->pursuit.sent[other] = (int8_t)(racer + 1);
    stand_across(race, slot, node, 3);
    stand_across(race, other, second, 1);
    const int32_t half = half_road(race, node);
    roadblock_lay(race, node, cop->ai_target_lateral, half / 3);
    port_log("pursuit: slots %d and %d block the road at node %d\n", slot, other, node);
    return 1;
}

/* Ten seconds before the racer comes, a patrol called ahead of it that is in no roadblock leaves spikes in its lane one time in three. */
static void draw_spikes(RaceState *race, const Car *cop, int32_t slot, int32_t racer, int32_t ahead)
{
    if (race->pursuit.spiked[slot] || ahead <= 0 || (cop->flags_175 & ONCOMING) || !within_seconds(race->cars[racer], ahead, SPIKES_SECONDS)) return;
    race->pursuit.spiked[slot] = 1;
    if ((race_random(race) >> 4) % SPIKES_CHANCE != 0) return;
    const TriNode at = race_node(race, cop->node);
    spikes_lay(race, slot, ai_lane_width(race, at.flags[0] & 0xf, at.right_verge) << 8);
}

/* A called patrol `ahead` nodes in front of the racer: towards it while far, on a road with lanes that way, then the race's way; it faces round at once and from a stand. */
static void head_for(const RaceState *race, Car *cop, int32_t ahead)
{
    const uint8_t was = cop->flags_175;
    if (!players_far(race, cop)) return;
    if (ahead > COME_NODES && race_node(race, cop->node).flags[0] >> 4 != 0) cop->flags_175 |= ONCOMING;
    else if (ahead > 0 && ahead <= FACE_NODES) cop->flags_175 &= (uint8_t)~ONCOMING;
    if (cop->flags_175 != was) cop->ai_speed = 0;
}

/* A called patrol: called off when the chase is over, in it once the racer is in sight. */
static void meet(RaceState *race, Car *cop, int32_t slot)
{
    const int32_t racer = race->pursuit.sent[slot] - 1;
    const int32_t gap = chaseable(race, racer) ? nodes_ahead(race, cop, race->cars[racer]) : 0;
    if (!chaseable(race, racer) || race->pursuit.stopped[racer] != 0 || !followed(race, (int8_t)(racer + 1)) || gap > ESCAPE_NODES)
        race->pursuit.sent[slot] = 0;
    else if (blocks(race, slot) && gap < BLOCK_PASSED)
        return;
    else if (abs(gap) < SEEN_NODES)
        take_up(race, cop, slot, racer);
    else if (!set_block(race, cop, slot, racer, -gap)) {
        head_for(race, cop, -gap);
        draw_spikes(race, cop, slot, racer, -gap);
    }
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
    for (int32_t i = 0; i < RACE_CARS; i++) {
        const Car *cop = race->cars[i];
        if (cop != NULL && blocks(race, i) && (cop->physics == PHYSICS_CRASHED || cop->physics == PHYSICS_CRASHED_B)) race->pursuit.sent[i] = 0;   /* hit */
        if (race->pursuit.swing[i] != 0 && !blocks(race, i)) race->pursuit.swing[i]--;
    }
    step_pieces(race);
    spikes_step(race);
    helicopter_step(race);
    for (int32_t r = 0; r <= RACE_PLAYERS; r++) {
        uint16_t *const stopped = &race->pursuit.stopped[r];
        if (*stopped != 0) {
            if (*stopped != ARRESTED && --*stopped == ALONE_TICKS)
                for (int32_t i = 0; i < RACE_CARS; i++)
                    if (race->pursuit.target[i] == r + 1) let_go(race, i);
            continue;
        }
        if (chaseable(race, r)) call_patrols(race, r);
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
        } else {
            turn_round(race, cop, slot);
        }
        return;
    }
    if (race->pursuit.sent[slot] != 0) {
        meet(race, cop, slot);
        return;
    }
    if (race->tick < PURSUIT_QUIET_TICKS) return;
    const int racer = pursuit_pick(race, cop);
    if (racer >= 0) take_up(race, cop, slot, racer);
}

static int32_t far_speed(const RaceState *race, const Car *cop, const Car *car)
{
    const int32_t limit = ai_police_limit(race, (uint32_t)cop->node);
    return (car->ai_speed > limit ? car->ai_speed : limit) + FAR_MARGIN;
}

int32_t pursuit_speed(const RaceState *race, const Car *cop, int32_t slot)
{
    const int32_t target = slot >= 0 && slot < RACE_CARS ? race->pursuit.target[slot] : 0;
    const Car *car = target != 0 ? race->cars[target - 1] : NULL;
    if (target != 0 && race->pursuit.turning[slot] != 0) return 0;
    if (slot >= 0 && slot < RACE_CARS && race->pursuit.swing[slot] > 1) return 0;
    const Car *to = car == NULL && slot >= 0 && slot < RACE_CARS && race->pursuit.sent[slot] != 0 ? race->cars[race->pursuit.sent[slot] - 1] : NULL;
    if (to != NULL && !(cop->flags_175 & ONCOMING)) {   /* called: to meet the racer from ahead, or after it */
        const int32_t behind = nodes_ahead(race, cop, to);
        if (behind >= 0) return far_speed(race, cop, to);
        if (behind < -FACE_NODES) return 0;   /* on a road with no lanes to come by it waits */
        const int32_t block = to->ai_speed / 5 * BLOCK_FIFTHS;
        return behind < -READY_NODES || block < FALL_BACK_SPEED ? FALL_BACK_SPEED : block;
    }
    if (car == NULL) {   /* on patrol, either way: a chase turns the patrol the race's way (turn_round) */
        const int32_t cruise = ai_police_limit(race, (uint32_t)cop->node) / 100 * CRUISE_PERCENT;
        return cop->flags_175 & ONCOMING ? -cruise : cruise;
    }
    if (pursuit_held(race, target - 1)) return 0;   /* stays by the car it stopped */
    const int32_t gap = nodes_ahead(race, cop, car);
    const int slow = abs(car->speed) < STOP_SPEED;
    if (gap < 0 && slow) return gap < -BESIDE_NODES ? -BACK_SPEED : 0;
    if (gap < 0) return blocker(race, target) == slot ? car->ai_speed / 5 * BLOCK_FIFTHS : FALL_BACK_SPEED;
    const int32_t far = far_speed(race, cop, car), place = place_behind(race, slot);
    const int32_t off = place > 1 ? gap - (place - 1) * PLACE_NODES : gap;   /* the first two go beside the racer */
    if (off >= NEAR_NODES) return far;
    if (place > 1 && off <= 0) {
        const int32_t back = off < 0 ? car->ai_speed - NEAR_MARGIN : car->ai_speed;
        return back > 0 ? back : 0;
    }
    if (slow && gap <= BESIDE_NODES) return car->ai_speed + gap * SLOW_MARGIN;
    const int32_t near = car->ai_speed + NEAR_MARGIN + (far - car->ai_speed - NEAR_MARGIN) / NEAR_NODES * off;
    return slow && near < car->ai_speed + CLOSE_SPEED ? car->ai_speed + CLOSE_SPEED : near;
}

const Car *pursuit_chased(const RaceState *race, const Car *cop)
{
    const int32_t slot = cop->index;
    if (slot < 0 || slot >= RACE_CARS || race->pursuit.target[slot] == 0 || turns(race, slot)) return NULL;  /* port guard */
    return race->cars[race->pursuit.target[slot] - 1];
}

int32_t pursuit_accel(const RaceState *race, const Car *cop, int32_t accel)
{
    const Car *car = pursuit_chased(race, cop);
    if (car == NULL && cop->index >= 0 && cop->index < RACE_CARS && race->pursuit.sent[cop->index] != 0)
        car = race->cars[race->pursuit.sent[cop->index] - 1];
    return car != NULL && nodes_ahead(race, cop, car) > 0 ? CHASE_ACCEL * accel : accel;
}

/* The lane beside the racer's to be in: the patrol's own when it is next to it, else the one nearer the road's centre if it is a lane. */
static int32_t lane_beside(int32_t slot, int32_t racers, int32_t inner, int32_t outer)
{
    if (abs(slot - racers) == 1) return slot;
    if (slot < racers && racers - 1 > inner) return racers - 1;
    if (slot > racers && racers + 1 < outer) return racers + 1;
    const int32_t left = racers - 1 > inner, right = racers + 1 < outer;
    return racers > 3 ? (left ? racers - 1 : right ? racers + 1 : racers) : (right ? racers + 1 : left ? racers - 1 : racers);
}

/* The lane on the racer's other side from the patrol that leads, or the one beside as alone when that is no lane. */
static int32_t lane_other_side(const RaceState *race, const Car *cop, const Car *car, int32_t slot, int32_t racers, int32_t inner, int32_t outer)
{
    for (int32_t i = 0; i < RACE_CARS; i++) {
        if (race->pursuit.target[i] != race->pursuit.target[cop->index] || race->cars[i] == NULL || turns(race, i) || place_behind(race, i) != 0) continue;
        const int32_t to = race->cars[i]->road_lateral < car->road_lateral ? racers + 1 : racers - 1;
        if (to > inner && to < outer) return to;
    }
    return lane_beside(slot, racers, inner, outer);
}

void pursuit_lanes(const RaceState *race, const Car *cop, int32_t slot, int32_t racers, int32_t inner, int32_t outer, int32_t wish[3])
{
    const Car *car = pursuit_chased(race, cop);
    if (car == NULL || pursuit_held(race, race->pursuit.target[cop->index] - 1)) return;
    const int32_t gap = nodes_ahead(race, cop, car);
    int32_t to;
    if (car->ai_speed < 0 || (gap < 0 && blocker(race, race->pursuit.target[cop->index]) != cop->index))
        to = slot == racers ? lane_beside(slot, racers, inner, outer) : slot;   /* out of its way */
    else if (gap >= 0 && gap < BESIDE_LANE_NODES && place_behind(race, cop->index) == 0)
        to = lane_beside(slot, racers, inner, outer);
    else if (gap >= 0 && gap < BESIDE_LANE_NODES && place_behind(race, cop->index) == 1)
        to = lane_other_side(race, cop, car, slot, racers, inner, outer);
    else
        to = racers;
    wish[to < slot ? 0 : to > slot ? 2 : 1] += LANE_PULL;
}

int32_t pursuit_swing(const RaceState *race, const Car *cop)
{
    const int32_t left = cop->index >= 0 && cop->index < RACE_CARS ? race->pursuit.swing[cop->index] : 0;  /* port guard */
    return left > 0 ? (int32_t)((int64_t)HALF_TURN * (left - 1) / SWING_STEPS) : 0;
}
