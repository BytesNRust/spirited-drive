/* The link game, machine against machine, on the in-memory network (tests/support/link_sim.h): the executable's link files run as the menus call them, one
 * thread per machine and one baton, on one clock. Each scenario stands for a run of tools/link_loopback.sh that is not run any more. */
#include "tests/support/link_sim.h"
#ifdef LINK_SIM_CAR
#include "tests/support/link_car.h"
#endif

#include "game/frontend/link_central.h"
#include "game/frontend/link_game.h"
#include "game/frontend/link_race.h"
#include "game/frontend/link_sync.h"
#include "game/frontend/menu_glue.h"
#include "game/frontend/frontend.h"
#include "game/frontend/net_return.h"
#include "game/frontend/net_texts.h"
#include "game/net/net_invite.h"
#include "game/race/race_net_games.h"
#include "game/sys/port_profile.h"
#include "game/sys/port_settings.h"

#include "tests/test.h"
#include "third_party/monocypher/monocypher.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { HOST = 1, GUEST = 2, GUEST2 = 3, LATE = 4 };

static const char *const HOST_ADDRESS[] = { "10.0.0.1:9495", NULL };
static const char NET_KEY[] = "K7QM-2FXD-9RTA-HC4P";   /* the loopback's invite key */
static const char *const KEYED_ADDRESS[] = { "10.0.0.1:9495#K7QM-2FXD-9RTA-HC4P", NULL };
static const char *const WRONG_KEY_ADDRESS[] = { "10.0.0.1:9495#7QMK-FXD2-RTA9-CP4H", NULL };

/* --- the menus' calls --- */

/* Host a race: the LAN's, as menu_glue_network.c's host_open; with `key` (an invite key's text) as main.c's --net-key */
static void host_race_keyed(const char *key)
{
    link_game_init(LINK_SIM_PORT, NULL);
    if (key != NULL) {
        uint8_t bytes[NET_INVITE_BYTES];
        if (!net_invite_parse(bytes, key, strlen(key))) {
            link_sim_mark("host_failed");
            return;
        }
        link_game_host_key(bytes);
        crypto_wipe(bytes, sizeof bytes);
    }
    link_game_host_mode(0, NULL);
    if (link_games(0) == NULL) {
        link_sim_mark("host_failed");
        return;
    }
    link_picked_name("");
    link_sim_mark(link_host(frontend_player_name) != 0 ? "hosted" : "host_failed");
}

static void host_race(void) { host_race_keyed(NULL); }

/* Join a race: the games box's search for the host's address (`hosts`, main.c's --net-host), then the pick's connect, as join_race */
static int join_race_at(const char *const *hosts)
{
    link_game_init(LINK_SIM_PORT, hosts);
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

static int join_race(void) { return join_race_at(HOST_ADDRESS); }

/* Control Central: its settings bound to the link, its loop's service (cg_net_service, cg_deadline_passed) until `leave` says so or the game is lost */
typedef struct {
    int16_t race_type, track, laps, difficulty, net_car, nomercy, tournament, player_car, other_car[8];
    int32_t variant_m, variant_r;
} Central;

static LinkMenu menu_of(Central *c)
{
    return (LinkMenu){ &c->race_type, &c->track, &c->laps, &c->difficulty, &c->net_car, &c->nomercy, &c->tournament, &c->player_car, c->other_car,
                       &c->variant_m, &c->variant_r };
}

static void central(int (*leave)(void), int humans_marked)
{
    Central c = { 0 };
    const LinkMenu menu = menu_of(&c);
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

/* Control Central's Race, the host's (central_select.c's race_item): the race announced and waited for (link_host_ready); a guest's Central
 * turns (central.c: link_sync, link_service, link_ready) until the host's stage 1 says it starts. 1 when the race goes ahead */
static int host_starts(void)
{
    Central c = { 0 };
    const LinkMenu menu = menu_of(&c);
    link_central_bind(&menu);
    link_host_ready();
    link_central_bind(NULL);
    return menu_words.link_lost == 0;
}

static int guest_waits_start(void)
{
    Central c = { 0 };
    const LinkMenu menu = menu_of(&c);
    link_central_bind(&menu);
    link_sim_mark("central");
    int ready = 0;
    while (menu_words.link_lost == 0 && !ready) {
        link_sync();
        link_service();
        ready = link_ready() != 0;
    }
    link_central_bind(NULL);
    return ready;
}

static void no_chat(void *ctx) { (void)ctx; }

/* central_glue_results.c's cg_drive (the race between link_race_begin and link_race_end), then central_glue_race.c's way back: the others
 * who left told, and a host whose race ran to its end opens its game again */
static int race_held(int frames, const LinkSimHold *hold)
{
    Central c = { 0 };   /* the race runs inside Control Central, its link menu bound (central_glue.c): the pause menu's link_sync reads it */
    const LinkMenu menu = menu_of(&c);
    link_central_bind(&menu);
    link_race_begin(frontend_player_name, no_chat);
    const int end = link_sim_drive_race_held(frames, hold);
    link_race_end();
    link_central_bind(NULL);
    if (end == LINK_SIM_RACE_NONE) return end;
    /* menu_race.c after its race: a host whose last guest left stays in its game (central_glue_race.c's race_alone) */
    if (end == LINK_SIM_RACE_DROPPED && menu_words.link_lost != 0 && link_reopen_alone()) link_sim_mark("reopen");
    link_say_others();
    if (end == LINK_SIM_RACE_OVER && menu_words.intro_seen != 0 && link_reopen_after_race()) link_sim_mark("reopen");
    return end;
}

static int race(int frames) { return race_held(frames, NULL); }

enum { RACE_FRAMES = 300 };   /* 3 s of race */

/* every frame of two machines' races took the same words: as many frames, each frame's hash the same */
static int same_frames(int a, int b)
{
    const int frames = link_sim_race_frames(a);
    if (frames <= 0 || frames != link_sim_race_frames(b)) return 0;
    for (int f = 0; f < frames && f < LINK_SIM_RACE_FRAMES; f++)
        if (link_sim_race_frame_hash(a, f) != link_sim_race_frame_hash(b, f)) return 0;
    return 1;
}

/* Back from the game, as frontend.c's back_from_link_game: why, and what the Multiplayer screen says (menu_glue_network.c) */
static void back(void)
{
    const NetReturn why = net_return_decide(link_host_said());
    const NetReturn told = net_return_notice();
    link_sim_mark("back=%d", (int)why);
    if (told != NET_RETURN_NONE && !net_return_silent(told)) link_sim_mark("told=%s", net_text_of(net_return_text(told), 0));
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
    if (join_race()) central(NULL, 1), back();
}

/* an encrypted game's host (main.c's --net-key), and guests that join with its key, or with another */
static void keyed_host_waits(void *ctx)
{
    (void)ctx;
    host_race_keyed(NET_KEY);
    central(NULL, 1);
}

static void keyed_guest_joins(void *ctx)
{
    if (join_race_at(ctx)) central(NULL, 1);
}

/* a guest whose game is lost in Control Central: the banner's text (menu_glue_dialogs.c's banner), then back */
static void guest_told(void *ctx)
{
    (void)ctx;
    if (!join_race()) return;
    central(NULL, 0);
    link_sim_mark("banner=%s", link_central_lost_text("Connection Terminated", 0));
    back();
}

/* the race: the host (ctx: its key, or NULL) starts it once its guests are in (GUEST, and GUEST2 when it was spawned); a guest joins at ctx's
 * address (HOST_ADDRESS when NULL) */
static int guests_in_central(void)
{
    return link_sim_marked(GUEST, "central") > 0 && (!link_sim_spawned(GUEST2) || link_sim_marked(GUEST2, "central") > 0);
}

static int host_raced(void *ctx)
{
    host_race_keyed(ctx);
    central(guests_in_central, 1);
    return host_starts() ? race(RACE_FRAMES) : LINK_SIM_RACE_NONE;
}

static int guest_raced(void *ctx)
{
    return join_race_at(ctx != NULL ? ctx : HOST_ADDRESS) && guest_waits_start() ? race(RACE_FRAMES) : LINK_SIM_RACE_NONE;
}

static void host_races(void *ctx) { host_raced(ctx); }

/* a guest whose race is held once (ctx: its LinkSimHold) */
static void guest_races_held(void *ctx)
{
    if (join_race() && guest_waits_start()) race_held(RACE_FRAMES, ctx);
}
static void guest_races(void *ctx) { guest_raced(ctx); }

/* after the race: a guest's way back when its race was cut, or Control Central again (net_quit_join_after's guest stays in the game) */
static void guest_races_on(void *ctx)
{
    const int end = guest_raced(ctx);
    if (end == LINK_SIM_RACE_DROPPED) back();
    else if (end == LINK_SIM_RACE_OVER) central(NULL, 0);
}

/* a host whose game opened again after its race: Control Central, taking joins (net_quit_join_after, net_three_lost_join) */
static void host_races_on(void *ctx)
{
    host_raced(ctx);
    if (link_sim_marked(link_sim_self(), "reopen") > 0) central(NULL, 1);
}

/* a guest that joins once the host's game opened again after the race */
static void late_joins(void *ctx)
{
    (void)ctx;
    while (link_sim_marked(HOST, "reopen") == 0) platform_sleep_ms(10);
    if (join_race()) central(NULL, 0);
}

/* a guest that opens the pause menu 1 s into the race and ends the game from it (End game ?, Yes): its race cut, the link closed as the front end
 * closes it after Control Central (frontend_loop.c), and back on the Multiplayer screen */
static void guest_quits(void *ctx)
{
    (void)ctx;
    static const LinkSimHold quit = { .at = 100, .quit = 1 };
    if (!join_race() || !guest_waits_start()) return;
    race_held(RACE_FRAMES, &quit);
    link_close();
    back();
}

/* the host's window closed during the race (frontend.c's save_on_close): a second of it, then link_close, as the game does before it ends */
static void host_closes_racing(void *ctx)
{
    (void)ctx;
    host_race();
    central(guests_in_central, 1);
    if (!host_starts()) return;
    link_race_begin(frontend_player_name, no_chat);
    link_sim_drive_race(100);
    link_close();
    link_sim_mark("closed");
}

/* the host's window closed once its guest is in: the others are told it is gone (frontend.c's save_on_close) */
static int guest_in(void) { return link_sim_marked(GUEST, "central") > 0; }

static void host_closes(void *ctx)
{
    (void)ctx;
    host_race();
    central(guest_in, 1);
    link_close();
    link_sim_mark("closed");
}

static int guest_back(void *ctx)
{
    (void)ctx;
    return link_sim_marked(GUEST, "back=") > 0;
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

/* net_quit_host_kill's: the host gone without a word, its guest is back and told the connection was lost */
static void test_host_killed(void)
{
    link_sim_start(3, (NetMemFaults){ 0 });
    link_sim_spawn(HOST, "Host", host_waits, NULL);
    link_sim_spawn(GUEST, "Guest", guest_joins, NULL);
    CHECK(link_sim_run(host_and_guest_in, NULL, 60000));
    link_sim_kill(HOST);
    const int ran = link_sim_run(guest_back, NULL, 60000);
    CHECK(ran);
    char want[96];
    snprintf(want, sizeof want, "back=%d", (int)NET_RETURN_HOST_LOST);
    CHECK(link_sim_marked(GUEST, want) == 1);
    CHECK(link_sim_marked(GUEST, "told=Connection to the host lost.") == 1);
    if (!ran || link_sim_marked(GUEST, want) != 1) link_sim_print(GUEST);
    link_sim_stop();
}

static int both_done(void *ctx) { return guest_back(ctx) && link_sim_marked(HOST, "closed") > 0; }

/* net_quit_host_close's: the host's window closed, its guest is back and told the host closed the game */
static void test_host_closed(void)
{
    link_sim_start(4, (NetMemFaults){ 0 });
    link_sim_spawn(HOST, "Host", host_closes, NULL);
    link_sim_spawn(GUEST, "Guest", guest_joins, NULL);
    const int ran = link_sim_run(both_done, NULL, 60000);
    CHECK(ran);
    char want[96];
    snprintf(want, sizeof want, "back=%d", (int)NET_RETURN_HOST_CLOSED);
    CHECK(link_sim_marked(HOST, "closed") == 1);
    CHECK(link_sim_marked(GUEST, want) == 1);
    CHECK(link_sim_marked(GUEST, "told=The host closed the game.") == 1);
    if (!ran || link_sim_marked(GUEST, want) != 1) link_sim_print(HOST), link_sim_print(GUEST);
    link_sim_stop();
}

/* net_track_guard_9's: a host sends a track word past the nine (TNFS_FAKE_HOST_TRACK=9): its guest leaves the game before any race, told why; the
 * host is not lost */
static void test_host_track_refused(void)
{
    setenv("TNFS_FAKE_HOST_TRACK", "9", 1);   /* only a host sends the settings it changes */
    port_mode_force(PROFILE_RESTOMOD, "test");   /* the banner that says why is Restomod's (the loopback's guests ran in it) */
    link_sim_start(5, (NetMemFaults){ 0 });
    link_sim_spawn(HOST, "Host", host_waits, NULL);
    link_sim_spawn(GUEST, "Guest", guest_told, NULL);
    const int ran = link_sim_run(guest_back, NULL, 60000);
    CHECK(ran);
    CHECK(link_sim_marked(GUEST, "banner=The host's track is not in this version") == 1);
    CHECK(link_sim_marked(HOST, "lost") == 0);
    if (!ran || link_sim_marked(GUEST, "banner=The host's track") != 1) link_sim_print(HOST), link_sim_print(GUEST);
    link_sim_stop();
    port_mode_force_end();
    unsetenv("TNFS_FAKE_HOST_TRACK");
}

static int keyed_in(void *ctx)
{
    (void)ctx;
    return (link_sim_marked(HOST, "humans=2") && link_sim_marked(GUEST, "central")) || link_sim_marked(GUEST, "no_") > 0
           || link_sim_marked(HOST, "host_failed") > 0;
}

/* net_invite_key_game's join: the host of an encrypted game takes the guest with its key; one with another key finds no game */
static void test_keyed_join(void)
{
    link_sim_start(6, (NetMemFaults){ 0 });
    link_sim_spawn(HOST, "Host", keyed_host_waits, NULL);
    link_sim_spawn(GUEST, "Guest", keyed_guest_joins, (void *)KEYED_ADDRESS);
    int ran = link_sim_run(keyed_in, NULL, 60000);
    CHECK(ran);
    CHECK(link_sim_marked(HOST, "hosted") == 1);
    CHECK(link_sim_marked(GUEST, "joined") == 1);
    if (!ran || link_sim_marked(GUEST, "joined") != 1) link_sim_print(HOST), link_sim_print(GUEST);
    link_sim_stop();

    link_sim_start(7, (NetMemFaults){ 0 });
    link_sim_spawn(HOST, "Host", keyed_host_waits, NULL);
    link_sim_spawn(GUEST, "Guest", keyed_guest_joins, (void *)WRONG_KEY_ADDRESS);
    ran = link_sim_run(keyed_in, NULL, 60000);
    CHECK(ran);
    CHECK(link_sim_marked(GUEST, "joined") == 0);
    CHECK(link_sim_marked(HOST, "humans=2") == 0);
    if (!ran || link_sim_marked(GUEST, "joined") != 0) link_sim_print(HOST), link_sim_print(GUEST);
    link_sim_stop();
}

static int both_raced(void *ctx)
{
    (void)ctx;
    return (link_sim_marked(HOST, "race_") && link_sim_marked(GUEST, "race_")) || link_sim_marked(GUEST, "no_") || link_sim_marked(HOST, "lost");
}

/* a race run to its end, host and guest: both race the same frames and end, the host's game opens again (net_quit_join_after's first half) */
static void test_race_to_the_end(void)
{
    link_sim_start(8, (NetMemFaults){ 0 });
    link_sim_spawn(HOST, "Host", host_races, NULL);
    link_sim_spawn(GUEST, "Guest", guest_races, NULL);
    const int ran = link_sim_run(both_raced, NULL, 120000);
    CHECK(ran);
    CHECK(link_sim_marked(HOST, "race_over") == 1);
    CHECK(link_sim_marked(GUEST, "race_over") == 1);
    CHECK(link_sim_marked(HOST, "net_lost") == 0);
    CHECK(link_sim_marked(GUEST, "net_lost") == 0);
    CHECK(link_sim_race_inputs(HOST) != 0);
    CHECK(link_sim_race_wheeled(HOST, 0) > 0);   /* both players drive with a wheel: each machine takes both values */
    CHECK(link_sim_race_wheeled(HOST, 1) > 0);
    CHECK(link_sim_race_frames(HOST) == RACE_FRAMES);
    CHECK(same_frames(HOST, GUEST));   /* the lockstep: both took both players' words, frame by frame */
    if (!ran || link_sim_marked(GUEST, "race_over") != 1) link_sim_print(HOST), link_sim_print(GUEST);
    link_sim_stop();
}

static int all_racing(void *ctx)
{
    (void)ctx;
    for (int n = HOST; n <= LINK_SIM_NODES; n++)
        if (link_sim_spawned(n) && link_sim_marked(n, "racing") == 0 && link_sim_marked(n, "no_") == 0 && link_sim_marked(n, "lost") == 0) return 0;
    return 1;
}

static int guest_back_or_lost(void *ctx) { return guest_back(ctx) || link_sim_marked(GUEST, "race_over") > 0; }

/* net_quit_host_kill's: the host gone without a word while the race runs: its guest's race is cut, it is back and told the connection was lost */
static void test_host_killed_racing(void)
{
    link_sim_start(9, (NetMemFaults){ 0 });
    link_sim_spawn(HOST, "Host", host_races, NULL);
    link_sim_spawn(GUEST, "Guest", guest_races_on, NULL);
    CHECK(link_sim_run(all_racing, NULL, 120000));
    CHECK(link_sim_marked(GUEST, "racing") == 1);
    link_sim_kill(HOST);
    const int ran = link_sim_run(guest_back_or_lost, NULL, 120000);
    CHECK(ran);
    char want[96];
    snprintf(want, sizeof want, "back=%d", (int)NET_RETURN_HOST_LOST);
    CHECK(link_sim_marked(GUEST, "race_dropped") == 1);
    CHECK(link_sim_marked(GUEST, want) == 1);
    CHECK(link_sim_marked(GUEST, "told=Connection to the host lost.") == 1);
    if (!ran || link_sim_marked(GUEST, want) != 1) link_sim_print(HOST), link_sim_print(GUEST);
    link_sim_stop();
}

static int closed_and_back(void *ctx) { return guest_back_or_lost(ctx) && link_sim_marked(HOST, "closed") > 0; }

/* net_quit_host_close's: the host's window closed while the race runs: its guest's race is cut, it is back and told the host closed the game */
static void test_host_closed_racing(void)
{
    link_sim_start(10, (NetMemFaults){ 0 });
    link_sim_spawn(HOST, "Host", host_closes_racing, NULL);
    link_sim_spawn(GUEST, "Guest", guest_races_on, NULL);
    const int ran = link_sim_run(closed_and_back, NULL, 120000);
    CHECK(ran);
    char want[96];
    snprintf(want, sizeof want, "back=%d", (int)NET_RETURN_HOST_CLOSED);
    CHECK(link_sim_marked(GUEST, "race_dropped") == 1);
    CHECK(link_sim_marked(GUEST, want) == 1);
    CHECK(link_sim_marked(GUEST, "told=The host closed the game.") == 1);
    if (!ran || link_sim_marked(GUEST, want) != 1) link_sim_print(HOST), link_sim_print(GUEST);
    link_sim_stop();
}

static int late_in(void *ctx)
{
    (void)ctx;
    return (link_sim_marked(HOST, "mark:joined=2") > 0 && link_sim_marked(LATE, "central") > 0) || link_sim_marked(LATE, "no_") > 0
           || link_sim_marked(HOST, "race_dropped") > 0 || link_sim_marked(HOST, "lost") > 0;
}

/* net_quit_join_after's: the race run to its end with the guest still in; the host's game opens again (mark:net_reopen) and another guest joins it */
static void test_join_after(void)
{
    link_sim_start(11, (NetMemFaults){ 0 });
    link_sim_spawn(HOST, "Host", host_races_on, NULL);
    link_sim_spawn(GUEST, "Guest", guest_races_on, NULL);
    link_sim_spawn(LATE, "Late", late_joins, NULL);
    const int ran = link_sim_run(late_in, NULL, 120000);
    CHECK(ran);
    CHECK(link_sim_marked(HOST, "race_over") == 1);
    CHECK(link_sim_marked(GUEST, "race_over") == 1);
    CHECK(link_sim_marked(HOST, "mark:net_reopen") == 1);
    CHECK(link_sim_marked(HOST, "mark:joined=2") >= 1);
    CHECK(link_sim_marked(LATE, "central") == 1);
    CHECK(link_sim_marked(GUEST, "back=") == 0);
    CHECK(link_sim_marked(LATE, "back=") == 0);
    if (!ran || link_sim_marked(LATE, "central") != 1) link_sim_print(HOST), link_sim_print(GUEST), link_sim_print(LATE);
    link_sim_stop();
}

static int others_raced(void *ctx)
{
    (void)ctx;
    return (link_sim_marked(HOST, "race_") > 0 && link_sim_marked(GUEST2, "race_") > 0) || link_sim_marked(HOST, "lost") > 0;
}

/* a game of three, its first guest killed while the race runs: the host and the other guest race on to the end, never give a machine up, and are told
 * once who was lost. 1 when that went as it should, for the tests that go on from there */
static int three_one_killed(uint64_t seed, LinkSimScript host, LinkSimScript other)
{
    link_sim_start(seed, (NetMemFaults){ 0 });
    link_sim_spawn(HOST, "Host", host, NULL);
    link_sim_spawn(GUEST, "Guest", guest_races, NULL);
    link_sim_spawn(GUEST2, "Other", other, NULL);
    CHECK(link_sim_run(all_racing, NULL, 120000));
    CHECK(link_sim_marked(GUEST, "racing") == 1);
    link_sim_kill(GUEST);
    const int ran = link_sim_run(others_raced, NULL, 120000);
    CHECK(ran);
    const int ok = link_sim_marked(HOST, "race_over") == 1 && link_sim_marked(GUEST2, "race_over") == 1;
    CHECK(ok);
    CHECK(link_sim_marked(HOST, "net_lost") == 0);
    CHECK(link_sim_marked(GUEST2, "net_lost") == 0);
    CHECK(link_sim_marked(HOST, "mark:net_others=") == 1);
    CHECK(link_sim_marked(HOST, "mark:net_others=Guest") == 1);
    CHECK(link_sim_marked(GUEST2, "mark:net_others=") == 1);
    CHECK(same_frames(HOST, GUEST2));
    if (!ran || !ok) link_sim_print(HOST), link_sim_print(GUEST2);
    return ran && ok;
}

static int ends_with(int n, const char *prefix, const char *end)
{
    for (int i = 0;; i++) {
        const char *m = link_sim_mark_at(n, i);
        if (m == NULL) return 0;
        const size_t len = strlen(m), e = strlen(end);
        if (strncmp(m, prefix, strlen(prefix)) == 0 && len >= e && strcmp(m + len - e, end) == 0) return 1;
    }
}

/* net_three_guest_kill's: the host is told "... connection lost.", the other guest, who cannot tell, "... left the race." */
static void test_guest_killed(void)
{
    three_one_killed(12, host_races, guest_races);
    CHECK(ends_with(HOST, "mark:net_others=", "connection lost."));
    CHECK(ends_with(GUEST2, "mark:net_others=", "left the race."));
    link_sim_stop();
}

static int lost_late_in(void *ctx)
{
    (void)ctx;
    return (link_sim_marked(HOST, "mark:joined=3") > 0 && link_sim_marked(LATE, "central") > 0) || link_sim_marked(LATE, "no_") > 0
           || link_sim_marked(HOST, "lost") > 0;
}

static int last_seats(int n)
{
    int seats = -1;
    for (int i = 0; link_sim_mark_at(n, i) != NULL; i++)
        if (strncmp(link_sim_mark_at(n, i), "mark:seats=", 11) == 0) seats = atoi(link_sim_mark_at(n, i) + 11);
    return seats;
}

/* net_three_lost_join's: as the guest killed, then the host's game opens again, the lost guest's seat freed: a late guest joins, and the host holds two
 * seats (the guest that stayed and the late one), not three */
static void test_lost_join(void)
{
    if (three_one_killed(13, host_races_on, guest_races_on)) {
        link_sim_spawn(LATE, "Late", late_joins, NULL);
        const int ran = link_sim_run(lost_late_in, NULL, 120000);
        CHECK(ran);
        CHECK(link_sim_marked(HOST, "mark:net_reopen") == 1);
        CHECK(link_sim_marked(HOST, "tnfs net: the seat of the guest in slot") >= 1);
        CHECK(link_sim_marked(LATE, "central") == 1);
        CHECK(last_seats(HOST) >= 1 && last_seats(HOST) <= 2);
        CHECK(link_sim_marked(GUEST2, "back=") == 0);
        if (!ran || link_sim_marked(LATE, "central") != 1) link_sim_print(HOST), link_sim_print(GUEST2), link_sim_print(LATE);
    }
    link_sim_stop();
}

/* net_invite_key_game's race: an encrypted game races to its end, and no machine logs the key */
static void test_keyed_race(void)
{
    link_sim_start(14, (NetMemFaults){ 0 });
    link_sim_secret(NET_KEY);
    link_sim_spawn(HOST, "Host", host_races, (void *)NET_KEY);
    link_sim_spawn(GUEST, "Guest", guest_races, (void *)KEYED_ADDRESS);
    const int ran = link_sim_run(both_raced, NULL, 120000);
    CHECK(ran);
    CHECK(link_sim_marked(HOST, "race_over") == 1);
    CHECK(link_sim_marked(GUEST, "race_over") == 1);
    CHECK(same_frames(HOST, GUEST));
    CHECK(link_sim_secret_logged() == 0);
    if (!ran || link_sim_marked(GUEST, "race_over") != 1) link_sim_print(HOST), link_sim_print(GUEST);
    link_sim_stop();
}

/* after a hold the host made up the frames it owed in bursts (drive_clock_due's), none more than half a guest's input queue: drive_run.c's cap (the
 * whole hold's rounds at once overran a third machine's queue). The guests' loops are not held to it there: they step on the host's rounds */
static void host_caught_up(int host)
{
    CHECK(link_sim_race_burst(host) > 1);
    CHECK(link_sim_race_burst(host) <= INPUT_SLOTS / 2);
}

/* net_stall_client's: the guest's whole loop held 3 s mid-race (a dragged window, a slow disk), its transport too: the host's sends wait for room
 * in the window instead of failing, nobody gives the race up, and both race every frame with the same words */
static void test_stall(void)
{
    static const LinkSimHold stall = { .at = 150, .ms = 3000 };
    link_sim_start(15, (NetMemFaults){ 0 });
    link_sim_spawn(HOST, "Host", host_races, NULL);
    link_sim_spawn(GUEST, "Guest", guest_races_held, (void *)&stall);
    const int ran = link_sim_run(both_raced, NULL, 120000);
    CHECK(ran);
    CHECK(link_sim_marked(GUEST, "stalled") == 1);
    CHECK(link_sim_marked(HOST, "net: waited") >= 1);   /* the host's window filled */
    CHECK(link_sim_marked(HOST, "race_over") == 1);
    CHECK(link_sim_marked(GUEST, "race_over") == 1);
    for (int n = HOST; n <= GUEST; n++) {
        CHECK(link_sim_marked(n, "net_lost") == 0);
        CHECK(link_sim_marked(n, "net: race given up") == 0);
        CHECK(link_sim_marked(n, "net: link ") == 0);
    }
    CHECK(link_sim_race_frames(HOST) == RACE_FRAMES);
    CHECK(same_frames(HOST, GUEST));
    host_caught_up(HOST);
    if (!ran || link_sim_marked(GUEST, "race_over") != 1) link_sim_print(HOST), link_sim_print(GUEST);
    link_sim_stop();
}

/* #350: a guest of three whose game stops answering mid-race (its whole loop held 45 s, its transport too): the host's sends to it wait for room
 * in the window, fail after the wait's limit, and the host drops it and takes its car over; the host and the other guest race on to the end with
 * the same words, nobody gives the race up, and each is told once who was lost */
static void test_silent_guest(void)
{
    static const LinkSimHold silent = { .at = 100, .ms = 45000 };
    link_sim_start(16, (NetMemFaults){ 0 });
    link_sim_spawn(HOST, "Host", host_races, NULL);
    link_sim_spawn(GUEST, "Guest", guest_races_held, (void *)&silent);
    link_sim_spawn(GUEST2, "Other", guest_races, NULL);
    const int ran = link_sim_run(others_raced, NULL, 300000);
    CHECK(ran);
    CHECK(link_sim_marked(GUEST, "stalled") == 1);
    CHECK(link_sim_marked(HOST, "net: waited") >= 1);
    static const int stayed[] = { HOST, GUEST2 };
    for (size_t k = 0; k < sizeof stayed / sizeof stayed[0]; k++) {
        const int n = stayed[k];
        CHECK(link_sim_marked(n, "race_over") == 1);
        CHECK(link_sim_marked(n, "net_lost") == 0);
        CHECK(link_sim_marked(n, "net: race given up") == 0);
        CHECK(link_sim_marked(n, "mark:net_others=") == 1);
    }
    CHECK(link_sim_race_frames(HOST) == RACE_FRAMES);
    CHECK(same_frames(HOST, GUEST2));
    host_caught_up(HOST);
    if (!ran || link_sim_marked(GUEST2, "race_over") != 1) link_sim_print(HOST), link_sim_print(GUEST), link_sim_print(GUEST2);
    link_sim_stop();
}

static int quitter_back(void *ctx)
{
    (void)ctx;
    const int others = link_sim_spawned(GUEST2) ? link_sim_marked(GUEST2, "race_") > 0 : 1;
    return (link_sim_marked(GUEST, "back=") > 0 && link_sim_marked(HOST, "race_") > 0 && others) || link_sim_marked(GUEST, "no_") > 0
           || link_sim_marked(HOST, "lost") > 0;
}

/* the guest that quit: every machine's menu opened with its pause, and it is told "You left the race." on the Multiplayer screen, once */
static void quitter_told(void)
{
    char want[96];
    snprintf(want, sizeof want, "back=%d", (int)NET_RETURN_LEFT);
    CHECK(link_sim_marked(GUEST, "paused") == 1);
    CHECK(link_sim_marked(GUEST, "menu_end") == 1);
    CHECK(link_sim_marked(GUEST, "race_dropped") == 1);
    CHECK(link_sim_marked(GUEST, "back=") == 1);
    CHECK(link_sim_marked(GUEST, want) == 1);
    CHECK(link_sim_marked(GUEST, "told=You left the race.") == 1);
    CHECK(link_sim_marked(HOST, "menu_end") == 1);
    CHECK(link_sim_marked(HOST, "back=") == 0);
}

/* net_quit_pause's: the guest pauses and ends the game from the menu; the host, its only guest gone, ends its race and is not sent anywhere
 * (its game opening again after, and another joining it, is test_last_guest's) */
static void test_pause_quit(void)
{
    link_sim_start(17, (NetMemFaults){ 0 });
    link_sim_spawn(HOST, "Host", host_races_on, NULL);
    link_sim_spawn(GUEST, "Guest", guest_quits, NULL);
    const int ran = link_sim_run(quitter_back, NULL, 120000);
    CHECK(ran);
    quitter_told();
    CHECK(link_sim_marked(HOST, "race_") == 1);
    if (!ran || link_sim_marked(GUEST, "told=You left the race.") != 1) link_sim_print(HOST), link_sim_print(GUEST);
    link_sim_stop();
}

/* net_quit_last_guest's: the host's only guest pauses and ends the game. The host's race ends with it; the host is told the guest left and that others
 * can join, stays in its game, open again (not sent anywhere), and a second guest joins it there */
static int last_guest_done(void *ctx)
{
    (void)ctx;
    return (link_sim_marked(GUEST, "back=") > 0 && link_sim_marked(HOST, "mark:joined=2") > 0 && link_sim_marked(LATE, "central") > 0)
           || link_sim_marked(GUEST, "no_") > 0 || link_sim_marked(LATE, "no_") > 0 || link_sim_marked(LATE, "back=") > 0;
}
static void test_last_guest(void)
{
    link_sim_start(19, (NetMemFaults){ 0 });
    link_sim_spawn(HOST, "Host", host_races_on, NULL);
    link_sim_spawn(GUEST, "Guest", guest_quits, NULL);
    link_sim_spawn(LATE, "Late", late_joins, NULL);
    const int ran = link_sim_run(last_guest_done, NULL, 120000);
    CHECK(ran);
    quitter_told();
    CHECK(link_sim_marked(HOST, "race_dropped") == 1);
    CHECK(link_sim_marked(HOST, "notice=Guest left. Others can join.") == 1);   /* drive_menu.c's banner, once */
    CHECK(link_sim_marked(HOST, "notice=Connection Terminated") == 0);
    CHECK(link_sim_marked(HOST, "mark:net_others=") == 0);
    CHECK(link_sim_marked(HOST, "mark:net_reopen") == 1);
    CHECK(link_sim_marked(HOST, "mark:joined=2") >= 1);
    CHECK(link_sim_marked(LATE, "central") == 1);
    CHECK(link_sim_marked(LATE, "back=") == 0);
    if (!ran || link_sim_marked(LATE, "central") != 1) link_sim_print(HOST), link_sim_print(GUEST), link_sim_print(LATE);
    link_sim_stop();
}

/* net_three_pause_quit's: in a game of three the guest pauses and ends the game; the host's and the other guest's menus, open with its pause,
 * close once it is stood in, and both race on to the end with the same words, never give the race up, and are told once that it left */
static void test_three_pause_quit(void)
{
    link_sim_start(18, (NetMemFaults){ 0 });
    link_sim_spawn(HOST, "Host", host_races, NULL);
    link_sim_spawn(GUEST, "Guest", guest_quits, NULL);
    link_sim_spawn(GUEST2, "Other", guest_races, NULL);
    const int ran = link_sim_run(quitter_back, NULL, 120000);
    CHECK(ran);
    quitter_told();
    CHECK(link_sim_marked(GUEST2, "menu_end") == 1);
    static const int stayed[] = { HOST, GUEST2 };
    for (size_t k = 0; k < sizeof stayed / sizeof stayed[0]; k++) {
        const int n = stayed[k];
        CHECK(link_sim_marked(n, "race_over") == 1);
        CHECK(link_sim_marked(n, "net_lost") == 0);
        CHECK(link_sim_marked(n, "net: race given up") == 0);
        CHECK(link_sim_marked(n, "mark:net_others=Guest left the race.") == 1);
    }
    CHECK(link_sim_marked(GUEST2, "back=") == 0);
    CHECK(link_sim_race_frames(HOST) == RACE_FRAMES);
    CHECK(same_frames(HOST, GUEST2));
    if (!ran || link_sim_marked(GUEST2, "race_over") != 1) link_sim_print(HOST), link_sim_print(GUEST), link_sim_print(GUEST2);
    link_sim_stop();
}

static int three_slow_raced(void *ctx)
{
    return both_raced(ctx) && (link_sim_marked(GUEST2, "race_") > 0 || link_sim_marked(GUEST2, "no_") > 0);
}

/* BYTES-689: the guest primes its queues with the host's wait (004fbac8, sent in the setup at +0x30c). The host measures it from the ping:
 * 200 ms each way is 400 ms there and back, the longest wait (8). With two guests the one delay is every link's */
static void high_ping_race(uint64_t seed, int guests)
{
    link_sim_start(seed, (NetMemFaults){ .delay_min_ms = 200, .delay_max_ms = 200 });
    link_sim_spawn(HOST, "Host", host_races, NULL);
    link_sim_spawn(GUEST, "Guest", guest_races, NULL);
    if (guests > 1) link_sim_spawn(GUEST2, "Other", guest_races, NULL);
    const int ran = link_sim_run(guests > 1 ? three_slow_raced : both_raced, NULL, 240000);
    CHECK(ran);
    CHECK(link_sim_race_wait_ticks(HOST) == 8);   /* else the test proves nothing */
    for (int n = GUEST; n < GUEST + guests; n++) {
        CHECK(link_sim_race_wait_ticks(n) == 8);
        CHECK(link_sim_marked(n, "race_over") == 1);
        CHECK(same_frames(HOST, n));
    }
    if (!ran) link_sim_print(HOST), link_sim_print(GUEST);
    link_sim_stop();
}

static void test_high_ping_race(void) { high_ping_race(31, 1); }
static void test_high_ping_three(void) { high_ping_race(32, 2); }

/* a machine that hosted at a high ping still holds that wait when it joins another's game as a guest */
static void guest_who_hosted(void *ctx)
{
    link_sim_race_left_wait(8);
    guest_raced(ctx);
}

static void test_left_wait(void)
{
    link_sim_start(33, (NetMemFaults){ 0 });
    link_sim_spawn(HOST, "Host", host_races, NULL);
    link_sim_spawn(GUEST, "Guest", guest_who_hosted, NULL);
    const int ran = link_sim_run(both_raced, NULL, 120000);
    CHECK(ran);
    CHECK(link_sim_race_wait_ticks(HOST) < 6);
    CHECK(link_sim_race_wait_ticks(GUEST) == link_sim_race_wait_ticks(HOST));
    CHECK(same_frames(HOST, GUEST));
    if (!ran) link_sim_print(HOST), link_sim_print(GUEST);
    link_sim_stop();
}


#ifdef LINK_SIM_CAR
/* --- the cars (tests/support/link_car.h, test_net_link_car: the race sim's files stay out of test_net_link_sim's map) --- */

enum { CAR_FRAMES = 600 };
static const char *simdata;
static uint32_t car_hashes[3][CAR_FRAMES];

static void host_races_cars(void *ctx)
{
    (void)ctx;
    host_race();
    central(guests_in_central, 1);
    if (host_starts()) race(CAR_FRAMES);
}
static void guest_races_cars(void *ctx)
{
    (void)ctx;
    if (join_race() && guest_waits_start()) race(CAR_FRAMES);
}
static int three_raced(void *ctx)
{
    (void)ctx;
    return (link_sim_marked(HOST, "race_") && link_sim_marked(GUEST, "race_") && link_sim_marked(GUEST2, "race_")) || link_sim_marked(HOST, "lost");
}

/* a race of three to its end, then each machine's cars driven with the words its race took, one machine after the other: every frame's cars
 * the same on all three. The host's last frame's hash (0: the race failed) */
static uint32_t cars_race(uint64_t seed)
{
    static const int nodes[] = { HOST, GUEST, GUEST2 };
    link_sim_start(seed, (NetMemFaults){ 0 });
    link_sim_spawn(HOST, "Host", host_races_cars, NULL);
    link_sim_spawn(GUEST, "Guest", guest_races_cars, NULL);
    link_sim_spawn(GUEST2, "Other", guest_races_cars, NULL);
    const int ran = link_sim_run(three_raced, NULL, 120000);
    CHECK(ran);
    int all = ran;
    for (int k = 0; k < 3; k++) {
        CHECK(link_sim_marked(nodes[k], "race_over") == 1);
        const int frames = link_car_run(nodes[k], car_hashes[k], CAR_FRAMES);
        CHECK(frames == CAR_FRAMES);
        all = all && frames == CAR_FRAMES;
    }
    for (int f = 0; all && f < CAR_FRAMES; f++)
        if (car_hashes[1][f] != car_hashes[0][f] || car_hashes[2][f] != car_hashes[0][f]) {
            fprintf(stderr, "cars part at frame %d: %08x %08x %08x\n", f, car_hashes[0][f], car_hashes[1][f], car_hashes[2][f]);
            all = 0;
        }
    CHECK(all);
    CHECK(car_hashes[0][0] != car_hashes[0][CAR_FRAMES - 1]);   /* the cars moved */
    if (!all) link_sim_print(HOST), link_sim_print(GUEST), link_sim_print(GUEST2);
    link_sim_stop();
    return all ? car_hashes[0][CAR_FRAMES - 1] : 0;
}

/* tier B: the lockstep's words drive the same cars on every machine, and the same seed races the same race again */
static void test_cars_lockstep(void)
{
    if (!link_car_load(simdata)) {
        printf("skip (no race data in %s)\n", simdata);
        return;
    }
    const uint32_t first = cars_race(21);
    CHECK(first != 0);
    CHECK(cars_race(21) == first);
    link_car_free();
}
#endif

static const struct {
    const char *name;
    void (*run)(void);
} TESTS[] = {
    { "determinism", test_determinism },
    { "host_killed", test_host_killed },
    { "host_closed", test_host_closed },
    { "host_track_refused", test_host_track_refused },
    { "keyed_join", test_keyed_join },
    { "race_to_the_end", test_race_to_the_end },
    { "host_killed_racing", test_host_killed_racing },
    { "host_closed_racing", test_host_closed_racing },
    { "join_after", test_join_after },
    { "guest_killed", test_guest_killed },
    { "lost_join", test_lost_join },
    { "keyed_race", test_keyed_race },
    { "high_ping_race", test_high_ping_race },
    { "high_ping_three", test_high_ping_three },
    { "left_wait", test_left_wait },
    { "stall", test_stall },
    { "silent_guest", test_silent_guest },
    { "pause_quit", test_pause_quit },
    { "three_pause_quit", test_three_pause_quit },
    { "last_guest", test_last_guest },
#ifdef LINK_SIM_CAR
    { "cars_lockstep", test_cars_lockstep },
#endif
};

/* test_net_link_sim [SCENARIO]: every scenario, or the one named; test_net_link_car SIMDATA_DIR: the cars alone */
int main(int argc, char **argv)
{
#ifdef LINK_SIM_CAR
    if (argc < 2) {
        fprintf(stderr, "usage: test_net_link_car SIMDATA_DIR\n");
        return 2;
    }
    simdata = argv[1];
    const char *only = "cars_lockstep";
#else
    const char *only = argc > 1 ? argv[1] : NULL;
#endif
    for (size_t i = 0; i < sizeof TESTS / sizeof TESTS[0]; i++)
        if (only == NULL || strcmp(only, TESTS[i].name) == 0) TESTS[i].run();
#ifdef LINK_SIM_CAR
    return TEST_REPORT_GATE("net_link_car");
#else
    return TEST_REPORT_GATE("net_link_sim");
#endif
}
