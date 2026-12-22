/* SPDX-License-Identifier: GPL-3.0-or-later */
/* port: whether a race uses a mod installed from the catalogue (the anonymous count catalogue_race, port_stats.h) */
#ifndef TNFS_CATALOGUE_USED_H
#define TNFS_CATALOGUE_USED_H

/* 1 when, in the mode in use, a tweak of the edition in use (edition_file.h), the raced car `car_id` or the raced track `track_id` (NULL: one of the CD's) is a mod
 * the catalogue installed (catalogue.installed in the player folder, the installed version still the one it installed) */
int catalogue_used_in_race(const char *car_id, const char *track_id);

#endif
