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

int main(void)
{
    CHECK(front_after(METRE, 0, 0) != 0);     /* along x */
    CHECK(front_after(0, 0, METRE) != 0);     /* along z, level road: they roll too */
    CHECK(front_after(0, 0, -METRE) != 0);
    CHECK(front_after(0, 0, 0) == 0);         /* standing */
    return TEST_REPORT();
}
