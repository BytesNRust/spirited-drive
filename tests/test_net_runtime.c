#define _POSIX_C_SOURCE 200809L
/* The transport as the game runs it (game/net/net_runtime.c), two of them
 * in one process over the loopback: the host makes a game (newnetgame), the
 * client finds it (getnetgames) and joins (setnetgame), the host's accept
 * hook sees the join, both open a packet connection (opennetconnection over
 * 004c62c8) and a packet goes each way (sendpacket, the deliver hook). */
#include "game/net/net_runtime.h"

#include "tests/test.h"

#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <time.h>

static NetRuntime host, client;
static NetSessionRecord hs, cs;
static NetPacketHandle hh, ch;
static uint8_t host_peer[NET_ADDRESS], client_peer[NET_ADDRESS];
static int joins, host_opening;
static int opens_both;                  /* the host opens its end through net_runtime_refill, as link_join does */
static const NetPacketHandle *entry;    /* what that fills the handle with */
static const uint8_t GUID[NET_GUID] = "TNFS link test!";

static uint32_t ticks(void *ctx)
{
    (void)ctx;
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (uint32_t)(t.tv_sec * 100 + t.tv_nsec / 10000000);
}

/* What the race does from its service op: the host opens its end once a
 * player joined (00442f58). In one process it waits for the client's open
 * to be under way (its wait runs this), as two machines would overlap */
static void yield(void *ctx)
{
    (void)ctx;
    const struct timespec pause = { 0, 1000000 };
    nanosleep(&pause, NULL);
    net_runtime_service(&host);
    net_runtime_service(&client);
    if (opens_both && ch.conn != NULL) {
        opens_both = 0;
        net_runtime_refill(&host, &hh, entry);
        CHECK_EQ_INT(net_runtime_open(&host, &hh, 0x20, 0, 0xfa, 6), 1);
    }
    if (joins > 0 && ch.conn != NULL && hh.conn == NULL && !host_opening) {
        host_opening = 1;
        CHECK_EQ_INT(net_runtime_open(&host, &hh, 0x20, 0, 0xfa, 6), 1);
    }
}

static int32_t accept_join(void *ctx, int32_t fn, NetSession *s, uint8_t *record)
{
    (void)ctx, (void)s;
    CHECK_EQ_INT(fn, 0x442ec0);
    memcpy(host_peer, record, NET_ADDRESS);
    joins++;
    return 1;
}

typedef struct {
    int found;
    char name[0x21];
    uint8_t address[NET_ADDRESS];
} Found;

/* 0 ends the search at the first game heard (the one host here), instead of listening out the whole 2 s window */
static int32_t found_game(void *ctx, NetSession *s, const uint8_t *info, int32_t players, uint8_t *address)
{
    Found *const f = ctx;
    (void)s, (void)players;
    f->found++;
    memcpy(f->name, info, 0x20);
    memcpy(f->address, address, NET_ADDRESS);
    return 0;
}

static uint8_t got[2][32];
static uint32_t got_n[2];

static int32_t deliver(NetPacketHandle *h, const uint8_t *data, uint32_t n)
{
    const int side = h == &hh ? 0 : 1;
    if (n <= sizeof got[side]) memcpy(got[side], data, n), got_n[side] = n;
    return 1;
}

/* A wait is bounded by the clock, not by a count of yields: a yield is a 1 ms sleep and both ends' service, and on a loaded machine a count runs out
 * before the datagram it waits for (a bye is sent once) is heard */
enum { WAIT_MS = 10000 };

static uint32_t wall_ms(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (uint32_t)(t.tv_sec * 1000 + t.tv_nsec / 1000000);
}

#define WAIT_WHILE(cond)                                                    \
    do {                                                                    \
        const uint32_t began_ = wall_ms();                                  \
        while ((cond) && wall_ms() - began_ < WAIT_MS) yield(NULL);         \
    } while (0)

static int wait_for(const uint32_t *n)
{
    WAIT_WHILE(*n == 0);
    return *n != 0;
}

static void test_link(void)
{
    net_runtime_init(&host, 0, NULL, NULL, ticks);
    host.yield = yield, host.accept = accept_join;
    CHECK_EQ_INT(net_runtime_init_service(&host, &hs, GUID, "host", "host"), 1);
    char at[32];
    snprintf(at, sizeof at, "127.0.0.1:%u", (unsigned)net_udp_port(net_udp_service_get(&host.udp, hs.s.handle)));
    const char *hosts[] = { at, NULL };
    net_runtime_init(&client, 0, hosts, NULL, ticks);
    client.yield = yield;
    CHECK_EQ_INT(net_runtime_init_service(&client, &cs, GUID, "client", "client"), 1);

    uint8_t params[NET_GAME_PARAMS] = "Shelby race";
    params[0x40] = 4;
    CHECK_EQ_INT(net_runtime_new_game(&host, &hs.s, params, "", 0x442ec0), 1);

    Found f = { 0 };
    const NetGamesCallback cb = { &f, found_game };
    CHECK(net_runtime_get_games(&client, &cs.s, &cb, 200) != 0);
    CHECK_EQ_INT(f.found >= 1, 1);
    CHECK(strcmp(f.name, "Shelby race") == 0);

    hh.session = &hs.s, hh.address = host_peer, hh.deliver = deliver;
    CHECK(net_runtime_set_game(&client, &cs.s, f.address, "") > 0);
    CHECK_EQ_INT(joins, 1);

    ch.session = &cs.s, ch.address = client_peer, ch.deliver = deliver;
    memcpy(client_peer, cs.s.address, NET_ADDRESS);
    CHECK_EQ_INT(net_runtime_open(&client, &ch, 0x20, 0, 0xfa, 6), 1);
    CHECK(hh.conn != NULL && hh.open != 0);

    CHECK_EQ_INT(net_runtime_send(&client, &ch, (const uint8_t *)"to host", 8), 1);
    CHECK_EQ_INT(wait_for(&got_n[0]), 1);
    CHECK(got_n[0] == 8 && strcmp((const char *)got[0], "to host") == 0);
    CHECK_EQ_INT(net_runtime_send(&host, &hh, (const uint8_t *)"to client", 10), 1);
    CHECK_EQ_INT(wait_for(&got_n[1]), 1);
    CHECK(got_n[1] == 10 && strcmp((const char *)got[1], "to client") == 0);

    /* the window: with no service (no acks), half of 64 spare packets less those not yet acked; then a write fails and there is no room */
    WAIT_WHILE(net_queue_count(&ch.conn->spare) < 31);
    int sent = 0;
    while (net_packet_room(&ch) && sent < 40) sent += net_runtime_send(&client, &ch, (const uint8_t *)"fill", 5);
    CHECK_EQ_INT(sent, 31);
    CHECK_EQ_INT(net_packet_room(&ch), 0);
    CHECK_EQ_INT(net_runtime_send(&client, &ch, (const uint8_t *)"full", 5), 0);
    /* the host acks once serviced: room again, and a write goes */
    WAIT_WHILE(!net_packet_room(&ch));
    CHECK_EQ_INT(net_packet_room(&ch), 1);
    CHECK_EQ_INT(net_runtime_send(&client, &ch, (const uint8_t *)"room", 5), 1);
    CHECK_EQ_INT(net_packet_room(NULL), 0);

    net_runtime_shutdown(&client);
    net_runtime_shutdown(&host);
    CHECK(ch.conn == NULL && hh.conn == NULL);
    CHECK_EQ_INT(net_packet_room(&ch), 0);   /* closed */
    CHECK_EQ_INT(net_runtime_send(&client, &ch, (const uint8_t *)"shut", 5), 0);
    net_runtime_kill_service(&client, &cs.s);
    net_runtime_kill_service(&host, &hs.s);
}

/* the requests' count does not start at the same number each time: never 0 (the LAN search's), and room to count up */
static void test_first_request_id(void)
{
    enum { STARTS = 8 };
    static NetRuntime rt;
    int32_t ids[STARTS];
    int same = 0, ones = 0;
    for (int i = 0; i < STARTS; i++) {
        net_runtime_init(&rt, 0, NULL, NULL, ticks);
        ids[i] = rt.next_request;
        CHECK(ids[i] > 0 && ids[i] <= 0x40000000);
        ones += ids[i] == 1;
        for (int j = 0; j < i; j++) same += ids[j] == ids[i];
    }
    CHECK_EQ_INT(ones, 0);
    CHECK_EQ_INT(same, 0);
}

static uint32_t frozen_at;
static uint32_t frozen(void *ctx) { return (void)ctx, frozen_at; }

/* the game's own host keeps to the budget: 200 asks over the loopback within a few ticks */
static void test_records_asked_often(void)
{
    static NetRuntime rt;
    static NetSessionRecord r;
    frozen_at = 1000;
    net_runtime_init(&rt, 0, NULL, NULL, frozen);
    CHECK_EQ_INT(net_runtime_init_service(&rt, &r, GUID, "host", "host"), 1);
    uint8_t params[NET_GAME_PARAMS] = "Shelby race";
    params[0x40] = 4;
    CHECK_EQ_INT(net_runtime_new_game(&rt, &r.s, params, "", 0x442ec0), 1);
    NetUdp *const asker = net_udp_open(0);
    CHECK(asker != NULL);
    uint8_t to[NET_ADDRESS] = { 127, 0, 0, 1 };
    const uint16_t port = net_udp_port(net_udp_service_get(&rt.udp, r.s.handle));
    to[4] = (uint8_t)(port >> 8), to[5] = (uint8_t)port;
    static const uint8_t ask[8] = { 0, 0, 0, 7, 0xff, 0xff, 0xff, 0xff };
    const struct timespec pause = { 0, 20000000 };
    int answers = 0;
    for (int batch = 0; batch < 5; batch++) {
        for (int i = 0; i < 40; i++) CHECK_EQ_INT(net_udp_send(asker, to, NET_PLAYER_GET, ask, sizeof ask), 1);
        nanosleep(&pause, NULL);
        frozen_at++;
        net_runtime_service(&rt);
        nanosleep(&pause, NULL);
        uint8_t from[NET_ADDRESS], data[NET_UDP_MOST];
        int32_t message = 0;
        for (;;) {
            net_udp_self(asker, from);   /* its own: any sender's */
            net_udp_receive(asker, from, &message, data, sizeof data);
            if (message == 0) break;
            answers += message == NET_PLAYER_INFO;
        }
    }
    CHECK(answers >= NET_ASK_BURST && answers <= NET_ASK_BURST + 2);
    net_udp_close(asker);
    net_runtime_shutdown(&rt);
    net_runtime_kill_service(&rt, &r.s);
}

/* the race drops a link from inside that link's own delivery (a reply that cannot be sent): the connection must outlive the delivery */
static int closed_inside;
static int32_t close_in_delivery(NetPacketHandle *h, const uint8_t *data, uint32_t n)
{
    (void)data, (void)n;
    CHECK_EQ_INT(net_runtime_close(&client, h), 1);
    closed_inside = 1;
    return 1;
}

/* the peer's close arrives while the connection is still opening */
static int32_t shut_while_opening(NetPacketHandle *h)
{
    if (h->conn != NULL) net_packet_conn_shutdown(&client.close, h->conn);
    return 0;
}

static void join(NetSessionRecord *c, uint8_t *at)
{
    hh.session = &hs.s, hh.address = host_peer, hh.deliver = deliver;
    CHECK(net_runtime_set_game(&client, &c->s, at, "") > 0);
    ch.session = &c->s, ch.address = client_peer;
    memcpy(client_peer, c->s.address, NET_ADDRESS);
}

static void test_close_inside(int opening)
{
    joins = 0, host_opening = 0, closed_inside = 0;
    memset(&hh, 0, sizeof hh), memset(&ch, 0, sizeof ch), memset(&hs, 0, sizeof hs), memset(&cs, 0, sizeof cs);
    got_n[0] = got_n[1] = 0;
    net_runtime_init(&host, 0, NULL, NULL, ticks);
    host.yield = yield, host.accept = accept_join;
    CHECK_EQ_INT(net_runtime_init_service(&host, &hs, GUID, "host", "host"), 1);
    char where[32];
    snprintf(where, sizeof where, "127.0.0.1:%u", (unsigned)net_udp_port(net_udp_service_get(&host.udp, hs.s.handle)));
    const char *hosts[] = { where, NULL };
    net_runtime_init(&client, 0, hosts, NULL, ticks);
    client.yield = yield;
    CHECK_EQ_INT(net_runtime_init_service(&client, &cs, GUID, "client", "client"), 1);
    uint8_t params[NET_GAME_PARAMS] = "Shelby race";
    params[0x40] = 4;
    CHECK_EQ_INT(net_runtime_new_game(&host, &hs.s, params, "", 0x442ec0), 1);
    Found f = { 0 };
    const NetGamesCallback cb = { &f, found_game };
    CHECK(net_runtime_get_games(&client, &cs.s, &cb, 200) != 0);
    join(&cs, f.address);
    if (opening) {
        ch.deliver = deliver, ch.poll = shut_while_opening;
        net_runtime_open(&client, &ch, 0x20, 0, 0xfa, 6);
        CHECK(ch.conn == NULL);
    } else {
        ch.deliver = close_in_delivery;
        CHECK_EQ_INT(net_runtime_open(&client, &ch, 0x20, 0, 0xfa, 6), 1);
        CHECK_EQ_INT(net_runtime_send(&host, &hh, (const uint8_t *)"one", 4), 1);
        CHECK_EQ_INT(net_runtime_send(&host, &hh, (const uint8_t *)"two", 4), 1);
        WAIT_WHILE(!closed_inside);
        CHECK_EQ_INT(closed_inside, 1);
        for (int i = 0; i < 20; i++) yield(NULL);
        CHECK(ch.conn == NULL);
    }
    net_runtime_shutdown(&client);   /* walks the closed list: nothing freed may be on it */
    net_runtime_shutdown(&host);
    net_runtime_kill_service(&client, &cs.s);
    net_runtime_kill_service(&host, &hs.s);
}

/* a join whose peer never opens its end is given up after the handle's limit, not waited on for ever */
static void test_open_gives_up(void)
{
    joins = 0, host_opening = 1;   /* the host never opens */
    memset(&hh, 0, sizeof hh), memset(&ch, 0, sizeof ch), memset(&hs, 0, sizeof hs), memset(&cs, 0, sizeof cs);
    net_runtime_init(&host, 0, NULL, NULL, ticks);
    host.yield = yield, host.accept = accept_join;
    CHECK_EQ_INT(net_runtime_init_service(&host, &hs, GUID, "host", "host"), 1);
    char where[32];
    snprintf(where, sizeof where, "127.0.0.1:%u", (unsigned)net_udp_port(net_udp_service_get(&host.udp, hs.s.handle)));
    const char *hosts[] = { where, NULL };
    net_runtime_init(&client, 0, hosts, NULL, ticks);
    client.yield = yield;
    CHECK_EQ_INT(net_runtime_init_service(&client, &cs, GUID, "client", "client"), 1);
    uint8_t params[NET_GAME_PARAMS] = "Shelby race";
    params[0x40] = 4;
    CHECK_EQ_INT(net_runtime_new_game(&host, &hs.s, params, "", 0x442ec0), 1);
    Found f = { 0 };
    const NetGamesCallback cb = { &f, found_game };
    CHECK(net_runtime_get_games(&client, &cs.s, &cb, 200) != 0);
    join(&cs, f.address);
    ch.deliver = deliver, ch.give_up_ticks = 50;
    const uint32_t before = ticks(NULL);
    CHECK_EQ_INT(net_runtime_open(&client, &ch, 0x20, 0, 0xfa, 6), 0);
    const uint32_t waited = ticks(NULL) - before;
    CHECK(waited >= 50 && waited < 1000);
    CHECK(ch.conn == NULL && ch.open == 0);
    net_runtime_shutdown(&client);
    net_runtime_shutdown(&host);
    net_runtime_kill_service(&client, &cs.s);
    net_runtime_kill_service(&host, &hs.s);
}

/* a handle filled a second time through net_runtime_refill, and the transport shut down after */
static void test_handle_filled_again(void)
{
    joins = 0, host_opening = 1;   /* the test opens the host's end itself */
    memset(&hh, 0, sizeof hh), memset(&ch, 0, sizeof ch), memset(&hs, 0, sizeof hs), memset(&cs, 0, sizeof cs);
    net_runtime_init(&host, 0, NULL, NULL, ticks);
    host.yield = yield, host.accept = accept_join;
    CHECK_EQ_INT(net_runtime_init_service(&host, &hs, GUID, "host", "host"), 1);
    char where[32];
    snprintf(where, sizeof where, "127.0.0.1:%u", (unsigned)net_udp_port(net_udp_service_get(&host.udp, hs.s.handle)));
    const char *hosts[] = { where, NULL };
    net_runtime_init(&client, 0, hosts, NULL, ticks);
    client.yield = yield;
    CHECK_EQ_INT(net_runtime_init_service(&client, &cs, GUID, "client", "client"), 1);
    uint8_t params[NET_GAME_PARAMS] = "Shelby race";
    params[0x40] = 4;
    CHECK_EQ_INT(net_runtime_new_game(&host, &hs.s, params, "", 0x442ec0), 1);
    Found f = { 0 };
    const NetGamesCallback cb = { &f, found_game };
    CHECK(net_runtime_get_games(&client, &cs.s, &cb, 200) != 0);

    const NetPacketHandle fresh = { .session = &hs.s, .address = host_peer, .deliver = deliver, .give_up_ticks = 500 };
    for (int n = 0; n < 2; n++) {
        host_opening = 1;
        join(&cs, f.address);
        memset(&ch, 0, sizeof ch);
        ch.session = &cs.s, ch.address = client_peer, ch.deliver = deliver;
        opens_both = 1;
        entry = &fresh;
        CHECK_EQ_INT(net_runtime_open(&client, &ch, 0x20, 0, 0xfa, 6), 1);
        opens_both = 0;
        CHECK(hh.conn != NULL && hh.open != 0);
        CHECK_EQ_INT(net_runtime_close(&client, &ch), 1);
        CHECK_EQ_INT(net_runtime_end_game(&client, &cs.s) >= 0, 1);
        WAIT_WHILE(hh.open != 0);
        CHECK(hh.open == 0 && hh.conn != NULL);
    }

    net_runtime_shutdown(&client);
    net_runtime_shutdown(&host);
    CHECK(hh.conn == NULL);
    net_runtime_kill_service(&client, &cs.s);
    net_runtime_kill_service(&host, &hs.s);
}

/* a host and a joined client, the host's end of the link open too when `linked` */
static void start_pair(int linked)
{
    joins = 0, host_opening = !linked;
    memset(&hh, 0, sizeof hh), memset(&ch, 0, sizeof ch), memset(&hs, 0, sizeof hs), memset(&cs, 0, sizeof cs);
    got_n[0] = got_n[1] = 0;
    net_runtime_init(&host, 0, NULL, NULL, ticks);
    host.yield = yield, host.accept = accept_join;
    CHECK_EQ_INT(net_runtime_init_service(&host, &hs, GUID, "host", "host"), 1);
    char where[32];
    snprintf(where, sizeof where, "127.0.0.1:%u", (unsigned)net_udp_port(net_udp_service_get(&host.udp, hs.s.handle)));
    const char *hosts[] = { where, NULL };
    net_runtime_init(&client, 0, hosts, NULL, ticks);
    client.yield = yield;
    CHECK_EQ_INT(net_runtime_init_service(&client, &cs, GUID, "client", "client"), 1);
    uint8_t params[NET_GAME_PARAMS] = "Shelby race";
    params[0x40] = 4;
    CHECK_EQ_INT(net_runtime_new_game(&host, &hs.s, params, "", 0x442ec0), 1);
    Found f = { 0 };
    const NetGamesCallback cb = { &f, found_game };
    CHECK(net_runtime_get_games(&client, &cs.s, &cb, 200) != 0);
    join(&cs, f.address);
    CHECK(cs.s.joined != 0);
    if (!linked) return;
    ch.deliver = deliver;
    CHECK_EQ_INT(net_runtime_open(&client, &ch, 0x20, 0, 0xfa, 6), 1);
    WAIT_WHILE((hh.conn == NULL || hh.open == 0));
    CHECK(hs.s.word_a4 != 0 && cs.s.word_a4 != 0);
}

static int client_left_the_game(void)
{
    WAIT_WHILE(cs.s.joined != 0);
    return cs.s.joined == 0;
}

/* a host's game is shut when its race starts (shutnetgame): leaving it later still says goodbye and frees the record */
static void test_leave_a_shut_game(void)
{
    start_pair(0);
    CHECK_EQ_INT(net_runtime_shut_game(&host, &hs.s, 0), 1);
    CHECK_EQ_INT(net_runtime_end_game(&host, &hs.s), 1);
    CHECK(hs.s.server == NULL);
    CHECK_EQ_INT(client_left_the_game(), 1);
    CHECK_EQ_INT(client.host_said, NET_BYE);   /* a goodbye, not a link gone quiet */
    net_runtime_kill_service(&client, &cs.s);
    net_runtime_kill_service(&host, &hs.s);

    start_pair(0);   /* put out of the lobby */
    CHECK_EQ_INT(client.host_said, 0);
    net_runtime_kill_player(&host, &hs.s, host_peer);
    CHECK_EQ_INT(client_left_the_game(), 1);
    CHECK_EQ_INT(client.host_said, NET_KILL);
    net_runtime_kill_service(&client, &cs.s);
    net_runtime_kill_service(&host, &hs.s);

    start_pair(0);   /* the same through killnetservice */
    CHECK_EQ_INT(net_runtime_shut_game(&host, &hs.s, 0), 1);
    net_runtime_kill_service(&host, &hs.s);
    CHECK(hs.s.server == NULL);
    CHECK_EQ_INT(client_left_the_game(), 1);
    net_runtime_kill_service(&client, &cs.s);
}

/* a game shut at its race's start is opened again once the race is over (opennetgame): a new client finds it and joins */
static void test_reopen_after_race(void)
{
    start_pair(0);
    CHECK_EQ_INT(net_runtime_open_game(&host, &hs.s), 0);   /* an open game has nothing to reopen */
    hs.s.server->params[0x40] = NET_MOST_PLAYERS;   /* the game's own: one more than the entries (NET_PLAYERS), as the host's params say */
    CHECK_EQ_INT(net_runtime_shut_game(&host, &hs.s, 0), 1);
    CHECK_EQ_INT(net_runtime_end_game(&client, &cs.s), 1);   /* the only guest left in the race */
    WAIT_WHILE(hs.s.server->players != 0);
    CHECK_EQ_INT(hs.s.server->players, 0);

    Found f = { 0 };
    const NetGamesCallback cb = { &f, found_game };
    net_runtime_get_games(&client, &cs.s, &cb, 100);
    CHECK_EQ_INT(f.found, 0);   /* shut: not listed, not joinable */

    CHECK_EQ_INT(net_runtime_open_game(&host, &hs.s), 1);
    CHECK(hs.s.server != NULL && hs.s.server->word_8 == 0);
    CHECK(net_runtime_get_games(&client, &cs.s, &cb, 200) != 0);
    CHECK(f.found >= 1 && strcmp(f.name, "Shelby race") == 0);
    joins = 0;
    join(&cs, f.address);
    CHECK(cs.s.joined != 0);
    CHECK_EQ_INT(joins, 1);

    CHECK_EQ_INT(net_runtime_end_game(&host, &hs.s), 1);   /* and it ends like any open game: the guest hears the goodbye */
    CHECK_EQ_INT(client_left_the_game(), 1);
    CHECK_EQ_INT(client.host_said, NET_BYE);
    net_runtime_kill_service(&client, &cs.s);
    net_runtime_kill_service(&host, &hs.s);
}

/* a race that ended with its guest still in the game: the game opens again with the guest kept, and the game still ends with its goodbye */
static void test_reopen_keeps_guest(void)
{
    start_pair(0);
    hs.s.server->params[0x40] = NET_MOST_PLAYERS;
    CHECK_EQ_INT(net_runtime_shut_game(&host, &hs.s, 0), 1);
    const uint32_t held = hs.s.server->players;
    CHECK(held != 0);
    CHECK_EQ_INT(net_runtime_open_game(&host, &hs.s), 1);
    CHECK_EQ_INT(hs.s.server->players, held);
    CHECK_EQ_INT(net_runtime_end_game(&host, &hs.s), 1);
    CHECK_EQ_INT(client_left_the_game(), 1);
    CHECK_EQ_INT(client.host_said, NET_BYE);
    net_runtime_kill_service(&client, &cs.s);
    net_runtime_kill_service(&host, &hs.s);
}

/* a guest that heard nothing while the host's game was shut (its own count of the host's pulses ran out) still answers the pulses of the reopened game: the host
 * keeps its seat. Timers at a third of the defaults (seat 150, pulse 30 ticks) so the test is short; the ratio is the game's */
static void test_reopen_keeps_quiet_guest_seat(int leaked_link)
{
    start_pair(0);
    cs.s.word_a4 = (int32_t)leaked_link;   /* a link count that stayed up with no connection behind it: nothing but the session's own receive can deliver */
    host.now = client.now = 150, host.stamp = client.stamp = 30;
    cs.s.joined = 150;
    hs.s.server->params[0x40] = NET_MOST_PLAYERS;
    CHECK_EQ_INT(net_runtime_shut_game(&host, &hs.s, 0), 1);
    const uint32_t held = hs.s.server->players;
    CHECK(held != 0);
    WAIT_WHILE(cs.s.joined != 0);   /* no pulses while shut: the guest's count runs down (a poll for each 10 ms) */
    CHECK_EQ_INT(cs.s.joined, 0);
    CHECK_EQ_INT(net_runtime_open_game(&host, &hs.s), 1);
    for (const uint32_t began = wall_ms(); wall_ms() - began < 4500;) yield(NULL);   /* three seat lifetimes, ten pulses */
    CHECK_EQ_INT(hs.s.server->players, held);
    CHECK(cs.s.joined != 0);                     /* and the guest hears its host again */
    cs.s.word_a4 = 0;   /* the count set above has no connection behind it: left up, the kill below waits out its 3000 turns (a 1 ms sleep each: 3 s here, 47 s on Windows, whose timer ticks every 15.6 ms) */
    net_runtime_end_game(&host, &hs.s);
    net_runtime_kill_service(&client, &cs.s);
    net_runtime_kill_service(&host, &hs.s);
}

/* a guest that leaves with its count of the host's pulses at 0 answers the host's pulses no more: the host does not keep a seat for a guest that is gone */
static void test_guest_left_at_zero_answers_no_more(void)
{
    start_pair(0);
    host.now = client.now = 150, host.stamp = client.stamp = 30;
    cs.s.joined = 150;
    hs.s.server->params[0x40] = NET_MOST_PLAYERS;
    CHECK_EQ_INT(net_runtime_shut_game(&host, &hs.s, 0), 1);
    WAIT_WHILE(cs.s.joined != 0);
    CHECK_EQ_INT(cs.s.joined, 0);
    CHECK(cs.s.word_9c != 0);
    CHECK_EQ_INT(net_runtime_end_game(&client, &cs.s), 1);
    CHECK_EQ_INT(cs.s.word_9c, 0);
    net_runtime_kill_service(&client, &cs.s);
    net_runtime_kill_service(&host, &hs.s);
}

/* a link count that stays above 0 (nothing closes it) is waited for in ticks of the clock, not only in turns: a turn takes a millisecond here and sixteen on
 * Windows. A clock that goes 15 ticks a turn: the wait ends at the 300 ticks (20 turns), far from the 3000 turns */
static uint32_t fake_now;
static int fake_turns;
static uint32_t fake_ticks(void *ctx) { return (void)ctx, fake_now; }
static void fake_yield(void *ctx) { (void)ctx, fake_turns++, fake_now += 15; }

static void test_kill_service_waits_in_ticks(void)
{
    NetRuntime rt;
    NetSessionRecord rs;
    memset(&rs, 0, sizeof rs);
    fake_now = 1000, fake_turns = 0;
    net_runtime_init(&rt, 0, NULL, NULL, fake_ticks);
    rt.yield = fake_yield;
    CHECK_EQ_INT(net_runtime_init_service(&rt, &rs, GUID, "stale", "stale"), 1);
    rs.s.word_a4 = 1;   /* by hand: nothing is open to close it */
    const uint32_t began = fake_now;
    net_runtime_kill_service(&rt, &rs.s);
    CHECK(fake_now - began >= 300);        /* it waited the 3 s ... */
    CHECK(fake_turns <= 60);               /* ... and not the 3000 turns */
}

/* the race's links shut down when it ends (shutdown stops the packet layer): the game opened again takes a joiner's link as the first did */
static void test_reopen_with_links(void)
{
    start_pair(1);
    CHECK_EQ_INT(net_runtime_shut_game(&host, &hs.s, 0), 1);
    CHECK_EQ_INT(net_runtime_end_game(&client, &cs.s), 1);
    CHECK_EQ_INT(net_runtime_close(&client, &ch), 1);   /* the guest is another machine: its packet layer is not the host's */
    net_runtime_shutdown(&host);
    CHECK(hh.conn == NULL && ch.conn == NULL);
    WAIT_WHILE(hs.s.server->players != 0);
    CHECK_EQ_INT(net_runtime_open_game(&host, &hs.s), 1);

    Found f = { 0 };
    const NetGamesCallback cb = { &f, found_game };
    CHECK(net_runtime_get_games(&client, &cs.s, &cb, 200) != 0);
    join(&cs, f.address);
    CHECK(cs.s.joined != 0);
    memset(&hh, 0, sizeof hh), memset(&ch, 0, sizeof ch);
    hh.session = &hs.s, hh.address = host_peer, hh.deliver = deliver;
    ch.session = &cs.s, ch.address = client_peer, ch.deliver = deliver;
    memcpy(client_peer, cs.s.address, NET_ADDRESS);
    host_opening = 0;
    CHECK_EQ_INT(net_runtime_open(&client, &ch, 0x20, 0, 0xfa, 6), 1);
    WAIT_WHILE((hh.conn == NULL || hh.open == 0));
    CHECK(hh.conn != NULL && hh.open != 0);
    CHECK_EQ_INT(net_runtime_send(&client, &ch, (const uint8_t *)"again", 6), 1);
    got_n[0] = 0;
    CHECK_EQ_INT(wait_for(&got_n[0]), 1);
    net_runtime_shutdown(&client);
    net_runtime_shutdown(&host);
    net_runtime_kill_service(&client, &cs.s);
    net_runtime_kill_service(&host, &hs.s);
}

/* the host knows which of its guests said goodbye (and which only went quiet), once each */
static void test_guest_goodbye_kept(void)
{
    start_pair(0);
    uint8_t other[NET_ADDRESS] = { 9 };
    CHECK_EQ_INT(net_runtime_took_bye(&host, host_peer), 0);   /* nothing said yet */
    CHECK_EQ_INT(net_runtime_end_game(&client, &cs.s), 1);
    WAIT_WHILE(hs.s.server->players != 0);
    CHECK_EQ_INT(hs.s.server->players, 0);
    CHECK_EQ_INT(net_runtime_took_bye(&host, other), 0);   /* another address was never heard */
    CHECK_EQ_INT(net_runtime_took_bye(&host, host_peer), 1);
    CHECK_EQ_INT(net_runtime_took_bye(&host, host_peer), 0);   /* once */
    net_runtime_kill_service(&client, &cs.s);
    net_runtime_kill_service(&host, &hs.s);
}

/* killnetservice with the links still up closes them instead of waiting for ever */
static void test_kill_service_with_links_up(void)
{
    start_pair(1);
    CHECK_EQ_INT(net_runtime_shut_game(&host, &hs.s, 0), 1);
    const uint32_t before = ticks(NULL);
    net_runtime_kill_service(&host, &hs.s);
    CHECK(ticks(NULL) - before < 300);   /* not until the links time out by themselves */
    CHECK(hh.conn == NULL);
    CHECK_EQ_INT(hs.s.word_a4, 0);
    CHECK(hs.s.server == NULL);
    CHECK_EQ_INT(client_left_the_game(), 1);
    net_runtime_kill_service(&client, &cs.s);
    CHECK_EQ_INT(cs.s.word_a4, 0);   /* the host's goodbye closed its link */
    net_runtime_shutdown(&client);   /* the client's end of the link is still open (nothing closed `ch`): closed here, not left to be forgotten by the next start_pair's memset */
    net_runtime_shutdown(&host);

    start_pair(0);   /* a link counted that nothing closes (a kill from inside a delivery): given up, not waited on for ever */
    cs.s.word_a4 = 1;
    net_runtime_kill_service(&client, &cs.s);
    net_runtime_kill_service(&host, &hs.s);
}

int main(void)
{
    test_first_request_id();
    test_records_asked_often();
    test_link();
    test_close_inside(0);
    test_close_inside(1);
    test_open_gives_up();
    test_handle_filled_again();
    test_leave_a_shut_game();
    test_kill_service_with_links_up();
    test_reopen_after_race();
    test_reopen_with_links();
    test_reopen_keeps_guest();
    test_kill_service_waits_in_ticks();
    test_reopen_keeps_quiet_guest_seat(0);
    test_reopen_keeps_quiet_guest_seat(1);
    test_guest_left_at_zero_answers_no_more();
    test_guest_goodbye_kept();
    return TEST_REPORT_GATE("net_runtime");
}
