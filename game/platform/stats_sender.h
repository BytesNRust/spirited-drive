/* SPDX-License-Identifier: GPL-3.0-or-later */
/* Where the anonymous counters (game/sys/port_stats.h) go: our API, or the log in a development build with TNFS_STATS_DRYRUN=<version>. */
#ifndef TNFS_PLATFORM_STATS_SENDER_H
#define TNFS_PLATFORM_STATS_SENDER_H

/* once, before the first event */
void stats_sender_set(void);

#endif
