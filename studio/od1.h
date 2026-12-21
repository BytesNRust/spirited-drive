/* SPDX-License-Identifier: GPL-3.0-or-later */
/* tnfs-studio od1: the cars of the player's own Over Drivin' Skyline Memorial (PlayStation) disc (formats/od1.h). The disc is only read. */
#ifndef TNFS_STUDIO_OD1_H
#define TNFS_STUDIO_OD1_H

#include "disc_car.h"
#include "formats/exchange.h"

/* Up to `cap` cars of the disc, by code. Reads every car: not for every frame. How many; 0 with `err` when there is none. */
int od1_disc_cars(const char *disc, DiscCar *out, int cap, ExchangeError *err);

/* `od1 list DISC`: argv[0] is "od1". DISC is the disc's folder (its Z<CODE>.VSM files, or its image inside) or its image (.iso, or the raw .bin of a PlayStation disc).
 * Prints a line a car, in the order of the names; a car that cannot be read says why on its line. 0 with `err` when there is no car at all. */
/* `od1 import DISC COD PIECE`: car new (from --donor, default the Viper) as a piece, with the car of the disc put into it: its CFM from the PS1 meshes
 * and pictures, its PDN and PBS as the disc has them. Nothing is made when the car cannot be read. */
int od1_command(int argc, char **argv, ExchangeError *err);

#endif
