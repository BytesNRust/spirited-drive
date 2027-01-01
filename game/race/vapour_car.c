/* Which stopped car breathes vapour (race/vapour_car.h). */
#include "game/race/vapour_car.h"

#include "game/race/car_render.h"
#include "game/race/rain_spray.h"

#include <math.h>
#include <stddef.h>

enum { GEAR_NEUTRAL = -1 };

static const float STANDING = 0.5f, SIGHT = 40.0f;   /* metres a second, metres */

void vapour_car(const RaceState *race, int slot, int followed, int amount, const CarPipes *pipes, const CarSpecs *specs, SprayV4Emit *e)
{
    e->vapour = 0;
    e->rev = 0.0f;
    if (slot < 0 || slot >= race->racers || fabsf(e->speed) >= STANDING || race->cars[slot] == NULL || race->cars[followed] == NULL) return;
    const Car *car = race->cars[slot], *from = race->cars[followed];
    const float dx = (float)(car->x - from->x) / 65536.0f, dz = (float)(car->z - from->z) / 65536.0f;
    if (dx * dx + dz * dz > SIGHT * SIGHT) return;
    e->vapour = amount;
    if (specs != NULL && car->gear == GEAR_NEUTRAL && specs->redline_rpm > specs->idle_rpm) {   /* redline_rpm: the rev limit at full throttle (car_engine.c) */
        const float rev = (float)(car->rpm - specs->idle_rpm) / (float)(specs->redline_rpm - specs->idle_rpm);
        e->rev = rev < 0.0f ? 0.0f : rev > 1.0f ? 1.0f : rev;
    }
    const CarPipes own = pipes != NULL ? *pipes : car_pipes_default();
    e->pipes = own.count;
    /* The pipes are fixed on the body, so placed along the axes it is drawn with (rows right, up, forward): a slope or a banked road moves them with it. The car's origin, on the road, is found back from the wheels, whose centres are level above it. A pipe's height is above that origin, as Studio draws it. */
    int32_t body[9];
    car_race_matrix(car, body);
    const float rear = RAIN_SPRAY_REAR / 65536.0f, drop = RAIN_SPRAY_DROP / 65536.0f;
    const float centre[3] = { (e->wheel[0][0] + e->wheel[1][0]) * 0.5f + e->forward[0] * rear,
                              (e->wheel[0][1] + e->wheel[1][1]) * 0.5f + drop,
                              (e->wheel[0][2] + e->wheel[1][2]) * 0.5f + e->forward[1] * rear };
    for (int i = 0; i < own.count; i++) {   /* from the car's origin: to the side, up and behind */
        const float side = own.at[i][0], up = own.at[i][1], back = own.at[i][2] + rear;
        for (int k = 0; k < 3; k++)
            e->pipe[i][k] = centre[k] + (side * (float)body[k] + up * (float)body[3 + k] - back * (float)body[6 + k]) / 65536.0f;
    }
}
