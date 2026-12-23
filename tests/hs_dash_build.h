/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A made-up High Stakes cabin (dash.fce, an FCE4, and its dash00.tga) for the tests that read one. The driver's eye is at the origin,
 * looking along +z: at z = 1 a point (X, Y) falls on the screen's (320 + 320 X, 200 - 320 Y). */
#ifndef TNFS_TEST_HS_DASH_BUILD_H
#define TNFS_TEST_HS_DASH_BUILD_H

#include <stdint.h>
#include <stdlib.h>
#include <string.h>

enum { HS_HEAD = 0x2038, HS_PARTS = 4, HS_TRIS = 6, HS_VERTS = 14, HS_TGA = 18 + 4 * 4 * 4 };

static inline void hs_put32(uint8_t *p, uint32_t v)
{
    for (int i = 0; i < 4; i++) p[i] = (uint8_t)(v >> (8 * i));
}

static inline void hs_putf(uint8_t *p, float f)
{
    uint32_t v;
    memcpy(&v, &f, sizeof v);
    hs_put32(p, v);
}

static inline void hs_point(uint8_t *p, float x, float y, float z) { hs_putf(p, x), hs_putf(p + 4, y), hs_putf(p + 8, z); }

/* a triangle of one texel of the 4 x 4 picture: column `tu`, row 0 (the top one) */
static inline void hs_triangle(uint8_t *t, int a, int b, int c, int tu)
{
    hs_put32(t + 4, (uint32_t)a), hs_put32(t + 8, (uint32_t)b), hs_put32(t + 12, (uint32_t)c);
    for (int i = 0; i < 3; i++) hs_putf(t + 32 + 4 * i, ((float)tu + 0.5f) / 4), hs_putf(t + 44 + 4 * i, 0.125f);
}

/* Parts: 0 the dashboard (below the screen's row 280, and on past both its sides), 1 the wheel (160 x 160 about (320, 400)), 2 the rev
 * counter's needle at (390, 320), half a turn, 3 the speedometer's at (250, 320), three quarters; both needles 30 pixels, down left. */
static inline uint8_t *hs_mesh(const char *const names[HS_PARTS], size_t *size)
{
    const size_t vertex_at = 0, triangle_at = HS_VERTS * 12;
    *size = HS_HEAD + triangle_at + HS_TRIS * 56;
    uint8_t *f = calloc(1, *size), *v = f + HS_HEAD + vertex_at, *t = f + HS_HEAD + triangle_at;
    hs_put32(f, 0x00101014);
    hs_put32(f + 0x08, HS_TRIS), hs_put32(f + 0x0C, HS_VERTS), hs_put32(f + 0x14, (uint32_t)vertex_at);
    hs_put32(f + 0x18, (uint32_t)vertex_at), hs_put32(f + 0x1C, (uint32_t)triangle_at);
    hs_put32(f + 0x58, 1);                /* one dummy with no name, at the origin: the driver's eye */
    hs_put32(f + 0x11C, HS_PARTS);
    static const float centres[HS_PARTS][3] = { { 0, 0, 0 }, { 0, -0.5625f, 0.9f }, { 0.21875f, -0.375f, 1 }, { -0.21875f, -0.375f, 1 } };
    static const int first_vertex[HS_PARTS] = { 0, 4, 8, 11 }, vertices[HS_PARTS] = { 4, 4, 3, 3 };
    static const int first_tri[HS_PARTS] = { 0, 2, 4, 5 }, tris[HS_PARTS] = { 2, 2, 1, 1 };
    for (int i = 0; i < HS_PARTS; i++) {
        hs_point(f + 0x120 + 12 * i, centres[i][0], centres[i][1], centres[i][2]);
        hs_put32(f + 0x420 + 4 * i, (uint32_t)first_vertex[i]), hs_put32(f + 0x520 + 4 * i, (uint32_t)vertices[i]);
        hs_put32(f + 0x620 + 4 * i, (uint32_t)first_tri[i]), hs_put32(f + 0x720 + 4 * i, (uint32_t)tris[i]);
        strncpy((char *)f + 0xE28 + 64 * i, names[i], 63);
    }
    const float plate[2][4][3] = { { { -3, -0.25f, 1 }, { 3, -0.25f, 1 }, { 3, -1.5f, 1 }, { -3, -1.5f, 1 } },
                                   { { -0.225f, 0.225f, 0 }, { 0.225f, 0.225f, 0 }, { 0.225f, -0.225f, 0 }, { -0.225f, -0.225f, 0 } } };
    for (int p = 0; p < 2; p++) {
        for (int i = 0; i < 4; i++) hs_point(v + 12 * (4 * p + i), plate[p][i][0], plate[p][i][1], plate[p][i][2]);
        hs_triangle(t + 56 * (2 * p), 0, 1, 2, p), hs_triangle(t + 56 * (2 * p + 1), 0, 2, 3, p);
    }
    for (int n = 0; n < 2; n++) {         /* the tip first, then the two corners of the needle's foot */
        uint8_t *at = v + 12 * (8 + 3 * n);
        hs_point(at, -0.066291f, -0.066291f, 0), hs_point(at + 12, 0.005f, -0.005f, 0), hs_point(at + 24, -0.005f, 0.005f, 0);
        hs_triangle(t + 56 * (4 + n), 0, 1, 2, 2);
    }
    return f;
}

/* 4 x 4, 32 bits, the top row first: red, green, white, blue */
static inline uint8_t *hs_picture(size_t *size)
{
    static const uint8_t bgra[4][4] = { { 0, 0, 200, 255 }, { 0, 220, 0, 255 }, { 255, 255, 255, 255 }, { 200, 0, 0, 255 } };
    *size = HS_TGA;
    uint8_t *t = calloc(1, *size);
    t[2] = 2, t[12] = 4, t[14] = 4, t[16] = 32, t[17] = 0x28;
    for (int i = 0; i < 16; i++) memcpy(t + 18 + 4 * i, bgra[i % 4], 4);
    return t;
}

#endif
