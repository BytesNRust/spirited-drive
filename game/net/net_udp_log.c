/* The UDP socket's log (net_udp_log.h) */
#include "game/net/net_udp_log.h"

#include "game/sys/port_log.h"

#include <stdio.h>
#include <string.h>

enum { SENT, NOT_SENT, HEARD, RECEIVE_FAILED, WHERE = 32, KIND = 12 };

/* a home or office network's, this machine's or the broadcast: names nobody */
static int local(const uint8_t *a)
{
    return a[0] == 10 || a[0] == 127 || (a[0] == 172 && a[1] >= 16 && a[1] <= 31) || (a[0] == 192 && a[1] == 168) ||
           (a[0] == 169 && a[1] == 254) || (a[0] & a[1] & a[2] & a[3]) == 0xff;
}

static void ip_text(const uint8_t *a, char out[WHERE])
{
    if (local(a)) snprintf(out, WHERE, "%u.%u.%u.%u", a[0], a[1], a[2], a[3]);
    else snprintf(out, WHERE, "a public address");
}

static void where_text(const uint8_t *a, char out[WHERE + 8])
{
    char ip[WHERE];
    ip_text(a, ip);
    snprintf(out, WHERE + 8, "%s:%u", ip, (unsigned)(a[4] << 8 | a[5]));
}

/* the protocol's messages are 0xea and three letters */
static void kind_text(int32_t message, char out[KIND])
{
    const uint32_t m = (uint32_t)message;
    const unsigned a = m >> 16 & 0xff, b = m >> 8 & 0xff, c = m & 0xff;
    if (m >> 24 == 0xea && a >= 'a' && a <= 'z' && b >= 'a' && b <= 'z' && c >= 'a' && c <= 'z')
        snprintf(out, KIND, "%c%c%c", (int)a, (int)b, (int)c);
    else snprintf(out, KIND, "0x%08x", (unsigned)m);
}

/* 1 when this has not been logged and there is room: it is remembered */
static int new_line(NetUdpLog *log, int what, const uint8_t *address, int32_t message, int32_t error)
{
    static const uint8_t none[6] = { 0 };
    const uint8_t *const a = address != NULL ? address : none;
    for (int i = 0; i < log->used && i < NET_UDP_LOG_LINES; i++)
        if (log->seen[i].what == what && log->seen[i].message == message && log->seen[i].error == error &&
            memcmp(log->seen[i].address, a, 6) == 0)
            return 0;
    if (what == HEARD && log->heard_lines >= NET_UDP_LOG_HEARD) {
        if (log->heard_lines == NET_UDP_LOG_HEARD) port_log("net: more heard than this is not logged\n"), log->heard_lines++;
        return 0;
    }
    if (log->used >= NET_UDP_LOG_LINES) {
        if (log->used == NET_UDP_LOG_LINES) port_log("net: more than this is not logged\n"), log->used++;
        return 0;
    }
    memcpy(log->seen[log->used].address, a, 6);
    log->seen[log->used].what = (uint8_t)what;
    log->seen[log->used].message = message;
    log->seen[log->used].error = error;
    log->used++;
    log->heard_lines += what == HEARD;
    return 1;
}

void net_udp_log_open(NetUdpLog *log, const uint8_t *self)
{
    (void)log;
    char ip[WHERE];
    ip_text(self, ip);
    port_log("net: UDP socket on port %u, own address %s\n", (unsigned)(self[4] << 8 | self[5]), ip);
}

void net_udp_log_sent(NetUdpLog *log, const uint8_t *address, int32_t message, int32_t error, const char *words)
{
    if (error == 0) log->sent++;
    else log->failed++;
    if (!new_line(log, error == 0 ? SENT : NOT_SENT, address, message, error)) return;
    char where[WHERE + 8], kind[KIND];
    where_text(address, where), kind_text(message, kind);
    if (error == 0) port_log("net: sent %s to %s\n", kind, where);
    else port_log("net: could not send %s to %s: %s (%d)\n", kind, where, words, (int)error);
}

void net_udp_log_heard(NetUdpLog *log, const uint8_t *from, int32_t message, int32_t size)
{
    log->heard++;
    if (!new_line(log, HEARD, from, message, 0)) return;
    char where[WHERE + 8], kind[KIND];
    where_text(from, where), kind_text(message, kind);
    port_log("net: heard %s from %s (%d bytes)\n", kind, where, (int)size);
}

void net_udp_log_receive_failed(NetUdpLog *log, int32_t error, const char *words)
{
    if (new_line(log, RECEIVE_FAILED, NULL, 0, error)) port_log("net: receive failed: %s (%d)\n", words, (int)error);
}

void net_udp_log_close(const NetUdpLog *log)
{
    port_log("net: UDP socket closed: %u sent, %u not sent, %u heard\n", (unsigned)log->sent, (unsigned)log->failed,
             (unsigned)log->heard);
}
