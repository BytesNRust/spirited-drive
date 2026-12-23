/* The moon's gravity (track_gravity.h) in the crash model (physics 4, rigid_body.c): a car that crashes while going up takes
 * longer to come back down with the moon's pull than with the exe's, the player's car and a computer rival alike. Needs the
 * game's data, skips without it.
 *   test_lunar_crash SIMDATA_DIR */
#include "formats/tri.h"
#include "game/race/car_crash.h"
#include "game/race/car_load.h"
#include "game/race/race_forces.h"
#include "game/race/race_sim.h"

#include <stdio.h>
#include <stdlib.h>
#include <ctype.h>
#include <string.h>

enum {
    CRASH_AT = 1300,                /* race ticks: the cars are under way */
    LAUNCH = 0x60000,               /* the upward speed the crash starts with */
    CRASH_TICKS = 8,                /* of the crash model, the car still in the air */
    PHYSICS_CRASH = 4,
    SECONDS = 60
};

static RaceSim sim;
static CarPdn pdns[2];

/* The CD's file names are upper case ("TSUPRA.PBS"): the model's name is not, and a case-sensitive file system (Linux) needs the same case. */
static void upper_name(char *out, size_t cap, const char *name)
{
    size_t i = 0;
    for (; name[i] != 0 && i + 1 < cap; i++) out[i] = (char)toupper((unsigned char)name[i]);
    out[i] = 0;
}

static uint8_t *read_file(const char *path, size_t *size)
{
    FILE *fp = fopen(path, "rb");
    if (fp == NULL) return NULL;
    uint8_t *data = NULL;
    long length = fseek(fp, 0, SEEK_END) == 0 ? ftell(fp) : -1;
    if (length > 0 && fseek(fp, 0, SEEK_SET) == 0 && (data = malloc((size_t)length)) != NULL &&
        fread(data, 1, (size_t)length, fp) != (size_t)length) {
        free(data);
        data = NULL;
    }
    fclose(fp);
    *size = data != NULL ? (size_t)length : 0;
    return data;
}

static char g_fail[160]; /* what went wrong in the car data, for the failure line */

static int load_pdn(CarPdn *pdn, const char *simdata, int model)
{
    char path[512];
    char stem[16];
    upper_name(stem, sizeof stem, car_model_names[model]);
    snprintf(path, sizeof path, "%s/CARFAMS/%s.PDN", simdata, stem);
    size_t size = 0;
    uint8_t *file = read_file(path, &size);
    const int ok = file != NULL && car_pdn_read(pdn, file, size);
    if (!ok) snprintf(g_fail, sizeof g_fail, "%s %s (%lu bytes)", path + strlen(path) - 10, file == NULL ? "cannot be opened" : "does not parse", (unsigned long)size);
    free(file);
    return ok;
}

/* How much upward speed a crashed car has lost after CRASH_TICKS ticks of the crash model (physics 4); -1 without the data, -2 if
 * the car left the crash model before. slot 0 is the player's car, 1 the computer's. */
static int speed_lost(const Tri *tri, const char *simdata, int moon, int slot)
{
    char path[512];
    char stem[16];
    upper_name(stem, sizeof stem, car_model_names[0]);
    snprintf(path, sizeof path, "%s/CARSPECS/%s.PBS", simdata, stem);
    size_t size = 0;
    uint8_t *file = read_file(path, &size);
    CarSpecs specs;
    const int read = file != NULL && car_specs_read(&specs, file, size);
    if (!read) snprintf(g_fail, sizeof g_fail, "%s (%lu bytes)", file == NULL ? "the PBS cannot be opened" : "the PBS does not parse", (unsigned long)size);
    free(file);
    if (!read || !load_pdn(&pdns[0], simdata, 0) || !load_pdn(&pdns[1], simdata, 1)) return -1;
    RaceEntry entry;
    memset(&entry, 0, sizeof entry);
    strcpy(entry.name, "Test");
    entry.automatic = 1;
    RaceField field;
    memset(&field, 0, sizeof field);
    field.racers = 2;
    field.race_type = 2;   /* a single race: the computer drives the second car */
    field.entries[0] = entry;
    field.entries[1] = entry;
    field.entries[1].car = 1;
    field.pdns[0] = &pdns[0], field.pdns[1] = &pdns[1];
    field.port_lunar_gravity = moon;
    race_sim_start_field(&sim, tri, "TR5", &specs, &field, 2, 1);
    Car *car = sim.race.cars[slot];
    while (sim.race.tick < CRASH_AT) race_sim_tick(&sim, 0);   /* the player stands still */
    car->velocity_y = LAUNCH;
    car_crash_hit(car, &sim.race);
    for (int t = 0; t < CRASH_TICKS; t++) {
        race_sim_tick(&sim, 0);
        if (car->physics != PHYSICS_CRASH) return -2;
    }
    return LAUNCH - car->velocity_y;
}

static int tones, buffets;
static void count_tone(void *user, int32_t a, int32_t b, int32_t c) { (void)user, (void)a, (void)b, (void)c, tones++; }
static void count_buffeting(void *user, int32_t level) { (void)user, (void)level, buffets++; }
static int32_t on_a_wheel(void *user) { (void)user; return 1; }
static void kick_felt(void *user, int32_t speed, int32_t kick) { (void)speed, (void)kick, race_buffet(user, 1); }

/* a whole crash on a wheel (the player's car, kicked as a collision kicks it): jolts at the hit and as it comes down, no buffeting */
static int wheel_crash(const Tri *tri, const char *simdata)
{
    if (speed_lost(tri, simdata, 0, 0) <= 0) return 0;   /* leaves the player's car crashing, in the air */
    RaceState *race = &sim.race;
    Car *car = race->cars[0];
    race->effects = 1;
    race->sounds.tone = count_tone;
    race->sounds.buffet = kick_felt;
    race->sounds.buffeting = count_buffeting;
    race->sounds.wheel = on_a_wheel;
    tones = buffets = 0;
    car_crash_kick(car, race);
    for (int t = 0; t < 2000 && car->physics == PHYSICS_CRASH; t++) race_sim_tick(&sim, 0);
    printf("a crash on a wheel: %d jolts, %d buffetings\n", tones, buffets);
    return tones >= 2 && buffets == 0;
}

static int check(const Tri *tri, const char *simdata, int slot, const char *who)
{
    const int exe = speed_lost(tri, simdata, 0, slot), moon = speed_lost(tri, simdata, 1, slot);
    printf("%s, crashed going up: %d of its speed lost in %d ticks with the exe's pull, %d on the moon\n", who, exe, CRASH_TICKS, moon);
    return exe > 0 && moon > 0 && moon * 3 <= exe * 2;   /* the pull is a third; the body's drag is the same in both */
}

/* Skipped without the game's data; but with it (MISC/TR1.TRI is there) a missing piece is a failure that says which: a skip hid that these never ran on Linux */
static int skip_or_fail(const char *simdata, const char *why, const char *path, int code)
{
    char tr1[512];
    snprintf(tr1, sizeof tr1, "%s/MISC/TR1.TRI", simdata);
    FILE *fp = fopen(tr1, "rb");
    if (fp == NULL) {
        printf("skip (%s)\n", why);
        return 77;   /* ctest: Skipped (SKIP_RETURN_CODE 77) */
    }
    fclose(fp);
    printf("GATE-LOG: lunar: the CD data is here (%s) but %s: %s (code %d)\n", tr1, why, path, code);   /* GATE-LOG: the line CI prints for a failed test */
    return 1;
}

int main(int argc, char **argv)
{
    if (argc < 2) {
        fprintf(stderr, "usage: test_lunar_crash SIMDATA_DIR\n");
        return 2;
    }
    char path[512];
    snprintf(path, sizeof path, "%s/MISC/TR5.TRI", argv[1]);
    size_t size = 0;
    uint8_t *file = read_file(path, &size);
    Tri tri;
    const int opened = file != NULL ? (int)tri_open(&tri, file, size) : -1;
    if (opened != TRI_OK) {
        const char *why = file == NULL ? "TR5.TRI cannot be read" : "TR5.TRI does not open";
        free(file);
        return skip_or_fail(argv[1], why, path, opened);
    }
    if (speed_lost(&tri, argv[1], 0, 0) == -1) {
        free(file);
        return skip_or_fail(argv[1], g_fail, path, -1);
    }
    int ok = 1;
    ok &= check(&tri, argv[1], 0, "the player's car");
    ok &= check(&tri, argv[1], 1, "the computer rival");
    ok &= wheel_crash(&tri, argv[1]);
    free(file);
    return ok ? 0 : 1;
}
