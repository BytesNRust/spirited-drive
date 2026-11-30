/* port: the words of the Multiplayer screen and its journeys, English and German (German letters in the CD fonts' code page 437), from
 * notes/network-setup-ux-2026-11-30.md. */
#ifndef TNFS_NET_TEXTS_H
#define TNFS_NET_TEXTS_H

#include <stddef.h>

typedef enum {
    NET_TEXT_TITLE,
    NET_TEXT_HOST, NET_TEXT_HOST_SUB, NET_TEXT_JOIN, NET_TEXT_JOIN_SUB, NET_TEXT_WATCH, NET_TEXT_WATCH_SUB,
    NET_TEXT_SEARCHING, NET_TEXT_NO_RACES,
    NET_TEXT_OPEN, NET_TEXT_HOST_FAILED, NET_TEXT_NO_NETWORK,
    NET_TEXT_JOINING, NET_TEXT_JOINED, NET_TEXT_NO_ANSWER,   /* these three name the host's player: net_text_named */
    NET_TEXT_FULL, NET_TEXT_NO_ROOM,
    NET_TEXT_COUNT
} NetText;

const char *net_text_of(NetText id, int german);
/* a text with the host player's name in it, cut to out's size */
void net_text_named(NetText id, int german, const char *name, char *out, size_t size);

typedef enum { NET_ON_MAC, NET_ON_WINDOWS, NET_ON_LINUX } NetPlatform;
enum { NET_CHECK_LINES = 9, NET_CHECK_TEXT = 40 };

/* "None found:" and under it what the player can check; the platform's own line where it has one; the address of this computer last, under
 * its label (left out with its label when `address` is empty). Returns the lines used; line 0 is the header. */
int net_check_lines(int german, NetPlatform platform, const char *version, const char *address, char lines[NET_CHECK_LINES][NET_CHECK_TEXT]);

#endif
