/* port (dep115): CONNECT on the Join a race and Watch a race screens (join_connect.h) */
#include "game/frontend/join_connect.h"

#include "game/net/net_protocol.h"

#include <string.h>

enum { ASK_TIMEOUT = 20 };   /* each read of the list, as the games box's */

/* the race of the list entry `e` into *pick, as the games box copies it (net_host.c) */
static void pick_of(const uint8_t *e, NetPick *pick)
{
    memcpy(pick->address, e + RACE_NET_GAME_ADDRESS, NET_PICK_ADDRESS);
    int n = 0;
    for (; n + 1 < NET_PICK_NAME && n < RACE_NET_GAME_TEXT - 1 && e[n] != 0; n++) pick->name[n] = (char)e[n];
    pick->name[n] = '\0';
}

/* the host's entry in the list, or NULL */
static const uint8_t *host_entry(const RaceNetGames *g, const char *line, const JoinConnectOps *o)
{
    if (g == NULL || g->list == NULL) return NULL;
    for (int i = 0; i < g->count && i < RACE_NET_GAMES_MOST; i++) {
        const uint8_t *const e = g->list + i * RACE_NET_GAME_SIZE;
        if (o->is_host(line, e + RACE_NET_GAME_ADDRESS)) return e;
    }
    return NULL;
}

JoinConnect join_connect(const char *line, int protocol, const JoinConnectOps *o, NetPick *pick)
{
    o->ask(o->ctx, line);
    const uint32_t start = o->now(o->ctx);
    for (;;) {
        if (o->cancelled(o->ctx)) return JOIN_CONNECT_CANCELLED;
        const uint8_t *const e = host_entry(o->games(o->ctx, ASK_TIMEOUT), line, o);
        if (e != NULL) {
            if (!net_protocol_matches(e + NET_PROTOCOL_IN_GAME, protocol)) return JOIN_CONNECT_OTHER_VERSION;
            pick_of(e, pick);
            return JOIN_CONNECT_FOUND;
        }
        if (o->now(o->ctx) - start >= JOIN_CONNECT_WAIT) return JOIN_CONNECT_NO_ANSWER;
    }
}
