/* The spike strip (race/spikes.h): where it lies, when it bites, which wheels, and what a car with flat tyres does. */
#include "game/race/spikes.h"
#include "test.h"

#include <string.h>

#define M(v) ((v) * 0x10000)

static uint8_t track_data[0x15b0c + 3 * 1024];
static Tri tri;
static RaceState race;
static Car human, rival, cop;

/* the patrol in slot 2 at node 200, two metres right of the middle, its strip laid: a lane of three metres */
static void scene(void)
{
    memset(&race, 0, sizeof race);
    memset(&human, 0, sizeof human);
    memset(&rival, 0, sizeof rival);
    memset(&cop, 0, sizeof cop);
    tri.data = track_data, tri.size = sizeof track_data;
    race.tri = &tri, race.cops = 5, race.racers = 2, race.humans = 1, race.loop_nodes = 2000;
    race.cars[0] = &human, race.cars[1] = &rival, race.cars[2] = &cop;
    human.index = 0, rival.index = 1, cop.index = 2;
    human.flags_51a = rival.flags_51a = cop.flags_51a = 4;
    human.body_extent_a = rival.body_extent_a = cop.body_extent_a = 0xe000;
    human.speed = rival.speed = cop.speed = M(30);
    cop.node = 200, cop.road_lateral = M(2);
    spikes_lay(&race, 2, M(3));
}

static void steps(int n)
{
    while (n-- > 0) spikes_step(&race);
}

static void drive_over(Car *car, int32_t lateral)
{
    car->node = 200, car->road_lateral = lateral;
    steps(1);
    car->node = 210;
}

static void test_arms(void)
{
    scene();
    CHECK_EQ_INT(race.pursuit.strips[2].node, 200);
    CHECK_EQ_INT(spikes_armed(&race.pursuit.strips[2]), 0);
    drive_over(&human, M(2));
    CHECK_EQ_INT(spikes_flat(&race, 0), 0);                /* still blinking */
    CHECK_EQ_INT(race.pursuit.strips[2].laid, 1);
    steps(SPIKES_ARMING);
    CHECK_EQ_INT(spikes_armed(&race.pursuit.strips[2]), 1);
    drive_over(&human, M(2));
    CHECK_EQ_INT(spikes_flat(&race, 0), SPIKES_LEFT | SPIKES_RIGHT);
    CHECK_EQ_INT(race.pursuit.strips[2].laid, 0);          /* it is gone */
    drive_over(&rival, M(2));
    CHECK_EQ_INT(spikes_flat(&race, 1), 0);
}

static void test_wheels(void)
{
    scene();
    steps(SPIKES_ARMING);
    drive_over(&human, -M(2));                             /* the other lane */
    CHECK_EQ_INT(spikes_flat(&race, 0), 0);
    CHECK_EQ_INT(race.pursuit.strips[2].laid, 1);
    drive_over(&human, 0);                                 /* half on it, from its left */
    CHECK_EQ_INT(spikes_flat(&race, 0), SPIKES_RIGHT);
    scene();
    steps(SPIKES_ARMING);
    drive_over(&rival, M(4));                              /* a computer's racer, from its right */
    CHECK_EQ_INT(spikes_flat(&race, 1), SPIKES_LEFT);
    CHECK_EQ_INT(spikes_flat(&race, 0), 0);
}

static void test_who(void)
{
    scene();
    steps(SPIKES_ARMING);
    drive_over(&cop, M(2));                                /* the police know where it lies */
    CHECK_EQ_INT(spikes_flat(&race, 2), 0);
    CHECK_EQ_INT(race.pursuit.strips[2].laid, 1);
    human.flags_51a = 0;
    drive_over(&human, M(2));
    CHECK_EQ_INT(spikes_flat(&race, 0), 0);
}

static void test_taken_up(void)
{
    scene();
    cop.node = 239;
    steps(1);
    CHECK_EQ_INT(race.pursuit.strips[2].laid, 1);
    cop.node = 240;
    steps(1);
    CHECK_EQ_INT(race.pursuit.strips[2].laid, 0);
}

static void test_mended(void)
{
    scene();
    steps(SPIKES_ARMING);
    drive_over(&human, M(2));
    steps(SPIKES_FLAT_STEPS - 1);
    CHECK_EQ_INT(spikes_flat(&race, 0) != 0, 1);
    steps(1);
    CHECK_EQ_INT(spikes_flat(&race, 0), 0);
}

static void test_drives_worse(void)
{
    scene();
    human.local_velocity_z = M(40), human.on_ground = 1;
    CHECK_EQ_INT(spikes_grip(&race, &human, M(8)), M(8));
    CHECK_EQ_INT(spikes_drag(&race, &human), 0);
    CHECK_EQ_INT(spikes_drift(&race, &human), 0);
    CHECK_EQ_INT(spikes_speed(&race, &rival, M(60)), M(60));
    race.pursuit.flat[0] = SPIKES_LEFT;
    const int32_t grip = spikes_grip(&race, &human, M(8)), drag = spikes_drag(&race, &human), drift = spikes_drift(&race, &human);
    CHECK_EQ_INT(grip < M(8) && grip > M(4), 1);
    CHECK_EQ_INT(drag < 0, 1);                             /* against the way it goes */
    CHECK_EQ_INT(drift < 0, 1);                            /* to the left, as the wheel's */
    race.pursuit.flat[0] = SPIKES_RIGHT;
    CHECK_EQ_INT(spikes_drift(&race, &human), -drift);
    race.pursuit.flat[0] = SPIKES_LEFT | SPIKES_RIGHT;
    CHECK_EQ_INT(spikes_drift(&race, &human), 0);
    CHECK_EQ_INT(spikes_grip(&race, &human, M(8)) < grip, 1);
    CHECK_EQ_INT(spikes_drag(&race, &human) < drag, 1);
    human.local_velocity_z = -M(10);
    CHECK_EQ_INT(spikes_drag(&race, &human) > 0, 1);
    human.local_velocity_z = 0;
    CHECK_EQ_INT(spikes_drag(&race, &human), 0);
    race.pursuit.flat[1] = SPIKES_LEFT | SPIKES_RIGHT;
    CHECK_EQ_INT(spikes_speed(&race, &rival, M(60)) < M(35), 1);
    CHECK_EQ_INT(spikes_speed(&race, &rival, M(10)), M(10));
}

int main(void)
{
    test_arms();
    test_wheels();
    test_who();
    test_taken_up();
    test_mended();
    test_drives_worse();
    return TEST_REPORT();
}
