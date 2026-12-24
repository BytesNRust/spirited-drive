/* The pursuit's helicopter (helicopter.h): when it comes, whom it follows, where it flies and when it leaves. */
#include "game/race/helicopter.h"
#include "game/race/pursuit.h"
#include "test.h"

#include <stdlib.h>
#include <string.h>

#define METRES(v) ((v) * 65536)

enum { NODES = 1024, NODE = 0x98c, ROOF = 4 };

static uint8_t track_data[0x15b0c + 3 * NODES];
static Tri tri;
static RaceState race;
static Car human, rival, cop, second;

/* a straight road north, a node each 6 m, the human at node 200 chased by the patrol in slot 2, a free one far ahead */
static void scene(void)
{
    memset(&race, 0, sizeof race);
    memset(&human, 0, sizeof human);
    memset(&rival, 0, sizeof rival);
    memset(&cop, 0, sizeof cop);
    memset(&second, 0, sizeof second);
    memset(track_data, 0, sizeof track_data);
    for (int32_t i = 0; i < NODES; i++) {
        const uint32_t z = (uint32_t)METRES(6 * i);
        for (int k = 0; k < 4; k++) track_data[NODE + 36 * i + 16 + k] = (uint8_t)(z >> (8 * k));
        track_data[0x15b0c + 3 * i + 1] = 30;
    }
    tri.data = track_data, tri.size = sizeof track_data, tri.node_count = tri.ring_nodes = NODES;
    race.tri = &tri, race.cops = 5, race.racers = 2, race.humans = 1, race.laps_setting = 1, race.loop_nodes = NODES;
    race.tick = PURSUIT_QUIET_TICKS, race.car_count = 4;
    race.cars[0] = &human, race.cars[1] = &rival, race.cars[2] = &cop, race.cars[3] = &second;
    human.index = 0, rival.index = 1, cop.index = 2, second.index = 3;
    cop.flags_51a = second.flags_51a = 4;
    human.node = 200, rival.node = 100, cop.node = 190, second.node = 700;
    race.pursuit.target[2] = 1;
}

static void steps(int n)
{
    while (n-- > 0) helicopter_step(&race);
}

static int32_t metres(int axis)
{
    return race.pursuit.helicopter.place[axis] / 65536;
}

/* with the first patrol called, not with the chase */
static void test_comes(void)
{
    scene();
    human.speed = human.ai_speed = METRES(50);
    for (int i = 0; i < 299; i++) pursuit_step(&race);
    CHECK_EQ_INT(race.pursuit.helicopter.flying, 0);
    pursuit_step(&race);
    CHECK_EQ_INT(race.pursuit.sent[3], 1);
    CHECK_EQ_INT(race.pursuit.helicopter.flying, 1);
    CHECK_EQ_INT(race.pursuit.helicopter.racer, 1);
    CHECK(metres(2) < 6 * 200);                            /* from behind them */
    CHECK(metres(1) > 20);
    const int32_t before = race.pursuit.helicopter.place[2];
    pursuit_step(&race);                                   /* the race's step flies it */
    CHECK(race.pursuit.helicopter.place[2] > before);
}

static void test_one(void)
{
    scene();
    helicopter_call(&race, 0);
    steps(200);
    const Helicopter was = race.pursuit.helicopter;
    helicopter_call(&race, 1);
    CHECK_EQ_INT(memcmp(&was, &race.pursuit.helicopter, sizeof was), 0);
}

/* it settles over the road fifteen nodes ahead of a racer standing still */
static void test_settles(void)
{
    scene();
    helicopter_call(&race, 0);
    steps(1800);
    CHECK(abs(metres(2) - 6 * 215) <= 3);
    CHECK(abs(metres(0)) <= 3);
    CHECK(metres(1) >= 15 && metres(1) <= 40);
}

/* it keeps up with a fast racer, smoothly: no jump from one step to the next */
static void test_keeps_up(void)
{
    scene();
    human.speed = METRES(70);
    helicopter_call(&race, 0);
    int32_t most = 0, turned = 0;
    for (int i = 0; i < 1500; i++) {
        human.node = 200 + i * 70 / 180;
        const Helicopter was = race.pursuit.helicopter;
        steps(1);
        const Helicopter *const now = &race.pursuit.helicopter;
        const int32_t gone = abs(now->place[2] - was.place[2]), turn = abs((int16_t)(now->heading - was.heading));
        if (gone > most) most = gone;
        if (turn > turned) turned = turn;
    }
    CHECK_EQ_INT(race.pursuit.helicopter.racer, 1);
    CHECK(abs(metres(2) - 6 * (human.node + HELICOPTER_AHEAD_NODES)) < 6 * 4);   /* ahead of them, where the driver sees it */
    CHECK(most <= METRES(110) / 30);
    CHECK(turned <= 0x10000 / 4 / 30);                     /* a quarter turn a second */
}

/* its nose turns to where it flies: a quarter is towards +x */
static void test_nose(void)
{
    scene();
    helicopter_call(&race, 0);
    CHECK(abs((int16_t)race.pursuit.helicopter.heading) < 0x200);
    steps(1800);
    race.pursuit.helicopter.place[0] = METRES(-200);
    steps(60);
    CHECK(abs((int16_t)(race.pursuit.helicopter.heading - 0x4000)) < 0x800);
}

/* the first of the chased racers; one that nobody chases is not followed */
static void test_first(void)
{
    scene();
    helicopter_call(&race, 0);
    rival.node = 202;                                      /* both within its sight */
    steps(1);
    CHECK_EQ_INT(race.pursuit.helicopter.racer, 1);
    race.pursuit.target[3] = 2;
    steps(1);
    CHECK_EQ_INT(race.pursuit.helicopter.racer, 2);
    human.node = 204;
    steps(1);
    CHECK_EQ_INT(race.pursuit.helicopter.racer, 1);
}

/* more than fifty nodes off it has nobody */
static void test_far(void)
{
    scene();
    helicopter_call(&race, 0);
    steps(1800);                                           /* over node 215 */
    human.node = 215 + HELICOPTER_SEES_NODES - 2;
    steps(1);
    CHECK_EQ_INT(race.pursuit.helicopter.racer, 1);
    human.node = 215 + HELICOPTER_SEES_NODES + 5;
    steps(1);
    CHECK_EQ_INT(race.pursuit.helicopter.racer, 0);
}

/* under a roof it does not see them, and waits outside */
static void test_tunnel(void)
{
    scene();
    helicopter_call(&race, 0);
    steps(1800);
    for (int i = 210; i < 260; i++) track_data[NODE + 36 * i + 7] = ROOF;
    human.node = 220;
    steps(100);
    CHECK_EQ_INT(race.pursuit.helicopter.racer, 0);
    CHECK_EQ_INT(race.pursuit.helicopter.flying, 1);
    CHECK(abs(metres(2) - 6 * 215) <= 12);
    human.node = 262;                                      /* out again within its sight */
    steps(1);
    CHECK_EQ_INT(race.pursuit.helicopter.racer, 1);
}

/* the chase over, it climbs away and is gone */
static void test_leaves(void)
{
    scene();
    helicopter_call(&race, 0);
    steps(1800);
    const int32_t height = metres(1);
    race.pursuit.target[2] = 0;
    steps(HELICOPTER_ALONE_STEPS - 1);
    CHECK_EQ_INT(race.pursuit.helicopter.flying, 1);
    CHECK(abs(metres(1) - height) <= 3);
    steps(150);
    CHECK_EQ_INT(race.pursuit.helicopter.flying, 1);
    CHECK(metres(1) > height + 20);
    steps(900);
    CHECK_EQ_INT(race.pursuit.helicopter.flying, 0);
    helicopter_call(&race, 0);                             /* and can be called again */
    CHECK_EQ_INT(race.pursuit.helicopter.flying, 1);
}

/* near the end of a road that is no loop it does not fly back to the start */
static void test_road_end(void)
{
    scene();
    human.node = NODES - 5;
    helicopter_call(&race, 0);
    steps(1800);
    CHECK(abs(metres(2) - 6 * (NODES - 1)) <= 3);
}

/* the rest of the race is left as it was */
static void test_reads_only(void)
{
    scene();
    static RaceState was;
    helicopter_call(&race, 0);
    memcpy(&was, &race, sizeof was);
    const Car car = human;
    steps(400);
    was.pursuit.helicopter = race.pursuit.helicopter;
    CHECK_EQ_INT(memcmp(&was, &race, sizeof was), 0);
    CHECK_EQ_INT(memcmp(&car, &human, sizeof car), 0);
}

int main(void)
{
    test_comes();
    test_one();
    test_settles();
    test_keeps_up();
    test_nose();
    test_first();
    test_far();
    test_tunnel();
    test_leaves();
    test_road_end();
    test_reads_only();
    return TEST_REPORT();
}
