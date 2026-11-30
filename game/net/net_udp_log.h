/* port: what the game's UDP socket did, in the log, to tell why a machine's game is not listed: each kind of thing once a peer (what
 * repeats every few seconds is one line), NET_UDP_LOG_LINES at most a socket. Addresses of a home or office network are written
 * whole; any other is only "a public address". */
#ifndef TNFS_NET_UDP_LOG_H
#define TNFS_NET_UDP_LOG_H

#include <stdint.h>

enum { NET_UDP_LOG_LINES = 64, NET_UDP_LOG_HEARD = 32 /* of them, at most, for what arrives */ };

typedef struct {
    struct {
        uint8_t address[6];   /* IPv4 and port, network order */
        uint8_t what;
        int32_t message, error;
    } seen[NET_UDP_LOG_LINES];
    int used, heard_lines;
    uint32_t sent, failed, heard;   /* every datagram, logged or not */
} NetUdpLog;

/* An address as the net layer holds it (IPv4 then port, network order) */
void net_udp_log_open(NetUdpLog *log, const uint8_t *self);
/* A send to `address`: `error` 0 when it went, else the system's code and its words */
void net_udp_log_sent(NetUdpLog *log, const uint8_t *address, int32_t message, int32_t error, const char *words);
void net_udp_log_heard(NetUdpLog *log, const uint8_t *from, int32_t message, int32_t size);
void net_udp_log_receive_failed(NetUdpLog *log, int32_t error, const char *words);
void net_udp_log_close(const NetUdpLog *log);

#endif
