/* Test in race and Race photo (dep59 car editor E2): the game (the one Studio found) run on a scratch player folder with the project's masks in front of its own
 * (TNFS_CAR_MASKS, TNFS_DASH_MASKS), never on the player's own folder and never on the installed game. Kinds:
 *  - a drivable original car: the player drives it alone (--car N; a photo --racers 1, a window a time trial, --type 0; N is the model for a photo, the menu's number
 *    in a window: car_race_menu_pick);
 *  - a traffic car or the police car: a race with traffic (--type 1, on a stage track: the circuits have none) and the camera following the slot the car has in it.
 *    The traffic's models are drawn by the race's seed, so Studio tries seeds (TNFS_DRIVE_SEED) until the car is in the draw; the game's own log says which car is in
 *    which slot ("race car: slot N is STEM").
 * Day or Night (Night is light_time=night and light_effects=1). The command line and the environment are built by pure functions; the job runs them in the
 * background and keeps the log and the photo. POSIX only, no window. */
#ifndef TNFS_TRACK_EDITOR_CAR_RACE_H
#define TNFS_TRACK_EDITOR_CAR_RACE_H

#include "car_export.h"
#include "car_project.h"
#include "install_job.h"
#include "formats/mod_ini.h"
#include "proc_run.h"

#include <stddef.h>
#include <stdint.h>

enum {
    RACE_ARGS = 24, RACE_ENVS = 1024,   /* words of a command line, and of an environment (a shell's has a hundred or so) */
    RACE_WORD_MAX = 8192,   /* a word Studio makes; the person's own environment words are passed whole (car_race_add_inherited) */
    RACE_TICKS_DRIVEN = 200,  /* the photo is the frame after this many ticks: a car you drive (the car card's node) */
    RACE_TICKS_TRAFFIC = 800, /* a traffic car, after the start has put it on the road (found by looking at frames of the follow camera on slots 3 and 4: not on screen before 650) */
    RACE_TICKS_POLICE = 250,  /* the police car, put behind the player chasing (RACE_POLICE_NEAR nodes), so the camera on it has it at any tick */
    RACE_POLICE_NEAR = 15,
    RACE_SEEDS = 24,          /* the seeds tried to find a traffic car in the draw (and on the road at the frame) */
    RACE_PARKED_DRAWS = 4,    /* draws tried where the traffic car stayed parked before the photo gives up (each such run is up to 4800 ticks long) */
    RACE_FOLLOW_SETTLE = 64,  /* a traffic car's photo waits until the car has been on the road this many ticks (TNFS_FOLLOW_SETTLE: it is parked off the road before) */
    RACE_SEED_FIRST = 0x2b68, /* the game's own fixed seed is 0x2b67; the seeds above it draw other models, the small ones draw one model for every slot */
    RACE_SLOTS = 9,
    RACE_LOG_MAX = 131072,
    RACE_PIECE_POLLS = 10,    /* a test drive reads the game's log every this many polls (the frames of the editor) until the piece's line is in it */
    RACE_PHOTO_W = 640, RACE_PHOTO_H = 480, RACE_PHOTO_W_16X9 = 854, RACE_PHOTO_W_21X9 = 1120,
    RACE_TRAFFIC_PLAYER_MODEL = 0  /* the car the player drives in a race with a traffic or police car to test: the Supra (model 0) */
};

/* The game's --car is two numbers: a photo (--node, --screenshot) takes the car's model 0..7 (or the Warrior's 11, the same in both), a race in a window is Control Central's and takes the menu's number,
 * which 00426620 turns into the model (the menu's 0 is the RX-7, model 7). The menu's number of a model; -1 for one that is not 0..7 or the Warrior's. */
int car_race_menu_pick(int model);
/* the label of the car the player drives when `car` is tested: the car itself when it is drivable, else RACE_TRAFFIC_PLAYER_MODEL's; NULL for no car */
const char *car_race_player_label(const ExportCar *car);
/* what Test in race (the window) of `car` on `track` (a stem of the list) is, in a sentence or three: the car the player drives and, for a traffic or police car,
 * where that car is (the window's traffic is the game's own draw, so not every race has a given traffic car). "" for no car or no such track. */
void car_race_note(const ExportCar *car, const char *track, char *out, size_t cap);

typedef struct { const char *stem, *label; int stage; } RaceTrack;
/* the tracks of the picker: the stages (City, Coastal, Alpine: traffic runs there) first, then the circuits */
int car_race_track_count(void);
const RaceTrack *car_race_track(int index);
/* the index of the track with this stem (any case), -1 for none */
int car_race_track_find(const char *stem);
/* the name the Track picker shows for this stem ("Rusty Springs" for TR1); an unknown stem is returned as it is, NULL gives "" */
const char *car_race_track_label(const char *stem);
/* the ticks of a car's photo */
int car_race_photo_ticks(const ExportCar *car);

/* The tracks installed in the player's folder, for the Drive tab's Track picker (2026-11-21, item 6): each <player>/mods/<id>/mod.ini of type=track. A test drive on
 * one runs the game with --mods of that folder and --drive <id> (car_race_start_race_mod). Read as the game reads a mod's card (formats/mod_ini.h); a folder with no
 * readable card, of another type, or whose card says another id than its folder's name is left out. */
enum { RACE_MOD_TRACKS = 32 };
typedef struct {
    char id[MOD_INI_ID_MAX + 1];
    char label[MOD_INI_NAME_MAX + 1];   /* the track's name for the picker */
    char dir[EXPORT_PATH];              /* <player>/mods/<id> */
} RaceModTrack;
/* the installed tracks of `user`'s mods folder by name, at most `cap`; their number (0 for none or no folder) */
int race_mods_scan(const char *user, RaceModTrack *out, int cap);
/* the same for the installed mods of `type` (MOD_TYPE_*) */
int race_mods_scan_type(const char *user, int type, RaceModTrack *out, int cap);
/* 1 when the installed mod's folder has a card of a circuit */
int race_mod_is_circuit(const char *dir);
enum { RACE_CIRCUIT_LAPS = 2 };   /* a Test drive of a circuit: the lap line is crossed once and the finish once */

/* the track a car starts on: Rusty Springs for a drivable car (the night reference of the design), Coastal 1 for traffic (circuits have none) */
int car_race_default_track(const ExportCar *car);

typedef struct {
    const char *game;        /* the game's program */
    const char *cd;          /* the game's files (--data) */
    const char *project;     /* the project's folder: car_masks/ (and dash_masks/) are in it */
    const char *user;        /* the scratch player folder */
    const ExportCar *car;
    const char *track;       /* a stem of the table above */
    int night;
    int cockpit;             /* a photo from the dash (view kind 0) instead of the follow view; only for a car you drive: the others have no cockpit */
    int gauge_set, gauge_light;   /* gauge_set: TNFS_GAUGE_LIGHT=gauge_light (0..5; 0 is the exe's white, 5 the car's own dash_color.png) is given; else the profile's (Restomod's 5) */
    int weather;             /* RaceLook's: > 0 gives TNFS_WEATHER, and rain or storm TNFS_WIPERS=1 */
    int slot;                /* the slot the camera follows (TNFS_FOLLOW_CAR); 0 for the player's */
    uint32_t seed;           /* TNFS_DRIVE_SEED; 0 for the game's own */
    int photo_ticks;         /* > 0: headless, the frame after that many ticks in `shot`; 0: a race in a window */
    const char *shot;
    const char *track_mods;  /* an installed track's folder (<player>/mods/<id>): `track` is its id, the game gets --mods of it, and it is no stage (no traffic); NULL or "" for a track of the table */
    int tweaked;             /* the car's tweak is installed in the player folder (car_race_start_race_tweak): its masks come with it, so the run is given no TNFS_CAR_MASKS / TNFS_DASH_MASKS */
    const char *piece;       /* a track piece's id: Test drive of the track editor, a time trial on it (`project` unused; `track` unused too); NULL for a car's race */
    const char *car_piece;   /* a car piece's id: Test drive with the workspace's own car (--car <id>; `car` unused). With no `piece` the track is `track`, a stem of the game's list */
    int laps;                /* a drive's TNFS_LAPS; 0 for the game's own choice (a stage, a track of the list) */
    int race;                /* a piece's drive: the game's race type, 0 a time trial (Drive from here is always one), 1 head to head, 2 a single race */
    int from_stage;          /* a piece's drive: > 0 starts it on that stage (TNFS_DRIVE_STAGE, 1 is the first) at node from_node of its built road (TNFS_START_NODE) */
    unsigned from_node;
    int stage_photo;            /* the photo of a track at a chosen node, built like a drive (DrivePieces.photo): the game's car, no project and no masks */
    int dash_start, screen;   /* RaceLook's, for a window run */
} RaceSetup;

typedef struct {
    char *argv[RACE_ARGS + 1];   /* malloc'd words, NULL terminated */
    char *envp[RACE_ENVS + 1];
    int argc, envc;
} RaceCommand;

/* The command line and environment of a run in `out` (its words are malloc'd: car_race_command_free; a struct that is built again is freed first). `base` is the environment it starts from (NULL terminated;
 * NULL for none): its TNFS_* are dropped (so a variable of the person's cannot change the test) and, for a photo, its SDL_* too. 1, or 0 with `why`: the car is a
 * traffic or police car and the track has no traffic, a path is missing. */
int car_race_command(const RaceSetup *s, char *const *base, RaceCommand *out, char *why, size_t why_cap);
/* a copy of `word`, one of the person's environment, appended to `list` (`*count` of `cap`) with no limit of length: the system holds it already (a nix shell's
 * NIX_CFLAGS_COMPILE is 13 KB). 0 when the list is full or there is no memory */
int car_race_add_inherited(char **list, int *count, int cap, const char *word);

void car_race_command_free(RaceCommand *c);

/* How a run shows the car (T5, T6): Restomod whole by default, and four switches for the car's look and the render scale. The Race window's, for the session
 * only (never in the car's project). */
typedef struct {
    int reflections;      /* body_shine 4 (the envmap on the body), 0: off */
    int car_colours;      /* car_colours 1 (the screen palette's car slots fitted to the car's own colours), 0: off */
    int soft_shadow;      /* car_soft_shadow 1 (the soft shadow under the car), 0: the exe's hard one */
    int texture_filter;   /* texture_filter 1 (smoothed texels), 0: hard pixels */
    int scale;            /* render_scale: 2 (1280 x 960, Restomod's) or 1 (640 x 480) */
    int cockpit;          /* a photo from the dash (dep98): 0 the follow view; ignored for a traffic or police car, which have no cockpit */
    int gauge_set, gauge_light;   /* gauge_set 1: the dash's gauge light is given as gauge_light 0..5 (a cockpit photo's night dash); 0: the profile's own */
    int paint_model;      /* the car's race model 0..11 whose paint is chosen (with `paint` > 0) */
    int paint;            /* the game's car_paint digit: 0 the project's own colours (nothing written), 2 + k the catalogue's paint k (Preview's colour) */
    int format;           /* the screen's shape (Preview's dash photos): 0 the profile's own, 1 16:9, 2 21:9 */
    int weather;          /* 0 clear (the default), 1 fog, 2 rain, 3 storm: rain and storm turn the wipers on (the dash's blades, 2026-12-01) */
    int dash_start;       /* a window run that starts at the dash (view kind 0): the car page's shortcuts */
    int screen;           /* a window run's shape, TNFS_SCREEN: 0 the player's own, 1 4:3, 2 16:10, 3 16:9, 4 21:9 */
} RaceLook;
enum { RACE_WEATHERS = 4 };
/* the look's weather as the Studio shows it ("Clear", "Fog", "Rain", "Storm"); NULL out of range */
const char *car_race_weather_name(int weather);
RaceLook car_race_look_default(void);
/* what is off in `look`, for the summary: "Reflections, Texture filter off, 640x480"; "" when all is on at scale 2 */
void car_race_look_off(const RaceLook *look, char *out, size_t cap);
/* The look keys Studio writes with every switch on, "key=value\n" lines: the Restomod table's own values (tests/test_race_look_table.c checks them against the
 * game's table), so a run is Restomod whole even if the table changes under a key the file names. */
extern const char RACE_LOOK_ON[];

/* The game's car_paint digit for a colour of the car's card (Preview's): 2 + k when the catalogue's paint k of the car's model has exactly these channels, 0 (the project's own
 * colours) for NULL, a traffic car or a colour the catalogue does not have (the game can only paint with its own table). */
int car_race_paint_digit(const ExportCar *car, const uint8_t *rgb);

/* the scratch player folder's files: port.cfg (profile=restomod) and restomod.cfg (the look's keys as `look` has them, NULL for the default; no extra liveries unless `look` chooses a paint (then the game's colour
 * logic is on for the whole field: the rivals may be painted from the seed too), so the project's livery is the one shown; the time of day), into the existing folder `user`. Every other key is the Restomod table's. */
int car_race_user_files(const char *user, int night, const RaceLook *look, char *why, size_t why_cap);

/* The player's own folder (the one Studio was started with; "" or NULL when it is the game's default, which Studio does not know): where car_race_player_whole reads their settings. */
void car_race_set_player(const char *dir);
/* The player folder of this run: `user` (--user) when given, else `pref` (the game's own folder, SDL_GetPrefPath: ~/Library/Application Support/Spirited Drive/ on macOS; a normal start
 * without --user), a trailing slash dropped; "" when neither is there. 1 when `out` is a folder, 0 when it is "" (or does not fit). */
/* 1 unless the player's port.cfg / restomod.cfg (the folder given to car_race_set_player) say shine_soft=0 (Restomod's default is 1): the Studio's Preview then draws the soft shine edges as the game does */
int car_race_player_shine_soft(void);
/* the render_scale (1..3) the player's port.cfg / restomod.cfg say, Restomod's 2 when none: the Model window starts at it (the game's own setting; the window may change it for itself, never the files) */
int car_race_player_render_scale(void);
/* The light engine the player's port.cfg names (the hidden setting light_engine=), 0 with none. */
int car_race_player_light_engine(void);
int car_race_player_dir(const char *user, const char *pref, char *out, size_t cap);
/* Studio's own game settings: a folder of its own ("" or NULL: none), apart from the player's, that the test drives and the Live view start from and that keeps what the game saved in a drive. */
void car_race_set_studio(const char *dir);
/* The installed game's modes Studio's settings can be copied from */
enum { CAR_RACE_MODE_STOCK, CAR_RACE_MODE_RESTORED, CAR_RACE_MODE_RESTOMOD };
/* 1 when Studio has game settings of its own; else a drive starts from the installed game's (car_race_set_player's folder) */
int car_race_studio_own(void);
/* Studio's own settings: the installed game's sound, controls and machine files, and the graphics and options of one of its modes (CAR_RACE_MODE_*) as Studio's, which drives as Restomod. 1, or 0
 * with `why` (no installed settings found). */
int car_race_studio_copy(int mode, char *why, size_t why_cap);
/* Studio's own settings dropped: a drive starts from the installed game's again. 1, or 0 with `why`. */
int car_race_studio_reset(char *why, size_t why_cap);
/* Studio's settings folder ("" when there is none) */
const char *car_race_studio_dir(void);
/* Studio's folder made to open a game in a window on it: profile=restomod and fullscreen=0, the rest as it is. 1, or 0 with `why`. */
int car_race_studio_window(char *why, size_t why_cap);
/* After car_race_user_files, for an INTERACTIVE run and the Live view (photos keep the fixed values: the pictures are compared): the kept settings into the scratch `user`: config.dat, controls.cfg
 * and the other modes' files as they are; in port.cfg and restomod.cfg the graphics keys (screen format, refresh, scaling, field of view, render scale, effects...) are the kept ones in place of
 * the fixed ones, what else the run sets wins, every other key comes along. 1, also with no folder or nothing kept yet; 0 with `why`. */
int car_race_studio_settings(const char *user, char *why, size_t why_cap);
/* After a drive: the settings files of the scratch `user` into Studio's folder (made if missing), only when the person changed something since car_race_studio_settings put them there
 * (what the game rewrites by itself is no change). 1, or 0 with `why`. */
int car_race_studio_keep(const char *user, char *why, size_t why_cap);
/* After car_race_user_files: the Track light drive takes the person's own game, not a picked part of it: their whole setup: config.dat (transmission, units, ...) and controls.cfg (the gamepad's and keyboard's map)
 * copied as they are, port.cfg and restomod.cfg with every key the scratch does not set. It logs the folder it used and what it took (stderr). Read only: the person's files are never written, and the scratch folder, which holds what the drive fixes, is removed after. 1, or 0 with `why`. */
int car_race_player_whole(const char *user, char *why, size_t why_cap);
/* After car_race_player_whole: the Track light drive's picture is the same whatever the person set: 16:9, the player's own render scale (car_race_player_render_scale: 2 when they set none), the window never full screen and every effect of
 * Restomod on (RACE_LOOK_ON's keys, lamp_halos, shine_soft, reflectors, headlight_beams, sun_shadow). The lines of those keys are taken out of <user>/port.cfg and restomod.cfg
 * (what the person's copy brought, or the file's own), and restomod.cfg ends with the forced ones; the rest of the person's options (the field of view...) stay. 1, or 0 with `why`. */
int car_race_force_max_look(const char *user, char *why, size_t why_cap);
/* After car_race_user_files: what a Track light picture forces, as the test drive does: the keys that change the light (lamp_halos, shine_soft, reflectors, headlight_beams, sun_shadow), so a profile with one off
 * changes no photo. Only those: the rest of the person's setup is not the photo's business. 1, or 0 with `why`. */
int car_race_force_light(const char *user, char *why, size_t why_cap);
/* The same for any `forced` lines (key=value each ending in a newline): their keys are taken out of both files and the lines end restomod.cfg. */
int car_race_force_lines(const char *user, const char *forced, char *why, size_t why_cap);

/* a scratch folder "<TMPDIR>/studio-race-XXXXXX" with a user/ folder in it: `temp` and `user` filled; 0 with `why` */
int car_race_temp(char *temp, size_t temp_cap, char *user, size_t user_cap, char *why, size_t why_cap);
/* removes a scratch folder car_race_temp made (only a folder whose last part starts "studio-race-"; links are not followed); 1 when it is gone */
int car_race_temp_remove(const char *temp);

/* every file of the folder `from` written under `to` as a file of its own; 0 when one cannot be */
int car_race_copy_folder(const char *from, const char *to);

/* the slot a car has in the game's log ("race car: slot N is STEM", the stem in any case): N, or -1 when the log does not have it */
int car_race_find_slot(const char *log, const char *stem);

/* how a line of the game's output should look */
typedef enum { RACE_LINE_PLAIN = 0, RACE_LINE_ERROR, RACE_LINE_MASK, RACE_LINE_NOTE } RaceLineKind;
/* ERROR: a line that says error, fatal, cannot, failed, no such, not found, bad or a crash (any case); MASK: "car mask:" (which file a texture took); NOTE: the game's
 * "cannot read .../<tex>_mask.png" for a car the project has no masks for (it reads the override first for every car, then its own data): expected, shown dim; else PLAIN */
RaceLineKind car_race_line_kind(const char *line, size_t len);

/* how many lines of `text` are RACE_LINE_NOTE: the panel shows them as one summary line */
int car_race_count_notes(const char *text, size_t len);

/* a binary PPM (P6, 640 x 480 or 1280 x 960 for render scale 2, 255) as RGBA (`w` x `h`): `rgba` malloc'd; 0 with `why` */
int car_race_read_ppm(const char *path, uint8_t **rgba, int *w, int *h, char *why, size_t why_cap);

typedef enum { RACE_JOB_IDLE = 0, RACE_JOB_PROBE, RACE_JOB_SHOOT, RACE_JOB_RACE, RACE_JOB_INSTALL } RaceJobState;

typedef struct {
    RaceJobState state;
    ProcRun run;
    RaceCommand command;
    RaceSetup setup;                 /* its strings are in `own` */
    char own[5][EXPORT_PATH];        /* game, cd, project, user, shot */
    char track[64];                  /* a stem of the table, or an installed track's id (mods) */
    char mods[EXPORT_PATH];          /* the installed track's folder, "" for a track of the table */
    char temp[EXPORT_PATH];
    char *log;                       /* what the finished runs wrote (and the job's own lines), RACE_LOG_MAX at most; the run's own is run.log */
    size_t log_len;
    RaceLook look;                   /* how the runs show the car */
    int probes;                      /* seeds tried */
    int parked;                      /* draws that had the car, but where it stayed parked off the road until the frame */
    int finished;                    /* the job ended (ok or not): `summary` says how */
    int ok;
    char summary[400];
    uint8_t *photo;                  /* RGBA, photo_w x photo_h; NULL for none */
    int photo_w, photo_h;
    int photo_serial;                /* changes when `photo` does */
    int photo_slot, photo_night;     /* what the photo shows */
    uint32_t photo_seed;
    char photo_track[8];
    char piece[64];                  /* Test drive: the piece's id ("" for a car's race) */
    int piece_track;                 /* what the game's log says of it while it runs: the track number it took, -1 refused, 0 not said yet */
    char piece_line[200];            /* that line of the game's log */
    int piece_polls;                 /* polls since the game's log was last read */
    InstallJob install;              /* Test drive: the game's installer, before the game runs (RACE_JOB_INSTALL) */
    int drive;                       /* a Test drive of pieces (car_race_start_drive, car_race_start_pieces): its end says what the game took */
    char car_piece[64];              /* Test drive with an own car: its id ("" for none) */
    int car_piece_n;                 /* the game's log on it: the car number it took, -1 refused, 0 not said yet */
    char car_piece_line[200];
    struct { char zip[EXPORT_PATH], id[64]; int car, tweak; } queue[2];   /* the pieces the installer puts in the scratch folder, one after the other: the track's first */
    int queue_n, queue_at;
    int keep;                        /* Studio's own game settings: 1 this run starts from them (a person drives it), 2 and its game ran, so what it saved is kept */
} RaceJob;

/* Starts Test in race (a race in the game's window) or Race photo (headless, then the picture in job->photo) of `car` from `project`. `game` and `cd` are the game's
 * program and files. 1 when the job started, 0 with `why` (the car cannot race there, no game, a scratch folder that cannot be made). Refused while a job runs. */
int car_race_start_race(RaceJob *job, const char *game, const char *cd, const char *project, const ExportCar *car, const char *track, int night, const RaceLook *look,
                        char *why, size_t why_cap);
/* Test drive on an installed track: the same race on the track `id` of the folder `mods_dir` (<player>/mods/<id>, found by race_mods_scan), which the game is given as --mods.
 * A traffic or police car is refused there: an installed track has no traffic in this window. */
int car_race_start_race_mod(RaceJob *job, const char *game, const char *cd, const char *project, const ExportCar *car, const char *id, const char *mods_dir, int night,
                            const RaceLook *look, char *why, size_t why_cap);
int car_race_start_photo(RaceJob *job, const char *game, const char *cd, const char *project, const ExportCar *car, const char *track, int night, const RaceLook *look,
                         char *why, size_t why_cap);
/* The photo of the game's own car with nothing of a project on it (no masks, no tweak): the other side of the A/B pair. */
int car_race_start_photo_original(RaceJob *job, const char *game, const char *cd, const ExportCar *car, const char *track, int night, const RaceLook *look,
                                  char *why, size_t why_cap);
/* Starts Test drive of a track piece (the track editor's Drive window): a scratch player folder with the Restomod look, `zip` installed into it by the game's installer
 * in the job (RACE_JOB_INSTALL: car_race_installing; the start does not wait for it), then the
 * game's window on the piece as a time trial with `car` (one the game's car menu has). While it runs the job reads the game's log for the piece's line
 * (piece_track). 1 when it started, 0 with `why` (no game, not a drivable car); an install that fails ends the job, its summary saying why. */
int car_race_piece_id_ok(const char *id);   /* a piece's id the test drive takes: a folder name of letters, digits, '-' and '_' */
int car_race_start_drive(RaceJob *job, const char *game, const char *cd, const char *zip, const char *piece, const ExportCar *car, const RaceLook *look,
                         char *why, size_t why_cap);
/* The pieces of one Test drive of the workspace's own work (Studio M3): an own track (zip and id) or one of the game's (stem of the list), an own car (zip and id) or one of the
 * game's (a drivable car of the menu). At least one is an own piece; each side takes one kind only. */
typedef struct {
    const char *track_zip, *track_id, *track_stem;
    const char *car_zip, *car_id;
    const ExportCar *car;
    int night;                  /* 1: at night (light_time=night, the lights on); 0: by day */
    int race;                   /* the game's race type: 0 a time trial, 1 head to head, 2 a single race */
    int from_stage;             /* > 0: Drive from here, the track piece's stage (1 is the first) and the node of its built road the car starts at */
    unsigned from_node;
    const char *track_dir, *car_dir;   /* in place of the zip: the folder of a mod installed in the player's folder; it is copied into the scratch folder, only read */
    int photo;                  /* one headless photo at from_node instead of a race in a window (a track's A/B with the original): the job ends with the picture; the car is one of the game's */
} DrivePieces;
/* Starts Test drive of those pieces: a scratch player folder with the Restomod look, the own pieces installed by the game's installer (the track's first), the edition Studio test
 * naming them, then the game on them in the chosen race (--drive, --car, --type). While it runs the job reads the game's log for the pieces' lines (piece_track, car_piece_n). 1 when it started,
 * 0 with `why`; an install that fails ends the job, its summary saying why. */
int car_race_start_pieces(RaceJob *job, const char *game, const char *cd, const DrivePieces *pieces, const RaceLook *look, char *why, size_t why_cap);

/* Test drive of one of the game's cars with its tweak: the tweak's `zip` (tweak_pack) is installed into the scratch player folder by the game's installer, the edition names it
 * (drive_session), and the game races `car` on `track` (a stem of the table) in the window as a time trial, in the day or at night. The tweak reaches the game as a player's would,
 * not through TNFS_CAR_MASKS. 1 when the installer started, 0 with `why`. */
int car_race_start_race_tweak(RaceJob *job, const char *game, const char *cd, const ExportCar *car, const char *track, int night, const RaceLook *look,
                              const char *zip, const char *tweak, char *why, size_t why_cap);
/* In-game photo of one of the game's cars you drive, with its tweak installed the same way (car_race_start_race_tweak): the photo of the game that took it, no TNFS_CAR_MASKS. */
int car_race_start_photo_tweak(RaceJob *job, const char *game, const char *cd, const ExportCar *car, const char *track, int night, const RaceLook *look,
                               const char *zip, const char *tweak, char *why, size_t why_cap);
/* the job is installing the piece (before the game runs) */
int car_race_installing(const RaceJob *job);
/* the car the game's car menu has at `pick` (0..7, its order; 11 the Warrior), NULL for a number with no car */
const ExportCar *car_race_menu_car(int pick);

/* every frame: takes the output, moves a photo job from the probes to the shot, ends the job; 1 while it runs */
int car_race_poll(RaceJob *job);
void car_race_stop(RaceJob *job);
int car_race_busy(const RaceJob *job);
void car_race_free(RaceJob *job);

/* the ExportCar a project is of (its stem for a car project, its masks folder for a masks project); NULL for a car that is not one of the game's */
const ExportCar *car_race_original_of(const CarProject *c);

#endif
