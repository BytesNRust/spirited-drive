#include "game/audio/give_way.h"

enum { DOWN_MS = 50, UP_MS = 300, MOST = GIVE_WAY_WHOLE - GIVE_WAY_LOW };

void give_way(GiveWay *g, int speaking, int16_t *mix, uint32_t frames, uint32_t rate)
{
    const int32_t down = MOST / (int32_t)(rate * DOWN_MS / 1000) + 1, up = MOST / (int32_t)(rate * UP_MS / 1000) + 1;
    if (!speaking && g->given == 0) return;
    for (uint32_t i = 0; i < frames; i++) {
        const int32_t next = speaking ? g->given + down : g->given - up;
        g->given = next < 0 ? 0 : next > MOST ? MOST : next;
        for (uint32_t c = 0; c < 2; c++) mix[2 * i + c] = (int16_t)((int64_t)mix[2 * i + c] * (GIVE_WAY_WHOLE - g->given) / GIVE_WAY_WHOLE);
    }
}
