/* SPDX-License-Identifier: GPL-3.0-or-later */
/* port: a Gran Turismo 2 car (formats/gt2_model.h) as what `car import` takes: the same pieces as a Need for Speed III one (formats/nfs3_model.h).
 *  - the car is turned so that its front is at -z, the lowest wheel on y 0; metres;
 *  - the near body is the first level of detail, the far one the second (else the first); only textured faces are kept;
 *  - a texel of colour 0 is clear, so that a decal shows the body under it;
 *  - of faces that share their corners, the more see-through ones are decals, moved a little outward to be drawn over the body;
 *  - the four wheels are one flat face each, `radius` in size;
 *  - the first paint's picture, its shades made from the body's commonest colour. With two or more paints of different colours they are
 *    the card's Color choices (paints), painted where they differ from the first (the mask), each named by its hue;
 *  - the palettes' marked entries (`lights`) are the mask's lamps: headlights in the front, brake, position and reversing in the back. */
#ifndef TNFS_GT2_CAR_MODEL_H
#define TNFS_GT2_CAR_MODEL_H

#include "formats/gt2_model.h"
#include "formats/nfs3_model.h"

/* `radius` is the tyres' in metres (0: 0.31). 0 with a reason in `err` when the car has no textured face; `out` is then empty.
 * Free with nfs3_model_free. */
int gt2_car_model_make(const Gt2Mesh *mesh, const Gt2Picture *picture, float radius, Nfs3Model *out, ExchangeError *err);

#endif
