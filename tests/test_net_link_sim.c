/* The link game, machine against machine, on the in-memory network (tests/support/link_sim.h): the executable's link files run as the menus call them, one
 * thread per machine and one baton, on one clock. Each scenario stands for a run of tools/link_loopback.sh that is not run any more. */
#include "tests/support/link_sim.h"

#include "game/frontend/link_central.h"
#include "game/frontend/link_game.h"
#include "game/frontend/link_sync.h"
#include "game/frontend/menu_glue.h"
#include "game/frontend/frontend.h"
#include "game/race/race_net_games.h"

#include "tests/test.h"

#include <stdio.h>
#include <string.h>

enum { HOST = 1, GUEST = 2, GUEST2 = 3, LATE = 4 };

static const char *const HOST_ADDRESS[] = { "10.0.0.1:9495", NULL };

/* --- the menus' calls --- */

/* Host a race: the LAN's, as menu_glue_network.c's host_open */
static void host_race(void)
{
    link_game_init(LINK_SIM_PORT, NULL);
    link_game_host_mode(0, NULL);
    if (link_games(0) == NULL) {
        link_sim_mark("host_failed");
        return;
    }
    link_picked_name("");
    link_sim_mark(link_host(frontend_player_name) != 0 ? "hosted" : "host_failed");
}

/* Join a race: the games box's search for the host's address, then the pick's connect, as join_race */
static int join_race(void)
{
    link_game_init(LINK_SIM_PORT, HOST_ADDRESS);
    if (link_games(0) == NULL) {
        link_sim_mark("no_network");
        return 0;
    }
    const RaceNetGames *g = NULL;
    for (int tries = 0; tries < 10 && (g == NULL || g->count == 0); tries++) g = link_games(100);
    if (g == NULL || g->count == 0) {
        link_sim_mark("no_game");
        return 0;
    }
    uint8_t address[RACE_NET_GAME_ADDRESS_BYTES];
    memcpy(address, g->list + RACE_NET_GAME_ADDRESS, sizeof address);
    link_picked_name((const char *)g->list);
    const int32_t in = link_connect(address);
    link_picked_name("");
    link_sim_mark(in != 0 ? "joined" : "no_answer");
    return in != 0;
}

/* Control Central: its settings bound to the link, its loop's service (cg_net_service, cg_deadline_passed) until `leave` says so or the game is lost */
typedef struct {
    int16_t race_type, track, laps, difficulty, net_car, nomercy, tournament, player_car, other_car[8];
    int32_t variant_m, variant_r;
} Central;

static void central(int (*leave)(void), int humans_marked)
{
    Central c = { 0 };
    const LinkMenu menu = { &c.race_type, &c.track, &c.laps, &c.difficulty, &c.net_car, &c.nomercy, &c.tournament, &c.player_car, c.other_car,
                            &c.variant_m, &c.variant_r };
    link_central_bind(&menu);
    link_sim_mark("central");
    int16_t humans = 0;
    while (menu_words.link_lost == 0 && (leave == NULL || !leave())) {
        link_sync();
        link_service();
        if (humans_marked && link_humans() != humans) humans = link_humans(), link_sim_mark("humans=%d", humans);
    }
    link_central_bind(NULL);
    if (menu_words.link_lost != 0) link_sim_mark("lost");
}

/* --- the scripts --- */

static void host_waits(void *ctx)
{
    (void)ctx;
    host_race();
    central(NULL, 1);
}

static void guest_joins(void *ctx)
{
    (void)ctx;
    if (join_race()) central(NULL, 1);
}

static int host_and_guest_in(void *ctx)
{
    (void)ctx;
    return (link_sim_marked(HOST, "humans=2") && link_sim_marked(GUEST, "central")) || link_sim_marked(GUEST, "no_") > 0;
}

/* --- the scenarios --- */

/* a guest joins a host's game */
static uint64_t join_once(uint64_t seed)
{
    link_sim_start(seed, (NetMemFaults){ 0 });
    link_sim_spawn(HOST, "Host", host_waits, NULL);
    link_sim_spawn(GUEST, "Guest", guest_joins, NULL);
    const int ran = link_sim_run(host_and_guest_in, NULL, 60000);
    CHECK(ran);
    CHECK(link_sim_marked(HOST, "hosted") == 1);
    CHECK(link_sim_marked(GUEST, "joined") == 1);
    if (!ran || link_sim_marked(GUEST, "joined") != 1) link_sim_print(HOST), link_sim_print(GUEST);
    const uint64_t h = link_sim_hash();
    link_sim_stop();
    return h;
}

/* the same seed twice, the same run; another seed, another */
static void test_determinism(void)
{
    const uint64_t a = join_once(1), b = join_once(1), c = join_once(2);
    CHECK(a == b);
    CHECK(a != c);
}

int main(void)
{
    test_determinism();
    return TEST_REPORT_GATE("net_link_sim");
}
