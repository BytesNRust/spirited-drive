/* port: the encrypted games' links, host and guest (no sockets, no clock of its own, no random source of its own: the caller gives the time and the bytes).
 * A datagram of a protected game is `marker, version, type, 0` and what net_seal.h makes of the rest. The host keeps the links of its guests by their address
 * and answers a first message only when it has proven the invite key, with no more bytes than it came in; a new link takes the old one's place only once its
 * first datagram has been read. */
#ifndef TNFS_NET_SEAL_PEERS_H
#define TNFS_NET_SEAL_PEERS_H

#include "game/net/net_seal.h"

enum {
    NET_SEAL_MARKER = 0xd7,   /* no message word of the original's protocol starts with it (they start with 0xea) */
    NET_SEAL_VERSION = 1,
    NET_SEAL_HELLO = 1,
    NET_SEAL_ANSWER = 2,
    NET_SEAL_DATA = 3,
    NET_SEAL_ADDRESS = 6,           /* the driver's addresses: net_udp.h's NET_UDP_ADDRESS */
    NET_SEAL_PEERS = 16,            /* the links of a host, those not yet proven included */
    NET_SEAL_HELLO_SIZE = NET_SEAL_HEAD + NET_SEAL_HELLO_MIN,
    NET_SEAL_PENDING_MS = 10000,    /* a link not yet used is forgotten after it */
    NET_SEAL_HELLO_GAP_MS = 500,    /* a first message from one address, at most this often */
    NET_SEAL_HELLO_WINDOW_MS = 1000,
    NET_SEAL_HELLO_MOST = 16        /* first messages taken in a window, from every address */
};

/* The random bytes (net_random_fill's shape): 1 when it gave them. */
typedef int (*NetSealRandom)(uint8_t *out, size_t n);

typedef struct {
    int used;
    uint8_t address[NET_SEAL_ADDRESS];
    int has_live, has_pending;
    NetSealLink live, pending;
    uint32_t pending_at, hello_at;
    uint32_t use;   /* the table's tick at the last first message, datagram taken or datagram sent */
} NetSealPeer;

typedef struct {
    uint8_t psk[NET_SEAL_KEY];
    NetSealRandom random;
    NetSealPeer peers[NET_SEAL_PEERS];
    uint32_t window_at, tick;
    int window_count;
} NetSealPeers;

void net_seal_peers_start(NetSealPeers *p, const uint8_t invite[10], NetSealRandom random);
void net_seal_peers_wipe(NetSealPeers *p);
/* A first message (the whole datagram) from `address` at `now` (ms): 1 and the answer (NET_SEAL_HELLO_SIZE bytes) when the key is proven and a place is free;
 * 0 and nothing to send otherwise, whatever the reason. */
int net_seal_peers_hello(NetSealPeers *p, uint32_t now, const uint8_t address[NET_SEAL_ADDRESS], const uint8_t *datagram, size_t n, uint8_t *reply, size_t *reply_n);
/* A data datagram from `address`: its plain text length (to `text`, n - NET_SEAL_OVERHEAD at most) or -1. */
int net_seal_peers_open(NetSealPeers *p, const uint8_t address[NET_SEAL_ADDRESS], const uint8_t *datagram, size_t n, uint8_t *text);
/* A data datagram to `address`: its size, 0 when there is no link with it (nothing is ever sent in the clear). out has n + NET_SEAL_OVERHEAD. */
size_t net_seal_peers_seal(NetSealPeers *p, const uint8_t address[NET_SEAL_ADDRESS], const uint8_t *text, size_t n, uint8_t *out);
void net_seal_peers_forget(NetSealPeers *p, const uint8_t address[NET_SEAL_ADDRESS]);

/* The guest: one link, with the host of the invite. */
typedef struct {
    uint8_t psk[NET_SEAL_KEY];
    NetSealRandom random;
    NetSealHs hs;
    int asking;   /* a first message is out and its answer is waited for */
    int linked;
    NetSealLink link;
} NetSealGuest;

void net_seal_guest_start(NetSealGuest *g, const uint8_t invite[10], NetSealRandom random);
void net_seal_guest_wipe(NetSealGuest *g);
/* The first message (NET_SEAL_HELLO_SIZE bytes), again for each retry; 0 when there is no random source. */
size_t net_seal_guest_hello(NetSealGuest *g, uint8_t *out);
/* The host's answer: 1 when it is the answer to the last first message and the link is open. */
int net_seal_guest_answer(NetSealGuest *g, const uint8_t *datagram, size_t n);
size_t net_seal_guest_seal(NetSealGuest *g, const uint8_t *text, size_t n, uint8_t *out);
int net_seal_guest_open(NetSealGuest *g, const uint8_t *datagram, size_t n, uint8_t *text);

#endif
