/* The port's UDP network driver (net_udp.h): POSIX sockets, Winsock on Windows */
#define _POSIX_C_SOURCE 200809L
#define _DARWIN_C_SOURCE
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>   /* before anything that brings windows.h */
#include <ws2tcpip.h>
#include <iphlpapi.h>
#endif
#include "game/net/net_udp.h"

#include "game/net/net_queue.h"
#include "game/net/net_random.h"
#include "game/net/net_seal_peers.h"
#include "game/net/net_server.h"
#include "game/net/net_udp_log.h"
#include "game/sys/port_log.h"

#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#if defined(__EMSCRIPTEN__)

/* No UDP sockets in a browser */
int32_t net_udp_present(void) { return 0; }
int32_t net_udp_local(char out[NET_UDP_IP_TEXT]) { return out[0] = '\0', 0; }
int32_t net_udp_random(uint32_t *out) { return (void)out, 0; }
NetUdp *net_udp_open(uint16_t port) { return (void)port, NULL; }
void net_udp_close(NetUdp *u) { (void)u; }
uint16_t net_udp_port(const NetUdp *u) { return (void)u, 0; }
int32_t net_udp_host_address(const char *host, uint8_t out[NET_UDP_ADDRESS]) { return (void)host, (void)out, 0; }
int32_t net_udp_add_host(NetUdp *u, const char *host) { return (void)u, (void)host, 0; }
int32_t net_udp_set_hosts(NetUdp *u, const char *const *hosts) { return (void)u, (void)hosts, 0; }
int32_t net_udp_hosts(const NetUdp *u) { return (void)u, 0; }
int32_t net_udp_find(NetUdp *u, const char *name) { return (void)u, (void)name, 0; }
int32_t net_udp_equal(const uint8_t *a, const uint8_t *b) { return memcmp(a, b, 6) == 0; }
int32_t net_udp_self(const NetUdp *u, uint8_t *out) { return (void)u, memset(out, 0, NET_UDP_ADDRESS), 0; }
int32_t net_udp_query(NetUdp *u) { return (void)u, 0; }
int32_t net_udp_send(NetUdp *u, const uint8_t *address, int32_t message, const uint8_t *data, int32_t size)
{
    return (void)u, (void)address, (void)message, (void)data, (void)size, 0;
}
int32_t net_udp_receive(NetUdp *u, uint8_t *address, int32_t *message, uint8_t *data, int32_t size)
{
    return (void)u, (void)address, (void)data, (void)size, *message = 0, 0;
}
int32_t net_udp_link(NetUdp *u, const uint8_t *address, int32_t message, int32_t closing)
{
    return (void)u, (void)address, (void)message, (void)closing, 1;
}
int32_t net_udp_protect_host(NetUdp *u, const uint8_t invite[10]) { return (void)u, (void)invite, 0; }
int32_t net_udp_protect_guest(NetUdp *u, const uint8_t invite[10], const uint8_t host[NET_UDP_ADDRESS]) { return (void)u, (void)invite, (void)host, 0; }
int32_t net_udp_protected(const NetUdp *u) { return (void)u, 0; }
int32_t net_udp_sealed_host(const NetUdp *u) { return (void)u, 0; }

#else

#ifndef _WIN32
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <ifaddrs.h>
#include <net/if.h>
#include <netinet/in.h>
#include <sys/random.h>
#include <sys/socket.h>
#include <unistd.h>
#endif

enum { DATAGRAM = 4 + NET_UDP_MOST, NAME = 0x20 };

typedef struct {
    uint8_t from[NET_UDP_ADDRESS];
    int32_t message;
    int32_t size;  /* the data's */
    uint8_t data[NET_UDP_MOST];
} Held;

#ifdef _WIN32

typedef SOCKET Socket;
#define NO_SOCKET INVALID_SOCKET
#ifndef SIO_UDP_CONNRESET
#define SIO_UDP_CONNRESET _WSAIOW(IOC_VENDOR, 12)
#endif
#ifndef SIO_UDP_NETRESET
#define SIO_UDP_NETRESET _WSAIOW(IOC_VENDOR, 15)
#endif

/* Winsock counts these: one sock_stop for each sock_start that succeeded */
static int sock_start(void)
{
    WSADATA data;
    return WSAStartup(MAKEWORD(2, 2), &data) == 0;
}

static void sock_stop(void) { WSACleanup(); }
static void sock_close(Socket s) { closesocket(s); }
static int sock_code(void) { return WSAGetLastError(); }
static int sock_nothing_waits(int code) { return code == WSAEWOULDBLOCK; }

static const char *sock_error(void)
{
    static char text[32];
    const int e = WSAGetLastError();
    if (e == WSAEADDRINUSE) return "Address already in use";   /* the words POSIX gives, which docs/online.md names */
    snprintf(text, sizeof text, "Winsock error %d", e);
    return text;
}

/* A bind that meets a port in use: WSAEADDRINUSE, or WSAEACCES when this socket asks for the port exclusively (sock_own_port) and another one, which did not, holds it */
static int sock_port_taken(void)
{
    const int e = WSAGetLastError();
    return e == WSAEADDRINUSE || e == WSAEACCES;
}

static int sock_nonblock(Socket s)
{
    u_long on = 1;
    return ioctlsocket(s, FIONBIO, &on) == 0;
}

/* Windows reports a datagram that could not be delivered as an error of the next receive: to a port nobody listens on (a player that left,
 * CONNRESET), or one whose hops ran out (NETRESET): both off */
static void sock_ignore_unreachable(Socket s)
{
    static const DWORD reports[] = { SIO_UDP_CONNRESET, SIO_UDP_NETRESET };
    for (int i = 0; i < 2; i++) {
        BOOL off = FALSE;
        DWORD n = 0;
        if (WSAIoctl(s, reports[i], &off, sizeof off, NULL, 0, &n, NULL, NULL) != 0)
            port_log("net_udp_open: report %d stays on: Winsock error %d\n", i, WSAGetLastError());
    }
}

/* Windows lets another program bind a port in use (SO_REUSEADDR) and take its datagrams: not this socket's */
static int sock_own_port(Socket s)
{
    const BOOL on = TRUE;
    return setsockopt(s, SOL_SOCKET, SO_EXCLUSIVEADDRUSE, (const char *)&on, sizeof on) == 0;
}

/* The next datagram's length (a longer one than the buffer cut to it, as POSIX does), or -1 with none */
static int sock_receive(Socket s, uint8_t *buf, int size, struct sockaddr_in *from)
{
    socklen_t n = sizeof *from;
    const int got = recvfrom(s, (char *)buf, size, 0, (struct sockaddr *)from, &n);
    return got < 0 && WSAGetLastError() == WSAEMSGSIZE ? size : got;
}

#else

typedef int Socket;
#define NO_SOCKET (-1)

static int sock_start(void) { return 1; }
static void sock_stop(void) {}
static void sock_close(Socket s) { close(s); }
static int sock_code(void) { return errno; }
static int sock_nothing_waits(int code) { return code == EAGAIN || code == EWOULDBLOCK; }
static const char *sock_error(void) { return strerror(errno); }
static int sock_port_taken(void) { return errno == EADDRINUSE; }
static int sock_nonblock(Socket s) { return fcntl(s, F_SETFL, fcntl(s, F_GETFL, 0) | O_NONBLOCK) == 0; }
static void sock_ignore_unreachable(Socket s) { (void)s; }
static int sock_own_port(Socket s) { return (void)s, 1; }

static int sock_receive(Socket s, uint8_t *buf, int size, struct sockaddr_in *from)
{
    socklen_t n = sizeof *from;
    return (int)recvfrom(s, buf, (size_t)size, 0, (struct sockaddr *)from, &n);
}

#endif

struct NetUdp {
    Socket fd;
    uint16_t port;                    /* host order */
    int loopback;                     /* port: TNFS_NET_LOOPBACK=1, this machine alone */
    uint8_t self[NET_UDP_ADDRESS];
    uint8_t hosts[NET_UDP_HOSTS][NET_UDP_ADDRESS];
    int hosts_used;
    Held held[NET_UDP_QUEUE];         /* oldest first */
    int held_used;
    NetUdpLog log;
    NetSealPeers *peers;              /* port: an encrypted game's host: its guests' links */
    NetSealGuest *guest;              /* port: an encrypted game's guest: its link with the host at guest_host */
    uint8_t guest_host[NET_UDP_ADDRESS];
    uint32_t hello_at, heard_at;   /* a guest's last first message; the last datagram it took from its host */
    int hello_sent, clear_dropped;
};

int32_t net_udp_random(uint32_t *out)
{
#ifdef _WIN32
    unsigned int r = 0;
    if (rand_s(&r) != 0) return 0;
    *out = r;
    return 1;
#else
    return getentropy(out, sizeof *out) == 0;
#endif
}

static void address_of(const struct sockaddr_in *in, uint8_t *out)
{
    memset(out, 0, NET_UDP_ADDRESS);
    memcpy(out, &in->sin_addr.s_addr, 4);
    memcpy(out + 4, &in->sin_port, 2);
}

static struct sockaddr_in sockaddr_of(const uint8_t *address)
{
    struct sockaddr_in in;
    memset(&in, 0, sizeof in);
    in.sin_family = AF_INET;
    memcpy(&in.sin_addr.s_addr, address, 4);
    memcpy(&in.sin_port, address + 4, 2);
    return in;
}

/* The LAN address a datagram to the internet would leave from (connect on a
 * UDP socket sends nothing), else the loopback */
static uint32_t local_ip(void)
{
    uint32_t ip = htonl(INADDR_LOOPBACK);
    const Socket fd = socket(AF_INET, SOCK_DGRAM, 0);
    if (fd == NO_SOCKET) return ip;
    struct sockaddr_in to = { .sin_family = AF_INET, .sin_port = htons(9) };
    to.sin_addr.s_addr = htonl(0x08080808);
    struct sockaddr_in me;
    socklen_t n = sizeof me;
    if (connect(fd, (const struct sockaddr *)&to, sizeof to) == 0 &&
        getsockname(fd, (struct sockaddr *)&me, &n) == 0 && me.sin_addr.s_addr != 0)
        ip = me.sin_addr.s_addr;
    sock_close(fd);
    return ip;
}

int32_t net_udp_present(void) { return DATAGRAM; }

int32_t net_udp_local(char out[NET_UDP_IP_TEXT])
{
    out[0] = '\0';
    if (!sock_start()) return 0;
    const uint32_t ip = local_ip();
    sock_stop();
    uint8_t b[4];
    memcpy(b, &ip, sizeof b);   /* network order */
    if (b[0] == 127) return 0;
    snprintf(out, NET_UDP_IP_TEXT, "%u.%u.%u.%u", b[0], b[1], b[2], b[3]);
    return 1;
}

/* port, for the test runs: TNFS_NET_LOOPBACK=1 keeps the driver to this machine (bound to the loopback, no broadcast), so a scripted game neither sees a game
 * of the network nor is seen from it; --net-host addresses on 127.0.0.1 work as ever */
static int loopback_only(void)
{
    const char *v = getenv("TNFS_NET_LOOPBACK");
    return v != NULL && v[0] == '1' && v[1] == '\0';
}

NetUdp *net_udp_open(uint16_t port)
{
    NetUdp *const u = calloc(1, sizeof *u);
    if (u == NULL) return NULL;
    if (!sock_start()) {
        port_log("net_udp_open: no sockets\n");
        free(u);
        return NULL;
    }
    const int on = 1;
    struct sockaddr_in in = { .sin_family = AF_INET, .sin_port = htons(port) };
    u->loopback = loopback_only();
    in.sin_addr.s_addr = htonl(u->loopback ? INADDR_LOOPBACK : INADDR_ANY);
    socklen_t n = sizeof in;
    u->fd = socket(AF_INET, SOCK_DGRAM, 0);
    if (u->fd == NO_SOCKET || setsockopt(u->fd, SOL_SOCKET, SO_BROADCAST, (const void *)&on, sizeof on) != 0 ||
        !sock_nonblock(u->fd) || !sock_own_port(u->fd) ||
        bind(u->fd, (const struct sockaddr *)&in, sizeof in) != 0 ||
        getsockname(u->fd, (struct sockaddr *)&in, &n) != 0) {
        port_log("net_udp_open: port %u: %s\n", (unsigned)port, sock_port_taken() ? "Address already in use" : sock_error());
        if (u->fd != NO_SOCKET) sock_close(u->fd);
        sock_stop();
        free(u);
        return NULL;
    }
    sock_ignore_unreachable(u->fd);
    const int room = 256 * 1024;   /* port: a full held queue and more between two asks (some Windows keep 8 KB by default); less is no error */
    (void)setsockopt(u->fd, SOL_SOCKET, SO_RCVBUF, (const void *)&room, sizeof room);
    u->port = ntohs(in.sin_port);
    in.sin_addr.s_addr = u->loopback ? htonl(INADDR_LOOPBACK) : local_ip();
    if (u->loopback) port_log("net_udp_open: this machine only (TNFS_NET_LOOPBACK)\n");
    address_of(&in, u->self);
    net_udp_log_open(&u->log, u->self);
    return u;
}

void net_udp_close(NetUdp *u)
{
    if (u == NULL) return;
    net_udp_log_close(&u->log);
    if (u->peers != NULL) net_seal_peers_wipe(u->peers), free(u->peers);
    if (u->guest != NULL) net_seal_guest_wipe(u->guest), free(u->guest);
    sock_close(u->fd);
    sock_stop();
    free(u);
}

uint16_t net_udp_port(const NetUdp *u) { return u->port; }

int32_t net_udp_host_address(const char *host, uint8_t out[NET_UDP_ADDRESS])
{
    char ip[64];
    unsigned port = 0;
    struct sockaddr_in in = { .sin_family = AF_INET };
    if (sscanf(host, "%63[^:]:%u", ip, &port) != 2 || port == 0 || port > 0xffff || inet_pton(AF_INET, ip, &in.sin_addr) != 1) return 0;
    in.sin_port = htons((uint16_t)port);
    address_of(&in, out);
    return 1;
}

int32_t net_udp_add_host(NetUdp *u, const char *host)
{
    uint8_t address[NET_UDP_ADDRESS];
    /* port: a keyed line ("ip:port#KEY") acts only through the service's open (net_udp_service.c), never as a plain direct host */
    if (strchr(host, '#') != NULL) return 0;
    if (u->hosts_used == NET_UDP_HOSTS || !net_udp_host_address(host, address)) return 0;
    for (int i = 0; i < u->hosts_used; i++)
        if (memcmp(u->hosts[i], address, NET_UDP_ADDRESS) == 0) return 1;   /* once */
    memcpy(u->hosts[u->hosts_used++], address, NET_UDP_ADDRESS);
    return 1;
}

int32_t net_udp_hosts(const NetUdp *u) { return u->hosts_used; }

int32_t net_udp_set_hosts(NetUdp *u, const char *const *hosts)
{
    u->hosts_used = 0;
    for (const char *const *h = hosts; h != NULL && *h != NULL; h++) net_udp_add_host(u, *h);
    return u->hosts_used;
}

/* the message a datagram of ours starts with */
static int32_t message_of(const uint8_t *datagram)
{
    return (int32_t)((uint32_t)datagram[0] << 24 | (uint32_t)datagram[1] << 16 | (uint32_t)datagram[2] << 8 | datagram[3]);
}

static int32_t send_to(NetUdp *u, const uint8_t *address, const uint8_t *datagram, size_t n)
{
    const struct sockaddr_in to = sockaddr_of(address);
    const int sent = sendto(u->fd, (const void *)datagram, (int)n, 0, (const struct sockaddr *)&to, sizeof to) == (int)n;
    const int code = sent ? 0 : sock_code();
    net_udp_log_sent(&u->log, address, message_of(datagram), code, sent ? "" : sock_error());
    return sent;
}

/* The datagram to each broadcasting interface's own broadcast address, on the socket's port: 1 when one took it */
#ifdef _WIN32
static int32_t send_to_each_interface(NetUdp *u, const uint8_t *datagram, size_t n)
{
    const ULONG skip = GAA_FLAG_SKIP_ANYCAST | GAA_FLAG_SKIP_MULTICAST | GAA_FLAG_SKIP_DNS_SERVER;
    ULONG size = 16 * 1024, got = ERROR_BUFFER_OVERFLOW;
    IP_ADAPTER_ADDRESSES *list = NULL;
    for (int again = 0; got == ERROR_BUFFER_OVERFLOW && again < 3; again++) {   /* `size` then says what it needs */
        free(list);
        list = malloc(size);
        if (list == NULL) return 0;
        got = GetAdaptersAddresses(AF_INET, skip, NULL, list, &size);
    }
    int32_t sent = 0;
    for (const IP_ADAPTER_ADDRESSES *a = got == NO_ERROR ? list : NULL; a != NULL; a = a->Next) {
        if (a->OperStatus != IfOperStatusUp || a->IfType == IF_TYPE_SOFTWARE_LOOPBACK) continue;
        for (const IP_ADAPTER_UNICAST_ADDRESS *i = a->FirstUnicastAddress; i != NULL; i = i->Next) {
            if (i->Address.lpSockaddr->sa_family != AF_INET || i->OnLinkPrefixLength < 1 || i->OnLinkPrefixLength > 30) continue;
            struct sockaddr_in to;
            memcpy(&to, i->Address.lpSockaddr, sizeof to);
            to.sin_addr.s_addr |= htonl(0xffffffffu >> i->OnLinkPrefixLength);
            to.sin_port = htons(u->port);
            uint8_t address[NET_UDP_ADDRESS];
            address_of(&to, address);
            if (send_to(u, address, datagram, n)) sent = 1;
        }
    }
    free(list);
    return sent;
}
#else
static int32_t send_to_each_interface(NetUdp *u, const uint8_t *datagram, size_t n)
{
    enum { BROADCASTING = IFF_UP | IFF_BROADCAST };
    struct ifaddrs *list = NULL;
    int32_t sent = 0;
    if (getifaddrs(&list) == 0) {
        for (const struct ifaddrs *i = list; i != NULL; i = i->ifa_next) {
            if (i->ifa_addr == NULL || i->ifa_addr->sa_family != AF_INET || i->ifa_broadaddr == NULL ||
                (i->ifa_flags & BROADCASTING) != BROADCASTING)
                continue;
            struct sockaddr_in to;
            memcpy(&to, i->ifa_broadaddr, sizeof to);
            to.sin_port = htons(u->port);
            uint8_t address[NET_UDP_ADDRESS];
            address_of(&to, address);
            if (send_to(u, address, datagram, n)) sent = 1;
        }
        freeifaddrs(list);
    }
    return sent;
}
#endif

/* The LAN's broadcast on its own port: to each broadcasting interface's own
 * address (macOS routes nothing to 255.255.255.255), else to 255.255.255.255 */
static int32_t send_broadcast(NetUdp *u, const uint8_t *datagram, size_t n)
{
    if (u->loopback) return 1;   /* port: this machine alone: no network to ask */
    if (send_to_each_interface(u, datagram, n)) return 1;
    uint8_t lan[NET_UDP_ADDRESS];
    struct sockaddr_in in = { .sin_family = AF_INET, .sin_port = htons(u->port) };
    in.sin_addr.s_addr = htonl(INADDR_BROADCAST);
    address_of(&in, lan);
    return send_to(u, lan, datagram, n);
}

/* The LAN's broadcast, then each direct host */
static int32_t send_everywhere(NetUdp *u, const uint8_t *datagram, size_t n)
{
    int32_t all = send_broadcast(u, datagram, n);
    for (int i = 0; i < u->hosts_used; i++) all &= send_to(u, u->hosts[i], datagram, n);
    return all;
}

static uint32_t now_ms(void)
{
#ifdef _WIN32
    return (uint32_t)GetTickCount64();
#else
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (uint32_t)((uint32_t)t.tv_sec * 1000u + (uint32_t)t.tv_nsec / 1000000u);
#endif
}

enum { HELLO_RETRY_MS = NET_SEAL_HELLO_GAP_MS + 100, HOST_SILENT_MS = 3000 };   /* a guest's first messages are further apart than the host takes them */

/* An encrypted game's one exit: the datagram sealed for the address it goes to; 0 (nothing sent) with no link. A guest without its link sends a first message
 * instead (again after a pause), and its datagram is not sent */
static int32_t send_protected(NetUdp *u, const uint8_t *address, const uint8_t *datagram, size_t n)
{
    uint8_t out[DATAGRAM + NET_SEAL_OVERHEAD];
    if (u->peers != NULL) {
        const size_t sealed = net_seal_peers_seal(u->peers, address, datagram, n, out);
        return sealed != 0 && send_to(u, address, out, sealed);
    }
    if (!net_udp_equal(address, u->guest_host)) return 0;
    if (!u->guest->linked) {
        const uint32_t now = now_ms();
        if (u->hello_sent && now - u->hello_at < HELLO_RETRY_MS) return 0;
        const size_t hello = net_seal_guest_hello(u->guest, out);
        if (hello != 0 && send_to(u, address, out, hello)) u->hello_sent = 1, u->hello_at = now;
        return 0;
    }
    const uint32_t now = now_ms();
    if (now - u->heard_at > HOST_SILENT_MS && (!u->hello_sent || now - u->hello_at >= HELLO_RETRY_MS)) {   /* a host that lost this link (it was restarted) answers a new first message; the old link stays until then */
        const size_t hello = net_seal_guest_hello(u->guest, out);
        if (hello != 0 && send_to(u, address, out, hello)) u->hello_sent = 1, u->hello_at = now;
    }
    const size_t sealed = net_seal_guest_seal(u->guest, datagram, n, out);
    return sealed != 0 && send_to(u, address, out, sealed);
}

int32_t net_udp_send(NetUdp *u, const uint8_t *address, int32_t message, const uint8_t *data, int32_t size)
{
    uint8_t datagram[DATAGRAM];
    const int32_t n = size < 0 ? 0 : size > NET_UDP_MOST ? NET_UDP_MOST : size;
    net_put_big(datagram, (uint32_t)message, 4);
    if (n > 0) memcpy(datagram + 4, data, (size_t)n);
    if (u->peers != NULL || u->guest != NULL) {   /* no broadcast, no direct hosts: a guest's NULL is its host */
        if (address == NULL) address = u->guest != NULL ? u->guest_host : NULL;
        return address != NULL && send_protected(u, address, datagram, (size_t)n + 4);
    }
    return address == NULL ? send_everywhere(u, datagram, (size_t)n + 4) : send_to(u, address, datagram, (size_t)n + 4);
}

int32_t net_udp_protected(const NetUdp *u) { return u->peers != NULL || u->guest != NULL; }
int32_t net_udp_sealed_host(const NetUdp *u) { return u->peers != NULL; }

int32_t net_udp_protect_host(NetUdp *u, const uint8_t invite[10])
{
    uint8_t probe;
    if (net_udp_protected(u) || !net_random_fill(&probe, 1)) return 0;
    u->peers = malloc(sizeof *u->peers);
    if (u->peers == NULL) return 0;
    net_seal_peers_start(u->peers, invite, net_random_fill);
    return 1;
}

int32_t net_udp_protect_guest(NetUdp *u, const uint8_t invite[10], const uint8_t host[NET_UDP_ADDRESS])
{
    uint8_t probe;
    if (net_udp_protected(u) || !net_random_fill(&probe, 1)) return 0;
    u->guest = malloc(sizeof *u->guest);
    if (u->guest == NULL) return 0;
    net_seal_guest_start(u->guest, invite, net_random_fill);
    memcpy(u->guest_host, host, NET_UDP_ADDRESS);
    return 1;
}

int32_t net_udp_find(NetUdp *u, const char *name)
{
    uint8_t asked[NAME] = { 0 };
    strncpy((char *)asked, name, NAME);  /* 0x20 bytes, as net_serve compares them (no NUL past a long name) */
    net_udp_send(u, NULL, NET_SERVER_ASK, asked, NAME);
    return 1;
}

int32_t net_udp_equal(const uint8_t *a, const uint8_t *b) { return memcmp(a, b, 6) == 0; }

int32_t net_udp_self(const NetUdp *u, uint8_t *out)
{
    memcpy(out, u->self, NET_UDP_ADDRESS);
    return 1;
}

/* An encrypted game's datagram from `from`: its plain text (the message word and data) into `plain`, its length; -1 when there is none to hold (a first message
 * answered, an answer taken, a datagram in the clear or not for this driver's link: dropped without a word) */
static int unseal_incoming(NetUdp *u, const uint8_t *from, const uint8_t *datagram, int got, uint8_t *plain)
{
    const int sealed = got >= NET_SEAL_HEAD && got <= DATAGRAM + NET_SEAL_OVERHEAD && datagram[0] == NET_SEAL_MARKER;
    if (sealed && u->peers != NULL) {
        if (datagram[2] == NET_SEAL_HELLO) {
            uint8_t reply[NET_SEAL_HELLO_SIZE];
            size_t reply_n = 0;
            if (net_seal_peers_hello(u->peers, now_ms(), from, datagram, (size_t)got, reply, &reply_n)) send_to(u, from, reply, reply_n);
            return -1;
        }
        if (datagram[2] == NET_SEAL_DATA) return net_seal_peers_open(u->peers, from, datagram, (size_t)got, plain);
    } else if (sealed && net_udp_equal(from, u->guest_host)) {
        if (datagram[2] == NET_SEAL_ANSWER) {
            if (net_seal_guest_answer(u->guest, datagram, (size_t)got)) u->heard_at = now_ms();
            return -1;
        }
        if (datagram[2] == NET_SEAL_DATA) {
            const int n = net_seal_guest_open(u->guest, datagram, (size_t)got, plain);
            if (n >= 0) u->heard_at = now_ms();
            return n;
        }
    }
    if (!u->clear_dropped) u->clear_dropped = 1, port_log("net_udp: a datagram that is not part of the encrypted game was dropped (more are, unlogged)\n");
    return -1;
}

/* What waits on the socket into the held queue (the oldest dropped when full), NET_UDP_DRAIN datagrams at most */
static void drain(NetUdp *u)
{
    for (int taken = 0; taken < NET_UDP_DRAIN; taken++) {   /* port guard: a sender that never stops does not keep the caller here */
        uint8_t datagram[DATAGRAM + NET_SEAL_OVERHEAD + 1];
        struct sockaddr_in from = { 0 };   /* Windows may leave it as it was for a datagram it cut */
        int got = sock_receive(u->fd, datagram, (int)sizeof datagram, &from);
        if (got < 0) {
            const int code = sock_code();
            if (!sock_nothing_waits(code)) net_udp_log_receive_failed(&u->log, code, sock_error());
            return;
        }
        if (got < 4) continue;
        if (net_udp_protected(u)) {
            uint8_t plain[DATAGRAM], where[NET_UDP_ADDRESS];
            address_of(&from, where);
            got = unseal_incoming(u, where, datagram, got, plain);
            if (got < 4) continue;
            memcpy(datagram, plain, (size_t)got);
        }
        if (u->held_used == NET_UDP_QUEUE) memmove(u->held, u->held + 1, sizeof(Held) * --u->held_used);
        Held *const h = &u->held[u->held_used++];
        address_of(&from, h->from);
        h->message = message_of(datagram);
        h->size = (int32_t)(got - 4 > NET_UDP_MOST ? NET_UDP_MOST : got - 4);
        net_udp_log_heard(&u->log, h->from, h->message, h->size);
        memcpy(h->data, datagram + 4, (size_t)h->size);
    }
}

int32_t net_udp_query(NetUdp *u)
{
    drain(u);
    return u->held_used > 0;
}

/* The oldest held datagram, but for a link's receive (`address` its peer, not this socket's own) one socket serves
 * every link: another peer's data stays held for that peer's link (its other messages are served by whoever asks) */
int32_t net_udp_receive(NetUdp *u, uint8_t *address, int32_t *message, uint8_t *data, int32_t size)
{
    drain(u);
    const int any = net_udp_equal(address, u->self);
    int i = 0;
    while (i < u->held_used && !any && u->held[i].message == NET_DATA && !net_udp_equal(u->held[i].from, address)) i++;
    if (i == u->held_used) return *message = 0, 0;
    const Held *const h = &u->held[i];
    const int32_t n = size < 0 ? 0 : h->size < size ? h->size : size;
    memcpy(address, h->from, NET_UDP_ADDRESS);
    *message = h->message;
    if (n > 0) memcpy(data, h->data, (size_t)n);
    memmove(u->held + i, u->held + i + 1, sizeof(Held) * (size_t)(--u->held_used - i));
    return n;
}

int32_t net_udp_link(NetUdp *u, const uint8_t *address, int32_t message, int32_t closing)
{
    (void)closing;
    drain(u);
    int kept = 0;
    for (int i = 0; i < u->held_used; i++)
        if (!((address == NULL || net_udp_equal(u->held[i].from, address)) && u->held[i].message == message))   /* port guard: NULL names no peer: any */
            u->held[kept++] = u->held[i];
    u->held_used = kept;
    return 1;
}

#endif
