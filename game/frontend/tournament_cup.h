/* port: a tournament of the port's own raced as the original's is: the original's race, standings and end work on the menus' game state,
 * so a copy of it is kept, the state takes the tournament's progress for the time of the race or the screen, and the copy goes back after.
 * The original's saved tournament is never changed. */
#ifndef TNFS_TOURNAMENT_CUP_H
#define TNFS_TOURNAMENT_CUP_H

#include "game/frontend/tournament.h"
#include "game/sys/tournament_progress.h"

/* `state` kept in `kept`, then given `p`'s points as its standings and `p`'s tracks as its races run */
void tournament_cup_enter(uint8_t state[GAME_STATE_SIZE], uint8_t kept[GAME_STATE_SIZE], const TournamentProgress *p);
/* `state` as it was */
void tournament_cup_leave(uint8_t state[GAME_STATE_SIZE], const uint8_t kept[GAME_STATE_SIZE]);

/* `t`'s progress a start again once every race is run: what entering a race of a finished tournament does */
void tournament_cup_next_round(TournamentProgress *p, const TournamentIni *t);

#endif
