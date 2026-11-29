/* What arrives from the network is taken for no more than it is: short messages, indexes past their table, strings with no end. Every buffer is
 * allocated at the size the game gives it, so AddressSanitizer sees any step past it. */
#include "game/net/net_server.h"
#include "game/race/race_net.h"
#include "game/race/race_net_games.h"
#include "game/race/race_net_players.h"

#include "tests/test.h"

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
            if (messages[i] == NET_PLAYERS_ASK && size == 4) continue;   /* its four bytes are the whole of what is read */
            arrives(&h, messages[i], some, size);
            CHECK_EQ_INT(sent.sent, 0);
        }
    CHECK_EQ_INT(h.server.players, 0);   /* a join cut short adds nobody */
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

/* --- the menu's lists --- */

static void test_player_list(void)
{
    uint8_t *list = filled(RACE_NET_PLAYERS_BYTES, 0xee), *record = filled(NET_RECORD, 'A');
    RaceNetPlayers p = { 0, list };
    for (int i = 0; i < 33; i++) race_net_player_found(&p, NULL, record, 0);
    CHECK_EQ_INT(p.count, 8);
    for (int i = 0; i < 8; i++) {
        const uint8_t *e = list + i * RACE_NET_PLAYER_SIZE;
        CHECK(memchr(e, 0, RACE_NET_PLAYER_TEXT) != NULL);
        CHECK(memchr(e + RACE_NET_PLAYER_TEXT, 0, RACE_NET_PLAYER_SELF - RACE_NET_PLAYER_TEXT) != NULL);
    }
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

int main(void)
{
    test_player_get_index();
    test_player_get_address();
    test_short_messages();
    test_leave_from_stranger();
    test_receive_buffer();
    test_player_list();
    test_game_list();
    test_join_names();
    test_state_in();
    test_hello_name();
    test_chat();
    test_settings();
    return TEST_REPORT();
}
