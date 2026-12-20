#include "game/race/fine_queue.h"

#include <string.h>

static int slot_of(const InputQueue *q) { return (int)((uint32_t)(q->clock / 2) & (INPUT_SLOTS - 1)); }

void fine_queue_clear(FineQueue *f)
{
    for (int p = 0; p < RACE_PLAYERS; p++)
        for (int s = 0; s < INPUT_SLOTS; s++) f->value[p][s] = (int16_t)FINE_NONE;
}

void fine_queue_put(FineQueue *f, int32_t player, const InputQueue *q, int32_t fine, int32_t mirrored)
{
    if ((uint32_t)player >= RACE_PLAYERS) return;
    if (fine != FINE_NONE && mirrored) fine = -fine;
    f->value[player][slot_of(q)] = (int16_t)fine;
}

int32_t fine_queue_take(FineQueue *f, int32_t player, int32_t slot)
{
    if ((uint32_t)player >= RACE_PLAYERS) return FINE_NONE;
    int16_t *const v = &f->value[player][slot & (INPUT_SLOTS - 1)];
    const int32_t out = *v;
    *v = (int16_t)FINE_NONE;
    return out;
}

void fine_queue_apply(RaceState *race, int32_t player, int32_t value)
{
    if ((uint32_t)player >= RACE_PLAYERS) return;
    race->port_fine_on[player] = value != FINE_NONE;
    race->port_fine_steer[player] = value != FINE_NONE ? value : 0;
}

void fine_queue_refresh(FineQueue *f, int32_t player, int32_t fine, int32_t mirrored)
{
    if ((uint32_t)player >= RACE_PLAYERS || fine == FINE_NONE) return;
    if (mirrored) fine = -fine;
    for (int s = 0; s < INPUT_SLOTS; s++)
        if (f->value[player][s] != FINE_NONE) f->value[player][s] = (int16_t)fine;
}
