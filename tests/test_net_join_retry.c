/* A join that fails after the host took it leaves the session: the guest's link_connect, over the loopback, against a host transport in
 * the same process. Before, the guest's session stayed joined: the next try of that race returned at once, the host was not asked, and the
 * guest waited for a link the host would never open. */
#define _POSIX_C_SOURCE 200809L
#include "game/frontend/link_central.h"
#include "game/frontend/link_sync.h"
#include "game/frontend/menu_glue.h"
#include "game/net/net_protocol.h"
#include "game/net/net_server.h"
#include "game/platform/platform.h"
#include "game/race/session_rules.h"
#include "game/sys/timer.h"

#include "tests/test.h"

#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static NetRuntime host;
static NetSessionRecord hs;
static int asked;                       /* the joins the host was asked for */
static enum { LINK_FAILS, GIVEN_UP_WAITING } way;
static int esc_held;                    /* the reads of Esc that find it down */

static uint32_t ticks(void *ctx)
{
    (void)ctx;
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (uint32_t)(t.tv_sec * 100 + t.tv_nsec / 10000000);
}

/* --- the executable's words and calls link_session.c makes --- */

LinkGame link_game;
MenuWords menu_words;
char frontend_player_name[32] = "guest";

void link_service(void)
{
    const struct timespec pause = { 0, 1000000 };
    nanosleep(&pause, NULL);
    net_runtime_service(&host);
    net_runtime_service(&link_game.rt);
}

/* the link to the host: refused, or taken and then the wait for the host's state given up (a link that went: 0052b314) */
int32_t link_join(const RaceNetLink *entry)
{
    (void)entry;
    if (way == LINK_FAILS) return 0;
    menu_words.link_lost = 1;
    return 1;
}

const char *link_text(uint32_t at) { return (void)at, ""; }
void glue_banner_wait(void *ctx, const char *text, int32_t time) { (void)ctx, (void)text, (void)time; }
void link_central_left_forget(void) {}
void link_mode_left(void) {}
int link_protocol(void) { return NET_PROTOCOL; }
void link_entries_sync(void) {}
void link_shut_down(void) { net_runtime_shutdown(&link_game.rt); }
void link_forget(const uint8_t *name) { (void)name; }
int link_index(uint32_t link) { return (void)link, -1; }
void link_close_entry(uint32_t link) { (void)link; }
void link_rules_compose(const uint8_t *records, int humans, SessionRules *out) { (void)records, (void)humans, memset(out, 0, sizeof *out); }

static int32_t runtime_yield_none(void *ctx, int32_t fn, NetSession *s, uint8_t *record)
{
    (void)ctx, (void)fn, (void)s, (void)record;
    asked++;
    return 1;
}

static void yield(void *ctx) { (void)ctx, link_service(); }

/* the platform under the game's library: no files, no keys, the transport's own clock */
bool platform_key_down(int scancode) { return (void)scancode, esc_held > 0 && esc_held-- > 0; }
uint8_t *platform_read_file(const char *path, size_t *size) { return (void)path, (void)size, NULL; }
uint8_t *platform_read_user_file(const char *name, size_t *size) { return (void)name, (void)size, NULL; }
bool platform_write_user_file(const char *name, const uint8_t *data, size_t size) { return (void)name, (void)data, (void)size, false; }
void platform_free_file(uint8_t *data) { free(data); }
uint32_t timer_ticks(void) { return ticks(NULL); }

static const uint8_t GUID[NET_GUID] = "TNFS link test!";

static void test_the_retry_asks_the_host_again(void)
{
    memset(&menu_words, 0, sizeof menu_words);
    memset(&link_game, 0, sizeof link_game);
    asked = 0;

    net_runtime_init(&host, 0, NULL, NULL, ticks);
    host.yield = yield, host.accept = runtime_yield_none;
    CHECK_EQ_INT(net_runtime_init_service(&host, &hs, GUID, "host", "host"), 1);
    uint8_t params[NET_GAME_PARAMS] = "race";
    params[0x40] = 4;
    CHECK_EQ_INT(net_runtime_new_game(&host, &hs.s, params, "", 0x442ec0), 1);

    net_runtime_init(&link_game.rt, 0, NULL, NULL, ticks);
    link_game.rt.yield = yield;
    CHECK_EQ_INT(net_runtime_init_service(&link_game.rt, &link_game.session, GUID, "Play", "guest"), 1);

    uint8_t address[NET_ADDRESS];
    memcpy(address, hs.s.self, NET_ADDRESS);
    for (int attempt = 1; attempt <= 2; attempt++) {
        CHECK_EQ_INT(link_connect(address), 0);
        CHECK_EQ_INT(link_connect_cancelled(), 0);               /* nobody backed out */
        for (int i = 0; i < 50; i++) link_service();
        CHECK_EQ_INT(asked, attempt);                            /* the host is asked each time */
        CHECK_EQ_INT(link_game.session.s.joined, 0);             /* and left again */
        CHECK_EQ_INT(net_bit_count(hs.s.server->players), 0);    /* with no seat kept for the guest */
    }

    esc_held = 6;                                                /* the player backs out */
    CHECK_EQ_INT(link_connect(address), 0);
    CHECK_EQ_INT(link_connect_cancelled(), 1);
    esc_held = 0;

    net_runtime_shutdown(&link_game.rt);
    net_runtime_shutdown(&host);
    net_runtime_kill_service(&link_game.rt, &link_game.session.s);
    net_runtime_kill_service(&host, &hs.s);
}

int main(void)
{
    setenv("TNFS_NET_LOOPBACK", "1", 1);   /* this machine alone */
    way = LINK_FAILS;
    test_the_retry_asks_the_host_again();
    way = GIVEN_UP_WAITING;
    test_the_retry_asks_the_host_again();
    return TEST_REPORT();
}
