/* SPDX-License-Identifier: GPL-3.0-or-later */
/* port: an NFS II SE car's dashboard (GAMEDATA/DASHHUD/PC/DSHnn.QFS on the player's own disc): a 640 x 480 board with a see-through
 * windscreen ("dash", with its needles' places and a mark for each number after it), the mirror ("mirr") and the steering wheel drawn
 * turned in eleven pictures ("00cc", "04cc".."38cc" to the left, "04cw".."38cw" to the right). Made into the game's cockpit files, with a CD
 * car's as the donor or with none, and into the picture a wide version is painted on. */
#ifndef TNFS_NFS2_DASH_H
#define TNFS_NFS2_DASH_H

#include "formats/cockpit_make.h"

enum { NFS2_ART_W = 1344, NFS2_ART_H = 576, NFS2_ART_X = 352, NFS2_ART_Y = 96, NFS2_POSTURES = 11, NFS2_MARKS_MOST = 16 };

typedef struct {
    uint8_t *board;                      /* RGBA, 640 x 480, the mirror painted on it (malloc'd) */
    uint8_t *postures;                   /* RGBA, NFS2_POSTURES pictures of wheel_w x wheel_h: straight, the left ones, the right ones (malloc'd) */
    int wheel_x, wheel_y, wheel_w, wheel_h;   /* their place on the screen */
    int mirror[4];                       /* the mirror's glass: left, top, right, bottom; all 0 without one */
    CockpitDial speedo, tach;
    /* the dials' marks, degrees turned from the zero: a mark each 30 km/h (whatever unit is painted) and each 1000 rpm */
    double speedo_turn[NFS2_MARKS_MOST], tach_turn[NFS2_MARKS_MOST];
    int speedo_marks, tach_marks;
} Nfs2Dash;

/* `bytes` is DSHnn.QFS, packed or not. 1; 0 with `err` and `out` empty (the digital dashboard has no needles). */
int nfs2_dash_read(const uint8_t *bytes, size_t size, Nfs2Dash *out, ExchangeError *err);
void nfs2_dash_free(Nfs2Dash *d);
/* bodywork drawn in pure green (the Mach III's) painted with the car's colour, shaded by the green's level */
void nfs2_dash_paint(Nfs2Dash *d, const uint8_t rgb[3]);
/* the game's files. `kmh` 1 for GDASH, 0 for DASH: the art is the same, only the marks' step changes. */
int nfs2_cockpit(const Nfs2Dash *dash, const uint8_t *donor, size_t donor_size, int kmh, CockpitFiles *out, ExchangeError *err);
/* RGBA, NFS2_ART_W x NFS2_ART_H, the board at (NFS2_ART_X, NFS2_ART_Y) in its true colours (malloc'd); NULL without memory */
uint8_t *nfs2_dash_template(const Nfs2Dash *dash);

#endif
