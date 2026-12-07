/* CONNECT on the Join a race and Watch a race screens (game/frontend/join_connect.c): the typed host's race is found in the games list and
 * picked, or why not is said: no answer in time, another version, or the player gave up. */
#include "game/frontend/join_connect.h"
#include "game/net/net_protocol.h"

#include "tests/test.h"

#include <stdio.h>
#include <string.h>

typedef struct Fake {
    uint32_t clock;
    RaceNetGames games;
    uint8_t list[RACE_NET_GAMES_BYTES];
    int asks, reads, cancel_at_read;
    uint32_t host_after;      /* the clock at which the host's race is listed */
    int host_protocol;
    char asked[64];
} Fake;

static Fake F;

static const uint8_t HOST[6] = { 203, 0, 113, 7, 0x25, 0x08 };    /* 203.0.113.7:9480 */
static const uint8_t OTHER[6] = { 192, 168, 1, 20, 0x3a, 0x98 };  /* 192.168.1.20:15000 */

static void add_game(const char *name, const uint8_t address[6], int protocol)
{
    uint8_t *const e = F.list + F.games.count * RACE_NET_GAME_SIZE;
    snprintf((char *)e, 32, "%s", name);
    memcpy(e + RACE_NET_GAME_ADDRESS, address, 6);
    net_protocol_put(e + NET_PROTOCOL_IN_GAME, protocol);
    F.games.count++;
}

static void ask(void *c, const char *line) { (void)c; F.asks++; snprintf(F.asked, sizeof F.asked, "%s", line); }

static RaceNetGames *games(void *c, int32_t timeout)
{
    (void)c, (void)timeout;
    F.reads++;
    F.clock += 20;
    F.games.count = 0;
    add_game("Lan Racer", OTHER, NET_PROTOCOL);
    if (F.host_after != 0 && F.clock >= F.host_after) add_game("Far Host", HOST, F.host_protocol);
    return &F.games;
}

static uint32_t now(void *c) { (void)c; return F.clock; }
static int cancelled(void *c) { (void)c; return F.cancel_at_read != 0 && F.reads >= F.cancel_at_read; }

/* the test's own: "203.0.113.7:9480" with a key or not is HOST */
static int is_host(const char *line, const uint8_t *address)
{
    return strncmp(line, "203.0.113.7:9480", 16) == 0 && (line[16] == '\0' || line[16] == '#') && memcmp(address, HOST, 6) == 0;
}

static const JoinConnectOps OPS = { ask, games, now, cancelled, is_host, NULL };

static void reset(uint32_t host_after, int protocol)
{
    memset(&F, 0, sizeof F);
    F.games.list = F.list;
    F.clock = 5000;
    F.host_after = host_after;
    F.host_protocol = protocol;
}

static void test_found(void)
{
    reset(5300, NET_PROTOCOL);
    NetPick pick;
    memset(&pick, 0x55, sizeof pick);
    CHECK_EQ_INT(join_connect("203.0.113.7:9480#K7QM-2FXD-9RTA-HC4P", NET_PROTOCOL, &OPS, &pick), JOIN_CONNECT_FOUND);
    CHECK_EQ_INT(F.asks, 1);
    CHECK(strcmp(F.asked, "203.0.113.7:9480#K7QM-2FXD-9RTA-HC4P") == 0);
    CHECK_MEM(pick.address, HOST, 6);
    CHECK(strcmp(pick.name, "Far Host") == 0);   /* the host's race, not the LAN one listed first */
}

static void test_found_without_key(void)
{
    reset(5000, NET_PROTOCOL);
    NetPick pick;
    CHECK_EQ_INT(join_connect("203.0.113.7:9480", NET_PROTOCOL, &OPS, &pick), JOIN_CONNECT_FOUND);
    CHECK_MEM(pick.address, HOST, 6);
}

static void test_no_answer(void)
{
    reset(0, NET_PROTOCOL);   /* the host never lists a race */
    NetPick pick;
    CHECK_EQ_INT(join_connect("203.0.113.7:9480", NET_PROTOCOL, &OPS, &pick), JOIN_CONNECT_NO_ANSWER);
    CHECK(F.clock >= 5000 + JOIN_CONNECT_WAIT);   /* it waited the whole time */
    CHECK(F.clock <= 5000 + JOIN_CONNECT_WAIT + 20);
    CHECK_EQ_INT(F.asks, 1);
}

static void test_late_race_too_late(void)
{
    reset(5000 + JOIN_CONNECT_WAIT + 200, NET_PROTOCOL);
    NetPick pick;
    CHECK_EQ_INT(join_connect("203.0.113.7:9480", NET_PROTOCOL, &OPS, &pick), JOIN_CONNECT_NO_ANSWER);
}

static void test_other_version(void)
{
    reset(5100, NET_PROTOCOL + 1);
    NetPick pick;
    CHECK_EQ_INT(join_connect("203.0.113.7:9480", NET_PROTOCOL, &OPS, &pick), JOIN_CONNECT_OTHER_VERSION);
}

static void test_cancelled(void)
{
    reset(0, NET_PROTOCOL);
    F.cancel_at_read = 3;
    NetPick pick;
    CHECK_EQ_INT(join_connect("203.0.113.7:9480", NET_PROTOCOL, &OPS, &pick), JOIN_CONNECT_CANCELLED);
    CHECK(F.reads <= 4);   /* it stopped at once */
}

int main(void)
{
    test_found();
    test_found_without_key();
    test_no_answer();
    test_late_race_too_late();
    test_other_version();
    test_cancelled();
    return TEST_REPORT();
}
