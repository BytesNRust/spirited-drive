/* SPDX-License-Identifier: GPL-3.0-or-later */
/* port: a Need for Speed III car's carp.txt (formats/nfs3.h) over a donor's performance records: mass and its shares, engine (torque curve, idle,
 * redline), gearbox (ratios, efficiencies, final drive, shift points), drive and brake shares, ABS, wheelbase, and the drag that gives the car its top speed. Grip,
 * steering, brakes' strength and the rest stay the donor's. */
#ifndef TNFS_NFS3_PHYSICS_H
#define TNFS_NFS3_PHYSICS_H

#include "formats/exchange.h"
#include "formats/pbs.h"
#include "formats/pdn.h"

/* `pbs` and `pdn` are the donor's unpacked records, changed in place (pbs_pack seals the checksum). `abs` receives whether the car has ABS.
 * 0 with a reason in `err` when carp.txt lacks a needed entry or has one out of range; the records are then untouched. */
int nfs3_physics_apply(const uint8_t *carp, size_t size, uint8_t pbs[PBS_SIZE], uint8_t pdn[PDN_SIZE], int *abs, ExchangeError *err);

#endif
