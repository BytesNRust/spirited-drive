/* The dashboard's picture with a car's radar detector on it (radar_box.h), as Studio shows it to place one: the 640x480 art of a cockpit bank
 * (SIMDATA/DASH/<stem>DH.FSH) with its lights dark where the game draws them. */
#ifndef TNFS_RADAR_DASH_H
#define TNFS_RADAR_DASH_H

#include "formats/radar_box.h"

#include <stddef.h>
#include <stdint.h>

/* `rgba` takes RADAR_SCREEN_W x RADAR_SCREEN_H pixels: the dash art, and over it the lights as `at` has them: at the dash's own places, moved
 * with their box behind them, or none. `own` takes where the dash has them (the box's centre). 1; 0 when the bank is not a cockpit with lights. */
int radar_dash_picture(const uint8_t *bank, size_t size, RadarBox at, uint8_t *rgba, RadarBox *own);

#endif
