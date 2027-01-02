/* port (tunnel gradient, file tunnels): the brightness of the road's texture beside a node, and the ratio of two nodes' (a file tunnel's mouth, drive_light.c). The light's nodes and the TRI's are both in the run's
 * direction (a reversed run's TRI is the mirrored one), so a node reads its own segment as it is: there is no direction here. */
#include "viewer/mouth_ratio.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "race/track_geometry.h"
#include "race/track_shade.h"
#include "raster/quad_pixel.h"

static const Tri *mouth_tri;
static const TrackArt *mouth_art;
static TrackLightArt mouth_lines;

void mouth_ratio_set_tri(const Tri *tri) { mouth_tri = tri; }

void mouth_ratio_set_lines(const TrackLightArt *lines)
{
    static const TrackLightArt none;
    mouth_lines = lines != NULL ? *lines : none;
}

static double line_gain(int slot, int in_tunnel)
{
    if (slot < 0 || slot >= TRACK_LIGHT_TEXTURE_SLOTS || mouth_lines.texture_gain[slot] <= 1.0f || (!in_tunnel && !mouth_lines.texture_open[slot])) return 1.0;
    return mouth_lines.texture_gain[slot];
}

/* the two lanes next to the centre, the segment's variant 0, as drawn (a file's `texture_gain` in), 0..255; 0 when the node has none */
static float node_road_lum(uint32_t tri_node, int in_tunnel)
{
    TrackSegment seg;
    if (mouth_tri == NULL || mouth_art == NULL || !mouth_art->has_palette || mouth_tri->node_count < TRI_NODES_PER_SEGMENT) return 0.0f;
    if (track_decode_segment(mouth_tri, (tri_node % mouth_tri->node_count) / TRI_NODES_PER_SEGMENT, &seg) != TRI_OK) return 0.0f;
    double sum = 0.0;
    size_t n = 0;
    for (int k = 0; k < 2; k++) {
        const int slot = track_shade_source(mouth_art, seg.texture[k * 5]);   /* a lighter copy reads as the painted one (track_shade.h) */
        const FshEntry *const t = slot < TRACK_TEXTURE_SLOTS && mouth_art->slots[slot][0].present ? &mouth_art->slots[slot][0].bitmap : NULL;
        const double gain = line_gain(slot, in_tunnel);
        for (size_t i = 0; t != NULL && t->payload != NULL && i < (size_t)t->width * (size_t)t->height; i++, n++) {
            const uint8_t *const c = mouth_art->palette + 3 * (size_t)t->payload[i];
            sum += fmin(gain * (0.30 * c[0] + 0.59 * c[1] + 0.11 * c[2]), 255.0);
        }
    }
    return n > 0 ? (float)(sum / (double)n) : 0.0f;
}

float mouth_ratio_between(uint32_t tunnel_node, uint32_t other_node, int other_in_tunnel)
{
    const float in = node_road_lum(tunnel_node, 1), out = node_road_lum(other_node, other_in_tunnel);
    return in > 0.0f && out > 0.0f ? in / out : 1.0f;
}

float mouth_ratio(void *user, uint32_t tunnel_node, uint32_t outside_node)
{
    (void)user;
    return mouth_ratio_between(tunnel_node, outside_node, 0);
}

/* a texture's mean luminance as the palette has it, from about a thousand of its texels (it is asked for every frame) */
static float drawn_lum(const FshEntry *t)
{
    const size_t n = (size_t)t->width * (size_t)t->height, step = (n / 1024) | 1;
    double sum = 0.0;
    size_t seen = 0;
    for (size_t i = 0; t->payload != NULL && i < n; i += step, seen++) {
        const uint8_t *const c = mouth_art->palette + 3 * (size_t)t->payload[i];
        sum += 0.30 * c[0] + 0.59 * c[1] + 0.11 * c[2];
    }
    return seen > 0 ? (float)(sum / (double)seen) : 0.0f;
}

/* the asphalts made for the mix, one for each pair of textures that meet; kept until the next track, as a recorded frame draws them by pointer */
typedef struct Asphalt {
    struct Asphalt *next;
    const uint8_t *own, *other;   /* the payloads it was made of */
    FshEntry bitmap;
    uint8_t payload[];
} Asphalt;
static Asphalt *asphalts;

void mouth_ratio_set_art(const TrackArt *art)
{
    while (asphalts != NULL) {
        Asphalt *const next = asphalts->next;
        free(asphalts);
        asphalts = next;
    }
    mouth_art = art;
}

static float texel_lum(uint8_t texel)
{
    const uint8_t *const c = mouth_art->palette + 3 * (size_t)texel;
    return 0.30f * (float)c[0] + 0.59f * (float)c[1] + 0.11f * (float)c[2];
}

#define PAINT_OVER_MEAN 1.5f   /* a painted line's texel is this much lighter than its texture's mean: the cities' asphalts reach 1.4 of it, their lines start at 1.6 */

/* `other` with no texel (MAP_SKIP_TEXEL) where it or `own`, stretched to its size, has paint; `other` itself when there is no memory */
static const FshEntry *asphalt_of(const FshEntry *own, float own_lum, const FshEntry *other, float other_lum)
{
    for (const Asphalt *a = asphalts; a != NULL; a = a->next)
        if (a->own == own->payload && a->other == other->payload) return &a->bitmap;
    const size_t w = other->width, h = other->height;
    if (own->payload == NULL || other->payload == NULL || w == 0 || h == 0) return other;
    Asphalt *const made = malloc(sizeof *made + w * h);
    if (made == NULL) return other;
    made->own = own->payload, made->other = other->payload;
    for (size_t y = 0; y < h; y++)
        for (size_t x = 0; x < w; x++) {
            const uint8_t theirs = other->payload[y * w + x], mine = own->payload[y * own->height / h * own->width + x * own->width / w];
            made->payload[y * w + x] = texel_lum(theirs) > PAINT_OVER_MEAN * other_lum || texel_lum(mine) > PAINT_OVER_MEAN * own_lum ? MAP_SKIP_TEXEL : theirs;
        }
    made->bitmap = *other;
    made->bitmap.payload = made->payload, made->bitmap.payload_size = w * h;
    made->next = asphalts, asphalts = made;
    return &made->bitmap;
}

static float mix_weight(uint32_t node, uint32_t edge)
{
    const float away = (float)(node > edge ? node - edge : edge - node);
    return away < MOUTH_MIX_NODES ? 0.5f * (1.0f - away / MOUTH_MIX_NODES) : 0.0f;
}

int mouth_mix(const FshEntry *drawn, int strip, uint32_t segment_node, uint32_t from, uint32_t to, MouthMix *out)
{
    if (drawn == NULL || strip < 0 || strip % 5 > 1 || mouth_tri == NULL || mouth_art == NULL || !mouth_art->has_palette || mouth_tri->node_count < 2 * TRI_NODES_PER_SEGMENT) return 0;
    const uint32_t segments = mouth_tri->node_count / TRI_NODES_PER_SEGMENT, segment = segment_node / TRI_NODES_PER_SEGMENT, start = segment * TRI_NODES_PER_SEGMENT, end = start + TRI_NODES_PER_SEGMENT;
    if (segment >= segments || from < start || to < start || from > end || to > end) return 0;
    const int before = from + to < start + end;   /* the boundary it is nearest to */
    const uint32_t edge = before ? start : end;
    const float w0 = mix_weight(from, edge), w1 = mix_weight(to, edge);
    if (w0 <= 0.0f && w1 <= 0.0f) return 0;
    TrackSegment own, next;
    if (track_decode_segment(mouth_tri, segment, &own) != TRI_OK || track_decode_segment(mouth_tri, (segment + (before ? segments - 1 : 1)) % segments, &next) != TRI_OK) return 0;
    if (own.texture[strip] == next.texture[strip]) return 0;
    for (int v = 0; v < TRACK_TEXTURE_VARIANTS; v++) {
        const TrackTexture *const mine = track_art_texture(mouth_art, own.texture[strip] * TRACK_TEXTURE_VARIANTS + v), *const other = track_art_texture(mouth_art, next.texture[strip] * TRACK_TEXTURE_VARIANTS + v);
        if (mine == NULL || &mine->bitmap != drawn) continue;
        if (other == NULL || other->transparent || other->bitmap.payload == drawn->payload) return 0;
        const float lum = drawn_lum(drawn), other_lum = drawn_lum(&other->bitmap);
        *out = (MouthMix){ &other->bitmap, asphalt_of(drawn, lum, &other->bitmap, other_lum), { w0, w1 }, edge, lum > 0.0f && other_lum > 0.0f ? lum / other_lum : 1.0f };
        return 1;
    }
    return 0;
}

void mouth_mix_gains(float light, float weight, float *own, float *other)
{
    const float met = fminf(1.0f, 1.0f / light);   /* the piece's own at the boundary */
    *own = 1.0f + (met - 1.0f) * fminf(2.0f * weight, 1.0f);
    *other = *own * light;
}
