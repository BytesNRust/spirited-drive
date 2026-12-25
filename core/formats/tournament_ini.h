/* port: a Restomod tournament, <player folder>/tournaments/<id>.ini. Lines `key=value` as an edition's (edition_ini.h): spaces round both
 * trimmed, CR LF or LF, blank lines and lines starting with '#'.
 *   name        what the card shows: 1..TOURNAMENT_NAME_MAX of printable ASCII, required
 *   cars        the ids of the cars that may enter, between commas; no line or an empty one: any car
 *   order       free (the default) or fixed: the races run in the file's order
 *   car_change  free (the default) or locked: the car of the first race is the car of them all
 *   conditions  fixed (the default): the time and weather of a race are the file's; free: the file's are where the player's choice starts
 *   race        one line per race, 1..TOURNAMENT_RACES_MAX of them, a track once: the track's id, then its conditions, spaces between:
 *               time=day|dawn|dusk|night, weather=clear|fog|rain|storm, laps=1..99, mirror, reverse, rally
 * A key the game does not know is left for a later version; a condition it does not know is refused, as the race would be run without it.
 * Which pieces exist and which conditions a track takes are the loader's to check. */
#ifndef TNFS_TOURNAMENT_INI_H
#define TNFS_TOURNAMENT_INI_H

#include "formats/mod_ini.h"

#include <stddef.h>
#include <stdint.h>

enum {
    TOURNAMENT_MAX_SIZE = 8192,
    TOURNAMENT_NAME_MAX = 24,
    TOURNAMENT_CARS_MAX = 64,
    TOURNAMENT_RACES_MAX = 16,
    TOURNAMENT_LAPS_MAX = 99
};

/* a race's time and weather, in the order of the file's words */
typedef enum { TOURNAMENT_DAY, TOURNAMENT_DAWN, TOURNAMENT_DUSK, TOURNAMENT_NIGHT } TournamentTime;
typedef enum { TOURNAMENT_CLEAR, TOURNAMENT_FOG, TOURNAMENT_RAIN, TOURNAMENT_STORM } TournamentWeather;

typedef struct {
    char track[MOD_INI_ID_MAX + 1];
    TournamentTime time;
    TournamentWeather weather;
    int laps;   /* 0: the original tournament's for the track */
    int mirror, reverse, rally;
} TournamentRace;

typedef struct {
    char name[TOURNAMENT_NAME_MAX + 1];
    int cars, races;
    int order_fixed, car_locked, conditions_free;
    char car[TOURNAMENT_CARS_MAX][MOD_INI_ID_MAX + 1];
    TournamentRace race[TOURNAMENT_RACES_MAX];
} TournamentIni;

/* `t` as a file's text into `out`, NUL ended, the defaults left out; its size, or 0 and "" when `cap` bytes do not hold it. What it writes
 * of a tournament tournament_ini_parse read, that reads back as it was */
int tournament_ini_format(const TournamentIni *t, char *out, size_t cap);

/* 1 and `out` filled when the file is good; 0, `out` cleared, with the reason in `why` (English, for the player) otherwise */
int tournament_ini_parse(const uint8_t *text, size_t size, TournamentIni *out, char *why, size_t why_cap);

#endif
