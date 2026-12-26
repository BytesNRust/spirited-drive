/* SPDX-License-Identifier: GPL-3.0-or-later */
/* dash.ini, the text that says where a dashboard of the player's own art has its dials, wheel, mirror and gear lever (`car dash-new`).
 * Positions are pixels of the 640 x 480 picture. */
#ifndef TNFS_DASH_SPEC_H
#define TNFS_DASH_SPEC_H

#include "formats/cockpit_make.h"

#include <stdint.h>

/* speedo = X Y ZX ZY MX MY VALUE mph|kmh   the needle's centre, the painted 0, the painted VALUE, clockwise from the 0
 * tach   = X Y ZX ZY MX MY RPM
 * wheel  = X Y                             where the middle of wheel.png stands
 * mirror = LEFT TOP RIGHT BOTTOM           optional
 * lever  = none|donor                      optional, none
 * figures = X Y W H STEP LIT DARK          optional: the speed in figures of W x H instead of its needle, STEP apart, colours RRGGBB
 * revbar  = X Y W H LIT RED DARK           optional: the revs as a bar instead of the needle */
typedef struct {
    CockpitDial speedo, tach;
    int wheel_x, wheel_y;
    int has_mirror, mirror[4];
    int donor_lever;
    int figure_x, figure_y, figure_w, figure_h, figure_step;   /* figure_w 0: none */
    uint8_t figure_lit[3], figure_dark[3];
    int bar_x, bar_y, bar_w, bar_h;                            /* bar_w 0: none */
    uint8_t bar_lit[3], bar_red[3], bar_dark[3];
} DashSpec;

/* the same as the file says it: the painted points, pixels of the picture */
typedef struct {
    int speedo[6], speed, kmh;           /* centre, the painted 0, the painted `speed` */
    int tach[6], rpm;
    int wheel[2];
    int has_mirror, mirror[4];
    int donor_lever;
    int has_figures, figures[5];         /* x, y, w, h, step */
    int has_revbar, revbar[4];           /* x, y, w, h */
    uint8_t figures_rgb[2][3];           /* lit, dark */
    uint8_t revbar_rgb[3][3];            /* lit, red, dark */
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
