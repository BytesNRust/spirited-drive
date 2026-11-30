/* port (notes/net-central-car-showcase-2026-11-30.md, option B): in a Restomod link game the car card opens the SETUP panel alone (colour,
 * transmission, ABS, traction control) over Control Central. The panel serves the link while it is up and gives way when the host starts. */
#ifndef TNFS_NET_SETUP_H
#define TNFS_NET_SETUP_H

#include <stdint.h>

/* 1 when the card's click opens the panel: a link game (`link`), not watched, in a Restomod session, `car` one of the eight (an added car
 * is not offered in a link game and the Warrior has no page) */
int net_setup_offered(int link, int watching, int restomod, int car);
/* 1 when the panel closes at once: the link is lost or gone, or a guest's (`host` 0) host has started */
int net_setup_must_close(int link_lost, int host, int start_waiting);

/* what an open panel asks of the link (menu_glue_setup.c) */
typedef struct SetupPanelLink {
    int (*leave)(void *ctx);   /* once a frame: the link served; 1: close now */
    void *ctx;
    int colours_held;          /* the host plays without car colours: the Color row says so and cannot be changed */
} SetupPanelLink;

/* the CD pages' SETUP panel for `car` over the screen as it is, in `palette` (8 bits a channel), until closed or taken away */
void glue_setup_panel(int car, const uint8_t *palette, const SetupPanelLink *link);

#endif
