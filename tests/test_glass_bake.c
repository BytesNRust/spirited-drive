/* SPDX-License-Identifier: GPL-3.0-or-later */
/* formats/glass_bake: each window of a car onto its own piece of one picture, dark grey glass with a black frame along its outline. */
#include "formats/glass_bake.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int failures;
#define CHECK(c) ((c) ? 1 : (fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #c), failures++, 0))

enum { SIDE = GLASS_BAKE_SIDE };

static uint8_t picture[SIDE * SIDE * 3];

static const uint8_t *texel(float u, float v)
{
    int x = (int)u, y = (int)v;
    x = x < 0 ? 0 : x >= SIDE ? SIDE - 1 : x, y = y < 0 ? 0 : y >= SIDE ? SIDE - 1 : y;
    return picture + 3 * (y * SIDE + x);
}

static int black(const uint8_t *p) { return p[0] < 16 && p[1] < 16 && p[2] < 16; }

/* dark, matte and near enough to neutral, as the glass the 1996 cars are painted with */
static int grey(const uint8_t *p) { return p[0] >= 36 && p[0] <= 140 && abs(p[1] - p[0]) < 8 && abs(p[2] - p[0]) < 16; }

static void quad(GlassFace *f, float x0, float x1, float y0, float y1, float z)
{
    const float corner[4][3] = { { x0, y0, z }, { x1, y0, z }, { x1, y1, z }, { x0, y1, z } };
    memset(f, 0, sizeof *f);
    f->corners = 4;
    memcpy(f->pos, corner, sizeof corner);
}

int main(void)
{
    /* one window in two halves, side by side, and another window apart from it */
    GlassFace f[3];
    quad(&f[0], 0.0f, 1.0f, 1.0f, 1.6f, 0);
    quad(&f[1], 1.0f, 2.0f, 1.0f, 1.6f, 0);
    quad(&f[2], 3.0f, 4.0f, 1.0f, 1.6f, 0);
    CHECK(glass_bake(f, 3, NULL, 0, picture));

    for (int i = 0; i < 3; i++)
        for (int k = 0; k < 4; k++) CHECK(f[i].uv[k][0] >= 0 && f[i].uv[k][0] <= SIDE && f[i].uv[k][1] >= 0 && f[i].uv[k][1] <= SIDE);
    /* the halves are one piece: their shared edge is in one place; the other window is elsewhere */
    CHECK(f[0].uv[1][0] == f[1].uv[0][0] && f[0].uv[1][1] == f[1].uv[0][1] && f[0].uv[2][0] == f[1].uv[3][0] && f[0].uv[2][1] == f[1].uv[3][1]);
    CHECK(f[2].uv[0][0] >= f[1].uv[1][0] || f[2].uv[1][0] <= f[0].uv[0][0] || f[2].uv[0][1] <= f[0].uv[3][1] || f[2].uv[3][1] >= f[0].uv[0][1]);

    /* up in the car is up in the picture */
    CHECK(f[0].uv[3][1] < f[0].uv[0][1]);

    const float mid_u = (f[0].uv[0][0] + f[0].uv[1][0]) / 2, mid_v = (f[0].uv[0][1] + f[0].uv[3][1]) / 2;
    CHECK(grey(texel(mid_u, mid_v)));
    /* no frame where the two halves join */
    CHECK(grey(texel(f[0].uv[1][0], mid_v)));
    /* black along the outline: the window's left, top and bottom */
    CHECK(black(texel(f[0].uv[0][0] + 0.5f, mid_v)));
    CHECK(black(texel(mid_u, f[0].uv[3][1] + 0.5f)));
    CHECK(black(texel(mid_u, f[0].uv[0][1] - 0.5f)));
    CHECK(black(texel(f[1].uv[1][0] - 0.5f, mid_v)));
    /* a soft gradient: lighter at the top */
    const float h = f[0].uv[0][1] - f[0].uv[3][1];
    CHECK(texel(mid_u, f[0].uv[3][1] + 0.2f * h)[0] > texel(mid_u, f[0].uv[0][1] - 0.2f * h)[0]);

    /* a window that leans: its longest edge lies along the picture's rows, so the frame is a straight line and not steps */
    GlassFace leant[1];
    quad(&leant[0], 0, 2, 0, 0.6f, 0);
    for (int k = 0; k < 4; k++) {
        const float x = leant[0].pos[k][0], y = leant[0].pos[k][1];
        leant[0].pos[k][0] = 0.94f * x - 0.342f * y, leant[0].pos[k][1] = 0.342f * x + 0.94f * y;   /* 20 degrees */
    }
    CHECK(glass_bake(leant, 1, NULL, 0, picture));
    CHECK(fabsf(leant[0].uv[1][1] - leant[0].uv[0][1]) < 0.5f);
    CHECK(leant[0].uv[1][0] > leant[0].uv[0][0] && leant[0].uv[3][1] < leant[0].uv[0][1]);   /* still the right way round and up */

    /* a slanted outline: the frame's inner side fades over a texel, so that it does not show as teeth */
    GlassFace slant[1];
    quad(&slant[0], 0, 2, 0, 1, 0);
    slant[0].corners = 3;   /* (0,0) (2,0) (2,1) */
    CHECK(glass_bake(slant, 1, NULL, 0, picture));
    int between = 0;
    for (int i = 0; i < SIDE * SIDE; i++) between += picture[3 * i] >= 8 && picture[3 * i] < 36;
    CHECK(between > 20);

    /* a windscreen and a side window meet at the pillar: two windows, each framed there, not one folded flat */
    GlassFace bend[2];
    quad(&bend[0], 0, 1, 0, 1, 0);
    const float side[4][3] = { { 1, 0, 0 }, { 1, 0, -1 }, { 1, 1, -1 }, { 1, 1, 0 } };
    quad(&bend[1], 0, 1, 0, 1, 0);
    memcpy(bend[1].pos, side, sizeof side);
    CHECK(glass_bake(bend, 2, NULL, 0, picture));
    const float shared_v = (bend[0].uv[1][1] + bend[0].uv[2][1]) / 2;
    CHECK(black(texel(bend[0].uv[1][0] - 0.5f, shared_v)));
    CHECK(fabsf(bend[1].uv[0][0] - bend[0].uv[1][0]) > 1);

    /* a triangle wound the other way, and one lying flat (a roof window), are taken too */
    GlassFace t[2];
    quad(&t[0], 0, 1, 0, 1, 0);
    t[0].corners = 3;
    float back[3][3];
    for (int k = 0; k < 3; k++) memcpy(back[k], t[0].pos[2 - k], sizeof back[k]);
    memcpy(t[0].pos, back, sizeof back);
    const float flat[4][3] = { { 3, 2, 0 }, { 4, 2, 0 }, { 4, 2, 1 }, { 3, 2, 1 } };
    quad(&t[1], 0, 1, 0, 1, 0);
    memcpy(t[1].pos, flat, sizeof flat);
    CHECK(glass_bake(t, 2, NULL, 0, picture));
    for (int i = 0; i < 2; i++) {
        float u = 0, v = 0;
        for (int k = 0; k < t[i].corners; k++) u += t[i].uv[k][0] / (float)t[i].corners, v += t[i].uv[k][1] / (float)t[i].corners;
        CHECK(grey(texel(u, v)));
    }

    /* a coarser model's glass (the far one) goes into the piece of the window nearest to it, not a piece of its own */
    quad(&f[0], 0, 1, 1, 1.6f, 0);
    quad(&f[1], 3, 4, 1, 1.6f, 0);
    GlassFace far;
    quad(&far, 3.05f, 4.1f, 0.95f, 1.62f, 0.02f);
    CHECK(glass_bake(f, 2, &far, 1, picture));
    for (int k = 0; k < 4; k++)
        CHECK(far.uv[k][0] >= f[1].uv[0][0] && far.uv[k][0] <= f[1].uv[1][0] && far.uv[k][1] >= f[1].uv[3][1] && far.uv[k][1] <= f[1].uv[0][1]);

    /* many windows still fit */
    static GlassFace many[64];
    for (int i = 0; i < 64; i++) quad(&many[i], (float)(3 * i), (float)(3 * i + 2), 0, 1, 0);
    CHECK(glass_bake(many, 64, NULL, 0, picture));
    for (int i = 0; i < 64; i++)
        for (int k = 0; k < 4; k++) CHECK(many[i].uv[k][0] >= 0 && many[i].uv[k][0] <= SIDE && many[i].uv[k][1] >= 0 && many[i].uv[k][1] <= SIDE);

    if (failures == 0) printf("glass_bake: ok\n");
    return failures != 0;
}
