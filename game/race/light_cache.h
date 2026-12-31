#ifndef TNFS_LIGHT_CACHE_H
#define TNFS_LIGHT_CACHE_H

/* port: the cars' lit tables, kept by their ratio and tone. The modern renderer keeps a table's pointer and reads it when the frame is
 * flushed, so the bytes of a table handed out stay until then. */

#include <stdint.h>

/* more tables than a frame makes: each car draw makes one at most, the mirror's too */
enum { LIGHT_CACHE_TABLES = 64, LIGHT_CACHE_KEY = 8 };

typedef struct {
    struct { int key[LIGHT_CACHE_KEY]; uint8_t table[256], made_for[768], usable[256], emissive[256]; int used; } at[LIGHT_CACHE_TABLES];
    int next;
} LightCache;

/* the table of `key` under `palette` (and the usable and emissive entries as they are). `*make` 0: ready; 1: new, for the caller to fill; 2: new, a copy of the one made under another
 * palette that differs only in entries the searches cannot pick (a brake lamp lit), for the caller to fill the rows set in `rows` */
uint8_t *light_cache_table(LightCache *cache, const uint8_t palette[768], const int key[LIGHT_CACHE_KEY], int *make, uint8_t rows[256]);

#endif
