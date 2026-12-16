/* SPDX-License-Identifier: GPL-3.0-or-later */
/* The tyre frames from one wheel picture. See car_wheel_art.h. */
#include "formats/car_wheel_art.h"

#include <math.h>
#include <string.h>

enum { SUB = 4, CLEAR_UNDER = 128 };

static const double DEGREE = 3.14159265358979 / 180;
static const double RIM = 0.82;   /* of the radius: where the swirl has died out */

/* a frame's swirl, degrees: at the hub `swirl` (times the square of the way in from the rim), of which each pixel averages the
 * shares from `from` to 1; `turn` the whole rim turned on; `smear` averaged over that many degrees of turn */
typedef struct { double swirl, from, turn, smear; int steps; } Frame;
static const Frame FRAMES[CAR_WHEEL_FRAMES] = {
    { 0, 1, 0, 0, 1 },          /* still */
    { 120, 0.35, 0, 10, 32 },   /* turning, a little smeared */
    { 120, 0.35, 45, 10, 32 },  /* turning, 45 degrees on */
    { 300, 0.3, 0, 70, 48 },    /* fast: rings */
};

/* the picture at (x, y) texels, colour times alpha, added to `sum`; outside it, the edge */
static void sample(const uint8_t *rgba, int w, int h, double x, double y, double sum[4])
{
    x -= 0.5, y -= 0.5;
    const int x0 = (int)floor(x), y0 = (int)floor(y);
    for (int j = 0; j < 2; j++)
        for (int i = 0; i < 2; i++) {
            const int px = x0 + i < 0 ? 0 : x0 + i >= w ? w - 1 : x0 + i, py = y0 + j < 0 ? 0 : y0 + j >= h ? h - 1 : y0 + j;
            const uint8_t *c = rgba + 4 * ((size_t)py * (size_t)w + (size_t)px);
            const double part = (i ? x - x0 : 1 - (x - x0)) * (j ? y - y0 : 1 - (y - y0)) * c[3] / 255.0;
            for (int k = 0; k < 3; k++) sum[k] += c[k] * part;
            sum[3] += 255 * part;
        }
}

void car_wheel_frame(const uint8_t *rgba, int w, int h, int frame, int size, uint8_t *out)
{
    const Frame *f = &FRAMES[frame];
    for (int y = 0; y < size; y++)
        for (int x = 0; x < size; x++) {
            double sum[4] = { 0, 0, 0, 0 };
            int taken = 0;
            for (int s = 0; s < SUB * SUB; s++) {
                const double dx = ((x + (s % SUB + 0.5) / SUB) / size) * 2 - 1, dy = ((y + (s / SUB + 0.5) / SUB) / size) * 2 - 1;
                const double r = hypot(dx, dy);
                if (r > 1) { taken += f->steps; continue; }
                const double in = r < RIM ? 1 - r / RIM : 0, at = atan2(dy, dx);
                for (int k = 0; k < f->steps; k++, taken++) {
                    const double t = f->steps > 1 ? (double)k / (f->steps - 1) : 1;
                    const double off = r < RIM ? (f->swirl * in * in * (f->from + (1 - f->from) * t) + f->turn + f->smear * (t - 0.5)) * DEGREE : 0;
                    sample(rgba, w, h, (1 + r * cos(at + off)) * w / 2, (1 + r * sin(at + off)) * h / 2, sum);
                }
            }
            uint8_t *o = out + 4 * (y * size + x);
            const double alpha = sum[3] / taken;
            memset(o, 0, 4);
            if (alpha < CLEAR_UNDER) continue;
            for (int k = 0; k < 3; k++) o[k] = (uint8_t)(sum[k] / sum[3] * 255 + 0.5);
            o[3] = 255;
        }
}
