/* SPDX-License-Identifier: GPL-3.0-or-later */
/* port: an NFS III car's dashboard (dash.qfs inside its car.viv, on the player's own disc): a 640 x 480 board with a see-through windscreen
 * ("0000", with its needles' places after it), and the whole steering wheel ("0001"). Made into the game's cockpit files with a CD car's as
 * the donor, and into the picture a wide version is painted on. */
#ifndef TNFS_NFS3_DASH_H
#define TNFS_NFS3_DASH_H

#include "formats/cockpit_make.h"

enum { NFS3_ART_W = 1344, NFS3_ART_H = 576, NFS3_ART_X = 352, NFS3_ART_Y = 96 };

/* a digital speedometer, which the disc does not lay out: where the game writes the speed (mod.ini speed_digits: the hundreds figure's corner and the step
 * to the next) and the figures to draw, their size and colours (RGB) */
typedef struct { int x, y, step, w, h; uint8_t lit[3], dark[3]; } DashFigures;

typedef struct {
    uint8_t *board;                      /* RGBA, 640 x 480 (malloc'd) */
    uint8_t *wheel;                      /* RGBA, wheel_w x wheel_h (malloc'd) */
    int wheel_w, wheel_h;
    int pivot_x, pivot_y;                /* the wheel's centre within its picture */
    int at_x, at_y;                      /* and on the screen */
    CockpitDial speedo, tach;
    int kmh;                             /* the unit painted on the speedometer */
    int mirror_frame;                    /* 1 the cabin has no mirror housing: one is drawn (CockpitMake) */
    uint8_t *wide;                       /* RGBA, NFS3_ART_W x NFS3_ART_H, the same view wider, when the source holds more (malloc'd); or NULL */
    DashFigures figures;                 /* w 0: the speedometer is a needle */
    const CockpitMarks *tach_marks;      /* NULL: the rev counter's painted marks are even; the caller's, kept until the cockpit is made */
} Nfs3Dash;

/* `bytes` is dash.qfs, packed or not. 1; 0 with `err` and `out` empty (the digital dashboards have no needles). */
int nfs3_dash_read(const uint8_t *bytes, size_t size, Nfs3Dash *out, ExchangeError *err);
/* a digital dashboard's: no needles on the board, so `figures` and the rev counter's needle `tach` are the caller's */
int nfs3_dash_read_digital(const uint8_t *bytes, size_t size, const DashFigures *figures, const CockpitDial *tach, Nfs3Dash *out, ExchangeError *err);
/* `figures` for the speed; the speedometer's needle, which the game then leaves out, is placed so its box covers them */
void nfs3_dash_set_figures(Nfs3Dash *d, const DashFigures *figures);
void nfs3_dash_free(Nfs3Dash *d);

/* the game's files. `kmh` 1 for GDASH, 0 for DASH: the art is the same, only the marks' step changes. */
int nfs3_cockpit(const Nfs3Dash *dash, const uint8_t *donor, size_t donor_size, int kmh, CockpitFiles *out, ExchangeError *err);

/* RGBA, NFS3_ART_W x NFS3_ART_H, the board at (NFS3_ART_X, NFS3_ART_Y) in its true colours (malloc'd); NULL without memory */
uint8_t *nfs3_dash_template(const Nfs3Dash *dash);

#endif
