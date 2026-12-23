/* Which stopped car breathes vapour (race/vapour_car.h). */
#include "game/race/vapour_car.h"

#include <math.h>
#include <stddef.h>

static const float STANDING = 0.5f, SIGHT = 40.0f;   /* metres a second, metres */

void vapour_car(const RaceState *race, int slot, int followed, int amount, const CarPipes *pipes, SprayV4Emit *e)
{
    e->vapour = 0;
    if (slot < 0 || slot >= race->racers || fabsf(e->speed) >= STANDING || race->cars[slot] == NULL || race->cars[followed] == NULL) return;
    const Car *car = race->cars[slot], *from = race->cars[followed];
    const float dx = (float)(car->x - from->x) / 65536.0f, dz = (float)(car->z - from->z) / 65536.0f;
    if (dx * dx + dz * dz > SIGHT * SIGHT) return;
    e->vapour = amount;
    const CarPipes own = pipes != NULL ? *pipes : car_pipes_default();
    e->pipes = own.count;
    for (int i = 0; i < own.count; i++) {   /* from the rear wheels' middle: to the side, up and behind */
        const float side = own.at[i][0], up = own.at[i][1], behind = own.at[i][2];
        e->pipe[i][0] = (e->wheel[0][0] + e->wheel[1][0]) * 0.5f - e->forward[0] * behind + e->right[0] * side;
        e->pipe[i][1] = (e->wheel[0][1] + e->wheel[1][1]) * 0.5f + up;
        e->pipe[i][2] = (e->wheel[0][2] + e->wheel[1][2]) * 0.5f - e->forward[1] * behind + e->right[1] * side;
    }
}
