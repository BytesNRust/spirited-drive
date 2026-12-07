/* port (dep115; owner's redesign, notes/captures/join-redesign): the Join a race and Watch a race screen in the game (join_screen.h's
 * rows drawn and run, join_form.h's values, join_connect.h's CONNECT). The Multiplayer screen's glue (menu_glue_network.c) gives it the
 * screen's picture and the games box. */
#ifndef TNFS_JOIN_GLUE_H
#define TNFS_JOIN_GLUE_H

#include "game/frontend/net_journey.h"

#include <stdint.h>

typedef struct JoinGlueOps {
    void (*backdrop)(void *ctx, int cancel_lit);              /* the screen's picture with the chosen tile, on the screen picture, not shown */
    void (*present)(void *ctx);                               /* the screen picture shown */
    int (*box)(void *ctx, int watching, NetPick *pick);       /* SEARCH RACES: the games box, 1 a race picked */
    void *ctx;
} JoinGlueOps;

/* The screen until a race is picked (1, *pick set, the network's saved host asked for it when it came from CONNECT) or the player goes
 * back (0). The values are the session's: loaded the first time, the key kept in memory only. */
int join_glue_pick(int watching, const JoinGlueOps *o, NetPick *pick);

/* The foot's left button (CONNECT, HOST RACE): its ink from the CD's DONE margin, at DONE's size, red, yellow when `lit`. On the screen picture. */
void join_glue_foot_word(const char *word, int lit);

/* The session's values forgotten, the key wiped: on quit. */
void join_glue_forget(void);

#endif
