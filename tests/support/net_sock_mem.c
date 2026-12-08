/* The in-memory network (net_sock_mem.h): game/net/net_sock.h for the tests, one world on one virtual clock */
#include "tests/support/net_sock_mem.h"

#include "game/net/net_sock.h"

#include <stdlib.h>
#include <string.h>

enum {
    SOCKETS = 32,
    IN_FLIGHT = 4096,      /* datagrams sent and not yet taken, every socket's */
    SOCKET_HOLDS = 512,    /* one socket's datagrams waiting at most: about what a 256 KB receive buffer holds; more are lost, as a full buffer loses them */
    LARGEST = 512,         /* above any datagram of the driver (NET_UDP_MOST, a seal's overhead, the message word) */
    FIRST_PORT = 49152,    /* port 0 opens from here up */
    TRACE_LINES = 256,
    TRACE_WIDTH = 112,
    NOTHING = 11           /* net_sock_code() after a receive that found nothing */
};

struct NetSock {
    int used;
    uint8_t ip[4];
    uint16_t port;
};

typedef struct {
    int used;
    uint64_t order;          /* sends in their order: the tie-break for one delivery time */
    uint32_t deliver_at;
    NetSock *to;
    uint8_t from[NET_UDP_ADDRESS];
    int n;
    uint8_t bytes[LARGEST];
} Flight;

static struct {
    uint64_t seed, draw, hash, order;
    uint32_t now;
    int node, code;
    uint16_t next_port;
    int dead[NET_MEM_NODES];
    NetMemFaults faults;
    NetMemCounts counts;
    NetSock sockets[SOCKETS];
    Flight flights[IN_FLIGHT];
    char trace[TRACE_LINES][TRACE_WIDTH];
    uint32_t traced;
    int top;                 /* flights[top..] are all free: the scans stop there */
} world;

/* xorshift64*: the world's one random stream, the faults' and the driver's random source alike */
static uint64_t draw(void)
{
    uint64_t x = world.draw;
    x ^= x >> 12, x ^= x << 25, x ^= x >> 27;
    world.draw = x;
    return x * 0x2545F4914F6CDD1DULL;
}

static int chance(int pct) { return pct > 0 && (int)(draw() % 100u) < pct; }

static void hash_bytes(const void *p, size_t n)
{
    const uint8_t *b = p;
    for (size_t i = 0; i < n; i++) world.hash = (world.hash ^ b[i]) * 0x100000001b3ULL;
}

static void note(const char *what, const uint8_t from[NET_UDP_ADDRESS], const uint8_t to_ip[4], uint16_t to_port, const uint8_t *bytes, int n)
{
    hash_bytes(what, strlen(what));
    hash_bytes(&world.now, sizeof world.now);
    hash_bytes(from, 6);
    hash_bytes(to_ip, 4);
    hash_bytes(&to_port, sizeof to_port);
    hash_bytes(bytes, (size_t)n);
    const uint32_t message = n >= 4 ? (uint32_t)bytes[0] << 24 | (uint32_t)bytes[1] << 16 | (uint32_t)bytes[2] << 8 | bytes[3] : 0;
    snprintf(world.trace[world.traced++ % TRACE_LINES], TRACE_WIDTH, "%8u ms %-9s %u.%u.%u.%u:%u -> %u.%u.%u.%u:%u  %d bytes  word %08x", (unsigned)world.now, what,
             from[0], from[1], from[2], from[3], (unsigned)(from[4] << 8 | from[5]), to_ip[0], to_ip[1], to_ip[2], to_ip[3], (unsigned)to_port, n, (unsigned)message);
}

void net_mem_reset(uint64_t seed)
{
    memset(&world, 0, sizeof world);
    world.seed = seed;
    world.draw = seed != 0 ? seed : 0x9E3779B97F4A7C15ULL;   /* xorshift never leaves 0 */
    world.hash = 0xcbf29ce484222325ULL;
    world.node = 1;
    world.next_port = FIRST_PORT;
}

uint64_t net_mem_seed(void) { return world.seed; }
void net_mem_faults(NetMemFaults f) { world.faults = f; }
void net_mem_node(int node) { world.node = node; }
uint32_t net_mem_now_ms(void) { return world.now; }
void net_mem_advance(uint32_t ms) { world.now += ms; }
NetMemCounts net_mem_counts(void) { return world.counts; }
uint64_t net_mem_hash(void) { return world.hash; }

static int node_of(const uint8_t ip[4]) { return ip[0] == 10 && ip[1] == 0 && ip[2] == 0 && ip[3] < NET_MEM_NODES ? ip[3] : 0; }

void net_mem_kill(int node)
{
    if (node > 0 && node < NET_MEM_NODES) world.dead[node] = 1;
}

int net_mem_alive(int node) { return node > 0 && node < NET_MEM_NODES && !world.dead[node]; }

void net_mem_trace(FILE *out, int lines)
{
    fprintf(out, "net_mem: seed %llu, the last %d events:\n", (unsigned long long)world.seed, lines);
    const uint32_t first = world.traced > (uint32_t)lines ? world.traced - (uint32_t)lines : 0;
    const uint32_t oldest = world.traced > TRACE_LINES ? world.traced - TRACE_LINES : 0;
    for (uint32_t i = first > oldest ? first : oldest; i < world.traced; i++) fprintf(out, "  %s\n", world.trace[i % TRACE_LINES]);
}

/* --- net_sock.h --- */

int net_sock_start(void) { return 1; }
void net_sock_stop(void) {}

NetSock *net_sock_open(uint16_t port, int loopback, char why[NET_SOCK_WHY])
{
    (void)loopback;   /* every node is its own machine: no loopback-only binding to model */
    why[0] = '\0';
    const uint8_t ip[4] = { 10, 0, 0, (uint8_t)world.node };
    NetSock *free_one = NULL;
    for (int i = 0; i < SOCKETS; i++) {
        NetSock *const s = &world.sockets[i];
        if (!s->used) {
            if (free_one == NULL) free_one = s;
        } else if (port != 0 && s->port == port && memcmp(s->ip, ip, 4) == 0) {
            snprintf(why, NET_SOCK_WHY, "Address already in use");
            return NULL;
        }
    }
    if (free_one == NULL) return snprintf(why, NET_SOCK_WHY, "net_mem: no socket left"), NULL;
    free_one->used = 1;
    memcpy(free_one->ip, ip, 4);
    free_one->port = port != 0 ? port : world.next_port++;
    return free_one;
}

void net_sock_close(NetSock *s)
{
    if (s == NULL) return;
    for (int i = 0; i < world.top; i++)
        if (world.flights[i].used && world.flights[i].to == s) world.flights[i].used = 0;
    s->used = 0;
}

uint16_t net_sock_port(const NetSock *s) { return s->port; }

static int holding(const NetSock *s)
{
    int n = 0;
    for (int i = 0; i < world.top; i++) n += world.flights[i].used && world.flights[i].to == s;
    return n;
}

static void fly(NetSock *to, const uint8_t from[NET_UDP_ADDRESS], const uint8_t *datagram, int n)
{
    Flight *slot = NULL;
    for (int i = 0; i < IN_FLIGHT && slot == NULL; i++)
        if (!world.flights[i].used) slot = &world.flights[i];
    if (slot != NULL && slot - world.flights >= world.top) world.top = (int)(slot - world.flights) + 1;
    if (slot == NULL || holding(to) >= SOCKET_HOLDS) {
        world.counts.lost++;
        note("full", from, to->ip, to->port, datagram, n);
        return;
    }
    const NetMemFaults *const f = &world.faults;
    const uint32_t span = f->delay_max_ms > f->delay_min_ms ? f->delay_max_ms - f->delay_min_ms : 0;
    slot->used = 1;
    slot->order = world.order++;
    slot->deliver_at = world.now + f->delay_min_ms + (span != 0 ? (uint32_t)(draw() % (span + 1u)) : 0u);
    slot->to = to;
    memcpy(slot->from, from, NET_UDP_ADDRESS);
    slot->n = n;
    memcpy(slot->bytes, datagram, (size_t)n);
}

int net_sock_send(NetSock *s, const uint8_t address[NET_UDP_ADDRESS], const uint8_t *datagram, size_t n)
{
    if (n > LARGEST) return world.code = 40, 0;   /* EMSGSIZE */
    uint8_t from[NET_UDP_ADDRESS] = { 0 };
    memcpy(from, s->ip, 4);
    from[4] = (uint8_t)(s->port >> 8), from[5] = (uint8_t)s->port;
    const uint16_t port = (uint16_t)(address[4] << 8 | address[5]);
    static const uint8_t everyone[4] = { 255, 255, 255, 255 };
    const int broadcast = memcmp(address, everyone, 4) == 0;
    world.counts.sent++;
    note("send", from, address, port, datagram, (int)n);
    if (world.dead[node_of(s->ip)]) return 1;   /* a dead machine's datagrams go nowhere; nobody tells it */
    int reached = 0;
    for (int i = 0; i < SOCKETS; i++) {
        NetSock *const to = &world.sockets[i];
        if (!to->used || to->port != port || (!broadcast && memcmp(to->ip, address, 4) != 0)) continue;
        reached = 1;
        if (world.dead[node_of(to->ip)] || chance(world.faults.loss_pct)) {
            world.counts.lost++;
            note("lost", from, to->ip, to->port, datagram, (int)n);
            continue;
        }
        fly(to, from, datagram, (int)n);
        if (chance(world.faults.dup_pct)) fly(to, from, datagram, (int)n);
    }
    if (!reached) {
        world.counts.lost++;
        note("nobody", from, address, port, datagram, (int)n);
    }
    return 1;   /* UDP: sent is not received */
}

int net_sock_receive(NetSock *s, uint8_t *buf, int size, uint8_t from[NET_UDP_ADDRESS])
{
    Flight *next = NULL;
    for (int i = 0; i < world.top; i++) {
        Flight *const f = &world.flights[i];
        if (!f->used || f->to != s || f->deliver_at > world.now) continue;
        if (next == NULL || f->deliver_at < next->deliver_at || (f->deliver_at == next->deliver_at && f->order < next->order)) next = f;
    }
    if (next == NULL || world.dead[node_of(s->ip)]) return world.code = NOTHING, -1;
    const int n = next->n < size ? next->n : size;
    memcpy(buf, next->bytes, (size_t)n);
    memcpy(from, next->from, NET_UDP_ADDRESS);
    next->used = 0;
    while (world.top > 0 && !world.flights[world.top - 1].used) world.top--;
    world.counts.delivered++;
    note("delivered", from, s->ip, s->port, buf, n);
    return n;
}

int net_sock_code(void) { return world.code; }
int net_sock_nothing_waits(int code) { return code == NOTHING; }
const char *net_sock_error(void) { return world.code == NOTHING ? "nothing waits" : "net_mem: datagram too long"; }

void net_sock_each_broadcast(uint16_t port, void (*each)(void *ctx, const uint8_t address[NET_UDP_ADDRESS]), void *ctx)
{
    uint8_t address[NET_UDP_ADDRESS] = { 255, 255, 255, 255, (uint8_t)(port >> 8), (uint8_t)port };
    each(ctx, address);
}

void net_sock_local_ip(uint8_t ip[4])
{
    ip[0] = 10, ip[1] = 0, ip[2] = 0, ip[3] = (uint8_t)world.node;
}

int net_sock_ip(const char *text, uint8_t ip[4])
{
    unsigned a, b, c, d;
    char tail;
    if (sscanf(text, "%u.%u.%u.%u%c", &a, &b, &c, &d, &tail) != 4 || a > 255 || b > 255 || c > 255 || d > 255) return 0;
    ip[0] = (uint8_t)a, ip[1] = (uint8_t)b, ip[2] = (uint8_t)c, ip[3] = (uint8_t)d;
    return 1;
}

uint32_t net_sock_now_ms(void) { return world.now; }

int net_sock_entropy(uint8_t *out, size_t n)
{
    for (size_t i = 0; i < n; i++) out[i] = (uint8_t)(draw() >> 56);
    return 1;
}

int net_sock_random32(uint32_t *out)
{
    *out = (uint32_t)(draw() >> 32);
    return 1;
}
