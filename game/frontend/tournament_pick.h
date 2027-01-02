/* port: what Restomod's Control Central offers under Tournament: the entries of the tournament card (the original's three classes first,
 * then the other tournaments), and each entry's tracks and cars. An original entry is a view of the one original tournament: its saved
 * game, scoring and unlocks are the original's own. Tracks and cars are the menus' numbers. */
#ifndef TNFS_TOURNAMENT_PICK_H
#define TNFS_TOURNAMENT_PICK_H

#include "game/sys/tournament_file.h"
#include "game/sys/tournament_progress.h"

enum { TOURNAMENT_MARK_MAX = 24 };   /* a word of the card's foot */
enum { TOURNAMENT_ENTRIES = 64, TOURNAMENT_ENTRY_TRACKS = TOURNAMENT_RACES_MAX };

typedef struct {
    int original;                  /* 1: a class of the original's */
    int cls;                       /* its class: 0 A, 1 B, 2 C */
    char id[MOD_INI_ID_MAX + 1];   /* another tournament's id (tournament_load's); "" for the original's */
} TournamentEntry;

/* the class of the original's tournament a track is raced in: 0 A, 1 B, 2 C; -1 for a track it has none of */
int tournament_pick_class(int track);

/* the entries with `edition` (NULL the standard game): the three classes when `original`, then every tournament that can be raced; how many,
 * at most `cap`. An edition that names its tournaments (formats/edition_ini.h) has those alone: a class only in a stock edition
 * (edition_rules.h), another when it can be raced, whether the edition is stock or not */
int tournament_pick_entries(TournamentEntry *out, int cap, int original, const Edition *edition);

/* why `edition` (NULL the standard game) offers no tournament, for the player; NULL when it does */
const char *tournament_pick_closed_why(const Edition *edition);

/* why `edition` cannot load a saved game of the original's tournament; NULL when it can */
const char *tournament_pick_load_why(const Edition *edition);

/* entry `at` of `n` one step `direction` (1 or -1), round */
int tournament_pick_step(int n, int at, int direction);

/* the tracks `e` offers into `out`, in order; how many. An original class: its tracks (Lost Vegas, `lost_vegas` 1, is class A's). Another
 * tournament (`t` and `p` its file and progress): every race, or when the order is fixed those run and the next one */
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
    int (*car)(TournamentCards *c, const Edition *edition, int car, int direction);
    int (*ran)(const TournamentCards *c, int track);
    const char *(*id)(const TournamentCards *c);
    int (*own_car)(TournamentCards *c);   /* the player's car a series held aside, given back once; -1: none */
    /* the original's tournament on the card takes the class of `track` (BYTES-1290): 0 when the card offers none for it */
    int (*follow)(TournamentCards *c, int track);
} TournamentCardsOps;

/* what the card offers (BYTES-728): every entry, the original's classes alone ('96 Tournament) or the port's tournaments alone ('26 Series) */
enum { TOURNAMENT_CARDS_ALL, TOURNAMENT_CARDS_CLASSES, TOURNAMENT_CARDS_CUPS };

struct TournamentCards {
    const TournamentCardsOps *ops;   /* set by tournament_cards_open */
    int kind;                        /* TOURNAMENT_CARDS_*, set before tournament_cards_open */
    int own;                         /* the player's car + 1 while a series holds another; 0: none */
    int refit;                       /* 1: the kind changed with Control Central up: the card's track and car are to be fitted again */
    TournamentEntry entry[TOURNAMENT_ENTRIES];
    int n, at;
    TournamentIni ini;
    TournamentProgress progress;
    struct {
        char id[MOD_INI_ID_MAX + 1];
        int set, track, time, weather;
    } chosen;   /* tournament_cards_choose's, for one race of one tournament; kept while the game runs */
    char entered[MOD_INI_ID_MAX + 1];   /* the tournament whose race was last entered since the game started: it asks nothing more */
};

/* the cards read again (a zeroed struct the first time): the entry shown before stays when it is still there, else the class of `track` */
void tournament_cards_open(TournamentCards *c, const Edition *edition, int track);
/* a question with two answers, `start` (0 left, 1 right) the one lit first: 0 the left one, 1 the right one, -1 left alone (Escape) */
typedef int (*TournamentCardsAsk)(void *ctx, const char *title, const char *left, const char *right, int start);
/* RACE on the card: 1 the race goes on, 0 the player stays on the card. A tournament of the port's in progress asks, once until another
 * tournament's race is entered, whether to continue or to start again; one that is over asks before it starts again. Started again, it is saved (its best place kept) */
int tournament_cards_enter(TournamentCards *c, TournamentCardsAsk ask, void *ctx);
/* the card's foot: "Best: 1st", the best final place ever, and "Race 3 of 5" for one in progress; "" where there is nothing to say */
void tournament_cards_marks(const TournamentCards *c, char best[TOURNAMENT_MARK_MAX], char race[TOURNAMENT_MARK_MAX]);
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
int tournament_cards_own_car(TournamentCards *c);
int tournament_cards_car(TournamentCards *c, const Edition *edition, int car, int direction);
/* 1 when a tournament of the port's has `track`'s race run and is not over */
int tournament_cards_ran(const TournamentCards *c, int track);
/* the race `track` is in it: the one it was run as, else the next (the last once it is over); 0: no race */
int tournament_cards_number(const TournamentCards *c, int track);
/* the race of the tournament shown on `track` with its conditions; NULL: none */
const TournamentRace *tournament_cards_race(const TournamentCards *c, int track);
/* the time and weather (TOURNAMENT_*) that race is run in: the file's, or in a tournament with free conditions the player's choice for it; 0: no race */
int tournament_cards_conditions(const TournamentCards *c, int track, int *time, int *weather);
/* the player's choice for the race on `track`; nothing in a tournament with fixed conditions. Forgotten once a choice is made for another race */
void tournament_cards_choose(TournamentCards *c, int track, int time, int weather);
/* 1 when a race of the tournament shown (one of the port's) is not clear by day */
int tournament_cards_needs_light(const TournamentCards *c);

/* The '26 Series stop: a second stop on Tournament's own race type, 3, told apart by `series` (0 '96, 1 '26). Race type arrow, `right` 1 or
 * 0 left, before the exe's step: 1 when the switch alone took it (the type stays 3); else 0, and the exe's step follows */
int tournament_series_step(int *series, int race_type, int right);
/* after that step, from `was` to `now`: coming leftwards onto Tournament lands on '26 first */
void tournament_series_landed(int *series, int was, int now, int right);

#endif
