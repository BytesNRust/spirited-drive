/* A wheel's modern forces (wheel_forces.h): the aligning torque from the front axle's sideways force, light as the front
 * tyres let go and none at standstill; the centring by speed; the smoothing between ticks. And the flow: the followed
 * car's torque reaches the sounds' torque op through race_send_force, the physics keeping the front axle's force. */
#include "game/race/race_camera.h"
#include "game/race/race_forces.h"
#include "game/race/wheel_forces.h"
#include "test.h"

#include <stdlib.h>
#include <string.h>

enum { FORCE = 0x40000, FAST = 0x300000, SLOW = 0x20000, GRIP_LOST = 0x800000 };

static void test_the_torque_follows_the_side_of_the_force(void)
{
    const int32_t left = wheel_torque(FORCE, FAST, 0), right = wheel_torque(-FORCE, FAST, 0);
    CHECK(left != 0);
    CHECK_EQ_INT(left, -right);
    CHECK(left > 0);   /* the legacy sign: the sideways force's own, Invert FFB turns it */
}

static void test_no_torque_at_standstill(void)
{
    CHECK_EQ_INT(wheel_torque(FORCE, 0, 0), 0);
    CHECK(abs(wheel_torque(FORCE, SLOW, 0)) < abs(wheel_torque(FORCE, FAST, 0)));
}

static void test_the_torque_falls_as_the_front_tyres_let_go(void)
{
    int32_t was = wheel_torque(FORCE, FAST, 0);
    for (int32_t skid = 0x100000; skid <= GRIP_LOST; skid += 0x100000) {
        const int32_t now = wheel_torque(FORCE, FAST, skid);
        CHECK(now <= was);
        was = now;
    }
    CHECK(wheel_torque(FORCE, FAST, GRIP_LOST) < wheel_torque(FORCE, FAST, 0) / 2);
    CHECK(wheel_torque(FORCE, FAST, GRIP_LOST) > 0);   /* light, not gone */
}

static void test_the_torque_never_passes_100(void)
{
    CHECK_EQ_INT(wheel_torque(0x7fffffff, 0x7fffffff, 0), 100);
    CHECK_EQ_INT(wheel_torque(-0x7fffffff, 0x7fffffff, 0), -100);
}

static void test_the_centring_grows_with_speed(void)
{
    CHECK_EQ_INT(wheel_centring(0), 0);
    CHECK(wheel_centring(SLOW) > 0);
    CHECK(wheel_centring(FAST) > wheel_centring(SLOW));
    CHECK(wheel_centring(0x7fffffff) <= 100);
}

static void test_the_smoothing_reaches_the_target_without_overshoot(void)
{
    int32_t state = 0;
    for (int i = 0; i < 12; i++) {
        const int32_t out = wheel_smooth(&state, 80);
        CHECK(out >= 0 && out <= 80);
    }
    CHECK_EQ_INT(state, 80);
    for (int i = 0; i < 12; i++) wheel_smooth(&state, -40);
    CHECK_EQ_INT(state, -40);
}

static void test_the_spring_yields_only_on_one_slot_devices(void)
{
    CHECK_EQ_INT(wheel_spring_coeff(0, 0, 0), 0);
    CHECK_EQ_INT(wheel_spring_coeff(100, 0, 0), 0x3000);
    CHECK_EQ_INT(wheel_spring_coeff(50, 0, 1), 0x1800);        /* no end stop: the centring plays, on any device */
    CHECK_EQ_INT(wheel_spring_coeff(100, 1, 1), 0);            /* the end stop on the one slot: it keeps it */
    CHECK_EQ_INT(wheel_spring_coeff(100, 1, 0), 0x3000);       /* two slots: both run */
    CHECK_EQ_INT(wheel_spring_coeff(500, 1, 0), 0x3000);       /* never past the full */
}

static int sent, last_torque, last_centring;

static void torque_op(void *user, int32_t torque, int32_t centring)
{
    (void)user;
    sent++, last_torque = torque, last_centring = centring;
}

/* the flow: the physics keeps the front axle's force, the race sends the followed car's torque through the op */
static void test_the_race_sends_the_followed_cars_torque(void)
{
    static RaceState race;
    static Car car;
    memset(&race, 0, sizeof race);
    memset(&car, 0, sizeof car);
    race.sounds.torque = torque_op;
    car.index = 0;
    car.speed = FAST;
    race.port_front_lateral[0] = FORCE;
    sent = 0;
    race_send_force(&car, &race);
    CHECK(sent == 1 && last_torque > 0 && last_centring > 0);
    const int32_t first = last_torque;
    car.skid_front = GRIP_LOST;
    for (int i = 0; i < 12; i++) race_send_force(&car, &race);   /* smoothed down tick by tick */
    CHECK(last_torque < first);
    race.force_off = 1;
    sent = 0;
    race_send_force(&car, &race);
    CHECK_EQ_INT(sent, 0);   /* force_off keeps it quiet as it keeps the vector */
}

static void clear_op(void *user) { (void)user; }

/* a clear stops the device's effects: the same torque and centring go again at the next send, not only on a change */
static void test_a_clear_sends_the_same_torque_and_centring_again(void)
{
    static RaceState race;
    static Car car;
    memset(&race, 0, sizeof race);
    memset(&car, 0, sizeof car);
    race.sounds.torque = torque_op;
    race.sounds.forces_clear = clear_op;
    race.effects = 1;
    car.speed = FAST * 4;   /* the centring is at its full */
    race.port_front_lateral[0] = FORCE;
    sent = 0;
    for (int i = 0; i < 12; i++) race_send_force(&car, &race);   /* settled: nothing changes any more */
    const int settled = sent;
    race_send_force(&car, &race);
    CHECK_EQ_INT(sent, settled);
    race_forces_clear(&race);
    race_send_force(&car, &race);
    CHECK_EQ_INT(sent, settled + 1);
    CHECK(last_torque > 0 && last_centring == 100);
}

static int vectors;
static void vector_op(void *user, int32_t x, int32_t y)
{
    (void)user, (void)x, (void)y;
    vectors++;
}

/* a stick and a pad have no torque op: the vector goes as before and nothing of the wheel is sent */
static void test_without_the_torque_op_the_vector_goes_alone(void)
{
    static RaceState race;
    static Car car;
    memset(&race, 0, sizeof race);
    memset(&car, 0, sizeof car);
    race.sounds.force = vector_op;
    car.speed = FAST;
    car.lateral_force = FORCE;
    race.port_front_lateral[0] = FORCE;
    vectors = 0;
    sent = 0;
    race_send_force(&car, &race);
    CHECK_EQ_INT(vectors, 1);
    CHECK_EQ_INT(sent, 0);
    CHECK_EQ_INT(race.port_torque_smooth, 0);
}

int main(void)
{
    test_the_torque_follows_the_side_of_the_force();
    test_no_torque_at_standstill();
    test_the_torque_falls_as_the_front_tyres_let_go();
    test_the_torque_never_passes_100();
    test_the_centring_grows_with_speed();
    test_the_smoothing_reaches_the_target_without_overshoot();
    test_the_spring_yields_only_on_one_slot_devices();
    test_the_race_sends_the_followed_cars_torque();
    test_without_the_torque_op_the_vector_goes_alone();
    test_a_clear_sends_the_same_torque_and_centring_again();
    return TEST_REPORT();
}
