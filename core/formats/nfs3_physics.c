/* SPDX-License-Identifier: GPL-3.0-or-later */
/* port: see nfs3_physics.h. The units are the race's (game/race/car_specs.h); carp.txt's are kg, m, m/s, rpm and Nm. */
#include "formats/nfs3_physics.h"

#include "formats/nfs3.h"

#include <math.h>

enum {
    DRAG = 0x034, SPEED_LIMIT = 0x038, MASS_FRONT = 0x000, MASS_REAR = 0x004, MASS = 0x008, FRONT_INVERSE = 0x00c, REAR_INVERSE = 0x010, INVERSE = 0x014,
    FRONT_DRIVE = 0x018, FRONT_BRAKE = 0x01c, WHEELBASE = 0x040, WHEEL_RPM = 0x054, GEAR_LIMIT = 0x058, FINAL_DRIVE = 0x05c,
    WHEEL_FACTOR = 0x064, GEAR_RATIOS = 0x068, TORQUE_POINTS = 0x088, REDLINE = 0x0ac, IDLE = 0x0b0, TORQUE_START = 0x0b4,
    CURVE = 0x0b8, SHIFT_RPM = 0x288, DRIVE_RATIOS = 0x2b8, ABS_WORD = 0x334, PDN_REDLINE = 0x1c4, PDN_GEAR_SPEEDS = 0x1ac,
    BINS = 8,                /* carp's per-gear rows: reverse, neutral, six forward */
    CARP_POINTS = 41, CARP_STEP = 256, RPM_STEP = 200, POINT_STRIDE = 8, MOST_POINTS = (SHIFT_RPM - CURVE) / POINT_STRIDE,
    FORWARD = 6, SHIFT_BELOW = 100, TOP_GEAR_SPEED = PDN_GEAR_SPEEDS + 4 * (FORWARD - 1)
};

typedef struct {
    double mass, gears, wheel_rpm[BINS], ratio[BINS], efficiency[BINS], torque[CARP_POINTS], final, idle, redline, top_speed,
        front_drive, abs, front_brake, wheelbase;
} Carp;

static int32_t get(const uint8_t *r, int at)
{
    return (int32_t)((uint32_t)r[at] | (uint32_t)r[at + 1] << 8 | (uint32_t)r[at + 2] << 16 | (uint32_t)r[at + 3] << 24);
}

static void put(uint8_t *r, int at, double v)
{
    const uint32_t u = (uint32_t)(int32_t)v;
    for (int i = 0; i < 4; ++i) r[at + i] = (uint8_t)(u >> (8 * i));
}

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
    return entry(t, n, 2, &c->mass, 1, 100, 9999, err) && entry(t, n, 3, &c->gears, 1, 4, BINS, err) &&
           entry(t, n, 7, c->wheel_rpm, BINS, -2000, 2000, err) && entry(t, n, 8, c->ratio, BINS, 0, 10, err) &&
           entry(t, n, 9, c->efficiency, BINS, 0, 4, err) && entry(t, n, 10, c->torque, CARP_POINTS, 0, 5000, err) &&
           entry(t, n, 11, &c->final, 1, 0.5, 20, err) && entry(t, n, 12, &c->idle, 1, 100, 5000, err) &&
           entry(t, n, 13, &c->redline, 1, 1000, 20000, err) && entry(t, n, 14, &c->top_speed, 1, 10, 200, err) &&
           entry(t, n, 16, &c->front_drive, 1, 0, 1, err) && entry(t, n, 17, &c->abs, 1, 0, 1, err) &&
           entry(t, n, 19, &c->front_brake, 1, 0, 1, err) && entry(t, n, 24, &c->wheelbase, 1, 1, 6, err) &&
           ((c->ratio[2] > 0 && c->wheel_rpm[2] > 0) || no(err, "carp.txt: no first gear (entry %d)", 8));
}

/* carp's curve (a point every 256 rpm from 0) at `rpm`, its last point past the end */
static double torque_at(const Carp *c, double rpm)
{
    const double at = rpm / CARP_STEP;
    const int i = (int)at;
    if (i >= CARP_POINTS - 1) return c->torque[CARP_POINTS - 1];
    return c->torque[i] + (c->torque[i + 1] - c->torque[i]) * (at - i);
}

/* The most a record's engine pushes its wheels at `speed`, in whichever gear can go that fast: torque x gear x its efficiency x final drive x
 * wheel factor (mass and power left out: the drag is divided by the one, and the other is the donor's). 0 when no gear goes that fast. */
static double push_at(const uint8_t *pbs, double speed)
{
    const int32_t gears = get(pbs, GEAR_LIMIT), points = get(pbs, TORQUE_POINTS);
    double best = 0;
    for (int g = 0; g < gears - 2 && g < FORWARD && points > 0 && points <= MOST_POINTS; ++g) {
        const double ratio = get(pbs, GEAR_RATIOS + 4 * (g + 2)) / 65536.0;
        const double rpm = speed * (get(pbs, WHEEL_RPM) / 65536.0) * ratio;
        if (ratio <= 0 || rpm > get(pbs, REDLINE) + 1.0) continue;
        int i = (int)((rpm - get(pbs, TORQUE_START)) / RPM_STEP);
        i = i < 0 ? 0 : i >= points ? points - 1 : i;
        const double push = get(pbs, CURVE + POINT_STRIDE * i) * ratio * (get(pbs, DRIVE_RATIOS + 4 * g) / 256.0);
        if (push > best) best = push;
    }
    return best * (get(pbs, FINAL_DRIVE) / 65536.0) * (get(pbs, WHEEL_FACTOR) / 65536.0);
}

/* The drag that lets the car reach its top speed (or what its top gear allows) as the donor reaches its own, which its PDN says. */
static void air(const Carp *c, double wheel_rpm, double donor_speed, double donor_push, uint8_t *pbs)
{
    double lowest = c->ratio[2];
    for (int g = 3; g < (int)c->gears; ++g)
        if (c->ratio[g] > 0 && c->ratio[g] < lowest) lowest = c->ratio[g];
    const double speed = fmin(c->top_speed, c->redline / (wheel_rpm * lowest)), push = push_at(pbs, speed);
    if (donor_speed > 0 && donor_push > 0 && push > 0)
        put(pbs, DRAG, round(get(pbs, DRAG) * (push / donor_push) * (donor_speed / speed) * (donor_speed / speed)));
}

static void engine(const Carp *c, double wheel_rpm, uint8_t *pbs)
{
    /* the donor's factor holds its wheels' radius: scaled by this car's, which velocity to rpm over the final drive gives */
    const double radius = (wheel_rpm / c->final) / ((double)get(pbs, WHEEL_RPM) / get(pbs, FINAL_DRIVE));
    put(pbs, WHEEL_FACTOR, round(get(pbs, WHEEL_FACTOR) * radius));
    put(pbs, WHEEL_RPM, round(wheel_rpm * 65536));
    put(pbs, FINAL_DRIVE, round(c->final * 65536));

    const int32_t start = get(pbs, TORQUE_START), points = get(pbs, TORQUE_POINTS);
    for (int i = 0; i < points && i < MOST_POINTS; ++i)
        put(pbs, CURVE + POINT_STRIDE * i, round(torque_at(c, start + RPM_STEP * i + RPM_STEP / 2)));
    put(pbs, REDLINE, c->redline);
    put(pbs, IDLE, c->idle);
}

static void gearbox(const Carp *c, uint8_t *pbs)
{
    const int gears = (int)c->gears;
    put(pbs, GEAR_LIMIT, gears);
    put(pbs, GEAR_RATIOS, -round(c->ratio[0] * 65536));
    for (int g = 2; g < gears; ++g) put(pbs, GEAR_RATIOS + 4 * g, round(c->ratio[g] * 65536));
    for (int g = 0; g < gears - 2 && g < FORWARD; ++g) put(pbs, DRIVE_RATIOS + 4 * g, round(c->efficiency[g + 2] * 256));
    for (int slot = 3; slot < gears; ++slot) put(pbs, SHIFT_RPM + 4 * slot, c->redline - SHIFT_BELOW);
}

/* the opponent's record: its weight by this car's, its redline, and the speed at the redline in each gear (the top speed at most) */
static void opponent(const Carp *c, double wheel_rpm, double donor_mass, uint8_t *pdn)
{
    put(pdn, PDN_MASS, round(pdn_i32(pdn, PDN_MASS) * c->mass / donor_mass));
    put(pdn, PDN_REDLINE, c->redline * 65536);
    double speed = 0;
    for (int g = 0; g < FORWARD; ++g) {
        if (g < (int)c->gears - 2 && c->ratio[g + 2] > 0) speed = fmin(c->redline / (wheel_rpm * c->ratio[g + 2]), c->top_speed);
        put(pdn, PDN_GEAR_SPEEDS + 4 * g, speed * 65536);
    }
}

int nfs3_physics_apply(const uint8_t *carp, size_t size, uint8_t pbs[PBS_SIZE], uint8_t pdn[PDN_SIZE], int *abs, ExchangeError *err)
{
    Carp c;
    if (!read_carp(carp, size, &c, err)) return 0;
    const double front = get(pbs, MASS_FRONT), rear = get(pbs, MASS_REAR), donor_mass = get(pbs, MASS) / 65536.0;
    if (front <= 0 || rear <= 0 || donor_mass <= 0 || get(pbs, WHEEL_RPM) <= 0 || get(pbs, FINAL_DRIVE) <= 0)
        return no(err, "the donor's performance record has no mass, wheel rpm or final drive (word %d)", MASS);
    const double share = front / (front + rear), in_front = c.mass * share, behind = c.mass - in_front;
    const double wheel_rpm = c.wheel_rpm[2] / c.ratio[2];

    const double donor_speed = pdn_i32(pdn, TOP_GEAR_SPEED) / 65536.0, donor_push = push_at(pbs, donor_speed);
    put(pbs, MASS_FRONT, round(in_front * 65536));
    put(pbs, MASS_REAR, round(behind * 65536));
    put(pbs, MASS, round(c.mass * 65536));
    put(pbs, FRONT_INVERSE, 65536 / in_front);
    put(pbs, REAR_INVERSE, 65536 / behind);
    put(pbs, INVERSE, 65536 / c.mass);
    put(pbs, FRONT_DRIVE, round(c.front_drive * 65536));
    put(pbs, FRONT_BRAKE, round(c.front_brake * 65536));
    put(pbs, WHEELBASE, round(c.wheelbase * 65536));
    engine(&c, wheel_rpm, pbs);
    gearbox(&c, pbs);
    *abs = c.abs > 0;
    put(pbs, ABS_WORD, *abs);
    put(pbs, SPEED_LIMIT, round(c.top_speed * 65536));
    air(&c, wheel_rpm, donor_speed, donor_push, pbs);
    opponent(&c, wheel_rpm, donor_mass, pdn);
    return 1;
}
