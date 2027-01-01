/* A racer standing near the followed car breathes at its pipe, behind the rear wheels; a moving car, a far one and the police or traffic do not. */
#include "game/race/vapour_car.h"
#include "game/race/car_render.h"
#include "game/race/car_specs.h"
#include "game/race/rain_spray.h"
#include "tests/test.h"

#include <math.h>

enum { GEAR_NEUTRAL = -1 };

static SprayV4Emit emit_of(float speed, float z)
{
    return (SprayV4Emit){ .speed = speed, .wheel = { { -0.7f, 1.0f, z }, { 0.7f, 1.0f, z } }, .forward = { 0, 1 }, .right = { 1, 0 } };
}

/* The pipe of a standing car keeps its place on the body: the same offsets in the car's own axes (rows right, up, forward of the matrix it is drawn with) on any slope. */
static void on_the_body(const Car *body)
{
    static RaceState race;
    static Car car;
    car = *body;
    race.car_count = 1, race.racers = 1, race.cars[0] = &car;
    int32_t m[9], at[3] = { car.x, car.y, car.z }, forward[2], wheel[2][3], right[2];
    car_race_matrix(&car, m);
    rain_spray_heading(car.use_matrix, car.yaw, car.matrix[6], car.matrix[8], forward);
    rain_spray_wheels(at, forward, wheel, right);
    SprayV4Emit e = { 0 };
    for (int w = 0; w < 2; w++)
        for (int k = 0; k < 3; k++) e.wheel[w][k] = (float)wheel[w][k] / 65536.0f;
    e.right[0] = (float)right[0] / 65536.0f, e.right[1] = (float)right[1] / 65536.0f;
    e.forward[0] = -e.right[1], e.forward[1] = e.right[0];
    const CarPipes own = { 1, { { 0.5f, 0.3f, 0.6f } } };
    vapour_car(&race, 0, 0, 1, &own, NULL, &e);
    const float want[3] = { 0.5f, 0.3f, -(1.375f + 0.6f) };   /* from the car's origin, which is on the road: the pipe's height is above the road, the rear wheels 1.375 m back */
    for (int row = 0; row < 3; row++) {
        float got = 0.0f;
        for (int k = 0; k < 3; k++) got += (e.pipe[0][k] - (float)at[k] / 65536.0f) * ((float)m[row * 3 + k] / 65536.0f);
        CHECK(fabsf(got - want[row]) < 0.02f);
    }
}

static void slopes(void)
{
    const int32_t c = 64237, s = 13020;   /* about 20 % */
    Car car = { .x = 3 << 16, .y = 2 << 16, .z = 8 << 16, .use_matrix = 1 };
    const int32_t rising[9] = { 0x10000, 0, 0, 0, c, -s, 0, s, c }, falling[9] = { 0x10000, 0, 0, 0, c, s, 0, -s, c },
                  banked[9] = { c, s, 0, -s, c, 0, 0, 0, 0x10000 };
    for (int i = 0; i < 9; i++) car.matrix[i] = rising[i];
    on_the_body(&car);
    for (int i = 0; i < 9; i++) car.matrix[i] = falling[i];
    on_the_body(&car);
    for (int i = 0; i < 9; i++) car.matrix[i] = banked[i];
    on_the_body(&car);
    Car own = { .x = 3 << 16, .y = 2 << 16, .z = 8 << 16, .pitch = 32 << 14, .roll = 16 << 14 };   /* the player's car: no matrix, its pitch and roll */
    on_the_body(&own);
}

/* how far the pedal has the revs up, standing in neutral: 0 at idle, 1 at the limit; in gear, or without the specs, 0 */
static float rev_of(int32_t gear, int32_t rpm, const CarSpecs *specs)
{
    static RaceState race;
    static Car car;
    car = (Car){ .gear = gear, .rpm = rpm };
    race.car_count = 1, race.racers = 1, race.cars[0] = &car;
    SprayV4Emit e = emit_of(0.0f, 0.0f);
    e.rev = -1.0f;
    vapour_car(&race, 0, 0, 1, NULL, specs, &e);
    return e.rev;
}

static void revs(void)
{
    static CarSpecs specs;
    specs.idle_rpm = 1000, specs.redline_rpm = 7000;
    CHECK(rev_of(GEAR_NEUTRAL, 1000, &specs) == 0.0f);
    CHECK(fabsf(rev_of(GEAR_NEUTRAL, 4000, &specs) - 0.5f) < 1e-4f);
    CHECK(rev_of(GEAR_NEUTRAL, 9000, &specs) == 1.0f);
    CHECK(rev_of(GEAR_NEUTRAL, 0, &specs) == 0.0f);
    CHECK(rev_of(0, 4000, &specs) == 0.0f);
    CHECK(rev_of(GEAR_NEUTRAL, 4000, NULL) == 0.0f);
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
    vapour_car(&race, 0, 0, 2, NULL, NULL, &e);
    CHECK_EQ_INT(e.vapour, 2);
    CHECK(e.pipes == 1 && e.pipe[0][0] > 0.3f && e.pipe[0][0] < 0.7f /* to the right side */ && e.pipe[0][1] > 1.1f && e.pipe[0][2] < 49.8f);
    e = emit_of(0.0f, 50.0f);
    vapour_car(&race, 1, 0, 1, NULL, NULL, &e);
    CHECK_EQ_INT(e.vapour, 1);
    e = emit_of(3.0f, 50.0f);
    vapour_car(&race, 0, 0, 1, NULL, NULL, &e);
    CHECK_EQ_INT(e.vapour, 0);
    e = emit_of(0.0f, 50.0f);
    vapour_car(&race, 2, 0, 1, NULL, NULL, &e);
    CHECK_EQ_INT(e.vapour, 0);
    race.racers = 4;
    e = emit_of(0.0f, 50.0f);
    vapour_car(&race, 3, 0, 1, NULL, NULL, &e);
    CHECK_EQ_INT(e.vapour, 0);   /* 200 m away */

    const CarPipes twin = { 2, { { 0.5f, 0.3f, 0.9f }, { -0.5f, 0.3f, 0.9f } } };   /* a car's own: from the rear wheels' middle, side, up and behind */
    e = emit_of(0.0f, 50.0f);
    vapour_car(&race, 0, 0, 2, &twin, NULL, &e);
    CHECK_EQ_INT(e.pipes, 2);
    CHECK(fabsf(e.pipe[0][0] - 0.5f) < 1e-4f && fabsf(e.pipe[0][1] - (1.0f + 0.3125f + 0.3f)) < 1e-4f /* 0.3 m above the road, 0.3125 m under the wheels' centres */ && fabsf(e.pipe[0][2] - 49.1f) < 1e-4f);
    CHECK(fabsf(e.pipe[1][0] + 0.5f) < 1e-4f && fabsf(e.pipe[1][2] - 49.1f) < 1e-4f);
    slopes();
    revs();
    return TEST_REPORT();
}
