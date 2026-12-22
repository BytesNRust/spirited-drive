/* SPDX-License-Identifier: GPL-3.0-or-later */
/* tnfs-studio gt2: the cars of the player's own Gran Turismo 2 disc (formats/gt2_vol.h). The disc is only read. */
#ifndef TNFS_STUDIO_GT2_H
#define TNFS_STUDIO_GT2_H

#include "disc_car.h"
#include "formats/exchange.h"

/* `gt2 list DISC` and `gt2 import DISC CODE PIECE`: argv[0] is "gt2". DISC is the disc's folder (the one that holds GT2.VOL), its .iso or its
 * raw .bin. import: car new (from --donor, default the Viper) with that car's mesh, wheels and picture put into it by car import; PIECE is left
 * alone when the car cannot be read. list prints a line a car that has a model. 0 with `err` on failure. */
int gt2_command(int argc, char **argv, ExchangeError *err);

/* The disc's cars with a model, as Studio's Import lists them: their number, at most `cap`; 0 with `err` when there is none. */
int gt2_disc_cars(const char *disc, DiscCar *out, int cap, ExchangeError *err);

#endif
