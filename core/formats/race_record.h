/* SPDX-License-Identifier: GPL-3.0-or-later */
/* port: the words of an unpacked PBS (game/race/car_specs.h) that another game's car physics changes (nfs3_physics, nfs2_physics). */
#ifndef TNFS_RACE_RECORD_H
#define TNFS_RACE_RECORD_H

#include "formats/exchange.h"
#include "formats/pbs.h"
#include "formats/pdn.h"

#include <stdint.h>

int32_t race_record_get(const uint8_t *r, int at);
void race_record_put(uint8_t *r, int at, double v);

/* The most a record's engine pushes its wheels at `speed`, in whichever gear can go that fast: torque x gear x its efficiency x final drive x
 * wheel factor (mass and power left out: the drag is divided by the one, and the other is the donor's). 0 when no gear goes that fast. */
double race_record_push_at(const uint8_t *pbs, double speed);

/* The drag that lets the car of `pbs` reach `speed` as the donor, with `donor_push` there, reaches `donor_speed`. */
void race_record_drag(uint8_t *pbs, double speed, double donor_speed, double donor_push);

enum { RACE_SPEC_BINS = 8 };   /* per-gear rows: reverse, neutral, six forward */

/* another game's car, as far as the race's records take it: kg, m, m/s, rpm and Nm */
typedef struct {
    double mass, front_drive, front_brake /* shares, 0..1 */, wheelbase, abs, wheel_rpm /* rpm per m/s at ratio 1 */, final, idle, redline,
        top_speed;
    int gears;   /* rows in use: reverse, neutral and the forward ones */
    double ratio[RACE_SPEC_BINS], efficiency[RACE_SPEC_BINS];
    double (*torque)(const void *curve, double rpm);
    const void *curve;
} RaceSpec;

/* `spec` over the donor's unpacked records, in place (pbs_pack seals the checksum). 0 with a reason in `err`, and nothing changed, when the
 * donor's record has no mass, wheel rpm or final drive. */
int race_spec_apply(const RaceSpec *spec, uint8_t pbs[PBS_SIZE], uint8_t pdn[PDN_SIZE], ExchangeError *err);

#endif
