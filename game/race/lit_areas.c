/* port (lit areas; lit_areas.h) */
#include "game/race/lit_areas.h"

#include "game/race/track_mask.h"

#include <stdlib.h>
#include <string.h>

enum { COLOURS = 0xFE, NEAR_ENOUGH = 48 };   /* 0xFE and 0xFF are the shadow and see-through texels; colours this near (sum of the channel differences) are one */

int lit_areas_key(LitColours *c, uint8_t pixel, const uint8_t *colour)
{
    if (pixel >= COLOURS) return -1;
    if (colour == NULL || colour[3] < 128) return pixel;
    int best = -1, best_d = 0;
    for (int k = 0; k < c->extra; k++) {
        const uint8_t *e = c->rgb + 3 * (256 + k);
        const int d = abs(e[0] - colour[0]) + abs(e[1] - colour[1]) + abs(e[2] - colour[2]);
        if (best < 0 || d < best_d) best = k, best_d = d;
    }
    if (best >= 0 && (best_d <= NEAR_ENOUGH || c->extra == LIT_EXTRA)) return 256 + best;
    memcpy(c->rgb + 3 * (256 + c->extra), colour, 3);
    return 256 + c->extra++;
}

void lit_areas_count(const uint8_t *pixels, const uint8_t *lit, const uint8_t *colour, size_t n, LitColours *c, unsigned count[LIT_KEYS])
{
    for (size_t i = 0; i < n; i++) {
        const int key = lit[i] ? lit_areas_key(c, pixels[i], colour != NULL ? colour + 4 * i : NULL) : -1;
        if (key >= 0) count[key]++;
    }
}

static int distance(const LitColours *c, int a, int b)
{
    int d = 0;
    for (int k = 0; k < 3; k++) d += (c->rgb[3 * a + k] - c->rgb[3 * b + k]) * (c->rgb[3 * a + k] - c->rgb[3 * b + k]);
    return d;
}

static int closest(const LitColours *c, int key, const uint16_t picked[], int n)
{
    int best = 0;
    for (int k = 1; k < n; k++)
        if (distance(c, key, picked[k]) < distance(c, key, picked[best])) best = k;
    return best;
}

int lit_areas_pick(const unsigned count[LIT_KEYS], const LitColours *c, int max, uint16_t picked[], uint8_t nearest[LIT_KEYS])
{
    int n = 0;
    while (n < max) {
        int best = -1;
        unsigned long long score = 0;
        for (int key = 0; key < LIT_KEYS; key++) {
            if (count[key] == 0) continue;
            const unsigned long long s = (unsigned long long)count[key] * (n == 0 ? 1 : (unsigned)distance(c, key, picked[closest(c, key, picked, n)]));
            if (s > score) score = s, best = key;
        }
        if (best < 0) break;   /* none left that differs from the picked ones */
        picked[n++] = (uint16_t)best;
    }
    for (int key = 0; n > 0 && key < LIT_KEYS; key++)
        if (count[key] > 0) nearest[key] = (uint8_t)closest(c, key, picked, n);
    return n;
}

size_t lit_areas_paint(uint8_t *pixels, const uint8_t *lit, const uint8_t *colour, size_t n, LitColours *c, const unsigned count[LIT_KEYS], const uint8_t nearest[LIT_KEYS], const uint8_t entry[])
{
    size_t painted = 0;
    for (size_t i = 0; i < n; i++) {
        const int key = lit[i] ? lit_areas_key(c, pixels[i], colour != NULL ? colour + 4 * i : NULL) : -1;
        if (key < 0 || count[key] == 0) continue;
        pixels[i] = entry[nearest[key]];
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

/* a plane of `marked` (`bytes` a texel) over `t`'s own size (nearest neighbour), malloc'd; NULL when `from` is */
static uint8_t *scaled(const uint8_t *from, size_t bytes, const TrackTexture *t, const TrackTexture *marked)
{
    if (from == NULL || !t->present || t->bitmap.payload == NULL) return NULL;
    const size_t w = t->bitmap.width, h = t->bitmap.height, mw = marked->bitmap.width, mh = marked->bitmap.height;
    uint8_t *out = w > 0 && h > 0 ? malloc(w * h * bytes) : NULL;
    for (size_t y = 0; out != NULL && y < h; y++)
        for (size_t x = 0; x < w; x++) memcpy(out + (y * w + x) * bytes, from + ((y * mh / h) * mw + x * mw / w) * bytes, bytes);
    return out;
}

size_t lit_areas_apply(TrackArt *art, uint8_t palette[768], const uint8_t entry[LIT_AREA_ENTRIES], int *used)
{
    if (used != NULL) *used = 0;
    if (art == NULL || !track_has_lit()) return 0;
    LitColours colours = { .extra = 0 };
    memcpy(colours.rgb, palette, 768);   /* read before any entry is written */
    unsigned count[LIT_KEYS] = { 0 };
    for (int i = 0; i < TEXTURES; i++) {
        const TrackTexture *marked, *t = texture_of(art, i, &marked);
        uint8_t *lit = scaled(track_lit_for(marked), 1, t, marked), *colour = scaled(track_lit_colour_for(marked), 4, t, marked);
        if (lit != NULL) lit_areas_count(t->bitmap.payload, lit, colour, (size_t)t->bitmap.width * t->bitmap.height, &colours, count);
        free(lit), free(colour);
    }
    uint16_t picked[LIT_AREA_ENTRIES];
    uint8_t nearest[LIT_KEYS] = { 0 };
    const int n = lit_areas_pick(count, &colours, LIT_AREA_ENTRIES, picked, nearest);
    if (n == 0) return 0;
    for (int k = 0; k < n; k++) memcpy(palette + 3 * entry[k], colours.rgb + 3 * picked[k], 3);
    size_t painted = 0;
    for (int i = 0; i < TEXTURES; i++) {
        const TrackTexture *marked, *t = texture_of(art, i, &marked);
        uint8_t *lit = scaled(track_lit_for(marked), 1, t, marked), *colour = scaled(track_lit_colour_for(marked), 4, t, marked);
        if (lit != NULL) painted += lit_areas_paint((uint8_t *)(uintptr_t)t->bitmap.payload, lit, colour, (size_t)t->bitmap.width * t->bitmap.height, &colours, count, nearest, entry);
        free(lit), free(colour);
    }
    if (used != NULL) *used = n;
    return painted;
}
