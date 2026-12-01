/* port: the Multiplayer screen (notes/network-setup-ux-2026-11-30.md): three equal picture tiles, Host a race and Join a race side by
 * side, Watch a race under them, and CANCEL at the bottom right. It replaces the CD's Network Setup (00454b78) in every mode. */
#ifndef TNFS_NET_TILES_H
#define TNFS_NET_TILES_H

#include <stdint.h>

typedef enum { NET_TILE_HOST, NET_TILE_JOIN, NET_TILE_WATCH, NET_TILE_CANCEL, NET_TILE_COUNT } NetTile;
enum { NET_TILES = NET_TILE_CANCEL };   /* the tiles with a picture */

/* where a tile or CANCEL stands, and where the pointer goes on it */
typedef struct NetTileRect {
    int16_t x, y, w, h;
} NetTileRect;

NetTileRect net_tile_rect(NetTile tile);

/* the tag in option/netset.qfs of the CANCEL at the bottom right: lit with the focus on it, while no tile's journey (`chosen`, NET_TILE_COUNT none) runs */
const char *net_tiles_cancel_shape(NetTile focus, NetTile chosen);

typedef struct NetTilesOps {
    void (*pointer_move_to)(void *ctx, int32_t x, int32_t y);
    int32_t (*pointer_in_rect)(void *ctx, int32_t x0, int32_t x1, int32_t y0, int32_t y1);
    int32_t (*key)(void *ctx);       /* the menus' key, 0 when none */
    int32_t (*buttons)(void *ctx);   /* the pointer's: 1 left, 2 right */
    void (*draw)(void *ctx, NetTile focus);
    void (*sound)(void *ctx, int32_t sound);
    void (*idle)(void *ctx);
    /* a tile chosen: its journey (it shows its own screens). Not 0: to the race */
    int32_t (*journey)(void *ctx, NetTile tile);
    /* the presses made before now let go: called as the screen opens and after each journey */
    void (*forget)(void *ctx);
    void *ctx;
} NetTilesOps;

enum { NET_TILES_RACE = 0, NET_TILES_LEAVE = 1 };   /* as the screen it replaces answered Game Mode */

/* The screen until a journey goes to the race (NET_TILES_RACE) or CANCEL, Escape or the right button leave it (NET_TILES_LEAVE). It opens
 * on Host. Left / Right pass between Host and Join, Down goes to Watch and from it to CANCEL, Up comes back; Enter, space or a click on a
 * tile choose it, its journey starting once that is let go. A key or a button already down when the screen (or a journey) ends does nothing until let go. No time runs out. */
int32_t net_tiles_menu(const NetTilesOps *ops);

#endif
