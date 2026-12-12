/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "game/viewer/flare_map.h"

#include "game/sys/palette.h"

#include <string.h>

typedef struct {
    int add[3], skip;
    uint8_t map[256];
} FlareMap;

static FlareMap slots[FLARE_MAP_SLOTS];
static int used, oldest;   /* the slots filled, and the one the next new map takes once all are */
static uint8_t made_palette[768], made_usable[256];
static unsigned built;

void flare_map_get(const uint8_t palette[768], const uint8_t usable[256], int skip, const int add[3], uint8_t out[256])
{
    if (memcmp(made_palette, palette, 768) != 0 || memcmp(made_usable, usable, 256) != 0) {
        memcpy(made_palette, palette, 768), memcpy(made_usable, usable, 256);
        used = oldest = 0;
    }
    for (int i = 0; i < used; i++)
        if (slots[i].skip == skip && memcmp(slots[i].add, add, sizeof slots[i].add) == 0) {
            memcpy(out, slots[i].map, 256);
            return;
        }
    FlareMap *s;
    if (used < FLARE_MAP_SLOTS) s = &slots[used++];
    else s = &slots[oldest], oldest = (oldest + 1) % FLARE_MAP_SLOTS;
    s->skip = skip;
    memcpy(s->add, add, sizeof s->add);
    for (int d = 0; d < 256; d++) {
        int rgb[3];
        for (int k = 0; k < 3; k++) {
            rgb[k] = palette[3 * d + k] + add[k];
            if (rgb[k] > 255) rgb[k] = 255;
        }
        s->map[d] = d == skip || !usable[d] ? (uint8_t)d : (uint8_t)palette_nearest(palette, usable, rgb[0], rgb[1], rgb[2]);
    }
    built++;
    memcpy(out, s->map, 256);
}

unsigned flare_map_built(void) { return built; }
