/* port (#417): behind the clear map, a circle mixed 30 % with a dark blue, its edge slightly soft, so the road's lines read over any scenery. */
#ifndef TNFS_GAME_VIEWER_MAP_DISC_H
#define TNFS_GAME_VIEWER_MAP_DISC_H

#include "game/platform/overlay.h"

/* The overlay for the map surface `map` (map_w x map_h, LAYER_KEY where nothing is drawn) placed at (map_x, map_y) of the 640x480 layer's coordinates,
 * enlarged `scale` times in the frame. It leaves the map's own pixels alone. The result and `map` are read until the next call. */
const PlatformOverlay *map_disc_overlay(const uint8_t *map, int map_w, int map_h, int map_x, int map_y, int scale);

#endif
