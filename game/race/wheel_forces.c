#include "game/race/wheel_forces.h"

enum {
    FORCE_SHIFT = 13,        /* race_send_force's: the legacy vector's scale */
    FORCE_MAX = 100,
    SPEED_FULL = 0x200000,   /* the torque is whole from this speed */
    CENTRING_FULL = 0x400000,
    SKID_SPAN = 0x400000,    /* the skid that takes the torque down to its floor */
    SKID_FLOOR = 30,         /* percent kept when the front tyres have let go: light, not gone */
    DAMPER_FLOOR = 20        /* the damping kept at speed */
};

int32_t wheel_torque(int32_t front_lateral, int32_t speed, int32_t skid_front)
{
    int32_t x = front_lateral >> FORCE_SHIFT;
    if (x > FORCE_MAX) x = FORCE_MAX;
    else if (x < -FORCE_MAX) x = -FORCE_MAX;
    if (speed <= 0) return 0;
    const int64_t by_speed = speed >= SPEED_FULL ? SPEED_FULL : speed;
    int64_t grip = 100;
    if (skid_front > 0) {
        grip = 100 - (int64_t)(100 - SKID_FLOOR) * (skid_front >= SKID_SPAN ? SKID_SPAN : skid_front) / SKID_SPAN;
    }
    return (int32_t)(x * by_speed / SPEED_FULL * grip / 100);
}

int32_t wheel_centring(int32_t speed)
{
    if (speed <= 0) return 0;
    return speed >= CENTRING_FULL ? 100 : (int32_t)((int64_t)speed * 100 / CENTRING_FULL);
}

WheelWeight wheel_weight(int32_t speed)
{
    const int32_t v = speed <= 0 ? 0 : speed >= SPEED_FULL ? SPEED_FULL : speed;
    const int32_t left = (int32_t)((int64_t)(SPEED_FULL - v) * 100 / SPEED_FULL);
    /* steps of 5: fewer messages to the device */
    return (WheelWeight){ (DAMPER_FLOOR + left * (100 - DAMPER_FLOOR) / 100) / 5 * 5, left / 5 * 5 };
}

int32_t wheel_smooth(int32_t *state, int32_t target)
{
    const int32_t gap = target - *state;
    *state += gap / 2 + (gap % 2);   /* the odd unit goes with the step, so the target is reached */
    return *state;
}

int32_t wheel_spring_coeff(int32_t centring, int stop_spring_on, int single_slot)
{
    if (centring <= 0 || (stop_spring_on && single_slot)) return 0;
    return 0x3000 * (centring > 100 ? 100 : centring) / 100;
}

enum {
    SLIP_START = 0x40000,     /* a skid under this is the tyres' normal work: smooth */
    SLIP_FULL = 0x400000,
    FRONT_START = 0x1c0000,   /* understeer is felt as the wheel going light (wheel_torque): its vibration is a brush, */
    FRONT_TOP = 20,           /* once the slide is clear */
    SLIP_STEP = 10,           /* the strength goes to the device in steps of this */
    SLIP_STILL = 0x10000,     /* under this speed nothing vibrates */
    HZ_SPEED_STEP = 0x80000, HZ_SPEED_MAX = 16
};

static int32_t slip_of(int32_t skid, int32_t start, int32_t top)
{
    if (skid <= start) return 0;
    const int64_t span = skid >= SLIP_FULL ? SLIP_FULL - start : skid - start;
    return (int32_t)(top * span / (SLIP_FULL - start));
}

WheelSlip wheel_slip(int32_t speed, int32_t skid_front, int32_t skid_rear, int wheelspin, int lock, int abs)
{
    WheelSlip best = { 0, 0, 0 };
    if (speed < SLIP_STILL) return best;
    int32_t by_speed = speed / HZ_SPEED_STEP;
    if (by_speed > HZ_SPEED_MAX) by_speed = HZ_SPEED_MAX;
    const struct { int32_t strength, hz; } cues[] = {
        { lock ? 70 : 0, 12 },
        { abs ? 35 : 0, 16 },
        { wheelspin ? 40 : 0, 28 },
        { slip_of(skid_front, FRONT_START, FRONT_TOP), 20 + by_speed / 2 },
        { slip_of(skid_rear, SLIP_START, 30), 12 + by_speed / 2 },
    };
    for (unsigned i = 0; i < sizeof cues / sizeof cues[0]; i++) {
        const int32_t step = (cues[i].strength + SLIP_STEP / 2) / SLIP_STEP * SLIP_STEP;   /* steps of 10: fewer messages to the device */
        if (step > best.strength) best = (WheelSlip){ step, cues[i].hz, 0 };   /* a tie keeps the first: the order above is the priority */
    }
    return best;
}

enum { TEXTURE_START = 0x100000, TEXTURE_FAST = 0x400000, TEXTURE_HZ = 40, SHOULDER_HZ = 24 };

WheelSlip wheel_shoulder(int32_t speed)
{
    if (speed < TEXTURE_START) return (WheelSlip){ 0, 0, 0 };
    return (WheelSlip){ 5 * SLIP_STEP, SHOULDER_HZ, 1 };
}

WheelSlip wheel_texture(int32_t speed)
{
    if (speed < TEXTURE_START) return (WheelSlip){ 0, 0, 0 };
    int32_t by_speed = speed / HZ_SPEED_STEP;
    if (by_speed > HZ_SPEED_MAX) by_speed = HZ_SPEED_MAX;
    return (WheelSlip){ speed < TEXTURE_FAST ? SLIP_STEP : 2 * SLIP_STEP, TEXTURE_HZ + by_speed, 1 };
}
