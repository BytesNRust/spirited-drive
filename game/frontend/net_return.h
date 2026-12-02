/* port: why a guest is back from a link game, for the Multiplayer screen to say (notes/net-quit-flow-design-2026-12-01.md). The race's
 * and the link's code note what happened; the main menu asks once. A host, and one who never joined, are told nothing. */
#ifndef TNFS_NET_RETURN_H
#define TNFS_NET_RETURN_H

#include "game/frontend/net_texts.h"

#include <stdint.h>

/* KICKED and EXIT go to Multiplayer too and say nothing (the screen has no text for them): a player put out of the lobby, and one who left on purpose
 * from Control Central (host or guest): the owner's three levels, Game Mode, Multiplayer, then Control Central or the lobby: a leaving goes one up */
typedef enum { NET_RETURN_NONE, NET_RETURN_LEFT, NET_RETURN_HOST_CLOSED, NET_RETURN_HOST_LOST, NET_RETURN_KICKED, NET_RETURN_EXIT } NetReturn;

void net_return_forget(void);          /* a new try to join, or hosting: nothing of the game before */
void net_return_guest(void);           /* joined another's game */
void net_return_quit(void);            /* the race quit from the pause menu */
void net_return_lost(void);            /* the link to the host gone */
void net_return_left(void);            /* left on purpose from Control Central: Esc and Yes (host or guest) */
void net_return_leaving(int closing);  /* 1 while this machine closes its own links, which is not the host's doing */

/* The reason, if there is one, given the host's goodbye (NET_BYE, NET_KILL or 0); it is then kept for the screen and not told again. */
NetReturn net_return_decide(int32_t host_said);
void net_return_drop_pending(void);    /* the notice was not wanted after all: only it, not the game joined since */
NetReturn net_return_notice(void);     /* what the screen has to say: once */
NetText net_return_text(NetReturn why);
int net_return_silent(NetReturn why);   /* 1 when the screen says nothing for it */

#endif
