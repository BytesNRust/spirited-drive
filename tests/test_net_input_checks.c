/* What arrives from the network is taken for no more than it is: short messages, indexes past their table, strings with no end. Every buffer is
 * allocated at the size the game gives it, so AddressSanitizer sees any step past it. */
#include "game/net/net_link.h"
#include "game/net/net_packet.h"
#include "game/net/net_server.h"
#include "game/race/race_net.h"
#include "game/race/race_net_games.h"
#include "game/race/race_net_players.h"
#include "game/race/race_state.h"

#include "tests/test.h"

#include <stddef.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

static uint8_t *filled(size_t n, int byte)
{
    uint8_t *p = malloc(n != 0 ? n : 1);
    memset(p, byte, n);
    return p;
}

/* --- the server --- */

typedef struct {
    int sent;
    int32_t message, size;
    uint8_t out[0x80];
} Sent;

static Sent sent;

static int32_t keep_send(void *ctx, uint32_t handle, uint8_t *address, int32_t message, uint8_t *out, int32_t size)
{
    (void)ctx, (void)handle, (void)address;
    if (out != NULL && size > 0 && size <= (int32_t)sizeof sent.out) memcpy(sent.out, out, (size_t)size);
    sent.sent++, sent.message = message, sent.size = size;
    return 1;
}

static int32_t same_address(void *ctx, uint32_t handle, const uint8_t *a, const uint8_t *b) { return (void)ctx, (void)handle, memcmp(a, b, 6) == 0; }
static void no_trace(void *ctx, const char *name, const int32_t *message, uint8_t *out, int32_t size) { (void)ctx, (void)name, (void)message, (void)out, (void)size; }
static void no_text(void *ctx, const char *text) { (void)ctx, (void)text; }
static int32_t accept_all(void *ctx, int32_t fn, NetSession *s, uint8_t *record) { return (void)ctx, (void)fn, (void)s, (void)record, 1; }

typedef struct {
    int32_t level, now, stamp;
    NetEqualOps equal;
    NetGameInfoOps info;
    NetAddPlayerOps add;
    NetServeOps serve;
    NetSession session;
    NetServer server;
    NetRequest request;
    uint8_t self[NET_PLAYER_SEEN], peer[NET_ADDRESS];   /* self: the machine's whole record */
    uint8_t *params, *entries;
    char password[16];
} Host;

static void host_open(Host *h)
{
    memset(h, 0, sizeof *h);
    h->equal = (NetEqualOps){ .driver_equal = same_address };
    h->info = (NetGameInfoOps){ .trace_level = &h->level, .trace = no_trace, .driver_send = keep_send };
    h->add = (NetAddPlayerOps){ .message = no_text, .now = &h->now };
    h->serve = (NetServeOps){ .equal = &h->equal, .info = &h->info, .add = &h->add, .trace_level = &h->level, .now = &h->now,
                              .stamp = &h->stamp, .trace = no_trace, .driver_send = keep_send, .accept = accept_all };
    h->params = filled(0x44, 0);
    h->params[0x40] = 8;
    h->entries = filled(NET_PLAYERS * NET_PLAYER_SIZE, 0);
    h->self[0] = 10, h->peer[0] = 20;
    h->server = (NetServer){ .session = &h->session, .entries = h->entries, .params = h->params, .password = h->password };
    h->session.server = &h->server, h->session.self = h->self, h->session.address = h->self;
    h->request.session = &h->session;
}

static void host_close(Host *h) { free(h->params), free(h->entries); }

/* one message of `size` bytes, in a buffer of that size */
static void arrives(Host *h, int32_t message, const uint8_t *bytes, int32_t size)
{
    uint8_t *data = filled((size_t)size, 0);
    if (size > 0) memcpy(data, bytes, (size_t)size);
    uint8_t from[NET_ADDRESS];
    memcpy(from, h->peer, sizeof from);
    sent.sent = 0;
    net_serve(&h->serve, &h->request, from, message, data, size);
    free(data);
}

static void test_player_get_index(void)
{
    Host h;
    host_open(&h);
    h.server.players = 1;
    const uint8_t ask[8] = { 0, 0, 0, 0, 0, 0, 0, 32 };   /* 32 & 31 is the one player's bit; 32 is past the entries */
    arrives(&h, NET_PLAYER_GET, ask, sizeof ask);
    CHECK_EQ_INT(sent.sent, 1);
    CHECK_EQ_INT(sent.message, NET_BAD_PLAYER);
    CHECK_EQ_INT(sent.size, 8);
    host_close(&h);
}

static void test_short_messages(void)
{
    static const int32_t messages[] = { NET_GAME_INFO, NET_PLAYER_GET, NET_PLAYER_INFO, NET_BAD_PLAYER, NET_RESPONSE, NET_PLAYERS_ASK,
                                        NET_SERVER_ASK, NET_SET_GAME };
    const uint8_t some[4] = { 0, 0, 0, 0 };
    Host h;
    host_open(&h);
    for (size_t i = 0; i < sizeof messages / sizeof messages[0]; i++)
        for (int32_t size = 0; size <= 4; size += 4) {
            arrives(&h, messages[i], some, size);
            CHECK_EQ_INT(sent.sent, 0);
        }
    CHECK_EQ_INT(h.server.players, 0);   /* a join cut short adds nobody */
    host_close(&h);
}

/* every release asks for the players with the whole 0x4c bytes: a shorter req is not taken */
static void test_players_ask_size(void)
{
    const uint8_t ask[NET_PLAYERS_SIZE] = { 0, 0, 0, 7 };
    static const int32_t short_ones[] = { 4, 12, NET_PLAYERS_SIZE - 1 };
    Host h;
    host_open(&h);
    for (size_t i = 0; i < sizeof short_ones / sizeof short_ones[0]; i++) {
        arrives(&h, NET_PLAYERS_ASK, ask, short_ones[i]);
        CHECK_EQ_INT(sent.sent, 0);
    }
    arrives(&h, NET_PLAYERS_ASK, ask, NET_PLAYERS_SIZE);
    CHECK_EQ_INT(sent.sent, 1);
    CHECK_EQ_INT(sent.message, NET_GAME_INFO);
    CHECK(sent.size <= NET_PLAYERS_SIZE);
    host_close(&h);
}

/* a host with the budget on, its clock at `now` */
static void host_limited(Host *h, NetAskLimit *asks, const int32_t *now)
{
    host_open(h);
    memset(asks, 0, sizeof *asks);
    h->serve.asks = asks, h->serve.clock = now;
}

/* `times` asks for the host's own record from machine `machine`, port `port`: the answers sent */
static int asked(Host *h, int machine, int port, int times)
{
    static const uint8_t ask[8] = { 0, 0, 0, 7, 0xff, 0xff, 0xff, 0xff };
    h->peer[0] = 20, h->peer[1] = (uint8_t)(machine >> 8), h->peer[2] = (uint8_t)machine, h->peer[4] = (uint8_t)port;
    int answers = 0;
    for (int i = 0; i < times; i++) {
        arrives(h, NET_PLAYER_GET, ask, sizeof ask);
        answers += sent.sent;
    }
    return answers;
}

static void test_player_get_budget(void)
{
    Host h;
    NetAskLimit asks;
    int32_t now = 5000;
    host_limited(&h, &asks, &now);
    CHECK_EQ_INT(asked(&h, 1, 1, 1000), NET_ASK_BURST);
    CHECK_EQ_INT(asked(&h, 1, 2, 10), 0);              /* the same machine from another port: the same budget */
    CHECK_EQ_INT(asked(&h, 2, 1, 5), 5);               /* another machine is not kept waiting */
    now += 100;
    CHECK_EQ_INT(asked(&h, 1, 1, 1000), NET_ASK_PER_SECOND);
    now += 100000;                                     /* a long silence fills it up, no more */
    CHECK_EQ_INT(asked(&h, 1, 1, 1000), NET_ASK_BURST);
    host_close(&h);
}

static void test_player_get_budget_in_all(void)
{
    Host h;
    NetAskLimit asks;
    int32_t now = 5000;
    host_limited(&h, &asks, &now);
    int answers = 0;
    for (int machine = 1; machine <= 500; machine++) answers += asked(&h, machine, 1, 3);
    CHECK_EQ_INT(answers, NET_ASK_ALL_BURST);
    now += 100;
    answers = 0;
    for (int machine = 501; machine <= 1000; machine++) answers += asked(&h, machine, 1, 3);
    CHECK_EQ_INT(answers, NET_ASK_ALL_PER_SECOND);
    host_close(&h);
}

/* three guests behind one address, each listing a full game (the host and 12 records) every two seconds: all answered */
static void test_player_get_budget_lists(void)
{
    Host h;
    NetAskLimit asks;
    int32_t now = -1000;                               /* read as unsigned: it wraps through 0 on the way */
    host_limited(&h, &asks, &now);
    for (int round = 0; round < 60; round++) {
        for (int guest = 1; guest <= 3; guest++) CHECK_EQ_INT(asked(&h, 1, guest, 13), 13);
        now = (int32_t)((uint32_t)now + 200);
    }
    host_close(&h);
}

/* the game's own info goes to whoever asks (the players' req and the LAN search's srv): a flood of either is answered up to a budget, apart from the records' */
static int info_asked(Host *h, int32_t message, int machine, int port, int times)
{
    static const uint8_t req[NET_PLAYERS_SIZE] = { 0, 0, 0, 7 };
    static const uint8_t srv[0x20] = { 0 };   /* the game's name: all zeros, as the host's */
    h->peer[0] = 20, h->peer[1] = (uint8_t)(machine >> 8), h->peer[2] = (uint8_t)machine, h->peer[4] = (uint8_t)port;
    int answers = 0;
    for (int i = 0; i < times; i++) {
        if (message == NET_PLAYERS_ASK) arrives(h, message, req, sizeof req);
        else arrives(h, message, srv, sizeof srv);
        answers += sent.sent;
    }
    return answers;
}

static void test_game_info_budget(void)
{
    static const int32_t kinds[2] = { NET_PLAYERS_ASK, NET_SERVER_ASK };
    for (int k = 0; k < 2; k++) {
        Host h;
        NetAskLimit asks, info;
        int32_t now = 5000;
        host_limited(&h, &asks, &now);
        memset(&info, 0, sizeof info), h.serve.info_asks = &info;
        uint8_t game[0x30] = { 0 };
        h.server.game = game;
        CHECK_EQ_INT(info_asked(&h, kinds[k], 1, 1, 1000), NET_ASK_BURST);
        CHECK_EQ_INT(info_asked(&h, kinds[k], 1, 2, 10), 0);          /* the same machine from another port: the same budget */
        CHECK_EQ_INT(info_asked(&h, kinds[k], 2, 1, 5), 5);           /* another machine is not kept waiting */
        CHECK_EQ_INT(asked(&h, 1, 1, 5), 5);                          /* the records' budget is its own: a full info budget does not starve a listing */
        now += 100;
        CHECK_EQ_INT(info_asked(&h, kinds[k], 1, 1, 1000), NET_ASK_PER_SECOND);
        host_close(&h);
    }
}

static void test_game_info_unlimited_without_budget(void)
{
    Host h;
    NetAskLimit asks;
    int32_t now = 5000;
    host_limited(&h, &asks, &now);   /* no info budget given: answered as before */
    CHECK_EQ_INT(info_asked(&h, NET_PLAYERS_ASK, 1, 1, 200), 200);
    host_close(&h);
}

/* a join from `machine`, source port `port`: the answer's code (1 joined, -3 denied), the join's own message being the whole 0x70 bytes */
static int32_t joined_as(Host *h, int ip0, int machine, int port)
{
    uint8_t join[NET_SET_SIZE] = { 0 };
    h->peer[0] = (uint8_t)ip0, h->peer[1] = (uint8_t)(machine >> 8), h->peer[2] = (uint8_t)machine, h->peer[4] = (uint8_t)port;
    arrives(h, NET_SET_GAME, join, sizeof join);
    return sent.sent == 0 ? 0 : (int32_t)((uint32_t)sent.out[4] << 24 | (uint32_t)sent.out[5] << 16 | (uint32_t)sent.out[6] << 8 | sent.out[7]);
}

/* one machine cannot take the seats by varying its source port: it holds at most NET_SEATS_PER_IP */
static void test_seats_per_machine(void)
{
    Host h;
    host_open(&h);
    h.params[0x40] = 16;   /* room for many */
    for (int port = 1; port <= NET_SEATS_PER_IP; port++) CHECK_EQ_INT(joined_as(&h, 20, 1, port), 1);
    CHECK_EQ_INT(joined_as(&h, 20, 1, NET_SEATS_PER_IP + 1), -3);   /* one more from the same machine: denied */
    CHECK_EQ_INT(joined_as(&h, 20, 1, 1), 1);                       /* a seat it already holds is answered again */
    CHECK_EQ_INT(joined_as(&h, 20, 2, 1), 1);                       /* another machine is not kept out */
    host_close(&h);
}

static void test_seats_on_loopback_are_not_capped(void)
{
    Host h;
    host_open(&h);
    h.params[0x40] = 16;
    for (int port = 1; port <= NET_SEATS_PER_IP + 3; port++) CHECK_EQ_INT(joined_as(&h, 127, 0, port), 1);   /* the walks run every player on this machine */
    host_close(&h);
}

/* new seats are given at a bounded rate: a flood of joins from many machines cannot fill the table before the host's screen is read; a joiner that was not answered sends again (every 0.1 s for 2 s) and is let in when the bucket has refilled; one already seated is always answered */
static void test_join_rate(void)
{
    Host h;
    NetAskLimit asks;
    NetAskBucket joins;
    int32_t now = 5000;
    host_limited(&h, &asks, &now);
    h.params[0x40] = 32;
    memset(&joins, 0, sizeof joins), h.serve.joins = &joins;
    int answered = 0;
    for (int machine = 1; machine <= 20; machine++) answered += joined_as(&h, 20, machine, 1) != 0;
    CHECK_EQ_INT(answered, NET_JOIN_BURST);                       /* the rest of the flood is not answered, and takes no seat */
    CHECK_EQ_INT(joined_as(&h, 20, 1, 1), 1);                     /* one seated before is answered again with the bucket empty */
    CHECK_EQ_INT(joined_as(&h, 20, 99, 1), 0);                    /* a new one waits ... */
    now += 100 / NET_JOIN_PER_SECOND;                             /* ... for one token */
    CHECK_EQ_INT(joined_as(&h, 20, 99, 1), 1);                    /* its next send is let in: never locked out */
    CHECK_EQ_INT(joined_as(&h, 20, 98, 1), 0);
    now += 100000;
    answered = 0;
    for (int machine = 200; machine < 220; machine++) answered += joined_as(&h, 20, machine, 1) != 0;
    CHECK_EQ_INT(answered, NET_JOIN_BURST);                       /* a long silence fills it up, no more */
    host_close(&h);
}

static void test_leave_from_stranger(void)
{
    Host h;
    host_open(&h);
    h.session.server = NULL;   /* a guest: its server is at `self` */
    h.session.joined = 7, h.session.word_9c = 3;
    arrives(&h, NET_BYE, NULL, 0);
    CHECK_EQ_INT(h.session.joined, 7);
    arrives(&h, NET_KILL, NULL, 0);
    CHECK_EQ_INT(h.session.joined, 7);
    memcpy(h.peer, h.self, sizeof h.peer);
    arrives(&h, NET_BYE, NULL, 0);
    CHECK_EQ_INT(h.session.joined, 0);
    host_close(&h);
}

/* a player's record is answered to whoever asks, but not where that player is: the address at its start goes out as zeros, the names as they are */
static void test_player_get_address(void)
{
    static const uint8_t zeros[NET_ADDRESS];
    Host h;
    host_open(&h);
    h.server.players = 1;
    memset(h.entries, 0x5a, NET_PLAYER_SEEN);
    memset(h.self, 0x33, sizeof h.self);
    uint8_t ask[8] = { 0 };
    for (int own = 0; own <= 1; own++) {
        if (own) memset(ask + 4, 0xff, 4);   /* -1: the server's own record */
        arrives(&h, NET_PLAYER_GET, ask, sizeof ask);
        CHECK_EQ_INT(sent.message, NET_PLAYER_INFO);
        CHECK_EQ_INT(sent.size, 8 + NET_PLAYER_SEEN);
        CHECK_MEM(sent.out + 8, zeros, NET_ADDRESS);
        if (!own) CHECK_EQ_INT(sent.out[8 + NET_ADDRESS], 0x5a);
    }
    CHECK_EQ_INT(h.entries[0], 0x5a);   /* the server keeps it */
    host_close(&h);
}

/* the receive buffer holds nothing of the message before */
static int receives;
static int dirty;
static int32_t two_receives(void *ctx, uint32_t handle, uint8_t *address, int32_t *message, uint8_t *data, int32_t size)
{
    (void)ctx, (void)handle, (void)address;
    if (receives == 0) memset(data, 0x55, (size_t)size);
    else
        for (int32_t i = 0; i < size; i++) dirty |= data[i] != 0;
    *message = receives++ < 1 ? NET_ACK : 0;
    return 0;
}

static void test_receive_buffer(void)
{
    Host h;
    host_open(&h);
    const NetReceiveOps ops = { .serve = &h.serve, .driver_receive = two_receives };
    net_receive(&ops, &h.session, &h.request);
    CHECK_EQ_INT(receives, 2);
    CHECK_EQ_INT(dirty, 0);
    host_close(&h);
}

/* a sender that never stops: each receive loop ends its turn all the same (a million receives stands for "never") */
enum { NEVER = 1000000 };
static int flood;

static int32_t flood_receive(void *ctx, uint32_t handle, uint8_t *address, int32_t *message, uint8_t *data, int32_t size)
{
    (void)ctx, (void)handle, (void)address, (void)data, (void)size;
    *message = flood++ < NEVER ? NET_ACK : 0;
    return 0;
}

static int flushed;
static void flush_link(void *ctx, uint32_t handle, uint8_t *address, int32_t message, int32_t closing) { (void)ctx, (void)handle, (void)address, (void)message, (void)closing, flushed++; }

static void test_receive_turns(void)
{
    Host h;
    host_open(&h);
    const NetReceiveOps ops = { .serve = &h.serve, .driver_receive = flood_receive };
    flood = 0;
    net_receive(&ops, &h.session, &h.request);
    CHECK_EQ_INT(flood, NET_RECEIVE_TURNS);

    const int32_t level = 0;
    const NetLinkOps link = { .trace_level = &level, .serve = &h.serve, .driver_receive = flood_receive, .driver_link = flush_link };
    NetPacketHandle handle = { .session = &h.session, .address = h.peer };
    uint8_t data[16];
    flood = 0, flushed = 0;
    CHECK_EQ_INT(net_link_receive(&link, &handle, data, sizeof data), 0);
    CHECK_EQ_INT(flood, NET_RECEIVE_TURNS);
    CHECK_EQ_INT(flushed, 0);   /* what still waits is the next turn's */
    host_close(&h);
}

static int32_t always_ready(void *ctx, NetPacketHandle *h) { return (void)ctx, (void)h, 1; }
static uint32_t junk_read(void *ctx, NetPacketHandle *h, uint8_t *to, uint32_t size)
{
    (void)ctx, (void)h, (void)size;
    if (flood >= NEVER) return 0;
    flood++, memset(to, 0, 4);
    return 4;
}

static void test_packet_turns(void)
{
    const NetDriver driver = { .ready = always_ready, .read = junk_read, .flags = NET_DRIVER_SINGLE };
    uint8_t *buffer = filled(0x100, 0);
    NetPacketHandle handle = { .open = 1, .word_4 = 1 };
    NetPacketConn c = { .link = &handle, .driver = &driver, .word_38 = 1, .recv = buffer, .recv_size = 0x100 };
    const NetPacketRecvOps ops = { 0 };
    flood = 0;
    net_packet_poll(&ops, &c);
    CHECK(flood <= NET_RECEIVE_TURNS + 1);
    free(buffer);
}

/* --- a race's players asked, from a host that says it has all 32 and takes its time --- */

typedef struct Slow {
    NetSession session;
    int32_t clock, per_reply, asked;
    uint8_t server_address[NET_ADDRESS], self[NET_RECORD];
} Slow;

static int32_t slow_clock(void *ctx) { return ((Slow *)ctx)->clock; }
static void slow_service(void *ctx) { ((Slow *)ctx)->clock++; }
static int32_t slow_send(void *ctx, uint32_t handle, uint8_t *address, int32_t message, uint8_t *out, int32_t size)
{
    Slow *const s = ctx;
    (void)handle, (void)address, (void)out, (void)size;
    s->asked += message == NET_PLAYER_GET;
    s->clock += s->per_reply;
    s->session.request->players = 0xffffffffu;
    s->session.request->answered = 1;
    return 1;
}
static int32_t slow_main(void *ctx, uint32_t thread) { return (void)ctx, (void)thread, 1; }

static void ask_players(Slow *s, int32_t per_reply)
{
    static const int32_t timeout = 100, trace = 0, resend = 1;
    int32_t id = 1, deadline = 0;
    memset(s, 0, sizeof *s);
    s->per_reply = per_reply;
    s->session.address = s->server_address, s->session.self = s->self;
    const NetClockOps clock = { s, slow_clock };
    const NetWaitOps wait = { s, slow_service };
    const NetCheckOps check = { .main_thread = slow_main };
    const NetEqualOps equal = { 0 };
    const NetRequestOps request = { .ctx = s, .clock = &clock, .wait = &wait, .wait_clock = &s->clock, .next_id = &id, .deadline = &deadline,
                                    .trace_level = &trace, .resend = &resend, .driver_send = slow_send };
    const NetPlayersOps ops = { .check = &check, .equal = &equal, .request = &request, .timeout = &timeout };
    const NetCheck c = { 0, 0 };
    uint8_t address[NET_ADDRESS] = { 1 };
    const NetPlayerCallback cb = { 0 };
    net_get_players(&ops, &c, &s->session, address, &cb);
}

static void test_players_of_a_slow_host(void)
{
    Slow s;
    ask_players(&s, 1);
    CHECK_EQ_INT(s.asked, NET_PLAYERS_MOST_ASKED);   /* port guard: a race has no more, whatever the host says */
    ask_players(&s, 190);
    CHECK(s.asked <= 3);
    CHECK(s.clock <= 600);                           /* and the whole list has its time: the menu waits for it */
}

/* --- the menu's lists --- */

static void test_player_list(void)
{
    uint8_t *list = filled(RACE_NET_PLAYERS_BYTES, 0xee), *record = filled(NET_RECORD, 'A');
    RaceNetPlayers p = { 0, list, 0 };
    for (int i = 0; i < 33; i++) race_net_player_found(&p, NULL, record, 0);
    CHECK_EQ_INT(p.count, 8);
    for (int i = 0; i < 8; i++) {
        const uint8_t *e = list + i * RACE_NET_PLAYER_SIZE;
        CHECK(memchr(e, 0, RACE_NET_PLAYER_TEXT) != NULL);
        CHECK(memchr(e + RACE_NET_PLAYER_TEXT, 0, RACE_NET_PLAYER_SELF - RACE_NET_PLAYER_TEXT) != NULL);
    }
    record[RACE_NET_PLAYER_TEXT] = 'V';   /* port: the viewers are not listed, but counted: the Multiplayer screen asks for room */
    for (int i = 0; i < 5; i++) race_net_player_found(&p, NULL, record, 0);
    CHECK_EQ_INT(p.count, 8);
    CHECK_EQ_INT(p.viewers, 5);
    free(list), free(record);
}

static int32_t never_same(void *ctx, NetSession *s, const uint8_t *a, const uint8_t *b) { return (void)ctx, (void)s, (void)a, (void)b, 0; }

static void test_game_list(void)
{
    uint8_t *list = filled(RACE_NET_GAMES_BYTES, 0xee), *info = filled(0x44, 'A'), *address = filled(RACE_NET_GAME_ADDRESS_BYTES, 1);
    RaceNetGames games = { 0, list };
    const RaceNetGamesOps ops = { .same = never_same };
    const RaceNetGamesFound found = { &ops, &games };
    for (int i = 0; i < 25; i++) race_net_game_found((void *)&found, NULL, info, 1, address);
    CHECK_EQ_INT(games.count, RACE_NET_GAMES_MOST);
    for (int i = 0; i < RACE_NET_GAMES_MOST; i++) {
        const uint8_t *e = list + i * RACE_NET_GAME_SIZE;
        CHECK(memchr(e, 0, RACE_NET_GAME_TEXT) != NULL);
        CHECK(memchr(e + RACE_NET_GAME_TEXT, 0, RACE_NET_GAME_INFO - RACE_NET_GAME_TEXT) != NULL);
    }
    free(list), free(info), free(address);
}

/* --- names and states --- */

static void test_join_names(void)
{
    RaceNetQueue *q = calloc(1, sizeof *q);
    uint8_t *name = filled(0x14, 'A'), *link = filled(RACE_NET_NAME, 2);   /* a name's field with no end */
    race_net_queue_push(q, name, 0x0102, link);
    CHECK(memchr(q->asks[0], 0, RACE_NET_TAG) != NULL);
    CHECK_EQ_INT(q->asks[0][RACE_NET_ASK_VIEWER], 2);
    CHECK_EQ_INT(q->asks[0][RACE_NET_ASK_VIEWER + 1], 1);
    CHECK_EQ_INT(q->asks[1][0], 0);
    free(q), free(name), free(link);
}

static void no_lock(void *ctx, uint32_t lock) { (void)ctx, (void)lock; }

static void test_state_in(void)
{
    uint8_t *data = filled(RACE_NET_STATE, 'l'), *in = filled(RACE_NET_STATE, 0);
    RaceNetStateIn s = { 0, in, 0 };
    const RaceNetLockOps ops = { NULL, no_lock, no_lock };
    race_net_on_state(&ops, &s, data);
    for (int i = 0; i < RACE_NET_PLAYERS + RACE_NET_VIEWERS; i++) CHECK_EQ_INT(in[RACE_NET_AT_NAMES + i * RACE_NET_TAG + RACE_NET_TAG - 1], 0);
    const int humans = (int16_t)(in[RACE_NET_AT_HUMANS] | in[RACE_NET_AT_HUMANS + 1] << 8);
    const int others = (int16_t)(in[RACE_NET_AT_OTHERS] | in[RACE_NET_AT_OTHERS + 1] << 8);
    CHECK(humans >= 0 && humans <= RACE_NET_PLAYERS);
    CHECK(others >= 0 && others <= RACE_NET_VIEWERS);
    free(data), free(in);
}

static void test_hello_name(void)
{
    uint8_t *data = filled(RACE_NET_HELLO, 'A'), *state = filled(RACE_NET_STATE, 0xee), *tags = filled(RACE_NET_TAGS, 0xee);
    data[2] = 1, data[3] = 0;
    RaceNetHelloIn h = { .unknown_4fbb0c = 0, .state = state, .tags = tags };
    race_net_on_hello(&h, data);
    CHECK_EQ_INT(state[RACE_NET_AT_NAMES + RACE_NET_TAG - 1], 0);
    h.unknown_4fbb0c = 2, data[2] = 0;
    race_net_on_hello(&h, data);
    CHECK_EQ_INT(tags[RACE_NET_TAG - 1], 0);
    free(data), free(state), free(tags);
}

static void no_send(void *ctx, uint32_t link, const uint8_t *data, int32_t size) { (void)ctx, (void)link, (void)data, (void)size; }

static void test_chat(void)
{
    uint8_t *data = filled(RACE_NET_CHAT, 'A'), *lines = filled(RACE_NET_CHAT_LINES * RACE_NET_CHAT_LINE, 0);
    RaceNetChatIn c = { .lines = lines };
    const RaceNetChatOps ops = { NULL, no_send, no_lock, no_lock };
    race_net_on_chat(&ops, &c, 0, data);
    CHECK_EQ_INT((int)strlen((const char *)lines), RACE_NET_CHAT_TEXT - RACE_NET_CHAT_NAME - 1);
    CHECK(strlen((const char *)lines + RACE_NET_CHAT_LINE) < RACE_NET_CHAT_MORE);
    free(data), free(lines);
}

static void no_op(void *ctx) { (void)ctx; }

static void test_settings(void)
{
    uint8_t state[RACE_NET_STATE] = { 0 }, in[RACE_NET_STATE] = { 0 }, settings[RACE_NET_SETTINGS] = { 0 };
    int16_t cars[9] = { 0 }, others[8] = { 0 };
    const RaceNetSyncOps ops = { NULL, no_op, no_lock, no_lock, no_op, no_send, no_op };
    static const struct { int at, value; } wrong[] = { { RACE_NET_SET_TYPE, 0x7fff }, { RACE_NET_SET_TYPE, -1 }, { RACE_NET_SET_524E9D, 12 }, { RACE_NET_SET_524E9D, -1 } };
    for (size_t i = 0; i < sizeof wrong / sizeof wrong[0]; i++) {
        memset(settings, 0, sizeof settings);
        settings[wrong[i].at] = (uint8_t)wrong[i].value, settings[wrong[i].at + 1] = (uint8_t)((uint16_t)wrong[i].value >> 8);
        RaceNetSync s = { .play = 1, .unknown_50a5ba = 1, .state = state, .in = in, .settings = settings, .race_type = 1, .unknown_524e9d = 2,
                          .unknown_524e8b = cars, .unknown_52b2b4 = others };
        race_net_sync(&ops, &s);
        CHECK_EQ_INT(s.race_type, 1);
        CHECK_EQ_INT(s.unknown_524e9d, 2);
    }
}

static void put_word(uint8_t *at, int value) { at[0] = (uint8_t)value, at[1] = (uint8_t)((uint16_t)value >> 8); }
static int word_of(const uint8_t *at) { return (int16_t)(at[0] | at[1] << 8); }

/* "your slot" indexes the players' records (0x95 apiece) once the race ends */
static void test_state_slot(void)
{
    static const struct { int to, taken; } cases[] = { { 0, 0 }, { 1, 1 }, { 7, 7 }, { 8, 0 }, { -1, 0 }, { 0x7fff, 0 }, { -32768, 0 } };
    for (size_t i = 0; i < sizeof cases / sizeof cases[0]; i++) {
        uint8_t data[RACE_NET_STATE] = { 0 }, in[RACE_NET_STATE] = { 0 };
        put_word(data + RACE_NET_AT_HUMANS, 8), put_word(data + RACE_NET_AT_TO, cases[i].to);
        RaceNetStateIn s = { 0, in, 0 };
        const RaceNetLockOps ops = { NULL, no_lock, no_lock };
        race_net_on_state(&ops, &s, data);
        CHECK_EQ_INT(word_of(in + RACE_NET_AT_TO), cases[i].taken);
    }
    /* a slot with no human in it is not this guest's */
    uint8_t data[RACE_NET_STATE] = { 0 }, in[RACE_NET_STATE] = { 0 };
    put_word(data + RACE_NET_AT_HUMANS, 2), put_word(data + RACE_NET_AT_TO, 5);
    RaceNetStateIn s = { 0, in, 0 };
    const RaceNetLockOps ops = { NULL, no_lock, no_lock };
    race_net_on_state(&ops, &s, data);
    CHECK_EQ_INT(word_of(in + RACE_NET_AT_TO), 0);
}

/* the host's difficulty and laps index the records: settings with one out of range are not taken */
static void test_settings_difficulty_laps(void)
{
    static const struct { int at, value; } wrong[] = { { RACE_NET_SET_524EA3, 3 }, { RACE_NET_SET_524EA3, -1 }, { RACE_NET_SET_524EA3, 0x7fff },
                                                       { RACE_NET_SET_524EA1, -1 }, { RACE_NET_SET_524EA1, 100 }, { RACE_NET_SET_524EA1, 0x7fff } };
    const RaceNetSyncOps ops = { NULL, no_op, no_lock, no_lock, no_op, no_send, no_op };
    for (size_t i = 0; i < sizeof wrong / sizeof wrong[0] + 1; i++) {
        uint8_t state[RACE_NET_STATE] = { 0 }, in[RACE_NET_STATE] = { 0 }, settings[RACE_NET_SETTINGS] = { 0 };
        int16_t cars[9] = { 0 }, others[8] = { 0 };
        const int good = i == sizeof wrong / sizeof wrong[0];
        if (good) put_word(settings + RACE_NET_SET_524EA3, 2), put_word(settings + RACE_NET_SET_524EA1, 99);
        else put_word(settings + wrong[i].at, wrong[i].value);
        RaceNetSync s = { .play = 1, .unknown_50a5ba = 1, .state = state, .in = in, .settings = settings, .unknown_524ea1 = 4, .unknown_524ea3 = 1,
                          .unknown_524e8b = cars, .unknown_52b2b4 = others };
        race_net_sync(&ops, &s);
        CHECK_EQ_INT(s.unknown_524ea1, good ? 99 : 4);
        CHECK_EQ_INT(s.unknown_524ea3, good ? 2 : 1);
    }
}

/* each slot's car: an original (0..11), else car 0, in the host's settings and in a guest's choice. An added car's number (16..79) says
 * nothing of which car it is on another machine */
static void test_slot_cars(void)
{
    static const int sent_car[8] = { 5, 11, 16, 79, 12, 80, -1, 0x7fff }, taken[8] = { 5, 11, 0, 0, 0, 0, 0, 0 };
    const RaceNetSyncOps ops = { NULL, no_op, no_lock, no_lock, no_op, no_send, no_op };
    uint8_t state[RACE_NET_STATE] = { 0 }, in[RACE_NET_STATE] = { 0 }, settings[RACE_NET_SETTINGS] = { 0 };
    int16_t cars[9] = { 0 }, others[8] = { 0 };
    for (int i = 0; i < 8; i++) put_word(settings + RACE_NET_SET_CARS + 2 * i, sent_car[i]);
    RaceNetSync s = { .play = 1, .unknown_50a5ba = 1, .state = state, .in = in, .settings = settings, .unknown_524e8b = cars, .unknown_52b2b4 = others };
    race_net_sync(&ops, &s);
    for (int i = 0; i < 8; i++) CHECK_EQ_INT(cars[1 + i], taken[i]);
}

static int16_t slot_three(void *ctx, uint32_t link) { return (void)ctx, (void)link, 3; }

static void test_guest_car_choice(void)
{
    uint8_t settings[RACE_NET_SETTINGS] = { 0 }, data[RACE_NET_CHOICE] = { 0 };
    int32_t came[RACE_NET_WORDS_4F8138] = { 0 };
    put_word(data + 2, 0x7fff);
    RaceNetSettingsIn s = { .host = 1, .settings = settings, .unknown_4f8138 = came };
    const RaceNetSettingsInOps ops = { .lock = no_lock, .unlock = no_lock, .slot_of = slot_three };
    race_net_on_settings(&ops, &s, 1, data);
    CHECK_EQ_INT(word_of(settings + RACE_NET_SET_CARS + 6), 0);
}

static void no_deadline(void *ctx, int32_t ticks) { (void)ctx, (void)ticks; }
static int32_t no_step(void *ctx) { return (void)ctx, 0; }
static void no_names(void *ctx, int32_t humans) { (void)ctx, (void)humans; }

/* the setup's records: a name is at most 8 characters and ended, in the menus' names and in the record the race copies its entry from */
static void test_setup_names(void)
{
    uint8_t *records = filled(8 * RACE_NET_INFO, 'A'), *names = filled(8 * RACE_NET_MENU_NAME, 0xee);
    int16_t flags[2] = { 0, 1 };
    RaceNetSetupWait w = { .play = 1, .flags_a = flags, .humans = 8, .records = records, .names = names };
    const RaceNetSetupWaitOps ops = { NULL, no_deadline, no_step, no_names };
    race_net_wait_setup(&ops, &w);
    for (int i = 0; i < 8; i++) {
        CHECK_EQ_INT(records[i * RACE_NET_INFO + 2 + 8], 0);
        CHECK_EQ_INT(names[i * RACE_NET_MENU_NAME + 8], 0);
        CHECK_EQ_INT(names[i * RACE_NET_MENU_NAME + 9], 0xee);
    }
    free(records), free(names);
}

typedef struct {
    int handled;
} Taken;

static void took(void *ctx, int16_t kind, uint32_t link, const uint8_t *data, int32_t size)
{
    (void)kind, (void)link, (void)data, (void)size;
    ((Taken *)ctx)->handled++;
}

static void no_bug(void *ctx, uint32_t text, int32_t kind, uint32_t link) { (void)ctx, (void)text, (void)kind, (void)link; }

static int handled(int kind, int host, int32_t size)
{
    Taken t = { 0 };
    const RaceNetReceiveOps ops = { &t, took, no_bug };
    uint8_t *data = filled((size_t)size, 0);
    if (size >= 2) put_word(data, kind);
    race_net_receive(&ops, 0, (int16_t)host, 1, data, size);
    free(data);
    return t.handled;
}

/* each kind is handled only whole, as its handler reads it, and only on the side that is sent it: a game's setup and its state come from the host */
static void test_message_sizes(void)
{
    static const struct { int kind, host, guest; } least[] = {   /* the fewest bytes; 0: not taken on that side */
        { 0, 0x4b, 0x4b }, { 1, 0, 2 }, { 2, 4, 4 }, { 3, 8, 8 }, { 4, 4, 4 }, { 5, 4, 4 },
        { 6, 0xdf, 0xdf }, { 7, 6, 0x4e }, { 8, 0, 0x74 }, { 10, 0x12, 0x12 } };
    for (size_t i = 0; i < sizeof least / sizeof least[0]; i++) {
        for (int host = 0; host < 2; host++) {
            const int n = host ? least[i].host : least[i].guest;
            if (n == 0) {
                CHECK_EQ_INT(handled(least[i].kind, host, 0x118), 0);
                continue;
            }
            CHECK_EQ_INT(handled(least[i].kind, host, n), 1);
            CHECK_EQ_INT(handled(least[i].kind, host, n - 1), 0);
        }
    }
    CHECK_EQ_INT(handled(0, 1, 0), 0);
    CHECK_EQ_INT(handled(0, 1, 1), 0);
}

/* the link goes while the guest waits */
static int32_t link_goes(void *ctx)
{
    ((RaceNetSetupWait *)ctx)->play = 0;
    return 0;
}

/* the setup's records: a car is an original, else car 0 (an added car's number too) */
static void test_setup_cars(void)
{
    static const int32_t sent_car[8] = { 11, 16, 79, 80, 12, -1, 0x10005, 0x7fffffff }, taken[8] = { 11, 0, 0, 0, 0, 0, 0, 0 };
    for (int leaving = 0; leaving < 2; leaving++) {
        uint8_t *records = filled(8 * RACE_NET_INFO, 0), *names = filled(8 * RACE_NET_MENU_NAME, 0);
        for (int i = 0; i < 8; i++) memcpy(records + i * RACE_NET_INFO + 2 + offsetof(RaceEntry, car), &sent_car[i], 4);
        int16_t flags[2] = { 0, 0 };
        flags[RACE_NET_SETUP_FLAG] = (int16_t)!leaving;
        RaceNetSetupWait w = { .play = 1, .flags_a = flags, .humans = 8, .records = records, .names = names };
        const RaceNetSetupWaitOps ops = { &w, no_deadline, leaving ? link_goes : no_step, no_names };
        race_net_wait_setup(&ops, &w);
        for (int i = 0; i < 8; i++) {
            int32_t car;
            memcpy(&car, records + i * RACE_NET_INFO + 2 + offsetof(RaceEntry, car), 4);
            CHECK_EQ_INT(car, taken[i]);
        }
        free(records), free(names);
    }
}

int main(void)
{
    test_message_sizes();
    test_setup_cars();
    test_receive_turns();
    test_packet_turns();
    test_player_get_index();
    test_player_get_address();
    test_short_messages();
    test_players_ask_size();
    test_player_get_budget();
    test_player_get_budget_in_all();
    test_player_get_budget_lists();
    test_game_info_budget();
    test_seats_per_machine();
    test_join_rate();
    test_seats_on_loopback_are_not_capped();
    test_game_info_unlimited_without_budget();
    test_leave_from_stranger();
    test_receive_buffer();
    test_player_list();
    test_players_of_a_slow_host();
    test_game_list();
    test_join_names();
    test_state_in();
    test_hello_name();
    test_chat();
    test_settings();
    test_state_slot();
    test_settings_difficulty_laps();
    test_slot_cars();
    test_guest_car_choice();
    test_setup_names();
    return TEST_REPORT();
}
