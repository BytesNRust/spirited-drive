/* SPDX-License-Identifier: GPL-3.0-or-later */
/* port: see nfs3_physics.h. The units are the race's (game/race/car_specs.h); carp.txt's are kg, m, m/s, rpm and Nm. */
#include "formats/nfs3_physics.h"

#include "formats/nfs3.h"
#include "formats/race_record.h"


enum {
    BINS = RACE_SPEC_BINS,
    CARP_POINTS = 41, CARP_STEP = 256, HS_POINTS = 21, HS_STEP = 500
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

static double curve_at(const void *carp, double rpm) { return torque_at(carp, rpm); }

int nfs3_physics_apply(const uint8_t *carp, size_t size, uint8_t pbs[PBS_SIZE], uint8_t pdn[PDN_SIZE], int *abs, ExchangeError *err)
{
    Carp c;
    if (!read_carp(carp, size, &c, err)) return 0;
    RaceSpec s = { .mass = c.mass, .front_drive = c.front_drive, .front_brake = c.front_brake, .wheelbase = c.wheelbase, .abs = c.abs > 0,
                   .wheel_rpm = c.wheel_rpm[2] / c.ratio[2], .final = c.final, .idle = c.idle, .redline = c.redline, .top_speed = c.top_speed,
                   .gears = (int)c.gears, .torque = curve_at, .curve = &c };
    for (int g = 0; g < BINS; ++g) s.ratio[g] = c.ratio[g], s.efficiency[g] = c.efficiency[g];
    if (!race_spec_apply(&s, pbs, pdn, err)) return 0;
    *abs = c.abs > 0;
    return 1;
}
