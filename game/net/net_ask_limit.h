/* port: how many player records the game server hands out, per machine and in
 * all (not an exe function). A listing asks one for each player every couple of
 * seconds; the rest of an excess goes unanswered, and the asker sends it again. */
#ifndef TNFS_NET_ASK_LIMIT_H
#define TNFS_NET_ASK_LIMIT_H

#include <stdint.h>

enum {
    NET_ASK_PEERS = 32,           /* machines remembered; the longest silent one makes room */
    NET_ASK_BURST = 64,           /* a machine's answers at once, and a second */
    NET_ASK_PER_SECOND = 32,
    NET_ASK_ALL_BURST = 256,      /* everybody's */
    NET_ASK_ALL_PER_SECOND = 128,
    NET_JOIN_BURST = 4,           /* new seats given at once (a game of eight fills in a moment, a flood does not) */
    NET_JOIN_PER_SECOND = 2       /* and a second: a joiner sends again every 0.1 s for 2 s, so it is let in within half a second */
};

typedef struct {
    uint8_t ip[4];
    int32_t used;
    int32_t left;   /* hundredths of an answer */
    uint32_t at;    /* the clock (100 Hz) of its last ask */
} NetAskBucket;

/* All zeros: nothing asked yet */
typedef struct {
    NetAskBucket peers[NET_ASK_PEERS];
    NetAskBucket all;
} NetAskLimit;

/* A record asked from `address` (its IPv4 first, as the net layer holds it) at
 * `now` on the 100 Hz clock: 1 answer it, 0 not */
int net_ask_allowed(NetAskLimit *l, const uint8_t *address, uint32_t now);

/* A new seat at `now` (100 Hz): 1 give it, 0 not (the join goes unanswered and the joiner's next send tries again). All zeros: full */
int net_join_allowed(NetAskBucket *b, uint32_t now);

#endif
