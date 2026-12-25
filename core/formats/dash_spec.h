/* SPDX-License-Identifier: GPL-3.0-or-later */
/* dash.ini, the text that says where a dashboard of the player's own art has its dials, wheel, mirror and gear lever (`car dash-new`).
 * Positions are pixels of the 640 x 480 picture. */
#ifndef TNFS_DASH_SPEC_H
#define TNFS_DASH_SPEC_H

#include "formats/cockpit_make.h"

/* speedo = X Y ZX ZY MX MY VALUE mph|kmh   the needle's centre, the painted 0, the painted VALUE, clockwise from the 0
 * tach   = X Y ZX ZY MX MY RPM
 * wheel  = X Y                             where the middle of wheel.png stands
 * mirror = LEFT TOP RIGHT BOTTOM           optional
 * lever  = none|donor                      optional, none */
typedef struct {
    CockpitDial speedo, tach;
    int wheel_x, wheel_y;
    int has_mirror, mirror[4];
    int donor_lever;
} DashSpec;

/* the same as the file says it: the painted points, pixels of the picture */
typedef struct {
    int speedo[6], speed, kmh;           /* centre, the painted 0, the painted `speed` */
    int tach[6], rpm;
    int wheel[2];
    int has_mirror, mirror[4];
    int donor_lever;
} DashPoints;

/* where a new dashboard's points start */
void dash_points_default(DashPoints *out);
/* 1; 0 with `err` naming the line */
int dash_points_read(const char *text, size_t len, DashPoints *out, ExchangeError *err);
/* dash.ini's text into `out`; its length, 0 when `cap` is too small */
size_t dash_points_write(const DashPoints *p, char *out, size_t cap);

/* `text` of `len` bytes; blank lines and lines starting with # are skipped. 1; 0 with `err` naming the line. */
int dash_spec_read(const char *text, size_t len, DashSpec *out, ExchangeError *err);

#endif
