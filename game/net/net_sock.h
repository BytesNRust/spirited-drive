/* port: the network driver's one door to the system (game/net/net_udp.c keeps the logic: hosts, the encrypted game's links, the held queue, its log).
 * game/net/net_sock_os.c is the real one: POSIX sockets, Winsock on Windows, nothing in a browser; it is the library tnfs_net_os, which the exe and every
 * test that links tnfs_game take. A test that runs several games in one process on one clock links its own (tests/support) and tnfs_game_logic instead.
 * An address is the protocol's (NET_UDP_ADDRESS bytes: IPv4 and port in network order, then zeros). */
#ifndef TNFS_NET_SOCK_H
#define TNFS_NET_SOCK_H

#include "game/net/net_udp.h"

#include <stddef.h>
#include <stdint.h>

typedef struct NetSock NetSock;

enum { NET_SOCK_WHY = 128 };   /* the words of an open that failed, or the log lines of one that succeeded with less than it asked */

/* Winsock counts these: one net_sock_stop for each net_sock_start that succeeded (POSIX: nothing to do) */
int net_sock_start(void);
void net_sock_stop(void);

/* A non-blocking datagram socket on `port` (0: any), broadcast allowed, the port its own (Windows), bound to the loopback when `loopback`, else to every
 * interface; undelivered datagrams are not reported to the next receive (Windows). NULL when it could not be had, with the reason in `why`
 * ("Address already in use" for a port in use); else `why` holds the lines to log for what stayed as it was (Windows: a report that stays on), or "" */
NetSock *net_sock_open(uint16_t port, int loopback, char why[NET_SOCK_WHY]);
void net_sock_close(NetSock *s);
uint16_t net_sock_port(const NetSock *s);   /* the bound port, host order */

/* 1 when the whole datagram left; else 0, net_sock_code() and net_sock_error() say why */
int net_sock_send(NetSock *s, const uint8_t address[NET_UDP_ADDRESS], const uint8_t *datagram, size_t n);
/* The next datagram into `buf` (a longer one cut to `size`) and its sender, its length; -1 with none or on an error (net_sock_code(): net_sock_nothing_waits
 * says which) */
int net_sock_receive(NetSock *s, uint8_t *buf, int size, uint8_t from[NET_UDP_ADDRESS]);
int net_sock_code(void);
int net_sock_nothing_waits(int code);
const char *net_sock_error(void);

/* Calls `each` with every up, broadcasting interface's own broadcast address on `port` (host order) */
void net_sock_each_broadcast(uint16_t port, void (*each)(void *ctx, const uint8_t address[NET_UDP_ADDRESS]), void *ctx);
/* The LAN address a datagram to the internet would leave from (network order), else the loopback's */
void net_sock_local_ip(uint8_t ip[4]);
/* An IPv4 text ("192.168.1.20") into its 4 bytes (network order): 0 when it is not one */
int net_sock_ip(const char *text, uint8_t ip[4]);

/* A clock that only goes on, in ms (it wraps) */
uint32_t net_sock_now_ms(void);
/* The system's random source: `n` bytes (1), or zeros and 0 when it fails; and one word (net_udp_random) */
int net_sock_entropy(uint8_t *out, size_t n);
int net_sock_random32(uint32_t *out);

#endif
