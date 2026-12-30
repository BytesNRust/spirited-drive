/* port (the second light engine's art, track_light_file.h TrackLightArt): the tunnels' textures without their painted shade. Each texture with a `texture_gain` gets a lighter copy in a slot of its own
 * (TRACK_TEXTURE_SLOTS and up, TrackArt.shade) and the segments of the tunnels point at the copy; the open road and the `as_painted` stretches keep the original. */
#ifndef TNFS_TRACK_SHADE_H
#define TNFS_TRACK_SHADE_H

#include "race/track_art.h"
#include "race/track_light_file.h"
#include "race/tunnel_lamp_textures.h"

#include <stdint.h>

/* the ten texture slots of segment `segment` (4 nodes each), to read and repoint */
typedef uint8_t *(*TrackShadeSegment)(void *ctx, uint32_t segment);

/* repoints the segments whose first node is in a tunnel (`tunnel`, 1 byte a node) and in no `as_painted` stretch; returns how many textures got a copy. Once an art: a second call does nothing. */
/* The copies use only the palette entries the track's own textures show; `keep` (256 bytes, or NULL) marks entries whose texels stay and that nothing becomes (the night lamps'); `lamps` (lamp_count of them) names the textures with a lamp painted on, whose own colours stay in their copy too. Call it once the race's
 * palette is built: that remaps the textures' texels. */
int track_shade_apply(TrackArt *art, const TrackLightArt *lines, const uint8_t *tunnel, uint32_t nodes, const uint8_t *keep, const TunnelLampTexture *lamps, int lamp_count, TrackShadeSegment segment, void *ctx);

/* the gain under a car at `node`: the mean of the road's two textures beside the centre line (1 where they are the original ones). Cars and dash take the light times this: the light the file holds is the
 * surfaces' own, made darker as the textures were made lighter. */
float track_shade_node_gain(const TrackArt *art, uint32_t node, TrackShadeSegment segment, void *ctx);

/* frees the copies; the segments are left as they are, so only with the track */
/* the slot a copy was made from; any other slot as it is */
int track_shade_source(const TrackArt *art, int slot);
void track_shade_free(TrackArt *art);

#endif
