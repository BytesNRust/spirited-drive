/* More traffic (more cars): a head-to-head with ten traffic cars starts with thirteen cars, the traffic in different models, each on the
 * road, and the race runs; the exe's six still make nine. Needs the game's data, skips without it.
 *   test_traffic_more SIMDATA_DIR */
#include "formats/tri.h"
#include "game/race/car_load.h"
#include "game/race/difficulty.h"
#include "game/race/race_palette.h"
#include "game/race/race_sim.h"
#include "test.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { SECONDS = 60, COMMON_COLOURS = 0x48 };

static RaceSim sim;
static CarPdn pdns[RACE_CARS];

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

/* the screen palette's colours for this race's cars: 1 when every car shares the common block of the 8-car race */
static int shares_colours(void)
{
    RacePaletteBlock block[RACE_PALETTE_BLOCKS];
    const int n = race_palette_blocks(&sim.race, 1, block);
    return n == 2 && block[1].first == COMMON_COLOURS && block[1].count == COMMON_COLOURS && block[1].car == -1;
}

/* the race's cars with `traffic` in the field; -1 without the data */
static int start(const Tri *tri, const char *simdata, int traffic, int easy)
{
    char path[512];
    snprintf(path, sizeof path, "%s/CARSPECS/%s.PBS", simdata, car_model_names[0]);
    size_t size = 0;
    uint8_t *file = read_file(path, &size);
    CarSpecs specs;
    const int read = file != NULL && car_specs_read(&specs, file, size);
    free(file);
    if (!read || !load_pdn(&pdns[0], simdata, 0)) return -1;
    static RaceField field;
    memset(&field, 0, sizeof field);
    field.racers = 2;
    field.race_type = 1;
    field.cops = 1;
    field.seed = 0x12345678;
    field.traffic = traffic;
    if (easy) field.port_difficulty.traffic = DIFFICULTY_EASY;
    strcpy(field.entries[0].name, "Test");
    field.entries[0].automatic = 1;
    field.entries[1] = field.entries[0];
    field.entries[1].car = 1;
    for (int i = 0; i < RACE_CARS; i++) field.pdns[i] = &pdns[0];
    race_sim_start_field(&sim, tri, "AL1", &specs, &field, 1, 1);
    return sim.race.car_count;
}

int main(int argc, char **argv)
{
    if (argc < 2) return 2;
    char path[512];
    snprintf(path, sizeof path, "%s/MISC/AL1.TRI", argv[1]);
    size_t size = 0;
    uint8_t *file = read_file(path, &size);
    Tri tri;
    if (file == NULL || tri_open(&tri, file, size) != TRI_OK) {
        free(file);
        return 77;
    }
    const int nine = start(&tri, argv[1], 6, 0);
    if (nine < 0) {
        free(file);
        return 77;
    }
    CHECK_EQ_INT(nine, 9);
    CHECK(!shares_colours());   /* the nine keep the exe's colours, one block a slot */
    CHECK_EQ_INT(start(&tri, argv[1], 6, 1), 7);   /* Easy: four of traffic */
    CHECK_EQ_INT(start(&tri, argv[1], TRAFFIC_MORE_CARS, 1), 13);   /* More is more, whatever the difficulty's traffic */
    CHECK(shares_colours());   /* the exe's table has ten slots */
    for (int i = 0; i < sim.race.car_count; i++) {
        CHECK(sim.race.cars[i] != NULL);
        for (int j = 3; j < i; j++) CHECK(sim.race.models[i] != sim.race.models[j]);
    }
    for (int t = 0; t < SECONDS * RACE_SIM_TICKS_PER_SECOND; t++) race_sim_tick(&sim, 0);
    free(file);
    return TEST_REPORT();
}
