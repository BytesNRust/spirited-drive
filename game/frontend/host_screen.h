/* port (dep115; owner's design, notes/captures/host-screen): the Host a race screen (not an exe function), the Join a race screen's twin
 * (join_screen.h). Under the Host a race tile, at the Join screen's rows: CONNECTION TYPE < LAN/INTERNET >, HOST IP (this machine's,
 * shown, not edited), PORT; HOST RACE in the foot beside CANCEL. What goes wrong, and an internet race's hint, in the right column. */
#ifndef TNFS_HOST_SCREEN_H
#define TNFS_HOST_SCREEN_H

#include "game/frontend/join_screen.h"

#include <stdint.h>

typedef enum { HOST_ITEM_TYPE, HOST_ITEM_PORT, HOST_ITEM_START, HOST_ITEM_CANCEL, HOST_ITEMS } HostItem;

/* HOST RACE in the foot, left of CANCEL, the tiles' words' size */
enum { HOST_START_X = 300, HOST_START_Y = 440, HOST_START_W = 170, HOST_START_H = 28 };

/* where an item is clicked (a field's whole row), and where the pointer goes when the keys move onto it; the rows are join_screen_rect's */
JoinRect host_screen_rect(HostItem item);

/* the focus after Up (down 0) or Down (down 1): TYPE, PORT, HOST RACE, CANCEL, round */
HostItem host_screen_step(HostItem from, int down);

typedef struct HostScreenOps {
    void (*pointer_move_to)(void *ctx, int32_t x, int32_t y);
    int32_t (*pointer_in_rect)(void *ctx, int32_t x0, int32_t x1, int32_t y0, int32_t y1);
    int32_t (*key)(void *ctx);       /* the menus' key, 0 when none */
    int32_t (*buttons)(void *ctx);   /* the pointer's: 1 left, 2 right */
    void (*draw)(void *ctx, HostItem focus, int internet);
    void (*sound)(void *ctx, int32_t sound);
    void (*idle)(void *ctx);
    void (*forget)(void *ctx);                 /* the presses made before now let go */
    void (*type)(void *ctx, int internet);     /* the connection type changed */
    void (*edit)(void *ctx, int internet);     /* PORT: its dialog (Enter writes, Escape keeps the value) */
    /* HOST RACE: not 0 the race opened (to Control Central); 0 back here, what went wrong said by it */
    int32_t (*start)(void *ctx, int internet);
    void *ctx;
} HostScreenOps;

enum { HOST_SCREEN_BACK = 0, HOST_SCREEN_RACE = 1 };

/* The screen until a race is opened (HOST_SCREEN_RACE) or CANCEL, Escape or the right button leave it (HOST_SCREEN_BACK). It opens on the
 * connection type. Up and Down walk the items; Left / Right and Enter on the type change it (a click on its row too); Left / Right pass
 * between HOST RACE and CANCEL; Enter, space or a click on PORT opens its dialog, on HOST RACE opens the race. A key or a button already
 * down does nothing until let go. */
int32_t host_screen_run(int internet, const HostScreenOps *ops);

#endif
