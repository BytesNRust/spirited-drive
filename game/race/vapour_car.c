/* Which stopped car breathes vapour (race/vapour_car.h). */
#include "game/race/vapour_car.h"

#include <math.h>
#include <stddef.h>

static const float STANDING = 0.5f, SIGHT = 40.0f, PIPE_BEHIND = 0.3f, PIPE_UP = 0.4f, PIPE_SIDE = 0.45f;   /* metres a second, metres */

void vapour_car(const RaceState *race, int slot, int followed, int amount, SprayV4Emit *e)
{
    e->vapour = 0;
    if (slot < 0 || slot >= race->racers || fabsf(e->speed) >= STANDING || race->cars[slot] == NULL || race->cars[followed] == NULL) return;
    const Car *car = race->cars[slot], *from = race->cars[followed];
    const float dx = (float)(car->x - from->x) / 65536.0f, dz = (float)(car->z - from->z) / 65536.0f;
    if (dx * dx + dz * dz > SIGHT * SIGHT) return;
    e->vapour = amount;
    e->pipe[0] = (e->wheel[0][0] + e->wheel[1][0]) * 0.5f - e->forward[0] * PIPE_BEHIND + e->right[0] * PIPE_SIDE;
    e->pipe[1] = (e->wheel[0][1] + e->wheel[1][1]) * 0.5f + PIPE_UP;
    e->pipe[2] = (e->wheel[0][2] + e->wheel[1][2]) * 0.5f - e->forward[1] * PIPE_BEHIND + e->right[1] * PIPE_SIDE;
}
