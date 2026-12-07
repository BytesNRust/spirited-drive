/* port (dep115; owner's redesign, notes/captures/join-redesign): the Join a race and Watch a race screen (not an exe function). Under the
 * chosen tile, rows at a fixed step: CONNECTION TYPE < LAN/INTERNET >, HOST IP, PORT, KEY (INTERNET only), then SEARCH RACES (LAN only).
 * The foot: CONNECT at the left, where the other screens have DONE, CANCEL at the right, as on the tiles' screen; Left and Right walk it.
 * Nothing is searched until SEARCH RACES or CONNECT is chosen. */
#ifndef TNFS_JOIN_SCREEN_H
#define TNFS_JOIN_SCREEN_H

#include <stdint.h>

typedef enum {
    JOIN_ITEM_TYPE, JOIN_ITEM_IP, JOIN_ITEM_PORT, JOIN_ITEM_KEY, JOIN_ITEM_SEARCH, JOIN_ITEM_CONNECT, JOIN_ITEM_CANCEL, JOIN_ITEMS
} JoinItem;

/* the layout, 640 x 480: labels at JOIN_LABEL_X, values at JOIN_VALUE_X, a row's top JOIN_ROW_TOP + JOIN_ROW_STEP * row; the foot's two
 * buttons (CONNECT left, CANCEL right) each JOIN_FOOT_W x JOIN_FOOT_H from JOIN_FOOT_Y, the tiles' screen's CANCEL's box */
enum { JOIN_LABEL_X = 28, JOIN_VALUE_X = 220, JOIN_VALUE_RIGHT = 344, JOIN_ROW_TOP = 262, JOIN_ROW_STEP = 30, JOIN_ROW_H = 20 };
enum { JOIN_FOOT_Y = 416, JOIN_FOOT_W = 160, JOIN_FOOT_H = 64 };

typedef struct JoinRect {
    int16_t x, y, w, h;
} JoinRect;

/* where an item is clicked (a field's whole row), and where the pointer goes when the keys move onto it */
JoinRect join_screen_rect(JoinItem item);

/* not 0 when the item is on the screen: KEY only on INTERNET, SEARCH RACES only on LAN */
int join_screen_shown(JoinItem item, int internet);

/* the focus after Up (down 0) or Down (down 1) from `from`: the shown items in order, round from CANCEL to the type and back */
JoinItem join_screen_step(JoinItem from, int internet, int down);

typedef struct JoinScreenOps {
    void (*pointer_move_to)(void *ctx, int32_t x, int32_t y);
    int32_t (*pointer_in_rect)(void *ctx, int32_t x0, int32_t x1, int32_t y0, int32_t y1);
    int32_t (*key)(void *ctx);       /* the menus' key, 0 when none */
    int32_t (*buttons)(void *ctx);   /* the pointer's: 1 left, 2 right */
    void (*draw)(void *ctx, JoinItem focus, int internet);
    void (*sound)(void *ctx, int32_t sound);
    void (*idle)(void *ctx);
    void (*forget)(void *ctx);                    /* the presses made before now let go */
    void (*type)(void *ctx, int internet);        /* the connection type changed */
    /* HOST IP, PORT or KEY: its dialog (Enter writes, Escape keeps the value); the type after it (a pasted IP:PORT#KEY is INTERNET's) */
    int (*edit)(void *ctx, JoinItem field, int internet);
    /* SEARCH RACES (the games box) or CONNECT: not 0 a race joined (to the race); 0 back here, what went wrong said by it */
    int32_t (*search)(void *ctx);
    int32_t (*connect)(void *ctx, int internet);
    void *ctx;
} JoinScreenOps;

enum { JOIN_SCREEN_BACK = 0, JOIN_SCREEN_RACE = 1 };

/* The screen until a race is joined (JOIN_SCREEN_RACE) or CANCEL, Escape or the right button leave it (JOIN_SCREEN_BACK). It opens on the
 * connection type. Up and Down walk the items; Left / Right and Enter on the type change it (a click on its row too); Left / Right pass
 * between SEARCH RACES and CONNECT; Enter, space or a click on a field opens its dialog, on SEARCH RACES or CONNECT runs it. Back from a
 * search or a connect that did not join, the focus is on what ran. A key or a button already down does nothing until let go. */
int32_t join_screen_run(int internet, const JoinScreenOps *ops);

#endif
