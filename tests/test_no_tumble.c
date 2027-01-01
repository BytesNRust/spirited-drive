/* The "no tumble" cheat: a player's car takes a hard hit, on a wall or on another car, as a soft one and stays in its driving model. */
#include "formats/track_gen.h"
#include "formats/track_template.h"
#include "formats/tri.h"
#include "game/race/car_body.h"
#include "game/race/car_collide.h"
#include "game/race/car_walls.h"
#include "game/race/race_state.h"
#include "test.h"

#include <stdlib.h>
#include <string.h>

enum {
    SEGMENTS = 50, COUNT = SEGMENTS * 4 + 1,
    WIDTH = 40, EIGHTH = 0x2000, METRE = 8 * EIGHTH,
    STEP = 300000, AT = 100,
    DRIVING = 2, CRASH = 4,
    SPEED = 80 * 0x10000        /* over both of car_walls' hard-hit speeds */
};

static int crashes;
static void crash(void *user, uint32_t target, int32_t x, int32_t y, int32_t z) { (void)user, (void)target, (void)x, (void)y, (void)z; crashes++; }

static Car *car_at(RaceState *race, int index, int32_t across, int32_t ahead)
{
    Car *car = calloc(1, sizeof *car);
    if (car == NULL) return NULL;
    CarPdn pdn;
    memset(&pdn, 0, sizeof pdn);
    pdn.unknown_10 = pdn.unknown_0c = pdn.bend_tolerance = 0x10000;
    pdn.extents[0] = 0x10000, pdn.extents[1] = 0x8000, pdn.extents[2] = 0x20000;
    car_body_init(car, &pdn);
    const TriNode n = race_node(race, AT);
    car->index = index, car->node = AT, car->physics = DRIVING, car->tick_scale = 0x10000;
    car->x = n.position.x + across, car->y = n.position.y, car->z = n.position.z + ahead;
    race->cars[index] = car;
    return car;
}

/* a fast car running into the right wall at a sharp angle */
static void wall_hit(RaceState *race, int no_tumble, int32_t past)
{
    Car *car = car_at(race, 0, past, 0);
    if (car == NULL) { CHECK(0); return; }
    car->velocity_x = 40 * 0x10000, car->velocity_z = SPEED, car->speed = SPEED, car->local_velocity_z = SPEED;
    race->port_no_tumble = no_tumble;
    crashes = 0;
    const int32_t before = car->velocity_z;
    car_walls(car, race);
    CHECK_EQ_INT(crashes, no_tumble ? 0 : 1);
    if (no_tumble) {
        CHECK_EQ_INT(car->physics, DRIVING);
        CHECK(car->velocity_y <= 0);
        CHECK(car->velocity_z < before);   /* the wall still takes speed off */
    }
    race->cars[0] = NULL;
    free(car);
}

/* a player's car (index 0) into another car (index 1) head on */
static void car_hit(RaceState *race, int no_tumble)
{
    Car *a = car_at(race, 0, 0, 0), *b = car_at(race, 1, 0, 0x34000);
    if (a == NULL || b == NULL) { CHECK(0); free(a), free(b); return; }
    a->velocity_z = SPEED, b->velocity_z = -SPEED;
    a->speed = b->speed = SPEED;
    race->port_no_tumble = no_tumble;
    CHECK(car_cars_hit(a, b, race));
    CHECK_EQ_INT(a->physics, no_tumble ? DRIVING : CRASH);
    CHECK_EQ_INT(b->physics, no_tumble ? DRIVING : CRASH);
    if (no_tumble) {
        CHECK(a->velocity_y <= 0);
        CHECK(a->velocity_z < SPEED);
    }
    race->cars[0] = race->cars[1] = NULL;
    free(a), free(b);
}

int main(void)
{
    uint8_t *tmpl = NULL, *tri_bytes = NULL;
    size_t tsize = 0, len = 0;
    ExchangeError err = { 0 };
    CHECK(track_template_generic(&tmpl, &tsize, &err));
    static TrackGenNode nodes[COUNT];
    for (int i = 0; i < COUNT; i++) {
        nodes[i].width = WIDTH;
        nodes[i].position[2] = i * STEP;
        for (int side = 0; side < 2; ++side) nodes[i].side[side].has = TRACK_GEN_SIDE_BARRIER | TRACK_GEN_SIDE_WALL, nodes[i].side[side].barrier = 8 * 6, nodes[i].side[side].wall = 0;
    }
    CHECK(tmpl != NULL && track_generate_nodes(nodes, COUNT, tmpl, tsize, &tri_bytes, &len, &err));
    Tri tri;
    RaceState *race = calloc(1, sizeof *race);
    if (tri_bytes != NULL && race != NULL && tri_open(&tri, tri_bytes, len) == TRI_OK) {
        race->tri = &tri;
        race_surfaces_init(race);
        race->humans = 1, race->car_count = 2, race->sounds.crash = crash;
        for (int no_tumble = 0; no_tumble <= 1; no_tumble++) {
            wall_hit(race, no_tumble, WIDTH * EIGHTH + 6 * METRE);
            car_hit(race, no_tumble);
        }
    } else {
        CHECK(0);
    }
    free(race);
    free(tri_bytes);
    free(tmpl);
    return TEST_REPORT();
}
