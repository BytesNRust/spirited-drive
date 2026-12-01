/* The tyres' sound without a recording. 004c5f98 / 004c5f9c, which replace the tyre sound when not negative, are -1 in the exe's data; the port left them 0, and only a replay's
 * restore (the recorder's, at a race's first tick) set -1. A link race records nothing, so its tyres never sounded, host and guest alike (the owner, 2026-12-01).
 *   test_race_tyre_sound SIMDATA_DIR */
#include "formats/tri.h"
#include "game/race/car_body.h"
#include "game/race/car_load.h"
#include "game/race/race_sim.h"
#include "game/race/race_sound.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { TICKS = 900, SINGLE_RACE = 2, SEED = 0x2468ace, LOUD = 0x7f, REAR_ON_ROAD = 0x2b, THROTTLE = 0x20, GEAR_UP_KEY = 0x1000, GEAR_FROM = 320, GEAR_TO = 328 };

static RaceSim sim;
static CarPdn pdns[RACE_PLAYERS];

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


static int rear_skids;

static int32_t voice_start(void *user, int32_t sound, int32_t pan, uint8_t volume, uint8_t pitch)
{
    (void)user, (void)pan, (void)pitch;
    if (sound == REAR_ON_ROAD && volume > 0) rear_skids++;
    return 0;
}
static int32_t voice_stopped(void *user, int32_t voice) { (void)user, (void)voice; return 1; }
static void voice_set(void *user, int32_t voice, int32_t value) { (void)user, (void)voice, (void)value; }
static void music_volume(void *user, int16_t volume) { (void)user, (void)volume; }

/* a race that records nothing (race_sim.c with no replay hook), the gas held from the start: the rear tyres spin as the car pulls away */
static int rear_tyre_starts(int16_t link, const RaceField *field, const Tri *tri, const CarSpecs *specs)
{
    race_sim_start_field(&sim, tri, "TR1", specs, field, 2, 0);
    race_sim_begin(&sim);
    sim.race.playback = link;
    sim.race.entries[0].sound_volume = LOUD;
    sim.race.sounds.voice_start = voice_start, sim.race.sounds.voice_stopped = voice_stopped;
    sim.race.sounds.voice_volume = voice_set, sim.race.sounds.voice_pitch = voice_set, sim.race.sounds.voice_pan = voice_set;
    race_sound_setup(&sim.race, 0, music_volume, NULL);
    rear_skids = 0;
    for (int t = 0; t < TICKS; t++) {
        race_sim_tick(&sim, THROTTLE | (t >= GEAR_FROM && t < GEAR_TO ? GEAR_UP_KEY : 0));
    }
    return rear_skids;
}

int main(int argc, char **argv)
{
    if (argc < 2) {
        fprintf(stderr, "usage: test_race_tyre_sound SIMDATA_DIR\n");
        return 2;
    }
    char path[512];
    snprintf(path, sizeof path, "%s/MISC/TR1.TRI", argv[1]);
    size_t size = 0;
    uint8_t *tri_file = read_file(path, &size);
    Tri tri;
    if (tri_file == NULL || tri_open(&tri, tri_file, size) != TRI_OK) {
        fprintf(stderr, "test_race_tyre_sound: cannot open %s\n", path);
        free(tri_file);
        return 1;
    }
    snprintf(path, sizeof path, "%s/CARSPECS/%s.PBS", argv[1], car_model_names[0]);
    uint8_t *file = read_file(path, &size);
    CarSpecs specs;
    const int read = file != NULL && car_specs_read(&specs, file, size);
    free(file);
    if (!read) {
        printf("skip (no %s)\n", path);
        free(tri_file);
        return 0;
    }
    RaceField field;
    memset(&field, 0, sizeof field);
    field.racers = RACE_PLAYERS;
    field.race_type = SINGLE_RACE;
    field.seed = SEED;
    for (int i = 0; i < RACE_PLAYERS; i++) {
        snprintf(field.entries[i].name, sizeof field.entries[i].name, "Car%d", i);
        field.entries[i].car = i;
        field.entries[i].automatic = 1;
        snprintf(path, sizeof path, "%s/CARFAMS/%s.PDN", argv[1], car_model_names[i]);
        uint8_t *f = read_file(path, &size);
        const int ok = f != NULL && car_pdn_read(&pdns[i], f, size);
        free(f);
        if (!ok) {
            fprintf(stderr, "test_race_tyre_sound: cannot read %s\n", path);
            free(tri_file);
            return 1;
        }
        field.pdns[i] = &pdns[i];
    }
    const int alone = rear_tyre_starts(0, &field, &tri, &specs);
    const int linked = rear_tyre_starts(1, &field, &tri, &specs);
    free(tri_file);
    printf("rear tyre sound started: %d times with no recording, %d in a link race\n", alone, linked);
    if (alone == 0) fprintf(stderr, "no tyre sound in a race with no recording\n");
    if (linked == 0) fprintf(stderr, "no tyre sound in a link race\n");
    return alone > 0 && linked > 0 ? 0 : 1;
}
