/* port (dep115): CONNECT on the Join a race and Watch a race screens (not an exe function): the host the player typed is asked, with its
 * invitation key or not, and its race, once the games list has it, is the race picked; no games box is opened. */
#ifndef TNFS_JOIN_CONNECT_H
#define TNFS_JOIN_CONNECT_H

#include "game/frontend/net_journey.h"
#include "game/race/race_net_games.h"

#include <stdint.h>

enum { JOIN_CONNECT_WAIT = 1000 };   /* 100 Hz ticks: 10 s, as long as the games box waits before it says what to check */

typedef enum {
    JOIN_CONNECT_CANCELLED = 0,        /* Escape or Cancel while it waited */
    JOIN_CONNECT_FOUND = 1,            /* *pick is the host's race */
    JOIN_CONNECT_NO_ANSWER = -1,       /* no race from that host in JOIN_CONNECT_WAIT (none open, unreachable, or a key it does not take) */
    JOIN_CONNECT_OTHER_VERSION = -2    /* the host's race speaks another network protocol number */
} JoinConnect;

typedef struct {
    void (*ask)(void *ctx, const char *line);             /* the line is the host asked by every search (link_game_saved_host) */
    RaceNetGames *(*games)(void *ctx, int32_t timeout);   /* the games list, asked again (00442684) */
    uint32_t (*now)(void *ctx);                           /* the 100 Hz clock */
    int (*cancelled)(void *ctx);                          /* not 0: the player gave up (Escape, Cancel); called once per ask */
    int (*is_host)(const char *line, const uint8_t *address);   /* net_address_is */
    void *ctx;
} JoinConnectOps;

/* `line` is canonical, "a.b.c.d:port" or "a.b.c.d:port#KEY" (net_address_parse, net_invite). It is asked once, then the games list is
 * read until the host's race is in it, the player gives up or JOIN_CONNECT_WAIT passes. A race of `protocol` is copied into *pick. */
JoinConnect join_connect(const char *line, int protocol, const JoinConnectOps *o, NetPick *pick);

#endif
