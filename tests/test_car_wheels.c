/* The followed car's wheel frames (game/race/car_wheels.c): the front wheels roll on any road that the car moves along, whatever way it runs. */
#include "game/race/car_wheels.h"
#include "test.h"

#include <string.h>

enum { FAST_SPEED = 0x100000, METRE = 0x10000 };

static void bind(void *user, uint32_t object, int32_t slot, uint32_t frame)
{
    (void)user, (void)object, (void)slot, (void)frame;
}

/* the front frame of a car at speed after it moved by (dx, dy, dz) since the last call */
static int32_t front_after(int32_t dx, int32_t dy, int32_t dz)
{
    static Car car;
    static RaceState race;
    memset(&car, 0, sizeof car);
    memset(&race, 0, sizeof race);
    car.local_velocity_z = FAST_SPEED;
    car_wheel_frames(&car, &race, bind, NULL);
    car.x += dx, car.y += dy, car.z += dz;
    race.tick++;
    car_wheel_frames(&car, &race, bind, NULL);
    return car.front_frame;
}

/* which of the drawn frames set the wheels: each entry is a frame's race tick */
static int due_frames(const int32_t *ticks, int n)
{
    int32_t seen = -1;
    int due = 0;
    for (int i = 0; i < n; i++)
        if (car_wheels_due(&seen, ticks[i])) due |= 1 << i;
    return due;
}

/* A paused replay draws on with the same tick: the car has not moved since the last call, so setting the wheels then would stop
 * the front ones. A jump through the replay, forward or back, sets them again. */
static void test_a_paused_replay_leaves_the_wheels_as_they_were(void)
{
    static const int32_t playing[] = { 10, 11, 12 }, paused[] = { 12, 12, 12, 12 }, jumps[] = { 500, 500, 200, 200 };
    CHECK(due_frames(playing, 3) == 7);
    CHECK(due_frames(paused, 4) == 1);
    CHECK(due_frames(jumps, 4) == 5);
}

int main(void)
{
    test_a_paused_replay_leaves_the_wheels_as_they_were();
    CHECK(front_after(METRE, 0, 0) != 0);     /* along x */
    CHECK(front_after(0, 0, METRE) != 0);     /* along z, level road: they roll too */
    CHECK(front_after(0, 0, -METRE) != 0);
    CHECK(front_after(0, 0, 0) == 0);         /* standing */
    return TEST_REPORT();
}
