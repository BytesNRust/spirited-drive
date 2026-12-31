/* port: see track_shade.h. */
#include "race/track_shade.h"

#include <stdlib.h>
#include <string.h>

enum { SEGMENT_NODES = 4, SEGMENT_TEXTURES = 10, ROAD_LEFT = 0, ROAD_RIGHT = 5, GREY_SPREAD = 8, CLEAR = 0xFF, CHROMA_WEIGHT = 4, NEAR_BLACK = 32, ROUNDING = 8 };

const TrackTexture *track_art_texture(const TrackArt *art, int flat)
{
    if (flat < 0) return NULL;
    int slot = flat / TRACK_TEXTURE_VARIANTS;
    const int variant = flat % TRACK_TEXTURE_VARIANTS;
    const TrackTexture *t = NULL;
    if (slot < TRACK_TEXTURE_SLOTS) t = &art->slots[slot][variant];
    else if (slot - TRACK_TEXTURE_SLOTS < art->shade_count) t = &art->shade[slot - TRACK_TEXTURE_SLOTS][variant];
    return t != NULL && t->present ? t : NULL;
}

static double luminance(const double c[3]) { return 0.30 * c[0] + 0.59 * c[1] + 0.11 * c[2]; }

/* the palette entry nearest to `want`, hue before brightness */
static uint8_t nearest(const uint8_t palette[768], const uint8_t usable[256], const double want[3])
{
    const double wl = luminance(want);
    double best = 1e30;
    uint8_t found = 0;
    for (int e = 0; e < CLEAR; e++) {
        if (!usable[e]) continue;
        const double c[3] = { palette[3 * e], palette[3 * e + 1], palette[3 * e + 2] };
        const double l = luminance(c), red = (c[0] - l) - (want[0] - wl), blue = (c[2] - l) - (want[2] - wl);
        const double d = (l - wl) * (l - wl) + CHROMA_WEIGHT * (red * red + blue * blue);
        if (d < best) best = d, found = (uint8_t)e;
    }
    return found;
}

/* the entries the copies may become: those the track's own textures show, the kept ones aside */
static void usable_entries(const TrackArt *art, const uint8_t *keep, uint8_t usable[256])
{
    memset(usable, 0, 256);
    for (int s = 0; s < TRACK_TEXTURE_SLOTS; s++) {
        const TrackTexture *t = &art->slots[s][0];
        for (size_t i = 0; t->present && i < (size_t)t->bitmap.width * t->bitmap.height; i++) usable[t->bitmap.payload[i]] = 1;
    }
    for (int e = 0; keep != NULL && e < 256; e++)
        if (keep[e]) usable[e] = 0;
}

/* what each palette index becomes `gain` times lighter: its channels keep their proportion (the largest stops at 255); a near grey stays grey, and a near black one step off grey (the palette's rounding) too, so no hue is made up */
static void lighter(const uint8_t palette[768], const uint8_t usable[256], const uint8_t *keep, double gain, uint8_t lut[256])
{
    for (int e = 0; e < CLEAR; e++) {
        const double c[3] = { palette[3 * e], palette[3 * e + 1], palette[3 * e + 2] };
        double hi = c[0], low = c[0], want[3];
        for (int k = 1; k < 3; k++) hi = c[k] > hi ? c[k] : hi, low = c[k] < low ? c[k] : low;
        for (int k = 0; k < 3; k++) want[k] = (hi - low < GREY_SPREAD || (hi <= NEAR_BLACK && hi - low <= ROUNDING) ? luminance(c) : c[k]) * gain;
        double top = want[0];
        for (int k = 1; k < 3; k++) top = want[k] > top ? want[k] : top;
        for (int k = 0; top > 255 && k < 3; k++) want[k] *= 255 / top;
        lut[e] = keep != NULL && keep[e] ? (uint8_t)e : nearest(palette, usable, want);
    }
    lut[CLEAR] = CLEAR;
}

/* the copy of `slot`, `gain` times lighter, in shade[at]: variants that shared a bitmap share the copy. 0 without memory. */
static int copy_slot(TrackArt *art, const uint8_t *night, const TunnelLampTexture *lamps, int lamp_count, int slot, float gain, int at)
{
    uint8_t usable[256], lut[256], keep[256] = { 0 };
    for (int e = 0; night != NULL && e < 256; e++) keep[e] = night[e];
    for (int l = 0; l < lamp_count; l++) {   /* a lamp painted on it: its colours are not darkened (view_lamps.c), so they stay as they are */
        const TrackTexture *t = &art->slots[slot][0];
        uint8_t exempt[256];
        if (lamps[l].slot != slot) continue;
        tunnel_lamp_texture_exempt(&lamps[l], t->bitmap.payload, t->bitmap.width, t->bitmap.height, exempt);
        for (int e = 0; e < 256; e++) keep[e] |= exempt[e];
    }
    usable_entries(art, keep, usable);
    lighter(art->palette, usable, keep, gain, lut);
    for (int v = 0; v < TRACK_TEXTURE_VARIANTS; v++) {
        const TrackTexture *own = &art->slots[slot][v];
        TrackTexture t = *own;
        if (own->present && v > 0 && own->bitmap.payload == art->slots[slot][v - 1].bitmap.payload) t = art->shade[at][v - 1];
        else if (own->present) {
            const size_t n = (size_t)own->bitmap.width * own->bitmap.height;
            uint8_t *px = malloc(n > 0 ? n : 1);
            if (px == NULL) return 0;
            for (size_t i = 0; i < n; i++) px[i] = lut[own->bitmap.payload[i]];
            t.bitmap.payload = px;
        }
        art->shade[at][v] = t;
    }
    art->shade_of[at] = (uint8_t)slot, art->shade_gain[at] = gain;
    return 1;
}

int track_shade_apply(TrackArt *art, const TrackLightArt *lines, const uint8_t *tunnel, uint32_t nodes, const uint8_t *keep, const TunnelLampTexture *lamps, int lamp_count, TrackShadeSegment segment, void *ctx)
{
    if (art == NULL || lines == NULL || tunnel == NULL || !art->has_palette || art->shade_count > 0) return 0;
    int copy_of[2][TRACK_TEXTURE_SLOTS] = { { 0 } };   /* 1 + the copy's index; [1]: the tunnels', [0]: the open road's, a copy of its own that gives the car's light no gain */
    for (uint32_t s = 0; s < nodes / SEGMENT_NODES; s++) {
        const uint32_t node = s * SEGMENT_NODES;
        const int in = tunnel[node] != 0;
        uint8_t *const texture = segment(ctx, s);
        for (int i = 0; texture != NULL && i < SEGMENT_TEXTURES; i++) {
            const int slot = texture[i];
            if (slot >= TRACK_TEXTURE_SLOTS || lines->texture_gain[slot] <= 1.0f || (!in && !lines->texture_open[slot])) continue;
            int *const copy = &copy_of[in][slot];
            if (*copy == 0 && art->shade_count < TRACK_SHADE_SLOTS && copy_slot(art, keep, lamps, lamp_count, slot, lines->texture_gain[slot], art->shade_count)) {
                if (!in) art->shade_gain[art->shade_count] = 1.0f;
                *copy = ++art->shade_count;
            }
            if (*copy != 0) texture[i] = (uint8_t)(TRACK_TEXTURE_SLOTS + *copy - 1);
        }
    }
    return art->shade_count;
}

float track_shade_node_gain(const TrackArt *art, uint32_t node, TrackShadeSegment segment, void *ctx)
{
    if (art == NULL || art->shade_count == 0) return 1.0f;
    const uint8_t *const texture = segment(ctx, node / SEGMENT_NODES);
    if (texture == NULL) return 1.0f;
    float sum = 0.0f;
    static const int ROAD[2] = { ROAD_LEFT, ROAD_RIGHT };
    for (int k = 0; k < 2; k++) {
        const int at = texture[ROAD[k]] - TRACK_TEXTURE_SLOTS;
        sum += at >= 0 && at < art->shade_count ? art->shade_gain[at] : 1.0f;
    }
    return sum / 2.0f;
}

int track_shade_source(const TrackArt *art, int slot)
{
    const int at = slot - TRACK_TEXTURE_SLOTS;
    return art != NULL && at >= 0 && at < art->shade_count ? art->shade_of[at] : slot;
}

void track_shade_free(TrackArt *art)
{
    for (int i = 0; art != NULL && i < art->shade_count; i++)
        for (int v = 0; v < TRACK_TEXTURE_VARIANTS; v++)
            if (art->shade[i][v].present && (v == 0 || art->shade[i][v].bitmap.payload != art->shade[i][v - 1].bitmap.payload)) free((void *)art->shade[i][v].bitmap.payload);
    if (art != NULL) art->shade_count = 0;
}
