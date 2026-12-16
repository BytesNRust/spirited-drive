/* SPDX-License-Identifier: GPL-3.0-or-later */
/* port: the wheels of a car that is made already (car wheel; the Studio's Wheels... window): its tyre frames made again from one
 * picture of a wheel (car_wheel_art.h) and its wheels made bigger or smaller. */
#ifndef TNFS_CAR_WHEEL_SET_H
#define TNFS_CAR_WHEEL_SET_H

#include "formats/exchange.h"

#include <stddef.h>
#include <stdint.h>

/* `cfm` with, in both models: the bitmaps tire1..tire4 name made from the wheel `png` (png_len 0: they stay; one bitmap for all four
 * takes the still frame), and the wheels `percent` of their present size (100: as they are), about their middle and still on the
 * ground, the dark disc, the wall across the axle and the steering's offsets with them. A new CFM, malloc'd; 0 with the reason in
 * `err` (a model with no tyres). */
int car_wheel_set(const uint8_t *cfm, size_t len, const uint8_t *png, size_t png_len, int percent, uint8_t **out, size_t *out_len,
                  ExchangeError *err);

#endif
