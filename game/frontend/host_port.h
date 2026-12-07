/* port: the port an internet race is hosted on (not an exe function; a LAN race keeps NET_ADDRESS_PORT). HOST_PORT_INTERNET until the player
 * types another on Host a race's INTERNET choice; kept in a file of the player's folder, the machine's (the same in every mode), written only
 * when it changes. */
#ifndef TNFS_HOST_PORT_H
#define TNFS_HOST_PORT_H

#include <stddef.h>

#define HOST_PORT_FILE "net_host_port.txt"          /* the internet race's */
#define HOST_PORT_LAN_FILE "net_host_port_lan.txt"  /* the LAN race's */

enum {
    HOST_PORT_LAN = 9495,        /* NET_ADDRESS_PORT, the game's port */
    HOST_PORT_INTERNET = 9496,   /* IANA: 9451-9499 unassigned (registry of 2026-11-30) */
    HOST_PORT_MIN = 1024,        /* below it the system's ports, which a player's game cannot open everywhere */
    HOST_PORT_MAX = 65535,
    HOST_PORT_DIGITS = 5
};

/* The port `text` (n bytes, a line end after it allowed) names: HOST_PORT_MIN..HOST_PORT_MAX in at most HOST_PORT_DIGITS digits; 0 otherwise */
int host_port_parse(const char *text, size_t n);

/* The saved port of a LAN race (internet 0) or an internet race (1): its own file's, or HOST_PORT_LAN / HOST_PORT_INTERNET when there is
 * none or the file holds anything but one good port */
int host_port_saved(int internet);

/* Saves `port` for the type when it differs from the saved one: 1 done (or nothing to do), 0 not a port or the file could not be written */
int host_port_save(int internet, int port);

#endif
