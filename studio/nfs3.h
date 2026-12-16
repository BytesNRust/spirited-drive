/* SPDX-License-Identifier: GPL-3.0-or-later */
/* tnfs-studio nfs3: the cars of the player's own Need for Speed III disc (formats/nfs3.h). Read only. */
#ifndef TNFS_STUDIO_NFS3_H
#define TNFS_STUDIO_NFS3_H

#include "formats/exchange.h"

/* `nfs3 list DISC`: argv[0] is "nfs3". DISC is the disc's folder (or an installed copy that keeps GAMEDATA) or its .iso. Prints a line a car,
 * in the order of their folders; a car that cannot be read says why on its line. 0 with `err` when there is no car at all. */
int nfs3_command(int argc, char **argv, ExchangeError *err);

#endif
