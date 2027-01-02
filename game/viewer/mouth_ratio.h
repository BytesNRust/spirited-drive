/* port (tunnel gradient, file tunnels): the tunnel road texture's luminance over the open road's at a mouth (mouth_ratio.c) */
#ifndef TNFS_VIEWER_MOUTH_RATIO_H
#define TNFS_VIEWER_MOUTH_RATIO_H

#include "formats/tri.h"
#include "race/track_art.h"
#include "race/track_light_file.h"

#include <stdint.h>

void mouth_ratio_set_tri(const Tri *tri);   /* the TRI whose segments are read (drive_light_load_synth) */
void mouth_ratio_set_art(const TrackArt *art);   /* the track's textures and palette */
/* the light file's art lines (engine 2's), NULL none: a road texture with a `texture_gain` is drawn that much lighter, on the open road only with `open` */
void mouth_ratio_set_lines(const TrackLightArt *lines);
/* a TrackNodeLightMouthRatio: node `tunnel_node`'s road over `outside_node`'s, both nodes of the TRI as given (the run's direction); 1 when a node has no texture */
float mouth_ratio(void *user, uint32_t tunnel_node, uint32_t outside_node);

/* the same for a second node that may be a tunnel's own (past a tunnel's far end) */
float mouth_ratio_between(uint32_t tunnel_node, uint32_t other_node, int other_in_tunnel);

/* port (engine 2): the asphalt's mix where a segment of the track and the next have different road textures: what to draw over a piece of the road near their boundary */
typedef struct {
    const FshEntry *texture;   /* the other segment's, the same strip and variant */
    const FshEntry *asphalt;   /* that texture as it is drawn: 0xff (not drawn) where it or the piece's own has a painted line, so each side's lines stay solid and end at the boundary */
    float weight[2];           /* the share of pixels it takes at the piece's two nodes: half at the boundary, none MOUTH_MIX_NODES away */
    uint32_t edge;             /* the node the two textures meet at */
    float light;               /* times the piece's light, it is seen as bright as the piece's own texture */
} MouthMix;
enum { MOUTH_MIX_NODES = 2 };
/* The mix of the piece from node `from` to node `to` (next to each other) of a road polygon drawn with `drawn`, strip `strip` (0..9 as TriSegment's textures) of the segment of `segment_node`. 0 when there is
 * none: not the road's lanes (strips 0 and 5, and 1 and 6 beside them: a wide road's outer ones), no boundary near, the same texture on both sides or a piece of another segment. */
int mouth_mix(const FshEntry *drawn, int strip, uint32_t segment_node, uint32_t from, uint32_t to, MouthMix *out);
/* The light of a mix's two textures where the boundary's sides are lit alike: times the piece's light, `own` for the piece's texture and `other` for the one over it, the two seen as bright. At the boundary (`weight` a
 * half) the brighter of them is down to the darker, from either side; two nodes away (`weight` 0) the piece's has its own light. `light` is MouthMix's. */
void mouth_mix_gains(float light, float weight, float *own, float *other);

#endif
