/* The sparks' model (race/sparks.h): a car that comes down from a long jump onto the road throws a burst from under it; the sparks fly on, fall, die on the ground and in less than half a second; the model has its own
 * randomness and only reads what it is given. */
#include "game/race/sparks.h"
#include "game/race/sparks_race.h"
#include "tests/test.h"

#include <string.h>

static SparksEmit car_at(uint32_t tick, int landed)
{
    SparksEmit e = { 0, tick, 7, landed, 40.0f, { 10.0f, 2.0f, 50.0f }, { 0, 1 }, { 1, 0 }, 0, 1.1f };
    return e;
}

static int live(const Sparks *s)
{
    int n = 0;
    for (int i = 0; i < SPARKS_MAX; i++) n += s->p[i].live;
    return n;
}

static void test_a_landing_throws_one_burst_from_under_the_car(void)
{
    static Sparks s;
    sparks_clear(&s);
    SparksEmit e = car_at(100, 0);
    CHECK_EQ_INT(sparks_emit(&s, &e), 0);   /* rolling: nothing */
    e = car_at(102, 1);
    const int made = sparks_emit(&s, &e);
    CHECK(made >= 12 && made <= 48);
    CHECK_EQ_INT(sparks_emit(&s, &e), 0);   /* the same tick again (a frame drawn twice): nothing */
    CHECK_EQ_INT(live(&s), made);
    for (int i = 0; i < SPARKS_MAX; i++)
        if (s.p[i].live) {
            CHECK(s.p[i].born == 102u && s.p[i].node == 7);
            CHECK(s.p[i].x > 8.5f && s.p[i].x < 11.5f && s.p[i].z > 47.5f && s.p[i].z < 49.2f);   /* under the car's tail, not its hood */
            CHECK(s.p[i].life > 0 && s.p[i].life < SPARKS_TICKS_A_SECOND / 2);
            CHECK(s.p[i].vz > 0.0f);   /* carried on with the car */
        }
}

static void test_a_slow_car_throws_none(void)
{
    static Sparks s;
    sparks_clear(&s);
    SparksEmit e = car_at(100, 1);
    e.speed = 3.0f;
    CHECK_EQ_INT(sparks_emit(&s, &e), 0);
}

static void test_a_spark_flies_as_a_streak_falls_and_dies(void)
{
    static Sparks s;
    sparks_clear(&s);
    const SparksEmit e = car_at(100, 1);
    sparks_emit(&s, &e);
    int seen = 0;
    for (int i = 0; i < SPARKS_MAX; i++) {
        if (!s.p[i].live) continue;
        SparkLook a, b;
        CHECK(!sparks_look(&s.p[i], 98, &a));   /* before it was born */
        CHECK(sparks_look(&s.p[i], 102, &a));
        CHECK(a.head[2] > a.tail[2]);   /* a streak along its flight */
        CHECK(a.head[1] >= 2.0f && a.tail[1] >= 2.0f);   /* never under the road */
        if (sparks_look(&s.p[i], 108, &b)) CHECK(b.head[2] > a.head[2] && b.heat < a.heat);   /* on its way, cooling */
        CHECK(!sparks_look(&s.p[i], 100u + s.p[i].life, &a));
        seen++;
    }
    CHECK(seen > 0);
}

/* a car against a hard wall throws a few each tick from between its body and the wall on that side, along the wall: never into the car; not when slow */
static void test_scraping_a_wall_throws_a_few_from_that_side(void)
{
    static Sparks s;
    for (int side = -1; side <= 1; side += 2) {
        sparks_clear(&s);
        SparksEmit e = car_at(100, 0);
        e.scrape = side;
        const int made = sparks_emit(&s, &e);
        CHECK(made >= 2 && made <= 8);
        for (int i = 0; i < SPARKS_MAX; i++)
            if (s.p[i].live) {
                const float out = (s.p[i].x - 10.0f) * (float)side;
                CHECK(out > 1.1f && out < 1.25f);   /* just past the body, at that side */
                CHECK(s.p[i].vx * (float)side >= 0.0f && s.p[i].vx * (float)side < 0.4f);   /* all but straight back, never into the car */
                CHECK(s.p[i].vz > 0.0f && s.p[i].vz < e.speed);   /* slower than the car: they fall behind */
                CHECK(s.p[i].y > 2.0f && s.p[i].y < 2.8f);
            }
        e.tick = 102;
        CHECK(sparks_emit(&s, &e) > 0);   /* for as long as it scrapes */
    }
    sparks_clear(&s);
    SparksEmit e = car_at(100, 0);
    e.scrape = 1, e.speed = 4.0f;
    CHECK_EQ_INT(sparks_emit(&s, &e), 0);
}

/* the race's mark reaches the model, with the car's own width, on its side of the road */
static void test_the_race_s_scrape_mark_makes_sparks(void)
{
    static RaceState race;
    static Car car;
    static Sparks s;
    race.car_count = 1, race.cars[0] = &car, race.tick = 100;
    car.speed = 30 << 16, car.physics = 2;   /* driving */
    sparks_clear(&s);
    sparks_race_tick(&s, &race);
    CHECK_EQ_INT(live(&s), 0);
    race.tick = 102, race.port_scrape[0] = 1, car.physics = 4;   /* it rubbed, then crashed: the mark is no longer written */
    sparks_race_tick(&s, &race);
    CHECK_EQ_INT(live(&s), 0);
    race.tick = 104, car.physics = 2;   /* driving */
    car.half_width = 2 << 16;   /* the whole width, as the walls read it */
    car.matrix[8] = 1 << 16;    /* heading +z: its right is +x */
    sparks_race_tick(&s, &race);
    CHECK(live(&s) > 0);
    for (int i = 0; i < SPARKS_MAX; i++)
        if (s.p[i].live) CHECK(s.p[i].x > 1.0f && s.p[i].x < 1.15f);
}

static void test_two_runs_of_the_same_ticks_make_the_same_sparks(void)
{
    static Sparks a, b;
    sparks_clear(&a), sparks_clear(&b);
    const SparksEmit e = car_at(100, 1);
    sparks_emit(&a, &e), sparks_emit(&b, &e);
    CHECK(memcmp(&a, &b, sizeof a) == 0);   /* a replay shows the race's sparks */
}

static void test_a_clock_that_goes_back_clears_them(void)
{
    static Sparks s;
    sparks_clear(&s);
    SparksEmit e = car_at(100, 1);
    sparks_emit(&s, &e);
    e = car_at(10, 0);
    sparks_emit(&s, &e);
    CHECK_EQ_INT(live(&s), 0);
}

/* what a car of the race gives: a burst on the tick it lands on asphalt, none on the shoulder, the rally's ground or any other tick */
static void test_a_car_sparks_on_landing_on_asphalt(void)
{
    static RaceState race;
    static Car car;
    static Sparks s;
    car.x = 10 << 16, car.z = 50 << 16, car.speed = 40 << 16, car.node = 7;
    car.matrix[8] = 1 << 16;
    race.cars[0] = &car, race.car_count = 1;
    static const struct { int32_t airborne, off_road, gravel; int sparks; } CASES[] = {
        { -1, 0, 0, 1 }, { 0, 0, 0, 0 }, { 5, 0, 0, 0 }, { -1, 1, 0, 0 }, { -1, 0, 1, 0 },
    };
    for (unsigned i = 0; i < sizeof CASES / sizeof CASES[0]; i++) {
        sparks_clear(&s);
        race.tick = 100;
        car.airborne_ticks = CASES[i].airborne, car.off_road = CASES[i].off_road, race.port_rally_gravel = CASES[i].gravel;
        sparks_race_tick(&s, &race);
        CHECK_EQ_INT(s.next > 0, CASES[i].sparks);
        if (s.next > 0) CHECK(s.p[0].y == -0.3125f);   /* from the road under the wheels, 0x5000 below the car's position */
    }
}

int main(void)
{
    test_a_landing_throws_one_burst_from_under_the_car();
    test_a_slow_car_throws_none();
    test_a_spark_flies_as_a_streak_falls_and_dies();
    test_scraping_a_wall_throws_a_few_from_that_side();
    test_the_race_s_scrape_mark_makes_sparks();
    test_two_runs_of_the_same_ticks_make_the_same_sparks();
    test_a_clock_that_goes_back_clears_them();
    test_a_car_sparks_on_landing_on_asphalt();
    return TEST_REPORT();
}
