/* port: the words of the Multiplayer screen and its journeys, English and German (German letters in the CD fonts' code page 437), from
 * notes/network-setup-ux-2026-11-30.md. */
#ifndef TNFS_NET_TEXTS_H
#define TNFS_NET_TEXTS_H

#include <stddef.h>
#include <stdint.h>

typedef enum {
    NET_TEXT_TITLE,
    NET_TEXT_HOST, NET_TEXT_HOST_SUB, NET_TEXT_JOIN, NET_TEXT_JOIN_SUB, NET_TEXT_WATCH, NET_TEXT_WATCH_SUB,
    NET_TEXT_SEARCHING, NET_TEXT_NO_RACES,
    NET_TEXT_OPEN, NET_TEXT_HOST_FAILED, NET_TEXT_NO_NETWORK,
    NET_TEXT_JOINING, NET_TEXT_JOINED, NET_TEXT_NO_ANSWER,   /* these three name the host's player: net_text_named */
    NET_TEXT_FULL, NET_TEXT_NO_ROOM,
    NET_TEXT_OTHER_VERSION, NET_TEXT_UPDATE_LATEST, NET_TEXT_TURNED_AWAY,
    NET_TEXT_YOU_LEFT, NET_TEXT_HOST_CLOSED, NET_TEXT_HOST_LOST,   /* why a guest is back from a game (net_return.h) */
    NET_TEXT_OTHER_LEFT, NET_TEXT_OTHER_LOST, NET_TEXT_OTHER_LEFT_OPEN,   /* the other players who left a race: name the player (net_others.h) */
    NET_TEXT_ADDRESS, NET_TEXT_LIST_TITLE, NET_TEXT_ADDRESS_TITLE, NET_TEXT_NOT_ADDRESS, NET_TEXT_NO_CLIPBOARD,   /* join by address (addr_box.h) */
    /* the Join / Watch screen's rows and what it says (join_glue.h): English only, the German is the English until the game is translated */
    NET_TEXT_CONNECTION_TYPE, NET_TEXT_LAN, NET_TEXT_INTERNET, NET_TEXT_HOST_IP, NET_TEXT_PORT, NET_TEXT_KEY, NET_TEXT_SEARCH_RACES,
    NET_TEXT_CONNECT, NET_TEXT_NOT_IP, NET_TEXT_NOT_PORT, NET_TEXT_NOT_KEY, NET_TEXT_TYPE_IP, NET_TEXT_CONNECTING, NET_TEXT_NOT_THERE,
    NET_TEXT_NOT_THERE_CHECK,
    /* the Host a race screen's (host_glue.h): English only, as the Join screen's */
    NET_TEXT_HOST_RACE, NET_TEXT_NOT_HOST_PORT, NET_TEXT_FORWARD, NET_TEXT_FORWARD_TO, NET_TEXT_PUBLIC_IP, NET_TEXT_PUBLIC_IP_WHERE,
    NET_TEXT_LAN_IP, NET_TEXT_LAN_IP_WHO,   /* the HOST IP is the LAN one; who joins with it */
    NET_TEXT_INVITE_PORT, NET_TEXT_INVITE_KEY, NET_TEXT_INVITE_COPIED,   /* an internet race's invitation */
    NET_TEXT_INVITE_BUTTON,   /* its button on Control Central, which shows it again */
    NET_TEXT_COUNT
} NetText;

const char *net_text_of(NetText id, int german);
/* a text with the host player's name in it, cut to out's size */
void net_text_named(NetText id, int german, const char *name, char *out, size_t size);

/* The original's network banner at its exe address (race_net_session.h) in the screen's words, into out: the race opened or not, and with the
 * picked race's host player in `name`, joining it, joined or no answer. NULL: the original's text stands. */
const char *net_text_banner(uint32_t at, const char *name, char *out, size_t size);

typedef enum { NET_ON_MAC, NET_ON_WINDOWS, NET_ON_LINUX } NetPlatform;
enum { NET_CHECK_LINES = 10, NET_CHECK_TEXT = 40 };

/* "None found:" and under it what the player can check; the platform's own line where it has one; the address of this computer last, under
 * its label (left out with its label when `address` is empty). Returns the lines used; line 0 is the header. */
int net_check_lines(int german, NetPlatform platform, const char *version, const char *address, char lines[NET_CHECK_LINES][NET_CHECK_TEXT]);

/* port: how much of `text` fits `max_w` wide on one line: the length of the longest prefix that ends before a space and is no wider
 * (`width` measures n bytes of a string), the first word if even that is too wide, the whole text when it fits. The rest starts after
 * the space. */
typedef int (*NetTextWidth)(void *ctx, const char *text, size_t n);
size_t net_text_fit(const char *text, int max_w, NetTextWidth width, void *ctx);

#endif
