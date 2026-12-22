/* SPDX-License-Identifier: GPL-3.0-or-later */
/* port: the words of an unpacked PBS (game/race/car_specs.h) that another game's car physics changes (nfs3_physics, nfs2_physics). */
#ifndef TNFS_RACE_RECORD_H
#define TNFS_RACE_RECORD_H

#include "formats/pbs.h"

#include <stdint.h>

int32_t race_record_get(const uint8_t *r, int at);
void race_record_put(uint8_t *r, int at, double v);

/* The most a record's engine pushes its wheels at `speed`, in whichever gear can go that fast: torque x gear x its efficiency x final drive x
 * wheel factor (mass and power left out: the drag is divided by the one, and the other is the donor's). 0 when no gear goes that fast. */
double race_record_push_at(const uint8_t *pbs, double speed);

/* The drag that lets the car of `pbs` reach `speed` as the donor, with `donor_push` there, reaches `donor_speed`. */
void race_record_drag(uint8_t *pbs, double speed, double donor_speed, double donor_push);

#endif
