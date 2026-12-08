/* The link game in Control Central (link_central.h): the race_net calls the
 * menus make, on the link game's words and the bound menu's settings. Each
 * op that can take a message in (the service, a send, the menu reset) puts
 * the words back to their homes first and reads them again after. */
#include "game/sys/port_usage.h"
#include "game/frontend/link_mode_glue.h"
#include "game/frontend/link_central.h"
#include "game/frontend/link_node.h"
#include "game/frontend/net_texts.h"

#include "game/frontend/frontend.h"
#include "game/frontend/link_rules.h"
#include "game/frontend/link_sync.h"
#include "game/frontend/menu_glue.h"
#include "game/frontend/net_host.h"
#include "game/sys/port_log.h"
#include "game/sys/resource.h"
#include "game/sys/timer.h"
#include "game/race/lobby_rules.h"

#include <stdlib.h>
#include <string.h>

static LinkGame *const L = &link_game;
static const LinkMenu *M;

/* 00524e8b, then 00524e8d's eight: 004465e4 reads the word before 00524e8d */
static int16_t cars[1 + RACE_NET_PLAYERS];

/* port: race_net_sync refused the host's settings for their track (RaceNetSync's bad_track) */
static int bad_track;

void link_central_bind(const LinkMenu *menu) { M = menu; }

static void lock(void *ctx, uint32_t lock) { (void)ctx, (void)lock; }
static void service(void *ctx) { (void)ctx, link_service(); }
static int16_t german(void) { return (int16_t)resource_german(); }

/* --- 004465e4 and 00411050 --- */

static void seat_close(void *ctx, const RaceNetLink *entry)
{
    (void)ctx;
    link_close_entry(link_of((int)(entry - L->entries)));
}

static void seat_forget(void *ctx, uint32_t session, const uint8_t *name)
{
    (void)ctx, (void)session;
    link_forget(name);
}

static void seats(void *ctx)
{
    (void)ctx;
    link_entries_sync();
    RaceNetSeats s = { menu_words.mode_menu, menu_words.link_game, *M->tournament,
                       (const uint8_t *)frontend_player_name, L->state, L->links, L->entries, L->tags, L->sets + 1,
                       cars + 1 };
    static const RaceNetSeatOps ops = { NULL, seat_close, seat_forget };
    race_net_seat(&ops, &s);
}

static void update(void *ctx) { (void)ctx, link_add_new_players(); }
static void send(void *ctx, uint32_t link, const uint8_t *data, int32_t size) { (void)ctx, link_send(link, data, size); }

static void poll(void)
{
    const RaceNetPoll p = { menu_words.mode_menu, 0, L->state, L->links, L->queues != NULL };
    static const RaceNetPollOps ops = { NULL, update, lock, seats, lock, service, send };
    race_net_poll(&ops, &p);
}

/* --- 004104d0 --- */

static void sync_in(RaceNetSync *s)
{
    cars[0] = *M->player_car;
    for (int i = 0; i < RACE_NET_PLAYERS; i++) cars[1 + i] = M->other_car[i];
    *s = (RaceNetSync){ menu_words.link_game, menu_words.mode_menu, L->unknown_52b302, *M->tournament, L->view,
                        L->unknown_52b318, menu_words.redraw, L->flags_a[7], L->flags_a[8], 0, L->state, L->incoming,
                        L->settings, menu_words.single, *M->race_type, *M->track, *M->laps, *M->difficulty,
                        *M->net_car, *M->nomercy, cars, L->sets + 1, *M->variant_m, *M->variant_r, 0 };
}

static void sync_out(const RaceNetSync *s)
{
    menu_words.link_game = s->play, menu_words.mode_menu = s->host, L->unknown_52b302 = s->unknown_52b302;
    *M->tournament = s->unknown_52b310, L->view = s->unknown_52b316, L->unknown_52b318 = s->unknown_52b318;
    menu_words.redraw = s->unknown_52b31a, L->flags_a[7] = s->unknown_50a5ba, L->flags_a[8] = s->unknown_50a5bc;
    menu_words.single = s->followed, *M->race_type = s->race_type, *M->track = s->track;
    *M->laps = s->unknown_524ea1, *M->difficulty = s->unknown_524ea3, *M->net_car = s->unknown_524e9d;
    *M->nomercy = s->unknown_4c5cc2, *M->variant_m = s->unknown_4fbad8, *M->variant_r = s->unknown_4fbadc;
    if (s->bad_track) bad_track = 1;   /* kept here: each op's sync_in starts the words again */
    *M->player_car = cars[0];
    for (int i = 0; i < RACE_NET_PLAYERS; i++) M->other_car[i] = cars[1 + i];
}

static void sync_service(void *ctx) { sync_out(ctx), link_service(), sync_in(ctx); }
static void sync_poll(void *ctx) { sync_out(ctx), poll(), sync_in(ctx); }
static void sync_menu(void *ctx) { sync_out(ctx), glue_game_reset(), sync_in(ctx); }

static int16_t word_at(const uint8_t *p, int at) { return (int16_t)(uint16_t)(p[at] | p[at + 1] << 8); }

/* test harness only: TNFS_FAKE_HOST_TRACK=N puts N as the track word of the settings a host sends (its own menu keeps
 * its track), to play a host this version does not know */
static const uint8_t *fake_host_track(const uint8_t *data, int32_t size, uint8_t *copy)
{
    int16_t track;
    if (size != RACE_NET_SETTINGS || word_at(data, 0) != RACE_NET_SETTINGS_KIND ||
        !race_net_fake_track_word(getenv("TNFS_FAKE_HOST_TRACK"), &track))
        return data;   /* unset or not a number: the settings as they are */
    memcpy(copy, data, RACE_NET_SETTINGS);
    copy[RACE_NET_SET_TRACK] = (uint8_t)track, copy[RACE_NET_SET_TRACK + 1] = (uint8_t)((uint16_t)track >> 8);
    return copy;
}

static void sync_send(void *ctx, uint32_t link, const uint8_t *data, int32_t size)
{
    uint8_t copy[RACE_NET_SETTINGS], message[LOBBY_SETTINGS_MAX];
    const uint8_t *out = fake_host_track(data, size, copy);
    if (menu_words.mode_menu != 0 && size == RACE_NET_SETTINGS) {   /* port: the host's settings take its rules after them (lobby_rules.h) */
        SessionRules rules;
        link_rules_compose(NULL, 0, &rules);
        size = lobby_rules_append(out, &rules, message), out = message;
    }
    sync_out(ctx), link_send(link, out, size), sync_in(ctx);
}

/* port: a host's rules changed by themselves (the weather, the time, the mode move none of the settings' words) send the settings again; looked at twice
 * a second, since composing them reads the mode's file */
static uint32_t looked;

static void host_rules_watch(void)
{
    enum { EVERY = 50 };   /* ticks of the 100 Hz clock */
    if (menu_words.link_game == 0 || menu_words.mode_menu == 0 || (uint32_t)link_clock() - looked < EVERY) return;
    looked = (uint32_t)link_clock();
    SessionRules rules;
    link_rules_compose(NULL, 0, &rules);
    if (lobby_rules_due(&rules)) L->flags_a[7] = 1;   /* 0050a5ba: as a guest's choice come in, the host's next 004104d0 sends */
}

/* port: a joiner turned away for its version, told at the next sync and at most once in ten seconds */
static int other_version_waiting;
static uint32_t told;   /* when the last was told */
static int ever;        /* one was */

void link_central_other_version(void) { other_version_waiting = 1; }

static void tell_other_version(void)
{
    enum { SHOWN = 300, APART = 1000 };   /* ticks of the 100 Hz clock */
    if (!other_version_waiting) return;
    other_version_waiting = 0;
    if (ever && (uint32_t)link_clock() - told < APART) return;
    ever = 1, told = (uint32_t)link_clock();
    glue_banner_wait(NULL, net_text_of(NET_TEXT_TURNED_AWAY, german()), SHOWN);
}

void link_sync(void)
{
    if (M == NULL) return;
    tell_other_version();
    host_rules_watch();
    RaceNetSync s;
    sync_in(&s);
    const RaceNetSyncOps ops = { &s, sync_service, lock, lock, sync_poll, sync_send, sync_menu };
    race_net_sync(&ops, &s);
    sync_out(&s);
    if (bad_track) {
        bad_track = 0, link_central_host_track_refused();  /* port: a host's track this version has not; the game is left as when the host is lost */
        port_usage_net_try(L->view != 0 ? "watch" : "join", "unknown_track", NULL);
        port_log("link: the host chose track %d, which is not one of this version's nine: leaving the game\n",
                 word_at(L->settings, RACE_NET_SET_TRACK));
        menu_words.link_lost = 1;
    }
}

/* --- 00410c18 --- */

static void wait_in(RaceNetWait *w)
{
    *w = (RaceNetWait){ menu_words.link_game, menu_words.link_lost, L->unknown_52b302, menu_words.intro_seen, L->state,
                        L->links, L->entries, L->flags_a, L->flags_b, L->stand_ins };
}

static void wait_out(const RaceNetWait *w)
{
    menu_words.link_game = w->play, menu_words.link_lost = w->dropped, L->unknown_52b302 = w->unknown_52b302;
    menu_words.intro_seen = w->unknown_4fbb0c;
}

static void wait_send(void *ctx, uint32_t link, const uint8_t *data, int32_t size)
{
    wait_out(ctx), link_send(link, data, size), wait_in(ctx);
}

static void wait_service(void *ctx) { wait_out(ctx), link_service(), wait_in(ctx); }
static int32_t wait_step(void *ctx) { wait_out(ctx); const int32_t r = link_wait_step(); wait_in(ctx); return r; }
static void wait_drop(void *ctx, int16_t slot) { wait_out(ctx), link_drop(slot), wait_in(ctx); }
static void wait_sync(void *ctx) { wait_out(ctx), link_sync(), wait_in(ctx); }

int32_t link_wait(int16_t stage)
{
    link_entries_sync();
    const int lost_before = menu_words.link_lost != 0;
    const uint32_t start = timer_ticks();
    RaceNetWait w;
    wait_in(&w);
    const RaceNetWaitOps ops = { &w, wait_send, wait_service, wait_step, wait_drop, wait_sync };
    const int32_t r = race_net_wait(&ops, &w, stage);
    wait_out(&w);
    /* port: why a link race was given up, once, for a test run's failure report (tools/link_loopback.sh) */
    if (!lost_before && (r == 0 || menu_words.link_lost != 0))
        port_log("net: race given up: the wait for stage %d %s after %u ticks\n", stage, r == 0 ? "failed" : "found the game lost",
                 (unsigned)(timer_ticks() - start));
    return r;
}

/* --- 0044633c and 00446284 --- */

static void ready_in(RaceNetReady *r)
{
    *r = (RaceNetReady){ menu_words.redraw, L->flags_a[8], L->flags_a[7], L->flags_a[RACE_NET_STAGE_FLAG], german(),
                         L->unknown_52b302 };
}

static void ready_sync(void *ctx) { link_sync(), ready_in(ctx); }
static void ready_message(void *ctx, uint32_t text, int32_t ticks) { link_message(text, ticks), ready_in(ctx); }
static void ready_deadline(void *ctx, int32_t ticks) { (void)ctx, link_deadline(ticks); }
static int32_t ready_wait(void *ctx, int16_t stage) { const int32_t r = link_wait(stage); ready_in(ctx); return r; }
static void ready_service(void *ctx) { link_service(), ready_in(ctx); }

int32_t link_start_waiting(void)
{
    if (M == NULL) return 0;
    RaceNetReady r;
    ready_in(&r);
    return race_net_start_waiting(&r);
}

int32_t link_ready(void)
{
    if (M == NULL) return 0;
    RaceNetReady r;
    ready_in(&r);
    const RaceNetReadyOps ops = { &r, ready_sync, ready_message, ready_deadline, ready_wait, ready_service };
    const int32_t ready = race_net_ready(&ops, &r);
    menu_words.redraw = r.unknown_52b31a;   /* port: with the redraw it kept */
    link_mode_lobby();   /* port (online): a guest's mode follows the host's (after the redraw, which a change asks for) */
    return ready;
}

static void host_in(RaceNetHostReady *r)
{
    *r = (RaceNetHostReady){ menu_words.link_game, menu_words.intro_seen, german(), L->unknown_52b302, menu_words.redraw,
                             menu_words.link_lost };
}

static void host_out(const RaceNetHostReady *r)
{
    menu_words.link_game = r->play, menu_words.intro_seen = r->unknown_4fbb0c, L->unknown_52b302 = r->unknown_52b302;
    menu_words.redraw = r->unknown_52b31a, menu_words.link_lost = r->dropped;
}

static void host_message(void *ctx, uint32_t text, int32_t ticks) { host_out(ctx), link_message(text, ticks), host_in(ctx); }
static void host_close(void *ctx) { host_out(ctx), link_close_session(), host_in(ctx); }
static void host_sync(void *ctx) { host_out(ctx), link_sync(), host_in(ctx); }
static void host_service(void *ctx) { host_out(ctx), link_service(), host_in(ctx); }
static int32_t host_wait(void *ctx, int16_t stage) { host_out(ctx); const int32_t r = link_wait(stage); host_in(ctx); return r; }

void link_host_ready(void)
{
    if (M == NULL) return;
    RaceNetHostReady r;
    host_in(&r);
    const RaceNetHostReadyOps ops = { &r, host_message, host_close, host_sync, host_service, ready_deadline, host_wait };
    race_net_host_ready(&ops, &r);
    host_out(&r);
}

/* --- 004109b4, 00432e90 and the words Central reads --- */

int16_t link_any_ready(void) { return race_net_any_ready(menu_words.link_game, L->settings); }

static void kick_drop(void *ctx, int16_t slot) { (void)ctx, link_drop(slot); }

void link_kick(int32_t player)
{
    static const NetKickOps ops = { glue_yes_no, kick_drop, NULL };
    net_kick(german(), player, &ops);
}

int16_t link_view_only(void) { return L->view; }
int16_t link_humans(void) { return link_word(L->state + RACE_NET_AT_HUMANS); }
const char *link_names(void) { return (const char *)L->state + RACE_NET_AT_NAMES; }

/* port: this file's share of a machine's state, for the sim (link_node.h) */
LINK_NODE_PARTS(link_central_parts, LINK_NODE_PART(M), LINK_NODE_PART(cars), LINK_NODE_PART(bad_track), LINK_NODE_PART(looked),
                LINK_NODE_PART(other_version_waiting), LINK_NODE_PART(told), LINK_NODE_PART(ever));
