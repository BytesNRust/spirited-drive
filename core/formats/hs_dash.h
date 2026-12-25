/* SPDX-License-Identifier: GPL-3.0-or-later */
/* port: a High Stakes car's cabin (dash.fce, an FCE4, and dash00.tga inside its CAR.VIV, on the player's own disc), drawn from the
 * driver's eye (the mesh's dummy with no name) into what an NFS III dashboard is: a 640 x 480 board with a see-through windscreen, the
 * steering wheel apart and the two dials read from the needles (":.._MPH (0.0 to 0.7)": it turns that much of a circle), so that
 * nfs3_cockpit and nfs3_dash_template serve both. */
#ifndef TNFS_HS_DASH_H
#define TNFS_HS_DASH_H

#include "formats/nfs3.h"
#include "formats/nfs3_dash.h"

/* what a painted dial reads where the mesh's needle rests (`rest`) and where its full turn takes it (`end`): the disc's mesh only says how far the needles turn.
 * A scale painted past that says where it stops (`max`; 0 = `end`): the needle goes on to there. */
/* Some meshes' needle is only a pointer at its dial's rim: `hub` then says where the painted dial is on the screen (its centre, the needle's length, the
 * angle of the painted 0, clockwise from the right, and the degrees from there to `end`); radius 0 = from the needle. */
typedef struct { int x, y, radius, zero, sweep; } HsHub;
typedef struct { int rest, end, max; HsHub hub; } HsScale;
/* speed in km/h when `kmh`, else mph; `figures.w` > 0: a digital speedometer, `speed` unused */
typedef struct { HsScale speed, rpm; int kmh; DashFigures figures; } HsDials;

/* 1; 0 with `err` and `out`
 * empty (no eye, no wheel, a digital speedometer with no figures given). `paint` (NULL for none) is the car's colour, for the parts of its body seen from inside. */
int hs_dash_read(const uint8_t *fce, size_t fce_size, const uint8_t *tga, size_t tga_size, HsDials dials, const Nfs3Colour *paint, Nfs3Dash *out, ExchangeError *err);

#endif
