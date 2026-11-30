/* The UDP socket's log: one line for what repeats, a bound on all of it, public addresses withheld. */
#include "game/net/net_server.h"
#include "game/net/net_udp.h"
#include "game/net/net_udp_log.h"
#include "game/sys/port_log.h"
#include "tests/test.h"

#include <stdio.h>
#include <string.h>

static char text[64 * 1024];

static void read_log(void)
{
    port_log_close_file();
    FILE *const f = fopen("net_udp_log_test.log", "rb");
    const size_t n = f != NULL ? fread(text, 1, sizeof text - 1, f) : 0;
    if (f != NULL) fclose(f);
    text[n] = '\0';
}

static int times(const char *what)
{
    int n = 0;
    for (const char *at = strstr(text, what); at != NULL; at = strstr(at + 1, what)) n++;
    return n;
}

/* the driver writes it: opened, a send, what arrived, a send the system refuses, closed */
static void test_the_driver(void)
{
    CHECK(port_log_open_file("net_udp_log_test.log"));
    NetUdp *const a = net_udp_open(0), *const b = net_udp_open(0);
    CHECK(a != NULL && b != NULL);
    if (a == NULL || b == NULL) return;
    uint8_t to[NET_UDP_ADDRESS] = { 127, 0, 0, 1 }, from[NET_UDP_ADDRESS], data[NET_UDP_MOST];
    to[4] = (uint8_t)(net_udp_port(b) >> 8), to[5] = (uint8_t)net_udp_port(b);
    CHECK_EQ_INT(net_udp_send(a, to, NET_SERVER_ASK, (const uint8_t *)"x", 1), 1);
    int32_t message = 0;
    for (int i = 0; i < 100000 && message == 0; i++) {
        memcpy(from, to, sizeof from);
        net_udp_query(b);
        memset(from, 0, sizeof from);
        net_udp_self(b, from);
        net_udp_receive(b, from, &message, data, sizeof data);
    }
    CHECK_EQ_INT(message, NET_SERVER_ASK);
    to[4] = to[5] = 0;   /* port 0: POSIX refuses it, Windows takes it; the log says which */
    const int32_t went = net_udp_send(a, to, NET_ACK, NULL, 0);
    char sent[96], heard[96];
    snprintf(sent, sizeof sent, "net: sent srv to 127.0.0.1:%u\n", (unsigned)net_udp_port(b));
    snprintf(heard, sizeof heard, "net: heard srv from 127.0.0.1:%u (1 bytes)\n", (unsigned)net_udp_port(a));
    net_udp_close(a), net_udp_close(b);
    read_log();
    CHECK_EQ_INT(times("net: UDP socket on port "), 2);
    CHECK_EQ_INT(times(sent), 1);
    CHECK_EQ_INT(times(heard), 1);
    CHECK_EQ_INT(times("net: could not send ack to 127.0.0.1:0: "), went ? 0 : 1);
    CHECK_EQ_INT(times("net: sent ack to 127.0.0.1:0\n"), went ? 1 : 0);
    CHECK_EQ_INT(times("net: UDP socket closed: "), 2);
    CHECK_EQ_INT(times("net: receive failed"), 0);   /* nothing waiting is no failure */
}

int main(void)
{
    test_the_driver();
    static const uint8_t self[6] = { 192, 168, 1, 20, 0x3a, 0x98 }, broadcast[6] = { 192, 168, 1, 255, 0x3a, 0x98 };
    static const uint8_t peer[6] = { 10, 0, 0, 7, 0x3a, 0x98 }, public_one[6] = { 93, 184, 216, 34, 0x3a, 0x98 };
    static const uint8_t others[3][6] = { { 172, 16, 5, 4, 0, 1 }, { 169, 254, 3, 3, 0, 1 }, { 127, 0, 0, 1, 0, 1 } };
    static const uint8_t not_private[3][6] = { { 172, 32, 0, 1, 0, 1 }, { 192, 169, 0, 1, 0, 1 }, { 11, 0, 0, 1, 0, 1 } };
    CHECK(port_log_open_file("net_udp_log_test.log"));
    NetUdpLog log = { 0 };
    net_udp_log_open(&log, self);
    for (int i = 0; i < 100; i++) net_udp_log_sent(&log, broadcast, NET_SERVER_ASK, 0, "");
    net_udp_log_sent(&log, broadcast, NET_SERVER_ASK, 65, "No route to host");
    net_udp_log_sent(&log, broadcast, NET_SERVER_ASK, 65, "No route to host");
    for (int i = 0; i < 100; i++) net_udp_log_heard(&log, peer, NET_SERVER_ASK, 0x20);
    net_udp_log_heard(&log, peer, NET_GAME_INFO, NET_GAME_INFO_SIZE);
    net_udp_log_heard(&log, peer, 0x01020304, 3);
    net_udp_log_heard(&log, public_one, NET_DATA, 8);
    net_udp_log_receive_failed(&log, 10052, "Winsock error 10052");
    net_udp_log_receive_failed(&log, 10052, "Winsock error 10052");
    for (int i = 0; i < 3; i++) net_udp_log_heard(&log, others[i], NET_DATA, 1), net_udp_log_heard(&log, not_private[i], NET_DATA, 2);
    net_udp_log_close(&log);
    read_log();
    CHECK_EQ_INT(times("net: UDP socket on port 15000, own address 192.168.1.20\n"), 1);
    CHECK_EQ_INT(times("net: sent srv to 192.168.1.255:15000\n"), 1);
    CHECK_EQ_INT(times("net: could not send srv to 192.168.1.255:15000: No route to host (65)\n"), 1);
    CHECK_EQ_INT(times("net: heard srv from 10.0.0.7:15000 (32 bytes)\n"), 1);
    CHECK_EQ_INT(times("net: heard dec from 10.0.0.7:15000 (76 bytes)\n"), 1);
    CHECK_EQ_INT(times("net: heard 0x01020304 from 10.0.0.7:15000 (3 bytes)\n"), 1);
    CHECK_EQ_INT(times("net: heard dat from a public address:15000 (8 bytes)\n"), 1);
    CHECK_EQ_INT(times("net: receive failed: Winsock error 10052 (10052)\n"), 1);
    CHECK(times("172.16.5.4") == 1 && times("169.254.3.3") == 1 && times("127.0.0.1") == 1);
    CHECK(times("93.184") == 0 && times("172.32") == 0 && times("192.169") == 0 && times("11.0.0.1") == 0);
    CHECK_EQ_INT(times("net: UDP socket closed: 100 sent, 2 not sent, 109 heard\n"), 1);

    /* a flood of peers: the lines are bounded */
    CHECK(port_log_open_file("net_udp_log_test.log"));
    NetUdpLog full = { 0 };
    for (int i = 0; i < 1000; i++) {
        const uint8_t from[6] = { 10, 1, (uint8_t)(i >> 8), (uint8_t)i, 0, 1 };
        net_udp_log_heard(&full, from, NET_DATA, 1);
    }
    static const uint8_t lan[6] = { 192, 168, 1, 255, 0x3a, 0x98 };
    net_udp_log_sent(&full, lan, NET_SERVER_ASK, 65, "No route to host");   /* what strangers send leaves room for our own troubles */
    net_udp_log_receive_failed(&full, 10052, "Winsock error 10052");
    read_log();
    CHECK_EQ_INT(times("net: heard "), NET_UDP_LOG_HEARD);
    CHECK_EQ_INT(times("net: could not send srv to 192.168.1.255:15000"), 1);
    CHECK_EQ_INT(times("net: receive failed: "), 1);
    CHECK_EQ_INT(times("net: more heard than this is not logged\n"), 1);
    remove("net_udp_log_test.log"), remove("net_udp_log_test.log.1");
    return TEST_REPORT();
}
