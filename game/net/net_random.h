/* port: bytes from the system's random source, for the keys of the encrypted games (game/net/net_seal.c). No random source, no
 * encrypted game: a failure is reported and nothing weaker is used in its place. */
#ifndef TNFS_NET_RANDOM_H
#define TNFS_NET_RANDOM_H

#include <stddef.h>
#include <stdint.h>

/* Fills out[0..n) and returns 1; returns 0 when the system gave no bytes (out is then wiped). n may be any size, also 0. */
int net_random_fill(uint8_t *out, size_t n);

#endif
