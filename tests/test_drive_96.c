/* The driving as it is, fixed step by step: a change that adds other driving rules must leave these numbers as they are. Everything is our own: a generated road, invented
 * car figures, invented drivers and key scripts; nothing from a CD, so it runs everywhere. Each scene checks what a player would notice and then a fingerprint of the
 * car's state on every tick. A fingerprint that changes means the car drives differently; print the new ones with TNFS_PRINT=1 only for an intended change. */
#include "formats/track_gen.h"
#include "formats/track_template.h"
#include "formats/tri.h"
#include "game/platform/platform.h"
#include "game/race/input_read.h"
#include "game/race/input_setup.h"
#include "game/race/race_sim.h"
#include "test.h"

#include <stdlib.h>
#include <string.h>

/* input_read reaches the platform's files; the test has none */
uint8_t *platform_read_user_file(const char *name, size_t *size) { (void)name, (void)size; return NULL; }
bool platform_write_user_file(const char *name, const uint8_t *data, size_t size) { (void)name, (void)data, (void)size; return false; }
void platform_free_file(uint8_t *data) { (void)data; }

enum {
    SEGMENTS = 250, COUNT = SEGMENTS * 4 + 1, STEP = 300000, WIDTH = 40,
    K_LEFT = 1, K_RIGHT = 2, K_GAS = 4, K_BRAKE = 8
};

typedef struct { int ticks, keys; } Phase;

static RaceSim sim;
static CarSpecs specs;
static uint8_t *tri_bytes;
static Tri tri;
static int wall_ticks;   /* ticks of the scene spent against a wall */
static bool crashed;

/* a car nobody sells: 1.3 t, five gears, a flat torque curve */
static void make_specs(void)
{
    CarSpecs s;
    memset(&s, 0, sizeof s);
    s.mass_front = 0x8000, s.mass_rear = 0x8000, s.mass_total = 0x10000, s.inverse_mass_front = 0x20000, s.inverse_mass_rear = 0x20000;
    s.mass = 0x10000;   /* the loads and forces are accelerations: a mass of one */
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

/* a straight, flat road with walls past its edges, of the given kind */
static int make_track(int wall)
{
    static TrackGenNode nodes[COUNT];
    for (int i = 0; i < COUNT; ++i) {
        nodes[i].width = WIDTH;
        nodes[i].position[2] = i * STEP;
        for (int side = 0; side < 2; ++side) nodes[i].side[side].has = TRACK_GEN_SIDE_BARRIER | TRACK_GEN_SIDE_WALL, nodes[i].side[side].barrier = 32, nodes[i].side[side].wall = (uint8_t)wall;
    }
    uint8_t *tmpl = NULL;
    size_t tsize = 0, len = 0;
    ExchangeError err = { 0 };
    const int ok = track_template_generic(&tmpl, &tsize, &err) && track_generate_nodes(nodes, COUNT, tmpl, tsize, &tri_bytes, &len, &err) && tri_open(&tri, tri_bytes, len) == TRI_OK;
    free(tmpl);
    return ok;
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
    held[CODES[0]] = (keys & K_LEFT) != 0, held[CODES[1]] = (keys & K_RIGHT) != 0, held[CODES[2]] = (keys & K_GAS) != 0, held[CODES[3]] = (keys & K_BRAKE) != 0;
    const InputReadOps ops = { .pad_read = no_pad_read };
    const InputReadInputs in = { held, CODES, stand_in, controls, entries, 0, 0, 0, 0 };
    return input_read(&ops, &pad, &mouse, &in);
}

static void start(void)
{
    RaceEntry entry;
    memset(&entry, 0, sizeof entry);
    snprintf(entry.name, sizeof entry.name, "Test");
    entry.automatic = 1;
    CarSpecs copy = specs;
    race_sim_start(&sim, &tri, "OWN", &copy, &entry, 1, 0);
    sim.race.cars[0]->transmission = 3, sim.race.cars[0]->gear = 0, sim.race.cars[0]->engaged = 1;   /* drive, first gear in: the countdown leaves an automatic there, this race has none */
    for (int t = 0; t < 128; ++t) race_sim_tick(&sim, word_of(0));   /* the first ticks take no pedal */
    wall_ticks = 0, crashed = false;
}

static const Car *me(void) { return sim.race.cars[0]; }

static void mix(uint32_t *hash, int32_t value)
{
    for (int i = 0; i < 4; ++i) *hash = (*hash ^ (uint8_t)((uint32_t)value >> (8 * i))) * 16777619u;
}

/* runs the phases and returns the fingerprint of every tick of them */
static uint32_t run(const Phase *phases, int count)
{
    uint32_t hash = 2166136261u;
    for (int p = 0; p < count; ++p)
        for (int t = 0; t < phases[p].ticks; ++t) {
            race_sim_tick(&sim, word_of(phases[p].keys));
            const Car *c = me();
            wall_ticks += sim.race.port_scrape[0] != 0, crashed |= c->physics == 4;
            const int32_t state[] = { c->x, c->y, c->z, c->velocity_x, c->velocity_y, c->velocity_z, c->yaw, c->yaw_rate, c->steer, c->rpm, c->gear, c->speed,
                                      c->brake, c->throttle, c->physics };
            for (size_t i = 0; i < sizeof state / sizeof *state; ++i) mix(&hash, state[i]);
        }
    return hash;
}

static void pinned(const char *scene, uint32_t got, uint32_t want)
{
    if (getenv("TNFS_PRINT") != NULL) printf("%s 0x%08x  z %d x %d speed %d steer %d brake %d physics %d wall %d crashed %d\n", scene, got, me()->z, me()->x, me()->speed, me()->steer, me()->brake, me()->physics, wall_ticks, crashed);
    CHECK_EQ_INT((int)got, (int)want);
    if (got != want) fprintf(stderr, "%s: the driving changed (0x%08x)\n", scene, got);
}

int main(void)
{
    make_specs();
    if (!make_track(TRACK_GEN_WALL_HARD)) { CHECK(0); return TEST_REPORT(); }

    /* pulling away, then the brakes to a stop (a full brake locks the wheels) */
    start();
    static const Phase PULL[] = { { 300, K_GAS } };
    const uint32_t pull = run(PULL, 1);
    const int32_t top = me()->speed;
    CHECK(top > 20 << 16);
    pinned("pull", pull, 0xbc4b696e);
    static const Phase STOP[] = { { 150, K_BRAKE } };
    const uint32_t stop = run(STOP, 1);
    CHECK(me()->speed < top / 2);
    pinned("brake", stop, 0xfaa62bde);

    /* steering at a crawl, with and without the brake */
    start();
    static const Phase CRAWL[] = { { 40, K_GAS }, { 20, K_GAS | K_LEFT }, { 20, K_RIGHT }, { 10, K_RIGHT | K_BRAKE } };
    const int32_t lane = me()->x;
    const uint32_t crawl = run(CRAWL, 4);
    CHECK(me()->x != lane);
    pinned("crawl", crawl, 0x1bc4738a);

    /* coasting slowly: the car loses speed by itself */
    start();
    static const Phase ROLL[] = { { 60, K_GAS } };
    run(ROLL, 1);
    const int32_t before = me()->speed;
    static const Phase COAST[] = { { 200, 0 } };
    const uint32_t coast = run(COAST, 1);
    CHECK(me()->speed < before);
    pinned("coast", coast, 0xe6aa8f8e);

    /* a turn at speed and letting go: what the road pulls back */
    start();
    static const Phase SLIDE[] = { { 220, K_GAS }, { 8, K_GAS | K_LEFT }, { 60, K_GAS } };
    pinned("slide", run(SLIDE, 3), 0x8ea8887a);

    /* into the wall at a shallow angle, then square and fast, against both kinds of wall */
    static const Phase GRAZE[] = { { 100, K_GAS }, { 40, K_GAS | K_LEFT }, { 60, K_GAS } };
    static const Phase RUN_UP[] = { { 350, K_GAS } };
    static const Phase HIT[] = { { 60, K_GAS | K_RIGHT } };
    static const Phase AFTER[] = { { 500, 0 } };
    static const struct { int kind; const char *graze, *hit, *after; uint32_t want[3]; } WALLS[] = {
        { TRACK_GEN_WALL_HARD, "hard graze", "hard hit", "hard after", { 0x4bc564f0, 0x7ba9210f, 0x5b297caf } },
        { TRACK_GEN_WALL_SOFT, "soft graze", "soft hit", "soft after", { 0xcbbf2753, 0xbcea5ce0, 0x45c62b1e } },
    };
    for (int w = 0; w < 2; ++w) {
        free(tri_bytes);
        if (!make_track(WALLS[w].kind)) { CHECK(0); return TEST_REPORT(); }
        start();
        const uint32_t graze = run(GRAZE, 3);
        CHECK((wall_ticks > 0) == (WALLS[w].kind == TRACK_GEN_WALL_HARD));   /* only a hard wall holds a car against it */
        pinned(WALLS[w].graze, graze, WALLS[w].want[0]);
        start();
        run(RUN_UP, 1);
        const int32_t fast = me()->speed;
        const uint32_t hit = run(HIT, 1);
        CHECK((wall_ticks > 0) == (WALLS[w].kind == TRACK_GEN_WALL_HARD));   /* only a hard wall holds a car against it */
        CHECK(me()->speed < fast);
        pinned(WALLS[w].hit, hit, WALLS[w].want[1]);
        pinned(WALLS[w].after, run(AFTER, 1), WALLS[w].want[2]);
    }

    free(tri_bytes);
    return TEST_REPORT();
}
