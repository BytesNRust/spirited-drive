/* port: see net_host_list.h */
#include "game/net/net_host_list.h"

#include <string.h>

static void rebuild(NetHostList *l)
{
    int n = 0;
    if (l->saved[0] != '\0') l->list[n++] = l->saved;
    for (int i = 0; l->base[i] != NULL && n < NET_HOST_LIST_MAX; i++)
        if (l->saved[0] == '\0' || strcmp(l->base[i], l->saved) != 0) l->list[n++] = l->base[i];
    l->list[n] = NULL;
}

const char *const *net_host_list_init(NetHostList *l, const char *const *base)
{
    memset(l, 0, sizeof *l);
    for (int i = 0; base != NULL && base[i] != NULL && i < NET_HOST_LIST_MAX; i++) l->base[i] = base[i];
    rebuild(l);
    return l->list;
}

const char *const *net_host_list_set_saved(NetHostList *l, const char *address)
{
    l->saved[0] = '\0';
    if (address != NULL && strlen(address) < sizeof l->saved) memcpy(l->saved, address, strlen(address) + 1);
    rebuild(l);
    return l->list;
}
