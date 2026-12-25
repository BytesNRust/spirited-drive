/* port: the tournaments the Manager keeps, <player folder>/tournaments/<id>.ini (formats/tournament_ini.h). A save writes the file whole,
 * beside it as <id>.ini.new and then put in its place; one that changes the tracks raced starts its progress again
 * (game/sys/tournament_progress.h), as the points were for other races. The game's own (tournament_file.h) are never written. An id comes
 * from the name when the tournament is made and never changes after. Save and Delete return 1, or 0 with the reason in `why` (English, for
 * the player) and nothing changed. */
#ifndef TNFS_TOURNAMENT_STORE_H
#define TNFS_TOURNAMENT_STORE_H

#include "formats/tournament_ini.h"

#include <stddef.h>

/* the id a new tournament named `name` gets: lower case a-z 0-9, any other run of characters one '-', none at either end ("tournament"
 * when nothing is left or it is not an id); -2, -3 ... on it while there is one of it already */
void tournament_store_new_id(const char *name, char out[MOD_INI_ID_MAX + 1]);

/* `t` as tournaments/<id>.ini */
int tournament_store_save(const char *id, const TournamentIni *t, char *why, size_t why_cap);

/* tournaments/<id>.ini and its progress removed */
int tournament_store_delete(const char *id, char *why, size_t why_cap);

#endif
