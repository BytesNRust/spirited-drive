/* port: the direct hosts a search asks, besides the LAN's broadcast (not an exe function): the ones --net-host gave and the one the player
 * saved (net_address.h's text). The list is what NetUdpService.hosts points to, so it lives as long as the link game does. */
#ifndef TNFS_NET_HOST_LIST_H
#define TNFS_NET_HOST_LIST_H

#include "game/net/net_address.h"
#include "game/net/net_udp.h"

enum { NET_HOST_LIST_MAX = NET_UDP_HOSTS };

typedef struct {
    const char *base[NET_HOST_LIST_MAX + 1];   /* the command line's (pointers: they live as long as the process) */
    char saved[NET_ADDRESS_TEXT];              /* "" none */
    const char *list[NET_HOST_LIST_MAX + 1];   /* NULL-terminated: the saved one, then the base ones, none twice */
} NetHostList;

/* Starts from the command line's hosts (NULL-terminated, or NULL; at most NET_HOST_LIST_MAX are kept) and no saved one; the list */
const char *const *net_host_list_init(NetHostList *l, const char *const *base);

/* The saved one is now `address` ("a.b.c.d:port"; "", NULL, or anything that is not one: none); the list */
const char *const *net_host_list_set_saved(NetHostList *l, const char *address);

#endif
