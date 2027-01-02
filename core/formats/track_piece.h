/* port (dep59 step 5, T3): the rules of a track piece, a mod of type=track (notes/dep59-step5-tracks-design.md), one for the game and the studio.
 * An A-to-B track (kind=stage) or a circuit (kind=circuit: one stage whose TRI is a ring). A piece's files are named by its stem and a stage's number, as the CD's are (CY1, CY2, CY3):
 * stem TURINI with segments=2 has TURINI1 and TURINI2, each with SIMDATA/MISC/<R>.TRI, SIMDATA/MISC/<R>INFO and the day art
 * SIMDATA/ETRACKFM/<R>_001.FAM and SIMDATA/GTRACKFM/<R>_001.FAM (the language's folder: track_load.c). The dawn/dusk (_T01), mirror (_M01) and
 * rally (_R01) art of SIMDATA/NTRACKFM/ is optional. */
#ifndef TNFS_TRACK_PIECE_H
#define TNFS_TRACK_PIECE_H

#include "formats/exchange.h"
#include "formats/mod_ini.h"
#include "formats/validate.h"

#include <stdint.h>

enum {
    TRACK_PIECE_STEM_MAX = 7,       /* a root is the stem and a digit, 8 at most: DOS names, as the CD's */
    TRACK_PIECE_SEGMENTS_MAX = 3,   /* the CD's tracks have 3 stages */
    TRACK_PIECE_FILES = 4,          /* the TRI, its INFO and its two day FAMs, for each stage */
    TRACK_PIECE_RALLY_STAGE = 2,    /* a circuit's rally road (studio P7: Rusty Springs' TR5) goes as the files of this stage */
    TRACK_PIECE_PATH = 64
};

typedef enum { TRACK_KIND_STAGE = 0, TRACK_KIND_CIRCUIT = 1 } TrackKind;
typedef enum { TRACK_ROAD_ASPHALT = 0, TRACK_ROAD_DIRT = 1 } TrackRoad;
typedef enum {
    TRACK_EDGE_GRASS = 0, TRACK_EDGE_GRAVEL, TRACK_EDGE_SAND, TRACK_EDGE_SNOW, TRACK_EDGE_DIRT, TRACK_EDGE_WATER
} TrackEdge;
/* traits_from=: the CD's track an added one races as (studio M6); City, Coastal, Alpine are the race's tracks 0..2 */
typedef enum { TRACK_BASE_NONE = 0, TRACK_BASE_CITY, TRACK_BASE_COASTAL, TRACK_BASE_ALPINE } TrackBase;
enum { TRACK_TIME_DAWN = 1, TRACK_TIME_DAY = 2, TRACK_TIME_DUSK = 4, TRACK_TIME_NIGHT = 8, TRACK_TIME_ALL = 15 };   /* times= as a set of bits */
/* weathers= as a set of bits, 1 << a WEATHER_* (weather.h) */
enum { TRACK_WEATHER_CLEAR = 1, TRACK_WEATHER_FOG = 2, TRACK_WEATHER_RAIN = 4, TRACK_WEATHER_STORM = 8, TRACK_WEATHER_ALL = 15 };

/* laps= of a circuit: the CD's two sets of lap counts, short 2, 6 and 12, long 4, 8 and 16 */
typedef enum { TRACK_LAPS_LONG = 0, TRACK_LAPS_SHORT } TrackLaps;

/* port (studio P2): the card's own traits keys, over what edge= and traits_from= give. 0 (TRACK_KEY_UNSET): not given. A yes/no key is
 * TRACK_KEY_NO or TRACK_KEY_YES; ground= is a TRACK_KEY_GROUND_*, in the order of the game's TrackGround plus 1 */
typedef struct {
    uint8_t traffic, police, ground, sound_gravel, sound_water, rally_dust;
    /* port (P12), 0 when not given: the point of the front row of a stage's grid, the points a stage's race stops short of its road's last, and where
     * the four split times before the finish fall, in percent of what is raced */
    uint16_t start, run_off;
    uint8_t splits[4];
} TrackPieceKeys;
/* port (P12): start= runs from the CD's front row (race_stage.h) and run_off= from TRACK_PIECE_RUN_OFF_MIN, both up to TRACK_PIECE_POINT_MAX */
enum { TRACK_PIECE_RUN_OFF_MIN = 60, TRACK_PIECE_POINT_MAX = 2000 };
enum { TRACK_KEY_UNSET = 0, TRACK_KEY_NO = 1, TRACK_KEY_YES = 2 };
enum { TRACK_KEY_GROUND_VERGE = 1, TRACK_KEY_GROUND_DIRT, TRACK_KEY_GROUND_SAND, TRACK_KEY_GROUND_GRASS };

/* what a good card says, in numbers: the defaults for a key not given are stage, 1 segment, asphalt, grass, day */
typedef struct {
    TrackKind kind;
    int segments;
    TrackRoad road;
    TrackEdge edge;
    int times;   /* TRACK_TIME_* */
    int weathers;   /* TRACK_WEATHER_*, all when not given */
    uint8_t times_given;   /* 1 when the card says times=: a race takes no other (without it the player's setting stands) */
    TrackBase traits_from;
    TrackLaps laps;   /* a circuit's; long for a stage */
    char looks_like[4];   /* looks_like=, upper case: "AL", "CL" or "CY" (a stage), "TR1".."TR7" (a circuit), "" when not given. Looks only: not in the print */
    char police_car[MOD_INI_POLICE_MAX + 1];   /* police_car=, checked: the added cars the police look like, "" none. Looks only: not in the print */
    TrackPieceKeys keys;
    uint8_t rally_road;   /* set by track_piece_check, not by the card: 1 when a circuit carries a rally road, stage 2's files */
} TrackPieceSpec;

/* 1 when `stem` may name a piece's files: 1..TRACK_PIECE_STEM_MAX of A-Z 0-9, and not beginning with AL, CL, CY or TR (the CD's roots:
 * race_sim_track_index still tells a root by its first two or three letters, so a piece that began like one would be taken for a factory track;
 * the race finds a piece's number by the whole stem, track_traits_race_set) */
int track_piece_stem_ok(const char *stem);

/* the card's keys into `out`; 1 when all are good. Findings go to `r` (PIECE.TYPE, PIECE.KIND, PIECE.SEGMENTS, PIECE.ROAD, PIECE.EDGE,
 * PIECE.TIMES, PIECE.LAPS, PIECE.LOOKS_LIKE, PIECE.STEM, PIECE.KEYS). A circuit has segments=1, laps=short or long (long when not given) and no traits_from. */
int track_piece_spec(const ModInfo *card, TrackPieceSpec *out, Report *r);

/* 1 when `list` is what police_car= takes: 1..MOD_INI_POLICE_CARS mod ids after commas */
int track_police_list_ok(const char *list);

/* the files of stage `stage` (1..3) of the piece `stem`, as paths below the piece's root */
void track_piece_paths(const char *stem, int stage, char paths[TRACK_PIECE_FILES][TRACK_PIECE_PATH]);
/* the light file of stage `stage`; optional, and its tunnel and snow lines are in the piece's print */
void track_piece_light_path(const char *stem, int stage, char path[TRACK_PIECE_PATH]);

/* 1 when `rel` (a cleaned path from the piece's root, any case) is one of the files a track piece of `stem` may carry besides its card: the
 * files of its stages 1..3, the optional art of NTRACKFM/<R>_T01|_M01|_R01.FAM, and the port's text files of track_light/ and track/ and
 * the PNGs of a folder of track_masks/ whose names begin with <R> (a root: the stem and 1..3) */
int track_piece_owns(const char *stem, const char *rel);

/* Everything the game asks of a track piece before it lets it race: the card (spec), each stage's files (PIECE.FILE_MISSING; found
 * whatever their case) and each one's own limits (validate_file). Findings go to `r`; 1 when none of them is fatal. `files` holds the
 * piece's files by their path below its root. `spec` may be NULL. */
int track_piece_check(const ModInfo *card, const FileSet *files, TrackPieceSpec *spec, Report *r);

/* the CRC-32 that decides how the piece races (a replay's check), never 0: the stages' TRI as on disk, in order (each followed by the lines of its light file that change the grip, if any), then kind, segments, road and
 * edge (one byte each), then traits_from or a circuit's laps=short when given, then a (tag, value) pair for each traits key given, then start, run_off and splits the same way. 0 when a stage's TRI is not in `files`. */
uint32_t track_piece_fingerprint(const TrackPieceSpec *spec, const char *stem, const FileSet *files);
/* the bytes track_piece_fingerprint is made of, in order, each stage's TRI then the spec bytes, handed to `feed` one run at a time (a
 * print of another kind, the SHA-256 one, is made of the same stream); 0 when a stage's TRI is not in `files` (then `feed` got some of it) */
typedef void TrackPieceFeed(void *ctx, const void *data, size_t size);
int track_piece_stream(const TrackPieceSpec *spec, const char *stem, const FileSet *files, TrackPieceFeed *feed, void *ctx);

#endif
