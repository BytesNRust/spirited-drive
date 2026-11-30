/* port (online): a guest plays in the host's mode while in its game. The mode is forced in memory (port_mode_force): port.cfg is never written, and the guest's own
 * mode comes back when the game is left. Nothing here draws or touches the window: a 1 answer says the mode in use changed, for the caller to follow. */
#ifndef TNFS_LINK_MODE_H
#define TNFS_LINK_MODE_H

#include "game/race/session_rules.h"

#include <stddef.h>

/* The lobby's turn. `guest`: in a host's game as its guest; `host`: the rules that came with the host's settings (lobby_rules.h), NULL when none came. 1 when the
 * mode in use changed. */
int link_mode_follow(int guest, const SessionRules *host);
/* A race starting under a host that sends no lobby message: the mode its rules name, for the race, with no notice. 1 when the mode in use changed. */
int link_mode_race(const SessionRules *host);
/* The game is left: the own mode back. 1 when the mode in use changed. */
int link_mode_leave(void);
/* The notice waiting to be shown, once: 1 with its text in `out` (the menus' encoding), 0 for none. */
int link_mode_notice(int german, char *out, size_t size);

#endif
