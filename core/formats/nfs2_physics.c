/* SPDX-License-Identifier: GPL-3.0-or-later */
/* port: see nfs2_physics.h. The record's units are the race's (game/race/car_specs.h). The .dat's drive by speed is taken as each rear wheel's
 * share of the engine's torque through the gearbox: engine torque = 2 x drive x (the gear's speed at the redline) x wheel rpm / (redline x final
 * drive). On some cars it matches the published torque closely; on others (McLaren F1, GT90) it is well below. */
#include "formats/nfs2_physics.h"

#include "formats/race_record.h"

#include <math.h>

enum {
    SPEED_LIMIT = 0x038, WHEEL_RPM = 0x054, GEAR_LIMIT = 0x058, FINAL_DRIVE = 0x05c, GEAR_RATIOS = 0x068, TORQUE_POINTS = 0x088, REDLINE = 0x0ac,
    TORQUE_START = 0x0b4, CURVE = 0x0b8, SHIFT_RPM = 0x288, DRIVE_RATIOS = 0x2b8, PDN_REDLINE = 0x1c4, PDN_GEAR_SPEEDS = 0x1ac,
    RPM_STEP = 200, POINT_STRIDE = 8, MOST_POINTS = (SHIFT_RPM - CURVE) / POINT_STRIDE, FORWARD = 6, LEAST_GEARS = 4, SHIFT_BELOW = 100,
    DAT_REDLINE = 0x04, DAT_GEARS = 0x08, DAT_DRIVE = 0x24, DAT_SAMPLES = 56, SAMPLE_STEP = 2, BIN_RPM = 500, BINS = 30
};
#define BELOW_SHIFT 0.9   /* a speed this near a gear's top may already be driven in the next one */

typedef struct {
    double redline, top[FORWARD], drive[DAT_SAMPLES];
    int gears;
} Dat;

typedef struct { double rpm[BINS], torque[BINS]; int n; } Curve;

static int no(ExchangeError *err, const char *what)
{
    exchange_fail(err, "the car's .dat: %s", what);
    return 0;
}

static int read_dat(const uint8_t *dat, size_t size, Dat *d, ExchangeError *err)
{
    if (size != NFS2_DAT_BYTES) return no(err, "not a playable car's");
    d->redline = race_record_get(dat, DAT_REDLINE) / 65536.0;
    if (!(d->redline >= 3000 && d->redline <= 15000)) return no(err, "the redline is out of range");
    for (d->gears = 0; d->gears < FORWARD; d->gears++) {
        const double top = race_record_get(dat, DAT_GEARS + 4 * d->gears) / 65536.0;
        if (top == 0) break;
        if (!(top > (d->gears > 0 ? d->top[d->gears - 1] : 5) && top <= 200)) return no(err, "the gears' speeds are out of order or range");
        d->top[d->gears] = top;
    }
    if (d->gears < LEAST_GEARS) return no(err, "fewer than four gears");
    for (int k = 0; k < DAT_SAMPLES; k++) d->drive[k] = race_record_get(dat, DAT_DRIVE + 4 * k) / 65536.0;
    return 1;
}

/* the engine's torque by rpm, the mean of each BIN_RPM of the samples every gear gives */
static void torque_curve(const Dat *d, double wheel_rpm, double final, Curve *c)
{
    double rpm[BINS] = { 0 }, torque[BINS] = { 0 };
    int count[BINS] = { 0 };
    for (int k = 0; k < DAT_SAMPLES; k++) {
        const double v = SAMPLE_STEP * k + 1;
        int g = 0;
        while (g < d->gears && v >= d->top[g]) g++;
        if (g == d->gears || v > BELOW_SHIFT * d->top[g] || !(d->drive[k] > 0 && d->drive[k] < 20000)) continue;
        const double at = d->redline * v / d->top[g];
        const int bin = (int)(at / BIN_RPM);
        if (bin >= BINS) continue;
        rpm[bin] += at, torque[bin] += 2 * d->drive[k] * d->top[g] * wheel_rpm / (d->redline * final), count[bin]++;
    }
    c->n = 0;
    for (int b = 0; b < BINS; b++)
        if (count[b] > 0) c->rpm[c->n] = rpm[b] / count[b], c->torque[c->n] = torque[b] / count[b], c->n++;
}

static double torque_at(const Curve *c, double rpm)
{
    if (rpm <= c->rpm[0]) return c->torque[0];
    for (int i = 1; i < c->n; i++)
        if (rpm <= c->rpm[i]) return c->torque[i - 1] + (c->torque[i] - c->torque[i - 1]) * (rpm - c->rpm[i - 1]) / (c->rpm[i] - c->rpm[i - 1]);
    return c->torque[c->n - 1];
}

int nfs2_physics_apply(const uint8_t *dat, size_t size, uint8_t pbs[PBS_SIZE], uint8_t pdn[PDN_SIZE], ExchangeError *err)
{
    Dat d;
    if (!read_dat(dat, size, &d, err)) return 0;
    const double wheel_rpm = race_record_get(pbs, WHEEL_RPM) / 65536.0, final = race_record_get(pbs, FINAL_DRIVE) / 65536.0;
    const int donor_forward = race_record_get(pbs, GEAR_LIMIT) - 2;
    if (wheel_rpm <= 0 || final <= 0 || donor_forward < 1 || donor_forward > FORWARD)
        return no(err, "the donor's performance record has no wheel rpm, final drive or gears");
    Curve curve;
    torque_curve(&d, wheel_rpm, final, &curve);
    if (curve.n == 0) return no(err, "no drive by speed");

    const double donor_speed = pdn_i32(pdn, PDN_GEAR_SPEEDS + 4 * (FORWARD - 1)) / 65536.0, donor_push = race_record_push_at(pbs, donor_speed);
    const int32_t start = race_record_get(pbs, TORQUE_START), points = race_record_get(pbs, TORQUE_POINTS);
    for (int i = 0; i < points && i < MOST_POINTS; ++i)
        race_record_put(pbs, CURVE + POINT_STRIDE * i, round(torque_at(&curve, start + RPM_STEP * i + RPM_STEP / 2)));
    race_record_put(pbs, REDLINE, d.redline);
    race_record_put(pbs, GEAR_LIMIT, d.gears + 2);
    const int32_t efficiency = race_record_get(pbs, DRIVE_RATIOS + 4 * (donor_forward - 1));
    for (int g = 0; g < d.gears; ++g) {
        race_record_put(pbs, GEAR_RATIOS + 4 * (g + 2), round(d.redline / (d.top[g] * wheel_rpm) * 65536));
        if (g >= donor_forward) race_record_put(pbs, DRIVE_RATIOS + 4 * g, efficiency);
    }
    for (int slot = 3; slot < d.gears + 2; ++slot) race_record_put(pbs, SHIFT_RPM + 4 * slot, d.redline - SHIFT_BELOW);
    const double top = d.top[d.gears - 1];
    race_record_put(pbs, SPEED_LIMIT, round(top * 65536));
    race_record_drag(pbs, top, donor_speed, donor_push);
    race_record_put(pdn, PDN_REDLINE, d.redline * 65536);
    for (int g = 0; g < FORWARD; ++g) race_record_put(pdn, PDN_GEAR_SPEEDS + 4 * g, d.top[g < d.gears ? g : d.gears - 1] * 65536);
    return 1;
}
