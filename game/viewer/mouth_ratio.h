/* port (tunnel gradient, file tunnels): the tunnel road texture's luminance over the open road's at a mouth (mouth_ratio.c) */
#ifndef TNFS_VIEWER_MOUTH_RATIO_H
#define TNFS_VIEWER_MOUTH_RATIO_H

#include "formats/tri.h"
#include "race/track_art.h"

#include <stdint.h>

void mouth_ratio_set_tri(const Tri *tri);   /* the TRI whose segments are read (drive_light_load_synth) */
void mouth_ratio_set_art(const TrackArt *art);   /* the track's textures and palette */
/* a TrackNodeLightMouthRatio: node `tunnel_node`'s road over `outside_node`'s, both nodes of the TRI as given (the run's direction); 1 when a node has no texture */
float mouth_ratio(void *user, uint32_t tunnel_node, uint32_t outside_node);

#endif
