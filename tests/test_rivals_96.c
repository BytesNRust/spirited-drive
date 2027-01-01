/* The '96 computer rivals, fixed: a change that adds other driving rules must leave these numbers as they are. Everything is our own: a generated road, invented
 * cars, drivers and speed limits; nothing from a CD, so it runs everywhere. Each scene checks what a player would notice (pace, target speed, the lane picked,
 * catch-up, blocking) and the whole race keeps a fingerprint of the rivals' state on every tick. A fingerprint that changes means '96 rivals drive differently;
 * print the new ones with TNFS_PRINT=1 only for an intended change. */
#include "formats/track_gen.h"
#include "formats/track_template.h"
#include "formats/tri.h"
#include "game/platform/platform.h"
#include "game/race/ai_lanes.h"
#include "game/race/ai_manager.h"
#include "game/race/ai_profiles.h"
#include "game/race/ai_setup.h"
#include "game/race/car_body.h"
#include "game/race/input_read.h"
#include "game/race/input_setup.h"
#include "game/race/race_sim.h"
#include "test.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

/* input_read reaches the platform's files; the test has none */
uint8_t *platform_read_user_file(const char *name, size_t *size) { (void)name, (void)size; return NULL; }
bool platform_write_user_file(const char *name, const uint8_t *data, size_t size) { (void)name, (void)data, (void)size; return false; }
void platform_free_file(uint8_t *data) { (void)data; }

enum {
    SEGMENTS = 250, COUNT = SEGMENTS * 4 + 1, WIDTH = 40,
    RIVALS = 7, BEND = 0x800, SPEED_TABLE = 0x15b0c, K_GAS = 4
};

static RaceSim sim;
static CarSpecs specs;
static CarPdn pdns[RACE_PLAYERS];
static uint8_t *tri_bytes;
static Tri tri;

/* a car nobody sells: 1.3 t, five gears, a flat torque curve */
static void make_specs(void)
{
    CarSpecs s;
    memset(&s, 0, sizeof s);
    s.mass_front = 0x8000, s.mass_rear = 0x8000, s.mass_total = 0x10000, s.inverse_mass_front = 0x20000, s.inverse_mass_rear = 0x20000;
    s.mass = 0x10000;
    s.front_brake_share = 0x9000;
    s.centre_of_gravity_height = 0x10000, s.max_brake_force_1 = 0x90000, s.max_brake_force_2 = 0xa0000;
    s.drag = 0x20;
    s.top_speed = 0x7fffffff;
    s.power = 0x10000, s.wheelbase = 0x28000, s.inverse_wheelbase = 0x2000;
    s.wheel_rpm = 60 << 16, s.gear_limit = 8, s.final_drive = 0x10000, s.inverse_wheel_radius = 0x10000;
    static const int32_t RATIOS[8] = { -0x30000, 0, 0x32000, 0x20000, 0x18000, 0x13000, 0x10000, 0 };
    memcpy(s.gear_ratio, RATIOS, sizeof RATIOS);
    s.torque_points = 30, s.max_slip = 0x200000, s.redline_rpm = 7000, s.idle_rpm = 900, s.torque_start_rpm = 1000;
    for (int i = 0; i < 30; ++i) s.torque_curve[2 * i] = 2;
    for (int i = 0; i < 11; ++i) s.shift_rpm[i] = 6200;
    for (int i = 0; i < 6; ++i) s.drive_ratio[i] = 0x100;
    s.inertia_factor = 0x10000, s.body_roll_factor = 0x1000, s.body_pitch_factor = 0x1000, s.front_friction_factor = 0x10000, s.rear_friction_factor = 0x10000;
    s.half_length = 0x22000, s.half_width = 0xe000;
    s.steer_assist = 0x1000, s.steer_rate = 8, s.steer_rate_base = 0x18000, s.steer_rate_speed = 0x300, s.steer_fast_shift = 1, s.steer_slow_shift = 1;
    s.lateral_accel_cutoff = 0xa0000, s.force_scale_copy = 0x10000, s.force_scale_copy_inverse = 0x10000, s.force_scale = 256, s.thrust_to_acc_factor = 256;
    s.throttle_up = 0x30, s.throttle_down = 0x40, s.brake_up = 0x20, s.brake_up_hard = 0x20, s.brake_down = 0x40, s.brake_down_hard = 0x40;
    s.shift_ticks = 8, s.rpm_fall = 80, s.rpm_rise = 0x2000, s.rpm_drop = 150, s.rpm_catch_up = 150, s.engine_brake = 0x80;
    for (int i = 0; i < 512; ++i) s.grip_front[i] = s.grip_rear[i] = (uint8_t)(i < 24 ? 20 + i * 5 : 140);
    int32_t sum = 0;
    for (size_t i = 0; i < 0x758; ++i) sum += ((const uint8_t *)&s)[i];
    s.checksum = sum;
    specs = s;
}

/* the computer's figures of each car: a little quicker the later it is on the list */
static void make_pdns(void)
{
    static const int32_t GEARS_TOP[CAR_PDN_FACTORS] = { 15 << 16, 25 << 16, 35 << 16, 45 << 16, 60 << 16, 80 << 16 };
    for (int c = 0; c < RACE_PLAYERS; ++c) {
        CarPdn *p = &pdns[c];
        memset(p, 0, sizeof *p);
        p->extents[0] = 0xe000, p->extents[1] = 0xa000, p->extents[2] = 0x22000;
        p->bend_tolerance = 0x400000;
        p->ai_top_speed = 0x10000 + c * 0x400;
        for (int i = 0; i < CAR_PDN_SPEEDS; ++i) p->speeds[i] = 0x8000 - i * 0x100 + c * 0x80;
        memcpy(p->factors, GEARS_TOP, sizeof GEARS_TOP);
        p->rev_limit = 7000 << 16;
    }
}

/* the nine invented drivers: each a touch different, with a catch-up band (faster far behind, slower far ahead) */
static void make_drivers(void)
{
    memset(AI_DRIVER_DATA, 0, sizeof AI_DRIVER_DATA);
    for (int i = 0; i < AI_DRIVER_LETTERS; ++i) AI_DRIVER_DATA[i] = (uint8_t)('A' + i % AI_DRIVER_PROFILES);
    for (int d = 0; d < AI_DRIVER_PROFILES; ++d) {
        DriverProfile p;
        memset(&p, 0, sizeof p);
        for (int g = 0; g < 21; ++g) p.pace_by_gap[g] = 0x11800 - g * 0x300 + d * 0x100;
        p.mass_scale = 0x10000, p.bend_scale = 0x10000 - d * 0x200;
        p.block_reach = 30, p.block_gap = 0x10000;
        p.lane_speed_limit = 0x30000, p.lane_speed_rate = 0x2000, p.oncoming_reach = 20;
        for (int k = 0; k < 4; ++k) p.lane_bias[k] = (k - 2) * 0x2000;
        p.reset_odds = 0x800;
        memcpy(AI_DRIVER_DATA + AI_DRIVER_LETTERS + d * AI_DRIVER_PROFILE_SIZE, &p, sizeof p);
    }
}

/* a road of two lanes each way with a right bend and a left one, walls past its edges, and its speed limits */
static int make_track(void)
{
    static TrackGenNode nodes[COUNT];
    double heading = 0, x = 0, z = 0;
    for (int i = 0; i < COUNT; ++i) {
        if (i > 200 && i <= 300) heading += BEND / 100.0;
        if (i > 500 && i <= 600) heading -= BEND / 100.0;
        memset(&nodes[i], 0, sizeof nodes[i]);
        nodes[i].width = WIDTH, nodes[i].heading = heading < 0 ? heading + 0x4000 : heading;
        nodes[i].position[0] = (int32_t)lrint(x), nodes[i].position[2] = (int32_t)lrint(z);
        nodes[i].lanes = TRACK_GEN_LANES_1_2;
        for (int side = 0; side < 2; ++side) nodes[i].side[side].has = TRACK_GEN_SIDE_BARRIER, nodes[i].side[side].barrier = 32;
        x += sin(heading * 6.283185307179586 / 0x4000) * TRACK_GEN_NODE_LENGTH;
        z += cos(heading * 6.283185307179586 / 0x4000) * TRACK_GEN_NODE_LENGTH;
    }
    uint8_t *tmpl = NULL;
    size_t tsize = 0, len = 0;
    ExchangeError err = { 0 };
    const int ok = track_template_generic(&tmpl, &tsize, &err) && track_generate_nodes_turned(nodes, COUNT, tmpl, tsize, &tri_bytes, &len, &err) &&
                   len >= SPEED_TABLE + 3 * SEGMENTS;
    free(tmpl);
    if (!ok) return 0;
    for (int s = 0; s < SEGMENTS; ++s) {
        uint8_t *limit = tri_bytes + SPEED_TABLE + 3 * s;
        limit[0] = 40, limit[1] = 40, limit[2] = 55;   /* the racers' pace, unused, the traffic cap: m/s */
    }
    return tri_open(&tri, tri_bytes, len) == TRI_OK;
}

static void no_pad_read(void *ctx, int32_t player, int16_t stand_in) { (void)ctx, (void)player, (void)stand_in; }

static uint32_t word_of(int keys)
{
    static const int32_t CODES[INPUT_KEY_CODES] = { 0x4b, 0x4d, 0x48, 0x50, 0x1e, 0x2c, 0x39, 0x23, 0x2e, 0 };
    static ControlSetup controls[RACE_PLAYERS];
    static RaceEntry entries[RACE_PLAYERS];
    static int16_t stand_in[RACE_PLAYERS];
    static InputPad pad;
    static MouseSteerWords mouse;
    uint8_t held[256] = { 0 };
    held[CODES[2]] = (keys & K_GAS) != 0;
    const InputReadOps ops = { .pad_read = no_pad_read };
    const InputReadInputs in = { held, CODES, stand_in, controls, entries, 0, 0, 0, 0 };
    return input_read(&ops, &pad, &mouse, &in);
}

static void start(void)
{
    RaceField field;
    memset(&field, 0, sizeof field);
    field.racers = 1 + RIVALS, field.race_type = 2, field.seed = 1234;
    for (int c = 0; c < 1 + RIVALS; ++c) {
        snprintf(field.entries[c].name, sizeof field.entries[c].name, "Car%d", c);
        field.entries[c].car = c, field.entries[c].automatic = 1;
        field.pdns[c] = &pdns[c];
    }
    CarSpecs copy = specs;
    memset(&sim, 0, sizeof sim);   /* nothing kept from the scene before */
    race_sim_start_field(&sim, &tri, "OWN", &copy, &field, 1, 0);
    sim.race.cars[0]->transmission = 3, sim.race.cars[0]->gear = 0, sim.race.cars[0]->engaged = 1;
}

static void mix(uint32_t *hash, int32_t value)
{
    for (int i = 0; i < 4; ++i) *hash = (*hash ^ (uint8_t)((uint32_t)value >> (8 * i))) * 16777619u;
}

/* `ticks` of the race with the player's gas down or not; the fingerprint of every rival on every tick */
static uint32_t run(int ticks, int keys)
{
    uint32_t hash = 2166136261u;
    for (int t = 0; t < ticks; ++t) {
        race_sim_tick(&sim, word_of(keys));
        for (int i = 1; i < sim.race.car_count; ++i) {
            const Car *c = sim.race.cars[i];
            const int32_t state[] = { c->x, c->y, c->z, c->yaw, c->ai_speed, c->ai_target_speed, c->ai_target_lateral, c->road_lateral, c->rpm,
                                      c->coast_timer, c->node, c->progress, c->physics };
            for (size_t k = 0; k < sizeof state / sizeof *state; ++k) mix(&hash, state[k]);
        }
    }
    return hash;
}

static void pinned(const char *scene, uint32_t got, uint32_t want)
{
    if (getenv("TNFS_PRINT") != NULL) printf("%s 0x%08x\n", scene, got);
    CHECK_EQ_INT((int)got, (int)want);
    if (got != want) fprintf(stderr, "%s: the '96 rivals changed (0x%08x)\n", scene, got);
}

/* the numbers of the rivals in our source: shift pause and pace of the eight cars, the computer's settings */
static void test_tables(void)
{
    static const int32_t COAST[8] = { 3, 3, 4, 5, 4, 5, 4, 3 };
    static const int32_t PACE[8] = { 60293, 65536, 60948, 60948, 65536, 62259, 58982, 58982 };
    for (int c = 0; c < 8; ++c) {
        CHECK_EQ_INT(ai_coast_ticks(c), COAST[c]);
        CHECK_EQ_INT(ai_model_pace(c), PACE[c]);
    }
    int32_t params[107];
    ai_default_params(params);
    uint32_t hash = 2166136261u;
    for (int i = 0; i < 107; ++i) mix(&hash, params[i]);
    pinned("settings", hash, 0x7cb97cf8);
}

/* the race: pulling away from the grid, through both bends, the player standing and then driving after them */
static void test_race(void)
{
    start();
    const int32_t grid_z = sim.race.cars[1]->z;
    pinned("grid and first bend", run(900, 0), 0xefbee64e);
    for (int i = 1; i <= RIVALS; ++i) CHECK(sim.race.cars[i]->z > grid_z && sim.race.cars[i]->node > 100);
    pinned("player behind", run(900, K_GAS), 0x84151394);
    pinned("second bend", run(1200, K_GAS), 0xcbc8c476);
}

/* catch-up: the same rival, the same spot, wants to go faster far behind the first car than far ahead of it */
static void test_catch_up(void)
{
    start();
    run(600, K_GAS);
    Car *rival = sim.race.cars[1], *first = sim.race.cars[0];
    rival->progress = 400, first->progress = 400 + 150;
    const int32_t behind = ai_target_pace(rival, &sim.race);
    first->progress = 400;
    const int32_t level = ai_target_pace(rival, &sim.race);
    first->progress = 400 - 150;
    const int32_t ahead = ai_target_pace(rival, &sim.race);
    CHECK(behind > level && level > ahead && ahead > 0);
    pinned("behind", (uint32_t)behind, 0x005995c0);
    pinned("level", (uint32_t)level, 0x00280b40);
    pinned("ahead", (uint32_t)ahead, 0x00152d68);
}

/* blocking: a rival just ahead of the player leans into the player's lane only past progress 134, whatever the node */
static int32_t lean(int32_t progress, int32_t node)
{
    Car *rival = sim.race.cars[1], *me = sim.race.cars[0];
    rival->node = me->node + 3, rival->progress = progress;
    int32_t wish[3] = { 0, 0, 0 };
    ai_watch_humans(rival, &sim.race, 4, wish, node, progress);
    return wish[0] + wish[1] + wish[2];
}

static void test_blocking(void)
{
    start();
    run(200, K_GAS);
    Car *rival = sim.race.cars[1];
    rival->z = sim.race.cars[0]->z + (20 << 16);
    const int32_t node = sim.race.cars[0]->node + 3;
    CHECK_EQ_INT(lean(134, node), 0);
    CHECK_EQ_INT(lean(135, node), 7 << 16);
}

/* bends: a driver's two bend figures (bytes +0x71 and +0x75) change nothing in '96 */
static void test_bend_figures_unused(void)
{
    make_drivers();
    start();
    const uint32_t plain = run(1800, 0);
    for (int d = 0; d < AI_DRIVER_PROFILES; ++d) {
        uint8_t *p = AI_DRIVER_DATA + AI_DRIVER_LETTERS + d * AI_DRIVER_PROFILE_SIZE;
        memset(p + 0x71, 0x7f, 8);
    }
    start();
    CHECK_EQ_INT((int)run(1800, 0), (int)plain);
    make_drivers();
}

/* grid lanes: early in the race (under progress 100) every rival keeps the side of the road it started on; later they spread */
static int on_start_side(const int32_t *grid_x)
{
    int kept = 0;
    for (int i = 1; i <= RIVALS; ++i) kept += (sim.race.cars[i]->ai_target_lateral < 0) == (grid_x[i] < 0);
    return kept;
}

static void test_grid_lanes(void)
{
    start();
    int32_t grid_x[RIVALS + 1];
    run(1, 0);
    for (int i = 1; i <= RIVALS; ++i) grid_x[i] = sim.race.cars[i]->road_lateral;
    run(359, 0);
    for (int i = 1; i <= RIVALS; ++i) CHECK(sim.race.cars[i]->progress < 100);
    CHECK_EQ_INT(on_start_side(grid_x), RIVALS);
    run(240, 0);
    CHECK(on_start_side(grid_x) < RIVALS);
}

int main(void)
{
    make_specs();
    make_pdns();
    make_drivers();
    if (!make_track()) { CHECK(0); return TEST_REPORT(); }
    test_tables();
    test_race();
    test_catch_up();
    test_blocking();
    test_bend_figures_unused();
    test_grid_lanes();
    free(tri_bytes);
    return TEST_REPORT();
}
