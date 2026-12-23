/* port: what Restomod's Control Central offers under Tournament: the entries of the tournament card (the original's three classes first,
 * then the other tournaments), and each entry's tracks and cars. An original entry is a view of the one original tournament: its saved
 * game, scoring and unlocks are the original's own. Tracks and cars are the menus' numbers. */
#ifndef TNFS_TOURNAMENT_PICK_H
#define TNFS_TOURNAMENT_PICK_H

#include "game/sys/tournament_file.h"
#include "game/sys/tournament_progress.h"

enum { TOURNAMENT_ENTRIES = 64, TOURNAMENT_ENTRY_TRACKS = TOURNAMENT_RACES_MAX };

typedef struct {
    int original;                  /* 1: a class of the original's */
    int cls;                       /* its class: 0 A, 1 B, 2 C */
    char id[MOD_INI_ID_MAX + 1];   /* another tournament's id (tournament_load's); "" for the original's */
} TournamentEntry;

/* the class of the original's tournament a track is raced in: 0 A, 1 B, 2 C; -1 for a track it has none of */
int tournament_pick_class(int track);

/* the entries with `edition` (NULL the standard game): the three classes when `original`, then every tournament that can be raced; how many,
 * at most `cap` */
int tournament_pick_entries(TournamentEntry *out, int cap, int original, const Edition *edition);

/* entry `at` of `n` one step `direction` (1 or -1), round */
int tournament_pick_step(int n, int at, int direction);

/* the tracks `e` offers into `out`, in order; how many. An original class: its tracks (Lost Vegas, `lost_vegas` 1, is class A's). Another
 * tournament (`t` and `p` its file and progress): the races left, the next one alone when the order is fixed; with none left, all of them */
int tournament_pick_tracks(const TournamentEntry *e, const TournamentIni *t, const TournamentProgress *p, int lost_vegas,
                           int out[TOURNAMENT_ENTRY_TRACKS]);

/* `track` when it is one of the `n`, else the first */
int tournament_pick_fit_track(const int *tracks, int n, int track);
/* the one `direction` from `track` among the `n`, round; the first when it is none of them */
int tournament_pick_track_step(const int *tracks, int n, int track, int direction);

/* the car `direction` (1 or -1) from `car` that `e` takes, round; `direction` 0: `car` when it takes it, else the first. A
 * tournament with the car locked and a race run offers that car alone */
int tournament_pick_car(const TournamentEntry *e, const TournamentIni *t, const TournamentProgress *p, const Edition *edition, int car,
                        int direction);

/* The tournament card's state: the entries, the one shown and, for a tournament of the port's, its file and the player's progress */
typedef struct TournamentCards TournamentCards;
/* what Control Central calls on the cards: through a table, so that the screen's code links without the tournaments' files */
typedef struct {
    void (*step)(TournamentCards *c, int direction);
    int (*cup)(const TournamentCards *c);
    const char *(*name)(const TournamentCards *c);
    int (*tracks)(const TournamentCards *c, int lost_vegas, int out[TOURNAMENT_ENTRY_TRACKS]);
    int (*fit_track)(const int *tracks, int n, int track);
    int (*track_step)(const int *tracks, int n, int track, int direction);
    int (*car)(const TournamentCards *c, const Edition *edition, int car, int direction);
    int (*ran)(const TournamentCards *c, int track);
    const char *(*id)(const TournamentCards *c);
} TournamentCardsOps;

struct TournamentCards {
    const TournamentCardsOps *ops;   /* set by tournament_cards_open */
    TournamentEntry entry[TOURNAMENT_ENTRIES];
    int n, at;
    TournamentIni ini;
    TournamentProgress progress;
};

/* the cards read again (a zeroed struct the first time): the entry shown before stays when it is still there, else the class of `track` */
void tournament_cards_open(TournamentCards *c, const Edition *edition, int track);
/* the entry one `direction` on */
void tournament_cards_step(TournamentCards *c, int direction);
/* 1 when the entry shown is a tournament of the port's, not a class of the original's */
int tournament_cards_cup(const TournamentCards *c);
/* the entry's name: "Class A", or the tournament's */
const char *tournament_cards_name(const TournamentCards *c);
int tournament_cards_tracks(const TournamentCards *c, int lost_vegas, int out[TOURNAMENT_ENTRY_TRACKS]);
/* the id of the tournament shown (its picture is named after it); "" for a class of the original's */
const char *tournament_cards_id(const TournamentCards *c);
/* as tournament_pick_car, for the entry shown */
int tournament_cards_car(const TournamentCards *c, const Edition *edition, int car, int direction);
/* 1 when a tournament of the port's has `track`'s race run and is not over */
int tournament_cards_ran(const TournamentCards *c, int track);
/* the race of the tournament shown on `track` with its conditions; NULL: none */
const TournamentRace *tournament_cards_race(const TournamentCards *c, int track);

#endif
