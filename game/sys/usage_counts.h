/* SPDX-License-Identifier: GPL-3.0-or-later */
/* port: usage statistics v2's counts of a session, told in its "session_end" (port_usage.h). Numbers in memory alone, so that any screen can count
 * itself without the rest of the statistics behind it; nothing is kept or sent from here. */
#ifndef TNFS_USAGE_COUNTS_H
#define TNFS_USAGE_COUNTS_H

#include "update/usage.h"

/* a screen opened, a replay watched or saved, the update notice ("shown", then "opened" if it is) */
void port_usage_screen(UsageScreen screen);
void port_usage_replay_seen(void);
void port_usage_replay_saved(void);
void port_usage_update_notice(const char *what);

typedef struct {
    unsigned screens;    /* bits 1 << UsageScreen */
    int replays_seen, replays_saved;
    const char *update;  /* "shown" "opened" or NULL */
} UsageCounts;

UsageCounts usage_counts(void);
void usage_counts_reset(void);

#endif
