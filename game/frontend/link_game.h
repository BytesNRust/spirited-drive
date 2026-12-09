/* The link game over the network (glue, no oracle): the race_net functions
 * (game/race/race_net*.c) and the network menus' calls run on the transport
 * (game/net/net_runtime.c) with the original's globals kept here. The words
 * the menus already share stay in menu_words: 0052b312 link_game (playing a
 * link game), 0052b314 link_lost (dropped), 00524e7b mode_menu (this machine
 * hosts), 0052b31a redraw, 004fbb0c intro_seen (this machine's side: 1 the
 * host), 004fbb08 single (the slot the host gave this machine). */
#ifndef TNFS_LINK_GAME_H
#define TNFS_LINK_GAME_H

#include "game/net/net_runtime.h"
#include "game/race/race_net.h"
#include "game/race/race_net_games.h"
#include "game/race/race_net_players.h"
#include "game/race/race_net_services.h"
#include "game/race/race_state.h"

#include <stddef.h>
#include <stdint.h>

typedef struct LinkGame {
    NetRuntime rt;
    NetSessionRecord session;              /* 0050a260 */
    int16_t view;                          /* 0052b316: only watching */
    int16_t unknown_52b302, unknown_52b318;
    int16_t unknown_4bc6ac, unknown_4bc6dc;
    int32_t unknown_4bcb94, joined;        /* 004bcb94, 0050a5a8 */
    uint16_t counted;                      /* port: the entries whose machine is already off `joined` and `counts` (race_net_drop) */
    RaceNetCounts counts;                  /* 004bc6d8 / 004bc6da */
    int16_t flags_a[RACE_NET_FLAGS_A], flags_b[RACE_NET_FLAGS_B];  /* 0050a5ac, 0050a5c2 */
    uint8_t state[RACE_NET_STATE];         /* 004f8164 */
    uint8_t incoming[RACE_NET_STATE];      /* 004f81d8 */
    uint8_t settings[RACE_NET_SETTINGS];   /* 004f8250 */
    int16_t stand_ins[1 + RACE_NET_PLAYERS];  /* 004f829e: the kind word, then 004f82a0's eight */
    int16_t lost[RACE_NET_PLAYERS];        /* port: a guest the host gave up (a link lost, a drop, the idle limit): out of the segments after, as the exe's link test (004fb7fa's entry down) says; one that stood itself in is not */
    uint8_t session_name[RACE_NET_SESSION_NAME];  /* 0050a320 */
    int32_t unknown_50a360;
    RaceNetQueue queue;                    /* 0050a368..: its words past the asks copied in for each call */
    uint32_t links[RACE_NET_LINK_ROOM];    /* 0050a578 */
    RaceNetLink entries[RACE_NET_ENTRIES]; /* 0050a5dc */
    NetPacketHandle handles[RACE_NET_ENTRIES];    /* the transport's view of each entry */
    uint8_t peers[RACE_NET_ENTRIES][NET_ADDRESS];
    uint8_t tags[RACE_NET_TAGS];           /* 0050a978 */
    int32_t pings[RACE_NET_PINGS_CLEARED]; /* 004f8108 */
    int32_t unknown_4f8138[RACE_NET_WORDS_4F8138];
    int32_t deadline;                      /* 004f8158 */
    int16_t sets[1 + RACE_NET_SET_WORDS];  /* 0052b2b2, then 0052b2b4's eight (004465e4 reads [-1]) */
    uint8_t setup[RACE_NET_SETUP];         /* 004fb7bc, the players' records 004fb7f8 at its +0x3c */
    uint8_t trailer[RACE_NET_SETUP_TRAILER_MAX];   /* port: the host's rules after the setup (session_rules.h) */
    int32_t trailer_size;
    int session_known;                     /* port: the host's rules came with the last setup, or this machine is the host */
    uint8_t chat[RACE_NET_CHAT_LINES][RACE_NET_CHAT_LINE];  /* 004b7a30 */
    int16_t chat_line, chat_arrived;       /* 004b905f, 004b9062 */
    RaceNetServices services;              /* 004bc6c0.. */
    RaceNetGamesState games;               /* 004bc6c4.. */
    RaceNetPlayers players;                /* 004bc6cc.. */
    uint8_t game_guid[NET_GUID];           /* 004bc6b0 */
    InputQueue *queues;                    /* 004faa7c: the race's, else spare ones */
    PlayerRecord *records;                 /* 0051cc54: the race's, else spare ones */
    int32_t racers;                        /* 004fb7dc */
    void (*stand_in)(int16_t player);      /* 0041019c, NULL outside the race */
    /* the race's kinds 2 (004395cc) and 3 (004109e4), NULL outside the race */
    void (*race_message)(int16_t kind, uint32_t link, const uint8_t *data, int32_t size);
    int ready;                             /* link_game_init ran */
} LinkGame;

extern LinkGame link_game;

/* Before the menus (main.c): the UDP port to bind (0: the default) and the
 * direct hosts ("a.b.c.d:port", NULL-terminated, or NULL) a search also asks */
void link_game_init(uint16_t port, const char *const *hosts);

/* port: this machine hosts an encrypted game: every driver opened from now on seals its datagrams with the invite key (10 bytes, copied) and answers only
 * guests that prove it. After link_game_init, before the network runs. */
void link_game_host_key(const uint8_t key[10]);
/* port: the copy link_game_host_key kept is wiped and the service opens no encrypted game after it. The game's exit calls it (the copy's
 * first keeping sets the hook); calling it again, or with no key kept, does nothing. */
void link_game_forget_key(void);

/* port: an internet race's port unless the player chose another (Host a race, Internet) */
enum { LINK_INTERNET_PORT = 9496 };

/* port: Host a race's choice, before link_games opens the service again: with `key` (10 bytes, copied) the drivers opened next host an
 * encrypted internet race on `port`, with NULL a LAN race on it (0: the port link_game_init bound; --net-port's, when given, always). A
 * service open in another way is closed
 * first; one already open this way stays. 0, and nothing changed, when the command line's key (link_game_host_key) rules. */
int link_game_host_mode(uint16_t port, const uint8_t *key);

/* port: the race this machine hosts (an internet race's key, or a LAN race): its invitation, "Port: N   Key: K" (empty for a LAN race: no key), into `out` (n bytes);
 * 0, and `out` empty, when no such race is hosted. The caller wipes it (crypto_wipe) when done. */
int link_game_invitation(char *out, size_t n, int german);
/* port: the same race's address line for a guest to paste, "a.b.c.d:port#KEY" (this machine's LAN address, the race's port and key), into `out`
 * (NET_INVITE_LINE + 1 bytes); 0, and `out` empty, when no such race is hosted. The caller wipes it. */
int link_game_invitation_line(char *out, size_t n);
int link_game_inviting(void);   /* 1 when link_game_invitation has one */
void link_game_lan_hosted(int hosted);   /* port: Host a race opened a LAN race (1): its address line and "Port: N" are the invitation, no key; link_game_host_mode ends it */
int link_game_sealed_host(void);   /* 1 when the open drivers all host an encrypted game (net_udp_service_sealed_host) */
uint16_t link_game_command_line_port(void);   /* --net-port's port (link_game_init's), 0 when not given */
int link_game_command_line_key(void);         /* 1 when the command line's key (link_game_host_key) rules every race */

/* port: the player's saved address ("a.b.c.d:port", net_address.h; "" or NULL none) is asked too, by every search from now on, beside the
 * direct hosts of link_game_init; a search under way asks it at its next ask. An invitation line ("a.b.c.d:port#KEY", the Internet game
 * dialog's, never saved) is asked encrypted: the drivers open are let go, as they are when a keyed line is dropped (its text wiped) */
void link_game_saved_host(const char *address);

/* 00475c14(0) while the network runs: the OS events, then the transport's services */
void link_service(void);

/* The network menus' calls */
int32_t link_services_found(void);                 /* 00442514 not NULL */
int32_t link_host_said(void);                      /* port: how the joined game's host ended it (NetRuntime's host_said) */
const char *link_service_first(void);              /* 00442514 */
const char *link_service_next(void);               /* 004425a0 */
RaceNetGames *link_games(int32_t timeout);         /* 00442684 */
int link_protocol(void);                           /* port: the network protocol number this game speaks (net_protocol.h) */
RaceNetPlayers *link_players(const uint8_t *address);  /* 004428fc */
int32_t link_host(const char *name);               /* 00442970 */
int32_t link_connect(const uint8_t *address);      /* 00442ad0 */
int link_connect_cancelled(void);                  /* port: the last link_connect ended because the player backed out with Esc */
void link_give_up(void);                           /* 00446220 */
void link_close(void);                             /* 004373c4's 00446220 when the network game ends */
const char *link_race_end_text(const char *text, char *out, size_t size);   /* port: the host alone's race end text (net_others.h) */
void link_say_others(void);                        /* port: after a race, the others who left, once each */
int link_reopen_after_race(void);                  /* port: a host whose race ended with its guests in the game takes joins again (1) */
int link_reopen_alone(void);                       /* port: a host whose guests all left the race stays in its game, open again (1) */
/* port: the picked race's host player, named by the join banners ("" none) */
void link_picked_name(const char *name);

/* The race's messages to the others (00445e00) and a slot dropped (004463ec) */
void link_send(uint32_t link, const uint8_t *data, int32_t size);
void link_drop(int16_t slot);

/* 0040a3f0: a chat message into the lines (from a link, or this machine's own when it hosts) */
void link_chat_in(uint32_t link, const uint8_t *data);

/* 00410b7c: the deadline 00410bac's waits give up at (RACE_NET_NO_DEADLINE: none) */
void link_deadline(int32_t ticks);

#endif
