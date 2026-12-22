/* SPDX-License-Identifier: GPL-3.0-or-later */
/* port: a Gran Turismo 2 car's record (formats/gt2_cars.h) over a donor's performance records: mass and its shares, torque curve and redline,
 * gearbox (ratios, final drive, shift points), drive share, wheelbase, and the drag that gives the car its estimated top speed. Grip, brakes,
 * gear efficiencies, idle, ABS and the rest stay the donor's: the disc's tables have none, or none that is read. */
#ifndef TNFS_GT2_PHYSICS_H
#define TNFS_GT2_PHYSICS_H

#include "formats/exchange.h"
#include "formats/gt2_cars.h"
#include "formats/pbs.h"
#include "formats/pdn.h"

/* `pbs` and `pdn` are the donor's unpacked records, changed in place (pbs_pack seals the checksum). 0 with a reason in `err` when the car's
 * record has a value out of range; the records are then untouched. */
int gt2_physics_apply(const Gt2Car *car, uint8_t pbs[PBS_SIZE], uint8_t pdn[PDN_SIZE], ExchangeError *err);

#endif
