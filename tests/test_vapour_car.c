/* A racer standing near the followed car breathes at its pipe, behind the rear wheels; a moving car, a far one and the police or traffic do not. */
#include "game/race/vapour_car.h"
#include "tests/test.h"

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
    vapour_car(&race, 0, 0, 2, &e);
    CHECK_EQ_INT(e.vapour, 2);
    CHECK(e.pipe[0] > 0.3f && e.pipe[0] < 0.7f /* to the right side */ && e.pipe[1] > 1.1f && e.pipe[2] < 49.8f);
    e = emit_of(0.0f, 50.0f);
    vapour_car(&race, 1, 0, 1, &e);
    CHECK_EQ_INT(e.vapour, 1);
    e = emit_of(3.0f, 50.0f);
    vapour_car(&race, 0, 0, 1, &e);
    CHECK_EQ_INT(e.vapour, 0);
    e = emit_of(0.0f, 50.0f);
    vapour_car(&race, 2, 0, 1, &e);
    CHECK_EQ_INT(e.vapour, 0);
    race.racers = 4;
    e = emit_of(0.0f, 50.0f);
    vapour_car(&race, 3, 0, 1, &e);
    CHECK_EQ_INT(e.vapour, 0);   /* 200 m away */
    return TEST_REPORT();
}
