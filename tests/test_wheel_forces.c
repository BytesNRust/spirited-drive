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

static void test_the_slip_is_none_at_standstill_and_in_normal_work(void)
{
    CHECK_EQ_INT(wheel_slip(0, GRIP_LOST, GRIP_LOST, 1, 1, 1).strength, 0);
    CHECK_EQ_INT(wheel_slip(FAST, 0, 0, 0, 0, 0).strength, 0);
    CHECK_EQ_INT(wheel_slip(FAST, 0x30000, 0x30000, 0, 0, 0).strength, 0);   /* the tyres' normal work is smooth */
}

/* understeer is felt as the wheel going light (wheel_torque); the vibration on top is a light brush, once the slide is clear */
static void test_the_front_slip_is_a_light_touch_that_comes_late(void)
{
    CHECK_EQ_INT(wheel_slip(FAST, 0x1c0000, 0, 0, 0, 0).strength, 0);
    CHECK(wheel_slip(FAST, 0, 0x1c0000, 0, 0, 0).strength > 0);   /* the rear is felt from a smaller slide */
    int32_t was = 0;
    for (int32_t skid = 0x200000; skid <= GRIP_LOST; skid += 0x40000) {
        const WheelSlip now = wheel_slip(FAST, skid, 0, 0, 0, 0);
        CHECK(now.strength >= was && now.strength <= 20);
        was = now.strength;
    }
    CHECK_EQ_INT(was, 20);
    CHECK_EQ_INT(wheel_slip(FAST, 0, GRIP_LOST, 0, 0, 0).strength, 30);
}

static void test_lock_abs_and_wheelspin_pulse_at_their_own_rate(void)
{
    const WheelSlip lock = wheel_slip(FAST, 0, 0, 0, 1, 0), abs = wheel_slip(FAST, 0, 0, 0, 0, 1), spin = wheel_slip(FAST, 0, 0, 1, 0, 0);
    CHECK(lock.strength > 0 && abs.strength > 0 && spin.strength > 0);
    CHECK(lock.hz != abs.hz && abs.hz != spin.hz && lock.hz != spin.hz);
    CHECK(lock.strength > abs.strength);
    CHECK_EQ_INT(wheel_slip(FAST, GRIP_LOST, GRIP_LOST, 1, 1, 1).hz, lock.hz);   /* lock wins over all */
    CHECK_EQ_INT(wheel_slip(FAST, 0, GRIP_LOST, 0, 0, 1).hz, abs.hz);            /* the ABS over a slide */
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

static int slips, last_slip, last_hz, last_road;
static void slip_op(void *user, int32_t strength, int32_t hz, int32_t road)
{
    (void)user;
    slips++, last_slip = strength, last_hz = hz, last_road = road;
}

/* the flow: a slide, a lock and a wheelspin of the followed car reach the slip op, on change only, and again after a clear */
static void test_the_race_sends_the_slip_of_the_followed_car(void)
{
    static RaceState race;
    static Car car;
    memset(&race, 0, sizeof race);
    memset(&car, 0, sizeof car);
    race.sounds.torque = torque_op;
    race.sounds.slip = slip_op;
    race.sounds.forces_clear = clear_op;
    race.effects = 1;
    race.tick = 100;
    car.speed = FAST;
    car.on_ground = 1;
    slips = 0;
    race_send_force(&car, &race);
    CHECK(slips == 1 && last_road == 1 && last_slip > 0 && last_slip <= 20);   /* driving straight: only the road's light texture */
    car.skid_front = GRIP_LOST;
    race_send_force(&car, &race);
    CHECK(slips == 2 && last_slip == 20 && last_road == 0);   /* the front slide: a light touch */
    race_send_force(&car, &race);
    CHECK_EQ_INT(slips, 2);                     /* the same slide is not sent again */
    car.skid_front = 0;
    race.port_wheelspin[0] = race.tick + 1;     /* the tick the car spun its wheels */
    race_send_force(&car, &race);
    CHECK(slips == 3 && last_hz == 28 && last_road == 0);
    car.brake = 0xf8;
    race_send_force(&car, &race);
    CHECK(slips == 4 && last_hz == 12);         /* the lock wins */
    car.anti_lock = 1;
    car.brake = 0;
    race.port_wheelspin[0] = 0;
    race_send_force(&car, &race);
    CHECK(slips == 5 && last_road == 1);        /* the slip lets go: the road's texture goes on */
    race_forces_clear(&race);
    race_send_force(&car, &race);
    CHECK(slips == 6 && last_road == 1);        /* a clear sends the state again */
    car.speed = 0;
    race_send_force(&car, &race);
    CHECK(slips == 7 && last_slip == 0);        /* at standstill the effect stops */
}

/* the aids' flags as the race sets them: anti_lock_active is on one tick of four (and from a light braking on): the cue must not follow it */
static void test_the_abs_cue_is_steady_and_only_at_full_braking(void)
{
    static RaceState race;
    static Car car;
    memset(&race, 0, sizeof race);
    memset(&car, 0, sizeof car);
    race.sounds.torque = torque_op;
    race.sounds.slip = slip_op;
    race.effects = 1;
    car.speed = FAST;
    car.on_ground = 1;
    car.anti_lock = 1;
    slips = 0;
    car.brake = 0x60;   /* a light braking with full grip */
    for (int tick = 0; tick < 16; tick += 2) {
        race.tick = tick;
        car.anti_lock_active = (tick & 7) == 0;
        race_send_force(&car, &race);
    }
    CHECK(slips == 1 && last_road == 1);   /* the road's texture alone, kept: not started and stopped with the flag */
    car.brake = 0xf8;   /* past the locking point, ABS fitted */
    for (int tick = 16; tick < 48; tick += 2) {
        race.tick = tick;
        car.anti_lock_active = (tick & 7) == 0;
        race_send_force(&car, &race);
    }
    CHECK(slips == 2 && last_slip > 20 && last_road == 0);   /* started once and kept: not stopped and started with the flag */
}

static void test_no_slip_in_the_air_and_no_stale_wheelspin(void)
{
    static RaceState race;
    static Car car;
    memset(&race, 0, sizeof race);
    memset(&car, 0, sizeof car);
    race.sounds.torque = torque_op;
    race.sounds.slip = slip_op;
    race.effects = 1;
    car.speed = FAST;
    car.skid_front = GRIP_LOST;
    car.brake = 0xf8;
    slips = 0;
    race_send_force(&car, &race);
    CHECK_EQ_INT(slips, 0);                    /* off the ground: the skids keep their last value, the vibration does not play */
    car.on_ground = 1;
    car.skid_front = 0;
    car.brake = 0;
    race.tick = 200;
    race.port_wheelspin[0] = 101;              /* spun at tick 100, and nothing drove the car since */
    race_send_force(&car, &race);
    CHECK(slips == 1 && last_road == 1 && last_hz != 28);   /* the road's texture, not a wheelspin */
}

/* W5c: the road's texture, the lightest cue: none at standstill, light, rising with the speed, and not a slip */
static void test_the_road_texture_is_light_and_follows_the_speed(void)
{
    CHECK_EQ_INT(wheel_texture(0).strength, 0);
    CHECK_EQ_INT(wheel_texture(SLOW).strength, 0);
    const WheelSlip mid = wheel_texture(FAST), top = wheel_texture(FAST * 3);
    CHECK(mid.strength > 0 && mid.strength <= 20);
    CHECK(top.strength >= mid.strength && top.strength <= 20);
    CHECK(top.hz > mid.hz);
    CHECK_EQ_INT(mid.road, 1);
    CHECK_EQ_INT(wheel_slip(FAST, 0, GRIP_LOST, 0, 0, 0).road, 0);   /* a slip is not the road */
}

/* the shoulder (the verge beyond the road's surface): a stronger, slower rumble than the road's texture, felt from a crawl, and the flow that sends it */
static void test_the_shoulder_rumbles_stronger_than_the_road(void)
{
    CHECK_EQ_INT(wheel_shoulder(0).strength, 0);
    const WheelSlip s = wheel_shoulder(FAST);
    CHECK(s.strength >= 40 && s.strength <= 60);
    CHECK(s.strength > wheel_texture(FAST * 3).strength);
    CHECK(s.hz < wheel_texture(FAST).hz);              /* the rumble strip's slower beat */
    CHECK_EQ_INT(s.road, 1);                           /* the Road row sets it */
    static RaceState race;
    static Car car;
    memset(&race, 0, sizeof race);
    memset(&car, 0, sizeof car);
    race.sounds.torque = torque_op;
    race.sounds.slip = slip_op;
    race.effects = 1;
    race.default_surface = 2;
    car.speed = FAST;
    car.on_ground = 1;
    car.surface = 2;                                   /* on the road */
    slips = 0;
    race_send_force(&car, &race);
    const int road_strength = last_slip;
    car.surface = 5;                                   /* on the shoulder */
    race_send_force(&car, &race);
    CHECK(slips == 2 && last_slip > road_strength && last_road == 1);
    car.surface = 2;                                   /* back on the road: the light texture again */
    race_send_force(&car, &race);
    CHECK(slips == 3 && last_slip == road_strength);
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

/* weight when slow (the wheel's own damper and friction): full at a standstill, the friction gone at speed, a little damping left there against the straight line's wobble */
static void test_the_weight_falls_with_the_speed(void)
{
    const WheelWeight parked = wheel_weight(0), slow = wheel_weight(FAST / 8), fast = wheel_weight(FAST * 4);
    CHECK(parked.damper == 100 && parked.friction == 100);
    CHECK(slow.damper < parked.damper && slow.damper > fast.damper);
    CHECK(slow.friction < parked.friction && slow.friction > 0);
    CHECK(fast.damper == 20 && fast.friction == 0);
    CHECK_EQ_INT(wheel_weight(-5).friction, 100);
}

static int weights, last_damper, last_friction;
static void weight_op(void *user, int32_t damper, int32_t friction)
{
    (void)user;
    weights++, last_damper = damper, last_friction = friction;
}

/* the flow: a parked car sends its weight once, moving changes it, a clear sends it again */
static void test_the_race_sends_the_weight(void)
{
    static RaceState race;
    static Car car;
    memset(&race, 0, sizeof race);
    memset(&car, 0, sizeof car);
    race.sounds.torque = torque_op;
    race.sounds.weight = weight_op;
    race.sounds.forces_clear = clear_op;
    race.effects = 1;
    weights = 0;
    race_send_force(&car, &race);
    CHECK(weights == 1 && last_damper == 100 && last_friction == 100);
    race_send_force(&car, &race);
    CHECK_EQ_INT(weights, 1);
    car.speed = FAST * 4;
    race_send_force(&car, &race);
    CHECK(weights == 2 && last_damper == 20 && last_friction == 0);
    race_forces_clear(&race);
    race_send_force(&car, &race);
    CHECK_EQ_INT(weights, 3);
}

int main(void)
{
    test_the_torque_follows_the_side_of_the_force();
    test_no_torque_at_standstill();
    test_the_torque_falls_as_the_front_tyres_let_go();
    test_the_torque_never_passes_100();
    test_the_centring_grows_with_speed();
    test_the_smoothing_reaches_the_target_without_overshoot();
    test_the_slip_is_none_at_standstill_and_in_normal_work();
    test_the_road_texture_is_light_and_follows_the_speed();
    test_the_shoulder_rumbles_stronger_than_the_road();
    test_the_front_slip_is_a_light_touch_that_comes_late();
    test_lock_abs_and_wheelspin_pulse_at_their_own_rate();
    test_the_spring_yields_only_on_one_slot_devices();
    test_the_race_sends_the_followed_cars_torque();
    test_the_race_sends_the_slip_of_the_followed_car();
    test_the_abs_cue_is_steady_and_only_at_full_braking();
    test_no_slip_in_the_air_and_no_stale_wheelspin();
    test_without_the_torque_op_the_vector_goes_alone();
    test_a_clear_sends_the_same_torque_and_centring_again();
    test_the_weight_falls_with_the_speed();
    test_the_race_sends_the_weight();
    return TEST_REPORT();
}
