/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The collision box of an imported car (port): its length and width from its own model, not the donor's records. */
#ifndef TNFS_CAR_BOX_H
#define TNFS_CAR_BOX_H

#include "formats/mesh.h"
#include "formats/pbs.h"
#include "formats/pdn.h"

#include <stddef.h>

#include <stdint.h>

/* The half width of the body in the mesh's units: the largest |x| that the surface keeps over three twentieths of its length, so a wing
 * mirror (short along z) does not count. `edges` are pairs of indexes into `v`. */
int32_t car_box_half_width(const MeshVertex *v, uint32_t vertices, const uint32_t (*edges)[2], uint32_t edge_count);

/* The box of the model in `cfm` (the piece's file, packed or not), in the race's units: half[0] the half width without its mirrors, half[1]
 * the half height, half[2] the half length. 0 when it cannot be read. */
int car_box_measure(const uint8_t *cfm, size_t size, int32_t half[3]);
/* `half` into the car's records: the PDN's three half sizes (its own height kept when it has one) and the PBS's length and width */
void car_box_apply(const int32_t half[3], uint8_t pbs[PBS_SIZE], uint8_t pdn[PDN_SIZE]);

#endif
