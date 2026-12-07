/* The UDP driver (net_udp.h) as a network service's driver (port only, not
 * an exe function): its record for the drivers' table (0052cdc0) and the
 * handles the session keeps (+0x10, a uint32_t, so not a pointer) mapped to
 * the open drivers. The session's driver hooks call net_udp_* on
 * net_udp_service_get(handle). */
#ifndef TNFS_NET_UDP_SERVICE_H
#define TNFS_NET_UDP_SERVICE_H

#include "game/net/net_service.h"
#include "game/net/net_udp.h"

#include <stdint.h>

enum { NET_UDP_HANDLES = 4 };

extern const NetServiceDriver NET_UDP_DRIVER;  /* "UDP (LAN / IP)", its GUID ("TNFS UDP LAN/IP") for initnetservice */

typedef struct {
    uint16_t port;                        /* the one to bind (0: any) */
    const char *const *hosts;             /* direct hosts ("a.b.c.d:port"), NULL-terminated, or NULL */
    const uint8_t *host_key;              /* port: an encrypted game's invite key (10 bytes) when this machine hosts one, else NULL */
    NetUdp *open[NET_UDP_HANDLES];        /* handle i + 1 */
    uint8_t kept_key[10];                 /* port: net_udp_service_keep_key's copy, which host_key then points at */
} NetUdpService;

/* port: the service keeps its own copy of an encrypted game's invite key (10 bytes) and hosts one from its next open on */
void net_udp_service_keep_key(NetUdpService *s, const uint8_t key[10]);
/* port: the kept copy wiped; the next opens host no encrypted game. Again, or with no key kept: nothing more happens */
void net_udp_service_forget_key(NetUdpService *s);

/* The driver's +0x20: a driver bound to the port with the direct hosts
 * added; its handle (1..NET_UDP_HANDLES), 0 when none could open. An encrypted game (port): with host_key the driver hosts one; a direct host
 * written "a.b.c.d:port#KEY" (net_invite.h) is the one its guest links with. A bad key, or no random source, opens no driver (nothing is then sent in the clear). */
uint32_t net_udp_service_open(NetUdpService *s);

/* port: the direct hosts changed while drivers are open: the list replaces the one the next opens read, and each open driver takes it
 * in place of its own (a search under way asks the new ones from its next ask on). The list must outlive the service's use of it. */
void net_udp_service_set_hosts(NetUdpService *s, const char *const *hosts);

/* The driver's +0x24: the handle's driver closed (0 or unknown: nothing) */
void net_udp_service_close(NetUdpService *s, uint32_t handle);

/* port: 1 when the service has a host key and every driver open hosts the encrypted game (none open: the next opens are sealed hosts or
 * fail); 0 without a key or with any driver open in the clear or as a guest */
int net_udp_service_sealed_host(const NetUdpService *s);

/* The handle's driver, NULL for 0 or one not open */
NetUdp *net_udp_service_get(const NetUdpService *s, uint32_t handle);

/* The hooks the protocol's ops take, ctx a NetUdpService (or a struct that
 * starts with one); a handle not open: 0 / nothing */
int32_t net_udp_service_send(void *ctx, uint32_t handle, uint8_t *address, int32_t message, uint8_t *data,
                             int32_t size);                                          /* +0x54 */
void net_udp_service_send_word(void *ctx, uint32_t handle, uint8_t *address, int32_t message, int32_t ecx,
                               int32_t arg);  /* +0x54 with no data (ack, bye, out: ecx and arg 0) */
int32_t net_udp_service_receive(void *ctx, uint32_t handle, uint8_t *address, int32_t *message, uint8_t *data,
                                int32_t size);                                       /* +0x58 */
int32_t net_udp_service_equal(void *ctx, uint32_t handle, const uint8_t *a, const uint8_t *b);  /* +0x40 */
int32_t net_udp_service_query(void *ctx, uint32_t handle);                           /* +0x50 */
int32_t net_udp_service_ready(void *ctx, uint32_t handle);                           /* +0x4c: 1 */
void net_udp_service_link(void *ctx, uint32_t handle, uint8_t *address, int32_t message, int32_t closing);  /* +0x5c */
int32_t net_udp_service_find(void *ctx, uint32_t handle, const char *name);          /* +0x34 */

#endif
