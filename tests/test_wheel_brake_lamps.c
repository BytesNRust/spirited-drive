/* A wheel's brake pedal on a mapped axis (gas=axis1@32767, brake=axis2@32767: both rest at the top of their travel) reaches the brake lamps:
 * control_map -> joy_pad_read -> input_read's pedal word -> car_control's analog pedals -> Car.brake past the lamps' threshold.
 * The gas released and the brake a little way down (~18% of the travel) must light them, in the exe's sum mode and in the brake-over-gas one;
 * the pedal at rest must not; the brake key keeps lighting them as it did.
 *   test_wheel_brake_lamps SIMDATA_DIR */
#include "core/formats/lamp_emissive.h"
#include "formats/tri.h"
#include "game/platform/platform.h"
#include "game/race/car_body.h"
#include "game/race/car_load.h"
#include "game/race/input_read.h"
#include "game/race/input_setup.h"
#include "game/race/race_sim.h"
#include "game/sys/control_map.h"
#include "game/sys/joy_calibrate.h"
#include "game/sys/joy_pad.h"
#include "game/sys/port_controls.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

uint8_t *platform_read_user_file(const char *name, size_t *size) { (void)name, (void)size; return NULL; }
bool platform_write_user_file(const char *name, const uint8_t *data, size_t size)
{
    (void)name, (void)data, (void)size;
    return false;
}
void platform_free_file(uint8_t *data) { (void)data; }

/* the owner's wheel profile, as its controls.cfg has it (the pedals at their defaults) */
static const char CFG[] = "steer_left=axis0-@300\nsteer_right=axis0+@300\ngas=axis1@32767\nbrake=axis2@32767\nhandbrake=button2\n"
                          "gas_deadzone=0\ngas_endstop=100\ngas_linearity=100\ngas_invert=0\nbrake_deadzone=0\nbrake_endstop=100\nbrake_linearity=100\nbrake_invert=0\n";

enum { SC_DOWN = 0x50, TICKS = 220, BRAKE_FROM = 150, SC_UP = 0x48, SINGLE_RACE = 2, SEED = 0x2468ace };

static RaceSim sim;
static CarPdn pdns[RACE_PLAYERS];
static PortControls profile;
static JoyState joy;
static JoyStart start;
static int32_t the_axis[JOY_AXES];
static int raw_gas = 32767, raw_brake = 32767;   /* the wheel's axes, -32768..32767; 32767 released */
static int32_t brake_key;

static int32_t read_axes(void *ctx, int32_t dev, uint32_t *buttons, int32_t axes[JOY_AXES])
{
    (void)ctx, (void)dev;
    *buttons = 0;
    memcpy(axes, the_axis, sizeof the_axis);
    return 1;
}

static void no_pad_read(void *ctx, int32_t player, int16_t stand_in) { (void)ctx, (void)player, (void)stand_in; }

/* the wheel as the platform reports it, through the map and the pad read, into the InputPad input_read takes */
static void wheel_pad_read(void *ctx, int32_t player, int16_t stand_in)
{
    (void)player, (void)stand_in;
    RawPad r;
    memset(&r, 0, sizeof r);
    r.buttons = 14, r.axes = 4, r.wheel = 1;
    r.axis[0] = 0, r.axis[1] = (short)raw_gas, r.axis[2] = (short)raw_brake, r.axis[3] = 32767;
    const VirtualPad v = control_map_apply(&profile, &r);
    for (int k = 0; k < JOY_AXES; k++) the_axis[k] = v.axis[k];
    joy_pad_read(&joy, &start, &(JoyOps){ NULL, read_axes, NULL });
    InputPad *pad = ctx;
    pad->x = joy.pad_x, pad->y = joy.pad_y, pad->buttons = 0;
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

static void setup_joy(int brake_wins)
{
    memset(&joy, 0, sizeof joy);
    joy.x_min = joy.y_min = joy.z_min = joy.r_min = 0;
    joy.x_max = joy.y_max = joy.z_max = joy.r_max = 0xffff;
    joy.x_mid = joy.y_mid = 0x8000;
    joy.z_mid = 0xffff;
    joy.upright = 1;
    for (int k = 0; k < JOY_AXES; k++) joy.axis_on[k] = 1, joy.axis_slot[k] = (uint8_t)(1 << k);
    joy_calibrate(&joy, 1);
    memset(&start, 0, sizeof start);
    start.present = 1;
    start.has_axis[0] = start.has_axis[1] = start.has_axis[2] = start.has_axis[3] = 1;
    start.brake_wins = brake_wins;
}

/* a race from the line: the gas key to BRAKE_FROM, then the brake (the wheel's pedal, or the key) with the gas released; the highest brake the car shows after it */
static int max_brake(int use_wheel, int braking, const RaceField *field, const Tri *tri, const CarSpecs *specs, const int32_t *codes)
{
    static ControlSetup controls[RACE_PLAYERS];
    static RaceEntry entries[RACE_PLAYERS];
    int16_t stand_in[RACE_PLAYERS] = { 0 };
    int best = 0;
    race_sim_start_field(&sim, tri, "TR1", specs, field, 2, 0);
    for (int t = 0; t < TICKS; t++) {
        uint8_t keys[256] = { 0 };
        keys[SC_UP] = t < BRAKE_FROM;
        keys[SC_DOWN] = brake_key != 0 && t >= BRAKE_FROM;
        if (t < BRAKE_FROM) raw_brake = 32767;
        else raw_brake = braking;
        InputPad pad = { 0 };
        MouseSteerWords mouse = { 0 };
        const InputReadOps ops = { &pad, use_wheel ? wheel_pad_read : no_pad_read, { 0 } };
        const InputReadInputs in = { keys, codes, stand_in, controls, entries, 0, 0, use_wheel, 1 };
        race_sim_tick(&sim, input_read(&ops, &pad, &mouse, &in));
        const Car *car = sim.race.cars[0];
        if (t >= BRAKE_FROM + 4 && car->brake > best) best = car->brake;
    }
    return best;
}

static int failures;
#define CHECK(c, ...) do { if (!(c)) { failures++; printf("FAIL line %d: ", __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

int main(int argc, char **argv)
{
    if (argc < 2) {
        fprintf(stderr, "usage: test_wheel_brake_lamps SIMDATA_DIR\n");
        return 2;
    }
    char path[512];
    snprintf(path, sizeof path, "%s/MISC/TR1.TRI", argv[1]);
    size_t size = 0;
    uint8_t *tri_file = read_file(path, &size);
    Tri tri;
    if (tri_file == NULL || tri_open(&tri, tri_file, size) != TRI_OK) {
        fprintf(stderr, "test_wheel_brake_lamps: cannot open %s\n", path);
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
    field.port_analog_pad = 1;
    for (int i = 0; i < RACE_PLAYERS; i++) {
        snprintf(field.entries[i].name, sizeof field.entries[i].name, "Car%d", i);
        field.entries[i].car = i;
        field.entries[i].automatic = 1;
        snprintf(path, sizeof path, "%s/CARFAMS/%s.PDN", argv[1], car_model_names[i]);
        uint8_t *f = read_file(path, &size);
        const int ok = f != NULL && car_pdn_read(&pdns[i], f, size);
        free(f);
        if (!ok) {
            fprintf(stderr, "test_wheel_brake_lamps: cannot read %s\n", path);
            free(tri_file);
            return 1;
        }
        field.pdns[i] = &pdns[i];
    }
    profile = port_controls_parse(CFG, sizeof CFG - 1);
    profile.custom = 1;
    int32_t codes[INPUT_KEY_CODES] = { 0x4b, 0x4d, 0x48, SC_DOWN, 0x1e, 0x2c, 0x39, 0x23, 0x2e, 0 };

    for (int wins = 0; wins < 2; wins++) {
        setup_joy(wins);
        const int rest = max_brake(1, 32767, &field, &tri, &specs, codes);
        CHECK(rest <= LAMP_BRAKE_ON, "brake_wins %d: pedals at rest, brake %d", wins, rest);
        const int light = max_brake(1, 32767 - 12000, &field, &tri, &specs, codes);
        CHECK(light > LAMP_BRAKE_ON, "brake_wins %d: brake pedal 18%% down, gas released: brake %d, lamps need > %d", wins, light, LAMP_BRAKE_ON);
        const int full = max_brake(1, -32768, &field, &tri, &specs, codes);
        CHECK(full > light, "brake_wins %d: full brake %d not above 18%% (%d)", wins, full, light);
    }
    brake_key = 1;
    const int key = max_brake(0, 32767, &field, &tri, &specs, codes);
    CHECK(key > LAMP_BRAKE_ON, "the brake key: brake %d", key);
    free(tri_file);
    if (failures == 0) printf("wheel brake lamps: ok\n");
    return failures != 0;
}
