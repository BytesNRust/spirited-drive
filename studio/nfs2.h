/* SPDX-License-Identifier: GPL-3.0-or-later */
/* tnfs-studio nfs2: the cars of the player's own Need for Speed II SE disc (formats/nfs2.h). The disc is only read. */
#ifndef TNFS_STUDIO_NFS2_H
#define TNFS_STUDIO_NFS2_H

#include "formats/exchange.h"

/* `nfs2 list DISC`: argv[0] is "nfs2". DISC is the disc's folder (or an installed copy that keeps GAMEDATA) or its .iso. Prints a line a car, by code; a car
 * that cannot be read says why on its line. 0 with `err` when the disc has no car at all. */
int nfs2_command(int argc, char **argv, ExchangeError *err);

#endif
