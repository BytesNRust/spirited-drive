/* port: the address a player types or pastes to join a host the broadcast does not reach (not an exe function).
 * Outside text: only a numeric IPv4 address with an optional port is taken; no host names (a lookup can stall the game). */
#ifndef TNFS_NET_ADDRESS_H
#define TNFS_NET_ADDRESS_H

#include <stddef.h>
#include <stdint.h>

enum {
    NET_ADDRESS_PORT = 15000,   /* the game's port, when none is given */
    NET_ADDRESS_MAX_TEXT = 255, /* the most the field holds and the parser reads */
    NET_ADDRESS_TEXT = 42       /* "255.255.255.255:65535#K7QM-2FXD-9RTA-HC4P" and its end */
};

/* text[0..n) (not necessarily terminated; spaces, tabs and line ends at both ends are trimmed) as "a.b.c.d" or "a.b.c.d:port".
 * An invite line, "a.b.c.d[:port]#KEY" (net_invite.h: any case, hyphens optional), is the same address with its key written the one way.
 * Returns 1 and writes the canonical "a.b.c.d:port" (or "a.b.c.d:port#K7QM-2FXD-9RTA-HC4P") to out, or returns 0 and leaves out an empty string.
 * Refused: anything else, a first number of 0 or 224 and up (not a host), ports out of 1..65535, leading zeros. */
int net_address_parse(const char *text, size_t n, char out[NET_ADDRESS_TEXT]);

/* 1 when `address` (the UDP driver's: the IP's four bytes, then the port's two, high first) is the host of `line`, a canonical line as
 * net_address_parse writes it, with its key or not; 0 for any other line, "" and NULL included */
int net_address_is(const char *line, const uint8_t address[6]);

#endif
