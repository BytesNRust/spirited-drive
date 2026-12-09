/* The link game over the network (link_game.h): the transport, the
 * entries' hooks, the messages in and out, and the network menus' calls. */
#include "game/frontend/link_game.h"
#include "game/frontend/link_node.h"
#include "game/net/net_host_list.h"
#include "game/net/net_invite.h"
#include "game/net/net_protocol.h"
#include "game/net/net_sock.h"
#include "game/net/net_room_wait.h"
#include "game/net/net_udp_service.h"
#include "game/platform/platform.h"
#include "third_party/monocypher/monocypher.h"

#include "game/frontend/frontend.h"
#include "game/frontend/link_sync.h"
#include "game/frontend/menu_glue.h"
#include "game/frontend/net_journey.h"
#include "game/frontend/net_return.h"
#include "game/frontend/net_texts.h"
#include "game/sys/input.h"
#include "game/sys/pointer.h"
#include "game/sys/port_log.h"
#include "game/sys/resource.h"
#include "game/sys/timer.h"
#include "third_party/monocypher/monocypher.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

LinkGame link_game;

enum { LINK_PORT = 0x2517 };  /* the port both ends use unless told otherwise (9495) */

static LinkGame *const L = &link_game;

/* the GUID the game's sessions carry (004bc6b0): names the game ("EAGAME.<guid>") */
static const uint8_t GAME_GUID[NET_GUID] = { 'T', 'N', 'F', 'S', ' ', 'S', 'E', ' ', 'l', 'i', 'n', 'k', ' ', 'v', '1', 0 };

/* --- the texts 00467214 shows, by their exe address --- */

static const struct { uint32_t at; const char *text; } TEXTS[] = {
    { RACE_NET_CREATED, "Game Created" }, { RACE_NET_CREATED_G, "Spiel erstellt" },
    { RACE_NET_CREATE_FAILED, "Create Game Failed" }, { RACE_NET_CREATE_FAILED_G, "Spiel konnte nicht erstellt werden" },
    { RACE_NET_CONNECT_FAILED, "Failed To Connect" }, { RACE_NET_CONNECT_FAILED_G, "Verbinden fehlgeschlagen" },
    { RACE_NET_CONNECTING, "Connecting to server..." }, { RACE_NET_CONNECTING_G, "Verbinde an Server..." },
    { RACE_NET_ABORTED, "Connection Aborted" }, { RACE_NET_ABORTED_G, "Verbindung abgebrochen" },
    { RACE_NET_LINK_FAILED, "Connection Failed" }, { RACE_NET_LINK_FAILED_G, "Verbindung fehlgeschlagen" },
    { RACE_NET_CONNECTED, "Successfully connected" }, { RACE_NET_CONNECTED_G, "Verbindung hergestellt" },
    { RACE_NET_WAITING_EN, "Waiting for other players..." }, { RACE_NET_WAITING_DE, "Warte auf andere Spieler..." },
    { RACE_NET_START_ABORTED, "Connection Aborted" }, { RACE_NET_START_ABORTED_G, "Verbindung abgebrochen" },
};

static char picked_host[NET_PICK_NAME];

void link_picked_name(const char *name)
{
    snprintf(picked_host, sizeof picked_host, "%s", name);
}

static char text_own[80];   /* link_text's own words */

const char *link_text(uint32_t at)
{
    const char *const said = net_text_banner(at, picked_host, text_own, sizeof text_own);   /* port: the Multiplayer screen's words */
    if (said != NULL) return said;
    for (size_t i = 0; i < sizeof TEXTS / sizeof TEXTS[0]; i++)
        if (TEXTS[i].at == at) return TEXTS[i].text;
    return "";
}

/* --- the clock, the service and the keys --- */

static uint32_t clock_ticks(void *ctx) { return (void)ctx, timer_ticks(); }

void link_service(void)
{
    input_pump();
    net_runtime_service(&L->rt);
}

/* port: the games box asks for the games (a second's wait, every two) and for a game's players from inside its loop: the pointer, which
 * that loop draws, goes on following the mouse. No other wait of the network's draws. */
static int box_asking;

static void runtime_yield(void *ctx)
{
    (void)ctx;
    link_service();
    if (box_asking) pointer_follow();
}

static void runtime_message(void *ctx, const char *text)
{
    (void)ctx;
    port_log("tnfs net: %s\n", text);
}

/* --- the entries and their links (an entry's exe address, 0050a5dc + 0x54 i) --- */

uint32_t link_of(int i) { return RACE_NET_PLAYERS_AT + (uint32_t)i * RACE_NET_ENTRY_SIZE; }

int link_index(uint32_t link)
{
    if (link < RACE_NET_PLAYERS_AT) return -1;
    const uint32_t d = link - RACE_NET_PLAYERS_AT;
    if (d % RACE_NET_ENTRY_SIZE != 0 || d / RACE_NET_ENTRY_SIZE >= RACE_NET_ENTRIES) return -1;
    return (int)(d / RACE_NET_ENTRY_SIZE);
}

static int handle_index(const NetPacketHandle *h) { return (int)(h - L->handles); }

/* each entry's +0 as the transport left its handle's +0 */
void link_entries_sync(void)
{
    for (int i = 0; i < RACE_NET_ENTRIES; i++) L->entries[i].unknown_00 = (uint32_t)L->handles[i].open;
}

/* 0046417c for 00443494: the keys read again (ctx the words it reads) */
static void escape_service(void *ctx)
{
    RaceNetSessionEscape *const e = ctx;
    link_service();
    e->esc = link_esc(), e->unknown_50a2fc = L->session.s.word_9c;
}

/* 00443494, the handle's +0x14 while it opens: 1 gives up */
static int32_t hook_escape(NetPacketHandle *h)
{
    (void)h;
    RaceNetSessionEscape e = { link_esc(), L->session.s.word_9c };
    const RaceNetSessionEscapeOps ops = { &e, escape_service };
    return race_net_session_escape(&ops, &e);
}

/* port: nonzero inside a delivery, a link's loss or a wait for a window (net_room_wait.h): a send from there that finds its window full fails at
 * once, as the original's did, for the transport is mid-service and its acks would not move */
static int link_busy;

/* 004460cc, the handle's +0x18 when the link goes */
static int32_t hook_lost(NetPacketHandle *h)
{
    link_entries_sync();
    const int was = link_busy;
    link_busy = 1;
    const int32_t r = link_lost_link(0, link_of(handle_index(h)));
    link_busy = was;
    return r;
}

/* 00446058, the handle's +0x1c: a message from that link */
static int32_t hook_deliver(NetPacketHandle *h, const uint8_t *data, uint32_t n)
{
    link_entries_sync();
    const int was = link_busy;
    link_busy = 1;
    const int32_t r = link_receive(link_of(handle_index(h)), data, (int32_t)n);
    link_busy = was;
    return r;
}

/* port: a host gives a joiner this long to answer (15 s of 100 Hz ticks): its lobby waits meanwhile, and a joiner that never does would hold it
 * until Esc. A guest opening its host waits as before (the host may be in another screen) */
enum { JOIN_GIVE_UP_TICKS = 1500 };

/* 00479a6c(entry, 0x20, 0, 0xfa, 6) on an entry 00442e3c filled */
int32_t link_join(const RaceNetLink *entry)
{
    const int i = (int)(entry - L->entries);
    if (i < 0 || i >= RACE_NET_ENTRIES) return 0;
    NetPacketHandle *const h = &L->handles[i];
    memcpy(L->peers[i], entry->name, NET_ADDRESS);
    const NetPacketHandle fresh = { .word_4 = entry->unknown_04, .ack_time = entry->unknown_08, .resend_time = entry->unknown_0c,
                                    .data_time = entry->unknown_10, .poll = hook_escape, .hook_18 = hook_lost,
                                    .deliver = hook_deliver, .session = &L->session.s, .address = L->peers[i],
                                    .give_up_ticks = menu_words.mode_menu != 0 ? JOIN_GIVE_UP_TICKS : 0 };
    net_runtime_refill(&L->rt, h, &fresh);   /* port: net_runtime.h */
    const int32_t r = net_runtime_open(&L->rt, h, 0x20, 0, 0xfa, 6);
    link_entries_sync();
    return r;
}

/* 0047b250 on an entry */
void link_close_entry(uint32_t link)
{
    const int i = link_index(link);
    if (i < 0) return;
    net_runtime_close(&L->rt, &L->handles[i]);
    link_entries_sync();
}

/* 004799a8(0050a260, name) */
void link_forget(const uint8_t *name)
{
    net_runtime_kill_player(&L->rt, &L->session.s, name);
}

static void forget_keyed_host(void);

/* 0047ab80 */
void link_shut_down(void)
{
    net_runtime_shutdown(&L->rt);
    link_entries_sync();
    forget_keyed_host();   /* port (dep115) */
}

/* port: the wait for a full window's room (net_room_wait.h) on a link's handle; the link is gone when its handle closed or the game is lost */
static int window_room(void *ctx)
{
    const NetPacketHandle *const h = ctx;
    if (h->open == 0 || menu_words.link_lost != 0) return -1;
    return net_packet_room(h) != 0;
}
static void window_service(void *ctx) { (void)ctx, link_service(); }
static void window_sleep(void *ctx, uint32_t ms) { (void)ctx, platform_sleep_ms(ms); }
static uint32_t window_now(void *ctx) { return (void)ctx, platform_ticks_ms(); }

/* 0047b17c on an entry: 0 failed. Port: a full window waits for the peer's acks (net_room_wait.h) instead of failing, which dropped the player */
static int given_up[RACE_NET_ENTRIES];   /* the link's wait ran out: its sends fail at once until its window has room */

int32_t link_write(uint32_t link, const uint8_t *data, int32_t size)
{
    const int i = link_index(link);
    if (i < 0 || size < 0) return 0;
    NetPacketHandle *const h = &L->handles[i];
    if (net_packet_room(h)) given_up[i] = 0;
    /* inside the runtime's service (rt.serving) link_service does nothing: a wait there would spin to its limit, so it fails at once too */
    else if (h->open != 0 && !L->rt.serving) {
        const NetRoomWaitOps ops = { h, window_room, window_service, window_sleep, window_now };
        uint32_t waited = 0;
        const int was = given_up[i];
        const NetRoomResult r = net_room_wait(&ops, &link_busy, &given_up[i], NET_ROOM_WAIT_LIMIT_MS, &waited);
        if (waited > NET_ROOM_WAIT_LOG_MS) port_log("net: waited %u ms for a link's window\n", (unsigned)waited);
        if (r == NET_ROOM_TIMED_OUT && !was) port_log("net: link %d's window stayed full for %u ms: its send fails\n", i, (unsigned)waited);
    }
    return net_runtime_send(&L->rt, h, data, (uint32_t)size);
}

/* --- the join handler (00442ec0), the session's +0xa8 --- */

static int32_t runtime_accept(void *ctx, int32_t fn, NetSession *s, uint8_t *record)
{
    (void)ctx, (void)s;
    if (fn != RACE_NET_JOIN_HANDLER) return 1;
    return link_join_request(record);
}

/* 004100ec's ops: one thread, so any lock does; the TCP layer and the IPX
 * driver are not the port's (the UDP driver is the runtime's own) */
static uint32_t startup_mutex(void *ctx) { return (void)ctx, 1; }
static void startup_fatal(void *ctx, uint32_t text) { (void)ctx, (void)text; }
static void startup_nothing(void *ctx) { (void)ctx; }
static void startup_driver(void *ctx, uint32_t name) { (void)ctx, (void)name; }
static void startup_services(void *ctx) { (void)ctx, link_service_first(); }

static NetHostList host_list;   /* what rt.udp.hosts points to */
static uint16_t lan_port;       /* the port link_game_init bound: the LAN's race */
static int command_line_key;    /* link_game_host_key ran: every race is that encrypted one */
static int command_line_port;   /* --net-port given: the internet race takes it too */
static uint8_t internet_key[10];   /* Host a race's internet race (link_game_host_mode) */
static int lan_hosted;   /* this machine hosts a LAN race (link_game_lan_hosted) */
static int init_hooked, key_hooked;   /* the exit's key wipes are registered */
static void forget_internet_key(void);

void link_game_init(uint16_t port, const char *const *hosts)
{
    memset(L, 0, sizeof *L);
    lan_port = port != 0 ? port : LINK_PORT, command_line_key = 0, command_line_port = port != 0;
    if (!init_hooked) init_hooked = atexit(forget_internet_key) == 0;
    net_runtime_init(&L->rt, lan_port, net_host_list_init(&host_list, hosts), NULL, clock_ticks);
    L->rt.yield = runtime_yield, L->rt.accept = runtime_accept, L->rt.message = runtime_message;
    memcpy(L->game_guid, GAME_GUID, NET_GUID);
    L->games.services = &L->services;
    L->ready = 1;
    RaceNetStartup st = { 0 };
    st.german = (int16_t)resource_german();
    static const RaceNetStartupOps ops = { NULL, startup_mutex, startup_fatal, startup_nothing, startup_driver,
                                           startup_services };
    race_net_startup(&ops, &st);
    L->rt.now = st.unknown_4c62a4, L->rt.stamp = st.unknown_4c62a8, L->rt.open_state = st.unknown_4c6300;
}

void link_game_forget_key(void) { net_udp_service_forget_key(&L->rt.udp); }

void link_game_host_key(const uint8_t key[10])
{
    if (!key_hooked) key_hooked = atexit(link_game_forget_key) == 0;
    net_udp_service_keep_key(&L->rt.udp, key);
    command_line_key = 1;
}

static void kill_service(void *ctx);

int link_game_inviting(void) { return (L->rt.udp.host_key == internet_key && !command_line_key) || lan_hosted; }
void link_game_lan_hosted(int hosted) { lan_hosted = hosted; }
int link_game_sealed_host(void) { return net_udp_service_sealed_host(&L->rt.udp); }
uint16_t link_game_command_line_port(void) { return command_line_port ? lan_port : 0; }
int link_game_command_line_key(void) { return command_line_key; }

/* the game's exit: the internet race's key is wiped (the drivers are gone with the process) */
static void forget_internet_key(void)
{
    if (L->rt.udp.host_key == internet_key) L->rt.udp.host_key = NULL;
    crypto_wipe(internet_key, sizeof internet_key);
}

int link_game_invitation(char *out, size_t n, int german)
{
    if (n == 0) return 0;
    out[0] = 0;
    if (!link_game_inviting()) return 0;
    if (lan_hosted) return 1;   /* a LAN race has no key to show: the box says only that its address is copied */
    char text[NET_INVITE_TEXT + 1];
    net_invite_format(text, internet_key);
    snprintf(out, n, "%s %u   %s %s", net_text_of(NET_TEXT_INVITE_PORT, german), (unsigned)L->rt.udp.port, net_text_of(NET_TEXT_INVITE_KEY, german), text);
    crypto_wipe(text, sizeof text);
    return 1;
}

int link_game_invitation_line(char *out, size_t n)
{
    if (n == 0) return 0;
    out[0] = 0;
    if (!link_game_inviting() || n < NET_INVITE_LINE + 1) return 0;
    uint8_t ip[4];
    net_sock_local_ip(ip);
    if (ip[0] == 127) return 0;   /* no LAN address (the loopback's): a line with it would send a guest to itself */
    if (lan_hosted) snprintf(out, n, "%u.%u.%u.%u:%u", ip[0], ip[1], ip[2], ip[3], (unsigned)L->rt.udp.port);   /* no key to add */
    else net_invite_line(out, ip, L->rt.udp.port, internet_key);
    return 1;
}

int link_game_host_mode(uint16_t port, const uint8_t *key)
{
    lan_hosted = 0;   /* a new choice of the way to host: the race hosted is only known once it is open (link_game_lan_hosted) */
    if (command_line_key) return 0;
    const uint16_t want = !command_line_port && port != 0 ? port : lan_port;   /* each type its own port; 0 the game's, --net-port always */
    const int same = key != NULL ? L->rt.udp.host_key == internet_key && memcmp(internet_key, key, sizeof internet_key) == 0
                                 : L->rt.udp.host_key == NULL;
    if (same && L->rt.udp.port == want) return 1;
    kill_service(NULL);   /* the drivers open again as the next search or race asks */
    if (L->rt.udp.host_key == internet_key && key == NULL) port_log("mark:internet_key=dropped\n");
    crypto_wipe(internet_key, sizeof internet_key);
    if (key != NULL) memcpy(internet_key, key, sizeof internet_key);
    L->rt.udp.port = want;
    L->rt.udp.host_key = key != NULL ? internet_key : NULL;
    return 1;
}

static void kill_service(void *ctx);

void link_game_saved_host(const char *address)
{
    if (!L->ready) return;
    /* port (dep115): a keyed line's key is read as a driver opens (net_udp_service.c's protect): the drivers open now are let go so the
     * next search opens them with it, or without the one dropped, whose line is wiped. The service is marked closed for that search
     * (race_net_games_list opens it again only so) */
    const int was_keyed = strchr(host_list.saved, '#') != NULL, keyed = address != NULL && strchr(address, '#') != NULL;
    if (was_keyed) crypto_wipe(host_list.saved, sizeof host_list.saved);
    if (was_keyed || keyed) {
        kill_service(NULL);
        L->services.open = 0;
    }
    net_udp_service_set_hosts(&L->rt.udp, net_host_list_set_saved(&host_list, address));
}

/* port (dep115): a keyed line typed in the Internet game dialog is not kept past the network's shutdown */
static void forget_keyed_host(void)
{
    if (strchr(host_list.saved, '#') == NULL) return;
    crypto_wipe(host_list.saved, sizeof host_list.saved);
    net_udp_service_set_hosts(&L->rt.udp, net_host_list_set_saved(&host_list, NULL));
}

/* --- the menus' lists --- */

static void block_free(void *ctx, uint8_t *p) { (void)ctx, free(p); }

static uint8_t *block_alloc(void *ctx, const char *name, uint32_t size, uint32_t flags)
{
    (void)ctx, (void)name, (void)flags;
    return calloc(1, size);
}

static int32_t services(void *ctx, const NetServicesCallback *cb, int32_t a, int32_t b, uint32_t most)
{
    (void)ctx, (void)a, (void)b, (void)most;
    return net_runtime_get_services(&L->rt, cb);
}

static void kill_service(void *ctx)
{
    (void)ctx;
    net_return_leaving(1);   /* port: its links closed are not the host's doing */
    net_runtime_kill_service(&L->rt, &L->session.s);
    net_return_leaving(0);
    link_entries_sync();
}

static void banner_wait(void *ctx, const char *text, int32_t time) { glue_banner_wait(ctx, text, time); }

static const RaceNetServicesOps SERVICES = { NULL, block_free, block_alloc, services, kill_service, banner_wait };

int32_t link_host_said(void) { return L->ready ? L->rt.host_said : 0; }

int32_t link_services_found(void) { return L->ready && link_service_first() != NULL; }

const char *link_service_first(void)
{
    return (const char *)race_net_services_first(&SERVICES, &L->services, (int16_t)resource_german());
}

const char *link_service_next(void)
{
    return (const char *)race_net_services_next(&SERVICES, &L->services, (int16_t)resource_german());
}

/* port: TNFS_FAKE_NET_PROTOCOL is the test harness's, to play a game of another version */
int link_protocol(void) { return net_protocol_ours(getenv("TNFS_FAKE_NET_PROTOCOL")); }

static int32_t init_service(void *ctx, const uint8_t *service, const char *text)
{
    (void)ctx, (void)service;  /* one driver: UDP */
    const int32_t r = net_runtime_init_service(&L->rt, &L->session, L->game_guid, text, frontend_player_name);
    if (r != 0) net_protocol_put((uint8_t *)L->session.text_3c + NET_PROTOCOL_IN_TEXT, link_protocol());   /* port: a join sends it */
    return r;
}

static void fatal(void *ctx, const char *text) { runtime_message(ctx, text); }
static void keys_on(void *ctx) { (void)ctx; }
static void keys_off(void *ctx) { (void)ctx; }

static int32_t games(void *ctx, const NetGamesCallback *cb, int32_t timeout)
{
    (void)ctx;
    return net_runtime_get_games(&L->rt, &L->session.s, cb, timeout);
}

static int32_t same(void *ctx, NetSession *s, const uint8_t *a, const uint8_t *b)
{
    (void)ctx;
    return net_address_equal(&L->rt.equal, s, a, b);
}

RaceNetGames *link_games(int32_t timeout)
{
    static const RaceNetGamesOps ops = { NULL, kill_service, init_service, fatal, block_alloc, keys_on, keys_off,
                                         games, same };
    L->games.view = L->view;
    box_asking = 1;
    RaceNetGames *const g = race_net_games_list(&ops, &L->games, timeout);
    box_asking = 0;
    L->view = L->games.view;
    return g;
}

static int32_t players(void *ctx, const uint8_t *address, const NetPlayerCallback *cb)
{
    (void)ctx;
    return net_runtime_get_players(&L->rt, &L->session.s, address, cb);
}

RaceNetPlayers *link_players(const uint8_t *address)
{
    static const RaceNetPlayersOps ops = { NULL, block_alloc, keys_on, keys_off, players };
    int16_t key = 0;
    box_asking = 1;
    RaceNetPlayers *const got = race_net_players_get(&ops, &L->players, &key, address);
    box_asking = 0;
    return got;
}

/* port: this file's share of a machine's state, for the sim (link_node.h) */
LINK_NODE_PARTS(link_game_parts, LINK_NODE_PART(link_game), LINK_NODE_PART(picked_host), LINK_NODE_PART(box_asking), LINK_NODE_PART(link_busy),
                LINK_NODE_PART(given_up), LINK_NODE_PART(host_list), LINK_NODE_PART(lan_port), LINK_NODE_PART(command_line_key),
                LINK_NODE_PART(command_line_port), LINK_NODE_PART(internet_key), LINK_NODE_PART(text_own), LINK_NODE_PART(init_hooked),
                LINK_NODE_PART(key_hooked), LINK_NODE_PART(lan_hosted));
