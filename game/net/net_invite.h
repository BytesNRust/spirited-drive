/* port: the text of an invite key (not an exe function): 80 bits as 16 Crockford base32 symbols, "K7QM-2FXD-9RTA-HC4P", and the
 * "IP:PORT#KEY" line it may follow. Pure functions on bytes and text; the key's bytes come from the caller. */
#ifndef TNFS_NET_INVITE_H
#define TNFS_NET_INVITE_H

#include <stddef.h>
#include <stdint.h>

enum {
    NET_INVITE_BYTES = 10, /* 80 bits */
    NET_INVITE_TEXT = 19,  /* "K7QM-2FXD-9RTA-HC4P" (its end not counted) */
    NET_INVITE_LINE = 41   /* "255.255.255.255:65535#K7QM-2FXD-9RTA-HC4P" (its end not counted) */
};

/* key as upper case symbols in four groups of four, big-endian (the first symbol is the top five bits of byte 0); NUL ended. */
void net_invite_format(char out[NET_INVITE_TEXT + 1], const uint8_t key[NET_INVITE_BYTES]);

/* The line a host gives its guests: "a.b.c.d:port#KEY" (ip in network order, port in host order); NUL ended. */
void net_invite_line(char out[NET_INVITE_LINE + 1], const uint8_t ip[4], uint16_t port, const uint8_t key[NET_INVITE_BYTES]);

/* text[0..n) as exactly 16 symbols: any case, O reads as 0, I and L as 1, hyphens and spaces anywhere are skipped; U and anything
 * else is refused. Returns 1 and writes key, or returns 0 and leaves key all zeros. */
int net_invite_parse(uint8_t key[NET_INVITE_BYTES], const char *text, size_t n);

/* line[0..n) as "ADDRESS" or "ADDRESS#KEY" (the address is not checked here). No '#': returns 0, *address_n = n, key untouched.
 * A '#' and a good key: returns 1, *address_n = the length before the '#'. A '#' and a bad key (a second '#' is bad): returns -1, key zeros. */
int net_invite_split(const char *line, size_t n, size_t *address_n, uint8_t key[NET_INVITE_BYTES]);

#endif
