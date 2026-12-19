/* port (wheel fine steering): a wheel's steering position reaches the car in proportion (RaceState.fine_steer), not through the 6 bit
 * word's 33 steps; keys and a pad steer exactly as before (the first two tests pin their cars' steering after ten ticks). */
#include "game/race/car_control.h"
#include "game/race/fine_queue.h"
#include "game/race/race_state.h"
#include "game/sys/control_map.h"
#include "game/sys/port_controls.h"
#include "formats/tri.h"
#include "game/sys/analog_steer.h"
#include "test.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

/* port_controls.c, which the defaults come from, reaches the platform's files; the test has none */
uint8_t *platform_read_user_file(const char *name, size_t *size) { (void)name, (void)size; return NULL; }
bool platform_write_user_file(const char *name, const uint8_t *data, size_t size)
{
    (void)name, (void)data, (void)size;
    return false;
}
void platform_free_file(uint8_t *data) { free(data); }

static RaceState race;
static Car car;
static CarSpecs specs;
static Tri tri;
static uint8_t track[0x98c + 36 * 4];

static void setup(void)
{
    memset(&race, 0, sizeof race);
    memset(&car, 0, sizeof car);
    memset(&specs, 0, sizeof specs);
    tri.data = track, tri.size = sizeof track, tri.node_count = 3, tri.ring_nodes = 4;
    race.tri = &tri;
    race.cars[0] = &car;
    car.player = 0;
    race.circuit = 1, race.laps = 3, car.lap = 1;   /* a lap in progress: no start or finish autopilot over the steering */
    car.local_velocity_z = 0x100000;
    specs.steer_rate = 1, specs.steer_rate_base = 0x2000, specs.steer_fast_shift = 1, specs.steer_slow_shift = 1;
}

static uint32_t word(uint32_t steer) { return steer | 0x1eu << 6; }

static int32_t steer_after(uint32_t input, int ticks)
{
    for (int i = 0; i < ticks; i++) {
        race.inputs[0] = input;
        car_player_control(&car, &specs, &race);
    }
    return car.steer;
}

static void test_keys_and_a_pad_are_unchanged(void)
{
    int32_t k[3], p[3];
    setup();
    for (int i = 0; i < 3; i++) k[i] = steer_after(word(0x3c), i == 0 ? 1 : 3);
    setup();
    race.port_analog_pad = 1;
    for (int i = 0; i < 3; i++) p[i] = steer_after(word(0x22), i == 0 ? 1 : 3);
    CHECK_EQ_INT(k[0], 4096);
    CHECK_EQ_INT(k[1], 16384);
    CHECK_EQ_INT(k[2], 28672);   /* pinned from main before the change */
    CHECK_EQ_INT(p[0], 65536);
    CHECK_EQ_INT(p[1], 65536);
    CHECK_EQ_INT(p[2], 65536);
}

/* a fine value set for a player that is not a wheel's (fine_on 0) is ignored: the same car as keys */
static void test_fine_off_is_ignored(void)
{
    setup();
    race.port_fine_steer[0] = 12000;
    CHECK_EQ_INT(steer_after(word(0x3c), 1), 4096);
}

/* a wheel's value: the lock in proportion to the turn, a degree of it already moves the car; the word's centre is not a dead zone */
static void test_fine_steers_in_proportion(void)
{
    setup();
    race.port_fine_on[0] = 1;
    race.port_fine_steer[0] = 100;      /* about 0.3 % of the lock */
    CHECK_EQ_INT(steer_after(word(0x20), 1), (int32_t)((int64_t)100 * ANALOG_STEER_FULL / 32768));
    race.port_fine_steer[0] = -32767;   /* the end stop, to the left */
    CHECK_EQ_INT(steer_after(word(0x20), 1), -(int32_t)((int64_t)32767 * ANALOG_STEER_FULL / 32768));
    race.port_fine_steer[0] = 0;
    CHECK_EQ_INT(steer_after(word(0x3c), 1), 0);   /* the word's keys do not count for a wheel's player */
    race.port_fine_steer[0] = 16384;
    CHECK_EQ_INT(steer_after(word(0x20), 1) * 2, ANALOG_STEER_FULL);   /* half the turn, half the lock */
}

/* the path the player takes: a wheel turned a hair (inside the word's first step) reaches the car through control_map, the queue and the race, where its word is the centre */
static void test_a_wheel_turned_a_hair_steers_the_car(void)
{
    PortControls c = port_controls_defaults();
    RawPad wheel;
    memset(&wheel, 0, sizeof wheel);
    wheel.buttons = 12, wheel.axes = 4, wheel.wheel = 1;
    wheel.axis[0] = 300;
    const VirtualPad v = control_map_apply(&c, &wheel);
    CHECK(v.fine > 0);
    setup();
    static FineQueue queue;
    static InputQueue input;
    fine_queue_clear(&queue);
    memset(&input, 0, sizeof input);
    input.clock = 1;
    fine_queue_put(&queue, 0, &input, v.fine, 0);
    fine_queue_apply(&race, 0, fine_queue_take(&queue, 0, 0));
    CHECK(steer_after(word(0x20), 1) > 0);   /* the word is the centre: the keys' and a pad's steering would stay 0 */
    CHECK_EQ_INT(fine_queue_take(&queue, 0, 0), FINE_NONE);
}

int main(void)
{
    test_keys_and_a_pad_are_unchanged();
    test_fine_off_is_ignored();
    test_fine_steers_in_proportion();
    test_a_wheel_turned_a_hair_steers_the_car();
    return TEST_REPORT();
}
