/* SPDX-License-Identifier: GPL-3.0-or-later */
/* port: the four tyre frames of a car (tyr1..tyr4, game/race/car_wheels.c picks one by speed) made from one wheel picture, as
 * the CD's art does it: still, swirled (turning), the swirl turned on a little, and swirled into rings (fast). */
#ifndef TNFS_CAR_WHEEL_ART_H
#define TNFS_CAR_WHEEL_ART_H

#include <stdint.h>

enum { CAR_WHEEL_FRAMES = 4 };

/* frame `frame` (0 to CAR_WHEEL_FRAMES - 1) into `out` (size x size RGBA) of the wheel in `rgba` (w x h), which fills it: clear
 * outside the wheel's circle, the tyre (outside the rim) as it is in every frame */
void car_wheel_frame(const uint8_t *rgba, int w, int h, int frame, int size, uint8_t *out);

#endif
