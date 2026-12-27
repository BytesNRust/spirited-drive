/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A car piece's own cockpit written from another game's dashboard: what `od1 dash` and `nfs3 dash` share. */
#ifndef TNFS_STUDIO_DASH_PIECE_H
#define TNFS_STUDIO_DASH_PIECE_H

#include "formats/cockpit_make.h"

/* one dial unit's files, with `donor`, the DH bank of the piece's dash_from; `kmh` 1 for GDASH's */
typedef int (*DashMake)(void *ctx, const uint8_t *donor, size_t donor_size, int kmh, CockpitFiles *out, ExchangeError *err);

/* The DH bank a piece's cockpit is loaded from: its own SIMDATA/DASH/<stem>DH.FSH, else its dash_from's on the CD data in `data`; NULL with `err`.
 * free() it. */
uint8_t *piece_dash_bank(const char *piece, const char *data, const char *stem, const char *dash_from, size_t *size, ExchangeError *err);

/* DIR/<stem>.png of a w x h RGBA picture to paint a wide dashboard on; frees `rgba`, which may be NULL (no memory). 1; 0 with `err`. */
int dash_art_write(const char *dir, const char *stem, uint8_t *rgba, int w, int h, ExchangeError *err);

/* The piece's four cockpit files, all or none, from the CD's dashboard in `data` (NULL: none, `make` gets no donor); without `force` none when one is there already. `stem`, unless
 * NULL, takes the piece's. 1; 0 with `err`. */
int piece_dash_write(const char *piece, const char *data, int force, DashMake make, void *ctx, char *stem, size_t stem_cap, ExchangeError *err);

#endif
