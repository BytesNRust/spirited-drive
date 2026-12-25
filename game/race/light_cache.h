#ifndef TNFS_LIGHT_CACHE_H
#define TNFS_LIGHT_CACHE_H

/* port: the cars' lit tables, kept by their ratio and tone. The modern renderer keeps a table's pointer and reads it when the frame is
 * flushed, so the bytes of a table handed out stay until then. */

#include <stdint.h>

/* more tables than a frame makes: each car draw makes one at most, the mirror's too */
enum { LIGHT_CACHE_TABLES = 64, LIGHT_CACHE_KEY = 8 };

typedef struct {
    struct { int key[LIGHT_CACHE_KEY]; uint8_t table[256]; int used; } at[LIGHT_CACHE_TABLES];
    uint8_t made_for[768];
    int next, valid;
} LightCache;

/* the table of `key` under `palette`; `*make` 1: it is new, for the caller to fill */
uint8_t *light_cache_table(LightCache *cache, const uint8_t palette[768], const int key[LIGHT_CACHE_KEY], int *make);

#endif
