/* port: the tournaments a Restomod player can race: the game's own, then the player's, <player folder>/tournaments/<id>.ini
 * (formats/tournament_ini.h). The game's own ids are kept: a player's file of one of them is not read. */
#ifndef TNFS_TOURNAMENT_FILE_H
#define TNFS_TOURNAMENT_FILE_H

#include "formats/edition_ini.h"
#include "formats/tournament_ini.h"

#include <stddef.h>

/* 1 when `id` is one of the game's own */
int tournament_is_ours(const char *id);

/* the tournament `id` into `out`: 1; 0 with the reason in `why` (no such file, or tournament_ini_parse's) */
int tournament_load(const char *id, TournamentIni *out, char *why, size_t why_cap);

/* the game's own ids in their order, then the player's files (<id>.ini whose name is an id) in order, at most `cap`; how many */
int tournament_list(char ids[][MOD_INI_ID_MAX + 1], int cap);

/* 1 when `t` can be raced with the standard edition (`edition` NULL) or `edition`: each track is one of the CD's (in the edition) that takes
 * its conditions, and at least one of the CD's cars may enter; 0 with the reason in `why` */
int tournament_playable(const TournamentIni *t, const Edition *edition, char *why, size_t why_cap);

/* 1 when the CD's car `car` (its number in the menus) may enter `t` */
int tournament_car_eligible(const TournamentIni *t, int car);

/* the laps of the race `r`: the file's, else on a circuit the original tournament's (6 on the short ones, 8 on the rest); 0 on a stage */
int tournament_race_laps(const TournamentRace *r);

#endif
