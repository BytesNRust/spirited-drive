/* SPDX-License-Identifier: GPL-3.0-or-later */
/* port: the game's cockpit files (<stem>DH.fsh and .fmm, game/race/cockpit_load.c) made of another game's dashboard art and of a CD car's
 * dashboard, the donor: what the art does not have (the radar's lights, the lights' places; the gear lever when asked for) is the donor's.
 * With no donor the files hold nothing of the CD's. */
#ifndef TNFS_COCKPIT_MAKE_H
#define TNFS_COCKPIT_MAKE_H

#include "formats/exchange.h"

#include <stddef.h>
#include <stdint.h>

enum { COCKPIT_SCREEN_W = 640, COCKPIT_SCREEN_H = 480, COCKPIT_PATCH_MARGIN = 6 };
enum { COCKPIT_BAR_SEGMENT = 6, COCKPIT_BAR_PITCH = 8 };   /* a rev bar's lit segments and how far apart they start */

/* A dial on the 640 x 480 screen: the needle's centre and length, the angle of its zero (degrees, 0 to the right, clockwise), how far it turns for
 * 100 units of what it shows (km/h, or rpm / 10) and its whole sweep from the zero. */
/* how thick the dark housing drawn round a mirror box is (CockpitMake's mirror_frame) */
enum { COCKPIT_MIRROR_HOUSING = 5 };

typedef struct {
    int x, y, radius;
    double zero, per_100, sweep;
} CockpitDial;

/* A dial whose painted marks are not evenly spaced: turn[i] degrees from its zero at i x `step` hundreds of what it shows (rpm / 10 or
 * km/h), straight between two, the last one's past them. */
typedef struct {
    const double *turn;
    int count;
    double step;
} CockpitMarks;

typedef struct {
    const uint8_t *screen;               /* RGBA, 640 x 480, see-through where the road shows */
    int frame_x, frame_y;                /* the wheel's frames' top left corner on the screen */
    int frame_w, frame_h;                /* and their size */
    int centre_x, centre_y;              /* the wheel's centre within a frame */
    /* the wheel, turned `degrees` clockwise about (cx, cy), drawn on a clear RGBA picture of w x h */
    void (*turn)(const void *ctx, uint8_t *rgba, int w, int h, int cx, int cy, int degrees);
    const void *ctx;
    CockpitDial speedo, tach;            /* with a patch of the margin round each inside the screen */
    const int *mirror;                   /* left, top, right, bottom; NULL keeps the donor's box */
    int kmh;                             /* 1 a speedometer mark each 20 km/h, 0 each 10 mph */
    const CockpitMarks *speedo_marks, *tach_marks;   /* NULL: even, per_100 apart */
    int donor_lever;                     /* 1 the donor's gear lever over this dashboard, 0 none */
    int mirror_frame;                    /* 1 a dark housing drawn round the mirror box: the cabin has none of its own */
    int figure_w, figure_h;              /* the size of the speed's figures (speed_digits.h) for a digital dashboard; 0 none */
    uint8_t figure_lit[3], figure_dark[3];   /* their colours, RGB */
    int bar_w, bar_h;                    /* the size of the rev bar (speed_digits.h); 0 none */
    uint8_t bar_lit[3], bar_red[3], bar_dark[3];
} CockpitMake;

/* a wheel picture of its own (RGBA) turning about its (pivot_x, pivot_y) */
typedef struct {
    const uint8_t *rgba;
    int w, h, pivot_x, pivot_y;
} CockpitWheel;

/* `make`'s frames and turning from `wheel`, its pivot at (at_x, at_y) on the screen; `wheel` outlives the make */
void cockpit_wheel_set(CockpitMake *make, const CockpitWheel *wheel, int at_x, int at_y);

typedef struct {
    uint8_t *fsh, *fmm;                  /* malloc'd */
    size_t fsh_size, fmm_size;
} CockpitFiles;

/* `donor` is the CD car's DH bank, or NULL for none: the places and the lights' pictures are then our own, the mirror framed when `in` gives no box. 1; 0 with `err`. */
int cockpit_make(const CockpitMake *in, const uint8_t *donor, size_t donor_size, CockpitFiles *out, ExchangeError *err);
void cockpit_files_free(CockpitFiles *c);

#endif
