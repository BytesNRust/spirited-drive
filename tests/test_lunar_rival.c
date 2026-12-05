/* The moon's gravity (track_gravity.h) for a computer rival: the rally on Rusty Springs with the player standing still, the
 * rival driven by the game's AI, with the exe's pull and with the moon's; a rival thrown up stays in the air longer on the moon.
 * Needs the game's data, skips without it.
 *   test_lunar_rival SIMDATA_DIR */
#include "formats/tri.h"
#include "game/race/car_load.h"
#include "game/race/race_sim.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum {
    LAUNCH_AT = 1300,               /* race ticks: the rival is under way, past ai_drive.c's FLY_PROGRESS */
    LIFT = 0x20000,                 /* and above the road plane */
    LAUNCH = 0x60000,               /* its upward speed */
    SECONDS = 60
};

static RaceSim sim;
static CarPdn pdns[2];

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

static int load_pdn(CarPdn *pdn, const char *simdata, int model)
{
    char path[512];
    snprintf(path, sizeof path, "%s/CARFAMS/%s.PDN", simdata, car_model_names[model]);
    size_t size = 0;
    uint8_t *file = read_file(path, &size);
    const int ok = file != NULL && car_pdn_read(pdn, file, size);
    free(file);
    return ok;
}

/* The ticks the rival stays off the ground after a launch, a human near so that it may fly (ai_drive.c); -1 without the data */
static int flight_ticks(const Tri *tri, const char *simdata, int moon)
{
    char path[512];
    snprintf(path, sizeof path, "%s/CARSPECS/%s.PBS", simdata, car_model_names[0]);
    size_t size = 0;
    uint8_t *file = read_file(path, &size);
    CarSpecs specs;
    const int read = file != NULL && car_specs_read(&specs, file, size);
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
    Car *rival = sim.race.cars[1];
    int air = 0, launched = 0;
    for (int t = 0; t < SECONDS * RACE_SIM_TICKS_PER_SECOND; t++) {
        if (sim.race.tick >= LAUNCH_AT) sim.race.cars[0]->node = rival->node;
        if (sim.race.tick == LAUNCH_AT) rival->y += LIFT, rival->velocity_y = LAUNCH, launched = 1;
        race_sim_tick(&sim, 0);   /* the player stands still */
        if (!launched) continue;
        if (rival->on_ground != 0) {
            if (air > 0) break;
        } else {
            air++;
        }
    }
    return air;
}

int main(int argc, char **argv)
{
    if (argc < 2) {
        fprintf(stderr, "usage: test_lunar_rival SIMDATA_DIR\n");
        return 2;
    }
    char path[512];
    snprintf(path, sizeof path, "%s/MISC/TR5.TRI", argv[1]);
    size_t size = 0;
    uint8_t *file = read_file(path, &size);
    Tri tri;
    if (file == NULL || tri_open(&tri, file, size) != TRI_OK) {
        printf("skip (no %s)\n", path);
        free(file);
        return 0;
    }
    const int exe = flight_ticks(&tri, argv[1], 0), moon = flight_ticks(&tri, argv[1], 1);
    free(file);
    if (exe < 0) {
        printf("skip (no car specs)\n");
        return 0;
    }
    printf("the rival's flight after the same launch: %d ticks with the exe's pull, %d on the moon\n", exe, moon);
    return exe > 0 && moon >= 2 * exe ? 0 : 1;   /* a third of the pull: about 2.6 times the air */
}
