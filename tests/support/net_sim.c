/* Several games' network layers on the in-memory network (net_sim.h) */
#include "tests/support/net_sim.h"

#include "game/net/net_session.h"

#include <stdio.h>

#include <string.h>

static const uint8_t GUID[NET_GUID] = "TNFS sim test!";

static struct {
    int count;
    NetSimNode nodes[NET_SIM_NODES];
} sim;

static uint32_t sim_ticks(void *ctx) { return (void)ctx, net_mem_now_ms() / NET_SIM_STEP_MS; }
uint32_t net_sim_ticks(void) { return sim_ticks(NULL); }

static void service_all(void)
{
    for (int i = 0; i < sim.count; i++)
        if (sim.nodes[i].alive) net_runtime_service(&sim.nodes[i].rt);
}

/* A wait of one node's library: 1 ms, and every machine goes on meanwhile (the waiting one's own service is skipped by the runtime while it serves) */
static void sim_yield(void *ctx)
{
    (void)ctx;
    net_mem_advance(1);
    service_all();
}

static int32_t sim_accept(void *ctx, int32_t fn, NetSession *s, uint8_t *record)
{
    (void)fn, (void)s, (void)record;
    ((NetSimNode *)ctx)->joins++;
    return 1;
}

void net_sim_start(int nodes, uint64_t seed, NetMemFaults faults)
{
    memset(&sim, 0, sizeof sim);
    net_mem_reset(seed);
    net_mem_faults(faults);
    net_mem_advance(1000);   /* a clock that is not at 0, as a machine's is not */
    sim.count = nodes > NET_SIM_NODES ? NET_SIM_NODES : nodes;
    for (int i = 0; i < sim.count; i++) {
        NetSimNode *const n = &sim.nodes[i];
        n->node = i + 1;
        n->alive = 1;
        net_mem_node(n->node);
        net_runtime_init(&n->rt, NET_SIM_PORT, NULL, n, sim_ticks);
        n->rt.yield = sim_yield, n->rt.accept = sim_accept;
        char name[8];
        snprintf(name, sizeof name, "node%d", n->node);
        net_runtime_init_service(&n->rt, &n->rec, GUID, name, name);
    }
}

NetSimNode *net_sim_node(int i) { return &sim.nodes[i]; }
int net_sim_nodes(void) { return sim.count; }

void net_sim_step(void)
{
    net_mem_advance(NET_SIM_STEP_MS);
    service_all();
}

void net_sim_steps(int n)
{
    for (int i = 0; i < n; i++) net_sim_step();
}

int net_sim_host(int i)
{
    NetSimNode *const n = &sim.nodes[i];
    uint8_t params[NET_GAME_PARAMS] = "Sim race";
    params[0x40] = 4;
    return net_runtime_new_game(&n->rt, &n->rec.s, params, "", 0x442ec0) == 1;
}

typedef struct {
    int found;
    uint8_t address[NET_ADDRESS];
} Found;

static int32_t found_game(void *ctx, NetSession *s, const uint8_t *info, int32_t players, uint8_t *address)
{
    Found *const f = ctx;
    (void)s, (void)players;
    if (strcmp((const char *)info, "Sim race") != 0) return 1;
    f->found = 1;
    memcpy(f->address, address, NET_ADDRESS);
    return 0;   /* the first one heard: there is one */
}

int net_sim_join(int i)
{
    NetSimNode *const n = &sim.nodes[i];
    for (int attempt = 0; attempt < 5; attempt++) {   /* a search can miss every answer on a lossy network: the player looks again */
        Found f = { 0 };
        const NetGamesCallback cb = { &f, found_game };
        net_runtime_get_games(&n->rt, &n->rec.s, &cb, 200);
        if (f.found && net_runtime_set_game(&n->rt, &n->rec.s, f.address, "") > 0) return 1;
    }
    return 0;
}

void net_sim_kill(int i)
{
    net_mem_kill(sim.nodes[i].node);
    sim.nodes[i].alive = 0;
}

void net_sim_close(int i)
{
    NetSimNode *const n = &sim.nodes[i];
    net_runtime_end_game(&n->rt, &n->rec.s);
    net_runtime_shutdown(&n->rt);
    net_runtime_kill_service(&n->rt, &n->rec.s);
    n->alive = 0, n->down = 1;
}

int net_sim_seats(int host)
{
    const NetServer *const v = sim.nodes[host].rec.s.server;
    if (v == NULL) return 0;
    int seats = 0;
    for (uint32_t p = v->players; p != 0; p &= p - 1) seats++;
    return seats;
}

int net_sim_seated(int host, int j)
{
    const NetServer *const v = sim.nodes[host].rec.s.server;
    if (v == NULL) return 0;
    for (int k = 0; k < 32; k++) {
        const uint8_t *const e = v->entries + k * NET_PLAYER_SIZE;
        if ((v->players >> k & 1) != 0 && e[0] == 10 && e[1] == 0 && e[2] == 0 && e[3] == sim.nodes[j].node) return 1;
    }
    return 0;
}

void net_sim_stop(void)
{
    for (int i = 0; i < sim.count; i++) {
        NetSimNode *const n = &sim.nodes[i];
        if (n->down) continue;   /* closed: its service is down already */
        n->down = 1;
        n->alive = 0;   /* a killed machine's memory is freed here; what it sends is lost, as it is dead */
        net_runtime_shutdown(&n->rt);
        net_runtime_kill_service(&n->rt, &n->rec.s);
    }
}
