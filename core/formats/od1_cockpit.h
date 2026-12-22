/* SPDX-License-Identifier: GPL-3.0-or-later */
/* port: the game's cockpit files (<stem>DH.fsh and .fmm, game/race/cockpit_load.c) made of an Over Drivin' PS1 dashboard (formats/od1_dash.h) and of
 * a CD car's dashboard, the donor: what the PS1 disc does not have (the gear gate, the radar's lights, the knob, the mirror's and the lights'
 * places) is the donor's. */
#ifndef TNFS_OD1_COCKPIT_H
#define TNFS_OD1_COCKPIT_H

#include "formats/od1_dash.h"

/* A dial on the 640 x 480 screen: the needle's centre and length, the angle of its zero (degrees, 0 to the right, clockwise), how far it turns for
 * 100 units of what it shows (km/h, or rpm / 10) and its whole sweep. */
typedef struct {
    int x, y, radius;
    int zero, per_100, sweep;
} Od1Dial;

typedef struct {
    const char *code;            /* the car, as the disc names it */
    int board_x, board_y;        /* the board's top left corner, drawn twice its size */
    int wheel_x, wheel_y;        /* the wheel's centre */
    int wheel_radius;            /* half the straight wheel's height on the screen */
    Od1Dial speedo, tach;
    int mirror[4];                                     /* the box the game's mirror goes in: left, top, right, bottom */
} Od1Measures;

/* The measures of car `code`; NULL when it has none yet. */
const Od1Measures *od1_measures(const char *code);

typedef struct {
    uint8_t *fsh, *fmm;          /* malloc'd */
    size_t fsh_size, fmm_size;
} Od1Cockpit;

/* `kmh` 1 for the GDASH files, whose speedometer counts 20 km/h a mark, 0 for DASH's, 10 mph. `donor` is the CD car's DH bank. 1; 0 with `err`. */
int od1_cockpit(const Od1Dash *dash, const Od1Measures *m, const uint8_t *donor, size_t donor_size, int kmh, Od1Cockpit *out, ExchangeError *err);
void od1_cockpit_free(Od1Cockpit *c);

#endif
