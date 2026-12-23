/* A racer standing near the followed car breathes at its pipe, behind the rear wheels; a moving car, a far one and the police or traffic do not. */
#include "game/race/vapour_car.h"
#include "tests/test.h"

#include <math.h>

static SprayV4Emit emit_of(float speed, float z)
{
    return (SprayV4Emit){ .speed = speed, .wheel = { { -0.7f, 1.0f, z }, { 0.7f, 1.0f, z } }, .forward = { 0, 1 }, .right = { 1, 0 } };
}

int main(void)
{
    static RaceState race;
    static Car cars[4];
    race.car_count = 4, race.racers = 2;
    for (int i = 0; i < 4; i++) race.cars[i] = &cars[i];
    cars[1].x = 10 << 16;
    cars[2].x = 5 << 16;     /* not a racer */
    cars[3].x = 200 << 16;

    SprayV4Emit e = emit_of(0.0f, 50.0f);
    vapour_car(&race, 0, 0, 2, NULL, &e);
    CHECK_EQ_INT(e.vapour, 2);
    CHECK(e.pipes == 1 && e.pipe[0][0] > 0.3f && e.pipe[0][0] < 0.7f /* to the right side */ && e.pipe[0][1] > 1.1f && e.pipe[0][2] < 49.8f);
    e = emit_of(0.0f, 50.0f);
    vapour_car(&race, 1, 0, 1, NULL, &e);
    CHECK_EQ_INT(e.vapour, 1);
    e = emit_of(3.0f, 50.0f);
    vapour_car(&race, 0, 0, 1, NULL, &e);
    CHECK_EQ_INT(e.vapour, 0);
    e = emit_of(0.0f, 50.0f);
    vapour_car(&race, 2, 0, 1, NULL, &e);
    CHECK_EQ_INT(e.vapour, 0);
    race.racers = 4;
    e = emit_of(0.0f, 50.0f);
    vapour_car(&race, 3, 0, 1, NULL, &e);
    CHECK_EQ_INT(e.vapour, 0);   /* 200 m away */

    const CarPipes twin = { 2, { { 0.5f, 0.3f, 0.9f }, { -0.5f, 0.3f, 0.9f } } };   /* a car's own: from the rear wheels' middle, side, up and behind */
    e = emit_of(0.0f, 50.0f);
    vapour_car(&race, 0, 0, 2, &twin, &e);
    CHECK_EQ_INT(e.pipes, 2);
    CHECK(fabsf(e.pipe[0][0] - 0.5f) < 1e-4f && fabsf(e.pipe[0][1] - 1.3f) < 1e-4f && fabsf(e.pipe[0][2] - 49.1f) < 1e-4f);
    CHECK(fabsf(e.pipe[1][0] + 0.5f) < 1e-4f && fabsf(e.pipe[1][2] - 49.1f) < 1e-4f);
    return TEST_REPORT();
}
