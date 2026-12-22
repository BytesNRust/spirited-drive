/* SPDX-License-Identifier: GPL-3.0-or-later */
/* port: see nfs3_physics.h. The units are the race's (game/race/car_specs.h); carp.txt's are kg, m, m/s, rpm and Nm. */
#include "formats/nfs3_physics.h"

#include "formats/nfs3.h"
#include "formats/race_record.h"

#include <math.h>

enum {
    SPEED_LIMIT = 0x038, MASS_FRONT = 0x000, MASS_REAR = 0x004, MASS = 0x008, FRONT_INVERSE = 0x00c, REAR_INVERSE = 0x010, INVERSE = 0x014,
    FRONT_DRIVE = 0x018, FRONT_BRAKE = 0x01c, WHEELBASE = 0x040, WHEEL_RPM = 0x054, GEAR_LIMIT = 0x058, FINAL_DRIVE = 0x05c,
    WHEEL_FACTOR = 0x064, GEAR_RATIOS = 0x068, TORQUE_POINTS = 0x088, REDLINE = 0x0ac, IDLE = 0x0b0, TORQUE_START = 0x0b4,
    CURVE = 0x0b8, SHIFT_RPM = 0x288, DRIVE_RATIOS = 0x2b8, ABS_WORD = 0x334, PDN_REDLINE = 0x1c4, PDN_GEAR_SPEEDS = 0x1ac,
    BINS = 8,                /* carp's per-gear rows: reverse, neutral, six forward */
    CARP_POINTS = 41, CARP_STEP = 256, HS_POINTS = 21, HS_STEP = 500, RPM_STEP = 200, POINT_STRIDE = 8, MOST_POINTS = (SHIFT_RPM - CURVE) / POINT_STRIDE,
    FORWARD = 6, SHIFT_BELOW = 100, TOP_GEAR_SPEED = PDN_GEAR_SPEEDS + 4 * (FORWARD - 1)
};

typedef struct {
    double mass, gears, wheel_rpm[BINS], ratio[BINS], efficiency[BINS], torque[CARP_POINTS], final, idle, redline, top_speed,
        front_drive, abs, front_brake, wheelbase;
    int points, step;   /* of the torque curve: NFS III's, or High Stakes' */
} Carp;

static int no(ExchangeError *err, const char *what, int tag)
{
    exchange_fail(err, what, tag);
    return 0;
}

/* entry `tag`'s `n` numbers, each within low..high */
static int entry(const uint8_t *text, size_t size, int tag, double *out, int n, double low, double high, ExchangeError *err)
{
    if (nfs3_carp_values(text, size, tag, out, n) < n) return no(err, "carp.txt: entry %d is missing or short", tag);
    for (int i = 0; i < n; ++i)
        if (!(out[i] >= low && out[i] <= high)) return no(err, "carp.txt: entry %d is out of range", tag);
    return 1;
}

static int read_carp(const uint8_t *t, size_t n, Carp *c, ExchangeError *err)
{
    const int high_stakes = nfs3_carp_values(t, n, 10, c->torque, CARP_POINTS) == HS_POINTS;
    c->points = high_stakes ? HS_POINTS : CARP_POINTS, c->step = high_stakes ? HS_STEP : CARP_STEP;
    return entry(t, n, 2, &c->mass, 1, 100, 9999, err) && entry(t, n, 3, &c->gears, 1, 4, BINS, err) &&
           entry(t, n, 7, c->wheel_rpm, BINS, -2000, 2000, err) && entry(t, n, 8, c->ratio, BINS, 0, 10, err) &&
           entry(t, n, 9, c->efficiency, BINS, 0, 4, err) && entry(t, n, 10, c->torque, c->points, 0, 5000, err) &&
           entry(t, n, 11, &c->final, 1, 0.5, 20, err) && entry(t, n, 12, &c->idle, 1, 100, 5000, err) &&
           entry(t, n, 13, &c->redline, 1, 1000, 20000, err) && entry(t, n, 14, &c->top_speed, 1, 10, 200, err) &&
           entry(t, n, 16, &c->front_drive, 1, 0, 1, err) && entry(t, n, 17, &c->abs, 1, 0, 1, err) &&
           entry(t, n, 19, &c->front_brake, 1, 0, 1, err) && entry(t, n, 24, &c->wheelbase, 1, 1, 6, err) &&
           ((c->ratio[2] > 0 && c->wheel_rpm[2] > 0) || no(err, "carp.txt: no first gear (entry %d)", 8));
}

/* carp's curve (a point every `step` rpm from 0) at `rpm`, its last point past the end */
static double torque_at(const Carp *c, double rpm)
{
    const double at = rpm / c->step;
    const int i = (int)at;
    if (i >= c->points - 1) return c->torque[c->points - 1];
    return c->torque[i] + (c->torque[i + 1] - c->torque[i]) * (at - i);
}

/* The drag that lets the car reach its top speed (or what its top gear allows) as the donor reaches its own, which its PDN says. */
static void air(const Carp *c, double wheel_rpm, double donor_speed, double donor_push, uint8_t *pbs)
{
    double lowest = c->ratio[2];
    for (int g = 3; g < (int)c->gears; ++g)
        if (c->ratio[g] > 0 && c->ratio[g] < lowest) lowest = c->ratio[g];
    race_record_drag(pbs, fmin(c->top_speed, c->redline / (wheel_rpm * lowest)), donor_speed, donor_push);
}

static void engine(const Carp *c, double wheel_rpm, uint8_t *pbs)
{
    /* the donor's factor holds its wheels' radius: scaled by this car's, which velocity to rpm over the final drive gives */
    const double radius = (wheel_rpm / c->final) / ((double)race_record_get(pbs, WHEEL_RPM) / race_record_get(pbs, FINAL_DRIVE));
    race_record_put(pbs, WHEEL_FACTOR, round(race_record_get(pbs, WHEEL_FACTOR) * radius));
    race_record_put(pbs, WHEEL_RPM, round(wheel_rpm * 65536));
    race_record_put(pbs, FINAL_DRIVE, round(c->final * 65536));

    const int32_t start = race_record_get(pbs, TORQUE_START), points = race_record_get(pbs, TORQUE_POINTS);
    for (int i = 0; i < points && i < MOST_POINTS; ++i)
        race_record_put(pbs, CURVE + POINT_STRIDE * i, round(torque_at(c, start + RPM_STEP * i + RPM_STEP / 2)));
    race_record_put(pbs, REDLINE, c->redline);
    race_record_put(pbs, IDLE, c->idle);
}

static void gearbox(const Carp *c, uint8_t *pbs)
{
    const int gears = (int)c->gears;
    race_record_put(pbs, GEAR_LIMIT, gears);
    race_record_put(pbs, GEAR_RATIOS, -round(c->ratio[0] * 65536));
    for (int g = 2; g < gears; ++g) race_record_put(pbs, GEAR_RATIOS + 4 * g, round(c->ratio[g] * 65536));
    for (int g = 0; g < gears - 2 && g < FORWARD; ++g) race_record_put(pbs, DRIVE_RATIOS + 4 * g, round(c->efficiency[g + 2] * 256));
    for (int slot = 3; slot < gears; ++slot) race_record_put(pbs, SHIFT_RPM + 4 * slot, c->redline - SHIFT_BELOW);
}

/* the opponent's record: its weight by this car's, its redline, and the speed at the redline in each gear (the top speed at most) */
static void opponent(const Carp *c, double wheel_rpm, double donor_mass, uint8_t *pdn)
{
    race_record_put(pdn, PDN_MASS, round(pdn_i32(pdn, PDN_MASS) * c->mass / donor_mass));
    race_record_put(pdn, PDN_REDLINE, c->redline * 65536);
    double speed = 0;
    for (int g = 0; g < FORWARD; ++g) {
        if (g < (int)c->gears - 2 && c->ratio[g + 2] > 0) speed = fmin(c->redline / (wheel_rpm * c->ratio[g + 2]), c->top_speed);
        race_record_put(pdn, PDN_GEAR_SPEEDS + 4 * g, speed * 65536);
    }
}

int nfs3_physics_apply(const uint8_t *carp, size_t size, uint8_t pbs[PBS_SIZE], uint8_t pdn[PDN_SIZE], int *abs, ExchangeError *err)
{
    Carp c;
    if (!read_carp(carp, size, &c, err)) return 0;
    const double front = race_record_get(pbs, MASS_FRONT), rear = race_record_get(pbs, MASS_REAR), donor_mass = race_record_get(pbs, MASS) / 65536.0;
    if (front <= 0 || rear <= 0 || donor_mass <= 0 || race_record_get(pbs, WHEEL_RPM) <= 0 || race_record_get(pbs, FINAL_DRIVE) <= 0)
        return no(err, "the donor's performance record has no mass, wheel rpm or final drive (word %d)", MASS);
    const double share = front / (front + rear), in_front = c.mass * share, behind = c.mass - in_front;
    const double wheel_rpm = c.wheel_rpm[2] / c.ratio[2];

    const double donor_speed = pdn_i32(pdn, TOP_GEAR_SPEED) / 65536.0, donor_push = race_record_push_at(pbs, donor_speed);
    race_record_put(pbs, MASS_FRONT, round(in_front * 65536));
    race_record_put(pbs, MASS_REAR, round(behind * 65536));
    race_record_put(pbs, MASS, round(c.mass * 65536));
    race_record_put(pbs, FRONT_INVERSE, 65536 / in_front);
    race_record_put(pbs, REAR_INVERSE, 65536 / behind);
    race_record_put(pbs, INVERSE, 65536 / c.mass);
    race_record_put(pbs, FRONT_DRIVE, round(c.front_drive * 65536));
    race_record_put(pbs, FRONT_BRAKE, round(c.front_brake * 65536));
    race_record_put(pbs, WHEELBASE, round(c.wheelbase * 65536));
    engine(&c, wheel_rpm, pbs);
    gearbox(&c, pbs);
    *abs = c.abs > 0;
    race_record_put(pbs, ABS_WORD, *abs);
    race_record_put(pbs, SPEED_LIMIT, round(c.top_speed * 65536));
    air(&c, wheel_rpm, donor_speed, donor_push, pbs);
    opponent(&c, wheel_rpm, donor_mass, pdn);
    return 1;
}
