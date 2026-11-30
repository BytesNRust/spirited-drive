/* port (online): link_mode.h in the menus (link_mode_glue.c). */
#ifndef TNFS_LINK_MODE_GLUE_H
#define TNFS_LINK_MODE_GLUE_H

#include "game/race/session_rules.h"

/* Control Central about to open: a guest waits a moment for its host's rules, so the screen opens in the host's mode (the notice comes with the lobby's first turn). */
void link_mode_entering(void);
/* A turn of the lobby (Control Central): a guest's mode follows the host's, with the notice. */
void link_mode_lobby(void);
/* A race starting for a guest whose host sends no lobby message: the race's rules name the mode. */
void link_mode_race_starts(const SessionRules *rules);
/* The game is left: the own mode back (its notice waits for link_mode_tell). */
void link_mode_left(void);
/* The lost game's banner has been shown: the own mode back and its notice, unless the guest is still in the game. */
void link_mode_banner_lost(void);
/* Show the notice waiting, if any. */
void link_mode_tell(void);

#endif
