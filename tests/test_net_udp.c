#define _POSIX_C_SOURCE 200809L
#define _DARWIN_C_SOURCE   /* INADDR_LOOPBACK beside _POSIX_C_SOURCE */
/* The UDP driver (game/net/net_udp.c) over the loopback: two drivers exchange
 * datagrams, find a game by name, drop queued datagrams; a link's receive
 * takes only its peer's data. */
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>
#include <ws2tcpip.h>   /* socklen_t */
typedef SOCKET Raw;
#define raw_close closesocket
#else
#include <arpa/inet.h>
#include <netinet/in.h>
#include <sys/select.h>
#include <sys/socket.h>
#include <unistd.h>
typedef int Raw;
#define raw_close close
#endif
#include "game/net/net_udp.h"
#include "game/net/net_server.h"
#include "game/sys/port_log.h"

#include "tests/test.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

/* The driver is non-blocking: ask until a datagram is there (1 s at most) */
static int32_t wait_receive(NetUdp *u, uint8_t *address, int32_t *message, uint8_t *data, int32_t size)
{
    const struct timespec pause = { 0, 1000000 };
    for (int i = 0; i < 1000; i++) {
        if (net_udp_query(u) != 0) return net_udp_receive(u, address, message, data, size);
        nanosleep(&pause, NULL);
    }
    return -1;
}

static void test_exchange(NetUdp *a, NetUdp *b)
{
    uint8_t at_a[NET_UDP_ADDRESS], at_b[NET_UDP_ADDRESS], from[NET_UDP_ADDRESS], data[0x200];
    CHECK_EQ_INT(net_udp_self(a, at_a), 1);
    CHECK_EQ_INT(net_udp_self(b, at_b), 1);
    CHECK_EQ_INT(net_udp_equal(at_a, at_a), 1);
    CHECK_EQ_INT(net_udp_equal(at_a, at_b), 0);
    CHECK_EQ_INT(net_udp_query(b), 0);
    int32_t message = 0;
    CHECK_EQ_INT(net_udp_receive(b, from, &message, data, sizeof data), 0);
    CHECK_EQ_INT(message, 0);

    CHECK_EQ_INT(net_udp_send(a, at_b, NET_DATA, (const uint8_t *)"hello", 5), 1);
    memcpy(from, at_b, sizeof from);  /* its own address: anyone's */
    CHECK_EQ_INT(wait_receive(b, from, &message, data, sizeof data), 5);
    CHECK_EQ_INT(message, NET_DATA);
    CHECK_MEM(data, "hello", 5);
    CHECK_EQ_INT(net_udp_equal(from, at_a), 1);

    /* a message alone; data past 0x118 bytes cut; a short buffer takes what fits */
    CHECK_EQ_INT(net_udp_send(a, at_b, NET_ACK, NULL, 0), 1);
    CHECK_EQ_INT(wait_receive(b, from, &message, data, sizeof data), 0);
    CHECK_EQ_INT(message, NET_ACK);
    uint8_t big[0x150];
    for (size_t i = 0; i < sizeof big; i++) big[i] = (uint8_t)i;
    CHECK_EQ_INT(net_udp_send(a, at_b, NET_DATA, big, sizeof big), 1);
    CHECK_EQ_INT(wait_receive(b, from, &message, data, sizeof data), NET_UDP_MOST);
    CHECK_MEM(data, big, NET_UDP_MOST);
    CHECK_EQ_INT(net_udp_send(a, at_b, NET_DATA, big, 0x40), 1);
    CHECK_EQ_INT(wait_receive(b, from, &message, data, 0x10), 0x10);
    CHECK_MEM(data, big, 0x10);
}

/* link: what is queued from that address with that message goes */
static void test_link(NetUdp *a, NetUdp *b)
{
    uint8_t at_a[NET_UDP_ADDRESS], at_b[NET_UDP_ADDRESS], from[NET_UDP_ADDRESS], data[0x20];
    net_udp_self(a, at_a), net_udp_self(b, at_b);
    CHECK_EQ_INT(net_udp_send(a, at_b, NET_DATA, (const uint8_t *)"x", 1), 1);
    CHECK_EQ_INT(net_udp_send(a, at_b, NET_ACK, NULL, 0), 1);
    CHECK_EQ_INT(net_udp_send(a, at_b, NET_DATA, (const uint8_t *)"y", 1), 1);
    const struct timespec pause = { 0, 50000000 };
    nanosleep(&pause, NULL);
    CHECK_EQ_INT(net_udp_query(b), 1);
    CHECK_EQ_INT(net_udp_link(b, at_a, NET_DATA, 1), 1);
    int32_t message = 0;
    CHECK_EQ_INT(net_udp_receive(b, from, &message, data, sizeof data), 0);
    CHECK_EQ_INT(message, NET_ACK);
    CHECK_EQ_INT(net_udp_query(b), 0);
}

/* One socket, two peers: a link's receive (its peer's address) takes that peer's data and anyone's other
 * messages, oldest first; another peer's data waits for its own link */
static void test_peers(NetUdp *a, NetUdp *b, NetUdp *c)
{
    uint8_t at_a[NET_UDP_ADDRESS], at_b[NET_UDP_ADDRESS], at_c[NET_UDP_ADDRESS], from[NET_UDP_ADDRESS], data[0x20];
    net_udp_self(a, at_a), net_udp_self(b, at_b), net_udp_self(c, at_c);
    CHECK_EQ_INT(net_udp_send(a, at_b, NET_DATA, (const uint8_t *)"a", 1), 1);
    CHECK_EQ_INT(net_udp_send(c, at_b, NET_DATA, (const uint8_t *)"c", 1), 1);
    CHECK_EQ_INT(net_udp_send(c, at_b, NET_ACK, NULL, 0), 1);
    const struct timespec pause = { 0, 50000000 };
    nanosleep(&pause, NULL);
    int32_t message = 0;
    memcpy(from, at_c, sizeof from);
    CHECK_EQ_INT(net_udp_receive(b, from, &message, data, sizeof data), 1);
    CHECK_EQ_INT(message, NET_DATA);
    CHECK_MEM(data, "c", 1);
    CHECK_EQ_INT(net_udp_equal(from, at_c), 1);
    memcpy(from, at_c, sizeof from);
    CHECK_EQ_INT(net_udp_receive(b, from, &message, data, sizeof data), 0);
    CHECK_EQ_INT(message, NET_ACK);
    memcpy(from, at_c, sizeof from);
    CHECK_EQ_INT(net_udp_receive(b, from, &message, data, sizeof data), 0);
    CHECK_EQ_INT(message, 0);
    memcpy(from, at_a, sizeof from);
    CHECK_EQ_INT(net_udp_receive(b, from, &message, data, sizeof data), 1);
    CHECK_EQ_INT(message, NET_DATA);
    CHECK_MEM(data, "a", 1);
    CHECK_EQ_INT(net_udp_query(b), 0);
}

/* no peer named (the link's "NullFlush", with no link left open): every held datagram of that message goes */
static void test_link_flush(NetUdp *a, NetUdp *b)
{
    uint8_t at_b[NET_UDP_ADDRESS];
    net_udp_self(b, at_b);
    uint8_t one[1] = { 'x' };
    net_udp_send(a, at_b, NET_DATA, one, 1);
    const struct timespec pause = { 0, 100000000 };
    nanosleep(&pause, NULL);
    CHECK_EQ_INT(net_udp_query(b), 1);
    CHECK_EQ_INT(net_udp_link(b, NULL, NET_DATA, 0), 1);
    CHECK_EQ_INT(net_udp_query(b), 0);
}

/* find: NET_SERVER_ASK with the name to each direct host */
static void test_find(NetUdp *a, NetUdp *b)
{
    uint8_t at_b[NET_UDP_ADDRESS], from[NET_UDP_ADDRESS], data[0x40];
    char host[32];
    net_udp_self(b, at_b);
    snprintf(host, sizeof host, "127.0.0.1:%u", (unsigned)net_udp_port(b));
    CHECK_EQ_INT(net_udp_add_host(a, host), 1);
    CHECK_EQ_INT(net_udp_add_host(a, "not an address"), 0);
    CHECK_EQ_INT(net_udp_find(a, "EAGAME.0123"), 1);
    int32_t message = 0;
    CHECK_EQ_INT(wait_receive(b, from, &message, data, sizeof data), 0x20);
    CHECK_EQ_INT(message, NET_SERVER_ASK);
    CHECK(strcmp((const char *)data, "EAGAME.0123") == 0);
}

static void settle(void)
{
    const struct timespec pause = { 0, 100000000 };
    nanosleep(&pause, NULL);
}

/* what earlier cases left on a driver (a find's broadcast comes back to its sender) */
static void empty(NetUdp *u)
{
    uint8_t from[NET_UDP_ADDRESS], data[0x200];
    int32_t message = 0;
    settle();
    while (net_udp_query(u) != 0) {
        net_udp_self(u, from);
        net_udp_receive(u, from, &message, data, sizeof data);
    }
}

/* the direct hosts, changed while the driver runs (the Join box's saved address): replaced as a list, each once, at most NET_UDP_HOSTS */
static void test_set_hosts(void)
{
    NetUdp *const d = net_udp_open(0), *const e = net_udp_open(0), *const f = net_udp_open(0);
    CHECK(d != NULL && e != NULL && f != NULL);
    if (d == NULL || e == NULL || f == NULL) {
        net_udp_close(d), net_udp_close(e), net_udp_close(f);
        return;
    }
    char he[32], hf[32];
    snprintf(he, sizeof he, "127.0.0.1:%u", (unsigned)net_udp_port(e));
    snprintf(hf, sizeof hf, "127.0.0.1:%u", (unsigned)net_udp_port(f));
    uint8_t from[NET_UDP_ADDRESS], data[0x40];
    int32_t message = 0;
    CHECK_EQ_INT(net_udp_hosts(d), 0);

    const char *const both[] = { he, hf, NULL };
    CHECK_EQ_INT(net_udp_set_hosts(d, both), 2);
    CHECK_EQ_INT(net_udp_find(d, "EAGAME.0123"), 1);
    CHECK_EQ_INT(wait_receive(e, from, &message, data, sizeof data), 0x20);
    CHECK_EQ_INT(wait_receive(f, from, &message, data, sizeof data), 0x20);

    CHECK_EQ_INT(net_udp_add_host(d, he), 1);          /* already there: once */
    CHECK_EQ_INT(net_udp_hosts(d), 2);

    empty(e), empty(f);
    const char *const only_f[] = { hf, NULL };
    CHECK_EQ_INT(net_udp_set_hosts(d, only_f), 1);     /* the old one is dropped */
    CHECK_EQ_INT(net_udp_find(d, "EAGAME.0123"), 1);
    CHECK_EQ_INT(wait_receive(f, from, &message, data, sizeof data), 0x20);
    settle();
    CHECK_EQ_INT(net_udp_query(e), 0);                 /* and is not asked */

    const char *const with_bad[] = { "example.com:1", he, "1.2.3", NULL };   /* a bad one is skipped, the rest kept */
    CHECK_EQ_INT(net_udp_set_hosts(d, with_bad), 1);
    CHECK_EQ_INT(net_udp_set_hosts(d, NULL), 0);
    CHECK_EQ_INT(net_udp_hosts(d), 0);

    char many[NET_UDP_HOSTS + 2][32];
    const char *list[NET_UDP_HOSTS + 3];
    for (int i = 0; i < NET_UDP_HOSTS + 2; i++) snprintf(many[i], sizeof many[i], "127.0.0.1:%d", 20000 + i), list[i] = many[i];
    list[NET_UDP_HOSTS + 2] = NULL;
    CHECK_EQ_INT(net_udp_set_hosts(d, list), NET_UDP_HOSTS);   /* no room for more */
    CHECK_EQ_INT(net_udp_add_host(d, "127.0.0.1:30000"), 0);
    CHECK_EQ_INT(net_udp_set_hosts(d, only_f), 1);             /* and a new list starts over */
    net_udp_close(d), net_udp_close(e), net_udp_close(f);
}


static struct sockaddr_in loopback(uint16_t port)
{
    struct sockaddr_in in;
    memset(&in, 0, sizeof in);
    in.sin_family = AF_INET;
    in.sin_port = htons(port);
    in.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    return in;
}

static void raw_send(Raw s, uint16_t port, const uint8_t *data, int size)
{
    const struct sockaddr_in to = loopback(port);
    CHECK((int)sendto(s, (const void *)data, size, 0, (const struct sockaddr *)&to, sizeof to) == size);
}

/* datagrams that are not the protocol's: under four bytes they are nothing; past the largest they are cut to it */
static void test_malformed(NetUdp *b, Raw s)
{
    static uint8_t junk[9000];
    for (size_t i = 0; i < sizeof junk; i++) junk[i] = (uint8_t)(i * 7);
    memcpy(junk, "\0\0\0\x07", 4);
    const uint16_t port = net_udp_port(b);
    for (int n = 0; n < 4; n++) raw_send(s, port, junk, n);
    settle();
    CHECK_EQ_INT(net_udp_query(b), 0);
    static const int sizes[] = { 4, 4 + NET_UDP_MOST, 4 + NET_UDP_MOST + 1, (int)sizeof junk };
    for (size_t k = 0; k < sizeof sizes / sizeof sizes[0]; k++) {
        uint8_t from[NET_UDP_ADDRESS], data[NET_UDP_MOST + 16];
        int32_t message = 0;
        raw_send(s, port, junk, sizes[k]);
        net_udp_self(b, from);
        memset(data, 0xAA, sizeof data);
        const int32_t want = sizes[k] - 4 > NET_UDP_MOST ? NET_UDP_MOST : sizes[k] - 4;
        CHECK_EQ_INT(wait_receive(b, from, &message, data, sizeof data), want);
        CHECK_EQ_INT(message, 7);
        CHECK_MEM(data, junk + 4, (size_t)want);
        CHECK(data[want] == 0xAA);
    }
    CHECK_EQ_INT(net_udp_query(b), 0);
}

/* more than the queue holds: the oldest are the ones lost */
static void test_flood(NetUdp *b, Raw s)
{
    enum { EXTRA = 6 };
    for (int i = 0; i < NET_UDP_QUEUE + EXTRA; i++) {
        const uint8_t d[5] = { 0, 0, 0, 7, (uint8_t)i };
        raw_send(s, net_udp_port(b), d, sizeof d);
    }
    settle();
    for (int i = EXTRA; i < NET_UDP_QUEUE + EXTRA; i++) {
        uint8_t from[NET_UDP_ADDRESS], data[8] = { 0 };
        int32_t message = 0;
        net_udp_self(b, from);
        CHECK_EQ_INT(net_udp_receive(b, from, &message, data, sizeof data), 1);
        CHECK_EQ_INT(data[0], i);
    }
    CHECK_EQ_INT(net_udp_query(b), 0);
}

/* a datagram to a player who left (a closed port) does not get in the way of the next one received (Windows reports it as an error of a receive) */
static void test_gone_peer(NetUdp *a, NetUdp *b)
{
    uint8_t at_a[NET_UDP_ADDRESS], at_gone[NET_UDP_ADDRESS];
    net_udp_self(a, at_a);
    NetUdp *const gone = net_udp_open(0);
    CHECK(gone != NULL);
    if (gone == NULL) return;
    net_udp_self(gone, at_gone);
    net_udp_close(gone);
    empty(a);
    CHECK_EQ_INT(net_udp_send(a, at_gone, NET_ACK, NULL, 0), 1);
    settle();
    CHECK_EQ_INT(net_udp_send(b, at_a, NET_ACK, NULL, 0), 1);
    settle();
    CHECK_EQ_INT(net_udp_query(a), 1);   /* the first ask finds it */
    int32_t message = 0;
    uint8_t from[NET_UDP_ADDRESS], data[8];
    memcpy(from, at_a, sizeof from);
    net_udp_receive(a, from, &message, data, sizeof data);
    CHECK_EQ_INT(message, NET_ACK);
}

/* the bytes on the wire, which every system must send and read alike: the message big-endian, then the data; an address is the IPv4 and the port in network order */
static void test_wire(NetUdp *a)
{
    const Raw s = socket(AF_INET, SOCK_DGRAM, 0);   /* a fresh one: bound here, before it has sent */
    struct sockaddr_in mine = loopback(0);
    socklen_t n = sizeof mine;
    CHECK(bind(s, (const struct sockaddr *)&mine, sizeof mine) == 0);
    CHECK(getsockname(s, (struct sockaddr *)&mine, &n) == 0);
    uint8_t to[NET_UDP_ADDRESS] = { 127, 0, 0, 1 };
    memcpy(to + 4, &mine.sin_port, 2);
    CHECK_EQ_INT(net_udp_send(a, to, 0x01020304, (const uint8_t *)"ab", 2), 1);
    uint8_t got[16] = { 0 };
    fd_set ready;
    FD_ZERO(&ready);   /* each alone: a statement on some systems */
    FD_SET(s, &ready);
    struct timeval most = { 2, 0 };
    const int there = select((int)s + 1, &ready, NULL, NULL, &most) == 1;   /* a lost datagram fails the check, not the run */
    CHECK(there);
    if (there) CHECK_EQ_INT((int)recvfrom(s, (void *)got, sizeof got, 0, NULL, NULL), 6);
    CHECK_MEM(got, "\1\2\3\4ab", 6);
    raw_close(s);
}

/* what the Multiplayer screen gives a player is the address the driver calls its own */
static void test_local(const NetUdp *a)
{
    uint8_t self[NET_UDP_ADDRESS];
    char got[NET_UDP_IP_TEXT], want[NET_UDP_IP_TEXT];
    CHECK_EQ_INT(net_udp_self(a, self), 1);
    snprintf(want, sizeof want, "%u.%u.%u.%u", self[0], self[1], self[2], self[3]);
    const int32_t has = net_udp_local(got);
    CHECK_EQ_INT(has, self[0] != 127);
    CHECK(strcmp(got, has ? want : "") == 0);
}

static void test_port_taken(NetUdp *b)
{
    port_log_watch("Address already in use");
    CHECK(net_udp_open(net_udp_port(b)) == NULL);
    CHECK_EQ_INT(port_log_watch_hit(), 1);
    port_log_watch("");
}

/* one call takes a bounded number of what waits on the socket: a sender that never stops cannot keep the game inside it */
static void test_bounded_turn(NetUdp *b)
{
    uint8_t at_b[NET_UDP_ADDRESS], from[NET_UDP_ADDRESS], data[8];
    NetUdp *const sender = net_udp_open(0);
    CHECK(sender != NULL);
    if (sender == NULL) return;
    net_udp_self(b, at_b);
    enum { SENT = NET_UDP_DRAIN + 44 };
    for (int i = 0; i < SENT; i++) {
        uint8_t n[2] = { (uint8_t)i, (uint8_t)(i >> 8) };
        net_udp_send(sender, at_b, NET_DATA, n, 2);
    }
    const struct timespec pause = { 0, 200000000 };
    nanosleep(&pause, NULL);
    int32_t message = 0;
    memcpy(from, at_b, sizeof from);
    CHECK_EQ_INT(net_udp_receive(b, from, &message, data, sizeof data), 2);
    CHECK((data[0] | data[1] << 8) <= NET_UDP_DRAIN - NET_UDP_QUEUE);   /* the oldest still held of the first NET_UDP_DRAIN (fewer where the socket buffers less) */
    net_udp_close(sender);
}

static void this_machine_only(const char *value)
{
#ifdef _WIN32
    _putenv_s("TNFS_NET_LOOPBACK", value);
#else
    setenv("TNFS_NET_LOOPBACK", value, 1);
#endif
}

/* the test runs' switch (TNFS_NET_LOOPBACK=1): a socket on the loopback alone, whose broadcast is nothing, so no game of the network sees a test's or is seen by it */
static void test_loopback_only(void)
{
    uint8_t lan[NET_UDP_ADDRESS], at[NET_UDP_ADDRESS], from[NET_UDP_ADDRESS];
    NetUdp *const open_to_all = net_udp_open(0);
    this_machine_only("1");
    NetUdp *const u = net_udp_open(0), *const other = net_udp_open(0);
    this_machine_only("");
    CHECK(open_to_all != NULL && u != NULL && other != NULL);
    if (open_to_all == NULL || u == NULL || other == NULL) return;
    net_udp_self(open_to_all, lan);
    net_udp_self(u, at);
    static const uint8_t LOOPBACK[4] = { 127, 0, 0, 1 };
    CHECK_MEM(at, LOOPBACK, 4);
    port_log_watch("could not send");
    CHECK_EQ_INT(net_udp_find(u, "EAGAME.0123"), 1);   /* nowhere to send: the loopback has no broadcast of its own */
    CHECK_EQ_INT(port_log_watch_hit(), 0);
    port_log_watch("");
    CHECK_EQ_INT(net_udp_send(other, at, NET_ACK, NULL, 0), 1);   /* this machine's own still arrive */
    settle();
    CHECK_EQ_INT(net_udp_query(u), 1);
    empty(u);
    if (memcmp(lan, LOOPBACK, 4) != 0) {   /* a machine with a network: nothing sent to its address there arrives */
        memcpy(from, at, sizeof from);
        memcpy(from, lan, 4);
        net_udp_send(open_to_all, from, NET_ACK, NULL, 0);
        settle();
        CHECK_EQ_INT(net_udp_query(u), 0);
    }
    net_udp_close(u), net_udp_close(other), net_udp_close(open_to_all);
}

int main(void)
{
    test_loopback_only();
    CHECK(net_udp_present() >= NET_UDP_MOST + 4);
    NetUdp *const a = net_udp_open(0), *const b = net_udp_open(0), *const c = net_udp_open(0);
    CHECK(a != NULL && b != NULL && c != NULL);
    if (a != NULL && b != NULL && c != NULL) {
        CHECK(net_udp_port(a) != 0 && net_udp_port(a) != net_udp_port(b));
        test_exchange(a, b);
        test_link(a, b);
        test_peers(a, b, c);
        test_find(a, b);
        test_set_hosts();
        const Raw s = socket(AF_INET, SOCK_DGRAM, 0);   /* the drivers have started Winsock */
        empty(b);
        test_malformed(b, s);
        test_flood(b, s);
        test_gone_peer(a, b);
        test_local(a);
        test_port_taken(b);
        test_wire(a);
        raw_close(s);
        empty(a), empty(b);
        test_link_flush(a, b);
        empty(c);
        test_bounded_turn(c);
    }
    net_udp_close(a), net_udp_close(b), net_udp_close(c);
    net_udp_close(NULL);
    return TEST_REPORT();
}
