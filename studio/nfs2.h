/* SPDX-License-Identifier: GPL-3.0-or-later */
/* tnfs-studio nfs2: the cars and tracks of the player's own Need for Speed II SE disc (formats/nfs2.h, formats/nfs2_road.h). The disc is only read. */
#ifndef TNFS_STUDIO_NFS2_H
#define TNFS_STUDIO_NFS2_H

#include "formats/exchange.h"
#include "studio/disc_car.h"

/* `nfs2 list DISC`: argv[0] is "nfs2". DISC is the disc's folder (or an installed copy that keeps GAMEDATA) or its .iso. Prints a line a car, by code; a car
 * that cannot be read says why on its line. 0 with `err` when the disc has no car at all.
 * `nfs2 import DISC COD PIECE`: car new (from --donor, default the Viper) with that car of the disc put into it by car import: mesh, wheels, scale,
 * picture, paint shades and colour choices; gearbox, torque, shift points and top speed from its .dat (formats/nfs2_physics.h). The mass, sounds
 * and photos stay the donor's. A traffic vehicle (no .dat) keeps all of the donor's physics. PIECE is left alone when the car cannot be read. */
int nfs2_command(int argc, char **argv, ExchangeError *err);

/* The disc's cars, in the archive's order, at most `cap`; 0 with `err` when there is none. */
int nfs2_disc_cars(const char *disc, DiscCar *out, int cap, ExchangeError *err);

/* `nfs2 track DISC TRnn PIECE`: argv[0] is "nfs2". The road of the disc's track as a circuit piece in PIECE (studio/nfs2_track.c). */
int nfs2_track_command(int argc, char **argv, ExchangeError *err);

/* The disc's track numbers (TRnn) in `numbers`, at most `cap`, and in `refused` 1 for each that cannot be imported; 0 with `err` when there is none. */
int nfs2_disc_tracks(const char *disc, int *numbers, int *refused, int cap, ExchangeError *err);

/* What `nfs2 track` does: DIR `piece` gets the road of TR<number>. `id` and `name` NULL: the track's own. 0 with `err`. `over` (NULL: not wanted) is 1 when the track that came in goes over itself. */
int nfs2_track_import(const char *disc, int number, const char *donor, const char *data, const char *id, const char *name, const char *piece, int force,
                      int *over, ExchangeError *err);

#endif
