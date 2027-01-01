/* SPDX-License-Identifier: GPL-3.0-or-later */
#include "formats/race_record.h"

#include <math.h>

enum {
    MASS_FRONT = 0x000, MASS_REAR = 0x004, MASS = 0x008, FRONT_INVERSE = 0x00c, REAR_INVERSE = 0x010, INVERSE = 0x014, FRONT_DRIVE = 0x018,
    FRONT_BRAKE = 0x01c, DRAG = 0x034, SPEED_LIMIT = 0x038, WHEELBASE = 0x040, WHEEL_RPM = 0x054, GEAR_LIMIT = 0x058, FINAL_DRIVE = 0x05c,
    WHEEL_FACTOR = 0x064, GEAR_RATIOS = 0x068, TORQUE_POINTS = 0x088, REDLINE = 0x0ac, IDLE = 0x0b0, TORQUE_START = 0x0b4, CURVE = 0x0b8,
    SHIFT_RPM = 0x288, DRIVE_RATIOS = 0x2b8, ABS_WORD = 0x334, PDN_REDLINE = 0x1c4, PDN_GEAR_SPEEDS = 0x1ac, RPM_STEP = 200,
    POINT_STRIDE = 8, MOST_POINTS = (SHIFT_RPM - CURVE) / POINT_STRIDE, FORWARD = 6, SHIFT_BELOW = 100,
    TOP_GEAR_SPEED = PDN_GEAR_SPEEDS + 4 * (FORWARD - 1)
};

int32_t race_record_get(const uint8_t *r, int at)
{
    return (int32_t)((uint32_t)r[at] | (uint32_t)r[at + 1] << 8 | (uint32_t)r[at + 2] << 16 | (uint32_t)r[at + 3] << 24);
}

void race_record_put(uint8_t *r, int at, double v)
{
    const uint32_t u = (uint32_t)(int32_t)v;
    for (int i = 0; i < 4; ++i) r[at + i] = (uint8_t)(u >> (8 * i));
}

double race_record_push_at(const uint8_t *pbs, double speed)
{
    const int32_t gears = race_record_get(pbs, GEAR_LIMIT), points = race_record_get(pbs, TORQUE_POINTS);
    double best = 0;
    for (int g = 0; g < gears - 2 && g < FORWARD && points > 0 && points <= MOST_POINTS; ++g) {
        const double ratio = race_record_get(pbs, GEAR_RATIOS + 4 * (g + 2)) / 65536.0;
        const double rpm = speed * (race_record_get(pbs, WHEEL_RPM) / 65536.0) * ratio;
        if (ratio <= 0 || rpm > race_record_get(pbs, REDLINE) + 1.0) continue;
        int i = (int)((rpm - race_record_get(pbs, TORQUE_START)) / RPM_STEP);
        i = i < 0 ? 0 : i >= points ? points - 1 : i;
        const double push = race_record_get(pbs, CURVE + POINT_STRIDE * i) * ratio * (race_record_get(pbs, DRIVE_RATIOS + 4 * g) / 256.0);
        if (push > best) best = push;
    }
    return best * (race_record_get(pbs, FINAL_DRIVE) / 65536.0) * (race_record_get(pbs, WHEEL_FACTOR) / 65536.0);
}

void race_record_drag(uint8_t *pbs, double speed, double donor_speed, double donor_push)
{
    const double push = race_record_push_at(pbs, speed);
    if (donor_speed > 0 && donor_push > 0 && push > 0)
        race_record_put(pbs, DRAG, round(race_record_get(pbs, DRAG) * (push / donor_push) * (donor_speed / speed) * (donor_speed / speed)));
}


/* The drag that lets the car reach its top speed (or what its top gear allows) as the donor reaches its own, which its PDN says. */
static void air(const RaceSpec *c, double wheel_rpm, double donor_speed, double donor_push, uint8_t *pbs)
{
    double lowest = c->ratio[2];
    for (int g = 3; g < c->gears; ++g)
        if (c->ratio[g] > 0 && c->ratio[g] < lowest) lowest = c->ratio[g];
    race_record_drag(pbs, fmin(c->top_speed, c->redline / (wheel_rpm * lowest)), donor_speed, donor_push);
}

static void engine(const RaceSpec *c, double wheel_rpm, uint8_t *pbs)
{
    /* the donor's factor holds its wheels' radius: scaled by this car's, which velocity to rpm over the final drive gives */
    const double radius = (wheel_rpm / c->final) / ((double)race_record_get(pbs, WHEEL_RPM) / race_record_get(pbs, FINAL_DRIVE));
    race_record_put(pbs, WHEEL_FACTOR, round(race_record_get(pbs, WHEEL_FACTOR) * radius));
    race_record_put(pbs, WHEEL_RPM, round(wheel_rpm * 65536));
    race_record_put(pbs, FINAL_DRIVE, round(c->final * 65536));

    const int32_t start = race_record_get(pbs, TORQUE_START), points = race_record_get(pbs, TORQUE_POINTS);
    for (int i = 0; i < points && i < MOST_POINTS; ++i)
        race_record_put(pbs, CURVE + POINT_STRIDE * i, round(c->torque(c->curve, start + RPM_STEP * i + RPM_STEP / 2)));
    race_record_put(pbs, REDLINE, c->redline);
    race_record_put(pbs, IDLE, c->idle);
}

static void gearbox(const RaceSpec *c, uint8_t *pbs)
{
    const int gears = c->gears;
    race_record_put(pbs, GEAR_LIMIT, gears);
    race_record_put(pbs, GEAR_RATIOS, -round(c->ratio[0] * 65536));
    for (int g = 2; g < gears; ++g) race_record_put(pbs, GEAR_RATIOS + 4 * g, round(c->ratio[g] * 65536));
    for (int g = 0; g < gears - 2 && g < FORWARD; ++g) race_record_put(pbs, DRIVE_RATIOS + 4 * g, round(c->efficiency[g + 2] * 256));
    for (int slot = 3; slot < gears; ++slot) race_record_put(pbs, SHIFT_RPM + 4 * slot, c->redline - SHIFT_BELOW);
}

/* the opponent's record: its weight by this car's, its redline, and the speed at the redline in each gear (the top speed at most) */
static void opponent(const RaceSpec *c, double wheel_rpm, double donor_mass, uint8_t *pdn)
{
    race_record_put(pdn, PDN_BEND_TOLERANCE, round(pdn_i32(pdn, PDN_BEND_TOLERANCE) * c->mass / donor_mass));
    race_record_put(pdn, PDN_REDLINE, c->redline * 65536);
    double speed = 0;
    for (int g = 0; g < FORWARD; ++g) {
        if (g < c->gears - 2 && c->ratio[g + 2] > 0) speed = fmin(c->redline / (wheel_rpm * c->ratio[g + 2]), c->top_speed);
        race_record_put(pdn, PDN_GEAR_SPEEDS + 4 * g, speed * 65536);
    }
}

int race_spec_apply(const RaceSpec *spec, uint8_t pbs[PBS_SIZE], uint8_t pdn[PDN_SIZE], ExchangeError *err)
{
    const double front = race_record_get(pbs, MASS_FRONT), rear = race_record_get(pbs, MASS_REAR), donor_mass = race_record_get(pbs, MASS) / 65536.0;
    if (front <= 0 || rear <= 0 || donor_mass <= 0 || race_record_get(pbs, WHEEL_RPM) <= 0 || race_record_get(pbs, FINAL_DRIVE) <= 0) {
        exchange_fail(err, "the donor's performance record has no mass, wheel rpm or final drive (word %d)", MASS);
        return 0;
    }
    const double share = front / (front + rear), in_front = spec->mass * share, behind = spec->mass - in_front;

    const double donor_speed = pdn_i32(pdn, TOP_GEAR_SPEED) / 65536.0, donor_push = race_record_push_at(pbs, donor_speed);
    race_record_put(pbs, MASS_FRONT, round(in_front * 65536));
    race_record_put(pbs, MASS_REAR, round(behind * 65536));
    race_record_put(pbs, MASS, round(spec->mass * 65536));
    race_record_put(pbs, FRONT_INVERSE, 65536 / in_front);
    race_record_put(pbs, REAR_INVERSE, 65536 / behind);
    race_record_put(pbs, INVERSE, 65536 / spec->mass);
    race_record_put(pbs, FRONT_DRIVE, round(spec->front_drive * 65536));
    race_record_put(pbs, FRONT_BRAKE, round(spec->front_brake * 65536));
    race_record_put(pbs, WHEELBASE, round(spec->wheelbase * 65536));
    engine(spec, spec->wheel_rpm, pbs);
    gearbox(spec, pbs);
    race_record_put(pbs, ABS_WORD, spec->abs);
    race_record_put(pbs, SPEED_LIMIT, round(spec->top_speed * 65536));
    air(spec, spec->wheel_rpm, donor_speed, donor_push, pbs);
    opponent(spec, spec->wheel_rpm, donor_mass, pdn);
    return 1;
}
