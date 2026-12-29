/* port (lit areas; lit_areas.h) */
#include "game/race/lit_areas.h"

#include "game/race/track_mask.h"

#include <stdlib.h>
#include <string.h>

enum { COLOURS = 0xFE };   /* 0xFE and 0xFF are the shadow and see-through texels */

void lit_areas_count(const uint8_t *pixels, const uint8_t *lit, size_t n, unsigned count[256])
{
    for (size_t i = 0; i < n; i++)
        if (lit[i] && pixels[i] < COLOURS) count[pixels[i]]++;
}

static int distance(const uint8_t palette[768], int a, int b)
{
    int d = 0;
    for (int k = 0; k < 3; k++) d += (palette[3 * a + k] - palette[3 * b + k]) * (palette[3 * a + k] - palette[3 * b + k]);
    return d;
}

static int closest(const uint8_t palette[768], int colour, const uint8_t picked[], int n)
{
    int best = 0;
    for (int k = 1; k < n; k++)
        if (distance(palette, colour, picked[k]) < distance(palette, colour, picked[best])) best = k;
    return best;
}

int lit_areas_pick(const unsigned count[256], const uint8_t palette[768], int max, uint8_t picked[], uint8_t nearest[256])
{
    int n = 0;
    while (n < max) {
        int best = -1;
        unsigned long long score = 0;
        for (int c = 0; c < COLOURS; c++) {
            if (count[c] == 0) continue;
            const unsigned long long s = (unsigned long long)count[c] * (n == 0 ? 1 : (unsigned)distance(palette, c, picked[closest(palette, c, picked, n)]));
            if (s > score) score = s, best = c;
        }
        if (best < 0) break;   /* none left that differs from the picked ones */
        picked[n++] = (uint8_t)best;
    }
    for (int c = 0; n > 0 && c < COLOURS; c++)
        if (count[c] > 0) nearest[c] = (uint8_t)closest(palette, c, picked, n);
    return n;
}

size_t lit_areas_paint(uint8_t *pixels, const uint8_t *lit, size_t n, const unsigned count[256], const uint8_t nearest[256], const uint8_t entry[])
{
    size_t painted = 0;
    for (size_t i = 0; i < n; i++) {
        if (!lit[i] || pixels[i] >= COLOURS || count[pixels[i]] == 0) continue;
        pixels[i] = entry[nearest[pixels[i]]];
        painted++;
    }
    return painted;
}

enum { SLOTS = TRACK_TEXTURE_SLOTS * TRACK_TEXTURE_VARIANTS, TEXTURES = SLOTS + TRACK_SCENERY_TEXTURES };

/* texture `i` of `art` (the slots' variants, then the boards) and its green plane: the one of the slot's variant 0 */
static const TrackTexture *texture_of(const TrackArt *art, int i, const TrackTexture **marked)
{
    if (i >= SLOTS) return *marked = &art->scenery[i - SLOTS], *marked;
    *marked = &art->slots[i / TRACK_TEXTURE_VARIANTS][0];
    return &art->slots[i / TRACK_TEXTURE_VARIANTS][i % TRACK_TEXTURE_VARIANTS];
}

/* the plane over `t`'s own size (nearest neighbour), malloc'd; NULL when it has none */
static uint8_t *plane_for(const TrackTexture *t, const TrackTexture *marked)
{
    const uint8_t *lit = track_lit_for(marked);
    if (lit == NULL || !t->present || t->bitmap.payload == NULL) return NULL;
    const size_t w = t->bitmap.width, h = t->bitmap.height, mw = marked->bitmap.width, mh = marked->bitmap.height;
    uint8_t *out = w > 0 && h > 0 ? malloc(w * h) : NULL;
    for (size_t y = 0; out != NULL && y < h; y++)
        for (size_t x = 0; x < w; x++) out[y * w + x] = lit[(y * mh / h) * mw + x * mw / w];
    return out;
}

size_t lit_areas_apply(TrackArt *art, uint8_t palette[768], const uint8_t entry[LIT_AREA_ENTRIES], int *used)
{
    if (used != NULL) *used = 0;
    if (art == NULL || !track_has_lit()) return 0;
    unsigned count[256] = { 0 };
    for (int i = 0; i < TEXTURES; i++) {
        const TrackTexture *marked, *t = texture_of(art, i, &marked);
        uint8_t *lit = plane_for(t, marked);
        if (lit != NULL) lit_areas_count(t->bitmap.payload, lit, (size_t)t->bitmap.width * t->bitmap.height, count);
        free(lit);
    }
    uint8_t picked[LIT_AREA_ENTRIES], nearest[256] = { 0 };
    const int n = lit_areas_pick(count, palette, LIT_AREA_ENTRIES, picked, nearest);
    if (n == 0) return 0;
    uint8_t rgb[LIT_AREA_ENTRIES][3];
    for (int k = 0; k < n; k++) memcpy(rgb[k], palette + 3 * picked[k], 3);   /* read before any entry is written */
    for (int k = 0; k < n; k++) memcpy(palette + 3 * entry[k], rgb[k], 3);
    size_t painted = 0;
    for (int i = 0; i < TEXTURES; i++) {
        const TrackTexture *marked, *t = texture_of(art, i, &marked);
        uint8_t *lit = plane_for(t, marked);
        if (lit != NULL) painted += lit_areas_paint((uint8_t *)(uintptr_t)t->bitmap.payload, lit, (size_t)t->bitmap.width * t->bitmap.height, count, nearest, entry);
        free(lit);
    }
    if (used != NULL) *used = n;
    return painted;
}
