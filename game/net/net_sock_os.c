/* port: the system's sockets, clock and random source for the network driver (net_sock.h): POSIX, Winsock on Windows, no sockets in a browser */
#define _POSIX_C_SOURCE 200809L
#define _DARWIN_C_SOURCE
#ifdef _WIN32
#define WIN32_LEAN_AND_MEAN
#include <winsock2.h>   /* before anything that brings windows.h */
#include <ws2tcpip.h>
#include <iphlpapi.h>
#include <bcrypt.h>
#endif
#include "game/net/net_sock.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

#ifndef _WIN32
#include <sys/random.h>
#include <unistd.h>
#endif

int net_sock_entropy(uint8_t *out, size_t n)
{
    size_t done = 0;
    while (done < n) {
        size_t part = n - done;
#ifdef _WIN32
        if (part > 0x10000) part = 0x10000;
        if (BCryptGenRandom(NULL, out + done, (ULONG)part, BCRYPT_USE_SYSTEM_PREFERRED_RNG) != 0) break;
#else
        if (part > 256) part = 256;
        if (getentropy(out + done, part) != 0) break;
#endif
        done += part;
    }
    if (done != n) {
        memset(out, 0, n);
        return 0;
    }
    return 1;
}

#if defined(__EMSCRIPTEN__)

/* No UDP sockets in a browser: net_udp.c answers for itself there, and nothing calls these */
int net_sock_random32(uint32_t *out) { return (void)out, 0; }
uint32_t net_sock_now_ms(void) { return 0; }

#else

#ifndef _WIN32
#include <arpa/inet.h>
#include <errno.h>
#include <fcntl.h>
#include <ifaddrs.h>
#include <net/if.h>
#include <netinet/in.h>
#include <sys/socket.h>
#endif

#ifdef _WIN32

typedef SOCKET Socket;
#define NO_SOCKET INVALID_SOCKET
#ifndef SIO_UDP_CONNRESET
#define SIO_UDP_CONNRESET _WSAIOW(IOC_VENDOR, 12)
#endif
#ifndef SIO_UDP_NETRESET
#define SIO_UDP_NETRESET _WSAIOW(IOC_VENDOR, 15)
#endif

int net_sock_start(void)
{
    WSADATA data;
    return WSAStartup(MAKEWORD(2, 2), &data) == 0;
}

void net_sock_stop(void) { WSACleanup(); }
static void sock_close(Socket s) { closesocket(s); }
int net_sock_code(void) { return WSAGetLastError(); }
int net_sock_nothing_waits(int code) { return code == WSAEWOULDBLOCK; }

const char *net_sock_error(void)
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
static void sock_ignore_unreachable(Socket s, char why[NET_SOCK_WHY])
{
    size_t used = 0;
    static const DWORD reports[] = { SIO_UDP_CONNRESET, SIO_UDP_NETRESET };
    for (int i = 0; i < 2; i++) {
        BOOL off = FALSE;
        DWORD n = 0;
        if (WSAIoctl(s, reports[i], &off, sizeof off, NULL, 0, &n, NULL, NULL) != 0 && used < NET_SOCK_WHY)
            used += (size_t)snprintf(why + used, NET_SOCK_WHY - used, "net_udp_open: report %d stays on: Winsock error %d\n", i, WSAGetLastError());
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

int net_sock_random32(uint32_t *out)
{
    unsigned int r = 0;
    if (rand_s(&r) != 0) return 0;
    *out = r;
    return 1;
}

uint32_t net_sock_now_ms(void) { return (uint32_t)GetTickCount64(); }

#else

typedef int Socket;
#define NO_SOCKET (-1)

int net_sock_start(void) { return 1; }
void net_sock_stop(void) {}
static void sock_close(Socket s) { close(s); }
int net_sock_code(void) { return errno; }
int net_sock_nothing_waits(int code) { return code == EAGAIN || code == EWOULDBLOCK; }
const char *net_sock_error(void) { return strerror(errno); }
static int sock_port_taken(void) { return errno == EADDRINUSE; }
static int sock_nonblock(Socket s) { return fcntl(s, F_SETFL, fcntl(s, F_GETFL, 0) | O_NONBLOCK) == 0; }
static void sock_ignore_unreachable(Socket s, char why[NET_SOCK_WHY]) { (void)s, (void)why; }
static int sock_own_port(Socket s) { return (void)s, 1; }

static int sock_receive(Socket s, uint8_t *buf, int size, struct sockaddr_in *from)
{
    socklen_t n = sizeof *from;
    return (int)recvfrom(s, buf, (size_t)size, 0, (struct sockaddr *)from, &n);
}

int net_sock_random32(uint32_t *out) { return getentropy(out, sizeof *out) == 0; }

uint32_t net_sock_now_ms(void)
{
    struct timespec t;
    clock_gettime(CLOCK_MONOTONIC, &t);
    return (uint32_t)((uint32_t)t.tv_sec * 1000u + (uint32_t)t.tv_nsec / 1000000u);
}

#endif

struct NetSock {
    Socket fd;
    uint16_t port;   /* host order */
};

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

/* connect on a UDP socket sends nothing */
void net_sock_local_ip(uint8_t ip[4])
{
    uint32_t got = htonl(INADDR_LOOPBACK);
    const Socket fd = socket(AF_INET, SOCK_DGRAM, 0);
    if (fd != NO_SOCKET) {
        struct sockaddr_in to = { .sin_family = AF_INET, .sin_port = htons(9) };
        to.sin_addr.s_addr = htonl(0x08080808);
        struct sockaddr_in me;
        socklen_t n = sizeof me;
        if (connect(fd, (const struct sockaddr *)&to, sizeof to) == 0 &&
            getsockname(fd, (struct sockaddr *)&me, &n) == 0 && me.sin_addr.s_addr != 0)
            got = me.sin_addr.s_addr;
        sock_close(fd);
    }
    memcpy(ip, &got, 4);   /* network order */
}

int net_sock_ip(const char *text, uint8_t ip[4])
{
    struct in_addr a;
    if (inet_pton(AF_INET, text, &a) != 1) return 0;
    memcpy(ip, &a.s_addr, 4);
    return 1;
}

NetSock *net_sock_open(uint16_t port, int loopback, char why[NET_SOCK_WHY])
{
    why[0] = '\0';
    NetSock *const s = calloc(1, sizeof *s);
    if (s == NULL) return snprintf(why, NET_SOCK_WHY, "out of memory"), NULL;
    const int on = 1;
    struct sockaddr_in in = { .sin_family = AF_INET, .sin_port = htons(port) };
    in.sin_addr.s_addr = htonl(loopback ? INADDR_LOOPBACK : INADDR_ANY);
    socklen_t n = sizeof in;
    s->fd = socket(AF_INET, SOCK_DGRAM, 0);
    if (s->fd == NO_SOCKET || setsockopt(s->fd, SOL_SOCKET, SO_BROADCAST, (const void *)&on, sizeof on) != 0 ||
        !sock_nonblock(s->fd) || !sock_own_port(s->fd) ||
        bind(s->fd, (const struct sockaddr *)&in, sizeof in) != 0 ||
        getsockname(s->fd, (struct sockaddr *)&in, &n) != 0) {
        snprintf(why, NET_SOCK_WHY, "%s", sock_port_taken() ? "Address already in use" : net_sock_error());   /* before the close, which may change the error */
        if (s->fd != NO_SOCKET) sock_close(s->fd);
        free(s);
        return NULL;
    }
    sock_ignore_unreachable(s->fd, why);
    const int room = 256 * 1024;   /* port: a full held queue and more between two asks (some Windows keep 8 KB by default); less is no error */
    (void)setsockopt(s->fd, SOL_SOCKET, SO_RCVBUF, (const void *)&room, sizeof room);
    s->port = ntohs(in.sin_port);
    return s;
}

void net_sock_close(NetSock *s)
{
    if (s == NULL) return;
    sock_close(s->fd);
    free(s);
}

uint16_t net_sock_port(const NetSock *s) { return s->port; }

int net_sock_send(NetSock *s, const uint8_t address[NET_UDP_ADDRESS], const uint8_t *datagram, size_t n)
{
    const struct sockaddr_in to = sockaddr_of(address);
    return sendto(s->fd, (const void *)datagram, (int)n, 0, (const struct sockaddr *)&to, sizeof to) == (int)n;
}

int net_sock_receive(NetSock *s, uint8_t *buf, int size, uint8_t from[NET_UDP_ADDRESS])
{
    struct sockaddr_in in = { 0 };   /* Windows may leave it as it was for a datagram it cut */
    const int got = sock_receive(s->fd, buf, size, &in);
    if (got >= 0) address_of(&in, from);
    return got;
}

#ifdef _WIN32
void net_sock_each_broadcast(uint16_t port, void (*each)(void *ctx, const uint8_t address[NET_UDP_ADDRESS]), void *ctx)
{
    const ULONG skip = GAA_FLAG_SKIP_ANYCAST | GAA_FLAG_SKIP_MULTICAST | GAA_FLAG_SKIP_DNS_SERVER;
    ULONG size = 16 * 1024, got = ERROR_BUFFER_OVERFLOW;
    IP_ADAPTER_ADDRESSES *list = NULL;
    for (int again = 0; got == ERROR_BUFFER_OVERFLOW && again < 3; again++) {   /* `size` then says what it needs */
        free(list);
        list = malloc(size);
        if (list == NULL) return;
        got = GetAdaptersAddresses(AF_INET, skip, NULL, list, &size);
    }
    for (const IP_ADAPTER_ADDRESSES *a = got == NO_ERROR ? list : NULL; a != NULL; a = a->Next) {
        if (a->OperStatus != IfOperStatusUp || a->IfType == IF_TYPE_SOFTWARE_LOOPBACK) continue;
        for (const IP_ADAPTER_UNICAST_ADDRESS *i = a->FirstUnicastAddress; i != NULL; i = i->Next) {
            if (i->Address.lpSockaddr->sa_family != AF_INET || i->OnLinkPrefixLength < 1 || i->OnLinkPrefixLength > 30) continue;
            struct sockaddr_in to;
            memcpy(&to, i->Address.lpSockaddr, sizeof to);
            to.sin_addr.s_addr |= htonl(0xffffffffu >> i->OnLinkPrefixLength);
            to.sin_port = htons(port);
            uint8_t address[NET_UDP_ADDRESS];
            address_of(&to, address);
            each(ctx, address);
        }
    }
    free(list);
}
#else
void net_sock_each_broadcast(uint16_t port, void (*each)(void *ctx, const uint8_t address[NET_UDP_ADDRESS]), void *ctx)
{
    enum { BROADCASTING = IFF_UP | IFF_BROADCAST };
    struct ifaddrs *list = NULL;
    if (getifaddrs(&list) != 0) return;
    for (const struct ifaddrs *i = list; i != NULL; i = i->ifa_next) {
        if (i->ifa_addr == NULL || i->ifa_addr->sa_family != AF_INET || i->ifa_broadaddr == NULL || (i->ifa_flags & BROADCASTING) != BROADCASTING)
            continue;
        struct sockaddr_in to;
        memcpy(&to, i->ifa_broadaddr, sizeof to);
        to.sin_port = htons(port);
        uint8_t address[NET_UDP_ADDRESS];
        address_of(&to, address);
        each(ctx, address);
    }
    freeifaddrs(list);
}
#endif

#endif
