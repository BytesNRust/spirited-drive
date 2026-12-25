/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A car piece's own cockpit from the player's own art: `tnfs-studio car dash-new PIECE DIR`, DIR holding dash.png (640 x 480, see-through where
 * the road shows), wheel.png (its middle the hub) and dash.ini (formats/dash_spec.h). */
#ifndef TNFS_STUDIO_DASH_NEW_H
#define TNFS_STUDIO_DASH_NEW_H

#include "formats/exchange.h"

/* argv[0] "dash-new" */
int dash_new_command(int argc, char **argv, ExchangeError *err);

#endif
