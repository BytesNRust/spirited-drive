/* Several games' network layers in one process (net_sim.c): each node a machine with its NetRuntime and session, all on the in-memory network
 * (net_sock_mem.h) and its one clock. A step is 10 ms (one runtime tick): the clock goes on, then every live node is serviced, in node order. A wait of the
 * library (a join, a search) runs the other nodes too, 1 ms a turn, as other machines go on meanwhile. Nothing reads the wall clock. */
#ifndef TNFS_NET_SIM_H
#define TNFS_NET_SIM_H

#include "game/net/net_runtime.h"
#include "tests/support/net_sock_mem.h"

#include <stdint.h>

enum {
    NET_SIM_NODES = 4,
    NET_SIM_PORT = 7777,   /* every node's: a LAN game's broadcast reaches the others */
    NET_SIM_STEP_MS = 10
};

typedef struct {
    NetRuntime rt;
    NetSessionRecord rec;
    int node;          /* its machine: 10.0.0.node */
    int alive;         /* serviced; 0 once killed or closed */
    int down;          /* its service killed (closed, or the run stopped) */
    int joins;         /* a host's: joins its accept hook took */
} NetSimNode;

/* `nodes` machines (at most NET_SIM_NODES), each with its service up; the world reset with `seed` and `faults` */
void net_sim_start(int nodes, uint64_t seed, NetMemFaults faults);
NetSimNode *net_sim_node(int i);   /* 0 .. nodes-1 */
int net_sim_nodes(void);

void net_sim_step(void);
void net_sim_steps(int n);
uint32_t net_sim_ticks(void);   /* the runtimes' clock: ms / 10 */

/* Node i hosts a game ("Sim race", 4 seats): 1 when made */
int net_sim_host(int i);
/* Node i finds the game on the LAN and joins it: 1 when joined */
int net_sim_join(int i);

/* Node i stops with no word to anyone (a killed process) */
void net_sim_kill(int i);
/* Node i leaves its game and stops its service, as the game's quit does */
void net_sim_close(int i);

/* Players the host node holds, and whether node j is one */
int net_sim_seats(int host);
int net_sim_seated(int host, int j);

/* Every node's service killed and the world left as it is (its trace still there) */
void net_sim_stop(void);

#endif
