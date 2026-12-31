/* port: a player's progress in a tournament, <player folder>/tournaments/progress/<id>.ini: the races run, each racer's points (racer 0 the
 * player), the car of the first race and the best final place ever. One file per tournament, apart from the original's saved game: nothing
 * here reads or writes it, and nothing is unlocked. */
#ifndef TNFS_TOURNAMENT_PROGRESS_H
#define TNFS_TOURNAMENT_PROGRESS_H

#include "formats/tournament_ini.h"

#include <stddef.h>
#include <stdint.h>

enum { TOURNAMENT_RACERS = 8, TOURNAMENT_PROGRESS_TEXT_MAX = 2048 };

typedef struct {
    int done;                                                /* races run since the start */
    char track[TOURNAMENT_RACES_MAX][MOD_INI_ID_MAX + 1];    /* their tracks */
    int points[TOURNAMENT_RACERS];
    int car;                                                 /* the CD's car of the first race, -1 before it */
    int best;                                                /* the best final place ever, 1..8; 0 never finished */
} TournamentProgress;

/* the progress saved for `id`; a start (no race run, car -1) when there is none or it is not good */
TournamentProgress tournament_progress_load(const char *id);
/* 1 when saved */
int tournament_progress_save(const char *id, const TournamentProgress *p);

/* the file's own words: `text` (not ended with a NUL, `size` bytes) into `p`, 0 and `p` a start when it is not good */
int tournament_progress_parse(const char *text, size_t size, TournamentProgress *p);
/* `p` as the file has it, into `text`; its length */
size_t tournament_progress_text(const TournamentProgress *p, char text[TOURNAMENT_PROGRESS_TEXT_MAX]);

/* 1 when the race on `track` has been run since the start */
int tournament_progress_ran(const TournamentProgress *p, const char *track);
/* the number of the race to run when `t`'s order is fixed; -1 when any that is left may be chosen */
int tournament_progress_next(const TournamentProgress *p, const TournamentIni *t);
/* the player's place in the standings, 1..8: one more than the racers with more points */
int tournament_progress_place(const TournamentProgress *p);
/* the race on `track` run with the CD's car `car` and these points per racer (tournament_points' car points): 1 when it was the last one
 * (the races and points stay, and the best place is kept). A track run already, or not of `t`, changes nothing */
int tournament_progress_race(TournamentProgress *p, const TournamentIni *t, const char *track, int car,
                             const int16_t points[TOURNAMENT_RACERS]);
/* a start again, the best place kept */
void tournament_progress_restart(TournamentProgress *p);

#endif
