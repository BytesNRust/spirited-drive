/* port: the Multiplayer screen's picture (net_tiles.h): the tiles over the configuration screens' clean background, each a picture cut
 * from the CD at run time in a slot with a drop shadow, framed (yellow when lit) with a dark band for its words. */
#ifndef TNFS_NET_TILE_ART_H
#define TNFS_NET_TILE_ART_H

#include "game/frontend/net_tiles.h"
#include "game/frontend/ui_kit_metrics.h"

#include <stdint.h>

enum { NET_ART_W = 640, NET_ART_H = 480, NET_ART_SHADOW = UI_TILE_SHADOW, NET_ART_FRAME = UI_TILE_FRAME, NET_ART_BAND = 36 };

/* a CD picture of indices into its own palette; its top left is cut to the tile (NULL pixels: none) */
typedef struct NetTilePicture {
    const uint8_t *pixels;
    int w, h;
    const uint8_t *palette;
} NetTilePicture;

/* `ground` (NET_ART_W x NET_ART_H indices of `palette`) with the tiles on it into `out`. `chosen` NET_TILE_COUNT: all three, `focus`
 * lit; else only that tile, lit, in the first slot. */
void net_tile_art(const uint8_t *ground, const uint8_t palette[768], const NetTilePicture pictures[NET_TILES], NetTile focus,
                  NetTile chosen, uint8_t *out);

/* a game shape's pixels (an 8-bit FSH bitmap: 16 bytes of header, width at +4, height at +6) moved from palette `from` to `to`, each to
 * the nearest colour; 255, the see-through one, stays. Any other kind of shape is left. */
void net_art_remap(uint8_t *shape, const uint8_t from[768], const uint8_t to[768]);

#endif
