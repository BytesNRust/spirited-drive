/* SPDX-License-Identifier: GPL-3.0-or-later */
/* tnfs-studio car wheel: the wheels of a car piece from one picture, and their size (formats/car_wheel_set.h). */
#ifndef TNFS_STUDIO_CAR_WHEEL_H
#define TNFS_STUDIO_CAR_WHEEL_H

#include "formats/exchange.h"

/* argv[0] is "car", argv[1] "wheel". 0 with `err` filled on failure. */
int car_wheel_command(int argc, char **argv, ExchangeError *err);

#endif
