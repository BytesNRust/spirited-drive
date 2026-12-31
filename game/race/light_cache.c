#include "game/race/light_cache.h"

#include "game/sys/palette.h"

#include <string.h>

/* 1 when the tables of `before` are those of `palette` but for some rows, which are set in `rows`: every entry that moved is one the searches cannot pick (a brake lamp lit) */
static int patchable(const uint8_t before[768], const uint8_t palette[768], uint8_t rows[256])
{
    const uint8_t *const usable = palette_usable();
    for (int e = 0; e < 256; e++) {
        rows[e] = memcmp(before + 3 * e, palette + 3 * e, 3) != 0;
        if (rows[e] && usable[e]) return 0;
    }
    return 1;
}

uint8_t *light_cache_table(LightCache *cache, const uint8_t palette[768], const int key[LIGHT_CACHE_KEY], int *make, uint8_t rows[256])
{
    int from = -1;   /* a table of this key to patch */
    *make = 0;
    for (int i = 0; i < LIGHT_CACHE_TABLES; i++) {
        if (!cache->at[i].used || memcmp(cache->at[i].key, key, sizeof cache->at[i].key) != 0) continue;
        if (memcmp(cache->at[i].usable, palette_usable(), 256) != 0 || memcmp(cache->at[i].emissive, palette_emissive(), 256) != 0) continue;
        if (memcmp(cache->at[i].made_for, palette, 768) == 0) return cache->at[i].table;
        if (from < 0) from = i;
    }
    uint8_t moved[256];
    const int patch = from >= 0 && patchable(cache->at[from].made_for, palette, moved);
    /* a new slot each time, never the old bytes: they may be waiting to be drawn */
    const int slot = cache->next;
    cache->next = (cache->next + 1) % LIGHT_CACHE_TABLES;
    if (patch) {
        if (slot != from) memcpy(cache->at[slot].table, cache->at[from].table, 256);
        memcpy(rows, moved, 256);
    }
    memcpy(cache->at[slot].key, key, sizeof cache->at[slot].key), cache->at[slot].used = 1;
    memcpy(cache->at[slot].made_for, palette, 768);
    memcpy(cache->at[slot].usable, palette_usable(), 256);
    memcpy(cache->at[slot].emissive, palette_emissive(), 256);
    *make = patch ? 2 : 1;
    return cache->at[slot].table;
}
