/* port: the one address the player joins by, kept in a file of the player's folder (not an exe function). It is the machine's: the same in
 * every mode, and asked on every search together with the broadcast. */
#ifndef TNFS_NET_ADDRESS_SAVED_H
#define TNFS_NET_ADDRESS_SAVED_H

#include "game/net/net_address.h"

#define NET_ADDRESS_FILE "net_address.txt"

/* The saved address as "a.b.c.d:port" in out: 1, or 0 (and an empty out) when there is none or the file holds anything but one good address. */
int net_address_saved_get(char out[NET_ADDRESS_TEXT]);

/* Saves `text` (net_address_parse's rules) in place of the saved one; an empty or blank line forgets it. 1 done; 0 not an address
 * (the saved one stays) or the file could not be written. */
int net_address_saved_set(const char *text);

#endif
