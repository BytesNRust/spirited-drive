/* P12: an added stage with start=, run_off= and splits= on its card races between them: the grid stands on the road at its front row, the race ends
 * run_off points short of the road's last and the split times cut what is raced. Without the keys it is the CD's: point 32, 181, even fifths.
 * AL1's road stands in for the added track's.
 *   test_added_lines SIMDATA_DIR */
#include "formats/path_case.h"
#include "formats/tri.h"
#include "game/race/car_load.h"
#include "game/race/race_sim.h"
#include "game/race/track_traits.h"
#include "tests/test.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum {
    HEAD_TO_HEAD = 1,
    RACERS = 2,
    TICKS = 3,
    ON_ROAD = 0x80000,     /* 8 units, 16.16: inside the road's two lanes */
    MAX_HOVER = 0x20000,   /* 2 units */
    START = 700,
    RUN_OFF = 300,
    ROWS_BACK = 12,        /* the CD's head to head puts its two cars this far behind the front row */
    LANES_APART = 0x20000
};

static RaceSim sim;
static CarPdn pdns[RACERS];

/* `rel` below `simdata`, in the spelling the file system has (the CD's names are upper case, the game's model names are not: Linux tells them apart) */
static uint8_t *read_file(const char *simdata, const char *rel, size_t *size)
{
    char path[512];
    FILE *fp = path_find_case(simdata, rel, path, sizeof path) ? fopen(path, "rb") : NULL;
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

static int load_pdn(CarPdn *pdn, const char *simdata, int model)
{
    char rel[64];
    snprintf(rel, sizeof rel, "CARFAMS/%s.PDN", car_model_names[model]);
    size_t size = 0;
    uint8_t *file = read_file(simdata, rel, &size);
    const int ok = file != NULL && car_pdn_read(pdn, file, size);
    free(file);
    if (!ok) fprintf(stderr, "test_added_lines: cannot read %s/%s\n", simdata, rel);
    return ok;
}

/* starts the head to head on the added stage with KEYS on its card */
static void start_with(const Tri *tri, const CarSpecs *specs, RaceField *field, const TrackPieceKeys *keys)
{
    const TrackPieceFields fields = { .keys = *keys };
    track_traits_race_set("TURINI1", TRACK_PICK_ADDED_FIRST, &fields);
    race_sim_start_field(&sim, tri, "TURINI1", specs, field, 2, 0);
    for (int t = 0; t < TICKS; t++) race_sim_tick(&sim, 0);
}

static void cars_on_the_road_at(int32_t node)
{
    for (int i = 0; i < RACERS; i++) {
        const Car *car = sim.race.cars[i];
        const int32_t across = car->road_lateral, up = car->y - race_node(&sim.race, car->node).position.y;
        CHECK(car->node == node || car->node == node - 1);   /* placed on the point itself: it reads as it or the one before */
        CHECK(across < ON_ROAD && across > -ON_ROAD);
        CHECK(up < MAX_HOVER && up > -MAX_HOVER);
    }
    const int32_t apart = sim.race.cars[0]->road_lateral - sim.race.cars[1]->road_lateral;
    CHECK(apart > LANES_APART || apart < -LANES_APART);   /* one in each lane */
}

int main(int argc, char **argv)
{
    if (argc < 2) {
        fprintf(stderr, "usage: test_added_lines SIMDATA_DIR\n");
        return 2;
    }
    size_t size = 0;
    uint8_t *file = read_file(argv[1], "MISC/AL1.TRI", &size);
    Tri tri;
    char rel[64];
    snprintf(rel, sizeof rel, "CARSPECS/%s.PBS", car_model_names[0]);
    size_t specs_size = 0;
    uint8_t *specs_file = read_file(argv[1], rel, &specs_size);
    CarSpecs specs;
    if (file == NULL || tri_open(&tri, file, size) != TRI_OK || specs_file == NULL || !car_specs_read(&specs, specs_file, specs_size)) {
        fprintf(stderr, "test_added_lines: cannot read the CD's files below %s\n", argv[1]);
        return 1;
    }
    free(specs_file);
    RaceField field;
    memset(&field, 0, sizeof field);
    field.racers = RACERS;
    field.race_type = HEAD_TO_HEAD;
    for (int i = 0; i < RACERS; i++) {
        snprintf(field.entries[i].name, sizeof field.entries[i].name, "Car%d", i);
        field.entries[i].car = i;
        field.entries[i].automatic = 1;
        if (!load_pdn(&pdns[i], argv[1], i)) return 1;
        field.pdns[i] = &pdns[i];
    }
    const int32_t road = (int32_t)tri.segment_count * 4;

    TrackPieceKeys keys = { 0 };
    start_with(&tri, &specs, &field, &keys);
    cars_on_the_road_at(32 - ROWS_BACK);
    CHECK_EQ_INT(sim.race.loop_nodes, road - 181);
    CHECK_EQ_INT(sim.race.splits.checkpoints[0], (road - 181) / 5);

    keys.start = START, keys.run_off = RUN_OFF;
    start_with(&tri, &specs, &field, &keys);
    cars_on_the_road_at(START - ROWS_BACK);
    CHECK_EQ_INT(sim.race.loop_nodes, road - RUN_OFF);
    CHECK_EQ_INT(sim.race.splits.checkpoints[0], START + (road - RUN_OFF - START) / 5);
    CHECK_EQ_INT(sim.race.splits.checkpoints[4], road - RUN_OFF);

    memcpy(keys.splits, (const uint8_t[4]){ 10, 30, 50, 90 }, 4);
    start_with(&tri, &specs, &field, &keys);
    CHECK_EQ_INT(sim.race.splits.checkpoints[0], START + (road - RUN_OFF - START) * 10 / 100);
    CHECK_EQ_INT(sim.race.splits.checkpoints[3], START + (road - RUN_OFF - START) * 90 / 100);
    CHECK_EQ_INT(sim.race.splits.checkpoints[4], road - RUN_OFF);

    track_traits_race_set(NULL, 0, NULL);
    free(file);
    return TEST_REPORT();
}
