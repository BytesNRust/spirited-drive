/* port: the game server's answer budget (net_ask_limit.h) */
#include "game/net/net_ask_limit.h"

#include <stddef.h>
#include <string.h>

enum { ONE = 100 };   /* an answer in hundredths: a tick of the 100 Hz clock then gives `per_second` of them */

/* The bucket as it stands at `now`: full the first time, then what the ticks since the last ask gave back */
static void refill(NetAskBucket *b, uint32_t now, int32_t burst, int32_t per_second)
{
    const uint32_t passed = now - b->at;
    const int32_t full = burst * ONE;
    b->at = now;
    if (!b->used || passed >= (uint32_t)(full / per_second + 1)) {
        b->used = 1;
        b->left = full;
        return;
    }
    const int32_t left = b->left + (int32_t)passed * per_second;
    b->left = left < full ? left : full;
}

/* The machine's bucket; a new one takes a free place, else the longest silent one's */
static NetAskBucket *bucket_of(NetAskLimit *l, const uint8_t *address, uint32_t now)
{
    NetAskBucket *spare = &l->peers[0];
    for (int i = 0; i < NET_ASK_PEERS; i++) {
        NetAskBucket *const b = &l->peers[i];
        if (b->used && memcmp(b->ip, address, sizeof b->ip) == 0) return b;
        if (spare->used && (!b->used || now - b->at > now - spare->at)) spare = b;
    }
    spare->used = 0;
    memcpy(spare->ip, address, sizeof spare->ip);
    return spare;
}

int net_ask_allowed(NetAskLimit *l, const uint8_t *address, uint32_t now)
{
    NetAskBucket *const peer = bucket_of(l, address, now);
    refill(peer, now, NET_ASK_BURST, NET_ASK_PER_SECOND);
    refill(&l->all, now, NET_ASK_ALL_BURST, NET_ASK_ALL_PER_SECOND);
    if (peer->left < ONE || l->all.left < ONE) return 0;   /* a machine over its own takes nothing of everybody's */
    peer->left -= ONE;
    l->all.left -= ONE;
    return 1;
}

int net_join_allowed(NetAskBucket *b, uint32_t now)
{
    refill(b, now, NET_JOIN_BURST, NET_JOIN_PER_SECOND);
    if (b->left < ONE) return 0;
    b->left -= ONE;
    return 1;
}
