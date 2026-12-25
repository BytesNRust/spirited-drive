/* SPDX-License-Identifier: GPL-3.0-or-later */
/* tnfs-studio nfs3: the cars of the player's own Need for Speed III or High Stakes disc (formats/nfs3.h). The disc is only read. */
#ifndef TNFS_STUDIO_NFS3_H
#define TNFS_STUDIO_NFS3_H

#include "disc_car.h"
#include "formats/exchange.h"

#include <stddef.h>
#include <stdint.h>

typedef DiscCar Nfs3Entry;   /* the name is the disc's (fedata.eng), else the code */

/* Up to `cap` cars of the disc, in the order of their folders. Reads every CAR.VIV: not for every frame. How many; 0 with `err` when there is none. */
int nfs3_disc_cars(const char *disc, Nfs3Entry *out, int cap, ExchangeError *err);
/* The first showroom picture of the car, `*w` x `*h` x 3 bytes, malloc'd; NULL when the disc has none. */
uint8_t *nfs3_disc_photo(const char *disc, const char *code, int *w, int *h);

/* The file `rel` (GAMEDATA/...) of the disc, folder or .iso, malloc'd; NULL when it is not there or the disc cannot be opened (`err`). */
uint8_t *nfs3_disc_read(const char *disc, const char *rel, size_t *size, ExchangeError *err);
/* `nfs3 track DISC TRKnnn|NAME PIECE` (nfs3_track.c): the road of that track as a circuit piece over a track of the player's CD (--donor, default AL1),
 * which gives the ground and the art. argv[0] is "nfs3". */
int nfs3_track_command(int argc, char **argv, ExchangeError *err);
/* The tracks of the disc (the TRKnnn folders that hold a road): up to `cap` numbers, rising. How many; 0 with `err` when there is none. */
int nfs3_disc_tracks(const char *disc, int *numbers, int cap, ExchangeError *err);
/* The disc's own name for its track `number` ("NFS III Hometown"), "NFS III TRKnnn" past them. */
void nfs3_track_name(int number, char *out, size_t cap);
/* Track `number` of the disc as a circuit piece in `piece`, over the track `donor` of the CD folder `data`; `id` and `name` NULL: nfs3-trknnn and
 * the disc's own name for it (nfs3_track_name). 0 with `err`. */
int nfs3_track_import(const char *disc, int number, const char *donor, const char *data, const char *id, const char *name, const char *piece, int force,
                      ExchangeError *err);
/* `nfs3 import DISC COD PIECE`: car new (from --donor, default the Viper) with that car of the disc put into it by car import: mesh, wheels,
 * scale, picture and paint shades. PIECE is left alone when the car cannot be read.
 * `nfs3 list DISC`: argv[0] is "nfs3". DISC is the disc's folder (or an installed copy that keeps GAMEDATA) or its .iso. Prints a line a car,
 * in the order of their folders; a car that cannot be read says why on its line. 0 with `err` when there is no car at all. */
int nfs3_command(int argc, char **argv, ExchangeError *err);

#endif
