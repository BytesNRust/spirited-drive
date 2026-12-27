/* More traffic (more cars): a head-to-head with ten traffic cars starts with thirteen cars, the traffic in different models, each on the
 * road, and the race runs; the exe's six still make nine. Needs the game's data, skips without it.
 *   test_traffic_more SIMDATA_DIR */
#include "formats/tri.h"
#include "game/race/ai_lanes.h"
#include "game/race/ai_zones.h"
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

/* a single race's eight with `traffic` and the police, on the same specs; car_count */
static int start_grid(const Tri *tri, const char *simdata, int traffic)
{
    start(tri, simdata, 0, 0);   /* loads the body */
    CarSpecs specs = sim.specs[0];
    static RaceField field;
    memset(&field, 0, sizeof field);
    field.racers = 8;
    field.race_type = 2;
    field.cops = traffic > 0;
    field.seed = 0x12345678;
    field.traffic = traffic;
    for (int i = 0; i < 8; i++) {
        strcpy(field.entries[i].name, "Test");
        field.entries[i].automatic = 1;
        field.entries[i].car = i;
    }
    for (int i = 0; i < RACE_CARS; i++) field.pdns[i] = &pdns[0];
    race_sim_start_field(&sim, tri, "AL1", &specs, &field, 1, 1);
    return sim.race.car_count;
}

/* the traffic cars on the road within `reach` nodes of the player's */
/* the most traffic cars on the road at once over the next seconds (the rest are parked) */
static int most_on_road(void)
{
    int most = 0;
    for (int t = 0; t < SECONDS * RACE_SIM_TICKS_PER_SECOND; t++) {
        race_sim_tick(&sim, 0);
        const int on_road = sim.race.traffic_setting - sim.race.ai.traffic_placed;
        if (on_road > most) most = on_road;
    }
    return most;
}

static int traffic_near(int reach)
{
    int near = 0;
    for (int i = sim.race.racers + sim.race.cops; i < sim.race.car_count; i++) {
        const Car *car = sim.race.cars[i];
        const int32_t gap = car->node - sim.race.cars[0]->node;
        near += car->node > 1 && gap > -reach && gap < reach;
    }
    return near;
}

/* a race of eight with traffic: fourteen cars, the police behind the racers, and the traffic keeps coming round the player all race */
static void check_grid(const Tri *tri, const char *simdata)
{
    CHECK_EQ_INT(start_grid(tri, simdata, 5), 14);
    CHECK_EQ_INT(sim.race.racers, 8);
    CHECK_EQ_INT(race_police_slot(&sim.race), 8);
    for (int i = 9; i < 14; i++) {
        CHECK(sim.race.cars[i] != NULL);
        CHECK(!race_is_police(&sim.race, i));
        CHECK(sim.race.models[i] != sim.race.models[8]);
        for (int j = 9; j < i; j++) CHECK(sim.race.models[i] != sim.race.models[j]);
    }
    int seen[2] = { 0, 0 };
    for (int half = 0; half < 2; half++) {
        for (int t = 0; t < SECONDS * RACE_SIM_TICKS_PER_SECOND; t++) {
            race_sim_tick(&sim, 0);
            if (t % RACE_SIM_TICKS_PER_SECOND == 0) seen[half] += traffic_near(400);
        }
    }
    printf("traffic near the player, by minute: %d %d\n", seen[0], seen[1]);
    CHECK(seen[0] > 0);
    CHECK(seen[1] > 0);   /* it came round again */
    CHECK_EQ_INT(start_grid(tri, simdata, 0), 8);
}

/* two players over the network in a race of eight: thirteen cars, no police, a zone each with the one in front in zone 0, and the traffic seen round both */
static void check_two_players(const Tri *tri, const char *simdata)
{
    start(tri, simdata, 0, 0);
    CarSpecs specs = sim.specs[0];
    static RaceField field;
    memset(&field, 0, sizeof field);
    field.racers = 8;
    field.race_type = 2;
    field.humans = 2;
    field.seed = 0x12345678;
    field.traffic = TRAFFIC_GRID_CARS;
    for (int i = 0; i < 8; i++) {
        strcpy(field.entries[i].name, "Test");
        field.entries[i].automatic = 1;
        field.entries[i].car = i;
    }
    for (int i = 0; i < RACE_CARS; i++) field.pdns[i] = &pdns[0];
    race_sim_start_field(&sim, tri, "AL1", &specs, &field, 1, 1);
    CHECK_EQ_INT(sim.race.car_count, 13);
    CHECK_EQ_INT(sim.race.cops, 0);
    CHECK(race_grid_traffic(&sim.race));
    for (int t = 0; t < 2 * RACE_SIM_TICKS_PER_SECOND; t++) race_sim_tick(&sim, 0);
    /* the two far apart, the second player in front, the computer's cars between and ahead */
    for (int i = 0; i < 8; i++) sim.race.cars[i]->node = sim.race.cars[i]->progress = 300 + 40 * i;
    sim.race.cars[0]->node = sim.race.cars[0]->progress = 100;
    sim.race.cars[1]->node = sim.race.cars[1]->progress = 500;
    int rank = 0;
    for (int i = 8; i < sim.race.car_count; i++) sim.race.by_progress[rank++] = i;
    sim.race.by_progress[rank++] = 0;
    for (int i = 2; i < 8; i++) if (sim.race.cars[i]->progress < 500) sim.race.by_progress[rank++] = i;
    sim.race.by_progress[rank++] = 1;
    for (int i = 2; i < 8; i++) if (sim.race.cars[i]->progress >= 500) sim.race.by_progress[rank++] = i;
    ai_zone_spans(&sim.race);
    CHECK_EQ_INT(sim.race.ai.zones[0], 1);
    CHECK_EQ_INT(sim.race.ai.zones[6], 0);
    CHECK_EQ_INT(sim.race.ai.params[13], 4);   /* a link race stays at four */
    CHECK_EQ_INT(sim.race.cars[1]->zone, 0);
    CHECK_EQ_INT(sim.race.cars[0]->zone, 1);
    CHECK(ai_in_view_span(&sim.race, 100, 1));
    CHECK(ai_in_view_span(&sim.race, 500, 0));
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
    CHECK_EQ_INT(most_on_road(), 8);   /* More: up to eight on the road at once */
    start(&tri, argv[1], TRAFFIC_ORIGINAL_CARS, 0);
    CHECK_EQ_INT(most_on_road(), 4);   /* the original's four otherwise */
    check_grid(&tri, argv[1]);
    check_two_players(&tri, argv[1]);
    free(file);
    return TEST_REPORT();
}
