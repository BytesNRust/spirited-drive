/* SPDX-License-Identifier: GPL-3.0-or-later */
/* port: usage statistics v2's "race_end" from the game's own words (central_glue_results.c reads them). */
#ifndef TNFS_USAGE_RACE_H
#define TNFS_USAGE_RACE_H

#include "game/viewer/drive_told.h"
#include "update/usage.h"

typedef struct {
    int track, car;                  /* formats/stock_content.h's numbers (10 Lunar Springs), -1 an added one */
    const char *mode;                /* port_profile_key */
    int race_type;                   /* race_settings.h's RACE_* */
    int over, end_request;           /* the drive's end: TrackViewerResults */
    int place;                       /* 0 first */
    int seconds;
    int racers;
    int mirror, rally, cheats;
    int automatic;
    int linked, host, watching;      /* a link game's race */
    int humans, lost, others_dropped;
    int has_progress, progress;      /* DriveTold's */
    int first;                       /* the install's first race */
    DriveTold told;
} UsageRaceRaw;

UsageRaceEnd usage_race_of(const UsageRaceRaw *r);

/* "net_try"'s "found": "direct" for a game at the IP of one of `hosts` ("a.b.c.d:port", NULL-terminated or NULL: --net-host), else "lan".
 * `address` is the UDP driver's: the IP's four bytes first. Nothing of either leaves the machine. */
const char *usage_net_found(const uint8_t *address, const char *const *hosts);

#endif
