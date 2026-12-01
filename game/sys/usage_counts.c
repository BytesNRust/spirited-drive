/* SPDX-License-Identifier: GPL-3.0-or-later */
/* port: see usage_counts.h. */
#include "game/sys/usage_counts.h"

#include <stddef.h>
#include <string.h>

static UsageCounts counts;

void port_usage_screen(UsageScreen screen)
{
    if (screen >= 0 && screen < USAGE_SCREENS) counts.screens |= 1u << screen;
}

void port_usage_replay_seen(void) { counts.replays_seen++; }
void port_usage_replay_saved(void) { counts.replays_saved++; }

void port_usage_update_notice(const char *what)
{
    if (counts.update == NULL || strcmp(counts.update, "opened") != 0) counts.update = what;
}

UsageCounts usage_counts(void) { return counts; }
void usage_counts_reset(void) { counts = (UsageCounts){ 0 }; }
