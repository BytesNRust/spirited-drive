#include "game/race/helicopter.h"

#include "core/formats/fixed_math.h"
#include "game/race/pursuit.h"
#include "game/sys/port_log.h"

#include <stdlib.h>

#define METRES(v) ((v) * 0x10000)

enum {
    STEPS_A_SECOND = 30,
    ROOF = 4,                      /* a node's property: under a tunnel's roof (car_crash_tick.c) */
    NODE_METRES = 6,
    BEHIND_NODES = 40,             /* where it comes from ... */
    HIGH = METRES(60),             /* ... and how high */
    HEIGHT = METRES(20),           /* over the road it flies to */
    REACH_SECONDS = 2,             /* it makes up for its distance from its place in this time, over the racer's own speed ... */
    TOP_SPEED = METRES(100),       /* ... at most this along the ground's axes ... */
    GAIN = METRES(1),              /* ... gained or lost by this much a step */
    TURN = 500,                    /* of 0x10000, a step: a quarter turn a second */
    POINT_SPEED = METRES(5),       /* slower than this it keeps its nose where it is */
    LEAVE_SPEED = METRES(40), LEAVE_CLIMB = METRES(15),
    GONE_STEPS = HELICOPTER_ALONE_STEPS + 30 * STEPS_A_SECOND
};

static int32_t within(int32_t v, int32_t most)
{
    return v > most ? most : v < -most ? -most : v;
}

static int32_t node_of(const RaceState *race, int32_t node)
{
    if (race->laps_setting > 1) return node;   /* race_node goes round */
    const int32_t last = (int32_t)race->tri->node_count - 1;
    return node > last ? last : node < 0 ? 0 : node;
}

/* the place over a road's node */
static void over(const RaceState *race, int32_t node, int32_t height, int32_t place[3])
{
    const TriNode at = race_node(race, node_of(race, node));
    place[0] = at.position.x, place[1] = at.position.y + height, place[2] = at.position.z;
}

static int chased(const RaceState *race, int32_t racer)
{
    for (int32_t i = 0; i < RACE_CARS; i++)
        if (race->pursuit.target[i] == racer + 1) return 1;
    return 0;
}

static int sees(const RaceState *race, const Helicopter *h, const Car *car)
{
    const TriNode at = race_node(race, car->node);
    if (at.property == ROOF) return 0;
    const int64_t x = (at.position.x - (int64_t)h->place[0]) / METRES(1), z = (at.position.z - (int64_t)h->place[2]) / METRES(1);
    const int64_t reach = HELICOPTER_SEES_NODES * NODE_METRES;
    return x * x + z * z <= reach * reach;
}

/* the first of the chased racers it sees, -1 for none */
static int32_t first_seen(const RaceState *race, const Helicopter *h)
{
    int32_t first = -1;
    for (int32_t r = 0; r <= RACE_PLAYERS; r++) {
        const Car *const car = race->cars[r];
        if (car == NULL || !chased(race, r) || !sees(race, h, car)) continue;
        if (first < 0 || pursuit_nodes_ahead(race, race->cars[first], car) > 0) first = r;
    }
    return first;
}

void helicopter_call(RaceState *race, int32_t racer)
{
    Helicopter *const h = &race->pursuit.helicopter;
    if (h->flying) return;
    *h = (Helicopter){ .flying = 1, .racer = (int8_t)(racer + 1) };
    over(race, race->cars[racer]->node - BEHIND_NODES, HIGH, h->place);
    int32_t there[3];
    over(race, race->cars[racer]->node, HEIGHT, there);
    h->heading = (uint16_t)fx_atan2((there[0] - h->place[0]) / 256, (there[2] - h->place[2]) / 256);
    const int32_t speed = within(race->cars[racer]->speed, TOP_SPEED);   /* it comes as fast as they go */
    h->velocity[0] = fx_mul(speed, fx_sin16(h->heading)), h->velocity[2] = fx_mul(speed, fx_cos16(h->heading));
    port_log("pursuit: helicopter after car %d\n", racer);
}

/* how fast a racer moves along the road, over the ground */
static void along_road(const RaceState *race, const Car *car, int32_t velocity[3])
{
    const int32_t node = node_of(race, car->node + 1);
    const TriNode from = race_node(race, node - 1), to = race_node(race, node);
    const int32_t way = fx_atan2((to.position.x - from.position.x) / 256, (to.position.z - from.position.z) / 256);
    velocity[0] = fx_mul(car->speed, fx_sin16(way)), velocity[1] = 0, velocity[2] = fx_mul(car->speed, fx_cos16(way));
}

/* the velocity that takes it over the road ahead of the racer; with none, where it is; alone for long, up and away */
static void wish_velocity(const RaceState *race, const Helicopter *h, int32_t wish[3])
{
    wish[0] = wish[1] = wish[2] = 0;
    if (h->racer != 0) {
        const Car *const car = race->cars[h->racer - 1];
        int32_t place[3], theirs[3];
        over(race, car->node + HELICOPTER_AHEAD_NODES, HEIGHT, place);
        along_road(race, car, theirs);
        if (car->node + HELICOPTER_AHEAD_NODES != node_of(race, car->node + HELICOPTER_AHEAD_NODES)) theirs[0] = theirs[2] = 0;   /* the road ends */
        for (int k = 0; k < 3; k++) wish[k] = within((place[k] - h->place[k]) / REACH_SECONDS + theirs[k], TOP_SPEED);
    } else if (h->alone >= HELICOPTER_ALONE_STEPS) {
        wish[0] = fx_mul(LEAVE_SPEED, fx_sin16(h->heading));
        wish[1] = LEAVE_CLIMB;
        wish[2] = fx_mul(LEAVE_SPEED, fx_cos16(h->heading));
    }
}

void helicopter_step(RaceState *race)
{
    Helicopter *const h = &race->pursuit.helicopter;
    if (!h->flying) return;
    h->racer = (int8_t)(first_seen(race, h) + 1);
    h->alone = h->racer != 0 ? 0 : (uint16_t)(h->alone + 1);
    if (h->alone >= GONE_STEPS) {
        *h = (Helicopter){ 0 };
        return;
    }
    int32_t wish[3];
    wish_velocity(race, h, wish);
    for (int k = 0; k < 3; k++) {
        h->velocity[k] += within(wish[k] - h->velocity[k], GAIN);
        h->place[k] += h->velocity[k] / STEPS_A_SECOND;
    }
    if (abs(h->velocity[0]) < POINT_SPEED && abs(h->velocity[2]) < POINT_SPEED) return;
    const int32_t turn = (int16_t)(fx_atan2(h->velocity[0], h->velocity[2]) - h->heading);
    h->heading = (uint16_t)(h->heading + within(turn, TURN));
}
