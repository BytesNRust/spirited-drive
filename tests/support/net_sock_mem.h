/* An in-memory network for the deterministic network tests: game/net/net_sock.h answered by one world in this process, on one virtual clock, with
 * seeded faults. No system socket, no wall clock, no system entropy: the same seed and the same calls give the same datagrams in the same order.
 * Linked only into tests, with tnfs_game_logic and never tnfs_net_os (CMakeLists.txt checks the exe never takes it).
 *
 * A machine is a node: sockets opened while node n is current are at 10.0.0.n, and node n's local address is that. A datagram to 255.255.255.255 reaches
 * every socket bound to its port (the sender's own too, as a LAN gives it back). */
#ifndef TNFS_NET_SOCK_MEM_H
#define TNFS_NET_SOCK_MEM_H

#include <stdint.h>
#include <stdio.h>

enum { NET_MEM_NODES = 8 };

typedef struct {
    int loss_pct;           /* each datagram lost with this chance */
    int dup_pct;            /* each datagram that goes delivered twice with this chance */
    uint32_t delay_min_ms;  /* each copy delivered this long after it was sent, picked in [min, max]: a wider range reorders */
    uint32_t delay_max_ms;
} NetMemFaults;

/* A new world: no socket, the clock at 0, the random source and the faults' draws from `seed`, no faults */
void net_mem_reset(uint64_t seed);
uint64_t net_mem_seed(void);
void net_mem_faults(NetMemFaults f);

/* The node whose sockets open next and whose local address the driver asks for: 1 .. NET_MEM_NODES-1 */
void net_mem_node(int node);

uint32_t net_mem_now_ms(void);
void net_mem_advance(uint32_t ms);

/* A machine gone without a word (killed): what it sends and what is sent to it is lost from now on */
void net_mem_kill(int node);
int net_mem_alive(int node);

/* Datagrams sent, delivered, and lost (to a fault, a dead node, a full queue, a port nobody holds) so far */
typedef struct {
    uint32_t sent, delivered, lost;
} NetMemCounts;
NetMemCounts net_mem_counts(void);

/* A hash of every send, loss and delivery so far (time, addresses, bytes): two runs that did the same give the same */
uint64_t net_mem_hash(void);

/* The last `lines` events, oldest first, and the seed */
void net_mem_trace(FILE *out, int lines);

#endif
