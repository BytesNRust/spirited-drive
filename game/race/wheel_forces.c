#include "game/race/wheel_forces.h"

enum {
    FORCE_SHIFT = 13,        /* race_send_force's: the legacy vector's scale */
    FORCE_MAX = 100,
    SPEED_FULL = 0x200000,   /* the torque is whole from this speed */
    CENTRING_FULL = 0x400000,
    SKID_SPAN = 0x400000,    /* the skid that takes the torque down to its floor */
    SKID_FLOOR = 30          /* percent kept when the front tyres have let go: light, not gone */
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
