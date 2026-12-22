/* SPDX-License-Identifier: GPL-3.0-or-later */
/* port: see gt2_physics.h. The disc's units are the race's records': kg, m, rpm and Nm. */
#include "formats/gt2_physics.h"

#include "formats/race_record.h"

#include <math.h>

enum { FRONT_BRAKE = 0x01c, GEAR_LIMIT = 0x058, FINAL_DRIVE = 0x05c, GEAR_RATIOS = 0x068, IDLE = 0x0b0, DRIVE_RATIOS = 0x2b8, ABS_WORD = 0x334, FORWARD = RACE_SPEC_BINS - 2 };

/* the disc's curve at `rpm`, its end points held past them */
static double torque_at(const void *curve, double rpm)
{
    const Gt2Car *c = curve;
    if (rpm <= c->rpm[0]) return c->torque_nm[0];
    for (int i = 1; i < c->n_torque; ++i)
        if (rpm <= c->rpm[i]) return c->torque_nm[i - 1] + (c->torque_nm[i] - c->torque_nm[i - 1]) * (rpm - c->rpm[i - 1]) / (c->rpm[i] - c->rpm[i - 1]);
    return c->torque_nm[c->n_torque - 1];
}

static int within(double v, double low, double high) { return v >= low && v <= high; }

/* a race car's record has no gearbox: every ratio reads -0.001 */
static int has_gearbox(const Gt2Car *c) { return c->gears[0] >= 0; }

static int usable(const Gt2Car *c)
{
    int ok = within(c->mass_kg, 100, 9999) && within(c->front_share, 0.2, 0.8) && within(c->wheelbase_m, 1, 6) && within(c->n_gears, 1, GT2_GEARS) &&
             (!has_gearbox(c) || (within(c->final_drive, 0.5, 20) && within(c->reverse, 0, 10))) && within(c->redline_rpm, 1000, 20000) && within(c->tire_radius_m, 0.1, 1) &&
             within(c->n_torque, 2, GT2_TORQUE_POINTS);
    for (int i = 0; ok && has_gearbox(c) && i < c->n_gears; ++i) ok = within(c->gears[i], 0.1, 10);
    for (int i = 0; ok && i < c->n_torque; ++i) ok = within(c->torque_nm[i], 0, 5000) && (i == 0 || c->rpm[i] > c->rpm[i - 1]);
    return ok;
}

int gt2_physics_apply(const Gt2Car *car, uint8_t pbs[PBS_SIZE], uint8_t pdn[PDN_SIZE], ExchangeError *err)
{
    if (!usable(car)) {
        exchange_fail(err, "%s: the disc's record of the car has a value out of range", car->code);
        return 0;
    }
    const int own = has_gearbox(car), donor = race_record_get(pbs, GEAR_LIMIT) - 2;
    int forward = own ? car->n_gears : donor;
    if (forward > FORWARD) forward = FORWARD;
    const double final_drive = own ? car->final_drive : race_record_get(pbs, FINAL_DRIVE) / 65536.0;
    RaceSpec s = { .mass = car->mass_kg, .wheelbase = car->wheelbase_m, .final = final_drive, .redline = car->redline_rpm,
                   .front_drive = car->drive == GT2_DRIVE_FF ? 1.0 : car->drive == GT2_DRIVE_4WD ? 0.5 : 0.0,
                   .wheel_rpm = final_drive * 60.0 / (2.0 * 3.14159265358979 * car->tire_radius_m), .top_speed = gt2_car_top_speed(car),
                   .gears = forward + 2, .torque = torque_at, .curve = car,
                   /* what the disc does not say stays the donor's */
                   .front_brake = race_record_get(pbs, FRONT_BRAKE) / 65536.0, .idle = race_record_get(pbs, IDLE),
                   .abs = race_record_get(pbs, ABS_WORD) };
    s.ratio[0] = own ? car->reverse : -race_record_get(pbs, GEAR_RATIOS) / 65536.0;
    double efficiency = 0, longest = 0;
    for (int g = 0; g < forward; ++g) {
        if (g < donor) efficiency = race_record_get(pbs, DRIVE_RATIOS + 4 * g) / 256.0;
        s.ratio[g + 2] = own ? car->gears[g] : race_record_get(pbs, GEAR_RATIOS + 4 * (g + 2)) / 65536.0;
        s.efficiency[g + 2] = efficiency;
        if (s.ratio[g + 2] > 0 && (longest == 0 || s.ratio[g + 2] < longest)) longest = s.ratio[g + 2];
    }
    /* without its gears the estimate knows only the air: the longest of the donor's ends at the redline too */
    if (!own && longest > 0) s.top_speed = fmin(s.top_speed, s.redline / (s.wheel_rpm * longest));
    return race_spec_apply(&s, pbs, pdn, err);
}
