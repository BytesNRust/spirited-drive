/* port (the new light, phase 1 of its plan): the sky layer. A point's light is the sky's, from the made rows (terrain, sun, shadow ray and the light file's retouches). A tunnel is where the sky does not reach: it
 * holds the file's fill light instead, and a mouth is the sky fading in over its gradient's nodes. No lamp is added here. */
#ifndef TNFS_LIGHT_FIELD_SKY_H
#define TNFS_LIGHT_FIELD_SKY_H

#include "game/race/track_node_light.h"

/* how much of the sky reaches the road node `node` (as the track runs): 1 in the open, 0 deep in a tunnel, part of the way on a mouth's gradient nodes */
float light_field_sky_share(const TrackNodeLight *light, uint32_t node);
/* the light of the row point `point` of `node`, 0..1 of full light as it is to be seen: the open sky is taken at the time's own light (track_node_light_time_mean), a tunnel's fill is the same at any hour */
float light_field_sky(const TrackNodeLight *light, uint32_t node, int point);

#endif
