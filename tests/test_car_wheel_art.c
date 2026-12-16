/* SPDX-License-Identifier: GPL-3.0-or-later */
/* port: the four tyre frames made from one wheel picture (formats/car_wheel_art.h). */
#include "formats/car_wheel_art.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int checks, failures;
#define CHECK(c) do { checks++; if (!(c)) { failures++; printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)

enum { SRC = 64, OUT = 41 };
static const double PI = 3.14159265358979;

/* a white wheel with one black spoke to the right of the hub, out to 0.7 of the radius */
static void one_spoke(uint8_t *rgba)
{
    memset(rgba, 255, SRC * SRC * 4);
    for (int y = 29; y < 35; y++)
        for (int x = 32; x < 55; x++) memset(rgba + 4 * (y * SRC + x), 0, 3);
}

/* the grey at angle `a` and `r` of the radius from the centre */
static int at(const uint8_t *f, double a, double r)
{
    const int x = (int)(OUT / 2.0 + cos(a) * r * OUT / 2.0), y = (int)(OUT / 2.0 + sin(a) * r * OUT / 2.0);
    return f[4 * (y * OUT + x)];
}

/* how much the grey changes around the circle of radius r: its most less its least */
static int spread(const uint8_t *f, double r)
{
    int lo = 255, hi = 0;
    for (int k = 0; k < 72; k++) {
        const int v = at(f, k * PI / 36, r);
        lo = v < lo ? v : lo, hi = v > hi ? v : hi;
    }
    return hi - lo;
}

int main(void)
{
    static uint8_t src[SRC * SRC * 4], f[CAR_WHEEL_FRAMES][OUT * OUT * 4];
    one_spoke(src);
    for (int k = 0; k < CAR_WHEEL_FRAMES; k++) car_wheel_frame(src, SRC, SRC, k, OUT, f[k]);
    for (int k = 0; k < CAR_WHEEL_FRAMES; k++) {
        CHECK(f[k][3] == 0);                                   /* a corner is clear */
        CHECK(f[k][4 * (OUT / 2 * OUT + OUT / 2) + 3] == 255); /* the hub is not */
        CHECK(at(f[k], 0, 0.93) == 255);                       /* the tyre keeps its look */
    }
    CHECK(at(f[0], 0, 0.4) < 40);        /* frame 1: the picture as it is, sharp */
    CHECK(at(f[0], PI / 2, 0.4) > 215);
    CHECK(at(f[1], 0, 0.3) > 120);       /* frame 2: the spoke swirled away from its place near the hub */
    CHECK(spread(f[1], 0.3) > 60);       /* ... and still to be seen */
    int off = 0;
    for (int k = 0; k < 72; k++) off += abs(at(f[2], k * PI / 36, 0.4) - at(f[1], k * PI / 36 + PI / 4, 0.4));
    CHECK(off / 72 < 25);                /* frame 3: frame 2 turned on 45 degrees, so the two alternating read as motion */
    CHECK(spread(f[3], 0.4) * 3 < spread(f[0], 0.4));   /* frame 4: blurred to near rings */
    printf("car_wheel_art: %d checks, %d failures\n", checks, failures);
    return failures != 0;
}
