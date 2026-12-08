/* tests/support/link_car.h: a link race's cars, node by node */
#include "tests/support/link_car.h"
#include "tests/support/link_sim.h"

#include "formats/tri.h"
#include "game/race/car_body.h"
#include "game/race/car_load.h"
#include "game/race/race_sim.h"
#include "game/race/start_keys.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { SINGLE_RACE = 2, LAPS = 2, HUMAN_CAR = 0 };   /* the link sim's entries all race car 0 (link_sim_race.c's) */

static RaceSim sim;
static Tri tri;
static uint8_t *tri_file;
static CarSpecs specs;
static CarPdn pdns[RACE_PLAYERS];

static uint8_t *read_file(const char *path, size_t *size)
{
    FILE *fp = fopen(path, "rb");
    if (fp == NULL) return NULL;
    uint8_t *data = NULL;
    const long length = fseek(fp, 0, SEEK_END) == 0 ? ftell(fp) : -1;
    if (length > 0 && fseek(fp, 0, SEEK_SET) == 0 && (data = malloc((size_t)length)) != NULL &&
        fread(data, 1, (size_t)length, fp) != (size_t)length) {
        free(data);
        data = NULL;
    }
    fclose(fp);
    *size = data != NULL ? (size_t)length : 0;
    return data;
}

static int read_into(const char *simdata, const char *dir, const char *name, const char *ext, int (*parse)(void *, const uint8_t *, size_t),
                     void *out)
{
    char path[512];
    snprintf(path, sizeof path, "%s/%s/%s.%s", simdata, dir, name, ext);
    size_t size = 0;
    uint8_t *file = read_file(path, &size);
    const int ok = file != NULL && parse(out, file, size);
    free(file);
    return ok;
}
static int parse_specs(void *out, const uint8_t *file, size_t size) { return car_specs_read(out, file, size); }
static int parse_pdn(void *out, const uint8_t *file, size_t size) { return car_pdn_read(out, file, size); }

/* slot i's car: the humans car 0, the computer racers the race models after it in order (track_viewer.c's drive_field_entries) */
static int car_of(int i, int humans) { return i < humans ? HUMAN_CAR : i; }

int link_car_load(const char *simdata)
{
    link_car_free();
    char path[512];
    snprintf(path, sizeof path, "%s/MISC/TR1.TRI", simdata);
    size_t size = 0;
    tri_file = read_file(path, &size);
    if (tri_file == NULL || tri_open(&tri, tri_file, size) != TRI_OK) return link_car_free(), 0;
    if (!read_into(simdata, "CARSPECS", car_model_names[HUMAN_CAR], "PBS", parse_specs, &specs)) return link_car_free(), 0;
    for (int i = 0; i < RACE_PLAYERS; i++)
        if (!read_into(simdata, "CARFAMS", car_model_names[i], "PDN", parse_pdn, &pdns[i])) return link_car_free(), 0;
    return 1;
}

void link_car_free(void)
{
    free(tri_file);
    tri_file = NULL;
}

/* track_viewer.c's link race: the field from the machines' side (the host's seed, the humans first with their specs), then drive_start_input's
 * 004275f8 words (0052b312 1, this machine's car followed and viewed, its host word) */
static void start(const LinkSimRaceSide *side)
{
    RaceField field;
    memset(&field, 0, sizeof field);
    field.racers = RACE_PLAYERS, field.race_type = SINGLE_RACE, field.seed = side->seed, field.humans = side->humans;
    for (int i = 0; i < RACE_PLAYERS; i++) {
        snprintf(field.entries[i].name, sizeof field.entries[i].name, "Car%d", i);
        field.entries[i].car = car_of(i, side->humans);
        field.entries[i].automatic = 1;
        field.pdns[i] = &pdns[car_of(i, side->humans)];
        if (i > 0 && i < side->humans) field.specs[i] = &specs;
    }
    race_sim_start_field(&sim, &tri, "TR1", &specs, &field, LAPS, 0);
    RaceState *race = &sim.race;
    race->playback = 1, race->player = race->viewed = side->slot;
    race->unknown_4fbb0c = side->host, race->unknown_4fb7d4 = 1;
    race_sim_begin(&sim);
}

/* FNV-1a over the words of every car's place, heading, speed, road node, lap, gear and revs */
static uint32_t cars_hash(void)
{
    uint32_t h = 2166136261u;
    for (int i = 0; i < sim.count; i++) {
        const Car *c = sim.race.cars[i];
        const int32_t w[] = { c->x, c->y, c->z, c->yaw, c->speed, c->node, c->lap, c->gear, c->rpm };
        for (size_t k = 0; k < sizeof w / sizeof w[0]; k++) h = (h ^ (uint32_t)w[k]) * 16777619u;
    }
    return h;
}

int link_car_run(int n, uint32_t *hashes, int frames)
{
    const int ran = link_sim_race_frames(n) < frames ? link_sim_race_frames(n) : frames;
    if (ran <= 0 || tri_file == NULL) return 0;
    const LinkSimRaceSide side = link_sim_race_side(n);
    start(&side);
    for (int f = 0; f < ran; f++) {
        for (int i = 1; i < RACE_PLAYERS; i++) sim.race.inputs[i] = link_sim_race_word(n, f, i);   /* the others' (race_link_tick's) */
        start_clock_fill(&sim.race.start_clock, link_sim_race_ticks(n, f));
        race_sim_tick(&sim, link_sim_race_word(n, f, 0));
        hashes[f] = cars_hash();
    }
    return ran;
}
