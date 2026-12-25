#include "game/race/light_cache.h"

#include <string.h>

uint8_t *light_cache_table(LightCache *cache, const uint8_t palette[768], const int key[LIGHT_CACHE_KEY], int *make)
{
    if (!cache->valid || memcmp(cache->made_for, palette, sizeof cache->made_for) != 0) {   /* a fade, or a car's own entry written by its draw */
        for (int i = 0; i < LIGHT_CACHE_TABLES; i++) cache->at[i].used = 0;   /* the keys only: the bytes may be waiting to be drawn */
        memcpy(cache->made_for, palette, sizeof cache->made_for), cache->valid = 1;
    }
    *make = 0;
    for (int i = 0; i < LIGHT_CACHE_TABLES; i++)
        if (cache->at[i].used && memcmp(cache->at[i].key, key, sizeof cache->at[i].key) == 0) return cache->at[i].table;
    const int slot = cache->next;
    cache->next = (cache->next + 1) % LIGHT_CACHE_TABLES;
    memcpy(cache->at[slot].key, key, sizeof cache->at[slot].key), cache->at[slot].used = 1;
    *make = 1;
    return cache->at[slot].table;
}
