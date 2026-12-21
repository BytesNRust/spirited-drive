/* port (wipers): the wiper blades drawn over the 3D view (box in `pixels`), under the 2D layer: each an arm and a blade along it, the scene under them put through a darkening
 * table (the palette's index of each pixel to its near-black), the blade at the fraction wiper_fraction gives for the tick. Pure raster: no game state. */
#ifndef TNFS_WIPER_DRAW_H
#define TNFS_WIPER_DRAW_H

#include "game/race/wiper.h"

#include <stdint.h>

/* The blades of `w` (in the box's pixels, from its left top) at `tick`, over the nose of `w` (painted first, where the map has it: 3D, nose, blades, then the 2D layer). `dark` maps a pixel to the one drawn over it; pixels outside the box are left alone. A blade at the park is drawn too. */
void wiper_draw(uint8_t *pixels, int32_t pitch, const int32_t box[4], const WiperPass *w, uint32_t tick, const uint8_t dark[256]);

/* Where in the sweep the blades are at `tick`: wiper_fraction's, or TNFS_WIPER_FRACTION's (dev). */
float wiper_pose_fraction(uint32_t tick, WiperTiming t);

#endif
