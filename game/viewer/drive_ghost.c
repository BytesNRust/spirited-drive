#include "viewer/drive_ghost.h"
#include "formats/car_paint.h"
#include "game/race/car_registry.h"
#include "game/race/car_render.h"
#include "game/race/ghost.h"
#include "game/race/row_cars.h"
#include "game/platform/platform.h"
#include "game/sys/port_log.h"
#include "game/sys/port_profile.h"
#include "core/formats/crc32.h"
#include "viewer/drive_interp.h"
#include "viewer/track_viewer_cars.h"
#include "tnfs_version.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum {
    START_TICK = 300,               /* the green light (LAP_TIME_OFFSET) */
    CARS_SEARCHED = 256,
    WRAP_STEP = 64 << 16            /* farther than this in two ticks is a new lap, not a move */
};

static struct {
    int on, record;
    GhostRun run;
    GhostFile file;                 /* what the file said; its lap is the run's */
    char name[96];
    Car car;                        /* the ghost: a copy of the player's in its own slot */
    int loaded;
    int32_t tick;                   /* the last step's */
    int shown;                      /* `now` holds a place to draw */
    int hidden;                     /* port.cfg's ghost is 0 */
    int mirrored;                   /* the mirror has shown it this race */
    int64_t farthest;               /* -1: not shown this lap */
    GhostSample prev, now;
} ghost;

static void file_name(const DriveGhostStart *s)
{
    size_t n = 0;
    for (; s->track[n] != '\0' && n < 63; n++) ghost.name[n] = (char)toupper((unsigned char)s->track[n]);
    snprintf(ghost.name + n, sizeof ghost.name - n, "%s%s%s%s.GHO", s->mirrored ? "-M" : "", s->rally ? "-R" : "",
             s->reversed ? "-B" : "", s->lunar ? "-L" : "");
}

/* the track's own file's sum, 0 with none */
static uint32_t track_sum(const DriveGhostStart *s)
{
    static const char *const suffixes[] = { ".TRI", ".tri", NULL };
    size_t size = 0;
    uint8_t *file = track_viewer_read_any(s->data_root, "MISC", s->track, suffixes, &size);
    const uint32_t sum = file != NULL ? crc32_update(0, file, size) : 0;
    platform_free_file(file);
    return sum;
}

static int car_of_stem(const char *stem)
{
    for (int i = 0; i < CARS_SEARCHED; i++) {
        char have[16];
        car_stem(i, have);
        if (have[0] != '\0' && strcmp(have, stem) == 0) return i;
    }
    return -1;
}

/* the ghost's car in GHOST_SLOT: the file's when it is installed, else the player's */
static int load_car(RaceState *race)
{
    const Car *player = race->cars[0];
    if (player == NULL) return 0;
    const int32_t set = race->models[0] - player->model;    /* the file set the player's was loaded from */
    int model = ghost.file.lap.count != 0 || ghost.run.best.count != 0 ? car_of_stem(ghost.file.car) : -1;
    const int theirs = model >= 0;
    if (!theirs) model = player->model;
    ghost.car = *player;
    ghost.car.index = GHOST_SLOT;
    race->models[GHOST_SLOT] = set + model;
    CarLook look = { "", "" };
    snprintf(look.skin, sizeof look.skin, "%.*s", (int)sizeof look.skin - 1, ghost.file.look_skin);
    snprintf(look.paint, sizeof look.paint, "%.*s", (int)sizeof look.paint - 1, ghost.file.look_paint);
    ghost_colours(GHOST_SLOT, car_paint_race_car(race->models[GHOST_SLOT]), theirs ? ghost.file.paint : GHOST_PAINT_NONE, &look);
    drive_load(NULL, &ghost.car, race);
    ghost.car.model = model;
    return drive_cars.loaded[GHOST_SLOT];
}

void drive_ghost_start(const DriveGhostStart *s)
{
    drive_ghost_free();
    RaceState *race = &drive_sim.race;
    if (race->race_type != 0 || race->replay != 0 || drive_link_on || port_settings_profile() != PROFILE_RESTOMOD) return;
    const uint32_t sum = track_sum(s);
    if (sum == 0) return;
    ghost.on = 1;
    ghost.farthest = -1;
    ghost.hidden = !port_settings_load().ghost;
    ghost.record = !s->no_record;
    file_name(s);
    size_t size = 0;
    uint8_t *bytes = platform_read_user_file(ghost.name, &size);
    if (bytes != NULL && !ghost_file_read(bytes, size, sum, &ghost.file))
        port_log("ghost: %s is not this track's or is damaged\n", ghost.name);
    platform_free_file(bytes);
    ghost.file.track_sum = sum;
    GhostLap best = ghost.file.lap;
    ghost.file.lap = (GhostLap){ 0 };
    ghost_run_begin(&ghost.run, &best, START_TICK);
    ghost.loaded = load_car(race);
    port_log("ghost: %s%s, best %u ticks (%s), car %s\n", ghost.name, ghost.hidden ? " (hidden)" : "", ghost.run.best.time,
             ghost.run.best.count != 0 ? ghost.file.car : "none", ghost.loaded ? "loaded" : "not loaded");
    ghost_run_rival(&ghost.run, race->splits.rival_ticks, RACE_SPLITS);
    if (ghost.run.best.count != 0) race->splits.rival_passed = RACE_SPLITS;
}

void drive_ghost_palette(int building)
{
    static int32_t cars_before;
    RaceState *race = &drive_sim.race;
    if (!ghost.loaded) return;
    if (building) {
        cars_before = race->car_count;
        race->cars[GHOST_SLOT] = &ghost.car;
        race->car_count = GHOST_SLOT + 1;
    } else {
        race->cars[GHOST_SLOT] = NULL;
        race->car_count = cars_before;
    }
}

static GhostSample sample_of(const Car *car)
{
    GhostSample s = { .x = car->x, .y = car->y, .z = car->z, .steer = car->steer, .brake = car->brake != 0 };
    car_race_matrix(car, s.matrix);
    s.node = car_row(car, car->node, drive_sim.race.segments * 4);
    return s;
}

/* a circuit shows the ghost from its second lap (from the start with one lap); an open stage from the start */
static int lap_shown(const RaceState *race, int32_t laps_done)
{
    return race->laps <= 1 || laps_done >= 1;
}

void drive_ghost_step(void)
{
    if (!ghost.on) return;
    RaceState *race = &drive_sim.race;
    const Car *car = race->cars[0];
    if (race->phase != 1 || race->replay != 0 || car == NULL || race->tick < START_TICK) return;
    if (race->tick < ghost.tick) {          /* the race was restarted */
        ghost.run.now.count = 0, ghost.run.laps_done = 0, ghost.run.start = START_TICK, ghost.run.dropped = 0;
        ghost.shown = 0;
    }
    ghost.tick = race->tick;
    const int finished = race->players[race->player].finish != 0;
    const int circuit = race->laps > 1 || car->lap > 1;
    const int32_t laps_done = circuit ? car->lap - 1 : finished;
    const GhostSample mine = sample_of(car);
    const uint32_t improved = ghost.run.improved;
    /* a finished car drives itself: its lap's end is the last thing recorded */
    if (!finished || ghost.run.laps_done < laps_done) {
        if (ghost_run_step(&ghost.run, &mine, race->tick, laps_done, race->splits.passed_ticks, race->splits.passed)) {
            port_log_detail("mark:ghost_lap=%d\n", (int)laps_done);   /* port (test harness): a script waits for a lap done */
            if (ghost.farthest >= 0) port_log_detail("ghost: lap %d, at most %lld from the car (16.16)\n", (int)laps_done, (long long)ghost.farthest);
            ghost.farthest = -1;
            if (ghost.run.improved != improved) {
                char stem[16];
                car_stem(car->model, stem);
                snprintf(ghost.file.car, sizeof ghost.file.car, "%s", stem);
                CarLook look;
                ghost.file.paint = (uint8_t)slot_worn(0, &look);
                snprintf(ghost.file.look_skin, sizeof ghost.file.look_skin, "%s", look.skin);
                snprintf(ghost.file.look_paint, sizeof ghost.file.look_paint, "%s", look.paint);
            }
            if (ghost_run_rival(&ghost.run, race->splits.rival_ticks, RACE_SPLITS)) race->splits.rival_passed = RACE_SPLITS;
        }
    }
    const GhostSample *there = ghost.loaded && lap_shown(race, ghost.run.laps_done) ? ghost_run_at(&ghost.run, race->tick, circuit) : NULL;
    if (there == NULL) {
        ghost.shown = 0;
        return;
    }
    ghost.prev = ghost.shown ? ghost.now : *there;
    ghost.now = *there;
    ghost.shown = 1;
    drive_ghost_pose(DRIVE_INTERP_ONE);
    const int64_t dx = (int64_t)car->x - there->x, dz = (int64_t)car->z - there->z;    /* how far the car is from the ghost, at worst, this lap */
    const int64_t off = llabs(dx) > llabs(dz) ? llabs(dx) : llabs(dz);
    if (off > ghost.farthest) ghost.farthest = off;
}

static int32_t between(int32_t a, int32_t b, int32_t alpha)
{
    return a + (int32_t)((int64_t)(b - a) * alpha / DRIVE_INTERP_ONE);
}

void drive_ghost_pose(int32_t alpha)
{
    if (!ghost.shown) return;
    const GhostSample *a = &ghost.prev, *b = &ghost.now;
    if (llabs((long long)b->x - a->x) > WRAP_STEP || llabs((long long)b->z - a->z) > WRAP_STEP) a = b;
    Car *car = &ghost.car;
    car->x = between(a->x, b->x, alpha), car->y = between(a->y, b->y, alpha), car->z = between(a->z, b->z, alpha);
    for (int i = 0; i < 9; i++) car->matrix[i] = between(a->matrix[i], b->matrix[i], alpha);
    car->use_matrix = 1;
    car->steer = b->steer;
    car->brake = b->brake;
}

void drive_ghost_toggle(void)
{
    if (!ghost.on) return;
    PortSettings s = port_settings_load();
    s.ghost = !s.ghost;
    ghost.hidden = !s.ghost;
    if (!port_settings_save(&s)) port_log("ghost: port.cfg could not be saved\n");
    port_log("ghost: %s\n", s.ghost ? "shown" : "hidden");
}

Car *drive_ghost_car(int32_t *row)
{
    if (ghost.hidden || !ghost.shown || !drive_cars.loaded[GHOST_SLOT]) return NULL;
    const Car *mine = drive_sim.race.cars[0];
    if (mine != NULL && ghost_near(&ghost.now, mine->x, mine->z)) return NULL;
    *row = ghost.now.node;
    return &ghost.car;
}

void drive_ghost_mirrored(void)
{
    if (!ghost.mirrored) port_log_detail("ghost: in the mirror, lap %d\n", (int)ghost.run.laps_done + 1);
    ghost.mirrored = 1;
}

/* the race's replay copied to the ghost's ".GHR"; its sum, 0 with none */
static uint32_t keep_replay(const char *replay)
{
    size_t size = 0;
    uint8_t *file = replay != NULL ? platform_read_user_file(replay, &size) : NULL;
    char name[sizeof ghost.name];
    snprintf(name, sizeof name, "%.*sGHR", (int)(strlen(ghost.name) - 3), ghost.name);
    const uint32_t sum = file != NULL && platform_write_user_file(name, file, size) ? crc32_update(0, file, size) : 0;
    platform_free_file(file);
    return sum;
}

void drive_ghost_save(const char *replay)
{
    if (!ghost.on || !ghost.record || ghost.run.improved == 0) return;
    ghost.file.replay_sum = keep_replay(replay);    /* a copy left by an older ghost has another sum */
    ghost.file.lap = ghost.run.best;
    snprintf(ghost.file.build, sizeof ghost.file.build, "%s", TNFS_VERSION);
    size_t size = 0;
    uint8_t *bytes = ghost_file_write(&ghost.file, &size);
    if (bytes == NULL || !platform_write_user_file(ghost.name, bytes, size)) port_log("ghost: %s could not be saved\n", ghost.name);
    else port_log("ghost: %s saved, lap %u, %u ticks, replay %s\n", ghost.name, ghost.file.lap.number, ghost.file.lap.time,
                  ghost.file.replay_sum != 0 ? "kept" : "none");
    free(bytes);
    ghost.file.lap = (GhostLap){ 0 };
    ghost.run.improved = 0;
}

void drive_ghost_free(void)
{
    ghost_run_free(&ghost.run);
    memset(&ghost, 0, sizeof ghost);
}
