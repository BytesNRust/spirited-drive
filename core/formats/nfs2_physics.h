/* SPDX-License-Identifier: GPL-3.0-or-later */
/* port: a Need for Speed II SE car's .dat (524 bytes, 16.16 fixed) over a donor's performance records. Read of it: the redline (0x04), the speed at
 * the redline in each gear (six from 0x08, 0 past the last) and the drive at the wheels by speed (56 from 0x24, one every 2 m/s). They give the
 * gearbox, the torque curve, the shift points and the top speed. The mass, the wheels' size, the final drive, grip, brakes, ABS and the rest stay
 * the donor's. */
#ifndef TNFS_NFS2_PHYSICS_H
#define TNFS_NFS2_PHYSICS_H

#include "formats/nfs2.h"
#include "formats/exchange.h"
#include "formats/pbs.h"
#include "formats/pdn.h"

#include <stddef.h>


/* `pbs` and `pdn` are the donor's unpacked records, changed in place (pbs_pack seals the checksum). 0 with a reason in `err` when the .dat is not
 * a playable car's or what is read of it is out of range; the records are then untouched. */
int nfs2_physics_apply(const uint8_t *dat, size_t size, uint8_t pbs[PBS_SIZE], uint8_t pdn[PDN_SIZE], ExchangeError *err);

#endif
