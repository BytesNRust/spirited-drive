/* A solid median (a High Stakes import's pillar strip): a car runs into it from either side, a car beside it is left alone, and a computer driver's lane goes round it. */
#include "formats/track_gen.h"
#include "formats/track_template.h"
#include "formats/tri.h"
#include "formats/tri_reverse.h"
#include "game/race/ai_drive.h"
#include "game/race/car_body.h"
#include "game/race/car_walls.h"
#include "game/race/race_state.h"
#include "test.h"

#include <stdlib.h>
#include <string.h>

enum {
    SEGMENTS = 64, COUNT = SEGMENTS * 4 + 1,
    WIDTH = 60, EIGHTH = 0x2000, METRE = 8 * EIGHTH,
    STEP = 300000, AT = 100,
    DRIVING = 2,
    SIDEWAYS = 5 * 0x10000
};

static Car *car_at(RaceState *race, int32_t across, int32_t sideways)
{
    Car *car = calloc(1, sizeof *car);
    if (car == NULL) return NULL;
    CarPdn pdn;
    memset(&pdn, 0, sizeof pdn);
    pdn.unknown_10 = pdn.unknown_0c = pdn.bend_tolerance = 0x10000;
    pdn.extents[0] = 0x10000, pdn.extents[1] = 0x8000, pdn.extents[2] = 0x20000;
    car_body_init(car, &pdn);
    const TriNode n = race_node(race, AT);
    car->index = 0, car->node = AT, car->physics = DRIVING, car->tick_scale = 0x10000;
    car->x = n.position.x + across, car->y = n.position.y, car->z = n.position.z;
    car->velocity_x = sideways;
    return car;
}

/* one tick of the walls for a car `across` of the middle moving `sideways` (right positive): where it ends and how it moves */
static void hit(RaceState *race, int32_t across, int32_t sideways, int32_t *end, int32_t *after)
{
    Car *car = car_at(race, across, sideways);
    if (car == NULL) { CHECK(0); return; }
    race->cars[0] = car;
    car_walls(car, race);
    *end = car->x - race_node(race, AT).position.x;
    *after = car->velocity_x;
    race->cars[0] = NULL;
    free(car);
}

static void walls(RaceState *race)
{
    int32_t end = 0, after = 0;
    /* the strip: 1 m left of the middle to 3 m right of it; the car is about 0.5 m to a side */
    hit(race, 3 * METRE + METRE / 4, -SIDEWAYS, &end, &after);   /* from the right */
    CHECK(end > 3 * METRE + METRE / 4);
    CHECK(after > -SIDEWAYS);
    hit(race, -(METRE + METRE / 4), SIDEWAYS, &end, &after);     /* from the left */
    CHECK(end < -(METRE + METRE / 4));
    CHECK(after < SIDEWAYS);
    hit(race, 5 * METRE, -SIDEWAYS, &end, &after);               /* clear of it */
    CHECK_EQ_INT(end, 5 * METRE);
    CHECK_EQ_INT(after, -SIDEWAYS);
    hit(race, -(3 * METRE), SIDEWAYS, &end, &after);
    CHECK_EQ_INT(end, -(3 * METRE));
    CHECK_EQ_INT(after, SIDEWAYS);
}

static void lanes(RaceState *race)
{
    const TriNode n = race_node(race, AT);
    const int32_t half = METRE;
    CHECK_EQ_INT(car_median_clear(&n, 2 * METRE, half), 3 * METRE + half);   /* nearer the right side */
    CHECK_EQ_INT(car_median_clear(&n, 0, half), -(METRE + half));            /* nearer the left side */
    CHECK_EQ_INT(car_median_clear(&n, 6 * METRE, half), 6 * METRE);
    CHECK_EQ_INT(car_median_clear(&n, -6 * METRE, half), -6 * METRE);
    const TriNode plain = race_node(race, AT + 1);
    CHECK_EQ_INT(car_median_clear(&plain, 0, half), 0);
}

/* a computer driver whose lane lies in the strip steers out of it */
static void driver(RaceState *race)
{
    Car *car = car_at(race, 2 * METRE, 0);
    if (car == NULL) { CHECK(0); return; }
    race->cars[0] = car;
    car->flags_174 = 4;   /* a racer */
    car->road_axes[0] = car->road_axes[4] = car->road_axes[8] = 0x10000;
    car->road_lateral = car->ai_target_lateral = 2 * METRE;
    car->ai_speed = car->ai_target_speed = 20 * 0x10000;
    ai_drive(car, race, 0);
    CHECK(car->local_velocity_x != 0);
    race->cars[0] = NULL;
    free(car);
}

/* a circuit the other way round keeps the strip where it stands: its sides swap with the road's */
static void reversed(uint8_t *tri_bytes, size_t len)
{
    tri_bytes[4] = SEGMENTS, tri_bytes[5] = 0;
    uint8_t *out = malloc(len);
    Tri tri;
    TriNode n;
    if (out != NULL && tri_reverse(tri_bytes, len, out) == TRI_OK && tri_open(&tri, out, len) == TRI_OK &&
        tri_node(&tri, SEGMENTS * 4 - AT, &n) == TRI_OK) {
        CHECK_EQ_INT(tri_median_left(&n), 24);
        CHECK_EQ_INT(tri_median_right(&n), 8);
    } else {
        CHECK(0);
    }
    free(out);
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
    }
    CHECK(tmpl != NULL && track_generate_nodes(nodes, COUNT, tmpl, tsize, &tri_bytes, &len, &err));
    Tri tri;
    RaceState *race = calloc(1, sizeof *race);
    if (tri_bytes != NULL && race != NULL) {
        uint8_t *const at = tri_bytes + TRI_NODES_OFFSET + AT * TRI_NODE_SIZE + 0x22;
        at[0] = 8, at[1] = 24;   /* eighths of a metre: 1 m to the left, 3 m to the right */
    }
    if (tri_bytes != NULL && race != NULL && tri_open(&tri, tri_bytes, len) == TRI_OK) {
        race->tri = &tri;
        race_surfaces_init(race);
        race->humans = 1, race->car_count = 1;
        walls(race);
        lanes(race);
        driver(race);
        reversed(tri_bytes, len);
    } else {
        CHECK(0);
    }
    free(race);
    free(tri_bytes);
    free(tmpl);
    return TEST_REPORT();
}
