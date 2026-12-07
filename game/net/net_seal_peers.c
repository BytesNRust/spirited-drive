/* port: see net_seal_peers.h */
#include "game/net/net_seal_peers.h"

#include "third_party/monocypher/monocypher.h"

#include <string.h>

static void head_of(uint8_t head[NET_SEAL_HEAD], int type)
{
    head[0] = NET_SEAL_MARKER, head[1] = NET_SEAL_VERSION, head[2] = (uint8_t)type, head[3] = 0;
}

static int is_head(const uint8_t *datagram, size_t n, int type)
{
    return n >= NET_SEAL_HEAD && datagram[0] == NET_SEAL_MARKER && datagram[1] == NET_SEAL_VERSION && datagram[2] == type && datagram[3] == 0;
}

void net_seal_peers_start(NetSealPeers *p, const uint8_t invite[10], NetSealRandom random)
{
    memset(p, 0, sizeof *p);
    net_seal_psk(p->psk, invite);
    p->random = random;
}

void net_seal_peers_wipe(NetSealPeers *p) { crypto_wipe(p, sizeof *p); }

static NetSealPeer *find(NetSealPeers *p, const uint8_t address[NET_SEAL_ADDRESS])
{
    for (int i = 0; i < NET_SEAL_PEERS; i++)
        if (p->peers[i].used && memcmp(p->peers[i].address, address, NET_SEAL_ADDRESS) == 0) return &p->peers[i];
    return NULL;
}

static void clear(NetSealPeer *e) { crypto_wipe(e, sizeof *e); }

/* a place for `address`: its own, a free one, one whose link was never used and has waited long enough, else the longest unused: a half-open one first (it holds
 * nothing a player has), then a live one (a guest that left, or came again from another port, must not shut the host for good) */
static NetSealPeer *place_for(NetSealPeers *p, uint32_t now, const uint8_t address[NET_SEAL_ADDRESS])
{
    NetSealPeer *e = find(p, address);
    if (e != NULL) return e;
    NetSealPeer *half = NULL, *old = NULL;
    for (int i = 0; i < NET_SEAL_PEERS; i++) {
        e = &p->peers[i];
        if (e->used && !e->has_live && now - e->pending_at >= NET_SEAL_PENDING_MS) clear(e);   /* expired: half open for too long */
        if (!e->used) return e;
        NetSealPeer **const slot = e->has_live ? &old : &half;
        if (*slot == NULL || (int32_t)(e->use - (*slot)->use) < 0) *slot = e;
    }
    e = half != NULL ? half : old;
    clear(e);
    return e;
}

int net_seal_peers_hello(NetSealPeers *p, uint32_t now, const uint8_t address[NET_SEAL_ADDRESS], const uint8_t *datagram, size_t n, uint8_t *reply, size_t *reply_n)
{
    *reply_n = 0;
    if (!is_head(datagram, n, NET_SEAL_HELLO) || n != NET_SEAL_HELLO_SIZE) return 0;
    /* the limits come before any work: a window of all addresses and a gap for each */
    if (now - p->window_at >= NET_SEAL_HELLO_WINDOW_MS) p->window_at = now, p->window_count = 0;
    if (p->window_count >= NET_SEAL_HELLO_MOST) return 0;
    NetSealPeer *const known = find(p, address);
    if (known != NULL && known->hello_at != 0 && now - known->hello_at < NET_SEAL_HELLO_GAP_MS) return 0;
    uint8_t eph[NET_SEAL_KEY];
    if (p->random == NULL || !p->random(eph, sizeof eph)) return crypto_wipe(eph, sizeof eph), 0;
    NetSealHs hs;
    net_seal_hs_start(&hs, p->psk, datagram, NET_SEAL_HEAD, eph);
    crypto_wipe(eph, sizeof eph);
    size_t payload = 0;
    uint8_t none[1] = {0};
    if (!net_seal_hs_read1(&hs, datagram + NET_SEAL_HEAD, n - NET_SEAL_HEAD, none, &payload) || payload != 0) return 0;   /* the key is not proven: nothing kept, nothing said */
    p->window_count++;   /* only a first message that proves the key takes from the window */
    NetSealPeer *const e = place_for(p, now, address);
    uint8_t answer[NET_SEAL_HELLO_MIN];
    if (net_seal_hs_write2(&hs, none, 0, answer) != sizeof answer) return 0;   /* a weak point: the state is wiped */
    if (!e->used) memset(e, 0, sizeof *e), e->used = 1, memcpy(e->address, address, NET_SEAL_ADDRESS);
    net_seal_hs_split(&hs, 0, &e->pending);   /* the answer's keys wait for the guest's first datagram under them */
    e->has_pending = 1, e->pending_at = now, e->hello_at = now ? now : 1, e->use = ++p->tick;
    head_of(reply, NET_SEAL_ANSWER);
    memcpy(reply + NET_SEAL_HEAD, answer, sizeof answer);
    *reply_n = NET_SEAL_HELLO_SIZE;
    return 1;
}

int net_seal_peers_open(NetSealPeers *p, const uint8_t address[NET_SEAL_ADDRESS], const uint8_t *datagram, size_t n, uint8_t *text)
{
    NetSealPeer *const e = find(p, address);
    if (e == NULL || !is_head(datagram, n, NET_SEAL_DATA) || n < NET_SEAL_OVERHEAD) return -1;
    const int length = (int)(n - NET_SEAL_OVERHEAD);
    if (e->has_live && net_seal_unlock(&e->live, datagram, n, text)) return e->use = ++p->tick, length;
    if (e->has_pending && net_seal_unlock(&e->pending, datagram, n, text)) {   /* its first datagram: the new link takes over */
        e->live = e->pending, e->has_live = 1, e->has_pending = 0;
        crypto_wipe(&e->pending, sizeof e->pending);
        e->use = ++p->tick;
        return length;
    }
    return -1;
}

size_t net_seal_peers_seal(NetSealPeers *p, const uint8_t address[NET_SEAL_ADDRESS], const uint8_t *text, size_t n, uint8_t *out)
{
    NetSealPeer *const e = find(p, address);
    uint8_t head[NET_SEAL_HEAD];
    head_of(head, NET_SEAL_DATA);
    if (e == NULL) return 0;
    e->use = ++p->tick;
    if (e->has_live) return net_seal_lock(&e->live, head, text, n, out);
    return e->has_pending ? net_seal_lock(&e->pending, head, text, n, out) : 0;   /* before the guest's first datagram the answer's own keys */
}

void net_seal_peers_forget(NetSealPeers *p, const uint8_t address[NET_SEAL_ADDRESS])
{
    NetSealPeer *const e = find(p, address);
    if (e != NULL) clear(e);
}

void net_seal_guest_start(NetSealGuest *g, const uint8_t invite[10], NetSealRandom random)
{
    memset(g, 0, sizeof *g);
    net_seal_psk(g->psk, invite);
    g->random = random;
}

void net_seal_guest_wipe(NetSealGuest *g) { crypto_wipe(g, sizeof *g); }

size_t net_seal_guest_hello(NetSealGuest *g, uint8_t *out)
{
    uint8_t eph[NET_SEAL_KEY];
    if (g->random == NULL || !g->random(eph, sizeof eph)) return crypto_wipe(eph, sizeof eph), 0;
    head_of(out, NET_SEAL_HELLO);
    net_seal_hs_start(&g->hs, g->psk, out, NET_SEAL_HEAD, eph);
    crypto_wipe(eph, sizeof eph);
    uint8_t none[1] = {0};
    net_seal_hs_write1(&g->hs, none, 0, out + NET_SEAL_HEAD);
    g->asking = 1;
    return NET_SEAL_HELLO_SIZE;
}

int net_seal_guest_answer(NetSealGuest *g, const uint8_t *datagram, size_t n)
{
    if (!g->asking || !is_head(datagram, n, NET_SEAL_ANSWER) || n != NET_SEAL_HELLO_SIZE) return 0;
    size_t payload = 0;
    uint8_t none[1] = {0};
    /* read on a copy: a forged answer changes nothing, the wait and its keys stay for the real one */
    NetSealHs tried = g->hs;
    if (!net_seal_hs_read2(&tried, datagram + NET_SEAL_HEAD, n - NET_SEAL_HEAD, none, &payload) || payload != 0) {
        crypto_wipe(&tried, sizeof tried);
        return 0;
    }
    g->asking = 0;
    crypto_wipe(&g->hs, sizeof g->hs);
    net_seal_hs_split(&tried, 1, &g->link);
    crypto_wipe(&tried, sizeof tried);
    g->linked = 1;
    return 1;
}

size_t net_seal_guest_seal(NetSealGuest *g, const uint8_t *text, size_t n, uint8_t *out)
{
    uint8_t head[NET_SEAL_HEAD];
    head_of(head, NET_SEAL_DATA);
    return g->linked ? net_seal_lock(&g->link, head, text, n, out) : 0;
}

int net_seal_guest_open(NetSealGuest *g, const uint8_t *datagram, size_t n, uint8_t *text)
{
    if (!g->linked || !is_head(datagram, n, NET_SEAL_DATA) || n < NET_SEAL_OVERHEAD) return -1;
    return net_seal_unlock(&g->link, datagram, n, text) ? (int)(n - NET_SEAL_OVERHEAD) : -1;
}
