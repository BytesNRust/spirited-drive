#include "game/race/car_setup.h"

#include "game/sys/fixed_math.h"

#include <limits.h>

enum {
    GRAVITY = 0x9cf5c,            /* 9.81 in 16.16 */
    INERTIA_FACTOR = 0x324
};

/* The original's two-step 16.16 division (it faults where this gives 0). */
static int32_t divide(int32_t a, int32_t b)
{
    if (b == 0 || (a == INT_MIN && b == -1)) return 0;
    return fx_div(a, b);
}

/* Weight on each axle: the share of the mass, times g, times the axle's
 * spring factor; downforce is scaled the same way. */
static void axle_weights(Car *car, const CarSpecs *specs)
{
    car->front_grip_at_rest = fx_mul_round(specs->front_friction_factor, fx_mul_round(car->front_weight_share, GRAVITY));
    car->rear_grip_at_rest = fx_mul_round(specs->rear_friction_factor, fx_mul_round(car->rear_weight_share, GRAVITY));
    car->axle_load_b = car->front_grip_at_rest;
    car->axle_load_a = car->rear_grip_at_rest;
    car->wind_a = (int16_t)(car->downforce_a * 2);
    car->wind_b = (int16_t)(car->downforce_b * 2);
    car->downforce_a = (int16_t)(specs->front_friction_factor / 256 * car->downforce_a * 10 / 256);
    car->downforce_b = (int16_t)(specs->rear_friction_factor / 256 * car->downforce_b * 10 / 256);
}

/* The turning inertia and each axle's lever on it. */
static void turning(Car *car, const CarSpecs *specs)
{
    const int32_t length = specs->wheelbase;
    const int32_t inertia = fx_mul_round(fx_mul_round(length, length), INERTIA_FACTOR);
    car->yaw_to_axle_speed = divide(inertia, length);
    car->unknown_45d = divide(fx_mul_round(inertia, specs->inertia_factor), length);
    car->front_yaw_lever = divide(fx_mul_round(car->rear_weight_share, length), inertia);
    car->rear_yaw_lever = divide(fx_mul_round(car->front_weight_share, length), inertia);
}

void car_setup_physics(Car *car, CarSpecs *specs, RaceState *race)
{
    race_surfaces_init(race);
    car->front_weight_share = fx_mul_round(specs->mass_front, specs->mass);
    car->rear_weight_share = fx_mul_round(specs->mass_rear, specs->mass);
    car->unknown_445 = fx_mul_round(specs->mass_total, specs->inverse_mass_front);
    car->unknown_449 = fx_mul_round(specs->mass_total, specs->inverse_mass_rear);
    specs->drag = fx_mul_round(specs->drag, specs->mass);
    car->weight_transfer = fx_mul_round(specs->centre_of_gravity_height, specs->inverse_wheelbase);
    axle_weights(car, specs);
    turning(car, specs);
}
