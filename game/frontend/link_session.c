/* The link game's session (link_game.h): hosting, joining, giving up, and
 * the words they reset. */
#include "game/frontend/link_sync.h"
#include "game/frontend/link_node.h"
#include "game/net/net_protocol.h"
#include "game/frontend/link_mode_glue.h"
#include "game/race/lobby_rules.h"

#include "game/frontend/frontend.h"
#include "game/frontend/menu_glue.h"
#include "game/platform/platform.h"
#include "game/frontend/link_central.h"
#include "game/frontend/net_others.h"
#include "game/frontend/net_return.h"
#include "game/sys/port_log.h"
#include "game/sys/resource.h"
#include "game/sys/timer.h"

#include <stdlib.h>
#include <string.h>

enum { OTHERS_TICKS = 0x12c };   /* as the game's notices stay (game_mode.c TOLD) */

static LinkGame *const L = &link_game;

enum { SC_ESCAPE = 1 };

uint8_t link_esc(void) { return platform_key_down(SC_ESCAPE) ? 1 : 0; }

int32_t link_clock(void) { return (int32_t)timer_ticks(); }

void link_message(uint32_t text, int32_t ticks) { glue_banner_wait(NULL, link_text(text), ticks); }

static void message(void *ctx, uint32_t text, int32_t ticks) { (void)ctx, link_message(text, ticks); }

static void lock(void *ctx, uint32_t lock) { (void)ctx, (void)lock; }

/* --- 0044655c, 00442dec, 00410b7c, 00410bac --- */

static void transport_reset(void *ctx)
{
    (void)ctx;
    if (L->rt.packet_started == 0) net_packet_start(&L->rt.start);
}

void link_reset(void)
{
    RaceNetReset r = { L->flags_a, L->flags_b, L->unknown_4bcb94, L->unknown_4f8138, L->entries, L->tags };
    static const RaceNetResetOps ops = { NULL, transport_reset };
    race_net_reset(&ops, &r);
    L->unknown_4bcb94 = r.unknown_4bcb94;
    L->counted = 0;
    for (int i = 0; i < RACE_NET_TABLE_ENTRIES; i++)
        if (L->handles[i].conn == NULL) memset(&L->handles[i], 0, sizeof L->handles[i]);
}

enum { GAMES_LIST = 1, PLAYERS_LIST = 2 };  /* the two buffers' handles */

static void free_handle(void *ctx, uint32_t handle)
{
    (void)ctx;
    uint8_t **const list = handle == GAMES_LIST ? &L->games.games.list : &L->players.list;
    free(*list);
    *list = NULL;
}

void link_release(void)
{
    RaceNetBuffers b = { L->games.games.count, L->games.games.list != NULL ? GAMES_LIST : 0, L->players.count,
                         L->players.list != NULL ? PLAYERS_LIST : 0 };
    static const RaceNetReleaseOps ops = { NULL, free_handle };
    race_net_release(&ops, &b);
    L->games.games.count = b.unknown_4bc6c4, L->players.count = b.unknown_4bc6cc;
}

void link_deadline(int32_t ticks) { L->deadline = ticks == RACE_NET_NO_DEADLINE ? RACE_NET_NO_DEADLINE : link_clock() + ticks; }

static void keys(void *ctx) { (void)ctx, link_service(); }
static void service(void *ctx) { (void)ctx, link_service(); }

static void forget(void *ctx, uint32_t session, uint32_t name)
{
    (void)ctx, (void)session;
    const int i = link_index(name - RACE_NET_NAME_AT);
    if (i >= 0) link_forget(L->entries[i].name);
}

int32_t link_wait_step(void)
{
    static const RaceNetOps ops = { NULL, keys, service, forget };
    const RaceNetWords w = { menu_words.link_lost, L->deadline, link_clock() };
    return race_net_wait_step(&ops, &w);
}

/* --- 00442970: host --- */

static void host_reset(void *ctx) { (void)ctx, link_reset(); }

static int32_t create(void *ctx, uint32_t session, const uint8_t *name, const uint8_t *password, uint32_t handler)
{
    (void)ctx, (void)session;
    uint8_t params[NET_GAME_PARAMS] = { 0 };  /* 0050a320's name, then 0050a360's word (the most players) */
    memcpy(params, name, RACE_NET_SESSION_NAME);
    params[RACE_NET_SESSION_NAME] = (uint8_t)L->unknown_50a360;
    net_protocol_put(params + NET_PROTOCOL_IN_GAME, link_protocol());   /* port: announced with the game */
    return net_runtime_new_game(&L->rt, &L->session.s, params, (const char *)password, (int32_t)handler);
}

static void shut_down(void *ctx) { (void)ctx, link_shut_down(); }
static void release(void *ctx) { (void)ctx, link_release(); }

int32_t link_host(const char *name)
{
    RaceNetHost h = { menu_words.mode_menu, menu_words.link_lost, menu_words.link_game, (int16_t)resource_german(),
                      L->unknown_4bc6ac, menu_words.intro_seen, L->joined, L->counts, L->queue.head, L->queue.tail,
                      L->queue.count, (const uint8_t *)frontend_player_name, L->state, L->session_name,
                      L->unknown_50a360 };
    static const RaceNetHostOps ops = { NULL, host_reset, create, message, shut_down, release };
    lobby_rules_forget();   /* port: a new game's rules are sent, whatever the last one's were */
    net_return_forget();   /* port: a host is told no way back */
    net_others_forget();
    const int32_t r = race_net_host_start(&ops, &h, (const uint8_t *)name);
    menu_words.mode_menu = h.host, menu_words.link_lost = h.dropped, menu_words.link_game = h.play;
    L->unknown_4bc6ac = h.unknown_4bc6ac, menu_words.intro_seen = h.unknown_4fbb0c, L->joined = h.joined;
    L->counts = h.counts, L->queue.head = h.queue_head, L->queue.tail = h.unknown_50a36c;
    L->queue.count = h.queue_count, L->unknown_50a360 = h.unknown_50a360;
    if (r != 0) port_log("mark:game_hosted\n");   /* port: the test harness starts the guests once the game is up */
    return r;
}

/* --- 00442ad0: connect --- */

static void connect_in(RaceNetConnect *c)
{
    *c = (RaceNetConnect){ menu_words.mode_menu, menu_words.link_lost, menu_words.link_game, (int16_t)resource_german(),
                           L->view, L->unknown_4bc6dc, L->flags_a[8], link_esc(), menu_words.intro_seen,
                           menu_words.single, L->session.s.joined, 0, L->state, L->incoming, L->session.address,
                           L->entries };
}

static void connect_out(const RaceNetConnect *c)
{
    menu_words.mode_menu = c->host, menu_words.link_lost = c->dropped, menu_words.link_game = c->play;
    L->view = c->unknown_52b316, L->unknown_4bc6dc = c->unknown_4bc6dc, L->flags_a[8] = c->unknown_50a5bc;
    menu_words.intro_seen = c->unknown_4fbb0c, menu_words.single = c->followed;
}

/* 00442ad0's ops (ctx its words): the globals current while they run */
static int32_t c_connect(void *ctx, uint32_t session, const uint8_t *address, const uint8_t *password)
{
    (void)session;
    lobby_rules_forget();   /* port: no rules of an earlier host's */
    connect_out(ctx);
    const int32_t r = net_runtime_set_game(&L->rt, &L->session.s, address, (const char *)password);
    connect_in(ctx);
    return r;
}

static void c_message(void *ctx, uint32_t text, int32_t ticks)
{
    connect_out(ctx);
    link_message(text, ticks);
    connect_in(ctx);
}

static int connect_cancelled;
int link_connect_cancelled(void) { return connect_cancelled; }
static void note_esc(void) { connect_cancelled |= link_esc() != 0; }

static void c_service(void *ctx)
{
    connect_out(ctx);
    link_service();
    note_esc();
    connect_in(ctx);
}

static void c_reset(void *ctx)
{
    connect_out(ctx);
    link_reset();
    connect_in(ctx);
}

static int32_t c_join(void *ctx, const RaceNetLink *entry)
{
    connect_out(ctx);
    const int32_t r = link_join(entry);
    note_esc();
    connect_in(ctx);
    return r;
}

static void c_shut_down(void *ctx)
{
    connect_out(ctx);
    link_shut_down();
    connect_in(ctx);
}

static void c_deadline(void *ctx, int32_t ticks) { (void)ctx, link_deadline(ticks); }

static int32_t c_wait(void *ctx)
{
    connect_out(ctx);
    const int32_t r = link_wait_step();
    note_esc();
    connect_in(ctx);
    return r;
}

static void c_give_up(void *ctx)
{
    connect_out(ctx);
    link_give_up();
    connect_in(ctx);
}

static void c_release(void *ctx)
{
    connect_out(ctx);
    link_release();
    connect_in(ctx);
}

int32_t link_connect(const uint8_t *address)
{
    link_central_left_forget();   /* port: a new join is told its own way out */
    net_return_forget();
    net_others_forget();
    connect_cancelled = 0;
    RaceNetConnect c;
    connect_in(&c);
    const RaceNetConnectOps ops = { &c, c_connect, c_message, c_service, c_reset, c_join, c_shut_down, c_deadline,
                                    c_wait, c_give_up, lock, lock, c_release };
    const int32_t r = race_net_connect(&ops, &c, address);
    connect_out(&c);
    /* port: a join that did not come to a game leaves the session (nothing when the host never took it). The original only shuts the packets down: the
     * session stays joined, the next try of that race returns without asking the host, and its link is one the host never opens */
    if (r == 0) net_runtime_end_game(&L->rt, &L->session.s);
    else net_return_guest();   /* port: from here the way back is said (net_return.h) */
    return r;
}

/* --- 00446220: give up --- */

static void close_session(void *ctx, uint32_t session, int32_t how)
{
    (void)ctx, (void)session;
    net_runtime_shut_game(&L->rt, &L->session.s, how);
}

static void leave(void *ctx, uint32_t session)
{
    (void)ctx, (void)session;
    net_runtime_end_game(&L->rt, &L->session.s);
}

/* 00442d60 */
void link_close_session(void)
{
    RaceNetClose c = { menu_words.intro_seen, menu_words.link_game, L->unknown_4bc6ac };
    static const RaceNetCloseOps ops = { NULL, close_session };
    race_net_close_session(&ops, &c);
    menu_words.intro_seen = c.unknown_4fbb0c, menu_words.link_game = c.play, L->unknown_4bc6ac = c.unknown_4bc6ac;
}

void link_give_up(void)
{
    link_mode_left();   /* port (online): the game is left, the own mode back */
    RaceNetGiveUp g = { &L->stand_ins[1], L->unknown_4bcb94,
                        { menu_words.intro_seen, menu_words.link_game, L->unknown_4bc6ac }, L->flags_a, L->flags_b,
                        L->view, menu_words.single, menu_words.link_lost };
    static const RaceNetGiveUpOps ops = { NULL, close_session, leave, shut_down };
    net_return_leaving(1);
    race_net_give_up(&ops, &g);
    memset(L->lost, 0, sizeof L->lost);   /* port: with the stand-ins it clears */
    net_return_leaving(0);
    L->unknown_4bcb94 = g.unknown_4bcb94, menu_words.intro_seen = g.close.unknown_4fbb0c;
    menu_words.link_game = g.close.play, L->unknown_4bc6ac = g.close.unknown_4bc6ac;
    L->view = g.unknown_52b316, menu_words.single = g.followed, menu_words.link_lost = g.dropped;
    link_entries_sync();
}

void link_close(void) { link_give_up(); }

/* port: the race's "Connection Terminated" for the host whose guests are all gone says who, and that the game takes joins again: the first of the
 * others who left, told here and not again (net_others.h). Any other text, or a machine that is not that host, as it was. */
const char *link_race_end_text(const char *text, char *out, size_t size)
{
    const int german = resource_german();
    if (menu_words.mode_menu == 0 || L->joined != 0 || net_others_count() == 0) return text;
    if (strcmp(text, german ? "Verbindung abgebrochen" : "Connection Terminated") != 0) return text;
    net_others_text(0, german, 1, out, size);
    net_others_drop(0);
    return out;
}

/* port: after the race, each of the others who left, once (net_others.h). The screen is the race's results; the banner waits for its time or a press. */
void link_say_others(void)
{
    char text[NET_OTHERS_TEXT];
    while (net_others_count() > 0) {
        net_others_text(0, resource_german(), 0, text, sizeof text);
        net_others_drop(0);
        port_log("mark:net_others=%s\n", text);
        glue_banner_wait(NULL, text, OTHERS_TICKS);
    }
}

/* port: a race ended with its guests still in the game (a finish): the host takes joins again in Control Central, the game open as in its lobby.
 * The guests stay as they are. 0 when this is not that host, or the game would not open (then it stays shut, as it always was). */
int link_reopen_after_race(void)
{
    if (menu_words.mode_menu == 0 || menu_words.link_game != 1 || menu_words.link_lost != 0 || L->unknown_4bc6ac != 0 || L->session.s.server == NULL ||
        L->session.s.server->word_8 == 0)
        return 0;
    for (int slot = 1; slot < RACE_NET_PLAYERS; slot++) {
        if (L->stand_ins[1 + slot] == 0 && L->lost[slot] == 0) continue;
        if (L->lost[slot] != 0) {   /* a guest the host gave up during the race: its seat is still listed (the game was shut, so the drop only stood in for it): freed now */
            const int i = link_index(L->links[slot]);
            if (i >= 0) {
                link_forget(L->entries[i].name);
                link_close_entry(L->links[slot]);
            }
            port_log("tnfs net: the seat of the guest in slot %d, who left the race, is free (seats %d)\n", slot, (int)net_bit_count(L->session.s.server->players));
        }
        L->stand_ins[1 + slot] = 0;   /* a guest still there that stood itself in keeps its seat, and the reopened game needs every word 0 */
    }
    memset(L->lost, 0, sizeof L->lost);   /* port: every seat is free again */
    if (net_runtime_open_game(&L->rt, &L->session.s) == 0) {
        port_log("tnfs net: the game would not open again\n");
        return 0;
    }
    L->unknown_4bc6ac = 1;
    lobby_rules_forget();   /* a guest that joins is sent the rules */
    port_log("mark:net_reopen\n");
    return 1;
}

/* port: a host whose guests are all gone when its race ends (its game was shut at the start) stays in it: the seats of the gone are closed and
 * forgotten, and the game takes joins again as a new one does. 0 when this is not that host, or the game would not open: the race is then given up as
 * it always was. */
int link_reopen_alone(void)
{
    if (menu_words.mode_menu == 0 || menu_words.link_game != 1 || menu_words.link_lost == 0 || L->unknown_4bc6ac != 0 || L->joined != 0 ||
        L->session.s.server == NULL || L->session.s.server->word_8 == 0)
        return 0;
    NetServer *const v = L->session.s.server;
    for (int i = 0; i < NET_PLAYERS; i++)   /* every seat the server still lists, a guest that went without a goodbye too */
        if ((v->players & (1u << i)) != 0) link_forget(v->entries + i * NET_PLAYER_SIZE);
    link_shut_down();
    lobby_rules_forget();   /* the next guest is sent the rules */
    memset(L->stand_ins, 0, sizeof L->stand_ins);
    memset(L->lost, 0, sizeof L->lost);
    race_net_clear_flags(L->flags_a, L->flags_b);
    RaceNetReopen r = { menu_words.link_lost, (int16_t)L->unknown_4bc6ac, L->joined, L->counted, L->counts, L->queue.head, L->queue.tail, L->queue.count,
                        L->state };
    race_net_reopen(&r);
    menu_words.link_lost = r.dropped, L->unknown_4bc6ac = r.unknown_4bc6ac, L->joined = r.joined, L->counted = r.counted, L->counts = r.counts;
    L->queue.head = r.queue_head, L->queue.tail = r.unknown_50a36c, L->queue.count = r.queue_count;
    if (net_runtime_open_game(&L->rt, &L->session.s) == 0) {
        menu_words.link_lost = 1, L->unknown_4bc6ac = 0;
        return 0;
    }
    link_entries_sync();
    port_log("mark:net_reopen\n");
    return 1;
}

/* port: this file's share of a machine's state, for the sim (link_node.h) */
LINK_NODE_PARTS(link_session_parts, LINK_NODE_PART(connect_cancelled));
