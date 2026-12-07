#define _POSIX_C_SOURCE 200809L
#define _DARWIN_C_SOURCE
/* The UDP driver of an encrypted game (net_udp_protect_host / net_udp_protect_guest) over the loopback: a guest with the invite key links and talks both ways;
 * a wrong key, a clear datagram or a stranger gets nothing back and nothing is held; nothing leaves in the clear; a guest talks to its host's address only. */
#include "game/net/net_server.h"
#include "game/net/net_invite.h"
#include "game/net/net_udp.h"
#include "game/net/net_udp_service.h"

#include "tests/test.h"

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static const uint8_t KEY[10] = {9, 8, 7, 6, 5, 4, 3, 2, 1, 0};
static const uint8_t WRONG[10] = {9, 8, 7, 6, 5, 4, 3, 2, 1, 1};

static void pause_ms(int ms)
{
    const struct timespec t = { 0, ms * 1000000L };
    nanosleep(&t, NULL);
}

/* each driver takes what waits; a protected host answers a first message and a guest links on the answer */
static void pump(NetUdp *a, NetUdp *b)
{
    for (int i = 0; i < 20; i++) {
        net_udp_query(a);
        net_udp_query(b);
        pause_ms(2);
    }
}

/* a datagram held (up to 200 ms of waiting), its message and data length; -1 when none came */
static int32_t take(NetUdp *u, uint8_t *from, int32_t *message, uint8_t *data, int32_t size)
{
    for (int i = 0; i < 100; i++) {
        if (net_udp_query(u)) {
            uint8_t any[NET_UDP_ADDRESS];
            net_udp_self(u, any);
            const int32_t n = net_udp_receive(u, any, message, data, size);
            memcpy(from, any, NET_UDP_ADDRESS);
            return n;
        }
        pause_ms(2);
    }
    return -1;
}

static void test_a_guest_links_and_talks_both_ways(void)
{
    NetUdp *const host = net_udp_open(0), *const guest = net_udp_open(0);
    uint8_t at_host[NET_UDP_ADDRESS], at_guest[NET_UDP_ADDRESS], from[NET_UDP_ADDRESS], data[0x200];
    int32_t message = 0;
    net_udp_self(host, at_host), net_udp_self(guest, at_guest);
    CHECK_EQ_INT(net_udp_protected(host), 0);
    CHECK_EQ_INT(net_udp_protect_host(host, KEY), 1);
    CHECK_EQ_INT(net_udp_protect_guest(guest, KEY, at_host), 1);
    CHECK_EQ_INT(net_udp_protected(host), 1);
    CHECK_EQ_INT(net_udp_send(guest, at_host, NET_DATA, (const uint8_t *)"hi", 2), 0);   /* no link yet: the first message goes instead */
    pump(host, guest);
    CHECK_EQ_INT(net_udp_query(host), 0);   /* the first message is not a datagram of the game */
    CHECK_EQ_INT(net_udp_send(guest, at_host, NET_DATA, (const uint8_t *)"hi", 2), 1);
    CHECK_EQ_INT(take(host, from, &message, data, sizeof data), 2);
    CHECK_EQ_INT(message, NET_DATA);
    CHECK_MEM(data, "hi", 2);
    CHECK_EQ_INT(net_udp_equal(from, at_guest), 1);
    CHECK_EQ_INT(net_udp_send(host, at_guest, NET_DATA, (const uint8_t *)"yes", 3), 1);
    CHECK_EQ_INT(take(guest, from, &message, data, sizeof data), 3);
    CHECK_MEM(data, "yes", 3);
    CHECK_EQ_INT(net_udp_equal(from, at_host), 1);
    uint8_t big[NET_UDP_MOST];
    for (size_t i = 0; i < sizeof big; i++) big[i] = (uint8_t)(i * 7);
    CHECK_EQ_INT(net_udp_send(guest, at_host, NET_DATA, big, sizeof big), 1);   /* the most a datagram holds, and the seal on top */
    CHECK_EQ_INT(take(host, from, &message, data, sizeof data), NET_UDP_MOST);
    CHECK_MEM(data, big, NET_UDP_MOST);
    CHECK_EQ_INT(net_udp_send(guest, at_host, NET_ACK, NULL, 0), 1);   /* a message alone */
    CHECK_EQ_INT(take(host, from, &message, data, sizeof data), 0);
    CHECK_EQ_INT(message, NET_ACK);
    /* the guest's find reaches its host only (not the LAN) and is answered through the link */
    CHECK_EQ_INT(net_udp_find(guest, "a game"), 1);
    CHECK_EQ_INT(take(host, from, &message, data, sizeof data), 0x20);
    CHECK_EQ_INT(message, NET_SERVER_ASK);
    net_udp_close(host), net_udp_close(guest);
}

static void test_a_wrong_key_links_nothing(void)
{
    NetUdp *const host = net_udp_open(0), *const guest = net_udp_open(0);
    uint8_t at_host[NET_UDP_ADDRESS], from[NET_UDP_ADDRESS], data[0x200];
    int32_t message = 0;
    net_udp_self(host, at_host);
    net_udp_protect_host(host, KEY);
    net_udp_protect_guest(guest, WRONG, at_host);
    CHECK_EQ_INT(net_udp_send(guest, at_host, NET_DATA, (const uint8_t *)"hi", 2), 0);
    pump(host, guest);
    CHECK_EQ_INT(net_udp_send(guest, at_host, NET_DATA, (const uint8_t *)"hi", 2), 0);
    CHECK_EQ_INT(take(host, from, &message, data, sizeof data), -1);
    CHECK_EQ_INT(take(guest, from, &message, data, sizeof data), -1);
    net_udp_close(host), net_udp_close(guest);
}

static void test_nothing_in_the_clear_gets_in_or_out(void)
{
    NetUdp *const host = net_udp_open(0), *const guest = net_udp_open(0), *const clear = net_udp_open(0);
    uint8_t at_host[NET_UDP_ADDRESS], at_guest[NET_UDP_ADDRESS], at_clear[NET_UDP_ADDRESS], from[NET_UDP_ADDRESS], data[0x200];
    int32_t message = 0;
    net_udp_self(host, at_host), net_udp_self(guest, at_guest), net_udp_self(clear, at_clear);
    net_udp_protect_host(host, KEY);
    /* a datagram of the game, in the clear, to a protected host: nothing held, nothing answered (a LAN search included) */
    CHECK_EQ_INT(net_udp_send(clear, at_host, NET_DATA, (const uint8_t *)"hi", 2), 1);
    CHECK_EQ_INT(net_udp_find(clear, "a game"), 1);
    CHECK_EQ_INT(net_udp_send(clear, at_host, NET_SERVER_ASK, (const uint8_t *)"a game", 6), 1);
    CHECK_EQ_INT(take(host, from, &message, data, sizeof data), -1);
    CHECK_EQ_INT(take(clear, from, &message, data, sizeof data), -1);
    /* the host has no link with that address: it sends nothing there, as a datagram of the game or as a message alone */
    CHECK_EQ_INT(net_udp_send(host, at_clear, NET_DATA, (const uint8_t *)"leak", 4), 0);
    CHECK_EQ_INT(net_udp_send(host, at_clear, NET_RESPONSE, (const uint8_t *)"leak", 4), 0);
    CHECK_EQ_INT(net_udp_send(host, NULL, NET_DATA, (const uint8_t *)"leak", 4), 0);   /* no broadcast either */
    CHECK_EQ_INT(take(clear, from, &message, data, sizeof data), -1);
    /* a guest's first datagram is a first message (marker, no word of the protocol, no trace of the text); asked again at once it sends nothing more */
    net_udp_protect_guest(guest, KEY, at_clear);
    CHECK_EQ_INT(net_udp_send(guest, at_clear, NET_DATA, (const uint8_t *)"secret text", 11), 0);
    CHECK_EQ_INT(take(clear, from, &message, data, sizeof data), 48);
    CHECK_EQ_INT((message >> 24) & 0xff, 0xd7);
    CHECK_EQ_INT(net_udp_send(guest, at_clear, NET_DATA, (const uint8_t *)"secret text", 11), 0);
    CHECK_EQ_INT(take(clear, from, &message, data, sizeof data), -1);   /* the gap between first messages */
    net_udp_close(host), net_udp_close(guest), net_udp_close(clear);
}

static void test_a_guest_talks_to_its_host_only(void)
{
    NetUdp *const host = net_udp_open(0), *const guest = net_udp_open(0), *const other = net_udp_open(0);
    uint8_t at_host[NET_UDP_ADDRESS], at_guest[NET_UDP_ADDRESS], at_other[NET_UDP_ADDRESS], from[NET_UDP_ADDRESS], data[0x200];
    int32_t message = 0;
    net_udp_self(host, at_host), net_udp_self(guest, at_guest), net_udp_self(other, at_other);
    net_udp_protect_host(host, KEY);
    net_udp_protect_guest(guest, KEY, at_host);
    CHECK_EQ_INT(net_udp_send(guest, at_other, NET_DATA, (const uint8_t *)"hi", 2), 0);
    CHECK_EQ_INT(net_udp_send(guest, NULL, NET_DATA, (const uint8_t *)"hi", 2), 0);
    CHECK_EQ_INT(take(other, from, &message, data, sizeof data), -1);
    /* a stranger's datagrams to the guest (clear ones, and what looks like a first message or an answer) are dropped */
    CHECK_EQ_INT(net_udp_send(other, at_guest, NET_DATA, (const uint8_t *)"hi", 2), 1);
    uint8_t fake[52] = { 0xd7, 1, 2, 0 };
    CHECK_EQ_INT(net_udp_send(other, at_guest, (int32_t)0xd7010200u, fake + 4, 48), 1);
    CHECK_EQ_INT(take(guest, from, &message, data, sizeof data), -1);
    net_udp_close(host), net_udp_close(guest), net_udp_close(other);
}

/* the service's open: host_key makes a host, "ip:port#KEY" in the hosts a guest of that host; a bad key opens nothing; none: as ever */
static void test_the_service_opens_protected_drivers(void)
{
    char text[NET_INVITE_TEXT + 1], line[96];
    net_invite_format(text, KEY);
    NetUdpService host_service = { .port = 0, .host_key = KEY };
    CHECK_EQ_INT(net_udp_service_sealed_host(&host_service), 1);   /* nothing open yet: every open is a sealed host or fails */
    const NetUdpService no_key = { .port = 0 };
    CHECK_EQ_INT(net_udp_service_sealed_host(&no_key), 0);   /* no key: no encrypted game to host */
    const uint32_t host_handle = net_udp_service_open(&host_service);
    CHECK(host_handle != 0);
    CHECK_EQ_INT(net_udp_service_sealed_host(&host_service), 1);
    NetUdp *const host = net_udp_service_get(&host_service, host_handle);
    CHECK_EQ_INT(net_udp_protected(host), 1);
    uint8_t at_host[NET_UDP_ADDRESS], from[NET_UDP_ADDRESS], data[0x200];
    int32_t message = 0;
    net_udp_self(host, at_host);
    snprintf(line, sizeof line, "127.0.0.1:%u#%s", (unsigned)net_udp_port(host), text);
    const char *const hosts[] = { line, NULL };
    NetUdpService guest_service = { .port = 0, .hosts = hosts };
    const uint32_t guest_handle = net_udp_service_open(&guest_service);
    CHECK(guest_handle != 0);
    NetUdp *const guest = net_udp_service_get(&guest_service, guest_handle);
    CHECK_EQ_INT(net_udp_protected(guest), 1);
    CHECK_EQ_INT(net_udp_service_sealed_host(&guest_service), 0);   /* sealed, but a guest */
    net_udp_service_send(&guest_service, guest_handle, at_host, NET_DATA, (uint8_t *)"hi", 2);   /* the first message */
    pump(host, guest);
    CHECK_EQ_INT(net_udp_service_send(&guest_service, guest_handle, at_host, NET_DATA, (uint8_t *)"hi", 2), 1);
    CHECK_EQ_INT(take(host, from, &message, data, sizeof data), 2);
    net_udp_service_close(&guest_service, guest_handle);
    net_udp_service_close(&host_service, host_handle);
    /* a bad invite, a key in the line with no address, a host and guests' lines together: nothing opens */
    const char *const bad[] = { "127.0.0.1:9495#K7QM", NULL };
    NetUdpService bad_service = { .port = 0, .hosts = bad };
    CHECK_EQ_INT((int)net_udp_service_open(&bad_service), 0);
    const char *const nowhere[] = { "#K7QM-2FXD-9RTA-HC4P", NULL };
    NetUdpService nowhere_service = { .port = 0, .hosts = nowhere };
    CHECK_EQ_INT((int)net_udp_service_open(&nowhere_service), 0);
    /* no key: a plain driver */
    const char *const plain[] = { "127.0.0.1:9495", NULL };
    NetUdpService plain_service = { .port = 0, .hosts = plain };
    const uint32_t plain_handle = net_udp_service_open(&plain_service);
    CHECK(plain_handle != 0);
    CHECK_EQ_INT(net_udp_protected(net_udp_service_get(&plain_service, plain_handle)), 0);
    CHECK_EQ_INT(net_udp_service_sealed_host(&plain_service), 0);
    plain_service.host_key = KEY;   /* a key set while a plain driver stays open: not a sealed host */
    CHECK_EQ_INT(net_udp_service_sealed_host(&plain_service), 0);
    net_udp_service_close(&plain_service, plain_handle);
}

/* a keyed line given to a driver already open (the menu's address while the network runs) is not taken as a plain host: nothing goes to it */
static void test_a_keyed_line_is_no_plain_host(void)
{
    NetUdp *const plain = net_udp_open(0), *const target = net_udp_open(0);
    char text[NET_INVITE_TEXT + 1], line[96];
    net_invite_format(text, KEY);
    snprintf(line, sizeof line, "127.0.0.1:%u#%s", (unsigned)net_udp_port(target), text);
    const char *const hosts[] = { line, NULL };
    CHECK_EQ_INT(net_udp_set_hosts(plain, hosts), 0);
    CHECK_EQ_INT(net_udp_add_host(plain, line), 0);
    CHECK_EQ_INT(net_udp_hosts(plain), 0);
    net_udp_find(plain, "anyone");
    for (int i = 0; i < 20; i++) pause_ms(5);
    CHECK_EQ_INT(net_udp_query(target), 0);
    net_udp_close(plain), net_udp_close(target);
}

/* the host is closed and opened again on its port (a restart): it has no link; a guest that hears nothing asks again, and the game goes on */
static void test_a_guest_links_again_with_a_restarted_host(void)
{
    NetUdp *host = net_udp_open(0), *const guest = net_udp_open(0);
    uint8_t at_host[NET_UDP_ADDRESS], from[NET_UDP_ADDRESS], data[0x200];
    int32_t message = 0;
    net_udp_self(host, at_host);
    net_udp_protect_host(host, KEY), net_udp_protect_guest(guest, KEY, at_host);
    net_udp_send(guest, at_host, NET_DATA, (const uint8_t *)"hi", 2);
    pump(host, guest);
    CHECK_EQ_INT(net_udp_send(guest, at_host, NET_DATA, (const uint8_t *)"one", 3), 1);
    CHECK_EQ_INT(take(host, from, &message, data, sizeof data), 3);
    net_udp_close(host);
    host = net_udp_open((uint16_t)(at_host[4] << 8 | at_host[5]));
    CHECK(host != NULL);
    if (host == NULL) {
        net_udp_close(guest);
        return;
    }
    CHECK_EQ_INT(net_udp_protect_host(host, KEY), 1);
    for (int i = 0; i < 31; i++) pause_ms(100);   /* the guest has heard nothing for a while */
    net_udp_send(guest, at_host, NET_DATA, (const uint8_t *)"two", 3);   /* sealed for a link the host lost, with a new first message beside it */
    pump(host, guest);
    CHECK_EQ_INT(net_udp_query(host), 0);   /* the old link's datagram is not the new host's */
    CHECK_EQ_INT(net_udp_send(guest, at_host, NET_DATA, (const uint8_t *)"three", 5), 1);
    CHECK_EQ_INT(take(host, from, &message, data, sizeof data), 5);
    CHECK_MEM(data, "three", 5);
    CHECK_EQ_INT(net_udp_send(host, from, NET_DATA, (const uint8_t *)"back", 4), 1);
    CHECK_EQ_INT(take(guest, from, &message, data, sizeof data), 4);
    net_udp_close(host), net_udp_close(guest);
}

int main(void)
{
    setenv("TNFS_NET_LOOPBACK", "1", 1);
    test_a_guest_links_and_talks_both_ways();
    test_a_wrong_key_links_nothing();
    test_nothing_in_the_clear_gets_in_or_out();
    test_a_guest_talks_to_its_host_only();
    test_the_service_opens_protected_drivers();
    test_a_keyed_line_is_no_plain_host();
    test_a_guest_links_again_with_a_restarted_host();
    return TEST_REPORT();
}
