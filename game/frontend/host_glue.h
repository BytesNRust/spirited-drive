/* port (dep115; owner's design, notes/captures/host-screen): the Host a race screen in the game (host_screen.h's rows drawn and run, each
 * type's port from host_port.h, this machine's IP from the network). The Multiplayer screen's glue (menu_glue_network.c) gives it the
 * screen's picture and opens the race. */
#ifndef TNFS_HOST_GLUE_H
#define TNFS_HOST_GLUE_H

#include <stdint.h>

typedef struct HostGlueOps {
    void (*backdrop)(void *ctx, int cancel_lit);   /* the screen's picture with the chosen tile, on the screen picture, not shown */
    void (*present)(void *ctx);                    /* the screen picture shown */
    /* HOST RACE: the race opened on `port`, internet 1 with a key: 1 opened (the port is then saved for the type), 0 not */
    int (*open)(void *ctx, int internet, uint16_t port);
    void *ctx;
} HostGlueOps;

/* The screen until the race is opened (1) or the player goes back (0). It opens on the type chosen last in this session, LAN at first. */
int host_glue_run(const HostGlueOps *o);

#endif
