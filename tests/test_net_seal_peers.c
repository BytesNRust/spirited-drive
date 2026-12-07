/* The encrypted games' links (game/net/net_seal_peers.c): a guest and a host link and talk both ways; a wrong key, a clear datagram, a damaged or replayed first
 * message get no answer; the answer is never longer than the first message; the limits (a gap per address, a window for all, 16 places, expiry); a repeated first
 * message does not cut a live link; new keys take over with the first datagram under them; no random source, no game; nothing is sealed without a link. */
#include "game/net/net_seal_peers.h"

#include "tests/test.h"

#include <stdint.h>
#include <string.h>

static uint8_t g_seed = 1;
static int g_fail_random;

static int fake_random(uint8_t *out, size_t n)
{
    if (g_fail_random) return 0;
    for (size_t i = 0; i < n; i++) out[i] = (uint8_t)(g_seed * 37 + i * 11 + 5);
    g_seed++;
    return 1;
}

static const uint8_t INVITE[10] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 10};
static const uint8_t OTHER[10] = {1, 2, 3, 4, 5, 6, 7, 8, 9, 11};
static uint8_t addr(int i, uint8_t a[NET_SEAL_ADDRESS])
{
    a[0] = 10, a[1] = 0, a[2] = 0, a[3] = (uint8_t)i, a[4] = 0x3a, a[5] = 0x98;
    return a[3];
}

/* a guest and a host linked by one exchange; the host has the guest's first datagram when `first` */
static int link_up(NetSealPeers *h, NetSealGuest *g, uint32_t now, const uint8_t a[NET_SEAL_ADDRESS])
{
    uint8_t hello[NET_SEAL_HELLO_SIZE], reply[NET_SEAL_HELLO_SIZE];
    size_t rn = 0;
    if (net_seal_guest_hello(g, hello) != NET_SEAL_HELLO_SIZE) return 0;
    if (!net_seal_peers_hello(h, now, a, hello, sizeof hello, reply, &rn) || rn != NET_SEAL_HELLO_SIZE) return 0;
    return net_seal_guest_answer(g, reply, rn);
}

static void test_a_guest_and_a_host_talk_both_ways(void)
{
    NetSealPeers h; NetSealGuest g; uint8_t a[NET_SEAL_ADDRESS], out[100], back[100];
    addr(1, a);
    net_seal_peers_start(&h, INVITE, fake_random);
    net_seal_guest_start(&g, INVITE, fake_random);
    CHECK(link_up(&h, &g, 1000, a));
    const uint8_t text[] = "hello host";
    size_t n = net_seal_guest_seal(&g, text, sizeof text, out);
    CHECK_EQ_INT((int)n, (int)(sizeof text + NET_SEAL_OVERHEAD));
    CHECK_EQ_INT(net_seal_peers_open(&h, a, out, n, back), (int)sizeof text);
    CHECK_MEM(back, text, sizeof text);
    const uint8_t text2[] = "hello guest";
    n = net_seal_peers_seal(&h, a, text2, sizeof text2, out);
    CHECK_EQ_INT((int)n, (int)(sizeof text2 + NET_SEAL_OVERHEAD));
    CHECK_EQ_INT(net_seal_guest_open(&g, out, n, back), (int)sizeof text2);
    CHECK_MEM(back, text2, sizeof text2);
    /* the datagram carries the marker, not a message word of the protocol */
    CHECK(out[0] == NET_SEAL_MARKER && out[0] != 0xea);
}

static void test_a_wrong_key_and_clear_datagrams_get_nothing(void)
{
    NetSealPeers h; NetSealGuest g; uint8_t a[NET_SEAL_ADDRESS], hello[NET_SEAL_HELLO_SIZE], reply[200];
    size_t rn = 99;
    addr(2, a);
    net_seal_peers_start(&h, INVITE, fake_random);
    net_seal_guest_start(&g, OTHER, fake_random);
    CHECK(net_seal_guest_hello(&g, hello) == NET_SEAL_HELLO_SIZE);
    CHECK(!net_seal_peers_hello(&h, 1000, a, hello, sizeof hello, reply, &rn));
    CHECK_EQ_INT((int)rn, 0);
    /* a clear protocol datagram, a short one, a long one, the right head with noise */
    uint8_t clear[40] = {0xea, 0x64, 0x61, 0x74};
    CHECK(!net_seal_peers_hello(&h, 2000, a, clear, sizeof clear, reply, &rn));
    CHECK(!net_seal_peers_hello(&h, 3000, a, hello, 10, reply, &rn));
    uint8_t big[1400];
    memset(big, 7, sizeof big), memcpy(big, hello, 4);
    CHECK(!net_seal_peers_hello(&h, 4000, a, big, sizeof big, reply, &rn));
    uint8_t text[8];
    CHECK_EQ_INT(net_seal_peers_open(&h, a, clear, sizeof clear, text), -1);
    CHECK_EQ_INT((int)net_seal_peers_seal(&h, a, text, sizeof text, reply), 0);   /* nothing is sealed, nor sent, without a link */
    /* every flipped byte of a right first message is refused */
    NetSealGuest ok;
    net_seal_guest_start(&ok, INVITE, fake_random);
    CHECK(net_seal_guest_hello(&ok, hello) == NET_SEAL_HELLO_SIZE);
    for (size_t i = 0; i < sizeof hello; i++) {
        uint8_t bad[NET_SEAL_HELLO_SIZE];
        memcpy(bad, hello, sizeof bad), bad[i] ^= 0x40;
        CHECK(!net_seal_peers_hello(&h, 10000 + (uint32_t)i * 1000, a, bad, sizeof bad, reply, &rn));
    }
}

static void test_the_answer_is_never_longer_than_the_first_message(void)
{
    NetSealPeers h; NetSealGuest g; uint8_t a[NET_SEAL_ADDRESS], hello[NET_SEAL_HELLO_SIZE], reply[NET_SEAL_HELLO_SIZE];
    size_t rn = 0;
    addr(3, a);
    net_seal_peers_start(&h, INVITE, fake_random);
    net_seal_guest_start(&g, INVITE, fake_random);
    net_seal_guest_hello(&g, hello);
    CHECK(net_seal_peers_hello(&h, 1000, a, hello, sizeof hello, reply, &rn));
    CHECK(rn <= sizeof hello);
}

static void test_a_replayed_first_message_does_not_cut_a_live_link(void)
{
    NetSealPeers h; NetSealGuest g; uint8_t a[NET_SEAL_ADDRESS], hello[NET_SEAL_HELLO_SIZE], reply[NET_SEAL_HELLO_SIZE], out[64], text[16];
    size_t rn = 0;
    addr(4, a);
    net_seal_peers_start(&h, INVITE, fake_random);
    net_seal_guest_start(&g, INVITE, fake_random);
    net_seal_guest_hello(&g, hello);
    CHECK(net_seal_peers_hello(&h, 1000, a, hello, sizeof hello, reply, &rn));
    CHECK(net_seal_guest_answer(&g, reply, rn));
    const uint8_t t[] = "one";
    size_t n = net_seal_guest_seal(&g, t, sizeof t, out);
    CHECK_EQ_INT(net_seal_peers_open(&h, a, out, n, text), (int)sizeof t);   /* the first datagram: the link is live */
    /* an attacker replays the first message, then later, once the gap has passed, again */
    CHECK(!net_seal_peers_hello(&h, 1100, a, hello, sizeof hello, reply, &rn));   /* too soon */
    net_seal_peers_hello(&h, 5000, a, hello, sizeof hello, reply, &rn);           /* a new pending link, answered to nobody */
    const uint8_t t2[] = "two";
    n = net_seal_guest_seal(&g, t2, sizeof t2, out);
    CHECK_EQ_INT(net_seal_peers_open(&h, a, out, n, text), (int)sizeof t2);   /* the live link still works */
    CHECK_MEM(text, t2, sizeof t2);
    /* the replayed datagram itself is refused */
    CHECK_EQ_INT(net_seal_peers_open(&h, a, out, n, text), -1);
}

static void test_a_new_exchange_takes_over_with_its_first_datagram(void)
{
    NetSealPeers h; NetSealGuest g1, g2; uint8_t a[NET_SEAL_ADDRESS], out[64], text[16];
    addr(5, a);
    net_seal_peers_start(&h, INVITE, fake_random);
    net_seal_guest_start(&g1, INVITE, fake_random);
    net_seal_guest_start(&g2, INVITE, fake_random);
    CHECK(link_up(&h, &g1, 1000, a));
    const uint8_t t[] = "g1";
    size_t n = net_seal_guest_seal(&g1, t, sizeof t, out);
    CHECK_EQ_INT(net_seal_peers_open(&h, a, out, n, text), (int)sizeof t);
    CHECK(link_up(&h, &g2, 3000, a));   /* the guest restarted: a new exchange from the same address */
    n = net_seal_guest_seal(&g1, t, sizeof t, out);
    CHECK_EQ_INT(net_seal_peers_open(&h, a, out, n, text), (int)sizeof t);   /* the old one is still read until the new one speaks */
    const uint8_t t2[] = "g2";
    n = net_seal_guest_seal(&g2, t2, sizeof t2, out);
    CHECK_EQ_INT(net_seal_peers_open(&h, a, out, n, text), (int)sizeof t2);
    n = net_seal_guest_seal(&g1, t, sizeof t, out);
    CHECK_EQ_INT(net_seal_peers_open(&h, a, out, n, text), -1);   /* and then it is the only one */
}

static void test_the_limits(void)
{
    NetSealPeers h; uint8_t hello[NET_SEAL_HELLO_SIZE], reply[NET_SEAL_HELLO_SIZE], a[NET_SEAL_ADDRESS];
    size_t rn = 0;
    net_seal_peers_start(&h, INVITE, fake_random);
    NetSealGuest g;
    /* one address: a gap between first messages */
    addr(6, a);
    net_seal_guest_start(&g, INVITE, fake_random);
    net_seal_guest_hello(&g, hello);
    CHECK(net_seal_peers_hello(&h, 1000, a, hello, sizeof hello, reply, &rn));
    net_seal_guest_hello(&g, hello);
    CHECK(!net_seal_peers_hello(&h, 1000 + NET_SEAL_HELLO_GAP_MS - 1, a, hello, sizeof hello, reply, &rn));
    net_seal_guest_hello(&g, hello);
    CHECK(net_seal_peers_hello(&h, 1000 + NET_SEAL_HELLO_GAP_MS, a, hello, sizeof hello, reply, &rn));
    /* many addresses: a window; the table has 16 places and every one is taken, then they expire */
    NetSealPeers t;
    net_seal_peers_start(&t, INVITE, fake_random);
    int answered = 0;
    for (int i = 0; i < 40; i++) {
        addr(i + 20, a);
        net_seal_guest_hello(&g, hello);
        answered += net_seal_peers_hello(&t, 50000, a, hello, sizeof hello, reply, &rn);
    }
    CHECK_EQ_INT(answered, NET_SEAL_PEERS);   /* the window (16) and the places (16) agree */
    addr(90, a);
    net_seal_guest_hello(&g, hello);
    CHECK(net_seal_peers_hello(&t, 50000 + NET_SEAL_PENDING_MS + 2000, a, hello, sizeof hello, reply, &rn));   /* the half-open ones expired */
}

static void test_a_live_link_is_not_evicted_by_half_open_ones(void)
{
    NetSealPeers h; NetSealGuest g; uint8_t a[NET_SEAL_ADDRESS], out[64], text[16], hello[NET_SEAL_HELLO_SIZE], reply[NET_SEAL_HELLO_SIZE];
    size_t rn = 0;
    net_seal_peers_start(&h, INVITE, fake_random);
    net_seal_guest_start(&g, INVITE, fake_random);
    addr(1, a);
    CHECK(link_up(&h, &g, 1000, a));
    const uint8_t t[] = "x";
    size_t n = net_seal_guest_seal(&g, t, sizeof t, out);
    CHECK_EQ_INT(net_seal_peers_open(&h, a, out, n, text), (int)sizeof t);
    NetSealGuest f;
    net_seal_guest_start(&f, INVITE, fake_random);
    for (int i = 0; i < 100; i++) {
        uint8_t b[NET_SEAL_ADDRESS];
        addr(100 + i, b);
        net_seal_guest_hello(&f, hello);
        net_seal_peers_hello(&h, 20000 + (uint32_t)i * 2000, b, hello, sizeof hello, reply, &rn);
    }
    n = net_seal_guest_seal(&g, t, sizeof t, out);
    CHECK_EQ_INT(net_seal_peers_open(&h, a, out, n, text), (int)sizeof t);
    net_seal_peers_forget(&h, a);
    CHECK_EQ_INT(net_seal_peers_open(&h, a, out, n, text), -1);
    CHECK_EQ_INT((int)net_seal_peers_seal(&h, a, t, sizeof t, out), 0);
}

/* guests that came and went (or came from a new port) must not shut the host: when the table is full the place of the longest unused one is given */
static void test_a_full_table_gives_way(void)
{
    NetSealPeers h; uint8_t a[NET_SEAL_ADDRESS], out[64], text[16], hello[NET_SEAL_HELLO_SIZE], reply[NET_SEAL_HELLO_SIZE];
    NetSealGuest g[NET_SEAL_PEERS];
    const uint8_t t[] = "x";
    size_t rn = 0;
    net_seal_peers_start(&h, INVITE, fake_random);
    for (int i = 0; i < NET_SEAL_PEERS; i++) {   /* sixteen guests, each linked and heard from, a window apart */
        net_seal_guest_start(&g[i], INVITE, fake_random);
        addr(i + 1, a);
        CHECK(link_up(&h, &g[i], 1000 + (uint32_t)i * 2000, a));
        const size_t n = net_seal_guest_seal(&g[i], t, sizeof t, out);
        CHECK_EQ_INT(net_seal_peers_open(&h, a, out, n, text), (int)sizeof t);
    }
    size_t n = net_seal_guest_seal(&g[0], t, sizeof t, out);   /* the first one speaks again: it is the latest used */
    addr(1, a);
    CHECK_EQ_INT(net_seal_peers_open(&h, a, out, n, text), (int)sizeof t);
    NetSealGuest fresh;
    net_seal_guest_start(&fresh, INVITE, fake_random);
    addr(77, a);
    CHECK(link_up(&h, &fresh, 100000, a));   /* a seventeenth is answered */
    n = net_seal_guest_seal(&fresh, t, sizeof t, out);
    CHECK_EQ_INT(net_seal_peers_open(&h, a, out, n, text), (int)sizeof t);
    n = net_seal_guest_seal(&g[0], t, sizeof t, out);
    addr(1, a);
    CHECK_EQ_INT(net_seal_peers_open(&h, a, out, n, text), (int)sizeof t);   /* the one used last is still there */
    n = net_seal_guest_seal(&g[1], t, sizeof t, out);
    addr(2, a);
    CHECK_EQ_INT(net_seal_peers_open(&h, a, out, n, text), -1);   /* the longest unused was given up */
    (void)hello, (void)reply, (void)rn;
}

/* first messages that do not prove the key use no place in the window: a flood of them does not keep a real guest out */
static void test_a_flood_of_wrong_first_messages_keeps_nobody_out(void)
{
    NetSealPeers h; NetSealGuest bad, good; uint8_t a[NET_SEAL_ADDRESS], hello[NET_SEAL_HELLO_SIZE], reply[NET_SEAL_HELLO_SIZE];
    size_t rn = 0;
    net_seal_peers_start(&h, INVITE, fake_random);
    net_seal_guest_start(&bad, OTHER, fake_random);
    for (int i = 0; i < 200; i++) {
        addr(i % 100 + 100, a);
        net_seal_guest_hello(&bad, hello);
        CHECK(!net_seal_peers_hello(&h, 5000, a, hello, sizeof hello, reply, &rn));
    }
    net_seal_guest_start(&good, INVITE, fake_random);
    addr(5, a);
    CHECK(link_up(&h, &good, 5000, a));
}

static void test_no_random_source_no_protected_game(void)
{
    NetSealPeers h; NetSealGuest g, ok; uint8_t a[NET_SEAL_ADDRESS], hello[NET_SEAL_HELLO_SIZE], reply[NET_SEAL_HELLO_SIZE];
    size_t rn = 0;
    addr(7, a);
    net_seal_peers_start(&h, INVITE, fake_random);
    net_seal_guest_start(&ok, INVITE, fake_random);
    net_seal_guest_hello(&ok, hello);
    g_fail_random = 1;
    CHECK(!net_seal_peers_hello(&h, 1000, a, hello, sizeof hello, reply, &rn));
    net_seal_guest_start(&g, INVITE, fake_random);
    CHECK_EQ_INT((int)net_seal_guest_hello(&g, hello), 0);
    g_fail_random = 0;
    NetSealPeers none;
    net_seal_peers_start(&none, INVITE, NULL);
    CHECK(!net_seal_peers_hello(&none, 1000, a, hello, sizeof hello, reply, &rn));
}

/* a wrong answer does not end the wait; a guest without a link seals and opens nothing */
static void test_a_wrong_answer_and_a_guest_without_a_link(void)
{
    NetSealPeers h; NetSealGuest g; uint8_t a[NET_SEAL_ADDRESS], hello[NET_SEAL_HELLO_SIZE], reply[NET_SEAL_HELLO_SIZE], out[64], text[16];
    size_t rn = 0;
    addr(8, a);
    net_seal_peers_start(&h, INVITE, fake_random);
    net_seal_guest_start(&g, INVITE, fake_random);
    CHECK(!net_seal_guest_answer(&g, reply, sizeof reply));   /* no first message went out */
    CHECK_EQ_INT((int)net_seal_guest_seal(&g, text, 4, out), 0);
    net_seal_guest_hello(&g, hello);
    CHECK(net_seal_peers_hello(&h, 1000, a, hello, sizeof hello, reply, &rn));
    CHECK_EQ_INT(net_seal_guest_open(&g, out, 40, text), -1);
    reply[20] ^= 1;
    CHECK(!net_seal_guest_answer(&g, reply, rn));   /* a forged answer (from the host's address) */
    CHECK_EQ_INT((int)net_seal_guest_seal(&g, text, 4, out), 0);
    reply[20] ^= 1;
    CHECK(net_seal_guest_answer(&g, reply, rn));    /* changed nothing: the real one still links */
    CHECK(!net_seal_guest_answer(&g, reply, rn));   /* and only once */
    CHECK(net_seal_guest_seal(&g, text, 4, out) > 0);
}

static void test_wipe(void)
{
    NetSealPeers h; NetSealGuest g; uint8_t a[NET_SEAL_ADDRESS], out[64];
    addr(9, a);
    net_seal_peers_start(&h, INVITE, fake_random);
    net_seal_guest_start(&g, INVITE, fake_random);
    CHECK(link_up(&h, &g, 1000, a));
    net_seal_peers_wipe(&h), net_seal_guest_wipe(&g);
    uint8_t zero[sizeof h] = {0};
    CHECK_MEM(&h, zero, sizeof h);
    CHECK_EQ_INT((int)net_seal_guest_seal(&g, out, 4, out), 0);
}

int main(void)
{
    test_a_guest_and_a_host_talk_both_ways();
    test_a_wrong_key_and_clear_datagrams_get_nothing();
    test_the_answer_is_never_longer_than_the_first_message();
    test_a_replayed_first_message_does_not_cut_a_live_link();
    test_a_new_exchange_takes_over_with_its_first_datagram();
    test_the_limits();
    test_a_live_link_is_not_evicted_by_half_open_ones();
    test_a_full_table_gives_way();
    test_a_flood_of_wrong_first_messages_keeps_nobody_out();
    test_no_random_source_no_protected_game();
    test_a_wrong_answer_and_a_guest_without_a_link();
    test_wipe();
    return TEST_REPORT();
}
