/* Traffic on a circuit (added tracks may ask for it): the cars are placed and counted round the ring, so crossing the
 * lap line neither cuts them off nor puts them a lap away.
 *   test_traffic_ring SIMDATA_DIR */
#include "formats/tri.h"
#include "game/race/ai_lanes.h"
#include "game/race/pursuit.h"
#include "game/race/ai_zones.h"
#include "game/race/car_load.h"
#include "game/race/race_sim.h"
#include "test.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { SECONDS = 180 };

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

/* head to head on a circuit with `traffic` cars of traffic; car_count, -1 without the data */
static int start(const Tri *tri, const char *simdata, int traffic, int cops)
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
    field.seed = 0x12345678;
    field.traffic = traffic;
    field.cops = cops;
    strcpy(field.entries[0].name, "Test");
    field.entries[0].automatic = 1;
    field.entries[1] = field.entries[0];
    field.entries[1].car = 1;
    for (int i = 0; i < RACE_CARS; i++) field.pdns[i] = &pdns[0];
    race_sim_start_field(&sim, tri, "TR1", &specs, &field, 1, 1);
    return sim.race.car_count;
}

/* The patrols of a circuit: out round the lap whether there is traffic or not, and one just short of the line takes up a
 * car speeding just past it, stops it there and tickets it. */
static void police(const Tri *tri, const char *simdata, int traffic)
{
    CHECK_EQ_INT(start(tri, simdata, traffic, 2), 4 + traffic);
    CHECK(sim.race.ai.params[13] != 0);   /* the police are not switched off (PARAM_COPS_AT) */
    for (int t = 0; t < RACE_SIM_TICKS_PER_SECOND; t++) race_sim_tick(&sim, 0);
    const int32_t ring = sim.race.segments * 4;
    Car *cop = sim.race.cars[2], *second = sim.race.cars[3], *player = sim.race.cars[0];
    CHECK(cop->flags_51a & 4);
    CHECK(second->flags_51a & 4);
    CHECK(abs(pursuit_nodes_ahead(&sim.race, cop, second)) > ring / 5);

    sim.race.tick = PURSUIT_QUIET_TICKS;
    cop->node = ring - 6, second->node = ring / 2;
    player->node = 4, player->ai_speed = player->speed = 90 << 16;
    pursuit_tick(&sim.race, cop, 2);
    CHECK_EQ_INT(sim.race.pursuit.target[2], 1);
    player->x = cop->x, player->z = cop->z, player->speed = 0, player->throttle = 0;
    for (int i = 0; i < 200 && sim.race.pursuit.tickets[0] == 0; i++) pursuit_step(&sim.race);
    CHECK_EQ_INT(sim.race.pursuit.tickets[0], 1);
}

/* the rival drives lap after lap while the player waits on the grid: the traffic goes on living round both, on each side of the line */
int main(int argc, char **argv)
{
    if (argc < 2) return 2;
    char path[512];
    snprintf(path, sizeof path, "%s/MISC/TR1.TRI", argv[1]);
    size_t size = 0;
    uint8_t *file = read_file(path, &size);
    Tri tri;
    if (file == NULL || tri_open(&tri, file, size) != TRI_OK || start(&tri, argv[1], 6, 0) < 0) {
        free(file);
        return 77;
    }
    CHECK_EQ_INT(sim.race.car_count, 8);
    CHECK(sim.race.circuit);
    const int32_t ring = sim.race.segments * 4;
    int far = 0, behind_line = 0, moved = 0, jumps = 0, blind = 0;
    int32_t was[RACE_CARS] = { 0 };
    for (int t = 0; t < SECONDS * RACE_SIM_TICKS_PER_SECOND; t++) {
        race_sim_tick(&sim, 0);
        const Car *player = sim.race.cars[0];
        /* just past the line, the rival still sees behind it, on the far side of the ring */
        const Car *rival = sim.race.cars[1];
        if (rival->lap > 1 && rival->node < 8) blind += !ai_view_zone(&sim.race, ring + rival->node - 6);
        for (int i = sim.race.racers; i < sim.race.car_count; i++) {
            const Car *car = sim.race.cars[i];
            if (t > RACE_SIM_TICKS_PER_SECOND) {
                /* a traffic car counts its laps by where it is from the player, never a lap off */
                const int32_t gap = car->progress - player->progress;
                far += gap > ring / 2 + 1 || gap < -ring / 2 - 1;
                const int32_t step = ((car->node - was[i]) % ring + ring + ring / 2) % ring - ring / 2;
                jumps += step > 8 || step < -8;
                moved += step != 0;
                /* the stretch just short of the line, which lies behind a player on the grid */
                behind_line += car->node > ring - 40;
            }
            was[i] = car->node;
        }
    }
    printf("ring %d: moved %d, moved far %d, a lap off %d, just short of the line %d; rival on lap %d\n", (int)ring, moved, jumps, far, behind_line, (int)sim.race.cars[1]->lap);
    CHECK_EQ_INT(blind, 0);
    CHECK_EQ_INT(far, 0);
    CHECK(behind_line > 0);
    CHECK(moved > 0);
    /* a car asked for behind a player just past the line goes behind it, not ahead on the line */
    sim.race.cars[0]->node = 2;
    Car *car = sim.race.cars[sim.race.racers];
    car->flags_175 |= AI_PLACE_REQUEST >> 8;
    int32_t lane = 0, node = 0;
    ai_choose_node(car, &sim.race, &lane, &node);
    CHECK(node > ring - 20);
    /* and on the first lap, a racer just past the line sees behind it too */
    for (int i = 0; i < sim.race.racers; i++) sim.race.cars[i]->node = sim.race.cars[i]->progress = 2, sim.race.cars[i]->lap = 1;
    ai_zone_spans(&sim.race);
    CHECK(ai_view_zone(&sim.race, ring - 4) != 0);
    /* the racers on either side of the line, the leader just over it: the two stretches in view stay short */
    Car *leader = sim.race.cars[0], *other = sim.race.cars[1];
    leader->lap = 2, leader->node = 10, leader->progress = ring + 10;
    other->lap = 1, other->node = ring - 30, other->progress = ring - 30;
    /* the order of the race, last first: the traffic, then the two racers */
    const int last = sim.race.car_count - 1;
    for (int i = 0; i < last - 1; i++) sim.race.by_progress[i] = sim.race.racers + i;
    sim.race.by_progress[last - 1] = 1, sim.race.by_progress[last] = 0;
    ai_zone_spans(&sim.race);
    int seen = 0;
    for (int32_t n = 0; n < ring; n++) seen += ai_view_zone(&sim.race, n) != 0;
    printf("nodes in view with the line between the racers: %d of %d\n", seen, (int)ring);
    CHECK(seen < ring / 4);
    CHECK(ai_view_zone(&sim.race, 10) != 0);
    CHECK(ai_view_zone(&sim.race, ring - 30) != 0);
    police(&tri, argv[1], 5);
    police(&tri, argv[1], 0);
    free(file);
    return TEST_REPORT();
}
