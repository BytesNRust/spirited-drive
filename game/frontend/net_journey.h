/* port: what each tile of the Multiplayer screen does (net_tiles.h; notes/network-setup-ux-2026-11-30.md): Host opens the race; Join and
 * Watch show the games box, look who is in the picked race and join it, as a racer or only watching. */
#ifndef TNFS_NET_JOURNEY_H
#define TNFS_NET_JOURNEY_H

#include "game/frontend/net_tiles.h"

#include <stdint.h>

enum { NET_PICK_ADDRESS = 0x14, NET_PICK_NAME = 0x20 };

/* the race picked in the box, copied out of the list (the service may be opened again before it is joined) */
typedef struct NetPick {
    uint8_t address[NET_PICK_ADDRESS];
    char name[NET_PICK_NAME];   /* the host player's, ended */
} NetPick;

typedef enum { NET_ENTRY_GO, NET_ENTRY_ASK_TO_WATCH, NET_ENTRY_NO_ROOM } NetEntry;

/* May one enter a race with `racers` racing and `viewers` watching? The host takes 8 and 4 (race_net_join_request); past them it would
 * seat a ninth racer as a viewer, and a fifth viewer as a racer, without saying so: ask first. Nothing known (0, 0): go. */
NetEntry net_entry(int watching, int racers, int viewers);

typedef enum { NET_SAY_NO_ROOM, NET_ASK_FULL } NetSaying;

typedef struct NetJourneyOps {
    int (*host)(void *ctx);                                    /* the race opened, its banners shown: not 0 open */
    int (*pick)(void *ctx, int watching, NetPick *pick);       /* the games box: not 0 a race picked */
    void (*players)(void *ctx, const NetPick *pick, int *racers, int *viewers);
    void (*banner)(void *ctx, NetSaying saying);
    int (*ask)(void *ctx, NetSaying saying);                   /* the Yes / No box: not 0 yes */
    int (*join)(void *ctx, const NetPick *pick, int watching); /* joined, its banners shown: not 0 in */
    void *ctx;
} NetJourneyOps;

/* The journey of a tile (not NET_TILE_CANCEL). Not 0: to the race (Control Central); 0: back to the tiles (the box was left, the race
 * could not be opened or did not answer). No to watching a full race, or no room, shows the box again. */
int net_journey_run(NetTile tile, const NetJourneyOps *ops);

#endif
