/* See sky_behind.h. */
#include "game/gfx/sky_behind.h"

#include "core/raster/flat.h"
#include "game/sys/bands.h"
#include "game/sys/palette.h"

#include <stddef.h>
#include <string.h>

static SkyBehind behind;
static uint8_t may_show[256];   /* every entry but the markers: the lamps' own bright ones too */
static unsigned frame;          /* counts the skies set, so that what was found for the last one is found again */

void sky_behind_set(const SkyBehind *under)
{
    behind = under != NULL ? *under : (SkyBehind){ 0 };
    frame++;
    for (int i = 0; i < 256; i++) may_show[i] = i != behind.marker && i != behind.mirror_marker && i != behind.door_marker;
    if (under != NULL) flat_shade_keep(under->marker, under->mirror_marker, under->door_marker);
    else flat_shade_keep(-1, -1, -1);
}

const SkyBehind *sky_behind(void) { return behind.sky != NULL ? &behind : NULL; }

static int held(int v) { return v < 0 ? 0 : v > 255 ? 255 : v; }

/* `word` as the nearest of the colours the frame shows, its top byte kept; the same sums come again and again, so the last ones are remembered (a thread has its own) */
static uint32_t rounded(uint32_t word)
{
    enum { KEPT = 1024 };
    static BANDS_THREAD_LOCAL struct { uint32_t word, got; unsigned frame; } kept[KEPT];
    if (behind.shown == NULL) return word;
    const uint32_t at = (word * 2654435761u) >> 22;
    if (kept[at].frame != frame || kept[at].word != word) {
        const uint8_t *c = behind.shown + 3 * palette_nearest(behind.shown, may_show, word >> 16 & 255, word >> 8 & 255, word & 255);
        kept[at].word = word, kept[at].frame = frame;
        kept[at].got = (word & 0xff000000u) | (uint32_t)c[0] << 16 | (uint32_t)c[1] << 8 | c[2];
    }
    return kept[at].got;
}

void sky_behind_add(uint32_t *word, int lit)
{
    const uint8_t *add = behind.palette + 3 * lit, *black = behind.palette + 3 * behind.black;
    uint32_t out = *word & 0xff000000u;
    if (add[0] <= black[0] && add[1] <= black[1] && add[2] <= black[2]) return;   /* adds nothing: the word as it is, not rounded */
    for (int shift = 16, i = 0; i < 3; i++, shift -= 8)
        out |= (uint32_t)held((int)(*word >> shift & 255) + (add[i] > black[i] ? add[i] - black[i] : 0)) << shift;
    *word = rounded(out);
}

void sky_behind_mix(uint32_t *word, int on_black, int on_white)
{
    const uint8_t *black = behind.palette + 3 * behind.black, *white = behind.palette + 3 * behind.white;
    const uint8_t *ob = behind.palette + 3 * on_black, *ow = behind.palette + 3 * on_white;
    uint32_t out = *word & 0xff000000u;
    if (memcmp(ob, black, 3) == 0 && memcmp(ow, white, 3) == 0) return;   /* a sprite's empty texel: the word as it is, to the bit */
    for (int shift = 16, i = 0; i < 3; i++, shift -= 8) {
        const int v = (int)(*word >> shift & 255), span = white[i] - black[i];
        const int got = span <= 0 ? v + ob[i] - black[i] : ob[i] + ((v - black[i]) * (ow[i] - ob[i]) + span / 2) / span;
        out |= (uint32_t)held(got) << shift;
    }
    *word = out;   /* not rounded: a faint mix jumps to a colour far from the sky's, and the sprite's box shows (BYTES-864) */
}
