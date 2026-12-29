/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The Manager's Tournaments page without its drawing: the tournaments there are (the game's own first, then the player's), the one shown
 * and what the page's buttons do. Every change is saved at once (game/sys/tournament_store.h); one that the game could not race
 * (tournament_playable) is refused and nothing changes. The game's own are read only: Duplicate makes the player's copy. */
#ifndef TNFS_TOURNAMENTS_MODEL_H
#define TNFS_TOURNAMENTS_MODEL_H

#include "game/sys/mod_export.h"
#include "formats/tournament_ini.h"

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

enum { TOURNAMENTS_MAX = 64, TOURNAMENTS_WHY_MAX = 160, TOURNAMENTS_PATH_MAX = 1024 };
typedef enum { TOURNAMENTS_MIRROR, TOURNAMENTS_REVERSE, TOURNAMENTS_RALLY } TournamentsVariant;
typedef enum { TOURNAMENTS_ORDER, TOURNAMENTS_CAR_CHANGE, TOURNAMENTS_CONDITIONS } TournamentsRule;

typedef struct {
    char id[MOD_INI_ID_MAX + 1];
    char name[TOURNAMENT_NAME_MAX + MOD_INI_ID_MAX + 1];
    int ours;
} TournamentsEntry;

typedef struct {
    TournamentsEntry list[TOURNAMENTS_MAX];
    int count, selected;
    int revision;              /* grows each time the list is read or a tournament saved */
    TournamentIni tournament;  /* the one shown; no race when its file cannot be read */
    char why[TOURNAMENTS_WHY_MAX]; /* why the last action was refused; "" when it was not */
    char made[MOD_EXPORT_PATH]; /* the zip the last Make a mod wrote, under the player folder; "" when it did not */
    int pick_asked;                /* the page asked for the file dialog of a picture (main.c opens it) */
    char picture[TOURNAMENTS_PATH_MAX]; /* a picture picked or dropped on the page, for its crop; "" when none */
} TournamentsModel;

/* the tournaments of the player folder read (again); the one shown is kept when it is still there */
void tournaments_model_load(TournamentsModel *m);
void tournaments_model_select(TournamentsModel *m, int index);

/* 1 when the CD's car `car` may enter the one shown; the number of the race on the CD's track `track`, -1 when it is not raced */
int tournaments_model_car_on(const TournamentsModel *m, int car);
int tournaments_model_race_of(const TournamentsModel *m, int track);

/* each returns 1 when done, 0 with `why` set; the new or copied tournament is the one shown after */
int tournaments_model_new(TournamentsModel *m);
int tournaments_model_duplicate(TournamentsModel *m);
int tournaments_model_rename(TournamentsModel *m, const char *name);
int tournaments_model_delete(TournamentsModel *m);
/* port (BYTES-685): the player's tournament shown made into a mod (mod_export), its zip's path in `made` */
int tournaments_model_export(TournamentsModel *m, const char *id, const char *version, const char *author);
/* the CD's car `car` let in or left out; the CD's track `track` added as the last race or its race taken out */
int tournaments_model_car(TournamentsModel *m, int car);
int tournaments_model_track(TournamentsModel *m, int track);
/* race `race` moved up (`step` -1) or down (1); its time, weather or laps a step on or back; a variant switched */
int tournaments_model_move(TournamentsModel *m, int race, int step);
int tournaments_model_time(TournamentsModel *m, int race, int step);
int tournaments_model_weather(TournamentsModel *m, int race, int step);
int tournaments_model_laps(TournamentsModel *m, int race, int step);
int tournaments_model_variant(TournamentsModel *m, int race, TournamentsVariant variant);
int tournaments_model_rule(TournamentsModel *m, TournamentsRule rule);

/* the card's picture of the shown one, a PNG to release with free(): the player's, or for one of ours its shipped one; NULL when it has
 * none (the game shows its name on a dark card) */
uint8_t *tournaments_model_picture(const TournamentsModel *m, size_t *size);
/* 1 when the shown one is the player's and has a picture of its own */
int tournaments_model_has_picture(const TournamentsModel *m);
/* `rgba` (CARD_ART_W x CARD_ART_H, formats/card_art.h) as its picture; its picture removed */
int tournaments_model_set_picture(TournamentsModel *m, const uint8_t *rgba);
int tournaments_model_default_picture(TournamentsModel *m);

#ifdef __cplusplus
}
#endif

#endif
