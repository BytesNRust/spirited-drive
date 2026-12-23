/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A car piece's own cockpit written from another game's dashboard: what `od1 dash` and `nfs3 dash` share. */
#ifndef TNFS_STUDIO_DASH_PIECE_H
#define TNFS_STUDIO_DASH_PIECE_H

#include "formats/cockpit_make.h"

/* one dial unit's files, with `donor`, the DH bank of the piece's dash_from; `kmh` 1 for GDASH's */
typedef int (*DashMake)(void *ctx, const uint8_t *donor, size_t donor_size, int kmh, CockpitFiles *out, ExchangeError *err);

/* The piece's four cockpit files, all or none, from the CD's dashboard in `data`; without `force` none when one is there already. `stem`, unless
 * NULL, takes the piece's. 1; 0 with `err`. */
int piece_dash_write(const char *piece, const char *data, int force, DashMake make, void *ctx, char *stem, size_t stem_cap, ExchangeError *err);

#endif
