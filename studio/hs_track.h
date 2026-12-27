/* A High Stakes track of the user's own disc (folder or .iso/.bin) as a circuit piece: its road (formats/hs_road.h) over a CD slot's scenery. */
#ifndef TNFS_STUDIO_HS_TRACK_H
#define TNFS_STUDIO_HS_TRACK_H

#include "formats/exchange.h"

/* Whether `track` is one of the disc's folder names (DATA/TRACKS/<NAME>), any case. */
int hs_track_known(const char *track);

/* The tracks of the disc (the folders that hold a road): up to `cap` numbers, each a place in the disc's list of names, rising. How many; 0 with
 * `err` when there is none. */
int hs_disc_tracks(const char *disc, int *numbers, int cap, ExchangeError *err);
/* The folder of track `number` of hs_disc_tracks ("PARK"), NULL when out of the list. */
const char *hs_track_folder(int number);

/* As nfs3_track_import (studio/nfs3.h), for the folder `track` of hs_track_known: 1, or 0 with err and nothing written. */
int hs_track_import(const char *disc, const char *track, const char *donor, const char *data, const char *id, const char *name, const char *piece, int force,
                    ExchangeError *err);

#endif
