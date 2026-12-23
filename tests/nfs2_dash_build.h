/* SPDX-License-Identifier: GPL-3.0-or-later */
/* A made-up NFS II SE dashboard bank (DSHnn.QFS, unpacked), for the tests that read one. */
#ifndef TNFS_TEST_NFS2_DASH_BUILD_H
#define TNFS_TEST_NFS2_DASH_BUILD_H

#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

enum { N2_CLEAR = 255, N2_RED = 1, N2_WHEEL = 2, N2_GLASS = 3, N2_FRAME = 4, N2_BODY = 5,
       N2_WHEEL_X = 220, N2_WHEEL_Y = 380, N2_WHEEL_W = 200, N2_WHEEL_H = 100,   /* every posture's place */
       N2_MIRR_X = 500, N2_MIRR_Y = 40, N2_MIRR_W = 100, N2_MIRR_H = 40, N2_MIRR_RIM = 5, N2_POINTS = 29, N2_ENTRIES = 14 };

/* postures, straight first, then each way by how far; a green block at column 15 x its place here tells them apart */
static const char N2_POSTURE[11][5] = { "00cc", "04cc", "12cc", "18cc", "27cc", "38cc", "04cw", "12cw", "18cw", "27cw", "38cw" };

/* the tachometer at (380, 404), a mark each 1000 rpm; the speedometer at (260, 404), a mark each 30 km/h; neither evenly spaced.
 * The last mark is repeated to the end, as the disc's banks do. */
static const int N2_TACH[5][2] = { { 359, 425 }, { 353, 414 }, { 350, 404 }, { 380, 374 }, { 410, 404 } };   /* 135, 160, 180, 270, 360 degrees */
static const int N2_SPEEDO[4][2] = { { 239, 425 }, { 230, 404 }, { 260, 374 }, { 290, 404 } };                /* 135, 180, 270, 360 */

static inline void n2_put32(uint8_t *p, uint32_t v)
{
    for (int i = 0; i < 4; i++) p[i] = (uint8_t)(v >> (8 * i));
}

/* an entry's header; returns its pixels' place */
static inline uint8_t *n2_entry(uint8_t *bank, size_t *at, int i, const char *name, int type, int w, int h, int x, int y, size_t data)
{
    memcpy(bank + 16 + 8 * i, name, 4), n2_put32(bank + 20 + 8 * i, (uint32_t)*at);
    uint8_t *e = bank + *at;
    e[0] = (uint8_t)type;
    e[4] = (uint8_t)w, e[5] = (uint8_t)(w >> 8), e[6] = (uint8_t)h, e[7] = (uint8_t)(h >> 8);
    e[12] = (uint8_t)x, e[13] = (uint8_t)(x >> 8), e[14] = (uint8_t)y, e[15] = (uint8_t)(y >> 8);
    *at += 16 + data;
    return e + 16;
}

static inline void n2_points(uint8_t *at, const int (*marks)[2], int count, int slots)
{
    for (int i = 0; i < slots; i++) {
        const int *m = marks[i < count ? i : count - 1];
        n2_put32(at + 8 * i, (uint32_t)m[0]), n2_put32(at + 8 * i + 4, (uint32_t)m[1]);
    }
}

/* `digital`: only the six points a digital dashboard has */
static inline uint8_t *nfs2_dash_bank(int digital, size_t *size)
{
    uint8_t *b = calloc(1, 2 << 20);
    memcpy(b, "SHPI", 4), n2_put32(b + 8, N2_ENTRIES), memcpy(b + 12, "GIMX", 4);
    size_t at = 16 + 8 * N2_ENTRIES;
    const int points = digital ? 6 : N2_POINTS;

    uint8_t *px = n2_entry(b, &at, 0, "dash", 0x7b, 640, 480, 0, 0, 640 * 480);
    memset(px, N2_CLEAR, 640 * 240), memset(px + 640 * 240, N2_RED, 640 * 240);
    memset(px + 640 * 470, N2_BODY, 640 * 10);                               /* the bottom rows: bodywork in pure green */
    uint8_t *rec = b + at;
    rec[0] = 0x7c, rec[4] = (uint8_t)points;
    static const int TACH_AT[1][2] = { { 380, 404 } }, SPEEDO_AT[1][2] = { { 260, 404 } };
    n2_points(rec + 8, TACH_AT, 1, 1);
    if (!digital) {
        n2_points(rec + 16, N2_TACH, 5, 11);
        n2_points(rec + 8 + 8 * 12, SPEEDO_AT, 1, 1);
        n2_points(rec + 8 + 8 * 13, N2_SPEEDO, 4, 16);
    }
    at += 8 + 8 * (size_t)points;

    px = n2_entry(b, &at, 1, "mirr", 0x7b, N2_MIRR_W, N2_MIRR_H, N2_MIRR_X, N2_MIRR_Y, N2_MIRR_W * N2_MIRR_H);
    memset(px, N2_FRAME, N2_MIRR_W * N2_MIRR_H);
    for (int y = N2_MIRR_RIM; y < N2_MIRR_H - N2_MIRR_RIM; y++) memset(px + y * N2_MIRR_W + N2_MIRR_RIM, N2_GLASS, N2_MIRR_W - 2 * N2_MIRR_RIM);
    memset(px, N2_CLEAR, 5);                                                 /* a clear corner */

    for (int k = 0; k < 11; k++) {
        px = n2_entry(b, &at, 2 + k, N2_POSTURE[k], 0x7b, N2_WHEEL_W, N2_WHEEL_H, N2_WHEEL_X, N2_WHEEL_Y, N2_WHEEL_W * N2_WHEEL_H);
        memset(px, N2_CLEAR, N2_WHEEL_W * N2_WHEEL_H);
        for (int y = 10; y < 20; y++) memset(px + y * N2_WHEEL_W + 15 * k, N2_WHEEL, 10);
    }

    uint8_t *pal = n2_entry(b, &at, 13, "!pal", 0x2a, 256, 1, 0, 0, 1024);
    static const uint8_t COLOUR[6][3] = { { 0, 0, 0 }, { 200, 0, 0 }, { 80, 80, 80 }, { 0, 0, 200 }, { 150, 150, 150 }, { 0, 204, 0 } };   /* RGB */
    for (int i = 0; i < 6; i++) pal[4 * i] = COLOUR[i][2], pal[4 * i + 1] = COLOUR[i][1], pal[4 * i + 2] = COLOUR[i][0], pal[4 * i + 3] = 255;

    n2_put32(b + 4, (uint32_t)at);
    *size = at;
    return b;
}

#endif
