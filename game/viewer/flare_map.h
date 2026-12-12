/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The colour maps of the cars' lamp halos (car_lamp_halo.c). A halo level adds one colour to every palette entry and takes the nearest usable one: 256 searches a level,
 * made every frame for every lit lamp in view (issue 417: on old machines, night in traffic). The maps of the last colours are kept */
#ifndef TNFS_VIEWER_FLARE_MAP_H
#define TNFS_VIEWER_FLARE_MAP_H

#include <stdint.h>

#define FLARE_MAP_SLOTS 64

/* every entry of `palette` to the usable entry nearest its colour plus `add` (clamped at 255); `skip` (the lamp's own entry) and the unusable entries to themselves */
void flare_map_get(const uint8_t palette[768], const uint8_t usable[256], int skip, const int add[3], uint8_t out[256]);

/* how many maps have been searched since the start (the tests') */
unsigned flare_map_built(void);

#endif
