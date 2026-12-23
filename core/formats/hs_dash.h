/* SPDX-License-Identifier: GPL-3.0-or-later */
/* port: a High Stakes car's cabin (dash.fce, an FCE4, and dash00.tga inside its CAR.VIV, on the player's own disc), drawn from the
 * driver's eye (the mesh's dummy with no name) into what an NFS III dashboard is: a 640 x 480 board with a see-through windscreen, the
 * steering wheel apart and the two dials read from the needles (":.._MPH (0.0 to 0.7)": it turns that much of a circle), so that
 * nfs3_cockpit and nfs3_dash_template serve both. */
#ifndef TNFS_HS_DASH_H
#define TNFS_HS_DASH_H

#include "formats/nfs3_dash.h"

/* `speed` (in km/h when `kmh`, else mph) and `rpm` are what the painted dials end at: the disc's mesh only says how far the needles turn. 1; 0 with `err` and `out`
 * empty (no eye, no wheel, a digital speedometer). */
int hs_dash_read(const uint8_t *fce, size_t fce_size, const uint8_t *tga, size_t tga_size, int speed, int kmh, int rpm, Nfs3Dash *out, ExchangeError *err);

#endif
