/* See sky_behind.h. */
#include "game/gfx/sky_behind.h"

#include "core/raster/flat.h"

#include <stddef.h>

static SkyBehind behind;

void sky_behind_set(const SkyBehind *under)
{
    behind = under != NULL ? *under : (SkyBehind){ 0 };
    if (under != NULL) flat_shade_keep(under->marker, under->mirror_marker, under->door_marker);
    else flat_shade_keep(-1, -1, -1);
}

const SkyBehind *sky_behind(void) { return behind.sky != NULL ? &behind : NULL; }

static int held(int v) { return v < 0 ? 0 : v > 255 ? 255 : v; }

void sky_behind_add(uint32_t *word, int lit)
{
    const uint8_t *add = behind.palette + 3 * lit, *black = behind.palette + 3 * behind.black;
    uint32_t out = *word & 0xff000000u;
    for (int shift = 16, i = 0; i < 3; i++, shift -= 8)
        out |= (uint32_t)held((int)(*word >> shift & 255) + (add[i] > black[i] ? add[i] - black[i] : 0)) << shift;
    *word = out;
}

void sky_behind_mix(uint32_t *word, int on_black, int on_white)
{
    const uint8_t *black = behind.palette + 3 * behind.black, *white = behind.palette + 3 * behind.white;
    const uint8_t *ob = behind.palette + 3 * on_black, *ow = behind.palette + 3 * on_white;
    uint32_t out = *word & 0xff000000u;
    for (int shift = 16, i = 0; i < 3; i++, shift -= 8) {
        const int v = (int)(*word >> shift & 255), span = white[i] - black[i];
        const int got = span <= 0 ? v + ob[i] - black[i] : ob[i] + ((v - black[i]) * (ow[i] - ob[i]) + span / 2) / span;
        out |= (uint32_t)held(got) << shift;
    }
    *word = out;
}
