/* port (tunnel gradient, file tunnels): the brightness of the road's texture beside a node, and the ratio of two nodes' (a file tunnel's mouth, drive_light.c). The light's nodes and the TRI's are both in the run's
 * direction (a reversed run's TRI is the mirrored one), so a node reads its own segment as it is: there is no direction here. */
#include "viewer/mouth_ratio.h"

#include "race/track_geometry.h"
#include "race/track_shade.h"

static const Tri *mouth_tri;
static const TrackArt *mouth_art;

void mouth_ratio_set_tri(const Tri *tri) { mouth_tri = tri; }
void mouth_ratio_set_art(const TrackArt *art) { mouth_art = art; }

/* the two lanes next to the centre, the segment's variant 0, 0..255; 0 when the node has none */
static float node_road_lum(uint32_t tri_node)
{
    TrackSegment seg;
    if (mouth_tri == NULL || mouth_art == NULL || !mouth_art->has_palette || mouth_tri->node_count < TRI_NODES_PER_SEGMENT) return 0.0f;
    if (track_decode_segment(mouth_tri, (tri_node % mouth_tri->node_count) / TRI_NODES_PER_SEGMENT, &seg) != TRI_OK) return 0.0f;
    double sum = 0.0;
    size_t n = 0;
    for (int k = 0; k < 2; k++) {
        const int slot = track_shade_source(mouth_art, seg.texture[k * 5]);   /* a lighter copy reads as the painted one (track_shade.h) */
        const FshEntry *const t = slot < TRACK_TEXTURE_SLOTS && mouth_art->slots[slot][0].present ? &mouth_art->slots[slot][0].bitmap : NULL;
        for (size_t i = 0; t != NULL && t->payload != NULL && i < (size_t)t->width * (size_t)t->height; i++, n++) {
            const uint8_t *const c = mouth_art->palette + 3 * (size_t)t->payload[i];
            sum += 0.30 * c[0] + 0.59 * c[1] + 0.11 * c[2];
        }
    }
    return n > 0 ? (float)(sum / (double)n) : 0.0f;
}

float mouth_ratio(void *user, uint32_t tunnel_node, uint32_t outside_node)
{
    (void)user;
    const float in = node_road_lum(tunnel_node), out = node_road_lum(outside_node);
    return in > 0.0f && out > 0.0f ? in / out : 1.0f;
}
